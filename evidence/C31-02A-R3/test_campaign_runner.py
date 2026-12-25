#!/usr/bin/env python3
"""Exercise the actual C31-02A-R3 campaign runner with real harmless gateway,
engine and client subprocesses. No model, no network, synthetic records."""
import json
import os
import sys
import tempfile
import unittest
from pathlib import Path

import campaign_runner as r

FIX = Path(__file__).with_name("fixture.py").resolve()


class Tests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.c = Path(self.temp.name) / "campaign"
        r.init(self.c, "fixture")

    def spec(self, mode="ok", client="ok", restored=True, identity="same"):
        return dict(
            gateway=[sys.executable, str(FIX), "gateway", mode],
            client=[sys.executable, str(FIX), "client", client],
            cwd=FIX.parent,
            env=dict(os.environ, PYTHONDONTWRITEBYTECODE="1"),
            ready=lambda proc, p: "READY" in (p / "gateway.log").read_text(),
            restored=lambda: restored,
            preflight=lambda: {"identity": identity},
            window=30, shutdown=2, ready_timeout=.5,
            workload_hash=r.WORKLOAD_HASH,
            accepted_manifest=str(r.ACCEPTED_ARM_A),
        )

    def run_launch(self, **kw):
        return r.execute(self.c, self.spec(**kw), "fixture")

    def test_successful_single_launch(self):
        res = self.run_launch()
        self.assertTrue(res["ok"], res)
        self.assertEqual(res["gateway_exit"], 0)
        self.assertEqual(res["client_exit"], 0)
        self.assertEqual(res["engine_exit"], 0)
        self.assertTrue(res["restored"])
        self.assertEqual(res["classification"], "canonical_observer_enabled")
        self.assertEqual(res["observer"]["snapshots"], 1)
        self.assertEqual(res["observer"]["summary"]["emitted"], 1)
        # Manifest and ledger are consistent and verifiable.
        r.verify_attempt(self.c / "attempt")
        rows = [json.loads(l) for l in (self.c / "ledger.jsonl").read_text().splitlines()]
        self.assertEqual(rows[0], {"event": "init", "mode": "fixture", "budget": 1, "schema": 1})
        self.assertEqual([x["event"] for x in rows[1:]], ["reserve", "finish"])
        self.assertTrue(rows[2]["ok"])

    def test_second_launch_refusal(self):
        self.run_launch()
        with self.assertRaises(r.Refusal):
            self.run_launch()

    def test_interrupted_reservation(self):
        r.append(self.c, {"event": "reserve", "time": 1})
        with self.assertRaises(r.Refusal):
            self.run_launch()

    def test_corrupt_ledger(self):
        ledger = self.c / "ledger.jsonl"
        ledger.write_text("broken\n")
        with self.assertRaises(ValueError):
            self.run_launch()
        self.assertEqual(ledger.read_text(), "broken\n")

    def test_existing_campaign_refusal(self):
        (self.c / "attempt").mkdir()
        with self.assertRaises(r.Refusal):
            self.run_launch()

    def test_init_existing_campaign(self):
        other = Path(self.temp.name) / "existing"
        other.mkdir()
        with self.assertRaises(FileExistsError):
            r.init(other, "fixture")

    def test_executable_identity_mismatch(self):
        with tempfile.NamedTemporaryFile() as f:
            f.write(b"not the observer binary")
            f.flush()
            with self.assertRaises(r.Refusal):
                r.check_identities(observer=Path(f.name))

    def test_gateway_failure(self):
        res = self.run_launch(mode="early_exit")
        self.assertFalse(res["ok"])
        self.assertEqual(res["gateway_exit"], 7)
        with self.assertRaises(r.Refusal):
            self.run_launch()

    def test_readiness_timeout(self):
        res = self.run_launch(mode="never_ready")
        self.assertFalse(res["ok"])
        self.assertIn("readiness timeout", res["error"])

    def test_engine_failure(self):
        res = self.run_launch(mode="engine_fail")
        self.assertFalse(res["ok"])
        self.assertEqual(res["gateway_exit"], 0)
        self.assertIn("engine failure", res["error"])

    def test_client_failure(self):
        res = self.run_launch(client="client_fail")
        self.assertFalse(res["ok"])
        self.assertEqual(res["client_exit"], 9)

    def test_missing_observer_summary(self):
        res = self.run_launch(mode="observer_missing")
        self.assertFalse(res["ok"])
        self.assertIn("c31_opportunity_summary", res["error"])

    def test_invalid_observer_summary(self):
        res = self.run_launch(mode="observer_invalid")
        self.assertFalse(res["ok"])
        self.assertIn("invalid observer summary", res["error"])

    def test_duplicate_observer_summary(self):
        res = self.run_launch(mode="observer_duplicate")
        self.assertFalse(res["ok"])
        self.assertIn("c31_opportunity_summary", res["error"])

    def test_invalid_observer_snapshot(self):
        res = self.run_launch(mode="observer_bad_snapshot")
        self.assertFalse(res["ok"])
        self.assertIn("invalid observer snapshot", res["error"])

    def test_correctness_mismatch(self):
        res = self.run_launch(client="mismatch")
        self.assertFalse(res["ok"])
        self.assertIn("correctness mismatch", res["error"])

    def test_warm_request(self):
        res = self.run_launch(client="warm")
        self.assertFalse(res["ok"])
        self.assertIn("not cold", res["error"])

    def test_service_restoration_failure(self):
        res = self.run_launch(restored=False)
        self.assertFalse(res["ok"])
        self.assertFalse(res["restored"])

    def test_shutdown_failure(self):
        res = self.run_launch(mode="shutdown_fail")
        self.assertFalse(res["ok"])
        self.assertEqual(res["gateway_exit"], 8)

    def test_artifact_preservation(self):
        res = self.run_launch(client="client_fail")
        self.assertFalse(res["ok"])
        attempt = self.c / "attempt"
        self.assertTrue(attempt.is_dir())
        self.assertTrue((attempt / "outcome.json").is_file())
        self.assertTrue((attempt / "gateway.log").is_file())
        self.assertTrue((attempt / "client.log").is_file())
        self.assertTrue((attempt / "SHA256SUMS").is_file())
        r.verify_attempt(attempt)
        outcome = json.loads((attempt / "outcome.json").read_text())
        self.assertFalse(outcome["ok"])

    def test_no_manifest_self_reference(self):
        self.run_launch()
        for line in (self.c / "attempt" / "SHA256SUMS").read_text().splitlines():
            digest, name = line.split("  ", 1)
            self.assertNotEqual(name, "SHA256SUMS")
            self.assertEqual(digest, r.sha(self.c / "attempt" / name))

    def test_lock(self):
        with r.locked(self.c):
            with self.assertRaises(BlockingIOError):
                self.run_launch()


if __name__ == "__main__":
    unittest.main(verbosity=2)