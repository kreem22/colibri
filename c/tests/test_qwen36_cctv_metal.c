/*
 * E2.3c1-M2 — model-free qualification of the Metal camera caller
 * installation in qwen36.c.
 *
 * EVIDENCE CLASSIFICATION (honest, per contract §0M2 / assignment M2.7):
 * these are SYNTHETIC CALLER/BACKEND INTEGRATION controls. They drive the
 * exact production caller-side observation helpers (the same q36_cctv_gpu_*
 * functions and q36_iq2_* wrappers the production call sites invoke) and the
 * accepted M0 adapter, with a build-gated TEST-ONLY synthetic backend stub
 * supplying representative backend traces/results. NO Metal dispatch, no
 * device, no model launch, no inference execution is performed; the
 * computational operations between observation boundaries are synthetic.
 * Actual production-path execution (weights required) and live Metal
 * qualification (M5) remain DEFERRED and are separately assigned. The
 * production hook placement inside the unmodified control flow is qualified
 * by the bounded production source-placement verifier and its negative
 * mutation controls (disposable copies), not executed model-free here.
 *
 * Each scenario runs in its own process. Capture failures must never alter
 * inference execution; every assertion is about the observation, never about
 * changing computation.
 */
#define main qwen36_main_unused
#include "../qwen36.c"
#undef main

#include "../c30e_cctv_validator.h"
#include "test_qwen36_cctv_metal_backend_stub.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;
static void fail(const char *case_name, const char *why) {
    fprintf(stderr, "FAIL %s: %s\n", case_name, why);
    g_failures = 1;
}
static int check(int cond, const char *case_name, const char *why) {
    if (!cond) { fail(case_name, why); return 0; }
    return 1;
}
static int check_eq_u64(uint64_t got, uint64_t want, const char *case_name,
                        const char *what) {
    if (got != want) {
        fprintf(stderr, "FAIL %s: %s got=%llu want=%llu\n", case_name, what,
                (unsigned long long)got, (unsigned long long)want);
        g_failures = 1;
        return 0;
    }
    return 1;
}

/* ---- supported topology (the accepted Qwen3.6-35B-A3B binding) ---- */
typedef struct {
    Cfg cfg;
    uint8_t is_attn[40];
} topo_cfg;

static void topo_supported(topo_cfg *tc) {
    memset(tc, 0, sizeof(*tc));
    tc->cfg.n_layers = 40;
    tc->cfg.lfm3 = 0;
    tc->cfg.n_experts = 256;
    tc->cfg.topk = 8;
    for (int i = 0; i < 40; i++) tc->is_attn[i] = (uint8_t)((i % 4) == 3);
    tc->cfg.is_attn = tc->is_attn;
}
static topo_cfg g_topo;

/* ---- common setup ---- */
static void setup_common(int metal_optin, int metal_requested) {
    setenv("SERVE", "1", 1);
    setenv("C30E_CCTV", "1", 1);
    if (metal_optin) setenv("C30E_CCTV_METAL", "1", 1);
    else unsetenv("C30E_CCTV_METAL");
    if (metal_requested) setenv("COLI_METAL_IQ2_XXS", "1", 1);
    else unsetenv("COLI_METAL_IQ2_XXS");
    unsetenv("CLEF_RECORDS");
    unsetenv("CLEF_TOKENIZE");
    unsetenv("Q36_E1_ACCOUNTING");
    g_q36_mux_slots = 1;
    g_clef = 0;
    g_pending_image.present = 0;
    /* Synthetic engine state: copied-slot expert registration mode (no GGUF
     * shards in a model-free fixture). */
    g_zc = 0;
    c30e_cctv_capture_test_reset();
    stub_reset();
    topo_supported(&g_topo);
    /* Resolve the Metal engagement fact through the actual production gate
     * (the stub backend reports ready); never a forced configuration. */
    (void)q36_iq2_metal_enabled();
}

static int begin_request(const char *case_name) {
    if (!q36_cctv_test_select()) return check(0, case_name, "select failed");
    q36_cctv_test_accept();
    if (!q36_cctv_test_admitted())
        return check(0, case_name, "admission failed");
    return 1;
}

static int open_forward(int rows, int phase, const char *case_name) {
    q36_cctv_test_phase_set(phase);
    q36_cctv_test_forward_enter(&g_topo.cfg, rows);
    if (!q36_cctv_test_observing())
        return check(0, case_name, "forward envelope not observing");
    return 1;
}

/* ---- synthetic buffers ---- */
#define FX_I 256
#define FX_O 64
static float g_fx_x[FX_I];
static float g_fx_xbig[130 * FX_I];      /* batched prefill activations */
static float g_fx_y[4][2 * FX_O];        /* output rows (multi-slice sized) */
static float g_fx_ychunk[2][64 * FX_O];  /* chunked batch outputs */
static uint8_t g_fx_w[8][16];

static void fx_buffers_init(void) {
    for (int i = 0; i < FX_I; i++) g_fx_x[i] = (float)(i % 7) * 0.25f - 0.5f;
    for (int k = 0; k < 4; k++)
        for (int o = 0; o < FX_O; o++) g_fx_y[k][o] = 0.0f;
    memset(g_fx_w, 0x5A, sizeof g_fx_w);
}

/* ---- footage helpers ---- */
static const c30e_cctv_evidence *footage(void) { return q36_cctv_test_evidence(); }

static size_t gpu_events(const c30e_cctv_evidence *ev, uint64_t command_id,
                         uint8_t state) {
    size_t n = 0;
    if (!ev) return 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        if (command_id && e->gpu.command_id != command_id) continue;
        if (state && e->gpu.gpu_state != state) continue;
        n++;
    }
    return n;
}

static uint64_t first_gpu_command_id(const c30e_cctv_evidence *ev) {
    if (!ev) return 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family == C30E_EV_GPU && e->gpu.command_id)
            return e->gpu.command_id;
    }
    return 0;
}

/* Ordered chain check for one command: states must appear in this exact
 * relative order (subsets allowed; extras refused). */
static int check_chain(const c30e_cctv_evidence *ev, uint64_t command_id,
                       const uint8_t *states, size_t n,
                       const char *case_name, const char *what) {
    size_t pos = 0;
    if (!ev) return check(0, case_name, what);
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        if (e->gpu.command_id != command_id) continue;
        if (pos < n && e->gpu.gpu_state == states[pos]) pos++;
        else if (pos == n) {
            /* trailing event beyond the expected chain */
            return check(0, case_name, what);
        }
    }
    return check(pos == n, case_name, what);
}

/* ---- direct fold helper (helper-level scenarios) ---- */
static void manual_trace(ColiIq2GpuTrace *t, uint32_t kind, uint32_t sub,
                         uint32_t obs, uint32_t eff, uint32_t pub,
                         uint32_t refusal, uint32_t dispatch,
                         uint64_t covered) {
    memset(t, 0, sizeof *t);
    t->version = C30E_E1_IQ2_GPU_TRACE_VERSION;
    t->kind = kind;
    t->submission = sub;
    t->observed_terminal = obs;
    t->effective_terminal = eff;
    t->publication = pub;
    t->refusal = refusal;
    t->dispatch_count = dispatch;
    if (sub == COLI_IQ2_SUBMITTED) {
        t->grid_x = 16; t->grid_y = 1; t->grid_z = 1;
        t->threadgroup_x = 128; t->threadgroup_y = 1; t->threadgroup_z = 1;
        t->covered_units = covered;
        t->host_encode_ns = 1000;
        t->host_commit_ns = 1010;
        t->host_completed_ns = 1020;
    } else if (sub == COLI_IQ2_SUBMISSION_UNKNOWN) {
        /* submission-unknown asserts only the known covered units */
        t->covered_units = covered;
    }
}
static void manual_result(ColiIq2Result *r, uint32_t sub, uint32_t obs,
                          uint32_t eff, uint32_t pub, uint32_t refusal) {
    memset(r, 0, sizeof *r);
    r->submission = (ColiIq2Submission)sub;
    r->observed_terminal = (ColiIq2Terminal)obs;
    r->effective_terminal = (ColiIq2Terminal)eff;
    r->publication = (ColiIq2Publication)pub;
    r->refusal = (ColiIq2Refusal)refusal;
    r->injected = 0;
}

/* Drive one complete observed forward exactly as the production boundaries
 * do (forward > layer > moe), returning after the MoE envelope opens. */
static int drive_forward_open_moe(int rows, int phase, int layer) {
    if (!open_forward(rows, phase, __func__)) return 0;
    if (!q36_cctv_test_layer_enter(layer)) { fail(__func__, "layer enter"); return 0; }
    if (!q36_cctv_test_moe_enter(layer)) { fail(__func__, "moe enter"); return 0; }
    return 1;
}
static void drive_forward_close_moe(void) {
    q36_cctv_test_moe_leave();
    q36_cctv_test_layer_leave();
    q36_cctv_test_forward_leave();
}

/* =====================================================================
 * A. Translation and publication
 * ===================================================================== */

/* A1: valid GEMV lifecycle: submitted+completed+published, consumed at the
 * actual caller read. Chain COMMIT→COMPLETED→PUBLISHED→CONSUMED. */
static int case_gemv_lifecycle(void) {
    const char *cn = "gemv-lifecycle";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!q36_cctv_metal_test_admitted())
        return (fail(cn, "GPU profile not admitted"), 1);
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    stub_script_gemv_published(FX_O);
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    if (!check(done == 1, cn, "wrapper must return the backend result")) return 1;
    check_eq_u64(stub_gemv_calls(), 1, cn, "backend call count");
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "folded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "pending published");
    /* consumption at the actual caller read boundary */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "settled pending");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    if (!check(ev != NULL, cn, "evidence")) return 1;
    uint64_t cid = first_gpu_command_id(ev);
    check(cid != 0, cn, "a GPU command was recorded");
    static const uint8_t chain[] = { C30E_GPU_COMMIT, C30E_GPU_COMPLETED,
                                     C30E_GPU_PUBLISHED, C30E_GPU_CONSUMED };
    check_chain(ev, cid, chain, sizeof chain / sizeof chain[0], cn,
                "GEMV lifecycle chain");
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check(sc && sc->admitted, cn, "final scope admitted");
    check_eq_u64(sc ? sc->commands_settled : 0, 1, cn, "commands_settled");
    check_eq_u64(sc ? sc->commands_unresolved : 0, 0, cn, "unresolved");
    check_eq_u64(q36_cctv_metal_test_unresolved(), 0, cn, "caller unresolved");
    return g_failures;
}

/* A2: GEMM synthetic translation (no production caller exists; the kind is
 * covered synthetically, never via a fabricated production call). */
static int case_gemm_synthetic(void) {
    const char *cn = "gemm-synthetic";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMM, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O * 2);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMM, outs, 1, FX_O * 2);
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "GEMM folded");
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O * 2);
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    uint64_t cid = first_gpu_command_id(ev);
    static const uint8_t chain[] = { C30E_GPU_COMMIT, C30E_GPU_COMPLETED,
                                     C30E_GPU_PUBLISHED, C30E_GPU_CONSUMED };
    check_chain(ev, cid, chain, sizeof chain / sizeof chain[0], cn,
                "GEMM synthetic chain");
    /* pipeline label allowlist: GEMM label present, no raw identifiers */
    int saw_gemm = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        if (!strcmp(e->gpu.pipeline_label, "iq2_xxs_gemm")) saw_gemm = 1;
        check(e->gpu.device_id == Q36_CCTV_GPU_DEVICE_ID &&
                  e->gpu.queue_id == Q36_CCTV_GPU_QUEUE_ID,
              cn, "logical device/queue identities only");
        check(e->gpu.gpu_start_ns == 0 && e->gpu.gpu_end_ns == 0 &&
                  !e->gpu.gpu_time_valid,
              cn, "no GPU device interval asserted");
    }
    check(saw_gemm, cn, "GEMM pipeline label");
    return g_failures;
}

/* A3: MULTI with one slice still uses slice settlement (multiplicity one). */
static int case_multi_one_slice(void) {
    const char *cn = "multi-one-slice";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    gq_act a;
    memset(&a, 0, sizeof a);   /* gq_act_set frees the prior buffers */
    if (!check(gq_act_set(&a, g_fx_x, 1, FX_I) == 0, cn, "act set")) return 1;
    const void *w[1] = { g_fx_w[0] };
    float *y[1] = { g_fx_y[0] };
    stub_call_outcome o;
    memset(&o, 0, sizeof o);
    o.ret = 1;
    o.result.submission = COLI_IQ2_SUBMITTED;
    o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    o.result.publication = COLI_IQ2_PUBLISHED;
    o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    o.trace_valid = 1;
    manual_trace(&o.trace, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    stub_script_call(&o);
    int ok = q36_iq2_xxs_metal_multi_w_raw(w, y, 1, &a, FX_O);
    gq_act_free(&a);
    if (!check(ok == 1, cn, "multi returned")) return 1;
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "MULTI folded");
    /* multiplicity-one MULTI settles through the slice interface; the
     * aggregate interface is refused for MULTI commands. */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "slice settled");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_settled : 0, 1, cn, "settled");
    return g_failures;
}

/* A4: MULTI with multiple slices: exact 1-based slice identities,
 * legitimate incremental reconciliation out of order. */
static int case_multi_many_slices(void) {
    const char *cn = "multi-many-slices";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    gq_act a;
    memset(&a, 0, sizeof a);   /* gq_act_set frees the prior buffers */
    if (!check(gq_act_set(&a, g_fx_xbig, 2, FX_I) == 0, cn, "act set")) return 1;
    const void *w[2] = { g_fx_w[0], g_fx_w[1] };
    /* two commands, each count=2, batch=2 (a->S=2): covered = 2*2*FX_O */
    stub_call_outcome o;
    for (int c = 0; c < 2; c++) {
        memset(&o, 0, sizeof o);
        o.ret = 1;
        o.result.submission = COLI_IQ2_SUBMITTED;
        o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
        o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
        o.result.publication = COLI_IQ2_PUBLISHED;
        o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
        o.trace_valid = 1;
        manual_trace(&o.trace, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                     COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 2,
                     (uint64_t)2 * 2 * FX_O);
        stub_script_call(&o);
    }
    /* command 1: noncontiguous slice destinations */
    float *y1[2] = { g_fx_y[0], g_fx_y[2] };
    int ok1 = q36_iq2_xxs_metal_multi_w_raw(w, y1, 2, &a, FX_O);
    /* command 2: different noncontiguous destinations */
    float *y2[2] = { g_fx_y[1], g_fx_y[3] };
    int ok2 = q36_iq2_xxs_metal_multi_w_raw(w, y2, 2, &a, FX_O);
    gq_act_free(&a);
    if (!check(ok1 == 1 && ok2 == 1, cn, "multi returned")) return 1;
    check_eq_u64(q36_cctv_metal_test_folded(), 2, cn, "two commands folded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 2, cn, "two pending");
    /* incremental out-of-order slice settlement via the accept boundary;
     * each slice carries a->S*FX_O = 2*FX_O units */
    q36_e1_v2_accept(g_fx_y[2], (uint64_t)2 * FX_O);   /* cmd1 slice 2 */
    check_eq_u64(q36_cctv_metal_test_pending_live(), 2, cn, "partial");
    q36_e1_v2_accept(g_fx_y[1], (uint64_t)2 * FX_O);   /* cmd2 slice 1 */
    q36_e1_v2_accept(g_fx_y[3], (uint64_t)2 * FX_O);   /* cmd2 slice 2 */
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "cmd2 settled");
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)2 * FX_O);   /* cmd1 slice 1 */
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "cmd1 settled");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_settled : 0, 2, cn, "both settled");
    return g_failures;
}

/* A5: mixed disposition across slices of one MULTI command: command-level
 * disposition explicitly unavailable (MIXED), no CONSUMED+DISCARDED pair. */
static int case_multi_mixed(void) {
    const char *cn = "multi-mixed";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    gq_act a;
    memset(&a, 0, sizeof a);   /* gq_act_set frees the prior buffers */
    if (!check(gq_act_set(&a, g_fx_x, 1, FX_I) == 0, cn, "act set")) return 1;
    const void *w[2] = { g_fx_w[0], g_fx_w[1] };
    float *y[2] = { g_fx_y[0], g_fx_y[1] };
    stub_call_outcome o;
    memset(&o, 0, sizeof o);
    o.ret = 1;
    o.result.submission = COLI_IQ2_SUBMITTED;
    o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    o.result.publication = COLI_IQ2_PUBLISHED;
    o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    o.trace_valid = 1;
    manual_trace(&o.trace, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 2,
                 (uint64_t)2 * FX_O);
    stub_script_call(&o);
    int ok = q36_iq2_xxs_metal_multi_w_raw(w, y, 2, &a, FX_O);
    gq_act_free(&a);
    if (!check(ok == 1, cn, "multi returned")) return 1;
    /* slice 1 consumed, slice 2 discarded (CPU overwrite boundary) */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    float *discard[1] = { g_fx_y[1] };
    q36_e1_v2_cpu_scratch_write(discard, 1, (uint64_t)FX_O);
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_mixed : 0, 1, cn, "mixed command");
    check_eq_u64(sc ? sc->commands_settled : 0, 0, cn, "no command-level fact");
    return g_failures;
}

/* A6: every production backend refusal category yields a REFUSED record
 * with no executed work and no stage timestamps. */
static int case_refusals_all(void) {
    const char *cn = "refusals-all";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    static const ColiIq2Refusal cats[] = {
        COLI_IQ2_REFUSAL_ADMISSION, COLI_IQ2_REFUSAL_ARGUMENT,
        COLI_IQ2_REFUSAL_RESOLVE, COLI_IQ2_REFUSAL_RESOURCE,
        COLI_IQ2_REFUSAL_ENCODE
    };
    for (size_t i = 0; i < sizeof cats / sizeof cats[0]; i++) {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_NOT_SUBMITTED,
                     COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_TERMINAL_UNKNOWN,
                     COLI_IQ2_PUBLICATION_UNKNOWN, (uint32_t)cats[i], 1, 0);
        manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                      COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                      (uint32_t)cats[i]);
        float *outs[1] = { g_fx_y[0] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1,
                                 (uint64_t)FX_O);
    }
    check_eq_u64(q36_cctv_metal_test_folded(), 5, cn, "five refusals folded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "no obligations");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_REFUSED), 5, cn, "REFUSED events");
    /* refused commands: no COMMIT/COMPLETED/PUBLISHED, covered_units 0 */
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_COMMIT), 0, cn, "no COMMIT");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_COMPLETED), 0, cn, "no COMPLETED");
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        check(e->gpu.covered_units == 0, cn, "refused covered_units zero");
        check(e->gpu.host_commit_ns == 0 && e->gpu.host_completed_ns == 0,
              cn, "refused timestamps unavailable");
    }
    return g_failures;
}

/* A7: caller-side gates that never invoke the backend fabricate no GPU
 * observation (no REFUSED events for shape/disabled exclusions). */
static int case_caller_gates(void) {
    const char *cn = "caller-gates";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    /* wrong type gate */
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XS, 1, FX_I, FX_O, &tensor);
    check(done == 0, cn, "type gate refuses");
    /* S!=1 shape gate */
    done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                 GQ_IQ2_XXS, 2, FX_I, FX_O, &tensor);
    check(done == 0, cn, "shape gate refuses");
    check_eq_u64(stub_gemv_calls(), 0, cn, "backend never invoked");
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "nothing folded");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, 0), 0, cn, "no GPU events fabricated");
    return g_failures;
}

/* A8: submitted + observed ERROR: COMMIT→ERROR, no publication, no
 * settlement obligation; the wrapper returns the backend result unchanged. */
static int case_error_terminal(void) {
    const char *cn = "error-terminal";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    stub_call_outcome o;
    memset(&o, 0, sizeof o);
    o.ret = 0;
    o.result.submission = COLI_IQ2_SUBMITTED;
    o.result.observed_terminal = COLI_IQ2_TERMINAL_ERROR;
    o.result.effective_terminal = COLI_IQ2_TERMINAL_ERROR;
    o.result.publication = COLI_IQ2_NOT_PUBLISHED;
    o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    o.trace_valid = 1;
    manual_trace(&o.trace, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_ERROR, COLI_IQ2_TERMINAL_ERROR,
                 COLI_IQ2_NOT_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    stub_script_call(&o);
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    check(done == 0, cn, "error returns fallback");
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "folded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "no obligation");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    uint64_t cid = first_gpu_command_id(ev);
    static const uint8_t chain[] = { C30E_GPU_COMMIT, C30E_GPU_ERROR };
    check_chain(ev, cid, chain, sizeof chain / sizeof chain[0], cn,
                "ERROR chain");
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_closed_unpublished : 0, 1, cn,
                 "closed unpublished");
    return g_failures;
}

/* A9: observed OTHER terminal: never an observed ERROR; the OTHER
 * observation timestamp is NOT transferred into the COMPLETED/ERROR-reserved
 * field; the command stays explicitly incomplete. */
static int case_other_terminal(void) {
    const char *cn = "other-terminal";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_OTHER, COLI_IQ2_TERMINAL_OTHER,
                 COLI_IQ2_NOT_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    t.host_completed_ns = 1020;   /* post-wait boundary exists for OTHER too */
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_OTHER,
                  COLI_IQ2_TERMINAL_OTHER, COLI_IQ2_NOT_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "folded");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_ERROR), 0, cn, "OTHER is not ERROR");
    uint64_t cid = first_gpu_command_id(ev);
    /* the committed command exists; no COMPLETED/ERROR state for it */
    check(cid != 0, cn, "command committed");
    check_eq_u64(gpu_events(ev, cid, C30E_GPU_COMPLETED), 0, cn, "no COMPLETED");
    check_eq_u64(gpu_events(ev, cid, C30E_GPU_ERROR), 0, cn, "no ERROR");
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check(sc && sc->closure[0] == C30E_GPU_CLOSURE_INCOMPLETE, cn,
          "incomplete closure");
    return g_failures;
}

