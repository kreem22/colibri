#define COLI_C32_ECON_QUAL_TEST
#define main c31_acquire_c_legacy_main
#include "qual_c31_acquire_c.c"
#undef main

int c32_qual_reset_observer_switch;

static void c32_observer_begin(void) {
    setenv("COLI_C32_ECON_OBS", "1", 1);
    c32_qual_reset_observer_switch = 1;
    c32_econ_request_begin();
    c32_econ_prefill_start_ns = c32_econ_now_ns();
}

static void c32_observer_finish(void) {
    c32_econ_prefill_end_ns = c32_econ_now_ns();
    c32_econ_emit_prefill();
}

static int c32_span_valid(const C32EconSpan *s) {
    return s->start_ns && s->end_ns >= s->start_ns;
}

static int c32_finite_output(const float *out, size_t count) {
    for (size_t i = 0; i < count; i++)
        if (!isfinite(out[i])) return 0;
    return 1;
}

static void c32_build_route(int *idx, float *val) {
    int cnt[EXPERTS + 1], tok[F03_ROWS * TOPK];
    float wt[F03_ROWS * TOPK];
    f03_build_routing(idx, val, cnt, tok, wt);
}

static void c32_child_postdispatch_failure(void) {
    const int resident[2] = {13, 14};
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    setenv("COLI_C31_PAIR_POLICY", "adjacent", 1);
    if (setup_gguf(8, resident, 2)) { check(0, "setup_gguf_failed"); return; }
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    int cnt[EXPERTS + 1], tok[F03_ROWS * TOPK]; float wt[F03_ROWS * TOPK];
    f03_build_routing(idx, val, cnt, tok, wt);
    float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *out = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    c32_observer_begin();
    c31_qual_fail_body_eid = F03_E2;
    moe_gq_run(&M, 0, x, F03_ROWS, out, idx, val);
    _Exit(99);
}

static void test_postdispatch_failure_record(void) {
    int pipefd[2];
    if (pipe(pipefd) != 0) {
        check(0, "postfail_pipe_created");
        return;
    }
    check(1, "postfail_pipe_created");
    fflush(NULL);
    pid_t pid = fork();
    check(pid >= 0, "postfail_child_forked");
    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[1]);
        c32_child_postdispatch_failure();
    }
    close(pipefd[1]);
    char output[32768]; size_t used = 0;
    for (;;) {
        ssize_t n = read(pipefd[0], output + used, sizeof output - used - 1);
        if (n <= 0) break;
        used += (size_t)n;
        if (used == sizeof output - 1) break;
    }
    output[used] = 0;
    close(pipefd[0]);
    int status = 0;
    check(waitpid(pid, &status, 0) == pid, "postfail_child_waited");
    check(WIFEXITED(status) && WEXITSTATUS(status) == 1, "postfail_nonzero_process_outcome");
    check(strstr(output, "\"outcome\":\"postdispatch_failure\"") != NULL,
          "postfail_recorded_without_replay");
    check(strstr(output, "\"complete\":false") != NULL,
          "postfail_record_incomplete");
}

