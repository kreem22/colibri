#!/usr/bin/env python3
"""E2.4D offline qualification campaign runner.

Orchestrates the E2.4D qualification campaign and writes a compact,
self-describing evidence bundle:

  * baseline continuity verification (local HEAD, tracking ref, actual remote)
  * the full accepted regression suite plus the new E2.4D controls
  * per-subject export in fresh bounded child processes with honest peak-RSS,
    wall-time, input-byte and output-byte measurement
  * the independent cross-format reconciliation (read-only, separate from the
    exporter's publication verifier)
  * the deterministic hostile/malformed mutation corpus and its outcomes
  * the privacy / file-access audit
  * the execution-boundary audit
  * the atomic publication failure campaign
  * the complete Q01-Q17 requirement-to-control result matrix
  * the §10.3 twelve-group focused control coverage matrix
  * protected-path verification and an evidence manifest

Test tooling only. No model launch, Metal execution, LLDB, network access,
live recorder or service. The campaign runner is harness behaviour and is
explicitly distinguished from exporter behaviour.

Usage: python3 e24d_campaign.py --evidence-dir <dir> [--baseline <sha>]
"""
from __future__ import annotations

import argparse
import json
import os
import platform
import re
import resource
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent          # c/tests
TESTS = HERE                                    # exporter package parent
REPO = HERE.parent.parent                       # repository root
sys.path.insert(0, str(TESTS))

from c30e_cctv_export import contract as C  # noqa: E402
from c30e_cctv_export import cli as CLI  # noqa: E402
from c30e_cctv_export import decode as DEC  # noqa: E402
from c30e_cctv_export import descriptor as D  # noqa: E402
from c30e_cctv_export import inputs as I  # noqa: E402
from c30e_cctv_export import render as R  # noqa: E402
import test_c30e_cctv_export as T  # noqa: E402
import e24d_independent_check as E24D  # noqa: E402
import test_c30e_cctv_export_e24d as E  # noqa: E402

OUTPUT_NAMES = ("footage.json", "review.md", "sequence.svg", "ledger.jsonl")

EXPECTED_HASHES = {
    "889": {
        "export_id": "6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98",
        "footage.json": "1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af",
        "ledger.jsonl": "026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0",
        "review.md": "28d4f42dc789b671a460dbd0c11f15eadad6b953295f2e64d465d557b013f01d",
        "sequence.svg": "f60378cc101533819ec3ce278bf0425d67692c7215d3603640504631d471b426",
    },
    "17": {
        "export_id": "88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200",
        "footage.json": "707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc",
        "ledger.jsonl": "30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e",
        "review.md": "0316ca01a7d91ebda7d5345eb689a3492a8b4327a8eda542d25db949c453988b",
        "sequence.svg": "05bc205e88d8a5ecd3be9a78a55711a3f678a535ca4ee7c4d91877ef56bd8615",
    },
}

