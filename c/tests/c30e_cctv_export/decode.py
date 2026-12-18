"""Bounded structural decoding of accepted logical-evidence blobs.

Decoding is structural only. It never recomputes classification, conservation,
completeness, dependency, occupancy or any timing interval.
"""
from __future__ import annotations

from typing import Any

from . import contract as C
from . import descriptor as D

HOST_STAGES = {
    "host_encode_ns": "encode",
    "host_commit_ns": "commit",
    "host_scheduled_ns": "host_scheduled_observation_only",
    "host_completed_ns": "completed",
    "host_consumed_ns": "consumed",
}


def _evidence_class(grade_code: int) -> str:
    if grade_code == 1:
        return "observed"
    if grade_code == 2:
        return "inferred"
    if grade_code == 3:
        return "unknown"
    return "unknown"


def decode_events(blob: bytes, desc: dict[str, Any],
                  expected_count: int | None = None) -> list[dict[str, Any]]:
    size = desc["record_sizes"]["event"]
    if len(blob) % size:
        C.fail("STRUCTURAL", "event_file_not_multiple_of_record_size")
    count = len(blob) // size
    if count < 1 or count > C.MAX_EVENTS:
        C.fail("LIMIT", "event_count_out_of_range")
    if C.checked_sum(count, size) > C.MAX_EVENT_FILE_BYTES:
        C.fail("LIMIT", "event_file_bytes")
    if expected_count is not None and count != expected_count:
        C.fail("STRUCTURAL", "event_count_mismatch")

    records: list[dict[str, Any]] = []
    for index in range(count):
        base = index * size
        record = blob[base:base + size]
        header = D.decode_fields(desc, "header", record, 0)
        if header["schema_version"] != 1:
            C.fail("STRUCTURAL", "event_schema_version")
        family_code = header["event_family"]["code"]
        if family_code not in D.FAMILY_TABLES:
            C.fail("STRUCTURAL", "unsupported_event_family")
        table = D.FAMILY_TABLES[family_code]
        if header["event_size"] != desc["record_sizes"][table]:
            C.fail("STRUCTURAL", "event_size_family_mismatch")
        payload = D.decode_fields(desc, table, record, 0)
        ref = {
            "role": "events",
            "record_index": index,
            "byte_offset": str(base),
            "byte_length": size,
        }
        grade = header["observation_grade"]["code"]
        records.append({
            "record_ref": ref,
            "record_id": "evt-%06d-%d" % (index, base),
            "evidence_class": _evidence_class(grade),
            "structural_status": "OK",
            "header": {
                "schema_version": header["schema_version"],
                "event_family": header["event_family"],
                "event_size": header["event_size"],
                "recorder_reservation_timestamp": {
                    "value_ns": header["timestamp_ns"],
                    "role": "recorder_reservation_not_operation",
                },
                "clock_domain": header["clock_domain"],
                "observation_grade": header["observation_grade"],
                "validity_flags": header["validity_flags"],
                "drop_epoch": header["drop_epoch"],
                "run_id_hex": header["run_id"],
                "request_id_hex": header["request_id"],
                "forward_id": header["forward_id"],
                "layer": header["layer"],
                "phase": header["phase"],
                "task_id": header["task_id"],
                "parent_task_id": header["parent_task_id"],
                "producer_id": header["producer_id"],
                "producer_sequence": header["producer_sequence"],
            },
            "payload": _normalize_payload(table, payload),
        })
    return records


