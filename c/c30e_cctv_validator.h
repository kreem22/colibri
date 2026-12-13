#ifndef C30E_CCTV_VALIDATOR_H
#define C30E_CCTV_VALIDATOR_H

/*
 * C30e E2.2d - independent OFFLINE relationship graph and temporal validator.
 *
 * Separate consumer of copied evidence. No recorder calls, no live inspection,
 * no authentication, no production integration. The accepted recorder
 * (c/c30e_cctv_observer.[ch], source e817e3c5...) is reused only for its data
 * types and constants; it is not modified by this file.
 *
 * Scope added in this increment (E2.2d):
 *   - versioned clock scope, supported domains, validity declaration and
 *     availability checks on the accepted record boundary;
 *   - reservation-time vs operation-time separation (the recorder stamps
 *     header.timestamp_ns from CLOCK_MONOTONIC at reservation, not at the
 *     instant of the underlying operation);
 *   - host-monotonic CPU/GPU interval validation with checked arithmetic and
 *     explicit incomparable / uncertain / unavailable classes;
 *   - GPU timing availability, clock-error qualification and TASK/GPU
 *     lifecycle state constraints without numeric-enum linearization;
 *   - no GPU/host conversion, calibration, critical path or conservation.
 *
 * Prior scope (E2.2c, retained):
 *   - bounded, immutable evidence input;
 *   - manifest / schema / family-aware structural validation;
 *   - safe handling of truncated, unaligned and non-aliased records;
 *   - run-scoped event identity indexing (run_id, producer_id, sequence);
 *   - duplicate and field-wise conflicting-payload detection across families;
 *   - per-producer sequence and declared publication-order validation;
 *   - independent expected-event comparison (missing / unexpected / conflicts);
 *   - sequence-gap, evidence-based wrap and drop-epoch uncertainty reporting;
 *   - explicit accounting-snapshot availability, provenance and run binding;
 *   - independently indexed parent/child containment and execution-dependency
 *     DAG validation with explicit evidence grades and coverage.
 *
 * Explicitly NOT in this increment (remain UNQUALIFIED):
 *   - conservation-equation / completeness accounting (E2.2e);
 *   - critical-path / recoverable-time eligibility (still UNKNOWN).
 * A profile that requires one of those dimensions can never be reported
 * COMPLETE_FOR_PROFILE: a DIMENSION_NOT_IMPLEMENTED finding is emitted.
 * report->unqualified_dimensions preserves that limitation on every result,
 * dimensions_evaluated distinguishes completed checks from evidence
 * qualification, and report->implemented_dimensions_valid is false when any
 * implemented dimension remains unqualified. Because conservation
 * and the remaining semantic coverage are unevaluated in E2.2c, overall trace
 * completeness is never positively established here, even when every
 * implemented check passes: TRACE_COMPLETION_UNQUALIFIED is emitted instead.
 * Execution and qualification are preserved independently in
 * dimensions_evaluated / implemented_dimensions_valid;
 * dimensions_interrupted records checks cut short by a bounded-probe or
 * resource limit.
 *
 * Architectural invariants:
 *   - INDETERMINATE is the zero/default classification; completeness is only
 *     ever established positively from evidence, never inherited from init or
 *     from a caller disabling mandatory requirements.
 *   - Unknown is never silently reported as zero.
 *   - API execution status is separate from evidence classification.
 *   - event identity is (run_id, producer_id, producer_sequence); logical task
 *     identity is (run_id, task_id) for nonzero task IDs. Request and forward
 *     identifiers remain contextual attributes, not identity components.
 *   - only structurally validated direct C30E_EV_TASK evidence establishes
 *     authoritative task nodes; inferred/unavailable records remain candidates
 *     and zero task IDs are absence, never graph nodes.
 *   - containment and execution dependency are separate relationship graphs.
 *     Unavailable evidence is never inserted as an authoritative causal edge.
 *   - recorder capacity (ring/storage) constrains simultaneous storage, NOT
 *     the cumulative number of events collected across a run. Cumulative
 *     evidence is bounded only by the validator limits below. In the accepted
 *     recorder manifest, aggregate buffer_capacity_events is
 *     registry_slots * ring_capacity; ring_capacity is per-ring and bounded,
 *     while the aggregate is not. byte_budget is a configurable allocation
 *     budget, not a universal hard byte maximum.
 *   - all variable-size inputs carry explicit versions and lengths; sizes are
 *     checked before use; bounded open-addressing probes with a fixed work
 *     budget give deterministic worst-case behavior under collisions.
 *
 * CALLER OBLIGATIONS FOR EVENT BUFFERS
 * ------------------------------------
 * Each c30e_v_event_view.bytes must reference `length` readable bytes owned by
 * the caller and stable for the whole call. The validator uses aligned local
 * copies via bounded memcpy, so an unaligned pointer is handled safely (and
 * reported as UNALIGNED_RECORD) rather than dereferenced as a typed pointer.
 * Buffers must not alias each other, the profile/provenance/stats/manifest
 * structures, or report->findings. The caller must not mutate any input during
 * validation. Provenance and expectation assertions are caller declarations
 * with an explicit run/source scope; the offline validator does not
 * independently authenticate them and never presents them as such.
 */

