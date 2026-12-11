/*
 * C30e E2.1b — Minimal Standalone Recorder Deterministic Fixtures
 *
 * Build (isolated, no production integration):
 *   clang -std=c11 -I../c -DC30E_CCTV_ENABLED=1 -o test_c30e_cctv_fixtures \
 *     ../c/c30e_cctv_observer.c test_c30e_cctv_fixtures.c -lpthread
 *
 * Run with bounded timeout (see run_c30e_cctv_fixtures.sh):
 *   timeout 10s ./test_c30e_cctv_fixtures
 *
 * This file covers fixtures 2-15. Fixture 1 (actual compile-disabled argument
 * non-evaluation) is in test_c30e_cctv_compile_off.c and must be compiled with
 * C30E_CCTV_ENABLED=0.
 */

#define _GNU_SOURCE
#include "../c/c30e_cctv_observer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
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

/* Once a fixture fails, do not run later fixtures on possibly dirty recorder
 * state; report them as skipped instead of contaminating the results. */
#define RUN_FIXTURE(fn) do { \
    if (g_fail || r) { fprintf(stderr, "  SKIP: %s (prior failure)\n", #fn); } \
    else { r |= (fn)(); } \
} while (0)
#define OK(msg) do { fprintf(stderr, "  PASS: %s\n", (msg)); g_pass++; } while (0)

static void begin(const char *name) { fprintf(stderr, "\n=== %s ===\n", name); }

/* Revised conservation (E2.1c):
 *   attempted = accepted + capacity + retired + shutdown + conflict + invalid
 *   accepted  = committed + abandoned + outstanding
 *   committed = collected + lost + pending   (pending from real occupancy)
 *   registrations_attempted = registrations + dropped_admission
 * Allocation failure is an init-level class, not an attempted emission. */
static int verify_conservation(const char *where) {
    c30e_cctv_stats s;
    c30e_cctv_get_stats(&s);
    uint64_t drops = s.dropped_capacity + s.dropped_retired + s.dropped_shutdown +
                     s.dropped_conflict + s.dropped_invalid;
    CHECK_EQ(s.attempted, s.accepted + drops, "attempted = accepted + event drops");
    CHECK_EQ(s.accepted, s.committed + s.abandoned + s.outstanding,
             "accepted = committed + abandoned + outstanding");
    CHECK_EQ(s.committed, s.collected + s.lost + s.pending,
             "committed = collected + lost + pending");
    CHECK_EQ(s.registrations_attempted, s.registrations + s.dropped_admission,
             "registration attempts = registrations + admission failures");
    (void)where;
    return 0;
}

static c30e_cctv_config base_cfg(void) {
    c30e_cctv_config c;
    memset(&c, 0, sizeof(c));
    c.tier = C30E_CCTV_TIER_DETAILED;
    c.byte_budget = 16ULL * 1024ULL * 1024ULL;
    c.ring_capacity = 256;
    c.max_producers = 8;
    return c;
}

/* ---- 2. Runtime-disabled argument non-evaluation ---- */
static int t02_runtime_disabled_non_eval(void) {
    begin("02 runtime-disabled argument non-evaluation");
    volatile int side_id = 0, side_tag = 0;
    c30e_cctv_config off = base_cfg();
    off.tier = C30E_CCTV_TIER_OFF;
    CHECK_EQ(c30e_cctv_init(&off), C30E_CCTV_OK, "OFF init no-op");
    C30E_CCTV_EMIT_TAG((side_id++, 1u), (side_tag += 10, 77u));
    CHECK_EQ(side_id, 0, "producer-id argument not evaluated while OFF");
    CHECK_EQ(side_tag, 0, "tag argument not evaluated while OFF");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "OFF shutdown no-op");
    c30e_cctv_stats off_stats; c30e_cctv_get_stats(&off_stats);
    CHECK_EQ(off_stats.shutdown_refusals, 0, "OFF shutdown is not counted as a refusal");
    OK("runtime-disabled arguments not evaluated");
    return 0;
}

