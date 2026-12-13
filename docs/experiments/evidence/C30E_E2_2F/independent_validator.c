#include "../../../../c/c30e_cctv_validator.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#define CASES_MAX 128
#define EXPECTED_MAX 128
#define FINDINGS_MAX C30E_V_MAX_FINDINGS_RETAINED

static unsigned checks;
static unsigned failures;
static c30e_v_finding findings[FINDINGS_MAX];

typedef struct {
    c30e_cctv_run_manifest manifest;
    c30e_cctv_stats stats;
    c30e_v_profile profile;
    c30e_v_provenance provenance;
    uint8_t stats_run[C30E_CCTV_RUN_ID_BYTES];
    uint8_t records[CASES_MAX][C30E_CCTV_MAX_EVENT_SIZE];
    c30e_v_event_view views[CASES_MAX];
    c30e_v_expected_event expected[EXPECTED_MAX];
    c30e_v_expected_parent parents[EXPECTED_MAX];
    c30e_v_expected_dependency dependencies[EXPECTED_MAX];
    uint16_t timing[CASES_MAX];
    size_t record_count;
    size_t expected_count;
    size_t parent_count;
    size_t dependency_count;
} evidence;

static void check(int condition, const char *case_id, const char *claim) {
    checks++;
    if (!condition) {
        failures++;
        fprintf(stderr, "FAIL %s: %s\n", case_id, claim);
    }
}

static void evidence_init(evidence *e) {
    memset(e, 0, sizeof(*e));
    e->manifest.schema_version = C30E_CCTV_SCHEMA_VERSION;
    memcpy(e->manifest.schema_string, C30E_CCTV_SCHEMA_STRING,
           sizeof(C30E_CCTV_SCHEMA_STRING));
    for (size_t i = 0; i < sizeof(e->manifest.run_id); ++i)
        e->manifest.run_id[i] = (uint8_t)(0x20u + i);
    e->manifest.ring_capacity = 2;
    e->manifest.registry_slots = 4;
    e->manifest.buffer_capacity_events = 8;
    e->manifest.buffer_capacity_bytes =
        e->manifest.buffer_capacity_events * C30E_CCTV_MAX_EVENT_SIZE;
    e->manifest.byte_budget = C30E_CCTV_DEFAULT_BYTE_BUDGET;

    e->profile.version = C30E_V_PROFILE_VERSION;
    e->profile.schema_version = C30E_CCTV_SCHEMA_VERSION;
    memcpy(e->profile.run_id, e->manifest.run_id, sizeof(e->profile.run_id));
    e->profile.supported_family_mask = 0x3ffu;
    e->profile.required_dimensions = C30E_V_IMPLEMENTED_DIMENSIONS;
    e->profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    e->profile.require_expectations = 1;
    e->profile.require_snapshot = 1;
    e->profile.expectations_complete = 1;
    e->profile.task_existence_family_mask = 1u << (C30E_EV_TASK - 1u);
    e->profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    e->profile.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    e->profile.task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    e->profile.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    e->profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    e->profile.clock_scope = C30E_V_CLOCK_SCOPE_NONE;
    e->profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_ALL;
    e->profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    e->profile.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    e->profile.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    e->profile.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    e->profile.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;

    e->provenance.version = C30E_V_PROVENANCE_VERSION;
    e->provenance.source_id[0] = 0xa5;
    memcpy(e->provenance.run_id, e->manifest.run_id,
           sizeof(e->provenance.run_id));
    e->provenance.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    e->provenance.expectations_independent = 1;
    e->provenance.order_guaranteed = 1;
    e->provenance.no_wrap_certified = 1;
    e->provenance.aggregate_count_trusted = 1;
    e->provenance.relationship_expectations_independent = 1;
    e->provenance.task_existence_independent = 1;
    e->provenance.accounting_counters_trusted = 1;
    e->provenance.accounting_scope_established = 1;
    e->provenance.accounting_capture_coherent = 1;
    e->provenance.accounting_no_counter_wrap = 1;
    e->provenance.footage_scope_qualified = 1;
    memcpy(e->stats_run, e->manifest.run_id, sizeof(e->stats_run));
    e->stats.registrations = 1;
    e->stats.registrations_attempted = 1;
}

static void set_counts(evidence *e, uint64_t count) {
    e->stats.attempted = count;
    e->stats.accepted = count;
    e->stats.committed = count;
    e->stats.collected = count;
}

static size_t add_task(evidence *e, uint32_t producer, uint32_t sequence,
                       uint64_t task_id, uint8_t state) {
    size_t index = e->record_count++;
    c30e_cctv_task_event task;
    c30e_v_expected_event *expected = &e->expected[e->expected_count++];
    memset(&task, 0, sizeof(task));
    task.hdr.schema_version = C30E_CCTV_SCHEMA_VERSION;
    task.hdr.event_family = C30E_EV_TASK;
    task.hdr.event_size = sizeof(task);
    task.hdr.timestamp_ns = 1000u + sequence;
    task.hdr.clock_domain = C30E_CLOCK_HOST_MONOTONIC;
    task.hdr.observation_grade = C30E_GRADE_DIRECT;
    task.hdr.validity_flags = 1;
    memcpy(task.hdr.run_id, e->manifest.run_id, sizeof(task.hdr.run_id));
    task.hdr.producer_id = producer;
    task.hdr.producer_sequence = sequence;
    task.hdr.task_id = task_id;
    task.task_state = state;
    memcpy(e->records[index], &task, sizeof(task));
    e->views[index].bytes = e->records[index];
    e->views[index].length = sizeof(task);
    memset(expected, 0, sizeof(*expected));
    expected->producer_id = producer;
    expected->producer_sequence = sequence;
    expected->task_id = task_id;
    expected->check_task_id = 1;
    return index;
}