#include <stdint.h>
#include <stddef.h>

#include "c30e_cctv_observer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Versions and bounds ---- */
#define C30E_V_CONTRACT_VERSION   7u
#define C30E_V_PROFILE_VERSION    6u
#define C30E_V_PROVENANCE_VERSION 6u

#define C30E_V_MAX_EVENTS             65536u
#define C30E_V_MAX_EXPECTED           65536u
#define C30E_V_MAX_TASK_NODES         65536u
#define C30E_V_MAX_RELATIONSHIP_LINKS 65536u
#define C30E_V_MAX_RELATIONSHIPS      65536u
#define C30E_V_MAX_FINDINGS_RETAINED  8192u
#define C30E_V_MAX_SCRATCH_BYTES      (64ULL * 1024ULL * 1024ULL)
#define C30E_V_MAX_TEXT_BYTES         256u
/* Fixed probe budget: bounds every linear-probing search regardless of the
 * table load factor or adversarial collision patterns. */
#define C30E_V_MAX_PROBE              64u

/* ---- Validation dimensions ---- */
#define C30E_V_DIM_IDENTITY     (1u << 0)
#define C30E_V_DIM_SEQUENCE     (1u << 1)
#define C30E_V_DIM_LOSS         (1u << 2)
#define C30E_V_DIM_RELATIONSHIP (1u << 3) /* implemented in E2.2c */
#define C30E_V_DIM_CLOCK        (1u << 4) /* implemented in E2.2d */
#define C30E_V_DIM_CONSERVATION (1u << 5) /* implemented in E2.2e M3: conservation qualification wired to the M1/M2 pass results */

#define C30E_V_ALL_DEFINED_DIMENSIONS \
    (C30E_V_DIM_IDENTITY | C30E_V_DIM_SEQUENCE | C30E_V_DIM_LOSS | \
     C30E_V_DIM_RELATIONSHIP | C30E_V_DIM_CLOCK | C30E_V_DIM_CONSERVATION)
#define C30E_V_IMPLEMENTED_DIMENSIONS \
    (C30E_V_DIM_IDENTITY | C30E_V_DIM_SEQUENCE | C30E_V_DIM_LOSS | \
     C30E_V_DIM_RELATIONSHIP | C30E_V_DIM_CLOCK | C30E_V_DIM_CONSERVATION)
/* Nothing unimplemented: every defined dimension now has an evaluation path.
 * Fail-closed is preserved by v_unqualified_mask(), which still reports the
 * CONSERVATION bit whenever conservation is applicable but not qualified. */
#define C30E_V_UNIMPLEMENTED_DIMENSIONS \
    (C30E_V_ALL_DEFINED_DIMENSIONS & ~C30E_V_IMPLEMENTED_DIMENSIONS)

/* ---- Wrap policy for the declared analysis profile ----
 * The policy states the requirement. Whether wrapping actually occurred is a
 * separate question established only by evidence (a properly bound, trusted
 * aggregate accepted count within the 32-bit range, or an explicitly scoped
 * nonwrapping assertion in valid provenance). */
#define C30E_V_WRAP_UNKNOWN           0u
#define C30E_V_WRAP_NONWRAPPING_SCOPE 1u

/* ---- Versioned temporal policy enums (E2.2d) ----
 * A clock-domain byte or a run ID is never sufficient to establish a shared
 * clock origin. Reservation scope requires BOTH a profile mode and a run-bound
 * provenance assertion. Payload timing rules are record-local checks only;
 * enabling a rule is their explicit interpretation contract, not task or
 * cross-record ordering. No value invents validity_flags semantics. */
#define C30E_V_CLOCK_SCOPE_NONE      0u /* no cross-record comparison licensed */
#define C30E_V_CLOCK_SCOPE_PRODUCER  1u /* compare only within one producer_id */
#define C30E_V_CLOCK_SCOPE_RUN       2u /* compare across producers of the run */

#define C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC (1u << 0)
#define C30E_V_CLOCK_DOMAIN_UNAVAILABLE    (1u << 1)
#define C30E_V_CLOCK_DOMAIN_ALL            0x3u

#define C30E_V_VALIDITY_BASELINE     0u /* whole byte must equal recorder's 1 */
#define C30E_V_VALIDITY_UNSPECIFIED  1u /* any byte accepted, but UNCERTAIN */

/* OPTIONAL changes absent-field severity only; inferred evidence still
 * unqualifies authoritative timing. */
#define C30E_V_GPU_TIMING_OPTIONAL   0u
#define C30E_V_GPU_TIMING_REQUIRED   1u /* missing applicable fields unqualify CLOCK */