/* A10: unknown terminal stays explicitly incomplete; never manufactured. */
static int case_unknown_terminal(void) {
    const char *cn = "unknown-terminal";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    /* submission unknown: only the known covered units may be asserted */
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMISSION_UNKNOWN,
                 COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_TERMINAL_UNKNOWN,
                 COLI_IQ2_PUBLICATION_UNKNOWN, COLI_IQ2_REFUSAL_UNKNOWN, 1,
                 FX_O);
    t.host_encode_ns = t.host_commit_ns = t.host_completed_ns = 0;
    manual_result(&r, COLI_IQ2_SUBMISSION_UNKNOWN, COLI_IQ2_TERMINAL_UNKNOWN,
                  COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check(sc && sc->commands_incomplete >= 1, cn, "explicitly incomplete");
    return g_failures;
}

/* A11: missing timestamps stay explicitly unavailable (timing_partial),
 * never fabricated. */
static int case_missing_timestamps(void) {
    const char *cn = "missing-timestamps";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    t.host_encode_ns = 0;
    t.host_commit_ns = 0;
    t.host_completed_ns = 0;
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "folded");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->timing_partial : 0, 1, cn, "timing partial");
    return g_failures;
}

/* A12: inconsistent timestamps (commit before encode) are a caller-side
 * translation failure; nothing is folded or fabricated. */
static int case_inconsistent_timestamps(void) {
    const char *cn = "inconsistent-timestamps";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    t.host_encode_ns = 2000;   /* after commit: contradicts the order */
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "not folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 1, cn,
                 "translation failure recorded");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, 0), 0, cn, "no GPU events");
    return g_failures;
}

/* A13: malformed trace ABI version is rejected. */
static int case_malformed_version(void) {
    const char *cn = "malformed-version";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    t.version = C30E_E1_IQ2_GPU_TRACE_VERSION + 1;
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "not folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 1, cn,
                 "version rejection recorded");
    return g_failures;
}

/* A14: malformed domains (kind, submission) are rejected. */
static int case_malformed_domains(void) {
    const char *cn = "malformed-domains";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    /* unknown kind */
    manual_trace(&t, 9, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                 COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, 9, outs, 1, FX_O);
    /* out-of-domain submission */
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, 7, COLI_IQ2_TERMINAL_UNKNOWN,
                 COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                 COLI_IQ2_REFUSAL_ADMISSION, 1, 0);
    manual_result(&r, 7, COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_TERMINAL_UNKNOWN,
                  COLI_IQ2_PUBLICATION_UNKNOWN, COLI_IQ2_REFUSAL_ADMISSION);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "neither folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 2, cn,
                 "two rejections recorded");
    return g_failures;
}

/* A15: trace/result inconsistency is never folded. */
static int case_trace_result_mismatch(void) {
    const char *cn = "trace-result-mismatch";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                  COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                  COLI_IQ2_REFUSAL_ADMISSION);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "not folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 1, cn,
                 "mismatch recorded");
    return g_failures;
}

/* A16: fixture-only injection/refusal markers are rejected in production. */
static int case_fixture_only_isolation(void) {
    const char *cn = "fixture-only-isolation";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    /* injected flag (production) */
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_ERROR,
                 COLI_IQ2_NOT_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    t.injected = 1;
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_ERROR, COLI_IQ2_NOT_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    r.injected = 1;
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    /* TEST_INJECTED refusal marker */
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_NOT_SUBMITTED,
                 COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_TERMINAL_UNKNOWN,
                 COLI_IQ2_PUBLICATION_UNKNOWN,
                 COLI_IQ2_REFUSAL_TEST_INJECTED, 1, 0);
    manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                  COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                  COLI_IQ2_REFUSAL_TEST_INJECTED);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "markers rejected");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 2, cn,
                 "two rejections recorded");
    return g_failures;
}

/* =====================================================================
 * B. Settlement and ownership
 * ===================================================================== */

/* B1: first GEMV succeeds, second fails: the first published output is
 * discarded at the actual CPU-overwrite boundary. */
static int case_first_second_gemv(void) {
    const char *cn = "first-second-gemv";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    gq_act a;
    memset(&a, 0, sizeof a);   /* gq_act_set frees the prior buffers */
    if (!check(gq_act_set(&a, g_fx_x, 1, FX_I) == 0, cn, "act set")) return 1;
    stub_call_outcome ok_o, err_o;
    memset(&ok_o, 0, sizeof ok_o);
    ok_o.ret = 1;
    ok_o.result.submission = COLI_IQ2_SUBMITTED;
    ok_o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    ok_o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    ok_o.result.publication = COLI_IQ2_PUBLISHED;
    ok_o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    ok_o.trace_valid = 1;
    manual_trace(&ok_o.trace, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    memset(&err_o, 0, sizeof err_o);
    err_o.ret = 0;
    err_o.result.submission = COLI_IQ2_SUBMITTED;
    err_o.result.observed_terminal = COLI_IQ2_TERMINAL_ERROR;
    err_o.result.effective_terminal = COLI_IQ2_TERMINAL_ERROR;
    err_o.result.publication = COLI_IQ2_NOT_PUBLISHED;
    err_o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    err_o.trace_valid = 1;
    manual_trace(&err_o.trace, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_ERROR, COLI_IQ2_TERMINAL_ERROR,
                 COLI_IQ2_NOT_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    stub_script_call(&ok_o);
    stub_script_call(&err_o);
    int done = q36_iq2_xxs_metal_try2_act(g_fx_y[0], g_fx_w[0], GQ_IQ2_XXS,
                                          g_fx_y[1], g_fx_w[1], GQ_IQ2_XXS,
                                          &a, FX_O);
    gq_act_free(&a);
    check(done == 0, cn, "partial pair returns fallback");
    check_eq_u64(q36_cctv_metal_test_folded(), 2, cn, "both commands folded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "first output pending");
    /* the actual CPU-overwrite boundary (production fallback path) */
    float *pair[2] = { g_fx_y[0], g_fx_y[1] };
    q36_e1_v2_cpu_scratch_write(pair, 2, (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "discarded");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check(gpu_events(ev, 0, C30E_GPU_DISCARDED) >= 1, cn, "DISCARDED recorded");
    return g_failures;
}

/* B2: partial batch success followed by fallback: chunk 1 published, chunk
 * 2 failed; the CPU recompute region discards chunk 1's slices. */
static int case_partial_batch_fallback(void) {
    const char *cn = "partial-batch-fallback";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(130, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    gq_act a;
    memset(&a, 0, sizeof a);   /* gq_act_set frees the prior buffers */
    if (!check(gq_act_set(&a, g_fx_xbig, 130, FX_I) == 0, cn, "act set"))
        return 1;
    /* chunk 1 (rows 0..63, b=64) published; chunk 2 (rows 64..127) and
     * chunk 3 (rows 128..129) exceed the single script: the stub default
     * refuses them (the real production fallback path). */
    stub_call_outcome ok_o;
    memset(&ok_o, 0, sizeof ok_o);
    ok_o.ret = 1;
    ok_o.result.submission = COLI_IQ2_SUBMITTED;
    ok_o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    ok_o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    ok_o.result.publication = COLI_IQ2_PUBLISHED;
    ok_o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    ok_o.trace_valid = 1;
    manual_trace(&ok_o.trace, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 2,
                 (uint64_t)2 * 64 * FX_O);
    stub_script_call(&ok_o);
    /* drive the chunked batched path through the real wrapper */
    setenv("COLI_METAL_IQ2_XXS_BATCH", "1", 1);
    int done = q36_iq2_xxs_metal_try2_batch(g_fx_ychunk[0], g_fx_w[0],
                                            GQ_IQ2_XXS, g_fx_ychunk[1],
                                            g_fx_w[1], GQ_IQ2_XXS, &a, FX_O);
    gq_act_free(&a);
    unsetenv("COLI_METAL_IQ2_XXS_BATCH");
    check(done == 0, cn, "partial batch returns fallback");
    /* chunk 1 published + chunk 2 refused (default): 2 folds, 1 pending */
    check_eq_u64(q36_cctv_metal_test_folded(), 2, cn, "chunk folds");
    check_eq_u64(stub_multi_calls(), 2, cn, "chunk 2 reached the backend");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "chunk 1 pending");
    /* the production fallback boundary: CPU recompute over G,U */
    float *gu[2] = { g_fx_ychunk[0], g_fx_ychunk[1] };
    q36_e1_v2_cpu_scratch_write(gu, 2, (uint64_t)130 * FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "chunk discarded");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    /* the complete homogeneous reconciliation of chunk 1 emits its single
     * command-level DISCARDED fact; both slices reconciled exactly. */
    check(gpu_events(ev, 0, C30E_GPU_DISCARDED) >= 1, cn,
          "chunk command-level DISCARDED");
    check(gpu_events(ev, 0, C30E_GPU_REFUSED) >= 1, cn,
          "refused chunk recorded honestly");
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_settled : 0, 1, cn, "chunk 1 settled");
    return g_failures;
}

/* B3: identical addresses reused across operations: the first obligation
 * settles before the second registers; no stale match. */
static int case_scratch_reuse(void) {
    const char *cn = "scratch-reuse";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    for (int op = 0; op < 2; op++) {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                     COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
        manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                      COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                      COLI_IQ2_REFUSAL_UNKNOWN);
        float *outs[1] = { g_fx_y[0] };   /* the SAME buffer both operations */
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
        q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
        check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                     "settled before reuse");
    }
    check_eq_u64(q36_cctv_metal_test_folded(), 2, cn, "two commands");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_settled : 0, 2, cn, "both settled");
    return g_failures;
}

/* B4: ambiguous consumer match (two live identical intervals): never
 * settles; recorded as a matching failure. */
static int case_ambiguous_match(void) {
    const char *cn = "ambiguous-match";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    for (int op = 0; op < 2; op++) {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                     COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
        manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                      COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                      COLI_IQ2_REFUSAL_UNKNOWN);
        float *outs[1] = { g_fx_y[0] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    }
    check_eq_u64(q36_cctv_metal_test_pending_live(), 2, cn, "two live");
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 2, cn, "nothing settled");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 1, cn,
                 "ambiguity recorded");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* B5: duplicate settlement of one slice is refused without modifying
 * state; the adapter's exact-quantity rule is exercised directly. */
static int case_duplicate_settle(void) {
    const char *cn = "duplicate-settle";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    gq_act a;
    memset(&a, 0, sizeof a);   /* gq_act_set frees the prior buffers */
    if (!check(gq_act_set(&a, g_fx_x, 1, FX_I) == 0, cn, "act set")) return 1;
    const void *w[2] = { g_fx_w[0], g_fx_w[1] };
    float *y[2] = { g_fx_y[0], g_fx_y[1] };
    stub_call_outcome o;
    memset(&o, 0, sizeof o);
    o.ret = 1;
    o.result.submission = COLI_IQ2_SUBMITTED;
    o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    o.result.publication = COLI_IQ2_PUBLISHED;
    o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    o.trace_valid = 1;
    manual_trace(&o.trace, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 2,
                 (uint64_t)2 * FX_O);
    stub_script_call(&o);
    int ok = q36_iq2_xxs_metal_multi_w_raw(w, y, 2, &a, FX_O);
    gq_act_free(&a);
    if (!check(ok == 1, cn, "multi returned")) return 1;
    /* settle slice 1 legitimately through the accept boundary */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "partial");
    /* a duplicate settle of the same slice is refused by the adapter */
    c30e_cctv_gpu_token *tok = &g_q36_cctv_gpu_pending[0].token;
    c30e_cctv_capture_status rc = c30e_cctv_capture_gpu_command_settle_slice(
        g_q36_cctv_context, tok, 1, (uint64_t)FX_O, C30E_GPU_DISPOSITION_CONSUMED);
    check(rc != C30E_CCTV_CAPTURE_OK, cn, "duplicate slice settle refused");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "state intact");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* B6: incorrect aggregate quantity is refused without state change; the
 * subsequent legitimate complete settlement succeeds. */
static int case_wrong_quantity(void) {
    const char *cn = "wrong-quantity";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    c30e_cctv_gpu_token *tok = &g_q36_cctv_gpu_pending[0].token;
    c30e_cctv_capture_status rc = c30e_cctv_capture_gpu_command_disposition(
        g_q36_cctv_context, tok, (uint64_t)FX_O - 1, C30E_GPU_DISPOSITION_CONSUMED);
    check(rc != C30E_CCTV_CAPTURE_OK, cn, "partial aggregate refused");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "state intact");
    /* the legitimate complete settlement succeeds */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "settled");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* B7: a stale token from a closed forward never settles a later command. */
static int case_stale_token_forward(void) {
    const char *cn = "stale-token-forward";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    /* forward 1: fold + close without settling */
    if (!open_forward(1, Q36_CCTV_PHASE_DECODE, cn)) return 1;
    if (!q36_cctv_test_layer_enter(3)) { fail(cn, "layer"); return 1; }
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    c30e_cctv_gpu_token stale = g_q36_cctv_gpu_pending[0].token;
    check(stale.command_id != 0, cn, "token issued");
    q36_cctv_test_layer_leave();
    q36_cctv_test_forward_leave();
    check_eq_u64(q36_cctv_metal_test_unresolved(), 1, cn, "unresolved retained");
    /* forward 2: a new command; the stale token must not settle it */
    if (!open_forward(1, Q36_CCTV_PHASE_DECODE, cn)) return 1;
    if (!q36_cctv_test_layer_enter(3)) { fail(cn, "layer2"); return 1; }
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    c30e_cctv_capture_status rc = c30e_cctv_capture_gpu_command_disposition(
        g_q36_cctv_context, &stale, (uint64_t)FX_O, C30E_GPU_DISPOSITION_CONSUMED);
    check(rc != C30E_CCTV_CAPTURE_OK, cn, "stale token refused");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "new command intact");
    /* settle the new command legitimately; only forward 1's obligation
     * remains unresolved at closure */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    q36_cctv_test_layer_leave();
    q36_cctv_test_forward_leave();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_unresolved : 0, 1, cn,
                 "adapter unresolved retained");
    return g_failures;
}

/* B8: parent cancellation with a pending obligation: honest unresolved
 * metadata; the adapter closure is INCOMPLETE, never fabricated away. */
static int case_parent_cancel_pending(void) {
    const char *cn = "parent-cancel-pending";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "pending");
    q36_cctv_test_forward_cancel();
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "table cleared");
    check_eq_u64(q36_cctv_metal_test_unresolved(), 1, cn, "unresolved honest");
    q36_cctv_test_finish(Q36_CCTV_CANCELLED);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check(sc && sc->closure[0] == C30E_GPU_CLOSURE_INCOMPLETE, cn,
          "INCOMPLETE closure");
    return g_failures;
}

/* =====================================================================
 * C. Admission and capacity
 * ===================================================================== */

/* C1: the 16-command cap per forward; computation continues after the cap;
 * legitimate settlement after admission closure is permitted. */
static int case_cap_16(void) {
    const char *cn = "cap-16";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    /* 20 distinct published GEMV commands; the last four exceed the cap */
    static float ybuf[20][FX_O];
    for (int i = 0; i < 20; i++) {
        stub_call_outcome o;
        memset(&o, 0, sizeof o);
        o.ret = 1;
        o.result.submission = COLI_IQ2_SUBMITTED;
        o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
        o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
        o.result.publication = COLI_IQ2_PUBLISHED;
        o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
        o.trace_valid = 1;
        manual_trace(&o.trace, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                     COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
        stub_script_call(&o);
    }
    int all_done = 1;
    for (int i = 0; i < 20; i++) {
        ColiMetalTensor *tensor = NULL;
        int done = q36_iq2_xxs_metal_try(ybuf[i], g_fx_x, g_fx_w[0],
                                         GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
        if (done != 1) all_done = 0;   /* computation proceeds normally */
    }
    check(all_done, cn, "all 20 computations succeeded");
    check_eq_u64(stub_gemv_calls(), 20, cn, "all reached the backend");
    check_eq_u64(q36_cctv_metal_test_folded(), 16, cn, "cap: 16 folded");
    check_eq_u64(q36_cctv_metal_test_cap_closures(), 1, cn, "cap closure");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 16, cn, "16 pending");
    /* legitimate settlement AFTER admission closure is permitted */
    q36_e1_v2_accept(ybuf[0], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 15, cn, "settled after cap");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check(sc && sc->admission_closed[0] == C30E_GPU_ADMISSION_CAP, cn,
          "admission CAP");
    check_eq_u64(sc ? sc->commands_admitted[0] : 0, 16, cn, "16 admitted");
    return g_failures;
}

/* C2: two forwards, each with its own independent cap. */
static int case_two_forward_caps(void) {
    const char *cn = "two-forward-caps";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    static float ybuf[16][FX_O];
    for (int f = 0; f < 2; f++) {
        if (!open_forward(1, Q36_CCTV_PHASE_DECODE, cn)) return 1;
        if (!q36_cctv_test_layer_enter(3)) { fail(cn, "layer"); return 1; }
        for (int i = 0; i < 16; i++) {
            stub_call_outcome o;
            memset(&o, 0, sizeof o);
            o.ret = 1;
            o.result.submission = COLI_IQ2_SUBMITTED;
            o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
            o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
            o.result.publication = COLI_IQ2_PUBLISHED;
            o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
            o.trace_valid = 1;
            manual_trace(&o.trace, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                         COLI_IQ2_TERMINAL_COMPLETED,
                         COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                         COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
            stub_script_call(&o);
        }
        for (int i = 0; i < 16; i++) {
            ColiMetalTensor *tensor = NULL;
            int done = q36_iq2_xxs_metal_try(ybuf[i], g_fx_x, g_fx_w[0],
                                             GQ_IQ2_XXS, 1, FX_I, FX_O,
                                             &tensor);
            check(done == 1, cn, "computation proceeds");
        }
        q36_cctv_test_layer_leave();
        q36_cctv_test_forward_leave();
    }
    check_eq_u64(q36_cctv_metal_test_folded(), 32, cn, "2 x 16 folded");
    check_eq_u64(q36_cctv_metal_test_cap_closures(), 2, cn, "two cap closures");
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check(sc && sc->forwards_admitted == 2, cn, "two forwards admitted");
    check_eq_u64(sc ? sc->commands_admitted[0] : 0, 16, cn, "forward 1 cap");
    check_eq_u64(sc ? sc->commands_admitted[1] : 0, 16, cn, "forward 2 cap");
    return g_failures;
}

/* C3: explicit opt-in: without C30E_CCTV_METAL=1 no GPU admission and no
 * GPU observation; an accelerated request does not qualify as CPU-only. */
static int case_optin_off(void) {
    const char *cn = "optin-off";
    setup_common(0, 1);   /* optin off, metal requested */
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    check(!q36_cctv_metal_test_admitted(), cn, "no GPU admission");
    check(q36_cctv_metal_test_exclusions() &
              Q36_CCTV_GPU_EXCL_NO_OPTIN, cn, "NO_OPTIN recorded");
    check(q36_cctv_metal_test_exclusions() &
              Q36_CCTV_GPU_EXCL_ACCELERATED_UNOBSERVED, cn,
          "accelerated unobserved recorded");
    /* the accelerated request must NOT open the CPU-only typed window */
    q36_cctv_test_phase_set(Q36_CCTV_PHASE_PREFILL);
    q36_cctv_test_forward_enter(&g_topo.cfg, 64);
    check(!q36_cctv_test_observing(), cn,
          "accelerated request did not qualify as CPU-only");
    return g_failures;
}

/* C4: invalid opt-in values are excluded exactly like unset. The runtime
 * opt-in predicate is cached per process (the environment is fixed for the
 * engine's lifetime), so the runner launches one process per invalid value
 * (argv[2]). */
static int case_optin_invalid(int argc, char **argv) {
    const char *cn = "optin-invalid";
    const char *value = argc > 2 ? argv[2] : "0";
    /* set the invalid value BEFORE the first opt-in evaluation */
    setenv("C30E_CCTV_METAL", value, 1);
    setenv("SERVE", "1", 1);
    setenv("C30E_CCTV", "1", 1);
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
    topo_supported(&g_topo);
    (void)q36_iq2_metal_enabled();
    check(!q36_cctv_metal_test_runtime_requested(), cn,
          "invalid opt-in value not accepted");
    if (!begin_request(cn)) return 1;
    check(!q36_cctv_metal_test_admitted(), cn, "no GPU admission");
    check(q36_cctv_metal_test_exclusions() & Q36_CCTV_GPU_EXCL_NO_OPTIN, cn,
          "NO_OPTIN recorded for invalid value");
    return g_failures;
}

/* C5: Metal not requested: no GPU admission; the CPU-only typed profile
 * remains valid (no acceleration engaged). */
static int case_metal_not_requested(void) {
    const char *cn = "metal-not-requested";
    setup_common(1, 0);   /* optin on, metal IQ2 NOT requested */
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    check(!q36_cctv_metal_test_admitted(), cn, "no GPU admission");
    check(q36_cctv_metal_test_exclusions() &
              Q36_CCTV_GPU_EXCL_METAL_NOT_REQUESTED, cn,
          "METAL_NOT_REQUESTED recorded");
    /* the request is NOT accelerated: the CPU-only typed profile applies */
    if (!open_forward(64, Q36_CCTV_PHASE_PREFILL, cn)) return 1;
    if (!q36_cctv_test_layer_enter(3)) { fail(cn, "layer"); return 1; }
    check(q36_cctv_test_observing(), cn, "CPU-only typed window open");
    q36_cctv_test_layer_leave();
    q36_cctv_test_forward_leave();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, 0), 0, cn, "no GPU events");
    return g_failures;
}

/* C6: observation failure (identity exhaustion) stops further GPU
 * observation for the window; legitimate settlement remains permitted. */
static int case_observation_failure_stop(void) {
    const char *cn = "observation-failure-stop";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    /* force identity exhaustion on the context (cursor 0: the next identity
     * allocation fails) */
    c30e_cctv_capture_test_force_context_identity_cursor(
        g_q36_cctv_context, 0);
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "fold refused");
    check(q36_cctv_metal_test_trace_stopped(), cn, "tracing stopped");
    check(q36_cctv_metal_test_exclusions() &
              Q36_CCTV_GPU_EXCL_OBSERVATION_FAILURE, cn,
          "failure recorded");
    /* further trace requests return NULL (no observation fabricated) */
    ColiIq2GpuTrace t2;
    check(q36_cctv_metal_test_trace_request(&t2) == NULL, cn,
          "no further traces");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* C7: final scope cleanup: captured before destroy, no OPEN finalized
 * scope, pending cleared, caller metadata retained. */
