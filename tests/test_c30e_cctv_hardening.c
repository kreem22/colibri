/*
 * C30e E2.1e — Hardening fixtures (16-37), isolated, provided only.
 *
 * Build (no production integration):
 *   clang -std=c11 -I../c -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_TEST_HOOKS=1 \
 *     -o test_c30e_cctv_hardening \
 *     ../c/c30e_cctv_observer.c test_c30e_cctv_hardening.c -lpthread
 *
 * Run with bounded timeout (see run_c30e_cctv_fixtures.sh):
 *   timeout 10s ./test_c30e_cctv_hardening
 *
 * The allocation-injection API is compile-gated; this translation unit and the
 * observer must both be built with C30E_CCTV_TEST_HOOKS.
 */

#define _GNU_SOURCE
#ifndef C30E_CCTV_TEST_HOOKS
#error "hardening fixtures require -DC30E_CCTV_TEST_HOOKS=1"
#endif
#include "../c/c30e_cctv_observer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <sched.h>
#include <pthread.h>

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { \
    fprintf(stderr, "  FAIL: %s (line %d)\n", (msg), __LINE__); g_fail++; return -1; } } while (0)
#define CHECK_EQ(a, b, msg) do { \
    unsigned long long _a = (unsigned long long)(a), _b = (unsigned long long)(b); \
    if (_a != _b) { fprintf(stderr, "  FAIL: %s (%llu != %llu, line %d)\n", \
                    (msg), _a, _b, __LINE__); g_fail++; return -1; } } while (0)
/* Between pthread_create and pthread_join a fixture must never return early:
 * CHECK_SOFT records the failure but lets all barrier generations complete and
 * the worker be joined, so no thread can access an expired stack barrier. */
#define CHECK_SOFT(cond, msg) do { if (!(cond)) { \
    fprintf(stderr, "  FAIL: %s (line %d)\n", (msg), __LINE__); g_fail++; } } while (0)
/* Once a fixture fails, do not run later fixtures on possibly dirty recorder
 * state; report them as skipped instead of contaminating the results. */
#define RUN_FIXTURE(fn) do { \
    if (g_fail || r) { fprintf(stderr, "  SKIP: %s (prior failure)\n", #fn); } \
    else { r |= (fn)(); } \
} while (0)
#define OK(msg) do { fprintf(stderr, "  PASS: %s\n", (msg)); g_pass++; } while (0)
static void begin(const char *n) { fprintf(stderr, "\n=== %s ===\n", n); }

static int conserve(void) {
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    uint64_t drops = s.dropped_capacity + s.dropped_retired + s.dropped_shutdown +
                     s.dropped_conflict + s.dropped_invalid;
    CHECK_EQ(s.attempted, s.accepted + drops, "event conservation");
    CHECK_EQ(s.accepted, s.committed + s.abandoned + s.outstanding, "reservation conservation");
    CHECK_EQ(s.committed, s.collected + s.lost + s.pending, "publication conservation");
    CHECK_EQ(s.registrations_attempted, s.registrations + s.dropped_admission, "registration conservation");
    /* owner_violations and shutdown_refusals are deliberately out-of-band. */
    return 0;
}

static c30e_cctv_config cfg_new(void) {
    c30e_cctv_config c; memset(&c, 0, sizeof(c));
    c.tier = C30E_CCTV_TIER_DETAILED;
    c.byte_budget = 16ULL * 1024ULL * 1024ULL;
    c.ring_capacity = 8;
    c.max_producers = 8;
    return c;
}

/* Portable two-party handshake (pthread_barrier_t is unavailable on macOS). */
typedef struct {
    pthread_mutex_t m;
    pthread_cond_t cv;
    unsigned generation, arrived, parties;
} hbarrier;
static void hb_init(hbarrier *b, unsigned parties) {
    pthread_mutex_init(&b->m, NULL);
    pthread_cond_init(&b->cv, NULL);
    b->generation = 0; b->arrived = 0; b->parties = parties;
}
static void hb_wait(hbarrier *b) {
    pthread_mutex_lock(&b->m);
    unsigned gen = b->generation;
    if (++b->arrived == b->parties) {
        b->arrived = 0; b->generation++;
        pthread_cond_broadcast(&b->cv);
    } else {
        while (b->generation == gen) pthread_cond_wait(&b->cv, &b->m);
    }
    pthread_mutex_unlock(&b->m);
}
/* Number of completed barrier generations; asserted at fixture end so a
 * missing/extra participant is detected on every normal and error path. */
static unsigned hb_generation(hbarrier *b) {
    unsigned g;
    pthread_mutex_lock(&b->m); g = b->generation; pthread_mutex_unlock(&b->m);
    return g;
}
static void hb_free(hbarrier *b) {
    pthread_cond_destroy(&b->cv);
    pthread_mutex_destroy(&b->m);
}

/* ---- 16. Two-phase handshake per batch: publish ack, collect ack ---- */
/* Ring capacity 8 provides 7 usable slots; a batch of 6 never overflows.
 * Per batch: producer emits 6; BOTH acknowledge publication; collector takes
 * exactly 6; BOTH acknowledge collection; only then may the next batch start.
 * Three batches force wraparound and slot reuse. Six barrier generations total. */
typedef struct {
    uint32_t pid;
    hbarrier *bar;
    int rc[18];
} pub16_arg;
static void *pub16_thread(void *p) {
    pub16_arg *a = (pub16_arg *)p;
    if (c30e_cctv_producer_register(&a->pid) != C30E_CCTV_OK) {
        for (int i = 0; i < 18; i++) a->rc[i] = C30E_CCTV_INVALID;
        for (int b = 0; b < 6; b++) hb_wait(a->bar);   /* keep both phases matched */
        return NULL;
    }
    for (int batch = 0; batch < 3; batch++) {
        for (int j = 0; j < 6; j++) {
            int idx = batch * 6 + j;
            a->rc[idx] = c30e_cctv_emit_tag(a->pid, 2000 + idx);
        }
        hb_wait(a->bar);   /* phase 1: both acknowledge publication */
        hb_wait(a->bar);   /* phase 2: both acknowledge collection */
    }
    c30e_cctv_producer_retire(a->pid);
    return NULL;
}
static int t16_concurrent_publish(void) {
    begin("16 two-phase publish/collect handshake with wrap and reuse");
    int sf = g_fail;
    c30e_cctv_config c = cfg_new();            /* ring_capacity = 8 */
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    c30e_cctv_sink sink;
    CHECK_EQ(c30e_cctv_sink_init(&sink, 32), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    hbarrier bar; hb_init(&bar, 2);
    pub16_arg arg; memset(&arg, 0, sizeof(arg));
    arg.bar = &bar; arg.pid = UINT32_MAX;
    pthread_t th;
    if (pthread_create(&th, NULL, pub16_thread, &arg) != 0) {
        hb_free(&bar);
        CHECK(0, "create");
        return -1;
    }
    for (int batch = 0; batch < 3; batch++) {
        hb_wait(&bar);                              /* publication ack */
        CHECK_SOFT(c30e_cctv_collect(&sink) == 6, "exactly six collected per batch");
        hb_wait(&bar);                              /* collection ack: next batch may start */
    }
    pthread_join(th, NULL);
    CHECK_EQ(hb_generation(&bar), 6u, "six completed barrier generations");
    hb_free(&bar);
    CHECK(arg.pid != UINT32_MAX, "worker registered a producer");
    for (int i = 0; i < 18; i++) CHECK_EQ(arg.rc[i], C30E_CCTV_OK, "every emission checked");
    CHECK_EQ(sink.count, 18, "all eighteen events collected");
    c30e_cctv_expected_event exp[18];
    for (int i = 0; i < 18; i++)
        exp[i] = (c30e_cctv_expected_event){ arg.pid, (uint32_t)i, 2000 + i };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 18), C30E_CCTV_OK, "exact identities/payloads");
    CHECK_EQ(sink.duplicates, 0, "no duplicates");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    if (g_fail == sf) OK("two-phase handshake; wraparound and reuse conserved");
    return 0;
}

/* ---- 17. Ring wraparound and slot reuse ---- */
static int t17_wraparound(void) {
    begin("17 ring wraparound and slot reuse");
    c30e_cctv_config c = cfg_new();
    c.ring_capacity = 4;
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    for (int i = 0; i < 3; i++) CHECK_EQ(c30e_cctv_emit_tag(p, 3000 + i), C30E_CCTV_OK, "first batch");
    c30e_cctv_sink sink; CHECK_EQ(c30e_cctv_sink_init(&sink, 16), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 3, "first collect");
    for (int i = 3; i < 6; i++) CHECK_EQ(c30e_cctv_emit_tag(p, 3000 + i), C30E_CCTV_OK, "second batch");
    CHECK_EQ(c30e_cctv_collect(&sink), 3, "second collect after wrap");
    CHECK_EQ(sink.count, 6, "six distinct events");
    c30e_cctv_expected_event exp[6];
    for (int i = 0; i < 6; i++) exp[i] = (c30e_cctv_expected_event){ p, (uint32_t)i, 3000 + i };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 6), C30E_CCTV_OK, "wrap identities verified");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("wraparound reused slots without duplication");
    return 0;
}

/* ---- 18. Outstanding reservation abandoned on retirement ---- */
static int t18_abandon(void) {
    begin("18 outstanding reservation abandoned on retirement");
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    c30e_cctv_event *e = c30e_cctv_reserve_event(p, C30E_EV_TASK);
    CHECK(e != NULL, "reservation outstanding");
    c30e_cctv_stats before; c30e_cctv_get_stats(&before);
    CHECK_EQ(before.outstanding, 1, "outstanding counted before retire");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire with reservation");
    c30e_cctv_stats after; c30e_cctv_get_stats(&after);
    CHECK_EQ(after.outstanding, 0, "outstanding cleared");
    CHECK_EQ(after.abandoned, 1, "abandoned counted");
    CHECK_EQ(after.committed, 0, "nothing published");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("outstanding reservation abandoned and accounted");
    return 0;
}

