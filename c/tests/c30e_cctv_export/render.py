"""Canonical A (footage.json) and D (ledger.jsonl) renderers."""
from __future__ import annotations

from typing import Any

from . import contract as C

DIMENSION_NAMES = {
    0: "IDENTITY", 1: "SEQUENCE", 2: "LOSS", 3: "RELATIONSHIP",
    4: "CLOCK", 5: "CONSERVATION",
}


def _mask_names(mask: int) -> list[str]:
    return [DIMENSION_NAMES[i] for i in range(6) if mask & (1 << i)]


def render_footage(model: dict[str, Any]) -> bytes:
    data = C.canonical_bytes(model) + b"\n"
    if len(data) > C.MAX_A_BYTES:
        C.fail("LIMIT", "output_A_size")
    return data


def _ledger_meta(model: dict[str, Any]) -> dict[str, Any]:
    canonical = model["interpretation"]["canonical"]
    historical = model["interpretation"]["historical_attestations"]
    coverage = model.get("coverage", {})
    entire = coverage.get("entire_model_request", {}) if isinstance(coverage, dict) else {}
    return {
        "record_kind": "ledger_meta",
        "schema": C.SCHEMA_D,
        "schema_version": 1,
        "export_id": model["export_id"],
        "canonicalization": "sorted_keys;u64_as_decimal_strings;no_floats",
        "line_order": "record_index_then_historical_attestation_id",
        "profile": C.EXPORT_PROFILE,
        "camera_profile": C.CAMERA_PROFILE,
        "subject": model["subject"],
        "inputs": model["inputs"],
        "source_binding": {
            "descriptor_id": model["source_summary"]["descriptor"]["descriptor_id"],
            "descriptor_sha256": model["source_summary"]["descriptor"]["sha256"],
            "attestation_id": canonical["attestation_id"],
            "attestation_subject_id": canonical["subject_id"],
            "attestation_role": canonical["role"],
            "source_artifact": canonical["source_artifact"],
            "authority": canonical["authority"],
        },
        "subject_classification": {
            "code": canonical["classification"]["code"],
            "name": canonical["classification"]["name"],
            "dimensions_evaluated_mask": canonical["dimensions_evaluated"],
            "dimensions_evaluated_names": _mask_names(canonical["dimensions_evaluated"]),
            "dimensions_interrupted_mask": canonical["dimensions_interrupted"],
            "dimensions_interrupted_names": _mask_names(canonical["dimensions_interrupted"]),
            "unqualified_mask": canonical["unqualified_dimensions"],
            "unqualified_names": _mask_names(canonical["unqualified_dimensions"]),
            "implemented_dimensions_valid": canonical["implemented_dimensions_valid"],
            "completeness_established": canonical["completeness_established"],
            "analysis_eligibility": canonical["analysis_eligibility"],
        },
        "findings_written": canonical["findings_written"],
        "findings_total": None,
        "findings_truncated": None,
        "findings_availability": {
            "findings_total": "UNAVAILABLE_NOT_PRINTED_BY_DRIVER",
            "findings_truncated": "UNAVAILABLE_NOT_PRINTED_BY_DRIVER",
        },
        "coverage": {
            "entire_model_request": {
                "status": entire.get("status"),
                "reason": entire.get("reason"),
                "caller_context": entire.get("caller_context"),
            } if entire else None,
            "eligible_forward_scope": coverage.get("eligible_forward_scope"),
            "camera_admitted_command_scope": coverage.get("camera_admitted_command_scope"),
            "observed_records": coverage.get("observed_records"),
            "conservation_authority": "verbatim_no_exporter_conservation_verdict",
        },
        "limitations": model["limitations"],
        "historical_attestation_count": len(historical),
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