static int case_final_scope_cleanup(void) {
    const char *cn = "final-scope-cleanup";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check(sc != NULL, cn, "final scope captured");
    if (!sc) return 1;
    check(sc->closure[0] != C30E_GPU_CLOSURE_OPEN, cn, "no OPEN finalized scope");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "pending cleared");
    check_eq_u64(q36_cctv_metal_test_unresolved(), 0, cn, "no unresolved");
    check_eq_u64(q36_cctv_metal_test_finish_status(), C30E_CCTV_CAPTURE_OK, cn,
                 "scope capture OK");
    return g_failures;
}

/* =====================================================================
 * D. Noninterference
 * ===================================================================== */

/* D1: CCTV observation is independent of Q36_E1_ACCOUNTING (off). */
static int case_e1_off_independence(void) {
    const char *cn = "e1-off-independence";
    setup_common(1, 1);   /* Q36_E1_ACCOUNTING unset by setup_common */
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    stub_script_gemv_published(FX_O);
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    check(done == 1, cn, "computation unchanged with E1 off");
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "CCTV observes with E1 off");
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "CCTV settles");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* D2: with E1 accounting ON, the E1 v2 totals remain correct and CCTV
 * observation runs alongside without altering them. */
static int case_e1_on_preservation(void) {
    const char *cn = "e1-on-preservation";
    setup_common(1, 1);
    setenv("Q36_E1_ACCOUNTING", "1", 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    stub_script_gemv_published(FX_O);
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    check(done == 1, cn, "computation unchanged with E1 on");
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "CCTV folded");
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "CCTV settled");
    /* E1 v2 authoritative data: the consumed total advanced by exactly the
     * accepted units for this phase (the E1 behavior is unchanged). */
    e1_phase phase = q36_e1_phase();
    check(g_q36_e1_v2_consumed[(int)phase] >= (unsigned long long)FX_O, cn,
          "E1 consumed total preserved");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* D3: inference preservation: the wrapper returns exactly the backend
 * result; observation success or failure never rewrites it. */
static int case_inference_preservation(void) {
    const char *cn = "inference-preservation";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    /* success */
    stub_script_gemv_published(FX_O);
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    check(done == 1, cn, "success preserved");
    /* refusal: the production contract requires the CPU fallback completion
     * witness (q36_e1_iq2_cpu_done) after a failed GPU attempt before the
     * next logical operation; simulate the actual fallback boundary. */
    stub_script_gemv_refused();
    done = q36_iq2_xxs_metal_try(g_fx_y[1], g_fx_x, g_fx_w[1],
                                 GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    check(done == 0, cn, "refusal preserved");
    q36_e1_iq2_cpu_done();
    /* no script left: default refused */
    done = q36_iq2_xxs_metal_try(g_fx_y[2], g_fx_x, g_fx_w[2],
                                 GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    check(done == 0, cn, "default refused preserved");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* D4: no stale observation state after request finish: hooks are no-ops,
 * counters retained, pending cleared. */
static int case_no_stale_after_finish(void) {
    const char *cn = "no-stale-after-finish";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, FX_O);
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    uint32_t folded_before = q36_cctv_metal_test_folded();
    /* post-finish hooks change nothing */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    float *scr[1] = { g_fx_y[0] };
    q36_e1_v2_cpu_scratch_write(scr, 1, (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), folded_before, cn,
                 "counters retained");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "no pending");
    check(!q36_cctv_metal_test_window(), cn, "window closed");
    return g_failures;
}

/* D5: privacy: logical identities only; no hardware identifiers, raw
 * handles or addresses in the footage. */
static int case_privacy_identities(void) {
    const char *cn = "privacy-identities";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    stub_script_gemv_published(FX_O);
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    check(done == 1, cn, "computation");
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    static const char *allow[] = { "iq2_xxs_gemv", "iq2_xxs_gemm",
                                   "iq2_xxs_multi" };
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        check(e->gpu.device_id == Q36_CCTV_GPU_DEVICE_ID &&
                  e->gpu.queue_id == Q36_CCTV_GPU_QUEUE_ID,
              cn, "logical identities only");
        int labeled = 0;
        for (size_t k = 0; k < 3; k++)
            if (!strcmp(e->gpu.pipeline_label, allow[k])) labeled = 1;
        check(labeled, cn, "allowlisted pipeline label");
        check(e->gpu.pipeline_hash == 0, cn, "pipeline hash unavailable");
    }
    return g_failures;
}

/* =====================================================================
 * E2.3c1-M2R1 — residual independent-review obligation closures.
 *
 * M2-F01: exact execution-profile eligibility (the reconciled production
 * predicate). M2-F02: early backend refusal translation (authentic
 * pre-workload M1 refusals). M2-F03: exact caller output disposition
 * (complete-abandonment proof, reclaim honesty, bounded region handling).
 * Same evidence classification as above: SYNTHETIC CALLER/BACKEND
 * INTEGRATION — the actual production caller helpers and the accepted M0
 * adapter; no Metal dispatch, no device, no model launch, no inference.
 * ===================================================================== */

/* ---- M2-F01: execution-profile eligibility ---- */

/* E1: the supported profile is eligible: the reconciled predicate reads the
 * actual source state (all accelerated paths inactive in this build), the
 * forward is admitted and the GPU window arms. Positive control: the new
 * checks never break the supported profile. */
static int case_eligibility_supported(void) {
    const char *cn = "eligibility-supported";
    setup_common(1, 1);
    fx_buffers_init();
    check(q36_cctv_backend_ok() == 1, cn, "supported profile backend_ok");
    if (!begin_request(cn)) return 1;
    check(q36_cctv_metal_test_admitted(), cn, "GPU profile admitted");
    if (!open_forward(64, Q36_CCTV_PHASE_PREFILL, cn)) return 1;
    check(q36_cctv_metal_test_window(), cn, "GPU window armed");
    q36_cctv_test_layer_leave();
    q36_cctv_test_forward_leave();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* E2: MTP draft work is an unsupported accelerated execution profile: the
 * admission records the explicit exclusion, no GPU admission, and the
 * forward never opens the computational window — lifecycle-only evidence,
 * never a CPU-only or qualified Metal computational coverage claim. */
static int case_eligibility_mtp(void) {
    const char *cn = "eligibility-mtp";
    setup_common(1, 1);
    fx_buffers_init();
    g_q36_mtp.on = 1;   /* the actual production MTP state fact */
    check(q36_cctv_backend_ok() == 0, cn, "MTP excludes backend_ok");
    if (!begin_request(cn)) return 1;
    check(!q36_cctv_metal_test_admitted(), cn, "no GPU admission");
    check(q36_cctv_metal_test_exclusions() &
              Q36_CCTV_GPU_EXCL_ACCELERATED_PROFILE, cn,
          "ACCELERATED_PROFILE recorded");
    /* the request must NOT open the computational window */
    q36_cctv_test_phase_set(Q36_CCTV_PHASE_PREFILL);
    q36_cctv_test_forward_enter(&g_topo.cfg, 64);
    check(!q36_cctv_test_observing(), cn,
          "accelerated profile did not qualify for computation");
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, 0), 0, cn, "no GPU events fabricated");
    return g_failures;
}

/* E3: the reconciled eligibility predicate matrix. The pure production
 * reconciliation helper is exercised exhaustively over every combination of
 * the actual execution-profile facts (Vulkan chain, CUDA chain, Vulkan dense
 * copy, Vulkan expert tier, CUDA expert tier, active qpack, MTP); the
 * backend_ok wiring is exercised through the actual state reachable in this
 * build. In this build configuration the device-tier and qpack predicates
 * are compile-time zero stubs (vk_tier.h / qwen36_tier.h / qwen36_qpack.h)
 * and the dense-chain globals are not compiled (COLI_VULKAN/COLI_CUDA
 * unset) — documented source proof, not a fabricated fact; the wiring from
 * the actual facts is qualified by the production source-placement verifier
 * and the compile-only accelerated-configuration controls. */
static int case_eligibility_profile_matrix(void) {
    const char *cn = "eligibility-profile-matrix";
    setup_common(1, 1);
    fx_buffers_init();
    /* Exhaustive matrix over the seven production facts. */
    for (int m = 0; m < 128; m++) {
        int vc = m & 1, cc = (m >> 1) & 1, vd = (m >> 2) & 1;
        int vt = (m >> 3) & 1, ct = (m >> 4) & 1, qp = (m >> 5) & 1;
        int mt = (m >> 6) & 1;
        int want = vc || cc || vd || vt || ct || qp || mt;
        int got = q36_cctv_accel_profile_active(vc, cc, vd, vt, ct, qp, mt);
        if (got != want) {
            fail(cn, "profile matrix mismatch");
            return 1;
        }
    }
    /* The actual wiring: supported profile (all facts inactive) eligible. */
    check(q36_cctv_backend_ok() == 1, cn, "supported profile eligible");
    /* The actual state fact: MTP active excludes. */
    g_q36_mtp.on = 1;
    check(q36_cctv_backend_ok() == 0, cn, "MTP excludes");
    g_q36_mtp.on = 0;
    check(q36_cctv_backend_ok() == 1, cn, "MTP inactive restores eligibility");
    return g_failures;
}

/* ---- M2-F02: early backend refusal translation ---- */

/* Build the EXACT trace fact combination the accepted M1 backend produces
 * for an authentic pre-workload refusal: iq2_trace_init() fresh state
 * (dispatch_count=0, refusal ADMISSION, NOT_SUBMITTED, UNKNOWN
 * terminals/publication) with the early-return guard leaving everything
 * else zero. The argument-guard variant flips refusal to ARGUMENT exactly
 * as the backend does before its guards. dispatch_count is NEVER
 * prepopulated. */
static void early_refusal_trace(ColiIq2GpuTrace *t, uint32_t kind,
                                uint32_t refusal) {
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
    t->grid_x = t->grid_y = t->grid_z = 0;
    t->threadgroup_x = t->threadgroup_y = t->threadgroup_z = 0;
    t->covered_units = 0;
    t->host_encode_ns = t->host_commit_ns = t->host_completed_ns = 0;
}

/* F1: authentic early GEMV refusals (ADMISSION via the BackendCallGuard and
 * ARGUMENT via the argument guards — both return before iq2_trace_workload)
 * fold as truthful refused-command footage: zero executed units, absent
 * stage timestamps, the actual refusal classification, no fabricated
 * workload geometry, no pending obligation. */
static int case_early_refusal_gemv(void) {
    const char *cn = "early-refusal-gemv";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    static const uint32_t cats[] = { (uint32_t)COLI_IQ2_REFUSAL_ADMISSION,
                                     (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT };
    for (size_t i = 0; i < sizeof cats / sizeof cats[0]; i++) {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMV, cats[i]);
        manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                      COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                      cats[i]);
        float *outs[1] = { g_fx_y[0] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1,
                                 (uint64_t)FX_O);
    }
    check_eq_u64(q36_cctv_metal_test_folded(), 2, cn, "early refusals folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 0, cn,
                 "no translation failure");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "no obligations");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_REFUSED), 2, cn, "REFUSED events");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_COMMIT), 0, cn, "no COMMIT");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_COMPLETED), 0, cn, "no COMPLETED");
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        check(e->gpu.covered_units == 0, cn, "zero executed units");
        check(e->gpu.host_encode_ns == 0 && e->gpu.host_commit_ns == 0 &&
                  e->gpu.host_completed_ns == 0, cn, "timestamps unavailable");
        check(e->gpu.grid_x == 0 && e->gpu.threadgroup_x == 0, cn,
              "no fabricated geometry");
    }
    /* the actual refusal classification is preserved */
    {
        int adm = 0, arg = 0;
        for (size_t i = 0; i < ev->event_count; i++) {
            const c30e_cctv_event *e = &ev->events[i];
            if (e->hdr.event_family != C30E_EV_GPU) continue;
            if (e->gpu.refusal_reason == C30E_GPU_REFUSAL_ADMISSION) adm++;
            if (e->gpu.refusal_reason == C30E_GPU_REFUSAL_ARGUMENT) arg++;
        }
        check(adm == 1 && arg == 1, cn, "refusal classifications preserved");
    }
    return g_failures;
}

/* F2: authentic early MULTI refusal: the attempted multiplicity is the
 * caller's actual output count (the same argument handed to the backend),
 * never invented from the trace; zero executed units and the actual refusal
 * classification are preserved. */
static int case_early_refusal_multi(void) {
    const char *cn = "early-refusal-multi";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    early_refusal_trace(&t, C30E_E1_TRACE_KIND_MULTI,
                        (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
    manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                  COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                  (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
    float *outs[2] = { g_fx_y[0], g_fx_y[2] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs, 2,
                             (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "early refusal folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 0, cn,
                 "no translation failure");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "no obligations");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_REFUSED), 1, cn, "REFUSED event");
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        check(e->gpu.covered_units == 0, cn, "zero executed units");
        check(e->gpu.refusal_reason == C30E_GPU_REFUSAL_ARGUMENT, cn,
              "refusal classification preserved");
    }
    return g_failures;
}

/* F3: synthetic GEMM early refusal (GEMM remains caller-absent in
 * production — no artificial production caller is created; this is
 * translation coverage only, exactly like the accepted gemm-synthetic
 * scenario). */
static int case_early_refusal_gemm(void) {
    const char *cn = "early-refusal-gemm";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMM,
                        (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
    manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                  COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                  (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
    float *outs[1] = { g_fx_y[0] };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMM, outs, 1,
                             (uint64_t)FX_O * 2);
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "GEMM refusal folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 0, cn,
                 "no translation failure");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_REFUSED), 1, cn, "REFUSED event");
    return g_failures;
}

/* F4: contradictory dispatch_count=0 traces remain translation failures:
 * the early-refusal recognition is exact, never a general relaxation. The
 * strict obligations for SUBMITTED / SUBMISSION-UNKNOWN traces are
 * unchanged, and the trace/result consistency check still runs first. */
static int case_early_refusal_contradictions(void) {
    const char *cn = "early-refusal-contradictions";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    float *outs1[1] = { g_fx_y[0] };
    float *outs2[2] = { g_fx_y[0], g_fx_y[1] };
    ColiIq2Result r;
    ColiIq2GpuTrace t;
    /* (a) dispatch=0 with SUBMITTED: strict submission obligations intact */
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 0, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs1, 1, FX_O);
    /* (b) dispatch=0 with checked covered units: contradictory */
    early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMV,
                        (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
    t.covered_units = FX_O;
    manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                  COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                  (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs1, 1, FX_O);
    /* (c) dispatch=0 with a stage timestamp: contradictory */
    early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMV,
                        (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
    t.host_commit_ns = 5;
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs1, 1, FX_O);
    /* (d) dispatch=0 with a post-workload refusal category (RESOLVE):
     * the backend only reaches RESOLVE after the workload check */
    early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMV,
                        (uint32_t)COLI_IQ2_REFUSAL_RESOLVE);
    manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                  COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                  (uint32_t)COLI_IQ2_REFUSAL_RESOLVE);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs1, 1, FX_O);
    /* (e) dispatch=0 GEMV with output_count != 1: indeterminate command */
    early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMV,
                        (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
    manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                  COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                  (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs2, 2, FX_O);
    /* (f) dispatch=0 MULTI with output_count 0: invalid command, no
     * invented multiplicity */
    early_refusal_trace(&t, C30E_E1_TRACE_KIND_MULTI,
                        (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs1, 0, FX_O);
    /* (g) dispatch=0 MULTI with output_count beyond the backend domain */
    early_refusal_trace(&t, C30E_E1_TRACE_KIND_MULTI,
                        (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs2, 513,
                             FX_O);
    /* (h) dispatch=0 with checked geometry: contradictory */
    early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMV,
                        (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
    t.grid_x = 16;
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs1, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "nothing folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 8, cn,
                 "eight contradictions failed");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* ---- M2-F03: exact caller output disposition ---- */

#define FX_U 100u   /* the assignment's 100-unit publication geometry */
static float g_fx_b18[18][4];   /* 18 distinct region destinations */

/* Publish one GEMV command with a `units`-unit output at `out` through the
 * actual fold helper (SUBMITTED/COMPLETED/PUBLISHED). */
static void publish_gemv_units(float *out, uint64_t units) {
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, units);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    float *outs[1] = { out };
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, units);
}

/* D1 (defect A regression): ONE unit of a 100-unit GEMV publication
 * overlapping an impending overwrite is NOT complete logical abandonment:
 * the obligation is not settled as DISCARDED; it becomes an honest
 * unresolved reclaim with explicit failure metadata; a later consumption
 * attempt at the identical address and original quantity must NOT settle
 * it (obligation 6). */
static int case_disposition_one_unit_overlap(void) {
    const char *cn = "disposition-one-unit-overlap";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    publish_gemv_units(g_fx_y[0], FX_U);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "published");
    /* a 1-unit region overlapping the 100-unit publication: partial */
    float *one[1] = { g_fx_y[0] };
    q36_e1_v2_cpu_scratch_write(one, 1, 1);
    check_eq_u64(q36_cctv_metal_test_reclaims(), 1, cn, "reclaim recorded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "obligation retained unresolved");
    check(q36_cctv_metal_test_exclusions() & Q36_CCTV_GPU_EXCL_MATCHING, cn,
          "matching failure metadata");
    /* obligation 6: the invalidated output must not settle as consumed on
     * an address+quantity match */
    q36_e1_v2_accept(g_fx_y[0], FX_U);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "consumption attempt did not settle");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    check_eq_u64(q36_cctv_metal_test_unresolved(), 1, cn, "unresolved");
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_DISCARDED), 0, cn,
                 "no DISCARDED without complete abandonment proof");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_CONSUMED), 0, cn,
                 "no CONSUMED for the invalidated output");
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_settled : 0, 0, cn, "nothing settled");
    return g_failures;
}

/* D2: partial overlap of an IDENTIFIED MULTI slice invalidates that slice
 * only; the other slices stay exactly settleable (noncontiguous MULTI
 * destinations and mixed settlement preserved). */
static int case_disposition_multi_partial_slice(void) {
    const char *cn = "disposition-multi-partial-slice";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        manual_trace(&t, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                     COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 2,
                     (uint64_t)2 * FX_O);
        manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                      COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                      COLI_IQ2_REFUSAL_UNKNOWN);
        float *outs[2] = { g_fx_y[0], g_fx_y[2] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs, 2,
                                 (uint64_t)FX_O);
    }
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "published");
    /* half of slice 1 only: partial overlap of the identified slice */
    float *half[1] = { g_fx_y[0] };
    q36_e1_v2_cpu_scratch_write(half, 1, (uint64_t)FX_O / 2);
    check_eq_u64(q36_cctv_metal_test_reclaims(), 1, cn, "slice reclaim");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "command retained (one slice unresolved)");
    /* the untouched slice 2 still settles exactly */
    q36_e1_v2_accept(g_fx_y[2], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "command not complete (invalid slice)");
    /* the invalidated slice must not settle as consumed on address+quantity */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    check_eq_u64(q36_cctv_metal_test_unresolved(), 1, cn, "unresolved");
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_settled : 0, 0, cn,
                 "no command-level settlement");
    return g_failures;
}

/* D3: complete overwrite of a published output at the authoritative
 * CPU-overwrite boundary IS complete abandonment: the aggregate settles
 * DISCARDED through the unchanged M0R3 rules. */
static int case_disposition_full_overwrite(void) {
    const char *cn = "disposition-full-overwrite";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    publish_gemv_units(g_fx_y[0], FX_U);
    float *full[1] = { g_fx_y[0] };
    q36_e1_v2_cpu_scratch_write(full, 1, FX_U);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "discarded");
    check_eq_u64(q36_cctv_metal_test_reclaims(), 0, cn, "no reclaim");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check(gpu_events(ev, 0, C30E_GPU_DISCARDED) >= 1, cn,
          "complete abandonment settled DISCARDED");
    check_eq_u64(q36_cctv_metal_test_unresolved(), 0, cn, "resolved");
    return g_failures;
}

/* D4: complete overwrite of SELECTED MULTI slices settles exactly those
 * identified slices (M0R3 slice identities); the remaining slices are
 * untouched and settle normally at their actual consumption (mixed
 * settlement preserved). */
static int case_disposition_multi_selected_slices(void) {
    const char *cn = "disposition-multi-selected-slices";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        manual_trace(&t, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                     COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 2,
                     (uint64_t)2 * FX_O);
        manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                      COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                      COLI_IQ2_REFUSAL_UNKNOWN);
        float *outs[2] = { g_fx_y[0], g_fx_y[2] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs, 2,
                                 (uint64_t)FX_O);
    }
    /* overwrite slice 1 completely; slice 2 untouched */
    float *sel[1] = { g_fx_y[0] };
    q36_e1_v2_cpu_scratch_write(sel, 1, (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "command live until every slice settles");
    q36_e1_v2_accept(g_fx_y[2], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "all slices settled");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    check_eq_u64(q36_cctv_metal_test_unresolved(), 0, cn, "resolved");
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_mixed : 0, 1, cn, "mixed command");
    check_eq_u64(sc ? sc->commands_settled : 0, 0, cn,
                 "mixed disposition has no command-level fact");
    return g_failures;
}

/* D5 (defect B regression): a new logical operation BEGINNING and then
 * REFUSING must not establish complete discard. The begin reclaims (honest
 * unresolved + failure metadata); the refusal folds as truthful
 * refused-command footage; no DISCARDED is claimed anywhere. */
