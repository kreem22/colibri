#ifndef C30E_CCTV_CAPTURE_H
#define C30E_CCTV_CAPTURE_H

/*
 * Model-neutral, bounded capture adapter for the accepted standalone recorder.
 * The caller must exclusively serialize recorder lifecycle operations while
 * an adapter capture is being created, run, and finalized. In particular, no
 * other code may initialize, shut down, register, retire, bind, or unbind the
 * recorder during that interval. The recorder API has no ownership token;
 * this precondition, plus observing OFF before initialization, is the
 * ownership boundary. A check followed by init is not safe without it.
 */

#include "c30e_cctv_observer.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX (64ULL * 1024ULL * 1024ULL)
#define C30E_CCTV_CAPTURE_RECORDER_BUDGET_DEFAULT (1ULL * 1024ULL * 1024ULL)
#define C30E_CCTV_CAPTURE_SEQUENCE_MAX UINT64_MAX

typedef enum {
    C30E_CCTV_CAPTURE_OK = 0,
    C30E_CCTV_CAPTURE_DISABLED = 1,
    C30E_CCTV_CAPTURE_UNSUPPORTED = 2,
    C30E_CCTV_CAPTURE_ALLOC_FAILED = 3,
    C30E_CCTV_CAPTURE_REGISTER_FAILED = 4,
    C30E_CCTV_CAPTURE_BIND_FAILED = 5,
    C30E_CCTV_CAPTURE_EMISSION_LOSS = 6,
    C30E_CCTV_CAPTURE_COLLECTION_FAILURE = 7,
    C30E_CCTV_CAPTURE_OVERFLOW = 8,
    C30E_CCTV_CAPTURE_ABANDONED = 9,
    C30E_CCTV_CAPTURE_FINALIZE_FAILED = 10,
    C30E_CCTV_CAPTURE_INVALID_STATE = 11,
    C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED = 12,
    C30E_CCTV_CAPTURE_OWNERSHIP_CONFLICT = 13,
    C30E_CCTV_CAPTURE_WRONG_THREAD = 14
} c30e_cctv_capture_status;

typedef enum {
    C30E_CCTV_CAPTURE_STATE_DISABLED = 0,
    C30E_CCTV_CAPTURE_STATE_ELIGIBLE = 1,
    C30E_CCTV_CAPTURE_STATE_STARTING = 2,
    C30E_CCTV_CAPTURE_STATE_ACTIVE = 3,
    C30E_CCTV_CAPTURE_STATE_FINALIZING = 4,
    C30E_CCTV_CAPTURE_STATE_FINALIZED = 5,
    C30E_CCTV_CAPTURE_STATE_UNSUPPORTED = 6,
    C30E_CCTV_CAPTURE_STATE_FAILED = 7
} c30e_cctv_capture_state;

typedef struct {
    uint8_t capture_id[C30E_CCTV_RUN_ID_BYTES];
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint64_t request_sequence;
    uint32_t forward_id;
    uint64_t task_id;
} c30e_cctv_capture_identity;

typedef struct {
    uint32_t ring_capacity;          /* normalized physical power-of-two slots */
    uint32_t sink_capacity;          /* >= ring_capacity - 1 outside fixtures */
    uint64_t byte_budget;            /* aggregate adapter + recorder ceiling */
    uint64_t recorder_byte_budget;   /* explicit recorder-private sub-budget */
    c30e_cctv_tier runtime_tier;     /* OFF by default */
} c30e_cctv_capture_config;

typedef struct c30e_cctv_capture c30e_cctv_capture;

/* Typed, bounded computational envelopes. Handles are values, not recorder
 * slots; callers cannot select event families, labels, or payloads. */
typedef enum {
    C30E_CAPTURE_FORWARD = 1,
    C30E_CAPTURE_LAYER = 2,
    C30E_CAPTURE_ATTENTION = 3,
    C30E_CAPTURE_DELTANET = 4,
    C30E_CAPTURE_MOE = 5
} c30e_cctv_capture_kind;

typedef struct {
    uint64_t token;
} c30e_cctv_capture_handle;