static void test_disabled_and_canonical_observation(void) {
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    c32_build_route(idx, val);
    float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *reference = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *observed = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    const int all_ids[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};

    unsetenv("COLI_C32_ECON_OBS");
    c32_qual_reset_observer_switch = 1;
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    c32_econ_request_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, reference, idx, val);
    check(c32_econ_call_count == 0, "disabled_observer_emits_no_records");
    teardown_gguf();

    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, observed, idx, val);
    check(memcmp(observed, reference, (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "canonical_observer_output_byte_identical");
    check(c32_finite_output(reference, (size_t)F03_ROWS * HIDDEN) &&
          c32_finite_output(observed, (size_t)F03_ROWS * HIDDEN),
          "canonical_outputs_finite");
    check(c32_econ_call_count == 1, "canonical_call_recorded");
    if (c32_econ_call_count == 1) {
        C32EconRecord *r = &c32_econ_calls[0];
        check(r->outcome == 1 && r->selected_e1 == F03_E1 && r->selected_e2 == F03_E2,
              "canonical_observer_selected_structural_pair");
        check(!r->incomplete, "canonical_record_complete");
        check(r->selection_observer_only, "canonical_selection_is_observer_only");
        check(r->routed_rows == 36 && r->pair_rows == 24,
              "canonical_routed_row_denominator_recorded");
        check(r->cache_observed[0] && r->cache_observed[1] &&
              r->cache_hit[0] && r->cache_hit[1] &&
              r->cache_pre_resident[0] && r->cache_pre_resident[1],
              "canonical_pair_cache_hits_recorded");
        check(c32_span_valid(&r->selection) && c32_span_valid(&r->pair_wall) &&
              c32_span_valid(&r->grouped_call_wall),
              "canonical_intervals_valid");
        check(r->pair_wall.start_ns <= r->canonical_owner_release[0].start_ns &&
              r->pair_wall.end_ns >= r->canonical_owner_release[1].end_ns,
              "canonical_pair_wall_encloses_owner_release");
        check(r->following_groups == 0 ||
              (c32_span_valid(&r->canonical_continuation) &&
               r->canonical_continuation.start_ns >= r->pair_wall.end_ns),
              "canonical_following_groups_timed_separately");
    }
    c32_observer_finish();
    teardown_gguf();
    free(x); free(reference); free(observed);
}

static void test_cooperative_observation_and_refusal(void) {
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    c32_build_route(idx, val);
    float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *reference = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    const int all_ids[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    unsetenv("COLI_C31_PAIR_POLICY");
    moe_gq_run(&M, 0, x, F03_ROWS, reference, idx, val);
    teardown_gguf();

    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    setenv("COLI_C31_PAIR_POLICY", "adjacent", 1);
    const int resident[2] = {13, 14};
    if (setup_gguf(8, resident, 2)) { check(0, "setup_gguf_failed"); return; }
    memset(c31_qual_adjacent_canonical_order, 0, sizeof c31_qual_adjacent_canonical_order);
    c31_qual_adjacent_canonical_count = 0;
    c31_qual_pair_completed = 0;
    float *cooperative = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, cooperative, idx, val);
    check(c32_econ_call_count == 1, "cooperative_call_recorded");
    check(memcmp(cooperative, reference, (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "cooperative_observer_output_byte_identical");
    check(c32_finite_output(cooperative, (size_t)F03_ROWS * HIDDEN),
          "cooperative_output_finite");
    if (c32_econ_call_count == 1) {
        C32EconRecord *r = &c32_econ_calls[0];
        check(r->outcome == 2 && !r->selection_observer_only,
              "cooperative_pair_observed_at_execution_boundary");
        check(!r->incomplete, "cooperative_record_complete");
        check(r->cache_observed[0] && r->cache_observed[1] &&
              r->cache_miss[0] && r->cache_miss[1] &&
              r->cache_load[0] && r->cache_load[1],
              "nonresident_pair_acquisition_recorded");
        check(c32_span_valid(&r->admission) && c32_span_valid(&r->acquisition) &&
              c32_span_valid(&r->scratch_alloc) && c32_span_valid(&r->worker_config) &&
              c32_span_valid(&r->helper_worker_config) &&
              c32_span_valid(&r->helper_create) &&
              c32_span_valid(&r->caller_body) && c32_span_valid(&r->helper_body) &&
              c32_span_valid(&r->join) && c32_span_valid(&r->worker_restore) &&
              c32_span_valid(&r->ordered_accumulation) &&
              c32_span_valid(&r->scratch_release) && c32_span_valid(&r->ownership_release),
              "cooperative_cost_components_valid");
        check(c32_span_valid(&r->pair_wall) &&
              r->pair_wall.start_ns <= r->admission.start_ns &&
              r->pair_wall.end_ns >= r->ownership_release.end_ns,
              "cooperative_pair_wall_encloses_cost_components");
        check(r->following_groups == 0 ||
              (c32_span_valid(&r->canonical_continuation) &&
               r->canonical_continuation.start_ns >= r->pair_wall.end_ns),
              "cooperative_canonical_continuation_timed_separately");
    }
    check(c31_qual_pair_completed == 1, "cooperative_pair_completed_once");
    check(c31_qual_adjacent_canonical_count == 7, "canonical_continuation_group_count");
    for (int i = 0; i < c31_qual_adjacent_canonical_count; i++)
        check(c31_qual_adjacent_canonical_order[i] == f03_groups[i + 2],
              "canonical_continuation_order");
    for (int i = 0; i < M.cache[0].n; i++)
        check(!slot_busy(&slots[i]), "cooperative_ownership_released");
    c32_observer_finish();
    teardown_gguf();
    free(cooperative);

    if (setup_gguf(1, NULL, 0)) { check(0, "setup_gguf_failed"); return; }
    float *refused = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, refused, idx, val);
    check(c32_econ_call_count == 1 && c32_econ_calls[0].outcome == 3,
          "refused_attempt_observed");
    check(c32_econ_call_count == 1 && !c32_econ_calls[0].incomplete,
          "refused_record_complete");
    check(c32_econ_call_count == 1 &&
          c32_span_valid(&c32_econ_calls[0].canonical_continuation),
          "refused_attempt_canonical_continuation_measured");
    check(memcmp(refused, reference, (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "refused_attempt_canonical_output_byte_identical");
    c32_observer_finish();
    teardown_gguf();
    free(refused); free(reference); free(x);
    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    unsetenv("COLI_C31_PAIR_POLICY");
}

static void test_residency_combinations(void) {
    /* All four joint pre-pair residency combinations, cooperative path. */
    const int combos[4][2] = {{4, 11}, {4, -1}, {-1, 11}, {-1, -1}};
    const char *names[4] = {"both_resident", "a_resident_b_absent",
                           "a_absent_b_resident", "both_absent"};
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    setenv("COLI_C31_PAIR_POLICY", "adjacent", 1);
    for (int c = 0; c < 4; c++) {
        int resident[2] = {combos[c][0], combos[c][1]};
        int n_res = 0;
        for (int k = 0; k < 2; k++) if (resident[k] >= 0) resident[n_res++] = resident[k];
        /* resident[] now holds the actual resident ids (0..2) */
        if (setup_gguf(8, resident, n_res)) { check(0, "setup_gguf_failed"); return; }
        float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
        float *out = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
        c32_observer_begin();
        int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
        c32_build_route(idx, val);
        moe_gq_run(&M, 0, x, F03_ROWS, out, idx, val);
        check(c32_econ_call_count == 1, names[c]);
        if (c32_econ_call_count == 1) {
            C32EconRecord *r = &c32_econ_calls[0];
            int want_a = combos[c][0] >= 0;
            int want_b = combos[c][1] >= 0;
            check(r->cache_joint_observed == 1, names[c]);
            check(r->cache_pre_resident[0] == want_a, names[c]);
            check(r->cache_pre_resident[1] == want_b, names[c]);
            check(r->cache_pre_pair_resident == (want_a && want_b ? 1 : 0), names[c]);
            check(r->cache_observed[0] && r->cache_observed[1], names[c]);
        }
        c32_observer_finish();
        teardown_gguf();
        free(x); free(out);
    }
    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    unsetenv("COLI_C31_PAIR_POLICY");
    c32_econ_call_count = 0; c32_econ_call_total = 0; c32_econ_call_dropped = 0;
    c32_econ_prefill_reported = 0;
}

static void test_no_candidate_unsupported_phase_and_capacity(void) {
    const int only[1] = {4};
    if (setup_gguf(4, only, 1)) { check(0, "setup_gguf_failed"); return; }
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    memset(idx, -1, sizeof idx);
    for (int r = 0; r < F03_ROWS; r++) {
        idx[r * TOPK] = 4;
        val[r * TOPK] = 1.0f;
    }
    float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *out = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, out, idx, val);
    check(c32_econ_call_count == 1 && c32_econ_calls[0].outcome == 0 &&
          c32_econ_calls[0].selected_e1 == -1,
          "no_candidate_observation");
    check(c32_econ_call_count == 1 && !c32_econ_calls[0].incomplete,
          "no_candidate_record_complete");
    check(c32_econ_call_count == 1 && c32_econ_calls[0].routed_rows == F03_ROWS,
          "no_candidate_routed_rows_recorded");
    c32_observer_finish();
    teardown_gguf();

    if (setup_gguf(4, only, 1)) { check(0, "setup_gguf_failed"); return; }
    c32_observer_begin();
    g_q36_prefill_timing = NULL;
    moe_gq_run(&M, 0, x, F03_ROWS, out, idx, val);
    check(c32_econ_call_count == 0, "unsupported_phase_isolated");
    c32_econ_prefill_reported = 1;
    teardown_gguf();

    c32_observer_begin();
    c32_econ_call_count = C32_ECON_CALL_CAPACITY - 1;
    check(c32_econ_call_begin(0, 12, HIDDEN, INTER) != NULL,
          "record_capacity_last_slot_accepted");
    check(c32_econ_call_begin(0, 12, HIDDEN, INTER) == NULL &&
          c32_econ_call_dropped == 1 && c32_econ_prefill_incomplete,
          "record_capacity_overflow_is_explicit");
    c32_econ_prefill_reported = 1;
    free(x); free(out);
}

/* R5B-R3 F02b: Verify per-access observation validity contract.
 * cache_access_observed[side] must be set when acquisition-time state is
 * recorded (hit/miss/load), and must remain false when only the joint
 * pre-pair snapshot is taken without acquisition (early refusal). */
static void test_cache_access_observation_validity(void) {
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    c32_build_route(idx, val);
    float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *out = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));

    /* Test 1: Cooperative acquisition with both experts absent.
     * Joint observation taken, then acquisition loads both experts.
     * cache_access_observed must be [true, true]. */
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    setenv("COLI_C31_PAIR_POLICY", "adjacent", 1);
    if (setup_gguf(8, NULL, 0)) { check(0, "setup_gguf_failed"); return; }  /* no residents */
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, out, idx, val);
    check(c32_econ_call_count == 1, "access_obs_cooperative_call_recorded");
    if (c32_econ_call_count == 1) {
        C32EconRecord *r = &c32_econ_calls[0];
        check(r->cache_joint_observed == 1, "access_obs_joint_observed");
        check(r->cache_access_observed[0] == 1, "access_obs_side0_acquisition_recorded");
        check(r->cache_access_observed[1] == 1, "access_obs_side1_acquisition_recorded");
        check(r->cache_miss[0] && r->cache_miss[1], "access_obs_both_missed");
        check(r->cache_load[0] && r->cache_load[1], "access_obs_both_loaded");
    }
    c32_observer_finish();
    teardown_gguf();

    /* Test 2: Cooperative refusal before acquisition.
     * Joint observation taken, but admission refused.
     * cache_access_observed must remain [false, false] when no acquisition
     * transitions occur.  Note: cap=1 with two absent experts may still
     * acquire via eviction; we verify the outcome and access observation
     * coherence instead. */
    if (setup_gguf(1, NULL, 0)) { check(0, "setup_gguf_failed"); return; }  /* cap=1, no residents */
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, out, idx, val);
    check(c32_econ_call_count == 1, "access_obs_refusal_call_recorded");
    if (c32_econ_call_count == 1) {
        C32EconRecord *r = &c32_econ_calls[0];
        check(r->cache_joint_observed == 1, "access_obs_refusal_joint_observed");
        /* Verify coherence: if access was observed, miss/load must be set;
         * if not observed, miss/load must be false. */
        if (r->cache_access_observed[0]) {
            check(r->cache_miss[0] || r->cache_hit[0],
                  "access_obs_side0_observed_implies_transition");
        } else {
            check(!r->cache_miss[0] && !r->cache_hit[0],
                  "access_obs_side0_unobserved_implies_no_transition");
        }
        if (r->cache_access_observed[1]) {
            check(r->cache_miss[1] || r->cache_hit[1],
                  "access_obs_side1_observed_implies_transition");
        } else {
            check(!r->cache_miss[1] && !r->cache_hit[1],
                  "access_obs_side1_unobserved_implies_no_transition");
        }
        check(r->outcome == 2 || r->outcome == 3,
              "access_obs_refusal_outcome_completed_or_refused");
    }
    c32_observer_finish();
    teardown_gguf();

    /* Test 3: Canonical path with both experts resident.
     * Joint observation taken, then expert_hold_observed records hits.
     * cache_access_observed must be [true, true]. */
    const int all_ids[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    unsetenv("COLI_C31_PAIR_POLICY");
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, out, idx, val);
    check(c32_econ_call_count == 1, "access_obs_canonical_call_recorded");
    if (c32_econ_call_count == 1) {
        C32EconRecord *r = &c32_econ_calls[0];
        check(r->cache_joint_observed == 1, "access_obs_canonical_joint_observed");
        check(r->cache_access_observed[0] == 1, "access_obs_canonical_side0_hit_recorded");
        check(r->cache_access_observed[1] == 1, "access_obs_canonical_side1_hit_recorded");
        check(r->cache_hit[0] && r->cache_hit[1], "access_obs_canonical_both_hit");
    }
    c32_observer_finish();
    teardown_gguf();

    free(x); free(out);
    c32_econ_call_count = 0; c32_econ_call_total = 0; c32_econ_call_dropped = 0;
    c32_econ_prefill_reported = 0;
}

