/*
 * C30e E2.2e - standalone validator fixtures (v01-v188).
 * v01-v92 retain the accepted E2.2b/E2.2c-R2 obligations; v93-v112 cover
 * temporal evidence, clock uncertainty, field availability and command identity;
 * v113-v132 retain the E2.2e-M1 accounting obligations; v133-v149 cover the
 * E2.2e-M2 recorder-to-evidence reconciliation contract; v150-v178 cover the
 * E2.2e-M3 independent conservation qualification and positive completeness
 * gate; v181-v186 close residual decision-integrity findings, v187 covers
 * cumulative footage beyond the per-ring capacity; v188 covers conflicting
 * and ambiguous duplicate identity invalidation; v189 injects allocation
 * failures in a dedicated test build.
 *
 * Build (no production binaries, no recorder linkage, no service):
 *   clang -std=c11 -Wall -Wextra -Wno-unused-parameter -I../c \
 *     -o test_c30e_cctv_validator \
 *     ../c/c30e_cctv_validator.c tests/test_c30e_cctv_validator.c
 *
 * Run with bounded execution:
 *   perl -e 'alarm shift; exec @ARGV' 30 ./test_c30e_cctv_validator
 *
 * v01-v26 retain the original E2.2b obligations; v27-v52 are focused
 * regressions for findings F01-F06 and the bounded-probe requirement.
 * All evidence is caller-owned; no live process, credential or network is used.
 */

#include "../c/c30e_cctv_validator.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { \
    fprintf(stderr, "  FAIL: %s (line %d)\n", (msg), __LINE__); g_fail++; return -1; } } while (0)
#define OK(msg) do { fprintf(stderr, "  PASS: %s\n", (msg)); g_pass++; } while (0)
static void begin(const char *n) { fprintf(stderr, "\n=== %s ===\n", n); }
#define RUN(f) do { if (g_fail) { fprintf(stderr, "  SKIP: %s (prior failure)\n", #f); } \
                    else { (void)(f)(); } } while (0)

#define MAXV 300
#define RECSZ C30E_CCTV_MAX_EVENT_SIZE
static uint8_t g_run[16] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
static uint8_t g_other[16] = {99,98,97,96,95,94,93,92,91,90,89,88,87,86,85,84};
static uint8_t g_src[16] = "e22b-r1-source";
static uint8_t g_unaligned[4][RECSZ + 8]; /* genuinely unaligned storage slots */

typedef struct {
    uint8_t data[MAXV][RECSZ];
    c30e_v_event_view views[MAXV];
    uint16_t timing_availability[MAXV];
    size_t n;
} evset;

static void ev_init(evset *s) { memset(s, 0, sizeof(*s)); }

/* Build a structurally valid, family-complete record in aligned storage. */
static void ev_add(evset *s, uint32_t pid, uint32_t seq, uint64_t task,
                   uint8_t family, uint8_t epoch) {
    c30e_cctv_event ev;
    c30e_cctv_event_header h;
    size_t i = s->n++, n;
    if (i >= MAXV) { fprintf(stderr, "evset overflow\n"); exit(2); }
    memset(&ev, 0, sizeof(ev));
    memset(&h, 0, sizeof(h));
    h.schema_version = C30E_CCTV_SCHEMA_VERSION;
    h.event_family = family ? family : (uint8_t)C30E_EV_TASK;
    h.clock_domain = (uint8_t)C30E_CLOCK_HOST_MONOTONIC;
    h.observation_grade = (uint8_t)C30E_GRADE_DIRECT;
    h.validity_flags = 1;
    h.drop_epoch = epoch;
    memcpy(h.run_id, g_run, sizeof(h.run_id));
    h.task_id = task;
    h.producer_id = pid;
    h.producer_sequence = seq;
    n = c30e_v_family_record_size(h.event_family);
    if (n == 0) n = sizeof(h); /* unsupported family uses header-only bytes */
    h.event_size = (uint32_t)n;
    memcpy(&ev.hdr, &h, sizeof(h));

    switch (h.event_family) {
        case C30E_EV_TASK:
            ev.task.task_state = C30E_TASK_BEGIN;
            ev.task.work_units = 10; ev.task.work_rows = 2;
            memcpy(ev.task.source_symbol, "fixture", 7);
            break;
        case C30E_EV_EDGE:
            ev.edge.predecessor_task_id = task ? task - 1 : 0;
            ev.edge.successor_task_id = task + 1;
            ev.edge.edge_type = C30E_EDGE_DATA; ev.edge.observed = 1;
            memcpy(ev.edge.source_rule, "fixture", 7);
            break;
        case C30E_EV_CPU:
            ev.cpu.omp_team_size = 4; ev.cpu.os_tid = 1;
            memcpy(ev.cpu.source_symbol, "fixture", 7);
            break;
        case C30E_EV_SYNC:
            ev.sync.sync_type = 1; ev.sync.owner_task_id = task;
            break;
        case C30E_EV_GPU:
            ev.gpu.gpu_state = C30E_GPU_COMMIT;
            ev.gpu.device_id = 1; ev.gpu.command_id = task;
            ev.gpu.queue_id = 1; memcpy(ev.gpu.pipeline_label, "fixture", 7);
            break;
        case C30E_EV_RESOURCE:
            ev.resource.value = task; ev.resource.validity = 1;
            memcpy(ev.resource.counter_name, "fixture", 7);
            break;
        case C30E_EV_OBSERVER:
            ev.observer.tier = C30E_CCTV_TIER_DETAILED;
            ev.observer.ring_capacity = 8;
            break;
        case C30E_EV_PHASE:
            ev.phase.phase = C30E_PHASE_DECODE; ev.phase.forward_id = task;
            break;
        case C30E_EV_REQUEST:
            ev.request.request_class = 1; ev.request.token_count = task;
            break;
        default:
            break;
    }
    memcpy(s->data[i], &ev, n);
    s->views[i].bytes = s->data[i];
    s->views[i].length = n;
}

static void ev_patch_hdr(evset *s, size_t idx, void (*fn)(c30e_cctv_event_header *)) {
    c30e_cctv_event_header h;
    memcpy(&h, s->data[idx], sizeof(h));
    fn(&h);
    memcpy(s->data[idx], &h, sizeof(h));
}
/* E2.2d direct field patchers (bounded memcpy, no typed untrusted deref). */
static void ev_patch_timestamp(evset *s, size_t idx, uint64_t v) {
    c30e_cctv_event_header h;
    memcpy(&h, s->data[idx], sizeof(h));
    h.timestamp_ns = v;
    memcpy(s->data[idx], &h, sizeof(h));
}
static void ev_patch_clock_domain(evset *s, size_t idx, uint8_t v) {
    c30e_cctv_event_header h;
    memcpy(&h, s->data[idx], sizeof(h));
    h.clock_domain = v;
    memcpy(s->data[idx], &h, sizeof(h));
}
static void ev_patch_validity(evset *s, size_t idx, uint8_t v) {
    c30e_cctv_event_header h;
    memcpy(&h, s->data[idx], sizeof(h));
    h.validity_flags = v;
    memcpy(s->data[idx], &h, sizeof(h));
}
static void ev_set_gpu_times(evset *s, size_t idx,
                             uint64_t enc, uint64_t com, uint64_t sch,
                             uint64_t gst, uint64_t gen, uint64_t cmp,
                             uint64_t con, uint8_t valid, uint64_t err) {
    c30e_cctv_gpu_event g;
    memcpy(&g, s->data[idx], sizeof(g));
    g.host_encode_ns = enc; g.host_commit_ns = com; g.host_scheduled_ns = sch;
    g.gpu_start_ns = gst; g.gpu_end_ns = gen;
    g.host_completed_ns = cmp; g.host_consumed_ns = con;
    g.gpu_time_valid = valid; g.clock_error_ns = err;
    memcpy(s->data[idx], &g, sizeof(g));
}
static void ev_set_gpu_identity(evset *s, size_t idx, uint8_t state,
                                uint64_t device, uint64_t command) {
    c30e_cctv_gpu_event g;
    memcpy(&g, s->data[idx], sizeof(g));
    g.gpu_state = state; g.device_id = device; g.command_id = command;
    memcpy(s->data[idx], &g, sizeof(g));
}
static void ev_set_gpu_queue(evset *s, size_t idx, uint64_t queue) {
    c30e_cctv_gpu_event g;
    memcpy(&g, s->data[idx], sizeof(g));
    g.queue_id = queue;
    memcpy(s->data[idx], &g, sizeof(g));
}
static void ev_set_timing_availability(evset *s, size_t idx, uint16_t mask) {
    s->timing_availability[idx] = mask;
}
static void ev_set_cpu_schedule(evset *s, size_t idx, uint64_t begin, uint64_t end) {
    c30e_cctv_cpu_event c;
    memcpy(&c, s->data[idx], sizeof(c));
    c.scheduled_in_ns = begin; c.scheduled_out_ns = end;
    memcpy(s->data[idx], &c, sizeof(c));
}
static void ev_set_task_state(evset *s, size_t idx, uint8_t state) {
    c30e_cctv_task_event t;
    memcpy(&t, s->data[idx], sizeof(t));
    t.task_state = state;
    memcpy(s->data[idx], &t, sizeof(t));
}
static void ev_patch_task_parent(evset *s, size_t idx, uint64_t parent) {
    c30e_cctv_event_header h;
    memcpy(&h, s->data[idx], sizeof(h));
    h.parent_task_id = parent;
    memcpy(s->data[idx], &h, sizeof(h));
}
static void set_schema2(c30e_cctv_event_header *h) { h->schema_version = 99; }
static void set_family99(c30e_cctv_event_header *h) { h->event_family = 99; }
static void set_family77(c30e_cctv_event_header *h) { h->event_family = 77; }
static void set_sizebig(c30e_cctv_event_header *h) { h->event_size = 1024; }
static void set_sizeheader(c30e_cctv_event_header *h) {
    h->event_size = (uint32_t)sizeof(c30e_cctv_event_header);
}
static void set_run_other(c30e_cctv_event_header *h) {
    memcpy(h->run_id, g_other, sizeof(h->run_id));
}
static void set_sat_epoch(c30e_cctv_event_header *h) { h->drop_epoch = 255; }
static void set_grade_inferred(c30e_cctv_event_header *h) {
    h->observation_grade = C30E_GRADE_INFERRED;
}
static void set_grade_unavailable(c30e_cctv_event_header *h) {
    h->observation_grade = C30E_GRADE_UNAVAILABLE;
}
static void set_grade_invalid(c30e_cctv_event_header *h) {
    h->observation_grade = UINT8_MAX;
}

static void ev_patch_task_work(evset *s, size_t idx, uint64_t v) {
    c30e_cctv_task_event r;
    memcpy(&r, s->data[idx], sizeof(r));
    r.work_units = v;
    memcpy(s->data[idx], &r, sizeof(r));
}
static void ev_patch_task_state(evset *s, size_t idx, uint8_t state) {
    c30e_cctv_task_event r;
    memcpy(&r, s->data[idx], sizeof(r));
    r.task_state = state;
    memcpy(s->data[idx], &r, sizeof(r));
}
static void ev_patch_context(evset *s, size_t idx, uint8_t request,
                             uint32_t forward) {
    c30e_cctv_event_header h;
    memcpy(&h, s->data[idx], sizeof(h));
    memset(h.request_id, request, sizeof(h.request_id));
    h.forward_id = forward;
    memcpy(s->data[idx], &h, sizeof(h));
}
static void ev_patch_edge_observed(evset *s, size_t idx, uint8_t observed) {
    c30e_cctv_edge_event r;
    memcpy(&r, s->data[idx], sizeof(r));
    r.observed = observed;
    memcpy(s->data[idx], &r, sizeof(r));
}
static void ev_patch_edge_pred(evset *s, size_t idx, uint64_t v) {
    c30e_cctv_edge_event r;
    memcpy(&r, s->data[idx], sizeof(r));
    r.predecessor_task_id = v;
    memcpy(s->data[idx], &r, sizeof(r));
}
static void ev_patch_edge_succ(evset *s, size_t idx, uint64_t v) {
    c30e_cctv_edge_event r;
    memcpy(&r, s->data[idx], sizeof(r));
    r.successor_task_id = v;
    memcpy(s->data[idx], &r, sizeof(r));
}
static void ev_patch_gpu_cmd(evset *s, size_t idx, uint64_t v) {
    c30e_cctv_gpu_event r;
    memcpy(&r, s->data[idx], sizeof(r));
    r.command_id = v;
    memcpy(s->data[idx], &r, sizeof(r));
}
/* F01: place a genuinely valid record into unaligned caller-owned storage. */
static void ev_make_unaligned(evset *s, size_t idx, unsigned slot) {
    if (slot >= 4) { fprintf(stderr, "unaligned slot overflow\n"); exit(2); }
    memcpy(g_unaligned[slot] + 1, s->data[idx], s->views[idx].length);
    s->views[idx].bytes = g_unaligned[slot] + 1;
}

typedef struct {
    evset s;
    c30e_cctv_run_manifest m;
    c30e_v_profile p;
    c30e_v_provenance pv;
    c30e_cctv_stats st;
    uint8_t st_run[16];
    c30e_v_expected_event ex[MAXV];
    size_t nex;
} fixture;

static void fx_init(fixture *f) {
    ev_init(&f->s);
    memset(&f->m, 0, sizeof(f->m));
    f->m.schema_version = C30E_CCTV_SCHEMA_VERSION;
    strcpy(f->m.schema_string, C30E_CCTV_SCHEMA_STRING);
    memcpy(f->m.run_id, g_run, sizeof(f->m.run_id));
    f->m.ring_capacity = 8;
    f->m.registry_slots = 8;
    /* Accepted recorder semantics: aggregate capacity = slots * per-ring.
     * Cumulative evidence may still exceed this; it is not a validator limit. */
    f->m.buffer_capacity_events = 64;
    f->m.buffer_capacity_bytes = 1u << 20; /* >= 64*512, <= default budget */
    f->m.byte_budget = C30E_CCTV_DEFAULT_BYTE_BUDGET;
    memset(&f->p, 0, sizeof(f->p));
    f->p.version = C30E_V_PROFILE_VERSION;
    f->p.schema_version = C30E_CCTV_SCHEMA_VERSION;
    memcpy(f->p.run_id, g_run, sizeof(f->p.run_id));
    f->p.supported_family_mask = 0x3FFu;
    f->p.required_dimensions = C30E_V_IMPLEMENTED_DIMENSIONS;
    f->p.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    f->p.require_expectations = 1;
    f->p.require_snapshot = 1;
    f->p.expectations_complete = 1;
    f->p.task_existence_family_mask = (1u << (C30E_EV_TASK - 1));
    f->p.task_required_lifecycle_mask = 0;
    f->p.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    f->p.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    f->p.task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f->p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f->p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    /* E2.2d defaults: no cross-record scope, recorder-baseline validity,
     * both named domains supported, and no temporal rule enabled. */
    f->p.clock_scope = C30E_V_CLOCK_SCOPE_NONE;
    f->p.supported_clock_domains = C30E_V_CLOCK_DOMAIN_ALL;
    f->p.validity_policy = C30E_V_VALIDITY_BASELINE;
    f->p.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    f->p.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    memset(&f->pv, 0, sizeof(f->pv));
    f->pv.version = C30E_V_PROVENANCE_VERSION;
    memcpy(f->pv.source_id, g_src, sizeof(f->pv.source_id));
    memcpy(f->pv.run_id, g_run, sizeof(f->pv.run_id));
    f->pv.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    f->pv.expectations_independent = 1;
    f->pv.order_guaranteed = 1;
    f->pv.no_wrap_certified = 1;
    f->pv.aggregate_count_trusted = 1;
    f->pv.empty_expectations_declared = 0;
    f->pv.relationship_expectations_independent = 1;
    f->pv.task_existence_independent = 1;
    memset(&f->st, 0, sizeof(f->st));
    memcpy(f->st_run, g_run, sizeof(f->st_run));
    f->nex = 0;
}

static void fx_stats(fixture *f, uint64_t n) {
    f->st.attempted = n; f->st.accepted = n;
    f->st.committed = n; f->st.collected = n;
    f->st.drop_epoch = 0;
}
static void fx_account_authority(fixture *f) {
    f->p.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    f->pv.accounting_counters_trusted = 1;
    f->pv.accounting_scope_established = 1;
    f->pv.accounting_capture_coherent = 1;
    f->pv.accounting_no_counter_wrap = 1;
    f->pv.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
}
static void fx_exp(fixture *f, uint32_t pid, uint32_t seq, uint64_t task) {
    c30e_v_expected_event e;
    memset(&e, 0, sizeof(e));
    e.producer_id = pid; e.producer_sequence = seq; e.task_id = task;
    e.check_task_id = 1;
    if (f->nex >= MAXV) { fprintf(stderr, "expectation overflow\n"); exit(2); }
    f->ex[f->nex++] = e;
}
static void fx_parent_expect(c30e_v_expected_parent *e, uint64_t task,
                             uint64_t parent) {
    memset(e, 0, sizeof(*e));
    e->task_id = task;
    e->parent_task_id = parent;
    e->evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
    e->scope_set = 1;
}
static void fx_dependency_expect(c30e_v_expected_dependency *e,
                                 uint64_t predecessor, uint64_t successor,
                                 uint32_t type, uint8_t evidence) {
    memset(e, 0, sizeof(*e));
    e->predecessor_task_id = predecessor;
    e->successor_task_id = successor;
    e->edge_type = type;
    e->evidence = evidence;
    e->scope_set = 1;
}
static c30e_v_input g_in; /* one input snapshot per call; fixtures are serial */
static c30e_v_input *fx_input(fixture *f) {
    memset(&g_in, 0, sizeof(g_in));
    g_in.contract_version = C30E_V_CONTRACT_VERSION;
    g_in.manifest = &f->m; g_in.manifest_length = sizeof(f->m);
    g_in.events = f->s.views; g_in.event_count = f->s.n;
    g_in.timing_availability = f->s.n ? f->s.timing_availability : NULL;
    g_in.timing_availability_count = f->s.n;
    g_in.stats = &f->st; g_in.stats_length = sizeof(f->st);
    g_in.stats_run_id = f->st_run; g_in.stats_run_id_length = 16;
    g_in.expected = f->nex ? f->ex : NULL; g_in.expected_count = f->nex;
    g_in.profile = &f->p; g_in.profile_length = sizeof(f->p);
    g_in.provenance = &f->pv; g_in.provenance_length = sizeof(f->pv);
    return &g_in;
}
static void fx_gpu_host_pair(fixture *f, uint64_t first, uint64_t second,
                             uint64_t error_ns) {
    f->p.gpu_rule_mask |= C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    f->pv.gpu_timing_origin_qualified = 1;
    ev_add(&f->s, 1, 1, 100, C30E_EV_GPU, 0);
    ev_set_gpu_identity(&f->s, 0, C30E_GPU_COMMIT, 1, 200);
    ev_set_gpu_times(&f->s, 0, first, second, 0, 0, 0, 0, 0, 0, error_ns);
    ev_set_timing_availability(&f->s, 0,
                               C30E_V_TIME_GPU_HOST_ENCODE |
                               C30E_V_TIME_GPU_HOST_COMMIT);
    fx_stats(f, 1);
    fx_exp(f, 1, 1, 100);
}

static c30e_v_finding g_findings[8192];
static c30e_v_report mk_report(void) {
    c30e_v_report r;
    memset(&r, 0, sizeof(r));
    r.findings = g_findings;
    r.findings_capacity = 8192;
    return r;
}
static int has_finding(const c30e_v_report *r, c30e_v_finding_kind k) {
    for (size_t i = 0; i < r->findings_written; i++)
        if (r->findings[i].kind == (uint32_t)k) return 1;
    return 0;
}
static int has_finding_with_severity(const c30e_v_report *r,
                                     c30e_v_finding_kind k,
                                     c30e_v_severity severity) {
    for (size_t i = 0; i < r->findings_written; i++)
        if (r->findings[i].kind == (uint32_t)k &&
            r->findings[i].severity == (uint32_t)severity)
            return 1;
    return 0;
}
static const c30e_v_finding *finding_of(const c30e_v_report *r,
                                        c30e_v_finding_kind k) {
    for (size_t i = 0; i < r->findings_written; i++)
        if (r->findings[i].kind == (uint32_t)k) return &r->findings[i];
    return NULL;
}
static size_t count_findings(const c30e_v_report *r, c30e_v_finding_kind k) {
    size_t n = 0;
    for (size_t i = 0; i < r->findings_written; i++)
        if (r->findings[i].kind == (uint32_t)k) n++;
    return n;
}
static uint64_t fixture_mix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
static size_t fixture_task_bucket(uint64_t task_id) {
    return (size_t)(fixture_mix64(task_id ^ 0xd1b54a32d192ed03ULL) &
                    (131072u - 1u));
}
static size_t fixture_gpu_bucket(uint64_t device, uint64_t command) {
    return (size_t)(fixture_mix64(device ^ (command * 0x9e3779b97f4a7c15ULL)) &
                    255u); /* mirrors gpu_n = pow2(2*65) = 256 */
}

/* ---- v01: valid multi-producer, complete-for-profile ----------------------- */
static int v01(void) {
    begin("v01 valid multi-producer complete");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 101, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 102, C30E_EV_CPU, 0);
    ev_add(&f.s, 2, 1, 200, C30E_EV_TASK, 0);
    ev_add(&f.s, 2, 2, 201, C30E_EV_TASK, 0);
    fx_stats(&f, 5);
    fx_account_authority(&f);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 101); fx_exp(&f, 1, 3, 102);
    fx_exp(&f, 2, 1, 200); fx_exp(&f, 2, 2, 201);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(r.classification == C30E_V_INDETERMINATE, "overall completeness unqualified");
    CHECK(r.completeness_established == 0, "E2.2b never claims overall completeness");
    CHECK(r.implemented_dimensions_valid == 1, "implemented dimensions valid");
    CHECK(r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS, "only implemented dims");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN, "critical path stays unknown");
    CHECK(!r.findings_truncated && r.findings_written == r.findings_total,
          "all findings retained");
    OK("implemented dimensions pass; overall completeness stays unqualified");
    return 0;
}

/* ---- v02/v03: empty traces -------------------------------------------------- */
static int v02(void) {
    begin("v02 empty trace without expectations");
    fixture f; fx_init(&f);
    fx_stats(&f, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.classification == C30E_V_INDETERMINATE, "empty is indeterminate");
    CHECK(r.completeness_established == 0, "empty never inherits completeness");
    CHECK(has_finding(&r, C30E_V_FK_MISSING_COVERAGE), "missing coverage reported");
    OK("empty without expectations is not automatically complete");
    return 0;
}
static int v03(void) {
    begin("v03 empty trace with expectations");
    fixture f; fx_init(&f);
    fx_stats(&f, 0);
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 11);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE, "descriptive incomplete");
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_MISSING), "missing events reported");
    OK("empty with expectations is descriptively incomplete");
    return 0;
}

/* ---- v04: mixed-run records ------------------------------------------------- */
static int v04(void) {
    begin("v04 mixed-run records");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 11, C30E_EV_TASK, 0);
    ev_patch_hdr(&f.s, 1, set_run_other);
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.classification == C30E_V_INVALID, "mixed run is invalid");
    CHECK(has_finding(&r, C30E_V_FK_RUN_MISMATCH), "run mismatch reported");
    OK("mixed-run record rejected");
    return 0;
}

/* ---- v05/v06: duplicates ---------------------------------------------------- */
static int v05(void) {
    begin("v05 identical duplicates");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_KEY), "duplicate reported");
    CHECK(!has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "no conflict for identical payload");
    CHECK(r.classification == C30E_V_INVALID, "duplicate is decisive invalid");
    OK("identical duplicate detected without false conflict");
    return 0;
}
static int v06(void) {
    begin("v06 conflicting duplicates");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_patch_task_work(&f.s, 1, 999); /* identical header, different payload */
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_KEY), "duplicate reported");
    CHECK(has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "conflicting payload reported");
    OK("conflicting duplicate detected field-wise");
    return 0;
}

/* ---- v07/v08: truncated and unaligned -------------------------------------- */
static int v07(void) {
    begin("v07 truncated record");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    f.s.views[0].length = 4;
    fx_stats(&f, 1);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_TRUNCATED_RECORD), "truncated reported");
    CHECK(r.classification == C30E_V_INVALID, "truncated is decisive invalid");
    OK("truncated record handled without reading past length");
    return 0;
}
static int v08(void) {
    begin("v08 valid record in unaligned storage");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_make_unaligned(&f.s, 0, 0);
    fx_stats(&f, 1);
    fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_UNALIGNED_RECORD), "unaligned reported");
    CHECK(!has_finding(&r, C30E_V_FK_TRUNCATED_RECORD), "record is genuinely valid");
    CHECK(!has_finding(&r, C30E_V_FK_FAMILY_PAYLOAD_TRUNCATED), "payload intact");
    OK("valid unaligned record decoded through aligned local copy");
    return 0;
}

/* ---- v09-v11: unsupported schema, family, size ------------------------------ */
static int v09(void) {
    begin("v09 unsupported event schema");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch_hdr(&f.s, 0, set_schema2);
    fx_stats(&f, 1);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_UNSUPPORTED, "status is UNSUPPORTED");
    CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_SCHEMA), "schema finding");
    OK("unsupported schema separated from evidence verdict");
    return 0;
}
static int v10(void) {
    begin("v10 unsupported event family");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch_hdr(&f.s, 0, set_family99);
    fx_stats(&f, 1);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_UNSUPPORTED, "status UNSUPPORTED");
    CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_FAMILY), "family finding");
    OK("unsupported family rejected");
    return 0;
}
static int v11(void) {
    begin("v11 unsupported event size");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch_hdr(&f.s, 0, set_sizebig);
    fx_stats(&f, 1);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_UNSUPPORTED, "status UNSUPPORTED");
    CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_SIZE), "size finding");
    OK("oversized event rejected");
    return 0;
}

/* ---- v12/v13: order violation vs unknown order ------------------------------ */
static int v12(void) {
    begin("v12 sequence ordering violation");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 5, 50, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 51, C30E_EV_TASK, 0);
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_ORDER_VIOLATION), "order violation reported");
    CHECK(!has_finding(&r, C30E_V_FK_AMBIGUOUS_WRAP), "not wrap when wrap excluded by evidence");
    CHECK(r.classification == C30E_V_INVALID, "decisive invalid");
    OK("backward step with no-wrap evidence is an order violation");
    return 0;
}
static int v13(void) {
    begin("v13 unknown publication order");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 11, C30E_EV_TASK, 0);
    f.pv.order_guaranteed = 0;
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_ORDER_INDETERMINATE), "order indeterminate reported");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate overall");
    CHECK(r.completeness_established == 0, "no completeness without order guarantee");
    OK("unknown publication order stays indeterminate");
    return 0;
}

/* ---- v14: missing and duplicate expectations ------------------------------- */
static int v14(void) {
    begin("v14 expected missing and duplicate expectations");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 11, C30E_EV_TASK, 0);
    fx_stats(&f, 2);
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 99, 999); fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_MISSING), "missing reported");
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_EXPECTATION), "duplicate expectation reported");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE, "known missing -> incomplete");
    OK("missing and duplicate expectations handled separately");
    return 0;
}

/* ---- v15/v16: capacity loss without gap; abandonment with gaps ------------- */
static int v15(void) {
    begin("v15 capacity loss without sequence gap");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 11, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 12, C30E_EV_TASK, 0);
    fx_stats(&f, 3);
    f.st.attempted = 4; f.st.dropped_capacity = 1; f.st.drop_epoch = 1;
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 11); fx_exp(&f, 1, 3, 12);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!has_finding(&r, C30E_V_FK_SEQUENCE_GAP), "no invented gap");
    CHECK(has_finding(&r, C30E_V_FK_DECLARED_LOSS), "declared loss reported");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE, "known loss -> incomplete");
    OK("capacity loss without gap is not fabricated into a gap");
    return 0;
}
static int v16(void) {
    begin("v16 abandonment-associated gap");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 12, C30E_EV_TASK, 0);
    fx_stats(&f, 2);
    f.st.attempted = 4; f.st.accepted = 4; f.st.committed = 2;
    f.st.abandoned = 2; f.st.drop_epoch = 0;
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 3, 12);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_SEQUENCE_GAP), "gap reported");
    CHECK(has_finding(&r, C30E_V_FK_DECLARED_LOSS), "abandonment loss reported");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE, "known loss -> incomplete");
    OK("gap and abandonment reported without exact loss mapping");
    return 0;
}

/* ---- v17/v18: wrap ambiguity and saturated epoch --------------------------- */
static int v17(void) {
    begin("v17 ambiguous sequence wrap");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 5, 50, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 51, C30E_EV_TASK, 0);
    f.p.wrap_policy = C30E_V_WRAP_UNKNOWN;
    f.pv.no_wrap_certified = 0;
    f.pv.aggregate_count_trusted = 0;
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_AMBIGUOUS_WRAP), "ambiguous wrap reported");
    CHECK(has_finding(&r, C30E_V_FK_WRAP_UNESTABLISHED), "wrap not established");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("backward step without no-wrap evidence is ambiguous");
    return 0;
}
static int v18(void) {
    begin("v18 saturated drop epoch");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch_hdr(&f.s, 0, set_sat_epoch);
    fx_stats(&f, 1);
    f.st.attempted = 2; f.st.dropped_capacity = 1; f.st.drop_epoch = 300;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_DROP_EPOCH_UNCERTAIN), "saturated epoch reported");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE, "known loss outranks epoch uncertainty");
    OK("saturated 8-bit epoch is not an exact loss count");
    return 0;
}

