#include "c30e_cctv_capture.h"

#include <limits.h>
#include <pthread.h>
#include <string.h>
#include <time.h>

#if C30E_CCTV_COMPILE_ENABLED
#include <stdlib.h>
#endif

#define CAPTURE_EVIDENCE_VERSION 1u
#define CLEANUP_ATTEMPT_LIMIT 2u
#define COMPUTE_TASK_LIMIT 726u
#define COMPUTE_STACK_LIMIT 4u

/*
 * E2.3c1-A-R2 R1-F01 supported topology binding (contract §1.4): the typed
 * computational profile binds to the currently supported Qwen3.6-35B-A3B
 * configuration in qwen36.c, whose layer default is interleaved attention,
 * is_attn[i] = (i % 4 == 3), over 40 layers (10 Attention layers 3,7,...,39
 * and 30 DeltaNet layers). Configurations outside this binding (different
 * layer count, attention/DeltaNet split or phase) are not covered by the
 * profile: such observations are explicitly refused rather than silently
 * substituted with an assumed topology.
 */
enum {
    C30E_CAPTURE_TOPOLOGY_LAYERS = 40u,
    C30E_CAPTURE_TOPOLOGY_ATTENTION_PERIOD = 4u,
    C30E_CAPTURE_TOPOLOGY_ATTENTION_PHASE = 3u
};

typedef struct {
    uint64_t id, parent, started;
    uint64_t rows;
    uint32_t forward, layer;
    uint8_t kind, phase;
} capture_frame;

enum {
    CLEANUP_RETIRE = 1u << 0,
    CLEANUP_DISCARD = 1u << 1,
    CLEANUP_UNBIND = 1u << 2,
    CLEANUP_SHUTDOWN = 1u << 3
};

enum {
    CAPTURE_FAIL_INIT = 1u << 0,
    CAPTURE_FAIL_REGISTER = 1u << 1,
    CAPTURE_FAIL_BIND = 1u << 2,
    CAPTURE_FAIL_COLLECT = 1u << 3,
    CAPTURE_FAIL_RETIRE = 1u << 4,
    CAPTURE_FAIL_DISCARD = 1u << 5,
    CAPTURE_FAIL_UNBIND = 1u << 6,
    CAPTURE_FAIL_SHUTDOWN = 1u << 7,
    CAPTURE_FAIL_COMMIT = 1u << 8
};

struct c30e_cctv_capture {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_state state;
    c30e_cctv_capture_status status;
    c30e_cctv_capture_status quality_status;
    c30e_cctv_capture_identity identity;
    c30e_cctv_run_manifest manifest;
    c30e_cctv_sink sink;
    c30e_cctv_evidence *evidence;
    pthread_t owner;
    uint64_t identity_cursor;
    uint64_t emission_attempts;
    uint64_t emission_refusals;
    uint64_t aggregate_allocation_bound;
    uint64_t sink_allocation_bytes;
    uint32_t cleanup_error_mask;
    uint8_t owner_set;
    uint8_t recorder_owned;
    uint8_t producer_registered;
    uint8_t producer_retired;
    uint8_t collector_bound;
    uint8_t collector_unbound;
    uint8_t recorder_shutdown;
    uint8_t emission_loss;
    uint8_t collection_failure;
    uint8_t sink_overflow;
    uint8_t discarded_events;
    uint8_t abandoned;
    uint8_t collect_calls;
    uint8_t cleanup_attempts[4];
    uint32_t producer_id;
    uint32_t compute_events, forward_count, current_forward;
    /* Layer/operation envelope events emitted in the current forward. The
     * per-layer seen arrays hard-cap this at 120 per forward (40 layers +
     * 40 operations + 40 MoE begins); the >360 backstop below is a
     * deliberately loose secondary bound. The global COMPUTE_TASK_LIMIT
     * remains the hard two-forward bound. This counter is per forward so
     * the second admitted forward is not rejected by the first forward's
     * emission. */
    uint32_t forward_events;
    /* E2.3c1-A-R4 R3-F01: request lifecycle accounting. The typed
     * computational profile reserves three lifecycle records: two
     * nonterminal request admission records and one DEDICATED request
     * terminal record. `lifecycle_nonterminal` counts nonterminal
     * records; `lifecycle_terminal` marks that the dedicated terminal
     * slot has been consumed. Pre-forward emissions run in accepted
     * legacy mode (counted, not refused); once the typed profile is
     * engaged the terminal reservation is protected: nonterminal records
     * may consume only the two nonterminal slots, the terminal is
     * emittable exactly once, and no further forward is admitted after
     * the terminal. Legacy contexts outside the typed profile are
     * unchanged. */
    uint32_t lifecycle_nonterminal;
    uint8_t lifecycle_terminal;
    uint8_t seen_layers[2][40], seen_operations[2][40], seen_moe[2][40];
    uint8_t detailed_closed, stack_size;
    capture_frame stack[COMPUTE_STACK_LIMIT];
    c30e_cctv_capture_scope scope;
};

static c30e_cctv_capture g_disabled_context = {
    .state = C30E_CCTV_CAPTURE_STATE_DISABLED,
    .status = C30E_CCTV_CAPTURE_DISABLED,
    .quality_status = C30E_CCTV_CAPTURE_DISABLED
};

#ifdef C30E_CCTV_CAPTURE_TEST
static uint32_t g_test_fail_operations;
static uint64_t g_test_identity_cursor;
static uint64_t g_test_adapter_allocation_count;
static uint64_t g_test_fail_allocation_index;
static int g_test_fail_clock;
static uint64_t g_test_force_clock_ns;
static int g_test_force_clock_enabled;
/* Isolated qualification-phase markers. Last-value semantics: one capture at
 * a time. These are measurement infrastructure only; they never influence
 * admission, emission or cleanup decisions. */
static uint64_t g_test_phase_ns[C30E_CAPTURE_PHASE_COUNT];

/* Marker clock: independent of observation clock failure injection. */
static uint64_t phase_clock_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0 ||
        ts.tv_sec < 0 || ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000L)
        return 0;
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static void mark_phase(int index) {
    if (index >= 0 && index < C30E_CAPTURE_PHASE_COUNT)
        g_test_phase_ns[index] = phase_clock_ns();
}
#endif

#if C30E_CCTV_COMPILE_ENABLED
static bool test_fail_allocation(void) {
#ifdef C30E_CCTV_CAPTURE_TEST
    g_test_adapter_allocation_count++;
    if (g_test_fail_allocation_index == g_test_adapter_allocation_count) {
        g_test_fail_allocation_index = 0;
        return true;
    }
#endif
    return false;
}

static void *capture_calloc(size_t count, size_t size) {
    if (test_fail_allocation()) return NULL;
    return calloc(count, size);
}

static bool checked_add_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (!out || a > UINT64_MAX - b) return false;
    *out = a + b;
    return true;
}

static bool checked_mul_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (!out || (b != 0 && a > UINT64_MAX / b)) return false;
    *out = a * b;
    return true;
}

