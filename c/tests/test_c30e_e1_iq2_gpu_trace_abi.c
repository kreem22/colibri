/*
 * E2.3c1-M1: focused compile-only ABI qualification for the private IQ2
 * GPU observation trace channel.
 *
 * This translation unit is COMPILE-ONLY: it is never linked into an
 * executable and never run. No backend initialization, no Metal device,
 * no dispatch and no model launch is authorized or performed at this
 * stage (contract §5 M1 verification obligation). It proves, at compile
 * time, from both plain C and Objective-C++:
 *
 *   - the frozen E1 structure (ColiIq2Result layout and domain values are
 *     byte-compatible with the accepted baseline ABI),
 *   - the bounded typed trace structure (fixed layout, no pointers, GPU
 *     addresses, model data or raw Metal handles),
 *   - the existing outcome symbols and the new traced variants all
 *     declare consistent signatures across the C/ObjC++ boundary,
 *   - the trace header is self-contained plain C (it includes the E1
 *     result ABI, never the CCTV adapter).
 */
#include "c30e_e1_iq2_gpu_trace.h"

#include <stddef.h>

/* ---- Frozen E1 structure (baseline byte-compatibility) ------------------ */
_Static_assert(sizeof(ColiIq2Result) == 24, "E1 result size frozen");
_Static_assert(offsetof(ColiIq2Result, submission) == 0, "E1 submission off");
_Static_assert(offsetof(ColiIq2Result, observed_terminal) == 4, "E1 obs off");
_Static_assert(offsetof(ColiIq2Result, effective_terminal) == 8, "E1 eff off");
_Static_assert(offsetof(ColiIq2Result, publication) == 12, "E1 pub off");
_Static_assert(offsetof(ColiIq2Result, refusal) == 16, "E1 refusal off");
_Static_assert(offsetof(ColiIq2Result, injected) == 20, "E1 injected off");
_Static_assert(COLI_IQ2_SUBMISSION_UNKNOWN == 0 && COLI_IQ2_NOT_SUBMITTED == 1 &&
               COLI_IQ2_SUBMITTED == 2, "E1 submission domain frozen");
_Static_assert(COLI_IQ2_TERMINAL_UNKNOWN == 0 && COLI_IQ2_TERMINAL_COMPLETED == 1 &&
               COLI_IQ2_TERMINAL_ERROR == 2 && COLI_IQ2_TERMINAL_OTHER == 3,
               "E1 terminal domain frozen");
_Static_assert(COLI_IQ2_PUBLICATION_UNKNOWN == 0 && COLI_IQ2_PUBLISHED == 1 &&
               COLI_IQ2_NOT_PUBLISHED == 2, "E1 publication domain frozen");
_Static_assert(COLI_IQ2_REFUSAL_UNKNOWN == 0 && COLI_IQ2_REFUSAL_ADMISSION == 1 &&
               COLI_IQ2_REFUSAL_ARGUMENT == 2 && COLI_IQ2_REFUSAL_RESOLVE == 3 &&
               COLI_IQ2_REFUSAL_RESOURCE == 4 && COLI_IQ2_REFUSAL_ENCODE == 5 &&
               COLI_IQ2_REFUSAL_TEST_INJECTED == 6,
               "E1 refusal domain frozen (TEST_INJECTED = 6)");

/* ---- Bounded typed trace structure -------------------------------------- */
_Static_assert(sizeof(ColiIq2GpuTrace) == 96, "trace bounded size");
_Static_assert(offsetof(ColiIq2GpuTrace, version) == 0, "trace version off");
_Static_assert(offsetof(ColiIq2GpuTrace, kind) == 4, "trace kind off");
_Static_assert(offsetof(ColiIq2GpuTrace, submission) == 8, "trace submission off");
_Static_assert(offsetof(ColiIq2GpuTrace, observed_terminal) == 12, "trace obs off");
_Static_assert(offsetof(ColiIq2GpuTrace, effective_terminal) == 16, "trace eff off");
_Static_assert(offsetof(ColiIq2GpuTrace, publication) == 20, "trace pub off");
_Static_assert(offsetof(ColiIq2GpuTrace, refusal) == 24, "trace refusal off");
_Static_assert(offsetof(ColiIq2GpuTrace, injected) == 28, "trace injected off");
_Static_assert(offsetof(ColiIq2GpuTrace, dispatch_count) == 32, "trace dispatch off");
_Static_assert(offsetof(ColiIq2GpuTrace, grid_x) == 36, "trace grid_x off");
_Static_assert(offsetof(ColiIq2GpuTrace, grid_y) == 40, "trace grid_y off");
_Static_assert(offsetof(ColiIq2GpuTrace, grid_z) == 44, "trace grid_z off");
_Static_assert(offsetof(ColiIq2GpuTrace, threadgroup_x) == 48, "trace tg_x off");
_Static_assert(offsetof(ColiIq2GpuTrace, threadgroup_y) == 52, "trace tg_y off");
_Static_assert(offsetof(ColiIq2GpuTrace, threadgroup_z) == 56, "trace tg_z off");
_Static_assert(offsetof(ColiIq2GpuTrace, covered_units) == 64, "trace units off");
_Static_assert(offsetof(ColiIq2GpuTrace, host_encode_ns) == 72, "trace enc off");
_Static_assert(offsetof(ColiIq2GpuTrace, host_commit_ns) == 80, "trace commit off");
_Static_assert(offsetof(ColiIq2GpuTrace, host_completed_ns) == 88, "trace done off");
_Static_assert(C30E_E1_IQ2_GPU_TRACE_VERSION == 1u, "trace version value");
_Static_assert(C30E_E1_TRACE_KIND_GEMV == 1u && C30E_E1_TRACE_KIND_GEMM == 2u &&
               C30E_E1_TRACE_KIND_MULTI == 3u, "trace kind domain");