# ---------------------------------------------------------------------------
# Q01-Q17 requirement-to-control matrix.
#   existing  : accepted controls reused from the 134-control baseline
#   new       : E2.4D controls added by this campaign
#   tier      : E2E (end-to-end) / COMPONENT (component-level synthetic)
# ---------------------------------------------------------------------------
MATRIX = [
    {"id": "Q01", "section": "10.2",
     "requirement": "Deterministic byte-identical A/B/C/D and export_id",
     "existing": ["formats.test_23_determinism_across_paths_and_locale",
                  "base.test_40_repeatability",
                  "formats.test_30_cli_publishes_four_files"],
     "new": ["e24d.RetainedEvidenceCampaignControls.test_01_four_format_repeat_across_paths_cwd_and_environment",
             "e24d.RetainedEvidenceCampaignControls.test_03_retained_hashes_and_export_identities_unchanged"],
     "tier": "E2E",
     "expected": "Identical output bytes and export_id across cwd, temp dir, input path and locale/TZ/HOME variation",
     "evidence": "campaign-results.json#/subjects, determinism-matrix.json",
     "limitations": "Determinism is demonstrated for the retained subjects and the environment variables the contract lists; it is not a claim about arbitrary future environments."},
    {"id": "Q02", "section": "10.2",
     "requirement": "Authority binding and fail-closed classification",
     "existing": ["base.test_18_missing_canonical_attestation",
                  "base.test_19_conflicting_canonical_attestation",
                  "base.test_20_cross_subject_attestation",
                  "base.test_21_r6_canonical_substitution_rejected",
                  "base.test_22_historical_do_not_override",
                  "base.test_23_unauthenticated_assertion_label"],
     "new": ["e24d.HostileInputCorpusControls.test_07_authority_role_corpus"],
     "tier": "E2E + COMPONENT",
     "expected": "Missing / conflicting / cross-subject / historical-as-canonical authority is refused with AUTHORITY",
     "evidence": "control-results.json, mutation-corpus.json",
     "limitations": "Authority pins are unchanged; no new canonical pin was created to admit synthetic evidence."},
    {"id": "Q03", "section": "10.2",
     "requirement": "Historical preservation, no r6 override",
     "existing": ["base.test_22_historical_do_not_override",
                  "base.test_63_historical_override_mutation_rejected",
                  "formats.test_06_historical_non_override_and_gpu_notes"],
     "new": ["e24d.IndependentCrossFormatControls.test_01_independent_checker_passes_both_retained_subjects"],
     "tier": "E2E",
     "expected": "All six 889 historical attestations preserved and non-overriding; canonical stays INDETERMINATE mask 9",
     "evidence": "campaign-results.json#/subjects/889, independent-cross-format.json",
     "limitations": "Historical attestations remain caller-supplied and unauthenticated."},
    {"id": "Q04", "section": "10.2",
     "requirement": "Structural decode, portability, layout descriptor",
     "existing": ["base.test_01_descriptor_independent_offsets",
                  "base.test_02_descriptor_detached_digest_and_pin",
                  "base.test_03_altered_descriptor_recomputed_digest_rejected",
                  "base.test_04_unsupported_abi_and_field_range",
                  "base.test_24_truncated_events_rejected",
                  "base.test_25_missing_record_rejected",
                  "base.test_26_trailing_bytes_rejected",
                  "base.test_27_schema_and_size_fields_rejected"],
     "new": ["e24d.HostileInputCorpusControls.test_01_truncated_and_oversized_event_files_rejected",
             "e24d.HostileInputCorpusControls.test_03_unsupported_event_family_and_size_mismatch_rejected",
             "e24d.HostileInputCorpusControls.test_04_descriptor_and_detached_digest_inconsistency"],
     "tier": "E2E + COMPONENT",
     "expected": "Malformed/truncated/oversized evidence and altered descriptors fail closed before output",
     "evidence": "mutation-corpus.json",
     "limitations": "Structural qualification uses the accepted logical descriptor; native ABI portability beyond the pinned descriptor is not re-derived."},
    {"id": "Q05", "section": "10.2",
     "requirement": "Integer fidelity and canonical encoding",
     "existing": ["base.test_08_integer_fidelity_and_canonical_encoding",
                  "base.test_12_temporal_numeric_correction"],
     "new": ["e24d.IndependentCrossFormatControls.test_01_independent_checker_passes_both_retained_subjects"],
     "tier": "E2E",
     "expected": "64-bit values exact decimal strings; sorted keys, LF delimiters, no floats",
     "evidence": "campaign-results.json#/subjects, independent-cross-format.json",
     "limitations": "Integer fidelity is qualified for the values present in the retained evidence; the u64 maximum is not synthesised end-to-end because pinned admission prevents it."},
    {"id": "Q06", "section": "10.2 / 6.3",
     "requirement": "Temporal non-fabrication",
     "existing": ["base.test_33_gpu_timing_non_fabrication",
                  "base.test_34_no_scheduled_state_or_duration",
                  "base.test_35_forced_gpu_time_valid_still_no_interval",
                  "formats.test_14_svg_no_time_axis_or_timestamps",
                  "formats.test_15_svg_no_fabricated_gpu_states"],
     "new": ["e24d.SyntheticTemporalCorpusControls.test_01_zero_and_nonzero_host_fields_differ",
             "e24d.SyntheticTemporalCorpusControls.test_02_gpu_time_valid_does_not_authorize_an_interval",
             "e24d.SyntheticTemporalCorpusControls.test_03_nonzero_host_scheduled_does_not_create_scheduled_state",
             "e24d.SyntheticTemporalCorpusControls.test_04_task_elapsed_is_logical_envelope_only",
             "e24d.SyntheticTemporalCorpusControls.test_05_task_scheduled_cpu_is_not_occupancy",
             "e24d.SyntheticTemporalCorpusControls.test_06_reservation_timestamp_role_is_explicit",
             "e24d.SyntheticTemporalCorpusControls.test_07_retained_subjects_publish_no_temporal_claim"],
     "tier": "E2E + COMPONENT",
     "expected": "No device interval, clock error, SCHEDULED observation, duration, occupancy, critical path or recoverable time is asserted",
     "evidence": "mutation-corpus.json, independent-cross-format.json",
     "limitations": "Trace export remains blocked by CLOCK_QUALIFICATION_REQUIRED; no clock qualification exists."},
    {"id": "Q07", "section": "10.2 / 6.6",
     "requirement": "Coverage and layer separation",
     "existing": ["formats.test_03_six_coverage_layers",
                  "base.test_39_scope_context_caller_assertion",
                  "base.test_45_scope_context_exact_length_hash_preserved"],
     "new": ["e24d.IndependentCrossFormatControls.test_01_independent_checker_passes_both_retained_subjects"],
     "tier": "E2E",
     "expected": "Six coverage layers agree across A, D and B; 3,902 E1 commands and 32 admitted commands stay distinct; no coverage percentage",
     "evidence": "independent-cross-format.json",
     "limitations": "Whole-request coverage remains UNAVAILABLE; supplied E1 scope context is an external caller assertion."},
    {"id": "Q08", "section": "10.2 / 6.4",
     "requirement": "Relationship semantics",
     "existing": ["base.test_36_parent_containment_not_dependency",
                  "formats.test_16_svg_distinguishes_observation_kinds",
                  "formats.test_12_svg_every_event_represented_and_referenced"],
     "new": ["e24d.SyntheticLifecycleCorpusControls.test_09_parent_zero_and_nonzero_are_distinct",
              "e24dr1.RelationshipSemanticsControls.test_01_zero_and_nonzero_parent_identities_remain_distinct",
              "e24dr1.RelationshipSemanticsControls.test_02_self_referencing_parent_is_not_repaired",
              "e24dr1.RelationshipSemanticsControls.test_03_cycle_produces_no_closure_or_transitive_derivation",
              "e24dr1.RelationshipSemanticsControls.test_04_missing_endpoint_stays_missing",
              "e24dr1.RelationshipSemanticsControls.test_05_edge_records_fail_closed_under_the_accepted_descriptor",
              "e24dr1.RelationshipSemanticsControls.test_06_observed_and_unobserved_edge_records_are_preserved"],
     "tier": "E2E + COMPONENT",
     "expected": "Parent containment is shown as containment, never as dependency; zero parent identity is not containment; self-links, cycles and missing endpoints are preserved without repair, closure or inference",
     "evidence": "mutation-corpus.json, independent-cross-format.json",
     "limitations": "Self-links, cycles and missing endpoints are not present in the retained evidence; the exporter does not repair, close or infer edges, so no synthetic end-to-end qualification of those shapes is claimed."},
    {"id": "Q09", "section": "10.2 / 6.5",
     "requirement": "CPU/GPU lifecycle, refusal, error, discard and mutation",
     "existing": ["formats.test_15_svg_no_fabricated_gpu_states",
                  "formats.test_16_svg_distinguishes_observation_kinds"],
     "new": ["e24d.SyntheticLifecycleCorpusControls.test_01_task_state_names_exact",
             "e24d.SyntheticLifecycleCorpusControls.test_02_gpu_state_names_exact",
             "e24d.SyntheticLifecycleCorpusControls.test_03_gpu_refusal_names_exact",
             "e24d.SyntheticLifecycleCorpusControls.test_04_unknown_codes_remain_unknown",
             "e24d.SyntheticLifecycleCorpusControls.test_05_settlement_distinctions_remain_distinct",
             "e24d.SyntheticLifecycleCorpusControls.test_06_error_and_discarded_remain_distinct",
             "e24d.SyntheticLifecycleCorpusControls.test_07_no_settlement_or_interval_asserted_by_semantics",
             "e24d.SyntheticLifecycleCorpusControls.test_08_test_injected_refusal_is_labelled_fixture_only",
             "e24d.SyntheticLifecycleCorpusControls.test_10_synthetic_model_is_marked_synthetic"],
     "tier": "COMPONENT",
     "expected": "TASK states 1-11, GPU states 1-9 and refusal reasons 0-7 map exactly; unknown codes stay UNKNOWN_CODE_n; no state is promoted",
     "evidence": "mutation-corpus.json",
     "limitations": "Component tier: pinned production admission is not bypassed and no canonical pin is created. Settlement is never inferred from completion or counters."},
    {"id": "Q10", "section": "10.2 / 6.6",
     "requirement": "Conservation and stats verbatim, no second validator",
     "existing": ["base.test_38_loss_and_conservation_verbatim",
                  "formats.test_05_counts_authority_and_limitations"],
     "new": ["e24d.IndependentCrossFormatControls.test_01_independent_checker_passes_both_retained_subjects",
             "e24d.ResourceBoundaryControls.test_07_managed_workspace_estimate_within_target",
             "e24dr1.ConservationFactsControls.test_01_nonzero_loss_and_drop_counters_are_preserved_verbatim",
             "e24dr1.ConservationFactsControls.test_02_saturated_drop_epoch_is_preserved",
             "e24dr1.ConservationFactsControls.test_03_nonzero_stats_do_not_produce_a_conservation_verdict"],
     "tier": "E2E",
     "expected": "Raw stats counters and conservation authority are carried verbatim; the exporter emits no own balanced/complete verdict",
     "evidence": "independent-cross-format.json",
     "limitations": "Non-zero loss, drop, pending and abandoned counters are not present in the retained evidence; the exporter displays raw values and never guesses, but no end-to-end synthetic non-zero-loss qualification is claimed."},
    {"id": "Q11", "section": "10.2 / 9.2",
     "requirement": "Privacy allowlist and no forbidden ingestion",
     "existing": ["base.test_48_duplicate_json_key_diagnostic_hides_sentinel",
                  "base.test_49_float_constant_diagnostic_hides_sentinel",
                  "base.test_50_unknown_metadata_field_diagnostic_hides_sentinel",
                  "base.test_51_hostile_label_diagnostic_hides_sentinel",
                  "base.test_52_unknown_subject_diagnostic_hides_sentinel",
                  "formats.test_04_input_bindings_no_paths",
                  "formats.test_07_hostile_markdown_escaping",
                  "formats.test_10_review_unexpected_forbidden_content_rejected"],
     "new": ["e24d.PrivacyFileAccessAuditControls.test_01_forbidden_files_are_never_opened",
             "e24d.PrivacyFileAccessAuditControls.test_02_sentinel_absent_from_all_artifacts_and_streams",
             "e24d.PrivacyFileAccessAuditControls.test_03_export_never_reads_the_subject_evidence_directory",
             "e24dr1.FileAccessAuditControls.test_01_audit_calibration_detects_a_deliberate_forbidden_access",
             "e24dr1.FileAccessAuditControls.test_02_no_forbidden_file_is_accessed_during_the_whole_export",
             "e24dr1.FileAccessAuditControls.test_03_sentinel_is_absent_from_artifacts_streams_and_diagnostics"],
     "tier": "E2E",
     "expected": "Forbidden neighbouring files are never opened, the evidence directory is never enumerated, and no sentinel reaches any artifact, stream or diagnostic",
     "evidence": "privacy-audit.json",
     "limitations": "File-access instrumentation observes the Python-level open path; it does not instrument kernel-level access by other processes."},
    {"id": "Q12", "section": "10.2 / 10.3(9)",
     "requirement": "Hostile and malformed input",
     "existing": ["base.test_28_duplicate_json_keys_rejected",
                  "base.test_29_hostile_json_rejected",
                  "base.test_31_label_hostile_rejected",
                  "base.test_32_privacy_forbidden_role_not_ingested",
                  "formats.test_19_svg_malformed_xml_rejected"],
     "new": ["e24d.HostileInputCorpusControls.test_01_truncated_and_oversized_event_files_rejected",
             "e24d.HostileInputCorpusControls.test_02_event_count_boundaries",
             "e24d.HostileInputCorpusControls.test_03_unsupported_event_family_and_size_mismatch_rejected",
             "e24d.HostileInputCorpusControls.test_04_descriptor_and_detached_digest_inconsistency",
             "e24d.HostileInputCorpusControls.test_05_malformed_json_corpus",
             "e24d.HostileInputCorpusControls.test_06_symlink_and_non_regular_inputs_rejected",
             "e24d.HostileInputCorpusControls.test_07_authority_role_corpus",
             "e24d.HostileInputCorpusControls.test_08_diagnostics_carry_no_source_content_or_path"],
     "tier": "COMPONENT",
     "expected": "Deterministic fail-closed errors; no crash, leak or partial target; diagnostics carry no source content or path",
     "evidence": "mutation-corpus.json",
     "limitations": "Bounded enumerated corpus only. No unbounded fuzzing, no randomness, no retained outputs from hostile inputs."},
    {"id": "Q13", "section": "10.2 / 8.2",
     "requirement": "Bounded resources and output limits",
     "existing": ["base.test_43_output_and_count_limits",
                  "base.test_53_965_records_accepted",
                  "base.test_54_966_records_rejected",
                  "base.test_55_profile_constant_is_965",
                  "formats.test_24_output_size_caps",
                  "formats.test_25_oversize_review_rejected"],
     "new": ["e24d.ResourceBoundaryControls.test_01_accepted_profile_constants_unchanged",
             "e24d.ResourceBoundaryControls.test_02_output_a_cap_exact_and_one_over",
             "e24d.ResourceBoundaryControls.test_03_output_d_cap_exact_and_one_over",
             "e24d.ResourceBoundaryControls.test_04_output_b_and_c_caps_exact_and_one_over",
             "e24d.ResourceBoundaryControls.test_05_aggregate_output_cap_enforced_before_publication",
             "e24d.ResourceBoundaryControls.test_06_total_input_bytes_cap_enforced",
             "e24d.ResourceBoundaryControls.test_07_managed_workspace_estimate_within_target",
             "e24dr1.ResourceBoundaryEnforcementControls.test_01_aggregate_input_cap_is_enforced_at_the_boundary",
             "e24dr1.ResourceBoundaryEnforcementControls.test_02_per_role_limits_are_enforced_at_the_boundary",
             "e24dr1.ResourceBoundaryEnforcementControls.test_03_input_accounting_separates_role_and_authority_bytes",
             "e24dr1.ResourceBoundaryEnforcementControls.test_04_managed_workspace_estimate_is_documented_as_an_estimate"],
     "tier": "E2E + COMPONENT",
     "expected": "Accepted 965-event profile enforced; exact-cap accepted and one-over refused for A/B/C/D, the aggregate and each per-role limit; 64 MiB capture ceiling unchanged",
     "evidence": "resource-report.json, mutation-corpus.json",
     "limitations": "Cap controls use the real rendered sizes of the retained subjects; no maximum-size buffer is allocated for a superficial cap test. The managed workspace figure is the exporter's own fixed-per-record estimate, not an RSS measurement."},
    {"id": "Q14", "section": "10.2 / 10.3(11)",
     "requirement": "Atomic publication and failure handling",
     "existing": ["base.test_41_existing_target_refusal",
                  "base.test_42_atomic_render_failure",
                  "formats.test_26_publication_failure_leaves_no_target",
                  "formats.test_27_existing_target_preserved",
                  "formats.test_28_publication_contains_exactly_four_files"],
     "new": ["e24d.AtomicPublicationFailureControls.test_01_write_failure_for_each_output_leaves_no_target",
             "e24d.AtomicPublicationFailureControls.test_02_fsync_failure_leaves_no_target_or_staging",
             "e24d.AtomicPublicationFailureControls.test_03_rename_failure_leaves_no_target_or_staging",
             "e24d.AtomicPublicationFailureControls.test_04_renderer_failure_leaves_no_target_or_staging",
             "e24d.AtomicPublicationFailureControls.test_05_cross_format_verification_failure_leaves_no_target",
             "e24d.AtomicPublicationFailureControls.test_06_existing_target_untouched_on_refusal",
             "e24d.AtomicPublicationFailureControls.test_07_invalid_destination_refused",
             "e24d.AtomicPublicationFailureControls.test_08_successful_publication_contains_exactly_four_files",
             "e24d.AtomicPublicationFailureControls.test_09_failed_publication_does_not_modify_protected_inputs"],
     "tier": "E2E",
     "expected": "Any failure leaves no published target and no staging residue; an existing target is untouched; success publishes exactly four files",
     "evidence": "atomic-publication.json",
     "limitations": "Failure injection is deterministic and local to the publication mechanism; it does not simulate storage-hardware faults."},
    {"id": "Q15", "section": "10.2 / 10.4",
     "requirement": "Format contracts A/B/C/D",
     "existing": ["formats.test_01_all_eight_sections_present", "formats.test_02_identity_classification_masks_and_unknowns", "formats.test_03_six_coverage_layers", "formats.test_04_input_bindings_no_paths", "formats.test_05_counts_authority_and_limitations", "formats.test_06_historical_non_override_and_gpu_notes", "formats.test_07_hostile_markdown_escaping", "formats.test_08_review_mutation_rejected", "formats.test_09_review_missing_section_rejected", "formats.test_10_review_unexpected_forbidden_content_rejected", "formats.test_11_svg_well_formed_and_required_header", "formats.test_12_svg_every_event_represented_and_referenced", "formats.test_13_svg_metadata_block", "formats.test_14_svg_no_time_axis_or_timestamps", "formats.test_15_svg_no_fabricated_gpu_states", "formats.test_16_svg_distinguishes_observation_kinds", "formats.test_17_svg_forbidden_elements_and_external_resources", "formats.test_18_svg_external_reference_rejected", "formats.test_19_svg_malformed_xml_rejected", "formats.test_20_svg_missing_event_mark_rejected", "formats.test_21_four_format_identity_consistency", "base.test_56_ledger_meta_record_kind", "base.test_57_ledger_one_line_per_source_event_in_order", "base.test_58_cross_output_consistency_verified", "base.test_59_ledger_interrupted_mask_mutation_rejected", "base.test_60_ledger_observed_events_mutation_rejected", "base.test_61_ledger_descriptor_sha_mutation_rejected", "base.test_62_first_event_record_kind_mutation_rejected", "base.test_63_historical_override_mutation_rejected", "base.test_64_standalone_input_digest_bindings_present", "base.test_65_absent_input_digest_bindings_rejected", "base.test_66_incorrect_input_digest_bindings_rejected"],
     "new": ["e24d.IndependentCrossFormatControls.test_01_independent_checker_passes_both_retained_subjects"],
     "tier": "E2E",
     "expected": "A canonical schema complete, B required sections and escaping, C deterministic no-time SVG, D meta plus one ordered line per event; cross-format agreement",
     "evidence": "independent-cross-format.json",
     "limitations": "B is not accepted in an abridged or label-only form for the 889/17 subjects."},
    {"id": "Q16", "section": "10.2 / 10.3(12)",
     "requirement": "Traceability and immutable inputs",
     "existing": ["base.test_07_all_records_byte_offsets",
                  "formats.test_12_svg_every_event_represented_and_referenced",
                  "formats.test_42_both_subjects_pass_full_cross_check"],
     "new": ["e24d.IndependentCrossFormatControls.test_01_independent_checker_passes_both_retained_subjects",
             "e24d.IndependentCrossFormatControls.test_02_independent_checker_detects_export_identity_substitution",
             "e24d.IndependentCrossFormatControls.test_03_independent_checker_detects_record_ref_substitution",
             "e24d.IndependentCrossFormatControls.test_04_checker_is_independent_of_the_publication_verifier",
             "e24d.RetainedEvidenceCampaignControls.test_02_input_bytes_are_immutable_across_a_full_publication",
             "e24dr1.IndependentReconciliationIntegrityControls.test_01_eight_reproduced_findings_are_rejected",
             "e24dr1.IndependentReconciliationIntegrityControls.test_02_systematic_bounded_mutation_corpus",
             "e24dr1.IndependentReconciliationIntegrityControls.test_03_legitimate_artifacts_satisfy_every_obligation",
             "e24dr1.IndependentReconciliationIntegrityControls.test_04_checker_remains_independent_and_source_grounded"],
     "tier": "E2E",
     "expected": "Every record reference resolves to the exact source record bytes with matching identity and lifecycle-state fields; inputs unchanged byte-for-byte",
     "evidence": "independent-cross-format.json",
     "limitations": "The independent checker is qualification tooling; it is not a publication authority and cannot approve an export."},
    {"id": "Q17", "section": "10.2 / 9.3",
     "requirement": "Boundary and non-interference",
     "existing": ["base.test_44_static_boundary_audit"],
     "new": ["e24d.ExecutionBoundaryAuditControls.test_01_runtime_export_launches_no_subprocess_and_no_socket",
             "e24d.ExecutionBoundaryAuditControls.test_02_static_audit_of_the_whole_exporter_package",
             "e24d.ExecutionBoundaryAuditControls.test_03_exporter_package_is_not_linked_into_production",
             "e24d.ExecutionBoundaryAuditControls.test_04_trace_export_remains_blocked",
             "e24dr1.CampaignVerdictAuthorityControls.test_01_skip_never_qualifies_a_requirement",
             "e24dr1.CampaignVerdictAuthorityControls.test_02_fail_error_and_missing_never_qualify",
             "e24dr1.CampaignVerdictAuthorityControls.test_03_ambiguous_control_identity_is_not_qualified",
             "e24dr1.CampaignVerdictAuthorityControls.test_04_ranges_expand_into_exact_test_identities",
             "e24dr1.CampaignVerdictAuthorityControls.test_05_focused_groups_use_the_same_discipline",
             "e24dr1.CampaignVerdictAuthorityControls.test_06_verdict_fails_on_wrong_baseline",
             "e24dr1.CampaignVerdictAuthorityControls.test_07_verdict_fails_on_non_zero_control_process",
             "e24dr1.CampaignVerdictAuthorityControls.test_08_verdict_fails_on_exceeded_resource_target",
             "e24dr1.CampaignVerdictAuthorityControls.test_09_verdict_fails_on_unauthorized_changed_paths",
             "e24dr1.CampaignVerdictAuthorityControls.test_10_verdict_fails_when_a_control_did_not_pass",
             "e24dr1.CampaignVerdictAuthorityControls.test_11_manifest_and_verdict_are_computed_from_one_authority",
             "e24dr1.CampaignVerdictAuthorityControls.test_12_campaign_aborts_before_work_on_a_wrong_baseline"],
     "tier": "E2E",
     "expected": "No model launch, Metal dispatch, LLDB/debugger, live recorder/service, network access or unauthorized subprocess during a real export; trace export refused; the qualification mechanism qualifies only on actual PASS controls and enforces the baseline, resource targets and protected-path scope",
     "evidence": "execution-boundary.json",
     "limitations": "Harness behaviour is distinguished from exporter behaviour: the campaign runner itself launches bounded offline exporter child processes for measurement."},
]

