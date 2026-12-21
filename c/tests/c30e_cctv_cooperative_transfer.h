#ifndef C30E_CCTV_COOPERATIVE_TRANSFER_H
#define C30E_CCTV_COOPERATIVE_TRANSFER_H

/*
 * E3B1C-F03B — Bounded cooperative evidence transfer PROTOTYPE (test-side).
 *
 * Builds upon the ACCEPTED cooperative exporter
 * (c30e_cctv_cooperative_export.[ch]). This is the smallest test-side
 * transport: a supervisor-provisioned bounded storage channel with a modeled
 * inherited descriptor. It is NOT a general-purpose transport framework, and
 * it does NOT modify production capture, recorder, schema, engine, frozen
 * validator, historical extraction or debugger interfaces.
 *
 * MODEL AND HONEST LIMITATIONS
 *   - The "inherited descriptor" is MODELED as an opaque bounded-storage
 *     channel (descriptor_id token + supervisor-provisioned buffer). The
 *     producer never chooses a filesystem destination; the storage is
 *     supervisor-provided. In a future cross-process implementation the
 *     descriptor maps to an inherited fd (memfd/mmap) over the same bounded
 *     storage; this prototype is descriptor-agnostic and qualified
 *     IN-PROCESS only.
 *   - NO cross-process qualification is claimed from this in-process
 *     simulation. Cross-process transfer requires a bounded direct-child
 *     fixture with demonstrated birth-bound ownership and bounded cleanup
 *     safety; that precondition is NOT established within this assignment's
 *     boundaries (no debugger, no numeric-PID signalling, no forced
 *     termination, no deliberate hanging fixtures). The precise blocker is
 *     reported in the working record.
 *   - The integrity checksum is a bounded non-cryptographic FNV-1a-64 over the
 *     blob: it detects transfer corruption/truncation. It is NOT provenance
 *     authentication and NOT a security primitive.
 *   - Transfer acceptance establishes TRANSFER INTEGRITY and ATTEMPT-BOUND
 *     PROVENANCE and LOGICAL-RECORD ABI COMPATIBILITY. It does NOT establish
 *     capture completeness; the conservative frozen-validator interpretation
 *     is preserved (completeness stays unestablished).
 *   - A producer-written completion marker alone NEVER establishes successful
 *     transfer: the receiver independently verifies role/version, attempt
 *     identity, declared lengths vs actual storage bounds, section/event
 *     consistency, transfer integrity and final publication state.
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
 *   storage and is therefore not added on top (no double-count). The 965-event
 *   bound, 512-byte records, single producer and existing capture limits are
 *   preserved.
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
#define C30E_COOP_TRANSFER_FORMAT_VERSION 1u
#define C30E_COOP_TRANSFER_ROLE 2u

/* Modeled alignment/mapping overhead for a future cross-process (mmap/fd)
 * implementation. Accounted in the aggregate even though this in-process
 * prototype uses a plain bounded buffer, so the accounting reflects the
 * transport's real mapping/alignment cost. */
#define C30E_COOP_TRANSFER_OVERHEAD_BYTES 4096u

/* Fixed transport-metadata header (72 bytes, explicit fixed-width fields).
 * Copied as a whole via bounded memcpy at provisioned-storage offset 0; never
 * accessed through an unaligned typed pointer. */
typedef struct {
    uint8_t magic[8];              /* C30E_COOP_TRANSFER_MAGIC */
    uint32_t format_version;       /* C30E_COOP_TRANSFER_FORMAT_VERSION */
    uint32_t role;                 /* C30E_COOP_TRANSFER_ROLE */
    uint64_t attempt_id;           /* attempt-specific identity */
    uint64_t declared_blob_size;   /* declared cooperative-blob byte size */
    uint64_t declared_total_size;  /* declared header + blob total */
    uint64_t capture_aggregate_bound; /* capture-side recorded allocation bound */
    uint32_t producer_status;      /* producer completion outcome (export status) */
    uint32_t reserved0;
    uint64_t integrity_checksum;   /* FNV-1a-64 over the blob bytes */
    uint32_t publication_marker;   /* final publication state (set last) */
    uint32_t reserved1;
} c30e_coop_transfer_header;

_Static_assert(sizeof(c30e_coop_transfer_header) == 72,
               "transfer header must remain 72 bytes");

/* Supervisor-provisioned bounded transfer channel with a modeled inherited
 * descriptor. The producer writes only into `storage` (bounded by `capacity`);
 * it never selects a filesystem destination. */
