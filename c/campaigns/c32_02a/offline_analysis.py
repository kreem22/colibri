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

Before economic conclusions become eligible for publication, a native
evidence completeness gate (derived from the C32-01B runner observer
contract) reconciles declared call counts, per-request grouped/recorded
counters, prefill completeness/dropped-call counters, call-level
incomplete flags, prefill/request identities and measured-request
coverage. Incomplete or inconsistent observations produce an
insufficient_evidence diagnostic (exit 2) with all conclusions nulled.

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
import hashlib
import tempfile
from collections import defaultdict
from pathlib import Path

OBSERVER_SCHEMA = 2
# C32-01B runner contract (runner.py observer_records): every request 1..12 has
# exactly one prefill summary; the top-level call_count declares the call-record
# total; per-call incomplete flags and per-request grouped/recorded counters are
# authoritative campaign evidence.
PREFILL_REQUEST_COUNT = 12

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


def completeness_gate(arm, obs, measured_ids):
    """Reconcile one arm's observer records against the C32-01B observer contract.

    Requirements are derived from the runner's actual observer semantics
    (c/campaigns/c32_01b/runner.py observer_records): exactly one prefill
    summary per request 1..12, complete=true, dropped_calls=0,
    recorded_calls == grouped_calls with 0 < grouped_calls <= 512, per-call
    incomplete=false, per-request call identities 1..grouped_calls, and the
    declared top-level call_count. Agreement between the two arms' observed
    populations is NOT a completeness criterion: symmetric record omissions
    are invisible to union-based matching. A disposable fixture that is
    internally self-consistent passes this gate; authenticity of the frozen
    production evidence is a separate publication-layer anchor property.
    """
    violations = []
    calls = obs.get("calls")
    prefills = obs.get("prefills")
    if not isinstance(calls, list) or not isinstance(prefills, list):
        return [f"{arm}: observer calls/prefills are not lists"], {}

    declared_count = obs.get("call_count")
    if type(declared_count) is not int or declared_count != len(calls):
        violations.append(f"{arm}: observer declared call_count {declared_count!r} "
                          f"!= {len(calls)} actual call records")

    by_id = {}
    duplicate_prefill = []
    for p in prefills:
        rid = p.get("request_id") if isinstance(p, dict) else None
        if type(rid) is not int or not 1 <= rid <= PREFILL_REQUEST_COUNT:
            violations.append(f"{arm}: malformed prefill request_id {rid!r}")
            continue
        if rid in by_id:
            duplicate_prefill.append(rid)
            continue
        by_id[rid] = p
    for rid in sorted(set(duplicate_prefill)):
        violations.append(f"{arm}: duplicate prefill identity request_id={rid}")
    missing_prefill = sorted(set(range(1, PREFILL_REQUEST_COUNT + 1)) - set(by_id))
    if missing_prefill:
        violations.append(f"{arm}: missing prefill identities {missing_prefill}")

    grouped = {}
    complete_prefills = 0
    dropped_total = 0
    for rid, p in sorted(by_id.items()):
        if p.get("complete") is not True:
            violations.append(f"{arm}: prefill request_id={rid} "
                              f"complete={p.get('complete')!r}")
        else:
            complete_prefills += 1
        dropped = p.get("dropped_calls")
        if type(dropped) is not int or dropped != 0:
            violations.append(f"{arm}: prefill request_id={rid} "
                              f"dropped_calls={dropped!r}")
        else:
            dropped_total += dropped
        grouped_calls = p.get("grouped_calls")
        recorded = p.get("recorded_calls")
        if type(grouped_calls) is not int or not 0 < grouped_calls <= 512:
            violations.append(f"{arm}: prefill request_id={rid} "
                              f"invalid grouped_calls {grouped_calls!r}")
            continue
        if recorded != grouped_calls:
            violations.append(f"{arm}: prefill request_id={rid} recorded_calls "
                              f"{recorded!r} != declared grouped_calls {grouped_calls}")
        grouped[rid] = grouped_calls

    missing_measured = sorted(measured_ids - set(grouped))
    if missing_measured:
        violations.append(f"{arm}: missing required measured requests {missing_measured}")

    observed = defaultdict(list)
    seen_call_ids = set()
    duplicate_call = []
    incomplete_calls = 0
    incomplete_keys = []
    for r in calls:
        rid, cid = r.get("request_id"), r.get("call_id")
        key = (rid, cid)
        if key in seen_call_ids:
            duplicate_call.append(key)
            continue
        seen_call_ids.add(key)
        observed[rid].append(cid)
        # F05-A: a call-level incomplete indicator that is not explicitly
        # false (true or missing) is a completeness violation, not merely a
        # diagnostic counter; the cited count always equals the counter.
        if r.get("incomplete") is not False:
            incomplete_calls += 1
            incomplete_keys.append(key)
    for key in sorted(set(duplicate_call), key=repr):
        violations.append(f"{arm}: duplicate call identity {key}")
    if incomplete_calls:
        violations.append(
            f"{arm}: {incomplete_calls} call record(s) with incomplete "
            f"indicator != false (true or missing): "
            f"{sorted(set(incomplete_keys), key=repr)[:8]}")
    for rid in sorted(set(grouped) | set(observed), key=repr):
        if rid not in grouped:
            violations.append(f"{arm}: request_id={rid!r} has "
                              f"{len(observed[rid])} recorded calls without a "
                              f"prefill summary")
            continue
        expected = set(range(1, grouped[rid] + 1))
        actual = set(observed.get(rid, []))
        if actual != expected:
            violations.append(
                f"{arm}: request_id={rid} declared grouped_calls={grouped[rid]} "
                f"but observed call identities reconcile to {len(actual)} "
                f"(missing {sorted(expected - actual)[:8]}, "
                f"unexpected {sorted(actual - expected)[:8]})")

    measured_observed = sum(1 for rid, cids in observed.items() if rid in measured_ids
                            for _ in cids)
    summary = {
        "declared_call_count": declared_count,
        "actual_call_records": len(calls),
        "prefill_summaries": len(prefills),
        "complete_prefill_summaries": complete_prefills,
        "dropped_calls_declared_total": dropped_total,
        "incomplete_call_records": incomplete_calls,
        "duplicate_prefill_identities": sorted(set(duplicate_prefill)),
        "duplicate_call_identities": len(set(duplicate_call)),
        "missing_prefill_identities": missing_prefill,
        "declared_measured_call_identities": sum(
            grouped[rid] for rid in grouped if rid in measured_ids),
        "observed_measured_call_identities": measured_observed,
    }
    return violations, summary


