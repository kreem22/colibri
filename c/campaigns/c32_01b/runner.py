#!/usr/bin/env python3
"""C32-01B bounded four-launch screening runner. Importing it never launches."""
import argparse
import contextlib
import fcntl
import hashlib
import importlib.util
import json
import math
import os
from pathlib import Path
import random
import resource
import secrets
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request

ROOT = Path(__file__).resolve().parents[3]
REFERENCE = ROOT / "c/campaigns/c31_05b/runner.py"
_spec = importlib.util.spec_from_file_location("c31_05b_reference", REFERENCE)
prior = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(prior)

ARCHIVE = Path.home() / "colibri/Colibri-Research-Archive"
CAMPAIGN = ARCHIVE / "C32-01B/live"
ENGINE = ROOT / "c/build/c32-01a/qwen36-r5b-r5-experimental"
CLIENT = prior.CLIENT
WORKLOAD = prior.WORKLOAD
MODEL = prior.MODEL
CANONICAL_MANIFEST = prior.CANONICAL_MANIFEST
PYTHON = prior.PYTHON
BASELINE = "a036cf89accdf82e32f6a2f403cd6aa349c41e31"
# Independently established identity contract (R4 handover, not derived from the
# executable being checked): the qualified experimental inference binary built
# from the corrected source revision.
EXPECTED_ENGINE_SHA256 = "29c22a9d61d02f8eb4f3e61e574d4572c495fa77f164efe443f57d00092bc2e0"
PROTECTED = {
    "feature-C30E-CCTV": "0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5",
    "review/C30E-F01-ownership": "9b8a4ad8a7c8f289f21fece444238a43fee6e1d3",
    "exp/pre-c31-05-phase-workers": "2b468176c9ac0368370fbbc700b426a593185887",
}
ORDER = ("A0", "B0", "B1", "A1")
CONFIG = {
    "A0": {"cooperative": False, "observer": False},
    "B0": {"cooperative": True, "observer": False},
    "B1": {"cooperative": True, "observer": True},
    "A1": {"cooperative": False, "observer": True},
}
REPETITIONS = 2
WINDOW_SECONDS = 3600
COOLDOWN_SECONDS = 60
SHUTDOWN_SECONDS = 45
READY_SECONDS = 240
FILE_LIMIT = 64 * 1024 * 1024
TOTAL_ATTEMPT_LIMIT = 128 * 1024 * 1024
MAX_ATTEMPT_FILES = 32
SCHEMA = 1
# R5B-R4 F02b: explicit observation-contract schema.  Current-campaign records
# must declare OBSERVER_SCHEMA and carry every mandatory validity field.
# Older data is accepted only as an explicitly declared historical schema,
# classified as observation-unavailable and never qualified for economic use.
OBSERVER_SCHEMA = 2
HISTORICAL_OBSERVER_SCHEMA = 1


class Refusal(Exception):
    pass


def require(condition, message):
    if not condition:
        raise Refusal(message)


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def write_new(path, data):
    with path.open("x") as f:
        json.dump(data, f, indent=2, sort_keys=True)
        f.write("\n")
        f.flush()
        os.fsync(f.fileno())


def append(campaign, event):
    with (campaign / "ledger.jsonl").open("a") as f:
        f.write(json.dumps(event, sort_keys=True) + "\n")
        f.flush()
        os.fsync(f.fileno())


