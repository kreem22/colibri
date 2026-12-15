/*
 * E2.3c1-A-R1 performance qualification campaign.
 *
 * Repeated model-free fixture executions over the actual typed constructor
 * and recorder paths. No production source is linked; the accepted recorder
 * and the adapter under qualification are the real implementations.
 *
 * Measurement boundaries (isolated so each cost is reported separately):
 *   B1 constructor + emission : caller-side clock around the typed
 *      constructor/emission workload (forward_begin, envelope_*,
 *      emit_task_state), after begin() and before finalize(). Recorder
 *      initialization and terminal drain are excluded.
 *   B2 terminal collection + drain : the single terminal recorder
 *      collection into the evidence sink (internal COLLECT_START/END).
 *   B3 sink verification : caller-side verification pass over the drained
 *      evidence events (family, record size, contiguous producer sequence).
 *   B4 finalize + shutdown : bounded retire/discard/unbind/shutdown, final
 *      snapshot and evidence assembly after the terminal drain (internal
 *      CLEANUP_START..FINAL_DONE).
 * Context (reported, not targeted): begin cost and whole-finalize cost.
 *
 * Provisional targets, fixed before measurement and NOT changed afterwards,
 * at the 805-event qualification profile (P2):
 *   B1 p95 <= 5 ms;  B2 p95 <= 5 ms.
 *
 * The 76 (P2) / 294 (P3) extra records beyond the computational plan are
 * explicitly fixture-only stand-ins for reserved capacity. They are NOT C30d
 * observations; the adapter emits no C30d event in this campaign.
 *
 * These measurements qualify isolated adapter costs only, not production
 * inference overhead.
 */
#include "c30e_cctv_capture.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

#define PERF_WARMUP_FULL 10
#define PERF_MEASURED_FULL 100
#define PERF_WARMUP_SMOKE 2
#define PERF_MEASURED_SMOKE 5
#define PERF_MAX_SAMPLES 128

#define PROFILE_MAX_TYPED 1  /* 729 events: 726 computational + 3 lifecycle */
#define PROFILE_BUDGET_805 2 /* 805 events: + 76 fixture-only stand-ins */
#define PROFILE_CAPACITY_1023 3 /* 1023 events: + 294 fixture-only stand-ins */

static uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static long rss_bytes(void) {
    struct rusage ru;
    memset(&ru, 0, sizeof(ru));
    if (getrusage(RUSAGE_SELF, &ru) != 0) return -1;
    return (long)ru.ru_maxrss; /* macOS: bytes */
}

/* Compact full supported forward: 121 tasks, 363 events. */
static int perf_full_forward(c30e_cctv_capture *ctx, uint32_t rows,
                             c30e_phase phase) {
    c30e_cctv_capture_handle f = {0};
    if (c30e_cctv_capture_forward_begin(ctx, rows, phase, &f) !=
        C30E_CCTV_CAPTURE_OK)
        return -1;
    for (uint32_t layer = 0; layer < 40; layer++) {
        c30e_cctv_capture_handle l = {0};
        if (c30e_cctv_capture_envelope_begin(ctx, f, C30E_CAPTURE_LAYER,
                                             layer, &l) !=
            C30E_CCTV_CAPTURE_OK)
            return -2;
        c30e_cctv_capture_kind op =
            (layer % 4u) == 3u ? C30E_CAPTURE_ATTENTION
                               : C30E_CAPTURE_DELTANET;
        c30e_cctv_capture_handle o = {0};
        if (c30e_cctv_capture_envelope_begin(ctx, l, op, layer, &o) !=
            C30E_CCTV_CAPTURE_OK)
            return -3;
        if (c30e_cctv_capture_envelope_end(ctx, o) !=
            C30E_CCTV_CAPTURE_OK)
            return -4;
        c30e_cctv_capture_handle m = {0};
        if (c30e_cctv_capture_envelope_begin(ctx, l, C30E_CAPTURE_MOE,
                                             layer, &m) !=
            C30E_CCTV_CAPTURE_OK)
            return -5;
        if (c30e_cctv_capture_envelope_end(ctx, m) !=
            C30E_CCTV_CAPTURE_OK)
            return -6;
        if (c30e_cctv_capture_envelope_end(ctx, l) !=
            C30E_CCTV_CAPTURE_OK)
            return -7;
    }
    if (c30e_cctv_capture_envelope_end(ctx, f) !=
        C30E_CCTV_CAPTURE_OK)
        return -8;
    return 0;
}