/* ---- v19-v21: snapshot/provenance availability and binding ------------------ */
static int v19(void) {
    begin("v19 missing accounting snapshot");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    c30e_v_input in = *fx_input(&f);
    in.stats = NULL; in.stats_length = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_MISSING), "missing snapshot reported");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("missing snapshot is explicit, not zero");
    return 0;
}
static int v20(void) {
    begin("v20 mismatched accounting run binding");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    memcpy(f.st_run, g_other, sizeof(f.st_run));
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_RUN_MISMATCH), "snapshot run mismatch reported");
    CHECK(r.classification == C30E_V_INVALID, "decisive invalid");
    OK("mismatched snapshot run binding rejected");
    return 0;
}
static int v21(void) {
    begin("v21 missing provenance");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    c30e_v_input in = *fx_input(&f);
    in.provenance = NULL; in.provenance_length = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING), "missing provenance reported");
    CHECK(has_finding(&r, C30E_V_FK_ORDER_INDETERMINATE), "order indeterminate without provenance");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("missing provenance leaves order and snapshot unqualified");
    return 0;
}

/* ---- v22/v23: resource exhaustion and diagnostic truncation ---------------- */
static int v22(void) {
    begin("v22 resource exhaustion");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    c30e_v_input in = *fx_input(&f);
    in.event_count = C30E_V_MAX_EVENTS + 1;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(&in, &r);
    CHECK(s == C30E_V_LIMIT, "LIMIT status");
    CHECK(r.classification == C30E_V_INDETERMINATE, "limit is non-complete");
    CHECK(has_finding(&r, C30E_V_FK_LIMIT_EXCEEDED), "limit finding");
    OK("excess records rejected before indexing");
    return 0;
}
static int v23(void) {
    begin("v23 diagnostic truncation");
    fixture f; fx_init(&f);
    for (int i = 0; i < 20; i++)
        ev_add(&f.s, 1, (uint32_t)(i + 1), (uint64_t)i, C30E_EV_TASK, 255);
    fx_stats(&f, 20);
    c30e_v_finding small[3];
    c30e_v_report r = mk_report();
    r.findings = small; r.findings_capacity = 3;
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.findings_truncated == 1, "truncation flagged");
    CHECK(r.findings_written == 3, "writes capped at capacity");
    CHECK(r.findings_total > 3, "total counts all findings");
    CHECK(r.classification != C30E_V_COMPLETE_FOR_PROFILE, "truncated never complete");
    OK("diagnostic truncation tracked without false completeness");
    return 0;
}

/* ---- v24: input immutability ------------------------------------------------ */
static int v24(void) {
    begin("v24 input immutability");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 2, 2, 20, C30E_EV_TASK, 0);
    fx_stats(&f, 2);
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 2, 2, 20);
    c30e_v_input in = *fx_input(&f);
    fixture fc; memcpy(&fc, &f, sizeof(fc));
    c30e_v_input in_copy; memcpy(&in_copy, &in, sizeof(in));
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(memcmp(&f.s, &fc.s, sizeof(fc.s)) == 0, "event buffers unchanged");
    CHECK(memcmp(&f.p, &fc.p, sizeof(fc.p)) == 0, "profile unchanged");
    CHECK(memcmp(&f.st, &fc.st, sizeof(fc.st)) == 0, "stats unchanged");
    CHECK(memcmp(&in, &in_copy, sizeof(in)) == 0, "input struct unchanged");
    OK("validation did not mutate any caller-owned input");
    return 0;
}

/* ---- v25: failure-result initialization ------------------------------------ */
static int v25(void) {
    begin("v25 failure-result initialization");
    {
        c30e_v_report r = mk_report();
        r.classification = C30E_V_COMPLETE_FOR_PROFILE;
        r.findings_total = 99; r.findings_written = 99; r.findings_truncated = 0;
        c30e_v_status s = c30e_v_validate(NULL, &r);
        CHECK(s == C30E_V_BAD_ARGUMENT, "NULL input -> BAD_ARGUMENT");
        CHECK(r.classification == C30E_V_INDETERMINATE, "reset to indeterminate");
        CHECK(r.findings_total == 0 && r.findings_written == 0, "totals reset");
        CHECK(r.completeness_established == 0, "no inherited completeness");
    }
    {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        fx_stats(&f, 1);
        c30e_v_input in = *fx_input(&f);
        in.contract_version = 99;
        c30e_v_report r = mk_report();
        c30e_v_status s = c30e_v_validate(&in, &r);
        CHECK(s == C30E_V_BAD_ARGUMENT, "bad version -> BAD_ARGUMENT");
        CHECK(r.classification == C30E_V_INDETERMINATE, "bad version indeterminate");
    }
    {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        fx_stats(&f, 1);
        c30e_v_report r = mk_report();
        r.findings = NULL; r.findings_capacity = 0;
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(r.findings_total > 0, "findings still counted without a buffer");
        CHECK(r.findings_written == 0, "nothing written with no buffer");
        CHECK(r.findings_truncated == 1, "truncated without a buffer");
        CHECK(r.classification != C30E_V_COMPLETE_FOR_PROFILE, "not complete");
    }
    OK("all failure paths leave initialized, non-complete results");
    return 0;
}

/* ---- v26: false-completeness prevention ------------------------------------ */
static int v26(void) {
    begin("v26 false-completeness prevention");
    {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 10);
        /* ACCOUNTING_NONE skips the mandatory conservation evaluator; it
         * cannot qualify conservation or aggregate implemented dimensions. */
        f.p.required_dimensions |= C30E_V_DIM_CONSERVATION;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_DIMENSION_NOT_IMPLEMENTED),
              "no unimplemented-dim finding for implemented dimensions");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) != 0,
              "skipped conservation remains unqualified under NONE policy");
        CHECK((r.dimensions_evaluated & C30E_V_DIM_CONSERVATION) == 0,
              "skipped conservation is not reported as evaluated");
        CHECK(r.dimensions_interrupted == 0,
              "skipped conservation is distinct from interrupted evaluation");
        CHECK(r.implemented_dimensions_valid == 0,
              "unqualified mandatory conservation prevents aggregate validity");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_IDENTITY) == 0 &&
                  (r.unqualified_dimensions & C30E_V_DIM_SEQUENCE) == 0,
              "qualified sibling dimensions remain independently qualified");
        CHECK(r.dimensions_evaluated ==
                  (C30E_V_IMPLEMENTED_DIMENSIONS & ~C30E_V_DIM_CONSERVATION),
              "only the policy-skipped conservation dimension is unevaluated");
        CHECK(r.completeness_established == 0 &&
                  !has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
              "no completeness without mandatory conservation and reconciliation");
        CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    }
    {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 10);
        f.pv.expectations_independent = 0;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_EXPECTED_PROVENANCE_WEAK), "weak expectation provenance reported");
        CHECK(r.completeness_established == 0, "no completeness from weak expectations");
    }
    {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 10);
        f.pv.snapshot_kind = C30E_V_SNAPSHOT_LIVE;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_LIVE), "live snapshot reported");
        CHECK(r.completeness_established == 0, "no completeness from live snapshot");
    }
    OK("false completeness blocked for skipped conservation, weak provenance and live snapshot");
    return 0;
}

/* ---- F01 regressions v27-v29 ---------------------------------------------- */
static int v27(void) {
    begin("v27 identical duplicate, first record unaligned");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_make_unaligned(&f.s, 0, 0);
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_UNALIGNED_RECORD), "first unaligned reported");
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_KEY), "duplicate still detected");
    CHECK(!has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "aligned compare finds no conflict");
    OK("unaligned first duplicate compared through aligned copies");
    return 0;
}
static int v28(void) {
    begin("v28 conflicting duplicate, second record unaligned");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_patch_task_work(&f.s, 1, 777);
    ev_make_unaligned(&f.s, 1, 1);
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_UNALIGNED_RECORD), "second unaligned reported");
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_KEY), "duplicate reported");
    CHECK(has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "payload conflict reported");
    OK("unaligned second duplicate conflict detected safely");
    return 0;
}
static int v29(void) {
    begin("v29 conflicting duplicate, both records unaligned");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_patch_task_work(&f.s, 0, 111);
    ev_patch_task_work(&f.s, 1, 222);
    ev_make_unaligned(&f.s, 0, 0);
    ev_make_unaligned(&f.s, 1, 1);
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_KEY), "duplicate reported");
    CHECK(has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "conflict reported");
    OK("both-unaligned duplicates compared through aligned copies");
    return 0;
}

/* ---- F02 regressions v30-v35 ---------------------------------------------- */
static int v30(void) {
    begin("v30 family outside schema enumeration despite caller mask");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch_hdr(&f.s, 0, set_family77);
    f.p.supported_family_mask = 0xFFFFFFFFu;
    fx_stats(&f, 1);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_UNSUPPORTED, "status UNSUPPORTED");
    CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_FAMILY), "enumerated family enforced");
    OK("caller mask cannot admit a family outside the schema enumeration");
    return 0;
}
static int v31(void) {
    begin("v31 truncated mandatory family payload");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch_hdr(&f.s, 0, set_sizeheader);
    f.s.views[0].length = sizeof(c30e_cctv_event_header);
    fx_stats(&f, 1);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_FAMILY_PAYLOAD_TRUNCATED), "family payload truncation reported");
    CHECK(r.classification == C30E_V_INVALID, "decisive invalid");
    OK("truncated family payload rejected");
    return 0;
}
static int v32(void) {
    begin("v32 task payload conflict with identical header");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_patch_task_work(&f.s, 1, 4242);
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "task payload conflict");
    OK("task family payload compared field-wise");
    return 0;
}
static int v33(void) {
    begin("v33 dependency payload conflict with identical header");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 7, 55, C30E_EV_EDGE, 0);
    ev_add(&f.s, 1, 7, 55, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 1, 999);
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "edge payload conflict");
    OK("dependency family payload compared field-wise");
    return 0;
}
static int v34(void) {
    begin("v34 GPU payload conflict with identical header");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 7, 55, C30E_EV_GPU, 0);
    ev_add(&f.s, 1, 7, 55, C30E_EV_GPU, 0);
    ev_patch_gpu_cmd(&f.s, 1, 8888);
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "GPU payload conflict");
    OK("GPU family payload compared field-wise without padding");
    return 0;
}
static int v35(void) {
    begin("v35 positive structurally complete edge/GPU payloads");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 0, 9, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 1, 10, C30E_EV_EDGE, 0);
    ev_add(&f.s, 1, 2, 11, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 11, C30E_EV_GPU, 0);
    fx_stats(&f, 4);
    fx_exp(&f, 1, 0, 9); fx_exp(&f, 1, 1, 10);
    fx_exp(&f, 1, 2, 11); fx_exp(&f, 1, 3, 11);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_PARTIAL;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_PARTIAL;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (size_t i = 0; i < r.findings_total; i++) {
        (void)i;
    }
    CHECK(!has_finding(&r, C30E_V_FK_FAMILY_PAYLOAD_TRUNCATED), "payloads complete");
    CHECK(!r.implemented_dimensions_valid &&
          (r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
          "partial relationship coverage is evaluated but not qualified");
    CHECK(r.completeness_established == 0, "no overall completeness");
    OK("positive fixture uses structurally valid family payloads");
    return 0;
}

/* ---- F03 regressions v36-v38 ---------------------------------------------- */
static int v36(void) {
    begin("v36 cumulative footage exceeds recorder capacity");
    fixture f; fx_init(&f);
    /* Keep the original obligation: cumulative records (20) exceed the
     * declared aggregate recorder capacity (4). */
    f.m.ring_capacity = 2;
    f.m.registry_slots = 2;
    f.m.buffer_capacity_events = 4;
    f.m.buffer_capacity_bytes = 4 * C30E_CCTV_MAX_EVENT_SIZE + 256;
    for (uint32_t pid = 0; pid < 2; pid++)
        for (uint32_t seq = 1; seq <= 10; seq++)
            ev_add(&f.s, pid, seq, 100 + pid * 10 + seq, C30E_EV_TASK, 0);
    fx_stats(&f, 20);
    fx_account_authority(&f);
    for (uint32_t pid = 0; pid < 2; pid++)
        for (uint32_t seq = 1; seq <= 10; seq++)
            fx_exp(&f, pid, seq, 100 + pid * 10 + seq);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(!has_finding(&r, C30E_V_FK_CAPACITY_EXCEEDED), "recorder capacity not cumulative limit");
    CHECK(r.implemented_dimensions_valid && !r.completeness_established,
          "implemented checks pass without overall completeness");
    OK("cumulative evidence is bounded by validator limits, not recorder capacity");
    return 0;
}
static int v37(void) {
    begin("v37 malformed manifest ring capacity");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    f.m.ring_capacity = 7; /* not a power of two */
    fx_stats(&f, 1);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_MALFORMED_INPUT), "manifest bound finding");
    CHECK(r.classification == C30E_V_INVALID, "decisive invalid");
    OK("manifest bounds validated independently of cumulative evidence");
    return 0;
}
static int v38(void) {
    begin("v38 producer identity beyond declared registry");
    fixture f; fx_init(&f);
    ev_add(&f.s, 9, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_MALFORMED_INPUT), "producer identity finding");
    CHECK(has_finding(&r, C30E_V_FK_REGISTRATION_EVIDENCE_ABSENT), "registration not fabricated");
    CHECK(r.classification == C30E_V_INVALID, "decisive invalid");
    OK("producer bound checked without inventing registration evidence");
    return 0;
}

/* ---- F04 regressions v39-v43 ---------------------------------------------- */
static int v39(void) {
    begin("v39 wrap boundary aggregate equals UINT32_MAX+1");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    f.pv.no_wrap_certified = 0;
    fx_stats(&f, 1);
    f.st.attempted = (uint64_t)UINT32_MAX + 1u;
    f.st.accepted = f.st.attempted;
    f.st.committed = f.st.attempted;
    f.st.collected = f.st.attempted;
    fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!has_finding(&r, C30E_V_FK_WRAP_UNESTABLISHED), "boundary establishes no wrap");
    CHECK(r.classification == C30E_V_INDETERMINATE && !r.completeness_established,
          "billions collected cannot establish trace completeness");
    OK("trusted aggregate at sequence-range boundary is a conservative upper bound");
    return 0;
}
static int v40(void) {
    begin("v40 aggregate above range does not prove wrap");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    f.pv.no_wrap_certified = 0;
    fx_stats(&f, 1);
    f.st.attempted = (uint64_t)UINT32_MAX + 2u;
    f.st.accepted = f.st.attempted;
    f.st.committed = f.st.attempted;
    f.st.collected = f.st.attempted;
    fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_WRAP_UNESTABLISHED), "wrap remains uncertain");
    CHECK(!has_finding(&r, C30E_V_FK_ORDER_VIOLATION), "no conclusive wrap claim");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("aggregate above range does not prove individual wrap");
    return 0;
}
static int v41(void) {
    begin("v41 independent nonwrapping assertion above aggregate range");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    f.pv.no_wrap_certified = 1;
    f.pv.aggregate_count_trusted = 1;
    fx_stats(&f, 1);
    f.st.attempted = (uint64_t)UINT32_MAX + 2u;
    f.st.accepted = f.st.attempted;
    f.st.committed = f.st.attempted;
    f.st.collected = f.st.attempted;
    fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!has_finding(&r, C30E_V_FK_WRAP_DECLARATION_CONFLICT), "no invented contradiction");
    CHECK(!has_finding(&r, C30E_V_FK_WRAP_UNESTABLISHED), "assertion retained");
    CHECK(r.completeness_established == 0, "no overall completeness");
    OK("large aggregate does not contradict per-producer assertion");
    return 0;
}
static int v42(void) {
    begin("v42 missing wrap evidence");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    f.pv.no_wrap_certified = 0;
    f.pv.aggregate_count_trusted = 0;
    fx_stats(&f, 1);
    fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_WRAP_UNESTABLISHED), "wrap uncertainty retained");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("missing evidence retains wrap uncertainty");
    return 0;
}
static int v43(void) {
    begin("v43 repeated identity under unresolved wrap");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 7, 55, C30E_EV_TASK, 0);
    f.p.wrap_policy = C30E_V_WRAP_UNKNOWN;
    f.pv.no_wrap_certified = 0;
    f.pv.aggregate_count_trusted = 0;
    fx_stats(&f, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_WRAP_AMBIGUOUS), "ambiguous duplicate reported");
    CHECK(!has_finding(&r, C30E_V_FK_DUPLICATE_KEY), "not conclusive duplicate publication");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("unresolved wrap prevents conclusive duplicate classification");
    return 0;
}

/* ---- F05 regressions v44-v48 ---------------------------------------------- */
static int v44(void) {
    begin("v44 loss aggregation overflow");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    f.st.dropped_capacity = UINT64_MAX;
    f.st.dropped_retired = 1;
    fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_LOSS_AGGREGATE_OVERFLOW), "checked overflow reported");
    CHECK(r.classification == C30E_V_INVALID, "decisive invalid");
    OK("loss counters use checked arithmetic");
    return 0;
}
static int v45(void) {
    begin("v45 nonsaturated nonzero drop epoch");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    {
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[0], sizeof(h));
        h.drop_epoch = 7;
        memcpy(f.s.data[0], &h, sizeof(h));
    }
    fx_stats(&f, 1);
    f.st.drop_epoch = 7;
    fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_DROP_EPOCH_EVIDENCE), "epoch is loss-related evidence");
    CHECK(!has_finding(&r, C30E_V_FK_DROP_EPOCH_UNCERTAIN), "not saturated uncertainty");
    CHECK(r.classification == C30E_V_INDETERMINATE && !r.completeness_established,
          "unknown loss category prevents qualification");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_LOSS) && !r.implemented_dimensions_valid,
          "loss dimension unqualified");
    OK("nonsaturated epoch reported without fabricating exact loss");
    return 0;
}
static int v46(void) {
    begin("v46 missing snapshot binding vs run mismatch");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    c30e_v_input in = *fx_input(&f);
    in.stats_run_id = NULL; in.stats_run_id_length = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_BINDING_MISSING), "missing binding distinct");
    CHECK(!has_finding(&r, C30E_V_FK_SNAPSHOT_RUN_MISMATCH), "not a demonstrated mismatch");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("missing binding and run mismatch are distinct findings");
    return 0;
}
static int v47(void) {
    begin("v47 malformed provenance flags");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    f.pv.order_guaranteed = 2;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_MALFORMED_PROVENANCE), "malformed flag reported");
    CHECK(r.classification == C30E_V_INVALID, "decisive invalid");
    f.pv.order_guaranteed = 1;
    f.pv.task_existence_independent = 2;
    c30e_v_report tr = mk_report();
    (void)c30e_v_validate(fx_input(&f), &tr);
    CHECK(has_finding(&tr, C30E_V_FK_MALFORMED_PROVENANCE) &&
          tr.classification == C30E_V_INVALID,
          "task-coverage provenance flag is range checked");
    OK("malformed provenance flags rejected");
    return 0;
}
static int v48(void) {
    begin("v48 unsupported snapshot kind");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    f.pv.snapshot_kind = 99;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_UNSUPPORTED, "status UNSUPPORTED");
    CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_SNAPSHOT_KIND), "snapshot kind finding");
    OK("unsupported snapshot kind rejected");
    return 0;
}

/* ---- F06 regressions v49-v51 ---------------------------------------------- */
static int v49(void) {
    begin("v49 disabled mandatory requirements cannot create completeness");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    f.p.require_expectations = 0;
    f.p.require_snapshot = 0;
    fx_stats(&f, 1);
    c30e_v_input in = *fx_input(&f);
    in.stats = NULL; in.stats_length = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_MISSING_COVERAGE), "absent expectations still reported");
    CHECK(r.completeness_established == 0, "no completeness by disabling flags");
    CHECK(r.classification != C30E_V_COMPLETE_FOR_PROFILE, "not complete");
    OK("mandatory evidence is not gated by caller requirement flags");
    return 0;
}
static int v50(void) {
    begin("v50 explicitly declared independent empty expectation set");
    fixture f; fx_init(&f);
    fx_stats(&f, 0);
    fx_account_authority(&f);
    f.pv.empty_expectations_declared = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!has_finding(&r, C30E_V_FK_MISSING_COVERAGE), "explicit empty set is declared");
    CHECK(r.completeness_established == 0, "overall completeness unevaluated");
    CHECK(r.implemented_dimensions_valid, "empty set passes implemented checks");
    OK("declared independent empty set differs from absent expectations");
    return 0;
}
static int v51(void) {
    begin("v51 unqualified dimensions preserved");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1); fx_exp(&f, 1, 1, 10);
    f.p.required_dimensions |= C30E_V_DIM_CLOCK;
    /* CLOCK is implemented in v5: qualify it only with a supported domain. */
    ev_patch_clock_domain(&f.s, 0, 77);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN), "unsupported clock domain reported");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0, "clock remains unqualified");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) == 0,
          "explicit independently declared empty relationship sets still qualify independently");
    CHECK(r.implemented_dimensions_valid == 0, "an unqualified implemented clock dimension invalidates the aggregate");
    CHECK(r.classification == C30E_V_INDETERMINATE, "overall not complete");
    OK("implemented validation is separated from overall trace completeness");
    return 0;
}

/* ---- Boundedness regression v52 -------------------------------------------- */
static int v52(void) {
    begin("v52 bounded probing under high load");
    fixture f; fx_init(&f);
    f.m.ring_capacity = 64;
    f.m.registry_slots = 16;
    f.m.buffer_capacity_events = 1024; /* 16 slots * 64 per ring */
    for (uint32_t pid = 0; pid < 8; pid++)
        for (uint32_t seq = 1; seq <= 32; seq++)
            ev_add(&f.s, pid, seq, pid * 100 + seq, C30E_EV_TASK, 0);
    fx_stats(&f, 256);
    fx_account_authority(&f);
    for (uint32_t pid = 0; pid < 8; pid++)
        for (uint32_t seq = 1; seq <= 32; seq++)
            fx_exp(&f, pid, seq, pid * 100 + seq);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!has_finding(&r, C30E_V_FK_PROBE_BUDGET_EXHAUSTED), "no probe exhaustion");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_MISSING), "all identities found");
    CHECK(r.implemented_dimensions_valid && !r.completeness_established,
          "implemented checks pass without completeness");
    OK("bounded linear probing stays correct at high table load");
    return 0;
}

static int v53(void) {
    begin("v53 declared empty expectations with actual event");
    fixture f; fx_init(&f);
    f.pv.empty_expectations_declared = 1;
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0); fx_stats(&f, 1);
    c30e_v_report r = mk_report();
    CHECK(c30e_v_validate(fx_input(&f), &r) == C30E_V_OK, "status OK");
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_UNEXPECTED), "unexpected event");
    CHECK(!has_finding(&r, C30E_V_FK_MISSING_COVERAGE), "set is known");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE && !r.completeness_established,
          "nonempty actual contradicts empty set");
    OK("known empty set checks unexpected events"); return 0;
}
static int v54(void) {
    begin("v54 contradictory empty declaration");
    fixture f; fx_init(&f);
    f.pv.empty_expectations_declared = 1;
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0); fx_stats(&f, 1);
    fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_EMPTY_EXPECTATIONS_CONFLICT), "conflict");
    CHECK(!r.implemented_dimensions_valid && !r.completeness_established, "not qualified");
    OK("conflicting declarations rejected"); return 0;
}
static int v55(void) {
    begin("v55 aggregate capacity and configured budget");
    fixture f; fx_init(&f);
    f.m.ring_capacity = 65536; f.m.registry_slots = 2;
    f.m.buffer_capacity_events = 131072;
    f.m.buffer_capacity_bytes = 131072ULL * C30E_CCTV_MAX_EVENT_SIZE + 512;
    f.m.byte_budget = 2ULL * C30E_CCTV_DEFAULT_BYTE_BUDGET;
    f.pv.empty_expectations_declared = 1;
    fx_account_authority(&f);
    c30e_v_report r = mk_report();
    CHECK(c30e_v_validate(fx_input(&f), &r) == C30E_V_OK, "status OK");
    CHECK(!has_finding(&r, C30E_V_FK_MALFORMED_INPUT), "large valid aggregate");
    CHECK(r.implemented_dimensions_valid, "implemented checks valid");
    OK("aggregate and configurable budget accepted"); return 0;
}
static int v56(void) {
    begin("v56 inconsistent manifest relationships");
    fixture f; fx_init(&f); f.pv.empty_expectations_declared = 1;
    c30e_v_report r = mk_report();
    f.m.buffer_capacity_events++;
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_MALFORMED_INPUT), "aggregate mismatch");
    fx_init(&f); f.pv.empty_expectations_declared = 1;
    f.m.byte_budget = f.m.buffer_capacity_bytes - 1;
    r = mk_report(); (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_MALFORMED_INPUT), "budget mismatch");
    fx_init(&f); f.pv.empty_expectations_declared = 1;
    f.m.buffer_capacity_bytes = f.m.buffer_capacity_events * 512 - 1;
    r = mk_report(); (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_MALFORMED_INPUT), "event store lower bound");
    OK("manifest relationships checked"); return 0;
}
static uint64_t fixture_mix(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
static int v57(void) {
    begin("v57 deterministic lookup probe exhaustion");
    fixture f; fx_init(&f);
    uint32_t found = 0, absent = 0;
    /* 64 actual events yield a 128-slot table. All hash to slot 0; the
       65th colliding key is looked up as an expectation, not inserted. */
    for (uint32_t seq = 0; seq < 1000000 && found < 65; ++seq) {
        if ((fixture_mix((1ULL << 32) | seq) & 127) == 0) {
            if (found < 64) ev_add(&f.s, 1, seq, seq, C30E_EV_TASK, 0);
            else absent = seq;
            ++found;
        }
    }
    CHECK(found == 65, "constructed collisions");
    fx_stats(&f, 64); fx_exp(&f, 1, absent, absent);
    c30e_v_report r = mk_report();
    CHECK(c30e_v_validate(fx_input(&f), &r) == C30E_V_LIMIT, "LIMIT");
    CHECK(has_finding(&r, C30E_V_FK_PROBE_BUDGET_EXHAUSTED), "budget finding");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_MISSING), "unknown is not missing");
    CHECK(!r.completeness_established && !r.implemented_dimensions_valid, "not qualified");
    CHECK(r.dimensions_evaluated == 0 &&
          r.dimensions_interrupted == C30E_V_IMPLEMENTED_DIMENSIONS, "interrupted checks");
    CHECK(r.unqualified_dimensions == C30E_V_ALL_DEFINED_DIMENSIONS, "defined masks only");
    /* Repeat to exercise cleanup and independent initialization after failure. */
    r = mk_report();
    CHECK(c30e_v_validate(fx_input(&f), &r) == C30E_V_LIMIT, "repeat after cleanup");
    OK("bounded lookup fails closed and frees scratch"); return 0;
}
static int v58(void) {
    begin("v58 isolated event and snapshot epochs");
    fixture f; fx_init(&f);
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 7); fx_stats(&f, 1); fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report(); (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.classification == C30E_V_INDETERMINATE &&
          (r.unqualified_dimensions & C30E_V_DIM_LOSS), "event epoch qualifies loss");
    fx_init(&f); ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1); f.st.drop_epoch = 7; fx_exp(&f, 1, 1, 10);
    r = mk_report(); (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.classification == C30E_V_INDETERMINATE &&
          (r.unqualified_dimensions & C30E_V_DIM_LOSS), "snapshot epoch qualifies loss");
    CHECK(!has_finding(&r, C30E_V_FK_DECLARED_LOSS), "category not invented");
    OK("either epoch independently prevents loss qualification"); return 0;
}
static int v59(void) {
    begin("v59 unknown dimension and truncated diagnostics");
    fixture f; fx_init(&f); f.p.required_dimensions |= 1u << 31;
    c30e_v_report r = mk_report();
    CHECK(c30e_v_validate(fx_input(&f), &r) == C30E_V_BAD_ARGUMENT, "unknown dimension rejected");
    CHECK(!(r.unqualified_dimensions & ~C30E_V_ALL_DEFINED_DIMENSIONS), "defined mask");
    fx_init(&f); f.pv.empty_expectations_declared = 1;
    r = mk_report(); r.findings_capacity = 0;
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.findings_truncated && !r.implemented_dimensions_valid &&
          !r.completeness_established, "truncation fails closed");
    OK("dimension masks and truncated diagnostics fail closed"); return 0;
}

/* ================================================================
 * E2.2c — Relationship Graph Validator focused fixtures (v60+)
 * ================================================================ */

/* ---- v60: valid nested containment and independent roots ------------------- */
static int v60(void) {
    begin("v60 valid nested containment and independent roots");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Root tasks (parent_task_id = 0) */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 200, C30E_EV_TASK, 0);
    /* Nested children of 100 */
    ev_add(&f.s, 1, 3, 101, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 4, 102, C30E_EV_TASK, 0);
    /* Nested child of 101 */
    ev_add(&f.s, 1, 5, 103, C30E_EV_TASK, 0);
    /* Set parent_task_id via header for containment relationships */
    { c30e_cctv_event_header h; memcpy(&h, f.s.data[2], sizeof(h)); h.parent_task_id = 100; memcpy(f.s.data[2], &h, sizeof(h)); }
    { c30e_cctv_event_header h; memcpy(&h, f.s.data[3], sizeof(h)); h.parent_task_id = 100; memcpy(f.s.data[3], &h, sizeof(h)); }
    { c30e_cctv_event_header h; memcpy(&h, f.s.data[4], sizeof(h)); h.parent_task_id = 101; memcpy(f.s.data[4], &h, sizeof(h)); }
    c30e_v_expected_parent parents[3];
    fx_parent_expect(&parents[0], 101, 100);
    fx_parent_expect(&parents[1], 102, 100);
    fx_parent_expect(&parents[2], 103, 101);
    fx_stats(&f, 5);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 200);
    fx_exp(&f, 1, 3, 101); fx_exp(&f, 1, 4, 102); fx_exp(&f, 1, 5, 103);
    c30e_v_input *in = fx_input(&f);
    in->expected_parents = parents;
    in->expected_parent_count = 3;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(r.classification != C30E_V_INVALID, "not invalid");
    CHECK(!has_finding(&r, C30E_V_FK_PARENT_MISSING), "no missing parent");
    CHECK(!has_finding(&r, C30E_V_FK_PARENT_CONFLICT), "no parent conflict");
    CHECK(!has_finding(&r, C30E_V_FK_CONTAINMENT_CYCLE), "no containment cycle");
    CHECK(!has_finding(&r, C30E_V_FK_PARENT_COVERAGE_MISSING), "no parent coverage missing");
    CHECK(!has_finding(&r, C30E_V_FK_DEPENDENCY_COVERAGE_MISSING), "no dependency coverage missing");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING) &&
          !has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED),
          "all complete parent expectations match");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) == 0,
          "nested containment and independent roots qualify");
    OK("valid nested containment and independent roots pass"); return 0;
}

