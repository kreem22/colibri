#ifndef C30E_E1_IQ2_GPU_TRACE_H
#define C30E_E1_IQ2_GPU_TRACE_H

/*
 * E2.3c1-M1: private synchronous IQ2_XXS GPU observation trace ABI.
 *
 * Plain C; includable from both C and Objective-C++ translation units.
 * Bounded typed facts only: no pointers, GPU addresses, model data or
 * raw Metal handles ever enter this ABI. This header never includes or
 * references the CCTV adapter; backend code does not import or invoke
 * the adapter, and the adapter does not include this header — the M2
 * caller installation performs the explicit E1↔CCTV translation at the
 * folding boundary (contract §0.2/§2.4).
 *
 * Lifecycle and thread model: exactly like the accepted ColiIq2Result
 * channel — caller-stack fixed-size, written fresh by every traced call
 * on the submitting thread, observed there; not a thread-local "last
 * status". Every traced call initializes fresh state on entry, so no
 * stale facts survive early returns or successive calls. A NULL trace
 * pointer incurs zero additional clock reads and zero observation
 * overhead: the existing outcome symbols delegate with trace=NULL and
 * preserve the accepted behavior exactly (contract §4 noninterference).
 *
 * Boundary placement (contract §1.2): facts are recorded only at the
 * actual execution boundaries — admission/refusal, successful encoding
 * (endEncoding), the actual command-buffer commit, the observed terminal
 * after the existing completion wait, the effective terminal outcome,
 * and the actual output publication after the successful output copy.
 * Requested work is never reported as successfully published work:
 * publication is set only by the actual completed output copy, and the
 * submission flag only by the actual commit.
 *
 * Clock domain (contract §0.5, binding clock decision): host-stage
 * timestamps are checked CLOCK_MONOTONIC host-nanosecond observations —
 * the same clock domain as the adapter's checked observation clock —
 * read only when the trace pointer is non-NULL. They are NOT the
 * backend mnow() (mach_absolute_time timebase) origin and must never be
 * treated as interchangeable with it; no unqualified clock correlation
 * is reported. A missing or failed observation remains 0 (explicitly
 * unavailable), never a fabricated value. No GPU device execution
 * interval, SCHEDULED state or device-side duration is reported.
 *
 * Terminal semantics (contract §0.2/§0R.1): observed_terminal is the
 * actual command-buffer status after the existing wait; effective_terminal
 * is the folded outcome. A DIRECT observed completion or error is never
 * derived from a contradictory effective terminal, and completion is
 * never manufactured from an effective result. The injected flag is the
 * fixture-only lifetime-test domain (observed Completed + effective Error
 * under the terminal-test gate); it is never a production outcome, and
 * the CCTV adapter rejects production injection facts (its build-gated
 * carrier is the sole fixture exception).
 */

#include "c30e_e1_iq2_result.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Trace ABI version carried by every fresh trace state. */
#define C30E_E1_IQ2_GPU_TRACE_VERSION 1u

/* Command-kind domain (trace-specific). The M2 caller performs the
 * explicit translation to the CCTV allowlisted command kinds; numeric
 * values are not assumed identical across ABIs. */
enum {
    C30E_E1_TRACE_KIND_GEMV  = 1u,
    C30E_E1_TRACE_KIND_GEMM  = 2u,
    C30E_E1_TRACE_KIND_MULTI = 3u
};

