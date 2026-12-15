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

/* ---- E2.3c1-A-R1 typed scenario helpers -------------------------------
 * Scenario plans are derived from the fixture's own hierarchy plan and from
 * handles/identities returned by the adapter API. They are never
 * reconstructed from emitted footage, so validator expectations remain
 * independent of the observation they qualify. */

#define SCEN_MAX_TASKS 243u
#define SCEN_MAX_EMISSIONS 810u

typedef struct {
    uint64_t task_id;       /* envelope task identity (handle token) */
    uint64_t parent;        /* parent task identity; 0 = root */
    uint32_t forward_index; /* 1-based admitted forward */
    uint32_t layer;         /* 0 for forward envelopes */
    uint8_t kind;           /* c30e_cctv_capture_kind */
} scen_task;

typedef struct {
    scen_task tasks[SCEN_MAX_TASKS];
    size_t task_count;
    uint64_t emission_task[SCEN_MAX_EMISSIONS];
    uint8_t emission_state[SCEN_MAX_EMISSIONS];
    size_t emission_count;
    uint64_t identity_task_id;
    uint32_t forwards_started;
    uint32_t forward_rows[2];
    uint8_t forward_phase[2];
} scen_plan;

/* Array capacities exceed every scenario this file drives (maximum 805
 * emissions); no scenario can overflow them. */
static void scen_reset(scen_plan *p) { memset(p, 0, sizeof(*p)); }

static void scen_record(scen_plan *p, uint64_t task_id, uint8_t state) {
    p->emission_task[p->emission_count] = task_id;
    p->emission_state[p->emission_count] = state;
    p->emission_count++;
}

/* Drive one full supported forward: 1 forward + 40 layers + 80 operation
 * envelopes (10 attention, 30 DeltaNet, 40 whole-MoE) = 121 tasks, 363
 * events. Records the independently planned emission order. */
static int scen_full_forward(c30e_cctv_capture *ctx, scen_plan *p,
                             uint32_t rows, c30e_phase phase,
                             c30e_cctv_capture_handle *fwd_out) {
    c30e_cctv_capture_handle f = {0};
    if (c30e_cctv_capture_forward_begin(ctx, rows, phase, &f) !=
        C30E_CCTV_CAPTURE_OK)
        return -1;
    uint32_t fi = ++p->forwards_started;
    p->forward_rows[fi - 1] = rows;
    p->forward_phase[fi - 1] = (uint8_t)phase;
    p->tasks[p->task_count++] = (scen_task){
        .task_id = f.token, .parent = p->identity_task_id,
        .forward_index = fi, .layer = 0, .kind = C30E_CAPTURE_FORWARD};
    scen_record(p, f.token, C30E_TASK_BEGIN);
    for (uint32_t layer = 0; layer < 40; layer++) {
        c30e_cctv_capture_handle l = {0};
        if (c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                             layer, &l) !=
            C30E_CCTV_CAPTURE_OK)
            return -2;
        p->tasks[p->task_count++] = (scen_task){
            .task_id = l.token, .parent = f.token,
            .forward_index = fi, .layer = layer, .kind = C30E_CAPTURE_LAYER};
        scen_record(p, l.token, C30E_TASK_BEGIN);
        c30e_cctv_capture_kind op =
            layer < 10 ? C30E_CAPTURE_ATTENTION : C30E_CAPTURE_DELTANET;
        c30e_cctv_capture_handle o = {0};
        if (c30e_cctv_capture_envelope_begin(ctx, l, op, layer, &o) !=
            C30E_CCTV_CAPTURE_OK)
            return -3;
        p->tasks[p->task_count++] = (scen_task){
            .task_id = o.token, .parent = l.token,
            .forward_index = fi, .layer = layer, .kind = op};
        scen_record(p, o.token, C30E_TASK_BEGIN);
        if (c30e_cctv_capture_envelope_end(ctx, o) !=
            C30E_CCTV_CAPTURE_OK)
            return -4;
        scen_record(p, o.token, C30E_TASK_END);
        scen_record(p, o.token, C30E_TASK_COMPLETED);
        c30e_cctv_capture_handle m = {0};
        if (c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                             layer, &m) !=
            C30E_CCTV_CAPTURE_OK)
            return -5;
        p->tasks[p->task_count++] = (scen_task){
            .task_id = m.token, .parent = l.token,
            .forward_index = fi, .layer = layer, .kind = C30E_CAPTURE_MOE};
        scen_record(p, m.token, C30E_TASK_BEGIN);
        if (c30e_cctv_capture_envelope_end(ctx, m) !=
            C30E_CCTV_CAPTURE_OK)
            return -6;
        scen_record(p, m.token, C30E_TASK_END);
        scen_record(p, m.token, C30E_TASK_COMPLETED);
        if (c30e_cctv_capture_envelope_end(ctx, l) !=
            C30E_CCTV_CAPTURE_OK)
            return -7;
        scen_record(p, l.token, C30E_TASK_END);
        scen_record(p, l.token, C30E_TASK_COMPLETED);
    }
    if (c30e_cctv_capture_envelope_end(ctx, f) !=
        C30E_CCTV_CAPTURE_OK)
        return -8;
    scen_record(p, f.token, C30E_TASK_END);
    scen_record(p, f.token, C30E_TASK_COMPLETED);
    *fwd_out = f;
    return 0;
}

static int scen_lifecycle_open(c30e_cctv_capture *ctx, scen_plan *p) {
    static const c30e_task_state states[2] = {
        C30E_TASK_CREATED, C30E_TASK_BEGIN};
    for (int i = 0; i < 2; i++) {
        if (c30e_cctv_capture_emit_task_state(ctx, states[i]) !=
            C30E_CCTV_CAPTURE_OK)
            return -1;
        scen_record(p, p->identity_task_id, states[i]);
    }
    return 0;
}

static int scen_lifecycle_terminal(c30e_cctv_capture *ctx, scen_plan *p) {
    if (c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED) !=
        C30E_CCTV_CAPTURE_OK)
        return -1;
    scen_record(p, p->identity_task_id, C30E_TASK_COMPLETED);
    return 0;
}

static void task_state_census(const c30e_cctv_evidence *ev, uint64_t task_id,
                              int *begins, int *ends, int *completes,
                              int *cancels) {
    *begins = *ends = *completes = *cancels = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.task_id != task_id) continue;
        switch (ev->events[i].task.task_state) {
        case C30E_TASK_BEGIN: (*begins)++; break;
        case C30E_TASK_END: (*ends)++; break;
        case C30E_TASK_COMPLETED: (*completes)++; break;
        case C30E_TASK_CANCELLED: (*cancels)++; break;
        default: break;
        }
    }
}

static const char *const scen_allowed_symbols[5] = {
    "forward", "layer", "attention", "deltanet", "moe"};

static int scen_symbol_allowed(const char *symbol) {
    for (int i = 0; i < 5; i++)
        if (strcmp(symbol, scen_allowed_symbols[i]) == 0) return 1;
    return 0;
}

/* E2.3c1-A-R1 t17: maximum supported two-forward task hierarchy. The full
 * 121-task x 2-forward computational plan (726 events) plus three request
 * lifecycle events must complete with zero loss, correct containment and
 * honest terminal records. */