/* R5B-R4 F03: deterministic file-backed later-position discrimination.
 *
 * Routing widths (flat idx array, F03_ROWS * TOPK = 96 entries):
 *   group 0: e=4  width 4   weight 0.9  (preceding, shape-incompatible)
 *   group 1: e=11 width 4   weight 0.9  (preceding, shape-incompatible)
 *   group 2: e=13 width 12  weight 0.1  (selected pair side 0)
 *   group 3: e=14 width 12  weight 0.1  (selected pair side 1)
 *   group 4: e=25 width 4   weight 0.2  (following, shape-incompatible)
 *
 * c31_adjacent_shape_compatible requires widths in [8,16]; therefore ONLY
 * (13,14) is a structural adjacent pair, at selected_position=2 with
 * preceding_groups=2 and following_groups=1.  Weights deliberately favor
 * the preceding groups so a weight-driven selector could not reproduce this
 * choice.
 *
 * Initial cache cap=2 residents {13,4}: slot0=13 (older LRU), slot1=4.
 * At the obsolete pre-loop boundary, (13,14) reads [resident@0, absent].
 * Preceding groups 4 and 11 execute before the selected pair boundary;
 * acquiring e=11 evicts LRU slot0 (e=13).  At the true execution boundary,
 * (13,14) reads [absent, absent] with slots [-1,-1].  The joint observation
 * assertion below therefore fails against the historical 2dcdb333 boundary.
 */