/* ---- 19. Collector contention and conflicting discard ---- */
static void *wrong_collector(void *arg) {
    uint32_t pid = *(uint32_t *)arg;
    c30e_cctv_sink s;
    if (c30e_cctv_sink_init(&s, 4) != C30E_CCTV_OK) return NULL;
    *(uint32_t *)arg = c30e_cctv_collect(&s);          /* refused */
    c30e_cctv_ring_discard_pending(pid);               /* refused */
    c30e_cctv_collector_unbind();                      /* refused */
    c30e_cctv_sink_free(&s);
    return NULL;
}
static int t19_collector_contention(void) {
    begin("19 collector contention / conflicting discard");
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    CHECK_EQ(c30e_cctv_emit_tag(p, 77), C30E_CCTV_OK, "emit");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind owner");
    CHECK(c30e_cctv_collector_is_owner(), "owner recognised");
    uint32_t arg = p;
    pthread_t th; CHECK_EQ(pthread_create(&th, NULL, wrong_collector, &arg), 0, "create");
    pthread_join(th, NULL);
    CHECK_EQ(arg, 0, "non-owner collected nothing");
    CHECK(c30e_cctv_collector_is_owner(), "unauthorized unbind refused");
    c30e_cctv_stats vs; c30e_cctv_get_stats(&vs);
    CHECK_EQ(vs.owner_violations, 3, "collect/discard/unbind misuse counted out-of-band");
    c30e_cctv_sink sink; CHECK_EQ(c30e_cctv_sink_init(&sink, 4), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collect(&sink), 1, "owner still collects");
    CHECK_EQ(sink.count, 1, "one event");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "owner unbinds");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("collector ownership enforced; conflicting operations refused");
    return 0;
}

/* ---- 20. Lifecycle admission/shutdown boundaries ---- */
static int t20_lifecycle_boundaries(void) {
    begin("20 lifecycle admission/shutdown boundaries");
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "idempotent init while active");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_BUSY, "shutdown refused while active");
    CHECK(c30e_cctv_active(C30E_CCTV_TIER_DETAILED), "still active after refusal");
    uint32_t extra; CHECK_EQ(c30e_cctv_producer_register(&extra), C30E_CCTV_OK,
                      "registration works after restored lifecycle");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire p");
    CHECK_EQ(c30e_cctv_producer_retire(extra), C30E_CCTV_OK, "retire extra");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown after quiescence");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "repeat shutdown no-op");
    OK("admission/shutdown boundaries serialized");
    return 0;
}

/* ---- 21. Sink-full then successful retry ---- */
static int t21_sink_full_retry(void) {
    begin("21 sink-full then successful collection retry");
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    for (int i = 0; i < 5; i++) CHECK_EQ(c30e_cctv_emit_tag(p, 4000 + i), C30E_CCTV_OK, "emit");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    c30e_cctv_sink small; CHECK_EQ(c30e_cctv_sink_init(&small, 2), C30E_CCTV_OK, "small sink");
    CHECK_EQ(c30e_cctv_collect(&small), 2, "two accepted before full");
    c30e_cctv_sink rest; CHECK_EQ(c30e_cctv_sink_init(&rest, 8), C30E_CCTV_OK, "larger sink");
    CHECK_EQ(c30e_cctv_collect(&rest), 3, "retry collects remaining three");
    c30e_cctv_expected_event e1[] = { {p,0,4000},{p,1,4001} };
    c30e_cctv_expected_event e2[] = { {p,2,4002},{p,3,4003},{p,4,4004} };
    CHECK_EQ(c30e_cctv_sink_verify(&small, e1, 2), C30E_CCTV_OK, "first two verified");
    CHECK_EQ(c30e_cctv_sink_verify(&rest, e2, 3), C30E_CCTV_OK, "remaining three verified");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&small); c30e_cctv_sink_free(&rest);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("sink-full retried without event loss");
    return 0;
}

/* ---- 22. Independent missing/unexpected/duplicate detection ---- */
/* Actual sink: A (0,0,10), B (0,1,11), C (1,0,20).
 * expected {A,C}: B unexpected, nothing missing.
 * expected {A,C,D} with D absent: B unexpected, D missing.
 * A separate sink with a duplicate A verifies duplicate detection alone. */
static int t22_sink_detection(void) {
    begin("22 independent missing/unexpected/duplicate detection");
    c30e_cctv_sink s; CHECK_EQ(c30e_cctv_sink_init(&s, 8), C30E_CCTV_OK, "sink");
    c30e_cctv_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.hdr.producer_id = 0; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 10;
    CHECK_EQ(c30e_cctv_sink_offer(&s, &ev), C30E_CCTV_OK, "offer A");
    ev.hdr.producer_sequence = 1; ev.hdr.task_id = 11;
    CHECK_EQ(c30e_cctv_sink_offer(&s, &ev), C30E_CCTV_OK, "offer B");
    ev.hdr.producer_id = 1; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 20;
    CHECK_EQ(c30e_cctv_sink_offer(&s, &ev), C30E_CCTV_OK, "offer C");

    c30e_cctv_expected_event exp1[] = { {0,0,10},{1,0,20} };      /* A, C */
    CHECK_EQ(c30e_cctv_sink_verify(&s, exp1, 2), C30E_CCTV_INVALID, "unexpected-only detected");
    CHECK_EQ(s.unexpected, 1, "B is the one unexpected event");
    CHECK_EQ(s.missing, 0, "no expected event is missing");

    c30e_cctv_expected_event exp2[] = { {0,0,10},{1,0,20},{1,1,99} }; /* A, C, absent D */
    CHECK_EQ(c30e_cctv_sink_verify(&s, exp2, 3), C30E_CCTV_INVALID, "missing+unexpected detected");
    CHECK_EQ(s.unexpected, 1, "B still unexpected");
    CHECK_EQ(s.missing, 1, "independent D is missing");

    /* Duplicate detection in isolation on a clean sink. */
    c30e_cctv_sink dup; CHECK_EQ(c30e_cctv_sink_init(&dup, 8), C30E_CCTV_OK, "dup sink");
    memset(&ev, 0, sizeof(ev));
    ev.hdr.producer_id = 0; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 10;
    CHECK_EQ(c30e_cctv_sink_offer(&dup, &ev), C30E_CCTV_OK, "dup offer A");
    ev.hdr.producer_sequence = 1; ev.hdr.task_id = 11;
    CHECK_EQ(c30e_cctv_sink_offer(&dup, &ev), C30E_CCTV_OK, "dup offer B");
    ev.hdr.producer_id = 1; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 20;
    CHECK_EQ(c30e_cctv_sink_offer(&dup, &ev), C30E_CCTV_OK, "dup offer C");
    memset(&ev, 0, sizeof(ev));
    ev.hdr.producer_id = 0; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 10;
    CHECK_EQ(c30e_cctv_sink_offer(&dup, &ev), C30E_CCTV_DUPLICATE, "duplicate A refused");
    CHECK_EQ(dup.duplicates, 1, "duplicate counted");
    c30e_cctv_expected_event all[] = { {0,0,10},{0,1,11},{1,0,20} };
    CHECK_EQ(c30e_cctv_sink_verify(&dup, all, 3), C30E_CCTV_INVALID, "duplicate makes verify fail");
    CHECK_EQ(dup.missing, 0, "no missing events on dup sink");
    CHECK_EQ(dup.unexpected, 0, "no unexpected events on dup sink");

    /* Verifier still accepts a genuinely complete, duplicate-free set. */
    c30e_cctv_sink clean; CHECK_EQ(c30e_cctv_sink_init(&clean, 8), C30E_CCTV_OK, "clean sink");
    memset(&ev, 0, sizeof(ev));
    ev.hdr.producer_id = 0; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 10;
    CHECK_EQ(c30e_cctv_sink_offer(&clean, &ev), C30E_CCTV_OK, "clean A");
    ev.hdr.producer_sequence = 1; ev.hdr.task_id = 11;
    CHECK_EQ(c30e_cctv_sink_offer(&clean, &ev), C30E_CCTV_OK, "clean B");
    ev.hdr.producer_id = 1; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 20;
    CHECK_EQ(c30e_cctv_sink_offer(&clean, &ev), C30E_CCTV_OK, "clean C");
    CHECK_EQ(c30e_cctv_sink_verify(&clean, all, 3), C30E_CCTV_OK, "complete set still verifies");

    c30e_cctv_sink_free(&clean); c30e_cctv_sink_free(&dup); c30e_cctv_sink_free(&s);
    OK("missing, unexpected and duplicate detected independently; verifier intact");
    return 0;
}

/* ---- 23. Exact accounting of explicitly discarded events ---- */
static int t23_discard_accounting(void) {
    begin("23 explicit discard accounting");
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    for (int i = 0; i < 4; i++) CHECK_EQ(c30e_cctv_emit_tag(p, 5000 + i), C30E_CCTV_OK, "emit");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_ring_discard_pending(p), C30E_CCTV_OK, "discard pending");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_EQ(s.lost, 4, "four lost");
    CHECK_EQ(s.pending, 0, "no pending");
    CHECK_EQ(s.collected, 0, "nothing collected");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("discarded events exactly accounted");
    return 0;
}

/* ---- 24. Both allocation-failure paths and budget rejection ---- */
static int t24_alloc_injection(void) {
    begin("24 first/second allocation failure vs budget rejection");
    c30e_cctv_config good = cfg_new();
    good.byte_budget = 512ULL * 1024ULL * 1024ULL;

    c30e_cctv_test_inject_alloc_failure(1);            /* ring descriptors */
    CHECK_EQ(c30e_cctv_init(&good), C30E_CCTV_NOMEM, "first calloc failure");
    CHECK(!c30e_cctv_active(C30E_CCTV_TIER_DETAILED), "inactive after first failure");
    c30e_cctv_test_inject_alloc_failure(0);

    c30e_cctv_test_inject_alloc_failure(2);            /* event store */
    CHECK_EQ(c30e_cctv_init(&good), C30E_CCTV_NOMEM, "second calloc failure");
    CHECK(!c30e_cctv_active(C30E_CCTV_TIER_DETAILED), "inactive after second failure");
    c30e_cctv_test_inject_alloc_failure(0);

    c30e_cctv_config tiny = cfg_new();
    tiny.byte_budget = 1;
    CHECK_EQ(c30e_cctv_init(&tiny), C30E_CCTV_NOMEM, "budget rejection");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_EQ(s.dropped_allocation, 3, "both calloc failures plus budget rejection counted");
    CHECK_EQ(c30e_cctv_init(&good), C30E_CCTV_OK, "valid init after all failures");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("both real allocation failures distinct from budget rejection");
    return 0;
}

