/*
 * E3B1C-F03B — Bounded cooperative evidence transfer PROTOTYPE (test-side).
 * See c30e_cctv_cooperative_transfer.h for purpose, model and honest limits.
 *
 * Implementation notes:
 *   - Builds on the ACCEPTED cooperative exporter; does not reimplement it.
 *   - Pure in-memory bounded computation. No allocation, no I/O, no threads,
 *     no subprocesses, no debugger, no signals, no filesystem destination.
 *   - The transfer header is copied as a whole via bounded memcpy at provisioned
 *     storage offset 0 (aligned); blob sections are decoded via bounded memcpy
     *   into aligned locals (alignment-safe, per the F03AR1 correction).
 *   - All size arithmetic is checked; the aggregate 64 MiB ceiling is reconciled
 *     BEFORE any storage write (producer) and again BEFORE accepting (receiver).
 *   - The integrity checksum is a bounded non-cryptographic FNV-1a-64 over the
 *     blob: transfer corruption/truncation detection only, NOT provenance
 *     authentication.
 */
#include "c30e_cctv_cooperative_transfer.h"

#include <string.h>

/* ---- checked arithmetic (same pattern as the accepted capture/exporter) ---- */
static bool coop_t_checked_add_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a > UINT64_MAX - b) return false;
    *out = a + b;
    return true;
}
static bool coop_t_checked_mul_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a != 0 && b > UINT64_MAX / a) return false;
    *out = a * b;
    return true;
}

/* ---- bounded alignment-safe blob field readers (memcpy at explicit offsets) ---- */
static uint64_t coop_t_get_u64(const uint8_t *src, size_t off) {
    uint64_t v;
    memcpy(&v, src + off, sizeof v);
    return v;
}
static uint32_t coop_t_get_u32(const uint8_t *src, size_t off) {
    uint32_t v;
    memcpy(&v, src + off, sizeof v);
    return v;
}

/* ---- bounded non-cryptographic integrity checksum (FNV-1a-64) ---- */
static uint64_t coop_t_checksum(const uint8_t *data, size_t len) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint64_t)data[i];
        h *= 0x100000001b3ULL;
    }
    return h;
}

bool c30e_coop_transfer_aggregate_within_ceiling(
    uint64_t capture_aggregate_bound,
    uint64_t provisioned_transfer_storage,
    uint64_t owned_copy_bytes,
    uint64_t *out_aggregate) {
    uint64_t sum = 0;
    if (!coop_t_checked_add_u64(capture_aggregate_bound,
                                provisioned_transfer_storage, &sum))
        return false;
    if (!coop_t_checked_add_u64(sum, owned_copy_bytes, &sum))
        return false;
    if (out_aggregate) *out_aggregate = sum;
    return sum <= C30E_COOP_AGGREGATE_CEILING_BYTES;
}

