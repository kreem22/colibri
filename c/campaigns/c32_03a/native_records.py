#!/usr/bin/env python3
"""Consumer of the native C32-03A observation records.

The engine (c/qwen36.c, opt-in via COLI_C32_ECON_OBS=1) writes line-delimited
JSON records with schema ``colibri-c32-03a-native-v1`` to stderr:

  call       one per grouped MoE call: identities, layer, widths, native
             selection, attempt status, grouped-call interval and the
             expected/recorded group and candidate counts
  group      one per nonempty expert group: position, width, status
             (canonical, cooperative_completed, not_observed) and the
             canonical interval when one exists
  candidate  one per structural adjacent-pair candidate, computed natively
             with the engine's own shape predicate
  prefill    one per request: prefill interval, totals, drop counters and
             the native completeness flag

Completeness authority (C32-03A-R2 F08)
---------------------------------------
The consumer never reconstructs missing evidence, never infers native
candidate eligibility from Python approximations, and never treats a
declared ``complete`` flag as authority by itself.  Every record must carry
its mandatory fields with exact JSON types, every declared total and drop
counter must reconcile with the received call/group/candidate records in
both directions, identities and positions must be unique, and attempt
status must agree with group execution status.  Contradictory or malformed
records are rejected with ``ObservationError``.  Legitimately incomplete
observations (capacity overflow, dropped records, non-canonical groups or
source-reported incompleteness) remain diagnostic-only: they produce an
incomplete ``Observation`` whose economic analysis is
``partial_diagnostic`` with ``complete_economic_results`` false.
"""
from __future__ import annotations

import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import observer as O

SCHEMA_NATIVE = "colibri-c32-03a-native-v1"
KINDS = ("call", "group", "candidate", "prefill")
ATTEMPTS = ("none", "not_attempted", "completed", "refused", "failed")
GROUP_STATUSES = ("canonical", "cooperative_completed", "not_observed")

# Mandatory fields with strict JSON types.  ``bool`` is never accepted as an
# integer and ``int`` is never accepted as a boolean.  ``interval`` is a
# two-element JSON array of integers.
_INT = "int"
_BOOL = "bool"
_STR = "str"
_INTERVAL = "interval"
_OPT_INTERVAL = "opt_interval"

RECORD_FIELDS = {
    "call": {
        "request_id": _INT, "call_id": _INT, "layer": _INT,
        "forward_width": _INT, "d_dim": _INT, "i_dim": _INT,
        "routed_rows": _INT, "nonempty_groups": _INT, "candidate_count": _INT,
        "selected": _BOOL, "selected_e1": _INT, "selected_e2": _INT,
        "selected_position": _INT, "selection_observer_only": _BOOL,
        "attempt": _STR, "grouped_call_wall_ns": _INTERVAL,
        "groups_expected": _INT, "groups_recorded": _INT,
        "candidates_expected": _INT, "candidates_recorded": _INT,
        "incomplete": _BOOL,
    },
    "group": {
        "request_id": _INT, "call_id": _INT, "expert": _INT,
        "position": _INT, "width": _INT, "status": _STR,
        "timing_ns": _OPT_INTERVAL,
    },
    "candidate": {
        "request_id": _INT, "call_id": _INT, "e1": _INT, "e2": _INT,
        "n1": _INT, "n2": _INT, "position": _INT, "selected": _BOOL,
    },
    "prefill": {
        "request_id": _INT, "prefill_wall_ns": _INTERVAL,
        "grouped_calls": _INT, "recorded_calls": _INT, "dropped_calls": _INT,
        "groups_total": _INT, "groups_recorded": _INT, "groups_dropped": _INT,
        "candidates_total": _INT, "candidates_recorded": _INT,
        "candidates_dropped": _INT, "complete": _BOOL,
    },
}


def _is_int(value):
    return type(value) is int


def _check_interval(value, label, positive=False):
    O._require(isinstance(value, list) and len(value) == 2 and
               all(_is_int(x) for x in value) and value[0] > 0 and
               value[1] >= value[0] and (not positive or value[1] > value[0]),
               label)


