/*
 * E2.3b1-R1 standalone regressions. All capture execution is model-free and
 * uses the unchanged accepted recorder and validator.
 */
#define _GNU_SOURCE
#include "../c/c30e_cctv_capture.h"
#include "../c/c30e_cctv_validator.h"

#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>

static int g_pass;
static int g_fail;

#define CHECK(c, m) do { \
    if (!(c)) { fprintf(stderr, "  FAIL: %s (line %d)\n", (m), __LINE__); \
                return -1; } \
} while (0)
#define CHECK_EQ(a, b, m) do { \
    uint64_t _a = (uint64_t)(a), _b = (uint64_t)(b); \
    if (_a != _b) { fprintf(stderr, "  FAIL: %s (%" PRIu64 " != %" PRIu64 \
                            ", line %d)\n", (m), _a, _b, __LINE__); return -1; } \
} while (0)
#define RUN_FIXTURE(f) do { \
    if (g_fail) { fprintf(stderr, "  SKIP: %s\n", #f); } \
    else if ((f)() != 0) { g_fail++; } \
    else { fprintf(stderr, "  PASS: %s\n", #f); g_pass++; } \
} while (0)

static void enabled_config(c30e_cctv_capture_config *cfg,
                           uint32_t ring_capacity) {
    c30e_cctv_capture_config_set_defaults(cfg);
    cfg->runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg->ring_capacity = ring_capacity;
    cfg->sink_capacity = ring_capacity - 1u;
}

static int foreign_start(uint32_t ring_capacity, uint32_t max_producers,
                         uint32_t *producer_id) {
    c30e_cctv_config cfg = {
        .tier = C30E_CCTV_TIER_DETAILED,
        .byte_budget = C30E_CCTV_CAPTURE_RECORDER_BUDGET_DEFAULT,
        .ring_capacity = ring_capacity,
        .max_producers = max_producers
    };
    if (c30e_cctv_init(&cfg) != C30E_CCTV_OK) return -1;
    if (producer_id &&
        c30e_cctv_producer_register(producer_id) != C30E_CCTV_OK) return -1;
    return 0;
}

static int foreign_stop(uint32_t producer_id, int has_producer,
                        int collector_bound) {
    if (has_producer && c30e_cctv_producer_retire(producer_id) != C30E_CCTV_OK)
        return -1;
    if (collector_bound && c30e_cctv_collector_unbind() != C30E_CCTV_OK)
        return -1;
    return c30e_cctv_shutdown() == C30E_CCTV_OK ? 0 : -1;
}

static int verify_equations(const c30e_cctv_stats *s) {
    uint64_t attempted_right =
        s->accepted + s->dropped_capacity + s->dropped_retired +
        s->dropped_shutdown + s->dropped_conflict + s->dropped_invalid;
    CHECK_EQ(s->attempted, attempted_right, "E1 attempt equation");
    CHECK_EQ(s->accepted, s->committed + s->abandoned + s->outstanding,
             "E2 acceptance equation");
    CHECK_EQ(s->committed, s->collected + s->lost + s->pending,
             "E3 committed equation");
    CHECK_EQ(s->registrations_attempted, s->registrations + s->dropped_admission,
             "E4 registration equation");
    return 0;
}

/* Original t01: one-shot lifecycle, full manifest, and event/run identity. */
static int t01_successful_lifecycle(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 64);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *unstarted = NULL;
    c30e_cctv_capture_context_init(&unstarted, &cfg);
    CHECK(unstarted != NULL, "eligible context can exist without recorder");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&unstarted), C30E_CCTV_CAPTURE_OK,
             "destroying an unstarted context is local-only");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "unstarted destruction leaves recorder OFF");

    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "enabled context allocated");
    CHECK_EQ(c30e_cctv_capture_test_adapter_allocation_count(), 6,
             "only the two contexts and their bounded staging were allocated");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx),
             C30E_CCTV_CAPTURE_STATE_ELIGIBLE,
             "context starts ELIGIBLE");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_OK,
             "context status is initially OK");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "construction did not initialize recorder");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK,
             "one-shot begin succeeds");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_INVALID_STATE,
             "ACTIVE cannot begin again or acquire duplicate resources");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_DETAILED,
             "begin initialized owned recorder");
    const c30e_cctv_capture_identity *identity =
        c30e_cctv_capture_get_identity(ctx);
    CHECK(identity != NULL, "identity assigned");
    CHECK(identity->request_sequence != 0 && identity->forward_id != 0 &&
          identity->task_id != 0, "identity sentinels are nonzero");

    for (unsigned i = 0; i < 3; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "typed TASK event emitted");
    CHECK_EQ(c30e_cctv_capture_test_adapter_allocation_count(), 6,
             "begin and per-event emission allocate no adapter memory");

    c30e_cctv_evidence *ev = NULL;
    c30e_cctv_capture_status finalize_status =
        c30e_cctv_capture_finalize(ctx, &ev);
    if (finalize_status != C30E_CCTV_CAPTURE_OK)
        fprintf(stderr, "  finalize status=%u state=%u cleanup_mask=%u tier=%u\n",
                (unsigned)finalize_status,
                (unsigned)c30e_cctv_capture_get_state(ctx),
                c30e_cctv_capture_get_cleanup_error_mask(ctx),
                (unsigned)c30e_cctv_get_tier());
    CHECK_EQ(finalize_status, C30E_CCTV_CAPTURE_OK,
             "finalization succeeds");
    CHECK(ev != NULL && ev->final_snapshot_available,
          "caller receives valid FINAL evidence");
    CHECK_EQ(ev->event_count, 3, "three copied records");
    CHECK_EQ(ev->manifest.registry_slots, 1, "one physical registry slot");
    CHECK_EQ(ev->manifest.ring_capacity, 64, "normalized ring capacity");
    CHECK_EQ(ev->manifest.buffer_capacity_events, 64,
             "manifest physical event capacity");
    CHECK(ev->manifest.buffer_capacity_bytes <= cfg.recorder_byte_budget,
          "actual recorder allocation is within its explicit sub-budget");
    CHECK_EQ(ev->recorder_allocated_bytes,
             ev->manifest.buffer_capacity_bytes,
             "recorder allocation copied from actual manifest");
    CHECK_EQ(ev->aggregate_allocation_bound,
             ev->recorder_allocation_limit + ev->sink_allocation_bytes +
                 ev->context_allocation_bytes + ev->evidence_allocation_bytes,
             "aggregate allocation bound partitions every owned allocation");
    CHECK(ev->aggregate_allocation_bound <= cfg.byte_budget &&
          cfg.byte_budget <= C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX,
          "aggregate allocation bound obeys hard ceiling");
    fprintf(stderr,
            "  allocation-bound=%" PRIu64 " recorder-limit=%" PRIu64
            " recorder-manifest=%" PRIu64 " sink=%" PRIu64
            " context=%" PRIu64 " evidence=%" PRIu64 "\n",
            ev->aggregate_allocation_bound, ev->recorder_allocation_limit,
            ev->recorder_allocated_bytes, ev->sink_allocation_bytes,
            ev->context_allocation_bytes, ev->evidence_allocation_bytes);
    CHECK_EQ(ev->final_stats.registrations, 1, "one adapter producer");
    CHECK_EQ(ev->final_stats.attempted, 3, "three attempts");
    CHECK_EQ(ev->final_stats.committed, 3, "three commits");
    CHECK_EQ(ev->final_stats.collected, 3, "three collected");
    CHECK_EQ(ev->final_stats.lost, 0, "no discarded committed events");
    CHECK_EQ(ev->request_sequence, identity->request_sequence,
             "evidence request sequence matches owned identity");
    CHECK_EQ(ev->forward_id, identity->forward_id,
             "evidence forward identity matches owned identity");
    CHECK_EQ(ev->task_id, identity->task_id,
             "evidence task identity matches owned identity");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
             "evidence quality is independent and clean");
    CHECK(verify_equations(&ev->final_stats) == 0,
          "all recorder accounting equations balance");
    CHECK(memcmp(ev->manifest.run_id, ev->events[0].hdr.run_id, 16) == 0,
          "event run binding matches copied manifest");
    CHECK(memcmp(ev->snapshot_run_id, ev->manifest.run_id, 16) == 0,
          "final counters explicitly bind to owned manifest run");
    CHECK(memcmp(ev->events[0].hdr.request_id, identity->request_id, 16) == 0,
          "adapter request identity is in emitted record");
    CHECK_EQ(ev->events[0].hdr.forward_id, identity->forward_id,
             "adapter forward identity is in emitted record");
    CHECK_EQ(ev->events[0].hdr.task_id, identity->task_id,
             "adapter task identity is in emitted record");
    CHECK_EQ(ev->events[0].task.source_symbol[0], 0,
             "no caller-controlled label is present");
    CHECK_EQ(ev->events[0].hdr.producer_id, 0,
             "recorder-owned producer ID remains intact");
    CHECK_EQ(ev->events[0].hdr.producer_sequence, 0,
             "recorder-owned producer sequence remains intact");
    for (unsigned i = 0; i < 3; i++) {
        CHECK(memcmp(ev->events[i].hdr.request_id, identity->request_id, 16) == 0,
              "every successful event binds its owned request identity");
        CHECK_EQ(ev->events[i].hdr.forward_id, identity->forward_id,
                 "every successful event binds its owned forward identity");
        CHECK_EQ(ev->events[i].hdr.task_id, identity->task_id,
                 "every successful event binds its owned task identity");
        CHECK_EQ(ev->events[i].hdr.producer_sequence, i,
                 "successful recorder sequence is contiguous");
    }
    CHECK_EQ(c30e_cctv_capture_test_adapter_allocation_count(), 6,
             "finalization uses preallocated evidence staging");

    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_INVALID_STATE,
             "begin is rejected after FINALIZED");
    c30e_cctv_capture_evidence_release(ev);
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx), C30E_CCTV_CAPTURE_OK,
             "finalized context destroys cleanly");
    return 0;
}

