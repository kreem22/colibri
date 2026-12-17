/*
 * E2.3c1-M5A — bounded REAL Metal command observation qualification.
 *
 * Model-free numerical inputs are synthetic; backend execution and all trace /
 * result facts are not. This file links the genuine backend_metal.mm and drives
 * the unmodified Qwen observation wrappers, typed adapter, recorder and frozen
 * validator. No model, inference engine entry point or service is launched.
 */
#define main qwen36_main_unused
#include "../qwen36.c"
#undef main

#include "../c30e_cctv_validator.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define M5_I 256
#define M5_O 8
#define M5_PAGE 16384
#define M5_MAX_EVENTS 64
#define M5_WARMUP 2
#define M5_MEASURED 8

typedef struct {
    Cfg cfg;
    uint8_t is_attn[40];
} m5_topo;
static m5_topo g_topo;

static void topo_init(void) {
    memset(&g_topo, 0, sizeof g_topo);
    g_topo.cfg.n_layers = 40;
    g_topo.cfg.lfm3 = 0;
    g_topo.cfg.n_experts = 256;
    g_topo.cfg.topk = 8;
    for (int i = 0; i < 40; i++) g_topo.is_attn[i] = (uint8_t)((i % 4) == 3);
    g_topo.cfg.is_attn = g_topo.is_attn;
}

static int g_failures;
static uint64_t g_fwd_id;
static uint64_t g_moe_task;
static struct { uint64_t task_id; uint8_t gpu; } g_plan[M5_MAX_EVENTS];
static size_t g_nplan;
static struct { uint64_t task_id, parent; } g_parents[3];
static size_t g_nparents;

static int check(int cond, const char *what) {
    if (!cond) { fprintf(stderr, "FAIL: %s\n", what); g_failures = 1; }
    return cond;
}
static int eq64(uint64_t got, uint64_t want, const char *what) {
    if (got != want) {
        fprintf(stderr, "FAIL: %s got=%llu want=%llu\n", what,
                (unsigned long long)got, (unsigned long long)want);
        g_failures = 1;
        return 0;
    }
    return 1;
}
static uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) { perror("clock_gettime"); exit(2); }
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}
static void plan_emit(uint64_t task_id, int gpu) {
    if (!check(g_nplan < M5_MAX_EVENTS, "independent plan capacity")) return;
    g_plan[g_nplan].task_id = task_id;
    g_plan[g_nplan].gpu = (uint8_t)gpu;
    g_nplan++;
}
static void plan_parent(uint64_t task_id, uint64_t parent) {
    if (!check(g_nparents < 3, "parent plan capacity")) return;
    g_parents[g_nparents].task_id = task_id;
    g_parents[g_nparents].parent = parent;
    g_nparents++;
}

static uint32_t g_rng = 0x6d2b79f5u;
static uint32_t next_u32(void) {
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5;
    return g_rng;
}
static void fill_weights(uint8_t *w, size_t bytes) {
    for (size_t i = 0; i < bytes; i++) w[i] = (uint8_t)next_u32();
    for (int row = 0; row < M5_O; row++) {
        w[(size_t)row * 66] = 0x00;
        w[(size_t)row * 66 + 1] = 0x3c; /* finite half 1.0 */
    }
}

typedef struct {
    uint8_t *weights;
    size_t registered_bytes;
    float x[M5_I];
    float gemv[M5_O], gemv_ref[M5_O];
    float multi_storage[4][M5_O];
    float multi_ref[2][M5_O];
    gq_act act;
    uint64_t init_ns;
} fixture;

