/*
 * E2.3c1-M2 — build-gated TEST-ONLY synthetic backend stub.
 *
 * Replaces the Metal backend for the model-free M2 caller qualification
 * fixtures. It NEVER touches a Metal device: no dispatch, no device, no
 * inference execution, no model launch. Scripted synthetic outcomes drive
 * the actual caller-side observation helpers (translation, folding,
 * settlement) with representative backend facts; unscripted calls default
 * to a consistent refused call (return 0, admission refusal).
 *
 * The stub implements exactly the backend symbols the COLI_METAL build of
 * qwen36.c references, with the frozen signatures of backend_metal.h and
 * the M1 trace ABI. Test-only; never part of a production build.
 */
#include "test_qwen36_cctv_metal_backend_stub.h"

#include <stddef.h>
#include <string.h>

#define STUB_MAX_SCRIPTED 512

static stub_call_outcome g_stub_script[STUB_MAX_SCRIPTED];
static size_t g_stub_script_count;
static size_t g_stub_script_pos;
static size_t g_stub_gemv_calls;
static size_t g_stub_multi_calls;
static int g_stub_init_ready = 1;
static uint64_t g_stub_clock = 1000;   /* synthetic monotonic stage clock */

/* Opaque owner-hold sentinel: the caller only ever passes the pointer. */
struct stub_owner_hold { int sentinel; };

void stub_reset(void) {
    g_stub_script_count = 0;
    g_stub_script_pos = 0;
    g_stub_gemv_calls = 0;
    g_stub_multi_calls = 0;
    g_stub_init_ready = 1;
    g_stub_clock = 1000;
    memset(g_stub_script, 0, sizeof g_stub_script);
}
void stub_set_init_ready(int ready) { g_stub_init_ready = ready; }
void stub_script_call(const stub_call_outcome *outcome) {
    if (g_stub_script_count < STUB_MAX_SCRIPTED)
        g_stub_script[g_stub_script_count++] = *outcome;
}
size_t stub_gemv_calls(void) { return g_stub_gemv_calls; }
size_t stub_multi_calls(void) { return g_stub_multi_calls; }

/* Pop the next scripted outcome; NULL when exhausted. */
static const stub_call_outcome *stub_pop(void) {
    if (g_stub_script_pos >= g_stub_script_count) return NULL;
    return &g_stub_script[g_stub_script_pos++];
}

/* Default refused outcome: return 0, NOT_SUBMITTED with an admission
 * refusal, fresh consistent channels. */
static void stub_default(ColiIq2Result *result, ColiIq2GpuTrace *trace,
                         uint32_t kind, uint32_t dispatch_count,
                         uint64_t covered) {
    (void)covered;
    memset(result, 0, sizeof *result);
    result->submission = COLI_IQ2_NOT_SUBMITTED;
    result->observed_terminal = COLI_IQ2_TERMINAL_UNKNOWN;
    result->effective_terminal = COLI_IQ2_TERMINAL_UNKNOWN;
    result->publication = COLI_IQ2_PUBLICATION_UNKNOWN;
    result->refusal = COLI_IQ2_REFUSAL_ADMISSION;
    result->injected = 0;
    if (trace) {
        memset(trace, 0, sizeof *trace);
        trace->version = C30E_E1_IQ2_GPU_TRACE_VERSION;
        trace->kind = kind;
        trace->submission = (uint32_t)COLI_IQ2_NOT_SUBMITTED;
        trace->dispatch_count = dispatch_count;
        trace->refusal = (uint32_t)COLI_IQ2_REFUSAL_ADMISSION;
    }
}

/* Synthesize a trace consistent with a scripted result (the real backend
 * fills both channels from the same facts at the same boundaries). */
static void stub_fill_trace(ColiIq2GpuTrace *trace,
                            const ColiIq2Result *result, uint32_t kind,
                            uint32_t dispatch_count, uint64_t covered,
                            uint32_t grid_x) {
    memset(trace, 0, sizeof *trace);
    trace->version = C30E_E1_IQ2_GPU_TRACE_VERSION;
    trace->kind = kind;
    trace->submission = (uint32_t)result->submission;
    trace->observed_terminal = (uint32_t)result->observed_terminal;
    trace->effective_terminal = (uint32_t)result->effective_terminal;
    trace->publication = (uint32_t)result->publication;
    trace->refusal = (uint32_t)result->refusal;
    trace->injected = result->injected ? 1u : 0u;
    trace->dispatch_count = dispatch_count;
    if (result->submission == COLI_IQ2_SUBMITTED) {
        /* Checked geometry and covered workload of the synthetic command;
         * uniform across MULTI dispatches. */
        trace->grid_x = grid_x ? grid_x : 1;
        trace->grid_y = 1;
        trace->grid_z = 1;
        trace->threadgroup_x = 128;
        trace->threadgroup_y = 1;
        trace->threadgroup_z = 1;
        trace->covered_units = covered;
        g_stub_clock += 10;
        trace->host_encode_ns = g_stub_clock;
        trace->host_commit_ns = g_stub_clock + 1;
        trace->host_completed_ns = g_stub_clock + 2;
    }
}