/* Original t02: all foreign-recorder states are rejected without mutation. */
static int t02_foreign_recorder_ownership(void) {
    for (unsigned scenario = 0; scenario < 3; scenario++) {
        uint32_t foreign_id = UINT32_MAX;
        int has_producer = scenario == 1;
        int bound = scenario == 2;
        CHECK(foreign_start(32, 2, has_producer ? &foreign_id : NULL) == 0,
              "foreign recorder started");
        if (bound)
            CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK,
                     "foreign collector bound");

        c30e_cctv_run_manifest before_manifest, after_manifest;
        c30e_cctv_stats before_stats, after_stats;
        memset(&before_stats, 0, sizeof(before_stats));
        memset(&after_stats, 0, sizeof(after_stats));
        CHECK_EQ(c30e_cctv_get_manifest(&before_manifest), C30E_CCTV_OK,
                 "foreign manifest available");
        c30e_cctv_get_stats(&before_stats);

        c30e_cctv_capture_config cfg;
        enabled_config(&cfg, 32);
        c30e_cctv_capture *ctx = NULL;
        c30e_cctv_capture_context_init(&ctx, &cfg);
        CHECK(ctx != NULL, "candidate context allocated without recorder access");
        CHECK_EQ(c30e_cctv_capture_begin(ctx),
                 C30E_CCTV_CAPTURE_OWNERSHIP_CONFLICT,
                 "active foreign run rejected before adapter mutation");
        CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
                 C30E_CCTV_CAPTURE_OWNERSHIP_CONFLICT,
                 "destroy releases only local candidate allocations");

        CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_DETAILED,
                 "foreign recorder remains active");
        CHECK_EQ(c30e_cctv_get_manifest(&after_manifest), C30E_CCTV_OK,
                 "foreign manifest still available");
        c30e_cctv_get_stats(&after_stats);
        CHECK(memcmp(&before_manifest, &after_manifest,
                     sizeof(before_manifest)) == 0,
              "foreign manifest unchanged");
        CHECK(memcmp(&before_stats, &after_stats, sizeof(before_stats)) == 0,
              "all foreign recorder counters remain unchanged");
        if (bound)
            CHECK(c30e_cctv_collector_is_owner(),
                  "foreign collector binding remains owned by caller");

        c30e_cctv_capture_config off_cfg;
        c30e_cctv_capture_config_set_defaults(&off_cfg);
        c30e_cctv_capture *disabled = NULL;
        c30e_cctv_capture_context_init(&disabled, &off_cfg);
        CHECK_EQ(c30e_cctv_capture_context_destroy(&disabled),
                 C30E_CCTV_CAPTURE_DISABLED,
                 "runtime-OFF context does not touch foreign recorder");
        c30e_cctv_get_stats(&after_stats);
        CHECK_EQ(after_stats.registrations, before_stats.registrations,
                 "OFF construction and destruction leave foreign state unchanged");
        CHECK(foreign_stop(foreign_id, has_producer, bound) == 0,
              "test owner safely shuts down its own foreign run");
    }
    return 0;
}

/* Original t03: ring-full refusal and a real open reservation after failed commit. */
static int t03_emission_loss_and_commit_failure(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 2);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "small-ring context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "sole usable ring event accepted");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_EMISSION_LOSS, "full ring refusal retained");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_ACTIVE,
             "degraded capture remains finalizable");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "degraded evidence can finalize");
    CHECK(ev->final_snapshot_available && ev->emission_loss,
          "finalized bundle records emission loss and final snapshot");
    CHECK_EQ(ev->final_stats.dropped_capacity, 1, "ring refusal counted");
    CHECK_EQ(ev->event_count, 1, "accepted event retained");
    CHECK(verify_equations(&ev->final_stats) == 0, "accounting balances");
    c30e_cctv_capture_evidence_release(ev);
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_EMISSION_LOSS, "quality loss remains visible");

    enabled_config(&cfg, 8);
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "commit-failure context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "simulated commit refusal leaves reservation for owner retirement");
    ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "open reservation is safely finalized by retirement");
    CHECK(ev != NULL && ev->emission_loss, "commit failure is evidence-visible");
    CHECK_EQ(ev->final_stats.accepted, 1, "reservation accepted");
    CHECK_EQ(ev->final_stats.committed, 0, "failed commit never published");
    CHECK_EQ(ev->final_stats.abandoned, 1, "retirement accounts open reservation");
    CHECK_EQ(ev->final_stats.outstanding, 0, "no outstanding reservation");
    CHECK(verify_equations(&ev->final_stats) == 0, "accounting balances");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* Original t04: exact-fit is not overflow; actual excess is discarded and counted. */
