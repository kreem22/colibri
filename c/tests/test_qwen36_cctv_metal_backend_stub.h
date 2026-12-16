#ifndef TEST_QWEN36_CCTV_METAL_BACKEND_STUB_H
#define TEST_QWEN36_CCTV_METAL_BACKEND_STUB_H

/*
 * E2.3c1-M2 — build-gated TEST-ONLY synthetic backend stub control API.
 *
 * The stub replaces the Metal backend for the model-free M2 caller
 * qualification fixtures. It NEVER touches a Metal device: no dispatch, no
 * device, no inference execution. Scripted outcomes drive the actual
 * caller-side observation helpers with representative synthetic backend
 * traces; outcomes not scripted default to a consistent refused call.
 *
 * Test-only: this header and its implementation are never part of a
 * production build (the production Makefile is untouched in M2; the M3
 * build gate remains the sole production wiring authority).
 */

#include "c30e_e1_iq2_gpu_trace.h"

/* One scripted synthetic backend call outcome. The result channel and the
 * trace channel are both supplied by the script; the caller-side translation
 * validates their consistency exactly as it must for real backend facts. */
typedef struct {
    int ret;                 /* backend return: 1 success / 0 CPU fallback */
    ColiIq2Result result;    /* fresh per-call result facts */
    ColiIq2GpuTrace trace;   /* fresh per-call trace facts */
    int trace_valid;         /* copy `trace` into the trace argument */
} stub_call_outcome;

void stub_reset(void);
/* coli_metal_init return value (default 1: ready). */
void stub_set_init_ready(int ready);
/* Queue one scripted outcome (FIFO). */
void stub_script_call(const stub_call_outcome *outcome);
/* Convenience: script one successful published GEMV command. */
void stub_script_gemv_published(int O);
/* Convenience: script one refused call (admission refusal). */
void stub_script_gemv_refused(void);
/* Per-path call counts since the last stub_reset. */
size_t stub_gemv_calls(void);
size_t stub_multi_calls(void);

#endif /* TEST_QWEN36_CCTV_METAL_BACKEND_STUB_H */