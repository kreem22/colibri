/*
 * C30e E2.1c — Additional deterministic fixtures (16-25).
 *
 * Build (isolated; no production integration):
 *   clang -std=c11 -I../c -DC30E_CCTV_ENABLED=1 -o test_c30e_cctv_hardening \
 *     ../c/c30e_cctv_observer.c test_c30e_cctv_hardening.c -lpthread
 *
 * Run with bounded timeout (see run_c30e_cctv_fixtures.sh):
 *   timeout 10s ./test_c30e_cctv_hardening
 *
 * Existing fixtures 1-15 in the other two files are unchanged.
 */

#define _GNU_SOURCE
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

/* ---- 16. Collection while producers actively publish ---- */
static atomic_int g_pub_done;
static void *pub_thread(void *arg) {
    uint32_t pid;
    if (c30e_cctv_producer_register(&pid) != C30E_CCTV_OK) return NULL;
    for (int i = 0; i < 8; i++) c30e_cctv_emit_tag(pid, 2000 + i);
    c30e_cctv_producer_retire(pid);
    *(uint32_t *)arg = pid;
    atomic_store(&g_pub_done, 1);
    return NULL;
}
static int t16_concurrent_publish(void) {
    begin("16 collection while producers publish");
    c30e_cctv_config c = cfg_new();
    CHECK_EQ(c30e_cctv_init(&c), C30E_CCTV_OK, "init");
    atomic_store(&g_pub_done, 0);
    uint32_t pid = UINT32_MAX;
    pthread_t th;
    CHECK_EQ(pthread_create(&th, NULL, pub_thread, &pid), 0, "create");
    c30e_cctv_sink sink;
    CHECK_EQ(c30e_cctv_sink_init(&sink, 16), C30E_CCTV_OK, "sink");
    CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK, "bind");
    uint32_t total = 0;
    for (unsigned spin = 0; spin < 1000000u && total < 8; spin++) {
        total += c30e_cctv_collect(&sink);
        if (atomic_load(&g_pub_done) && total >= 8) break;
        sched_yield();
    }
    pthread_join(th, NULL);
    CHECK_EQ(total, 8, "all concurrently published events collected");
    CHECK(pid != UINT32_MAX, "producer registered");
    c30e_cctv_expected_event exp[8];
    for (int i = 0; i < 8; i++) exp[i] = (c30e_cctv_expected_event){ pid, (uint32_t)i, 2000 + i };
    CHECK_EQ(c30e_cctv_sink_verify(&sink, exp, 8), C30E_CCTV_OK, "identities intact");
    CHECK_EQ(sink.duplicates, 0, "no duplicates");
    CHECK(conserve() == 0, "conservation");
    CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK, "unbind");
    c30e_cctv_sink_free(&sink);
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("concurrent publish/collect conserved");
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
    uint32_t got = c30e_cctv_collect(&s);              /* must be refused */
    *(uint32_t *)arg = got;
    c30e_cctv_ring_discard_pending(pid);               /* must be refused */
    c30e_cctv_collector_unbind();                      /* must be refused */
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
    CHECK(vs.owner_violations >= 3, "collect/discard/unbind misuse counted out-of-band");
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

/* ---- 22. Independent detection of missing/duplicate/unexpected ---- */
static int t22_sink_detection(void) {
    begin("22 independent missing/duplicate/unexpected detection");
    c30e_cctv_sink s; CHECK_EQ(c30e_cctv_sink_init(&s, 4), C30E_CCTV_OK, "sink");
    c30e_cctv_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.hdr.producer_id = 0; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 10;
    CHECK_EQ(c30e_cctv_sink_offer(&s, &ev), C30E_CCTV_OK, "offer A");
    ev.hdr.producer_sequence = 1; ev.hdr.task_id = 11;
    CHECK_EQ(c30e_cctv_sink_offer(&s, &ev), C30E_CCTV_OK, "offer B");
    ev.hdr.producer_id = 1; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 20;
    CHECK_EQ(c30e_cctv_sink_offer(&s, &ev), C30E_CCTV_OK, "offer C");
    /* Expected omits B: B is unexpected, expected B is missing. */
    c30e_cctv_expected_event exp[] = { {0,0,10},{1,0,20} };
    CHECK_EQ(c30e_cctv_sink_verify(&s, exp, 2), C30E_CCTV_INVALID, "mismatch detected");
    CHECK_EQ(s.unexpected, 1, "one unexpected event");
    CHECK_EQ(s.missing, 1, "one missing event");
    /* Deliberate duplicate of A. */
    memset(&ev, 0, sizeof(ev));
    ev.hdr.producer_id = 0; ev.hdr.producer_sequence = 0; ev.hdr.task_id = 10;
    CHECK_EQ(c30e_cctv_sink_offer(&s, &ev), C30E_CCTV_DUPLICATE, "duplicate refused");
    CHECK_EQ(s.duplicates, 1, "duplicate counted");
    c30e_cctv_expected_event all[] = { {0,0,10},{0,1,11},{1,0,20} };
    CHECK_EQ(c30e_cctv_sink_verify(&s, all, 3), C30E_CCTV_INVALID, "verify still fails on duplicate");
    c30e_cctv_sink_free(&s);
    OK("sink independently detected all three fault classes");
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

/* ---- 24. Actual allocation-failure injection vs budget rejection ---- */
static int t24_alloc_injection(void) {
    begin("24 allocation-failure injection vs budget rejection");
    c30e_cctv_config good = cfg_new();
    good.byte_budget = 512ULL * 1024ULL * 1024ULL;
    c30e_cctv_test_inject_alloc_failure(true);
    CHECK_EQ(c30e_cctv_init(&good), C30E_CCTV_NOMEM, "injected calloc failure");
    CHECK(!c30e_cctv_active(C30E_CCTV_TIER_DETAILED), "not active after injection");
    c30e_cctv_test_inject_alloc_failure(false);
    c30e_cctv_config tiny = cfg_new();
    tiny.byte_budget = 1;
    CHECK_EQ(c30e_cctv_init(&tiny), C30E_CCTV_NOMEM, "budget rejection");
    c30e_cctv_stats s; c30e_cctv_get_stats(&s);
    CHECK(s.dropped_allocation >= 2, "both failures counted as allocation drops");
    CHECK_EQ(c30e_cctv_init(&good), C30E_CCTV_OK, "valid init after both failures");
    CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK, "shutdown");
    OK("real allocation failure distinct from budget rejection");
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

int main(void) {
    fprintf(stderr, "C30e E2.1c hardening fixtures (16-25)\n");
    int r = 0;
    r |= t16_concurrent_publish();
    r |= t17_wraparound();
    r |= t18_abandon();
    r |= t19_collector_contention();
    r |= t20_lifecycle_boundaries();
    r |= t21_sink_full_retry();
    r |= t22_sink_detection();
    r |= t23_discard_accounting();
    r |= t24_alloc_injection();
    r |= t25_final_accounting();
    fprintf(stderr, "\nResults: %d passed, %d failed\n", g_pass, g_fail);
    if (g_fail || r) { fprintf(stderr, "OVERALL: FAIL\n"); return 1; }
    fprintf(stderr, "OVERALL: PASS\n");
    return 0;
}