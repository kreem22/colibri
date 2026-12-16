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

/*
 * E2.3c1-M0: additive synchronous GPU command observation sub-scope
 * (contract §0/§2.2). Every GPU constructor requires explicit opt-in
 * profile admission (c30e_cctv_capture_gpu_profile_admit). A context
 * that never admits keeps the accepted CPU-only behaviour unchanged;
 * the accepted CPU API, statuses, lifecycle guarantees and evidence
 * semantics are not altered by this extension. GPU scope closure is
 * represented in bounded external metadata only (c30e_cctv_gpu_scope);
 * no closure event is invented and no existing event family is
 * overloaded. Command facts use CCTV-native enum domains; callers
 * translate backend-private (E1) enums through an explicit translation
 * table and never assume numeric equality across the two ABIs.
 */

/* Allowlisted GPU command kinds. */
enum {
    C30E_GPU_COMMAND_GEMV  = 1u,
    C30E_GPU_COMMAND_GEMM  = 2u,
    C30E_GPU_COMMAND_MULTI = 3u
};

/* Typed command-fact domains (CCTV-native). */
enum {
    C30E_GPU_SUBMISSION_UNKNOWN       = 0u,
    C30E_GPU_SUBMISSION_NOT_SUBMITTED = 1u,
    C30E_GPU_SUBMISSION_SUBMITTED     = 2u
};
enum {
    C30E_GPU_TERMINAL_UNKNOWN   = 0u,
    C30E_GPU_TERMINAL_COMPLETED = 1u,
    C30E_GPU_TERMINAL_ERROR     = 2u,
    C30E_GPU_TERMINAL_OTHER     = 3u
};
enum {
    C30E_GPU_PUBLICATION_UNKNOWN       = 0u,
    C30E_GPU_PUBLICATION_PUBLISHED     = 1u,
    C30E_GPU_PUBLICATION_NOT_PUBLISHED = 2u
};
enum {
    C30E_GPU_DISPOSITION_CONSUMED  = 1u,
    C30E_GPU_DISPOSITION_DISCARDED = 2u
};

/* Per-forward admission closure (metadata only).
 * E2.3c1-M0R2 (obligation 2): admission closure is explicit and
 * distinguishable — CAP (the mathematical admission bound was reached),
 * FORWARD_CLOSED (the owning forward ended, was cancelled, or was
 * abandoned) and OBSERVATION_FAILURE (a loss or identity exhaustion took
 * the forward's observation capability). The first authoritative reason
 * wins: a closure state is never overwritten by a later one. */
enum {
    C30E_GPU_ADMISSION_OPEN           = 0u,
    C30E_GPU_ADMISSION_CAP            = 1u,
    C30E_GPU_ADMISSION_FORWARD_CLOSED = 2u,
    C30E_GPU_ADMISSION_OBSERVATION_FAILURE = 3u
};

/* Per-forward settlement closure (metadata only; no closure events).
 * E2.3c1-M0R (M0-F04): closure is authoritative and separate from
 * admission closure. OBSERVATION_FAILURE is sticky (never recomputed
 * over). INCOMPLETE marks any unresolved or incompletely observed command.
 * OPEN means the settlement scope is still live (admission open or
 * legitimate pending settlements). MIXED (additive in M0R) means the
 * forward fully reconciled with at least one command-level disposition
 * explicitly unavailable (mixed reconciliation). COMPLETE requires closed
 * admission and every command accounted for with a complete observation;
 * an incomplete, mixed or unresolved observation is never COMPLETE.
 * E2.3c1-M0R2 (obligation 2): NO_COMMANDS (additive) explicitly records
 * an empty forward with closed admission — no observed commands, without
 * claiming observation completeness and without fabricating events. A
 * finalized GPU scope never remains OPEN: forward end/cancellation/
 * abandonment closes admission, and COMPLETE asserts full reconciliation
 * only within the explicitly declared per-forward observation scope (the
 * commands admitted for that forward), never whole-request or
 * whole-profile completeness. */