static int case_disposition_begin_then_refuse(void) {
    const char *cn = "disposition-begin-then-refuse";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    publish_gemv_units(g_fx_y[0], FX_U);
    /* a new logical operation begins reusing the same destination */
    float *claim[1] = { g_fx_y[0] };
    q36_e1_v2_begin_slices(1, 1, FX_U, claim, 1, FX_U);
    check_eq_u64(q36_cctv_metal_test_reclaims(), 1, cn, "begin reclaimed");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "obligation retained unresolved");
    /* the new operation is refused before any workload: truthful footage */
    {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMV,
                            (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
        manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                      COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                      (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
        float *outs[1] = { g_fx_y[0] };
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1,
                                 FX_U);
    }
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_DISCARDED), 0, cn,
                 "begin alone never establishes discard");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_REFUSED), 1, cn,
                 "refusal recorded honestly");
    check_eq_u64(q36_cctv_metal_test_unresolved(), 1, cn,
                 "reclaimed obligation unresolved");
    return g_failures;
}

/* D6: proven logical abandonment at the authoritative boundary via the
 * UNION of two regions completely covering one slice: exact union coverage
 * arithmetic (overlapping/disjoint regions counted once). */
static int case_disposition_proven_abandonment(void) {
    const char *cn = "disposition-proven-abandonment";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    publish_gemv_units(g_fx_y[0], 8);
    float * halves[2] = { g_fx_y[0], g_fx_y[0] + 4 };
    q36_e1_v2_cpu_scratch_write(halves, 2, 4);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "union coverage discarded the output");
    check_eq_u64(q36_cctv_metal_test_reclaims(), 0, cn, "no reclaim");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check(gpu_events(ev, 0, C30E_GPU_DISCARDED) >= 1, cn, "DISCARDED");
    return g_failures;
}

/* D7: partial overwrite followed by attempted consumption — the explicit
 * obligation-6 sequence: the invalidated output can never settle as
 * consumed merely because its address and original quantity match. */
static int case_disposition_partial_then_consume(void) {
    const char *cn = "disposition-partial-then-consume";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    publish_gemv_units(g_fx_y[0], FX_U);
    float *half[1] = { g_fx_y[0] };
    q36_e1_v2_cpu_scratch_write(half, 1, 50);   /* half the output */
    check_eq_u64(q36_cctv_metal_test_reclaims(), 1, cn, "partial reclaim");
    q36_e1_v2_accept(g_fx_y[0], FX_U);          /* identical address+quantity */
    q36_e1_v2_accept(g_fx_y[0], 50);            /* a different quantity */
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "never settled after partial overwrite");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    check_eq_u64(q36_cctv_metal_test_unresolved(), 1, cn, "unresolved");
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_CONSUMED), 0, cn, "no CONSUMED");
    return g_failures;
}

/* D8: identical destination addresses reused by new operations: the first
 * obligation is reclaimed at the new operation's begin (never settleable as
 * consumed afterwards); the second operation's obligation settles normally
 * at its actual consumption — no stale match, no ambiguity failure. */
static int case_disposition_address_reuse(void) {
    const char *cn = "disposition-address-reuse";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    publish_gemv_units(g_fx_y[0], FX_U);
    float *claim[1] = { g_fx_y[0] };
    q36_e1_v2_begin_slices(1, 1, FX_U, claim, 1, FX_U);  /* new op claims B */
    check_eq_u64(q36_cctv_metal_test_reclaims(), 1, cn, "first reclaimed");
    publish_gemv_units(g_fx_y[0], FX_U);   /* the new operation publishes */
    check_eq_u64(q36_cctv_metal_test_pending_live(), 2, cn, "two obligations");
    q36_e1_v2_accept(g_fx_y[0], FX_U);     /* consumes the SECOND output */
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "only the reclaimed obligation remains");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 0, cn,
                 "no ambiguity failure (invalid slice skipped)");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    check_eq_u64(q36_cctv_metal_test_unresolved(), 1, cn,
                 "reclaimed obligation unresolved");
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_settled : 0, 1, cn, "one settled");
    return g_failures;
}

/* D9: invalid/null destination arrays and malformed counts: honest failure
 * metadata, no settlement-state modification, no crash. */
static int case_disposition_invalid_arrays(void) {
    const char *cn = "disposition-invalid-arrays";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    publish_gemv_units(g_fx_y[0], FX_U);
    uint32_t before = q36_cctv_metal_test_reclaims();
    const float *nulls[2] = { g_fx_y[0], NULL };
    q36_cctv_metal_test_scratch((const float *const *)nulls, 2, FX_U);
    q36_cctv_metal_test_scratch(NULL, 2, FX_U);         /* null array */
    q36_cctv_metal_test_scratch((const float *const *)&g_fx_y[0][0], -1,
                                FX_U);                  /* negative count */
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 3, cn,
                 "three honest failures");
    check_eq_u64(q36_cctv_metal_test_reclaims(), before, cn,
                 "no state modification");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "obligation untouched");
    /* count 0 with a null array: the legitimate no-output begin */
    q36_cctv_metal_test_begin(NULL, 0, 0);
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 3, cn,
                 "no-output begin is not a failure");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* D10: quantity and address arithmetic overflow: validation precedes any
 * dereference or settlement-state modification; no wrap, no crash. */
static int case_disposition_overflow_arithmetic(void) {
    const char *cn = "disposition-overflow-arithmetic";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    publish_gemv_units(g_fx_y[0], FX_U);
    uint32_t before = q36_cctv_metal_test_reclaims();
    const float *ok[1] = { g_fx_y[0] };
    /* byte-size conversion overflow: slice_units beyond the float domain */
    q36_cctv_metal_test_scratch((const float *const *)ok, 1,
                                UINT64_MAX / sizeof(float) + 1);
    /* quantity multiplication overflow */
    q36_cctv_metal_test_scratch((const float *const *)ok, 4, UINT64_MAX / 2);
    /* interval-end arithmetic overflow: an address near UINTPTR_MAX */
    const float *edge[1] = { (float *)(uintptr_t)(UINTPTR_MAX - 4u) };
    q36_cctv_metal_test_scratch((const float *const *)edge, 1, 64);
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 3, cn,
                 "three honest overflow failures");
    check_eq_u64(q36_cctv_metal_test_reclaims(), before, cn,
                 "no state modification");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "obligation untouched");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* D11: region counts beyond the bounded matching-state representation are
 * refused with explicit failure metadata — NEVER silently truncated
 * (obligation 10). And a region count beyond the OLD 16-region truncation
 * bound but within the bound is processed exactly (the discarded obligation
 * is the 18th region — the old silent truncation missed it). */
static int case_disposition_region_bound(void) {
    const char *cn = "disposition-region-bound";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    for (int i = 0; i < 18; i++)
        for (int j = 0; j < 4; j++) g_fx_b18[i][j] = 0.0f;
    /* publish into the 18th region: beyond the old truncation bound */
    publish_gemv_units(&g_fx_b18[17][0], 4);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "published");
    const float *all18[18];
    for (int i = 0; i < 18; i++) all18[i] = &g_fx_b18[i][0];
    q36_cctv_metal_test_scratch((const float *const *)all18, 18, 4);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "18th-region obligation discarded (no truncation)");
    check_eq_u64(q36_cctv_metal_test_reclaims(), 0, cn, "no reclaim");
    /* beyond the bound: explicit refusal, no silent truncation */
    publish_gemv_units(&g_fx_b18[17][0], 4);
    uint32_t fails_before = q36_cctv_metal_test_matching_failures();
    q36_cctv_metal_test_scratch((const float *const *)all18,
                                (int)Q36_CCTV_GPU_REGION_MAX + 1, 4);
    check_eq_u64(q36_cctv_metal_test_matching_failures(),
                 fails_before + 1, cn, "over-bound count refused honestly");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn,
                 "obligation untouched by the refused call");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* =====================================================================
 * E2.3c1-M2R2 — publication registration safety (residual closure).
 *
 * Focused fixtures exercising the ACTUAL q36_cctv_gpu_fold() production
 * helper through the accepted model-free integration environment: the
 * malformed-input negative controls of the independent review (null
 * destination array, null individual destination, quantity multiplication
 * overflow, unit-to-byte conversion overflow, address-end overflow, zero
 * or inconsistent publication geometry), the preserved valid publication
 * and exact settlement path, and the preserved authentic non-publication
 * / early-refusal validity (no publication-only requirements on refused
 * commands). Same evidence classification: SYNTHETIC CALLER/BACKEND
 * INTEGRATION — no Metal dispatch, no device, no model launch, no
 * inference execution. Malformed cases are NEVER classified as successful
 * observations: they must produce explicit failure metadata and no false
 * address association or settlement obligation.
 * ===================================================================== */

/* Fold one SUBMITTED+COMPLETED+PUBLISHED command with the given caller
 * geometry (the actual production fold helper). */
static void pubreg_fold_published(ColiIq2GpuTrace *t, ColiIq2Result *r,
                                  uint32_t kind, float *const *outs,
                                  int output_count, uint64_t slice_units) {
    manual_trace(t, kind, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                 COLI_IQ2_REFUSAL_UNKNOWN,
                 kind == C30E_E1_TRACE_KIND_MULTI ? (uint32_t)output_count : 1u,
                 (uint64_t)output_count * slice_units);
    manual_result(r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    q36_cctv_metal_test_fold(t, r, kind, outs, output_count, slice_units);
}

/* P1: null destination array (defect A negative control). Valid publication
 * facts with outputs=NULL must NOT crash: the independently established
 * backend command facts are preserved (folded), the caller-side association
 * failure is recorded explicitly, and NO false settlement obligation or
 * address association is created. */
static int case_pubreg_null_array(void) {
    const char *cn = "pubreg-null-array";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    pubreg_fold_published(&t, &r, C30E_E1_TRACE_KIND_GEMV, NULL, 1, FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn,
                 "backend facts preserved");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 0, cn,
                 "geometry valid: not a translation failure");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 1, cn,
                 "explicit association failure recorded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "no false obligation");
    check_eq_u64(q36_cctv_metal_test_pending_overflow(), 1, cn,
                 "honest registration failure");
    check(q36_cctv_metal_test_exclusions() & Q36_CCTV_GPU_EXCL_MATCHING, cn,
          "matching exclusion recorded");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_PUBLISHED), 1, cn,
                 "publication fact emitted");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_CONSUMED), 0, cn,
                 "no consumption fabricated");
    return g_failures;
}

/* P2: null individual destination (MULTI, one valid + one null): the
 * per-element validation rejects the association; no partial obligation is
 * registered. */
static int case_pubreg_null_destination(void) {
    const char *cn = "pubreg-null-destination";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    float *outs[2] = { g_fx_y[0], NULL };
    manual_trace(&t, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 2,
                 (uint64_t)2 * FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs, 2,
                             (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "backend facts preserved");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 1, cn,
                 "explicit association failure recorded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "no partial obligation registered");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* P3: quantity multiplication overflow (defect C negative control). The
 * independently reproduced case (MULTI dispatch=2, covered=2,
 * slice_units=2^63+1: the wrapped product equals covered and the baseline
 * accepts the inconsistent geometry) and a product-wrap case beyond the
 * slice-unit domain bound (8*(2^62-1) wraps to 2^64-8) must BOTH be
 * rejected as inconsistent caller geometry: translation failure, nothing
 * folded, no obligation. */
static int case_pubreg_quantity_overflow(void) {
    const char *cn = "pubreg-quantity-overflow";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    float *outs2[2] = { g_fx_y[0], g_fx_y[1] };
    float *outs8[8];
    int i;
    /* eight distinct noncontiguous destinations within the chunk buffer */
    for (i = 0; i < 8; i++) outs8[i] = &g_fx_ychunk[0][(size_t)i * FX_O];
    /* (a) the exact independently reproduced wrap case */
    manual_trace(&t, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 2, 2);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs2, 2,
                             (uint64_t)0x8000000000000000ULL + 1u);
    /* (b) product wrap beyond the slice-unit domain bound */
    manual_trace(&t, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 8,
                 (uint64_t)0xFFFFFFFFFFFFFFF8ULL);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs8, 8,
                             (uint64_t)0x3FFFFFFFFFFFFFFFULL);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "nothing folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 2, cn,
                 "two inconsistent geometries rejected");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "no false obligations");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 0, cn,
                 "translation failures, not association failures");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* P4: unit-to-byte conversion overflow (defect B negative control). GEMV
 * publication with covered_units and slice_units equal to 2^62: the byte
 * conversion wraps to zero and the baseline registers a zero-length pending
 * interval. The corrected fold rejects the unrepresentable publication
 * geometry: translation failure, nothing folded, no obligation. */
static int case_pubreg_conversion_overflow(void) {
    const char *cn = "pubreg-conversion-overflow";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    float *outs[1] = { g_fx_y[0] };
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1,
                 (uint64_t)0x4000000000000000ULL);   /* 2^62 */
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1,
                             (uint64_t)0x4000000000000000ULL);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "nothing folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 1, cn,
                 "unrepresentable publication geometry rejected");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "no zero-length obligation");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* P5: address-end overflow: a destination whose interval end exceeds the
 * uintptr_t domain must be rejected by validation before any registration
 * (no crash, no false association). */
static int case_pubreg_address_overflow(void) {
    const char *cn = "pubreg-address-overflow";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    const float *edge[1] = { (const float *)(uintptr_t)(UINTPTR_MAX - 4u) };
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV,
                             (float *const *)edge, 1, (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "backend facts preserved");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 1, cn,
                 "explicit association failure recorded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "no false obligation");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* P6: zero publication geometry: slice_units=0 was silently skipped by the
 * old product check (zero-length publication geometry accepted). It must be
 * rejected: translation failure, nothing folded, no obligation. */
static int case_pubreg_zero_geometry(void) {
    const char *cn = "pubreg-zero-geometry";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    ColiIq2GpuTrace t;
    ColiIq2Result r;
    float *outs[1] = { g_fx_y[0] };
    manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                 COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                  COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                  COLI_IQ2_REFUSAL_UNKNOWN);
    q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1, 0);
    check_eq_u64(q36_cctv_metal_test_folded(), 0, cn, "nothing folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 1, cn,
                 "zero publication geometry rejected");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "no obligation");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    return g_failures;
}

/* P7: valid publication and subsequent exact settlement (obligation 10):
 * valid GEMV and noncontiguous MULTI publications register and settle
 * exactly through the unchanged M0R3/M2R1 rules. */
static int case_pubreg_valid_settlement(void) {
    const char *cn = "pubreg-valid-settlement";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    /* valid GEMV publication -> exact consumption settlement */
    {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        float *outs[1] = { g_fx_y[0] };
        manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                     COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
        manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                      COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                      COLI_IQ2_REFUSAL_UNKNOWN);
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1,
                                 (uint64_t)FX_O);
    }
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "obligation live");
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "GEMV settled");
    /* valid MULTI publication with NONCONTiguous destinations -> exact
     * per-slice settlement */
    {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        float *outs[2] = { g_fx_y[0], g_fx_y[2] };   /* noncontiguous */
        manual_trace(&t, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_TERMINAL_COMPLETED,
                     COLI_IQ2_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 2,
                     (uint64_t)2 * FX_O);
        manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_COMPLETED,
                      COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                      COLI_IQ2_REFUSAL_UNKNOWN);
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, outs, 2,
                                 (uint64_t)FX_O);
    }
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "MULTI live");
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    q36_e1_v2_accept(g_fx_y[2], (uint64_t)FX_O);
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "MULTI settled");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 0, cn,
                 "no matching failures");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 0, cn,
                 "no translation failures");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_gpu_scope *sc = q36_cctv_metal_test_final_scope();
    check_eq_u64(sc ? sc->commands_settled : 0, 2, cn, "both settled");
    check_eq_u64(q36_cctv_metal_test_unresolved(), 0, cn, "none unresolved");
    return g_failures;
}

/* P8: authentic non-publication and early refusals with NO publication
 * destination available (obligation 8): refused commands and submitted
 * not-published commands must remain valid without any publication-only
 * requirement; outputs=NULL is never dereferenced on these paths. */
static int case_pubreg_refusal_no_destination(void) {
    const char *cn = "pubreg-refusal-no-destination";
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!drive_forward_open_moe(1, Q36_CCTV_PHASE_DECODE, 3)) return 1;
    /* (a) authentic early GEMV refusal (ADMISSION, dispatch=0), no
     * destination array */
    {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        early_refusal_trace(&t, C30E_E1_TRACE_KIND_GEMV,
                            (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
        manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                      COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                      (uint32_t)COLI_IQ2_REFUSAL_ADMISSION);
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, NULL, 1,
                                 (uint64_t)FX_O);
    }
    /* (b) authentic early MULTI refusal (ARGUMENT, dispatch=0), no
     * destination array */
    {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        early_refusal_trace(&t, C30E_E1_TRACE_KIND_MULTI,
                            (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
        manual_result(&r, COLI_IQ2_NOT_SUBMITTED, COLI_IQ2_TERMINAL_UNKNOWN,
                      COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_PUBLICATION_UNKNOWN,
                      (uint32_t)COLI_IQ2_REFUSAL_ARGUMENT);
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_MULTI, NULL, 2,
                                 (uint64_t)FX_O);
    }
    /* (c) submitted NOT-published (error terminal): valid, no obligation */
    {
        ColiIq2GpuTrace t;
        ColiIq2Result r;
        float *outs[1] = { g_fx_y[0] };
        manual_trace(&t, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_ERROR, COLI_IQ2_TERMINAL_ERROR,
                     COLI_IQ2_NOT_PUBLISHED,
                     COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
        manual_result(&r, COLI_IQ2_SUBMITTED, COLI_IQ2_TERMINAL_ERROR,
                      COLI_IQ2_TERMINAL_ERROR, COLI_IQ2_NOT_PUBLISHED,
                      COLI_IQ2_REFUSAL_UNKNOWN);
        q36_cctv_metal_test_fold(&t, &r, C30E_E1_TRACE_KIND_GEMV, outs, 1,
                                 (uint64_t)FX_O);
    }
    check_eq_u64(q36_cctv_metal_test_folded(), 3, cn,
                 "all three valid observations folded");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 0, cn,
                 "no translation failure");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 0, cn,
                 "no association failure");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn,
                 "no obligations from refused/unpublished");
    drive_forward_close_moe();
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    const c30e_cctv_evidence *ev = footage();
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_REFUSED), 2, cn,
                 "refused footage preserved");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_ERROR), 1, cn,
                 "error terminal preserved");
    return g_failures;
}

/* =====================================================================
 * E2.3c1-M4.2 integrated evidence qualification: one complete observed
 * request -> forward -> layer -> MoE window with a published+consumed
 * synthetic GEMV. Drives the actual production observation helpers and the
 * accepted typed adapter with the build-gated test-only synthetic backend,
 * collects the real recorder evidence through the approved collection path,
 * and qualifies it with the FROZEN offline validator on an immutable copy.
 *
 * EVIDENCE DISCIPLINE (assignment M4.2): the expectation plan below is
 * recorded from the driven sequence and the scripted synthetic facts --
 * never reconstructed from the emitted footage. GPU command records carry
 * adapter-assigned task identities that are not independently enumerable
 * before emission, so their expectation entries check sequence position
 * only (check_task_id=0); the command chains, containment, quantities and
 * disposition facts are additionally cross-checked in-process against
 * contract-backed expectations. Validator API success is treated strictly
 * separately from evidence qualification; unavailable dimensions remain
 * unqualified and are never fabricated.
 *
 * Additive: modifies no accepted scenario. Runs in its own process; no
 * Metal dispatch, device, model launch, service or inference execution.
 * ===================================================================== */
#define M4_PLAN_MAX 64
typedef struct {
    uint64_t task_id;
    uint8_t check_task_id; /* 0: adapter-assigned identity, position-only */
    uint8_t is_gpu;
} m4_plan_emit;
typedef struct {
    uint64_t task_id;
    uint64_t parent;
} m4_plan_parent;
static m4_plan_emit g_m4_emis[M4_PLAN_MAX];
static size_t g_m4_nemis;
static m4_plan_parent g_m4_parents[M4_PLAN_MAX];
static size_t g_m4_nparents;
static uint32_t g_m4_fwd0;
static void m4_record_emit(uint64_t task, int is_gpu) {
    if (g_m4_nemis >= M4_PLAN_MAX) {
        fprintf(stderr, "FAIL m4 plan overflow\n");
        exit(2);
    }
    g_m4_emis[g_m4_nemis++] = (m4_plan_emit){task, is_gpu ? 0 : 1,
                                              (uint8_t)is_gpu};
}
static void m4_record_parent(uint64_t task, uint64_t parent) {
    if (g_m4_nparents >= M4_PLAN_MAX) {
        fprintf(stderr, "FAIL m4 plan overflow\n");
        exit(2);
    }
    g_m4_parents[g_m4_nparents++] = (m4_plan_parent){task, parent};
}