/* ---- 25. Final accounting before shutdown ---- */
static int t25_final_accounting(void) {
    begin("25 final accounting preserved before destruction");
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    CHECK_EQ(c30e_cctv_emit_tag(p, 61), C30E_CCTV_OK, "emit 1");
    CHECK_EQ(c30e_cctv_emit_tag(p, 62), C30E_CCTV_OK, "emit 2");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    c30e_cctv_sink sink; CHECK_EQ(c30e_cctv_sink_init(&sink, 4), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collect(&sink), 2, "collect both");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    c30e_cctv_stats f; c30e_cctv_get_final_stats(&f);
    CHECK_EQ(f.attempted, 2, "final attempted");
    CHECK_EQ(f.committed, 2, "final committed");
    CHECK_EQ(f.collected, 2, "final collected");
    CHECK_EQ(f.pending, 0, "final pending");
    CHECK_EQ(f.registrations, 1, "final registrations");
    OK("final accounting survived resource destruction");
    return 0;
}

/* ---- 26. Unauthorized reserve must not mutate producer-owned state ---- */
/* Schedule: register -> [ack] -> main's negative checks while owner blocked
 * -> [ack] -> owner emits -> [ack] -> retire. Three generations; the real
 * owner never runs while main samples counters for the refusal assertions. */
typedef struct { uint32_t pid; hbarrier *bar; int rc; } unauth_arg;
static void *unauth_worker(void *p) {
    unauth_arg *a = (unauth_arg *)p;
    if (c30e_cctv_producer_register(&a->pid) != C30E_CCTV_OK) {
        for (int i = 0; i < 3; i++) hb_wait(a->bar);
        return NULL;
    }
    hb_wait(a->bar);                 /* main checks registration / negative op */
    hb_wait(a->bar);                 /* main has finished all negative checks */
    a->rc = c30e_cctv_emit_tag(a->pid, 1234);
    hb_wait(a->bar);                 /* main verifies emit completed */
    c30e_cctv_producer_retire(a->pid);
    return NULL;
}
static int t26_unauthorized_reserve(void) {
    begin("26 unauthorized reserve cannot mutate producer state");
    int sf = g_fail;
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    hbarrier bar; hb_init(&bar, 2);
    unauth_arg arg; memset(&arg, 0, sizeof(arg));
    arg.bar = &bar; arg.pid = UINT32_MAX; arg.rc = -1;
    pthread_t th;
    if (pthread_create(&th, NULL, unauth_worker, &arg) != 0) {
        hb_free(&bar);
        CHECK(0, "create");
        return -1;
    }
    hb_wait(&bar);
    CHECK_SOFT(arg.pid != UINT32_MAX, "worker registered a producer");
    c30e_cctv_stats before, after;
    c30e_cctv_get_stats(&before);
    CHECK_SOFT(c30e_cctv_reserve_event(arg.pid, C30E_EV_TASK) == NULL, "unauthorized reserve refused");
    c30e_cctv_get_stats(&after);
    CHECK_SOFT(after.attempted == before.attempted, "no attempted increment from wrong thread");
    CHECK_SOFT(after.accepted == before.accepted, "no acceptance from wrong thread");
    CHECK_SOFT(after.outstanding == before.outstanding, "no outstanding change");
    CHECK_SOFT(after.dropped_capacity == before.dropped_capacity, "no capacity drop injected");
    CHECK_SOFT(after.dropped_retired == before.dropped_retired, "no retired drop injected");
    CHECK_SOFT(after.dropped_conflict == before.dropped_conflict, "no conflict drop injected");
    CHECK_SOFT(after.owner_violations == before.owner_violations + 1, "misuse counted out-of-band");
    hb_wait(&bar);                   /* release owner to emit */
    hb_wait(&bar);                   /* wait for owner's emit */
    pthread_join(th, NULL);
    CHECK_EQ(hb_generation(&bar), 3u, "three completed barrier generations");
    hb_free(&bar);
    CHECK_EQ(arg.rc, C30E_CCTV_OK, "legitimate emit still succeeds");
    c30e_cctv_sink sink; CHECK_EQ(c30e_cctv_sink_init(&sink, 4), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 1, "one collected");
    c30e_cctv_expected_event exp[] = { { arg.pid, 0, 1234 } };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 1), C30E_CCTV_OK, "identity intact");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    if (g_fail == sf) OK("unauthorized reserve refused without modifying producer state");
    return 0;
}

/* ---- 27. Rejected commits cannot disturb a legitimate reservation ---- */
/* Schedule: reserve -> [ack] -> main's wrong-thread refusals and counter
 * assertions while owner blocked -> [ack] -> owner's own invalid + valid
 * commits -> [ack] -> main verifies. Three generations, no overlapping ops. */
typedef struct {
    uint32_t pid; hbarrier *bar; c30e_cctv_event *open;
    int rc_badptr, rc_null, rc_ok;
} commit_arg;
static void *commit_worker(void *p) {
    commit_arg *a = (commit_arg *)p;
    if (c30e_cctv_producer_register(&a->pid) != C30E_CCTV_OK) {
        for (int i = 0; i < 3; i++) hb_wait(a->bar);
        return NULL;
    }
    a->open = c30e_cctv_reserve_event(a->pid, C30E_EV_TASK);
    if (a->open) a->open->hdr.task_id = 555;
    hb_wait(a->bar);                       /* main attempts wrong-thread commits */
    hb_wait(a->bar);                       /* main finished negative assertions */
    c30e_cctv_event dummy; memset(&dummy, 0, sizeof(dummy));
    dummy.hdr.producer_id = a->pid;        /* passes id, fails pointer identity */
    a->rc_badptr = c30e_cctv_commit_event(a->pid, &dummy);
    a->rc_null   = c30e_cctv_commit_event(a->pid, NULL);
    a->rc_ok     = c30e_cctv_commit_event(a->pid, a->open);
    c30e_cctv_producer_retire(a->pid);
    hb_wait(a->bar);                       /* main verifies */
    return NULL;
}
static int t27_commit_misuse(void) {
    begin("27 invalid commits cannot disturb a legitimate reservation");
    int sf = g_fail;
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    hbarrier bar; hb_init(&bar, 2);
    commit_arg arg; memset(&arg, 0, sizeof(arg));
    arg.bar = &bar; arg.pid = UINT32_MAX;
    arg.rc_badptr = arg.rc_null = arg.rc_ok = -1;
    pthread_t th;
    if (pthread_create(&th, NULL, commit_worker, &arg) != 0) {
        hb_free(&bar);
        CHECK(0, "create");
        return -1;
    }
    hb_wait(&bar);
    CHECK_SOFT(arg.open != NULL, "worker has an open reservation");
    c30e_cctv_stats before, after;
    c30e_cctv_get_stats(&before);
    CHECK_SOFT(c30e_cctv_commit_event(arg.pid, arg.open) == C30E_CCTV_INVALID, "wrong thread refused");
    CHECK_SOFT(c30e_cctv_commit_event(arg.pid, NULL) == C30E_CCTV_INVALID, "null commit refused");
    c30e_cctv_get_stats(&after);
    CHECK_SOFT(after.owner_violations == before.owner_violations + 2, "refusals counted out-of-band");
    CHECK_SOFT(after.outstanding == before.outstanding, "outstanding not decremented by refusals");
    CHECK_SOFT(after.committed == before.committed, "nothing published by refusals");
    CHECK_SOFT(after.abandoned == before.abandoned, "nothing abandoned by refusals");
    hb_wait(&bar);                         /* release owner to commit */
    hb_wait(&bar);                         /* wait for owner's commits */
    pthread_join(th, NULL);
    CHECK_EQ(hb_generation(&bar), 3u, "three completed barrier generations");
    hb_free(&bar);
    CHECK_EQ(arg.rc_badptr, C30E_CCTV_INVALID, "wrong pointer refused");
    CHECK_EQ(arg.rc_null, C30E_CCTV_INVALID, "null commit refused by owner");
    CHECK_EQ(arg.rc_ok, C30E_CCTV_OK, "legitimate commit still succeeds");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_EQ(s.committed, 1, "exactly one published event");
    CHECK_EQ(s.abandoned, 0, "no reservation abandoned by refusals");
    CHECK_EQ(s.outstanding, 0, "no leaked reservation");
    CHECK_EQ(s.owner_violations, 4, "four misuse refusals total");
    c30e_cctv_sink sink; CHECK_EQ(c30e_cctv_sink_init(&sink, 4), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 1, "one collected");
    c30e_cctv_expected_event exp[] = { { arg.pid, 0, 555 } };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 1), C30E_CCTV_OK, "exact identity");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    if (g_fail == sf) OK("invalid commits left the legitimate reservation intact");
    return 0;
}

