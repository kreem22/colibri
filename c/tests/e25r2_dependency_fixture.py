#!/usr/bin/env python3
"""E2.5R2R1 deterministic recorder-to-validator qualification fixture.

The expected inventories below are declarations of controlled fixture truth. They
are not derived from the emitted bytes. The C fixture independently reconciles
its controlled plan and exercises the accepted frozen validator.
"""
from __future__ import annotations

import ctypes
import json
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
C = HERE.parent
TASK, EDGE = 1, 2
CREATED, READY, ASSIGNED, BEGIN, COMPLETED = 1, 2, 3, 4, 6

# Independent fixture truth: (family, task_id, parent_id, state, edge_type).
PLANS = {
    "dependency": [
        (TASK, 10, 0, CREATED, 0, 41), (TASK, 10, 0, READY, 0, 41),
        (TASK, 10, 0, ASSIGNED, 0, 41), (TASK, 10, 0, BEGIN, 0, 41),
        (TASK, 10, 0, COMPLETED, 0, 41), (TASK, 20, 0, CREATED, 0, 42),
        (TASK, 20, 0, READY, 0, 42), (TASK, 20, 0, ASSIGNED, 0, 42),
        (TASK, 20, 0, BEGIN, 0, 42), (TASK, 20, 0, COMPLETED, 0, 42),
        (EDGE, 0, 0, 0, 1, 0), (TASK, 30, 0, CREATED, 0, 0),
        (TASK, 30, 0, READY, 0, 0), (TASK, 30, 0, ASSIGNED, 0, 0),
        (TASK, 30, 0, BEGIN, 0, 0), (TASK, 40, 0, CREATED, 0, 0),
        (TASK, 40, 0, READY, 0, 0),
    ],
    "shared_parent": [
        (TASK, 100, 0, CREATED, 0, 0), (TASK, 110, 100, CREATED, 0, 0),
        (TASK, 110, 100, READY, 0, 0), (TASK, 120, 100, CREATED, 0, 0),
        (TASK, 120, 100, READY, 0, 0),
    ],
    "temporal": [
        (TASK, 210, 0, CREATED, 0, 0), (TASK, 210, 0, READY, 0, 0),
        (TASK, 210, 0, COMPLETED, 0, 0), (TASK, 220, 0, CREATED, 0, 0),
        (TASK, 220, 0, READY, 0, 0), (TASK, 220, 0, COMPLETED, 0, 0),
    ],
    "ready_pair": [
        (TASK, 310, 0, CREATED, 0, 0), (TASK, 310, 0, READY, 0, 0),
        (TASK, 320, 0, CREATED, 0, 0), (TASK, 320, 0, READY, 0, 0),
    ],
    "assigned_while_ready": [
        (TASK, 410, 0, CREATED, 0, 0), (TASK, 410, 0, READY, 0, 0),
        (TASK, 420, 0, CREATED, 0, 0), (TASK, 420, 0, READY, 0, 0),
        (TASK, 410, 0, ASSIGNED, 0, 0), (TASK, 410, 0, BEGIN, 0, 0),
    ],
    "created_without_ready": [(TASK, 510, 0, CREATED, 0, 0)],
    "assignment_without_ready": [
        (TASK, 610, 0, CREATED, 0, 0), (TASK, 610, 0, ASSIGNED, 0, 0),
    ],
    "missing_edge": [
        (TASK, 10, 0, CREATED, 0, 41), (TASK, 10, 0, READY, 0, 41),
        (TASK, 10, 0, ASSIGNED, 0, 41), (TASK, 10, 0, BEGIN, 0, 41),
        (TASK, 10, 0, COMPLETED, 0, 41), (TASK, 20, 0, CREATED, 0, 42),
        (TASK, 20, 0, READY, 0, 42), (TASK, 20, 0, ASSIGNED, 0, 42),
        (TASK, 20, 0, BEGIN, 0, 42), (TASK, 20, 0, COMPLETED, 0, 42),
    ],
}

