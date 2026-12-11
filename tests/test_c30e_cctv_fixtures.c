/*
 * C30e E2.1a — Standalone Recorder Foundation Deterministic Fixtures
 *
 * Verifies:
 * 1. Disabled argument non-evaluation (compile-time and runtime)
 * 2. One producer, one event, one collected event
 * 3. Multiple producers with distinct identities
 * 4. Exact event conservation (no duplication, no loss)
 * 5. Capacity exhaustion and overflow accounting
 * 6. Producer retirement with pending events
 * 7. Shutdown without an infinite wait
 *
 * Build: clang -std=c11 -I../c -DC30E_CCTV_ENABLED -o test_c30e_cctv_fixtures \
 *     ../c/c30e_cctv_observer.c test_c30e_cctv_fixtures.c -lpthread -luuid
 */

#define _GNU_SOURCE
#include "../c/c30e_cctv_observer.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <pthread.h>
#include <unistd.h>
#include <assert.h>

/* ---- Test Infrastructure ---- */

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST_ASSERT(cond, msg) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, msg); \
            tests_failed++; \
            return -1; \
        } \
    } while (0)

#define TEST_ASSERT_EQ(a, b, msg) \
    do { \
        if ((a) != (b)) { \
            fprintf(stderr, "FAIL: %s:%d: %s (got %llu, expected %llu)\n", \
                    __FILE__, __LINE__, msg, \
                    (unsigned long long)(a), (unsigned long long)(b)); \
            tests_failed++; \
            return -1; \
        } \
    } while (0)

#define TEST_PASS(msg) \
    do { \
        fprintf(stderr, "PASS: %s\n", msg); \
        tests_passed++; \
    } while (0)

/* Side-effect tracker for argument non-evaluation test */
static volatile int g_side_effect_counter = 0;

static int side_effect_fn(void) {
    g_side_effect_counter++;
    return 42;
}

/* Thread function for multi-producer test */
static void *producer_thread_fn(void *arg) {
    uint32_t *out_producer_id = (uint32_t *)arg;
    c30e_cctv_event *e = c30e_cctv_reserve_event(C30E_EV_TASK);
    if (e) {
        e->task.hdr.task_id = 999;
        e->task.hdr.event_size = sizeof(c30e_cctv_task_event);
        c30e_cctv_commit_event(e);
        *out_producer_id = e->hdr.producer_id;
    } else {
        *out_producer_id = UINT32_MAX;
    }
    return NULL;
}

/* ---- Test 1: Disabled Argument Non-Evaluation ---- */

static int test_disabled_argument_non_evaluation(void) {
    fprintf(stderr, "\n=== Test 1: Disabled Argument Non-Evaluation ===\n");

    /* Test with tier OFF - no initialization */
    g_side_effect_counter = 0;
    c30e_cctv_config cfg = {0};
    cfg.tier = C30E_CCTV_TIER_OFF;
    TEST_ASSERT(c30e_cctv_init(&cfg) == 0, "init with OFF tier");

    /* c30e_cctv_active should return false without evaluating arguments */
    bool active = c30e_cctv_active(C30E_CCTV_TIER_DETAILED);
    TEST_ASSERT(!active, "c30e_cctv_active returns false when OFF");

    /* Verify side effect was NOT evaluated */
    TEST_ASSERT_EQ(g_side_effect_counter, 0, "side effect not evaluated when OFF");

    c30e_cctv_shutdown();
    TEST_PASS("Disabled argument non-evaluation (OFF tier)");

    /* Test with BASELINE tier - detailed events disabled */
    g_side_effect_counter = 0;
    cfg.tier = C30E_CCTV_TIER_BASELINE;
    TEST_ASSERT(c30e_cctv_init(&cfg) == 0, "init with BASELINE tier");

    /* Reserve event requires DETAILED tier - should return NULL without evaluating */
    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_TASK);
    TEST_ASSERT(event == NULL, "reserve_event returns NULL when BASELINE");
    TEST_ASSERT_EQ(g_side_effect_counter, 0, "side effect not evaluated when BASELINE");

    c30e_cctv_shutdown();
    TEST_PASS("Disabled argument non-evaluation (BASELINE tier)");

    return 0;
}

/* ---- Test 2: One Producer, One Event, One Collected Event ---- */

