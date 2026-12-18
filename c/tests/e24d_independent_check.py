#!/usr/bin/env python3
"""E2.4D independent cross-format qualification checker.

Read-only reconciliation of the four published artifacts

  A  footage.json
  B  review.md
  C  sequence.svg
  D  ledger.jsonl

against the retained source evidence bytes and the pinned layout descriptor.

**Independence.** This module deliberately does not import or invoke the
exporter's publication verifier (`cli.cross_check` / `cli.cross_check_all`),
does not invoke the evidence decoder, model builder or any renderer, and is
not a second production validator, evidence interpretation pipeline or
publication authority. It parses the published artifacts on their own terms
and reconciles them against the source record bytes using its own minimal
descriptor-driven header reader. Nothing here can approve a publication; it
can only report agreement or disagreement.

Qualification tier: end-to-end (published artifacts reconciled against the
retained source bytes of the same subject).
"""
from __future__ import annotations

import json
import re
import struct
import sys
import xml.etree.ElementTree as ET
from pathlib import Path
from typing import Any

# Contract §7.3 required review sections, restated here rather than imported
# so that this checker does not depend on the exporter implementation.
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

INTEGER_WIDTHS = {"u8": 1, "u16": 2, "u32": 4, "u64": 8, "i32": 4, "i64": 8}
INTEGER_FORMATS = {
    "u8": "<B", "u16": "<H", "u32": "<I", "u64": "<Q",
    "i32": "<i", "i64": "<q",
}

MARK_RE = re.compile(r'<g id="mark-(\d+)">')
META_RE = re.compile(
    r"export_id=([^;]+);profile=([^;]+);classification=([^;]+);"
    r"classification_code=([^;]+);unqualified_mask=([^;]+);limitations=(.*)$")
SVG_MARK_TITLE_RE = re.compile(
    r"record_ref role=([a-z_]+) index=(\d+) offset=(\d+) length=(\d+) state=(\S+)")


class QualificationError(Exception):
    """Raised when a reconciliation check fails."""


# --------------------------------------------------------------------------
# Minimal descriptor-driven source header reader (independent of the exporter)
# --------------------------------------------------------------------------

def load_descriptor(path: str | Path) -> dict[str, Any]:
    doc = json.loads(Path(path).read_bytes().decode("utf-8"))
    if doc.get("schema") != "c30e.cctv.schema-layout/1":
        raise QualificationError("descriptor_schema")
    return doc


def _decode_scalar(kind: str, raw: bytes) -> Any:
    if kind in INTEGER_FORMATS:
        return struct.unpack(INTEGER_FORMATS[kind], raw)[0]
    if kind == "bytes":
        return raw.hex()
    if kind == "ascii":
        return raw.split(b"\x00", 1)[0].decode("ascii", "replace")
    raise QualificationError("descriptor_field_type:" + str(kind))


def decode_source_header(record: bytes, descriptor: dict[str, Any]) -> dict[str, Any]:
    """Decode the fixed event header of one source record, using only the
    pinned descriptor's own field table. This is a bounded read of published
    layout metadata, not a second evidence interpretation pipeline."""
    return decode_source_fields(record, descriptor, "header")


def decode_source_fields(record: bytes, descriptor: dict[str, Any],
                         table: str) -> dict[str, Any]:
    """Decode the named fields of one descriptor table from a source record."""
    out: dict[str, Any] = {}
    for entry in descriptor["fields"][table]:
        kind = entry["type"]
        width = INTEGER_WIDTHS.get(kind)
        if width is None:
            width = entry["width"]
        offset = entry["offset"]
        out[entry["name"]] = _decode_scalar(kind, record[offset:offset + width])
    return out


# --------------------------------------------------------------------------
# Artifact parsers (each artifact parsed on its own terms)
# --------------------------------------------------------------------------

def parse_footage(data: bytes) -> dict[str, Any]:
    return json.loads(data.decode("utf-8"))


def parse_ledger(data: bytes) -> tuple[dict[str, Any], list[dict[str, Any]],
                                      list[dict[str, Any]]]:
    lines = data.decode("utf-8").split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    if not lines:
        raise QualificationError("ledger_empty")
    parsed = []
    for index, line in enumerate(lines):
        try:
            parsed.append(json.loads(line))
        except ValueError as exc:
            raise QualificationError("ledger_line_not_json:%d" % index) from exc
    meta = parsed[0]
    if meta.get("record_kind") != "ledger_meta":
        raise QualificationError("ledger_first_line_not_meta")
    events = [item for item in parsed[1:]
              if item.get("record_kind") != "historical_attestation_summary"]
    historical = [item for item in parsed[1:]
                  if item.get("record_kind") == "historical_attestation_summary"]
    return meta, events, historical


