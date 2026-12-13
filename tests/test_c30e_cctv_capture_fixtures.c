/*
 * C30e E2.3b1 — Generic capture adapter standalone fixtures.
 *
 * Build (isolated, no production integration):
 *   clang -std=c11 -Wall -Wextra -Werror -I../c -DC30E_CCTV_ENABLED=1 \
 *     -DC30E_CCTV_CAPTURE_TEST -o test_c30e_cctv_capture_fixtures \
 *     ../c/c30e_cctv_observer.c ../c/c30e_cctv_capture.c \
 *     test_c30e_cctv_capture_fixtures.c -lpthread
 *
 * Run with bounded timeout (see run_c30e_cctv_capture_fixtures.sh):
 *   timeout 60s ./test_c30e_cctv_capture_fixtures
 *
 * Fixtures run against the unchanged accepted recorder
 * (c/c30e_cctv_observer.[ch]) through the adapter
 * (c/c30e_cctv_capture.[ch]). Ordering is significant:
 *   * the recorder's lifetime registration limit is 8 per process, so all
 *     successful captures must precede the registration-exhaustion fixture;
 *   * the runtime OFF tier is sticky once set, so the disabled-path fixture
 *     runs last;
 *   * a failed shutdown leaves the recorder ACTIVE, which later fixtures
 *     rely on (re-initialization returns OK without resetting state).
 */

#define _GNU_SOURCE
#include "../c/c30e_cctv_observer.h"
#include "../c/c30e_cctv_capture.h"
#include "../c/c30e_cctv_validator.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>

static int g_pass = 0, g_fail = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "  FAIL: %s (line %d)\n", (msg), __LINE__); \
                   g_fail++; return -1; } \
} while (0)

#define CHECK_EQ(a, b, msg) do { \
    unsigned long long _a = (unsigned long long)(a), _b = (unsigned long long)(b); \
    if (_a != _b) { fprintf(stderr, "  FAIL: %s (%llu != %llu, line %d)\n", \
                            (msg), _a, _b, __LINE__); g_fail++; return -1; } \
} while (0)

