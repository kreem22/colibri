/* E2.5R2R1 bounded recorder/validator fixture.
 *
 * Each scenario has an independently declared emission plan. Runtime producer
 * identity is obtained from the recorder allocation authority before any
 * observation. Producer sequence is derived from the accepted recorder
 * contract (one accepted reservation per committed emission), never by reading
 * collected events back into the expectation inventory.
 */
#define _GNU_SOURCE
#include "../c/c30e_cctv_observer.h"
#include "../c/c30e_cctv_validator.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_EVENTS 32
#define MAX_FINDINGS 128

typedef struct {
    uint8_t family;
    uint64_t task_id;
    uint64_t parent_task_id;
    uint8_t state;
    uint8_t edge_type;
    uint8_t observed;
    uint64_t work_units;
} emission_plan;

typedef struct {
    const char *name;
    const emission_plan *plan;
    size_t count;
    int has_dependency;
    int controlled_computation;
} scenario;

typedef struct {
    c30e_v_status status;
    uint32_t unqualified_dimensions;
    size_t findings_total;
    uint32_t finding_kinds[16];
    size_t finding_count;
    int corrupt_detected;
    uint32_t corrupt_kind;
    uint32_t corrupt_sequence;
} validation_result;

static int fail(const char *message) {
    fprintf(stderr, "E2.5R2R1 fixture failure: %s\n", message);
    return 1;
}

static c30e_cctv_event *reserve_task(uint32_t producer, uint64_t task,
                                     uint64_t parent, uint8_t state) {
    c30e_cctv_event *event = c30e_cctv_reserve_event(producer, C30E_EV_TASK);
    if (!event) return NULL;
    event->task.hdr.event_size = (uint32_t)sizeof(c30e_cctv_task_event);
    event->task.hdr.task_id = task;
    event->task.hdr.parent_task_id = parent;
    event->task.task_state = state;
    return event;
}

static int commit_task_units(uint32_t producer, uint64_t task, uint64_t parent,
                             uint8_t state, uint64_t work_units) {
    c30e_cctv_event *event = reserve_task(producer, task, parent, state);
    if (!event) return -1;
    event->task.work_units = work_units;
    return c30e_cctv_commit_event(producer, event);
}

static int run_controlled_computation(void) {
    const int producer_value = 41;
    const int consumed_value = producer_value + 1;
    return consumed_value == 42 ? 0 : -1;
}

static int cross_task_order_valid(const c30e_cctv_sink *sink,
                                  const scenario *sc) {
    if (strcmp(sc->name, "assigned_while_ready") != 0) return 1;
    int ready_410 = -1, ready_420 = -1, first_assignment = -1;
    for (uint32_t i = 0; i < sink->count; i++) {
        const c30e_cctv_event *e = &sink->events[i];
        if (e->hdr.event_family != C30E_EV_TASK) continue;
        if (e->task.hdr.task_id == 410 && e->task.task_state == C30E_TASK_READY)
            ready_410 = (int)i;
        if (e->task.hdr.task_id == 420 && e->task.task_state == C30E_TASK_READY)
            ready_420 = (int)i;
        if (e->task.task_state == C30E_TASK_ASSIGNED && first_assignment < 0)
            first_assignment = (int)i;
    }
    return ready_410 >= 0 && ready_420 >= 0 && first_assignment >= 0 &&
           ready_410 < first_assignment && ready_420 < first_assignment;
}