static uint32_t normalized_ring_capacity(uint32_t requested) {
    if (requested < C30E_CCTV_RING_MIN_CAPACITY ||
        requested > C30E_CCTV_RING_MAX_CAPACITY) return 0;
    uint32_t value = C30E_CCTV_RING_MIN_CAPACITY;
    while (value < requested) {
        if (value > C30E_CCTV_RING_MAX_CAPACITY / 2u) return 0;
        value <<= 1;
    }
    return value;
}

/* True only for the Attention layers of the supported interleaved
 * topology binding (contract §1.4 / R1-F01). */
static bool capture_topology_is_attention(uint32_t layer) {
    return layer < C30E_CAPTURE_TOPOLOGY_LAYERS &&
           (layer % C30E_CAPTURE_TOPOLOGY_ATTENTION_PERIOD) ==
               C30E_CAPTURE_TOPOLOGY_ATTENTION_PHASE;
}

/* E2.3c1-A-R4 R3-F01: the typed lifecycle reservation is three records —
 * two nonterminal request admission records plus one dedicated request
 * terminal record — preserving the approved 726 computational + 3
 * lifecycle + 76 reserved C30d + 218 unallocated budget. */
#define LIFECYCLE_NONTERMINAL_RESERVATION 2u
#define LIFECYCLE_TERMINAL_RESERVATION    1u

/*
 * Request lifecycle record classification. COMPLETED and CANCELLED are the
 * normal/cancelled request-terminal outcomes (contract §5.1 terminal
 * dispositions); every other allowlisted state is nonterminal. The
 * terminal slot is dedicated: no nonterminal record may consume it.
 */
static bool capture_lifecycle_is_terminal(c30e_task_state task_state) {
    return task_state == C30E_TASK_COMPLETED ||
           task_state == C30E_TASK_CANCELLED;
}

static bool next_identity(c30e_cctv_capture *ctx, uint64_t max_value,
                          uint64_t *out) {
    if (!ctx || !out || ctx->identity_cursor == 0 ||
        ctx->identity_cursor > max_value) return false;
    *out = ctx->identity_cursor;
    if (ctx->identity_cursor == UINT64_MAX) {
        ctx->identity_cursor = 0;
    } else {
        ctx->identity_cursor++;
    }
    return true;
}
#endif

void c30e_cctv_capture_config_set_defaults(c30e_cctv_capture_config *cfg) {
    if (!cfg) return;
    cfg->ring_capacity = 1024u;
    cfg->sink_capacity = 1023u;
    cfg->byte_budget = C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX;
    cfg->recorder_byte_budget = C30E_CCTV_CAPTURE_RECORDER_BUDGET_DEFAULT;
    cfg->runtime_tier = C30E_CCTV_TIER_OFF;
}

void c30e_cctv_capture_context_init(c30e_cctv_capture **out,
                                   const c30e_cctv_capture_config *cfg_in) {
    if (!out) return;
    *out = NULL;

    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    if (cfg_in) cfg = *cfg_in;

    if (!C30E_CCTV_COMPILE_ENABLED || cfg.runtime_tier == C30E_CCTV_TIER_OFF) {
        *out = &g_disabled_context;
        return;
    }

#if C30E_CCTV_COMPILE_ENABLED
    uint32_t actual_ring = normalized_ring_capacity(cfg.ring_capacity);
    if (!actual_ring ||
        (cfg.runtime_tier != C30E_CCTV_TIER_BASELINE &&
         cfg.runtime_tier != C30E_CCTV_TIER_DETAILED) ||
        cfg.sink_capacity == 0 ||
        cfg.sink_capacity > C30E_CCTV_RING_MAX_CAPACITY ||
        cfg.byte_budget == 0 ||
        cfg.byte_budget > C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX ||
        cfg.recorder_byte_budget == 0 ||
        cfg.recorder_byte_budget > cfg.byte_budget) return;

#ifndef C30E_CCTV_CAPTURE_TEST
    if (cfg.sink_capacity < actual_ring - 1u) return;
#endif

    cfg.ring_capacity = actual_ring;
    uint64_t sink_bytes = 0;
    uint64_t total = cfg.recorder_byte_budget;
    bool size_ok =
        checked_mul_u64(cfg.sink_capacity, sizeof(c30e_cctv_event), &sink_bytes) &&
        checked_add_u64(total, sink_bytes, &total) &&
        checked_add_u64(total, sizeof(c30e_cctv_capture), &total) &&
        checked_add_u64(total, sizeof(c30e_cctv_evidence), &total);
    if (!size_ok || total > cfg.byte_budget) return;

    c30e_cctv_capture *ctx = capture_calloc(1, sizeof(*ctx));
    if (!ctx) return;
    ctx->evidence = capture_calloc(1, sizeof(*ctx->evidence));
    if (!ctx->evidence) {
        free(ctx);
        return;
    }
    if (test_fail_allocation() ||
        c30e_cctv_sink_init(&ctx->sink, cfg.sink_capacity) != C30E_CCTV_OK) {
        free(ctx->evidence);
        free(ctx);
        return;
    }
    ctx->cfg = cfg;
    ctx->aggregate_allocation_bound = total;
    ctx->sink_allocation_bytes = sink_bytes;
    ctx->state = C30E_CCTV_CAPTURE_STATE_ELIGIBLE;
    ctx->status = C30E_CCTV_CAPTURE_OK;
    ctx->quality_status = C30E_CCTV_CAPTURE_OK;
    ctx->identity_cursor = 1;
    ctx->scope.version = 1;
    ctx->scope.declared_profile = 1;
    ctx->scope.intentional_exclusions =
        C30E_CAPTURE_EXCLUDE_VERIFY | C30E_CAPTURE_EXCLUDE_SPECULATIVE |
        C30E_CAPTURE_EXCLUDE_ROLLBACK | C30E_CAPTURE_EXCLUDE_ACCELERATED |
        C30E_CAPTURE_EXCLUDE_UNSUPPORTED_TOPOLOGY;
    ctx->scope.declared_forward_limit = 2;
#ifdef C30E_CCTV_CAPTURE_TEST
    if (g_test_identity_cursor != 0) {
        ctx->identity_cursor = g_test_identity_cursor;
        g_test_identity_cursor = 0;
    }
#endif
    ctx->producer_id = UINT32_MAX;
    *out = ctx;
#endif
}

static bool is_disabled(const c30e_cctv_capture *ctx) {
    return !ctx || ctx == &g_disabled_context ||
           ctx->state == C30E_CCTV_CAPTURE_STATE_DISABLED;
}

#if C30E_CCTV_COMPILE_ENABLED
static c30e_cctv_capture_status finish_envelope(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle, bool aborting);

