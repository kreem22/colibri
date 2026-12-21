#ifndef C30E_CCTV_COOPERATIVE_EXPORT_H
#define C30E_CCTV_COOPERATIVE_EXPORT_H

/*
 * E3B1C-F03A — Debugger-free cooperative evidence export PROTOTYPE (test-side).
 *
 * PURPOSE
 *   Establish whether the existing finalized c30e_cctv_evidence object can be
 *   exported COOPERATIVELY at its existing release boundary, without a
 *   debugger. The prototype consumes genuine finalized evidence produced by
 *   the unmodified recorder/capture implementation and copies the approved
 *   pointer-free logical records into CALLER-PROVIDED BOUNDED STORAGE.
 *
 *   This is a TEST-SIDE PROTOTYPE. It is NOT production integration, NOT a
 *   new recorder, and NOT a replacement for the accepted capture
 *   implementation, schema, production engine, frozen validator, historical
 *   reader or debugger extraction path. None of those are modified.
 *
 * WHAT IS EXPORTED (approved pointer-free evidence only)
 *   - run manifest          (c30e_cctv_run_manifest, value copy)
 *   - final statistics      (c30e_cctv_stats, value copy)
 *   - scope                 (c30e_cctv_capture_scope, value copy)
 *   - event records         (event_count x 512-byte records, copied individually)
 *   - required explicit scalar metadata (quality/loss/cleanup facts, counters,
 *     allocation accounting, identity bindings)
 *
 * WHAT IS NEVER EXPORTED
 *   - the pointer-containing c30e_cctv_evidence structure is NEVER serialized
 *     as a whole; only its pointer-free value members and the separately
 *     allocated event records are copied.
 *   - no process addresses, no unrestricted memory dumps, no prompt data, no
 *     completion data, no private paths.
 *
 * HONEST LIMITATIONS (do not overstate)
 *   - This prototype does NOT claim debugger extraction, zero-inferior-writes,
 *     or debugger-host timing semantics. Those are properties of the blocked
 *     debugger route (c/tests/m5b_lldb.py) and are deliberately NOT reproduced
 *     here. The cooperative route runs in-process at the same release boundary
 *     (immediately before c30e_cctv_capture_evidence_release frees the
 *     evidence); it has no inferior and no debugger host.
 *   - Shared logical-record compatibility (the exported manifest/stats/scope/
 *     events are the same pointer-free logical records the accepted route
 *     exports, and are structurally acceptable to the frozen validator) is
 *     DISTINCT from complete extraction qualification. The prototype does not
 *     establish extraction provenance, completeness, or any debugger-host
 *     timing claim.
 *   - Genuine capture facts are preserved verbatim, including quality
 *     failures, emission loss, abandonment, overflow and cleanup conditions.
 *     The prototype never fabricates completeness or success.
 *
 * RESOURCE BOUNDARIES (accepted capture limits preserved and accounted)
 *   - 965-event bound (805 lifecycle + 160 GPU allocation plan; the same
 *     implausible-count bound the accepted extraction mechanism uses).
 *   - 512-byte event records (C30E_CCTV_MAX_EVENT_SIZE; the prototype also
 *     asserts the ACTUAL sizeof(c30e_cctv_event), not only the constant).
 *   - 16 commands per eligible forward and the two-forward limit are enforced
 *     by the accepted capture implementation; the prototype does not alter
 *     them and its 965-event bound covers the full planned allocation.
 *   - Single producer per ring is an accepted capture property.
 *   - 64 MiB single aggregate ceiling (F01, E3B1C-F03AR1): the prototype
 *     enforces checked aggregate allocation accounting BEFORE any destination
 *     write. The recorded allocation bound (evidence->aggregate_allocation_bound)
 *     plus the FULL provisioned transfer storage (the complete blob: header +
 *     scalars + manifest + stats + scope + all event records, i.e. the required
 *     total — not merely the bytes eventually written) must not exceed the
 *     64 MiB ceiling, and the accounting arithmetic must not overflow. A breach
 *     or overflow is refused (C30E_COOP_EXPORT_AGGREGATE_EXCEEDED) and publishes
 *     nothing. c30e_coop_export_required_bytes exposes the exact transfer
 *     storage so an integrator can account for it independently.
 *
 * CALLER PRECONDITIONS (TRUSTED C CALLER — F02, E3B1C-F03AR1)
 *   The prototype trusts the C caller to uphold, for the finalized evidence it
 *   is handed:
 *     - VALID MEMORY: evidence->events, when event_count > 0, points to a
 *       live array of at least event_count c30e_cctv_event records (each
 *       sizeof(c30e_cctv_event) bytes) of readable, initialized memory.
 *     - LIFETIME: that array remains valid and unmodified for the whole
 *       c30e_coop_export_finalize_evidence call (the evidence and its events
 *       are owned by the caller and released only at the accepted release
 *       boundary, after the export).
 *     - NON-OVERLAP: the destination storage->buffer does not overlap the
 *       evidence structure, the evidence->events array, or any other input.
 *   The prototype's metadata reconciliation (event_count vs events_drained and
 *   vs the recorded sink_allocation_bytes extent) is a SOURCE-GROUNDED
 *   CONSISTENCY GUARD derived from the accepted capture implementation; it is
 *   NOT a proof that an arbitrary C pointer is valid. Metadata checks cannot
 *   validate arbitrary pointers: a caller that lies about both the count and
 *   the recorded extent is outside the trusted-caller contract. Negative
 *   controls therefore use safely allocated synthetic inputs and never perform
 *   a deliberately invalid pointer access.
 *
 * EXECUTION BOUNDARIES
 *   - No background workers, no subprocesses, no debugger sessions, no
 *     unbounded I/O. The prototype is pure in-memory bounded computation.
 *   - All-or-nothing: on ANY failure (insufficient capacity, malformed or
 *     non-finalized evidence, internal error) the status is non-OK and
 *     storage->written is 0; success is never published partially.
 */

