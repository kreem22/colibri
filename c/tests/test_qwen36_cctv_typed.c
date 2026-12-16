/*
 * E2.3c1-Q model-free controls for the typed computational camera installed
 * at the actual Qwen computational boundaries in qwen36.c.
 *
 * EVIDENCE CLASSIFICATION (E2.3c1-Q-R1 Q-F02): these are HELPER-LEVEL
 * INTEGRATION controls. They drive the exact production camera functions
 * (the same q36_cctv_* functions the production call sites in
 * step_ex_control, layers_forward_control and q36_spec_step invoke) without
 * a model, supplying a Cfg for the supported (or an unsupported) topology.
 * The surrounding Qwen control flow (phase-marker selection, prefix-reuse
 * rows, full-restore skip, verify boundary, abort/cancel paths) is
 * reproduced synthetically here; the computational operations between
 * boundaries are synthetic, NOT actual inference execution. The actual
 * production hook placement inside those functions executes as part of real
 * inference (weights required) and is qualified separately by the bounded
 * production source-placement verifier (check_qwen36_cctv_call_sites.py), the
 * production build (compile/link/symbol controls) and the call-site mutation
 * controls — it is not executed model-free (see the handover limitation).
 * Actual production-path execution is distinguished here from isolated
 * adapter simulation (the standalone adapter groups, which never link
 * qwen36.c).
 *
 * Supported profile (E2.3c1-Q-R2): the documented Qwen3.6-35B-A3B binding only
 * — 40 layers, interleaved attention is_attn[i] = (i % 4 == 3), no LFM3, no
 * designated dense layer, exactly 256 experts and top-8 routing. Alternate
 * expert counts and routing widths (topology-expert-count,
 * topology-routing-width), dense/mixed-dense and wrong-layer-count
 * configurations are conservatively excluded with lifecycle-only evidence.
 *
 * Validator expectations are source-derived: the fixture records the emission
 * sequence and containment plan it drives, together with the API-returned
 * identities, never from the emitted footage.
 *
 * Each scenario runs in its own process. Capture failures must never alter
 * inference execution; every assertion is about the observation, never about
 * changing computation.
 */
#define main qwen36_main_unused
#include "../qwen36.c"
#undef main

#include "../c30e_cctv_validator.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *case_name, const char *why) {
    fprintf(stderr, "FAIL %s: %s\n", case_name, why);
    return 1;
}

static int check(int cond, const char *case_name, const char *why) {
    if (!cond) return fail(case_name, why);
    return 0;
}

/* A topology description the test supplies to the production camera
 * functions. The supported binding is 40 layers, interleaved attention
 * is_attn[i] = (i % 4 == 3), DeltaNet elsewhere, no LFM3. */
typedef struct {
    Cfg cfg;
    uint8_t is_attn[40];
} topo_cfg;

static void topo_supported(topo_cfg *tc) {
    memset(tc, 0, sizeof(*tc));
    tc->cfg.n_layers = 40;
    tc->cfg.lfm3 = 0;
    /* The actual supported Qwen3.6-35B-A3B routed-MoE configuration:
     * 256 experts, top-8 routing (docs/qwen36.md); dense_layer stays NULL
     * (no mlp_only_layers), so every layer takes the routed moe_ex() path
     * the whole-MoE envelope observes. */
    tc->cfg.n_experts = 256;
    tc->cfg.topk = 8;
    for (int i = 0; i < 40; i++) tc->is_attn[i] = (uint8_t)((i % 4) == 3);
    tc->cfg.is_attn = tc->is_attn;
}

static void profile_defaults(void) {
    setenv("SERVE", "1", 1);
    setenv("C30E_CCTV", "1", 1);
    unsetenv("CLEF_RECORDS");
    unsetenv("CLEF_TOKENIZE");
    g_q36_mux_slots = 1;
    g_clef = 0;
    g_pending_image.present = 0;
    c30e_cctv_capture_test_reset();
}

/* ---- source-derived scenario plan (never reconstructed from footage) ---- */
#define MAX_PLAN_TASKS 243
#define MAX_EMISSIONS 810
typedef struct {
    uint64_t task_id, parent;
    uint32_t layer;
    uint8_t kind, fwd;   /* C30E_CAPTURE_* kind; 1-based forward index */
} ptask;
typedef struct { uint64_t task_id; uint8_t state; } emission;
static ptask g_ptasks[MAX_PLAN_TASKS];
static size_t g_ntasks;
static emission g_emis[MAX_EMISSIONS];
static size_t g_nemis;
static int g_record;
static uint32_t g_nforwards;

static void record_task(uint64_t task, uint64_t parent, uint32_t layer,
                        uint8_t kind) {
    if (!g_record) return;
    g_ptasks[g_ntasks++] = (ptask){task, parent, layer, kind,
                                  (uint8_t)g_nforwards};
}
static void record_emit(uint64_t task, uint8_t state) {
    if (!g_record) return;
    g_emis[g_nemis++] = (emission){task, state};
}