/* ---- v61: valid dependency DAG and disconnected nodes -------------------- */
static int v61(void) {
    begin("v61 valid dependency DAG and disconnected nodes");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
    /* Chain: 10 -> 20 -> 30 */
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 30, C30E_EV_TASK, 0);
    /* Disconnected node 40 */
    ev_add(&f.s, 1, 4, 40, C30E_EV_TASK, 0);
    /* Edges: 10->20 (DATA), 20->30 (STATE) */
    ev_add(&f.s, 1, 5, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 4, 10); /* edge at idx 4: 10->20 */
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[4], sizeof(e));
        e.successor_task_id = 20;
        memcpy(f.s.data[4], &e, sizeof(e));
    }
    ev_add(&f.s, 1, 6, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 5, 20); /* edge at idx 5: 20->30 */
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[5], sizeof(e));
        e.successor_task_id = 30;
        e.edge_type = C30E_EDGE_STATE;
        memcpy(f.s.data[5], &e, sizeof(e));
    }
    c30e_v_expected_dependency deps[2];
    fx_dependency_expect(&deps[0], 10, 20, C30E_EDGE_DATA,
                         C30E_V_EDGE_EVIDENCE_OBSERVED);
    fx_dependency_expect(&deps[1], 20, 30, C30E_EDGE_STATE,
                         C30E_V_EDGE_EVIDENCE_OBSERVED);
    fx_stats(&f, 6);
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 20); fx_exp(&f, 1, 3, 30);
    fx_exp(&f, 1, 4, 40); fx_exp(&f, 1, 5, 0); fx_exp(&f, 1, 6, 0);
    c30e_v_input *in = fx_input(&f);
    in->expected_dependencies = deps;
    in->expected_dependency_count = 2;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(!has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_MISSING), "no missing endpoint");
    CHECK(!has_finding(&r, C30E_V_FK_EDGE_CYCLE), "no dependency cycle");
    CHECK(!has_finding(&r, C30E_V_FK_DEPENDENCY_COVERAGE_MISSING), "no dependency coverage missing");
    CHECK(!has_finding(&r, C30E_V_FK_PARENT_COVERAGE_MISSING), "no parent coverage missing (EMPTY)");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING) &&
          !has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED),
          "complete dependency expectations match");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) == 0,
          "complete DAG and disconnected node qualify");
    OK("valid dependency DAG and disconnected nodes pass"); return 0;
}

/* ---- v62: repeated task lifecycle observations --------------------------- */
static int v62(void) {
    begin("v62 repeated task lifecycle observations");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    /* Same task_id observed multiple times (valid repeated lifecycle) */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);  /* BEGIN */
    ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);  /* END (same task_id) */
    ev_add(&f.s, 1, 3, 200, C30E_EV_TASK, 0);  /* different task */
    fx_stats(&f, 3);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100); fx_exp(&f, 1, 3, 200);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK - repeated observations allowed");
    CHECK(!has_finding(&r, C30E_V_FK_DUPLICATE_KEY), "no duplicate key finding");
    CHECK(!has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "no conflict - identical headers");
    OK("repeated task lifecycle observations pass"); return 0;
}

/* ---- v63: conflicting context bindings ----------------------------------- */
static int v63(void) {
    begin("v63 conflicting context bindings");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    /* A second producer observes the same logical task. */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 2, 1, 100, C30E_EV_TASK, 0);  /* different producer */
    fx_stats(&f, 2);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 2, 1, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification != C30E_V_INVALID,
          "producer change alone is not a task conflict");
    CHECK(!has_finding(&r, C30E_V_FK_TASK_CONTEXT_CONFLICT),
          "producer is not a contextual binding");
    OK("multiple producers may observe one logical task"); return 0;
}

/* ---- v64: explicit root (parent_task_id = 0) ----------------------------- */
static int v64(void) {
    begin("v64 explicit root declared");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.parent_absence_mode = C30E_V_PARENT_EXTERNAL_ROOTS;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    uint64_t roots[] = {100};
    fx_stats(&f, 1);
    fx_exp(&f, 1, 1, 100);
    c30e_v_input *in = fx_input(&f);
    in->root_task_ids = roots;
    in->root_task_count = 1;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(!has_finding(&r, C30E_V_FK_PARENT_MISSING), "root not missing");
    CHECK(!has_finding(&r, C30E_V_FK_PARENT_ABSENCE_UNRESOLVED), "root resolved");
    CHECK(!has_finding(&r, C30E_V_FK_EXTERNAL_ROOT_NOT_DECLARED),
          "declared external root is accepted");
    {
        fixture contradiction; fx_init(&contradiction);
        contradiction.p.parent_absence_mode = C30E_V_PARENT_EXTERNAL_ROOTS;
        contradiction.p.parent_coverage = C30E_V_REL_COVERAGE_PARTIAL;
        contradiction.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
        ev_add(&contradiction.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_add(&contradiction.s, 1, 2, 200, C30E_EV_TASK, 0);
        c30e_cctv_event_header child;
        memcpy(&child, contradiction.s.data[0], sizeof(child));
        child.parent_task_id = 200;
        memcpy(contradiction.s.data[0], &child, sizeof(child));
        uint64_t conflicting_roots[] = {100, 200};
        fx_stats(&contradiction, 2);
        fx_exp(&contradiction, 1, 1, 100);
        fx_exp(&contradiction, 1, 2, 200);
        c30e_v_input *ci = fx_input(&contradiction);
        ci->root_task_ids = conflicting_roots;
        ci->root_task_count = 2;
        c30e_v_report cr = mk_report();
        (void)c30e_v_validate(ci, &cr);
        CHECK(has_finding(&cr, C30E_V_FK_ROOT_PARENT_CONFLICT),
              "root declaration conflicts with a nonzero parent assignment");
    }
    OK("explicit root handled correctly"); return 0;
}

/* ---- v65: absent parent (parent not in task set) ------------------------- */
static int v65(void) {
    begin("v65 absent parent");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    /* Child task 100 claims parent 50, but 50 not in task set */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    /* Manually patch the header to have parent_task_id = 50 */
    {
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[0], sizeof(h));
        h.parent_task_id = 50;
        memcpy(f.s.data[0], &h, sizeof(h));
    }
    fx_stats(&f, 1);
    fx_exp(&f, 1, 1, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "absent parent -> INVALID");
    CHECK(has_finding(&r, C30E_V_FK_PARENT_MISSING), "missing parent reported");
    OK("absent parent detected"); return 0;
}

/* ---- v66: unresolved parent (parent in different scope) ------------------ */
static int v66(void) {
    begin("v66 unresolved parent in different scope");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_PARTIAL;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.parent_absence_mode = C30E_V_PARENT_ZERO_UNRESOLVED;
    f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
    /* Task 100 has parent 50, but parent not in events (unavailable) */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    {
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[0], sizeof(h));
        h.parent_task_id = 50;
        memcpy(f.s.data[0], &h, sizeof(h));
    }
    fx_stats(&f, 1);
    fx_exp(&f, 1, 1, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification != C30E_V_INVALID,
          "partial parent evidence is unresolved, not decisive");
    CHECK(has_finding(&r, C30E_V_FK_PARENT_MISSING), "missing parent reported");
    OK("unresolved parent handled with PARTIAL coverage"); return 0;
}

/* ---- v67: conflicting parents -------------------------------------------- */
static int v67(void) {
    begin("v67 conflicting parents");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    /* Two task events for same task_id with different parents */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    {
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[0], sizeof(h));
        h.parent_task_id = 50;
        memcpy(f.s.data[0], &h, sizeof(h));
    }
    ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);
    {
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[1], sizeof(h));
        h.parent_task_id = 60;
        memcpy(f.s.data[1], &h, sizeof(h));
    }
    fx_stats(&f, 2);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "conflicting parents -> INVALID");
    CHECK(has_finding(&r, C30E_V_FK_PARENT_CONFLICT), "parent conflict reported");
    OK("conflicting parents detected"); return 0;
}

/* ---- v68: self-parenting ------------------------------------------------- */
static int v68(void) {
    begin("v68 self-parenting");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    /* Task is its own parent */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    {
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[0], sizeof(h));
        h.parent_task_id = 100;
        memcpy(f.s.data[0], &h, sizeof(h));
    }
    fx_stats(&f, 1);
    fx_exp(&f, 1, 1, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "self-parenting -> INVALID");
    CHECK(has_finding(&r, C30E_V_FK_PARENT_SELF), "self-parent reported");
    OK("self-parenting detected"); return 0;
}

/* ---- v69: containment cycle ---------------------------------------------- */
static int v69(void) {
    begin("v69 containment cycle");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    /* Cycle: 100 -> parent 200, 200 -> parent 100 */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    {
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[0], sizeof(h));
        h.parent_task_id = 200;
        memcpy(f.s.data[0], &h, sizeof(h));
    }
    ev_add(&f.s, 1, 2, 200, C30E_EV_TASK, 0);
    {
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[1], sizeof(h));
        h.parent_task_id = 100;
        memcpy(f.s.data[1], &h, sizeof(h));
    }
    fx_stats(&f, 2);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 200);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "containment cycle -> INVALID");
    CHECK(has_finding(&r, C30E_V_FK_CONTAINMENT_CYCLE), "containment cycle reported");
    OK("containment cycle detected"); return 0;
}

/* ---- v70: missing dependency endpoint ------------------------------------ */
static int v70(void) {
    begin("v70 missing dependency endpoint");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Edge references task 99 which doesn't exist */
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 2, 99); /* predecessor 99 missing */
    fx_stats(&f, 3);
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 20);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "missing endpoint -> INVALID");
    CHECK(has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_MISSING), "missing endpoint reported");
    OK("missing dependency endpoint detected"); return 0;
}

/* ---- v71: ambiguous dependency endpoint ---------------------------------- */
static int v71(void) {
    begin("v71 ambiguous dependency endpoint");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Edge with both endpoints zero (ambiguous) */
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 1, 0); /* zero predecessor */
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[1], sizeof(e));
        e.successor_task_id = 0; /* zero successor too -> ambiguous */
        memcpy(f.s.data[1], &e, sizeof(e));
    }
    fx_stats(&f, 2);
    fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification != C30E_V_INVALID,
          "fully ambiguous zero endpoints are not a decisive missing-task proof");
    CHECK(has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS), "ambiguous endpoint reported");
    OK("ambiguous dependency endpoint detected"); return 0;
}

/* ---- v72: self-link in dependency ---------------------------------------- */
static int v72(void) {
    begin("v72 self-link in dependency");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Edge from task to itself */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 1, 100); /* self-link */
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[1], sizeof(e));
        e.successor_task_id = 100;
        memcpy(f.s.data[1], &e, sizeof(e));
    }
    fx_stats(&f, 2);
    fx_exp(&f, 1, 1, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "self-link -> INVALID");
    CHECK(has_finding(&r, C30E_V_FK_EDGE_SELF_LINK), "self-link reported");
    OK("self-link detected"); return 0;
}

/* ---- v73: dependency conflict -------------------------------------------- */
static int v73(void) {
    begin("v73 distinct dependency types between same endpoints");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Two edges with same predecessor/successor but different types */
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 2, 10); /* 10->20 DATA */
    ev_patch_edge_succ(&f.s, 2, 20);
    ev_add(&f.s, 1, 4, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 3, 10);
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[3], sizeof(e));
        e.successor_task_id = 20;
        e.edge_type = C30E_EDGE_STATE; /* different type */
        memcpy(f.s.data[3], &e, sizeof(e));
    }
    c30e_v_expected_dependency deps[2];
    fx_dependency_expect(&deps[0], 10, 20, C30E_EDGE_DATA,
                         C30E_V_EDGE_EVIDENCE_OBSERVED);
    fx_dependency_expect(&deps[1], 10, 20, C30E_EDGE_STATE,
                         C30E_V_EDGE_EVIDENCE_OBSERVED);
    fx_stats(&f, 4);
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 20);
    fx_exp(&f, 1, 3, 0); fx_exp(&f, 1, 4, 0);
    c30e_v_input *in = fx_input(&f);
    in->expected_dependencies = deps;
    in->expected_dependency_count = 2;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK && r.classification != C30E_V_INVALID,
          "different relation types are independent edges");
    CHECK(!has_finding(&r, C30E_V_FK_EDGE_CONFLICT),
          "different types are not contradictory");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING) &&
          !has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED),
          "both typed expectations match");
    OK("multiple dependency types remain distinct"); return 0;
}

/* ---- v74: repeated edge observation -------------------------------------- */
static int v74(void) {
    begin("v74 repeated edge observation");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Same edge observed multiple times (valid) */
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 2, 10); /* 10->20 */
    ev_add(&f.s, 1, 4, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 3, 10); /* repeated 10->20 */
    ev_patch_edge_succ(&f.s, 3, 20);
    ev_patch_edge_succ(&f.s, 2, 20);
    c30e_v_expected_dependency dep;
    fx_dependency_expect(&dep, 10, 20, C30E_EDGE_DATA,
                         C30E_V_EDGE_EVIDENCE_OBSERVED);
    fx_stats(&f, 4);
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 20);
    fx_exp(&f, 1, 3, 0); fx_exp(&f, 1, 4, 0);
    c30e_v_input *in = fx_input(&f);
    in->expected_dependencies = &dep;
    in->expected_dependency_count = 1;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK, "repeated edge OK");
    CHECK(has_finding(&r, C30E_V_FK_EDGE_REPEATED),
          "same typed edge observation is retained as a repeat");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING) &&
          !has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED),
          "complete edge expectation matches");
    OK("repeated edge observation allowed"); return 0;
}

/* ---- v75: dependency cycle ----------------------------------------------- */
static int v75(void) {
    begin("v75 dependency cycle");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Cycle: 10->20, 20->30, 30->10 */
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 30, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 4, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 3, 10); /* 10->20 */
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[3], sizeof(e));
        e.successor_task_id = 20;
        memcpy(f.s.data[3], &e, sizeof(e));
    }
    ev_add(&f.s, 1, 5, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 4, 20); /* 20->30 */
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[4], sizeof(e));
        e.successor_task_id = 30;
        memcpy(f.s.data[4], &e, sizeof(e));
    }
    ev_add(&f.s, 1, 6, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 5, 30); /* 30->10 (cycle) */
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[5], sizeof(e));
        e.successor_task_id = 10;
        memcpy(f.s.data[5], &e, sizeof(e));
    }
    fx_stats(&f, 6);
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 20); fx_exp(&f, 1, 3, 30);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "dependency cycle -> INVALID");
    CHECK(has_finding(&r, C30E_V_FK_EDGE_CYCLE), "dependency cycle reported");
    OK("dependency cycle detected"); return 0;
}

/* ---- v76: observed vs inferred vs unavailable evidence ------------------- */
static int v76(void) {
    begin("v76 observed inferred and unavailable edge grades");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_PARTIAL;
    /* One edge of each recorder evidence grade. */
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 30, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 4, 40, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 5, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 4, 10); ev_patch_edge_succ(&f.s, 4, 20);
    ev_add(&f.s, 1, 6, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 5, 20); ev_patch_edge_succ(&f.s, 5, 30);
    ev_patch_hdr(&f.s, 5, set_grade_inferred);
    ev_patch_edge_observed(&f.s, 5, 0);
    ev_add(&f.s, 1, 7, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 6, 30); ev_patch_edge_succ(&f.s, 6, 40);
    ev_patch_hdr(&f.s, 6, set_grade_unavailable);
    ev_patch_edge_observed(&f.s, 6, 0);
    c30e_v_expected_dependency deps[3];
    fx_dependency_expect(&deps[0], 10, 20, C30E_EDGE_DATA,
                         C30E_V_EDGE_EVIDENCE_OBSERVED);
    fx_dependency_expect(&deps[1], 20, 30, C30E_EDGE_DATA,
                         C30E_V_EDGE_EVIDENCE_INFERRED);
    fx_dependency_expect(&deps[2], 30, 40, C30E_EDGE_DATA,
                         C30E_V_EDGE_EVIDENCE_UNAVAILABLE);
    for (uint32_t i = 1; i <= 4; i++) fx_exp(&f, 1, i, i * 10);
    fx_exp(&f, 1, 5, 0); fx_exp(&f, 1, 6, 0); fx_exp(&f, 1, 7, 0);
    fx_stats(&f, 7);
    c30e_v_input *in = fx_input(&f);
    in->expected_dependencies = deps;
    in->expected_dependency_count = 3;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK, "three-grade edge evidence accepted");
    CHECK(!has_finding(&r, C30E_V_FK_EDGE_EVIDENCE_CONFLICT),
          "grade and observed byte agree");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING),
          "partial coverage still checks supplied evidence expectations");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
          "partial coverage remains unqualified");
    OK("observed, inferred, and unavailable evidence remain distinct"); return 0;
}

/* ---- v77: valid cross-scope relationships -------------------------------- */
static int v77(void) {
    begin("v77 valid cross-scope relationships (PERMITTED)");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
    /* Edge between tasks from different producers (different scopes) */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 2, 1, 200, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 2, 100); /* producer 1 -> producer 2 */
    ev_patch_edge_succ(&f.s, 2, 200);
    c30e_v_expected_dependency dep;
    fx_dependency_expect(&dep, 100, 200, C30E_EDGE_DATA,
                         C30E_V_EDGE_EVIDENCE_OBSERVED);
    fx_stats(&f, 3);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 2, 1, 200);
    fx_exp(&f, 1, 2, 0);
    c30e_v_input *in = fx_input(&f);
    in->expected_dependencies = &dep;
    in->expected_dependency_count = 1;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK, "cross-scope PERMITTED OK");
    CHECK(!has_finding(&r, C30E_V_FK_CROSS_SCOPE_FORBIDDEN), "cross-scope allowed");
    {
        fixture same; fx_init(&same);
        same.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
        same.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
        same.p.cross_scope_policy = C30E_V_CROSS_SCOPE_SAME_CONTEXT;
        ev_add(&same.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_add(&same.s, 2, 1, 200, C30E_EV_TASK, 0);
        ev_add(&same.s, 1, 2, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&same.s, 2, 100);
        ev_patch_edge_succ(&same.s, 2, 200);
        c30e_v_expected_dependency expected;
        fx_dependency_expect(&expected, 100, 200, C30E_EDGE_DATA,
                             C30E_V_EDGE_EVIDENCE_OBSERVED);
        fx_stats(&same, 3);
        fx_exp(&same, 1, 1, 100); fx_exp(&same, 2, 1, 200);
        fx_exp(&same, 1, 2, 0);
        c30e_v_input *same_in = fx_input(&same);
        same_in->expected_dependencies = &expected;
        same_in->expected_dependency_count = 1;
        c30e_v_report same_report = mk_report();
        (void)c30e_v_validate(same_in, &same_report);
        CHECK(!has_finding(&same_report, C30E_V_FK_CROSS_SCOPE_FORBIDDEN) &&
              !has_finding(&same_report,
                           C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING) &&
              (same_report.unqualified_dimensions &
               C30E_V_DIM_RELATIONSHIP) == 0,
              "SAME_CONTEXT accepts an edge in the shared request/forward scope");
    }
    OK("valid cross-scope relationships pass"); return 0;
}

/* ---- v78: forbidden cross-scope relationships ---------------------------- */
static int v78(void) {
    begin("v78 forbidden cross-scope relationships (FORBIDDEN)");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    /* Edge between tasks from different producers (FORBIDDEN) */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 2, 1, 200, C30E_EV_TASK, 0);
    ev_patch_context(&f.s, 1, 1, 7);
    ev_add(&f.s, 1, 2, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 2, 100); /* producer 1 -> producer 2 */
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[2], sizeof(e));
        e.successor_task_id = 200;
        memcpy(f.s.data[2], &e, sizeof(e));
    }
    fx_stats(&f, 3);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 2, 1, 200);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "cross-scope FORBIDDEN -> INVALID");
    CHECK(has_finding(&r, C30E_V_FK_CROSS_SCOPE_FORBIDDEN), "cross-scope forbidden reported");
    {
        fixture parent; fx_init(&parent);
        parent.p.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
        parent.p.parent_coverage = C30E_V_REL_COVERAGE_PARTIAL;
        parent.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
        parent.p.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
        ev_add(&parent.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_add(&parent.s, 2, 1, 200, C30E_EV_TASK, 0);
        ev_patch_context(&parent.s, 1, 1, 7);
        c30e_cctv_event_header child;
        memcpy(&child, parent.s.data[0], sizeof(child));
        child.parent_task_id = 200;
        memcpy(parent.s.data[0], &child, sizeof(child));
        fx_stats(&parent, 2);
        fx_exp(&parent, 1, 1, 100); fx_exp(&parent, 2, 1, 200);
        c30e_v_report parent_report = mk_report();
        (void)c30e_v_validate(fx_input(&parent), &parent_report);
        CHECK(has_finding(&parent_report, C30E_V_FK_CROSS_SCOPE_FORBIDDEN),
              "FORBIDDEN scope policy also applies to containment");
    }
    OK("forbidden cross-scope relationships detected"); return 0;
}

/* ---- v79: empty vs unknown coverage -------------------------------------- */
static int v79(void) {
    begin("v79 empty vs unknown coverage");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_UNKNOWN;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_UNKNOWN;
    /* With UNKNOWN coverage, no RELATIONSHIP_COVERAGE_MISSING for missing edges */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    fx_exp(&f, 1, 1, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "UNKNOWN coverage OK");
    CHECK(has_finding(&r, C30E_V_FK_PARENT_COVERAGE_MISSING),
          "UNKNOWN parent coverage is explicitly unqualified");
    CHECK(has_finding(&r, C30E_V_FK_DEPENDENCY_COVERAGE_MISSING),
          "UNKNOWN dependency coverage is explicitly unqualified");
    /* Now test EMPTY coverage with no edges */
    fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    fx_stats(&f, 1);
    fx_exp(&f, 1, 1, 100);
    r = mk_report();
    s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "EMPTY coverage OK");
    CHECK(!has_finding(&r, C30E_V_FK_PARENT_COVERAGE_MISSING), "EMPTY parent no coverage missing");
    CHECK(!has_finding(&r, C30E_V_FK_DEPENDENCY_COVERAGE_MISSING), "EMPTY dependency no coverage missing");
    OK("empty vs unknown coverage distinguished"); return 0;
}

/* ---- v80: missing independently expected relationships ------------------- */
static int v80(void) {
    begin("v80 missing independently expected relationships");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Expected parent relationship that doesn't exist in events */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 200, C30E_EV_TASK, 0);
    fx_stats(&f, 2);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 200);
    /* Add expected parent: 200 is parent of 100, but events don't show this */
    f.nex = 0;
    c30e_v_expected_parent ep;
    fx_parent_expect(&ep, 100, 200);
    /* Note: the validator uses expected_parents from input */
    c30e_v_input *in = fx_input(&f);
    in->expected_parents = &ep;
    in->expected_parent_count = 1;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INDETERMINATE, "missing expected relationship -> INDETERMINATE");
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING), "expected relationship missing reported");
    OK("missing independently expected relationships detected"); return 0;
}

/* ---- v81: rejected input records not establishing task nodes ------------- */
static int v81(void) {
    begin("v81 rejected input records not establishing task nodes");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.task_existence_family_mask = (1u << (C30E_EV_TASK - 1)); /* only TASK establishes existence */
    /* EDGE event with task_id that doesn't have a TASK event */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 1, 999); /* predecessor 999 only in EDGE, no TASK event */
    fx_stats(&f, 2);
    fx_exp(&f, 1, 1, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "edge referencing non-task -> INVALID");
    CHECK(has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_MISSING), "missing endpoint for non-task");
    OK("rejected input records don't establish task nodes"); return 0;
}

/* ---- v82: deep graphs, resource limits, bounded failure ------------------ */
static int v82(void) {
    begin("v82 deep graphs, resource limits, bounded failure");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Create a deep chain of 100 tasks (within 65536 limit) */
    const int N = 100;
    c30e_v_expected_parent epar[100];
    c30e_v_expected_dependency edep[99];
    for (int i = 0; i < N; i++) {
        ev_add(&f.s, 1, i + 1, 1000 + i, C30E_EV_TASK, 0);
        if (i > 0) {
            /* Set parent to previous task via header */
            c30e_cctv_event_header h;
            memcpy(&h, f.s.data[i], sizeof(h));
            h.parent_task_id = 1000 + i - 1;
            memcpy(f.s.data[i], &h, sizeof(h));
            fx_parent_expect(&epar[i-1], 1000 + i, 1000 + i - 1);
        }
        fx_exp(&f, 1, i + 1, 1000 + i);
    }
    /* Add edges forming a chain */
    for (int i = 1; i < N; i++) {
        ev_add(&f.s, 1, N + i, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, N + i - 1, 1000 + i - 1);
        ev_patch_edge_succ(&f.s, N + i - 1, 1000 + i);
        fx_exp(&f, 1, N + i, 0);
        fx_dependency_expect(&edep[i-1], 1000 + i - 1, 1000 + i,
                             C30E_EDGE_DATA,
                             C30E_V_EDGE_EVIDENCE_OBSERVED);
    }
    c30e_v_input *in = fx_input(&f);
    in->expected_parents = epar;
    in->expected_parent_count = N - 1;
    in->expected_dependencies = edep;
    in->expected_dependency_count = N - 1;
    fx_stats(&f, 2 * N - 1);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INDETERMINATE, "deep graph within limits OK");
    CHECK(r.completeness_established == 0, "overall trace completeness unqualified");
    CHECK(!has_finding(&r, C30E_V_FK_LIMIT_EXCEEDED), "no limit exceeded");
    CHECK(!has_finding(&r, C30E_V_FK_CONTAINMENT_CYCLE), "no cycle in chain");
    CHECK(!has_finding(&r, C30E_V_FK_EDGE_CYCLE), "no cycle in chain");
    OK("deep graphs within resource limits pass"); return 0;
}

/* ---- v83: diagnostic truncation under high findings ---------------------- */
static int v83(void) {
    begin("v83 diagnostic truncation under high findings");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    /* Create many missing parents to generate many findings */
    const int N = 100;
    for (int i = 0; i < N; i++) {
        ev_add(&f.s, 1, i + 1, 2000 + i, C30E_EV_TASK, 0);
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[i], sizeof(h));
        h.parent_task_id = 3000 + i; /* parents don't exist */
        memcpy(f.s.data[i], &h, sizeof(h));
        fx_exp(&f, 1, i + 1, 2000 + i);
    }
    fx_stats(&f, N);
    c30e_v_report r = mk_report();
    r.findings_capacity = 50; /* limit capacity to force truncation */
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK && r.classification == C30E_V_INVALID, "many missing parents -> INVALID");
    CHECK(r.findings_truncated, "findings truncated at capacity");
    CHECK(r.findings_written == 50, "exactly capacity findings retained");
    OK("diagnostic truncation bounded and reported"); return 0;
}

static int v84(void) {
    begin("v84 containment is invariant under producer order");
    const uint64_t tasks[3] = { 100, 101, 102 };
    const uint64_t parents[3] = { 0, 100, 101 };
    const size_t permutations[3][3] = {
        { 0, 1, 2 }, { 2, 1, 0 }, { 1, 0, 2 }
    };
    for (size_t permutation = 0; permutation < 3; permutation++) {
        fixture f; fx_init(&f);
        f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
        f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
        c30e_v_expected_parent expected[2];
        fx_parent_expect(&expected[0], 101, 100);
        fx_parent_expect(&expected[1], 102, 101);
        fx_stats(&f, 3);
        for (size_t position = 0; position < 3; position++) {
            size_t logical = permutations[permutation][position];
            uint32_t producer = (uint32_t)(1 + (position % 2));
            uint32_t sequence = (uint32_t)(1 + (position / 2));
            ev_add(&f.s, producer, sequence, tasks[logical], C30E_EV_TASK, 0);
            c30e_cctv_event_header h;
            memcpy(&h, f.s.data[position], sizeof(h));
            h.parent_task_id = parents[logical];
            memcpy(f.s.data[position], &h, sizeof(h));
            fx_exp(&f, producer, sequence, tasks[logical]);
        }
        c30e_v_input *in = fx_input(&f);
        in->expected_parents = expected;
        in->expected_parent_count = 2;
        c30e_v_report r = mk_report();
        CHECK(c30e_v_validate(in, &r) == C30E_V_OK,
              "permutation validates");
        CHECK(!has_finding(&r, C30E_V_FK_CONTAINMENT_CYCLE) &&
              !has_finding(&r, C30E_V_FK_PARENT_MISSING) &&
              !has_finding(&r, C30E_V_FK_PARENT_CONFLICT) &&
              !has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING) &&
              !has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED),
              "hierarchy is invariant and expectations match");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) == 0,
              "complete independent relationship dimension qualifies");
    }
    OK("parent-first, child-first, and shuffled hierarchies agree"); return 0;
}

