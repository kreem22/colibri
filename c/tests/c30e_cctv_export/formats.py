"""E2.4C contract-aware verification for output B (review.md) and C (sequence.svg).

These checks are grounded in the shared interpretation model and the contract
(§7.3, §7.4, §7.6, §8, §9, §10.4). They never re-decode evidence, never parse
output A as a second interpretation source, and never recompute validator
verdicts. They reject contradictory, omitted or unexpected rendered content.
"""
from __future__ import annotations

import re
import xml.etree.ElementTree as ET
from typing import Any

from . import contract as C

MAX_REVIEW_BYTES = 67108864
MAX_SVG_BYTES = 67108864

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

REVIEW_FORBIDDEN = (
    "<script", "<html", "<img", "<iframe", "<!--", "javascript:", "http://",
    "https://", "](", "<a ", "\x00",
)

REVIEW_PATH_PATTERN = re.compile(
    r"(?<![\w.\-])/(?:Users|tmp|var|home|private|Volumes|opt|etc)(?:/|\b)")

SVG_FORBIDDEN_ELEMENTS = {
    "script", "foreignObject", "image", "animate", "animateTransform",
    "animateMotion", "set", "use", "a", "iframe", "video", "audio", "link",
    "style-link", "feImage", "textPath",
}

SVG_ALLOWED_ELEMENTS = {
    "svg", "title", "desc", "metadata", "style", "text", "rect", "circle",
    "polygon", "g",
}

SVG_ALLOWED_ATTRIBUTES = {
    "xmlns", "viewBox", "width", "height", "role", "aria-label", "id",
    "class", "x", "y", "cx", "cy", "r", "rx", "points", "fill", "stroke",
    "data-family", "data-state", "data-relation",
}

SVG_FORBIDDEN_ATTRIBUTES = {
    "href", "xlink:href", "onload", "onclick", "onerror", "begin", "dur",
    "from", "to", "values", "attributename", "type",
}

SVG_FORBIDDEN_SUBSTRINGS = ("url(", "@import", "https://", "<script",
                             "foreignObject", "javascript:")

SVG_NAMESPACE = "http://www.w3.org/2000/svg"

DIMENSION_NAMES = {
    0: "IDENTITY", 1: "SEQUENCE", 2: "LOSS", 3: "RELATIONSHIP",
    4: "CLOCK", 5: "CONSERVATION",
}


def _mask_names(mask: int) -> list[str]:
    return [DIMENSION_NAMES[i] for i in range(6) if mask & (1 << i)]


def _fail(detail: str) -> None:
    C.fail("RENDER", detail)


def check_review(model: dict[str, Any], data: bytes) -> None:
    if len(data) > MAX_REVIEW_BYTES:
        C.fail("LIMIT", "output_B_size")
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError:
        _fail("review_not_utf8")
    if "\r" in text:
        _fail("review_carriage_return")
    if not text.endswith("\n"):
        _fail("review_missing_final_newline")
    lowered = text.lower()
    for token in REVIEW_FORBIDDEN:
        if token.lower() in lowered:
            _fail("review_forbidden_content")
    if REVIEW_PATH_PATTERN.search(text):
        _fail("review_local_path")
    for section in REQUIRED_REVIEW_SECTIONS:
        if section not in text:
            _fail("review_missing_section")
    canonical = model["interpretation"]["canonical"]
    coverage = model.get("coverage", {})
    observed = coverage.get("observed_records", {})
    required_literals = [
        model["export_id"],
        C.EXPORT_PROFILE,
        canonical["classification"]["name"],
        str(canonical["classification"]["code"]),
        canonical["attestation_id"],
        "Critical path: UNKNOWN",
        "Recoverable time: UNKNOWN",
        "does_not_override_canonical",
        "Entire model request",
        "Eligible forward scope",
        "Camera-admitted command scope",
        "Observed records",
        "Successfully settled commands",
        "Outside-admission and missing/lost evidence",
        "containment is not dependency",
        "Logical envelopes are not CPU occupancy",
    ]
    for literal in required_literals:
        if literal not in text:
            _fail("review_missing_required_content")
    for name in _mask_names(canonical["unqualified_dimensions"]):
        if name not in text:
            _fail("review_missing_unqualified_name")
    for limitation in model["limitations"]:
        if limitation not in text:
            _fail("review_missing_limitation")
    for item in model["inputs"]:
        if item["sha256"] not in text:
            _fail("review_missing_input_digest")
        if str(item["byte_length"]) not in text:
            _fail("review_missing_input_length")
    count_literals = [
        str(observed.get("events")),
        str(observed.get("task_records")),
        str(observed.get("gpu_records")),
        str(observed.get("gpu_commands")),
        str(observed.get("gemv_commands")),
        str(observed.get("multi_commands")),
        str(coverage.get("camera_admitted_command_scope", {}).get("commands_admitted")),
    ]
    for literal in count_literals:
        if literal not in text:
            _fail("review_missing_count")
    commands = model["presentation_views"]["gpu_commands"]
    for command in commands:
        if command["key"] not in text:
            _fail("review_missing_command_row")
        for state in command["observed_states"]:
            if state["name"] not in text:
                _fail("review_missing_command_state")
    for item in model["interpretation"]["historical_attestations"]:
        if item["attestation_id"] not in text:
            _fail("review_missing_historical_attestation")


