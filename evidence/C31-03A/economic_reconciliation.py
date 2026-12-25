#!/usr/bin/env python3
"""C31-03A Phase 4 — economic reconciliation of the C31-02B candidate pairs.

Reuses the strict C31-02B shadow-analysis loader (c/tests/analyze_c31_opportunity.py)
so snapshot validation and the width/quant compatibility definitions are identical
to the published C31-02B analysis.  Adds only the overlap structure the owner's
assignment asks for: overlapping vs disjoint candidate pair-instances per forward
pass, unique pair identities, and recurrence across snapshots.

An "adjacent pair" is two consecutive groups (i, i+1) in a snapshot's canonical
group list.  Two candidate pairs in the same snapshot overlap iff they share a
group, i.e. their positions differ by exactly 1; the maximum number of mutually
disjoint candidate pairs per snapshot is a maximum independent set on a path,
which the greedy used here computes exactly.

Output: JSON on stdout.  Candidate counts are hypothetical opportunities, not
performance results and not completed cooperative pairs.
"""

import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "c", "tests"))
from analyze_c31_opportunity import load_mixed  # noqa: E402

WIDTH_LO, WIDTH_HI = 8, 16


def quant_ok(s):
    return (s["gate_type"] == "IQ2_XXS" and s["up_type"] == "IQ2_XXS" and
            s["down_type"] == "IQ3_XXS" and s["integer_kernel_ok"] is True)


def main():
    if len(sys.argv) != 2:
        print("usage: economic_reconciliation.py <gateway-or-snapshot-log>", file=sys.stderr)
        return 2
    snapshots, summary = load_mixed(sys.argv[1])

    adjacent_pairs = 0
    quant_compatible = 0
    candidates = []          # (layer, e1, e2, w1, w2) per candidate instance
    max_disjoint_total = 0
    snapshots_with = 0
    occurrences = {}

    for s in snapshots:
        g = s["group"]
        w, e = g["width"], g["expert"]
        q = quant_ok(s)
        positions = []
        for i in range(len(w) - 1):
            adjacent_pairs += 1
            if q:
                quant_compatible += 1
            if q and WIDTH_LO <= w[i] <= WIDTH_HI and WIDTH_LO <= w[i + 1] <= WIDTH_HI:
                positions.append(i)
                key = (s["layer"], e[i], e[i + 1])
                candidates.append(key + (w[i], w[i + 1]))
                occurrences[key] = occurrences.get(key, 0) + 1
        if positions:
            snapshots_with += 1
        take, prev = 0, -2
        for p in positions:          # exact max independent set on a path
            if p > prev + 1:
                take += 1
                prev = p
        max_disjoint_total += take

    shapes = {}
    measured_shapes = 0
    for _, _, _, w1, w2 in candidates:
        shapes["{},{}".format(w1, w2)] = shapes.get("{},{}".format(w1, w2), 0) + 1
        if (w1, w2) in {(1, 1), (8, 8), (16, 16)}:
            measured_shapes += 1

    result = {
        "kind": "c31_03a_economic_reconciliation",
        "source": os.path.abspath(sys.argv[1]),
        "snapshots": len(snapshots),
        "adjacent_pairs": adjacent_pairs,
        "quantization_kernel_compatible": quant_compatible,
        "width_and_quant_compatible_candidates": len(candidates),
        "snapshots_with_candidates": snapshots_with,
        "max_disjoint_pairs_per_forward_pass_total": max_disjoint_total,
        "overlap_cost_instances": len(candidates) - max_disjoint_total,
        "unique_layer_expert_pairs": len(occurrences),
        "unique_pairs_recurring_across_snapshots": sum(1 for v in occurrences.values() if v > 1),
        "measured_shape_candidates_1_1_8_8_16_16": measured_shapes,
        "distinct_width_shapes": len(shapes),
        "top_width_shapes": sorted(shapes.items(), key=lambda kv: (-kv[1], kv[0]))[:12],
        "note": "hypothetical candidate counts; residency at dispatch was 0 for all "
                "candidate instances in the C31-02B observation; kernel_contract, "
                "weight_representation, nested_openmp, worker_budget and scratch_bound "
                "remain unverified for these pairs; not a performance result",
    }
    print(json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
