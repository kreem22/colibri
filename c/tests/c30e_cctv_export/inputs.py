"""Explicit role resolution, strict metadata projection and pinned authority."""
from __future__ import annotations

import re
from typing import Any

from . import contract as C
from . import descriptor as D

EXPORT_INT_FIELDS = {
    "event_count", "events_size", "quality_status", "events_drained",
    "emission_attempts", "emission_refusals", "aggregate_allocation_bound",
    "recorder_allocation_limit", "recorder_allocated_bytes",
    "sink_allocation_bytes", "context_allocation_bytes",
    "evidence_allocation_bytes", "collect_calls", "cleanup_error_mask",
    "request_sequence", "forward_id", "task_id", "final_snapshot_available",
    "abandoned", "emission_loss", "collection_failure", "sink_overflow",
    "discarded_events", "cleanup_failed", "inferior_calls", "inferior_writes",
}
EXPORT_HEX_FIELDS = {"capture_id_hex", "snapshot_run_id_hex"}
DISCARDED_FIELDS = {"boundary", "host_monotonic_ns"}
PRIVACY_FIELDS = {"pointer_containing_structures_exported", "process_addresses_exported"}
FORMAT_FIELDS = {"format", "serialization"}
RECOGNIZED = EXPORT_INT_FIELDS | EXPORT_HEX_FIELDS | DISCARDED_FIELDS | PRIVACY_FIELDS | FORMAT_FIELDS
HEX_RE = re.compile(r"^[0-9a-f]{32}$")


def _int_field(name: str, value: Any) -> str:
    return C.u64(value, "metadata." + name)


def _bool_field(name: str, value: Any) -> bool:
    if not isinstance(value, bool):
        C.fail("STRUCTURAL", "metadata." + name + ":not_bool")
    return value


def project_metadata(raw: Any) -> dict[str, Any]:
    if not isinstance(raw, dict):
        C.fail("STRUCTURAL", "metadata_not_object")
    exported: dict[str, Any] = {}
    discarded: list[str] = []
    for key, value in raw.items():
        if key not in RECOGNIZED:
            C.fail("STRUCTURAL", "unknown_metadata_field")
        if key in FORMAT_FIELDS:
            if value != "c30e-m5br1-logical-evidence-v1":
                C.fail("AUTHORITY", "metadata_format")
            exported["format"] = value
        elif key in EXPORT_INT_FIELDS:
            exported[key] = _int_field(key, value)
        elif key in EXPORT_HEX_FIELDS:
            if not isinstance(value, str) or not HEX_RE.fullmatch(value):
                C.fail("STRUCTURAL", "metadata." + key + ":bad_hex")
            exported[key] = value
        elif key in DISCARDED_FIELDS:
            if key == "host_monotonic_ns":
                _int_field(key, value)
            elif not isinstance(value, str):
                C.fail("STRUCTURAL", "metadata.boundary:not_string")
            discarded.append(key)
        else:
            if _bool_field(key, value):
                C.fail("PRIVACY", "metadata." + key + ":true")
    if "format" not in exported or "event_count" not in exported or "events_size" not in exported:
        C.fail("STRUCTURAL", "metadata_required_fields_missing")
    return {
        "projection": "c30e.cctv.metadata-projection/1",
        "authority": "caller_supplied_unauthenticated",
        "exported": exported,
        "recognized_but_discarded": sorted(discarded),
        "privacy_flags_present": sorted(set(raw) & PRIVACY_FIELDS),
    }


