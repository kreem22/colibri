#ifndef C30E_CCTV_CAPTURE_H
#define C30E_CCTV_CAPTURE_H

/*
 * C30e E2.3b1 — Generic capture adapter foundation (isolated, standalone).
 *
 * Model-neutral wrapper around the accepted standalone recorder
 * (c/c30e_cctv_observer.[ch]). The adapter owns one capture attempt per
 * context: lifecycle, identity generation, allowed event construction,
 * explicit wrapper-level status, and caller-owned evidence. It never
 * modifies the recorder or validator, never adopts foreign recorder state,
 * and never retires another producer or unbinds a foreign collector.
 *
 * Compile gate: recorder calls are emitted only under C30E_CCTV_ENABLED.
 * Runtime gate: observation requires a non-OFF recorder tier.
 * Both gates fail closed: a disabled capture makes zero recorder calls.
 *
 * Wrapper-level capture status is evidence-adjacent bookkeeping, not a
 * validator completeness verdict. A successfully finalized capture means
 * "evidence collected and awaiting independent validation", nothing more.
 */

#include "c30e_cctv_observer.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Hard aggregate capture-memory ceiling for this foundation build:
 * ring storage + sink + adapter context + evidence staging must stay
 * within it. Distinct from the validator's standalone 64 MiB scratch ceiling. */
#define C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX (64ULL * 1024ULL * 1024ULL)

/* One capture attempt per context; the identity sequence space is
 * 64-bit and checked (saturating exhaustion, never wraps). */
#define C30E_CCTV_CAPTURE_SEQUENCE_MAX UINT64_MAX

/* ---- Wrapper-level status (not a validator verdict) ---- */

typedef enum {
    C30E_CCTV_CAPTURE_OK = 0,                 /* finalized; evidence awaits validation */
    C30E_CCTV_CAPTURE_DISABLED = 1,           /* compile or runtime OFF; zero recorder calls */
    C30E_CCTV_CAPTURE_UNSUPPORTED = 2,        /* scope or config not supported */
    C30E_CCTV_CAPTURE_ALLOC_FAILED = 3,       /* init / sink / context allocation failure */
    C30E_CCTV_CAPTURE_REGISTER_FAILED = 4,    /* producer registration refused */
    C30E_CCTV_CAPTURE_BIND_FAILED = 5,        /* collector binding refused */
    C30E_CCTV_CAPTURE_EMISSION_LOSS = 6,      /* emit/commit refused or lost */
    C30E_CCTV_CAPTURE_COLLECTION_FAILURE = 7, /* collection step could not run */
    C30E_CCTV_CAPTURE_OVERFLOW = 8,           /* sink/storage overflow retained as explicit loss */
    C30E_CCTV_CAPTURE_ABANDONED = 9,          /* capture never finalized */
    C30E_CCTV_CAPTURE_FINALIZE_FAILED = 10,   /* collect/retire/discard/unbind/shutdown failure */
    C30E_CCTV_CAPTURE_INVALID_STATE = 11,     /* API misuse for current state */
    C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED = 12 /* checked identity space exhausted */
} c30e_cctv_capture_status;

/* ---- Explicit 8-state lifecycle state machine ---- */

typedef enum {
    C30E_CCTV_CAPTURE_STATE_DISABLED = 0,   /* compile/runtime OFF (terminal) */
    C30E_CCTV_CAPTURE_STATE_ELIGIBLE = 1,   /* context ready, capture not started */
    C30E_CCTV_CAPTURE_STATE_STARTING = 2,   /* recorder init/register/bind in progress */
    C30E_CCTV_CAPTURE_STATE_ACTIVE = 3,     /* emitting allowed events */
    C30E_CCTV_CAPTURE_STATE_FINALIZING = 4, /* collect / retire / discard / unbind / shutdown */
    C30E_CCTV_CAPTURE_STATE_FINALIZED = 5,  /* evidence available (awaiting validation) */
    C30E_CCTV_CAPTURE_STATE_UNSUPPORTED = 6,/* scope/config rejected (terminal) */
    C30E_CCTV_CAPTURE_STATE_FAILED = 7      /* terminal failure; one-shot consumed */
} c30e_cctv_capture_state;

