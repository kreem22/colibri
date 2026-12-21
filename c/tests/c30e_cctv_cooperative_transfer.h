#ifndef C30E_CCTV_COOPERATIVE_TRANSFER_H
#define C30E_CCTV_COOPERATIVE_TRANSFER_H

/*
 * E3B1C-F03BR1 — Bounded cooperative evidence transfer PROTOTYPE (test-side).
 *
 * Receiver-owned acceptance contract. This prototype is NOT a general-purpose
 * transport framework and does NOT modify production capture, recorder, schema,
 * engine, frozen validator, historical extraction or debugger interfaces.
 *
 * MODEL AND HONEST LIMITATIONS
 *   - The "inherited descriptor" is MODELED as an opaque bounded-storage
 *     channel (descriptor_id token + supervisor-provisioned buffer). The
 *     producer never chooses a filesystem destination; the storage is
 *     supervisor-provided. In a future cross-process implementation the
 *     descriptor maps to an inherited fd (memfd/mmap) over the same bounded
 *     storage; this prototype is descriptor-agnostic and qualified IN-PROCESS
 *     only.
 *   - NO cross-process qualification is claimed from this in-process
 *     simulation.
 *   - The integrity checksum is a bounded non-cryptographic FNV-1a-64 over the
 *     blob plus the transport-metadata fields: it detects transfer
 *     corruption/truncation and binds the transport metadata. It is NOT
 *     provenance authentication and NOT a security primitive.
 *   - Transfer acceptance establishes TRANSFER INTEGRITY, ATTEMPT BINDING,
 *     FORMAT COMPATIBILITY and LOGICAL-RECORD ABI COMPATIBILITY. It does NOT
 *     establish capture completeness; the conservative frozen-validator
 *     interpretation is preserved (completeness stays unestablished).
 *   - A producer-written completion marker alone NEVER establishes successful
 *     transfer: the receiver independently verifies role/version, attempt
 *     binding, descriptor binding, declared lengths vs actual storage bounds,
 *     section/event consistency, finalized-evidence conditions, transfer
 *     integrity, publication lifecycle and producer completion evidence.
 *
 * RESOURCE ACCOUNTING (single 64 MiB ceiling preserved)
 *   The aggregate is reconciled BEFORE storage allocation (producer) and again
 *   BEFORE accepting evidence (receiver):
 *     capture_aggregate_bound
 *     + provisioned_transfer_storage   (channel capacity; shared producer/
 *                                       receiver — counted ONCE, never
 *                                       double-counted)
 *     + mapping_overhead               (modeled alignment/mapping cost)
 *     + owned_copy_bytes               (additional receiver-owned copies)
 *     <= C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX (64 MiB)
 *   Transport metadata (the transfer header) lives INSIDE the provisioned
 *   storage and is therefore not added on top (no double-count).
 */

#include "c30e_cctv_cooperative_export.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Distinct cooperative-TRANSFER role/version (not the export blob role). */
#define C30E_COOP_TRANSFER_MAGIC "C30ECT01"
#define C30E_COOP_TRANSFER_MAGIC_LEN 8u
#define C30E_COOP_TRANSFER_FORMAT_VERSION 2u
#define C30E_COOP_TRANSFER_ROLE 2u

/* Modeled alignment/mapping overhead for a future cross-process (mmap/fd)
 * implementation. Accounted in the aggregate even though this in-process
 * prototype uses a plain bounded buffer. */
#define C30E_COOP_TRANSFER_OVERHEAD_BYTES 4096u

/* Fixed transport-metadata header (80 bytes, explicit fixed-width fields). */
typedef struct {
    uint8_t magic[8];              /* C30E_COOP_TRANSFER_MAGIC */
    uint32_t format_version;       /* C30E_COOP_TRANSFER_FORMAT_VERSION */
    uint32_t role;                 /* C30E_COOP_TRANSFER_ROLE */
    uint64_t attempt_id;           /* attempt-specific identity (supervisor-owned) */
    uint64_t descriptor_id;        /* modeled inherited-descriptor token */
    uint64_t declared_blob_size;   /* declared cooperative-blob byte size */
    uint64_t declared_total_size;  /* declared header + blob total */
    uint64_t capture_aggregate_bound; /* capture-side recorded allocation bound */
    uint32_t producer_status;      /* producer completion outcome (export status) */
    uint32_t reserved0;
    uint64_t integrity_checksum;   /* FNV-1a-64 over transport metadata + blob */
    uint32_t publication_marker;   /* final publication state (set last) */
    uint32_t reserved1;
} c30e_coop_transfer_header;

_Static_assert(sizeof(c30e_coop_transfer_header) == 80,
               "transfer header must remain 80 bytes");

/* Publication lifecycle states (supervisor-owned). */
#define C30E_COOP_TRANSFER_STATE_FRESH 0u       /* attempt provisioned, not yet published */
#define C30E_COOP_TRANSFER_STATE_PUBLISHED 1u   /* successful production, evidence published */
#define C30E_COOP_TRANSFER_STATE_INVALIDATED 2u /* failed/incomplete production; prior evidence invalid */

/* Supervisor-provisioned bounded transfer channel with a modeled inherited
 * descriptor. The producer writes only into `storage` (bounded by `capacity`);
 * it never selects a filesystem destination. */
typedef struct {
    uint8_t *storage;      /* supervisor-provisioned bounded storage */
    size_t capacity;       /* provisioned capacity in bytes (bounded) */
    uint64_t descriptor_id;/* modeled inherited-descriptor token */
    uint64_t attempt_id;   /* attempt-specific identity bound by the supervisor */
    uint32_t state;        /* C30E_COOP_TRANSFER_STATE_* */
    uint32_t supervisor_completion_observed; /* supervisor-observed completion evidence */
} c30e_coop_transfer_channel;