def wall_ns(records, keys, span_name):
    return sum(span(records[k], span_name) for k in keys if k in records)


def ratio_and_reduction(canonical_ns, cooperative_ns):
    if canonical_ns <= 0:
        return None, None
    ratio = cooperative_ns / canonical_ns
    return ratio, 1.0 - ratio


def divide(numerator, denominator):
    return numerator / denominator if denominator > 0 else None


def report_text(results):
    """Render only computed data; null is explicitly unavailable, never zero."""
    return ("C32-02A offline descriptive reconciliation (not screen acceptance; null = unavailable)\n"
            + json.dumps(results, indent=2, sort_keys=True, allow_nan=False) + "\n")


def atomic_write(path, text):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix=".analysis-", dir=path.parent)
    try:
        with os.fdopen(fd, "w") as fh:
            fh.write(text)
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


def main():
    ap = argparse.ArgumentParser(description="C32-02A offline evidence reconciliation")
    ap.add_argument("--evidence", default="docs/experiments/evidence/C32-01B/live",
                    help="path to committed C32-01B live evidence directory")
    ap.add_argument("--out", default="/tmp/c3202a/offline_analysis_results.json",
                    help="machine-readable results JSON path")
    ap.add_argument("--log", default=DEFAULT_LOG_PATH, help="execution log path")
    ap.add_argument("--report", help="deterministic human-readable report")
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
    b1_identity = load_json(os.path.join(evidence, "B1", "identity.json"))
    request_maps = {
        arm: load_json(os.path.join(evidence, arm, "request_map.json"))
        for arm in ("A0", "A1", "B0", "B1")
    }
    if not all(request_maps[a] == request_maps["A0"] for a in request_maps):
        raise SystemExit("request/repetition map differs between launch arms")

    measured = [i for i in request_maps["A1"] if not i.get("probe")]
    measured_ids = set(i["request_id"] for i in measured)
    if len(measured_ids) != len(measured):
        raise ValueError("duplicate measured request identity")
    request_identity = {
        i["request_id"]: {"artifact_id": i["artifact_id"],
                          "repetition": i["repetition"]}
        for i in measured
    }
    log(f"measured requests: {len(measured_ids)} "
        f"(repetitions {sorted(set(i['repetition'] for i in measured))}, "
        f"artifacts {sorted(set(i['artifact_id'] for i in measured))})")

    # --- Native evidence completeness gate -----------------------------
    # Derived from the C32-01B observer contract, NOT from agreement between
    # the two arms' observed populations. Incomplete or inconsistent
    # observations cannot yield a complete publishable result.
    gate_summaries = {}
    gate_violations = {}
    for arm, obs in (("A1", a1_obs), ("B1", b1_obs)):
        violations, summary = completeness_gate(arm, obs, measured_ids)
        gate_violations[arm] = violations
        gate_summaries[arm] = summary
        log(f"completeness gate {arm}: {len(violations)} violation(s)")
    all_violations = gate_violations["A1"] + gate_violations["B1"]
    if all_violations:
        log(f"completeness gate FAILED with {len(all_violations)} violation(s); "
            f"economic conclusions are not eligible for publication")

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
            if selected(left) or selected(right):
                unmatched.append((key, "selection_disagreement"))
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

    log(f"FROZEN match count: {len(frozen_match)} / {match_population}")
    log(f"EXPLORATORY match count: {len(exploratory_match)} / {match_population}")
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

    selected_pair_wall = wall_ns(canon_all, frozen_pair_keys, "pair_wall")
    selected_call_wall = wall_ns(canon_all, frozen_match, "grouped_call_wall")
    exploratory_selected_pair_wall = wall_ns(canon_all, expl_pair_keys, "pair_wall")
    exploratory_selected_call_wall = wall_ns(canon_all, exploratory_match, "grouped_call_wall")

    pair_share_of_prefill = (selected_pair_wall / matched_prefill_wall
                             if matched_prefill_wall else None)
    call_share_of_prefill = (selected_call_wall / matched_prefill_wall
                             if matched_prefill_wall else None)
    exploratory_pair_share_of_prefill = (exploratory_selected_pair_wall / matched_prefill_wall
                                         if matched_prefill_wall else None)
    exploratory_call_share_of_prefill = (exploratory_selected_call_wall / matched_prefill_wall
                                         if matched_prefill_wall else None)

    # group-count coverage: matched calls / total grouped calls (per population)
    total_grouped_calls = len(canon_all)
    frozen_group_count_coverage = (len(frozen_match) / total_grouped_calls
                                   if total_grouped_calls else None)
    exploratory_group_count_coverage = (len(exploratory_match) / total_grouped_calls
                                        if total_grouped_calls else None)

    # expert-group coverage: cooperative expert-group instances / total expert groups.
    # Each cooperative call contributes two cache-slot sides; total expert groups is the
    # sum of nonempty_groups across all canonical call records (per population).
    total_nonempty_groups = sum(int(canon_all[k].get("nonempty_groups", 0)) for k in canon_all)
    frozen_coop_expert_groups = sum(len(canon_all[k]["selected_experts"]) for k in frozen_pair_keys)
    exploratory_coop_expert_groups = sum(len(canon_all[k]["selected_experts"]) for k in expl_pair_keys)
    frozen_expert_group_coverage = (frozen_coop_expert_groups / total_nonempty_groups
                                    if total_nonempty_groups else None)
    exploratory_expert_group_coverage = (exploratory_coop_expert_groups / total_nonempty_groups
                                         if total_nonempty_groups else None)

    # routed-row coverage: matched pair_rows / total routed_rows (pair level, per population)
    # and matched routed_rows / total routed_rows (selected-call level, per population).
    # Numerator uses pair_rows (rows actually paired) for pair-level coverage;
    # denominator uses routed_rows (total rows routed across all measured calls).
    total_routed_rows = sum(int(p.get("routed_rows", 0)) for p in canon_prefills.values())
    total_pair_rows = sum(int(canon_all[k].get("pair_rows", 0)) for k in canon_all)
    frozen_pair_rows = sum(int(canon_all[k].get("pair_rows", 0)) for k in frozen_pair_keys)
    exploratory_pair_rows = sum(int(canon_all[k].get("pair_rows", 0)) for k in expl_pair_keys)
    frozen_selected_call_routed_rows = sum(int(canon_all[k].get("routed_rows", 0)) for k in frozen_match)
    exploratory_selected_call_routed_rows = sum(int(canon_all[k].get("routed_rows", 0)) for k in exploratory_match)
    frozen_pair_row_coverage = (frozen_pair_rows / total_routed_rows
                                if total_routed_rows else None)
    exploratory_pair_row_coverage = (exploratory_pair_rows / total_routed_rows
                                     if total_routed_rows else None)
    frozen_selected_call_routed_row_coverage = (frozen_selected_call_routed_rows / total_routed_rows
                                                if total_routed_rows else None)
    exploratory_selected_call_routed_row_coverage = (exploratory_selected_call_routed_rows / total_routed_rows
                                                     if total_routed_rows else None)

    # Direct pair savings per population: (canonical_pair - coop_pair) / whole prefill
    # Descriptive arithmetic relationships, not established causal end-to-end savings.
    strict_direct_pair_savings = ((f_pair_c - f_pair_co) / matched_prefill_wall
                                  if matched_prefill_wall else None)
    exploratory_direct_pair_savings = ((e_pair_c - e_pair_co) / matched_prefill_wall
                                       if matched_prefill_wall else None)

    # Theoretical direct savings ceiling: selected-pair cost -> 0
    theoretical_ceiling = pair_share_of_prefill  # fraction of whole prefill

    # Realistically achievable savings: direct pair savings as a share of whole prefill
    # (frozen population baseline; descriptive, not causal end-to-end).
    realistic_achievable = strict_direct_pair_savings
    # Also: eliminating selected-call cost entirely bounded by call share.
    realistic_call_ceiling = call_share_of_prefill

    results = {
        "schema": 2,
        "assignment": "C32-02A",
        "mode": "offline_evidence_reconciliation",
        "evidence_root": "C32-01B/live",
        "input_sha256": {
            f"{arm}/{name}": hashlib.sha256(
                Path(evidence, arm, name).read_bytes()).hexdigest()
            for arm, name in (("A1", "observer.json"), ("B1", "observer.json"),
                              ("B1", "identity.json"),
                              *((arm, "request_map.json") for arm in request_maps))
        },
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
        "completeness": {
            "contract": "C32-01B runner observer_records/_coverage_accounting",
            "status": "violations" if all_violations else "verified",
            "violations": all_violations,
            "arms": gate_summaries,
            "note": "Reconciles each arm's observer records against the runner's "
                    "declared campaign evidence (top-level call_count, per-request "
                    "grouped_calls/recorded_calls counters, prefill completeness and "
                    "dropped-call counters, per-call incomplete flags, request 1..12 "
                    "prefill identities and measured-request coverage). Agreement "
                    "between the two arms' observed populations is not a "
                    "completeness criterion. A self-consistent disposable fixture "
                    "passes this gate; anchoring production regeneration to the "
                    "authorized native evidence is a separate publication-layer "
                    "property enforced by publication.py.",
        },
        "f02": {
            "frozen": {
                "matched_count": len(frozen_match),
                "population": match_population,
                "matching_coverage": divide(len(frozen_match), match_population),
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
                "matching_coverage": divide(len(exploratory_match), match_population),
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
            "note": "Frozen matching requires all identity fields; exploratory matching "
                    "disregards final cache_slot only. Neither is screen acceptance.",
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
            "strict_direct_pair_savings_fraction": strict_direct_pair_savings,
            "strict_direct_pair_savings_percent": (strict_direct_pair_savings * 100
                                                   if strict_direct_pair_savings is not None else None),
            "exploratory_direct_pair_savings_fraction": exploratory_direct_pair_savings,
            "exploratory_direct_pair_savings_percent": (exploratory_direct_pair_savings * 100
                                                        if exploratory_direct_pair_savings is not None else None),
            "frozen_group_count_coverage": frozen_group_count_coverage,
            "frozen_group_count_coverage_percent": (frozen_group_count_coverage * 100
                                                    if frozen_group_count_coverage is not None else None),
            "exploratory_group_count_coverage": exploratory_group_count_coverage,
            "exploratory_group_count_coverage_percent": (exploratory_group_count_coverage * 100
                                                         if exploratory_group_count_coverage is not None else None),
            "frozen_coop_expert_groups": frozen_coop_expert_groups,
            "exploratory_coop_expert_groups": exploratory_coop_expert_groups,
            "total_nonempty_groups": total_nonempty_groups,
            "frozen_expert_group_coverage": frozen_expert_group_coverage,
            "frozen_expert_group_coverage_percent": (frozen_expert_group_coverage * 100
                                                     if frozen_expert_group_coverage is not None else None),
            "exploratory_expert_group_coverage": exploratory_expert_group_coverage,
            "exploratory_expert_group_coverage_percent": (exploratory_expert_group_coverage * 100
                                                          if exploratory_expert_group_coverage is not None else None),
            "frozen_pair_row_coverage": frozen_pair_row_coverage,
            "frozen_pair_row_coverage_percent": (frozen_pair_row_coverage * 100
                                                 if frozen_pair_row_coverage is not None else None),
            "exploratory_pair_row_coverage": exploratory_pair_row_coverage,
            "exploratory_pair_row_coverage_percent": (exploratory_pair_row_coverage * 100
                                                      if exploratory_pair_row_coverage is not None else None),
            "frozen_pair_pair_row_occurrences": frozen_pair_rows,
            "exploratory_pair_pair_row_occurrences": exploratory_pair_rows,
            "frozen_selected_call_routed_row_coverage": frozen_selected_call_routed_row_coverage,
            "frozen_selected_call_routed_row_coverage_percent": (frozen_selected_call_routed_row_coverage * 100
                                                                 if frozen_selected_call_routed_row_coverage is not None else None),
            "exploratory_selected_call_routed_row_coverage": exploratory_selected_call_routed_row_coverage,
            "exploratory_selected_call_routed_row_coverage_percent": (exploratory_selected_call_routed_row_coverage * 100
                                                                      if exploratory_selected_call_routed_row_coverage is not None else None),
            "frozen_selected_call_routed_row_occurrences": frozen_selected_call_routed_rows,
            "exploratory_selected_call_routed_row_occurrences": exploratory_selected_call_routed_rows,
            "total_pair_rows": total_pair_rows,
            "total_routed_rows": total_routed_rows,
            "theoretical_direct_savings_ceiling_fraction": theoretical_ceiling,
            "theoretical_direct_savings_ceiling_percent": (theoretical_ceiling * 100
                                                           if theoretical_ceiling is not None else None),
            "exploratory_theoretical_direct_savings_ceiling_fraction": exploratory_pair_share_of_prefill,
            "exploratory_theoretical_direct_savings_ceiling_percent": (exploratory_pair_share_of_prefill * 100
                                                                        if exploratory_pair_share_of_prefill is not None else None),
            "realistically_achievable_savings_fraction": realistic_achievable,
            "realistically_achievable_savings_percent": (realistic_achievable * 100
                                                         if realistic_achievable is not None else None),
            "selected_call_ceiling_fraction": realistic_call_ceiling,
            "selected_call_ceiling_percent": (realistic_call_ceiling * 100
                                              if realistic_call_ceiling is not None else None),
            "exploratory_realistically_achievable_savings_fraction": exploratory_direct_pair_savings,
            "exploratory_realistically_achievable_savings_percent": (exploratory_direct_pair_savings * 100
                                                                     if exploratory_direct_pair_savings is not None else None),
            "note": "Direct elapsed-time shares, not FLOP or generalized computational-cost "
                    "coverage. The prefill wall time is the whole/MoE prefill wall; no "
                    "separate MoE-only timer exists in the native records. Strict and "
                    "exploratory populations are reported separately; no reduction from "
                    "one population is applied to the other. Pair-row coverage uses the "
                    "pair_rows field (rows paired) as numerator and routed_rows (total "
                    "rows routed) as denominator; selected-call coverage uses routed_rows "
                    "for both numerator and denominator.",
        },
        "f01": {
            "unmatched_count": match_population - len(frozen_match),
            "unmatched_reason": (next(iter(mismatch_fields)) if len(mismatch_fields) == 1
                                 else "multiple_fields" if mismatch_fields else None),
            "mismatch_field_distribution": dict(mismatch_fields),
            "excluded_records": len(unmatched),
            "cache_slot_semantics": "actual engine-internal LCache slot array index "
                                    "(int)(s - lc->slots) recorded in c32_econ_cache_result() "
                                    "at c/qwen36.c ~line 8149; not observer-assigned, not an "
                                    "LRU rank; differing final slot identities establish "
                                    "differing placements only, not economic equivalence or "
                                    "non-equivalence",
            "b1_pair_policy": b1_identity["switches"]["COLI_C31_PAIR_POLICY"],
            "one_attempt_per_call": "enforced through c31_attempted flag inside moe_gq_run "
                                    "at c/qwen36.c ~line 9478 (c31_acquire_pair_attempt_at)",
            "architectural_note": "The engine baseline enforces one attempt per call. "
                                  "Campaign policy is reported from B1 identity, not inferred "
                                  "from slot differences. Arithmetic is descriptive, not causal.",
        },
    }

    # Absence of matching observations is not evidence of zero cost/savings.
    # Counts and accumulated raw ns remain diagnostic; conclusions are nullable.
    reasons = []
    for population, keys, pair_keys in (
            ("frozen", frozen_match, frozen_pair_keys),
            ("exploratory", exploratory_match, expl_pair_keys)):
        block = results["f02"][population]
        available = bool(keys and pair_keys and block["canonical_pair_wall_ns"] > 0
                         and block["canonical_selected_call_wall_ns"] > 0)
        block["status"] = "available" if available else "insufficient_evidence"
        if not available:
            reasons.append(f"{population}: no usable matched timing population")
            for key in block:
                if "ratio" in key or "reduction" in key:
                    block[key] = None
            for key in results["f03"]:
                belongs = (key.startswith("exploratory") if population == "exploratory"
                           else not key.startswith("exploratory"))
                if belongs:
                    if any(term in key for term in
                           ("coverage", "share", "savings", "ceiling")):
                        results["f03"][key] = None
    prefill_available = (
        bool(measured_ids) and set(canon_prefills) == measured_ids
        and set(coop_prefills) == measured_ids
        and all(prefill_span(p) is not None and prefill_span(p) > 0
                for p in [*canon_prefills.values(), *coop_prefills.values()]))
    if not prefill_available:
        reasons.append("incomplete or unavailable measured prefill timing")
        for key in results["f03"]:
            if any(term in key for term in ("share", "savings", "ceiling")):
                results["f03"][key] = None
    if not total_routed_rows or not total_nonempty_groups:
        reasons.append("unavailable routed-row or expert-group denominator")
    if unmatched:
        reasons.append("missing, invalid or non-slot-mismatched records")
    if all_violations:
        reasons.append(f"native evidence completeness gate: "
                       f"{len(all_violations)} violation(s)")
        # Incomplete or inconsistent observations yield no complete publishable
        # result: every economic conclusion is nulled. Counts and accumulated raw
        # ns remain diagnostic; null never means zero benefit or failure.
        for population in ("frozen", "exploratory"):
            block = results["f02"][population]
            block["status"] = "insufficient_evidence"
            for key in block:
                if "ratio" in key or "reduction" in key:
                    block[key] = None
        for key in results["f03"]:
            if any(term in key for term in ("coverage", "share", "savings", "ceiling")):
                results["f03"][key] = None
    results["status"] = "insufficient_evidence" if reasons else "complete"
    results["status_reasons"] = reasons
    # Prepare BOTH representations before publishing either. Invalid input raises
    # before this boundary. An insufficient result is an explicit diagnostic,
    # exits 2, and cannot pass the publication gate.
    encoded = json.dumps(results, indent=2, sort_keys=True, allow_nan=False) + "\n"
    report = report_text(results)
    if args.report:
        atomic_write(args.report, report)
    atomic_write(args.out, encoded)
    print(report, end="")
    return 2 if reasons else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, TypeError) as exc:
        print(f"analysis failed; no successful result: {exc}", file=sys.stderr)
        sys.exit(1)