static int t04_sink_capacity_and_cost(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 4);
    cfg.sink_capacity = 3;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "exact-fit sink context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    for (unsigned i = 0; i < 3; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "emit exact-fit event");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "exact-fit finalized");
    CHECK_EQ(ev->event_count, 3, "sink exactly filled");
    CHECK_EQ(ev->sink_overflow, 0, "exact-fit is not overflow");
    CHECK_EQ(ev->final_stats.lost, 0, "no records discarded");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    enabled_config(&cfg, 16);
    cfg.sink_capacity = 4;
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "small-sink context allocated in fixture profile");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    for (unsigned i = 0; i < 10; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "emit event");
    ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "overflowed but owned capture is finalized");
    CHECK_EQ(ev->event_count, 4, "sink retains four records");
    CHECK_EQ(ev->sink_overflow, 1, "pending records establish overflow");
    CHECK_EQ(ev->discarded_events, 1, "overflow evidence records discard");
    CHECK_EQ(ev->final_stats.lost, 6, "discard records actual six lost");
    CHECK_EQ(ev->final_stats.drop_epoch, 6, "drop epoch reflects discard");
    CHECK(verify_equations(&ev->final_stats) == 0, "accounting balances");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    const uint32_t counts[] = {64, 256, 1023};
    for (size_t c = 0; c < sizeof(counts) / sizeof(counts[0]); c++) {
        uint32_t n = counts[c];
        c30e_cctv_sink sink = {0};
        CHECK_EQ(c30e_cctv_sink_init(&sink, n), C30E_CCTV_OK,
                 "model-free collection sink allocated");
        c30e_cctv_config recorder_cfg = {
            .tier = C30E_CCTV_TIER_DETAILED,
            .byte_budget = C30E_CCTV_DEFAULT_BYTE_BUDGET,
            .ring_capacity = 1024,
            .max_producers = 1
        };
        CHECK_EQ(c30e_cctv_init(&recorder_cfg), C30E_CCTV_OK,
                 "model-free recorder initialized");
        uint32_t producer_id = UINT32_MAX;
        CHECK_EQ(c30e_cctv_producer_register(&producer_id), C30E_CCTV_OK,
                 "model-free producer registered");
        CHECK_EQ(c30e_cctv_collector_bind(), C30E_CCTV_OK,
                 "model-free collector bound");
        for (uint32_t i = 0; i < n; i++) {
            c30e_cctv_event *event = c30e_cctv_reserve_event(
                producer_id, C30E_EV_TASK);
            CHECK(event != NULL, "model-free event reserved");
            event->task.hdr.event_size = (uint32_t)sizeof(c30e_cctv_task_event);
            event->task.hdr.task_id = (uint64_t)i + 1u;
            event->task.task_state = C30E_TASK_COMPLETED;
            CHECK_EQ(c30e_cctv_commit_event(producer_id, event), C30E_CCTV_OK,
                     "model-free event committed");
        }
        struct timespec start, end;
        CHECK_EQ(clock_gettime(CLOCK_MONOTONIC, &start), 0,
                 "collection-cost start clock");
        CHECK_EQ(c30e_cctv_collect(&sink), n,
                 "bounded actual recorder collection completed");
        CHECK_EQ(clock_gettime(CLOCK_MONOTONIC, &end), 0,
                 "collection-cost end clock");
        int64_t elapsed = (int64_t)(end.tv_sec - start.tv_sec) *
                          1000000000LL + (end.tv_nsec - start.tv_nsec);
        CHECK(elapsed >= 0, "monotonic collection duration is nonnegative");
        uint64_t elapsed_ns = (uint64_t)elapsed;
        uint64_t comparisons = (uint64_t)n * (n - 1u) / 2u;
        c30e_cctv_stats stats;
        memset(&stats, 0, sizeof(stats));
        c30e_cctv_get_stats(&stats);
        CHECK_EQ(sink.count, n, "all events reached the sink");
        CHECK_EQ(stats.committed, n, "all events were committed once");
        CHECK_EQ(stats.collected, n, "all events were counted collected once");
        CHECK_EQ(stats.pending, 0, "no pending events remain");
        fprintf(stderr,
                "  collect-cost N=%u comparisons_bound=%" PRIu64
                " elapsed_ns=%" PRIu64 " (actual recorder-to-sink transfer)\n",
                n, comparisons, elapsed_ns);
        CHECK_EQ(c30e_cctv_producer_retire(producer_id), C30E_CCTV_OK,
                 "model-free producer retired");
        CHECK_EQ(c30e_cctv_collector_unbind(), C30E_CCTV_OK,
                 "model-free collector unbound");
        CHECK_EQ(c30e_cctv_shutdown(), C30E_CCTV_OK,
                 "model-free recorder shut down");
        c30e_cctv_sink_free(&sink);
    }
    return 0;
}

/* Original t05: abandonment is a finalized degraded bundle, not lost state. */
typedef struct {
    c30e_cctv_capture *ctx;
    c30e_cctv_capture_status emit_status;
    c30e_cctv_capture_status destroy_status;
} wrong_thread_args;

static void *wrong_thread_calls(void *opaque) {
    wrong_thread_args *args = opaque;
    args->emit_status = c30e_cctv_capture_emit_task_state(
        args->ctx, C30E_TASK_COMPLETED);
    args->destroy_status = c30e_cctv_capture_context_destroy(&args->ctx);
    return NULL;
}