def _validate_native_record(rec, number):
    """Reject malformed native records before any reconciliation."""
    O._require(isinstance(rec, dict), "line %d: native record must be an object" % number)
    O._require(rec.get("schema") == SCHEMA_NATIVE,
               "line %d: native record schema mismatch" % number)
    kind = rec.get("kind")
    O._require(kind in KINDS, "line %d: unknown native record kind %r" % (number, kind))
    for key, ftype in RECORD_FIELDS[kind].items():
        O._require(key in rec, "line %d: %s record missing mandatory field %s" % (number, kind, key))
        value = rec[key]
        label = "line %d: %s.%s has invalid type/value" % (number, kind, key)
        if ftype == _INT:
            O._require(_is_int(value), label)
            if key in ("request_id", "call_id", "layer", "forward_width",
                       "d_dim", "i_dim", "routed_rows", "nonempty_groups",
                       "candidate_count", "groups_expected", "groups_recorded",
                       "candidates_expected", "candidates_recorded",
                       "grouped_calls", "recorded_calls", "dropped_calls",
                       "groups_total", "groups_dropped", "candidates_total",
                       "candidates_dropped", "position", "width", "n1", "n2",
                       "expert", "e1", "e2"):
                O._require(value >= 0, label)
            if key in ("request_id", "call_id", "forward_width", "d_dim", "i_dim",
                       "routed_rows", "nonempty_groups", "width", "n1", "n2"):
                O._require(value > 0, label)
        elif ftype == _BOOL:
            O._require(type(value) is bool, label)
        elif ftype == _STR:
            O._require(type(value) is str, label)
        elif ftype == _INTERVAL:
            _check_interval(value, label, positive=key == "grouped_call_wall_ns")
        elif ftype == _OPT_INTERVAL:
            if value is not None:
                _check_interval(value, label, positive=True)
    if kind == "call":
        O._require(rec["attempt"] in ATTEMPTS,
                   "line %d: unknown attempt status %r" % (number, rec["attempt"]))
    elif kind == "group":
        O._require(rec["status"] in GROUP_STATUSES,
                   "line %d: unknown native group status %r" % (number, rec["status"]))
        O._require((rec["timing_ns"] is not None) == (rec["status"] == "canonical"),
                   "line %d: native group timing disagrees with status" % number)
    elif kind == "prefill":
        _check_interval(rec["prefill_wall_ns"],
                        "line %d: prefill_wall_ns must be positive" % number, positive=True)


def parse_records(lines):
    """Parse native records; lines without the native schema are ignored."""
    records = []
    for number, line in enumerate(lines, 1):
        line = line.strip()
        if not line.startswith("{") or SCHEMA_NATIVE not in line:
            continue
        try:
            rec = json.loads(line, object_pairs_hook=_unique_json_fields)
        except ValueError:
            raise O.ObservationError("line %d: malformed native record" % number)
        _validate_native_record(rec, number)
        records.append(rec)
    return records


def _unique_json_fields(pairs):
    record = {}
    for key, value in pairs:
        O._require(key not in record, "duplicate native JSON field %r" % key)
        record[key] = value
    return record


def load_file(path):
    with open(path, "r", encoding="utf-8") as handle:
        return parse_records(handle)


def split_requests(records):
    """Group records by request id.  Every record is revalidated here so
    programmatic consumers cannot bypass mandatory-field and strict-type
    checks performed by ``parse_records``.  Identities are never inferred."""
    requests = {}
    for number, rec in enumerate(records, 1):
        _validate_native_record(rec, number)
        slot = requests.setdefault(rec["request_id"],
                                   {"prefill": [], "call": [], "group": [], "candidate": []})
        slot[rec["kind"]].append(rec)
    return requests


def _dropped(declared, recorded):
    O._require(recorded <= declared,
               "recorded count %d exceeds declared count %d" % (recorded, declared))
    return declared - recorded