static bool is_owner_thread(const c30e_cctv_capture *ctx) {
    return !ctx->owner_set || pthread_equal(ctx->owner, pthread_self()) != 0;
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_get_status(
    const c30e_cctv_capture *ctx) {
    return ctx ? ctx->status : C30E_CCTV_CAPTURE_INVALID_STATE;
}

uint32_t c30e_cctv_capture_get_cleanup_error_mask(
    const c30e_cctv_capture *ctx) {
    return ctx ? ctx->cleanup_error_mask : 0u;
}

c30e_cctv_capture_state c30e_cctv_capture_get_state(
    const c30e_cctv_capture *ctx) {
    return ctx ? ctx->state : C30E_CCTV_CAPTURE_STATE_FAILED;
}

const c30e_cctv_capture_identity *c30e_cctv_capture_get_identity(
    const c30e_cctv_capture *ctx) {
    return ctx && !is_disabled(ctx) ? &ctx->identity : NULL;
}

c30e_cctv_capture_status c30e_cctv_capture_get_forward_identity(
    const c30e_cctv_capture *ctx, uint32_t forward_index,
    uint32_t *out_forward_id) {
    if (!ctx || !out_forward_id)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    /* Only admitted forwards are readable; the identity is copied from the
     * adapter's bounded scope metadata, never from mutable context or
     * recorder storage. */
    if (forward_index >= ctx->scope.selected_forward_count)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    *out_forward_id = ctx->scope.selected_forward_ids[forward_index];
    return C30E_CCTV_CAPTURE_OK;
}

int c30e_cctv_capture_is_compile_enabled(void) {
    return C30E_CCTV_COMPILE_ENABLED ? 1 : 0;
}

int c30e_cctv_capture_is_runtime_enabled(void) {
#if C30E_CCTV_COMPILE_ENABLED
    return c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF;
#else
    return 0;
#endif
}

uint64_t c30e_cctv_capture_usable_ring_capacity(uint32_t ring_capacity) {
    return ring_capacity > 1u ? (uint64_t)ring_capacity - 1u : 0u;
}

#if C30E_CCTV_COMPILE_ENABLED
static bool test_should_fail(uint32_t operation) {
#ifdef C30E_CCTV_CAPTURE_TEST
    if ((g_test_fail_operations & operation) != 0) {
        g_test_fail_operations &= ~operation;
        return true;
    }
#else
    (void)operation;
#endif
    return false;
}

static void set_failure(c30e_cctv_capture *ctx,
                        c30e_cctv_capture_status status) {
    if (ctx->status == C30E_CCTV_CAPTURE_OK ||
        ctx->status == C30E_CCTV_CAPTURE_EMISSION_LOSS ||
        ctx->status == C30E_CCTV_CAPTURE_OVERFLOW ||
        ctx->status == C30E_CCTV_CAPTURE_COLLECTION_FAILURE ||
        ctx->status == C30E_CCTV_CAPTURE_ABANDONED)
        ctx->status = status;
}

static void set_quality(c30e_cctv_capture *ctx,
                        c30e_cctv_capture_status status) {
    if (ctx->quality_status == C30E_CCTV_CAPTURE_OK ||
        status == C30E_CCTV_CAPTURE_ABANDONED)
        ctx->quality_status = status;
    if (ctx->status == C30E_CCTV_CAPTURE_OK)
        ctx->status = status;
}

static bool cleanup_call_allowed(c30e_cctv_capture *ctx, size_t index) {
    if (ctx->cleanup_attempts[index] >= CLEANUP_ATTEMPT_LIMIT) return false;
    ctx->cleanup_attempts[index]++;
    return true;
}

static void cleanup_failure(c30e_cctv_capture *ctx, uint32_t bit) {
    ctx->cleanup_error_mask |= bit;
    set_failure(ctx, C30E_CCTV_CAPTURE_FINALIZE_FAILED);
}

/*
 * Cleanup is single-thread-owned, dependency-ordered, and bounded to two
 * explicit attempts per operation (the initial attempt plus one caller retry).
 * A downstream step is reached only after its predecessor has succeeded, or
 * when that predecessor is not applicable. Collector ownership is retained
 * while a retirement/discard obligation still requires it: the unchanged
 * recorder cannot discard pending records or shut down once unbound, so a
 * premature unbind permanently removes the only recovery path. A blocked step
 * consumes no attempt and records no downstream failure; a later successful
 * retry never clears a historical failure bit.
 */
static bool cleanup_owned(c30e_cctv_capture *ctx) {
    if (!ctx->recorder_owned) return true;
    if (!is_owner_thread(ctx)) {
        set_failure(ctx, C30E_CCTV_CAPTURE_WRONG_THREAD);
        return false;
    }

    bool retire_required = ctx->producer_registered != 0;
    bool discard_required = ctx->producer_registered != 0 &&
                            ctx->collector_bound != 0;

    if (retire_required && !ctx->producer_retired) {
        if (cleanup_call_allowed(ctx, 0)) {
            int rc = test_should_fail(CAPTURE_FAIL_RETIRE)
                         ? C30E_CCTV_BUSY
                         : c30e_cctv_producer_retire(ctx->producer_id);
            if (rc == C30E_CCTV_OK) ctx->producer_retired = 1;
            else cleanup_failure(ctx, CLEANUP_RETIRE);
        } else {
            cleanup_failure(ctx, CLEANUP_RETIRE);
        }
    }

    bool retire_ok = !retire_required || ctx->producer_retired != 0;

    if (discard_required && retire_ok && !ctx->discarded_events) {
        if (!c30e_cctv_collector_is_owner()) {
            cleanup_failure(ctx, CLEANUP_DISCARD);
        } else if (cleanup_call_allowed(ctx, 1)) {
            int rc = test_should_fail(CAPTURE_FAIL_DISCARD)
                         ? C30E_CCTV_BUSY
                         : c30e_cctv_ring_discard_pending(ctx->producer_id);
            if (rc == C30E_CCTV_OK) ctx->discarded_events = 1;
            else cleanup_failure(ctx, CLEANUP_DISCARD);
        } else {
            cleanup_failure(ctx, CLEANUP_DISCARD);
        }
    }

    bool discard_ok = !discard_required || ctx->discarded_events != 0;

    if (ctx->collector_bound && !ctx->collector_unbound && retire_ok &&
        discard_ok && c30e_cctv_collector_is_owner()) {
        if (cleanup_call_allowed(ctx, 2)) {
            int rc = test_should_fail(CAPTURE_FAIL_UNBIND)
                         ? C30E_CCTV_BUSY : c30e_cctv_collector_unbind();
            if (rc == C30E_CCTV_OK) ctx->collector_unbound = 1;
            else cleanup_failure(ctx, CLEANUP_UNBIND);
        } else {
            cleanup_failure(ctx, CLEANUP_UNBIND);
        }
    }

    bool unbind_ok = !ctx->collector_bound || ctx->collector_unbound != 0;

    if (ctx->recorder_owned && !ctx->recorder_shutdown && retire_ok &&
        discard_ok && unbind_ok) {
        if (cleanup_call_allowed(ctx, 3)) {
            int rc = test_should_fail(CAPTURE_FAIL_SHUTDOWN)
                         ? C30E_CCTV_BUSY : c30e_cctv_shutdown();
            if (rc == C30E_CCTV_OK) {
                ctx->recorder_shutdown = 1;
                ctx->recorder_owned = 0;
            } else {
                cleanup_failure(ctx, CLEANUP_SHUTDOWN);
            }
        } else {
            cleanup_failure(ctx, CLEANUP_SHUTDOWN);
        }
    }

    return ctx->recorder_shutdown != 0 && ctx->cleanup_error_mask == 0;
}

static c30e_cctv_capture_status assign_identity(c30e_cctv_capture *ctx) {
    uint64_t request_sequence = 0;
    uint64_t forward_id = 0;
    uint64_t task_id = 0;
    if (!next_identity(ctx, UINT64_MAX, &request_sequence) ||
        !next_identity(ctx, UINT32_MAX, &forward_id) ||
        !next_identity(ctx, UINT64_MAX, &task_id) ||
        request_sequence == 0 || forward_id == 0 || task_id == 0)
        return C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED;

    c30e_cctv_new_run_id(ctx->identity.capture_id);
    c30e_cctv_new_request_id(ctx->identity.request_id);
    ctx->identity.request_sequence = request_sequence;
    ctx->identity.forward_id = (uint32_t)forward_id;
    ctx->identity.task_id = task_id;
    return C30E_CCTV_CAPTURE_OK;
}

static bool final_snapshot(c30e_cctv_capture *ctx) {
    if (!ctx->recorder_shutdown) return false;
    /*
     * Authority is the documented exclusive-lifecycle contract plus an actual
     * successful shutdown, not a comparison of two local copies of a manifest
     * that were already identical. Read the recorder's own post-shutdown
     * manifest and bind the bundle to the exact run observed at begin. This is
     * run binding, not a fabricated independent provenance expectation.
     */
    c30e_cctv_run_manifest post;
    memset(&post, 0, sizeof(post));
    if (c30e_cctv_get_manifest(&post) != C30E_CCTV_OK ||
        post.schema_version != C30E_CCTV_SCHEMA_VERSION ||
        memcmp(post.run_id, ctx->manifest.run_id, C30E_CCTV_RUN_ID_BYTES) != 0)
        return false;
    c30e_cctv_get_final_stats(&ctx->evidence->final_stats);
    ctx->evidence->manifest = post;
    return true;
}

static c30e_cctv_capture_status finish_capture(
    c30e_cctv_capture *ctx, bool abandoned,
    c30e_cctv_evidence **out_evidence) {
    if (!ctx || !out_evidence) return C30E_CCTV_CAPTURE_INVALID_STATE;
    *out_evidence = NULL;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;

#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_FINALIZE_ENTER);
#endif
    while (ctx->stack_size) {
        c30e_cctv_capture_handle h = {
            ctx->stack[ctx->stack_size - 1].id
        };
        (void)finish_envelope(ctx, h, true);
    }
    ctx->state = C30E_CCTV_CAPTURE_STATE_FINALIZING;
    if (!ctx->scope.scope_closed) {
        ctx->scope.scope_closed = 1;
        if (ctx->scope.disposition == C30E_CAPTURE_SCOPE_OPEN)
            ctx->scope.disposition = C30E_CAPTURE_SCOPE_CLOSED;
    }
    if (abandoned) {
        ctx->abandoned = 1;
        set_quality(ctx, C30E_CCTV_CAPTURE_ABANDONED);
    }

    if (ctx->collector_bound && !ctx->collector_unbound &&
        c30e_cctv_collector_is_owner()) {
        ctx->collect_calls++;
        if (test_should_fail(CAPTURE_FAIL_COLLECT)) {
            ctx->collection_failure = 1;
            set_quality(ctx, C30E_CCTV_CAPTURE_COLLECTION_FAILURE);
        } else {
#ifdef C30E_CCTV_CAPTURE_TEST
            mark_phase(C30E_CAPTURE_PHASE_COLLECT_START);
#endif
            (void)c30e_cctv_collect(&ctx->sink);
#ifdef C30E_CCTV_CAPTURE_TEST
            mark_phase(C30E_CAPTURE_PHASE_COLLECT_END);
#endif
        }

        c30e_cctv_stats live_stats;
        memset(&live_stats, 0, sizeof(live_stats));
        c30e_cctv_get_stats(&live_stats);
        if (live_stats.pending > 0) {
            if (ctx->sink.count == ctx->sink.capacity) {
                ctx->sink_overflow = 1;
                set_quality(ctx, C30E_CCTV_CAPTURE_OVERFLOW);
            } else {
                ctx->collection_failure = 1;
                set_quality(ctx, C30E_CCTV_CAPTURE_COLLECTION_FAILURE);
            }
        }
    } else if (ctx->collector_bound && !ctx->collector_unbound) {
        ctx->collection_failure = 1;
        set_quality(ctx, C30E_CCTV_CAPTURE_COLLECTION_FAILURE);
    }

    /* The evidence manifest is populated by final_snapshot() only after an
     * actually successful shutdown; no pre-teardown copy is authoritative. */
#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_CLEANUP_START);
#endif
    bool cleanup_ok = cleanup_owned(ctx);
    if (!cleanup_ok || !final_snapshot(ctx)) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        set_failure(ctx, C30E_CCTV_CAPTURE_FINALIZE_FAILED);
        return C30E_CCTV_CAPTURE_FINALIZE_FAILED;
    }

    c30e_cctv_evidence *ev = ctx->evidence;
    ev->version = CAPTURE_EVIDENCE_VERSION;
    ev->quality_status = ctx->quality_status;
    ev->final_snapshot_available = 1;
    ev->abandoned = ctx->abandoned;
    ev->emission_loss = ctx->emission_loss;
    ev->collection_failure = ctx->collection_failure;
    ev->sink_overflow = ctx->sink_overflow;
    ev->discarded_events = ctx->discarded_events &&
                           ctx->evidence->final_stats.lost != 0;
    ev->cleanup_failed = ctx->cleanup_error_mask != 0;
    ev->events_drained = ctx->sink.count;
    ev->emission_attempts = ctx->emission_attempts;
    ev->emission_refusals = ctx->emission_refusals;
    ev->aggregate_allocation_bound = ctx->aggregate_allocation_bound;
    ev->recorder_allocation_limit = ctx->cfg.recorder_byte_budget;
    ev->recorder_allocated_bytes = ctx->manifest.buffer_capacity_bytes;
    ev->sink_allocation_bytes = ctx->sink_allocation_bytes;
    ev->context_allocation_bytes = sizeof(*ctx);
    ev->evidence_allocation_bytes = sizeof(*ev);
    ev->collect_calls = ctx->collect_calls;
    ev->event_count = ctx->sink.count;
    /* ev->manifest was set by final_snapshot() from the post-shutdown recorder
     * manifest with the exact begin-run binding. */
    memcpy(ev->capture_id, ctx->identity.capture_id,
           sizeof(ev->capture_id));
    memcpy(ev->snapshot_run_id, ev->manifest.run_id,
           sizeof(ev->snapshot_run_id));
    ev->request_sequence = ctx->identity.request_sequence;
    ev->forward_id = ctx->identity.forward_id;
    ev->task_id = ctx->identity.task_id;
    ev->scope = ctx->scope;
    ev->events = ctx->sink.events;
    ev->cleanup_error_mask = ctx->cleanup_error_mask;
    ctx->sink.events = NULL;
    ctx->evidence = NULL;
    ctx->state = C30E_CCTV_CAPTURE_STATE_FINALIZED;
    if (ctx->quality_status == C30E_CCTV_CAPTURE_OK)
        ctx->status = C30E_CCTV_CAPTURE_OK;
#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_FINAL_DONE);
#endif
    *out_evidence = ev;
    return C30E_CCTV_CAPTURE_OK;
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_begin(c30e_cctv_capture *ctx) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ELIGIBLE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;

#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_BEGIN_ENTER);
#endif
    ctx->state = C30E_CCTV_CAPTURE_STATE_STARTING;
    ctx->status = C30E_CCTV_CAPTURE_OK;
    ctx->quality_status = C30E_CCTV_CAPTURE_OK;

#if C30E_CCTV_COMPILE_ENABLED
    ctx->owner = pthread_self();
    ctx->owner_set = 1;

    /* With the documented exclusive-lifecycle precondition, OFF is the only
     * admissible ownership starting point. This check is not a lock or token. */
    if (c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_OWNERSHIP_CONFLICT;
        ctx->quality_status = C30E_CCTV_CAPTURE_OWNERSHIP_CONFLICT;
        return ctx->status;
    }

    c30e_cctv_capture_status identity_status = assign_identity(ctx);
    if (identity_status != C30E_CCTV_CAPTURE_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = identity_status;
        ctx->quality_status = identity_status;
        return identity_status;
    }

    c30e_cctv_config recorder_cfg;
    recorder_cfg.tier = ctx->cfg.runtime_tier;
    recorder_cfg.byte_budget = ctx->cfg.recorder_byte_budget;
    recorder_cfg.ring_capacity = ctx->cfg.ring_capacity;
    recorder_cfg.max_producers = 1u;
    if (test_should_fail(CAPTURE_FAIL_INIT) ||
        c30e_cctv_init(&recorder_cfg) != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_ALLOC_FAILED;
        ctx->quality_status = ctx->status;
        return ctx->status;
    }
    ctx->recorder_owned = 1;

    memset(&ctx->manifest, 0, sizeof(ctx->manifest));
    if (c30e_cctv_get_manifest(&ctx->manifest) != C30E_CCTV_OK ||
        ctx->manifest.schema_version != C30E_CCTV_SCHEMA_VERSION ||
        ctx->manifest.ring_capacity != ctx->cfg.ring_capacity ||
        ctx->manifest.registry_slots != 1u ||
        ctx->manifest.buffer_capacity_events != ctx->cfg.ring_capacity ||
        ctx->manifest.buffer_capacity_bytes > ctx->cfg.recorder_byte_budget ||
        memcmp(ctx->manifest.run_id, (uint8_t[C30E_CCTV_RUN_ID_BYTES]){0},
               C30E_CCTV_RUN_ID_BYTES) == 0) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_UNSUPPORTED;
        ctx->status = C30E_CCTV_CAPTURE_UNSUPPORTED;
        ctx->quality_status = ctx->status;
        cleanup_owned(ctx);
        return ctx->status;
    }

    int register_rc = test_should_fail(CAPTURE_FAIL_REGISTER)
                          ? C30E_CCTV_EXHAUSTED
                          : c30e_cctv_producer_register(&ctx->producer_id);
    if (register_rc != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_REGISTER_FAILED;
        ctx->quality_status = ctx->status;
        cleanup_owned(ctx);
        return ctx->status;
    }
    ctx->producer_registered = 1;

    int bind_rc = test_should_fail(CAPTURE_FAIL_BIND)
                      ? C30E_CCTV_BUSY : c30e_cctv_collector_bind();
    if (bind_rc != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_BIND_FAILED;
        ctx->quality_status = ctx->status;
        cleanup_owned(ctx);
        return ctx->status;
    }
    ctx->collector_bound = 1;
    ctx->collector_unbound = 0;
    ctx->state = C30E_CCTV_CAPTURE_STATE_ACTIVE;
