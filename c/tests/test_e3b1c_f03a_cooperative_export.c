/*
 * E3B1C-F03A — Debugger-free cooperative evidence export: focused controls.
 *
 * Test-side only. Bounded, deterministic, self-contained, directly controlled.
 * NO subprocesses, NO debugger sessions, NO process signals, NO hang
 * injection, NO forced termination, NO numeric-PID operations, NO model
 * launches, NO Metal dispatch. The genuine recorder/capture implementation
 * (unmodified c30e_cctv_observer.c / c30e_cctv_capture.c) runs IN-PROCESS in
 * memory; the cooperative prototype copies the approved pointer-free logical
 * records into caller-provided bounded storage at the existing release
 * boundary (immediately before c30e_cctv_capture_evidence_release).
 *
 * The frozen validator (unmodified c30e_cctv_validator.c) is exercised through
 * its public API with a conservative profile to demonstrate SHARED LOGICAL
 * RECORD COMPATIBILITY only. That is distinct from complete extraction
 * qualification: no completeness, provenance or debugger-host timing claim is
 * made or established here.
 *
 * Build (test-side, production gating only):
 *   clang -std=c11 -O1 -DC30E_CCTV_ENABLED=1 -Ic \
 *       c/tests/test_e3b1c_f03a_cooperative_export.c \
 *       c/tests/c30e_cctv_cooperative_export.c \
 *       c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
 *       -lpthread -o /tmp/test_e3b1c_f03a_cooperative_export
 *
 * Each control prints "CONTROL <name> PASS|FAIL". Exit 0 only if all pass.
 * Counts are observed facts, never prescribed expectations.
 */
#include "c30e_cctv_cooperative_export.h"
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

/* ---- helpers shared by controls (declared before use) ---- */
static int coop_check_all_scalars(const uint8_t *buf, size_t off,
                                  const c30e_cctv_evidence *ev);
static uint64_t coop_get_u64_pub(const uint8_t *buf, size_t off);
static uint32_t coop_get_u32_pub(const uint8_t *buf, size_t off);

/* Offset of capture_id within the scalar metadata block (see prototype .c). */
#define COOP_SCALARS_CAPTURE_ID_OFFSET 116u

/* ------------------------------------------------------------------ */
/* Shared genuine-capture helper                                       */
/* ------------------------------------------------------------------ */
/* Drives the GENUINE capture lifecycle and finalizes. Returns the evidence
 * (caller owns; must release) or NULL on failure. `*ctx_out` receives the
 * context (caller destroys). Mirrors the accepted production order. */
static c30e_cctv_evidence *genuine_finalize(c30e_cctv_capture **ctx_out,
                                            c30e_cctv_capture_status *st_out) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_BASELINE;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    if (!ctx) {
        if (st_out) *st_out = C30E_CCTV_CAPTURE_INVALID_STATE;
        return NULL;
    }
    c30e_cctv_capture_status st = c30e_cctv_capture_begin(ctx);
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED);
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN);
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_END);
    c30e_cctv_evidence *ev = NULL;
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_finalize(ctx, &ev);
    *ctx_out = ctx;
    if (st_out) *st_out = st;
    if (st != C30E_CCTV_CAPTURE_OK || !ev) return NULL;
    return ev;
}

/* Accepted release order: destroy the context, then release the evidence. */
static void release_all(c30e_cctv_capture *ctx, c30e_cctv_evidence *ev) {
    if (ctx) (void)c30e_cctv_capture_context_destroy(&ctx);
    c30e_cctv_capture_evidence_release(ev);
}

/* ------------------------------------------------------------------ */
/* Control 1: genuine capture and successful finalization + export     */
/* ------------------------------------------------------------------ */
static int control_genuine_capture_and_export(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_status st = C30E_CCTV_CAPTURE_OK;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx, &st);
    if (!ev) {
        release_all(ctx, NULL);
        printf("  genuine finalize failed: status=%d\n", (int)st);
        return 1;
    }
    if (ev->version != C30E_COOP_EXPECTED_EVIDENCE_VERSION ||
        !ev->final_snapshot_available) {
        printf("  evidence not finalized as expected\n");
        release_all(ctx, ev);
        return 1;
    }
    uint64_t required = 0;
    if (!c30e_coop_export_required_bytes(ev, &required)) {
        printf("  required_bytes computation failed\n");
        release_all(ctx, ev);
        return 1;
    }
    /* Account the additional transfer storage against the aggregate ceiling. */
    uint64_t aggregate = ev->aggregate_allocation_bound + required;
    if (aggregate > C30E_COOP_AGGREGATE_CEILING_BYTES) {
        printf("  transfer storage breaches aggregate ceiling\n");
        release_all(ctx, ev);
        return 1;
    }
    uint8_t *buf = malloc(required ? required : 1);
    if (!buf) {
        release_all(ctx, ev);
        return 1;
    }
    c30e_coop_storage storage = {buf, (size_t)required, 0};
    c30e_coop_export_status exp = c30e_coop_export_finalize_evidence(ev, &storage);
    int ok = (exp == C30E_COOP_EXPORT_OK && storage.written == (size_t)required);
    printf("  export=%s written=%zu required=%llu event_count=%zu aggregate=%llu<=64MiB\n",
           c30e_coop_export_status_name(exp), storage.written,
           (unsigned long long)required, ev->event_count,
           (unsigned long long)aggregate);
    free(buf);
    release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 2: exact preservation of exported logical records           */
