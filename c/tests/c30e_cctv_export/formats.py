"""E2.4C/E2.4CR1 contract-aware verification for output B (review.md) and C (sequence.svg).

Root-cause correction (E2.4CR1): the previous verifier relied predominantly
on substring presence, global state membership and mark identities, which did
not establish complete agreement between the rendered artifact and the
canonical source model. Independent review mutations F01-F05 (contradictory
coverage status, appended raw HTML, per-mark state substitution, per-mark
record-reference corruption, out-of-canvas mark placement) were each
incorrectly accepted.

This verifier now establishes complete, deterministic output integrity using
independently grounded structural and semantic assertions:

- Output B: the expected projection is reconstructed line-by-line from the
  single canonical model following the contract fixed template (§7.3), and
  compared against the artifact line-by-line. Every value is bound to its
  own semantic context (its template line), so an unrelated occurrence of a
  correct value elsewhere cannot satisfy a field. Added, omitted or
  contradictory content fails. Any raw "<" is rejected (contract forbids raw
  HTML entirely; escaped entities are the only permitted form).
- Output C: the SVG tree is parsed and every mark is verified against its
  own source event (record index, byte offset, byte length, family, observed
  state, containment relation), the mark sequence is verified against the
  deterministic lane/ordinal placement derived from the model, all geometry
  is verified inside the declared viewBox, and every text/metadata/title
  element is verified against model-grounded expected content.

Like the accepted E2.4BR3R1 ledger gate, expectations are constructed
independently from the canonical model; the renderer is never re-executed as
an oracle, no second evidence decoder or interpretation pipeline is
introduced, and validator verdicts are never recomputed.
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

# Deterministic placement contract (§7.4): ordinal grid, 60 columns per row,
# 16px column/row steps, 12x12 marks (radius 6 for circles).
SVG_COLUMNS_PER_ROW = 60
SVG_COLUMN_STEP = 16
SVG_ROW_STEP = 16

DIMENSION_NAMES = {
    0: "IDENTITY", 1: "SEQUENCE", 2: "LOSS", 3: "RELATIONSHIP",
    4: "CLOCK", 5: "CONSERVATION",
}

REVIEW_DISCLAIMER = ("Offline evidence rendering — not a new validation "
                     "or performance verdict.")
REVIEW_PRIVACY_NOTICE = (
    "Privacy notice: this export renders only allowlisted, digest-bound "
    "evidence. It contains no raw prompts, request bytes, environment "
    "values, credentials, addresses or arbitrary logs. Historical "
    "attestations are caller-supplied unauthenticated integrity-bound "
    "assertions and are never promoted to fact. No live model, recorder, "
    "network or debugging service is accessed; no raw HTML, scripts or "
    "links are emitted.")
REVIEW_NO_OVERRIDE_LINE = (
    "No historical attestation overrides the canonical result; every "
    "historical item carries does_not_override_canonical: true.")
REVIEW_COVERAGE_NOTE = (
    "Note: coverage rows summarize what was observed within the bounded "
    "admission. Covered units represent command geometry, not time or "
    "useful work.")
REVIEW_LEGEND_LINES = (
    "- `record_ref` = explicit mapping of rendered rows/marks back to exact "
    "`events` input bytes: `role`, `record_index`, `byte_offset`, "
    "`byte_length`.",
    "- Grouped rows (tasks, GPU commands) list all constituent refs in "
    "input order.",
    "- Historical attestations are separate lines and do not override "
    "canonical classification; 889 canonical remains INDETERMINATE mask 9.",
    "- No time axis, no durations, no SCHEDULED, no occupancy claims.",
)

SVG_TITLE_TEXT = "NO TIME AXIS - ORDER/LIFECYCLE VIEW ONLY"
SVG_HEADING_TEXT = "NO TIME AXIS — ORDER/LIFECYCLE VIEW ONLY"
SVG_DESC_TEXT = (
    "Deterministic static order/lifecycle plate derived from the shared "
    "export model. Ordinal order view only; no time-derived geometry and "
    "no occupancy claim.")
SVG_LEGEND_LABELS = (
    "TASK observation (square)",
    "GPU command lifecycle observation (circle)",
    "other family observation (rectangle)",
    "parent containment (triangle; not dependency)",
    "dependency/relationship evidence (diamond)",
)
SVG_TRACEABILITY_LINES = (
    "Traceability: mark id mark-[record_index] resolves to record_ref "
    "(role, record_index, byte_offset, byte_length) in footage.json; every "
    "supplied event is represented exactly once.",
    "No inference about unobserved periods; no exclusive residency claim; "
    "no device interval; no scheduled state; no bar lengths; no time axis.",
)


def _mask_names(mask: int) -> list[str]:
    return [DIMENSION_NAMES[i] for i in range(6) if mask & (1 << i)]


def _fail(detail: str) -> None:
    C.fail("RENDER", detail)


# --------------------------------------------------------------------------
# Markdown escaping policy (contract §7.3). Independent implementation of
# the same policy the template must follow; used to bind expected values.
# --------------------------------------------------------------------------

def _esc(value: Any) -> str:
    s = str(value)
    s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    s = s.replace("`", "&#96;").replace("[", "&#91;").replace("]", "&#93;")
    s = s.replace("\\", "\\\\").replace("|", "\\|")
    s = s.replace("\n", "&#10;").replace("\r", "&#13;")
    return s


def _code(value: Any) -> str:
    s = str(value)
    s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    s = s.replace("`", "&#96;").replace("\n", "&#10;").replace("\r", "&#13;")
    return "`" + s + "`"


def _xml_escape(value: Any) -> str:
    s = str(value)
    s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    s = s.replace('"', "&quot;").replace("'", "&apos;")
    return s


# --------------------------------------------------------------------------
# Output B: review.md
# --------------------------------------------------------------------------

def _mask_cell(mask: int) -> str:
    return _esc("|".join(_mask_names(mask))) or "_none_"


def _expected_review_lines(model: dict[str, Any]) -> list[str]:
    """Reconstruct the contract-required B projection from the canonical
    model. Every line is grounded in model fields or fixed contract text;
    no renderer execution is involved."""
    canonical = model["interpretation"]["canonical"]
    historical = model["interpretation"]["historical_attestations"]
    coverage = model.get("coverage", {})
    tasks = model["presentation_views"]["tasks"]
    commands = model["presentation_views"]["gpu_commands"]
    parent_containment = model["relations"]["parent_containment"]
    ec = coverage.get("entire_model_request", {})
    ctx = ec.get("caller_context")

    out: list[str] = []
    A = out.append

    # Section 1: identity, classification, masks, unknowns.
    A("# Human-Readable Footage Review")
    A("")
    A(REVIEW_DISCLAIMER)
    A("")
    A("| Field | Value |")
    A("| --- | --- |")
    A("| Export identity | " + _code(model["export_id"]) + " |")
    A("| Profile | " + _code(C.EXPORT_PROFILE) + " |")
    A("| Camera profile | " + _code(C.CAMERA_PROFILE) + " |")
    A("| Subject | " + _esc(model["subject"]) + " |")
    A("| Canonical classification | " +
      _esc(canonical["classification"]["name"]) + " (code " +
      str(canonical["classification"]["code"]) + ") |")
    A("| Unqualified mask | " + str(canonical["unqualified_dimensions"]) +
      " = " + _mask_cell(canonical["unqualified_dimensions"]) + " |")
    A("| Evaluated mask | " + str(canonical["dimensions_evaluated"]) +
      " = " + _mask_cell(canonical["dimensions_evaluated"]) + " |")
    A("| Interrupted mask | " + str(canonical["dimensions_interrupted"]) +
      " = " + _mask_cell(canonical["dimensions_interrupted"]) + " |")
    A("| Critical path: UNKNOWN")
    A("| Recoverable time: UNKNOWN")
    A("| Historical attestations | " + str(len(historical)) +
      " (none override canonical) |")
    A("")

    # Section 2: evidence bindings.
    A("## 2. Evidence Bindings")
    A("")
    A("| Role | Instance | Media type | Bytes | SHA-256 |")
    A("| --- | --- | --- | --- | --- |")
    for item in model["inputs"]:
        A("| " + _esc(item["role"]) + " | " + _esc(item["instance"]) + " | " +
          _esc(item.get("media_type", "")) + " | " + str(item["byte_length"]) +
          " | " + _code(item["sha256"]) + " |")
    A("")
    A("Layout descriptor ID: " +
      _code(model["source_summary"]["descriptor"]["descriptor_id"]))
    A("")

    # Section 3: interpretation and provenance.
    A("## 3. Interpretation and Provenance")
    A("")
    A("Canonical attestation instance: " + _code(canonical["attestation_id"]))
    A("Canonical authority: " + _code(canonical["authority"]))
    A("Canonical classification: " + _esc(canonical["classification"]["name"]) +
      " (code " + str(canonical["classification"]["code"]) + ")")
    A("Findings written: " + str(canonical["findings_written"]))
    A("Findings total: UNKNOWN (not printed by driver)")
    A("Findings truncated: UNKNOWN (not printed by driver)")
    A("Findings detail available: " +
      ("yes" if canonical["findings_detail_available"] else "no"))
    A("Implemented dimensions valid: " +
      ("yes" if canonical["implemented_dimensions_valid"] else "no"))
    A("Completeness established: " +
      ("yes" if canonical["completeness_established"] else "no"))
    A("Analysis eligibility: " + _esc(str(canonical["analysis_eligibility"])))
    A("Source artifact: " +
      _esc(str(canonical["source_artifact"].get("logical_name"))) +
      " (sha256 " + _code(str(canonical["source_artifact"].get("sha256"))) + ")")
    A("")
    A("Historical attestations (must not override canonical):")
    A("")
    A(REVIEW_NO_OVERRIDE_LINE)
    A("")
    for item in historical:
        A("- " + _code(item["attestation_id"]) + " — classification " +
          _esc(item["classification"]["name"]) + " (code " +
          str(item["classification"]["code"]) + "), findings_written " +
          str(item["findings_written"]) + ", authority " +
          _code(item["authority"]) + ", does_not_override_canonical: true")
    A("")

    # Section 4: six coverage layers.
    A("## 4. Scope, Coverage, and Boundedness")
    A("")
    A("### 4.1 Entire model request")
    A("Status: " + _esc(str(ec.get("status"))))
    A("Reason: " + _esc(str(ec.get("reason"))))
    if ctx:
        A("Supplied external caller context: whole_request_gpu_commands " +
          str(ctx.get("whole_request_gpu_commands")) + ", prefill_gpu_commands " +
          str(ctx.get("prefill_gpu_commands")) + ", decode_gpu_commands " +
          str(ctx.get("decode_gpu_commands")) + ", camera_admitted_gpu_commands " +
          str(ctx.get("camera_admitted_gpu_commands")) +
          " — separate supplied assertion, not camera-derived coverage")
    A("")
    A("### 4.2 Eligible forward scope")
    efs = coverage.get("eligible_forward_scope", {})
    A("Status: " + _esc(str(efs.get("status"))))
    A("Declared forward limit: " + str(efs.get("declared_forward_limit")))
    A("Selected forward count: " + str(efs.get("selected_forward_count")))
    A("Selected forward IDs: " +
      ", ".join(str(i) for i in efs.get("selected_forward_ids", [])))
    A("Intentional exclusions: " + str(efs.get("intentional_exclusions")))
    A("")
    A("### 4.3 Camera-admitted command scope")
    cacs = coverage.get("camera_admitted_command_scope", {})
    A("Status: " + _esc(str(cacs.get("status"))))
    A("Cap per forward: " + str(cacs.get("cap_per_forward")))
    A("Commands admitted: " + str(cacs.get("commands_admitted")))
    A("")
    A("### 4.4 Observed records")
    obs = coverage.get("observed_records", {})
    A("Supplied/rendered/events: " + str(obs.get("supplied_event_count")) +
      " / " + str(obs.get("rendered_event_count")) + " / " + str(obs.get("events")))
    A("TASK records: " + str(obs.get("task_records")) + " | GPU records: " +
      str(obs.get("gpu_records")))
    A("Distinct task-family IDs: " + str(obs.get("distinct_task_family_ids")) +
      " | Distinct GPU command task IDs: " +
      str(obs.get("distinct_gpu_command_task_ids")) + " | Union task IDs: " +
      str(obs.get("distinct_union_task_ids")))
    A("GPU commands: " + str(obs.get("gpu_commands")) + " (GEMV " +
      str(obs.get("gemv_commands")) + " / MULTI " + str(obs.get("multi_commands")) + ")")
    A("Task records with parent: " + str(obs.get("task_records_with_parent")))
    A("")
    A("### 4.5 Successfully settled commands")
    ssc = coverage.get("successfully_settled_commands", {})
    A("Observed consumed: " + str(ssc.get("observed_consumed")) +
      " | discarded: " + str(ssc.get("observed_discarded")) +
      " | error: " + str(ssc.get("observed_error")) +
      " | refused: " + str(ssc.get("observed_refused")))
    A("")
    A("### 4.6 Outside-admission and missing/lost evidence")
    A("Operations outside admission: " +
      _esc(str(coverage.get("operations_outside_capture_admission", {}).get("status"))) +
      " — " +
      _esc(str(coverage.get("operations_outside_capture_admission", {}).get("reason"))))
    A("Missing/lost admitted evidence: " +
      _esc(str(coverage.get("missing_or_lost_admitted_evidence", {}).get("qualified_conclusion"))))
    A("")

    # Section 5: task/envelope and relationship summary.
    A("## 5. Task/Envelope and Relationship Summary")
    A("")
    A("Tasks (presentation groupings, source-derived): " + str(len(tasks)))
    task_states: dict[str, int] = {}
    for task in tasks:
        for state in task["observed_states"]:
            key = state["name"]
            task_states[key] = task_states.get(key, 0) + 1
    A("Observed task state counts (per task grouping, source-derived):")
    for key, value in sorted(task_states.items()):
        A("- " + _esc(key) + ": " + str(value))
    A("")
    A("Parent containment records: " + str(len(parent_containment)) +
      " — containment is not dependency; no transitive closure is implied.")
    A("Logical envelopes are not CPU occupancy.")
    A("Dependency edges (observed): " + str(len(model["relations"]["dependency_edges"])))
    A("")

    # Section 6: per-command GPU lifecycle table.
    A("## 6. GPU Lifecycle (observed stages only — no time axis, no durations)")
    A("")
    A("| Command key | Task ID | Forward | Device | Queue | Command | Encoder | Dispatch | Labels | Observed states | Refs |")
    A("| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |")
    for cmd in commands:
        states = ", ".join(st["name"] for st in cmd["observed_states"])
        labels = ", ".join(cmd["pipeline_labels"])
        refs = ", ".join(str(r["record_index"]) for r in cmd["record_refs"])
        A("| " + _code(cmd["key"]) + " | " + _esc(str(cmd["task_id"])) + " | " +
          str(cmd["forward_id"]) + " | " + _esc(str(cmd["device_id"])) + " | " +
          _esc(str(cmd["queue_id"])) + " | " + _esc(str(cmd["command_id"])) +
          " | " + _esc(str(cmd["encoder_id"])) + " | " + _esc(str(cmd["dispatch_id"])) +
          " | " + _esc(labels) + " | " + _esc(states) + " | " + _esc(refs) + " |")
    A("")
    A(REVIEW_COVERAGE_NOTE)
    A("")

    # Section 7: limitations and privacy.
    A("## 7. Limitations and Privacy")
    A("")
    for limitation in model["limitations"]:
        A("- " + _esc(limitation))
    A("")
    A(REVIEW_PRIVACY_NOTICE)
    A("")

    # Section 8: traceability legend. The document's final newline is the
    # renderer's trailing join separator, not an additional blank line.
    A("## 8. Traceability Legend")
    A("")
    for line in REVIEW_LEGEND_LINES:
        A(line)
    return out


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
    # Contract privacy policy: no raw HTML at all. Every "<" must appear only
    # in escaped entity form; any raw tag open/close/comment is unauthorized.
    if "<" in text:
        _fail("review_raw_html")
    lowered = text.lower()
    for token in REVIEW_FORBIDDEN:
        if token.lower() in lowered:
            _fail("review_forbidden_content")
    if REVIEW_PATH_PATTERN.search(text):
        _fail("review_local_path")

    # Complete line-by-line agreement with the model-grounded projection.
    actual_lines = text.split("\n")
    if actual_lines and actual_lines[-1] == "":
        actual_lines = actual_lines[:-1]
    expected_lines = _expected_review_lines(model)
    shared = min(len(actual_lines), len(expected_lines))
    for index in range(shared):
        if actual_lines[index] != expected_lines[index]:
            # Distinguish contradiction (line present but altered) from
            # omission (line absent) for precise diagnostics.
            if (index + 1 < len(actual_lines) and
                    actual_lines[index] in expected_lines[index + 1:]):
                _fail("review_omitted_content:%d" % index)
            _fail("review_line_contradiction:%d" % index)
    if len(actual_lines) > len(expected_lines):
        _fail("review_unauthorized_content:%d" % len(expected_lines))
    if len(actual_lines) < len(expected_lines):
        _fail("review_omitted_content:%d" % len(actual_lines))


# --------------------------------------------------------------------------
# Output C: sequence.svg
# --------------------------------------------------------------------------

def _tag(element: ET.Element) -> str:
    return element.tag.split("}")[-1]


def _observed_state(event: dict[str, Any]) -> str:
    family = event["header"]["event_family"]["code"]
    payload = event.get("payload", {})
    if family == 1:
        return payload.get("task_state", {}).get("name", "UNKNOWN")
    if family == 5:
        return payload.get("gpu_state", {}).get("name", "UNKNOWN")
    return "FAMILY_%d" % family


def _expected_svg_texts(model: dict[str, Any]) -> list[str]:
    canonical = model["interpretation"]["canonical"]
    coverage = model.get("coverage", {})
    events = model["records"]["events"]
    tasks = model["presentation_views"]["tasks"]
    commands = model["presentation_views"]["gpu_commands"]
    parent_containment = model["relations"]["parent_containment"]
    dependency_edges = model["relations"]["dependency_edges"]
    classification = canonical["classification"]
    unqualified = canonical["unqualified_dimensions"]

    lanes: dict[Any, list] = {}
    for ev in events:
        lanes.setdefault(ev["header"]["forward_id"], []).append(ev)

    texts = [SVG_HEADING_TEXT]
    texts.append("Export identity: " + model["export_id"])
    texts.append("Profile: " + C.EXPORT_PROFILE)
    texts.append("Canonical classification: %s (code %d)" % (
        classification["name"], classification["code"]))
    texts.append("Unqualified mask: %d = %s" % (
        unqualified, "|".join(_mask_names(unqualified)) or "_none_"))
    texts.append("Critical path: UNKNOWN")
    texts.append("Recoverable time: UNKNOWN")
    texts.append("Bounded observation scope: selected forwards %s, "
                 "camera-admitted commands %s of supplied context %s" % (
                     ",".join(str(i) for i in
                              coverage.get("eligible_forward_scope", {}).get(
                                  "selected_forward_ids", [])),
                     coverage.get("camera_admitted_command_scope", {}).get(
                         "commands_admitted"),
                     (coverage.get("entire_model_request", {}).get(
                         "caller_context") or {}).get(
                         "whole_request_gpu_commands", "UNAVAILABLE")))
    texts.append("Operations outside admission: %s (%s)" % (
        coverage.get("operations_outside_capture_admission", {}).get("status"),
        coverage.get("operations_outside_capture_admission", {}).get("reason")))
    texts.append("Records represented: %d events, %d task groups, "
                 "%d GPU commands, %d parent containment records" % (
                     len(events), len(tasks), len(commands),
                     len(parent_containment)))
    texts.append("Legend")
    texts.extend(SVG_LEGEND_LABELS)
    for forward_id in sorted(lanes):
        lane_events = lanes[forward_id]
        texts.append("Forward %s — %d records (ordinal, not time)" % (
            forward_id, len(lane_events)))
        if dependency_edges:
            texts.append("Dependency/relationship evidence marks: %d "
                         "(source-derived, no closure computed)" %
                         len(dependency_edges))
    texts.extend(SVG_TRACEABILITY_LINES)
    texts.append("Limitations: " + "; ".join(model["limitations"]))
    return texts


def _expected_mark_sequence(model: dict[str, Any]) -> list[str]:
    lanes: dict[Any, list] = {}
    for ev in model["records"]["events"]:
        lanes.setdefault(ev["header"]["forward_id"], []).append(ev)
    sequence = []
    for forward_id in sorted(lanes):
        for ev in lanes[forward_id]:
            sequence.append("mark-%d" % ev["record_ref"]["record_index"])
    return sequence


def _coord(element: ET.Element) -> tuple[float, float]:
    """Effective top-left coordinate (circle centers are offset by radius)."""
    tag = _tag(element)
    if tag == "circle":
        r = float(element.attrib["r"])
        return float(element.attrib["cx"]) - r, float(element.attrib["cy"]) - r
    return float(element.attrib["x"]), float(element.attrib["y"])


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
    for match in re.findall(r"https?://[^\s\"'<>]+", text):
        if match != SVG_NAMESPACE:
            _fail("svg_external_reference")
    try:
        root = ET.fromstring(text)
    except ET.ParseError:
        _fail("svg_not_well_formed")
    if _tag(root) != "svg":
        _fail("svg_root_element")
    elements = list(root.iter())
    for element in elements:
        tag = _tag(element)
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
    events = model["records"]["events"]

    # Canvas declaration: positive viewBox matching width/height attributes.
    view_box = root.attrib.get("viewBox", "")
    tokens = view_box.split()
    if len(tokens) != 4:
        _fail("svg_viewbox_mismatch")
    try:
        vx, vy, vw, vh = (float(t) for t in tokens)
        declared_w = float(root.attrib["width"])
        declared_h = float(root.attrib["height"])
    except (ValueError, KeyError):
        _fail("svg_viewbox_mismatch")
    if vx != 0 or vy != 0 or vw <= 0 or vh <= 0:
        _fail("svg_viewbox_mismatch")
    if declared_w != vw or declared_h != vh:
        _fail("svg_viewbox_mismatch")

    if root.attrib.get("role") != "img":
        _fail("svg_root_role")
    if root.attrib.get("aria-label") != SVG_TITLE_TEXT:
        _fail("svg_aria_label_mismatch")

    # Fixed structural text: title and desc.
    title_elements = [e for e in root if _tag(e) == "title"]
    if len(title_elements) != 1 or (title_elements[0].text or "") != SVG_TITLE_TEXT:
        _fail("svg_title_mismatch")
    desc_elements = [e for e in root if _tag(e) == "desc"]
    if len(desc_elements) != 1 or (desc_elements[0].text or "") != SVG_DESC_TEXT:
        _fail("svg_desc_mismatch")

    # Deterministic XML metadata bound to the canonical model.
    unqualified = canonical["unqualified_dimensions"]
    expected_metadata = (
        "export_id=%s;profile=%s;classification=%s;classification_code=%s;"
        "unqualified_mask=%s;limitations=%s" % (
            model["export_id"], C.EXPORT_PROFILE,
            canonical["classification"]["name"],
            canonical["classification"]["code"], unqualified,
            "|".join(model["limitations"])))
    metadata_elements = [e for e in root if _tag(e) == "metadata"]
    if len(metadata_elements) != 1 or (metadata_elements[0].text or "") != expected_metadata:
        _fail("svg_metadata_mismatch")

    # Every text element in document order must equal the model-grounded
    # expected text projection; injected, omitted or contradictory text fails.
    actual_texts = [(e.text or "") for e in root.iter() if _tag(e) == "text"]
    expected_texts = _expected_svg_texts(model)
    if actual_texts != expected_texts:
        for index in range(min(len(actual_texts), len(expected_texts))):
            if actual_texts[index] != expected_texts[index]:
                _fail("svg_text_contradiction:%d" % index)
        if len(actual_texts) > len(expected_texts):
            _fail("svg_text_unauthorized:%d" % len(expected_texts))
        _fail("svg_text_omitted:%d" % len(actual_texts))

    # Lane plates: one per selected forward, in deterministic order.
    lanes: dict[Any, list] = {}
    for ev in events:
        lanes.setdefault(ev["header"]["forward_id"], []).append(ev)
    lane_rects = [e for e in root.iter()
                  if _tag(e) == "rect" and e.attrib.get("class") == "lane"]
    if len(lane_rects) != len(lanes):
        _fail("svg_lane_count_mismatch")

    # Visibility: every drawn element must lie fully inside the canvas.
    for element in elements:
        tag = _tag(element)
        if tag == "rect":
            try:
                x = float(element.attrib["x"])
                y = float(element.attrib["y"])
                w = float(element.attrib.get("width", "0"))
                h = float(element.attrib.get("height", "0"))
            except (KeyError, ValueError):
                _fail("svg_mark_out_of_bounds:-1")
            if x < 0 or y < 0 or x + w > vw or y + h > vh or w <= 0 or h <= 0:
                _fail("svg_mark_out_of_bounds:-1")
        elif tag == "circle":
            try:
                cx = float(element.attrib["cx"])
                cy = float(element.attrib["cy"])
                r = float(element.attrib["r"])
            except (KeyError, ValueError):
                _fail("svg_mark_out_of_bounds:-1")
            if cx - r < 0 or cy - r < 0 or cx + r > vw or cy + r > vh or r <= 0:
                _fail("svg_mark_out_of_bounds:-1")

    # Per-mark verification against each mark's own source event.
    events_by_index = {ev["record_ref"]["record_index"]: ev for ev in events}
    parent_indices = {item["record_ref"]["record_index"]
                      for item in model["relations"]["parent_containment"]}
    mark_groups = [e for e in root.iter() if _tag(e) == "g" and
                   e.attrib.get("id", "").startswith("mark-")]
    actual_sequence = [g.attrib["id"] for g in mark_groups]
    expected_sequence = _expected_mark_sequence(model)
    if actual_sequence != expected_sequence:
        for index in range(min(len(actual_sequence), len(expected_sequence))):
            if actual_sequence[index] != expected_sequence[index]:
                if actual_sequence[index] not in expected_sequence:
                    _fail("svg_mark_injected:%d" % index)
                _fail("svg_mark_sequence_mismatch:%d" % index)
        if len(actual_sequence) < len(expected_sequence):
            _fail("svg_mark_omitted:%d" % len(actual_sequence))
        _fail("svg_mark_unauthorized:%d" % len(expected_sequence))

    # Group marks by lane for ordinal placement verification.
    lane_marks: dict[Any, list] = {f: [] for f in lanes}
    for group in mark_groups:
        index = int(group.attrib["id"][len("mark-"):])
        ev = events_by_index.get(index)
        if ev is None:
            continue
        lane_marks[ev["header"]["forward_id"]].append((group, ev))

    for forward_id in sorted(lane_marks):
        ordered = lane_marks[forward_id]
        if not ordered:
            continue
        # Locate the shape element (first rect/circle child after title).
        def shape_of(group: ET.Element):
            for child in group:
                if _tag(child) in ("rect", "circle"):
                    return child
            return None
        base_shape = shape_of(ordered[0][0])
        if base_shape is None:
            _fail("svg_mark_shape_missing:0")
        base_x, base_y = _coord(base_shape)
        for ordinal, (group, ev) in enumerate(ordered):
            index = ev["record_ref"]["record_index"]
            family = ev["header"]["event_family"]["code"]
            state = _observed_state(ev)
            shape = shape_of(group)
            if shape is None:
                _fail("svg_mark_shape_missing:%d" % index)
            # Record-reference title bound to this event only.
            title_el = next((c for c in group if _tag(c) == "title"), None)
            expected_ref = ("record_ref role=%s index=%d offset=%s length=%d "
                            "state=%s" % (
                                ev["record_ref"]["role"],
                                ev["record_ref"]["record_index"],
                                ev["record_ref"]["byte_offset"],
                                ev["record_ref"]["byte_length"], state))
            if title_el is None or (title_el.text or "") != expected_ref:
                _fail("svg_mark_record_ref_mismatch:%d" % index)
            # Family-specific mark kind and data bindings.
            expected_class = {5: "mark-gpu", 1: "mark-task"}.get(family, "mark-other")
            if _tag(shape) != ("circle" if family == 5 else "rect"):
                _fail("svg_mark_family_mismatch:%d" % index)
            if shape.attrib.get("class") != expected_class:
                _fail("svg_mark_family_mismatch:%d" % index)
            if shape.attrib.get("data-family") != str(family):
                _fail("svg_mark_family_mismatch:%d" % index)
            # Each mark must carry its own observed state, not merely a state
            # that exists somewhere in the model.
            if shape.attrib.get("data-state") != state:
                _fail("svg_mark_state_mismatch:%d" % index)
            # Fixed mark geometry (no bars).
            if _tag(shape) == "circle":
                if shape.attrib.get("r") != "6":
                    _fail("svg_mark_geometry_mismatch:%d" % index)
            else:
                if shape.attrib.get("width") != "12" or shape.attrib.get("height") != "12":
                    _fail("svg_mark_geometry_mismatch:%d" % index)
            # Deterministic ordinal placement relative to the lane origin.
            x, y = _coord(shape)
            expected_dx = (ordinal % SVG_COLUMNS_PER_ROW) * SVG_COLUMN_STEP
            expected_dy = (ordinal // SVG_COLUMNS_PER_ROW) * SVG_ROW_STEP
            if abs((x - base_x) - expected_dx) > 0.001 or \
                    abs((y - base_y) - expected_dy) > 0.001:
                _fail("svg_mark_placement_mismatch:%d" % index)
            # Parent containment marker iff the model records containment.
            polygons = [c for c in group if _tag(c) == "polygon"]
            if index in parent_indices:
                if len(polygons) != 1:
                    _fail("svg_mark_containment_mismatch:%d" % index)
                elif polygons[0].attrib.get("data-relation") != \
                        "parent_containment_not_dependency":
                    _fail("svg_mark_containment_mismatch:%d" % index)
            elif polygons:
                _fail("svg_mark_containment_mismatch:%d" % index)

    # No fabricated temporal semantics.
    for event in events:
        stamp = event["header"].get("recorder_reservation_timestamp", {})
        value = stamp.get("value_ns")
        if value is not None and value in text:
            _fail("svg_timestamp_rendered")
    for forbidden in ("SCHEDULED", "GPU_EXECUTION_INTERVAL", "exclusive occupancy"):
        if forbidden in text:
            _fail("svg_forbidden_semantic")

    # Global state membership retained as a secondary bound (per-mark checks
    # above are the primary, record-specific obligation).
    observed_states = {_observed_state(ev) for ev in events}
    for element in elements:
        state = element.attrib.get("data-state")
        if state is not None and state not in observed_states:
            _fail("svg_unobserved_state")

    # E2.4CR2: comprehensive closed-document verification. The semantic layer
    # above gives precise per-record diagnostics; this layer establishes
    # complete agreement between the artifact and an independently
    # constructed expected document projection (canonical model + fixed
    # E2.4C presentation contract), covering namespace, hierarchy, ordering,
    # multiplicity, attributes, text, tails, stylesheet, geometry and
    # authorization of every document part.
    #
    # E2.4CR2R1: the canonical projection is computed once and reused for
    # both the structural comparison and the final serialization gate.
    expected_bytes = _expected_svg_bytes(model)
    _check_svg_closed_document(model, text, vw, vh, expected_bytes)
    # E2.4CR2R1: final canonical serialization gate. XML parsing discards or
    # normalizes serialization content — unused namespace declarations are
    # consumed by the parser, bytes after the root element are not retained,
    # and equivalent character entities decode to the same parsed value — so
    # structural agreement alone does not establish serialization integrity.
    # Require byte-exact agreement between the artifact and the independently
    # constructed canonical projection. This gate runs only after every
    # structural and semantic check above has passed, so their precise
    # diagnostics are preserved. No mutation-specific rules: any byte-level
    # divergence from the canonical projection fails.
    if data != expected_bytes:
        _fail("svg_serialization_mismatch")


# --------------------------------------------------------------------------
# E2.4CR2 closed-document verification
# --------------------------------------------------------------------------

SVG_XML_DECLARATION = '<?xml version="1.0" encoding="UTF-8"?>\n'

SVG_STYLESHEET_RULES = (
    "    text { font-family: monospace; }",
    "    .title { font-size: 18px; font-weight: bold; }",
    "    .h1 { font-size: 12px; font-weight: bold; }",
    "    .note { font-size: 10px; }",
    "    .lane { fill: #eef2f7; stroke: #cbd5e0; }",
    "    .mark-task { fill: #2b6cb0; }",
    "    .mark-gpu { fill: #c05621; }",
    "    .mark-other { fill: #4a5568; }",
    "    .mark-dependency { fill: #b83280; }",
    "    .mark-containment { fill: #2f855a; }",
)

# Fixed E2.4C presentation contract (canvas and placement constants).
SVG_CONTRACT_WIDTH = 1200
SVG_CONTRACT_MARGIN = 32
SVG_CONTRACT_COL_STEP = 16
SVG_CONTRACT_ROW_STEP = 16
SVG_CONTRACT_PER_ROW = 60


class _RecordingTreeBuilder(ET.TreeBuilder):
    """TreeBuilder that records comments and processing instructions so the
    verifier can account for content that default parsing silently discards."""

    def __init__(self, *args: Any, **kwargs: Any) -> None:
        super().__init__(*args, **kwargs)
        self.comments: list[str] = []
        self.processing_instructions: list[tuple[str, str | None]] = []

    def comment(self, text: str) -> None:  # noqa: D102
        self.comments.append(text)

    def pi(self, target: str, text: str | None) -> None:  # noqa: D102
        self.processing_instructions.append((target, text))


def _parse_strict(data: bytes) -> tuple[ET.Element, _RecordingTreeBuilder]:
    builder = _RecordingTreeBuilder()
    parser = ET.XMLParser(target=builder)
    parser.feed(data)
    parser.close()
    root = builder.close()
    if root is None:
        _fail("svg_not_well_formed")
    return root, builder


def _expected_svg_bytes(model: dict[str, Any]) -> bytes:
    """Independently construct the expected closed SVG document from the
    canonical model and the fixed E2.4C presentation contract. The renderer
    is never invoked; layout follows the contract constants and deterministic
    lane/ordinal placement rules."""
    canonical = model["interpretation"]["canonical"]
    events = model["records"]["events"]
    tasks = model["presentation_views"]["tasks"]
    commands = model["presentation_views"]["gpu_commands"]
    parent_containment = model["relations"]["parent_containment"]
    dependency_edges = model["relations"]["dependency_edges"]
    limitations = model["limitations"]
    classification = canonical["classification"]
    unqualified = canonical["unqualified_dimensions"]
    coverage = model.get("coverage", {})

    width = SVG_CONTRACT_WIDTH
    margin = SVG_CONTRACT_MARGIN
    col_step = SVG_CONTRACT_COL_STEP
    row_step = SVG_CONTRACT_ROW_STEP
    per_row = SVG_CONTRACT_PER_ROW

    parents_by_index = {item["record_ref"]["record_index"]: item
                        for item in parent_containment}
    lanes: dict[Any, list] = {}
    for ev in events:
        lanes.setdefault(ev["header"]["forward_id"], []).append(ev)
    lane_ids = sorted(lanes)

    lines: list[str] = []
    A = lines.append
    A(SVG_XML_DECLARATION.rstrip("\n"))
    root_index = len(lines)
    A('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} 0" '
      'width="{w}" height="0" role="img" '
      'aria-label="NO TIME AXIS - ORDER/LIFECYCLE VIEW ONLY">'.format(w=width))
    A('  <title>NO TIME AXIS - ORDER/LIFECYCLE VIEW ONLY</title>')
    A('  <desc>Deterministic static order/lifecycle plate derived from the '
      'shared export model. Ordinal order view only; no time-derived '
      'geometry and no occupancy claim.</desc>')
    A('  <metadata>export_id={eid};profile={prof};classification={cls};'
      'classification_code={code};unqualified_mask={mask};'
      'limitations={lim}</metadata>'.format(
          eid=_xml_escape(model["export_id"]),
          prof=_xml_escape(C.EXPORT_PROFILE),
          cls=_xml_escape(classification["name"]),
          code=_xml_escape(classification["code"]),
          mask=_xml_escape(unqualified),
          lim=_xml_escape("|".join(limitations))))
    A('  <style>')
    for rule in SVG_STYLESHEET_RULES:
        A(rule)
    A('  </style>')

    y = 28
    A('  <text x="{x}" y="{y}" class="title">NO TIME AXIS — '
      'ORDER/LIFECYCLE VIEW ONLY</text>'.format(x=margin, y=y))
    y += 20
    header = [
        "Export identity: " + model["export_id"],
        "Profile: " + C.EXPORT_PROFILE,
        "Canonical classification: %s (code %d)" % (
            classification["name"], classification["code"]),
        "Unqualified mask: %d = %s" % (
            unqualified, "|".join(_mask_names(unqualified)) or "_none_"),
        "Critical path: UNKNOWN",
        "Recoverable time: UNKNOWN",
        "Bounded observation scope: selected forwards %s, camera-admitted "
        "commands %s of supplied context %s" % (
            ",".join(str(i) for i in
                     coverage.get("eligible_forward_scope", {}).get(
                         "selected_forward_ids", [])),
            coverage.get("camera_admitted_command_scope", {}).get(
                "commands_admitted"),
            (coverage.get("entire_model_request", {}).get(
                "caller_context") or {}).get(
                "whole_request_gpu_commands", "UNAVAILABLE")),
        "Operations outside admission: %s (%s)" % (
            coverage.get("operations_outside_capture_admission", {}).get(
                "status"),
            coverage.get("operations_outside_capture_admission", {}).get(
                "reason")),
        "Records represented: %d events, %d task groups, %d GPU commands, "
        "%d parent containment records" % (
            len(events), len(tasks), len(commands), len(parent_containment)),
    ]
    for line in header:
        A('  <text x="{x}" y="{y}" class="note">{t}</text>'.format(
            x=margin, y=y, t=_xml_escape(line)))
        y += 14

    y += 8
    A('  <text x="{x}" y="{y}" class="h1">Legend</text>'.format(
        x=margin, y=y))
    y += 14
    legend = (
        ("mark-task", "TASK observation (square)"),
        ("mark-gpu", "GPU command lifecycle observation (circle)"),
        ("mark-other", "other family observation (rectangle)"),
        ("mark-containment", "parent containment (triangle; not dependency)"),
        ("mark-dependency", "dependency/relationship evidence (diamond)"),
    )
    for cls, label in legend:
        A('  <rect x="{x}" y="{y}" width="12" height="12" rx="2" '
          'class="{cls}" />'.format(x=margin, y=y - 9, cls=cls))
        A('  <text x="{x}" y="{y}" class="note">{t}</text>'.format(
            x=margin + 20, y=y, t=_xml_escape(label)))
        y += 16

    y += 10
    for forward_id in lane_ids:
        lane_events = lanes[forward_id]
        rows = (len(lane_events) + per_row - 1) // per_row
        lane_h = rows * row_step + 34
        A('  <rect x="{x}" y="{y}" width="{w}" height="{h}" rx="4" '
          'class="lane" />'.format(x=margin - 8, y=y,
                                   w=width - 2 * margin + 16, h=lane_h))
        A('  <text x="{x}" y="{y}" class="h1">Forward {f} — {n} records '
          '(ordinal, not time)</text>'.format(
              x=margin, y=y + 16, f=_xml_escape(str(forward_id)),
              n=len(lane_events)))
        for ordinal, ev in enumerate(lane_events):
            col = ordinal % per_row
            row = ordinal // per_row
            mx = margin + col * col_step
            my = y + 26 + row * row_step
            index = ev["record_ref"]["record_index"]
            family = ev["header"]["event_family"]["code"]
            state = _observed_state(ev)
            ref_text = "record_ref role=%s index=%d offset=%s length=%d state=%s" % (
                ev["record_ref"]["role"], index,
                ev["record_ref"]["byte_offset"],
                ev["record_ref"]["byte_length"], state)
            A('  <g id="mark-{i}">'.format(i=index))
            A('    <title>{t}</title>'.format(t=_xml_escape(ref_text)))
            if family == 5:
                A('    <circle cx="{cx}" cy="{cy}" r="6" class="mark-gpu" '
                  'data-family="5" data-state="{s}" />'.format(
                      cx=mx + 6, cy=my + 6, s=_xml_escape(state)))
            elif family == 1:
                A('    <rect x="{x}" y="{y}" width="12" height="12" rx="2" '
                  'class="mark-task" data-family="1" data-state="{s}" />'.format(
                      x=mx, y=my, s=_xml_escape(state)))
            else:
                A('    <rect x="{x}" y="{y}" width="12" height="12" rx="1" '
                  'class="mark-other" data-family="{f}" data-state="{s}" />'.format(
                      x=mx, y=my, f=_xml_escape(str(family)),
                      s=_xml_escape(state)))
            if index in parents_by_index:
                A('    <polygon points="{x},{y} {x2},{y2} {x3},{y3}" '
                  'class="mark-containment" '
                  'data-relation="parent_containment_not_dependency" />'.format(
                      x=mx + 13, y=my + 1, x2=mx + 18, y2=my + 6,
                      x3=mx + 13, y3=my + 11))
            A('  </g>')
        if dependency_edges:
            A('  <text x="{x}" y="{y}" class="note">Dependency/relationship '
              'evidence marks: {n} (source-derived, no closure computed)'
              '</text>'.format(x=margin, y=y + lane_h - 6,
                               n=len(dependency_edges)))
        y += lane_h + 14

    A('  <text x="{x}" y="{y}" class="note">Traceability: mark id '
      'mark-&#91;record_index&#93; resolves to record_ref (role, '
      'record_index, byte_offset, byte_length) in footage.json; every '
      'supplied event is represented exactly once.</text>'.format(
          x=margin, y=y + 6))
    A('  <text x="{x}" y="{y}" class="note">No inference about unobserved '
      'periods; no exclusive residency claim; no device interval; no '
      'scheduled state; no bar lengths; no time axis.</text>'.format(
          x=margin, y=y + 22))
    A('  <text x="{x}" y="{y}" class="note">Limitations: {lim}</text>'.format(
        x=margin, y=y + 38, lim=_xml_escape("; ".join(limitations))))
    A('</svg>')

    total_height = y + 60
    lines[root_index] = (
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" '
        'width="{w}" height="{h}" role="img" '
        'aria-label="NO TIME AXIS - ORDER/LIFECYCLE VIEW ONLY">'.format(
            w=width, h=total_height))
    return ("\n".join(lines) + "\n").encode("utf-8")


def _compare_svg_nodes(expected: ET.Element, actual: ET.Element,
                       path: str) -> None:
    if expected.tag != actual.tag:
        _fail("svg_document_mismatch:%s:tag" % path)
    if dict(expected.attrib) != dict(actual.attrib):
        _fail("svg_document_mismatch:%s:attributes" % path)
    if (expected.text or "") != (actual.text or ""):
        _fail("svg_document_mismatch:%s:text" % path)
    if (expected.tail or "") != (actual.tail or ""):
        _fail("svg_document_mismatch:%s:tail" % path)
    if len(expected) != len(actual):
        _fail("svg_document_mismatch:%s:child_count" % path)
    for index, (expected_child, actual_child) in enumerate(zip(expected, actual)):
        _compare_svg_nodes(expected_child, actual_child,
                           "%s/%s[%d]" % (path, _tag(expected_child), index))


def _check_svg_closed_document(model: dict[str, Any], text: str,
                               vw: float, vh: float,
                               expected_bytes: bytes) -> None:
    # Deterministic serialization policy: exact declaration, no comments,
    # processing instructions, doctypes or extra declarations.
    if not text.startswith(SVG_XML_DECLARATION):
        _fail("svg_declaration_mismatch")
    if "<!--" in text:
        _fail("svg_unauthorized_comment")
    if "<!DOCTYPE" in text:
        _fail("svg_unauthorized_doctype")
    if text.count("<?") != 1:
        _fail("svg_unauthorized_processing_instruction")

    try:
        actual_root, builder = _parse_strict(text.encode("utf-8"))
    except ET.ParseError:
        _fail("svg_not_well_formed")
    if builder.comments:
        _fail("svg_unauthorized_comment")
    if builder.processing_instructions:
        _fail("svg_unauthorized_processing_instruction")

    # Complete structural agreement with the independently constructed
    # expected document projection (canonical bytes computed once by the
    # caller and reused here and by the final serialization gate).
    expected_root = ET.fromstring(expected_bytes)
    _compare_svg_nodes(expected_root, actual_root, "svg")

    # Finite, bounded, contract-consistent coordinates: every coordinate
    # must be finite, and polygons/text must lie inside the canvas (rect and
    # circle bounds are enforced by the semantic layer above).
    import math
    for element in actual_root.iter():
        tag = _tag(element)
        if tag == "polygon":
            pairs = element.attrib.get("points", "").split()
            if not pairs:
                _fail("svg_coordinate_malformed:polygon")
            for pair in pairs:
                try:
                    px, py = pair.split(",")
                    px, py = float(px), float(py)
                except ValueError:
                    _fail("svg_coordinate_malformed:polygon")
                if not (math.isfinite(px) and math.isfinite(py)):
                    _fail("svg_coordinate_not_finite:polygon")
                if px < 0 or py < 0 or px > vw or py > vh:
                    _fail("svg_coordinate_out_of_bounds:polygon")
        elif tag == "text":
            try:
                tx = float(element.attrib["x"])
                ty = float(element.attrib["y"])
            except (KeyError, ValueError):
                _fail("svg_coordinate_malformed:text")
            if not (math.isfinite(tx) and math.isfinite(ty)):
                _fail("svg_coordinate_not_finite:text")
            if tx < 0 or ty < 0 or tx > vw or ty > vh:
                _fail("svg_coordinate_out_of_bounds:text")
        elif tag in ("rect", "circle"):
            names = ("x", "y", "cx", "cy", "r", "width", "height") \
                if tag == "rect" else ("cx", "cy", "r")
            for name in names:
                if name not in element.attrib:
                    continue
                try:
                    value = float(element.attrib[name])
                except ValueError:
                    _fail("svg_coordinate_malformed:%s" % tag)
                if not math.isfinite(value):
                    _fail("svg_coordinate_not_finite:%s" % tag)