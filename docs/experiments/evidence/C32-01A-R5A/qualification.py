#!/usr/bin/env python3
"""Deterministic, model-free C32-01A-R5A qualification outputs."""
import hashlib
import itertools
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[4]
CAMPAIGN_DIR = ROOT / "c/campaigns/c32_01b"
sys.path.insert(0, str(CAMPAIGN_DIR))
import runner as r
from test_runner import RunnerTests


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def interval_controls():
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
    control = r._conditional_block_interval(rows)
    benefit = [
        {"artifact_id": "a", "repetition": repetition,
         "canonical_wall_ns": 100, "cooperative_wall_ns": 80}
        for repetition in (1, 2)
    ]
    regression = [dict(row, cooperative_wall_ns=120) for row in benefit]
    null = [dict(row, cooperative_wall_ns=100) for row in benefit]
    multiple_strata = [
        {"artifact_id": artifact, "repetition": repetition,
         "canonical_wall_ns": 100, "cooperative_wall_ns": 100}
        for artifact in ("a", "b") for repetition in (1, 2)
    ]
    def rejected(sample):
        try:
            r._conditional_block_interval(sample)
        except r.Refusal:
            return True
        return False

    insufficient = r._conditional_block_interval([rows[0], {
        "artifact_id": "another", "repetition": 1,
        "canonical_wall_ns": 100, "cooperative_wall_ns": 100,
    }])
    nonfinite = [
        {"artifact_id": "a", "repetition": 1,
         "canonical_wall_ns": 100, "cooperative_wall_ns": float("nan")},
        {"artifact_id": "a", "repetition": 2,
         "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
    ]
    invalid_denominator = [
        {"artifact_id": "a", "repetition": 1,
         "canonical_wall_ns": 0, "cooperative_wall_ns": 80},
        {"artifact_id": "a", "repetition": 2,
         "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
    ]
    return {
        "control": control,
        "independent_exhaustive_reference": exhaustive,
        "zero_observations": r._conditional_block_interval([]),
        "one_observation": r._conditional_block_interval([rows[0]]),
        "duplicate_identity_rejected": rejected([rows[0], rows[0]]),
        "nonfinite_timing_rejected": rejected(nonfinite),
        "invalid_denominator_rejected": rejected(invalid_denominator),
        "insufficient_repetitions": insufficient,
        "known_benefit": r._conditional_block_interval(benefit),
        "known_regression": r._conditional_block_interval(regression),
        "null_effect": r._conditional_block_interval(null),
        "identical_multiple_artifact_strata":
            r._conditional_block_interval(multiple_strata),
    }


def coverage_rows():
    outputs = {}
    for matches in (0, 79, 80, 81, 100):
        population = 100
        canonical = [{
            "request_id": 1, "call_id": call_id, "candidate_count": 1,
            "selected_experts": [1, 2], "layer": 2, "outcome": "canonical",
        } for call_id in range(1, matches + 1)]
        cooperative = [{
            "request_id": 1, "call_id": call_id, "candidate_count": 1,
            "selected_experts": [1, 2], "layer": 2, "outcome": "completed",
        } for call_id in range(1, population + 1)]
        prefills = [{"request_id": 1, "grouped_calls": population}]
        diagnostics = {
            "pair_selection": {"structural_candidates": population,
                               "selected_samples": population},
            "attempts": population, "completed_pairs": population,
            "refused": 0, "postdispatch_failures": 0,
        }
        counts = r._coverage_accounting(
            canonical, cooperative, prefills, prefills, diagnostics, {1})
        outputs[str(matches) + "%"] = {
            "call_matching_coverage": counts["call_coverage"],
            "completed_pair_matching_coverage": counts["pair_coverage"],
            "participation_coverage": counts["participation_coverage"],
            "unmatched_canonical_record_count": counts["missing_canonical_records"],
        }
    return outputs


def coverage_edge_controls():
    def call(call_id, outcome="completed", selected=True):
        return {
            "request_id": 1, "call_id": call_id, "candidate_count": 1,
            "selected_experts": [1, 2] if selected else [-1, -1],
            "layer": 2, "outcome": outcome,
        }

    def diagnostics(candidates, selected, attempts, completed, refused):
        return {
            "pair_selection": {"structural_candidates": candidates,
                               "selected_samples": selected},
            "attempts": attempts, "completed_pairs": completed,
            "refused": refused,
            "postdispatch_failures": attempts - completed - refused,
        }

    no_selection_call = dict(call(1, selected=False), candidate_count=10)
    no_selection = r._coverage_accounting(
        [no_selection_call], [no_selection_call],
        [{"request_id": 1, "grouped_calls": 1}],
        [{"request_id": 1, "grouped_calls": 1}],
        diagnostics(10, 0, 0, 0, 0), {1})
    canonical = [call(i) for i in range(1, 7)]
    cooperative = [call(i) for i in range(1, 5)]
    asymmetric = r._coverage_accounting(
        canonical, cooperative,
        [{"request_id": 1, "grouped_calls": 6}],
        [{"request_id": 1, "grouped_calls": 4}],
        diagnostics(4, 4, 4, 4, 0), {1})
    missing = r._coverage_accounting(
        canonical[:4], cooperative[:3],
        [{"request_id": 1, "grouped_calls": 4}],
        [{"request_id": 1, "grouped_calls": 4}],
        diagnostics(4, 4, 4, 4, 0), {1})
    refused = r._coverage_accounting(
        [call(i, "canonical") for i in range(1, 5)],
        [call(i, "refused") for i in range(1, 5)],
        [{"request_id": 1, "grouped_calls": 4}],
        [{"request_id": 1, "grouped_calls": 4}],
        diagnostics(4, 4, 4, 0, 4), {1})
    duplicate_rejected = False
    try:
        r._coverage_accounting(
            canonical, cooperative + [cooperative[0]],
            [{"request_id": 1, "grouped_calls": 6}],
            [{"request_id": 1, "grouped_calls": 4}],
            diagnostics(4, 4, 4, 4, 0), {1})
    except r.Refusal:
        duplicate_rejected = True
    return {
        "zero_eligible_population": {
            "structural_opportunities": 10,
            "selections": no_selection["selected_calls"],
            "participation_coverage": no_selection["participation_coverage"],
            "call_matching_coverage": no_selection["call_coverage"],
            "pair_matching_coverage": no_selection["pair_coverage"],
            "diagnostic_reconciliation_holds":
                no_selection["diagnostic_reconciliation_holds"],
        },
        "asymmetric_populations": {
            "canonical_selected": 6,
            "cooperative_attempts": 4,
            "call_matching_coverage": asymmetric["call_coverage"],
            "pair_matching_coverage": asymmetric["pair_coverage"],
            "unmatched_cooperative_records":
                asymmetric["missing_cooperative_records"],
        },
        "missing_cooperative_record": {
            "call_matching_coverage": missing["call_coverage"],
            "diagnostic_reconciliation_holds":
                missing["diagnostic_reconciliation_holds"],
            "mismatch": missing["mismatches"][0],
        },
        "refusals": {
            "attempts": refused["attempted_pairs"],
            "refusals": refused["refused_pairs"],
            "completions": refused["completed_pairs"],
            "call_matching_coverage": refused["call_coverage"],
            "pair_matching_coverage": refused["pair_coverage"],
        },
        "duplicate_record_rejected": duplicate_rejected,
    }


def run_actual_analyzer(edit):
    case = RunnerTests("test_four_launch_matrix_and_analysis")
    case.setUp()
    try:
        for arm in r.ORDER:
            case.run_arm(arm)
        edit(case)
        (case.campaign / "analysis.json").unlink()
        (case.campaign / "analysis.sha256.json").unlink()
        return r.analyze(case.campaign)
    finally:
        case.doCleanups()


def set_native_totals(case, totals):
    for arm, total in totals.items():
        case._set_native_total(arm, total)


def set_prefill_reduction(case, duration=9000):
    path = case.campaign / "B1" / "outcome.json"
    outcome = json.loads(path.read_text())
    for prefill in outcome["observer"]["prefills"]:
        start = prefill["prefill_wall_ns"][0]
        prefill["prefill_wall_ns"] = [start, start + duration]
    path.write_text(json.dumps(outcome))


def analyzer_controls():
    opposite = run_actual_analyzer(lambda case: (
        set_native_totals(case, {"A0": 100.0, "A1": 100.8,
                                 "B0": 100.2, "B1": 99.7}),
        set_prefill_reduction(case)))
    interference = run_actual_analyzer(lambda case: (
        set_native_totals(case, {"A0": 100.0, "A1": 100.0,
                                 "B0": 100.0, "B1": 102.0}),
        set_prefill_reduction(case)))

    def point_only(case):
        path = case.campaign / "B1" / "outcome.json"
        outcome = json.loads(path.read_text())
        for record in outcome["observer"]["calls"]:
            if record["selected_experts"][0] >= 0:
                duration = 930 if record["request_id"] <= 6 else 960
                start = record["timing_ns"]["grouped_call_wall"][0]
                record["timing_ns"]["grouped_call_wall"] = [start, start + duration]
        path.write_text(json.dumps(outcome))

    conservative = run_actual_analyzer(point_only)
    return {
        "opposite_policy_contrasts": {
            "observer_off_policy": opposite["contrasts"][
                "b0_vs_a0_observer_off_policy_contrast"],
            "observer_on_policy": opposite["contrasts"][
                "b1_vs_a1_observer_on_policy_contrast"],
            "observer_interference":
                opposite["verdicts"]["observer_interference_verdict"],
            "observer_on_off_consistency":
                opposite["verdicts"]["observer_on_off_consistency_verdict"],
            "whole_prefill_reduction":
                opposite["whole_prefill_level"]["reduction_fraction"],
            "whole_prefill_lower":
                opposite["whole_prefill_level"]["conditional_block_interval"][
                    "reduction_lower"],
            "whole_prefill_verdict":
                opposite["verdicts"]["whole_prefill_economic_verdict"],
            "overall": opposite["verdicts"]["overall_bounded_screening_outcome"],
        },
        "material_observer_interference": {
            "observer_interference":
                interference["verdicts"]["observer_interference_verdict"],
            "whole_prefill_reduction":
                interference["whole_prefill_level"]["reduction_fraction"],
            "whole_prefill_verdict":
                interference["verdicts"]["whole_prefill_economic_verdict"],
            "overall":
                interference["verdicts"]["overall_bounded_screening_outcome"],
        },
        "point_hurdle_but_interval_fails": {
            "selected_call_reduction":
                conservative["selected_call_level"]["reduction_fraction"],
            "selected_call_lower":
                conservative["selected_call_level"]["conditional_block_interval"][
                    "reduction_lower"],
            "point_estimate_meets_5_percent":
                conservative["criteria"]["selected_call_point_estimate_meets_hurdle"],
            "conservative_hurdle_met":
                conservative["criteria"]["selected_call_threshold_met_conditionally"],
            "verdict":
                conservative["verdicts"]["selected_call_economic_verdict"],
        },
    }


def main():
    source_paths = (CAMPAIGN_DIR / "runner.py", CAMPAIGN_DIR / "test_runner.py")
    result = {
        "tested_sources": {
            str(path.relative_to(ROOT)): digest(path) for path in source_paths
        },
        "bootstrap_controls": interval_controls(),
        "coverage_controls": coverage_rows(),
        "coverage_edge_controls": coverage_edge_controls(),
        "actual_analyzer_controls": analyzer_controls(),
        "scope": "deterministic Python fixtures only; no model or Metal launch",
    }
    print(json.dumps(result, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