static size_t add_edge(evidence *e, uint32_t sequence, uint64_t from,
                       uint64_t to) {
    size_t index = e->record_count++;
    c30e_cctv_edge_event edge;
    c30e_v_expected_event *expected = &e->expected[e->expected_count++];
    memset(&edge, 0, sizeof(edge));
    edge.hdr.schema_version = C30E_CCTV_SCHEMA_VERSION;
    edge.hdr.event_family = C30E_EV_EDGE;
    edge.hdr.event_size = sizeof(edge);
    edge.hdr.timestamp_ns = 2000u + sequence;
    edge.hdr.clock_domain = C30E_CLOCK_HOST_MONOTONIC;
    edge.hdr.observation_grade = C30E_GRADE_DIRECT;
    edge.hdr.validity_flags = 1;
    memcpy(edge.hdr.run_id, e->manifest.run_id, sizeof(edge.hdr.run_id));
    edge.hdr.producer_id = 1;
    edge.hdr.producer_sequence = sequence;
    edge.predecessor_task_id = from;
    edge.successor_task_id = to;
    edge.edge_type = C30E_EDGE_DATA;
    edge.observed = 1;
    memcpy(e->records[index], &edge, sizeof(edge));
    e->views[index].bytes = e->records[index];
    e->views[index].length = sizeof(edge);
    memset(expected, 0, sizeof(*expected));
    expected->producer_id = 1;
    expected->producer_sequence = sequence;
    return index;
}

static size_t add_gpu(evidence *e, uint32_t sequence, uint64_t task_id,
                      uint8_t grade, uint16_t availability) {
    size_t index = e->record_count++;
    c30e_cctv_gpu_event gpu;
    c30e_v_expected_event *expected = &e->expected[e->expected_count++];
    memset(&gpu, 0, sizeof(gpu));
    gpu.hdr.schema_version = C30E_CCTV_SCHEMA_VERSION;
    gpu.hdr.event_family = C30E_EV_GPU;
    gpu.hdr.event_size = sizeof(gpu);
    gpu.hdr.timestamp_ns = 3000u + sequence;
    gpu.hdr.clock_domain = C30E_CLOCK_HOST_MONOTONIC;
    gpu.hdr.observation_grade = grade;
    gpu.hdr.validity_flags = 1;
    memcpy(gpu.hdr.run_id, e->manifest.run_id, sizeof(gpu.hdr.run_id));
    gpu.hdr.producer_id = 1;
    gpu.hdr.producer_sequence = sequence;
    gpu.hdr.task_id = task_id;
    gpu.gpu_state = C30E_GPU_COMMIT;
    gpu.device_id = 1;
    gpu.queue_id = 2;
    gpu.command_id = 77;
    gpu.host_encode_ns = 10;
    gpu.host_commit_ns = 20;
    memcpy(e->records[index], &gpu, sizeof(gpu));
    e->views[index].bytes = e->records[index];
    e->views[index].length = sizeof(gpu);
    e->timing[index] = availability;
    memset(expected, 0, sizeof(*expected));
    expected->producer_id = 1;
    expected->producer_sequence = sequence;
    return index;
}

static c30e_v_input input_for(evidence *e, size_t *findings_capacity) {
    c30e_v_input in;
    memset(&in, 0, sizeof(in));
    in.contract_version = C30E_V_CONTRACT_VERSION;
    in.manifest = &e->manifest;
    in.manifest_length = sizeof(e->manifest);
    in.events = e->record_count ? e->views : NULL;
    in.event_count = e->record_count;
    in.stats = &e->stats;
    in.stats_length = sizeof(e->stats);
    in.stats_run_id = e->stats_run;
    in.stats_run_id_length = sizeof(e->stats_run);
    in.expected = e->expected_count ? e->expected : NULL;
    in.expected_count = e->expected_count;
    in.profile = &e->profile;
    in.profile_length = sizeof(e->profile);
    in.provenance = &e->provenance;
    in.provenance_length = sizeof(e->provenance);
    in.expected_parents = e->parent_count ? e->parents : NULL;
    in.expected_parent_count = e->parent_count;
    in.expected_dependencies =
        e->dependency_count ? e->dependencies : NULL;
    in.expected_dependency_count = e->dependency_count;
    in.timing_availability = e->record_count ? e->timing : NULL;
    in.timing_availability_count = e->record_count;
    *findings_capacity = FINDINGS_MAX;
    return in;
}

