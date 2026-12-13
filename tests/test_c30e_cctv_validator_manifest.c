/* Separate compatibility driver: the validator itself makes no recorder calls.
 * Obtain a real manifest from a fresh local standalone recorder instance, shut
 * it down, and validate the copied manifest offline. No service is involved. */
#include "../c/c30e_cctv_validator.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    c30e_cctv_config cfg = {C30E_CCTV_TIER_DETAILED,
                            2ULL * C30E_CCTV_DEFAULT_BYTE_BUDGET, 8, 2};
    c30e_cctv_run_manifest manifest;
    c30e_cctv_stats stats;
    c30e_v_profile profile;
    c30e_v_provenance provenance;
    c30e_v_input in;
    c30e_v_finding findings[32];
    c30e_v_report report;
    if (c30e_cctv_init(&cfg) != C30E_CCTV_OK) return 1;
    int shutdown_status = c30e_cctv_shutdown();
    if (shutdown_status != C30E_CCTV_OK) return 2;
    int manifest_status = c30e_cctv_get_manifest(&manifest);
    if (manifest_status != C30E_CCTV_OK) return 2;
    c30e_cctv_get_final_stats(&stats);
    if (manifest.schema_version != C30E_CCTV_SCHEMA_VERSION ||
        manifest.registry_slots != cfg.max_producers ||
        manifest.ring_capacity != cfg.ring_capacity ||
        manifest.buffer_capacity_bytes > manifest.byte_budget ||
        stats.outstanding != 0 || stats.pending != 0 ||
        stats.attempted != 0 || stats.accepted != 0 ||
        stats.committed != 0 || stats.collected != 0)
        return 2;
    memset(&profile, 0, sizeof(profile));
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = C30E_CCTV_SCHEMA_VERSION;
    memcpy(profile.run_id, manifest.run_id, sizeof(profile.run_id));
    profile.supported_family_mask = 0x1ff;
    profile.required_dimensions = C30E_V_IMPLEMENTED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;
    profile.expectations_complete = 1;
    profile.task_existence_family_mask = (1u << (C30E_EV_TASK - 1));
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    profile.task_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_ALL;
    profile.clock_scope = C30E_V_CLOCK_SCOPE_NONE;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    memset(&provenance, 0, sizeof(provenance));
    provenance.version = C30E_V_PROVENANCE_VERSION;
    provenance.source_id[0] = 1;
    memcpy(provenance.run_id, manifest.run_id, sizeof(provenance.run_id));
    provenance.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    provenance.expectations_independent = 1;
    provenance.empty_expectations_declared = 1;
    provenance.relationship_expectations_independent = 1;
    provenance.task_existence_independent = 1;
    provenance.order_guaranteed = 1;
    provenance.aggregate_count_trusted = 1;
    provenance.footage_scope_qualified = 1;
    provenance.accounting_counters_trusted = 1;
    provenance.accounting_scope_established = 1;
    provenance.accounting_capture_coherent = 1;
    provenance.accounting_no_counter_wrap = 1;
    memset(&in, 0, sizeof(in));
    in.contract_version = C30E_V_CONTRACT_VERSION;
    in.manifest = &manifest; in.manifest_length = sizeof(manifest);
    in.profile = &profile; in.profile_length = sizeof(profile);
    in.provenance = &provenance; in.provenance_length = sizeof(provenance);
    in.stats = &stats; in.stats_length = sizeof(stats);
    in.stats_run_id = manifest.run_id; in.stats_run_id_length = sizeof(manifest.run_id);
    memset(&report, 0, sizeof(report));
    report.findings = findings; report.findings_capacity = 32;
    int validate_status = c30e_v_validate(&in, &report);
    if (validate_status != C30E_V_OK ||
        report.classification != C30E_V_COMPLETE_FOR_PROFILE ||
        !report.implemented_dimensions_valid || !report.completeness_established ||
        report.dimensions_evaluated != C30E_V_IMPLEMENTED_DIMENSIONS ||
        report.dimensions_interrupted != 0 ||
        report.unqualified_dimensions != 0 ||
        report.analysis_eligibility != C30E_V_ELIG_UNKNOWN ||
        report.accounting[0].result != C30E_V_ACCOUNT_RESULT_BALANCED ||
        report.accounting[1].result != C30E_V_ACCOUNT_RESULT_BALANCED ||
        report.accounting[2].result != C30E_V_ACCOUNT_RESULT_BALANCED ||
        report.accounting[3].result != C30E_V_ACCOUNT_RESULT_BALANCED ||
        report.accounting[4].result != C30E_V_ACCOUNT_RESULT_NONE ||
        report.findings_truncated ||
        manifest.buffer_capacity_events != (uint64_t)manifest.registry_slots * manifest.ring_capacity ||
        manifest.byte_budget != cfg.byte_budget) {
        fprintf(stderr,
                "FAIL: status=%d valid=%u complete=%u truncated=%u "
                "evaluated=%u unqualified=%u findings=%zu\n",
                validate_status, report.implemented_dimensions_valid,
                report.completeness_established, report.findings_truncated,
                report.dimensions_evaluated, report.unqualified_dimensions,
                report.findings_written);
        for (size_t i = 0; i < report.findings_written; ++i)
            fprintf(stderr, "finding=%s severity=%u\n",
                    c30e_v_finding_kind_name(
                        (c30e_v_finding_kind)findings[i].kind),
                    findings[i].severity);
        return 3;
    }
    for (size_t i = 0; i < report.findings_written; ++i)
        if (findings[i].kind == C30E_V_FK_MALFORMED_INPUT) return 4;
    fprintf(stderr,
            "manifest: sizeof=%zu schema_version=%u schema=%s registry_slots=%u "
            "ring_capacity=%u capacity_events=%llu capacity_bytes=%llu budget=%llu\n",
            sizeof(manifest), manifest.schema_version, manifest.schema_string,
            manifest.registry_slots, manifest.ring_capacity,
            (unsigned long long)manifest.buffer_capacity_events,
            (unsigned long long)manifest.buffer_capacity_bytes,
            (unsigned long long)manifest.byte_budget);
    fprintf(stderr,
            "snapshot: sizeof=%zu attempted=%llu accepted=%llu committed=%llu "
            "collected=%llu pending=%llu outstanding=%llu\n",
            sizeof(stats), (unsigned long long)stats.attempted,
            (unsigned long long)stats.accepted,
            (unsigned long long)stats.committed,
            (unsigned long long)stats.collected,
            (unsigned long long)stats.pending,
            (unsigned long long)stats.outstanding);
    fprintf(stderr,
            "validation: status=%d classification=%u complete=%u valid=%u "
            "evaluated=%u interrupted=%u unqualified=%u equations=%u/%u/%u/%u/%u "
            "eligibility=%u\n",
            validate_status, report.classification,
            report.completeness_established,
            report.implemented_dimensions_valid,
            report.dimensions_evaluated, report.dimensions_interrupted,
            report.unqualified_dimensions,
            report.accounting[0].result, report.accounting[1].result,
            report.accounting[2].result, report.accounting[3].result,
            report.accounting[4].result, report.analysis_eligibility);
    fprintf(stderr,
            "PASS: post-shutdown accepted-recorder manifest and FINAL empty "
            "snapshot validate as COMPLETE_FOR_PROFILE\n");
    return 0;
}
