#!/usr/bin/env python3
"""E2.5R2R1 focused deterministic qualification controls.

Component-level only. The fixture is synthetic and is not retained production
evidence or admitted by the accepted export descriptor.
"""
from __future__ import annotations

import unittest

import e25r2_dependency_fixture as F
import e25_integrated_qualification as Q


class E25R2DeterministicQualificationControls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.report = F.run()

    def test_01_dependency_direction_binds_to_actual_edge_payload(self):
        edge = self.report["dependency_scenario"]["edges"][0]
        self.assertEqual(edge, {"predecessor_task_id": 10,
                                 "successor_task_id": 20,
                                 "edge_type": "DATA", "observed": True})
        self.assertTrue(self.report["validator_results"]["dependency_relationship_qualified"])

    def test_02_shared_parent_is_not_dependency(self):
        scenario = self.report["scenarios"]["shared_parent"]
        self.assertEqual(scenario["edges"], [])
        self.assertEqual(scenario["states"]["110"], [1, 2])
        self.assertEqual(scenario["states"]["120"], [1, 2])

    def test_03_temporal_order_is_not_dependency(self):
        scenario = self.report["scenarios"]["temporal"]
        self.assertEqual(scenario["edges"], [])
        self.assertEqual(scenario["states"]["210"], [1, 2, 6])
        self.assertEqual(scenario["states"]["220"], [1, 2, 6])

    def test_04_two_tasks_become_ready_before_assignment(self):
        scenario = self.report["scenarios"]["ready_pair"]
        self.assertEqual(scenario["states"]["310"], [1, 2])
        self.assertEqual(scenario["states"]["320"], [1, 2])

    def test_05_one_ready_task_is_assigned_while_other_remains_ready(self):
        scenario = self.report["scenarios"]["assigned_while_ready"]
        self.assertEqual(scenario["states"]["410"], [1, 2, 3, 4])
        self.assertEqual(scenario["states"]["420"], [1, 2])

    def test_06_created_without_ready_is_unavailable_not_inferred(self):
        scenario = self.report["scenarios"]["created_without_ready"]
        self.assertEqual(scenario["states"]["510"], [1])
        self.assertNotIn(2, scenario["states"]["510"])

    def test_07_assignment_without_ready_is_preserved_without_inference(self):
        scenario = self.report["scenarios"]["assignment_without_ready"]
        self.assertEqual(scenario["states"]["610"], [1, 3])
        self.assertNotIn(2, scenario["states"]["610"])

    def test_08_missing_edge_fails_relationship_closed(self):
        self.assertEqual(self.report["missing_edge_scenario"]["edges"], [])
        self.assertTrue(self.report["validator_results"]["missing_edge_relationship_unqualified"])

    def test_09_corrupt_identity_cannot_redefine_expectation(self):
        self.assertTrue(self.report["validator_results"]["corrupt_identity_or_sequence_control_failed"])

    def test_11_failed_qualification_with_zero_blockers_fails_closed(self):
        verdict = Q.phase_verdict({"required_control": False}, [], True)
        self.assertFalse(verdict["campaign_execution_success"])
        self.assertFalse(verdict["technical_phase_qualified"])

    def test_12_failed_evidence_integrity_fails_closed(self):
        verdict = Q.phase_verdict({"required_control": True}, [], False)
        self.assertTrue(verdict["campaign_execution_success"])
        self.assertFalse(verdict["evidence_integrity_ok"])
        self.assertFalse(verdict["technical_phase_qualified"])
        self.assertFalse(verdict["eligible_for_independent_review"])

    def test_10_scope_does_not_claim_production_or_scheduler_intelligence(self):
        self.assertFalse(self.report["production_evidence"])
        self.assertFalse(self.report["scheduler_intelligence_claimed"])
        self.assertFalse(self.report["production_ready_observed"])
        self.assertFalse(self.report["production_assigned_observed"])


if __name__ == "__main__":
    unittest.main()