static c30e_v_status validate(evidence *e, c30e_v_report *report,
                              size_t capacity) {
    size_t unused_capacity;
    c30e_v_input in = input_for(e, &unused_capacity);
    memset(findings, 0, sizeof(findings));
    memset(report, 0, sizeof(*report));
    report->findings = findings;
    report->findings_capacity = capacity;
    return c30e_v_validate(&in, report);
}

static unsigned finding_count(const c30e_v_report *r, uint32_t kind) {
    unsigned n = 0;
    for (size_t i = 0; i < r->findings_written; ++i)
        if (r->findings[i].kind == kind) n++;
    return n;
}

static void report_invariants(const char *id, c30e_v_status status,
                              const c30e_v_report *r) {
    int complete = r->classification == C30E_V_COMPLETE_FOR_PROFILE;
    check(r->analysis_eligibility == C30E_V_ELIG_UNKNOWN, id,
          "analysis eligibility stays UNKNOWN");
    check(r->completeness_established == (uint8_t)complete, id,
          "classification and completeness flag agree");
    check(finding_count(r, C30E_V_FK_EVIDENCE_COMPLETE) == (unsigned)complete,
          id, "positive terminal finding agrees with classification");
    if (complete) {
        check(status == C30E_V_OK, id, "complete result has API status OK");
        check(!r->findings_truncated, id, "complete result is not truncated");
        check(r->dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS, id,
              "complete result evaluated all six dimensions");
        check(r->dimensions_interrupted == 0, id,
              "complete result has no interrupted dimensions");
        check((r->unqualified_dimensions & C30E_V_IMPLEMENTED_DIMENSIONS) == 0,
              id, "complete result has no unqualified dimension");
        check(r->implemented_dimensions_valid, id,
              "complete result has valid aggregate dimensions");
    }
}

static void base_nonempty(evidence *e) {
    evidence_init(e);
    (void)add_task(e, 1, 0, 100, C30E_TASK_CREATED);
    set_counts(e, 1);
}

static void case_positive_and_capacity(void) {
    const char *id = "POS-1";
    evidence e;
    c30e_v_report r;
    base_nonempty(&e);
    c30e_v_status status = validate(&e, &r, FINDINGS_MAX);
    report_invariants(id, status, &r);
    check(r.classification == C30E_V_COMPLETE_FOR_PROFILE, id,
          "independently specified one-event trace completes");
    for (size_t i = 0; i < 4; ++i)
        check(r.accounting[i].result == C30E_V_ACCOUNT_RESULT_BALANCED, id,
              "recorder equation independently balances");

    size_t required = r.findings_total;
    check(required > 0 && required < FINDINGS_MAX, id,
          "positive report has bounded terminal diagnostic count");
    if (required > 1 && required < FINDINGS_MAX) {
        (void)validate(&e, &r, required - 1);
        report_invariants("BOUND-1-below", r.api_status, &r);
        check(r.findings_truncated && !r.completeness_established,
              "BOUND-1-below", "one short of exact diagnostic capacity fails closed");
        (void)validate(&e, &r, required);
        report_invariants("BOUND-1-at", r.api_status, &r);
        check(!r.findings_truncated &&
                  r.classification == C30E_V_COMPLETE_FOR_PROFILE,
              "BOUND-1-at", "exact complete-report capacity is sufficient");
        (void)validate(&e, &r, required + 1);
        report_invariants("BOUND-1-above", r.api_status, &r);
        check(!r.findings_truncated &&
                  r.classification == C30E_V_COMPLETE_FOR_PROFILE,
              "BOUND-1-above", "one extra diagnostic slot preserves positive result");
    }
}

static void case_empty_and_missing_observation(void) {
    evidence e;
    c30e_v_report r;
    const char *id = "POS-2";
    evidence_init(&e);
    e.provenance.empty_expectations_declared = 1;
    c30e_v_status status = validate(&e, &r, FINDINGS_MAX);
    report_invariants(id, status, &r);
    check(r.classification == C30E_V_COMPLETE_FOR_PROFILE, id,
          "independently declared empty trace may complete");

    base_nonempty(&e);
    e.record_count = 0;
    e.views[0].bytes = NULL;
    e.expected_count = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("REC-2", r.api_status, &r);
    check(!r.completeness_established &&
              finding_count(&r, C30E_V_FK_EXPECTED_MISSING) != 0,
          "REC-2", "removing collected observation leaves expected identity missing");
    check(finding_count(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION) != 0,
          "REC-2", "unchanged cumulative collected count detects removed evidence");

    evidence_init(&e);
    (void)validate(&e, &r, FINDINGS_MAX);
    check(!r.completeness_established, "POS-2-no-empty-assertion",
          "zero records without an independent empty-set declaration do not complete");
}