def check_svg(model: dict[str, Any], data: bytes) -> None:
    if len(data) > MAX_SVG_BYTES:
        C.fail("LIMIT", "output_C_size")
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError:
        _fail("svg_not_utf8")
    if "\r" in text:
        _fail("svg_carriage_return")
    if not text.endswith("\n"):
        _fail("svg_missing_final_newline")
    for token in SVG_FORBIDDEN_SUBSTRINGS:
        if token.lower() in text.lower():
            _fail("svg_forbidden_content")
    # Only the standard SVG namespace URI may appear; no external references.
    for match in re.findall(r"https?://[^\s\"'<>]+", text):
        if match != SVG_NAMESPACE:
            _fail("svg_external_reference")
    try:
        root = ET.fromstring(text)
    except ET.ParseError:
        _fail("svg_not_well_formed")
    tag_root = root.tag.split("}")[-1]
    if tag_root != "svg":
        _fail("svg_root_element")
    elements = list(root.iter())
    for element in elements:
        tag = element.tag.split("}")[-1]
        if tag.lower() in SVG_FORBIDDEN_ELEMENTS:
            _fail("svg_forbidden_element")
        if tag not in SVG_ALLOWED_ELEMENTS:
            _fail("svg_unexpected_element")
        for name, value in element.attrib.items():
            attr = name.split("}")[-1]
            if attr.lower() in SVG_FORBIDDEN_ATTRIBUTES:
                _fail("svg_forbidden_attribute")
            if attr not in SVG_ALLOWED_ATTRIBUTES:
                _fail("svg_unexpected_attribute")
            if attr.startswith("on"):
                _fail("svg_event_handler_attribute")
    canonical = model["interpretation"]["canonical"]
    required_literals = [
        "NO TIME AXIS — ORDER/LIFECYCLE VIEW ONLY",
        model["export_id"],
        C.EXPORT_PROFILE,
        canonical["classification"]["name"],
        str(canonical["unqualified_dimensions"]),
        "Critical path: UNKNOWN",
        "Recoverable time: UNKNOWN",
    ]
    for literal in required_literals:
        if literal not in text:
            _fail("svg_missing_required_content")
    for name in _mask_names(canonical["unqualified_dimensions"]):
        if name not in text:
            _fail("svg_missing_unqualified_name")
    for limitation in model["limitations"]:
        if limitation not in text:
            _fail("svg_missing_limitation")
    # Every event represented exactly once by a deterministic mark id.
    mark_ids = []
    for element in elements:
        element_id = element.attrib.get("id", "")
        if element_id.startswith("mark-"):
            mark_ids.append(element_id)
    expected = {"mark-%d" % ev["record_ref"]["record_index"]
                for ev in model["records"]["events"]}
    if len(mark_ids) != len(expected) or set(mark_ids) != expected:
        _fail("svg_event_representation")
    # No fabricated temporal semantics: no host timestamp value is rendered.
    for event in model["records"]["events"]:
        stamp = event["header"].get("recorder_reservation_timestamp", {})
        value = stamp.get("value_ns")
        if value is not None and value in text:
            _fail("svg_timestamp_rendered")
    # No fabricated temporal semantics: no scheduled state token, no interval
    # field, and every observation mark has identical fixed geometry (no bars).
    for forbidden in ("SCHEDULED", "GPU_EXECUTION_INTERVAL", "exclusive occupancy"):
        if forbidden in text:
            _fail("svg_forbidden_semantic")
    for element in elements:
        if element.attrib.get("class") == "lane":
            continue
        if element.tag.split("}")[-1] in ("rect", "circle", "polygon"):
            width = element.attrib.get("width")
            height = element.attrib.get("height")
            radius = element.attrib.get("r")
            if width not in (None, "12") or height not in (None, "12"):
                _fail("svg_bar_geometry")
            if radius not in (None, "6"):
                _fail("svg_bar_geometry")
    observed_states = set()
    for event in model["records"]["events"]:
        family = event["header"]["event_family"]["code"]
        payload = event.get("payload", {})
        if family == 1:
            observed_states.add(payload.get("task_state", {}).get("name"))
        elif family == 5:
            observed_states.add(payload.get("gpu_state", {}).get("name"))
    for element in elements:
        state = element.attrib.get("data-state")
        if state is not None and state not in observed_states:
            _fail("svg_unobserved_state")
