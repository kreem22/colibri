#!/usr/bin/env python3
"""E2.4DR1 independent cross-format qualification checker (corrected).

Read-only reconciliation of the four published artifacts

  A  footage.json
  B  review.md
  C  sequence.svg
  D  ledger.jsonl

against the retained source evidence bytes and the reviewed authority inputs.

**Independence.** This module does not import the exporter package and does
not invoke its publication verifier (`cross_check` / `cross_check_all`), the
evidence decoder, the model builder or any renderer. It is not a second
production validator, evidence interpretation pipeline or publication
authority; it can only report agreement or disagreement.

**Source-grounded expectations (E2.4DR1 F01 correction).** Every expectation
is derived from the actual source bytes and the reviewed authority inputs, not
from another artifact:

  * the export identity is recomputed from the actual input file digests using
    the documented identity derivation, so two corrupted artifacts that agree
    with each other cannot satisfy the identity obligation;
  * canonical classification, dimension masks, names, eligibility and
    completeness semantics come from the reviewed canonical attestation;
  * historical identities and non-override semantics come from the reviewed
    historical attestations;
  * per-record identity, lifecycle state and record references come from the
    source event bytes, decoded with a minimal descriptor-driven reader;
  * coverage, resource and input-binding facts are checked in their own
    context, never by an unrelated substring elsewhere in an artifact.

A semantic field is never satisfied by an unrelated occurrence elsewhere in
the artifact: Markdown facts are checked inside their own section and SVG
facts inside their own mark.
"""
from __future__ import annotations

import hashlib
import json
import re
import struct
import sys
import xml.etree.ElementTree as ET
from pathlib import Path
from typing import Any

# --------------------------------------------------------------------------
# Contract-fixed facts (restated here rather than imported, so that the
# checker does not depend on the exporter implementation).
# --------------------------------------------------------------------------

# Contract §7.3 required review sections.
REQUIRED_REVIEW_SECTIONS = (
    "# Human-Readable Footage Review",
    "## 2. Evidence Bindings",
    "## 3. Interpretation and Provenance",
    "## 4. Scope, Coverage, and Boundedness",
    "## 5. Task/Envelope and Relationship Summary",
    "## 6. GPU Lifecycle (observed stages only — no time axis, no durations)",
    "## 7. Limitations and Privacy",
    "## 8. Traceability Legend",
)

# Contract §6.7 fixed limitation codes.
FIXED_LIMITATIONS = (
    "critical_path_eligibility:UNKNOWN",
    "recoverable_time_eligibility:UNKNOWN",
    "whole_request_coverage:UNAVAILABLE",
    "gpu_device_intervals:UNAVAILABLE",
    "gpu_clock_error:UNAVAILABLE",
    "scheduled_state:UNAVAILABLE",
    "pipeline_hash:UNAVAILABLE",
    "per_dispatch_multi_chains:UNAVAILABLE",
    "parented_per_command_cpu_fallback_tasks:UNAVAILABLE",
    "caller_provenance_authentication:UNAVAILABLE",
    "async_moe_observation:UNAVAILABLE",
    "token_identity_equivalence:UNAVAILABLE",
    "full_numerical_kv_recurrent_state_equivalence:UNAVAILABLE",
    "statistically_reliable_overhead:UNAVAILABLE",
    "findings_total:UNAVAILABLE",
    "findings_truncated:UNAVAILABLE",
)

# Contract §6.6 layer 1: whole-request coverage is never established by the
# accepted profile, so the published status is fixed.
WHOLE_REQUEST_STATUS = "UNAVAILABLE"
WHOLE_REQUEST_REASON = "complete_camera_coverage_not_established"

# Contract §6.2 dimension names.
DIMENSION_NAMES = {
    0: "IDENTITY", 1: "SEQUENCE", 2: "LOSS", 3: "RELATIONSHIP",
    4: "CLOCK", 5: "CONSERVATION",
}

# Contract §6.1 / attestation result classification codes.
CLASSIFICATION_NAMES = {
    0: "INDETERMINATE", 1: "DESCRIPTIVE_INCOMPLETE",
    2: "COMPLETE_FOR_PROFILE", 3: "INVALID",
}

IDENTITY_DEFINITION = (
    "c30e.cctv.footage-export/1",
    "c30e.cctv.export-profile/1",
    "1",
    "c30e-cctv-offline-export/1.0.0",
)

INTEGER_WIDTHS = {"u8": 1, "u16": 2, "u32": 4, "u64": 8, "i32": 4, "i64": 8}
INTEGER_FORMATS = {
    "u8": "<B", "u16": "<H", "u32": "<I", "u64": "<Q",
    "i32": "<i", "i64": "<q",
}

MARK_TITLE_RE = re.compile(
    r"record_ref role=([a-z_]+) index=(\d+) offset=(\d+) length=(\d+) state=(\S+)")


class QualificationError(Exception):
    """Raised when an artifact is structurally unreadable."""


# --------------------------------------------------------------------------
# Strict JSON (duplicate keys, floats and constants rejected)
# --------------------------------------------------------------------------