/* Drive one complete observed forward exactly as the production forward and
 * layer boundaries do, recording the source-derived plan when enabled. */
static int drive_forward(const topo_cfg *tc, int rows, int phase) {
    uint64_t req = q36_cctv_test_identity()->task_id;
    g_nforwards++;
    q36_cctv_test_phase_set(phase);
    q36_cctv_test_forward_enter(&tc->cfg, rows);
    if (!q36_cctv_test_observing()) return -1;
    uint64_t fwd_task = q36_cctv_test_fwd_task();
    record_task(fwd_task, req, 0, C30E_CAPTURE_FORWARD);
    record_emit(fwd_task, C30E_TASK_BEGIN);
    for (int layer = 0; layer < 40; layer++) {
        if (!q36_cctv_test_layer_enter(layer)) return -2;
        uint64_t layer_task = q36_cctv_test_layer_task();
        record_task(layer_task, fwd_task, (uint32_t)layer, C30E_CAPTURE_LAYER);
        record_emit(layer_task, C30E_TASK_BEGIN);
        int attn = tc->is_attn[layer];
        if (!q36_cctv_test_op_enter(layer, attn)) return -3;
        uint64_t op_task = q36_cctv_test_op_task();
        record_task(op_task, layer_task, (uint32_t)layer,
                    attn ? C30E_CAPTURE_ATTENTION : C30E_CAPTURE_DELTANET);
        record_emit(op_task, C30E_TASK_BEGIN);
        q36_cctv_test_op_leave();
        record_emit(op_task, C30E_TASK_END);
        record_emit(op_task, C30E_TASK_COMPLETED);
        if (!q36_cctv_test_moe_enter(layer)) return -4;
        uint64_t moe_task = q36_cctv_test_moe_task();
        record_task(moe_task, layer_task, (uint32_t)layer, C30E_CAPTURE_MOE);
        record_emit(moe_task, C30E_TASK_BEGIN);
        q36_cctv_test_moe_leave();
        record_emit(moe_task, C30E_TASK_END);
        record_emit(moe_task, C30E_TASK_COMPLETED);
        if (!q36_cctv_test_layer_leave()) return -5;
        record_emit(layer_task, C30E_TASK_END);
        record_emit(layer_task, C30E_TASK_COMPLETED);
    }
    q36_cctv_test_forward_leave();
    record_emit(fwd_task, C30E_TASK_END);
    record_emit(fwd_task, C30E_TASK_COMPLETED);
    return 0;
}

/* Exactly-once terminal + structural audit over the drained footage. The
 * request lifecycle task (no computational label) carries one BEGIN and one
 * terminal record; every computational task (allowlisted label) begins once
 * and completes with END+COMPLETED or cancels with CANCELLED, never both. */
static int audit_footage(const char *case_name,
                         const c30e_cctv_evidence *ev) {
    for (size_t i = 0; i < ev->event_count; i++) {
        const c30e_cctv_task_event *t = &ev->events[i].task;
        if (t->hdr.event_family != C30E_EV_TASK)
            return fail(case_name, "TASK family only");
        if (t->hdr.event_size != (uint32_t)sizeof(c30e_cctv_task_event))
            return fail(case_name, "record size");
        if (t->hdr.producer_id != 0)
            return fail(case_name, "recorder-owned producer");
        if (memcmp(t->hdr.run_id, ev->manifest.run_id,
                   C30E_CCTV_RUN_ID_BYTES) != 0)
            return fail(case_name, "run binding");
    }
    /* Per-task census. */
    static uint64_t seen_tasks[MAX_PLAN_TASKS];
    static int seen[MAX_PLAN_TASKS];
    size_t ns = 0;
    for (size_t i = 0; i < ev->event_count; i++) {
        uint64_t id = ev->events[i].hdr.task_id;
        int slot = -1;
        for (size_t k = 0; k < ns; k++)
            if (seen_tasks[k] == id) { slot = (int)k; break; }
        if (slot < 0) {
            if (ns >= MAX_PLAN_TASKS)
                return fail(case_name, "task census overflow");
            seen_tasks[ns] = id; seen[ns] = 0;
            /* label bit: 0 = lifecycle (no label), 1 = computational */
            seen[ns] = ev->events[i].task.source_symbol[0] != 0;
            slot = (int)ns++;
        }
        int begins = 0, ends = 0, completes = 0, cancels = 0, created = 0;
        for (size_t j = 0; j < ev->event_count; j++) {
            if (ev->events[j].hdr.task_id != id) continue;
            switch (ev->events[j].task.task_state) {
            case C30E_TASK_CREATED: created++; break;
            case C30E_TASK_BEGIN: begins++; break;
            case C30E_TASK_END: ends++; break;
            case C30E_TASK_COMPLETED: completes++; break;
            case C30E_TASK_CANCELLED: cancels++; break;
            default: break;
            }
        }
        if (begins != 1)
            return fail(case_name, "each task begins exactly once");
        if (seen[slot]) {   /* computational task */
            if ((ends == 1 && completes == 1 && cancels == 0) ||
                (ends == 0 && completes == 0 && cancels == 1)) {
                /* valid terminal shape */
            } else {
                return fail(case_name,
                            "computational terminal exactly-once, no mix");
            }
            if (created != 0)
                return fail(case_name, "computational task has no CREATED");
        } else {   /* request lifecycle task */
            if (ends + completes + cancels != 1)
                return fail(case_name,
                            "lifecycle task has exactly one terminal record");
            if (created > 1)
                return fail(case_name, "lifecycle CREATED at most once");
        }
    }
    return 0;
}

