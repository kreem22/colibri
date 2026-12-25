#!/usr/bin/env python3
"""Strict offline shadow analysis for bounded C31 opportunity observations."""

import json
import sys


SNAPSHOT_LIMIT = 512
GROUP_LIMIT = 256
MEASURED_SHAPES = {(1, 1), (8, 8), (16, 16)}


def is_int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def is_bool(v):
    return isinstance(v, bool)


def reject(line_number, reason):
    raise ValueError("malformed log at line {}: {}".format(line_number, reason))


def extract_json_objects(line):
    decoder = json.JSONDecoder()
    objs = []
    pos = 0
    while True:
        pos = line.find("{", pos)
        if pos < 0:
            break
        try:
            obj, end = decoder.raw_decode(line, pos)
        except json.JSONDecodeError:
            pos += 1
            continue
        objs.append(obj)
        pos = end
    return objs


def validate_snapshot(s, line_number):
    required = [
        "kind", "layer", "forward_width", "total_groups", "captured_groups",
        "truncated", "gate_type", "up_type", "down_type", "d_dim", "i_dim",
        "integer_kernel_ok", "incomplete_snapshot", "snapshot_residency_only",
        "group", "first_prefix_pair_widths", "adjacent_candidate_pairs_available",
        "first_failing_reason",
    ]
    if any(k not in s for k in required):
        reject(line_number, "missing required snapshot metadata")
    if s["kind"] != "c31_opportunity":
        reject(line_number, "wrong snapshot kind")
    for k in ("layer", "forward_width", "total_groups", "captured_groups", "d_dim", "i_dim",
              "adjacent_candidate_pairs_available"):
        if not is_int(s[k]):
            reject(line_number, "{} must be an integer".format(k))
    for k in ("truncated", "integer_kernel_ok", "incomplete_snapshot", "snapshot_residency_only"):
        if not is_bool(s[k]):
            reject(line_number, "{} must be boolean".format(k))
    for k in ("gate_type", "up_type", "down_type", "first_failing_reason"):
        if not isinstance(s[k], str):
            reject(line_number, "{} must be a string".format(k))
    if s["snapshot_residency_only"] is not True:
        reject(line_number, "snapshot residency provenance is missing")
    if s["forward_width"] < 1 or s["d_dim"] < 1 or s["i_dim"] < 1:
        reject(line_number, "invalid dimensions")
    if s["captured_groups"] > GROUP_LIMIT or s["captured_groups"] < 0:
        reject(line_number, "captured_groups outside configured bound")
    if s["total_groups"] < s["captured_groups"]:
        reject(line_number, "total_groups is smaller than captured_groups")
    if s["truncated"] != (s["total_groups"] > s["captured_groups"]):
        reject(line_number, "truncated flag is inconsistent")

    g = s["group"]
    if not isinstance(g, dict):
        reject(line_number, "group must be an object")
    array_names = ("expert", "width", "resident", "busy", "queued",
                   "distinct_slot", "weight_representation")
    if any(k not in g for k in array_names):
        reject(line_number, "missing group arrays")
    if any(not isinstance(g[k], list) for k in array_names):
        reject(line_number, "group fields must be arrays")
    n = s["captured_groups"]
    if any(len(g[k]) != n for k in array_names):
        reject(line_number, "group array lengths differ from captured_groups")
    for i, expert in enumerate(g["expert"]):
        if not is_int(expert) or expert < 0 or expert >= 256:
            reject(line_number, "expert id is invalid")
        if i and expert <= g["expert"][i - 1]:
            reject(line_number, "experts are not canonically ordered")
    for k in ("width",):
        if any(not is_int(v) or v < 0 for v in g[k]):
            reject(line_number, "group width is invalid")
    for k in ("resident", "busy", "queued", "distinct_slot", "weight_representation"):
        if any(not is_bool(v) for v in g[k]):
            reject(line_number, "{} must contain booleans".format(k))
    pair = s["first_prefix_pair_widths"]
    if not isinstance(pair, list) or len(pair) != 2 or any(not is_int(v) for v in pair):
        reject(line_number, "first_prefix_pair_widths must contain two integers")
    if n >= 2 and pair != g["width"][:2]:
        reject(line_number, "first-prefix widths disagree with canonical groups")
    expected_adjacent = max(0, n - 1)
    if s["adjacent_candidate_pairs_available"] != expected_adjacent:
        reject(line_number, "adjacent_candidate_pairs_available is inconsistent")