/* ---- 3. OFF init/shutdown then enabled init ---- */
static int t03_off_then_enabled(void) {
    begin("03 OFF init/shutdown then enabled init");
    c30e_cctv_config off = base_cfg();
    off.tier = C30E_CCTV_TIER_OFF;
    CHECK_EQ(c30e_cctv_init(&off), C30E_CCTV_OK, "OFF init");
    CHECK(!c30e_cctv_active(C30E_CCTV_TIER_BASELINE), "OFF not active");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "OFF shutdown");
    c30e_cctv_config cfg = base_cfg();
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "enabled init after OFF");
    CHECK(c30e_cctv_active(C30E_CCTV_TIER_DETAILED), "DETAILED active");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "enabled shutdown");
    OK("OFF no-op then enabled init works");
    return 0;
}

/* ---- 4. One producer, one event, one collected ---- */
static int t04_one_event(void) {
    begin("04 one producer / one event / one collected");
    c30e_cctv_config cfg = base_cfg();
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init");
    uint32_t pid;
    CHECK_EQ(c30e_cctv_producer_register(&pid), C30E_CCTV_OK, "register");
    CHECK_EQ(c30e_cctv_emit_tag(pid, 0xABCD1234ULL), C30E_CCTV_OK, "emit");

    c30e_cctv_sink sink;
    CHECK_EQ(c30e_cctv_sink_init(&sink, 16), C30E_CCTV_OK, "sink init");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "collector bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 1, "one collected");
    CHECK_EQ(sink.count, 1, "sink has one event");
    c30e_cctv_expected_event exp[] = {{ pid, 0, 0xABCD1234ULL }};
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 1), C30E_CCTV_OK, "identity+payload verified");
    CHECK(verify_conservation("t04") == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_producer_retire(pid), C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("one event identity and payload conserved");
    return 0;
}

/* ---- 5. Multiple producers with forced interleavings ---- */
/* Portable barrier (pthread_barrier_t is not available on macOS): */
typedef struct {
    pthread_mutex_t m;
    pthread_cond_t cv;
    unsigned generation;
    unsigned arrived;
    unsigned parties;
    bool aborted;                 /* set by bar_abort on a create/register failure */
} test_barrier;

static void bar_init(test_barrier *b, unsigned parties) {
    pthread_mutex_init(&b->m, NULL);
    pthread_cond_init(&b->cv, NULL);
    b->generation = 0; b->arrived = 0; b->parties = parties; b->aborted = false;
}
/* Returns false if aborted; callers must then stop and unwind. */
static bool bar_wait(test_barrier *b) {
    pthread_mutex_lock(&b->m);
    if (b->aborted) { pthread_mutex_unlock(&b->m); return false; }
    unsigned gen = b->generation;
    if (++b->arrived == b->parties) {
        b->arrived = 0; b->generation++;
        pthread_cond_broadcast(&b->cv);
    } else {
        while (b->generation == gen && !b->aborted)
            pthread_cond_wait(&b->cv, &b->m);
    }
    bool ok = !b->aborted;
    pthread_mutex_unlock(&b->m);
    return ok;
}
static void bar_abort(test_barrier *b) {
    pthread_mutex_lock(&b->m);
    b->aborted = true;
    pthread_cond_broadcast(&b->cv);
    pthread_mutex_unlock(&b->m);
}
static void bar_free(test_barrier *b) {
    pthread_cond_destroy(&b->cv);
    pthread_mutex_destroy(&b->m);
}

typedef struct { uint32_t pid; test_barrier *bar; uint64_t tag1, tag2; } inter_arg;
static void *inter_thread(void *p) {
    inter_arg *a = (inter_arg *)p;
    /* Producer ownership is bound to the registering thread. Even on a
     * registration failure the worker participates in both generations so a
     * healthy main thread is never left waiting at the barrier. */
    if (c30e_cctv_producer_register(&a->pid) != C30E_CCTV_OK) {
        bar_wait(a->bar); bar_wait(a->bar);
        return NULL;
    }
    c30e_cctv_emit_tag(a->pid, a->tag1);
    if (!bar_wait(a->bar)) { c30e_cctv_producer_retire(a->pid); return NULL; }
    c30e_cctv_emit_tag(a->pid, a->tag2);
    if (!bar_wait(a->bar)) { c30e_cctv_producer_retire(a->pid); return NULL; }
    c30e_cctv_producer_retire(a->pid);
    return NULL;
}

