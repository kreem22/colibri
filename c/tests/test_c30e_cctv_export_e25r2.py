#!/usr/bin/env python3
"""E2.5R2R1/E2.6A focused deterministic qualification controls.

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
        self.assertTrue(scenario["cross_task_order_valid"])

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
        validator = self.report["missing_edge_scenario"]["validator"]
        self.assertIn("EXPECTED_RELATIONSHIP_MISSING", validator["finding_kinds"])
        self.assertTrue(validator["unqualified_dimensions"] & (1 << 3))

    def test_09_corrupt_identity_cannot_redefine_expectation(self):
        control = self.report["dependency_scenario"]["validator"]["corrupt_control"]
        self.assertTrue(control["detected"])
        self.assertIn(control["kind"], {"DUPLICATE_KEY", "CONFLICTING_PAYLOAD",
                                        "EXPECTED_CONFLICT", "EXPECTED_UNEXPECTED",
                                        "SEQUENCE_GAP"})
        self.assertEqual(control["producer_sequence"], 1)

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

    def test_13_controlled_computation_binds_identities_edge_and_payload(self):
        computation = self.report["controlled_computation"]
        self.assertEqual(computation["producer_value"], 41)
        self.assertEqual(computation["consumer_value"], 42)
        self.assertTrue(computation["consumer_used_producer_result"])
        self.assertEqual(computation["producer_task_id"], 10)
        self.assertEqual(computation["consumer_task_id"], 20)
        edge = self.report["dependency_scenario"]["edges"][0]
        self.assertEqual((edge["predecessor_task_id"], edge["successor_task_id"]),
                         (10, 20))

    def test_14_both_ready_precede_first_assignment(self):
        # The independent plan itself fixes the cross-task order; the C fixture
        # separately asserts it against collected observations.
        plan = F.PLANS["assigned_while_ready"]
        ready = [i for i, item in enumerate(plan)
                 if item[0] == F.TASK and item[3] == F.READY]
        assigned = [i for i, item in enumerate(plan)
                    if item[0] == F.TASK and item[3] == F.ASSIGNED]
        self.assertEqual(len(ready), 2)
        self.assertLess(max(ready), min(assigned))

    def test_16_only_authorized_a04_deferral_can_satisfy_current_scope(self):
        verdict = Q.phase_verdict({"required_control": True}, [], True, ["A04"])
        self.assertTrue(verdict["technical_phase_qualified"])
        self.assertEqual(verdict["technical_phase_verdict"],
                         "CURRENT_SUPPORTED_E2_SCOPE_QUALIFIED")
        self.assertEqual(verdict["independent_acceptance"],
                         "NOT_ASSESSED_BY_CAMPAIGN")

    def test_17_arbitrary_future_deferral_fails_closed(self):
        verdict = Q.phase_verdict({"required_control": True}, [], True, ["A05"])
        self.assertFalse(verdict["technical_phase_qualified"])
        self.assertEqual(verdict["unauthorized_future_orchestration_deferrals"],
                         ["A05"])
        self.assertIn("A05", verdict["remaining_mandatory_blockers"])

    def test_15_original_incorrect_cross_task_order_fails_control(self):
        observed = []
        plan = F.PLANS["assigned_while_ready"]
        # Build a synthetic mutation with the original incorrect order and the
        # original state identities. The ordering predicate must reject it.
        for task, state in ((410, F.CREATED), (410, F.READY),
                            (410, F.ASSIGNED), (410, F.BEGIN),
                            (420, F.CREATED), (420, F.READY)):
            item = next(x for x in plan if x[1] == task and x[3] == state)
            hdr = F.Header()
            hdr.event_family = item[0]
            hdr.task_id = item[1]
            obj = F.Task()
            obj.hdr.event_family = item[0]
            obj.hdr.task_id = item[1]
            obj.task_state = item[3]
            observed.append((hdr, obj))
        self.assertFalse(F.cross_task_order_valid(observed))


if __name__ == "__main__":
    unittest.main()