/* Drive one profile's event plan; returns the expected event count. */
static int perf_workload(int profile, c30e_cctv_capture *ctx,
                         size_t *expected_events) {
    if (c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED) !=
        C30E_CCTV_CAPTURE_OK)
        return -1;
    if (c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN) !=
        C30E_CCTV_CAPTURE_OK)
        return -1;
    if (perf_full_forward(ctx, 17, C30E_PHASE_PREFILL) != 0) return -2;
    if (perf_full_forward(ctx, 1, C30E_PHASE_DECODE) != 0) return -3;
    if (c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED) !=
        C30E_CCTV_CAPTURE_OK)
        return -4;
    size_t n = 2 + 363 + 363 + 1; /* 729 */
    size_t extra = 0;
    if (profile == PROFILE_BUDGET_805) extra = 76;
    else if (profile == PROFILE_CAPACITY_1023) extra = 294;
    for (size_t i = 0; i < extra; i++) {
        /* E2.3c1-A-R2 R1-F03: the typed lifecycle reservation is enforced
         * on the production interface, so the reserved-capacity stand-ins
         * use the test-only reserved-capacity mechanism. They are still
         * real recorder records over the same reserve/commit path. */
        if (c30e_cctv_capture_test_emit_reserved_stand_in(ctx) !=
            C30E_CCTV_CAPTURE_OK)
            return -5;
    }
    *expected_events = n + extra;
    return 0;
}

/* Caller-side sink verification pass (boundary B3). */
static int perf_verify_sink(const c30e_cctv_evidence *ev, size_t expected) {
    if (ev->event_count != expected) return -1;
    for (size_t i = 0; i < ev->event_count; i++) {
        if (ev->events[i].hdr.event_family != C30E_EV_TASK) return -2;
        if (ev->events[i].hdr.event_size !=
            (uint32_t)sizeof(c30e_cctv_task_event))
            return -3;
        if (ev->events[i].hdr.producer_sequence != i) return -4;
        if (ev->events[i].hdr.task_id == 0) return -5;
    }
    return 0;
}

typedef struct {
    uint64_t b1[PERF_MAX_SAMPLES];
    uint64_t b2[PERF_MAX_SAMPLES];
    uint64_t b3[PERF_MAX_SAMPLES];
    uint64_t b4[PERF_MAX_SAMPLES];
    size_t count;
} profile_samples;

static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

/* Nearest-rank percentile; samples must be sorted. */
static uint64_t percentile(const uint64_t *sorted, size_t n, uint32_t pct) {
    if (n == 0) return 0;
    size_t rank = (n * (size_t)pct + 99u) / 100u; /* ceil */
    if (rank == 0) rank = 1;
    if (rank > n) rank = n;
    return sorted[rank - 1];
}

static uint64_t median(const uint64_t *sorted, size_t n) {
    if (n == 0) return 0;
    if (n % 2 == 1) return sorted[n / 2];
    return (sorted[n / 2 - 1] + sorted[n / 2]) / 2;
}

static void report_boundary(const char *name, uint64_t *samples, size_t n,
                            int has_target, uint64_t target_ns) {
    qsort(samples, n, sizeof(*samples), cmp_u64);
    uint64_t mn = samples[0];
    uint64_t md = median(samples, n);
    uint64_t p95 = percentile(samples, n, 95);
    uint64_t mx = samples[n - 1];
    printf("%-22s n=%zu min=%" PRIu64 " median=%" PRIu64
           " p95=%" PRIu64 " max=%" PRIu64 " (ns)",
           name, n, mn, md, p95, mx);
    if (has_target) {
        int pass = p95 <= target_ns;
        printf(" target_p95<=%" PRIu64 " %s", target_ns,
               pass ? "PASS" : "FAIL");
    }
    printf("\n");
}

