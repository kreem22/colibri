#include "c30e_cctv_capture.h"

#include <limits.h>
#include <pthread.h>
#include <string.h>

#if C30E_CCTV_COMPILE_ENABLED
#include <stdlib.h>
#endif

#define CAPTURE_EVIDENCE_VERSION 1u
#define CLEANUP_ATTEMPT_LIMIT 2u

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

    ctx->state = C30E_CCTV_CAPTURE_STATE_FINALIZING;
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
            (void)c30e_cctv_collect(&ctx->sink);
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
    ev->events = ctx->sink.events;
    ev->cleanup_error_mask = ctx->cleanup_error_mask;
    ctx->sink.events = NULL;
    ctx->evidence = NULL;
    ctx->state = C30E_CCTV_CAPTURE_STATE_FINALIZED;
    if (ctx->quality_status == C30E_CCTV_CAPTURE_OK)
        ctx->status = C30E_CCTV_CAPTURE_OK;
    *out_evidence = ev;
    return C30E_CCTV_CAPTURE_OK;
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_begin(c30e_cctv_capture *ctx) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ELIGIBLE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;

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
    return C30E_CCTV_CAPTURE_OK;
#else
    ctx->state = C30E_CCTV_CAPTURE_STATE_DISABLED;
    ctx->status = C30E_CCTV_CAPTURE_DISABLED;
    ctx->quality_status = ctx->status;
    return ctx->status;
#endif
}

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

    if (ctx->emission_attempts != UINT64_MAX) ctx->emission_attempts++;
    c30e_cctv_event *event = c30e_cctv_reserve_event(
        ctx->producer_id, C30E_EV_TASK);
    if (!event) {
        ctx->emission_loss = 1;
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
        if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
        set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    return C30E_CCTV_CAPTURE_OK;
#else
    (void)task_state;
    return C30E_CCTV_CAPTURE_DISABLED;
#endif
}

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

uint64_t c30e_cctv_capture_test_adapter_allocation_count(void) {
    return g_test_adapter_allocation_count;
}

void c30e_cctv_capture_test_reset(void) {
    g_test_fail_operations = 0;
    g_test_identity_cursor = 0;
    g_test_adapter_allocation_count = 0;
    g_test_fail_allocation_index = 0;
}
#endif
