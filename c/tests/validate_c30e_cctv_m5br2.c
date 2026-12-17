/* M5BR2: frozen-validator F01 provenance audit and focused negative controls.
 * The 889-event request plan is derived from the bounded Qwen/adapter source
 * profile, not by walking observed footage. CPU topology and identity allocation
 * are source-predictable. Exact GEMV/MULTI admission order is route- and
 * execution-dependent; provenance independence is therefore NOT asserted.
 */
#include "../c30e_cctv_validator.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_EVENTS 965
#define MAX_PARENTS 256
#define EVENT_COUNT 889

static void *read_blob(const char *dir, const char *name, size_t bytes) {
    char path[4096]; snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(2); }
    void *p = malloc(bytes ? bytes : 1); if (!p) exit(2);
    if (fread(p, 1, bytes, f) != bytes || fgetc(f) != EOF || fclose(f)) {
        fprintf(stderr, "invalid blob: %s\n", path); exit(2);
    }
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

static c30e_v_expected_event expected[MAX_EVENTS];
static c30e_v_expected_parent parents[MAX_PARENTS];
static size_t ne, np;
static void emit(uint64_t task) {
    if (ne >= MAX_EVENTS) exit(2);
    expected[ne].producer_id = 0; expected[ne].producer_sequence = (uint32_t)ne;
    expected[ne].task_id = task; expected[ne].check_task_id = 1; ne++;
}
static void parent(uint64_t task, uint64_t par, const uint8_t *request, uint32_t forward) {
    if (np >= MAX_PARENTS) exit(2);
    parents[np].task_id = task; parents[np].parent_task_id = par;
    parents[np].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
    parents[np].scope_set = 1; parents[np].forward_id = forward;
    memcpy(parents[np].request_id, request, C30E_CCTV_REQUEST_ID_BYTES); np++;
}

static void build_plan(const uint8_t *request) {
    /* assign_identity: request sequence 1, forward scope 2, request TASK 3.
     * Three request records; each forward and each layer/MoE/operation envelope
     * has BEGIN plus two terminal records. The first operation in each forward
     * admits 16 five-stage GPU command chains; later commands exceed the cap. */
    emit(3); emit(3);
    for (int f = 0; f < 2; f++) {
        uint64_t fwd = f ? 142 : 4, base = f ? 143 : 5;
        uint32_t forward_id = f ? 141 : 2;
        emit(fwd); parent(fwd, 3, request, forward_id);
        for (int l = 0; l < 40; l++) {
            uint64_t layer = l == 0 ? base : base + 16 + 3 * l;
            uint64_t moe = layer + 1, op = layer + 2;
            emit(layer); emit(moe); emit(moe); emit(moe); emit(op);
            parent(layer, fwd, request, forward_id);
            parent(moe, layer, request, forward_id);
            parent(op, layer, request, forward_id);
            if (l == 0) {
                /* Request/model route bound for this fixture: prefill 4 GEMV,
                 * 3 immediately settled MULTI, 9 GEMV; decode 16 GEMV.
                 * These kinds/order are execution facts, not independently
                 * predicted expectations. GEMV pairs settle two at a time. */
                int command = 1;
                int gemv_pairs = f ? 8 : 2;
                for (int pair = 0; pair < gemv_pairs; pair++, command += 2) {
                    for (int k = 0; k < 4; k++) emit(op + command);
                    for (int k = 0; k < 4; k++) emit(op + command + 1);
                    emit(op + command); emit(op + command + 1);
                }
                if (!f) {
                    for (int multi = 0; multi < 3; multi++, command++)
                        for (int k = 0; k < 5; k++) emit(op + command);
                    for (int pair = 0; pair < 4; pair++, command += 2) {
                        for (int k = 0; k < 4; k++) emit(op + command);
                        for (int k = 0; k < 4; k++) emit(op + command + 1);
                        emit(op + command); emit(op + command + 1);
                    }
                }
                if (!f) for (int k = 0; k < 5; k++) emit(op + command);
            }
            emit(op); emit(op); emit(layer); emit(layer);
        }
        emit(fwd); emit(fwd);
    }
    emit(3);
    if (ne != EVENT_COUNT || np != 242) {
        fprintf(stderr, "plan size %zu/%zu\n", ne, np); exit(2);
    }
}

static int has_finding(const c30e_v_report *report, c30e_v_finding_kind kind) {
    for (size_t i = 0; i < report->findings_written; i++)
        if (report->findings[i].kind == kind) return 1;
    return 0;
}

