/*
 * C30e E2.2b - standalone validator fixtures (v01-v26).
 *
 * Build (no production binaries, no recorder linkage, no service):
 *   clang -std=c11 -Wall -Wextra -Wno-unused-parameter -I../c \
 *     -o test_c30e_cctv_validator \
 *     ../c/c30e_cctv_validator.c tests/test_c30e_cctv_validator.c
 *
 * Run with bounded execution:
 *   perl -e 'alarm shift; exec @ARGV' 20 ./test_c30e_cctv_validator
 *
 * Every fixture builds its evidence from caller-owned buffers. The validator
 * is never given a live process, credential, network or recorder handle.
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

#define MAXV 64
#define RECSZ 128
static uint8_t g_run[16] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
static uint8_t g_other[16] = {99,98,97,96,95,94,93,92,91,90,89,88,87,86,85,84};

typedef struct {
    uint8_t data[MAXV][RECSZ];
    c30e_v_event_view views[MAXV];
    size_t n;
} evset;

static void ev_init(evset *s) { memset(s, 0, sizeof(*s)); }

static void ev_add(evset *s, uint32_t pid, uint32_t seq, uint64_t task,
                   uint8_t family, uint8_t epoch) {
    c30e_cctv_event_header h;
    size_t i = s->n++;
    if (i >= MAXV) { fprintf(stderr, "evset overflow\n"); exit(2); }
    memset(&h, 0, sizeof(h));
    h.schema_version = C30E_CCTV_SCHEMA_VERSION;
    h.event_family = family ? family : (uint8_t)C30E_EV_TASK;
    h.event_size = (uint32_t)sizeof(c30e_cctv_event_header);
    h.clock_domain = (uint8_t)C30E_CLOCK_HOST_MONOTONIC;
    h.observation_grade = (uint8_t)C30E_GRADE_DIRECT;
    h.validity_flags = 1;
    h.drop_epoch = epoch;
    memcpy(h.run_id, g_run, sizeof(h.run_id));
    h.task_id = task;
    h.producer_id = pid;
    h.producer_sequence = seq;
    memset(s->data[i], 0, sizeof(s->data[i]));
    memcpy(s->data[i], &h, sizeof(h));
    s->views[i].bytes = s->data[i];
    s->views[i].length = sizeof(h) + 31; /* within RECSZ, header event_size <= length */
}

static void ev_patch(evset *s, size_t idx, void (*fn)(c30e_cctv_event_header *)) {
    c30e_cctv_event_header h;
    memcpy(&h, s->data[idx], sizeof(h));
    fn(&h);
    memcpy(s->data[idx], &h, sizeof(h));
}
static void set_schema2(c30e_cctv_event_header *h) { h->schema_version = 99; }
static void set_family99(c30e_cctv_event_header *h) { h->event_family = 99; }
static void set_sizebig(c30e_cctv_event_header *h) { h->event_size = 1024; }
static void set_run_other(c30e_cctv_event_header *h) { memcpy(h->run_id, g_other, sizeof(h->run_id)); }
static void set_sat_epoch(c30e_cctv_event_header *h) { h->drop_epoch = 255; }

static c30e_cctv_run_manifest mk_manifest(void) {
    c30e_cctv_run_manifest m;
    memset(&m, 0, sizeof(m));
    m.schema_version = C30E_CCTV_SCHEMA_VERSION;
    strcpy(m.schema_string, C30E_CCTV_SCHEMA_STRING);
    memcpy(m.run_id, g_run, sizeof(m.run_id));
    m.buffer_capacity_events = 1024;
    m.buffer_capacity_bytes = 1u << 20;
    return m;
}

static c30e_v_profile mk_profile(void) {
    c30e_v_profile p;
    memset(&p, 0, sizeof(p));
    p.version = C30E_V_PROFILE_VERSION;
    p.schema_version = C30E_CCTV_SCHEMA_VERSION;
    memcpy(p.run_id, g_run, sizeof(p.run_id));
    p.supported_family_mask = 0x3FFu;
    p.required_dimensions = C30E_V_IMPLEMENTED_DIMENSIONS;
    p.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    p.require_expectations = 1;
    p.require_snapshot = 1;
    p.expectations_complete = 1;
    return p;
}