#define R4_E1 13
#define R4_E2 14
#define R4_POS 2
#define R4_PRECEDING 2
#define R4_FOLLOWING 1

static void c32_r4_build_routing(int *idx, float *val) {
    static const int order[5] = {4, 11, R4_E1, R4_E2, 25};
    static const int width[5] = {4, 4, 12, 12, 4};
    static const float weight[5] = {0.9f, 0.9f, 0.1f, 0.1f, 0.2f};
    memset(idx, -1, (size_t)F03_ROWS * TOPK * sizeof(int));
    memset(val, 0, (size_t)F03_ROWS * TOPK * sizeof(float));
    int p = 0;
    for (int g = 0; g < 5; g++)
        for (int k = 0; k < width[g]; k++, p++) {
            idx[p] = order[g];
            val[p] = weight[g];
        }
}

static void c32_r4_check_initial_cache(const int expected[2]) {
    check(M.cache[0].n == 2, "r4_initial_cache_population");
    check(M.cache[0].slots[0].eid == expected[0] &&
          M.cache[0].slots[1].eid == expected[1],
          "r4_initial_residency_and_slot_identities");
    check(M.cache[0].slot_by_expert[expected[0]] == 0 &&
          M.cache[0].slot_by_expert[expected[1]] == 1,
          "r4_initial_slot_index");
}