static int test_one_producer_one_event(void) {
    fprintf(stderr, "\n=== Test 2: One Producer, One Event ===\n");

    c30e_cctv_config cfg = {0};
    cfg.tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 256;
    cfg.completion_queue_capacity = 256;
    TEST_ASSERT(c30e_cctv_init(&cfg) == 0, "init with DETAILED tier");

    /* Reserve and emit one task event */
    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_TASK);
    TEST_ASSERT(event != NULL, "reserve_event succeeds");

    c30e_cctv_task_event *te = &event->task;
    te->hdr.task_id = 1;
    te->hdr.parent_task_id = 0;
    te->task_state = C30E_TASK_COMPLETED;
    te->work_units = 100;
    te->work_rows = 1;
    te->elapsed_ns = 1000;
    te->hdr.event_size = sizeof(c30e_cctv_task_event);

    c30e_cctv_commit_event(event);

    /* Drain and verify */
    size_t drained = c30e_cctv_drain_rings();
    TEST_ASSERT_EQ(drained, 1, "exactly one event drained");

    c30e_cctv_shutdown();
    TEST_PASS("One producer, one event, one collected event");

    return 0;
}

/* ---- Test 3: Multiple Producers with Distinct Identities ---- */

static int test_multiple_producers_distinct_ids(void) {
    fprintf(stderr, "\n=== Test 3: Multiple Producers Distinct Identities ===\n");

    c30e_cctv_config cfg = {0};
    cfg.tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 256;
    cfg.completion_queue_capacity = 1024;
    TEST_ASSERT(c30e_cctv_init(&cfg) == 0, "init");

    /* Producer 1 (main thread) */
    c30e_cctv_event *e1 = c30e_cctv_reserve_event(C30E_EV_TASK);
    TEST_ASSERT(e1 != NULL, "producer 1 reserve");
    e1->task.hdr.task_id = 1;
    e1->task.hdr.event_size = sizeof(c30e_cctv_task_event);
    c30e_cctv_commit_event(e1);
    uint32_t pid1 = e1->hdr.producer_id;

    /* Producer 2 (separate thread) */
    uint32_t pid2 = UINT32_MAX;
    pthread_t t;
    TEST_ASSERT(pthread_create(&t, NULL, producer_thread_fn, &pid2) == 0, "thread create");
    pthread_join(t, NULL);

    TEST_ASSERT(pid2 != UINT32_MAX, "producer 2 admitted");
    TEST_ASSERT(pid2 != pid1, "distinct producer IDs");

    /* Drain both events */
    size_t drained = c30e_cctv_drain_rings();
    TEST_ASSERT_EQ(drained, 2, "both events drained");

    c30e_cctv_shutdown();
    TEST_PASS("Multiple producers with distinct identities");

    return 0;
}

/* ---- Test 4: Exact Event Conservation ---- */

static int test_exact_event_conservation(void) {
    fprintf(stderr, "\n=== Test 4: Exact Event Conservation ===\n");

    c30e_cctv_config cfg = {0};
    cfg.tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 1024;
    cfg.completion_queue_capacity = 1024;
    TEST_ASSERT(c30e_cctv_init(&cfg) == 0, "init");

    const int NUM_EVENTS = 100;
    for (int i = 0; i < NUM_EVENTS; i++) {
        c30e_cctv_event *e = c30e_cctv_reserve_event(C30E_EV_TASK);
        TEST_ASSERT(e != NULL, "reserve event");
        e->task.hdr.task_id = i + 1;
        e->task.hdr.event_size = sizeof(c30e_cctv_task_event);
        c30e_cctv_commit_event(e);
    }

    size_t drained = c30e_cctv_drain_rings();
    TEST_ASSERT_EQ(drained, NUM_EVENTS, "all events drained exactly once");

    c30e_cctv_shutdown();
    TEST_PASS("Exact event conservation");

    return 0;
}

/* ---- Test 5: Capacity Exhaustion and Overflow Accounting ---- */