static const emission_plan dependency_plan[] = {
    {C30E_EV_TASK, 10, 0, C30E_TASK_CREATED, 0, 0, 41},
    {C30E_EV_TASK, 10, 0, C30E_TASK_READY, 0, 0, 41},
    {C30E_EV_TASK, 10, 0, C30E_TASK_ASSIGNED, 0, 0, 41},
    {C30E_EV_TASK, 10, 0, C30E_TASK_BEGIN, 0, 0, 41},
    {C30E_EV_TASK, 10, 0, C30E_TASK_COMPLETED, 0, 0, 41},
    {C30E_EV_TASK, 20, 0, C30E_TASK_CREATED, 0, 0, 42},
    {C30E_EV_TASK, 20, 0, C30E_TASK_READY, 0, 0, 42},
    {C30E_EV_TASK, 20, 0, C30E_TASK_ASSIGNED, 0, 0, 42},
    {C30E_EV_TASK, 20, 0, C30E_TASK_BEGIN, 0, 0, 42},
    {C30E_EV_TASK, 20, 0, C30E_TASK_COMPLETED, 0, 0, 42},
    {C30E_EV_EDGE, 0, 0, 0, C30E_EDGE_DATA, 1, 0},
    {C30E_EV_TASK, 30, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 30, 0, C30E_TASK_READY, 0, 0, 0},
    {C30E_EV_TASK, 30, 0, C30E_TASK_ASSIGNED, 0, 0, 0},
    {C30E_EV_TASK, 30, 0, C30E_TASK_BEGIN, 0, 0, 0},
    {C30E_EV_TASK, 40, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 40, 0, C30E_TASK_READY, 0, 0, 0},
};
static const emission_plan shared_parent_plan[] = {
    {C30E_EV_TASK, 100, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 110, 100, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 110, 100, C30E_TASK_READY, 0, 0, 0},
    {C30E_EV_TASK, 120, 100, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 120, 100, C30E_TASK_READY, 0, 0, 0},
};
static const emission_plan temporal_plan[] = {
    {C30E_EV_TASK, 210, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 210, 0, C30E_TASK_READY, 0, 0, 0},
    {C30E_EV_TASK, 210, 0, C30E_TASK_COMPLETED, 0, 0, 0},
    {C30E_EV_TASK, 220, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 220, 0, C30E_TASK_READY, 0, 0, 0},
    {C30E_EV_TASK, 220, 0, C30E_TASK_COMPLETED, 0, 0, 0},
};
static const emission_plan ready_pair_plan[] = {
    {C30E_EV_TASK, 310, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 310, 0, C30E_TASK_READY, 0, 0, 0},
    {C30E_EV_TASK, 320, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 320, 0, C30E_TASK_READY, 0, 0, 0},
};
static const emission_plan assigned_while_ready_plan[] = {
    {C30E_EV_TASK, 410, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 410, 0, C30E_TASK_READY, 0, 0, 0},
    {C30E_EV_TASK, 420, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 420, 0, C30E_TASK_READY, 0, 0, 0},
    {C30E_EV_TASK, 410, 0, C30E_TASK_ASSIGNED, 0, 0, 0},
    {C30E_EV_TASK, 410, 0, C30E_TASK_BEGIN, 0, 0, 0},
};
static const emission_plan created_without_ready_plan[] = {
    {C30E_EV_TASK, 510, 0, C30E_TASK_CREATED, 0, 0, 0},
};
static const emission_plan assignment_without_ready_plan[] = {
    {C30E_EV_TASK, 610, 0, C30E_TASK_CREATED, 0, 0, 0},
    {C30E_EV_TASK, 610, 0, C30E_TASK_ASSIGNED, 0, 0, 0},
};
static const emission_plan missing_edge_plan[] = {
    {C30E_EV_TASK, 10, 0, C30E_TASK_CREATED, 0, 0, 41},
    {C30E_EV_TASK, 10, 0, C30E_TASK_READY, 0, 0, 41},
    {C30E_EV_TASK, 10, 0, C30E_TASK_ASSIGNED, 0, 0, 41},
    {C30E_EV_TASK, 10, 0, C30E_TASK_BEGIN, 0, 0, 41},
    {C30E_EV_TASK, 10, 0, C30E_TASK_COMPLETED, 0, 0, 41},
    {C30E_EV_TASK, 20, 0, C30E_TASK_CREATED, 0, 0, 42},
    {C30E_EV_TASK, 20, 0, C30E_TASK_READY, 0, 0, 42},
    {C30E_EV_TASK, 20, 0, C30E_TASK_ASSIGNED, 0, 0, 42},
    {C30E_EV_TASK, 20, 0, C30E_TASK_BEGIN, 0, 0, 42},
    {C30E_EV_TASK, 20, 0, C30E_TASK_COMPLETED, 0, 0, 42},
};

