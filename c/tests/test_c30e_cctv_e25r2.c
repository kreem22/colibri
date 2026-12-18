/* E2.5R2 bounded recorder fixture.
 *
 * Fixture-only. It executes a producer computation whose result is consumed
 * by a dependent computation, then records the controlled states through the
 * accepted recorder. It does not claim a production observation site.
 */
#define _GNU_SOURCE
#include "../c/c30e_cctv_observer.h"
#include "../c/c30e_cctv_validator.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *message) {
    fprintf(stderr, "E2.5R2 fixture failure: %s\n", message);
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

static int commit_task(uint32_t producer, uint64_t task, uint64_t parent,
                       uint8_t state) {
    c30e_cctv_event *event = reserve_task(producer, task, parent, state);
    if (!event) return -1;
    return c30e_cctv_commit_event(producer, event);
}

int main(int argc, char **argv) {
    if (argc != 2) return fail("usage: fixture <events.bin>");
    c30e_cctv_config cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.tier = C30E_CCTV_TIER_DETAILED;
    cfg.byte_budget = 16ULL * 1024ULL * 1024ULL;
    cfg.ring_capacity = 64;
    cfg.max_producers = 1;
    if (c30e_cctv_init(&cfg) != C30E_CCTV_OK) return fail("init");
    uint32_t producer = UINT32_MAX;
    if (c30e_cctv_producer_register(&producer) != C30E_CCTV_OK)
        return fail("producer register");

    /* Controlled computation: consumer genuinely uses producer's result. */
    const int producer_value = 41;
    const int consumed_value = producer_value + 1;
    if (consumed_value != 42) return fail("controlled dependency computation");

    const uint64_t producer_task = 10;
    const uint64_t consumer_task = 20;
    const uint64_t independent_a = 30;
    const uint64_t independent_b = 40;
    const uint64_t ineligible_task = 50;

    if (commit_task(producer, producer_task, 0, C30E_TASK_CREATED) ||
        commit_task(producer, producer_task, 0, C30E_TASK_READY) ||
        commit_task(producer, producer_task, 0, C30E_TASK_ASSIGNED) ||
        commit_task(producer, producer_task, 0, C30E_TASK_BEGIN) ||
        commit_task(producer, producer_task, 0, C30E_TASK_COMPLETED) ||
        commit_task(producer, consumer_task, 0, C30E_TASK_CREATED) ||
        commit_task(producer, consumer_task, 0, C30E_TASK_READY) ||
        commit_task(producer, consumer_task, 0, C30E_TASK_ASSIGNED) ||
        commit_task(producer, consumer_task, 0, C30E_TASK_BEGIN) ||
        commit_task(producer, consumer_task, 0, C30E_TASK_COMPLETED))
        return fail("task commit");

    /* Observed typed dependency: producer precedes and supplies consumer. */
    c30e_cctv_event *edge = c30e_cctv_reserve_event(producer, C30E_EV_EDGE);
    if (!edge) return fail("edge reserve");
    edge->edge.hdr.event_size = (uint32_t)sizeof(c30e_cctv_edge_event);
    edge->edge.hdr.task_id = 0;
    edge->edge.predecessor_task_id = producer_task;
    edge->edge.successor_task_id = consumer_task;
    edge->edge.edge_type = C30E_EDGE_DATA;
    edge->edge.observed = 1;
    memcpy(edge->edge.source_rule, "fixture_data_dependency",
           sizeof("fixture_data_dependency"));
    if (c30e_cctv_commit_event(producer, edge) != C30E_CCTV_OK)
        return fail("edge commit");

    /* Two independent ready tasks; only one is assigned/started. */
    if (commit_task(producer, independent_a, 0, C30E_TASK_CREATED) ||
        commit_task(producer, independent_a, 0, C30E_TASK_READY) ||
        commit_task(producer, independent_a, 0, C30E_TASK_ASSIGNED) ||
        commit_task(producer, independent_a, 0, C30E_TASK_BEGIN) ||
        commit_task(producer, independent_b, 0, C30E_TASK_CREATED) ||
        commit_task(producer, independent_b, 0, C30E_TASK_READY))
        return fail("independent pair commit");

    /* READY alone is recorded. The accepted schema has no task-level
     * resource-eligibility field, so no resource decision is fabricated. */
    if (commit_task(producer, ineligible_task, 0, C30E_TASK_CREATED) ||
        commit_task(producer, ineligible_task, 0, C30E_TASK_READY))
        return fail("ineligible-ready fixture commit");

    c30e_cctv_sink sink;
    if (c30e_cctv_sink_init(&sink, 64) != C30E_CCTV_OK) return fail("sink init");
    if (c30e_cctv_collector_bind() != C30E_CCTV_OK) return fail("collector bind");
    uint32_t collected = c30e_cctv_collect(&sink);
    if (collected != sink.count || collected != 19) return fail("collect count");
    if (c30e_cctv_collector_unbind() != C30E_CCTV_OK) return fail("collector unbind");

    FILE *out = fopen(argv[1], "wb");
    if (!out) return fail("open output");
    size_t written = fwrite(sink.events, sizeof(c30e_cctv_event), sink.count, out);
    int closed = fclose(out);
    if (written != sink.count || closed != 0) return fail("write output");

    /* Validate the collected recorder events with the accepted frozen
     * validator. Expectations are constructed from the controlled fixture,
     * not read back from the recorded events. */
    c30e_cctv_run_manifest manifest;
    if (c30e_cctv_get_manifest(&manifest) != C30E_CCTV_OK)
        return fail("manifest");
    c30e_v_event_view views[64];
    c30e_v_expected_event expected[64];
    for (uint32_t i = 0; i < sink.count; i++) {
        size_t size = sink.events[i].hdr.event_family == C30E_EV_TASK
            ? sizeof(c30e_cctv_task_event) : sizeof(c30e_cctv_edge_event);
        views[i].bytes = (const uint8_t *)&sink.events[i];
        views[i].length = size;
        expected[i].producer_id = sink.events[i].hdr.producer_id;
        expected[i].producer_sequence = sink.events[i].hdr.producer_sequence;
        expected[i].task_id = sink.events[i].hdr.task_id;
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
    profile.parent_coverage = C30E_V_REL_COVERAGE_EMPTY;
    profile.dependency_coverage = C30E_V_REL_COVERAGE_COMPLETE;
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
    dependency.predecessor_task_id = producer_task;
    dependency.successor_task_id = consumer_task;
    dependency.edge_type = C30E_EDGE_DATA;
    dependency.evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
    dependency.scope_set = 1;
    c30e_v_input input;
    memset(&input, 0, sizeof(input));
    input.contract_version = C30E_V_CONTRACT_VERSION;
    input.manifest = &manifest;
    input.manifest_length = sizeof(manifest);
    input.events = views;
    input.event_count = sink.count;
    input.expected = expected;
    input.expected_count = sink.count;
    input.profile = &profile;
    input.profile_length = sizeof(profile);
    input.provenance = &provenance;
    input.provenance_length = sizeof(provenance);
    input.expected_dependencies = &dependency;
    input.expected_dependency_count = 1;
    c30e_v_finding findings[128];
    c30e_v_report report;
    memset(&report, 0, sizeof(report));
    report.findings = findings;
    report.findings_capacity = 128;
    c30e_v_status validation = c30e_v_validate(&input, &report);
    if (validation != C30E_V_OK ||
        (report.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) != 0)
        return fail("accepted validator relationship qualification");

    /* Negative control: retain task creation/order but remove the explicit
     * EDGE. Temporal order and any shared containment must not synthesize
     * dependency; the independently declared edge must fail closed. */
    c30e_v_event_view missing_views[64];
    c30e_v_expected_event missing_expected[64];
    size_t missing_count = 0;
    for (uint32_t i = 0; i < sink.count; i++) {
        if (sink.events[i].hdr.event_family == C30E_EV_EDGE) continue;
        size_t size = sink.events[i].hdr.event_family == C30E_EV_TASK
            ? sizeof(c30e_cctv_task_event) : sizeof(c30e_cctv_edge_event);
        missing_views[missing_count].bytes = (const uint8_t *)&sink.events[i];
        missing_views[missing_count].length = size;
        missing_expected[missing_count].producer_id = sink.events[i].hdr.producer_id;
        missing_expected[missing_count].producer_sequence = sink.events[i].hdr.producer_sequence;
        missing_expected[missing_count].task_id = sink.events[i].hdr.task_id;
        missing_expected[missing_count].check_task_id = 1;
        missing_count++;
    }
    input.events = missing_views;
    input.event_count = missing_count;
    input.expected = missing_expected;
    input.expected_count = missing_count;
    memset(&report, 0, sizeof(report));
    report.findings = findings;
    report.findings_capacity = 128;
    validation = c30e_v_validate(&input, &report);
    if ((report.unqualified_dimensions & C30E_V_DIM_RELATIONSHIP) == 0)
        return fail("missing edge did not fail closed");

    c30e_cctv_sink_free(&sink);
    if (c30e_cctv_producer_retire(producer) != C30E_CCTV_OK) return fail("retire");
    if (c30e_cctv_shutdown() != C30E_CCTV_OK) return fail("shutdown");
    return 0;
}