static void case_identity_and_sequence(void) {
    evidence e;
    c30e_v_report r;
    c30e_cctv_task_event changed;

    base_nonempty(&e);
    memcpy(e.records[1], e.records[0], e.views[0].length);
    e.views[1] = e.views[0];
    e.views[1].bytes = e.records[1];
    e.record_count = 2;
    set_counts(&e, 2);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("ID-1", r.api_status, &r);
    check(!r.completeness_established &&
              finding_count(&r, C30E_V_FK_DUPLICATE_KEY) != 0,
          "ID-1", "identical duplicate does not become a second identity");

    base_nonempty(&e);
    memcpy(e.records[1], e.records[0], e.views[0].length);
    e.views[1] = e.views[0];
    e.views[1].bytes = e.records[1];
    memcpy(&changed, e.records[1], sizeof(changed));
    changed.task_state = C30E_TASK_CANCELLED;
    memcpy(e.records[1], &changed, sizeof(changed));
    e.record_count = 2;
    set_counts(&e, 2);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("ID-2", r.api_status, &r);
    check(!r.completeness_established &&
              finding_count(&r, C30E_V_FK_CONFLICTING_PAYLOAD) != 0,
          "ID-2", "conflicting duplicate payload cannot satisfy unique coverage");

    base_nonempty(&e);
    memcpy(e.records[1], e.records[0], e.views[0].length);
    memcpy(e.records[2], e.records[0], e.views[0].length);
    e.views[1] = e.views[0];
    e.views[1].bytes = e.records[1];
    e.views[2] = e.views[0];
    e.views[2].bytes = e.records[2];
    memcpy(&changed, e.records[1], sizeof(changed));
    changed.task_state = C30E_TASK_CANCELLED;
    memcpy(e.records[1], &changed, sizeof(changed));
    memcpy(&changed, e.records[2], sizeof(changed));
    changed.task_state = C30E_TASK_COMPLETED;
    memcpy(e.records[2], &changed, sizeof(changed));
    e.record_count = 3;
    set_counts(&e, 3);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("ID-2-ambiguous", r.api_status, &r);
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_IDENTITY) != 0,
          "ID-2-ambiguous",
          "multiple payloads at one identity leave the indexed identity ambiguous");

    evidence_init(&e);
    (void)add_task(&e, 1, 0, 100, C30E_TASK_CREATED);
    (void)add_task(&e, 1, 1, 200, C30E_TASK_CREATED);
    e.expected[1].producer_sequence = 2;
    e.expected[1].task_id = 300;
    set_counts(&e, 2);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("ID-3", r.api_status, &r);
    check(!r.completeness_established &&
              finding_count(&r, C30E_V_FK_EXPECTED_MISSING) != 0 &&
              finding_count(&r, C30E_V_FK_EXPECTED_UNEXPECTED) != 0,
          "ID-3", "equal raw counts do not substitute for expected identity set");

    evidence_init(&e);
    (void)add_task(&e, 1, 1, 100, C30E_TASK_CREATED);
    (void)add_task(&e, 1, 0, 200, C30E_TASK_CREATED);
    set_counts(&e, 2);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("SQ-1", r.api_status, &r);
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_SEQUENCE) != 0,
          "SQ-1", "physical ordering that contradicts declared ordering is unqualified");

    evidence_init(&e);
    e.provenance.order_guaranteed = 0;
    (void)add_task(&e, 1, 1, 100, C30E_TASK_CREATED);
    (void)add_task(&e, 1, 0, 200, C30E_TASK_CREATED);
    set_counts(&e, 2);
    (void)validate(&e, &r, FINDINGS_MAX);
    check(finding_count(&r, C30E_V_FK_ORDER_VIOLATION) == 0 &&
              !r.completeness_established,
          "SQ-no-order-assertion",
          "reordered records do not become an order violation without that assertion");

    evidence_init(&e);
    e.provenance.no_wrap_certified = 0;
    (void)add_task(&e, 1, UINT32_MAX, 100, C30E_TASK_CREATED);
    (void)add_task(&e, 1, 0, 200, C30E_TASK_CREATED);
    c30e_cctv_event_header header;
    memcpy(&header, e.records[0], sizeof(header));
    header.drop_epoch = UINT8_MAX;
    memcpy(e.records[0], &header, sizeof(header));
    e.stats.attempted = (uint64_t)UINT32_MAX + 2u;
    e.stats.accepted = e.stats.attempted;
    e.stats.committed = e.stats.accepted;
    e.stats.collected = e.stats.committed;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(!r.completeness_established &&
              finding_count(&r, C30E_V_FK_AMBIGUOUS_WRAP) != 0 &&
              finding_count(&r, C30E_V_FK_ORDER_VIOLATION) == 0 &&
              finding_count(&r, C30E_V_FK_DROP_EPOCH_UNCERTAIN) != 0,
          "SQ-2",
          "unresolved wrap and saturated 8-bit epoch stay ambiguous, not exact loss");
}

