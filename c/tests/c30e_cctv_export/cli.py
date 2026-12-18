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


def cross_check(footage: bytes, ledger: bytes, model: dict[str, Any]) -> None:
    a = C.strict_json(footage, "footage_output")
    lines = ledger.decode("utf-8").splitlines()
    first = C.strict_json(lines[0].encode("utf-8") if lines else b"", "ledger_meta_output")
    expected_lines = 1 + len(model["records"]["events"]) + len(model["interpretation"]["historical_attestations"])
    if len(lines) != expected_lines:
        C.fail("RENDER", "ledger_line_count")
    if a.get("export_id") != first.get("export_id") or a.get("export_id") != model["export_id"]:
        C.fail("RENDER", "export_id_disagreement")
    if a["interpretation"]["canonical"]["classification"] != first["subject_classification"]:
        # ledger omits the unqualified mask from the class object by design.
        if (a["interpretation"]["canonical"]["classification"]["code"] != first["subject_classification"]["code"]
                or a["interpretation"]["canonical"]["classification"]["name"] != first["subject_classification"]["name"]):
            C.fail("RENDER", "classification_disagreement")
    if a["limitations"] != first["limitations"]:
        C.fail("RENDER", "limitations_disagreement")
    if first["record_count"] != len(model["records"]["events"]):
        C.fail("RENDER", "record_count_disagreement")
    if a["subject"] != first["subject"] or a["subject"] != first["subject"]:
        C.fail("RENDER", "subject_disagreement")
    if first["profile"] != a["profile"]:
        C.fail("RENDER", "profile_disagreement")
    if first["subject_classification"]["unqualified_mask"] != a["interpretation"]["canonical"]["unqualified_dimensions"]:
        C.fail("RENDER", "unqualified_mask_disagreement")
    if first["subject_classification"]["dimensions_evaluated_mask"] != a["interpretation"]["canonical"]["dimensions_evaluated"]:
        C.fail("RENDER", "evaluated_mask_disagreement")
    if a["limitations"] != first["limitations"]:
        C.fail("RENDER", "limitations_disagreement")
    if first["export_id"] != model["export_id"]:
        C.fail("RENDER", "export_id_disagreement")
    if first.get("record_kind") != "ledger_meta":
        C.fail("RENDER", "ledger_meta_record_kind")
    if a["coverage"]["entire_model_request"]["status"] != first["coverage"]["entire_model_request"]["status"]:
        C.fail("RENDER", "coverage_status_disagreement")
    if a["coverage"]["entire_model_request"]["reason"] != first["coverage"]["entire_model_request"]["reason"]:
        C.fail("RENDER", "coverage_reason_disagreement")
    if first["coverage"]["conservation_authority"] != a["source_summary"]["stats_interpretation"]:
        C.fail("RENDER", "conservation_authority_disagreement")
    event_lines = lines[1:1 + len(model["records"]["events"])]
    for line, event in zip(event_lines, model["records"]["events"]):
        obj = C.strict_json(line.encode("utf-8"), "ledger_line")
        if obj.get("record_ref") != event["record_ref"]:
            C.fail("RENDER", "record_ref_disagreement")
        if obj.get("export_id") != model["export_id"]:
            C.fail("RENDER", "record_export_id_disagreement")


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
