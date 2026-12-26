"""Model-free qualification of the C32-01B executable runner."""
import contextlib
import io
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
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.campaign = Path(self.temp.name) / "campaign"
        self.identity = {"stable": {"fixture": "pinned"}}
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
            "preflight": lambda: {"stable": {"fixture": "pinned"}, "arm": arm},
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
        self.assertFalse(analysis["criteria"]["thresholds_provisional"] is False)
        self.assertIsNone(r.state(self.campaign)[0])

    def test_cache_mismatches_are_retained_not_paired(self):
        for arm in r.ORDER:
            self.run_arm(arm, mismatch=(arm == "B1"))
        analysis = json.loads((self.campaign / "analysis.json").read_text())
        self.assertEqual(len(analysis["mismatches"]), 1)
        self.assertEqual(analysis["mismatches"][0]["fields"], ["cache_pre_resident"])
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
        os.environ["C32_TEST_SUBSTITUTE_ENGINE"] = "1"
        try:
            with self.assertRaises(r.Refusal):
                r.real_spec("A0")["preflight"]()
        finally:
            os.environ.pop("C32_TEST_SUBSTITUTE_ENGINE", None)

    def test_f04_resource_monitoring_recorded(self):
        self.run_arm("A0")
        res_pre = json.loads((self.campaign / "A0/resources_pre.json").read_text())
        res_post = json.loads((self.campaign / "A0/resources_post.json").read_text())
        self.assertIn("rss_bytes", res_pre)
        self.assertIn("rss_bytes", res_post)
        outcome = json.loads((self.campaign / "A0/outcome.json").read_text())
        self.assertIn("resources", outcome)


if __name__ == "__main__":
    unittest.main(verbosity=2)