@contextlib.contextmanager
def locked(campaign):
    with (campaign / "lock").open("r+") as f:
        fcntl.flock(f.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        yield


REQUIRED_STABLE_BINDINGS = (
    "baseline", "source_blob", "engine_sha256", "client_sha256", "workload_sha256",
    "gguf_sha256", "gguf_metadata_sha256", "canonical_manifest_sha256",
    "canonical_output_identity", "model_files", "prompt_cache_files",
    "configuration", "request_identities", "repetitions", "launch_order",
    "reference_runner_sha256", "gateway_entry_sha256", "c32_runner_sha256",
)


def init(campaign, identity):
    require(isinstance(identity, dict) and "stable" in identity, "invalid campaign identity structure")
    stable = identity["stable"]
    require(isinstance(stable, dict) and len(stable) > 0, "missing stable campaign bindings")
    for key in REQUIRED_STABLE_BINDINGS:
        require(key in stable and stable[key] is not None,
                "missing stable campaign binding: " + key)
    require(stable["baseline"] == BASELINE, "baseline binding mismatch")
    require(stable["engine_sha256"] == EXPECTED_ENGINE_SHA256,
            "engine binding mismatch at initialization")
    require(stable["repetitions"] == REPETITIONS, "repetition binding mismatch")
    require(stable["launch_order"] == list(ORDER), "launch order binding mismatch")
    require(stable["c32_runner_sha256"] == sha(Path(__file__)),
            "runner identity mismatch at initialization")
    require(stable["reference_runner_sha256"] == sha(REFERENCE),
            "reference runner identity mismatch at initialization")
    require(stable["gateway_entry_sha256"] == sha(REFERENCE.with_name("gateway_entry.py")),
            "gateway entry identity mismatch at initialization")
    require(stable["client_sha256"] == sha(CLIENT), "client identity mismatch at initialization")
    require(stable["workload_sha256"] == sha(WORKLOAD), "workload identity mismatch at initialization")
    require(stable["canonical_manifest_sha256"] == sha(CANONICAL_MANIFEST),
            "canonical manifest identity mismatch at initialization")
    campaign.mkdir(mode=0o700)
    (campaign / "lock").touch(exist_ok=False)
    (campaign / "ledger.jsonl").touch(exist_ok=False)
    append(campaign, {"event": "init", "schema": SCHEMA, "budget": 4,
                      "window_seconds": WINDOW_SECONDS, "started_at": time.time(),
                      "identity": identity})


def verify_attempt(path):
    listed = set()
    for line in (path / "SHA256SUMS").read_text().splitlines():
        digest, name = line.split("  ", 1)
        target = path / name
        require(not Path(name).is_absolute() and ".." not in Path(name).parts and
                name != "SHA256SUMS" and name not in listed, "invalid attempt manifest path")
        require(target.is_file() and sha(target) == digest, "attempt checksum mismatch")
        listed.add(name)
    actual = {str(p.relative_to(path)) for p in path.rglob("*")
              if p.is_file() and p.name != "SHA256SUMS"}
    require(listed == actual, "attempt checksum coverage mismatch")


def state(campaign):
    rows = [json.loads(line) for line in (campaign / "ledger.jsonl").read_text().splitlines()]
    require(rows and rows[0].get("event") == "init" and
            rows[0].get("schema") == SCHEMA and rows[0].get("budget") == 4 and
            rows[0].get("window_seconds") == WINDOW_SECONDS and
            type(rows[0].get("started_at")) in (int, float),
            "invalid campaign header")
    tail = rows[1:]
    require(len(tail) <= 8 and len(tail) % 2 == 0,
            "outstanding reservation or invalid ledger")
    completed = set()
    for i in range(0, len(tail), 2):
        arm = ORDER[i // 2]
        reserve, finish = tail[i:i + 2]
        require(reserve.get("event") == "reserve" and reserve.get("arm") == arm and
                type(reserve.get("time")) in (int, float), "invalid launch reservation")
        require(finish.get("event") == "finish" and finish.get("arm") == arm and
                finish.get("ok") is True and type(finish.get("time")) in (int, float) and
                finish["time"] >= reserve["time"], "failed/interrupted prior launch; stop")
        attempt = campaign / arm
        require((attempt / "identity.json").is_file() and
                reserve.get("identity_sha") == sha(attempt / "identity.json"),
                "launch reservation identity mismatch")
        require((attempt / "outcome.json").is_file() and
                sha(attempt / "outcome.json") == finish.get("outcome_sha"),
                "launch outcome mismatch")
        outcome = json.loads((attempt / "outcome.json").read_text())
        require(outcome.get("ok") is True and outcome.get("arm") == arm,
                "invalid prior outcome")
        verify_attempt(attempt)
        completed.add(arm)
    expected_files = completed | {"lock", "ledger.jsonl"}
    if len(completed) == len(ORDER) and (campaign / "analysis.json").is_file():
        expected_files.update(("analysis.json", "analysis.sha256.json"))
        analysis = json.loads((campaign / "analysis.json").read_text())
        digest = json.loads((campaign / "analysis.sha256.json").read_text())
        require(analysis.get("status") == "bounded_screening_only",
                "invalid campaign analysis")
        require(digest == {"sha256": sha(campaign / "analysis.json")},
                "campaign analysis checksum mismatch")
    require({p.name for p in campaign.iterdir()} == expected_files,
            "unexpected campaign artifact")
    next_arm = ORDER[len(completed)] if len(completed) < len(ORDER) else None
    return next_arm, tail


def _json_events(log):
    calls, prefills = [], []
    for line in log.read_text(errors="replace").splitlines():
        if "c32_econ_" not in line:
            continue
        start = line.find("{")
        require(start >= 0, "malformed C32 observer line")
        try:
            event = json.loads(line[start:])
        except (json.JSONDecodeError, UnicodeDecodeError) as error:
            raise Refusal("malformed C32 observer JSON: " + str(error))
        if event.get("kind") == "c32_econ_call":
            calls.append(event)
        elif event.get("kind") == "c32_econ_prefill":
            prefills.append(event)
        else:
            raise Refusal("unknown C32 observer record")
    return calls, prefills


def _span(record, name, positive=False):
    span = record.get("timing_ns", {}).get(name)
    require(isinstance(span, list) and len(span) == 2 and
            all(type(x) is int and x >= 0 for x in span) and
            span[0] > 0 and span[1] >= span[0] and
            (not positive or span[1] > span[0]), "invalid timing span: " + name)
    return span


def _encloses(parent, child):
    return parent[0] <= child[0] <= child[1] <= parent[1]


def observer_records(log, enabled, arm):
    calls, prefills = _json_events(log)
    if not enabled:
        require(not calls and not prefills, "observer disabled but emitted records")
        return {"calls": [], "prefills": [], "call_count": 0}
    require(len(prefills) == 12, "missing or duplicate prefill summaries")
    by_id = {}
    for p in prefills:
        rid = p.get("request_id")
        require(type(rid) is int and 1 <= rid <= 12 and rid not in by_id,
                "duplicate/malformed request summary")
        require(p.get("complete") is True and p.get("dropped_calls") == 0 and
                p.get("recorded_calls") == p.get("grouped_calls") and
                type(p.get("grouped_calls")) is int and 0 < p["grouped_calls"] <= 512 and
                type(p.get("routed_rows")) is int and p["routed_rows"] > 0,
                "incomplete/overflowed prefill record")
        span = p.get("prefill_wall_ns")
        require(isinstance(span, list) and len(span) == 2 and
                all(type(x) is int and x > 0 for x in span) and span[1] > span[0],
                "invalid prefill wall interval")
        by_id[rid] = p
    require(set(by_id) == set(range(1, 13)), "missing request identities")
    grouped = {rid: [] for rid in by_id}
    seen = set()
    for r in calls:
        rid, cid = r.get("request_id"), r.get("call_id")
        require(type(rid) is int and rid in grouped and type(cid) is int and cid > 0 and
                (rid, cid) not in seen, "duplicate/malformed grouped-call record")
        seen.add((rid, cid))
        require(r.get("parent_request_id") == rid and r.get("pair_parent_call_id") == cid and
                r.get("incomplete") is False and
                type(r.get("routed_rows")) is int and r["routed_rows"] > 0 and
                type(r.get("nonempty_groups")) is int and r["nonempty_groups"] > 0,
                "incomplete/malformed grouped-call record")
        group_wall = _span(r, "grouped_call_wall", positive=True)
        selection = _span(r, "selection")
        require(_encloses(group_wall, selection),
                "selection interval escapes grouped-call parent")
        selected = r.get("selected_experts")
        widths = r.get("selected_widths")
        require(isinstance(selected, list) and len(selected) == 2 and
                all(type(x) is int for x in selected) and
                isinstance(widths, list) and len(widths) == 2 and
                all(type(x) is int for x in widths), "invalid selected-pair identity")
        if selected[0] >= 0:
            require(selected[1] >= 0 and all(x > 0 for x in widths) and
                    type(r.get("pair_rows")) is int and r["pair_rows"] == sum(widths),
                    "invalid selected-pair dimensions")
            pair_wall = _span(r, "pair_wall", positive=True)
            require(_encloses(group_wall, pair_wall) and
                    selection[1] <= pair_wall[0],
                    "selected-pair interval escapes grouped-call/selection order")
            if r.get("following_groups", 0) > 0:
                continuation = _span(r, "canonical_continuation")
                require(continuation[0] >= pair_wall[1] and
                        _encloses(group_wall, continuation),
                        "canonical continuation overlaps selected pair")
            for key in ("cache_observed", "cache_pre_resident"):
                require(isinstance(r.get(key), list) and len(r[key]) == 2 and
                        all(type(x) is bool for x in r[key]), "invalid cache observation")
            for key in ("cache_hit", "cache_miss", "cache_load"):
                require(isinstance(r.get(key), list) and len(r[key]) == 2 and
                        all(type(x) is bool for x in r[key]), "invalid cache transition")
            for key in ("cache_pre_slot", "cache_slot"):
                require(isinstance(r.get(key), list) and len(r[key]) == 2 and
                        all(type(x) is int and x >= -1 for x in r[key]),
                        "invalid cache slot observation")
            # R5B-R4 F02b: unambiguous four-way observation contract.
            # 1. Joint pre-pair residency and slot identity:
            #    cache_joint_observed, cache_pre_resident, cache_pre_slot,
            #    cache_pre_pair_resident.
            # 2. Actual per-expert acquisition-time observation:
            #    cache_access_observed[2].
            # 3. Access transitions and acquisition outcomes:
            #    cache_hit / cache_miss / cache_load / cache_slot / outcome.
            # 4. Unavailable or incomplete observation: joint_observed=false or
            #    an explicitly declared historical observer schema.
            # Missing mandatory fields must never silently qualify a record.
            schema = r.get("observer_schema")
            require(type(schema) is int and
                    schema in (OBSERVER_SCHEMA, HISTORICAL_OBSERVER_SCHEMA),
                    "missing or unsupported observer record schema")
            if schema == HISTORICAL_OBSERVER_SCHEMA:
                # Historical compatibility ONLY through an explicit schema
                # declaration; such records cannot assert current validity.
                require(r.get("cache_joint_observed") in (None, False) and
                        r.get("cache_pre_pair_resident") in (None, False) and
                        r.get("cache_access_observed") in (None, [False, False]),
                        "historical observer schema cannot assert current validity")
            else:
                require(type(r.get("cache_joint_observed")) is bool,
                        "missing or invalid cache_joint_observed")
                require(type(r.get("cache_pre_pair_resident")) is bool,
                        "missing or invalid cache_pre_pair_resident")
                require(isinstance(r.get("cache_access_observed"), list) and
                        len(r["cache_access_observed"]) == 2 and
                        all(type(x) is bool for x in r["cache_access_observed"]),
                        "missing or invalid cache_access_observed")
                joint = r["cache_joint_observed"]
                pre = r["cache_pre_resident"]
                slots = r["cache_pre_slot"]
                access = r["cache_access_observed"]
                hit, miss, load = r["cache_hit"], r["cache_miss"], r["cache_load"]
                if joint:
                    expected_pair = pre[0] and pre[1]
                    require(all(r["cache_observed"]) and
                            r["cache_pre_pair_resident"] == expected_pair and
                            all((slots[k] >= 0) == pre[k] for k in (0, 1)) and
                            (not (pre[0] and pre[1]) or slots[0] != slots[1]),
                            "inconsistent joint pre-pair observation")
                else:
                    # Unavailable joint state cannot carry acquisition state;
                    # an acquisition must never masquerade as a joint snapshot.
                    require(not any(r["cache_observed"]) and
                            not any(pre) and slots == [-1, -1] and
                            r["cache_pre_pair_resident"] is False and
                            not any(access) and
                            not any(hit + miss + load),
                            "acquisition cannot masquerade as unavailable joint observation")
                # R5B-R5 F01: joint pre-pair residency (pre, slots) is an
                # immutable snapshot taken before the pair executes, while
                # cache_hit/miss/load describe independent acquisition-time
                # transitions in actual side order: side 0 (A/e1) then side 1
                # (B/e2).  A resident side hit stays in its pre-slot.  An absent
                # side loads before the later side; if side 1 was resident and
                # is then re-acquired after side 0 occupied its prior slot,
                # it is a legitimate archived canonical eviction/continuation,
                # but never a completed cooperative pair.
                temporal_slots = r.get("cache_slot")
                outcome = r.get("outcome")
                if outcome == "refused":
                    if not any(access):
                        require(not any(hit + miss + load) and
                                temporal_slots == [-1, -1],
                                "refused acquisition has contradictory early-refusal transitions")
                    else:
                        require(all(access) and
                                not any(hit) and all(miss) and all(load) and
                                isinstance(temporal_slots, list) and
                                len(temporal_slots) == 2 and
                                all(type(x) is int and x >= 0 for x in temporal_slots),
                                "refused acquisition has invalid preparation transitions")
                        require(r.get("following_groups", 0) > 0,
                                "prepared refusal lacks canonical continuation")
                        continuation = r.get("timing_ns", {}).get("canonical_continuation")
                        require(isinstance(continuation, list) and
                                len(continuation) == 2 and
                                all(type(x) is int and x >= 0 for x in continuation) and
                                continuation[1] > continuation[0],
                                "prepared refusal lacks canonical continuation timing")
                for k in (0, 1):
                    other = 1 - k
                    require(access[k] == bool(hit[k] or miss[k] or load[k]),
                            "access observation inconsistent with transitions")
                    require(not (hit[k] and miss[k]),
                            "contradictory acquisition hit and miss")
                    require(not load[k] or miss[k],
                            "cache load without acquisition miss")
                    require(not hit[k] or pre[k],
                            "acquisition hit lacks joint residency or prior load")
                    if pre[k] and (miss[k] or load[k]):
                        require(k == 1 and not pre[0] and miss[0] and load[0] and
                                outcome == "canonical",
                                "resident-to-miss transition lacks canonical causal eviction")
                        require(isinstance(temporal_slots, list) and
                                len(temporal_slots) == 2 and temporal_slots[k] >= 0 and
                                temporal_slots[k] != slots[k],
                                "resident eviction has invalid victim/final slot identity")
                        require(load[0] and temporal_slots[0] == slots[k],
                                "absent expert did not occupy the resident victim slot")
                    require((not load[k]) or
                            (isinstance(r.get("cache_slot"), list) and
                             len(r["cache_slot"]) == 2 and r["cache_slot"][k] >= 0),
                            "cache load lacks a final slot identity")
                    if hit[k]:
                        require(slots[k] >= 0 and temporal_slots[k] == slots[k],
                                "resident hit changed or lost pre-slot identity")
                if outcome != "refused":
                    require(isinstance(temporal_slots, list) and
                            len(temporal_slots) == 2 and
                            temporal_slots[0] != temporal_slots[1],
                            "incorrect or colliding acquisition victim slot")
                outcome = r.get("outcome")
                if outcome == "canonical":
                    require(all(access),
                            "incomplete canonical acquisition lacks per-side access")
                    require(all(miss[k] == load[k] for k in (0, 1)),
                            "incomplete canonical acquisition has miss/load mismatch")
                elif outcome == "completed":
                    require(all(access),
                            "completed pair lacks per-side access observation")
            if arm.startswith("A"):
                require(r.get("outcome") == "canonical" and
                        r.get("selection_observer_only") is True,
                        "canonical observer changed execution policy")
            else:
                require(r.get("selection_observer_only") is False,
                        "cooperative arm used observer-only selection")
            if arm.startswith("B") and r.get("outcome") == "completed":
                component_spans = []
                for name in ("admission", "acquisition", "scratch_allocation",
                             "worker_configuration", "helper_worker_configuration",
                             "helper_creation", "caller_body", "helper_body",
                             "completion_join", "worker_restore", "ordered_accumulation",
                             "scratch_release", "ownership_release"):
                    component_spans.append(_span(r, name))
                require(all(_encloses(pair_wall, span) for span in component_spans),
                        "cooperative component interval escapes selected-pair parent")
            if arm.startswith("A") or r.get("outcome") == "refused":
                releases = r.get("timing_ns", {}).get("canonical_owner_release")
                require(isinstance(releases, list) and len(releases) == 2,
                        "missing canonical ownership-release intervals")
                for release in releases:
                    require(isinstance(release, list) and len(release) == 2 and
                            all(type(x) is int and x > 0 for x in release) and
                            release[1] >= release[0] and
                            _encloses(pair_wall, release),
                            "invalid canonical ownership-release interval")
        else:
            require(r.get("outcome") == "no_candidate", "unexpected no-candidate outcome")
        grouped[rid].append(r)
    for rid, records in grouped.items():
        records.sort(key=lambda x: x["call_id"])
        p = by_id[rid]
        require([r["call_id"] for r in records] == list(range(1, p["grouped_calls"] + 1)) and
                len(records) == p["recorded_calls"] and
                sum(r["routed_rows"] for r in records) == p["routed_rows"],
                "missing calls or routed-row denominator mismatch")
    return {"calls": calls, "prefills": prefills, "call_count": len(calls)}


def _record_mismatches(left, right):
    fields = ("observer_schema", "layer", "forward_width", "d_dim", "i_dim",
              "selected_experts", "selected_widths", "pair_rows", "routed_rows",
              "cache_observed", "cache_pre_resident", "cache_pre_slot",
              "cache_hit", "cache_miss", "cache_load", "cache_slot",
              "cache_pre_pair_resident", "cache_joint_observed",
              "cache_access_observed")
    return [key for key in fields if left.get(key) != right.get(key)]


def _observation_classification(record):
    """Classify the observation contract of a single arm's call record.

    Only 'valid' records qualify for current-campaign economic matching.
    Every unavailable or incomplete classification stays in denominators.
    """
    if record.get("observer_schema") == HISTORICAL_OBSERVER_SCHEMA:
        return "historical_schema"
    if record.get("observer_schema") != OBSERVER_SCHEMA:
        return "missing_schema"
    required = ("cache_joint_observed", "cache_pre_pair_resident",
                "cache_access_observed")
    if any(key not in record for key in required):
        return "missing_mandatory_fields"
    if (type(record["cache_joint_observed"]) is not bool or
        type(record["cache_pre_pair_resident"]) is not bool or
        not (isinstance(record["cache_access_observed"], list) and
             len(record["cache_access_observed"]) == 2 and
             all(type(x) is bool for x in record["cache_access_observed"]))):
        return "invalid_observation_fields"
    if not record["cache_joint_observed"]:
        return "joint_observation_unavailable"
    if record.get("outcome") == "completed" and not all(record["cache_access_observed"]):
        return "access_observation_unavailable"
    outcome = record.get("outcome")
    if outcome == "canonical" and not all(record["cache_access_observed"]):
        return "incomplete_canonical_acquisition"
    if outcome == "canonical":
        miss = record.get("cache_miss", [False, False])
        load = record.get("cache_load", [False, False])
        if any(miss[k] != load[k] for k in (0, 1)):
            return "incomplete_canonical_acquisition"
    if outcome == "refused" and any(record["cache_access_observed"]):
        return "refusal_with_acquisition"
    if outcome == "refused":
        return "legitimate_refusal"
    for k in (0, 1):
        hit = record.get("cache_hit", [False, False])[k]
        miss = record.get("cache_miss", [False, False])[k]
        load = record.get("cache_load", [False, False])[k]
        if record["cache_access_observed"][k] != bool(hit or miss or load):
            return "access_transition_inconsistent"
        if hit and miss:
            return "contradictory_hit_and_miss"
        if load and not miss:
            return "cache_load_without_miss"
    pre = record.get("cache_pre_resident")
    slots = record.get("cache_pre_slot")
    final_slots = record.get("cache_slot")
    if not (isinstance(pre, list) and len(pre) == 2 and
            isinstance(slots, list) and len(slots) == 2 and
            isinstance(final_slots, list) and len(final_slots) == 2):
        return "missing_cache_slot_history"
    for k in (0, 1):
        hit = record.get("cache_hit", [False, False])[k]
        miss = record.get("cache_miss", [False, False])[k]
        load = record.get("cache_load", [False, False])[k]
        if hit:
            if not pre[k] or final_slots[k] != slots[k]:
                return "invalid_resident_hit_slot"
        if pre[k] and (miss or load):
            if not (k == 1 and not pre[0] and
                    record.get("cache_miss", [False, False])[0] and
                    record.get("cache_load", [False, False])[0] and
                    outcome == "canonical" and
                    final_slots[k] >= 0 and final_slots[k] != slots[k]):
                return "impossible_resident_to_miss_transition"
    if final_slots[0] == final_slots[1]:
        return "contradictory_victim_slot_identity"
    return "valid"


def _native_request_map(outcome):
    native = {
        (repetition, item["artifact_id"]): item
        for repetition, requests in enumerate(outcome["native_prefill"], start=1)
        for item in requests
    }
    moe = {
        (repetition, item["artifact_id"]): item["prefill_moe_s"]
        for repetition, requests in enumerate(outcome["native_moe_prefill"], start=1)
        for item in requests
    }
    require(set(native) == set(moe), "native MoE/pre-fill request identities differ")
    return {key: dict(item, prefill_moe_s=moe[key]) for key, item in native.items()}


def _launch_contrast(canonical_arm, cooperative_arm, arms):
    canonical = _native_request_map(arms[canonical_arm])
    cooperative = _native_request_map(arms[cooperative_arm])
    require(set(canonical) == set(cooperative),
            "native request/repetition identities differ in launch-pair contrast")
    blocks = []
    for repetition, artifact_id in sorted(canonical):
        left, right = canonical[(repetition, artifact_id)], cooperative[(repetition, artifact_id)]
        blocks.append({
            "artifact_id": artifact_id, "repetition": repetition,
            "canonical_moe_prefill_s": left["prefill_moe_s"],
            "cooperative_moe_prefill_s": right["prefill_moe_s"],
            "canonical_prefill_s": left["prefill_s"],
            "cooperative_prefill_s": right["prefill_s"],
            "canonical_client_wall_s": left["client_wall_s"],
            "cooperative_client_wall_s": right["client_wall_s"],
        })
    def totals(left_key, right_key):
        left_total = sum(block[left_key] for block in blocks)
        right_total = sum(block[right_key] for block in blocks)
        ratio = right_total / left_total if left_total else None
        return {
            "canonical_total_s": left_total, "cooperative_total_s": right_total,
            "cooperative_to_canonical_ratio": ratio,
            "reduction_fraction": 1.0 - ratio if ratio is not None else None,
        }
    return {
        "canonical_launch": canonical_arm, "cooperative_launch": cooperative_arm,
        "matched_request_blocks": blocks, "count": len(blocks),
        "native_moe_prefill": totals(
            "canonical_moe_prefill_s", "cooperative_moe_prefill_s"),
        "native_prefill": totals("canonical_prefill_s", "cooperative_prefill_s"),
        "client_request_wall": totals("canonical_client_wall_s", "cooperative_client_wall_s"),
    }


def _conditional_block_interval(rows):
    if not rows:
        return None
    block_ids = []
    by_artifact = {}
    for row in rows:
        artifact_id, repetition = row.get("artifact_id"), row.get("repetition")
        require(isinstance(artifact_id, str) and artifact_id and
                type(repetition) is int and 1 <= repetition <= REPETITIONS,
                "block identity missing or outside frozen repetition range")
        canonical = row.get("canonical_wall_ns")
        cooperative = row.get("cooperative_wall_ns")
        require(type(canonical) in (int, float) and math.isfinite(canonical) and
                type(cooperative) in (int, float) and math.isfinite(cooperative) and
                canonical > 0 and cooperative >= 0,
                "invalid or nonfinite timing/denominator")
        block_ids.append((artifact_id, repetition))
        by_artifact.setdefault(artifact_id, []).append(row)
    require(len(block_ids) == len(set(block_ids)),
            "duplicate artifact/repetition block identity")
    if len(rows) < REPETITIONS:
        return None
    expected_repetitions = set(range(1, REPETITIONS + 1))
    if any({row["repetition"] for row in blocks} != expected_repetitions
           for blocks in by_artifact.values()):
        return None
    rng = random.Random(3201)
    reductions = []
    for _ in range(10000):
        sample = []
        for blocks in by_artifact.values():
            sample.extend(blocks[rng.randrange(len(blocks))] for _ in blocks)
        canonical = sum(row["canonical_wall_ns"] for row in sample)
        cooperative = sum(row["cooperative_wall_ns"] for row in sample)
        require(canonical > 0 and math.isfinite(canonical) and
                math.isfinite(cooperative), "invalid bootstrap denominator")
        reductions.append(1.0 - cooperative / canonical)
    if not reductions:
        return None
    reductions.sort()
    return {
        "method": "paired percentile bootstrap resampling repetition blocks within artifact strata",
        "scope": "conditional within the two observed launches; not a launch-level interval",
        "confidence": 0.95, "resamples": len(reductions), "seed": 3201,
        "reduction_lower": reductions[int(0.025 * (len(reductions) - 1))],
        "reduction_upper": reductions[int(0.975 * (len(reductions) - 1))],
        "distinct_blocks": len(rows),
        "artifact_strata": len(by_artifact),
    }


def _coverage_accounting(canonical_calls, cooperative_calls, canonical_prefills,
                         cooperative_prefills, diagnostics, measured_ids):
    def keyed(records, name):
        keys = [(record.get("request_id"), record.get("call_id")) for record in records]
        require(all(type(request_id) is int and type(call_id) is int and call_id > 0
                    for request_id, call_id in keys), name + " has invalid call identity")
        require(len(keys) == len(set(keys)), "duplicate " + name + " call identity")
        return dict(zip(keys, records))

    def prefill_groups(records, name):
        result = {}
        for record in records:
            request_id = record.get("request_id")
            grouped_calls = record.get("grouped_calls")
            require(type(request_id) is int and
                    request_id not in result and type(grouped_calls) is int and
                    grouped_calls >= 0, name + " has invalid prefill grouping")
            result[request_id] = grouped_calls
        return result

    all_canonical = keyed(canonical_calls, "canonical")
    all_cooperative = keyed(cooperative_calls, "cooperative")
    canonical_groups = prefill_groups(canonical_prefills, "canonical")
    cooperative_groups = prefill_groups(cooperative_prefills, "cooperative")
    expected_canonical_all = {
        (request_id, call_id)
        for request_id, count in canonical_groups.items()
        for call_id in range(1, count + 1)
    }
    expected_cooperative_all = {
        (request_id, call_id)
        for request_id, count in cooperative_groups.items()
        for call_id in range(1, count + 1)
    }
    expected_canonical = {key for key in expected_canonical_all
                          if key[0] in measured_ids}
    expected_cooperative = {key for key in expected_cooperative_all
                            if key[0] in measured_ids}
    canonical = {key: record for key, record in all_canonical.items()
                 if key[0] in measured_ids}
    cooperative = {key: record for key, record in all_cooperative.items()
                   if key[0] in measured_ids}
    expected_keys = expected_canonical | expected_cooperative | set(canonical) | set(cooperative)

    def selected(record):
        experts = record.get("selected_experts")
        require(isinstance(experts, list) and experts and type(experts[0]) is int,
                "invalid selected-call identity")
        return experts[0] >= 0

    diagnostic = diagnostics
    require(isinstance(diagnostic, dict) and
            isinstance(diagnostic.get("pair_selection"), dict),
            "missing cooperative selection diagnostics")
    selection = diagnostic["pair_selection"]

    def counter(source, key):
        value = source.get(key)
        require(type(value) is int and value >= 0,
                "invalid coverage diagnostic: " + key)
        return value

    structural = counter(selection, "structural_candidates")
    diagnostic_selected = counter(selection, "selected_samples")
    diagnostic_attempts = counter(diagnostic, "attempts")
    diagnostic_completed = counter(diagnostic, "completed_pairs")
    diagnostic_refused = counter(diagnostic, "refused")
    diagnostic_failures = counter(diagnostic, "postdispatch_failures")
    all_cooperative_selected = [record for record in all_cooperative.values()
                                if selected(record)]
    probe_records = [record for key, record in all_cooperative.items()
                     if key[0] not in measured_ids]
    probe_selected = [record for record in probe_records if selected(record)]
    observed_candidates = sum(counter(record, "candidate_count")
                               for record in all_cooperative.values())
    observed_selected = len(all_cooperative_selected)
    observed_attempts = sum(record.get("outcome") is not None
                            for record in all_cooperative_selected)
    observed_completed = sum(record.get("outcome") == "completed"
                             for record in all_cooperative_selected)
    observed_refused = sum(record.get("outcome") == "refused"
                           for record in all_cooperative_selected)
    observed_failures = sum(record.get("outcome") not in ("completed", "refused")
                            for record in all_cooperative_selected)
    probe_candidates = sum(counter(record, "candidate_count") for record in probe_records)
    probe_selected_count = len(probe_selected)
    probe_attempts = sum(record.get("outcome") is not None for record in probe_selected)
    probe_completed = sum(record.get("outcome") == "completed" for record in probe_selected)
    probe_refused = sum(record.get("outcome") == "refused" for record in probe_selected)
    probe_failures = sum(record.get("outcome") not in ("completed", "refused")
                         for record in probe_selected)
    measured_candidates = structural - probe_candidates
    measured_selected_count = diagnostic_selected - probe_selected_count
    measured_attempts = diagnostic_attempts - probe_attempts
    measured_completed = diagnostic_completed - probe_completed
    measured_refused = diagnostic_refused - probe_refused
    measured_failures = diagnostic_failures - probe_failures
    require(min(measured_candidates, measured_attempts, measured_completed,
                measured_refused, measured_failures) >= 0,
            "probe records exceed the corresponding C31 diagnostic population")
    request_call_reconciled = (
        set(all_canonical) == expected_canonical_all and
        set(all_cooperative) == expected_cooperative_all)
    diagnostic_reconciled = (
        observed_candidates == structural and observed_selected == diagnostic_selected and
        observed_attempts == diagnostic_attempts and
        diagnostic_selected == diagnostic_attempts and
        observed_completed == diagnostic_completed and
        observed_refused == diagnostic_refused and
        observed_failures == diagnostic_failures and
        diagnostic_attempts == diagnostic_completed + diagnostic_refused +
        diagnostic_failures and request_call_reconciled)

    missing_canonical = expected_keys - set(canonical)
    missing_cooperative = expected_keys - set(cooperative)
    unexpected_canonical = set(canonical) - expected_canonical
    unexpected_cooperative = set(cooperative) - expected_cooperative
    mismatches = []
    matching_calls = set()
    matching_pairs = set()
    for key in sorted(expected_keys):
        unexpected = []
        if key in unexpected_canonical:
            unexpected.append("unexpected_canonical_call")
        if key in unexpected_cooperative:
            unexpected.append("unexpected_cooperative_call")
        if unexpected:
            mismatches.append({"request_id": key[0], "call_id": key[1],
                               "fields": unexpected})
            continue
        left, right = canonical.get(key), cooperative.get(key)
        if left is None or right is None:
            mismatches.append({
                "request_id": key[0], "call_id": key[1],
                "fields": ["missing_canonical" if left is None else "missing_cooperative"],
            })
            continue
        if not selected(left) and not selected(right):
            continue
        # R5B-R2 F02a + R5B-R4 F02b: require positive joint-observation
        # validity AND a complete, coherent per-access observation contract in
        # BOTH arms for economic matching.  Missing mandatory fields, invalid
        # types, historical schema declarations and unavailable observations
        # are excluded from matching_calls/matching_pairs while remaining in
        # denominators with an explicit mismatch reason.
        left_class = _observation_classification(left)
        right_class = _observation_classification(right)
        if left_class != "valid" or right_class != "valid":
            reasons = []
            if left_class != "valid":
                reasons.append("canonical_" + left_class)
            if right_class != "valid":
                reasons.append("cooperative_" + right_class)
            mismatches.append({
                "request_id": key[0], "call_id": key[1],
                "fields": reasons,
            })
            continue
        diffs = _record_mismatches(left, right)
        if diffs:
            mismatches.append({"request_id": key[0], "call_id": key[1], "fields": diffs})
            continue
        matching_calls.add(key)
        if right.get("outcome") == "completed":
            matching_pairs.add(key)

    canonical_selected = sum(selected(record) for record in canonical.values())
    measured_selected = [record for record in cooperative.values() if selected(record)]
    observed_measured_candidates = sum(counter(record, "candidate_count")
                                       for record in cooperative.values())
    measured_reconciliation = (
        observed_measured_candidates == measured_candidates and
        len(measured_selected) == measured_selected_count == measured_attempts and
        sum(record.get("outcome") == "completed" for record in measured_selected)
        == measured_completed and
        sum(record.get("outcome") == "refused" for record in measured_selected)
        == measured_refused and
        sum(record.get("outcome") not in ("completed", "refused")
            for record in measured_selected) == measured_failures)
    # F01: Combined distinct selected-population (union) as denominator.
    # Missing records remain explicit and must not cause coverage inflation.
    canonical_selected_keys = {key for key, record in canonical.items() if selected(record)}
    cooperative_selected_keys = {key for key, record in cooperative.items() if selected(record)}
    combined_selected_population = len(canonical_selected_keys | cooperative_selected_keys)
    call_population = combined_selected_population
    pair_population = measured_completed
    call_coverage = (
        len(matching_calls) / call_population
        if call_population and len(matching_calls) <= call_population else None)
    pair_coverage = (
        len(matching_pairs) / pair_population
        if pair_population and len(matching_pairs) <= pair_population else None)
    # Per-arm matching coverage reported separately from combined.
    canonical_coverage = (
        len(matching_calls) / len(canonical_selected_keys)
        if canonical_selected_keys and len(matching_calls) <= len(canonical_selected_keys) else None)
    cooperative_coverage = (
        len(matching_calls) / len(cooperative_selected_keys)
        if cooperative_selected_keys and len(matching_calls) <= len(cooperative_selected_keys) else None)
    # Combined coverage: indeterminate when records are absent from BOTH arms,
    # preventing reliable population reconstruction.  Records present in only
    # one arm are still observed and do not trigger indeterminate status.
    # The observed-record-only upper bound is reported separately.
    missing_both_arms = missing_canonical & missing_cooperative
    has_missing_records = bool(missing_both_arms)
    combined_coverage_upper_bound = (
        len(matching_calls) / combined_selected_population
        if combined_selected_population and len(matching_calls) <= combined_selected_population else None)
    combined_coverage = None if has_missing_records else combined_coverage_upper_bound
    combined_coverage_indeterminate = has_missing_records
    participation_coverage = (
        measured_selected_count / measured_candidates if measured_candidates else None)
    return {
        "expected_keys": expected_keys,
        "expected_canonical_call_records": len(expected_canonical_all),
        "expected_cooperative_call_records": len(expected_cooperative_all),
        "observed_canonical_call_records": len(all_canonical),
        "observed_cooperative_call_records": len(all_cooperative),
        "canonical": canonical,
        "cooperative": cooperative,
        "matching_call_keys": matching_calls,
        "matching_pair_keys": matching_pairs,
        "mismatches": mismatches,
        "canonical_structural_candidates":
            sum(counter(record, "candidate_count") for record in canonical.values()),
        "cooperative_structural_candidates": measured_candidates,
        "selected_calls": measured_selected_count,
        "attempted_pairs": measured_attempts,
        "completed_pairs": measured_completed,
        "refused_pairs": measured_refused,
        "postdispatch_failures": measured_failures,
        "matched_selected_calls": len(matching_calls),
        "matched_completed_pairs": len(matching_pairs),
        "call_matching_population": call_population,
        "pair_matching_population": pair_population,
        "combined_selected_population": combined_selected_population,
        "participation_coverage": participation_coverage,
        "call_coverage": call_coverage,
        "pair_coverage": pair_coverage,
        "canonical_coverage": canonical_coverage,
        "cooperative_coverage": cooperative_coverage,
        "combined_coverage": combined_coverage,
        "combined_coverage_upper_bound": combined_coverage_upper_bound,
        "combined_coverage_indeterminate": combined_coverage_indeterminate,
        "missing_canonical_records": len(missing_canonical),
        "missing_cooperative_records": len(missing_cooperative),
        "unexpected_canonical_records": len(unexpected_canonical),
        "unexpected_cooperative_records": len(unexpected_cooperative),
        "diagnostic_reconciliation_holds":
            diagnostic_reconciled and measured_reconciliation,
        "diagnostic_observed": {
            "candidate_count": observed_candidates,
            "selected_count": observed_attempts,
            "completed_count": observed_completed,
            "refused_count": observed_refused,
            "postdispatch_failure_count": observed_failures,
        },
    }


def _request_blocks(rows):
    grouped = {}
    for row in rows:
        key = row["request_id"]
        block = grouped.setdefault(key, {
            "request_id": key, "artifact_id": row["artifact_id"],
            "repetition": row["repetition"], "matched_items": 0,
            "canonical_wall_ns": 0, "cooperative_wall_ns": 0,
        })
        require(block["artifact_id"] == row["artifact_id"] and
                block["repetition"] == row["repetition"],
                "request ID maps to conflicting workload identities")
        block["matched_items"] += 1
        block["canonical_wall_ns"] += row["canonical_wall_ns"]
        block["cooperative_wall_ns"] += row["cooperative_wall_ns"]
    return [grouped[key] for key in sorted(grouped)]


def _policy_contrast_sign(cooperative_total, canonical_total):
    if not canonical_total or not cooperative_total:
        return None
    delta = cooperative_total / canonical_total - 1.0
    if delta == 0:
        return 0
    return 1 if delta > 0 else -1


def _economic_verdicts(pair_reduction, call_reduction, call_interval,
                       prefill_reduction, prefill_interval, pair_coverage,
                       call_coverage, prefill_coverage, observer_shifts,
                       observer_off_policy, observer_on_policy,
                       diagnostics_consistent=True, combined_coverage=None):
    selected_call_hurdle = 0.05
    prefill_hurdle = 0.01
    matching_values = [pair_coverage, call_coverage, prefill_coverage]
    if combined_coverage is not None:
        matching_values.append(combined_coverage)
    matching_sufficient = all(
        value is not None and value >= 0.8
        for value in matching_values) and \
        diagnostics_consistent
    interference = any(
        value is None or abs(value) >= prefill_hurdle
        for value in observer_shifts)
    off_sign = observer_off_policy
    on_sign = observer_on_policy
    policy_consistency = (
        "consistent" if off_sign is not None and on_sign is not None and
        off_sign == on_sign else "contradictory_observer_on_off")
    pair_verdict = (
        "affirmative" if pair_reduction is not None and pair_reduction > 0 and
        pair_coverage is not None and pair_coverage >= 0.8 and
        diagnostics_consistent else "inconclusive")
    call_verdict = (
        "affirmative" if call_interval is not None and
        call_interval["reduction_lower"] >= selected_call_hurdle and
        call_coverage is not None and call_coverage >= 0.8 and
        diagnostics_consistent else "inconclusive")
    prefill_verdict = (
        "affirmative" if prefill_interval is not None and
        prefill_interval["reduction_lower"] >= prefill_hurdle and
        not interference and matching_sufficient else "inconclusive")
    overall = (
        "passed_screening" if pair_verdict == "affirmative" and
        call_verdict == "affirmative" and prefill_verdict == "affirmative" and
        policy_consistency == "consistent" and not interference and
        matching_sufficient else "screening_inconclusive")
    return {
        "matching_sufficiency": "sufficient" if matching_sufficient
        else "insufficient_matching",
        "observer_interference": "material_interference" if interference
        else "acceptable",
        "observer_on_off_consistency": policy_consistency,
        "pair_economics": pair_verdict,
        "selected_call_economics": call_verdict,
        "whole_prefill_economics": prefill_verdict,
        "overall_screening": overall,
        "selected_call_point_estimate_meets_hurdle": (
            call_reduction is not None and call_reduction >= selected_call_hurdle),
        "whole_prefill_point_estimate_meets_hurdle": (
            prefill_reduction is not None and prefill_reduction >= prefill_hurdle),
        "selected_call_conservative_hurdle_met": (
            call_interval is not None and
            call_interval["reduction_lower"] >= selected_call_hurdle),
        "whole_prefill_conservative_hurdle_met": (
            prefill_interval is not None and
            prefill_interval["reduction_lower"] >= prefill_hurdle),
    }


def analyze(campaign):
    arms = {}
    for arm in ORDER:
        outcome = json.loads((campaign / arm / "outcome.json").read_text())
        require(outcome.get("ok") is True, "cannot analyze failed campaign")
        arms[arm] = outcome
    a1, b1 = arms["A1"], arms["B1"]
    request_maps = {
        arm: json.loads((campaign / arm / "request_map.json").read_text())
        for arm in ORDER
    }
    require(all(request_maps[arm] == request_maps["A0"] for arm in ORDER[1:]),
            "request/repetition map differs between launch arms")
    all_requests = request_maps["A1"]
    all_request_ids = [item["request_id"] for item in all_requests]
    probe_requests = [item for item in all_requests if item["probe"]]
    measured_requests = [item for item in request_maps["A1"] if not item["probe"]]
    request_ids = [item["request_id"] for item in measured_requests]
    request_blocks = [(item["artifact_id"], item["repetition"])
                      for item in measured_requests]
    expected_blocks = {
        (artifact_id, repetition)
        for artifact_id in prior.EXPECTED
        for repetition in range(1, REPETITIONS + 1)
    }
    require(len(all_request_ids) == len(set(all_request_ids)) and
            len(all_request_ids) == len(expected_blocks) + REPETITIONS and
            all(type(item["request_id"]) is int and type(item["probe"]) is bool and
                type(item["repetition"]) is int and
                1 <= item["repetition"] <= REPETITIONS
                for item in all_requests) and
            len(probe_requests) == REPETITIONS and
            {item["repetition"] for item in probe_requests} ==
            set(range(1, REPETITIONS + 1)) and
            all(isinstance(item.get("artifact_id"), str) and item["artifact_id"]
                for item in measured_requests) and
            len(request_ids) == len(set(request_ids)) and
            len(request_blocks) == len(set(request_blocks)) and
            set(request_blocks) == expected_blocks,
            "request map violates frozen artifact/repetition identities")
    request_identity = {
        item["request_id"]: {"artifact_id": item["artifact_id"],
                             "repetition": item["repetition"]}
        for item in measured_requests
    }
    launch_pair_contrasts = {
        "observer_off": dict(_launch_contrast("A0", "B0", arms),
                             execution_order=["A0", "B0"]),
        "observer_on": dict(_launch_contrast("A1", "B1", arms),
                            execution_order=["B1", "A1"]),
    }
    measured_ids = set(request_ids)
    all_canonical_calls = a1["observer"]["calls"]
    all_cooperative_calls = b1["observer"]["calls"]
    canonical_calls = [r for r in all_canonical_calls if r["request_id"] in measured_ids]
    cooperative_calls = [r for r in all_cooperative_calls if r["request_id"] in measured_ids]
    canonical_prefills = [p for p in a1["observer"]["prefills"]
                          if p["request_id"] in measured_ids]
    cooperative_prefills = [p for p in b1["observer"]["prefills"]
                            if p["request_id"] in measured_ids]
    coverage = _coverage_accounting(
        all_canonical_calls, all_cooperative_calls,
        a1["observer"]["prefills"], b1["observer"]["prefills"],
        b1.get("diagnostics"), measured_ids)
    a_calls, b_calls = coverage["canonical"], coverage["cooperative"]
    mismatches, pair_rows, call_rows = list(coverage["mismatches"]), [], []
    for key in sorted(coverage["expected_keys"]):
        left, right = a_calls.get(key), b_calls.get(key)
        if key not in coverage["matching_call_keys"]:
            continue
        canonical_pair = _span(left, "pair_wall", True)
        cooperative_pair = _span(right, "pair_wall", True)
        canonical_call = _span(left, "grouped_call_wall", True)
        cooperative_call = _span(right, "grouped_call_wall", True)
        identity = request_identity.get(key[0], {})
        call_rows.append({"request_id": key[0], "call_id": key[1],
                          "artifact_id": identity.get("artifact_id"),
                          "repetition": identity.get("repetition"),
                          "canonical_wall_ns": canonical_call[1] - canonical_call[0],
                          "cooperative_wall_ns": cooperative_call[1] - cooperative_call[0],
                          "cooperative_outcome": right["outcome"]})
        if key in coverage["matching_pair_keys"]:
            pair_rows.append({"request_id": key[0], "call_id": key[1],
                              "artifact_id": identity.get("artifact_id"),
                              "repetition": identity.get("repetition"),
                              "canonical_wall_ns": canonical_pair[1] - canonical_pair[0],
                              "cooperative_wall_ns": cooperative_pair[1] - cooperative_pair[0]})
    pair_ratio = (sum(x["cooperative_wall_ns"] for x in pair_rows) /
                  sum(x["canonical_wall_ns"] for x in pair_rows)) if pair_rows else None
    call_ratio = (sum(x["cooperative_wall_ns"] for x in call_rows) /
                  sum(x["canonical_wall_ns"] for x in call_rows)) if call_rows else None
    eligible_calls = [r for r in cooperative_calls if r["selected_experts"][0] >= 0]
    eligible_pairs = [r for r in eligible_calls if r["outcome"] == "completed"]
    pair_coverage = coverage["pair_coverage"]
    call_coverage = coverage["call_coverage"]
    prefill_by_arm = {}
    for arm, prefills in (("A1", canonical_prefills), ("B1", cooperative_prefills)):
        keyed_prefills = {}
        for prefill in prefills:
            request_id = prefill["request_id"]
            require(request_id not in keyed_prefills,
                    "duplicate " + arm + " prefill identity")
            keyed_prefills[request_id] = prefill
        prefill_by_arm[arm] = keyed_prefills
    prefill_rows = []
    for rid in sorted(measured_ids):
        left, right = prefill_by_arm["A1"].get(rid), prefill_by_arm["B1"].get(rid)
        if left is None or right is None:
            missing = "missing_canonical_prefill" if left is None else "missing_cooperative_prefill"
            mismatches.append({"request_id": rid, "call_id": None, "fields": [missing]})
            prefill_rows.append({"request_id": rid, "matched": False})
            continue
        lt, rt = left["prefill_wall_ns"], right["prefill_wall_ns"]
        identity = request_identity[rid]
        prefill_rows.append({"request_id": rid, "matched": True,
                             "artifact_id": identity["artifact_id"],
                             "repetition": identity["repetition"],
                             "canonical_wall_ns": lt[1] - lt[0],
                             "cooperative_wall_ns": rt[1] - rt[0]})
    prefill_matching_coverage = (
        sum(row["matched"] for row in prefill_rows) / len(measured_ids)
        if measured_ids else None)
    unmatched_observations = [
        {"request_id": m["request_id"], "call_id": m["call_id"],
         "reason": ";".join(m["fields"])}
        for m in mismatches
    ]
    coverage_report = {
        "participation_coverage_definition":
            "cooperative selected samples / diagnostic structural candidates",
        "call_matching_coverage_definition":
            "matched selected call identities / combined distinct selected-population (union of canonical and cooperative selected keys)",
        "canonical_matching_coverage_definition":
            "matched selected call identities / canonical selected keys",
        "cooperative_matching_coverage_definition":
            "matched selected call identities / cooperative selected keys",
        "combined_matching_coverage_definition":
            "matched selected call identities / combined distinct selected-population (union); indeterminate when missing records prevent reliable population reconstruction",
        "pair_matching_coverage_definition":
            "matched completed call identities / cooperative diagnostic completions",
        "prefill_matching_coverage_definition":
            "matched canonical/cooperative prefill request blocks / frozen measured request population",
        "canonical_structural_candidate_population":
            coverage["canonical_structural_candidates"],
        "cooperative_structural_candidate_population":
            coverage["cooperative_structural_candidates"],
        "selected_calls": coverage["selected_calls"],
        "attempted_pairs": coverage["attempted_pairs"],
        "completed_pairs": coverage["completed_pairs"],
        "refused_pairs": coverage["refused_pairs"],
        "postdispatch_failures": coverage["postdispatch_failures"],
        "matched_selected_calls": coverage["matched_selected_calls"],
        "matched_completed_pairs": coverage["matched_completed_pairs"],
        "call_matching_population": coverage["call_matching_population"],
        "pair_matching_population": coverage["pair_matching_population"],
        "combined_selected_population": coverage["combined_selected_population"],
        "unmatched_observations": unmatched_observations,
        "unmatched_count": len(unmatched_observations),
        "missing_canonical_call_records": coverage["missing_canonical_records"],
        "missing_cooperative_call_records": coverage["missing_cooperative_records"],
        "participation_coverage": coverage["participation_coverage"],
        "prefill_matching_coverage": prefill_matching_coverage,
        "pair_coverage": pair_coverage,
        "call_coverage": call_coverage,
        "canonical_coverage": coverage["canonical_coverage"],
        "cooperative_coverage": coverage["cooperative_coverage"],
        "combined_coverage": coverage["combined_coverage"],
        "combined_coverage_upper_bound": coverage["combined_coverage_upper_bound"],
        "combined_coverage_indeterminate": coverage["combined_coverage_indeterminate"],
        "diagnostic_reconciliation": {
            "independently_reconciled": coverage["diagnostic_reconciliation_holds"],
            "source": "C32 request/call records compared with C31 diagnostic counters",
            "checks": ["structural candidate count", "selected sample count",
                       "attempt count", "completed count", "refused count",
                       "postdispatch failure count"],
            "observed_counts": coverage["diagnostic_observed"],
            "expected_counts": {
                "structural_candidates":
                    b1["diagnostics"]["pair_selection"]["structural_candidates"],
                "selected_samples":
                    b1["diagnostics"]["pair_selection"]["selected_samples"],
                "attempts": b1["diagnostics"]["attempts"],
                "completions": b1["diagnostics"]["completed_pairs"],
                "refusals": b1["diagnostics"]["refused"],
                "postdispatch_failures": b1["diagnostics"]["postdispatch_failures"],
            },
            "c32_call_records_present": len(all_cooperative_calls),
            "c32_call_records_expected":
                coverage["expected_cooperative_call_records"],
            "c32_call_records_measured": len(cooperative_calls),
            "canonical_call_records_present": len(all_canonical_calls),
            "canonical_call_records_expected":
                coverage["expected_canonical_call_records"],
            "measured_population": {
                "structural_candidates": coverage["cooperative_structural_candidates"],
                "selected_samples": coverage["selected_calls"],
                "attempts": coverage["attempted_pairs"],
                "completions": coverage["completed_pairs"],
                "refusals": coverage["refused_pairs"],
                "postdispatch_failures": coverage["postdispatch_failures"],
            },
        },
    }
    prefill_ratio = (
        sum(x["cooperative_wall_ns"] for x in prefill_rows if x["matched"]) /
        sum(x["canonical_wall_ns"] for x in prefill_rows if x["matched"])
    ) if any(x["matched"] for x in prefill_rows) else None
    native_sums = {
        arm: sum(x["prefill_s"] for rep in arms[arm]["native_prefill"] for x in rep)
        for arm in ("A0", "A1", "B0", "B1")
    }
    native_moe_sums = {
        arm: sum(x["prefill_moe_s"] for rep in arms[arm]["native_moe_prefill"] for x in rep)
        for arm in ("A0", "A1", "B0", "B1")
    }
    client_wall_sums = {
        arm: sum(x["client_wall_s"] for rep in arms[arm]["native_prefill"] for x in rep)
        for arm in ("A0", "A1", "B0", "B1")
    }
    matched_pair_wall = sum(
        _span(a_calls[key], "pair_wall", True)[1] -
        _span(a_calls[key], "pair_wall", True)[0]
        for key in coverage["matching_pair_keys"]
    )
    matched_routed_rows = sum(
        a_calls[key]["pair_rows"] for key in coverage["matching_pair_keys"])
    all_measured_calls = [
        r for r in a1["observer"]["calls"] if r["request_id"] in measured_ids
    ]
    routed_row_denominator = (
        sum(r["routed_rows"] for r in all_measured_calls)
        if coverage["diagnostic_reconciliation_holds"] else None)
    nonempty_group_denominator = (
        sum(r["nonempty_groups"] for r in all_measured_calls)
        if coverage["diagnostic_reconciliation_holds"] else None)
    canonical_call_wall = sum(x["canonical_wall_ns"] for x in call_rows)
    canonical_prefill_wall = sum(
        x["canonical_wall_ns"] for x in prefill_rows if x["matched"])
    selected_call_denominator = sum(
        p["grouped_calls"] for p in a1["observer"]["prefills"]
        if p["request_id"] in measured_ids
    )
    selected_call_coverage = (
        len(call_rows) / selected_call_denominator
        if selected_call_denominator and
        len(prefill_by_arm["A1"]) == len(measured_ids) and
        coverage["diagnostic_reconciliation_holds"] else None)
    selection_spans = {
        arm: (
            sum(_span(x, "selection")[1] - _span(x, "selection")[0]
                for x in arms[arm]["observer"]["calls"]
                if x["request_id"] in measured_ids)
            if coverage["diagnostic_reconciliation_holds"] else None)
        for arm in ("A1", "B1")
    }
    pair_request_blocks = _request_blocks(pair_rows)
    call_request_blocks = _request_blocks(call_rows)
    prefill_request_blocks = [x for x in prefill_rows if x["matched"]]
    pair_reduction = 1.0 - pair_ratio if pair_ratio is not None else None
    call_reduction = 1.0 - call_ratio if call_ratio is not None else None
    prefill_reduction = 1.0 - prefill_ratio if prefill_ratio is not None else None
    pair_interval = _conditional_block_interval(pair_request_blocks)
    call_interval = _conditional_block_interval(call_request_blocks)
    prefill_interval = _conditional_block_interval(prefill_request_blocks)
    economic = _economic_verdicts(
        pair_reduction, call_reduction, call_interval,
        prefill_reduction, prefill_interval,
        pair_coverage, call_coverage, prefill_matching_coverage,
        [native_sums["A1"] / native_sums["A0"] - 1.0,
         native_sums["B1"] / native_sums["B0"] - 1.0],
        _policy_contrast_sign(native_sums["B0"], native_sums["A0"]),
        _policy_contrast_sign(native_sums["B1"], native_sums["A1"]),
        coverage["diagnostic_reconciliation_holds"],
        combined_coverage=coverage["combined_coverage"])
    result = {
        "schema": 1,
        "status": "bounded_screening_only",
        "launch_order": list(ORDER),
        "launch_pair_contrasts": launch_pair_contrasts,
        "observer_overhead": {
            "native_prefill_sums_s": native_sums,
            "native_moe_prefill_sums_s": native_moe_sums,
            "canonical_on_minus_off_s": native_sums["A1"] - native_sums["A0"],
            "cooperative_on_minus_off_s": native_sums["B1"] - native_sums["B0"],
            "canonical_moe_on_minus_off_s":
                native_moe_sums["A1"] - native_moe_sums["A0"],
            "cooperative_moe_on_minus_off_s":
                native_moe_sums["B1"] - native_moe_sums["B0"],
            "canonical_prefill_on_off_relative_shift":
                native_sums["A1"] / native_sums["A0"] - 1.0,
            "cooperative_prefill_on_off_relative_shift":
                native_sums["B1"] / native_sums["B0"] - 1.0,
            "canonical_moe_on_off_relative_shift":
                native_moe_sums["A1"] / native_moe_sums["A0"] - 1.0,
            "cooperative_moe_on_off_relative_shift":
                native_moe_sums["B1"] / native_moe_sums["B0"] - 1.0,
            "client_request_wall_sums_s": client_wall_sums,
            "canonical_client_wall_on_minus_off_s":
                client_wall_sums["A1"] - client_wall_sums["A0"],
            "cooperative_client_wall_on_minus_off_s":
                client_wall_sums["B1"] - client_wall_sums["B0"],
            "observed_selection_spans_ns": selection_spans,
            "whole_prefill_hurdle_comparable_shift": any(
                abs(native_sums[on] / native_sums[off] - 1.0) >= 0.01
                for off, on in (("A0", "A1"), ("B0", "B1"))),
            "note": "Observer on/off is a separate-server single-launch contrast for each policy; shifts combine observer and launch variability, are not subtracted, and no runtime switching or cache reset occurs.",
        },
        "pair_level": {"matched_completed_pairs": pair_rows, "count": len(pair_rows),
                       "request_blocks": pair_request_blocks,
                       "cooperative_to_canonical_wall_ratio": pair_ratio,
                       "reduction_fraction": pair_reduction,
                       "conditional_block_interval": pair_interval},
        "selected_call_level": {"matched_selected_calls": call_rows, "count": len(call_rows),
                                "request_blocks": call_request_blocks,
                                "cooperative_to_canonical_wall_ratio": call_ratio,
                                "reduction_fraction": call_reduction,
                                "conditional_block_interval": call_interval},
        "whole_prefill_level": {"matched_request_blocks": prefill_rows,
                                "count": sum(x["matched"] for x in prefill_rows),
                                "matching_coverage": prefill_matching_coverage,
                                "cooperative_to_canonical_wall_ratio": prefill_ratio,
                                "reduction_fraction": prefill_reduction,
                                "conditional_block_interval": prefill_interval,
                                "native_launch_pair_contrasts": {
                                    arm: values["native_prefill"]
                                    for arm, values in launch_pair_contrasts.items()}},
        "coverage": coverage_report,
        "mismatches": mismatches,
        "matching_note": "Mismatches remain explicit and are excluded from matched-cost ratios.",
        "cost_coverage": {
            "definition": "Direct elapsed-time shares, not FLOP or generalized computational-cost coverage.",
            "selected_call_fraction_of_prefill_grouped_calls": selected_call_coverage,
            "matched_pair_routed_row_occurrences": matched_routed_rows,
            "measured_prefill_routed_row_denominator": routed_row_denominator,
            "matched_routed_row_fraction": (
                matched_routed_rows / routed_row_denominator
                if routed_row_denominator else None
            ),
            "matched_pair_group_count_fraction": (
                2 * len(pair_rows) / nonempty_group_denominator
                if nonempty_group_denominator else None
            ),
            "matched_refusals": sum(
                1 for r in call_rows if r.get("cooperative_outcome") == "refused"),
            "matched_canonical_pair_wall_ns": matched_pair_wall,
            "matched_canonical_call_wall_ns": canonical_call_wall,
            "canonical_pair_elapsed_time_fraction_of_selected_calls": (
                matched_pair_wall / canonical_call_wall if canonical_call_wall else None
            ),
            "canonical_pair_elapsed_time_fraction_of_matched_prefills": (
                matched_pair_wall / canonical_prefill_wall if canonical_prefill_wall else None
            ),
        },
        "inference_limit": "Requests and grouped calls are nested observations conditional on these four launches, not independent launch replications.",
        "criteria": {
            "selected_call_reduction_minimum": 0.05,
            "whole_prefill_reduction_minimum": 0.01,
            "pair_local_win": (
                pair_reduction > 0 if pair_reduction is not None else None),
            "selected_call_point_estimate_meets_hurdle":
                economic["selected_call_point_estimate_meets_hurdle"],
            "selected_call_threshold_met_conditionally":
                economic["selected_call_conservative_hurdle_met"],
            "whole_prefill_point_estimate_meets_hurdle":
                economic["whole_prefill_point_estimate_meets_hurdle"],
            "whole_prefill_threshold_met_conditionally":
                economic["whole_prefill_conservative_hurdle_met"],
            "matching_coverage_sufficient":
                economic["matching_sufficiency"] == "sufficient",
            "participation_coverage": coverage["participation_coverage"],
            "prefill_matching_coverage": prefill_matching_coverage,
            "pair_coverage": pair_coverage,
            "call_coverage": call_coverage,
            "matching_coverage": {
                "pair": pair_coverage,
                "selected_call": call_coverage,
                "whole_prefill": prefill_matching_coverage,
            },
            "eligible_pair_count": coverage["completed_pairs"],
            "eligible_call_count": coverage["selected_calls"],
            "matched_pair_count": len(pair_rows),
            "matched_call_count": len(call_rows),
            "local_economic_verdict": economic["whole_prefill_economics"],
            "instrumentation_note": "B0 and B1 retain C31 diagnostics; policy comparison includes their cost, and B0 is not described as entirely instrumentation-free.",
            "thresholds_provisional": True
        },
        "contrasts": {
            "a1_vs_a0_canonical_observer_shift": (
                native_sums["A1"] / native_sums["A0"] - 1.0
                if native_sums["A0"] else None),
            "b1_vs_b0_cooperative_observer_shift": (
                native_sums["B1"] / native_sums["B0"] - 1.0
                if native_sums["B0"] else None),
            "b0_vs_a0_observer_off_policy_contrast": (
                native_sums["B0"] / native_sums["A0"] - 1.0
                if native_sums["A0"] else None),
            "b1_vs_a1_observer_on_policy_contrast": (
                native_sums["B1"] / native_sums["A1"] - 1.0
                if native_sums["A1"] else None),
        },
        "verdicts": {
            "pair_economic_verdict": economic["pair_economics"],
            "selected_call_economic_verdict": economic["selected_call_economics"],
            "whole_prefill_economic_verdict": economic["whole_prefill_economics"],
            "observer_interference_verdict": economic["observer_interference"],
            "observer_on_off_consistency_verdict":
                economic["observer_on_off_consistency"],
            "insufficient_matching_verdict": economic["matching_sufficiency"],
            "overall_bounded_screening_outcome": economic["overall_screening"],
        },
    }
    write_new(campaign / "analysis.json", result)
    write_new(campaign / "analysis.sha256.json",
              {"sha256": sha(campaign / "analysis.json")})
    return result


def _verify_engine_identity():
    require(ENGINE.is_file() and os.access(ENGINE, os.X_OK),
            "experimental executable is not built")
    require(sha(ENGINE) == EXPECTED_ENGINE_SHA256,
            "experimental executable identity mismatch: expected qualified digest")


def _snapshot_cache():
    cache = MODEL / ".promptcache"
    return {str(p.relative_to(cache)): sha(p) for p in cache.rglob("*") if p.is_file()}


def _read_engine_pid(lifecycle_path):
    try:
        for line in lifecycle_path.read_text().splitlines():
            event = json.loads(line)
            if event.get("event") == "started" and event.get("pid"):
                return event["pid"]
    except Exception:
        return None
    return None


def _collect_resources():
    usage = resource.getrusage(resource.RUSAGE_SELF)
    rss = usage.ru_maxrss if sys.platform == "darwin" else usage.ru_maxrss * 1024
    return {
        "rss_bytes": rss,
        "utime": usage.ru_utime,
        "stime": usage.ru_stime,
        "time": time.time(),
    }


def _process_rss_bytes(pid):
    try:
        out = subprocess.check_output(["ps", "-o", "rss=", "-p", str(pid)],
                                      text=True, stderr=subprocess.STDOUT).strip()
        return int(out) * 1024 if out else None
    except Exception:
        return None


def _host_memory_pressure():
    """Bounded host-memory observation; shared-memory accounting limitations disclosed."""
    try:
        total = int(subprocess.check_output(["sysctl", "-n", "hw.memsize"], text=True).strip())
    except Exception:
        total = None
    used = None
    try:
        out = subprocess.check_output(["vm_stat"], text=True)
        pages = {}
        for line in out.splitlines():
            if ":" in line:
                key, _, rest = line.partition(":")
                num = "".join(ch for ch in rest if ch.isdigit())
                if num:
                    pages[key.strip()] = int(num)
        page_size = 4096
        try:
            page_size = int(subprocess.check_output(["sysctl", "-n", "hw.pagesize"], text=True).strip())
        except Exception:
            pass
        active = pages.get("Pages active", 0) + pages.get("Pages wired down", 0)
        used = active * page_size
    except Exception:
        used = None
    swap_used = None
    try:
        out = subprocess.check_output(["sysctl", "-n", "vm.swapusage"], text=True)
        for token in out.split():
            if token.endswith("M") or token.endswith("G"):
                try:
                    swap_used = int(token[:-1]) * (1024 * 1024 if token.endswith("M") else 1024 * 1024 * 1024)
                except ValueError:
                    pass
    except Exception:
        swap_used = None
    return {"total_bytes": total, "used_bytes": used, "swap_used_bytes": swap_used,
            "shared_memory_accounting": "approximate; shared pages attributed to active/wired pages, not per-process"}


class _ResourceWatchdog:
    """Live supervision of owned subprocesses during execute()."""

    def __init__(self, limit_bytes, poll=0.2, host_pressure_limit=None,
                 aggregate_limit=None, injectable_measurements=None):
        self.limit = limit_bytes
        self.poll = poll
        self.host_pressure_limit = host_pressure_limit
        self.aggregate_limit = aggregate_limit
        self.injectable_measurements = injectable_measurements or {}
        self.stop_event = threading.Event()
        self.stop_reason = None
        self.pids = []
        self.thread = threading.Thread(target=self._run, daemon=True)

    def _rss(self, pid):
        if pid in self.injectable_measurements:
            return self.injectable_measurements[pid]
        return _process_rss_bytes(pid)

    def _run(self):
        while not self.stop_event.is_set():
            total = 0
            for pid in list(self.pids):
                rss = self._rss(pid)
                if rss is not None and rss >= self.limit:
                    self.stop_reason = "owned process %s RSS %d exceeds limit %d" % (pid, rss, self.limit)
                    self.stop_event.set()
                    return
                if rss is not None:
                    total += rss
            if self.aggregate_limit is not None and total >= self.aggregate_limit:
                self.stop_reason = "aggregate owned-process RSS %d exceeds limit %d" % (total, self.aggregate_limit)
                self.stop_event.set()
                return
            if self.host_pressure_limit is not None:
                pressure = _host_memory_pressure()
                if pressure["total_bytes"] and pressure["used_bytes"] and                    pressure["used_bytes"] / pressure["total_bytes"] >= self.host_pressure_limit:
                    self.stop_reason = "host memory pressure %.2f exceeds limit %.2f" % (
                        pressure["used_bytes"] / pressure["total_bytes"], self.host_pressure_limit)
                    self.stop_event.set()
                    return
            time.sleep(self.poll)

    def start(self):
        self.thread.start()

    def stop(self):
        self.stop_event.set()
        self.thread.join(timeout=2)

    def check(self):
        if self.stop_reason:
            raise Refusal(self.stop_reason)


def _port_free():
    try:
        with socket.socket() as sock:
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            sock.bind(("127.0.0.1", 8001))
        return True
    except OSError:
        return False


def _git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], text=True,
                          capture_output=True, check=False)


