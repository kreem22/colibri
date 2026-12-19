/* E3B1BR1: fresh-evidence reader wrapper around the FROZEN validator.
 *
 * Test-side tooling. c/c30e_cctv_validator.c is NOT modified; this wrapper
 * calls its public API with ZERO independent expectations. Route-dependent
 * facts (event counts, GPU command counts, expert routes, task identities)
 * are observed facts, never prescribed expectations, and are not derived
 * from the footage being validated. The classification remains the
 * validator's honest output; completeness is never manufactured.
 *
 * Bounds come from the accepted extraction mechanism and allocation plan:
 *   - event count <= 965 (c/tests/m5b_lldb.py implausible-count bound;
 *     the 805 CPU + 160 GPU = 965 allocation plan, c30e_cctv_capture.h)
 *   - event records are C30E_CCTV_MAX_EVENT_SIZE bytes
 * Supported families are TASK and GPU, matching the accepted production
 * instrumentation footprint: the accepted historical footage contains only
 * these families, and the accepted historical reader declares the same
 * mask. CPU-profile footage simply carries no GPU records; absence of GPU
 * records is an observation, never a failure of this wrapper.
 */
#include "../c30e_cctv_validator.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_EVENTS 965u
#define MAX_FINDINGS 2048u

static void die(const char *why) {
    fprintf(stderr, "fresh reader: %s\n", why);
    exit(2);
}

static void *read_blob(const char *dir, const char *name, size_t bytes) {
    char path[4096]; snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(2); }
    void *p = malloc(bytes ? bytes : 1); if (!p) exit(2);
    if (fread(p, 1, bytes, f) != bytes || fgetc(f) != EOF || fclose(f)) {
        fprintf(stderr, "invalid blob: %s\n", path); exit(2);
    }
    return p;
}

/* Bounded parse of "event_count": N from metadata.json (the accepted
 * extraction mechanism writes it; digits only, no arithmetic). */
static size_t metadata_event_count(const char *dir) {
    char path[4096], buf[8192];
    snprintf(path, sizeof path, "%s/metadata.json", dir);
    FILE *f = fopen(path, "rb"); if (!f) die("metadata.json unreadable");
    size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0;
    char *p = strstr(buf, "\"event_count\"");
    if (!p || !(p = strchr(p, ':'))) die("event_count absent");
    /* Skip whitespace between the colon and the bare integer value. */
    while (*p && (*p == ':' || *p == ' ' || *p == '\t' || *p == '\n')) p++;
    unsigned long long count = 0; int digits = 0;
    while (*p >= '0' && *p <= '9') {
        if (count > (1ULL << 40)) die("event_count implausible");
        count = count * 10 + (unsigned)(*p - '0'); p++; digits++;
    }
    if (!digits || count == 0 || count > MAX_EVENTS) die("event_count outside accepted bound");
    return (size_t)count;
}

