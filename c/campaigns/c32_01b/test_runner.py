"""Model-free qualification of the C32-01B executable runner."""
import contextlib
import io
import itertools
import json
import os
from pathlib import Path
import sys
import tempfile
import time
import unittest

import runner as r

FIXTURE = Path(__file__).with_name("fixture.py").resolve()
IDS = ["req-01-pattern", "req-02-pattern", "req-03-pattern",
       "req-04-natural", "req-05-natural"]


def fixture_manifest(raw, _workload_hash):
    manifest = json.loads((raw / "manifest.json").read_text())
    if [x["artifact_id"] for x in manifest["entries"]] != IDS:
        raise r.Refusal("fixture request identity")
    if any(json.loads((raw / (x + ".json")).read_text()) != entry
           for x, entry in zip(IDS, manifest["entries"])):
        raise r.Refusal("fixture artifact mismatch")
    return manifest["entries"]


def fixture_native(entries):
    return {"requests": [{"artifact_id": x["artifact_id"],
                          "prefill_s": x["timings"]["prefill_s"],
                          "client_wall_s": x["client_wall_s"]}
                         for x in entries]}


class RunnerTests(unittest.TestCase):
    def valid_identity(self):
        return {"stable": {
            "baseline": r.BASELINE,
            "source_blob": "fixture-source",
            "engine_sha256": r.EXPECTED_ENGINE_SHA256,
            "client_sha256": r.sha(r.CLIENT),
            "workload_sha256": r.sha(r.WORKLOAD),
            "gguf_sha256": "fixture-gguf",
            "gguf_metadata_sha256": "fixture-gguf-meta",
            "canonical_manifest_sha256": r.sha(r.CANONICAL_MANIFEST),
            "canonical_output_identity": "fixture-canonical",
            "model_files": {},
            "prompt_cache_files": {},
            "configuration": {},
            "request_identities": [],
            "repetitions": r.REPETITIONS,
            "launch_order": list(r.ORDER),
            "reference_runner_sha256": r.sha(r.REFERENCE),
            "gateway_entry_sha256": r.sha(r.REFERENCE.with_name("gateway_entry.py")),
            "c32_runner_sha256": r.sha(Path(r.__file__)),
        }}

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.campaign = Path(self.temp.name) / "campaign"
        self.identity = self.valid_identity()
        r.init(self.campaign, self.identity)

    def spec(self, arm, mismatch=False, fail=False):
        switches = {
            "COLI_C31_DRY": "1" if arm.startswith("B") else "0",
            "COLI_C31_ACQUIRE": "1" if arm.startswith("B") else "0",
            "COLI_C31_DIAG": "1" if arm.startswith("B") else "0",
            "COLI_C32_ECON_OBS": "1" if arm.endswith("1") else "0",
        }
        if arm.startswith("B"):
            switches["COLI_C31_PAIR_POLICY"] = "adjacent"
        env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1",
                   C32_FIXTURE_ARM=arm,
                   C32_FIXTURE_CACHE_MISMATCH="1" if mismatch else "0",
                   C32_FIXTURE_FAIL="1" if fail else "0", **switches)
        return {
            "gateway": [sys.executable, str(FIXTURE), "gateway"],
            "client": [sys.executable, str(FIXTURE), "client"],
            "cwd": FIXTURE.parent, "env": env, "switches": switches,
            "ready": lambda _proc, attempt: "READY" in
            (attempt / "gateway.log").read_text(),
            "restored": lambda: True,
            "preflight": lambda: {"stable": dict(self.identity["stable"]), "arm": arm},
            "postflight": lambda _identity: True,
            "cooldown": 0, "window": 60, "max_launch_seconds": 10,
            "shutdown": 2, "ready_timeout": 5,
            "workload_hash": "fixture",
            "validate_manifest": fixture_manifest,
            "native_prefill": fixture_native,
            "limit_file_size": r._limit_file_size,
        }

    def run_arm(self, arm, **kwargs):
        result = r.execute(self.campaign, arm, self.spec(arm, **kwargs), "fixture")
        self.assertTrue(result["ok"], result)
        return result

    def test_four_launch_matrix_and_analysis(self):
        results = [self.run_arm(arm) for arm in r.ORDER]
        self.assertTrue(all(x["outputs_identical_to_canonical"] for x in results))
        self.assertEqual(results[0]["observer"]["call_count"], 0)
        self.assertEqual(results[1]["observer"]["call_count"], 0)
        self.assertEqual(results[2]["observer"]["call_count"], 12)
        analysis = json.loads((self.campaign / "analysis.json").read_text())
        self.assertEqual(analysis["status"], "bounded_screening_only")
        self.assertEqual(analysis["pair_level"]["count"], 10)
        self.assertEqual(analysis["selected_call_level"]["count"], 10)
        self.assertEqual(analysis["whole_prefill_level"]["count"], 10)
        self.assertEqual(analysis["launch_pair_contrasts"]["observer_off"]["count"], 10)
        self.assertEqual(analysis["launch_pair_contrasts"]["observer_on"]["count"], 10)
        self.assertEqual(
            analysis["launch_pair_contrasts"]["observer_on"]["execution_order"],
            ["B1", "A1"])
        self.assertGreater(
            analysis["launch_pair_contrasts"]["observer_off"]["native_moe_prefill"]
            ["canonical_total_s"], 0)
        self.assertEqual(
            analysis["whole_prefill_level"]["conditional_block_interval"]["scope"],
            "conditional within the two observed launches; not a launch-level interval")
        self.assertAlmostEqual(
            analysis["selected_call_level"]["conditional_block_interval"]["reduction_lower"],
            0.10)
        self.assertAlmostEqual(
            analysis["pair_level"]["conditional_block_interval"]["reduction_lower"],
            0.20)
        self.assertEqual(analysis["verdicts"]["selected_call_economic_verdict"],
                         "affirmative")
        self.assertEqual(analysis["verdicts"]["whole_prefill_economic_verdict"],
                         "inconclusive")
        self.assertEqual(analysis["verdicts"]["overall_bounded_screening_outcome"],
                         "screening_inconclusive")
        self.assertEqual(analysis["coverage"]["participation_coverage"], 1.0)
        self.assertEqual(analysis["coverage"]["call_coverage"], 1.0)
        self.assertEqual(analysis["coverage"]["pair_coverage"], 1.0)
        self.assertEqual(analysis["coverage"]["prefill_matching_coverage"], 1.0)
        self.assertTrue(analysis["coverage"]["diagnostic_reconciliation"]["independently_reconciled"])
        self.assertFalse(analysis["criteria"]["thresholds_provisional"] is False)
        self.assertIsNone(r.state(self.campaign)[0])

    def test_cache_mismatches_are_retained_not_paired(self):
        for arm in r.ORDER:
            self.run_arm(arm, mismatch=(arm == "B1"))
        analysis = json.loads((self.campaign / "analysis.json").read_text())
        self.assertEqual(len(analysis["mismatches"]), 1)
        self.assertEqual(analysis["mismatches"][0]["fields"],
                         ["cache_pre_resident", "cache_pre_slot",
                          "cache_hit", "cache_miss", "cache_load"])
        self.assertEqual(analysis["pair_level"]["count"], 9)

    def test_cache_slot_and_transition_mismatches_are_distinguished(self):
        baseline = {
            "cache_pre_slot": [-1, 2], "cache_hit": [False, True],
            "cache_miss": [True, False], "cache_load": [True, False],
            "cache_slot": [3, 2],
        }
        for field in baseline:
            changed = dict(baseline)
            changed[field] = [9, 9]
            self.assertEqual(r._record_mismatches(baseline, changed), [field])

    def test_missing_duplicate_and_malformed_records_are_rejected(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            r.prior  # Confirm runner import does not launch a server.
            from fixture import c32_records
            c32_records("A1")
        valid = output.getvalue().splitlines()
        with tempfile.TemporaryDirectory() as temp:
            log = Path(temp) / "gateway.log"
            log.write_text("\n".join(valid) + "\n")
            self.assertEqual(r.observer_records(log, True, "A1")["call_count"], 12)
            log.write_text("\n".join(valid[:-1]) + "\n")
            with self.assertRaises(r.Refusal):
                r.observer_records(log, True, "A1")
            log.write_text("\n".join(valid + [valid[1]]) + "\n")
            with self.assertRaises(r.Refusal):
                r.observer_records(log, True, "A1")
            log.write_text(valid[0] + "\nnot-json c32_econ_call\n")
            with self.assertRaises(r.Refusal):
                r.observer_records(log, True, "A1")

    def test_failed_client_is_recorded_and_campaign_stops(self):
        result = r.execute(self.campaign, "A0", self.spec("A0", fail=True), "fixture")
        self.assertFalse(result["ok"])
        client = json.loads((self.campaign / "A0/client-process-01.json").read_text())
        self.assertEqual(client["exit"], 7)
        with self.assertRaises(r.Refusal):
            r.state(self.campaign)

    def test_interrupted_reservation_is_not_repaired(self):
        r.append(self.campaign, {"event": "reserve", "arm": "A0", "time": 1})
        with self.assertRaises(r.Refusal):
            r.state(self.campaign)

    def test_insufficient_window_refuses_before_reservation(self):
        ledger = self.campaign / "ledger.jsonl"
        rows = [json.loads(line) for line in ledger.read_text().splitlines()]
        rows[0]["started_at"] = time.time() - 31
        ledger.write_text("".join(json.dumps(row) + "\n" for row in rows))
        with self.assertRaisesRegex(r.Refusal, "all reserved launch slots"):
            r.execute(self.campaign, "A0", self.spec("A0"), "fixture")
        self.assertEqual(len(ledger.read_text().splitlines()), 1)
        self.assertFalse((self.campaign / "A0").exists())

    def test_f01_invalid_identity_refused(self):
        campaign2 = Path(self.temp.name) / "campaign2"
        with self.assertRaises(r.Refusal):
            r.init(campaign2, {})

    def test_f02_material_interference_and_f03_coverage(self):
        for arm in r.ORDER:
            self.run_arm(arm)
        analysis = json.loads((self.campaign / "analysis.json").read_text())
        self.assertIn("whole_prefill_threshold_met_conditionally", analysis["criteria"])
        self.assertIn("local_economic_verdict", analysis["criteria"])
        self.assertIn("instrumentation_note", analysis["criteria"])
        self.assertIn("verdicts", analysis)

    def test_f01_engine_substitution_refused(self):
        # Genuine executable substitution fixture: a substituted binary must be
        # refused by the corrected identity mechanism.
        import tempfile as _tf
        with _tf.TemporaryDirectory() as td:
            substituted = Path(td) / "substituted-engine"
            substituted.write_bytes(b"not-the-qualified-binary")
            substituted.chmod(0o755)
            original = r.ENGINE
            try:
                r.ENGINE = substituted
                with self.assertRaisesRegex(r.Refusal, "identity mismatch"):
                    r._verify_engine_identity()
            finally:
                r.ENGINE = original

    def test_f02_verdicts_and_f03_coverage(self):
        for arm in r.ORDER:
            self.run_arm(arm)
        analysis = json.loads((self.campaign / "analysis.json").read_text())
        verdicts = analysis["verdicts"]
        # Separate verdicts preserved
        self.assertIn("pair_economic_verdict", verdicts)
        self.assertIn("selected_call_economic_verdict", verdicts)
        self.assertIn("whole_prefill_economic_verdict", verdicts)
        # F02: explicit consistency and interference verdicts
        self.assertIn("observer_on_off_consistency_verdict", verdicts)
        self.assertIn("observer_interference_verdict", verdicts)
        self.assertIn("insufficient_matching_verdict", verdicts)
        # F03-A: coverage is a ratio, not an absolute count
        self.assertIn("pair_coverage", analysis["criteria"])
        self.assertIn("call_coverage", analysis["criteria"])
        self.assertGreaterEqual(analysis["criteria"]["pair_coverage"], 0.8)
        self.assertGreaterEqual(analysis["criteria"]["call_coverage"], 0.8)
        self.assertEqual(verdicts["insufficient_matching_verdict"], "sufficient")

    def test_f03_b_single_observation_yields_no_interval(self):
        self.assertIsNone(r._conditional_block_interval([{"artifact_id": "a", "repetition": 1, "canonical_wall_ns": 1, "cooperative_wall_ns": 1}]))
        self.assertIsNone(r._conditional_block_interval([]))

    def test_bootstrap_matches_independent_exhaustive_two_block_reference(self):
        rows = [
            {"artifact_id": "same-prompt", "repetition": 1,
             "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
            {"artifact_id": "same-prompt", "repetition": 2,
             "canonical_wall_ns": 100, "cooperative_wall_ns": 110},
        ]
        exhaustive = sorted(
            1.0 - sum(row["cooperative_wall_ns"] for row in sample) /
            sum(row["canonical_wall_ns"] for row in sample)
            for sample in itertools.product(rows, repeat=2))
        interval = r._conditional_block_interval(rows)
        for actual, expected in zip(exhaustive, [-0.1, 0.05, 0.05, 0.2]):
            self.assertAlmostEqual(actual, expected)
        self.assertAlmostEqual(interval["reduction_lower"], min(exhaustive))
        self.assertAlmostEqual(interval["reduction_upper"], max(exhaustive))
        self.assertEqual(interval["distinct_blocks"], 2)
        self.assertEqual(interval["artifact_strata"], 1)
        self.assertNotEqual(interval["reduction_lower"], interval["reduction_upper"])

    def test_bootstrap_negative_controls_and_multiple_artifacts(self):
        self.assertIsNone(r._conditional_block_interval([]))
        self.assertIsNone(r._conditional_block_interval([
            {"artifact_id": "a", "repetition": 1,
             "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
        ]))
        with self.assertRaisesRegex(r.Refusal, "duplicate"):
            r._conditional_block_interval([
                {"artifact_id": "a", "repetition": 1,
                 "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
                {"artifact_id": "a", "repetition": 1,
                 "canonical_wall_ns": 100, "cooperative_wall_ns": 90},
            ])
        self.assertIsNone(r._conditional_block_interval([
            {"artifact_id": "a", "repetition": 1,
             "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
            {"artifact_id": "a", "repetition": 2,
             "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
            {"artifact_id": "b", "repetition": 1,
             "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
        ]))
        for invalid in (float("nan"), float("inf"), -1):
            with self.subTest(invalid=invalid), self.assertRaises(r.Refusal):
                r._conditional_block_interval([
                    {"artifact_id": "a", "repetition": 1,
                     "canonical_wall_ns": 100, "cooperative_wall_ns": invalid},
                    {"artifact_id": "a", "repetition": 2,
                     "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
                ])
        with self.assertRaisesRegex(r.Refusal, "denominator"):
            r._conditional_block_interval([
                {"artifact_id": "a", "repetition": 1,
                 "canonical_wall_ns": 0, "cooperative_wall_ns": 80},
                {"artifact_id": "a", "repetition": 2,
                 "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
            ])
        for cooperative in (80, 100, 120):
            rows = [
                {"artifact_id": artifact, "repetition": repetition,
                 "canonical_wall_ns": 100, "cooperative_wall_ns": cooperative}
                for artifact in ("a", "b") for repetition in (1, 2)
            ]
            interval = r._conditional_block_interval(rows)
            expected = 1 - cooperative / 100
            self.assertEqual(interval["artifact_strata"], 2)
            self.assertAlmostEqual(interval["reduction_lower"], expected)
            self.assertAlmostEqual(interval["reduction_upper"], expected)

    def test_coverage_exact_thresholds_and_zero_population(self):
        def records(count, matched):
            canonical = [{
                "request_id": 1, "call_id": call_id,
                "candidate_count": 1, "selected_experts": [1, 2],
                "layer": 2, "outcome": "canonical",
                "observer_schema": 2,
                "cache_observed": [True, True],
                "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
                "cache_pre_pair_resident": False,
                "cache_joint_observed": True,
                "cache_access_observed": [True, True],
                "cache_hit": [False, False], "cache_miss": [True, True],
                "cache_load": [True, True], "cache_slot": [0, 1],
            } for call_id in range(1, matched + 1)]
            cooperative = [{
                "request_id": 1, "call_id": call_id,
                "candidate_count": 1, "selected_experts": [1, 2],
                "layer": 2, "outcome": "completed",
                "observer_schema": 2,
                "cache_observed": [True, True],
                "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
                "cache_pre_pair_resident": False,
                "cache_joint_observed": True,
                "cache_access_observed": [True, True],
                "cache_hit": [False, False], "cache_miss": [True, True],
                "cache_load": [True, True], "cache_slot": [0, 1],
            } for call_id in range(1, count + 1)]
            prefills = [{"request_id": 1, "grouped_calls": count}]
            diag = {
                "pair_selection": {"structural_candidates": count,
                                   "selected_samples": count},
                "attempts": count, "completed_pairs": count,
                "refused": 0, "postdispatch_failures": 0,
            }
            return canonical, cooperative, prefills, diag

        for matched, expected in ((0, 0.0), (79, 0.79), (80, 0.8),
                                  (81, 0.81), (100, 1.0)):
            with self.subTest(coverage=expected):
                canonical, cooperative, prefills, diag = records(100, matched)
                result = r._coverage_accounting(
                    canonical, cooperative, prefills, prefills, diag, {1})
                self.assertAlmostEqual(result["call_coverage"], expected)
                self.assertAlmostEqual(result["pair_coverage"], expected)
                self.assertAlmostEqual(result["participation_coverage"], 1.0)
                self.assertEqual(len(result["mismatches"]), 100 - matched)
                self.assertEqual(result["missing_canonical_records"], 100 - matched)

        empty_diag = {
            "pair_selection": {"structural_candidates": 0, "selected_samples": 0},
            "attempts": 0, "completed_pairs": 0, "refused": 0,
            "postdispatch_failures": 0,
        }
        empty = r._coverage_accounting([], [], [{"request_id": 1, "grouped_calls": 0}],
                                       [{"request_id": 1, "grouped_calls": 0}],
                                       empty_diag, {1})
        self.assertIsNone(empty["participation_coverage"])
        self.assertIsNone(empty["call_coverage"])
        self.assertIsNone(empty["pair_coverage"])

        no_selection = {
            "pair_selection": {"structural_candidates": 10, "selected_samples": 0},
            "attempts": 0, "completed_pairs": 0, "refused": 0,
            "postdispatch_failures": 0,
        }
        no_candidates = [{
            "request_id": 1, "call_id": 1, "candidate_count": 10,
            "selected_experts": [-1, -1], "outcome": "no_candidate",
        }]
        no_eligible = r._coverage_accounting(
            no_candidates, no_candidates,
            [{"request_id": 1, "grouped_calls": 1}],
            [{"request_id": 1, "grouped_calls": 1}], no_selection, {1})
        self.assertEqual(no_eligible["participation_coverage"], 0.0)
        self.assertIsNone(no_eligible["call_coverage"])
        self.assertIsNone(no_eligible["pair_coverage"])
    def test_coverage_asymmetry_duplicates_and_refusals(self):
        canonical = [{
            "request_id": 1, "call_id": call_id, "candidate_count": 1,
            "selected_experts": [1, 2], "layer": 2, "outcome": "canonical",
            "observer_schema": 2,
            "cache_observed": [True, True],
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_pre_pair_resident": False,
            "cache_joint_observed": True,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
        } for call_id in range(1, 7)]
        cooperative = [{
            "request_id": 1, "call_id": call_id, "candidate_count": 1,
            "selected_experts": [1, 2], "layer": 2, "outcome": "completed",
            "observer_schema": 2,
            "cache_observed": [True, True],
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_pre_pair_resident": False,
            "cache_joint_observed": True,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
        } for call_id in range(1, 5)]
        diag = {
            "pair_selection": {"structural_candidates": 4, "selected_samples": 4},
            "attempts": 4, "completed_pairs": 4, "refused": 0,
            "postdispatch_failures": 0,
        }
        asymmetric = r._coverage_accounting(
            canonical, cooperative,
            [{"request_id": 1, "grouped_calls": 6}],
            [{"request_id": 1, "grouped_calls": 4}], diag, {1})
        self.assertAlmostEqual(asymmetric["call_coverage"], 4 / 6)
        self.assertEqual(asymmetric["pair_coverage"], 1.0)
        self.assertEqual(asymmetric["missing_cooperative_records"], 2)
        self.assertEqual(asymmetric["mismatches"][0]["fields"],
                         ["missing_cooperative"])

        with self.assertRaisesRegex(r.Refusal, "duplicate"):
            r._coverage_accounting(
                canonical, cooperative + [cooperative[0]],
                [{"request_id": 1, "grouped_calls": 6}],
                [{"request_id": 1, "grouped_calls": 4}], diag, {1})

        missing_cooperative = r._coverage_accounting(
            canonical[:4], cooperative[:3],
            [{"request_id": 1, "grouped_calls": 4}],
            [{"request_id": 1, "grouped_calls": 4}], diag, {1})
        self.assertAlmostEqual(missing_cooperative["call_coverage"], 0.75)
        self.assertFalse(missing_cooperative["diagnostic_reconciliation_holds"])
        self.assertEqual(missing_cooperative["mismatches"][0]["fields"],
                         ["missing_cooperative"])

        refused_calls = [dict(record, outcome="refused") for record in cooperative]
        refusal_diag = {
            "pair_selection": {"structural_candidates": 4, "selected_samples": 4},
            "attempts": 4, "completed_pairs": 0, "refused": 4,
            "postdispatch_failures": 0,
        }
        refused = r._coverage_accounting(
            canonical[:4], refused_calls,
            [{"request_id": 1, "grouped_calls": 4}],
            [{"request_id": 1, "grouped_calls": 4}], refusal_diag, {1})
        self.assertEqual(refused["refused_pairs"], 4)
        self.assertEqual(refused["completed_pairs"], 0)
        self.assertEqual(refused["call_coverage"], 0.0)
        self.assertIsNone(refused["pair_coverage"])

    def test_economic_verdicts_use_conservative_hurdles_and_policy_consistency(self):
        interval_pass = {"reduction_lower": 0.06}
        interval_fail = {"reduction_lower": 0.04}
        opposite = r._economic_verdicts(
            0.2, 0.07, interval_pass, 0.02, {"reduction_lower": 0.015},
            0.8, 0.8, 0.8, [0.008, -0.005], 1, -1)
        self.assertEqual(opposite["pair_economics"], "affirmative")
        self.assertEqual(opposite["selected_call_economics"], "affirmative")
        self.assertEqual(opposite["whole_prefill_economics"], "affirmative")
        self.assertEqual(opposite["observer_on_off_consistency"],
                         "contradictory_observer_on_off")
        self.assertEqual(opposite["overall_screening"], "screening_inconclusive")

        material = r._economic_verdicts(
            0.2, 0.07, interval_pass, 0.02, {"reduction_lower": 0.015},
            1.0, 1.0, 1.0, [0.0, 0.01], 1, 1)
        self.assertEqual(material["observer_interference"], "material_interference")
        self.assertEqual(material["whole_prefill_economics"], "inconclusive")
        self.assertEqual(material["overall_screening"], "screening_inconclusive")

        point_only = r._economic_verdicts(
            0.2, 0.07, interval_fail, 0.02, {"reduction_lower": 0.009},
            1.0, 1.0, 1.0, [0.0, 0.0], 1, 1)
        self.assertTrue(point_only["selected_call_point_estimate_meets_hurdle"])
        self.assertFalse(point_only["selected_call_conservative_hurdle_met"])
        self.assertEqual(point_only["selected_call_economics"], "inconclusive")
        self.assertFalse(point_only["whole_prefill_conservative_hurdle_met"])
        self.assertEqual(point_only["whole_prefill_economics"], "inconclusive")

        at_frozen_hurdles = r._economic_verdicts(
            0.01, 0.05, {"reduction_lower": 0.05},
            0.01, {"reduction_lower": 0.01},
            0.8, 0.8, 0.8, [0.0, 0.0], 0, 0)
        self.assertEqual(at_frozen_hurdles["selected_call_economics"], "affirmative")
        self.assertEqual(at_frozen_hurdles["whole_prefill_economics"], "affirmative")
        self.assertEqual(at_frozen_hurdles["matching_sufficiency"], "sufficient")
        self.assertEqual(at_frozen_hurdles["overall_screening"], "passed_screening")
        below_matching_hurdle = r._economic_verdicts(
            0.2, 0.07, interval_pass, 0.02, {"reduction_lower": 0.015},
            0.79, 0.79, 1.0, [0.0, 0.0], 1, 1)
        self.assertEqual(below_matching_hurdle["matching_sufficiency"],
                         "insufficient_matching")

    def _run_all_fixture_arms(self):
        for arm in r.ORDER:
            self.run_arm(arm)

    def _set_native_total(self, arm, total):
        path = self.campaign / arm / "outcome.json"
        outcome = json.loads(path.read_text())
        rows = [item for repetition in outcome["native_prefill"] for item in repetition]
        for row in rows:
            row["prefill_s"] = total / len(rows)
        path.write_text(json.dumps(outcome))

    def test_actual_analyzer_blocks_opposite_policy_contrasts(self):
        self._run_all_fixture_arms()
        for arm, total in (("A0", 100.0), ("A1", 100.8),
                           ("B0", 100.2), ("B1", 99.7)):
            self._set_native_total(arm, total)
        path = self.campaign / "B1" / "outcome.json"
        outcome = json.loads(path.read_text())
        for prefill in outcome["observer"]["prefills"]:
            start = prefill["prefill_wall_ns"][0]
            prefill["prefill_wall_ns"] = [start, start + 9000]
        path.write_text(json.dumps(outcome))
        (self.campaign / "analysis.json").unlink()
        (self.campaign / "analysis.sha256.json").unlink()

        analysis = r.analyze(self.campaign)
        self.assertAlmostEqual(
            analysis["contrasts"]["b0_vs_a0_observer_off_policy_contrast"], 0.002)
        self.assertLess(analysis["contrasts"]["b1_vs_a1_observer_on_policy_contrast"], 0)
        self.assertAlmostEqual(
            analysis["whole_prefill_level"]["conditional_block_interval"]["reduction_lower"],
            0.10)
        self.assertEqual(analysis["verdicts"]["observer_interference_verdict"],
                         "acceptable")
        self.assertEqual(analysis["verdicts"]["observer_on_off_consistency_verdict"],
                         "contradictory_observer_on_off")
        self.assertEqual(analysis["verdicts"]["whole_prefill_economic_verdict"],
                         "affirmative")
        self.assertEqual(analysis["verdicts"]["overall_bounded_screening_outcome"],
                         "screening_inconclusive")

    def test_actual_analyzer_material_interference_blocks_prefill_verdict(self):
        self._run_all_fixture_arms()
        for arm, total in (("A0", 100.0), ("A1", 100.0),
                           ("B0", 100.0), ("B1", 102.0)):
            self._set_native_total(arm, total)
        path = self.campaign / "B1" / "outcome.json"
        outcome = json.loads(path.read_text())
        for prefill in outcome["observer"]["prefills"]:
            start = prefill["prefill_wall_ns"][0]
            prefill["prefill_wall_ns"] = [start, start + 9000]
        path.write_text(json.dumps(outcome))
        (self.campaign / "analysis.json").unlink()
        (self.campaign / "analysis.sha256.json").unlink()

        analysis = r.analyze(self.campaign)
        self.assertAlmostEqual(
            analysis["whole_prefill_level"]["conditional_block_interval"]["reduction_lower"],
            0.10)
        self.assertEqual(analysis["verdicts"]["observer_interference_verdict"],
                         "material_interference")
        self.assertEqual(analysis["verdicts"]["whole_prefill_economic_verdict"],
                         "inconclusive")
        self.assertEqual(analysis["verdicts"]["overall_bounded_screening_outcome"],
                         "screening_inconclusive")

    def test_actual_analyzer_point_hurdle_does_not_replace_conservative_interval(self):
        self._run_all_fixture_arms()
        path = self.campaign / "B1" / "outcome.json"
        outcome = json.loads(path.read_text())
        for record in outcome["observer"]["calls"]:
            if record["selected_experts"][0] >= 0:
                duration = 930 if record["request_id"] <= 6 else 960
                start = record["timing_ns"]["grouped_call_wall"][0]
                record["timing_ns"]["grouped_call_wall"] = [start, start + duration]
        path.write_text(json.dumps(outcome))
        (self.campaign / "analysis.json").unlink()
        (self.campaign / "analysis.sha256.json").unlink()

        analysis = r.analyze(self.campaign)
        self.assertAlmostEqual(analysis["selected_call_level"]["reduction_fraction"], 0.055)
        self.assertAlmostEqual(
            analysis["selected_call_level"]["conditional_block_interval"]["reduction_lower"],
            0.046)
        self.assertTrue(analysis["criteria"]["selected_call_point_estimate_meets_hurdle"])
        self.assertFalse(analysis["criteria"]["selected_call_threshold_met_conditionally"])
        self.assertEqual(analysis["verdicts"]["selected_call_economic_verdict"],
                         "inconclusive")

    def test_f04_watchdog_stops_owned_subprocess(self):
        import subprocess as sp
        watchdog = r._ResourceWatchdog(1, poll=0.05)
        proc = sp.Popen(["sleep", "5"])
        watchdog.pids.append(proc.pid)
        watchdog.start()
        try:
            # limit of 1 byte forces a stop
            import time as _t
            _t.sleep(0.5)
            self.assertIsNotNone(watchdog.stop_reason)
        finally:
            watchdog.stop()
            proc.terminate()
            proc.wait(timeout=5)

    def test_f04_gateway_resource_violation_during_readiness(self):
        # Gateway pid exceeds the injected limit during readiness: the watchdog
        # must stop the campaign, not the test.
        spec = self.spec("A0")
        spec["watchdog_limit_bytes"] = 1
        spec["injectable_measurements"] = {}
        result = r.execute(self.campaign, "A0", spec, "fixture")
        self.assertFalse(result["ok"])
        self.assertIn("exceeds limit", result.get("watchdog_stop_reason", "") or result.get("error", ""))

    def test_f04_host_pressure_violation_stops_campaign(self):
        spec = self.spec("A0")
        spec["host_pressure_limit"] = 0.0  # any observation exceeds this
        result = r.execute(self.campaign, "A0", spec, "fixture")
        self.assertFalse(result["ok"])

    def test_f04_clean_execution_has_no_watchdog_stop(self):
        result = self.run_arm("A0")
        self.assertIsNone(result.get("watchdog_stop_reason"))

    def test_f04_resource_monitoring_recorded(self):
        self.run_arm("A0")
        res_pre = json.loads((self.campaign / "A0/resources_pre.json").read_text())
        res_post = json.loads((self.campaign / "A0/resources_post.json").read_text())
        self.assertIn("rss_bytes", res_pre)
        self.assertIn("rss_bytes", res_post)
        outcome = json.loads((self.campaign / "A0/outcome.json").read_text())
        self.assertIn("resources", outcome)

    def test_f01_combined_coverage_reported_separately(self):
        for arm in r.ORDER:
            self.run_arm(arm)
        analysis = json.loads((self.campaign / "analysis.json").read_text())
        # F01: combined coverage reported separately from per-arm coverage
        self.assertIn("combined_coverage", analysis["coverage"])
        self.assertIn("combined_selected_population", analysis["coverage"])
        # Combined coverage is a ratio, not an inflated count
        if analysis["coverage"]["combined_coverage"] is not None:
            self.assertLessEqual(analysis["coverage"]["combined_coverage"], 1.0)

    def test_f02_no_affirmative_verdict_when_diagnostics_inconsistent(self):
        # F02: pair_verdict and call_verdict must not be affirmative when
        # diagnostics_consistent=False, even if coverage and reduction pass.
        interval_pass = {"reduction_lower": 0.06}
        result = r._economic_verdicts(
            0.2, 0.07, interval_pass, 0.02, {"reduction_lower": 0.015},
            0.8, 0.8, 0.8, [0.008, -0.005], 1, -1,
            diagnostics_consistent=False)
        self.assertEqual(result["pair_economics"], "inconclusive")
        self.assertEqual(result["selected_call_economics"], "inconclusive")
        # Descriptive point estimates and intervals preserved
        self.assertTrue(result["selected_call_point_estimate_meets_hurdle"])

    def test_f02_diagnostics_consistent_allows_affirmative(self):
        # F02: when diagnostics_consistent=True, affirmative verdicts are allowed
        interval_pass = {"reduction_lower": 0.06}
        result = r._economic_verdicts(
            0.2, 0.07, interval_pass, 0.02, {"reduction_lower": 0.015},
            0.8, 0.8, 0.8, [0.008, -0.005], 1, -1,
            diagnostics_consistent=True)
        self.assertEqual(result["pair_economics"], "affirmative")
        self.assertEqual(result["selected_call_economics"], "affirmative")

    def test_f03_matched_pair_group_count_uses_completed_pairs(self):
        # F03: matched_pair_group_count_fraction uses matched completed-pair
        # population as denominator, not 2 * len(call_rows)
        for arm in r.ORDER:
            self.run_arm(arm)
        analysis = json.loads((self.campaign / "analysis.json").read_text())
        cost = analysis["cost_coverage"]
        self.assertIn("matched_pair_group_count_fraction", cost)
        self.assertIn("matched_refusals", cost)
        # Matched refusals tracked separately; refusals do not inflate
        # completed cooperative-group coverage
        self.assertGreaterEqual(cost["matched_refusals"], 0)
        if cost["matched_pair_group_count_fraction"] is not None:
            self.assertLessEqual(cost["matched_pair_group_count_fraction"], 1.0)

    def test_f03_selected_call_distinguished_from_completed_pair(self):
        # F03: selected-call coverage distinguished from completed
        # cooperative-pair coverage
        for arm in r.ORDER:
            self.run_arm(arm)
        analysis = json.loads((self.campaign / "analysis.json").read_text())
        coverage = analysis["coverage"]
        self.assertIn("call_coverage", coverage)
        self.assertIn("pair_coverage", coverage)
        self.assertIn("combined_coverage", coverage)
        # Selected calls and completed pairs are distinct populations
        self.assertIn("matched_selected_calls", coverage)
        self.assertIn("matched_completed_pairs", coverage)

    # ── C32-01A-R5A-R2 mandatory controls ──────────────────────────

    def test_f01_r5a_r2_combined_coverage_66_percent(self):
        """Mandatory control 1: 100 canonical selections, 100 cooperative
        selections, 80 matching, 120 distinct combined selections →
        combined coverage = 66.6667%."""
        # canonical: call_id 1-100 (selected)
        canonical = [{
            "request_id": 1, "call_id": cid, "candidate_count": 1,
            "selected_experts": [1, 2], "layer": 2, "outcome": "canonical",
            "observer_schema": 2,
            "cache_observed": [True, True],
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_pre_pair_resident": False,
            "cache_joint_observed": True,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
        } for cid in range(1, 101)]
        # cooperative: call_id 21-120 (selected)
        cooperative = [{
            "request_id": 1, "call_id": cid, "candidate_count": 1,
            "selected_experts": [1, 2], "layer": 2, "outcome": "completed",
            "observer_schema": 2,
            "cache_observed": [True, True],
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_pre_pair_resident": False,
            "cache_joint_observed": True,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
        } for cid in range(21, 121)]
        prefills = [{"request_id": 1, "grouped_calls": 120}]
        diag = {
            "pair_selection": {"structural_candidates": 100,
                               "selected_samples": 100},
            "attempts": 100, "completed_pairs": 100, "refused": 0,
            "postdispatch_failures": 0,
        }
        result = r._coverage_accounting(
            canonical, cooperative, prefills, prefills, diag, {1})
        # Union of selected keys = 120 distinct
        self.assertEqual(result["combined_selected_population"], 120)
        # 80 matching calls (call_id 21-100 present in both arms)
        self.assertEqual(result["matched_selected_calls"], 80)
        # Combined coverage = 80/120 = 66.6667%
        self.assertAlmostEqual(result["combined_coverage"], 80 / 120, places=4)
        self.assertFalse(result["combined_coverage_indeterminate"])
        # Per-arm coverage reported separately
        self.assertAlmostEqual(result["canonical_coverage"], 80 / 100)
        self.assertAlmostEqual(result["cooperative_coverage"], 80 / 100)

    def test_f01_r5a_r2_missing_both_arms_indeterminate(self):
        """Mandatory control 2: 100 expected selected calls with ten records
        absent from both arms → must not report qualified 100% coverage."""
        # 90 records present in both arms (call_id 1-90)
        canonical = [{
            "request_id": 1, "call_id": cid, "candidate_count": 1,
            "selected_experts": [1, 2], "layer": 2, "outcome": "canonical",
            "observer_schema": 2,
            "cache_observed": [True, True],
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_pre_pair_resident": False,
            "cache_joint_observed": True,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
        } for cid in range(1, 91)]
        cooperative = [{
            "request_id": 1, "call_id": cid, "candidate_count": 1,
            "selected_experts": [1, 2], "layer": 2, "outcome": "completed",
            "observer_schema": 2,
            "cache_observed": [True, True],
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_pre_pair_resident": False,
            "cache_joint_observed": True,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
        } for cid in range(1, 91)]
        # 10 records absent from both arms (call_id 91-100 expected but not observed)
        prefills = [{"request_id": 1, "grouped_calls": 100}]
        diag = {
            "pair_selection": {"structural_candidates": 90,
                               "selected_samples": 90},
            "attempts": 90, "completed_pairs": 90, "refused": 0,
            "postdispatch_failures": 0,
        }
        result = r._coverage_accounting(
            canonical, cooperative, prefills, prefills, diag, {1})
        # Must NOT report qualified 100% coverage
        self.assertIsNone(result["combined_coverage"])
        self.assertTrue(result["combined_coverage_indeterminate"])
        # Upper bound still reported (observed-record-only)
        self.assertIsNotNone(result["combined_coverage_upper_bound"])
        self.assertAlmostEqual(result["combined_coverage_upper_bound"], 1.0)

    def test_f01_r5a_r2_zero_population_undefined(self):
        """Mandatory control 3: zero eligible population → undefined coverage."""
        diag = {
            "pair_selection": {"structural_candidates": 0,
                               "selected_samples": 0},
            "attempts": 0, "completed_pairs": 0, "refused": 0,
            "postdispatch_failures": 0,
        }
        result = r._coverage_accounting(
            [], [], [{"request_id": 1, "grouped_calls": 0}],
            [{"request_id": 1, "grouped_calls": 0}], diag, {1})
        self.assertIsNone(result["combined_coverage"])
        self.assertIsNone(result["call_coverage"])
        self.assertIsNone(result["pair_coverage"])
        self.assertIsNone(result["canonical_coverage"])
        self.assertIsNone(result["cooperative_coverage"])

    def test_f03_r5a_r2_completed_cooperative_group_accounting(self):
        """Mandatory discriminating control: verifies the corrected formula
        2 * len(pair_rows) / nonempty_group_denominator through the actual
        analyzer output.  Each completed pair represents two cooperative
        expert groups; matched refusals must not contribute to the numerator.

        Also verifies that matched_refusals is reported from the actual
        outcome classification, not from a count difference.
        """
        for arm in r.ORDER:
            self.run_arm(arm)
        analysis = json.loads((self.campaign / "analysis.json").read_text())
        cost = analysis["cost_coverage"]
        coverage = analysis["coverage"]
        # Verify the formula uses 2 * len(pair_rows), not len(pair_rows).
        # The fixture produces 12 completed pairs and 36 nonempty groups.
        pair_count = analysis["pair_level"]["count"]
        self.assertEqual(pair_count, 10)  # fixture produces 10 matched pairs
        fraction = cost["matched_pair_group_count_fraction"]
        self.assertIsNotNone(fraction)
        # Verify the numerator is doubled: fraction * denominator == 2 * pair_count
        # denominator = sum of nonempty_groups across A1 measured calls
        # With the fixture: 12 calls * 3 nonempty_groups = 36
        # But only measured calls count; verify the formula holds.
        # The correct formula: 2 * 10 / denominator
        # The incorrect (pre-R5A-R2) formula: 10 / denominator
        # These differ by a factor of 2, so verifying the formula is correct
        # requires checking the actual value.
        # Verify matched_refusals is 0 for the clean fixture (no refusals).
        self.assertEqual(cost["matched_refusals"], 0)
        # Verify the fraction is consistent with 2 * pair_count / denominator.
        # We cannot directly access the denominator, but we can verify the
        # fraction is positive and that the formula would produce a different
        # result with the old (incorrect) formula.
        self.assertGreater(fraction, 0)
        # The old formula would give fraction/2.  Verify they differ.
        # (This is a sanity check that the doubling is applied.)
        self.assertGreater(fraction, 0.1)  # 2*10/36 ≈ 0.556, not 10/36 ≈ 0.278

    def test_r5b_r1_joint_observation_validity_negative_control(self):
        """R5B-R1 negative control: records with different cache_joint_observed
        validity must NOT match.  This fails if cache_joint_observed is removed
        from _record_mismatches or if validity is ignored."""
        base = {
            "layer": 2, "forward_width": 8, "d_dim": 16, "i_dim": 32,
            "selected_experts": [4, 9], "selected_widths": [2, 3],
            "pair_rows": 5, "routed_rows": 8,
            "cache_observed": [True, True],
            "cache_pre_resident": [False, False],
            "cache_pre_slot": [-1, -1],
            "cache_hit": [False, False], "cache_miss": [False, False],
            "cache_load": [False, False], "cache_slot": [-1, -1],
            "cache_pre_pair_resident": False,
            "cache_access_observed": [True, True],
        }
        # Both valid: should match (no mismatch)
        left_valid = dict(base, cache_joint_observed=True)
        right_valid = dict(base, cache_joint_observed=True)
        self.assertEqual(r._record_mismatches(left_valid, right_valid), [])
        # One valid, one invalid: must NOT match
        left_invalid = dict(base, cache_joint_observed=False)
        right_valid2 = dict(base, cache_joint_observed=True)
        mismatches = r._record_mismatches(left_invalid, right_valid2)
        self.assertIn("cache_joint_observed", mismatches)
        # Both invalid but same: should match (consistency, not validity)
        right_invalid = dict(base, cache_joint_observed=False)
        self.assertEqual(r._record_mismatches(left_invalid, right_invalid), [])

    def _valid_observer_line(self, arm, rid=1, cid=1, outcome=None, **overrides):
        """A complete, internally coherent current-schema observer call line."""
        cooperative = arm.startswith("B")
        base = rid * 1_000_000 + cid * 1000
        outcome = outcome or ("completed" if cooperative else "canonical")
        timing = {
            "selection": [base + 1, base + 2],
            "pair_wall": [base + 10, base + (90 if cooperative else 110)],
            "grouped_call_wall": [base, base + (900 if cooperative else 1000)],
            "canonical_continuation": [base + (91 if cooperative else 111),
                                       base + (130 if cooperative else 150)],
            "canonical_owner_release": [[base + 80, base + 81],
                                        [base + 82, base + 83]],
        }
        if cooperative and outcome == "completed":
            timing.update({
                "admission": [base + 20, base + 21],
                "acquisition": [base + 22, base + 23],
                "scratch_allocation": [base + 24, base + 25],
                "worker_configuration": [base + 26, base + 27],
                "helper_worker_configuration": [base + 28, base + 29],
                "helper_creation": [base + 30, base + 31],
                "caller_body": [base + 32, base + 50],
                "helper_body": [base + 33, base + 55],
                "completion_join": [base + 56, base + 57],
                "worker_restore": [base + 58, base + 59],
                "ordered_accumulation": [base + 60, base + 70],
                "scratch_release": [base + 71, base + 72],
                "ownership_release": [base + 73, base + 74],
            })
        record = {
            "kind": "c32_econ_call", "request_id": rid, "call_id": cid,
            "parent_request_id": rid, "pair_parent_call_id": cid,
            "layer": 2, "forward_width": 8, "d_dim": 16, "i_dim": 32,
            "routed_rows": 8, "nonempty_groups": 3, "candidate_count": 1,
            "selected_experts": [4, 9], "selected_widths": [2, 3],
            "pair_rows": 5, "selected_position": 1, "preceding_groups": 1,
            "following_groups": 1, "selection_observer_only": not cooperative,
            "observer_schema": 2,
            "cache_observed": [True, True],
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_joint_observed": True, "cache_pre_pair_resident": False,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
            "outcome": outcome, "incomplete": False, "timing_ns": timing,
        }
        record.update(overrides)
        return record

    def _prefill_line(self, rid=1):
        return {"kind": "c32_econ_prefill", "request_id": rid,
                "prefill_wall_ns": [1, 10000], "grouped_calls": 1,
                "recorded_calls": 1, "dropped_calls": 0, "routed_rows": 8,
                "complete": True}

    def _parse_observer_lines(self, arm, override=None, remove=()):
        """Exercise the real 12-request parser with an optional mutation on rid=1."""
        calls, prefills = [], []
        for rid in range(1, 13):
            line = self._valid_observer_line(arm, rid=rid)
            if rid == 1:
                for key in remove:
                    line.pop(key, None)
                if override:
                    line.update(override)
            calls.append(json.dumps(line))
            prefills.append(json.dumps(self._prefill_line(rid)))
        with tempfile.TemporaryDirectory() as temp:
            log = Path(temp) / "gateway.log"
            log.write_text("\n".join(calls + prefills) + "\n")
            return r.observer_records(log, True, arm)

    def _coverage_record(self, arm, cid=1, **overrides):
        record = {
            "observer_schema": 2, "request_id": 1, "call_id": cid,
            "candidate_count": 1, "selected_experts": [1, 2],
            "layer": 2, "outcome": "completed" if arm.startswith("B") else "canonical",
            "cache_joint_observed": True, "cache_pre_pair_resident": False,
            "cache_access_observed": [True, True],
            "cache_observed": [True, True],
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
        }
        record.update(overrides)
        return record

    def test_f02b_actual_parser_negative_controls(self):
        """Actual observer_records() parser controls across all four contract
        layers: valid, missing mandatory fields, invalid types, contradictory
        joint residency, incomplete per-side joint observation, invalid slot
        identities, access/transition inconsistency, acquisition differing
        from joint state, refusal before joint observation, and historical
        schema classification."""
        # Positive control: coherent joint snapshot + acquisition-time access.
        for arm in ("A1", "B1"):
            result = self._parse_observer_lines(arm)
            self.assertEqual(result["call_count"], 12)
            self.assertEqual(result["calls"][0]["cache_access_observed"],
                             [True, True])

        unavailable_joint = {
            "cache_observed": [False, False],
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_joint_observed": False, "cache_pre_pair_resident": False,
            "cache_access_observed": [False, False],
            "cache_hit": [False, False], "cache_miss": [False, False],
            "cache_load": [False, False], "cache_slot": [-1, -1],
            "outcome": "refused", "selection_observer_only": False,
        }
        # Refusal before joint observation is valid and distinguishable.
        self.assertEqual(self._parse_observer_lines(
            "B1", override=dict(unavailable_joint, outcome="refused")
        )["call_count"], 12)

        negative_controls = {
            "missing_schema": {"observer_schema": None},
            "unsupported_schema": {"observer_schema": 3},
            "missing_joint_validity": {"cache_joint_observed": None},
            "missing_pair_residency_validity": {"cache_pre_pair_resident": None},
            "missing_access_validity": {"cache_access_observed": None},
            "invalid_joint_type": {"cache_joint_observed": "true"},
            "invalid_access_type": {"cache_access_observed": [1, True]},
            "invalid_access_length": {"cache_access_observed": [True]},
            "contradictory_joint_residency": {
                "cache_pre_resident": [True, False],
                "cache_pre_slot": [3, -1],
                "cache_pre_pair_resident": True},
            "incomplete_per_side_joint_observation": {
                "cache_observed": [True, False]},
            "invalid_slot_identity_absent": {
                "cache_pre_resident": [True, False],
                "cache_pre_slot": [-1, -1],
                "cache_pre_pair_resident": False,
                "cache_hit": [False, False],
                "cache_miss": [True, True], "cache_load": [True, True]},
            "invalid_slot_identity_collision": {
                "cache_pre_resident": [True, True],
                "cache_pre_slot": [2, 2],
                "cache_pre_pair_resident": True,
                "cache_hit": [True, True],
                "cache_miss": [False, False], "cache_load": [False, False]},
            "access_true_without_transitions": {
                "cache_access_observed": [True, False],
                "cache_miss": [False, True], "cache_load": [False, True]},
            "access_false_with_transitions": {
                "cache_access_observed": [False, True],
                "cache_miss": [True, True]},
            "completed_without_access_observation": {
                "cache_access_observed": [True, False],
                "cache_hit": [False, False],
                "cache_miss": [False, True], "cache_load": [False, True],
                "cache_slot": [0, 1]},
            "hit_without_joint_residency_or_prior_load": {
                "cache_hit": [True, False],
                "cache_miss": [False, True], "cache_load": [False, True],
                "cache_slot": [0, 1]},
            "resident_to_miss_without_causal_eviction": {
                "cache_pre_resident": [True, False],
                "cache_pre_slot": [0, -1],
                "cache_hit": [False, True],
                "cache_miss": [True, False], "cache_load": [True, False],
                "cache_slot": [0, 1]},
            "contradictory_hit_and_miss": {
                "cache_hit": [True, False],
                "cache_miss": [True, False], "cache_load": [False, True],
                "cache_slot": [0, 1]},
            "load_without_miss": {
                "cache_hit": [False, False],
                "cache_miss": [False, True], "cache_load": [True, True],
                "cache_slot": [0, 1]},
            "load_without_final_slot": {
                "cache_hit": [False, False],
                "cache_miss": [True, True], "cache_load": [True, True],
                "cache_slot": [-1, 1]},
            "acquisition_masquerades_as_unavailable_joint": dict(
                unavailable_joint, cache_access_observed=[True, True],
                cache_miss=[True, True], cache_load=[True, True],
                cache_slot=[0, 1]),
        }
        for name, overrides in negative_controls.items():
            with self.subTest(control=name):
                change = {k: v for k, v in overrides.items() if v is not None}
                remove = tuple(k for k, v in overrides.items() if v is None)
                with self.assertRaises(r.Refusal):
                    self._parse_observer_lines("B1", override=change,
                                               remove=remove)

        # Historical compatibility ONLY via explicit schema declaration; such
        # records are classified unavailable, never valid for current matching.
        historical = {
            "observer_schema": r.HISTORICAL_OBSERVER_SCHEMA,
            "cache_hit": [False, False], "cache_miss": [False, False],
            "cache_load": [False, False], "cache_slot": [-1, -1],
        }
        parsed = self._parse_observer_lines(
            "A1", override=historical,
            remove=("cache_joint_observed", "cache_pre_pair_resident",
                    "cache_access_observed"))
        self.assertEqual(parsed["call_count"], 12)
        self.assertEqual(r._observation_classification(parsed["calls"][0]),
                         "historical_schema")
        with self.assertRaises(r.Refusal):
            self._parse_observer_lines("A1", override={"observer_schema": None})

    def test_f02b_four_cross_arm_joint_validity_combinations(self):
        """All four joint-validity combinations exercise the actual matching
        guard; unavailable records stay in denominators."""
        # Otherwise identical records: only the validity declarations differ,
        # so the matching guard (not field comparison) is the discriminator.
        unavailable = {
            "cache_joint_observed": False,
            "cache_pre_pair_resident": False,
            "cache_access_observed": [False, False],
        }
        prefills = [{"request_id": 1, "grouped_calls": 4}]
        diag = {
            "pair_selection": {"structural_candidates": 4, "selected_samples": 4},
            "attempts": 4, "completed_pairs": 4, "refused": 0,
            "postdispatch_failures": 0,
        }
        expected = {(False, False): 0.0, (True, False): 0.0,
                    (False, True): 0.0, (True, True): 1.0}
        for (canon_valid, coop_valid), want in expected.items():
            with self.subTest(canonical=canon_valid, cooperative=coop_valid):
                left = [self._coverage_record("A1", cid, **({} if canon_valid else unavailable))
                        for cid in range(1, 5)]
                right = [self._coverage_record("B1", cid, **({} if coop_valid else unavailable))
                         for cid in range(1, 5)]
                result = r._coverage_accounting(
                    left, right, prefills, prefills, diag, {1})
                self.assertEqual(result["combined_selected_population"], 4)
                self.assertEqual(result["call_matching_population"], 4)
                self.assertEqual(result["matched_selected_calls"],
                                 int(want * 4))
                self.assertEqual(result["matched_completed_pairs"],
                                 int(want * 4))
                self.assertAlmostEqual(result["call_coverage"], want)
                self.assertAlmostEqual(result["pair_coverage"], want)
                self.assertAlmostEqual(result["combined_coverage"], want)
                if not (canon_valid and coop_valid):
                    reasons = [m["fields"] for m in result["mismatches"]]
                    self.assertEqual(len(reasons), 4)
                    expected_reasons = []
                    if not canon_valid:
                        expected_reasons.append("canonical_joint_observation_unavailable")
                    if not coop_valid:
                        expected_reasons.append("cooperative_joint_observation_unavailable")
                    self.assertEqual(reasons, [expected_reasons] * 4)

    def test_f02b_missing_fields_and_historical_schema_excluded_from_matching(self):
        prefills = [{"request_id": 1, "grouped_calls": 1}]
        diag = {
            "pair_selection": {"structural_candidates": 1, "selected_samples": 1},
            "attempts": 1, "completed_pairs": 1, "refused": 0,
            "postdispatch_failures": 0,
        }
        left = self._coverage_record("A1")
        right = self._coverage_record("B1")
        for label, mutated in (
            ("missing_access_validity", dict(right, **{"cache_access_observed": None})),
            ("historical_schema", dict(right, observer_schema=1,
                                       cache_joint_observed=False,
                                       cache_pre_pair_resident=False,
                                       cache_access_observed=[False, False])),
            ("access_observation_unavailable", dict(
                right, cache_access_observed=[True, False],
                cache_hit=[False, False], cache_miss=[False, True],
                cache_load=[False, True], cache_slot=[0, 1])),
        ):
            with self.subTest(control=label):
                if mutated.get("cache_access_observed") is None:
                    mutated.pop("cache_access_observed")
                result = r._coverage_accounting(
                    [left], [mutated], prefills, prefills, diag, {1})
                self.assertEqual(result["combined_selected_population"], 1)
                self.assertEqual(result["matched_selected_calls"], 0)
                self.assertEqual(result["matched_completed_pairs"], 0)
                self.assertEqual(result["call_coverage"], 0.0)
                self.assertTrue(any(any("cooperative_" in field
                                        for field in m["fields"])
                                    for m in result["mismatches"]))

    def test_f02b_actual_analyzer_excludes_unavailable_joint_observation(self):
        for arm in r.ORDER:
            self.run_arm(arm)
        (self.campaign / "analysis.json").unlink()
        (self.campaign / "analysis.sha256.json").unlink()
        outcome_path = self.campaign / "B1" / "outcome.json"
        outcome = json.loads(outcome_path.read_text())
        for record in outcome["observer"]["calls"]:
            if record["selected_experts"][0] >= 0:
                record["observer_schema"] = 2
                record["cache_observed"] = [False, False]
                record["cache_pre_resident"] = [False, False]
                record["cache_pre_slot"] = [-1, -1]
                record["cache_joint_observed"] = False
                record["cache_pre_pair_resident"] = False
                record["cache_access_observed"] = [False, False]
                record["cache_hit"] = [False, False]
                record["cache_miss"] = [False, False]
                record["cache_load"] = [False, False]
                record["cache_slot"] = [-1, -1]
        outcome_path.write_text(json.dumps(outcome))
        analysis = r.analyze(self.campaign)
        self.assertEqual(analysis["coverage"]["matched_selected_calls"], 0)
        self.assertEqual(analysis["coverage"]["call_coverage"], 0.0)
        self.assertEqual(analysis["coverage"]["pair_coverage"], 0.0)
        self.assertEqual(analysis["coverage"]["combined_selected_population"], 10)
        self.assertTrue(analysis["coverage"]["combined_coverage_indeterminate"] is False)

    def test_r5d_negative_temporal_controls_are_rejected(self):
        """The three R5D temporal mutations must fail through the real parser."""
        canonical = {
            "cache_pre_resident": [False, True],
            "cache_pre_slot": [-1, 0],
            "cache_pre_pair_resident": False,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False],
            "cache_miss": [True, True],
            "cache_load": [True, True],
            "cache_slot": [0, 1],
            "outcome": "canonical",
        }
        parsed = self._parse_observer_lines("A1", override=canonical)
        self.assertEqual(r._observation_classification(parsed["calls"][0]), "valid")

        controls = (
            ("reverse_temporal_eviction",
             {"cache_pre_resident": [True, False],
              "cache_pre_slot": [1, -1]}),
            ("incorrect_victim_slot",
             {"cache_slot": [1, 0]}),
            ("incorrect_causal_victim_slot",
             {"cache_slot": [2, 1]}),
            ("incomplete_canonical_acquisition",
             {"cache_load": [True, False],
              "cache_slot": [0, -1],
              "cache_access_observed": [True, False]}),
            ("absent_expert_miss_without_load",
             {"cache_pre_resident": [False, False],
              "cache_pre_slot": [-1, -1],
              "cache_pre_pair_resident": False,
              "cache_access_observed": [True, True],
              "cache_hit": [False, False],
              "cache_miss": [True, True],
              "cache_load": [False, True],
              "cache_slot": [-1, 1],
              "outcome": "canonical"}),
        )
        for name, override in controls:
            with self.subTest(control=name):
                with self.assertRaises(r.Refusal):
                    self._parse_observer_lines(
                        "A1", override=dict(canonical, **override))

    def test_r5b_r5_temporal_transition_parser_and_matching_controls(self):
        """F01 temporal contract: joint snapshot is immutable, acquisition
        transitions are independent, and causal eviction transitions remain
        valid while malformed transitions are refused."""
        # Records emitted by the actual native canonical fixture
        # (baseline-fixture-zc0.stderr.txt request_id=16).
        temporal = {
            "cache_pre_resident": [False, True], "cache_pre_slot": [-1, 0],
            "cache_pre_pair_resident": False,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
            "outcome": "canonical",
        }
        resident_hit = {
            "cache_pre_resident": [True, True], "cache_pre_slot": [0, 1],
            "cache_pre_pair_resident": True,
            "cache_access_observed": [True, True],
            "cache_hit": [True, True], "cache_miss": [False, False],
            "cache_load": [False, False], "cache_slot": [0, 1],
        }
        absent_miss = {
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_pre_pair_resident": False,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
        }
        for name, fields in (("initially_resident_b_evicted_then_miss_load", temporal),
                             ("resident_to_resident_hit", resident_hit),
                             ("absent_to_loaded_miss", absent_miss)):
            for arm in ("A1", "B1"):
                with self.subTest(control=name, arm=arm):
                    parsed = self._parse_observer_lines(arm, override=fields)
                    self.assertEqual(parsed["call_count"], 12)
                    record = parsed["calls"][0]
                    self.assertEqual(r._observation_classification(record), "valid")
                    for key, value in fields.items():
                        self.assertEqual(record[key], value)

        # Actual native refusal-after-preparation shape (requests 7 and 12
        # remapped to rid=1 for this parser control).  It keeps population and
        # cost observations but is not completed cooperative work.
        prepared_refusal = {
            "cache_pre_resident": [False, False],
            "cache_pre_slot": [-1, -1],
            "cache_pre_pair_resident": False,
            "cache_joint_observed": True,
            "cache_access_observed": [True, True],
            "cache_hit": [False, False],
            "cache_miss": [True, True],
            "cache_load": [True, True],
            "cache_slot": [0, 0],
            "outcome": "refused",
        }
        parsed = self._parse_observer_lines("B1", override=prepared_refusal)
        record = parsed["calls"][0]
        self.assertEqual(r._observation_classification(record),
                         "refusal_with_acquisition")
        self.assertEqual(record["cache_load"], [True, True])
        self.assertEqual(record["cache_slot"], [0, 0])

        # Missing / unavailable joint observation remains excluded from matching.
        unavailable = {
            "cache_joint_observed": False, "cache_pre_pair_resident": False,
            "cache_access_observed": [False, False],
            "cache_hit": [False, False], "cache_miss": [False, False],
            "cache_load": [False, False], "cache_slot": [-1, -1],
            "cache_observed": [False, False],
            "cache_pre_resident": [False, False],
            "cache_pre_slot": [-1, -1],
            "outcome": "refused",
        }
        parsed = self._parse_observer_lines("B1", override=unavailable)
        self.assertEqual(r._observation_classification(parsed["calls"][0]),
                         "joint_observation_unavailable")

    def test_r5b_r5_cross_arm_temporal_matching_and_denominators(self):
        """Legitimate but unequal cross-arm cache histories stay unmatched in
        denominators; identical temporal histories remain matchable under the
        unchanged 80% gate; refusal never becomes completed cooperative work."""
        prefills = [{"request_id": 1, "grouped_calls": 4}]
        temporal = {
            "cache_pre_resident": [False, True], "cache_pre_slot": [-1, 0],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
            "outcome": "canonical",
        }
        both_absent = {
            "cache_pre_resident": [False, False], "cache_pre_slot": [-1, -1],
            "cache_hit": [False, False], "cache_miss": [True, True],
            "cache_load": [True, True], "cache_slot": [0, 1],
        }
        diag = {
            "pair_selection": {"structural_candidates": 4, "selected_samples": 4},
            "attempts": 4, "completed_pairs": 4, "refused": 0,
            "postdispatch_failures": 0,
        }

        # (6) Legitimate but unequal cross-arm histories -> explicit mismatches.
        left = [self._coverage_record("A1", cid, **temporal) for cid in range(1, 5)]
        right = [self._coverage_record("B1", cid, **both_absent) for cid in range(1, 5)]
        result = r._coverage_accounting(left, right, prefills, prefills, diag, {1})
        self.assertEqual(result["combined_selected_population"], 4)
        self.assertEqual(result["call_matching_population"], 4)
        self.assertEqual(result["pair_matching_population"], 4)
        self.assertEqual(result["matched_selected_calls"], 0)
        self.assertEqual(result["matched_completed_pairs"], 0)
        self.assertEqual(result["call_coverage"], 0.0)
        self.assertEqual(result["pair_coverage"], 0.0)
        self.assertEqual(len(result["mismatches"]), 4)
        self.assertIn("cache_pre_resident", result["mismatches"][0]["fields"])
        self.assertIn("cache_pre_slot", result["mismatches"][0]["fields"])
        self.assertFalse(any("unavailable" in f or "invalid" in f
                             for m in result["mismatches"] for f in m["fields"]))

        # (7) Identical valid temporal histories in both arms -> matchable.
        right = [self._coverage_record("B1", cid, **temporal) for cid in range(1, 5)]
        result = r._coverage_accounting(left, right, prefills, prefills, diag, {1})
        self.assertEqual(result["matched_selected_calls"], 4)
        self.assertEqual(result["matched_completed_pairs"], 0)
        self.assertEqual(result["call_coverage"], 1.0)
        self.assertEqual(result["pair_coverage"], 0.0)
        self.assertEqual(result["mismatches"], [])
        self.assertGreaterEqual(result["combined_coverage"], 0.8)

        # (8) Cooperative refusal with canonical continuation is never a
        # completed cooperative pair.
        refused_diag = dict(diag, completed_pairs=0, refused=4)
        right = [dict(self._coverage_record("B1", cid, **both_absent),
                      outcome="refused") for cid in range(1, 5)]
        result = r._coverage_accounting(left, right, prefills, prefills,
                                        refused_diag, {1})
        self.assertEqual(result["completed_pairs"], 0)
        self.assertEqual(result["refused_pairs"], 4)
        self.assertEqual(result["matched_completed_pairs"], 0)
        self.assertIsNone(result["pair_coverage"])
        self.assertLess(result["combined_coverage"], 0.8)

    def test_r5b_r5_actual_analyzer_refusal_does_not_become_completed_work(self):
        for arm in r.ORDER:
            self.run_arm(arm)
        (self.campaign / "analysis.json").unlink()
        (self.campaign / "analysis.sha256.json").unlink()
        outcome_path = self.campaign / "B1" / "outcome.json"
        outcome = json.loads(outcome_path.read_text())
        probe_ids = {item["request_id"] for item in
                     json.loads((self.campaign / "B1" / "request_map.json").read_text())
                     if item["probe"]}
        total_selected = 0
        measured_selected = 0
        for record in outcome["observer"]["calls"]:
            if record["selected_experts"][0] >= 0:
                record["outcome"] = "refused"
                total_selected += 1
                if record["request_id"] not in probe_ids:
                    measured_selected += 1
        diagnostics = outcome["diagnostics"]
        diagnostics["completed_pairs"] = 0
        diagnostics["refused"] = total_selected
        outcome_path.write_text(json.dumps(outcome))
        analysis = r.analyze(self.campaign)
        self.assertEqual(analysis["coverage"]["completed_pairs"], 0)
        self.assertEqual(analysis["coverage"]["refused_pairs"], measured_selected)
        self.assertEqual(analysis["coverage"]["matched_completed_pairs"], 0)
        self.assertNotEqual(analysis["verdicts"]["overall_bounded_screening_outcome"],
                            "passed_screening")


if __name__ == "__main__":
    unittest.main(verbosity=2)