FOCUSED_GROUPS = [
    ("1", "Repeatability", ["formats.test_23_determinism_across_paths_and_locale",
                            "base.test_40_repeatability",
                            "e24d.RetainedEvidenceCampaignControls.test_01_four_format_repeat_across_paths_cwd_and_environment"]),
    ("2", "Attestation role controls", ["base.test_18_missing_canonical_attestation",
                                        "base.test_19_conflicting_canonical_attestation",
                                        "base.test_20_cross_subject_attestation",
                                        "base.test_22_historical_do_not_override",
                                        "e24d.HostileInputCorpusControls.test_07_authority_role_corpus"]),
    ("3", "Layout / byte controls", ["base.test_01_descriptor_independent_offsets",
                                     "base.test_03_altered_descriptor_recomputed_digest_rejected",
                                     "base.test_04_unsupported_abi_and_field_range",
                                     "base.test_24_truncated_events_rejected",
                                     "base.test_26_trailing_bytes_rejected",
                                     "e24d.HostileInputCorpusControls.test_01_truncated_and_oversized_event_files_rejected",
                                     "e24d.HostileInputCorpusControls.test_03_unsupported_event_family_and_size_mismatch_rejected",
                                     "e24d.HostileInputCorpusControls.test_04_descriptor_and_detached_digest_inconsistency"]),
    ("4", "Identity / order controls", ["base.test_07_all_records_byte_offsets",
                                        "base.test_25_missing_record_rejected",
                                        "e24d.IndependentCrossFormatControls.test_03_independent_checker_detects_record_ref_substitution"]),
    ("5", "Temporal emission controls", ["base.test_33_gpu_timing_non_fabrication",
                                         "base.test_34_no_scheduled_state_or_duration",
                                         "base.test_35_forced_gpu_time_valid_still_no_interval",
                                         "e24d.SyntheticTemporalCorpusControls.test_01_zero_and_nonzero_host_fields_differ",
                                         "e24d.SyntheticTemporalCorpusControls.test_02_gpu_time_valid_does_not_authorize_an_interval",
                                         "e24d.SyntheticTemporalCorpusControls.test_03_nonzero_host_scheduled_does_not_create_scheduled_state",
                                         "e24d.SyntheticTemporalCorpusControls.test_04_task_elapsed_is_logical_envelope_only"]),
    ("6", "Lifecycle / refusal mutation controls", ["formats.test_15_svg_no_fabricated_gpu_states",
                                                     "e24d.SyntheticLifecycleCorpusControls.test_01_task_state_names_exact",
                                                     "e24d.SyntheticLifecycleCorpusControls.test_02_gpu_state_names_exact",
                                                     "e24d.SyntheticLifecycleCorpusControls.test_03_gpu_refusal_names_exact",
                                                     "e24d.SyntheticLifecycleCorpusControls.test_04_unknown_codes_remain_unknown",
                                                     "e24d.SyntheticLifecycleCorpusControls.test_05_settlement_distinctions_remain_distinct",
                                                     "e24d.SyntheticLifecycleCorpusControls.test_08_test_injected_refusal_is_labelled_fixture_only"]),
    ("7", "Relationship graph controls", ["base.test_36_parent_containment_not_dependency",
                                          "e24d.SyntheticLifecycleCorpusControls.test_09_parent_zero_and_nonzero_are_distinct"]),
    ("8", "Coverage / loss controls", ["formats.test_03_six_coverage_layers",
                                        "base.test_39_scope_context_caller_assertion",
                                        "e24d.ResourceBoundaryControls.test_07_managed_workspace_estimate_within_target"]),
    ("9", "Privacy / escaping controls", ["base.test_48_duplicate_json_key_diagnostic_hides_sentinel",
                                          "base.test_51_hostile_label_diagnostic_hides_sentinel",
                                          "formats.test_07_hostile_markdown_escaping",
                                          "formats.test_10_review_unexpected_forbidden_content_rejected",
                                          "e24d.PrivacyFileAccessAuditControls.test_01_forbidden_files_are_never_opened",
                                          "e24d.PrivacyFileAccessAuditControls.test_02_sentinel_absent_from_all_artifacts_and_streams"]),
    ("10", "Output limit / streaming controls", ["base.test_43_output_and_count_limits",
                                                 "base.test_53_965_records_accepted",
                                                 "base.test_54_966_records_rejected",
                                                 "formats.test_24_output_size_caps",
                                                 "e24d.ResourceBoundaryControls.test_02_output_a_cap_exact_and_one_over",
                                                 "e24d.ResourceBoundaryControls.test_03_output_d_cap_exact_and_one_over",
                                                 "e24d.ResourceBoundaryControls.test_04_output_b_and_c_caps_exact_and_one_over",
                                                 "e24d.ResourceBoundaryControls.test_05_aggregate_output_cap_enforced_before_publication"]),
    ("11", "Atomicity controls", ["base.test_41_existing_target_refusal",
                                  "base.test_42_atomic_render_failure",
                                  "formats.test_26_publication_failure_leaves_no_target",
                                  "formats.test_27_existing_target_preserved",
                                  "e24d.AtomicPublicationFailureControls.test_01_write_failure_for_each_output_leaves_no_target",
                                  "e24d.AtomicPublicationFailureControls.test_02_fsync_failure_leaves_no_target_or_staging",
                                  "e24d.AtomicPublicationFailureControls.test_03_rename_failure_leaves_no_target_or_staging",
                                  "e24d.AtomicPublicationFailureControls.test_06_existing_target_untouched_on_refusal"]),
    ("12", "Cross-format invariant checker", ["formats.test_21_four_format_identity_consistency",
                                              "formats.test_42_both_subjects_pass_full_cross_check",
                                              "e24d.IndependentCrossFormatControls.test_01_independent_checker_passes_both_retained_subjects",
                                              "e24d.IndependentCrossFormatControls.test_02_independent_checker_detects_export_identity_substitution",
                                              "e24d.IndependentCrossFormatControls.test_03_independent_checker_detects_record_ref_substitution",
                                              "e24d.IndependentCrossFormatControls.test_04_checker_is_independent_of_the_publication_verifier"]),
]


