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
                                             3, &l1), C30E_CCTV_CAPTURE_OK,
             "layer nested under forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l1, C30E_CAPTURE_ATTENTION,
                                             3, &a1), C30E_CCTV_CAPTURE_OK,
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
 * envelopes (10 attention at the bound topology's interleaved Attention
 * layers 3,7,...,39, 30 DeltaNet elsewhere, 40 whole-MoE) = 121 tasks, 363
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
            (layer % 4u) == 3u ? C30E_CAPTURE_ATTENTION
                               : C30E_CAPTURE_DELTANET;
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
    /* E2.3c1-A-R2 R1-F02: the adapter-owned forward identities are
     * readable through the read-only typed API getter, never only from
     * emitted footage. */
    uint32_t fwd1_api = 0, fwd2_api = 0;
    CHECK_EQ(c30e_cctv_capture_get_forward_identity(ctx, 0, &fwd1_api),
             C30E_CCTV_CAPTURE_OK, "first forward identity readable");
    CHECK_EQ(c30e_cctv_capture_get_forward_identity(ctx, 1, &fwd2_api),
             C30E_CCTV_CAPTURE_OK, "second forward identity readable");
    CHECK_EQ(fwd1_api, id->forward_id,
             "API identity matches the request forward identity");
    CHECK(fwd2_api != fwd1_api, "admitted forward identities differ");
    CHECK_EQ(c30e_cctv_capture_get_forward_identity(ctx, 2, &fwd2_api),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "unadmitted forward identity is unreadable");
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
    /* E2.3c1-A-R2 R1-F02: the footage-derived second-forward identity
     * equals the API-returned adapter-owned identity. */
    CHECK(forward2_seen, "second-forward identity observed in footage");
    CHECK_EQ(forward2_id, fwd2_api,
             "footage identity equals the API-returned identity");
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
                                              3, &l0),
             C30E_CCTV_CAPTURE_OK, "layer 3 begin");
    /* Layers cannot nest under layers. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_LAYER,
                                              1, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "layer under layer rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_ATTENTION,
                                              3, &a0),
             C30E_CCTV_CAPTURE_OK, "attention begin");
    /* Mismatched parent handle: the open operation is the innermost frame. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_MOE,
                                              3, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "non-innermost parent rejected");
    /* Operations cannot parent envelopes. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, a0, C30E_CAPTURE_MOE,
                                              3, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "operation parent rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a0), C30E_CCTV_CAPTURE_OK,
             "attention completes");
    /* Duplicate operation on the same layer is rejected. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_ATTENTION,
                                              3, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "duplicate attention rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_DELTANET,
                                              3, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "duplicate operation slot rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_MOE,
                                              3, &m0),
             C30E_CCTV_CAPTURE_OK, "moe begin");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, m0), C30E_CCTV_CAPTURE_OK,
             "moe completes");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l0, C30E_CAPTURE_MOE,
                                              3, &none),
             C30E_CCTV_CAPTURE_INVALID_STATE, "duplicate moe rejected");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l0), C30E_CCTV_CAPTURE_OK,
             "layer 3 completes");
    /* A duplicate layer is rejected. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              3, &none),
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
                                              7, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              7, &a),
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
             C30E_CCTV_CAPTURE_OK, "layer 10 (DeltaNet) begin");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              10, &bad_op),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "attention refused at a DeltaNet layer");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer 10 completes without its refused operation");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                              3, &l),
             C30E_CCTV_CAPTURE_OK, "layer 3 (Attention) begin");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_DELTANET,
                                              3, &bad_op),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "DeltaNet refused at an Attention layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              3, &m),
             C30E_CCTV_CAPTURE_OK,
             "window remains open after topology refusals");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, m), C30E_CCTV_CAPTURE_OK,
             "moe completes");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              3, &bad_op),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "duplicate moe refused");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer 3 completes");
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

    /* E2.3c1-A-R2 R1-F01 regression controls: against the bound
     * interleaved topology (is_attn[i] = i % 4 == 3), the wrong operation
     * kind is explicitly refused at BOTH Attention and DeltaNet layers and
     * the correct kind is accepted at each. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "topology regression context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle rf = {0}, ra = {0}, rd = {0}, ro = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &rf),
             C30E_CCTV_CAPTURE_OK, "regression forward begin");
    /* Attention layer 3: DeltaNet refused, Attention accepted. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, rf, C30E_CAPTURE_LAYER,
                                              3, &ra),
             C30E_CCTV_CAPTURE_OK, "attention layer begin");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, ra, C30E_CAPTURE_DELTANET,
                                              3, &ro),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "DeltaNet refused at Attention layer 3");
    CHECK_EQ(ro.token, 0, "no handle fabricated by the refusal");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, ra, C30E_CAPTURE_ATTENTION,
                                              3, &ro),
             C30E_CCTV_CAPTURE_OK,
             "Attention accepted at Attention layer 3");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, ro),
             C30E_CCTV_CAPTURE_OK, "attention completes");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, ra),
             C30E_CCTV_CAPTURE_OK, "attention layer completes");
    /* DeltaNet layer 0: Attention refused, DeltaNet accepted. */
    ro = (c30e_cctv_capture_handle){0};
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, rf, C30E_CAPTURE_LAYER,
                                              0, &rd),
             C30E_CCTV_CAPTURE_OK, "DeltaNet layer begin");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, rd, C30E_CAPTURE_ATTENTION,
                                              0, &ro),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "Attention refused at DeltaNet layer 0");
    CHECK_EQ(ro.token, 0, "no handle fabricated by the refusal");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, rd, C30E_CAPTURE_DELTANET,
                                              0, &ro),
             C30E_CCTV_CAPTURE_OK,
             "DeltaNet accepted at DeltaNet layer 0");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, ro),
             C30E_CCTV_CAPTURE_OK, "deltanet completes");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, rd),
             C30E_CCTV_CAPTURE_OK, "DeltaNet layer completes");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, rf),
             C30E_CCTV_CAPTURE_OK, "regression forward completes");
    c30e_cctv_evidence *rev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &rev), C30E_CCTV_CAPTURE_OK,
             "regression finalize");
    CHECK_EQ(rev->event_count, 15,
             "only the accepted envelopes emitted records");
    CHECK_EQ(rev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "regression closure clean");
    CHECK_EQ(rev->scope.observation_failure, 0,
             "topology refusals are not observation failures");
    CHECK_EQ(rev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    c30e_cctv_capture_evidence_release(rev);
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
    /* E2.3c1-A-R2 R1-F03: the typed lifecycle reservation is enforced.
     * With the three reserved request lifecycle records spent, any further
     * lifecycle emission is refused explicitly. Interleaved lifecycle
     * misuse can no longer consume the reserved C30d capacity or the
     * unallocated terminal margin, and the refusal fabricates no loss and
     * never reaches the recorder. */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "lifecycle reservation enforced after the reserved records");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "interleaved lifecycle misuse stays refused");
    /* 76 fixture-only stand-ins for the reserved C30d scalar-metric
     * capacity, emitted through the test-only reserved-capacity mechanism.
     * These are NOT C30d observations. */
    for (unsigned i = 0; i < 76; i++) {
        CHECK_EQ(c30e_cctv_capture_test_emit_reserved_stand_in(ctx),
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
    CHECK_EQ(ev->scope.observation_failure, 0,
             "refused lifecycle misuse is not an observation failure");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_PROFILE_LIMIT,
             "the third-forward exclusion closes the window exactly once");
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
                                              3, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              3, &a),
             C30E_CCTV_CAPTURE_OK, "attention");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a), C30E_CCTV_CAPTURE_OK,
             "attention END+COMPLETED");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, l), C30E_CCTV_CAPTURE_OK,
             "layer END+COMPLETED fills the usable ring");
    /* The next computational constructor meets a full ring. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(
                 ctx, f, C30E_CAPTURE_LAYER, 4,
                 &(c30e_cctv_capture_handle){0}),
             C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "ring-full refusal is explicit emission loss");
    /* The closed window admits no further observation. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(
                 ctx, f, C30E_CAPTURE_LAYER, 5,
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
                                              3, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              3, &a),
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
                                              3, &l),
             C30E_CCTV_CAPTURE_OK, "layer observable without timing");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              3, &a),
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
                                              11, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_ATTENTION,
                                              11, &a),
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
                                              12, &l),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_DELTANET,
                                              12, &a),
             C30E_CCTV_CAPTURE_OK, "deltanet");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, a), C30E_CCTV_CAPTURE_OK,
             "deltanet completes");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                              12, &m),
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
     * scoped expectations are exact. This strict single-forward positive
     * control is retained unchanged. E2.3c1-A-R2 R1-F02: the recorded
     * two-forward containment limitation is resolved — the adapter-owned
     * forward identities are now caller-visible through the read-only
     * typed getter, and the complete two-forward hierarchy is qualified
     * against the accepted validator's cross-scope policy in t30. */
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
                                                  C30E_CAPTURE_LAYER, 3, &ll),
                 C30E_CCTV_CAPTURE_OK, "layer");
        CHECK_EQ(c30e_cctv_capture_envelope_begin(small_ctx, ll,
                                                  C30E_CAPTURE_ATTENTION, 3,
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

/* ---- E2.3c1-A-R2 t30: independent validator qualification of the COMPLETE
 * two-forward hierarchy (R1-F02) ----------------------------------
 * Expectations originate from the fixture scenario plan and the identities
 * returned by the read-only adapter API, never from emitted footage. The
 * accepted validator is exercised unmodified under its existing
 * C30E_V_CROSS_SCOPE_PERMITTED policy: request-to-forward containment
 * legitimately crosses forward contexts (the request lifecycle task is
 * observed in the first forward's context while it contains the second
 * forward's envelope), and PERMITTED accepts cross-context relationships
 * while every independently declared exact (request, forward) scope still
 * binds its expected-edge match. The strict single-forward positive control
 * remains in t29. */
static int t30_two_forward_validator_qualification(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();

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
    plan.identity_task_id = id->task_id;
    CHECK(scen_lifecycle_open(ctx, &plan) == 0, "lifecycle open");
    c30e_cctv_capture_handle f1 = {0}, f2 = {0};
    CHECK(scen_full_forward(ctx, &plan, 17, C30E_PHASE_PREFILL, &f1) == 0,
          "complete first forward");
    /* The read-only getter exposes exactly the admitted forwards. */
    uint32_t fwd1 = 0, fwd2 = 0;
    CHECK_EQ(c30e_cctv_capture_get_forward_identity(ctx, 0, &fwd1),
             C30E_CCTV_CAPTURE_OK, "first forward identity readable");
    CHECK_EQ(fwd1, id->forward_id, "first identity matches the request");
    CHECK_EQ(c30e_cctv_capture_get_forward_identity(ctx, 1, &fwd2),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "unadmitted second forward is unreadable");
    CHECK(scen_full_forward(ctx, &plan, 1, C30E_PHASE_DECODE, &f2) == 0,
          "complete second forward");
    CHECK_EQ(c30e_cctv_capture_get_forward_identity(ctx, 1, &fwd2),
             C30E_CCTV_CAPTURE_OK, "second forward identity readable");
    CHECK(fwd2 != fwd1, "forward identities differ");
    CHECK_EQ(c30e_cctv_capture_get_forward_identity(ctx, 2, &fwd2),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "third forward was never admitted");
    CHECK(scen_lifecycle_terminal(ctx, &plan) == 0, "lifecycle terminal");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&ctx);
    ctx = NULL;
    CHECK_EQ(ev->event_count, 729, "two-forward footage size");
    CHECK_EQ(plan.emission_count, 729, "planned emissions");
    CHECK_EQ(plan.task_count, 242, "planned containment tasks");

    /* Independent expectations from the scenario plan and the API-returned
     * identities. Every containment edge declares the exact (request,
     * forward) scope of the forward that admitted it. */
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
        expected_parents[t].forward_id = plan.tasks[t].forward_index == 1
                                             ? fwd1
                                             : fwd2;
    }
    const size_t expected_count = plan.emission_count;
    const size_t parent_count = plan.task_count;

    static c30e_v_finding findings[2048];
    c30e_v_report report;
    c30e_v_profile profile;
    c30e_v_provenance prov;
    typed_qualification_profile(ev, &profile, &prov);
    /* Exercise the accepted validator's existing cross-scope policy: the
     * complete two-forward hierarchy legitimately crosses forward
     * contexts; the validator and its mandatory requirements are not
     * modified or weakened. */
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;

    /* Fixture semantic audit: no unintended cross-request or cross-forward
     * relationship exists in the footage. Every record binds the owned
     * request identity; every computational record binds exactly the
     * API-returned identity of the forward its scenario task belongs to;
     * every parent matches the scenario tree. Under COMPLETE coverage the
     * validator additionally admits only the declared, scope-bound edges. */
    for (size_t i = 0; i < ev->event_count; i++) {
        CHECK(memcmp(ev->events[i].hdr.request_id, request_id,
                     sizeof(request_id)) == 0,
              "every record binds the owned request identity");
    }
    for (size_t t = 0; t < plan.task_count; t++) {
        const scen_task *task = &plan.tasks[t];
        uint32_t expected_forward = task->forward_index == 1 ? fwd1 : fwd2;
        for (size_t i = 0; i < ev->event_count; i++) {
            if (ev->events[i].hdr.task_id != task->task_id) continue;
            CHECK_EQ(ev->events[i].hdr.forward_id, expected_forward,
                     "record binds its scenario forward identity");
            CHECK_EQ(ev->events[i].hdr.parent_task_id, task->parent,
                     "record containment matches the scenario tree");
        }
    }

    /* Positive control: the complete two-forward hierarchy qualifies. */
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
                 "two-forward positive validation call");
        if (report.classification != C30E_V_COMPLETE_FOR_PROFILE)
            typed_findings_dump(&report, findings);
        CHECK_EQ(report.classification, C30E_V_COMPLETE_FOR_PROFILE,
                 "the complete two-forward hierarchy qualifies");
        CHECK_EQ(report.completeness_established, 1,
                 "completeness positively established");
        CHECK_EQ(report.analysis_eligibility, C30E_V_ELIG_UNKNOWN,
                 "critical-path eligibility remains UNKNOWN");
        for (unsigned i = 0; i < 4; i++)
            CHECK_EQ(report.accounting[i].result,
                     C30E_V_ACCOUNT_RESULT_BALANCED,
                     "conservation equations balanced");
    }

    /* Negative control 1: one removed event from the second forward.
     * Conservation still balances; coverage fails. */
    {
        static c30e_v_event_view views[SCEN_MAX_EMISSIONS];
        size_t removed = SCEN_MAX_EMISSIONS;
        for (size_t i = 0; i < plan.emission_count; i++) {
            if (plan.emission_task[i] == plan.tasks[240].task_id &&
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

    /* Negative control 2: incorrect parent on every record of one second-
     * forward task. */
    {
        static c30e_cctv_event mutated;
        static c30e_v_event_view views[SCEN_MAX_EMISSIONS];
        uint64_t victim = plan.tasks[240].task_id;
        /* tasks[240] is the second forward's layer-39 operation; its true
         * parent is the layer-39 envelope (tasks[239]) and tasks[241] is a
         * sibling under that same layer. */
        uint64_t wrong_parent = plan.tasks[241].task_id;
        CHECK(wrong_parent != plan.tasks[240].parent,
              "wrong parent differs from the true parent");
        for (size_t i = 0; i < ev->event_count; i++) {
            views[i].length = sizeof(ev->events[i]);
            if (ev->events[i].hdr.task_id == victim) {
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

    /* Negative control 3: wrong forward context on every record of one
     * second-forward task. The scope-bound expected edge no longer matches
     * the observation, so completeness fails even though the footage
     * structure is otherwise intact. */
    {
        static c30e_cctv_event mutated;
        static c30e_v_event_view views[SCEN_MAX_EMISSIONS];
        uint64_t victim = plan.tasks[240].task_id;
        for (size_t i = 0; i < ev->event_count; i++) {
            views[i].length = sizeof(ev->events[i]);
            if (ev->events[i].hdr.task_id == victim) {
                mutated = ev->events[i];
                mutated.hdr.forward_id = fwd1;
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
                 "wrong-forward validation call");
        CHECK(report.classification != C30E_V_COMPLETE_FOR_PROFILE,
              "wrong forward context invalidates completeness");
        CHECK(typed_findings_have(&report, findings,
                                  C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING),
              "the scope-bound edge no longer matches the footage");
    }
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* ---- E2.3c1-A-R2 t31: reserved terminal capacity under the typed
 * computational profile (R1-F03) ----------------------------------
 * Proves the admission and closure guarantees, not merely that the expected
 * event sequence fits: once the typed profile is engaged, permitted
 * constructor sequences cannot consume the reserved C30d capacity or the
 * unallocated terminal margin; interleaved lifecycle misuse is explicitly
 * refused without fabricating loss; and terminal closure retains capacity
 * even at maximum permitted occupancy with envelopes open. The 76 reserved
 * stand-ins use the test-only reserved-capacity mechanism; they are not C30d
 * observations. Legacy behaviour outside the typed profile is unchanged
 * (t01-t14 and t27 profile D). */
static int t31_reserved_terminal_capacity(void) {
    /* Scenario A: interleaved lifecycle misuse during computation. The
     * two reserved nonterminal lifecycle records are spent before the
     * first forward; the dedicated terminal record is spent after the
     * computational plan (the valid R3-F01 ordering — the previous
     * terminal-between-forwards ordering was an invalid lifecycle
     * sequence and is covered as a misuse control in t34). Interleaved
     * nonterminal misuse and post-terminal misuse are refused explicitly
     * while the full 805-event capacity plan still completes unchanged. */
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "misuse context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    static scen_plan plan;
    scen_reset(&plan);
    plan.identity_task_id = c30e_cctv_capture_get_identity(ctx)->task_id;
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "reserved lifecycle 1");
    scen_record(&plan, plan.identity_task_id, C30E_TASK_CREATED);
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "reserved lifecycle 2");
    scen_record(&plan, plan.identity_task_id, C30E_TASK_BEGIN);
    c30e_cctv_capture_handle f1 = {0}, f2 = {0};
    CHECK(scen_full_forward(ctx, &plan, 32, C30E_PHASE_PREFILL, &f1) == 0,
          "first full forward engages the typed profile");
    /* The nonterminal reservation is spent: nonterminal misuse
     * interleaved with the computational plan is refused explicitly and
     * never reaches the recorder; the dedicated terminal slot stays
     * intact. */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "nonterminal misuse refused interleaved with computation");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "nonterminal misuse stays refused (2)");
    /* Expected computation continues unchanged after the refusals. */
    CHECK(scen_full_forward(ctx, &plan, 1, C30E_PHASE_DECODE, &f2) == 0,
          "second full forward after refusals");
    /* The legitimate request terminal is emittable within the dedicated
     * reservation after the computational plan. */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "reserved lifecycle 3 (terminal)");
    scen_record(&plan, plan.identity_task_id, C30E_TASK_COMPLETED);
    /* After the genuine request terminal the lifecycle is complete: a
     * repeated terminal and any nonterminal record are refused, and the
     * reservation is never consumed by computation or the stand-ins. */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "repeated terminal refused after the request terminal");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "nonterminal refused after the request terminal");
    for (unsigned i = 0; i < 76; i++) {
        CHECK_EQ(c30e_cctv_capture_test_emit_reserved_stand_in(ctx),
                 C30E_CCTV_CAPTURE_OK, "reserved-capacity stand-in emitted");
        scen_record(&plan, plan.identity_task_id, C30E_TASK_COMPLETED);
    }
    CHECK_EQ(plan.emission_count, 805, "726 computational + 3 lifecycle "
                                      "+ 76 reserved stand-ins");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize misuse run");
    CHECK_EQ(ev->event_count, 805, "805 events drained");
    CHECK_EQ(ev->emission_loss, 0, "refusals fabricated no loss");
    CHECK_EQ(ev->emission_attempts, 805,
             "refused calls never reached the recorder");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    CHECK_EQ(ev->final_stats.attempted, 805, "attempted accounting");
    CHECK_EQ(ev->final_stats.lost, 0, "no records lost");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "misuse is not unexpected loss");
    CHECK_EQ(ev->scope.observation_failure, 0,
             "misuse is not an observation failure");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "clean structural closure");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario B: maximum permitted occupancy with open envelopes. The
     * first forward completes fully; the second forward is driven to the
     * deepest permitted partial state with three envelopes open, then
     * finalized. Terminal closure consumes the remaining computational
     * budget: every open envelope is cancelled exactly once, no completion
     * is fabricated, and the ring never approached pressure (723 of 1,023
     * usable slots; the 218-event unallocated margin is untouched). */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "occupancy context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "occupancy lifecycle 1");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "occupancy lifecycle 2");
    c30e_cctv_capture_handle g1 = {0}, g2 = {0}, l39 = {0}, a39 = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 32, C30E_PHASE_PREFILL,
                                             &g1),
             C30E_CCTV_CAPTURE_OK, "first forward");
    for (uint32_t layer = 0; layer < 40; layer++) {
        c30e_cctv_capture_handle ll = {0}, oo = {0}, mm = {0};
        c30e_cctv_capture_kind op =
            (layer % 4u) == 3u ? C30E_CAPTURE_ATTENTION
                               : C30E_CAPTURE_DELTANET;
        CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, g1,
                                                  C30E_CAPTURE_LAYER, layer,
                                                  &ll),
                 C30E_CCTV_CAPTURE_OK, "occupancy layer");
        CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, ll, op, layer, &oo),
                 C30E_CCTV_CAPTURE_OK, "occupancy operation");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, oo),
                 C30E_CCTV_CAPTURE_OK, "occupancy operation completes");
        CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, ll,
                                                  C30E_CAPTURE_MOE, layer,
                                                  &mm),
                 C30E_CCTV_CAPTURE_OK, "occupancy moe");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, mm),
                 C30E_CCTV_CAPTURE_OK, "occupancy moe completes");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, ll),
                 C30E_CCTV_CAPTURE_OK, "occupancy layer completes");
    }
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, g1),
             C30E_CCTV_CAPTURE_OK, "first forward completes (363)");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &g2),
             C30E_CCTV_CAPTURE_OK, "second forward");
    for (uint32_t layer = 0; layer < 39; layer++) {
        c30e_cctv_capture_handle ll = {0}, oo = {0}, mm = {0};
        c30e_cctv_capture_kind op =
            (layer % 4u) == 3u ? C30E_CAPTURE_ATTENTION
                               : C30E_CAPTURE_DELTANET;
        CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, g2,
                                                  C30E_CAPTURE_LAYER, layer,
                                                  &ll),
                 C30E_CCTV_CAPTURE_OK, "occupancy layer 2");
        CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, ll, op, layer, &oo),
                 C30E_CCTV_CAPTURE_OK, "occupancy operation 2");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, oo),
                 C30E_CCTV_CAPTURE_OK, "occupancy operation 2 completes");
        CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, ll,
                                                  C30E_CAPTURE_MOE, layer,
                                                  &mm),
                 C30E_CCTV_CAPTURE_OK, "occupancy moe 2");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, mm),
                 C30E_CCTV_CAPTURE_OK, "occupancy moe 2 completes");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, ll),
                 C30E_CCTV_CAPTURE_OK, "occupancy layer 2 completes");
    }
    /* Deepest permitted partial state: three envelopes open. */
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, g2, C30E_CAPTURE_LAYER,
                                              39, &l39),
             C30E_CCTV_CAPTURE_OK, "layer 39 open");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, l39,
                                              C30E_CAPTURE_ATTENTION, 39,
                                              &a39),
             C30E_CCTV_CAPTURE_OK, "operation 39 open");
    /* R3-F01 valid ordering: the dedicated request terminal is spent
     * after every computational forward admission; the still-open second
     * forward is closed by the finalize cancellation. The no-forward-
     * after-terminal control is kept separate in t34 (here the cancelled
     * window would refuse a forward for the window reason, not the
     * terminal reason). */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "occupancy lifecycle 3 (terminal)");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize occupancy run");
    /* 3 lifecycle + 363 first-forward + (1 + 351 + 2) second-forward +
     * 3 cancellation terminals = 723. */
    CHECK_EQ(ev->event_count, 723, "maximum permitted occupancy drained");
    CHECK_EQ(ev->emission_loss, 0, "terminal closure met no ring pressure");
    CHECK_EQ(ev->sink_overflow, 0, "no sink overflow");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
             "no recorder-side quality degradation");
    CHECK_EQ(1023u - (uint32_t)ev->event_count, 300u,
             "unallocated margin untouched (>= 218 reserved)");
    int b = 0, e = 0, c = 0, k = 0;
    task_state_census(ev, a39.token, &b, &e, &c, &k);
    CHECK_EQ(b, 1, "open operation began once");
    CHECK_EQ(e, 0, "cancelled operation has no END");
    CHECK_EQ(c, 0, "cancelled operation has no COMPLETED");
    CHECK_EQ(k, 1, "open operation cancelled exactly once");
    task_state_census(ev, l39.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "open layer cancelled exactly once");
    CHECK_EQ(c, 0, "open layer never completed");
    task_state_census(ev, g2.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "open forward cancelled exactly once");
    CHECK_EQ(c, 0, "open forward never completed");
    task_state_census(ev, g1.token, &b, &e, &c, &k);
    CHECK_EQ(b, 1, "completed forward began once");
    CHECK_EQ(e, 1, "completed forward ended once");
    CHECK_EQ(c, 1, "completed forward completed once");
    CHECK_EQ(ev->scope.selected_forward_count, 2, "both forwards selected");
    CHECK_EQ(ev->scope.scope_closed, 1, "window closed");
    CHECK_EQ(ev->scope.disposition,
             C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "cancellation closure explicit");
    CHECK_EQ(ev->scope.observation_failure, 1, "cancellation failure flag");
    CHECK_EQ(ev->scope.unexpected_loss, 0,
             "cancellation is not recorder-side loss");
    CHECK_EQ(ev->final_stats.collected, 723, "collected accounting");
    CHECK_EQ(ev->final_stats.lost, 0, "no records lost");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* ---- E2.3c1-A-R2 t32: consistent failure semantics (R1-F04) -------
 * Audits clock failure, nested/first/second-forward identity exhaustion,
 * emission refusal and scope closure: observation failure is never
 * presented as successfully qualified timing; unavailable elapsed is
 * explicitly distinguishable from measured zero in the bounded metadata
 * (no schema change); scope disposition, capture quality and closure state
 * are consistent; failure-driven closures admit no further forward; and
 * genuine computational completion is distinguished from observation
 * completeness. */