static int v85(void) {
    begin("v85 rejected and conflicting identities do not define graph nodes");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_UNKNOWN;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_PARTIAL;
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 1, 20, C30E_EV_TASK, 0); /* conflicting duplicate key */
    ev_add(&f.s, 1, 2, 30, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 3, 99, C30E_EV_TASK, 0);
    ev_patch_hdr(&f.s, 3, set_schema2); /* rejected record */
    ev_add(&f.s, 1, 4, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 4, 10); ev_patch_edge_succ(&f.s, 4, 30);
    ev_add(&f.s, 1, 5, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 5, 20); ev_patch_edge_succ(&f.s, 5, 30);
    ev_add(&f.s, 1, 6, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 6, 99); ev_patch_edge_succ(&f.s, 6, 30);
    f.pv.expectations_independent = 0;
    fx_stats(&f, 7);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD),
          "conflicting event identity retained as diagnostic");
    CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_SCHEMA),
          "rejected schema record remains diagnostic evidence");
    CHECK(count_findings(&r, C30E_V_FK_EDGE_ENDPOINT_MISSING) == 3,
          "none of the rejected task records establishes an endpoint");
    {
        fixture ambiguous; fx_init(&ambiguous);
        ambiguous.p.wrap_policy = C30E_V_WRAP_UNKNOWN;
        ambiguous.pv.no_wrap_certified = 0;
        ambiguous.pv.aggregate_count_trusted = 0;
        ev_add(&ambiguous.s, 1, 1, 40, C30E_EV_TASK, 0);
        ev_add(&ambiguous.s, 1, 1, 40, C30E_EV_TASK, 0);
        ev_add(&ambiguous.s, 1, 2, 50, C30E_EV_TASK, 0);
        ev_add(&ambiguous.s, 1, 3, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&ambiguous.s, 3, 40);
        ev_patch_edge_succ(&ambiguous.s, 3, 50);
        fx_stats(&ambiguous, 4);
        c30e_v_report ar = mk_report();
        (void)c30e_v_validate(fx_input(&ambiguous), &ar);
        CHECK(has_finding(&ar, C30E_V_FK_DUPLICATE_WRAP_AMBIGUOUS) &&
              has_finding(&ar, C30E_V_FK_EDGE_ENDPOINT_MISSING),
              "ambiguous wrapped identity is diagnostic-only, not a task node");
    }
    OK("only identities surviving the complete validation pass enter the graph");
    return 0;
}

static int v86(void) {
    begin("v86 task-state and lifecycle-mask safety");
    const uint8_t invalid_states[] = { 0, 12, 255 };
    for (size_t i = 0; i < sizeof(invalid_states); i++) {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_task_state(&f.s, 0, invalid_states[i]);
        fx_stats(&f, 1);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_TASK_STATE_INVALID),
              "zero and out-of-range task states rejected safely");
    }
    {
        fixture f; fx_init(&f);
        f.p.task_required_lifecycle_mask = 1u << 11;
        c30e_v_report r = mk_report();
        CHECK(c30e_v_validate(fx_input(&f), &r) == C30E_V_BAD_ARGUMENT,
              "unsupported lifecycle-mask bit rejected");
        CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_PROFILE),
              "bad lifecycle mask diagnosis");
        fx_init(&f);
        f.p.task_existence_family_mask |= 1u << (C30E_EV_EDGE - 1);
        r = mk_report();
        CHECK(c30e_v_validate(fx_input(&f), &r) == C30E_V_BAD_ARGUMENT,
              "profile cannot broaden TASK-only existence");
    }
    {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_hdr(&f.s, 0, set_grade_unavailable);
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[0], sizeof(h));
        h.observation_grade = 0;
        memcpy(f.s.data[0], &h, sizeof(h));
        ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 3, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 2, 10);
        ev_patch_edge_succ(&f.s, 2, 20);
        fx_stats(&f, 3);
        fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 20);
        fx_exp(&f, 1, 3, 0);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_MALFORMED_INPUT),
              "unsupported task evidence grade is rejected before graph admission");
        CHECK(has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_MISSING),
              "rejected task evidence does not establish a task node");
    }
    {
        fixture f; fx_init(&f);
        f.p.task_required_lifecycle_mask = 1u << (C30E_TASK_BEGIN - 1);
        f.p.parent_coverage = C30E_V_REL_COVERAGE_PARTIAL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);
        ev_patch_task_state(&f.s, 1, C30E_TASK_END);
        c30e_cctv_event_header h;
        memcpy(&h, f.s.data[1], sizeof(h));
        h.parent_task_id = 200;
        memcpy(f.s.data[1], &h, sizeof(h));
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_PARENT_CONFLICT),
              "lifecycle filter does not erase contradictory parent evidence");
        CHECK(has_finding(&r, C30E_V_FK_TASK_LIFECYCLE_COVERAGE_MISSING) == 0,
              "required BEGIN state was observed");
    }
    OK("lifecycle state validation is bounded and independent of task existence");
    return 0;
}

static int v87(void) {
    begin("v87 uncertain cycles, unavailable edges, and ambiguous definitions");
    {
        fixture f; fx_init(&f);
        f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
        f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 3, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 2, 10); ev_patch_edge_succ(&f.s, 2, 20);
        ev_add(&f.s, 1, 4, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 3, 20); ev_patch_edge_succ(&f.s, 3, 10);
        ev_patch_hdr(&f.s, 3, set_grade_inferred);
        ev_patch_edge_observed(&f.s, 3, 0);
        c30e_v_expected_dependency deps[2];
        fx_dependency_expect(&deps[0], 10, 20, C30E_EDGE_DATA,
                             C30E_V_EDGE_EVIDENCE_OBSERVED);
        fx_dependency_expect(&deps[1], 20, 10, C30E_EDGE_DATA,
                             C30E_V_EDGE_EVIDENCE_INFERRED);
        fx_stats(&f, 4);
        for (uint32_t i = 1; i <= 4; i++) fx_exp(&f, 1, i, i <= 2 ? i * 10 : 0);
        c30e_v_input *in = fx_input(&f);
        in->expected_dependencies = deps; in->expected_dependency_count = 2;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(in, &r);
        int uncertain_cycle = 0;
        for (size_t i = 0; i < r.findings_written; i++)
            if (r.findings[i].kind == C30E_V_FK_EDGE_CYCLE &&
                r.findings[i].severity == C30E_V_SEV_WARNING &&
                r.findings[i].basis == C30E_V_BASIS_INFERENCE)
                uncertain_cycle = 1;
        CHECK(uncertain_cycle && r.classification != C30E_V_INVALID,
              "cycle involving inferred edge stays uncertain");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
              "inferred cycle cannot qualify the relationship dimension");
    }
    {
        fixture f; fx_init(&f);
        f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
        f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 3, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 2, 10); ev_patch_edge_succ(&f.s, 2, 20);
        ev_patch_hdr(&f.s, 2, set_grade_unavailable);
        ev_patch_edge_observed(&f.s, 2, 0);
        ev_add(&f.s, 1, 4, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 3, 20); ev_patch_edge_succ(&f.s, 3, 10);
        ev_patch_hdr(&f.s, 3, set_grade_unavailable);
        ev_patch_edge_observed(&f.s, 3, 0);
        c30e_v_expected_dependency deps[2];
        fx_dependency_expect(&deps[0], 10, 20, C30E_EDGE_DATA,
                             C30E_V_EDGE_EVIDENCE_UNAVAILABLE);
        fx_dependency_expect(&deps[1], 20, 10, C30E_EDGE_DATA,
                             C30E_V_EDGE_EVIDENCE_UNAVAILABLE);
        fx_stats(&f, 4);
        for (uint32_t i = 1; i <= 4; i++) fx_exp(&f, 1, i, i <= 2 ? i * 10 : 0);
        c30e_v_input *in = fx_input(&f);
        in->expected_dependencies = deps; in->expected_dependency_count = 2;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(in, &r);
        CHECK(!has_finding(&r, C30E_V_FK_EDGE_CYCLE),
              "unavailable edges never establish a causal cycle");
        CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING),
              "unavailable evidence still matches its independent grade");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
              "matched unavailable evidence remains unresolved");
    }
    {
        fixture f; fx_init(&f);
        f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
        f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_SAME_CONTEXT;
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_context(&f.s, 0, 0, 0);
        ev_add(&f.s, 1, 2, 10, C30E_EV_TASK, 0);
        ev_patch_context(&f.s, 1, 1, 7);
        ev_add(&f.s, 1, 3, 20, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 4, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 3, 10); ev_patch_edge_succ(&f.s, 3, 20);
        c30e_v_expected_dependency dep;
        fx_dependency_expect(&dep, 10, 20, C30E_EDGE_DATA,
                             C30E_V_EDGE_EVIDENCE_OBSERVED);
        fx_stats(&f, 4);
        for (uint32_t i = 1; i <= 4; i++) fx_exp(&f, 1, i, i < 3 ? 10 : (i == 3 ? 20 : 0));
        c30e_v_input *in = fx_input(&f);
        in->expected_dependencies = &dep; in->expected_dependency_count = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(in, &r);
        CHECK(has_finding(&r, C30E_V_FK_TASK_CONTEXT_CONFLICT) &&
              has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS),
              "context bindings remain distinct from missing endpoints");
        CHECK(!has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_MISSING),
              "ambiguous definitions are not reported as absent");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
              "ambiguous endpoint context prevents relationship qualification");
    }
    OK("inferred cycles stay uncertain and unavailable edges stay non-causal");
    return 0;
}

static int v88(void) {
    begin("v88 bounded graph-table probe exhaustion");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    uint64_t ids[65];
    size_t found = 0;
    size_t bucket = fixture_task_bucket(1);
    for (uint64_t id = 1; id < 20000000 && found < 65; id++) {
        if (fixture_task_bucket(id) == bucket) ids[found++] = id;
    }
    CHECK(found == 65, "constructed 65 task keys in the graph hash bucket");
    for (uint32_t i = 0; i < 65; i++) {
        ev_add(&f.s, 1, i + 1, ids[i], C30E_EV_TASK, 0);
        fx_exp(&f, 1, i + 1, ids[i]);
    }
    fx_stats(&f, 65);
    c30e_v_report r = mk_report();
    CHECK(c30e_v_validate(fx_input(&f), &r) == C30E_V_LIMIT,
          "graph index exhaustion returns LIMIT");
    CHECK(has_finding(&r, C30E_V_FK_PROBE_BUDGET_EXHAUSTED) &&
          r.dimensions_interrupted == C30E_V_IMPLEMENTED_DIMENSIONS &&
          r.dimensions_evaluated == 0 &&
          !r.completeness_established,
          "probe exhaustion interrupts qualification");
    OK("graph task-index probe exhaustion fails closed"); return 0;
}

static int v89(void) {
    begin("v89 partial coverage checks supplied relationship expectations");
    fixture f; fx_init(&f);
    f.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_PARTIAL;
    f.pv.relationship_expectations_independent = 0;
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
    fx_stats(&f, 2); fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 20);
    c30e_v_expected_dependency dep;
    fx_dependency_expect(&dep, 10, 20, C30E_EDGE_DATA,
                         C30E_V_EDGE_EVIDENCE_OBSERVED);
    c30e_v_input *in = fx_input(&f);
    in->expected_dependencies = &dep; in->expected_dependency_count = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(in, &r);
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING),
          "partial expected edge is still evaluated");
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_PROVENANCE_WEAK),
          "relationship expectation provenance is explicit");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
          "partial/weak relationship evidence cannot qualify");
    CHECK(r.classification != C30E_V_INVALID,
          "missing expected relationship under partial coverage is not structural proof");
    {
        fixture empty; fx_init(&empty);
        empty.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
        empty.p.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
        empty.p.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
        ev_add(&empty.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_add(&empty.s, 1, 2, 20, C30E_EV_TASK, 0);
        ev_add(&empty.s, 1, 3, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&empty.s, 2, 10);
        ev_patch_edge_succ(&empty.s, 2, 20);
        fx_stats(&empty, 3);
        fx_exp(&empty, 1, 1, 10); fx_exp(&empty, 1, 2, 20);
        fx_exp(&empty, 1, 3, 0);
        c30e_v_report er = mk_report();
        (void)c30e_v_validate(fx_input(&empty), &er);
        CHECK(has_finding(&er, C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED),
              "declared-empty dependency coverage rejects observed dependencies");
        CHECK((er.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
              "unexpected relationships prevent qualification");
    }
    {
        fixture contradiction; fx_init(&contradiction);
        contradiction.p.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
        ev_add(&contradiction.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_add(&contradiction.s, 1, 2, 20, C30E_EV_TASK, 0);
        fx_stats(&contradiction, 2);
        fx_exp(&contradiction, 1, 1, 10);
        fx_exp(&contradiction, 1, 2, 20);
        c30e_v_expected_dependency expected;
        fx_dependency_expect(&expected, 10, 20, C30E_EDGE_DATA,
                             C30E_V_EDGE_EVIDENCE_OBSERVED);
        c30e_v_input *ci = fx_input(&contradiction);
        ci->expected_dependencies = &expected;
        ci->expected_dependency_count = 1;
        c30e_v_report cr = mk_report();
        (void)c30e_v_validate(ci, &cr);
        CHECK(has_finding(&cr,
                          C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED),
              "declared-empty coverage cannot contain an expected edge");
    }
    OK("partial expectations are checked without overclaiming completeness");
    return 0;
}

static int v90(void) {
    begin("v90 task evidence grades do not establish unavailable facts");
    {
        fixture f; fx_init(&f);
        f.p.parent_coverage = C30E_V_REL_COVERAGE_PARTIAL;
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_task_parent(&f.s, 0, 20);
        ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 3, 10, C30E_EV_TASK, 0);
        ev_patch_task_parent(&f.s, 2, 30);
        ev_patch_hdr(&f.s, 2, set_grade_unavailable);
        ev_add(&f.s, 1, 4, 30, C30E_EV_TASK, 0);
        c30e_v_expected_parent parent;
        fx_parent_expect(&parent, 10, 20);
        fx_stats(&f, 4);
        for (uint32_t i = 1; i <= 4; i++)
            fx_exp(&f, 1, i, i == 2 ? 20 : (i == 4 ? 30 : 10));
        c30e_v_input *in = fx_input(&f);
        in->expected_parents = &parent;
        in->expected_parent_count = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(in, &r);
        CHECK(!has_finding_with_severity(&r, C30E_V_FK_PARENT_CONFLICT,
                                        C30E_V_SEV_ERROR),
              "unavailable parent observation cannot contradict direct parent");
        CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING),
              "direct parent assignment remains the matched relationship");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0,
              "unavailable task evidence remains unqualified");
    }
    {
        fixture f; fx_init(&f);
        f.p.parent_coverage = C30E_V_REL_COVERAGE_PARTIAL;
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_task_parent(&f.s, 0, 20);
        ev_patch_hdr(&f.s, 0, set_grade_inferred);
        ev_add(&f.s, 1, 2, 10, C30E_EV_TASK, 0);
        ev_patch_task_parent(&f.s, 1, 30);
        ev_patch_hdr(&f.s, 1, set_grade_inferred);
        ev_add(&f.s, 1, 3, 10, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 4, 20, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 5, 30, C30E_EV_TASK, 0);
        fx_stats(&f, 5);
        for (uint32_t i = 1; i <= 5; i++)
            fx_exp(&f, 1, i, i <= 3 ? 10 : (i == 4 ? 20 : 30));
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_PARENT_CONFLICT,
                                        C30E_V_SEV_WARNING),
              "inferred conflicting parents are retained as uncertain");
        CHECK(!has_finding_with_severity(&r, C30E_V_FK_PARENT_CONFLICT,
                                         C30E_V_SEV_ERROR) &&
              r.classification != C30E_V_INVALID,
              "inferred parent disagreement is not a decisive contradiction");
    }
    {
        fixture f; fx_init(&f);
        f.p.task_required_lifecycle_mask =
            (1u << (C30E_TASK_BEGIN - 1u)) |
            (1u << (C30E_TASK_END - 1u));
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 2, 10, C30E_EV_TASK, 0);
        ev_patch_task_state(&f.s, 1, C30E_TASK_END);
        ev_patch_hdr(&f.s, 1, set_grade_unavailable);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 10);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_TASK_LIFECYCLE_COVERAGE_MISSING),
              "unavailable completion does not satisfy lifecycle coverage");
        CHECK(!r.implemented_dimensions_valid,
              "unavailable lifecycle evidence leaves qualification unresolved");
    }
    {
        fixture f; fx_init(&f);
        f.p.dependency_coverage = C30E_V_REL_COVERAGE_PARTIAL;
        f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_hdr(&f.s, 0, set_grade_unavailable);
        ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
        ev_patch_hdr(&f.s, 1, set_grade_unavailable);
        ev_add(&f.s, 1, 3, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 2, 10); ev_patch_edge_succ(&f.s, 2, 20);
        ev_add(&f.s, 1, 4, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 3, 20); ev_patch_edge_succ(&f.s, 3, 10);
        fx_stats(&f, 4);
        for (uint32_t i = 1; i <= 4; i++)
            fx_exp(&f, 1, i, i <= 2 ? i * 10 : 0);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_TASK_EXISTENCE_UNRESOLVED) &&
              has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS),
              "unavailable task definitions remain candidate endpoints only");
        CHECK(!has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_MISSING) &&
              !has_finding(&r, C30E_V_FK_EDGE_CYCLE) &&
              r.classification != C30E_V_INVALID,
              "unavailable task records cannot prove missing nodes or cycles");
    }
    OK("task existence, lifecycle, context, and parent evidence grades stay distinct");
    return 0;
}

static int v91(void) {
    begin("v91 unresolved endpoints cannot establish definitive cycles");
    {
        fixture f; fx_init(&f);
        f.p.dependency_coverage = C30E_V_REL_COVERAGE_PARTIAL;
        f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_context(&f.s, 0, 0, 0);
        ev_add(&f.s, 1, 2, 10, C30E_EV_TASK, 0);
        ev_patch_context(&f.s, 1, 1, 7);
        ev_add(&f.s, 1, 3, 20, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 4, 30, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 5, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 4, 10); ev_patch_edge_succ(&f.s, 4, 20);
        ev_add(&f.s, 1, 6, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 5, 20); ev_patch_edge_succ(&f.s, 5, 30);
        ev_add(&f.s, 1, 7, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 6, 30); ev_patch_edge_succ(&f.s, 6, 10);
        fx_stats(&f, 7);
        for (uint32_t i = 1; i <= 7; i++)
            fx_exp(&f, 1, i, i <= 4 ? 10 * (i <= 2 ? 1 : i - 1) : 0);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_TASK_CONTEXT_CONFLICT) &&
              has_finding(&r, C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS),
              "conflicting context definition marks cycle endpoints ambiguous");
        CHECK(!has_finding(&r, C30E_V_FK_EDGE_CYCLE) &&
              r.classification != C30E_V_INVALID,
              "ambiguous endpoint cycle is not definitive");
    }
    {
        fixture f; fx_init(&f);
        f.p.parent_coverage = C30E_V_REL_COVERAGE_PARTIAL;
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_task_parent(&f.s, 0, 20);
        ev_patch_context(&f.s, 0, 0, 0);
        ev_add(&f.s, 1, 2, 10, C30E_EV_TASK, 0);
        ev_patch_task_parent(&f.s, 1, 20);
        ev_patch_context(&f.s, 1, 1, 7);
        ev_add(&f.s, 1, 3, 20, C30E_EV_TASK, 0);
        ev_patch_task_parent(&f.s, 2, 10);
        fx_stats(&f, 3);
        fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 10); fx_exp(&f, 1, 3, 20);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_PARENT_AMBIGUOUS) &&
              !has_finding(&r, C30E_V_FK_CONTAINMENT_CYCLE),
              "ambiguous containment endpoint is excluded from definitive cycle");
        CHECK(r.classification != C30E_V_INVALID,
              "ambiguous parent definitions remain non-decisive");
    }
    {
        fixture f; fx_init(&f);
        f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
        f.pv.task_existence_independent = 0;
        f.p.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 3, 0, C30E_EV_EDGE, 0);
        ev_patch_edge_pred(&f.s, 2, 10); ev_patch_edge_succ(&f.s, 2, 99);
        fx_stats(&f, 3);
        fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 20); fx_exp(&f, 1, 3, 0);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_EDGE_ENDPOINT_MISSING,
                                        C30E_V_SEV_WARNING),
              "complete relationship coverage alone cannot prove a missing task");
        CHECK(r.classification != C30E_V_INVALID &&
              !r.implemented_dimensions_valid,
              "weak task-coverage provenance leaves evidence unqualified");
    }
    OK("only established task endpoints and relationships can prove graph cycles");
    return 0;
}

static int v92(void) {
    begin("v92 execution completion differs from evidence qualification");
    fixture f; fx_init(&f);
    f.p.task_coverage = C30E_V_REL_COVERAGE_PARTIAL;
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    fx_stats(&f, 1); fx_exp(&f, 1, 1, 10);
    c30e_v_report r = mk_report();
    CHECK(c30e_v_validate(fx_input(&f), &r) == C30E_V_OK,
          "validation checks execute");
    CHECK(r.dimensions_evaluated ==
              (C30E_V_IMPLEMENTED_DIMENSIONS & ~C30E_V_DIM_CONSERVATION) &&
          r.dimensions_interrupted == 0,
          "other checks completed; disabled accounting skipped conservation");
    CHECK(r.unqualified_dimensions & C30E_V_DIM_CONSERVATION,
          "skipped mandatory conservation is unqualified, not interrupted");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0 &&
          !r.implemented_dimensions_valid,
          "unqualified task coverage cannot produce valid qualification");
    {
        fixture contradiction; fx_init(&contradiction);
        contradiction.p.task_coverage = C30E_V_REL_COVERAGE_EMPTY;
        ev_add(&contradiction.s, 1, 1, 10, C30E_EV_TASK, 0);
        fx_stats(&contradiction, 1); fx_exp(&contradiction, 1, 1, 10);
        c30e_v_report cr = mk_report();
        (void)c30e_v_validate(fx_input(&contradiction), &cr);
        CHECK(has_finding_with_severity(
                  &cr, C30E_V_FK_TASK_COVERAGE_CONFLICT, C30E_V_SEV_ERROR) &&
              cr.classification == C30E_V_INVALID,
              "independently declared empty task set conflicts with direct task evidence");
    }
    OK("completed execution remains distinct from qualified evidence");
    return 0;
}

/* ---- E2.2d temporal evidence and clock fixtures (v93-v108) ------------------ */
static int v93(void) {
    begin("v93 valid same-clock intervals, zero and equal timestamps");
    fixture f; fx_init(&f);
    f.p.clock_scope = C30E_V_CLOCK_SCOPE_RUN;
    f.p.gpu_rule_mask = C30E_V_GPU_RULE_CPU_SCHEDULE_INTERVAL |
                        C30E_V_GPU_RULE_HOST_STAGE_ORDER |
                        C30E_V_GPU_RULE_EXEC_INTERVAL;
    f.pv.clock_scope_comparable = 1;
    f.pv.gpu_timing_origin_qualified = 1;
    f.pv.cpu_timing_origin_qualified = 1;
    f.pv.gpu_execution_origin_qualified = 1;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0); /* zero reservation */
    ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0); /* equal zero reservation */
    ev_add(&f.s, 1, 3, 100, C30E_EV_CPU, 0);
    ev_add(&f.s, 1, 4, 100, C30E_EV_GPU, 0);
    ev_set_gpu_identity(&f.s, 3, C30E_GPU_CONSUMED, 1, 100);
    ev_patch_timestamp(&f.s, 2, 100);
    ev_patch_timestamp(&f.s, 3, 200);
    ev_set_cpu_schedule(&f.s, 2, 100, 200);
    ev_set_gpu_times(&f.s, 3, 10, 20, 30, 40, 50, 60, 70, 1, 0);
    ev_set_timing_availability(&f.s, 2,
                               C30E_V_TIME_CPU_SCHEDULED_IN |
                               C30E_V_TIME_CPU_SCHEDULED_OUT);
    ev_set_timing_availability(&f.s, 3, C30E_V_TIME_ALL &
        (uint16_t)~(C30E_V_TIME_CPU_SCHEDULED_IN |
                    C30E_V_TIME_CPU_SCHEDULED_OUT));
    fx_stats(&f, 4);
    fx_account_authority(&f);
    for (size_t k = 0; k < 4; k++) fx_exp(&f, 1, (uint32_t)(k + 1), 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(!has_finding(&r, C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN), "supported domain");
    CHECK(!has_finding(&r, C30E_V_FK_CLOCK_SCOPE_UNPROVEN), "scope established");
    CHECK(!has_finding(&r, C30E_V_FK_INTERVAL_REVERSED), "no reversed interval");
    CHECK(has_finding(&r, C30E_V_FK_RESERVATION_TIME_NOT_OPERATION),
          "reservation time is explicitly not operation time");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0,
          "temporal dimension actually qualifies");
    CHECK(r.implemented_dimensions_valid == 1, "implemented dimensions valid");
    CHECK(r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS,
          "all implemented dimensions evaluated");
    CHECK(r.completeness_established == 0 &&
          r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "overall completeness and critical path remain unqualified");
    OK("valid same-clock intervals, zero and equal timestamps qualify CLOCK");
    return 0;
}

static int v94(void) {
    begin("v94 invalid flags, unsupported domains and unavailable timestamps");
    {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_validity(&f.s, 0, 2);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 10);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_TIMESTAMP_VALIDITY_INVALID,
                                       C30E_V_SEV_ERROR) &&
              r.classification == C30E_V_INVALID,
              "invalid validity byte is decisive");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "invalid validity unqualifies CLOCK");
    }
    {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_clock_domain(&f.s, 0, 77);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 10);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN) &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED),
              "unsupported domain is explicit and non-definitive");
        CHECK(r.classification != C30E_V_INVALID &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "unsupported domain unqualifies without a false contradiction");
    }
    {
        fixture f; fx_init(&f);
        ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
        ev_patch_clock_domain(&f.s, 0, (uint8_t)C30E_CLOCK_UNAVAILABLE);
        ev_patch_timestamp(&f.s, 0, 999);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 10);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_TIMESTAMP_UNAVAILABLE),
              "unavailable timestamp stays unavailable, not zero");
        CHECK(!has_finding(&r, C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "supported-but-unavailable domain is distinct from unsupported");
    }
    OK("invalid flags, unsupported domains and unavailable timestamps are distinct");
    return 0;
}

static int v95(void) {
    begin("v95 identical domain labels with unproven shared scope");
    fixture f; fx_init(&f);
    f.p.clock_scope = C30E_V_CLOCK_SCOPE_RUN; /* no comparable assertion */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_patch_timestamp(&f.s, 0, 900);
    ev_add(&f.s, 2, 1, 100, C30E_EV_TASK, 0);
    ev_patch_timestamp(&f.s, 1, 100);
    fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 2, 1, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(has_finding(&r, C30E_V_FK_CLOCK_SCOPE_UNPROVEN),
          "matching domain byte and run ID do not prove shared origin");
    CHECK(!has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT) &&
          !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED),
          "no definitive contradiction without comparable scope");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
          !r.implemented_dimensions_valid,
          "unproven scope unqualifies only the temporal dimension");
    OK("identical clock-domain labels with unproven shared scope stay incomparable");
    return 0;
}

static int v96(void) {
    begin("v96 cross-producer observations with established comparable scope");
    fixture f; fx_init(&f);
    f.p.clock_scope = C30E_V_CLOCK_SCOPE_RUN;
    f.pv.clock_scope_comparable = 1;
    f.pv.gpu_timing_origin_qualified = 1;
    f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_patch_timestamp(&f.s, 0, 900);
    ev_add(&f.s, 2, 1, 100, C30E_EV_TASK, 0);
    ev_patch_timestamp(&f.s, 1, 100);
    ev_add(&f.s, 2, 2, 100, C30E_EV_GPU, 0);
    ev_set_gpu_identity(&f.s, 2, C30E_GPU_CONSUMED, 1, 100);
    ev_patch_timestamp(&f.s, 2, 200);
    ev_set_gpu_times(&f.s, 2, 10, 20, 30, 40, 50, 60, 70, 1, 0);
    ev_set_timing_availability(&f.s, 2,
        C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT |
        C30E_V_TIME_GPU_HOST_SCHEDULED | C30E_V_TIME_GPU_HOST_COMPLETED |
        C30E_V_TIME_GPU_HOST_CONSUMED);
    fx_stats(&f, 3);
    fx_account_authority(&f);
    fx_exp(&f, 1, 1, 100); fx_exp(&f, 2, 1, 100); fx_exp(&f, 2, 2, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(!has_finding(&r, C30E_V_FK_CLOCK_SCOPE_UNPROVEN) &&
          !has_finding(&r, C30E_V_FK_CLOCK_SCOPE_MISMATCH),
          "established run scope admits both producers");
    CHECK(has_finding(&r, C30E_V_FK_RESERVATION_TIME_NOT_OPERATION),
          "reversed reservation values are not operation-ordered");
    CHECK(!has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
          !has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT),
          "no false contradiction from producer or reservation order");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0 &&
          r.implemented_dimensions_valid == 1,
          "established cross-producer scope qualifies CLOCK");
    OK("cross-producer observations qualify only with established comparable scope");
    return 0;
}

static int v97(void) {
    begin("v97 valid lifecycle timing and repeated observations");
    fixture f; fx_init(&f);
    f.p.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 0, C30E_TASK_BEGIN);
    ev_patch_timestamp(&f.s, 0, 100);
    ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 1, C30E_TASK_END);
    ev_patch_timestamp(&f.s, 1, 200);
    ev_add(&f.s, 1, 3, 100, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 2, C30E_TASK_COMPLETED);
    ev_patch_timestamp(&f.s, 2, 300);
    ev_add(&f.s, 1, 4, 100, C30E_EV_TASK, 0); /* repeated END observation */
    ev_set_task_state(&f.s, 3, C30E_TASK_END);
    ev_patch_timestamp(&f.s, 3, 400);
    fx_stats(&f, 4);
    fx_account_authority(&f);
    for (size_t k = 0; k < 4; k++) fx_exp(&f, 1, (uint32_t)(k + 1), 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(!has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT) &&
          !has_finding(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING),
          "no numeric-enum linearization and no false conflict on repeats");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0 &&
          r.implemented_dimensions_valid == 1,
          "valid lifecycle timing qualifies CLOCK");
    OK("valid lifecycle timing and repeated observations are non-contradictory");
    return 0;
}

