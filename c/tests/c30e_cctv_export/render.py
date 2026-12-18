"""Canonical A (footage.json) and D (ledger.jsonl) renderers."""
from __future__ import annotations

from typing import Any

from . import contract as C


def render_footage(model: dict[str, Any]) -> bytes:
    data = C.canonical_bytes(model) + b"\n"
    if len(data) > C.MAX_A_BYTES:
        C.fail("LIMIT", "output_A_size")
    return data


def _ledger_meta(model: dict[str, Any]) -> dict[str, Any]:
    canonical = model["interpretation"]["canonical"]
    return {
        "schema": C.SCHEMA_D,
        "schema_version": 1,
        "export_id": model["export_id"],
        "canonicalization": "sorted_keys;u64_as_decimal_strings;no_floats",
        "line_order": "record_index_then_historical_attestation_id",
        "profile": C.EXPORT_PROFILE,
        "subject": model["subject"],
        "subject_classification": {
            "code": canonical["classification"]["code"],
            "name": canonical["classification"]["name"],
            "unqualified_mask": canonical["unqualified_dimensions"],
        },
        "findings_written": canonical["findings_written"],
        "findings_total": None,
        "findings_truncated": None,
        "limitations": model["limitations"],
        "record_count": len(model["records"]["events"]),
    }


def _record_kind(family_code: int) -> str:
    return {
        1: "task_observation", 2: "relationship_observation", 3: "cpu_observation",
        4: "sync_observation", 5: "gpu_observation", 6: "resource_observation",
        7: "observer_observation", 8: "phase_observation", 9: "request_observation",
    }.get(family_code, "other_observation")


def _semantics(event: dict[str, Any]) -> dict[str, Any]:
    family = event["header"]["event_family"]["code"]
    if family == 1:
        parent = event["header"]["parent_task_id"]
        return {
            "temporal_claim": "none",
            "logical_envelope_only": True,
            "parent_containment": None if parent == "0" else {
                "parent_task_id": parent,
                "source_task_id": event["header"]["task_id"],
                "relationship_class": "containment_not_dependency",
                "record_ref": event["record_ref"],
            },
        }
    if family == 5:
        return {
            "observed_stage_only": True,
            "gpu_execution_interval": None,
            "scheduled_state": None,
            "duration_claim": None,
            "no_device_clock_claim": True,
        }
    if family == 2:
        return {
            "relationship_class": "dependency_or_typed_edge",
            "no_inferred_dependency": True,
        }
    return {"temporal_claim": "none"}


def render_ledger(model: dict[str, Any]) -> bytes:
    chunks = [C.json_line(_ledger_meta(model))]
    for event in model["records"]["events"]:
        line = {
            "schema": C.SCHEMA_D,
            "schema_version": 1,
            "export_id": model["export_id"],
            "record_kind": _record_kind(event["header"]["event_family"]["code"]),
            "record_ref": event["record_ref"],
            "evidence_class": event["evidence_class"],
            "structural_status": event["structural_status"],
            "header": event["header"],
            "payload": event["payload"],
            "semantics": _semantics(event),
        }
        chunks.append(C.json_line(line))
    for item in model["interpretation"]["historical_attestations"]:
        chunks.append(C.json_line({
            "schema": C.SCHEMA_D,
            "schema_version": 1,
            "export_id": model["export_id"],
            "record_kind": "historical_attestation_summary",
            "attestation_id": item["attestation_id"],
            "classification": item["classification"],
            "findings_written": item["findings_written"],
            "does_not_override_canonical": True,
            "authority": "caller_supplied_unauthenticated",
        }))
    data = b"".join(chunks)
    if len(data) > C.MAX_D_BYTES:
        C.fail("LIMIT", "output_D_size")
    return data
