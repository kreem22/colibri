#!/usr/bin/env python3
"""C32-03A model-free offline analysis qualification suite (Q06, Q12-Q15).

Covers:
  Q06 overlapping candidate accounting without double counting
  Q12 no output or accumulation-order changes in model-free fixtures
  Q13 deterministic offline analysis
  Q14 preservation of accepted C32 evidence and contracts
  Q15 zero model launches and zero Metal dispatches
"""
import hashlib
import os
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import observer as O
import offline_analysis as A

PACKAGE_DIR = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(PACKAGE_DIR, "..", "..", ".."))
STRUCTURAL = os.path.join(PACKAGE_DIR, "fixtures", "structural.json")
OBSERVED = os.path.join(PACKAGE_DIR, "fixtures", "observed.json")


def _observation():
    config = O.ObserverConfig(enabled=True)
    return O.Observer(config=config).observe(STRUCTURAL, OBSERVED)


class TestQ06OverlappingCandidateAccounting(unittest.TestCase):
    def test_no_double_counting_of_overlapping_candidate_members(self):
        obs = _observation()
        dist = A.candidate_cost_distribution(obs)
        # Overlapping candidates share expert groups within a call; the
        # distinct total must count each (request, call, expert) group once.
        member_keys = set()
        for assoc in obs.associations:
            for expert in assoc.member_ids:
                member_keys.add((assoc.request_id, assoc.call_id, expert))
        distinct = sum(g.wall_ns for g in obs.groups
                        if (g.request_id, g.call_id, g.expert) in member_keys)
        self.assertEqual(dist["distinct_group_total_wall_ns"], distinct)
        # The sum of candidate costs double counts overlapping members.
        summed = sum(a.cost_ns for a in obs.associations)
        self.assertGreater(summed, distinct)
        # The selected and unselected distributions are separate.
        self.assertEqual(dist["selected"]["count"], 2)
        self.assertEqual(dist["unselected"]["count"], 5)

    def test_opportunity_bounds_use_max_per_call_not_sum(self):
        obs = _observation()
        bounds = A.opportunity_bounds(obs)
        total = sum(entry["best_candidate_cost_ns"] for entry in bounds["per_call"])
        self.assertEqual(total, bounds["total_potential_ns"])
        for entry in bounds["per_call"]:
            call_costs = [a.cost_ns for a in obs.associations
                          if a.request_id == entry["request_id"]
                          and a.call_id == entry["call_id"]]
            if call_costs:
                self.assertEqual(entry["best_candidate_cost_ns"], max(call_costs))


class TestQ12NoFixtureMutation(unittest.TestCase):
    def test_analysis_does_not_mutate_fixtures(self):
        with open(STRUCTURAL, "rb") as handle:
            before_structural = handle.read()
        with open(OBSERVED, "rb") as handle:
            before_observed = handle.read()
        obs = _observation()
        A.analyze(obs)
        with open(STRUCTURAL, "rb") as handle:
            self.assertEqual(handle.read(), before_structural)
        with open(OBSERVED, "rb") as handle:
            self.assertEqual(handle.read(), before_observed)


class TestQ13DeterministicOfflineAnalysis(unittest.TestCase):
    def test_repeated_runs_are_byte_identical(self):
        out1 = os.path.join(tempfile.mkdtemp(), "a.json")
        out2 = os.path.join(tempfile.mkdtemp(), "b.json")
        A.run(out=out1)
        A.run(out=out2)
        with open(out1, "rb") as h1, open(out2, "rb") as h2:
            self.assertEqual(h1.read(), h2.read())

    def test_canonical_json_is_sorted_and_indented(self):
        obs = _observation()
        text = A.canonical_json(A.analyze(obs))
        self.assertIn('"schema": "colibri-c32-03a-analysis-v1"', text)
        self.assertTrue(text.endswith("}\n"))


