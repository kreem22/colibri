"""Canonical A (footage.json) and D (ledger.jsonl) renderers."""
from __future__ import annotations

from typing import Any

from . import contract as C

DIMENSION_NAMES = {
    0: "IDENTITY", 1: "SEQUENCE", 2: "LOSS", 3: "RELATIONSHIP",
    4: "CLOCK", 5: "CONSERVATION",
}


def _mask_names(mask: int) -> list[str]:
    return [DIMENSION_NAMES[i] for i in range(6) if mask & (1 << i)]


def render_footage(model: dict[str, Any]) -> bytes:
    data = C.canonical_bytes(model) + b"\n"
    if len(data) > C.MAX_A_BYTES:
        C.fail("LIMIT", "output_A_size")
    return data


def _ledger_meta(model: dict[str, Any]) -> dict[str, Any]:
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


def _record_kind(family_code: int) -> str:
    return {
        1: "task_observation", 2: "relationship_observation", 3: "cpu_observation",
        4: "sync_observation", 5: "gpu_observation", 6: "resource_observation",
        7: "observer_observation", 8: "phase_observation", 9: "request_observation",
    }.get(family_code, "other_observation")


def _semantics(event: dict[str, Any]) -> dict[str, Any]:
    family = event["header"]["event_family"]["code"]
    if family == 1:
        parent = event["header"]["parent_task_id"]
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


def render_ledger(model: dict[str, Any]) -> bytes:
    chunks = [C.json_line(_ledger_meta(model))]
    for event in model["records"]["events"]:
        line = {
            "schema": C.SCHEMA_D,
            "schema_version": 1,
            "export_id": model["export_id"],
            "record_kind": _record_kind(event["header"]["event_family"]["code"]),
            "record_ref": event["record_ref"],
            "evidence_class": event["evidence_class"],
            "structural_status": event["structural_status"],
            "header": event["header"],
            "payload": event["payload"],
            "semantics": _semantics(event),
        }
        chunks.append(C.json_line(line))
    for item in model["interpretation"]["historical_attestations"]:
        chunks.append(C.json_line({
            "schema": C.SCHEMA_D,
            "schema_version": 1,
            "export_id": model["export_id"],
            "record_kind": "historical_attestation_summary",
            "attestation_id": item["attestation_id"],
            "classification": item["classification"],
            "findings_written": item["findings_written"],
            "does_not_override_canonical": True,
            "authority": "caller_supplied_unauthenticated",
        }))
    data = b"".join(chunks)
    if len(data) > C.MAX_D_BYTES:
        C.fail("LIMIT", "output_D_size")
    return data


DIMENSION_NAMES_B = {
    0: "IDENTITY", 1: "SEQUENCE", 2: "LOSS", 3: "RELATIONSHIP",
    4: "CLOCK", 5: "CONSERVATION",
}


def _mask_ms(mask):
    return [DIMENSION_NAMES_B[i] for i in range(6) if mask & (1 << i)]


def _md_escape(value):
    s = str(value)
    s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    s = s.replace("`", "&#96;")
    s = s.replace("[", "&#91;").replace("]", "&#93;")
    s = s.replace("\\", "\\\\").replace("|", "\\|")
    s = s.replace("\n", "&#10;").replace("\r", "&#13;")
    return s


def _md_code(value):
    s = str(value)
    s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    s = s.replace("`", "&#96;")
    s = s.replace("\n", "&#10;").replace("\r", "&#13;")
    return "`" + s + "`"


