/*
 * C30e E2.3b1 — Generic capture adapter foundation.
 *
 * Model-neutral wrapper around the accepted standalone recorder
 * (c/c30e_cctv_observer.[ch]), which is unchanged. One context = one
 * capture attempt:
 *
 *   DISABLED -> ELIGIBLE -> STARTING -> ACTIVE -> FINALIZING -> FINALIZED
 *   any -> UNSUPPORTED / FAILED (terminal on failure); one-shot consumed.
 *
 * The adapter only touches recorder state it acquired: its own producer
 * registration, its own collector binding, events it emitted, and the run
 * initialized through its context. It never retires another producer,
 * never unbinds a foreign collector, never reinitializes an existing live
 * recorder as its own, and never runs unbounded cleanup.
 *
 * Compile gate: C30E_CCTV_COMPILE_ENABLED (from c30e_cctv_observer.h).
 * Runtime gate: observation requires a non-OFF recorder tier. Both gates
 * fail closed: a disabled capture makes zero recorder calls.
 *
 * Wrapper-level capture status is evidence-adjacent bookkeeping, not a
 * validator completeness verdict. FINALIZED means "evidence collected and
 * awaiting independent validation", nothing more.
 */

#include "c30e_cctv_capture.h"

#include <string.h>

#define C30E_CCTV_CAPTURE_RING_GUARD 1   /* recorder keeps one slot as full guard */
#define C30E_CCTV_CAPTURE_SEQUENCE_FIRST 1u

/* Fixture-only mutable globals. Guarded by C30E_CCTV_CAPTURE_TEST. */
static uint64_t g_next_sequence = C30E_CCTV_CAPTURE_SEQUENCE_FIRST;
static bool g_inject_sink_alloc_fail = false;

/* ---- Checked size arithmetic ---- */

static bool checked_mul_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a == 0 || b == 0) { *out = 0; return true; }
    if (a > UINT64_MAX / b) return false;
    *out = a * b;
    return true;
}

static bool checked_add_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a > UINT64_MAX - b) return false;
    *out = a + b;
    return true;
}

/* ---- Default config: one producer, 1024 physical ring slots, usable =
 * ring_capacity - 1 per recorder reserve/commit semantics, sink covers the
 * usable ring. ---- */

void c30e_cctv_capture_config_set_defaults(c30e_cctv_capture_config *cfg) {
    if (!cfg) return;
    cfg->ring_capacity = 1024u;
    cfg->sink_capacity = 1023u;   /* physical - 1 usable slots */
    cfg->byte_budget = C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX;
    cfg->runtime_tier = C30E_CCTV_TIER_DETAILED;
}

/* ---- Context ---- */

struct c30e_cctv_capture {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_state state;
    c30e_cctv_capture_status status;
    c30e_cctv_capture_identity id;

    /* Tracked ownership: only what this context actually acquired. */
    bool recorder_init_done;
    bool producer_registered;
    bool collector_bound;
    bool producer_retired;
    bool collector_unbound;
    bool recorder_shutdown_ok;
    uint32_t producer_id;

    bool events_attempted;
    bool emission_refused;
    bool sink_overflow;   /* collect could not drain every committed event into the sink */
    bool storage_overflow;/* adapter evidence staging could not retain an event */

    c30e_cctv_sink sink;         /* caller-owned event staging, initialized at begin */
    c30e_cctv_evidence *evidence;/* transferred to the caller on finalize */
};

