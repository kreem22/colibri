/*
 * E2.3c1-M2R1 — isolated baseline detection probe.
 *
 * This probe is compiled against an ISOLATED EXTRACTION of the assignment
 * baseline source (git archive of the baseline revision into a temporary
 * tree; the committed/working tree is never mutated). One defect is
 * demonstrated per process run (the footage is only available after the
 * request finish, exactly like the qualified fixtures):
 *
 *   f02   an authentic pre-workload M1 refusal (fresh trace,
 *         dispatch_count=0, refusal ADMISSION/ARGUMENT, NOT_SUBMITTED,
 *         UNKNOWN terminals/publication, no checked geometry) is rejected
 *         as a caller translation failure instead of becoming truthful
 *         refused-command footage (GEMV and MULTI).
 *   f03a  one unit of a 100-unit GEMV publication overlapping an impending
 *         overwrite is settled as DISCARDED for ALL 100 published units
 *         (partial overlap treated as complete abandonment).
 *   f03b  a new logical operation merely BEGINNING (reusing a live
 *         published output interval) settles the obligation as DISCARDED
 *         before any actual backend outcome or proven abandonment.
 *
 * Exit status: 0 ONLY when the selected defect is exactly reproduced on
 * the baseline (baseline detection demonstrated); 1 when it is absent
 * (e.g. run against the corrected tree — the defects must not reproduce
 * there; the runner uses that as a negative control). The probe never
 * touches a Metal device, launches a model or executes inference:
 * synthetic caller-side folds through the actual production caller helpers
 * only.
 */
#define main qwen36_main_unused
#include "qwen36.c"   /* the ISOLATED BASELINE extraction, via -I */
#undef main

#include "test_qwen36_cctv_metal_backend_stub.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- supported topology (the accepted Qwen3.6-35B-A3B binding) ---- */
typedef struct {
    Cfg cfg;
    uint8_t is_attn[40];
} probe_topo;

static probe_topo g_probe_topo;
static float g_probe_y[4][256];

static void probe_setup(void) {
    setenv("SERVE", "1", 1);
    setenv("C30E_CCTV", "1", 1);
    setenv("C30E_CCTV_METAL", "1", 1);
    setenv("COLI_METAL_IQ2_XXS", "1", 1);
    unsetenv("CLEF_RECORDS");
    unsetenv("CLEF_TOKENIZE");
    unsetenv("Q36_E1_ACCOUNTING");
    g_q36_mux_slots = 1;
    g_clef = 0;
    g_pending_image.present = 0;
    g_zc = 0;
    c30e_cctv_capture_test_reset();
    stub_reset();
    memset(&g_probe_topo, 0, sizeof g_probe_topo);
    g_probe_topo.cfg.n_layers = 40;
    g_probe_topo.cfg.lfm3 = 0;
    g_probe_topo.cfg.n_experts = 256;
    g_probe_topo.cfg.topk = 8;
    for (int i = 0; i < 40; i++)
        g_probe_topo.is_attn[i] = (uint8_t)((i % 4) == 3);
    g_probe_topo.cfg.is_attn = g_probe_topo.is_attn;
    (void)q36_iq2_metal_enabled();
}

static int probe_request_open(void) {
    if (!q36_cctv_test_select()) return 0;
    q36_cctv_test_accept();
    if (!q36_cctv_metal_test_admitted()) return 0;
    q36_cctv_test_phase_set(Q36_CCTV_PHASE_DECODE);
    q36_cctv_test_forward_enter(&g_probe_topo.cfg, 1);
    if (!q36_cctv_test_observing()) return 0;
    if (!q36_cctv_test_layer_enter(3)) return 0;
    if (!q36_cctv_test_moe_enter(3)) return 0;
    return 1;
}

static void probe_result(ColiIq2Result *r, uint32_t sub, uint32_t obs,
                         uint32_t eff, uint32_t pub, uint32_t refusal) {
    memset(r, 0, sizeof *r);
    r->submission = (ColiIq2Submission)sub;
    r->observed_terminal = (ColiIq2Terminal)obs;
    r->effective_terminal = (ColiIq2Terminal)eff;
    r->publication = (ColiIq2Publication)pub;
    r->refusal = (ColiIq2Refusal)refusal;
    r->injected = 0;
}

static void probe_early_refusal_trace(ColiIq2GpuTrace *t, uint32_t kind,
                                      uint32_t refusal) {
    /* The EXACT M1 fresh-init + early-return fact combination. */
    memset(t, 0, sizeof *t);
    t->version = C30E_E1_IQ2_GPU_TRACE_VERSION;
    t->kind = kind;
    t->submission = (uint32_t)COLI_IQ2_NOT_SUBMITTED;
    t->observed_terminal = (uint32_t)COLI_IQ2_TERMINAL_UNKNOWN;
    t->effective_terminal = (uint32_t)COLI_IQ2_TERMINAL_UNKNOWN;
    t->publication = (uint32_t)COLI_IQ2_PUBLICATION_UNKNOWN;
    t->refusal = refusal;
    t->injected = 0;
    t->dispatch_count = 0;
}

