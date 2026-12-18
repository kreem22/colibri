"""Single immutable interpretation model shared by A and D renderers."""
from __future__ import annotations

from collections import Counter, defaultdict
from typing import Any

from . import contract as C
from . import decode as DEC
from . import descriptor as D


def _command_key(header: dict[str, Any], payload: dict[str, Any]) -> tuple[Any, ...]:
    return (header["forward_id"], header["task_id"], payload["device_id"],
            payload["queue_id"], payload["command_id"])


def _key_text(key: tuple[Any, ...]) -> str:
    return "f%s-t%s-d%s-q%s-c%s" % tuple(key)


def _attestation_view(doc: dict[str, Any], instance: str,
                      historical: bool) -> dict[str, Any]:
    result = doc["result"]
    return {
        "instance": instance,
        "attestation_id": doc["attestation_id"],
        "subject_id": doc["subject_id"],
        "role": doc["role"],
        "source_artifact": doc["source_artifact"],
        "api_status": result["api_status"],
        "classification": C.enum_obj(result["classification_code"],
                                     {0: "INDETERMINATE", 1: "DESCRIPTIVE_INCOMPLETE",
                                      2: "COMPLETE_FOR_PROFILE", 3: "INVALID"}),
        "dimensions_evaluated": result["dimensions_evaluated"],
        "dimensions_interrupted": result["dimensions_interrupted"],
        "unqualified_dimensions": result["unqualified_dimensions"],
        "implemented_dimensions_valid": result["implemented_dimensions_valid"],
        "completeness_established": result["completeness_established"],
        "analysis_eligibility": result["analysis_eligibility"],
        "findings_written": result["findings_written"],
        "findings_total": None,
        "findings_truncated": None,
        "findings_field_semantics": {
            "findings_written": "report.findings_written printed by validator driver",
            "findings_total": "UNAVAILABLE_NOT_PRINTED_BY_DRIVER",
            "findings_truncated": "UNAVAILABLE_NOT_PRINTED_BY_DRIVER",
        },
        "findings_detail_available": False,
        "does_not_override_canonical": historical,
        "authority": "caller_supplied_unauthenticated",
    }


