#!/usr/bin/env python3
"""Offline, model-free analysis of C31 opportunity snapshots."""

import json
import sys


SUPPORTED_WIDTHS = (1, 8, 16)


def load(path):
    snapshots = []
    with open(path, "r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            obj = json.loads(line)
            if obj.get("kind") == "c31_opportunity":
                snapshots.append(obj)
    return snapshots


def widths(s):
    g = s.get("group", {})
    return list(g.get("width", []))


def residency(s):
    g = s.get("group", {})
    return list(g.get("resident", []))


def quant_supported(s):
    gate = s.get("gate_type")
    up = s.get("up_type")
    down = s.get("down_type")
    if gate is not None:
        return gate == "IQ2_XXS" and up == "IQ2_XXS" and down == "IQ3_XXS"
    g = s.get("group", {})
    # Text fixtures may use quantized strings in the snapshot.
    gate = s.get("gate_quant", g.get("gate_quant"))
    up = s.get("up_quant", g.get("up_quant"))
    down = s.get("down_quant", g.get("down_quant"))
    return gate == "IQ2_XXS" and up == "IQ2_XXS" and down == "IQ3_XXS"


def analyze(s, low=8, high=16, adjacent=False, symmetry=None, resident=False):
    w = widths(s)
    r = residency(s)
    if adjacent:
        pairs = [(i, i + 1) for i in range(max(0, len(w) - 1))]
    else:
        pairs = [(0, 1)] if len(w) >= 2 else []
    eligible = 0
    details = []
    for i, j in pairs:
        wi, wj = w[i], w[j]
        width_ok = low <= wi <= high and low <= wj <= high
        symmetric_ok = True if symmetry is None else (
            wi == wj if symmetry == "symmetric" else wi != wj
        )
        resident_ok = True
        if resident:
            resident_ok = i < len(r) and j < len(r) and r[i] and r[j]
        ok = width_ok and symmetric_ok and resident_ok and quant_supported(s) and s.get("integer_kernel_ok", True)
        if ok:
            eligible += 1
        details.append({"pair": [i, j], "widths": [wi, wj], "eligible": ok})
    return {"eligible_pairs": eligible, "pairs": details}


def main():
    if len(sys.argv) != 2:
        print("usage: analyze_c31_opportunity.py <snapshot.jsonl>", file=sys.stderr)
        return 2
    snapshots = load(sys.argv[1])
    result = {
        "kind": "c31_shadow_analysis",
        "snapshot_count": len(snapshots),
        "A_current_first_prefix": [],
        "B_alternative_width_1_to_16": [],
        "C_all_adjacent": [],
        "D_symmetric": [],
        "D_asymmetric": [],
        "E_residency_constrained": [],
    }
    for s in snapshots:
        result["A_current_first_prefix"].append(analyze(s, 8, 16))
        result["B_alternative_width_1_to_16"].append(analyze(s, 1, 16))
        result["C_all_adjacent"].append(analyze(s, 8, 16, adjacent=True))
        result["D_symmetric"].append(analyze(s, 1, 16, adjacent=True, symmetry="symmetric"))
        result["D_asymmetric"].append(analyze(s, 1, 16, adjacent=True, symmetry="asymmetric"))
        result["E_residency_constrained"].append(analyze(s, 8, 16, adjacent=True, resident=True))
    print(json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