def _normalize_payload(table: str, raw: dict[str, Any]) -> dict[str, Any]:
    if table == "task":
        elapsed = raw["elapsed_ns"]
        scheduled = raw["scheduled_cpu_ns"]
        return {
            "task_state": raw["task_state"],
            "work_units": raw["work_units"],
            "work_rows": raw["work_rows"],
            "elapsed_ns": {
                "value_ns": elapsed,
                "availability": "OBSERVED" if elapsed != "0" else "ZERO_AS_RECORDED",
                "semantic": "logical_envelope_elapsed",
                "temporal_claim": "none",
            },
            "scheduled_cpu_ns": {
                "value_ns": scheduled if scheduled != "0" else None,
                "availability": "OBSERVED" if scheduled != "0" else "UNAVAILABLE",
                "reason": None if scheduled != "0" else "zero_in_accepted_profile_not_a_measurement",
                "raw_value": scheduled,
            },
            "block_reason": raw["block_reason"],
            "omp_worker_id": raw["omp_worker_id"],
            "os_tid": raw["os_tid"],
            "source_symbol": raw["source_symbol"],
        }
    if table == "gpu":
        payload: dict[str, Any] = {
            "gpu_state": raw["gpu_state"],
            "device_id": raw["device_id"],
            "queue_id": raw["queue_id"],
            "command_id": raw["command_id"],
            "encoder_id": raw["encoder_id"],
            "dispatch_id": raw["dispatch_id"],
            "pipeline_label": raw["pipeline_label"],
            "pipeline_hash": {
                "availability": "UNAVAILABLE",
                "reason": "not_emitted_by_capture_contract",
                "raw_value": raw["pipeline_hash"],
            },
            "grid": [raw["grid_x"], raw["grid_y"], raw["grid_z"]],
            "threadgroup": [raw["threadgroup_x"], raw["threadgroup_y"], raw["threadgroup_z"]],
            "gpu_time_valid": raw["gpu_time_valid"] == 1,
        }
        for name, role in HOST_STAGES.items():
            value = raw[name]
            if value != "0":
                payload[name] = {
                    "availability": "OBSERVED",
                    "value_ns": value,
                    "raw_value": value,
                    "stage_role": role,
                    "evidence_class": "observed",
                }
            else:
                payload[name] = {
                    "availability": "UNAVAILABLE",
                    "value_ns": None,
                    "raw_value": "0",
                    "stage_role": role,
                    "reason": "zero_not_emitted_for_this_record",
                }
        for name in ("gpu_start_ns", "gpu_end_ns"):
            payload[name] = {
                "availability": "UNAVAILABLE",
                "value_ns": None,
                "raw_value": raw[name],
                "reason": "not_emitted_by_capture_contract",
            }
        payload["gpu_execution_interval"] = {
            "value": None,
            "reason": "gpu_device_intervals:UNAVAILABLE",
        }
        payload["scheduled_state"] = {"value": None, "reason": "scheduled_state:UNAVAILABLE"}
        payload["clock_error_ns"] = {
            "availability": "UNAVAILABLE",
            "value": None,
            "raw_value": raw["clock_error_ns"],
            "reason": "qualified_clock_error:UNAVAILABLE",
        }
        payload["refusal_reason"] = raw["refusal_reason"]
        payload["covered_units"] = {
            "value": raw["covered_units"],
            "meaning": "command_geometry_only",
        }
        return payload
    if table == "edge":
        out = dict(raw)
        out["relationship_class"] = "dependency_or_typed_edge_only_if_observed"
        out["observed"] = raw["observed"] == 1
        return out
    return dict(raw)


def decode_manifest(blob: bytes, desc: dict[str, Any]) -> dict[str, Any]:
    if len(blob) != desc["record_sizes"]["manifest"]:
        C.fail("STRUCTURAL", "manifest_size_mismatch")
    return D.decode_fields(desc, "manifest", blob, 0)


def decode_stats(blob: bytes, desc: dict[str, Any]) -> dict[str, Any]:
    if len(blob) != desc["record_sizes"]["stats"]:
        C.fail("STRUCTURAL", "stats_size_mismatch")
    return D.decode_fields(desc, "stats", blob, 0)


def decode_scope(blob: bytes, desc: dict[str, Any]) -> dict[str, Any]:
    if len(blob) != desc["record_sizes"]["scope"]:
        C.fail("STRUCTURAL", "scope_size_mismatch")
    scope = D.decode_fields(desc, "scope", blob, 0)
    if scope["selected_forward_count"] > 2:
        C.fail("STRUCTURAL", "scope_selected_forward_count")
    if scope["declared_forward_limit"] > 2:
        C.fail("AUTHORITY", "scope_forward_limit")
    return scope
