#!/usr/bin/env python3
"""E2.5R2 focused deterministic qualification controls.

Component-level only. The fixture is synthetic and is not retained production
evidence or admitted by the accepted export descriptor.
"""
from __future__ import annotations

import unittest

import e25r2_dependency_fixture as F


class E25R2DeterministicQualificationControls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.report = F.run()

    def test_01_known_dependency_is_observed_and_directed(self):
        self.assertTrue(self.report["controlled_computation"]["consumer_used_producer_result"])
        self.assertEqual(self.report["dependency_direction"]["producer_task_id"], 10)
        self.assertEqual(self.report["dependency_direction"]["consumer_task_id"], 20)
        self.assertEqual(self.report["dependency_direction"]["edge_type"], "DATA")
        self.assertTrue(self.report["dependency_direction"]["observed"])
        self.assertTrue(self.report["validator_relationship_qualified"])

    def test_02_parent_or_temporal_order_is_not_dependency(self):
        self.assertTrue(self.report["parent_containment_is_not_dependency"])
        self.assertTrue(self.report["temporal_order_is_not_dependency"])
        self.assertTrue(self.report["missing_edge_counterexample_failed_closed"])

    def test_03_independent_ready_pair_preserves_assignment_distinction(self):
        states = self.report["task_states"]
        self.assertEqual(states["30"], [1, 2, 3, 4])
        self.assertEqual(states["40"], [1, 2])
        self.assertNotIn(3, states["40"])
        self.assertNotIn(4, states["40"])

    def test_04_missing_readiness_is_not_inferred_from_creation(self):
        states = self.report["task_states"]
        self.assertEqual(states["40"], [1, 2])
        self.assertNotEqual(states["40"], [1])

    def test_05_contradictory_assignment_state_is_rejected_by_fixture_contract(self):
        # The recorder fixture accepts only the controlled enumerated sequence;
        # assignment without READY is not constructed as a valid fixture.
        states = self.report["task_states"]
        for sequence in states.values():
            if 3 in sequence:
                self.assertIn(2, sequence)
                self.assertLess(sequence.index(2), sequence.index(3))

    def test_06_resource_ineligible_ready_is_not_claimed(self):
        # READY is preserved for task 50, but the schema has no accepted
        # task-level resource-eligibility decision. No resource conclusion is
        # fabricated, so A04 remains blocked rather than falsely qualified.
        self.assertEqual(self.report["task_states"]["50"], [1, 2])
        self.assertFalse(self.report["production_evidence"])


if __name__ == "__main__":
    unittest.main()