def write_json(path: Path, obj) -> None:
    path.write_bytes(C.canonical_bytes(obj) + b"\n")


def git(*args) -> str:
    proc = subprocess.run(["git", "-C", str(REPO)] + list(args),
                          capture_output=True, text=True, check=False)
    return proc.stdout.strip() if proc.returncode == 0 else ""


def git_ok(*args) -> bool:
    proc = subprocess.run(["git", "-C", str(REPO)] + list(args),
                          capture_output=True, text=True, check=False)
    return proc.returncode == 0


def verify_baseline(expected: str) -> dict:
    """Verify the expected baseline before any campaign work.

    The campaign runs on a tree descended from the authorized baseline, so the
    baseline must be an ancestor of HEAD and the three heads must agree."""
    local = git("rev-parse", "HEAD")
    tracking = git("rev-parse", "fork/feature-C30E-CCTV")
    remote_proc = subprocess.run(
        ["git", "-C", str(REPO), "ls-remote", "fork",
         "refs/heads/feature-C30E-CCTV"],
        capture_output=True, text=True, check=False)
    remote = remote_proc.stdout.split()[0] if remote_proc.stdout.split() else ""
    ancestor = git_ok("merge-base", "--is-ancestor", expected, "HEAD")
    count = git("rev-list", "--count", "%s..HEAD" % expected)
    return {
        "authorized_baseline": expected,
        "local_head": local,
        "tracking_ref": tracking,
        "actual_remote_head": remote,
        "branch": git("rev-parse", "--abbrev-ref", "HEAD"),
        "heads_agree": local == tracking == remote,
        "baseline_is_ancestor": ancestor,
        "commit_count": int(count or 0),
        "commits": git("rev-list", "%s..HEAD" % expected).split(),
        "all_match": bool(local == tracking == remote and ancestor),
    }


CHILD_SCRIPT = r"""
import json, os, resource, sys, time
from pathlib import Path
sys.path.insert(0, %(tests)r)
from c30e_cctv_export import cli as CLI, render as R, contract as C
import test_c30e_cctv_export as T
subject = %(subject)r
root = Path(%(root)r)
files = T.copy_subject(root, subject)
input_bytes = sum(Path(p).stat().st_size for p in files.values())
start = time.monotonic()
args = T.cli_args(subject, files, root / "out")
parsed = CLI.build_parser().parse_args(args)
bundle, model = CLI.prepare(parsed)
payloads = {"footage.json": R.render_footage(model),
            "review.md": R.render_review(model),
            "sequence.svg": R.render_svg(model),
            "ledger.jsonl": R.render_ledger(model)}
CLI.publish(str(root / "out"), payloads, model)
elapsed = time.monotonic() - start
out = root / "out"
result = {
    "export_id": model["export_id"],
    "input_bytes": input_bytes,
    "output_bytes": {name: (out / name).stat().st_size for name in payloads},
    "output_sha256": {name: C.sha256_bytes((out / name).read_bytes()) for name in payloads},
    "managed_workspace_estimate_bytes": model["resource_accounting"]["managed_workspace_estimate_bytes"],
    "managed_workspace_estimate_method": model["resource_accounting"]["estimate_method"],
    "managed_workspace_target_bytes": model["resource_accounting"]["managed_workspace_target_bytes"],
    "published_inputs": [{"role": item["role"], "instance": item["instance"],
                          "byte_length": item["byte_length"]}
                         for item in model["inputs"]],
    "source_role_input_bytes": input_bytes,
    "wall_seconds": elapsed,
    "peak_rss_self": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
    "classification": model["interpretation"]["canonical"]["classification"],
    "unqualified_mask": model["interpretation"]["canonical"]["unqualified_dimensions"],
    "record_count": len(model["records"]["events"]),
}
print(json.dumps(result))
"""


def run_child_export(subject: str, workdir: Path) -> tuple[dict, int, str]:
    script = CHILD_SCRIPT % {"tests": str(TESTS), "subject": subject,
                             "root": str(workdir)}
    proc = subprocess.run([sys.executable, "-c", script], cwd=str(workdir),
                          capture_output=True, text=True, check=False)
    if proc.returncode != 0:
        raise RuntimeError("child export failed: " + proc.stderr.strip())
    return json.loads(proc.stdout.strip().splitlines()[-1]), proc.returncode, script


def rss_units() -> tuple[str, int]:
    """ru_maxrss unit handling: Darwin reports bytes, Linux reports KiB."""
    if platform.system() == "Darwin":
        return "bytes", 1
    return "KiB", 1024


CONTROL_SCRIPT = (
    "import json, sys, unittest, io\n"
    "sys.path.insert(0, %r)\n"
    "modules = %r\n"
    "class RecordingResult(unittest.TestResult):\n"
    "    def __init__(self, *args, **kwargs):\n"
    "        super().__init__(*args, **kwargs)\n"
    "        self.outcomes = {}\n"
    "    def addSuccess(self, test):\n"
    "        super().addSuccess(test)\n"
    "        self.outcomes.setdefault(test.id(), 'PASS')\n"
    "    def addFailure(self, test, err):\n"
    "        super().addFailure(test, err)\n"
    "        self.outcomes[test.id().split(' (')[0]] = 'FAIL'\n"
    "    def addError(self, test, err):\n"
    "        super().addError(test, err)\n"
    "        self.outcomes[test.id().split(' (')[0]] = 'FAIL'\n"
    "    def addSkip(self, test, reason):\n"
    "        super().addSkip(test, reason)\n"
    "        self.outcomes[test.id().split(' (')[0]] = 'SKIP'\n"
    "    def addSubTest(self, test, subtest, outcome):\n"
    "        super().addSubTest(test, subtest, outcome)\n"
    "        if outcome is not None and not outcome.result:\n"
    "            self.outcomes[test.id().split(' (')[0]] = 'FAIL'\n"
    "loader = unittest.TestLoader()\n"
    "suite = loader.loadTestsFromNames(modules)\n"
    "runner = unittest.TextTestRunner(stream=io.StringIO(), verbosity=0,\n"
    "                                 resultclass=RecordingResult)\n"
    "result = runner.run(suite)\n"
    "problems = []\n"
    "for test, problem in result.failures + result.errors:\n"
    "    problems.append({'id': test.id(),\n"
    "                     'problem': problem.strip().splitlines()[-1][:240]})\n"
    "print(json.dumps({'tests_run': result.testsRun,\n"
    "                  'failures': len(result.failures),\n"
    "                  'errors': len(result.errors),\n"
    "                  'skipped': len(result.skipped),\n"
    "                  'ok': result.wasSuccessful(),\n"
    "                  'problems': problems,\n"
    "                  'outcomes': result.outcomes}))\n"
)