static int t17_max_two_forward_hierarchy(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "typed context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    const c30e_cctv_capture_identity *id =
        c30e_cctv_capture_get_identity(ctx);
    CHECK(id != NULL, "identity available");
    static scen_plan plan;
    scen_reset(&plan);
    plan.identity_task_id = id->task_id;
    CHECK(scen_lifecycle_open(ctx, &plan) == 0, "lifecycle open");
    c30e_cctv_capture_handle f1 = {0}, f2 = {0};
    CHECK(scen_full_forward(ctx, &plan, 17, C30E_PHASE_PREFILL, &f1) == 0,
          "first full forward");
    CHECK(scen_full_forward(ctx, &plan, 1, C30E_PHASE_DECODE, &f2) == 0,
          "second full forward");
    CHECK(scen_lifecycle_terminal(ctx, &plan) == 0, "lifecycle terminal");
    CHECK_EQ(plan.emission_count, 729, "planned emission count");
    CHECK_EQ(plan.task_count, 242, "planned task count");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK(ev != NULL && ev->final_snapshot_available, "self-contained bundle");
    CHECK_EQ(ev->event_count, 729, "729 events drained");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    CHECK_EQ(ev->emission_loss, 0, "no emission loss");
    CHECK_EQ(ev->sink_overflow, 0, "no sink overflow");
    CHECK_EQ(ev->collection_failure, 0, "no collection failure");
    CHECK_EQ(ev->cleanup_error_mask, 0, "no cleanup failure");
    /* Per-index audit: footage equals the independently planned scenario. */
    for (size_t i = 0; i < ev->event_count; i++) {
        CHECK_EQ(ev->events[i].hdr.producer_sequence, i,
                 "drain order equals planned emission order");
        CHECK_EQ(ev->events[i].hdr.task_id, plan.emission_task[i],
                 "event task identity matches scenario plan");
        CHECK_EQ(ev->events[i].task.task_state, plan.emission_state[i],
                 "event state matches scenario plan");
        CHECK_EQ(ev->events[i].hdr.event_family, C30E_EV_TASK,
                 "TASK family only");
        CHECK_EQ(ev->events[i].hdr.event_size,
                 (uint32_t)sizeof(c30e_cctv_task_event), "record size");
        CHECK_EQ(ev->events[i].hdr.producer_id, 0, "recorder-owned producer");
        CHECK(memcmp(ev->events[i].hdr.run_id, ev->manifest.run_id, 16) == 0,
              "every event binds the owned run");
        CHECK(memcmp(ev->events[i].hdr.request_id, id->request_id, 16) == 0,
              "every event binds the owned request identity");
    }
    /* Per-task containment, phase, rows, labels and terminal audit. */
    uint64_t forward2_id = 0;
    int forward2_seen = 0;
    for (size_t t = 0; t < plan.task_count; t++) {
        const scen_task *task = &plan.tasks[t];
        int begins = 0, ends = 0, completes = 0, cancels = 0;
        task_state_census(ev, task->task_id, &begins, &ends, &completes,
                          &cancels);
        CHECK_EQ(begins, 1, "each task begins exactly once");
        CHECK_EQ(ends, 1, "each task ends exactly once");
        CHECK_EQ(completes, 1, "each task completes exactly once");
        CHECK_EQ(cancels, 0, "no cancellation in the clean hierarchy");
        for (size_t i = 0; i < ev->event_count; i++) {
            if (ev->events[i].hdr.task_id != task->task_id) continue;
            CHECK_EQ(ev->events[i].hdr.parent_task_id, task->parent,
                     "parent containment matches the scenario tree");
            CHECK_EQ(ev->events[i].hdr.layer, task->layer,
                     "layer field matches the scenario");
            CHECK_EQ(ev->events[i].hdr.phase,
                     plan.forward_phase[task->forward_index - 1],
                     "phase matches the admitted forward");
            CHECK_EQ(ev->events[i].task.work_rows,
                     plan.forward_rows[task->forward_index - 1],
                     "actual row count copied to every envelope record");
            CHECK(scen_symbol_allowed(
                      (const char *)ev->events[i].task.source_symbol),
                  "only allowlisted operation labels exist");
            if (task->kind == C30E_CAPTURE_FORWARD)
                CHECK_EQ(strcmp(
                             (const char *)ev->events[i].task.source_symbol,
                             "forward"), 0, "forward label");
            if (task->forward_index == 1)
                CHECK_EQ(ev->events[i].hdr.forward_id, id->forward_id,
                         "first forward carries the owned forward identity");
            else {
                if (!forward2_seen) {
                    forward2_id = ev->events[i].hdr.forward_id;
                    forward2_seen = 1;
                    CHECK(forward2_id != id->forward_id,
                          "second forward identity differs");
                }
                CHECK_EQ(ev->events[i].hdr.forward_id, forward2_id,
                         "second forward identity is consistent");
            }
            if (ev->events[i].task.task_state == C30E_TASK_END)
                CHECK_EQ(ev->events[i].task.elapsed_ns, 0,
                         "elapsed is assigned only at completion");
            if (ev->events[i].task.task_state == C30E_TASK_COMPLETED) {
                CHECK(ev->events[i].task.elapsed_ns <
                          60ULL * 1000000000ULL,
                      "elapsed durations are bounded");
                if (task->kind == C30E_CAPTURE_FORWARD)
                    CHECK(ev->events[i].task.elapsed_ns > 0,
                          "forward completion spans real work");
            }
        }
    }
    /* Lifecycle records: request identity, no computational label. */
    int lifecycle_begins = 0, lifecycle_completes = 0, lifecycle_created = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.task_id != id->task_id) continue;
        CHECK_EQ(ev->events[i].task.source_symbol[0], 0,
                 "lifecycle records carry no computational label");
        CHECK_EQ(ev->events[i].hdr.parent_task_id, 0,
                 "lifecycle task is a zero-parent root");
        switch (ev->events[i].task.task_state) {
        case C30E_TASK_CREATED: lifecycle_created++; break;
        case C30E_TASK_BEGIN: lifecycle_begins++; break;
        case C30E_TASK_COMPLETED: lifecycle_completes++; break;
        default: break;
        }
    }
    CHECK_EQ(lifecycle_created, 1, "one admission record");
    CHECK_EQ(lifecycle_begins, 1, "one lifecycle begin");
    CHECK_EQ(lifecycle_completes, 1, "one lifecycle terminal");
    /* Scope and accounting. */
    CHECK_EQ(ev->scope.version, 1, "scope version");
    CHECK_EQ(ev->scope.declared_profile, 1, "declared profile");
    CHECK_EQ(ev->scope.declared_forward_limit, 2, "declared forward limit");
    CHECK_EQ(ev->scope.selected_forward_count, 2, "two selected forwards");
    CHECK(ev->scope.selected_forward_ids[0] !=
              ev->scope.selected_forward_ids[1],
          "selected forward identities differ");
    CHECK_EQ(ev->scope.scope_opened, 1, "scope opened");
    CHECK_EQ(ev->scope.scope_closed, 1, "scope closed at finalize");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "clean closure");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "no unexpected loss");
    CHECK_EQ(ev->scope.observation_failure, 0, "no observation failure");
    CHECK_EQ(ev->scope.timing_unavailable, 0, "timing available");
    CHECK_EQ(ev->scope.intentional_exclusions,
             C30E_CAPTURE_EXCLUDE_VERIFY | C30E_CAPTURE_EXCLUDE_SPECULATIVE |
             C30E_CAPTURE_EXCLUDE_ROLLBACK | C30E_CAPTURE_EXCLUDE_ACCELERATED |
             C30E_CAPTURE_EXCLUDE_UNSUPPORTED_TOPOLOGY,
             "intentional exclusions intact");
    CHECK_EQ(ev->final_stats.attempted, 729, "attempted accounting");
    CHECK_EQ(ev->final_stats.committed, 729, "committed accounting");
    CHECK_EQ(ev->final_stats.collected, 729, "collected accounting");
    CHECK_EQ(ev->final_stats.lost, 0, "no records lost");
    CHECK_EQ(ev->final_stats.registrations, 1, "one adapter producer");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx), C30E_CCTV_CAPTURE_OK,
             "clean destroy");
    return 0;
}

/* E2.3c1-A-R1 t18: identity exhaustion during nested constructor execution.
 * The run-local cursor is exhausted after the first forward; every later
 * nested constructor fails closed without stranding open envelopes or
 * fabricating completions. */
static int t18_nested_identity_exhaustion(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 64);
    /* Scenario A: the open forward completes cleanly after the refusal. */
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward begin");
    CHECK(f.token != 0, "forward handle is a real task identity");
    /* Exhaust the run-local cursor mid-hierarchy. */
    c30e_cctv_capture_test_force_context_identity_cursor(ctx, 0);
    c30e_cctv_capture_handle l = {0};
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              0, &l),
             C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED,
             "nested constructor fails closed on exhaustion");
    CHECK_EQ(l.token, 0, "no handle value is fabricated");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "the open forward remains operable after the refusal");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->event_count, 3, "only the forward's three records exist");
    int begins = 0, ends = 0, completes = 0, cancels = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        switch (ev->events[i].task.task_state) {
        case C30E_TASK_BEGIN: begins++; break;
        case C30E_TASK_END: ends++; break;
        case C30E_TASK_COMPLETED: completes++; break;
        case C30E_TASK_CANCELLED: cancels++; break;
        default: break;
        }
    }
    CHECK_EQ(begins, 1, "one BEGIN");
    CHECK_EQ(ends, 1, "one END");
    CHECK_EQ(completes, 1, "one COMPLETED");
    CHECK_EQ(cancels, 0, "no cancellation fabricated");
    CHECK_EQ(ev->events[0].hdr.task_id, f.token, "records bind the forward");
    CHECK_EQ(ev->scope.observation_failure, 1,
             "nested exhaustion is an explicit observation failure");
    CHECK_EQ(ev->scope.unexpected_loss, 0,
             "a refused constructor is not recorder-side loss");
    CHECK_EQ(ev->emission_loss, 0, "no recorder emission loss");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "structural closure after the failed attempt");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario B: finalize unwinds the open forward as cancelled. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "second context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward begin");
    c30e_cctv_capture_test_force_context_identity_cursor(ctx, 0);
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              0, &l),
             C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED, "nested refusal");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize unwinds the open forward");
    CHECK_EQ(ev->event_count, 2, "BEGIN plus terminal cancellation");
    CHECK_EQ(ev->events[0].task.task_state, C30E_TASK_BEGIN, "BEGIN first");
    CHECK_EQ(ev->events[1].task.task_state, C30E_TASK_CANCELLED,
             "open forward is cancelled, never completed");
    CHECK_EQ(ev->scope.observation_failure, 1, "failure stays explicit");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "no loss invented");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx), C30E_CCTV_CAPTURE_OK,
             "destroy after exhaustion");
    return 0;
}

/* E2.3c1-A-R1 t19: illegal nesting, mismatched handles and duplicate
 * envelopes are rejected without emitting records or corrupting state. */