#define RUN_FIXTURE(fn) do { \
    if (g_fail) { fprintf(stderr, "  SKIP: %s (prior failure)\n", #fn); } \
    else { int _r = (fn)(); if (_r != 0) g_fail++; else { fprintf(stderr, "  PASS: %s\n", #fn); g_pass++; } } \
} while (0)

#define BEGIN(name) fprintf(stderr, "\n=== %s ===\n", (name))

static int id_is_zero(const uint8_t id[16]) {
    for (int i = 0; i < 16; i++) if (id[i] != 0) return 0;
    return 1;
}

/* Recorder conservation check over a final-statistics snapshot. */
static int verify_conservation(const c30e_cctv_stats *s, const char *where) {
    uint64_t drops = s->dropped_capacity + s->dropped_retired + s->dropped_shutdown +
                     s->dropped_conflict + s->dropped_invalid;
    CHECK_EQ(s->attempted, s->accepted + drops, "attempted = accepted + event drops");
    CHECK_EQ(s->accepted, s->committed + s->abandoned + s->outstanding,
             "accepted = committed + abandoned + outstanding");
    CHECK_EQ(s->committed, s->collected + s->lost + s->pending,
             "committed = collected + lost + pending");
    CHECK_EQ(s->registrations_attempted, s->registrations + s->dropped_admission,
             "registration attempts = registrations + admission failures");
    fprintf(stderr, "  [%s] attempted=%llu accepted=%llu committed=%llu "
                    "collected=%llu lost=%llu abandoned=%llu outstanding=%llu pending=%llu\n",
            where,
            (unsigned long long)s->attempted, (unsigned long long)s->accepted,
            (unsigned long long)s->committed, (unsigned long long)s->collected,
            (unsigned long long)s->lost, (unsigned long long)s->abandoned,
            (unsigned long long)s->outstanding, (unsigned long long)s->pending);
    return 0;
}

/* ---- Fixture 1: successful one-shot lifecycle ------------------------- */

static int t01_successful_lifecycle(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.ring_capacity = 256;
    cfg.sink_capacity = 1023;
    cfg.byte_budget = C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX;

    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_ELIGIBLE,
             "state ELIGIBLE after init");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_OK,
             "status OK after init");
    CHECK(c30e_cctv_capture_is_compile_enabled() == 1, "compile gate enabled");
    /* context_init lifts the recorder off the sticky OFF tier through
     * idempotent init: the runtime gate is enabled before the first begin. */
    CHECK(c30e_cctv_capture_is_runtime_enabled() == 1, "runtime gate enabled after context_init");

    BEGIN("begin");
    c30e_cctv_capture_status st = c30e_cctv_capture_begin(ctx);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_OK, "begin OK");
    CHECK(c30e_cctv_capture_is_runtime_enabled() == 1, "runtime gate enabled after begin");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_ACTIVE,
             "state ACTIVE");
    CHECK(!id_is_zero(c30e_cctv_capture_get_identity(ctx)->capture_id),
          "capture_id nonzero");
    const uint8_t *first_id = c30e_cctv_capture_get_identity(ctx)->capture_id;
    uint64_t first_seq = c30e_cctv_capture_get_identity(ctx)->request_sequence;

    for (uint64_t tag = 1; tag <= 3; tag++) {
        st = c30e_cctv_capture_emit_tag(ctx, tag);
        CHECK_EQ(st, C30E_CCTV_CAPTURE_OK, "emit_tag OK");
    }

    c30e_cctv_evidence *ev = NULL;
    st = c30e_cctv_capture_finalize(ctx, &ev);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_OK, "finalize OK");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_FINALIZED,
             "state FINALIZED");
    CHECK(ev != NULL, "evidence bundle produced");
    CHECK_EQ(ev->events_drained, 3, "three events drained");
    CHECK_EQ(ev->event_count, 3, "event_count 3");
    CHECK_EQ(ev->sink_overflow, 0, "no sink overflow");
    CHECK_EQ(ev->storage_overflow, 0, "no storage overflow");
    CHECK_EQ(ev->emission_loss, 0, "no emission loss");
    CHECK_EQ(ev->request_sequence, first_seq, "sequence stable");
    CHECK(memcmp(ev->capture_id, first_id, 16) == 0, "capture_id stable");
    CHECK(!id_is_zero(ev->run_id), "run_id nonzero");
    CHECK(ev->schema_version == C30E_CCTV_SCHEMA_VERSION, "schema version");
    CHECK(ev->ring_capacity == 256, "ring capacity echoed");
    CHECK(ev->registry_slots > 0, "registry slots echoed");

    c30e_cctv_run_manifest manifest;
    c30e_cctv_get_manifest(&manifest);
    CHECK(memcmp(ev->run_id, manifest.run_id, 16) == 0, "evidence run_id binds to recorder run_id");
    verify_conservation(&ev->final_stats, "finalized");
    CHECK_EQ(ev->final_stats.attempted, 3, "attempted 3");
    CHECK_EQ(ev->final_stats.accepted, 3, "accepted 3");
    CHECK_EQ(ev->final_stats.committed, 3, "committed 3");
    CHECK_EQ(ev->final_stats.collected, 3, "collected 3");
    CHECK_EQ(ev->final_stats.lost, 0, "lost 0");
    CHECK_EQ(ev->final_stats.abandoned, 0, "abandoned 0");
    CHECK_EQ(ev->final_stats.outstanding, 0, "outstanding 0");
    CHECK_EQ(ev->final_stats.drop_epoch, 0, "drop_epoch 0");
    CHECK_EQ(ev->final_stats.registrations, 1, "one registration");

    /* One-shot: a later begin never silently restarts the recorder. The
     * recorder tier is OFF after shutdown, so begin reports DISABLED rather
     * than re-entering the run. */
    st = c30e_cctv_capture_begin(ctx);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_DISABLED, "repeat begin DISABLED after finalize");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_DISABLED,
             "begin does not restart a finalized capture");

    c30e_cctv_capture_evidence_release(ev);
    ev = NULL;
    c30e_cctv_capture_status final_st = c30e_cctv_capture_get_status(ctx);
    c30e_cctv_capture_context_destroy(ctx);
    CHECK_EQ(final_st, C30E_CCTV_CAPTURE_DISABLED,
             "status retained by destroy on terminal context");
    (void)first_id;
    return 0;
}

/* ---- Fixture 2: foreign collector owner bind failure ------------------ */

static atomic_int g_foreign_start = ATOMIC_VAR_INIT(0);
static atomic_int g_foreign_bound = ATOMIC_VAR_INIT(0);
static atomic_int g_foreign_bind_rc = ATOMIC_VAR_INIT(0);
static atomic_int g_foreign_release = ATOMIC_VAR_INIT(0);