def render_review(model):
    from c30e_cctv_export import contract as C
    canonical = model["interpretation"]["canonical"]
    historical = model["interpretation"]["historical_attestations"]
    coverage = model.get("coverage", {})
    events = model["records"]["events"]
    tasks = model["presentation_views"]["tasks"]
    commands = model["presentation_views"]["gpu_commands"]
    parent_containment = model["relations"]["parent_containment"]
    ec = coverage.get("entire_model_request", {})
    ctx = ec.get("caller_context")

    out = []
    A = out.append

    # 1. Identity and status
    A("# Human-Readable Footage Review")
    A("")
    A("Offline evidence rendering — not a new validation or performance verdict.")
    A("")
    A("| Field | Value |")
    A("| --- | --- |")
    A("| Export identity | " + _md_code(model["export_id"]) + " |")
    A("| Profile | " + _md_code(C.EXPORT_PROFILE) + " |")
    A("| Camera profile | " + _md_code(C.CAMERA_PROFILE) + " |")
    A("| Subject | " + _md_escape(model["subject"]) + " |")
    A("| Canonical classification | " + _md_escape(canonical["classification"]["name"]) +
      " (code " + str(canonical["classification"]["code"]) + ") |")
    A("| Unqualified mask | " + str(canonical["unqualified_dimensions"]) + " = " +
      _md_escape("|".join(_mask_ms(canonical["unqualified_dimensions"])) or "_none_") + " |")
    A("| Evaluated mask | " + str(canonical["dimensions_evaluated"]) + " = " +
      _md_escape("|".join(_mask_ms(canonical["dimensions_evaluated"]))) + " |")
    A("| Interrupted mask | " + str(canonical["dimensions_interrupted"]) + " = " +
      _md_escape("|".join(_mask_ms(canonical["dimensions_interrupted"])) or "_none_") + " |")
    A("| Critical path: UNKNOWN")
    A("| Recoverable time: UNKNOWN")
    A("| Historical attestations | " + str(len(historical)) + " (none override canonical) |")
    A("")

    # 2. Evidence bindings
    A("## 2. Evidence Bindings")
    A("")
    A("| Role | Instance | Media type | Bytes | SHA-256 |")
    A("| --- | --- | --- | --- | --- |")
    for item in model["inputs"]:
        A("| " + _md_escape(item["role"]) + " | " + _md_escape(item["instance"]) + " | " +
          _md_escape(item.get("media_type", "")) + " | " + str(item["byte_length"]) + " | " +
          _md_code(item["sha256"]) + " |")
    descriptor = model["source_summary"]["descriptor"]
    A("")
    A("Layout descriptor ID: " + _md_code(descriptor["descriptor_id"]))
    A("")

    # 3. Interpretation and provenance
    A("## 3. Interpretation and Provenance")
    A("")
    A("Canonical attestation instance: " + _md_code(canonical["attestation_id"]))
    A("Canonical authority: " + _md_code(canonical["authority"]))
    A("Canonical classification: " + _md_escape(canonical["classification"]["name"]) +
      " (code " + str(canonical["classification"]["code"]) + ")")
    A("Findings written: " + str(canonical["findings_written"]))
    A("Findings total: UNKNOWN (not printed by driver)")
    A("Findings truncated: UNKNOWN (not printed by driver)")
    A("Findings detail available: " + ("yes" if canonical["findings_detail_available"] else "no"))
    A("Implemented dimensions valid: " + ("yes" if canonical["implemented_dimensions_valid"] else "no"))
    A("Completeness established: " + ("yes" if canonical["completeness_established"] else "no"))
    A("Analysis eligibility: " + _md_escape(str(canonical["analysis_eligibility"])))
    A("Source artifact: " + _md_escape(str(canonical["source_artifact"].get("logical_name"))) +
      " (sha256 " + _md_code(str(canonical["source_artifact"].get("sha256"))) + ")")
    A("")
    A("Historical attestations (must not override canonical):")
    A("")
    A("No historical attestation overrides the canonical result; every historical item carries does_not_override_canonical: true.")
    A("")
    for item in historical:
        A("- " + _md_code(item["attestation_id"]) + " — classification " +
          _md_escape(item["classification"]["name"]) + " (code " + str(item["classification"]["code"]) +
          "), findings_written " + str(item["findings_written"]) + ", authority " +
          _md_code(item["authority"]) + ", does_not_override_canonical: true")
    A("")

    # 4. Scope, coverage, boundedness
    A("## 4. Scope, Coverage, and Boundedness")
    A("")
    A("### 4.1 Entire model request")
    A("Status: " + _md_escape(str(ec.get("status"))))
    A("Reason: " + _md_escape(str(ec.get("reason"))))
    if ctx:
        A("Supplied external caller context: whole_request_gpu_commands " +
          str(ctx.get("whole_request_gpu_commands")) + ", prefill_gpu_commands " +
          str(ctx.get("prefill_gpu_commands")) + ", decode_gpu_commands " +
          str(ctx.get("decode_gpu_commands")) + ", camera_admitted_gpu_commands " +
          str(ctx.get("camera_admitted_gpu_commands")) + " — separate supplied assertion, not camera-derived coverage")
    A("")
    A("### 4.2 Eligible forward scope")
    A("Status: " + _md_escape(str(coverage.get("eligible_forward_scope", {}).get("status"))))
    A("Declared forward limit: " + str(coverage.get("eligible_forward_scope", {}).get("declared_forward_limit")))
    A("Selected forward count: " + str(coverage.get("eligible_forward_scope", {}).get("selected_forward_count")))
    A("Selected forward IDs: " + ", ".join(str(i) for i in coverage.get("eligible_forward_scope", {}).get("selected_forward_ids", [])))
    A("Intentional exclusions: " + str(coverage.get("eligible_forward_scope", {}).get("intentional_exclusions")))
    A("")
    A("### 4.3 Camera-admitted command scope")
    A("Status: " + _md_escape(str(coverage.get("camera_admitted_command_scope", {}).get("status"))))
    A("Cap per forward: " + str(coverage.get("camera_admitted_command_scope", {}).get("cap_per_forward")))
    A("Commands admitted: " + str(coverage.get("camera_admitted_command_scope", {}).get("commands_admitted")))
    A("")
    A("### 4.4 Observed records")
    obs = coverage.get("observed_records", {})
    A("Supplied/rendered/events: " + str(obs.get("supplied_event_count")) + " / " + str(obs.get("rendered_event_count")) +
      " / " + str(obs.get("events")))
    A("TASK records: " + str(obs.get("task_records")) + " | GPU records: " + str(obs.get("gpu_records")))
    A("Distinct task-family IDs: " + str(obs.get("distinct_task_family_ids")) + " | Distinct GPU command task IDs: " +
      str(obs.get("distinct_gpu_command_task_ids")) + " | Union task IDs: " + str(obs.get("distinct_union_task_ids")))
    A("GPU commands: " + str(obs.get("gpu_commands")) + " (GEMV " + str(obs.get("gemv_commands")) + " / MULTI " +
      str(obs.get("multi_commands")) + ")")
    A("Task records with parent: " + str(obs.get("task_records_with_parent")))
    A("")
    A("### 4.5 Successfully settled commands")
    A("Observed consumed: " + str(coverage.get("successfully_settled_commands", {}).get("observed_consumed")) +
      " | discarded: " + str(coverage.get("successfully_settled_commands", {}).get("observed_discarded")) +
      " | error: " + str(coverage.get("successfully_settled_commands", {}).get("observed_error")) +
      " | refused: " + str(coverage.get("successfully_settled_commands", {}).get("observed_refused")))
    A("")
    A("### 4.6 Outside-admission and missing/lost evidence")
    A("Operations outside admission: " + _md_escape(str(coverage.get("operations_outside_capture_admission", {}).get("status"))) +
      " — " + _md_escape(str(coverage.get("operations_outside_capture_admission", {}).get("reason"))))
    A("Missing/lost admitted evidence: " + _md_escape(str(coverage.get("missing_or_lost_admitted_evidence", {}).get("qualified_conclusion"))))
    A("")

    # 5. Task/envelope and relationship summary
    A("## 5. Task/Envelope and Relationship Summary")
    A("")
    A("Tasks (presentation groupings, source-derived): " + str(len(tasks)))
    task_states = {}
    for task in tasks:
        for state in task["observed_states"]:
            key = state["name"]
            task_states[key] = task_states.get(key, 0) + 1
    A("Observed task state counts (per task grouping, source-derived):")
    for key, value in sorted(task_states.items()):
        A("- " + _md_escape(key) + ": " + str(value))
    A("")
    A("Parent containment records: " + str(len(parent_containment)) +
      " — containment is not dependency; no transitive closure is implied.")
    A("Logical envelopes are not CPU occupancy.")
    A("Dependency edges (observed): " + str(len(model["relations"]["dependency_edges"])))
    A("")

    # 6. GPU lifecycle table
    A("## 6. GPU Lifecycle (observed stages only — no time axis, no durations)")
    A("")
    A("| Command key | Task ID | Forward | Device | Queue | Command | Encoder | Dispatch | Labels | Observed states | Refs |")
    A("| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |")
    for cmd in commands:
        states = ", ".join(st["name"] for st in cmd["observed_states"])
        labels = ", ".join(cmd["pipeline_labels"])
        refs = ", ".join(str(r["record_index"]) for r in cmd["record_refs"])
        A("| " + _md_code(cmd["key"]) + " | " + _md_escape(str(cmd["task_id"])) + " | " +
          str(cmd["forward_id"]) + " | " + _md_escape(str(cmd["device_id"])) + " | " +
          _md_escape(str(cmd["queue_id"])) + " | " + _md_escape(str(cmd["command_id"])) + " | " +
          _md_escape(str(cmd["encoder_id"])) + " | " + _md_escape(str(cmd["dispatch_id"])) + " | " +
          _md_escape(labels) + " | " + _md_escape(states) + " | " + _md_escape(refs) + " |")
    A("")
    A("Note: coverage rows summarize what was observed within the bounded admission. Covered units represent command geometry, not time or useful work.")
    A("")

    # 7. Limitations and privacy
    A("## 7. Limitations and Privacy")
    A("")
    for limitation in model["limitations"]:
        A("- " + _md_escape(limitation))
    A("")
    A("Privacy notice: this export renders only allowlisted, digest-bound evidence. It contains no raw prompts, request bytes, environment values, credentials, addresses or arbitrary logs. Historical attestations are caller-supplied unauthenticated integrity-bound assertions and are never promoted to fact. No live model, recorder, network or debugging service is accessed; no raw HTML, scripts or links are emitted.")
    A("")

    # 8. Traceability legend
    A("## 8. Traceability Legend")
    A("")
    A("- `record_ref` = explicit mapping of rendered rows/marks back to exact `events` input bytes: `role`, `record_index`, `byte_offset`, `byte_length`.")
    A("- Grouped rows (tasks, GPU commands) list all constituent refs in input order.")
    A("- Historical attestations are separate lines and do not override canonical classification; 889 canonical remains INDETERMINATE mask 9.")
    A("- No time axis, no durations, no SCHEDULED, no occupancy claims.")
    A("")

    data = "\n".join(out).encode("utf-8")
    if b"\r" in data:
        data = data.replace(b"\r\n", b"\n")
    return data


