/*
 * E2.3c1-A-R3 R2-F01 pre-admission lifecycle reservation counterexample
 * reproduction (standalone; real recorder; no test hooks required).
 *
 * Reproduces the two independently reported counterexamples against the
 * committed adapter and recorder:
 *
 *   CE1: four lifecycle emissions are accepted before the first forward;
 *        forward admission succeeds; the legitimate request terminal is
 *        subsequently refused (the post-admission lifecycle cap traps it).
 *   CE2: 1,022 lifecycle emissions are accepted before the first forward
 *        (near-full 1,023-usable-event ring); forward admission succeeds;
 *        forward completion encounters emission loss.
 *
 * Mode "baseline" (adapter at the R3 assignment baseline) asserts that both
 * counterexamples reproduce exactly and exits 0 only if they do.
 * Mode "fixed" (corrected adapter) asserts that typed admission is refused
 * explicitly in both cases without fabricated recorder loss, that the
 * legacy lifecycle-only behavior is preserved, and that the legitimate
 * request terminal remains emittable.
 *
 * Only existing public capture API is used, so this program builds against
 * both the baseline and corrected adapter headers without modification.
 */
#include "c30e_cctv_capture.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static int g_fail;

#define CHECK(c, m) do { \
    if (!(c)) { fprintf(stderr, "  FAIL: %s (line %d)\n", (m), __LINE__); \
                g_fail++; } \
} while (0)
#define CHECK_EQ(a, b, m) do { \
    uint64_t _a = (uint64_t)(a), _b = (uint64_t)(b); \
    if (_a != _b) { fprintf(stderr, "  FAIL: %s (%" PRIu64 " != %" PRIu64 \
                            ", line %d)\n", (m), _a, _b, __LINE__); \
                    g_fail++; } \
} while (0)

static int equations_balance(const c30e_cctv_stats *s) {
    uint64_t attempted_right =
        s->accepted + s->dropped_capacity + s->dropped_retired +
        s->dropped_shutdown + s->dropped_conflict + s->dropped_invalid;
    return attempted_right == s->attempted &&
           s->accepted == s->committed + s->abandoned + s->outstanding &&
           s->committed == s->collected + s->lost + s->pending &&
           s->registrations_attempted == s->registrations + s->dropped_admission;
}

static void enabled_config(c30e_cctv_capture_config *cfg,
                           uint32_t ring_capacity) {
    c30e_cctv_capture_config_set_defaults(cfg);
    cfg->runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg->ring_capacity = ring_capacity;
    cfg->sink_capacity = ring_capacity - 1u;
}

/* CE1: excess lifecycle emissions before first-forward admission. */
static void ce1_excess_lifecycle(int fixed) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "CE1 context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK,
             "CE1 begin");
    /* Legacy pre-forward lifecycle emissions are accepted in both modes
     * (accepted legacy lifecycle-only behavior is preserved). */
    for (int i = 0; i < 4; i++)
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK, "CE1 pre-forward lifecycle accepted");
    c30e_cctv_capture_handle f = {0};
    c30e_cctv_capture_status admission =
        c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f);
    if (!fixed) {
        /* Baseline defect: admission succeeds despite the compromised
         * reservation, and the legitimate request terminal is trapped
         * behind the post-admission lifecycle cap. */
        CHECK_EQ(admission, C30E_CCTV_CAPTURE_OK,
                 "CE1 baseline: forward admission succeeds (defect)");
        CHECK(f.token != 0, "CE1 baseline: handle fabricated");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
                 C30E_CCTV_CAPTURE_OK, "CE1 baseline: forward completes");
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "CE1 baseline: legitimate request terminal refused (defect)");
    } else {
        /* Corrected: the bounded profile cannot be admitted when earlier
         * lifecycle emissions compromised its reserved capacity. The
         * refusal is explicit, emits nothing and fabricates no loss; the
         * context remains in accepted legacy lifecycle-only mode, so the
         * legitimate request terminal stays emittable. */
        CHECK_EQ(admission, C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "CE1 fixed: typed admission refused explicitly");
        CHECK_EQ(f.token, 0, "CE1 fixed: no handle fabricated");
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK,
                 "CE1 fixed: legitimate request terminal remains emittable");
    }
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "CE1 finalize");
    if (ev) {
        CHECK_EQ(ev->emission_loss, 0, "CE1: no emission loss fabricated");
        CHECK_EQ(ev->scope.unexpected_loss, 0,
                 "CE1: no unexpected loss fabricated");
        CHECK_EQ(ev->scope.observation_failure, 0,
                 "CE1: no observation failure fabricated");
        CHECK_EQ(ev->scope.selected_forward_count, fixed ? 0 : 1,
                 "CE1: selected forward count");
        CHECK(equations_balance(&ev->final_stats),
              "CE1: recorder equations balance");
        c30e_cctv_capture_evidence_release(ev);
    }
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_OK, "CE1 destroy");
    printf("CE1 (%s): admission=%d\n", fixed ? "fixed" : "baseline",
           (int)admission);
}