def _reconcile_request_totals(slot, request_id):
    """Reconcile declared request-level totals and drop counters against
    the call-level declarations and the received record population.

    Returns ``(truncated, overflow_reasons)``.  Any contradiction on a
    record declaring ``complete: true`` is malformed and raises; a
    source-reported incomplete request with coherent expected/dropped
    counts remains a diagnostic partial observation.
    """
    pre = slot["prefill"][0]
    grouped_calls = pre["grouped_calls"]
    recorded_calls = pre["recorded_calls"]
    O._require(recorded_calls == len(slot["call"]),
               "request %d: recorded_calls disagrees with received call records" % request_id)
    O._require(grouped_calls == recorded_calls + pre["dropped_calls"],
               "request %d: grouped_calls disagrees with recorded/dropped calls" % request_id)
    O._require(sorted(call["call_id"] for call in slot["call"]) ==
               list(range(1, recorded_calls + 1)),
               "request %d: call identity coverage is not the contiguous prefix" % request_id)

    expected_groups = sum(call["groups_expected"] for call in slot["call"])
    call_recorded_groups = sum(call["groups_recorded"] for call in slot["call"])
    dropped_groups = sum(_dropped(call["groups_expected"], call["groups_recorded"])
                         for call in slot["call"])
    expected_cands = sum(call["candidates_expected"] for call in slot["call"])
    call_recorded_cands = sum(call["candidates_recorded"] for call in slot["call"])
    dropped_cands = sum(_dropped(call["candidates_expected"], call["candidates_recorded"])
                        for call in slot["call"])

    O._require(pre["groups_total"] == expected_groups,
               "request %d: groups_total disagrees with call groups_expected" % request_id)
    O._require(pre["groups_dropped"] == dropped_groups,
               "request %d: groups_dropped disagrees with call group shortfall" % request_id)
    O._require(pre["candidates_total"] == expected_cands,
               "request %d: candidates_total disagrees with call candidates_expected" % request_id)
    O._require(pre["candidates_dropped"] == dropped_cands,
               "request %d: candidates_dropped disagrees with call candidate shortfall" % request_id)
    O._require(pre["groups_recorded"] == call_recorded_groups == len(slot["group"]),
               "request %d: groups_recorded disagrees with received groups" % request_id)
    O._require(pre["candidates_recorded"] == call_recorded_cands == len(slot["candidate"]),
               "request %d: candidates_recorded disagrees with received candidates" % request_id)

    overflow = []
    for name in ("dropped_calls", "groups_dropped", "candidates_dropped"):
        if pre[name]:
            overflow.append("native %s=%d" % (name, pre[name]))
    for call in slot["call"]:
        if call["groups_recorded"] != call["groups_expected"]:
            overflow.append("call %d: groups %d of %d retained" % (
                call["call_id"], call["groups_recorded"], call["groups_expected"]))
        if call["candidates_recorded"] != call["candidates_expected"]:
            overflow.append("call %d: candidates %d of %d retained" % (
                call["call_id"], call["candidates_recorded"], call["candidates_expected"]))
        if call["incomplete"]:
            overflow.append("call %d: native incomplete flag" % call["call_id"])

    if pre["complete"]:
        O._require(not overflow,
                   "request %d: native complete=true contradicts record counts/flags" % request_id)
    # A native incomplete flag is itself sufficient to withhold economics:
    # not all native lifecycle failures are expressed by these counters.
    return bool(overflow), overflow