void c30e_cctv_capture_context_init(c30e_cctv_capture **out,
                                    const c30e_cctv_capture_config *cfg_in) {
    c30e_cctv_capture_config cfg;
    if (cfg_in) cfg = *cfg_in; else c30e_cctv_capture_config_set_defaults(&cfg);

    /* Budget preflight: worst-case aggregate capture memory (ring store
     * estimate, sink, adapter context, evidence staging, stats/manifest
     * snapshots) must stay within the caller's ceiling and the hard
     * 64 MiB foundation ceiling. Recorder storage is allocated by the
     * recorder itself; this is a conservative same-order estimate. */
    uint64_t ring_bytes = 0, sink_bytes = 0, fixed_bytes = 0, total = 0;
    bool ok = true;
    ok &= checked_mul_u64((uint64_t)cfg.ring_capacity, (uint64_t)sizeof(c30e_cctv_event), &ring_bytes);
    ok &= checked_mul_u64((uint64_t)cfg.sink_capacity, (uint64_t)sizeof(c30e_cctv_event), &sink_bytes);
    ok &= checked_add_u64(ring_bytes, sink_bytes, &total);
    ok &= checked_add_u64(total, sizeof(c30e_cctv_capture), &fixed_bytes);
    ok &= checked_add_u64(fixed_bytes, sizeof(c30e_cctv_sink), &fixed_bytes);
    ok &= checked_add_u64(fixed_bytes, sizeof(c30e_cctv_evidence), &fixed_bytes);
    ok &= checked_add_u64(fixed_bytes, sizeof(c30e_cctv_stats), &fixed_bytes);
    ok &= checked_add_u64(fixed_bytes, sizeof(c30e_cctv_run_manifest), &fixed_bytes);
    ok &= checked_add_u64(fixed_bytes, sizeof(c30e_cctv_capture_identity), &fixed_bytes);
    ok &= checked_add_u64(total, fixed_bytes, &total);

    if (!ok || cfg.ring_capacity < C30E_CCTV_RING_MIN_CAPACITY ||
        cfg.ring_capacity > C30E_CCTV_RING_MAX_CAPACITY || cfg.sink_capacity == 0u ||
        cfg.byte_budget > C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX || total > cfg.byte_budget) {
        if (out) *out = NULL;
        return;
    }

    c30e_cctv_capture *ctx = calloc(1, sizeof(*ctx));
    if (!ctx) { if (out) *out = NULL; return; }
    ctx->cfg = cfg;

    if (!C30E_CCTV_COMPILE_ENABLED) {
        /* Compile-disabled: disabled context, zero recorder calls. */
        ctx->state = C30E_CCTV_CAPTURE_STATE_DISABLED;
        ctx->status = C30E_CCTV_CAPTURE_DISABLED;
    } else if (cfg.runtime_tier == C30E_CCTV_TIER_OFF) {
        /* Forced OFF tier: disabled context, zero recorder calls. */
        ctx->state = C30E_CCTV_CAPTURE_STATE_DISABLED;
        ctx->status = C30E_CCTV_CAPTURE_DISABLED;
    } else {
        /* Lift the recorder off the sticky OFF tier. init is idempotent when
         * already initialized: it returns OK without resetting state, so
         * re-entry across capture contexts within one process is safe. */
        c30e_cctv_config rec_cfg = {0};
        rec_cfg.tier = cfg.runtime_tier;
        rec_cfg.byte_budget = cfg.byte_budget;
        rec_cfg.ring_capacity = cfg.ring_capacity;
        if (c30e_cctv_init(&rec_cfg) != C30E_CCTV_OK) {
            /* Allocation failure: the tier sticks OFF and no context is
             * usable; release what we allocated and report none. */
            free(ctx);
            if (out) *out = NULL;
            return;
        }
        ctx->state = C30E_CCTV_CAPTURE_STATE_ELIGIBLE;
        ctx->status = C30E_CCTV_CAPTURE_OK;
    }
    if (out) *out = ctx;
}

void c30e_cctv_capture_context_destroy(c30e_cctv_capture *ctx) {
    if (!ctx) return;

    if (ctx->state == C30E_CCTV_CAPTURE_STATE_ACTIVE ||
        ctx->state == C30E_CCTV_CAPTURE_STATE_FINALIZING ||
        ctx->state == C30E_CCTV_CAPTURE_STATE_FAILED) {
        /* Bounded cleanup once each, in dependency order: retire (rolls
         * back any open reservation), discard pending records (retired
         * producer + collector owner required), unbind the collector this
         * context bound, then shut down the run this context initialized.
         * Runs for mid-flight captures and for failed captures whose
         * resources would otherwise leak. */
        if (C30E_CCTV_COMPILE_ENABLED) {
            if (ctx->producer_registered && !ctx->producer_retired)
                (void)c30e_cctv_producer_retire(ctx->producer_id);
            if (ctx->producer_registered && ctx->producer_retired &&
                !ctx->collector_unbound)
                (void)c30e_cctv_ring_discard_pending(ctx->producer_id);
            if (ctx->collector_bound && !ctx->collector_unbound)
                (void)c30e_cctv_collector_unbind();
            if (ctx->recorder_init_done && !ctx->recorder_shutdown_ok)
                (void)c30e_cctv_shutdown();
        }
        if (ctx->status == C30E_CCTV_CAPTURE_OK)
            ctx->status = C30E_CCTV_CAPTURE_ABANDONED;
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
    }

    if (ctx->evidence) {
        free(ctx->evidence->events);
        free(ctx->evidence);
    }
    free(ctx->sink.events);
    free(ctx);
}