/* ---- 28. Synchronized producer ownership transfer ---- */
typedef struct {
    uint32_t pid; hbarrier *bar; pthread_t target;
    int rc_refuse, rc_xfer, rc_after;
} xfer_arg;
static void *xfer_worker(void *p) {
    xfer_arg *a = (xfer_arg *)p;
    if (c30e_cctv_producer_register(&a->pid) != C30E_CCTV_OK) { hb_wait(a->bar); return NULL; }
    c30e_cctv_event *e = c30e_cctv_reserve_event(a->pid, C30E_EV_TASK);
    if (!e) { hb_wait(a->bar); return NULL; }
    e->hdr.task_id = 1;
    a->rc_refuse = c30e_cctv_producer_transfer(a->pid, a->target); /* outstanding -> INVALID */
    if (c30e_cctv_commit_event(a->pid, e) != C30E_CCTV_OK) { hb_wait(a->bar); return NULL; }
    a->rc_xfer  = c30e_cctv_producer_transfer(a->pid, a->target); /* quiescent -> OK */
    a->rc_after = (c30e_cctv_reserve_event(a->pid, C30E_EV_TASK) == NULL)
                  ? C30E_CCTV_OK : C30E_CCTV_INVALID;             /* old owner refused */
    hb_wait(a->bar);
    return NULL;                        /* main owns the id now; main retires */
}
static int t28_transfer(void) {
    begin("28 synchronized transfer; refused while reservation outstanding");
    int sf = g_fail;
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    hbarrier bar; hb_init(&bar, 2);
    xfer_arg arg; memset(&arg, 0, sizeof(arg));
    arg.bar = &bar; arg.target = pthread_self(); arg.pid = UINT32_MAX;
    arg.rc_refuse = arg.rc_xfer = arg.rc_after = -1;
    pthread_t th;
    if (pthread_create(&th, NULL, xfer_worker, &arg) != 0) {
        hb_free(&bar);
        CHECK(0, "create");
        return -1;
    }
    /* Exactly one generation: the worker waits once after its transfer
     * sequence, main arrives once, then the worker returns before join. */
    hb_wait(&bar);
    CHECK_SOFT(arg.pid != UINT32_MAX, "worker registered a producer");
    CHECK_SOFT(arg.rc_refuse == C30E_CCTV_INVALID, "transfer refused with open reservation");
    CHECK_SOFT(arg.rc_xfer == C30E_CCTV_OK, "transfer accepted after commit");
    CHECK_SOFT(arg.rc_after == C30E_CCTV_OK, "old owner's reserve refused");
    c30e_cctv_stats vs; c30e_cctv_get_stats(&vs);
    CHECK_SOFT(vs.owner_violations >= 1, "post-transfer misuse counted out-of-band");

    c30e_cctv_event *e = c30e_cctv_reserve_event(arg.pid, C30E_EV_TASK);
    CHECK_SOFT(e != NULL, "new owner can reserve");
    if (e) {
        e->hdr.task_id = 777;
        CHECK_SOFT(c30e_cctv_commit_event(arg.pid, e) == C30E_CCTV_OK, "new owner commits");
    }
    c30e_cctv_sink sink = {0};
    CHECK_SOFT(c30e_cctv_sink_init(&sink, 8) == C30E_CCTV_OK, "sink");
    CHECK_SOFT(c30e_cctv_collector_bind() == C30E_CCTV_OK, "bind");
    CHECK_SOFT(c30e_cctv_collect(&sink) == 2, "both events collected");
    c30e_cctv_expected_event exp[] = { { arg.pid, 0, 1 }, { arg.pid, 1, 777 } };
    CHECK_SOFT(c30e_cctv_sink_verify(&sink, exp, 2) == C30E_CCTV_OK, "exact identities after transfer");
    CHECK_SOFT(conserve() == 0, "conservation");
    CHECK_SOFT(c30e_cctv_collector_unbind() == C30E_CCTV_OK, "unbind");
    CHECK_SOFT(c30e_cctv_producer_retire(arg.pid) == C30E_CCTV_OK, "new owner retires");
    c30e_cctv_sink_free(&sink);
    CHECK_SOFT(c30e_cctv_shutdown() == C30E_CCTV_OK, "shutdown");
    pthread_join(th, NULL);
    CHECK_EQ(hb_generation(&bar), 1u, "one completed barrier generation");
    hb_free(&bar);
    if (g_fail == sf) OK("transfer serialized; refused while outstanding; ownership enforced");
    return 0;
}

/* ---- 29. Shutdown-refusal accounting with explicit OFF semantics ---- */
static int t29_shutdown_accounting(void) {
    begin("29 shutdown-refusal accounting and explicit OFF semantics");
    c30e_cctv_stats z;
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "OFF shutdown is a no-op");
    c30e_cctv_get_stats(&z);
    CHECK_EQ(z.shutdown_refusals, 0, "OFF no-op is not a refusal");

    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    CHECK_EQ(c30e_cctv_emit_tag(p, 9), C30E_CCTV_OK, "emit");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_BUSY, "active producer -> BUSY");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_BUSY, "still active -> BUSY again");
    c30e_cctv_get_stats(&z);
    CHECK_EQ(z.shutdown_refusals, 2, "two BUSY refusals accounted");
    CHECK(c30e_cctv_active(C30E_CCTV_TIER_DETAILED), "ACTIVE restored after refusals");

    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_INCOMPLETE, "pending -> INCOMPLETE");
    c30e_cctv_get_stats(&z);
    CHECK_EQ(z.shutdown_refusals, 3, "INCOMPLETE refusal accounted");

    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind for discard");
    CHECK_EQ(c30e_cctv_ring_discard_pending(p), C30E_CCTV_OK, "discard pending");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "quiescent shutdown");
    c30e_cctv_stats f; c30e_cctv_get_final_stats(&f);
    CHECK_EQ(f.shutdown_refusals, 3, "final snapshot preserved refusals");

    /* Emission while OFF is counted, not silently ignored. */
    CHECK_EQ(c30e_cctv_emit_tag(999, 1), C30E_CCTV_EXHAUSTED, "OFF emission refused");
    c30e_cctv_get_stats(&z);
    CHECK_EQ(z.attempted, 1, "OFF attempt counted in live stats");
    CHECK_EQ(z.dropped_shutdown, 1, "OFF attempt counted as shutdown-class drop");
    CHECK_EQ(z.shutdown_refusals, 3, "OFF state never counts as a refused shutdown");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "repeat OFF shutdown no-op");
    OK("shutdown refusals counted; OFF semantics explicit");
    return 0;
}

/* ---- 30. Loss-epoch coverage and 8-bit saturation ---- */
static int t30_epoch(void) {
    begin("30 loss-epoch coverage and saturation semantics");
    c30e_cctv_config c = cfg_new();
    c.ring_capacity = 2;                 /* one usable slot */
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    CHECK_EQ(c30e_cctv_emit_tag(p, 1), C30E_CCTV_OK, "first event fills the window");
    for (int i = 0; i < 300; i++)
        CHECK_EQ(c30e_cctv_emit_tag(p, 2 + i), C30E_CCTV_EXHAUSTED, "capacity drop");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_EQ(s.dropped_capacity, 300, "300 capacity drops");
    CHECK_EQ(s.drop_epoch, 300, "exact full-width epoch in stats");

    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    c30e_cctv_sink sink; CHECK_EQ(c30e_cctv_sink_init(&sink, 4), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collect(&sink), 1, "collect first event");

    c30e_cctv_event *e = c30e_cctv_reserve_event(p, C30E_EV_TASK);
    CHECK(e != NULL, "reserve after collection");
    CHECK_EQ(e->hdr.drop_epoch, 255, "8-bit header epoch saturates");
    e->hdr.task_id = 999;
    CHECK_EQ(c30e_cctv_commit_event(p, e), C30E_CCTV_OK, "commit fresh event");
    CHECK_EQ(c30e_cctv_collect(&sink), 1, "collect second event");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");

    CHECK_EQ(c30e_cctv_emit_tag(p, 1000), C30E_CCTV_OK, "emit for explicit discard");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "rebind");
    CHECK_EQ(c30e_cctv_ring_discard_pending(p), C30E_CCTV_OK, "discard pending");
    c30e_cctv_get_stats(&s);
    CHECK_EQ(s.lost, 1, "one explicitly lost event");
    CHECK_EQ(s.drop_epoch, 301, "explicit discard advances the epoch");
    CHECK_EQ(s.pending, 0, "no pending after discard");
    c30e_cctv_expected_event exp[] = { { p, 0, 1 }, { p, 1, 999 } };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 2), C30E_CCTV_OK, "collected identities intact");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("epoch coverage and saturation exact in stats, saturating in header");
    return 0;
}

/* ---- 31. Shutdown observed between reserve and commit inside emit_tag ---- */
/* Deterministic: the compile-gated hook presents SHUTTING_DOWN at exactly the
 * commit admission of one emit_tag. Expected: that emit returns BUSY, its
 * reservation is abandoned (no stranding, no underflow), a later emit succeeds
 * and shutdown succeeds without obstruction. Single-threaded: plain CHECK. */
static int t31_emit_tag_shutdown_interleaving(void) {
    begin("31 shutdown between reserve and commit in emit_tag");
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");

    c30e_cctv_test_force_shutdown_at_commit(true);
    CHECK_EQ(c30e_cctv_emit_tag(p, 111), C30E_CCTV_BUSY, "commit refused at shutdown transition");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_EQ(s.attempted, 1, "one attempt");
    CHECK_EQ(s.accepted, 1, "one reserved slot");
    CHECK_EQ(s.abandoned, 1, "refused commit abandoned its reservation");
    CHECK_EQ(s.outstanding, 0, "no stranded reservation");
    CHECK_EQ(s.committed, 0, "nothing published by refused commit");
    CHECK(conserve() == 0, "conservation after abandonment");

    /* Subsequent publication must still work with the rolled-back cursor. */
    CHECK_EQ(c30e_cctv_emit_tag(p, 222), C30E_CCTV_OK, "later emit succeeds");
    c30e_cctv_get_stats(&s);
    CHECK_EQ(s.accepted, 2, "two reserved slots total");
    CHECK_EQ(s.committed, 1, "one published event");
    CHECK_EQ(s.outstanding, 0, "no outstanding reservation");

    c30e_cctv_sink sink; CHECK_EQ(c30e_cctv_sink_init(&sink, 4), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    CHECK_EQ(c30e_cctv_collect(&sink), 1, "one collected");
    /* Sequence 1: the abandoned first reservation still counts as accepted. */
    c30e_cctv_expected_event exp[] = { { p, 1, 222 } };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 1), C30E_CCTV_OK, "exact identity after rollback");
    CHECK(conserve() == 0, "conservation after recovery");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    CHECK_EQ(c30e_cctv_producer_retire(p), C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown not permanently obstructed");
    OK("shutdown interleaving abandoned reservation and recovered");
    return 0;
}

/* ---- 32-37. Actual concurrent shutdown/interleaving coverage ----
 * These fixtures exercise c30e_cctv_shutdown() itself. Compile-gated pauses
 * are reached only after real admission or the real SHUTTING_DOWN store; they
 * never fabricate lifecycle state. Fixture 31 remains separate simulated
 * lifecycle-state injection. Between create and join, fixtures use CHECK_SOFT
 * and always release pauses/gates before joining stack-owned workers. */
static void *actual_shutdown_thread(void *arg) {
    *(int *)arg = c30e_cctv_shutdown();
    return NULL;
}
static bool start_actual_shutdown(pthread_t *thread, int *rc) {
    *rc = -999;
    if (pthread_create(thread, NULL, actual_shutdown_thread, rc) != 0) {
        fprintf(stderr, "  FAIL: create actual shutdown thread\n");
        g_fail++;
        return false;
    }
    return true;
}
static bool wait_stage(_Atomic(int) *stage, int value) {
    for (unsigned i = 0; i < 2000000u; i++) {
        int s = atomic_load(stage);
        if (s == value) return true;
        if (s < 0) return false;   /* explicit worker failure state */
        sched_yield();
    }
    return false;
}
/* Like wait_stage, but a worker that has already progressed past `value`
 * also succeeds. Use where the producer does not gate at `value` and may
 * legitimately overshoot it before main observes the stage. */
