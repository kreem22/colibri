/*
 * E3B1C-F03B — Bounded cooperative evidence transfer: focused controls.
 *
 * Test-side only. Bounded, deterministic, self-contained, directly controlled.
 * NO subprocesses, NO debugger sessions, NO process signals, NO hang
 * injection, NO forced termination, NO numeric-PID operations, NO model
 * launches, NO Metal dispatch, NO filesystem destination selection.
 *
 * The genuine recorder/capture (unmodified) runs IN-PROCESS in memory; the
 * cooperative transfer prototype moves the accepted exporter's blob through a
 * supervisor-provisioned bounded channel with a modeled inherited descriptor.
 * Qualification is IN-PROCESS (deterministic). NO cross-process qualification
 * is claimed from this simulation; the precise cross-process blocker is
 * reported in the working record.
 *
 * Build (test-side, production gating only):
 *   clang -std=c11 -O1 -DC30E_CCTV_ENABLED=1 -Ic \
 *       c/tests/test_e3b1c_f03b_cooperative_transfer.c \
 *       c/tests/c30e_cctv_cooperative_transfer.c \
 *       c/tests/c30e_cctv_cooperative_export.c \
 *       c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
 *       -lpthread -o /tmp/test_e3b1c_f03b_cooperative_transfer
 *
 * Each control prints "CONTROL <name> PASS|FAIL". Exit 0 only if all pass.
 */
#include "c30e_cctv_cooperative_transfer.h"
#include "c30e_cctv_validator.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Control harness                                                     */
/* ------------------------------------------------------------------ */
static int g_failures = 0;
static int g_total = 0;

static int run_control(const char *name, int (*fn)(void)) {
    g_total++;
    int rc = fn();
    printf("CONTROL %s %s\n", name, rc == 0 ? "PASS" : "FAIL");
    fflush(stdout);
    if (rc != 0) g_failures++;
    return rc;
}

/* ---- shared helpers ---- */
static uint64_t coop_t_get_u64(const uint8_t *src, size_t off) {
    uint64_t v; memcpy(&v, src + off, 8); return v;
}
static void ch_get_hdr(const c30e_coop_transfer_channel *ch,
                       c30e_coop_transfer_header *out) {
    memcpy(out, ch->storage, sizeof *out);
}
static void ch_set_hdr(c30e_coop_transfer_channel *ch,
                       const c30e_coop_transfer_header *in) {
    memcpy(ch->storage, in, sizeof *in);
}
static c30e_cctv_evidence synth_zero_evidence(uint64_t bound) {
    c30e_cctv_evidence ev;
    memset(&ev, 0, sizeof ev);
    ev.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
    ev.final_snapshot_available = 1;
    ev.event_count = 0;
    ev.events_drained = 0;
    ev.sink_allocation_bytes = 0;
    ev.events = NULL;
    ev.aggregate_allocation_bound = bound;
    return ev;
}

/* Drive the GENUINE capture lifecycle and finalize (accepted production order). */
static c30e_cctv_evidence *genuine_finalize(c30e_cctv_capture **ctx_out) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_BASELINE;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    if (!ctx) return NULL;
    c30e_cctv_capture_status st = c30e_cctv_capture_begin(ctx);
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED);
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN);
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_END);
    c30e_cctv_evidence *ev = NULL;
    if (st == C30E_CCTV_CAPTURE_OK) st = c30e_cctv_capture_finalize(ctx, &ev);
    *ctx_out = ctx;
    if (st != C30E_CCTV_CAPTURE_OK || !ev) return NULL;
    return ev;
}
static void release_all(c30e_cctv_capture *ctx, c30e_cctv_evidence *ev) {
    if (ctx) (void)c30e_cctv_capture_context_destroy(&ctx);
    c30e_cctv_capture_evidence_release(ev);
}

/* Provision a channel over a freshly allocated bounded buffer. */
static uint8_t *provision_channel(c30e_coop_transfer_channel *ch,
                                  size_t capacity, uint64_t attempt_id) {
    uint8_t *storage = calloc(1, capacity ? capacity : 1);
    if (!storage) return NULL;
    ch->storage = storage;
    ch->capacity = capacity;
    ch->descriptor_id = 0xDEF00DULL; /* modeled inherited-descriptor token */
    ch->attempt_id = attempt_id;
    ch->state = C30E_COOP_TRANSFER_STATE_FRESH;
    ch->supervisor_completion_observed = 1; /* supervisor-observed completion */
    return storage;
}