#define C30E_V_CLOCK_ERROR_OPTIONAL  0u
/* Under REQUIRED, the GPU payload's clock_error_ns is interpreted as one
 * aggregate bound on the absolute difference of a compared timestamp pair.
 * It is not a per-endpoint uncertainty to be doubled; provenance must qualify
 * the measure before either ordered or reversed pairs can qualify. */
#define C30E_V_CLOCK_ERROR_REQUIRED  1u

/* TASK lifecycle rules. GPU_COMPLETE_DISCARD_EXCL is retained as a profile
 * value but is coverage-only: TASK records do not bind outcomes to commands. */
#define C30E_V_LIFE_RULE_BEGIN_BEFORE_END        (1u << 0)
#define C30E_V_LIFE_RULE_END_BEFORE_COMPLETED    (1u << 1)
#define C30E_V_LIFE_RULE_BEGIN_BEFORE_TERMINAL   (1u << 2)
#define C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL   (1u << 3)
#define C30E_V_LIFE_RULE_GPU_COMPLETE_DISCARD_EXCL (1u << 4)

/* GPU / CPU timing rules. Publication, consumption, discard, error and
 * refusal have no timestamp fields and are handled as state facts only.
 * GPU lifecycle aggregation is command-scoped within the validated run:
 * device_id and command_id must be nonzero, and queue/encoder/dispatch plus
 * task/context identity must remain consistent across the command. */
#define C30E_V_GPU_RULE_CPU_SCHEDULE_INTERVAL (1u << 0)
#define C30E_V_GPU_RULE_HOST_STAGE_ORDER      (1u << 1)
#define C30E_V_GPU_RULE_EXEC_INTERVAL         (1u << 2)
#define C30E_V_GPU_RULE_COMPLETED_PUBLISHED   (1u << 3)
#define C30E_V_GPU_RULE_PUBLISHED_CONSUMED    (1u << 4)
#define C30E_V_GPU_RULE_TERMINAL_EXCL         (1u << 5)

/* Per-record timing field availability, indexed exactly like input.events.
 * A set bit asserts that the named payload field is populated; zero is still
 * a valid timestamp when its bit is set. A NULL map declares no timing fields
 * available, and gpu_time_valid does not establish host-stage availability. */
#define C30E_V_TIME_CPU_SCHEDULED_IN  (1u << 0)
#define C30E_V_TIME_CPU_SCHEDULED_OUT (1u << 1)
#define C30E_V_TIME_GPU_HOST_ENCODE   (1u << 2)
#define C30E_V_TIME_GPU_HOST_COMMIT   (1u << 3)
#define C30E_V_TIME_GPU_HOST_SCHEDULED (1u << 4)
#define C30E_V_TIME_GPU_HOST_COMPLETED (1u << 5)
#define C30E_V_TIME_GPU_HOST_CONSUMED (1u << 6)
#define C30E_V_TIME_GPU_START         (1u << 7)
#define C30E_V_TIME_GPU_END           (1u << 8)
#define C30E_V_TIME_ALL               ((1u << 9) - 1u)

/* Internal temporal evidence classes (also carried in finding.detail). */
#define C30E_V_TS_COMPARABLE   0u
#define C30E_V_TS_MALFORMED    1u
#define C30E_V_TS_UNAVAILABLE  2u
#define C30E_V_TS_INCOMPARABLE 3u
#define C30E_V_TS_UNCERTAIN    4u

/* ---- Versioned accounting policy enums (E2.2e) ----
 * Interpretation contracts only. NONE is a conservative "do not assert"; it
 * never establishes conservation. Mandatory completeness safeguards are not
 * disabled by any of these values. */
#define C30E_V_ACCOUNTING_NONE     0u
#define C30E_V_ACCOUNTING_OPTIONAL 1u
#define C30E_V_ACCOUNTING_REQUIRED 2u

/* Footage scope relative to the accounting snapshot. Only COMPLETE_CUMULATIVE
 * licences comparing stats.collected with supplied footage; recorder capacity
 * limits simultaneous storage, not cumulative footage. */
#define C30E_V_FOOTAGE_SCOPE_UNKNOWN             0u
#define C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE 1u
#define C30E_V_FOOTAGE_SCOPE_DECLARED_SUBSET     2u

/* The full-width drop epoch equation is NOT imposed by default. CONSISTENCY
 * checks it only when the recorder's documented epoch coverage is asserted in
 * well-formed, run-bound provenance under an authoritative snapshot. */
#define C30E_V_DROP_EPOCH_NONE       0u
#define C30E_V_DROP_EPOCH_CONSISTENCY 1u

/* ---- Analysis eligibility (critical path / recoverable time) ---- */
#define C30E_V_ELIG_UNKNOWN 0u
#define C30E_V_ELIG_NO      1u
#define C30E_V_ELIG_YES     2u