static void fixture_free(fixture *f) {
    if (f->weights) coli_metal_unregister(f->weights);
    gq_act_free(&f->act);
    free(f->weights);
    f->weights = NULL;
}
static int fixture_init(fixture *f, int multi) {
    memset(f, 0, sizeof *f);
    const size_t weight_bytes = (size_t)M5_O * 66;
    f->registered_bytes = 2 * M5_PAGE;
    if (posix_memalign((void **)&f->weights, M5_PAGE, f->registered_bytes))
        return check(0, "page-aligned weight allocation");
    fill_weights(f->weights, weight_bytes);
    fill_weights(f->weights + M5_PAGE, weight_bytes);
    for (int i = 0; i < M5_I; i++)
        f->x[i] = ((int)(next_u32() % 2001) - 1000) * 0.001f;
    uint64_t t0 = now_ns();
    if (!check(q36_iq2_metal_enabled(), "genuine Metal device/pipelines unavailable"))
        return 0;
    f->init_ns = now_ns() - t0;
    printf("METAL_INIT host_ns=%llu\n", (unsigned long long)f->init_ns);
    if (!check(coli_metal_register_checked(f->weights, f->registered_bytes),
               "registered weight allocation")) return 0;
    for (int i = 0; i < M5_O; i++) {
        f->gemv[i] = -777.0f;
        for (int k = 0; k < 4; k++) f->multi_storage[k][i] = -777.0f;
    }
    if (!multi) {
        if (!check(gq_matmul(f->gemv_ref, f->x, f->weights,
                             GQ_IQ2_XXS, 1, M5_I, M5_O) == 0,
                   "independent CPU integer GEMV reference")) return 0;
    } else {
        if (!check(gq_act_set(&f->act, f->x, 1, M5_I) == 0,
                   "quantized MULTI activation")) return 0;
        gq_matmul_act(f->multi_ref[0], &f->act, f->weights,
                      GQ_IQ2_XXS, M5_O);
        gq_matmul_act(f->multi_ref[1], &f->act, f->weights + M5_PAGE,
                      GQ_IQ2_XXS, M5_O);
    }
    return 1;
}

static int compare(const char *label, const float *actual, const float *ref) {
    double max_abs = 0.0, max_ref = 0.0;
    int finite = 1;
    for (int i = 0; i < M5_O; i++) {
        double d = fabs((double)actual[i] - ref[i]);
        if (!isfinite(actual[i]) || !isfinite(ref[i])) finite = 0;
        if (d > max_abs) max_abs = d;
        if (fabs((double)ref[i]) > max_ref) max_ref = fabs((double)ref[i]);
    }
    double norm = max_abs / (max_ref + 1e-12);
    printf("NUMERIC %s max_abs=%.9g max_norm=%.9g tolerance=1e-5\n",
           label, max_abs, norm);
    return check(finite && norm <= 1e-5, label);
}

static int write_blob(const char *name, const void *data, size_t bytes) {
    const char *dir = getenv("M5A_OUT");
    if (!dir || !*dir) return 1;
    char path[4096];
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path)
        return check(0, "evidence path too long");
    FILE *fp = fopen(path, "wb");
    if (!check(fp != NULL, name)) return 0;
    int ok = check(fwrite(data, 1, bytes, fp) == bytes, "complete evidence write");
    ok &= check(fclose(fp) == 0, "evidence close");
    return ok;
}
static void write_outputs(const fixture *f, int multi) {
    if (multi) {
        float packed[2 * M5_O];
        memcpy(packed, f->multi_storage[0], sizeof f->multi_storage[0]);
        memcpy(packed + M5_O, f->multi_storage[2], sizeof f->multi_storage[0]);
        write_blob("outputs.bin", packed, sizeof packed);
        write_blob("reference.bin", f->multi_ref, sizeof f->multi_ref);
    } else {
        write_blob("outputs.bin", f->gemv, sizeof f->gemv);
        write_blob("reference.bin", f->gemv_ref, sizeof f->gemv_ref);
    }
}

static void setup_runtime(int camera_on) {
    topo_init();
    setenv("SERVE", "1", 1);
    setenv("C30E_CCTV_METAL", "1", 1);
    setenv("COLI_METAL_IQ2_XXS", "1", 1);
    setenv("Q36_E1_ACCOUNTING", "1", 1);
    if (camera_on) setenv("C30E_CCTV", "1", 1);
    else unsetenv("C30E_CCTV");
    unsetenv("CLEF_RECORDS"); unsetenv("CLEF_TOKENIZE");
    unsetenv("COLI_METAL_LIFETIME_TEST");
    g_q36_mux_slots = 1; g_clef = 0; g_pending_image.present = 0; g_zc = 0;
    c30e_cctv_capture_test_reset();
    q36_cctv_test_phase_set(Q36_CCTV_PHASE_DECODE);
}