static void *foreign_collector_thread(void *arg) {
    (void)arg;
    while (!atomic_load(&g_foreign_start)) sched_yield();
    int rc = c30e_cctv_collector_bind();
    atomic_store(&g_foreign_bind_rc, rc);
    if (rc == C30E_CCTV_OK) atomic_store(&g_foreign_bound, 1);
    while (!atomic_load(&g_foreign_release)) sched_yield();
    if (rc == C30E_CCTV_OK) c30e_cctv_collector_unbind();
    return NULL;
}

static int t02_foreign_bind_failure(void) {
    pthread_t foreign;
    atomic_store(&g_foreign_start, 0);
    atomic_store(&g_foreign_bound, 0);
    atomic_store(&g_foreign_release, 0);

    /* The recorder must be ACTIVE for the foreign collector's bind to be
     * admitted; init is idempotent and does not reset mid-cycle accounting. */
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");

    pthread_create(&foreign, NULL, foreign_collector_thread, NULL);
    atomic_store(&g_foreign_start, 1);             /* release the thread to bind */
    while (!atomic_load(&g_foreign_bound)) sched_yield(); /* foreign holds the bind */

    /* Foreign collector already bound: our bind must be refused. */
    c30e_cctv_capture_status st = c30e_cctv_capture_begin(ctx);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_BIND_FAILED, "bind failure reported");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_FAILED,
             "state FAILED after bind failure");
    CHECK_EQ(atomic_load(&g_foreign_bound), 1, "foreign bind still held (not adopted)");

    /* Release the foreign bind; recorder stays ACTIVE and unbound. */
    atomic_store(&g_foreign_release, 1);
    pthread_join(foreign, NULL);

    /* Bounded cleanup of owned resources only: retire (we registered),
     * shutdown refused while foreign-bound (then released). We do not retry. */
    c30e_cctv_capture_status bind_st = c30e_cctv_capture_get_status(ctx);
    c30e_cctv_capture_context_destroy(ctx);
    CHECK_EQ(bind_st, C30E_CCTV_CAPTURE_BIND_FAILED,
             "status retained after destroy");
    return 0;
}

/* ---- Fixture 3: emission refusal / reservation conflict --------------- */

static int t03_emission_refusal(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.ring_capacity = 256; cfg.sink_capacity = 1023;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin OK");

    c30e_cctv_event *slot = NULL;
    CHECK_EQ(c30e_cctv_capture_reserve_event(ctx, C30E_EV_TASK, &slot),
             C30E_CCTV_CAPTURE_OK, "reserve OK");
    CHECK(slot != NULL, "slot returned");

    /* A second emission while a reservation is open is refused: emit_tag is
     * reserve+commit internally and hits the producer-busy gate, counting a
     * conflict drop and committing nothing. The context fails but keeps its
     * open reservation until abandon retires it. */
    c30e_cctv_capture_status st = c30e_cctv_capture_emit_tag(ctx, 7);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_EMISSION_LOSS, "emit refused with outstanding reservation");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_FAILED,
             "state FAILED after emission loss");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "status EMISSION_LOSS");

    /* Stats are only observable while the run is live (abandon shuts it
     * down): the refused emit left one open reservation and one conflict
     * drop. */
    c30e_cctv_stats before;
    c30e_cctv_get_stats(&before);
    CHECK_EQ(before.attempted, 2, "attempted 2 (reserve + refused emit)");
    CHECK_EQ(before.accepted, 1, "accepted 1");
    CHECK_EQ(before.committed, 0, "committed 0 (refused emit committed nothing)");
    CHECK_EQ(before.dropped_conflict, 1, "one conflict drop");
    CHECK_EQ(before.outstanding, 1, "reservation still open");

    /* Abandon on failure releases this context's recorder resources: retire
     * rolls back the reservation, then discard pending records, unbind,
     * shut down. One-shot consumed: no silent restart (tier is OFF after
     * abandon's shutdown, so begin reports DISABLED). */
    c30e_cctv_capture_abandon(ctx);
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_FAILED,
             "state FAILED after abandon");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "status retained after abandon");

    st = c30e_cctv_capture_begin(ctx);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_DISABLED, "repeat begin DISABLED after abandon");

    c30e_cctv_capture_status emit_st = c30e_cctv_capture_get_status(ctx);
    c30e_cctv_capture_context_destroy(ctx);
    CHECK_EQ(emit_st, C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "status retained after destroy");
    return 0;
}