static int v98(void) {
    begin("v98 contradictory lifecycle timing");
    {
        fixture f; fx_init(&f);
        f.p.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_set_task_state(&f.s, 0, C30E_TASK_CANCELLED);
        ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);
        ev_set_task_state(&f.s, 1, C30E_TASK_COMPLETED);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT,
                                       C30E_V_SEV_ERROR) &&
              r.classification == C30E_V_INVALID,
              "mutually exclusive direct terminal states are decisive");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 5);
        ev_set_gpu_times(&f.s, 0, 1000, 1100, 1200, 1300, 1400, 900, 1500, 1, 0);
        ev_set_timing_availability(&f.s, 0,
            C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT |
            C30E_V_TIME_GPU_HOST_SCHEDULED | C30E_V_TIME_GPU_HOST_COMPLETED);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_INTERVAL_REVERSED,
                                       C30E_V_SEV_ERROR) &&
              r.classification == C30E_V_INVALID,
              "reversed qualified host-stage interval is decisive");
    }
    OK("contradictory lifecycle timing is asserted only with qualified evidence");
    return 0;
}

static int v99(void) {
    begin("v99 cancellation, recomputation and missing transitions");
    fixture f; fx_init(&f);
    f.p.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    f.p.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED;
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 0, C30E_TASK_CANCELLED);
    ev_add(&f.s, 1, 2, 10, C30E_EV_TASK, 0); /* repeated cancellation */
    ev_set_task_state(&f.s, 1, C30E_TASK_CANCELLED);
    ev_add(&f.s, 1, 3, 20, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 2, C30E_TASK_CPU_RECOMPUTED);
    ev_add(&f.s, 1, 4, 30, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 3, C30E_TASK_BEGIN);
    ev_add(&f.s, 1, 5, 40, C30E_EV_GPU, 0);
    ev_set_gpu_identity(&f.s, 4, C30E_GPU_COMPLETED, 1, 7);
    fx_stats(&f, 5);
    for (size_t k = 0; k < 5; k++) fx_exp(&f, 1, (uint32_t)(k + 1), k < 4 ? (100 - k * 10) : 40);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(has_finding(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING),
          "missing publication is a coverage limitation");
    CHECK(!has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT) &&
          !has_finding(&r, C30E_V_FK_GPU_LIFECYCLE_CONFLICT),
          "cancellation, recomputation and missing states are not contradictions");
    CHECK(r.classification != C30E_V_INVALID &&
          (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
          "missing transitions remain explicit and unqualifying");
    OK("cancellation, recomputation and missing transitions stay distinct");
    return 0;
}

static int v100(void) {
    begin("v100 recording time differs from operation time");
    fixture f; fx_init(&f);
    f.p.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER |
                        C30E_V_GPU_RULE_EXEC_INTERVAL;
    f.pv.gpu_timing_origin_qualified = 1;
    f.pv.gpu_execution_origin_qualified = 1;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 0, C30E_TASK_BEGIN);
    ev_patch_timestamp(&f.s, 0, 5000);
    ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 1, C30E_TASK_END);
    ev_patch_timestamp(&f.s, 1, 100);
    ev_add(&f.s, 1, 3, 100, C30E_EV_GPU, 0);
    ev_set_gpu_identity(&f.s, 2, C30E_GPU_CONSUMED, 1, 100);
    ev_patch_timestamp(&f.s, 2, 50);
    ev_set_gpu_times(&f.s, 2, 1000000000ULL, 1000000100ULL, 1000000200ULL,
                     1000000300ULL, 1000000400ULL, 1000000500ULL,
                     1000000600ULL, 1, 0);
    ev_set_timing_availability(&f.s, 2, C30E_V_TIME_ALL &
        (uint16_t)~(C30E_V_TIME_CPU_SCHEDULED_IN |
                    C30E_V_TIME_CPU_SCHEDULED_OUT));
    fx_stats(&f, 3);
    fx_account_authority(&f);
    for (size_t k = 0; k < 3; k++) fx_exp(&f, 1, (uint32_t)(k + 1), 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(has_finding(&r, C30E_V_FK_RESERVATION_TIME_NOT_OPERATION),
          "reservation semantics are explicit");
    CHECK(!has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
          !has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT),
          "reservation order never becomes operation order");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0 &&
          r.implemented_dimensions_valid == 1,
          "operation-time evidence still qualifies CLOCK");
    OK("recording time and operation time remain separate facts");
    return 0;
}

static int v101(void) {
    begin("v101 inferred observations and ambiguous task bindings");
    {
        fixture f; fx_init(&f);
        f.p.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0); /* direct establishment */
        ev_set_task_state(&f.s, 0, C30E_TASK_BEGIN);
        ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);
        ev_set_task_state(&f.s, 1, C30E_TASK_CANCELLED);
        ev_patch_hdr(&f.s, 1, set_grade_inferred);
        ev_add(&f.s, 1, 3, 100, C30E_EV_TASK, 0);
        ev_set_task_state(&f.s, 2, C30E_TASK_COMPLETED);
        ev_patch_hdr(&f.s, 2, set_grade_inferred);
        fx_stats(&f, 3);
        for (size_t k = 0; k < 3; k++) fx_exp(&f, 1, (uint32_t)(k + 1), 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_UNCERTAIN,
                                       C30E_V_SEV_WARNING) &&
              !has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT),
              "inferred terminal states remain uncertain, not decisive");
    }
    {
        fixture f; fx_init(&f);
        f.p.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_patch_context(&f.s, 0, 1, 1);
        ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);
        ev_set_task_state(&f.s, 1, C30E_TASK_COMPLETED);
        ev_patch_context(&f.s, 1, 2, 2);
        ev_add(&f.s, 1, 3, 100, C30E_EV_GPU, 0);
        ev_set_gpu_times(&f.s, 2, 10, 20, 30, 40, 50, 60, 70, 1, 0);
        fx_stats(&f, 3);
        for (size_t k = 0; k < 3; k++) fx_exp(&f, 1, (uint32_t)(k + 1), 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_TEMPORAL_CONTEXT_AMBIGUOUS) &&
              !has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT),
              "ambiguous context binding suppresses definitive temporal facts");
    }
    OK("inferred and ambiguous evidence never establishes authoritative temporal facts");
    return 0;
}

static int v102(void) {
    begin("v102 reversed comparable and incomparable intervals");
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 5);
        ev_set_gpu_times(&f.s, 0, 5000, 4000, 6000, 7000, 8000, 9000, 10000, 1, 0);
        ev_set_timing_availability(&f.s, 0,
            C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *rev = finding_of(&r, C30E_V_FK_INTERVAL_REVERSED);
        CHECK(rev != NULL && rev->severity == C30E_V_SEV_ERROR &&
              rev->basis == C30E_V_BASIS_OBSERVED &&
              rev->event_index == 0 && rev->detail == 1000,
              "unresolved-task record-local reversal retains exact finding detail");
        CHECK(has_finding(&r, C30E_V_FK_TEMPORAL_TASK_UNRESOLVED) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "record-local interval does not establish a task lifecycle conclusion");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.pv.gpu_timing_origin_qualified = 0;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 5);
        ev_set_gpu_times(&f.s, 0, 5000, 4000, 6000, 7000, 8000, 9000, 10000, 1, 0);
        ev_set_timing_availability(&f.s, 0,
            C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_INTERVAL_INCOMPARABLE) &&
              has_finding(&r, C30E_V_FK_CLOCK_SCOPE_UNPROVEN) &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED),
              "incomparable reversal is not a contradiction");
    }
    OK("reversed comparable intervals are decisive; incomparable ones are not");
    return 0;
}

static int v103(void) {
    begin("v103 GPU completed, published, consumed and discarded distinctions");
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 1);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING) &&
              !has_finding(&r, C30E_V_FK_GPU_LIFECYCLE_CONFLICT),
              "completed does not imply published");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_PUBLISHED_CONSUMED;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_PUBLISHED, 1, 2);
        ev_add(&f.s, 1, 2, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 1, C30E_GPU_CONSUMED, 1, 2);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING) &&
              !has_finding(&r, C30E_V_FK_GPU_LIFECYCLE_CONFLICT),
              "published and consumed are distinct observed states");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_TERMINAL_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_DISCARDED, 1, 3);
        ev_add(&f.s, 1, 2, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 1, C30E_GPU_CONSUMED, 1, 3);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_GPU_LIFECYCLE_CONFLICT,
                                       C30E_V_SEV_ERROR),
              "discard and consumption of one command are exclusive");
    }
    OK("GPU completion, publication, consumption and discard stay separate");
    return 0;
}

static int v104(void) {
    begin("v104 unavailable GPU timing and unqualified clock-error metadata");
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_times(&f.s, 0, 5000, 4000, 6000, 7000, 8000, 9000, 10000, 0, 0);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE) &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED),
              "unavailable GPU timing is not a negative measurement");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.clock_error_policy = C30E_V_CLOCK_ERROR_REQUIRED;
        f.p.max_clock_error_ns = 100;
        f.pv.gpu_timing_origin_qualified = 1;
        f.pv.clock_error_qualified = 0;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_times(&f.s, 0, 200, 190, 300, 400, 500, 600, 700, 1, 50);
        ev_set_timing_availability(&f.s, 0,
            C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_GPU_CLOCK_ERROR_UNQUALIFIED) &&
              has_finding(&r, C30E_V_FK_INTERVAL_UNCERTAIN) &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED),
              "unqualified clock-error metadata cannot make a reversal decisive");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.clock_error_policy = C30E_V_CLOCK_ERROR_REQUIRED;
        f.p.max_clock_error_ns = 100;
        f.pv.gpu_timing_origin_qualified = 1;
        f.pv.clock_error_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_times(&f.s, 0, 200, 190, 300, 400, 500, 600, 700, 1, 1000);
        ev_set_timing_availability(&f.s, 0,
            C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_GPU_CLOCK_ERROR_BOUND_EXCEEDED) &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED),
              "out-of-bound clock error stays non-definitive");
    }
    OK("GPU timing availability and clock-error qualification remain explicit");
    return 0;
}

static int v105(void) {
    begin("v105 dependency and containment impose no temporal constraint");
    fixture f; fx_init(&f);
    f.p.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    f.p.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    f.p.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    ev_add(&f.s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 0, C30E_TASK_BEGIN);
    ev_patch_timestamp(&f.s, 0, 5000);
    ev_add(&f.s, 1, 2, 20, C30E_EV_TASK, 0);
    ev_set_task_state(&f.s, 1, C30E_TASK_END);
    ev_patch_task_parent(&f.s, 1, 10); /* containment, not causality */
    ev_patch_timestamp(&f.s, 1, 100);
    ev_add(&f.s, 1, 3, 0, C30E_EV_EDGE, 0);
    ev_patch_edge_pred(&f.s, 2, 10);
    {
        c30e_cctv_edge_event e;
        memcpy(&e, f.s.data[2], sizeof(e));
        e.successor_task_id = 20;
        e.edge_type = C30E_EDGE_DATA;
        memcpy(f.s.data[2], &e, sizeof(e));
    }
    fx_stats(&f, 3);
    fx_account_authority(&f);
    fx_exp(&f, 1, 1, 10); fx_exp(&f, 1, 2, 20); fx_exp(&f, 1, 3, 0);
    c30e_v_expected_parent par;
    fx_parent_expect(&par, 20, 10);
    c30e_v_expected_dependency dep;
    fx_dependency_expect(&dep, 10, 20, C30E_EDGE_DATA,
                         C30E_V_EDGE_EVIDENCE_OBSERVED);
    c30e_v_input *in = fx_input(&f);
    in->expected_parents = &par; in->expected_parent_count = 1;
    in->expected_dependencies = &dep; in->expected_dependency_count = 1;
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(in, &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(has_finding(&r, C30E_V_FK_TEMPORAL_DEPENDENCY_NO_CONSTRAINT),
          "no predecessor-END/before-successor-BEGIN rule is invented");
    CHECK(!has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
          !has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT),
          "containment and dependency do not create temporal contradictions");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0 &&
          r.implemented_dimensions_valid == 1,
          "CLOCK remains qualified without dependency constraint claims");
    OK("dependency and containment relationships impose no temporal rule");
    return 0;
}

static int v106(void) {
    begin("v106 UINT64 interval magnitude boundary");
    fixture f; fx_init(&f);
    f.p.gpu_rule_mask = C30E_V_GPU_RULE_EXEC_INTERVAL;
    f.pv.gpu_execution_origin_qualified = 1;
    ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
    ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 100);
    ev_set_gpu_times(&f.s, 0, 10, 20, 30, UINT64_MAX, 0, 300, 400, 1, 0);
    ev_set_timing_availability(&f.s, 0,
                               C30E_V_TIME_GPU_START | C30E_V_TIME_GPU_END);
    fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    const c30e_v_finding *rev = finding_of(&r, C30E_V_FK_INTERVAL_REVERSED);
    CHECK(rev != NULL && rev->severity == C30E_V_SEV_ERROR &&
          rev->detail == UINT64_MAX,
          "reversed magnitude spans the full uint64 range without wrap");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
          "qualified boundary reversal unqualifies CLOCK");
    OK("checked subtraction reports the full UINT64 reversal magnitude");
    return 0;
}

static int v107(void) {
    begin("v107 bounded GPU temporal probe exhaustion");
    uint64_t commands[65];
    size_t found = 0;
    size_t target = fixture_gpu_bucket(1, 1);
    for (uint64_t c = 1; found < 65 && c < 200000; c++)
        if (fixture_gpu_bucket(1, c) == target) commands[found++] = c;
    CHECK(found == 65, "found 65 colliding GPU command keys");
    fixture f; fx_init(&f);
    f.p.gpu_rule_mask = C30E_V_GPU_RULE_TERMINAL_EXCL;
    for (size_t k = 0; k < 65; k++) {
        ev_add(&f.s, 1, (uint32_t)(k + 1), 0, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, k, C30E_GPU_ENCODE, 1, commands[k]);
    }
    fx_stats(&f, 65);
    for (size_t k = 0; k < 65; k++) fx_exp(&f, 1, (uint32_t)(k + 1), 0);
    c30e_v_report r = mk_report();
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_LIMIT, "probe exhaustion fails closed with LIMIT");
    CHECK(has_finding(&r, C30E_V_FK_TEMPORAL_PROBE_EXHAUSTED) &&
          has_finding(&r, C30E_V_FK_PROBE_BUDGET_EXHAUSTED),
          "temporal probe exhaustion is explicit");
    CHECK(r.dimensions_evaluated == 0 &&
          r.dimensions_interrupted == C30E_V_IMPLEMENTED_DIMENSIONS,
          "interrupted dimensions are distinct from evaluated ones");
    CHECK(!r.implemented_dimensions_valid &&
          (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
          r.classification != C30E_V_COMPLETE_FOR_PROFILE,
          "probe exhaustion never qualifies CLOCK or overall completeness");
    OK("temporal probe exhaustion remains a bounded fail-closed outcome");
    return 0;
}

static int v108(void) {
    begin("v108 temporal diagnostic truncation fails closed");
    fixture f; fx_init(&f);
    for (size_t k = 0; k < 60; k++) {
        ev_add(&f.s, 1, (uint32_t)(k + 1), (uint64_t)(100 + k), C30E_EV_TASK, 0);
        ev_patch_clock_domain(&f.s, k, 77);
    }
    fx_stats(&f, 60);
    for (size_t k = 0; k < 60; k++)
        fx_exp(&f, 1, (uint32_t)(k + 1), (uint64_t)(100 + k));
    c30e_v_finding small[10];
    c30e_v_report r = mk_report();
    r.findings = small;
    r.findings_capacity = 10;
    c30e_v_status s = c30e_v_validate(fx_input(&f), &r);
    CHECK(s == C30E_V_OK, "status OK");
    CHECK(r.findings_truncated && r.findings_written == 10 && r.findings_total > 10,
          "truncation is reported with consistent counts");
    CHECK(count_findings(&r, C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN) >= 8 &&
          has_finding(&r, C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN),
          "retained temporal findings are preserved up to capacity");
    CHECK(!r.implemented_dimensions_valid &&
          (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
          r.classification != C30E_V_COMPLETE_FOR_PROFILE,
          "truncation never qualifies CLOCK or overall completeness");
    OK("temporal diagnostic truncation remains explicit and fail-closed");
    return 0;
}

static int v109(void) {
    begin("v109 symmetric uncertainty bounds and exact reversal findings");
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 20, 11, 10);
        f.p.clock_error_policy = C30E_V_CLOCK_ERROR_REQUIRED;
        f.p.max_clock_error_ns = 10;
        f.pv.clock_error_qualified = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *uncertain =
            finding_of(&r, C30E_V_FK_INTERVAL_UNCERTAIN);
        CHECK(uncertain != NULL && uncertain->severity == C30E_V_SEV_WARNING &&
              uncertain->basis == C30E_V_BASIS_INFERENCE &&
              uncertain->event_index == 0 && uncertain->detail == 9 &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED),
              "magnitude below the qualified aggregate error bound is uncertain");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "uncertainty prevents CLOCK qualification");
    }
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 20, 10, 10);
        f.p.clock_error_policy = C30E_V_CLOCK_ERROR_REQUIRED;
        f.p.max_clock_error_ns = 10;
        f.pv.clock_error_qualified = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *uncertain =
            finding_of(&r, C30E_V_FK_INTERVAL_UNCERTAIN);
        CHECK(uncertain != NULL && uncertain->detail == 10 &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED),
              "magnitude equal to the qualified aggregate error bound is uncertain");
    }
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 20, 9, 10);
        f.p.clock_error_policy = C30E_V_CLOCK_ERROR_REQUIRED;
        f.p.max_clock_error_ns = 10;
        f.pv.clock_error_qualified = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *reversed =
            finding_of(&r, C30E_V_FK_INTERVAL_REVERSED);
        CHECK(reversed != NULL && reversed->severity == C30E_V_SEV_ERROR &&
              reversed->basis == C30E_V_BASIS_OBSERVED &&
              reversed->event_index == 0 && reversed->detail == 11,
              "magnitude above the qualified bound reports the actual reversal");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "a qualified contradiction invalidates CLOCK evidence");
    }
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 2, 1, 0);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *reversed =
            finding_of(&r, C30E_V_FK_INTERVAL_REVERSED);
        CHECK(reversed != NULL && reversed->detail == 1 &&
              reversed->severity == C30E_V_SEV_ERROR,
              "zero error supports a direct reversal with its actual magnitude");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "observed reversal prevents CLOCK qualification");
    }
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 10, 11, 0);
        f.p.clock_error_policy = C30E_V_CLOCK_ERROR_REQUIRED;
        f.p.max_clock_error_ns = 10;
        f.pv.clock_error_qualified = 0;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *uncertain =
            finding_of(&r, C30E_V_FK_INTERVAL_UNCERTAIN);
        CHECK(uncertain != NULL && uncertain->detail == 1 &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
              has_finding(&r, C30E_V_FK_GPU_CLOCK_ERROR_UNQUALIFIED),
              "unqualified error prevents a numerically ordered interval from qualifying");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "unqualified error keeps CLOCK unqualified");
    }
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 10, 11, 0);
        ev_patch_hdr(&f.s, 0, set_grade_inferred);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *uncertain =
            finding_of(&r, C30E_V_FK_INTERVAL_UNCERTAIN);
        CHECK(uncertain != NULL && uncertain->detail == 1 &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "inferred numeric order is uncertain rather than silently qualified");
    }
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 10, 11, 0);
        f.pv.gpu_timing_origin_qualified = 0;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_INTERVAL_INCOMPARABLE) &&
              has_finding(&r, C30E_V_FK_CLOCK_SCOPE_UNPROVEN) &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "unproven ordered timestamps stay incomparable and unqualified");
    }
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, UINT64_MAX, 0, UINT64_MAX);
        f.p.clock_error_policy = C30E_V_CLOCK_ERROR_REQUIRED;
        f.p.max_clock_error_ns = UINT64_MAX;
        f.pv.clock_error_qualified = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *uncertain =
            finding_of(&r, C30E_V_FK_INTERVAL_UNCERTAIN);
        CHECK(uncertain != NULL && uncertain->detail == UINT64_MAX &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
              !has_finding(&r, C30E_V_FK_TEMPORAL_ARITHMETIC_BOUNDARY),
              "UINT64 error and reversal magnitudes are compared without overflow");
    }
    {
        fixture f; fx_init(&f);
        f.p.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
        f.pv.clock_scope_comparable = 1;
        ev_add(&f.s, 0, 1, 100, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
        fx_stats(&f, 2);
        fx_exp(&f, 0, 1, 100); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_CLOCK_SCOPE_MISMATCH),
              "producer zero is a present identity, not an initialization sentinel");
    }
    {
        fixture f; fx_init(&f);
        f.p.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
        f.pv.clock_scope_comparable = 1;
        ev_add(&f.s, 0, 1, 100, C30E_EV_TASK, 0);
        ev_patch_hdr(&f.s, 0, set_grade_unavailable);
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
        fx_stats(&f, 2);
        fx_exp(&f, 0, 1, 100); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_CLOCK_SCOPE_MISMATCH),
              "unavailable task evidence cannot establish producer scope identity");
    }
    OK("reversal magnitude, symmetric uncertainty and zero-valued identities are explicit");
    return 0;
}

static int v110(void) {
    begin("v110 record-local evidence and task admission remain separate");
    {
        fixture f; fx_init(&f);
        f.p.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_CPU_SCHEDULE_INTERVAL;
        f.pv.cpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_set_task_state(&f.s, 0, C30E_TASK_CANCELLED);
        ev_patch_context(&f.s, 0, 1, 1);
        ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);
        ev_set_task_state(&f.s, 1, C30E_TASK_COMPLETED);
        ev_patch_context(&f.s, 1, 2, 2);
        ev_add(&f.s, 1, 3, 100, C30E_EV_CPU, 0);
        ev_patch_context(&f.s, 2, 1, 1);
        ev_set_cpu_schedule(&f.s, 2, 200, 100);
        ev_set_timing_availability(&f.s, 2,
            C30E_V_TIME_CPU_SCHEDULED_IN | C30E_V_TIME_CPU_SCHEDULED_OUT);
        fx_stats(&f, 3);
        fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100); fx_exp(&f, 1, 3, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *reversed =
            finding_of(&r, C30E_V_FK_INTERVAL_REVERSED);
        CHECK(reversed != NULL && reversed->event_index == 2 &&
              reversed->detail == 100 &&
              has_finding(&r, C30E_V_FK_TEMPORAL_CONTEXT_AMBIGUOUS),
              "ambiguous task association does not suppress record-local CPU checking");
        CHECK(!has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT),
              "ambiguous task states do not produce task-level conclusions");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 400);
        ev_add(&f.s, 1, 2, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 1, C30E_GPU_PUBLISHED, 1, 400);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_TEMPORAL_TASK_UNRESOLVED) &&
              !has_finding(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING),
              "explicit command-scoped GPU state rules do not require TASK existence");
    }
    OK("record-local and explicitly command-scoped evidence never implies task association");
    return 0;
}

static int v111(void) {
    begin("v111 individual timing availability and policy enforcement");
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 100, 0, 0);
        ev_set_timing_availability(&f.s, 0, C30E_V_TIME_GPU_HOST_ENCODE);
        ev_set_gpu_times(&f.s, 0, 100, 0, 0, 0, 0, 0, 0, 1, 0);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *missing =
            finding_of(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE);
        CHECK(missing != NULL && missing->severity == C30E_V_SEV_INFO &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0,
              "OPTIONAL checks only declared fields and reports partial coverage");
    }
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 100, 0, 0);
        ev_set_timing_availability(&f.s, 0, C30E_V_TIME_GPU_HOST_ENCODE);
        ev_set_gpu_times(&f.s, 0, 100, 0, 0, 0, 0, 0, 0, 1, 0);
        f.p.gpu_timing_policy = C30E_V_GPU_TIMING_REQUIRED;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *missing =
            finding_of(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE);
        CHECK(missing != NULL && missing->severity == C30E_V_SEV_WARNING &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
              "REQUIRED timing policy makes missing applicable fields unqualifying");
    }
    {
        fixture f; fx_init(&f);
        fx_gpu_host_pair(&f, 0, 0, 0);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE) &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0,
              "explicitly available zero timestamps are measurements, not missing values");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.gpu_timing_policy = C30E_V_GPU_TIMING_REQUIRED;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 500);
        ev_set_gpu_times(&f.s, 0, 10, 20, 30, 0, 0, 40, 0, 0, 0);
        ev_set_timing_availability(&f.s, 0,
            C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT |
            C30E_V_TIME_GPU_HOST_SCHEDULED | C30E_V_TIME_GPU_HOST_COMPLETED);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE) &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0,
              "COMPLETED snapshot ignores the future, unavailable CONSUMED field");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_EXEC_INTERVAL;
        f.pv.gpu_execution_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 501);
        ev_set_gpu_times(&f.s, 0, 0, 0, 0, 10, 20, 0, 0, 0, 0);
        ev_set_timing_availability(&f.s, 0,
                                   C30E_V_TIME_GPU_START |
                                   C30E_V_TIME_GPU_END);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_GPU_TIMING_MALFORMED,
                                       C30E_V_SEV_ERROR) &&
              !has_finding(&r, C30E_V_FK_INTERVAL_REVERSED),
              "field-presence declaration conflicting with gpu_time_valid is malformed");
    }
    OK("GPU stage applicability is field-specific and preserves valid zero values");
    return 0;
}

static int v112(void) {
    begin("v112 GPU command identity, grade and outcome scopes");
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_TERMINAL_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_DISCARDED, 1, 600);
        ev_add(&f.s, 1, 2, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 1, C30E_GPU_CONSUMED, 1, 600);
        ev_set_gpu_queue(&f.s, 1, 2);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_GPU_COMMAND_IDENTITY_CONFLICT) &&
              !has_finding(&r, C30E_V_FK_GPU_LIFECYCLE_CONFLICT) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
              r.classification == C30E_V_INDETERMINATE,
              "conflicting queue identity is not silently combined");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 700);
        ev_patch_hdr(&f.s, 0, set_grade_inferred);
        ev_add(&f.s, 1, 2, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 1, C30E_GPU_PUBLISHED, 1, 700);
        ev_patch_hdr(&f.s, 1, set_grade_inferred);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                                       C30E_V_SEV_WARNING),
              "inferred GPU states cannot satisfy authoritative coverage");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
                            C30E_V_GPU_RULE_TERMINAL_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 800);
        ev_add(&f.s, 1, 2, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 1, C30E_GPU_DISCARDED, 1, 800);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_GPU_LIFECYCLE_CONFLICT) &&
              !has_finding(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING),
              "completion followed by discard remains a valid terminal outcome");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0 &&
              r.classification != C30E_V_INVALID,
              "valid completion followed by discard preserves CLOCK qualification");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_TERMINAL_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_DISCARDED, 0, 900);
        ev_add(&f.s, 1, 2, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 1, C30E_GPU_CONSUMED, 0, 900);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, C30E_V_FK_GPU_COMMAND_IDENTITY_UNAVAILABLE) &&
              !has_finding(&r, C30E_V_FK_GPU_LIFECYCLE_CONFLICT) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
              r.classification == C30E_V_INDETERMINATE,
              "absent primary command identity cannot establish an outcome conflict");
    }
    {
        fixture f; fx_init(&f);
        f.p.lifecycle_rule_mask = C30E_V_LIFE_RULE_GPU_COMPLETE_DISCARD_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_set_task_state(&f.s, 0, C30E_TASK_GPU_COMPLETED);
        ev_add(&f.s, 1, 2, 100, C30E_EV_TASK, 0);
        ev_set_task_state(&f.s, 1, C30E_TASK_GPU_DISCARDED);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                                       C30E_V_SEV_WARNING) &&
              !has_finding(&r, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT),
              "task GPU terminal states lack command outcome scope and stay unqualified");
    }
    OK("GPU states aggregate only within a validated command and outcome scope");
    return 0;
}

static int v113(void) {
    begin("v113 singleton and multi-stage GPU field availability");
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.gpu_timing_policy = C30E_V_GPU_TIMING_REQUIRED;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_ENCODE, 1, 1000);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *missing =
            finding_of(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE);
        CHECK(missing != NULL && missing->severity == C30E_V_SEV_WARNING &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
              r.classification == C30E_V_INDETERMINATE,
              "missing ENCODE singleton timestamp unqualifies REQUIRED timing");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.gpu_timing_policy = C30E_V_GPU_TIMING_REQUIRED;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_ENCODE, 1, 1001);
        ev_set_gpu_times(&f.s, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
        ev_set_timing_availability(&f.s, 0, C30E_V_TIME_GPU_HOST_ENCODE);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0 &&
              r.classification != C30E_V_INVALID,
              "explicitly available zero ENCODE timestamp qualifies");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_ENCODE, 1, 1002);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *missing =
            finding_of(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE);
        CHECK(missing != NULL && missing->severity == C30E_V_SEV_INFO &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0 &&
              r.classification != C30E_V_INVALID,
              "OPTIONAL missing ENCODE singleton is informational only");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.gpu_timing_policy = C30E_V_GPU_TIMING_REQUIRED;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_ERROR, 1, 1005);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0,
              "valid no-timestamp GPU outcome has no applicable timing field");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.gpu_timing_policy = C30E_V_GPU_TIMING_REQUIRED;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 1003);
        ev_set_gpu_times(&f.s, 0, 10, 20, 30, 0, 0, 40, 0, 0, 0);
        ev_set_timing_availability(&f.s, 0,
            C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT |
            C30E_V_TIME_GPU_HOST_SCHEDULED);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        const c30e_v_finding *missing =
            finding_of(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE);
        CHECK(missing != NULL && missing->severity == C30E_V_SEV_WARNING &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
              r.classification == C30E_V_INDETERMINATE,
              "partial completed snapshot reports its missing applicable field");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.gpu_timing_policy = C30E_V_GPU_TIMING_REQUIRED;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_COMPLETED, 1, 1004);
        ev_set_gpu_times(&f.s, 0, 10, 20, 30, 0, 0, 40, 0, 0, 0);
        ev_set_timing_availability(&f.s, 0,
            C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT |
            C30E_V_TIME_GPU_HOST_SCHEDULED | C30E_V_TIME_GPU_HOST_COMPLETED);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) == 0 &&
              r.classification != C30E_V_INVALID,
              "complete completed snapshot qualifies without requiring consumption");
    }
    OK("GPU timing coverage checks each applicable field independently of pairs");
    return 0;
}

