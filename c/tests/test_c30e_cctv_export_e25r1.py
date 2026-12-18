#!/usr/bin/env python3
"""E2.5R1 focused negative controls for accepted campaign authority reuse.

These controls do not parse unittest prose and do not implement a second
qualification verdict.  They exercise the E2.5R1 integration of the accepted
E2.4DR1R1 required-inventory and fail-closed completeness interfaces.
"""
from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

import e24d_campaign as CAMP
import e25_integrated_qualification as E25


class E25R1AcceptedAuthorityIntegrationControls(unittest.TestCase):
    def _inventory(self):
        return CAMP.required_control_inventory()

    def _payload(self, **overrides):
        payload = {
            "exit_status": 0,
            "tests_run": E25.CONTROL_COUNT,
            "failures": 0,
            "errors": 0,
            "skipped": 0,
        }
        payload.update(overrides)
        return payload

    def test_01_complete_inventory_passes_through_accepted_authority(self):
        inventory = self._inventory()
        status = {raw[0]: "PASS" for raw in inventory.values()}
        verdict = E25.qualify_control_authority(self._payload(), status, inventory)
        self.assertTrue(verdict["ok"])
        self.assertEqual(verdict["required_controls"]["required_controls"], 231)
        self.assertTrue(verdict["required_controls"]["complete"])

    def test_02_all_skipped_never_qualifies(self):
        inventory = self._inventory()
        status = {raw[0]: "SKIP" for raw in inventory.values()}
        verdict = E25.qualify_control_authority(
            self._payload(skipped=231), status, inventory)
        self.assertFalse(verdict["ok"])
        self.assertFalse(verdict["required_controls"]["complete"])

    def test_03_missing_failed_errored_and_ambiguous_never_qualify(self):
        inventory = self._inventory()
        identities = [raw[0] for raw in inventory.values()]
        for outcome in ("FAIL", "ERROR"):
            status = {raw[0]: "PASS" for raw in inventory.values()}
            status[identities[0]] = outcome
            verdict = E25.qualify_control_authority(
                self._payload(failures=1 if outcome == "FAIL" else 0,
                              errors=1 if outcome == "ERROR" else 0),
                status, inventory)
            self.assertFalse(verdict["ok"])

        status = {raw[0]: "PASS" for raw in inventory.values()}
        del status[identities[0]]
        verdict = E25.qualify_control_authority(self._payload(), status, inventory)
        self.assertFalse(verdict["ok"])

        ambiguous = dict(inventory)
        ambiguous["base.ambiguous"] = ["base.ambiguous", "base.ambiguous.copy"]
        status = {raw[0]: "PASS" for raw in inventory.values()}
        status["base.ambiguous"] = "PASS"
        status["base.ambiguous.copy"] = "PASS"
        verdict = E25.qualify_control_authority(
            self._payload(tests_run=232), status, ambiguous)
        self.assertFalse(verdict["ok"])

    def test_04_existing_evidence_destination_is_rejected_byte_identically(self):
        with tempfile.TemporaryDirectory() as td:
            evidence = Path(td) / "existing"
            evidence.mkdir()
            original = b'{"invalid_baseline":true}\n'
            target = evidence / "baseline.json"
            target.write_bytes(original)
            before = {p.relative_to(evidence): p.read_bytes()
                      for p in evidence.rglob("*") if p.is_file()}
            status = E25.main(["e25_integrated_qualification.py",
                                "--baseline", "0" * 40,
                                "--evidence-dir", str(evidence)])
            self.assertEqual(status, 2)
            after = {p.relative_to(evidence): p.read_bytes()
                     for p in evidence.rglob("*") if p.is_file()}
            self.assertEqual(after, before)
            self.assertEqual(target.read_bytes(), original)


if __name__ == "__main__":
    unittest.main()
