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

Candidate eligibility, selection and attempt status are taken from these
records.  Nothing is reconstructed or guessed here.  A request whose native
capacity overflowed is returned as a diagnostic partial observation and can
never authorize complete economic results.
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


def parse_records(lines):
    """Parse native records; lines without the native schema are ignored."""
    records = []
    for number, line in enumerate(lines, 1):
        line = line.strip()
        if not line.startswith("{") or SCHEMA_NATIVE not in line:
            continue
        try:
            rec = json.loads(line)
        except ValueError:
            raise O.ObservationError("line %d: malformed native record" % number)
        if not isinstance(rec, dict) or rec.get("schema") != SCHEMA_NATIVE:
            continue
        kind = rec.get("kind")
        if kind not in KINDS:
            raise O.ObservationError("line %d: unknown native record kind %r" % (number, kind))
        for key in ("request_id",):
            if not O._is_int(rec.get(key)):
                raise O.ObservationError("line %d: %s record needs integer %s" % (number, kind, key))
        records.append(rec)
    return records


def load_file(path):
    with open(path, "r", encoding="utf-8") as handle:
        return parse_records(handle)


def split_requests(records):
    """Group records by request id.  A request is the records between its
    own prefill record and identity; identities are never inferred."""
    requests = {}
    for rec in records:
        slot = requests.setdefault(rec["request_id"],
                                   {"prefill": [], "call": [], "group": [], "candidate": []})
        slot[rec["kind"]].append(rec)
    return requests


def _truncated(slot):
    pre = slot["prefill"][0]
    if pre.get("dropped_calls") or pre.get("groups_dropped") or pre.get("candidates_dropped"):
        return True
    for call in slot["call"]:
        if call.get("groups_recorded") != call.get("groups_expected"):
            return True
        if call.get("candidates_recorded") != call.get("candidates_expected"):
            return True
    return False


def _structural_call(call, groups, cands):
    spec = O.GroupedCallSpec(call["request_id"], call["call_id"], call["layer"],
                             call["d_dim"], call["i_dim"], call["forward_width"],
                             [], [], None)
    for g in sorted(groups, key=lambda x: x["position"]):
        spec.experts.append(O.ExpertSpec(g["expert"], g["width"], g["position"]))
    for c in sorted(cands, key=lambda x: x["position"]):
        spec.candidates.append(O.CandidateSpec(c["e1"], c["e2"], c["n1"], c["n2"],
                                               c["position"], bool(c["selected"])))
    chosen = [c for c in spec.candidates if c.selected]
    if len(chosen) > 1:
        raise O.ObservationError("call (%d,%d): more than one selected candidate"
                                 % (call["request_id"], call["call_id"]))
    if call["selected"]:
        match = [c for c in spec.candidates
                 if c.e1 == call["selected_e1"] and c.e2 == call["selected_e2"]]
        if len(match) != 1 or not match[0].selected:
            raise O.ObservationError("call (%d,%d): native selection not among native candidates"
                                     % (call["request_id"], call["call_id"]))
    elif chosen:
        raise O.ObservationError("call (%d,%d): candidate marked selected without native selection"
                                 % (call["request_id"], call["call_id"]))
    truncated = (call["groups_recorded"] != call["groups_expected"] or
                 call["candidates_recorded"] != call["candidates_expected"])
    if not truncated and call["candidate_count"] != len(spec.candidates):
        raise O.ObservationError("call (%d,%d): candidate_count disagrees with candidate records"
                                 % (call["request_id"], call["call_id"]))
    if call["nonempty_groups"] != call["groups_expected"] or (
            not truncated and call["nonempty_groups"] != len(spec.experts)):
        raise O.ObservationError("call (%d,%d): nonempty_groups disagrees with group records"
                                 % (call["request_id"], call["call_id"]))
    spec.selected = chosen[0] if chosen else None
    spec.attempt = call["attempt"]
    return spec


def build_request(slot, request_id):
    """Return (model, observed, truncated) for one request's native records."""
    O._require(len(slot["prefill"]) == 1,
               "request %d needs exactly one native prefill record" % request_id)
    pre = slot["prefill"][0]
    calls_by_key = {}
    for call in slot["call"]:
        key = (call["request_id"], call["call_id"])
        O._require(key not in calls_by_key, "duplicate native call identity %r" % (key,))
        O._require(call.get("attempt") in ATTEMPTS, "call %r: unknown attempt status" % (key,))
        calls_by_key[key] = call
    groups_by_key = {}
    for g in slot["group"]:
        O._require(g.get("status") in GROUP_STATUSES, "unknown native group status %r" % g.get("status"))
        groups_by_key.setdefault((g["request_id"], g["call_id"]), []).append(g)
    cands_by_key = {}
    for c in slot["candidate"]:
        cands_by_key.setdefault((c["request_id"], c["call_id"]), []).append(c)
    for key in list(groups_by_key) + list(cands_by_key):
        O._require(key in calls_by_key, "orphan native group/candidate record for call %r" % (key,))
    truncated = _truncated(slot)
    reasons = []
    if not pre.get("complete"):
        reasons.append("native prefill record reports incomplete")
    structural = []
    observed_calls = []
    observed_experts = []
    for key in sorted(calls_by_key):
        call = calls_by_key[key]
        if call.get("incomplete"):
            reasons.append("native call %r reports incomplete" % (key,))
        structural.append(_structural_call(call, groups_by_key.get(key, []),
                                           cands_by_key.get(key, [])))
        observed_calls.append({"request_id": key[0], "call_id": key[1],
                               "grouped_call_wall_ns": call["grouped_call_wall_ns"]})
        for g in groups_by_key.get(key, []):
            entry = {"request_id": key[0], "call_id": key[1], "expert": g["expert"],
                     "position": g["position"], "width": g["width"]}
            if g["status"] == "canonical":
                entry["timing_ns"] = g["timing_ns"]
            else:
                entry["status"] = O.STATUS_NOT_CANONICAL
                entry["timing_ns"] = None
                if g["status"] == "not_observed":
                    reasons.append("group %d of call %r was not observed" % (g["expert"], key))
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
    slot = split_requests(records).get(request_id)
    O._require(slot is not None, "no native records for request %d" % request_id)
    model, observed, truncated, pre = build_request(slot, request_id)
    observer = O.Observer(config=config)
    if not truncated:
        return observer.observe_model(model, observed, allow_concurrent=allow_concurrent)
    overflow = []
    for name in ("dropped_calls", "groups_dropped", "candidates_dropped"):
        if pre.get(name):
            overflow.append("native %s=%d" % (name, pre[name]))
    for call in slot["call"]:
        if call["groups_recorded"] != call["groups_expected"]:
            overflow.append("call %d: groups %d of %d retained" % (
                call["call_id"], call["groups_recorded"], call["groups_expected"]))
    retained = []
    for ex in observed["experts"]:
        if ex["timing_ns"] is not None:
            call = [c for c in model.calls if c.call_id == ex["call_id"]][0]
            retained.append(O.GroupRecord(O.ObsExpert(
                ex["request_id"], ex["call_id"], call.layer, ex["expert"], ex["position"],
                ex["width"], ex["timing_ns"][0], ex["timing_ns"][1])))
    prefill_walls = {request_id: tuple(pre["prefill_wall_ns"])}
    return O.Observation(model, retained, [], overflow or ["native truncation"], config,
                         prefill_walls=prefill_walls,
                         incomplete_reasons=observed["incomplete_reasons"])