static int t32_failure_semantics_consistency(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 64);

    /* Scenario A: second-forward identity exhaustion is a failure-driven
     * closure: the refusal emits nothing, fabricates no handle, closes the
     * window with the authoritative observation-failure disposition and
     * admits no further forward. No recorder record was lost, so capture
     * quality is not degraded. */
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "second-forward exhaustion context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_handle f1 = {0}, f2 = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f1),
             C30E_CCTV_CAPTURE_OK, "first forward");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f1),
             C30E_CCTV_CAPTURE_OK, "first forward completes");
    c30e_cctv_capture_test_force_context_identity_cursor(ctx, 0);
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f2),
             C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED,
             "second-forward exhaustion refused");
    CHECK_EQ(f2.token, 0, "no handle fabricated");
    /* No additional forward is admitted after the failure-driven closure. */
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f2),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "closed window admits no further forward");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize exhaustion run");
    CHECK_EQ(ev->event_count, 3, "only the completed forward emitted");
    CHECK_EQ(ev->scope.scope_closed, 1, "window closed");
    CHECK_EQ(ev->scope.disposition,
             C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "failure-driven closure disposition authoritative");
    CHECK_EQ(ev->scope.observation_failure, 1, "failure explicit");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "refusal is not recorder loss");
    CHECK_EQ(ev->emission_loss, 0, "no recorder emission loss");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
             "no recorder-side quality degradation");
    CHECK_EQ(ev->scope.selected_forward_count, 1, "one forward observed");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario B: identity exhaustion inside the first forward's own
     * envelope is a failure-driven closure too: nothing emitted, no handle,
     * window closed, no further forward admitted. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "first-forward exhaustion context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_test_force_context_identity_cursor(ctx, 0);
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f2),
             C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED,
             "forward envelope exhaustion refused");
    CHECK_EQ(f2.token, 0, "no handle fabricated");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f2),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "closed window admits no further forward");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize first-forward exhaustion");
    CHECK_EQ(ev->event_count, 0, "the refusal emitted nothing");
    CHECK_EQ(ev->scope.scope_closed, 1, "window closed");
    CHECK_EQ(ev->scope.disposition,
             C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "failure-driven closure disposition");
    CHECK_EQ(ev->scope.observation_failure, 1, "failure explicit");
    CHECK_EQ(ev->scope.selected_forward_count, 0, "no forward selected");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
             "no recorder-side quality degradation");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario C: a measured zero elapsed is distinguishable from an
     * unavailable elapsed. Both produce elapsed_ns == 0 in the record
     * (schema unchanged); only the bounded adapter metadata separates
     * them, so unavailable timing is never presented as measured. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "measured-zero context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_test_force_clock_ns(123456789ULL, 1);
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f1),
             C30E_CCTV_CAPTURE_OK, "forward on the frozen clock");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f1),
             C30E_CCTV_CAPTURE_OK, "completion on the frozen clock");
    c30e_cctv_capture_test_force_clock_ns(0, 0);
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize measured-zero run");
    CHECK_EQ(ev->events[2].task.task_state, C30E_TASK_COMPLETED,
             "completion record present");
    CHECK_EQ(ev->events[2].task.elapsed_ns, 0,
             "measured zero elapsed is a valid measurement");
    CHECK_EQ(ev->scope.timing_unavailable, 0,
             "measured zero is not an unavailable measurement");
    CHECK_EQ(ev->scope.observation_failure, 0,
             "measured zero is not an observation failure");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "unavailable context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_test_fail_clock(1);
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f1),
             C30E_CCTV_CAPTURE_OK, "forward without an observation clock");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f1),
             C30E_CCTV_CAPTURE_OK, "completion without an observation clock");
    c30e_cctv_capture_test_fail_clock(0);
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize unavailable run");
    CHECK_EQ(ev->events[2].task.task_state, C30E_TASK_COMPLETED,
             "completion record present");
    CHECK_EQ(ev->events[2].task.elapsed_ns, 0,
             "no fabricated duration under clock failure");
    CHECK_EQ(ev->scope.timing_unavailable, 1,
             "unavailable elapsed is explicit in bounded metadata");
    CHECK_EQ(ev->scope.observation_failure, 1,
             "observation failure explicit");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario D: genuine computational completion is distinguished from
     * observation completeness. The full 121-task plan completes under
     * clock failure — every planned record is present and conservation
     * balances — while the bounded metadata marks the observation
     * incomplete. The footage alone cannot make that distinction. */
    c30e_cctv_capture_test_reset();
    {
        c30e_cctv_capture_config full_cfg;
        enabled_config(&full_cfg, 1024);
        ctx = NULL;
        c30e_cctv_capture_context_init(&ctx, &full_cfg);
        CHECK(ctx != NULL, "full-plan clock-failure context");
        CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK,
                 "begin");
        c30e_cctv_capture_test_fail_clock(1);
        static scen_plan plan;
        scen_reset(&plan);
        plan.identity_task_id =
            c30e_cctv_capture_get_identity(ctx)->task_id;
        CHECK(scen_lifecycle_open(ctx, &plan) == 0, "lifecycle open");
        c30e_cctv_capture_handle df = {0};
        CHECK(scen_full_forward(ctx, &plan, 17, C30E_PHASE_PREFILL, &df) ==
                  0,
              "complete forward under clock failure");
        CHECK(scen_lifecycle_terminal(ctx, &plan) == 0,
              "lifecycle terminal");
        c30e_cctv_capture_test_fail_clock(0);
        CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
                 C30E_CCTV_CAPTURE_OK,
                 "finalize full-plan clock-failure run");
        CHECK_EQ(ev->event_count, 366,
                 "computational completion is genuine");
        CHECK_EQ(ev->final_stats.collected, 366,
                 "all planned records collected");
        CHECK_EQ(ev->final_stats.lost, 0, "no records lost");
        CHECK(verify_equations(&ev->final_stats) == 0,
              "equations balance");
        CHECK_EQ(ev->scope.timing_unavailable, 1,
                 "observation incomplete despite computational completion");
        CHECK_EQ(ev->scope.observation_failure, 1,
                 "observation failure flag");
        CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
                 "structural closure preserved");
        CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
                 "no recorder-side quality degradation");
        c30e_cctv_capture_evidence_release(ev);
        (void)c30e_cctv_capture_context_destroy(&ctx);
    }

    /* Scenario E: emission refusal closes the window as a failure-driven
     * closure: no further forward is admitted, the loss is unexpected and
     * capture quality records the degradation. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "refusal context");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_test_fail_operations(
        C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_EMISSION_LOSS, "refusal injected");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f1),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "failure-driven closure admits no further forward");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize refusal run");
    CHECK_EQ(ev->event_count, 0, "the refused record emitted nothing");
    CHECK_EQ(ev->scope.disposition,
             C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "refusal closure disposition");
    CHECK_EQ(ev->scope.unexpected_loss, 1, "loss is unexpected");
    CHECK_EQ(ev->scope.observation_failure, 1, "failure explicit");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "capture quality records the degradation");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    return 0;
}

/* ---- E2.3c1-A-R3 t33: pre-admission lifecycle reservation (R2-F01) --
 * The bounded computational profile can be neither admitted nor continued
 * when earlier lifecycle emissions have compromised its reserved capacity.
 * Focused regressions for the two independently reproduced counterexamples
 * and the surrounding guarantees:
 *   A. excess lifecycle emissions before first-forward admission are
 *      refused explicitly, without fabricated recorder loss, while the
 *      legitimate request terminal remains emittable in legacy mode;
 *   B. a near-full ring before attempted typed admission is refused
 *      explicitly, without fabricated recorder loss;
 *   C. the legitimate request terminal capacity is preserved across a
 *      valid maximum two-forward execution;
 *   D. valid maximum two-forward execution and cancellation remain
 *      unchanged under the admission precondition;
 *   E. accepted legacy lifecycle-only behavior (no admitted forward) is
 *      unchanged.
 * The bounded-profile qualification remains bound to the approved
 * 1,024/1,023 profile; smaller-ring typed runs (t24, t29 control 5) are
 * explicit degraded-mode semantics and are never presented as qualified
 * instances of the approved bounded profile. */
static int t33_pre_admission_lifecycle_reservation(void) {
    /* Scenario A: excess lifecycle emissions before admission. */
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "excess-lifecycle context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    for (int i = 0; i < 4; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "pre-forward lifecycle accepted");
    c30e_cctv_capture_handle f = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "typed admission refused on compromised reservation");
    CHECK_EQ(f.token, 0, "no handle fabricated by the refusal");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "the profile can be neither admitted nor continued");
    /* The legitimate request terminal remains emittable: the context
     * stays in accepted legacy lifecycle-only mode. */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK,
             "legitimate request terminal remains emittable");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize excess-lifecycle run");
    CHECK_EQ(ev->event_count, 5, "only the accepted legacy records emitted");
    CHECK_EQ(ev->emission_loss, 0, "refusal fabricates no emission loss");
    CHECK_EQ(ev->sink_overflow, 0, "no sink overflow");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "refusal is not unexpected loss");
    CHECK_EQ(ev->scope.observation_failure, 0,
             "refusal is not an observation failure");
    CHECK_EQ(ev->scope.scope_opened, 0, "the detailed window never opened");
    CHECK_EQ(ev->scope.selected_forward_count, 0, "no forward selected");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
             "capture quality undegraded");
    CHECK_EQ(ev->final_stats.attempted, 5, "attempted accounting");
    CHECK_EQ(ev->final_stats.lost, 0, "no records lost");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario B: near-full ring before attempted typed admission. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "near-full-ring context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    for (int i = 0; i < 1022; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "near-full-ring lifecycle accepted");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "typed admission refused on the near-full ring");
    CHECK_EQ(f.token, 0, "no handle fabricated by the refusal");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize near-full-ring run");
    CHECK_EQ(ev->event_count, 1022, "all accepted records drained");
    CHECK_EQ(ev->emission_loss, 0, "refusal fabricates no emission loss");
    CHECK_EQ(ev->sink_overflow, 0, "no sink overflow");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "refusal is not unexpected loss");
    CHECK_EQ(ev->scope.observation_failure, 0,
             "refusal is not an observation failure");
    CHECK_EQ(ev->scope.scope_opened, 0, "the detailed window never opened");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
             "capture quality undegraded");
    CHECK_EQ(ev->final_stats.lost, 0, "no records lost");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario C: legitimate request terminal capacity across a valid
     * maximum two-forward execution (2 pre-forward + 1 terminal = the
     * reserved three records; the post-admission cap then holds). */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "terminal-capacity context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    static scen_plan plan;
    scen_reset(&plan);
    plan.identity_task_id = c30e_cctv_capture_get_identity(ctx)->task_id;
    CHECK(scen_lifecycle_open(ctx, &plan) == 0, "lifecycle open");
    c30e_cctv_capture_handle c1 = {0}, c2 = {0};
    CHECK(scen_full_forward(ctx, &plan, 32, C30E_PHASE_PREFILL, &c1) == 0,
          "first full forward");
    CHECK(scen_full_forward(ctx, &plan, 1, C30E_PHASE_DECODE, &c2) == 0,
          "second full forward");
    CHECK(scen_lifecycle_terminal(ctx, &plan) == 0,
          "legitimate request terminal emittable within the reservation");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "the post-admission cap holds at the reservation");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize terminal-capacity run");
    CHECK_EQ(ev->event_count, 729, "726 computational + 3 lifecycle");
    CHECK_EQ(ev->emission_loss, 0, "no emission loss");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "clean quality");
    CHECK_EQ(ev->scope.selected_forward_count, 2, "two forwards selected");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "clean structural closure");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario D: valid cancellation under the admission precondition. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "cancellation context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    scen_reset(&plan);
    plan.identity_task_id = c30e_cctv_capture_get_identity(ctx)->task_id;
    CHECK(scen_lifecycle_open(ctx, &plan) == 0, "lifecycle open");
    CHECK(scen_full_forward(ctx, &plan, 32, C30E_PHASE_PREFILL, &c1) == 0,
          "first full forward");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &c2),
             C30E_CCTV_CAPTURE_OK, "second forward admitted");
    c30e_cctv_capture_handle cl = {0}, ca = {0};
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, c2, C30E_CAPTURE_LAYER,
                                              3, &cl),
             C30E_CCTV_CAPTURE_OK, "open layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, cl,
                                              C30E_CAPTURE_ATTENTION, 3,
                                              &ca),
             C30E_CCTV_CAPTURE_OK, "open operation");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, c2),
             C30E_CCTV_CAPTURE_OK, "cancellation under the precondition");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize cancellation run");
    /* 2 lifecycle + 363 first forward + (3 begins + 3 cancelled) */
    CHECK_EQ(ev->event_count, 371, "cancellation terminals drained");
    CHECK_EQ(ev->emission_loss, 0, "no emission loss");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "cancellation is not loss");
    CHECK_EQ(ev->scope.disposition,
             C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "cancellation closure explicit");
    int b = 0, e = 0, c = 0, k = 0;
    task_state_census(ev, ca.token, &b, &e, &c, &k);
    CHECK_EQ(k, 1, "open operation cancelled once");
    CHECK_EQ(c, 0, "no fabricated completion");
    task_state_census(ev, c1.token, &b, &e, &c, &k);
    CHECK_EQ(c, 1, "completed forward keeps its completion");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Scenario E: accepted legacy lifecycle-only behavior unchanged. */
    c30e_cctv_capture_test_reset();
    {
        c30e_cctv_capture_config legacy_cfg;
        enabled_config(&legacy_cfg, 64);
        ctx = NULL;
        c30e_cctv_capture_context_init(&ctx, &legacy_cfg);
        CHECK(ctx != NULL, "legacy context allocated");
        CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK,
                 "begin");
        for (int i = 0; i < 10; i++)
            CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                       C30E_TASK_COMPLETED),
                     C30E_CCTV_CAPTURE_OK,
                     "legacy lifecycle-only emissions unchanged");
        CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
                 C30E_CCTV_CAPTURE_OK, "finalize legacy run");
        CHECK_EQ(ev->event_count, 10, "legacy records drained");
        CHECK_EQ(ev->emission_loss, 0, "no loss invented");
        CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK,
                 "clean quality");
        CHECK_EQ(ev->scope.scope_opened, 0, "no typed profile engaged");
        CHECK(verify_equations(&ev->final_stats) == 0,
              "equations balance");
        c30e_cctv_capture_evidence_release(ev);
        (void)c30e_cctv_capture_context_destroy(&ctx);
    }
    c30e_cctv_capture_test_reset();
    return 0;
}