static bool wait_stage_at_least(_Atomic(int) *stage, int value) {
    for (unsigned i = 0; i < 2000000u; i++) {
        int s = atomic_load(stage);
        if (s >= value) return true;
        if (s < 0) return false;   /* explicit worker failure state */
        sched_yield();
    }
    return false;
}
static bool wait_pause_reached(unsigned bit) {
    for (unsigned i = 0; i < 2000000u; i++) {
        if (c30e_cctv_test_pause_reached(bit)) return true;
        sched_yield();
    }
    return false;
}
static bool wait_shutdown_entered(void) {
    for (unsigned i = 0; i < 2000000u; i++) {
        if (c30e_cctv_test_shutdown_entered()) return true;
        sched_yield();
    }
    return false;
}

typedef struct {
    uint32_t pid;
    _Atomic(int) stage;
    _Atomic(int) allow_commit;
    c30e_cctv_event *event;
    int rc_register, rc_commit, rc_emit2, rc_retire;
} actual32_arg;
static void *actual32_worker(void *p) {
    actual32_arg *a = (actual32_arg *)p;
    a->rc_register = c30e_cctv_producer_register(&a->pid);
    if (a->rc_register != C30E_CCTV_OK) { atomic_store(&a->stage, -1); return NULL; }
    a->event = c30e_cctv_reserve_event(a->pid, C30E_EV_TASK);
    if (a->event) {
        a->event->hdr.task_id = 4100;
        atomic_store(&a->stage, 1);
    } else {
        atomic_store(&a->stage, -1);
    }
    while (atomic_load(&a->allow_commit) == 0) sched_yield();
    if (a->event) {
        a->rc_commit = c30e_cctv_commit_event(a->pid, a->event);
        if (a->rc_commit == C30E_CCTV_OK)
            a->rc_emit2 = c30e_cctv_emit_tag(a->pid, 4101);
    }
    a->rc_retire = c30e_cctv_producer_retire(a->pid);
    return NULL;
}
/* In-flight isolation preamble for fixture 32: the worker registers and
 * retires its producer, then calls reserve_event on the retired ring. It
 * pauses after real admission (ops_inflight = 1) but before any reservation
 * exists. At that point every other shutdown precondition is absent by
 * construction: no outstanding, bound collector, active producer or pending
 * event. The actual shutdown drain loop must observe the admitted operation. */
typedef struct {
    uint32_t pid;
    _Atomic(int) stage;
    c30e_cctv_event *event;
    int rc_register, rc_retire;
} actual32_iso_arg;
static void *actual32_iso_worker(void *p) {
    actual32_iso_arg *a = (actual32_iso_arg *)p;
    a->rc_register = c30e_cctv_producer_register(&a->pid);
    if (a->rc_register != C30E_CCTV_OK) { atomic_store(&a->stage, -1); return NULL; }
    a->rc_retire = c30e_cctv_producer_retire(a->pid);
    if (a->rc_retire != C30E_CCTV_OK) { atomic_store(&a->stage, -1); return NULL; }
    atomic_store(&a->stage, 1);
    a->event = c30e_cctv_reserve_event(a->pid, C30E_EV_TASK);  /* pauses admitted */
    atomic_store(&a->stage, 2);
    return NULL;
}
/* Two isolated runs: the shutdown loop first observes nonzero and pauses.
 * A: reserve leaves before shutdown resumes its loop. B: reserve stays
 * paused through the bounded drain and real BUSY/ACTIVE restoration. */
static int t32_inflight_isolation(bool refuse) {
    int sf = g_fail;
    c30e_cctv_test_reset_hooks();
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "iso init");
    c30e_cctv_test_arm_pause(C30E_CCTV_TEST_PAUSE_RESERVE |
                             C30E_CCTV_TEST_PAUSE_INFLIGHT_DRAIN);
    actual32_iso_arg iso; memset(&iso, 0, sizeof(iso));
    atomic_init(&iso.stage, 0);
    iso.pid = UINT32_MAX;
    iso.rc_register = iso.rc_retire = -999;
    pthread_t worker, shutdown_thread;
    int shutdown_rc = -999;
    bool created = pthread_create(&worker, NULL, actual32_iso_worker, &iso) == 0;
    CHECK_SOFT(created, "iso create worker");
    bool retired = created && wait_stage(&iso.stage, 1);
    CHECK_SOFT(retired, "iso registered and retired");
    bool paused = retired && wait_pause_reached(C30E_CCTV_TEST_PAUSE_RESERVE);
    CHECK_SOFT(paused, "iso admitted reserve paused");
    if (paused) {
        c30e_cctv_stats before; c30e_cctv_get_stats(&before);
        CHECK_SOFT(iso.rc_retire == C30E_CCTV_OK && before.registrations == 1 &&
                   before.attempted == 0 && before.accepted == 0 &&
                   before.outstanding == 0 && before.pending == 0,
                   "iso no active producer, reservation or pending events");
    }
    bool shutdown_created = false;
    if (paused) shutdown_created = start_actual_shutdown(&shutdown_thread, &shutdown_rc);
    CHECK_SOFT(shutdown_created, "iso create actual shutdown");
    bool observed = shutdown_created &&
        wait_pause_reached(C30E_CCTV_TEST_PAUSE_INFLIGHT_DRAIN);
    CHECK_SOFT(observed, "actual drain observed nonzero in-flight");

    if (refuse && observed) {
        /* Keep reserve paused until shutdown's bounded loop and refusal finish. */
        c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_INFLIGHT_DRAIN);
        pthread_join(shutdown_thread, NULL);
        shutdown_created = false;
        CHECK_SOFT(shutdown_rc == C30E_CCTV_BUSY, "iso B in-flight refusal");
        CHECK_SOFT(c30e_cctv_test_refused_inflight(), "iso B guard observed nonzero");
        CHECK_SOFT(c30e_cctv_active(C30E_CCTV_TIER_DETAILED), "iso B ACTIVE restored");
        CHECK_SOFT(atomic_load(&iso.stage) == 1, "iso B reserve still paused");
    } else if (!refuse && observed) {
        /* Shutdown is paused in its actual nonzero loop iteration. */
        c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_RESERVE);
        CHECK_SOFT(wait_stage(&iso.stage, 2), "iso A admitted operation completed");
    }
    /* Unconditional cleanup, including failed waits and thread creation. */
    c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_RESERVE);
    c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_INFLIGHT_DRAIN);
    if (created) pthread_join(worker, NULL);
    if (shutdown_created) pthread_join(shutdown_thread, NULL);
    CHECK_SOFT(iso.rc_register == C30E_CCTV_OK && iso.rc_retire == C30E_CCTV_OK,
               "iso registered and retired successfully");
    CHECK_SOFT(iso.event == NULL, "iso retired reserve refused");
    if (!refuse) CHECK_SOFT(shutdown_rc == C30E_CCTV_OK, "iso A destruction succeeds");
    if (refuse) {
        c30e_cctv_stats live; c30e_cctv_get_stats(&live);
        CHECK_SOFT(live.attempted == 1 && live.dropped_retired == 1 &&
                   live.accepted == 0 && live.outstanding == 0 && live.pending == 0 &&
                   live.shutdown_refusals == 1, "iso B exact live accounting");
        CHECK_SOFT(conserve() == 0, "iso B conservation");
        CHECK_SOFT(c30e_cctv_shutdown() == C30E_CCTV_OK, "iso B quiescent destruction");
    }
    c30e_cctv_stats fin; c30e_cctv_get_final_stats(&fin);
    CHECK_SOFT(fin.attempted == 1 && fin.dropped_retired == 1 &&
               fin.accepted == 0 && fin.committed == 0 && fin.abandoned == 0 &&
               fin.outstanding == 0 && fin.pending == 0 && fin.collected == 0 &&
               fin.lost == 0 && fin.shutdown_refusals == (refuse ? 1u : 0u) &&
               fin.registrations == 1 && fin.registrations_attempted == 1 &&
               fin.dropped_capacity == 0 && fin.dropped_shutdown == 0 &&
               fin.dropped_conflict == 0 && fin.dropped_invalid == 0 &&
               fin.dropped_admission == 0 && fin.dropped_allocation == 0 &&
               fin.owner_violations == 0,
               "iso final accounting and post-pause ring access");
    CHECK_SOFT(!c30e_cctv_active(C30E_CCTV_TIER_BASELINE), "iso OFF");
    c30e_cctv_test_reset_hooks();
    return g_fail == sf ? 0 : -1;
}
static int t32_shutdown_vs_admitted_reserve(void) {
    begin("32 actual shutdown vs admitted reserve");
    int sf = g_fail;
    if (t32_inflight_isolation(false) != 0) return -1;
    if (t32_inflight_isolation(true) != 0) return -1;
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    c30e_cctv_test_arm_pause(C30E_CCTV_TEST_PAUSE_RESERVE |
                             C30E_CCTV_TEST_PAUSE_SHUTDOWN);
    actual32_arg arg; memset(&arg, 0, sizeof(arg));
    atomic_init(&arg.stage, 0); atomic_init(&arg.allow_commit, 0);
    arg.pid = UINT32_MAX;
    arg.rc_register = arg.rc_commit = arg.rc_emit2 = arg.rc_retire = -999;
    pthread_t worker, shutdown_thread;
    int shutdown_rc = -999;
    bool worker_created = pthread_create(&worker, NULL, actual32_worker, &arg) == 0;
    CHECK_SOFT(worker_created, "create producer");
    bool reached = worker_created && wait_pause_reached(C30E_CCTV_TEST_PAUSE_RESERVE);
    CHECK_SOFT(reached, "reserve admitted and paused");
    bool shutdown_created = false;
    if (reached) {
        shutdown_created = start_actual_shutdown(&shutdown_thread, &shutdown_rc);
        CHECK_SOFT(shutdown_created && wait_shutdown_entered(), "actual shutdown entered");
        CHECK_SOFT(!shutdown_created ||
                   wait_pause_reached(C30E_CCTV_TEST_PAUSE_SHUTDOWN),
                   "actual shutdown paused after real store");
    }
    c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_RESERVE);
    CHECK_SOFT(wait_stage(&arg.stage, 1), "reservation completed after release");
    c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_SHUTDOWN);
    if (shutdown_created) {
        pthread_join(shutdown_thread, NULL);
        CHECK_SOFT(shutdown_rc == C30E_CCTV_BUSY, "shutdown refused with outstanding reservation");
    }
    atomic_store(&arg.allow_commit, 1);
    if (worker_created) pthread_join(worker, NULL);
    c30e_cctv_test_reset_hooks();
    CHECK_SOFT(arg.rc_register == C30E_CCTV_OK, "worker registered");
    CHECK_SOFT(arg.event != NULL, "reservation exists");
    CHECK_SOFT(arg.rc_commit == C30E_CCTV_OK, "admitted reservation commits");
    CHECK_SOFT(arg.rc_emit2 == C30E_CCTV_OK, "second publication succeeds");
    CHECK_SOFT(arg.rc_retire == C30E_CCTV_OK, "worker retires");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_SOFT(s.attempted == 2 && s.accepted == 2 && s.committed == 2 &&
               s.abandoned == 0 && s.outstanding == 0 && s.shutdown_refusals == 1,
               "exact accounting after actual shutdown refusal");
    c30e_cctv_sink sink = {0};
    CHECK_SOFT(c30e_cctv_sink_init(&sink, 4) == C30E_CCTV_OK, "sink");
    CHECK_SOFT(c30e_cctv_collector_bind() == C30E_CCTV_OK, "bind");
    CHECK_SOFT(c30e_cctv_collect(&sink) == 2, "two collected");
    c30e_cctv_expected_event exp[] = { { arg.pid, 0, 4100 }, { arg.pid, 1, 4101 } };
    CHECK_SOFT(c30e_cctv_sink_verify(&sink, exp, 2) == C30E_CCTV_OK, "exact identities");
    CHECK_SOFT(conserve() == 0, "conservation");
    CHECK_SOFT(c30e_cctv_collector_unbind() == C30E_CCTV_OK, "unbind");
    c30e_cctv_sink_free(&sink);
    CHECK_SOFT(c30e_cctv_shutdown() == C30E_CCTV_OK, "eventual quiescent shutdown");
    if (g_fail == sf) OK("actual shutdown vs admitted reserve conserved");
    return 0;
}

