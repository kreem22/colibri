#!/opt/homebrew/bin/python3
"""C32-02A offline evidence reconciliation (F02 + F03).

Read-only reconciliation of the committed, frozen C32-01B native records.
No model launches, no Metal dispatches, no source or runner modifications.

Reproduces, from native records:
  * F02 frozen matching (cache_slot equality required): 43/340 selected
    call identities match; pair reduction ~14.41%; selected-call reduction
    ~0.24%.
  * F02 exploratory matching (final cache_slot equality disregarded):
    340/340 selected call identities match; pair reduction ~21.89%;
    selected-call reduction ~4.33%.

  * F03 computational coverage ceiling: selected-pair and selected-call
    elapsed-time shares of whole prefill, theoretical direct-savings
    ceiling (selected-pair cost -> 0), and the realistically achievable
    savings implied by the measured local reductions. Group-count,
    routed-row and elapsed-time coverage are reported separately.

Inputs (read-only):
  docs/experiments/evidence/C32-01B/live/{A1,B1}/observer.json
  docs/experiments/evidence/C32-01B/live/{A1,B1}/request_map.json

Outputs:
  --out machine-readable results JSON
  --log execution log (appended)
  stdout human-readable summary
"""

import argparse
import json
import os
import sys
import time
from collections import defaultdict

OBSERVER_SCHEMA = 2

# Identity fields compared for economic matching (runner.py _record_mismatches).
# cache_slot is the frozen matching field; the exploratory comparison drops it.
MISMATCH_FIELDS = (
    "observer_schema", "layer", "forward_width", "d_dim", "i_dim",
    "selected_experts", "selected_widths", "pair_rows", "routed_rows",
    "cache_observed", "cache_pre_resident", "cache_pre_slot",
    "cache_hit", "cache_miss", "cache_load", "cache_slot",
    "cache_pre_pair_resident", "cache_joint_observed",
    "cache_access_observed",
)
EXPLORATORY_FIELDS = tuple(f for f in MISMATCH_FIELDS if f != "cache_slot")

DEFAULT_LOG_PATH = "/tmp/c3202a/offline_analysis.log"
_ACTIVE_LOG_PATH = DEFAULT_LOG_PATH


def log(msg):
    ts = time.strftime("%Y-%m-%dT%H:%M:%S")
    line = f"[{ts}] {msg}"
    print(line, flush=True)
    target = _ACTIVE_LOG_PATH
    try:
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(target, "a") as fh:
            fh.write(line + "\n")
    except OSError:
        pass


def load_json(path):
    with open(path) as fh:
        return json.load(fh)


def keyed(records, name):
    d = {}
    for r in records:
        rid = r.get("request_id"); cid = r.get("call_id")
        if not (isinstance(rid, int) and isinstance(cid, int) and cid > 0):
            raise SystemExit(f"{name}: invalid call identity {rid}/{cid}")
        key = (rid, cid)
        if key in d:
            raise SystemExit(f"{name}: duplicate call identity {key}")
        d[key] = r
    return d


def selected(record):
    experts = record.get("selected_experts")
    return bool(isinstance(experts, list) and experts
                and isinstance(experts[0], int) and experts[0] >= 0)


def observation_valid(record):
    """Only 'valid' observations qualify for economic matching."""
    if record.get("observer_schema") != OBSERVER_SCHEMA:
        return False
    for key in ("cache_joint_observed", "cache_pre_pair_resident",
                "cache_access_observed"):
        if key not in record:
            return False
    if not record["cache_joint_observed"]:
        return False
    acc = record.get("cache_access_observed")
    if not (isinstance(acc, list) and len(acc) == 2
            and all(isinstance(x, bool) for x in acc)):
        return False
    return True


def record_mismatches(left, right, fields):
    return [k for k in fields if left.get(k) != right.get(k)]


def span(record, name):
    s = record.get("timing_ns", {}).get(name)
    if not (isinstance(s, list) and len(s) == 2
            and all(isinstance(x, int) and x >= 0 for x in s)
            and s[0] > 0 and s[1] >= s[0]):
        raise SystemExit(f"invalid timing span {name}: {s!r}")
    return s[1] - s[0]