static int t19_illegal_nesting_and_handles(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 64);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    c30e_cctv_capture_handle none = {0};
    /* Invalid phases are rejected before any state change. */
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, (c30e_phase)0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "phase zero rejected");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, (c30e_phase)5, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "phase beyond enum rejected");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f = {0}, l0 = {0}, a0 = {0}, m0 = {0},
                        l1 = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 5, C30E_PHASE_PREFILL, &f),
             C30E_CCTV_CAPTURE_OK, "forward begin");
    /* Forward cannot be re-entered as a nested kind. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f,
                                              (c30e_cctv_capture_kind)0,
                                              0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "kind zero rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f,
                                              (c30e_cctv_capture_kind)99,
                                              0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "kind beyond enum rejected");
    /* Operations cannot skip their layer. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_ATTENTION,
                                              0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "attention under forward rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              40, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "layer beyond topology rejected");
    /* A forward cannot begin while an envelope is open. */
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &none),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "forward rejected while an envelope is open");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              0, &l0),
             C30E_CCTV_CAPTURE_OK, "layer 0 begin");
    /* Layers cannot nest under layers. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_LAYER,
                                              1, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "layer under layer rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_ATTENTION,
                                              0, &a0),
             C30E_CCTV_CAPTURE_OK, "attention begin");
    /* Mismatched parent handle: the open operation is the innermost frame. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_MOE,
                                              0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "non-innermost parent rejected");
    /* Operations cannot parent envelopes. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, a0, C30E_CAPTURE_MOE,
                                              0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "operation parent rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a0), C30E_CCTV_CAPTURE_OK,
             "attention completes");
    /* Duplicate operation on the same layer is rejected. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_ATTENTION,
                                              0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "duplicate attention rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_DELTANET,
                                              0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "duplicate operation slot rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_MOE,
                                              0, &m0),
             C30E_CCTV_CAPTURE_OK, "moe begin");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, m0), C30E_CCTV_CAPTURE_OK,
             "moe completes");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_MOE,
                                              0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "duplicate moe rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l0), C30E_CCTV_CAPTURE_OK,
             "layer 0 completes");
    /* A duplicate layer is rejected. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              0, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "duplicate layer rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              1, &l1),
             C30E_CCTV_CAPTURE_OK, "layer 1 begin");
    /* Non-innermost completion and zero handles are rejected. */
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l0),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "non-innermost completion rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero handle completion rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero handle abort rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l1), C30E_CCTV_CAPTURE_OK,
             "layer 1 completes");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "forward completes");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    /* Exactly the five admitted tasks emitted; every rejection was silent. */
    CHECK_EQ(ev->event_count, 15, "only admitted envelopes emitted");
    int begins = 0, ends = 0, completes = 0, cancels = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        switch (ev->events[i].task.task_state) {
        case C30E_TASK_BEGIN: begins++; break;
        case C30E_TASK_END: ends++; break;
        case C30E_TASK_COMPLETED: completes++; break;
        case C30E_TASK_CANCELLED: cancels++; break;
        default: break;
        }
    }
    CHECK_EQ(begins, 5, "five BEGINs");
    CHECK_EQ(ends, 5, "five ENDs");
    CHECK_EQ(completes, 5, "five COMPLETEDs");
    CHECK_EQ(cancels, 0, "no cancellations");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "no unexpected loss");
    CHECK_EQ(ev->scope.observation_failure, 0, "no observation failure");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "clean closure after rejections");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* E2.3c1-A-R1 t20: repeated completion and completion after cancellation are
 * rejected; a cancelled task never gains a completion record. */
static int t20_repeated_and_post_cancel_completion(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 64);
    c30e_cctv_capture_test_reset();
    /* Scenario A: repeated completion, then cancellation of the forward. */
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f = {0}, l = {0}, a = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              3, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              3, &a),
             C30E_CCTV_CAPTURE_OK, "attention");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a), C30E_CCTV_CAPTURE_OK,
             "complete attention");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a),
             C30E_CCTV_CAPTURE_INVALID_STATE, "repeated completion rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, a),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "abort after completion rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "complete layer");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, f),
             C30E_CCTV_CAPTURE_OK, "cancel the open forward");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "completion after cancellation rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, f),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "repeated cancellation rejected");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->event_count, 8, "eight records total");
    int begins = 0, ends = 0, completes = 0, cancels = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        switch (ev->events[i].task.task_state) {
        case C30E_TASK_BEGIN: begins++; break;
        case C30E_TASK_END: ends++; break;
        case C30E_TASK_COMPLETED: completes++; break;
        case C30E_TASK_CANCELLED: cancels++; break;
        default: break;
        }
    }
    CHECK_EQ(begins, 3, "three BEGINs");
    CHECK_EQ(ends, 2, "two ENDs (completed tasks only)");
    CHECK_EQ(completes, 2, "two COMPLETEDs (never the cancelled forward)");
    CHECK_EQ(cancels, 1, "one CANCELLED terminal");
    int fb = 0, fe = 0, fc = 0, fk = 0;
    task_state_census(ev, f.token, &fb, &fe, &fc, &fk);
    CHECK_EQ(fb, 1, "forward began");
    CHECK_EQ(fe, 0, "cancelled forward has no END");
    CHECK_EQ(fc, 0, "cancelled forward has no COMPLETED");
    CHECK_EQ(fk, 1, "cancelled forward has exactly one CANCELLED");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario B: cancellation at the operation, ancestors still complete. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "second context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              4, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              4, &a),
             C30E_CCTV_CAPTURE_OK, "attention");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, a),
             C30E_CCTV_CAPTURE_OK, "cancel the operation");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "completion after operation cancellation rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, a),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "repeated operation cancellation rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer completes after child cancellation");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "forward completes");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    task_state_census(ev, a.token, &begins, &ends, &completes, &cancels);
    CHECK_EQ(begins, 1, "operation began");
    CHECK_EQ(ends, 0, "cancelled operation has no END");
    CHECK_EQ(completes, 0, "cancelled operation has no COMPLETED");
    CHECK_EQ(cancels, 1, "cancelled operation terminal");
    task_state_census(ev, l.token, &begins, &ends, &completes, &cancels);
    CHECK_EQ(completes, 1, "layer completed");
    CHECK_EQ(cancels, 0, "layer not cancelled");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* E2.3c1-A-R1 t21: unsupported execution profiles close the window before
 * the offending invocation; unsupported topology kinds are refused per
 * envelope without closing the window. */
static int t21_unsupported_topology_and_profile(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 64);
    struct {
        uint32_t rows;
        c30e_phase phase;
    } bad[] = {
        {2, C30E_PHASE_VERIFY},       /* verify is excluded */
        {2, C30E_PHASE_MAINTENANCE},  /* maintenance is excluded */
        {0, C30E_PHASE_DECODE},       /* empty batch */
        {2, C30E_PHASE_DECODE},       /* decode must be one row */
        {0, C30E_PHASE_PREFILL},      /* empty prefill batch */
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        c30e_cctv_capture_test_reset();
        c30e_cctv_capture *ctx = NULL;
        c30e_cctv_capture_context_init(&ctx, &cfg);
        CHECK(ctx != NULL, "context allocated");
        CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
        c30e_cctv_capture_handle h = {0};
        CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, bad[i].rows,
                                                 bad[i].phase, &h),
                 C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "unsupported profile refused before observation");
        CHECK_EQ(h.token, 0, "no handle fabricated");
        /* The closed window admits no further forward. */
        CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                                 &h),
                 C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "closed window rejects later forwards");
        c30e_cctv_evidence *ev = NULL;
        CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
                 C30E_CCTV_CAPTURE_OK, "finalize");
        CHECK_EQ(ev->event_count, 0, "unsupported invocation emitted nothing");
        CHECK_EQ(ev->scope.scope_opened, 0, "window never opened");
        CHECK_EQ(ev->scope.scope_closed, 1, "window closed");
        CHECK_EQ(ev->scope.disposition,
                 C30E_CAPTURE_SCOPE_UNSUPPORTED_FORWARD,
                 "closure reason preserved");
        CHECK_EQ(ev->scope.unexpected_loss, 0,
                 "intentional closure is not unexpected loss");
        CHECK_EQ(ev->scope.observation_failure, 0,
                 "intentional closure is not an observation failure");
        CHECK_EQ(ev->scope.selected_forward_count, 0, "no forward selected");
        CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
                 "intentional exclusion does not degrade quality");
        c30e_cctv_capture_evidence_release(ev);
        (void)c30e_cctv_capture_context_destroy(&ctx);
    }
    /* Topology refusals keep the window open for legal observations. */
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "topology context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f = {0}, l = {0}, bad_op = {0}, m = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 4, C30E_PHASE_PREFILL, &f),
             C30E_CCTV_CAPTURE_OK, "forward begin");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              10, &l),
             C30E_CCTV_CAPTURE_OK, "layer 10 begin");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              10, &bad_op),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "attention refused outside attention layers");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer 10 completes without its refused operation");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              5, &l),
             C30E_CCTV_CAPTURE_OK, "layer 5 begin");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_DELTANET,
                                              5, &bad_op),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "DeltaNet refused below DeltaNet layers");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              5, &m),
             C30E_CCTV_CAPTURE_OK,
             "window remains open after topology refusals");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, m), C30E_CCTV_CAPTURE_OK,
             "moe completes");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              5, &bad_op),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "duplicate moe refused");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer 5 completes");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "forward completes");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->event_count, 12, "refused envelopes emitted nothing");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "clean structural closure");
    CHECK_EQ(ev->scope.selected_forward_count, 1, "one forward observed");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "no unexpected loss");
    CHECK_EQ(ev->scope.observation_failure, 0,
             "topology refusals are not observation failures");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* E2.3c1-A-R1 t22: the third forward is excluded; the detailed window closes
 * before it and the profile-limit disposition is recorded exactly once. */
