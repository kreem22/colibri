/* C32-03A-R1 native observation qualification (model-free).
 *
 * Runs the existing C32 economic harness first, then exercises the native
 * C32-03A per-group and structural-candidate records on the synthetic
 * container.  No model is loaded and no inference or Metal work is run.
 * The JSONL records written to stderr are consumed by
 * c/campaigns/c32_03a/test_native.py. */
#define C32_ECON_MAIN_NAME c32_econ_legacy_main
#include "qual_c32_econ.c"
#undef main
int c32_econ_legacy_main(void);

static void c32_03a_scenario(const char *name) {
    printf("{\"kind\":\"c32_03a_scenario\",\"name\":\"%s\",\"request_id\":%llu}\n",
           name, (unsigned long long)c32_econ_request_id);
}

static int c32_03a_groups_valid(const C32EconRecord *r, int expect_status_all) {
    uint64_t prev_end = r->grouped_call_wall.start_ns;
    for (unsigned i = 0; i < r->grp_recorded; i++) {
        const C32EconGroup *g = &c32_econ_groups[r->grp_base + i];
        if (g->status == 1) {
            if (!g->span.start_ns || g->span.end_ns <= g->span.start_ns) return 0;
            if (g->span.start_ns < prev_end) return 0;
            if (g->span.end_ns > r->grouped_call_wall.end_ns) return 0;
            prev_end = g->span.end_ns;
        } else if (expect_status_all == 1) return 0;
    }
    return 1;
}

static int c32_03a_width_sum(const C32EconRecord *r) {
    int sum = 0;
    for (unsigned i = 0; i < r->grp_recorded; i++)
        sum += c32_econ_groups[r->grp_base + i].width;
    return sum;
}

/* Constructed buffer-pressure setup, not measured execution evidence.
 * Register real native records for every occupied slot instead of the R1
 * shortcut that advanced group_count without corresponding records/calls.
 * These groups have not executed: retain status=not_observed and explicitly
 * mark their calls incomplete. No model load or additional kernel execution. */
static void c32_03a_fill_observation_buffer(unsigned target) {
    Model fixture = M;
    int cnt[257];
    for (int i = 0; i <= 256; i++) cnt[i] = i;
    while (c32_econ_group_count < target) {
        unsigned remaining = target - c32_econ_group_count;
        int n = remaining < 256 ? (int)remaining : 256;
        fixture.c.n_experts = n;
        C32EconRecord *r = c32_econ_call_begin(0, 1, HIDDEN, HIDDEN);
        if (!r) { check(0, "c32_03a_pressure_call_capacity"); return; }
        r->nonempty_groups = r->routed_rows = n;
        r->selection_observer_only = 1;
        r->incomplete = 1;
        c32_econ_register_structure(r, &fixture, 0, HIDDEN, HIDDEN, cnt);
        /* Registration alone can fit inside one timer tick. This is a
         * constructed fixture envelope, not a measured execution interval. */
        while (c32_econ_now_ns() <= r->grouped_call_wall.start_ns) {}
        c32_econ_end(&r->grouped_call_wall);
    }
}