static c30e_v_provenance mk_prov(void) {
    c30e_v_provenance p;
    memset(&p, 0, sizeof(p));
    p.version = C30E_V_PROVENANCE_VERSION;
    memcpy(p.source_id, "fixture-src", 11);
    memcpy(p.run_id, g_run, sizeof(p.run_id));
    p.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    p.expectations_independent = 1;
    p.order_guaranteed = 1;
    p.no_wrap_certified = 1;
    return p;
}

static c30e_v_expected_event mk_exp(uint32_t pid, uint32_t seq, uint64_t task) {
    c30e_v_expected_event e;
    memset(&e, 0, sizeof(e));
    e.producer_id = pid; e.producer_sequence = seq; e.task_id = task;
    e.check_task_id = 1;
    return e;
}

static c30e_v_input mk_input(const evset *s, const c30e_cctv_run_manifest *m,
                             const c30e_v_profile *p, const c30e_v_provenance *v,
                             const c30e_cctv_stats *st, const uint8_t *st_run,
                             const c30e_v_expected_event *ex, size_t nex) {
    c30e_v_input in;
    memset(&in, 0, sizeof(in));
    in.contract_version = C30E_V_CONTRACT_VERSION;
    in.manifest = m; in.manifest_length = sizeof(*m);
    in.events = s->views; in.event_count = s->n;
    in.stats = st; in.stats_length = st ? sizeof(*st) : 0;
    in.stats_run_id = st_run; in.stats_run_id_length = st_run ? 16 : 0;
    in.expected = ex; in.expected_count = nex;
    in.profile = p; in.profile_length = sizeof(*p);
    in.provenance = v; in.provenance_length = v ? sizeof(*v) : 0;
    return in;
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

/* ---- v01: valid multi-producer, complete-for-profile ----------------------- */
static int v01(void) {
    begin("v01 valid multi-producer complete");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 100, C30E_EV_TASK, 0);
    ev_add(&s, 1, 2, 101, C30E_EV_TASK, 0);
    ev_add(&s, 1, 3, 102, C30E_EV_CPU, 0);
    ev_add(&s, 2, 1, 200, C30E_EV_TASK, 0);
    ev_add(&s, 2, 2, 201, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_expected_event ex[5] = {
        mk_exp(1,1,100), mk_exp(1,2,101), mk_exp(1,3,102),
        mk_exp(2,1,200), mk_exp(2,2,201)
    };
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, ex, 5);
    c30e_v_report r = mk_report();
    c30e_v_status stt = c30e_v_validate(&in, &r);
    CHECK(stt == C30E_V_OK, "status OK");
    CHECK(r.classification == C30E_V_COMPLETE_FOR_PROFILE, "complete for profile");
    CHECK(r.completeness_established == 1, "completeness established from evidence");
    CHECK(r.dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS, "only implemented dims");
    CHECK(r.analysis_eligibility == C30E_V_ELIG_UNKNOWN, "critical path stays unknown");
    CHECK(!r.findings_truncated && r.findings_written == r.findings_total, "all findings retained");
    OK("complete-for-profile is positively established");
    return 0;
}

/* ---- v02/v03: empty traces -------------------------------------------------- */
static int v02(void) {
    begin("v02 empty trace without expectations");
    evset s; ev_init(&s);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    c30e_v_status stt = c30e_v_validate(&in, &r);
    CHECK(stt == C30E_V_OK, "status OK");
    CHECK(r.classification == C30E_V_INDETERMINATE, "empty is indeterminate");
    CHECK(r.completeness_established == 0, "empty never inherits completeness");
    CHECK(has_finding(&r, C30E_V_FK_MISSING_COVERAGE), "missing coverage reported");
    OK("empty without expectations is not automatically complete");
    return 0;
}
static int v03(void) {
    begin("v03 empty trace with expectations");
    evset s; ev_init(&s);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_expected_event ex[2] = { mk_exp(1,1,10), mk_exp(1,2,11) };
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, ex, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE, "descriptive incomplete");
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_MISSING), "missing events reported");
    OK("empty with expectations is descriptively incomplete");
    return 0;
}