static int v114(void) {
    begin("v114 GPU state and grade qualification for all temporal rules");
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_TERMINAL_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_DISCARDED, 1, 1100);
        ev_patch_hdr(&f.s, 0, set_grade_inferred);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                                       C30E_V_SEV_WARNING) &&
              !has_finding(&r, C30E_V_FK_GPU_LIFECYCLE_CONFLICT) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
              r.classification == C30E_V_INDETERMINATE,
              "inferred-only terminal states cannot qualify exclusivity");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_TERMINAL_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_DISCARDED, 1, 1101);
        ev_patch_hdr(&f.s, 0, set_grade_unavailable);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_GPU_STATE_UNAVAILABLE,
                                       C30E_V_SEV_WARNING) &&
              has_finding_with_severity(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                                       C30E_V_SEV_WARNING) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
              r.classification == C30E_V_INDETERMINATE,
              "unavailable command state cannot qualify terminal exclusivity");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, UINT8_MAX, 1, 1102);
        ev_set_timing_availability(&f.s, 0, C30E_V_TIME_ALL);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_GPU_STATE_INVALID,
                                       C30E_V_SEV_ERROR) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
              r.classification == C30E_V_INVALID,
              "timing-only rules reject malformed GPU state decisively");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_ENCODE, 1, 1103);
        ev_patch_hdr(&f.s, 0, set_grade_invalid);
        ev_set_timing_availability(&f.s, 0, C30E_V_TIME_GPU_HOST_ENCODE);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_GPU_STATE_INVALID,
                                       C30E_V_SEV_ERROR) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
              r.classification == C30E_V_INVALID,
              "timing-only rules reject malformed observation grade decisively");
    }
    {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_TERMINAL_EXCL;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, C30E_GPU_DISCARDED, 1, 1104);
        ev_add(&f.s, 1, 2, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 1, C30E_GPU_CONSUMED, 1, 1104);
        fx_stats(&f, 2); fx_exp(&f, 1, 1, 100); fx_exp(&f, 1, 2, 100);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_GPU_LIFECYCLE_CONFLICT,
                                       C30E_V_SEV_ERROR) &&
              (r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0 &&
              r.classification == C30E_V_INVALID,
              "direct observed terminal contradiction remains decisive");
    }
    OK("GPU state rules require valid authoritative evidence across profiles");
    return 0;
}

static int v115(void) {
    typedef struct {
        const char *name;
        uint8_t state;
        uint8_t grade;
        uint8_t timing_policy;
        uint16_t availability;
        uint64_t encode_ns;
        uint64_t commit_ns;
        c30e_v_finding_kind expected_kind;
        c30e_v_severity expected_severity;
        c30e_v_basis expected_basis;
        uint8_t clock_unqualified;
    } timing_case;
    static const timing_case cases[] = {
        {"DIRECT singleton zero", C30E_GPU_ENCODE, C30E_GRADE_DIRECT,
         C30E_V_GPU_TIMING_REQUIRED, C30E_V_TIME_GPU_HOST_ENCODE,
         0, 0, C30E_V_FK_NONE, C30E_V_SEV_INFO, C30E_V_BASIS_OBSERVED, 0},
        {"DIRECT singleton nonzero", C30E_GPU_ENCODE, C30E_GRADE_DIRECT,
         C30E_V_GPU_TIMING_REQUIRED, C30E_V_TIME_GPU_HOST_ENCODE,
         42, 0, C30E_V_FK_NONE, C30E_V_SEV_INFO, C30E_V_BASIS_OBSERVED, 0},
        {"DIRECT singleton unavailable REQUIRED", C30E_GPU_ENCODE,
         C30E_GRADE_DIRECT, C30E_V_GPU_TIMING_REQUIRED, 0,
         0, 0, C30E_V_FK_GPU_TIMING_UNAVAILABLE, C30E_V_SEV_WARNING,
         C30E_V_BASIS_INFERENCE, 1},
        {"INFERRED singleton zero REQUIRED", C30E_GPU_ENCODE,
         C30E_GRADE_INFERRED, C30E_V_GPU_TIMING_REQUIRED,
         C30E_V_TIME_GPU_HOST_ENCODE, 0, 0,
         C30E_V_FK_TEMPORAL_COVERAGE_MISSING, C30E_V_SEV_WARNING,
         C30E_V_BASIS_INFERENCE, 1},
        {"INFERRED singleton nonzero REQUIRED", C30E_GPU_ENCODE,
         C30E_GRADE_INFERRED, C30E_V_GPU_TIMING_REQUIRED,
         C30E_V_TIME_GPU_HOST_ENCODE, 42, 0,
         C30E_V_FK_TEMPORAL_COVERAGE_MISSING, C30E_V_SEV_WARNING,
         C30E_V_BASIS_INFERENCE, 1},
        {"UNAVAILABLE grade with populated field", C30E_GPU_ENCODE,
         C30E_GRADE_UNAVAILABLE, C30E_V_GPU_TIMING_REQUIRED,
         C30E_V_TIME_GPU_HOST_ENCODE, 42, 0,
         C30E_V_FK_GPU_TIMING_UNAVAILABLE, C30E_V_SEV_WARNING,
         C30E_V_BASIS_INFERENCE, 1},
        {"DIRECT singleton unavailable OPTIONAL", C30E_GPU_ENCODE,
         C30E_GRADE_DIRECT, C30E_V_GPU_TIMING_OPTIONAL, 0,
         0, 0, C30E_V_FK_GPU_TIMING_UNAVAILABLE, C30E_V_SEV_INFO,
         C30E_V_BASIS_INFERENCE, 0},
        {"INFERRED singleton OPTIONAL", C30E_GPU_ENCODE,
         C30E_GRADE_INFERRED, C30E_V_GPU_TIMING_OPTIONAL,
         C30E_V_TIME_GPU_HOST_ENCODE, 0, 0,
         C30E_V_FK_TEMPORAL_COVERAGE_MISSING, C30E_V_SEV_WARNING,
         C30E_V_BASIS_INFERENCE, 1},
        {"INFERRED multi-stage interval", C30E_GPU_COMMIT,
         C30E_GRADE_INFERRED, C30E_V_GPU_TIMING_REQUIRED,
         C30E_V_TIME_GPU_HOST_ENCODE | C30E_V_TIME_GPU_HOST_COMMIT,
         10, 20, C30E_V_FK_INTERVAL_UNCERTAIN, C30E_V_SEV_WARNING,
         C30E_V_BASIS_INFERENCE, 1},
        {"valid outcome with no timing fields", C30E_GPU_ERROR,
         C30E_GRADE_DIRECT, C30E_V_GPU_TIMING_REQUIRED, 0,
         0, 0, C30E_V_FK_NONE, C30E_V_SEV_INFO, C30E_V_BASIS_OBSERVED, 0}
    };

    begin("v115 singleton timing evidence requires authoritative grade");
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        fixture f; fx_init(&f);
        f.p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
        f.p.gpu_timing_policy = cases[i].timing_policy;
        f.pv.gpu_timing_origin_qualified = 1;
        ev_add(&f.s, 1, 1, 100, C30E_EV_GPU, 0);
        ev_set_gpu_identity(&f.s, 0, cases[i].state, 1, 1200 + i);
        ev_set_gpu_times(&f.s, 0, cases[i].encode_ns, cases[i].commit_ns,
                         0, 0, 0, 0, 0, 0, 0);
        if (cases[i].availability != 0)
            ev_set_timing_availability(&f.s, 0, cases[i].availability);
        if (cases[i].grade == C30E_GRADE_INFERRED)
            ev_patch_hdr(&f.s, 0, set_grade_inferred);
        else if (cases[i].grade == C30E_GRADE_UNAVAILABLE)
            ev_patch_hdr(&f.s, 0, set_grade_unavailable);
        fx_stats(&f, 1); fx_exp(&f, 1, 1, 100);

        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        if (cases[i].expected_kind == C30E_V_FK_NONE) {
            CHECK(!has_finding(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE) &&
                  !has_finding(&r, C30E_V_FK_TEMPORAL_COVERAGE_MISSING),
                  cases[i].name);
        } else {
            const c30e_v_finding *finding =
                finding_of(&r, cases[i].expected_kind);
            CHECK(finding != NULL &&
                  finding->severity == cases[i].expected_severity &&
                  finding->basis == cases[i].expected_basis,
                  cases[i].name);
        }
        CHECK(((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0) ==
                  (cases[i].clock_unqualified != 0),
              cases[i].name);
    }
    OK("singleton presence, evidence grade and policy remain distinct");
    return 0;
}

/* Accounting arithmetic and authority: conservation is implemented in E2.2e M3
 * and qualified when all applicable equations balance under accounting
 * authority; it remains fail-closed (unqualified) otherwise. */
static int v116(void) {
    begin("v116 accounting arithmetic and authority");
    for (unsigned scenario = 0; scenario < 12; ++scenario) {
        fixture f; fx_init(&f);
        f.p.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
        f.pv.accounting_counters_trusted = 1;
        f.pv.accounting_scope_established = 1;
        f.pv.accounting_capture_coherent = 1;
        f.pv.accounting_no_counter_wrap = 1;
        f.pv.snapshot_kind = C30E_V_SNAPSHOT_QUIESCENT;
        switch (scenario) {
            case 1: f.st.attempted = 1; break;
            case 2: f.st.abandoned = 1; break;
            case 3: f.st.pending = 1; break;
            case 4: f.st.registrations_attempted = 1; break;
            case 5: f.st.accepted = UINT64_MAX; f.st.dropped_invalid = 1; break;
            case 6: f.st.committed = UINT64_MAX; f.st.abandoned = 1; break;
            case 7: f.st.collected = UINT64_MAX; f.st.pending = 1; break;
            case 8: f.st.registrations = UINT64_MAX; f.st.dropped_admission = 1; break;
            case 9: f.pv.accounting_capture_coherent = 0; f.st.attempted = 1; break;
            case 10: f.pv.accounting_no_counter_wrap = 0; f.st.attempted = 1; break;
            case 11: f.pv.snapshot_kind = C30E_V_SNAPSHOT_LIVE;
                     f.st.attempted = 1; break;
            default: break;
        }
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        if (scenario == 0) {
            for (unsigned j = 0; j < 4; ++j)
                CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_BALANCED,
                      "each balanced equation is evaluated");
        } else if (scenario <= 4) {
            CHECK(r.accounting[scenario - 1].result ==
                  C30E_V_ACCOUNT_RESULT_CONTRADICTION,
                  "each equation detects its own discrepancy");
            CHECK(r.accounting[scenario - 1].discrepancy == 1,
                  "discrepancy is unsigned and exact");
        } else if (scenario <= 8) {
            CHECK(r.accounting[scenario - 5].result ==
                  C30E_V_ACCOUNT_RESULT_OVERFLOW,
                  "each equation checks addition overflow");
        } else {
            for (unsigned j = 0; j < 4; ++j)
                CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
                      "incoherent capture never establishes contradiction");
        }
        if (scenario == 0) {
            CHECK((r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) == 0,
                  "balanced authority-backed conservation qualifies the dimension");
        } else {
            CHECK((r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) != 0,
                  "unfinished conservation remains fail-closed");
        }
        CHECK(!r.completeness_established, "completeness stays unqualified");
        CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN, "eligibility stays unknown");
    }
    OK("independent checked equations require explicit capture authority");
    return 0;
}

/* ---- E2.2e M1 accounting regressions (v117-v132) -------------------------- */

/* Base accounting fixture: fully authorized FINAL snapshot, zero counters. */
static void fx_account_base(fixture *f) {
    fx_init(f);
    f->p.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    f->pv.accounting_counters_trusted = 1;
    f->pv.accounting_scope_established = 1;
    f->pv.accounting_capture_coherent = 1;
    f->pv.accounting_no_counter_wrap = 1;
    f->pv.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    fx_stats(f, 0);
}

static int eq_balanced(const c30e_v_report *r, unsigned equation) {
    return r->accounting[equation].result == C30E_V_ACCOUNT_RESULT_BALANCED;
}

static int eq_result(const c30e_v_report *r, unsigned equation,
                     uint8_t want) {
    return r->accounting[equation].result == want;
}

static int v117(void) {
    begin("v117 all four conservation equations balanced");
    /* Scenario 0: balanced nonzero trace, default policy (E5 not imposed). */
    {
        fixture f; fx_account_base(&f);
        f.pv.empty_expectations_declared = 1; /* declared independent empty set */
        fx_stats(&f, 7);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        for (unsigned j = 0; j < 4; ++j)
            CHECK(eq_balanced(&r, j), "E1-E4 balanced");
        CHECK(r.accounting[4].result == C30E_V_ACCOUNT_RESULT_NONE,
              "E5 not imposed without drop-epoch policy");
        CHECK(count_findings(&r, C30E_V_FK_CONSERVATION_BALANCED) == 4u,
              "one BALANCED finding per equation");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) == 0,
              "qualified conservation leaves no unqualified dimension");
        CHECK(r.implemented_dimensions_valid == 1,
              "implemented dimensions valid when conservation qualified");
    }
    /* Scenario 1: E5 imposed, drop_epoch == exact loss sum. */
    {
        fixture f; fx_account_base(&f);
        f.p.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
        f.pv.drop_epoch_scope_qualified = 1;
        f.st.attempted = 8;                    /* E1: 8 = 5 + 1 + 2 */
        f.st.accepted = f.st.committed = f.st.collected = 5;
        f.st.drop_epoch = 3;                   /* E5: 3 = 1 + 2 + 0 + 0 + 0 */
        f.st.dropped_capacity = 1; f.st.dropped_retired = 2;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        for (unsigned j = 0; j < 5; ++j)
            CHECK(eq_balanced(&r, j), "all five equations balanced");
        CHECK(has_finding_with_severity(&r, C30E_V_FK_DROP_EPOCH_BALANCED,
                                        C30E_V_SEV_INFO),
              "E5 balanced finding recorded");
    }
    OK("four conservation equations balance; E5 opt-in under policy");
    return 0;
}

static void v118_mutate_e1(fixture *f) { f->st.attempted = 8; }       /* E1: 8 vs 7 */
static void v118_mutate_e2(fixture *f) { f->st.committed = 8; f->st.collected = 8; } /* E2 */
static void v118_mutate_e3(fixture *f) { f->st.collected = 8; }       /* E3 */
static void v118_mutate_e4(fixture *f) { f->st.registrations_attempted = 8; f->st.registrations = 7; } /* E4 */

static int v118(void) {
    begin("v118 each conservation equation independently violated");
    static const struct {
        unsigned equation;
        void (*mutate)(fixture *);
    } cases[] = {
        {0, v118_mutate_e1},
        {1, v118_mutate_e2},
        {2, v118_mutate_e3},
        {3, v118_mutate_e4},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        fixture f; fx_account_base(&f);
        fx_stats(&f, 7);
        cases[i].mutate(&f);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        char tag[64];
        snprintf(tag, sizeof(tag), "equation %u detects its own discrepancy",
                 cases[i].equation + 1u);
        CHECK(eq_result(&r, cases[i].equation, C30E_V_ACCOUNT_RESULT_CONTRADICTION),
              tag);
        CHECK(r.accounting[cases[i].equation].discrepancy == 1,
              "discrepancy is exact");
        for (unsigned j = 0; j < 4; ++j)
            if (j != cases[i].equation)
                CHECK(eq_balanced(&r, j), "sibling equations stay balanced");
        CHECK(r.accounting[4].result == C30E_V_ACCOUNT_RESULT_NONE,
              "E5 untouched without policy");
    }
    OK("each equation reports its own contradiction");
    return 0;
}

static int v119(void) {
    begin("v119 multiple simultaneous conservation violations");
    fixture f; fx_account_base(&f);
    f.st.attempted = 8;  f.st.accepted = 5; f.st.dropped_capacity = 1; /* E1: 8 vs 6 */
    f.st.committed = 4;                                         /* E2: 5 vs 4 */
    f.st.collected = 2; f.st.lost = 1;                          /* E3: 4 vs 3 */
    f.st.registrations_attempted = 3; f.st.registrations = 1;   /* E4: 3 vs 2 */
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (unsigned j = 0; j < 4; ++j)
        CHECK(eq_result(&r, j, C30E_V_ACCOUNT_RESULT_CONTRADICTION),
              "all four equations contradicted");
    CHECK(count_findings(&r, C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION) == 1u &&
          count_findings(&r, C30E_V_FK_CONSERVATION_ACCEPTED_CONTRADICTION) == 1u &&
          count_findings(&r, C30E_V_FK_CONSERVATION_COMMITTED_CONTRADICTION) == 1u &&
          count_findings(&r, C30E_V_FK_CONSERVATION_REGISTRATION_CONTRADICTION) == 1u,
              "one self-identifying finding per violated equation");
    CHECK(r.classification == C30E_V_INVALID,
          "multiple decisive contradictions classify INVALID");
    OK("simultaneous violations are all reported");
    return 0;
}

static int v120(void) {
    begin("v120 checked overflow in every equation and E5");
    /* E1 overflow: accepted + dropped_invalid wraps. */
    {
        fixture f; fx_account_base(&f);
        f.st.attempted = f.st.accepted = UINT64_MAX;
        f.st.dropped_invalid = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_result(&r, 0, C30E_V_ACCOUNT_RESULT_OVERFLOW), "E1 overflow");
        CHECK(has_finding_with_severity(&r, C30E_V_FK_CONSERVATION_OVERFLOW,
                                        C30E_V_SEV_ERROR), "E1 overflow finding");
    }
    /* E2 overflow: committed + abandoned wraps. */
    {
        fixture f; fx_account_base(&f);
        f.st.attempted = f.st.accepted = f.st.committed = UINT64_MAX;
        f.st.abandoned = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_result(&r, 1, C30E_V_ACCOUNT_RESULT_OVERFLOW), "E2 overflow");
    }
    /* E3 overflow: collected + lost wraps. */
    {
        fixture f; fx_account_base(&f);
        f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = UINT64_MAX;
        f.st.lost = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_result(&r, 2, C30E_V_ACCOUNT_RESULT_OVERFLOW), "E3 overflow");
    }
    /* E4 overflow: registrations + dropped_admission wraps. */
    {
        fixture f; fx_account_base(&f);
        f.st.registrations = UINT64_MAX;
        f.st.dropped_admission = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_result(&r, 3, C30E_V_ACCOUNT_RESULT_OVERFLOW), "E4 overflow");
    }
    /* E5 overflow: shared terms overflow both E1 and E5 together. */
    {
        fixture f; fx_account_base(&f);
        f.p.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
        f.pv.drop_epoch_scope_qualified = 1;
        f.st.dropped_capacity = UINT64_MAX;
        f.st.dropped_retired = 1;
        f.st.drop_epoch = UINT64_MAX;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_result(&r, 4, C30E_V_ACCOUNT_RESULT_OVERFLOW), "E5 overflow");
        CHECK(eq_result(&r, 0, C30E_V_ACCOUNT_RESULT_OVERFLOW),
              "E1 shares the overflowing term set");
        CHECK(has_finding_with_severity(&r, C30E_V_FK_DROP_EPOCH_OVERFLOW,
                                        C30E_V_SEV_ERROR), "E5 overflow finding");
    }
    OK("checked addition overflow is reported per equation, never wrapped");
    return 0;
}

static int v121(void) {
    begin("v121 UINT64 boundaries");
    /* Balanced at the boundary: no addition overflow at UINT64_MAX. */
    {
        fixture f; fx_account_base(&f);
        f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = UINT64_MAX;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        for (unsigned j = 0; j < 4; ++j)
            CHECK(eq_balanced(&r, j), "boundary-balanced equations stay balanced");
    }
    /* Exact checked subtraction at the boundary: no underflow. */
    {
        fixture f; fx_account_base(&f);
        f.st.attempted = UINT64_MAX;
        f.st.accepted = UINT64_MAX - 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_result(&r, 0, C30E_V_ACCOUNT_RESULT_CONTRADICTION), "E1 boundary contradiction");
        CHECK(r.accounting[0].discrepancy == 1, "exact discrepancy at boundary");
    }
    OK("UINT64 boundaries are handled by checked arithmetic");
    return 0;
}

static void v122_untrusted(fixture *f) { f->pv.accounting_counters_trusted = 0; }
static void v122_scope(fixture *f) { f->pv.accounting_scope_established = 0; }
static void v122_coherent(fixture *f) { f->pv.accounting_capture_coherent = 0; }
static void v122_wrap(fixture *f) { f->pv.accounting_no_counter_wrap = 0; }

static int v122(void) {
    begin("v122 balanced counters with unqualified provenance");
    static const struct {
        const char *name;
        void (*weaken)(fixture *);
    } cases[] = {
        {"counters untrusted", v122_untrusted},
        {"scope not established", v122_scope},
        {"capture incoherent", v122_coherent},
        {"recorder wrap unproven", v122_wrap},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        fixture f; fx_account_base(&f);
        fx_stats(&f, 11);
        cases[i].weaken(&f);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        for (unsigned j = 0; j < 5; ++j)
            CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
                  "all equations unqualified under weakened provenance");
        CHECK(has_finding(&r, C30E_V_FK_CONSERVATION_UNQUALIFIED),
              "unqualified finding recorded");
        CHECK(!has_finding(&r, C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION) &&
              !has_finding(&r, C30E_V_FK_CONSERVATION_ACCEPTED_CONTRADICTION) &&
              !has_finding(&r, C30E_V_FK_CONSERVATION_COMMITTED_CONTRADICTION) &&
              !has_finding(&r, C30E_V_FK_CONSERVATION_REGISTRATION_CONTRADICTION),
              "no contradiction from unqualified evidence");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) != 0 &&
              !r.completeness_established &&
              r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
              "fail-closed state preserved");
    }
    OK("balanced arithmetic never establishes authority without provenance");
    return 0;
}

static int v123(void) {
    begin("v123 incoherent capture never yields a contradiction");
    fixture f; fx_account_base(&f);
    f.pv.accounting_capture_coherent = 0;
    f.st.attempted = 1; /* E1 would contradict: 1 vs 0 */
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (unsigned j = 0; j < 5; ++j)
        CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
              "incoherent capture unqualifies every equation");
    CHECK(!has_finding(&r, C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION),
          "no definitive contradiction from incoherent capture");
    OK("incoherent capture stays unqualified, never authoritative");
    return 0;
}

static int v124(void) {
    begin("v124 unknown recorder-side counter wrap");
    fixture f; fx_account_base(&f);
    f.pv.accounting_no_counter_wrap = 0;
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 4;
    f.st.dropped_capacity = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (unsigned j = 0; j < 5; ++j)
        CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
              "wrap-unproven unqualifies every equation");
    CHECK(has_finding(&r, C30E_V_FK_CONSERVATION_UNQUALIFIED),
          "unqualified finding recorded");
    CHECK(!has_finding(&r, C30E_V_FK_CONSERVATION_OVERFLOW),
          "no overflow claim without wrap authority");
    OK("unknown recorder-side wrap keeps accounting unqualified");
    return 0;
}

static int v125(void) {
    begin("v125 LIVE snapshot discrepancies are unqualified");
    fixture f; fx_account_base(&f);
    f.pv.snapshot_kind = C30E_V_SNAPSHOT_LIVE;
    f.st.attempted = 3; f.st.accepted = 2; /* E1 would contradict */
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (unsigned j = 0; j < 5; ++j)
        CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
              "LIVE snapshot unqualifies every equation");
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_LIVE),
          "LIVE snapshot finding recorded");
    CHECK(!has_finding(&r, C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION),
          "no definitive contradiction from a LIVE snapshot");
    OK("LIVE evidence cannot establish accounting success or corruption");
    return 0;
}

static int v126(void) {
    begin("v126 QUIESCENT versus FINAL snapshot distinctions");
    /* QUIESCENT permits nonzero outstanding and pending. */
    {
        fixture f; fx_account_base(&f);
        f.pv.snapshot_kind = C30E_V_SNAPSHOT_QUIESCENT;
        f.st.attempted = f.st.accepted = 10;
        f.st.committed = 7; f.st.abandoned = 2; f.st.outstanding = 1;
        f.st.collected = 7; f.st.pending = 0;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_balanced(&r, 1), "QUIESCENT E2 balances with outstanding");
        CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_QUIESCENT),
              "QUIESCENT finding recorded");
        CHECK(!has_finding(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT),
              "no FINAL conflict for QUIESCENT snapshot");
    }
    /* FINAL with a clean settled state: no conflict. */
    {
        fixture f; fx_account_base(&f);
        f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 6;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(!has_finding(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT),
              "settled FINAL snapshot has no state conflict");
    }
    /* FINAL with outstanding reservations: decisive state conflict. */
    {
        fixture f; fx_account_base(&f);
        f.st.outstanding = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT,
                                        C30E_V_SEV_ERROR),
              "FINAL snapshot with outstanding reservations conflicts");
        CHECK(finding_of(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT)->detail == 1u,
              "conflict detail records outstanding bit");
        CHECK(r.classification == C30E_V_INVALID,
              "FINAL state conflict classifies INVALID");
    }
    /* FINAL with pending slots: conflict. */
    {
        fixture f; fx_account_base(&f);
        f.st.pending = 1;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding_with_severity(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT,
                                        C30E_V_SEV_ERROR),
              "FINAL snapshot with pending slots conflicts");
        CHECK(finding_of(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT)->detail == 2u,
              "conflict detail records pending bit");
    }
    OK("QUIESCENT admits unsettled state; FINAL enforces the recorder invariant");
    return 0;
}

static int v127(void) {
    begin("v127 control counters are excluded from conservation equations");
    fixture f; fx_account_base(&f);
    fx_stats(&f, 5);
    f.st.owner_violations = 3;
    f.st.shutdown_refusals = 2;
    f.st.dropped_allocation = 7;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (unsigned j = 0; j < 4; ++j)
        CHECK(eq_balanced(&r, j), "equations stay balanced with control activity");
    CHECK(r.accounting[4].result == C30E_V_ACCOUNT_RESULT_NONE,
          "E5 not imposed without policy");
    CHECK(has_finding(&r, C30E_V_FK_COUNTER_CATEGORY_OUT_OF_BAND),
          "out-of-band control activity recorded");
    CHECK(finding_of(&r, C30E_V_FK_COUNTER_CATEGORY_OUT_OF_BAND)->detail == 7u,
          "control detail bits: allocation|violation|refusal");
    CHECK(!has_finding(&r, C30E_V_FK_REGISTRATION_LOSS) &&
          !has_finding(&r, C30E_V_FK_LOSS_CATEGORY_DETAIL),
          "no loss findings from pure control counters");
    CHECK(!has_finding(&r, C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION),
          "control counters never contradict conservation");
    OK("control-category counters stay out of the accounting equations");
    return 0;
}

static int v128(void) {
    begin("v128 registration admission failure versus event loss");
    /* Admission failure balances in E4 and is invisible to E1. */
    {
        fixture f; fx_account_base(&f);
        f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 10;
        f.st.registrations_attempted = 15;
        f.st.registrations = 10;
        f.st.dropped_admission = 5;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        for (unsigned j = 0; j < 4; ++j)
            CHECK(eq_balanced(&r, j), "E1-E3 ignore admission failure; E4 balances");
        CHECK(has_finding(&r, C30E_V_FK_REGISTRATION_LOSS),
              "registration loss finding recorded");
        CHECK(finding_of(&r, C30E_V_FK_REGISTRATION_LOSS)->detail == 5u,
              "admission failure count in detail");
    }
    /* Unpaired admission failure is an E4 contradiction, not emission loss. */
    {
        fixture f; fx_account_base(&f);
        f.st.registrations_attempted = 1;
        f.st.registrations = 1;
        f.st.dropped_admission = 5;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_result(&r, 3, C30E_V_ACCOUNT_RESULT_CONTRADICTION),
              "E4 contradiction for unpaired admission failure");
        CHECK(r.accounting[3].discrepancy == 5, "exact admission discrepancy");
        CHECK(eq_balanced(&r, 0) && eq_balanced(&r, 1) && eq_balanced(&r, 2),
              "E1-E3 unaffected by registration category");
    }
    OK("registration admission failure is an E4 category, distinct from event loss");
    return 0;
}

static int v129(void) {
    begin("v129 abandonment and explicit discard without double counting");
    fixture f; fx_account_base(&f);
    /* Settled trace: FINAL snapshot requires outstanding==0 && pending==0.
     * E2: accepted == committed + abandoned + outstanding  (9 == 7+2+0). */
    f.st.attempted = f.st.accepted = 9;
    f.st.committed = 7; f.st.abandoned = 2; f.st.outstanding = 0;
    f.st.collected = 4; f.st.lost = 3; f.st.pending = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (unsigned j = 0; j < 4; ++j)
        CHECK(eq_balanced(&r, j), "E1-E4 balance with both loss categories");
    CHECK(has_finding(&r, C30E_V_FK_DECLARED_LOSS),
          "declared loss finding recorded");
    CHECK(finding_of(&r, C30E_V_FK_DECLARED_LOSS)->detail == 5u,
          "loss aggregate counts abandoned and lost once each");
    CHECK(has_finding(&r, C30E_V_FK_LOSS_CATEGORY_DETAIL),
          "loss category detail recorded");
    CHECK(finding_of(&r, C30E_V_FK_LOSS_CATEGORY_DETAIL)->detail == 3u,
          "category bits: abandoned|lost");
    CHECK(!has_finding(&r, C30E_V_FK_REGISTRATION_LOSS),
          "no registration loss in this scenario");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE,
          "balanced equations with real loss stay descriptively incomplete");
    OK("abandonment and explicit discard are distinct, non-double-counting categories");
    return 0;
}