static int begin_camera(void) {
    if (!check(q36_cctv_test_select(), "camera request selection")) return 0;
    q36_cctv_test_accept();
    if (!check(q36_cctv_test_admitted(), "typed camera admission") ||
        !check(q36_cctv_metal_test_admitted(), "Metal camera admission")) return 0;
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    if (!check(id != NULL, "request identity")) return 0;
    plan_emit(id->task_id, 0); plan_emit(id->task_id, 0);
    q36_cctv_test_forward_enter(&g_topo.cfg, 1);
    if (!check(q36_cctv_test_observing(), "typed forward observation") ||
        !check(q36_cctv_test_layer_enter(3), "layer observation") ||
        !check(q36_cctv_test_moe_enter(3), "MoE observation")) return 0;
    uint64_t fwd = q36_cctv_test_fwd_task();
    uint64_t layer = q36_cctv_test_layer_task();
    g_moe_task = q36_cctv_test_moe_task();
    plan_parent(fwd, id->task_id); plan_parent(layer, fwd);
    plan_parent(g_moe_task, layer);
    plan_emit(fwd, 0); plan_emit(layer, 0); plan_emit(g_moe_task, 0);
    return 1;
}

static const c30e_cctv_evidence *finish_camera(void) {
    uint64_t fwd = q36_cctv_test_fwd_task();
    uint64_t layer = q36_cctv_test_layer_task();
    q36_cctv_test_moe_leave(); q36_cctv_test_layer_leave();
    q36_cctv_test_forward_leave();
    plan_emit(g_moe_task, 0); plan_emit(g_moe_task, 0);
    plan_emit(layer, 0); plan_emit(layer, 0); plan_emit(fwd, 0); plan_emit(fwd, 0);
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    uint32_t forward_id = 0;
    if (!check(c30e_cctv_capture_get_forward_identity(
                   q36_cctv_test_retained_context(), 0, &forward_id)
               == C30E_CCTV_CAPTURE_OK, "forward identity")) return NULL;
    g_fwd_id = forward_id;
    q36_cctv_test_finish(Q36_CCTV_NORMAL);
    if (id) plan_emit(id->task_id, 0);
    const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
    check(ev != NULL, "final recorder evidence");
    return ev;
}

static int chain(const c30e_cctv_evidence *ev, uint64_t command) {
    static const uint8_t states[] = { C30E_GPU_ENCODE, C30E_GPU_COMMIT,
        C30E_GPU_COMPLETED, C30E_GPU_PUBLISHED, C30E_GPU_CONSUMED };
    size_t at = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        if (e->hdr.event_family != C30E_EV_GPU || e->gpu.command_id != command)
            continue;
        if (at < 5 && e->gpu.gpu_state == states[at]) at++;
        else return check(0, "exact GPU lifecycle chain");
    }
    return check(at == 5, "ENCODE COMMIT COMPLETED PUBLISHED CONSUMED");
}