c30e_cctv_capture_status c30e_cctv_capture_get_status(const c30e_cctv_capture *ctx) {
    return ctx ? ctx->status : C30E_CCTV_CAPTURE_INVALID_STATE;
}

c30e_cctv_capture_state c30e_cctv_capture_get_state(const c30e_cctv_capture *ctx) {
    return ctx ? ctx->state : C30E_CCTV_CAPTURE_STATE_FAILED;
}

const c30e_cctv_capture_identity *c30e_cctv_capture_get_identity(const c30e_cctv_capture *ctx) {
    return ctx ? &ctx->id : NULL;
}

const c30e_cctv_evidence *c30e_cctv_capture_get_evidence(const c30e_cctv_capture *ctx) {
    return ctx ? ctx->evidence : NULL;
}

int c30e_cctv_capture_is_compile_enabled(void) {
    return C30E_CCTV_COMPILE_ENABLED ? 1 : 0;
}

int c30e_cctv_capture_is_runtime_enabled(void) {
    if (!C30E_CCTV_COMPILE_ENABLED) return 0;
    return c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF ? 1 : 0;
}

uint64_t c30e_cctv_capture_usable_ring_capacity(uint32_t ring_capacity) {
    return ring_capacity > C30E_CCTV_CAPTURE_RING_GUARD
               ? (uint64_t)ring_capacity - C30E_CCTV_CAPTURE_RING_GUARD
               : 0u;
}

/* ---- Identity: independent of request payload, wire id, model ---- */

static uint32_t mix_u32(uint32_t v) {
    v ^= v >> 16; v *= 0x85ebca6bu; v ^= v >> 13; v *= 0xc2b2ae35u; v ^= v >> 16;
    return v;
}

static void assign_identity(c30e_cctv_capture *ctx) {
    (void)c30e_cctv_new_run_id(ctx->id.capture_id);
    ctx->id.request_sequence = g_next_sequence;
    ctx->id.forward_id = mix_u32((uint32_t)((uint32_t)ctx->id.capture_id[0]
                        | ((uint32_t)ctx->id.capture_id[1] << 8)
                        | ((uint32_t)ctx->id.capture_id[2] << 16)
                        | ((uint32_t)ctx->id.capture_id[3] << 24)))
                         ^ (uint32_t)ctx->id.request_sequence;
    ctx->id.task_id = ((uint64_t)mix_u32((uint32_t)((uint32_t)ctx->id.capture_id[4]
                          | ((uint32_t)ctx->id.capture_id[5] << 8)
                          | ((uint32_t)ctx->id.capture_id[6] << 16)
                          | ((uint32_t)ctx->id.capture_id[7] << 24))) << 32)
                      | (uint64_t)mix_u32((uint32_t)((uint32_t)ctx->id.capture_id[8]
                          | ((uint32_t)ctx->id.capture_id[9] << 8)
                          | ((uint32_t)ctx->id.capture_id[10] << 16)
                          | ((uint32_t)ctx->id.capture_id[11] << 24)));
}

/* ---- One-shot capture begin ---- */