enum {
    C30E_GPU_CLOSURE_OPEN                = 0u,
    C30E_GPU_CLOSURE_COMPLETE            = 1u,
    C30E_GPU_CLOSURE_INCOMPLETE          = 2u,
    C30E_GPU_CLOSURE_OBSERVATION_FAILURE = 3u,
    C30E_GPU_CLOSURE_MIXED               = 4u,
    C30E_GPU_CLOSURE_NO_COMMANDS         = 5u
};

#define C30E_GPU_CAP_MAX   16u
#define C30E_GPU_EVENTS_MAX 160u  /* 2 forwards x 16 commands x 5 events */

typedef struct {
    uint8_t kind;               /* C30E_GPU_COMMAND_* (allowlisted) */
    uint8_t submission;         /* C30E_GPU_SUBMISSION_* */
    uint8_t observed_terminal;  /* C30E_GPU_TERMINAL_* (drives terminal facts) */
    uint8_t effective_terminal; /* C30E_GPU_TERMINAL_* (folded outcome) */
    uint8_t publication;        /* C30E_GPU_PUBLICATION_* */
    uint8_t refusal;            /* c30e_gpu_refusal domain (0..7) */
    /* E2.3c1-M0R (M0-F01): the effective-error injection domain is
     * fixture-only. The production constructor rejects every injected
     * fact; the bounded test-only entry
     * c30e_cctv_capture_test_gpu_command_result_injected is the sole
     * permitted carrier. It requires observed COMPLETED + effective ERROR
     * and preserves the actual observed terminal in the footage; the
     * injected outcome is distinguished in the sub-scope metadata
     * (commands_injected), never as a fabricated observed error. */
    uint8_t injected;           /* 1 = fixture-only injection (test entry only) */
    uint8_t encoded;            /* 1 = an actual ENCODE boundary completed */
    uint8_t reserved[3];
    uint32_t layer;             /* 0..39, cross-checked against the parent envelope */
    uint32_t dispatch_count;    /* 1..512 */
    uint32_t grid_x, grid_y, grid_z;
    uint32_t threadgroup_x, threadgroup_y, threadgroup_z;
    uint64_t covered_units;
    /* Observed host-stage timestamps in the checked adapter clock domain
     * (or explicitly qualified backend deltas — contract §0.5). Zero means
     * explicitly unavailable, never a zero duration. */
    uint64_t host_encode_ns, host_commit_ns, host_completed_ns;
} c30e_cctv_gpu_command_facts;

/* E2.3c1-M0R2 (obligation 4): bounded typed settlement-token
 * representation. Carries the FULL adapter-owned capture/request identity
 * (the run capture id and request id assigned at begin) plus the run-local
 * command identity. Settlement compares the complete identity exactly;
 * there is no hashed compression and therefore no hash-induced aliasing
 * beyond the assigned UUID identities themselves — no mathematical
 * collision-freedom claim is made for generated UUIDs; the requirement is
 * exact matching of distinct assigned identities. Bounded fixed size; no
 * raw pointers, no global state, no new synchronization; the accepted CPU
 * handle ABI is untouched. A real token always carries a nonzero
 * run-local command identity; the all-zero token is invalid. */
typedef struct {
    uint8_t capture_id[C30E_CCTV_RUN_ID_BYTES];
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t command_id;    /* run-local command identity, nonzero */
    uint8_t reserved[4];
} c30e_cctv_gpu_token;