static int m5a_audit(const c30e_cctv_evidence *ev, int multi, size_t commands) {
    if (!check(ev != NULL, "evidence for audit")) return 0;
    eq64(ev->event_count, 12 + 5 * commands, "independent emission count");
    eq64(ev->events_drained, 12 + 5 * commands, "recorder drained count");
    check(ev->quality_status == C30E_CCTV_CAPTURE_OK &&
          ev->final_snapshot_available && !ev->abandoned && !ev->emission_loss &&
          !ev->collection_failure && !ev->sink_overflow && !ev->discarded_events &&
          !ev->cleanup_failed, "clean recorder closure");
    check(ev->scope.disposition == C30E_CAPTURE_SCOPE_CLOSED &&
          ev->scope.scope_opened == 1 && ev->scope.scope_closed == 1 &&
          !ev->scope.unexpected_loss && !ev->scope.observation_failure,
          "closed capture scope");
    eq64(ev->emission_refusals, 0, "emission refusals");
    check(ev->aggregate_allocation_bound <= 67108864ULL,
          "single 64 MiB aggregate allocation ceiling");
    check(ev->recorder_allocated_bytes <= ev->recorder_allocation_limit,
          "recorder allocation within its own limit");
    printf("ALLOCATION aggregate_bound=%llu aggregate_ceiling=67108864 recorder_limit=%llu recorder=%llu sink=%llu context=%llu evidence=%llu\n",
           (unsigned long long)ev->aggregate_allocation_bound,
           (unsigned long long)ev->recorder_allocation_limit,
           (unsigned long long)ev->recorder_allocated_bytes,
           (unsigned long long)ev->sink_allocation_bytes,
           (unsigned long long)ev->context_allocation_bytes,
           (unsigned long long)ev->evidence_allocation_bytes);
    printf("CAPACITY cpu_plan=805 gpu_plan=160 total_plan=965 physical_ring=1024 usable_ring=1023 command_cap=16 forward_cap=2 commands=%zu forwards=1\n",
           commands);
    eq64(q36_cctv_metal_test_folded(), commands, "real traces folded");
    eq64(q36_cctv_metal_test_pending_live(), 0, "all outputs consumed");
    eq64(q36_cctv_metal_test_unresolved(), 0, "no unresolved commands");
    eq64(q36_cctv_metal_test_fold_refusals(), 0, "no fold refusal");
    eq64(q36_cctv_metal_test_translation_failures(), 0, "no translation failure");
    eq64(q36_cctv_metal_test_matching_failures(), 0, "no output match failure");
    eq64(q36_cctv_metal_test_settlement_refusals(), 0, "no settlement refusal");
    const c30e_cctv_gpu_scope *scope = q36_cctv_metal_test_final_scope();
    check(scope && scope->admitted, "admitted final GPU scope");
    if (scope) {
        eq64(scope->commands_admitted[0], commands, "commands admitted");
        eq64(scope->commands_settled, commands, "commands settled");
        eq64(scope->forwards_admitted, 1, "one eligible forward");
        eq64(scope->closure[0], C30E_GPU_CLOSURE_COMPLETE, "complete forward closure");
        check(!scope->observation_failure && !scope->commands_unresolved &&
              !scope->commands_mixed && !scope->commands_incomplete,
              "complete observation scope");
    }
    uint64_t seen[M5_MEASURED + M5_WARMUP]; size_t nseen = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_event *e = &ev->events[i];
        eq64(e->hdr.producer_id, 0, "single producer");
        check(!memcmp(e->hdr.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES),
              "event run binding");
        eq64(e->hdr.clock_domain, C30E_CLOCK_HOST_MONOTONIC, "host clock domain");
        if (e->hdr.event_family != C30E_EV_GPU) continue;
        check(!strcmp(e->gpu.pipeline_label,
                      multi ? "iq2_xxs_multi" : "iq2_xxs_gemv"),
              "genuine IQ2 pipeline label");
        eq64(e->gpu.hdr.parent_task_id, g_moe_task, "GPU parent MoE task");
        check(!e->gpu.gpu_time_valid && !e->gpu.gpu_start_ns && !e->gpu.gpu_end_ns &&
              !e->gpu.clock_error_ns, "GPU device interval remains unavailable");
        eq64(e->gpu.encoder_id, e->gpu.command_id, "command-level encoder");
        eq64(e->gpu.dispatch_id, 1, "command-level dispatch identity");
        eq64(e->gpu.covered_units, multi ? 2 * M5_O : M5_O, "covered units");
        int duplicate = 0;
        for (size_t k = 0; k < nseen; k++) if (seen[k] == e->gpu.command_id) duplicate = 1;
        if (!duplicate && nseen < commands) seen[nseen++] = e->gpu.command_id;
    }
    eq64(nseen, commands, "distinct genuine command identities");
    for (size_t i = 0; i < nseen; i++) chain(ev, seen[i]);
    write_blob("manifest.bin", &ev->manifest, sizeof ev->manifest);
    write_blob("stats.bin", &ev->final_stats, sizeof ev->final_stats);
    if (ev->event_count)
        write_blob("events.bin", ev->events, ev->event_count * sizeof *ev->events);
    return !g_failures;
}