c30e_cctv_capture_status c30e_cctv_capture_begin(c30e_cctv_capture *ctx) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;

    /* A context disabled by compile/runtime gate stays disabled: that is
     * terminal too, even if the recorder tier is later observed DETAILED. */
    if (ctx->state == C30E_CCTV_CAPTURE_STATE_DISABLED)
        return C30E_CCTV_CAPTURE_DISABLED;

    /* Disabled by compile or runtime gate: zero recorder calls, terminal.
     * Retain a previously recorded failure status rather than overwriting it. */
    if (!C30E_CCTV_COMPILE_ENABLED || !c30e_cctv_capture_is_runtime_enabled()) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_DISABLED;
        if (ctx->status == C30E_CCTV_CAPTURE_OK)
            ctx->status = C30E_CCTV_CAPTURE_DISABLED;
        return C30E_CCTV_CAPTURE_DISABLED;
    }

    /* One-shot: any other terminal state rejects later attempts; never restart. */
    if (ctx->state == C30E_CCTV_CAPTURE_STATE_UNSUPPORTED ||
        ctx->state == C30E_CCTV_CAPTURE_STATE_FAILED ||
        ctx->state == C30E_CCTV_CAPTURE_STATE_FINALIZED)
        return C30E_CCTV_CAPTURE_INVALID_STATE;

    ctx->state = C30E_CCTV_CAPTURE_STATE_STARTING;
    ctx->status = C30E_CCTV_CAPTURE_OK;

    /* Checked sequence space: exhaustion stops qualification, never wraps,
     * and consumes no sink/recorder resources. */
    if (g_next_sequence >= C30E_CCTV_CAPTURE_SEQUENCE_MAX) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED;
        return C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED;
    }
    assign_identity(ctx);

    /* Sink staging (caller-owned copies); allocation failure is an adapter
     * allocation failure, not a recorder failure: zero recorder calls so far
     * beyond id generation, which does not touch recorder state. */
    if (g_inject_sink_alloc_fail ||
        c30e_cctv_sink_init(&ctx->sink, ctx->cfg.sink_capacity) != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_ALLOC_FAILED;
        return C30E_CCTV_CAPTURE_ALLOC_FAILED;
    }

    /* Recorder lifecycle: this context starts a fresh run. c30e_cctv_init
     * returns OK when already initialized; the adapter treats the run it
     * initializes as its own and shuts it down at finalize/destroy. */
    if (c30e_cctv_init(NULL) != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_ALLOC_FAILED;
        free(ctx->sink.events); ctx->sink.events = NULL;
        return C30E_CCTV_CAPTURE_ALLOC_FAILED;
    }
    ctx->recorder_init_done = true;

    if (c30e_cctv_producer_register(&ctx->producer_id) != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_REGISTER_FAILED;
        (void)c30e_cctv_shutdown();
        ctx->recorder_init_done = false;
        free(ctx->sink.events); ctx->sink.events = NULL;
        return C30E_CCTV_CAPTURE_REGISTER_FAILED;
    }
    ctx->producer_registered = true;

    if (c30e_cctv_collector_bind() != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_BIND_FAILED;
        (void)c30e_cctv_producer_retire(ctx->producer_id);
        ctx->producer_retired = true;
        (void)c30e_cctv_shutdown();
        ctx->recorder_init_done = false;
        free(ctx->sink.events); ctx->sink.events = NULL;
        return C30E_CCTV_CAPTURE_BIND_FAILED;
    }
    ctx->collector_bound = true;

    ctx->state = C30E_CCTV_CAPTURE_STATE_ACTIVE;
    ctx->status = C30E_CCTV_CAPTURE_OK;
    g_next_sequence++;
    return C30E_CCTV_CAPTURE_OK;
}

/* ---- Emission ---- */

c30e_cctv_capture_status c30e_cctv_capture_reserve_event(c30e_cctv_capture *ctx,
                                                         c30e_event_family family,
                                                         c30e_cctv_event **out_event) {
    if (!ctx || !out_event) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (ctx->state == C30E_CCTV_CAPTURE_STATE_DISABLED)
        return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    c30e_cctv_event *ev = c30e_cctv_reserve_event(ctx->producer_id, family);
    if (!ev) return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    *out_event = ev;
    return C30E_CCTV_CAPTURE_OK;
}