static uint64_t collision_mix(uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

static void case_bounded_probe(void) {
    const char *id = "BOUND-PROBE";
    const size_t wanted = C30E_V_MAX_PROBE + 1u;
    uint32_t sequences[C30E_V_MAX_PROBE + 1u];
    size_t matches = 0;
    evidence e;
    c30e_v_report r;
    evidence_init(&e);

    /* For 65 records, the accepted implementation's identity table has 256
     * slots. Deterministically construct 65 distinct keys with one home slot;
     * only the input generator mirrors the public-source hash, not the
     * expected fail-closed result. */
    for (uint32_t candidate = 0;
         candidate < 1000000u && matches < wanted; ++candidate) {
        uint64_t key = ((uint64_t)1u << 32) | candidate;
        if ((collision_mix(key) & 255u) == 17u)
            sequences[matches++] = candidate;
    }
    check(matches == wanted, id, "deterministic collision group is constructible");
    if (matches != wanted) return;

    e.manifest.ring_capacity = 16;
    e.manifest.registry_slots = 8;
    e.manifest.buffer_capacity_events = 128;
    e.manifest.buffer_capacity_bytes =
        e.manifest.buffer_capacity_events * C30E_CCTV_MAX_EVENT_SIZE;
    for (size_t i = 0; i < wanted; ++i)
        (void)add_task(&e, 1, sequences[i], 1000u + i,
                       C30E_TASK_CREATED);
    set_counts(&e, wanted);
    c30e_v_status status = validate(&e, &r, FINDINGS_MAX);
    report_invariants(id, status, &r);
    check(status == C30E_V_LIMIT &&
              r.dimensions_interrupted == C30E_V_IMPLEMENTED_DIMENSIONS &&
              !r.completeness_established &&
              finding_count(&r, C30E_V_FK_PROBE_BUDGET_EXHAUSTED) != 0,
          id, "collision-driven probe exhaustion interrupts and fails closed");
}

static void case_accounting(void) {
    static const char *ids[4] = {"ACC-E1", "ACC-E2", "ACC-E3", "ACC-E4"};
    for (unsigned equation = 0; equation < 4; ++equation) {
        evidence e;
        c30e_v_report r;
        base_nonempty(&e);
        switch (equation) {
        case 0: e.stats.dropped_invalid = 1; break;
        case 1: e.stats.abandoned = 1; break;
        case 2: e.stats.lost = 1; break;
        default: e.stats.registrations_attempted++; break;
        }
        (void)validate(&e, &r, FINDINGS_MAX);
        report_invariants(ids[equation], r.api_status, &r);
        check(r.accounting[equation].result ==
                  C30E_V_ACCOUNT_RESULT_CONTRADICTION,
              ids[equation], "one independently selected equation contradicts");
        for (unsigned other = 0; other < 4; ++other)
            if (other != equation)
                check(r.accounting[other].result ==
                          C30E_V_ACCOUNT_RESULT_BALANCED,
                      ids[equation], "non-mutated equation remains balanced");
    }

    evidence boundary;
    c30e_v_report boundary_report;
    evidence_init(&boundary);
    boundary.stats.attempted = UINT64_MAX;
    boundary.stats.accepted = UINT64_MAX;
    boundary.stats.committed = UINT64_MAX;
    boundary.stats.collected = UINT64_MAX;
    boundary.stats.registrations = UINT64_MAX;
    boundary.stats.registrations_attempted = UINT64_MAX;
    (void)validate(&boundary, &boundary_report, FINDINGS_MAX);
    for (unsigned equation = 0; equation < 4; ++equation)
        check(boundary_report.accounting[equation].result ==
                  C30E_V_ACCOUNT_RESULT_BALANCED,
              "ACC-UINT64-MAX",
              "exact UINT64_MAX equation boundary balances without overflow");

    evidence simultaneous;
    c30e_v_report simultaneous_report;
    base_nonempty(&simultaneous);
    simultaneous.stats.dropped_invalid = 1;
    simultaneous.stats.abandoned = 1;
    simultaneous.stats.lost = 1;
    (void)validate(&simultaneous, &simultaneous_report, FINDINGS_MAX);
    check(simultaneous_report.accounting[0].result ==
              C30E_V_ACCOUNT_RESULT_CONTRADICTION &&
          simultaneous_report.accounting[1].result ==
              C30E_V_ACCOUNT_RESULT_CONTRADICTION &&
          simultaneous_report.accounting[2].result ==
              C30E_V_ACCOUNT_RESULT_CONTRADICTION,
          "ACC-MULTIPLE",
          "simultaneous E1/E2/E3 discrepancies remain independently visible");

    for (unsigned equation = 0; equation < 4; ++equation) {
        evidence e;
        c30e_v_report r;
        evidence_init(&e);
        switch (equation) {
        case 0:
            e.stats.accepted = UINT64_MAX;
            e.stats.dropped_capacity = 1;
            break;
        case 1:
            e.stats.accepted = UINT64_MAX;
            e.stats.committed = UINT64_MAX;
            e.stats.abandoned = 1;
            break;
        case 2:
            e.stats.committed = UINT64_MAX;
            e.stats.collected = UINT64_MAX;
            e.stats.lost = 1;
            break;
        default:
            e.stats.registrations = UINT64_MAX;
            e.stats.dropped_admission = 1;
            break;
        }
        (void)validate(&e, &r, FINDINGS_MAX);
        report_invariants("ACC-OVERFLOW", r.api_status, &r);
        check(r.accounting[equation].result == C30E_V_ACCOUNT_RESULT_OVERFLOW,
              "ACC-OVERFLOW", "UINT64 addition overflow is not treated as equality");
    }

    evidence e;
    c30e_v_report r;
    base_nonempty(&e);
    e.provenance.accounting_capture_coherent = 0;
    e.stats.attempted++;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("ACC-UNQUALIFIED", r.api_status, &r);
    check(!r.completeness_established &&
              r.accounting[0].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED &&
              finding_count(&r, C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION) == 0,
          "ACC-UNQUALIFIED",
          "incoherent snapshot discrepancy is not authoritative corruption");

    base_nonempty(&e);
    e.profile.accounting_policy = C30E_V_ACCOUNTING_NONE;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("GATE-1", r.api_status, &r);
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) != 0,
          "GATE-1", "disabled accounting cannot bypass mandatory conservation");

    base_nonempty(&e);
    e.profile.accounting_policy = C30E_V_ACCOUNTING_NONE;
    e.profile.required_dimensions = 0;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) != 0,
          "GATE-empty-required-mask",
          "empty profile-required mask cannot disable mandatory contract dimensions");

    base_nonempty(&e);
    e.stats.owner_violations = UINT64_MAX;
    e.stats.shutdown_refusals = UINT64_MAX;
    e.stats.dropped_allocation = UINT64_MAX;
    e.stats.registrations_attempted = 2;
    e.stats.dropped_admission = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("LS-1", r.api_status, &r);
    check(r.accounting[0].result == C30E_V_ACCOUNT_RESULT_BALANCED &&
              r.accounting[3].result == C30E_V_ACCOUNT_RESULT_BALANCED,
          "LS-1", "control counters stay out of E1; admission failure stays in E4");

    base_nonempty(&e);
    e.stats.attempted = 2;
    e.stats.accepted = 1;
    e.stats.dropped_capacity = 1;
    e.stats.drop_epoch = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(r.accounting[0].result == C30E_V_ACCOUNT_RESULT_BALANCED &&
              r.accounting[1].result == C30E_V_ACCOUNT_RESULT_BALANCED &&
              r.accounting[2].result == C30E_V_ACCOUNT_RESULT_BALANCED &&
              r.accounting[3].result == C30E_V_ACCOUNT_RESULT_BALANCED &&
              (r.unqualified_dimensions & C30E_V_DIM_LOSS) != 0 &&
              !r.completeness_established,
          "LS-emission",
          "balanced emitted trace with genuine event loss remains incomplete");

    base_nonempty(&e);
    e.provenance.accounting_no_counter_wrap = 0;
    e.stats.attempted++;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(r.accounting[0].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED &&
              finding_count(&r,
                  C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION) == 0 &&
              !r.completeness_established,
          "ACC-WRAP-UNKNOWN",
          "unknown recorder-side wrap prevents authoritative discrepancy");

    evidence_init(&e);
    e.profile.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
    e.provenance.drop_epoch_scope_qualified = 1;
    e.stats.attempted = 2;
    e.stats.accepted = 1;
    e.stats.dropped_capacity = 1;
    e.stats.drop_epoch = 0;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("ACC-E5", r.api_status, &r);
    check(r.accounting[4].result == C30E_V_ACCOUNT_RESULT_CONTRADICTION,
          "ACC-E5", "qualified full-width epoch mismatch is detected");

    evidence_init(&e);
    e.profile.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
    e.provenance.drop_epoch_scope_qualified = 1;
    e.stats.dropped_capacity = UINT64_MAX;
    e.stats.dropped_retired = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("ACC-E5-overflow", r.api_status, &r);
    check(r.accounting[4].result == C30E_V_ACCOUNT_RESULT_OVERFLOW,
          "ACC-E5-overflow", "full-width epoch sum overflow is fail-closed");
}