typedef struct {
    uint32_t pid;
    _Atomic(int) stage;
    _Atomic(int) allow_second;
    int rc_register, rc_first, rc_second, rc_retire;
} actual33_arg;
static void *actual33_worker(void *p) {
    actual33_arg *a = (actual33_arg *)p;
    a->rc_register = c30e_cctv_producer_register(&a->pid);
    if (a->rc_register != C30E_CCTV_OK) { atomic_store(&a->stage, -1); return NULL; }
    a->rc_first = c30e_cctv_emit_tag(a->pid, 4200);
    atomic_store(&a->stage, 1);
    while (atomic_load(&a->allow_second) == 0) sched_yield();
    a->rc_second = c30e_cctv_emit_tag(a->pid, 4201);
    a->rc_retire = c30e_cctv_producer_retire(a->pid);
    return NULL;
}
static int t33_shutdown_between_reserve_and_commit(void) {
    begin("33 actual shutdown between emit reserve and commit");
    int sf = g_fail;
    c30e_cctv_test_reset_hooks();
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    c30e_cctv_test_arm_pause(C30E_CCTV_TEST_PAUSE_EMIT_BEFORE_COMMIT |
                             C30E_CCTV_TEST_PAUSE_SHUTDOWN);
    actual33_arg arg; memset(&arg, 0, sizeof(arg));
    atomic_init(&arg.stage, 0); atomic_init(&arg.allow_second, 0);
    arg.pid = UINT32_MAX;
    arg.rc_register = arg.rc_first = arg.rc_second = arg.rc_retire = -999;
    pthread_t worker, shutdown_thread;
    int shutdown_rc = -999;
    bool worker_created = pthread_create(&worker, NULL, actual33_worker, &arg) == 0;
    CHECK_SOFT(worker_created, "create producer");
    bool reached = worker_created &&
        wait_pause_reached(C30E_CCTV_TEST_PAUSE_EMIT_BEFORE_COMMIT);
    CHECK_SOFT(reached, "emit paused after reserve");
    bool shutdown_created = false;
    if (reached) {
        shutdown_created = start_actual_shutdown(&shutdown_thread, &shutdown_rc);
        CHECK_SOFT(shutdown_created && wait_shutdown_entered(), "actual shutdown entered");
        CHECK_SOFT(!shutdown_created ||
                   wait_pause_reached(C30E_CCTV_TEST_PAUSE_SHUTDOWN),
                   "actual shutdown paused after real store");
    }
    /* While actual shutdown has closed admission (real SHUTTING_DOWN store,
     * lifecycle mutex released at the pause), a new collector binding must
     * be refused. No collector is bound yet in this fixture, so BUSY is
     * attributable to the lifecycle state alone. The bind is only attempted
     * once the shutdown pause is confirmed reached, so a failed wait cannot
     * half-bind a collector and corrupt the later successful bind below. */
    if (c30e_cctv_test_pause_reached(C30E_CCTV_TEST_PAUSE_SHUTDOWN))
        CHECK_SOFT(c30e_cctv_collector_bind() == C30E_CCTV_BUSY,
                   "collector bind refused while shutdown closed admission");
    c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_EMIT_BEFORE_COMMIT);
    CHECK_SOFT(wait_stage(&arg.stage, 1), "first emit returned");
    c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_SHUTDOWN);
    if (shutdown_created) {
        pthread_join(shutdown_thread, NULL);
        CHECK_SOFT(shutdown_rc == C30E_CCTV_BUSY, "actual shutdown refused active producer");
    }
    /* Step 7, checked before any further publication: the real shutdown
     * restored ACTIVE, and the refused reservation was abandoned with no
     * outstanding reservation stranded. The producer is still gated at
     * stage 1, so these counters are stable at this point. */
    CHECK_SOFT(c30e_cctv_active(C30E_CCTV_TIER_DETAILED),
               "ACTIVE restored after actual shutdown refusal");
    {
        c30e_cctv_stats mid; c30e_cctv_get_stats(&mid);
        CHECK_SOFT(mid.outstanding == 0 && mid.abandoned == 1 &&
                   mid.committed == 0 && mid.shutdown_refusals == 1,
                   "zero outstanding, exact abandonment after refusal");
    }
    atomic_store(&arg.allow_second, 1);
    if (worker_created) pthread_join(worker, NULL);
    c30e_cctv_test_reset_hooks();
    CHECK_SOFT(arg.rc_register == C30E_CCTV_OK, "worker registered");
    CHECK_SOFT(arg.rc_first == C30E_CCTV_BUSY, "commit refused by actual shutdown");
    CHECK_SOFT(arg.rc_second == C30E_CCTV_OK, "publication recovers");
    CHECK_SOFT(arg.rc_retire == C30E_CCTV_OK, "worker retires");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_SOFT(s.attempted == 2 && s.accepted == 2 && s.committed == 1 &&
               s.abandoned == 1 && s.outstanding == 0 && s.shutdown_refusals == 1 &&
               s.owner_violations == 0,
               "refused reservation abandoned without stranding");
    c30e_cctv_sink sink = {0};
    CHECK_SOFT(c30e_cctv_sink_init(&sink, 4) == C30E_CCTV_OK, "sink");
    CHECK_SOFT(c30e_cctv_collector_bind() == C30E_CCTV_OK, "bind");
    CHECK_SOFT(c30e_cctv_collect(&sink) == 1, "one collected");
    c30e_cctv_expected_event exp[] = { { arg.pid, 1, 4201 } };
    CHECK_SOFT(c30e_cctv_sink_verify(&sink, exp, 1) == C30E_CCTV_OK, "exact identity");
    CHECK_SOFT(conserve() == 0, "conservation");
    CHECK_SOFT(c30e_cctv_collector_unbind() == C30E_CCTV_OK, "unbind");
    c30e_cctv_sink_free(&sink);
    CHECK_SOFT(c30e_cctv_shutdown() == C30E_CCTV_OK, "eventual quiescent shutdown");
    if (g_fail == sf) OK("actual shutdown between reserve and commit recovered");
    return 0;
}

