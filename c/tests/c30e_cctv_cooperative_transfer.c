/*
 * E3B1C-F03BR1 — Bounded cooperative evidence transfer PROTOTYPE (test-side).
 * See c30e_cctv_cooperative_transfer.h for purpose, model and honest limits.
 */
#include "c30e_cctv_cooperative_transfer.h"

#include <string.h>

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

static uint64_t coop_t_get_u64(const uint8_t *src, size_t off) {
    uint64_t v; memcpy(&v, src + off, sizeof v); return v;
}
static uint32_t coop_t_get_u32(const uint8_t *src, size_t off) {
    uint32_t v; memcpy(&v, src + off, sizeof v); return v;
}

/* Bounded non-cryptographic integrity checksum (FNV-1a-64) over the transport
 * metadata fields AND the blob. NOT provenance authentication. */
static uint64_t coop_t_checksum(const c30e_coop_transfer_header *hdr,
                                const uint8_t *blob, size_t blob_len) {
    uint64_t h = 0xcbf29ce484222325ULL;
    const uint8_t *p = (const uint8_t *)hdr;
    /* hash the metadata fields explicitly (skip magic/version/role which are
     * separately validated): attempt_id, descriptor_id, declared sizes,
     * capture bound, producer_status, publication_marker */
    uint64_t meta[5];
    meta[0] = hdr->attempt_id;
    meta[1] = hdr->descriptor_id;
    meta[2] = hdr->declared_blob_size;
    meta[3] = hdr->declared_total_size;
    meta[4] = hdr->capture_aggregate_bound;
    for (size_t i = 0; i < sizeof(meta) / sizeof(meta[0]); i++) {
        const uint8_t *m = (const uint8_t *)&meta[i];
        for (size_t j = 0; j < sizeof(meta[i]); j++) {
            h ^= (uint64_t)m[j]; h *= 0x100000001b3ULL;
        }
    }
    uint32_t ps = hdr->producer_status;
    const uint8_t *ps_p = (const uint8_t *)&ps;
    for (size_t j = 0; j < sizeof(ps); j++) { h ^= (uint64_t)ps_p[j]; h *= 0x100000001b3ULL; }
    for (size_t i = 0; i < blob_len; i++) {
        h ^= (uint64_t)blob[i];
        h *= 0x100000001b3ULL;
    }
    (void)p;
    return h;
}

bool c30e_coop_transfer_aggregate_within_ceiling(
    uint64_t capture_aggregate_bound,
    uint64_t provisioned_transfer_storage,
    uint64_t mapping_overhead,
    uint64_t owned_copy_bytes,
    uint64_t *out_aggregate) {
    uint64_t sum = 0;
    if (!coop_t_checked_add_u64(capture_aggregate_bound,
                                provisioned_transfer_storage, &sum))
        return false;
    if (!coop_t_checked_add_u64(sum, mapping_overhead, &sum))
        return false;
    if (!coop_t_checked_add_u64(sum, owned_copy_bytes, &sum))
        return false;
    if (out_aggregate) *out_aggregate = sum;
    return sum <= C30E_COOP_AGGREGATE_CEILING_BYTES;
}

static void coop_t_invalidate(c30e_coop_transfer_channel *channel) {
    if (channel) channel->state = C30E_COOP_TRANSFER_STATE_INVALIDATED;
}