static int t05_abandonment(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 16);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    for (unsigned i = 0; i < 2; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
                 C30E_CCTV_CAPTURE_OK, "emit");
    c30e_cctv_stats before_wrong_thread, after_wrong_thread;
    memset(&before_wrong_thread, 0, sizeof(before_wrong_thread));
    memset(&after_wrong_thread, 0, sizeof(after_wrong_thread));
    c30e_cctv_get_stats(&before_wrong_thread);
    int collector_owned_before = c30e_cctv_collector_is_owner();
    wrong_thread_args wrong = {ctx, C30E_CCTV_CAPTURE_OK, C30E_CCTV_CAPTURE_OK};
    pthread_t thread;
    CHECK_EQ(pthread_create(&thread, NULL, wrong_thread_calls, &wrong), 0,
             "wrong-owner thread created");
    CHECK_EQ(pthread_join(thread, NULL), 0, "wrong-owner thread joined");
    CHECK_EQ(wrong.emit_status, C30E_CCTV_CAPTURE_WRONG_THREAD,
             "wrong thread cannot emit");
    CHECK_EQ(wrong.destroy_status, C30E_CCTV_CAPTURE_WRONG_THREAD,
             "wrong thread cannot release owned resources");
    CHECK(wrong.ctx == ctx, "wrong-thread handle is retained");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_ACTIVE,
             "wrong-thread calls leave state untouched");
    c30e_cctv_get_stats(&after_wrong_thread);
    CHECK_EQ(after_wrong_thread.attempted, before_wrong_thread.attempted,
             "wrong-thread call does not mutate recorder attempts");
    CHECK_EQ(after_wrong_thread.committed, before_wrong_thread.committed,
             "wrong-thread call does not mutate committed records");
    CHECK_EQ(after_wrong_thread.owner_violations,
             before_wrong_thread.owner_violations,
             "wrong-thread call does not touch recorder ownership counters");
    CHECK_EQ(after_wrong_thread.pending, before_wrong_thread.pending,
             "wrong-thread call does not disturb pending ring records");
    CHECK_EQ(c30e_cctv_collector_is_owner(), collector_owned_before,
             "wrong-thread call preserves collector ownership");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_DETAILED,
             "wrong-thread call cannot shut down the owned recorder");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, NULL),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "null evidence output rejected before state transition");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_ACTIVE,
             "null output leaves capture active");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_abandon(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "abandoned run drained and finalized");
    CHECK(ev != NULL && ev->abandoned && ev->final_snapshot_available,
          "abandonment and final snapshot both explicit");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_ABANDONED,
             "quality status marks abandonment");
    CHECK_EQ(ev->event_count, 2, "committed evidence retained");
    CHECK(verify_equations(&ev->final_stats) == 0, "accounting balances");
    c30e_cctv_capture_evidence_release(ev);
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_ABANDONED, "abandonment status persists");
    return 0;
}

static void qualified_profile(const c30e_cctv_evidence *ev,
                              c30e_v_profile *profile,
                              c30e_v_provenance *prov) {
    memset(profile, 0, sizeof(*profile));
    profile->version = C30E_V_PROFILE_VERSION;
    profile->schema_version = ev->manifest.schema_version;
    memcpy(profile->run_id, ev->manifest.run_id, 16);
    profile->supported_family_mask = 1u;
    profile->required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile->wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile->require_expectations = 1;
    profile->require_snapshot = 1;
    profile->expectations_complete = 1;
    profile->task_existence_family_mask = 1u;
    profile->parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile->task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile->parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile->dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile->supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile->validity_policy = C30E_V_VALIDITY_BASELINE;
    profile->accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile->footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;

    memset(prov, 0, sizeof(*prov));
    prov->version = C30E_V_PROVENANCE_VERSION;
    memcpy(prov->source_id, ev->capture_id, 16);
    memcpy(prov->run_id, ev->manifest.run_id, 16);
    prov->snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    prov->expectations_independent = 1;
    prov->order_guaranteed = 1;
    prov->no_wrap_certified = 1;
    prov->aggregate_count_trusted = 1;
    prov->task_existence_independent = 1;
    prov->relationship_expectations_independent = 1;
    prov->accounting_counters_trusted = 1;
    prov->accounting_scope_established = 1;
    prov->accounting_capture_coherent = 1;
    prov->accounting_no_counter_wrap = 1;
    prov->footage_scope_qualified = 1;
}

static int run_qualified_validation(const c30e_cctv_evidence *ev,
                                    size_t event_count,
                                    size_t expected_count,
                                    int accounting_trusted,
                                    c30e_v_report *report,
                                    c30e_v_finding *findings,
                                    size_t finding_capacity) {
    c30e_v_profile profile;
    c30e_v_provenance prov;
    qualified_profile(ev, &profile, &prov);
    if (!accounting_trusted) prov.accounting_scope_established = 0;
    c30e_v_event_view views[4];
    for (size_t i = 0; i < event_count; i++) {
        views[i].bytes = ev->events[i].raw;
        views[i].length = sizeof(ev->events[i]);
    }
    c30e_v_expected_event expected[4];
    for (size_t i = 0; i < expected_count; i++) {
        expected[i].producer_id = 0;
        expected[i].producer_sequence = (uint32_t)i;
        expected[i].task_id = 3;
        expected[i].check_task_id = 1;
    }
    c30e_v_input input;
    memset(&input, 0, sizeof(input));
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &ev->manifest;
    input.manifest_length = sizeof(ev->manifest);
    input.events = event_count ? views : NULL;
    input.event_count = event_count;
    input.stats = &ev->final_stats;
    input.stats_length = sizeof(ev->final_stats);
    input.stats_run_id = ev->manifest.run_id;
    input.stats_run_id_length = sizeof(ev->manifest.run_id);
    input.expected = expected;
    input.expected_count = expected_count;
    input.profile = &profile;
    input.profile_length = sizeof(profile);
    input.provenance = &prov;
    input.provenance_length = sizeof(prov);
    memset(report, 0, sizeof(*report));
    report->findings = findings;
    report->findings_capacity = finding_capacity;
    return c30e_v_validate(&input, report);
}

/* Original t06: keep the unqualified negative and add a real positive bundle. */
static int t06_validator_independence_and_missing_control(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 16);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "emit");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalized evidence");
    CHECK(ev && ev->final_snapshot_available, "self-contained bundle");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx), C30E_CCTV_CAPTURE_OK,
             "context can be destroyed before offline validation");
    ctx = NULL;

    c30e_v_finding findings[128];
    c30e_v_report report;
    CHECK_EQ(run_qualified_validation(ev, 1, 1, 0, &report, findings, 128),
             C30E_V_OK, "unqualified validator API call");
    CHECK(report.classification != C30E_V_COMPLETE_FOR_PROFILE,
          "balanced arithmetic without accounting authority is not qualified");
    int unqualified_accounting = 0;
    for (size_t i = 0; i < report.findings_written; i++)
        if (findings[i].kind == C30E_V_FK_CONSERVATION_UNQUALIFIED)
            unqualified_accounting = 1;
    CHECK(unqualified_accounting,
          "unqualified accounting has an explicit validator finding");
    for (unsigned i = 0; i < C30E_V_ACCOUNT_EQUATIONS; i++)
        CHECK_EQ(report.accounting[i].result, C30E_V_ACCOUNT_RESULT_UNQUALIFIED,
                 "all equation results remain unqualified");

    CHECK_EQ(run_qualified_validation(ev, 1, 1, 1, &report, findings, 128),
             C30E_V_OK, "qualified validator API call");
    if (report.classification != C30E_V_COMPLETE_FOR_PROFILE) {
        fprintf(stderr, "  qualified classification=%s, findings=%zu\n",
                c30e_v_classification_name(report.classification),
                report.findings_written);
        for (size_t i = 0; i < report.findings_written; i++)
            fprintf(stderr, "    %s severity=%u basis=%u detail=%" PRIu64 "\n",
                    c30e_v_finding_kind_name(findings[i].kind),
                    findings[i].severity, findings[i].basis, findings[i].detail);
    }
    CHECK_EQ(report.classification, C30E_V_COMPLETE_FOR_PROFILE,
             "independently expected actual evidence qualifies");
    CHECK_EQ(report.completeness_established, 1,
             "positive completeness established by independent declarations");
    CHECK_EQ(report.analysis_eligibility, C30E_V_ELIG_UNKNOWN,
             "critical-path eligibility remains UNKNOWN");

    CHECK_EQ(run_qualified_validation(ev, 0, 1, 1, &report, findings, 128),
             C30E_V_OK, "missing-evidence validator API call");
    CHECK(report.classification != C30E_V_COMPLETE_FOR_PROFILE,
          "removing the expected observation invalidates completeness");
    int missing = 0;
    for (size_t i = 0; i < report.findings_written; i++)
        if (findings[i].kind == C30E_V_FK_EXPECTED_MISSING) missing = 1;
    CHECK(missing, "missing observation has an actual validator finding");

    c30e_cctv_capture_evidence_release(ev);
    return 0;
}