c30e_coop_transfer_status c30e_coop_transfer_produce(
    c30e_coop_transfer_channel *channel,
    const c30e_cctv_evidence *evidence) {
    if (!channel || !channel->storage || channel->capacity == 0)
        return C30E_COOP_TRANSFER_INVALID_ARGS;
    if (!evidence)
        return C30E_COOP_TRANSFER_INVALID_ARGS;

    /* Distinguish non-finalized evidence before computing sizes. */
    if (evidence->version != C30E_COOP_EXPECTED_EVIDENCE_VERSION ||
        !evidence->final_snapshot_available)
        return C30E_COOP_TRANSFER_NOT_FINALIZED;

    /* Blob size via the accepted exporter's checked arithmetic. */
    uint64_t blob_total = 0;
    if (!c30e_coop_export_required_bytes(evidence, &blob_total))
        return C30E_COOP_TRANSFER_EXPORT_FAILED;

    uint64_t transfer_total = 0;
    if (!coop_t_checked_add_u64((uint64_t)sizeof(c30e_coop_transfer_header),
                                blob_total, &transfer_total))
        return C30E_COOP_TRANSFER_EXPORT_FAILED;

    /* Capacity: provisioned storage must hold header + blob. */
    if (transfer_total > (uint64_t)channel->capacity)
        return C30E_COOP_TRANSFER_CAPACITY_INSUFFICIENT;

    /* Resource/aggregate reconciliation BEFORE any storage write:
     * capture bound + provisioned transfer storage + modeled mapping overhead
     * <= 64 MiB. The producer holds no additional owned copy (the receiver's
     * independent copy, if any, is accounted at accept time). */
    uint64_t aggregate = 0;
    if (!c30e_coop_transfer_aggregate_within_ceiling(
            evidence->aggregate_allocation_bound,
            (uint64_t)channel->capacity,
            C30E_COOP_TRANSFER_OVERHEAD_BYTES, &aggregate))
        return C30E_COOP_TRANSFER_AGGREGATE_EXCEEDED;

    /* Export the blob into provisioned storage AFTER the header region, using
     * the accepted exporter (which re-validates extent/consistency and its own
     * aggregate against the blob-storage capacity). */
    c30e_coop_storage blob_storage;
    blob_storage.buffer = channel->storage + sizeof(c30e_coop_transfer_header);
    blob_storage.capacity = channel->capacity - sizeof(c30e_coop_transfer_header);
    blob_storage.written = 0;
    c30e_coop_export_status est =
        c30e_coop_export_finalize_evidence(evidence, &blob_storage);
    if (est != C30E_COOP_EXPORT_OK ||
        blob_storage.written != (size_t)blob_total)
        return C30E_COOP_TRANSFER_EXPORT_FAILED;

    /* Transfer integrity over the blob bytes. */
    uint64_t checksum = coop_t_checksum(blob_storage.buffer,
                                        (size_t)blob_total);

    /* Write the transport header (whole-struct bounded memcpy at offset 0).
     * The publication marker is set as part of this final header write, after
     * the blob is complete; the receiver still verifies everything independently. */
    c30e_coop_transfer_header hdr;
    memset(&hdr, 0, sizeof hdr);
    memcpy(hdr.magic, C30E_COOP_TRANSFER_MAGIC, C30E_COOP_TRANSFER_MAGIC_LEN);
    hdr.format_version = C30E_COOP_TRANSFER_FORMAT_VERSION;
    hdr.role = C30E_COOP_TRANSFER_ROLE;
    hdr.attempt_id = channel->attempt_id;
    hdr.declared_blob_size = blob_total;
    hdr.declared_total_size = transfer_total;
    hdr.capture_aggregate_bound = evidence->aggregate_allocation_bound;
    hdr.producer_status = (uint32_t)est; /* C30E_COOP_EXPORT_OK == 0 */
    hdr.integrity_checksum = checksum;
    hdr.publication_marker = 1;
    memcpy(channel->storage, &hdr, sizeof hdr);

    return C30E_COOP_TRANSFER_OK;
}

