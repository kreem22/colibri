"""Strict, reviewed layout descriptor loading and bounded field decoding."""
from __future__ import annotations

import re
import struct
from typing import Any

from . import contract as C

WIDTHS = {"u8": 1, "u16": 2, "u32": 4, "u64": 8, "i32": 4, "i64": 8}
UNPACK = {"u8": "<B", "u16": "<H", "u32": "<I", "u64": "<Q",
          "i32": "<i", "i64": "<q"}
ASCII_RE = re.compile(r"^[A-Za-z0-9_.:+/ \-]*$")

FAMILY_TABLES = {
    1: "task", 2: "edge", 3: "cpu", 4: "sync", 5: "gpu", 6: "resource",
    7: "observer", 8: "phase", 9: "request",
}
REQUIRED_SIZES = {
    "event": 512, "header": 96, "manifest": 120, "stats": 160, "scope": 36,
    "evidence": 496, "task": 216, "edge": 180, "cpu": 200, "sync": 120,
    "gpu": 328, "resource": 248, "observer": 176, "phase": 120, "request": 128,
}


def verify_detached(digest_path: str, name: str, expected: str) -> None:
    data, _sha, length = C.read_role_file(digest_path, "detached_digest", 1024)
    if length > 200:
        C.fail("STRUCTURAL", "detached_digest:malformed")
    try:
        line = data.decode("ascii").strip()
    except UnicodeDecodeError:
        C.fail("STRUCTURAL", "detached_digest:non_ascii")
    parts = line.split()
    if len(parts) != 2 or parts[1] != name or not re.fullmatch(r"[0-9a-f]{64}", parts[0]):
        C.fail("STRUCTURAL", "detached_digest:malformed")
    if parts[0] != expected:
        C.fail("AUTHORITY", "detached_digest_mismatch")


def validate_descriptor(doc: Any) -> dict[str, Any]:
    if not isinstance(doc, dict):
        C.fail("STRUCTURAL", "descriptor_not_object")
    if doc.get("schema") != "c30e.cctv.schema-layout/1":
        C.fail("STRUCTURAL", "descriptor_schema")
    if doc.get("descriptor_id") != "arm64-darwin-c30e-cctv-v1-logical/1":
        C.fail("AUTHORITY", "descriptor_id_unsupported")
    if doc.get("schema_version") != 1 or doc.get("schema_string") != "c30e-cctv/v1":
        C.fail("AUTHORITY", "descriptor_schema_revision")
    if doc.get("abi") != "arm64-darwin" or doc.get("endianness") != "little":
        C.fail("AUTHORITY", "descriptor_abi_unsupported")
    if doc.get("extraction_format") != "c30e-m5br1-logical-evidence-v1":
        C.fail("AUTHORITY", "descriptor_extraction_format")
    if doc.get("subject_profile") != C.CAMERA_PROFILE:
        C.fail("AUTHORITY", "descriptor_profile_unsupported")
    if doc.get("record_sizes") != REQUIRED_SIZES:
        C.fail("STRUCTURAL", "descriptor_record_sizes")
    invariants = doc.get("profile_invariants")
    if invariants != {"planned_bound_events": 965, "gpu_cap_per_forward": 16,
                      "forward_limit": 2, "max_producers": 1,
                      "capture_byte_ceiling": 67108864}:
        C.fail("AUTHORITY", "descriptor_profile_invariants")
    enums = doc.get("enums")
    if not isinstance(enums, dict):
        C.fail("STRUCTURAL", "descriptor_enums")
    for domain, mapping in enums.items():
        if not isinstance(mapping, dict):
            C.fail("STRUCTURAL", "descriptor_enum_domain:" + str(domain))
        for key, value in mapping.items():
            if not re.fullmatch(r"[0-9]+", str(key)) or not isinstance(value, str):
                C.fail("STRUCTURAL", "descriptor_enum_entry:" + str(domain))
    policy = doc.get("label_policy")
    if not isinstance(policy, dict) or not all(isinstance(v, list) for v in policy.values()):
        C.fail("STRUCTURAL", "descriptor_label_policy")
    fields = doc.get("fields")
    if not isinstance(fields, dict):
        C.fail("STRUCTURAL", "descriptor_fields")
    for table, entries in fields.items():
        size = REQUIRED_SIZES.get(table)
        if size is None or not isinstance(entries, list):
            C.fail("STRUCTURAL", "descriptor_field_table:" + str(table))
        names: set[str] = set()
        occupied: list[tuple[int, int]] = []
        for entry in entries:
            if not isinstance(entry, dict):
                C.fail("STRUCTURAL", "descriptor_field_entry")
            name = entry.get("name")
            offset = entry.get("offset")
            kind = entry.get("type")
            if not isinstance(name, str) or name in names:
                C.fail("STRUCTURAL", "descriptor_field_name")
            names.add(name)
            if not isinstance(offset, int) or isinstance(offset, bool) or offset < 0:
                C.fail("STRUCTURAL", "descriptor_field_offset")
            if kind in WIDTHS:
                width = WIDTHS[kind]
            elif kind in ("bytes", "ascii"):
                width = entry.get("width")
                if not isinstance(width, int) or width <= 0 or width > 64:
                    C.fail("STRUCTURAL", "descriptor_field_width")
            else:
                C.fail("STRUCTURAL", "descriptor_field_type:" + str(kind))
            if entry.get("count") not in (None, 2):
                C.fail("STRUCTURAL", "descriptor_field_count")
            end = offset + width * (2 if entry.get("count") == 2 else 1)
            if end > size:
                C.fail("STRUCTURAL", "descriptor_field_out_of_range:" + name)
            occupied.append((offset, end))
            if "enum" in entry and entry["enum"] not in enums:
                C.fail("STRUCTURAL", "descriptor_field_enum:" + name)
            if "label_policy" in entry and entry["label_policy"] not in policy:
                C.fail("STRUCTURAL", "descriptor_field_label_policy:" + name)
        occupied.sort()
        for (a0, a1), (b0, b1) in zip(occupied, occupied[1:]):
            if b0 < a1:
                C.fail("STRUCTURAL", "descriptor_field_overlap:" + str((a0, b0)))
    return doc


