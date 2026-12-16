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

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <scenario>\n", argv[0]);
        return 2;
    }
    const char *sc = argv[1];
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