static int t22_third_forward_exclusion(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f1 = {0}, f2 = {0}, f3 = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 8, C30E_PHASE_PREFILL, &f1),
             C30E_CCTV_CAPTURE_OK, "first forward");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f1), C30E_CCTV_CAPTURE_OK,
             "first forward completes");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f2),
             C30E_CCTV_CAPTURE_OK, "second forward");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f2), C30E_CCTV_CAPTURE_OK,
             "second forward completes");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f3),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "third forward excluded");
    CHECK_EQ(f3.token, 0, "no third-forward handle fabricated");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f3),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "window stays closed");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->event_count, 6, "only the two admitted forwards emitted");
    CHECK_EQ(ev->scope.selected_forward_count, 2, "two forwards selected");
    CHECK(ev->scope.selected_forward_ids[0] !=
              ev->scope.selected_forward_ids[1],
          "selected forward identities differ");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_PROFILE_LIMIT,
             "profile-limit disposition recorded");
    CHECK_EQ(ev->scope.scope_closed, 1, "window closed");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "exclusion is not unexpected loss");
    CHECK_EQ(ev->scope.observation_failure, 0, "exclusion is not a failure");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    int begins = 0, ends = 0, completes = 0, cancels = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        switch (ev->events[i].task.task_state) {
        case C30E_TASK_BEGIN: begins++; break;
        case C30E_TASK_END: ends++; break;
        case C30E_TASK_COMPLETED: completes++; break;
        case C30E_TASK_CANCELLED: cancels++; break;
        default: break;
        }
    }
    CHECK_EQ(begins, 2, "two BEGINs");
    CHECK_EQ(ends, 2, "two ENDs");
    CHECK_EQ(completes, 2, "two COMPLETEDs");
    CHECK_EQ(cancels, 0, "no cancellations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* E2.3c1-A-R1 t23: exact lifecycle and terminal-capacity reservation. The
 * computational constructors are hard-bounded to 726 events and cannot
 * consume the three lifecycle or the 76 reserved C30d slots; the full
 * 805-event planned allocation fits the 1,023-event usable ring with the
 * 218-event margin intact. The 76 reserved stand-ins are fixture-only
 * records: the adapter emits no C30d observation and none is claimed here. */
static int t23_capacity_reservation_plan(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    static scen_plan plan;
    scen_reset(&plan);
    plan.identity_task_id = c30e_cctv_capture_get_identity(ctx)->task_id;
    CHECK(scen_lifecycle_open(ctx, &plan) == 0, "lifecycle open");
    c30e_cctv_capture_handle f1 = {0}, f2 = {0}, f3 = {0};
    CHECK(scen_full_forward(ctx, &plan, 32, C30E_PHASE_PREFILL, &f1) == 0,
          "first full forward");
    CHECK(scen_full_forward(ctx, &plan, 1, C30E_PHASE_DECODE, &f2) == 0,
          "second full forward");
    CHECK_EQ(plan.emission_count, 728,
             "726 computational + 2 open lifecycle records");
    /* The computational bound is exact: no further computational envelope
     * constructor can emit. Topology is exhausted and the profile limit is
     * reached; the OVERFLOW backstop stays unreachable in legal topology. */
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f3),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "computational constructors cannot exceed the plan");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(
                 ctx, f2, C30E_CAPTURE_LAYER, 0,
                 &(c30e_cctv_capture_handle){0}),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "completed forward admits no nested envelope");
    /* Lifecycle remains independently emittable after the computational
     * bound: the reserved slots were never spendable by computation. */
    CHECK(scen_lifecycle_terminal(ctx, &plan) == 0, "lifecycle terminal");
    CHECK_EQ(plan.emission_count, 729, "726 computational + 3 lifecycle");
    /* 76 fixture-only stand-ins for the reserved C30d scalar-metric
     * capacity. These are NOT C30d observations. */
    for (unsigned i = 0; i < 76; i++) {
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "reserved-capacity stand-in emitted");
        scen_record(&plan, plan.identity_task_id, C30E_TASK_COMPLETED);
    }
    CHECK_EQ(plan.emission_count, 805, "full 805-event planned allocation");
    CHECK_EQ(c30e_cctv_capture_usable_ring_capacity(1024), 1023,
             "usable ring capacity");
    CHECK_EQ(1023u - (uint32_t)plan.emission_count, 218u,
             "remaining unallocated margin");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->event_count, 805, "805 events drained");
    CHECK_EQ(ev->emission_loss, 0, "no loss under the full plan");
    CHECK_EQ(ev->sink_overflow, 0, "no overflow under the full plan");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    /* Distinguish actual computational observations from the reserved
     * capacity stand-ins: exactly 726 allowlisted-symbol records and 79
     * request-identity records with no computational label. */
    size_t labelled = 0, unlabelled = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        CHECK_EQ(ev->events[i].hdr.task_id, plan.emission_task[i],
                 "footage matches the planned allocation");
        if (ev->events[i].task.source_symbol[0] != 0) {
            labelled++;
            CHECK(scen_symbol_allowed(
                      (const char *)ev->events[i].task.source_symbol),
                  "only allowlisted operation labels exist");
        } else {
            unlabelled++;
            CHECK_EQ(ev->events[i].hdr.task_id, plan.identity_task_id,
                     "unlabelled records carry the request identity");
        }
    }
    CHECK_EQ(labelled, 726, "exactly the computational plan is labelled");
    CHECK_EQ(unlabelled, 79,
             "lifecycle plus reserved stand-ins carry no computational label");
    CHECK_EQ(ev->final_stats.attempted, 805, "attempted accounting");
    CHECK_EQ(ev->final_stats.committed, 805, "committed accounting");
    CHECK_EQ(ev->final_stats.collected, 805, "collected accounting");
    CHECK_EQ(ev->final_stats.lost, 0, "no records lost");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "no unexpected loss");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* E2.3c1-A-R1 t24: ring pressure and unexpected typed-event loss. Actual
 * loss is explicit, closes the detailed window, and stays distinguishable
 * from intentional exclusions; finalization remains possible and the
 * inference path is never rewritten by observation failure. */
static int t24_ring_pressure_and_unexpected_loss(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 8); /* ring 8 physical, 7 usable */
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "small-ring context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f = {0}, l = {0}, a = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              2, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              2, &a),
             C30E_CCTV_CAPTURE_OK, "attention");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a), C30E_CCTV_CAPTURE_OK,
             "attention END+COMPLETED");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer END+COMPLETED fills the usable ring");
    /* The next computational constructor meets a full ring. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(
                 ctx, f, C30E_CAPTURE_LAYER, 3,
                 &(c30e_cctv_capture_handle){0}),
             C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "ring-full refusal is explicit emission loss");
    /* The closed window admits no further observation. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(
                 ctx, f, C30E_CAPTURE_LAYER, 4,
                 &(c30e_cctv_capture_handle){0}),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "closed window rejects further envelopes");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &(c30e_cctv_capture_handle){0}),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "the still-open forward blocks a new forward");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "degraded capture still finalizes");
    CHECK(ev != NULL && ev->final_snapshot_available,
          "self-contained bundle despite loss");
    CHECK_EQ(ev->emission_loss, 1, "loss is evidence-visible");
    CHECK_EQ(ev->event_count, 7, "seven accepted records retained");
    CHECK_EQ(ev->scope.unexpected_loss, 1, "loss is unexpected");
    CHECK_EQ(ev->scope.observation_failure, 1, "observation failure explicit");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "disposition distinguishes capture failure");
    CHECK_EQ(ev->scope.scope_closed, 1, "window closed by the failure");
    CHECK_EQ(ev->scope.intentional_exclusions,
             C30E_CAPTURE_EXCLUDE_VERIFY | C30E_CAPTURE_EXCLUDE_SPECULATIVE |
             C30E_CAPTURE_EXCLUDE_ROLLBACK | C30E_CAPTURE_EXCLUDE_ACCELERATED |
             C30E_CAPTURE_EXCLUDE_UNSUPPORTED_TOPOLOGY,
             "intentional exclusions unchanged by the failure");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "quality records the degradation");
    CHECK_EQ(ev->final_stats.dropped_capacity, 2,
             "ring refusal plus unwind cancellation refusal counted");
    CHECK(verify_equations(&ev->final_stats) == 0, "accounting balances");
    c30e_cctv_capture_evidence_release(ev);
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_EMISSION_LOSS, "quality loss remains visible");

    /* Commit-refusal variant: the failed reservation is retired by owner
     * cleanup, the forward keeps its honest begin-only state, and no
     * completion is fabricated for the lost record. Completing the inner
     * envelopes first keeps the single-outstanding-reservation pipeline
     * unblocked so the refusal is isolated to the forward terminal. */
    enabled_config(&cfg, 64);
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "commit-failure context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              1, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              1, &a),
             C30E_CCTV_CAPTURE_OK, "attention");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a), C30E_CCTV_CAPTURE_OK,
             "attention completes before the refusal");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer completes before the refusal");
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
             C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "simulated commit refusal is explicit loss");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->emission_loss, 1, "commit refusal is evidence-visible");
    CHECK_EQ(ev->scope.unexpected_loss, 1, "refusal is unexpected loss");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "disposition explicit");
    CHECK_EQ(ev->event_count, 7, "seven committed records survive");
    int fb2 = 0, fe2 = 0, fc2 = 0, fk2 = 0;
    task_state_census(ev, f.token, &fb2, &fe2, &fc2, &fk2);
    CHECK_EQ(fb2, 1, "forward began");
    CHECK_EQ(fe2, 0, "lost END is not present");
    CHECK_EQ(fc2, 0, "no completion is fabricated for the lost record");
    CHECK_EQ(fk2, 0, "no cancellation is fabricated either");
    task_state_census(ev, l.token, &fb2, &fe2, &fc2, &fk2);
    CHECK_EQ(fc2, 1, "layer completed before the refusal");
    CHECK_EQ(ev->final_stats.accepted, 8, "reservation accepted");
    CHECK_EQ(ev->final_stats.committed, 7, "failed commit never published");
    CHECK_EQ(ev->final_stats.abandoned, 1, "retirement accounts the reservation");
    CHECK_EQ(ev->final_stats.outstanding, 0, "no outstanding reservation");
    CHECK_EQ(ev->final_stats.dropped_capacity, 0, "no ring pressure here");
    CHECK(verify_equations(&ev->final_stats) == 0, "accounting balances");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* E2.3c1-A-R1 t25: clock failure and invalid elapsed-duration arithmetic.
 * Observation timing degrades explicitly; no duration is fabricated and no
 * negative or wrapped elapsed value is ever emitted. */
