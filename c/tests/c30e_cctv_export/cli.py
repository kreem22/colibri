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
    canonical_bytes, _canonical_sha, _ = C.read_role_file(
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
    total = sum(item[2] for item in files.values()) + len(bindings_bytes) + \
        len(descriptor_bytes) + len(canonical_bytes)
    total += sum(C.read_role_file(path, "historical", C.MAX_ATTESTATION_BYTES)[2]
                 for path in args.historical)
    if args.scope_context:
        total += C.read_role_file(args.scope_context, "scope_context", 65536)[2]
    if total > C.MAX_INPUT_TOTAL_BYTES:
        C.fail("LIMIT", "total_input_bytes")

    bindings = I.load_bindings(args.bindings)
    if bindings["descriptor"]["sha256"] != descriptor_sha:
        C.fail("AUTHORITY", "descriptor_pin_mismatch")
    desc = D.load_descriptor(args.descriptor, args.descriptor_digest, descriptor_sha)
    verified = I.verify_subject_files(bindings, args.subject, files)
    metadata = I.project_metadata(C.strict_json(files["metadata"][0], "metadata"))
    extraction = I.project_extraction(
        None if args.extraction is None else C.strict_json(files["extraction"][0], "extraction"))
    authority = I.bind_attestations(bindings, args.subject, [args.canonical_attestation],
                                    args.historical, args.scope_context)

    historical_bytes: dict[str, int] = {}
    for path in args.historical:
        data, _sha, length = C.read_role_file(path, "historical", C.MAX_ATTESTATION_BYTES)
        doc = C.strict_json(data, "historical")
        historical_bytes[doc["attestation_id"]] = length

    bundle = {
        "subject": args.subject,
        "bindings": bindings,
        "bindings_bytes": bindings_bytes,
        "bindings_sha256": bindings_sha,
        "descriptor": desc,
        "descriptor_bytes": descriptor_bytes,
        "descriptor_sha256": descriptor_sha,
        "canonical_bytes": canonical_bytes,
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