typedef struct {
    uint32_t version;                     /* 2 (M0R: commands_injected added) */
    uint8_t admitted;                     /* explicit opt-in performed */
    uint8_t observation_failure;          /* GPU-side emission loss occurred */
    uint8_t cap_per_forward;              /* 1..16 when admitted */
    uint8_t reserved0;
    uint32_t device_id;                   /* profile-bound logical identity, nonzero */
    uint32_t queue_id;                    /* profile-bound logical identity, nonzero */
    uint16_t forwards_admitted;           /* 0..2 */
    uint8_t admission_closed[2];          /* C30E_GPU_ADMISSION_* per forward */
    uint8_t closure[2];                   /* C30E_GPU_CLOSURE_* per forward */
    uint32_t commands_admitted[2];
    uint32_t gpu_events_emitted;          /* <= C30E_GPU_EVENTS_MAX */
    uint32_t commands_settled;
    uint32_t commands_closed_unpublished;
    uint32_t commands_unresolved;
    uint32_t commands_mixed;
    uint32_t commands_incomplete;
    uint32_t settlement_refusals;
    uint32_t admission_refusals;
    uint32_t timing_partial;
    /* E2.3c1-M0R (M0-F01): formerly reserved1. Counts commands recorded
     * through the fixture-only effective-error injection entry; the
     * footage always preserves the actual observed terminal. */
    uint32_t commands_injected;
} c30e_cctv_gpu_scope;

/* Explicit GPU profile admission: once per active context, after begin()
 * and before the first GPU command. cap_per_forward is the mathematical
 * admission bound (1..C30E_GPU_CAP_MAX), independent of workload
 * multiplicity. device_id/queue_id are run-local logical identities
 * (nonzero) bound by the installation profile; they never expose hardware
 * UUIDs or addresses. A refusal makes no recorder call and fabricates no
 * loss. Contexts that never admit keep the accepted CPU-only behaviour.
 *
 * E2.3c1-M0R (M0-F05): admission additionally verifies the ACTUAL ring,
 * sink and resource configuration against the authorized 805 + 160 =
 * 965-event allocation before any GPU admission or emission: the approved
 * 1,024-physical / 1,023-usable ring (965 planned, 58 unallocated,
 * dedicated terminal reservations preserved), a sink able to drain the
 * full planned allocation (>= 965), the planned event bytes within the
 * recorder's authorized budget and the preserved 64 MiB aggregate
 * ceiling. An incompatible configuration is refused explicitly with no
 * GPU admission state and no emission; the accepted CPU-only behaviour
 * and CPU fault-injection fixtures are unchanged. */
c30e_cctv_capture_status c30e_cctv_capture_gpu_profile_admit(
    c30e_cctv_capture *ctx, uint32_t cap_per_forward,
    uint32_t device_id, uint32_t queue_id);

/* Record the backend-observed chain of one synchronous command
 * (ENCODE? -> COMMIT -> COMPLETED|ERROR? -> PUBLISHED?) or a single
 * REFUSED record under an open parent envelope. All facts are validated
 * against the complete command-fact matrix (submission, encoding,
 * observed/effective terminal, publication, refusal, injection, geometry,
 * dispatch multiplicity and timestamp consistency) before emission; at
 * most four events are emitted (the fifth, the settlement, comes from
 * c30e_cctv_capture_gpu_command_disposition /
 * c30e_cctv_capture_gpu_command_settle_slice). Terminal facts are driven
 * by the actual OBSERVED terminal; a contradictory observed/effective
 * pair is refused, and an unknown terminal never becomes an observed
 * error or a successful completion (explicit incomplete metadata
 * instead). E2.3c1-M0R2 (obligation 3): every fixture-only outcome
 * marker is rejected through this production entry point, including the
 * C30E_GPU_REFUSAL_TEST_INJECTED refusal reason; any unknown outcome
 * dimension required for complete observation stays explicitly
 * incomplete even when another terminal dimension is known.
 * E2.3c1-M0R2 (obligation 1): for a submitted command the expected work
 * units are bound to the individual output slices from the actual
 * synchronous command geometry — the covered units must divide exactly by
 * the dispatch multiplicity (supported uniform output geometry), and the
 * exact per-slice units are derived at this boundary. *out_token receives
 * the adapter-owned bounded typed settlement token carrying the FULL
 * capture/request identity plus the command identity (obligation 4);
 * settlement compares the complete identity exactly. The token names a
 * settlement obligation only for a published command; disposition refuses
 * every other token state. Cap closure refuses new commands but never
 * blocks settlement of already-admitted commands. */
c30e_cctv_capture_status c30e_cctv_capture_gpu_command_result(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    const c30e_cctv_gpu_command_facts *facts,
    c30e_cctv_gpu_token *out_token);