def run_controls(evidence: Path) -> tuple[dict, dict[str, str]]:
    """Run the accepted regression suite plus the new E2.4D controls in a
    fresh child process and record every control outcome."""
    modules = ["test_c30e_cctv_export", "test_c30e_cctv_export_formats",
               "test_c30e_cctv_export_e24d", "test_c30e_cctv_export_e24dr1"]
    script = CONTROL_SCRIPT % (str(TESTS), modules)
    proc = subprocess.run([sys.executable, "-c", script], cwd=str(TESTS),
                          capture_output=True, text=True, check=False)
    payload = json.loads(proc.stdout.strip().splitlines()[-1])
    outcomes = payload.pop("outcomes")
    payload["exit_status"] = proc.returncode
    payload["command"] = ("python3 -m unittest " + " ".join(modules))
    payload["modules"] = modules
    payload["existing_control_modules"] = modules[:2]
    payload["new_control_modules"] = modules[2:]
    write_json(evidence / "control-results.json", payload)
    return payload, outcomes


def normalise_control_id(identifier: str) -> str:
    """Map a unittest id onto the short id used in the matrix.

    The accepted base and format suites use unique method names across the
    whole file, so only the method name is retained. The E2.4D suite numbers
    its methods per class, so the class name is retained there."""
    if identifier.startswith("test_c30e_cctv_export_e24dr1."):
        return "e24dr1." + identifier.split(".", 1)[1]
    if identifier.startswith("test_c30e_cctv_export_e24d."):
        return "e24d." + identifier.split(".", 1)[1]
    if identifier.startswith("test_c30e_cctv_export_formats."):
        return "formats." + identifier.rsplit(".", 1)[1]
    if identifier.startswith("test_c30e_cctv_export."):
        return "base." + identifier.rsplit(".", 1)[1]
    return identifier


REQUIRED_CONTROL_MODULES = ("test_c30e_cctv_export",
                            "test_c30e_cctv_export_formats",
                            "test_c30e_cctv_export_e24d",
                            "test_c30e_cctv_export_e24dr1")

# Most severe non-PASS outcome first: the reported status must never be a
# PASS when any required control did not pass.
NON_PASS_PRIORITY = ("MISSING", "AMBIGUOUS", "UNKNOWN", "ERROR", "FAIL", "SKIP")


def _flatten_suite(suite):
    for item in suite:
        if isinstance(item, unittest.TestSuite):
            yield from _flatten_suite(item)
        else:
            yield item


def required_control_inventory() -> dict[str, list[str]]:
    """The independently established required control inventory: the declared
    test identities of the accepted and new control suites. This is a static
    inventory of declared obligations, not an execution result, so a control
    that failed to run can never drop out of the requirement."""
    loader = unittest.TestLoader()
    inventory: dict[str, list[str]] = {}
    for module in REQUIRED_CONTROL_MODULES:
        for test in _flatten_suite(loader.loadTestsFromName(module)):
            inventory.setdefault(normalise_control_id(test.id()), []).append(
                test.id())
    return inventory


def expand_control_range(reference: str,
                          inventory: dict[str, list[str]]) -> list[str] | None:
    """Expand a range reference such as 'formats.test_01..test_03' into the
    exact required test identities it covers. Expansion is performed against
    the independently established required inventory, never against the
    executed results, so a control that did not run cannot disappear from the
    requirement. A range is never a qualification result in its own right."""
    match = re.fullmatch(r"(.+)\.test_(\d+)\.\.test_(\d+)", reference)
    if not match:
        return None
    prefix = match.group(1)
    low, high = int(match.group(2)), int(match.group(3))
    selected = []
    for identity in inventory:
        digits = re.match(re.escape(prefix) + r"\.test_(\d+)", identity)
        if digits and low <= int(digits.group(1)) <= high:
            selected.append(identity)
    return sorted(set(selected))


def _worst_outcome(outcomes: list[str]) -> str:
    for candidate in NON_PASS_PRIORITY:
        if candidate in outcomes:
            return candidate
    return "PASS"


def resolve_control(reference: str, status: dict[str, str],
                    index: dict[str, list[str]],
                    inventory: dict[str, list[str]]) -> dict:
    """Resolve one required control reference into exact identities and an
    outcome.

    Every required control must resolve to exactly one expected test identity
    and an actual PASS. Missing, skipped, failed, errored, unknown and
    ambiguous controls never qualify."""
    expanded = expand_control_range(reference, inventory)
    identities: list[str] = []
    outcomes: list[str] = []
    problems: list[str] = []
    if expanded is not None:
        if not expanded:
            return {"reference": reference, "identities": [], "status": "MISSING",
                    "problems": ["range %r covers no required control identity"
                                 % reference]}
        candidates = expanded
    else:
        if reference not in inventory:
            return {"reference": reference, "identities": [], "status": "UNKNOWN",
                    "problems": ["control %r is not in the required inventory"
                                 % reference]}
        candidates = [reference]
    for identity in candidates:
        required_raw = inventory.get(identity, [])
        executed_raw = index.get(identity, [])
        if len(required_raw) > 1 or len(executed_raw) > 1:
            outcomes.append("AMBIGUOUS")
            problems.append("control %r resolves to %d test identities"
                            % (identity, max(len(required_raw),
                                              len(executed_raw))))
            continue
        if not executed_raw:
            outcomes.append("MISSING")
            problems.append("required control %r was not executed" % identity)
            continue
        raw_id = executed_raw[0]
        identities.append(raw_id)
        outcome = status.get(raw_id, "MISSING")
        outcomes.append(outcome)
        if outcome != "PASS":
            problems.append("required control %r did not pass (%s)"
                            % (identity, outcome))
    if not outcomes:
        return {"reference": reference, "identities": [], "status": "MISSING",
                "problems": problems or ["no outcome for %r" % reference]}
    final = "PASS" if all(item == "PASS" for item in outcomes) \
        else _worst_outcome(outcomes)
    return {"reference": reference, "identities": sorted(identities),
            "status": final, "problems": problems}


def build_control_index(status: dict[str, str]) -> dict[str, list[str]]:
    index: dict[str, list[str]] = {}
    for key in status:
        index.setdefault(normalise_control_id(key), []).append(key)
    return index


def build_matrix(status: dict[str, str],
                 inventory: dict[str, list[str]] | None = None) -> list[dict]:
    """Build the Q01-Q17 matrix. A requirement qualifies only when every
    referenced control resolved to exactly one expected identity and actually
    passed."""
    if inventory is None:
        inventory = required_control_inventory()
    index = build_control_index(status)
    rows = []
    for entry in MATRIX:
        controls = []
        for reference in list(entry["existing"]) + list(entry["new"]):
            controls.append(resolve_control(reference, status, index, inventory))
        row = dict(entry)
        row["controls"] = controls
        row["actual"] = ("PASS"
                         if all(item["status"] == "PASS" for item in controls)
                         else "FAIL")
        row["remaining_limitations"] = entry["limitations"]
        rows.append(row)
    return rows


def required_controls_outcome(status: dict[str, str],
                               inventory: dict[str, list[str]]) -> dict:
    """Every required control must have been executed exactly once and
    actually passed."""
    index = build_control_index(status)
    problems = []
    for identity, required_raw in sorted(inventory.items()):
        if len(required_raw) > 1:
            problems.append("%r is ambiguous" % identity)
            continue
        executed = index.get(identity, [])
        if len(executed) != 1:
            problems.append("%r was executed %d times" % (identity,
                                                           len(executed)))
            continue
        outcome = status.get(executed[0])
        if outcome != "PASS":
            problems.append("%r did not pass (%s)" % (identity, outcome))
    return {"required_controls": len(inventory),
            "executed_controls": len(status),
            "problems": problems,
            "complete": not problems}