static void remove_event(c30e_cctv_event *events, size_t *count, size_t index) {
    if (index >= *count) exit(2);
    memmove(&events[index], &events[index + 1], (*count - index - 1) * sizeof *events);
    (*count)--;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s EXTRACTED_DIR positive|missing|task|parent|order|settlement\n", argv[0]);
        return 2;
    }
    const char *mode = argv[2];
    c30e_cctv_run_manifest *manifest = read_blob(argv[1], "manifest.bin", sizeof *manifest);
    c30e_cctv_stats *stats = read_blob(argv[1], "stats.bin", sizeof *stats);
    c30e_cctv_event *events = read_blob(argv[1], "events.bin", (size_t)EVENT_COUNT * sizeof *events);
    size_t count = EVENT_COUNT;
    if (!strcmp(mode, "missing")) {
        remove_event(events, &count, EVENT_COUNT - 1);
    } else if (!strcmp(mode, "task")) {
        events[7].hdr.task_id++;
    } else if (!strcmp(mode, "parent")) {
        events[3].task.hdr.parent_task_id++;
    } else if (!strcmp(mode, "order")) {
        c30e_cctv_event tmp = events[10]; events[10] = events[11]; events[11] = tmp;
    } else if (!strcmp(mode, "settlement")) {
        size_t i;
        for (i = 0; i < count; i++)
            if (events[i].hdr.event_family == C30E_EV_GPU &&
                events[i].gpu.gpu_state == C30E_GPU_CONSUMED) break;
        if (i == count) return 2;
        remove_event(events, &count, i);
        stats->attempted--; stats->accepted--; stats->committed--; stats->collected--;
    } else if (strcmp(mode, "positive")) {
        fprintf(stderr, "unknown mode: %s\n", mode); return 2;
    }
    c30e_v_event_view views[EVENT_COUNT];
    for (size_t i = 0; i < count; i++) {
        views[i].bytes = (const uint8_t *)&events[i]; views[i].length = sizeof events[i];
    }
    const uint8_t *request = events[0].hdr.request_id;
    build_plan(request);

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
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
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
    /* Only ordering/recording and accounting authorities are asserted. Exact
     * route-dependent expectations are intentionally not called independent. */
    prov.expectations_independent = 0;
    prov.order_guaranteed = 1;
    prov.no_wrap_certified = prov.aggregate_count_trusted = 1;
    prov.task_existence_independent = 0;
    prov.relationship_expectations_independent = 0;
    prov.clock_scope_comparable = prov.gpu_timing_origin_qualified = 1;
    prov.accounting_counters_trusted = prov.accounting_scope_established = 1;
    prov.accounting_capture_coherent = prov.accounting_no_counter_wrap = 1;
    prov.footage_scope_qualified = 1;
    memset(&input, 0, sizeof input); input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = manifest; input.manifest_length = sizeof *manifest;
    input.events = views; input.event_count = count; input.stats = stats; input.stats_length = sizeof *stats;
    input.stats_run_id = manifest->run_id; input.stats_run_id_length = C30E_CCTV_RUN_ID_BYTES;
    input.expected = expected; input.expected_count = ne;
    input.expected_parents = parents; input.expected_parent_count = np;
    input.profile = &profile; input.profile_length = sizeof profile;
    input.provenance = &prov; input.provenance_length = sizeof prov;
    memset(&report, 0, sizeof report); report.findings = findings; report.findings_capacity = 2048;
    c30e_v_status st = c30e_v_validate(&input, &report);
    printf("VALIDATOR mode=%s api=%s class=%s dims=%u unqualified=%u implemented_valid=%u complete=%u findings=%zu\n",
           mode, c30e_v_status_name(st), c30e_v_classification_name(report.classification),
           (unsigned)report.dimensions_evaluated, (unsigned)report.unqualified_dimensions,
           (unsigned)report.implemented_dimensions_valid,
           (unsigned)report.completeness_established, report.findings_written);
    for (size_t i = 0; i < report.findings_written; i++)
        printf("FINDING %s severity=%u basis=%u index=%zu task=%llu detail=%llu\n",
               c30e_v_finding_kind_name(findings[i].kind), (unsigned)findings[i].severity,
               (unsigned)findings[i].basis, findings[i].event_index,
               (unsigned long long)findings[i].task_id, (unsigned long long)findings[i].detail);
    free(manifest); free(stats); free(events);
    if (!strcmp(mode, "positive")) {
        int weak = has_finding(&report, C30E_V_FK_EXPECTED_PROVENANCE_WEAK);
        printf("F01_POSITIVE supported_structure=%s independence_limit=DECLARED\n",
               st == C30E_V_OK && weak && !report.completeness_established ? "PASS" : "FAIL");
        return st == C30E_V_OK && weak && !report.completeness_established ? 0 : 1;
    }
    int detected = 0;
    if (!strcmp(mode, "missing") || !strcmp(mode, "settlement"))
        detected = has_finding(&report, C30E_V_FK_EXPECTED_MISSING);
    else if (!strcmp(mode, "task"))
        detected = has_finding(&report, C30E_V_FK_EXPECTED_CONFLICT) ||
                   has_finding(&report, C30E_V_FK_EXPECTED_MISSING) ||
                   has_finding(&report, C30E_V_FK_EXPECTED_UNEXPECTED);
    else if (!strcmp(mode, "parent"))
        detected = has_finding(&report, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING) ||
                   has_finding(&report, C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED) ||
                   has_finding(&report, C30E_V_FK_PARENT_MISSING);
    else if (!strcmp(mode, "order"))
        detected = has_finding(&report, C30E_V_FK_ORDER_VIOLATION) ||
                   has_finding(&report, C30E_V_FK_EXPECTED_CONFLICT);
    printf("NEGATIVE_CONTROL mode=%s detection=%s\n", mode, detected ? "PASS" : "FAIL");
    return detected && !report.completeness_established ? 0 : 1;
}