c30e_coop_transfer_status c30e_coop_transfer_accept(
    const c30e_coop_transfer_channel *channel,
    c30e_coop_transfer_verdict *verdict) {
    if (!verdict) return C30E_COOP_TRANSFER_INVALID_ARGS;
    memset(verdict, 0, sizeof *verdict);
    if (!channel || !channel->storage || channel->capacity == 0) {
        verdict->reject_reason = C30E_COOP_TRANSFER_REJECT_BAD_MAGIC;
        return C30E_COOP_TRANSFER_INVALID_ARGS;
    }
    if (channel->capacity < sizeof(c30e_coop_transfer_header)) {
        verdict->reject_reason = C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS;
        return C30E_COOP_TRANSFER_OK; /* executed; verdict carries the refusal */
    }

    /* Read the transport header (whole-struct bounded memcpy; aligned). */
    c30e_coop_transfer_header hdr;
    memcpy(&hdr, channel->storage, sizeof hdr);

    int provenance_ok = 1, integrity_ok = 1, abi_ok = 1;
    uint32_t reject = C30E_COOP_TRANSFER_REJECT_NONE;

    /* (1) Expected transfer role and version. */
    if (memcmp(hdr.magic, C30E_COOP_TRANSFER_MAGIC,
               C30E_COOP_TRANSFER_MAGIC_LEN) != 0) {
        reject = C30E_COOP_TRANSFER_REJECT_BAD_MAGIC;
        provenance_ok = 0;
    } else if (hdr.format_version != C30E_COOP_TRANSFER_FORMAT_VERSION) {
        reject = C30E_COOP_TRANSFER_REJECT_BAD_VERSION;
        provenance_ok = 0;
    } else if (hdr.role != C30E_COOP_TRANSFER_ROLE) {
        reject = C30E_COOP_TRANSFER_REJECT_BAD_ROLE;
        provenance_ok = 0;
    }

    /* (2) Attempt-specific identity (stale/mismatched attempt refused). */
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE &&
        hdr.attempt_id != channel->attempt_id) {
        reject = C30E_COOP_TRANSFER_REJECT_ATTEMPT_MISMATCH;
        provenance_ok = 0;
    }

    const uint8_t *blob = channel->storage + sizeof(hdr);
    size_t blob_avail = channel->capacity - sizeof(hdr);

    /* (3) Declared lengths vs actual storage bounds. */
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        if (hdr.declared_total_size > (uint64_t)channel->capacity ||
            hdr.declared_blob_size > (uint64_t)blob_avail) {
            reject = C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS;
            integrity_ok = 0;
        }
    }

    /* (4) Resource reconciliation AGAIN, before accepting evidence. */
    uint64_t aggregate = 0;
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        if (!c30e_coop_transfer_aggregate_within_ceiling(
                hdr.capture_aggregate_bound,
                (uint64_t)channel->capacity,
                C30E_COOP_TRANSFER_OVERHEAD_BYTES, &aggregate)) {
            reject = C30E_COOP_TRANSFER_REJECT_AGGREGATE_EXCEEDED;
            integrity_ok = 0;
        }
    }

    /* (5) Final publication state. */
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE &&
        hdr.publication_marker != 1) {
        reject = C30E_COOP_TRANSFER_REJECT_PUBLICATION_INCOMPLETE;
        integrity_ok = 0;
    }

    /* (6) Producer completion outcome. A marker alone is never sufficient;
     *     every check above and below is performed independently. */
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE &&
        hdr.producer_status != (uint32_t)C30E_COOP_EXPORT_OK) {
        reject = C30E_COOP_TRANSFER_REJECT_PRODUCER_FAILED;
        integrity_ok = 0;
    }

    /* (7) Blob structure, section/event consistency and ABI. */
    uint64_t event_count = 0;
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        if (hdr.declared_blob_size < C30E_COOP_HEADER_SIZE ||
            hdr.declared_blob_size > (uint64_t)blob_avail) {
            reject = C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED;
            abi_ok = 0;
        } else {
            uint32_t blob_format = coop_t_get_u32(blob, 8);
            uint32_t blob_role = coop_t_get_u32(blob, 12);
            uint64_t blob_total = coop_t_get_u64(blob, 20);
            event_count = coop_t_get_u64(blob, 28);
            uint32_t evidence_version = coop_t_get_u32(blob, 36);
            if (memcmp(blob, C30E_COOP_MAGIC, C30E_COOP_MAGIC_LEN) != 0 ||
                blob_format != C30E_COOP_FORMAT_VERSION ||
                blob_role != C30E_COOP_ROLE) {
                reject = C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED;
                abi_ok = 0;
            } else if (blob_total != hdr.declared_blob_size) {
                reject = C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED;
                integrity_ok = 0;
            } else if (evidence_version != C30E_COOP_EXPECTED_EVIDENCE_VERSION) {
                reject = C30E_COOP_TRANSFER_REJECT_ABI_INCOMPATIBLE;
                abi_ok = 0;
            } else if (event_count > C30E_COOP_MAX_EVENTS) {
                reject = C30E_COOP_TRANSFER_REJECT_SECTION_INCONSISTENT;
                integrity_ok = 0;
            } else {
                /* Re-derive the expected blob total from event_count and the
                 * public section sizes (checked); must equal the declared total. */
                uint64_t off = C30E_COOP_HEADER_SIZE;
                off += C30E_COOP_BLOB_SCALARS_SIZE;
                off += sizeof(c30e_cctv_run_manifest);
                off += sizeof(c30e_cctv_stats);
                off += sizeof(c30e_cctv_capture_scope);
                uint64_t evbytes = 0, expected = 0;
                if (!coop_t_checked_mul_u64(event_count,
                                            C30E_COOP_EVENT_RECORD_BYTES,
                                            &evbytes) ||
                    !coop_t_checked_add_u64(off, evbytes, &expected) ||
                    expected != blob_total) {
                    reject = C30E_COOP_TRANSFER_REJECT_SECTION_INCONSISTENT;
                    integrity_ok = 0;
                } else {
                    /* Section/event consistency from the scalar block:
                     * events_drained == event_count, the recorded sink extent
                     * backs every claimed record, and the declared capture
                     * aggregate bound matches the blob's own scalar record
                     * (the header is not checksum-covered, so the receiver
                     * cross-checks it against the blob). */
                    uint64_t events_drained = coop_t_get_u64(
                        blob, C30E_COOP_BLOB_SCALARS_OFFSET +
                                  C30E_COOP_SCALARS_EVENTS_DRAINED_OFF);
                    uint64_t sink_extent = coop_t_get_u64(
                        blob, C30E_COOP_BLOB_SCALARS_OFFSET +
                                  C30E_COOP_SCALARS_SINK_ALLOC_BYTES_OFF);
                    uint64_t blob_agg_bound = coop_t_get_u64(
                        blob, C30E_COOP_BLOB_SCALARS_OFFSET +
                                  C30E_COOP_SCALARS_AGGREGATE_BOUND_OFF);
                    uint64_t needed = 0;
                    if (events_drained != event_count ||
                        blob_agg_bound != hdr.capture_aggregate_bound ||
                        !coop_t_checked_mul_u64(event_count,
                                                (uint64_t)sizeof(c30e_cctv_event),
                                                &needed) ||
                        needed > sink_extent) {
                        reject = C30E_COOP_TRANSFER_REJECT_SECTION_INCONSISTENT;
                        integrity_ok = 0;
                    }
                }
            }
        }
    }

    /* (8) Transfer integrity: recompute the checksum over the blob. */
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        uint64_t computed = coop_t_checksum(blob,
                                            (size_t)hdr.declared_blob_size);
        if (computed != hdr.integrity_checksum) {
            reject = C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH;
            integrity_ok = 0;
        }
    }

    /* (9) Logical-record ABI: manifest schema (alignment-safe memcpy decode). */
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE &&
        hdr.declared_blob_size >= C30E_COOP_BLOB_MANIFEST_OFFSET +
                                      sizeof(c30e_cctv_run_manifest)) {
        c30e_cctv_run_manifest manifest;
        memcpy(&manifest, blob + C30E_COOP_BLOB_MANIFEST_OFFSET,
               sizeof manifest);
        if (manifest.schema_version != C30E_CCTV_SCHEMA_VERSION) {
            reject = C30E_COOP_TRANSFER_REJECT_ABI_INCOMPATIBLE;
            abi_ok = 0;
        }
    }

    verdict->provenance_ok = provenance_ok;
    verdict->transfer_integrity_ok = integrity_ok;
    verdict->abi_compatible = abi_ok;
    /* Capture completeness is NEVER established by transfer. */
    verdict->capture_completeness_established = 0;
    verdict->reject_reason = reject;
    verdict->observed_total_size = hdr.declared_total_size;
    verdict->observed_blob_size = hdr.declared_blob_size;
    verdict->observed_event_count = event_count;
    verdict->accepted = (reject == C30E_COOP_TRANSFER_REJECT_NONE) ? 1 : 0;
    return C30E_COOP_TRANSFER_OK; /* API executed; verdict carries the result */
}