/* ---- E2.3c1-A-R4 t34: bounded lifecycle transition matrix (R3-F01) --
 * Rather than two individual regressions, this bounded matrix covers the
 * lifecycle transition space: pre-admission counts 0, 1, 2, 3, 4 and
 * near-capacity; valid and duplicate lifecycle states (including
 * CANCELLED as a terminal outcome); post-admission interleavings;
 * completion; cancellation; repeated terminal attempts; and attempts to
 * admit forwards after terminal emission. The invariant demonstrated in
 * every admitted row: no accepted typed sequence can consume the
 * legitimate terminal reservation incorrectly — nonterminal records are
 * capped at the two reserved slots, the terminal record (COMPLETED/
 * CANCELLED) is emittable exactly once and stays emittable through
 * completion or cancellation, and no forward is admitted after the
 * terminal. Legacy lifecycle-only behavior (no admitted forward) is
 * unchanged. Explicit refusals fabricate no recorder loss. */
static int t34_lifecycle_transition_matrix(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = NULL;
    c30e_cctv_capture_handle f = {0};

    /* Row A: pre-admission count 0; post-admission interleavings with an
     * open forward; the two nonterminal slots fill during computation;
     * the third nonterminal attempt is refused (the terminal slot is
     * protected); the terminal is emittable; a repeated terminal, a
     * post-terminal nonterminal record and a post-terminal forward are
     * all refused; the open forward still closes (closures are not
     * admissions). */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row A context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_OK, "row A forward admitted at count 0");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "row A nonterminal 1 during computation");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "row A nonterminal 2 during computation");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row A nonterminal 3 refused; terminal slot protected");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "row A terminal emittable");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "row A repeated terminal refused");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row A post-terminal nonterminal refused");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
             C30E_CCTV_CAPTURE_OK, "row A open forward still closes");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row A no forward admitted after the terminal");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row A finalize");
    CHECK_EQ(ev->event_count, 6, "row A records");
    CHECK_EQ(ev->emission_loss, 0, "row A no loss");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "row A quality");
    CHECK(verify_equations(&ev->final_stats) == 0, "row A equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row B: pre-admission count 1 (CREATED); admitted; terminal intact. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row B context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "row B CREATED");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_OK, "row B forward admitted at count 1");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
             C30E_CCTV_CAPTURE_OK, "row B forward completes");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "row B terminal emittable");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row B finalize");
    CHECK_EQ(ev->event_count, 5, "row B records");
    CHECK_EQ(ev->emission_loss, 0, "row B no loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "row B equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row C: pre-admission count 2 (canonical CREATED+BEGIN); admitted;
     * post-admission nonterminal refused; terminal exact-once. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row C context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "row C CREATED");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "row C BEGIN");
    f = (c30e_cctv_capture_handle){0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_OK, "row C forward admitted at count 2");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
             C30E_CCTV_CAPTURE_OK, "row C forward completes");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row C post-admission nonterminal refused");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "row C terminal emittable");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "row C repeated terminal refused");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row C finalize");
    CHECK_EQ(ev->event_count, 6, "row C records");
    CHECK_EQ(ev->emission_loss, 0, "row C no loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "row C equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row D: pre-admission count 3 (duplicate BEGIN — the R3-F01 CE1
     * sequence); admission refused; the legacy request terminal remains
     * emittable; no fabricated loss. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row D context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "row D CREATED");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "row D BEGIN");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "row D duplicate BEGIN (legacy)");
    f = (c30e_cctv_capture_handle){0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row D admission refused on compromised reservation");
    CHECK_EQ(f.token, 0, "row D no handle fabricated");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK,
             "row D legacy request terminal remains emittable");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row D finalize");
    CHECK_EQ(ev->event_count, 4, "row D records");
    CHECK_EQ(ev->emission_loss, 0, "row D no loss fabricated");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "row D refusal is not loss");
    CHECK_EQ(ev->scope.observation_failure, 0, "row D refusal is not failure");
    CHECK_EQ(ev->scope.scope_opened, 0, "row D window never opened");
    CHECK(verify_equations(&ev->final_stats) == 0, "row D equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row E: pre-admission count 4; admission refused. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row E context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    for (int i = 0; i < 4; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_CREATED),
                 C30E_CCTV_CAPTURE_OK, "row E legacy emission");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row E admission refused at count 4");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row E finalize");
    CHECK_EQ(ev->event_count, 4, "row E records");
    CHECK_EQ(ev->emission_loss, 0, "row E no loss fabricated");
    CHECK(verify_equations(&ev->final_stats) == 0, "row E equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row F: near-capacity pre-admission sequence (1,022 terminal records
     * on the 1,023-usable profile); admission refused; the context stays
     * legacy and no loss is fabricated. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row F context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    for (int i = 0; i < 1022; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "row F near-capacity emission");
    f = (c30e_cctv_capture_handle){0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row F admission refused on the near-full ring");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row F finalize");
    CHECK_EQ(ev->event_count, 1022, "row F records");
    CHECK_EQ(ev->emission_loss, 0, "row F no loss fabricated");
    CHECK_EQ(ev->sink_overflow, 0, "row F no overflow");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "row F quality");
    CHECK(verify_equations(&ev->final_stats) == 0, "row F equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row G: a request terminal emitted before admission (CREATED, BEGIN,
     * COMPLETED); the observation window is already closed by the genuine
     * terminal; admission refused. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row G context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "row G CREATED");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "row G BEGIN");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "row G terminal before admission");
    f = (c30e_cctv_capture_handle){0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row G no admission after a genuine terminal");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row G finalize");
    CHECK_EQ(ev->event_count, 3, "row G records");
    CHECK_EQ(ev->emission_loss, 0, "row G no loss fabricated");
    CHECK(verify_equations(&ev->final_stats) == 0, "row G equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row H: a cancelled request terminal before admission (CANCELLED is a
     * terminal outcome); no computational forward is admitted for a
     * cancelled request. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row H context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "row H CREATED");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CANCELLED),
             C30E_CCTV_CAPTURE_OK, "row H cancelled request terminal");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row H no admission for a cancelled request");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row H finalize");
    CHECK_EQ(ev->event_count, 2, "row H records");
    CHECK_EQ(ev->emission_loss, 0, "row H no loss fabricated");
    CHECK(verify_equations(&ev->final_stats) == 0, "row H equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row I: the corrected R3-F01 CE2 sequence: two proper records,
     * admission, a duplicate nonterminal during computation refused, the
     * forward completes, and the legitimate request terminal remains
     * emittable through completion. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row I context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "row I CREATED");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "row I BEGIN");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_OK, "row I forward admitted");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row I duplicate BEGIN refused during computation");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
             C30E_CCTV_CAPTURE_OK, "row I forward completes");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK,
             "row I terminal emittable through completion");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row I finalize");
    CHECK_EQ(ev->event_count, 6, "row I records");
    CHECK_EQ(ev->emission_loss, 0, "row I no loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "row I equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row J: cancellation retains the terminal reservation: the request
     * terminal stays emittable after the computational window was closed
     * by cancellation; repeated and post-terminal records are refused. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row J context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "row J CREATED");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "row J BEGIN");
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE,
                                             &f),
             C30E_CCTV_CAPTURE_OK, "row J forward admitted");
    {
        c30e_cctv_capture_handle jl = {0};
        CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, f,
                                                  C30E_CAPTURE_LAYER, 3,
                                                  &jl),
                 C30E_CCTV_CAPTURE_OK, "row J open layer");
        CHECK_EQ(c30e_cctv_capture_envelope_abort(ctx, f),
                 C30E_CCTV_CAPTURE_OK, "row J cancellation closes subtree");
    }
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK,
             "row J terminal emittable through cancellation");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "row J repeated terminal refused");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row J finalize");
    CHECK_EQ(ev->event_count, 7, "row J records");
    CHECK_EQ(ev->emission_loss, 0, "row J no loss");
    CHECK_EQ(ev->scope.disposition,
             C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "row J cancellation closure explicit");
    CHECK_EQ(ev->scope.unexpected_loss, 0, "row J cancellation is not loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "row J equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row K: accepted legacy lifecycle-only behavior (no admitted
     * forward) is unchanged: emissions beyond the reservation are accepted
     * in legacy mode. */
    c30e_cctv_capture_test_reset();
    ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "row K context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    for (int i = 0; i < 10; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "row K legacy terminal emission");
    for (int i = 0; i < 5; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
                 C30E_CCTV_CAPTURE_OK, "row K legacy nonterminal emission");
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "row K finalize");
    CHECK_EQ(ev->event_count, 15, "row K records");
    CHECK_EQ(ev->emission_loss, 0, "row K no loss");
    CHECK_EQ(ev->scope.scope_opened, 0, "row K no typed profile engaged");
    CHECK(verify_equations(&ev->final_stats) == 0, "row K equations");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Row L: the canonical maximum two-forward execution with the valid
     * lifecycle ordering preserves the approved budget: 726 computational
     * + 3 lifecycle records, the terminal emitted exactly once, clean
     * closure. */
    c30e_cctv_capture_test_reset();
    {
        static scen_plan plan;
        scen_reset(&plan);
        ctx = NULL;
        c30e_cctv_capture_context_init(&ctx, &cfg);
        CHECK(ctx != NULL, "row L context allocated");
        CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK,
                 "begin");
        plan.identity_task_id =
            c30e_cctv_capture_get_identity(ctx)->task_id;
        CHECK(scen_lifecycle_open(ctx, &plan) == 0, "row L lifecycle open");
        c30e_cctv_capture_handle l1 = {0}, l2 = {0};
        CHECK(scen_full_forward(ctx, &plan, 32, C30E_PHASE_PREFILL,
                                &l1) == 0, "row L first forward");
        CHECK(scen_full_forward(ctx, &plan, 1, C30E_PHASE_DECODE,
                                &l2) == 0, "row L second forward");
        CHECK(scen_lifecycle_terminal(ctx, &plan) == 0,
              "row L terminal within the reservation");
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "row L repeated terminal refused");
        CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev),
                 C30E_CCTV_CAPTURE_OK, "row L finalize");
        CHECK_EQ(ev->event_count, 729,
                 "row L 726 computational + 3 lifecycle");
        CHECK_EQ(ev->emission_loss, 0, "row L no loss");
        CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "row L quality");
        CHECK_EQ(ev->scope.selected_forward_count, 2, "row L two forwards");
        CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
                 "row L clean closure");
        int b = 0, e = 0, c = 0, k = 0;
        task_state_census(ev, plan.identity_task_id, &b, &e, &c, &k);
        CHECK_EQ(c, 1, "row L terminal emitted exactly once");
        CHECK_EQ(k, 0, "row L no cancellation in the canonical run");
        CHECK(verify_equations(&ev->final_stats) == 0,
              "row L equations balance");
        c30e_cctv_capture_evidence_release(ev);
        (void)c30e_cctv_capture_context_destroy(&ctx);
    }
    c30e_cctv_capture_test_reset();
    return 0;
}

/* ---------------------------------------------------------------------------
 * E2.3c1-M0: focused model-free GPU sub-scope fixtures (t35-t45).
 * All capture execution is model-free and uses the unchanged accepted
 * recorder and validator. GPU facts are synthetic scenario inputs; no
 * Metal device, backend call or model inference is involved or claimed.
 * ------------------------------------------------------------------------ */

static void gpu_facts_happy(c30e_cctv_gpu_command_facts *f, uint8_t kind,
                            uint64_t units) {
    memset(f, 0, sizeof(*f));
    f->kind = kind;
    f->submission = C30E_GPU_SUBMISSION_SUBMITTED;
    f->observed_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f->effective_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f->publication = C30E_GPU_PUBLICATION_PUBLISHED;
    f->refusal = C30E_GPU_REFUSAL_NONE;
    f->encoded = 1;
    f->layer = 0;
    f->dispatch_count = 1;
    /* E2.3c1-M0R (M0-F01): a submitted dispatch has no zero-sized axis;
     * the happy fixture describes a valid 1+1+1 dispatch geometry. */
    f->grid_x = 64;
    f->grid_y = 1;
    f->grid_z = 1;
    f->threadgroup_x = 128;
    f->threadgroup_y = 1;
    f->threadgroup_z = 1;
    f->covered_units = units;
    f->host_encode_ns = 1000;
    f->host_commit_ns = 2000;
    f->host_completed_ns = 3000;
}

static void gpu_facts_refused(c30e_cctv_gpu_command_facts *f,
                              uint8_t refusal) {
    memset(f, 0, sizeof(*f));
    f->kind = C30E_GPU_COMMAND_GEMV;
    f->submission = C30E_GPU_SUBMISSION_NOT_SUBMITTED;
    f->refusal = refusal;
    f->publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    f->layer = 0;
    f->dispatch_count = 1;
    f->threadgroup_x = 128;
}

typedef struct {
    c30e_cctv_capture *ctx;
    c30e_cctv_capture_handle fwd, layer, moe;
    uint64_t identity_task;
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t forward_id;
} gpu_env;

/* Open an active typed context with the GPU profile admitted (cap given),
 * the request lifecycle opened and one prefill forward with an open
 * layer-0 whole-MoE envelope ready as a GPU parent. Event total at return:
 * 5 (two lifecycle records + three envelope BEGINs). */
static int gpu_env_open(gpu_env *e, uint32_t cap) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();
    e->ctx = NULL;
    c30e_cctv_capture_context_init(&e->ctx, &cfg);
    if (!e->ctx) return -1;
    if (c30e_cctv_capture_begin(e->ctx) != C30E_CCTV_CAPTURE_OK) return -2;
    const c30e_cctv_capture_identity *id =
        c30e_cctv_capture_get_identity(e->ctx);
    if (!id) return -3;
    e->identity_task = id->task_id;
    memcpy(e->request_id, id->request_id, sizeof(e->request_id));
    e->forward_id = id->forward_id;
    if (c30e_cctv_capture_emit_task_state(e->ctx, C30E_TASK_CREATED) !=
        C30E_CCTV_CAPTURE_OK) return -4;
    if (c30e_cctv_capture_emit_task_state(e->ctx, C30E_TASK_BEGIN) !=
        C30E_CCTV_CAPTURE_OK) return -5;
    if (c30e_cctv_capture_gpu_profile_admit(e->ctx, cap, 7, 3) !=
        C30E_CCTV_CAPTURE_OK) return -6;
    if (c30e_cctv_capture_forward_begin(e->ctx, 17, C30E_PHASE_PREFILL,
                                        &e->fwd) !=
        C30E_CCTV_CAPTURE_OK) return -7;
    if (c30e_cctv_capture_envelope_begin(e->ctx, e->fwd, C30E_CAPTURE_LAYER,
                                         0, &e->layer) !=
        C30E_CCTV_CAPTURE_OK) return -8;
    if (c30e_cctv_capture_envelope_begin(e->ctx, e->layer, C30E_CAPTURE_MOE,
                                         0, &e->moe) !=
        C30E_CCTV_CAPTURE_OK) return -9;
    return 0;
}

static int gpu_close_request(c30e_cctv_capture *ctx, gpu_env *e) {
    if (c30e_cctv_capture_envelope_end(ctx, e->moe) !=
        C30E_CCTV_CAPTURE_OK) return -1;
    if (c30e_cctv_capture_envelope_end(ctx, e->layer) !=
        C30E_CCTV_CAPTURE_OK) return -2;
    if (c30e_cctv_capture_envelope_end(ctx, e->fwd) !=
        C30E_CCTV_CAPTURE_OK) return -3;
    if (c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED) !=
        C30E_CCTV_CAPTURE_OK) return -4;
    return 0;
}

static size_t gpu_footage_count(const c30e_cctv_evidence *ev) {
    size_t n = 0;
    for (size_t i = 0; i < ev->event_count; i++)
        if (ev->events[i].hdr.event_family == C30E_EV_GPU) n++;
    return n;
}

/* t35: explicit opt-in admission, domain validation, one-time admission,
 * CPU-only isolation and runtime-OFF noninterference. */