/* Record the caller-observed settlement of one admitted command at the
 * actual consumption/discard boundary. E2.3c1-M0R3: aggregate settlement
 * is ATOMIC, COMPLETE and unambiguous for a single-output command — the
 * quantity must equal the complete published total exactly, in one
 * disposition. Partial, excessive and repeated quantities are refused
 * before any settlement state is modified (only the refusal counter
 * changes), so a rejected operation emits nothing, leaves the accounting
 * intact, and a subsequent legitimate complete settlement succeeds.
 * MULTI commands settle through exact slice identities (including the
 * multiplicity-one case), so aggregate and identified settlement can
 * never be mixed; command-level settlement requires exact conservation
 * (the reconciled total must equal the published total exactly, never
 * merely reach or exceed it). The token is the complete-identity typed
 * representation compared exactly at settlement. */
c30e_cctv_capture_status c30e_cctv_capture_gpu_command_disposition(
    c30e_cctv_capture *ctx, const c30e_cctv_gpu_token *token,
    uint64_t resolved_units, uint8_t disposition);

/* E2.3c1-M0R (M0-F02), completed by E2.3c1-M0R2 (obligation 1) and
 * E2.3c1-M0R3: exact slice-identity settlement of one published MULTI
 * command — including the multiplicity-one case. Each published output
 * slice is identified by its 1-based dispatch ordinal
 * (1..dispatch_count of the command facts) and carries exactly the
 * per-slice units derived from the command's uniform output geometry at
 * the publication boundary; a slice settles AT MOST ONCE with exactly
 * those units, which distinguishes a repeated settlement of one slice
 * (refused) from the settlement of a different slice (accepted), and an
 * incorrect per-slice quantity is refused WITHOUT modifying the slice
 * bitmap or the reconciliation counters. Legitimate incremental
 * reconciliation across distinct identified slices is preserved, and
 * mixed dispositions never terminate reconciliation early; the
 * command-level CONSUMED/DISCARDED fact follows only from exact
 * conservation (the reconciled total must equal the published total
 * exactly, never merely reach or exceed it) with a homogeneous
 * reconciliation, and an incomplete, mixed or unresolved command-level
 * disposition remains explicitly unavailable. Single-output commands
 * settle through the atomic complete aggregate interface instead, so
 * aggregate and identified settlement can never be mixed. Refusals
 * (unknown/stale/settled token, domain misuse, duplicate slice, incorrect
 * quantity) emit nothing, change no other command's disposition and are
 * counted where they are settlement obligations. */
c30e_cctv_capture_status c30e_cctv_capture_gpu_command_settle_slice(
    c30e_cctv_capture *ctx, const c30e_cctv_gpu_token *token,
    uint32_t slice_id, uint64_t resolved_units, uint8_t disposition);

/* Read-only bounded copy of the GPU sub-scope metadata. Available in any
 * non-disabled state until context destroy; never exposes mutable context
 * or recorder storage. */
c30e_cctv_capture_status c30e_cctv_capture_get_gpu_scope(
    const c30e_cctv_capture *ctx, c30e_cctv_gpu_scope *out);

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
/*
 * E2.3c1-M0R M0-F01 test-only carrier of the fixture-only effective-error
 * injection domain (contract §0.2 / §0R): the sole permitted entry for
 * facts with injected == 1. It requires the exact injected combination
 * (submission SUBMITTED, observed COMPLETED, effective ERROR, injection
 * flag set, publication not PUBLISHED) and validates every other fact
 * through the complete command-fact matrix. The footage preserves the
 * actual observed terminal (an injected effective error is never emitted
 * as an observed ERROR); the injected outcome is distinguished only in
 * the bounded sub-scope metadata (commands_injected). The production
 * constructor rejects every injected fact. Build-gated; never a
 * production interface.
 */
c30e_cctv_capture_status c30e_cctv_capture_test_gpu_command_result_injected(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    const c30e_cctv_gpu_command_facts *facts,
    c30e_cctv_gpu_token *out_token);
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