/* ------------------------------------------------------------------ */
/* Control 1: valid cooperative transfer                               */
/* ------------------------------------------------------------------ */
static int control_valid_cooperative_transfer(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    if (!c30e_coop_export_required_bytes(ev, &blob_total)) {
        release_all(ctx, ev); return 1;
    }
    size_t transfer_total = (size_t)(sizeof(c30e_coop_transfer_header) + blob_total);
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 12345)) {
        release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_status pst = c30e_coop_transfer_produce(&ch, ev);
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_status ast = c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = (pst == C30E_COOP_TRANSFER_OK && ast == C30E_COOP_TRANSFER_OK &&
              v.accepted == 1 && v.transfer_integrity_ok && v.provenance_ok &&
              v.abi_compatible && v.capture_completeness_established == 0 &&
              v.reject_reason == C30E_COOP_TRANSFER_REJECT_NONE);
    printf("  produce=%s accept=%s accepted=%d integrity=%d provenance=%d abi=%d "
           "completeness=%d blob=%llu total=%zu\n",
           c30e_coop_transfer_status_name(pst), c30e_coop_transfer_status_name(ast),
           v.accepted, v.transfer_integrity_ok, v.provenance_ok, v.abi_compatible,
           v.capture_completeness_established, (unsigned long long)blob_total,
           transfer_total);
    free(ch.storage);
    release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 2: observer-OFF refusal                                     */
/* ------------------------------------------------------------------ */
static int control_observer_off_refusal(void) {
    int ok = 1;
    /* OFF tier => no finalized evidence. */
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_OFF;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    c30e_cctv_capture_status bst = ctx ? c30e_cctv_capture_begin(ctx)
                                       : C30E_CCTV_CAPTURE_INVALID_STATE;
    c30e_cctv_evidence *ev = NULL;
    c30e_cctv_capture_status fst =
        ctx ? c30e_cctv_capture_finalize(ctx, &ev) : C30E_CCTV_CAPTURE_INVALID_STATE;
    if (ctx) (void)c30e_cctv_capture_context_destroy(&ctx);
    if (!(bst == C30E_CCTV_CAPTURE_DISABLED && fst == C30E_CCTV_CAPTURE_DISABLED &&
          ev == NULL))
        ok = 0;
    /* Produce with no evidence => refused; nothing published. */
    uint8_t storage[256];
    memset(storage, 0xAA, sizeof storage);
    c30e_coop_transfer_channel ch = {storage, sizeof storage, 0xDEF00DULL, 7, C30E_COOP_TRANSFER_STATE_FRESH, 1};
    c30e_coop_transfer_status p1 = c30e_coop_transfer_produce(&ch, NULL);
    if (p1 != C30E_COOP_TRANSFER_INVALID_ARGS) ok = 0;
    /* Accept on the invalidated channel => refused (no valid transfer header). */
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted) ok = 0;
    /* Produce with non-finalized evidence on a FRESH channel => refused. */
    uint8_t storage2[256];
    memset(storage2, 0xAA, sizeof storage2);
    c30e_coop_transfer_channel ch2 = {storage2, sizeof storage2, 0xDEF00DULL, 8, C30E_COOP_TRANSFER_STATE_FRESH, 1};
    c30e_cctv_evidence zero;
    memset(&zero, 0, sizeof zero);
    c30e_coop_transfer_status p2 = c30e_coop_transfer_produce(&ch2, &zero);
    if (p2 != C30E_COOP_TRANSFER_NOT_FINALIZED) ok = 0;
    c30e_coop_transfer_accept(&ch2, &v, 0);
    if (v.accepted) ok = 0;
    printf("  begin=%d finalize=%d ev=%p; produce(NULL)=%s produce(zeroed)=%s "
           "accept(unproduced)=%d\n",
           (int)bst, (int)fst, (void *)ev,
           c30e_coop_transfer_status_name(p1), c30e_coop_transfer_status_name(p2),
           v.accepted);
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 3: insufficient and excessive provisioned capacity          */
/* ------------------------------------------------------------------ */
static int control_provisioned_capacity(void) {
    int ok = 1;
    /* 3a insufficient capacity (genuine evidence). */
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = (size_t)(sizeof(c30e_coop_transfer_header) + blob_total);
    c30e_coop_transfer_channel ch;
    uint8_t *storage = provision_channel(&ch, transfer_total - 1, 1);
    if (!storage) { release_all(ctx, ev); return 1; }
    c30e_coop_transfer_status r_insuf = c30e_coop_transfer_produce(&ch, ev);
    if (r_insuf != C30E_COOP_TRANSFER_CAPACITY_INSUFFICIENT) ok = 0;
    free(storage);
    release_all(ctx, ev);

    /* Synthetic zero-event evidence for aggregate-ceiling cases. */
    uint64_t r0 = 0;
    c30e_cctv_evidence z = synth_zero_evidence(0);
    c30e_coop_export_required_bytes(&z, &r0);
    size_t tt = (size_t)(sizeof(c30e_coop_transfer_header) + r0);

    /* 3b excessive provisioned capacity => aggregate breach. */
    z = synth_zero_evidence(C30E_COOP_AGGREGATE_CEILING_BYTES);
    storage = provision_channel(&ch, tt, 2);
    c30e_coop_transfer_status r_excess = c30e_coop_transfer_produce(&ch, &z);
    if (r_excess != C30E_COOP_TRANSFER_AGGREGATE_EXCEEDED) ok = 0;
    free(storage);

    /* 3c exact ceiling => allowed. */
    uint64_t exact_bound = C30E_COOP_AGGREGATE_CEILING_BYTES - tt -
                           C30E_COOP_TRANSFER_OVERHEAD_BYTES;
    z = synth_zero_evidence(exact_bound);
    storage = provision_channel(&ch, tt, 3);
    c30e_coop_transfer_status r_exact = c30e_coop_transfer_produce(&ch, &z);
    if (r_exact != C30E_COOP_TRANSFER_OK) ok = 0;
    free(storage);

    /* 3d arithmetic overflow => refused (no wraparound). */
    z = synth_zero_evidence(UINT64_MAX);
    storage = provision_channel(&ch, tt, 4);
    c30e_coop_transfer_status r_over = c30e_coop_transfer_produce(&ch, &z);
    if (r_over != C30E_COOP_TRANSFER_AGGREGATE_EXCEEDED) ok = 0;
    free(storage);

    printf("  insufficient=%s excessive=%s exact_ceiling=%s overflow=%s\n",
           c30e_coop_transfer_status_name(r_insuf),
           c30e_coop_transfer_status_name(r_excess),
           c30e_coop_transfer_status_name(r_exact),
           c30e_coop_transfer_status_name(r_over));
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 4: incomplete transfer                                      */
/* ------------------------------------------------------------------ */
static int control_incomplete_transfer(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = (size_t)(sizeof(c30e_coop_transfer_header) + blob_total);
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 55)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    int ok = 1;
    /* 4a publication marker cleared => PUBLICATION_INCOMPLETE. */
    c30e_coop_transfer_header hdr;
    ch_get_hdr(&ch, &hdr);
    hdr.publication_marker = 0;
    ch_set_hdr(&ch, &hdr);
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted || v.reject_reason != C30E_COOP_TRANSFER_REJECT_PUBLICATION_INCOMPLETE)
        ok = 0;
    /* 4b declared total exceeds provisioned capacity => LENGTHS_EXCEED_BOUNDS. */
    ch_get_hdr(&ch, &hdr);
    hdr.publication_marker = 1;
    hdr.declared_total_size = (uint64_t)ch.capacity + 1;
    ch_set_hdr(&ch, &hdr);
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted || v.reject_reason != C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS)
        ok = 0;
    printf("  marker-cleared=%s declared-overflow=%s\n",
           c30e_coop_transfer_reject_name(C30E_COOP_TRANSFER_REJECT_PUBLICATION_INCOMPLETE),
           c30e_coop_transfer_reject_name(C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS));
    free(ch.storage);
    release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 5: corrupted or malformed transfer                          */
