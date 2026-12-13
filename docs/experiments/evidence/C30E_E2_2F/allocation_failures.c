#include "../../../../c/c30e_cctv_validator.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t fail_at;
static size_t allocation_calls;
static c30e_v_finding findings[C30E_V_MAX_FINDINGS_RETAINED];

void *e2f_calloc(size_t count, size_t size) {
    allocation_calls++;
    if (allocation_calls == fail_at) return NULL;
    return calloc(count, size);
}

static void set_failure(size_t target) {
    fail_at = target;
    allocation_calls = 0;
}

static void build_positive_input(c30e_cctv_run_manifest *manifest,
                                 c30e_cctv_stats *stats,
                                 c30e_v_profile *profile,
                                 c30e_v_provenance *provenance,
                                 c30e_cctv_task_event *record,
                                 c30e_v_event_view *view,
                                 c30e_v_expected_event *expected,
                                 uint16_t *timing,
                                 c30e_v_input *input) {
    memset(manifest, 0, sizeof(*manifest));
    manifest->schema_version = C30E_CCTV_SCHEMA_VERSION;
    memcpy(manifest->schema_string, C30E_CCTV_SCHEMA_STRING,
           sizeof(C30E_CCTV_SCHEMA_STRING));
    for (size_t i = 0; i < sizeof(manifest->run_id); ++i)
        manifest->run_id[i] = (uint8_t)(0x40u + i);
    manifest->ring_capacity = 2;
    manifest->registry_slots = 2;
    manifest->buffer_capacity_events = 4;
    manifest->buffer_capacity_bytes = 4u * C30E_CCTV_MAX_EVENT_SIZE;
    manifest->byte_budget = C30E_CCTV_DEFAULT_BYTE_BUDGET;

    memset(stats, 0, sizeof(*stats));
    stats->attempted = 1;
    stats->accepted = 1;
    stats->committed = 1;
    stats->collected = 1;
    stats->registrations = 1;
    stats->registrations_attempted = 1;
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
    memset(provenance, 0, sizeof(*provenance));
    provenance->version = C30E_V_PROVENANCE_VERSION;
    provenance->source_id[0] = 0x49;
    memcpy(provenance->run_id, manifest->run_id, sizeof(provenance->run_id));
    provenance->snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    provenance->expectations_independent = 1;
    provenance->order_guaranteed = 1;
    provenance->no_wrap_certified = 1;
    provenance->aggregate_count_trusted = 1;
    provenance->relationship_expectations_independent = 1;
    provenance->task_existence_independent = 1;
    provenance->accounting_counters_trusted = 1;
    provenance->accounting_scope_established = 1;
    provenance->accounting_capture_coherent = 1;
    provenance->accounting_no_counter_wrap = 1;
    provenance->footage_scope_qualified = 1;

    memset(record, 0, sizeof(*record));
    record->hdr.schema_version = C30E_CCTV_SCHEMA_VERSION;
    record->hdr.event_family = C30E_EV_TASK;
    record->hdr.event_size = sizeof(*record);
    record->hdr.timestamp_ns = 100;
    record->hdr.clock_domain = C30E_CLOCK_HOST_MONOTONIC;
    record->hdr.observation_grade = C30E_GRADE_DIRECT;
    record->hdr.validity_flags = 1;
    memcpy(record->hdr.run_id, manifest->run_id, sizeof(record->hdr.run_id));
    record->hdr.producer_id = 1;
    record->hdr.producer_sequence = 0;
    record->hdr.task_id = 100;
    record->task_state = C30E_TASK_CREATED;
    view->bytes = (const uint8_t *)record;
    view->length = sizeof(*record);
    memset(expected, 0, sizeof(*expected));
    expected->producer_id = 1;
    expected->producer_sequence = 0;
    expected->task_id = 100;
    expected->check_task_id = 1;
    *timing = 0;

    memset(input, 0, sizeof(*input));
    input->contract_version = C30E_V_CONTRACT_VERSION;
    input->manifest = manifest;
    input->manifest_length = sizeof(*manifest);
    input->events = view;
    input->event_count = 1;
    input->stats = stats;
    input->stats_length = sizeof(*stats);
    input->stats_run_id = manifest->run_id;
    input->stats_run_id_length = sizeof(manifest->run_id);
    input->expected = expected;
    input->expected_count = 1;
    input->profile = profile;
    input->profile_length = sizeof(*profile);
    input->provenance = provenance;
    input->provenance_length = sizeof(*provenance);
    input->timing_availability = timing;
    input->timing_availability_count = 1;
}

int main(void) {
    c30e_cctv_run_manifest manifest;
    c30e_cctv_stats stats;
    c30e_v_profile profile;
    c30e_v_provenance provenance;
    c30e_cctv_task_event record;
    c30e_v_event_view view;
    c30e_v_expected_event expected;
    uint16_t timing;
    c30e_v_input input;
    c30e_v_report report;
    build_positive_input(&manifest, &stats, &profile, &provenance,
                         &record, &view, &expected, &timing, &input);

    size_t failures_seen = 0;
    for (size_t target = 1; target <= 128; ++target) {
        set_failure(target);
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = C30E_V_MAX_FINDINGS_RETAINED;
        c30e_v_status status = c30e_v_validate(&input, &report);
        if (allocation_calls < target) {
            set_failure(0);
            memset(&report, 0, sizeof(report));
            report.findings = findings;
            report.findings_capacity = C30E_V_MAX_FINDINGS_RETAINED;
            status = c30e_v_validate(&input, &report);
            if (status != C30E_V_OK ||
                report.classification != C30E_V_COMPLETE_FOR_PROFILE ||
                report.completeness_established != 1 ||
                report.analysis_eligibility != C30E_V_ELIG_UNKNOWN) {
                fprintf(stderr,
                        "normal status=%u class=%u complete=%u valid=%u"
                        " evaluated=%u interrupted=%u unqualified=%u"
                        " eligibility=%u truncated=%u findings=%zu\n",
                        status, report.classification,
                        report.completeness_established,
                        report.implemented_dimensions_valid,
                        report.dimensions_evaluated,
                        report.dimensions_interrupted,
                        report.unqualified_dimensions,
                        report.analysis_eligibility,
                        report.findings_truncated,
                        report.findings_written);
                for (size_t i = 0; i < report.findings_written; ++i)
                    fprintf(stderr, "finding=%s severity=%u\n",
                            c30e_v_finding_kind_name(
                                (c30e_v_finding_kind)findings[i].kind),
                            findings[i].severity);
                return 2;
            }
            printf("allocation_sites=%zu failure_cases=%zu normal_complete=1 eligibility=UNKNOWN\n",
                   failures_seen, failures_seen);
            if (failures_seen == 0) return 3;
            puts("PASS: every observed validator allocation failure is fail-closed");
            return 0;
        }
        failures_seen++;
        if (report.completeness_established ||
            report.classification == C30E_V_COMPLETE_FOR_PROFILE ||
            report.analysis_eligibility != C30E_V_ELIG_UNKNOWN) {
            fprintf(stderr, "FAIL allocation=%zu calls=%zu status=%u class=%u complete=%u\n",
                    target, allocation_calls, status, report.classification,
                    report.completeness_established);
            return 1;
        }
        printf("allocation_failure=%zu status=%u classification=%u"
               " evaluated=%u interrupted=%u unqualified=%u\n",
               target, status, report.classification,
               report.dimensions_evaluated, report.dimensions_interrupted,
               report.unqualified_dimensions);
    }
    return 4;
}