static int t35_gpu_profile_admission(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_gpu_command_facts f;
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    c30e_cctv_gpu_token tok;
    memset(&tok, 0, sizeof(tok));
    /* Without admission every GPU constructor is refused (no recorder
     * call, no fabricated loss); the accepted CPU flow is untouched. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(
                 ctx, (c30e_cctv_capture_handle){0}, &f, &tok),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "result requires admission");
    CHECK_EQ(tok.command_id, 0u, "no token without admission");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 ctx, &tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "disposition requires admission");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 0, 7, 3),
             C30E_CCTV_CAPTURE_INVALID_STATE, "cap zero refused");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 17, 7, 3),
             C30E_CCTV_CAPTURE_INVALID_STATE, "cap above max refused");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 0, 3),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero device refused");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 0),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero queue refused");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_OK, "admit");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "admission is one-time");
    c30e_cctv_gpu_scope scope;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &scope),
             C30E_CCTV_CAPTURE_OK, "scope getter");
    CHECK_EQ(scope.version, 2u, "scope version");
    CHECK_EQ(scope.admitted, 1u, "admitted flag");
    CHECK_EQ(scope.cap_per_forward, 16u, "cap recorded");
    CHECK_EQ(scope.device_id, 7u, "device identity");
    CHECK_EQ(scope.queue_id, 3u, "queue identity");
    CHECK_EQ(scope.gpu_events_emitted, 0u, "no events without commands");
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* CPU-only isolation: a context that never admits runs the accepted
     * lifecycle+forward flow with zero GPU events and unchanged quality. */
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin2");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "created");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "begin record");
    c30e_cctv_capture_handle fh = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 17, C30E_PHASE_PREFILL,
                                             &fh),
             C30E_CCTV_CAPTURE_OK, "cpu forward");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, fh),
             C30E_CCTV_CAPTURE_OK, "cpu forward end");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "terminal");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "cpu finalize");
    (void)c30e_cctv_capture_context_destroy(&ctx);
    CHECK_EQ(ev->event_count, 6u, "cpu-only footage unchanged");
    CHECK_EQ(gpu_footage_count(ev), 0u, "no GPU events without admission");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "cpu quality");
    c30e_cctv_capture_evidence_release(ev);

    /* Runtime-OFF: the shared disabled context refuses every GPU
     * constructor without touching the recorder. */
    c30e_cctv_capture_test_reset();
    cfg.runtime_tier = C30E_CCTV_TIER_OFF;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx == NULL || ctx != NULL, "context init");
    CHECK(c30e_cctv_capture_is_runtime_enabled() == 0, "recorder stays OFF");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_DISABLED, "admit disabled");
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(ctx, (c30e_cctv_capture_handle){0},
                                                  &f, &tok),
             C30E_CCTV_CAPTURE_DISABLED, "result disabled");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 ctx, &tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_DISABLED, "disposition disabled");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &scope),
             C30E_CCTV_CAPTURE_DISABLED, "scope disabled");
    CHECK_EQ(c30e_cctv_capture_is_runtime_enabled(), 0, "still OFF");
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t36: successful GPU command lifecycle and exact footage semantics. */
static int t36_gpu_command_lifecycle(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    c30e_cctv_gpu_token tok;
    memset(&tok, 0, sizeof(tok));
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "command result");
    CHECK(tok.command_id != 0, "command token nonzero");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "settlement");
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    c30e_cctv_gpu_scope scope;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &scope),
             C30E_CCTV_CAPTURE_OK, "scope getter");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    CHECK_EQ(ev->event_count, 17u, "5 open + 5 command + 6 close + terminal");
    CHECK_EQ(gpu_footage_count(ev), 5u, "five GPU events");
    CHECK_EQ(scope.commands_admitted[0], 1u, "one admitted command");
    CHECK_EQ(scope.gpu_events_emitted, 5u, "five GPU events in metadata");
    CHECK_EQ(scope.commands_settled, 1u, "settled once");
    /* E2.3c1-M0R2 (obligation 2): the owning forward's end explicitly
     * closes GPU admission (below cap: normal FORWARD closure,
     * distinguishable from cap closure and observation failure), and the
     * finalized settlement scope is COMPLETE within the explicitly
     * declared per-forward observation scope — a finalized GPU scope
     * never remains OPEN. */
    CHECK_EQ(scope.closure[0], C30E_GPU_CLOSURE_COMPLETE,
             "complete within declared observation scope");
    CHECK_EQ(scope.admission_closed[0], C30E_GPU_ADMISSION_FORWARD_CLOSED,
             "forward end closed admission (below cap)");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "quality");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    /* Exact footage semantics: state chain, identity consistency,
     * allowlisted label, unavailable device interval facts zeroed. */
    size_t seen = 0;
    uint64_t chain_task_id = 0;
    static const uint8_t chain[5] = {
        C30E_GPU_ENCODE, C30E_GPU_COMMIT, C30E_GPU_COMPLETED,
        C30E_GPU_PUBLISHED, C30E_GPU_CONSUMED};
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event_header *h = &ev->events[i].hdr;
        if (h->event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        CHECK(seen < 5u, "exactly five GPU records");
        CHECK_EQ(g->gpu_state, chain[seen], "chain order");
        CHECK_EQ(g->device_id, 7u, "device identity nonzero");
        CHECK_EQ(g->queue_id, 3u, "queue identity nonzero");
        CHECK(g->command_id != 0, "command identity nonzero");
        CHECK_EQ(g->command_id, g->encoder_id, "one encoder per command");
        CHECK_EQ(g->dispatch_id, 1u, "command-level dispatch identity");
        /* E2.3c1-M0R (M0-F03): the settlement token is context-bound and
         * is no longer the footage task identity; the command's records
         * still carry exactly one nonzero adapter task identity, distinct
         * from the envelope handles. */
        CHECK(h->task_id != 0, "command task identity nonzero");
        CHECK(h->task_id != e.fwd.token && h->task_id != e.layer.token &&
              h->task_id != e.moe.token, "command identity distinct");
        if (seen == 0) chain_task_id = h->task_id;
        CHECK_EQ(h->task_id, chain_task_id, "one identity across the chain");
        CHECK_EQ(h->parent_task_id, e.moe.token, "parent ownership");
        CHECK_EQ(h->forward_id, e.forward_id, "forward identity");
        CHECK_EQ(h->observation_grade, C30E_GRADE_DIRECT, "direct grade");
        CHECK_EQ(h->validity_flags, 1u, "validity baseline");
        CHECK(memcmp(h->request_id, e.request_id,
                     sizeof(e.request_id)) == 0, "request identity");
        CHECK(strcmp(g->pipeline_label, "iq2_xxs_gemv") == 0,
              "allowlisted pipeline label");
        CHECK_EQ(g->covered_units, 100u, "covered units");
        CHECK_EQ(g->gpu_time_valid, 0u, "device interval never valid");
        CHECK_EQ(g->gpu_start_ns, 0u, "device start unavailable");
        CHECK_EQ(g->gpu_end_ns, 0u, "device end unavailable");
        CHECK_EQ(g->host_scheduled_ns, 0u, "scheduled unavailable");
        CHECK_EQ(g->pipeline_hash, 0u, "hash unavailable");
        CHECK_EQ(g->clock_error_ns, 0u, "no clock error claimed");
        CHECK_EQ(g->refusal_reason, C30E_GPU_REFUSAL_NONE, "no refusal");
        seen++;
    }
    CHECK_EQ(seen, 5u, "all five GPU records scanned");
    /* Per-stage observation timestamps: each record carries its own
     * stage only; the consumption record carries the adapter-clock
     * boundary instant; recorder reservation timestamps stay in headers. */
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        if (g->gpu_state == C30E_GPU_ENCODE) {
            CHECK_EQ(g->host_encode_ns, 1000u, "encode observation time");
            CHECK_EQ(g->host_commit_ns, 0u, "other stages zero");
        } else if (g->gpu_state == C30E_GPU_COMMIT) {
            CHECK_EQ(g->host_commit_ns, 2000u, "commit observation time");
        } else if (g->gpu_state == C30E_GPU_COMPLETED) {
            CHECK_EQ(g->host_completed_ns, 3000u, "completed observation time");
        } else if (g->gpu_state == C30E_GPU_CONSUMED) {
            CHECK(g->host_consumed_ns != 0, "consumption boundary instant");
        }
    }
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t37: refused, failed, unknown and malformed command facts. */
static int t37_gpu_refusal_error_malformed(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token tok;
    memset(&tok, 0, sizeof(tok));
    /* E2.3c1-M0R2 (obligation 3): the production refusal taxonomy
     * excludes the fixture-only TEST_INJECTED marker. */
    static const uint8_t refusals[5] = {
        C30E_GPU_REFUSAL_ADMISSION, C30E_GPU_REFUSAL_ARGUMENT,
        C30E_GPU_REFUSAL_RESOLVE, C30E_GPU_REFUSAL_RESOURCE,
        C30E_GPU_REFUSAL_ENCODE};
    for (unsigned r = 0; r < 5; r++) {
        gpu_facts_refused(&f, refusals[r]);
        CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
                 C30E_CCTV_CAPTURE_OK, "refused command");
        CHECK(tok.command_id != 0, "refused command token");
        /* A refused command has no settlement obligation. */
        CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                     e.ctx, &tok, 1, C30E_GPU_DISPOSITION_CONSUMED),
                 C30E_CCTV_CAPTURE_UNSUPPORTED, "no obligation token");
    }
    /* The fixture-only test-injected refusal reason is rejected through
     * the production entry point (M0R2 obligation 3). */
    gpu_facts_refused(&f, C30E_GPU_REFUSAL_TEST_INJECTED);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "fixture-only refusal reason rejected");
    /* Submitted, error terminal: ENCODE, COMMIT, ERROR; never published. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_ERROR;
    f.effective_terminal = C30E_GPU_TERMINAL_ERROR;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "error command");
    /* Other terminal: explicitly incomplete, no fabricated terminal.
     * E2.3c1-M0R (M0-F01): a completion timestamp exists only for an
     * observed COMPLETED/ERROR boundary, so it stays explicitly
     * unavailable here. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_OTHER;
    f.effective_terminal = C30E_GPU_TERMINAL_OTHER;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    f.host_completed_ns = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "other-terminal command");
    /* Unknown submission: nothing may be emitted; incomplete metadata.
     * Non-contradictory facts only (an unknown outcome stays explicitly
     * incomplete; it is never translated into completion or error).
     * E2.3c1-M0R (M0-F01): the covered units remain known (the E1 v2
     * matrix requires them for a submission-unknown command). */
    uint64_t events_before_gpu = 0;
    {
        c30e_cctv_gpu_scope s0;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s0),
                 C30E_CCTV_CAPTURE_OK, "scope pre-unknown");
        events_before_gpu = s0.gpu_events_emitted;
    }
    memset(&f, 0, sizeof(f));
    f.kind = C30E_GPU_COMMAND_GEMV;
    f.submission = C30E_GPU_SUBMISSION_UNKNOWN;
    f.publication = C30E_GPU_PUBLICATION_UNKNOWN;
    f.refusal = C30E_GPU_REFUSAL_NONE;
    f.layer = 0;
    f.dispatch_count = 1;
    f.covered_units = 100;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "unknown submission accepted as incomplete");
    {
        c30e_cctv_gpu_scope s1;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s1),
                 C30E_CCTV_CAPTURE_OK, "scope post-unknown");
        CHECK_EQ(s1.gpu_events_emitted, events_before_gpu,
                 "unknown submission emitted nothing");
        CHECK_EQ(s1.commands_incomplete, 2u, "other-terminal + unknown recorded");
        CHECK_EQ(s1.commands_closed_unpublished, 8u,
                 "5 refused + error + other + unknown closed unpublished");
    }
    /* Malformed facts: every violation is refused before any emission. */
    c30e_cctv_gpu_scope before;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &before),
             C30E_CCTV_CAPTURE_OK, "scope before malformed");
    struct { int field; uint64_t value; } bad[] = {
        {0, 0}, {0, 4}, {1, 3}, {2, 4}, {3, 4}, {4, 3}, {5, 8}, {6, 2},
        {7, 2}, {8, 40}, {9, 0}, {9, 513}
    };
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
        uint8_t *base = (uint8_t *)&f;
        /* field indexes: 0 kind(1B at 0), 1 submission, 2 observed,
         * 3 effective, 4 publication, 5 refusal, 6 injected, 7 encoded,
         * 8 layer(u32), 9 dispatch... encode malformed via direct sets */
        switch (bad[i].field) {
        case 0: f.kind = (uint8_t)bad[i].value; break;
        case 1: f.submission = (uint8_t)bad[i].value; break;
        case 2: f.observed_terminal = (uint8_t)bad[i].value; break;
        case 3: f.effective_terminal = (uint8_t)bad[i].value; break;
        case 4: f.publication = (uint8_t)bad[i].value; break;
        case 5: f.refusal = (uint8_t)bad[i].value; break;
        case 6: f.injected = (uint8_t)bad[i].value; break;
        case 7: f.encoded = (uint8_t)bad[i].value; break;
        case 8: f.layer = (uint32_t)bad[i].value; break;
        default: f.dispatch_count = (uint32_t)bad[i].value; break;
        }
        (void)base;
        CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
                 C30E_CCTV_CAPTURE_INVALID_STATE, "malformed fact refused");
        CHECK_EQ(tok.command_id, 0u, "no token for malformed facts");
    }
    /* Cross-fact contradictions. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.refusal = C30E_GPU_REFUSAL_RESOLVE;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "submitted+refusal refused");
    gpu_facts_refused(&f, C30E_GPU_REFUSAL_NONE);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "not-submitted+none refused");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.effective_terminal = C30E_GPU_TERMINAL_ERROR;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "published+error refused");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 0);
    f.covered_units = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "published-zero-units refused");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.host_encode_ns = 5000;   /* encode after commit */
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "timestamp order refused");
    /* Parent ownership: stale parent and layer mismatch. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(
                 e.ctx, (c30e_cctv_capture_handle){0xDEAD}, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "stale parent refused");
    f.layer = 5;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "layer mismatch refused");
    {
        c30e_cctv_gpu_scope after;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &after),
                 C30E_CCTV_CAPTURE_OK, "scope after malformed");
        CHECK_EQ(after.gpu_events_emitted, before.gpu_events_emitted,
                 "malformed facts emitted nothing");
        CHECK_EQ(after.admission_refusals, 0u, "malformed are not cap refusals");
    }
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    CHECK_EQ(gpu_footage_count(ev), 10u, "5 refused + 3 error + 2 other");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "quality");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t38: MULTI output-slice reconciliation and mixed dispositions. */
static int t38_gpu_multi_reconciliation(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token t1, t2, t3, t4;
    memset(&t1, 0, sizeof(t1)); memset(&t2, 0, sizeof(t2));
    memset(&t3, 0, sizeof(t3)); memset(&t4, 0, sizeof(t4));
    /* Command 1: MULTI 100 units over 10 uniform slices of 10 units;
     * partial slice coverage then complete CONSUMED. E2.3c1-M0R2
     * (obligation 1): the aggregate interface is refused for multi-slice
     * commands (no bypass of exact slice accounting); the partial
     * accumulation obligation is preserved under exact slice settlement. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 100);
    f.dispatch_count = 10;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t1),
             C30E_CCTV_CAPTURE_OK, "multi command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t1, 40, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "aggregate refused for multi-slice command");
    for (uint32_t k = 1; k <= 5; k++)
        CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                     e.ctx, &t1, k, 10, C30E_GPU_DISPOSITION_CONSUMED),
                 C30E_CCTV_CAPTURE_OK, "partial slice");
    {
        c30e_cctv_gpu_scope s;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
                 C30E_CCTV_CAPTURE_OK, "scope partial");
        CHECK_EQ(s.gpu_events_emitted, 4u, "partials emit no command fact");
    }
    for (uint32_t k = 6; k <= 10; k++)
        CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                     e.ctx, &t1, k, 10, C30E_GPU_DISPOSITION_CONSUMED),
                 C30E_CCTV_CAPTURE_OK, "slice");
    /* Command 2: mixed reconciliation across distinct identified slices
     * — command-level disposition explicitly unavailable; neither
     * CONSUMED nor DISCARDED emitted. E2.3c1-M0R3: MULTI settlement uses
     * exact slice identities; mixed dispositions remain legitimate
     * across slices (the aggregate partial path encoded the defective
     * behavior and is no longer an expected success). */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 100);
    f.dispatch_count = 2;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t2),
             C30E_CCTV_CAPTURE_OK, "multi command 2");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "mixed slice 1 consumed");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 2, 50, C30E_GPU_DISPOSITION_DISCARDED),
             C30E_CCTV_CAPTURE_OK, "mixed slice 2 discarded");
    /* Command 3: incorrect per-slice quantity refused (accounting
     * intact), corrected settlement, complete homogeneous reconciliation
     * and duplicate-slice refusal (E2.3c1-M0R3: exact slice identities;
     * the aggregate interface is refused for MULTI commands). */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 100);
    f.dispatch_count = 2;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t3),
             C30E_CCTV_CAPTURE_OK, "multi command 3");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 1, 60, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "incorrect quantity refused");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "corrected slice 1 settle");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 2, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 2 complete settle");
    /* Duplicate settlement refusal. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "duplicate refused");
    /* Domain misuse. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(e.ctx, &t3, 0,
                 C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero units misuse");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(e.ctx, &t3, 1, 3),
             C30E_CCTV_CAPTURE_INVALID_STATE, "disposition domain misuse");
    c30e_cctv_gpu_token zero_tok;
    memset(&zero_tok, 0, sizeof(zero_tok));
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(e.ctx, &zero_tok, 1,
                 C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero token misuse");
    c30e_cctv_gpu_token unknown_tok;
    memset(&unknown_tok, 0, sizeof(unknown_tok));
    unknown_tok.command_id = 0xDEADu;   /* foreign run-local identity */
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(e.ctx, &unknown_tok, 1,
                 C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_INVALID_STATE, "unknown token refused");
    /* Command 4: complete DISCARDED via the multiplicity-one exact slice
     * case (E2.3c1-M0R3 obligation 2: MULTI settlement uses exact slice
     * identities including multiplicity one); host_consumed stays
     * unavailable. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 50);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t4),
             C30E_CCTV_CAPTURE_OK, "multi command 4");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t4, 1, 50, C30E_GPU_DISPOSITION_DISCARDED),
             C30E_CCTV_CAPTURE_OK, "complete discard");
    {
        c30e_cctv_gpu_scope s;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
                 C30E_CCTV_CAPTURE_OK, "scope final");
        CHECK_EQ(s.commands_settled, 3u, "three command-level settlements");
        CHECK_EQ(s.commands_mixed, 1u, "one mixed unavailable");
        CHECK_EQ(s.settlement_refusals, 4u,
                 "mode+quantity+duplicate+unknown");
        /* E2.3c1-M0R (M0-F04): settlement closure never claims COMPLETE
         * while command admission remains open (cap 16, four commands). */
        CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OPEN,
                 "closure open while admission open");
    }
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    /* 4 commands x 4 chain + 3 settlements (cmd1 CONSUMED, cmd3 CONSUMED,
     * cmd4 DISCARDED) = 19 GPU events; never both CONSUMED and DISCARDED
     * for one command. */
    CHECK_EQ(gpu_footage_count(ev), 19u, "GPU event count");
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        if (g->gpu_state == C30E_GPU_CONSUMED) {
            /* cmd1's CONSUMED record carries the boundary instant. */
            CHECK(g->host_consumed_ns != 0, "consumption instant present");
        }
        if (g->gpu_state == C30E_GPU_DISCARDED) {
            CHECK_EQ(g->host_consumed_ns, 0u,
                     "discard does not overload the consumption field");
        }
    }
    /* Per-command terminal exclusion census. E2.3c1-M0R (M0-F03): the
     * settlement token is context-bound and no longer the footage task
     * identity; cmd1 is the first admitted command of this context, so
     * its run-local command identity is 1. */
    size_t consumed_cmd1 = 0, discarded_cmd1 = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        if (g->command_id != 1u) continue;
        if (g->gpu_state == C30E_GPU_CONSUMED) consumed_cmd1++;
        if (g->gpu_state == C30E_GPU_DISCARDED) discarded_cmd1++;
    }
    CHECK_EQ(consumed_cmd1, 1u, "cmd1 consumed exactly once");
    CHECK_EQ(discarded_cmd1, 0u, "cmd1 never discarded");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t39: the exact 16-command per-forward cap and two-forward capacity. */