/* ---- Fixture 4: sink full, retained loss accounting ------------------- */

static int t04_sink_full_loss(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.ring_capacity = 1024;   /* physical; usable = 1023 */
    cfg.sink_capacity = 4;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin OK");

    for (uint64_t tag = 1; tag <= 10; tag++) {
        CHECK_EQ(c30e_cctv_capture_emit_tag(ctx, tag), C30E_CCTV_CAPTURE_OK,
                 "emit OK");
    }

    c30e_cctv_evidence *ev = NULL;
    c30e_cctv_capture_status st = c30e_cctv_capture_finalize(ctx, &ev);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_OK, "finalize OK despite sink overflow");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_FINALIZED,
             "state FINALIZED");
    CHECK(ev != NULL, "evidence produced");
    CHECK_EQ(ev->events_drained, 4, "sink held 4 events");
    CHECK_EQ(ev->event_count, 4, "event_count 4");
    CHECK_EQ(ev->sink_overflow, 1, "sink overflow flagged");
    CHECK_EQ(ev->emission_loss, 0, "no emission loss (emission itself succeeded)");
    CHECK_EQ(ev->storage_overflow, 1, "storage overflow: committed events the sink could not retain");

    /* Overflow is explicit loss, not silent success: retained drops balance. */
    CHECK_EQ(ev->final_stats.attempted, 10, "attempted 10");
    CHECK_EQ(ev->final_stats.accepted, 10, "accepted 10");
    CHECK_EQ(ev->final_stats.committed, 10, "committed 10");
    CHECK_EQ(ev->final_stats.collected, 4, "collected 4");
    CHECK_EQ(ev->final_stats.lost, 6, "6 events retained as lost");
    CHECK_EQ(ev->final_stats.pending, 0, "pending drained by discard");
    CHECK_EQ(ev->final_stats.committed,
             ev->final_stats.collected + ev->final_stats.lost + ev->final_stats.pending,
             "committed = collected + lost + pending");
    CHECK_EQ(ev->final_stats.drop_epoch, 6, "drop_epoch reflects retained loss");

    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_context_destroy(ctx);
    return 0;
}

/* ---- Fixture 5: abandon / discard ordering ---------------------------- */

static int t05_abandon_discard(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.ring_capacity = 256; cfg.sink_capacity = 1023;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin OK");

    for (uint64_t tag = 1; tag <= 3; tag++) {
        CHECK_EQ(c30e_cctv_capture_emit_tag(ctx, tag), C30E_CCTV_CAPTURE_OK, "emit OK");
    }

    c30e_cctv_stats before;
    c30e_cctv_get_stats(&before);
    CHECK_EQ(before.attempted, 3, "attempted 3 before abandon");
    CHECK_EQ(before.accepted, 3, "accepted 3 before abandon");
    CHECK_EQ(before.committed, 3, "committed 3 before abandon");
    CHECK_EQ(before.collected, 0, "nothing collected yet");
    CHECK_EQ(before.pending, 3, "3 records pending occupancy");

    c30e_cctv_capture_abandon(ctx);
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_ABANDONED,
             "status ABANDONED");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_FAILED,
             "state FAILED after abandon");

    /* One-shot: later begin is rejected, never silently restarts. */
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_DISABLED,
             "repeat begin DISABLED (tier OFF after shutdown)");

    c30e_cctv_capture_context_destroy(ctx);
    return 0;
}

/* ---- Fixture 6: evidence vs validator completeness -------------------- */