typedef struct {
    c30e_cctv_sink sink;
    _Atomic(int) stage_bound;
    _Atomic(int) stage_done;
    _Atomic(int) allow_unbind;
    int rc_bind;
    uint32_t collected;
    int rc_unbind;
} actual34_arg;
static void *actual34_worker(void *p) {
    actual34_arg *a = (actual34_arg *)p;
    a->rc_bind = c30e_cctv_collector_bind();
    if (a->rc_bind != C30E_CCTV_OK) {
        atomic_store(&a->stage_bound, -1);
        atomic_store(&a->stage_done, -1);
        return NULL;
    }
    atomic_store(&a->stage_bound, 1);
    a->collected = c30e_cctv_collect(&a->sink);
    atomic_store(&a->stage_done, 1);
    while (atomic_load(&a->allow_unbind) == 0) sched_yield();
    a->rc_unbind = c30e_cctv_collector_unbind();
    return NULL;
}
static int t34_shutdown_vs_admitted_collect(void) {
    begin("34 actual shutdown vs admitted collector");
    int sf = g_fail;
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    uint32_t p; CHECK_EQ(c30e_cctv_producer_register(&p), C30E_CCTV_OK, "register");
    for (int i = 0; i < 3; i++)
        CHECK_EQ(c30e_cctv_emit_tag(p, 4300 + i), C30E_CCTV_OK, "preload");
    c30e_cctv_test_reset_hooks();
    c30e_cctv_test_arm_pause(C30E_CCTV_TEST_PAUSE_COLLECT |
                             C30E_CCTV_TEST_PAUSE_SHUTDOWN);
    actual34_arg arg; memset(&arg, 0, sizeof(arg));
    atomic_init(&arg.stage_bound, 0); atomic_init(&arg.stage_done, 0);
    atomic_init(&arg.allow_unbind, 0);
    arg.rc_bind = arg.rc_unbind = -999;
    CHECK_SOFT(c30e_cctv_sink_init(&arg.sink, 8) == C30E_CCTV_OK, "collector sink");
    pthread_t worker, shutdown_thread;
    int shutdown_rc = -999;
    bool worker_created = pthread_create(&worker, NULL, actual34_worker, &arg) == 0;
    CHECK_SOFT(worker_created, "create collector");
    bool reached = worker_created && wait_pause_reached(C30E_CCTV_TEST_PAUSE_COLLECT);
    CHECK_SOFT(reached, "collector admitted and paused");
    bool shutdown_created = false;
    if (reached) {
        shutdown_created = start_actual_shutdown(&shutdown_thread, &shutdown_rc);
        CHECK_SOFT(shutdown_created && wait_shutdown_entered(), "actual shutdown entered");
        CHECK_SOFT(!shutdown_created ||
                   wait_pause_reached(C30E_CCTV_TEST_PAUSE_SHUTDOWN),
                   "actual shutdown paused after real store");
    }
    c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_COLLECT);
    CHECK_SOFT(wait_stage(&arg.stage_done, 1), "admitted collect completed");
    c30e_cctv_test_release_pause(C30E_CCTV_TEST_PAUSE_SHUTDOWN);
    if (shutdown_created) {
        pthread_join(shutdown_thread, NULL);
        CHECK_SOFT(shutdown_rc == C30E_CCTV_BUSY, "shutdown refused bound collector/producer");
    }
    atomic_store(&arg.allow_unbind, 1);
    if (worker_created) pthread_join(worker, NULL);
    c30e_cctv_test_reset_hooks();
    CHECK_SOFT(arg.rc_bind == C30E_CCTV_OK, "collector bound");
    CHECK_SOFT(arg.collected == 3, "admitted collect exact count");
    CHECK_SOFT(arg.rc_unbind == C30E_CCTV_OK, "collector unbinds");
    c30e_cctv_expected_event exp[] = {
        { p, 0, 4300 }, { p, 1, 4301 }, { p, 2, 4302 }
    };
    CHECK_SOFT(c30e_cctv_sink_verify(&arg.sink, exp, 3) == C30E_CCTV_OK, "exact identities");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_SOFT(s.collected == 3 && s.pending == 0 && s.outstanding == 0 &&
               s.shutdown_refusals == 1, "exact collector accounting");
    CHECK_SOFT(conserve() == 0, "conservation");
    CHECK_SOFT(c30e_cctv_producer_retire(p) == C30E_CCTV_OK, "retire");
    c30e_cctv_sink_free(&arg.sink);
    CHECK_SOFT(c30e_cctv_shutdown() == C30E_CCTV_OK, "eventual quiescent shutdown");
    if (g_fail == sf) OK("actual shutdown vs admitted collect conserved");
    return 0;
}

typedef struct {
    uint32_t pid;
    _Atomic(int) stage;
    _Atomic(int) go;
    int rc_register, rc1, rc2, rc3, rc_retire;
} actual35_prod;
static void *actual35_producer(void *p) {
    actual35_prod *a = (actual35_prod *)p;
    a->rc_register = c30e_cctv_producer_register(&a->pid);
    if (a->rc_register != C30E_CCTV_OK) { atomic_store(&a->stage, -1); return NULL; }
    a->rc1 = c30e_cctv_emit_tag(a->pid, 4400);
    atomic_store(&a->stage, 1);
    while (atomic_load(&a->go) == 0) sched_yield();
    atomic_store(&a->stage, 2);
    a->rc2 = c30e_cctv_emit_tag(a->pid, 4401);
    a->rc3 = c30e_cctv_emit_tag(a->pid, 4402);
    a->rc_retire = c30e_cctv_producer_retire(a->pid);
    atomic_store(&a->stage, 3);
    return NULL;
}
typedef struct {
    c30e_cctv_sink sink;
    _Atomic(int) stage;
    _Atomic(int) go;
    _Atomic(int) *prod_stage;
    int rc_bind, rc_unbind;
} actual35_coll;
static void *actual35_collector(void *p) {
    actual35_coll *a = (actual35_coll *)p;
    a->rc_bind = c30e_cctv_collector_bind();
    if (a->rc_bind != C30E_CCTV_OK) { atomic_store(&a->stage, -1); return NULL; }
    atomic_store(&a->stage, 1);
    while (atomic_load(&a->go) == 0) sched_yield();
    bool prod_done = false;
    for (unsigned iter = 0; iter < 5000000u && a->sink.count < 3; iter++) {
        uint32_t got = c30e_cctv_collect(&a->sink);
        if (got == 0) {
            if (atomic_load(a->prod_stage) == 3) { prod_done = true; break; }
            sched_yield();
        }
    }
    /* Final drain: events committed between the last zero collect() and the
     * producer-done observation must not be stranded. The producer sets
     * stage 3 only after its last emit and retire, so no new events can
     * appear during the drain; it ends at sink.count == 3 or a zero collect
     * on the now-quiescent ring. */
    if (prod_done)
        while (a->sink.count < 3 && c30e_cctv_collect(&a->sink) != 0) { }
    a->rc_unbind = c30e_cctv_collector_unbind();
    atomic_store(&a->stage, 2);
    return NULL;
}
static int t35_refusal_then_publication_and_destruction(void) {
    begin("35 actual shutdown refusal, publication, destruction");
    int sf = g_fail;
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    actual35_prod prod; memset(&prod, 0, sizeof(prod));
    atomic_init(&prod.stage, 0); atomic_init(&prod.go, 0);
    prod.pid = UINT32_MAX;
    prod.rc_register = prod.rc1 = prod.rc2 = prod.rc3 = prod.rc_retire = -999;
    actual35_coll coll; memset(&coll, 0, sizeof(coll));
    atomic_init(&coll.stage, 0); atomic_init(&coll.go, 0);
    coll.prod_stage = &prod.stage;
    coll.rc_bind = coll.rc_unbind = -999;
    CHECK_SOFT(c30e_cctv_sink_init(&coll.sink, 8) == C30E_CCTV_OK, "sink");
    pthread_t pth, cth, sth;
    int shutdown_rc = -999;
    bool prod_created = pthread_create(&pth, NULL, actual35_producer, &prod) == 0;
    CHECK_SOFT(prod_created, "create producer");
    CHECK_SOFT(prod_created && wait_stage(&prod.stage, 1), "producer published first event");
    bool shutdown_created = prod_created &&
        start_actual_shutdown(&sth, &shutdown_rc);
    if (shutdown_created) {
        pthread_join(sth, NULL);
        CHECK_SOFT(shutdown_rc == C30E_CCTV_BUSY, "actual shutdown refused active producer");
    }
    bool coll_created = pthread_create(&cth, NULL, actual35_collector, &coll) == 0;
    CHECK_SOFT(coll_created, "create collector");
    CHECK_SOFT(coll_created && wait_stage(&coll.stage, 1), "collector bound");
    atomic_store(&prod.go, 1);
    /* Stage 2 is transient: the producer may already have progressed to
     * stage 3 (all emits + retire) before main observes stage 2. Accept
     * stage >= 2; explicit failure (-1) is handled inside the wait. */
    CHECK_SOFT(wait_stage_at_least(&prod.stage, 2), "producer resumed publication");
    atomic_store(&coll.go, 1);
    if (prod_created) pthread_join(pth, NULL);
    if (coll_created) pthread_join(cth, NULL);
    CHECK_SOFT(prod.rc_register == C30E_CCTV_OK, "producer registered");
    CHECK_SOFT(prod.rc1 == C30E_CCTV_OK && prod.rc2 == C30E_CCTV_OK &&
               prod.rc3 == C30E_CCTV_OK, "all publications succeed");
    CHECK_SOFT(prod.rc_retire == C30E_CCTV_OK, "producer retires");
    CHECK_SOFT(coll.rc_bind == C30E_CCTV_OK && coll.rc_unbind == C30E_CCTV_OK,
               "collector lifecycle succeeds");
    c30e_cctv_expected_event exp[] = {
        { prod.pid, 0, 4400 }, { prod.pid, 1, 4401 }, { prod.pid, 2, 4402 }
    };
    CHECK_SOFT(coll.sink.count == 3 &&
               c30e_cctv_sink_verify(&coll.sink, exp, 3) == C30E_CCTV_OK,
               "exact identities after recovery");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_SOFT(s.attempted == 3 && s.accepted == 3 && s.committed == 3 &&
               s.collected == 3 && s.pending == 0 && s.outstanding == 0 &&
               s.shutdown_refusals == 1, "exact recovered accounting");
    CHECK_SOFT(conserve() == 0, "conservation");
    c30e_cctv_sink_free(&coll.sink);
    CHECK_SOFT(c30e_cctv_shutdown() == C30E_CCTV_OK, "eventual quiescent destruction");
    if (g_fail == sf) OK("refusal, concurrent publication and destruction conserved");
    return 0;
}