static int t39_gpu_cap_and_two_forward(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token tok;
    memset(&tok, 0, sizeof(tok));
    for (int k = 0; k < 16; k++) {
        gpu_facts_refused(&f, C30E_GPU_REFUSAL_RESOURCE);
        CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
                 C30E_CCTV_CAPTURE_OK, "command within cap");
    }
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "17th command refused");
    {
        c30e_cctv_gpu_scope s;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
                 C30E_CCTV_CAPTURE_OK, "scope");
        CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_CAP,
                 "admission closed at cap");
        CHECK_EQ(s.admission_refusals, 1u, "one admission refusal");
    }
    CHECK_EQ(c30e_cctv_capture_envelope_end(e.ctx, e.moe),
             C30E_CCTV_CAPTURE_OK, "moe end");
    CHECK_EQ(c30e_cctv_capture_envelope_end(e.ctx, e.layer),
             C30E_CCTV_CAPTURE_OK, "layer end");
    CHECK_EQ(c30e_cctv_capture_envelope_end(e.ctx, e.fwd),
             C30E_CCTV_CAPTURE_OK, "forward end");
    /* Second admitted forward gets its own cap. */
    c30e_cctv_capture_handle f2 = {0}, l2 = {0}, m2 = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(e.ctx, 1, C30E_PHASE_DECODE,
                                             &f2),
             C30E_CCTV_CAPTURE_OK, "second forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(e.ctx, f2, C30E_CAPTURE_LAYER,
                                              0, &l2),
             C30E_CCTV_CAPTURE_OK, "layer 2");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(e.ctx, l2, C30E_CAPTURE_MOE,
                                              0, &m2),
             C30E_CCTV_CAPTURE_OK, "moe 2");
    for (int k = 0; k < 16; k++) {
        gpu_facts_refused(&f, C30E_GPU_REFUSAL_RESOURCE);
        CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, m2, &f, &tok),
                 C30E_CCTV_CAPTURE_OK, "forward-2 command within cap");
    }
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, m2, &f, &tok),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "forward-2 cap enforced");
    CHECK_EQ(c30e_cctv_capture_envelope_end(e.ctx, m2),
             C30E_CCTV_CAPTURE_OK, "moe2 end");
    CHECK_EQ(c30e_cctv_capture_envelope_end(e.ctx, l2),
             C30E_CCTV_CAPTURE_OK, "layer2 end");
    CHECK_EQ(c30e_cctv_capture_envelope_end(e.ctx, f2),
             C30E_CCTV_CAPTURE_OK, "forward2 end");
    /* Third forward remains excluded by the accepted profile limit. */
    c30e_cctv_capture_handle f3 = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(e.ctx, 1, C30E_PHASE_DECODE,
                                             &f3),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "third forward excluded");
    {
        c30e_cctv_gpu_scope s;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
                 C30E_CCTV_CAPTURE_OK, "scope final");
        CHECK_EQ(s.forwards_admitted, 2u, "two forwards admitted");
        CHECK_EQ(s.commands_admitted[0], 16u, "forward-1 cap consumed");
        CHECK_EQ(s.commands_admitted[1], 16u, "forward-2 cap consumed");
        CHECK_EQ(s.gpu_events_emitted, 32u, "32 refused-command events");
        CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_COMPLETE, "f1 closed");
        CHECK_EQ(s.closure[1], C30E_GPU_CLOSURE_COMPLETE, "f2 closed");
    }
    CHECK_EQ(c30e_cctv_capture_emit_task_state(e.ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "terminal preserved");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    CHECK_EQ(gpu_footage_count(ev), 32u, "GPU footage bound");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t40: admission closure versus settlement closure; reserved terminal
 * capacity survives GPU activity. */
static int t40_gpu_admission_vs_settlement(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 2) == 0, "environment cap 2");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token t1, t2;
    memset(&t1, 0, sizeof(t1)); memset(&t2, 0, sizeof(t2));
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t1),
             C30E_CCTV_CAPTURE_OK, "cmd1 published");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 50);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t2),
             C30E_CCTV_CAPTURE_OK, "cmd2 published");
    c30e_cctv_gpu_token t3;
    memset(&t3, 0, sizeof(t3));
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t3),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "cap closes admission");
    CHECK_EQ(t3.command_id, 0u, "refused command yields no token");
    /* Already-admitted commands retain legitimate settlement after
     * admission closure (reserved terminal capacity preserved). */
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "settlement after admission closure");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t2, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "second settlement");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t1, 1, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "duplicate refused");
    {
        c30e_cctv_gpu_scope s;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
                 C30E_CCTV_CAPTURE_OK, "scope");
        CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_CAP,
                 "admission closed");
        CHECK_EQ(s.commands_settled, 2u, "both settled");
        CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_COMPLETE,
                 "settlement closure complete");
    }
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close incl. terminal");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    CHECK_EQ(gpu_footage_count(ev), 10u, "2x4 chain + 2 settlements");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t41: parent and request cancellation leave honest incomplete metadata;
 * no consumption or discard is ever fabricated. */
static int t41_gpu_parent_and_request_cancellation(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 4) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token t1, t2;
    memset(&t1, 0, sizeof(t1)); memset(&t2, 0, sizeof(t2));
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t1),
             C30E_CCTV_CAPTURE_OK, "cmd1");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t2),
             C30E_CCTV_CAPTURE_OK, "cmd2");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(e.ctx, e.fwd),
             C30E_CCTV_CAPTURE_OK, "request cancellation");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "stale settlement refused");
    {
        c30e_cctv_gpu_scope s;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
                 C30E_CCTV_CAPTURE_OK, "scope");
        CHECK_EQ(s.commands_unresolved, 2u, "two unresolved recorded");
        CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_INCOMPLETE,
                 "honest incomplete closure");
        CHECK_EQ(s.commands_settled, 0u, "nothing fabricated settled");
    }
    /* The dedicated request terminal remains emittable (R3-F01 intact). */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(e.ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "terminal after cancellation");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "scope disposition honest");
    CHECK_EQ(gpu_footage_count(ev), 8u, "chains only, no settlements");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);

    /* Part 2: finalize with open envelopes and a pending command —
     * finish_capture reconciles honestly. */
    CHECK(gpu_env_open(&e, 4) == 0, "environment 2");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t1),
             C30E_CCTV_CAPTURE_OK, "pending command");
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize with open envelopes");
    {
        c30e_cctv_gpu_scope s;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
                 C30E_CCTV_CAPTURE_OK, "scope 2");
        CHECK_EQ(s.commands_unresolved, 1u, "pending reconciled unresolved");
        CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_INCOMPLETE, "incomplete");
    }
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    CHECK_EQ(gpu_footage_count(ev), 4u, "chain only");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

struct gpu_wrong_thread_arg {
    c30e_cctv_capture *ctx;
    c30e_cctv_capture_handle parent;
    c30e_cctv_gpu_command_facts facts;
    int status;
};
static void *gpu_wrong_thread_entry(void *v) {
    struct gpu_wrong_thread_arg *a = v;
    c30e_cctv_gpu_token tok;
    memset(&tok, 0, sizeof(tok));
    a->status = c30e_cctv_capture_gpu_command_result(
        a->ctx, a->parent, &a->facts, &tok);
    return NULL;
}

/* t42: identity uniqueness/exhaustion, ownership and privacy. */
static int t42_gpu_identity_ownership_privacy(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token tokens[3];
    memset(tokens, 0, sizeof(tokens));
    for (int k = 0; k < 3; k++) {
        gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
        CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f,
                                                      &tokens[k]),
                 C30E_CCTV_CAPTURE_OK, "command");
    }
    CHECK(tokens[0].command_id != 0 && tokens[1].command_id != 0 &&
          tokens[2].command_id != 0, "tokens nonzero");
    CHECK(memcmp(&tokens[0], &tokens[1], sizeof(tokens[0])) != 0 &&
          memcmp(&tokens[1], &tokens[2], sizeof(tokens[1])) != 0 &&
          memcmp(&tokens[0], &tokens[2], sizeof(tokens[2])) != 0,
          "tokens unique (complete identity)");
    /* Ownership: a non-owner thread is refused. */
    struct gpu_wrong_thread_arg arg;
    arg.ctx = e.ctx;
    arg.parent = e.moe;
    arg.facts = f;
    arg.status = 0;
    pthread_t th;
    CHECK(pthread_create(&th, NULL, gpu_wrong_thread_entry, &arg) == 0,
          "thread created");
    CHECK(pthread_join(th, NULL) == 0, "thread joined");
    CHECK_EQ(arg.status, C30E_CCTV_CAPTURE_WRONG_THREAD,
             "wrong-thread refused");
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    /* Privacy: allowlisted labels only, unavailable facts zero, no
     * request identity bytes in any GPU payload region. */
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        CHECK(strcmp(g->pipeline_label, "iq2_xxs_gemv") == 0,
              "allowlisted label");
        CHECK(g->device_id != 0 && g->queue_id != 0, "logical identities");
        const uint8_t *payload =
            (const uint8_t *)g + sizeof(c30e_cctv_event_header);
        size_t plen = sizeof(*g) - sizeof(c30e_cctv_event_header);
        for (size_t b = 0; b + 8 <= plen; b++)
            CHECK(memcmp(payload + b, e.request_id, 8) != 0,
                  "no request identity in payload");
    }
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Identity exhaustion: the last identity is consumed honestly, the
     * next command is refused with no partial emission. */
    CHECK(gpu_env_open(&e, 16) == 0, "environment exhaustion");
    c30e_cctv_capture_test_force_context_identity_cursor(e.ctx,
                                                         UINT64_MAX);
    c30e_cctv_gpu_token tok;
    memset(&tok, 0, sizeof(tok));
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "last identity command");
    c30e_cctv_gpu_scope s1;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope mid");
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED, "exhaustion refused");
    c30e_cctv_gpu_scope s2;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s2),
             C30E_CCTV_CAPTURE_OK, "scope post");
    CHECK_EQ(s2.gpu_events_emitted, s1.gpu_events_emitted,
             "no partial emission on exhaustion");
    CHECK_EQ(s2.observation_failure, 1u, "honest failure metadata");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t43: emission-loss accounting is consistent and never fabricates
 * settlement. */
static int t43_gpu_loss_accounting(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 4) == 0, "environment");
    c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
    c30e_cctv_gpu_command_facts f;
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    c30e_cctv_gpu_token tok;
    memset(&tok, 0, sizeof(tok));
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_EMISSION_LOSS, "loss surfaced");
    CHECK_EQ(c30e_cctv_capture_get_status(e.ctx),
             C30E_CCTV_CAPTURE_EMISSION_LOSS, "status degraded");
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "window closed after loss");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_INVALID_STATE, "no fabricated settlement");
    {
        c30e_cctv_gpu_scope s;
        CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
                 C30E_CCTV_CAPTURE_OK, "scope");
        CHECK_EQ(s.observation_failure, 1u, "failure recorded");
        CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OBSERVATION_FAILURE,
                 "closure honest");
        CHECK_EQ(s.commands_unresolved, 1u, "command unresolved, not settled");
    }
    (void)c30e_cctv_capture_envelope_end(e.ctx, e.moe);
    (void)c30e_cctv_capture_envelope_end(e.ctx, e.layer);
    (void)c30e_cctv_capture_envelope_end(e.ctx, e.fwd);
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize after loss");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    CHECK_EQ(ev->emission_loss, 1u, "evidence loss flag");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "quality degraded");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE,
             "scope disposition");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t44: frozen-validator compatibility with independent expectations. */
static int t44_gpu_validator_compatibility(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token t[5];
    memset(t, 0, sizeof(t));
    /* cmd1: happy GEMV, fully consumed. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t[0]),
             C30E_CCTV_CAPTURE_OK, "cmd1");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t[0], 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "cmd1 settle");
    /* cmd2: refused (RESOLVE). */
    gpu_facts_refused(&f, C30E_GPU_REFUSAL_RESOLVE);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t[1]),
             C30E_CCTV_CAPTURE_OK, "cmd2");
    /* cmd3: submitted error. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_ERROR;
    f.effective_terminal = C30E_GPU_TERMINAL_ERROR;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t[2]),
             C30E_CCTV_CAPTURE_OK, "cmd3");
    /* cmd4: MULTI fully consumed (complete single-kind reconciliation).
     * The mixed/unavailable-disposition case is covered at adapter level
     * by t38; it is intentionally absent from the validator-qualified
     * footage because the frozen validator's PUBLISHED_CONSUMED rule
     * honestly flags a published command with no consumption or terminal
     * disposition fact as temporal coverage missing — documented
     * behavior, not a defect to work around. */
    /* E2.3c1-M0R2 (obligation 1): multi-slice commands settle through
     * the exact slice interface (uniform geometry 4 x 25 units). */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 100);
    f.dispatch_count = 4;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t[3]),
             C30E_CCTV_CAPTURE_OK, "cmd4");
    for (uint32_t k = 1; k <= 4; k++)
        CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                     e.ctx, &t[3], k, 25, C30E_GPU_DISPOSITION_CONSUMED),
                 C30E_CCTV_CAPTURE_OK, "cmd4 slice");
    /* cmd5: MULTI fully discarded (exact slice settlement, 2 x 25). */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 50);
    f.dispatch_count = 2;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t[4]),
             C30E_CCTV_CAPTURE_OK, "cmd5");
    for (uint32_t k = 1; k <= 2; k++)
        CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                     e.ctx, &t[4], k, 25, C30E_GPU_DISPOSITION_DISCARDED),
                 C30E_CCTV_CAPTURE_OK, "cmd5 slice");
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    CHECK_EQ(ev->event_count, 31u, "footage size");
    /* Independent expectations from the scenario plan and API identities
     * (never from emitted footage). */
    static c30e_v_expected_event expected[32];
    static c30e_v_expected_parent expected_parents[4];
    size_t n = 0;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.identity_task; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.identity_task; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.fwd.token; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.layer.token; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.moe.token; expected[n].check_task_id = 1; n++;
    /* Per-command GPU event counts in emission order (expected-set entries
     * carry identity, not payload state). */
    /* E2.3c1-M0R2 (obligation 4): the GPU expected entries carry their
     * identity via producer_sequence; check_task_id = 0 (command
     * identities are not lifecycle task nodes), so the task_id field is
     * intentionally unused — the settlement token is a complete-identity
     * typed representation, not a footage task identity. */
    const size_t cn[5] = {5, 1, 3, 5, 5};
    for (int k = 0; k < 5; k++)
        for (size_t j = 0; j < cn[k]; j++) {
            expected[n].producer_id = 0;
            expected[n].producer_sequence = (uint32_t)n;
            expected[n].task_id = 0;
            expected[n].check_task_id = 0;
            n++;
        }
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.moe.token; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.moe.token; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.layer.token; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.layer.token; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.fwd.token; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.fwd.token; expected[n].check_task_id = 1; n++;
    expected[n].producer_id = 0; expected[n].producer_sequence = (uint32_t)n;
    expected[n].task_id = e.identity_task; expected[n].check_task_id = 1; n++;
    CHECK_EQ(n, 31u, "expected set size");
    const struct { uint64_t task, parent; } par[3] = {
        {e.fwd.token, e.identity_task},
        {e.layer.token, e.fwd.token},
        {e.moe.token, e.layer.token}};
    for (int k = 0; k < 3; k++) {
        expected_parents[k].task_id = par[k].task;
        expected_parents[k].parent_task_id = par[k].parent;
        expected_parents[k].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
        expected_parents[k].scope_set = 1;
        memcpy(expected_parents[k].request_id, e.request_id,
               sizeof(e.request_id));
        expected_parents[k].forward_id = e.forward_id;
    }
    static c30e_v_finding findings[2048];
    c30e_v_report report;
    c30e_v_profile profile;
    c30e_v_provenance prov;
    typed_qualification_profile(ev, &profile, &prov);
    profile.supported_family_mask |= (1u << (C30E_EV_GPU - 1));
    profile.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
                            C30E_V_GPU_RULE_PUBLISHED_CONSUMED |
                            C30E_V_GPU_RULE_TERMINAL_EXCL;
    static c30e_v_event_view views[32];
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
    input.expected_count = n;
    input.expected_parents = expected_parents;
    input.expected_parent_count = 3;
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
             "independent expectations qualify GPU-augmented footage");
    CHECK_EQ(report.completeness_established, 1, "completeness established");
    CHECK_EQ(report.analysis_eligibility, C30E_V_ELIG_UNKNOWN,
             "critical-path eligibility remains UNKNOWN");
    for (unsigned i = 0; i < 4; i++)
        CHECK_EQ(report.accounting[i].result, C30E_V_ACCOUNT_RESULT_BALANCED,
                 "conservation equations balanced");
    /* Negative control: one removed GPU event breaks coverage even though
     * conservation still balances. */
    {
        size_t removed = 32;
        for (size_t i = 0; i < ev->event_count; i++) {
            if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
            /* E2.3c1-M0R (M0-F03): the settlement token is context-bound
             * and no longer the footage task identity; the scenario has
             * exactly one ERROR record (cmd3), located by its state. */
            if (ev->events[i].gpu.gpu_state == C30E_GPU_ERROR) {
                removed = i;
                break;
            }
        }
        CHECK(removed < 32, "removal target located");
        size_t m = 0;
        static c30e_v_event_view views2[32];
        for (size_t i = 0; i < ev->event_count; i++) {
            if (i == removed) continue;
            views2[m].bytes = ev->events[i].raw;
            views2[m].length = sizeof(ev->events[i]);
            m++;
        }
        c30e_v_input input2;
        memset(&input2, 0, sizeof(input2));
        input2.contract_version = C30E_V_CONTRACT_VERSION;
        input2.manifest = &ev->manifest;
        input2.manifest_length = sizeof(ev->manifest);
        input2.events = views2;
        input2.event_count = m;
        input2.stats = &ev->final_stats;
        input2.stats_length = sizeof(ev->final_stats);
        input2.stats_run_id = ev->manifest.run_id;
        input2.stats_run_id_length = sizeof(ev->manifest.run_id);
        input2.expected = expected;
        input2.expected_count = n;
        input2.expected_parents = expected_parents;
        input2.expected_parent_count = 3;
        input2.profile = &profile;
        input2.profile_length = sizeof(profile);
        input2.provenance = &prov;
        input2.provenance_length = sizeof(prov);
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = 2048;
        CHECK_EQ(c30e_v_validate(&input2, &report), C30E_V_OK,
                 "negative validation call");
        CHECK(report.classification != C30E_V_COMPLETE_FOR_PROFILE,
              "removed GPU event fails coverage");
        typed_findings_dump(&report, findings);
    }
    /* Negative control: a wrong expected task identity is actually
     * checked — the frozen validator compares task identity exactly
     * where check_task_id is asserted and flags a mismatch as
     * EXPECTED_CONFLICT. (GPU expected entries carry check_task_id=0:
     * command identities are not lifecycle task nodes.) The
     * classification is not downgraded because footage conservation
     * remains intact and the frozen validator grades this as a
     * warning-level expectation mismatch; the control proves the
     * expectation mechanism is exercised, not ignored. */
    {
        /* fwd BEGIN entry: wrong identity (a lifecycle entry IS checked;
         * no valid task identity can equal this constant). */
        expected[2].task_id = UINT64_MAX;
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = 2048;
        CHECK_EQ(c30e_v_validate(&input, &report), C30E_V_OK,
                 "wrong-expectation validation call");
        CHECK(typed_findings_have(&report, findings,
                                  C30E_V_FK_EXPECTED_CONFLICT),
              "wrong expected identity flagged");
        typed_findings_dump(&report, findings);
    }
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* E2.3c1-M0 capacity helper: the accepted 121-task forward driver with
 * gpu_commands happy GEMV commands (result + complete CONSUMED settlement,
 * five GPU events each) recorded inside the layer-0 whole-MoE envelope. CPU
 * emissions are planned exactly as scen_full_forward does; GPU emissions are
 * not recorded in the plan (the capacity fixture verifies drained totals,
 * GPU metadata and allocation evidence, not validator coverage). */