def _no_duplicates(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("duplicate key")
        result[key] = value
    return result


def strict_json(data: bytes, role: str) -> Any:
    def reject_constant(name):
        raise ValueError("constant " + name)

    def reject_float(text):
        raise ValueError("float " + text)

    try:
        return json.loads(data.decode("utf-8"), object_pairs_hook=_no_duplicates,
                          parse_constant=reject_constant,
                          parse_float=reject_float)
    except (ValueError, UnicodeDecodeError) as exc:
        raise QualificationError("invalid_json:" + role) from exc


def canonical_bytes(obj: Any) -> bytes:
    return json.dumps(obj, sort_keys=True, separators=(",", ":"),
                      ensure_ascii=True, allow_nan=False).encode("utf-8")


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


# --------------------------------------------------------------------------
# Minimal descriptor-driven source reader
# --------------------------------------------------------------------------

def _decode_scalar(kind: str, raw: bytes) -> Any:
    if kind in INTEGER_FORMATS:
        return struct.unpack(INTEGER_FORMATS[kind], raw)[0]
    if kind == "bytes":
        return raw.hex()
    if kind == "ascii":
        return raw.split(b"\x00", 1)[0].decode("ascii", "replace")
    raise QualificationError("descriptor_field_type:" + str(kind))


def decode_source_fields(record: bytes, descriptor: dict[str, Any],
                         table: str) -> dict[str, Any]:
    out: dict[str, Any] = {}
    for entry in descriptor["fields"][table]:
        kind = entry["type"]
        width = INTEGER_WIDTHS.get(kind)
        if width is None:
            width = entry["width"]
        offset = entry["offset"]
        out[entry["name"]] = _decode_scalar(kind, record[offset:offset + width])
    return out


def enum_name(descriptor: dict[str, Any], domain: str, code: int) -> str:
    names = descriptor["enums"][domain]
    for key, value in names.items():
        if int(key) == code:
            return value
    return "UNKNOWN_CODE_" + str(code)


def observed_state(descriptor: dict[str, Any], record: bytes,
                   family_code: int) -> tuple[int, str]:
    """Source-grounded observed lifecycle state of one record."""
    if family_code == 1:
        fields = decode_source_fields(record, descriptor, "task")
        code = int(fields["task_state"])
        return code, enum_name(descriptor, "task_state", code)
    if family_code == 5:
        fields = decode_source_fields(record, descriptor, "gpu")
        code = int(fields["gpu_state"])
        return code, enum_name(descriptor, "gpu_state", code)
    return family_code, "FAMILY_%d" % family_code


# --------------------------------------------------------------------------
# Source evidence
# --------------------------------------------------------------------------

def build_evidence(events_path: str | Path,
                   descriptor_path: str | Path,
                   bindings_path: str | Path,
                   canonical_path: str | Path,
                   historical_paths: list[str | Path],
                   role_paths: dict[str, str | Path],
                   scope_context_path: str | Path | None = None,
                   schema: str = IDENTITY_DEFINITION[0],
                   profile: str = IDENTITY_DEFINITION[1],
                   contract_version: str = IDENTITY_DEFINITION[2],
                   exporter: str = IDENTITY_DEFINITION[3]) -> dict[str, Any]:
    """Read the reviewed authority and source inputs for source-grounded
    expectations. Nothing here touches the exporter package."""
    def read(path: str | Path) -> bytes:
        return Path(path).read_bytes()

    events = read(events_path)
    descriptor_bytes = read(descriptor_path)
    bindings_bytes = read(bindings_path)
    canonical_bytes_ = read(canonical_path)
    historical = []
    for path in historical_paths:
        data = read(path)
        doc = strict_json(data, "historical")
        historical.append({"attestation_id": doc.get("attestation_id"),
                           "bytes": data, "doc": doc})
    scope_context_bytes = None if scope_context_path is None else read(scope_context_path)
    return {
        "events": events,
        "descriptor_bytes": descriptor_bytes,
        "descriptor": strict_json(descriptor_bytes, "descriptor"),
        "bindings_bytes": bindings_bytes,
        "canonical_bytes": canonical_bytes_,
        "canonical_attestation": strict_json(canonical_bytes_, "canonical"),
        "historical": historical,
        "role_files": {role: read(path) for role, path in role_paths.items()},
        "scope_context_bytes": scope_context_bytes,
        "scope_context": (None if scope_context_bytes is None
                          else strict_json(scope_context_bytes, "scope_context")),
        "identity": {"schema": schema, "profile": profile,
                     "contract_version": contract_version, "exporter": exporter},
    }


def expected_input_bindings(evidence: dict[str, Any]) -> list[dict[str, Any]]:
    """The documented input binding list, computed from the actual bytes."""
    role_files = evidence["role_files"]
    entries: list[tuple[str, str, bytes]] = [
        ("events", "primary", evidence["events"]),
        ("manifest", "primary", role_files["manifest"]),
        ("stats", "primary", role_files["stats"]),
        ("scope", "primary", role_files["scope"]),
        ("metadata", "primary", role_files["metadata"]),
    ]
    if "extraction" in role_files:
        entries.append(("extraction", "primary", role_files["extraction"]))
    entries += [
        ("descriptor", "primary", evidence["descriptor_bytes"]),
        ("bindings", "primary", evidence["bindings_bytes"]),
        ("canonical_attestation", "primary", evidence["canonical_bytes"]),
    ]
    entries += [("historical_attestation", item["attestation_id"], item["bytes"])
                for item in evidence["historical"]]
    if evidence["scope_context_bytes"] is not None:
        context_id = (evidence.get("scope_context") or {}).get("context_id")
        entries.append(("scope_context", context_id or "scope_context",
                        evidence["scope_context_bytes"]))
    out = []
    for role, instance, data in entries:
        out.append({
            "role": role,
            "instance": instance,
            "media_type": ("application/octet-stream"
                           if role in ("events", "manifest", "stats", "scope")
                           else "application/json"),
            "byte_length": len(data),
            "sha256": sha256_bytes(data),
        })
    return out


def expected_export_id(evidence: dict[str, Any]) -> str:
    identity = evidence["identity"]
    return sha256_bytes(canonical_bytes({
        "schema": identity["schema"],
        "profile": identity["profile"],
        "contract_version": identity["contract_version"],
        "exporter": identity["exporter"],
        "inputs": expected_input_bindings(evidence),
    }))


# --------------------------------------------------------------------------
# Artifact parsers
# --------------------------------------------------------------------------

def parse_footage(data: bytes) -> dict[str, Any]:
    try:
        return strict_json(data, "footage")
    except QualificationError:
        raise


def parse_ledger(data: bytes) -> tuple[dict[str, Any], list[dict[str, Any]],
                                      list[dict[str, Any]], list[str]]:
    text = data.decode("utf-8")
    lines = text.split("\n")
    trailing_newline = bool(lines) and lines[-1] == ""
    if trailing_newline:
        lines.pop()
    parsed = []
    for index, line in enumerate(lines):
        try:
            parsed.append(strict_json(line.encode("utf-8"), "ledger:%d" % index))
        except QualificationError as exc:
            raise QualificationError("ledger_line_not_json:%d" % index) from exc
    if not parsed:
        raise QualificationError("ledger_empty")
    meta = parsed[0]
    if meta.get("record_kind") != "ledger_meta":
        raise QualificationError("ledger_first_line_not_meta")
    events = [item for item in parsed[1:]
              if item.get("record_kind") != "historical_attestation_summary"]
    historical = [item for item in parsed[1:]
                  if item.get("record_kind") == "historical_attestation_summary"]
    return meta, events, historical, lines


def parse_review(data: bytes) -> str:
    return data.decode("utf-8")


def split_sections(review: str) -> dict[str, str]:
    """Split the Markdown review into heading-scoped sections."""
    sections: dict[str, str] = {}
    current = ""
    buffer: list[str] = []
    for line in review.splitlines():
        if line.startswith("#"):
            if current:
                sections[current] = "\n".join(buffer)
            current = line.strip()
            buffer = []
        else:
            buffer.append(line)
    if current:
        sections[current] = "\n".join(buffer)
    return sections


def parse_svg_marks(data: bytes) -> list[dict[str, Any]]:
    """Parse every ordinal mark with its title and shape attributes."""
    text = data.decode("utf-8")
    root = ET.fromstring(text)
    if root.tag.split("}")[-1] != "svg":
        raise QualificationError("svg_root_not_svg")
    marks = []
    for group in root:
        if group.tag.split("}")[-1] != "g":
            continue
        identifier = group.attrib.get("id", "")
        if not identifier.startswith("mark-"):
            continue
        title = ""
        shapes = []
        for child in group:
            tag = child.tag.split("}")[-1]
            if tag == "title":
                title = (child.text or "").strip()
            elif tag in ("rect", "circle", "polygon"):
                shapes.append({"tag": tag, "attrib": dict(child.attrib)})
        marks.append({"id": identifier, "title": title, "shapes": shapes})
    return marks


def parse_svg_metadata(data: bytes) -> str:
    root = ET.fromstring(data.decode("utf-8"))
    for element in root:
        if element.tag.split("}")[-1] == "metadata":
            return (element.text or "").strip()
    raise QualificationError("svg_metadata_missing")


# --------------------------------------------------------------------------
# Reconciliation
# --------------------------------------------------------------------------

class _Report:
    def __init__(self) -> None:
        self.checks: list[dict[str, Any]] = []

    def add(self, check_id: str, ok: bool, detail: str = "") -> None:
        self.checks.append({"check": check_id,
                            "status": "PASS" if ok else "FAIL",
                            "detail": detail})

    def require(self, check_id: str, problems: list[str], ok_detail: str) -> None:
        self.add(check_id, not problems,
                 "; ".join(sorted(set(problems)))[:600] if problems else ok_detail)


def reconcile(footage_bytes: bytes, review_bytes: bytes, svg_bytes: bytes,
              ledger_bytes: bytes, evidence: dict[str, Any]) -> dict[str, Any]:
    """Reconcile the four artifacts against the source bytes and the reviewed
    authority inputs."""
    report = _Report()
    descriptor = evidence["descriptor"]
    record_size = descriptor["record_sizes"]["event"]
    source = evidence["events"]

    footage = parse_footage(footage_bytes)
    report.add("a_parses", True, "footage.json parsed as strict JSON")
    meta, ledger_events, ledger_hist, ledger_lines = parse_ledger(ledger_bytes)
    report.add("d_parses", True,
               "%d ledger lines (%d events, %d historical summaries)"
               % (len(ledger_lines), len(ledger_events), len(ledger_hist)))
    review = parse_review(review_bytes)
    report.add("b_parses", True, "review.md decoded as UTF-8")
    try:
        marks = parse_svg_marks(svg_bytes)
        svg_meta = parse_svg_metadata(svg_bytes)
        report.add("c_parses", True, "sequence.svg parsed as XML/SVG (%d marks)"
                   % len(marks))
    except (ET.ParseError, QualificationError) as exc:
        raise QualificationError("svg_not_well_formed") from exc

    # ------------------------------------------------------------------
    # Source-grounded identity
    # ------------------------------------------------------------------
    try:
        expected_id = expected_export_id(evidence)
    except Exception as exc:
        raise QualificationError("identity_derivation_failed") from exc
    report.add("export_identity_source_grounded", footage.get("export_id") == expected_id,
               "export identity recomputed from the actual input digests: %s"
               % expected_id)

    identity_values = {
        "A": footage.get("export_id"),
        "D_meta": meta.get("export_id"),
        "D_lines": sorted({item.get("export_id") for item in ledger_events}),
        "D_historical": sorted({item.get("export_id") for item in ledger_hist}),
        "C_metadata": None,
        "B": expected_id if expected_id in review else None,
    }
    match = re.search(r"export_id=([^;]+);", svg_meta)
    identity_values["C_metadata"] = match.group(1) if match else None
    identity_problems = []
    if identity_values["A"] != expected_id:
        identity_problems.append("A export identity differs from the "
                                 "source-derived identity")
    if identity_values["D_meta"] != expected_id:
        identity_problems.append("D meta export identity differs")
    if identity_values["D_lines"] != [expected_id]:
        identity_problems.append("D event line export identity differs")
    if identity_values["D_historical"] not in ([], [expected_id]):
        identity_problems.append("D historical export identity differs")
    if identity_values["C_metadata"] != expected_id:
        identity_problems.append("C metadata export identity differs")
    if identity_values["B"] != expected_id:
        identity_problems.append("B does not carry the export identity")
    report.require("export_identity_shared", identity_problems,
                   "every artifact carries the source-derived export identity")

    # ------------------------------------------------------------------
    # Source record count and order
    # ------------------------------------------------------------------
    source_count = len(source) // record_size
    if len(source) % record_size:
        report.add("source_record_alignment", False,
                   "source event file is not a whole number of records")
    else:
        report.add("source_record_alignment", True,
                   "source event file is %d records of %d bytes"
                   % (source_count, record_size))

    a_events = footage["records"]["events"]
    count_problems = []
    if len(a_events) != source_count:
        count_problems.append("A event count %d != source %d"
                              % (len(a_events), source_count))
    if meta.get("record_count") != source_count:
        count_problems.append("D meta record_count %r != source %d"
                              % (meta.get("record_count"), source_count))
    if len(ledger_events) != source_count:
        count_problems.append("D event line count %d != source %d"
                              % (len(ledger_events), source_count))
    if len(marks) != source_count:
        count_problems.append("C mark count %d != source %d"
                              % (len(marks), source_count))
    report.require("source_record_count", count_problems,
                   "every artifact carries exactly the %d source records"
                   % source_count)

    a_order = [ev["record_ref"]["record_index"] for ev in a_events]
    d_order = [ev["record_ref"]["record_index"] for ev in ledger_events]
    order_problems = []
    if a_order != list(range(source_count)):
        order_problems.append("A record order is not the source order")
    if d_order != list(range(source_count)):
        order_problems.append("D record order is not the source order")
    report.require("source_record_order", order_problems,
                   "A and D carry the source records in source order")

    # ------------------------------------------------------------------
    # Record references: role, index, offset and size
    # ------------------------------------------------------------------
    ref_problems = []
    for label, events in (("A", a_events), ("D", ledger_events)):
        for position, event in enumerate(events):
            ref = event["record_ref"]
            index = ref.get("record_index")
            offset = ref.get("byte_offset")
            length = ref.get("byte_length")
            if ref.get("role") != "events":
                ref_problems.append("%s record %s role %r is not the source role"
                                    % (label, index, ref.get("role")))
            if index != position:
                ref_problems.append("%s record position %d carries index %r"
                                    % (label, position, index))
            if length != record_size:
                ref_problems.append("%s record %s byte_length %r != %d"
                                    % (label, index, length, record_size))
            if str(offset) != str(position * record_size):
                ref_problems.append("%s record %s byte_offset %r != %d"
                                    % (label, index, offset, position * record_size))
    report.require("record_ref_role_index_offset_size", ref_problems,
                   "every record reference names the events role with the "
                   "correct index, offset and size")

    # ------------------------------------------------------------------
    # A event identity against the source bytes
    # ------------------------------------------------------------------
    identity_problems = []
    source_states: dict[int, tuple[int, str]] = {}
    source_families: dict[int, int] = {}
    for position, event in enumerate(a_events):
        record = source[position * record_size:(position + 1) * record_size]
        header = decode_source_fields(record, descriptor, "header")
        published = event["header"]
        source_states[position] = observed_state(descriptor, record,
                                                  header["event_family"])
        source_families[position] = header["event_family"]
        for name, expected in (
                ("schema_version", header["schema_version"]),
                ("event_size", header["event_size"]),
                ("forward_id", header["forward_id"]),
                ("layer", header["layer"]),
                ("validity_flags", header["validity_flags"]),
                ("drop_epoch", header["drop_epoch"]),
                ("producer_id", header["producer_id"]),
                ("producer_sequence", header["producer_sequence"]),
                ("task_id", str(header["task_id"])),
                ("parent_task_id", str(header["parent_task_id"])),
                ("run_id_hex", header["run_id"]),
                ("request_id_hex", header["request_id"])):
            if str(published.get(name)) != str(expected):
                identity_problems.append(
                    "record %d %s: source=%s published=%s"
                    % (position, name, expected, published.get(name)))
        if str(published["recorder_reservation_timestamp"]["value_ns"]) != \
                str(header["timestamp_ns"]):
            identity_problems.append("record %d timestamp_ns mismatch" % position)
        for name, key in (("event_family", "event_family"),
                          ("clock_domain", "clock_domain"),
                          ("observation_grade", "observation_grade"),
                          ("phase", "phase")):
            if published[key]["code"] != header[name]:
                identity_problems.append(
                    "record %d %s.code: source=%s published=%s"
                    % (position, name, header[name], published[key]["code"]))
    report.require("event_identity_source_grounded", identity_problems,
                   "every published event header matches the source record bytes")

    # ------------------------------------------------------------------
    # A/D agreement: header, payload, lifecycle
    # ------------------------------------------------------------------
    ad_problems = []
    if len(a_events) != len(ledger_events):
        ad_problems.append("A and D event counts differ")
    else:
        for position, (a_event, d_event) in enumerate(zip(a_events, ledger_events)):
            if a_event["header"] != d_event["header"]:
                ad_problems.append("record %d: A and D headers differ" % position)
            if a_event["payload"] != d_event["payload"]:
                ad_problems.append("record %d: A and D payloads differ" % position)
            if a_event.get("record_id") != d_event.get("record_id") and \
                    "record_id" in d_event:
                ad_problems.append("record %d: A and D record identity differ"
                                   % position)
    report.require("a_d_event_agreement", ad_problems,
                   "A and D carry identical event headers and payloads")

    lifecycle_problems = []
    for position, event in enumerate(a_events):
        code, name = source_states[position]
        family = source_families[position]
        payload = event["payload"]
        if family == 1:
            published = payload.get("task_state")
            if not isinstance(published, dict) or \
                    published.get("code") != code or published.get("name") != name:
                lifecycle_problems.append(
                    "record %d task_state: source=(%s,%s) published=%r"
                    % (position, code, name, published))
        elif family == 5:
            published = payload.get("gpu_state")
            if not isinstance(published, dict) or \
                    published.get("code") != code or published.get("name") != name:
                lifecycle_problems.append(
                    "record %d gpu_state: source=(%s,%s) published=%r"
                    % (position, code, name, published))
    report.require("event_lifecycle_source_grounded", lifecycle_problems,
                   "every published lifecycle state equals the source record state")

    # ------------------------------------------------------------------
    # SVG marks: identity, record reference and observed state
    # ------------------------------------------------------------------
    mark_problems = []
    seen_indices = []
    for mark in marks:
        identifier = mark["id"]
        suffix = identifier[len("mark-"):]
        if not suffix.isdigit():
            mark_problems.append("mark identifier %r is not an ordinal index"
                                 % identifier)
            continue
        position = int(suffix)
        seen_indices.append(position)
        if position >= source_count:
            mark_problems.append("mark %s is beyond the source records" % identifier)
            continue
        code, name = source_states[position]
        match = MARK_TITLE_RE.search(mark["title"])
        if not match:
            mark_problems.append("mark %s title carries no record reference"
                                 % identifier)
            continue
        role, index, offset, length, state = match.groups()
        if role != "events":
            mark_problems.append("mark %s record role %r is not the source role"
                                 % (identifier, role))
        if int(index) != position:
            mark_problems.append("mark %s record index %s != %d"
                                 % (identifier, index, position))
        if int(offset) != position * record_size:
            mark_problems.append("mark %s record offset %s != %d"
                                 % (identifier, offset, position * record_size))
        if int(length) != record_size:
            mark_problems.append("mark %s record length %s != %d"
                                 % (identifier, length, record_size))
        if state != name:
            mark_problems.append("mark %s observed state %r != source state %r"
                                 % (identifier, state, name))
        shape_states = [shape["attrib"].get("data-state")
                        for shape in mark["shapes"]]
        if name not in shape_states:
            mark_problems.append("mark %s shape data-state %r != source state %r"
                                 % (identifier, shape_states, name))
        shape_families = [shape["attrib"].get("data-family")
                          for shape in mark["shapes"]]
        if str(source_families[position]) not in shape_families:
            mark_problems.append("mark %s data-family %r != source family %d"
                                 % (identifier, shape_families,
                                    source_families[position]))
    if sorted(seen_indices) != list(range(source_count)):
        mark_problems.append("the mark set does not cover each source record once")
    report.require("svg_marks_source_grounded", mark_problems,
                   "every SVG mark carries its source record reference and "
                   "source-grounded observed state")

    # ------------------------------------------------------------------
    # Canonical authority: classification, masks, semantics
    # ------------------------------------------------------------------
    canonical_att = evidence["canonical_attestation"]
    result = canonical_att.get("result", {})
    authority_code = result.get("classification_code")
    authority_classification = CLASSIFICATION_NAMES.get(authority_code)
    unqualified_mask = result.get("unqualified_dimensions")
    evaluated_mask = result.get("dimensions_evaluated")
    interrupted_mask = result.get("dimensions_interrupted")

    def mask_names(mask: Any) -> list[str]:
        if not isinstance(mask, int):
            return []
        return [DIMENSION_NAMES[i] for i in range(6) if mask & (1 << i)]

    canonical = footage["interpretation"]["canonical"]
    published_class = canonical.get("classification", {})
    d_class = meta.get("subject_classification", {})
    classification_problems = []
    if published_class.get("name") != authority_classification:
        classification_problems.append("A classification %r != authority %r"
                                       % (published_class.get("name"),
                                          authority_classification))
    if published_class.get("code") != authority_code:
        classification_problems.append("A classification code %r != authority %r"
                                       % (published_class.get("code"),
                                          authority_code))
    if d_class.get("name") != authority_classification:
        classification_problems.append("D classification %r != authority %r"
                                       % (d_class.get("name"),
                                          authority_classification))
    if d_class.get("code") != authority_code:
        classification_problems.append("D classification code %r != authority %r"
                                       % (d_class.get("code"), authority_code))
    if ("classification=%s" % authority_classification) not in svg_meta:
        classification_problems.append("C metadata classification differs")
    if ("classification_code=%s" % authority_code) not in svg_meta:
        classification_problems.append("C metadata classification code differs")
    sections = split_sections(review)
    section3 = sections.get("## 3. Interpretation and Provenance", "")
    if ("Canonical classification: %s (code %s)"
            % (authority_classification, authority_code)) not in section3:
        classification_problems.append(
            "B section 3 does not carry the canonical classification")
    report.require("canonical_classification", classification_problems,
                   "canonical classification agrees with the reviewed authority "
                   "in every artifact and in the right Markdown context")

    mask_problems = []
    mask_expectations = (
        ("unqualified", unqualified_mask, "unqualified_dimensions",
         "unqualified_names", "unqualified_mask"),
        ("evaluated", evaluated_mask, "dimensions_evaluated",
         "dimensions_evaluated_names", "dimensions_evaluated_mask"),
        ("interrupted", interrupted_mask, "dimensions_interrupted",
         "dimensions_interrupted_names", "dimensions_interrupted_mask"),
    )
    for label, mask, a_key, d_names_key, d_key in mask_expectations:
        if canonical.get(a_key) != mask:
            mask_problems.append("A %s mask %r != authority %r"
                                 % (label, canonical.get(a_key), mask))
        if d_class.get(d_key) != mask:
            mask_problems.append("D %s mask %r != authority %r"
                                 % (label, d_class.get(d_key), mask))
        expected_names = mask_names(mask)
        if d_class.get(d_names_key) != expected_names:
            mask_problems.append("D %s names %r != authority %r"
                                 % (label, d_class.get(d_names_key),
                                    expected_names))
    if ("unqualified_mask=%s" % unqualified_mask) not in svg_meta:
        mask_problems.append("C metadata unqualified mask differs")
    header_section = sections.get("# Human-Readable Footage Review", "")
    for label, mask in (("Unqualified", unqualified_mask),
                        ("Evaluated", evaluated_mask),
                        ("Interrupted", interrupted_mask)):
        if ("| %s mask | %s = " % (label, mask)) not in header_section:
            mask_problems.append("B review header %s mask row differs" % label)
    report.require("dimension_masks", mask_problems,
                   "every dimension mask and mask-name list agrees with the "
                   "reviewed authority in every artifact")

    semantics_problems = []
    for name in ("completeness_established", "implemented_dimensions_valid",
                 "analysis_eligibility", "findings_written"):
        if canonical.get(name) != result.get(name):
            semantics_problems.append("A %s %r != authority %r"
                                      % (name, canonical.get(name),
                                         result.get(name)))
    if d_class.get("completeness_established") != result.get("completeness_established"):
        semantics_problems.append("D completeness_established differs")
    if d_class.get("implemented_dimensions_valid") != result.get("implemented_dimensions_valid"):
        semantics_problems.append("D implemented_dimensions_valid differs")
    if d_class.get("analysis_eligibility") != result.get("analysis_eligibility"):
        semantics_problems.append("D analysis_eligibility differs")
    if meta.get("findings_written") != result.get("findings_written"):
        semantics_problems.append("D findings_written differs")
    for name in ("findings_total", "findings_truncated"):
        if canonical.get(name) is not None:
            semantics_problems.append("A %s is not null" % name)
        if meta.get(name) is not None:
            semantics_problems.append("D %s is not null" % name)
    for name, label in (("completeness_established", "Completeness established"),
                        ("implemented_dimensions_valid", "Implemented dimensions valid"),
                        ("analysis_eligibility", "Analysis eligibility")):
        value = result.get(name)
        expected = "yes" if value is True else ("no" if value is False else str(value))
        if ("%s: %s" % (label, expected)) not in section3:
            semantics_problems.append("B section 3 %s differs" % label)
    if ("Findings written: %s" % result.get("findings_written")) not in section3:
        semantics_problems.append("B section 3 findings_written differs")
    report.require("canonical_semantics", semantics_problems,
                   "eligibility, completeness and findings semantics agree with "
                   "the reviewed authority in every artifact and context")

    # ------------------------------------------------------------------
    # Historical attestations
    # ------------------------------------------------------------------
    historical_problems = []
    authority_hist = evidence["historical"]
    a_hist = footage["interpretation"]["historical_attestations"]
    if len(ledger_hist) != len(authority_hist):
        historical_problems.append("D historical count %d != authority %d"
                                   % (len(ledger_hist), len(authority_hist)))
    if len(a_hist) != len(authority_hist):
        historical_problems.append("A historical count %d != authority %d"
                                   % (len(a_hist), len(authority_hist)))
    by_id = {item["attestation_id"]: item for item in authority_hist}
    for position, item in enumerate(ledger_hist):
        attestation_id = item.get("attestation_id")
        source_item = by_id.get(attestation_id)
        if source_item is None:
            historical_problems.append("D historical %r is not a reviewed "
                                       "attestation" % attestation_id)
            continue
        if item.get("export_id") != expected_id:
            historical_problems.append("D historical %s export identity differs"
                                       % attestation_id)
        if item.get("does_not_override_canonical") is not True:
            historical_problems.append("D historical %s does not carry "
                                       "does_not_override_canonical" % attestation_id)
        if item.get("authority") != "caller_supplied_unauthenticated":
            historical_problems.append("D historical %s authority label differs"
                                       % attestation_id)
        doc = source_item["doc"].get("result", {})
        if item.get("findings_written") != doc.get("findings_written"):
            historical_problems.append("D historical %s findings_written %r != "
                                       "authority %r"
                                       % (attestation_id,
                                          item.get("findings_written"),
                                          doc.get("findings_written")))
        expected_hist_name = CLASSIFICATION_NAMES.get(
            doc.get("classification_code"))
        published_hist = item.get("classification", {})
        if published_hist.get("code") != doc.get("classification_code") or \
                published_hist.get("name") != expected_hist_name:
            historical_problems.append(
                "D historical %s classification %r != authority code %r"
                % (attestation_id, published_hist,
                   doc.get("classification_code")))
    published_hist_ids = {item.get("attestation_id") for item in a_hist}
    if published_hist_ids != set(by_id):
        historical_problems.append("A historical identity set differs from the "
                                   "reviewed attestations")
    for item in a_hist:
        if item.get("does_not_override_canonical") is not True:
            historical_problems.append("A historical %s does not carry "
                                       "does_not_override_canonical"
                                       % item.get("attestation_id"))
    report.require("historical_identities", historical_problems,
                   "every historical attestation matches the reviewed "
                   "authority and never overrides the canonical result")

    # ------------------------------------------------------------------
    # Evidence input bindings and resource facts
    # ------------------------------------------------------------------
    binding_problems = []
    expected_bindings = expected_input_bindings(evidence)
    published_bindings = footage.get("inputs", [])
    if published_bindings != expected_bindings:
        published_map = {(item.get("role"), item.get("instance")): item
                         for item in published_bindings}
        for entry in expected_bindings:
            found = published_map.get((entry["role"], entry["instance"]))
            if found is None:
                binding_problems.append("A is missing the %s binding"
                                        % entry["role"])
            elif (found.get("byte_length"), found.get("sha256")) != \
                    (entry["byte_length"], entry["sha256"]):
                binding_problems.append("A %s binding digest/length differs"
                                        % entry["role"])
        extra = set(published_map) - {(e["role"], e["instance"])
                                      for e in expected_bindings}
        if extra:
            binding_problems.append("A carries unexpected input bindings: %s"
                                    % sorted(extra))
    if meta.get("inputs") != expected_bindings:
        binding_problems.append("D meta input bindings differ")
    report.require("evidence_input_bindings", binding_problems,
                   "every published input binding matches the actual input "
                   "file digests and lengths")

    resource_problems = []
    accounting = footage.get("resource_accounting", {})
    if accounting.get("capture_ceiling_bytes") != 67108864:
        resource_problems.append("A capture ceiling %r != 67108864"
                                 % accounting.get("capture_ceiling_bytes"))
    if accounting.get("capture_ceiling_unchanged") is not True:
        resource_problems.append("A does not record the capture ceiling as unchanged")
    if accounting.get("managed_workspace_target_bytes") != 16777216:
        resource_problems.append("A managed workspace target differs")
    estimate = accounting.get("managed_workspace_estimate_bytes")
    if not isinstance(estimate, int) or estimate <= 0:
        resource_problems.append("A managed workspace estimate is not a positive "
                                 "integer")
    elif estimate > 16777216:
        resource_problems.append("A managed workspace estimate %d exceeds the "
                                 "16 MiB target" % estimate)
    report.require("resource_facts", resource_problems,
                   "resource accounting carries the unchanged capture ceiling, "
                   "the 16 MiB managed workspace target and an estimate within it")

    # ------------------------------------------------------------------
    # Markdown: sections, classification context, coverage context
    # ------------------------------------------------------------------
    section_problems = []
    for heading in REQUIRED_REVIEW_SECTIONS:
        if heading not in sections:
            section_problems.append("missing section %r" % heading)
    report.require("markdown_sections", section_problems,
                   "all eight required review sections are present")

    coverage = footage.get("coverage", {})
    whole = coverage.get("entire_model_request", {})
    coverage_problems = []
    if whole.get("status") != WHOLE_REQUEST_STATUS:
        coverage_problems.append("A whole-request status %r != %r"
                                 % (whole.get("status"), WHOLE_REQUEST_STATUS))
    section41 = sections.get("### 4.1 Entire model request", "")
    if ("Status: %s" % WHOLE_REQUEST_STATUS) not in section41:
        coverage_problems.append("B section 4.1 whole-request status differs")
    if ("Reason: %s" % WHOLE_REQUEST_REASON) not in section41:
        coverage_problems.append("B section 4.1 whole-request reason differs")
    scope_context = evidence.get("scope_context")
    if scope_context is not None:
        context = whole.get("caller_context") or {}
        for name in ("whole_request_gpu_commands", "prefill_gpu_commands",
                     "decode_gpu_commands", "camera_admitted_gpu_commands"):
            if name in scope_context and context.get(name) != scope_context[name]:
                coverage_problems.append("A caller context %s differs from the "
                                         "supplied scope context" % name)
            if name in scope_context and \
                    str(scope_context[name]) not in section41:
                coverage_problems.append("B section 4.1 does not carry the "
                                         "supplied %s context" % name)
    observed = coverage.get("observed_records", {})
    section44 = sections.get("### 4.4 Observed records", "")
    source_counts = _source_record_counts(descriptor, source)
    for name, value in (("events", source_count),
                        ("task_records", source_counts["task_records"]),
                        ("gpu_records", source_counts["gpu_records"])):
        if observed.get(name) != value:
            coverage_problems.append("A observed_records %s %r != source %r"
                                     % (name, observed.get(name), value))
    if ("Supplied/rendered/events: %d / %d / %d" % (source_count, source_count,
                                                    source_count)) not in section44:
        coverage_problems.append("B section 4.4 record counts differ")
    if ("TASK records: %d | GPU records: %d"
            % (source_counts["task_records"], source_counts["gpu_records"])) \
            not in section44:
        coverage_problems.append("B section 4.4 family counts differ")
    settled = coverage.get("successfully_settled_commands", {})
    source_settled = _source_settlement(descriptor, source)
    if settled.get("observed_consumed") != source_settled["consumed"]:
        coverage_problems.append("A observed_consumed %r != source %r"
                                 % (settled.get("observed_consumed"),
                                    source_settled["consumed"]))
    section45 = sections.get("### 4.5 Successfully settled commands", "")
    if ("Observed consumed: %d | discarded: %d | error: %d | refused: %d"
            % (source_settled["consumed"], source_settled["discarded"],
               source_settled["error"], source_settled["refused"])) \
            not in section45:
        coverage_problems.append("B section 4.5 settlement counts differ")
    section46 = sections.get("### 4.6 Outside-admission and missing/lost evidence", "")
    outside = coverage.get("operations_outside_capture_admission", {})
    if ("Operations outside admission: %s — %s"
            % (outside.get("status"), outside.get("reason"))) not in section46:
        coverage_problems.append("B section 4.6 outside-admission facts differ")
    missing = coverage.get("missing_or_lost_admitted_evidence", {})
    if ("Missing/lost admitted evidence: %s"
            % missing.get("qualified_conclusion")) not in section46:
        coverage_problems.append("B section 4.6 missing/lost facts differ")
    report.require("markdown_coverage_context", coverage_problems,
                   "each coverage layer carries the source-grounded facts in "
                   "its own review section")

    # ------------------------------------------------------------------
    # Relationship and temporal non-fabrication
    # ------------------------------------------------------------------
    relation_problems = []
    containment = footage.get("relations", {}).get("parent_containment", [])
    source_parents = 0
    for position, event in enumerate(a_events):
        if source_families[position] != 1:
            continue
        parent = event["header"]["parent_task_id"]
        if parent == "0":
            continue
        source_parents += 1
    if len(containment) != source_parents:
        relation_problems.append("A parent containment count %d != source %d"
                                 % (len(containment), source_parents))
    for item in containment:
        if item.get("relationship_class") != "containment_not_dependency":
            relation_problems.append("containment %r is not labelled "
                                     "containment_not_dependency"
                                     % item.get("record_ref"))
        if item.get("root_semantics") != "UNPROVEN_BY_EXPORTER":
            relation_problems.append("containment %r claims root semantics"
                                     % item.get("record_ref"))
    for event in ledger_events:
        if event["header"]["event_family"]["code"] != 1:
            continue
        parent = event["header"]["parent_task_id"]
        semantics = event.get("semantics", {})
        if parent != "0" and not semantics.get("parent_containment"):
            relation_problems.append("record %d has a parent but no containment "
                                     "fact" % event["record_ref"]["record_index"])
        if parent == "0" and semantics.get("parent_containment") is not None:
            relation_problems.append("record %d has no parent but claims "
                                     "containment"
                                     % event["record_ref"]["record_index"])
    report.require("relationship_non_fabrication", relation_problems,
                   "parent containment matches the source records and is never "
                   "presented as dependency")

    temporal_problems = []
    for position, (event, ledger_event) in enumerate(zip(a_events, ledger_events)):
        family = source_families[position]
        payload = event["payload"]
        semantics = ledger_event.get("semantics", {})
        if family == 5:
            if semantics.get("gpu_execution_interval") is not None:
                temporal_problems.append("record %d asserts a GPU interval"
                                         % position)
            if semantics.get("scheduled_state") is not None:
                temporal_problems.append("record %d asserts a scheduled state"
                                         % position)
            if semantics.get("duration_claim") is not None:
                temporal_problems.append("record %d asserts a duration" % position)
            if semantics.get("no_device_clock_claim") is not True:
                temporal_problems.append("record %d does not disclaim the device "
                                         "clock" % position)
            for name in ("gpu_start_ns", "gpu_end_ns"):
                if payload.get(name, {}).get("value_ns") is not None:
                    temporal_problems.append("record %d asserts %s"
                                             % (position, name))
            if payload.get("clock_error_ns", {}).get("value") is not None:
                temporal_problems.append("record %d asserts a clock error"
                                         % position)
            if payload.get("gpu_execution_interval", {}).get("value") is not None:
                temporal_problems.append("record %d asserts a payload GPU interval"
                                         % position)
            if payload.get("scheduled_state", {}).get("value") is not None:
                temporal_problems.append("record %d asserts a payload scheduled "
                                         "state" % position)
            for name in ("host_encode_ns", "host_commit_ns", "host_scheduled_ns",
                         "host_completed_ns", "host_consumed_ns"):
                block = payload.get(name, {})
                availability = block.get("availability")
                if availability not in ("OBSERVED", "UNAVAILABLE"):
                    temporal_problems.append("record %d %s availability %r"
                                             % (position, name, availability))
                elif availability == "OBSERVED" and \
                        block.get("value_ns") != block.get("raw_value"):
                    temporal_problems.append("record %d %s value is derived, not raw"
                                             % (position, name))
        if family == 1:
            if semantics.get("temporal_claim") != "none":
                temporal_problems.append("record %d asserts a temporal claim"
                                         % position)
            if semantics.get("logical_envelope_only") is not True:
                temporal_problems.append("record %d does not disclaim occupancy"
                                         % position)
            elapsed = payload.get("elapsed_ns", {})
            if elapsed.get("semantic") != "logical_envelope_elapsed":
                temporal_problems.append("record %d elapsed_ns is not a logical "
                                         "envelope" % position)
            if payload.get("scheduled_cpu_ns", {}).get("value_ns") is not None and \
                    payload.get("scheduled_cpu_ns", {}).get("availability") != "OBSERVED":
                temporal_problems.append("record %d asserts a CPU occupancy value"
                                         % position)
    for marker in ("critical_path_eligibility:UNKNOWN",
                   "recoverable_time_eligibility:UNKNOWN"):
        if marker not in canonical_bytes(footage).decode("utf-8"):
            temporal_problems.append("%s missing from A" % marker)
    report.require("temporal_non_fabrication", temporal_problems,
                   "no device interval, clock error, scheduling observation, "
                   "duration or occupancy claim is published")

    # ------------------------------------------------------------------
    # Fixed limitations
    # ------------------------------------------------------------------
    limitation_problems = []
    expected_limitations = sorted(set(FIXED_LIMITATIONS) | set(
        canonical_att.get("limitations", [])))
    published_limitations = footage.get("limitations", [])
    if published_limitations != expected_limitations:
        limitation_problems.append("A limitations differ from the fixed and "
                                   "attestation-derived set")
    if meta.get("limitations") != expected_limitations:
        limitation_problems.append("D meta limitations differ")
    for item in expected_limitations:
        if item not in svg_meta:
            limitation_problems.append("C metadata omits %r" % item)
    section7 = sections.get("## 7. Limitations and Privacy", "")
    for item in expected_limitations:
        if item not in section7:
            limitation_problems.append("B section 7 omits %r" % item)
    report.require("fixed_limitations", limitation_problems,
                   "every fixed and attestation-derived limitation is present "
                   "in every artifact and in the review limitations section")

    failed = sum(1 for item in report.checks if item["status"] != "PASS")
    return {
        "schema": "c30e.cctv.e24dr1.independent-cross-check/1",
        "checks": report.checks,
        "check_count": len(report.checks),
        "passed": len(report.checks) - failed,
        "failed": failed,
        "record_count": len(a_events),
        "export_id": footage.get("export_id"),
        "source_grounded_export_id": expected_id,
    }


def _source_record_counts(descriptor: dict[str, Any], source: bytes) -> dict[str, int]:
    size = descriptor["record_sizes"]["event"]
    counts = {"task_records": 0, "gpu_records": 0}
    for position in range(len(source) // size):
        record = source[position * size:(position + 1) * size]
        family = decode_source_fields(record, descriptor, "header")["event_family"]
        if family == 1:
            counts["task_records"] += 1
        elif family == 5:
            counts["gpu_records"] += 1
    return counts


def _source_settlement(descriptor: dict[str, Any], source: bytes) -> dict[str, int]:
    """Settlement counts derived from the source records: a command counts as
    settled only when a literal CONSUMED / DISCARDED / ERROR / REFUSED record
    exists. Completion is never treated as settlement."""
    size = descriptor["record_sizes"]["event"]
    settled = {"consumed": 0, "discarded": 0, "error": 0, "refused": 0}
    commands: dict[tuple, set[str]] = {}
    for position in range(len(source) // size):
        record = source[position * size:(position + 1) * size]
        header = decode_source_fields(record, descriptor, "header")
        if header["event_family"] != 5:
            continue
        fields = decode_source_fields(record, descriptor, "gpu")
        key = (header["forward_id"], header["task_id"], fields["device_id"],
               fields["queue_id"], fields["command_id"], fields["encoder_id"],
               fields["dispatch_id"])
        commands.setdefault(key, set()).add(
            enum_name(descriptor, "gpu_state", int(fields["gpu_state"])))
    for states in commands.values():
        if "CONSUMED" in states:
            settled["consumed"] += 1
        if "DISCARDED" in states:
            settled["discarded"] += 1
        if "ERROR" in states:
            settled["error"] += 1
        if "REFUSED" in states:
            settled["refused"] += 1
    return settled


def main(argv: list[str]) -> int:
    if len(argv) < 2:
        print("usage: e24d_independent_check.py <evidence.json>",
              file=sys.stderr)
        return 2
    spec = json.loads(Path(argv[1]).read_bytes().decode("utf-8"))
    evidence = build_evidence(
        events_path=spec["events"],
        descriptor_path=spec["descriptor"],
        bindings_path=spec["bindings"],
        canonical_path=spec["canonical"],
        historical_paths=spec.get("historical", []),
        role_paths=spec["role_files"],
        scope_context_path=spec.get("scope_context"),
        schema=spec.get("schema", IDENTITY_DEFINITION[0]),
        profile=spec.get("profile", IDENTITY_DEFINITION[1]),
        contract_version=spec.get("contract_version", IDENTITY_DEFINITION[2]),
        exporter=spec.get("exporter", IDENTITY_DEFINITION[3]))
    out = Path(spec["out"])
    report = reconcile(
        (out / "footage.json").read_bytes(),
        (out / "review.md").read_bytes(),
        (out / "sequence.svg").read_bytes(),
        (out / "ledger.jsonl").read_bytes(),
        evidence)
    print(json.dumps(report, indent=2, sort_keys=True))
    return 0 if report["failed"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