def _structural_call(call, groups, cands):
    """Validate one native call's group and candidate records and build its
    structural model entry.  Nothing is reconstructed or approximated."""
    rid, cid = call["request_id"], call["call_id"]
    key = (rid, cid)
    cwall = call["grouped_call_wall_ns"]
    O._require(call["groups_expected"] == call["nonempty_groups"],
               "call %r: groups_expected disagrees with nonempty_groups" % (key,))
    O._require(call["candidates_expected"] == call["candidate_count"],
               "call %r: candidates_expected disagrees with candidate_count" % (key,))
    O._require(call["candidate_count"] < call["nonempty_groups"],
               "call %r: too many adjacent candidates" % (key,))
    O._require(len(groups) == call["groups_recorded"] and
               call["groups_recorded"] <= call["groups_expected"],
               "call %r: group record coverage mismatch" % (key,))
    O._require(len(cands) == call["candidates_recorded"] and
               call["candidates_recorded"] <= call["candidates_expected"],
               "call %r: candidate record coverage mismatch" % (key,))

    sorted_groups = sorted(groups, key=lambda x: x["position"])
    sorted_cands = sorted(cands, key=lambda x: x["position"])
    seen_experts = set()
    seen_positions = set()
    group_by_pos = {}
    canonical_intervals = []
    for g in sorted_groups:
        O._require(g["request_id"] == rid and g["call_id"] == cid,
                   "call %r: group identity mismatch" % (key,))
        O._require(g["expert"] not in seen_experts and g["position"] not in seen_positions,
                   "call %r: duplicate group identity or position" % (key,))
        seen_experts.add(g["expert"])
        seen_positions.add(g["position"])
        group_by_pos[g["position"]] = g
        if g["status"] == "canonical":
            span = g["timing_ns"]
            O._require(cwall[0] <= span[0] and span[1] <= cwall[1],
                       "call %r: canonical group interval escapes call parent" % (key,))
            canonical_intervals.append((span[0], span[1]))
    O._require(seen_positions == set(range(len(sorted_groups))),
               "call %r: group positions are not a contiguous prefix" % (key,))
    O._require(all(left["expert"] < right["expert"]
                   for left, right in zip(sorted_groups, sorted_groups[1:])),
               "call %r: expert identities disagree with native position order" % (key,))
    for prev, nxt in zip(canonical_intervals, canonical_intervals[1:]):
        O._require(prev[1] <= nxt[0],
                   "call %r: overlapping canonical group intervals" % (key,))
    width_sum = sum(g["width"] for g in sorted_groups)
    if call["groups_recorded"] == call["groups_expected"]:
        O._require(width_sum == call["routed_rows"],
                   "call %r: group widths do not cover routed rows" % (key,))
    else:
        O._require(width_sum < call["routed_rows"],
                   "call %r: retained group widths exceed routed rows" % (key,))

    seen_cands = set()
    cand_positions = set()
    member_claims = {g["expert"]: (g["position"], g["width"]) for g in sorted_groups}
    position_claims = {g["position"]: g["expert"] for g in sorted_groups}
    for c in sorted_cands:
        O._require(c["request_id"] == rid and c["call_id"] == cid,
                   "call %r: candidate identity mismatch" % (key,))
        O._require((c["e1"], c["e2"]) not in seen_cands and c["position"] not in cand_positions,
                   "call %r: duplicate candidate identity or position" % (key,))
        seen_cands.add((c["e1"], c["e2"]))
        cand_positions.add(c["position"])
        O._require(c["e1"] < c["e2"] and
                   c["position"] + 1 < call["groups_expected"],
                   "call %r: invalid candidate identity or position" % (key,))
        # Candidate positions are positions in the NONEMPTY GROUP sequence,
        # not dense candidate ordinals. On group-buffer truncation a native
        # candidate can legitimately reference an unretained group; verify
        # every available member, never reconstruct an absent one.
        for pos, expert, width in ((c["position"], c["e1"], c["n1"]),
                                   (c["position"] + 1, c["e2"], c["n2"])):
            O._require(member_claims.get(expert, (pos, width)) == (pos, width) and
                       position_claims.get(pos, expert) == expert,
                       "call %r: contradictory candidate member references" % (key,))
            # These maps check consistency of assertions only. They never
            # create observed groups or confer eligibility on missing data.
            member_claims[expert] = (pos, width)
            position_claims[pos] = expert
            member = group_by_pos.get(pos)
            if member is not None:
                O._require(member["expert"] == expert and member["width"] == width,
                           "call %r: candidate membership/width/adjacency mismatch" % (key,))
            else:
                O._require(expert not in seen_experts,
                           "call %r: candidate member has a different position" % (key,))

    chosen = [c for c in sorted_cands if c["selected"]]
    O._require(len(chosen) <= 1,
               "call %r: more than one selected candidate" % (key,))
    if call["selected"]:
        O._require(call["candidate_count"] > 0 and call["selected_e1"] >= 0 and
                   call["selected_e2"] > call["selected_e1"] and
                   0 <= call["selected_position"] < call["groups_expected"] - 1,
                   "call %r: invalid native selected pair" % (key,))
        if sorted_cands:
            O._require(len(chosen) == 1 and chosen[0] is sorted_cands[0] and
                       (chosen[0]["e1"], chosen[0]["e2"]) ==
                       (call["selected_e1"], call["selected_e2"]) and
                       chosen[0]["position"] == call["selected_position"],
                       "call %r: native selection disagrees with first native candidate" % (key,))
        for pos, expert in ((call["selected_position"], call["selected_e1"]),
                            (call["selected_position"] + 1, call["selected_e2"])):
            member = group_by_pos.get(pos)
            O._require((member is None and expert not in seen_experts) or
                       (member is not None and member["expert"] == expert),
                       "call %r: selected pair disagrees with retained groups" % (key,))
    else:
        O._require(call["selected_e1"] == -1 and call["selected_e2"] == -1 and
                   call["selected_position"] == -1 and not chosen and
                   call["candidate_count"] == 0,
                   "call %r: absent native selection disagrees with candidates" % (key,))
    O._require((call["attempt"] == "none") == (not call["selected"]),
               "call %r: attempt status disagrees with selected flag" % (key,))
    if call["selection_observer_only"] and call["selected"]:
        O._require(call["attempt"] == "not_attempted",
                   "call %r: observer-only selection with non-canonical attempt" % (key,))
    if call["attempt"] == "not_attempted":
        O._require(call["selection_observer_only"],
                   "call %r: not_attempted requires observer-only selection" % (key,))

    coop = [g for g in sorted_groups if g["status"] == "cooperative_completed"]
    if call["attempt"] == "completed":
        for g in sorted_groups:
            selected_member = g["expert"] in (call["selected_e1"], call["selected_e2"])
            O._require((g["status"] == "cooperative_completed") == selected_member,
                       "call %r: completed attempt disagrees with group status" % (key,))
    else:
        O._require(not coop,
                   "call %r: cooperative_completed group with attempt %r"
                   % (key, call["attempt"]))
        O._require(all(g["status"] in ("canonical", "not_observed") for g in sorted_groups),
                   "call %r: unexpected group status" % (key,))
    if call["attempt"] in ("refused", "failed", "completed"):
        O._require(call["selected"],
                   "call %r: attempt %r without native selection" % (key, call["attempt"]))
    if call["attempt"] == "failed":
        O._require(call["incomplete"],
                   "call %r: failed attempt must report incomplete" % (key,))
        O._require(all(g["status"] == "not_observed" for g in sorted_groups
                       if g["expert"] in (call["selected_e1"], call["selected_e2"])),
                   "call %r: failed pair cannot report canonical completion" % (key,))

    spec = O.GroupedCallSpec(rid, cid, call["layer"], call["d_dim"], call["i_dim"],
                             call["forward_width"], [], [], None)
    for g in sorted_groups:
        spec.experts.append(O.ExpertSpec(g["expert"], g["width"], g["position"]))
    for c in sorted_cands:
        spec.candidates.append(O.CandidateSpec(c["e1"], c["e2"], c["n1"], c["n2"],
                                               c["position"], bool(c["selected"])))
    spec.selected = ([c for c in spec.candidates if c.selected][0] if chosen else None)
    spec.attempt = call["attempt"]
    return spec