/* ---- API execution status (NOT an evidence verdict) ---- */
typedef enum {
    C30E_V_OK = 0,
    C30E_V_BAD_ARGUMENT = 1,
    C30E_V_LIMIT = 2,
    C30E_V_UNSUPPORTED = 3,
    C30E_V_INTERNAL = 4
} c30e_v_status;

/* ---- Evidence classification. INDETERMINATE is deliberately zero. ---- */
typedef enum {
    C30E_V_INDETERMINATE = 0,
    C30E_V_DESCRIPTIVE_INCOMPLETE = 1,
    C30E_V_COMPLETE_FOR_PROFILE = 2,
    C30E_V_INVALID = 3
} c30e_v_classification;

typedef enum {
    C30E_V_SNAPSHOT_NONE = 0,
    C30E_V_SNAPSHOT_FINAL = 1,
    C30E_V_SNAPSHOT_QUIESCENT = 2,
    C30E_V_SNAPSHOT_LIVE = 3
} c30e_v_snapshot_kind;

typedef enum {
    /* task.parent_task_id == 0 denotes a root under this explicit profile */
    C30E_V_PARENT_ZERO_ROOT = 0,
    /* zero means parent absence is unresolved and cannot qualify containment */
    C30E_V_PARENT_ZERO_UNRESOLVED = 1,
    /* only task IDs listed in c30e_v_input.root_task_ids are roots */
    C30E_V_PARENT_EXTERNAL_ROOTS = 2
} c30e_v_parent_absence_mode;

typedef enum {
    /* Each endpoint must have one context and the relationship must match it */
    C30E_V_CROSS_SCOPE_FORBIDDEN = 0,
    /* The relationship's request/forward tuple must bind to both endpoints */
    C30E_V_CROSS_SCOPE_SAME_CONTEXT = 1,
    /* Cross-context relationships are accepted; producer identity is irrelevant */
    C30E_V_CROSS_SCOPE_PERMITTED = 2
} c30e_v_cross_scope_policy;

typedef enum {
    /* No completeness claim; supplied expectations are still evaluated */
    C30E_V_REL_COVERAGE_UNKNOWN = 0,
    /* Independently declared empty relationship set */
    C30E_V_REL_COVERAGE_EMPTY = 1,
    /* Complete relationship set; unmatched observations are unexpected */
    C30E_V_REL_COVERAGE_COMPLETE = 2,
    /* Partial set; supplied expectations are checked, unseen edges stay unknown */
    C30E_V_REL_COVERAGE_PARTIAL = 3
} c30e_v_relationship_coverage;

typedef enum {
    C30E_V_EDGE_EVIDENCE_OBSERVED = 0,
    C30E_V_EDGE_EVIDENCE_INFERRED = 1,
    C30E_V_EDGE_EVIDENCE_UNAVAILABLE = 2
} c30e_v_edge_evidence;

typedef enum {
    C30E_V_SEV_INFO = 0,
    C30E_V_SEV_WARNING = 1,
    C30E_V_SEV_ERROR = 2 /* decisive: forces INVALID */
} c30e_v_severity;

typedef enum {
    C30E_V_BASIS_OBSERVED = 0,   /* fact read from a supplied record */
    C30E_V_BASIS_ASSERTION = 1,  /* scoped caller/provenance assertion */
    C30E_V_BASIS_INFERENCE = 2   /* validator inference, explicitly uncertain */
} c30e_v_basis;

