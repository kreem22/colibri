/*
 * E2.3c1-M2R2 — isolated baseline detection probe (publication
 * registration safety residual).
 *
 * Compiled against an ISOLATED EXTRACTION of the M2R1 baseline source
 * (git archive of 9f639d9f… into a temporary tree; the committed/working
 * tree is never mutated). One defect is demonstrated per process run:
 *
 *   a  valid publication facts with outputs=NULL and output_count=1:
 *      null-pointer dereference during pending-obligation registration.
 *      The dangerous fold runs in a FORKED CHILD so the probe itself
 *      survives the baseline crash and reports it exactly.
 *   b  GEMV publication with covered_units and slice_units equal to 2^62:
 *      the unit-to-byte multiplication wraps to zero and a zero-length
 *      pending interval is registered (inspected directly in the pending
 *      table — the probe shares the translation unit with the source).
 *   c  MULTI with dispatch_count=2, covered_units=2 and slice_units=
 *      2^63+1: the quantity product wraps to 2, the inconsistent caller
 *      geometry is accepted and a false settlement obligation is
 *      registered.
 *
 * Exit status: 0 ONLY when the selected defect is exactly reproduced on
 * the baseline (baseline detection demonstrated); 1 when it is absent
 * (e.g. run against the corrected tree — the defects must not reproduce
 * there; the runner uses that as a negative control). The probe never
 * touches a Metal device, launches a model or executes inference:
 * synthetic caller-side folds through the actual production fold helper
 * only. These are malformed-input negative controls, not claims of
 * observed production inference failures.
 */
#define main qwen36_main_unused
#include "qwen36.c"   /* the ISOLATED BASELINE extraction, via -I */
#undef main

#include "test_qwen36_cctv_metal_backend_stub.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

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

static void probe_published_trace(ColiIq2GpuTrace *t, uint32_t kind,
                                  uint32_t dispatch, uint64_t covered) {
    memset(t, 0, sizeof *t);
    t->version = C30E_E1_IQ2_GPU_TRACE_VERSION;
    t->kind = kind;
    t->submission = (uint32_t)COLI_IQ2_SUBMITTED;
    t->observed_terminal = (uint32_t)COLI_IQ2_TERMINAL_COMPLETED;
    t->effective_terminal = (uint32_t)COLI_IQ2_TERMINAL_COMPLETED;
    t->publication = (uint32_t)COLI_IQ2_PUBLISHED;
    t->refusal = (uint32_t)COLI_IQ2_REFUSAL_UNKNOWN;
    t->injected = 0;
    t->dispatch_count = dispatch;
    t->grid_x = 16; t->grid_y = 1; t->grid_z = 1;
    t->threadgroup_x = 128; t->threadgroup_y = 1; t->threadgroup_z = 1;
    t->covered_units = covered;
    t->host_encode_ns = 1000; t->host_commit_ns = 1010; t->host_completed_ns = 1020;
}

static void probe_result(ColiIq2Result *r) {
    memset(r, 0, sizeof *r);
    r->submission = COLI_IQ2_SUBMITTED;
    r->observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    r->effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    r->publication = COLI_IQ2_PUBLISHED;
    r->refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    r->injected = 0;
}

/* Find a live pending obligation with a zero-length interval (defect b). */
static int probe_zero_length_registered(void) {
    unsigned i;
    for (i = 0; i < Q36_CCTV_GPU_PENDING_COMMANDS; i++) {
        const q36_cctv_gpu_pending *p = &g_q36_cctv_gpu_pending[i];
        uint32_t s;
        if (!p->live) continue;
        for (s = 0; s < p->dispatch_count; s++)
            if (p->slice_end[s] == p->slice_begin[s]) return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "";
    int reproduced = 0;
    probe_setup();

    if (!strcmp(mode, "a")) {
        /* Defect A: null destination array dereference. The dangerous fold
         * runs in a forked child so this probe survives the baseline crash
         * and reports it exactly (the child's crash cannot corrupt the
         * parent's observation state). */
        pid_t pid = fork();
        if (pid < 0) {
            fprintf(stderr, "PROBE-ERROR: fork failed\n");
            return 2;
        }
        if (pid == 0) {
            if (!probe_request_open()) _exit(2);
            ColiIq2GpuTrace t;
            ColiIq2Result r;
            probe_published_trace(&t, C30E_E1_TRACE_KIND_GEMV, 1, 64);
            probe_result(&r);
            float *outs[1] = { NULL };   /* the null-array case: outputs NULL */
            q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV,
                                     NULL, 1, 64);
            _exit(0);   /* reached only when the fold did not crash */
        }
        int status = 0;
        if (waitpid(pid, &status, 0) < 0) {
            fprintf(stderr, "PROBE-ERROR: waitpid failed\n");
            return 2;
        }
        if (WIFSIGNALED(status)) {
            printf("PUBREG-A DEFECT REPRODUCED: valid publication facts with "
                   "outputs=NULL dereference the null destination array "
                   "during pending-obligation registration (child died with "
                   "signal %d)\n", WTERMSIG(status));
            reproduced = 1;
        } else {
            fprintf(stderr, "PUBREG-A defect absent (child status %d)\n",
                    status);
        }
    } else if (!strcmp(mode, "b")) {
        /* Defect B: unit-to-byte conversion wraps to zero; a zero-length
         * pending interval is registered. */
        if (!probe_request_open()) {
            fprintf(stderr, "PROBE-ERROR: request/forward open failed\n");
            return 2;
        }
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        probe_published_trace(&t, C30E_E1_TRACE_KIND_GEMV, 1,
                              (uint64_t)0x4000000000000000ULL);   /* 2^62 */
        probe_result(&r);
        float *outs[1] = { g_probe_y[0] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1,
                                 (uint64_t)0x4000000000000000ULL);
        reproduced = q36_cctv_metal_test_pending_live() == 1 &&
                     probe_zero_length_registered();
        if (reproduced)
            printf("PUBREG-B DEFECT REPRODUCED: GEMV publication with "
                   "covered_units=slice_units=2^62 wraps the byte conversion "
                   "to zero and registers a zero-length pending interval\n");
        else
            fprintf(stderr, "PUBREG-B defect absent (pending=%u zero-length=%d)\n",
                    q36_cctv_metal_test_pending_live(),
                    probe_zero_length_registered());
    } else if (!strcmp(mode, "c")) {
        /* Defect C: the quantity product wraps to covered; the
         * inconsistent caller geometry is accepted and a false settlement
         * obligation is registered. */
        if (!probe_request_open()) {
            fprintf(stderr, "PROBE-ERROR: request/forward open failed\n");
            return 2;
        }
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        probe_published_trace(&t, C30E_E1_TRACE_KIND_MULTI, 2, 2);
        probe_result(&r);
        float *outs[2] = { g_probe_y[0], g_probe_y[1] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs, 2,
                                 (uint64_t)0x8000000000000000ULL + 1u);
        reproduced = q36_cctv_metal_test_pending_live() == 1;
        if (reproduced)
            printf("PUBREG-C DEFECT REPRODUCED: MULTI dispatch=2 covered=2 "
                   "slice_units=2^63+1: the wrapped product equals covered, "
                   "the inconsistent caller geometry is accepted and a false "
                   "settlement obligation is registered\n");
        else
            fprintf(stderr, "PUBREG-C defect absent (pending=%u)\n",
                    q36_cctv_metal_test_pending_live());
    } else {
        fprintf(stderr, "usage: %s <a|b|c>\n", argv[0]);
        return 2;
    }
    return reproduced ? 0 : 1;
}