def project_extraction(raw: Any | None) -> dict[str, Any] | None:
    if raw is None:
        return None
    if not isinstance(raw, dict):
        C.fail("STRUCTURAL", "extraction_not_object")
    exported: dict[str, Any] = {}
    discarded: list[str] = []
    for key, value in raw.items():
        if key not in RECOGNIZED:
            C.fail("STRUCTURAL", "unknown_extraction_field")
        if key == "serialization":
            if value != "c30e-m5br1-logical-evidence-v1":
                C.fail("AUTHORITY", "extraction_serialization")
            exported["format"] = value
        elif key in PRIVACY_FIELDS:
            if _bool_field(key, value):
                C.fail("PRIVACY", "extraction." + key + ":true")
            exported[key] = value
        elif key in ("event_count", "events_size", "inferior_calls", "inferior_writes"):
            exported[key] = _int_field(key, value)
        elif key in DISCARDED_FIELDS:
            discarded.append(key)
        elif key in EXPORT_INT_FIELDS or key in EXPORT_HEX_FIELDS or key == "format":
            C.fail("STRUCTURAL", "extraction_field_not_accepted")
        else:
            C.fail("STRUCTURAL", "unknown_extraction_field")
    return {
        "projection": "c30e.cctv.extraction-projection/1",
        "authority": "caller_supplied_unauthenticated",
        "exported": exported,
        "recognized_but_discarded": sorted(discarded),
    }


def load_bindings_bytes(data: bytes, sha: str, path: str) -> dict[str, Any]:
    if sha != C.BINDINGS_SHA256:
        C.fail("AUTHORITY", "bindings_pin_mismatch")
    D.verify_detached(path + ".sha256", "bindings.json", sha)
    doc = C.strict_json(data, "bindings")
    if doc.get("schema") != "c30e.cctv.export-bindings/1":
        C.fail("STRUCTURAL", "bindings_schema")
    return doc


def load_bindings(path: str) -> dict[str, Any]:
    data, sha, _length = C.read_role_file(path, "bindings", 65536)
    return load_bindings_bytes(data, sha, path)


def load_attestation(path: str) -> tuple[dict[str, Any], str]:
    data, sha, _length = C.read_role_file(path, "attestation", C.MAX_ATTESTATION_BYTES)
    doc = C.strict_json(data, "attestation")
    if doc.get("schema") != "c30e.cctv.validator-attestation/1":
        C.fail("STRUCTURAL", "attestation_schema")
    if doc.get("role") not in ("canonical", "historical"):
        C.fail("AUTHORITY", "attestation_role")
    result = doc.get("result")
    if not isinstance(result, dict):
        C.fail("STRUCTURAL", "attestation_result")
    if result.get("findings_total") is not None or result.get("findings_truncated") is not None:
        C.fail("UNREVIEWED_FIELD", "attestation_findings_unreviewed")
    for name in ("findings_written", "dimensions_evaluated", "unqualified_dimensions"):
        C.u64(result.get(name), "attestation." + name)
    return doc, sha


def verify_subject_files(bindings: dict[str, Any], subject: str,
                         files: dict[str, tuple[bytes, str, int]]) -> dict[str, Any]:
    cfg = bindings["subjects"].get(subject)
    if cfg is None:
        C.fail("AUTHORITY", "subject_not_pinned")
    digests = cfg["subject_digests"]
    verified: dict[str, Any] = {}
    for role, (_data, sha, length) in files.items():
        if role in digests and digests[role] != sha:
            C.fail("AUTHORITY", "subject_digest_mismatch")
        verified[role] = {"byte_length": length, "sha256": sha}
    for role, sha in digests.items():
        if role not in files or files[role][1] != sha:
            C.fail("AUTHORITY", "subject_digest_missing")
    return verified


