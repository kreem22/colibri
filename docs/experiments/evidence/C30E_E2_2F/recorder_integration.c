#include "../../../../c/c30e_cctv_validator.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static c30e_v_finding findings[C30E_V_MAX_FINDINGS_RETAINED];

static void profile_init(c30e_v_profile *profile,
                         const c30e_cctv_run_manifest *manifest) {
    memset(profile, 0, sizeof(*profile));
    profile->version = C30E_V_PROFILE_VERSION;
    profile->schema_version = C30E_CCTV_SCHEMA_VERSION;
    memcpy(profile->run_id, manifest->run_id, sizeof(profile->run_id));
    profile->supported_family_mask = 0x3ffu;
    profile->required_dimensions = C30E_V_IMPLEMENTED_DIMENSIONS;
    profile->wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile->require_expectations = 1;
    profile->require_snapshot = 1;
    profile->expectations_complete = 1;
    profile->task_existence_family_mask = 1u << (C30E_EV_TASK - 1u);
    profile->parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile->cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    profile->task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile->parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile->dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile->supported_clock_domains = C30E_V_CLOCK_DOMAIN_ALL;
    profile->validity_policy = C30E_V_VALIDITY_BASELINE;
    profile->accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile->footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;
}

static void provenance_init(c30e_v_provenance *provenance,
                            const c30e_cctv_run_manifest *manifest) {
    memset(provenance, 0, sizeof(*provenance));
    provenance->version = C30E_V_PROVENANCE_VERSION;
    provenance->source_id[0] = 0x5c;
    memcpy(provenance->run_id, manifest->run_id,
           sizeof(provenance->run_id));
    provenance->snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    provenance->expectations_independent = 1;
    provenance->order_guaranteed = 1;
    provenance->no_wrap_certified = 1;
    provenance->aggregate_count_trusted = 1;
    provenance->empty_expectations_declared = 0;
    provenance->relationship_expectations_independent = 1;
    provenance->task_existence_independent = 1;
    provenance->accounting_counters_trusted = 1;
    provenance->accounting_scope_established = 1;
    provenance->accounting_capture_coherent = 1;
    provenance->accounting_no_counter_wrap = 1;
    provenance->footage_scope_qualified = 1;
}

static c30e_v_status validate_copy(
    const c30e_cctv_run_manifest *manifest, const c30e_cctv_stats *stats,
    const c30e_cctv_event *event, int include_event,
    const c30e_v_expected_event *expected, c30e_v_report *report) {
    c30e_v_profile profile;
    c30e_v_provenance provenance;
    c30e_v_event_view view;
    c30e_v_input input;
    memset(&input, 0, sizeof(input));
    profile_init(&profile, manifest);
    provenance_init(&provenance, manifest);
    view.bytes = (const uint8_t *)event;
    view.length = event->hdr.event_size;
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = manifest;
    input.manifest_length = sizeof(*manifest);
    input.events = include_event ? &view : NULL;
    input.event_count = include_event ? 1u : 0u;
    input.stats = stats;
    input.stats_length = sizeof(*stats);
    input.stats_run_id = manifest->run_id;
    input.stats_run_id_length = sizeof(manifest->run_id);
    input.expected = expected;
    input.expected_count = 1;
    input.profile = &profile;
    input.profile_length = sizeof(profile);
    input.provenance = &provenance;
    input.provenance_length = sizeof(provenance);
    memset(findings, 0, sizeof(findings));
    memset(report, 0, sizeof(*report));
    report->findings = findings;
    report->findings_capacity = C30E_V_MAX_FINDINGS_RETAINED;
    return c30e_v_validate(&input, report);
}

static int report_complete(const c30e_v_report *report) {
    unsigned positive = 0;
    for (size_t i = 0; i < report->findings_written; ++i)
        if (findings[i].kind == C30E_V_FK_EVIDENCE_COMPLETE)
            positive++;
    return report->classification == C30E_V_COMPLETE_FOR_PROFILE &&
        report->completeness_established == 1 &&
        report->implemented_dimensions_valid == 1 &&
        report->dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
        report->dimensions_interrupted == 0 &&
        report->unqualified_dimensions == 0 &&
        report->findings_truncated == 0 &&
        report->analysis_eligibility == C30E_V_ELIG_UNKNOWN &&
        positive == 1;
}