static int t36_reinit_after_destruction(void) {
    begin("36 actual destruction then reinitialization");
    int sf = g_fail;
    c30e_cctv_config c1 = cfg_new(); c1.ring_capacity = 4;
    CHECK_EQ(c30e_cctv_init(&c1), C30E_CCTV_OK, "first init");
    uint32_t p1; CHECK_EQ(c30e_cctv_producer_register(&p1), C30E_CCTV_OK, "first register");
    CHECK_EQ(c30e_cctv_emit_tag(p1, 4500), C30E_CCTV_OK, "first emit");
    c30e_cctv_sink s1 = {0};
    CHECK_SOFT(c30e_cctv_sink_init(&s1, 4) == C30E_CCTV_OK, "first sink");
    CHECK_SOFT(c30e_cctv_collector_bind() == C30E_CCTV_OK, "first bind");
    CHECK_SOFT(c30e_cctv_collect(&s1) == 1, "first collect");
    c30e_cctv_expected_event e1[] = { { p1, 0, 4500 } };
    CHECK_SOFT(c30e_cctv_sink_verify(&s1, e1, 1) == C30E_CCTV_OK, "first identity");
    CHECK_SOFT(c30e_cctv_collector_unbind() == C30E_CCTV_OK, "first unbind");
    CHECK_SOFT(c30e_cctv_producer_retire(p1) == C30E_CCTV_OK, "first retire");
    c30e_cctv_sink_free(&s1);
    pthread_t sth; int shutdown_rc = -999;
    bool shutdown_created = start_actual_shutdown(&sth, &shutdown_rc);
    if (shutdown_created) pthread_join(sth, NULL);
    CHECK_SOFT(shutdown_created && shutdown_rc == C30E_CCTV_OK, "actual shutdown destroys");
    c30e_cctv_stats f; c30e_cctv_get_final_stats(&f);
    CHECK_SOFT(f.attempted == 1 && f.committed == 1 && f.collected == 1 &&
               f.pending == 0 && f.registrations == 1, "first final snapshot");
    CHECK_SOFT(!c30e_cctv_active(C30E_CCTV_TIER_BASELINE), "OFF after destruction");

    c30e_cctv_config c2 = cfg_new(); c2.ring_capacity = 8;
    CHECK_EQ(c30e_cctv_init(&c2), C30E_CCTV_OK, "second init");
    c30e_cctv_get_final_stats(&f);
    CHECK_SOFT(f.attempted == 0 && f.committed == 0 && f.registrations == 0,
               "reinit invalidates prior final snapshot");
    uint32_t p2; CHECK_EQ(c30e_cctv_producer_register(&p2), C30E_CCTV_OK, "second register");
    CHECK_SOFT(p2 == 0, "identity sequence resets only by reinit");
    CHECK_EQ(c30e_cctv_emit_tag(p2, 4501), C30E_CCTV_OK, "second emit");
    c30e_cctv_sink s2 = {0};
    CHECK_SOFT(c30e_cctv_sink_init(&s2, 4) == C30E_CCTV_OK, "second sink");
    CHECK_SOFT(c30e_cctv_collector_bind() == C30E_CCTV_OK, "second bind");
    CHECK_SOFT(c30e_cctv_collect(&s2) == 1, "second collect");
    c30e_cctv_expected_event e2[] = { { p2, 0, 4501 } };
    CHECK_SOFT(c30e_cctv_sink_verify(&s2, e2, 1) == C30E_CCTV_OK, "second identity");
    CHECK_SOFT(conserve() == 0, "second conservation");
    CHECK_SOFT(c30e_cctv_collector_unbind() == C30E_CCTV_OK, "second unbind");
    CHECK_SOFT(c30e_cctv_producer_retire(p2) == C30E_CCTV_OK, "second retire");
    c30e_cctv_sink_free(&s2);
    CHECK_SOFT(c30e_cctv_shutdown() == C30E_CCTV_OK, "second shutdown");
    c30e_cctv_get_final_stats(&f);
    CHECK_SOFT(f.attempted == 1 && f.committed == 1 && f.registrations == 1,
               "second final snapshot");
    if (g_fail == sf) OK("reinitialization after actual destruction conserved");
    return 0;
}

typedef struct {
    uint32_t pid;
    _Atomic(int) done;
    int rc_register, rc_retire, failures;
    unsigned retries;
} actual37_prod;
static void *actual37_producer(void *p) {
    actual37_prod *a = (actual37_prod *)p;
    a->rc_register = c30e_cctv_producer_register(&a->pid);
    if (a->rc_register != C30E_CCTV_OK) { atomic_store(&a->done, 1); return NULL; }
    for (int i = 0; i < 200; i++) {
        int rc; unsigned tries = 0;
        do {
            rc = c30e_cctv_emit_tag(a->pid, 4600 + (uint64_t)i);
            if (rc != C30E_CCTV_OK) {
                if (rc != C30E_CCTV_EXHAUSTED || ++tries > 1000000u) break;
                a->retries++;
                sched_yield();
            }
        } while (rc != C30E_CCTV_OK);
        if (rc != C30E_CCTV_OK) { a->failures++; break; }
    }
    a->rc_retire = c30e_cctv_producer_retire(a->pid);
    atomic_store(&a->done, 1);
    return NULL;
}
typedef struct {
    c30e_cctv_sink sink;
    _Atomic(int) *prod_done;
    int rc_bind, rc_unbind;
    unsigned iterations;
} actual37_coll;
static void *actual37_collector(void *p) {
    actual37_coll *a = (actual37_coll *)p;
    a->rc_bind = c30e_cctv_collector_bind();
    if (a->rc_bind != C30E_CCTV_OK) return NULL;
    bool prod_done = false;
    while (a->sink.count < 200 && a->iterations < 5000000u) {
        a->iterations++;
        if (c30e_cctv_collect(&a->sink) == 0) {
            if (atomic_load(a->prod_done)) { prod_done = true; break; }
            sched_yield();
        }
    }
    /* Final drain: events committed between the last zero collect() and the
     * producer-done observation must not be stranded. The producer sets done
     * only after its last emit and retire, so no new events can appear
     * during the drain; it ends at 200 collected or a zero collect on the
     * now-quiescent ring. */
    if (prod_done)
        while (a->sink.count < 200 && c30e_cctv_collect(&a->sink) != 0) { }
    a->rc_unbind = c30e_cctv_collector_unbind();
    return NULL;
}
static int t37_concurrent_producer_collect_reuse(void) {
    begin("37 concurrent producer/collector and slot reuse");
    int sf = g_fail;
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    actual37_prod prod; memset(&prod, 0, sizeof(prod));
    atomic_init(&prod.done, 0);
    prod.pid = UINT32_MAX;
    prod.rc_register = prod.rc_retire = -999;
    prod.failures = 0;
    actual37_coll coll; memset(&coll, 0, sizeof(coll));
    coll.prod_done = &prod.done;
    coll.rc_bind = coll.rc_unbind = -999;
    CHECK_SOFT(c30e_cctv_sink_init(&coll.sink, 256) == C30E_CCTV_OK, "sink");
    pthread_t pth, cth;
    bool prod_created = pthread_create(&pth, NULL, actual37_producer, &prod) == 0;
    CHECK_SOFT(prod_created, "create producer");
    bool coll_created = prod_created &&
        pthread_create(&cth, NULL, actual37_collector, &coll) == 0;
    CHECK_SOFT(coll_created, "create collector");
    if (!prod_created) atomic_store(&prod.done, 1);
    if (prod_created) pthread_join(pth, NULL);
    if (coll_created) pthread_join(cth, NULL);
    CHECK_SOFT(prod.rc_register == C30E_CCTV_OK, "producer registered");
    CHECK_SOFT(prod.failures == 0, "every tag eventually accepted");
    CHECK_SOFT(prod.rc_retire == C30E_CCTV_OK, "producer retires");
    CHECK_SOFT(coll.rc_bind == C30E_CCTV_OK && coll.rc_unbind == C30E_CCTV_OK,
               "collector lifecycle succeeds");
    CHECK_SOFT(coll.sink.count == 200, "all 200 events collected");
    c30e_cctv_expected_event exp[200];
    for (int i = 0; i < 200; i++)
        exp[i] = (c30e_cctv_expected_event){ prod.pid, (uint32_t)i, 4600 + i };
    CHECK_SOFT(c30e_cctv_sink_verify(&coll.sink, exp, 200) == C30E_CCTV_OK,
               "exact concurrent identities");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK_SOFT(s.accepted == 200 && s.committed == 200 && s.collected == 200 &&
               s.pending == 0 && s.outstanding == 0, "exact concurrent accounting");
    /* Retry reconciliation: the producer counts one retry per EXHAUSTED
     * (capacity) refusal that it retried with the same tag. In a successful
     * run each such refusal is exactly one dropped_capacity attempt, and
     * every other attempt is one of the 200 accepted events. Hence
     * dropped_capacity == retries and attempted == 200 + retries. All other
     * drop categories, abandonment and outstanding reservations must be 0;
     * any nonzero value here would mean the EXHAUSTED results were not pure
     * capacity refusals, breaking the reconciliation. */
    CHECK_SOFT(s.dropped_capacity == (uint64_t)prod.retries &&
               s.attempted == 200 + (uint64_t)prod.retries,
               "retries reconcile with dropped_capacity and attempted");
    CHECK_SOFT(s.dropped_retired == 0 && s.dropped_shutdown == 0 &&
               s.dropped_conflict == 0 && s.dropped_invalid == 0 &&
               s.dropped_admission == 0 && s.dropped_allocation == 0 &&
               s.abandoned == 0 && s.outstanding == 0 && s.lost == 0 &&
               s.owner_violations == 0 && s.shutdown_refusals == 0,
               "zero unexpected drops, abandonment and outstanding");
    CHECK_SOFT(conserve() == 0, "conservation");
    c30e_cctv_sink_free(&coll.sink);
    CHECK_SOFT(c30e_cctv_shutdown() == C30E_CCTV_OK, "quiescent shutdown");
    if (g_fail == sf) OK("concurrent publication/collection reused slots exactly");
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--fixture-32") == 0) {
        int result = t32_shutdown_vs_admitted_reserve();
        fprintf(stderr, "\nResults: %d passed, %d failed\n", g_pass, g_fail);
        return (result || g_fail) ? 1 : 0;
    }
    if (argc != 1) {
        fprintf(stderr, "usage: %s [--fixture-32]\n", argv[0]);
        return 2;
    }
    fprintf(stderr, "C30e E2.1e hardening fixtures (16-37)\n");
    int r = 0;
    RUN_FIXTURE(t16_concurrent_publish);
    RUN_FIXTURE(t17_wraparound);
    RUN_FIXTURE(t18_abandon);
    RUN_FIXTURE(t19_collector_contention);
    RUN_FIXTURE(t20_lifecycle_boundaries);
    RUN_FIXTURE(t21_sink_full_retry);
    RUN_FIXTURE(t22_sink_detection);
    RUN_FIXTURE(t23_discard_accounting);
    RUN_FIXTURE(t24_alloc_injection);
    RUN_FIXTURE(t25_final_accounting);
    RUN_FIXTURE(t26_unauthorized_reserve);
    RUN_FIXTURE(t27_commit_misuse);
    RUN_FIXTURE(t28_transfer);
    RUN_FIXTURE(t29_shutdown_accounting);
    RUN_FIXTURE(t30_epoch);
    RUN_FIXTURE(t31_emit_tag_shutdown_interleaving);
    RUN_FIXTURE(t32_shutdown_vs_admitted_reserve);
    RUN_FIXTURE(t33_shutdown_between_reserve_and_commit);
    RUN_FIXTURE(t34_shutdown_vs_admitted_collect);
    RUN_FIXTURE(t35_refusal_then_publication_and_destruction);
    RUN_FIXTURE(t36_reinit_after_destruction);
    RUN_FIXTURE(t37_concurrent_producer_collect_reuse);
    fprintf(stderr, "\nResults: %d passed, %d failed\n", g_pass, g_fail);
    if (g_fail || r) { fprintf(stderr, "OVERALL: FAIL\n"); return 1; }
    fprintf(stderr, "OVERALL: PASS\n");
    return 0;
}