typedef enum {
    C30E_CAPTURE_SCOPE_OPEN = 1,
    C30E_CAPTURE_SCOPE_PROFILE_LIMIT = 2,
    C30E_CAPTURE_SCOPE_UNSUPPORTED_FORWARD = 3,
    C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE = 4,
    C30E_CAPTURE_SCOPE_CLOSED = 5
} c30e_cctv_capture_scope_disposition;

typedef struct {
    uint32_t version;
    uint32_t declared_profile;
    uint32_t intentional_exclusions;
    uint32_t declared_forward_limit;
    uint32_t selected_forward_count;
    uint32_t selected_forward_ids[2];
    uint8_t scope_opened;
    uint8_t scope_closed;
    uint8_t disposition;
    uint8_t unexpected_loss;
    uint8_t timing_unavailable;
    uint8_t observation_failure;
    uint8_t reserved[2];
} c30e_cctv_capture_scope;

enum {
    C30E_CAPTURE_EXCLUDE_VERIFY = 1u << 0,
    C30E_CAPTURE_EXCLUDE_SPECULATIVE = 1u << 1,
    C30E_CAPTURE_EXCLUDE_ROLLBACK = 1u << 2,
    C30E_CAPTURE_EXCLUDE_ACCELERATED = 1u << 3,
    C30E_CAPTURE_EXCLUDE_UNSUPPORTED_TOPOLOGY = 1u << 4
};

/*
 * Caller-owned, self-contained result. `manifest` is copied before capture
 * teardown and `final_stats` is available only after successful recorder
 * shutdown. `quality_status` records capture quality independently of the
 * successful/failed finalization disposition. Events own the former sink
 * allocation; releasing the evidence frees both allocations.
 */
typedef struct c30e_cctv_evidence {
    uint32_t version;
    c30e_cctv_capture_status quality_status;
    uint8_t final_snapshot_available;
    uint8_t abandoned;
    uint8_t emission_loss;
    uint8_t collection_failure;
    uint8_t sink_overflow;
    uint8_t discarded_events;
    uint8_t cleanup_failed;
    uint8_t reserved;
    uint64_t events_drained;
    uint64_t emission_attempts;
    uint64_t emission_refusals;
    uint64_t aggregate_allocation_bound;
    uint64_t recorder_allocation_limit;
    uint64_t recorder_allocated_bytes;
    uint64_t sink_allocation_bytes;
    uint64_t context_allocation_bytes;
    uint64_t evidence_allocation_bytes;
    uint32_t collect_calls;
    size_t event_count;
    c30e_cctv_run_manifest manifest;
    c30e_cctv_stats final_stats;
    c30e_cctv_event *events;
    uint32_t cleanup_error_mask;
    uint8_t capture_id[C30E_CCTV_RUN_ID_BYTES];
    uint8_t snapshot_run_id[C30E_CCTV_RUN_ID_BYTES];
    uint64_t request_sequence;
    uint32_t forward_id;
    uint64_t task_id;
    c30e_cctv_capture_scope scope;
} c30e_cctv_evidence;

void c30e_cctv_capture_config_set_defaults(c30e_cctv_capture_config *cfg);

/*
 * Allocate local context/evidence/sink staging only for an enabled request.
 * Compile-disabled and runtime-OFF configurations return a shared immutable
 * disabled handle without allocation or recorder calls. This function never
 * initializes, adopts, or otherwise changes recorder state.
 */
void c30e_cctv_capture_context_init(c30e_cctv_capture **out,
                                   const c30e_cctv_capture_config *cfg);

/* Release clears *handle, including after a historical cleanup failure.
 * An unresolved owned recorder or wrong-thread call retains the valid handle.
 * The shared disabled handle is cleared without touching the recorder.
 * NULL handle is invalid; *handle == NULL is an idempotent successful no-op.
 * The returned capture status and handle ownership are independent. */
c30e_cctv_capture_status c30e_cctv_capture_context_destroy(c30e_cctv_capture **handle);

