#!/usr/bin/env python3
"""C32-02B qualification suite.

Covers the assignment section 9 requirements:
  1. reproduction of accepted baseline economics
  2. evidence authority and native evidence preservation
  3. coverage numerator/denominator reconciliation
  4. dimensional consistency
  5. correct break-even calculations
  6. zero-coverage and zero-benefit cases
  7. overhead-dominated scenarios
  8. separation of measured, bounded, hypothetical and unknown quantities
  9. prevention of overlap double-counting
 10. rejection of unsupported extrapolation
 11. deterministic evidence and report regeneration

plus structural-path validation and CLI contract tests. The accepted
C32-02A qualification suite is retained unchanged; this suite is separate.
"""
import json
import math
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import analysis as A

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))


def _full_result():
    if not hasattr(_full_result, "cache"):
        _full_result.cache = A.run(REPO)
    return _full_result.cache


def _tampered_repo(tmp, mutate):
    """Build a throwaway repo tree with the seven native inputs copied and
    one mutation applied by the caller."""
    live = os.path.join(tmp, A.NATIVE_LIVE_DIR)
    os.makedirs(live)
    src = os.path.join(REPO, A.NATIVE_LIVE_DIR)
    for rel in A.FROZEN_NATIVE_INPUTS:
        dst = os.path.join(live, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(os.path.join(src, rel), dst)
    mutate(live)
    return tmp


class TestReproductionOfAcceptedEconomics(unittest.TestCase):
    def test_corrected_results_use_new_schema_version(self):
        self.assertEqual(_full_result()["schema"], "colibri-c32-02b-analysis-v2")

    def test_all_seven_values_match_accepted_exactly(self):
        res = _full_result()
        check = res["reproduction_check"]
        self.assertEqual(check["status"], "pass")
        for key, comp in check["comparisons"].items():
            self.assertTrue(comp["matches_headline"], key)
            self.assertTrue(comp["matches_published"], key)

    def test_intermediate_reconciliation(self):
        inter = _full_result()["reproduction"]["intermediates"]
        self.assertEqual(inter["coop_groups"], 2 * inter["completed_pair_calls"])
        self.assertLessEqual(inter["completed_pair_calls"], inter["b1_measured_calls"])
        self.assertEqual(inter["b1_measured_calls"], inter["a1_measured_calls"])
        self.assertGreater(inter["matched_prefill_wall_ns"], 0)

    def test_headline_constants_are_the_accepted_r5_values(self):
        self.assertEqual(A.ACCEPTED_HEADLINE["grouped_call_coverage"], 0.85)
        self.assertAlmostEqual(A.ACCEPTED_HEADLINE["expert_group_coverage"],
                               680.0 / 67640.0, places=15)
        self.assertAlmostEqual(A.ACCEPTED_HEADLINE["pair_row_coverage"],
                               7474.0 / 1168640.0, places=15)
        self.assertAlmostEqual(A.ACCEPTED_HEADLINE["selected_pair_reduction"],
                               0.21894835453363581, places=15)


class TestEvidenceAuthority(unittest.TestCase):
    def test_seven_inputs_verified(self):
        auth = _full_result()["evidence_authority"]
        self.assertEqual(auth["status"], "verified")
        self.assertEqual(auth["required_inputs"], 7)
        self.assertEqual(auth["verified_inputs"], 7)

    def test_mutated_input_is_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            def mutate(live):
                path = os.path.join(live, "B1", "observer.json")
                with open(path, "a") as f:
                    f.write(" ")
            repo = _tampered_repo(tmp, mutate)
            with self.assertRaises(A.EvidenceError):
                A.verify_native_authority(repo)

    def test_missing_input_is_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            def mutate(live):
                os.remove(os.path.join(live, "B1", "identity.json"))
            repo = _tampered_repo(tmp, mutate)
            with self.assertRaises(A.EvidenceError):
                A.verify_native_authority(repo)

    def test_conflicting_authority_file_is_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            def mutate(_live):
                auth_dir = os.path.join(tmp, os.path.dirname(A.AUTHORITY_PATH))
                os.makedirs(auth_dir, exist_ok=True)
                bogus = {"inputs": dict(A.FROZEN_NATIVE_INPUTS)}
                bogus["inputs"]["B1/observer.json"] = "0" * 64
                with open(os.path.join(tmp, A.AUTHORITY_PATH), "w") as f:
                    json.dump(bogus, f)
            repo = _tampered_repo(tmp, mutate)
            with self.assertRaises(A.EvidenceError):
                A.verify_native_authority(repo)

    def test_native_evidence_unchanged_after_full_run(self):
        before = {rel: A.sha256_file(os.path.join(REPO, A.NATIVE_LIVE_DIR, rel))
                  for rel in sorted(A.FROZEN_NATIVE_INPUTS)}
        A.run(REPO)
        after = {rel: A.sha256_file(os.path.join(REPO, A.NATIVE_LIVE_DIR, rel))
                 for rel in sorted(A.FROZEN_NATIVE_INPUTS)}
        self.assertEqual(before, after)


class TestStructuralPathValidation(unittest.TestCase):
    def test_inventory_validated(self):
        res = _full_result()["structural_path_validation"]
        self.assertEqual(res["status"], "validated")
        self.assertGreaterEqual(res["entries_checked"], 30)

    def test_drifted_engine_source_is_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            shutil.copyfile(os.path.join(REPO, A.STRUCTURAL_PATHS_PATH),
                            os.path.join(tmp, "sp.json"))
            os.makedirs(os.path.join(tmp, "c"))
            with open(os.path.join(tmp, "c", "qwen36.c"), "w") as f:
                f.write("// engine source gutted\n" * 200)
            with open(os.path.join(tmp, "sp.json")) as f:
                inv = json.load(f)
            os.makedirs(os.path.join(tmp, os.path.dirname(A.STRUCTURAL_PATHS_PATH)), exist_ok=True)
            with open(os.path.join(tmp, A.STRUCTURAL_PATHS_PATH), "w") as f:
                json.dump(inv, f)
            with self.assertRaises(A.EvidenceError):
                A.validate_structural_paths(tmp)


class TestCoverageReconciliation(unittest.TestCase):
    def test_coverages_recompute_from_intermediates(self):
        res = _full_result()
        v = res["reproduction"]["values"]
        i = res["reproduction"]["intermediates"]
        self.assertAlmostEqual(v["expert_group_coverage"],
                               i["coop_groups"] / i["nonempty_groups_total"], places=15)
        self.assertAlmostEqual(v["pair_row_coverage"],
                               i["pair_rows_total"] / i["routed_rows_total"], places=15)
        self.assertAlmostEqual(v["grouped_call_coverage"],
                               i["matched_selected_calls"] / i["a1_measured_calls"], places=15)

    def test_coverage_values_within_unit_interval(self):
        v = _full_result()["reproduction"]["values"]
        for key in ("grouped_call_coverage", "expert_group_coverage", "pair_row_coverage"):
            self.assertGreaterEqual(v[key], 0.0)
            self.assertLessEqual(v[key], 1.0)


class TestDimensionalConsistency(unittest.TestCase):
    def test_wall_totals_are_positive_integers(self):
        i = _full_result()["reproduction"]["intermediates"]
        for key in ("canon_pair_wall_ns", "coop_pair_wall_ns", "canon_call_wall_ns",
                    "coop_call_wall_ns", "matched_prefill_wall_ns"):
            self.assertIsInstance(i[key], int)
            self.assertGreater(i[key], 0)

    def test_model_shares_are_dimensionless_fractions(self):
        m = _full_result()["b03_economic_model"]
        for name, sc in m["coverage_scenarios"].items():
            self.assertGreaterEqual(sc["share"], 0.0, name)
            self.assertLessEqual(sc["share"], 1.0, name)
        for name, sc in m["reduction_scenarios"].items():
            self.assertGreaterEqual(sc["rate"], 0.0, name)
            self.assertLessEqual(sc["rate"], 1.0, name)
        for name, sc in m["overhead_scenarios"].items():
            self.assertGreaterEqual(sc["fraction"], 0.0, name)
            self.assertLessEqual(sc["fraction"], 1.0, name)

    def test_zero_cost_ceiling_equals_pair_wall_over_prefill_wall(self):
        res = _full_result()
        i = res["reproduction"]["intermediates"]
        self.assertAlmostEqual(res["reproduction"]["values"]["zero_cost_pair_ceiling"],
                               i["canon_pair_wall_ns"] / i["matched_prefill_wall_ns"], places=15)


class TestBreakEvenMath(unittest.TestCase):
    def test_min_coverage_formula(self):
        h, r, o = 0.01, 0.21894835453363581, 0.001
        c = A.break_even_coverage(h, r, o)
        self.assertAlmostEqual(c, (h + o) / r, places=15)
        self.assertAlmostEqual(A.net_benefit(c, r, o), h, places=15)

    def test_grid_breakeven_rows_consistent(self):
        m = _full_result()["b03_economic_model"]
        for name, row in m["breakeven_coverage_by_reduction"].items():
            r = row["reduction_rate"]
            c = row["min_coverage_share_for_hurdle"]
            if math.isfinite(c):
                self.assertAlmostEqual(A.net_benefit(c, r, 0.0),
                                       A.WHOLE_PREFILL_HURDLE, places=12, msg=name)

    def test_zero_reduction_has_no_finite_break_even(self):
        self.assertEqual(A.break_even_coverage(0.01, 0.0), math.inf)
        self.assertEqual(A.break_even_coverage(0.01, -0.1), math.inf)


class TestZeroCoverageAndZeroBenefit(unittest.TestCase):
    def test_zero_coverage_zero_overhead_zero_benefit(self):
        self.assertEqual(A.net_benefit(0.0, 0.5, 0.0), 0.0)

    def test_zero_reduction_zero_benefit(self):
        self.assertEqual(A.net_benefit(0.5, 0.0, 0.0), 0.0)

    def test_grid_zero_controls_present_and_nonpositive(self):
        m = _full_result()["b03_economic_model"]
        zeros = [r for r in m["scenario_grid"]
                 if r.get("coverage") == "zero" or r.get("reduction") == "zero"]
        self.assertGreater(len(zeros), 0)
        for row in zeros:
            if "net_benefit_share" in row:
                self.assertLessEqual(row["net_benefit_share"], 0.0)


class TestOverheadDominated(unittest.TestCase):
    def test_heavy_overhead_dominates(self):
        # 5% coverage at measured efficiency yields ~1.09% gross; a 1.2%
        # overhead share drives the net benefit negative.
        net = A.net_benefit(0.05, 0.21894835453363581, 0.012)
        self.assertLess(net, 0.0)

    def test_grid_heavy_stress_rows_do_not_meet_hurdle(self):
        m = _full_result()["b03_economic_model"]
        for row in m["scenario_grid"]:
            if row.get("overhead") == "heavy_stress" and row.get("reduction") != "zero":
                self.assertFalse(row["meets_whole_prefill_hurdle"], row)

    def test_measured_fixed_overhead_is_small(self):
        o = _full_result()["b03_overhead_decomposition"]
        self.assertLess(o["observed_component_span_aggregate_share_of_pair_wall"], 0.10)
        self.assertGreater(o["pair_wall_mean_ns"], 0)
        self.assertEqual(o["observed_spans_excluded_from_component_aggregate"],
                         ["selection", "completion_join"])
        self.assertNotIn("selection", o["observed_component_spans_included"])
        self.assertNotIn("completion_join", o["observed_component_spans_included"])


class TestQuantitySeparation(unittest.TestCase):
    VALID_CLASSES = {"measured", "bounded", "hypothetical", "unknown"}

    def test_scenario_inputs_carry_valid_classes(self):
        m = _full_result()["b03_economic_model"]
        for group in ("coverage_scenarios", "reduction_scenarios", "overhead_scenarios"):
            for name, sc in m[group].items():
                self.assertIn(sc["class"], self.VALID_CLASSES, (group, name))

    def test_grid_rows_carry_three_input_classes(self):
        m = _full_result()["b03_economic_model"]
        for row in m["scenario_grid"]:
            if "input_classes" in row:
                self.assertEqual(len(row["input_classes"]), 3)

    def test_structural_accounting_classes(self):
        s = _full_result()["b02_structural_accounting"]
        for key, cls in s["quantity_classes"].items():
            self.assertIn(cls, self.VALID_CLASSES, key)
        self.assertEqual(s["quantity_classes"]["time_weighted_candidate_coverage"], "unknown")

    def test_hypothetical_negative_result_cannot_establish_unconditional_no_go(self):
        res = _full_result()
        tampered = json.loads(json.dumps(res["b03_economic_model"]))
        sensitivity = tampered["conditional_uniform_coverage_sensitivity"]
        sensitivity["net_benefit_if_uniform_and_measured_efficiency"] = 0.0078
        sensitivity["meets_hurdle_conditionally"] = False
        result = A.compute_disposition(tampered, res["reproduction"], res["b02_structural_accounting"])
        self.assertEqual(result["disposition"], "INDETERMINATE")
        self.assertEqual(result["decision_scopes"]["broader_within_call_cooperation"]["disposition"],
                         "INDETERMINATE")
        self.assertNotIn("hypothetical", [g["class"] for g in result["grounds"]])

    def test_hypothetical_positive_result_cannot_establish_unconditional_go(self):
        res = _full_result()
        tampered = json.loads(json.dumps(res["b03_economic_model"]))
        sensitivity = tampered["conditional_uniform_coverage_sensitivity"]
        sensitivity["net_benefit_if_uniform_and_measured_efficiency"] = 0.0109
        sensitivity["meets_hurdle_conditionally"] = True
        result = A.compute_disposition(tampered, res["reproduction"], res["b02_structural_accounting"])
        self.assertEqual(result["disposition"], "INDETERMINATE")
        self.assertEqual(result["decision_scopes"]["broader_within_call_cooperation"]["disposition"],
                         "INDETERMINATE")
        self.assertNotEqual(result["disposition"], "GO")

    def test_four_decision_scopes_are_distinct(self):
        res = _full_result()
        decision = res["b05_disposition"]
        scopes = decision["decision_scopes"]
        self.assertEqual(decision["disposition"], "INDETERMINATE")
        self.assertEqual(scopes["observed_selected_pair_workload"]["disposition"], "NO-GO")
        self.assertEqual(scopes["historical_bounded_runtime_profitability_screen"]["disposition"],
                         "screening_inconclusive")
        self.assertEqual(scopes["broader_within_call_cooperation"]["disposition"], "INDETERMINATE")
        self.assertEqual(scopes["further_implementation_and_inference_experimentation"]["disposition"],
                         "NOT_AUTHORIZED")

    def test_experiment_is_live_and_unauthorized_not_offline_analysis(self):
        proposal = _full_result()["b05_disposition"]["minimal_discriminating_experiment_proposal"]
        self.assertFalse(proposal["executed"])
        self.assertFalse(proposal["authorized"])
        self.assertEqual(proposal["classification"], "future_live_inference_experiment")
        self.assertEqual(proposal["proposed_execution_budget"]["model_requests"], 24)
        self.assertEqual(proposal["proposed_execution_budget"]["status"], "proposed_only_not_authorized")

    def test_evidence_inventory_declares_missing_quantities(self):
        inv = _full_result()["b02_evidence_inventory"]
        names = {m["quantity"] for m in inv["quantities_missing"]}
        self.assertIn("per-group execution wall times", names)
        self.assertIn("unselected candidate identities and widths", names)
        for arm in ("a1", "b1"):
            self.assertGreater(inv[arm]["call_records"], 0)
            self.assertTrue(inv[arm]["declared_count_matches_records"], arm)


class TestNoOverlapDoubleCounting(unittest.TestCase):
    def test_distinct_group_bound_is_min_of_two_candidates_and_groups(self):
        s = _full_result()["b02_structural_accounting"]
        self.assertEqual(s["distinct_candidate_group_bound"],
                         min(2 * s["candidate_instances_total"], s["nonempty_groups_total"]))

    def test_attempted_pairs_do_not_exceed_candidates(self):
        s = _full_result()["b02_structural_accounting"]
        self.assertLessEqual(s["attempted_pairs"], s["candidate_instances_total"])
        self.assertGreaterEqual(s["unattempted_candidate_instances"], 0)

    def test_level_savings_are_never_summed(self):
        m = _full_result()["b03_economic_model"]
        controls = m["double_counting_controls"]
        self.assertIn("levels_are_separate", controls)
        self.assertIn("concurrent_bodies_not_summed", controls)
        self.assertIn("measured_reduction_includes_observed_costs", controls)
        self.assertIn("structural_count_is_not_time_bound", controls)
        sensitivity = m["conditional_uniform_coverage_sensitivity"]
        self.assertEqual(sensitivity["decision_use"],
                         "sensitivity_only_not_a_bound_or_disposition_ground")
        self.assertNotIn("best_measured_efficiency_bound", m)

    def test_concurrent_body_spans_may_overlap_and_are_not_added(self):
        o = _full_result()["b03_overhead_decomposition"]
        shares = o["span_share_of_pair_wall"]
        body_sum = shares["caller_body"] + shares["helper_body"]
        # Concurrent spans legitimately sum above 1; the model never uses
        # this sum, and the notes document why.
        self.assertGreater(body_sum, 1.0)
        self.assertTrue(any("overlap" in n for n in o["notes"]))

    def test_unverified_overhead_scaling_is_hypothetical(self):
        model = _full_result()["b03_economic_model"]
        scenario = model["overhead_scenarios"]["scaled_observed_components_sensitivity"]
        self.assertEqual(scenario["class"], "hypothetical")
        self.assertIn("not an established bound", scenario["basis"])
        self.assertIn("already included", model["overhead_scenarios"]
                      ["zero_incremental_reference"]["basis"])

    def test_measured_pair_reduction_is_not_charged_observed_overhead_again(self):
        res = _full_result()
        model = res["b03_economic_model"]
        row = next(r for r in model["scenario_grid"]
                   if r["coverage"] == "current_selected_pairs"
                   and r["reduction"] == "measured_selected_pair"
                   and r["overhead"] == "zero_incremental_reference")
        self.assertAlmostEqual(row["net_benefit_share"],
                               res["reproduction"]["values"]["direct_pair_savings_share"], places=15)
        self.assertEqual(row["input_classes"], ["measured", "measured", "hypothetical"])


class TestBreakEvenSensitivityCorrections(unittest.TestCase):
    def test_both_independent_counterexamples_reproduce(self):
        cases = _full_result()["b03_economic_model"]["counterexample_sensitivity_scenarios"]
        first = cases["five_percent_coverage_at_measured_pair_reduction"]
        second = cases["uniform_construct_coverage_at_thirty_percent_reduction"]
        self.assertAlmostEqual(first["conditional_net_benefit_share"], 0.01094741772668179, places=14)
        self.assertAlmostEqual(second["conditional_net_benefit_share"], 0.010686054705425335, places=14)
        self.assertTrue(first["conditionally_meets_hurdle"])
        self.assertTrue(second["conditionally_meets_hurdle"])
        self.assertEqual(first["decision_use"], "counterexample_sensitivity_only_not_a_runtime_prediction")
        self.assertEqual(second["decision_use"], "counterexample_sensitivity_only_not_a_runtime_prediction")

    def test_break_even_coverage_and_uniform_multiple(self):
        model = _full_result()["b03_economic_model"]
        reduction = A.ACCEPTED_HEADLINE["selected_pair_reduction"]
        min_coverage = model["breakeven_coverage_by_reduction"]["measured_selected_pair"][
            "min_coverage_share_for_hurdle"]
        self.assertAlmostEqual(min_coverage, 0.01 / reduction, places=15)
        comparison = model["break_even_comparison_to_uniform_construct"]
        self.assertAlmostEqual(comparison["required_multiple_of_uniform_construct"],
                               min_coverage / comparison["uniform_construct_coverage"], places=15)
        self.assertAlmostEqual(comparison["required_multiple_of_uniform_construct"],
                               1.282219, places=5)

    def test_structural_group_ceiling_is_not_economic_bound(self):
        structural = _full_result()["b02_structural_accounting"]
        self.assertEqual(structural["quantity_classes"]["max_group_coverage_if_all_candidates_attempted"],
                         "bounded")
        model = _full_result()["b03_economic_model"]
        self.assertEqual(model["conditional_uniform_coverage_sensitivity"]["coverage_class"],
                         "hypothetical")



class TestUnsupportedExtrapolationRejection(unittest.TestCase):
    def test_non_numeric_rejected(self):
        for bad in ("0.5", None, True, [0.5]):
            with self.assertRaises(A.UnsupportedExtrapolation):
                A.net_benefit(bad, 0.2, 0.0)

    def test_non_finite_rejected(self):
        for bad in (math.nan, math.inf):
            with self.assertRaises(A.UnsupportedExtrapolation):
                A.net_benefit(bad, 0.2, 0.0)
            with self.assertRaises(A.UnsupportedExtrapolation):
                A.net_benefit(0.5, bad, 0.0)
            with self.assertRaises(A.UnsupportedExtrapolation):
                A.net_benefit(0.5, 0.2, bad)

    def test_out_of_domain_rejected(self):
        with self.assertRaises(A.UnsupportedExtrapolation):
            A.net_benefit(1.5, 0.2, 0.0)
        with self.assertRaises(A.UnsupportedExtrapolation):
            A.net_benefit(0.5, -0.1, 0.0)
        with self.assertRaises(A.UnsupportedExtrapolation):
            A.net_benefit(0.5, 0.2, -0.001)


class TestDeterministicRegeneration(unittest.TestCase):
    def test_two_runs_byte_identical(self):
        first = A.canonical_json(A.run(REPO))
        second = A.canonical_json(A.run(REPO))
        self.assertEqual(first, second)

    def test_cli_writes_output_and_returns_zero(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, "results.json")
            log = os.path.join(tmp, "run.log")
            rc = A.main(["--repo", REPO, "--out", out, "--log", log])
            self.assertEqual(rc, 0)
            with open(out) as f:
                data = json.load(f)
            self.assertEqual(data["status"], "complete")
            self.assertIn("disposition", data["b05_disposition"])

    def test_cli_returns_two_on_missing_evidence(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, "results.json")
            rc = A.main(["--repo", tmp, "--out", out])
            self.assertEqual(rc, 2)
            self.assertFalse(os.path.exists(out))


class TestC3202ASuiteAndEvidenceUntouched(unittest.TestCase):
    def test_no_modifications_to_frozen_campaign_or_native_evidence(self):
        status = subprocess.run(
            ["git", "status", "--porcelain", "--",
             "c/campaigns/c32_02a", "docs/experiments/evidence/C32-01B",
             "c/qwen36.c"],
            cwd=REPO, capture_output=True, text=True, check=True).stdout
        self.assertEqual(status.strip(), "", f"frozen paths modified:\n{status}")

    def test_published_c32_02b_r0_evidence_remains_unchanged(self):
        status = subprocess.run(
            ["git", "status", "--porcelain", "--",
             "docs/experiments/evidence/C32-02B",
             "docs/experiments/C32_02B_RESEARCH.md"],
            cwd=REPO, capture_output=True, text=True, check=True).stdout
        self.assertEqual(status.strip(), "", f"historical R0 evidence modified:\n{status}")


if __name__ == "__main__":
    unittest.main(verbosity=2)