/* The trace carries only bounded typed facts: every field is uint32_t or
 * uint64_t (no pointer member exists in the structure). */
_Static_assert(sizeof(((ColiIq2GpuTrace *)0)->version) == 4, "typed field");
_Static_assert(sizeof(((ColiIq2GpuTrace *)0)->covered_units) == 8, "typed field");

/* ---- Symbol/declaration compatibility (compile-only references) --------- */
/* The existing accepted symbols keep their exact declared signatures. */
static int (*const volatile e1_gemv)(ColiMetalTensor **, float *,
                                     const int8_t *, const float *,
                                     const void *, int, int,
                                     ColiMetalIq2Timing *, ColiIq2Result *)
    = &coli_iq2_gemv_outcome;
static int (*const volatile e1_gemm)(ColiMetalTensor **, float *,
                                     const int8_t *, const float *,
                                     const void *, int, int, int,
                                     ColiIq2Result *)
    = &coli_iq2_gemm_outcome;
static int (*const volatile e1_multi)(const int8_t *, const float *, int,
                                      const void *const *, float *const *,
                                      int, int, int, ColiIq2Result *)
    = &coli_iq2_multi_outcome;
/* The new traced variants declare consistent signatures (same arguments
 * plus the trace pointer). */
static int (*const volatile tr_gemv)(ColiMetalTensor **, float *,
                                     const int8_t *, const float *,
                                     const void *, int, int,
                                     ColiMetalIq2Timing *, ColiIq2Result *,
                                     ColiIq2GpuTrace *)
    = &coli_iq2_gemv_outcome_traced;
static int (*const volatile tr_gemm)(ColiMetalTensor **, float *,
                                     const int8_t *, const float *,
                                     const void *, int, int, int,
                                     ColiIq2Result *, ColiIq2GpuTrace *)
    = &coli_iq2_gemm_outcome_traced;
static int (*const volatile tr_multi)(const int8_t *, const float *, int,
                                      const void *const *, float *const *,
                                      int, int, int, ColiIq2Result *,
                                      ColiIq2GpuTrace *)
    = &coli_iq2_multi_outcome_traced;

/* Typed-field usability (compile-only; never executed). */
static void trace_field_usage(ColiIq2GpuTrace *t) {
    t->version = C30E_E1_IQ2_GPU_TRACE_VERSION;
    t->kind = C30E_E1_TRACE_KIND_MULTI;
    t->submission = (uint32_t)COLI_IQ2_SUBMITTED;
    t->observed_terminal = (uint32_t)COLI_IQ2_TERMINAL_COMPLETED;
    t->effective_terminal = (uint32_t)COLI_IQ2_TERMINAL_COMPLETED;
    t->publication = (uint32_t)COLI_IQ2_PUBLISHED;
    t->refusal = (uint32_t)COLI_IQ2_REFUSAL_UNKNOWN;
    t->injected = 0;
    t->dispatch_count = 2;
    t->grid_x = 1; t->grid_y = 1; t->grid_z = 1;
    t->threadgroup_x = 128; t->threadgroup_y = 1; t->threadgroup_z = 1;
    t->covered_units = 100;
    t->host_encode_ns = 0;   /* explicitly unavailable */
    t->host_commit_ns = 0;
    t->host_completed_ns = 0;
}

/* Compile-only unit: never linked, never run. */
int main(void) {
    ColiIq2GpuTrace t;
    trace_field_usage(&t);
    return (int)(e1_gemv == 0) + (int)(e1_gemm == 0) + (int)(e1_multi == 0) +
           (int)(tr_gemv == 0) + (int)(tr_gemm == 0) + (int)(tr_multi == 0);
}