static int count_state(const c30e_cctv_evidence *ev, uint64_t task_id,
                       c30e_task_state state) {
    int n = 0;
    for (size_t i = 0; i < ev->event_count; i++)
        if (ev->events[i].hdr.task_id == task_id &&
            ev->events[i].task.task_state == state)
            n++;
    return n;
}

/* Independent validator qualification with source-derived expectations: the
 * recorded emission plan (task identities + states in driven order) and the
 * recorded containment plan (parent per task, scoped to the API-returned
 * forward identity), never the emitted footage. */
static int validator_qualify(const char *case_name,
                             const c30e_cctv_evidence *ev,
                             const uint32_t fwds[2], int two_forwards) {
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    if (!id) return fail(case_name, "identity unavailable");
    if (g_nemis != ev->event_count)
        return fail(case_name, "plan/footage size mismatch");
    static c30e_v_expected_event expected[MAX_EMISSIONS];
    for (size_t i = 0; i < g_nemis; i++) {
        expected[i].producer_id = 0;
        expected[i].producer_sequence = (uint32_t)i;
        expected[i].task_id = g_emis[i].task_id;
        expected[i].check_task_id = 1;
    }
    static c30e_v_expected_parent expected_parents[MAX_PLAN_TASKS];
    for (size_t t = 0; t < g_ntasks; t++) {
        expected_parents[t].task_id = g_ptasks[t].task_id;
        expected_parents[t].parent_task_id = g_ptasks[t].parent;
        expected_parents[t].evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
        expected_parents[t].scope_set = 1;
        memcpy(expected_parents[t].request_id, id->request_id,
               sizeof(expected_parents[t].request_id));
        expected_parents[t].forward_id =
            g_ptasks[t].fwd == 2 ? fwds[1] : fwds[0];
    }
    static c30e_v_event_view views[MAX_EMISSIONS];
    for (size_t i = 0; i < ev->event_count; i++) {
        views[i].bytes = ev->events[i].raw;
        views[i].length = sizeof(ev->events[i]);
    }
    static c30e_v_finding findings[2048];
    c30e_v_report report;
    c30e_v_profile profile;
    c30e_v_provenance prov;
    memset(&profile, 0, sizeof(profile));
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = ev->manifest.schema_version;
    memcpy(profile.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    profile.supported_family_mask = 1u;
    profile.required_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_expectations = 1;
    profile.require_snapshot = 1;
    profile.expectations_complete = 1;
    profile.task_existence_family_mask = 1u;
    profile.task_required_lifecycle_mask =
        (1u << (C30E_TASK_BEGIN - C30E_TASK_CREATED)) |
        (1u << (C30E_TASK_COMPLETED - C30E_TASK_CREATED));
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.parent_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.cross_scope_policy = two_forwards
        ? C30E_V_CROSS_SCOPE_PERMITTED : C30E_V_CROSS_SCOPE_FORBIDDEN;
    profile.lifecycle_rule_mask = C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    profile.accounting_policy = C30E_V_ACCOUNTING_REQUIRED;
    profile.footage_scope = C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE;
    memset(&prov, 0, sizeof(prov));
    prov.version = C30E_V_PROVENANCE_VERSION;
    memcpy(prov.source_id, ev->capture_id, C30E_CCTV_RUN_ID_BYTES);
    memcpy(prov.run_id, ev->manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    prov.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    prov.expectations_independent = 1;
    prov.order_guaranteed = 1;
    prov.no_wrap_certified = 1;
    prov.aggregate_count_trusted = 1;
    prov.task_existence_independent = 1;
    prov.relationship_expectations_independent = 1;
    prov.accounting_counters_trusted = 1;
    prov.accounting_scope_established = 1;
    prov.accounting_capture_coherent = 1;
    prov.accounting_no_counter_wrap = 1;
    prov.footage_scope_qualified = 1;
    c30e_v_input input;
    memset(&input, 0, sizeof(input));
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &ev->manifest;
    input.manifest_length = sizeof(ev->manifest);
    input.events = views;
    input.event_count = ev->event_count;
    input.stats = &ev->final_stats;
    input.stats_length = sizeof(ev->final_stats);
    input.stats_run_id = ev->manifest.run_id;
    input.stats_run_id_length = C30E_CCTV_RUN_ID_BYTES;
    input.expected = expected;
    input.expected_count = g_nemis;
    input.expected_parents = expected_parents;
    input.expected_parent_count = g_ntasks;
    input.profile = &profile;
    input.profile_length = sizeof(profile);
    input.provenance = &prov;
    input.provenance_length = sizeof(prov);
    memset(&report, 0, sizeof(report));
    report.findings = findings;
    report.findings_capacity = 2048;
    if (c30e_v_validate(&input, &report) != C30E_V_OK)
        return fail(case_name, "validator call failed");
    if (report.classification != C30E_V_COMPLETE_FOR_PROFILE) {
        for (size_t i = 0; i < report.findings_written && i < 8; i++)
            fprintf(stderr, "  finding: %s\n",
                    c30e_v_finding_kind_name(findings[i].kind));
        return fail(case_name, "footage not COMPLETE_FOR_PROFILE");
    }
    if (!report.completeness_established)
        return fail(case_name, "completeness not established");
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return fail("args", "expected one case");
    const char *which = argv[1];
    profile_defaults();
    topo_cfg tc;
    topo_supported(&tc);

    if (!strcmp(which, "off")) {
        /* Runtime-OFF noninterference: no selection, no recorder, no camera
         * side effects, and the camera helpers are inert no-ops. */
        unsetenv("C30E_CCTV");
        uint64_t allocs = c30e_cctv_capture_test_adapter_allocation_count();
        if (q36_cctv_test_select() || !q36_cctv_test_opportunity_available())
            return fail(which, "runtime-OFF selected an attempt");
        q36_cctv_test_accept();
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_PREFILL);
        q36_cctv_test_forward_enter(&tc.cfg, 17);
        q36_cctv_test_forward_leave();
        if (c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF ||
            allocs != c30e_cctv_capture_test_adapter_allocation_count() ||
            q36_cctv_test_retained_context() ||
            q36_cctv_test_typed_active() || q36_cctv_test_forwards())
            return fail(which, "runtime-OFF performed capture side effects");
        return 0;
    }

    if (!strcmp(which, "admission-fail")) {
        /* Admission failure: the ACCEPT boundary is reached but the recorder
         * begin fails and the context is released; the camera never engages
         * and inference execution is unaffected. */
        c30e_cctv_capture_test_fail_operations(
            C30E_CCTV_CAPTURE_TEST_FAIL_INIT);
        if (!q36_cctv_test_select())
            return fail(which, "select failed");
        q36_cctv_test_accept();
        if (q36_cctv_test_begin_status() == C30E_CCTV_CAPTURE_OK)
            return fail(which, "begin must have failed");
        if (q36_cctv_test_retained_context())
            return fail(which, "failed begin must release the context");
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_PREFILL);
        q36_cctv_test_forward_enter(&tc.cfg, 17);
        q36_cctv_test_forward_leave();
        if (q36_cctv_test_typed_active() || q36_cctv_test_forwards())
            return fail(which, "camera engaged without admission");
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        if (q36_cctv_test_evidence())
            return fail(which, "no evidence after admission failure");
        return 0;
    }

    if (!q36_cctv_test_select() || q36_cctv_test_opportunity_available())
        return fail(which, "eligible SUBMIT did not consume one-shot");
    q36_cctv_test_accept();
    if (!q36_cctv_test_admitted() || !q36_cctv_test_selected())
        return fail(which, "ACCEPT boundary state incorrect");
    if (q36_cctv_test_begin_status() != C30E_CCTV_CAPTURE_OK)
        return fail(which, "begin failed");
    const c30e_cctv_capture_identity *id = q36_cctv_test_identity();
    if (!id) return fail(which, "identity unavailable");
    /* The accepted lifecycle profile emits CREATED + BEGIN at admission.
     * Plan recording is enabled for every admitted scenario; the plan is
     * only consumed by the validator qualification. */
    g_record = 1;
    record_emit(id->task_id, C30E_TASK_CREATED);
    record_emit(id->task_id, C30E_TASK_BEGIN);

    if (!strcmp(which, "prefill-batched")) {
        if (drive_forward(&tc, 17, Q36_CCTV_PHASE_PREFILL) != 0)
            return fail(which, "batched prefill not fully observed");
        if (q36_cctv_test_forwards() != 1 || !q36_cctv_test_typed_active())
            return fail(which, "one forward admitted");
        record_emit(id->task_id, C30E_TASK_COMPLETED);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 366)
            return fail(which, "366-record batched prefill footage");
        if (audit_footage(which, ev)) return 1;
        if (ev->emission_loss || ev->collection_failure || ev->sink_overflow)
            return fail(which, "clean batched prefill capture");
        if (ev->quality_status != C30E_CCTV_CAPTURE_OK)
            return fail(which, "clean quality");
        int prefill_rows_ok = 0;
        for (size_t i = 0; i < ev->event_count; i++) {
            /* The phase is a computational-boundary attribute; lifecycle
             * records carry no computational label or phase. */
            if (ev->events[i].task.source_symbol[0] == 0) continue;
            if (ev->events[i].hdr.phase != C30E_PHASE_PREFILL)
                return fail(which, "computational records carry prefill phase");
            if (ev->events[i].task.work_rows == 17) prefill_rows_ok = 1;
        }
        if (!prefill_rows_ok)
            return fail(which, "actual processed rows recorded");
        return 0;
    }

    if (!strcmp(which, "prefill-single-row")) {
        if (drive_forward(&tc, 1, Q36_CCTV_PHASE_PREFILL) != 0)
            return fail(which, "single-row prefill not fully observed");
        record_emit(id->task_id, C30E_TASK_COMPLETED);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 366)
            return fail(which, "single-row prefill footage size");
        for (size_t i = 0; i < ev->event_count; i++) {
            if (ev->events[i].task.source_symbol[0] == 0) continue;
            if (ev->events[i].hdr.phase != C30E_PHASE_PREFILL)
                return fail(which, "one-row prefill kept the prefill phase");
        }
        if (audit_footage(which, ev)) return 1;
        return 0;
    }

    if (!strcmp(which, "reuse")) {
        g_record = 1;
        if (drive_forward(&tc, 5, Q36_CCTV_PHASE_PREFILL) != 0)
            return fail(which, "partial-reuse prefill not observed");
        /* Full cache restore: no forward invocation happens, so no marker is
         * set and the camera records nothing. */
        q36_cctv_test_forward_enter(&tc.cfg, 0);   /* no marker: no-op */
        if (q36_cctv_test_forwards() != 1)
            return fail(which, "full restore fabricated a prefill");
        record_emit(id->task_id, C30E_TASK_COMPLETED);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 366)
            return fail(which, "partial-reuse footage size");
        int rows5 = 0;
        for (size_t i = 0; i < ev->event_count; i++)
            if (ev->events[i].task.work_rows == 5) rows5 = 1;
        if (!rows5) return fail(which, "actual processed rows (5) recorded");
        if (audit_footage(which, ev)) return 1;
        return 0;
    }

    if (!strcmp(which, "two-forward")) {
        g_record = 1;
        if (drive_forward(&tc, 32, Q36_CCTV_PHASE_PREFILL) != 0)
            return fail(which, "first forward not observed");
        if (drive_forward(&tc, 1, Q36_CCTV_PHASE_DECODE) != 0)
            return fail(which, "second forward not observed");
        if (q36_cctv_test_forwards() != 2)
            return fail(which, "two forwards admitted");
        uint32_t fwds[2] = {0, 0};
        if (c30e_cctv_capture_get_forward_identity(
                q36_cctv_test_retained_context(), 0, &fwds[0]) !=
                C30E_CCTV_CAPTURE_OK ||
            c30e_cctv_capture_get_forward_identity(
                q36_cctv_test_retained_context(), 1, &fwds[1]) !=
                C30E_CCTV_CAPTURE_OK)
            return fail(which, "forward identities not readable");
        record_emit(id->task_id, C30E_TASK_COMPLETED);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 729)
            return fail(which, "729-record two-forward footage");
        if (audit_footage(which, ev)) return 1;
        if (ev->final_stats.collected != 729 || ev->final_stats.lost)
            return fail(which, "two-forward accounting");
        if (ev->scope.disposition != C30E_CAPTURE_SCOPE_CLOSED)
            return fail(which, "clean closure");
        (void)fwds;
        return 0;
    }

    if (!strcmp(which, "validator")) {
        g_record = 1;
        if (drive_forward(&tc, 32, Q36_CCTV_PHASE_PREFILL) != 0)
            return fail(which, "first forward not observed");
        if (drive_forward(&tc, 1, Q36_CCTV_PHASE_DECODE) != 0)
            return fail(which, "second forward not observed");
        uint32_t fwds[2] = {0, 0};
        if (c30e_cctv_capture_get_forward_identity(
                q36_cctv_test_retained_context(), 0, &fwds[0]) !=
                C30E_CCTV_CAPTURE_OK ||
            c30e_cctv_capture_get_forward_identity(
                q36_cctv_test_retained_context(), 1, &fwds[1]) !=
                C30E_CCTV_CAPTURE_OK)
            return fail(which, "forward identities not readable");
        record_emit(id->task_id, C30E_TASK_COMPLETED);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 729)
            return fail(which, "validator footage size");
        if (validator_qualify(which, ev, fwds, 1)) return 1;
        return 0;
    }

    if (!strcmp(which, "third-forward")) {
        g_record = 1;
        if (drive_forward(&tc, 32, Q36_CCTV_PHASE_PREFILL) != 0)
            return fail(which, "first forward not observed");
        if (drive_forward(&tc, 1, Q36_CCTV_PHASE_DECODE) != 0)
            return fail(which, "second forward not observed");
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_DECODE);
        q36_cctv_test_forward_enter(&tc.cfg, 1);   /* third: refused */
        if (q36_cctv_test_forwards() != 2 || q36_cctv_test_observing())
            return fail(which, "third forward excluded");
        record_emit(id->task_id, C30E_TASK_COMPLETED);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 729)
            return fail(which, "third forward emitted nothing (729 records)");
        if (ev->scope.disposition != C30E_CAPTURE_SCOPE_PROFILE_LIMIT)
            return fail(which, "profile-limit disposition recorded once");
        return 0;
    }

    if (!strcmp(which, "topology-unsupported")) {
        tc.cfg.n_layers = 39;   /* wrong layer count: explicitly excluded */
        if (drive_forward(&tc, 17, Q36_CCTV_PHASE_PREFILL) == 0)
            return fail(which, "unsupported topology must not be observed");
        if (q36_cctv_test_forwards() || q36_cctv_test_typed_active())
            return fail(which, "unsupported topology engaged the camera");
        record_emit(id->task_id, C30E_TASK_END);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 3)
            return fail(which, "lifecycle-only footage (3 records)");
        if (ev->events[2].task.task_state != C30E_TASK_END)
            return fail(which, "legacy END terminal preserved");
        return 0;
    }

    if (!strcmp(which, "topology-dense")) {
        /* Q-F01 negative control: a dense checkpoint (n_experts == 0) takes
         * the dense shared-expert path in moe_ex(), not the routed MoE the
         * whole-MoE envelope observes; it is conservatively excluded. */
        tc.cfg.n_experts = 0;
        tc.cfg.topk = 0;
        if (drive_forward(&tc, 17, Q36_CCTV_PHASE_PREFILL) == 0)
            return fail(which, "dense configuration must not be observed");
        if (q36_cctv_test_forwards() || q36_cctv_test_typed_active())
            return fail(which, "dense configuration engaged the camera");
        record_emit(id->task_id, C30E_TASK_END);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 3)
            return fail(which, "lifecycle-only footage (3 records)");
        if (ev->events[2].task.task_state != C30E_TASK_END)
            return fail(which, "legacy END terminal preserved");
        return 0;
    }

    if (!strcmp(which, "topology-mixed-dense")) {
        /* Q-F01 negative control: a mixed-dense (Flint) configuration with a
         * designated dense layer takes the dense path on that layer; it is
         * conservatively excluded rather than observed as MoE. */
        static uint8_t dense_layer[40];
        dense_layer[5] = 1;   /* one designated dense layer */
        tc.cfg.dense_layer = dense_layer;
        if (drive_forward(&tc, 17, Q36_CCTV_PHASE_PREFILL) == 0)
            return fail(which, "mixed-dense configuration must not be observed");
        if (q36_cctv_test_forwards() || q36_cctv_test_typed_active())
            return fail(which, "mixed-dense configuration engaged the camera");
        record_emit(id->task_id, C30E_TASK_END);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 3)
            return fail(which, "lifecycle-only footage (3 records)");
        if (ev->events[2].task.task_state != C30E_TASK_END)
            return fail(which, "legacy END terminal preserved");
        return 0;
    }

    if (!strcmp(which, "topology-expert-count")) {
        /* E2.3c1-Q-R2 negative control: an alternate expert count (128 rather
         * than the documented 256) is a different routed-MoE computation. It
         * is conservatively excluded rather than observed as the supported
         * profile, even though n_experts > 0 and topk > 0. */
        tc.cfg.n_experts = 128;   /* topk stays 8: only the expert count differs */
        if (drive_forward(&tc, 17, Q36_CCTV_PHASE_PREFILL) == 0)
            return fail(which, "alternate expert count must not be observed");
        if (q36_cctv_test_forwards() || q36_cctv_test_typed_active())
            return fail(which, "alternate expert count engaged the camera");
        record_emit(id->task_id, C30E_TASK_END);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 3)
            return fail(which, "lifecycle-only footage (3 records)");
        if (ev->events[2].task.task_state != C30E_TASK_END)
            return fail(which, "legacy END terminal preserved");
        return 0;
    }

    if (!strcmp(which, "topology-routing-width")) {
        /* E2.3c1-Q-R2 negative control: an alternate routing width (top-4
         * rather than the documented top-8) is a different routed-MoE
         * computation. It is conservatively excluded rather than observed as
         * the supported profile, even though n_experts > 0 and topk > 0. */
        tc.cfg.topk = 4;          /* n_experts stays 256: only topk differs */
        if (drive_forward(&tc, 17, Q36_CCTV_PHASE_PREFILL) == 0)
            return fail(which, "alternate routing width must not be observed");
        if (q36_cctv_test_forwards() || q36_cctv_test_typed_active())
            return fail(which, "alternate routing width engaged the camera");
        record_emit(id->task_id, C30E_TASK_END);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 3)
            return fail(which, "lifecycle-only footage (3 records)");
        if (ev->events[2].task.task_state != C30E_TASK_END)
            return fail(which, "legacy END terminal preserved");
        return 0;
    }

    if (!strcmp(which, "excluded-paths")) {
        /* Multiplexed execution, speculative rowwise rows and MTP draft work
         * are excluded by the actual source predicates. */
        g_q36_mux_slots = 2;
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_PREFILL);
        q36_cctv_test_forward_enter(&tc.cfg, 17);
        if (q36_cctv_test_forwards())
            return fail(which, "multiplexed execution observed");
        g_q36_mux_slots = 1;
        g_q36_rowwise = 1;
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_DECODE);
        q36_cctv_test_forward_enter(&tc.cfg, 2);
        if (q36_cctv_test_forwards())
            return fail(which, "speculative rowwise rows observed");
        g_q36_rowwise = 0;
        g_q36_mtp.on = 1;
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_DECODE);
        q36_cctv_test_forward_enter(&tc.cfg, 1);
        if (q36_cctv_test_forwards())
            return fail(which, "MTP draft work observed");
        g_q36_mtp.on = 0;
        if (q36_cctv_test_typed_active())
            return fail(which, "excluded paths engaged the camera");
        record_emit(id->task_id, C30E_TASK_END);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 3)
            return fail(which, "lifecycle-only footage (3 records)");
        if (ev->events[2].task.task_state != C30E_TASK_END)
            return fail(which, "legacy END terminal preserved");
        return 0;
    }

    if (!strcmp(which, "verify-close")) {
        g_record = 1;
        if (drive_forward(&tc, 32, Q36_CCTV_PHASE_PREFILL) != 0)
            return fail(which, "first forward not observed");
        q36_cctv_test_verify_boundary(&tc.cfg, 2);
        if (q36_cctv_test_forwards() != 1)
            return fail(which, "verify boundary must not admit a forward");
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_DECODE);
        q36_cctv_test_forward_enter(&tc.cfg, 1);   /* after closure: no-op */
        if (q36_cctv_test_forwards() != 1 || q36_cctv_test_observing())
            return fail(which, "closed window admits no further forward");
        record_emit(id->task_id, C30E_TASK_COMPLETED);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev || ev->event_count != 366)
            return fail(which, "one observed forward (366 records)");
        if (ev->scope.disposition != C30E_CAPTURE_SCOPE_UNSUPPORTED_FORWARD)
            return fail(which, "unsupported-forward disposition");
        return 0;
    }

    if (!strcmp(which, "abort-before-layer")) {
        g_record = 1;
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_PREFILL);
        q36_cctv_test_forward_enter(&tc.cfg, 17);
        if (!q36_cctv_test_observing())
            return fail(which, "forward not observed");
        uint64_t fwd_task = q36_cctv_test_fwd_task();
        record_task(fwd_task, id->task_id, 0, C30E_CAPTURE_FORWARD);
        record_emit(fwd_task, C30E_TASK_BEGIN);
        q36_cctv_test_forward_cancel();
        if (q36_cctv_test_fwd_open() || q36_cctv_test_observing())
            return fail(which, "open envelope stranded");
        record_emit(fwd_task, C30E_TASK_CANCELLED);
        record_emit(id->task_id, C30E_TASK_CANCELLED);
        q36_cctv_test_mark_control(1);
        q36_cctv_test_finish(Q36_CCTV_CANCELLED);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev) return fail(which, "evidence unavailable");
        if (ev->event_count != 5)
            return fail(which, "aborted-forward footage size (5)");
        if (audit_footage(which, ev)) return 1;
        if (count_state(ev, fwd_task, C30E_TASK_CANCELLED) != 1)
            return fail(which, "forward cancelled exactly once");
        if (count_state(ev, fwd_task, C30E_TASK_COMPLETED))
            return fail(which, "no completion fabricated for the abort");
        if (!ev->abandoned)
            return fail(which, "cancelled request evidence is abandoned");
        return 0;
    }

    if (!strcmp(which, "cancel-between-layers")) {
        g_record = 1;
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_PREFILL);
        q36_cctv_test_forward_enter(&tc.cfg, 17);
        if (!q36_cctv_test_observing())
            return fail(which, "forward not observed");
        uint64_t fwd_task = q36_cctv_test_fwd_task();
        record_task(fwd_task, id->task_id, 0, C30E_CAPTURE_FORWARD);
        record_emit(fwd_task, C30E_TASK_BEGIN);
        if (!q36_cctv_test_layer_enter(0))
            return fail(which, "layer not observed");
        uint64_t layer_task = q36_cctv_test_layer_task();
        record_task(layer_task, fwd_task, 0, C30E_CAPTURE_LAYER);
        record_emit(layer_task, C30E_TASK_BEGIN);
        if (!q36_cctv_test_op_enter(0, tc.is_attn[0]))
            return fail(which, "operation not observed");
        uint64_t op_task = q36_cctv_test_op_task();
        record_task(op_task, layer_task, 0,
                    tc.is_attn[0] ? C30E_CAPTURE_ATTENTION
                                  : C30E_CAPTURE_DELTANET);
        record_emit(op_task, C30E_TASK_BEGIN);
        q36_cctv_test_forward_cancel();   /* cascades op, layer, forward */
        if (q36_cctv_test_fwd_open() || q36_cctv_test_observing())
            return fail(which, "open envelopes stranded");
        record_emit(op_task, C30E_TASK_CANCELLED);
        record_emit(layer_task, C30E_TASK_CANCELLED);
        record_emit(fwd_task, C30E_TASK_CANCELLED);
        record_emit(id->task_id, C30E_TASK_CANCELLED);
        q36_cctv_test_mark_control(1);
        q36_cctv_test_finish(Q36_CCTV_CANCELLED);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev) return fail(which, "evidence unavailable");
        if (ev->event_count != 9)
            return fail(which, "cancellation footage size (9)");
        if (audit_footage(which, ev)) return 1;
        int cancelled = 0, completed = 0;
        for (size_t i = 0; i < ev->event_count; i++) {
            if (ev->events[i].hdr.task_id == id->task_id) continue;
            if (ev->events[i].task.task_state == C30E_TASK_CANCELLED)
                cancelled++;
            if (ev->events[i].task.task_state == C30E_TASK_COMPLETED)
                completed++;
        }
        if (cancelled != 3)
            return fail(which, "three computational cancellations");
        if (completed != 0)
            return fail(which, "no computational completion fabricated");
        return 0;
    }

    if (!strcmp(which, "partial-failure")) {
        /* An emission failure mid-forward is recorded explicitly, stops
         * further observation, and never alters the computational sequence:
         * the remaining boundaries complete as no-ops. The forward, layer and
         * operation begins succeed; the injected commit refusal lands on the
         * operation's first terminal record. */
        q36_cctv_test_phase_set(Q36_CCTV_PHASE_PREFILL);
        q36_cctv_test_forward_enter(&tc.cfg, 17);
        if (!q36_cctv_test_observing())
            return fail(which, "forward not observed");
        if (!q36_cctv_test_layer_enter(0))
            return fail(which, "layer not observed");
        if (!q36_cctv_test_op_enter(0, tc.is_attn[0]))
            return fail(which, "operation not observed");
        c30e_cctv_capture_test_fail_operations(
            C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
        q36_cctv_test_op_leave();   /* the injected commit refusal lands here */
        if (q36_cctv_test_observing())
            return fail(which, "observation must stop after the failure");
        /* The remaining boundaries are inert no-ops; inference continues. */
        q36_cctv_test_moe_enter(0);
        q36_cctv_test_moe_leave();
        q36_cctv_test_layer_leave();
        q36_cctv_test_forward_leave();
        record_emit(id->task_id, C30E_TASK_COMPLETED);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev) return fail(which, "evidence unavailable");
        if (!ev->emission_loss ||
            ev->scope.disposition != C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE)
            return fail(which, "emission failure explicit");
        if (!ev->scope.unexpected_loss)
            return fail(which, "loss marked unexpected");
        if (ev->quality_status != C30E_CCTV_CAPTURE_EMISSION_LOSS)
            return fail(which, "quality records the degradation");
        return 0;
    }

    if (!strcmp(which, "privacy-ownership")) {
        g_record = 1;
        if (drive_forward(&tc, 32, Q36_CCTV_PHASE_PREFILL) != 0)
            return fail(which, "first forward not observed");
        if (drive_forward(&tc, 1, Q36_CCTV_PHASE_DECODE) != 0)
            return fail(which, "second forward not observed");
        record_emit(id->task_id, C30E_TASK_COMPLETED);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
        if (!ev) return fail(which, "evidence unavailable");
        /* Privacy: only allowlisted computational labels are present. */
        static const char *const allowed[5] = {
            "forward", "layer", "attention", "deltanet", "moe"};
        for (size_t i = 0; i < ev->event_count; i++) {
            const char *sym = (const char *)ev->events[i].task.source_symbol;
            if (sym[0] == 0) continue;   /* lifecycle record */
            int ok = 0;
            for (int a = 0; a < 5; a++)
                if (strcmp(sym, allowed[a]) == 0) ok = 1;
            if (!ok) return fail(which, "only allowlisted labels present");
        }
        if (audit_footage(which, ev)) return 1;
        /* Ownership/cleanup: context released, recorder OFF, one-shot spent. */
        if (q36_cctv_test_retained_context())
            return fail(which, "context not released");
        if (c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF)
            return fail(which, "recorder not released");
        if (q36_cctv_test_select())
            return fail(which, "subsequent request restarted observation");
        return 0;
    }

    return fail(which, "unknown case");
}