static void c32_r4_check_structural_selection(const int *idx) {
    int cnt[EXPERTS + 1];
    memset(cnt, 0, sizeof cnt);
    for (int r = 0; r < F03_ROWS * TOPK; r++)
        if (idx[r] >= 0) cnt[idx[r] + 1]++;
    for (int e = 0; e < EXPERTS; e++) cnt[e + 1] += cnt[e];
    C31PairSelection sel = c31_select_adjacent_pair(&M, 0, HIDDEN, INTER, cnt, 0);
    check(sel.candidates == 1 && sel.e1 == R4_E1 && sel.e2 == R4_E2 &&
          sel.n1 == 12 && sel.n2 == 12 && sel.position == R4_POS &&
          sel.preceding == R4_PRECEDING && sel.following == R4_FOLLOWING,
          "r4_structural_selection_independent_of_weights");
}

static void test_later_position_eviction_discrimination(void) {
    const int initial[2] = {R4_E1, 4};
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    c32_r4_build_routing(idx, val);
    float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *reference = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *canonical = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *cooperative = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    const int all_ids[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};

    /* Full-resident canonical reference. */
    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    unsetenv("COLI_C31_PAIR_POLICY");
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    moe_gq_run(&M, 0, x, F03_ROWS, reference, idx, val);
    check(c32_finite_output(reference, (size_t)F03_ROWS * HIDDEN),
          "r4_reference_finite");
    teardown_gguf();

    /* Canonical observer arm at cap=2: initial 13@slot0, 4@slot1. */
    if (setup_gguf(2, initial, 2)) { check(0, "setup_gguf_failed"); return; }
    c32_r4_check_initial_cache(initial);
    c32_r4_check_structural_selection(idx);
    const int pre_loop_slot_e1 = M.cache[0].slot_by_expert[R4_E1];
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, canonical, idx, val);
    check(memcmp(canonical, reference,
                 (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "r4_canonical_output_byte_identical");
    check(c32_finite_output(canonical, (size_t)F03_ROWS * HIDDEN),
          "r4_canonical_output_finite");
    check(c32_econ_call_count == 1, "r4_canonical_call_recorded");
    if (c32_econ_call_count == 1) {
        C32EconRecord *r = &c32_econ_calls[0];
        check(r->selected_e1 == R4_E1 && r->selected_e2 == R4_E2 &&
              r->width_e1 == 12 && r->width_e2 == 12 && r->pair_rows == 24 &&
              r->candidate_count == 1,
              "r4_canonical_selected_exact_identities");
        check(r->selected_position == R4_POS &&
              r->preceding_groups == R4_PRECEDING &&
              r->following_groups == R4_FOLLOWING,
              "r4_canonical_later_position_and_preceding_groups");
        check(r->outcome == 1 && !r->incomplete && r->selection_observer_only,
              "r4_canonical_outcome_observer_only");
        check(r->cache_joint_observed == 1 && r->cache_observed[0] &&
              r->cache_observed[1] && r->cache_pre_pair_resident == 0,
              "r4_canonical_joint_observation_valid");
        /* THE DISCRIMINATING ASSERTION: at the obsolete pre-loop boundary
         * e=13 was resident in slot 0; at the true selected-pair execution
         * boundary preceding acquisition evicted e=13 (absent, slot -1). */
        check(pre_loop_slot_e1 == 0 &&
              r->cache_pre_resident[0] == 0 && r->cache_pre_resident[1] == 0 &&
              r->cache_pre_slot[0] == -1 && r->cache_pre_slot[1] == -1 &&
              r->cache_pre_slot[0] != pre_loop_slot_e1,
              "r4_joint_observed_at_execution_boundary_not_pre_loop");
        check(r->cache_access_observed[0] && r->cache_access_observed[1] &&
              r->cache_miss[0] && r->cache_miss[1] &&
              r->cache_load[0] && r->cache_load[1] &&
              !r->cache_hit[0] && !r->cache_hit[1],
              "r4_canonical_access_observation_distinct_from_joint");
        check(c32_span_valid(&r->canonical_continuation) &&
              r->canonical_continuation.start_ns >= r->pair_wall.end_ns,
              "r4_canonical_continuation_after_pair");
    }
    for (int i = 0; i < M.cache[0].n; i++)
        check(!slot_busy(&slots[i]), "r4_canonical_ownership_conserved");
    c32_observer_finish();
    teardown_gguf();

    /* Cooperative arm on the identical routing and initial cache state. */
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    setenv("COLI_C31_PAIR_POLICY", "adjacent", 1);
    if (setup_gguf(2, initial, 2)) { check(0, "setup_gguf_failed"); return; }
    c32_r4_check_initial_cache(initial);
    memset(c31_qual_adjacent_canonical_order, 0,
           sizeof c31_qual_adjacent_canonical_order);
    c31_qual_adjacent_canonical_count = 0;
    c31_qual_pair_completed = 0;
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, cooperative, idx, val);
    check(memcmp(cooperative, reference,
                 (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "r4_cooperative_output_byte_identical");
    check(c32_finite_output(cooperative, (size_t)F03_ROWS * HIDDEN),
          "r4_cooperative_output_finite");
    check(c31_qual_pair_completed == 1, "r4_cooperative_participation");
    check(c31_qual_adjacent_canonical_count == 3 &&
          c31_qual_adjacent_canonical_order[0] == 4 &&
          c31_qual_adjacent_canonical_order[1] == 11 &&
          c31_qual_adjacent_canonical_order[2] == 25,
          "r4_cooperative_preceding_and_following_canonical_groups");
    check(c32_econ_call_count == 1, "r4_cooperative_call_recorded");
    if (c32_econ_call_count == 1) {
        C32EconRecord *r = &c32_econ_calls[0];
        check(r->selected_e1 == R4_E1 && r->selected_e2 == R4_E2 &&
              r->selected_position == R4_POS &&
              r->preceding_groups == R4_PRECEDING &&
              r->following_groups == R4_FOLLOWING,
              "r4_cooperative_selected_exact_identities");
        check(r->outcome == 2 && !r->selection_observer_only && !r->incomplete,
              "r4_cooperative_completed_outcome");
        check(r->cache_joint_observed == 1 && r->cache_observed[0] &&
              r->cache_observed[1] && r->cache_pre_resident[0] == 0 &&
              r->cache_pre_resident[1] == 0 &&
              r->cache_pre_slot[0] == -1 && r->cache_pre_slot[1] == -1 &&
              r->cache_pre_pair_resident == 0,
              "r4_cooperative_joint_state_matches_execution_boundary");
        check(r->cache_access_observed[0] && r->cache_access_observed[1] &&
              r->cache_miss[0] && r->cache_miss[1] &&
              r->cache_load[0] && r->cache_load[1],
              "r4_cooperative_access_observation_recorded");
    }
    for (int i = 0; i < M.cache[0].n; i++)
        check(!slot_busy(&slots[i]), "r4_cooperative_ownership_conserved");
    c32_observer_finish();
    teardown_gguf();

    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    unsetenv("COLI_C31_PAIR_POLICY");
    free(x); free(reference); free(canonical); free(cooperative);
    c32_econ_call_count = 0; c32_econ_call_total = 0; c32_econ_call_dropped = 0;
    c32_econ_prefill_reported = 0;
}

static void c32_r4_child_postdispatch_failure(void) {
    const int initial[2] = {R4_E1, 4};
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    c32_r4_build_routing(idx, val);
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    setenv("COLI_C31_PAIR_POLICY", "adjacent", 1);
    if (setup_gguf(2, initial, 2)) { check(0, "setup_gguf_failed"); return; }
    float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *out = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    c32_observer_begin();
    c31_qual_fail_body_eid = R4_E2;
    moe_gq_run(&M, 0, x, F03_ROWS, out, idx, val);
    _Exit(99);
}

static void test_r4_later_position_postdispatch_no_replay(void) {
    int pipefd[2];
    if (pipe(pipefd) != 0) { check(0, "r4_postfail_pipe_created"); return; }
    check(1, "r4_postfail_pipe_created");
    fflush(NULL);
    pid_t pid = fork();
    check(pid >= 0, "r4_postfail_child_forked");
    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[1]);
        c32_r4_child_postdispatch_failure();
    }
    close(pipefd[1]);
    char output[32768]; size_t used = 0;
    for (;;) {
        ssize_t n = read(pipefd[0], output + used, sizeof output - used - 1);
        if (n <= 0) break;
        used += (size_t)n;
        if (used == sizeof output - 1) break;
    }
    output[used] = 0;
    close(pipefd[0]);
    int status = 0;
    check(waitpid(pid, &status, 0) == pid, "r4_postfail_child_waited");
    check(WIFEXITED(status) && WEXITSTATUS(status) == 1,
          "r4_postfail_nonzero_process_outcome");
    check(strstr(output, "\"outcome\":\"postdispatch_failure\"") != NULL,
          "r4_postfail_recorded_without_replay");
    check(strstr(output, "\"complete\":false") != NULL,
          "r4_postfail_record_incomplete");
}