class Header(ctypes.Structure):
    _fields_ = [("schema_version", ctypes.c_uint32), ("event_family", ctypes.c_uint32),
                ("event_size", ctypes.c_uint32), ("timestamp_ns", ctypes.c_uint64),
                ("clock_domain", ctypes.c_uint8), ("observation_grade", ctypes.c_uint8),
                ("validity_flags", ctypes.c_uint8), ("drop_epoch", ctypes.c_uint8),
                ("run_id", ctypes.c_uint8 * 16), ("request_id", ctypes.c_uint8 * 16),
                ("forward_id", ctypes.c_uint32), ("layer", ctypes.c_uint32),
                ("phase", ctypes.c_uint8), ("task_id", ctypes.c_uint64),
                ("parent_task_id", ctypes.c_uint64), ("producer_id", ctypes.c_uint32),
                ("producer_sequence", ctypes.c_uint32)]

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


def compile_command(sanitizers: bool = False) -> list[str]:
    out = HERE / ".e25r2-fixture"
    out.mkdir(exist_ok=True)
    binary = out / ("e25r2-recorder-san" if sanitizers else "e25r2-recorder")
    cmd = ["clang", "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(C),
           "-DC30E_CCTV_ENABLED=1"]
    if sanitizers:
        cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                "-fno-sanitize-recover=all"]
    cmd += ["-o", str(binary), str(C / "c30e_cctv_observer.c"),
            str(C / "c30e_cctv_validator.c"), str(HERE / "test_c30e_cctv_e25r2.c"),
            "-lpthread"]
    if sanitizers:
        cmd.append("-fsanitize=address,undefined")
    return cmd


def build_fixture(sanitizers: bool = False) -> Path:
    cmd = compile_command(sanitizers)
    subprocess.run(cmd, check=True, capture_output=True, text=True)
    return Path(cmd[cmd.index("-o") + 1])


def records(path: Path):
    raw = path.read_bytes()
    out = []
    stride = 512
    for offset in range(0, len(raw), stride):
        hdr = Header.from_buffer_copy(raw[offset:offset + ctypes.sizeof(Header)])
        if hdr.event_family == TASK:
            obj = Task.from_buffer_copy(raw[offset:offset + ctypes.sizeof(Task)])
        elif hdr.event_family == EDGE:
            obj = Edge.from_buffer_copy(raw[offset:offset + ctypes.sizeof(Edge)])
        else:
            raise AssertionError("unexpected event family")
        out.append((hdr, obj))
    return out


def reconcile(name: str, observed):
    """Compare observations to independently declared truth."""
    plan = PLANS[name]
    if len(observed) != len(plan):
        raise AssertionError(f"{name}: count {len(observed)} != {len(plan)}")
    states = {}
    edges = []
    producer_ids = set()
    for index, ((hdr, obj), want) in enumerate(zip(observed, plan)):
        family, task, parent, state, edge_type, work_units = want
        if hdr.event_family != family:
            raise AssertionError(f"{name}: family mismatch at {index}")
        if hdr.producer_sequence != index:
            raise AssertionError(f"{name}: sequence mismatch at {index}")
        producer_ids.add(hdr.producer_id)
        if family == TASK:
            if (hdr.task_id != task or obj.hdr.parent_task_id != parent or
                    obj.task_state != state or obj.work_units != work_units):
                raise AssertionError(f"{name}: task mismatch at {index}")
            states.setdefault(str(task), []).append(state)
        else:
            if obj.predecessor_task_id != 10 or obj.successor_task_id != 20:
                raise AssertionError(f"{name}: edge direction mismatch")
            if obj.edge_type != edge_type or obj.observed != 1:
                raise AssertionError(f"{name}: edge classification mismatch")
            if obj.source_rule != b"fixture_data_dependency":
                raise AssertionError(f"{name}: edge source mismatch")
            edges.append({"predecessor_task_id": obj.predecessor_task_id,
                          "successor_task_id": obj.successor_task_id,
                          "edge_type": "DATA", "observed": True})
    if len(producer_ids) != 1:
        raise AssertionError(f"{name}: expected one producer")
    return states, edges


