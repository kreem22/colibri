/*
 * E3B1C-F03A — Debugger-free cooperative evidence export PROTOTYPE (test-side).
 * See c30e_cctv_cooperative_export.h for purpose, scope and honest limits.
 *
 * Implementation notes:
 *   - Pure in-memory bounded computation. No allocation, no I/O, no threads,
 *     no subprocesses, no debugger, no signals.
 *   - All size arithmetic is checked (no overflow, no wraparound).
 *   - All writes are bounded by the pre-validated caller capacity; the blob
 *     is written only after every validation and the capacity check succeed,
 *     so a failure can never publish a partial successful blob.
 *   - The pointer-containing c30e_cctv_evidence structure is never copied as
 *     a whole. Only pointer-free value members (manifest, stats, scope) and
 *     the separately allocated 512-byte event records are copied, plus the
 *     explicit scalar metadata block. No process address is ever stored.
 *   - Evidence is treated as strictly const: it is read, never mutated,
 *     freed or retained. Ownership of the evidence and its events array stays
 *     with the caller (the accepted release boundary frees them).
 */
#include "c30e_cctv_cooperative_export.h"

#include <string.h>

/* Compile-time ABI guards: the prototype's bounds are only meaningful if the
 * accepted record size and budget constants hold. F02 (E3B1C-F03AR1) requires
 * asserting the ACTUAL sizeof(c30e_cctv_event), not only the maximum event-size
 * constant: the source extent reconciliation below is only sound if the real
 * record type is exactly the 512-byte bound the capture allocates. */
_Static_assert(C30E_CCTV_MAX_EVENT_SIZE == 512,
               "event record size must remain 512 bytes");
_Static_assert(sizeof(c30e_cctv_event) == C30E_CCTV_MAX_EVENT_SIZE,
               "actual event record type must equal the 512-byte bound");
_Static_assert(C30E_COOP_EVENT_RECORD_BYTES == sizeof(c30e_cctv_event),
               "prototype event record size must equal the actual record type");
_Static_assert(C30E_COOP_MAX_EVENTS == 965u,
               "accepted event bound must remain 965 (805 lifecycle + 160 GPU)");

/* ---- Scalar metadata block layout (explicit, fixed, field-by-field) ----
 * quality_status u32
 * 7 quality flags u8 + 1 reserved u8
 * 9 allocation/counter u64 (events_drained .. evidence_allocation_bytes)
 * collect_calls u32, cleanup_error_mask u32
 * request_sequence u64
 * forward_id u32 + reserved u32
 * task_id u64
 * capture_id[16], snapshot_run_id[16]
 */
#define COOP_SCALARS_SIZE                                          \
    (4u + 8u + 9u * 8u + 4u + 4u + 8u + 4u + 4u + 8u + 16u + 16u)  /* = 148 */

_Static_assert(COOP_SCALARS_SIZE == 148u, "scalar block size mismatch");
_Static_assert(COOP_SCALARS_SIZE == C30E_COOP_BLOB_SCALARS_SIZE,
               "public blob scalar-block size must match the exporter layout");

/* ---- checked arithmetic (same pattern as the accepted capture adapter) ---- */
static bool coop_checked_add_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a > UINT64_MAX - b) return false;
    *out = a + b;
    return true;
}

static bool coop_checked_mul_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a != 0 && b > UINT64_MAX / a) return false;
    *out = a * b;
    return true;
}

/* ---- bounded field writers/readers (memcpy at explicit offsets) ---- */
static void coop_put_u8(uint8_t *dst, size_t off, uint8_t v) {
    memcpy(dst + off, &v, 1);
}
static void coop_put_u32(uint8_t *dst, size_t off, uint32_t v) {
    memcpy(dst + off, &v, sizeof v);
}
static void coop_put_u64(uint8_t *dst, size_t off, uint64_t v) {
    memcpy(dst + off, &v, sizeof v);
}
/* The prototype is write-only (export); readers are the consumer's concern.
 * Controls read the blob through the exposed layout and direct memcpy. */