typedef enum {
    C30E_V_FK_NONE = 0,
    C30E_V_FK_MALFORMED_INPUT,
    C30E_V_FK_TRUNCATED_RECORD,
    C30E_V_FK_UNALIGNED_RECORD,
    C30E_V_FK_EVENT_SIZE_MISMATCH,
    C30E_V_FK_UNSUPPORTED_SCHEMA,
    C30E_V_FK_UNSUPPORTED_FAMILY,
    C30E_V_FK_UNSUPPORTED_SIZE,
    C30E_V_FK_UNSUPPORTED_PROFILE,
    C30E_V_FK_RUN_MISMATCH,
    C30E_V_FK_CAPACITY_EXCEEDED, /* retained for ABI stability; not emitted */
    C30E_V_FK_DUPLICATE_KEY,
    C30E_V_FK_CONFLICTING_PAYLOAD,
    C30E_V_FK_ORDER_VIOLATION,
    C30E_V_FK_ORDER_INDETERMINATE,
    C30E_V_FK_SEQUENCE_GAP,
    C30E_V_FK_AMBIGUOUS_WRAP,
    C30E_V_FK_WRAP_UNESTABLISHED,
    C30E_V_FK_DROP_EPOCH_UNCERTAIN,
    C30E_V_FK_EXPECTED_MISSING,
    C30E_V_FK_EXPECTED_UNEXPECTED,
    C30E_V_FK_EXPECTED_CONFLICT,
    C30E_V_FK_DUPLICATE_EXPECTATION,
    C30E_V_FK_EXPECTED_PROVENANCE_WEAK,
    C30E_V_FK_MISSING_COVERAGE,
    C30E_V_FK_SNAPSHOT_MISSING,
    C30E_V_FK_SNAPSHOT_RUN_MISMATCH,
    C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING,
    C30E_V_FK_SNAPSHOT_KIND_UNSPECIFIED,
    C30E_V_FK_SNAPSHOT_LIVE,
    C30E_V_FK_DECLARED_LOSS,
    C30E_V_FK_DIMENSION_NOT_IMPLEMENTED,
    C30E_V_FK_LIMIT_EXCEEDED,
    /* E2.2e M3: positive evidence result; emitted only when the positive
     * completeness predicate fully opens. It is never a diagnosis of
     * recorder-side corruption. */
    C30E_V_FK_EVIDENCE_COMPLETE,
    C30E_V_FK_INDEPENDENT_CORROBORATION_ABSENT,
    /* E2.2b-R1 regression findings */
    C30E_V_FK_DUPLICATE_WRAP_AMBIGUOUS,
    C30E_V_FK_FAMILY_PAYLOAD_TRUNCATED,
    C30E_V_FK_PROBE_BUDGET_EXHAUSTED,
    C30E_V_FK_LOSS_AGGREGATE_OVERFLOW,
    C30E_V_FK_DROP_EPOCH_EVIDENCE,
    C30E_V_FK_SNAPSHOT_BINDING_MISSING,
    C30E_V_FK_MALFORMED_PROVENANCE,
    C30E_V_FK_UNSUPPORTED_SNAPSHOT_KIND,
    C30E_V_FK_REGISTRATION_EVIDENCE_ABSENT,
    C30E_V_FK_TRACE_COMPLETION_UNQUALIFIED,
    C30E_V_FK_WRAP_DECLARATION_CONFLICT,
    C30E_V_FK_EMPTY_EXPECTATIONS_CONFLICT,
    /* E2.2c relationship findings */
    C30E_V_FK_TASK_EXISTENCE_MISSING,
    C30E_V_FK_TASK_CONTEXT_CONFLICT,
    C30E_V_FK_PARENT_MISSING,
    C30E_V_FK_PARENT_AMBIGUOUS,
    C30E_V_FK_PARENT_CONFLICT,
    C30E_V_FK_PARENT_SELF,
    C30E_V_FK_PARENT_ABSENCE_UNRESOLVED,
    C30E_V_FK_EXTERNAL_ROOT_NOT_DECLARED,
    C30E_V_FK_CONTAINMENT_CYCLE,
    C30E_V_FK_EDGE_ENDPOINT_MISSING,
    C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS,
    C30E_V_FK_EDGE_SELF_LINK,
    C30E_V_FK_EDGE_CONFLICT,
    C30E_V_FK_EDGE_REPEATED,
    C30E_V_FK_EDGE_EVIDENCE_CONFLICT,
    C30E_V_FK_EDGE_CYCLE,
    C30E_V_FK_CROSS_SCOPE_FORBIDDEN,
    C30E_V_FK_PARENT_COVERAGE_MISSING,
    C30E_V_FK_DEPENDENCY_COVERAGE_MISSING,
    C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING,
    C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED,
    C30E_V_FK_RELATIONSHIP_LIMIT,
    C30E_V_FK_TASK_STATE_INVALID,
    C30E_V_FK_TASK_LIFECYCLE_COVERAGE_MISSING,
    C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED,
    C30E_V_FK_ROOT_PARENT_CONFLICT,
    C30E_V_FK_TASK_EXISTENCE_UNRESOLVED,
    C30E_V_FK_TASK_COVERAGE_MISSING,
    C30E_V_FK_TASK_COVERAGE_UNQUALIFIED,
    C30E_V_FK_TASK_COVERAGE_CONFLICT,
    /* E2.2d temporal / clock findings */
    C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN,
    C30E_V_FK_TIMESTAMP_UNAVAILABLE,
    C30E_V_FK_TIMESTAMP_VALIDITY_INVALID,
    C30E_V_FK_TIMESTAMP_VALIDITY_UNSPECIFIED,
    C30E_V_FK_CLOCK_SCOPE_UNPROVEN,
    C30E_V_FK_CLOCK_SCOPE_MISMATCH,
    C30E_V_FK_TEMPORAL_TASK_UNRESOLVED,
    C30E_V_FK_TEMPORAL_CONTEXT_AMBIGUOUS,
    C30E_V_FK_INTERVAL_REVERSED,
    C30E_V_FK_INTERVAL_UNCERTAIN,
    C30E_V_FK_INTERVAL_INCOMPARABLE,
    C30E_V_FK_TEMPORAL_ARITHMETIC_BOUNDARY,
    C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT,
    C30E_V_FK_LIFECYCLE_TEMPORAL_UNCERTAIN,
    C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
    C30E_V_FK_GPU_TIMING_UNAVAILABLE,
    C30E_V_FK_GPU_CLOCK_ERROR_UNQUALIFIED,
    C30E_V_FK_GPU_CLOCK_ERROR_BOUND_EXCEEDED,
    C30E_V_FK_GPU_LIFECYCLE_CONFLICT,
    C30E_V_FK_RESERVATION_TIME_NOT_OPERATION,
    C30E_V_FK_TEMPORAL_DEPENDENCY_NO_CONSTRAINT,
    C30E_V_FK_TEMPORAL_LIMIT,
    C30E_V_FK_TEMPORAL_PROBE_EXHAUSTED,
    C30E_V_FK_GPU_TIMING_MALFORMED,
    C30E_V_FK_GPU_STATE_INVALID,
    C30E_V_FK_GPU_STATE_UNAVAILABLE,
    C30E_V_FK_GPU_COMMAND_IDENTITY_UNAVAILABLE,
    C30E_V_FK_GPU_COMMAND_IDENTITY_CONFLICT,
    /* E2.2e conservation / completeness findings. BALANCED carries the
     * equation index (1..4) in detail; CONTRADICTION kinds are
     * self-identifying and carry observed/calculated totals plus the absolute
     * discrepancy in detail. OVERFLOW carries the equation index. */
    C30E_V_FK_CONSERVATION_BALANCED,
    C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION,
    C30E_V_FK_CONSERVATION_ACCEPTED_CONTRADICTION,
    C30E_V_FK_CONSERVATION_COMMITTED_CONTRADICTION,
    C30E_V_FK_CONSERVATION_REGISTRATION_CONTRADICTION,
    C30E_V_FK_CONSERVATION_OVERFLOW,
    C30E_V_FK_CONSERVATION_UNAVAILABLE,
    C30E_V_FK_CONSERVATION_UNQUALIFIED,
    C30E_V_FK_DROP_EPOCH_BALANCED,
    C30E_V_FK_DROP_EPOCH_CONTRADICTION,
    C30E_V_FK_DROP_EPOCH_OVERFLOW,
    C30E_V_FK_DROP_EPOCH_SCOPE_UNPROVEN,
    C30E_V_FK_COUNTER_CATEGORY_OUT_OF_BAND,
    C30E_V_FK_REGISTRATION_LOSS,
    C30E_V_FK_LOSS_CATEGORY_DETAIL,
    C30E_V_FK_RECONCILIATION_BALANCED,
    C30E_V_FK_RECONCILIATION_CONTRADICTION,
    C30E_V_FK_RECONCILIATION_IDENTITY_UNPROVEN,
    C30E_V_FK_RECONCILIATION_SCOPE_UNPROVEN,
    C30E_V_FK_FOOTAGE_SCOPE_UNKNOWN,
    C30E_V_FK_SNAPSHOT_QUIESCENT,
    C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT
} c30e_v_finding_kind;