static void capture_id(const char *dir, uint8_t out[16]) {
    char path[4096], buf[8192], hex[33];
    snprintf(path, sizeof path, "%s/metadata.json", dir);
    FILE *f = fopen(path, "rb"); if (!f) die("metadata.json unreadable");
    size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0;
    char *p = strstr(buf, "\"capture_id_hex\"");
    if (!p || !(p = strchr(p, ':')) || !(p = strchr(p, '\"')) ||
        sscanf(p + 1, "%32[0-9a-f]", hex) != 1) die("capture_id_hex absent");
    for (int i = 0; i < 16; i++) {
        unsigned v; if (sscanf(hex + 2 * i, "%2x", &v) != 1) die("capture_id_hex malformed");
        out[i] = (uint8_t)v;
    }
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s EXTRACTED_DIR\n", argv[0]);
        return 2;
    }
    const char *dir = argv[1];
    size_t count = metadata_event_count(dir);
    c30e_cctv_run_manifest *manifest = read_blob(dir, "manifest.bin", sizeof *manifest);
    c30e_cctv_stats *stats = read_blob(dir, "stats.bin", sizeof *stats);
    c30e_cctv_event *events = read_blob(dir, "events.bin", count * sizeof *events);

    c30e_v_event_view *views = malloc(count * sizeof *views);
    if (!views) die("views allocation failed");
    for (size_t i = 0; i < count; i++) {
        views[i].bytes = (const uint8_t *)&events[i];
        views[i].length = sizeof events[i];
    }

    /* Profile: the accepted production-instrumentation profile with NO
     * expectation requirements. Zero is a conservative "do not assert"
     * mode everywhere an independent expectation would otherwise be
     * required; completeness stays unestablished unless the frozen
     * validator positively establishes it from the supplied evidence. */
    c30e_v_profile profile; c30e_v_provenance prov; c30e_v_input input;
    c30e_v_report report; c30e_v_finding findings[MAX_FINDINGS];
    memset(&profile, 0, sizeof profile);
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = manifest->schema_version;
    memcpy(profile.run_id, manifest->run_id, C30E_CCTV_RUN_ID_BYTES);
    profile.supported_family_mask = (1u << (C30E_EV_TASK - 1)) | (1u << (C30E_EV_GPU - 1));
    profile.required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_expectations = 0;          /* fresh evidence: none */
    profile.require_snapshot = 1;              /* a final snapshot is required */
    profile.expectations_complete = 0;         /* no independent plan */
    profile.task_existence_family_mask = 1u;   /* TASK-only */
    profile.task_required_lifecycle_mask = (1u << (C30E_TASK_BEGIN - C30E_TASK_CREATED)) |
                                            (1u << (C30E_TASK_COMPLETED - C30E_TASK_CREATED));
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.task_coverage = C30E_V_REL_COVERAGE_UNKNOWN;      /* no completeness claim */
    profile.parent_coverage = C30E_V_REL_COVERAGE_UNKNOWN;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;  /* instrumentation defines none */
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
    profile.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    profile.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    profile.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    profile.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    profile.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
        C30E_V_GPU_RULE_PUBLISHED_CONSUMED | C30E_V_GPU_RULE_TERMINAL_EXCL |
        C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    profile.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;

    /* Provenance: the same scoped assertions the accepted mechanism
     * supports for this extraction boundary, minus every expectation
     * declaration. An empty independent expectation set is NOT declared:
     * absence of a plan must stay visibly absent, never a known-empty set. */
    memset(&prov, 0, sizeof prov);
    prov.version = C30E_V_PROVENANCE_VERSION;
    capture_id(dir, prov.source_id);
    memcpy(prov.run_id, manifest->run_id, C30E_CCTV_RUN_ID_BYTES);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    prov.expectations_independent = 0;
    prov.empty_expectations_declared = 0;
    prov.order_guaranteed = 1;                 /* single-producer collector order */
    prov.no_wrap_certified = 1;
    prov.aggregate_count_trusted = 1;
    prov.relationship_expectations_independent = 0;
    prov.task_existence_independent = 0;
    prov.clock_scope_comparable = 1;
    prov.gpu_timing_origin_qualified = 1;
    prov.accounting_counters_trusted = 1;
    prov.accounting_scope_established = 1;
    prov.accounting_capture_coherent = 1;
    prov.accounting_no_counter_wrap = 1;
    prov.footage_scope_qualified = 1;

    memset(&input, 0, sizeof input);
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = manifest; input.manifest_length = sizeof *manifest;
    input.events = views; input.event_count = count;
    input.stats = stats; input.stats_length = sizeof *stats;
    input.stats_run_id = manifest->run_id;
    input.stats_run_id_length = C30E_CCTV_RUN_ID_BYTES;
    input.expected = NULL; input.expected_count = 0;
    input.expected_parents = NULL; input.expected_parent_count = 0;
    input.expected_dependencies = NULL; input.expected_dependency_count = 0;
    input.timing_availability = NULL; input.timing_availability_count = 0;
    input.profile = &profile; input.profile_length = sizeof profile;
    input.provenance = &prov; input.provenance_length = sizeof prov;
    memset(&report, 0, sizeof report);
    report.findings = findings; report.findings_capacity = MAX_FINDINGS;

    c30e_v_status st = c30e_v_validate(&input, &report);
    printf("VALIDATOR mode=fresh api=%s class=%s dims=%u unqualified=%u "
           "implemented_valid=%u complete=%u findings=%zu\n",
           c30e_v_status_name(st), c30e_v_classification_name(report.classification),
           (unsigned)report.dimensions_evaluated, (unsigned)report.unqualified_dimensions,
           (unsigned)report.implemented_dimensions_valid,
           (unsigned)report.completeness_established, report.findings_written);
    for (size_t i = 0; i < report.findings_written; i++)
        printf("FINDING %s severity=%u basis=%u index=%zu task=%llu detail=%llu\n",
               c30e_v_finding_kind_name(findings[i].kind), (unsigned)findings[i].severity,
               (unsigned)findings[i].basis, findings[i].event_index,
               (unsigned long long)findings[i].task_id, (unsigned long long)findings[i].detail);
    fflush(stdout);
    free(views); free(manifest); free(stats); free(events);
    /* The API status is an execution status, never an evidence verdict:
     * exit 0 only when the validator ran; the caller reads the honest
     * classification from the report. */
    return st == C30E_V_OK ? 0 : 2;
}