def load_mixed(path):
    snapshots = []
    summaries = []
    malformed = []
    with open(path, "r", encoding="utf-8") as f:
        for line_number, line in enumerate(f, 1):
            stripped = line.strip()
            if not stripped:
                continue
            objs = extract_json_objects(stripped)
            for obj in objs:
                kind = obj.get("kind") if isinstance(obj, dict) else None
                if kind == "c31_opportunity":
                    try:
                        validate_snapshot(obj, line_number)
                    except ValueError as exc:
                        malformed.append(str(exc))
                    else:
                        snapshots.append(obj)
                elif kind == "c31_opportunity_summary":
                    summaries.append(obj)
            if ('"kind":"c31_opportunity"' in stripped or
                    '"kind": "c31_opportunity"' in stripped) and not objs:
                malformed.append("malformed log at line {}: unparseable snapshot".format(line_number))
    if malformed:
        raise ValueError("; ".join(malformed))
    if len(summaries) != 1:
        raise ValueError("expected exactly one c31_opportunity_summary, got {}".format(len(summaries)))
    return snapshots, summaries[0]


def validate_summary(summary, emitted, snapshots):
    required = ("observations", "emitted", "dropped", "truncated", "incomplete")
    if any(k not in summary for k in required):
        raise ValueError("summary missing coverage metadata")
    if any(not is_int(summary[k]) or summary[k] < 0 for k in required):
        raise ValueError("summary coverage fields must be nonnegative integers")
    if summary["observations"] != summary["emitted"] + summary["dropped"]:
        raise ValueError("observations != emitted + dropped")
    if summary["emitted"] != emitted:
        raise ValueError("emitted observations disagree with snapshot records")
    if summary["emitted"] > SNAPSHOT_LIMIT:
        raise ValueError("emitted observations exceed configured ceiling")
    if summary["observations"] > SNAPSHOT_LIMIT + summary["dropped"]:
        raise ValueError("observation accounting exceeds configured bounds")
    truncated = sum(1 for s in snapshots if s["truncated"])
    incomplete = sum(1 for s in snapshots if s["incomplete_snapshot"])
    if summary["truncated"] != truncated:
        raise ValueError("summary truncated count disagrees with snapshot flags")
    if summary["incomplete"] != incomplete:
        raise ValueError("summary incomplete count disagrees with snapshot flags")


def evaluate(s):
    g = s["group"]
    w = g["width"]
    resident = g["resident"]
    busy = g["busy"]
    queued = g["queued"]
    distinct = g["distinct_slot"]
    weight_ok = g["weight_representation"]
    incomplete = s["incomplete_snapshot"]
    truncated = s["truncated"]
    known_refusal = s["first_failing_reason"]
    pairs = []
    # Order in which c31_observed_first_fail() evaluates the global checks.
    # first_failing_reason identifies the first check that failed; every check
    # after it was never evaluated and must not be treated as passed.
    # "weight_representation" is ambiguous (global hb_* layout check vs. the
    # first-pair post-check); it is treated as the global check, which is the
    # conservative reading. scratch_oom/helper_create are dispatch-time outcomes
    # and never appear in first_failing_reason, so they are outside this order.
    global_check_order = [
        "phase", "moe_profiler", "exec_profile", "iq2_verbose", "c30e_capture",
        "metal", "i8_path", "tier", "quant_family", "exact_mode", "groups",
        "prefix_width", "kernel_contract", "weight_representation",
        "nested_openmp", "worker_budget", "scratch_bound",
    ]
    # Post-checks applied to the first prefix pair only, after every global
    # check has passed. They are not part of the global order.
    post_check_refusals = {"cache_lock", "not_resident", "load_queued", "slot_busy"}
    if known_refusal in global_check_order:
        unverified_global = [
            name for name in global_check_order[global_check_order.index(known_refusal) + 1:]
            if name != "prefix_width"  # per-pair width is always evaluable from the array
        ]
    else:
        # "none" or a post-check refusal: every global check was evaluated.
        unverified_global = []
    quant_ok = (
        s["gate_type"] == "IQ2_XXS" and
        s["up_type"] == "IQ2_XXS" and
        s["down_type"] == "IQ3_XXS" and
        s["integer_kernel_ok"] is True
    )
    for i in range(max(0, len(w) - 1)):
        pair = (w[i], w[i + 1])
        wi, wj = pair
        current_width = 8 <= wi <= 16 and 8 <= wj <= 16
        resident_ok = resident[i] and resident[i + 1]
        available_ok = (
            not incomplete and not truncated and resident_ok and
            not busy[i] and not busy[i + 1] and
            not queued[i] and not queued[i + 1] and
            distinct[i] and distinct[i + 1] and
            weight_ok[i] and weight_ok[i + 1]
        )
        pair_measured = pair in MEASURED_SHAPES
        first_prefix = i == 0
        unverified = list(unverified_global)
        if incomplete or truncated:
            unverified.append("residency")
        global_failed = known_refusal in global_check_order and known_refusal != "prefix_width"
        post_check_failed = known_refusal in post_check_refusals and first_prefix
        evidenced_ok = (
            quant_ok and current_width and available_ok
            and not global_failed and not post_check_failed
        )
        complete_eligibility = evidenced_ok and not unverified
        unknown_ok = bool(unverified)
        pairs.append({
            "pair": [i, i + 1],
            "widths": [wi, wj],
            "position": "current_first_prefix" if first_prefix else "later_adjacent",
            "width_compatible": current_width,
            "measured_task_shape": pair_measured,
            "alternative_measured_shape": pair in {(8, 8), (16, 16)},
            "exploratory_shape": not pair_measured,
            "quantization_kernel_compatible": quant_ok,
            "observed_resident": resident_ok,
            "observed_resident_available": available_ok,
            "evidenced_conditions_satisfied": evidenced_ok,
            "unverified_conditions": unverified,
            "unknown_or_incomplete": unknown_ok,
            "hypothetical_complete_eligibility": complete_eligibility,
            "known_first_refusal": known_refusal,
        })
    current = [p for p in pairs if p["position"] == "current_first_prefix"]
    later = [p for p in pairs if p["position"] == "later_adjacent"]
    return {
        "complete_for_candidate_evaluation": not incomplete and not s["truncated"],
        "pairs": pairs,
        "counts": {
            "adjacent_pairs": len(pairs),
            "current_first_prefix_opportunities": sum(p["hypothetical_complete_eligibility"] for p in current),
            "later_adjacent_opportunities": sum(p["hypothetical_complete_eligibility"] for p in later),
            "current_width_compatible": sum(p["width_compatible"] for p in pairs),
            "alternative_measured_shapes": sum(p["alternative_measured_shape"] for p in pairs),
            "exploratory_shapes": sum(p["exploratory_shape"] for p in pairs),
            "quantization_kernel_compatible": sum(p["quantization_kernel_compatible"] for p in pairs),
            "observed_resident": sum(p["observed_resident"] for p in pairs),
            "observed_resident_available": sum(p["observed_resident_available"] for p in pairs),
            "unknown_or_incomplete": sum(p["unknown_or_incomplete"] for p in pairs),
            "evidenced_conditions_satisfied": sum(p["evidenced_conditions_satisfied"] for p in pairs),
            "pairs_with_unverified_conditions": sum(1 for p in pairs if p["unverified_conditions"]),
            "hypothetical_complete_eligibility": sum(p["hypothetical_complete_eligibility"] for p in pairs),
        },
    }