/* ---- Versioned, bounded analysis profile (caller-owned, immutable) ---- */
typedef struct {
    uint32_t version;                /* C30E_V_PROFILE_VERSION */
    uint32_t schema_version;         /* required event/manifest schema */
    uint8_t run_id[C30E_CCTV_RUN_ID_BYTES];
    uint32_t supported_family_mask;  /* intersect with the enumerated families */
    uint32_t required_dimensions;    /* dimensions this profile requires */
    uint32_t wrap_policy;            /* C30E_V_WRAP_* */
    uint8_t require_expectations;    /* additional requirement flag */
    uint8_t require_snapshot;        /* additional requirement flag */
    uint8_t expectations_complete;   /* expected set claims to enumerate all events */
    uint32_t task_existence_family_mask; /* must be TASK-only in profile v4 */
    uint32_t task_required_lifecycle_mask; /* bit (state - 1), TASK states 1..11 */
    uint8_t parent_absence_mode;     /* zero root, unresolved, or explicit roots */
    uint8_t cross_scope_policy;      /* forbidden, same context, or permitted */
    uint8_t task_coverage;           /* TASK definition coverage; requires provenance */
    uint8_t parent_coverage;
    uint8_t dependency_coverage;
    /* E2.2d temporal policy. All new fields are explicit and versioned; a
     * zero value is a conservative "do not assert" mode, not a claim. */
    uint8_t clock_scope;             /* C30E_V_CLOCK_SCOPE_* */
    uint8_t supported_clock_domains; /* C30E_V_CLOCK_DOMAIN_* bitmask */
    uint8_t validity_policy;         /* C30E_V_VALIDITY_* */
    uint8_t gpu_timing_policy;       /* C30E_V_GPU_TIMING_* */
    uint8_t clock_error_policy;      /* C30E_V_CLOCK_ERROR_* */
    uint8_t require_temporal_lifecycle; /* make unresolved lifecycle coverage decisive */
    uint32_t lifecycle_rule_mask;    /* C30E_V_LIFE_RULE_* */
    uint32_t gpu_rule_mask;          /* C30E_V_GPU_RULE_* */
    uint64_t max_clock_error_ns;     /* bound for REQUIRED aggregate pairwise error */
    /* E2.2e accounting policy. All new fields are explicit and versioned; zero
     * is a conservative "do not assert", never a positive completeness claim. */
    uint8_t accounting_policy;       /* C30E_V_ACCOUNTING_* */
    uint8_t footage_scope;           /* C30E_V_FOOTAGE_SCOPE_* */
    uint8_t drop_epoch_policy;       /* C30E_V_DROP_EPOCH_* */
} c30e_v_profile;