def parse_svg(data: bytes) -> tuple[dict[str, Any], list[int], dict[str, Any]]:
    root = ET.fromstring(data.decode("utf-8"))
    if root.tag.split("}")[-1] != "svg":
        raise QualificationError("svg_root_not_svg")
    meta_text = ""
    for element in root:
        if element.tag.split("}")[-1] == "metadata":
            meta_text = (element.text or "").strip()
    marks = [int(m) for m in MARK_RE.findall(data.decode("utf-8"))]
    return {"metadata": meta_text, "root": root}, marks, {"root": root}


def parse_review(data: bytes) -> str:
    return data.decode("utf-8")


# --------------------------------------------------------------------------
# Reconciliation
# --------------------------------------------------------------------------

def _finding(results: list[dict[str, Any]], check_id: str, ok: bool,
             detail: str = "") -> None:
    results.append({"check": check_id,
                    "status": "PASS" if ok else "FAIL",
                    "detail": detail})


def reconcile(footage_bytes: bytes, review_bytes: bytes, svg_bytes: bytes,
              ledger_bytes: bytes, source_events: bytes,
              descriptor: dict[str, Any]) -> dict[str, Any]:
    """Reconcile the four artifacts against the source bytes.

    Returns a report with one finding per obligation. Raises
    QualificationError only when an artifact is structurally unreadable.
    """
    results: list[dict[str, Any]] = []
    record_size = descriptor["record_sizes"]["event"]

    footage = parse_footage(footage_bytes)
    _finding(results, "a_parses", True, "footage.json parsed as strict JSON")

    meta, ledger_events, ledger_hist = parse_ledger(ledger_bytes)
    _finding(results, "d_parses", True,
             "%d ledger lines (%d events, %d historical summaries)" % (
                 1 + len(ledger_events) + len(ledger_hist),
                 len(ledger_events), len(ledger_hist)))

    svg_info, svg_marks, _svg_raw = parse_svg(svg_bytes)
    _finding(results, "c_parses", True, "sequence.svg parsed as XML/SVG")

    review = parse_review(review_bytes)
    _finding(results, "b_parses", True, "review.md decoded as UTF-8")

    # ---- Q15/Q16: shared export identity ---------------------------------
    export_id = footage.get("export_id")
    ids = {"A": export_id, "D_meta": meta.get("export_id")}
    ids["D_lines"] = sorted({item.get("export_id") for item in ledger_events})
    match = re.search(r"export_id=([^;]+);", svg_info["metadata"])
    ids["C_meta"] = match.group(1) if match else None
    ids["B"] = export_id if export_id in review else None
    ok = (isinstance(export_id, str) and len(export_id) == 64
          and meta.get("export_id") == export_id
          and all(item.get("export_id") == export_id for item in ledger_events)
          and ids["C_meta"] == export_id
          and ids["B"] == export_id)
    _finding(results, "export_id_agreement", ok, json.dumps(
        {"A": export_id, "D_meta": meta.get("export_id"),
         "D_line_values": ids["D_lines"], "C_meta": ids["C_meta"]}))

    # ---- Q15: canonical classification and dimension masks ---------------
    canonical = footage["interpretation"]["canonical"]
    cls = canonical["classification"]
    mask = canonical["unqualified_dimensions"]
    evaluated = canonical["dimensions_evaluated"]
    dcls = meta.get("subject_classification", {})
    c_meta = svg_info["metadata"]
    ok = (dcls.get("name") == cls["name"] and dcls.get("code") == cls["code"]
          and ("classification_code=%s" % cls["code"]) in c_meta
          and ("classification=%s" % cls["name"]) in c_meta
          and ("unqualified_mask=%s" % mask) in c_meta
          and ("| Unqualified mask | %d = " % mask) in review
          and ("Canonical classification: %s (code %d)" % (cls["name"], cls["code"]))
          in review)
    _finding(results, "classification_agreement", ok, json.dumps({
        "classification": cls, "unqualified_mask": mask,
        "dimensions_evaluated": evaluated, "D": dcls}))

    # ---- Q15/Q16: record counts and ordering -----------------------------
    a_events = footage["records"]["events"]
    ok_count = (len(a_events) == meta.get("record_count")
                == len(ledger_events) == len(svg_marks))
    _finding(results, "record_count_agreement", ok_count, json.dumps({
        "A_events": len(a_events), "D_meta_record_count": meta.get("record_count"),
        "D_event_lines": len(ledger_events), "C_marks": len(svg_marks)}))

    a_order = [ev["record_ref"]["record_index"] for ev in a_events]
    d_order = [ev["record_ref"]["record_index"] for ev in ledger_events]
    # A and D carry the records in source order. C presents them as ordinal
    # marks grouped into per-forward lanes (lanes in ascending forward id,
    # records in input order inside each lane); the mark set must therefore
    # equal the A/D record set exactly, in that lane order.
    lanes: dict[Any, list[int]] = {}
    for event in a_events:
        lanes.setdefault(event["header"]["forward_id"], []).append(
            event["record_ref"]["record_index"])
    expected_c_order = [index for forward_id in sorted(lanes)
                        for index in lanes[forward_id]]
    ok_order = (a_order == d_order
                and sorted(svg_marks) == sorted(a_order)
                and svg_marks == expected_c_order)
    _finding(results, "ordering_agreement", ok_order,
             "A/D in source order; C ordinal marks cover the same records in "
             "ascending-forward lane order (%d lanes)" % len(lanes))

    # ---- Q16: every record reference resolves to actual source bytes ------
    ok_refs = True
    ref_detail: list[str] = []
    source_gpu_states: set[int] = set()
    for position, (a_event, d_event) in enumerate(zip(a_events, ledger_events)):
        a_ref = a_event["record_ref"]
        d_ref = d_event["record_ref"]
        if a_ref != d_ref:
            ok_refs = False
            ref_detail.append("index %d: A/D record_ref differ" % position)
            break
        offset = int(a_ref["byte_offset"])
        length = int(a_ref["byte_length"])
        index = int(a_ref["record_index"])
        if length != record_size:
            ok_refs = False
            ref_detail.append("index %d: byte_length %d != %d"
                              % (index, length, record_size))
            break
        if offset != index * record_size:
            ok_refs = False
            ref_detail.append("index %d: byte_offset %d inconsistent" % (index, offset))
            break
        if offset + length > len(source_events):
            ok_refs = False
            ref_detail.append("index %d: offset+length exceeds source" % index)
            break
        source_header = decode_source_header(
            source_events[offset:offset + length], descriptor)
        exported = a_event["header"]
        mismatches = []
        for name, expected in (
                ("schema_version", exported["schema_version"]),
                ("event_size", exported["event_size"]),
                ("forward_id", exported["forward_id"]),
                ("layer", exported["layer"]),
                ("validity_flags", exported["validity_flags"]),
                ("drop_epoch", exported["drop_epoch"]),
                ("producer_id", exported["producer_id"]),
                ("producer_sequence", exported["producer_sequence"]),
                ("task_id", exported["task_id"]),
                ("parent_task_id", exported["parent_task_id"]),
                ("run_id", exported["run_id_hex"]),
                ("request_id", exported["request_id_hex"])):
            if str(source_header[name]) != str(expected):
                mismatches.append("%s: source=%s exported=%s"
                                  % (name, source_header[name], expected))
        for name, key in (("event_family", "event_family"),
                          ("clock_domain", "clock_domain"),
                          ("observation_grade", "observation_grade"),
                          ("phase", "phase")):
            if source_header[name] != exported[key]["code"]:
                mismatches.append("%s.code: source=%s exported=%s"
                                  % (name, source_header[name], exported[key]["code"]))
        if str(source_header["timestamp_ns"]) != str(
                exported["recorder_reservation_timestamp"]["value_ns"]):
            mismatches.append("timestamp_ns mismatch")
        # Family-specific lifecycle state must equal the source record, and the
        # exporter may never publish a SCHEDULED GPU observation that the
        # source does not contain (contract §6.5).
        family_code = source_header["event_family"]
        record_bytes = source_events[offset:offset + length]
        if family_code == 1:
            source_state = decode_source_fields(record_bytes, descriptor,
                                                "task")["task_state"]
            published_state = a_event["payload"]["task_state"]["code"]
            if source_state != published_state:
                mismatches.append("task_state: source=%s published=%s"
                                  % (source_state, published_state))
        elif family_code == 5:
            gpu_source = decode_source_fields(record_bytes, descriptor, "gpu")
            source_state = gpu_source["gpu_state"]
            published_state = a_event["payload"]["gpu_state"]["code"]
            if source_state != published_state:
                mismatches.append("gpu_state: source=%s published=%s"
                                  % (source_state, published_state))
            if source_state == 3:
                mismatches.append("source GPU record carries SCHEDULED state")
            source_gpu_states.add(int(source_state))
        if mismatches:
            ok_refs = False
            ref_detail.append("index %d: %s" % (index, "; ".join(mismatches)))
            break
    _finding(results, "record_ref_resolution", ok_refs,
             "; ".join(ref_detail) if ref_detail else
             "all %d record references resolved to exact source bytes with "
             "matching identity and lifecycle-state fields; source GPU states "
             "observed: %s" % (len(a_events),
                               sorted(source_gpu_states) or "none"))

    # ---- Q15: fixed limitations agree across A/D/B/C --------------------
    a_limits = footage.get("limitations", [])
    d_limits = meta.get("limitations", [])
    # Markdown escapes the pipe character; compare against an unescaped view.
    review_plain = review.replace("\\", "")
    ok_limits = (a_limits == d_limits
                 and all(item in review_plain for item in a_limits)
                 and all(item in c_meta for item in a_limits))
    _finding(results, "limitations_agreement", ok_limits,
             "%d fixed limitations present in A, D, B and C" % len(a_limits))

    # ---- Q07/Q15: coverage block agrees across A, D and B ---------------
    # D carries a reduced projection of the six-layer coverage block (plus a
    # conservation-authority marker); the layers D omits are carried by B in
    # text. Every layer must therefore agree wherever it is presented.
    a_cov = footage.get("coverage", {})
    d_cov = meta.get("coverage", {})
    cov_mismatch = []
    for key, value in a_cov.items():
        if key in d_cov:
            if d_cov[key] != value:
                cov_mismatch.append("D.%s differs from A" % key)
        elif key == "missing_or_lost_admitted_evidence":
            if "Missing/lost admitted evidence: %s" % value.get(
                    "qualified_conclusion") not in review:
                cov_mismatch.append("B omits %s fact" % key)
        elif key == "operations_outside_capture_admission":
            expected = "Operations outside admission: %s — %s" % (
                value.get("status"), value.get("reason"))
            if expected not in review:
                cov_mismatch.append("B omits %s fact" % key)
        elif key == "successfully_settled_commands":
            expected = ("Observed consumed: %s | discarded: %s | error: %s | "
                        "refused: %s" % (value.get("observed_consumed"),
                                         value.get("observed_discarded"),
                                         value.get("observed_error"),
                                         value.get("observed_refused")))
            if expected not in review:
                cov_mismatch.append("B omits %s fact" % key)
        else:
            cov_mismatch.append("layer %s absent from D and B" % key)
    ok_coverage = not cov_mismatch
    _finding(results, "coverage_agreement", ok_coverage,
             "all six coverage layers agree across A, D and B" if ok_coverage
             else "; ".join(cov_mismatch))

    # ---- Q03: historical attestations are present and non-overriding -----
    a_hist = footage["interpretation"]["historical_attestations"]
    ok_hist = (len(a_hist) == len(ledger_hist)
               and all(item.get("does_not_override_canonical") is True
                       for item in ledger_hist)
               and all(item.get("does_not_override_canonical") is True
                       for item in a_hist))
    _finding(results, "historical_non_override", ok_hist,
             "%d historical attestations preserved, all non-overriding"
             % len(a_hist))

    # ---- Q06/Q09/Q15: no unsupported temporal claims --------------------
    # Contract §6.3/§6.5: GPU device intervals, clock error, a SCHEDULED
    # observation and logical-envelope occupancy must never be asserted. The
    # check is on published *semantics*, not on raw field names: raw host_*
    # fields are legitimately carried verbatim with an explicit availability.
    blob = (footage_bytes + review_bytes + svg_bytes + ledger_bytes).decode(
        "utf-8", "replace")
    temporal_problems: list[str] = []
    for event in ledger_events:
        sem = event.get("semantics", {})
        family = event["header"]["event_family"]["code"]
        payload = event.get("payload", {})
        if family == 5:
            if sem.get("gpu_execution_interval") is not None:
                temporal_problems.append("semantics gpu_execution_interval asserted")
            if sem.get("scheduled_state") is not None:
                temporal_problems.append("semantics scheduled_state asserted")
            if sem.get("duration_claim") is not None:
                temporal_problems.append("semantics duration_claim asserted")
            if sem.get("no_device_clock_claim") is not True:
                temporal_problems.append("semantics no_device_clock_claim not asserted")
            if sem.get("observed_stage_only") is not True:
                temporal_problems.append("semantics observed_stage_only not asserted")
            for name in ("gpu_start_ns", "gpu_end_ns"):
                if payload.get(name, {}).get("value_ns") is not None:
                    temporal_problems.append("%s asserted" % name)
            if payload.get("clock_error_ns", {}).get("value") is not None:
                temporal_problems.append("clock_error_ns asserted")
            if payload.get("gpu_execution_interval", {}).get("value") is not None:
                temporal_problems.append("payload gpu_execution_interval asserted")
            if payload.get("scheduled_state", {}).get("value") is not None:
                temporal_problems.append("payload scheduled_state asserted")
            if payload.get("gpu_state", {}).get("name") == "SCHEDULED":
                temporal_problems.append("SCHEDULED GPU state published")
            for name in ("host_encode_ns", "host_commit_ns", "host_scheduled_ns",
                         "host_completed_ns", "host_consumed_ns"):
                block = payload.get(name, {})
                availability = block.get("availability")
                if availability not in ("OBSERVED", "UNAVAILABLE"):
                    temporal_problems.append("%s availability %r"
                                              % (name, availability))
                elif availability == "OBSERVED" and \
                        block.get("value_ns") != block.get("raw_value"):
                    temporal_problems.append("%s value derived, not raw" % name)
        if family == 1:
            if sem.get("temporal_claim") != "none":
                temporal_problems.append("task temporal_claim asserted")
            if sem.get("logical_envelope_only") is not True:
                temporal_problems.append("task logical_envelope_only not asserted")
            elapsed = payload.get("elapsed_ns", {})
            if elapsed.get("semantic") != "logical_envelope_elapsed":
                temporal_problems.append("elapsed_ns not labelled logical envelope")
            if elapsed.get("temporal_claim") != "none":
                temporal_problems.append("elapsed_ns temporal claim asserted")
            if payload.get("scheduled_cpu_ns", {}).get("value_ns") is not None:
                temporal_problems.append("scheduled_cpu_ns asserted")
    for marker in ("critical_path_eligibility:UNKNOWN",
                   "recoverable_time_eligibility:UNKNOWN"):
        if marker not in blob:
            temporal_problems.append("%s missing from artifacts" % marker)
    for marker in ("Critical path: UNKNOWN", "Recoverable time: UNKNOWN"):
        if marker not in review:
            temporal_problems.append("%s missing from review.md" % marker)
    ok_time = not temporal_problems
    _finding(results, "no_unsupported_timing_claims", ok_time,
             "; ".join(sorted(set(temporal_problems))) if temporal_problems
             else "no device interval, clock error, SCHEDULED observation, "
                  "duration or occupancy claim present in any artifact")

    # ---- Q08: containment is not dependency ------------------------------
    ok_rel = True
    rel_detail = []
    for event in ledger_events:
        sem = event.get("semantics", {})
        if event["header"]["event_family"]["code"] == 1:
            parent = event["header"]["parent_task_id"]
            containment = sem.get("parent_containment")
            if parent != "0" and not containment:
                ok_rel = False
                rel_detail.append("parent-bearing TASK without containment fact")
                break
            if containment and containment.get("relationship_class") != \
                    "containment_not_dependency":
                ok_rel = False
                rel_detail.append("containment not labelled containment_not_dependency")
                break
    _finding(results, "relationship_containment_not_dependency", ok_rel,
             "; ".join(rel_detail) if rel_detail else
             "parent containment rendered as containment, never as dependency")

    return {
        "schema": "c30e.cctv.e24d.independent-cross-check/1",
        "checks": results,
        "passed": sum(1 for item in results if item["status"] == "PASS"),
        "failed": sum(1 for item in results if item["status"] == "FAIL"),
        "record_count": len(a_events),
        "export_id": export_id,
    }


def main(argv: list[str]) -> int:
    if len(argv) != 7:
        print("usage: e24d_independent_check.py <footage.json> <review.md> "
              "<sequence.svg> <ledger.jsonl> <events.bin> <descriptor.json>",
              file=sys.stderr)
        return 2
    report = reconcile(
        Path(argv[1]).read_bytes(), Path(argv[2]).read_bytes(),
        Path(argv[3]).read_bytes(), Path(argv[4]).read_bytes(),
        Path(argv[5]).read_bytes(), load_descriptor(argv[6]))
    print(json.dumps(report, indent=2, sort_keys=True))
    return 0 if report["failed"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