/* ---- v04: mixed-run records ------------------------------------------------- */
static int v04(void) {
    begin("v04 mixed-run records");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&s, 1, 2, 11, C30E_EV_TASK, 0);
    ev_patch(&s, 1, set_run_other);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(r.classification == C30E_V_INVALID, "mixed run is invalid");
    CHECK(has_finding(&r, C30E_V_FK_RUN_MISMATCH), "run mismatch reported");
    OK("mixed-run record rejected");
    return 0;
}

/* ---- v05/v06: duplicates ---------------------------------------------------- */
static int v05(void) {
    begin("v05 identical duplicates");
    evset s; ev_init(&s);
    ev_add(&s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_add(&s, 1, 7, 55, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_KEY), "duplicate reported");
    CHECK(!has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "no conflict for identical payload");
    CHECK(r.classification == C30E_V_INVALID, "duplicate is decisive invalid");
    OK("identical duplicate detected without false conflict");
    return 0;
}
static int v06(void) {
    begin("v06 conflicting duplicates");
    evset s; ev_init(&s);
    ev_add(&s, 1, 7, 55, C30E_EV_TASK, 0);
    ev_add(&s, 1, 7, 56, C30E_EV_TASK, 0); /* differing task_id, not padding */
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_KEY), "duplicate reported");
    CHECK(has_finding(&r, C30E_V_FK_CONFLICTING_PAYLOAD), "conflicting payload reported");
    OK("conflicting duplicate detected field-wise");
    return 0;
}

/* ---- v07/v08: truncated and unaligned -------------------------------------- */
static int v07(void) {
    begin("v07 truncated record");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    s.views[0].length = 4; /* accessible bytes shorter than a header */
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_TRUNCATED_RECORD), "truncated reported");
    CHECK(r.classification == C30E_V_INVALID, "truncated is decisive invalid");
    OK("truncated record handled without reading past length");
    return 0;
}
static int v08(void) {
    begin("v08 unaligned record");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    s.views[0].bytes = s.data[0] + 1;
    s.views[0].length = sizeof(c30e_cctv_event_header) + 30;
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_UNALIGNED_RECORD), "unaligned reported");
    CHECK(!has_finding(&r, C30E_V_FK_TRUNCATED_RECORD), "not falsely truncated");
    OK("unaligned supplied record handled safely");
    return 0;
}

/* ---- v09-v11: unsupported schema, family, size ------------------------------ */
static int v09(void) {
    begin("v09 unsupported event schema");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch(&s, 0, set_schema2);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    c30e_v_status stt = c30e_v_validate(&in, &r);
    CHECK(stt == C30E_V_UNSUPPORTED, "status is UNSUPPORTED");
    CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_SCHEMA), "schema finding");
    CHECK(r.classification != C30E_V_COMPLETE_FOR_PROFILE, "not complete");
    OK("unsupported schema separated from evidence verdict");
    return 0;
}
static int v10(void) {
    begin("v10 unsupported event family");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch(&s, 0, set_family99);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    c30e_v_status stt = c30e_v_validate(&in, &r);
    CHECK(stt == C30E_V_UNSUPPORTED, "status UNSUPPORTED");
    CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_FAMILY), "family finding");
    OK("unsupported family rejected");
    return 0;
}
static int v11(void) {
    begin("v11 unsupported event size");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch(&s, 0, set_sizebig);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    c30e_v_status stt = c30e_v_validate(&in, &r);
    CHECK(stt == C30E_V_UNSUPPORTED, "status UNSUPPORTED");
    CHECK(has_finding(&r, C30E_V_FK_UNSUPPORTED_SIZE), "size finding");
    OK("oversized event rejected");
    return 0;
}