def run_mutation_corpus(evidence: Path) -> dict:
    """Deterministic, explicitly enumerated hostile / malformed corpus."""
    desc = E.descriptor_doc()
    blob17 = (T.E17 / "events.bin").read_bytes()
    cases = []

    def record(identity: str, tier: str, expected: str, outcome: str, detail: str):
        cases.append({"identity": identity, "tier": tier,
                      "expected": expected, "outcome": outcome,
                      "detail": detail})

    def attempt(identity, tier, expected, fn):
        try:
            fn()
            outcome = ("ACCEPTED_AS_UNKNOWN" if expected == "ACCEPTED_AS_UNKNOWN"
                       else "ACCEPTED")
            record(identity, tier, expected, outcome, "no error raised")
        except C.ExportError as exc:
            record(identity, tier, expected, "REJECTED",
                   "%s:%s" % (exc.code, exc.detail))
        except Exception as exc:  # pragma: no cover - must not happen
            record(identity, tier, expected, "UNEXPECTED",
                   type(exc).__name__ + ":" + str(exc)[:120])

    attempt("events/truncated_record", "COMPONENT", "REJECTED",
            lambda: DEC.decode_events(blob17[:-1], desc))
    attempt("events/trailing_bytes", "COMPONENT", "REJECTED",
            lambda: DEC.decode_events(blob17 + b"\x00" * 512, desc, 17))
    attempt("events/count_966_over_profile", "COMPONENT", "REJECTED",
            lambda: DEC.decode_events(
                b"".join((T.E889 / "events.bin").read_bytes()[
                    (i % 889) * 512:(i % 889) * 512 + 512] for i in range(966)),
                desc))
    attempt("events/unsupported_family", "COMPONENT", "REJECTED",
            lambda: DEC.decode_events(
                bytes(bytearray(blob17[:512])[:4] + b"\x63" +
                      bytearray(blob17[:512])[5:]), desc))
    attempt("events/event_size_mismatch", "COMPONENT", "REJECTED",
            lambda: DEC.decode_events(
                (lambda b: (struct.pack_into("<I", b, 8, 999), bytes(b))[1])(
                    bytearray(blob17[:512])), desc))
    attempt("json/duplicate_key", "COMPONENT", "REJECTED",
            lambda: C.strict_json(b'{"a":1,"a":2}', "hostile"))
    attempt("json/nan_constant", "COMPONENT", "REJECTED",
            lambda: C.strict_json(b'{"a":NaN}', "hostile"))
    attempt("json/infinity_constant", "COMPONENT", "REJECTED",
            lambda: C.strict_json(b'{"a":Infinity}', "hostile"))
    attempt("json/float_value", "COMPONENT", "REJECTED",
            lambda: C.strict_json(b'{"a":1.5}', "hostile"))
    attempt("json/excessive_nesting", "COMPONENT", "REJECTED",
            lambda: C.strict_json(b'{"a":' + b"[" * 40 + b"]" * 40 + b"}",
                                  "hostile"))
    attempt("json/invalid_utf8", "COMPONENT", "REJECTED",
            lambda: C.strict_json(b"\xff\xfe{}", "hostile"))
    attempt("descriptor/altered_descriptor_id", "COMPONENT", "REJECTED",
            lambda: D.load_descriptor_bytes(
                json.dumps({**desc, "descriptor_id": "unknown/1"},
                           sort_keys=True, separators=(",", ":")).encode(),
                "0" * 64, str(T.DESC_SHA)))
    attempt("descriptor/wrong_detached_digest", "COMPONENT", "REJECTED",
            lambda: D.load_descriptor_bytes(
                T.DESC.read_bytes(), "0" * 64, str(T.DESC_SHA)))
    attempt("authority/missing_canonical", "COMPONENT", "REJECTED",
            lambda: I.bind_attestations(
                I.load_bindings(str(T.BINDINGS)), "m5a-17-fixture", [], [], None))
    attempt("authority/conflicting_canonical", "COMPONENT", "REJECTED",
            lambda: I.bind_attestations(
                I.load_bindings(str(T.BINDINGS)), "m5a-17-fixture",
                [str(T.CANON_17), str(T.CANON_17)], [], None))
    attempt("input/symlink_role_file", "COMPONENT", "REJECTED", _symlink_case)
    attempt("lifecycle/task_state_unknown_code", "COMPONENT", "ACCEPTED_AS_UNKNOWN",
            lambda: DEC.decode_events(
                E.patch_field(E.subject_records("17")[0], desc, "task",
                              "task_state", 99), desc))
    attempt("lifecycle/gpu_state_unknown_code", "COMPONENT", "ACCEPTED_AS_UNKNOWN",
            lambda: DEC.decode_events(
                E.patch_field(
                    next(r for r in E.subject_records("17") if r[4] == 5),
                    desc, "gpu", "gpu_state", 88), desc))

    summary = {
        "schema": "c30e.cctv.e24d.mutation-corpus/1",
        "bounded": True,
        "randomised": False,
        "retained_outputs": 0,
        "cases": cases,
        "unexpected": [item["identity"] for item in cases
                       if item["outcome"] == "UNEXPECTED"],
        "not_rejected": [item["identity"] for item in cases
                         if item["expected"] == "REJECTED"
                         and item["outcome"] != "REJECTED"],
        "unknown_not_preserved": [item["identity"] for item in cases
                                  if item["expected"] == "ACCEPTED_AS_UNKNOWN"
                                  and item["outcome"] != "ACCEPTED_AS_UNKNOWN"],
    }
    write_json(evidence / "mutation-corpus.json", summary)
    return summary


def _symlink_case():
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        target = root / "real.bin"
        target.write_bytes(b"x" * 16)
        link = root / "link.bin"
        link.symlink_to(target)
        C.read_role_file(str(link), "events", 1024)


def run_privacy_audit(evidence: Path) -> dict:
    sentinel = "E24D-PRIVATE-SENTINEL-9f2c"
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        files = T.copy_subject(root, "889")
        subject_dir = Path(files["events"]).parent
        forbidden = ["prompt.txt", "request.bin", "environment.json",
                     "protocol.raw", "model.gguf"]
        for name in forbidden:
            (subject_dir / name).write_text(sentinel + "\n")
        opened: list[str] = []
        real_open = io_open()
        import builtins

        def recording_open(file, *args, **kwargs):
            try:
                opened.append(str(file))
            except Exception:
                pass
            return real_open(file, *args, **kwargs)

        with mock_patch_builtins(recording_open):
            _bundle, model = E.prepare(root, "889")
            artifacts = E.payloads(model)
        violations = [name for name in forbidden
                      if any(str(subject_dir / name) in path for path in opened)]
        leaked = [name for name, data in artifacts.items()
                  if sentinel.encode() in data]
    report = {
        "schema": "c30e.cctv.e24d.privacy-audit/1",
        "method": "instrumented builtins.open during a genuine export; "
                  "forbidden neighbouring files placed in the subject directory",
        "forbidden_files": forbidden,
        "forbidden_files_opened": violations,
        "sentinel": sentinel,
        "sentinel_found_in_artifacts": leaked,
        "opened_path_count": len(opened),
        "passed": not violations and not leaked,
    }
    write_json(evidence / "privacy-audit.json", report)
    return report


def io_open():
    import builtins
    return builtins.open


def mock_patch_builtins(replacement):
    from unittest import mock
    return mock.patch("builtins.open", side_effect=replacement)


def run_execution_boundary_audit(evidence: Path) -> dict:
    package = TESTS / "c30e_cctv_export"
    implementation = ("__init__.py", "__main__.py", "contract.py", "decode.py",
                      "descriptor.py", "inputs.py", "model.py", "render.py",
                      "cli.py", "formats.py")
    forbidden = ("import socket", "import subprocess", "import ctypes",
                 "import lldb", "import requests", "import urllib", "eval(",
                 "exec(", "os.system(", "popen(", "Metal", "objc_",
                 "ctypes.CDLL")
    hits = []
    for name in implementation:
        text = (package / name).read_text()
        for token in forbidden:
            if token in text:
                hits.append("%s:%s" % (name, token))
    makefile = (REPO / "c" / "Makefile").read_text()
    linked = "c30e_cctv_export" in makefile
    report = {
        "schema": "c30e.cctv.e24d.execution-boundary/1",
        "static_method": "token audit of the exporter implementation modules",
        "implementation_modules": list(implementation),
        "static_violations": hits,
        "linked_into_production_makefile": linked,
        "harness_note": "the campaign runner launches bounded offline exporter "
                        "child processes for measurement; that is harness "
                        "behaviour, not exporter behaviour",
        "runtime_control": "e24d.ExecutionBoundaryAuditControls."
                           "test_01_runtime_export_launches_no_subprocess_and_no_socket",
        "trace_gate": "CLOCK_QUALIFICATION_REQUIRED (refusal asserted by "
                      "e24d.ExecutionBoundaryAuditControls.test_04)",
        "passed": not hits and not linked,
    }
    write_json(evidence / "execution-boundary.json", report)
    return report


def run_atomic_publication_campaign(evidence: Path) -> dict:
    """Deterministic failure injection against the genuine publication unit."""
    from unittest import mock
    results = []

    def residue(root: Path) -> list[str]:
        return [p.name for p in root.iterdir()
                if p.name.startswith(".c30e-export-")]

    def scenario(name, rule, fn, root: Path, target: Path):
        entry = {"scenario": name, "rule": rule}
        try:
            fn()
            entry["outcome"] = "PUBLISHED"
        except Exception as exc:
            entry["outcome"] = type(exc).__name__
            entry["detail"] = str(exc)[:160]
        entry["target_present"] = target.exists()
        entry["staging_residue"] = residue(root)
        if target.exists() and target.is_dir():
            entry["published_files"] = sorted(p.name for p in target.iterdir())
        results.append(entry)

    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        _bundle, model = E.prepare(root, "17")
        artifacts = E.payloads(model)
        out = root / "out"

        scenario("success", "PUBLISHED_EXACTLY_FOUR_FILES",
                 lambda: CLI.publish(str(out), artifacts, model), root, out)
        shutil.rmtree(out, ignore_errors=True)

        def existing_target():
            out.mkdir()
            (out / "sentinel.txt").write_text("untouched")
            CLI.publish(str(out), artifacts, model)

        scenario("existing_target", "REFUSED_TARGET_UNTOUCHED",
                 existing_target, root, out)
        shutil.rmtree(out, ignore_errors=True)

        missing = root / "missing" / "out"
        scenario("invalid_destination", "REFUSED_PARENT_MISSING",
                 lambda: CLI.publish(str(missing), artifacts, model),
                 root, missing)

        for output_name in OUTPUT_NAMES:
            def failing_write(output_name=output_name):
                import io
                real_open = io.open

                def failing_open(file, mode="r", *args, **kwargs):
                    if "xb" in str(mode) and str(file).endswith(output_name):
                        raise OSError(5, "injected write failure")
                    return real_open(file, mode, *args, **kwargs)

                with mock.patch("builtins.open", side_effect=failing_open):
                    CLI.publish(str(out), artifacts, model)

            scenario("write_failure:" + output_name,
                     "REFUSED_NO_TARGET_NO_STAGING", failing_write, root, out)
            shutil.rmtree(out, ignore_errors=True)

        for label, target_obj in (
                ("fsync_failure", mock.patch(
                    "os.fsync", side_effect=OSError(5, "injected fsync"))),
                ("rename_failure", mock.patch(
                    "os.rename", side_effect=OSError(5, "injected rename")))):
            def failing(target_obj=target_obj):
                with target_obj:
                    CLI.publish(str(out), artifacts, model)

            scenario(label, "REFUSED_NO_TARGET_NO_STAGING", failing, root, out)
            shutil.rmtree(out, ignore_errors=True)

        def cross_check_failure():
            with mock.patch.object(
                    CLI, "cross_check_all",
                    side_effect=C.ExportError("RENDER", "injected")):
                CLI.publish(str(out), artifacts, model)

        scenario("cross_format_verification_failure",
                 "REFUSED_NO_TARGET_NO_STAGING", cross_check_failure,
                 root, out)
        shutil.rmtree(out, ignore_errors=True)

    def satisfied(item: dict) -> bool:
        rule = item["rule"]
        if rule == "PUBLISHED_EXACTLY_FOUR_FILES":
            return (item["outcome"] == "PUBLISHED"
                    and item.get("published_files") == sorted(OUTPUT_NAMES))
        if rule == "REFUSED_TARGET_UNTOUCHED":
            return (item["outcome"] != "PUBLISHED"
                    and item.get("published_files") == ["sentinel.txt"])
        if rule == "REFUSED_PARENT_MISSING":
            return item["outcome"] != "PUBLISHED" and not item["target_present"]
        return (item["outcome"] != "PUBLISHED"
                and not item["target_present"]
                and not item["staging_residue"])

    report = {
        "schema": "c30e.cctv.e24d.atomic-publication/1",
        "method": "deterministic local failure injection into the genuine "
                  "four-file publication mechanism, disposable directories only; "
                  "retained evidence is never mutated",
        "scenarios": results,
        "passed": all(satisfied(item) for item in results),
    }
    write_json(evidence / "atomic-publication.json", report)
    return report


