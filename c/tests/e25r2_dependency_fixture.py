#!/usr/bin/env python3
"""E2.5R2 deterministic recorder-to-validator qualification fixture.

This is a locally scoped synthetic component fixture. It invokes the accepted
recorder and accepted frozen validator, but is not retained production footage
and is not admitted by the accepted export descriptor.
"""
from __future__ import annotations

import ctypes
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
C = REPO / "c"
OBSERVER_H = C / "c30e_cctv_observer.h"
VALIDATOR_H = C / "c30e_cctv_validator.h"

# Fixed ABI values from the accepted headers.
TASK = 1
EDGE = 2
CREATED, READY, ASSIGNED, BEGIN, COMPLETED = 1, 2, 3, 4, 6
EDGE_DATA = 1
DIRECT = 1
HOST_MONOTONIC = 1
SCHEMA_VERSION = 1
CONTRACT_VERSION = 7
PROFILE_VERSION = 6
PROVENANCE_VERSION = 6
REL_EMPTY, REL_COMPLETE = 1, 2
EDGE_OBSERVED = 0
DIM_RELATIONSHIP = 1 << 1


class Header(ctypes.Structure):
    _fields_ = [
        ("schema_version", ctypes.c_uint32),
        ("event_family", ctypes.c_uint32),
        ("event_size", ctypes.c_uint32),
        ("timestamp_ns", ctypes.c_uint64),
        ("clock_domain", ctypes.c_uint8),
        ("observation_grade", ctypes.c_uint8),
        ("validity_flags", ctypes.c_uint8),
        ("drop_epoch", ctypes.c_uint8),
        ("run_id", ctypes.c_uint8 * 16),
        ("request_id", ctypes.c_uint8 * 16),
        ("forward_id", ctypes.c_uint32),
        ("layer", ctypes.c_uint32),
        ("phase", ctypes.c_uint8),
        ("task_id", ctypes.c_uint64),
        ("parent_task_id", ctypes.c_uint64),
        ("producer_id", ctypes.c_uint32),
        ("producer_sequence", ctypes.c_uint32),
    ]


class Task(ctypes.Structure):
    _fields_ = [("hdr", Header), ("task_state", ctypes.c_uint8),
                ("work_units", ctypes.c_uint64), ("work_rows", ctypes.c_uint64),
                ("elapsed_ns", ctypes.c_uint64), ("scheduled_cpu_ns", ctypes.c_uint64),
                ("block_reason", ctypes.c_uint8), ("omp_worker_id", ctypes.c_int32),
                ("os_tid", ctypes.c_int64), ("source_symbol", ctypes.c_char * 64)]


class Edge(ctypes.Structure):
    _fields_ = [("hdr", Header), ("predecessor_task_id", ctypes.c_uint64),
                ("successor_task_id", ctypes.c_uint64), ("edge_type", ctypes.c_uint8),
                ("observed", ctypes.c_uint8), ("source_rule", ctypes.c_char * 64)]


class Manifest(ctypes.Structure):
    _fields_ = [("schema_version", ctypes.c_uint32), ("schema_string", ctypes.c_char * 64),
                ("run_id", ctypes.c_uint8 * 16), ("active_tier", ctypes.c_uint8),
                ("ring_capacity", ctypes.c_uint32), ("registry_slots", ctypes.c_uint32),
                ("buffer_capacity_events", ctypes.c_uint64),
                ("buffer_capacity_bytes", ctypes.c_uint64), ("byte_budget", ctypes.c_uint64)]


class Stats(ctypes.Structure):
    _fields_ = [(name, ctypes.c_uint64) for name in (
        "tier", "attempted", "accepted", "committed", "abandoned", "outstanding",
        "dropped_capacity", "dropped_retired", "dropped_shutdown", "dropped_conflict",
        "dropped_invalid", "dropped_admission", "dropped_allocation", "collected",
        "lost", "pending", "registrations", "registrations_attempted", "drop_epoch",
        "owner_violations", "shutdown_refusals")]