static int t25_clock_failure_and_elapsed_arithmetic(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 64);
    /* Scenario A: clock unavailable for the whole run. */
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture_test_fail_clock(1);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f = {0}, l = {0}, a = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward observable without timing");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              1, &l),
             C30E_CCTV_CAPTURE_OK, "layer observable without timing");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              1, &a),
             C30E_CCTV_CAPTURE_OK, "operation observable without timing");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a), C30E_CCTV_CAPTURE_OK,
             "operation completes without fabricated duration");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer completes");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "forward completes");
    c30e_cctv_capture_test_fail_clock(0);
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->event_count, 9, "full lifecycle under clock failure");
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].task.task_state == C30E_TASK_COMPLETED)
            CHECK_EQ(ev->events[i].task.elapsed_ns, 0,
                     "no fabricated duration under clock failure");
        CHECK_EQ(ev->events[i].hdr.event_size,
                 (uint32_t)sizeof(c30e_cctv_task_event), "record size");
    }
    CHECK_EQ(ev->scope.timing_unavailable, 1, "timing unavailability explicit");
    CHECK_EQ(ev->scope.observation_failure, 1, "observation failure explicit");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "clean structural closure with degraded timing");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "no event loss invented");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
             "timing degradation does not fabricate loss");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario B: a forced clock earlier than the envelope start must not
     * produce negative or wrapped elapsed arithmetic. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "second context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward begin on the real clock");
    c30e_cctv_capture_test_force_clock_ns(1, 1);
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "completion refuses invalid arithmetic");
    c30e_cctv_capture_test_force_clock_ns(0, 0);
    c30e_cctv_evidence *ev2 = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev2), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev2->event_count, 3, "forward records");
    CHECK_EQ(ev2->events[2].task.task_state, C30E_TASK_COMPLETED,
             "completion record present");
    CHECK_EQ(ev2->events[2].task.elapsed_ns, 0,
             "backward clock yields zero elapsed, never negative");
    CHECK_EQ(ev2->scope.timing_unavailable, 1, "invalid arithmetic explicit");
    CHECK_EQ(ev2->scope.observation_failure, 1, "invalid arithmetic flagged");
    CHECK_EQ(ev2->scope.unexpected_loss, 0, "no loss invented");
    c30e_cctv_capture_evidence_release(ev2);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* E2.3c1-A-R1 t26: cancellation at every supported nesting depth. Each open
 * envelope receives exactly one terminal record; an abandoned subtree closes
 * as cancelled with its target and never fabricates a completion. */
static int t26_cancellation_every_depth(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 64);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_handle f = {0}, l = {0}, a = {0};
    c30e_cctv_evidence *ev = NULL;
    int b = 0, e = 0, c = 0, k = 0;

    /* Depth 3: cancel the innermost operation; ancestors complete. */
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "depth-3 context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              7, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              7, &a),
             C30E_CCTV_CAPTURE_OK, "attention");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, a),
             C30E_CCTV_CAPTURE_OK, "depth-3 cancellation");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer completes after child cancellation");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "forward completes");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->event_count, 8, "three begins, one cancellation, "
                                 "four terminal completions/ends");
    task_state_census(ev, a.token, &b, &e, &c, &k);
    CHECK_EQ(b, 1, "operation began");
    CHECK_EQ(e, 0, "cancelled operation has no END");
    CHECK_EQ(c, 0, "cancelled operation has no COMPLETED");
    CHECK_EQ(k, 1, "cancelled operation terminal");
    task_state_census(ev, f.token, &b, &e, &c, &k);
    CHECK_EQ(c, 1, "forward completed");
    CHECK_EQ(k, 0, "forward not cancelled");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Depth 2: cancelling the layer cascades to its open operation. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "depth-2 context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              8, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              8, &a),
             C30E_CCTV_CAPTURE_OK, "moe");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, l),
             C30E_CCTV_CAPTURE_OK, "depth-2 cancellation cascades");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "cascaded operation cannot complete afterwards");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, a),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "cascaded operation cannot be cancelled twice");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "forward still completes");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->event_count, 7, "cascade terminal records");
    task_state_census(ev, a.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "cascaded operation cancelled once");
    CHECK_EQ(c, 0, "cascaded operation never completed");
    task_state_census(ev, l.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "layer cancelled once");
    CHECK_EQ(c, 0, "layer never completed");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "cancellation closure explicit");
    CHECK_EQ(ev->scope.unexpected_loss, 0,
             "cancellation is not recorder-side loss");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Depth 1: cancelling the forward cascades to the whole subtree. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "depth-1 context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              9, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              9, &a),
             C30E_CCTV_CAPTURE_OK, "attention");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, f),
             C30E_CCTV_CAPTURE_OK, "depth-1 cancellation cascades");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "cancelled forward cannot complete");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &(c30e_cctv_capture_handle){0}),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "closed window admits no further forward");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->event_count, 6, "three begins, three cancellations");
    int completes = 0;
    for (size_t i = 0; i < ev->event_count; i++)
        if (ev->events[i].task.task_state == C30E_TASK_COMPLETED)
            completes++;
    CHECK_EQ(completes, 0, "no completion anywhere in the cancelled subtree");
    task_state_census(ev, a.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "operation cancelled");
    task_state_census(ev, l.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "layer cancelled");
    task_state_census(ev, f.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "forward cancelled");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Partial completion then cancellation: a completed task is never
     * re-cancelled. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "partial-completion context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              6, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              6, &a),
             C30E_CCTV_CAPTURE_OK, "moe");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a), C30E_CCTV_CAPTURE_OK,
             "moe completes");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, l),
             C30E_CCTV_CAPTURE_OK, "cancel the layer with a completed child");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "forward completes");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    task_state_census(ev, a.token, &b, &e, &c, &k);
    CHECK_EQ(c, 1, "completed operation keeps its completion");
    CHECK_EQ(k, 0, "completed operation is never re-cancelled");
    task_state_census(ev, l.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "layer cancelled");
    CHECK_EQ(c, 0, "layer never completed");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Finalize cascade: every open envelope is closed exactly once. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "finalize-cascade context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              5, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              5, &a),
             C30E_CCTV_CAPTURE_OK, "moe");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize cascades");
    CHECK_EQ(ev->event_count, 6, "three begins, three cancellations");
    completes = 0;
    for (size_t i = 0; i < ev->event_count; i++)
        if (ev->events[i].task.task_state == C30E_TASK_COMPLETED)
            completes++;
    CHECK_EQ(completes, 0, "no completion fabricated at finalize");
    task_state_census(ev, f.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "forward cancelled exactly once");
    CHECK_EQ(ev->scope.observation_failure, 1, "abandonment at finalize "
             "is an explicit observation failure");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "closure disposition explicit");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* E2.3c1-A-R1 t27: the boundary between intentional scope closure and
 * capture failure. A consumer can distinguish every closure reason from
 * unexpected event loss using only bounded adapter metadata. */
static int t27_scope_closure_boundary(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 64);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = NULL;
    c30e_cctv_capture_handle f = {0};

    /* Profile A: clean closure after the admitted window. */
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "clean context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "forward completes");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->scope.scope_opened, 1, "opened");
    CHECK_EQ(ev->scope.scope_closed, 1, "closed");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "clean disposition");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "no unexpected loss");
    CHECK_EQ(ev->scope.observation_failure, 0, "no observation failure");
    CHECK_EQ(ev->scope.timing_unavailable, 0, "timing available");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Profile B: intentional profile-limit closure (third forward). */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "profile-limit context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "first forward");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "first completes");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "second forward");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "second completes");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "third excluded");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_PROFILE_LIMIT,
             "profile-limit disposition");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "exclusion is not loss");
    CHECK_EQ(ev->scope.observation_failure, 0, "exclusion is not failure");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Profile C: intentional unsupported-forward closure. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "unsupported context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 2, C30E_PHASE_VERIFY, &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "verify excluded");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_UNSUPPORTED_FORWARD,
             "unsupported-forward disposition");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "exclusion is not loss");
    CHECK_EQ(ev->scope.observation_failure, 0, "exclusion is not failure");
    CHECK_EQ(ev->scope.selected_forward_count, 0, "no forward observed");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Profile D: unexpected capture failure (commit refusal). */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "failure context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_EMISSION_LOSS, "refusal injected");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "observation-failure disposition");
    CHECK_EQ(ev->scope.unexpected_loss, 1, "loss is unexpected");
    CHECK_EQ(ev->scope.observation_failure, 1, "failure explicit");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "quality degraded");
    CHECK_EQ(ev->scope.intentional_exclusions,
             C30E_CAPTURE_EXCLUDE_VERIFY | C30E_CAPTURE_EXCLUDE_SPECULATIVE |
             C30E_CAPTURE_EXCLUDE_ROLLBACK | C30E_CAPTURE_EXCLUDE_ACCELERATED |
             C30E_CAPTURE_EXCLUDE_UNSUPPORTED_TOPOLOGY,
             "declared exclusions are policy, unchanged by failure");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Profile E: cancellation closure shares the failure disposition but
     * stays distinguishable by the absence of unexpected loss. */
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "cancellation context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, f),
             C30E_CCTV_CAPTURE_OK, "cancel");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "cancellation disposition");
    CHECK_EQ(ev->scope.unexpected_loss, 0,
             "cancellation is not recorder-side loss");
    CHECK_EQ(ev->scope.observation_failure, 1, "cancellation is a failure");
    CHECK_EQ(ev->emission_loss, 0, "no emission loss occurred");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* Wrong-thread typed constructor arguments. */
typedef struct {
    c30e_cctv_capture *ctx;
    c30e_cctv_capture_status forward_status;
    c30e_cctv_capture_status begin_status;
    c30e_cctv_capture_status end_status;
    c30e_cctv_capture_status abort_status;
    c30e_cctv_capture_status emit_status;
} wrong_thread_typed_args;

static void *wrong_thread_typed_calls(void *opaque) {
    wrong_thread_typed_args *args = opaque;
    c30e_cctv_capture_handle h = {0};
    args->forward_status = c30e_cctv_capture_forward_begin(
        args->ctx, 1, C30E_PHASE_DECODE, &h);
    args->begin_status = c30e_cctv_capture_envelope_begin(
        args->ctx, h, C30E_CAPTURE_LAYER, 0, &h);
    args->end_status = c30e_cctv_capture_envelope_end(args->ctx, h);
    args->abort_status = c30e_cctv_capture_envelope_abort(args->ctx, h);
    args->emit_status = c30e_cctv_capture_emit_task_state(
        args->ctx, C30E_TASK_COMPLETED);
    return NULL;
}

/* E2.3c1-A-R1 t28: runtime-OFF noninterference with typed constructors and
 * the privacy, ownership and cleanup invariants of the typed path. */