c30e_coop_transfer_status c30e_coop_transfer_produce(
    c30e_coop_transfer_channel *channel,
    const c30e_cctv_evidence *evidence) {
    if (!channel || !channel->storage || channel->capacity == 0)
        return C30E_COOP_TRANSFER_INVALID_ARGS;
    if (!evidence) {
        coop_t_invalidate(channel);
        return C30E_COOP_TRANSFER_INVALID_ARGS;
    }

    /* Fresh, single-use attempt: a channel that is not FRESH is reused or
     * already published; refuse and invalidate. */
    if (channel->state != C30E_COOP_TRANSFER_STATE_FRESH) {
        coop_t_invalidate(channel);
        return C30E_COOP_TRANSFER_ATTEMPT_REUSED;
    }

    if (evidence->version != C30E_COOP_EXPECTED_EVIDENCE_VERSION ||
        !evidence->final_snapshot_available) {
        coop_t_invalidate(channel);
        return C30E_COOP_TRANSFER_NOT_FINALIZED;
    }

    uint64_t blob_total = 0;
    if (!c30e_coop_export_required_bytes(evidence, &blob_total)) {
        coop_t_invalidate(channel);
        return C30E_COOP_TRANSFER_EXPORT_FAILED;
    }

    uint64_t transfer_total = 0;
    if (!coop_t_checked_add_u64((uint64_t)sizeof(c30e_coop_transfer_header),
                                blob_total, &transfer_total)) {
        coop_t_invalidate(channel);
        return C30E_COOP_TRANSFER_EXPORT_FAILED;
    }

    if (transfer_total > (uint64_t)channel->capacity) {
        coop_t_invalidate(channel);
        return C30E_COOP_TRANSFER_CAPACITY_INSUFFICIENT;
    }

    uint64_t aggregate = 0;
    if (!c30e_coop_transfer_aggregate_within_ceiling(
            evidence->aggregate_allocation_bound,
            (uint64_t)channel->capacity,
            C30E_COOP_TRANSFER_OVERHEAD_BYTES, 0, &aggregate)) {
        coop_t_invalidate(channel);
        return C30E_COOP_TRANSFER_AGGREGATE_EXCEEDED;
    }

    c30e_coop_storage blob_storage;
    blob_storage.buffer = channel->storage + sizeof(c30e_coop_transfer_header);
    blob_storage.capacity = channel->capacity - sizeof(c30e_coop_transfer_header);
    blob_storage.written = 0;
    c30e_coop_export_status est =
        c30e_coop_export_finalize_evidence(evidence, &blob_storage);
    if (est != C30E_COOP_EXPORT_OK ||
        blob_storage.written != (size_t)blob_total) {
        coop_t_invalidate(channel);
        return C30E_COOP_TRANSFER_EXPORT_FAILED;
    }

    c30e_coop_transfer_header hdr;
    memset(&hdr, 0, sizeof hdr);
    memcpy(hdr.magic, C30E_COOP_TRANSFER_MAGIC, C30E_COOP_TRANSFER_MAGIC_LEN);
    hdr.format_version = C30E_COOP_TRANSFER_FORMAT_VERSION;
    hdr.role = C30E_COOP_TRANSFER_ROLE;
    hdr.attempt_id = channel->attempt_id;
    hdr.descriptor_id = channel->descriptor_id;
    hdr.declared_blob_size = blob_total;
    hdr.declared_total_size = transfer_total;
    hdr.capture_aggregate_bound = evidence->aggregate_allocation_bound;
    hdr.producer_status = (uint32_t)est;
    hdr.publication_marker = 1;
    hdr.integrity_checksum = coop_t_checksum(&hdr, blob_storage.buffer, (size_t)blob_total);
    memcpy(channel->storage, &hdr, sizeof hdr);

    channel->state = C30E_COOP_TRANSFER_STATE_PUBLISHED;
    return C30E_COOP_TRANSFER_OK;
}