/* ---- Versioned, bounded provenance assertions (caller-owned, immutable) ----
 * Every flag is a SCOPED CALLER ASSERTION, not an independently authenticated
 * fact. Flags are honored only when the structure is well formed, run-bound
 * and has nonzero source identity. Boolean fields must be 0 or 1. In
 * particular, task_coverage is usable only with task_existence_independent. */
typedef struct {
    uint32_t version;                /* C30E_V_PROVENANCE_VERSION */
    uint8_t source_id[16];           /* identity of the evidence source */
    uint8_t run_id[C30E_CCTV_RUN_ID_BYTES];
    uint8_t snapshot_kind;           /* c30e_v_snapshot_kind */
    uint8_t expectations_independent;/* scoped assertion */
    uint8_t order_guaranteed;        /* scoped assertion */
    uint8_t no_wrap_certified;       /* scoped nonwrapping assertion */
    uint8_t aggregate_count_trusted; /* scoped assertion for stats.accepted */
    uint8_t empty_expectations_declared; /* explicit independent empty set */
    uint8_t relationship_expectations_independent; /* scoped assertion */
    uint8_t task_existence_independent; /* task_coverage assertion is scoped */
    /* E2.2d scoped assertions. A shared domain byte or run ID never replaces
     * clock_scope_comparable. These are caller assertions, not authenticated. */
    uint8_t clock_scope_comparable;   /* declared scope shares one clock origin */
    uint8_t gpu_timing_origin_qualified; /* host-stage fields share host origin */
    uint8_t clock_error_qualified;    /* bound on pairwise delta, not endpoints */
    uint8_t cpu_timing_origin_qualified; /* CPU schedule fields share host origin */
    uint8_t gpu_execution_origin_qualified; /* GPU start/end share one device origin */
    /* E2.2e scoped accounting assertions. aggregate_count_trusted remains
     * narrowly scoped to stats.accepted; these assertions cover every counter
     * and the snapshot's single-run scope. */
    uint8_t accounting_counters_trusted;  /* authority over all counters */
    uint8_t accounting_scope_established; /* one declared run/scope, no off-scope attempts */
    uint8_t drop_epoch_scope_qualified;   /* full-width epoch coverage applies here */
    uint8_t accounting_capture_coherent;  /* all counter reads form a coherent capture */
    uint8_t accounting_no_counter_wrap;  /* counters and recorder aggregation did not wrap */
    uint8_t footage_scope_qualified;  /* scoped assertion: footage boundary matches the accounting cutoff */
} c30e_v_provenance;

/* ---- Input components ---- */
typedef struct {
    const uint8_t *bytes;   /* untrusted event copy; caller-owned, accessible */
    size_t length;          /* independently supplied accessible byte count */
} c30e_v_event_view;

typedef struct {
    uint32_t producer_id;
    uint32_t producer_sequence;
    uint64_t task_id;       /* expected semantic payload tag */
    uint8_t check_task_id;  /* whether task_id is part of this expectation */
} c30e_v_expected_event;

typedef struct {
    uint64_t task_id;
    uint64_t parent_task_id; /* nonzero parent; zero is absence, not an edge */
    uint8_t evidence;         /* c30e_v_edge_evidence */
    uint8_t scope_set;        /* request_id/forward_id explicit when 1 */
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t forward_id;
} c30e_v_expected_parent;

typedef struct {
    uint64_t predecessor_task_id;
    uint64_t successor_task_id;
    uint32_t edge_type;
    uint8_t evidence; /* c30e_v_edge_evidence; exact expected grade */
    uint8_t scope_set; /* request_id/forward_id explicit when 1 */
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t forward_id;
} c30e_v_expected_dependency;

