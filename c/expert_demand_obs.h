/* expert_demand_obs.h — PRE-C31-12A: smallest sufficient opt-in observer for
 * actual per-expert computational demand in qwen36.c.
 *
 * Enabled ONLY with COLI_EXPERT_DEMAND_OBS=1 in the process environment.
 * When disabled, every call site is a single predictable branch on a cached
 * int: strict no-op, zero writes, zero allocation, zero output.
 *
 * Bounded static aggregate storage (~9 KiB BSS). No allocation per expert
 * observation, no printing/file writes inside expert computational loops,
 * no prompts, tokens, weights or addresses recorded, no new thread pools,
 * locks or barriers introduced into the computational path.
 *
 * Accounting derives from moe_gq_run()'s actual valid routed token-expert
 * pairs: cnt[e+1]-cnt[e] counts only idx[r] >= 0 (padded/invalid selections
 * idx[r] < 0 are excluded). Exact group rows 1..64 plus an explicit overflow
 * bucket for >64; total_rows is maintained independently of overflow.
 *
 * Unsupported or ambiguous expert execution paths are counted as incomplete
 * observations, never attributed to the grouped kernel. */
#ifndef COLI_EXPERT_DEMAND_OBS_H
#define COLI_EXPERT_DEMAND_OBS_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "c30e_e1_iq2_accounting.h"   /* e1_phase: PREFILL=1, DECODE=2, VERIFY=3 */

#define EDO_HIST_N 66                 /* exact 1..64, index 65 = overflow >64 */
#define EDO_PATH_N 6
#define EDO_SHAPE_N 4
#define EDO_INCOMPLETE_N 4

enum {
    EDO_PATH_SPEC_DECODE = 0,          /* moe_gq_decode() succeeded (S==1) */
    EDO_PATH_GENERIC_DECODE_FALLBACK,  /* S==1, decode declined, grouped path */
    EDO_PATH_GROUPED_PREFILL,          /* S>1, q36_prefill_active() */
    EDO_PATH_GROUPED_VERIFY,           /* S>1, speculative verify */
    EDO_PATH_NODECODE_GROUPED,         /* S==1 forced into grouped path */
    EDO_PATH_UNSUPPORTED
};
enum {
    EDO_SHAPE_IQ2_GQ = 0,     /* IQ2_XXS gate/up + IQ3_XXS down grouped chain */
    EDO_SHAPE_INT8_IDOT,      /* q36_exp_i8_on() int8 idot */
    EDO_SHAPE_OTHER_GQ,       /* other grouped GQ type triple */
    EDO_SHAPE_SPEC_UNKNOWN
};
enum {
    EDO_INC_UNSUPPORTED_PATH = 0,      /* routed layer did not take use_gq */
    EDO_INC_MISSING_ROUTING,           /* xidx/xval unavailable */
    EDO_INC_BAD_PHASE,                 /* phase outside 1..3 */
    EDO_INC_BAD_WIDTH                  /* S<=0 or group count mismatch */
};

typedef struct {
    uint64_t calls, groups, empty_groups, total_rows;
    uint64_t valid_pairs, invalid_pairs;
    uint64_t width_sum, min_width, max_width;
    uint64_t min_group, max_group;
    uint64_t hist[EDO_HIST_N];         /* grouped activation count n */
    uint64_t width_hist[EDO_HIST_N];   /* forward activation width S */
    uint64_t path[EDO_PATH_N];
    uint64_t shape[EDO_SHAPE_N];
} edo_phase;

typedef struct {
    uint64_t enabled, overflow, incomplete;
    uint64_t resets, reports;
    uint64_t inc[EDO_INCOMPLETE_N];
    edo_phase ph[3];                   /* index = e1_phase - 1 */
} edo_state;

static edo_state g_edo;
static int g_edo_init = -1;

static inline int edo_on(void) {
    if (g_edo_init < 0) {
        const char *e = getenv("COLI_EXPERT_DEMAND_OBS");
        g_edo_init = (e && !strcmp(e, "1")) ? 1 : 0;
    }
    return g_edo_init;
}
static inline void edo_flag_overflow(void) {
    __sync_fetch_and_add(&g_edo.overflow, 1ULL);
}
static inline void edo_add(uint64_t *p, uint64_t v) {
    if (v > UINT64_MAX - *p) { edo_flag_overflow(); *p = UINT64_MAX; }
    else *p += v;
}
static inline void edo_bump(uint64_t *p) { edo_add(p, 1ULL); }
static inline void edo_minmax(uint64_t *lo, uint64_t *hi, uint64_t v) {
    if (!*lo || v < *lo) *lo = v;
    if (v > *hi) *hi = v;
}
static inline edo_phase *edo_get(int phase) {
    if (phase < E1_PHASE_PREFILL || phase > E1_PHASE_VERIFY) {
        __sync_fetch_and_add(&g_edo.inc[EDO_INC_BAD_PHASE], 1ULL);
        __sync_fetch_and_add(&g_edo.incomplete, 1ULL);
        return NULL;
    }
    return &g_edo.ph[phase - 1];
}

/* Per-request boundary: clears all phase aggregates (isolation). */
static inline void edo_reset(void) {
    if (!edo_on()) return;
    memset(&g_edo, 0, sizeof g_edo);
    g_edo.enabled = 1;
    g_edo.resets++;
}

/* One observation of a complete expert-call or specialized-decode call.
 * valid_pairs = count of idx[r] >= 0 over r in [0, S*K) (or [0,K) for S==1).
 * invalid_pairs = S*K - valid_pairs (padded/invalid selections). */