/* ---- internal validation shared by required_bytes / layout / export ---- */
static bool coop_validate_evidence(const c30e_cctv_evidence *evidence,
                                   c30e_coop_export_status *refusal) {
    *refusal = C30E_COOP_EXPORT_OK;
    if (!evidence) {
        *refusal = C30E_COOP_EXPORT_INVALID_ARGS;
        return false;
    }
    if (evidence->version != C30E_COOP_EXPECTED_EVIDENCE_VERSION) {
        *refusal = C30E_COOP_EXPORT_NOT_FINALIZED;
        return false;
    }
    if (!evidence->final_snapshot_available) {
        *refusal = C30E_COOP_EXPORT_NOT_FINALIZED;
        return false;
    }
    if (evidence->event_count > C30E_COOP_MAX_EVENTS) {
        *refusal = C30E_COOP_EXPORT_OVERFLOW_REFUSED;
        return false;
    }
    if (evidence->event_count > 0 && !evidence->events) {
        *refusal = C30E_COOP_EXPORT_MALFORMED_EVIDENCE;
        return false;
    }
    /* F02 (E3B1C-F03AR1): source-grounded extent and evidence consistency,
     * derived from the accepted capture implementation BEFORE any event record
     * is copied. In the genuine capture, finalize sets BOTH
     *   ev->events_drained = ctx->sink.count   and
     *   ev->event_count    = ctx->sink.count,
     * so they are always equal; and the sink event array is allocated as
     *   calloc(sink_capacity, sizeof(c30e_cctv_event))
     * with sink_allocation_bytes = sink_capacity * sizeof(c30e_cctv_event),
     * so the recorded extent always backs every drained record. These
     * relationships hold under loss conditions too (overflow/discard change
     * stats, not the sink.count identity or the allocated extent). A claimed
     * event_count that exceeds events_drained, or a recorded sink extent too
     * small to back event_count records, is refused. This is a metadata
     * consistency guard, NOT a proof that an arbitrary C pointer is valid
     * (see the trusted-caller preconditions in the header). */
    if (evidence->event_count != evidence->events_drained) {
        *refusal = C30E_COOP_EXPORT_EVIDENCE_INCONSISTENT;
        return false;
    }
    uint64_t needed_extent = 0;
    if (!coop_checked_mul_u64(evidence->event_count,
                              (uint64_t)sizeof(c30e_cctv_event),
                              &needed_extent)) {
        *refusal = C30E_COOP_EXPORT_EVIDENCE_INCONSISTENT;
        return false;
    }
    if (needed_extent > evidence->sink_allocation_bytes) {
        *refusal = C30E_COOP_EXPORT_EVIDENCE_INCONSISTENT;
        return false;
    }
    return true;
}

static bool coop_compute_layout(const c30e_cctv_evidence *evidence,
                                c30e_coop_layout *out) {
    c30e_coop_export_status refusal;
    if (!coop_validate_evidence(evidence, &refusal)) return false;

    uint64_t events_bytes = 0;
    uint64_t total = 0;
    uint64_t off = 0;

    /* header */
    out->header_offset = 0;
    off = C30E_COOP_HEADER_SIZE;
    /* scalars */
    out->scalars_offset = off;
    out->scalars_size = COOP_SCALARS_SIZE;
    if (!coop_checked_add_u64(off, out->scalars_size, &off)) return false;
    /* manifest (pointer-free value struct) */
    out->manifest_offset = off;
    out->manifest_size = sizeof(c30e_cctv_run_manifest);
    if (!coop_checked_add_u64(off, out->manifest_size, &off)) return false;
    /* stats */
    out->stats_offset = off;
    out->stats_size = sizeof(c30e_cctv_stats);
    if (!coop_checked_add_u64(off, out->stats_size, &off)) return false;
    /* scope */
    out->scope_offset = off;
    out->scope_size = sizeof(c30e_cctv_capture_scope);
    if (!coop_checked_add_u64(off, out->scope_size, &off)) return false;
    /* events: event_count x 512, checked */
    out->events_offset = off;
    out->event_record_size = C30E_COOP_EVENT_RECORD_BYTES;
    out->event_count = evidence->event_count;
    if (!coop_checked_mul_u64(out->event_count, out->event_record_size,
                              &events_bytes))
        return false;
    if (!coop_checked_add_u64(off, events_bytes, &total)) return false;
    out->total_size = total;
    return true;
}