c30e_cctv_capture_status c30e_cctv_capture_commit_event(c30e_cctv_capture *ctx,
                                                        c30e_cctv_event *event) {
    if (!ctx || !event) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (ctx->state == C30E_CCTV_CAPTURE_STATE_DISABLED)
        return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    ctx->events_attempted = true;
    if (c30e_cctv_commit_event(ctx->producer_id, event) != C30E_CCTV_OK) {
        ctx->emission_refused = true;
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    return C30E_CCTV_CAPTURE_OK;
}

c30e_cctv_capture_status c30e_cctv_capture_emit_tag(c30e_cctv_capture *ctx, uint64_t tag) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (ctx->state == C30E_CCTV_CAPTURE_STATE_DISABLED)
        return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    ctx->events_attempted = true;
    if (c30e_cctv_emit_tag(ctx->producer_id, tag) != C30E_CCTV_OK) {
        /* Emission refusal is fail-closed: the context fails but keeps its
         * open reservation so abandon can retire it (rolling back the
         * reservation and counting the drop). */
        ctx->emission_refused = true;
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_EMISSION_LOSS;
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    return C30E_CCTV_CAPTURE_OK;
}

/* ---- Finalize: collect -> retire -> discard -> unbind -> final_stats -> shutdown ---- */

c30e_cctv_capture_status c30e_cctv_capture_finalize(c30e_cctv_capture *ctx,
                                                    c30e_cctv_evidence **out_evidence) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (out_evidence) *out_evidence = NULL;

    if (ctx->state == C30E_CCTV_CAPTURE_STATE_DISABLED)
        return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;

    ctx->state = C30E_CCTV_CAPTURE_STATE_FINALIZING;
    c30e_cctv_capture_status st = C30E_CCTV_CAPTURE_OK;
    bool ok = true;

    /* Manifest binding while the recorder is still live. */
    c30e_cctv_run_manifest manifest;
    memset(&manifest, 0, sizeof(manifest));
    if (C30E_CCTV_COMPILE_ENABLED &&
        c30e_cctv_get_manifest(&manifest) != C30E_CCTV_OK) {
        st = C30E_CCTV_CAPTURE_FINALIZE_FAILED; ok = false;
    }

    /* 1. Collect: linear duplicate scan into caller-owned sink. The collect
     * return equals sink.count on a single drain of an empty sink, so sink
     * overflow is detected instead by a sink filled to capacity: committed
     * events the sink could not retain remain in the ring and are counted as
     * explicit retained loss at discard (lost, advancing drop_epoch). */
    uint32_t collected = 0;
    if (C30E_CCTV_COMPILE_ENABLED && ctx->collector_bound) {
        collected = c30e_cctv_collect(&ctx->sink);
        if (ctx->sink.count == ctx->sink.capacity && collected > 0) {
            ctx->sink_overflow = true;
            ctx->storage_overflow = true;
        }
        /* Absence of collected events is not itself a failure: an empty
         * capture (no emission attempts) drains to an empty sink. */
    } else if (C30E_CCTV_COMPILE_ENABLED) {
        st = C30E_CCTV_CAPTURE_COLLECTION_FAILURE; ok = false;
    }

    /* 2. Retire the producer (rolls back any open reservation). */
    if (ok && C30E_CCTV_COMPILE_ENABLED && ctx->producer_registered &&
        !ctx->producer_retired) {
        if (c30e_cctv_producer_retire(ctx->producer_id) != C30E_CCTV_OK) {
            st = C30E_CCTV_CAPTURE_FINALIZE_FAILED; ok = false;
        } else {
            ctx->producer_retired = true;
        }
    }

    /* 3. Discard pending records (requires retired producer + collector owner,
     * so it runs while this context is still bound). */
    if (ok && C30E_CCTV_COMPILE_ENABLED && ctx->producer_registered &&
        ctx->producer_retired && !ctx->collector_unbound) {
        if (c30e_cctv_ring_discard_pending(ctx->producer_id) != C30E_CCTV_OK) {
            st = C30E_CCTV_CAPTURE_FINALIZE_FAILED; ok = false;
        }
    }

    /* 4. Unbind the collector. */
    if (ok && C30E_CCTV_COMPILE_ENABLED && ctx->collector_bound &&
        !ctx->collector_unbound) {
        if (c30e_cctv_collector_unbind() != C30E_CCTV_OK) {
            st = C30E_CCTV_CAPTURE_FINALIZE_FAILED; ok = false;
        } else {
            ctx->collector_unbound = true;
        }
    }

    /* 5. Shutdown the run this context acquired. */
    if (ok && C30E_CCTV_COMPILE_ENABLED && ctx->recorder_init_done &&
        !ctx->recorder_shutdown_ok) {
        if (c30e_cctv_shutdown() != C30E_CCTV_OK) {
            st = C30E_CCTV_CAPTURE_FINALIZE_FAILED; ok = false;
        } else {
            ctx->recorder_shutdown_ok = true;
        }
    }

    /* 6. Final-stat snapshot: the recorder caches final accounting at a
     * successful shutdown, immediately before freeing ring storage, so the
     * snapshot is available here with real counters. Zero would be
     * indistinguishable from an empty run and must not be reported as real
     * evidence. */
    c30e_cctv_stats final_stats;
    memset(&final_stats, 0, sizeof(final_stats));
    if (ok && C30E_CCTV_COMPILE_ENABLED && ctx->recorder_shutdown_ok) {
        c30e_cctv_get_final_stats(&final_stats);
    }

    if (!ok) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = st;
        return st;
    }

    /* Success: transfer caller-owned evidence. The evidence bundle outlives
     * the recorder run; the adapter no longer owns it. */
    c30e_cctv_evidence *ev = calloc(1, sizeof(*ev));
    if (!ev) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_ALLOC_FAILED;
        return C30E_CCTV_CAPTURE_ALLOC_FAILED;
    }
    memcpy(ev->capture_id, ctx->id.capture_id, sizeof(ev->capture_id));
    ev->request_sequence = ctx->id.request_sequence;
    ev->forward_id = ctx->id.forward_id;
    ev->task_id = ctx->id.task_id;
    memcpy(ev->run_id, manifest.run_id, sizeof(ev->run_id));
    ev->schema_version = manifest.schema_version;
    ev->ring_capacity = manifest.ring_capacity;
    ev->registry_slots = manifest.registry_slots;
    ev->final_stats = final_stats;
    ev->collect_calls = 1;
    ev->events_drained = ctx->sink.count;
    ev->events = ctx->sink.events;      /* ownership transfer */
    ev->event_count = ctx->sink.count;
    ev->sink_overflow = ctx->sink_overflow;
    ev->emission_loss = ctx->emission_refused;
    ev->storage_overflow = ctx->storage_overflow;
    ctx->sink.events = NULL;            /* not owned by the context anymore */

    ctx->state = C30E_CCTV_CAPTURE_STATE_FINALIZED;
    ctx->status = C30E_CCTV_CAPTURE_OK;
    if (out_evidence) *out_evidence = ev;
    return C30E_CCTV_CAPTURE_OK;
}