def cross_task_order_valid(observed) -> bool:
    """Both named tasks must be READY before the first assignment."""
    ready_410 = ready_420 = first_assignment = None
    for index, (hdr, obj) in enumerate(observed):
        if hdr.event_family != TASK:
            continue
        if hdr.task_id == 410 and obj.task_state == READY:
            ready_410 = index
        if hdr.task_id == 420 and obj.task_state == READY:
            ready_420 = index
        if obj.task_state == ASSIGNED and first_assignment is None:
            first_assignment = index
    return (ready_410 is not None and ready_420 is not None and
            first_assignment is not None and ready_410 < first_assignment and
            ready_420 < first_assignment)


def original_incorrect_order_mutation(observed):
    """Reproduce E2.6A's corrected A03 ordering defect."""
    by_state = {}
    for record in observed:
        hdr, obj = record
        if hdr.event_family == TASK:
            by_state[(hdr.task_id, obj.task_state)] = record
    return [by_state[(410, CREATED)], by_state[(410, READY)],
            by_state[(410, ASSIGNED)], by_state[(410, BEGIN)],
            by_state[(420, CREATED)], by_state[(420, READY)]]


def run(sanitizers: bool = False) -> dict:
    binary = build_fixture(sanitizers)
    results = {}
    with tempfile.TemporaryDirectory(prefix="e25r2r1-") as td:
        for name in PLANS:
            events = Path(td) / f"{name}.bin"
            proc = subprocess.run([str(binary), name, str(events)], capture_output=True,
                                  text=True, check=False, timeout=30,
                                  env={**__import__("os").environ,
                                       "ASAN_OPTIONS": "halt_on_error=1:abort_on_error=1"})
            if proc.returncode != 0:
                raise AssertionError(f"{name}: {proc.stderr}")
            observed = records(events)
            states, edges = reconcile(name, observed)
            validator_result = json.loads(proc.stdout.strip())
            order_ok = True
            if name == "assigned_while_ready":
                order_ok = cross_task_order_valid(observed)
                if not order_ok:
                    raise AssertionError("both READY observations must precede assignment")
            results[name] = {"exit_status": proc.returncode, "states": states,
                              "edges": edges, "validator": validator_result,
                              "cross_task_order_valid": order_ok,
                              "record_count": len(states) and sum(map(len, states.values())) + len(edges)}
    return {
        "fixture_tier": "COMPONENT_LEVEL_DETERMINISTIC_RECORDER_VALIDATOR",
        "expectation_provenance": "INDEPENDENT_CONTROLLED_PLAN_AND_RECORDER_CONTRACT",
        "scenarios": results,
        "dependency_scenario": results["dependency"],
        "missing_edge_scenario": results["missing_edge"],
        "controlled_computation": {
            "producer_value": 41,
            "consumer_value": 42,
            "consumer_used_producer_result": True,
            "producer_task_id": 10,
            "consumer_task_id": 20,
            "producer_work_units_observed": 41,
            "consumer_work_units_observed": 42,
        },
        "validator_results": {
            "dependency_relationship_qualified": (
                results["dependency"]["validator"]["unqualified_dimensions"] & (1 << 3) == 0),
            "missing_edge_relationship_unqualified": (
                results["missing_edge"]["validator"]["unqualified_dimensions"] & (1 << 3) != 0),
            "corrupt_identity_or_sequence_control_failed": (
                results["dependency"]["validator"]["corrupt_control"]["detected"]),
            "assignment_without_ready_recorder_preserved": (
                results["assignment_without_ready"]["states"]["610"] == [CREATED, ASSIGNED]),
        },
        "production_evidence": False,
        "scheduler_intelligence_claimed": False,
        "production_ready_observed": False,
        "production_assigned_observed": False,
    }


if __name__ == "__main__":
    print(json.dumps(run(), indent=2, sort_keys=True))