static int t05_interleaved(void) {
    begin("05 multiple producers, forced interleaving");
    c30e_cctv_config cfg = base_cfg();
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init");
    test_barrier bar;
    bar_init(&bar, 3);
    pthread_t th[3]; inter_arg arg[3];
    int created = 0;
    bool create_failed = false;
    for (int i = 0; i < 3; i++) {
        arg[i].pid = UINT32_MAX; arg[i].bar = &bar;
        arg[i].tag1 = 1000 + i; arg[i].tag2 = 2000 + i;
        if (pthread_create(&th[i], NULL, inter_thread, &arg[i]) != 0) {
            fprintf(stderr, "  FAIL: create (line %d)\n", __LINE__);
            g_fail++; create_failed = true; break;
        }
        created++;
    }
    /* A short thread set can never satisfy parties=3: release every waiter,
     * then join only the threads that actually exist before the stack barrier
     * goes out of scope. */
    if (create_failed) bar_abort(&bar);
    for (int i = 0; i < created; i++) pthread_join(th[i], NULL);
    bar_free(&bar);
    if (create_failed) return -1;

    c30e_cctv_sink sink;
    CHECK_EQ(c30e_cctv_sink_init(&sink, 32), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 6, "six collected");
    c30e_cctv_expected_event exp[6];
    for (int i = 0; i < 3; i++) {
        CHECK(arg[i].pid != UINT32_MAX, "thread registered a producer");
        exp[2*i]     = (c30e_cctv_expected_event){ arg[i].pid, 0, 1000 + i };
        exp[2*i + 1] = (c30e_cctv_expected_event){ arg[i].pid, 1, 2000 + i };
    }
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 6), C30E_CCTV_OK, "exact identities/payloads");
    CHECK(verify_conservation("t05") == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("forced interleavings conserved per producer identity");
    return 0;
}

/* ---- 6. Exact identity and payload conservation (distinct producers) ---- */
static int t06_exact_identity(void) {
    begin("06 exact identity and payload conservation");
    c30e_cctv_config cfg = base_cfg();
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init");
    uint32_t a, b;
    CHECK_EQ(c30e_cctv_producer_register(&a), C30E_CCTV_OK, "reg a");
    CHECK_EQ(c30e_cctv_producer_register(&b), C30E_CCTV_OK, "reg b");
    CHECK(a != b, "distinct identities");
    CHECK_EQ(c30e_cctv_emit_tag(a, 11), C30E_CCTV_OK, "a tag1");
    CHECK_EQ(c30e_cctv_emit_tag(b, 22), C30E_CCTV_OK, "b tag1");
    CHECK_EQ(c30e_cctv_emit_tag(a, 33), C30E_CCTV_OK, "a tag2");

    c30e_cctv_sink sink;
    CHECK_EQ(c30e_cctv_sink_init(&sink, 16), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 3, "three collected");
    c30e_cctv_expected_event exp[] = {
        { a, 0, 11 }, { b, 0, 22 }, { a, 1, 33 }
    };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 3), C30E_CCTV_OK, "exact set verified");
    CHECK_EQ(sink.duplicates, 0, "no duplicates");
    CHECK_EQ(sink.unexpected, 0, "no unexpected events");
    CHECK_EQ(sink.missing, 0, "no missing events");
    CHECK(verify_conservation("t06") == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_producer_retire(a), C30E_CCTV_OK, "retire a");
    CHECK_EQ(c30e_cctv_producer_retire(b), C30E_CCTV_OK, "retire b");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("exact identity/payload set verified independently");
    return 0;
}

