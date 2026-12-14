/*
 * E2.3b1-R2 source-bound residual cleanup counterexamples.
 *
 * This harness is intentionally built against the UNCHANGED R1 adapter source
 * (extracted from the R1 commit by the runner). It takes one case id (A-D) so
 * every counterexample executes in an isolated process with fresh recorder
 * globals. It prints exact observed state; it does not assert a corrected
 * outcome. The permanent corrected regressions live in the fixture suite.
 */
#define _GNU_SOURCE
#include "c30e_cctv_capture.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static void dump_state(const char *phase, c30e_cctv_capture *ctx) {
    c30e_cctv_stats s;
    memset(&s, 0, sizeof(s));
    c30e_cctv_get_stats(&s);
    printf("%s tier=%d collector_owner=%d pending=%" PRIu64
           " outstanding=%" PRIu64 " committed=%" PRIu64
           " collected=%" PRIu64 " lost=%" PRIu64
           " shutdown_refusals=%" PRIu64 " cleanup_mask=%" PRIu32
           " status=%d state=%d\n",
           phase, (int)c30e_cctv_get_tier(),
           (int)c30e_cctv_collector_is_owner(),
           s.pending, s.outstanding, s.committed, s.collected, s.lost,
           s.shutdown_refusals,
           c30e_cctv_capture_get_cleanup_error_mask(ctx),
           (int)c30e_cctv_capture_get_status(ctx),
           (int)c30e_cctv_capture_get_state(ctx));
}

static void make_cfg(c30e_cctv_capture_config *cfg, uint32_t ring,
                     uint32_t sink) {
    c30e_cctv_capture_config_set_defaults(cfg);
    cfg->runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg->ring_capacity = ring;
    cfg->sink_capacity = sink;
}

static c30e_cctv_capture *start(c30e_cctv_capture_config *cfg) {
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, cfg);
    if (!ctx) return NULL;
    if (c30e_cctv_capture_begin(ctx) != C30E_CCTV_CAPTURE_OK) return NULL;
    return ctx;
}

static void emit_n(c30e_cctv_capture *ctx, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        (void)c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED);
}

static void observe(const char *label, c30e_cctv_capture *ctx) {
    c30e_cctv_evidence *ev = NULL;
    c30e_cctv_capture_status st = c30e_cctv_capture_finalize(ctx, &ev);
    printf("%s finalize_status=%d evidence_returned=%d final_snapshot=%d\n",
           label, (int)st, ev ? 1 : 0, ev ? ev->final_snapshot_available : -1);
    if (ev) c30e_cctv_capture_evidence_release(ev);
    dump_state(label, ctx);
    printf("%s destroy_with_reset=", label);
    c30e_cctv_capture_test_reset();
    c30e_cctv_capture_status ds = c30e_cctv_capture_context_destroy(ctx);
    (void)ds;
    c30e_cctv_stats s;
    memset(&s, 0, sizeof(s));
    c30e_cctv_get_stats(&s);
    printf("%d tier_after=%d collector_owner_after=%d pending_after=%" PRIu64
           " outstanding_after=%" PRIu64 " shutdown_refusals_after=%" PRIu64
           " shutdown_disposition=%s\n",
           (int)ds, (int)c30e_cctv_get_tier(),
           (int)c30e_cctv_collector_is_owner(),
           s.pending, s.outstanding, s.shutdown_refusals,
           c30e_cctv_get_tier() == C30E_CCTV_TIER_OFF
               ? "released" : "refused-owned-retained");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const char *which = argv[1];
    c30e_cctv_capture_config cfg;

    if (strcmp(which, "A") == 0) {
        /* Multiple committed records, collection failure, then retire failure. */
        make_cfg(&cfg, 16, 15);
        c30e_cctv_capture *ctx = start(&cfg);
        if (!ctx) return 3;
        emit_n(ctx, 3);
        c30e_cctv_capture_test_fail_operations(
            C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT |
            C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
        observe("A", ctx);
        return 0;
    }
    if (strcmp(which, "B") == 0) {
        /* Multiple committed records, collection failure, then discard failure. */
        make_cfg(&cfg, 16, 15);
        c30e_cctv_capture *ctx = start(&cfg);
        if (!ctx) return 3;
        emit_n(ctx, 3);
        c30e_cctv_capture_test_fail_operations(
            C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT |
            C30E_CCTV_CAPTURE_TEST_FAIL_DISCARD);
        observe("B", ctx);
        return 0;
    }
    if (strcmp(which, "C") == 0) {
        /* Fixture-only undersized sink leaves pending records; discard failure. */
        make_cfg(&cfg, 16, 2);
        c30e_cctv_capture *ctx = start(&cfg);
        if (!ctx) return 3;
        emit_n(ctx, 6);
        c30e_cctv_capture_test_fail_operations(
            C30E_CCTV_CAPTURE_TEST_FAIL_DISCARD);
        observe("C", ctx);
        return 0;
    }
    if (strcmp(which, "D") == 0) {
        /* Open reservation + pending committed records + retire failure. */
        make_cfg(&cfg, 16, 15);
        c30e_cctv_capture *ctx = start(&cfg);
        if (!ctx) return 3;
        emit_n(ctx, 3);
        c30e_cctv_capture_test_fail_operations(
            C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
        (void)c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED);
        c30e_cctv_capture_test_reset();
        c30e_cctv_capture_test_fail_operations(
            C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT |
            C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
        observe("D", ctx);
        return 0;
    }
    return 2;
}