static int run_campaign(int smoke) {
    size_t warmup = smoke ? PERF_WARMUP_SMOKE : PERF_WARMUP_FULL;
    size_t measured = smoke ? PERF_MEASURED_SMOKE : PERF_MEASURED_FULL;
    int profiles[3] = {PROFILE_MAX_TYPED, PROFILE_BUDGET_805,
                       PROFILE_CAPACITY_1023};
    const char *names[3] = {"max-typed", "budget-805", "capacity-1023"};
    size_t expected[3] = {729, 805, 1023};
    int target_fail = 0;

    printf("perf-campaign: mode=%s warmup=%zu measured=%zu\n",
           smoke ? "smoke" : "qualification", warmup, measured);
    printf("boundary-definitions: B1=constructor+emission(caller-side, "
           "post-begin to post-workload); B2=terminal collection+drain "
           "(internal COLLECT_START..COLLECT_END); B3=sink verification "
           "(caller-side pass over drained evidence); B4=finalize+shutdown "
           "(internal CLEANUP_START..FINAL_DONE)\n");
    printf("fixture-only-disclaimer: P2 +76 and P3 +294 records beyond the "
           "726-event computational plan are fixture-only reserved-capacity "
           "stand-ins, NOT C30d observations; the adapter emits no C30d event "
           "here\n");

    long rss_before = rss_bytes();
    for (int p = 0; p < 3; p++) {
        static profile_samples samples[3];
        memset(&samples[p], 0, sizeof(samples[p]));
        c30e_cctv_capture_config cfg;
        c30e_cctv_capture_config_set_defaults(&cfg);
        cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
        cfg.ring_capacity = 1024;
        cfg.sink_capacity = 1023;

        for (size_t it = 0; it < warmup + measured; it++) {
            c30e_cctv_capture_test_reset();
            c30e_cctv_capture *ctx = NULL;
            c30e_cctv_capture_context_init(&ctx, &cfg);
            if (!ctx) { fprintf(stderr, "context init failed\n"); return 1; }
            if (c30e_cctv_capture_begin(ctx) != C30E_CCTV_CAPTURE_OK) {
                fprintf(stderr, "begin failed\n"); return 1;
            }
            uint64_t t_post_begin = now_ns();
            size_t ev_count = 0;
            if (perf_workload(profiles[p], ctx, &ev_count) != 0) {
                fprintf(stderr, "workload failed\n"); return 1;
            }
            uint64_t t_post_workload = now_ns();
            if (ev_count != expected[p]) {
                fprintf(stderr, "event count mismatch: %zu != %zu\n",
                        ev_count, expected[p]);
                return 1;
            }
            c30e_cctv_evidence *ev = NULL;
            if (c30e_cctv_capture_finalize(ctx, &ev) !=
                C30E_CCTV_CAPTURE_OK) {
                fprintf(stderr, "finalize failed\n"); return 1;
            }
            uint64_t t_post_finalize = now_ns();
            (void)t_post_finalize;
            if (perf_verify_sink(ev, expected[p]) != 0) {
                fprintf(stderr, "sink verification failed\n"); return 1;
            }
            uint64_t t_post_verify = now_ns();
            if (c30e_cctv_capture_context_destroy(&ctx) !=
                C30E_CCTV_CAPTURE_OK) {
                fprintf(stderr, "destroy failed\n"); return 1;
            }
            uint64_t t_post_destroy = now_ns();
            (void)t_post_destroy;

            if (it >= warmup) {
                size_t idx = samples[p].count;
                /* B1: constructor + emission (caller-side). */
                samples[p].b1[idx] = t_post_workload - t_post_begin;
                /* B2: terminal collection + drain (internal markers). */
                uint64_t cs = c30e_cctv_capture_test_phase_ns(
                    C30E_CAPTURE_PHASE_COLLECT_START);
                uint64_t ce = c30e_cctv_capture_test_phase_ns(
                    C30E_CAPTURE_PHASE_COLLECT_END);
                samples[p].b2[idx] = (ce > cs) ? (ce - cs) : 0;
                /* B3: sink verification (caller-side). */
                samples[p].b3[idx] = t_post_verify - t_post_finalize;
                /* B4: finalize + shutdown (internal markers). */
                uint64_t cl = c30e_cctv_capture_test_phase_ns(
                    C30E_CAPTURE_PHASE_CLEANUP_START);
                uint64_t fd = c30e_cctv_capture_test_phase_ns(
                    C30E_CAPTURE_PHASE_FINAL_DONE);
                samples[p].b4[idx] = (fd > cl) ? (fd - cl) : 0;
                samples[p].count++;
            }
            c30e_cctv_capture_evidence_release(ev);
        }
        long rss_after = rss_bytes();
        printf("\nprofile=%s events=%zu iterations=%zu rss_before=%ld "
               "rss_after=%ld\n",
               names[p], expected[p], measured, rss_before, rss_after);
        report_boundary("B1_constructor_emit", samples[p].b1,
                        samples[p].count,
                        profiles[p] == PROFILE_BUDGET_805,
                        5000000ULL);
        report_boundary("B2_terminal_drain", samples[p].b2,
                        samples[p].count,
                        profiles[p] == PROFILE_BUDGET_805,
                        5000000ULL);
        report_boundary("B3_sink_verify", samples[p].b3,
                        samples[p].count, 0, 0);
        report_boundary("B4_finalize_shutdown", samples[p].b4,
                        samples[p].count, 0, 0);
        /* Target enforcement at the 805-event qualification profile. */
        if (profiles[p] == PROFILE_BUDGET_805 && !smoke) {
            qsort(samples[p].b1, samples[p].count, sizeof(uint64_t), cmp_u64);
            qsort(samples[p].b2, samples[p].count, sizeof(uint64_t), cmp_u64);
            uint64_t b1p95 = percentile(samples[p].b1, samples[p].count, 95);
            uint64_t b2p95 = percentile(samples[p].b2, samples[p].count, 95);
            if (b1p95 > 5000000ULL) target_fail = 1;
            if (b2p95 > 5000000ULL) target_fail = 1;
        }
    }
    if (!smoke) {
        printf("\ntargets: budget-805 B1_p95<=5ms B2_p95<=5ms -> %s\n",
               target_fail ? "FAIL" : "PASS");
    }
    return target_fail ? 2 : 0;
}

int main(int argc, char **argv) {
    int smoke = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--smoke") == 0) smoke = 1;
        else {
            fprintf(stderr, "usage: %s [--smoke]\n", argv[0]);
            return 1;
        }
    }
    int rc = run_campaign(smoke);
    if (smoke) printf("perf smoke complete (correctness only)\n");
    return rc;
}