/* ---- 7. Repeated collection without duplicates ---- */
static int t07_repeated_collect(void) {
    begin("07 repeated collection without duplicates");
    c30e_cctv_config cfg = base_cfg();
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init");
    uint32_t p;
    CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    for (int i = 0; i < 10; i++) CHECK_EQ(c30e_cctv_emit_tag(p, 500 + i), C30E_CCTV_OK, "emit");

    c30e_cctv_sink sink;
    CHECK_EQ(c30e_cctv_sink_init(&sink, 32), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 10, "first collect 10");
    CHECK_EQ(c30e_cctv_collect(&sink), 0, "second collect 0");
    CHECK_EQ(c30e_cctv_collect(&sink), 0, "third collect 0");
    CHECK_EQ(sink.count, 10, "still exactly 10");
    CHECK_EQ(sink.duplicates, 0, "no duplicates");
    c30e_cctv_expected_event exp[10];
    for (int i = 0; i < 10; i++) exp[i] = (c30e_cctv_expected_event){ p, (uint32_t)i, 500 + i };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 10), C30E_CCTV_OK, "set verified");
    CHECK(verify_conservation("t07") == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("repeated collection produced no duplicates");
    return 0;
}

/* ---- 8. Actual configured ring overflow ---- */
static int t08_overflow(void) {
    begin("08 configured ring overflow accounting");
    c30e_cctv_config cfg = base_cfg();
    cfg.ring_capacity = 8;
    cfg.max_producers = 2;
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init");
    uint32_t p;
    CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    int ok = 0, drop = 0;
    for (int i = 0; i < 20; i++) {
        if (c30e_cctv_emit_tag(p, 700 + i) == C30E_CCTV_OK) ok++; else drop++;
    }
    CHECK_EQ(ok, 7, "capacity-1 events accepted");
    CHECK_EQ(drop, 13, "13 overflow drops");
    c30e_cctv_stats st;
    c30e_cctv_get_stats(&st);
    CHECK_EQ(st.dropped_capacity, 13, "capacity drops counted");
    CHECK(verify_conservation("t08") == 0, "conservation");
    c30e_cctv_sink sink;
    CHECK_EQ(c30e_cctv_sink_init(&sink, 32), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 7, "7 collected");
    CHECK_EQ(sink.count, 7, "sink has 7");
    CHECK(verify_conservation("t08b") == 0, "conservation after collect");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("real ring overflow counted and conserved");
    return 0;
}

/* ---- 9. Producer admission exhaustion ---- */
static int t09_admission(void) {
    begin("09 producer admission exhaustion");
    c30e_cctv_config cfg = base_cfg();
    cfg.max_producers = 4;
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init");
    uint32_t ids[4];
    for (int i = 0; i < 4; i++) CHECK_EQ(c30e_cctv_producer_register(&ids[i]), C30E_CCTV_OK, "register");
    uint32_t extra = 0;
    CHECK_EQ(c30e_cctv_producer_register(&extra), C30E_CCTV_EXHAUSTED, "5th refused");
    CHECK_EQ(extra, UINT32_MAX, "no id on refusal");
    for (int i = 0; i < 4; i++) for (int j = i+1; j < 4; j++) CHECK(ids[i] != ids[j], "unique ids");
    c30e_cctv_stats st;
    c30e_cctv_get_stats(&st);
    CHECK_EQ(st.dropped_admission, 1, "admission drop counted");
    CHECK_EQ(st.registrations, 4, "four registrations");
    CHECK(verify_conservation("t09") == 0, "conservation");
    for (int i = 0; i < 4; i++) CHECK_EQ(c30e_cctv_producer_retire(ids[i]), C30E_CCTV_OK, "retire");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("admission exhaustion enforced and counted");
    return 0;
}

