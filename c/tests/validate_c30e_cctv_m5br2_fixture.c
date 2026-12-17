/* M5BR2: independent 17-event model-free fixture plan for the frozen validator. */
#include "../c30e_cctv_validator.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *read_blob(const char *dir, const char *name, size_t bytes) {
    char path[4096]; snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(2); }
    void *p = malloc(bytes ? bytes : 1); if (!p) exit(2);
    if (fread(p, 1, bytes, f) != bytes || fgetc(f) != EOF || fclose(f)) exit(2);
    return p;
}
static void capture_id(const char *dir, uint8_t out[16]) {
    char path[4096], buf[4096], hex[33];
    snprintf(path, sizeof path, "%s/metadata.json", dir);
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(2); }
    size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0;
    char *p = strstr(buf, "\"capture_id_hex\"");
    if (!p || !(p = strchr(p, ':')) || !(p = strchr(p, '\"')) ||
        sscanf(p + 1, "%32[0-9a-f]", hex) != 1) exit(2);
    for (int i = 0; i < 16; i++) {
        unsigned v; if (sscanf(hex + 2 * i, "%2x", &v) != 1) exit(2); out[i] = (uint8_t)v;
    }
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s EXTRACTED_DIR\n", argv[0]); return 2; }
    c30e_cctv_run_manifest *manifest = read_blob(argv[1], "manifest.bin", sizeof *manifest);
    c30e_cctv_stats *stats = read_blob(argv[1], "stats.bin", sizeof *stats);
    c30e_cctv_event *events = read_blob(argv[1], "events.bin", 17 * sizeof *events);
    c30e_v_event_view views[17]; c30e_v_expected_event expected[17];
    c30e_v_expected_parent parents[3];
    const uint64_t tasks[17] = {3,3,4,5,6,0,0,0,0,0,6,6,5,5,4,4,3};
    for (size_t i = 0; i < 17; i++) {
        views[i].bytes = (const uint8_t *)&events[i]; views[i].length = sizeof events[i];
        memset(&expected[i], 0, sizeof expected[i]);
        expected[i].producer_id = 0; expected[i].producer_sequence = (uint32_t)i;
        expected[i].task_id = tasks[i]; expected[i].check_task_id = i >= 5 && i <= 9 ? 0 : 1;
    }
    const uint64_t child[3] = {4,5,6}, par[3] = {3,4,5};
    for (size_t i = 0; i < 3; i++) {
        memset(&parents[i], 0, sizeof parents[i]);
        parents[i].task_id = child[i]; parents[i].parent_task_id = par[i];
        parents[i].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED; parents[i].scope_set = 1;
        parents[i].forward_id = 2;
        memcpy(parents[i].request_id, events[0].hdr.request_id, C30E_CCTV_REQUEST_ID_BYTES);
    }
    c30e_v_profile profile; c30e_v_provenance prov; c30e_v_input input;
    c30e_v_report report; c30e_v_finding findings[2048];
    memset(&profile, 0, sizeof profile);
    profile.version = C30E_V_PROFILE_VERSION; profile.schema_version = manifest->schema_version;
    memcpy(profile.run_id, manifest->run_id, C30E_CCTV_RUN_ID_BYTES);
    profile.supported_family_mask = (1u << (C30E_EV_TASK - 1)) | (1u << (C30E_EV_GPU - 1));
    profile.required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_expectations = profile.require_snapshot = 1; profile.expectations_complete = 1;
    profile.task_existence_family_mask = 1u;
    profile.task_required_lifecycle_mask = (1u << (C30E_TASK_BEGIN - C30E_TASK_CREATED)) |
                                            (1u << (C30E_TASK_COMPLETED - C30E_TASK_CREATED));
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    profile.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    profile.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
    profile.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    profile.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    profile.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
        C30E_V_GPU_RULE_PUBLISHED_CONSUMED | C30E_V_GPU_RULE_TERMINAL_EXCL |
        C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    profile.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;
    memset(&prov, 0, sizeof prov); prov.version = C30E_V_PROVENANCE_VERSION;
    capture_id(argv[1], prov.source_id);
    memcpy(prov.run_id, manifest->run_id, C30E_CCTV_RUN_ID_BYTES);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    prov.expectations_independent = prov.order_guaranteed = 1;
    prov.no_wrap_certified = prov.aggregate_count_trusted = 1;
    prov.task_existence_independent = prov.relationship_expectations_independent = 1;
    prov.clock_scope_comparable = prov.gpu_timing_origin_qualified = 1;
    prov.accounting_counters_trusted = prov.accounting_scope_established = 1;
    prov.accounting_capture_coherent = prov.accounting_no_counter_wrap = 1;
    prov.footage_scope_qualified = 1;
    memset(&input, 0, sizeof input); input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = manifest; input.manifest_length = sizeof *manifest;
    input.events = views; input.event_count = 17; input.stats = stats; input.stats_length = sizeof *stats;
    input.stats_run_id = manifest->run_id; input.stats_run_id_length = C30E_CCTV_RUN_ID_BYTES;
    input.expected = expected; input.expected_count = 17;
    input.expected_parents = parents; input.expected_parent_count = 3;
    input.profile = &profile; input.profile_length = sizeof profile;
    input.provenance = &prov; input.provenance_length = sizeof prov;
    memset(&report, 0, sizeof report); report.findings = findings; report.findings_capacity = 2048;
    c30e_v_status st = c30e_v_validate(&input, &report);
    printf("VALIDATOR api=%s class=%s dims=%u unqualified=%u implemented_valid=%u complete=%u findings=%zu\n",
           c30e_v_status_name(st), c30e_v_classification_name(report.classification),
           (unsigned)report.dimensions_evaluated, (unsigned)report.unqualified_dimensions,
           (unsigned)report.implemented_dimensions_valid,
           (unsigned)report.completeness_established, report.findings_written);
    for (size_t i = 0; i < report.findings_written; i++)
        printf("FINDING %s severity=%u basis=%u index=%zu task=%llu detail=%llu\n",
               c30e_v_finding_kind_name(findings[i].kind), (unsigned)findings[i].severity,
               (unsigned)findings[i].basis, findings[i].event_index,
               (unsigned long long)findings[i].task_id, (unsigned long long)findings[i].detail);
    free(manifest); free(stats); free(events);
    return st == C30E_V_OK && report.classification == C30E_V_COMPLETE_FOR_PROFILE &&
           report.completeness_established && report.implemented_dimensions_valid &&
           !report.unqualified_dimensions ? 0 : 1;
}
