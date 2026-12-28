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
    def test_c32_02b_r1_evidence_checksums_verify(self):
        sums_path = os.path.join(REPO, "docs", "experiments", "evidence",
                                 "C32-02B-R1", "SHA256SUMS")
        if not os.path.isfile(sums_path):
            self.skipTest("C32-02B-R1 evidence not present")
        with open(sums_path, "r", encoding="utf-8") as handle:
            lines = [line.strip() for line in handle if line.strip()]
        for line in lines:
            digest, rel = line.split(None, 1)
            rel = rel.strip().lstrip("*")
            path = os.path.join(REPO, rel)
            self.assertTrue(os.path.isfile(path), rel)
            with open(path, "rb") as handle:
                h = hashlib.sha256(handle.read()).hexdigest()
            self.assertEqual(h, digest, rel)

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