static inline void edo_call(int phase, int S, uint64_t valid_pairs,
                            uint64_t invalid_pairs, int path, int shape) {
    if (!edo_on()) return;
    edo_phase *p = edo_get(phase);
    if (!p) return;
    if (S <= 0 || path < 0 || path >= EDO_PATH_N || shape < 0 || shape >= EDO_SHAPE_N) {
        __sync_fetch_and_add(&g_edo.inc[EDO_INC_BAD_WIDTH], 1ULL);
        __sync_fetch_and_add(&g_edo.incomplete, 1ULL);
        return;
    }
    edo_bump(&p->calls);
    edo_add(&p->width_sum, (uint64_t)S);
    edo_bump(&p->width_hist[(S <= EDO_HIST_N - 1) ? (size_t)S : (size_t)(EDO_HIST_N - 1)]);
    edo_minmax(&p->min_width, &p->max_width, (uint64_t)S);
    edo_add(&p->valid_pairs, valid_pairs);
    edo_add(&p->invalid_pairs, invalid_pairs);
    edo_bump(&p->path[path < EDO_PATH_UNSUPPORTED ? path : EDO_PATH_UNSUPPORTED]);
    edo_bump(&p->shape[shape]);
}

/* One non-empty expert group with n grouped activation rows (n >= 1).
 * Buckets 1..64 exact; >64 goes to overflow bucket index 64.
 * total_rows is exact and independent of the overflow bucket. */
static inline void edo_group(int phase, uint64_t n, int shape) {
    if (!edo_on()) return;
    edo_phase *p = edo_get(phase);
    if (!p) return;
    if (!n) return;
    edo_bump(&p->groups);
    edo_add(&p->total_rows, n);
    edo_bump(&p->hist[(n <= EDO_HIST_N - 1) ? (size_t)n : (size_t)(EDO_HIST_N - 1)]);
    edo_minmax(&p->min_group, &p->max_group, n);
    (void)shape;
}

static inline void edo_empty_groups(int phase, uint64_t n_empty) {
    if (!edo_on() || !n_empty) return;
    edo_phase *p = edo_get(phase);
    if (p) edo_add(&p->empty_groups, n_empty);
}

static inline void edo_incomplete(int reason) {
    if (!edo_on()) return;
    if (reason >= 0 && reason < EDO_INCOMPLETE_N)
        __sync_fetch_and_add(&g_edo.inc[reason], 1ULL);
    __sync_fetch_and_add(&g_edo.incomplete, 1ULL);
}

/* Print one deterministic aggregate JSON line at a REQUEST BOUNDARY only.
 * Never called inside an expert loop. No prompts, tokens, weights or addresses. */
static inline void edo_report(const char *label) {
    if (!edo_on()) return;
    static const char *pn[3] = { "prefill", "decode", "verify" };
    fprintf(stderr, "[expert-demand-obs] {\"harness\":\"PRE-C31-12A\",\"schema\":1,"
            "\"label\":\"%s\",\"enabled\":1,\"complete\":%d,\"overflow\":%llu,"
            "\"incomplete\":%llu,\"resets\":%llu,\"reports\":%llu,"
            "\"incomplete_reasons\":[%llu,%llu,%llu,%llu]",
            label ? label : "request",
            (g_edo.overflow == 0 && g_edo.incomplete == 0) ? 1 : 0,
            (unsigned long long)g_edo.overflow, (unsigned long long)g_edo.incomplete,
            (unsigned long long)g_edo.resets, (unsigned long long)g_edo.reports,
            (unsigned long long)g_edo.inc[0], (unsigned long long)g_edo.inc[1],
            (unsigned long long)g_edo.inc[2], (unsigned long long)g_edo.inc[3]);
    for (int i = 0; i < 3; i++) {
        const edo_phase *p = &g_edo.ph[i];
        fprintf(stderr, ",\"%s\":{\"calls\":%llu,\"groups\":%llu,\"empty_groups\":%llu,"
                "\"total_rows\":%llu,\"valid_pairs\":%llu,\"invalid_pairs\":%llu,"
                "\"width_sum\":%llu,\"min_width\":%llu,\"max_width\":%llu,"
                "\"min_group\":%llu,\"max_group\":%llu,\"group_hist\":[",
                pn[i], (unsigned long long)p->calls, (unsigned long long)p->groups,
                (unsigned long long)p->empty_groups, (unsigned long long)p->total_rows,
                (unsigned long long)p->valid_pairs, (unsigned long long)p->invalid_pairs,
                (unsigned long long)p->width_sum, (unsigned long long)p->min_width,
                (unsigned long long)p->max_width, (unsigned long long)p->min_group,
                (unsigned long long)p->max_group);
        for (int b = 1; b < EDO_HIST_N; b++)
            fprintf(stderr, "%s%llu", b > 1 ? "," : "", (unsigned long long)p->hist[b]);
        fprintf(stderr, "],\"width_hist\":[");
        for (int b = 1; b < EDO_HIST_N; b++)
            fprintf(stderr, "%s%llu", b > 1 ? "," : "", (unsigned long long)p->width_hist[b]);
        fprintf(stderr, "],\"path\":[%llu,%llu,%llu,%llu,%llu,%llu],\"shape\":[%llu,%llu,%llu,%llu]}",
                (unsigned long long)p->path[0], (unsigned long long)p->path[1],
                (unsigned long long)p->path[2], (unsigned long long)p->path[3],
                (unsigned long long)p->path[4], (unsigned long long)p->path[5],
                (unsigned long long)p->shape[0], (unsigned long long)p->shape[1],
                (unsigned long long)p->shape[2], (unsigned long long)p->shape[3]);
    }
    fprintf(stderr, "}\n");
    g_edo.reports++;
}

#endif /* COLI_EXPERT_DEMAND_OBS_H */