static int case_m4_integrated_gemv(void) {
    const char *cn = "m4-integrated-gemv";
    g_m4_nemis = 0;
    g_m4_nparents = 0;
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!q36_cctv_metal_test_admitted())
        return (fail(cn, "GPU profile not admitted"), 1);
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    if (!check(id != NULL, cn, "identity")) return 1;
    /* The accepted lifecycle profile emits CREATED + BEGIN at admission. */
    m4_record_emit(id->task_id, 0); /* TASK CREATED */
    m4_record_emit(id->task_id, 0); /* TASK BEGIN */
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    uint64_t fwd_task = q36_cctv_test_fwd_task();
    uint64_t layer_task = q36_cctv_test_layer_task();
    uint64_t moe_task = q36_cctv_test_moe_task();
    /* Containment plan: forward->request, layer->forward, moe->layer. */
    m4_record_parent(fwd_task, id->task_id);
    m4_record_parent(layer_task, fwd_task);
    m4_record_parent(moe_task, layer_task);
    m4_record_emit(fwd_task, 0);   /* TASK BEGIN */
    m4_record_emit(layer_task, 0); /* TASK BEGIN */
    m4_record_emit(moe_task, 0);   /* TASK BEGIN */
    /* Scripted synthetic facts: SUBMITTED + COMPLETED + PUBLISHED GEMV.
     * The accepted translation emits ENCODE, COMMIT, COMPLETED, PUBLISHED
     * (encoded is established from the submitted backend path). */
    stub_script_gemv_published(FX_O);
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    if (!check(done == 1, cn, "wrapper must return the backend result"))
        return 1;
    m4_record_emit(0, 1); /* GPU ENCODE    (position 5) */
    m4_record_emit(0, 1); /* GPU COMMIT    (position 6) */
    m4_record_emit(0, 1); /* GPU COMPLETED (position 7) */
    m4_record_emit(0, 1); /* GPU PUBLISHED (position 8) */
    /* The actual caller read boundary consumes the published output. */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    m4_record_emit(0, 1); /* GPU CONSUMED (position 9) */
    drive_forward_close_moe();
    m4_record_emit(moe_task, 0);   /* TASK END */
    m4_record_emit(moe_task, 0);   /* TASK COMPLETED */
    m4_record_emit(layer_task, 0); /* TASK END */
    m4_record_emit(layer_task, 0); /* TASK COMPLETED */
    m4_record_emit(fwd_task, 0);   /* TASK END */
    m4_record_emit(fwd_task, 0);   /* TASK COMPLETED */
    /* Forward identity for independently scoped containment expectations. */
    if (c30e_cctv_capture_get_forward_identity(
            q36_cctv_test_retained_context(), 0, &g_m4_fwd0)
        != C30E_CCTV_CAPTURE_OK)
        return (fail(cn, "forward identity not readable"), 1);
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    m4_record_emit(id->task_id, 0); /* TASK COMPLETED (request terminal) */
    const c30e_cctv_evidence *ev = footage();
    if (!check(ev != NULL, cn, "evidence")) return 1;
    /* The independent plan enumerates every emission the driven sequence
     * establishes: 12 TASK records + 5 GPU records. */
    if (!check_eq_u64(g_m4_nemis, 17, cn, "independent plan size"))
        return 1;
    if (!check_eq_u64(ev->event_count, g_m4_nemis, cn,
                      "footage size equals independent plan size"))
        return 1;

    fprintf(stderr, "[m4] caller folded=%u fold_refusals=%u pending_live=%u "
            "unresolved=%u matching_failures=%u translation_failures=%u "
            "settlement_refusals=%u\n",
            (unsigned)q36_cctv_metal_test_folded(),
            (unsigned)q36_cctv_metal_test_fold_refusals(),
            (unsigned)q36_cctv_metal_test_pending_live(),
            (unsigned)q36_cctv_metal_test_unresolved(),
            (unsigned)q36_cctv_metal_test_matching_failures(),
            (unsigned)q36_cctv_metal_test_translation_failures(),
            (unsigned)q36_cctv_metal_test_settlement_refusals());
    const c30e_cctv_gpu_scope *gs = q36_cctv_metal_test_final_scope();
    if (!gs) {
        fprintf(stderr, "[m4] gpu_scope NULL\n");
    } else {
        fprintf(stderr,
            "[m4] gpu_scope adm=%u obsfail=%u cap=%u dev=%u queue=%u "
            "fwd_adm=%u admcl0=%u admcl1=%u clo0=%u clo1=%u cadm0=%u cadm1=%u "
            "gput_ev=%u settled=%u clspub=%u unres=%u mixed=%u incompl=%u "
            "settle_ref=%u adm_ref=%u timing_part=%u injected=%u\n",
            (unsigned)gs->admitted, (unsigned)gs->observation_failure,
            (unsigned)gs->cap_per_forward, (unsigned)gs->device_id,
            (unsigned)gs->queue_id, (unsigned)gs->forwards_admitted,
            (unsigned)gs->admission_closed[0],
            (unsigned)gs->admission_closed[1],
            (unsigned)gs->closure[0], (unsigned)gs->closure[1],
            (unsigned)gs->commands_admitted[0],
            (unsigned)gs->commands_admitted[1],
            (unsigned)gs->gpu_events_emitted, (unsigned)gs->commands_settled,
            (unsigned)gs->commands_closed_unpublished,
            (unsigned)gs->commands_unresolved, (unsigned)gs->commands_mixed,
            (unsigned)gs->commands_incomplete,
            (unsigned)gs->settlement_refusals,
            (unsigned)gs->admission_refusals,
            (unsigned)gs->timing_partial, (unsigned)gs->commands_injected);
    }
    fprintf(stderr,
        "[m4] ev.scope disp=%u opened=%u closed=%u loss=%u obsfail=%u "
        "timing_unavail=%u decl_fwd_limit=%u sel_fwd_count=%u\n",
        (unsigned)ev->scope.disposition, (unsigned)ev->scope.scope_opened,
        (unsigned)ev->scope.scope_closed, (unsigned)ev->scope.unexpected_loss,
        (unsigned)ev->scope.observation_failure,
        (unsigned)ev->scope.timing_unavailable,
        (unsigned)ev->scope.declared_forward_limit,
        (unsigned)ev->scope.selected_forward_count);
    fprintf(stderr,
        "[m4] ev quality=%u final_snap=%u abandoned=%u emission_loss=%u "
        "coll_fail=%u sink_overflow=%u discarded=%u cleanup_failed=%u "
        "drained=%llu attempts=%llu refusals=%llu collect_calls=%u\n",
        (unsigned)ev->quality_status, (unsigned)ev->final_snapshot_available,
        (unsigned)ev->abandoned, (unsigned)ev->emission_loss,
        (unsigned)ev->collection_failure, (unsigned)ev->sink_overflow,
        (unsigned)ev->discarded_events, (unsigned)ev->cleanup_failed,
        (unsigned long long)ev->events_drained,
        (unsigned long long)ev->emission_attempts,
        (unsigned long long)ev->emission_refusals,
        (unsigned)ev->collect_calls);

    fprintf(stderr, "[m4] event_count=%zu\n", ev->event_count);
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        fprintf(stderr,
            "[m4] ev[%zu] fam=%u sz=%u seq=%u task=%llu parent=%llu "
            "fwd=%u layer=%u phase=%u grade=%u clockdom=%u valid=%u\n",
            i, (unsigned)e->hdr.event_family, (unsigned)e->hdr.event_size,
            (unsigned)e->hdr.producer_sequence,
            (unsigned long long)e->hdr.task_id,
            (unsigned long long)e->hdr.parent_task_id,
            (unsigned)e->hdr.forward_id, (unsigned)e->hdr.layer,
            (unsigned)e->hdr.phase, (unsigned)e->hdr.observation_grade,
            (unsigned)e->hdr.clock_domain, (unsigned)e->hdr.validity_flags);
        if (e->hdr.event_family == C30E_EV_GPU)
            fprintf(stderr,
                "[m4]      gpu_state=%u cmd=%llu dev=%llu q=%llu enc=%llu "
                "disp=%llu label=%s covered=%llu enc_ns=%llu com_ns=%llu "
                "done_ns=%llu con_ns=%llu start_ns=%llu end_ns=%llu "
                "time_valid=%u clock_err=%llu refusal=%u\n",
                (unsigned)e->gpu.gpu_state,
                (unsigned long long)e->gpu.command_id,
                (unsigned long long)e->gpu.device_id,
                (unsigned long long)e->gpu.queue_id,
                (unsigned long long)e->gpu.encoder_id,
                (unsigned long long)e->gpu.dispatch_id,
                e->gpu.pipeline_label,
                (unsigned long long)e->gpu.covered_units,
                (unsigned long long)e->gpu.host_encode_ns,
                (unsigned long long)e->gpu.host_commit_ns,
                (unsigned long long)e->gpu.host_completed_ns,
                (unsigned long long)e->gpu.host_consumed_ns,
                (unsigned long long)e->gpu.gpu_start_ns,
                (unsigned long long)e->gpu.gpu_end_ns,
                (unsigned)e->gpu.gpu_time_valid,
                (unsigned long long)e->gpu.clock_error_ns,
                (unsigned)e->gpu.refusal_reason);
        else if (e->hdr.event_family == C30E_EV_TASK)
            fprintf(stderr, "[m4]      task_state=%u\n",
                    (unsigned)e->task.task_state);
    }

    static c30e_v_event_view views[1024];
    size_t nv = ev->event_count < 1024 ? ev->event_count : 1024;
    for (size_t i = 0; i < nv; i++) {
        views[i].bytes = ev->events[i].raw;
        views[i].length = sizeof(ev->events[i]);
    }
    /* Independently specified expectations: the recorded emission plan
     * (producer-sequence order; GPU command records position-only because
     * their task identities are adapter-assigned) and the recorded
     * containment plan. Never reconstructed from footage. */
    static c30e_v_expected_event expected[M4_PLAN_MAX];
    for (size_t i = 0; i < g_m4_nemis; i++) {
        expected[i].producer_id = 0;
        expected[i].producer_sequence = (uint32_t)i;
        expected[i].task_id = g_m4_emis[i].task_id;
        expected[i].check_task_id = g_m4_emis[i].check_task_id;
    }
    static c30e_v_expected_parent expected_parents[M4_PLAN_MAX];
    for (size_t t = 0; t < g_m4_nparents; t++) {
        expected_parents[t].task_id = g_m4_parents[t].task_id;
        expected_parents[t].parent_task_id = g_m4_parents[t].parent;
        expected_parents[t].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
        expected_parents[t].scope_set = 1;
        memcpy(expected_parents[t].request_id, id->request_id,
               sizeof(expected_parents[t].request_id));
        expected_parents[t].forward_id = g_m4_fwd0;
    }

    static c30e_v_finding findings[2048];
    c30e_v_profile profile;
    c30e_v_provenance prov;
    c30e_v_input input;
    c30e_v_report report;
    memset(&profile, 0, sizeof profile);
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = ev->manifest.schema_version;
    memcpy(profile.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    profile.supported_family_mask =
        (1u << (C30E_EV_TASK - 1)) | (1u << (C30E_EV_GPU - 1));
    profile.required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_expectations = 1;
    profile.require_snapshot = 1;
    profile.expectations_complete = 1;
    profile.task_existence_family_mask = 1u;
    profile.task_required_lifecycle_mask =
        (1u << (C30E_TASK_BEGIN - C30E_TASK_CREATED)) |
        (1u << (C30E_TASK_COMPLETED - C30E_TASK_CREATED));
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    profile.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    profile.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
    profile.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    profile.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    profile.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
                            C30E_V_GPU_RULE_PUBLISHED_CONSUMED |
                            C30E_V_GPU_RULE_TERMINAL_EXCL |
                            C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    profile.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;
    memset(&prov, 0, sizeof prov);
    prov.version = C30E_V_PROVENANCE_VERSION;
    memcpy(prov.source_id, ev->capture_id, C30E_CCTV_RUN_ID_BYTES);
    memcpy(prov.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    prov.expectations_independent = 1;
    prov.order_guaranteed = 1;
    prov.no_wrap_certified = 1;
    prov.aggregate_count_trusted = 1;
    prov.task_existence_independent = 1;
    prov.relationship_expectations_independent = 1;
    prov.clock_scope_comparable = 1;
    prov.gpu_timing_origin_qualified = 1;
    prov.accounting_counters_trusted = 1;
    prov.accounting_scope_established = 1;
    prov.accounting_capture_coherent = 1;
    prov.accounting_no_counter_wrap = 1;
    prov.footage_scope_qualified = 1;
    memset(&input, 0, sizeof input);
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &ev->manifest;
    input.manifest_length = sizeof(ev->manifest);
    input.events = views;
    input.event_count = nv;
    input.stats = &ev->final_stats;
    input.stats_length = sizeof(ev->final_stats);
    input.stats_run_id = ev->manifest.run_id;
    input.stats_run_id_length = C30E_CCTV_RUN_ID_BYTES;
    input.expected = expected;
    input.expected_count = g_m4_nemis;
    input.expected_parents = expected_parents;
    input.expected_parent_count = g_m4_nparents;
    input.profile = &profile;
    input.profile_length = sizeof(profile);
    input.provenance = &prov;
    input.provenance_length = sizeof(prov);
    memset(&report, 0, sizeof report);
    report.findings = findings;
    report.findings_capacity = 2048;
    c30e_v_status st = c30e_v_validate(&input, &report);
    fprintf(stderr, "[m4] VALIDATOR api=%s(%d) class=%s(%d)\n",
            c30e_v_status_name(st), (int)st,
            c30e_v_classification_name(report.classification),
            (int)report.classification);
    fprintf(stderr,
        "[m4] dims_eval=%u dims_intr=%u unqual=%u impl_valid=%u "
        "completeness=%u indep_corr=%u findings=%zu cap=%zu trunc=%u\n",
        (unsigned)report.dimensions_evaluated,
        (unsigned)report.dimensions_interrupted,
        (unsigned)report.unqualified_dimensions,
        (unsigned)report.implemented_dimensions_valid,
        (unsigned)report.completeness_established,
        (unsigned)report.independent_corroboration, report.findings_written,
        report.findings_capacity, (unsigned)report.findings_truncated);
    for (size_t i = 0; i < report.findings_written && i < 80; i++)
        fprintf(stderr,
            "[m4] find[%zu] %s sev=%u basis=%u idx=%zu task=%llu "
            "detail=%llu\n",
            i, c30e_v_finding_kind_name(findings[i].kind),
            (unsigned)findings[i].severity, (unsigned)findings[i].basis,
            findings[i].event_index, (unsigned long long)findings[i].task_id,
            (unsigned long long)findings[i].detail);
    for (int q = 0; q < 5; q++)
        fprintf(stderr,
            "[m4] acct[%d] obs=%llu calc=%llu disc=%llu result=%u "
            "excess=%u\n",
            q, (unsigned long long)report.accounting[q].observed_total,
            (unsigned long long)report.accounting[q].calculated_total,
            (unsigned long long)report.accounting[q].discrepancy,
            (unsigned)report.accounting[q].result,
            (unsigned)report.accounting[q].observed_exceeds_calculated);

    /* ---- independent in-process cross-checks (contract-backed) ---- */
    uint64_t cid = first_gpu_command_id(ev);
    check(cid != 0, cn, "gpu command recorded");
    static const uint8_t chain[] = { C30E_GPU_ENCODE, C30E_GPU_COMMIT,
                                     C30E_GPU_COMPLETED, C30E_GPU_PUBLISHED,
                                     C30E_GPU_CONSUMED };
    check_chain(ev, cid, chain, sizeof chain / sizeof chain[0], cn,
                "integrated chain ENCODE->COMMIT->COMPLETED->PUBLISHED"
                "->CONSUMED");
    check_eq_u64(gpu_events(ev, cid, 0), 5, cn,
                 "maximum five records for the admitted command");
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        check_eq_u64(e->hdr.producer_id, 0, cn, "single recorder producer");
        check(!memcmp(e->hdr.run_id, ev->manifest.run_id,
                      C30E_CCTV_RUN_ID_BYTES),
              cn, "run binding");
        check_eq_u64(e->hdr.clock_domain, C30E_CLOCK_HOST_MONOTONIC, cn,
                     "host-monotonic clock domain");
        check_eq_u64(e->hdr.validity_flags, 1, cn, "validity baseline");
        check_eq_u64(e->hdr.observation_grade, C30E_GRADE_DIRECT, cn,
                     "direct observation grade");
        if (e->hdr.event_family == C30E_EV_TASK) {
            check(e->hdr.event_size == (uint32_t)sizeof(c30e_cctv_task_event),
                  cn, "task record size");
        } else if (e->hdr.event_family == C30E_EV_GPU) {
            check(e->hdr.event_size == (uint32_t)sizeof(c30e_cctv_gpu_event),
                  cn, "gpu record size");
            check(!strcmp(e->gpu.pipeline_label, "iq2_xxs_gemv"), cn,
                  "allowlisted pipeline label");
            check(e->gpu.hdr.parent_task_id == moe_task, cn,
                  "gpu command contained by the MoE envelope");
            check(!e->gpu.gpu_time_valid && e->gpu.gpu_start_ns == 0 &&
                      e->gpu.gpu_end_ns == 0 && e->gpu.clock_error_ns == 0,
                  cn, "device interval unavailable, never asserted");
            check_eq_u64(e->gpu.encoder_id, e->gpu.command_id, cn,
                         "command-level encoder identity");
            check_eq_u64(e->gpu.dispatch_id, 1, cn,
                         "command-level dispatch multiplicity");
        } else {
            return (fail(cn, "unexpected event family"), 1);
        }
    }
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "folded");
    check_eq_u64(q36_cctv_metal_test_fold_refusals(), 0, cn, "fold refusals");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "pending settled");
    check_eq_u64(q36_cctv_metal_test_unresolved(), 0, cn, "unresolved");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 0, cn,
                 "matching failures");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 0, cn,
                 "translation failures");
    check_eq_u64(q36_cctv_metal_test_settlement_refusals(), 0, cn,
                 "settlement refusals");
    check(gs != NULL && gs->admitted, cn, "gpu scope admitted");
    check_eq_u64(gs ? gs->commands_settled : 0, 1, cn, "commands_settled");
    check_eq_u64(gs ? gs->commands_unresolved : 0, 0, cn, "scope unresolved");
    check_eq_u64(gs ? gs->commands_mixed : 0, 0, cn, "scope mixed");
    check_eq_u64(gs ? gs->commands_incomplete : 0, 0, cn, "scope incomplete");
    check_eq_u64(gs ? gs->gpu_events_emitted : 0, 5, cn,
                 "gpu records emitted");
    check_eq_u64(gs ? gs->forwards_admitted : 0, 1, cn, "forwards admitted");
    check_eq_u64(gs ? gs->closure[0] : 255, C30E_GPU_CLOSURE_COMPLETE, cn,
                 "closure complete");
    check_eq_u64(gs ? gs->device_id : 0, Q36_CCTV_GPU_DEVICE_ID, cn,
                 "logical device identity");
    check_eq_u64(gs ? gs->queue_id : 0, Q36_CCTV_GPU_QUEUE_ID, cn,
                 "logical queue identity");
    check(ev->scope.disposition == C30E_CAPTURE_SCOPE_CLOSED, cn,
          "capture scope closed");
    check_eq_u64(ev->scope.scope_opened, 1, cn, "scope opened");
    check_eq_u64(ev->scope.scope_closed, 1, cn, "scope closed");
    check(!ev->scope.unexpected_loss, cn, "no unexpected loss");
    check(!ev->scope.observation_failure, cn, "no observation failure");
    check_eq_u64(ev->scope.declared_forward_limit, 2, cn,
                 "declared forward limit");
    check_eq_u64(ev->scope.selected_forward_count, 1, cn,
                 "selected forward count");
    check(ev->quality_status == C30E_CCTV_CAPTURE_OK, cn, "recorder quality");
    check(ev->final_snapshot_available, cn, "final snapshot available");
    check(!ev->abandoned && !ev->emission_loss && !ev->collection_failure &&
              !ev->sink_overflow && !ev->discarded_events &&
              !ev->cleanup_failed,
          cn, "clean recorder facts");
    check_eq_u64(ev->events_drained, 17, cn, "events drained");
    check_eq_u64(ev->emission_refusals, 0, cn, "emission refusals");

    /* ---- frozen-validator qualification (separate from API success) ---- */
    if (st != C30E_V_OK)
        return (fail(cn, "validator api status"), 1);
    if (report.classification != C30E_V_COMPLETE_FOR_PROFILE) {
        for (size_t i = 0; i < report.findings_written && i < 12; i++)
            fprintf(stderr, "FAIL %s: finding %s sev=%u\n", cn,
                    c30e_v_finding_kind_name(findings[i].kind),
                    findings[i].severity);
        return (fail(cn, "classification not COMPLETE_FOR_PROFILE"), 1);
    }
    if (!report.completeness_established)
        return (fail(cn, "completeness not established"), 1);
    if (!report.implemented_dimensions_valid)
        return (fail(cn, "implemented dimensions not valid"), 1);
    if (report.unqualified_dimensions != 0)
        return (fail(cn, "unqualified dimensions remain"), 1);
    for (size_t i = 0; i < report.findings_written; i++)
        if (findings[i].severity == C30E_V_SEV_ERROR)
            return (fail(cn, "decisive ERROR finding"), 1);
    return g_failures;
}

/* =====================================================================
 * E2.3c1-M4.7 independent negative controls: controlled mutations of
 * DISPOSABLE IN-PROCESS COPIES of the captured evidence. The committed
 * source tree and the recorder-owned evidence are never mutated. Each
 * mutation must be detected by the FROZEN offline validator with its
 * intended finding; the baseline unmutated copy must still qualify
 * COMPLETE_FOR_PROFILE (control on the control). Validator API success is
 * never treated as qualification. Mutations outside validator authority
 * are mapped to the in-process expectation mechanism in the M4 inventory
 * (handover §51). req_kind == C30E_V_FK_NONE skips the intended-kind
 * assertion (grounding iterations only; the committed version always
 * names the intended finding).
 * ===================================================================== */
#define M4_NEG_MAX 64
static c30e_cctv_event g_m4_neg[M4_NEG_MAX];

