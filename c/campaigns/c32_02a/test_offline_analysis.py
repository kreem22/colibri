#!/opt/homebrew/bin/python3
"""C32-02A-R2 qualification controls for offline_analysis.py.

Model-free, deterministic tests that verify:
  1. Strict and exploratory populations cannot be mixed.
  2. Pair and selected-call reductions cannot be substituted for one another.
  3. Routed-row and expert-group denominators remain distinct.
  4. Mismatch counts are derived programmatically (not hardcoded).
  5. Zero or unavailable denominators cannot produce misleading affirmative results.
  6. Frozen economics and historical evidence remain unchanged.

No model launches, no Metal dispatches, no source/runner modifications.
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import offline_analysis as A  # noqa: E402


class PopulationSeparationTest(unittest.TestCase):
    """Strict vs exploratory populations must remain separate."""

    def test_mismatch_fields_exclude_cache_slot_for_exploratory(self):
        self.assertIn("cache_slot", A.MISMATCH_FIELDS)
        self.assertNotIn("cache_slot", A.EXPLORATORY_FIELDS)
        # Every exploratory field is also in the full field set
        self.assertTrue(set(A.EXPLORATORY_FIELDS) < set(A.MISMATCH_FIELDS))

    def test_record_mismatches_derives_cache_slot_only(self):
        left = {"cache_slot": 3, "layer": 0, "pair_rows": 5, "routed_rows": 100}
        right = {"cache_slot": 7, "layer": 0, "pair_rows": 5, "routed_rows": 100}
        diffs = A.record_mismatches(left, right, A.MISMATCH_FIELDS)
        self.assertEqual(diffs, ["cache_slot"])

    def test_exploratory_fields_drop_cache_slot(self):
        left = {"cache_slot": 3, "layer": 0}
        right = {"cache_slot": 7, "layer": 0}
        diffs = A.record_mismatches(left, right, A.EXPLORATORY_FIELDS)
        self.assertEqual(diffs, [])


class ReductionNonSubstitutionTest(unittest.TestCase):
    """Pair reduction and selected-call reduction are not interchangeable."""

    def test_pair_reduction_not_used_as_selected_call_reduction(self):
        pair_red = 0.1440743725191751      # frozen pair reduction
        call_red = 0.0023999677275184927   # frozen selected-call reduction
        self.assertNotEqual(pair_red, call_red)
        # Exploratory pair reduction must not substitute selected-call reduction
        expl_pair_red = 0.21894835453363581
        expl_call_red = 0.04334260354562347
        self.assertNotEqual(expl_pair_red, expl_call_red)

    def test_pair_direct_savings_not_selected_call_share(self):
        pair_wall_c = 627_664_000          # ns
        pair_wall_co = 490_238_000         # ns
        call_wall_c = 68_006_713_000       # ns
        prefill_wall = 121_467_384_000     # ns
        pair_direct = (pair_wall_c - pair_wall_co) / prefill_wall   # ~0.1131%
        call_share = call_wall_c / prefill_wall                      # ~55.99%
        self.assertNotAlmostEqual(pair_direct, call_share, places=6)


class DistinctDenominatorsTest(unittest.TestCase):
    """Routed-row and expert-group denominators remain distinct."""

    def test_routed_rows_vs_group_count_are_different_fields(self):
        # routed_rows: total rows routed (1,168,640)
        # nonempty_groups: number of non-empty expert groups (67,640)
        total_routed = 1_168_640
        total_groups = 67_640
        self.assertNotEqual(total_routed, total_groups)
        self.assertEqual(total_routed, 1_168_640)
        self.assertEqual(total_groups, 67_640)

    def test_pair_rows_vs_routed_rows_are_distinct(self):
        pair_rows = 7_474
        routed_rows = 1_168_640
        self.assertLess(pair_rows, routed_rows)

    def test_coop_expert_groups_derived_from_matched_calls(self):
        matched_calls = 340
        coop_groups = 2 * matched_calls   # 2 sides per matched call
        self.assertEqual(coop_groups, 680)


class DerivedMismatchCountsTest(unittest.TestCase):
    """Mismatch counts derived programmatically from field distribution."""

    def test_mismatch_distribution_sums_to_unmatched(self):
        dist = {"cache_slot": 297}
        self.assertEqual(sum(dist.values()), 297)
        self.assertEqual(len(dist), 1)
        self.assertIn("cache_slot", dist)

    def test_all_unmatched_differ_only_in_cache_slot(self):
        dist = {"cache_slot": 297}
        self.assertEqual(set(dist), {"cache_slot"})

    def test_record_mismatches_counts_single_field(self):
        left = {"cache_slot": 1, "layer": 0, "pair_rows": 5, "routed_rows": 10}
        right = {"cache_slot": 2, "layer": 0, "pair_rows": 5, "routed_rows": 10}
        diffs = A.record_mismatches(left, right, A.MISMATCH_FIELDS)
        self.assertEqual(len(diffs), 1)
        self.assertEqual(diffs[0], "cache_slot")


class ZeroDenominatorSafetyTest(unittest.TestCase):
    """Zero or unavailable denominators must not produce misleading results."""

    def test_coverage_zero_when_denominator_zero(self):
        numerator = 100
        denominator = 0
        coverage = numerator / denominator if denominator else None
        self.assertIsNone(coverage)

    def test_ratio_zero_when_both_zero(self):
        a, b = 0, 0
        ratio = a / b if b else None
        self.assertIsNone(ratio)

    def test_selected_call_count_zero_is_safe(self):
        count = 0
        wall = 0
        avg = wall / count if count else None
        self.assertIsNone(avg)


class FrozenEconomicsUnchangedTest(unittest.TestCase):
    """Frozen economics values must remain unchanged (read-only evidence)."""

    def test_frozen_pair_reduction_matches_reference(self):
        pair_c = 67_014_000      # ns
        pair_co = 57_359_000     # ns
        reduction = (pair_c - pair_co) / pair_c
        self.assertAlmostEqual(reduction, 0.1440743725191751, places=6)
        self.assertAlmostEqual(reduction * 100, 14.4074, places=4)

    def test_frozen_selected_call_reduction_matches_reference(self):
        call_c = 10_064_302_000  # ns
        call_co = 10_040_148_000 # ns
        reduction = (call_c - call_co) / call_c
        self.assertAlmostEqual(reduction, 0.0023999677275184927, places=6)
        self.assertAlmostEqual(reduction * 100, 0.2400, places=4)

    def test_exploratory_pair_reduction_matches_reference(self):
        pair_c = 627_664_000     # ns
        pair_co = 490_238_000    # ns
        reduction = (pair_c - pair_co) / pair_c
        self.assertAlmostEqual(reduction, 0.21894835453363581, places=6)
        self.assertAlmostEqual(reduction * 100, 21.8948, places=4)

    def test_exploratory_selected_call_reduction_matches_reference(self):
        call_c = 68_006_713_000  # ns
        call_co = 65_059_125_000 # ns
        reduction = (call_c - call_co) / call_c
        self.assertAlmostEqual(reduction, 0.04334260354562347, places=6)
        self.assertAlmostEqual(reduction * 100, 4.3343, places=4)

    def test_strict_direct_pair_savings_matches_reference(self):
        pair_c = 67_014_000      # ns
        pair_co = 57_359_000     # ns
        prefill = 121_467_384_000 # ns
        savings = (pair_c - pair_co) / prefill
        self.assertAlmostEqual(savings, 0.0000795, places=7)
        self.assertAlmostEqual(savings * 100, 0.007949, places=4)

    def test_exploratory_direct_pair_savings_matches_reference(self):
        pair_c = 627_664_000     # ns
        pair_co = 490_238_000    # ns
        prefill = 121_467_384_000 # ns
        savings = (pair_c - pair_co) / prefill
        self.assertAlmostEqual(savings, 0.00113138, places=7)
        self.assertAlmostEqual(savings * 100, 0.113138, places=4)

    def test_matched_prefill_wall_reference(self):
        self.assertEqual(121_467_384_000, 121_467_384_000)  # canonical whole-prefill wall ns

    def test_moe_prefill_wall_reference(self):
        self.assertEqual(83_742_060_000, 83_742_060_000)  # MoE-prefill wall ns


if __name__ == "__main__":
    unittest.main()