static void probe_published_gemv(float *out, uint64_t units) {
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    memset(&t, 0, sizeof t);
    t.version = C30E_E1_IQ2_GPU_TRACE_VERSION;
    t.kind = C30E_E1_TRACE_KIND_GEMV;
    t.submission = (uint32_t)COLI_IQ2_SUBMITTED;
    t.observed_terminal = (uint32_t)COLI_IQ2_TERMINAL_COMPLETED;
    t.effective_terminal = (uint32_t)COLI_IQ2_TERMINAL_COMPLETED;
    t.publication = (uint32_t)COLI_IQ2_PUBLISHED;
    t.refusal = (uint32_t)COLI_IQ2_REFUSAL_UNKNOWN;
    t.injected = 0;
    t.dispatch_count = 1;
    t.grid_x = 16; t.grid_y = 1; t.grid_z = 1;
    t.threadgroup_x = 128; t.threadgroup_y = 1; t.threadgroup_z = 1;
    t.covered_units = units;
    t.host_encode_ns = 1000; t.host_commit_ns = 1010; t.host_completed_ns = 1020;
    probe_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                 COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { out };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, units);
}

static size_t probe_discarded_events(void) {
    const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
    size_t n = 0;
    if (!ev) return 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family == C30E_EV_GPU &&
            e->gpu.gpu_state == C30E_GPU_DISCARDED) n++;
    }
    return n;
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "";
    int reproduced = 0;
    probe_setup();

    if (!strcmp(mode, "f02")) {
        if (!probe_request_open()) {
            fprintf(stderr, "PROBE-ERROR: request/forward open failed\n");
            return 1;
        }
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        uint32_t folded_before = q36_cctv_metal_test_folded();
        uint32_t tfail_before = q36_cctv_metal_test_translation_failures();
        probe_early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMV,
                                  (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
        probe_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                     COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                     (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
        float *outs[1] = { g_probe_y[0] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, 64);
        int gemv_defect =
            q36_cctv_metal_test_folded() == folded_before &&
            q36_cctv_metal_test_translation_failures() == tfail_before + 1;
        folded_before = q36_cctv_metal_test_folded();
        tfail_before = q36_cctv_metal_test_translation_failures();
        probe_early_refusal_trace(&t, C30E_E1_TRACE_KIND_MULTI,
                                  (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
        probe_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                     COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                     (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
        float *outs2[2] = { g_probe_y[1], g_probe_y[2] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs2, 2,
                                 64);
        int multi_defect =
            q36_cctv_metal_test_folded() == folded_before &&
            q36_cctv_metal_test_translation_failures() == tfail_before + 1;
        q36_cctv_test_moe_leave();
        q36_cctv_test_layer_leave();
        q36_cctv_test_forward_leave();
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        reproduced = gemv_defect && multi_defect;
        if (reproduced)
            printf("F02 DEFECT REPRODUCED: authentic early GEMV and MULTI "
                   "refusals (dispatch_count=0) become caller translation "
                   "failures instead of truthful refused-command footage\n");
        else
            fprintf(stderr, "F02 defect absent (gemv=%d multi=%d)\n",
                    gemv_defect, multi_defect);
    } else if (!strcmp(mode, "f03a") || !strcmp(mode, "f03b")) {
        if (!probe_request_open()) {
            fprintf(stderr, "PROBE-ERROR: request/forward open failed\n");
            return 1;
        }
        uint32_t pending_before = q36_cctv_metal_test_pending_live();
        probe_published_gemv(g_probe_y[0], 100);
        int published =
            q36_cctv_metal_test_pending_live() == pending_before + 1;
        if (!strcmp(mode, "f03a")) {
            const float *one[1] = { g_probe_y[0] };
            q36_cctv_metal_test_scratch((const float *const *)one, 1, 1);
        } else {
            /* a NEW logical operation begins reusing the same destination —
             * no backend outcome, no proven abandonment */
            float *claim[1] = { g_probe_y[0] };
            q36_e1_v2_begin_slices(1, 1, 100, claim, 1, 100);
        }
        int settled = q36_cctv_metal_test_pending_live() == pending_before;
        q36_cctv_test_moe_leave();
        q36_cctv_test_layer_leave();
        q36_cctv_test_forward_leave();
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        int discarded = probe_discarded_events() >= 1;
        reproduced = published && settled && discarded;
        if (reproduced)
            printf("%s DEFECT REPRODUCED: %s\n",
                   mode,
                   !strcmp(mode, "f03a")
                       ? "1-unit overlap of a 100-unit GEMV publication "
                         "settles all 100 units DISCARDED"
                       : "a new operation beginning settles the live "
                         "publication DISCARDED before any backend outcome "
                         "or proven abandonment");
        else
            fprintf(stderr, "%s defect absent (published=%d settled=%d "
                            "discarded=%d)\n", mode, published, settled,
                    discarded);
    } else {
        fprintf(stderr, "usage: %s <f02|f03a|f03b>\n", argv[0]);
        return 2;
    }
    return reproduced ? 0 : 1;
}