/* Only ELIGIBLE may begin. The selected attempt is consumed on every outcome. */
c30e_cctv_capture_status c30e_cctv_capture_begin(c30e_cctv_capture *ctx);

/*
 * The only production event constructor: emits an allowlisted TASK state with
 * adapter-owned request/forward/task identity. It accepts no raw payload,
 * recorder slot, external request ID, label, address, or model data.
 */
c30e_cctv_capture_status c30e_cctv_capture_emit_task_state(
    c30e_cctv_capture *ctx, c30e_task_state task_state);

/* `rows` is the actual row count at a forward boundary. Only two eligible
 * forwards are admitted; an unsupported forward closes the window first.
 * Once the detailed window is closed (profile limit, unsupported forward,
 * observation failure or cancellation), no further forward is admitted; the
 * recorded closure disposition remains authoritative.
 * E2.3c1-A-R4 R3-F01: typed admission additionally requires an intact
 * lifecycle terminal reservation — no request terminal (COMPLETED/CANCELLED)
 * may have been emitted earlier, and earlier nonterminal records must not
 * exceed the two reserved nonterminal slots. Such sequences are refused
 * explicitly (UNSUPPORTED) and keep the context in legacy lifecycle-only
 * mode; after a genuine request terminal no further forward is admitted. */
c30e_cctv_capture_status c30e_cctv_capture_forward_begin(
    c30e_cctv_capture *ctx, uint32_t rows, c30e_phase phase,
    c30e_cctv_capture_handle *out);
c30e_cctv_capture_status c30e_cctv_capture_envelope_begin(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    c30e_cctv_capture_kind kind, uint32_t layer,
    c30e_cctv_capture_handle *out);
/* Completion is strictly last-in-first-out: the handle must be the innermost
 * open envelope. Cancellation may target any open envelope; its open
 * descendants are closed as cancelled together with it, so an abandoned
 * subtree never strands an open record or fabricates a completion. */
c30e_cctv_capture_status c30e_cctv_capture_envelope_end(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle);
c30e_cctv_capture_status c30e_cctv_capture_envelope_abort(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle);

/*
 * Finalize or abandon with bounded, checked cleanup. Success means a
 * self-contained bundle with a successful FINAL recorder snapshot exists;
 * its quality may still be degraded. `out_evidence` is required. Failed
 * shutdown never returns a bundle claiming FINAL evidence.
 */
c30e_cctv_capture_status c30e_cctv_capture_finalize(
    c30e_cctv_capture *ctx, c30e_cctv_evidence **out_evidence);
c30e_cctv_capture_status c30e_cctv_capture_abandon(
    c30e_cctv_capture *ctx, c30e_cctv_evidence **out_evidence);

void c30e_cctv_capture_evidence_release(c30e_cctv_evidence *evidence);

c30e_cctv_capture_status c30e_cctv_capture_get_status(
    const c30e_cctv_capture *ctx);
uint32_t c30e_cctv_capture_get_cleanup_error_mask(
    const c30e_cctv_capture *ctx);
c30e_cctv_capture_state c30e_cctv_capture_get_state(
    const c30e_cctv_capture *ctx);
const c30e_cctv_capture_identity *c30e_cctv_capture_get_identity(
    const c30e_cctv_capture *ctx);
/*
 * E2.3c1-A-R2 R1-F02: read-only, typed access to an admitted forward's
 * adapter-owned identity. `forward_index` counts admitted forwards from
 * zero; only an already admitted forward's identity is readable. The getter
 * copies one bounded uint32 value from the adapter's bounded scope metadata;
 * it never exposes mutable context or recorder storage, and it never
 * exposes an identity before the corresponding forward is admitted.
 */
c30e_cctv_capture_status c30e_cctv_capture_get_forward_identity(
    const c30e_cctv_capture *ctx, uint32_t forward_index,
    uint32_t *out_forward_id);
int c30e_cctv_capture_is_compile_enabled(void);
int c30e_cctv_capture_is_runtime_enabled(void);
uint64_t c30e_cctv_capture_usable_ring_capacity(uint32_t ring_capacity);