static int scen_forward_with_gpu(c30e_cctv_capture *ctx, scen_plan *p,
                                 uint32_t rows, c30e_phase phase,
                                 c30e_cctv_capture_handle *fwd_out,
                                 uint32_t gpu_commands) {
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
            (layer % 4u) == 3u ? C30E_CAPTURE_ATTENTION
                               : C30E_CAPTURE_DELTANET;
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
        if (layer == 0) {
            for (uint32_t k = 0; k < gpu_commands; k++) {
                c30e_cctv_gpu_command_facts gf;
                gpu_facts_happy(&gf, C30E_GPU_COMMAND_GEMV, 100);
                c30e_cctv_gpu_token tok;
    memset(&tok, 0, sizeof(tok));
                if (c30e_cctv_capture_gpu_command_result(ctx, m, &gf, &tok) !=
                    C30E_CCTV_CAPTURE_OK)
                    return -6;
                if (c30e_cctv_capture_gpu_command_disposition(
                        ctx, &tok, 100, C30E_GPU_DISPOSITION_CONSUMED) !=
                    C30E_CCTV_CAPTURE_OK)
                    return -7;
            }
        }
        if (c30e_cctv_capture_envelope_end(ctx, m) !=
            C30E_CCTV_CAPTURE_OK)
            return -8;
        scen_record(p, m.token, C30E_TASK_END);
        scen_record(p, m.token, C30E_TASK_COMPLETED);
        if (c30e_cctv_capture_envelope_end(ctx, l) !=
            C30E_CCTV_CAPTURE_OK)
            return -9;
        scen_record(p, l.token, C30E_TASK_END);
        scen_record(p, l.token, C30E_TASK_COMPLETED);
    }
    if (c30e_cctv_capture_envelope_end(ctx, f) !=
        C30E_CCTV_CAPTURE_OK)
        return -10;
    scen_record(p, f.token, C30E_TASK_END);
    scen_record(p, f.token, C30E_TASK_COMPLETED);
    *fwd_out = f;
    return 0;
}

/* t45: the 965-event planned bound and the 64 MiB aggregate ceiling from
 * actual allocation evidence: the preserved 805-event CPU plan (726
 * computational + 3 lifecycle + 76 reserved stand-ins) plus the full
 * 160-event GPU allocation (2 forwards x 16 commands x 5 events). */
static int t45_gpu_capacity_965_plan(void) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();
    static scen_plan plan;
    scen_reset(&plan);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    const c30e_cctv_capture_identity *id =
        c30e_cctv_capture_get_identity(ctx);
    CHECK(id != NULL, "identity available");
    plan.identity_task_id = id->task_id;
    CHECK(scen_lifecycle_open(ctx, &plan) == 0, "lifecycle open");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_OK, "gpu admit");
    c30e_cctv_capture_handle f1 = {0}, f2 = {0};
    CHECK(scen_forward_with_gpu(ctx, &plan, 17, C30E_PHASE_PREFILL, &f1,
                                16) == 0, "forward 1 with GPU");
    CHECK(scen_forward_with_gpu(ctx, &plan, 1, C30E_PHASE_DECODE, &f2,
                                16) == 0, "forward 2 with GPU");
    for (int i = 0; i < 76; i++)
        CHECK_EQ(c30e_cctv_capture_test_emit_reserved_stand_in(ctx),
                 C30E_CCTV_CAPTURE_OK, "reserved stand-in");
    CHECK(scen_lifecycle_terminal(ctx, &plan) == 0, "lifecycle terminal");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    c30e_cctv_gpu_scope scope;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &scope),
             C30E_CCTV_CAPTURE_OK, "scope before destroy");
    uint64_t allocation_sites =
        c30e_cctv_capture_test_adapter_allocation_count();
    (void)c30e_cctv_capture_context_destroy(&ctx);
    CHECK_EQ(ev->event_count, 965u, "965 planned events drained");
    size_t gpu_events = 0, task_events = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family == C30E_EV_GPU) gpu_events++;
        else task_events++;
    }
    CHECK_EQ(gpu_events, 160u, "160 GPU events (2x16x5)");
    CHECK_EQ(task_events, 805u, "805 CPU plan events preserved");
    CHECK_EQ(scope.gpu_events_emitted, 160u, "GPU metadata bound");
    CHECK_EQ(scope.commands_admitted[0], 16u, "forward-1 cap consumed");
    CHECK_EQ(scope.commands_admitted[1], 16u, "forward-2 cap consumed");
    CHECK_EQ(scope.commands_settled, 32u, "all commands settled");
    CHECK_EQ(scope.closure[0], C30E_GPU_CLOSURE_COMPLETE, "f1 complete");
    CHECK_EQ(scope.closure[1], C30E_GPU_CLOSURE_COMPLETE, "f2 complete");
    CHECK_EQ(scope.admission_closed[0], C30E_GPU_ADMISSION_CAP, "f1 cap");
    CHECK_EQ(scope.admission_closed[1], C30E_GPU_ADMISSION_CAP, "f2 cap");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "quality");
    CHECK_EQ(ev->scope.disposition, C30E_CAPTURE_SCOPE_CLOSED,
             "clean closure");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    /* Actual allocation evidence for the aggregate ceiling. */
    CHECK(allocation_sites >= 1, "real allocations occurred");
    CHECK(ev->aggregate_allocation_bound > 0, "allocation bound recorded");
    CHECK(ev->aggregate_allocation_bound <=
              C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX,
          "aggregate allocation within the 64 MiB ceiling");
    fprintf(stderr, "  M0 capacity: allocation_sites=%" PRIu64
                    " aggregate_bound=%" PRIu64 " bytes (ceiling %" PRIu64
                    ")\n",
            allocation_sites, ev->aggregate_allocation_bound,
            (uint64_t)C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX);
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* E2.3c1-M0R: deterministic regressions for the five independently
 * observed M0 defects (M0-F01..M0-F05). Each fixture reproduces its
 * reviewer scenario and verifies the correction; the baseline-detection
 * demonstration (same scenarios failing against the pre-correction
 * adapter) is recorded in the M0R qualification evidence. */

/* t46: M0-F01 — the complete command-fact validation matrix. The
 * reviewer-observed defect: an observed ERROR with effective COMPLETED
 * and publication PUBLISHED was accepted and emitted a GPU chain. */
static int t46_gpu_fact_validation_matrix(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token tok;
    memset(&tok, 0, sizeof(tok));
    c30e_cctv_gpu_scope s0, s1;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s0),
             C30E_CCTV_CAPTURE_OK, "scope baseline");

    /* The reviewer's exact defect case. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_ERROR;
    f.effective_terminal = C30E_GPU_TERMINAL_COMPLETED;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "contradictory terminals refused");
    CHECK_EQ(tok.command_id, 0u, "no token for contradictory facts");
    /* Mirror contradiction: observed COMPLETED + effective ERROR without
     * the injection flag is equally refused — a DIRECT observed completion
     * or error is never derived from a contradictory effective terminal. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f.effective_terminal = C30E_GPU_TERMINAL_ERROR;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "mirror contradiction refused");
    /* Production injection facts are refused; the build-gated test entry
     * is the sole carrier of the injection domain. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f.effective_terminal = C30E_GPU_TERMINAL_ERROR;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    f.injected = 1;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "production injection refused");

    /* Matrix rejections: kind/dispatch multiplicity, geometry, timestamps,
     * refusal trichotomy and covered units — all before any emission. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMM, 100);
    f.dispatch_count = 2;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "GEMM multi-dispatch refused");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.grid_y = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero grid axis refused");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.threadgroup_z = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero threadgroup axis refused");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_OTHER;
    f.effective_terminal = C30E_GPU_TERMINAL_OTHER;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    /* The happy completion timestamp survives a non-terminal observation:
     * a completion timestamp exists only for an observed boundary. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "completion timestamp without terminal refused");
    gpu_facts_refused(&f, C30E_GPU_REFUSAL_RESOURCE);
    f.host_commit_ns = 2000;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "commit timestamp on refused command refused");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.host_encode_ns = 5000;   /* encode after commit */
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "timestamp order refused");
    /* Refusal trichotomy: submission-unknown asserts no refusal. */
    memset(&f, 0, sizeof(f));
    f.kind = C30E_GPU_COMMAND_GEMV;
    f.submission = C30E_GPU_SUBMISSION_UNKNOWN;
    f.publication = C30E_GPU_PUBLICATION_UNKNOWN;
    f.refusal = C30E_GPU_REFUSAL_RESOLVE;
    f.layer = 0;
    f.dispatch_count = 1;
    f.covered_units = 100;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "unknown submission + refusal refused");
    /* Covered units: submitted and unknown-submission commands carry
     * real units; refused commands carry none. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 0);
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero-unit submitted refused");
    gpu_facts_refused(&f, C30E_GPU_REFUSAL_RESOURCE);
    f.covered_units = 100;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "refused command with units refused");
    memset(&f, 0, sizeof(f));
    f.kind = C30E_GPU_COMMAND_GEMV;
    f.submission = C30E_GPU_SUBMISSION_UNKNOWN;
    f.publication = C30E_GPU_PUBLICATION_UNKNOWN;
    f.refusal = C30E_GPU_REFUSAL_NONE;
    f.layer = 0;
    f.dispatch_count = 1;
    f.covered_units = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "zero-unit unknown submission refused");
    /* Publication asserts an observed AND effective completion. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_UNKNOWN;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "published without observed terminal refused");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.effective_terminal = C30E_GPU_TERMINAL_UNKNOWN;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "published without effective terminal refused");

    /* Nothing above emitted anything or consumed a command slot. */
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope after refusals");
    CHECK_EQ(s1.gpu_events_emitted, s0.gpu_events_emitted, "no emission");
    CHECK_EQ(s1.commands_admitted[0], 0u, "no command admitted");
    CHECK_EQ(s1.admission_refusals, 0u, "malformed facts are not cap refusals");
    CHECK_EQ(s1.settlement_refusals, 0u, "no settlement refusals");

    /* Matrix acceptances: a one-sided unknown stays explicitly
     * incomplete without fabrication; the observed terminal drives the
     * footage. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_UNKNOWN;   /* effective COMPLETED */
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    f.host_completed_ns = 0;   /* no observed terminal boundary */
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "unknown observed terminal accepted");
    c30e_cctv_gpu_token tok_incomplete = tok;
    /* observed COMPLETED + effective UNKNOWN: the observed terminal is
     * known and drives a COMPLETED record; publication is not asserted. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.effective_terminal = C30E_GPU_TERMINAL_UNKNOWN;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "effective-unknown completed accepted");
    c30e_cctv_gpu_token tok_eff_unknown = tok;
    /* The fixture-only injection entry: the actual observed terminal is
     * preserved; the injected outcome is distinguished in metadata. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.effective_terminal = C30E_GPU_TERMINAL_ERROR;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    f.injected = 1;
    CHECK_EQ(c30e_cctv_capture_test_gpu_command_result_injected(
                 e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "test injection entry accepted");
    c30e_cctv_gpu_token tok_injected = tok;
    CHECK(tok_incomplete.command_id != 0 &&
          tok_eff_unknown.command_id != 0 && tok_injected.command_id != 0,
          "accepted commands yield tokens");
    /* The test entry refuses non-injection facts and wrong combinations. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_test_gpu_command_result_injected(
                 e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE, "test entry requires injection");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_ERROR;
    f.effective_terminal = C30E_GPU_TERMINAL_ERROR;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    f.injected = 1;
    CHECK_EQ(c30e_cctv_capture_test_gpu_command_result_injected(
                 e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "wrong injection combination refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope before close");
    CHECK_EQ(s1.commands_injected, 1u, "injected outcome distinguished");
    CHECK_EQ(s1.commands_incomplete, 2u,
             "unknown observed + effective-unknown incomplete (M0R2)");
    CHECK_EQ(s1.gpu_events_emitted, 8u, "2 + 3 + 3 chain events");

    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    /* 5 open + 8 GPU + 7 close = 20; the injected effective error is
     * never emitted as an observed ERROR, and the unknown observed
     * terminal is never translated into completion or error. */
    CHECK_EQ(ev->event_count, 20u, "footage size");
    size_t errors = 0, completed = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        if (g->gpu_state == C30E_GPU_ERROR) errors++;
        if (g->gpu_state == C30E_GPU_COMPLETED) completed++;
    }
    CHECK_EQ(errors, 0u, "no fabricated observed error");
    CHECK_EQ(completed, 2u, "observed terminals drive completion records");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "quality");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t47: M0-F02 complete MULTI reconciliation, completed by M0R2
 * (obligation 1) exact slice accounting. The M0R reviewer regression
 * (three-slice 300-unit command settled 100/100/100) is preserved: mixed
 * dispositions accumulate and never terminate reconciliation early, and
 * a complete mixed reconciliation is explicitly unavailable. M0R2 adds:
 * the aggregate interface is refused for multi-slice commands (no bypass
 * of exact slice accounting by mixing identified and unidentified
 * settlements), incorrect per-slice quantities are refused without
 * modifying the bitmap or counters, and the command-level fact follows
 * only from complete slice coverage. */
static int t47_gpu_multi_slice_reconciliation(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token t1, t2, t3, t4, t5;
    memset(&t1, 0, sizeof(t1)); memset(&t2, 0, sizeof(t2));
    memset(&t3, 0, sizeof(t3)); memset(&t4, 0, sizeof(t4));
    memset(&t5, 0, sizeof(t5));
    c30e_cctv_gpu_scope s;

    /* Part 1 (reviewer regression, settlement-mode bypass): a multi-slice
     * command cannot be settled through the aggregate interface; after
     * identified slices 1 and 2, the unidentified aggregate remainder is
     * refused, and only the exact final slice completes the command. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 300);
    f.dispatch_count = 3;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t1),
             C30E_CCTV_CAPTURE_OK, "three-slice command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t1, 1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 1 consumed");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t1, 2, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 2 consumed");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "aggregate bypass refused for multi-slice command");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope after bypass refusal");
    CHECK_EQ(s.settlement_refusals, 1u, "bypass refusal counted");
    CHECK_EQ(s.commands_settled, 0u, "bypass changed no disposition");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t1, 3, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 3 consumed");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope cmd1");
    CHECK_EQ(s.commands_settled, 1u, "complete slice coverage settled");

    /* Part 2 (reviewer's exact reproduction): slice 1 settled with the
     * full 300 units of a three-slice command is an incorrect per-slice
     * quantity — refused WITHOUT modifying the bitmap or counters (the
     * subsequent correct settlement of slice 1 proves no marking). */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 300);
    f.dispatch_count = 3;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t2),
             C30E_CCTV_CAPTURE_OK, "slice command 2");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 1, 300, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "incorrect slice quantity refused");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "second incorrect quantity refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope after quantity refusals");
    CHECK_EQ(s.settlement_refusals, 3u, "quantity refusals counted");
    CHECK_EQ(s.commands_settled, 1u, "counters unmodified by refusals");
    /* Mixed dispositions accumulate and never close early; the complete
     * mixed reconciliation is explicitly unavailable. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 1 exact consumed");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 2, 100, C30E_GPU_DISPOSITION_DISCARDED),
             C30E_CCTV_CAPTURE_OK, "slice 2 exact discarded");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope partial mixed");
    CHECK_EQ(s.commands_mixed, 0u, "mixed accumulates, never closes early");
    CHECK_EQ(s.commands_settled, 1u, "partial mixed emits no command fact");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 3, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 3 exact consumed");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope mixed final");
    CHECK_EQ(s.commands_mixed, 1u, "complete mixed reconciliation");
    CHECK_EQ(s.commands_settled, 1u, "mixed: no command-level fact");

    /* Part 3: duplicate slice and domain misuse refusals. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 100);
    f.dispatch_count = 2;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t3),
             C30E_CCTV_CAPTURE_OK, "slice command 3");
    /* Domain misuse on the live obligation: zero slice and above-
     * multiplicity slice are invalid arguments. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 0, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_INVALID_STATE, "zero slice domain misuse");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 3, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "slice above dispatch multiplicity refused");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 1");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 2, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 2");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope cmd3");
    CHECK_EQ(s.commands_settled, 2u, "homogeneous complete settlement");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "duplicate slice refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope after cmd3 refusals");
    CHECK_EQ(s.settlement_refusals, 4u, "duplicate counted");

    /* Part 4: incomplete slice coverage stays pending; the command-level
     * fact follows only from complete coverage. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 100);
    f.dispatch_count = 4;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t4),
             C30E_CCTV_CAPTURE_OK, "slice command 4");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t4, 1, 25, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 1 of 4");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t4, 2, 25, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 2 of 4");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope partial coverage");
    CHECK_EQ(s.commands_settled, 2u, "incomplete coverage: no fact");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t4, 3, 25, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 3 of 4");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t4, 4, 25, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 4 of 4");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope cmd4");
    CHECK_EQ(s.commands_settled, 3u, "complete coverage settled");

    /* Part 5: the aggregate interface is atomic and complete for
     * single-output commands (E2.3c1-M0R3 obligation 1): a partial
     * quantity is refused before any settlement state change (the
     * defective partial-aggregate accumulation is no longer an expected
     * success), the accounting stays intact, and the subsequent
     * legitimate complete settlement succeeds. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t5),
             C30E_CCTV_CAPTURE_OK, "single-output command 5");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t5, 60, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "partial aggregate refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope partial-refusal");
    CHECK_EQ(s.commands_settled, 3u, "refusal changed no settlement");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t5, 40, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "second partial refused");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t5, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "complete aggregate after refusals");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope final");
    CHECK_EQ(s.commands_settled, 4u, "four command-level settlements");
    CHECK_EQ(s.commands_mixed, 1u, "one mixed unavailable");
    CHECK_EQ(s.settlement_refusals, 6u,
             "bypass+quantity+duplicate+partial-aggregate refusals");

    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    /* Footage: cmd1 4+1, cmd2 4 (mixed: no fact), cmd3 4+1, cmd4 4+1,
     * cmd5 4+1 = 24 GPU events; settlement facts belong only to the
     * completely and homogeneously reconciled commands (1, 3, 4, 5). */
    CHECK_EQ(gpu_footage_count(ev), 24u, "GPU event count");
    size_t consumed = 0, discarded = 0, errors = 0;
    uint64_t consumed_ids[8];
    size_t n_consumed = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        if (g->gpu_state == C30E_GPU_CONSUMED) {
            CHECK(g->host_consumed_ns != 0, "consumption instant present");
            if (n_consumed < 8) consumed_ids[n_consumed] = g->command_id;
            n_consumed++;
            consumed++;
        }
        if (g->gpu_state == C30E_GPU_DISCARDED) {
            CHECK_EQ(g->host_consumed_ns, 0u,
                     "discard does not overload the consumption field");
            discarded++;
        }
        if (g->gpu_state == C30E_GPU_ERROR) errors++;
    }
    CHECK_EQ(consumed, 4u, "four CONSUMED facts");
    CHECK_EQ(discarded, 0u, "no DISCARDED fact (mixed unavailable)");
    CHECK_EQ(errors, 0u, "no error facts");
    CHECK(n_consumed == 4 && consumed_ids[0] == 1u && consumed_ids[1] == 3u &&
          consumed_ids[2] == 4u && consumed_ids[3] == 5u,
          "settlement facts belong to completely reconciled commands");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t48: M0-F03 — context-bound GPU settlement tokens. The
 * reviewer-observed defect: a command token retained from a destroyed
 * context was numerically identical to a new command token in a
 * subsequent context and successfully settled it. This regression
 * demonstrates the collision is real (the per-context identity sequence
 * restarts, so the colliding command carries the same footage command
 * number and task identity) and that only the context-bound token
 * differs. */