def _limit_file_size():
    resource.setrlimit(resource.RLIMIT_FSIZE, (FILE_LIMIT, FILE_LIMIT))


def real_spec(arm, campaign_must_be_absent=False):
    cooperative = CONFIG[arm]["cooperative"]
    observer = CONFIG[arm]["observer"]
    env = {k: os.environ[k] for k in ("HOME", "PATH", "TMPDIR", "LANG", "LC_ALL")
           if k in os.environ}
    switches = {
        "COLI_C31_DRY": "1" if cooperative else "0",
        "COLI_C31_ACQUIRE": "1" if cooperative else "0",
        "COLI_C31_DIAG": "1" if cooperative else "0",
        "COLI_C32_ECON_OBS": "1" if observer else "0",
    }
    if cooperative:
        switches["COLI_C31_PAIR_POLICY"] = "adjacent"
    values = {
        "COLI_ENGINE": str(ENGINE), "OMP_NUM_THREADS": "6", "Q36_MTP": "0",
        "COLI_LOOKUP": "1", "COLI_LOOKUP_DRAFTS": "5", "COLI_SPEC_GATE": "1",
        "COLI_PROMPT_CACHE": "0", "COLI_KV_SLOTS": "1", "COLI_TIMERS": "0",
        "PYTHONPATH": str(ROOT),
    }
    key = secrets.token_urlsafe(32)
    env.update(values)
    env.update(switches)
    env.update(COLI_API_KEY=key, COLIBRI_API_KEY=key)

    def preflight():
        require(campaign_must_be_absent is False or not CAMPAIGN.exists(),
                "C32-01B live campaign already exists; preflight will not alter it")
        require(_git("branch", "--show-current").stdout.strip() ==
                "exp/c31-01-cooperative-prefill", "wrong branch")
        require(not _git("status", "--porcelain", "--untracked-files=no").stdout.strip(),
                "tracked worktree changes")
        for ref, digest in PROTECTED.items():
            require(_git("rev-parse", ref).stdout.strip() == digest,
                    "protected ref changed: " + ref)
        ancestor = _git("merge-base", "--is-ancestor", BASELINE, "HEAD")
        require(ancestor.returncode == 0, "authorized baseline is not an ancestor")
        source = _git("rev-parse", "HEAD:c/qwen36.c").stdout.strip()
        require(source and _git("hash-object", "c/qwen36.c").stdout.strip() == source,
                "engine source differs from committed implementation")
        _verify_engine_identity()
        require(_port_free(), "server port 8001 is occupied")
        require(not (Path(tempfile.gettempdir()) / "coli-serve-8001.pid").exists() and
                not (Path(tempfile.gettempdir()) / "coli-serve-8001.stop").exists(),
                "existing gateway lifecycle marker")
        for path, digest in ((CLIENT, prior.CLIENT_HASH), (WORKLOAD, prior.WORKLOAD_HASH),
                             (CANONICAL_MANIFEST, prior.CANONICAL_MANIFEST_HASH)):
            require(path.is_file() and sha(path) == digest, "pinned identity mismatch: " + str(path))
        meta = MODEL / "gguf.json"
        require(meta.is_file(), "model identity metadata missing")
        gguf = Path(json.loads(meta.read_text())["gguf"])
        require(sha(gguf) == prior.GGUF_HASH, "model weight identity mismatch")
        require(ENGINE.stat().st_size <= 4 * 1024 * 1024 * 1024,
                "experimental executable exceeds bounded artifact size")
        model_files = {str(p.relative_to(MODEL)): sha(p) for p in MODEL.iterdir() if p.is_file()}
        stable = {
            "baseline": BASELINE,
            "source_blob": source,
            "engine_sha256": sha(ENGINE),
            "client_sha256": sha(CLIENT),
            "workload_sha256": sha(WORKLOAD),
            "gguf_sha256": sha(gguf),
            "gguf_metadata_sha256": sha(meta),
            "canonical_manifest_sha256": sha(CANONICAL_MANIFEST),
            "canonical_output_identity": prior.canonical_identities(),
            "model_files": model_files,
            "prompt_cache_files": _snapshot_cache(),
            "configuration": values,
            "request_identities": prior.EXPECTED,
            "repetitions": REPETITIONS,
            "launch_order": list(ORDER),
            "reference_runner_sha256": sha(REFERENCE),
            "gateway_entry_sha256": sha(REFERENCE.with_name("gateway_entry.py")),
            "c32_runner_sha256": sha(Path(__file__)),
        }
        return {"stable": stable, "arm": arm, "switches": switches,
                "runner_sha256": sha(Path(__file__))}

    def ready(proc, attempt):
        try:
            p = subprocess.run(
                ["/usr/sbin/lsof", "-a", "-p", str(proc.pid), "-iTCP:8001",
                 "-sTCP:LISTEN", "-t"], capture_output=True, text=True, timeout=3)
            if p.returncode != 0 or p.stdout.strip() != str(proc.pid):
                return False
            with urllib.request.urlopen(urllib.request.Request(
                    "http://127.0.0.1:8001/health",
                    headers={"Authorization": "Bearer " + key}), timeout=2) as response:
                return response.status == 200
        except (OSError, subprocess.TimeoutExpired):
            return False

    def restored():
        return (_port_free() and
                not (Path(tempfile.gettempdir()) / "coli-serve-8001.pid").exists() and
                not (Path(tempfile.gettempdir()) / "coli-serve-8001.stop").exists())

    return {
        "gateway": [PYTHON, str(REFERENCE.with_name("gateway_entry.py")), "serve",
                    "--model", str(MODEL), "--host", "127.0.0.1", "--port", "8001",
                    "--ctx", "80000"],
        "client": [PYTHON, str(CLIENT), "--base-url", "http://127.0.0.1:8001",
                   "--model", "qwen3.6-colibri", "--order", "pattern,natural"],
        "env": env, "switches": switches, "cwd": ROOT, "preflight": preflight,
        "ready": ready, "restored": restored, "postflight": lambda ident:
            _snapshot_cache() == ident["stable"]["prompt_cache_files"] and
            {str(p.relative_to(MODEL)): sha(p) for p in MODEL.iterdir() if p.is_file()} ==
            ident["stable"]["model_files"],
        "window": WINDOW_SECONDS, "max_launch_seconds": 720,
        "shutdown": SHUTDOWN_SECONDS,
        "cooldown": COOLDOWN_SECONDS, "ready_timeout": READY_SECONDS,
        "workload_hash": prior.WORKLOAD_HASH,
        "validate_manifest": prior.manifest,
        "native_prefill": prior.native_prefill_timing,
        "limit_file_size": _limit_file_size,
    }


