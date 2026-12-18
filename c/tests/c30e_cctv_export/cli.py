#!/usr/bin/env python3
"""E2.4C offline exporter: A/B/C/D published atomically as one publication unit.

Outputs: footage.json (A), review.md (B), sequence.svg (C), ledger.jsonl (D).
All four derive from one shared interpretation model.
"""
from __future__ import annotations

import argparse
import os
import shutil
import sys
import tempfile
from typing import Any

if __package__ in (None, ""):
    sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from c30e_cctv_export import contract as C
from c30e_cctv_export import descriptor as D
from c30e_cctv_export import formats as F
from c30e_cctv_export import inputs as I
from c30e_cctv_export import model as M
from c30e_cctv_export import render as R


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="c30e-cctv-export",
                                     description="Offline deterministic CCTV footage export")
    parser.add_argument("--subject", required=True)
    parser.add_argument("--bindings", required=True)
    parser.add_argument("--descriptor", required=True)
    parser.add_argument("--descriptor-digest", required=True)
    parser.add_argument("--events", required=True)
    parser.add_argument("--manifest", required=True)
    parser.add_argument("--stats", required=True)
    parser.add_argument("--scope", required=True)
    parser.add_argument("--metadata", required=True)
    parser.add_argument("--extraction")
    parser.add_argument("--canonical-attestation", required=True)
    parser.add_argument("--historical", action="append", default=[])
    parser.add_argument("--scope-context")
    parser.add_argument("--output", required=True)
    parser.add_argument("--trace-format", dest="trace_format",
                        help="qualified trace request; refused without clock qualification")
    return parser


def prepare(args: argparse.Namespace) -> tuple[dict[str, Any], dict[str, Any]]:
    bindings_bytes, bindings_sha, _ = C.read_role_file(args.bindings, "bindings", 65536)
    descriptor_bytes, descriptor_sha, _ = C.read_role_file(args.descriptor, "descriptor", C.MAX_DESCRIPTOR_BYTES)
    canonical_bytes, canonical_sha, canonical_length = C.read_role_file(
        args.canonical_attestation, "canonical_attestation", C.MAX_ATTESTATION_BYTES)

    files: dict[str, tuple[bytes, str, int]] = {}
    limits = {
        "events": C.MAX_EVENT_FILE_BYTES, "manifest": C.MAX_MANIFEST_BYTES,
        "stats": C.MAX_STATS_BYTES, "scope": C.MAX_SCOPE_BYTES,
        "metadata": C.MAX_METADATA_BYTES,
    }
    if args.extraction:
        limits["extraction"] = C.MAX_METADATA_BYTES
    for role, limit in limits.items():
        files[role] = C.read_role_file(getattr(args, role), role, limit)

    if len(args.historical) > C.MAX_HISTORICAL_ATTESTATIONS:
        C.fail("LIMIT", "historical_attestation_count")
    historical_data: dict[str, tuple[bytes, str, int]] = {}
    for path in args.historical:
        historical_data[path] = C.read_role_file(path, "historical", C.MAX_ATTESTATION_BYTES)

    context_data = None
    if args.scope_context:
        context_data = C.read_role_file(args.scope_context, "scope_context", 65536)

    total = sum(item[2] for item in files.values()) + len(bindings_bytes) + \
        len(descriptor_bytes) + len(canonical_bytes)
    if context_data:
        total += len(context_data[0])
    total += sum(item[2] for item in historical_data.values())
    if total > C.MAX_INPUT_TOTAL_BYTES:
        C.fail("LIMIT", "total_input_bytes")

    bindings = I.load_bindings_bytes(bindings_bytes, bindings_sha, args.bindings)
    if bindings["descriptor"]["sha256"] != descriptor_sha:
        C.fail("AUTHORITY", "descriptor_pin_mismatch")
    desc = D.load_descriptor_bytes(descriptor_bytes, descriptor_sha, args.descriptor_digest)
    verified = I.verify_subject_files(bindings, args.subject, files)
    metadata = I.project_metadata(C.strict_json(files["metadata"][0], "metadata"))
    extraction = I.project_extraction(
        None if args.extraction is None else C.strict_json(files["extraction"][0], "extraction"))
    authority = I.bind_attestations(
        bindings, args.subject, [args.canonical_attestation],
        args.historical, args.scope_context,
        canonical_data=(canonical_bytes, canonical_sha, canonical_length),
        historical_data=historical_data,
        context_data=context_data)

    length_by_sha = {sha: length for _data, sha, length in historical_data.values()}
    historical_bytes: dict[str, int] = {}
    for item in authority["historical"]:
        historical_bytes[item["attestation_id"]] = length_by_sha[item["_sha256"]]

    bundle = {
        "subject": args.subject,
        "bindings": bindings,
        "bindings_bytes": bindings_bytes,
        "bindings_sha256": bindings_sha,
        "descriptor": desc,
        "descriptor_bytes": descriptor_bytes,
        "descriptor_sha256": descriptor_sha,
        "canonical_bytes": canonical_bytes,
        "canonical_byte_length": canonical_length,
        "historical_bytes": historical_bytes,
        "files": files,
        "verified": verified,
        "metadata_projection": metadata,
        "extraction_projection": extraction,
        "authority": authority,
    }
    return bundle, M.build_model(bundle)