def load_descriptor_bytes(data: bytes, expected_sha: str, digest_path: str) -> dict[str, Any]:
    sha = C.sha256_bytes(data)
    if sha != expected_sha:
        C.fail("AUTHORITY", "descriptor_pin_mismatch")
    verify_detached(digest_path, "c30e-cctv-v1-arm64-darwin-logical.json", sha)
    doc = C.strict_json(data, "descriptor")
    return validate_descriptor(doc)


def load_descriptor(path: str, digest_path: str, expected_sha: str) -> dict[str, Any]:
    data, sha, length = C.read_role_file(path, "descriptor", C.MAX_DESCRIPTOR_BYTES)
    if sha != expected_sha:
        C.fail("AUTHORITY", "descriptor_pin_mismatch")
    verify_detached(digest_path, path.rsplit("/", 1)[-1], sha)
    doc = C.strict_json(data, "descriptor")
    return validate_descriptor(doc)


def _ascii_field(entry: dict[str, Any], raw: bytes, desc: dict[str, Any]) -> str:
    nul = raw.find(b"\x00")
    value = raw if nul < 0 else raw[:nul]
    if nul >= 0 and any(byte != 0 for byte in raw[nul + 1:]):
        C.fail("STRUCTURAL", "ascii_trailing_bytes")
    try:
        text = value.decode("ascii")
    except UnicodeDecodeError:
        C.fail("STRUCTURAL", "ascii_invalid")
    if not ASCII_RE.fullmatch(text):
        C.fail("PRIVACY", "ascii_control_or_markup")
    if "fixed_value" in entry and text != entry["fixed_value"]:
        C.fail("STRUCTURAL", "ascii_fixed_value")
    policy_name = entry.get("label_policy")
    if policy_name is not None and text not in desc["label_policy"][policy_name]:
        C.fail("PRIVACY", "label_not_in_source_policy:" + policy_name)
    return text


def decode_fields(desc: dict[str, Any], table: str, blob: bytes,
                  base: int = 0) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for entry in desc["fields"][table]:
        offset = base + entry["offset"]
        kind = entry["type"]
        if kind in WIDTHS:
            if offset + WIDTHS[kind] > len(blob):
                C.fail("STRUCTURAL", "decode_out_of_bounds:" + entry["name"])
            value = struct.unpack_from(UNPACK[kind], blob, offset)[0]
        elif kind == "bytes":
            width = entry["width"]
            if offset + width > len(blob):
                C.fail("STRUCTURAL", "decode_out_of_bounds:" + entry["name"])
            result[entry["name"]] = blob[offset:offset + width].hex()
            continue
        else:
            width = entry["width"]
            if offset + width > len(blob):
                C.fail("STRUCTURAL", "decode_out_of_bounds:" + entry["name"])
            result[entry["name"]] = _ascii_field(entry, blob[offset:offset + width], desc)
            continue
        if "enum" in entry:
            names = {int(k): v for k, v in desc["enums"][entry["enum"]].items()}
            result[entry["name"]] = C.enum_obj(int(value), names)
        elif kind in ("u64", "i64"):
            result[entry["name"]] = (C.u64 if kind == "u64" else C.i64)(value, entry["name"])
        else:
            result[entry["name"]] = value
        if entry.get("count") == 2:
            second = offset + WIDTHS[kind]
            if second + WIDTHS[kind] > len(blob):
                C.fail("STRUCTURAL", "decode_out_of_bounds:" + entry["name"])
            extra = struct.unpack_from(UNPACK[kind], blob, second)[0]
            result[entry["name"]] = [value, extra]
    return result
