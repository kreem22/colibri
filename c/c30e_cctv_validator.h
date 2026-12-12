#ifndef C30E_CCTV_VALIDATOR_H
#define C30E_CCTV_VALIDATOR_H

/*
 * C30e E2.2b - independent OFFLINE trace validator (standalone, first increment).
 *
 * This is a separate consumer of copied evidence. It does NOT link, call,
 * mutate or inspect the recorder at runtime, needs no service, credential or
 * network, and implements no authentication or live inspection. The accepted
 * recorder (c/c30e_cctv_observer.[ch], source e817e3c5...) is reused only for
 * its data types and constants; it is not modified by this file.
 *
 * Scope of this increment:
 *   - bounded, immutable evidence input;
 *   - manifest / schema / event-family / event-size validation;
 *   - safe handling of truncated and unaligned supplied records;
 *   - run-scoped event identity indexing (run_id, producer_id, sequence);
 *   - duplicate and field-wise conflicting-payload detection (no padding cmp);
 *   - per-producer sequence and declared publication-order validation;
 *   - independent expected-event comparison (missing / unexpected / conflicts);
 *   - sequence-gap, wrap and drop-epoch uncertainty reporting;
 *   - explicit accounting-snapshot availability, provenance and run binding.
 *
 * Explicitly NOT in this increment (remain UNQUALIFIED):
 *   - parent/child and execution-dependency graphs (E2.2c);
 *   - timestamp validity and clock domains (E2.2d);
 *   - conservation-equation / completeness accounting (E2.2e).
 * A profile that requires one of those dimensions can never be reported
 * COMPLETE_FOR_PROFILE: a DIMENSION_NOT_IMPLEMENTED finding is emitted and
 * dimensions_evaluated lists only what was actually checked.
 *
 * Architectural invariants:
 *   - INDETERMINATE is the zero/default classification; completeness is only
 *     ever established positively from evidence, never inherited from init.
 *   - Unknown is never silently reported as zero.
 *   - api execution status is separate from evidence classification.
 *   - identity is (run_id, producer_id, producer_sequence); future logical
 *     task identity is (run_id, task_id); request_id/forward_id are contextual
 *     attributes and are NOT part of identity.
 *   - task_id == 0 means absence only where the profile permits it (future
 *     profile; this increment does not interpret task identity semantics).
 *   - all variable-size inputs carry explicit versions and lengths; all sizes
 *     are checked before use; bounded open-addressing indexing, no quadratic
 *     scans and no recursion proportional to input.
 */

#include <stdint.h>
#include <stddef.h>

#include "c30e_cctv_observer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Versions and bounds ---- */
#define C30E_V_CONTRACT_VERSION   1u
#define C30E_V_PROFILE_VERSION    1u
#define C30E_V_PROVENANCE_VERSION 1u

#define C30E_V_MAX_EVENTS             65536u
#define C30E_V_MAX_EXPECTED           65536u
#define C30E_V_MAX_FINDINGS_RETAINED  8192u
#define C30E_V_MAX_SCRATCH_BYTES      (64ULL * 1024ULL * 1024ULL)
#define C30E_V_MAX_TEXT_BYTES         256u

/* ---- Validation dimensions ---- */
#define C30E_V_DIM_IDENTITY     (1u << 0)
#define C30E_V_DIM_SEQUENCE     (1u << 1)
#define C30E_V_DIM_LOSS         (1u << 2)
#define C30E_V_DIM_RELATIONSHIP (1u << 3) /* not implemented in E2.2b */
#define C30E_V_DIM_CLOCK        (1u << 4) /* not implemented in E2.2b */
#define C30E_V_DIM_CONSERVATION (1u << 5) /* not implemented in E2.2b */

#define C30E_V_IMPLEMENTED_DIMENSIONS \
    (C30E_V_DIM_IDENTITY | C30E_V_DIM_SEQUENCE | C30E_V_DIM_LOSS)

/* ---- Wrap policy for the declared analysis profile ---- */
#define C30E_V_WRAP_UNKNOWN           0u /* absence of observed wrap proves nothing */
#define C30E_V_WRAP_NONWRAPPING_SCOPE 1u /* profile declares wrap impossible in scope */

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
    C30E_V_SEV_INFO = 0,
    C30E_V_SEV_WARNING = 1,
    C30E_V_SEV_ERROR = 2 /* decisive: forces INVALID */
} c30e_v_severity;