/* One synchronous IQ2_XXS command observation.
 *
 * Domain mirrors (explicit typed values; the E1↔CCTV translation is the
 * caller's responsibility — e.g. E1 ColiIq2Refusal::TEST_INJECTED = 6
 * versus schema C30E_GPU_REFUSAL_TEST_INJECTED = 7, and an E1 unknown
 * refusal translates to schema NONE only when submission is SUBMITTED):
 *   submission         — ColiIq2Submission (0 unknown, 1 not-submitted,
 *                        2 submitted)
 *   observed_terminal  — ColiIq2Terminal (0 unknown, 1 completed,
 *                        2 error, 3 other)
 *   effective_terminal — ColiIq2Terminal (same domain)
 *   publication        — ColiIq2Publication (0 unknown, 1 published,
 *                        2 not-published)
 *   refusal            — ColiIq2Refusal (0 unknown, 1 admission,
 *                        2 argument, 3 resolve, 4 resource, 5 encode,
 *                        6 test-injected [fixture-only])
 *   injected           — fixture-only injection flag (0/1)
 *
 * dispatch_count is the actual dispatch multiplicity of the checked
 * workload (GEMV/GEMM: 1; MULTI: count, 1..512). grid_x/y/z and
 * threadgroup_x/y/z are the checked per-dispatch geometry actually
 * encoded (uniform across MULTI dispatches). covered_units is the actual
 * covered output-unit count of the checked workload in E1 unit semantics
 * (GEMV: O; GEMM: batch*O; MULTI: count*batch*O); it describes the
 * workload and is never a publication claim.
 *
 * host_encode_ns / host_commit_ns / host_completed_ns are checked
 * CLOCK_MONOTONIC host-nanosecond observations at the successful-encoding,
 * actual-commit and post-wait observed-terminal boundaries; 0 means
 * explicitly unavailable, never a zero duration. */
typedef struct {
    uint32_t version;            /* C30E_E1_IQ2_GPU_TRACE_VERSION */
    uint32_t kind;               /* C30E_E1_TRACE_KIND_* */
    uint32_t submission;         /* E1 submission domain (0..2) */
    uint32_t observed_terminal;  /* E1 terminal domain (0..3) */
    uint32_t effective_terminal; /* E1 terminal domain (0..3) */
    uint32_t publication;        /* E1 publication domain (0..2) */
    uint32_t refusal;            /* E1 refusal domain (0..6) */
    uint32_t injected;           /* fixture-only injection flag (0/1) */
    uint32_t dispatch_count;     /* actual dispatch multiplicity */
    uint32_t grid_x, grid_y, grid_z;
    uint32_t threadgroup_x, threadgroup_y, threadgroup_z;
    uint64_t covered_units;      /* checked-workload output units (E1) */
    /* Checked CLOCK_MONOTONIC host-nanosecond observations (§0.5);
     * 0 = explicitly unavailable. */
    uint64_t host_encode_ns;     /* successful encoding (endEncoding) */
    uint64_t host_commit_ns;     /* actual command-buffer commit */
    uint64_t host_completed_ns;  /* post-wait observed terminal boundary */
} ColiIq2GpuTrace;

/* Optional traced variants of the three synchronous IQ2_XXS outcome
 * paths. Identical arguments and return values to the accepted symbols,
 * plus the fresh-per-call trace observation pointer (NULL: the accepted
 * behavior exactly, zero additional clock reads). The existing symbols
 * coli_iq2_gemv_outcome / coli_iq2_gemm_outcome / coli_iq2_multi_outcome
 * remain byte-compatible and delegate with trace=NULL. */
int coli_iq2_gemv_outcome_traced(ColiMetalTensor **tensor, float *y,
                                 const int8_t *xq, const float *dx,
                                 const void *weights, int I, int O,
                                 ColiMetalIq2Timing *timing,
                                 ColiIq2Result *result,
                                 ColiIq2GpuTrace *trace);
int coli_iq2_gemm_outcome_traced(ColiMetalTensor **tensor, float *y,
                                 const int8_t *xq, const float *dx,
                                 const void *weights, int batch, int I, int O,
                                 ColiIq2Result *result,
                                 ColiIq2GpuTrace *trace);
int coli_iq2_multi_outcome_traced(const int8_t *xq, const float *dx, int batch,
                                  const void *const *weights, float *const *out,
                                  int count, int I, int O,
                                  ColiIq2Result *result,
                                  ColiIq2GpuTrace *trace);

#ifdef __cplusplus
}
#endif

#endif /* C30E_E1_IQ2_GPU_TRACE_H */