static void test_c32_03a_native_records(void) {
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    c32_build_route(idx, val);
    float *x = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *reference = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    float *observed = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    const int all_ids[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};

    /* Disabled: no native group or candidate state and no emission. */
    unsetenv("COLI_C32_ECON_OBS");
    c32_qual_reset_observer_switch = 1;
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    c32_econ_group_total = c32_econ_cand_total = 0;
    c32_econ_group_count = c32_econ_cand_count = 0;
    c32_econ_call_count = 0;
    moe_gq_run(&M, 0, x, F03_ROWS, reference, idx, val);
    check(c32_econ_group_total == 0 && c32_econ_cand_total == 0 &&
          c32_econ_group_count == 0 && c32_econ_cand_count == 0,
          "c32_03a_native_disabled_records_nothing");
    teardown_gguf();

    /* Canonical grouped execution. */
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    c32_observer_begin();
    c32_03a_scenario("canonical");
    moe_gq_run(&M, 0, x, F03_ROWS, observed, idx, val);
    check(memcmp(observed, reference, (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "c32_03a_native_canonical_output_byte_identical");
    check(c32_econ_call_count == 1, "c32_03a_native_canonical_call");
    if (c32_econ_call_count == 1) {
        const C32EconRecord *r = &c32_econ_calls[0];
        check(r->grp_expected == 9 && r->grp_recorded == 9 &&
              (int)r->grp_expected == r->nonempty_groups,
              "c32_03a_native_group_count_matches_engine_nonempty_groups");
        check(c32_03a_width_sum(r) == r->routed_rows,
              "c32_03a_native_group_widths_cover_routed_rows");
        check(r->cand_expected == (unsigned)r->candidate_count &&
              r->cand_recorded == r->cand_expected,
              "c32_03a_native_candidate_count_matches_engine_selection");
        check(c32_03a_groups_valid(r, 1),
              "c32_03a_native_group_intervals_sequential_and_contained");
        int selected_found = 0;
        for (unsigned i = 0; i < r->cand_recorded; i++) {
            const C32EconCand *c = &c32_econ_cands[r->cand_base + i];
            if (c->e1 == r->selected_e1 && c->e2 == r->selected_e2) selected_found++;
        }
        check(selected_found == 1, "c32_03a_native_selected_candidate_listed_once");
        check(r->outcome == 1, "c32_03a_native_canonical_not_attempted");
    }
    c32_observer_finish();
    teardown_gguf();

    /* Completed cooperative pair: the pair has no canonical group interval. */
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    setenv("COLI_C31_PAIR_POLICY", "adjacent", 1);
    const int resident[2] = {13, 14};
    if (setup_gguf(8, resident, 2)) { check(0, "setup_gguf_failed"); return; }
    c31_qual_pair_completed = 0;
    c32_observer_begin();
    c32_03a_scenario("cooperative");
    float *coop = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    moe_gq_run(&M, 0, x, F03_ROWS, coop, idx, val);
    check(memcmp(coop, reference, (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "c32_03a_native_cooperative_output_byte_identical");
    if (c32_econ_call_count == 1) {
        const C32EconRecord *r = &c32_econ_calls[0];
        int coop_groups = 0, canonical_groups = 0;
        for (unsigned i = 0; i < r->grp_recorded; i++) {
            const C32EconGroup *g = &c32_econ_groups[r->grp_base + i];
            if (g->status == 2 && (g->expert == F03_E1 || g->expert == F03_E2))
                coop_groups++;
            else if (g->status == 1) canonical_groups++;
        }
        check(r->outcome == 2 && coop_groups == 2 && canonical_groups == 7,
              "c32_03a_native_cooperative_pair_has_no_canonical_interval");
        check(c32_03a_groups_valid(r, 0),
              "c32_03a_native_cooperative_remaining_intervals_valid");
    } else check(0, "c32_03a_native_cooperative_call");
    c32_observer_finish();
    teardown_gguf();
    free(coop);

    /* Refused attempt: every group executed canonically. */
    if (setup_gguf(1, NULL, 0)) { check(0, "setup_gguf_failed"); return; }
    c32_observer_begin();
    c32_03a_scenario("refused");
    float *refused = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    moe_gq_run(&M, 0, x, F03_ROWS, refused, idx, val);
    check(memcmp(refused, reference, (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "c32_03a_native_refused_output_byte_identical");
    if (c32_econ_call_count == 1) {
        const C32EconRecord *r = &c32_econ_calls[0];
        check(r->outcome == 3 && r->grp_recorded == 9 && c32_03a_groups_valid(r, 1),
              "c32_03a_native_refused_all_groups_canonical");
    } else check(0, "c32_03a_native_refused_call");
    c32_observer_finish();
    teardown_gguf();
    free(refused);
    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    unsetenv("COLI_C31_PAIR_POLICY");

    /* Group-buffer overflow: truncation is counted and reported incomplete. */
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    c32_observer_begin();
    c32_03a_scenario("group_overflow");
    c32_03a_fill_observation_buffer(C32_03A_GROUP_CAPACITY - 4);
    float *ovf = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    moe_gq_run(&M, 0, x, F03_ROWS, ovf, idx, val);
    check(memcmp(ovf, reference, (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "c32_03a_native_overflow_output_byte_identical");
    check(c32_econ_group_dropped == 5, "c32_03a_native_overflow_counted");
    if (c32_econ_call_count > 0) {
        const C32EconRecord *r = &c32_econ_calls[c32_econ_call_count - 1];
        check(r->grp_expected == 9 && r->grp_recorded == 4,
              "c32_03a_native_overflow_call_expected_exceeds_recorded");
        check(c32_econ_group_total == c32_econ_group_count + c32_econ_group_dropped,
              "c32_03a_native_overflow_request_counters_reconcile");
    }
    c32_econ_prefill_end_ns = c32_econ_now_ns();
    c32_econ_emit_prefill();
    teardown_gguf();
    free(ovf);
    free(x); free(reference); free(observed);
}

int main(void) {
    int legacy = c32_econ_legacy_main();
    test_c32_03a_native_records();
    printf("{\"kind\":\"c32_03a_summary\",\"failures\":%d}\n", failures);
    return (legacy || failures) ? 1 : 0;
}