#include "c30e_cctv_capture.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Distinct cooperative-prototype evidence role/version. Deliberately NOT the
 * debugger-extraction role; no shared role namespace with m5br1. */
#define C30E_COOP_FORMAT_STRING "c30e-f03a-cooperative-prototype-v1"
#define C30E_COOP_FORMAT_VERSION 1u
#define C30E_COOP_ROLE 1u

/* Accepted bounds mirrored from the capture/extraction contract. */
#define C30E_COOP_MAX_EVENTS 965u                 /* 805 lifecycle + 160 GPU */
#define C30E_COOP_EVENT_RECORD_BYTES C30E_CCTV_MAX_EVENT_SIZE /* 512 */
#define C30E_COOP_EXPECTED_EVIDENCE_VERSION 1u    /* capture.c CAPTURE_EVIDENCE_VERSION */
#define C30E_COOP_AGGREGATE_CEILING_BYTES C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX /* 64 MiB */

#define C30E_COOP_MAGIC "C30ECP01"
#define C30E_COOP_MAGIC_LEN 8u
#define C30E_COOP_HEADER_SIZE 64u

/* Public cooperative-blob layout constants. These let a RECEIVER decode the
 * pointer-free logical records (and re-derive section consistency) directly
 * from the blob bytes, without an evidence struct. They are part of the
 * cooperative wire format and must stay consistent with the exporter's
 * internal scalar-block layout (enforced by _Static_assert in the .c). */
#define C30E_COOP_BLOB_SCALARS_OFFSET C30E_COOP_HEADER_SIZE /* 64 */
#define C30E_COOP_BLOB_SCALARS_SIZE 148u
/* Field offsets within the scalar block. */
#define C30E_COOP_SCALARS_QUALITY_STATUS_OFF 0u
#define C30E_COOP_SCALARS_EVENTS_DRAINED_OFF 12u
#define C30E_COOP_SCALARS_AGGREGATE_BOUND_OFF 36u
#define C30E_COOP_SCALARS_SINK_ALLOC_BYTES_OFF 60u
/* Manifest section offset within the blob (header + scalars). */
#define C30E_COOP_BLOB_MANIFEST_OFFSET \
    (C30E_COOP_BLOB_SCALARS_OFFSET + C30E_COOP_BLOB_SCALARS_SIZE)