static int m4_neg_check(const char *cn, const char *what,
                        const c30e_cctv_evidence *ev,
                        const c30e_cctv_capture_identity *id,
                        const c30e_cctv_event *events, size_t count,
                        const c30e_cctv_stats *stats, int expect_complete,
                        uint32_t req_kind, const char *req_name)
{
    static c30e_v_event_view views[M4_NEG_MAX];
    for (size_t i = 0; i < count && i < M4_NEG_MAX; i++) {
        views[i].bytes = events[i].raw;
        views[i].length = sizeof(events[i]);
    }
    static c30e_v_expected_event expected[M4_PLAN_MAX];
    for (size_t i = 0; i < g_m4_nemis; i++) {
        expected[i].producer_id = 0;
        expected[i].producer_sequence = (uint32_t)i;
        expected[i].task_id = g_m4_emis[i].task_id;
        expected[i].check_task_id = g_m4_emis[i].check_task_id;
    }
    static c30e_v_expected_parent parents[M4_PLAN_MAX];
    for (size_t t = 0; t < g_m4_nparents; t++) {
        parents[t].task_id = g_m4_parents[t].task_id;
        parents[t].parent_task_id = g_m4_parents[t].parent;
        parents[t].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
        parents[t].scope_set = 1;
        memcpy(parents[t].request_id, id->request_id,
               sizeof(parents[t].request_id));
        parents[t].forward_id = g_m4_fwd0;
    }
    c30e_v_profile profile;
    c30e_v_provenance prov;
    c30e_v_input input;
    c30e_v_report report;
    static c30e_v_finding findings[2048];
    memset(&profile, 0, sizeof profile);
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = ev->manifest.schema_version;
    memcpy(profile.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    profile.supported_family_mask =
        (1u << (C30E_EV_TASK - 1)) | (1u << (C30E_EV_GPU - 1));
    profile.required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_expectations = 1;
    profile.require_snapshot = 1;
    profile.expectations_complete = 1;
    profile.task_existence_family_mask = 1u;
    profile.task_required_lifecycle_mask =
        (1u << (C30E_TASK_BEGIN - C30E_TASK_CREATED)) |
        (1u << (C30E_TASK_COMPLETED - C30E_TASK_CREATED));
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    profile.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    profile.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
    profile.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    profile.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    profile.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
                            C30E_V_GPU_RULE_PUBLISHED_CONSUMED |
                            C30E_V_GPU_RULE_TERMINAL_EXCL |
                            C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    profile.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;
    memset(&prov, 0, sizeof prov);
    prov.version = C30E_V_PROVENANCE_VERSION;
    memcpy(prov.source_id, ev->capture_id, C30E_CCTV_RUN_ID_BYTES);
    memcpy(prov.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    prov.expectations_independent = 1;
    prov.order_guaranteed = 1;
    prov.no_wrap_certified = 1;
    prov.aggregate_count_trusted = 1;
    prov.task_existence_independent = 1;
    prov.relationship_expectations_independent = 1;
    prov.clock_scope_comparable = 1;
    prov.gpu_timing_origin_qualified = 1;
    prov.accounting_counters_trusted = 1;
    prov.accounting_scope_established = 1;
    prov.accounting_capture_coherent = 1;
    prov.accounting_no_counter_wrap = 1;
    prov.footage_scope_qualified = 1;
    memset(&input, 0, sizeof input);
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &ev->manifest;
    input.manifest_length = sizeof(ev->manifest);
    input.events = views;
    input.event_count = count;
    input.stats = stats;
    input.stats_length = sizeof(*stats);
    input.stats_run_id = ev->manifest.run_id;
    input.stats_run_id_length = C30E_CCTV_RUN_ID_BYTES;
    input.expected = expected;
    input.expected_count = g_m4_nemis;
    input.expected_parents = parents;
    input.expected_parent_count = g_m4_nparents;
    input.profile = &profile;
    input.profile_length = sizeof(profile);
    input.provenance = &prov;
    input.provenance_length = sizeof(prov);
    memset(&report, 0, sizeof report);
    report.findings = findings;
    report.findings_capacity = 2048;
    c30e_v_status st = c30e_v_validate(&input, &report);
    if (!check(st == C30E_V_OK, cn, what)) return 1;
    fprintf(stderr, "[m4-neg] %s class=%s findings=%zu\n", what,
            c30e_v_classification_name(report.classification),
            report.findings_written);
    size_t non_info = 0;
    for (size_t i = 0; i < report.findings_written && i < 40; i++) {
        fprintf(stderr, "[m4-neg]   %s sev=%u idx=%zu detail=%llu\n",
                c30e_v_finding_kind_name(findings[i].kind),
                (unsigned)findings[i].severity, findings[i].event_index,
                (unsigned long long)findings[i].detail);
        if (findings[i].severity != C30E_V_SEV_INFO) non_info++;
    }
    if (expect_complete) {
        /* Control on the control: the unmutated copy must qualify. */
        if (report.classification != C30E_V_COMPLETE_FOR_PROFILE ||
            !report.completeness_established ||
            !report.implemented_dimensions_valid) {
            fail(cn, what);
            return 1;
        }
        return 0;
    }
    if (report.classification == C30E_V_COMPLETE_FOR_PROFILE) {
        fprintf(stderr, "  NOT-DETECTED: mutation still qualified complete\n");
        fail(cn, what);
        return 1;
    }
    if (non_info == 0) {
        fprintf(stderr,
                "  NOT-DETECTED: no decisive or dimension-dirty finding\n");
        fail(cn, what);
        return 1;
    }
    if (req_kind != C30E_V_FK_NONE) {
        int found = 0;
        for (size_t i = 0; i < report.findings_written; i++)
            if (findings[i].kind == req_kind) { found = 1; break; }
        if (!found) {
            fprintf(stderr, "  WRONG-DETECTION: required finding %s absent\n",
                    req_name);
            fail(cn, what);
            return 1;
        }
    }
    return 0;
}

/* In-process contract-backed audit for mutated copies (M4.7 mechanism
 * mapping): detects fabricated device-availability claims and settlement-
 * identity violations ("publication alone is never consumption" under one
 * command identity). Returns 1 and sets *reason on rejection; 0 when
 * clean. The committed source tree and recorder-owned evidence are never
 * mutated; audits run over disposable copies only. */
static int m4_neg_audit(const c30e_cctv_event *events, size_t count,
                        const char **reason)
{
    for (size_t i = 0; i < count; i++) {
        const c30e_cctv_event *e = &events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        if (e->gpu.gpu_time_valid &&
            (e->gpu.gpu_start_ns == 0 || e->gpu.gpu_end_ns == 0)) {
            *reason = "fabricated device-interval availability claim";
            return 1;
        }
    }
    for (size_t i = 0; i < count; i++) {
        const c30e_cctv_event *e = &events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        if (e->gpu.gpu_state != C30E_GPU_CONSUMED) continue;
        int published = 0;
        for (size_t j = 0; j < count; j++) {
            const c30e_cctv_event *f = &events[j];
            if (f->hdr.event_family == C30E_EV_GPU &&
                f->gpu.command_id == e->gpu.command_id &&
                f->gpu.gpu_state == C30E_GPU_PUBLISHED) {
                published = 1;
                break;
            }
        }
        if (!published) {
            *reason = "consumption without publication under the same "
                      "command identity";
            return 1;
        }
    }
    return 0;
}

static int case_m4_negative_mutations(void) {
    const char *cn = "m4-negative-mutations";
    g_m4_nemis = 0;
    g_m4_nparents = 0;
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!q36_cctv_metal_test_admitted())
        return (fail(cn, "GPU profile not admitted"), 1);
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    if (!check(id != NULL, cn, "identity")) return 1;
    /* Same driven chain and independent plan as the integrated
     * qualification scenario. Base layout: 0-1 request CREATED/BEGIN;
     * 2 forward BEGIN; 3 layer BEGIN; 4 moe BEGIN; 5-9 GPU ENCODE/COMMIT/
     * COMPLETED/PUBLISHED/CONSUMED; 10-11 moe END/COMPLETED; 12-13 layer
     * END/COMPLETED; 14-15 forward END/COMPLETED; 16 request COMPLETED. */
    m4_record_emit(id->task_id, 0);
    m4_record_emit(id->task_id, 0);
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    uint64_t fwd_task = q36_cctv_test_fwd_task();
    uint64_t layer_task = q36_cctv_test_layer_task();
    uint64_t moe_task = q36_cctv_test_moe_task();
    m4_record_parent(fwd_task, id->task_id);
    m4_record_parent(layer_task, fwd_task);
    m4_record_parent(moe_task, layer_task);
    m4_record_emit(fwd_task, 0);
    m4_record_emit(layer_task, 0);
    m4_record_emit(moe_task, 0);
    stub_script_gemv_published(FX_O);
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    if (!check(done == 1, cn, "wrapper must return the backend result"))
        return 1;
    m4_record_emit(0, 1);
    m4_record_emit(0, 1);
    m4_record_emit(0, 1);
    m4_record_emit(0, 1);
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)FX_O);
    m4_record_emit(0, 1);
    drive_forward_close_moe();
    m4_record_emit(moe_task, 0);
    m4_record_emit(moe_task, 0);
    m4_record_emit(layer_task, 0);
    m4_record_emit(layer_task, 0);
    m4_record_emit(fwd_task, 0);
    m4_record_emit(fwd_task, 0);
    if (c30e_cctv_capture_get_forward_identity(
            q36_cctv_test_retained_context(), 0, &g_m4_fwd0)
        != C30E_CCTV_CAPTURE_OK)
        return (fail(cn, "forward identity not readable"), 1);
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    m4_record_emit(id->task_id, 0);
    const c30e_cctv_evidence *ev = footage();
    if (!check(ev != NULL, cn, "evidence")) return 1;
    if (!check_eq_u64(ev->event_count, 17, cn, "base footage size"))
        return 1;
    if (!check_eq_u64(g_m4_nemis, 17, cn, "independent plan size"))
        return 1;
    size_t n0 = ev->event_count;

    /* Control on the control: the unmutated disposable copy qualifies. */
    memcpy(g_m4_neg, ev->events, n0 * sizeof(g_m4_neg[0]));
    if (m4_neg_check(cn, "neg-baseline-unmutated", ev, id, g_m4_neg, n0,
                     &ev->final_stats, 1, C30E_V_FK_NONE, "") != 0)
        return 1;
    /* Control on the control (in-process audit): the unmutated copy is
     * clean under the contract-backed settlement/availability audit. */
    {
        const char *reason = NULL;
        if (!check(m4_neg_audit(g_m4_neg, n0, &reason) == 0, cn,
                   "neg-baseline-audit-clean"))
            return 1;
        fprintf(stderr, "[m4-neg] neg-baseline-unmutated audit-clean\n");
    }

    /* M0: missing required event fact — drop the GPU PUBLISHED record.
     * Intended detection: EXPECTED_MISSING against the independent plan
     * (observed: plus SEQUENCE_GAP and RECONCILIATION_CONTRADICTION). */
    {
        size_t n = n0;
        memcpy(g_m4_neg, ev->events, n * sizeof(g_m4_neg[0]));
        memmove(&g_m4_neg[8], &g_m4_neg[9], (n - 9) * sizeof(g_m4_neg[0]));
        n--;
        if (m4_neg_check(cn, "neg-m0-drop-published", ev, id, g_m4_neg, n,
                         &ev->final_stats, 0, C30E_V_FK_EXPECTED_MISSING,
                         "EXPECTED_MISSING") != 0)
            return 1;
    }
    /* M1: duplicate identity — duplicate the GPU COMMIT record (same
     * producer identity and payload). Mechanism: frozen validator.
     * Intended detection: DUPLICATE_KEY (decisive ERROR). */
    {
        size_t n = n0;
        memcpy(g_m4_neg, ev->events, n * sizeof(g_m4_neg[0]));
        memmove(&g_m4_neg[8], &g_m4_neg[7],
                (n - 7) * sizeof(g_m4_neg[0]));
        g_m4_neg[7] = g_m4_neg[6];
        n++;
        if (m4_neg_check(cn, "neg-m1-duplicate-commit", ev, id, g_m4_neg, n,
                         &ev->final_stats, 0, C30E_V_FK_DUPLICATE_KEY,
                         "DUPLICATE_KEY") != 0)
            return 1;
    }
    /* M2: invalid ownership/containment — reparent the layer record to a
     * nonexistent task. Mechanism: frozen validator. Intended detection:
     * PARENT_MISSING (observed alongside PARENT_CONFLICT and
     * EXPECTED_RELATIONSHIP_MISSING). */
    {
        size_t n = n0;
        memcpy(g_m4_neg, ev->events, n * sizeof(g_m4_neg[0]));
        g_m4_neg[3].hdr.parent_task_id = 999;
        if (m4_neg_check(cn, "neg-m2-bad-parent", ev, id, g_m4_neg, n,
                         &ev->final_stats, 0, C30E_V_FK_PARENT_MISSING,
                         "PARENT_MISSING") != 0)
            return 1;
    }
    /* M3: invalid availability assertion — claim a valid device interval
     * while every device timing field stays unavailable (zero). The
     * frozen validator's honest OPTIONAL timing scoping (the fixture
     * supplies no timing_availability declarations and fabricates none)
     * does not re-derive payload availability consistency (observed:
     * classification unchanged at COMPLETE_FOR_PROFILE). Mechanism:
     * independent in-process contract-backed audit rejects the
     * fabricated claim (M4.7 mechanism mapping). */
    {
        size_t n = n0;
        memcpy(g_m4_neg, ev->events, n * sizeof(g_m4_neg[0]));
        g_m4_neg[5].gpu.gpu_time_valid = 1;
        const char *reason = NULL;
        if (!check(m4_neg_audit(g_m4_neg, n, &reason) == 1, cn,
                   "neg-m3-fake-device-timing"))
            return 1;
        fprintf(stderr,
                "[m4-neg] neg-m3-fake-device-timing audit-rejected: %s\n",
                reason);
    }
    /* M4: invalid lifecycle progression — replace the MoE COMPLETED
     * terminal with CANCELLED (required terminal absent). Mechanism:
     * frozen validator. Intended detection: required lifecycle terminal
     * coverage missing. */
    {
        size_t n = n0;
        memcpy(g_m4_neg, ev->events, n * sizeof(g_m4_neg[0]));
        g_m4_neg[11].task.task_state = C30E_TASK_CANCELLED;
        if (m4_neg_check(cn, "neg-m4-cancelled-completed", ev, id, g_m4_neg,
                         n, &ev->final_stats, 0,
                         C30E_V_FK_TASK_LIFECYCLE_COVERAGE_MISSING,
                         "TASK_LIFECYCLE_COVERAGE_MISSING") != 0)
            return 1;
    }
    /* M5: incorrect settlement identity — move the CONSUMED record to a
     * different command id (published command 1 never consumed; command
     * 77 consumed without publication). The frozen validator's honest
     * scoping does not re-derive cross-command settlement identity for
     * unchanged record counts/sequences. Mechanism: independent
     * in-process audit enforces "publication alone is never consumption"
     * under one command identity (M4.7 mechanism mapping). */
    {
        size_t n = n0;
        memcpy(g_m4_neg, ev->events, n * sizeof(g_m4_neg[0]));
        g_m4_neg[9].gpu.command_id = 77;
        const char *reason = NULL;
        if (!check(m4_neg_audit(g_m4_neg, n, &reason) == 1, cn,
                   "neg-m5-command-identity"))
            return 1;
        fprintf(stderr,
                "[m4-neg] neg-m5-command-identity audit-rejected: %s\n",
                reason);
    }
    /* M6: missing terminal fact — drop the request COMPLETED record.
     * Mechanism: frozen validator. Intended detection: required
     * lifecycle terminal coverage missing (observed alongside
     * EXPECTED_MISSING and RECONCILIATION_CONTRADICTION). */
    {
        size_t n = n0 - 1;
        memcpy(g_m4_neg, ev->events, n0 * sizeof(g_m4_neg[0]));
        if (m4_neg_check(cn, "neg-m6-drop-request-terminal", ev, id, g_m4_neg,
                         n, &ev->final_stats, 0,
                         C30E_V_FK_TASK_LIFECYCLE_COVERAGE_MISSING,
                         "TASK_LIFECYCLE_COVERAGE_MISSING") != 0)
            return 1;
    }
    /* M7: evidence loss with reconciliation inconsistency — drop the GPU
     * COMMIT record while the recorder stats still claim 17 accepted.
     * Mechanism: frozen validator. Intended detection: reconciliation
     * contradiction (observed alongside EXPECTED_MISSING/SEQUENCE_GAP). */
    {
        size_t n = n0;
        memcpy(g_m4_neg, ev->events, n * sizeof(g_m4_neg[0]));
        memmove(&g_m4_neg[6], &g_m4_neg[7],
                (n - 7) * sizeof(g_m4_neg[0]));
        n--;
        if (m4_neg_check(cn, "neg-m7-loss-reconciliation", ev, id, g_m4_neg,
                         n, &ev->final_stats, 0,
                         C30E_V_FK_RECONCILIATION_CONTRADICTION,
                         "RECONCILIATION_CONTRADICTION") != 0)
            return 1;
    }
    /* M8: fabricated success from incomplete observation — drop the
     * CONSUMED record AND decrement every recorder counter consistently
     * so accounting balances; only the independent plan still expects
     * the consumption record. Mechanism: frozen validator. Intended
     * detection: EXPECTED_MISSING against the independent plan. */
    {
        size_t n = n0;
        memcpy(g_m4_neg, ev->events, n * sizeof(g_m4_neg[0]));
        memmove(&g_m4_neg[9], &g_m4_neg[10],
                (n - 10) * sizeof(g_m4_neg[0]));
        n--;
        c30e_cctv_stats st8;
        memcpy(&st8, &ev->final_stats, sizeof st8);
        st8.attempted--;
        st8.accepted--;
        st8.committed--;
        st8.collected--;
        if (m4_neg_check(cn, "neg-m8-fabricated-success", ev, id, g_m4_neg,
                         n, &st8, 0, C30E_V_FK_EXPECTED_MISSING,
                         "EXPECTED_MISSING") != 0)
            return 1;
    }
    return g_failures;
}

/* =====================================================================
 * E2.3c1-M4.3–M4.6 shared integrated-qualification tail (ADDITIVE: the
 * VERIFIED M4.2 GEMV scenario keeps its own self-contained sequence and
 * is not modified). Each new integrated scenario records its source-derived
 * emission plan at drive time via m4_record_emit/m4_record_parent (never
 * reconstructed from footage), then calls m4_qualify after finish.
 *
 * m4_qualify builds the frozen-validator input exclusively from that plan
 * and the caller-owned final-snapshot evidence (the validated GEMV pattern:
 * the evidence is a caller-owned self-contained result after finish, so the
 * raw event views are immutable for the synchronous validation), runs the
 * FROZEN offline validator (never modified, never weakened) and asserts API
 * success strictly separately from evidence qualification: classification
 * COMPLETE_FOR_PROFILE, completeness established, implemented dimensions
 * valid, no unqualified dimensions, no decisive ERROR finding. GPU command
 * records are position-only expectations (check_task_id=0) because their
 * task identities are adapter-assigned and not independently enumerable
 * before emission; TASK envelope records check their API-returned
 * identities. ACCOUNTING is REQUIRED: the recorder-generated final_stats
 * must honestly reconcile for the qualification to hold — an unreconciled
 * snapshot produces a finding that blocks COMPLETE_FOR_PROFILE, so the
 * classification assertion is itself the reconciliation proof; nothing is
 * fabricated to obtain it.
 *
 * Returns 0 on a fully qualified run, 1 on any hard validator failure
 * (in-process check failures accumulate in g_failures as usual).
 * ===================================================================== */