static void case_loss_categories(void) {
    evidence e;
    c30e_v_report r;
    evidence_init(&e);
    e.profile.task_coverage = C30E_V_REL_COVERAGE_EMPTY;
    e.provenance.empty_expectations_declared = 1;
    e.profile.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
    e.provenance.drop_epoch_scope_qualified = 1;
    e.stats.attempted = 1;
    e.stats.accepted = 1;
    e.stats.abandoned = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    for (unsigned equation = 0; equation < 5; ++equation)
        check(r.accounting[equation].result == C30E_V_ACCOUNT_RESULT_BALANCED,
              "LS-abandonment",
              "abandoned reservation remains accepted and does not advance loss epoch");
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_LOSS) != 0,
          "LS-abandonment", "abandonment is loss, not a collected observation");

    evidence_init(&e);
    e.profile.task_coverage = C30E_V_REL_COVERAGE_EMPTY;
    e.provenance.empty_expectations_declared = 1;
    e.profile.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
    e.provenance.drop_epoch_scope_qualified = 1;
    e.stats.attempted = 1;
    e.stats.accepted = 1;
    e.stats.committed = 1;
    e.stats.lost = 1;
    e.stats.drop_epoch = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    for (unsigned equation = 0; equation < 5; ++equation)
        check(r.accounting[equation].result == C30E_V_ACCOUNT_RESULT_BALANCED,
              "LS-explicit-discard",
              "explicitly discarded committed record is distinct and epoch-counted");
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_LOSS) != 0,
          "LS-explicit-discard", "discarded event cannot establish complete footage");
}