typedef enum {
    C30E_COOP_EXPORT_OK = 0,
    C30E_COOP_EXPORT_INVALID_ARGS = 1,        /* NULL/invalid arguments */
    C30E_COOP_EXPORT_NOT_FINALIZED = 2,       /* evidence NULL, wrong version, or no final snapshot */
    C30E_COOP_EXPORT_MALFORMED_EVIDENCE = 3,  /* implausible internal evidence (e.g. count>0 with null events) */
    C30E_COOP_EXPORT_CAPACITY_INSUFFICIENT = 4, /* caller storage too small; nothing written */
    C30E_COOP_EXPORT_OVERFLOW_REFUSED = 5,    /* event_count beyond the accepted 965 bound */
    C30E_COOP_EXPORT_FAILED = 6,              /* internal failure; nothing published */
    /* F01 (E3B1C-F03AR1): the single 64 MiB aggregate ceiling would be
     * breached by the recorded allocation bound plus the full provisioned
     * transfer storage, or the accounting arithmetic would overflow. Refused
     * before any destination write. */
    C30E_COOP_EXPORT_AGGREGATE_EXCEEDED = 7,
    /* F02 (E3B1C-F03AR1): the claimed event_count does not reconcile with the
     * source-grounded evidence (events_drained) and/or the recorded sink
     * extent (sink_allocation_bytes) cannot back every claimed event record.
     * Refused before any event record is copied. */
    C30E_COOP_EXPORT_EVIDENCE_INCONSISTENT = 8
} c30e_coop_export_status;

/* Caller-provided bounded storage. `written` is 0 on every non-OK status and
 * the total blob size only on C30E_COOP_EXPORT_OK. The prototype never
 * allocates, never retains, and never frees the caller buffer. */
typedef struct {
    uint8_t *buffer;
    size_t capacity;
    size_t written;
} c30e_coop_storage;

/* Section layout of a successfully exported blob (offsets/sizes in bytes).
 * Exposed so controls and future integrators can locate the pointer-free
 * logical records without re-deriving the layout. */
typedef struct {
    uint64_t header_offset;
    uint64_t scalars_offset;
    uint64_t manifest_offset;
    uint64_t stats_offset;
    uint64_t scope_offset;
    uint64_t events_offset;
    uint64_t scalars_size;
    uint64_t manifest_size;
    uint64_t stats_size;
    uint64_t scope_size;
    uint64_t event_record_size;
    uint64_t event_count;
    uint64_t total_size;
} c30e_coop_layout;

/* Checked required-transfer-storage computation. Returns false (and leaves
 * *out_bytes untouched) for NULL evidence, implausible event_count, or any
 * size-arithmetic overflow. Never dereferences evidence->events. */
bool c30e_coop_export_required_bytes(const c30e_cctv_evidence *evidence,
                                     uint64_t *out_bytes);

/* Section layout for a given evidence object, using the SAME validation and
 * checked arithmetic as the export. Returns false for invalid/non-finalized/
 * overflowing evidence. Does not require a buffer. */
bool c30e_coop_export_layout(const c30e_cctv_evidence *evidence,
                             c30e_coop_layout *out_layout);

/* All-or-nothing cooperative export of the approved pointer-free evidence.
 *
 * Consumes genuine finalized evidence (const; never mutated, never freed,
 * never retained). On ANY non-OK status, storage->written is set to 0 and no
 * section is published as a complete blob. On success, storage->written is
 * the total blob size and the blob is fully self-describing.
 *
 * The pointer-containing c30e_cctv_evidence structure is never serialized;
 * only its pointer-free value members and the separately allocated 512-byte
 * event records are copied. */
c30e_coop_export_status c30e_coop_export_finalize_evidence(
    const c30e_cctv_evidence *evidence, c30e_coop_storage *storage);

/* Stable name for deterministic diagnostics. */
const char *c30e_coop_export_status_name(c30e_coop_export_status status);

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_COOPERATIVE_EXPORT_H */