static int t48_gpu_context_bound_tokens(void) {
    /* Context A: one published command; its token and footage identities
     * are retained across the context's destruction. */
    gpu_env a;
    CHECK(gpu_env_open(&a, 16) == 0, "context A");
    c30e_cctv_gpu_command_facts f;
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    c30e_cctv_gpu_token tokA;
    memset(&tokA, 0, sizeof(tokA));
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(a.ctx, a.moe, &f, &tokA),
             C30E_CCTV_CAPTURE_OK, "context A command");
    CHECK(tokA.command_id != 0, "A token nonzero");
    CHECK_EQ(gpu_close_request(a.ctx, &a), 0, "close A");
    c30e_cctv_evidence *evA = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(a.ctx, &evA), C30E_CCTV_CAPTURE_OK,
             "finalize A");
    uint64_t taskA = 0, cmdidA = 0;
    size_t seenA = 0;
    for (size_t i = 0; i < evA->event_count; i++) {
        if (evA->events[i].hdr.event_family != C30E_EV_GPU) continue;
        taskA = evA->events[i].hdr.task_id;
        cmdidA = evA->events[i].gpu.command_id;
        seenA++;
    }
    CHECK(seenA > 0, "A footage present");
    c30e_cctv_capture_evidence_release(evA);
    (void)c30e_cctv_capture_context_destroy(&a.ctx);

    /* Context B: the per-context identity sequence restarts, so B's
     * first GPU command carries the same run-local command number and
     * footage task identity as A's — the collision the reviewer observed.
     * Only the context-bound settlement token may differ. */
    gpu_env b;
    CHECK(gpu_env_open(&b, 16) == 0, "context B");
    c30e_cctv_gpu_token tokB;
    memset(&tokB, 0, sizeof(tokB));
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(b.ctx, b.moe, &f, &tokB),
             C30E_CCTV_CAPTURE_OK, "context B colliding command");
    CHECK(tokB.command_id != 0, "B token nonzero");
    /* E2.3c1-M0R2 (obligation 4, Linux portability): PRIu64 receives its
     * matching uint64_t argument type; the colliding run-local command
     * numbers are printed as uint32_t, and the complete capture identity
     * is compared exactly (no hashed aliasing). */
    fprintf(stderr, "  M0R2 colliding command numbers: cmdA=%" PRIu32
                    " cmdB=%" PRIu32 " capture-identity-equal=%d\n",
            tokA.command_id, tokB.command_id,
            (int)(memcmp(tokA.capture_id, tokB.capture_id,
                         sizeof(tokA.capture_id)) == 0));
    CHECK(memcmp(&tokA, &tokB, sizeof(tokA)) != 0,
          "tokens bound to owning capture identity (exact complete identity)");

    /* The stale token is refused: nothing emitted, no disposition
     * modified. */
    c30e_cctv_gpu_scope s0, s1;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(b.ctx, &s0),
             C30E_CCTV_CAPTURE_OK, "scope before stale attempt");
    c30e_cctv_capture_status rc = c30e_cctv_capture_gpu_command_disposition(
        b.ctx, &tokA, 100, C30E_GPU_DISPOSITION_CONSUMED);
    fprintf(stderr, "  M0R stale-token settlement status=%d\n", (int)rc);
    CHECK(rc != C30E_CCTV_CAPTURE_OK, "stale token refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(b.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope after stale attempt");
    CHECK_EQ(s1.gpu_events_emitted, s0.gpu_events_emitted,
             "refusal emitted nothing");
    CHECK_EQ(s1.commands_settled, 0u, "no disposition modified");

    /* A second command in context B is equally unaffected; its own token
     * settles only its own command. */
    c30e_cctv_gpu_token tokB2;
    memset(&tokB2, 0, sizeof(tokB2));
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 50);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(b.ctx, b.moe, &f, &tokB2),
             C30E_CCTV_CAPTURE_OK, "context B second command");
    CHECK(memcmp(&tokB2, &tokA, sizeof(tokB2)) != 0 &&
          memcmp(&tokB2, &tokB, sizeof(tokB2)) != 0,
          "distinct context-bound tokens");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 b.ctx, &tokA, 1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "stale slice settlement also refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(b.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope mid");
    CHECK_EQ(s1.commands_settled, 0u, "stale slice attempt changed nothing");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 b.ctx, &tokB, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "own token settles own command");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(b.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope settled");
    CHECK_EQ(s1.commands_settled, 1u, "exactly one command settled");

    CHECK_EQ(gpu_close_request(b.ctx, &b), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(b.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&b.ctx);
    /* The collision is demonstrated from footage: B's first command
     * carries the same run-local command number and footage task
     * identity as A's, while the retained A token was refused. The
     * footage carries exactly B's own two commands (cmd1 settled
     * CONSUMED; cmd2 pending at close is reconciled honestly as
     * unresolved). */
    size_t consumed = 0, seenB = 0;
    uint64_t taskB = 0, cmdidB = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        if (g->command_id == 1u) {
            taskB = ev->events[i].hdr.task_id;
            cmdidB = g->command_id;
            seenB++;
        }
        if (g->gpu_state == C30E_GPU_CONSUMED) consumed++;
    }
    CHECK(seenB > 0, "B first-command footage present");
    CHECK_EQ(taskB, taskA, "colliding footage task identity");
    CHECK_EQ(cmdidB, cmdidA, "colliding run-local command number");
    CHECK_EQ(consumed, 1u, "exactly one consumption fact");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "quality");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t49: M0-F04 — authoritative scope closure. The reviewer-observed
 * defects: an unknown-terminal command classified COMPLETE, and
 * settlement COMPLETE while command admission remained open. */
static int t49_gpu_scope_closure_authority(void) {
    gpu_env e;
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_scope s;
    c30e_cctv_gpu_token tok, tok2, tok3;
    memset(&tok, 0, sizeof(tok)); memset(&tok2, 0, sizeof(tok2));
    memset(&tok3, 0, sizeof(tok3));

    /* Part 1: an empty GPU scope keeps honest partial metadata — no
     * fabricated closure, no invented recorder events. */
    CHECK(gpu_env_open(&e, 4) == 0, "empty scope environment");
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close empty request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize empty");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope empty");
    CHECK_EQ(s.admitted, 1u, "admitted");
    CHECK_EQ(s.forwards_admitted, 1u, "one forward");
    CHECK_EQ(s.commands_admitted[0], 0u, "no commands");
    CHECK_EQ(s.gpu_events_emitted, 0u, "no GPU events");
    CHECK_EQ(s.commands_settled, 0u, "nothing settled");
    CHECK_EQ(s.commands_unresolved, 0u, "nothing unresolved");
    /* E2.3c1-M0R2 (obligation 2): the forward's end explicitly closes
     * GPU admission, and the empty scope records NO_COMMANDS — no
     * observed commands, without claiming observation completeness and
     * without fabricating events. A finalized GPU scope never remains
     * OPEN. */
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_FORWARD_CLOSED,
             "forward end closed admission");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_NO_COMMANDS,
             "empty scope explicit, no completeness claim");
    CHECK_EQ(gpu_footage_count(ev), 0u, "no GPU footage invented");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 2: an unknown-terminal command is never COMPLETE; the
     * incompletely observed command yields INCOMPLETE. */
    CHECK(gpu_env_open(&e, 4) == 0, "unknown-terminal environment");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.observed_terminal = C30E_GPU_TERMINAL_OTHER;
    f.effective_terminal = C30E_GPU_TERMINAL_OTHER;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    f.host_completed_ns = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "unknown-terminal command");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope unknown");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_INCOMPLETE,
             "unknown terminal never COMPLETE");
    CHECK_EQ(s.commands_incomplete, 1u, "incomplete recorded");
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close");
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize unknown");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope unknown final");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_INCOMPLETE, "closure stays honest");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 3: mixed but partially reconciled outputs stay OPEN (pending
     * units); only the complete mixed reconciliation yields MIXED, and
     * never COMPLETE. Cap 1 closes admission. */
    CHECK(gpu_env_open(&e, 1) == 0, "mixed environment cap 1");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 300);
    f.dispatch_count = 3;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "mixed command");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope cap");
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_CAP, "cap closed");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OPEN, "pending settlement open");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &tok, 1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 1");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &tok, 2, 100, C30E_GPU_DISPOSITION_DISCARDED),
             C30E_CCTV_CAPTURE_OK, "slice 2");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope partial mixed");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OPEN,
             "partially reconciled mixed stays open");
    CHECK_EQ(s.commands_mixed, 0u, "mixed not yet closed");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &tok, 3, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 3");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope mixed final");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_MIXED,
             "complete mixed reconciliation: MIXED, never COMPLETE");
    CHECK_EQ(s.commands_mixed, 1u, "mixed recorded");
    CHECK_EQ(s.commands_settled, 0u, "no command-level disposition");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 4: new commands following earlier settled commands — closure
     * never claims COMPLETE while admission remains open. */
    CHECK(gpu_env_open(&e, 2) == 0, "sequence environment cap 2");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "cmd1");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "cmd1 settled");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope after settle");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OPEN,
             "no COMPLETE while admission open");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok2),
             C30E_CCTV_CAPTURE_OK, "cmd2 after settled cmd1");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope after cmd2");
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_CAP, "cap closed");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OPEN, "cmd2 pending");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &tok2, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "cmd2 settled");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope complete");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_COMPLETE,
             "COMPLETE only with closed admission and full accounting");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 5: cap closure with legitimate pending settlements stays
     * OPEN until the pending obligations are reconciled. */
    CHECK(gpu_env_open(&e, 2) == 0, "pending environment cap 2");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "pending cmd1");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok2),
             C30E_CCTV_CAPTURE_OK, "pending cmd2");
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok3),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "cap refuses cmd3");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope pending");
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_CAP, "cap closed");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OPEN,
             "pending settlements keep closure open");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "settle after cap closure");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &tok2, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "second settlement");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope pending final");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_COMPLETE,
             "complete after legitimate settlements");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 6: an earlier observation-failure disposition is never
     * overwritten by a subsequent closure recomputation. (After an
     * emission loss the recorder producer honestly refuses further
     * records, so the closure is exercised through the parent-closure
     * reconciliation rather than another settlement emission.) */
    CHECK(gpu_env_open(&e, 4) == 0, "loss environment");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "cmd1 published");
    c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok2),
             C30E_CCTV_CAPTURE_EMISSION_LOSS, "cmd2 loss surfaced");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope loss");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OBSERVATION_FAILURE,
             "failure closure recorded");
    /* Parent closure reconciles the pending cmd1 into honest incomplete
     * metadata; the recomputation must NOT overwrite the failure
     * disposition (it would otherwise become INCOMPLETE). */
    (void)c30e_cctv_capture_envelope_end(e.ctx, e.moe);
    (void)c30e_cctv_capture_envelope_end(e.ctx, e.layer);
    (void)c30e_cctv_capture_envelope_end(e.ctx, e.fwd);
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope loss final");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OBSERVATION_FAILURE,
             "failure disposition is authoritative");
    CHECK_EQ(s.commands_settled, 0u, "nothing fabricated settled");
    CHECK_EQ(s.commands_unresolved, 2u, "lost and orphaned commands honest");
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize after loss");
    CHECK_EQ(ev->emission_loss, 1u, "evidence loss flag");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "quality degraded");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 7: identity exhaustion records the failure honestly; the
     * closure is never COMPLETE afterwards. */
    CHECK(gpu_env_open(&e, 4) == 0, "exhaustion environment");
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "cmd1");
    c30e_cctv_capture_test_force_context_identity_cursor(e.ctx, UINT64_MAX);
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "last identity command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED, "exhaustion refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope exhaustion");
    CHECK_EQ(s.observation_failure, 1u, "failure recorded");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_OBSERVATION_FAILURE,
             "exhaustion closure honest");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t50: M0-F05 — actual capacity admission. The reviewer-observed defect:
 * a cap-16 GPU profile was admitted against a 64-slot physical ring with
 * only 63 usable slots. */
static int t50_gpu_capacity_admission(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_gpu_scope scope;

    /* Part 1: the reviewer's exact configuration — a 64-slot physical
     * ring (63 usable) cannot carry the authorized 965-event allocation
     * and is refused before any GPU admission or emission; the accepted
     * CPU-only behaviour is preserved on the same context. */
    enabled_config(&cfg, 64);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "created");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "begin record");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_INVALID_STATE, "64-slot ring refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &scope),
             C30E_CCTV_CAPTURE_OK, "scope after refusal");
    CHECK_EQ(scope.admitted, 0u, "no GPU admission state created");
    CHECK_EQ(scope.gpu_events_emitted, 0u, "nothing emitted");
    c30e_cctv_capture_handle fwd = {0}, layer = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 17, C30E_PHASE_PREFILL,
                                             &fwd),
             C30E_CCTV_CAPTURE_OK, "CPU-only forward preserved");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, fwd, C30E_CAPTURE_LAYER,
                                              0, &layer),
             C30E_CCTV_CAPTURE_OK, "CPU-only layer preserved");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, layer),
             C30E_CCTV_CAPTURE_OK, "layer end");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, fwd),
             C30E_CCTV_CAPTURE_OK, "forward end");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "terminal preserved");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize CPU-only");
    CHECK_EQ(gpu_footage_count(ev), 0u, "zero GPU events");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "quality unchanged");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Part 2: the approved ring with an insufficient sink cannot drain
     * the planned allocation and is refused. */
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 1024;
    cfg.sink_capacity = 500;   /* test build: below ring-1, below 965 */
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated (sink 500)");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin 2");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "created 2");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_INVALID_STATE, "insufficient sink refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &scope),
             C30E_CCTV_CAPTURE_OK, "scope sink refusal");
    CHECK_EQ(scope.admitted, 0u, "no GPU admission state created");
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Part 3: a ring other than the approved 1,024-physical / 1,023-usable
     * configuration does not carry the authorized 965-of-1,023 allocation
     * accounting and is refused (the approved ring is preserved). */
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 2048;
    cfg.sink_capacity = 2047;
    cfg.recorder_byte_budget = 4ULL * 1024ULL * 1024ULL;
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated (ring 2048)");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin 3");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "created 3");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "non-approved ring refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &scope),
             C30E_CCTV_CAPTURE_OK, "scope ring refusal");
    CHECK_EQ(scope.admitted, 0u, "no GPU admission state created");
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Part 4: the approved configuration admits (control). */
    enabled_config(&cfg, 1024);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated (approved)");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin 4");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "created 4");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_OK, "approved configuration admitted");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &scope),
             C30E_CCTV_CAPTURE_OK, "scope approved");
    CHECK_EQ(scope.admitted, 1u, "admitted");
    CHECK_EQ(scope.version, 2u, "scope version");
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Part 5: runtime-OFF noninterference for the additive slice
     * interface (the accepted constructors are covered by t35). */
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_OFF;
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture_context_init(&ctx, &cfg);
    c30e_cctv_gpu_token zero_tok;
    memset(&zero_tok, 0, sizeof(zero_tok));
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 ctx, &zero_tok, 1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_DISABLED, "settle_slice disabled");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &scope),
             C30E_CCTV_CAPTURE_DISABLED, "scope disabled");
    CHECK_EQ(c30e_cctv_capture_is_runtime_enabled(), 0, "recorder stays OFF");
    c30e_cctv_capture_test_reset();
    return 0;
}

/* E2.3c1-M0R2: focused deterministic regressions for the residual
 * obligations 1-4 (exact slice accounting, authoritative final scope
 * closure, fixture-only outcome isolation, exact context identity). */

/* t51: M0R2 obligation 1 — exact slice accounting. The reviewer's exact
 * reproduction (a three-slice 300-unit command with slice 1 settled at
 * 300 units), the settlement-mode bypass, and incomplete slice coverage.
 */
static int t51_gpu_exact_slice_accounting(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token t1, t2;
    memset(&t1, 0, sizeof(t1)); memset(&t2, 0, sizeof(t2));
    c30e_cctv_gpu_scope s;

    /* The reviewer's reproduction: slice 1 settled with the full 300
     * units of a three-slice command must be refused as an incorrect
     * per-slice quantity, without modifying the bitmap or counters. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 300);
    f.dispatch_count = 3;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t1),
             C30E_CCTV_CAPTURE_OK, "three-slice command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t1, 1, 300, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "incorrect slice quantity refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope after quantity refusal");
    CHECK_EQ(s.commands_settled, 0u, "no settlement on refusal");
    CHECK_EQ(s.gpu_events_emitted, 4u, "refusal emitted nothing");
    CHECK_EQ(s.settlement_refusals, 1u, "quantity refusal counted");
    /* The bitmap is unmodified: the correct settlement of slice 1 (and
     * the remaining slices) still succeeds. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t1, 1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "correct slice 1 after refusal");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t1, 2, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "correct slice 2");

    /* Settlement-mode bypass: the aggregate interface cannot supply the
     * unidentified remainder of a multi-slice command. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "aggregate bypass refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope after bypass refusal");
    CHECK_EQ(s.settlement_refusals, 2u, "bypass refusal counted");
    CHECK_EQ(s.commands_settled, 0u, "bypass settled nothing");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t1, 3, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "exact final slice");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope complete");
    CHECK_EQ(s.commands_settled, 1u, "complete coverage settled");

    /* Incomplete slice coverage: no command-level fact until every
     * declared slice has received exactly one complete disposition. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 100);
    f.dispatch_count = 4;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t2),
             C30E_CCTV_CAPTURE_OK, "four-slice command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 1, 25, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 1 of 4");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 3, 25, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 3 of 4");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope incomplete coverage");
    CHECK_EQ(s.commands_settled, 1u, "incomplete coverage: no fact");
    /* An incorrect quantity on an unsettled slice is refused without
     * marking it; the corrected settlement still succeeds. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 2, 24, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "incorrect quantity on slice 2");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 2, 25, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "corrected slice 2");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t2, 4, 25, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 4 of 4");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope final");
    CHECK_EQ(s.commands_settled, 2u, "complete coverage settled");
    CHECK_EQ(s.settlement_refusals, 3u, "all refusals counted");

    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    /* 2 commands x (4 chain + 1 CONSUMED) = 10 GPU events. */
    CHECK_EQ(gpu_footage_count(ev), 10u, "GPU event count");
    size_t consumed = 0, discarded = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        if (ev->events[i].gpu.gpu_state == C30E_GPU_CONSUMED) consumed++;
        if (ev->events[i].gpu.gpu_state == C30E_GPU_DISCARDED) discarded++;
    }
    CHECK_EQ(consumed, 2u, "two CONSUMED facts");
    CHECK_EQ(discarded, 0u, "no DISCARDED facts");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t52: M0R2 obligation 2 — authoritative final scope closure. A
 * finalized GPU scope never remains OPEN: the owning forward's end,
 * cancellation or abandonment closes admission explicitly, cap closure
 * stays the first authoritative reason, and an empty scope records
 * NO_COMMANDS without a completeness claim. */