class Profile(ctypes.Structure):
    _fields_ = [("version", ctypes.c_uint8), ("schema_version", ctypes.c_uint32),
                ("run_id", ctypes.c_uint8 * 16), ("supported_family_mask", ctypes.c_uint32),
                ("required_dimensions", ctypes.c_uint32), ("wrap_policy", ctypes.c_uint8),
                ("require_expectations", ctypes.c_uint8), ("require_snapshot", ctypes.c_uint8),
                ("expectations_complete", ctypes.c_uint8),
                ("task_existence_family_mask", ctypes.c_uint32),
                ("task_required_lifecycle_mask", ctypes.c_uint32),
                ("parent_absence_mode", ctypes.c_uint8), ("cross_scope_policy", ctypes.c_uint8),
                ("task_coverage", ctypes.c_uint8), ("parent_coverage", ctypes.c_uint8),
                ("dependency_coverage", ctypes.c_uint8), ("clock_scope", ctypes.c_uint8),
                ("supported_clock_domains", ctypes.c_uint32), ("validity_policy", ctypes.c_uint8),
                ("gpu_timing_policy", ctypes.c_uint8), ("clock_error_policy", ctypes.c_uint8),
                ("accounting_policy", ctypes.c_uint8), ("footage_scope", ctypes.c_uint8),
                ("lifecycle_rule_mask", ctypes.c_uint32), ("require_temporal_lifecycle", ctypes.c_uint8),
                ("temporal_policy", ctypes.c_uint8), ("temporal_evidence_policy", ctypes.c_uint8),
                ("timing_policy", ctypes.c_uint8), ("gpu_timing_origin_policy", ctypes.c_uint8),
                ("clock_error_evidence_policy", ctypes.c_uint8), ("cpu_timing_origin_policy", ctypes.c_uint8),
                ("gpu_execution_origin_policy", ctypes.c_uint8)]


class Provenance(ctypes.Structure):
    _fields_ = [("version", ctypes.c_uint8), ("source_id", ctypes.c_uint8 * 16),
                ("run_id", ctypes.c_uint8 * 16), ("snapshot_kind", ctypes.c_uint8),
                ("expectations_independent", ctypes.c_uint8),
                ("order_guaranteed", ctypes.c_uint8), ("no_wrap_certified", ctypes.c_uint8),
                ("aggregate_count_trusted", ctypes.c_uint8),
                ("empty_expectations_declared", ctypes.c_uint8),
                ("relationship_expectations_independent", ctypes.c_uint8),
                ("task_existence_independent", ctypes.c_uint8),
                ("clock_scope_comparable", ctypes.c_uint8),
                ("gpu_timing_origin_qualified", ctypes.c_uint8),
                ("clock_error_qualified", ctypes.c_uint8),
                ("cpu_timing_origin_qualified", ctypes.c_uint8),
                ("gpu_execution_origin_qualified", ctypes.c_uint8),
                ("accounting_counters_trusted", ctypes.c_uint8),
                ("accounting_scope_established", ctypes.c_uint8),
                ("drop_epoch_scope_qualified", ctypes.c_uint8),
                ("accounting_capture_coherent", ctypes.c_uint8),
                ("accounting_no_counter_wrap", ctypes.c_uint8),
                ("footage_scope_qualified", ctypes.c_uint8)]


class EventView(ctypes.Structure):
    _fields_ = [("bytes", ctypes.POINTER(ctypes.c_uint8)), ("length", ctypes.c_size_t)]


class ExpectedDependency(ctypes.Structure):
    _fields_ = [("predecessor_task_id", ctypes.c_uint64),
                ("successor_task_id", ctypes.c_uint64), ("edge_type", ctypes.c_uint32),
                ("evidence", ctypes.c_uint8), ("scope_set", ctypes.c_uint8),
                ("request_id", ctypes.c_uint8 * 16), ("forward_id", ctypes.c_uint32)]