static int t06_validator_independence(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.ring_capacity = 256; cfg.sink_capacity = 1023;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin OK");
    for (uint64_t tag = 1; tag <= 2; tag++) {
        CHECK_EQ(c30e_cctv_capture_emit_tag(ctx, tag), C30E_CCTV_CAPTURE_OK, "emit OK");
    }

    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK, "finalize OK");
    CHECK_EQ(ev->events_drained, 2, "2 events drained");

    /* Balance the books descriptively; this is not a completeness claim. */
    verify_conservation(&ev->final_stats, "validator input stats");
    CHECK_EQ(ev->final_stats.attempted, 2, "attempted 2");
    CHECK_EQ(ev->final_stats.collected, 2, "collected 2");
    CHECK_EQ(ev->final_stats.lost, 0, "lost 0");

    c30e_cctv_run_manifest manifest;
    c30e_cctv_get_manifest(&manifest);

    c30e_v_event_view views[2];
    for (size_t i = 0; i < 2; i++) {
        views[i].bytes = ev->events[i].raw;
        views[i].length = sizeof(c30e_cctv_event);
    }

    c30e_v_input input;
    memset(&input, 0, sizeof(input));
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &manifest;
    input.manifest_length = sizeof(manifest);
    input.events = views;
    input.event_count = 2;
    input.stats = &ev->final_stats;
    input.stats_length = sizeof(ev->final_stats);
    input.stats_run_id = ev->run_id;
    input.stats_run_id_length = 16;

    c30e_v_profile profile;
    memset(&profile, 0, sizeof(profile));
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = manifest.schema_version;
    memcpy(profile.run_id, ev->run_id, 16);
    profile.supported_family_mask = 1u;  /* cover C30E_EV_TASK (family bit 0) */
    profile.task_existence_family_mask = 1u;
    profile.required_dimensions = 0;
    profile.wrap_policy = 0;
    profile.require_expectations = 0;
    profile.require_snapshot = 0;
    profile.expectations_complete = 0;
    profile.accounting_policy = C30E_V_ACCOUNTING_NONE;
    profile.footage_scope = 0;
    profile.drop_epoch_policy = 0;
    input.profile = &profile;
    input.profile_length = sizeof(profile);

    c30e_v_provenance prov;
    memset(&prov, 0, sizeof(prov));
    prov.version = C30E_V_PROVENANCE_VERSION;
    memcpy(prov.source_id, ev->capture_id, 16);
    memcpy(prov.run_id, ev->run_id, 16);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    prov.expectations_independent = 1;
    prov.order_guaranteed = 1;
    prov.no_wrap_certified = 1;
    prov.aggregate_count_trusted = 1;
    prov.empty_expectations_declared = 1;
    input.provenance = &prov;
    input.provenance_length = sizeof(prov);

    c30e_v_finding findings[8];
    c30e_v_report report;
    memset(&report, 0, sizeof(report));
    report.findings = findings;
    report.findings_capacity = 8;

    c30e_v_status vs = c30e_v_validate(&input, &report);
    CHECK_EQ(vs, C30E_V_OK, "validator API OK");
    CHECK(report.classification != C30E_V_COMPLETE_FOR_PROFILE,
          "successfully drained recorder is not complete evidence");
    CHECK_EQ(report.completeness_established, 0, "completeness not established");
    CHECK_EQ(report.analysis_eligibility, C30E_V_ELIG_UNKNOWN, "eligibility UNKNOWN");

    /* Missing-evidence control: same shape, no records. Must not become
     * COMPLETE_FOR_PROFILE merely because expectations were declared empty. */
    c30e_v_input empty_input = input;
    empty_input.events = NULL;
    empty_input.event_count = 0;
    c30e_v_report empty_report;
    memset(&empty_report, 0, sizeof(empty_report));
    empty_report.findings = findings;
    empty_report.findings_capacity = 8;
    vs = c30e_v_validate(&empty_input, &empty_report);
    CHECK_EQ(vs, C30E_V_OK, "validator API OK on empty evidence");
    CHECK(empty_report.classification != C30E_V_COMPLETE_FOR_PROFILE,
          "empty evidence is not complete evidence");

    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_context_destroy(ctx);
    return 0;
}

/* ---- Fixture 7: identity uniqueness ----------------------------------- */