static int t28_runtime_off_typed_and_invariants(void) {
    /* Runtime OFF: every typed constructor is a disabled no-op. */
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "disabled context");
    CHECK_EQ(c30e_cctv_capture_test_adapter_allocation_count(), 0,
             "zero allocations while OFF");
    c30e_cctv_capture_handle h = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &h),
             C30E_CCTV_CAPTURE_DISABLED, "forward disabled");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, h, C30E_CAPTURE_LAYER,
                                              0, &h),
             C30E_CCTV_CAPTURE_DISABLED, "envelope begin disabled");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, h),
             C30E_CCTV_CAPTURE_DISABLED, "envelope end disabled");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, h),
             C30E_CCTV_CAPTURE_DISABLED, "envelope abort disabled");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF, "recorder untouched");
    CHECK_EQ(c30e_cctv_capture_test_adapter_allocation_count(), 0,
             "still zero allocations");
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_DISABLED, "shared disabled handle");

    /* Privacy and ownership invariants on a real enabled run. */
    enabled_config(&cfg, 64);
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "enabled context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f = {0}, l = {0}, a = {0}, m = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 3, C30E_PHASE_PREFILL, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              11, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_DELTANET,
                                              11, &a),
             C30E_CCTV_CAPTURE_OK, "deltanet");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a), C30E_CCTV_CAPTURE_OK,
             "deltanet completes");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              11, &m),
             C30E_CCTV_CAPTURE_OK, "moe");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, m), C30E_CCTV_CAPTURE_OK,
             "moe completes");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer completes");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f), C30E_CCTV_CAPTURE_OK,
             "forward completes");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    const c30e_cctv_capture_identity *id =
        c30e_cctv_capture_get_identity(ctx);
    CHECK(id != NULL, "identity remains readable after finalize");
    for (size_t i = 0; i < ev->event_count; i++) {
        CHECK_EQ(ev->events[i].hdr.event_family, C30E_EV_TASK,
                 "TASK family only");
        CHECK_EQ(ev->events[i].hdr.event_size,
                 (uint32_t)sizeof(c30e_cctv_task_event), "record size");
        CHECK_EQ(ev->events[i].hdr.producer_id, 0,
                 "recorder-owned producer identity intact");
        CHECK_EQ(ev->events[i].hdr.producer_sequence, i,
                 "contiguous producer sequence");
        CHECK(memcmp(ev->events[i].hdr.run_id, ev->manifest.run_id, 16) == 0,
              "run binding");
        CHECK(memcmp(ev->events[i].hdr.request_id, id->request_id, 16) == 0,
              "request identity binding");
        CHECK(scen_symbol_allowed(
                  (const char *)ev->events[i].task.source_symbol),
              "only allowlisted operation labels exist");
    }
    CHECK_EQ(ev->event_count, 12, "four tasks x three records");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Wrong-thread typed constructors are refused without mutation. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "wrong-thread context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_stats before, after;
    memset(&before, 0, sizeof(before));
    memset(&after, 0, sizeof(after));
    c30e_cctv_get_stats(&before);
    wrong_thread_typed_args wrong = {ctx, C30E_CCTV_CAPTURE_OK,
                                     C30E_CCTV_CAPTURE_OK,
                                     C30E_CCTV_CAPTURE_OK,
                                     C30E_CCTV_CAPTURE_OK,
                                     C30E_CCTV_CAPTURE_OK};
    pthread_t thread;
    CHECK_EQ(pthread_create(&thread, NULL, wrong_thread_typed_calls, &wrong),
             0, "wrong-owner thread created");
    CHECK_EQ(pthread_join(thread, NULL), 0, "wrong-owner thread joined");
    CHECK_EQ(wrong.forward_status, C30E_CCTV_CAPTURE_WRONG_THREAD,
             "wrong thread cannot begin a forward");
    CHECK_EQ(wrong.begin_status, C30E_CCTV_CAPTURE_WRONG_THREAD,
             "wrong thread cannot begin an envelope");
    CHECK_EQ(wrong.end_status, C30E_CCTV_CAPTURE_WRONG_THREAD,
             "wrong thread cannot complete an envelope");
    CHECK_EQ(wrong.abort_status, C30E_CCTV_CAPTURE_WRONG_THREAD,
             "wrong thread cannot cancel an envelope");
    CHECK_EQ(wrong.emit_status, C30E_CCTV_CAPTURE_WRONG_THREAD,
             "wrong thread cannot emit");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx),
             C30E_CCTV_CAPTURE_STATE_ACTIVE, "state untouched");
    c30e_cctv_get_stats(&after);
    CHECK_EQ(after.attempted, before.attempted, "recorder attempts frozen");
    CHECK_EQ(after.committed, before.committed, "commits frozen");
    CHECK_EQ(after.owner_violations, before.owner_violations,
             "ownership counters frozen");
    c30e_cctv_evidence *ev2 = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev2), C30E_CCTV_CAPTURE_OK,
             "owner finalizes after wrong-thread refusals");
    CHECK_EQ(ev2->event_count, 0, "no records from refusals");
    c30e_cctv_capture_evidence_release(ev2);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Abandonment with open envelopes cascades and cleans up completely. */
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "abandon context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              2, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              2, &m),
             C30E_CCTV_CAPTURE_OK, "moe");
    c30e_cctv_evidence *ev3 = NULL;
    CHECK_EQ(c30e_cctv_capture_abandon(ctx, &ev3), C30E_CCTV_CAPTURE_OK,
             "abandonment drains and finalizes");
    CHECK(ev3 != NULL && ev3->abandoned && ev3->final_snapshot_available,
          "abandonment and final snapshot explicit");
    CHECK_EQ(ev3->quality_status, C30E_CCTV_CAPTURE_ABANDONED,
             "quality marks abandonment");
    CHECK_EQ(ev3->event_count, 6, "three begins, three cancellations");
    int completes = 0;
    for (size_t i = 0; i < ev3->event_count; i++)
        if (ev3->events[i].task.task_state == C30E_TASK_COMPLETED)
            completes++;
    CHECK_EQ(completes, 0, "abandonment fabricates no completion");
    CHECK_EQ(ev3->cleanup_error_mask, 0, "cleanup succeeded");
    CHECK_EQ(c30e_cctv_get_tier(), C30E_CCTV_TIER_OFF,
             "recorder released after abandonment");
    CHECK(verify_equations(&ev3->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev3);
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_ABANDONED, "abandonment status persists");
    return 0;
}

/* ---- E2.3c1-A-R1 t29: independent validator qualification of actual typed
 * camera footage -----------------------------------------------
 * Expectations originate from the fixture scenario plan and the identities/
 * handles returned by the adapter API, never from emitted footage. The
 * accepted validator is exercised unmodified. Recorder conservation is
 * never presented as computational coverage. */

static void typed_findings_dump(const c30e_v_report *report,
                                const c30e_v_finding *findings) {
    fprintf(stderr, "  classification=%s findings=%zu\n",
            c30e_v_classification_name(report->classification),
            report->findings_written);
    for (size_t i = 0; i < report->findings_written && i < 24; i++)
        fprintf(stderr,
                "    %s severity=%u basis=%u detail=%" PRIu64 "\n",
                c30e_v_finding_kind_name(findings[i].kind),
                findings[i].severity, findings[i].basis, findings[i].detail);
}

static int typed_findings_have(const c30e_v_report *report,
                               const c30e_v_finding *findings,
                               uint32_t kind) {
    for (size_t i = 0; i < report->findings_written; i++)
        if (findings[i].kind == kind) return 1;
    return 0;
}