HANDOVER_PATH = "docs/sessions/COLIBRI_SESSION_HANDOVER.md"

# E2.4DR1R1 authorized scope. Exact file authorizations are matched exactly:
# a lookalike such as "c/tests/e24d_campaign.py.bak" is NOT authorized. Only
# the NEW evidence directory of this campaign is authorized, and only its
# run-<timestamp>/<file> level. Earlier evidence trees (E2.4D, E2.4DR1) are
# historical and are not recursively authorized.
AUTHORIZED_SCOPES = {
    "e24dr1r1": {
        "files": frozenset({
            "c/tests/e24d_campaign.py",
            "c/tests/test_c30e_cctv_export_e24dr1.py",
            "docs/experiments/C30E_E2_4DR1R1_WORKING.md",
            HANDOVER_PATH,
        }),
        "evidence_root": "docs/experiments/evidence/C30E_E2_4DR1R1/",
    },
}
DEFAULT_SCOPE = "e24dr1r1"


class AuthorizedScope:
    """Exact file authorizations plus one explicitly authorized new evidence
    directory boundary. No prefix matching over file names, no recursive
    authorization of earlier evidence trees."""

    def __init__(self, name: str, files: frozenset[str], evidence_root: str):
        self.name = name
        self.files = files
        self.evidence_root = evidence_root

    def permits(self, path: str) -> bool:
        if path in self.files:
            return True
        if not path.startswith(self.evidence_root):
            return False
        remainder = path[len(self.evidence_root):]
        parts = remainder.split("/")
        # Exactly run-<timestamp>/<file>: no sibling directories, no nested
        # trees and no lookalike file names.
        return (len(parts) == 2 and parts[0].startswith("run-")
                and bool(parts[1]) and ".." not in parts[1])

    def describe(self) -> dict:
        return {"scope": self.name,
                "exact_files": sorted(self.files),
                "new_evidence_root": self.evidence_root,
                "evidence_root_rule": "run-<timestamp>/<file> only"}


def get_scope(name: str = DEFAULT_SCOPE) -> AuthorizedScope:
    profile = AUTHORIZED_SCOPES[name]
    return AuthorizedScope(name, profile["files"], profile["evidence_root"])


def protected_path_scope(changed_paths: list[str],
                         scope: AuthorizedScope | None = None) -> list[str]:
    """Paths changed outside the authorized scope. The campaign verdict
    enforces this; recording the changed paths is not enough."""
    scope = scope or get_scope()
    outside = []
    for path in changed_paths:
        if scope.permits(path):
            continue
        outside.append(path)
    return sorted(outside)


def dirty_paths() -> list[str]:
    """Tracked paths whose content differs from the recorded revision."""
    out = []
    for line in git("status", "--porcelain",
                     "--untracked-files=all").splitlines():
        if len(line) < 4:
            continue
        path = line[3:].strip()
        if " -> " in path:
            path = path.split(" -> ")[-1].strip()
        out.append(path)
    return out


def dirty_paths_outside_scope(scope: AuthorizedScope | None = None,
                              dirty: list[str] | None = None
                              ) -> tuple[list[str], list[str]]:
    """Dirty tracked content outside the authorized scope, and dirty tracked
    content inside the code tree. Protected dirty content must never be used
    to qualify a tree that differs from the recorded revision."""
    scope = scope or get_scope()
    if dirty is None:
        dirty = dirty_paths()
    outside = sorted({path for path in dirty if not scope.permits(path)})
    code = sorted({path for path in dirty if path.startswith("c/tests/")})
    return outside, code


def handover_content_is_append_only(head_lines: list[str],
                                    current_lines: list[str]) -> bool:
    """Pure append-only rule: the committed content must be an exact prefix of
    the current content, with nothing removed or rewritten."""
    if len(current_lines) < len(head_lines):
        return False
    return current_lines[:len(head_lines)] == head_lines


def handover_append_only_respected() -> bool:
    """The handover obligation is append-only: the committed content must be
    an exact prefix of the current content, with nothing removed."""
    head = git("show", "HEAD:" + HANDOVER_PATH)
    if not head:
        return False
    path = REPO / HANDOVER_PATH
    if not path.exists():
        return False
    return handover_content_is_append_only(
        head.split("\n"), path.read_text(encoding="utf-8").split("\n"))