static void case_snapshot_and_scope(void) {
    evidence e;
    c30e_v_report r;
    base_nonempty(&e);
    e.provenance.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    e.stats.attempted = 2;
    e.stats.accepted = 2;
    e.stats.committed = 1;
    e.stats.collected = 1;
    e.stats.outstanding = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("SNAP-FINAL", r.api_status, &r);
    check(!r.completeness_established &&
              finding_count(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT) != 0,
          "SNAP-FINAL", "FINAL with outstanding work is rejected as final evidence");

    base_nonempty(&e);
    e.stats.attempted = 2;
    e.stats.accepted = 2;
    e.stats.committed = 2;
    e.stats.collected = 1;
    e.stats.pending = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(!r.completeness_established &&
              finding_count(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT) != 0,
          "SNAP-FINAL-pending", "FINAL with pending committed data is not final");

    base_nonempty(&e);
    e.provenance.snapshot_kind = C30E_V_SNAPSHOT_QUIESCENT;
    e.stats.attempted = 2;
    e.stats.accepted = 2;
    e.stats.committed = 2;
    e.stats.collected = 1;
    e.stats.pending = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("SNAP-QUIESCENT", r.api_status, &r);
    check(!r.completeness_established,
          "SNAP-QUIESCENT", "balanced but unsettled cutoff is not complete");

    base_nonempty(&e);
    e.provenance.snapshot_kind = C30E_V_SNAPSHOT_QUIESCENT;
    e.stats.attempted = 2;
    e.stats.accepted = 2;
    e.stats.committed = 1;
    e.stats.collected = 1;
    e.stats.outstanding = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(!r.completeness_established,
          "SNAP-QUIESCENT-outstanding",
          "QUIESCENT outstanding reservation blocks completeness");

    base_nonempty(&e);
    e.provenance.snapshot_kind = C30E_V_SNAPSHOT_LIVE;
    e.stats.attempted = 2;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("SNAP-LIVE", r.api_status, &r);
    check(!r.completeness_established &&
              r.accounting[0].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED &&
              finding_count(&r, C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION) == 0,
          "SNAP-LIVE", "LIVE discrepancy remains unqualified, not definitive corruption");

    base_nonempty(&e);
    e.profile.footage_scope = C30E_V_FOOTAGE_SCOPE_DECLARED_SUBSET;
    e.stats.collected = 3;
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("REC-SUBSET", r.api_status, &r);
    check(!r.completeness_established &&
              finding_count(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION) == 0,
          "REC-SUBSET", "declared subset mismatch is not a decisive contradiction");

    base_nonempty(&e);
    e.profile.footage_scope = C30E_V_FOOTAGE_SCOPE_UNKNOWN;
    e.stats.collected = 4;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(!r.completeness_established &&
              finding_count(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION) == 0,
          "REC-UNKNOWN", "unknown footage scope does not license a count verdict");

    evidence_init(&e);
    for (uint32_t i = 0; i < 9; ++i)
        (void)add_task(&e, 1, i, 100u + i, C30E_TASK_CREATED);
    set_counts(&e, 9);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("REC-CUMULATIVE", r.api_status, &r);
    check(r.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "REC-CUMULATIVE",
          "nine records exceed the eight-event aggregate capacity without violating cumulative scope");
}