def _file_inventory(attempt):
    files = [p for p in attempt.rglob("*") if p.is_file() and p.name != "SHA256SUMS"]
    require(len(files) <= MAX_ATTEMPT_FILES, "attempt file-count limit exceeded")
    require(sum(p.stat().st_size for p in files) <= TOTAL_ATTEMPT_LIMIT and
            all(p.stat().st_size <= FILE_LIMIT for p in files),
            "attempt output-size limit exceeded")


def _run_client(spec, attempt, rep, env, deadline):
    raw = attempt / "raw" / ("repetition-%02d" % rep)
    raw.mkdir(mode=0o700)
    log_path = attempt / ("client-%02d.log" % rep)
    command = spec["client"] + ["--out-dir", str(raw)]
    proc = None
    rc = None
    try:
        with log_path.open("xb") as out:
            proc = subprocess.Popen(command, cwd=spec["cwd"], env=env, stdout=out,
                                    stderr=subprocess.STDOUT,
                                    preexec_fn=spec["limit_file_size"])
            remaining = max(0, deadline - time.time() - spec["shutdown"])
            rc = proc.wait(timeout=remaining)
    finally:
        if proc is not None and proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=min(5, spec["shutdown"]))
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(timeout=5)
        if proc is not None:
            write_new(attempt / ("client-process-%02d.json" % rep),
                      {"pid": proc.pid, "exit": proc.returncode})
    require(rc == 0, "client repetition %d failed with exit %s" % (rep, rc))
    entries = spec["validate_manifest"](raw, spec["workload_hash"])
    timing = spec["native_prefill"](entries)
    return entries, timing, {"pid": proc.pid, "exit": rc}