/* ---- v12/v13: order violation vs unknown order ------------------------------ */
static int v12(void) {
    begin("v12 sequence ordering violation");
    evset s; ev_init(&s);
    ev_add(&s, 1, 5, 50, C30E_EV_TASK, 0);
    ev_add(&s, 1, 3, 51, C30E_EV_TASK, 0); /* backward, wrap impossible in scope */
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_ORDER_VIOLATION), "order violation reported");
    CHECK(!has_finding(&r, C30E_V_FK_AMBIGUOUS_WRAP), "not called wrap when wrap excluded");
    CHECK(r.classification == C30E_V_INVALID, "decisive invalid");
    OK("declared-order backward step is an order violation");
    return 0;
}
static int v13(void) {
    begin("v13 unknown publication order");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&s, 1, 2, 11, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    pv.order_guaranteed = 0;
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_ORDER_INDETERMINATE), "order indeterminate reported");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate overall");
    CHECK(r.completeness_established == 0, "no completeness without order guarantee");
    OK("unknown publication order stays indeterminate");
    return 0;
}

/* ---- v14: missing and duplicate expectations ------------------------------- */
static int v14(void) {
    begin("v14 expected missing and duplicate expectations");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&s, 1, 2, 11, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_expected_event ex[3] = {
        mk_exp(1,1,10), mk_exp(1,99,999), mk_exp(1,1,10) /* missing + duplicate */
    };
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, ex, 3);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_EXPECTED_MISSING), "missing reported");
    CHECK(has_finding(&r, C30E_V_FK_DUPLICATE_EXPECTATION), "duplicate expectation reported");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE, "known missing -> incomplete");
    OK("missing and duplicate expectations handled separately");
    return 0;
}

/* ---- v15/v16: capacity loss without gap; abandonment with gaps ------------- */
static int v15(void) {
    begin("v15 capacity loss without sequence gap");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&s, 1, 2, 11, C30E_EV_TASK, 0);
    ev_add(&s, 1, 3, 12, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    st.dropped_capacity = 1; st.drop_epoch = 1;
    c30e_v_expected_event ex[3] = { mk_exp(1,1,10), mk_exp(1,2,11), mk_exp(1,3,12) };
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, ex, 3);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(!has_finding(&r, C30E_V_FK_SEQUENCE_GAP), "no invented gap");
    CHECK(has_finding(&r, C30E_V_FK_DECLARED_LOSS), "declared loss reported");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE, "known loss -> incomplete");
    OK("capacity loss without gap is not fabricated into a gap");
    return 0;
}
static int v16(void) {
    begin("v16 abandonment-associated gap");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&s, 1, 3, 12, C30E_EV_TASK, 0); /* gap at 2 */
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    st.abandoned = 1; st.drop_epoch = 0; /* abandonment does not advance epoch */
    c30e_v_expected_event ex[2] = { mk_exp(1,1,10), mk_exp(1,3,12) };
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, ex, 2);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_SEQUENCE_GAP), "gap reported");
    CHECK(has_finding(&r, C30E_V_FK_DECLARED_LOSS), "abandonment loss reported");
    CHECK(r.classification == C30E_V_DESCRIPTIVE_INCOMPLETE, "known loss -> incomplete");
    OK("gap and abandonment reported without exact loss mapping");
    return 0;
}

/* ---- v17/v18: wrap ambiguity and saturated epoch --------------------------- */
static int v17(void) {
    begin("v17 ambiguous sequence wrap");
    evset s; ev_init(&s);
    ev_add(&s, 1, 5, 50, C30E_EV_TASK, 0);
    ev_add(&s, 1, 3, 51, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    p.wrap_policy = C30E_V_WRAP_UNKNOWN;
    c30e_v_provenance pv = mk_prov();
    pv.no_wrap_certified = 0;
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_AMBIGUOUS_WRAP), "ambiguous wrap reported");
    CHECK(has_finding(&r, C30E_V_FK_WRAP_UNESTABLISHED), "wrap not established");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("backward step with wrap possible is ambiguous, not a false order violation");
    return 0;
}
static int v18(void) {
    begin("v18 saturated drop epoch");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_patch(&s, 0, set_sat_epoch);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_DROP_EPOCH_UNCERTAIN), "saturated epoch reported");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("saturated 8-bit epoch is not treated as an exact loss count");
    return 0;
}