static int t52_gpu_final_scope_closure(void) {
    gpu_env e;
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token tok;
    c30e_cctv_gpu_scope s;
    c30e_cctv_evidence *ev = NULL;

    /* Part 1: below cap — forward end closes admission (normal FORWARD
     * closure) and the finalized scope is COMPLETE within the declared
     * observation scope, never OPEN. */
    CHECK(gpu_env_open(&e, 16) == 0, "below-cap environment");
    memset(&tok, 0, sizeof(tok));
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "settled");
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope finalized");
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_FORWARD_CLOSED,
             "forward end closed admission below cap");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_COMPLETE,
             "finalized scope COMPLETE, never OPEN");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 2: cap closure remains the first authoritative reason (not
     * overwritten by the later normal forward closure). */
    CHECK(gpu_env_open(&e, 1) == 0, "cap environment");
    memset(&tok, 0, sizeof(tok));
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "command at cap");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope at cap");
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_CAP,
             "cap closed admission");   /* mid-forward check via scope */
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "settled");
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize cap");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope cap final");
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_CAP,
             "cap reason preserved over forward closure");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_COMPLETE, "cap scope complete");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 3: empty scope — explicit NO_COMMANDS, no completeness claim,
     * no fabricated events. */
    CHECK(gpu_env_open(&e, 16) == 0, "empty environment");
    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close empty request");
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize empty");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope empty");
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_FORWARD_CLOSED,
             "forward end closed admission");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_NO_COMMANDS,
             "empty scope explicit, not a completeness claim");
    CHECK_EQ(gpu_footage_count(ev), 0u, "no GPU footage invented");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 4: cancellation closes the owning forward's admission; a
     * pending command stays honestly incomplete. */
    CHECK(gpu_env_open(&e, 16) == 0, "cancel environment");
    memset(&tok, 0, sizeof(tok));
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "pending command");
    CHECK_EQ(c30e_cctv_capture_envelope_abort(e.ctx, e.fwd),
             C30E_CCTV_CAPTURE_OK, "request cancellation");
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize cancelled");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope cancelled");
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_FORWARD_CLOSED,
             "cancellation closed admission");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_INCOMPLETE,
             "pending unresolved stays incomplete");
    CHECK_EQ(s.commands_unresolved, 1u, "honest unresolved");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&e.ctx);

    /* Part 5: abandonment (finalize with the forward still open) closes
     * admission and reconciles pending commands honestly. */
    CHECK(gpu_env_open(&e, 16) == 0, "abandon environment");
    memset(&tok, 0, sizeof(tok));
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "pending command 2");
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize with open forward");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope abandoned");
    CHECK_EQ(s.admission_closed[0], C30E_GPU_ADMISSION_FORWARD_CLOSED,
             "abandonment closed admission");
    CHECK_EQ(s.closure[0], C30E_GPU_CLOSURE_INCOMPLETE,
             "abandoned pending stays incomplete");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t53: M0R2 obligation 3 — fixture-only outcome isolation. The
 * production entry point rejects every fixture-only outcome marker,
 * including the test-injected refusal reason; any unknown outcome
 * dimension required for complete observation stays explicitly
 * incomplete even when another terminal dimension is known. */
static int t53_gpu_fixture_only_isolation(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token tok;
    c30e_cctv_gpu_scope s0, s1;
    memset(&tok, 0, sizeof(tok));
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s0),
             C30E_CCTV_CAPTURE_OK, "scope baseline");

    /* The reviewer's reproduction: a NOT_SUBMITTED command carrying the
     * fixture-only C30E_GPU_REFUSAL_TEST_INJECTED refusal reason is
     * rejected through the production entry point. */
    gpu_facts_refused(&f, C30E_GPU_REFUSAL_TEST_INJECTED);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "fixture-only refusal reason rejected");
    CHECK_EQ(tok.command_id, 0u, "no token for fixture-only marker");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope after rejection");
    CHECK_EQ(s1.gpu_events_emitted, s0.gpu_events_emitted,
             "rejection emitted nothing");
    CHECK_EQ(s1.commands_admitted[0], 0u, "no command admitted");

    /* The test-only injection carrier rejects the marker too. */
    gpu_facts_refused(&f, C30E_GPU_REFUSAL_TEST_INJECTED);
    f.injected = 1;
    CHECK_EQ(c30e_cctv_capture_test_gpu_command_result_injected(
                 e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_INVALID_STATE,
             "test carrier rejects fixture-only refusal");

    /* The production refusal taxonomy remains fully accepted. */
    static const uint8_t refusals[5] = {
        C30E_GPU_REFUSAL_ADMISSION, C30E_GPU_REFUSAL_ARGUMENT,
        C30E_GPU_REFUSAL_RESOLVE, C30E_GPU_REFUSAL_RESOURCE,
        C30E_GPU_REFUSAL_ENCODE};
    for (unsigned r = 0; r < 5; r++) {
        gpu_facts_refused(&f, refusals[r]);
        CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
                 C30E_CCTV_CAPTURE_OK, "production refusal accepted");
        CHECK(tok.command_id != 0, "production refusal token");
    }

    /* An unknown effective terminal dimension stays explicitly
     * incomplete even though the observed terminal is known: the footage
     * preserves the observed completion, and the closure is INCOMPLETE —
     * never a complete-observation claim. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    f.effective_terminal = C30E_GPU_TERMINAL_UNKNOWN;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "effective-unknown accepted incomplete");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope effective-unknown");
    CHECK_EQ(s1.commands_incomplete, 1u, "unknown dimension recorded");
    CHECK_EQ(s1.closure[0], C30E_GPU_CLOSURE_INCOMPLETE,
             "incomplete observation never complete");

    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    /* 5 production REFUSED records + the effective-unknown command's
     * ENCODE+COMMIT+COMPLETED chain = 8 GPU events. */
    CHECK_EQ(gpu_footage_count(ev), 8u, "GPU event count");
    size_t completed = 0, errors = 0, refused = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        if (g->gpu_state == C30E_GPU_COMPLETED) completed++;
        if (g->gpu_state == C30E_GPU_ERROR) errors++;
        if (g->gpu_state == C30E_GPU_REFUSED) refused++;
    }
    CHECK_EQ(refused, 5u, "five production refusals");
    CHECK_EQ(completed, 1u, "observed completion preserved");
    CHECK_EQ(errors, 0u, "no fabricated error");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* t54: M0R2 obligation 4 — exact context identity. The settlement token
 * is a bounded typed representation carrying the FULL adapter-owned
 * capture/request identity plus the command identity; settlement compares
 * the complete identity exactly (no hashed aliasing), and a stale token
 * from a destroyed context is rejected even when the command number
 * collides. */
static int t54_gpu_exact_context_identity(void) {
    gpu_env a;
    CHECK(gpu_env_open(&a, 16) == 0, "context A");
    const c30e_cctv_capture_identity *idA =
        c30e_cctv_capture_get_identity(a.ctx);
    CHECK(idA != NULL, "A identity available");
    c30e_cctv_gpu_command_facts f;
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    c30e_cctv_gpu_token tokA;
    memset(&tokA, 0, sizeof(tokA));
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(a.ctx, a.moe, &f, &tokA),
             C30E_CCTV_CAPTURE_OK, "context A command");
    /* The token carries the full adapter-owned capture/request identity
     * and the run-local command identity. */
    CHECK(memcmp(tokA.capture_id, idA->capture_id,
                 sizeof(tokA.capture_id)) == 0, "token carries capture id");
    CHECK(memcmp(tokA.request_id, idA->request_id,
                 sizeof(tokA.request_id)) == 0, "token carries request id");
    CHECK_EQ(tokA.command_id, 1u, "token carries command identity");
    CHECK_EQ(gpu_close_request(a.ctx, &a), 0, "close A");
    c30e_cctv_evidence *evA = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(a.ctx, &evA), C30E_CCTV_CAPTURE_OK,
             "finalize A");
    c30e_cctv_capture_evidence_release(evA);
    (void)c30e_cctv_capture_context_destroy(&a.ctx);

    /* Context B: the per-context identity sequence restarts, so B's
     * first command collides with A's in command number and footage
     * task identity — but the complete-identity tokens are distinct. */
    gpu_env b;
    CHECK(gpu_env_open(&b, 16) == 0, "context B");
    const c30e_cctv_capture_identity *idB =
        c30e_cctv_capture_get_identity(b.ctx);
    c30e_cctv_gpu_token tokB, tokB2;
    memset(&tokB, 0, sizeof(tokB)); memset(&tokB2, 0, sizeof(tokB2));
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(b.ctx, b.moe, &f, &tokB),
             C30E_CCTV_CAPTURE_OK, "context B colliding command");
    CHECK_EQ(tokB.command_id, 1u, "colliding command number");
    CHECK(memcmp(tokA.capture_id, tokB.capture_id,
                 sizeof(tokA.capture_id)) != 0,
          "distinct assigned capture identities");
    CHECK(memcmp(tokA.request_id, tokB.request_id,
                 sizeof(tokA.request_id)) != 0,
          "distinct assigned request identities");
    CHECK(memcmp(&tokA, &tokB, sizeof(tokA)) != 0,
          "complete-identity tokens distinct (no hash aliasing)");

    /* The stale A token is rejected by both settlement interfaces:
     * nothing emitted, no disposition modified. */
    c30e_cctv_gpu_scope s0, s1;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(b.ctx, &s0),
             C30E_CCTV_CAPTURE_OK, "scope before stale");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 b.ctx, &tokA, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_INVALID_STATE, "stale aggregate refused");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 b.ctx, &tokA, 1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_INVALID_STATE, "stale slice refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(b.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope after stale");
    CHECK_EQ(s1.gpu_events_emitted, s0.gpu_events_emitted,
             "stale refusals emitted nothing");
    CHECK_EQ(s1.commands_settled, 0u, "stale refusals changed no disposition");

    /* B's own complete-identity tokens settle only B's own commands. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 50);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(b.ctx, b.moe, &f, &tokB2),
             C30E_CCTV_CAPTURE_OK, "context B second command");
    CHECK(memcmp(tokA.capture_id, idB->capture_id,
                 sizeof(tokA.capture_id)) != 0, "A identity not B's");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 b.ctx, &tokB, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "own token settles own command");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(b.ctx, &s1),
             C30E_CCTV_CAPTURE_OK, "scope settled");
    CHECK_EQ(s1.commands_settled, 1u, "exactly one settled");
    CHECK_EQ(gpu_close_request(b.ctx, &b), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(b.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&b.ctx);
    size_t consumed = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        if (ev->events[i].gpu.gpu_state == C30E_GPU_CONSUMED) consumed++;
    }
    CHECK_EQ(consumed, 1u, "exactly one consumption fact");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
    c30e_cctv_capture_test_reset();
    return 0;
}

/* E2.3c1-M0R3: the final exact settlement closure regression. Both
 * independently reproduced findings are reproduced against the corrected
 * tree: (A) two partial aggregate CONSUMED(50) calls must not settle a
 * 100-unit single-output command; (B) aggregate CONSUMED(50) followed by
 * identified slice 1 CONSUMED(100) must not settle despite reconciling
 * 150 of 100 published units. Rejected operations emit nothing and leave
 * the accounting intact except the refusal counters; a subsequent
 * legitimate complete settlement succeeds. */
static int t55_gpu_exact_settlement_closure(void) {
    gpu_env e;
    CHECK(gpu_env_open(&e, 16) == 0, "environment");
    c30e_cctv_gpu_command_facts f;
    c30e_cctv_gpu_token t1, t2, t3, t4, t5;
    memset(&t1, 0, sizeof(t1)); memset(&t2, 0, sizeof(t2));
    memset(&t3, 0, sizeof(t3)); memset(&t4, 0, sizeof(t4));
    memset(&t5, 0, sizeof(t5));
    c30e_cctv_gpu_scope s;

    /* Finding A: partial aggregate quantities are refused before any
     * settlement state is modified; the accounting stays intact and the
     * subsequent legitimate complete settlement succeeds. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t1),
             C30E_CCTV_CAPTURE_OK, "gemv command");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope A0");
    CHECK_EQ(s.gpu_events_emitted, 4u, "chain emitted");
    CHECK_EQ(s.commands_settled, 0u, "nothing settled");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "partial aggregate refused");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "repeated partial refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope A1");
    CHECK_EQ(s.commands_settled, 0u, "refusals settled nothing");
    CHECK_EQ(s.gpu_events_emitted, 4u, "refusals emitted nothing");
    CHECK_EQ(s.settlement_refusals, 2u, "refusals counted");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "complete settlement after refusals");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope A2");
    CHECK_EQ(s.commands_settled, 1u, "settled once");
    CHECK_EQ(s.gpu_events_emitted, 5u, "settlement emitted");

    /* An excessive quantity is refused before any state change; the
     * subsequent legitimate complete settlement still succeeds. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t2),
             C30E_CCTV_CAPTURE_OK, "gemv command 2");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t2, 150, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED, "excessive quantity refused");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope excessive");
    CHECK_EQ(s.commands_settled, 1u, "excessive refusal settled nothing");
    CHECK_EQ(s.settlement_refusals, 3u, "excessive refusal counted");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t2, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "complete after excessive refusal");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope B0");
    CHECK_EQ(s.commands_settled, 2u, "two settled");

    /* Finding B: mixing is prevented in both directions. Identified
     * (slice) settlement is refused for a single-output command; the
     * accounting stays intact and the legitimate aggregate settlement
     * succeeds. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_GEMV, 100);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t3),
             C30E_CCTV_CAPTURE_OK, "gemv command 3");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t3, 1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "slice settlement refused for single-output command");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope slice-refusal");
    CHECK_EQ(s.commands_settled, 2u, "slice refusal settled nothing");
    CHECK_EQ(s.settlement_refusals, 4u, "slice refusal counted");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t3, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "aggregate complete after slice refusal");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope C0");
    CHECK_EQ(s.commands_settled, 3u, "three settled");

    /* Aggregate settlement is refused for a MULTI command, including the
     * multiplicity-one case; the exact slice settlement succeeds. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 100);
    f.dispatch_count = 1;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t4),
             C30E_CCTV_CAPTURE_OK, "multiplicity-one MULTI command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 e.ctx, &t4, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_UNSUPPORTED,
             "aggregate refused for MULTI command");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope multi-aggregate");
    CHECK_EQ(s.commands_settled, 3u, "aggregate refusal settled nothing");
    CHECK_EQ(s.settlement_refusals, 5u, "aggregate refusal counted");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t4, 1, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "multiplicity-one slice settles");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope D0");
    CHECK_EQ(s.commands_settled, 4u, "four settled");

    /* Legitimate incremental reconciliation across distinct identified
     * slices and mixed-disposition semantics are preserved. */
    gpu_facts_happy(&f, C30E_GPU_COMMAND_MULTI, 100);
    f.dispatch_count = 2;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(e.ctx, e.moe, &f, &t5),
             C30E_CCTV_CAPTURE_OK, "two-slice command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t5, 1, 50, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 1 incremental");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope incremental");
    CHECK_EQ(s.commands_settled, 4u, "incremental slice: no fact yet");
    CHECK_EQ(c30e_cctv_capture_gpu_command_settle_slice(
                 e.ctx, &t5, 2, 50, C30E_GPU_DISPOSITION_DISCARDED),
             C30E_CCTV_CAPTURE_OK, "slice 2 mixed complete");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(e.ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope final");
    CHECK_EQ(s.commands_settled, 4u, "mixed: no command-level fact");
    CHECK_EQ(s.commands_mixed, 1u, "mixed unavailable preserved");
    CHECK_EQ(s.settlement_refusals, 5u, "all refusals counted");

    CHECK_EQ(gpu_close_request(e.ctx, &e), 0, "close request");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(e.ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    (void)c30e_cctv_capture_context_destroy(&e.ctx);
    /* 5 commands x 4 chain + 4 CONSUMED settlements (the mixed command
     * emits none) = 24 GPU events. */
    CHECK_EQ(gpu_footage_count(ev), 24u, "GPU event count");
    CHECK_EQ(ev->event_count, 36u, "footage size");
    size_t consumed = 0, discarded = 0, errors = 0;
    uint64_t consumed_ids[8];
    size_t n_consumed = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_GPU) continue;
        const c30e_cctv_gpu_event *g = &ev->events[i].gpu;
        if (g->gpu_state == C30E_GPU_CONSUMED) {
            CHECK(g->host_consumed_ns != 0, "consumption instant present");
            if (n_consumed < 8) consumed_ids[n_consumed] = g->command_id;
            n_consumed++;
            consumed++;
        }
        if (g->gpu_state == C30E_GPU_DISCARDED) discarded++;
        if (g->gpu_state == C30E_GPU_ERROR) errors++;
    }
    CHECK_EQ(consumed, 4u, "four CONSUMED facts");
    CHECK_EQ(discarded, 0u, "no DISCARDED fact (mixed unavailable)");
    CHECK_EQ(errors, 0u, "no error facts");
    CHECK(n_consumed == 4 && consumed_ids[0] == 1u && consumed_ids[1] == 2u &&
          consumed_ids[2] == 3u && consumed_ids[3] == 4u,
          "settlement facts belong to commands 1-4");
    CHECK_EQ(ev->emission_loss, 0u, "no loss");
    CHECK_EQ(ev->quality_status, C30E_CCTV_CAPTURE_OK, "quality");
    CHECK(verify_equations(&ev->final_stats) == 0, "equations balance");
    c30e_cctv_capture_evidence_release(ev);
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
    RUN_FIXTURE(t30_two_forward_validator_qualification);
    RUN_FIXTURE(t31_reserved_terminal_capacity);
    RUN_FIXTURE(t32_failure_semantics_consistency);
    RUN_FIXTURE(t33_pre_admission_lifecycle_reservation);
    RUN_FIXTURE(t34_lifecycle_transition_matrix);
    RUN_FIXTURE(t35_gpu_profile_admission);
    RUN_FIXTURE(t36_gpu_command_lifecycle);
    RUN_FIXTURE(t37_gpu_refusal_error_malformed);
    RUN_FIXTURE(t38_gpu_multi_reconciliation);
    RUN_FIXTURE(t39_gpu_cap_and_two_forward);
    RUN_FIXTURE(t40_gpu_admission_vs_settlement);
    RUN_FIXTURE(t41_gpu_parent_and_request_cancellation);
    RUN_FIXTURE(t42_gpu_identity_ownership_privacy);
    RUN_FIXTURE(t43_gpu_loss_accounting);
    RUN_FIXTURE(t44_gpu_validator_compatibility);
    RUN_FIXTURE(t45_gpu_capacity_965_plan);
    RUN_FIXTURE(t46_gpu_fact_validation_matrix);
    RUN_FIXTURE(t47_gpu_multi_slice_reconciliation);
    RUN_FIXTURE(t48_gpu_context_bound_tokens);
    RUN_FIXTURE(t49_gpu_scope_closure_authority);
    RUN_FIXTURE(t50_gpu_capacity_admission);
    RUN_FIXTURE(t51_gpu_exact_slice_accounting);
    RUN_FIXTURE(t52_gpu_final_scope_closure);
    RUN_FIXTURE(t53_gpu_fixture_only_isolation);
    RUN_FIXTURE(t54_gpu_exact_context_identity);
    RUN_FIXTURE(t55_gpu_exact_settlement_closure);
    fprintf(stderr, "\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