static int v130(void) {
    begin("v130 full-width epoch consistency, mismatch and scope");
    /* Balanced E5. */
    {
        fixture f; fx_account_base(&f);
        f.p.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
        f.pv.drop_epoch_scope_qualified = 1;
        f.st.dropped_capacity = 1; f.st.dropped_retired = 2; f.st.lost = 3;
        f.st.drop_epoch = 6;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_balanced(&r, 4), "E5 balanced against full-width epoch");
        CHECK(has_finding_with_severity(&r, C30E_V_FK_DROP_EPOCH_BALANCED,
                                        C30E_V_SEV_INFO), "E5 balanced finding");
    }
    /* Mismatched E5. */
    {
        fixture f; fx_account_base(&f);
        f.p.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
        f.pv.drop_epoch_scope_qualified = 1;
        f.st.dropped_capacity = 1; f.st.dropped_retired = 2; f.st.lost = 3;
        f.st.drop_epoch = 7;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(eq_result(&r, 4, C30E_V_ACCOUNT_RESULT_CONTRADICTION),
              "E5 mismatch is a contradiction");
        CHECK(r.accounting[4].discrepancy == 1, "exact epoch discrepancy");
        CHECK(has_finding_with_severity(&r, C30E_V_FK_DROP_EPOCH_CONTRADICTION,
                                        C30E_V_SEV_ERROR), "E5 contradiction finding");
    }
    /* Unproven scope: E5 not imposed. */
    {
        fixture f; fx_account_base(&f);
        f.p.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
        f.st.drop_epoch = 999;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(r.accounting[4].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
              "unqualified E5 without scope qualification");
        CHECK(has_finding(&r, C30E_V_FK_DROP_EPOCH_SCOPE_UNPROVEN),
              "scope-unproven finding recorded");
        CHECK(!has_finding(&r, C30E_V_FK_DROP_EPOCH_CONTRADICTION),
              "no contradiction when E5 is not imposed");
    }
    /* Policy absent: E5 not evaluated at all. */
    {
        fixture f; fx_account_base(&f);
        f.st.drop_epoch = 999;
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(r.accounting[4].result == C30E_V_ACCOUNT_RESULT_NONE,
              "E5 NONE without drop-epoch policy");
        CHECK(!has_finding(&r, C30E_V_FK_DROP_EPOCH_BALANCED) &&
              !has_finding(&r, C30E_V_FK_DROP_EPOCH_CONTRADICTION) &&
              !has_finding(&r, C30E_V_FK_DROP_EPOCH_OVERFLOW) &&
              !has_finding(&r, C30E_V_FK_DROP_EPOCH_SCOPE_UNPROVEN),
              "no E5 findings without policy");
    }
    OK("E5 is imposed only under policy, scope and authority; mismatches contradict");
    return 0;
}

static int v131(void) {
    begin("v131 epoch arithmetic overflow at the full width");
    /* Full-width loss terms couple into E1 (dropped_capacity) and E3 (lost),
     * so an E5 term-sum overflow disturbs sibling arithmetic: nothing wraps,
     * each equation reports its own checked result. */
    fixture f; fx_account_base(&f);
    f.p.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
    f.pv.drop_epoch_scope_qualified = 1;
    f.st.lost = UINT64_MAX;        /* explicit discard at the boundary */
    f.st.dropped_capacity = 1;     /* shared with E1; 1 + UINT64_MAX overflows */
    f.st.drop_epoch = UINT64_MAX;
    f.st.committed = UINT64_MAX;   /* E3: committed == collected + lost */
    f.st.accepted = 0; f.st.attempted = 1; /* E1: 1 == 0 + dropped_capacity(1) */
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(eq_result(&r, 4, C30E_V_ACCOUNT_RESULT_OVERFLOW),
          "E5 full-width term sum overflows");
    CHECK(r.accounting[4].discrepancy == 0, "no discrepancy computed on overflow");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_DROP_EPOCH_OVERFLOW,
                                    C30E_V_SEV_ERROR),
          "E5 overflow finding recorded");
    CHECK(eq_balanced(&r, 0), "E1 balanced: attempted == accepted + dropped_capacity");
    CHECK(eq_result(&r, 2, C30E_V_ACCOUNT_RESULT_BALANCED),
          "E3 balanced: committed == collected + lost");
    CHECK(eq_balanced(&r, 3), "E4 independent of epoch terms");
    CHECK(eq_result(&r, 1, C30E_V_ACCOUNT_RESULT_CONTRADICTION),
          "E2 contradicts: committed absorbed the full-width lost counter");
    OK("full-width epoch addition overflows are checked, never wrapped");
    return 0;
}

static int v132(void) {
    begin("v132 balanced accounting with genuine evidence loss");
    fixture f; fx_account_base(&f);
    f.p.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
    f.pv.drop_epoch_scope_qualified = 1;
    f.st.attempted = 11; f.st.accepted = 10; f.st.dropped_capacity = 1; /* E1: 11 = 10+1 */
    f.st.committed = 10;                                              /* E2: 10 = 10+0+0 */
    f.st.collected = 9;  f.st.lost = 1; f.st.pending = 0;             /* E3: 10 = 9+1+0 */
    f.st.drop_epoch = 2;                                              /* E5: 2 = 1+0+0+0+1 */
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (unsigned j = 0; j < 5; ++j)
        CHECK(eq_balanced(&r, j), "all equations balance despite real loss");
    CHECK(has_finding(&r, C30E_V_FK_DECLARED_LOSS),
          "genuine loss is declared");
    CHECK(finding_of(&r, C30E_V_FK_DECLARED_LOSS)->detail == 2u,
          "declared loss aggregates dropped_capacity + lost exactly");
    CHECK(!r.completeness_established,
          "balanced accounting with evidence loss is not complete");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE,
          "loss makes the trace descriptively incomplete");
    OK("balanced arithmetic is not qualified completeness evidence");
    return 0;
}

/* ---- M2: recorder-to-evidence reconciliation (v133-v149) ------------- */

/* Fully authorized FINAL snapshot with qualified complete-cumulative
 * footage scope: reconciliation is qualified to run from this baseline. */
static void fx_recon_base(fixture *f) {
    fx_account_base(f);
    f->pv.footage_scope_qualified = 1;
    f->p.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;
}

static int v133(void) {  /* qualified complete footage, collected == admitted */
    begin("v133 qualified complete footage with matching collected count");
    fixture f; fx_recon_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_BALANCED,
                                    C30E_V_SEV_INFO),
          "matching collected and admitted counts reconcile balanced");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "no contradiction when counts match");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_SCOPE_UNPROVEN) &&
          !has_finding(&r, C30E_V_FK_RECONCILIATION_IDENTITY_UNPROVEN),
          "no unqualified reconciliation findings");
    OK("qualified complete footage with matching counts reconciles balanced");
    return 0;
}

static int v134(void) {  /* qualified complete footage, admitted < collected */
    begin("v134 qualified complete footage with fewer admitted identities");
    fixture f; fx_recon_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);   /* admitted */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);   /* duplicate identity -> rejected */
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 2;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(eq_balanced(&r, 0) && eq_balanced(&r, 1) &&
          eq_balanced(&r, 2) && eq_balanced(&r, 3),
          "accounting stays balanced when rejected record is not admission");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION,
                                    C30E_V_SEV_WARNING),
          "fewer admitted identities than collected contradicts");
    CHECK(finding_of(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION)->detail == 1u,
          "discrepancy is collected minus admitted (1)");
    OK("qualified complete footage with missing admitted identities contradicts");
    return 0;
}

static int v135(void) {  /* qualified complete footage, admitted > collected */
    begin("v135 qualified complete footage with excess admitted identities");
    fixture f; fx_recon_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 2, 2, 200, C30E_EV_TASK, 0);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION,
                                    C30E_V_SEV_WARNING),
          "excess admitted identities contradict collected count");
    CHECK(finding_of(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION)->detail == 1u,
          "discrepancy is admitted minus collected (1)");
    OK("excess admitted identities always contradict");
    return 0;
}

static int v136(void) {  /* declared subset, admitted < collected -> balanced */
    begin("v136 declared subset with fewer admitted than collected is balanced");
    fixture f; fx_recon_base(&f);
    f.p.footage_scope = C30E_V_FOOTAGE_SCOPE_DECLARED_SUBSET;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);   /* admitted */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);   /* duplicate identity -> rejected */
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 2;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_BALANCED,
                                    C30E_V_SEV_INFO),
          "declared subset with admitted < collected reconciles balanced");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "declared subset below collected is not a recorder contradiction");
    OK("DECLARED_SUBSET with admitted < collected is balanced, not contradictory");
    return 0;
}

static int v137(void) {  /* unknown footage scope */
    begin("v137 unknown footage scope unproves reconciliation");
    fixture f; fx_account_base(&f);   /* footage_scope stays UNKNOWN */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding_with_severity(&r, C30E_V_FK_FOOTAGE_SCOPE_UNKNOWN,
                                    C30E_V_SEV_WARNING),
          "unknown footage scope is explicit");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED) &&
          !has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "no reconciliation result without scope authority");
    OK("unknown footage scope yields FK_FOOTAGE_SCOPE_UNKNOWN, no verdict");
    return 0;
}

static int v138(void) {  /* footage scope declared but scope not qualified */
    begin("v138 malformed footage-provenance qualification leaves scope unproven");
    fixture f; fx_recon_base(&f);
    f.pv.footage_scope_qualified = 0;   /* scope declared, not qualified */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_RECONCILIATION_SCOPE_UNPROVEN),
          "unqualified footage scope leaves reconciliation unproven");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_IDENTITY_UNPROVEN),
          "accounting authority remains established when only scope is unqualified");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED) &&
          !has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "no reconciliation verdict without footage-scope authority");
    OK("malformed footage provenance → SCOPE_UNPROVEN, no verdict");
    return 0;
}

static int v139(void) {  /* missing provenance entirely */
    begin("v139 missing footage provenance unproves scope and identity");
    fixture f; fx_recon_base(&f);
    f.pv.version = 0;   /* provenance unusable */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_IDENTITY_UNPROVEN,
                                    C30E_V_SEV_WARNING),
          "missing provenance leaves accounting identity unproven");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_SCOPE_UNPROVEN),
          "scope is not reported separately when identity is unproven");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED) &&
          !has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "no reconciliation verdict without provenance");
    OK("missing footage provenance → IDENTITY_UNPROVEN, no verdict");
    return 0;
}

static int v140(void) {  /* accounting authority unestablished */
    begin("v140 accounting authority unestablished unproves reconciliation");
    fixture f; fx_recon_base(&f);
    f.pv.accounting_scope_established = 0;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_IDENTITY_UNPROVEN,
                                    C30E_V_SEV_WARNING),
          "authority unestablished unproves identity reconciliation");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED) &&
          !has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "no reconciliation verdict without accounting authority");
    OK("accounting authority unestablished → IDENTITY_UNPROVEN, no verdict");
    return 0;
}

static int v141(void) {  /* LIVE snapshot, numerically matching counts */
    begin("v141 LIVE snapshot with matching counts is unqualified");
    fixture f; fx_recon_base(&f);
    f.pv.snapshot_kind = C30E_V_SNAPSHOT_LIVE;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_IDENTITY_UNPROVEN,
                                    C30E_V_SEV_WARNING),
          "LIVE snapshot does not establish authority even with matching counts");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED),
          "LIVE snapshot cannot yield a balanced reconciliation verdict");
    OK("LIVE snapshot with matching counts stays unqualified");
    return 0;
}

static int v142(void) {  /* matching raw count with rejected duplicate identities */
    begin("v142 matching raw count with duplicate identities does not reconcile");
    fixture f; fx_recon_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);   /* identical duplicate */
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 2;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_KEY),
          "duplicate observation is retained as a diagnostic fact");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION,
                                    C30E_V_SEV_WARNING),
          "admitted identities (1) below collected (2) contradict");
    CHECK(finding_of(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION)->detail == 1u,
          "discrepancy excludes the rejected duplicate");
    for (unsigned j = 0; j < 4; ++j)
        CHECK(eq_balanced(&r, j),
              "raw counter equations balance despite missing unique identity");
    OK("raw count match containing rejected/duplicate identities contradicts");
    return 0;
}

static int v143(void) {  /* declared emission loss excluded from reconciliation */
    begin("v143 declared emission loss excluded from reconciliation");
    fixture f; fx_recon_base(&f);
    /* No events collected; one emission dropped as invalid at admission. */
    f.st.attempted = 1; f.st.dropped_invalid = 1;
    f.st.accepted = 0; f.st.committed = 0; f.st.collected = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (unsigned j = 0; j < 4; ++j)
        CHECK(eq_balanced(&r, j), "all equations balance with declared loss");
    CHECK(has_finding(&r, C30E_V_FK_DECLARED_LOSS),
          "drop_invalid is declared loss");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_BALANCED,
                                    C30E_V_SEV_INFO),
          "collected == admitted (0 == 0) reconciles despite declared loss");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "declared loss is not a reconciliation contradiction");
    OK("control-counter drop excluded; declared loss coexists with balanced reconciliation");
    return 0;
}

static int v144(void) {  /* balanced accounting, incomplete (unknown) footage */
    begin("v144 balanced accounting with incomplete footage scope");
    fixture f; fx_account_base(&f);   /* footage UNKNOWN, authority established */
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 2, 2, 200, C30E_EV_TASK, 0);
    ev_add(&f.s, 3, 3, 300, C30E_EV_TASK, 0);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 3;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    for (unsigned j = 0; j < 4; ++j)
        CHECK(eq_balanced(&r, j), "equation balanced");
    CHECK(has_finding(&r, C30E_V_FK_FOOTAGE_SCOPE_UNKNOWN),
          "incomplete footage scope is explicit");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED) &&
          !has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "no reconciliation verdict without footage-scope authority");
    OK("balanced accounting with incomplete footage stays unqualified");
    return 0;
}

static int v145(void) {  /* complete independent expectations satisfied */
    begin("v145 complete independent expectations satisfied by admitted identities");
    fixture f; fx_recon_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_MISSING),
          "admitted identity satisfies the independent expectation");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_UNEXPECTED),
          "no unexpected admitted identities");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_BALANCED,
                                    C30E_V_SEV_INFO),
          "reconciliation balanced with satisfied expectations");
    OK("complete expectations: no missing, no unexpected, reconciliation balanced");
    return 0;
}

static int v146(void) {  /* partial expectations: missing vs unexpected */
    begin("v146 partial expectations tracked independently");
    fixture f; fx_recon_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&f.s, 2, 2, 200, C30E_EV_TASK, 0);
    fx_exp(&f, 1, 1, 100);            /* only the first is expected */
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 2;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_MISSING),
          "expected identity present among admitted events");
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_UNEXPECTED),
          "admitted identity outside expectation set is unexpected");
    OK("partial expectations: missing and unexpected reported independently");
    return 0;
}

static int v147(void) {  /* rejected identity cannot satisfy expectation */
    begin("v147 rejected identity cannot satisfy an expectation");
    fixture f; fx_recon_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    ((c30e_cctv_event *)f.s.data[0])->task.task_state = 255; /* invalid state -> rejected */
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_MISSING),
          "rejected identity leaves its expectation missing");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_UNEXPECTED),
          "rejected record is not unexpected evidence");
    OK("rejected/ambiguous identity cannot satisfy an expectation");
    return 0;
}

static int v148(void) {  /* weak expectation provenance */
    begin("v148 weak expectation provenance is explicit");
    fixture f; fx_recon_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    fx_exp(&f, 1, 1, 100);
    f.pv.expectations_independent = 0;   /* weak provenance */
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_PROVENANCE_WEAK),
          "weak provenance declared for expectations");
    CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_MISSING),
          "expectation matching still runs under weak provenance");
    OK("weak expectation provenance is explicit, not independent coverage");
    return 0;
}

static int v149(void) {  /* contradictory empty declarations */
    begin("v149 contradictory empty expectation declarations");
    fixture f; fx_recon_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    fx_exp(&f, 1, 1, 100);
    f.pv.empty_expectations_declared = 1;
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(has_finding(&r, C30E_V_FK_EMPTY_EXPECTATIONS_CONFLICT),
          "expectations present and declared empty contradict");
    OK("contradictory empty declarations are detected");
    return 0;
}

/* Fully qualified, controlled positive basis for M3 completeness fixtures. */
static void fx_gate_base(fixture *f) {
    fx_recon_base(f);
    ev_add(&f->s, 1, 1, 100, C30E_EV_TASK, 0);
    f->st.attempted = f->st.accepted = f->st.committed = f->st.collected = 1;
}

static c30e_v_status m4_validate(const c30e_v_input *input,
                                 c30e_v_report *report) {
    c30e_v_status status = (c30e_v_validate)(input, report);
    size_t complete_findings = 0;
    for (size_t i = 0; i < report->findings_written; ++i)
        if (report->findings[i].kind == C30E_V_FK_EVIDENCE_COMPLETE &&
            report->findings[i].severity == C30E_V_SEV_INFO)
            complete_findings++;

    int is_complete =
        report->classification == C30E_V_COMPLETE_FOR_PROFILE;
    int coherent = report->analysis_eligibility == C30E_V_ELIG_UNKNOWN &&
        report->completeness_established == (uint8_t)is_complete &&
        complete_findings == (size_t)is_complete;
    if (is_complete)
        coherent = coherent && status == C30E_V_OK &&
            report->implemented_dimensions_valid &&
            report->dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
            report->dimensions_interrupted == 0 &&
            (report->unqualified_dimensions &
             C30E_V_IMPLEMENTED_DIMENSIONS) == 0 &&
            !report->findings_truncated;
    if (!coherent) {
        fprintf(stderr,
                "  FAIL: M4 decision coherence status=%u class=%u complete=%u "
                "complete_findings=%zu evaluated=%u interrupted=%u "
                "unqualified=%u valid=%u truncated=%u eligibility=%u\n",
                (unsigned)status, report->classification,
                report->completeness_established, complete_findings,
                report->dimensions_evaluated, report->dimensions_interrupted,
                report->unqualified_dimensions,
                report->implemented_dimensions_valid,
                report->findings_truncated, report->analysis_eligibility);
        g_fail++;
    }
    return status;
}

#define c30e_v_validate m4_validate

static int v150(void) {  /* genuinely qualified nonempty COMPLETE_FOR_PROFILE */
    begin("v150 qualified nonempty complete for profile");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "api status OK");
    CHECK(r.completeness_established == 1, "completeness established");
    CHECK(r.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "classification COMPLETE_FOR_PROFILE");
    CHECK(r.implemented_dimensions_valid == 1, "implemented dimensions valid");
    CHECK(r.unqualified_dimensions == 0, "no unqualified dimensions");
    CHECK(r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS,
          "all dimensions evaluated");
    CHECK(r.dimensions_interrupted == 0, "no dimensions interrupted");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_EVIDENCE_COMPLETE,
                                    C30E_V_SEV_INFO),
          "positive evidence-complete finding");
    CHECK(count_findings(&r, C30E_V_FK_CONSERVATION_BALANCED) == 4u,
          "all four equations balanced");
    CHECK(eq_result(&r, 0, C30E_V_ACCOUNT_RESULT_BALANCED) &&
              eq_result(&r, 1, C30E_V_ACCOUNT_RESULT_BALANCED) &&
              eq_result(&r, 2, C30E_V_ACCOUNT_RESULT_BALANCED) &&
              eq_result(&r, 3, C30E_V_ACCOUNT_RESULT_BALANCED),
          "equation results BALANCED");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_BALANCED,
                                    C30E_V_SEV_INFO),
          "qualified reconciliation balanced");
    OK("gate opens on genuine positive evidence");
    return 0;
}

static int v151(void) {  /* empty trace, qualified zero accounting, complete coverage */
    begin("v151 empty trace qualified zero accounting complete coverage");
    fixture f; fx_recon_base(&f);
    f.pv.empty_expectations_declared = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "api status OK");
    CHECK(r.completeness_established == 1, "completeness established");
    CHECK(r.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "classification COMPLETE_FOR_PROFILE");
    CHECK(count_findings(&r, C30E_V_FK_CONSERVATION_BALANCED) == 4u,
          "four equations BALANCED at zero");
    for (size_t j = 0; j < 4; j++)
        CHECK(eq_result(&r, j, C30E_V_ACCOUNT_RESULT_BALANCED),
              "equation result BALANCED");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_BALANCED,
                                    C30E_V_SEV_INFO),
          "qualified reconciliation balanced at zero");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_EVIDENCE_COMPLETE,
                                    C30E_V_SEV_INFO),
          "positive evidence-complete finding");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    OK("empty trace with qualified zero accounting qualifies");
    return 0;
}

static int v152(void) {  /* QUIESCENT-cutoff completeness bounded to declared scope */
    begin("v152 quiescent cutoff completeness bounded to declared scope");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.pv.snapshot_kind = C30E_V_SNAPSHOT_QUIESCENT;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "api status OK");
    CHECK(r.completeness_established == 1, "completeness established");
    CHECK(r.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "classification COMPLETE_FOR_PROFILE");
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_QUIESCENT),
          "QUIESCENT snapshot finding recorded");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_EVIDENCE_COMPLETE,
                                    C30E_V_SEV_INFO),
          "positive evidence-complete finding");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    OK("QUIESCENT snapshot supports completeness at declared cutoff");
    return 0;
}

static int v153(void) {  /* E1 contradiction -> INVALID */
    begin("v153 E1 attempted vs accepted+dropped contradiction");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = 8;
    f.st.accepted = 5;
    f.st.dropped_capacity = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "api status OK");
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INVALID, "classification INVALID");
    CHECK(eq_result(&r, 0, C30E_V_ACCOUNT_RESULT_CONTRADICTION),
          "E1 result CONTRADICTION");
    CHECK(r.accounting[0].discrepancy == 2u, "E1 discrepancy 2");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION,
                                    C30E_V_SEV_ERROR),
          "decisive attempted contradiction finding");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    OK("decisive equation contradiction yields INVALID without completeness");
    return 0;
}

static int v154(void) {  /* checked arithmetic overflow -> INVALID */
    begin("v154 checked arithmetic overflow in conservation equation");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = UINT64_MAX;
    f.st.accepted = UINT64_MAX;
    f.st.dropped_invalid = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INVALID, "classification INVALID");
    CHECK(eq_result(&r, 0, C30E_V_ACCOUNT_RESULT_OVERFLOW),
          "E1 result OVERFLOW");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_CONSERVATION_OVERFLOW,
                                    C30E_V_SEV_ERROR),
          "decisive overflow finding");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    OK("checked overflow blocks completeness and produces INVALID");
    return 0;
}

static int v155(void) {  /* counters not trusted -> conservation unqualified */
    begin("v155 accounting counters untrusted");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.pv.accounting_counters_trusted = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INDETERMINATE,
          "classification INDETERMINATE");
    CHECK(r.unqualified_dimensions & C30E_V_DIM_CONSERVATION,
          "conservation bit in unqualified mask");
    CHECK(r.implemented_dimensions_valid == 0,
          "aggregate validity fails when conservation is unqualified");
    for (size_t j = 0; j < 4; j++)
        CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
              "equation UNQUALIFIED");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_CONSERVATION_UNQUALIFIED,
                                    C30E_V_SEV_WARNING),
          "conservation unqualified finding");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_TRACE_COMPLETION_UNQUALIFIED,
                                    C30E_V_SEV_INFO),
          "trace completion unqualified finding");
    OK("untrusted counters leave conservation unqualified and completeness closed");
    return 0;
}

static int v156(void) {  /* incoherent counter capture -> conservation unqualified */
    begin("v156 incoherent counter capture");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.pv.accounting_capture_coherent = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INDETERMINATE, "classification INDETERMINATE");
    CHECK(r.unqualified_dimensions & C30E_V_DIM_CONSERVATION,
          "conservation bit in unqualified mask");
    CHECK(r.implemented_dimensions_valid == 0,
          "aggregate validity fails when conservation is unqualified");
    for (size_t j = 0; j < 4; j++)
        CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
              "equation UNQUALIFIED");
    OK("incoherent capture disqualifies conservation qualification");
    return 0;
}

static int v157(void) {  /* unknown recorder-side counter wrap -> conservation unqualified */
    begin("v157 unknown recorder-side counter wrap");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.pv.accounting_no_counter_wrap = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INDETERMINATE, "classification INDETERMINATE");
    CHECK(r.unqualified_dimensions & C30E_V_DIM_CONSERVATION,
          "conservation bit in unqualified mask");
    CHECK(r.implemented_dimensions_valid == 0,
          "aggregate validity fails when conservation is unqualified");
    OK("unknown wrap leaves conservation unqualified without blaming a drop category");
    return 0;
}

static int v158(void) {  /* mismatched stats/snapshot run binding -> authority absent */
    begin("v158 stats run binding mismatch");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    memcpy(f.st_run, g_other, sizeof(f.st_run));
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INVALID, "classification INVALID");
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_RUN_MISMATCH),
           "snapshot run mismatch finding");
    CHECK(r.unqualified_dimensions & C30E_V_DIM_CONSERVATION,
          "conservation bit in unqualified mask");
    for (size_t j = 0; j < 4; j++)
        CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
              "equation UNQUALIFIED");
    OK("mismatched run binding denies accounting authority");
    return 0;
}

static int v159(void) {  /* LIVE snapshot cannot establish completeness */
    begin("v159 live snapshot discrepancies deny finality");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.pv.snapshot_kind = C30E_V_SNAPSHOT_LIVE;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INDETERMINATE, "classification INDETERMINATE");
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_LIVE), "LIVE snapshot finding");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED),
          "no qualified reconciliation on LIVE snapshot");
    CHECK(r.unqualified_dimensions & C30E_V_DIM_CONSERVATION,
          "conservation bit in unqualified mask");
    OK("LIVE snapshot never establishes completeness even when balanced");
    return 0;
}

static int v160(void) {  /* FINAL snapshot with outstanding reservations -> INVALID */
    begin("v160 final snapshot outstanding reservations");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = f.st.accepted = 2;
    f.st.committed = f.st.collected = 1;
    f.st.outstanding = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INVALID, "classification INVALID");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT,
                                    C30E_V_SEV_ERROR),
          "decisive outstanding-reservation conflict");
    for (unsigned j = 0; j < 4; ++j)
        CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
              "inconsistent FINAL snapshot cannot qualify balanced equations");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) != 0 &&
              !r.implemented_dimensions_valid &&
              !has_finding(&r, C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION),
          "FINAL-state conflict unqualifies conservation without equation corruption");
    OK("outstanding reservations contradict FINAL snapshot finality");
    return 0;
}

static int v161(void) {  /* FINAL snapshot with pending committed events -> INVALID */
    begin("v161 final snapshot pending committed events");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = f.st.accepted = f.st.committed = 2;
    f.st.collected = 1;
    f.st.pending = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INVALID, "classification INVALID");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT,
                                    C30E_V_SEV_ERROR),
          "decisive pending-committed conflict");
    for (unsigned j = 0; j < 4; ++j)
        CHECK(r.accounting[j].result == C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
              "inconsistent FINAL snapshot cannot qualify balanced equations");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) != 0 &&
              !r.implemented_dimensions_valid &&
              !has_finding(&r, C30E_V_FK_CONSERVATION_COMMITTED_CONTRADICTION),
          "FINAL-state conflict unqualifies conservation without equation corruption");
    OK("pending committed events contradict FINAL snapshot finality");
    return 0;
}

static int v162(void) {  /* declared recorder loss, balanced equations -> DESCRIPTIVE_INCOMPLETE */
    begin("v162 declared recorder loss with balanced equations");
    fixture f; fx_recon_base(&f);
    f.st.attempted = 1;
    f.st.accepted = 0;
    f.st.committed = 0;
    f.st.collected = 0;
    f.st.dropped_invalid = 1;
    f.p.drop_epoch_policy = C30E_V_DROP_EPOCH_CONSISTENCY;
    f.pv.drop_epoch_scope_qualified = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "api status OK");
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE,
          "classification DESCRIPTIVE_INCOMPLETE");
    for (size_t j = 0; j < 4; j++)
        CHECK(eq_result(&r, j, C30E_V_ACCOUNT_RESULT_BALANCED),
              "equation BALANCED");
    CHECK(has_finding(&r, C30E_V_FK_DECLARED_LOSS),
          "declared loss finding present");
    OK("balanced accounting can coexist with declared recorder loss; no completeness");
    return 0;
}

static int v163(void) {  /* qualified complete footage, admitted != collected */
    begin("v163 qualified complete footage count mismatch");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 2;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INDETERMINATE, "classification INDETERMINATE");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION,
                                    C30E_V_SEV_WARNING),
          "qualified reconciliation contradiction");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED),
          "no balanced reconciliation on mismatch");
    for (unsigned j = 0; j < 4; ++j)
        CHECK(eq_balanced(&r, j),
              "count reconciliation fails independently of balanced accounting");
    OK("qualified count mismatch blocks completeness while equations stay balanced");
    return 0;
}