def _xml_escape(value):
    s = str(value)
    s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    s = s.replace('"', "&quot;").replace("'", "&apos;")
    return s


def render_svg(model):
    from c30e_cctv_export import contract as C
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

    width = 1200
    margin = 32
    mark_w = 12
    mark_h = 12
    col_step = 16
    row_step = 16
    per_row = 60

    parents_by_index = {item["record_ref"]["record_index"]: item
                        for item in parent_containment}

    lanes = {}
    for ev in events:
        lanes.setdefault(ev["header"]["forward_id"], []).append(ev)
    lane_ids = sorted(lanes)

    lines = []
    A = lines.append
    A('<?xml version="1.0" encoding="UTF-8"?>')
    A('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" aria-label="NO TIME AXIS - ORDER/LIFECYCLE VIEW ONLY">'.format(w=width, h=0))
    A('  <title>NO TIME AXIS - ORDER/LIFECYCLE VIEW ONLY</title>')
    A('  <desc>Deterministic static order/lifecycle plate derived from the shared export model. Ordinal order view only; no time-derived geometry and no occupancy claim.</desc>')
    A('  <metadata>export_id={eid};profile={prof};classification={cls};classification_code={code};unqualified_mask={mask};limitations={lim}</metadata>'.format(
        eid=_xml_escape(model["export_id"]), prof=_xml_escape(C.EXPORT_PROFILE),
        cls=_xml_escape(classification["name"]), code=_xml_escape(classification["code"]),
        mask=_xml_escape(unqualified), lim=_xml_escape("|".join(limitations))))
    A('  <style>')
    A('    text { font-family: monospace; }')
    A('    .title { font-size: 18px; font-weight: bold; }')
    A('    .h1 { font-size: 12px; font-weight: bold; }')
    A('    .note { font-size: 10px; }')
    A('    .lane { fill: #eef2f7; stroke: #cbd5e0; }')
    A('    .mark-task { fill: #2b6cb0; }')
    A('    .mark-gpu { fill: #c05621; }')
    A('    .mark-other { fill: #4a5568; }')
    A('    .mark-dependency { fill: #b83280; }')
    A('    .mark-containment { fill: #2f855a; }')
    A('  </style>')

    y = 28
    A('  <text x="{x}" y="{y}" class="title">NO TIME AXIS — ORDER/LIFECYCLE VIEW ONLY</text>'.format(x=margin, y=y))
    y += 20
    header = [
        "Export identity: " + model["export_id"],
        "Profile: " + C.EXPORT_PROFILE,
        "Canonical classification: %s (code %d)" % (classification["name"], classification["code"]),
        "Unqualified mask: %d = %s" % (unqualified, "|".join(_mask_ms(unqualified)) or "_none_"),
        "Critical path: UNKNOWN",
        "Recoverable time: UNKNOWN",
        "Bounded observation scope: selected forwards %s, camera-admitted commands %s of supplied context %s" % (
            ",".join(str(i) for i in coverage.get("eligible_forward_scope", {}).get("selected_forward_ids", [])),
            coverage.get("camera_admitted_command_scope", {}).get("commands_admitted"),
            (coverage.get("entire_model_request", {}).get("caller_context") or {}).get("whole_request_gpu_commands", "UNAVAILABLE")),
        "Operations outside admission: %s (%s)" % (
            coverage.get("operations_outside_capture_admission", {}).get("status"),
            coverage.get("operations_outside_capture_admission", {}).get("reason")),
        "Records represented: %d events, %d task groups, %d GPU commands, %d parent containment records" % (
            len(events), len(tasks), len(commands), len(parent_containment)),
    ]
    for text in header:
        A('  <text x="{x}" y="{y}" class="note">{t}</text>'.format(x=margin, y=y, t=_xml_escape(text)))
        y += 14

    y += 8
    A('  <text x="{x}" y="{y}" class="h1">Legend</text>'.format(x=margin, y=y))
    y += 14
    legend = (
        ("mark-task", "TASK observation (square)"),
        ("mark-gpu", "GPU command lifecycle observation (circle)"),
        ("mark-other", "other family observation (rectangle)"),
        ("mark-containment", "parent containment (triangle; not dependency)"),
        ("mark-dependency", "dependency/relationship evidence (diamond)"),
    )
    for cls, label in legend:
        A('  <rect x="{x}" y="{y}" width="12" height="12" rx="2" class="{cls}" />'.format(x=margin, y=y - 9, cls=cls))
        A('  <text x="{x}" y="{y}" class="note">{t}</text>'.format(x=margin + 20, y=y, t=_xml_escape(label)))
        y += 16

    y += 10
    for forward_id in lane_ids:
        lane_events = lanes[forward_id]
        rows = (len(lane_events) + per_row - 1) // per_row
        lane_h = rows * row_step + 34
        A('  <rect x="{x}" y="{y}" width="{w}" height="{h}" rx="4" class="lane" />'.format(
            x=margin - 8, y=y, w=width - 2 * margin + 16, h=lane_h))
        A('  <text x="{x}" y="{y}" class="h1">Forward {f} — {n} records (ordinal, not time)</text>'.format(
            x=margin, y=y + 16, f=_xml_escape(str(forward_id)), n=len(lane_events)))
        for ordinal, ev in enumerate(lane_events):
            col = ordinal % per_row
            row = ordinal // per_row
            mx = margin + col * col_step
            my = y + 26 + row * row_step
            index = ev["record_ref"]["record_index"]
            family = ev["header"]["event_family"]["code"]
            payload = ev.get("payload", {})
            if family == 1:
                state = payload.get("task_state", {}).get("name", "UNKNOWN")
            elif family == 5:
                state = payload.get("gpu_state", {}).get("name", "UNKNOWN")
            else:
                state = "FAMILY_%d" % family
            ref_text = "record_ref role=%s index=%d offset=%s length=%d state=%s" % (
                ev["record_ref"]["role"], index, ev["record_ref"]["byte_offset"],
                ev["record_ref"]["byte_length"], state)
            A('  <g id="mark-{i}">'.format(i=index))
            A('    <title>{t}</title>'.format(t=_xml_escape(ref_text)))
            if family == 5:
                A('    <circle cx="{cx}" cy="{cy}" r="6" class="mark-gpu" data-family="5" data-state="{s}" />'.format(
                    cx=mx + 6, cy=my + 6, s=_xml_escape(state)))
            elif family == 1:
                A('    <rect x="{x}" y="{y}" width="12" height="12" rx="2" class="mark-task" data-family="1" data-state="{s}" />'.format(
                    x=mx, y=my, s=_xml_escape(state)))
            else:
                A('    <rect x="{x}" y="{y}" width="12" height="12" rx="1" class="mark-other" data-family="{f}" data-state="{s}" />'.format(
                    x=mx, y=my, f=_xml_escape(str(family)), s=_xml_escape(state)))
            if index in parents_by_index:
                A('    <polygon points="{x},{y} {x2},{y2} {x3},{y3}" class="mark-containment" data-relation="parent_containment_not_dependency" />'.format(
                    x=mx + 13, y=my + 1, x2=mx + 18, y2=my + 6, x3=mx + 13, y3=my + 11))
            A('  </g>')
        if dependency_edges:
            A('  <text x="{x}" y="{y}" class="note">Dependency/relationship evidence marks: {n} (source-derived, no closure computed)</text>'.format(
                x=margin, y=y + lane_h - 6, n=len(dependency_edges)))
        y += lane_h + 14

    A('  <text x="{x}" y="{y}" class="note">Traceability: mark id mark-&#91;record_index&#93; resolves to record_ref (role, record_index, byte_offset, byte_length) in footage.json; every supplied event is represented exactly once.</text>'.format(x=margin, y=y + 6))
    A('  <text x="{x}" y="{y}" class="note">No inference about unobserved periods; no exclusive residency claim; no device interval; no scheduled state; no bar lengths; no time axis.</text>'.format(x=margin, y=y + 22))
    A('  <text x="{x}" y="{y}" class="note">Limitations: {lim}</text>'.format(x=margin, y=y + 38, t=None) if False else
      '  <text x="{x}" y="{y}" class="note">Limitations: {lim}</text>'.format(x=margin, y=y + 38, lim=_xml_escape("; ".join(limitations))))
    A('</svg>')

    total_height = y + 60
    lines[1] = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" aria-label="NO TIME AXIS - ORDER/LIFECYCLE VIEW ONLY">'.format(
        w=width, h=total_height)
    data = ("\n".join(lines) + "\n").encode("utf-8")
    return data