#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_BEGIN_DONE);
#endif
    return C30E_CCTV_CAPTURE_OK;
#else
    ctx->state = C30E_CCTV_CAPTURE_STATE_DISABLED;
    ctx->status = C30E_CCTV_CAPTURE_DISABLED;
    ctx->quality_status = ctx->status;
    return ctx->status;
#endif
}

#if C30E_CCTV_COMPILE_ENABLED
/*
 * Shared request-identity TASK emission (E2.3c1-A-R2 R1-F03 refactor).
 * `count_lifecycle` accounts the record against the typed-profile lifecycle
 * reservation. The test-only reserved-capacity stand-in emits the same
 * record without consuming the reservation: it is a capacity proof for the
 * fixture/performance plans, never a lifecycle record and never a C30d
 * observation.
 */
static c30e_cctv_capture_status emit_lifecycle_record(
    c30e_cctv_capture *ctx, c30e_task_state task_state,
    bool count_lifecycle) {
    if (ctx->emission_attempts != UINT64_MAX) ctx->emission_attempts++;
    c30e_cctv_event *event = c30e_cctv_reserve_event(
        ctx->producer_id, C30E_EV_TASK);
    if (!event) {
        ctx->emission_loss = 1;
        ctx->scope.unexpected_loss = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
        set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }

    memcpy(event->task.hdr.request_id, ctx->identity.request_id,
           sizeof(event->task.hdr.request_id));
    event->task.hdr.forward_id = ctx->identity.forward_id;
    event->task.hdr.task_id = ctx->identity.task_id;
    event->task.task_state = (uint8_t)task_state;
    event->task.hdr.event_size = (uint32_t)sizeof(c30e_cctv_task_event);

    int commit_rc = test_should_fail(CAPTURE_FAIL_COMMIT)
                        ? C30E_CCTV_BUSY
                        : c30e_cctv_commit_event(ctx->producer_id, event);
    if (commit_rc != C30E_CCTV_OK) {
        ctx->emission_loss = 1;
        ctx->scope.unexpected_loss = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
        set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    /* E2.3c1-A-R4 R3-F01: account the record against the dedicated
     * lifecycle reservation. Terminal records consume the single
     * dedicated terminal slot; every other record consumes a nonterminal
     * slot. Legacy (non-counted) stand-in emissions bypass this
     * accounting by design. */
    if (count_lifecycle) {
        if (capture_lifecycle_is_terminal(task_state)) {
            ctx->lifecycle_terminal = 1;
        } else if (ctx->lifecycle_nonterminal != UINT32_MAX) {
            ctx->lifecycle_nonterminal++;
        }
    }
    return C30E_CCTV_CAPTURE_OK;
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_emit_task_state(
    c30e_cctv_capture *ctx, c30e_task_state task_state) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
#if C30E_CCTV_COMPILE_ENABLED
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    /* Rejected caller misuse: an out-of-enum value is outside the capture
     * contract, was never an expected observation and made no recorder call.
     * It must not be mislabelled as recorder-side emission loss. */
    if (task_state < C30E_TASK_CREATED ||
        task_state > C30E_TASK_GPU_DISCARDED)
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    /* A defined recorder TASK state outside this adapter's allowlisted emit
     * set is an omitted expected observation. Public status and quality are
     * degraded, but no recorder attempt/loss/refusal counter is invented for
     * an event that was never submitted. */
    if (task_state > C30E_TASK_CPU_RECOMPUTED) {
        set_quality(ctx, C30E_CCTV_CAPTURE_UNSUPPORTED);
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    /* E2.3c1-A-R4 R3-F01: typed-profile lifecycle terminal reservation.
     * Once the typed computational profile is engaged (a forward has been
     * admitted), the dedicated request terminal slot is protected:
     *   - nonterminal records may consume only the two reserved
     *     nonterminal slots, so they can never consume the terminal
     *     reservation (the duplicate-BEGIN-during-computation
     *     counterexample);
     *   - the terminal record (COMPLETED/CANCELLED) is emittable exactly
     *     once; a repeated terminal attempt is refused;
     *   - after the terminal the request lifecycle is complete: any
     *     further record is refused, and forward_begin refuses further
     *     computational admission.
     * Every refusal makes no recorder call, fabricates no loss and is not
     * mislabelled as emission loss (explicit misuse classification).
     * Legacy contexts outside the typed profile (no admitted forward)
     * keep the previous unbounded behaviour. */
    if (ctx->forward_count != 0) {
        if (capture_lifecycle_is_terminal(task_state)) {
            if (ctx->lifecycle_terminal)
                return C30E_CCTV_CAPTURE_UNSUPPORTED;
        } else if (ctx->lifecycle_terminal ||
                   ctx->lifecycle_nonterminal >=
                       LIFECYCLE_NONTERMINAL_RESERVATION) {
            return C30E_CCTV_CAPTURE_UNSUPPORTED;
        }
    }
    return emit_lifecycle_record(ctx, task_state, true);
#else
    (void)task_state;
    return C30E_CCTV_CAPTURE_DISABLED;
#endif
}

#if C30E_CCTV_COMPILE_ENABLED
static bool capture_now(uint64_t *out) {
#ifdef C30E_CCTV_CAPTURE_TEST
    if (g_test_force_clock_enabled) {
        if (!out) return false;
        *out = g_test_force_clock_ns;
        return true;
    }
    if (g_test_fail_clock) return false;
#endif
    struct timespec ts;
    if (!out || clock_gettime(CLOCK_MONOTONIC, &ts) != 0 ||
        ts.tv_sec < 0 || ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000L ||
        (uint64_t)ts.tv_sec > (UINT64_MAX - (uint64_t)ts.tv_nsec) /
                                 1000000000ULL)
        return false;
    *out = (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
    return true;
}

static c30e_cctv_capture_status emit_envelope_event(
    c30e_cctv_capture *ctx, capture_frame *f, c30e_task_state state,
    uint64_t elapsed) {
    if (ctx->compute_events >= COMPUTE_TASK_LIMIT)
        return C30E_CCTV_CAPTURE_OVERFLOW;
    if (ctx->emission_attempts != UINT64_MAX) ctx->emission_attempts++;
    c30e_cctv_event *event =
        c30e_cctv_reserve_event(ctx->producer_id, C30E_EV_TASK);
    if (!event) {
        ctx->emission_loss = 1;
        ctx->scope.unexpected_loss = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
        set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    memcpy(event->task.hdr.request_id, ctx->identity.request_id,
           sizeof(event->task.hdr.request_id));
    event->task.hdr.forward_id = f->forward;
    event->task.hdr.task_id = f->id;
    event->task.hdr.parent_task_id = f->parent;
    event->task.hdr.layer = f->layer;
    event->task.hdr.phase = f->phase;
    event->task.task_state = (uint8_t)state;
    event->task.work_rows = f->rows;
    event->task.elapsed_ns = elapsed;
    static const char *const operation_names[] = {
        "", "forward", "layer", "attention", "deltanet", "moe"
    };
    if (f->kind <= C30E_CAPTURE_MOE)
        memcpy(event->task.source_symbol, operation_names[f->kind],
               strlen(operation_names[f->kind]));
    event->task.hdr.event_size = (uint32_t)sizeof(c30e_cctv_task_event);
    int commit_rc = test_should_fail(CAPTURE_FAIL_COMMIT)
                        ? C30E_CCTV_BUSY
                        : c30e_cctv_commit_event(ctx->producer_id, event);
    if (commit_rc != C30E_CCTV_OK) {
        ctx->emission_loss = 1;
        ctx->scope.unexpected_loss = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
        set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    ctx->compute_events++;
    if (f->kind != C30E_CAPTURE_FORWARD) ctx->forward_events++;
    return C30E_CCTV_CAPTURE_OK;
}

static c30e_cctv_capture_status begin_envelope(
    c30e_cctv_capture *ctx, uint64_t parent, uint32_t forward,
    uint32_t layer, uint8_t phase, uint64_t rows,
    c30e_cctv_capture_kind kind,
    c30e_cctv_capture_handle *out) {
    uint64_t task_id = 0;
    if (!out || ctx->stack_size >= COMPUTE_STACK_LIMIT ||
        !next_identity(ctx, UINT64_MAX, &task_id)) {
        /* Genuine identity exhaustion (valid output, stack capacity present)
         * is an unexpected observation failure: the expected record was never
         * emitted and no open envelope is stranded by the refusal. */
        if (out && ctx->stack_size < COMPUTE_STACK_LIMIT)
            ctx->scope.observation_failure = 1;
        return C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED;
    }
    uint64_t now = 0;
    bool timed = capture_now(&now);
    if (!timed) {
        ctx->scope.timing_unavailable = 1;
        ctx->scope.observation_failure = 1;
    }
    capture_frame f = {
        .id = task_id, .parent = parent,
        .rows = rows,
        .started = now, .forward = forward, .layer = layer,
        .kind = (uint8_t)kind, .phase = phase
    };
    c30e_cctv_capture_status rc = emit_envelope_event(ctx, &f, C30E_TASK_BEGIN, 0);
    if (rc != C30E_CCTV_CAPTURE_OK) {
        ctx->scope.observation_failure = 1;
        return rc;
    }
    ctx->stack[ctx->stack_size++] = f;
    out->token = f.id;
    ctx->stack[ctx->stack_size - 1].started = timed ? now : UINT64_MAX;
    return C30E_CCTV_CAPTURE_OK;
}

c30e_cctv_capture_status c30e_cctv_capture_forward_begin(
    c30e_cctv_capture *ctx, uint32_t rows, c30e_phase phase,
    c30e_cctv_capture_handle *out) {
    if (!ctx || !out) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (ctx->stack_size != 0 ||
        phase < C30E_PHASE_PREFILL || phase > C30E_PHASE_MAINTENANCE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* A closed detailed window admits no further forward. The first closure
     * reason (profile limit, unsupported forward, observation failure or
     * cancellation) remains the authoritative disposition. */
    if (ctx->detailed_closed)
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    /* E2.3c1-A-R4 R3-F01: typed admission precondition. The bounded
     * profile reserves three request lifecycle records across the
     * request: two nonterminal request admission records and one
     * DEDICATED request terminal record. The first (and every further)
     * typed admission requires the terminal reservation to be intact:
     *   - no request terminal (COMPLETED/CANCELLED) may have been emitted
     *     earlier — a genuine request terminal ends the observation
     *     window, so no further computational forward is admitted after
     *     it (this covers the near-full-ring and excess-emission
     *     counterexamples as well: the counted sequence is refused
     *     before any ring capacity is committed to the plan);
     *   - earlier nonterminal records must not exceed the two reserved
     *     nonterminal slots (the duplicate-BEGIN counterexample: three
     *     nonterminal records consume the whole three-record reservation
     *     and would trap the legitimate request terminal).
     * Pre-forward lifecycle emissions run in accepted legacy mode and
     * are unbounded (counted, not refused); pre-forward ring consumption
     * equals the accepted lifecycle record count, so admitting at
     * N <= 2, T = 0 also guarantees the 1,023-slot plan fits with the
     * 3/726/76/218 reservation intact. The refusal is an explicit
     * admission refusal: it emits nothing, makes no recorder call,
     * fabricates no observation loss, leaves the scope unopened and
     * keeps the context in accepted legacy lifecycle-only mode, where
     * the legitimate request terminal remains emittable. */
    if (ctx->lifecycle_terminal ||
        ctx->lifecycle_nonterminal > LIFECYCLE_NONTERMINAL_RESERVATION)
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (ctx->forward_count >= 2) {
        ctx->detailed_closed = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_PROFILE_LIMIT;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    /* Detailed profile intentionally supports the ordinary prefill/decode
     * main-trunk path only; unsupported forward closes before observation. */
    if (!rows || phase == C30E_PHASE_VERIFY ||
        phase == C30E_PHASE_MAINTENANCE ||
        (phase != C30E_PHASE_PREFILL && rows != 1)) {
        ctx->detailed_closed = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_UNSUPPORTED_FORWARD;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    uint64_t forward_id = ctx->identity.forward_id;
    if (ctx->forward_count &&
        !next_identity(ctx, UINT32_MAX, &forward_id)) {
        /* R1-F04: second-forward identity exhaustion is a failure-driven
         * closure. The refusal emits nothing and fabricates no handle; the
         * window closes with the authoritative observation-failure
         * disposition and admits no further forward. No recorder record is
         * lost, so capture quality is not degraded. */
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        return C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED;
    }
    ctx->scope.scope_opened = 1;
    ctx->scope.disposition = C30E_CAPTURE_SCOPE_OPEN;
    ctx->forward_events = 0;
    c30e_cctv_capture_status rc = begin_envelope(
        ctx, ctx->identity.task_id, (uint32_t)forward_id, 0,
        (uint8_t)phase, rows, C30E_CAPTURE_FORWARD, out);
    if (rc == C30E_CCTV_CAPTURE_OK) {
        ctx->current_forward = (uint32_t)forward_id;
        ctx->forward_count++;
        ctx->scope.selected_forward_count = ctx->forward_count;
        ctx->scope.selected_forward_ids[ctx->forward_count - 1] =
            ctx->current_forward;
    } else if (rc == C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED) {
        /* R1-F04: a refused forward envelope is a failure-driven closure.
         * begin_envelope emitted nothing, pushed no frame and already
         * flagged the observation failure; the window closes so no further
         * forward is admitted. (Emission-loss refusals close the window
         * inside the loss path itself.) */
        ctx->detailed_closed = 1;
        ctx->scope.scope_closed = 1;
        if (ctx->scope.disposition == C30E_CAPTURE_SCOPE_OPEN)
            ctx->scope.disposition =
                C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
    }
    return rc;
}

c30e_cctv_capture_status c30e_cctv_capture_envelope_begin(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    c30e_cctv_capture_kind kind, uint32_t layer,
    c30e_cctv_capture_handle *out) {
    if (!ctx || !out) return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* Runtime-OFF noninterference: every typed constructor reports DISABLED
     * on the shared disabled context, consistent with forward_begin and
     * emit_task_state, without touching the recorder. */
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (kind < C30E_CAPTURE_LAYER || kind > C30E_CAPTURE_MOE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (ctx->detailed_closed ||
        !ctx->stack_size || ctx->stack[ctx->stack_size - 1].id != parent.token ||
        layer >= 40)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    unsigned fi = ctx->forward_count - 1;
    capture_frame *p = &ctx->stack[ctx->stack_size - 1];
    if ((p->kind == C30E_CAPTURE_FORWARD && kind != C30E_CAPTURE_LAYER) ||
        (p->kind == C30E_CAPTURE_LAYER &&
         kind != C30E_CAPTURE_ATTENTION && kind != C30E_CAPTURE_DELTANET &&
         kind != C30E_CAPTURE_MOE) ||
        (p->kind != C30E_CAPTURE_FORWARD && p->kind != C30E_CAPTURE_LAYER))
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (p->kind == C30E_CAPTURE_LAYER && p->layer != layer)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    uint8_t *seen = kind == C30E_CAPTURE_LAYER ? &ctx->seen_layers[fi][layer] :
                    kind == C30E_CAPTURE_MOE ? &ctx->seen_moe[fi][layer] :
                    &ctx->seen_operations[fi][layer];
    if (*seen || ctx->forward_events > 360u)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* R1-F01: refuse an operation kind that contradicts the supported
     * interleaved topology binding at BOTH Attention and DeltaNet layers.
     * The refusal is explicit and per envelope; it never substitutes an
     * assumed topology and does not close the window. */
    if ((kind == C30E_CAPTURE_ATTENTION &&
         !capture_topology_is_attention(layer)) ||
        (kind == C30E_CAPTURE_DELTANET &&
         capture_topology_is_attention(layer)))
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    c30e_cctv_capture_status rc = begin_envelope(
        ctx, p->id, ctx->current_forward, layer, p->phase, p->rows, kind, out);
    if (rc == C30E_CCTV_CAPTURE_OK) *seen = 1;
    return rc;
}

static c30e_cctv_capture_status finish_envelope(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle, bool aborting) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* Runtime-OFF noninterference: cancellation/completion on the shared
     * disabled context reports DISABLED without touching the recorder. */
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (!handle.token) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!ctx->stack_size)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    c30e_cctv_capture_status cascade_rc = C30E_CCTV_CAPTURE_OK;
    if (aborting && ctx->stack[ctx->stack_size - 1].id != handle.token) {
        /* Ancestor cancellation: the accepted contract closes an abandoned
         * subtree with its target. Open descendants are cancelled
         * innermost-first, each with a terminal CANCELLED record and never a
         * completion. A refused terminal record is an explicit observation
         * failure; the target is still closed so no envelope is stranded. */
        unsigned pos = ctx->stack_size;
        while (pos > 0 && ctx->stack[pos - 1].id != handle.token) pos--;
        if (!pos) return C30E_CCTV_CAPTURE_INVALID_STATE;
        while (ctx->stack_size > pos) {
            capture_frame descendant = ctx->stack[--ctx->stack_size];
            c30e_cctv_capture_status rc = emit_envelope_event(
                ctx, &descendant, C30E_TASK_CANCELLED, 0);
            if (rc != C30E_CCTV_CAPTURE_OK &&
                cascade_rc == C30E_CCTV_CAPTURE_OK)
                cascade_rc = rc;
        }
    } else if (ctx->stack[ctx->stack_size - 1].id != handle.token) {
        /* Completion is strictly last-in-first-out; a parent cannot be
         * completed while a child remains open. */
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    }
    capture_frame f = ctx->stack[--ctx->stack_size];
    uint64_t now = 0, elapsed = 0;
    bool timed = f.started != UINT64_MAX && capture_now(&now) && now >= f.started;
    if (!timed) {
        ctx->scope.timing_unavailable = 1;
        ctx->scope.observation_failure = 1;
    } else elapsed = now - f.started;
    c30e_cctv_capture_status rc = emit_envelope_event(
        ctx, &f, aborting ? C30E_TASK_CANCELLED : C30E_TASK_END, 0);
    if (rc == C30E_CCTV_CAPTURE_OK && !aborting)
        rc = emit_envelope_event(ctx, &f, C30E_TASK_COMPLETED,
                                 timed ? elapsed : 0);
    if (cascade_rc != C30E_CCTV_CAPTURE_OK) rc = cascade_rc;
    if (!ctx->stack_size && f.kind == C30E_CAPTURE_FORWARD)
        ctx->current_forward = 0;
    if (aborting) {
        ctx->detailed_closed = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
    }
    return rc;
}

c30e_cctv_capture_status c30e_cctv_capture_envelope_end(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle) {
    return finish_envelope(ctx, handle, false);
}

c30e_cctv_capture_status c30e_cctv_capture_envelope_abort(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle) {
    return finish_envelope(ctx, handle, true);
}
#else
c30e_cctv_capture_status c30e_cctv_capture_forward_begin(
    c30e_cctv_capture *ctx, uint32_t rows, c30e_phase phase,
    c30e_cctv_capture_handle *out) {
    (void)ctx; (void)rows; (void)phase; (void)out;
    return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_envelope_begin(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    c30e_cctv_capture_kind kind, uint32_t layer,
    c30e_cctv_capture_handle *out) {
    (void)ctx; (void)parent; (void)kind; (void)layer; (void)out;
    return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_envelope_end(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle) {
    (void)ctx; (void)handle; return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_envelope_abort(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle) {
    (void)ctx; (void)handle; return C30E_CCTV_CAPTURE_DISABLED;
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_finalize(
    c30e_cctv_capture *ctx, c30e_cctv_evidence **out_evidence) {
    if (!out_evidence) return C30E_CCTV_CAPTURE_INVALID_STATE;
#if C30E_CCTV_COMPILE_ENABLED
    return finish_capture(ctx, false, out_evidence);
#else
    if (out_evidence) *out_evidence = NULL;
    return ctx ? C30E_CCTV_CAPTURE_DISABLED : C30E_CCTV_CAPTURE_INVALID_STATE;
#endif
}

c30e_cctv_capture_status c30e_cctv_capture_abandon(
    c30e_cctv_capture *ctx, c30e_cctv_evidence **out_evidence) {
    if (!out_evidence) return C30E_CCTV_CAPTURE_INVALID_STATE;
#if C30E_CCTV_COMPILE_ENABLED
    return finish_capture(ctx, true, out_evidence);
#else
    if (out_evidence) *out_evidence = NULL;
    return ctx ? C30E_CCTV_CAPTURE_DISABLED : C30E_CCTV_CAPTURE_INVALID_STATE;
#endif
}

c30e_cctv_capture_status c30e_cctv_capture_context_destroy(
    c30e_cctv_capture **handle) {
    if (!handle) return C30E_CCTV_CAPTURE_INVALID_STATE;
    c30e_cctv_capture *ctx = *handle;
    if (!ctx) return C30E_CCTV_CAPTURE_OK;
    if (ctx == &g_disabled_context) {
        *handle = NULL;
        return C30E_CCTV_CAPTURE_DISABLED;
    }
#if C30E_CCTV_COMPILE_ENABLED
    if (ctx->owner_set && !is_owner_thread(ctx) && ctx->recorder_owned)
        return C30E_CCTV_CAPTURE_WRONG_THREAD;

    if (ctx->recorder_owned) {
        c30e_cctv_evidence *discarded_evidence = NULL;
        c30e_cctv_capture_status finish_status =
            finish_capture(ctx, true, &discarded_evidence);
        if (discarded_evidence)
            c30e_cctv_capture_evidence_release(discarded_evidence);
        if (finish_status != C30E_CCTV_CAPTURE_OK) {
            cleanup_owned(ctx);
            if (ctx->recorder_owned) return ctx->status;
        }
    }
    if (ctx->sink.events) c30e_cctv_sink_free(&ctx->sink);
    if (ctx->evidence) {
        free(ctx->evidence->events);
        free(ctx->evidence);
    }
    c30e_cctv_capture_status result = ctx->status;
    free(ctx);
    *handle = NULL;
    return result;
#else
    (void)ctx;
    return C30E_CCTV_CAPTURE_DISABLED;
#endif
}

void c30e_cctv_capture_evidence_release(c30e_cctv_evidence *evidence) {
    if (!evidence) return;
#if C30E_CCTV_COMPILE_ENABLED
    free(evidence->events);
    free(evidence);
#else
    (void)evidence;
#endif
}

#ifdef C30E_CCTV_CAPTURE_TEST
void c30e_cctv_capture_test_fail_operations(uint32_t mask) {
    g_test_fail_operations = mask;
}

#if C30E_CCTV_COMPILE_ENABLED
/*
 * Test-only reserved-capacity stand-in (E2.3c1-A-R2 R1-F03). Emits one
 * fixture-only unlabelled TASK record under the request identity so the
 * qualification plans can prove the reserved terminal capacity fits the
 * planned allocation. Build-gated; never a production raw-event interface;
 * it does not consume the typed lifecycle reservation and is not a C30d
 * observation.
 */
c30e_cctv_capture_status c30e_cctv_capture_test_emit_reserved_stand_in(
    c30e_cctv_capture *ctx) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    return emit_lifecycle_record(ctx, C30E_TASK_COMPLETED, false);
}
#endif

uint32_t c30e_cctv_capture_test_pending_fail_operations(void) {
    return g_test_fail_operations;
}

void c30e_cctv_capture_test_fail_allocation(unsigned allocation_index) {
    g_test_fail_allocation_index = allocation_index;
    g_test_adapter_allocation_count = 0;
}

void c30e_cctv_capture_test_force_identity_cursor(uint64_t value) {
    g_test_identity_cursor = value;
}

void c30e_cctv_capture_test_force_context_identity_cursor(
    c30e_cctv_capture *ctx, uint64_t value) {
    if (ctx && ctx != &g_disabled_context) ctx->identity_cursor = value;
}

void c30e_cctv_capture_test_fail_clock(int enabled) {
    g_test_fail_clock = enabled != 0;
}

void c30e_cctv_capture_test_force_clock_ns(uint64_t forced_ns, int enabled) {
    g_test_force_clock_ns = forced_ns;
    g_test_force_clock_enabled = enabled != 0;
}

uint64_t c30e_cctv_capture_test_phase_ns(int phase_index) {
    if (phase_index < 0 || phase_index >= C30E_CAPTURE_PHASE_COUNT) return 0;
    return g_test_phase_ns[phase_index];
}

uint64_t c30e_cctv_capture_test_adapter_allocation_count(void) {
    return g_test_adapter_allocation_count;
}

void c30e_cctv_capture_test_reset(void) {
    g_test_fail_operations = 0;
    g_test_identity_cursor = 0;
    g_test_adapter_allocation_count = 0;
    g_test_fail_allocation_index = 0;
    g_test_fail_clock = 0;
    g_test_force_clock_ns = 0;
    g_test_force_clock_enabled = 0;
    memset(g_test_phase_ns, 0, sizeof(g_test_phase_ns));
}
#endif