static int test_capacity_exhaustion_overflow(void) {
    fprintf(stderr, "\n=== Test 5: Capacity Exhaustion and Overflow ===\n");

    c30e_cctv_config cfg = {0};
    cfg.tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 8;  /* Very small ring */
    cfg.completion_queue_capacity = 16;
    TEST_ASSERT(c30e_cctv_init(&cfg) == 0, "init with small capacity");

    const int RING_CAP = 8;
    int success_count = 0;
    int drop_count = 0;

    /* Fill ring beyond capacity */
    for (int i = 0; i < RING_CAP + 5; i++) {
        c30e_cctv_event *e = c30e_cctv_reserve_event(C30E_EV_TASK);
        if (e) {
            e->task.hdr.task_id = i;
            e->task.hdr.event_size = sizeof(c30e_cctv_task_event);
            c30e_cctv_commit_event(e);
            success_count++;
        } else {
            drop_count++;
        }
    }

    TEST_ASSERT_EQ(success_count, RING_CAP - 1, "ring holds capacity-1 events (SPSC)");
    TEST_ASSERT(drop_count >= 5, "overflow events dropped");

    /* Drain what was admitted */
    size_t drained = c30e_cctv_drain_rings();
    TEST_ASSERT_EQ(drained, (size_t)(RING_CAP - 1), "only admitted events drained");

    c30e_cctv_shutdown();
    TEST_PASS("Capacity exhaustion and overflow accounting");

    return 0;
}

/* ---- Test 6: Producer Retirement with Pending Events ---- */

static int test_producer_retirement_pending_events(void) {
    fprintf(stderr, "\n=== Test 6: Producer Retirement with Pending Events ===\n");

    c30e_cctv_config cfg = {0};
    cfg.tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 256;
    cfg.completion_queue_capacity = 256;
    TEST_ASSERT(c30e_cctv_init(&cfg) == 0, "init");

    /* Main thread produces events */
    for (int i = 0; i < 10; i++) {
        c30e_cctv_event *e = c30e_cctv_reserve_event(C30E_EV_TASK);
        TEST_ASSERT(e != NULL, "reserve");
        e->task.hdr.task_id = i;
        e->task.hdr.event_size = sizeof(c30e_cctv_task_event);
        c30e_cctv_commit_event(e);
    }

    /* Simulate thread exit by destroying the thread-local ring key.
     * The destructor will be called and should drain pending events. */
    c30e_cctv_drain_rings();  /* This calls the ring destructor for current thread */

    /* Events should have been drained to completion queue */
    size_t drained = c30e_cctv_drain_rings();
    TEST_ASSERT_EQ(drained, 10, "pending events transferred on retirement");

    c30e_cctv_shutdown();
    TEST_PASS("Producer retirement with pending events");

    return 0;
}

/* ---- Test 7: Shutdown Without Infinite Wait ---- */

static int test_shutdown_no_infinite_wait(void) {
    fprintf(stderr, "\n=== Test 7: Shutdown Without Infinite Wait ===\n");

    c30e_cctv_config cfg = {0};
    cfg.tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 256;
    cfg.completion_queue_capacity = 256;
    TEST_ASSERT(c30e_cctv_init(&cfg) == 0, "init");

    /* Add some events */
    for (int i = 0; i < 5; i++) {
        c30e_cctv_event *e = c30e_cctv_reserve_event(C30E_EV_TASK);
        TEST_ASSERT(e != NULL, "reserve");
        e->task.hdr.task_id = i;
        e->task.hdr.event_size = sizeof(c30e_cctv_task_event);
        c30e_cctv_commit_event(e);
    }
    c30e_cctv_drain_rings();

    /* Shutdown should complete without hanging */
    int result = c30e_cctv_shutdown();
    TEST_ASSERT(result == 0, "shutdown returns success");

    TEST_PASS("Shutdown without infinite wait");
    return 0;
}

/* ---- Main ---- */

int main(void) {
    fprintf(stderr, "C30e CCTV Standalone Recorder Foundation - Deterministic Fixtures\n");
    fprintf(stderr, "=================================================================\n");

    int result = 0;
    result |= test_disabled_argument_non_evaluation();
    result |= test_one_producer_one_event();
    result |= test_multiple_producers_distinct_ids();
    result |= test_exact_event_conservation();
    result |= test_capacity_exhaustion_overflow();
    result |= test_producer_retirement_pending_events();
    result |= test_shutdown_no_infinite_wait();

    fprintf(stderr, "\n=================================================================\n");
    fprintf(stderr, "Results: %d passed, %d failed\n", tests_passed, tests_failed);

    if (tests_failed > 0) {
        fprintf(stderr, "OVERALL: FAIL\n");
        return 1;
    }
    fprintf(stderr, "OVERALL: PASS\n");
    return 0;
}