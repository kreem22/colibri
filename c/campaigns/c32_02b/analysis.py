#!/usr/bin/env python3
"""C32-02B offline analytical pipeline: within-call cooperative computational
coverage and economic ceiling.

Strictly offline. Read-only with respect to native evidence, the accepted
C32-02A campaign, and the engine source. Writes only the requested output
file(s). Deterministic: repeated runs over identical inputs produce
byte-identical results JSON.

Deliverable stages:
  B01  structural source-path inventory validation (structural_paths.json)
  B02  machine-readable native evidence coverage inventory
  B03  conditional economic model, break-even table, sensitivity scenarios
  B04  architectural alternatives register (research alternatives only)
  B05  evidence-based disposition with unsupported-extrapolation guards

Quantity classes used throughout:
  measured    - directly present in native evidence (digest-verified)
  bounded     - a strict bound derivable from measured quantities plus
                stated structural rules (e.g. distinct-group caps; not an
                elapsed-time or computational-cost bound)
  hypothetical- an explicit assumption-bearing construct; may not establish
                 an unconditional conclusion in either direction
  unknown     - a quantity the evidence does not establish

Exit codes: 0 complete; 2 evidence insufficiency or inconsistency.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import sys

SCHEMA = "colibri-c32-02b-analysis-v2"
ANALYTICS_VERSION = "c32-02b-r1"

# --- Frozen native evidence authority -------------------------------------
# Digests independently established at R5 from the committed C32-01B live
# evidence (see c/campaigns/c32_02a/NATIVE_EVIDENCE_AUTHORITY.json, frozen at
# commit 48098cfeb7aea743373374b50f66c5f71d7f0496). Embedded here so this
# campaign is self-contained; cross-checked against the authority file when
# present. Authorization derives from this committed inventory only, never
# from any derived result, regenerated archive or fixture.
FROZEN_NATIVE_INPUTS = {
    "A0/request_map.json": "f871035b9a06390ab98e9f73dbd74a20d282e3699eb92b450eee04b112f592fc",
    "A1/observer.json": "2662460083c728c955bf9ad589f286f175946c075a09bf1a629626df4f9faa84",
    "A1/request_map.json": "f871035b9a06390ab98e9f73dbd74a20d282e3699eb92b450eee04b112f592fc",
    "B0/request_map.json": "f871035b9a06390ab98e9f73dbd74a20d282e3699eb92b450eee04b112f592fc",
    "B1/identity.json": "006060fa5da0ecacafd485d33922634b8e539cf6270ad036bb7368fa4deda923",
    "B1/observer.json": "189610dd0066934e6c299d9ae90a846959cddd9612bbfe84c7acca166aa28889",
    "B1/request_map.json": "f871035b9a06390ab98e9f73dbd74a20d282e3699eb92b450eee04b112f592fc",
}
NATIVE_LIVE_DIR = os.path.join("docs", "experiments", "evidence", "C32-01B", "live")
AUTHORITY_PATH = os.path.join("c", "campaigns", "c32_02a", "NATIVE_EVIDENCE_AUTHORITY.json")
ACCEPTED_RESULTS_PATH = os.path.join("c", "campaigns", "c32_02a", "offline_analysis_results.json")
STRUCTURAL_PATHS_PATH = os.path.join("c", "campaigns", "c32_02b", "structural_paths.json")

# Accepted C32-02A-R5 headline economics (independently reproduced at entry).
# Used as the reproduction target; never as an input to new conclusions.
ACCEPTED_HEADLINE = {
    "grouped_call_coverage": 0.85,
    "expert_group_coverage": 680.0 / 67640.0,
    "pair_row_coverage": 7474.0 / 1168640.0,
    "selected_pair_reduction": 0.21894835453363581,
    "selected_call_reduction": 0.04334260354562347,
    "direct_pair_savings_share": 0.001131381902486679,
    "zero_cost_pair_ceiling": 0.005167345993060985,
}

WHOLE_PREFILL_HURDLE = 0.01
SELECTED_CALL_HURDLE = 0.05

SPAN_KEYS = [
    "acquisition", "admission", "caller_body", "canonical_continuation",
    "canonical_owner_release", "completion_join", "grouped_call_wall",
    "helper_body", "helper_creation", "helper_worker_configuration",
    "ordered_accumulation", "ownership_release", "pair_wall",
    "scratch_allocation", "scratch_release", "selection", "worker_configuration",
    "worker_restore",
]

OBSERVED_COMPONENT_SPANS = [
    "admission", "worker_configuration", "worker_restore", "helper_creation",
    "scratch_allocation", "scratch_release", "ownership_release",
]
WORKLOAD_SPANS = ["acquisition"]
JOIN_SPANS = ["completion_join"]
BODY_SPANS = ["caller_body", "helper_body"]


class EvidenceError(RuntimeError):
    pass


class UnsupportedExtrapolation(ValueError):
    """Raised when an unknown-class quantity would drive a conclusion."""


# --- Loading and authority -------------------------------------------------

def sha256_file(path: str) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def verify_native_authority(repo: str) -> dict:
    """Verify the exact seven required native inputs against the frozen
    digest inventory. Rejects missing, additional, malformed or mismatched
    entries. Never derives authorization from mutable state."""
    live = os.path.join(repo, NATIVE_LIVE_DIR)
    if not os.path.isdir(live):
        raise EvidenceError(f"native evidence directory missing: {live}")
    problems = []
    digests = {}
    for rel, expected in sorted(FROZEN_NATIVE_INPUTS.items()):
        if not isinstance(rel, str) or not isinstance(expected, str) or len(expected) != 64:
            problems.append(f"malformed authority entry for {rel!r}")
            continue
        path = os.path.join(live, rel)
        if not os.path.isfile(path):
            problems.append(f"missing required input: {rel}")
            continue
        actual = sha256_file(path)
        digests[rel] = actual
        if actual != expected:
            problems.append(f"digest mismatch for {rel}: expected {expected}, got {actual}")
    # Additional files under live/ that are not in the authority are not
    # evidence inputs; they are ignored for authorization but recorded.
    on_disk = set()
    for root, _dirs, files in os.walk(live):
        for name in files:
            rel = os.path.relpath(os.path.join(root, name), live)
            on_disk.add(rel.replace(os.sep, "/"))
    extra = sorted(on_disk - set(FROZEN_NATIVE_INPUTS))
    if problems:
        raise EvidenceError("native evidence authority verification failed: " + "; ".join(problems))
    # Cross-check against the committed R5 authority file when present.
    authority_cross = None
    auth_path = os.path.join(repo, AUTHORITY_PATH)
    if os.path.isfile(auth_path):
        with open(auth_path, "r", encoding="utf-8") as f:
            authority = json.load(f)
        entries = authority.get("inputs")
        if not isinstance(entries, dict):
            raise EvidenceError("R5 authority file has malformed inputs inventory")
        if entries != FROZEN_NATIVE_INPUTS:
            raise EvidenceError("embedded digests disagree with committed R5 authority file")
        authority_cross = "consistent_with_r5_authority_file"
    return {
        "status": "verified",
        "required_inputs": len(FROZEN_NATIVE_INPUTS),
        "verified_inputs": len(digests),
        "digests": digests,
        "non_authority_files_under_live": extra,
        "r5_authority_cross_check": authority_cross,
    }


def load_native(repo: str) -> dict:
    live = os.path.join(repo, NATIVE_LIVE_DIR)

    def load(rel):
        with open(os.path.join(live, rel), "r", encoding="utf-8") as f:
            return json.load(f)

    return {
        "a0_map": load("A0/request_map.json"),
        "a1_observer": load("A1/observer.json"),
        "a1_map": load("A1/request_map.json"),
        "b0_map": load("B0/request_map.json"),
        "b1_identity": load("B1/identity.json"),
        "b1_observer": load("B1/observer.json"),
        "b1_map": load("B1/request_map.json"),
    }


# --- Span helpers (same defensive semantics as accepted C32-02A) ----------

def span_duration_ns(value) -> int | None:
    """Duration of a [start, end] ns span, or None when not a valid pair of
    non-negative integers with end >= start. Some spans (notably
    canonical_owner_release) can carry [[0,0],[0,0]] shapes in native
    records; never blanket-convert."""
    if not isinstance(value, list) or len(value) != 2:
        return None
    s, e = value
    if not isinstance(s, int) or not isinstance(e, int):
        return None
    if s < 0 or e < 0 or e < s:
        return None
    return e - s


def span_sum_ns(call: dict, key: str) -> int:
    d = span_duration_ns(call.get("timing_ns", {}).get(key))
    return d if d is not None else 0


# --- B01: structural path validation ---------------------------------------

def validate_structural_paths(repo: str) -> dict:
    with open(os.path.join(repo, STRUCTURAL_PATHS_PATH), "r", encoding="utf-8") as f:
        inventory = json.load(f)
    engine_rel = inventory.get("engine_file")
    if not isinstance(engine_rel, str):
        raise EvidenceError("structural inventory has no engine_file")
    engine_path = os.path.join(repo, engine_rel)
    if not os.path.isfile(engine_path):
        raise EvidenceError(f"engine source missing: {engine_rel}")
    with open(engine_path, "r", encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    entries = inventory.get("entries")
    if not isinstance(entries, list) or not entries:
        raise EvidenceError("structural inventory has no entries")
    checked = []
    failures = []
    for entry in entries:
        eid = entry.get("id", "<unlabeled>")
        symbol = entry.get("symbol")
        line = entry.get("line")
        if not isinstance(symbol, str) or not isinstance(line, int):
            failures.append(f"{eid}: malformed entry")
            continue
        window = lines[max(0, line - 4):min(len(lines), line + 3)]
        if any(symbol in w for w in window):
            checked.append(eid)
        else:
            failures.append(f"{eid}: symbol {symbol!r} not found near line {line}")
    if failures:
        raise EvidenceError("structural path validation failed: " + "; ".join(failures))
    return {"status": "validated", "engine_file": engine_rel,
            "entries_checked": len(checked), "entry_ids": checked}


# --- Economics reproduction (independent matcher) --------------------------

def _measured_ids(request_map: list) -> set:
    return {entry["request_id"] for entry in request_map if not entry.get("probe")}


def reproduce_economics(repo: str, native: dict) -> dict:
    """Independent reproduction of the accepted C32-02A-R5 exploratory
    economics from raw native records, then comparison against the accepted
    published results (read-only target, never an input)."""
    meas_b1 = _measured_ids(native["b1_map"])
    meas_a1 = _measured_ids(native["a1_map"])
    b1_calls = [c for c in native["b1_observer"]["calls"] if c["request_id"] in meas_b1]
    a1_calls = [c for c in native["a1_observer"]["calls"] if c["request_id"] in meas_a1]

    def index(calls):
        out = {}
        for c in calls:
            out[(c["request_id"], c["call_id"])] = c
        return out

    ib, ia = index(b1_calls), index(a1_calls)

    def selected(call):
        return bool(call.get("selected_experts")) and call["selected_experts"][0] >= 0

    # Matching contract: identities present in both arms and selected in both.
    matched = sorted(k for k in (set(ib) & set(ia)) if selected(ib[k]) and selected(ia[k]))
    # Pair population: matched calls whose cooperative outcome is completed.
    pair_keys = [k for k in matched if ib[k].get("outcome") == "completed"]

    groups = sum(int(ia[k].get("nonempty_groups", 0)) for k in ia)
    routed = sum(int(ia[k].get("routed_rows", 0)) for k in ia)

    def wall(keys, records, key):
        return sum(span_sum_ns(records[k], key) for k in keys if k in records)

    coop_groups = sum(len(ia[k]["selected_experts"]) for k in pair_keys)
    pair_rows = sum(int(ia[k].get("pair_rows", 0)) for k in pair_keys)
    # Canonical-arm pair wall: A1 records observer-only selection; its
    # pair_wall span carries the would-be pair cost baseline.
    canon_pair_a1 = wall(pair_keys, ia, "pair_wall")
    coop_pair_b1 = wall(pair_keys, ib, "pair_wall")
    canon_call_a1 = wall(pair_keys, ia, "grouped_call_wall")
    coop_call_b1 = wall(pair_keys, ib, "grouped_call_wall")

    matched_prefill_ids = meas_a1 & meas_b1
    def prefill_wall(observer, ids):
        total = 0
        for p in observer["prefills"]:
            if p["request_id"] in ids:
                d = span_duration_ns(p.get("prefill_wall_ns"))
                if d is None:
                    raise EvidenceError("invalid prefill_wall_ns")
                total += d
        return total

    prefill_wall_ns = prefill_wall(native["a1_observer"], matched_prefill_ids)

    def reduction(canon_ns, coop_ns):
        if canon_ns <= 0:
            return 0.0
        return 1.0 - (coop_ns / canon_ns)

    values = {
        "grouped_call_coverage": len(matched) / len(ia) if ia else 0.0,
        "expert_group_coverage": coop_groups / groups if groups else 0.0,
        "pair_row_coverage": pair_rows / routed if routed else 0.0,
        "selected_pair_reduction": reduction(canon_pair_a1, coop_pair_b1),
        "selected_call_reduction": reduction(canon_call_a1, coop_call_b1),
        "direct_pair_savings_share": (canon_pair_a1 - coop_pair_b1) / prefill_wall_ns if prefill_wall_ns else 0.0,
        "zero_cost_pair_ceiling": canon_pair_a1 / prefill_wall_ns if prefill_wall_ns else 0.0,
    }
    intermediates = {
        "matched_selected_calls": len(matched),
        "completed_pair_calls": len(pair_keys),
        "b1_measured_calls": len(ib),
        "a1_measured_calls": len(ia),
        "canonical_arm_selected_calls": len(pair_keys),
        "cooperative_arm_selected_calls": len(pair_keys),
        "nonempty_groups_total": groups,
        "coop_groups": coop_groups,
        "routed_rows_total": routed,
        "pair_rows_total": pair_rows,
        "canon_pair_wall_ns": canon_pair_a1,
        "coop_pair_wall_ns": coop_pair_b1,
        "canon_call_wall_ns": canon_call_a1,
        "coop_call_wall_ns": coop_call_b1,
        "matched_prefill_wall_ns": prefill_wall_ns,
        "matched_prefill_requests": len(matched_prefill_ids),
    }
    return {"values": values, "intermediates": intermediates}


def compare_against_accepted(values: dict, repo: str) -> dict:
    """Compare reproduction against the accepted published results file
    (read-only). Exact float equality expected because the arithmetic is
    deterministic over identical integer inputs."""
    target_path = os.path.join(repo, ACCEPTED_RESULTS_PATH)
    target = None
    if os.path.isfile(target_path):
        with open(target_path, "r", encoding="utf-8") as f:
            published = json.load(f)
        f03 = published.get("f03") or {}
        f02 = published.get("f02") or {}
        expl = f02.get("exploratory") or {}
        target = {
            "grouped_call_coverage": f03.get("exploratory_group_count_coverage"),
            "expert_group_coverage": f03.get("exploratory_expert_group_coverage"),
            "pair_row_coverage": f03.get("exploratory_pair_row_coverage"),
            "selected_pair_reduction": expl.get("pair_reduction_fraction"),
            "selected_call_reduction": expl.get("selected_call_reduction_fraction"),
            "direct_pair_savings_share": f03.get("exploratory_direct_pair_savings_fraction"),
            "zero_cost_pair_ceiling": f03.get("exploratory_theoretical_direct_savings_ceiling_fraction"),
        }
    comparisons = {}
    for key, reproduced in sorted(values.items()):
        expected = ACCEPTED_HEADLINE[key]
        target_value = (target or {}).get(key)
        comparisons[key] = {
            "reproduced": reproduced,
            "accepted_headline": expected,
            "published_target": target_value,
            "matches_headline": reproduced == expected,
            "matches_published": (target_value is None) or (reproduced == target_value),
        }
    all_ok = all(c["matches_headline"] and c["matches_published"] for c in comparisons.values())
    return {"status": "pass" if all_ok else "fail", "comparisons": comparisons}


# --- B02: evidence coverage inventory --------------------------------------

CALL_FIELDS = [
    "kind", "request_id", "call_id", "layer", "forward_width", "d_dim", "i_dim",
    "nonempty_groups", "routed_rows", "pair_rows", "candidate_count",
    "selected_experts", "selected_widths", "selected_position",
    "preceding_groups", "following_groups", "selection_observer_only",
    "outcome", "incomplete", "observer_schema",
    "cache_observed", "cache_pre_pair_resident", "cache_joint_observed",
    "cache_access_observed", "timing_ns",
]
CALL_TIMING_FIELDS = SPAN_KEYS

PREFILL_FIELDS = [
    "kind", "request_id", "complete", "dropped_calls", "grouped_calls",
    "recorded_calls", "prefill_wall_ns", "routed_rows",
]

MISSING_QUANTITIES = [
    {"quantity": "per-group execution wall times", "needed_for": "time-weighted candidate coverage",
     "status": "not_recorded", "consequence": "candidate pair wall shares cannot be established from evidence"},
    {"quantity": "unselected candidate identities and widths", "needed_for": "hypothetical coverage beyond the selected pair",
     "status": "not_recorded", "consequence": "candidate_count gives instance counts only; widths of non-selected candidates are unknown"},
    {"quantity": "per-group cache states", "needed_for": "cache effect attribution beyond the selected pair",
     "status": "not_recorded", "consequence": "cache fields cover the observed pair/snapshot window only"},
    {"quantity": "computational workloads (FLOPs, MAC counts, token-level work)", "needed_for": "work-normalized economics",
     "status": "not_recorded", "consequence": "economics remain elapsed-time based"},
    {"quantity": "refusal reason codes in observer records", "needed_for": "refusal taxonomy from evidence",
     "status": "not_recorded", "consequence": "no-candidate and refusal causes must come from source reading, not records"},
    {"quantity": "per-group routed-row distribution within a call", "needed_for": "width distribution beyond selected pairs",
     "status": "not_recorded", "consequence": "only pair_rows and routed_rows totals are available"},
]


def build_evidence_inventory(native: dict) -> dict:
    """Machine-readable inventory: which quantities can be reconstructed per
    request / grouped call / layer from the native records, and which cannot.
    Field availability is derived from the actual records, not assumed."""
    inv = {}
    for arm in ("a1", "b1"):
        observer = native[f"{arm}_observer"]
        calls = observer.get("calls", [])
        prefills = observer.get("prefills", [])
        field_presence = {}
        for field in CALL_FIELDS:
            present = sum(1 for c in calls if field in c)
            field_presence[field] = {"present_in": present, "of": len(calls),
                                     "complete": present == len(calls) and len(calls) > 0}
        timing_presence = {}
        for key in CALL_TIMING_FIELDS:
            present = sum(1 for c in calls if key in (c.get("timing_ns") or {}))
            valid = sum(1 for c in calls if span_duration_ns((c.get("timing_ns") or {}).get(key)) is not None)
            timing_presence[key] = {"present_in": present, "valid_span_in": valid, "of": len(calls)}
        prefill_presence = {}
        for field in PREFILL_FIELDS:
            present = sum(1 for p in prefills if field in p)
            prefill_presence[field] = {"present_in": present, "of": len(prefills),
                                       "complete": present == len(prefills) and len(prefills) > 0}
        layers = sorted({c.get("layer") for c in calls if isinstance(c.get("layer"), int)})
        inv[arm] = {
            "call_records": len(calls),
            "prefill_records": len(prefills),
            "layers_observed": layers,
            "call_field_presence": field_presence,
            "call_timing_span_presence": timing_presence,
            "prefill_field_presence": prefill_presence,
            "declared_call_count": observer.get("call_count"),
            "declared_count_matches_records": observer.get("call_count") == len(calls),
        }
    identity = native["b1_identity"]
    inv["identity"] = {
        "model": identity.get("model") or identity.get("model_path") or "present",
        "keys": sorted(identity.keys()) if isinstance(identity, dict) else None,
    }
    inv["quantities_available"] = {
        "per_request": ["prefill_wall_ns", "routed_rows", "complete", "dropped_calls",
                        "grouped_calls", "recorded_calls", "call identities", "outcome",
                        "per-call grouped_call_wall", "candidate_count per call"],
        "per_grouped_call": ["layer", "forward_width", "d_dim", "i_dim", "nonempty_groups",
                             "routed_rows", "pair_rows", "candidate_count",
                             "selected_experts", "selected_widths", "selected_position",
                             "preceding_groups", "following_groups", "outcome", "incomplete",
                             "18 timing spans incl. acquisition/admission/helper lifecycle/join/accumulation",
                             "cache observation fields for the pair window"],
        "per_layer": ["call counts and dimensions via call records grouped by layer"],
    }
    inv["quantities_missing"] = MISSING_QUANTITIES
    return inv


# --- B02 structural coverage accounting ------------------------------------

def structural_coverage_accounting(native: dict) -> dict:
    """Candidate/call accounting underlying the coverage bounds. All group
    caps are distinct-group caps computed without assuming candidate
    disjointness (overlaps only reduce the bound)."""
    meas = _measured_ids(native["b1_map"])
    calls = [c for c in native["b1_observer"]["calls"] if c["request_id"] in meas]
    a1_meas = _measured_ids(native["a1_map"])
    a1_calls = [c for c in native["a1_observer"]["calls"] if c["request_id"] in a1_meas]

    candidate_total = sum(c["candidate_count"] for c in calls)
    groups_total = sum(c["nonempty_groups"] for c in calls)
    routed_total = sum(c["routed_rows"] for c in calls)
    selected = [c for c in calls if c.get("selected_experts") and c["selected_experts"][0] >= 0]
    no_candidate = [c for c in calls if c.get("outcome") == "no_candidate"]

    def wall(cs):
        return sum(span_sum_ns(c, "grouped_call_wall") for c in cs)

    distinct_group_bound = min(2 * candidate_total, groups_total)
    return {
        "measured_calls": len(calls),
        "candidate_instances_total": candidate_total,
        "candidate_instances_mean_per_call": candidate_total / len(calls) if calls else 0.0,
        "calls_with_candidates": sum(1 for c in calls if c["candidate_count"] > 0),
        "no_candidate_calls": len(no_candidate),
        "no_candidate_grouped_wall_ns": wall(no_candidate),
        "nonempty_groups_total": groups_total,
        "routed_rows_total": routed_total,
        "selected_completed_pairs": len(selected),
        "attempted_pairs": len(selected),
        "unattempted_candidate_instances": candidate_total - len(selected),
        "distinct_candidate_group_bound": distinct_group_bound,
        "max_group_coverage_if_all_candidates_attempted": distinct_group_bound / groups_total if groups_total else 0.0,
        "a1_grouped_wall_ns": wall(a1_calls),
        "b1_grouped_wall_ns": wall(calls),
        "quantity_classes": {
            "candidate_instances_total": "measured",
            "distinct_candidate_group_bound": "bounded",
            "max_group_coverage_if_all_candidates_attempted": "bounded",
            "time_weighted_candidate_coverage": "unknown",
            "elapsed_time_coverage_from_structural_count": "unknown",
            "computational_cost_bound_from_structural_count": "unknown",
        },
    }


# --- B03: overhead decomposition (measured) --------------------------------

def overhead_decomposition(native: dict) -> dict:
    """Measured pair_wall decomposition over completed cooperative pairs.
    caller_body and helper_body overlap in time; their shares of pair_wall
    sum above 100% by construction and are never added together."""
    meas = _measured_ids(native["b1_map"])
    calls = [c for c in native["b1_observer"]["calls"]
             if c["request_id"] in meas and c.get("selected_experts")
             and c["selected_experts"][0] >= 0 and c.get("outcome") == "completed"]
    if not calls:
        raise EvidenceError("no completed cooperative pairs in native evidence")
    pair_wall = sum(span_sum_ns(c, "pair_wall") for c in calls)
    totals = {key: sum(span_sum_ns(c, key) for c in calls) for key in SPAN_KEYS}
    component_aggregate = sum(totals[k] for k in OBSERVED_COMPONENT_SPANS)
    return {
        "completed_pairs": len(calls),
        "pair_wall_total_ns": pair_wall,
        "pair_wall_mean_ns": pair_wall / len(calls),
        "span_totals_ns": totals,
        "span_share_of_pair_wall": {k: (totals[k] / pair_wall if pair_wall else 0.0) for k in SPAN_KEYS},
        "observed_component_span_aggregate_ns": component_aggregate,
        "observed_component_span_aggregate_share_of_pair_wall": (
            component_aggregate / pair_wall if pair_wall else 0.0),
        "observed_component_spans_included": OBSERVED_COMPONENT_SPANS,
        "observed_spans_excluded_from_component_aggregate": ["selection", "completion_join"],
        "acquisition_share_of_pair_wall": totals["acquisition"] / pair_wall if pair_wall else 0.0,
        "completion_join_share_of_pair_wall": totals["completion_join"] / pair_wall if pair_wall else 0.0,
        "mean_pair_rows": sum(c["pair_rows"] for c in calls) / len(calls),
        "notes": [
            "caller_body and helper_body spans overlap in wall time (concurrent execution); shares never summed",
            "completion_join absorbs body imbalance, not pure overhead",
            "component span aggregate excludes selection and completion_join and is not a comprehensive overhead total",
            "canonical_owner_release carries invalid spans in some records and contributes 0 by the guarded span rule",
        ],
        "quantity_classes": {
            "span_totals_ns": "measured",
            "observed_component_span_aggregate_share_of_pair_wall": "measured",
        },
    }


# --- B03: conditional economic model ---------------------------------------

def net_benefit(affected_share: float, reduction: float, normalized_overhead: float) -> float:
    """Conditional net whole-prefill benefit fraction.

    Net = affected baseline elapsed-time share x achievable reduction
          - additional normalized overhead.

    Independence and non-overlap assumptions (stated, required):
      * affected_share is a fraction of whole-prefill elapsed time and its
        affected regions do not overlap each other or double-count;
      * reduction applies only to the affected share's baseline time;
      * normalized_overhead is already expressed as a fraction of
        whole-prefill elapsed time and does not overlap the affected share.
    Raises on out-of-domain inputs or unknown-class usage markers."""
    for name, value in (("affected_share", affected_share), ("reduction", reduction),
                        ("normalized_overhead", normalized_overhead)):
        if not isinstance(value, (int, float)) or isinstance(value, bool):
            raise UnsupportedExtrapolation(f"{name} must be numeric, got {value!r}")
        if not math.isfinite(value):
            raise UnsupportedExtrapolation(f"{name} must be finite")
    if not (0.0 <= affected_share <= 1.0):
        raise UnsupportedExtrapolation(f"affected_share out of [0,1]: {affected_share}")
    if not (0.0 <= reduction <= 1.0):
        raise UnsupportedExtrapolation(f"reduction out of [0,1]: {reduction}")
    if normalized_overhead < 0.0 or not math.isfinite(normalized_overhead):
        raise UnsupportedExtrapolation(f"normalized_overhead invalid: {normalized_overhead}")
    return affected_share * reduction - normalized_overhead


def break_even_coverage(hurdle: float, reduction: float, normalized_overhead: float = 0.0) -> float:
    """Minimum affected elapsed-time share to meet the hurdle:
    c_min = (hurdle + normalized_overhead) / reduction."""
    if reduction <= 0.0:
        return math.inf
    return (hurdle + normalized_overhead) / reduction


def build_economic_model(native: dict, repro: dict, structural: dict,
                         overhead: dict) -> dict:
    values = repro["values"]
    inter = repro["intermediates"]
    prefill_wall = inter["matched_prefill_wall_ns"]
    if prefill_wall <= 0:
        raise EvidenceError("matched prefill wall is non-positive")

    grouped_share = inter["canon_call_wall_ns"] / prefill_wall
    grouped_share_all_calls = structural["a1_grouped_wall_ns"] / prefill_wall

    current_coverage = values["zero_cost_pair_ceiling"]
    current_reduction = values["selected_pair_reduction"]
    measured_call_reduction = values["selected_call_reduction"]

    # Coverage scenarios. Only the first is measured. The hypothetical
    # coverage uses the all-measured-calls grouped-wall share (the most
    # favorable grouping for the construct).
    candidate_groups_bound = structural["distinct_candidate_group_bound"]
    groups_total = structural["nonempty_groups_total"]
    hypothetical_uniform_group_share = (candidate_groups_bound / groups_total) * grouped_share_all_calls
    coverage_scenarios = {
        "current_selected_pairs": {
            "share": current_coverage,
            "class": "measured",
            "basis": "canonical-arm selected-pair wall / matched prefill wall",
        },
        "all_candidates_uniform_rows_hypothetical": {
            "share": hypothetical_uniform_group_share,
            "class": "hypothetical",
            "basis": ("distinct candidate-group bound x all-measured-calls grouped-wall share, "
                      "assuming uniform per-group elapsed time; candidate widths and per-group "
                      "walls are UNKNOWN (B02); assumption-bearing upper construct, never a prediction"),
        },
        "zero": {"share": 0.0, "class": "measured", "basis": "control: no affected work"},
    }

    # Reduction scenarios; measured rates are sensitivity inputs, not
    # predictions for unmeasured cooperation.
    reduction_scenarios = {
        "measured_selected_pair": {"rate": current_reduction, "class": "measured",
                                   "basis": "accepted exploratory pair-wall reduction"},
        "measured_selected_call": {"rate": measured_call_reduction, "class": "measured",
                                   "basis": "accepted exploratory call-wall reduction"},
        "idealized_two_body": {"rate": 0.5, "class": "hypothetical",
                               "basis": ("perfect two-way parallel efficiency; contradicted by measured "
                                         "body imbalance and join cost in the decomposition")},
        "zero": {"rate": 0.0, "class": "measured", "basis": "control: no reduction"},
    }

    # Overhead scenarios normalized to whole-prefill fraction.
    observed_component_share = overhead["observed_component_span_aggregate_share_of_pair_wall"]
    pair_wall_share = inter["canon_pair_wall_ns"] / prefill_wall
    overhead_scenarios = {
        "zero_incremental_reference": {
            "fraction": 0.0,
            "class": "hypothetical",
            "basis": ("conditional reference only: no additional overhead beyond costs already "
                      "included in the measured reduction; not a claim about a future policy"),
        },
        "scaled_observed_components_sensitivity": {
            "fraction": observed_component_share * pair_wall_share,
            "class": "hypothetical",
            "basis": ("sensitivity only: scales the measured observed-component span aggregate by "
                      "current selected-pair wall share as hypothetical incremental overhead for "
                      "additional work; the scaling is unverified and is not an established bound"),
        },
        "heavy_stress": {"fraction": 0.01, "class": "hypothetical",
                         "basis": "overhead-dominated stress case at the whole hurdle magnitude"},
    }

    grid = []
    for cov_name, cov in sorted(coverage_scenarios.items()):
        for red_name, red in sorted(reduction_scenarios.items()):
            for ov_name, ov in sorted(overhead_scenarios.items()):
                try:
                    net = net_benefit(cov["share"], red["rate"], ov["fraction"])
                except UnsupportedExtrapolation as exc:
                    grid.append({"coverage": cov_name, "reduction": red_name,
                                 "overhead": ov_name, "error": str(exc)})
                    continue
                grid.append({
                    "coverage": cov_name, "reduction": red_name, "overhead": ov_name,
                    "net_benefit_share": net,
                    "meets_whole_prefill_hurdle": net >= WHOLE_PREFILL_HURDLE,
                    "input_classes": [cov["class"], red["class"], ov["class"]],
                })

    measured_only_grid = [row for row in grid
                          if "input_classes" in row
                          and all(cls == "measured" for cls in row["input_classes"])
                          and row["coverage"] != "zero" and row["reduction"] != "zero"]

    breakeven = {}
    for red_name, red in sorted(reduction_scenarios.items()):
        if red["rate"] <= 0:
            continue
        breakeven[red_name] = {
            "reduction_rate": red["rate"],
            "class": red["class"],
            "min_coverage_share_for_hurdle": break_even_coverage(WHOLE_PREFILL_HURDLE, red["rate"]),
            "min_coverage_share_with_scaled_observed_components_sensitivity": break_even_coverage(
                WHOLE_PREFILL_HURDLE, red["rate"],
                overhead_scenarios["scaled_observed_components_sensitivity"]["fraction"]),
            "scaled_overhead_class": "hypothetical",
        }

    # This ceiling applies only to the observed selected-pair workload while
    # all non-pair prefill costs are held unchanged.
    selected_pair_ceiling = {
        "statement": ("for the observed selected-pair workload only, holding all non-pair costs "
                      "unchanged, making selected-pair work free saves at most its measured "
                      "affected elapsed-time share"),
        "max_savings_share": current_coverage,
        "hurdle": WHOLE_PREFILL_HURDLE,
        "hurdle_unreachable": current_coverage < WHOLE_PREFILL_HURDLE,
        "shortfall_factor": (WHOLE_PREFILL_HURDLE / current_coverage) if current_coverage > 0 else math.inf,
        "class": "bounded",
        "scope": "observed_selected_pair_workload_only",
    }

    # Conditional sensitivity only: the uniform-row coverage is not an
    # elapsed-time bound and never participates in the disposition.
    hypo = coverage_scenarios["all_candidates_uniform_rows_hypothetical"]
    conditional_sensitivity = {
        "coverage_share": hypo["share"],
        "coverage_class": "hypothetical",
        "reduction_rate": current_reduction,
        "reduction_class": "measured",
        "net_benefit_if_uniform_and_measured_efficiency": net_benefit(
            hypo["share"], current_reduction, 0.0),
        "meets_hurdle_conditionally": net_benefit(
            hypo["share"], current_reduction, 0.0) >= WHOLE_PREFILL_HURDLE,
        "decision_use": "sensitivity_only_not_a_bound_or_disposition_ground",
    }
    uniform_ratio = hypo["share"]
    break_even_pair_coverage = breakeven["measured_selected_pair"]["min_coverage_share_for_hurdle"]
    sensitivity_cases = {
        "five_percent_coverage_at_measured_pair_reduction": {
            "coverage_share": 0.05,
            "coverage_class": "hypothetical",
            "reduction_rate": current_reduction,
            "reduction_class": "measured",
            "reduction_use": "sensitivity_input_not_prediction",
            "additional_overhead": 0.0,
            "overhead_class": "hypothetical",
        },
        "uniform_construct_coverage_at_thirty_percent_reduction": {
            "coverage_share": hypo["share"],
            "coverage_class": "hypothetical",
            "reduction_rate": 0.30,
            "reduction_class": "hypothetical",
            "additional_overhead": 0.0,
            "overhead_class": "hypothetical",
        },
    }
    for case in sensitivity_cases.values():
        case["conditional_net_benefit_share"] = net_benefit(
            case["coverage_share"], case["reduction_rate"], case["additional_overhead"])
        case["conditionally_meets_hurdle"] = (
            case["conditional_net_benefit_share"] >= WHOLE_PREFILL_HURDLE)
        case["decision_use"] = "counterexample_sensitivity_only_not_a_runtime_prediction"

    return {
        "hurdles": {"whole_prefill": WHOLE_PREFILL_HURDLE, "selected_call": SELECTED_CALL_HURDLE},
        "grouped_wall_share_of_prefill": grouped_share,
        "grouped_wall_share_all_calls_of_prefill": grouped_share_all_calls,
        "coverage_scenarios": coverage_scenarios,
        "reduction_scenarios": reduction_scenarios,
        "overhead_scenarios": overhead_scenarios,
        "scenario_grid": grid,
        "measured_only_scenarios": measured_only_grid,
        "breakeven_coverage_by_reduction": breakeven,
        "observed_selected_pair_zero_cost_ceiling": selected_pair_ceiling,
        "conditional_uniform_coverage_sensitivity": conditional_sensitivity,
        "break_even_comparison_to_uniform_construct": {
            "minimum_coverage_at_measured_pair_reduction": break_even_pair_coverage,
            "uniform_construct_coverage": uniform_ratio,
            "required_multiple_of_uniform_construct": break_even_pair_coverage / uniform_ratio,
            "class": "hypothetical_comparison",
        },
        "counterexample_sensitivity_scenarios": sensitivity_cases,
        "double_counting_controls": {
            "levels_are_separate": ("expert-group, pair-row and whole-prefill shares are distinct "
                                    "denominators; their savings are never summed"),
            "concurrent_bodies_not_summed": ("caller_body and helper_body overlap; only pair_wall "
                                             "totals enter the economics"),
            "candidate_disjointness": ("coverage caps use the distinct-group bound min(2*candidates, "
                                       "groups); adjacency overlaps only reduce it"),
            "measured_reduction_includes_observed_costs": (
                "selected-pair reduction is measured end-to-end and already includes observed "
                "implementation costs; no observed span aggregate is subtracted again"),
            "structural_count_is_not_time_bound": (
                "expert-group count bounds do not establish elapsed-time or computational-cost bounds"),
        },
        "extrapolation_policy": ("unknown quantities (candidate widths, per-group walls, workload "
                                 "distribution) appear only inside explicitly hypothetical rows; "
                                 "hypothetical outcomes, positive or negative, do not determine "
                                 "disposition"),
    }


# --- B04: alternatives register ----------------------------------------------

def build_alternatives_register(evidence_inventory: dict, model: dict) -> dict:
    missing = {m["quantity"] for m in evidence_inventory["quantities_missing"]}

    def sufficiency(needed):
        gaps = sorted(needed - missing)
        return {"evidence_sufficient": not needed - missing,
                "missing_evidence": sorted(needed), "present_evidence": gaps}

    register = [
        {
            "id": "alt-1-utilize-eligible-work",
            "mechanism": "Fully exploit currently eligible work: attempt every structurally "
                         "compatible adjacent candidate pair within a call instead of the first "
                         "only, under the existing one-attempt-per-call resource policy per attempt.",
            "potential_coverage": ("bounded by the distinct candidate-group bound in the "
                                   "structural accounting; time-weighted coverage UNKNOWN"),
            "required_assumptions": [
                "non-selected candidates behave like measured pairs (UNKNOWN widths/walls)",
                "adjacent candidate overlap handled without double-attempting groups",
            ],
            "known_economic_constraints": [
                "measured pair efficiency 21.89% already includes observed implementation costs",
                "observed component span aggregate is ~2% of pair wall but excludes selection and "
                "completion_join; it is not a comprehensive overhead total",
                "coverage and efficiency remain unmeasured for non-selected candidates",
            ],
            "missing_measurements": ["unselected candidate identities and widths",
                                     "per-group execution wall times"],
            "correctness_obligations": [
                "canonical ordered accumulation and expert ownership unchanged",
                "one-attempt-per-group semantics and C31_FAILED exit discipline preserved",
            ],
            "sufficiency": sufficiency({"unselected candidate identities and widths",
                                        "per-group execution wall times"}),
        },
        {
            "id": "alt-2-broader-structural-coverage",
            "mechanism": "Widen the structurally compatible set (width window beyond [8,16] rows, "
                         "non-adjacent pairs, additional quantization shapes).",
            "potential_coverage": "unbounded above the adjacent-compatibility bound; unknown until measured",
            "required_assumptions": [
                "kernel support for wider shapes without changing inference kernels",
            ],
            "known_economic_constraints": [
                "kernel work is out of C32/C33 offline scope; any widening implies engine change",
            ],
            "missing_measurements": ["routed-row width distribution across all nonempty groups",
                                     "shape-class frequencies per layer"],
            "correctness_obligations": ["quantization and representation fidelity unchanged",
                                        "no inference-kernel modification inside this campaign"],
            "sufficiency": sufficiency({"routed-row width distribution within a call",
                                        "shape-class frequencies per layer"}),
        },
        {
            "id": "alt-3-amortize-setup-overhead",
            "mechanism": "Amortize repeated per-attempt setup and coordination (helper creation, "
                         "scratch allocation, worker configuration) across multiple pairs or calls.",
            "potential_coverage": "does not change coverage; reduces normalized overhead",
            "required_assumptions": [
                "persistent workers or batched attempts (separately authorized future work, C33 boundary)",
            ],
            "known_economic_constraints": [
                "measured component span aggregate is ~2% of pair wall and excludes selection and "
                "completion_join; it is not comprehensive pure overhead",
                "the selected-pair measured reduction already includes its observed costs; do not "
                "subtract this aggregate from that reduction again",
            ],
            "missing_measurements": ["multi-attempt contention behavior", "helper reuse success rates"],
            "correctness_obligations": ["worker lifecycle and OMP nesting discipline preserved",
                                        "no scheduler implementation in this campaign"],
            "sufficiency": sufficiency(set()),
        },
        {
            "id": "alt-4-preserve-ordering-cache",
            "mechanism": "Preserve canonical ordering and cache ownership while increasing "
                         "cooperation (constraint axis, not a coverage mechanism).",
            "potential_coverage": "neutral by construction",
            "required_assumptions": [],
            "known_economic_constraints": [
                "ordered accumulation and slot ownership bound any broader mechanism",
            ],
            "missing_measurements": [],
            "correctness_obligations": ["bit-stable canonical fallback on any failure",
                                        "cache ownership conservation"],
            "sufficiency": sufficiency(set()),
        },
    ]
    return {"alternatives": register,
            "boundary": ("multiple-pair execution, persistent workers, dynamic workforce coordination "
                         "and CPU-Metal coordination remain separately authorized future work per the "
                         "C32/C33 research boundary; none is implemented or authorized here")}


# --- B05: disposition ----------------------------------------------------------

def compute_disposition(model: dict, repro: dict, structural: dict) -> dict:
    """Keep measured selected-pair and historical screen outcomes separate
    from broader cooperation, whose time-weighted workload is unknown."""
    selected_ceiling = model["observed_selected_pair_zero_cost_ceiling"]
    selected_direct_savings = repro["values"]["direct_pair_savings_share"]
    time_weighted_coverage_class = structural["quantity_classes"]["time_weighted_candidate_coverage"]
    if time_weighted_coverage_class != "unknown":
        raise EvidenceError("broader-cooperation disposition requires unknown time-weighted coverage")

    selected_pair_status = (
        "NO-GO" if selected_direct_savings < WHOLE_PREFILL_HURDLE
        and selected_ceiling["hurdle_unreachable"] else "INDETERMINATE")
    grounds = []
    if selected_pair_status == "NO-GO":
        grounds.append({
            "id": "observed-selected-pair-direct-savings-below-hurdle",
            "class": "measured",
            "statement": (f"observed selected-pair direct savings are {selected_direct_savings:.6%} "
                          f"of prefill, below the {WHOLE_PREFILL_HURDLE:.0%} hurdle; even a "
                          f"zero-cost selected pair is capped at {selected_ceiling['max_savings_share']:.6%} "
                          "with non-pair costs held unchanged"),
        })

    disposition = "INDETERMINATE"
    return {
        "disposition": disposition,
        "decision_scopes": {
            "observed_selected_pair_workload": {
                "disposition": selected_pair_status,
                "basis": ("measured direct savings with non-pair costs unchanged; zero-cost ceiling "
                          "applies only to this observed selected-pair workload"),
                "direct_savings_share": selected_direct_savings,
                "zero_cost_ceiling_share": selected_ceiling["max_savings_share"],
                "hurdle": WHOLE_PREFILL_HURDLE,
            },
            "historical_bounded_runtime_profitability_screen": {
                "disposition": "screening_inconclusive",
                "source": "docs/experiments/evidence/C32-01B/COMPLETION_REPORT.md",
                "basis": "historical screen's matching and observer-consistency requirements were not met",
            },
            "broader_within_call_cooperation": {
                "disposition": "INDETERMINATE",
                "basis": ("candidate time-weighted coverage and unselected workload distribution are "
                          "unknown; conditional sensitivities cannot establish either GO or NO-GO"),
                "conditional_uniform_coverage_net": (
                    model["conditional_uniform_coverage_sensitivity"]
                    ["net_benefit_if_uniform_and_measured_efficiency"]),
                "conditional_sensitivity_only": True,
            },
            "further_implementation_and_inference_experimentation": {
                "disposition": "NOT_AUTHORIZED",
                "implementation_authorized": False,
                "inference_experiment_authorized": False,
            },
        },
        "grounds": grounds,
        "meaning": ("Overall broader within-call disposition is INDETERMINATE. The observed "
                    "selected-pair workload is separately NO-GO against the 1% direct-savings "
                    "hurdle, while the historical bounded runtime screen remains "
                    "screening_inconclusive. Neither result decides broader cooperation."),
        "not_a_permission": ("Further implementation and any live inference experiment are not "
                             "authorized by this offline correction."),
        "minimal_discriminating_experiment_proposal": {
            "executed": False,
            "classification": "future_live_inference_experiment",
            "authorized": False,
            "rationale": ("candidate widths and per-group canonical walls require observer "
                          "instrumentation during model requests; this is a future live inference "
                          "experiment, not offline analysis"),
            "required_instrumentation": [
                "candidate identity + width list per grouped call (observer-only, no scheduling use)",
                "per-nonempty-group wall spans for one grouped call per request",
                "existing completeness gate extended to the new fields",
            ],
            "prerequisites": ["separate authorization", "engine observer change review",
                              "new native campaign (A/B) under the C32-01B contract"],
            "proposed_execution_budget": {
                "model_requests": 24,
                "shape": "2 arms x 12 requests",
                "status": "proposed_only_not_authorized",
            },
        },
    }


# --- Orchestration -------------------------------------------------------------

def run(repo: str) -> dict:
    authority = verify_native_authority(repo)
    native = load_native(repo)
    structural_paths = validate_structural_paths(repo)
    repro = reproduce_economics(repo, native)
    reproduction_check = compare_against_accepted(repro["values"], repo)
    if reproduction_check["status"] != "pass":
        raise EvidenceError(f"accepted-economics reproduction failed: "
                            f"{json.dumps(reproduction_check['comparisons'], sort_keys=True)}")
    inventory = build_evidence_inventory(native)
    structural = structural_coverage_accounting(native)
    overhead = overhead_decomposition(native)
    model = build_economic_model(native, repro, structural, overhead)
    alternatives = build_alternatives_register(inventory, model)
    disposition = compute_disposition(model, repro, structural)

    # Model-level self-checks (dimensional and reconciliation invariants).
    for name, value in (
        ("grouped_call_coverage", repro["values"]["grouped_call_coverage"]),
        ("expert_group_coverage", repro["values"]["expert_group_coverage"]),
        ("pair_row_coverage", repro["values"]["pair_row_coverage"]),
    ):
        if not (0.0 <= value <= 1.0):
            raise EvidenceError(f"{name} outside [0,1]")
    inter = repro["intermediates"]
    if inter["coop_groups"] != 2 * inter["cooperative_arm_selected_calls"]:
        raise EvidenceError("coop group reconciliation failed")
    if not (0 < inter["completed_pair_calls"] <= inter["b1_measured_calls"]):
        raise EvidenceError("measured-call reconciliation failed")

    return {
        "schema": SCHEMA,
        "analytics_version": ANALYTICS_VERSION,
        "assignment": "C32-02B-R1",
        "offline": True,
        "evidence_authority": authority,
        "structural_path_validation": structural_paths,
        "b01_structural_paths_ref": os.path.relpath(STRUCTURAL_PATHS_PATH, repo),
        "reproduction": repro,
        "reproduction_check": reproduction_check,
        "b02_evidence_inventory": inventory,
        "b02_structural_accounting": structural,
        "b03_overhead_decomposition": overhead,
        "b03_economic_model": model,
        "b04_alternatives_register": alternatives,
        "b05_disposition": disposition,
        "status": "complete",
    }


def canonical_json(obj) -> str:
    return json.dumps(obj, indent=2, sort_keys=True, ensure_ascii=False) + "\n"


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", default=os.getcwd(), help="repository root")
    parser.add_argument("--out", required=True, help="output results JSON path")
    parser.add_argument("--log", default=None, help="optional human-readable log path")
    args = parser.parse_args(argv)
    try:
        result = run(args.repo)
    except (EvidenceError, UnsupportedExtrapolation) as exc:
        print(f"C32-02B analysis incomplete: {exc}", file=sys.stderr)
        return 2
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as f:
        f.write(canonical_json(result))
    if args.log:
        lines = [
            f"status: {result['status']}",
            f"authority: {result['evidence_authority']['status']} "
            f"({result['evidence_authority']['verified_inputs']}/"
            f"{result['evidence_authority']['required_inputs']} inputs)",
            f"structural paths validated: {result['structural_path_validation']['entries_checked']}",
            f"reproduction: {result['reproduction_check']['status']}",
            f"disposition: {result['b05_disposition']['disposition']}",
        ]
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
        with open(args.log, "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
    print(canonical_json({k: result[k] for k in ("status",)}) +
          f"disposition={result['b05_disposition']['disposition']} "
          f"written={args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())