#!/usr/bin/env python3
"""E2.4B offline exporter: footage.json + ledger.jsonl as one publication unit."""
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


def cross_check(footage: bytes, ledger: bytes, model: dict[str, Any]) -> None:
    a = C.strict_json(footage, "footage_output")
    lines = ledger.decode("utf-8").splitlines()
    first = C.strict_json(lines[0].encode("utf-8") if lines else b"", "ledger_meta_output")
    canonical = model["interpretation"]["canonical"]
    historical = model["interpretation"]["historical_attestations"]
    events = model["records"]["events"]
    expected_lines = 1 + len(events) + len(historical)
    if len(lines) != expected_lines:
        C.fail("RENDER", "ledger_line_count")
    if a.get("export_id") != first.get("export_id") or a.get("export_id") != model["export_id"]:
        C.fail("RENDER", "export_id_disagreement")
    if (a["interpretation"]["canonical"]["classification"]["code"] != first["subject_classification"]["code"]
            or a["interpretation"]["canonical"]["classification"]["name"] != first["subject_classification"]["name"]):
        C.fail("RENDER", "classification_disagreement")
    if a["limitations"] != first["limitations"]:
        C.fail("RENDER", "limitations_disagreement")
    if first["record_count"] != len(events):
        C.fail("RENDER", "record_count_disagreement")
    if a["subject"] != first["subject"]:
        C.fail("RENDER", "subject_disagreement")
    if first["profile"] != a["profile"]:
        C.fail("RENDER", "profile_disagreement")
    if first["subject_classification"]["unqualified_mask"] != canonical["unqualified_dimensions"]:
        C.fail("RENDER", "unqualified_mask_disagreement")
    if first["subject_classification"]["dimensions_evaluated_mask"] != canonical["dimensions_evaluated"]:
        C.fail("RENDER", "evaluated_mask_disagreement")
    if first["subject_classification"]["dimensions_interrupted_mask"] != canonical["dimensions_interrupted"]:
        C.fail("RENDER", "interrupted_mask_disagreement")
    if first["findings_written"] != canonical["findings_written"]:
        C.fail("RENDER", "findings_written_disagreement")
    if first.get("inputs") != model["inputs"]:
        C.fail("RENDER", "input_bindings_disagreement")
    sb = first.get("source_binding", {})
    if sb.get("descriptor_sha256") != model["source_summary"]["descriptor"]["sha256"]:
        C.fail("RENDER", "source_binding_descriptor_sha_disagreement")
    if sb.get("descriptor_id") != model["source_summary"]["descriptor"]["descriptor_id"]:
        C.fail("RENDER", "source_binding_descriptor_id_disagreement")
    if sb.get("attestation_id") != canonical["attestation_id"]:
        C.fail("RENDER", "source_binding_attestation_id_disagreement")
    if sb.get("attestation_subject_id") != canonical["subject_id"]:
        C.fail("RENDER", "source_binding_attestation_subject_disagreement")
    if sb.get("attestation_role") != canonical["role"]:
        C.fail("RENDER", "source_binding_attestation_role_disagreement")
    if sb.get("source_artifact") != canonical["source_artifact"]:
        C.fail("RENDER", "source_binding_source_artifact_disagreement")
    if sb.get("authority") != canonical["authority"]:
        C.fail("RENDER", "source_binding_authority_disagreement")
    if a["coverage"]["entire_model_request"]["status"] != first["coverage"]["entire_model_request"]["status"]:
        C.fail("RENDER", "coverage_status_disagreement")
    if a["coverage"]["entire_model_request"]["reason"] != first["coverage"]["entire_model_request"]["reason"]:
        C.fail("RENDER", "coverage_reason_disagreement")
    if a["coverage"].get("observed_records") != first["coverage"].get("observed_records"):
        C.fail("RENDER", "observed_records_disagreement")
    if first["coverage"].get("eligible_forward_scope") != a["coverage"].get("eligible_forward_scope"):
        C.fail("RENDER", "eligible_forward_scope_disagreement")
    if first["coverage"].get("camera_admitted_command_scope") != a["coverage"].get("camera_admitted_command_scope"):
        C.fail("RENDER", "camera_admitted_command_scope_disagreement")
    if first["coverage"]["conservation_authority"] != a["source_summary"]["stats_interpretation"]:
        C.fail("RENDER", "conservation_authority_disagreement")
    if first["historical_attestation_count"] != len(historical):
        C.fail("RENDER", "historical_attestation_count_disagreement")
    if first.get("record_kind") != "ledger_meta":
        C.fail("RENDER", "ledger_meta_record_kind")
    event_lines = lines[1:1 + len(events)]
    for line, event in zip(event_lines, events):
        obj = C.strict_json(line.encode("utf-8"), "ledger_line")
        if obj.get("record_ref") != event["record_ref"]:
            C.fail("RENDER", "record_ref_disagreement")
        if obj.get("export_id") != model["export_id"]:
            C.fail("RENDER", "record_export_id_disagreement")
        expected_kind = _expected_record_kind(event["header"]["event_family"]["code"])
        if obj.get("record_kind") != expected_kind:
            C.fail("RENDER", "record_kind_disagreement")
        if obj.get("header") != event["header"]:
            C.fail("RENDER", "header_disagreement")
        if obj.get("payload") != event["payload"]:
            C.fail("RENDER", "payload_disagreement")
        if obj.get("evidence_class") != event["evidence_class"]:
            C.fail("RENDER", "evidence_class_disagreement")
        if obj.get("structural_status") != event["structural_status"]:
            C.fail("RENDER", "structural_status_disagreement")
    historical_lines = lines[1 + len(events):]
    for line, item in zip(historical_lines, historical):
        obj = C.strict_json(line.encode("utf-8"), "ledger_historical_line")
        if obj.get("attestation_id") != item["attestation_id"]:
            C.fail("RENDER", "historical_attestation_id_disagreement")
        if obj.get("does_not_override_canonical") is not True:
            C.fail("RENDER", "historical_non_override_disagreement")
        if obj.get("classification") != item["classification"]:
            C.fail("RENDER", "historical_classification_disagreement")
        if obj.get("findings_written") != item["findings_written"]:
            C.fail("RENDER", "historical_findings_written_disagreement")
        if obj.get("authority") != "caller_supplied_unauthenticated":
            C.fail("RENDER", "historical_authority_disagreement")