typedef struct {
    uint8_t *storage;      /* supervisor-provisioned bounded storage */
    size_t capacity;       /* provisioned capacity in bytes (bounded) */
    uint64_t descriptor_id;/* modeled inherited-descriptor token */
    uint64_t attempt_id;   /* attempt-specific identity bound by the supervisor */
} c30e_coop_transfer_channel;

typedef enum {
    C30E_COOP_TRANSFER_OK = 0,
    C30E_COOP_TRANSFER_INVALID_ARGS = 1,
    C30E_COOP_TRANSFER_CAPACITY_INSUFFICIENT = 2, /* provisioned storage too small */
    C30E_COOP_TRANSFER_AGGREGATE_EXCEEDED = 3,    /* 64 MiB ceiling breach/overflow */
    C30E_COOP_TRANSFER_EXPORT_FAILED = 4,         /* underlying exporter refused */
    C30E_COOP_TRANSFER_NOT_FINALIZED = 5          /* evidence not finalized */
} c30e_coop_transfer_status;

/* Receiver-side rejection reasons (independent acceptance authority). */
typedef enum {
    C30E_COOP_TRANSFER_REJECT_NONE = 0,
    C30E_COOP_TRANSFER_REJECT_BAD_MAGIC = 1,
    C30E_COOP_TRANSFER_REJECT_BAD_VERSION = 2,
    C30E_COOP_TRANSFER_REJECT_BAD_ROLE = 3,
    C30E_COOP_TRANSFER_REJECT_ATTEMPT_MISMATCH = 4,   /* stale/mismatched identity */
    C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS = 5,
    C30E_COOP_TRANSFER_REJECT_AGGREGATE_EXCEEDED = 6,
    C30E_COOP_TRANSFER_REJECT_PUBLICATION_INCOMPLETE = 7,
    C30E_COOP_TRANSFER_REJECT_PRODUCER_FAILED = 8,
    C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED = 9,     /* bad blob magic/size */
    C30E_COOP_TRANSFER_REJECT_SECTION_INCONSISTENT = 10,
    C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH = 11, /* transfer integrity */
    C30E_COOP_TRANSFER_REJECT_ABI_INCOMPATIBLE = 12
} c30e_coop_transfer_reject;

/* Receiver verdict. Distinguishes transfer integrity, provenance and capture
 * completeness; acceptance never establishes capture completeness. */
typedef struct {
    int accepted;
    int transfer_integrity_ok;          /* checksum + lengths + publication */
    int provenance_ok;                  /* role/version + attempt binding */
    int abi_compatible;                 /* logical-record ABI compatibility */
    int capture_completeness_established; /* always 0 (transfer does not establish it) */
    uint32_t reject_reason;
    uint64_t observed_total_size;
    uint64_t observed_blob_size;
    uint64_t observed_event_count;
} c30e_coop_transfer_verdict;

/* Resource accounting: checked aggregate reconciliation. Returns false on
 * overflow. `provisioned_transfer_storage` is counted once (shared storage);
 * `owned_copy_bytes` accounts for additional receiver-owned copies. */
bool c30e_coop_transfer_aggregate_within_ceiling(
    uint64_t capture_aggregate_bound,
    uint64_t provisioned_transfer_storage,
    uint64_t owned_copy_bytes,
    uint64_t *out_aggregate);

/* Producer: export genuine finalized evidence into the supervisor-provisioned
 * bounded channel storage and write the transfer header. Reconciles the
 * aggregate BEFORE any storage write. The producer never chooses a filesystem
 * destination. Returns non-OK without publishing on any failure. */
c30e_coop_transfer_status c30e_coop_transfer_produce(
    c30e_coop_transfer_channel *channel,
    const c30e_cctv_evidence *evidence);

/* Receiver: INDEPENDENT acceptance verification. Verifies role/version,
 * attempt identity, declared lengths vs actual storage bounds, aggregate
 * reconciliation (again, before accepting), final publication state, producer
 * completion outcome, section/event consistency, logical-record ABI and
 * transfer integrity. A producer completion marker alone is never sufficient.
 * Does NOT establish capture completeness. */
c30e_coop_transfer_status c30e_coop_transfer_accept(
    const c30e_coop_transfer_channel *channel,
    c30e_coop_transfer_verdict *verdict);

const char *c30e_coop_transfer_status_name(c30e_coop_transfer_status status);
const char *c30e_coop_transfer_reject_name(c30e_coop_transfer_reject reason);

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_COOPERATIVE_TRANSFER_H */