#ifdef C30E_CCTV_CAPTURE_TEST
enum {
    C30E_CCTV_CAPTURE_TEST_FAIL_INIT       = 1u << 0,
    C30E_CCTV_CAPTURE_TEST_FAIL_REGISTER   = 1u << 1,
    C30E_CCTV_CAPTURE_TEST_FAIL_BIND       = 1u << 2,
    C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT    = 1u << 3,
    C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE     = 1u << 4,
    C30E_CCTV_CAPTURE_TEST_FAIL_DISCARD    = 1u << 5,
    C30E_CCTV_CAPTURE_TEST_FAIL_UNBIND     = 1u << 6,
    C30E_CCTV_CAPTURE_TEST_FAIL_SHUTDOWN   = 1u << 7,
    C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT     = 1u << 8
};
/* Isolated qualification measurement boundaries (last-value markers, written
 * only in test builds; they never influence adapter behavior):
 *  - BEGIN_ENTER / BEGIN_DONE: capture begin entry and successful return
 *    (recorder initialization included). Reported for context; the
 *    constructor/emission boundary is measured caller-side so that no
 *    per-event marker inflates it.
 *  - COLLECT_START / COLLECT_END: the single terminal recorder collection
 *    and drain into the evidence sink (terminal-drain boundary).
 *  - CLEANUP_START: after terminal collection; bounded retire/discard/
 *    unbind/shutdown, final snapshot and evidence assembly follow.
 *  - FINALIZE_ENTER / FINAL_DONE: whole finalize call boundaries.
 * LAST_EMIT is reserved and intentionally not written per event. */
enum {
    C30E_CAPTURE_PHASE_BEGIN_ENTER = 0,
    C30E_CAPTURE_PHASE_BEGIN_DONE,
    C30E_CAPTURE_PHASE_LAST_EMIT,
    C30E_CAPTURE_PHASE_COLLECT_START,
    C30E_CAPTURE_PHASE_COLLECT_END,
    C30E_CAPTURE_PHASE_CLEANUP_START,
    C30E_CAPTURE_PHASE_FINALIZE_ENTER,
    C30E_CAPTURE_PHASE_FINAL_DONE,
    C30E_CAPTURE_PHASE_COUNT
};
void c30e_cctv_capture_test_fail_operations(uint32_t mask);
uint32_t c30e_cctv_capture_test_pending_fail_operations(void);
void c30e_cctv_capture_test_fail_allocation(unsigned allocation_index);
void c30e_cctv_capture_test_force_identity_cursor(uint64_t value);
/* Test-only: force the run-local identity cursor of an existing context.
 * Used to exercise identity exhaustion during nested constructor execution;
 * it never influences admission or emission logic. */
void c30e_cctv_capture_test_force_context_identity_cursor(
    c30e_cctv_capture *ctx, uint64_t value);
void c30e_cctv_capture_test_fail_clock(int enabled);
/* When enabled, observation clock reads return the supplied nanosecond value
 * instead of CLOCK_MONOTONIC. Used only to exercise invalid elapsed-duration
 * arithmetic (for example a value earlier than an envelope's start). */
void c30e_cctv_capture_test_force_clock_ns(uint64_t forced_ns, int enabled);
/*
 * E2.3c1-A-R2 R1-F03 test-only reserved-capacity stand-in: emits one
 * fixture-only unlabelled TASK record under the request identity so the
 * qualification plans can prove the reserved terminal capacity fits the
 * planned allocation. Build-gated; never a production raw-event interface;
 * it does not consume the typed lifecycle reservation and is not a C30d
 * observation. Available only when the capture adapter is compile-enabled.
 */
#if C30E_CCTV_COMPILE_ENABLED
c30e_cctv_capture_status c30e_cctv_capture_test_emit_reserved_stand_in(
    c30e_cctv_capture *ctx);
#endif
/* Most recent marker value for one qualification phase index. */
uint64_t c30e_cctv_capture_test_phase_ns(int phase_index);
uint64_t c30e_cctv_capture_test_adapter_allocation_count(void);
void c30e_cctv_capture_test_reset(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_CAPTURE_H */