/* Original t07: identity namespace is run-local and event-bound. */
static int t07_identity_uniqueness(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 8);
    c30e_cctv_capture_identity first, second;
    c30e_cctv_evidence *first_evidence = NULL;
    c30e_cctv_evidence *second_evidence = NULL;
    uint8_t first_run[16];
    for (unsigned n = 0; n < 2; n++) {
        c30e_cctv_capture *ctx = NULL;
        c30e_cctv_capture_context_init(&ctx, &cfg);
        CHECK(ctx != NULL, "context allocated");
        CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
        const c30e_cctv_capture_identity *id =
            c30e_cctv_capture_get_identity(ctx);
        CHECK(id != NULL, "identity available");
        if (n == 0) first = *id;
        else second = *id;
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
                 C30E_CCTV_CAPTURE_OK, "identity-bearing event");
        c30e_cctv_evidence **evidence_out =
            n == 0 ? &first_evidence : &second_evidence;
        CHECK_EQ(c30e_cctv_capture_finalize(ctx, evidence_out), C30E_CCTV_CAPTURE_OK,
                 "finalize");
        c30e_cctv_evidence *ev = *evidence_out;
        CHECK(memcmp(ev->events[0].hdr.request_id, id->request_id, 16) == 0,
              "event uses owned request identity");
        CHECK_EQ(ev->events[0].hdr.forward_id, id->forward_id,
                 "event uses owned forward identity");
        CHECK_EQ(ev->events[0].hdr.task_id, id->task_id,
                 "event uses owned task identity");
        if (n == 0) memcpy(first_run, ev->manifest.run_id, 16);
        else CHECK(memcmp(first_run, ev->manifest.run_id, 16) != 0,
                   "separate run IDs scope identical local counters");
        (void)c30e_cctv_capture_context_destroy(&ctx);
    }
    CHECK_EQ(first.request_sequence, 1, "request sequence starts at one per run");
    CHECK_EQ(first.forward_id, 2, "forward ID allocated by checked counter");
    CHECK_EQ(first.task_id, 3, "task ID allocated by checked counter");
    CHECK_EQ(second.request_sequence, first.request_sequence,
             "run-local sequence may repeat across distinct runs");
    CHECK_EQ(second.forward_id, first.forward_id,
             "forward ID uniqueness is scoped to the run");
    CHECK_EQ(second.task_id, first.task_id,
             "task ID uniqueness is scoped to the run");
    CHECK(memcmp(first.capture_id, second.capture_id, 16) != 0,
          "capture IDs independently generated");
    CHECK(memcmp(first.request_id, second.request_id, 16) != 0,
          "request IDs independently generated");
    CHECK(memcmp(first_evidence->manifest.run_id,
                 second_evidence->manifest.run_id, 16) != 0,
          "copied evidence remains bound to separate recorder runs");
    CHECK_EQ(first_evidence->event_count, 1,
             "first evidence survives its context destruction");
    CHECK_EQ(first_evidence->events[0].hdr.task_id, first.task_id,
             "first evidence survives the second recorder run");
    c30e_cctv_capture_evidence_release(first_evidence);
    c30e_cctv_capture_evidence_release(second_evidence);
    return 0;
}

/* Original t08: checked identifier exhaustion happens before recorder init. */
static int t08_identity_exhaustion(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 8);
    c30e_cctv_capture_test_force_identity_cursor(UINT64_MAX);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx),
             C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED,
             "exhaustion reported without wrapping");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "identity exhaustion did not initialize recorder");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_INVALID_STATE,
             "failed one-shot cannot restart");
    c30e_cctv_capture_test_reset();
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED,
             "exhaustion status remains visible");
    return 0;
}