bool c30e_coop_export_required_bytes(const c30e_cctv_evidence *evidence,
                                     uint64_t *out_bytes) {
    if (!evidence || !out_bytes) return false;
    c30e_coop_layout layout;
    if (!coop_compute_layout(evidence, &layout)) return false;
    *out_bytes = layout.total_size;
    return true;
}

bool c30e_coop_export_layout(const c30e_cctv_evidence *evidence,
                             c30e_coop_layout *out_layout) {
    if (!evidence || !out_layout) return false;
    return coop_compute_layout(evidence, out_layout);
}

static void coop_write_scalars(uint8_t *dst, size_t off,
                               const c30e_cctv_evidence *ev) {
    size_t c = off;
    coop_put_u32(dst, c, (uint32_t)ev->quality_status);
    c += 4;
    coop_put_u8(dst, c, ev->final_snapshot_available);
    coop_put_u8(dst, c + 1, ev->abandoned);
    coop_put_u8(dst, c + 2, ev->emission_loss);
    coop_put_u8(dst, c + 3, ev->collection_failure);
    coop_put_u8(dst, c + 4, ev->sink_overflow);
    coop_put_u8(dst, c + 5, ev->discarded_events);
    coop_put_u8(dst, c + 6, ev->cleanup_failed);
    coop_put_u8(dst, c + 7, 0); /* reserved */
    c += 8;
    coop_put_u64(dst, c, ev->events_drained);
    coop_put_u64(dst, c + 8, ev->emission_attempts);
    coop_put_u64(dst, c + 16, ev->emission_refusals);
    coop_put_u64(dst, c + 24, ev->aggregate_allocation_bound);
    coop_put_u64(dst, c + 32, ev->recorder_allocation_limit);
    coop_put_u64(dst, c + 40, ev->recorder_allocated_bytes);
    coop_put_u64(dst, c + 48, ev->sink_allocation_bytes);
    coop_put_u64(dst, c + 56, ev->context_allocation_bytes);
    coop_put_u64(dst, c + 64, ev->evidence_allocation_bytes);
    c += 72;
    coop_put_u32(dst, c, ev->collect_calls);
    coop_put_u32(dst, c + 4, ev->cleanup_error_mask);
    c += 8;
    coop_put_u64(dst, c, ev->request_sequence);
    c += 8;
    coop_put_u32(dst, c, ev->forward_id);
    coop_put_u32(dst, c + 4, 0); /* reserved */
    c += 8;
    coop_put_u64(dst, c, ev->task_id);
    c += 8;
    memcpy(dst + c, ev->capture_id, sizeof(ev->capture_id));
    c += sizeof(ev->capture_id);
    memcpy(dst + c, ev->snapshot_run_id, sizeof(ev->snapshot_run_id));
    /* c advances by 16; scalar block complete at off + COOP_SCALARS_SIZE */
}