typedef enum {
    C30E_V_BASIS_OBSERVED = 0,   /* fact read from a supplied record */
    C30E_V_BASIS_ASSERTION = 1,  /* caller/provenance assertion */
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
    C30E_V_FK_CAPACITY_EXCEEDED,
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
    C30E_V_FK_INDEPENDENT_CORROBORATION_ABSENT
} c30e_v_finding_kind;

/* ---- Versioned, bounded analysis profile (caller-owned, immutable) ---- */
typedef struct {
    uint32_t version;                /* C30E_V_PROFILE_VERSION */
    uint32_t schema_version;         /* required event/manifest schema */
    uint8_t run_id[C30E_CCTV_RUN_ID_BYTES];
    uint32_t supported_family_mask;  /* bit (family-1) for each accepted family */
    uint32_t required_dimensions;    /* dimensions this profile requires */
    uint32_t wrap_policy;            /* C30E_V_WRAP_* */
    uint8_t require_expectations;    /* completeness needs independent expectations */
    uint8_t require_snapshot;        /* completeness needs final/quiescent snapshot */
    uint8_t expectations_complete;   /* expected set claims to enumerate all events */
} c30e_v_profile;

/* ---- Versioned, bounded provenance assertions (caller-owned, immutable) ---- */
typedef struct {
    uint32_t version;                /* C30E_V_PROVENANCE_VERSION */
    uint8_t source_id[16];           /* identity of the evidence source */
    uint8_t run_id[C30E_CCTV_RUN_ID_BYTES];
    uint8_t snapshot_kind;           /* c30e_v_snapshot_kind */
    uint8_t expectations_independent;/* expectations independently sourced */
    uint8_t order_guaranteed;        /* supplied order preserves per-producer order */
    uint8_t no_wrap_certified;       /* caller certifies no wrap for this run */
} c30e_v_provenance;

/* ---- Input components ---- */
typedef struct {
    const uint8_t *bytes;   /* untrusted event copy; caller-owned */
    size_t length;          /* independently supplied accessible byte count */
} c30e_v_event_view;

typedef struct {
    uint32_t producer_id;
    uint32_t producer_sequence;
    uint64_t task_id;       /* expected semantic payload tag */
    uint8_t check_task_id;  /* whether task_id is part of this expectation */
} c30e_v_expected_event;

typedef struct {
    uint32_t contract_version;      /* C30E_V_CONTRACT_VERSION */
    const c30e_cctv_run_manifest *manifest;
    size_t manifest_length;         /* must be sizeof(c30e_cctv_run_manifest) */
    const c30e_v_event_view *events;
    size_t event_count;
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

typedef struct {
    c30e_v_classification classification; /* zero = INDETERMINATE */
    c30e_v_status api_status;             /* echo of the returned status */
    uint32_t dimensions_evaluated;         /* mask actually checked */
    uint32_t analysis_eligibility;         /* C30E_V_ELIG_* (UNKNOWN in E2.2b) */
    uint8_t completeness_established;     /* 0 unless positively established */
    uint8_t independent_corroboration;    /* 0 for offline validation */
    size_t findings_total;
    size_t findings_written;
    uint8_t findings_truncated;
    c30e_v_finding *findings;              /* caller-owned output buffer */
    size_t findings_capacity;
} c30e_v_report;

/*
 * Validate one declared run from caller-owned, immutable inputs.
 *
 * Returns an API execution status; the evidence verdict is in
 * report->classification. On every return the result fields are initialized:
 * an invalid/unusable call leaves classification INDETERMINATE and zero totals.
 * The caller's findings buffer and capacity are preserved and never reallocated.
 * No input pointer is written, retained after return, or read beyond its
 * supplied length; no live inspection, network or authorization is performed.
 */
c30e_v_status c30e_v_validate(const c30e_v_input *input, c30e_v_report *report);

/* Stable names for deterministic diagnostics (return non-NULL literals). */
const char *c30e_v_status_name(c30e_v_status status);
const char *c30e_v_classification_name(c30e_v_classification classification);
const char *c30e_v_finding_kind_name(c30e_v_finding_kind kind);

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_VALIDATOR_H */