/* Original t09: registration refusal is isolated and does not become emission loss. */
static int t09_registration_admission_failure(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 8);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_REGISTER);
    CHECK_EQ(c30e_cctv_capture_begin(ctx),
             C30E_CCTV_CAPTURE_REGISTER_FAILED,
             "fixture-injected registration refusal reported");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "owned partially initialized run was shut down");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx),
             C30E_CCTV_CAPTURE_REGISTER_FAILED,
             "registration failure remains distinct");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_INVALID_STATE,
             "failed attempt consumed");
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* Original t10: actual allocation faults plus every partial cleanup failure. */
static int t10_failure_matrix(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 8);
    for (unsigned allocation = 1; allocation <= 3; allocation++) {
        c30e_cctv_capture_test_reset();
        c30e_cctv_capture_test_fail_allocation(allocation);
        c30e_cctv_capture *staging = NULL;
        c30e_cctv_capture_context_init(&staging, &cfg);
        CHECK(staging == NULL, "each adapter staging allocation failure is surfaced");
        CHECK_EQ(c30e_cctv_capture_test_adapter_allocation_count(), allocation,
                 "allocation injector reached exact staging allocation");
        CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
                 "staging failure never initializes recorder");
    }
    c30e_cctv_capture_test_reset();

    for (unsigned allocation = 1; allocation <= 2; allocation++) {
        c30e_cctv_test_inject_alloc_failure(allocation);
        c30e_cctv_capture *ctx = NULL;
        c30e_cctv_capture_context_init(&ctx, &cfg);
        CHECK(ctx != NULL, "adapter staging is preallocated independently");
        CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_ALLOC_FAILED,
                 "real recorder allocation failure reported");
        CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
                 "failed recorder initialization leaves OFF");
        (void)c30e_cctv_capture_context_destroy(&ctx);
    }
    c30e_cctv_test_inject_alloc_failure(0);
    c30e_cctv_test_reset_hooks();

    c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_INIT);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated for simulated init fault");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_ALLOC_FAILED,
             "fixture-simulated init refusal handled");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "simulated init failure did not acquire recorder");
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);

    c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_BIND);
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated for bind fault");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_BIND_FAILED,
             "bind failure reported");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "producer retired and owned run shut down");
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);

    c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT);
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated for collect fault");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "event committed");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "collection failure is preserved in finalized degraded evidence");
    CHECK(ev->collection_failure && ev->final_snapshot_available,
          "collection failure is distinct from FINAL snapshot availability");
    CHECK_EQ(ev->final_stats.lost, 1,
             "uncaptured committed event explicitly discarded and counted");
    CHECK(verify_equations(&ev->final_stats) == 0, "accounting balances");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);

    const uint32_t cleanup_faults[] = {
        C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE,
        C30E_CCTV_CAPTURE_TEST_FAIL_DISCARD,
        C30E_CCTV_CAPTURE_TEST_FAIL_UNBIND,
        C30E_CCTV_CAPTURE_TEST_FAIL_SHUTDOWN
    };
    for (size_t i = 0; i < sizeof(cleanup_faults) / sizeof(cleanup_faults[0]); i++) {
        ctx = NULL;
        c30e_cctv_capture_context_init(&ctx, &cfg);
        CHECK(ctx != NULL, "context allocated for cleanup fault");
        CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "event committed");
        c30e_cctv_capture_test_fail_operations(cleanup_faults[i]);
        ev = NULL;
        CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
                 C30E_CCTV_CAPTURE_FINALIZE_FAILED,
                 "cleanup API failure blocks FINAL evidence");
        CHECK(ev == NULL, "failed cleanup cannot return FINAL bundle");
        CHECK_EQ(c30e_cctv_capture_get_state(ctx),
                 C30E_CCTV_CAPTURE_STATE_FAILED,
                 "cleanup failure is terminal for the capture attempt");
        c30e_cctv_capture_test_reset();
        c30e_cctv_capture_status destroy_status =
            c30e_cctv_capture_context_destroy(&ctx);
        CHECK(destroy_status == C30E_CCTV_CAPTURE_FINALIZE_FAILED ||
              c30e_cctv_get_tier() == C30E_CCTV_TIER_OFF,
              "bounded explicit cleanup attempt retains failure or releases run");
        CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
                 "owned recorder released without unbounded retry");
    }
    return 0;
}

/* Original t11: OFF is allocation-free and recorder-free. */
static int t11_runtime_off_disabled(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *first = NULL, *second = NULL;
    c30e_cctv_capture_context_init(&first, &cfg);
    c30e_cctv_capture_context_init(&second, &cfg);
    CHECK(first != NULL && second != NULL, "disabled handles available");
    CHECK_EQ(c30e_cctv_capture_test_adapter_allocation_count(), 0,
             "runtime-OFF path makes zero adapter allocations");
    CHECK(first == second, "disabled handle is shared static storage");
    CHECK_EQ(c30e_cctv_capture_get_state(first),
             C30E_CCTV_CAPTURE_STATE_DISABLED, "state disabled");
    CHECK_EQ(c30e_cctv_capture_begin(first), C30E_CCTV_CAPTURE_DISABLED,
             "begin disabled");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(first, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_DISABLED, "event disabled");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(first, &ev),
             C30E_CCTV_CAPTURE_DISABLED, "finalize disabled");
    CHECK(ev == NULL, "no evidence allocation");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "disabled path did not touch recorder");
    CHECK_EQ(c30e_cctv_capture_test_adapter_allocation_count(), 0,
             "disabled operations remain allocation-free");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&first),
             C30E_CCTV_CAPTURE_DISABLED, "shared context is immutable");
    CHECK(first == NULL, "disabled handle cleared");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&first),
             C30E_CCTV_CAPTURE_OK, "disabled handle repeat is a no-op");
    return 0;
}

/* CLEANUP_SHUTDOWN bit of the adapter's internal CLEANUP_* mask. */
#define R2_CLEANUP_SHUTDOWN_BIT (1u << 3)

/* R2 residual A-D: a failed retire/discard must not forfeit collector
 * ownership, must not provoke a refused shutdown, and must remain recoverable
 * through the bounded caller retry without clearing the historical failure. */