c30e_coop_export_status c30e_coop_export_finalize_evidence(
    const c30e_cctv_evidence *evidence, c30e_coop_storage *storage) {
    if (!storage) return C30E_COOP_EXPORT_INVALID_ARGS;
    /* Always reset the publication marker first: success is published only by
     * setting `written` to the total size after every section is written. */
    storage->written = 0;

    c30e_coop_export_status refusal = C30E_COOP_EXPORT_OK;
    if (!coop_validate_evidence(evidence, &refusal)) return refusal;

    if (!storage->buffer) return C30E_COOP_EXPORT_INVALID_ARGS;
    if (storage->capacity == 0) return C30E_COOP_EXPORT_INVALID_ARGS;

    c30e_coop_layout layout;
    if (!coop_compute_layout(evidence, &layout)) {
        /* Layout failure after validation is an internal inconsistency. */
        return C30E_COOP_EXPORT_FAILED;
    }

    /* Capacity check BEFORE any write: insufficient capacity publishes
     * nothing (all-or-nothing). */
    if (layout.total_size > (uint64_t)storage->capacity) {
        return C30E_COOP_EXPORT_CAPACITY_INSUFFICIENT;
    }

    /* F01 residual (E3B1C-F03B): enforce the single 64 MiB aggregate ceiling
     * with checked arithmetic BEFORE any destination write. The accounting uses
     * the ACTUAL PROVISIONED TRANSFER STORAGE (storage->capacity — the full
     * bounded storage the caller provisioned for the transfer), NOT merely the
     * serialized bytes eventually written (layout.total_size). Provisioning
     * slack beyond the serialized blob is real allocated storage and must be
     * accounted: with bound = ceiling - total_size and capacity = total_size+1,
     * the true aggregate is ceiling+1 and must be refused. A breach of the
     * ceiling, or an overflow of the accounting arithmetic, is refused and
     * publishes nothing. The single 64 MiB ceiling is preserved. */
    uint64_t aggregate_total = 0;
    if (!coop_checked_add_u64(evidence->aggregate_allocation_bound,
                              (uint64_t)storage->capacity, &aggregate_total) ||
        aggregate_total > C30E_COOP_AGGREGATE_CEILING_BYTES) {
        return C30E_COOP_EXPORT_AGGREGATE_EXCEEDED;
    }

    uint8_t *dst = storage->buffer;

    /* --- header --- */
    size_t h = 0;
    memcpy(dst + h, C30E_COOP_MAGIC, C30E_COOP_MAGIC_LEN);
    h += C30E_COOP_MAGIC_LEN;
    coop_put_u32(dst, h, C30E_COOP_FORMAT_VERSION);
    h += 4;
    coop_put_u32(dst, h, C30E_COOP_ROLE);
    h += 4;
    coop_put_u32(dst, h, C30E_COOP_HEADER_SIZE);
    h += 4;
    coop_put_u64(dst, h, layout.total_size);
    h += 8;
    coop_put_u64(dst, h, layout.event_count);
    h += 8;
    coop_put_u32(dst, h, evidence->version);
    h += 4;
    coop_put_u32(dst, h, 0); /* reserved */
    h += 4;
    /* pad header to C30E_COOP_HEADER_SIZE with zeros */
    memset(dst + h, 0, C30E_COOP_HEADER_SIZE - h);

    /* --- scalar metadata block --- */
    coop_write_scalars(dst, layout.scalars_offset, evidence);

    /* --- pointer-free value sections (manifest, stats, scope) --- */
    memcpy(dst + layout.manifest_offset, &evidence->manifest,
           layout.manifest_size);
    memcpy(dst + layout.stats_offset, &evidence->final_stats,
           layout.stats_size);
    memcpy(dst + layout.scope_offset, &evidence->scope, layout.scope_size);

    /* --- event records: copied individually, bounded, checked --- */
    for (uint64_t i = 0; i < layout.event_count; i++) {
        uint64_t src_off = i * C30E_COOP_EVENT_RECORD_BYTES;
        uint64_t dst_off = layout.events_offset + src_off;
        memcpy(dst + dst_off,
               (const uint8_t *)&evidence->events[i],
               C30E_COOP_EVENT_RECORD_BYTES);
    }

    /* Publish success only after every section is written. */
    storage->written = (size_t)layout.total_size;
    return C30E_COOP_EXPORT_OK;
}

const char *c30e_coop_export_status_name(c30e_coop_export_status status) {
    switch (status) {
        case C30E_COOP_EXPORT_OK: return "ok";
        case C30E_COOP_EXPORT_INVALID_ARGS: return "invalid_args";
        case C30E_COOP_EXPORT_NOT_FINALIZED: return "not_finalized";
        case C30E_COOP_EXPORT_MALFORMED_EVIDENCE: return "malformed_evidence";
        case C30E_COOP_EXPORT_CAPACITY_INSUFFICIENT: return "capacity_insufficient";
        case C30E_COOP_EXPORT_OVERFLOW_REFUSED: return "overflow_refused";
        case C30E_COOP_EXPORT_FAILED: return "failed";
        case C30E_COOP_EXPORT_AGGREGATE_EXCEEDED: return "aggregate_exceeded";
        case C30E_COOP_EXPORT_EVIDENCE_INCONSISTENT: return "evidence_inconsistent";
        default: return "unknown";
    }
}