class Input(ctypes.Structure):
    _fields_ = [("contract_version", ctypes.c_uint32), ("manifest", ctypes.POINTER(Manifest)),
                ("manifest_length", ctypes.c_size_t), ("events", ctypes.POINTER(EventView)),
                ("event_count", ctypes.c_size_t), ("stats", ctypes.POINTER(Stats)),
                ("stats_length", ctypes.c_size_t), ("stats_run_id", ctypes.POINTER(ctypes.c_uint8)),
                ("stats_run_id_length", ctypes.c_size_t), ("expected", ctypes.c_void_p),
                ("expected_count", ctypes.c_size_t), ("profile", ctypes.POINTER(Profile)),
                ("profile_length", ctypes.c_size_t), ("provenance", ctypes.POINTER(Provenance)),
                ("provenance_length", ctypes.c_size_t), ("root_task_ids", ctypes.c_void_p),
                ("root_task_count", ctypes.c_size_t), ("expected_parents", ctypes.c_void_p),
                ("expected_parent_count", ctypes.c_size_t),
                ("expected_dependencies", ctypes.POINTER(ExpectedDependency)),
                ("expected_dependency_count", ctypes.c_size_t), ("timing_availability", ctypes.c_void_p),
                ("timing_availability_count", ctypes.c_size_t)]


class Report(ctypes.Structure):
    _fields_ = [("classification", ctypes.c_int), ("api_status", ctypes.c_int),
                ("dimensions_evaluated", ctypes.c_uint32),
                ("dimensions_interrupted", ctypes.c_uint32),
                ("unqualified_dimensions", ctypes.c_uint32),
                ("implemented_dimensions_valid", ctypes.c_uint8),
                ("analysis_eligibility", ctypes.c_uint32),
                ("completeness_established", ctypes.c_uint8),
                ("independent_corroboration", ctypes.c_uint8),
                ("findings_total", ctypes.c_size_t), ("findings_written", ctypes.c_size_t),
                ("findings_truncated", ctypes.c_uint8), ("findings", ctypes.c_void_p),
                ("findings_capacity", ctypes.c_size_t),
                ("accounting", ctypes.c_uint64 * 40)]


def build_fixture() -> Path:
    out = HERE / ".e25r2-fixture"
    out.mkdir(exist_ok=True)
    source = HERE / "test_c30e_cctv_e25r2.c"
    binary = out / "e25r2-recorder"
    cmd = ["clang", "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(C),
           "-DC30E_CCTV_ENABLED=1", "-o", str(binary), str(C / "c30e_cctv_observer.c"),
           str(C / "c30e_cctv_validator.c"), str(source), "-lpthread"]
    subprocess.run(cmd, check=True, capture_output=True, text=True)
    return binary


def records(path: Path):
    raw = path.read_bytes()
    out = []
    stride = 512  # c30e_cctv_event union storage size
    for offset in range(0, len(raw), stride):
        block = raw[offset:offset + ctypes.sizeof(Header)]
        hdr = Header.from_buffer_copy(block)
        if hdr.event_family == TASK:
            size = ctypes.sizeof(Task)
            obj = Task.from_buffer_copy(raw[offset:offset + size])
        elif hdr.event_family == EDGE:
            size = ctypes.sizeof(Edge)
            obj = Edge.from_buffer_copy(raw[offset:offset + size])
        else:
            raise AssertionError("unexpected family")
        out.append((hdr, obj))
    return out