c30e_coop_transfer_status c30e_coop_transfer_accept(
    const c30e_coop_transfer_channel *channel,
    c30e_coop_transfer_verdict *verdict,
    uint64_t owned_copy_bytes) {
    if (!verdict) return C30E_COOP_TRANSFER_INVALID_ARGS;
    memset(verdict, 0, sizeof *verdict);
    if (!channel || !channel->storage || channel->capacity == 0) {
        verdict->reject_reason = C30E_COOP_TRANSFER_REJECT_BAD_MAGIC;
        return C30E_COOP_TRANSFER_INVALID_ARGS;
    }

    /* Publication lifecycle: only a PUBLISHED channel may be accepted. */
    if (channel->state != C30E_COOP_TRANSFER_STATE_PUBLISHED) {
        verdict->reject_reason = C30E_COOP_TRANSFER_REJECT_LIFECYCLE_INVALID;
        return C30E_COOP_TRANSFER_OK;
    }

    if (channel->capacity < sizeof(c30e_coop_transfer_header)) {
        verdict->reject_reason = C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS;
        return C30E_COOP_TRANSFER_OK;
    }

    c30e_coop_transfer_header hdr;
    memcpy(&hdr, channel->storage, sizeof hdr);

    int format_ok = 0, integrity_ok = 0, abi_ok = 0, attempt_ok = 0, provenance_ok = 0;
    uint32_t reject = C30E_COOP_TRANSFER_REJECT_NONE;

    /* (1) Expected transfer role and version. */
    if (memcmp(hdr.magic, C30E_COOP_TRANSFER_MAGIC,
               C30E_COOP_TRANSFER_MAGIC_LEN) != 0) {
        reject = C30E_COOP_TRANSFER_REJECT_BAD_MAGIC; format_ok = 0; provenance_ok = 0;
    } else if (hdr.format_version != C30E_COOP_TRANSFER_FORMAT_VERSION) {
        reject = C30E_COOP_TRANSFER_REJECT_BAD_VERSION; format_ok = 0; provenance_ok = 0;
    } else if (hdr.role != C30E_COOP_TRANSFER_ROLE) {
        reject = C30E_COOP_TRANSFER_REJECT_BAD_ROLE; format_ok = 0; provenance_ok = 0;
    }
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        format_ok = 1; provenance_ok = 1;
    }

    /* (2) Attempt and descriptor binding. */
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        if (hdr.attempt_id != channel->attempt_id) {
            reject = C30E_COOP_TRANSFER_REJECT_ATTEMPT_MISMATCH;
            attempt_ok = 0; provenance_ok = 0;
        } else if (hdr.descriptor_id != channel->descriptor_id) {
            reject = C30E_COOP_TRANSFER_REJECT_DESCRIPTOR_MISMATCH;
            attempt_ok = 0; provenance_ok = 0;
        }
        if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
            attempt_ok = 1; provenance_ok = 1;
        }
    }

    const uint8_t *blob = channel->storage + sizeof(hdr);
    size_t blob_avail = channel->capacity - sizeof(hdr);

    /* (3) Declared lengths vs actual storage bounds and exact total. */
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        if (hdr.declared_blob_size > (uint64_t)blob_avail ||
            hdr.declared_total_size > (uint64_t)channel->capacity) {
            reject = C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS;
            integrity_ok = 0;
        } else if (hdr.declared_total_size !=
                   (uint64_t)sizeof(c30e_coop_transfer_header) + hdr.declared_blob_size) {
            reject = C30E_COOP_TRANSFER_REJECT_TOTAL_SIZE_MISMATCH;
            integrity_ok = 0;
        }
    }

    /* (4) Resource reconciliation AGAIN, before accepting evidence. */
    uint64_t aggregate = 0;
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        if (!c30e_coop_transfer_aggregate_within_ceiling(
                hdr.capture_aggregate_bound,
                (uint64_t)channel->capacity,
                C30E_COOP_TRANSFER_OVERHEAD_BYTES, owned_copy_bytes, &aggregate)) {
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

    /* (6) Producer completion outcome (exporter success). */
    int export_success = (hdr.producer_status == (uint32_t)C30E_COOP_EXPORT_OK);
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE && !export_success) {
        reject = C30E_COOP_TRANSFER_REJECT_PRODUCER_FAILED;
        integrity_ok = 0;
    }

    /* (7) Blob structure, section/event consistency, finalized-evidence conditions. */
    uint64_t event_count = 0;
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        if (hdr.declared_blob_size < C30E_COOP_HEADER_SIZE ||
            hdr.declared_blob_size > (uint64_t)blob_avail) {
            reject = C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED;
            abi_ok = 0;
        } else {
            uint32_t blob_format = coop_t_get_u32(blob, 8);
            uint32_t blob_role = coop_t_get_u32(blob, 12);
            uint32_t blob_header_size = coop_t_get_u32(blob, 16);
            uint64_t blob_total = coop_t_get_u64(blob, 20);
            event_count = coop_t_get_u64(blob, 28);
            uint32_t evidence_version = coop_t_get_u32(blob, 36);
            if (memcmp(blob, C30E_COOP_MAGIC, C30E_COOP_MAGIC_LEN) != 0 ||
                blob_format != C30E_COOP_FORMAT_VERSION ||
                blob_role != C30E_COOP_ROLE) {
                reject = C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED;
                abi_ok = 0;
            } else if (blob_header_size != C30E_COOP_HEADER_SIZE) {
                reject = C30E_COOP_TRANSFER_REJECT_HEADER_SIZE_MISMATCH;
                abi_ok = 0;
            } else if (blob_total != hdr.declared_blob_size) {
                reject = C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED;
                integrity_ok = 0;
            } else if (evidence_version != C30E_COOP_EXPECTED_EVIDENCE_VERSION) {
                reject = C30E_COOP_TRANSFER_REJECT_ABI_INCOMPATIBLE;
                abi_ok = 0;
            } else {
                /* Establish the complete minimum structural extent before
                 * reading any section-specific field. */
                if (hdr.declared_blob_size < C30E_COOP_BLOB_SCALARS_OFFSET +
                                                  C30E_COOP_BLOB_SCALARS_SIZE) {
                    reject = C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED;
                    abi_ok = 0;
                } else {
                /* Finalized-evidence conditions: final_snapshot_available must
                 * be set in the scalar block (offset 4 within scalars). */
                uint8_t final_snapshot = blob[C30E_COOP_BLOB_SCALARS_OFFSET + 4];
                if (final_snapshot != 1) {
                    reject = C30E_COOP_TRANSFER_REJECT_FINAL_SNAPSHOT_UNAVAILABLE;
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
        }
    }

    /* (8) Transfer integrity: recompute the checksum over transport metadata + blob. */
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        uint64_t computed = coop_t_checksum(&hdr, blob, (size_t)hdr.declared_blob_size);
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

    /* (10) Supervisor-observed producer completion evidence. */
    int completion_observed = (channel->supervisor_completion_observed != 0) &&
                             export_success;
    if (reject == C30E_COOP_TRANSFER_REJECT_NONE && !completion_observed) {
        reject = C30E_COOP_TRANSFER_REJECT_COMPLETION_NOT_OBSERVED;
        integrity_ok = 0;
    }

    if (reject == C30E_COOP_TRANSFER_REJECT_NONE) {
        integrity_ok = 1;
        abi_ok = 1;
    }
    verdict->provenance_ok = provenance_ok;
    verdict->format_compatible = format_ok;
    verdict->transfer_integrity_ok = integrity_ok;
    verdict->attempt_binding_ok = attempt_ok;
    verdict->export_success = export_success;
    verdict->producer_completion_observed = completion_observed;
    verdict->abi_compatible = abi_ok;
    verdict->capture_completeness_established = 0;
    verdict->reject_reason = reject;
    verdict->observed_total_size = hdr.declared_total_size;
    verdict->observed_blob_size = hdr.declared_blob_size;
    verdict->observed_event_count = event_count;
    verdict->accepted = (reject == C30E_COOP_TRANSFER_REJECT_NONE) ? 1 : 0;
    return C30E_COOP_TRANSFER_OK;
}

const char *c30e_coop_transfer_status_name(c30e_coop_transfer_status status) {
    switch (status) {
        case C30E_COOP_TRANSFER_OK: return "ok";
        case C30E_COOP_TRANSFER_INVALID_ARGS: return "invalid_args";
        case C30E_COOP_TRANSFER_CAPACITY_INSUFFICIENT: return "capacity_insufficient";
        case C30E_COOP_TRANSFER_AGGREGATE_EXCEEDED: return "aggregate_exceeded";
        case C30E_COOP_TRANSFER_EXPORT_FAILED: return "export_failed";
        case C30E_COOP_TRANSFER_NOT_FINALIZED: return "not_finalized";
        case C30E_COOP_TRANSFER_ATTEMPT_REUSED: return "attempt_reused";
        case C30E_COOP_TRANSFER_LIFECYCLE_INVALID: return "lifecycle_invalid";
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
        case C30E_COOP_TRANSFER_REJECT_DESCRIPTOR_MISMATCH: return "descriptor_mismatch";
        case C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS: return "lengths_exceed_bounds";
        case C30E_COOP_TRANSFER_REJECT_TOTAL_SIZE_MISMATCH: return "total_size_mismatch";
        case C30E_COOP_TRANSFER_REJECT_AGGREGATE_EXCEEDED: return "aggregate_exceeded";
        case C30E_COOP_TRANSFER_REJECT_PUBLICATION_INCOMPLETE: return "publication_incomplete";
        case C30E_COOP_TRANSFER_REJECT_PRODUCER_FAILED: return "producer_failed";
        case C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED: return "blob_malformed";
        case C30E_COOP_TRANSFER_REJECT_SECTION_INCONSISTENT: return "section_inconsistent";
        case C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH: return "checksum_mismatch";
        case C30E_COOP_TRANSFER_REJECT_ABI_INCOMPATIBLE: return "abi_incompatible";
        case C30E_COOP_TRANSFER_REJECT_HEADER_SIZE_MISMATCH: return "header_size_mismatch";
        case C30E_COOP_TRANSFER_REJECT_FINAL_SNAPSHOT_UNAVAILABLE: return "final_snapshot_unavailable";
        case C30E_COOP_TRANSFER_REJECT_LIFECYCLE_INVALID: return "lifecycle_invalid";
        case C30E_COOP_TRANSFER_REJECT_COMPLETION_NOT_OBSERVED: return "completion_not_observed";
        default: return "unknown";
    }
}