def build_model(bundle: dict[str, Any]) -> dict[str, Any]:
    desc = bundle["descriptor"]
    bindings = bundle["bindings"]
    subject = bundle["subject"]
    cfg = bindings["subjects"][subject]
    files = bundle["files"]
    authority = bundle["authority"]
    files_meta = bundle["verified"]

    events = DEC.decode_events(files["events"][0], desc, cfg["expected_counts"]["events"])
    manifest = DEC.decode_manifest(files["manifest"][0], desc)
    stats = DEC.decode_stats(files["stats"][0], desc)
    scope = DEC.decode_scope(files["scope"][0], desc)

    family_counts = Counter(ev["header"]["event_family"]["code"] for ev in events)
    task_ids = {ev["header"]["task_id"] for ev in events
                if ev["header"]["event_family"]["code"] == 1}
    gpu_task_ids = {ev["header"]["task_id"] for ev in events
                    if ev["header"]["event_family"]["code"] == 5}
    union_ids = task_ids | gpu_task_ids
    parents = [ev for ev in events if ev["header"]["event_family"]["code"] == 1
               and ev["header"]["parent_task_id"] != "0"]

    commands: dict[tuple[Any, ...], dict[str, Any]] = {}
    for ev in events:
        if ev["header"]["event_family"]["code"] != 5:
            continue
        key = _command_key(ev["header"], ev["payload"])
        entry = commands.setdefault(key, {
            "key": _key_text(key),
            "forward_id": ev["header"]["forward_id"],
            "task_id": ev["header"]["task_id"],
            "device_id": ev["payload"]["device_id"],
            "queue_id": ev["payload"]["queue_id"],
            "command_id": ev["payload"]["command_id"],
            "encoder_id": ev["payload"]["encoder_id"],
            "dispatch_id": ev["payload"]["dispatch_id"],
            "pipeline_labels": [],
            "observed_states": [],
            "record_refs": [],
        })
        if ev["payload"]["pipeline_label"] not in entry["pipeline_labels"]:
            entry["pipeline_labels"].append(ev["payload"]["pipeline_label"])
        state = ev["payload"]["gpu_state"]
        if state not in entry["observed_states"]:
            entry["observed_states"].append(state)
        entry["record_refs"].append(ev["record_ref"])
    command_list = [commands[k] for k in sorted(commands)]
    labels = Counter(entry["pipeline_labels"][0] for entry in command_list if entry["pipeline_labels"])

    actual_counts = {
        "events": len(events),
        "task_records": family_counts.get(1, 0),
        "gpu_records": family_counts.get(5, 0),
        "distinct_task_family_ids": len(task_ids),
        "distinct_gpu_command_task_ids": len(gpu_task_ids),
        "distinct_union_task_ids": len(union_ids),
        "task_records_with_parent": len(parents),
        "gpu_commands": len(command_list),
        "gemv_commands": labels.get("iq2_xxs_gemv", 0),
        "multi_commands": labels.get("iq2_xxs_multi", 0),
    }
    if actual_counts != cfg["expected_counts"]:
        C.fail("STRUCTURAL", "expected_count_mismatch")

    metadata = bundle["metadata_projection"]
    if metadata["exported"]["event_count"] != str(len(events)):
        C.fail("STRUCTURAL", "metadata_event_count_mismatch")
    if metadata["exported"]["events_size"] != str(len(files["events"][0])):
        C.fail("STRUCTURAL", "metadata_events_size_mismatch")
    if manifest["run_id"] != metadata["exported"].get("snapshot_run_id_hex"):
        C.fail("STRUCTURAL", "manifest_metadata_run_id_mismatch")

    canonical_view = _attestation_view(authority["canonical"],
                                       authority["canonical"]["attestation_id"], False)
    historical_views = [
        _attestation_view(item, item["attestation_id"], True)
        for item in authority["historical"]
    ]
    input_roles = [
        ("events", "primary"), ("manifest", "primary"), ("stats", "primary"),
        ("scope", "primary"), ("metadata", "primary"),
    ]
    if "extraction" in files:
        input_roles.append(("extraction", "primary"))
    input_roles += [("descriptor", "primary"), ("bindings", "primary"),
                    ("canonical_attestation", "primary")]
    input_roles += [("historical_attestation", item["attestation_id"])
                    for item in authority["historical"]]
    if authority["scope_context"] is not None:
        input_roles.append(("scope_context", authority["scope_context"]["context_id"]))
    inputs = []
    for role, instance in input_roles:
        if role in files_meta:
            meta = files_meta[role]
        elif role == "descriptor":
            meta = {"byte_length": len(bundle["descriptor_bytes"]),
                    "sha256": bundle["descriptor_sha256"]}
        elif role == "bindings":
            meta = {"byte_length": len(bundle["bindings_bytes"]),
                    "sha256": bundle["bindings_sha256"]}
        elif role == "canonical_attestation":
            meta = {"byte_length": bundle.get("canonical_byte_length") or len(bundle["canonical_bytes"]),
                    "sha256": authority["canonical_sha256"]}
        elif role == "historical_attestation":
            by_id = {item["attestation_id"]: item for item in authority["historical"]}
            lengths = bundle["historical_bytes"]
            meta = {"byte_length": lengths[instance], "sha256": by_id[instance]["_sha256"]}
        else:
            ctx_meta = authority.get("scope_context_meta")
            if ctx_meta is None:
                C.fail("AUTHORITY", "scope_context_meta_missing")
            meta = ctx_meta
        inputs.append({
            "role": role,
            "instance": instance,
            "media_type": "application/octet-stream" if role in
                          ("events", "manifest", "stats", "scope") else "application/json",
            "byte_length": meta["byte_length"],
            "sha256": meta["sha256"],
        })
    export_id = C.sha256_bytes(C.canonical_bytes({
        "schema": C.SCHEMA_A,
        "profile": C.EXPORT_PROFILE,
        "contract_version": C.CONTRACT_VERSION,
        "exporter": C.PROGRAM + "/" + C.IMPLEMENTATION_VERSION,
        "inputs": inputs,
    }))

    context = authority["scope_context"]
    settled = Counter()
    for entry in command_list:
        for state in entry["observed_states"]:
            if state["name"] == "CONSUMED":
                settled["consumed"] += 1
            elif state["name"] == "DISCARDED":
                settled["discarded"] += 1
            elif state["name"] == "ERROR":
                settled["error"] += 1
            elif state["name"] == "REFUSED":
                settled["refused"] += 1

    per_forward = Counter(entry["forward_id"] for entry in command_list)
    coverage = {
        "entire_model_request": {
            "status": "UNAVAILABLE",
            "reason": "complete_camera_coverage_not_established",
            "caller_context": None if context is None else {
                "whole_request_gpu_commands": context["whole_request_gpu_commands"],
                "prefill_gpu_commands": context["prefill_gpu_commands"],
                "decode_gpu_commands": context["decode_gpu_commands"],
                "camera_admitted_gpu_commands": context["camera_admitted_gpu_commands"],
                "evidence_class": "caller_assertion",
                "source_artifact": context["source_artifact"],
                "assertion": context["assertion"],
            },
        },
        "eligible_forward_scope": {
            "declared_forward_limit": scope["declared_forward_limit"],
            "selected_forward_count": scope["selected_forward_count"],
            "selected_forward_ids": scope["selected_forward_ids"],
            "disposition": scope["disposition"],
            "intentional_exclusions": scope["intentional_exclusions"],
            "status": "DECLARED_SUBSET",
        },
        "camera_admitted_command_scope": {
            "cap_per_forward": desc["profile_invariants"]["gpu_cap_per_forward"],
            "commands_by_selected_forward": {str(k): v for k, v in sorted(per_forward.items())},
            "commands_admitted": len(command_list),
            "status": "DECLARED_BOUNDED_SUBSET",
        },
        "observed_records": {
            "supplied_event_count": len(events),
            "rendered_event_count": len(events),
            **actual_counts,
            "status": "OBSERVED_RECORDS_ONLY",
        },
        "successfully_settled_commands": {
            "observed_consumed": settled.get("consumed", 0),
            "observed_discarded": settled.get("discarded", 0),
            "observed_error": settled.get("error", 0),
            "observed_refused": settled.get("refused", 0),
            "status": "OBSERVED_SETTLEMENT_COUNTS",
            "useful_computation_claim": None,
        },
        "operations_outside_capture_admission": {
            "status": "UNOBSERVED",
            "reason": "outside_admitted_camera_scope_not_recorded",
        },
        "missing_or_lost_admitted_evidence": {
            "qualified_conclusion": "NOT_ESTABLISHED_BY_EXPORTER",
            "raw_stats_preserved": True,
        },
    }

    containment = [{
        "record_ref": ev["record_ref"],
        "source_task_id": ev["header"]["task_id"],
        "parent_task_id": ev["header"]["parent_task_id"],
        "evidence_class": ev["evidence_class"],
        "relationship_class": "containment_not_dependency",
        "root_semantics": "UNPROVEN_BY_EXPORTER",
    } for ev in parents]
    dependency_edges = []
    for ev in events:
        if ev["header"]["event_family"]["code"] == 2:
            dependency_edges.append({
                "record_ref": ev["record_ref"],
                "predecessor_task_id": ev["payload"]["predecessor_task_id"],
                "successor_task_id": ev["payload"]["successor_task_id"],
                "edge_type": ev["payload"]["edge_type"],
                "observed": ev["payload"]["observed"],
                "source_rule": ev["payload"]["source_rule"],
                "evidence_class": ev["evidence_class"],
                "relationship_class": "dependency_or_typed_edge",
            })

    task_views: dict[tuple[Any, ...], dict[str, Any]] = {}
    for ev in events:
        if ev["header"]["event_family"]["code"] != 1:
            continue
        key = (ev["header"]["forward_id"], ev["header"]["task_id"])
        entry = task_views.setdefault(key, {
            "key": "f%s-t%s" % key,
            "forward_id": key[0],
            "task_id": key[1],
            "record_refs": [],
            "observed_states": [],
        })
        entry["record_refs"].append(ev["record_ref"])
        if ev["payload"]["task_state"] not in entry["observed_states"]:
            entry["observed_states"].append(ev["payload"]["task_state"])

    limitations = list(C.LIMITATIONS)
    for item in authority["canonical"]["limitations"]:
        if item not in limitations:
            limitations.append(item)
    limitations.sort()

    managed = (len(events) * 2048 + len(containment) * 128 +
               len(task_views) * 128 + len(command_list) * 256)
    if managed > C.MANAGED_WORKSPACE_TARGET:
        C.fail("LIMIT", "managed_workspace_estimate")

    model = {
        "schema": C.SCHEMA_A,
        "schema_version": 1,
        "export_id": export_id,
        "exporter": {
            "name": C.PROGRAM,
            "contract_version": C.CONTRACT_VERSION,
            "implementation_version": C.IMPLEMENTATION_VERSION,
        },
        "profile": C.EXPORT_PROFILE,
        "subject": subject,
        "inputs": inputs,
        "encoding_rules": {
            "canonical_json": "sorted_keys;separators_comma_colon;utf8;lf;no_floats",
            "integers": "u8/u16/u32 numbers;u64/i64 decimal strings;no_js_safe_range_assumption",
            "enums": "code_number_plus_fixed_name_or_UNKNOWN_CODE_n",
            "null": "explicit_availability_reason;never_zero_default",
        },
        "interpretation": {
            "authority": "caller_supplied_unauthenticated",
            "canonical": canonical_view,
            "historical_attestations": historical_views,
            "limitations_from_attestation": authority["canonical"]["limitations"],
        },
        "source_summary": {
            "manifest": manifest,
            "stats": stats,
            "stats_interpretation": "verbatim_no_exporter_conservation_verdict",
            "scope": scope,
            "metadata_projection": metadata,
            "extraction_projection": bundle["extraction_projection"],
            "descriptor": {
                "descriptor_id": desc["descriptor_id"],
                "sha256": bundle["descriptor_sha256"],
                "abi": desc["abi"],
                "endianness": desc["endianness"],
                "schema_version": desc["schema_version"],
                "record_sizes": desc["record_sizes"],
                "profile_invariants": desc["profile_invariants"],
            },
        },
        "verification": {
            "expected_counts": cfg["expected_counts"],
            "actual_counts": actual_counts,
            "family_counts": {str(k): v for k, v in sorted(family_counts.items())},
            "count_check": "MATCH",
        },
        "coverage": coverage,
        "records": {"events": events},
        "presentation_views": {
            "label": "presentation_projection_only",
            "tasks": [task_views[k] for k in sorted(task_views)],
            "gpu_commands": command_list,
        },
        "relations": {
            "parent_containment": containment,
            "dependency_edges": dependency_edges,
            "note": "parent_containment_is_not_dependency_or_temporal_order",
        },
        "limitations": limitations,
        "resource_accounting": {
            "managed_workspace_estimate_bytes": managed,
            "managed_workspace_target_bytes": C.MANAGED_WORKSPACE_TARGET,
            "estimate_method": "fixed_per_record_estimate;not_a_process_RSS_measurement",
            "capture_ceiling_bytes": C.CAPTURE_CEILING,
            "capture_ceiling_unchanged": True,
        },
    }
    return model
