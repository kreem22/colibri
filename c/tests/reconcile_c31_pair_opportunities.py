#!/usr/bin/env python3
"""Reconcile structural adjacent-pair opportunities in C31 observation logs."""

import json
import sys

from analyze_c31_opportunity import load_mixed, validate_summary


def reconcile(snapshots, summary):
    validate_summary(summary, len(snapshots), snapshots)
    prefixes = 0
    with_any = 0
    later_only = 0
    candidate_instances = 0
    prefix_instances = 0
    for snapshot in snapshots:
        widths = snapshot["group"]["width"]
        quant_kernel_ok = (
            snapshot["gate_type"] == "IQ2_XXS"
            and snapshot["up_type"] == "IQ2_XXS"
            and snapshot["down_type"] == "IQ3_XXS"
            and snapshot["integer_kernel_ok"] is True
        )
        compatible = [
            quant_kernel_ok and 8 <= widths[i] <= 16 and
            8 <= widths[i + 1] <= 16
            for i in range(max(0, len(widths) - 1))
        ]
        candidate_instances += sum(compatible)
        prefix = bool(compatible and compatible[0])
        prefix_instances += int(prefix)
        prefixes += int(prefix)
        has_candidate = any(compatible)
        with_any += int(has_candidate)
        later_only += int(has_candidate and not prefix)
    return {
        "kind": "c31_pair_opportunity_reconciliation",
        "coverage": {
            "snapshots": len(snapshots),
            "dropped": summary["dropped"],
            "truncated": summary["truncated"],
            "incomplete": summary["incomplete"],
        },
        "definition": (
            "Adjacent groups are consecutive nonempty groups in canonical "
            "expert order; compatible means both widths are 8-16 and the "
            "snapshot's quantization family and integer-kernel contract pass."
        ),
        "counts": {
            "first_prefix_compatible_snapshots": prefixes,
            "first_prefix_compatible_instances": prefix_instances,
            "snapshots_with_any_compatible_adjacent_pair": with_any,
            "additional_later_pair_snapshots": later_only,
            "compatible_adjacent_pair_instances": candidate_instances,
        },
        "runtime_eligibility": (
            "These are hypothetical structural opportunities only; cache "
            "residency, runtime envelope, acquisition safety, and dispatch "
            "success are not implied."
        ),
    }


def main():
    if len(sys.argv) != 2:
        print("usage: reconcile_c31_pair_opportunities.py <gateway-or-snapshot-log>",
              file=sys.stderr)
        return 2
    try:
        snapshots, summary = load_mixed(sys.argv[1])
        result = reconcile(snapshots, summary)
    except (OSError, json.JSONDecodeError, ValueError) as exc:
        print("ERROR: {}".format(exc), file=sys.stderr)
        return 3
    print(json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