static const scenario scenarios[] = {
    {"dependency", dependency_plan, sizeof(dependency_plan)/sizeof(dependency_plan[0]), 1, 1},
    {"shared_parent", shared_parent_plan, sizeof(shared_parent_plan)/sizeof(shared_parent_plan[0]), 0, 0},
    {"temporal", temporal_plan, sizeof(temporal_plan)/sizeof(temporal_plan[0]), 0, 0},
    {"ready_pair", ready_pair_plan, sizeof(ready_pair_plan)/sizeof(ready_pair_plan[0]), 0, 0},
    {"assigned_while_ready", assigned_while_ready_plan, sizeof(assigned_while_ready_plan)/sizeof(assigned_while_ready_plan[0]), 0, 0},
    {"created_without_ready", created_without_ready_plan, sizeof(created_without_ready_plan)/sizeof(created_without_ready_plan[0]), 0, 0},
    {"assignment_without_ready", assignment_without_ready_plan, sizeof(assignment_without_ready_plan)/sizeof(assignment_without_ready_plan[0]), 0, 0},
    {"missing_edge", missing_edge_plan, sizeof(missing_edge_plan)/sizeof(missing_edge_plan[0]), 1, 1},
};

static int reconcile(const c30e_cctv_sink *sink, const scenario *sc,
                     uint32_t producer) {
    if (sink->count != sc->count) return -1;
    for (size_t i = 0; i < sc->count; i++) {
        const c30e_cctv_event *e = &sink->events[i];
        const emission_plan *p = &sc->plan[i];
        if (e->hdr.event_family != p->family || e->hdr.producer_id != producer ||
            e->hdr.producer_sequence != (uint32_t)i) return -1;
        if (p->family == C30E_EV_TASK) {
            if (e->task.hdr.task_id != p->task_id ||
                e->task.hdr.parent_task_id != p->parent_task_id ||
                e->task.task_state != p->state ||
                e->task.work_units != p->work_units) return -1;
        } else {
            if (e->edge.hdr.task_id != 0 ||
                e->edge.predecessor_task_id != 10 ||
                e->edge.successor_task_id != 20 ||
                e->edge.edge_type != p->edge_type || e->edge.observed != p->observed ||
                strcmp(e->edge.source_rule, "fixture_data_dependency") != 0) return -1;
        }
    }
    return 0;
}