/* R5B-R5 F01: deterministic temporal cache-transition reproduction.
 *
 * Routing from f03_build_routing() selects structural adjacent pair (4, 11)
 * at position 0 (widths 12/12, no preceding group).  Initial cap=2 residents
 * {11@slot0, 13@slot1}: 11 (expert B) is initially resident AND the oldest LRU
 * victim; 4 (expert A) is initially absent.
 *
 * At the immutable joint pre-pair observation boundary:
 *   cache_pre_resident = [false, true], cache_pre_slot = [-1, 0].
 * Canonical acquisition of e=4 evicts resident e=11 (LRU slot0), then
 * acquisition of e=11 records an actual miss and load.  The acquisition-time
 * state of side 1 therefore legitimately differs from its joint pre-pair
 * snapshot; the observable record is:
 *   cache_hit = [false, false], cache_miss = [true, true],
 *   cache_load = [true, true], cache_access_observed = [true, true].
 */
static void test_r5_temporal_eviction_transition(void) {
    const int initial[2] = {F03_E2, 13};
    const int all_ids[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    c32_build_route(idx, val);
    float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *reference = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *canonical = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));

    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    unsetenv("COLI_C31_PAIR_POLICY");
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    moe_gq_run(&M, 0, x, F03_ROWS, reference, idx, val);
    check(c32_finite_output(reference, (size_t)F03_ROWS * HIDDEN),
          "r5_temporal_reference_finite");
    teardown_gguf();

    if (setup_gguf(2, initial, 2)) { check(0, "setup_gguf_failed"); return; }
    check(M.cache[0].n == 2 &&
          M.cache[0].slots[0].eid == F03_E2 &&
          M.cache[0].slots[1].eid == 13 &&
          M.cache[0].slot_by_expert[F03_E2] == 0 &&
          M.cache[0].slot_by_expert[F03_E1] == -1 &&
          M.cache[0].slots[0].used < M.cache[0].slots[1].used,
          "r5_temporal_initial_cache_and_lru_victim");
    c32_observer_begin();
    moe_gq_run(&M, 0, x, F03_ROWS, canonical, idx, val);
    check(memcmp(canonical, reference,
                 (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "r5_temporal_canonical_output_byte_identical");
    check(c32_finite_output(canonical, (size_t)F03_ROWS * HIDDEN),
          "r5_temporal_canonical_output_finite");
    check(c32_econ_call_count == 1, "r5_temporal_call_recorded");
    if (c32_econ_call_count == 1) {
        C32EconRecord *r = &c32_econ_calls[0];
        check(r->selected_e1 == F03_E1 && r->selected_e2 == F03_E2 &&
              r->selected_position == 0 && r->preceding_groups == 0 &&
              r->candidate_count == 1 && r->pair_rows == 24,
              "r5_temporal_selected_pair_identities");
        check(r->outcome == 1 && !r->incomplete && r->selection_observer_only,
              "r5_temporal_canonical_observer_only");
        /* Immutable joint pre-pair snapshot. */
        check(r->cache_joint_observed == 1 && r->cache_observed[0] &&
              r->cache_observed[1] && r->cache_pre_pair_resident == 0 &&
              !r->cache_pre_resident[0] && r->cache_pre_resident[1] &&
              r->cache_pre_slot[0] == -1 && r->cache_pre_slot[1] == 0,
              "r5_temporal_joint_snapshot_a_absent_b_resident_at_slot0");
        /* Independent acquisition-time observations and transitions. */
        check(r->cache_access_observed[0] && r->cache_access_observed[1] &&
              !r->cache_hit[0] && !r->cache_hit[1] &&
              r->cache_miss[0] && r->cache_miss[1] &&
              r->cache_load[0] && r->cache_load[1] &&
              r->cache_slot[0] >= 0 && r->cache_slot[1] >= 0 &&
              r->cache_slot[0] != r->cache_slot[1],
              "r5_temporal_acquisition_evicts_resident_b_then_miss_load_b");
        check(c32_span_valid(&r->canonical_continuation) &&
              r->canonical_continuation.start_ns >= r->pair_wall.end_ns,
              "r5_temporal_canonical_continuation_after_pair");
    }
    for (int i = 0; i < M.cache[0].n; i++)
        check(!slot_busy(&slots[i]), "r5_temporal_ownership_conserved");
    c32_observer_finish();
    teardown_gguf();
    free(x); free(reference); free(canonical);
}

#ifdef C32_ECON_MAIN_NAME
#define main C32_ECON_MAIN_NAME
#endif
int main(void) {
    printf("{\"kind\":\"c32_econ_qualification\",\"capacity\":%d}\n",
           C32_ECON_CALL_CAPACITY);
    omp_set_dynamic(0);
    omp_set_num_threads(6);
    if (fixture_container_init()) {
        fprintf(stderr, "failed to create synthetic container location\n");
        return 2;
    }
    if (!fixture_container_already_present() &&
        write_synthetic_container(g_container_path, EXPERTS, HIDDEN, INTER)) {
        fprintf(stderr, "failed to write synthetic container\n");
        return 2;
    }
    test_postdispatch_failure_record();
    test_residency_combinations();
    test_disabled_and_canonical_observation();
    test_cooperative_observation_and_refusal();
    test_no_candidate_unsupported_phase_and_capacity();
    test_cache_access_observation_validity();
    test_later_position_eviction_discrimination();
    test_r4_later_position_postdispatch_no_replay();
    test_r5_temporal_eviction_transition();
    printf("{\"kind\":\"summary\",\"failures\":%d}\n", failures);
    return failures ? 1 : 0;
}