def _expected_record_kind(family_code: int) -> str:
    return {
        1: "task_observation", 2: "relationship_observation", 3: "cpu_observation",
        4: "sync_observation", 5: "gpu_observation", 6: "resource_observation",
        7: "observer_observation", 8: "phase_observation", 9: "request_observation",
    }.get(family_code, "other_observation")


def _mask_names(mask):
    return [{0: "IDENTITY", 1: "SEQUENCE", 2: "LOSS", 3: "RELATIONSHIP",
             4: "CLOCK", 5: "CONSERVATION"}[i]
            for i in range(6) if mask & (1 << i)]


def _expected_semantics(event):
    family = event["header"]["event_family"]["code"]
    parent = event["header"].get("parent_task_id")
    if family == 1:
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


def _expected_meta(model):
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


def _expected_event_obj(model, event):
    return {
        "schema": C.SCHEMA_D,
        "schema_version": 1,
        "export_id": model["export_id"],
        "record_kind": _expected_record_kind(event["header"]["event_family"]["code"]),
        "record_ref": event["record_ref"],
        "evidence_class": event["evidence_class"],
        "structural_status": event["structural_status"],
        "header": event["header"],
        "payload": event["payload"],
        "semantics": _expected_semantics(event),
    }


def _expected_historical_obj(model, item):
    return {
        "schema": C.SCHEMA_D,
        "schema_version": 1,
        "export_id": model["export_id"],
        "record_kind": "historical_attestation_summary",
        "attestation_id": item["attestation_id"],
        "classification": item["classification"],
        "findings_written": item["findings_written"],
        "does_not_override_canonical": True,
        "authority": "caller_supplied_unauthenticated",
    }


def _expected_ledger_bytes(model):
    events = model["records"]["events"]
    historical = model["interpretation"]["historical_attestations"]
    objs = [_expected_meta(model)]
    objs.extend(_expected_event_obj(model, e) for e in events)
    objs.extend(_expected_historical_obj(model, i) for i in historical)
    return b"".join(C.canonical_bytes(obj) + b"\n" for obj in objs), objs