static void case_relationship_and_clock(void) {
    evidence e;
    c30e_v_report r;
    evidence_init(&e);
    (void)add_task(&e, 1, 0, 100, C30E_TASK_CREATED);
    (void)add_task(&e, 1, 1, 200, C30E_TASK_CREATED);
    (void)add_edge(&e, 2, 100, 200);
    (void)add_edge(&e, 3, 200, 100);
    set_counts(&e, 4);
    e.profile.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    e.dependency_count = 2;
    for (size_t i = 0; i < 2; ++i) {
        e.dependencies[i].predecessor_task_id = i == 0 ? 100 : 200;
        e.dependencies[i].successor_task_id = i == 0 ? 200 : 100;
        e.dependencies[i].edge_type = C30E_EDGE_DATA;
        e.dependencies[i].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
        e.dependencies[i].scope_set = 1;
    }
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("REL-1-cycle", r.api_status, &r);
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
          "REL-1-cycle", "observed dependency cycle blocks relationship qualification");

    evidence_init(&e);
    (void)add_task(&e, 1, 0, 100, C30E_TASK_CREATED);
    (void)add_edge(&e, 1, 100, 999);
    set_counts(&e, 2);
    e.profile.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    e.dependency_count = 1;
    e.dependencies[0].predecessor_task_id = 100;
    e.dependencies[0].successor_task_id = 999;
    e.dependencies[0].edge_type = C30E_EDGE_DATA;
    e.dependencies[0].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
    e.dependencies[0].scope_set = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
          "REL-missing-endpoint",
          "edge to an absent authoritative TASK endpoint cannot qualify");

    evidence_init(&e);
    (void)add_task(&e, 1, 0, 100, C30E_TASK_CREATED);
    (void)add_task(&e, 1, 1, 200, C30E_TASK_CREATED);
    (void)add_edge(&e, 2, 100, 200);
    set_counts(&e, 3);
    e.profile.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    e.dependency_count = 1;
    e.dependencies[0].predecessor_task_id = 100;
    e.dependencies[0].successor_task_id = 200;
    e.dependencies[0].edge_type = C30E_EDGE_DATA;
    e.dependencies[0].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
    e.dependencies[0].scope_set = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(r.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "REL-valid-DAG", "qualified direct acyclic dependency remains admissible");

    evidence_init(&e);
    (void)add_task(&e, 1, 0, 100, C30E_TASK_CREATED);
    (void)add_task(&e, 1, 1, 200, C30E_TASK_CREATED);
    size_t inferred_edge = add_edge(&e, 2, 100, 200);
    c30e_cctv_edge_event edge;
    memcpy(&edge, e.records[inferred_edge], sizeof(edge));
    edge.observed = 0;
    memcpy(e.records[inferred_edge], &edge, sizeof(edge));
    set_counts(&e, 3);
    e.profile.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    e.dependency_count = 1;
    e.dependencies[0].predecessor_task_id = 100;
    e.dependencies[0].successor_task_id = 200;
    e.dependencies[0].edge_type = C30E_EDGE_DATA;
    e.dependencies[0].evidence = C30E_V_EDGE_EVIDENCE_INFERRED;
    e.dependencies[0].scope_set = 1;
    (void)validate(&e, &r, FINDINGS_MAX);
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
          "REL-inferred",
          "inferred edge evidence does not establish direct relationship authority");

    base_nonempty(&e);
    e.profile.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    e.provenance.gpu_timing_origin_qualified = 1;
    (void)add_gpu(&e, 1, 100, C30E_GRADE_DIRECT,
                  C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT);
    set_counts(&e, 2);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("CLK-direct", r.api_status, &r);
    check(r.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "CLK-direct", "direct comparable same-record host timing remains admissible");

    base_nonempty(&e);
    e.profile.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    e.provenance.gpu_timing_origin_qualified = 1;
    (void)add_gpu(&e, 1, 100, C30E_GRADE_DIRECT, 0);
    set_counts(&e, 2);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("CLK-optional", r.api_status, &r);
    check(r.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "CLK-optional", "OPTIONAL absence is not treated as an observed timestamp");
    check(finding_count(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE) != 0,
          "CLK-optional", "optional missing field is explicitly disclosed");

    base_nonempty(&e);
    e.profile.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    e.profile.gpu_timing_policy = C30E_V_GPU_TIMING_REQUIRED;
    e.provenance.gpu_timing_origin_qualified = 1;
    (void)add_gpu(&e, 1, 100, C30E_GRADE_DIRECT, 0);
    set_counts(&e, 2);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("CLK-required", r.api_status, &r);
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
          "CLK-required", "required missing timing cannot qualify CLOCK");

    base_nonempty(&e);
    e.profile.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    e.provenance.gpu_timing_origin_qualified = 1;
    (void)add_gpu(&e, 1, 100, C30E_GRADE_INFERRED,
                  C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT);
    set_counts(&e, 2);
    (void)validate(&e, &r, FINDINGS_MAX);
    report_invariants("CLK-inferred", r.api_status, &r);
    check(!r.completeness_established &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
          "CLK-inferred", "inferred timing never gains direct authority");
}

static void case_api_failure(void) {
    evidence e;
    c30e_v_report r;
    base_nonempty(&e);
    size_t capacity;
    c30e_v_input in = input_for(&e, &capacity);
    in.profile_length--;
    memset(&r, 0, sizeof(r));
    r.findings = findings;
    r.findings_capacity = FINDINGS_MAX;
    c30e_v_status status = c30e_v_validate(&in, &r);
    report_invariants("API-1", status, &r);
    check(status != C30E_V_OK && !r.completeness_established &&
              r.classification != C30E_V_COMPLETE_FOR_PROFILE,
          "API-1", "malformed interface size cannot establish completeness");
}

int main(void) {
    unsigned before;
#define RUN_CASE(name, fn) do { \
    before = failures; \
    fn(); \
    if (failures == before) fprintf(stderr, "PASS case=%s\n", name); \
    else fprintf(stderr, "FAIL case=%s\n", name); \
} while (0)
    RUN_CASE("positive-and-diagnostic-boundaries", case_positive_and_capacity);
    RUN_CASE("empty-and-removed-observation", case_empty_and_missing_observation);
    RUN_CASE("identity-and-sequence", case_identity_and_sequence);
    RUN_CASE("bounded-probe-exhaustion", case_bounded_probe);
    RUN_CASE("equations-provenance-and-epochs", case_accounting);
    RUN_CASE("loss-category-separation", case_loss_categories);
    RUN_CASE("snapshot-and-footage-scope", case_snapshot_and_scope);
    RUN_CASE("relationship-and-clock", case_relationship_and_clock);
    RUN_CASE("malformed-api-input", case_api_failure);
#undef RUN_CASE
    fprintf(stderr, "Independent cases: checks=%u failures=%u\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