typedef struct {
    uint32_t contract_version;      /* C30E_V_CONTRACT_VERSION */
    const c30e_cctv_run_manifest *manifest;
    size_t manifest_length;         /* must be sizeof(c30e_cctv_run_manifest) */
    const c30e_v_event_view *events;
    size_t event_count;             /* cumulative; NOT bounded by recorder capacity */
    const c30e_cctv_stats *stats;   /* optional accounting snapshot */
    size_t stats_length;            /* must be sizeof(c30e_cctv_stats) when stats != NULL */
    const uint8_t *stats_run_id;    /* optional run binding for stats (16 bytes) */
    size_t stats_run_id_length;
    const c30e_v_expected_event *expected; /* optional independent expectations */
    size_t expected_count;
    const c30e_v_profile *profile;
    size_t profile_length;          /* must be sizeof(c30e_v_profile) */
    const c30e_v_provenance *provenance;
    size_t provenance_length;       /* must be sizeof(c30e_v_provenance) */
    const uint64_t *root_task_ids;  /* used only with EXTERNAL_ROOTS mode */
    size_t root_task_count;
    const c30e_v_expected_parent *expected_parents;
    size_t expected_parent_count;
    const c30e_v_expected_dependency *expected_dependencies;
    size_t expected_dependency_count;
    const uint16_t *timing_availability; /* optional explicit per-event field presence */
    size_t timing_availability_count;     /* must equal event_count when present */
} c30e_v_input;

/* ---- Bounded, deterministic diagnostic finding ---- */
typedef struct {
    uint32_t kind;              /* c30e_v_finding_kind */
    uint32_t severity;          /* c30e_v_severity */
    uint32_t basis;             /* c30e_v_basis */
    size_t event_index;         /* SIZE_MAX when no single record applies */
    uint32_t producer_id;
    uint32_t producer_sequence;
    uint64_t task_id;
    uint64_t detail;            /* count/value associated with the finding */
} c30e_v_finding;

/* E2.2e work-in-progress: one fixed-size result for each recorder equation.
 * NONE is the initialized state and never represents a successful check.
 * On overflow calculated_total and discrepancy are unavailable, not zero facts.
 * A mismatch is authoritative only when the separate provenance requirements
 * have been met; individually atomic recorder reads do not establish coherence. */
#define C30E_V_ACCOUNT_RESULT_NONE          0u
#define C30E_V_ACCOUNT_RESULT_BALANCED      1u
#define C30E_V_ACCOUNT_RESULT_CONTRADICTION 2u
#define C30E_V_ACCOUNT_RESULT_OVERFLOW      3u
#define C30E_V_ACCOUNT_RESULT_UNQUALIFIED   4u
/* E1-E4 are always evaluated when accounting is requested and authorized.
 * E5 (drop_epoch full-width consistency) is evaluated only under the
 * stated drop-epoch policy, scope qualification and capture authority. */
#define C30E_V_ACCOUNT_EQUATIONS            5u

typedef struct {
    uint64_t observed_total;
    uint64_t calculated_total;
    uint64_t discrepancy;
    uint8_t result;
    uint8_t observed_exceeds_calculated;
} c30e_v_account_equation;

typedef struct {
    c30e_v_classification classification; /* zero = INDETERMINATE */
    c30e_v_status api_status;             /* echo of the returned status */
    uint32_t dimensions_evaluated;         /* mask whose checks ran to completion */
    uint32_t dimensions_interrupted;       /* implemented checks cut short by a limit */
    uint32_t unqualified_dimensions;       /* mask explicitly NOT established */
    uint8_t implemented_dimensions_valid; /* checks completed and evidence qualified */
    uint32_t analysis_eligibility;         /* C30E_V_ELIG_* (UNKNOWN here) */
    uint8_t completeness_established;     /* 0 unless positively established */
    uint8_t independent_corroboration;    /* 0 for offline validation */
    size_t findings_total;
    size_t findings_written;
    uint8_t findings_truncated;
    c30e_v_finding *findings;              /* caller-owned output buffer */
    size_t findings_capacity;
    c30e_v_account_equation accounting[C30E_V_ACCOUNT_EQUATIONS];
} c30e_v_report;

/*
 * Validate one declared run from caller-owned, immutable inputs.
 *
 * Returns an API execution status; the evidence verdict is in
 * report->classification. On every return result fields are initialized: an
 * invalid/unusable call leaves classification INDETERMINATE and zero totals.
 * The caller's findings buffer and capacity are preserved and never
 * reallocated. No input pointer is written, retained after return, or read
 * beyond its supplied length. Probe work is bounded by C30E_V_MAX_PROBE and
 * exhaustion is an explicit non-complete LIMIT result; dimensions_evaluated
 * is then zero and dimensions_interrupted records the checks cut short.
 * Overall completeness is never positively established while unimplemented
 * dimensions remain unevaluated. No live inspection, network or
 * authorization is performed.
 */
c30e_v_status c30e_v_validate(const c30e_v_input *input, c30e_v_report *report);

/* Size of a structurally valid record for an enumerated schema family, or 0
 * if the family is not part of the accepted schema enumeration. */
size_t c30e_v_family_record_size(uint32_t family);

/* Stable names for deterministic diagnostics (return non-NULL literals). */
const char *c30e_v_status_name(c30e_v_status status);
const char *c30e_v_classification_name(c30e_v_classification classification);
const char *c30e_v_finding_kind_name(c30e_v_finding_kind kind);

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_VALIDATOR_H */