const char *c30e_coop_transfer_status_name(c30e_coop_transfer_status status) {
    switch (status) {
        case C30E_COOP_TRANSFER_OK: return "ok";
        case C30E_COOP_TRANSFER_INVALID_ARGS: return "invalid_args";
        case C30E_COOP_TRANSFER_CAPACITY_INSUFFICIENT: return "capacity_insufficient";
        case C30E_COOP_TRANSFER_AGGREGATE_EXCEEDED: return "aggregate_exceeded";
        case C30E_COOP_TRANSFER_EXPORT_FAILED: return "export_failed";
        case C30E_COOP_TRANSFER_NOT_FINALIZED: return "not_finalized";
        default: return "unknown";
    }
}

const char *c30e_coop_transfer_reject_name(c30e_coop_transfer_reject reason) {
    switch (reason) {
        case C30E_COOP_TRANSFER_REJECT_NONE: return "none";
        case C30E_COOP_TRANSFER_REJECT_BAD_MAGIC: return "bad_magic";
        case C30E_COOP_TRANSFER_REJECT_BAD_VERSION: return "bad_version";
        case C30E_COOP_TRANSFER_REJECT_BAD_ROLE: return "bad_role";
        case C30E_COOP_TRANSFER_REJECT_ATTEMPT_MISMATCH: return "attempt_mismatch";
        case C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS: return "lengths_exceed_bounds";
        case C30E_COOP_TRANSFER_REJECT_AGGREGATE_EXCEEDED: return "aggregate_exceeded";
        case C30E_COOP_TRANSFER_REJECT_PUBLICATION_INCOMPLETE: return "publication_incomplete";
        case C30E_COOP_TRANSFER_REJECT_PRODUCER_FAILED: return "producer_failed";
        case C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED: return "blob_malformed";
        case C30E_COOP_TRANSFER_REJECT_SECTION_INCONSISTENT: return "section_inconsistent";
        case C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH: return "checksum_mismatch";
        case C30E_COOP_TRANSFER_REJECT_ABI_INCOMPATIBLE: return "abi_incompatible";
        default: return "unknown";
    }
}