static int m4_qualify(const char *cn, const c30e_cctv_evidence *ev) {
    if (!check(ev != NULL, cn, "evidence")) return 1;
    if (!check_eq_u64(g_m4_nemis, ev->event_count, cn,
                      "footage size equals independent plan size"))
        return 1;
    static c30e_v_event_view views[1024];
    size_t nv = ev->event_count < 1024 ? ev->event_count : 1024;
    for (size_t i = 0; i < nv; i++) {
        views[i].bytes = ev->events[i].raw;
        views[i].length = sizeof(ev->events[i]);
    }
    static c30e_v_expected_event expected[M4_PLAN_MAX];
    for (size_t i = 0; i < g_m4_nemis; i++) {
        expected[i].producer_id = 0;
        expected[i].producer_sequence = (uint32_t)i;
        expected[i].task_id = g_m4_emis[i].task_id;
        expected[i].check_task_id = g_m4_emis[i].check_task_id;
    }
    static c30e_v_expected_parent expected_parents[M4_PLAN_MAX];
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    if (!check(id != NULL, cn, "identity")) return 1;
    for (size_t t = 0; t < g_m4_nparents; t++) {
        expected_parents[t].task_id = g_m4_parents[t].task_id;
        expected_parents[t].parent_task_id = g_m4_parents[t].parent;
        expected_parents[t].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
        expected_parents[t].scope_set = 1;
        memcpy(expected_parents[t].request_id, id->request_id,
               sizeof(expected_parents[t].request_id));
        expected_parents[t].forward_id = g_m4_fwd0;
    }
    static c30e_v_finding findings[2048];
    c30e_v_profile profile;
    c30e_v_provenance prov;
    c30e_v_input input;
    c30e_v_report report;
    memset(&profile, 0, sizeof profile);
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = ev->manifest.schema_version;
    memcpy(profile.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    profile.supported_family_mask =
        (1u << (C30E_EV_TASK - 1)) | (1u << (C30E_EV_GPU - 1));
    profile.required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_expectations = 1;
    profile.require_snapshot = 1;
    profile.expectations_complete = 1;
    profile.task_existence_family_mask = 1u;
    profile.task_required_lifecycle_mask =
        (1u << (C30E_TASK_BEGIN - C30E_TASK_CREATED)) |
        (1u << (C30E_TASK_COMPLETED - C30E_TASK_CREATED));
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    profile.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    profile.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
    profile.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    profile.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    profile.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
                            C30E_V_GPU_RULE_PUBLISHED_CONSUMED |
                            C30E_V_GPU_RULE_TERMINAL_EXCL |
                            C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    profile.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;
    memset(&prov, 0, sizeof prov);
    prov.version = C30E_V_PROVENANCE_VERSION;
    memcpy(prov.source_id, ev->capture_id, C30E_CCTV_RUN_ID_BYTES);
    memcpy(prov.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    prov.expectations_independent = 1;
    prov.order_guaranteed = 1;
    prov.no_wrap_certified = 1;
    prov.aggregate_count_trusted = 1;
    prov.task_existence_independent = 1;
    prov.relationship_expectations_independent = 1;
    prov.clock_scope_comparable = 1;
    prov.gpu_timing_origin_qualified = 1;
    prov.accounting_counters_trusted = 1;
    prov.accounting_scope_established = 1;
    prov.accounting_capture_coherent = 1;
    prov.accounting_no_counter_wrap = 1;
    prov.footage_scope_qualified = 1;
    memset(&input, 0, sizeof input);
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &ev->manifest;
    input.manifest_length = sizeof(ev->manifest);
    input.events = views;
    input.event_count = nv;
    input.stats = &ev->final_stats;
    input.stats_length = sizeof(ev->final_stats);
    input.stats_run_id = ev->manifest.run_id;
    input.stats_run_id_length = C30E_CCTV_RUN_ID_BYTES;
    input.expected = expected;
    input.expected_count = g_m4_nemis;
    input.expected_parents = expected_parents;
    input.expected_parent_count = g_m4_nparents;
    input.profile = &profile;
    input.profile_length = sizeof(profile);
    input.provenance = &prov;
    input.provenance_length = sizeof(prov);
    memset(&report, 0, sizeof report);
    report.findings = findings;
    report.findings_capacity = 2048;
    c30e_v_status st = c30e_v_validate(&input, &report);
    fprintf(stderr, "[m4] VALIDATOR api=%s(%d) class=%s(%d)\n",
            c30e_v_status_name(st), (int)st,
            c30e_v_classification_name(report.classification),
            (int)report.classification);
    fprintf(stderr,
        "[m4] dims_eval=%u dims_intr=%u unqual=%u impl_valid=%u "
        "completeness=%u indep_corr=%u findings=%zu cap=%zu trunc=%u\n",
        (unsigned)report.dimensions_evaluated,
        (unsigned)report.dimensions_interrupted,
        (unsigned)report.unqualified_dimensions,
        (unsigned)report.implemented_dimensions_valid,
        (unsigned)report.completeness_established,
        (unsigned)report.independent_corroboration, report.findings_written,
        report.findings_capacity, (unsigned)report.findings_truncated);
    for (size_t i = 0; i < report.findings_written && i < 80; i++)
        fprintf(stderr,
            "[m4] find[%zu] %s sev=%u basis=%u idx=%zu task=%llu "
            "detail=%llu\n",
            i, c30e_v_finding_kind_name(findings[i].kind),
            (unsigned)findings[i].severity, (unsigned)findings[i].basis,
            findings[i].event_index, (unsigned long long)findings[i].task_id,
            (unsigned long long)findings[i].detail);
    for (int q = 0; q < 5; q++)
        fprintf(stderr,
            "[m4] acct[%d] obs=%llu calc=%llu disc=%llu result=%u "
            "excess=%u\n",
            q, (unsigned long long)report.accounting[q].observed_total,
            (unsigned long long)report.accounting[q].calculated_total,
            (unsigned long long)report.accounting[q].discrepancy,
            (unsigned)report.accounting[q].result,
            (unsigned)report.accounting[q].observed_exceeds_calculated);
    /* ---- API success is asserted separately from qualification ---- */
    if (st != C30E_V_OK)
        return (fail(cn, "validator api status"), 1);
    if (report.classification != C30E_V_COMPLETE_FOR_PROFILE) {
        for (size_t i = 0; i < report.findings_written && i < 12; i++)
            fprintf(stderr, "FAIL %s: finding %s sev=%u\n", cn,
                    c30e_v_finding_kind_name(findings[i].kind),
                    findings[i].severity);
        return (fail(cn, "classification not COMPLETE_FOR_PROFILE"), 1);
    }
    if (!report.completeness_established)
        return (fail(cn, "completeness not established"), 1);
    if (!report.implemented_dimensions_valid)
        return (fail(cn, "implemented dimensions not valid"), 1);
    if (report.unqualified_dimensions != 0)
        return (fail(cn, "unqualified dimensions remain"), 1);
    for (size_t i = 0; i < report.findings_written; i++)
        if (findings[i].severity == C30E_V_SEV_ERROR)
            return (fail(cn, "decisive ERROR finding"), 1);
    return 0;
}

/* Shared per-event in-process audit for the M4.3–M4.6 integrated
 * scenarios: single recorder producer, run binding, host-monotonic clock
 * domain, validity baseline, direct observation grade, exact family payload
 * sizes, and the GPU invariants the frozen validator does not re-derive
 * (allowlisted pipeline label, MoE-envelope containment, logical
 * device/queue identities only, device interval never asserted,
 * encoder==command, command-level dispatch multiplicity, covered units
 * equal to the driven geometry — 0 for refused commands). */
static int m4_audit_events(const char *cn, const c30e_cctv_evidence *ev,
                           uint64_t moe_task, const char *label,
                           uint64_t covered) {
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        check_eq_u64(e->hdr.producer_id, 0, cn, "single recorder producer");
        check(!memcmp(e->hdr.run_id, ev->manifest.run_id,
                      C30E_CCTV_RUN_ID_BYTES),
              cn, "run binding");
        check_eq_u64(e->hdr.clock_domain, C30E_CLOCK_HOST_MONOTONIC, cn,
                     "host-monotonic clock domain");
        check_eq_u64(e->hdr.validity_flags, 1, cn, "validity baseline");
        check_eq_u64(e->hdr.observation_grade, C30E_GRADE_DIRECT, cn,
                     "direct observation grade");
        if (e->hdr.event_family == C30E_EV_TASK) {
            check(e->hdr.event_size == (uint32_t)sizeof(c30e_cctv_task_event),
                  cn, "task record size");
        } else if (e->hdr.event_family == C30E_EV_GPU) {
            check(e->hdr.event_size == (uint32_t)sizeof(c30e_cctv_gpu_event),
                  cn, "gpu record size");
            check(!strcmp(e->gpu.pipeline_label, label), cn,
                  "allowlisted pipeline label");
            check(e->gpu.hdr.parent_task_id == moe_task, cn,
                  "gpu command contained by the MoE envelope");
            check_eq_u64(e->gpu.device_id, Q36_CCTV_GPU_DEVICE_ID, cn,
                         "logical device identity");
            check_eq_u64(e->gpu.queue_id, Q36_CCTV_GPU_QUEUE_ID, cn,
                         "logical queue identity");
            check(!e->gpu.gpu_time_valid && e->gpu.gpu_start_ns == 0 &&
                      e->gpu.gpu_end_ns == 0 && e->gpu.clock_error_ns == 0,
                  cn, "device interval unavailable, never asserted");
            check_eq_u64(e->gpu.encoder_id, e->gpu.command_id, cn,
                         "command-level encoder identity");
            check_eq_u64(e->gpu.dispatch_id, 1, cn,
                         "command-level dispatch multiplicity");
            check_eq_u64(e->gpu.covered_units, covered, cn,
                         "covered units equal the driven geometry");
        } else {
            return (fail(cn, "unexpected event family"), 0);
        }
    }
    return 1;
}

/* Compact evidence-log status block (mirrors the M4.2 GEMV diagnostics). */
static void m4_print_status(const c30e_cctv_evidence *ev) {
    fprintf(stderr, "[m4] caller folded=%u fold_refusals=%u pending_live=%u "
            "unresolved=%u matching_failures=%u translation_failures=%u "
            "settlement_refusals=%u\n",
            (unsigned)q36_cctv_metal_test_folded(),
            (unsigned)q36_cctv_metal_test_fold_refusals(),
            (unsigned)q36_cctv_metal_test_pending_live(),
            (unsigned)q36_cctv_metal_test_unresolved(),
            (unsigned)q36_cctv_metal_test_matching_failures(),
            (unsigned)q36_cctv_metal_test_translation_failures(),
            (unsigned)q36_cctv_metal_test_settlement_refusals());
    const c30e_cctv_gpu_scope *gs = q36_cctv_metal_test_final_scope();
    if (!gs) {
        fprintf(stderr, "[m4] gpu_scope NULL\n");
    } else {
        fprintf(stderr,
            "[m4] gpu_scope adm=%u obsfail=%u cap=%u dev=%u queue=%u "
            "fwd_adm=%u admcl0=%u admcl1=%u clo0=%u clo1=%u cadm0=%u cadm1=%u "
            "gput_ev=%u settled=%u clspub=%u unres=%u mixed=%u incompl=%u "
            "settle_ref=%u adm_ref=%u timing_part=%u injected=%u\n",
            (unsigned)gs->admitted, (unsigned)gs->observation_failure,
            (unsigned)gs->cap_per_forward, (unsigned)gs->device_id,
            (unsigned)gs->queue_id, (unsigned)gs->forwards_admitted,
            (unsigned)gs->admission_closed[0],
            (unsigned)gs->admission_closed[1],
            (unsigned)gs->closure[0], (unsigned)gs->closure[1],
            (unsigned)gs->commands_admitted[0],
            (unsigned)gs->commands_admitted[1],
            (unsigned)gs->gpu_events_emitted, (unsigned)gs->commands_settled,
            (unsigned)gs->commands_closed_unpublished,
            (unsigned)gs->commands_unresolved, (unsigned)gs->commands_mixed,
            (unsigned)gs->commands_incomplete,
            (unsigned)gs->settlement_refusals,
            (unsigned)gs->admission_refusals,
            (unsigned)gs->timing_partial, (unsigned)gs->commands_injected);
    }
    fprintf(stderr,
        "[m4] ev.scope disp=%u opened=%u closed=%u loss=%u obsfail=%u "
        "timing_unavail=%u decl_fwd_limit=%u sel_fwd_count=%u\n",
        (unsigned)ev->scope.disposition, (unsigned)ev->scope.scope_opened,
        (unsigned)ev->scope.scope_closed, (unsigned)ev->scope.unexpected_loss,
        (unsigned)ev->scope.observation_failure,
        (unsigned)ev->scope.timing_unavailable,
        (unsigned)ev->scope.declared_forward_limit,
        (unsigned)ev->scope.selected_forward_count);
    fprintf(stderr,
        "[m4] ev quality=%u final_snap=%u abandoned=%u emission_loss=%u "
        "coll_fail=%u sink_overflow=%u discarded=%u cleanup_failed=%u "
        "drained=%llu attempts=%llu refusals=%llu collect_calls=%u\n",
        (unsigned)ev->quality_status, (unsigned)ev->final_snapshot_available,
        (unsigned)ev->abandoned, (unsigned)ev->emission_loss,
        (unsigned)ev->collection_failure, (unsigned)ev->sink_overflow,
        (unsigned)ev->discarded_events, (unsigned)ev->cleanup_failed,
        (unsigned long long)ev->events_drained,
        (unsigned long long)ev->emission_attempts,
        (unsigned long long)ev->emission_refusals,
        (unsigned)ev->collect_calls);
    fprintf(stderr, "[m4] event_count=%zu\n", ev->event_count);
}

/* Shared recorder/closure tail assertions for the M4.3–M4.6 integrated
 * scenarios (the accepted M4.2 GEMV block, parameterised by plan size). */
static int m4_audit_tail(const char *cn, const c30e_cctv_evidence *ev,
                         uint64_t drained, uint64_t admitted_cmds,
                         uint64_t settled, uint64_t closed_unpublished,
                         uint64_t gpu_emitted) {
    check_eq_u64(q36_cctv_metal_test_fold_refusals(), 0, cn, "fold refusals");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "pending settled");
    check_eq_u64(q36_cctv_metal_test_unresolved(), 0, cn, "unresolved");
    check_eq_u64(q36_cctv_metal_test_matching_failures(), 0, cn,
                 "matching failures");
    check_eq_u64(q36_cctv_metal_test_translation_failures(), 0, cn,
                 "translation failures");
    check_eq_u64(q36_cctv_metal_test_settlement_refusals(), 0, cn,
                 "settlement refusals");
    const c30e_cctv_gpu_scope *gs = q36_cctv_metal_test_final_scope();
    check(gs != NULL && gs->admitted, cn, "gpu scope admitted");
    check_eq_u64(gs ? gs->commands_admitted[0] : 0, admitted_cmds, cn,
                 "commands admitted");
    check_eq_u64(gs ? gs->commands_settled : 0, settled, cn,
                 "commands_settled");
    check_eq_u64(gs ? gs->commands_closed_unpublished : 0, closed_unpublished,
                 cn, "closed unpublished");
    check_eq_u64(gs ? gs->commands_unresolved : 0, 0, cn, "scope unresolved");
    check_eq_u64(gs ? gs->commands_mixed : 0, 0, cn, "scope mixed");
    check_eq_u64(gs ? gs->commands_incomplete : 0, 0, cn, "scope incomplete");
    check_eq_u64(gs ? gs->gpu_events_emitted : 0, gpu_emitted, cn,
                 "gpu records emitted");
    check_eq_u64(gs ? gs->forwards_admitted : 0, 1, cn, "forwards admitted");
    check_eq_u64(gs ? gs->closure[0] : 255, C30E_GPU_CLOSURE_COMPLETE, cn,
                 "closure complete");
    check_eq_u64(gs ? gs->device_id : 0, Q36_CCTV_GPU_DEVICE_ID, cn,
                 "logical device identity");
    check_eq_u64(gs ? gs->queue_id : 0, Q36_CCTV_GPU_QUEUE_ID, cn,
                 "logical queue identity");
    check(ev->scope.disposition == C30E_CAPTURE_SCOPE_CLOSED, cn,
          "capture scope closed");
    check_eq_u64(ev->scope.scope_opened, 1, cn, "scope opened");
    check_eq_u64(ev->scope.scope_closed, 1, cn, "scope closed");
    check(!ev->scope.unexpected_loss, cn, "no unexpected loss");
    check(!ev->scope.observation_failure, cn, "no observation failure");
    check_eq_u64(ev->scope.declared_forward_limit, 2, cn,
                 "declared forward limit");
    check_eq_u64(ev->scope.selected_forward_count, 1, cn,
                 "selected forward count");
    check(ev->quality_status == C30E_CCTV_CAPTURE_OK, cn, "recorder quality");
    check(ev->final_snapshot_available, cn, "final snapshot available");
    check(!ev->abandoned && !ev->emission_loss && !ev->collection_failure &&
              !ev->sink_overflow && !ev->discarded_events &&
              !ev->cleanup_failed,
          cn, "clean recorder facts");
    check_eq_u64(ev->events_drained, drained, cn, "events drained");
    check_eq_u64(ev->emission_refusals, 0, cn, "emission refusals");
    return 1;
}

/* =====================================================================
 * E2.3c1-M4.3/M4.5 integrated MULTI qualification: TWO MULTI commands,
 * each count=2 slices sharing one batched activation (S=2), published and
 * fully consumed through the exact identified-slice settlement path. Each
 * command emits ENCODE->COMMIT->COMPLETED->PUBLISHED at the backend
 * boundary and exactly ONE command-level CONSUMED at exact reconciliation
 * (per-dispatch chains inside MULTI remain UNAVAILABLE and are never
 * fabricated). Independent plan recorded at drive time; the frozen
 * validator qualifies the integrated footage against it.
 *
 * Additive: modifies no accepted scenario. Runs in its own process; no
 * Metal dispatch, device, model launch, service or inference execution.
 * ===================================================================== */
static int case_m4_integrated_multi(void) {
    const char *cn = "m4-integrated-multi";
    g_m4_nemis = 0;
    g_m4_nparents = 0;
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!q36_cctv_metal_test_admitted())
        return (fail(cn, "GPU profile not admitted"), 1);
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    if (!check(id != NULL, cn, "identity")) return 1;
    /* The accepted lifecycle profile emits CREATED + BEGIN at admission. */
    m4_record_emit(id->task_id, 0); /* TASK CREATED */
    m4_record_emit(id->task_id, 0); /* TASK BEGIN */
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    uint64_t fwd_task = q36_cctv_test_fwd_task();
    uint64_t layer_task = q36_cctv_test_layer_task();
    uint64_t moe_task = q36_cctv_test_moe_task();
    /* Containment plan: forward->request, layer->forward, moe->layer. */
    m4_record_parent(fwd_task, id->task_id);
    m4_record_parent(layer_task, fwd_task);
    m4_record_parent(moe_task, layer_task);
    m4_record_emit(fwd_task, 0);   /* TASK BEGIN */
    m4_record_emit(layer_task, 0); /* TASK BEGIN */
    m4_record_emit(moe_task, 0);   /* TASK BEGIN */
    /* Two MULTI commands, each two dispatches sharing one batched
     * activation (S=2): covered = 2*2*FX_O, per-slice = S*O = 2*FX_O.
     * The scripted facts drive the actual backend boundary; the scripted
     * trace is the accepted multi-many-slices pattern (proven consistent). */
    gq_act a;
    memset(&a, 0, sizeof a);   /* gq_act_set frees the prior buffers */
    if (!check(gq_act_set(&a, g_fx_xbig, 2, FX_I) == 0, cn, "act set"))
        return 1;
    const void *w[2] = { g_fx_w[0], g_fx_w[1] };
    stub_call_outcome o;
    for (int c = 0; c < 2; c++) {
        memset(&o, 0, sizeof o);
        o.ret = 1;
        o.result.submission = COLI_IQ2_SUBMITTED;
        o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
        o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
        o.result.publication = COLI_IQ2_PUBLISHED;
        o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
        o.trace_valid = 1;
        manual_trace(&o.trace, C30E_E1_TRACE_KIND_MULTI, COLI_IQ2_SUBMITTED,
                     COLI_IQ2_TERMINAL_COMPLETED,
                     COLI_IQ2_TERMINAL_COMPLETED, COLI_IQ2_PUBLISHED,
                     COLI_IQ2_REFUSAL_UNKNOWN, 2, (uint64_t)2 * 2 * FX_O);
        stub_script_call(&o);
    }
    /* Command 1: noncontiguous slice destinations. */
    float *y1[2] = { g_fx_y[0], g_fx_y[2] };
    int ok1 = q36_iq2_xxs_metal_multi_w_raw(w, y1, 2, &a, FX_O);
    m4_record_emit(0, 1); /* GPU ENCODE    (cmd1) */
    m4_record_emit(0, 1); /* GPU COMMIT    (cmd1) */
    m4_record_emit(0, 1); /* GPU COMPLETED (cmd1) */
    m4_record_emit(0, 1); /* GPU PUBLISHED (cmd1) */
    /* Command 2: different noncontiguous destinations. */
    float *y2[2] = { g_fx_y[1], g_fx_y[3] };
    int ok2 = q36_iq2_xxs_metal_multi_w_raw(w, y2, 2, &a, FX_O);
    m4_record_emit(0, 1); /* GPU ENCODE    (cmd2) */
    m4_record_emit(0, 1); /* GPU COMMIT    (cmd2) */
    m4_record_emit(0, 1); /* GPU COMPLETED (cmd2) */
    m4_record_emit(0, 1); /* GPU PUBLISHED (cmd2) */
    gq_act_free(&a);
    if (!check(ok1 == 1 && ok2 == 1, cn, "multi returned")) return 1;
    check_eq_u64(q36_cctv_metal_test_folded(), 2, cn, "two commands folded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 2, cn, "two pending");
    /* Exact identified-slice settlement through the actual caller read
     * boundary: command 1 reconciles at its second slice (2 x S*O =
     * covered), emitting the single command-level CONSUMED fact; then
     * command 2. Out-of-order slice acceptance is independently covered by
     * the accepted multi-many-slices fixture; this scenario keeps the
     * deterministic in-command order. The CONSUMED plan entries are derived
     * from the driven geometry (published total / exact slice count), never
     * from footage. */
    q36_e1_v2_accept(g_fx_y[0], (uint64_t)2 * FX_O); /* cmd1 slice 1 */
    q36_e1_v2_accept(g_fx_y[2], (uint64_t)2 * FX_O); /* cmd1 slice 2 */
    m4_record_emit(0, 1); /* GPU CONSUMED (cmd1, exact reconciliation) */
    check_eq_u64(q36_cctv_metal_test_pending_live(), 1, cn, "cmd1 settled");
    q36_e1_v2_accept(g_fx_y[1], (uint64_t)2 * FX_O); /* cmd2 slice 1 */
    q36_e1_v2_accept(g_fx_y[3], (uint64_t)2 * FX_O); /* cmd2 slice 2 */
    m4_record_emit(0, 1); /* GPU CONSUMED (cmd2, exact reconciliation) */
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "cmd2 settled");
    drive_forward_close_moe();
    m4_record_emit(moe_task, 0);   /* TASK END */
    m4_record_emit(moe_task, 0);   /* TASK COMPLETED */
    m4_record_emit(layer_task, 0); /* TASK END */
    m4_record_emit(layer_task, 0); /* TASK COMPLETED */
    m4_record_emit(fwd_task, 0);   /* TASK END */
    m4_record_emit(fwd_task, 0);   /* TASK COMPLETED */
    /* Forward identity for independently scoped containment expectations. */
    if (c30e_cctv_capture_get_forward_identity(
            q36_cctv_test_retained_context(), 0, &g_m4_fwd0)
        != C30E_CCTV_CAPTURE_OK)
        return (fail(cn, "forward identity not readable"), 1);
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    m4_record_emit(id->task_id, 0); /* TASK COMPLETED (request terminal) */
    const c30e_cctv_evidence *ev = footage();
    if (!check(ev != NULL, cn, "evidence")) return 1;
    /* The independent plan enumerates every emission the driven sequence
     * establishes: 12 TASK records + 10 GPU records (2 x 5). */
    check_eq_u64(g_m4_nemis, 22, cn, "independent plan size");
    m4_print_status(ev);
    /* ---- independent in-process cross-checks (contract-backed) ---- */
    uint64_t cmd_ids[4];
    size_t ncmd = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        int dup = 0;
        for (size_t k = 0; k < ncmd; k++)
            if (cmd_ids[k] == e->gpu.command_id) dup = 1;
        if (!dup && ncmd < 4) cmd_ids[ncmd++] = e->gpu.command_id;
    }
    if (!check(ncmd == 2, cn, "two command identities")) return 1;
    check(cmd_ids[0] != 0 && cmd_ids[1] != 0 && cmd_ids[0] != cmd_ids[1],
          cn, "distinct nonzero command identities");
    static const uint8_t chain5[] = { C30E_GPU_ENCODE, C30E_GPU_COMMIT,
                                      C30E_GPU_COMPLETED, C30E_GPU_PUBLISHED,
                                      C30E_GPU_CONSUMED };
    check_chain(ev, cmd_ids[0], chain5, sizeof chain5, cn,
                "cmd1 chain ENCODE->COMMIT->COMPLETED->PUBLISHED->CONSUMED");
    check_chain(ev, cmd_ids[1], chain5, sizeof chain5, cn,
                "cmd2 chain ENCODE->COMMIT->COMPLETED->PUBLISHED->CONSUMED");
    check_eq_u64(gpu_events(ev, cmd_ids[0], 0), 5, cn,
                 "maximum five records for cmd1");
    check_eq_u64(gpu_events(ev, cmd_ids[1], 0), 5, cn,
                 "maximum five records for cmd2");
    /* Per-state reserved host-stage fields carry only their own state's
     * observed timestamp; zero stays explicitly unavailable. */
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        switch (e->gpu.gpu_state) {
        case C30E_GPU_ENCODE:
            check(e->gpu.host_encode_ns != 0, cn, "encode stage timestamp");
            break;
        case C30E_GPU_COMMIT:
            check(e->gpu.host_commit_ns != 0, cn, "commit stage timestamp");
            break;
        case C30E_GPU_COMPLETED:
            check(e->gpu.host_completed_ns != 0, cn,
                  "completed stage timestamp");
            break;
        case C30E_GPU_CONSUMED:
            check(e->gpu.host_consumed_ns != 0, cn,
                  "consumed boundary timestamp");
            break;
        default:
            break;
        }
    }
    if (!m4_audit_events(cn, ev, moe_task, "iq2_xxs_multi",
                         (uint64_t)2 * 2 * FX_O))
        return 1;
    check_eq_u64(q36_cctv_metal_test_folded(), 2, cn, "folded");
    m4_audit_tail(cn, ev, 22, 2, 2, 0, 10);
    if (m4_qualify(cn, ev)) return 1;
    return g_failures;
}