static int validate_scenario(const c30e_cctv_sink *sink, const scenario *sc,
                             uint32_t producer, int corrupt_control,
                             validation_result *result) {
    c30e_cctv_run_manifest manifest;
    if (c30e_cctv_get_manifest(&manifest) != C30E_CCTV_OK) return -1;
    c30e_v_event_view views[MAX_EVENTS];
    c30e_v_expected_event expected[MAX_EVENTS];
    for (size_t i = 0; i < sc->count; i++) {
        size_t size = sc->plan[i].family == C30E_EV_TASK
            ? sizeof(c30e_cctv_task_event) : sizeof(c30e_cctv_edge_event);
        views[i].bytes = (const uint8_t *)&sink->events[i];
        views[i].length = size;
        expected[i].producer_id = producer;
        expected[i].producer_sequence = (uint32_t)i;
        expected[i].task_id = sc->plan[i].task_id;
        expected[i].check_task_id = 1;
    }
    c30e_v_profile profile;
    memset(&profile, 0, sizeof(profile));
    profile.version = C30E_V_PROFILE_VERSION;
    profile.schema_version = C30E_CCTV_SCHEMA_VERSION;
    memcpy(profile.run_id, manifest.run_id, sizeof(profile.run_id));
    profile.supported_family_mask = (1u << (C30E_EV_TASK - 1)) |
                                     (1u << (C30E_EV_EDGE - 1));
    profile.required_dimensions = C30E_V_DIM_RELATIONSHIP;
    profile.wrap_policy = C30E_V_WRAP_NONWRAPPING_SCOPE;
    profile.require_expectations = 1;
    profile.require_snapshot = 1;
    profile.expectations_complete = 1;
    profile.task_existence_family_mask = 1u << (C30E_EV_TASK - 1);
    profile.task_required_lifecycle_mask = 0;
    profile.parent_absence_mode = C30E_V_PARENT_ZERO_ROOT;
    profile.task_coverage = C30E_V_REL_COVERAGE_COMPLETE;
    profile.parent_coverage = sc->name[0] == 's' ? C30E_V_REL_COVERAGE_COMPLETE : C30E_V_REL_COVERAGE_EMPTY;
    profile.dependency_coverage = sc->has_dependency ? C30E_V_REL_COVERAGE_COMPLETE : C30E_V_REL_COVERAGE_EMPTY;
    profile.supported_clock_domains = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
    profile.validity_policy = C30E_V_VALIDITY_BASELINE;
    c30e_v_provenance provenance;
    memset(&provenance, 0, sizeof(provenance));
    provenance.version = C30E_V_PROVENANCE_VERSION;
    memcpy(provenance.source_id, manifest.run_id, sizeof(provenance.source_id));
    memcpy(provenance.run_id, manifest.run_id, sizeof(provenance.run_id));
    provenance.snapshot_kind = C30E_V_SNAPSHOT_FINAL;
    provenance.expectations_independent = 1;
    provenance.order_guaranteed = 1;
    provenance.no_wrap_certified = 1;
    provenance.aggregate_count_trusted = 1;
    provenance.relationship_expectations_independent = 1;
    provenance.task_existence_independent = 1;
    c30e_v_expected_dependency dependency;
    memset(&dependency, 0, sizeof(dependency));
    dependency.predecessor_task_id = 10;
    dependency.successor_task_id = 20;
    dependency.edge_type = C30E_EDGE_DATA;
    dependency.evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
    dependency.scope_set = 1;
    c30e_v_input input;
    memset(&input, 0, sizeof(input));
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &manifest;
    input.manifest_length = sizeof(manifest);
    input.events = views;
    input.event_count = sink->count;
    input.expected = expected;
    input.expected_count = sink->count;
    input.profile = &profile;
    input.profile_length = sizeof(profile);
    input.provenance = &provenance;
    input.provenance_length = sizeof(provenance);
    input.expected_dependencies = sc->has_dependency ? &dependency : NULL;
    input.expected_dependency_count = sc->has_dependency ? 1 : 0;
    c30e_v_finding findings[MAX_FINDINGS];
    c30e_v_report report;
    memset(&report, 0, sizeof(report));
    report.findings = findings;
    report.findings_capacity = MAX_FINDINGS;
    c30e_v_status status = c30e_v_validate(&input, &report);
    memset(result, 0, sizeof(*result));
    result->status = status;
    result->unqualified_dimensions = report.unqualified_dimensions;
    result->findings_total = report.findings_total;
    result->finding_count = report.findings_written < 16 ? report.findings_written : 16;
    for (size_t i = 0; i < result->finding_count; i++)
        result->finding_kinds[i] = findings[i].kind;

    if (corrupt_control) {
        /* A copied identity/sequence corruption must not be able to redefine
         * the independent expectation. The validator must report a conflict. */
        c30e_cctv_event corrupted = sink->events[0];
        corrupted.hdr.producer_sequence ^= 1u;
        views[0].bytes = (const uint8_t *)&corrupted;
        views[0].length = sizeof(c30e_cctv_task_event);
        memset(&report, 0, sizeof(report));
        report.findings = findings;
        report.findings_capacity = MAX_FINDINGS;
        status = c30e_v_validate(&input, &report);
        int relevant = 0;
        for (size_t i = 0; i < report.findings_written; i++) {
            uint32_t kind = findings[i].kind;
            if ((kind == C30E_V_FK_DUPLICATE_KEY ||
                 kind == C30E_V_FK_CONFLICTING_PAYLOAD ||
                 kind == C30E_V_FK_EXPECTED_CONFLICT ||
                 kind == C30E_V_FK_EXPECTED_UNEXPECTED ||
                 kind == C30E_V_FK_SEQUENCE_GAP) &&
                findings[i].producer_sequence == corrupted.hdr.producer_sequence) {
                relevant = 1;
                result->corrupt_kind = kind;
                result->corrupt_sequence = findings[i].producer_sequence;
                break;
            }
        }
        result->corrupt_detected = relevant;
        if (!relevant) return -1;
    }
    if (sc->has_dependency) {
        int relationship_qualified = status == C30E_V_OK &&
            (report.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) == 0;
        if (sc->name[0] == 'd' && !relationship_qualified) return -1;
        if (sc->name[0] == 'm' && relationship_qualified) return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3) return fail("usage: fixture <scenario> <events.bin>");
    const scenario *sc = NULL;
    for (size_t i = 0; i < sizeof(scenarios)/sizeof(scenarios[0]); i++) {
        if (strcmp(argv[1], scenarios[i].name) == 0) { sc = &scenarios[i]; break; }
    }
    if (!sc) return fail("unknown scenario");
    if (sc->controlled_computation && run_controlled_computation() != 0)
        return fail("controlled producer/consumer computation");

    c30e_cctv_config cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.tier = C30E_CCTV_TIER_DETAILED;
    cfg.byte_budget = 16ULL * 1024ULL * 1024ULL;
    cfg.ring_capacity = 64;
    cfg.max_producers = 1;
    if (c30e_cctv_init(&cfg) != C30E_CCTV_OK) return fail("init");
    uint32_t producer = UINT32_MAX;
    if (c30e_cctv_producer_register(&producer) != C30E_CCTV_OK) return fail("producer register");

    for (size_t i = 0; i < sc->count; i++) {
        const emission_plan *p = &sc->plan[i];
        if (p->family == C30E_EV_TASK) {
            if (commit_task_units(producer, p->task_id, p->parent_task_id, p->state,
                                  p->work_units) != C30E_CCTV_OK)
                return fail("task commit");
        } else {
            c30e_cctv_event *edge = c30e_cctv_reserve_event(producer, C30E_EV_EDGE);
            if (!edge) return fail("edge reserve");
            edge->edge.hdr.event_size = (uint32_t)sizeof(c30e_cctv_edge_event);
            edge->edge.hdr.task_id = 0;
            edge->edge.predecessor_task_id = 10;
            edge->edge.successor_task_id = 20;
            edge->edge.edge_type = C30E_EDGE_DATA;
            edge->edge.observed = 1;
            memcpy(edge->edge.source_rule, "fixture_data_dependency", sizeof("fixture_data_dependency"));
            if (c30e_cctv_commit_event(producer, edge) != C30E_CCTV_OK) return fail("edge commit");
        }
    }

    c30e_cctv_sink sink;
    if (c30e_cctv_sink_init(&sink, MAX_EVENTS) != C30E_CCTV_OK) return fail("sink init");
    if (c30e_cctv_collector_bind() != C30E_CCTV_OK) return fail("collector bind");
    uint32_t collected = c30e_cctv_collect(&sink);
    if (collected != sink.count) return fail("collect count");
    if (c30e_cctv_collector_unbind() != C30E_CCTV_OK) return fail("collector unbind");
    if (reconcile(&sink, sc, producer) != 0) return fail("independent reconciliation");
    if (!cross_task_order_valid(&sink, sc)) return fail("cross-task ordering");
    validation_result validation;
    if (validate_scenario(&sink, sc, producer, 0, &validation) != 0)
        return fail("validator result");

    FILE *out = fopen(argv[2], "wb");
    if (!out) return fail("open output");
    size_t written = fwrite(sink.events, sizeof(c30e_cctv_event), sink.count, out);
    int closed = fclose(out);
    if (written != sink.count || closed != 0) return fail("write output");

    if (sc->name[0] == 'd' || sc->name[0] == 'm') {
        validation_result corruption;
        if (validate_scenario(&sink, sc, producer, 1, &corruption) != 0)
            return fail("corrupt control");
        printf("{\"scenario\":\"%s\",\"validator_status\":%d,"
               "\"unqualified_dimensions\":%u,\"findings_total\":%zu,"
               "\"finding_kinds\":[",
               sc->name, (int)validation.status,
               validation.unqualified_dimensions, validation.findings_total);
        for (size_t i = 0; i < validation.finding_count; i++)
            printf("%s\"%s\"", i ? "," : "",
                   c30e_v_finding_kind_name((c30e_v_finding_kind)validation.finding_kinds[i]));
        printf("],\"corrupt_control\":{\"detected\":%s,\"kind\":\"%s\","
               "\"producer_sequence\":%u}}\n",
               corruption.corrupt_detected ? "true" : "false",
               c30e_v_finding_kind_name((c30e_v_finding_kind)corruption.corrupt_kind),
               corruption.corrupt_sequence);
    } else {
        printf("{\"scenario\":\"%s\",\"validator_status\":%d,"
               "\"unqualified_dimensions\":%u,\"findings_total\":%zu,"
               "\"finding_kinds\":[",
               sc->name, (int)validation.status,
               validation.unqualified_dimensions, validation.findings_total);
        for (size_t i = 0; i < validation.finding_count; i++)
            printf("%s\"%s\"", i ? "," : "",
                   c30e_v_finding_kind_name((c30e_v_finding_kind)validation.finding_kinds[i]));
        printf("]}\n");
    }
    c30e_cctv_sink_free(&sink);
    if (c30e_cctv_producer_retire(producer) != C30E_CCTV_OK) return fail("retire");
    if (c30e_cctv_shutdown() != C30E_CCTV_OK) return fail("shutdown");
    return 0;
}