def evaluate_campaign_verdict(*, baseline_ok: bool,
                               control_exit_status: int,
                               controls_ok: bool,
                               control_failures: int,
                               control_errors: int,
                               required_controls: dict,
                               matrix: list[dict],
                               focused: list[dict],
                               mutation_corpus: dict,
                               privacy: dict,
                               boundary: dict,
                               atomic: dict,
                               subjects: dict,
                               resource_ok: bool,
                               changed_paths: list[str],
                               scope: AuthorizedScope,
                               dirty_outside_scope: list[str],
                               dirty_code_paths: list[str],
                               handover_append_only: bool,
                               committed_range: dict) -> dict:
    """The single authority for the campaign verdict. Every required outcome
    must hold; the manifest and the verdict are computed from this same
    function so they cannot disagree."""
    outside = protected_path_scope(changed_paths, scope)
    outcomes = {
        "baseline_match": bool(baseline_ok),
        "control_process_exit_ok": control_exit_status == 0,
        "controls_ok": bool(controls_ok) and control_failures == 0
                       and control_errors == 0,
        "required_controls_complete": bool(required_controls["complete"]),
        "q01_q17_complete": all(row["actual"] == "PASS" for row in matrix),
        "focused_groups_complete": all(item["status"] == "PASS"
                                        for item in focused),
        "mutation_corpus_clean": (not mutation_corpus["unexpected"]
                                  and not mutation_corpus["not_rejected"]
                                  and not mutation_corpus["unknown_not_preserved"]),
        "privacy_audit_passed": bool(privacy["passed"]),
        "execution_boundary_passed": bool(boundary["passed"]),
        "atomic_publication_passed": bool(atomic["passed"]),
        "independent_cross_check_passed": all(
            subjects[subject]["independent_cross_check_passed"]
            for subject in subjects),
        "output_hashes_match": all(subjects[subject]["output_hashes_match"]
                                   for subject in subjects),
        "export_identities_match": all(
            subjects[subject]["export_id_match"] for subject in subjects),
        "resource_targets_within_budget": bool(resource_ok),
        "protected_path_scope_respected": not outside,
        "protected_dirty_content_absent": (not dirty_outside_scope
                                           and not dirty_code_paths),
        "handover_append_only_respected": bool(handover_append_only),
        "implementation_commit_bound": not dirty_code_paths,
        "committed_range_bound": bool(committed_range.get("bound")),
    }
    return {
        "outcomes": outcomes,
        "outcome_count": len(outcomes),
        "qualified": all(outcomes.values()),
        "paths_outside_authorized_scope": outside,
        "dirty_paths_outside_authorized_scope": sorted(dirty_outside_scope),
        "dirty_code_paths": sorted(dirty_code_paths),
        "authorized_scope": scope.describe(),
        "required_controls": required_controls,
        "committed_range": committed_range,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--evidence-dir", required=True)
    parser.add_argument("--baseline", required=True)
    parser.add_argument("--scope", default=DEFAULT_SCOPE,
                        help="authorized scope profile enforced by the verdict")
    args = parser.parse_args()
    evidence = Path(args.evidence_dir).resolve()
    if evidence.exists():
        print("evidence directory already exists", file=sys.stderr)
        return 2
    evidence.mkdir(parents=True)

    baseline = verify_baseline(args.baseline)
    write_json(evidence / "baseline-verification.json", baseline)
    if not baseline["all_match"]:
        print("baseline verification failed; no campaign work performed: "
              + json.dumps(baseline, sort_keys=True), file=sys.stderr)
        return 3

    controls, status = run_controls(evidence)
    scope = get_scope(args.scope)
    inventory = required_control_inventory()
    required = required_controls_outcome(status, inventory)
    matrix = build_matrix(status, inventory)
    write_json(evidence / "q01-q17-matrix.json", {
        "schema": "c30e.cctv.e24d.q01-q17-matrix/1",
        "requirements": len(matrix),
        "complete": all(row["actual"] == "PASS" for row in matrix),
        "rows": matrix,
    })

    focused = []
    index = build_control_index(status)
    for number, title, controls_list in FOCUSED_GROUPS:
        outcomes = []
        for reference in controls_list:
            outcomes.append(resolve_control(reference, status, index, inventory))
        focused.append({"group": number, "title": title,
                        "controls": outcomes,
                        "status": ("PASS"
                                   if all(item["status"] == "PASS"
                                          for item in outcomes)
                                   else "FAIL")})
    write_json(evidence / "focused-control-coverage.json", {
        "schema": "c30e.cctv.e24d.focused-control-coverage/1",
        "contract_section": "10.3",
        "groups": focused,
        "complete": all(item["status"] == "PASS" for item in focused),
    })

    subjects = {}
    units, rss_factor = rss_units()
    for subject in ("889", "17"):
        with tempfile.TemporaryDirectory() as td:
            work = Path(td)
            result, exit_status, script = run_child_export(subject, work)
            out = work / "out"
            reconciliation = E.independent_reconcile(subject, work, out)
            write_json(evidence / ("independent-cross-format-%s.json" % subject),
                       reconciliation)
            expected = EXPECTED_HASHES[subject]
            subjects[subject] = {
                "export_id": result["export_id"],
                "export_id_expected": expected["export_id"],
                "export_id_match": result["export_id"] == expected["export_id"],
                "classification": result["classification"],
                "unqualified_mask": result["unqualified_mask"],
                "record_count": result["record_count"],
                "input_bytes": result["input_bytes"],
                "source_role_input_bytes": result["source_role_input_bytes"],
                "complete_input_set_bytes": sum(
                    item["byte_length"] for item in result["published_inputs"]),
                "authority_and_descriptor_input_bytes": sum(
                    item["byte_length"] for item in result["published_inputs"]
                    if item["role"] not in ("events", "manifest", "stats",
                                            "scope", "metadata", "extraction")),
                "managed_workspace_estimate_method":
                    result["managed_workspace_estimate_method"],
                "output_bytes": result["output_bytes"],
                "output_sha256": result["output_sha256"],
                "output_hashes_match": all(
                    result["output_sha256"][name] == expected[name]
                    for name in OUTPUT_NAMES),
                "managed_workspace_estimate_bytes":
                    result["managed_workspace_estimate_bytes"],
                "managed_workspace_target_bytes": C.MANAGED_WORKSPACE_TARGET,
                "managed_workspace_within_target":
                    result["managed_workspace_estimate_bytes"]
                    <= C.MANAGED_WORKSPACE_TARGET,
                "wall_seconds": round(result["wall_seconds"], 4),
                "peak_rss_bytes": result["peak_rss_self"] * rss_factor,
                "rss_target_bytes": C.RSS_TARGET,
                "rss_within_target": result["peak_rss_self"] * rss_factor
                                     <= C.RSS_TARGET,
                "child_exit_status": exit_status,
                "independent_cross_check_passed": reconciliation["failed"] == 0,
                "independent_cross_check_failed": reconciliation["failed"],
            }

    write_json(evidence / "campaign-results.json", {
        "schema": "c30e.cctv.e24d.campaign-results/1",
        "baseline": baseline,
        "controls": controls,
        "subjects": subjects,
        "capture_ceiling_bytes": C.CAPTURE_CEILING,
        "capture_ceiling_unchanged": True,
        "resource_note": "the 67,108,864-byte capture ceiling is a camera-path "
                         "obligation and is not the offline exporter budget; "
                         "the exporter targets 16 MiB managed workspace and "
                         "128 MiB process RSS",
    })

    write_json(evidence / "resource-report.json", {
        "schema": "c30e.cctv.e24d.resource-report/1",
        "method": "each subject exported in a fresh bounded child process; "
                  "the child reports its own getrusage(RUSAGE_SELF).ru_maxrss "
                  "and wall time; ru_maxrss unit is %s on this platform "
                  "(Darwin bytes, Linux KiB)" % units,
        "rss_unit": units,
        "rss_conversion_factor": rss_factor,
        "rss_target_bytes": C.RSS_TARGET,
        "managed_workspace_target_bytes": C.MANAGED_WORKSPACE_TARGET,
        "capture_ceiling_bytes": C.CAPTURE_CEILING,
        "capture_ceiling_note": "camera capture-path obligation; not the "
                                "offline exporter budget and not conflated "
                                "with it",
        "input_accounting_note": "source_role_input_bytes counts the copied "
                                 "source-role evidence files only; the complete "
                                 "input set additionally carries the descriptor, "
                                 "bindings, canonical attestation, historical "
                                 "attestations and the scope context",
        "managed_workspace_estimate_note":
            "managed_workspace_estimate_bytes is the exporter's own "
            "fixed-per-record estimate of owned decoded structures, indexes, "
            "render buffers and caches. It is NOT a process measurement: it "
            "excludes the interpreter and operating-system baseline, the "
            "retained input bytes on disk and the output bytes, and it must "
            "not be read as a direct measurement of resident memory. Peak RSS "
            "is measured separately in fresh bounded child processes.",
        "subjects": {subject: {
            "source_role_input_bytes": subjects[subject]["source_role_input_bytes"],
            "complete_input_set_bytes": subjects[subject]["complete_input_set_bytes"],
            "authority_and_descriptor_input_bytes":
                subjects[subject]["authority_and_descriptor_input_bytes"],
            "output_bytes": subjects[subject]["output_bytes"],
            "managed_workspace_estimate_bytes":
                subjects[subject]["managed_workspace_estimate_bytes"],
            "managed_workspace_estimate_method":
                subjects[subject]["managed_workspace_estimate_method"],
            "peak_rss_bytes": subjects[subject]["peak_rss_bytes"],
            "rss_within_target": subjects[subject]["rss_within_target"],
            "wall_seconds": subjects[subject]["wall_seconds"],
        } for subject in subjects},
        "all_within_targets": all(
            subjects[subject]["rss_within_target"]
            and subjects[subject]["managed_workspace_within_target"]
            for subject in subjects),
    })

    mutation_corpus = run_mutation_corpus(evidence)
    privacy = run_privacy_audit(evidence)
    boundary = run_execution_boundary_audit(evidence)
    atomic = run_atomic_publication_campaign(evidence)

    changed = git("diff", "--name-only", args.baseline).splitlines()
    outside_scope = protected_path_scope(changed, scope)
    dirty_outside, dirty_code = dirty_paths_outside_scope(scope)
    handover_ok = handover_append_only_respected()
    implementation_commit = git("rev-parse", "HEAD")
    committed_range = {
        "baseline": args.baseline,
        "head": implementation_commit,
        "implementation_commit": implementation_commit,
        "commit_count": baseline["commit_count"],
        "commits": baseline["commits"],
        "baseline_is_ancestor": baseline["baseline_is_ancestor"],
        "changed_paths_since_baseline": changed,
        "bound": bool(baseline["baseline_is_ancestor"] and implementation_commit),
        "note": "the evidence qualifies the implementation commit named above; "
                "a later evidence-only publication commit is identified "
                "separately and is not part of the tested implementation",
    }
    write_json(evidence / "protected-paths.json", {
        "schema": "c30e.cctv.e24dr1.protected-paths/1",
        "authorized_scope": scope.describe(),
        "changed_paths_since_baseline": changed,
        "paths_outside_authorized_scope": outside_scope,
        "scope_respected": not outside_scope,
        "dirty_paths_outside_authorized_scope": dirty_outside,
        "dirty_code_paths": dirty_code,
        "handover_append_only_respected": handover_ok,
        "campaign_artifacts_written_after_this_check": [
            "protected-paths.json", "campaign-verdict.json",
            "evidence-manifest.json"],
        "note": "Existing exporter implementation files, the accepted 134 "
                "controls, descriptors, bindings, authority pins, historical "
                "evidence, contracts and production sources are unchanged. "
                "The campaign verdict enforces this scope. The three campaign "
                "artifacts listed above are written after this check and are "
                "themselves inside the authorized evidence directory.",
    })

    resource_ok = all(
        subjects[subject]["rss_within_target"]
        and subjects[subject]["managed_workspace_within_target"]
        for subject in subjects)
    verdict = evaluate_campaign_verdict(
        baseline_ok=baseline["all_match"],
        control_exit_status=controls["exit_status"],
        controls_ok=controls["ok"],
        control_failures=controls["failures"],
        control_errors=controls["errors"],
        required_controls=required,
        matrix=matrix,
        focused=focused,
        mutation_corpus=mutation_corpus,
        privacy=privacy,
        boundary=boundary,
        atomic=atomic,
        subjects=subjects,
        resource_ok=resource_ok,
        changed_paths=changed,
        scope=scope,
        dirty_outside_scope=dirty_outside,
        dirty_code_paths=dirty_code,
        handover_append_only=handover_ok,
        committed_range=committed_range)
    write_json(evidence / "campaign-verdict.json", verdict)

    manifest = {
        "schema": C.SCHEMA_MANIFEST,
        "campaign": "C30E E2.4D",
        "baseline": args.baseline,
        "profile": C.EXPORT_PROFILE,
        "camera_profile": C.CAMERA_PROFILE,
        "publication_unit": list(OUTPUT_NAMES),
        "controls": {
            "file": "control-results.json",
            "sha256": C.sha256_bytes((evidence / "control-results.json").read_bytes()),
            "tests_run": controls["tests_run"],
            "failures": controls["failures"],
            "errors": controls["errors"],
            "ok": controls["ok"],
        },
        "artifacts": {
            name: {"byte_length": (evidence / name).stat().st_size,
                   "sha256": C.sha256_bytes((evidence / name).read_bytes())}
            for name in sorted(p.name for p in evidence.iterdir())
            if (evidence / name).is_file()
        },
        "subjects": {subject: {"export_id": subjects[subject]["export_id"],
                               "outputs": subjects[subject]["output_sha256"]}
                     for subject in subjects},
        "outcomes": verdict["outcomes"],
        "qualified": verdict["qualified"],
        "committed_range": committed_range,
    }
    write_json(evidence / "evidence-manifest.json", manifest)

    ok = all(manifest["outcomes"].values())
    print(json.dumps(manifest["outcomes"], indent=2, sort_keys=True))
    print("CAMPAIGN", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
