"""R3/R4/R5: independent record arithmetic against the real CLI, including
R2 controls, R4 completeness-gate negative controls, the R3/R4 defect
demonstrations (F05 symmetric omission; F05-A incomplete-call enforcement;
F05-B independent native-evidence authority), and the R5 publication
authority controls."""
import collections
import copy
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import publication as P

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
NATIVE = ROOT / "docs/experiments/evidence/C32-01B/live"
BASELINE = "9c2c6644b1a9512e4fcaa5b6f16b80fa96882427"
# The R3 baseline whose union-of-arms matching accepted symmetric record
# omissions (independently confirmed defect F05). Used only by the
# defect-demonstration control to execute the pre-R4 production code.
R3_BASELINE = "0f0c23546628733f41cfed71b413372202960940"
# The exact R4 commit whose gate counted incomplete calls without a
# violation (F05-A) and whose publication anchoring derived the expected
# digests from the mutable derived result being regenerated (F05-B). Used
# only by the R5 defect-demonstration controls.
R4_BASELINE = "48098cfeb7aea743373374b50f66c5f71d7f0496"
# Independently transcribed frozen contract, not imported from production.
FIELDS = ("observer_schema layer forward_width d_dim i_dim selected_experts "
          "selected_widths pair_rows routed_rows cache_observed cache_pre_resident "
          "cache_pre_slot cache_hit cache_miss cache_load cache_slot "
          "cache_pre_pair_resident cache_joint_observed cache_access_observed").split()


def oracle(evidence):
    maps = json.loads((evidence / "A1/request_map.json").read_text())
    ids = {r["request_id"] for r in maps if not r.get("probe")}
    observations = [json.loads((evidence / arm / "observer.json").read_text())
                    for arm in ("A1", "B1")]
    tables = [{(r["request_id"], r["call_id"]): r for r in obs["calls"]
               if r["request_id"] in ids} for obs in observations]
    a, b = tables
    selected = lambda r: bool(r["selected_experts"] and r["selected_experts"][0] >= 0)
    keys = [k for k in a.keys() & b.keys() if selected(a[k]) and selected(b[k])
            and a[k]["cache_joint_observed"] and b[k]["cache_joint_observed"]]
    diffs = {k: [f for f in FIELDS if a[k].get(f) != b[k].get(f)] for k in keys}
    dist = dict(collections.Counter(f for fields in diffs.values() for f in fields))
    populations = {"frozen": [k for k in keys if not diffs[k]],
                   "exploratory": [k for k in keys if not set(diffs[k]) - {"cache_slot"}]}
    prefills = [p for p in observations[0]["prefills"] if p["request_id"] in ids]
    wall = sum(p["prefill_wall_ns"][1] - p["prefill_wall_ns"][0] for p in prefills)
    routed = sum(p["routed_rows"] for p in prefills)
    groups = sum(r["nonempty_groups"] for r in a.values())
    result = {"dist": dist, "unmatched": sum(bool(v) for v in diffs.values()),
              "population": len(keys), "wall": wall, "routed": routed, "groups": groups,
              "calls": len(a), "populations": {}}
    for name, matched in populations.items():
        paired = [k for k in matched if b[k]["outcome"] == "completed"]
        totals = {}
        for label, subset, timer in (("pair", paired, "pair_wall"),
                                     ("selected_call", matched, "grouped_call_wall")):
            values = [sum(table[k]["timing_ns"][timer][1] -
                          table[k]["timing_ns"][timer][0] for k in subset)
                      for table in tables]
            totals[label] = values
        result["populations"][name] = {
            "matched": len(matched), "paired": len(paired), "totals": totals,
            "rows": sum(a[k]["pair_rows"] for k in paired),
            "selected_rows": sum(a[k]["routed_rows"] for k in matched),
            "expert_groups": sum(len(a[k]["selected_experts"]) for k in paired)}
    return result


class ProductionTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix=".test-", dir=HERE)
        self.addCleanup(self.tmp.cleanup)
        self.base = Path(self.tmp.name)
        self.evidence = self.base / "native"
        for arm in ("A0", "A1", "B0", "B1"):
            (self.evidence / arm).mkdir(parents=True)
            names = (["request_map.json"] + (["observer.json"] if arm in ("A1", "B1") else [])
                     + (["identity.json"] if arm == "B1" else []))
            for name in names:
                (self.evidence / arm / name).write_bytes((NATIVE / arm / name).read_bytes())
        self.script = HERE / "offline_analysis.py"

    def mutate(self, operation, arm="B1"):
        path = self.evidence / arm / "observer.json"
        obs = json.loads(path.read_text())
        operation(obs)
        path.write_text(json.dumps(obs))

    def run_cli(self):
        out, report = self.base / "out.json", self.base / "report.txt"
        env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1")
        run = subprocess.run([sys.executable, str(self.script),
                              "--evidence", str(self.evidence), "--out", str(out),
                              "--log", str(self.base / "run.log"),
                              *([] if self.script.name == "r2.py" else
                                ["--report", str(report)])],
                             capture_output=True, text=True, env=env)
        data = json.loads(out.read_text()) if out.exists() else None
        return run, data, report

    def assert_oracle(self, data):
        expected = oracle(self.evidence)
        self.assertEqual(data["f01"]["unmatched_count"], expected["unmatched"])
        self.assertEqual(data["f01"]["mismatch_field_distribution"], expected["dist"])
        self.assertEqual(data["f02"]["mismatch_field_distribution"], expected["dist"])
        coverage = data["f03"]
        self.assertEqual(coverage["matched_prefill_canonical_wall_ns"], expected["wall"])
        self.assertEqual(coverage["total_routed_rows"], expected["routed"])
        self.assertEqual(coverage["total_nonempty_groups"], expected["groups"])
        self.assertEqual(data["schema"], 2)
        self.assertEqual(set(data["f02"]), {"frozen", "exploratory",
                                          "mismatch_field_distribution", "note"})
        for key, value in coverage.items():
            if key.endswith("_percent"):
                base = key.removesuffix("_percent")
                fraction_key = base + "_fraction" if base + "_fraction" in coverage else base
                fraction = coverage[fraction_key]
                self.assertEqual(value, None if fraction is None else fraction * 100, key)
        for name, independent in expected["populations"].items():
            block = data["f02"][name]
            self.assertEqual(block["matched_count"], independent["matched"])
            self.assertEqual(block["pair_count"], independent["paired"])
            self.assertEqual(block["population"], expected["population"])
            for kind, (canonical, cooperative) in independent["totals"].items():
                self.assertEqual(block[f"canonical_{kind}_wall_ns"], canonical)
                self.assertEqual(block[f"cooperative_{kind}_wall_ns"], cooperative)
                self.assertEqual(block[f"{kind}_reduction_fraction"],
                                 1 - cooperative / canonical if canonical else None)
            prefix = "strict" if name == "frozen" else "exploratory"
            c, co = independent["totals"]["pair"]
            if c:
                self.assertAlmostEqual(coverage[f"{prefix}_direct_pair_savings_fraction"],
                                       (c - co) / expected["wall"])
                self.assertAlmostEqual(coverage[f"{name}_pair_row_coverage"],
                                       independent["rows"] / expected["routed"])
                self.assertAlmostEqual(coverage[f"{name}_expert_group_coverage"],
                                       independent["expert_groups"] / expected["groups"])
                self.assertAlmostEqual(coverage[f"{name}_group_count_coverage"],
                                       independent["matched"] / expected["calls"])
                self.assertEqual(coverage[f"{name}_pair_pair_row_occurrences"],
                                 independent["rows"])
                self.assertEqual(coverage[f"{name}_selected_call_routed_row_occurrences"],
                                 independent["selected_rows"])
                self.assertAlmostEqual(coverage[f"{name}_selected_call_routed_row_coverage"],
                                       independent["selected_rows"] / expected["routed"])
                self.assertEqual(coverage[f"{name}_coop_expert_groups"],
                                 independent["expert_groups"])
                ceiling_key = ("theoretical_direct_savings_ceiling_fraction" if name == "frozen"
                               else "exploratory_theoretical_direct_savings_ceiling_fraction")
                savings_key = ("realistically_achievable_savings_fraction" if name == "frozen"
                               else "exploratory_realistically_achievable_savings_fraction")
                self.assertAlmostEqual(coverage[ceiling_key], c / expected["wall"])
                self.assertAlmostEqual(coverage[savings_key], (c - co) / expected["wall"])
                if name == "frozen":
                    call_c = independent["totals"]["selected_call"][0]
                    self.assertEqual(coverage["selected_pair_wall_ns"], c)
                    self.assertEqual(coverage["selected_call_wall_ns"], call_c)
                    self.assertAlmostEqual(coverage["pair_share_of_whole_prefill"],
                                           c / expected["wall"])
                    self.assertAlmostEqual(coverage["call_share_of_whole_prefill"],
                                           call_c / expected["wall"])
                    self.assertAlmostEqual(coverage["selected_call_ceiling_fraction"],
                                           call_c / expected["wall"])

    def use_r2(self):
        self.script = self.base / "r2.py"
        self.script.write_bytes(subprocess.check_output(
            ["git", "show", f"{BASELINE}:c/campaigns/c32_02a/offline_analysis.py"], cwd=ROOT))

    def all_slot_mismatch(self):
        self.mutate(lambda obs: [r.update(cache_slot=[991, 992]) for r in obs["calls"]
                                if r["selected_experts"][0] >= 0])

    def assert_zero_lifecycle(self, run, data, report):
        self.assertEqual(run.returncode, 2, run.stderr)
        self.assertNotIn("Traceback", run.stderr)
        self.assertEqual(data["status"], "insufficient_evidence")
        self.assertEqual(data["f02"]["frozen"]["status"], "insufficient_evidence")
        self.assertIsNone(data["f02"]["frozen"]["pair_reduction_fraction"])
        self.assertIsNone(data["f03"]["strict_direct_pair_savings_fraction"])
        text = report.read_text()
        self.assertEqual(json.loads(text.split("\n", 1)[1]), data)
        self.assertIn(text, run.stdout)

    # --- R4 completeness-gate fixtures ---------------------------------
    def delete_call_identity(self, rid, cid):
        """F05 defect fixture: remove one call identity from BOTH arms while
        retaining all declared metadata (grouped/recorded counters, call_count)."""
        for arm in ("A1", "B1"):
            path = self.evidence / arm / "observer.json"
            obs = json.loads(path.read_text())
            before = len(obs["calls"])
            obs["calls"] = [r for r in obs["calls"]
                            if (r["request_id"], r["call_id"]) != (rid, cid)]
            self.assertEqual(len(obs["calls"]), before - 1)
            path.write_text(json.dumps(obs))

    def matched_identities(self):
        """(request_id, call_id) pairs strictly identical across both arms."""
        a1 = json.loads((self.evidence / "A1/observer.json").read_text())["calls"]
        b1 = {(r["request_id"], r["call_id"]): r for r in
              json.loads((self.evidence / "B1/observer.json").read_text())["calls"]}
        matched = []
        for r in a1:
            key = (r["request_id"], r["call_id"])
            peer = b1.get(key)
            if peer is not None and all(r.get(f) == peer.get(f) for f in FIELDS):
                matched.append(key)
        return sorted(matched)

    def nonselected_identities(self):
        """Call identities outside the selected-expert population (e.g. probes)."""
        a1 = json.loads((self.evidence / "A1/observer.json").read_text())["calls"]
        return sorted((r["request_id"], r["call_id"]) for r in a1
                      if not (r["selected_experts"] and r["selected_experts"][0] >= 0))

    def selected_identities(self):
        """Selected-expert call identities of measured (non-probe) requests."""
        probes = {m["request_id"] for m in
                  json.loads((self.evidence / "A1/request_map.json").read_text())
                  if m["probe"]}
        a1 = json.loads((self.evidence / "A1/observer.json").read_text())["calls"]
        return sorted((r["request_id"], r["call_id"]) for r in a1
                      if r["request_id"] not in probes
                      and r["selected_experts"] and r["selected_experts"][0] >= 0)

    def assert_gate_refusal(self, run, data, report, fragment):
        self.assertEqual(run.returncode, 2, run.stderr)
        self.assertNotIn("Traceback", run.stderr)
        self.assertEqual(data["status"], "insufficient_evidence")
        self.assertEqual(data["completeness"]["status"], "violations")
        self.assertIn(fragment, " ".join(data["completeness"]["violations"]))
        self.assertTrue(any("completeness gate" in reason
                            for reason in data["status_reasons"]))
        for population in ("frozen", "exploratory"):
            block = data["f02"][population]
            self.assertEqual(block["status"], "insufficient_evidence")
            for key in block:
                if "ratio" in key or "reduction" in key:
                    self.assertIsNone(block[key], key)
        for key in data["f03"]:
            if any(term in key for term in ("coverage", "share", "savings", "ceiling")):
                self.assertIsNone(data["f03"][key], key)
        # Diagnostic counts and accumulated raw ns survive; null never means
        # zero benefit or failure.
        self.assertEqual(data["counts"]["measured_requests"], 10)
        self.assertIsNotNone(data["counts"]["canonical_calls"])
        self.assertEqual(data["source_records"]["canonical_observer"],
                         "A1/observer.json")
        text = report.read_text()
        self.assertEqual(json.loads(text.split("\n", 1)[1]), data)
        self.assertIn(text, run.stdout)
        # Incomplete observations cannot be published; existing targets stay.
        archive = self.base / "gate-archive"
        archive.mkdir(exist_ok=True)
        sentinel = archive / "offline_analysis_results.json"
        sentinel.write_text("preserved")
        committed_before = (HERE / "offline_analysis_results.json").read_bytes()
        with self.assertRaisesRegex(ValueError, "publication refused"):
            P.qualify(self.evidence, archive, regenerate=True)
        self.assertEqual(sentinel.read_text(), "preserved")
        self.assertEqual(list(archive.iterdir()), [sentinel])
        self.assertEqual((HERE / "offline_analysis_results.json").read_bytes(),
                         committed_before)

    def test_native_numerics_and_report(self):
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assert_oracle(data)
        self.assertEqual(json.loads(report.read_text().split("\n", 1)[1]), data)

    def test_dynamic_all_slot_mismatch(self):
        self.all_slot_mismatch()
        run, data, report = self.run_cli()
        self.assert_oracle(data)
        self.assert_zero_lifecycle(run, data, report)

    def test_multi_field_mutation(self):
        self.mutate(lambda obs: [r.update(layer=r["layer"] + 17)
                                for r in obs["calls"] if r["selected_experts"][0] >= 0])
        run, data, report = self.run_cli()
        self.assert_oracle(data)
        self.assert_zero_lifecycle(run, data, report)
        self.assertEqual(data["f01"]["unmatched_reason"], "multiple_fields")

    def test_no_valid_selected_population(self):
        self.mutate(lambda obs: [r.update(cache_joint_observed=False) for r in obs["calls"]])
        run, data, report = self.run_cli()
        self.assert_zero_lifecycle(run, data, report)
        self.assertIsNone(data["f02"]["frozen"]["matching_coverage"])

    def test_missing_prefill_nulls_savings(self):
        self.mutate(lambda obs: obs["prefills"].pop(), "A1")
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 2)
        self.assertIsNone(data["f03"]["strict_direct_pair_savings_fraction"])
        self.assertEqual(json.loads(report.read_text().split("\n", 1)[1]), data)

    def test_invalid_input_no_outputs(self):
        (self.evidence / "A1/observer.json").write_text("{bad")
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 1)
        self.assertIsNone(data)
        self.assertFalse(report.exists())
        self.assertNotIn("Traceback", run.stderr)

    def test_failed_generation_cannot_publish(self):
        archive = self.base / "archive"
        archive.mkdir()
        sentinel = archive / "offline_analysis_results.json"
        sentinel.write_text("preserved")
        committed_before = (HERE / "offline_analysis_results.json").read_bytes()
        self.all_slot_mismatch()
        with self.assertRaisesRegex(ValueError, "publication refused"):
            P.qualify(self.evidence, archive, regenerate=True)
        self.assertEqual(sentinel.read_text(), "preserved")
        self.assertEqual(list(archive.iterdir()), [sentinel])
        self.assertEqual((HERE / "offline_analysis_results.json").read_bytes(), committed_before)

    def test_policy_metadata_follows_identity(self):
        path = self.evidence / "B1/identity.json"
        identity = json.loads(path.read_text())
        identity["switches"]["COLI_C31_PAIR_POLICY"] = "disposable-policy-mutation"
        path.write_text(json.dumps(identity))
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 0)
        self.assertEqual(data["f01"]["b1_pair_policy"], "disposable-policy-mutation")
        self.assertEqual(data["input_sha256"]["B1/identity.json"], P.digest(path))

    def test_mutated_timing_and_coverage_denominators(self):
        def change(obs):
            for r in obs["calls"]:
                r["nonempty_groups"] += 3
                if r["selected_experts"][0] >= 0:
                    r["pair_rows"] += 4
                    r["routed_rows"] += 8
                    r["timing_ns"]["pair_wall"][1] += 12345
                    r["timing_ns"]["grouped_call_wall"][1] += 765432
            for p in obs["prefills"]:
                p["routed_rows"] += 123
                p["prefill_wall_ns"][1] += 876543
        self.mutate(change, "A1")
        self.mutate(change, "B1")
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assert_oracle(data)
        self.assertNotEqual(data["f03"]["total_routed_rows"], oracle(NATIVE)["routed"])
        self.assertNotEqual(data["f03"]["total_nonempty_groups"], oracle(NATIVE)["groups"])

    def test_zero_coverage_denominators(self):
        def change(obs):
            for r in obs["calls"]:
                r["nonempty_groups"] = 0
            for p in obs["prefills"]:
                p["routed_rows"] = 0
        self.mutate(change, "A1")
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 2, run.stderr)
        self.assertIsNone(data["f03"]["frozen_pair_row_coverage"])
        self.assertIsNone(data["f03"]["frozen_expert_group_coverage"])
        self.assertEqual(data["status"], "insufficient_evidence")
        self.assertEqual(json.loads(report.read_text().split("\n", 1)[1]), data)

    def test_fresh_publication_gate(self):
        P.qualify(NATIVE, P.ARCHIVE)

    def test_checksum_valid_stale_archive_production_gate(self):
        archive = self.base / "archive"
        archive.mkdir()
        for name in ("offline_analysis_results.json", "offline_analysis_report.txt"):
            (archive / name).write_bytes((HERE / name).read_bytes())
        path = archive / "offline_analysis_results.json"
        stale = json.loads(path.read_text())
        stale["f03"]["exploratory_direct_pair_savings_fraction"] = 0.123456
        path.write_text(json.dumps(stale))
        (archive / "SHA256SUMS").write_text(P.manifest(
            archive, [path, archive / "offline_analysis_report.txt"]))
        checked = subprocess.run(["shasum", "-a", "256", "-c", "SHA256SUMS"],
                                 cwd=archive, capture_output=True, text=True)
        self.assertEqual(checked.returncode, 0, checked.stderr)
        with self.assertRaisesRegex(ValueError, "stale"):
            P.qualify(NATIVE, archive)

    def test_deterministic_complete_bytes(self):
        run, data, report = self.run_cli()
        before = (self.base / "out.json").read_bytes(), report.read_bytes()
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 0)
        self.assertEqual(before, ((self.base / "out.json").read_bytes(), report.read_bytes()))

    def test_r2_metadata_negative_control(self):
        self.use_r2()
        self.all_slot_mismatch()
        run, data, report = self.run_cli()
        self.assertEqual(oracle(self.evidence)["unmatched"], 340)
        self.assertEqual(data["f01"]["unmatched_count"], 297)
        with self.assertRaises(AssertionError):
            self.assert_oracle(data)

    def test_r2_zero_lifecycle_negative_control(self):
        self.use_r2()
        self.all_slot_mismatch()
        run, data, report = self.run_cli()
        self.assertIsNotNone(data)  # R2 published JSON before crashing
        self.assertIn("TypeError", run.stderr)
        with self.assertRaises(AssertionError):
            self.assert_zero_lifecycle(run, data, report)

    def test_stale_checksum_valid_r2_publication_rejected(self):
        run, fresh, report = self.run_cli()
        stale = json.loads(subprocess.check_output(
            ["git", "show", f"{BASELINE}:c/campaigns/c32_02a/offline_analysis_results.json"],
            cwd=ROOT))
        old = self.base / "stale.json"
        old.write_text(json.dumps(stale))
        checksum = P.manifest(self.base, [old])
        self.assertEqual(checksum, P.manifest(self.base, [old]))  # authentic but stale
        with self.assertRaisesRegex(ValueError, "stale"):
            P.reconcile(fresh, stale, stale)
        for section, field in (("f01", "unmatched_count"),
                               ("f03", "total_routed_rows"),
                               ("f02", "note")):
            wrong = copy.deepcopy(fresh)
            wrong[section][field] = "mutated"
            with self.assertRaises(ValueError):
                P.reconcile(fresh, fresh, wrong)
        missing = copy.deepcopy(fresh)
        del missing["f03"]["total_routed_rows"]
        with self.assertRaises(ValueError):
            P.reconcile(fresh, missing, fresh)
        wrong_type = copy.deepcopy(fresh)
        wrong_type["f01"]["unmatched_count"] = float(fresh["f01"]["unmatched_count"])
        with self.assertRaises(ValueError):
            P.reconcile(fresh, wrong_type, fresh)

    # --- R4 negative controls: the F05 defect class ----------------------
    def test_symmetric_selected_call_deletion_refused(self):
        # F05 class: the same strictly matched selected call deleted from both
        # arms while the declared metadata still claims 40 calls per request.
        selected = set(self.selected_identities())
        rid, cid = next(key for key in self.matched_identities() if key in selected)
        self.delete_call_identity(rid, cid)
        run, data, report = self.run_cli()
        self.assert_gate_refusal(run, data, report,
                                 f"request_id={rid} declared grouped_calls=40")

    def test_symmetric_nonselected_call_deletion_refused(self):
        rid, cid = self.nonselected_identities()[0]
        self.delete_call_identity(rid, cid)
        run, data, report = self.run_cli()
        self.assert_gate_refusal(run, data, report,
                                 f"request_id={rid} declared grouped_calls=40")

    def test_declared_vs_actual_call_count_refused(self):
        for declared in (479, 481):
            for arm in ("A1", "B1"):
                path = self.evidence / arm / "observer.json"
                path.write_bytes((NATIVE / arm / "observer.json").read_bytes())
                self.mutate(lambda obs, n=declared: obs.update(call_count=n), arm)
            run, data, report = self.run_cli()
            self.assert_gate_refusal(run, data, report, "declared call_count")

    def test_incomplete_prefill_refused(self):
        self.mutate(lambda obs: obs["prefills"][-1].update(complete=False))
        run, data, report = self.run_cli()
        self.assert_gate_refusal(run, data, report, "complete=False")

    def test_nonzero_dropped_calls_refused(self):
        self.mutate(lambda obs: obs["prefills"][-1].update(dropped_calls=1))
        run, data, report = self.run_cli()
        self.assert_gate_refusal(run, data, report, "dropped_calls=1")

    def test_duplicate_prefill_identity_refused(self):
        def duplicate(obs):
            obs["prefills"][-1]["request_id"] = obs["prefills"][0]["request_id"]
        self.mutate(duplicate, "A1")
        self.mutate(duplicate, "B1")
        run, data, report = self.run_cli()
        self.assert_gate_refusal(run, data, report,
                                 "duplicate prefill identity request_id=1")

    def test_missing_measured_request_refused(self):
        def drop_last(obs):
            obs["prefills"] = [p for p in obs["prefills"] if p["request_id"] != 12]
        self.mutate(drop_last, "A1")
        self.mutate(drop_last, "B1")
        run, data, report = self.run_cli()
        self.assert_gate_refusal(run, data, report,
                                 "missing required measured requests [12]")

    def test_gate_refusal_preserves_publication_targets(self):
        # Covered inside assert_gate_refusal (sentinel + committed bytes stay
        # untouched); this control isolates the publication-side guarantee for
        # a symmetric selected-call deletion.
        rid, cid = self.matched_identities()[0]
        self.delete_call_identity(rid, cid)
        run, data, report = self.run_cli()
        self.assert_gate_refusal(run, data, report, f"request_id={rid}")
        archive = self.base / "targets-archive"
        archive.mkdir()
        committed = archive / "offline_analysis_results.json"
        report_copy = archive / "offline_analysis_report.txt"
        committed.write_bytes((HERE / "offline_analysis_results.json").read_bytes())
        report_copy.write_bytes(b"unrelated target\n")
        with self.assertRaisesRegex(ValueError, "publication refused"):
            P.qualify(self.evidence, archive, regenerate=True)
        self.assertEqual(committed.read_bytes(),
                         (HERE / "offline_analysis_results.json").read_bytes())
        self.assertEqual(report_copy.read_bytes(), b"unrelated target\n")

    def test_r3_baseline_accepts_symmetric_deletion_r4_refuses(self):
        rid, cid = self.matched_identities()[0]
        self.delete_call_identity(rid, cid)
        # Independently confirmed defect F05: the R3 production code accepts
        # the symmetric omission as a complete result.
        self.script = self.base / "r3.py"
        self.script.write_bytes(subprocess.check_output(
            ["git", "show", f"{R3_BASELINE}:"
                            "c/campaigns/c32_02a/offline_analysis.py"], cwd=ROOT))
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(data["status"], "complete")
        self.assertNotIn("completeness", data)
        # The R4 gate refuses the same evidence.
        self.script = HERE / "offline_analysis.py"
        run, data, report = self.run_cli()
        self.assert_gate_refusal(run, data, report,
                                 f"request_id={rid} declared grouped_calls=40")

    def test_selfconsistent_fixture_passes_gate_but_publication_refused(self):
        # Synthetic fixture integrity is not native authenticity: a disposable
        # fixture rewritten to be internally self-consistent passes the gate
        # and the CLI, but publication remains anchored to the frozen native
        # evidence and refuses regeneration from the fixture. The last call
        # identity of a request is deleted so the remaining identities stay
        # contiguous at 1..grouped_calls, satisfying the full observer contract.
        rid, cid = next(key for key in self.matched_identities() if key[1] == 40)
        self.delete_call_identity(rid, cid)

        def rewrite(obs):
            obs["call_count"] = len(obs["calls"])
            for p in obs["prefills"]:
                if p["request_id"] == rid:
                    p["grouped_calls"] -= 1
                    p["recorded_calls"] -= 1
        self.mutate(rewrite, "A1")
        self.mutate(rewrite, "B1")
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(data["status"], "complete")
        self.assertEqual(data["completeness"]["status"], "verified")
        archive = self.base / "anchor-archive"
        archive.mkdir()
        sentinel = archive / "offline_analysis_results.json"
        sentinel.write_text("preserved")
        committed_before = (HERE / "offline_analysis_results.json").read_bytes()
        with self.assertRaisesRegex(ValueError,
                                    "not the authorized native evidence"):
            P.qualify(self.evidence, archive, regenerate=True)
        self.assertEqual(sentinel.read_text(), "preserved")
        self.assertEqual(list(archive.iterdir()), [sentinel])
        self.assertEqual((HERE / "offline_analysis_results.json").read_bytes(),
                         committed_before)

    # --- R5 negative controls: F05-A incomplete-call enforcement -----------
    def set_incomplete(self, rid, cid, value):
        """F05-A fixture: set the per-call incomplete indicator of one B1
        call; value=None deletes the indicator entirely."""
        path = self.evidence / "B1/observer.json"
        obs = json.loads(path.read_text())
        for r in obs["calls"]:
            if (r["request_id"], r["call_id"]) == (rid, cid):
                if value is None:
                    del r["incomplete"]
                else:
                    r["incomplete"] = value
                break
        else:
            self.fail(f"call identity {(rid, cid)} not found in B1 observer")
        path.write_text(json.dumps(obs))

    def assert_incomplete_refusal(self, run, data, report, rid, cid):
        self.assert_gate_refusal(run, data, report,
                                 "incomplete indicator != false")
        violations = " ".join(data["completeness"]["violations"])
        # Diagnostic counters and the refusal reason agree: the cited count
        # is exactly the counter and names the offending identity.
        self.assertIn(f"B1: 1 call record(s) with incomplete indicator "
                      f"!= false", violations)
        self.assertIn(str((rid, cid)), violations)
        arms = data["completeness"]["arms"]
        self.assertEqual(arms["B1"]["incomplete_call_records"], 1)
        self.assertEqual(arms["A1"]["incomplete_call_records"], 0)

    def test_incomplete_call_true_refused(self):
        selected = set(self.selected_identities())
        rid, cid = next(key for key in self.matched_identities() if key in selected)
        self.set_incomplete(rid, cid, True)
        run, data, report = self.run_cli()
        self.assert_incomplete_refusal(run, data, report, rid, cid)

    def test_missing_incomplete_indicator_refused(self):
        selected = set(self.selected_identities())
        rid, cid = next(key for key in self.matched_identities() if key in selected)
        self.set_incomplete(rid, cid, None)
        run, data, report = self.run_cli()
        self.assert_incomplete_refusal(run, data, report, rid, cid)

    # --- R5 controls: F05-B independent native-evidence authority ----------
    def write_authority(self, doc, name="authority.json"):
        path = self.base / name
        path.write_text(json.dumps(doc))
        return path

    def test_authority_inventory_controls(self):
        frozen = json.loads(P.AUTHORITY.read_text())
        # The exact F05-B finding: an incomplete inventory containing only
        # A0/request_map.json.
        incomplete = self.write_authority(
            {"schema": 1, "inputs": {"A0/request_map.json":
                                     frozen["inputs"]["A0/request_map.json"]}},
            "incomplete-authority.json")
        with self.assertRaisesRegex(ValueError, "inventory missing="):
            P.anchor(NATIVE, incomplete)
        # Additional entries are rejected as well.
        extra = self.write_authority({"schema": 1, "inputs": dict(
            frozen["inputs"], **{"B1/extra.json":
                                 frozen["inputs"]["B1/observer.json"]})},
            "extra-authority.json")
        with self.assertRaisesRegex(ValueError, "additional="):
            P.anchor(NATIVE, extra)
        # Malformed digests (non-hex, uppercase, wrong length, non-string).
        for i, bad in enumerate(("not-a-digest", "F" * 64, "0" * 63, 12345)):
            malformed = self.write_authority({"schema": 1, "inputs": dict(
                frozen["inputs"], **{"B1/identity.json": bad})},
                f"malformed-{i}.json")
            with self.assertRaisesRegex(ValueError, "malformed"):
                P.anchor(NATIVE, malformed)
        # An unreadable authority cannot authorize anything.
        with self.assertRaisesRegex(ValueError, "unreadable"):
            P.anchor(NATIVE, self.base / "absent-authority.json")
        # Authentic authority still requires authentic bytes: a mutated
        # on-disk evidence file is refused.
        self.mutate(lambda obs: obs["calls"][0].update(incomplete=True))
        with self.assertRaisesRegex(ValueError, "not the authorized native evidence"):
            P.anchor(self.evidence)
        # Missing evidence files are refused too.
        with self.assertRaisesRegex(ValueError, "not the authorized native evidence"):
            P.anchor(self.base / "absent-evidence")

    def r4_publication(self):
        """Load the exact published R4 publication module for defect control."""
        source = subprocess.check_output(
            ["git", "show", f"{R4_BASELINE}:c/campaigns/c32_02a/publication.py"],
            cwd=ROOT)
        path = self.base / "r4_publication.py"
        path.write_bytes(source)
        spec = importlib.util.spec_from_file_location("r4_publication", path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        return module

    def test_r4_baseline_anchor_accepts_forged_inventory_r5_refuses(self):
        # Mutate B1/observer.json while A0/request_map.json stays genuine.
        self.mutate(lambda obs: obs["calls"][0].update(cache_slot=[991, 992]))
        r4 = self.r4_publication()
        # The exact F05-B finding: the R4 "authority" was the derived result
        # being regenerated; an inventory listing only A0/request_map.json
        # cannot observe the mutation and was accepted (exit 0 regeneration).
        forged = {"input_sha256": {"A0/request_map.json":
                                   r4.digest(NATIVE / "A0/request_map.json")}}
        forged_path = self.base / "forged-results.json"
        forged_path.write_text(json.dumps(forged))
        self.assertIsNone(r4.anchor(self.evidence, forged_path))
        # R5 refuses the mutated evidence against the frozen authority...
        with self.assertRaisesRegex(ValueError,
                                    "not the authorized native evidence"):
            P.anchor(self.evidence)
        # ...and refuses the same self-serving inventory as an authority.
        r5_forged = self.write_authority(
            {"schema": 1, "inputs": forged["input_sha256"]}, "r5-forged.json")
        with self.assertRaisesRegex(ValueError, "inventory missing="):
            P.anchor(self.evidence, r5_forged)

    def test_authentic_native_evidence_authority_accepted(self):
        # The frozen authority accepts the authentic native evidence and
        # authorizes exactly the seven required input identities.
        inputs = P.anchor(NATIVE)
        self.assertEqual(sorted(inputs), sorted(P.REQUIRED_INPUTS))
        self.assertEqual(inputs, json.loads(P.AUTHORITY.read_text())["inputs"])
        for name, expected in inputs.items():
            self.assertEqual(P.digest(NATIVE / name), expected)

    def test_anchor_refusal_preserves_publication_targets(self):
        # A structurally complete but non-native fixture passes the gate and
        # the CLI (exit 0, complete), yet the frozen authority refuses
        # regeneration and every existing target stays byte-identical.
        self.mutate(lambda obs: obs["calls"][0].update(nonempty_groups=
            obs["calls"][0]["nonempty_groups"] + 1))
        run, data, report = self.run_cli()
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(data["status"], "complete")
        self.assertEqual(data["completeness"]["status"], "verified")
        archive = self.base / "authority-archive"
        archive.mkdir()
        committed = archive / "offline_analysis_results.json"
        report_copy = archive / "offline_analysis_report.txt"
        committed.write_bytes((HERE / "offline_analysis_results.json").read_bytes())
        report_copy.write_bytes(b"unrelated target\n")
        results_before = (HERE / "offline_analysis_results.json").read_bytes()
        report_before = (HERE / "offline_analysis_report.txt").read_bytes()
        authority_before = P.AUTHORITY.read_bytes()
        with self.assertRaisesRegex(ValueError,
                                    "not the authorized native evidence"):
            P.qualify(self.evidence, archive, regenerate=True)
        self.assertEqual(committed.read_bytes(), results_before)
        self.assertEqual(report_copy.read_bytes(), b"unrelated target\n")
        self.assertEqual((HERE / "offline_analysis_results.json").read_bytes(),
                         results_before)
        self.assertEqual((HERE / "offline_analysis_report.txt").read_bytes(),
                         report_before)
        # Regeneration never rewrites its own evidence authority.
        self.assertEqual(P.AUTHORITY.read_bytes(), authority_before)


if __name__ == "__main__":
    unittest.main()