/* ---- Abandon ---- */

void c30e_cctv_capture_abandon(c30e_cctv_capture *ctx) {
    if (!ctx) return;
    if (ctx->state == C30E_CCTV_CAPTURE_STATE_DISABLED ||
        ctx->state == C30E_CCTV_CAPTURE_STATE_UNSUPPORTED ||
        ctx->state == C30E_CCTV_CAPTURE_STATE_FINALIZED)
        return;

    if (C30E_CCTV_COMPILE_ENABLED) {
        /* Bounded cleanup, once each, in dependency order. A failed capture
         * still owns the resources it acquired and must release them rather
         * than leak recorder state. */
        if (ctx->producer_registered && !ctx->producer_retired) {
            if (c30e_cctv_producer_retire(ctx->producer_id) == C30E_CCTV_OK)
                ctx->producer_retired = true;
        }
        if (ctx->producer_registered && ctx->producer_retired &&
            !ctx->collector_unbound)
            (void)c30e_cctv_ring_discard_pending(ctx->producer_id);
        if (ctx->collector_bound && !ctx->collector_unbound)
            (void)c30e_cctv_collector_unbind();
        if (ctx->recorder_init_done && !ctx->recorder_shutdown_ok)
            (void)c30e_cctv_shutdown();
    }
    ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
    if (ctx->status == C30E_CCTV_CAPTURE_OK)
        ctx->status = C30E_CCTV_CAPTURE_ABANDONED;
}

/* ---- Evidence release ---- */

void c30e_cctv_capture_evidence_release(c30e_cctv_evidence *evidence) {
    if (!evidence) return;
    free(evidence->events);
    free(evidence);
}

/* ---- Fixture-only hooks (never in production interfaces) ---- */

#ifdef C30E_CCTV_CAPTURE_TEST

void c30e_cctv_capture_test_force_sequence(uint64_t sequence) {
    g_next_sequence = sequence;
}

void c30e_cctv_capture_test_fail_sink_alloc(bool fail) {
    g_inject_sink_alloc_fail = fail;
}

void c30e_cctv_capture_test_reset(void) {
    g_next_sequence = C30E_CCTV_CAPTURE_SEQUENCE_FIRST;
    g_inject_sink_alloc_fail = false;
}

#endif /* C30E_CCTV_CAPTURE_TEST */