/* ------------------------------------------------------------------ */
static int control_exact_preservation(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_status st = C30E_CCTV_CAPTURE_OK;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx, &st);
    if (!ev) {
        release_all(ctx, NULL);
        return 1;
    }
    uint64_t required = 0;
    c30e_coop_layout layout;
    if (!c30e_coop_export_required_bytes(ev, &required) ||
        !c30e_coop_export_layout(ev, &layout)) {
        release_all(ctx, ev);
        return 1;
    }
    uint8_t *buf = calloc(1, required ? required : 1);
    if (!buf) {
        release_all(ctx, ev);
        return 1;
    }
    c30e_coop_storage storage = {buf, (size_t)required, 0};
    if (c30e_coop_export_finalize_evidence(ev, &storage) != C30E_COOP_EXPORT_OK) {
        free(buf);
        release_all(ctx, ev);
        return 1;
    }
    int ok = 1;
    if (memcmp(buf + layout.manifest_offset, &ev->manifest, layout.manifest_size) != 0) {
        printf("  manifest mismatch\n"); ok = 0;
    }
    if (memcmp(buf + layout.stats_offset, &ev->final_stats, layout.stats_size) != 0) {
        printf("  stats mismatch\n"); ok = 0;
    }
    if (memcmp(buf + layout.scope_offset, &ev->scope, layout.scope_size) != 0) {
        printf("  scope mismatch\n"); ok = 0;
    }
    for (uint64_t i = 0; i < layout.event_count; i++) {
        if (memcmp(buf + layout.events_offset + i * C30E_COOP_EVENT_RECORD_BYTES,
                   &ev->events[i], C30E_COOP_EVENT_RECORD_BYTES) != 0) {
            printf("  event record %llu mismatch\n", (unsigned long long)i);
            ok = 0;
            break;
        }
    }
    if (coop_check_all_scalars(buf, layout.scalars_offset, ev) != 0) {
        printf("  scalar metadata mismatch (genuine)\n"); ok = 0;
    }
    if (memcmp(buf, C30E_COOP_MAGIC, C30E_COOP_MAGIC_LEN) != 0) {
        printf("  magic mismatch\n"); ok = 0;
    }
    if (coop_get_u64_pub(buf, 28) != layout.event_count) {
        printf("  header event_count mismatch\n"); ok = 0;
    }
    /* F03AR1 Part B: strengthened preservation over NON-ZERO quality and loss
     * facts. A safely allocated synthetic evidence with every quality/loss flag
     * set is exported and ALL scalar metadata must be preserved verbatim. The
     * events array is safely allocated (no invalid pointer access). */
    {
        c30e_cctv_evidence syn;
        memset(&syn, 0, sizeof syn);
        syn.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
        syn.quality_status = C30E_CCTV_CAPTURE_EMISSION_LOSS; /* non-zero */
        syn.final_snapshot_available = 1;
        syn.abandoned = 1;
        syn.emission_loss = 1;
        syn.collection_failure = 1;
        syn.sink_overflow = 1;
        syn.discarded_events = 1;
        syn.cleanup_failed = 1;
        syn.event_count = 2;
        syn.events_drained = 2;
        syn.sink_allocation_bytes = 2 * (uint64_t)sizeof(c30e_cctv_event);
        syn.aggregate_allocation_bound = 0;
        syn.emission_attempts = 5;
        syn.emission_refusals = 3;
        syn.collect_calls = 1;
        syn.cleanup_error_mask = 0x5;
        syn.request_sequence = 77;
        syn.forward_id = 2;
        syn.task_id = 4242;
        memset(syn.capture_id, 0xAB, sizeof syn.capture_id);
        memset(syn.snapshot_run_id, 0xCD, sizeof syn.snapshot_run_id);
        c30e_cctv_event *syn_events =
            calloc(2, sizeof(c30e_cctv_event)); /* safe backing */
        if (!syn_events) { free(buf); release_all(ctx, ev); return 1; }
        memset(syn_events, 0x5A, 2 * sizeof(c30e_cctv_event));
        syn.events = syn_events;
        uint64_t syn_required = 0;
        c30e_coop_layout syn_layout;
        int ok_b = 1;
        if (!c30e_coop_export_required_bytes(&syn, &syn_required) ||
            !c30e_coop_export_layout(&syn, &syn_layout)) {
            ok_b = 0;
        } else {
            uint8_t *sbuf = calloc(1, syn_required ? syn_required : 1);
            if (!sbuf) {
                ok_b = 0;
            } else {
                c30e_coop_storage ss = {sbuf, (size_t)syn_required, 0};
                if (c30e_coop_export_finalize_evidence(&syn, &ss) !=
                    C30E_COOP_EXPORT_OK) {
                    printf("  synthetic non-zero-loss export failed\n"); ok_b = 0;
                } else {
                    if (coop_check_all_scalars(sbuf, syn_layout.scalars_offset,
                                               &syn) != 0) {
                        printf("  scalar metadata mismatch (non-zero loss)\n");
                        ok_b = 0;
                    }
                    for (uint64_t i = 0; i < syn_layout.event_count; i++) {
                        if (memcmp(sbuf + syn_layout.events_offset +
                                       i * C30E_COOP_EVENT_RECORD_BYTES,
                                   &syn_events[i], C30E_COOP_EVENT_RECORD_BYTES) != 0) {
                            printf("  synthetic event record %llu mismatch\n",
                                   (unsigned long long)i);
                            ok_b = 0;
                            break;
                        }
                    }
                }
                free(sbuf);
            }
        }
        free(syn_events);
        if (!ok_b) ok = 0;
        else printf("  non-zero quality/loss facts preserved verbatim (all scalars)\n");
    }
    printf("  event_count=%zu records byte-exact; manifest/stats/scope/all-scalars preserved\n",
           (size_t)layout.event_count);
    free(buf);
    release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 3: observer-OFF behaviour (fail-closed, no success)         */