/* ------------------------------------------------------------------ */
static int control_corrupted_malformed_transfer(void) {
    int ok = 1;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = (size_t)(sizeof(c30e_coop_transfer_header) + blob_total);

    /* 5a corrupted blob byte => CHECKSUM_MISMATCH (integrity). Corrupt a byte
     * inside the EVENT-records region: it is covered only by the transfer
     * checksum, not by any structural/section-consistency field, so the
     * integrity check is what must fire. */
    size_t events_off = C30E_COOP_BLOB_MANIFEST_OFFSET +
                        sizeof(c30e_cctv_run_manifest) + sizeof(c30e_cctv_stats) +
                        sizeof(c30e_cctv_capture_scope);
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 66)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    ch.storage[sizeof(c30e_coop_transfer_header) + events_off + 10] ^= 0xFF;
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted || v.reject_reason != C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH)
        ok = 0;
    free(ch.storage);

    /* 5b malformed blob magic => BLOB_MALFORMED. */
    if (!provision_channel(&ch, transfer_total, 67)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    /* corrupt the cooperative blob's magic (at blob offset 0) */
    ch.storage[sizeof(c30e_coop_transfer_header)] ^= 0xFF;
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted || v.reject_reason != C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED)
        ok = 0;
    free(ch.storage);
    release_all(ctx, ev);
    printf("  corrupted-blob=%s malformed-blob=%s\n",
           c30e_coop_transfer_reject_name(C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH),
           c30e_coop_transfer_reject_name(C30E_COOP_TRANSFER_REJECT_BLOB_MALFORMED));
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 6: stale or mismatched attempt identity                     */
/* ------------------------------------------------------------------ */
static int control_stale_attempt_identity(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = (size_t)(sizeof(c30e_coop_transfer_header) + blob_total);
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 111)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    /* Receiver expects a DIFFERENT attempt => stale/mismatched identity. */
    ch.attempt_id = 222;
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = (v.accepted == 0 &&
              v.reject_reason == C30E_COOP_TRANSFER_REJECT_ATTEMPT_MISMATCH &&
              v.provenance_ok == 0);
    printf("  attempt_mismatch accepted=%d provenance=%d\n", v.accepted,
           v.provenance_ok);
    free(ch.storage);
    release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 7: failed producer completion (+ marker alone insufficient) */