static int t07_identity_uniqueness(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.ring_capacity = 256; cfg.sink_capacity = 1023;

    /* Sequential captures in one process: each capture owns one recorder
     * run. The run is shut down at finalize; the next capture re-initializes
     * the recorder fresh from OFF (idempotent init, no mid-cycle reset),
     * while the capture-identity sequence persists across runs. */
    c30e_cctv_capture *a = NULL;
    c30e_cctv_capture_context_init(&a, &cfg);
    CHECK(a != NULL, "context allocated");

    CHECK_EQ(c30e_cctv_capture_begin(a), C30E_CCTV_CAPTURE_OK, "first capture begin OK");
    CHECK_EQ(c30e_cctv_capture_emit_tag(a, 1), C30E_CCTV_CAPTURE_OK, "first capture emit OK");
    const c30e_cctv_capture_identity *ia = c30e_cctv_capture_get_identity(a);
    uint64_t first_seq = ia->request_sequence;

    c30e_cctv_evidence *ea = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(a, &ea), C30E_CCTV_CAPTURE_OK, "first finalize OK");
    CHECK(ea != NULL && ea->events_drained == 1, "first capture drained its event");

    c30e_cctv_capture *b = NULL;
    c30e_cctv_capture_context_init(&b, &cfg);
    CHECK(b != NULL, "second context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(b), C30E_CCTV_CAPTURE_OK, "second capture begin OK");
    const c30e_cctv_capture_identity *ib = c30e_cctv_capture_get_identity(b);
    CHECK(memcmp(ia->capture_id, ib->capture_id, 16) != 0, "capture_id unique across captures");
    CHECK(ib->request_sequence != ia->request_sequence, "sequence unique across captures");
    CHECK(ib->request_sequence == first_seq + 1, "sequence monotonic across captures");
    CHECK(ib->task_id != ia->task_id, "task_id unique across captures");
    CHECK(ib->forward_id != ia->forward_id, "forward_id unique across captures");

    c30e_cctv_evidence *eb = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(b, &eb), C30E_CCTV_CAPTURE_OK, "second finalize OK");
    CHECK(eb != NULL, "second evidence bundle produced");

    /* One-shot per context: later attempts on the same context are rejected
     * (tier OFF after finalize, so begin reports DISABLED). */
    c30e_cctv_capture_status st = c30e_cctv_capture_begin(b);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_DISABLED, "repeat begin DISABLED after finalize");

    c30e_cctv_capture_evidence_release(ea);
    c30e_cctv_capture_evidence_release(eb);
    c30e_cctv_capture_context_destroy(a);
    c30e_cctv_capture_context_destroy(b);
    return 0;
}

/* ---- Fixture 8: identity exhaustion (checked, never wraps) ------------ */

static int t08_identity_exhaustion(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.ring_capacity = 256; cfg.sink_capacity = 1023;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");

    c30e_cctv_capture_test_force_sequence(UINT64_MAX);
    c30e_cctv_capture_status st = c30e_cctv_capture_begin(ctx);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED, "exhaustion reported");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_FAILED,
             "state FAILED on exhaustion");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED,
             "status IDENTITY_EXHAUSTED");

    /* Consumed even on failure: later begin is rejected, no wrap, no restart. */
    st = c30e_cctv_capture_begin(ctx);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_INVALID_STATE, "repeat begin INVALID_STATE");

    c30e_cctv_capture_test_reset();
    c30e_cctv_capture_context_destroy(ctx);
    return 0;
}

/* ---- Fixture 9: registration admission failure (lifetime limit) ------- */

static int t09_registration_admission_failure(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.ring_capacity = 256; cfg.sink_capacity = 1023;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");

    /* The recorder's registration lifetime limit is 8 slots per init cycle;
     * slots are never reused within a cycle. Fill them directly through the
     * recorder, then attempt one more. */
    uint32_t ids[8];
    for (uint32_t i = 0; i < 8; i++) {
        CHECK_EQ(c30e_cctv_producer_register(&ids[i]), C30E_CCTV_OK,
                 "registration admitted");
    }
    c30e_cctv_stats reg_stats;
    c30e_cctv_get_stats(&reg_stats);
    CHECK_EQ(reg_stats.registrations, 8, "eight registrations");
    CHECK_EQ(reg_stats.registrations_attempted, 8, "eight attempts so far");
    CHECK_EQ(reg_stats.dropped_admission, 0, "no admission failures yet");

    uint32_t overflow_id = UINT32_MAX;
    CHECK_EQ(c30e_cctv_producer_register(&overflow_id), C30E_CCTV_EXHAUSTED,
             "registration refused at lifetime limit");
    c30e_cctv_get_stats(&reg_stats);
    CHECK_EQ(reg_stats.registrations, 8, "registrations still eight");
    CHECK_EQ(reg_stats.registrations_attempted, 9, "nine attempts (eight admitted + one refused)");
    CHECK_EQ(reg_stats.dropped_admission, 1, "one admission failure");

    /* Re-initializing mid-cycle is idempotent: no reset of registration
     * accounting, state stays ELIGIBLE. */
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_ELIGIBLE,
             "state ELIGIBLE");

    /* The adapter's begin routes through producer_register and inherits the
     * lifetime refusal: the attempt is consumed, no silent restart. */
    c30e_cctv_capture_status st = c30e_cctv_capture_begin(ctx);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_REGISTER_FAILED, "begin refused at lifetime limit");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_FAILED,
             "state FAILED on registration failure");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_REGISTER_FAILED,
             "status REGISTER_FAILED");

    c30e_cctv_get_stats(&reg_stats);
    CHECK_EQ(reg_stats.registrations, 8, "registrations still eight");
    CHECK_EQ(reg_stats.registrations_attempted, 10,
             "attempts include begin's refused registration");
    CHECK_EQ(reg_stats.dropped_admission, 2, "two admission failures total");

    /* One-shot: the failed attempt is consumed, no silent restart. */
    st = c30e_cctv_capture_begin(ctx);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_INVALID_STATE, "repeat begin INVALID_STATE");

    c30e_cctv_capture_status reg_st = c30e_cctv_capture_get_status(ctx);
    c30e_cctv_capture_context_destroy(ctx);
    CHECK_EQ(reg_st, C30E_CCTV_CAPTURE_REGISTER_FAILED,
             "status retained after destroy");
    return 0;
}