/* ------------------------------------------------------------------ */
static int control_observer_off(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_OFF;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    c30e_cctv_capture_status begin_st = ctx ? c30e_cctv_capture_begin(ctx)
                                            : C30E_CCTV_CAPTURE_INVALID_STATE;
    c30e_cctv_evidence *ev = NULL;
    c30e_cctv_capture_status fin_st =
        ctx ? c30e_cctv_capture_finalize(ctx, &ev) : C30E_CCTV_CAPTURE_INVALID_STATE;
    int ok = (begin_st == C30E_CCTV_CAPTURE_DISABLED) &&
             (fin_st == C30E_CCTV_CAPTURE_DISABLED) && (ev == NULL);
    uint8_t buf[256];
    memset(buf, 0xAA, sizeof buf);
    c30e_coop_storage storage = {buf, sizeof buf, 0};
    c30e_coop_export_status e1 = c30e_coop_export_finalize_evidence(NULL, &storage);
    int ok2 = (e1 != C30E_COOP_EXPORT_OK) && (storage.written == 0);
    c30e_cctv_evidence zero_ev;
    memset(&zero_ev, 0, sizeof zero_ev);
    storage.written = 12345; /* poison: confirm the prototype resets it */
    c30e_coop_export_status e2 = c30e_coop_export_finalize_evidence(&zero_ev, &storage);
    int ok3 = (e2 == C30E_COOP_EXPORT_NOT_FINALIZED) && (storage.written == 0);
    printf("  begin=%d finalize=%d ev=%p; export(NULL)=%s export(zeroed)=%s written=%zu\n",
           (int)begin_st, (int)fin_st, (void *)ev,
           c30e_coop_export_status_name(e1), c30e_coop_export_status_name(e2),
           storage.written);
    if (ctx) (void)c30e_cctv_capture_context_destroy(&ctx);
    return (ok && ok2 && ok3) ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 4: capacity boundary and overflow refusal                   */
/* ------------------------------------------------------------------ */
static int control_capacity_boundary_and_overflow(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_status st = C30E_CCTV_CAPTURE_OK;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx, &st);
    if (!ev) {
        release_all(ctx, NULL);
        return 1;
    }
    uint64_t required = 0;
    if (!c30e_coop_export_required_bytes(ev, &required)) {
        release_all(ctx, ev);
        return 1;
    }
    uint8_t *buf = malloc((size_t)required + 256);
    if (!buf) {
        release_all(ctx, ev);
        return 1;
    }
    int ok = 1;
    /* insufficient capacity: refuse, write nothing, buffer untouched */
    memset(buf, 0xAA, (size_t)required + 256);
    c30e_coop_storage s1 = {buf, (size_t)(required - 1), 0};
    c30e_coop_export_status r1 = c30e_coop_export_finalize_evidence(ev, &s1);
    int untouched = 1;
    for (uint64_t i = 0; i < required + 256; i++)
        if (buf[i] != 0xAA) { untouched = 0; break; }
    if (r1 != C30E_COOP_EXPORT_CAPACITY_INSUFFICIENT || s1.written != 0 || !untouched) {
        printf("  R-1 not refused cleanly (status=%s written=%zu untouched=%d)\n",
               c30e_coop_export_status_name(r1), s1.written, untouched);
        ok = 0;
    }
    c30e_coop_storage s2 = {buf, (size_t)required, 0};
    c30e_coop_export_status r2 = c30e_coop_export_finalize_evidence(ev, &s2);
    if (r2 != C30E_COOP_EXPORT_OK || s2.written != (size_t)required) ok = 0;
    c30e_coop_storage s3 = {buf, (size_t)required + 128, 0};
    c30e_coop_export_status r3 = c30e_coop_export_finalize_evidence(ev, &s3);
    if (r3 != C30E_COOP_EXPORT_OK || s3.written != (size_t)required) ok = 0;
    /* overflow refusal: synthetic event_count beyond the 965 bound */
    c30e_cctv_evidence over;
    memset(&over, 0, sizeof over);
    over.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
    over.final_snapshot_available = 1;
    over.event_count = C30E_COOP_MAX_EVENTS + 1;
    over.events = NULL;
    c30e_coop_storage s4 = {buf, sizeof buf, 0};
    c30e_coop_export_status r4 = c30e_coop_export_finalize_evidence(&over, &s4);
    if (r4 != C30E_COOP_EXPORT_OVERFLOW_REFUSED || s4.written != 0) ok = 0;
    /* malformed: count>0 with null events */
    c30e_cctv_evidence mal;
    memset(&mal, 0, sizeof mal);
    mal.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
    mal.final_snapshot_available = 1;
    mal.event_count = 5;
    mal.events = NULL;
    c30e_coop_storage s5 = {buf, sizeof buf, 0};
    c30e_coop_export_status r5 = c30e_coop_export_finalize_evidence(&mal, &s5);
    if (r5 != C30E_COOP_EXPORT_MALFORMED_EVIDENCE || s5.written != 0) ok = 0;

    /* ---- F01 (E3B1C-F03AR1/F03B): aggregate 64 MiB ceiling enforcement ----
     * Synthetic event_count=0 evidence gives a fixed serialized blob size R0.
     * The aggregate accounting is bound + PROVISIONED CAPACITY (F03B residual:
     * the actual provisioned transfer storage, not merely serialized bytes) and
     * must not exceed the ceiling. */
    c30e_cctv_evidence agg;
    memset(&agg, 0, sizeof agg);
    agg.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
    agg.final_snapshot_available = 1;
    agg.event_count = 0;
    agg.events_drained = 0;
    agg.sink_allocation_bytes = 0;
    agg.events = NULL;
    uint64_t r0 = 0;
    if (!c30e_coop_export_required_bytes(&agg, &r0)) ok = 0;
    /* F01a exact ceiling: bound + capacity(R0) == ceiling => allowed */
    agg.aggregate_allocation_bound = C30E_COOP_AGGREGATE_CEILING_BYTES - r0;
    c30e_coop_storage sa = {buf, (size_t)r0, 0};
    c30e_coop_export_status ra = c30e_coop_export_finalize_evidence(&agg, &sa);
    if (ra != C30E_COOP_EXPORT_OK || sa.written != (size_t)r0) ok = 0;
    /* F01b ceiling breach (bound = 64 MiB, any provisioned capacity > 0) */
    agg.aggregate_allocation_bound = C30E_COOP_AGGREGATE_CEILING_BYTES;
    c30e_coop_storage sb = {buf, (size_t)r0, 0};
    c30e_coop_export_status rb = c30e_coop_export_finalize_evidence(&agg, &sb);
    if (rb != C30E_COOP_EXPORT_AGGREGATE_EXCEEDED || sb.written != 0) ok = 0;
    /* F01c arithmetic overflow: bound near UINT64_MAX must not wrap */
    agg.aggregate_allocation_bound = UINT64_MAX;
    c30e_coop_storage sc = {buf, (size_t)r0, 0};
    c30e_coop_export_status rc = c30e_coop_export_finalize_evidence(&agg, &sc);
    if (rc != C30E_COOP_EXPORT_AGGREGATE_EXCEEDED || sc.written != 0) ok = 0;
    /* F01d (F03B residual repro) capacity-slack breach: bound accounts for the
     * serialized blob (ceiling - R0) but the PROVISIONED capacity is R0+1, so
     * the true aggregate is ceiling+1 and must be refused even though the
     * serialized bytes alone would fit. */
    agg.aggregate_allocation_bound = C30E_COOP_AGGREGATE_CEILING_BYTES - r0;
    c30e_coop_storage sd = {buf, (size_t)r0 + 1, 0};
    c30e_coop_export_status rd = c30e_coop_export_finalize_evidence(&agg, &sd);
    if (rd != C30E_COOP_EXPORT_AGGREGATE_EXCEEDED || sd.written != 0) ok = 0;

    /* ---- F02 (E3B1C-F03AR1): source extent / evidence consistency ----
     * Safely allocated synthetic inputs (no invalid pointer access). */
    c30e_cctv_event *safe2 = calloc(2, sizeof(c30e_cctv_event));
    if (!safe2) ok = 0;
    /* F02a count mismatch: event_count=2, events_drained=1 */
    c30e_cctv_evidence ev2;
    memset(&ev2, 0, sizeof ev2);
    ev2.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
    ev2.final_snapshot_available = 1;
    ev2.event_count = 2;
    ev2.events_drained = 1;
    ev2.sink_allocation_bytes = 2 * (uint64_t)sizeof(c30e_cctv_event);
    ev2.events = safe2;
    c30e_coop_storage s6 = {buf, sizeof buf, 0};
    c30e_coop_export_status r6 = c30e_coop_export_finalize_evidence(&ev2, &s6);
    if (r6 != C30E_COOP_EXPORT_EVIDENCE_INCONSISTENT || s6.written != 0) ok = 0;
    /* F02b extent insufficient: count==drained==2 but recorded extent=512 */
    c30e_cctv_evidence ev3;
    memset(&ev3, 0, sizeof ev3);
    ev3.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
    ev3.final_snapshot_available = 1;
    ev3.event_count = 2;
    ev3.events_drained = 2;
    ev3.sink_allocation_bytes = 512; /* backs only one 512-byte record */
    ev3.events = safe2;              /* safe backing prevents any OOB read */
    c30e_coop_storage s7 = {buf, sizeof buf, 0};
    c30e_coop_export_status r7 = c30e_coop_export_finalize_evidence(&ev3, &s7);
    if (r7 != C30E_COOP_EXPORT_EVIDENCE_INCONSISTENT || s7.written != 0) ok = 0;
    free(safe2);

    printf("  R=%llu; R-1=%s R=%s R+128=%s; 966=%s; malformed=%s\n",
           (unsigned long long)required,
           c30e_coop_export_status_name(r1), c30e_coop_export_status_name(r2),
           c30e_coop_export_status_name(r3), c30e_coop_export_status_name(r4),
           c30e_coop_export_status_name(r5));
    printf("  F01 aggregate: exact=%s breach=%s overflow=%s slack=%s; "
           "F02 consistency: count-mismatch=%s extent-insufficient=%s\n",
           c30e_coop_export_status_name(ra), c30e_coop_export_status_name(rb),
           c30e_coop_export_status_name(rc), c30e_coop_export_status_name(rd),
           c30e_coop_export_status_name(r6), c30e_coop_export_status_name(r7));
    free(buf);
    release_all(ctx, ev);
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 5: missing or invalid finalized evidence                    */
/* ------------------------------------------------------------------ */
static int control_missing_invalid_evidence(void) {
    uint8_t buf[512];
    int ok = 1;
    memset(buf, 0xAA, sizeof buf);
    c30e_coop_storage s = {buf, sizeof buf, 0};
    c30e_coop_export_status r = c30e_coop_export_finalize_evidence(NULL, &s);
    if (r == C30E_COOP_EXPORT_OK || s.written != 0) ok = 0;
    c30e_cctv_evidence ev;
    memset(&ev, 0, sizeof ev);
    ev.version = 999;
    ev.final_snapshot_available = 1;
    s.written = 0;
    r = c30e_coop_export_finalize_evidence(&ev, &s);
    if (r != C30E_COOP_EXPORT_NOT_FINALIZED || s.written != 0) ok = 0;
    memset(&ev, 0, sizeof ev);
    ev.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
    ev.final_snapshot_available = 0;
    s.written = 0;
    r = c30e_coop_export_finalize_evidence(&ev, &s);
    if (r != C30E_COOP_EXPORT_NOT_FINALIZED || s.written != 0) ok = 0;
    memset(&ev, 0, sizeof ev);
    ev.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
    ev.final_snapshot_available = 1;
    c30e_coop_storage s0 = {buf, 0, 0};
    r = c30e_coop_export_finalize_evidence(&ev, &s0);
    if (r == C30E_COOP_EXPORT_OK || s0.written != 0) ok = 0;
    printf("  NULL/wrong-version/no-snapshot/zero-capacity all refused, written=0\n");
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 6: failure without partial successful publication           */
/* ------------------------------------------------------------------ */
static int control_no_partial_success(void) {
    int ok = 1;
    uint8_t buf[1024];
    const uint64_t counts[] = {C30E_COOP_MAX_EVENTS + 1, 5, 965};
    for (int t = 0; t < 3; t++) {
        memset(buf, 0xAA, sizeof buf);
        c30e_cctv_evidence ev;
        memset(&ev, 0, sizeof ev);
        ev.version = C30E_COOP_EXPECTED_EVIDENCE_VERSION;
        ev.final_snapshot_available = 1;
        ev.event_count = counts[t];
        ev.events = NULL; /* count>0 with null events => malformed (or overflow) */
        c30e_coop_storage s = {buf, sizeof buf, 0};
        c30e_coop_export_status r = c30e_coop_export_finalize_evidence(&ev, &s);
        int untouched = 1;
        for (size_t i = 0; i < sizeof buf; i++)
            if (buf[i] != 0xAA) { untouched = 0; break; }
        if (r == C30E_COOP_EXPORT_OK || s.written != 0 || !untouched) {
            printf("  failure path %d published partially (status=%s written=%zu)\n",
                   t, c30e_coop_export_status_name(r), s.written);
            ok = 0;
        }
    }
    printf("  all failure paths: written=0, buffer untouched, no magic published\n");
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 7: correct evidence ownership and release                   */
/* ------------------------------------------------------------------ */
static int control_ownership_and_release(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_status st = C30E_CCTV_CAPTURE_OK;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx, &st);
    if (!ev) {
        release_all(ctx, NULL);
        return 1;
    }
    uint64_t required = 0;
    c30e_coop_layout layout;
    if (!c30e_coop_export_required_bytes(ev, &required) ||
        !c30e_coop_export_layout(ev, &layout)) {
        release_all(ctx, ev);
        return 1;
    }
    uint8_t *buf = calloc(1, required ? required : 1);
    if (!buf) {
        release_all(ctx, ev);
        return 1;
    }
    c30e_coop_storage storage = {buf, (size_t)required, 0};
    if (c30e_coop_export_finalize_evidence(ev, &storage) != C30E_COOP_EXPORT_OK) {
        free(buf);
        release_all(ctx, ev);
        return 1;
    }
    int ok = 1;
    size_t count_before = ev->event_count;
    uint64_t drained_before = ev->events_drained;
    /* Exported events are independent copies: mutate the blob's first record;
     * the evidence record must be unchanged (no aliasing). */
    if (layout.event_count > 0) {
        buf[layout.events_offset] ^= 0xFF;
        if (memcmp(buf + layout.events_offset, &ev->events[0],
                   C30E_COOP_EVENT_RECORD_BYTES) == 0) {
            printf("  blob event aliases evidence (not an independent copy)\n");
            ok = 0;
        }
    }
    if (ev->event_count != count_before || ev->events_drained != drained_before) {
        printf("  export mutated evidence scalars\n"); ok = 0;
    }
    /* Accepted release order: destroy context, then release evidence. The
     * blob remains valid and independent after the evidence is freed. */
    release_all(ctx, ev);
    if (coop_get_u64_pub(buf, 28) != layout.event_count) ok = 0;
    printf("  export const/non-retaining; independent copies; release boundary clean\n");
    free(buf);
    return ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Control 8: frozen-validator structural compatibility (honest)       */
/* ------------------------------------------------------------------ */
static int control_frozen_validator_compatibility(void) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_status st = C30E_CCTV_CAPTURE_OK;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx, &st);
    if (!ev) {
        release_all(ctx, NULL);
        return 1;
    }
    uint64_t required = 0;
    c30e_coop_layout layout;
    if (!c30e_coop_export_required_bytes(ev, &required) ||
        !c30e_coop_export_layout(ev, &layout)) {
        release_all(ctx, ev);
        return 1;
    }
    uint8_t *buf = calloc(1, required ? required : 1);
    if (!buf) {
        release_all(ctx, ev);
        return 1;
    }
    c30e_coop_storage storage = {buf, (size_t)required, 0};
    if (c30e_coop_export_finalize_evidence(ev, &storage) != C30E_COOP_EXPORT_OK) {
        free(buf);
        release_all(ctx, ev);
        return 1;
    }
    /* F03 (E3B1C-F03AR1): alignment-safe decode. The exported manifest and
     * stats sections sit at offsets that do NOT satisfy the typed alignment
     * (observed manifest=212, stats=332; required alignment=8). Casting those
     * locations to typed pointers is unaligned access (UB; flagged by UBSan).
     * Decode into properly aligned local structures with bounded memcpy
     * instead. The frozen validator is unchanged and the cooperative wire
     * format is preserved. */
    c30e_cctv_run_manifest manifest; /* aligned local */
    c30e_cctv_stats stats;           /* aligned local */
    memcpy(&manifest, buf + layout.manifest_offset, sizeof manifest);
    memcpy(&stats, buf + layout.stats_offset, sizeof stats);
    /* The validator must receive the ACTUAL exported snapshot identity, not an
     * identity substituted from another record. Cross-check the exported
     * snapshot_run_id (scalar block) against the decoded manifest run id. */
    uint8_t exported_snapshot_run_id[16];
    memcpy(exported_snapshot_run_id,
           buf + layout.scalars_offset + 132, 16);
    int identity_ok =
        memcmp(exported_snapshot_run_id, manifest.run_id,
               C30E_CCTV_RUN_ID_BYTES) == 0;

    static c30e_v_event_view views[C30E_COOP_MAX_EVENTS];
    for (uint64_t i = 0; i < layout.event_count; i++) {
        views[i].bytes = buf + layout.events_offset + i * C30E_COOP_EVENT_RECORD_BYTES;
        views[i].length = C30E_COOP_EVENT_RECORD_BYTES;
    }
    /* Conservative profile: structural compatibility only. Mirror the frozen
     * validator's accepted required dimensions, but make NO expectation,
     * lifecycle, coverage, accounting or completeness assertion. */
    c30e_v_profile profile;
    memset(&profile, 0, sizeof profile);
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = manifest.schema_version;
    memcpy(profile.run_id, manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    profile.supported_family_mask =
        (1u << (C30E_EV_TASK - 1)) | (1u << (C30E_EV_GPU - 1));
    profile.required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_expectations = 0;
    profile.require_snapshot = 1;
    profile.expectations_complete = 0;
    profile.task_existence_family_mask = 1u;
    profile.task_required_lifecycle_mask = 0; /* no prescribed lifecycle */
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.task_coverage = C30E_V_REL_COVERAGE_UNKNOWN;
    profile.parent_coverage = C30E_V_REL_COVERAGE_UNKNOWN;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_PERMITTED;
    profile.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    profile.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    profile.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    profile.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    profile.gpu_rule_mask = 0;
    profile.accounting_policy = C30E_V_ACCOUNTING_NONE; /* conservation unqualified */
    profile.footage_scope = 0;

    /* Minimal provenance: only facts the cooperative route actually has.
     * No order/no-wrap/accounting/timing assertions (those belong to the
     * blocked debugger route and are deliberately NOT reproduced). */
    c30e_v_provenance prov;
    memset(&prov, 0, sizeof prov);
    prov.version = C30E_V_PROVENANCE_VERSION;
    memcpy(prov.source_id, buf + layout.scalars_offset + COOP_SCALARS_CAPTURE_ID_OFFSET, 16);
    memcpy(prov.run_id, manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;

    c30e_v_input input;
    memset(&input, 0, sizeof input);
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &manifest;
    input.manifest_length = sizeof manifest;
    input.events = views;
    input.event_count = layout.event_count;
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
            printf("  structural finding: %s\n", c30e_v_finding_kind_name(k));
        }
    }
    int honest = (report.classification != C30E_V_COMPLETE_FOR_PROFILE);
    printf("  api=%s class=%s dims_eval=%u unqual=%u complete=%u findings=%zu "
           "identity_bound=%d (shared logical-record compatibility only; "
           "NOT extraction qualification)\n",
           c30e_v_status_name(api), c30e_v_classification_name(report.classification),
           report.dimensions_evaluated, report.unqualified_dimensions,
           report.completeness_established, report.findings_written, identity_ok);
    free(buf);
    release_all(ctx, ev);
    return (structural_ok && honest && identity_ok) ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Helper definitions                                                  */
/* ------------------------------------------------------------------ */
/* F03AR1: strengthened exact-preservation check covering ALL exported scalar
 * metadata (every field of the 148-byte scalar block), so non-zero quality and
 * loss facts are verified verbatim, not a subset. Returns 0 iff every field
 * matches the evidence exactly. Offsets mirror the prototype's scalar layout. */
static int coop_check_all_scalars(const uint8_t *buf, size_t off,
                                  const c30e_cctv_evidence *ev) {
    uint64_t u64;
    if (coop_get_u32_pub(buf, off) != (uint32_t)ev->quality_status) return 1;
    if (buf[off + 4] != ev->final_snapshot_available) return 1;
    if (buf[off + 5] != ev->abandoned) return 1;
    if (buf[off + 6] != ev->emission_loss) return 1;
    if (buf[off + 7] != ev->collection_failure) return 1;
    if (buf[off + 8] != ev->sink_overflow) return 1;
    if (buf[off + 9] != ev->discarded_events) return 1;
    if (buf[off + 10] != ev->cleanup_failed) return 1;
    if (buf[off + 11] != 0) return 1; /* reserved must be zero */
    u64 = coop_get_u64_pub(buf, off + 12);
    if (u64 != ev->events_drained) return 1;
    u64 = coop_get_u64_pub(buf, off + 20);
    if (u64 != ev->emission_attempts) return 1;
    u64 = coop_get_u64_pub(buf, off + 28);
    if (u64 != ev->emission_refusals) return 1;
    u64 = coop_get_u64_pub(buf, off + 36);
    if (u64 != ev->aggregate_allocation_bound) return 1;
    u64 = coop_get_u64_pub(buf, off + 44);
    if (u64 != ev->recorder_allocation_limit) return 1;
    u64 = coop_get_u64_pub(buf, off + 52);
    if (u64 != ev->recorder_allocated_bytes) return 1;
    u64 = coop_get_u64_pub(buf, off + 60);
    if (u64 != ev->sink_allocation_bytes) return 1;
    u64 = coop_get_u64_pub(buf, off + 68);
    if (u64 != ev->context_allocation_bytes) return 1;
    u64 = coop_get_u64_pub(buf, off + 76);
    if (u64 != ev->evidence_allocation_bytes) return 1;
    if (coop_get_u32_pub(buf, off + 84) != ev->collect_calls) return 1;
    if (coop_get_u32_pub(buf, off + 88) != ev->cleanup_error_mask) return 1;
    u64 = coop_get_u64_pub(buf, off + 92);
    if (u64 != ev->request_sequence) return 1;
    if (coop_get_u32_pub(buf, off + 100) != ev->forward_id) return 1;
    if (coop_get_u32_pub(buf, off + 104) != 0) return 1; /* reserved */
    u64 = coop_get_u64_pub(buf, off + 108);
    if (u64 != ev->task_id) return 1;
    if (memcmp(buf + off + 116, ev->capture_id, 16) != 0) return 1;
    if (memcmp(buf + off + 132, ev->snapshot_run_id, 16) != 0) return 1;
    return 0;
}

static uint64_t coop_get_u64_pub(const uint8_t *buf, size_t off) {
    uint64_t v;
    memcpy(&v, buf + off, 8);
    return v;
}

static uint32_t coop_get_u32_pub(const uint8_t *buf, size_t off) {
    uint32_t v;
    memcpy(&v, buf + off, 4);
    return v;
}

/* ------------------------------------------------------------------ */
int main(void) {
    static const struct {
        const char *n;
        int (*f)(void);
    } controls[] = {
        {"control_genuine_capture_and_export", control_genuine_capture_and_export},
        {"control_exact_preservation", control_exact_preservation},
        {"control_observer_off", control_observer_off},
        {"control_capacity_boundary_and_overflow", control_capacity_boundary_and_overflow},
        {"control_missing_invalid_evidence", control_missing_invalid_evidence},
        {"control_no_partial_success", control_no_partial_success},
        {"control_ownership_and_release", control_ownership_and_release},
        {"control_frozen_validator_compatibility", control_frozen_validator_compatibility},
    };
    const size_t n = sizeof controls / sizeof controls[0];
    for (size_t i = 0; i < n; i++) run_control(controls[i].n, controls[i].f);
    printf("SUMMARY total=%d passed=%d failed=%d\n", g_total, g_total - g_failures,
           g_failures);
    printf("SCOPE cooperative-prototype logical-record compatibility only; "
           "production lifecycle NOT qualified; no debugger/extraction/timing claim\n");
    fflush(stdout);
    return g_failures == 0 ? 0 : 1;
}