def main():
    if len(sys.argv) != 2:
        print("usage: analyze_c31_opportunity.py <gateway-or-snapshot-log>", file=sys.stderr)
        return 2
    try:
        snapshots, summary = load_mixed(sys.argv[1])
        validate_summary(summary, len(snapshots), snapshots)
    except (OSError, json.JSONDecodeError, ValueError) as exc:
        print("ERROR: {}".format(exc), file=sys.stderr)
        return 3

    evaluated = [evaluate(s) for s in snapshots]
    emitted = len(snapshots)
    complete = sum(1 for s in snapshots if not s["incomplete_snapshot"] and not s["truncated"])
    truncated = summary["truncated"]
    incomplete = summary["incomplete"]
    aggregate = {
        "adjacent_pairs": sum(x["counts"]["adjacent_pairs"] for x in evaluated),
        "current_first_prefix_opportunities": sum(x["counts"]["current_first_prefix_opportunities"] for x in evaluated),
        "later_adjacent_opportunities": sum(x["counts"]["later_adjacent_opportunities"] for x in evaluated),
        "current_width_compatible": sum(x["counts"]["current_width_compatible"] for x in evaluated),
        "alternative_measured_shapes": sum(x["counts"]["alternative_measured_shapes"] for x in evaluated),
        "exploratory_shapes": sum(x["counts"]["exploratory_shapes"] for x in evaluated),
        "quantization_kernel_compatible": sum(x["counts"]["quantization_kernel_compatible"] for x in evaluated),
        "observed_resident": sum(x["counts"]["observed_resident"] for x in evaluated),
        "observed_resident_available": sum(x["counts"]["observed_resident_available"] for x in evaluated),
        "unknown_or_incomplete": sum(x["counts"]["unknown_or_incomplete"] for x in evaluated),
        "evidenced_conditions_satisfied": sum(x["counts"]["evidenced_conditions_satisfied"] for x in evaluated),
        "pairs_with_unverified_conditions": sum(x["counts"]["pairs_with_unverified_conditions"] for x in evaluated),
        "hypothetical_complete_eligibility": sum(x["counts"]["hypothetical_complete_eligibility"] for x in evaluated),
    }
    result = {
        "kind": "c31_shadow_analysis",
        "coverage": {
            "total_observations": summary["observations"],
            "emitted_observations": emitted,
            "dropped_observations": summary["dropped"],
            "truncated_snapshots": truncated,
            "incomplete_observations": incomplete,
            "complete_snapshots": complete,
            "coverage_denominator": emitted,
            "complete_denominator": complete,
        },
        "aggregate_candidates": aggregate,
        "snapshots": evaluated,
    }
    print(json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