/* ---- 10. Producer turnover exceeding 256 registrations ---- */
static int t10_turnover(void) {
    begin("10 turnover exceeding 256 registrations");
    c30e_cctv_config cfg = base_cfg();
    cfg.max_producers = C30E_CCTV_MAX_PRODUCERS_HARD;
    cfg.ring_capacity = 2;
    cfg.byte_budget = 512ULL * 1024ULL * 1024ULL;
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init with 256 slots");
    uint32_t ids[C30E_CCTV_MAX_PRODUCERS_HARD];
    for (int i = 0; i < C30E_CCTV_MAX_PRODUCERS_HARD; i++)
        CHECK_EQ(c30e_cctv_producer_register(&ids[i]), C30E_CCTV_OK, "register");
    uint32_t over = 1;
    CHECK_EQ(c30e_cctv_producer_register(&over), C30E_CCTV_EXHAUSTED, "257th refused");
    c30e_cctv_run_manifest manifest;
    CHECK_EQ(c30e_cctv_get_manifest(&manifest), C30E_CCTV_OK, "manifest copy");
    CHECK_EQ(manifest.registry_slots, C30E_CCTV_MAX_PRODUCERS_HARD, "256 slots");
    CHECK_EQ(manifest.buffer_capacity_events,
             (uint64_t)C30E_CCTV_MAX_PRODUCERS_HARD * cfg.ring_capacity, "capacity events");
    for (int i = 0; i < C30E_CCTV_MAX_PRODUCERS_HARD; i++) {
        CHECK_EQ(ids[i], (uint32_t)i, "monotonic non-reused id");
        CHECK_EQ(c30e_cctv_producer_retire(ids[i]), C30E_CCTV_OK, "retire");
    }
    c30e_cctv_stats st;
    c30e_cctv_get_stats(&st);
    CHECK_EQ(st.registrations, C30E_CCTV_MAX_PRODUCERS_HARD, "256 registrations");
    CHECK_EQ(st.dropped_admission, 1, "one exhaustion drop");
    CHECK(verify_conservation("t10") == 0, "conservation");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("identities stable/non-reused across 256 registrations");
    return 0;
}

/* ---- 11. Retirement with pending events ---- */
static int t11_retire_pending(void) {
    begin("11 retirement with pending events");
    c30e_cctv_config cfg = base_cfg();
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init");
    uint32_t p;
    CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    for (int i = 0; i < 5; i++) CHECK_EQ(c30e_cctv_emit_tag(p, 900 + i), C30E_CCTV_OK, "emit");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire with pending");
    CHECK_EQ(c30e_cctv_reserve_event(p, C30E_EV_TASK) == NULL ? C30E_CCTV_OK : C30E_CCTV_INVALID,
             C30E_CCTV_OK, "retired ring refuses writes");
    /* Shutdown must refuse: pending events still owned by retired ring. */
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_INCOMPLETE, "shutdown refuses pending");

    c30e_cctv_sink sink;
    CHECK_EQ(c30e_cctv_sink_init(&sink, 16), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 5, "collector reads retired ring");
    CHECK_EQ(sink.count, 5, "5 events from retired ring");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    c30e_cctv_expected_event exp[5];
    for (int i = 0; i < 5; i++) exp[i] = (c30e_cctv_expected_event){ p, (uint32_t)i, 900 + i };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 5), C30E_CCTV_OK, "retired-ring payloads verified");
    CHECK(verify_conservation("t11") == 0, "conservation");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown after quiescence");
    OK("retirement keeps ring readable until collected");
    return 0;
}

/* ---- 12. Insufficient byte budget / allocation failure ---- */
static int t12_budget(void) {
    begin("12 insufficient byte budget");
    c30e_cctv_config tiny = base_cfg();
    tiny.byte_budget = 1;
    CHECK_EQ(c30e_cctv_init(&tiny), C30E_CCTV_NOMEM, "tiny budget refused");
    c30e_cctv_stats st;
    c30e_cctv_get_stats(&st);
    CHECK(st.dropped_allocation >= 1, "allocation drop accounted");
    CHECK(!c30e_cctv_active(C30E_CCTV_TIER_DETAILED), "not active after failure");
    c30e_cctv_config good = base_cfg();
    CHECK_EQ(c30e_cctv_init(&good), C30E_CCTV_OK, "re-init with valid budget");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("insufficient budget refused without underflow; allocation drop counted");
    return 0;
}