static int v164(void) {  /* balanced declared subset + matching expectations still incomplete */
    begin("v164 balanced declared subset cannot qualify completeness");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.p.footage_scope = C30E_V_FOOTAGE_SCOPE_DECLARED_SUBSET;
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 2;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INDETERMINATE, "classification INDETERMINATE");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_BALANCED,
                                    C30E_V_SEV_INFO),
          "subset reconciliation reported balanced");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "declared-subset shortfall is not a contradiction");
    for (unsigned j = 0; j < 4; ++j)
        CHECK(eq_balanced(&r, j),
              "all conservation equations balance for the declared subset");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) == 0 &&
              !r.completeness_established,
          "balanced conservation does not turn a subset into completeness");
    OK("balanced declared subset + matching expectations do not establish completeness");
    return 0;
}

static int v165(void) {  /* unknown footage scope */
    begin("v165 unknown footage scope");
    fixture f; fx_account_base(&f);
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_FOOTAGE_SCOPE_UNKNOWN,
                                    C30E_V_SEV_WARNING),
          "unknown footage scope finding");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED) &&
              !has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "no reconciliation findings without footage authority");
    OK("unknown footage scope leaves reconciliation and completeness unqualified");
    return 0;
}

static int v166(void) {  /* declared scope not provenance-qualified */
    begin("v166 footage scope declared but unqualified");
    fixture f; fx_recon_base(&f);
    f.pv.footage_scope_qualified = 0;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_SCOPE_UNPROVEN,
                                    C30E_V_SEV_WARNING),
          "footage scope unproven finding");
    OK("declared scope without provenance authority cannot reconcile");
    return 0;
}

static int v167(void) {  /* missing footage provenance */
    begin("v167 missing footage provenance");
    fixture f; fx_recon_base(&f);
    f.pv.version = 0;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING,
                                    C30E_V_SEV_WARNING),
          "missing provenance finding");
    OK("missing footage provenance denies scope authority");
    return 0;
}

static int v168(void) {  /* equal counts, conflicting identities cannot reconcile */
    begin("v168 equal counts with conflicting identities");
    fixture f; fx_gate_base(&f);
    ev_add(&f.s, 2, 2, 200, C30E_EV_TASK, 0);
    fx_exp(&f, 1, 1, 999);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 2;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE,
          "classification DESCRIPTIVE_INCOMPLETE");
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_CONFLICT), "conflicting identity finding");
    CHECK(!has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
          "conflicting identities cannot satisfy the positive decision");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_BALANCED,
                                    C30E_V_SEV_INFO),
          "numerically balanced reconciliation still present");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION),
          "equal counts produce no reconciliation contradiction");
    OK("equal counts with conflicting identities do not establish completeness");
    return 0;
}

static int v169(void) {  /* missing independent expectations */
    begin("v169 missing independent expectations");
    fixture f; fx_gate_base(&f);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_MISSING_COVERAGE,
                                    C30E_V_SEV_WARNING),
          "missing coverage finding");
    OK("missing independent expectations block completeness");
    return 0;
}

static int v170(void) {  /* contradictory empty declarations */
    begin("v170 contradictory empty expectation declarations");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.pv.empty_expectations_declared = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_EMPTY_EXPECTATIONS_CONFLICT,
                                    C30E_V_SEV_WARNING),
          "contradictory empty declaration finding");
    OK("contradictory empty declarations block completeness");
    return 0;
}

static int v171(void) {  /* weak expectation provenance */
    begin("v171 weak expectation provenance");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.pv.expectations_independent = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_EXPECTED_PROVENANCE_WEAK,
                                    C30E_V_SEV_WARNING),
          "weak expectation provenance finding");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_IDENTITY) != 0 &&
              (r.unqualified_dimensions & C30E_V_DIM_SEQUENCE) == 0,
          "identity qualification fails without poisoning sequence");
    CHECK(!r.implemented_dimensions_valid &&
              r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "aggregate validity fails while analysis eligibility stays UNKNOWN");
    OK("expectations not independently established cannot establish completeness");
    return 0;
}

static int v172(void) {  /* missing relationship coverage */
    begin("v172 missing relationship coverage");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.p.task_coverage = C30E_V_REL_COVERAGE_PARTIAL;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(!r.implemented_dimensions_valid, "implemented dimensions invalid");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_TASK_COVERAGE_MISSING,
                                    C30E_V_SEV_WARNING),
          "task coverage missing finding");
    OK("missing relationship coverage invalidates implemented dimensions");
    return 0;
}

static int v173(void) {  /* sequence-order provenance unqualified (not CLOCK) */
    begin("v173 sequence-order provenance unqualified");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.pv.order_guaranteed = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_ORDER_INDETERMINATE,
                                    C30E_V_SEV_WARNING),
          "ordering evidence indeterminate finding");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_SEQUENCE) != 0 &&
              (r.unqualified_dimensions & C30E_V_DIM_IDENTITY) == 0,
          "sequence qualification fails without poisoning identity");
    CHECK(!r.implemented_dimensions_valid &&
              r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "aggregate validity fails while analysis eligibility stays UNKNOWN");
    OK("unqualified sequence-order provenance keeps completeness closed");
    return 0;
}

static int v179(void) {  /* genuine CLOCK qualification failure blocks completeness */
    begin("v179 unqualified CLOCK scope blocks completeness");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.p.clock_scope = C30E_V_CLOCK_SCOPE_RUN;
    f.pv.clock_scope_comparable = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_CLOCK_SCOPE_UNPROVEN,
                                    C30E_V_SEV_WARNING),
          "CLOCK scope unproven finding");
    CHECK((r.unqualified_dimensions & C30E_V_DIM_CLOCK) != 0,
          "CLOCK bit set in unqualified dimensions");
    OK("unqualified CLOCK evidence keeps completeness closed");
    return 0;
}

static int v180(void) {  /* no applicable timing obligation is not a failure */
    begin("v180 no temporal rule means timing is not required");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    /* No GPU record or temporal rule makes timing evidence applicable. */
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.completeness_established == 1, "completeness established");
    CHECK(r.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "classification COMPLETE_FOR_PROFILE");
    CHECK(!has_finding(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE),
          "no absent-timing finding without an applicable GPU obligation");
    OK("profiles with no applicable temporal rule do not require timing");
    return 0;
}

static int v181(void) {  /* terminal finding boundary: no stale positive result */
    begin("v181 terminal EVIDENCE_COMPLETE diagnostic-capacity boundary");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    c30e_v_report full = mk_report();
    (void)c30e_v_validate(fx_input(&f), &full);
    CHECK(full.api_status == C30E_V_OK &&
              full.classification == C30E_V_COMPLETE_FOR_PROFILE &&
              full.completeness_established,
          "untruncated control fixture is positively qualified");
    CHECK(!full.findings_truncated &&
              full.findings_total == full.findings_written,
          "control report retains every finding");
    const size_t terminal_capacity = full.findings_total;
    CHECK(terminal_capacity > 0 &&
              has_finding(&full, C30E_V_FK_EVIDENCE_COMPLETE),
          "control identifies terminal positive finding");
    CHECK(full.implemented_dimensions_valid == 1 &&
              full.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
              full.dimensions_interrupted == 0 &&
              full.unqualified_dimensions == 0,
          "untruncated control has fully qualified dimension masks");
    const size_t capacities[] = {
        terminal_capacity - 1, terminal_capacity, terminal_capacity + 1
    };
    for (size_t i = 0; i < sizeof(capacities) / sizeof(capacities[0]); i++) {
        c30e_v_report r = mk_report();
        r.findings_capacity = capacities[i];
        (void)c30e_v_validate(fx_input(&f), &r);
        fprintf(stderr,
                "  boundary capacity=%zu total=%zu written=%zu truncated=%u "
                "complete=%u classification=%u terminal=%u\n",
                capacities[i], r.findings_total, r.findings_written,
                (unsigned)r.findings_truncated,
                (unsigned)r.completeness_established,
                (unsigned)r.classification,
                (unsigned)has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE));
        CHECK(r.api_status == C30E_V_OK &&
                  r.dimensions_interrupted == 0,
              "API and interruption results are stable at boundary");
#ifdef C30E_R2_BASELINE_REPRO
        if (i == 0) {
            CHECK(r.findings_truncated && r.findings_written == capacities[i],
                  "baseline below-boundary report is truncated");
            CHECK(r.completeness_established == 1 &&
                      r.classification == C30E_V_INDETERMINATE &&
                      !has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
                  "baseline reproduces stale completeness before terminal finding");
        } else {
            CHECK(!r.findings_truncated &&
                      r.classification == C30E_V_COMPLETE_FOR_PROFILE &&
                      r.completeness_established == 1 &&
                      has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
                  "baseline at/above terminal capacity is complete");
        }
#else
        if (i == 0) {
            CHECK(r.findings_truncated && r.findings_written == capacities[i],
                  "below-boundary report is truncated");
            CHECK(!r.completeness_established &&
                      r.classification == C30E_V_INDETERMINATE &&
                      !has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
                  "truncating terminal finding cannot leave a stale verdict");
        } else {
            CHECK(!r.findings_truncated &&
                      r.classification == C30E_V_COMPLETE_FOR_PROFILE &&
                      r.completeness_established == 1 &&
                      has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
                  "at/above terminal capacity retains consistent positive result");
        }
#endif
        if (i == 0) {
            CHECK(!r.implemented_dimensions_valid &&
                      (r.unqualified_dimensions &
                       C30E_V_IMPLEMENTED_DIMENSIONS) ==
                          C30E_V_IMPLEMENTED_DIMENSIONS,
                  "truncation invalidates the aggregate and dimension masks");
        } else {
            CHECK(r.implemented_dimensions_valid == 1 &&
                      r.dimensions_evaluated ==
                          C30E_V_IMPLEMENTED_DIMENSIONS &&
                      r.unqualified_dimensions == 0,
                  "complete terminal evidence retains qualified dimensions");
        }
        CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
              "analysis eligibility remains UNKNOWN at every boundary");
    }
    OK("terminal diagnostic boundary keeps classification and completeness consistent");
    return 0;
}

static int v182(void) {  /* unsettled QUIESCENT reservations block completeness */
    begin("v182 QUIESCENT outstanding reservation blocks completeness");
    fixture f; fx_gate_base(&f); fx_exp(&f, 1, 1, 100);
    f.pv.snapshot_kind = C30E_V_SNAPSHOT_QUIESCENT;
    f.st.attempted = f.st.accepted = 2;
    f.st.committed = f.st.collected = 1;
    f.st.outstanding = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "API evaluation succeeds");
    for (size_t i = 0; i < 4; i++)
        CHECK(eq_result(&r, i, C30E_V_ACCOUNT_RESULT_BALANCED),
              "all applicable conservation equations balance");
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_QUIESCENT),
          "QUIESCENT snapshot is disclosed");
    CHECK(finding_of(&r, C30E_V_FK_SNAPSHOT_QUIESCENT)->detail == 1u,
          "snapshot finding identifies outstanding reservation");
    CHECK(!r.completeness_established &&
              r.classification == C30E_V_INDETERMINATE,
          "outstanding reservation blocks overall completeness");
    CHECK(r.implemented_dimensions_valid == 1 &&
              r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
              r.dimensions_interrupted == 0 &&
              r.unqualified_dimensions == 0,
          "balanced accounting dimension validity is distinct from unsettled work");
    CHECK(has_finding(&r, C30E_V_FK_TRACE_COMPLETION_UNQUALIFIED) &&
              !has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
          "no positive finding is emitted for unsettled snapshot");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    OK("balanced arithmetic does not hide a QUIESCENT outstanding reservation");
    return 0;
}

static int v183(void) {  /* unsettled QUIESCENT committed work blocks completeness */
    begin("v183 QUIESCENT pending committed event blocks completeness");
    fixture f; fx_gate_base(&f); fx_exp(&f, 1, 1, 100);
    f.pv.snapshot_kind = C30E_V_SNAPSHOT_QUIESCENT;
    f.st.attempted = f.st.accepted = f.st.committed = 2;
    f.st.collected = 1;
    f.st.pending = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "API evaluation succeeds");
    for (size_t i = 0; i < 4; i++)
        CHECK(eq_result(&r, i, C30E_V_ACCOUNT_RESULT_BALANCED),
              "all applicable conservation equations balance");
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_QUIESCENT),
          "QUIESCENT snapshot is disclosed");
    CHECK(finding_of(&r, C30E_V_FK_SNAPSHOT_QUIESCENT)->detail == 2u,
          "snapshot finding identifies pending committed event");
    CHECK(!r.completeness_established &&
              r.classification == C30E_V_INDETERMINATE,
          "pending committed event blocks overall completeness");
    CHECK(r.implemented_dimensions_valid == 1 &&
              r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
              r.dimensions_interrupted == 0 &&
              r.unqualified_dimensions == 0,
          "balanced accounting dimension validity is distinct from pending work");
    CHECK(has_finding(&r, C30E_V_FK_TRACE_COMPLETION_UNQUALIFIED) &&
              !has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
          "no positive finding is emitted for unsettled snapshot");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    OK("balanced arithmetic does not hide pending committed work");
    return 0;
}

static void fx_gpu_absent_base(fixture *f, uint8_t grade) {
    fx_gate_base(f);
    ev_add(&f->s, 1, 2, 100, C30E_EV_GPU, 0);
    ev_set_gpu_identity(&f->s, 1, C30E_GPU_COMMIT, 1, 200);
    if (grade == C30E_GRADE_INFERRED)
        ev_patch_hdr(&f->s, 1, set_grade_inferred);
    f->p.gpu_rule_mask = C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    f->pv.gpu_timing_origin_qualified = 1;
    f->st.attempted = f->st.accepted = f->st.committed = f->st.collected = 2;
    fx_exp(f, 1, 1, 100);
    fx_exp(f, 1, 2, 100);
}

static int v184(void) {  /* optional absence on admitted GPU evidence is informational */
    begin("v184 optional absent GPU timing on qualified GPU observation");
    fixture f; fx_gpu_absent_base(&f, C30E_GRADE_DIRECT);
    f.p.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    ev_set_timing_availability(&f.s, 1, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "API evaluation succeeds");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE,
                                    C30E_V_SEV_INFO),
          "explicitly absent optional GPU timing is informational");
    CHECK(!(r.unqualified_dimensions & C30E_V_DIM_CLOCK),
          "optional absence does not unqualify CLOCK");
    CHECK(r.completeness_established == 1 &&
              r.classification == C30E_V_COMPLETE_FOR_PROFILE &&
              has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
          "otherwise qualified profile remains complete");
    CHECK(r.implemented_dimensions_valid == 1 &&
              r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
              r.dimensions_interrupted == 0 &&
              r.unqualified_dimensions == 0,
          "informational absence leaves aggregate dimension masks qualified");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    OK("optional missing timing is disclosed without blocking independent completeness");
    return 0;
}

static int v185(void) {  /* required timing absence remains unqualified */
    begin("v185 required absent GPU timing blocks completeness");
    fixture f; fx_gpu_absent_base(&f, C30E_GRADE_DIRECT);
    f.p.gpu_timing_policy = C30E_V_GPU_TIMING_REQUIRED;
    ev_set_timing_availability(&f.s, 1, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "API evaluation succeeds");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_GPU_TIMING_UNAVAILABLE,
                                    C30E_V_SEV_WARNING),
          "required absent timing is warning evidence");
    CHECK(r.unqualified_dimensions & C30E_V_DIM_CLOCK,
          "required absence unqualifies CLOCK");
    CHECK(!r.completeness_established &&
              r.classification == C30E_V_INDETERMINATE &&
              !has_finding(&r, C30E_V_FK_EVIDENCE_COMPLETE),
          "required timing absence blocks completeness");
    CHECK(!r.implemented_dimensions_valid &&
              r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
              r.dimensions_interrupted == 0,
          "required absence leaves completed but unqualified dimensions");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    OK("required timing absence remains unqualified");
    return 0;
}

static int v186(void) {  /* inferred timing cannot become direct authority */
    begin("v186 inferred GPU timing cannot qualify CLOCK");
    fixture f; fx_gpu_absent_base(&f, C30E_GRADE_INFERRED);
    f.p.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    ev_set_gpu_times(&f.s, 1, 10, 20, 0, 0, 0, 0, 0, 0, 0);
    ev_set_timing_availability(&f.s, 1,
                               C30E_V_TIME_GPU_HOST_ENCODE |
                               C30E_V_TIME_GPU_HOST_COMMIT);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK, "API evaluation succeeds");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_INTERVAL_UNCERTAIN,
                                    C30E_V_SEV_WARNING),
          "inferred timing is explicitly uncertain");
    CHECK(r.unqualified_dimensions & C30E_V_DIM_CLOCK,
          "inferred timing does not qualify CLOCK");
    CHECK(!r.completeness_established &&
              r.classification == C30E_V_INDETERMINATE,
          "inferred timing blocks completeness");
    CHECK(!r.implemented_dimensions_valid &&
              r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
              r.dimensions_interrupted == 0,
          "inferred timing leaves completed but unqualified dimensions");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility UNKNOWN");
    OK("inferred timing evidence never gains direct authority");
    return 0;
}

static int v187(void) {  /* cumulative evidence may exceed per-ring capacity */
    begin("v187 cumulative footage exceeds per-ring capacity");
    fixture f; fx_recon_base(&f);
    for (uint32_t seq = 1; seq <= 9; ++seq) {
        ev_add(&f.s, 1, seq, 100 + seq, C30E_EV_TASK, 0);
        fx_exp(&f, 1, seq, 100 + seq);
    }
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 9;
    CHECK(f.s.n > f.m.ring_capacity &&
              f.s.n <= f.m.buffer_capacity_events,
          "cumulative capture exceeds one ring but fits aggregate recorder capacity");
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_OK &&
              r.classification == C30E_V_COMPLETE_FOR_PROFILE &&
              r.completeness_established,
          "cumulative records are not rejected at the single-ring boundary");
    CHECK(r.implemented_dimensions_valid &&
              r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
              r.dimensions_interrupted == 0 &&
              r.unqualified_dimensions == 0,
          "all dimensions stay qualified for the cumulative capture");
    CHECK(eq_balanced(&r, 0) && eq_balanced(&r, 1) &&
              eq_balanced(&r, 2) && eq_balanced(&r, 3),
          "four accounting equations balance for cumulative evidence");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_BALANCED,
                                    C30E_V_SEV_INFO),
          "all unique cumulative identities reconcile");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
          "analysis eligibility remains UNKNOWN");
    OK("cumulative footage may exceed ring capacity without exceeding aggregate capacity");
    return 0;
}

static int v188(void) {  /* duplicate collisions invalidate every indexed record */
    begin("v188 duplicate collisions invalidate the original indexed identity");
    for (unsigned ambiguous = 0; ambiguous < 2; ++ambiguous) {
        fixture f; fx_recon_base(&f);
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
        ev_patch_task_work(&f.s, 1, 999);
        fx_exp(&f, 1, 1, 100);
        f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 2;
        if (ambiguous) {
            f.p.wrap_policy = C30E_V_WRAP_UNKNOWN;
            f.pv.no_wrap_certified = 0;
            f.pv.aggregate_count_trusted = 0;
        }
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(fx_input(&f), &r);
        CHECK(has_finding(&r, ambiguous ? C30E_V_FK_DUPLICATE_WRAP_AMBIGUOUS
                                        : C30E_V_FK_DUPLICATE_KEY),
              "duplicate identity is classified by wrap authority");
        CHECK(has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD),
              "payload conflict is reported");
        CHECK(has_finding_with_severity(&r, C30E_V_FK_EXPECTED_MISSING,
                                        C30E_V_SEV_WARNING),
              "neither conflicting record satisfies the independent expectation");
        CHECK(!has_finding(&r, C30E_V_FK_EXPECTED_UNEXPECTED),
              "rejected duplicate records are not unexpected admitted evidence");
        CHECK(has_finding_with_severity(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION,
                                        C30E_V_SEV_WARNING) &&
                  finding_of(&r, C30E_V_FK_RECONCILIATION_CONTRADICTION)->detail == 2,
              "raw count equality conceals zero authoritative unique identities");
        for (unsigned j = 0; j < 4; ++j)
            CHECK(eq_balanced(&r, j),
                  "all recorder conservation equations remain balanced");
        CHECK((r.unqualified_dimensions & C30E_V_DIM_IDENTITY) != 0 &&
                  (r.unqualified_dimensions & C30E_V_DIM_CONSERVATION) == 0 &&
                  !r.completeness_established &&
                  r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
              "identity failure does not poison balanced conservation evidence");
        if (ambiguous)
            CHECK((r.unqualified_dimensions & C30E_V_DIM_SEQUENCE) != 0 &&
                      r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE,
                  "ambiguous wrap leaves the missing identity incomplete without claiming corruption");
        else
            CHECK(r.classification == C30E_V_INVALID,
                  "confirmed conflicting duplicate is decisive");
    }
    OK("conflicting and ambiguous collisions cannot satisfy expectations or reconciliation");
    return 0;
}

#if defined(C30E_M4_ALLOC_FAILURE_TEST)
extern void c30e_v_test_alloc_fail_after(size_t successful_allocations);
extern void c30e_v_test_alloc_fail_disable(void);

static int v189(void) {
    begin("v189 allocation failures interrupt evaluation fail-closed");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    int reached_success = 0;
    for (size_t n = 0; n < 32; ++n) {
        c30e_v_report r = mk_report();
        c30e_v_test_alloc_fail_after(n);
        c30e_v_status status = c30e_v_validate(fx_input(&f), &r);
        c30e_v_test_alloc_fail_disable();
        if (status == C30E_V_OK) {
            CHECK(n != 0, "allocation-failure sweep exercised each allocation");
            fprintf(stderr, "  INFO: injected failures=%zu allocation sites\n", n);
            reached_success = 1;
            break;
        }
        CHECK(status == C30E_V_LIMIT, "allocation failure returns LIMIT");
        CHECK(!r.completeness_established &&
                  r.classification == C30E_V_INDETERMINATE,
              "allocation failure cannot establish completeness");
        CHECK(r.dimensions_evaluated == 0 &&
                  r.dimensions_interrupted == C30E_V_IMPLEMENTED_DIMENSIONS &&
                  (r.unqualified_dimensions & C30E_V_IMPLEMENTED_DIMENSIONS) ==
                      C30E_V_IMPLEMENTED_DIMENSIONS,
              "allocation failure distinguishes interrupted from skipped dimensions");
        CHECK(has_finding(&r, C30E_V_FK_LIMIT_EXCEEDED),
              "allocation failure reports resource-limit finding");
        CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN,
              "analysis eligibility remains UNKNOWN");
    }
    CHECK(reached_success, "sweep reaches success after all allocations");
    OK("each validator allocation failure interrupts and frees safely");
    return 0;
}
#endif

static int v174(void) {  /* disabled caller requirements cannot manufacture completeness */
    begin("v174 disabled caller requirements");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.p.expectations_complete = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_TRACE_COMPLETION_UNQUALIFIED,
                                    C30E_V_SEV_INFO),
          "trace completion unqualified finding");
    OK("clearing caller requirement flags does not bypass the evidence gate");
    return 0;
}

static int v175(void) {  /* zero required-dimension mask with full evidence still qualifies */
    begin("v175 zero required-dimension mask with full evidence");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.p.required_dimensions = 0;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.completeness_established == 1, "completeness established");
    CHECK(r.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "classification COMPLETE_FOR_PROFILE");
    OK("empty required-dimension mask does not grant vacuous completeness; evidence still decides");
    return 0;
}

static int v176(void) {  /* diagnostic truncation after initially successful predicate */
    begin("v176 diagnostic truncation must not leave stale positive verdict");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    c30e_v_report r; memset(&r, 0, sizeof(r));
    r.findings = g_findings;
    r.findings_capacity = 2;
    c30e_v_validate(fx_input(&f), &r);
    CHECK(r.findings_truncated == 1, "diagnostics truncated");
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INDETERMINATE, "classification INDETERMINATE");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN, "eligibility UNKNOWN");
    OK("truncated diagnostics collapse the verdict, never leave a stale positive");
    return 0;
}

static int v177(void) {  /* API failure (unsupported schema) */
    begin("v177 API failure unsupported schema");
    fixture f; fx_gate_base(&f);
    fx_exp(&f, 1, 1, 100);
    f.m.schema_version = 99;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(r.api_status == C30E_V_UNSUPPORTED, "api status UNSUPPORTED");
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(r.classification == C30E_V_INVALID, "classification INVALID");
    CHECK(has_finding_with_severity(&r, C30E_V_FK_UNSUPPORTED_SCHEMA,
                                    C30E_V_SEV_ERROR),
          "decisive unsupported schema finding");
    OK("API failure never leaves completeness established");
    return 0;
}

static int v178(void) {  /* complete footage with weak accounting authority */
    begin("v178 complete footage with weak accounting authority");
    fixture f; fx_recon_base(&f);
    f.pv.accounting_counters_trusted = 0;
    ev_add(&f.s, 1, 1, 100, C30E_EV_TASK, 0);
    fx_exp(&f, 1, 1, 100);
    f.st.attempted = f.st.accepted = f.st.committed = f.st.collected = 1;
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(fx_input(&f), &r);
    CHECK(!r.completeness_established, "completeness not established");
    CHECK(!has_finding(&r, C30E_V_FK_RECONCILIATION_BALANCED),
          "no qualified reconciliation without accounting authority");
    CHECK(has_finding(&r, C30E_V_FK_RECONCILIATION_IDENTITY_UNPROVEN),
          "reconciliation identity unproven finding");
    OK("complete footage cannot compensate for weak accounting authority");
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 1) {
        fprintf(stderr, "usage: %s (no arguments)\n", argv[0]);
        return 2;
    }
#if defined(C30E_R2_BOUNDARY_ONLY)
    RUN(v181);
#elif defined(C30E_R2_RESIDUAL_ONLY)
    RUN(v26); RUN(v181); RUN(v182); RUN(v183); RUN(v184); RUN(v185); RUN(v186);
#elif defined(C30E_M4_IDENTITY_MASK_ONLY)
    RUN(v171);
#elif defined(C30E_M4_SEQUENCE_MASK_ONLY)
    RUN(v173);
#elif defined(C30E_M4_ALLOC_FAILURE_TEST)
    fprintf(stderr, "C30e standalone validator fixtures (v01-v189, allocation test)\n");
    RUN(v189);
#else
    fprintf(stderr, "C30e standalone validator fixtures (v01-v188)\n");
    RUN(v01); RUN(v02); RUN(v03); RUN(v04); RUN(v05); RUN(v06);
    RUN(v07); RUN(v08); RUN(v09); RUN(v10); RUN(v11); RUN(v12);
    RUN(v13); RUN(v14); RUN(v15); RUN(v16); RUN(v17); RUN(v18);
    RUN(v19); RUN(v20); RUN(v21); RUN(v22); RUN(v23); RUN(v24);
    RUN(v25); RUN(v26);
    RUN(v27); RUN(v28); RUN(v29); RUN(v30); RUN(v31); RUN(v32);
    RUN(v33); RUN(v34); RUN(v35); RUN(v36); RUN(v37); RUN(v38);
    RUN(v39); RUN(v40); RUN(v41); RUN(v42); RUN(v43); RUN(v44);
    RUN(v45); RUN(v46); RUN(v47); RUN(v48); RUN(v49); RUN(v50);
    RUN(v51); RUN(v52); RUN(v53); RUN(v54); RUN(v55); RUN(v56);
    RUN(v57); RUN(v58); RUN(v59);
    RUN(v60); RUN(v61); RUN(v62); RUN(v63); RUN(v64); RUN(v65);
    RUN(v66); RUN(v67); RUN(v68); RUN(v69); RUN(v70); RUN(v71);
    RUN(v72); RUN(v73); RUN(v74); RUN(v75); RUN(v76); RUN(v77);
    RUN(v78); RUN(v79); RUN(v80); RUN(v81); RUN(v82); RUN(v83);
    RUN(v84); RUN(v85); RUN(v86); RUN(v87); RUN(v88); RUN(v89);
    RUN(v90); RUN(v91); RUN(v92);
    RUN(v93); RUN(v94); RUN(v95); RUN(v96); RUN(v97); RUN(v98);
    RUN(v99); RUN(v100); RUN(v101); RUN(v102); RUN(v103); RUN(v104);
    RUN(v105); RUN(v106); RUN(v107); RUN(v108);
    RUN(v109); RUN(v110); RUN(v111); RUN(v112);
    RUN(v113); RUN(v114);
    RUN(v115); RUN(v116);
    RUN(v117); RUN(v118); RUN(v119); RUN(v120); RUN(v121); RUN(v122);
    RUN(v123); RUN(v124); RUN(v125); RUN(v126); RUN(v127); RUN(v128);
    RUN(v129); RUN(v130); RUN(v131); RUN(v132);
    RUN(v133); RUN(v134); RUN(v135); RUN(v136); RUN(v137); RUN(v138);
    RUN(v139); RUN(v140); RUN(v141); RUN(v142); RUN(v143); RUN(v144);
    RUN(v145); RUN(v146); RUN(v147); RUN(v148); RUN(v149);
    RUN(v150); RUN(v151); RUN(v152);
    RUN(v153); RUN(v154); RUN(v155); RUN(v156); RUN(v157);
    RUN(v158); RUN(v159); RUN(v160); RUN(v161); RUN(v162);
    RUN(v163); RUN(v164); RUN(v165); RUN(v166); RUN(v167);
    RUN(v168); RUN(v169); RUN(v170); RUN(v171); RUN(v172);
    RUN(v173); RUN(v174); RUN(v175); RUN(v176); RUN(v177);
    RUN(v178); RUN(v179); RUN(v180); RUN(v181); RUN(v182); RUN(v183);
    RUN(v184); RUN(v185); RUN(v186); RUN(v187); RUN(v188);
#if defined(C30E_M4_ALLOC_FAILURE_TEST)
    RUN(v189);
#endif
#endif
    fprintf(stderr, "\nResults: %d passed, %d failed\n", g_pass, g_fail);
    if (g_fail) { fprintf(stderr, "OVERALL: FAIL\n"); return 1; }
    fprintf(stderr, "OVERALL: PASS\n");
    return 0;
}
