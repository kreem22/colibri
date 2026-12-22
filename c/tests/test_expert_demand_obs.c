/* PRE-C31-12A — model-free qualification of expert_demand_obs.h.
 * Safely provisioned synthetic counts only; no model, weights, routing or
 * inference. Compile: cc -O2 -I.. test_expert_demand_obs.c -o test_expert_demand_obs
 * Deterministic output check: run twice with identical env and compare stderr. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../expert_demand_obs.h"

static int fails = 0;
#define CHECK(c, name) do { if (c) printf("PASS %s\n", name); \
    else { printf("FAIL %s\n", name); fails++; } } while (0)

static uint64_t hist_weighted_exact(void) {
    uint64_t s = 0;
    for (int b = 1; b <= 64; b++) s += (uint64_t)b * g_edo.ph[0].hist[b];
    return s;
}

int main(void) {
    /* 1. Disabled default: strict no-op */
    unsetenv("COLI_EXPERT_DEMAND_OBS");
    CHECK(!edo_on(), "disabled_by_default");
    edo_reset(); edo_call(1, 8, 8, 0, 2, 0); edo_group(1, 5, 0);
    edo_incomplete(EDO_INC_UNSUPPORTED_PATH); edo_report("should_not_emit");
    CHECK(g_edo.ph[0].calls == 0 && g_edo.overflow == 0 && g_edo.resets == 0,
          "disabled_zero_writes");

    setenv("COLI_EXPERT_DEMAND_OBS", "0", 1);
    CHECK(!edo_on(), "disabled_explicit_zero");

    /* Fresh process needed to flip env after first cached read; in-process
     * qualification uses enabled mode below. */
    setenv("COLI_EXPERT_DEMAND_OBS", "1", 1);
    g_edo_init = 1;   /* qualification hook for cached opt-in read */
    edo_reset();
    CHECK(edo_on() && g_edo.resets == 1 && g_edo.ph[0].calls == 0, "enabled_reset");

    /* 2. Exact buckets 1..64 and overflow >64; total_rows independent */
    for (int n = 1; n <= 64; n++) edo_group(E1_PHASE_PREFILL, (uint64_t)n, EDO_SHAPE_IQ2_GQ);
    edo_group(E1_PHASE_PREFILL, 65ULL, EDO_SHAPE_IQ2_GQ);
    edo_group(E1_PHASE_PREFILL, 128ULL, EDO_SHAPE_IQ2_GQ);
    uint64_t expected_rows = 0;
    for (int n = 1; n <= 64; n++) expected_rows += (uint64_t)n;
    expected_rows += 65ULL + 128ULL;
    CHECK(g_edo.ph[0].groups == 66, "group_count_1_to_64_plus_two_overflow");
    CHECK(g_edo.ph[0].total_rows == expected_rows, "exact_total_rows_with_overflow");
    CHECK(g_edo.ph[0].hist[1] == 1 && g_edo.ph[0].hist[64] == 1
          && g_edo.ph[0].hist[EDO_HIST_N - 1] == 2, "exact_and_overflow_buckets");
    CHECK(hist_weighted_exact() == expected_rows - 65ULL - 128ULL,
          "exact_histogram_conservation_independent_of_overflow");
    CHECK(g_edo.ph[0].min_group == 1 && g_edo.ph[0].max_group == 128, "group_minmax");
    CHECK(g_edo.ph[0].width_sum == 0 && g_edo.ph[1].calls == 0 && g_edo.ph[2].calls == 0,
          "phase_separation_no_crosstalk");

    /* 3. Call-level width histogram, valid/invalid pairs, empty groups */
    edo_reset();
    edo_call(E1_PHASE_PREFILL, 1, 8, 0, EDO_PATH_GROUPED_PREFILL, EDO_SHAPE_IQ2_GQ);
    edo_call(E1_PHASE_PREFILL, 64, 64 * 8, 0, EDO_PATH_GROUPED_PREFILL, EDO_SHAPE_IQ2_GQ);
    edo_call(E1_PHASE_PREFILL, 128, 128 * 8, 0, EDO_PATH_GROUPED_PREFILL, EDO_SHAPE_IQ2_GQ);
    CHECK(g_edo.ph[0].calls == 3 && g_edo.ph[0].width_sum == 193,
          "forward_width_sum_with_overflow");
    CHECK(g_edo.ph[0].width_hist[1] == 1 && g_edo.ph[0].width_hist[64] == 1
          && g_edo.ph[0].width_hist[EDO_HIST_N - 1] == 1, "forward_width_buckets");
    CHECK(g_edo.ph[0].valid_pairs == 8ULL + 64ULL * 8 + 128ULL * 8, "valid_pairs");
    CHECK(g_edo.ph[0].min_width == 1 && g_edo.ph[0].max_width == 128, "width_minmax");
    edo_empty_groups(E1_PHASE_PREFILL, 5);
    CHECK(g_edo.ph[0].empty_groups == 5, "empty_groups");
    edo_call(E1_PHASE_PREFILL, 4, 4, 4, EDO_PATH_GROUPED_PREFILL, EDO_SHAPE_IQ2_GQ);
    CHECK(g_edo.ph[0].invalid_pairs == 4, "invalid_pairs_excluded");

    /* 4. Specialized decode vs generic fallback vs verify labels */
    edo_reset();
    edo_call(E1_PHASE_DECODE, 1, 8, 0, EDO_PATH_SPEC_DECODE, EDO_SHAPE_IQ2_GQ);
    for (int k = 0; k < 8; k++) edo_group(E1_PHASE_DECODE, 1, EDO_SHAPE_IQ2_GQ);
    edo_call(E1_PHASE_DECODE, 1, 8, 0, EDO_PATH_GENERIC_DECODE_FALLBACK, EDO_SHAPE_INT8_IDOT);
    edo_group(E1_PHASE_DECODE, 2, EDO_SHAPE_INT8_IDOT);
    edo_call(E1_PHASE_VERIFY, 8, 48, 16, EDO_PATH_GROUPED_VERIFY, EDO_SHAPE_IQ2_GQ);
    edo_group(E1_PHASE_VERIFY, 6, EDO_SHAPE_IQ2_GQ);
    CHECK(g_edo.ph[1].path[EDO_PATH_SPEC_DECODE] == 1
          && g_edo.ph[1].path[EDO_PATH_GENERIC_DECODE_FALLBACK] == 1
          && g_edo.ph[2].path[EDO_PATH_GROUPED_VERIFY] == 1, "path_labels_separate");
    CHECK(g_edo.ph[1].shape[EDO_SHAPE_IQ2_GQ] == 1
          && g_edo.ph[1].shape[EDO_SHAPE_INT8_IDOT] == 1, "shape_labels_separate");
    CHECK(g_edo.ph[1].total_rows == 10 && g_edo.ph[2].total_rows == 6, "decode_verify_rows");
    CHECK(g_edo.ph[1].valid_pairs == 16 && g_edo.ph[2].invalid_pairs == 16,
          "decode_verify_pair_accounting");

    /* 5. Request reset and isolation */
    edo_reset();
    CHECK(g_edo.ph[0].calls == 0 && g_edo.ph[1].total_rows == 0
          && g_edo.ph[2].calls == 0 && g_edo.incomplete == 0, "request_reset_isolation");
    edo_call(E1_PHASE_DECODE, 1, 4, 0, EDO_PATH_SPEC_DECODE, EDO_SHAPE_IQ2_GQ);
    edo_report("qualification");

    /* 6. Incomplete observation + checked overflow */
    edo_incomplete(EDO_INC_UNSUPPORTED_PATH);
    CHECK(g_edo.incomplete == 1 && g_edo.inc[EDO_INC_UNSUPPORTED_PATH] == 1, "incomplete_flag");
    g_edo.ph[0].groups = UINT64_MAX;
    edo_group(E1_PHASE_PREFILL, 5, EDO_SHAPE_IQ2_GQ);
    CHECK(g_edo.overflow >= 1 && g_edo.ph[0].groups == UINT64_MAX, "checked_overflow_flag");
    edo_report("qualification_incomplete");

    printf(fails ? "EXPERT-DEMAND-OBS QUAL FAIL %d\n" : "EXPERT-DEMAND-OBS QUAL PASS\n", fails);
    return fails ? 1 : 0;
}