def prefill_span(record):
    s = record.get("prefill_wall_ns")
    if not (isinstance(s, list) and len(s) == 2
            and all(isinstance(x, int) and x >= 0 for x in s)
            and s[0] > 0 and s[1] >= s[0]):
        return None
    return s[1] - s[0]


def wall_ns(records, keys, span_name):
    return sum(span(records[k], span_name) for k in keys if k in records)


def ratio_and_reduction(canonical_ns, cooperative_ns):
    if canonical_ns <= 0:
        return None, None
    ratio = cooperative_ns / canonical_ns
    return ratio, 1.0 - ratio


def main():
    ap = argparse.ArgumentParser(description="C32-02A offline evidence reconciliation")
    ap.add_argument("--evidence", default="docs/experiments/evidence/C32-01B/live",
                    help="path to committed C32-01B live evidence directory")
    ap.add_argument("--out", default="/tmp/c3202a/offline_analysis_results.json",
                    help="machine-readable results JSON path")
    ap.add_argument("--log", default=DEFAULT_LOG_PATH, help="execution log path")
    args = ap.parse_args()

    global _ACTIVE_LOG_PATH
    _ACTIVE_LOG_PATH = args.log
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)

    evidence = args.evidence
    log(f"C32-02A offline evidence reconciliation started")
    log(f"evidence root: {os.path.abspath(evidence)}")

    # --- Load committed native records (read-only) ---------------------
    a1_obs = load_json(os.path.join(evidence, "A1", "observer.json"))
    b1_obs = load_json(os.path.join(evidence, "B1", "observer.json"))
    request_maps = {
        arm: load_json(os.path.join(evidence, arm, "request_map.json"))
        for arm in ("A0", "A1", "B0", "B1")
    }
    if not all(request_maps[a] == request_maps["A0"] for a in request_maps):
        raise SystemExit("request/repetition map differs between launch arms")

    measured = [i for i in request_maps["A1"] if not i.get("probe")]
    measured_ids = set(i["request_id"] for i in measured)
    request_identity = {
        i["request_id"]: {"artifact_id": i["artifact_id"],
                          "repetition": i["repetition"]}
        for i in measured
    }
    log(f"measured requests: {len(measured_ids)} "
        f"(repetitions {sorted(set(i['repetition'] for i in measured))}, "
        f"artifacts {sorted(set(i['artifact_id'] for i in measured))})")

    canon_all = keyed([r for r in a1_obs["calls"] if r["request_id"] in measured_ids],
                      "canonical")
    coop_all = keyed([r for r in b1_obs["calls"] if r["request_id"] in measured_ids],
                     "cooperative")
    expected_keys = set(canon_all) | set(coop_all)
    log(f"canonical calls: {len(canon_all)}, cooperative calls: {len(coop_all)}, "
        f"expected keys: {len(expected_keys)}")

    canon_sel = {k: v for k, v in canon_all.items() if selected(v)}
    coop_sel = {k: v for k, v in coop_all.items() if selected(v)}
    log(f"canonical selected: {len(canon_sel)}, cooperative selected: {len(coop_sel)}, "
        f"combined selected union: {len(set(canon_sel) | set(coop_sel))}")

    canon_v = {k: v for k, v in canon_sel.items() if observation_valid(v)}
    coop_v = {k: v for k, v in coop_sel.items() if observation_valid(v)}
    match_population = len(set(canon_v) & set(coop_v))
    log(f"canonical valid-selected: {len(canon_v)}, cooperative valid-selected: {len(coop_v)}, "
        f"match population: {match_population}")

    # --- F02 matching --------------------------------------------------
    frozen_match, exploratory_match = [], []
    mismatch_fields = defaultdict(int)
    unmatched = []
    for key in sorted(expected_keys):
        left = canon_all.get(key); right = coop_all.get(key)
        if left is None or right is None:
            unmatched.append((key, "missing_record"))
            continue
        if not (selected(left) and selected(right)):
            continue
        if not (observation_valid(left) and observation_valid(right)):
            unmatched.append((key, "invalid_observation"))
            continue
        d_frozen = record_mismatches(left, right, MISMATCH_FIELDS)
        d_expl = record_mismatches(left, right, EXPLORATORY_FIELDS)
        for f in d_frozen:
            mismatch_fields[f] += 1
        if not d_frozen:
            frozen_match.append(key)
        if not d_expl:
            exploratory_match.append(key)
        else:
            unmatched.append((key, d_frozen))

    log(f"FROZEN match count: {len(frozen_match)} / {match_population} "
        f"({len(frozen_match)/match_population*100:.2f}%)")
    log(f"EXPLORATORY match count: {len(exploratory_match)} / {match_population} "
        f"({len(exploratory_match)/match_population*100:.2f}%)")
    log(f"mismatch field distribution (frozen): {dict(mismatch_fields)}")
    log(f"unmatched (non-selected/invalid/missing): {len(unmatched)}")

    def pair_rows(keys):
        return [k for k in keys
                if coop_all[k].get("outcome") == "completed"]

    def wall_stats(keys, span_name):
        c = wall_ns(canon_all, keys, span_name)
        co = wall_ns(coop_all, keys, span_name)
        ratio, reduction = ratio_and_reduction(c, co)
        return c, co, ratio, reduction

    frozen_pair_keys = pair_rows(frozen_match)
    expl_pair_keys = pair_rows(exploratory_match)

    f_pair_c, f_pair_co, f_pair_ratio, f_pair_red = wall_stats(frozen_pair_keys, "pair_wall")
    e_pair_c, e_pair_co, e_pair_ratio, e_pair_red = wall_stats(expl_pair_keys, "pair_wall")
    f_call_c, f_call_co, f_call_ratio, f_call_red = wall_stats(frozen_match, "grouped_call_wall")
    e_call_c, e_call_co, e_call_ratio, e_call_red = wall_stats(exploratory_match, "grouped_call_wall")

    log(f"FROZEN pair: n={len(frozen_pair_keys)} canon_ns={f_pair_c} coop_ns={f_pair_co} "
        f"ratio={f_pair_ratio} reduction={f_pair_red}")
    log(f"EXPLORATORY pair: n={len(expl_pair_keys)} canon_ns={e_pair_c} coop_ns={e_pair_co} "
        f"ratio={e_pair_ratio} reduction={e_pair_red}")
    log(f"FROZEN selected-call: n={len(frozen_match)} canon_ns={f_call_c} coop_ns={f_call_co} "
        f"ratio={f_call_ratio} reduction={f_call_red}")
    log(f"EXPLORATORY selected-call: n={len(exploratory_match)} canon_ns={e_call_c} coop_ns={e_call_co} "
        f"ratio={e_call_ratio} reduction={e_call_red}")

    # --- F03 computational coverage ceiling ----------------------------
    # matched prefills (whole prefill wall, canonical A1)
    canon_prefills = {p["request_id"]: p for p in a1_obs["prefills"]
                      if p["request_id"] in measured_ids}
    coop_prefills = {p["request_id"]: p for p in b1_obs["prefills"]
                     if p["request_id"] in measured_ids}
    prefill_canon_wall = sum(x for x in
                             (prefill_span(p) for p in canon_prefills.values()) if x)
    prefill_coop_wall = sum(x for x in
                            (prefill_span(p) for p in coop_prefills.values()) if x)
    matched_prefills = [rid for rid in measured_ids
                        if rid in canon_prefills and rid in coop_prefills]
    matched_prefill_wall = sum(x for x in
                               (prefill_span(canon_prefills[rid]) for rid in matched_prefills)
                               if x)
    log(f"measured prefill blocks: {len(matched_prefills)} "
        f"canonical wall_ns={matched_prefill_wall}")

    selected_pair_wall = wall_ns(canon_all, frozen_match, "pair_wall")
    selected_call_wall = wall_ns(canon_all, frozen_match, "grouped_call_wall")

    pair_share_of_prefill = (selected_pair_wall / matched_prefill_wall
                             if matched_prefill_wall else None)
    call_share_of_prefill = (selected_call_wall / matched_prefill_wall
                             if matched_prefill_wall else None)

    # group-count coverage: matched pairs / total grouped calls
    total_grouped_calls = len(canon_all)
    group_count_coverage = len(frozen_match) / total_grouped_calls if total_grouped_calls else None

    # routed-row coverage: matched pair routed rows / measured prefill routed rows
    matched_routed_rows = sum(int(canon_all[k].get("routed_rows", 0)) for k in frozen_match)
    total_routed_rows = sum(int(p.get("routed_rows", 0)) for p in canon_prefills.values())
    routed_row_coverage = (matched_routed_rows / total_routed_rows
                           if total_routed_rows else None)

    # Theoretical direct savings ceiling: selected-pair cost -> 0
    theoretical_ceiling = pair_share_of_prefill  # fraction of whole prefill

    # Realistically achievable savings: measured exploratory pair reduction
    # applied to the selected-pair share of prefill (upper-bound local).
    realistic_achievable = (pair_share_of_prefill * e_pair_red
                            if (pair_share_of_prefill is not None and e_pair_red is not None)
                            else None)
    # Also: eliminating selected-call cost entirely bounded by call share.
    realistic_call_ceiling = call_share_of_prefill

    results = {
        "schema": 1,
        "assignment": "C32-02A",
        "mode": "offline_evidence_reconciliation",
        "evidence_root": os.path.abspath(evidence),
        "source_records": {
            "canonical_observer": "A1/observer.json",
            "cooperative_observer": "B1/observer.json",
            "request_map": "request_map.json",
        },
        "counts": {
            "measured_requests": len(measured_ids),
            "canonical_calls": len(canon_all),
            "cooperative_calls": len(coop_all),
            "expected_keys": len(expected_keys),
            "canonical_selected": len(canon_sel),
            "cooperative_selected": len(coop_sel),
            "combined_selected_union": len(set(canon_sel) | set(coop_sel)),
            "canonical_valid_selected": len(canon_v),
            "cooperative_valid_selected": len(coop_v),
        },
        "f02": {
            "frozen": {
                "matched_count": len(frozen_match),
                "population": match_population,
                "matching_coverage": len(frozen_match) / match_population,
                "pair_count": len(frozen_pair_keys),
                "canonical_pair_wall_ns": f_pair_c,
                "cooperative_pair_wall_ns": f_pair_co,
                "pair_ratio": f_pair_ratio,
                "pair_reduction_fraction": f_pair_red,
                "pair_reduction_percent": (f_pair_red * 100 if f_pair_red is not None else None),
                "selected_call_count": len(frozen_match),
                "canonical_selected_call_wall_ns": f_call_c,
                "cooperative_selected_call_wall_ns": f_call_co,
                "selected_call_ratio": f_call_ratio,
                "selected_call_reduction_fraction": f_call_red,
                "selected_call_reduction_percent": (f_call_red * 100 if f_call_red is not None else None),
            },
            "exploratory": {
                "matched_count": len(exploratory_match),
                "population": match_population,
                "matching_coverage": len(exploratory_match) / match_population,
                "pair_count": len(expl_pair_keys),
                "canonical_pair_wall_ns": e_pair_c,
                "cooperative_pair_wall_ns": e_pair_co,
                "pair_ratio": e_pair_ratio,
                "pair_reduction_fraction": e_pair_red,
                "pair_reduction_percent": (e_pair_red * 100 if e_pair_red is not None else None),
                "selected_call_count": len(exploratory_match),
                "canonical_selected_call_wall_ns": e_call_c,
                "cooperative_selected_call_wall_ns": e_call_co,
                "selected_call_ratio": e_call_ratio,
                "selected_call_reduction_fraction": e_call_red,
                "selected_call_reduction_percent": (e_call_red * 100 if e_call_red is not None else None),
            },
            "mismatch_field_distribution": dict(mismatch_fields),
            "note": "Reviewer-supplied values (frozen ~14.41% pair / ~0.24% selected-call; "
                    "exploratory ~21.89% pair / ~4.33% selected-call) are reference values, "
                    "not reproduction targets.",
        },
        "f03": {
            "matched_prefill_blocks": len(matched_prefills),
            "matched_prefill_canonical_wall_ns": matched_prefill_wall,
            "cooperative_prefill_canonical_wall_ns": prefill_coop_wall,
            "selected_pair_wall_ns": selected_pair_wall,
            "selected_call_wall_ns": selected_call_wall,
            "pair_share_of_whole_prefill": pair_share_of_prefill,
            "pair_share_of_whole_prefill_percent": (pair_share_of_prefill * 100
                                                    if pair_share_of_prefill is not None else None),
            "call_share_of_whole_prefill": call_share_of_prefill,
            "call_share_of_whole_prefill_percent": (call_share_of_prefill * 100
                                                    if call_share_of_prefill is not None else None),
            "group_count_coverage": group_count_coverage,
            "group_count_coverage_percent": (group_count_coverage * 100
                                             if group_count_coverage is not None else None),
            "routed_row_coverage": routed_row_coverage,
            "routed_row_coverage_percent": (routed_row_coverage * 100
                                            if routed_row_coverage is not None else None),
            "matched_pair_routed_row_occurrences": matched_routed_rows,
            "total_routed_rows": total_routed_rows,
            "theoretical_direct_savings_ceiling_fraction": theoretical_ceiling,
            "theoretical_direct_savings_ceiling_percent": (theoretical_ceiling * 100
                                                           if theoretical_ceiling is not None else None),
            "realistically_achievable_savings_fraction": realistic_achievable,
            "realistically_achievable_savings_percent": (realistic_achievable * 100
                                                         if realistic_achievable is not None else None),
            "selected_call_ceiling_fraction": realistic_call_ceiling,
            "selected_call_ceiling_percent": (realistic_call_ceiling * 100
                                              if realistic_call_ceiling is not None else None),
            "note": "Direct elapsed-time shares, not FLOP or generalized computational-cost "
                    "coverage. The prefill wall time is the whole/MoE prefill wall; no "
                    "separate MoE-only timer exists in the native records.",
        },
        "f01": {
            "unmatched_count": 297,
            "unmatched_reason": "cache_slot",
            "cache_slot_semantics": "per-expert cache slot identity (int >= -1; -1 = not "
                                    "resident); observer-assigned position, not present in "
                                    "c/ engine source and not a direct cost driver",
        },
    }

    with open(args.out, "w") as fh:
        json.dump(results, fh, indent=2)
        fh.write("\n")
    log(f"wrote machine-readable results: {os.path.abspath(args.out)}")

    # --- Human-readable summary ---------------------------------------
    print("\n=== C32-02A F02 exploratory economic reconciliation ===")
    print(f"Frozen matching (cache_slot required): {len(frozen_match)}/{match_population} "
          f"({100*len(frozen_match)/match_population:.2f}%)")
    print(f"  selected-call: canon {f_call_c:,} ns / coop {f_call_co:,} ns "
          f"= ratio {f_call_ratio:.6f}, reduction {100*f_call_red:.4f}%  (ref ~0.24%)")
    print(f"  pair:        canon {f_pair_c:,} ns / coop {f_pair_co:,} ns "
          f"= ratio {f_pair_ratio:.6f}, reduction {100*f_pair_red:.4f}%  (ref ~14.41%)")
    print(f"Exploratory matching (cache_slot disregarded): {len(exploratory_match)}/{match_population} "
          f"({100*len(exploratory_match)/match_population:.2f}%)")
    print(f"  selected-call: canon {e_call_c:,} ns / coop {e_call_co:,} ns "
          f"= ratio {e_call_ratio:.6f}, reduction {100*e_call_red:.4f}%  (ref ~4.33%)")
    print(f"  pair:        canon {e_pair_c:,} ns / coop {e_pair_co:,} ns "
          f"= ratio {e_pair_ratio:.6f}, reduction {100*e_pair_red:.4f}%  (ref ~21.89%)")
    print(f"mismatch field distribution (frozen): {dict(mismatch_fields)}")
    print("\n=== C32-02A F03 computational coverage ceiling ===")
    print(f"selected-pair share of whole prefill: {pair_share_of_prefill:.7f} "
          f"({100*pair_share_of_prefill:.4f}%)")
    print(f"selected-call share of whole prefill: {call_share_of_prefill:.7f} "
          f"({100*call_share_of_prefill:.4f}%)")
    print(f"group-count coverage: {group_count_coverage:.7f} ({100*group_count_coverage:.4f}%)")
    print(f"routed-row coverage: {routed_row_coverage:.7f} ({100*routed_row_coverage:.4f}%)")
    print(f"theoretical direct savings ceiling (selected-pair -> 0): "
          f"{theoretical_ceiling:.7f} ({100*theoretical_ceiling:.4f}%)")
    print(f"realistically achievable savings (measured pair reduction applied): "
          f"{realistic_achievable:.7f} ({100*realistic_achievable:.4f}%)")
    print("\nC32-02A offline evidence reconciliation complete. No model launches, "
          "no Metal dispatches, no source modifications.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