def bind_attestations(bindings: dict[str, Any], subject: str,
                      canonical_paths: list[str], historical_paths: list[str],
                      context_path: str | None,
                      canonical_data: tuple[bytes, str, int] | None = None,
                      historical_data: dict[str, tuple[bytes, str, int]] | None = None,
                      context_data: tuple[bytes, str, int] | None = None) -> dict[str, Any]:
    cfg = bindings["subjects"][subject]
    if len(canonical_paths) != 1:
        code = "CANONICAL_ATTESTATION_MISSING" if not canonical_paths else "CONFLICTING_CANONICAL_ATTESTATION"
        C.fail("AUTHORITY", code)
    if len(historical_paths) > C.MAX_HISTORICAL_ATTESTATIONS:
        C.fail("LIMIT", "historical_attestation_count")
    if canonical_data is not None:
        canonical_bytes, sha, canonical_length = canonical_data
        doc = C.strict_json(canonical_bytes, "attestation")
        schema = doc.get("schema")
        if schema != "c30e.cctv.validator-attestation/1":
            C.fail("STRUCTURAL", "attestation_schema")
        if doc.get("role") not in ("canonical", "historical"):
            C.fail("AUTHORITY", "attestation_role")
        result = doc.get("result")
        if not isinstance(result, dict):
            C.fail("STRUCTURAL", "attestation_result")
        if result.get("findings_total") is not None or result.get("findings_truncated") is not None:
            C.fail("UNREVIEWED_FIELD", "attestation_findings_unreviewed")
        for name in ("findings_written", "dimensions_evaluated", "unqualified_dimensions"):
            C.u64(result.get(name), "attestation." + name)
    else:
        doc, sha = load_attestation(canonical_paths[0])
        canonical_length = None
    pin = cfg["canonical"]
    if sha != pin["sha256"]:
        C.fail("AUTHORITY", "UNPINNED_ATTESTATION")
    if doc["role"] != pin["role"] or doc["attestation_id"] != pin["attestation_id"]:
        C.fail("AUTHORITY", "PINNED_ROLE_MISMATCH")
    if doc["subject_id"] != subject:
        C.fail("AUTHORITY", "CROSS_SUBJECT_ATTESTATION")

    pins = {item["sha256"]: item for item in cfg["historical"]}
    seen: set[str] = set()
    historical: list[dict[str, Any]] = []
    for path in historical_paths:
        if historical_data is not None:
            if path not in historical_data:
                C.fail("INPUT", "historical:not_pre_read")
            item_bytes, item_sha, _item_length = historical_data[path]
            item = C.strict_json(item_bytes, "historical")
            if item.get("schema") != "c30e.cctv.validator-attestation/1":
                C.fail("STRUCTURAL", "attestation_schema")
            if item.get("role") not in ("canonical", "historical"):
                C.fail("AUTHORITY", "attestation_role")
            result = item.get("result")
            if not isinstance(result, dict):
                C.fail("STRUCTURAL", "attestation_result")
            if result.get("findings_total") is not None or result.get("findings_truncated") is not None:
                C.fail("UNREVIEWED_FIELD", "attestation_findings_unreviewed")
            for name in ("findings_written", "dimensions_evaluated", "unqualified_dimensions"):
                C.u64(result.get(name), "attestation." + name)
        else:
            item, item_sha = load_attestation(path)
        if item_sha not in pins:
            C.fail("AUTHORITY", "UNPINNED_HISTORICAL_ATTESTATION")
        if item["role"] != "historical" or item["subject_id"] != subject:
            C.fail("AUTHORITY", "HISTORICAL_ROLE_MISMATCH")
        if item_sha in seen:
            C.fail("AUTHORITY", "DUPLICATE_HISTORICAL_ATTESTATION")
        seen.add(item_sha)
        item["_sha256"] = item_sha
        historical.append(item)
    if set(pins) - seen:
        C.fail("AUTHORITY", "MISSING_PINNED_HISTORICAL_ATTESTATION")
    historical.sort(key=lambda item: item["attestation_id"])

    context: dict[str, Any] | None = None
    context_meta: dict[str, Any] | None = None
    if context_path is not None:
        if context_data is not None:
            data, context_sha, context_length = context_data
        else:
            data, context_sha, context_length = C.read_role_file(context_path, "scope_context", 65536)
        allowed = {item["sha256"] for item in cfg["contexts"]}
        if context_sha not in allowed:
            C.fail("AUTHORITY", "UNPINNED_SCOPE_CONTEXT")
        context = C.strict_json(data, "scope_context")
        if context.get("schema") != "c30e.cctv.scope-context/1" or context.get("subject_id") != subject:
            C.fail("AUTHORITY", "SCOPE_CONTEXT_SUBJECT_MISMATCH")
        context_meta = {"byte_length": context_length, "sha256": context_sha}
    return {"canonical": doc, "canonical_sha256": sha,
            "historical": historical, "historical_sha256": sorted(seen),
            "scope_context": context, "scope_context_meta": context_meta,
            "canonical_byte_length": canonical_length if canonical_data is not None else None}