def _native_moe_prefill_timing(entries):
    observed = []
    for entry in entries:
        timings = entry.get("timings")
        value = timings.get("prefill_moe_s") if isinstance(timings, dict) else None
        require(type(value) in (int, float) and math.isfinite(value) and value > 0,
                "invalid native MoE-prefill timing")
        observed.append({"artifact_id": entry["artifact_id"], "prefill_moe_s": value})
    return observed


def _stop_owned(proc, seconds):
    if proc is None:
        return None
    if proc.poll() is None:
        proc.terminate()
        try:
            return proc.wait(timeout=seconds)
        except subprocess.TimeoutExpired:
            proc.kill()
            try:
                return proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                return None
    return proc.returncode


def execute(campaign, arm, spec, mode="real"):
    require(mode in ("real", "fixture"), "unsupported campaign mode")
    with locked(campaign):
        expected, tail = state(campaign)
        require(expected == arm, "wrong launch; expected " + str(expected))
        if tail:
            require(time.time() - tail[-1]["time"] >= spec["cooldown"],
                    "supervised launch cooldown has not elapsed")
        header = json.loads((campaign / "ledger.jsonl").read_text().splitlines()[0])
        deadline = header["started_at"] + spec["window"]
        launches_left = len(ORDER) - len(tail) // 2
        required = (launches_left * spec["max_launch_seconds"] +
                    max(0, launches_left - 1) * spec["cooldown"] + spec["shutdown"])
        require(deadline - time.time() >= required,
                "insufficient remaining window for all reserved launch slots")
        launch_deadline = min(deadline, time.time() + spec["max_launch_seconds"])
        identity = spec["preflight"]()
        if mode == "real":
            require(identity["stable"].get("engine_sha256") == EXPECTED_ENGINE_SHA256,
                    "engine identity mismatch at reservation boundary")
        require(identity["stable"] == header["identity"]["stable"],
                "pinned identity differs from initialized campaign")
        if tail:
            first = json.loads((campaign / ORDER[0] / "identity.json").read_text())
            require(identity["stable"] == first["stable"],
                    "pinned identity changed between launch conditions")
        attempt = campaign / arm
        attempt.mkdir(mode=0o700)
        (attempt / "raw").mkdir()
        resources_pre = _collect_resources()
        write_new(attempt / "resources_pre.json", resources_pre)
        require(resources_pre["rss_bytes"] < 16 * 1024 * 1024 * 1024, "preflight memory pressure limit exceeded")
        write_new(attempt / "identity.json", identity)
        write_new(attempt / "commands.json", {
            "gateway": spec["gateway"], "client": spec["client"],
            "repetitions": REPETITIONS, "launch_arm": arm,
            "switches": spec["switches"],
            "campaign_deadline_seconds": spec["window"],
            "launch_deadline_seconds": spec["max_launch_seconds"],
        })
        append(campaign, {"event": "reserve", "arm": arm, "time": time.time(),
                          "identity_sha": sha(attempt / "identity.json")})
        env = dict(spec["env"], C31_BENCH_LIFECYCLE=str(attempt / "engine_lifecycle.jsonl"))
        gateway = None
        watchdog = _ResourceWatchdog(
            spec.get("watchdog_limit_bytes", 8 * 1024 * 1024 * 1024),
            host_pressure_limit=spec.get("host_pressure_limit", 0.90),
            aggregate_limit=spec.get("aggregate_limit_bytes", 12 * 1024 * 1024 * 1024),
            injectable_measurements=spec.get("injectable_measurements"))
        outcome = {"arm": arm, "ok": False, "observer": None}
        try:
            with (attempt / "gateway.log").open("xb") as out:
                gateway = subprocess.Popen(spec["gateway"], cwd=spec["cwd"], env=env,
                                           stdout=out, stderr=subprocess.STDOUT,
                                           preexec_fn=spec["limit_file_size"])
                outcome["gateway_pid"] = gateway.pid
                watchdog.pids.append(gateway.pid)
                watchdog.start()
                write_new(attempt / "dispatch.json",
                          {"gateway_pid": gateway.pid, "time": time.time()})
                ready_until = time.monotonic() + min(launch_deadline - time.time() -
                                                      spec["shutdown"], spec["ready_timeout"])
                while True:
                    require(gateway.poll() is None, "gateway exited before readiness")
                    if spec["ready"](gateway, attempt):
                        break
                    require(time.monotonic() < ready_until, "readiness timeout")
                    time.sleep(0.1)
                repetitions, native, native_moe, client_processes = [], [], [], []
                all_entries = []
                for rep in range(1, REPETITIONS + 1):
                    entries, timing, client_process = _run_client(
                        spec, attempt, rep, env, launch_deadline)
                    if client_process.get("pid"):
                        watchdog.pids.append(client_process["pid"])
                    watchdog.check()
                    repetitions.append(entries)
                    native.append(timing["requests"])
                    native_moe.append(_native_moe_prefill_timing(entries))
                    all_entries.extend(entries)
                    client_processes.append(client_process)
                    require(gateway.poll() is None, "gateway exited during client run")
                engine_pid = _read_engine_pid(attempt / "engine_lifecycle.jsonl")
                if engine_pid and engine_pid not in watchdog.pids:
                    watchdog.pids.append(engine_pid)
                outcome["engine_pid_supervised"] = engine_pid
                outcome["client_processes"] = client_processes
                outcome["client_exit"] = 0 if all(p["exit"] == 0 for p in client_processes) else 1
                outcome["gateway_exit"] = _stop_owned(gateway, spec["shutdown"])
                require(outcome["gateway_exit"] == 0, "gateway shutdown not verified")
            require(spec["restored"](), "service restoration not verified")
            lifecycle = prior.engine_outcome(attempt / "engine_lifecycle.jsonl")
            outcome["engine_exit"] = lifecycle["exit"]
            outcome["engine_pid"] = lifecycle["pid"]
            require(spec["postflight"](identity), "model/cache state changed")
            if CONFIG[arm]["cooperative"]:
                diag = prior.diagnostics(attempt / "gateway.log", "B")
                outcome["diagnostics"] = diag["diagnostics"]
                outcomes = [r for r in _json_events(attempt / "gateway.log")[0]]
                if CONFIG[arm]["observer"]:
                    observed = observer_records(attempt / "gateway.log", True, arm)
                    completed = sum(r["outcome"] == "completed" for r in observed["calls"])
                    refused = sum(r["outcome"] == "refused" for r in observed["calls"])
                    require(completed == diag["diagnostics"]["completed_pairs"] and
                        refused == diag["diagnostics"]["refused"] and
                        completed + refused == diag["diagnostics"]["attempts"] and
                        sum(r["candidate_count"] for r in observed["calls"]) ==
                        diag["diagnostics"]["pair_selection"]["structural_candidates"],
                            "C31/C32 cooperative accounting mismatch")
                else:
                    observed = observer_records(attempt / "gateway.log", False, arm)
                outcome["c31_event_count"] = len(outcomes)
            else:
                require(not any('"c31_summary"' in x for x in
                                (attempt / "gateway.log").read_text(errors="replace").splitlines()),
                        "canonical launch emitted C31 diagnostic summary")
                observed = observer_records(attempt / "gateway.log",
                                             CONFIG[arm]["observer"], arm)
                outcome["diagnostics"] = None
            outcome["observer"] = observed
            write_new(attempt / "observer.json", observed)
            request_map = [
                {"request_id": 1, "probe": True, "repetition": 1},
                *[{"request_id": i + 2, "probe": False, "repetition": 1,
                   "artifact_id": entry["artifact_id"]}
                  for i, entry in enumerate(repetitions[0])],
                {"request_id": 7, "probe": True, "repetition": 2},
                *[{"request_id": i + 8, "probe": False, "repetition": 2,
                   "artifact_id": entry["artifact_id"]}
                  for i, entry in enumerate(repetitions[1])],
            ]
            require(len(request_map) == 12 and
                    [x["artifact_id"] for x in request_map if not x["probe"]] ==
                    prior.EXPECTED * REPETITIONS,
                    "request/repetition identity mismatch")
            if CONFIG[arm]["observer"]:
                require({p["request_id"] for p in observed["prefills"]} ==
                        {x["request_id"] for x in request_map},
                        "observer request IDs do not match request map")
            write_new(attempt / "request_map.json", request_map)
            resources_post = _collect_resources()
            write_new(attempt / "resources_post.json", resources_post)
            outcome["resources"] = {"pre": resources_pre, "post": resources_post}
            outcome["native_prefill"] = native
            outcome["native_moe_prefill"] = native_moe
            outcome["outputs_identical_to_canonical"] = True
            outcome["performance_qualification"] = False
            outcome["ok"] = True
        except (Exception, KeyboardInterrupt) as error:
            outcome["error"] = type(error).__name__ + ": " + str(error)
        finally:
            watchdog.stop()
            outcome["watchdog_stop_reason"] = watchdog.stop_reason
            if gateway is not None and gateway.poll() is None:
                outcome["gateway_exit"] = _stop_owned(gateway, spec["shutdown"])
            outcome["restored"] = bool(spec["restored"]())
            if not outcome["restored"] or outcome.get("gateway_exit") != 0 or \
                    outcome.get("engine_exit") != 0:
                outcome["ok"] = False
            write_new(attempt / "outcome.json", outcome)
            _file_inventory(attempt)
            with (attempt / "SHA256SUMS").open("x") as f:
                for path in sorted(attempt.rglob("*")):
                    if path.is_file() and path.name != "SHA256SUMS":
                        f.write(sha(path) + "  " + str(path.relative_to(attempt)) + "\n")
                f.flush()
                os.fsync(f.fileno())
            append(campaign, {"event": "finish", "arm": arm, "time": time.time(),
                              "ok": outcome["ok"], "outcome_sha": sha(attempt / "outcome.json")})
        if outcome["ok"] and arm == ORDER[-1]:
            analyze(campaign)
        return outcome