/* ---- Fixture 10: partial initialization / sink-allocation failure ----- */

static int t10_partial_init_failure(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.ring_capacity = 256; cfg.sink_capacity = 1023;

    /* A byte budget too small for even one ring slot fails at init:
     * zero recorder calls, no runtime reads. */
    cfg.byte_budget = 1;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx == NULL, "no context under tiny byte budget");

    /* Sink-allocation injection: context allocation itself succeeds, but
     * begin's sink staging fails with ALLOC_FAILED and the attempt is
     * consumed (state FAILED). Zero recorder calls beyond id generation,
     * which does not touch recorder state. */
    c30e_cctv_capture_test_fail_sink_alloc(true);
    cfg.byte_budget = C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated under injection");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_ALLOC_FAILED,
             "begin fails ALLOC_FAILED under injection");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_FAILED,
             "state FAILED on allocation failure");
    c30e_cctv_capture_context_destroy(ctx);

    c30e_cctv_capture_test_fail_sink_alloc(false);
    c30e_cctv_capture_test_reset();

    /* Recorder must be untouched by a failed context init / begin. */
    cfg.byte_budget = C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated after failures");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "recorder still usable");
    c30e_cctv_capture_context_destroy(ctx);
    return 0;
}

/* ---- Fixture 11: compile/runtime OFF path (MUST RUN LAST) ------------- */

static int t11_runtime_off_disabled(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    /* Force the runtime OFF tier: the disabled branch must hold regardless of
     * the recorder's global tier, which prior fixtures leave in an
     * unspecified state. */
    cfg.runtime_tier = C30E_CCTV_TIER_OFF;

    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");

    c30e_cctv_capture_status st = c30e_cctv_capture_begin(ctx);
    CHECK_EQ(st, C30E_CCTV_CAPTURE_DISABLED, "begin DISABLED at runtime OFF");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_DISABLED,
             "state DISABLED");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_DISABLED,
             "status DISABLED");

    c30e_cctv_event *slot = NULL;
    CHECK_EQ(c30e_cctv_capture_reserve_event(ctx, C30E_EV_TASK, &slot),
             C30E_CCTV_CAPTURE_DISABLED, "reserve DISABLED");
    CHECK_EQ(c30e_cctv_capture_emit_tag(ctx, 1), C30E_CCTV_CAPTURE_DISABLED,
             "emit DISABLED");

    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_DISABLED,
             "finalize DISABLED; no evidence");
    CHECK(ev == NULL, "no evidence bundle on disabled path");

    c30e_cctv_capture_context_destroy(ctx);
    return 0;
}

int main(void) {
    fprintf(stderr, "C30e E2.3b1 capture adapter fixtures (recorder-bound)\n");

    RUN_FIXTURE(t01_successful_lifecycle);
    RUN_FIXTURE(t02_foreign_bind_failure);
    RUN_FIXTURE(t03_emission_refusal);
    RUN_FIXTURE(t04_sink_full_loss);
    RUN_FIXTURE(t05_abandon_discard);
    RUN_FIXTURE(t06_validator_independence);
    RUN_FIXTURE(t07_identity_uniqueness);
    RUN_FIXTURE(t08_identity_exhaustion);
    RUN_FIXTURE(t10_partial_init_failure);
    RUN_FIXTURE(t09_registration_admission_failure);
    RUN_FIXTURE(t11_runtime_off_disabled);

    fprintf(stderr, "\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