int main(void) {
    const uint64_t task_id = 0x2f2f;
    c30e_cctv_config config = {
        C30E_CCTV_TIER_DETAILED,
        2ULL * C30E_CCTV_DEFAULT_BYTE_BUDGET,
        8,
        2
    };
    c30e_cctv_run_manifest manifest;
    c30e_cctv_stats stats;
    c30e_cctv_event copied_event;
    c30e_cctv_sink sink;
    c30e_v_expected_event expected;
    c30e_cctv_expected_event recorder_expected;
    c30e_v_report report;
    uint32_t producer_id = UINT32_MAX;
    memset(&manifest, 0, sizeof(manifest));
    memset(&stats, 0, sizeof(stats));
    memset(&copied_event, 0, sizeof(copied_event));
    memset(&sink, 0, sizeof(sink));
    memset(&expected, 0, sizeof(expected));
    memset(&recorder_expected, 0, sizeof(recorder_expected));

    if (c30e_cctv_init(&config) != C30E_CCTV_OK) return 1;
    if (c30e_cctv_producer_register(&producer_id) != C30E_CCTV_OK) return 2;
    expected.producer_id = producer_id;
    expected.producer_sequence = 0;
    expected.task_id = task_id;
    expected.check_task_id = 1;
    recorder_expected.producer_id = producer_id;
    recorder_expected.producer_sequence = 0;
    recorder_expected.payload_tag = task_id;
    if (c30e_cctv_emit_tag(producer_id, task_id) != C30E_CCTV_OK) return 3;
    if (c30e_cctv_collector_bind() != C30E_CCTV_OK) return 4;
    if (c30e_cctv_sink_init(&sink, 4) != C30E_CCTV_OK) return 5;
    if (c30e_cctv_collect(&sink) != 1 || sink.count != 1) return 6;
    if (c30e_cctv_sink_verify(&sink, &recorder_expected, 1) != C30E_CCTV_OK ||
        sink.missing != 0 || sink.unexpected != 0 || sink.duplicates != 0)
        return 7;
    memcpy(&copied_event, &sink.events[0], sizeof(copied_event));
    if (c30e_cctv_producer_retire(producer_id) != C30E_CCTV_OK) return 8;
    if (c30e_cctv_collector_unbind() != C30E_CCTV_OK) return 9;
    c30e_cctv_sink_free(&sink);
    if (c30e_cctv_shutdown() != C30E_CCTV_OK) return 10;
    if (c30e_cctv_get_manifest(&manifest) != C30E_CCTV_OK) return 11;
    c30e_cctv_get_final_stats(&stats);

    if (manifest.schema_version != C30E_CCTV_SCHEMA_VERSION ||
        memcmp(manifest.run_id, copied_event.hdr.run_id,
               sizeof(manifest.run_id)) != 0 ||
        stats.attempted != 1 || stats.accepted != 1 ||
        stats.committed != 1 || stats.collected != 1 ||
        stats.pending != 0 || stats.outstanding != 0 ||
        stats.registrations != 1 || stats.registrations_attempted != 1)
        return 12;

    int status = validate_copy(&manifest, &stats, &copied_event, 1,
                               &expected, &report);
    int actual_complete = report_complete(&report);
    printf("recorder_manifest size=%zu schema_version=%u schema=%s"
           " registry_slots=%u ring_capacity=%u aggregate_events=%" PRIu64
           " aggregate_bytes=%" PRIu64 " byte_budget=%" PRIu64 "\n",
           sizeof(manifest), manifest.schema_version, manifest.schema_string,
           manifest.registry_slots, manifest.ring_capacity,
           manifest.buffer_capacity_events, manifest.buffer_capacity_bytes,
           manifest.byte_budget);
    printf("event size=%u producer=%u sequence=%u task=%" PRIu64
           " final_snapshot_size=%zu\n",
           copied_event.hdr.event_size, copied_event.hdr.producer_id,
           copied_event.hdr.producer_sequence, copied_event.hdr.task_id,
           sizeof(stats));
    printf("recorder_stats attempted=%" PRIu64 " accepted=%" PRIu64
           " committed=%" PRIu64 " collected=%" PRIu64
           " registrations=%" PRIu64 "/%" PRIu64 "\n",
           stats.attempted, stats.accepted, stats.committed, stats.collected,
           stats.registrations, stats.registrations_attempted);
    printf("actual_evidence status=%d class=%u complete=%u valid=%u"
           " evaluated=%u interrupted=%u unqualified=%u eligibility=%u\n",
           status, report.classification, report.completeness_established,
           report.implemented_dimensions_valid, report.dimensions_evaluated,
           report.dimensions_interrupted, report.unqualified_dimensions,
           report.analysis_eligibility);
    if (status != C30E_V_OK || !actual_complete) return 13;

    status = validate_copy(&manifest, &stats, &copied_event, 0,
                           &expected, &report);
    int removed_complete = report_complete(&report);
    int missing = 0, reconciliation = 0;
    for (size_t i = 0; i < report.findings_written; ++i) {
        if (findings[i].kind == C30E_V_FK_EXPECTED_MISSING) missing++;
        if (findings[i].kind == C30E_V_FK_RECONCILIATION_CONTRADICTION)
            reconciliation++;
    }
    printf("removed_evidence status=%d class=%u complete=%u"
           " expected_missing=%d reconciliation_contradiction=%d\n",
           status, report.classification, report.completeness_established,
           missing, reconciliation);
    if (status != C30E_V_OK || removed_complete || missing == 0 ||
        reconciliation == 0 ||
        report.analysis_eligibility != C30E_V_ELIG_UNKNOWN)
        return 14;
    puts("PASS: actual recorder evidence validates; removal cannot manufacture completeness");
    return 0;
}