def cross_check(footage: bytes, ledger: bytes, model: dict[str, Any]) -> None:
    canonical_footage = C.canonical_bytes(model) + b"\n"
    if footage != canonical_footage:
        C.fail("RENDER", "footage_structural_mismatch")
    events = model["records"]["events"]
    historical = model["interpretation"]["historical_attestations"]
    expected_count = 1 + len(events) + len(historical)
    raw_lines = ledger.split(b"\n")
    if raw_lines and raw_lines[-1] == b"":
        raw_lines = raw_lines[:-1]
    if len(raw_lines) != expected_count or not ledger.endswith(b"\n"):
        C.fail("RENDER", "ledger_line_count")
    expected_bytes, objs = _expected_ledger_bytes(model)
    if ledger != expected_bytes:
        # Per-layer attribution: byte-compare individual expected lines.
        expected_lines = [C.canonical_bytes(obj) + b"\n" for obj in objs]
        for idx, expected in enumerate(expected_lines):
            actual = raw_lines[idx] if idx < len(raw_lines) else b"<missing>"
            if actual + b"\n" != expected:
                try:
                    parsed = C.strict_json(actual, "ledger_line")
                except C.ExportError:
                    C.fail("RENDER", "ledger_line_serialization")
                if parsed != objs[idx]:
                    if idx == 0:
                        C.fail("RENDER", "ledger_meta_structural_mismatch")
                    elif idx <= len(events):
                        C.fail("RENDER", "event_line_structural_mismatch")
                    else:
                        C.fail("RENDER", "historical_line_structural_mismatch")
                if idx == 0:
                    C.fail("RENDER", "ledger_meta_serialization")
                elif idx <= len(events):
                    C.fail("RENDER", "event_line_serialization")
                else:
                    C.fail("RENDER", "historical_line_serialization")
        C.fail("RENDER", "ledger_line_count")


OUTPUT_NAMES = ("footage.json", "review.md", "sequence.svg", "ledger.jsonl")

OUTPUT_CAPS = {
    "footage.json": 134217728,
    "review.md": 67108864,
    "sequence.svg": 67108864,
    "ledger.jsonl": 134217728,
}

OUTPUT_TOTAL_CAP = 268435456


def cross_check_all(model: dict[str, Any], payloads: dict[str, bytes]) -> None:
    """Contract-aware verification of all four formats against the shared model."""
    cross_check(payloads["footage.json"], payloads["ledger.jsonl"], model)
    F.check_review(model, payloads["review.md"])
    F.check_svg(model, payloads["sequence.svg"])


def publish(output: str, payloads: dict[str, bytes], model: dict[str, Any]) -> None:
    if set(payloads) != set(OUTPUT_NAMES):
        C.fail("PUBLICATION", "publication_unit_incomplete")
    total = 0
    for name in OUTPUT_NAMES:
        data = payloads[name]
        if len(data) > OUTPUT_CAPS[name]:
            C.fail("LIMIT", "output_size:" + name)
        total += len(data)
    if total > OUTPUT_TOTAL_CAP:
        C.fail("LIMIT", "output_total_bytes")
    target = os.path.abspath(output)
    parent = os.path.dirname(target)
    if not os.path.isdir(parent):
        C.fail("PUBLICATION", "parent_missing")
    if os.path.lexists(target):
        C.fail("PUBLICATION", "target_exists")
    staging = tempfile.mkdtemp(prefix=".c30e-export-", dir=parent)
    try:
        for name in OUTPUT_NAMES:
            data = payloads[name]
            path = os.path.join(staging, name)
            with open(path, "xb") as handle:
                handle.write(data)
                handle.flush()
                os.fsync(handle.fileno())
            with open(path, "rb") as handle:
                if handle.read() != data:
                    C.fail("PUBLICATION", "staged_bytes_changed")
        cross_check_all(model, payloads)
        dir_fd = os.open(staging, os.O_RDONLY)
        try:
            os.fsync(dir_fd)
        finally:
            os.close(dir_fd)
        os.rename(staging, target)
        staging = ""
    finally:
        if staging:
            shutil.rmtree(staging, ignore_errors=True)


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        if args.trace_format:
            raise C.ExportError("CLOCK_QUALIFICATION_REQUIRED",
                                "no_accepted_clock_qualification_artifact")
        _bundle, model = prepare(args)
        payloads = {
            "footage.json": R.render_footage(model),
            "review.md": R.render_review(model),
            "sequence.svg": R.render_svg(model),
            "ledger.jsonl": R.render_ledger(model),
        }
        publish(args.output, payloads, model)
    except C.ExportError as exc:
        print("ERROR " + exc.code + (" " + exc.detail if exc.detail else ""), file=sys.stderr)
        if exc.code == "CLOCK_QUALIFICATION_REQUIRED":
            print("ERROR " + exc.code, file=sys.stderr)
            return 2
        return C.EXIT_CODES.get(exc.code.split(":")[0], 2)
    print(model["export_id"])
    return 0


if __name__ == "__main__":
    sys.exit(main())