/* ---- Capture identity (independent of request payload, wire id, model) ----

 * capture_id is drawn from the accepted recorder's random-ID facility
 * (c30e_cctv_new_run_id), never from the request. request_sequence is a
 * per-context monotonic counter that is checked against
 * C30E_CCTV_CAPTURE_SEQUENCE_MAX: exhaustion stops capture qualification,
 * it never wraps. forward_id/task_id are derived from capture_id plus
 * sequence and are collision-safe within the bounded capture namespace. */

typedef struct {
    uint8_t capture_id[16];
    uint64_t request_sequence;
    uint32_t forward_id;
    uint64_t task_id;
} c30e_cctv_capture_identity;

/* Forward declaration used by the finalize prototype below. */
struct c30e_cctv_evidence;
typedef struct c30e_cctv_evidence c30e_cctv_evidence;

/* ---- Adapter configuration ---- */

typedef struct {
    uint32_t ring_capacity;  /* physical ring slots (>= 2; recorder rounds to pow2) */
    uint32_t sink_capacity;  /* sink entries; should cover the usable ring (ring_capacity - 1) */
    uint64_t byte_budget;    /* aggregate capture-memory ceiling, <= 64 MiB */
    /* Forced recorder tier for this context. OFF selects the disabled path
     * with zero recorder calls; any other tier lifts the recorder off the
     * sticky OFF tier through an idempotent init at context initialization. */
    c30e_cctv_tier runtime_tier;
} c30e_cctv_capture_config;

/* Opaque in production: allocated and owned by the caller via the context
 * lifecycle below. Exactly one capture attempt per context. */
typedef struct c30e_cctv_capture c30e_cctv_capture;

/* ---- Context lifecycle ---- */

void c30e_cctv_capture_config_set_defaults(c30e_cctv_capture_config *cfg);

/* Allocate context and sink staging. Preflights the aggregate memory budget
 * (ring store estimate + sink + context + evidence/snapshot staging) against
 * cfg->byte_budget and the hard C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX ceiling.
 * Stores the context at *out, or NULL on budget/allocation failure. Zero
 * recorder calls; no runtime or clock reads. */
void c30e_cctv_capture_context_init(c30e_cctv_capture **out,
                                   const c30e_cctv_capture_config *cfg);

/* Best-effort bounded cleanup, then release context memory. If a capture is
 * still active or finalizing, abandons once (retire / discard / unbind /
 * shutdown, each attempted once, no retry loop) and records ABANDONED. Never
 * retires another producer, never unbinds a foreign collector, never destroys
 * recorder state the adapter did not acquire. Failed cleanup stays visible;
 * no automatic reinitialization follows. */
void c30e_cctv_capture_context_destroy(c30e_cctv_capture *ctx);

/* ---- One-shot capture ---- */

/* Begin the one-shot capture. Consumes the capture opportunity even on
 * failure: after any terminal result, a later begin returns
 * C30E_CCTV_CAPTURE_INVALID_STATE and never silently restarts the recorder.
 *
 * Steps: disabled/gate checks -> identity assignment -> recorder init
 * (adapter-owned fresh run) -> producer register -> collector bind -> ACTIVE.
 * On failure the state moves to FAILED/UNSUPPORTED/DISABLED with the
 * corresponding status and bounded best-effort cleanup of what this context
 * acquired. */
c30e_cctv_capture_status c30e_cctv_capture_begin(c30e_cctv_capture *ctx);

/* Allowed event: one task event (C30E_EV_TASK) per emit, carrying the
 * caller's tag in hdr.task_id. Returns OK on committed emission; any
 * recorder refusal moves the capture to FAILED with EMISSION_LOSS. */
c30e_cctv_capture_status c30e_cctv_capture_emit_tag(c30e_cctv_capture *ctx, uint64_t tag);