def build_request(slot, request_id):
    """Return (model, observed, truncated, prefill_record) for one request's
    native records.  Truncation is derived from reconciled native totals,
    counters and flags, never from Python approximations of eligibility."""
    O._require(len(slot["prefill"]) == 1,
               "request %d needs exactly one native prefill record" % request_id)
    for kind in KINDS:
        for record in slot[kind]:
            _validate_native_record(record, 1)
            O._require(record["kind"] == kind and record["request_id"] == request_id,
                       "request %d: record kind/request identity mismatch" % request_id)
    pre = slot["prefill"][0]
    calls_by_key = {}
    for call in slot["call"]:
        O._require(call["request_id"] == request_id,
                   "call %r has wrong native request identity" % (call["call_id"],))
        key = (call["request_id"], call["call_id"])
        O._require(key not in calls_by_key, "duplicate native call identity %r" % (key,))
        calls_by_key[key] = call
    groups_by_key = {}
    for g in slot["group"]:
        O._require(g["request_id"] == request_id,
                   "group record has wrong native request identity")
        groups_by_key.setdefault((g["request_id"], g["call_id"]), []).append(g)
    cands_by_key = {}
    for c in slot["candidate"]:
        O._require(c["request_id"] == request_id,
                   "candidate record has wrong native request identity")
        cands_by_key.setdefault((c["request_id"], c["call_id"]), []).append(c)
    for key in list(groups_by_key) + list(cands_by_key):
        O._require(key in calls_by_key, "orphan native group/candidate record for call %r" % (key,))

    truncated, overflow = _reconcile_request_totals(slot, request_id)
    reasons = list(overflow)
    if not pre.get("complete"):
        reasons.append("native prefill record reports incomplete")
    structural = []
    observed_calls = []
    observed_experts = []
    for key in sorted(calls_by_key):
        call = calls_by_key[key]
        structural.append(_structural_call(call, groups_by_key.get(key, []),
                                           cands_by_key.get(key, [])))
        observed_calls.append({"request_id": key[0], "call_id": key[1],
                               "grouped_call_wall_ns": call["grouped_call_wall_ns"]})
        for g in sorted(groups_by_key.get(key, []), key=lambda x: x["position"]):
            entry = {"request_id": key[0], "call_id": key[1], "expert": g["expert"],
                     "position": g["position"], "width": g["width"]}
            if g["status"] == "canonical":
                entry["timing_ns"] = g["timing_ns"]
            else:
                entry["status"] = O.STATUS_NOT_CANONICAL
                entry["timing_ns"] = None
                if g["status"] == "not_observed":
                    reasons.append("group %d of call %r was not observed" % (g["expert"], key))
                else:
                    reasons.append("group %d of call %r executed cooperatively without a canonical interval"
                                   % (g["expert"], key))
            observed_experts.append(entry)
    observed = {"requests": [{"request_id": request_id,
                               "prefill_wall_ns": pre["prefill_wall_ns"]}],
                 "calls": observed_calls, "experts": observed_experts,
                 "complete": not reasons, "incomplete_reasons": reasons}
    return O.StructuralModel(structural), observed, truncated, pre