/* =====================================================================
 * E2.3c1-M4.3/M4.4 integrated refusal-taxonomy qualification: the COMPLETE
 * production refusal category set (ADMISSION, ARGUMENT, RESOLVE, RESOURCE,
 * ENCODE) driven through the ACTUAL caller wrapper boundary with scripted
 * authentic pre-workload refusals. Each refused command yields exactly one
 * REFUSED record with the actual refusal classification, zero executed
 * work, zero stage timestamps, no fabricated stage, no settlement
 * obligation, and a CPU-fallback wrapper result. Independent plan recorded
 * at drive time; the frozen validator qualifies the integrated footage
 * against it. Caller-side exclusion without backend invocation remains
 * covered by the accepted caller-gates fixture (no GPU fact is fabricated
 * there).
 *
 * Additive: modifies no accepted scenario. Runs in its own process; no
 * Metal dispatch, device, model launch, service or inference execution.
 * ===================================================================== */
static int case_m4_integrated_refused(void) {
    const char *cn = "m4-integrated-refused";
    g_m4_nemis = 0;
    g_m4_nparents = 0;
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!q36_cctv_metal_test_admitted())
        return (fail(cn, "GPU profile not admitted"), 1);
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    if (!check(id != NULL, cn, "identity")) return 1;
    m4_record_emit(id->task_id, 0); /* TASK CREATED */
    m4_record_emit(id->task_id, 0); /* TASK BEGIN */
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    uint64_t fwd_task = q36_cctv_test_fwd_task();
    uint64_t layer_task = q36_cctv_test_layer_task();
    uint64_t moe_task = q36_cctv_test_moe_task();
    m4_record_parent(fwd_task, id->task_id);
    m4_record_parent(layer_task, fwd_task);
    m4_record_parent(moe_task, layer_task);
    m4_record_emit(fwd_task, 0);   /* TASK BEGIN */
    m4_record_emit(layer_task, 0); /* TASK BEGIN */
    m4_record_emit(moe_task, 0);   /* TASK BEGIN */
    /* Script the complete production refusal taxonomy through the actual
     * backend boundary (the accepted refusals-all categories, each an
     * authentic not-submitted refusal with no checked geometry). */
    static const ColiIq2Refusal cats[] = {
        COLI_IQ2_REFUSAL_ADMISSION, COLI_IQ2_REFUSAL_ARGUMENT,
        COLI_IQ2_REFUSAL_RESOLVE, COLI_IQ2_REFUSAL_RESOURCE,
        COLI_IQ2_REFUSAL_ENCODE
    };
    static const uint8_t expected_reason[] = {
        C30E_GPU_REFUSAL_ADMISSION, C30E_GPU_REFUSAL_ARGUMENT,
        C30E_GPU_REFUSAL_RESOLVE, C30E_GPU_REFUSAL_RESOURCE,
        C30E_GPU_REFUSAL_ENCODE
    };
    for (size_t i = 0; i < sizeof cats / sizeof cats[0]; i++) {
        stub_call_outcome o;
        memset(&o, 0, sizeof o);
        o.ret = 0;
        o.result.submission = COLI_IQ2_NOT_SUBMITTED;
        o.result.observed_terminal = COLI_IQ2_TERMINAL_UNKNOWN;
        o.result.effective_terminal = COLI_IQ2_TERMINAL_UNKNOWN;
        o.result.publication = COLI_IQ2_PUBLICATION_UNKNOWN;
        o.result.refusal = cats[i];
        o.trace_valid = 1;
        manual_trace(&o.trace, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_NOT_SUBMITTED,
                     COLI_IQ2_TERMINAL_UNKNOWN, COLI_IQ2_TERMINAL_UNKNOWN,
                     COLI_IQ2_PUBLICATION_UNKNOWN, cats[i], 1, 0);
        stub_script_call(&o);
    }
    /* Drive each scripted refusal through the actual production wrapper;
     * every call returns the CPU fallback and folds exactly one REFUSED
     * record (plan position recorded per wrapper call). The production
     * contract requires the CPU-fallback completion witness after each
     * failed GPU attempt before the next logical operation; the witness
     * clears the pending-CPU slot and emits no CCTV event. */
    for (size_t i = 0; i < sizeof cats / sizeof cats[0]; i++) {
        ColiMetalTensor *tensor = NULL;
        int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                         GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
        if (!check(done == 0, cn, "refusal returns CPU fallback")) return 1;
        m4_record_emit(0, 1); /* GPU REFUSED */
        q36_e1_iq2_cpu_done(); /* CPU-fallback completion witness */
    }
    drive_forward_close_moe();
    m4_record_emit(moe_task, 0);   /* TASK END */
    m4_record_emit(moe_task, 0);   /* TASK COMPLETED */
    m4_record_emit(layer_task, 0); /* TASK END */
    m4_record_emit(layer_task, 0); /* TASK COMPLETED */
    m4_record_emit(fwd_task, 0);   /* TASK END */
    m4_record_emit(fwd_task, 0);   /* TASK COMPLETED */
    if (c30e_cctv_capture_get_forward_identity(
            q36_cctv_test_retained_context(), 0, &g_m4_fwd0)
        != C30E_CCTV_CAPTURE_OK)
        return (fail(cn, "forward identity not readable"), 1);
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    m4_record_emit(id->task_id, 0); /* TASK COMPLETED (request terminal) */
    const c30e_cctv_evidence *ev = footage();
    if (!check(ev != NULL, cn, "evidence")) return 1;
    /* The independent plan: 12 TASK records + 5 GPU REFUSED records. */
    check_eq_u64(g_m4_nemis, 17, cn, "independent plan size");
    m4_print_status(ev);
    /* ---- independent in-process cross-checks (contract-backed) ---- */
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_REFUSED), 5, cn, "REFUSED events");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_ENCODE), 0, cn, "no ENCODE");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_COMMIT), 0, cn, "no COMMIT");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_COMPLETED), 0, cn, "no COMPLETED");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_PUBLISHED), 0, cn, "no PUBLISHED");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_CONSUMED), 0, cn, "no CONSUMED");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_ERROR), 0, cn, "no ERROR");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_DISCARDED), 0, cn, "no DISCARDED");
    uint64_t cmd_ids[8];
    size_t ncmd = 0;
    size_t nref = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        int dup = 0;
        for (size_t k = 0; k < ncmd; k++)
            if (cmd_ids[k] == e->gpu.command_id) dup = 1;
        if (!dup && ncmd < 8) cmd_ids[ncmd++] = e->gpu.command_id;
        if (e->gpu.gpu_state != C30E_GPU_REFUSED) continue;
        if (!check(nref < 5, cn, "refused record bound")) return 1;
        check_eq_u64(e->gpu.refusal_reason, expected_reason[nref], cn,
                     "actual refusal classification in drive order");
        check(e->gpu.host_encode_ns == 0 && e->gpu.host_commit_ns == 0 &&
                  e->gpu.host_completed_ns == 0,
              cn, "refused stage timestamps unavailable");
        nref++;
    }
    check_eq_u64(nref, 5, cn, "five refused records");
    if (!check(ncmd == 5, cn, "five command identities")) return 1;
    for (size_t k = 0; k < 5; k++)
        check(cmd_ids[k] != 0, cn, "nonzero command identity");
    /* covered_units == 0 is asserted by the shared audit (driven geometry
     * for refused commands is zero executed work). */
    if (!m4_audit_events(cn, ev, moe_task, "iq2_xxs_gemv", 0)) return 1;
    check_eq_u64(q36_cctv_metal_test_folded(), 5, cn, "folded");
    m4_audit_tail(cn, ev, 17, 5, 0, 5, 5);
    if (m4_qualify(cn, ev)) return 1;
    return g_failures;
}

/* =====================================================================
 * E2.3c1-M4.3/M4.4 integrated observed-ERROR qualification: one submitted
 * command whose OBSERVED terminal is ERROR. The exact translation emits
 * ENCODE->COMMIT->ERROR — no publication is fabricated, no settlement
 * obligation exists, the command closes unpublished and the wrapper
 * returns the backend result unchanged (CPU fallback). The observed/effective
 * ERROR pair is honest; no unknown outcome is completed and no error path
 * fabricates a stage. Independent plan recorded at drive time; the frozen
 * validator qualifies the integrated footage against it.
 *
 * Additive: modifies no accepted scenario. Runs in its own process; no
 * Metal dispatch, device, model launch, service or inference execution.
 * ===================================================================== */
static int case_m4_integrated_error(void) {
    const char *cn = "m4-integrated-error";
    g_m4_nemis = 0;
    g_m4_nparents = 0;
    setup_common(1, 1);
    fx_buffers_init();
    if (!begin_request(cn)) return 1;
    if (!q36_cctv_metal_test_admitted())
        return (fail(cn, "GPU profile not admitted"), 1);
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    if (!check(id != NULL, cn, "identity")) return 1;
    m4_record_emit(id->task_id, 0); /* TASK CREATED */
    m4_record_emit(id->task_id, 0); /* TASK BEGIN */
    if (!drive_forward_open_moe(64, Q36_CCTV_PHASE_PREFILL, 3)) return 1;
    uint64_t fwd_task = q36_cctv_test_fwd_task();
    uint64_t layer_task = q36_cctv_test_layer_task();
    uint64_t moe_task = q36_cctv_test_moe_task();
    m4_record_parent(fwd_task, id->task_id);
    m4_record_parent(layer_task, fwd_task);
    m4_record_parent(moe_task, layer_task);
    m4_record_emit(fwd_task, 0);   /* TASK BEGIN */
    m4_record_emit(layer_task, 0); /* TASK BEGIN */
    m4_record_emit(moe_task, 0);   /* TASK BEGIN */
    /* One submitted command with an observed ERROR terminal: the accepted
     * error-terminal facts, driven through the actual wrapper boundary. */
    stub_call_outcome o;
    memset(&o, 0, sizeof o);
    o.ret = 0;
    o.result.submission = COLI_IQ2_SUBMITTED;
    o.result.observed_terminal = COLI_IQ2_TERMINAL_ERROR;
    o.result.effective_terminal = COLI_IQ2_TERMINAL_ERROR;
    o.result.publication = COLI_IQ2_NOT_PUBLISHED;
    o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    o.trace_valid = 1;
    manual_trace(&o.trace, C30E_E1_TRACE_KIND_GEMV, COLI_IQ2_SUBMITTED,
                 COLI_IQ2_TERMINAL_ERROR, COLI_IQ2_TERMINAL_ERROR,
                 COLI_IQ2_NOT_PUBLISHED, COLI_IQ2_REFUSAL_UNKNOWN, 1, FX_O);
    stub_script_call(&o);
    ColiMetalTensor *tensor = NULL;
    int done = q36_iq2_xxs_metal_try(g_fx_y[0], g_fx_x, g_fx_w[0],
                                     GQ_IQ2_XXS, 1, FX_I, FX_O, &tensor);
    if (!check(done == 0, cn, "error returns fallback")) return 1;
    m4_record_emit(0, 1); /* GPU ENCODE */
    m4_record_emit(0, 1); /* GPU COMMIT */
    m4_record_emit(0, 1); /* GPU ERROR  */
    drive_forward_close_moe();
    m4_record_emit(moe_task, 0);   /* TASK END */
    m4_record_emit(moe_task, 0);   /* TASK COMPLETED */
    m4_record_emit(layer_task, 0); /* TASK END */
    m4_record_emit(layer_task, 0); /* TASK COMPLETED */
    m4_record_emit(fwd_task, 0);   /* TASK END */
    m4_record_emit(fwd_task, 0);   /* TASK COMPLETED */
    if (c30e_cctv_capture_get_forward_identity(
            q36_cctv_test_retained_context(), 0, &g_m4_fwd0)
        != C30E_CCTV_CAPTURE_OK)
        return (fail(cn, "forward identity not readable"), 1);
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    m4_record_emit(id->task_id, 0); /* TASK COMPLETED (request terminal) */
    const c30e_cctv_evidence *ev = footage();
    if (!check(ev != NULL, cn, "evidence")) return 1;
    /* The independent plan: 12 TASK records + 3 GPU records. */
    check_eq_u64(g_m4_nemis, 15, cn, "independent plan size");
    m4_print_status(ev);
    /* ---- independent in-process cross-checks (contract-backed) ---- */
    uint64_t cid = first_gpu_command_id(ev);
    check(cid != 0, cn, "gpu command recorded");
    static const uint8_t chain[] = { C30E_GPU_ENCODE, C30E_GPU_COMMIT,
                                     C30E_GPU_ERROR };
    check_chain(ev, cid, chain, sizeof chain / sizeof chain[0], cn,
                "ERROR chain ENCODE->COMMIT->ERROR");
    check_eq_u64(gpu_events(ev, cid, 0), 3, cn,
                 "exactly three records for the admitted command");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_PUBLISHED), 0, cn,
                 "no publication fabricated");
    check_eq_u64(gpu_events(ev, 0, C30E_GPU_CONSUMED), 0, cn,
                 "no consumption of unpublished output");
    /* Stage timestamps: each state's reserved field present and ordered. */
    uint64_t enc_ts = 0, com_ts = 0, err_ts = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        if (e->gpu.gpu_state == C30E_GPU_ENCODE) enc_ts = e->gpu.host_encode_ns;
        if (e->gpu.gpu_state == C30E_GPU_COMMIT) com_ts = e->gpu.host_commit_ns;
        if (e->gpu.gpu_state == C30E_GPU_ERROR) err_ts = e->gpu.host_completed_ns;
    }
    check(enc_ts != 0 && com_ts != 0 && err_ts != 0 &&
              enc_ts < com_ts && com_ts < err_ts,
          cn, "observed host stage order encode<commit<error");
    if (!m4_audit_events(cn, ev, moe_task, "iq2_xxs_gemv", FX_O)) return 1;
    check_eq_u64(q36_cctv_metal_test_folded(), 1, cn, "folded");
    check_eq_u64(q36_cctv_metal_test_pending_live(), 0, cn, "no obligation");
    m4_audit_tail(cn, ev, 15, 1, 0, 1, 3);
    if (m4_qualify(cn, ev)) return 1;
    return g_failures;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <scenario>\n", argv[0]);
        return 2;
    }
    const char *sc = argv[1];
    /* E2.3c1-M4 integrated qualification fixtures. */
    if (!strcmp(sc, "m4-integrated-gemv"))
        return case_m4_integrated_gemv();
    if (!strcmp(sc, "m4-negative-mutations"))
        return case_m4_negative_mutations();
    if (!strcmp(sc, "m4-integrated-multi"))
        return case_m4_integrated_multi();
    if (!strcmp(sc, "m4-integrated-refused"))
        return case_m4_integrated_refused();
    if (!strcmp(sc, "m4-integrated-error"))
        return case_m4_integrated_error();
    /* E2.3c1-M2R2 publication-registration safety fixtures */
    if (!strcmp(sc, "pubreg-null-array")) return case_pubreg_null_array();
    if (!strcmp(sc, "pubreg-null-destination"))
        return case_pubreg_null_destination();
    if (!strcmp(sc, "pubreg-quantity-overflow"))
        return case_pubreg_quantity_overflow();
    if (!strcmp(sc, "pubreg-conversion-overflow"))
        return case_pubreg_conversion_overflow();
    if (!strcmp(sc, "pubreg-address-overflow"))
        return case_pubreg_address_overflow();
    if (!strcmp(sc, "pubreg-zero-geometry"))
        return case_pubreg_zero_geometry();
    if (!strcmp(sc, "pubreg-valid-settlement"))
        return case_pubreg_valid_settlement();
    if (!strcmp(sc, "pubreg-refusal-no-destination"))
        return case_pubreg_refusal_no_destination();
    /* E2.3c1-M2R1 correction fixtures */
    if (!strcmp(sc, "eligibility-supported")) return case_eligibility_supported();
    if (!strcmp(sc, "eligibility-mtp")) return case_eligibility_mtp();
    if (!strcmp(sc, "eligibility-profile-matrix"))
        return case_eligibility_profile_matrix();
    if (!strcmp(sc, "early-refusal-gemv")) return case_early_refusal_gemv();
    if (!strcmp(sc, "early-refusal-multi")) return case_early_refusal_multi();
    if (!strcmp(sc, "early-refusal-gemm")) return case_early_refusal_gemm();
    if (!strcmp(sc, "early-refusal-contradictions"))
        return case_early_refusal_contradictions();
    if (!strcmp(sc, "disposition-one-unit-overlap"))
        return case_disposition_one_unit_overlap();
    if (!strcmp(sc, "disposition-multi-partial-slice"))
        return case_disposition_multi_partial_slice();
    if (!strcmp(sc, "disposition-full-overwrite"))
        return case_disposition_full_overwrite();
    if (!strcmp(sc, "disposition-multi-selected-slices"))
        return case_disposition_multi_selected_slices();
    if (!strcmp(sc, "disposition-begin-then-refuse"))
        return case_disposition_begin_then_refuse();
    if (!strcmp(sc, "disposition-proven-abandonment"))
        return case_disposition_proven_abandonment();
    if (!strcmp(sc, "disposition-partial-then-consume"))
        return case_disposition_partial_then_consume();
    if (!strcmp(sc, "disposition-address-reuse"))
        return case_disposition_address_reuse();
    if (!strcmp(sc, "disposition-invalid-arrays"))
        return case_disposition_invalid_arrays();
    if (!strcmp(sc, "disposition-overflow-arithmetic"))
        return case_disposition_overflow_arithmetic();
    if (!strcmp(sc, "disposition-region-bound"))
        return case_disposition_region_bound();
    if (!strcmp(sc, "gemv-lifecycle")) return case_gemv_lifecycle();
    if (!strcmp(sc, "gemm-synthetic")) return case_gemm_synthetic();
    if (!strcmp(sc, "multi-one-slice")) return case_multi_one_slice();
    if (!strcmp(sc, "multi-many-slices")) return case_multi_many_slices();
    if (!strcmp(sc, "multi-mixed")) return case_multi_mixed();
    if (!strcmp(sc, "refusals-all")) return case_refusals_all();
    if (!strcmp(sc, "caller-gates")) return case_caller_gates();
    if (!strcmp(sc, "error-terminal")) return case_error_terminal();
    if (!strcmp(sc, "other-terminal")) return case_other_terminal();
    if (!strcmp(sc, "unknown-terminal")) return case_unknown_terminal();
    if (!strcmp(sc, "missing-timestamps")) return case_missing_timestamps();
    if (!strcmp(sc, "inconsistent-timestamps"))
        return case_inconsistent_timestamps();
    if (!strcmp(sc, "malformed-version")) return case_malformed_version();
    if (!strcmp(sc, "malformed-domains")) return case_malformed_domains();
    if (!strcmp(sc, "trace-result-mismatch")) return case_trace_result_mismatch();
    if (!strcmp(sc, "fixture-only-isolation")) return case_fixture_only_isolation();
    if (!strcmp(sc, "first-second-gemv")) return case_first_second_gemv();
    if (!strcmp(sc, "partial-batch-fallback")) return case_partial_batch_fallback();
    if (!strcmp(sc, "scratch-reuse")) return case_scratch_reuse();
    if (!strcmp(sc, "ambiguous-match")) return case_ambiguous_match();
    if (!strcmp(sc, "duplicate-settle")) return case_duplicate_settle();
    if (!strcmp(sc, "wrong-quantity")) return case_wrong_quantity();
    if (!strcmp(sc, "stale-token-forward")) return case_stale_token_forward();
    if (!strcmp(sc, "parent-cancel-pending")) return case_parent_cancel_pending();
    if (!strcmp(sc, "cap-16")) return case_cap_16();
    if (!strcmp(sc, "two-forward-caps")) return case_two_forward_caps();
    if (!strcmp(sc, "optin-off")) return case_optin_off();
    if (!strcmp(sc, "optin-invalid")) return case_optin_invalid(argc, argv);
    if (!strcmp(sc, "metal-not-requested")) return case_metal_not_requested();
    if (!strcmp(sc, "observation-failure-stop"))
        return case_observation_failure_stop();
    if (!strcmp(sc, "final-scope-cleanup")) return case_final_scope_cleanup();
    if (!strcmp(sc, "e1-off-independence")) return case_e1_off_independence();
    if (!strcmp(sc, "e1-on-preservation")) return case_e1_on_preservation();
    if (!strcmp(sc, "inference-preservation")) return case_inference_preservation();
    if (!strcmp(sc, "no-stale-after-finish")) return case_no_stale_after_finish();
    if (!strcmp(sc, "privacy-identities")) return case_privacy_identities();
    fprintf(stderr, "unknown scenario: %s\n", sc);
    return 2;
}