/* Raw reserve/commit pass-through for callers constructing their own allowed
 * event envelope. Recorder ownership and reservation validation are enforced
 * by the recorder itself; the adapter translates non-OK results to
 * EMISSION_LOSS and FAILED. reserve_event returns the ring slot pointer
 * (valid until commit/abandon/shutdown); the adapter does not retain it. */
c30e_cctv_capture_status c30e_cctv_capture_reserve_event(c30e_cctv_capture *ctx,
                                                         c30e_event_family family,
                                                         c30e_cctv_event **out_event);
c30e_cctv_capture_status c30e_cctv_capture_commit_event(c30e_cctv_capture *ctx,
                                                         c30e_cctv_event *event);

/* Finalize: collect -> retire -> discard pending -> unbind -> shutdown.
 * On success produces caller-owned evidence and status OK
 * (evidence awaiting validation). On any failure moves to FAILED with
 * FINALIZE_FAILED (or COLLECTION_FAILURE); no evidence is released and
 * cleanup of the steps already attempted is bounded (once each). */
c30e_cctv_capture_status c30e_cctv_capture_finalize(c30e_cctv_capture *ctx,
                                                    c30e_cctv_evidence **out_evidence);

/* Best-effort abandonment of an in-progress capture (no finalize). Records
 * ABANDONED; cleanup steps attempted once each, no retries. Safe to call
 * from any state; no-op after terminal states except recording ABANDONED
 * when the capture was ACTIVE/FINALIZING and not already terminal. */
void c30e_cctv_capture_abandon(c30e_cctv_capture *ctx);

/* ---- Status / introspection ---- */

c30e_cctv_capture_status c30e_cctv_capture_get_status(const c30e_cctv_capture *ctx);
c30e_cctv_capture_state c30e_cctv_capture_get_state(const c30e_cctv_capture *ctx);
const c30e_cctv_capture_identity *c30e_cctv_capture_get_identity(const c30e_cctv_capture *ctx);

/* Compile gate (no side effects). Runtime gate (no side effects, zero
 * recorder calls): true only while the recorder tier is not OFF. */
int c30e_cctv_capture_is_compile_enabled(void);
int c30e_cctv_capture_is_runtime_enabled(void);

/* Usable ring capacity per accepted reserve/commit semantics: one slot is
 * always kept as the full-ring guard, so usable = physical - 1. */
uint64_t c30e_cctv_capture_usable_ring_capacity(uint32_t ring_capacity);


/* ---- Fixture-only hooks. Guarded by C30E_CCTV_CAPTURE_TEST; never part of
 * production interfaces, never linked into production machinery. ---- */

#ifdef C30E_CCTV_CAPTURE_TEST
/* Force the identity sequence counter (exhaustion is then one begin away). */
void c30e_cctv_capture_test_force_sequence(uint64_t sequence);
/* Make the next context allocation fail (sink allocation injection). */
void c30e_cctv_capture_test_fail_sink_alloc(bool fail);
/* Reset all fixture hook state. */
void c30e_cctv_capture_test_reset(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_CAPTURE_H */
/* Caller-owned evidence bundle: snapshot of final statistics plus the
 * drained ring contents the adapter collected. Ownership transfers to the
 * caller on successful finalize; c30e_cctv_capture_evidence_release frees it.
 * A non-NULL bundle is only meaningful together with a finalize status of
 * C30E_CCTV_CAPTURE_OK; it is not a validator completeness verdict. */
struct c30e_cctv_evidence {
    uint64_t              events_drained;
    uint32_t              collect_calls;
    c30e_cctv_stats       final_stats;
    c30e_cctv_event      *events;        /* copy of drained records, or NULL */
    size_t                event_count;
    uint8_t               capture_id[16];
    uint64_t              request_sequence;
    uint32_t              forward_id;
    uint64_t              task_id;
    uint8_t               run_id[16];
    uint32_t              schema_version;
    uint32_t              ring_capacity;
    uint32_t              registry_slots;
    int                   sink_overflow;
    int                   emission_loss;
    int                   storage_overflow;
};

void c30e_cctv_capture_evidence_release(c30e_cctv_evidence *evidence);