class TestQ14PreservedAcceptedEvidence(unittest.TestCase):
    """C32-03A-R2 F10: separate historical manifest verification against the
    originating immutable revision, current preservation verification of
    accepted immutable evidence, and intentionally evolving session
    documentation.  Historical manifests and archived results are never
    rewritten to obtain a passing test."""

    # Intentionally evolving session documentation; not immutable evidence.
    EVOLVING_DOCUMENTATION = frozenset(("docs/sessions/COLIBRI_SESSION_HANDOVER.md",))

    @staticmethod
    def _manifest(rel):
        path = os.path.join(REPO, rel)
        if not os.path.isfile(path):
            return None
        entries = []
        with open(path, "r", encoding="utf-8") as handle:
            for line in handle:
                line = line.strip()
                if line:
                    digest, name = line.split(None, 1)
                    entries.append((digest, name.strip().lstrip("*")))
        return entries

    def _verify_historical_manifest(self, manifest_rel, revision):
        """Verify every manifest entry as a blob of the originating revision."""
        entries = self._manifest(manifest_rel)
        self.assertIsNotNone(entries, manifest_rel)
        self.assertTrue(entries, manifest_rel)
        historical = subprocess.run(
            ["git", "-C", REPO, "show", "%s:%s" % (revision, manifest_rel)],
            capture_output=True, check=True)
        with open(os.path.join(REPO, manifest_rel), "rb") as handle:
            self.assertEqual(handle.read(), historical.stdout,
                             "historical manifest was rewritten: " + manifest_rel)
        for digest, rel in entries:
            blob = subprocess.run(
                ["git", "-C", REPO, "show", "%s:%s" % (revision, rel)],
                capture_output=True, check=True).stdout
            self.assertEqual(hashlib.sha256(blob).hexdigest(), digest,
                             "%s @ %s: %s" % (manifest_rel, revision, rel))

    def _verify_current_immutable_entries(self, manifest_rel, base_dir="."):
        entries = self._manifest(manifest_rel)
        self.assertIsNotNone(entries, manifest_rel)
        checked = 0
        for digest, rel in entries:
            full_rel = os.path.normpath(os.path.join(base_dir, rel))
            if full_rel in self.EVOLVING_DOCUMENTATION:
                self.assertIn(full_rel, self.EVOLVING_DOCUMENTATION)
                continue
            path = os.path.join(REPO, full_rel)
            self.assertTrue(os.path.isfile(path), full_rel)
            with open(path, "rb") as handle:
                self.assertEqual(hashlib.sha256(handle.read()).hexdigest(),
                                 digest, "%s: %s" % (manifest_rel, full_rel))
            checked += 1
        self.assertGreater(checked, 0, manifest_rel)

    def test_c32_02b_r1_evidence_checksums_verify(self):
        """Original Q14 test, corrected by separating historical-origin and
        current-immutable authority; both checks run independently below."""
        self.test_c32_02b_r1_historical_manifest_verifies_at_originating_revision()
        self.test_c32_02b_r1_current_immutable_evidence_preserved()

    def test_c32_02b_r1_historical_manifest_verifies_at_originating_revision(self):
        # e14a528d is the revision that published the current immutable
        # C32-02B-R1 manifest; 2ac50ad7 is the earlier R1 implementation
        # revision whose own manifest is verified separately below.
        self._verify_historical_manifest(
            "docs/experiments/evidence/C32-02B-R1/SHA256SUMS",
            "e14a528d3136538e43b812ebb24c63da2fc8e470")

    def test_c32_02b_r1_earlier_implementation_manifest_verifies(self):
        revision = "2ac50ad7256f90f7f00825d7a387089719436d10"
        manifest = "docs/experiments/evidence/C32-02B-R1/SHA256SUMS"
        lines = subprocess.run(
            ["git", "-C", REPO, "show", "%s:%s" % (revision, manifest)],
            capture_output=True, check=True).stdout.decode("utf-8").splitlines()
        for line in lines:
            digest, rel = line.split(None, 1)
            blob = subprocess.run(
                ["git", "-C", REPO, "show", "%s:%s" % (revision, rel.strip())],
                capture_output=True, check=True).stdout
            self.assertEqual(hashlib.sha256(blob).hexdigest(), digest,
                             "%s @ %s: %s" % (manifest, revision, rel.strip()))

    def test_c32_02b_r1_current_immutable_evidence_preserved(self):
        entries = self._manifest("docs/experiments/evidence/C32-02B-R1/SHA256SUMS")
        self.assertTrue(any(rel in self.EVOLVING_DOCUMENTATION for _d, rel in entries))
        self._verify_current_immutable_entries(
            "docs/experiments/evidence/C32-02B-R1/SHA256SUMS")

    def test_c32_02b_historical_manifest_verifies_at_originating_revision(self):
        self._verify_historical_manifest(
            "docs/experiments/evidence/C32-02B/SHA256SUMS",
            "166523e7dd0b88b21605505fd3327b79f0ae796a")

    def test_c32_03a_r1_current_immutable_evidence_preserved(self):
        self._verify_current_immutable_entries(
            "docs/experiments/evidence/C32-03A-R1/SHA256SUMS",
            base_dir="docs/experiments/evidence/C32-03A-R1")

    def test_c32_02a_r5_published_immutable_evidence_preserved(self):
        self._verify_current_immutable_entries(
            "docs/experiments/evidence/C32-02A-R5/published/SHA256SUMS",
            base_dir="docs/experiments/evidence/C32-02A-R5/published")

    def test_no_new_files_under_accepted_evidence_dirs(self):
        for root in ("docs/experiments/evidence/C32-02B",
                      "docs/experiments/evidence/C32-02B-R1"):
            base = os.path.join(REPO, root)
            if not os.path.isdir(base):
                continue
            for dirpath, _dirnames, filenames in os.walk(base):
                for name in filenames:
                    self.assertFalse(name.startswith("c32_03a"),
                                     os.path.join(dirpath, name))


class TestQ15ZeroLaunchesAndDispatches(unittest.TestCase):
    def test_package_contains_no_launch_or_metal_dispatch_mechanisms(self):
        forbidden = ("subprocess", "Popen", "os.system", "backend_metal",
                     "colibri.cli", "metal", "serve ")
        impl = [os.path.join(PACKAGE_DIR, "observer.py"),
                os.path.join(PACKAGE_DIR, "offline_analysis.py")]
        for path in impl:
            if not os.path.isfile(path):
                continue
            with open(path, "r", encoding="utf-8") as handle:
                text = handle.read()
            for token in forbidden:
                self.assertNotIn(token, text, "%s contains %r" % (path, token))


if __name__ == "__main__":
    unittest.main(verbosity=2)