typedef enum {
    C30E_COOP_TRANSFER_OK = 0,
    C30E_COOP_TRANSFER_INVALID_ARGS = 1,
    C30E_COOP_TRANSFER_CAPACITY_INSUFFICIENT = 2,
    C30E_COOP_TRANSFER_AGGREGATE_EXCEEDED = 3,
    C30E_COOP_TRANSFER_EXPORT_FAILED = 4,
    C30E_COOP_TRANSFER_NOT_FINALIZED = 5,
    C30E_COOP_TRANSFER_ATTEMPT_REUSED = 6,      /* attempt already consumed/published */
    C30E_COOP_TRANSFER_LIFECYCLE_INVALID = 7    /* channel not in a publishable state */
} c30e_coop_transfer_status;

/* Receiver-side rejection reasons (independent acceptance authority). */
typedef enum {
    C30E_COOP_TRANSFER_REJECT_NONE = 0,
    C30E_COOP_TRANSFER_REJECT_BAD_MAGIC = 1,
    C30E_COOP_TRANSFER_REJECT_BAD_VERSION = 2,
    C30E_COOP_TRANSFER_REJECT_BAD_ROLE = 3,
    C30E_COOP_TRANSFER_REJECT_ATTEMPT_MISMATCH = 4,
    C30E_COOP_TRANSFER_REJECT_DESCRIPTOR_MISMATCH = 5,
    C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS = 6,
    C30E_COOP_TRANSFER_REJECT_TOTAL_SIZE_MISMATCH = 7,
    C30E_COOP_TRANSFER_REJECT_AGGREGATE_EXCEEDED = 8,
    C30E_COOP_TRANSFER_REJECT_PUBLICATION_INCOMPLETE = 9,
    C30E_COOP_TRANSFER_REJECT_PRODUCER_FAILED = 10,
    C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED = 11,
    C30E_COOP_TRANSFER_REJECT_SECTION_INCONSISTENT = 12,
    C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH = 13,
    C30E_COOP_TRANSFER_REJECT_ABI_INCOMPATIBLE = 14,
    C30E_COOP_TRANSFER_REJECT_HEADER_SIZE_MISMATCH = 15,
    C30E_COOP_TRANSFER_REJECT_FINAL_SNAPSHOT_UNAVAILABLE = 16,
    C30E_COOP_TRANSFER_REJECT_LIFECYCLE_INVALID = 17,
    C30E_COOP_TRANSFER_REJECT_COMPLETION_NOT_OBSERVED = 18
} c30e_coop_transfer_reject;

/* Receiver verdict. Distinguishes format compatibility, transfer integrity,
 * attempt binding, provenance, producer completion and capture completeness.
 * Acceptance never establishes capture completeness. */
typedef struct {
    int accepted;
    int format_compatible;         /* role/version/magic + blob header format */
    int transfer_integrity_ok;     /* checksum + lengths + publication */
    int attempt_binding_ok;        /* attempt_id + descriptor_id binding */
    int provenance_ok;             /* format + attempt binding + lifecycle */
    int export_success;            /* producer_status == export OK */
    int producer_completion_observed; /* supervisor-observed completion evidence */
    int abi_compatible;            /* logical-record ABI compatibility */
    int capture_completeness_established; /* always 0 (transfer does not establish it) */
    uint32_t reject_reason;
    uint64_t observed_total_size;
    uint64_t observed_blob_size;
    uint64_t observed_event_count;
} c30e_coop_transfer_verdict;

/* Resource accounting: checked aggregate reconciliation. Returns false on
 * overflow. `provisioned_transfer_storage` is counted once (shared storage);
 * `mapping_overhead` and `owned_copy_bytes` are additional receiver-owned
 * copies. All intermediate arithmetic is checked. */
bool c30e_coop_transfer_aggregate_within_ceiling(
    uint64_t capture_aggregate_bound,
    uint64_t provisioned_transfer_storage,
    uint64_t mapping_overhead,
    uint64_t owned_copy_bytes,
    uint64_t *out_aggregate);

/* Producer: export genuine finalized evidence into the supervisor-provisioned
 * bounded channel storage and write the transfer header. Reconciles the
 * aggregate BEFORE any storage write. The producer never chooses a filesystem
 * destination. On any failure the channel is INVALIDATED (prior evidence is
 * no longer acceptable) and nothing is published. Returns non-OK without
 * publishing on any failure. */
c30e_coop_transfer_status c30e_coop_transfer_produce(
    c30e_coop_transfer_channel *channel,
    const c30e_cctv_evidence *evidence);

/* Receiver: INDEPENDENT acceptance verification. Verifies format, attempt and
 * descriptor binding, declared lengths vs actual storage bounds, aggregate
 * reconciliation (again, before accepting), final publication state, lifecycle,
 * producer completion evidence, section/event consistency, finalized-evidence
 * conditions, logical-record ABI and transfer integrity. A producer completion
 * marker alone is never sufficient. Does NOT establish capture completeness.
 * `owned_copy_bytes` accounts for additional receiver-owned copies. */
c30e_coop_transfer_status c30e_coop_transfer_accept(
    const c30e_coop_transfer_channel *channel,
    c30e_coop_transfer_verdict *verdict,
    uint64_t owned_copy_bytes);

const char *c30e_coop_transfer_status_name(c30e_coop_transfer_status status);
const char *c30e_coop_transfer_reject_name(c30e_coop_transfer_reject reason);

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_COOPERATIVE_TRANSFER_H */
