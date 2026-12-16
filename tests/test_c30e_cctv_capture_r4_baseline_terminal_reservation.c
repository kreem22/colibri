/*
 * E2.3c1-A-R4 R3-F01 terminal-reservation counterexample reproduction
 * (standalone; real recorder; no test hooks required).
 *
 * Reproduces the two independently reported counterexamples against the
 * committed adapter and recorder:
 *
 *   CE1: CREATED, BEGIN, duplicate BEGIN before the first forward are all
 *        accepted; the forward is admitted and completes; the legitimate
 *        request COMPLETED is refused (the three nonterminal records
 *        consumed the whole lifecycle reservation).
 *   CE2: CREATED, BEGIN before the first forward; the forward is admitted;
 *        a duplicate BEGIN is accepted during computation; the forward
 *        completes; the legitimate request COMPLETED is refused.
 *
 * Mode "baseline" (adapter at the R4 assignment baseline) asserts that both
 * counterexamples reproduce exactly and exits 0 only if they do.
 * Mode "fixed" (corrected adapter) asserts the general invariant: typed
 * admission is refused when the existing lifecycle sequence has compromised
 * the terminal reservation; after admission, nonterminal records can never
 * consume the dedicated terminal slot; and the legitimate request terminal
 * remains emittable through completion or cancellation.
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

/* CE1: duplicate BEGIN before the first forward compromises the
 * terminal reservation; the baseline admits the forward and traps the
 * legitimate request terminal. */
static void ce1_duplicate_begin(int fixed) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "CE1 context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK,
             "CE1 begin");
    /* Pre-forward legacy emissions are accepted in both modes. */
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "CE1 CREATED accepted");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "CE1 BEGIN accepted");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "CE1 duplicate BEGIN accepted (legacy)");
    c30e_cctv_capture_handle f = {0};
    c30e_cctv_capture_status admission =
        c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f);
    if (!fixed) {
        /* Baseline defect: admission succeeds despite the compromised
         * reservation, and the legitimate request terminal is trapped. */
        CHECK_EQ(admission, C30E_CCTV_CAPTURE_OK,
                 "CE1 baseline: forward admission succeeds (defect)");
        CHECK(f.token != 0, "CE1 baseline: handle fabricated");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
                 C30E_CCTV_CAPTURE_OK, "CE1 baseline: forward completes");
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "CE1 baseline: legitimate request COMPLETED refused "
                 "(defect)");
    } else {
        /* Corrected: the terminal reservation is compromised (three
         * nonterminal records), so typed admission is refused explicitly;
         * the context stays in legacy mode and the request terminal stays
         * emittable. */
        CHECK_EQ(admission, C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "CE1 fixed: admission refused on compromised reservation");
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
        CHECK_EQ(ev->event_count, fixed ? 4 : 6, "CE1: drained records");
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

/* CE2: duplicate BEGIN during computation consumes the terminal slot; the
 * baseline traps the legitimate request terminal. */
static void ce2_duplicate_begin_during_computation(int fixed) {
    c30e_cctv_capture_config cfg;
    enabled_config(&cfg, 1024);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "CE2 context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK,
             "CE2 begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "CE2 CREATED accepted");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "CE2 BEGIN accepted");
    c30e_cctv_capture_handle f = {0};
    c30e_cctv_capture_status admission =
        c30e_cctv_capture_forward_begin(ctx, 1, C30E_PHASE_DECODE, &f);
    /* The two proper nonterminal records leave the terminal reservation
     * intact, so admission succeeds in both modes. */
    CHECK_EQ(admission, C30E_CCTV_CAPTURE_OK, "CE2: forward admitted");
    CHECK(f.token != 0, "CE2: handle fabricated");
    if (!fixed) {
        /* Baseline defect: the duplicate nonterminal record is accepted
         * during computation, consumes the terminal slot, and traps the
         * legitimate request terminal. */
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
                 C30E_CCTV_CAPTURE_OK,
                 "CE2 baseline: duplicate BEGIN accepted during computation "
                 "(defect)");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
                 C30E_CCTV_CAPTURE_OK, "CE2 baseline: forward completes");
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "CE2 baseline: legitimate request COMPLETED refused "
                 "(defect)");
    } else {
        /* Corrected: nonterminal records can never consume the dedicated
         * terminal slot after admission; the legitimate request terminal
         * remains emittable through completion. */
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
                 C30E_CCTV_CAPTURE_UNSUPPORTED,
                 "CE2 fixed: duplicate BEGIN refused during computation");
        CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, f),
                 C30E_CCTV_CAPTURE_OK, "CE2 fixed: forward completes");
        CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx,
                                                   C30E_TASK_COMPLETED),
                 C30E_CCTV_CAPTURE_OK,
                 "CE2 fixed: legitimate request terminal remains emittable");
    }
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "CE2 finalize");
    if (ev) {
        CHECK_EQ(ev->event_count, 6, "CE2: drained records");
        CHECK_EQ(ev->emission_loss, 0, "CE2: no emission loss fabricated");
        CHECK_EQ(ev->scope.unexpected_loss, 0,
                 "CE2: no unexpected loss fabricated");
        CHECK_EQ(ev->scope.observation_failure, 0,
                 "CE2: no observation failure fabricated");
        CHECK(equations_balance(&ev->final_stats),
              "CE2: recorder equations balance");
        c30e_cctv_capture_evidence_release(ev);
    }
    CHECK_EQ(c30e_cctv_capture_context_destroy(&ctx),
             C30E_CCTV_CAPTURE_OK, "CE2 destroy");
    printf("CE2 (%s): admission=%d\n", fixed ? "fixed" : "baseline",
           (int)admission);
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
    printf("R3-F01 terminal-reservation reproduction (mode=%s)\n",
           fixed ? "fixed" : "baseline");
    ce1_duplicate_begin(fixed);
    ce2_duplicate_begin_during_computation(fixed);
    printf("%s: %d check failures\n", fixed ? "fixed" : "baseline", g_fail);
    return g_fail ? 1 : 0;
}