static int t12_cleanup_dependency_closure(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = NULL;
    c30e_cctv_stats before, after;
    uint32_t mask;

    /* A: multiple commits, collection failure, then retirement failure. */
    enabled_config(&cfg, 16);
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "A context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "A begin");
    for (unsigned i = 0; i < 3; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "A commit");
    memset(&before, 0, sizeof(before));
    c30e_cctv_get_stats(&before);
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT |
        C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
    ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "A finalize fails closed");
    CHECK(ev == NULL, "A returns no FINAL bundle");
    CHECK(c30e_cctv_collector_is_owner(),
          "A retains collector ownership with unresolved retire obligation");
    memset(&after, 0, sizeof(after));
    c30e_cctv_get_stats(&after);
    CHECK_EQ(after.pending, 3, "A keeps pending records visible");
    CHECK_EQ(after.outstanding, 0, "A has no open reservation");
    CHECK_EQ(after.shutdown_refusals, before.shutdown_refusals,
             "A does not attempt a refused shutdown");
    mask = c30e_cctv_capture_get_cleanup_error_mask(ctx);
    CHECK((mask & (1u << 0)) != 0, "A records the retire failure");
    CHECK((mask & R2_CLEANUP_SHUTDOWN_BIT) == 0,
          "A does not attempt downstream shutdown teardown");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_DETAILED,
             "A retains owned recorder");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "A status reports failure");
    c30e_cctv_capture_test_reset();
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED,
             "A historical failure is not silently cleared by retry");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "A bounded retry releases the recorder");
    CHECK(!c30e_cctv_collector_is_owner(), "A collector unbound on recovery");
    memset(&after, 0, sizeof(after));
    c30e_cctv_get_stats(&after);
    CHECK_EQ(after.pending, 0, "A pending records discarded on recovery");
    CHECK_EQ(after.outstanding, 0, "A no reservation on recovery");

    /* B: multiple commits, collection failure, then discard failure. */
    enabled_config(&cfg, 16);
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "B context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "B begin");
    for (unsigned i = 0; i < 3; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "B commit");
    memset(&before, 0, sizeof(before));
    c30e_cctv_get_stats(&before);
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT |
        C30E_CCTV_CAPTURE_TEST_FAIL_DISCARD);
    ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "B finalize fails closed");
    CHECK(ev == NULL, "B returns no FINAL bundle");
    CHECK(c30e_cctv_collector_is_owner(),
          "B retains collector ownership with unresolved discard obligation");
    memset(&after, 0, sizeof(after));
    c30e_cctv_get_stats(&after);
    CHECK_EQ(after.pending, 3, "B keeps pending records visible");
    CHECK_EQ(after.shutdown_refusals, before.shutdown_refusals,
             "B does not attempt a refused shutdown");
    mask = c30e_cctv_capture_get_cleanup_error_mask(ctx);
    CHECK((mask & (1u << 1)) != 0, "B records the discard failure");
    CHECK((mask & R2_CLEANUP_SHUTDOWN_BIT) == 0,
          "B does not attempt downstream shutdown teardown");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_DETAILED,
             "B retains owned recorder");
    c30e_cctv_capture_test_reset();
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "B failure not silently cleared");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "B bounded retry releases the recorder");
    memset(&after, 0, sizeof(after));
    c30e_cctv_get_stats(&after);
    CHECK_EQ(after.pending, 0, "B pending records discarded on recovery");

    /* C: fixture-only undersized sink leaves pending records; discard fails. */
    enabled_config(&cfg, 16);
    cfg.sink_capacity = 2;
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "C undersized-sink context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "C begin");
    for (unsigned i = 0; i < 6; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "C commit");
    memset(&before, 0, sizeof(before));
    c30e_cctv_get_stats(&before);
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_DISCARD);
    ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "C finalize fails closed");
    CHECK(ev == NULL, "C returns no FINAL bundle");
    CHECK(c30e_cctv_collector_is_owner(),
          "C retains collector ownership with undersized-sink pending records");
    memset(&after, 0, sizeof(after));
    c30e_cctv_get_stats(&after);
    CHECK_EQ(after.pending, 4, "C four records remain pending");
    CHECK_EQ(after.collected, 2, "C sink retained exactly two records");
    CHECK_EQ(after.shutdown_refusals, before.shutdown_refusals,
             "C does not attempt a refused shutdown");
    mask = c30e_cctv_capture_get_cleanup_error_mask(ctx);
    CHECK((mask & (1u << 1)) != 0, "C records the discard failure");
    CHECK((mask & R2_CLEANUP_SHUTDOWN_BIT) == 0,
          "C does not attempt downstream shutdown teardown");
    c30e_cctv_capture_test_reset();
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "C failure not silently cleared");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "C bounded retry releases the recorder");
    memset(&after, 0, sizeof(after));
    c30e_cctv_get_stats(&after);
    CHECK_EQ(after.pending, 0, "C pending records discarded on recovery");

    /* D: open reservation plus pending committed records plus retire failure. */
    enabled_config(&cfg, 16);
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "D context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "D begin");
    for (unsigned i = 0; i < 3; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "D commit");
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_EMISSION_LOSS, "D open reservation retained");
    c30e_cctv_capture_test_reset();
    memset(&before, 0, sizeof(before));
    c30e_cctv_get_stats(&before);
    CHECK_EQ(before.outstanding, 1, "D one open reservation");
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT |
        C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
    ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "D finalize fails closed");
    CHECK(ev == NULL, "D returns no FINAL bundle");
    CHECK(c30e_cctv_collector_is_owner(),
          "D retains collector ownership with reservation and retire failure");
    memset(&after, 0, sizeof(after));
    c30e_cctv_get_stats(&after);
    CHECK_EQ(after.pending, 3, "D three committed records remain pending");
    CHECK_EQ(after.outstanding, 1, "D reservation remains open");
    CHECK_EQ(after.shutdown_refusals, before.shutdown_refusals,
             "D does not attempt a refused shutdown");
    mask = c30e_cctv_capture_get_cleanup_error_mask(ctx);
    CHECK((mask & (1u << 0)) != 0, "D records the retire failure");
    CHECK((mask & R2_CLEANUP_SHUTDOWN_BIT) == 0,
          "D does not attempt downstream shutdown teardown");
    c30e_cctv_capture_test_reset();
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "D failure not silently cleared");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "D bounded retry releases the recorder");
    memset(&after, 0, sizeof(after));
    c30e_cctv_get_stats(&after);
    CHECK_EQ(after.pending, 0, "D pending records discarded on recovery");
    CHECK_EQ(after.outstanding, 0, "D reservation abandoned on recovery");
    return 0;
}

/* R2 B1-F04: unsupported emission is not silently OK, caller misuse is not
 * invented recorder loss, and the FINAL bundle binds to the actual run. */
static int t13_failure_path_evidence_consistency(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 16);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "consistency context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_run_manifest observed;
    memset(&observed, 0, sizeof(observed));
    CHECK_EQ(c30e_cctv_get_manifest(&observed), C30E_CCTV_OK,
             "active manifest observed before teardown");

    /* Out-of-enum values are rejected caller misuse: no recorder call, no
     * loss/refusal counter and no capture-quality degradation. */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, (c30e_task_state)0),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "zero task state rejected");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, (c30e_task_state)200),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "out-of-range task state rejected");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_OK,
             "caller misuse does not degrade public status");

    /* Defined recorder TASK states outside the allowlist are omitted expected
     * observations: degrade status/quality, invent no recorder loss counters. */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_GPU_COMPLETED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "GPU observation unsupported");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_GPU_DISCARDED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "GPU discard unsupported");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "unsupported expected observation degrades public status");

    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "one allowlisted event accepted");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "degraded capture finalizes");
    CHECK(ev != NULL && ev->final_snapshot_available,
          "FINAL snapshot available after successful shutdown");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_UNSUPPORTED,
             "evidence quality records omitted observation");
    CHECK_EQ(ev->emission_attempts, 1,
             "only the allowlisted event was attempted at the recorder");
    CHECK_EQ(ev->emission_refusals, 0, "no invented refusal counters");
    CHECK_EQ(ev->emission_loss, 0, "no invented emission-loss flag");
    CHECK_EQ(ev->cleanup_failed, 0, "cleanup succeeded");
    CHECK_EQ(ev->cleanup_error_mask, 0, "no cleanup failure recorded");
    CHECK_EQ(ev->final_stats.attempted, 1, "recorder attempted exactly once");
    CHECK_EQ(ev->final_stats.lost, 0, "recorder lost nothing");
    CHECK_EQ(ev->final_stats.registrations, 1, "one registered producer");
    CHECK(memcmp(ev->manifest.run_id, observed.run_id,
                 C30E_CCTV_RUN_ID_BYTES) == 0,
          "post-shutdown manifest retains the exact observed run binding");
    CHECK(memcmp(ev->snapshot_run_id, ev->manifest.run_id,
                 C30E_CCTV_RUN_ID_BYTES) == 0,
          "snapshot run id binds to the owned manifest");
    CHECK_EQ(ev->manifest.buffer_capacity_bytes, ev->recorder_allocated_bytes,
             "recorder allocation taken from the actual manifest");
    c30e_cctv_capture_evidence_release(ev);
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "degraded status persists");
    return 0;
}