void stub_script_gemv_published(int O) {
    stub_call_outcome o;
    memset(&o, 0, sizeof o);
    o.ret = 1;
    o.result.submission = COLI_IQ2_SUBMITTED;
    o.result.observed_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    o.result.effective_terminal = COLI_IQ2_TERMINAL_COMPLETED;
    o.result.publication = COLI_IQ2_PUBLISHED;
    o.result.refusal = COLI_IQ2_REFUSAL_UNKNOWN;
    o.result.injected = 0;
    /* trace_valid stays 0: the stub synthesizes a consistent trace from the
     * result (the real backend fills both channels from the same facts).
     * The submitted command's E1 REFUSAL_UNKNOWN translates to schema NONE
     * only because the submission is SUBMITTED (the accepted
     * interpretation). */
    stub_script_call(&o);
    (void)O;
}

void stub_script_gemv_refused(void) {
    stub_call_outcome o;
    memset(&o, 0, sizeof o);
    o.ret = 0;
    stub_script_call(&o);
}

/* Shared synthetic call core. `traced` fills the trace argument when
 * non-NULL (the M1 contract: fresh state on every traced call). */
static int stub_gemv_core(float *y, const void *weights, int I, int O,
                          ColiIq2Result *result, ColiIq2GpuTrace *trace) {
    const stub_call_outcome *o;
    (void)y; (void)weights; (void)I;
    g_stub_gemv_calls++;
    if (!result) return 0;
    o = stub_pop();
    if (!o) {
        stub_default(result, trace, C30E_E1_TRACE_KIND_GEMV, 1, (uint64_t)O);
        return 0;
    }
    *result = o->result;
    if (trace) {
        if (o->trace_valid) {
            *trace = o->trace;
        } else {
            stub_fill_trace(trace, result, C30E_E1_TRACE_KIND_GEMV, 1,
                            (uint64_t)O, (uint32_t)((O + 3) / 4));
        }
    }
    return o->ret;
}

static int stub_multi_core(int batch, int count, int I, int O,
                           ColiIq2Result *result, ColiIq2GpuTrace *trace) {
    const stub_call_outcome *o;
    (void)batch; (void)I;
    g_stub_multi_calls++;
    if (!result) return 0;
    o = stub_pop();
    if (!o) {
        stub_default(result, trace, C30E_E1_TRACE_KIND_MULTI,
                     (uint32_t)count,
                     (uint64_t)count * (uint64_t)batch * (uint64_t)O);
        return 0;
    }
    *result = o->result;
    if (trace) {
        if (o->trace_valid) {
            *trace = o->trace;
        } else {
            stub_fill_trace(trace, result, C30E_E1_TRACE_KIND_MULTI,
                            (uint32_t)count,
                            (uint64_t)count * (uint64_t)batch * (uint64_t)O,
                            (uint32_t)((O + 3) / 4));
        }
    }
    return o->ret;
}

/* ---- frozen public symbols (backend_metal.h) ---- */

int coli_iq2_gemv_outcome(ColiMetalTensor **tensor, float *y,
                          const int8_t *xq, const float *dx,
                          const void *weights, int I, int O,
                          ColiMetalIq2Timing *timing, ColiIq2Result *result) {
    (void)tensor; (void)xq; (void)dx; (void)timing;
    return stub_gemv_core(y, weights, I, O, result, NULL);
}

int coli_iq2_gemv_outcome_traced(ColiMetalTensor **tensor, float *y,
                                 const int8_t *xq, const float *dx,
                                 const void *weights, int I, int O,
                                 ColiMetalIq2Timing *timing,
                                 ColiIq2Result *result,
                                 ColiIq2GpuTrace *trace) {
    (void)tensor; (void)xq; (void)dx; (void)timing;
    return stub_gemv_core(y, weights, I, O, result, trace);
}

int coli_iq2_multi_outcome(const int8_t *xq, const float *dx, int batch,
                           const void *const *weights, float *const *out,
                           int count, int I, int O, ColiIq2Result *result) {
    (void)xq; (void)dx; (void)weights; (void)out;
    return stub_multi_core(batch, count, I, O, result, NULL);
}

int coli_iq2_multi_outcome_traced(const int8_t *xq, const float *dx, int batch,
                                  const void *const *weights, float *const *out,
                                  int count, int I, int O,
                                  ColiIq2Result *result,
                                  ColiIq2GpuTrace *trace) {
    (void)xq; (void)dx; (void)weights; (void)out;
    return stub_multi_core(batch, count, I, O, result, trace);
}

int coli_metal_init(void) { return g_stub_init_ready; }
size_t coli_metal_max_buffer_length(void) { return (size_t)1 << 30; }
int coli_metal_register_checked(void *base, size_t len) {
    (void)base; (void)len;
    return 1;
}
int coli_metal_register_ranges(const ColiMetalRange *ranges, size_t count) {
    (void)ranges; (void)count;
    return 1;
}
ColiMetalOwnerHold *coli_metal_owner_hold(void *base, size_t len) {
    (void)base; (void)len;
    /* A stable non-NULL sentinel: the caller only passes the pointer back. */
    static struct stub_owner_hold hold;
    hold.sentinel = 1;
    return (ColiMetalOwnerHold *)&hold;
}
void coli_metal_owner_release(ColiMetalOwnerHold *hold) { (void)hold; }
void coli_metal_unregister(void *base) { (void)base; }