def publish(output: str, footage: bytes, ledger: bytes, model: dict[str, Any]) -> None:
    target = os.path.abspath(output)
    parent = os.path.dirname(target)
    if not os.path.isdir(parent):
        C.fail("PUBLICATION", "parent_missing")
    if os.path.lexists(target):
        C.fail("PUBLICATION", "target_exists")
    staging = tempfile.mkdtemp(prefix=".c30e-export-", dir=parent)
    try:
        payloads = [("footage.json", footage), ("ledger.jsonl", ledger)]
        for name, data in payloads:
            if len(data) > (C.MAX_A_BYTES if name == "footage.json" else C.MAX_D_BYTES):
                C.fail("LIMIT", "output_size:" + name)
            path = os.path.join(staging, name)
            with open(path, "xb") as handle:
                handle.write(data)
                handle.flush()
                os.fsync(handle.fileno())
            with open(path, "rb") as handle:
                if handle.read() != data:
                    C.fail("PUBLICATION", "staged_bytes_changed")
        cross_check(footage, ledger, model)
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
        _bundle, model = prepare(args)
        footage = R.render_footage(model)
        ledger = R.render_ledger(model)
        publish(args.output, footage, ledger, model)
    except C.ExportError as exc:
        print("ERROR " + exc.code + (" " + exc.detail if exc.detail else ""), file=sys.stderr)
        return C.EXIT_CODES.get(exc.code.split(":")[0], 2)
    print(model["export_id"])
    return 0


if __name__ == "__main__":
    sys.exit(main())