static int t14_ownership_transfer(void) {
    c30e_cctv_capture *ctx = NULL;
    CHECK_EQ(c30e_cctv_capture_context_destroy(NULL),
             C30E_CCTV_CAPTURE_INVALID_STATE, "null handle argument");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx), C30E_CCTV_CAPTURE_OK,
             "null handle is idempotent");
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 16);
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "normal context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx), C30E_CCTV_CAPTURE_OK,
             "release");
    CHECK(ctx == NULL && ev && ev->final_snapshot_available,
          "released handle and retained evidence");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx), C30E_CCTV_CAPTURE_OK,
             "repeated release");
    c30e_cctv_capture_evidence_release(ev);

    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "degraded context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_GPU_COMPLETED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "degrade quality");
    ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize degraded");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "release with quality status");
    CHECK(ctx == NULL && ev && ev->quality_status == C30E_CCTV_CAPTURE_UNSUPPORTED,
          "quality and handle independent");
    c30e_cctv_capture_evidence_release(ev);

    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "transient context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "emit");
    c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT |
                                           C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
    ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "failed finalize");
    CHECK(ev == NULL, "no final evidence");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_FINALIZE_FAILED, "recovered with history");
    CHECK(ctx == NULL && c30e_cctv_get_tier() == C30E_CCTV_TIER_OFF,
          "failure status with released handle");

    /* The child intentionally retains its context and recorder after the
     * real two-attempt limit; process isolation prevents contamination. */
    pid_t child = fork();
    CHECK(child >= 0, "fork persistent control");
    if (child == 0) {
        c30e_cctv_capture *owned = NULL;
        c30e_cctv_capture_test_reset();
        c30e_cctv_capture_context_init(&owned, &cfg);
        if (!owned || c30e_cctv_capture_begin(owned) != C30E_CCTV_CAPTURE_OK ||
            c30e_cctv_capture_emit_task_state(owned, C30E_TASK_COMPLETED) !=
                C30E_CCTV_CAPTURE_OK) _exit(1);
        c30e_cctv_capture *original = owned;
        c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT |
                                               C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
        c30e_cctv_evidence *out = NULL;
        if (c30e_cctv_capture_finalize(owned, &out) != C30E_CCTV_CAPTURE_FINALIZE_FAILED || out)
            _exit(2);
        c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
        if (c30e_cctv_capture_context_destroy(&owned) != C30E_CCTV_CAPTURE_FINALIZE_FAILED ||
            owned != original || !c30e_cctv_collector_is_owner()) _exit(3);
        c30e_cctv_stats before = {0}, after = {0};
        c30e_cctv_get_stats(&before);
        c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
        if (c30e_cctv_capture_context_destroy(&owned) != C30E_CCTV_CAPTURE_FINALIZE_FAILED ||
            owned != original || !c30e_cctv_collector_is_owner()) _exit(4);
        c30e_cctv_get_stats(&after);
        if (before.pending != 1 || after.pending != before.pending ||
            after.shutdown_refusals != before.shutdown_refusals ||
            c30e_cctv_capture_test_pending_fail_operations() !=
                C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE ||
            c30e_cctv_get_tier() != C30E_CCTV_TIER_DETAILED) _exit(5);
        _exit(0);
    }
    int status = 0;
    CHECK_EQ(waitpid(child, &status, 0), child, "wait persistent control");
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0,
          "persistent failure retained through exhausted retry");
    return 0;
}

static int t15_typed_computational_envelopes(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "typed context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f1 = {0}, l1 = {0}, a1 = {0}, f2 = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 17, C30E_PHASE_PREFILL,
                                            &f1), C30E_CCTV_CAPTURE_OK,
             "batched prefill represented by one forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f1, C30E_CAPTURE_LAYER,
                                             0, &l1), C30E_CCTV_CAPTURE_OK,
             "layer nested under forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l1, C30E_CAPTURE_ATTENTION,
                                             0, &a1), C30E_CCTV_CAPTURE_OK,
             "operation nested under its layer");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a1), C30E_CCTV_CAPTURE_OK,
             "nested attention timed completion");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l1), C30E_CCTV_CAPTURE_OK,
             "layer timed completion");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f1), C30E_CCTV_CAPTURE_OK,
             "forward timed completion");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                            &f2), C30E_CCTV_CAPTURE_OK,
             "distinct decode forward identity");
    CHECK(f2.token != f1.token, "forward task identities differ");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, f2),
             C30E_CCTV_CAPTURE_OK, "cancellation closes without completion");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f2),
             C30E_CCTV_CAPTURE_INVALID_STATE, "repeated completion rejected");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalized typed evidence");
    CHECK(ev && ev->scope.selected_forward_count == 2 &&
          ev->scope.selected_forward_ids[0] != ev->scope.selected_forward_ids[1],
          "scope retains actual selected forwards");
    int completed = 0, cancelled = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_TASK) continue;
        if (ev->events[i].hdr.task_id == f1.token &&
            ev->events[i].task.task_state == C30E_TASK_BEGIN)
            CHECK_EQ(ev->events[i].task.work_rows, 17,
                     "forward records actual batched prefill row count");
        if (ev->events[i].task.task_state == C30E_TASK_COMPLETED) {
            completed++;
            if (ev->events[i].hdr.task_id == f1.token)
                CHECK(ev->events[i].task.elapsed_ns > 0,
                      "elapsed duration is measured once on completion");
        }
        if (ev->events[i].task.task_state == C30E_TASK_CANCELLED) cancelled++;
    }
    CHECK_EQ(completed, 3, "three normal envelopes complete");
    CHECK_EQ(cancelled, 1, "aborted forward is cancelled, not completed");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

static int t16_typed_scope_and_clock_failure(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_test_fail_clock(1);
    c30e_cctv_capture_handle f = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward remains observable without timing");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "clock failure does not change inference/capture lifecycle");
    c30e_cctv_capture_test_fail_clock(0);
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_VERIFY, &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "unsupported forward closes profile before that invocation");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "scope evidence finalized");
    CHECK(ev->scope.timing_unavailable && ev->scope.observation_failure,
          "clock failure remains explicit in bounded metadata");
    CHECK(ev->scope.scope_closed &&
          ev->scope.disposition == C30E_CAPTURE_SCOPE_UNSUPPORTED_FORWARD,
          "intentional unsupported-forward closure is distinguished");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

int main(void) {
    fprintf(stderr, "E2.3b1-R1 capture adapter fixtures (real recorder)\n");
    RUN_FIXTURE(t01_successful_lifecycle);
    RUN_FIXTURE(t02_foreign_recorder_ownership);
    RUN_FIXTURE(t03_emission_loss_and_commit_failure);
    RUN_FIXTURE(t04_sink_capacity_and_cost);
    RUN_FIXTURE(t05_abandonment);
    RUN_FIXTURE(t06_validator_independence_and_missing_control);
    RUN_FIXTURE(t07_identity_uniqueness);
    RUN_FIXTURE(t08_identity_exhaustion);
    RUN_FIXTURE(t09_registration_admission_failure);
    RUN_FIXTURE(t10_failure_matrix);
    RUN_FIXTURE(t11_runtime_off_disabled);
    RUN_FIXTURE(t12_cleanup_dependency_closure);
    RUN_FIXTURE(t13_failure_path_evidence_consistency);
    RUN_FIXTURE(t14_ownership_transfer);
    RUN_FIXTURE(t15_typed_computational_envelopes);
    RUN_FIXTURE(t16_typed_scope_and_clock_failure);
    fprintf(stderr, "\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