static void typed_qualification_profile(const c30e_cctv_evidence *ev,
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
    profile->task_required_lifecycle_mask =
        (1u << (C30E_TASK_BEGIN - C30E_TASK_CREATED)) |
        (1u << (C30E_TASK_COMPLETED - C30E_TASK_CREATED));
    profile->parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile->task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile->parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile->dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile->lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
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

static int t29_validator_typed_footage_qualification(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();

    /* ---- Positive control: one complete supported forward ----
     * A single full 121-task forward plus the three request lifecycle
     * records is actual typed camera footage with complete parent
     * containment. Every containment edge shares one request context, so
     * the strictest cross-scope policy applies and the independently
     * scoped expectations are exact. The two-forward maximum hierarchy is
     * proven for capacity and identity in t17/t23; the validator's strict
     * containment scoping needs a caller-visible forward identity, and the
     * second forward's adapter-internal forward id is not caller-visible.
     * That limitation is recorded honestly rather than papered over. */
    static scen_plan plan;
    scen_reset(&plan);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    const c30e_cctv_capture_identity *id =
        c30e_cctv_capture_get_identity(ctx);
    CHECK(id != NULL, "identity available");
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    memcpy(request_id, id->request_id, sizeof(request_id));
    uint32_t forward_id = id->forward_id;
    plan.identity_task_id = id->task_id;
    CHECK(scen_lifecycle_open(ctx, &plan) == 0, "lifecycle open");
    c30e_cctv_capture_handle f1 = {0};
    CHECK(scen_full_forward(ctx, &plan, 17, C30E_PHASE_PREFILL, &f1) == 0,
          "complete forward");
    CHECK(scen_lifecycle_terminal(ctx, &plan) == 0, "lifecycle terminal");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&ctx);
    ctx = NULL;
    CHECK_EQ(ev->event_count, 366, "single-forward footage size");
    CHECK_EQ(plan.emission_count, 366, "planned emissions");
    CHECK_EQ(plan.task_count, 121, "planned containment tasks");

    /* Independent expectations from the scenario plan and API identities. */
    static c30e_v_expected_event expected[SCEN_MAX_EMISSIONS];
    static c30e_v_expected_parent expected_parents[SCEN_MAX_TASKS];
    for (size_t i = 0; i < plan.emission_count; i++) {
        expected[i].producer_id = 0;
        expected[i].producer_sequence = (uint32_t)i;
        expected[i].task_id = plan.emission_task[i];
        expected[i].check_task_id = 1;
    }
    for (size_t t = 0; t < plan.task_count; t++) {
        expected_parents[t].task_id = plan.tasks[t].task_id;
        expected_parents[t].parent_task_id = plan.tasks[t].parent;
        expected_parents[t].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
        expected_parents[t].scope_set = 1;
        memcpy(expected_parents[t].request_id, request_id,
               sizeof(request_id));
        expected_parents[t].forward_id = forward_id;
    }
    const size_t expected_count = plan.emission_count;
    const size_t parent_count = plan.task_count;

    static c30e_v_finding findings[2048];
    c30e_v_report report;
    c30e_v_profile profile;
    c30e_v_provenance prov;
    typed_qualification_profile(ev, &profile, &prov);

    /* Helper-free positive validation. */
    {
        static c30e_v_event_view views[SCEN_MAX_EMISSIONS];
        for (size_t i = 0; i < ev->event_count; i++) {
            views[i].bytes = ev->events[i].raw;
            views[i].length = sizeof(ev->events[i]);
        }
        c30e_v_input input;
        memset(&input, 0, sizeof(input));
        input.contract_version = C30E_V_CONTRACT_VERSION;
        input.manifest = &ev->manifest;
        input.manifest_length = sizeof(ev->manifest);
        input.events = views;
        input.event_count = ev->event_count;
        input.stats = &ev->final_stats;
        input.stats_length = sizeof(ev->final_stats);
        input.stats_run_id = ev->manifest.run_id;
        input.stats_run_id_length = sizeof(ev->manifest.run_id);
        input.expected = expected;
        input.expected_count = expected_count;
        input.expected_parents = expected_parents;
        input.expected_parent_count = parent_count;
        input.profile = &profile;
        input.profile_length = sizeof(profile);
        input.provenance = &prov;
        input.provenance_length = sizeof(prov);
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = 2048;
        CHECK_EQ(c30e_v_validate(&input, &report), C30E_V_OK,
                 "positive validation call");
        if (report.classification != C30E_V_COMPLETE_FOR_PROFILE)
            typed_findings_dump(&report, findings);
        CHECK_EQ(report.classification, C30E_V_COMPLETE_FOR_PROFILE,
                 "independent expectations qualify the typed footage");
        CHECK_EQ(report.completeness_established, 1,
                 "completeness positively established");
        CHECK_EQ(report.analysis_eligibility, C30E_V_ELIG_UNKNOWN,
                 "critical-path eligibility remains UNKNOWN");
        for (unsigned i = 0; i < 4; i++)
            CHECK_EQ(report.accounting[i].result,
                     C30E_V_ACCOUNT_RESULT_BALANCED,
                     "conservation equations balanced");
    }

    /* Negative control 1: one removed event. Conservation still balances,
     * yet coverage fails: recorder conservation is not computational
     * coverage. */
    {
        static c30e_v_event_view views[SCEN_MAX_EMISSIONS];
        size_t removed = SCEN_MAX_EMISSIONS;
        for (size_t i = 0; i < plan.emission_count; i++) {
            if (plan.emission_task[i] == plan.tasks[2].task_id &&
                plan.emission_state[i] == C30E_TASK_COMPLETED) {
                removed = i;
                break;
            }
        }
        CHECK(removed < SCEN_MAX_EMISSIONS, "removal target located");
        size_t n = 0;
        for (size_t i = 0; i < ev->event_count; i++) {
            if (i == removed) continue;
            views[n].bytes = ev->events[i].raw;
            views[n].length = sizeof(ev->events[i]);
            n++;
        }
        c30e_v_input input;
        memset(&input, 0, sizeof(input));
        input.contract_version = C30E_V_CONTRACT_VERSION;
        input.manifest = &ev->manifest;
        input.manifest_length = sizeof(ev->manifest);
        input.events = views;
        input.event_count = n;
        input.stats = &ev->final_stats;
        input.stats_length = sizeof(ev->final_stats);
        input.stats_run_id = ev->manifest.run_id;
        input.stats_run_id_length = sizeof(ev->manifest.run_id);
        input.expected = expected;
        input.expected_count = expected_count;
        input.expected_parents = expected_parents;
        input.expected_parent_count = parent_count;
        input.profile = &profile;
        input.profile_length = sizeof(profile);
        input.provenance = &prov;
        input.provenance_length = sizeof(prov);
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = 2048;
        CHECK_EQ(c30e_v_validate(&input, &report), C30E_V_OK,
                 "removed-event validation call");
        CHECK(report.classification != C30E_V_COMPLETE_FOR_PROFILE,
              "removed event invalidates completeness");
        CHECK(typed_findings_have(&report, findings,
                                  C30E_V_FK_EXPECTED_MISSING),
              "removed event produces an explicit missing expectation");
        for (unsigned i = 0; i < 4; i++)
            CHECK_EQ(report.accounting[i].result,
                     C30E_V_ACCOUNT_RESULT_BALANCED,
                     "conservation balances despite the coverage failure");
    }

    /* Negative control 2: incorrect parent on every record of one task. */
    {
        static c30e_cctv_event mutated;
        static c30e_v_event_view views[SCEN_MAX_EMISSIONS];
        uint64_t wrong_parent = plan.tasks[4].task_id; /* a sibling layer */
        CHECK(wrong_parent != plan.tasks[1].parent,
              "wrong parent differs from the true parent");
        for (size_t i = 0; i < ev->event_count; i++) {
            views[i].length = sizeof(ev->events[i]);
            if (ev->events[i].hdr.task_id == plan.tasks[1].task_id) {
                mutated = ev->events[i];
                mutated.hdr.parent_task_id = wrong_parent;
                views[i].bytes = mutated.raw;
            } else {
                views[i].bytes = ev->events[i].raw;
            }
        }
        c30e_v_input input;
        memset(&input, 0, sizeof(input));
        input.contract_version = C30E_V_CONTRACT_VERSION;
        input.manifest = &ev->manifest;
        input.manifest_length = sizeof(ev->manifest);
        input.events = views;
        input.event_count = ev->event_count;
        input.stats = &ev->final_stats;
        input.stats_length = sizeof(ev->final_stats);
        input.stats_run_id = ev->manifest.run_id;
        input.stats_run_id_length = sizeof(ev->manifest.run_id);
        input.expected = expected;
        input.expected_count = expected_count;
        input.expected_parents = expected_parents;
        input.expected_parent_count = parent_count;
        input.profile = &profile;
        input.profile_length = sizeof(profile);
        input.provenance = &prov;
        input.provenance_length = sizeof(prov);
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = 2048;
        CHECK_EQ(c30e_v_validate(&input, &report), C30E_V_OK,
                 "wrong-parent validation call");
        CHECK(report.classification != C30E_V_COMPLETE_FOR_PROFILE,
              "incorrect parent invalidates completeness");
        int relationship_finding = 0;
        for (size_t i = 0; i < report.findings_written; i++) {
            uint32_t k = findings[i].kind;
            if (k == C30E_V_FK_PARENT_CONFLICT ||
                k == C30E_V_FK_PARENT_MISSING ||
                k == C30E_V_FK_PARENT_AMBIGUOUS ||
                k == C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING ||
                k == C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED)
                relationship_finding = 1;
        }
        CHECK(relationship_finding,
              "incorrect parent produces an explicit relationship finding");
    }

    /* Negative control 3: conflicting lifecycle on one task. */
    {
        static c30e_cctv_event mutated;
        static c30e_v_event_view views[SCEN_MAX_EMISSIONS];
        for (size_t i = 0; i < ev->event_count; i++) {
            views[i].length = sizeof(ev->events[i]);
            if (ev->events[i].hdr.task_id == plan.tasks[2].task_id &&
                ev->events[i].task.task_state == C30E_TASK_BEGIN) {
                mutated = ev->events[i];
                mutated.task.task_state = C30E_TASK_COMPLETED;
                views[i].bytes = mutated.raw;
            } else {
                views[i].bytes = ev->events[i].raw;
            }
        }
        c30e_v_input input;
        memset(&input, 0, sizeof(input));
        input.contract_version = C30E_V_CONTRACT_VERSION;
        input.manifest = &ev->manifest;
        input.manifest_length = sizeof(ev->manifest);
        input.events = views;
        input.event_count = ev->event_count;
        input.stats = &ev->final_stats;
        input.stats_length = sizeof(ev->final_stats);
        input.stats_run_id = ev->manifest.run_id;
        input.stats_run_id_length = sizeof(ev->manifest.run_id);
        input.expected = expected;
        input.expected_count = expected_count;
        input.expected_parents = expected_parents;
        input.expected_parent_count = parent_count;
        input.profile = &profile;
        input.profile_length = sizeof(profile);
        input.provenance = &prov;
        input.provenance_length = sizeof(prov);
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = 2048;
        CHECK_EQ(c30e_v_validate(&input, &report), C30E_V_OK,
                 "conflicting-lifecycle validation call");
        CHECK(report.classification != C30E_V_COMPLETE_FOR_PROFILE,
              "conflicting lifecycle invalidates completeness");
        CHECK(report.findings_written > 0,
              "conflicting lifecycle produces explicit findings");
    }
    c30e_cctv_capture_evidence_release(ev);

    /* ---- Control 4: intentional partial observation ----
     * One complete forward, then an unsupported verify invocation closes the
     * window before observation. The captured subset qualifies against its
     * own independent expectations exactly as the clean run did: the accepted
     * validator cannot distinguish intentional partial scope from complete
     * capture. That distinction lives only in the adapter's bounded scope
     * metadata outside the validator schema, which this control asserts. */
    static scen_plan partial_plan;
    scen_reset(&partial_plan);
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "partial context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    const c30e_cctv_capture_identity *pid =
        c30e_cctv_capture_get_identity(ctx);
    CHECK(pid != NULL, "partial identity available");
    uint8_t partial_request_id[C30E_CCTV_REQUEST_ID_BYTES];
    memcpy(partial_request_id, pid->request_id, sizeof(partial_request_id));
    uint32_t partial_forward_id = pid->forward_id;
    partial_plan.identity_task_id = pid->task_id;
    CHECK(scen_lifecycle_open(ctx, &partial_plan) == 0, "lifecycle open");
    CHECK(scen_full_forward(ctx, &partial_plan, 17, C30E_PHASE_PREFILL, &f1) ==
          0, "complete forward");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 2, C30E_PHASE_VERIFY,
                                             &(c30e_cctv_capture_handle){0}),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "unsupported invocation closes the window");
    CHECK(scen_lifecycle_terminal(ctx, &partial_plan) == 0,
          "lifecycle terminal");
    c30e_cctv_evidence *partial_ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &partial_ev),
             C30E_CCTV_CAPTURE_OK, "finalize partial run");
    (void)c30e_cctv_capture_context_destroy(&ctx);
    ctx = NULL;
    CHECK_EQ(partial_ev->event_count, 366, "partial footage size");
    CHECK_EQ(partial_ev->scope.disposition,
             C30E_CAPTURE_SCOPE_UNSUPPORTED_FORWARD,
             "intentional closure recorded outside the validator schema");
    CHECK_EQ(partial_ev->scope.unexpected_loss, 0,
             "intentional partial is not unexpected loss");
    CHECK_EQ(partial_ev->scope.selected_forward_count, 1,
             "one forward observed");

    {
        static c30e_v_expected_event subset_expected[SCEN_MAX_EMISSIONS];
        static c30e_v_expected_parent subset_parents[SCEN_MAX_TASKS];
        for (size_t i = 0; i < partial_plan.emission_count; i++) {
            subset_expected[i].producer_id = 0;
            subset_expected[i].producer_sequence = (uint32_t)i;
            subset_expected[i].task_id = partial_plan.emission_task[i];
            subset_expected[i].check_task_id = 1;
        }
        for (size_t t = 0; t < partial_plan.task_count; t++) {
            subset_parents[t].task_id = partial_plan.tasks[t].task_id;
            subset_parents[t].parent_task_id = partial_plan.tasks[t].parent;
            subset_parents[t].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
            subset_parents[t].scope_set = 1;
            memcpy(subset_parents[t].request_id, partial_request_id,
                   sizeof(partial_request_id));
            subset_parents[t].forward_id = partial_forward_id;
        }
        static c30e_v_event_view views[SCEN_MAX_EMISSIONS];
        for (size_t i = 0; i < partial_ev->event_count; i++) {
            views[i].bytes = partial_ev->events[i].raw;
            views[i].length = sizeof(partial_ev->events[i]);
        }
        c30e_v_profile subset_profile;
        c30e_v_provenance subset_prov;
        typed_qualification_profile(partial_ev, &subset_profile, &subset_prov);
        c30e_v_input input;
        memset(&input, 0, sizeof(input));
        input.contract_version = C30E_V_CONTRACT_VERSION;
        input.manifest = &partial_ev->manifest;
        input.manifest_length = sizeof(partial_ev->manifest);
        input.events = views;
        input.event_count = partial_ev->event_count;
        input.stats = &partial_ev->final_stats;
        input.stats_length = sizeof(partial_ev->final_stats);
        input.stats_run_id = partial_ev->manifest.run_id;
        input.stats_run_id_length = sizeof(partial_ev->manifest.run_id);
        input.expected = subset_expected;
        input.expected_count = partial_plan.emission_count;
        input.expected_parents = subset_parents;
        input.expected_parent_count = partial_plan.task_count;
        input.profile = &subset_profile;
        input.profile_length = sizeof(subset_profile);
        input.provenance = &subset_prov;
        input.provenance_length = sizeof(subset_prov);
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = 2048;
        CHECK_EQ(c30e_v_validate(&input, &report), C30E_V_OK,
                 "partial subset validation call");
        if (report.classification != C30E_V_COMPLETE_FOR_PROFILE)
            typed_findings_dump(&report, findings);
        CHECK_EQ(report.classification, C30E_V_COMPLETE_FOR_PROFILE,
                 "the captured subset qualifies for the declared profile");
        CHECK_EQ(report.analysis_eligibility, C30E_V_ELIG_UNKNOWN,
                 "eligibility remains UNKNOWN");
    }
    c30e_cctv_capture_evidence_release(partial_ev);

    /* ---- Control 5: unexpected loss ----
     * A ring-full refusal loses one planned typed event. The recorder's
     * conservation stays balanced, yet the footage is incomplete and the
     * adapter marks the loss unexpected. */
    {
        c30e_cctv_capture_config small_cfg;
        enabled_config(&small_cfg, 8);
        c30e_cctv_capture_test_reset();
        c30e_cctv_capture *small_ctx = NULL;
        c30e_cctv_capture_context_init(&small_ctx, &small_cfg);
        CHECK(small_ctx != NULL, "loss context allocated");
        CHECK_EQ(c30e_cctv_capture_begin(small_ctx),
                 C30E_CCTV_CAPTURE_OK, "begin");
        c30e_cctv_capture_handle lf = {0}, ll = {0}, la = {0};
        CHECK_EQ(c30e_cctv_capture_forward_begin(small_ctx, 1,
                                                 C30E_PHASE_DECODE, &lf),
                 C30E_CCTV_CAPTURE_OK, "forward");
        CHECK_EQ(c30e_cctv_capture_envelope_begin(small_ctx, lf,
                                                  C30E_CAPTURE_LAYER, 1, &ll),
                 C30E_CCTV_CAPTURE_OK, "layer");
        CHECK_EQ(c30e_cctv_capture_envelope_begin(small_ctx, ll,
                                                  C30E_CAPTURE_ATTENTION, 1,
                                                  &la),
                 C30E_CCTV_CAPTURE_OK, "attention");
        CHECK_EQ(c30e_cctv_capture_envelope_end(small_ctx, la),
                 C30E_CCTV_CAPTURE_OK, "attention completes");
        CHECK_EQ(c30e_cctv_capture_envelope_end(small_ctx, ll),
                 C30E_CCTV_CAPTURE_OK, "layer completes; ring now full");
        CHECK_EQ(c30e_cctv_capture_envelope_begin(
                     small_ctx, lf, C30E_CAPTURE_LAYER, 2,
                     &(c30e_cctv_capture_handle){0}),
                 C30E_CCTV_CAPTURE_EMISSION_LOSS,
                 "planned observation lost to ring pressure");
        c30e_cctv_evidence *loss_ev = NULL;
        CHECK_EQ(c30e_cctv_capture_finalize(small_ctx, &loss_ev),
                 C30E_CCTV_CAPTURE_OK, "finalize loss run");
        (void)c30e_cctv_capture_context_destroy(&small_ctx);
        small_ctx = NULL;
        CHECK_EQ(loss_ev->scope.unexpected_loss, 1, "loss marked unexpected");
        CHECK_EQ(loss_ev->scope.disposition,
                 C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
                 "failure disposition explicit");
        CHECK_EQ(loss_ev->event_count, 7, "seven records survived");
        /* Independent expectations: the eight planned observations,
         * including the one lost to ring pressure. The lost record's task
         * identity was never returned to the caller, so its expectation is
         * sequence-only. */
        static c30e_v_expected_event loss_expected[8];
        for (size_t i = 0; i < 8; i++) {
            loss_expected[i].producer_id = 0;
            loss_expected[i].producer_sequence = (uint32_t)i;
            loss_expected[i].check_task_id = 0;
            loss_expected[i].task_id = 0;
        }
        static c30e_v_event_view views[8];
        for (size_t i = 0; i < loss_ev->event_count; i++) {
            views[i].bytes = loss_ev->events[i].raw;
            views[i].length = sizeof(loss_ev->events[i]);
        }
        c30e_v_profile loss_profile;
        c30e_v_provenance loss_prov;
        typed_qualification_profile(loss_ev, &loss_profile, &loss_prov);
        c30e_v_input input;
        memset(&input, 0, sizeof(input));
        input.contract_version = C30E_V_CONTRACT_VERSION;
        input.manifest = &loss_ev->manifest;
        input.manifest_length = sizeof(loss_ev->manifest);
        input.events = views;
        input.event_count = loss_ev->event_count;
        input.stats = &loss_ev->final_stats;
        input.stats_length = sizeof(loss_ev->final_stats);
        input.stats_run_id = loss_ev->manifest.run_id;
        input.stats_run_id_length = sizeof(loss_ev->manifest.run_id);
        input.expected = loss_expected;
        input.expected_count = 8;
        input.profile = &loss_profile;
        input.profile_length = sizeof(loss_profile);
        input.provenance = &loss_prov;
        input.provenance_length = sizeof(loss_prov);
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = 2048;
        CHECK_EQ(c30e_v_validate(&input, &report), C30E_V_OK,
                 "unexpected-loss validation call");
        CHECK(report.classification != C30E_V_COMPLETE_FOR_PROFILE,
              "unexpected loss invalidates completeness");
        CHECK(typed_findings_have(&report, findings,
                                  C30E_V_FK_EXPECTED_MISSING),
              "lost planned observation is explicit");
        for (unsigned i = 0; i < 4; i++)
            CHECK_EQ(report.accounting[i].result,
                     C30E_V_ACCOUNT_RESULT_BALANCED,
                     "recorder conservation balances despite the loss");
        c30e_cctv_capture_evidence_release(loss_ev);
        c30e_cctv_capture_test_reset();
    }
    c30e_cctv_capture_test_reset();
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
    RUN_FIXTURE(t17_max_two_forward_hierarchy);
    RUN_FIXTURE(t18_nested_identity_exhaustion);
    RUN_FIXTURE(t19_illegal_nesting_and_handles);
    RUN_FIXTURE(t20_repeated_and_post_cancel_completion);
    RUN_FIXTURE(t21_unsupported_topology_and_profile);
    RUN_FIXTURE(t22_third_forward_exclusion);
    RUN_FIXTURE(t23_capacity_reservation_plan);
    RUN_FIXTURE(t24_ring_pressure_and_unexpected_loss);
    RUN_FIXTURE(t25_clock_failure_and_elapsed_arithmetic);
    RUN_FIXTURE(t26_cancellation_every_depth);
    RUN_FIXTURE(t27_scope_closure_boundary);
    RUN_FIXTURE(t28_runtime_off_typed_and_invariants);
    RUN_FIXTURE(t29_validator_typed_footage_qualification);
    fprintf(stderr, "\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