/* ---- v19-v21: snapshot/provenance availability and binding ------------------ */
static int v19(void) {
    begin("v19 missing accounting snapshot");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_v_input in = mk_input(&s, &m, &p, &pv, NULL, NULL, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_MISSING), "missing snapshot reported");
    CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    OK("missing snapshot is explicit, not zero");
    return 0;
}
static int v20(void) {
    begin("v20 mismatched accounting run binding");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_other, NULL, 0);
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_RUN_MISMATCH), "snapshot run mismatch reported");
    CHECK(r.classification == C30E_V_INVALID, "decisive invalid");
    OK("mismatched snapshot run binding rejected");
    return 0;
}
static int v21(void) {
    begin("v21 missing provenance");
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, NULL, &st, g_run, NULL, 0);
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
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    in.event_count = C30E_V_MAX_EVENTS + 1;
    c30e_v_report r = mk_report();
    c30e_v_status stt = c30e_v_validate(&in, &r);
    CHECK(stt == C30E_V_LIMIT, "LIMIT status");
    CHECK(r.classification == C30E_V_INDETERMINATE, "limit is non-complete");
    CHECK(has_finding(&r, C30E_V_FK_LIMIT_EXCEEDED), "limit finding");
    OK("excess records rejected before indexing");
    return 0;
}
static int v23(void) {
    begin("v23 diagnostic truncation");
    evset s; ev_init(&s);
    for (int i = 0; i < 20; i++) ev_add(&s, 1, (uint32_t)(i + 1), (uint64_t)i,
                                        C30E_EV_TASK, 255);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
    c30e_v_finding small[3];
    c30e_v_report r = mk_report();
    r.findings = small; r.findings_capacity = 3;
    (void)c30e_v_validate(&in, &r);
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
    evset s; ev_init(&s);
    ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
    ev_add(&s, 2, 2, 20, C30E_EV_TASK, 0);
    c30e_cctv_run_manifest m = mk_manifest();
    c30e_v_profile p = mk_profile();
    c30e_v_provenance pv = mk_prov();
    c30e_cctv_stats st; memset(&st, 0, sizeof(st));
    st.attempted = 2; st.accepted = 2;
    c30e_v_expected_event ex[2] = { mk_exp(1,1,10), mk_exp(2,2,20) };
    c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, ex, 2);
    evset s_copy; c30e_v_profile p_copy; c30e_cctv_stats st_copy;
    c30e_v_input in_copy; c30e_v_expected_event ex_copy[2];
    memcpy(&s_copy, &s, sizeof(s));
    memcpy(&p_copy, &p, sizeof(p));
    memcpy(&st_copy, &st, sizeof(st));
    memcpy(ex_copy, ex, sizeof(ex));
    memcpy(&in_copy, &in, sizeof(in));
    c30e_v_report r = mk_report();
    (void)c30e_v_validate(&in, &r);
    CHECK(memcmp(&s, &s_copy, sizeof(s)) == 0, "event buffers unchanged");
    CHECK(memcmp(&p, &p_copy, sizeof(p)) == 0, "profile unchanged");
    CHECK(memcmp(&st, &st_copy, sizeof(st)) == 0, "stats unchanged");
    CHECK(memcmp(ex, ex_copy, sizeof(ex)) == 0, "expectations unchanged");
    /* Byte-for-byte snapshot taken before validation: pointer values included. */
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
        c30e_v_status stt = c30e_v_validate(NULL, &r);
        CHECK(stt == C30E_V_BAD_ARGUMENT, "NULL input -> BAD_ARGUMENT");
        CHECK(r.classification == C30E_V_INDETERMINATE, "reset to indeterminate");
        CHECK(r.findings_total == 0 && r.findings_written == 0, "totals reset");
        CHECK(r.completeness_established == 0, "no inherited completeness");
    }
    {
        evset s; ev_init(&s); ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
        c30e_cctv_run_manifest m = mk_manifest();
        c30e_v_profile p = mk_profile(); c30e_v_provenance pv = mk_prov();
        c30e_cctv_stats st; memset(&st, 0, sizeof(st));
        c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
        in.contract_version = 99;
        c30e_v_report r = mk_report();
        c30e_v_status stt = c30e_v_validate(&in, &r);
        CHECK(stt == C30E_V_BAD_ARGUMENT, "bad version -> BAD_ARGUMENT");
        CHECK(r.classification == C30E_V_INDETERMINATE, "bad version indeterminate");
    }
    {
        evset s; ev_init(&s); ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
        c30e_cctv_run_manifest m = mk_manifest();
        c30e_v_profile p = mk_profile(); c30e_v_provenance pv = mk_prov();
        c30e_cctv_stats st; memset(&st, 0, sizeof(st));
        c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, NULL, 0);
        c30e_v_report r = mk_report();
        r.findings = NULL; r.findings_capacity = 0;
        (void)c30e_v_validate(&in, &r);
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
    /* (a) required unimplemented dimension */
    {
        evset s; ev_init(&s); ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
        c30e_cctv_run_manifest m = mk_manifest();
        c30e_v_profile p = mk_profile(); c30e_v_provenance pv = mk_prov();
        c30e_cctv_stats st; memset(&st, 0, sizeof(st));
        c30e_v_expected_event ex[1] = { mk_exp(1,1,10) };
        p.required_dimensions |= C30E_V_DIM_RELATIONSHIP;
        c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, ex, 1);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(&in, &r);
        CHECK(has_finding(&r, C30E_V_FK_DIMENSION_NOT_IMPLEMENTED), "unimplemented dim reported");
        CHECK(r.completeness_established == 0, "no completeness for unimplemented dim");
        CHECK(r.classification == C30E_V_INDETERMINATE, "indeterminate");
    }
    /* (b) expectations that are not independently sourced */
    {
        evset s; ev_init(&s); ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
        c30e_cctv_run_manifest m = mk_manifest();
        c30e_v_profile p = mk_profile(); c30e_v_provenance pv = mk_prov();
        c30e_cctv_stats st; memset(&st, 0, sizeof(st));
        c30e_v_expected_event ex[1] = { mk_exp(1,1,10) };
        pv.expectations_independent = 0;
        c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, ex, 1);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(&in, &r);
        CHECK(has_finding(&r, C30E_V_FK_EXPECTED_PROVENANCE_WEAK), "weak expectation provenance reported");
        CHECK(r.completeness_established == 0, "no completeness from weak expectations");
    }
    /* (c) live snapshot cannot establish exact accounting */
    {
        evset s; ev_init(&s); ev_add(&s, 1, 1, 10, C30E_EV_TASK, 0);
        c30e_cctv_run_manifest m = mk_manifest();
        c30e_v_profile p = mk_profile(); c30e_v_provenance pv = mk_prov();
        c30e_cctv_stats st; memset(&st, 0, sizeof(st));
        c30e_v_expected_event ex[1] = { mk_exp(1,1,10) };
        pv.snapshot_kind = C30E_V_SNAPSHOT_LIVE;
        c30e_v_input in = mk_input(&s, &m, &p, &pv, &st, g_run, ex, 1);
        c30e_v_report r = mk_report();
        (void)c30e_v_validate(&in, &r);
        CHECK(has_finding(&r, C30E_V_FK_SNAPSHOT_LIVE), "live snapshot reported");
        CHECK(r.completeness_established == 0, "no completeness from live snapshot");
        CHECK(r.classification != C30E_V_COMPLETE_FOR_PROFILE, "not complete");
    }
    OK("false completeness blocked for unimplemented dims, weak provenance and live snapshot");
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 1) {
        fprintf(stderr, "usage: %s (no arguments)\n", argv[0]);
        return 2;
    }
    fprintf(stderr, "C30e E2.2b standalone validator fixtures (v01-v26)\n");
    RUN(v01); RUN(v02); RUN(v03); RUN(v04); RUN(v05); RUN(v06);
    RUN(v07); RUN(v08); RUN(v09); RUN(v10); RUN(v11); RUN(v12);
    RUN(v13); RUN(v14); RUN(v15); RUN(v16); RUN(v17); RUN(v18);
    RUN(v19); RUN(v20); RUN(v21); RUN(v22); RUN(v23); RUN(v24);
    RUN(v25); RUN(v26);
    fprintf(stderr, "\nResults: %d passed, %d failed\n", g_pass, g_fail);
    if (g_fail) { fprintf(stderr, "OVERALL: FAIL\n"); return 1; }
    fprintf(stderr, "OVERALL: PASS\n");
    return 0;
}