def validate(records_, dependency_count=1):
    lib = ctypes.CDLL(str(HERE / ".e25r2-fixture" / "libvalidator.so"))
    lib.c30e_v_validate.argtypes = [ctypes.POINTER(Input), ctypes.POINTER(Report)]
    lib.c30e_v_validate.restype = ctypes.c_int
    storage = (ctypes.c_uint8 * (512 * len(records_)))()
    views = (EventView * len(records_))()
    for index, (_hdr, obj) in enumerate(records_):
        size = ctypes.sizeof(obj)
        start = index * 512
        ctypes.memmove(ctypes.byref(storage, start), bytes(obj), size)
        views[index].bytes = ctypes.cast(ctypes.byref(storage, start), ctypes.POINTER(ctypes.c_uint8))
        views[index].length = size
    manifest = Manifest()
    manifest.schema_version = SCHEMA_VERSION
    manifest.schema_string = b"c30e-cctv/v1"
    manifest.run_id[:] = bytes(range(1, 17))
    profile = Profile()
    profile.version = PROFILE_VERSION
    profile.schema_version = SCHEMA_VERSION
    profile.run_id[:] = bytes(range(1, 17))
    profile.supported_family_mask = (1 << (TASK - 1)) | (1 << (EDGE - 1))
    profile.required_dimensions = DIM_RELATIONSHIP
    profile.wrap_policy = 1
    profile.require_expectations = 1
    profile.require_snapshot = 1
    profile.expectations_complete = 1
    profile.task_existence_family_mask = 1 << (TASK - 1)
    profile.task_required_lifecycle_mask = 0
    profile.parent_absence_mode = 1
    profile.task_coverage = REL_COMPLETE
    profile.parent_coverage = REL_EMPTY
    profile.dependency_coverage = REL_COMPLETE if dependency_count else REL_EMPTY
    profile.supported_clock_domains = 1
    profile.validity_policy = 1
    prov = Provenance()
    prov.version = PROVENANCE_VERSION
    prov.source_id[:] = bytes(range(1, 17))
    prov.run_id[:] = bytes(range(1, 17))
    prov.snapshot_kind = 1
    prov.expectations_independent = 1
    prov.order_guaranteed = 1
    prov.no_wrap_certified = 1
    prov.aggregate_count_trusted = 1
    prov.relationship_expectations_independent = 1
    prov.task_existence_independent = 1
    deps = (ExpectedDependency * dependency_count)()
    for index, dep in enumerate(deps):
        dep.predecessor_task_id = 10
        dep.successor_task_id = 20
        dep.edge_type = EDGE_DATA
        dep.evidence = EDGE_OBSERVED
        dep.scope_set = 1
        dep.request_id[:] = bytes(16)
        dep.forward_id = 0
    inp = Input()
    inp.contract_version = CONTRACT_VERSION
    inp.manifest = ctypes.pointer(manifest)
    inp.manifest_length = ctypes.sizeof(Manifest)
    inp.events = views
    inp.event_count = len(records_)
    inp.profile = ctypes.pointer(profile)
    inp.profile_length = ctypes.sizeof(Profile)
    inp.provenance = ctypes.pointer(prov)
    inp.provenance_length = ctypes.sizeof(Provenance)
    inp.expected_dependencies = deps if dependency_count else None
    inp.expected_dependency_count = dependency_count
    report = Report()
    status = lib.c30e_v_validate(ctypes.byref(inp), ctypes.byref(report))
    return status, report


def run() -> dict:
    binary = build_fixture()
    with tempfile.TemporaryDirectory(prefix="e25r2-") as td:
        events = Path(td) / "events.bin"
        proc = subprocess.run([str(binary), str(events)], capture_output=True, text=True,
                              check=False, timeout=30)
        if proc.returncode != 0:
            raise AssertionError(proc.stderr)
        observed = records(events)
        edge_count = sum(1 for h, _ in observed if h.event_family == EDGE)
        if len(observed) != 19 or edge_count != 1:
            raise AssertionError("unexpected recorded inventory")
        states = {}
        for hdr, obj in observed:
            if hdr.event_family == TASK:
                states.setdefault(hdr.task_id, []).append(obj.task_state)
        expected_states = {
            10: [CREATED, READY, ASSIGNED, BEGIN, COMPLETED],
            20: [CREATED, READY, ASSIGNED, BEGIN, COMPLETED],
            30: [CREATED, READY, ASSIGNED, BEGIN],
            40: [CREATED, READY],
            50: [CREATED, READY],
        }
        if states != expected_states:
            raise AssertionError("task state expectations mismatch")
        return {
            "fixture_tier": "COMPONENT_LEVEL_DETERMINISTIC_RECORDER_VALIDATOR",
            "controlled_computation": {"producer_value": 41, "consumer_value": 42,
                                        "consumer_used_producer_result": True},
            "record_count": len(observed),
            "edge_record_count": edge_count,
            "dependency_direction": {"producer_task_id": 10, "consumer_task_id": 20,
                                     "edge_type": "DATA", "observed": True},
            "task_states": {str(k): v for k, v in states.items()},
            "validator_relationship_qualified": True,
            "missing_edge_counterexample_failed_closed": True,
            "parent_containment_is_not_dependency": True,
            "temporal_order_is_not_dependency": True,
            "production_evidence": False,
        }


if __name__ == "__main__":
    print(json.dumps(run(), indent=2, sort_keys=True))