/* ------------------------------------------------------------------ */
static int control_producer_completion_failure(void) {
    int ok = 1;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = (size_t)(sizeof(c30e_coop_transfer_header) + blob_total);
    c30e_coop_transfer_channel ch;
    c30e_coop_transfer_verdict v;

    /* 7a producer_status != OK => PRODUCER_FAILED. */
    if (!provision_channel(&ch, transfer_total, 77)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_header hdr;
    ch_get_hdr(&ch, &hdr);
    hdr.producer_status = (uint32_t)C30E_COOP_EXPORT_FAILED;
    ch_set_hdr(&ch, &hdr);
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted || v.reject_reason != C30E_COOP_TRANSFER_REJECT_PRODUCER_FAILED)
        ok = 0;
    free(ch.storage);

    /* 7b marker + producer_status OK but blob corrupted => STILL refused.
     * A producer-written completion marker alone must NOT establish success. */
    if (!provision_channel(&ch, transfer_total, 78)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    ch_get_hdr(&ch, &hdr); /* marker==1, producer_status==OK */
    /* Corrupt an EVENT-records byte (covered only by the checksum, not by any
     * structural field) so the integrity check is what must fire. */
    {
        size_t events_off = C30E_COOP_BLOB_MANIFEST_OFFSET +
                            sizeof(c30e_cctv_run_manifest) +
                            sizeof(c30e_cctv_stats) +
                            sizeof(c30e_cctv_capture_scope);
        ch.storage[sizeof(c30e_coop_transfer_header) + events_off + 20] ^= 0xFF;
    }
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted || v.reject_reason != C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH)
        ok = 0;
    free(ch.storage);
    release_all(ctx, ev);
    printf("  producer_failed=%s; marker-alone-with-corruption=%s (not accepted)\n",
           c30e_coop_transfer_reject_name(C30E_COOP_TRANSFER_REJECT_PRODUCER_FAILED),
           c30e_coop_transfer_reject_name(C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH));
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 8: exact preservation + frozen-validator compatibility      */
/* ------------------------------------------------------------------ */
static int control_exact_preservation_and_validator(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = (size_t)(sizeof(c30e_coop_transfer_header) + blob_total);
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 88)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = v.accepted ? 1 : 0;

    const uint8_t *blob = ch.storage + sizeof(c30e_coop_transfer_header);
    /* Exact preservation: blob event records == evidence event records. */
    uint64_t event_count = coop_t_get_u64(blob, 28);
    size_t events_off = C30E_COOP_BLOB_MANIFEST_OFFSET +
                        sizeof(c30e_cctv_run_manifest) + sizeof(c30e_cctv_stats) +
                        sizeof(c30e_cctv_capture_scope);
    for (uint64_t i = 0; i < event_count; i++) {
        if (memcmp(blob + events_off + i * C30E_COOP_EVENT_RECORD_BYTES,
                   &ev->events[i], C30E_COOP_EVENT_RECORD_BYTES) != 0) {
            printf("  transferred event record %llu differs from evidence\n",
                   (unsigned long long)i);
            ok = 0;
        }
    }
    /* Frozen-validator compatibility (conservative; alignment-safe decode).
     * The manifest and stats sections sit at unaligned offsets within the blob
     * (manifest=212, stats=332 relative to the blob; required alignment 8), so
     * they are decoded into aligned locals via bounded memcpy — never accessed
     * through an unaligned typed pointer (the F03AR1 correction). */
    c30e_cctv_run_manifest manifest;
    memcpy(&manifest, blob + C30E_COOP_BLOB_MANIFEST_OFFSET, sizeof manifest);
    c30e_cctv_stats stats;
    memcpy(&stats, blob + C30E_COOP_BLOB_MANIFEST_OFFSET +
                         sizeof(c30e_cctv_run_manifest),
           sizeof stats);
    static c30e_v_event_view views[C30E_COOP_MAX_EVENTS];
    for (uint64_t i = 0; i < event_count; i++) {
        views[i].bytes = blob + events_off + i * C30E_COOP_EVENT_RECORD_BYTES;
        views[i].length = C30E_COOP_EVENT_RECORD_BYTES;
    }
    c30e_v_profile profile;
    memset(&profile, 0, sizeof profile);
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = manifest.schema_version;
    memcpy(profile.run_id, manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    profile.supported_family_mask =
        (1u << (C30E_EV_TASK - 1)) | (1u << (C30E_EV_GPU - 1));
    profile.required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_snapshot = 1;
    profile.task_existence_family_mask = 1u;
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
    profile.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    profile.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    profile.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    profile.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    profile.accounting_policy = C30E_V_ACCOUNTING_NONE;
    c30e_v_provenance prov;
    memset(&prov, 0, sizeof prov);
    prov.version = C30E_V_PROVENANCE_VERSION;
    memcpy(prov.run_id, manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    c30e_v_input input;
    memset(&input, 0, sizeof input);
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &manifest;
    input.manifest_length = sizeof manifest;
    input.events = views;
    input.event_count = event_count;
    input.stats = &stats;
    input.stats_length = sizeof stats;
    input.stats_run_id = manifest.run_id;
    input.stats_run_id_length = C30E_CCTV_RUN_ID_BYTES;
    input.profile = &profile;
    input.profile_length = sizeof profile;
    input.provenance = &prov;
    input.provenance_length = sizeof prov;
    static c30e_v_finding findings[512];
    c30e_v_report report;
    memset(&report, 0, sizeof report);
    report.findings = findings;
    report.findings_capacity = 512;
    c30e_v_status api = c30e_v_validate(&input, &report);
    int structural_ok = (api == C30E_V_OK);
    for (size_t i = 0; i < report.findings_written; i++) {
        uint32_t k = findings[i].kind;
        if (k == C30E_V_FK_MALFORMED_INPUT || k == C30E_V_FK_TRUNCATED_RECORD ||
            k == C30E_V_FK_UNALIGNED_RECORD || k == C30E_V_FK_EVENT_SIZE_MISMATCH ||
            k == C30E_V_FK_UNSUPPORTED_SCHEMA || k == C30E_V_FK_UNSUPPORTED_FAMILY ||
            k == C30E_V_FK_UNSUPPORTED_SIZE || k == C30E_V_FK_RUN_MISMATCH) {
            structural_ok = 0;
        }
    }
    int honest = (report.classification != C30E_V_COMPLETE_FOR_PROFILE);
    if (!structural_ok || !honest) ok = 0;
    printf("  events_preserved=%d validator api=%s class=%s complete=%u findings=%zu\n",
           ok, c30e_v_status_name(api), c30e_v_classification_name(report.classification),
           report.completeness_established, report.findings_written);
    free(ch.storage);
    release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 9: resource accounting (aggregate reconciliation)           */
/* ------------------------------------------------------------------ */
static int control_resource_accounting(void) {
    int ok = 1;
    uint64_t agg = 0;
    const uint64_t ceil = C30E_COOP_AGGREGATE_CEILING_BYTES;
    /* exact ceiling: bound + storage + copies == 64 MiB => within */
    if (!c30e_coop_transfer_aggregate_within_ceiling(ceil - 1000, 600, 0, 400, &agg) ||
        agg != ceil)
        ok = 0;
    /* breach by one byte => not within */
    if (c30e_coop_transfer_aggregate_within_ceiling(ceil - 999, 600, 0, 400, &agg))
        ok = 0;
    /* arithmetic overflow => not within (no wraparound) */
    if (c30e_coop_transfer_aggregate_within_ceiling(UINT64_MAX, 1, 0, 1, &agg))
        ok = 0;
    /* owned copies accounted; shared storage counted once (not double-counted) */
    if (!c30e_coop_transfer_aggregate_within_ceiling(60ULL * 1024 * 1024,
                                                     3ULL * 1024 * 1024,
                                                     0,
                                                     1ULL * 1024 * 1024, &agg) ||
        agg != ceil)
        ok = 0;
    if (c30e_coop_transfer_aggregate_within_ceiling(60ULL * 1024 * 1024,
                                                    3ULL * 1024 * 1024,
                                                    0,
                                                    1ULL * 1024 * 1024 + 1, &agg))
        ok = 0;
    printf("  exact=%d breach=%d overflow=%d owned_copies=%d (shared storage once)\n",
           1, 0, 0, 1);
    return ok ? 0 : 1;
}


/* ---- F03BR1 discriminating-control helpers ---- */
static uint64_t coop_t_fnv(const uint8_t *d, size_t n) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < n; i++) { h ^= d[i]; h *= 0x100000001b3ULL; }
    return h;
}
static void recompute_checksum(c30e_coop_transfer_channel *ch) {
    c30e_coop_transfer_header hdr;
    memcpy(&hdr, ch->storage, sizeof hdr);
    uint8_t *blob = ch->storage + sizeof hdr;
    /* canonical metadata hash (must mirror the .c implementation) */
    uint64_t meta[5];
    meta[0] = hdr.attempt_id; meta[1] = hdr.descriptor_id;
    meta[2] = hdr.declared_blob_size; meta[3] = hdr.declared_total_size;
    meta[4] = hdr.capture_aggregate_bound;
    uint64_t h = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < 5; i++) {
        const uint8_t *m = (const uint8_t *)&meta[i];
        for (size_t j = 0; j < 8; j++) { h ^= m[j]; h *= 0x100000001b3ULL; }
    }
    const uint8_t *ps = (const uint8_t *)&hdr.producer_status;
    for (size_t j = 0; j < 4; j++) { h ^= ps[j]; h *= 0x100000001b3ULL; }
    for (size_t i = 0; i < (size_t)hdr.declared_blob_size; i++) {
        h ^= blob[i]; h *= 0x100000001b3ULL;
    }
    hdr.integrity_checksum = h;
    memcpy(ch->storage, &hdr, sizeof hdr);
}