static int validate(const c30e_cctv_evidence *ev) {
    if (!check(ev != NULL && g_nplan == ev->event_count,
               "validator input matches independent plan")) return 1;
    c30e_v_event_view views[M5_MAX_EVENTS];
    c30e_v_expected_event expected[M5_MAX_EVENTS];
    c30e_v_expected_parent parents[3];
    for (size_t i = 0; i < ev->event_count; i++) {
        views[i].bytes = ev->events[i].raw;
        views[i].length = sizeof ev->events[i];
        expected[i].producer_id = 0;
        expected[i].producer_sequence = (uint32_t)i;
        expected[i].task_id = g_plan[i].task_id;
        expected[i].check_task_id = g_plan[i].gpu ? 0 : 1;
    }
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    for (size_t i = 0; i < g_nparents; i++) {
        parents[i].task_id = g_parents[i].task_id;
        parents[i].parent_task_id = g_parents[i].parent;
        parents[i].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
        parents[i].scope_set = 1;
        memcpy(parents[i].request_id, id->request_id, sizeof parents[i].request_id);
        parents[i].forward_id = (uint32_t)g_fwd_id;
    }
    c30e_v_profile profile; c30e_v_provenance prov; c30e_v_input input;
    c30e_v_report report; c30e_v_finding findings[2048];
    memset(&profile, 0, sizeof profile);
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = ev->manifest.schema_version;
    memcpy(profile.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    profile.supported_family_mask = (1u << (C30E_EV_TASK - 1)) |
                                    (1u << (C30E_EV_GPU - 1));
    profile.required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_expectations = profile.require_snapshot = 1;
    profile.expectations_complete = 1;
    profile.task_existence_family_mask = 1u;
    profile.task_required_lifecycle_mask =
        (1u << (C30E_TASK_BEGIN - C30E_TASK_CREATED)) |
        (1u << (C30E_TASK_COMPLETED - C30E_TASK_CREATED));
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.cross_scope_policy = C30E_V_CROSS_SCOPE_FORBIDDEN;
    profile.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    profile.clock_scope = C30E_V_CLOCK_SCOPE_PRODUCER;
    profile.clock_error_policy = C30E_V_CLOCK_ERROR_OPTIONAL;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    profile.gpu_timing_policy = C30E_V_GPU_TIMING_OPTIONAL;
    profile.gpu_rule_mask = C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
        C30E_V_GPU_RULE_PUBLISHED_CONSUMED | C30E_V_GPU_RULE_TERMINAL_EXCL |
        C30E_V_GPU_RULE_HOST_STAGE_ORDER;
    profile.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;
    memset(&prov, 0, sizeof prov);
    prov.version = C30E_V_PROVENANCE_VERSION;
    memcpy(prov.source_id, ev->capture_id, C30E_CCTV_RUN_ID_BYTES);
    memcpy(prov.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    prov.expectations_independent = prov.order_guaranteed = 1;
    prov.no_wrap_certified = prov.aggregate_count_trusted = 1;
    prov.task_existence_independent = 1;
    prov.relationship_expectations_independent = 1;
    prov.clock_scope_comparable = prov.gpu_timing_origin_qualified = 1;
    prov.accounting_counters_trusted = prov.accounting_scope_established = 1;
    prov.accounting_capture_coherent = prov.accounting_no_counter_wrap = 1;
    prov.footage_scope_qualified = 1;
    memset(&input, 0, sizeof input);
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &ev->manifest; input.manifest_length = sizeof ev->manifest;
    input.events = views; input.event_count = ev->event_count;
    input.stats = &ev->final_stats; input.stats_length = sizeof ev->final_stats;
    input.stats_run_id = ev->manifest.run_id;
    input.stats_run_id_length = C30E_CCTV_RUN_ID_BYTES;
    input.expected = expected; input.expected_count = g_nplan;
    input.expected_parents = parents; input.expected_parent_count = g_nparents;
    input.profile = &profile; input.profile_length = sizeof profile;
    input.provenance = &prov; input.provenance_length = sizeof prov;
    memset(&report, 0, sizeof report);
    report.findings = findings; report.findings_capacity = 2048;
    c30e_v_status st = c30e_v_validate(&input, &report);
    printf("VALIDATOR api=%s class=%s dims=%u unqualified=%u implemented_valid=%u complete=%u findings=%zu\n",
           c30e_v_status_name(st), c30e_v_classification_name(report.classification),
           (unsigned)report.dimensions_evaluated, (unsigned)report.unqualified_dimensions,
           (unsigned)report.implemented_dimensions_valid,
           (unsigned)report.completeness_established, report.findings_written);
    for (size_t i = 0; i < report.findings_written; i++)
        printf("FINDING %s severity=%u basis=%u index=%zu task=%llu detail=%llu\n",
               c30e_v_finding_kind_name(findings[i].kind),
               (unsigned)findings[i].severity, (unsigned)findings[i].basis,
               findings[i].event_index, (unsigned long long)findings[i].task_id,
               (unsigned long long)findings[i].detail);
    check(st == C30E_V_OK, "frozen validator API");
    check(report.classification == C30E_V_COMPLETE_FOR_PROFILE,
          "COMPLETE_FOR_PROFILE");
    check(report.completeness_established && report.implemented_dimensions_valid &&
          report.unqualified_dimensions == 0, "all supported dimensions qualified");
    for (size_t i = 0; i < report.findings_written; i++)
        check(findings[i].severity != C30E_V_SEV_ERROR, "no validator ERROR finding");
    return g_failures != 0;
}

static void accounting(const char *mode, uint64_t units) {
    e1_phase p = q36_e1_phase();
    printf("E1 mode=%s submitted=%llu completed=%llu published=%llu consumed=%llu discarded=%llu completed_unpublished=%llu\n",
           mode, (unsigned long long)g_q36_e1_v2_submitted[p],
           (unsigned long long)g_q36_e1_v2_completed[p],
           (unsigned long long)g_q36_e1_v2_published[p],
           (unsigned long long)g_q36_e1_v2_consumed[p],
           (unsigned long long)g_q36_e1_v2_discarded[p],
           (unsigned long long)g_q36_e1_v2_completed_unpublished[p]);
    eq64(g_q36_e1_v2_submitted[p], units, "E1 submitted units");
    eq64(g_q36_e1_v2_completed[p], units, "E1 completed units");
    eq64(g_q36_e1_v2_published[p], units, "E1 published units");
    eq64(g_q36_e1_v2_consumed[p], units, "E1 consumed units");
    eq64(g_q36_e1_v2_discarded[p], 0, "E1 discarded units");
    eq64(g_q36_e1_v2_completed_unpublished[p], 0, "E1 completed unpublished");
    check(g_q36_e1_v2_active < 0, "no stale E1 operation ownership");
}

static int run_gemv(int camera_on) {
    setup_runtime(camera_on);
    fixture f;
    if (!fixture_init(&f, 0)) { fixture_free(&f); return 1; }
    if (camera_on && !begin_camera()) { fixture_free(&f); return 1; }
    ColiMetalTensor *tensor = NULL;
    uint64_t t0 = now_ns();
    int done = q36_iq2_xxs_metal_try(f.gemv, f.x, f.weights, GQ_IQ2_XXS,
                                     1, M5_I, M5_O, &tensor);
    uint64_t elapsed = now_ns() - t0;
    printf("OPERATION kind=GEMV camera=%s return=%d host_ns=%llu\n",
           camera_on ? "ON" : "OFF", done, (unsigned long long)elapsed);
    check(done == 1, "real GEMV wrapper success");
    if (camera_on) plan_emit(0, 1);
    compare("GEMV_vs_independent_CPU_integer", f.gemv, f.gemv_ref);
    q36_e1_v2_accept(f.gemv, M5_O);
    if (camera_on) {
        plan_emit(0, 1); plan_emit(0, 1); plan_emit(0, 1); plan_emit(0, 1);
        const c30e_cctv_evidence *ev = finish_camera();
        m5a_audit(ev, 0, 1);
        validate(ev);
    }
    accounting(camera_on ? "ON" : "OFF", M5_O);
    write_outputs(&f, 0);
    fixture_free(&f);
    coli_metal_shutdown();
    return g_failures != 0;
}

static int run_multi(int camera_on) {
    setup_runtime(camera_on);
    fixture f;
    if (!fixture_init(&f, 1)) { fixture_free(&f); return 1; }
    if (camera_on && !begin_camera()) { fixture_free(&f); return 1; }
    const void *weights[2] = { f.weights, f.weights + M5_PAGE };
    float *outputs[2] = { f.multi_storage[0], f.multi_storage[2] };
    uint64_t t0 = now_ns();
    int done = q36_iq2_xxs_metal_multi_w(weights, outputs, 2, &f.act, M5_O);
    uint64_t elapsed = now_ns() - t0;
    printf("OPERATION kind=MULTI camera=%s return=%d slices=2 host_ns=%llu\n",
           camera_on ? "ON" : "OFF", done, (unsigned long long)elapsed);
    check(done == 1, "real MULTI wrapper success");
    if (camera_on) plan_emit(0, 1);
    compare("MULTI_slice0_vs_independent_CPU_integer", outputs[0], f.multi_ref[0]);
    compare("MULTI_slice1_vs_independent_CPU_integer", outputs[1], f.multi_ref[1]);
    q36_e1_v2_accept(outputs[0], M5_O);
    if (camera_on) check(q36_cctv_metal_test_pending_live() == 1,
                         "MULTI remains pending after one identified slice");
    q36_e1_v2_accept(outputs[1], M5_O);
    if (camera_on) {
        plan_emit(0, 1); plan_emit(0, 1); plan_emit(0, 1); plan_emit(0, 1);
        const c30e_cctv_evidence *ev = finish_camera();
        m5a_audit(ev, 1, 1);
        validate(ev);
    }
    accounting(camera_on ? "ON" : "OFF", 2 * M5_O);
    write_outputs(&f, 1);
    fixture_free(&f);
    coli_metal_shutdown();
    return g_failures != 0;
}

static int run_overhead(int camera_on) {
    setup_runtime(camera_on);
    fixture f;
    if (!fixture_init(&f, 0)) { fixture_free(&f); return 1; }
    if (camera_on && !begin_camera()) { fixture_free(&f); return 1; }
    for (int i = 0; i < M5_WARMUP + M5_MEASURED; i++) {
        ColiMetalTensor *tensor = NULL;
        uint64_t t0 = now_ns();
        int done = q36_iq2_xxs_metal_try(f.gemv, f.x, f.weights, GQ_IQ2_XXS,
                                         1, M5_I, M5_O, &tensor);
        uint64_t elapsed = now_ns() - t0;
        check(done == 1, "overhead real GEMV success");
        compare("overhead_GEMV_vs_CPU_integer", f.gemv, f.gemv_ref);
        printf("SAMPLE camera=%s index=%d warmup=%d host_operation_ns=%llu\n",
               camera_on ? "ON" : "OFF", i, i < M5_WARMUP,
               (unsigned long long)elapsed);
        if (camera_on) plan_emit(0, 1);
        q36_e1_v2_accept(f.gemv, M5_O);
        if (camera_on) {
            plan_emit(0, 1); plan_emit(0, 1); plan_emit(0, 1); plan_emit(0, 1);
        }
    }
    uint64_t collect0 = now_ns();
    if (camera_on) {
        const c30e_cctv_evidence *ev = finish_camera();
        m5a_audit(ev, 0, M5_WARMUP + M5_MEASURED);
        validate(ev);
    }
    printf("COLLECTION_VALIDATION camera=%s host_ns=%llu\n",
           camera_on ? "ON" : "OFF", (unsigned long long)(now_ns() - collect0));
    accounting(camera_on ? "ON" : "OFF", (M5_WARMUP + M5_MEASURED) * M5_O);
    fixture_free(&f);
    coli_metal_shutdown();
    return g_failures != 0;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s gemv|multi|off-gemv|off-multi|overhead-on|overhead-off\n", argv[0]);
        return 2;
    }
    if (!strcmp(argv[1], "gemv")) return run_gemv(1);
    if (!strcmp(argv[1], "multi")) return run_multi(1);
    if (!strcmp(argv[1], "off-gemv")) return run_gemv(0);
    if (!strcmp(argv[1], "off-multi")) return run_multi(0);
    if (!strcmp(argv[1], "overhead-on")) return run_overhead(1);
    if (!strcmp(argv[1], "overhead-off")) return run_overhead(0);
    fprintf(stderr, "unknown scenario: %s\n", argv[1]);
    return 2;
}