def preflight():
    identity = real_spec("A0", campaign_must_be_absent=True)["preflight"]()
    return {"preflight": "passed", "live_campaign_initialized": False,
            "launches_consumed": 0, "future_launch_budget": 4,
            "supervised_window_seconds": WINDOW_SECONDS, "identity": identity}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("preflight", "init", "run", "status", "analyze"))
    parser.add_argument("--arm", choices=ORDER)
    parser.add_argument("--owner-approved", action="store_true")
    args = parser.parse_args()
    if args.action == "preflight":
        print(json.dumps(preflight(), indent=2))
        return 0
    if args.action == "init":
        require(args.owner_approved, "explicit owner confirmation required")
        ident = real_spec("A0", campaign_must_be_absent=True)["preflight"]()
        CAMPAIGN.parent.mkdir(parents=True, exist_ok=True)
        init(CAMPAIGN, ident)
        print(json.dumps({"initialized": True, "launches_consumed": 0,
                          "future_launch_budget": 4, "identity": ident}, indent=2))
        return 0
    require(CAMPAIGN.is_dir(), "campaign is not initialized")
    if args.action == "status":
        next_arm, tail = state(CAMPAIGN)
        print(json.dumps({"next_arm": next_arm, "launches_consumed": len(tail) // 2,
                          "budget": 4}, indent=2))
        return 0
    if args.action == "analyze":
        require(state(CAMPAIGN)[0] is None, "all four launches must finish first")
        existing = CAMPAIGN / "analysis.json"
        result = json.loads(existing.read_text()) if existing.is_file() else analyze(CAMPAIGN)
        print(json.dumps(result, indent=2))
        return 0
    require(args.owner_approved, "explicit owner confirmation required for every launch")
    require(args.arm is not None, "launch arm is required")
    result = execute(CAMPAIGN, args.arm, real_spec(args.arm), "real")
    print(json.dumps(result, indent=2))
    return 0 if result["ok"] else 1


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (Refusal, OSError, ValueError, subprocess.SubprocessError) as error:
        print("REFUSED:", error)
        raise SystemExit(1)