def observe_request(records, request_id, config=None, allow_concurrent=False):
    """Observation for one native request.  Truncated requests yield a
    diagnostic partial Observation; they are never validated as complete."""
    config = config or O.ObserverConfig(enabled=True)
    O._require(_is_int(request_id) and request_id > 0, "invalid requested native request identity")
    O._require(config.enabled, "observer is disabled")
    slot = split_requests(records).get(request_id)
    O._require(slot is not None, "no native records for request %d" % request_id)
    model, observed, truncated, pre = build_request(slot, request_id)
    observer = O.Observer(config=config)
    if model.calls:
        # Validate retained intervals, parent containment, identities and
        # capacities even when the source reports truncation.
        result = observer.observe_model(model, observed, allow_concurrent=allow_concurrent)
    else:
        result = O.Observation(model, [], [], [], config,
                               prefill_walls={request_id: tuple(pre["prefill_wall_ns"])},
                               incomplete_reasons=observed["incomplete_reasons"])
    if truncated:
        result.overflow.append("native truncation/incompleteness (see incomplete_reasons)")
        result.complete = False
    return result


def observe_requests(records, expected_request_ids, config=None, allow_concurrent=False):
    """Campaign consumer with an EXTERNAL ordered request inventory.

    Unlike selective observe_request(), this rejects missing or extra entire
    requests, including those whose prefill and all children disappeared.
    No expected identities are derived from the observation stream itself.
    """
    O._require(isinstance(expected_request_ids, list) and expected_request_ids and
               all(_is_int(rid) and rid > 0 for rid in expected_request_ids) and
               len(expected_request_ids) == len(set(expected_request_ids)),
               "external request inventory must contain unique positive integers")
    records = list(records)
    slots = split_requests(records)
    O._require(list(slots) == expected_request_ids,
               "native request identities/order differ from external campaign inventory")
    return {rid: observe_request([r for kind in KINDS for r in slots[rid][kind]],
                                 rid, config=config, allow_concurrent=allow_concurrent)
            for rid in expected_request_ids}