/* ---- 13. Shutdown refusal while producers remain active ---- */
static int t13_busy_shutdown(void) {
    begin("13 shutdown refusal while producer active");
    c30e_cctv_config cfg = base_cfg();
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init");
    uint32_t p;
    CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    CHECK_EQ(c30e_cctv_emit_tag(p, 1), C30E_CCTV_OK, "emit");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_BUSY, "active producer -> BUSY");
    c30e_cctv_stats refused; c30e_cctv_get_stats(&refused);
    CHECK_EQ(refused.shutdown_refusals, 1, "BUSY refusal accounted");
    CHECK(c30e_cctv_active(C30E_CCTV_TIER_DETAILED), "still active after refusal");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_INCOMPLETE, "pending -> INCOMPLETE");
    c30e_cctv_get_stats(&refused);
    CHECK_EQ(refused.shutdown_refusals, 2, "INCOMPLETE refusal accounted");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind collector for discard");
    CHECK_EQ(c30e_cctv_ring_discard_pending(p), C30E_CCTV_OK, "explicitly lose pending");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown after accounted loss");
    OK("shutdown refused while busy; explicit loss accounted");
    return 0;
}

/* ---- 14. Successful shutdown after quiescence ---- */
static int t14_quiescent_shutdown(void) {
    begin("14 successful shutdown after quiescence");
    c30e_cctv_config cfg = base_cfg();
    CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init");
    uint32_t p;
    CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    CHECK_EQ(c30e_cctv_emit_tag(p, 42), C30E_CCTV_OK, "emit");
    c30e_cctv_sink sink;
    CHECK_EQ(c30e_cctv_sink_init(&sink, 4), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 1, "collect");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown OK");
    CHECK(!c30e_cctv_active(C30E_CCTV_TIER_BASELINE), "tier OFF after shutdown");
    OK("quiescent shutdown succeeded");
    return 0;
}

/* ---- 15. Clean repeated init/shutdown ---- */
static int t15_repeated(void) {
    begin("15 clean repeated init/shutdown");
    for (int round = 0; round < 3; round++) {
        c30e_cctv_config cfg = base_cfg();
        CHECK_EQ(c30e_cctv_init(&cfg), C30E_CCTV_OK, "init round");
        uint32_t p;
        CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register round");
        CHECK_EQ(c30e_cctv_emit_tag(p, 100 + round), C30E_CCTV_OK, "emit round");
        c30e_cctv_sink sink;
        CHECK_EQ(c30e_cctv_sink_init(&sink, 4), C30E_CCTV_OK, "sink round");
        CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind round");
        CHECK_EQ(c30e_cctv_collect(&sink), 1, "collect round");
        c30e_cctv_expected_event exp[] = {{ p, 0, 100 + round }};
        CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 1), C30E_CCTV_OK, "verify round");
        CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind round");
        CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire round");
        c30e_cctv_sink_free(&sink);
        CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown round");
    }
    OK("three clean init/shutdown cycles");
    return 0;
}

int main(void) {
    fprintf(stderr, "C30e E2.1b Minimal Recorder — deterministic fixtures (2-15)\n");
    int r = 0;
    RUN_FIXTURE(t02_runtime_disabled_non_eval);
    RUN_FIXTURE(t03_off_then_enabled);
    RUN_FIXTURE(t04_one_event);
    RUN_FIXTURE(t05_interleaved);
    RUN_FIXTURE(t06_exact_identity);
    RUN_FIXTURE(t07_repeated_collect);
    RUN_FIXTURE(t08_overflow);
    RUN_FIXTURE(t09_admission);
    RUN_FIXTURE(t10_turnover);
    RUN_FIXTURE(t11_retire_pending);
    RUN_FIXTURE(t12_budget);
    RUN_FIXTURE(t13_busy_shutdown);
    RUN_FIXTURE(t14_quiescent_shutdown);
    RUN_FIXTURE(t15_repeated);
    fprintf(stderr, "\nResults: %d passed, %d failed\n", g_pass, g_fail);
    if (g_fail || r) { fprintf(stderr, "OVERALL: FAIL\n"); return 1; }
    fprintf(stderr, "OVERALL: PASS\n");
    return 0;
}