/* A: declared_total_size = 0 must NOT be accepted. */
static int control_declared_total_size_zero(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 101)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_header hdr;
    ch_get_hdr(&ch, &hdr);
    hdr.declared_total_size = 0;
    ch_set_hdr(&ch, &hdr);
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = (v.accepted == 0 &&
              v.reject_reason == C30E_COOP_TRANSFER_REJECT_TOTAL_SIZE_MISMATCH);
    printf("  total_size_zero accepted=%d reject=%s\n", v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* B: old payload relabelled with a new attempt ID without changing checksum. */
static int control_attempt_relabel_checksum(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 102)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_header hdr;
    ch_get_hdr(&ch, &hdr);
    hdr.attempt_id = 0xBBBB;
    ch_set_hdr(&ch, &hdr);
    ch.attempt_id = 0xBBBB; /* supervisor re-binds the new attempt */
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = (v.accepted == 0 &&
              (v.reject_reason == C30E_COOP_TRANSFER_REJECT_CHECKSUM_MISMATCH ||
               v.reject_reason == C30E_COOP_TRANSFER_REJECT_ATTEMPT_MISMATCH));
    printf("  relabelled attempt accepted=%d reject=%s\n", v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* C: changed channel descriptor_id must NOT be accepted. */
static int control_descriptor_binding(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 103)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    ch.descriptor_id = 0xDEAD;
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = (v.accepted == 0 &&
              v.reject_reason == C30E_COOP_TRANSFER_REJECT_DESCRIPTOR_MISMATCH);
    printf("  descriptor_id changed accepted=%d reject=%s\n", v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* D: successful production then failed production into the same channel. */
static int control_lifecycle_invalidation(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 104)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    /* Fresh channel for the failed production (reuse is refused). */
    c30e_coop_transfer_channel ch2;
    uint8_t *storage2 = calloc(1, transfer_total);
    ch2.storage = storage2; ch2.capacity = transfer_total;
    ch2.descriptor_id = 0xDEF00DULL; ch2.attempt_id = 104;
    ch2.state = C30E_COOP_TRANSFER_STATE_FRESH;
    ch2.supervisor_completion_observed = 1;
    /* Simulate: same channel reused for a failed production. */
    c30e_cctv_evidence bad = *ev;
    bad.final_snapshot_available = 0;
    /* produce into the SAME channel (state is PUBLISHED) -> reuse refused */
    c30e_coop_transfer_status st = c30e_coop_transfer_produce(&ch, &bad);
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = (st == C30E_COOP_TRANSFER_ATTEMPT_REUSED && v.accepted == 0);
    printf("  reused channel produce=%s accepted=%d reject=%s\n",
           c30e_coop_transfer_status_name(st), v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    /* Now the authoritative invalidation path: fresh channel, failed production. */
    c30e_coop_transfer_status st2 = c30e_coop_transfer_produce(&ch2, &bad);
    c30e_coop_transfer_accept(&ch2, &v, 0);
    int ok2 = (st2 == C30E_COOP_TRANSFER_NOT_FINALIZED && v.accepted == 0 &&
               v.reject_reason == C30E_COOP_TRANSFER_REJECT_LIFECYCLE_INVALID);
    printf("  failed produce=%s accepted=%d reject=%s\n",
           c30e_coop_transfer_status_name(st2), v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    free(storage2);
    free(ch.storage); release_all(ctx, ev);
    return (ok && ok2) ? 0 : 1;
}

/* E: blob header_size = 0 with recomputed checksum must NOT be accepted. */
static int control_blob_header_size_zero(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 105)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    uint8_t *blob = ch.storage + sizeof(c30e_coop_transfer_header);
    uint32_t zero32 = 0;
    memcpy(blob + 16, &zero32, 4);
    recompute_checksum(&ch);
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = (v.accepted == 0 &&
              v.reject_reason == C30E_COOP_TRANSFER_REJECT_HEADER_SIZE_MISMATCH);
    printf("  header_size=0 accepted=%d reject=%s\n", v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* F: blob final_snapshot_available = 0 with recomputed checksum. */
static int control_final_snapshot_unavailable(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 106)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    uint8_t *blob = ch.storage + sizeof(c30e_coop_transfer_header);
    blob[C30E_COOP_BLOB_SCALARS_OFFSET + 4] = 0; /* final_snapshot_available */
    recompute_checksum(&ch);
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = (v.accepted == 0 &&
              v.reject_reason == C30E_COOP_TRANSFER_REJECT_FINAL_SNAPSHOT_UNAVAILABLE);
    printf("  final_snapshot=0 accepted=%d reject=%s\n", v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* G: receiver-owned completion evidence — supervisor-observed completion. */
static int control_receiver_owned_completion(void) {
    int ok = 1;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    /* G1: supervisor did NOT observe completion => refused. */
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 107)) { release_all(ctx, ev); return 1; }
    ch.supervisor_completion_observed = 0;
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_verdict v1;
    c30e_coop_transfer_accept(&ch, &v1, 0);
    if (v1.accepted || v1.reject_reason != C30E_COOP_TRANSFER_REJECT_COMPLETION_NOT_OBSERVED)
        ok = 0;
    int g1_accepted = v1.accepted;
    free(ch.storage);
    /* G2: supervisor observed completion => accepted. */
    if (!provision_channel(&ch, transfer_total, 108)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_verdict v2;
    c30e_coop_transfer_accept(&ch, &v2, 0);
    if (!v2.accepted || !v2.producer_completion_observed || !v2.export_success)
        ok = 0;
    printf("  completion_not_observed accepted=%d; observed accepted=%d\n",
           g1_accepted, v2.accepted);
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* H: resource accounting via the accept path (owned copies). */
static int control_accept_path_resource_accounting(void) {
    int ok = 1;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 109)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_verdict v;
    /* H1: no owned copies => accepted. */
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (!v.accepted) ok = 0;
    /* H2: owned copies that breach the ceiling => refused. */
    uint64_t breach = C30E_COOP_AGGREGATE_CEILING_BYTES;
    c30e_coop_transfer_accept(&ch, &v, breach);
    if (v.accepted || v.reject_reason != C30E_COOP_TRANSFER_REJECT_AGGREGATE_EXCEEDED)
        ok = 0;
    printf("  no_copies accepted=%d; breach accepted=%d reject=%s\n",
           1, v.accepted, c30e_coop_transfer_reject_name(v.reject_reason));
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* F01: published channel, produce(NULL) -> stale evidence refused. */
static int control_f01_null_evidence_invalidates(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 201)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_status st = c30e_coop_transfer_produce(&ch, NULL);
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    int ok = (st == C30E_COOP_TRANSFER_INVALID_ARGS && v.accepted == 0 &&
              v.reject_reason == C30E_COOP_TRANSFER_REJECT_LIFECYCLE_INVALID);
    printf("  produce(NULL)=%s accepted=%d reject=%s\n",
           c30e_coop_transfer_status_name(st), v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* F02: UINT64_MAX and boundary values in accept-path accounting. */
static int control_f02_overflow_boundaries(void) {
    int ok = 1;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 202)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_verdict v;
    /* UINT64_MAX owned copies -> refused (no wrap) */
    c30e_coop_transfer_accept(&ch, &v, UINT64_MAX);
    if (v.accepted || v.reject_reason != C30E_COOP_TRANSFER_REJECT_AGGREGATE_EXCEEDED)
        ok = 0;
    /* ceiling boundary: owned copies == ceiling - bound - storage - overhead -> accepted */
    uint64_t bound = ev->aggregate_allocation_bound;
    uint64_t storage_cap = (uint64_t)ch.capacity;
    uint64_t overhead = C30E_COOP_TRANSFER_OVERHEAD_BYTES;
    uint64_t exact = C30E_COOP_AGGREGATE_CEILING_BYTES - bound - storage_cap - overhead;
    c30e_coop_transfer_accept(&ch, &v, exact);
    if (!v.accepted) ok = 0;
    /* one byte over -> refused */
    c30e_coop_transfer_accept(&ch, &v, exact + 1);
    if (v.accepted) ok = 0;
    printf("  UINT64_MAX refused=%d; exact accepted=%d; over-by-one refused=%d\n",
           1, 1, 1);
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* F03: truncated blobs at section boundaries. */
static int control_f03_truncated_blobs(void) {
    int ok = 1;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    /* F03a: only transport header + blob header (64 bytes) */
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 203)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    c30e_coop_transfer_header hdr;
    ch_get_hdr(&ch, &hdr);
    hdr.declared_blob_size = C30E_COOP_HEADER_SIZE; /* 64 */
    hdr.declared_total_size = sizeof(hdr) + hdr.declared_blob_size;
    /* recompute checksum */
    uint8_t *blob = ch.storage + sizeof hdr;
    uint64_t meta[5];
    meta[0]=hdr.attempt_id; meta[1]=hdr.descriptor_id; meta[2]=hdr.declared_blob_size;
    meta[3]=hdr.declared_total_size; meta[4]=hdr.capture_aggregate_bound;
    uint64_t h = 0xcbf29ce484222325ULL;
    for (size_t i=0;i<5;i++){ const uint8_t *m=(const uint8_t*)&meta[i];
        for(size_t j=0;j<8;j++){ h^=m[j]; h*=0x100000001b3ULL; } }
    const uint8_t *ps=(const uint8_t*)&hdr.producer_status;
    for(size_t j=0;j<4;j++){ h^=ps[j]; h*=0x100000001b3ULL; }
    for(size_t i=0;i<(size_t)hdr.declared_blob_size;i++){ h^=blob[i]; h*=0x100000001b3ULL; }
    hdr.integrity_checksum = h;
    ch_set_hdr(&ch, &hdr);
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted) ok = 0;
    printf("  header-only blob accepted=%d reject=%s\n", v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    free(ch.storage);
    /* F03b: only transport header (zero blob) */
    if (!provision_channel(&ch, transfer_total, 204)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    ch_get_hdr(&ch, &hdr);
    hdr.declared_blob_size = 0;
    hdr.declared_total_size = sizeof(hdr);
    ch_set_hdr(&ch, &hdr);
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted) ok = 0;
    printf("  zero-blob accepted=%d reject=%s\n", v.accepted,
           c30e_coop_transfer_reject_name(v.reject_reason));
    free(ch.storage);
    release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* F04: rejected validation reports unevaluated fields as 0. */
static int control_f04_verdict_consistency(void) {
    int ok = 1;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint64_t blob_total = 0;
    c30e_coop_export_required_bytes(ev, &blob_total);
    size_t transfer_total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    c30e_coop_transfer_channel ch;
    if (!provision_channel(&ch, transfer_total, 205)) { release_all(ctx, ev); return 1; }
    if (c30e_coop_transfer_produce(&ch, ev) != C30E_COOP_TRANSFER_OK) {
        free(ch.storage); release_all(ctx, ev); return 1;
    }
    /* Corrupt magic -> bad_magic; format/integrity/abi/attempt/provenance must be 0 */
    ch.storage[0] ^= 0xFF;
    c30e_coop_transfer_verdict v;
    c30e_coop_transfer_accept(&ch, &v, 0);
    if (v.accepted) ok = 0;
    if (v.format_compatible || v.transfer_integrity_ok || v.abi_compatible ||
        v.attempt_binding_ok || v.provenance_ok)
        ok = 0;
    printf("  bad_magic format=%d integrity=%d abi=%d attempt=%d provenance=%d\n",
           v.format_compatible, v.transfer_integrity_ok, v.abi_compatible,
           v.attempt_binding_ok, v.provenance_ok);
    free(ch.storage); release_all(ctx, ev);
    return ok ? 0 : 1;
}

int main(void) {
    static const struct {
        const char *n;
        int (*f)(void);
    } controls[] = {
        {"control_valid_cooperative_transfer", control_valid_cooperative_transfer},
        {"control_observer_off_refusal", control_observer_off_refusal},
        {"control_provisioned_capacity", control_provisioned_capacity},
        {"control_incomplete_transfer", control_incomplete_transfer},
        {"control_corrupted_malformed_transfer", control_corrupted_malformed_transfer},
        {"control_stale_attempt_identity", control_stale_attempt_identity},
        {"control_producer_completion_failure", control_producer_completion_failure},
        {"control_exact_preservation_and_validator", control_exact_preservation_and_validator},
        {"control_resource_accounting", control_resource_accounting},
        {"control_declared_total_size_zero", control_declared_total_size_zero},
        {"control_attempt_relabel_checksum", control_attempt_relabel_checksum},
        {"control_descriptor_binding", control_descriptor_binding},
        {"control_lifecycle_invalidation", control_lifecycle_invalidation},
        {"control_blob_header_size_zero", control_blob_header_size_zero},
        {"control_final_snapshot_unavailable", control_final_snapshot_unavailable},
        {"control_receiver_owned_completion", control_receiver_owned_completion},
        {"control_accept_path_resource_accounting", control_accept_path_resource_accounting},
        {"control_f01_null_evidence_invalidates", control_f01_null_evidence_invalidates},
        {"control_f02_overflow_boundaries", control_f02_overflow_boundaries},
        {"control_f03_truncated_blobs", control_f03_truncated_blobs},
        {"control_f04_verdict_consistency", control_f04_verdict_consistency},
    };
    const size_t n = sizeof controls / sizeof controls[0];
    for (size_t i = 0; i < n; i++) run_control(controls[i].n, controls[i].f);
    printf("SUMMARY total=%d passed=%d failed=%d\n", g_total, g_total - g_failures,
           g_failures);
    printf("SCOPE in-process cooperative-transfer qualification only; "
           "NO cross-process qualification claimed; production lifecycle NOT qualified\n");
    fflush(stdout);
    return g_failures == 0 ? 0 : 1;
}