/* CE2: near-full ring before attempted typed admission. */
static void ce2_near_full_ring(int fixed) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "CE2 context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK,
             "CE2 begin");
    for (int i = 0; i < 1022; i++) {
        if (c30e_cctv_capture_emit_task_state(ctx,
                                              C30E_TASK_COMPLETED) !=
            C30E_CCTV_CAPTURE_OK) {
            CHECK(0, "CE2 pre-forward lifecycle accepted");
            break;
        }
    }
    c30e_cctv_capture_handle f = {0};
    c30e_cctv_capture_status admission =
        c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f);
    if (!fixed) {
        /* Baseline defect: admission succeeds on the near-full ring; the
         * forward BEGIN consumes the last usable slot and completion
         * encounters explicit emission loss. */
        CHECK_EQ(admission, C30E_CCTV_CAPTURE_OK,
                 "CE2 baseline: forward admission succeeds (defect)");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
                 C30E_CCTV_CAPTURE_EMISSION_LOSS,
                 "CE2 baseline: forward completion encounters emission loss "
                 "(defect)");
    } else {
        /* Corrected: typed admission is refused explicitly; nothing is
         * emitted and no recorder loss is fabricated. */
        CHECK_EQ(admission, C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "CE2 fixed: typed admission refused explicitly");
        CHECK_EQ(f.token, 0, "CE2 fixed: no handle fabricated");
    }
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "CE2 finalize");
    uint64_t drained = 0;
    if (ev) {
        drained = ev->event_count;
        CHECK_EQ(ev->event_count, fixed ? 1022 : 1023,
                 "CE2: drained record count");
        CHECK_EQ(ev->emission_loss, fixed ? 0 : 1,
                 "CE2: emission loss visibility");
        CHECK_EQ(ev->scope.unexpected_loss, fixed ? 0 : 1,
                 "CE2: unexpected loss visibility");
        CHECK_EQ(ev->final_stats.lost, 0, "CE2: no committed records lost");
        CHECK(equations_balance(&ev->final_stats),
              "CE2: recorder equations balance");
        c30e_cctv_capture_evidence_release(ev);
    }
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             fixed ? C30E_CCTV_CAPTURE_OK : C30E_CCTV_CAPTURE_EMISSION_LOSS,
             "CE2 destroy");
    printf("CE2 (%s): admission=%d events=%" PRIu64 "\n",
           fixed ? "fixed" : "baseline", (int)admission, drained);
}

int main(int argc, char **argv) {
    int fixed = 0;
    if (argc == 2 && strcmp(argv[1], "baseline") == 0) {
        fixed = 0;
    } else if (argc == 2 && strcmp(argv[1], "fixed") == 0) {
        fixed = 1;
    } else {
        fprintf(stderr, "usage: %s baseline|fixed\n", argv[0]);
        return 2;
    }
    printf("R2-F01 counterexample reproduction (mode=%s)\n",
           fixed ? "fixed" : "baseline");
    ce1_excess_lifecycle(fixed);
    ce2_near_full_ring(fixed);
    printf("%s: %d check failures\n", fixed ? "fixed" : "baseline", g_fail);
    return g_fail ? 1 : 0;
}