#include "c30e_cctv_capture.h"

#include <inttypes.h>
#include <stdio.h>

static int run_profile(uint32_t requested, uint32_t sink_capacity,
                       uint32_t expected_ring) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = requested;
    cfg.sink_capacity = sink_capacity;

    c30e_cctv_capture *capture = NULL;
    c30e_cctv_capture_context_init(&capture, &cfg);
    if (!capture ||
        c30e_cctv_capture_begin(capture) != C30E_CCTV_CAPTURE_OK) return 1;
    c30e_cctv_evidence *evidence = NULL;
    if (c30e_cctv_capture_finalize(capture, &evidence) !=
            C30E_CCTV_CAPTURE_OK ||
        !evidence || evidence->manifest.ring_capacity != expected_ring ||
        evidence->manifest.registry_slots != 1 ||
        evidence->manifest.buffer_capacity_events != expected_ring ||
        evidence->manifest.buffer_capacity_bytes > cfg.recorder_byte_budget)
        return 2;
    c30e_cctv_capture_evidence_release(evidence);
    return c30e_cctv_capture_context_destroy(&capture) ==
                   C30E_CCTV_CAPTURE_OK ? 0 : 3;
}

/* R2 B1-F02: dedicated default foundation profile. The figures previously
 * reported in the handover (32,912 recorder / 32,256 sink / 1,081,640 bound)
 * belong to t01's 64-slot ring, not to this 1,024-slot profile. */
static int run_default_profile(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    if (cfg.ring_capacity != 1024u || cfg.sink_capacity != 1023u ||
        c30e_cctv_capture_usable_ring_capacity(cfg.ring_capacity) != 1023u ||
        cfg.recorder_byte_budget != (1ULL * 1024ULL * 1024ULL) ||
        cfg.byte_budget != C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX)
        return 1;

    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    c30e_cctv_capture *capture = NULL;
    c30e_cctv_capture_context_init(&capture, &cfg);
    if (!capture) return 2;
    if (c30e_cctv_capture_begin(capture) != C30E_CCTV_CAPTURE_OK) return 3;
    c30e_cctv_evidence *ev = NULL;
    if (c30e_cctv_capture_finalize(capture, &ev) != C30E_CCTV_CAPTURE_OK || !ev)
        return 4;
    if (ev->manifest.ring_capacity != 1024u ||
        ev->manifest.registry_slots != 1u ||
        ev->manifest.buffer_capacity_events != 1024u ||
        ev->sink_allocation_bytes != (uint64_t)1023u * sizeof(c30e_cctv_event) ||
        ev->recorder_allocated_bytes != ev->manifest.buffer_capacity_bytes ||
        ev->recorder_allocated_bytes > cfg.recorder_byte_budget ||
        ev->aggregate_allocation_bound !=
            ev->recorder_allocation_limit + ev->sink_allocation_bytes +
                ev->context_allocation_bytes + ev->evidence_allocation_bytes ||
        ev->aggregate_allocation_bound > C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX)
        return 5;
    printf("default-profile ring_slots=%" PRIu32 " usable_events=%" PRIu64
           " registry_slots=%" PRIu32 " sink_entries=%" PRIu32
           " recorder_sub_budget=%" PRIu64
           " recorder_manifest_bytes=%" PRIu64 " sink_bytes=%" PRIu64
           " context_bytes=%" PRIu64 " evidence_bytes=%" PRIu64
           " aggregate_bound=%" PRIu64 " ceiling=%" PRIu64 "\n",
           ev->manifest.ring_capacity,
           c30e_cctv_capture_usable_ring_capacity(ev->manifest.ring_capacity),
           ev->manifest.registry_slots, 1023u, ev->recorder_allocation_limit,
           ev->recorder_allocated_bytes, ev->sink_allocation_bytes,
           ev->context_allocation_bytes, ev->evidence_allocation_bytes,
           ev->aggregate_allocation_bound,
           (uint64_t)C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX);
    c30e_cctv_capture_evidence_release(ev);
    return c30e_cctv_capture_context_destroy(&capture) ==
                   C30E_CCTV_CAPTURE_OK ? 0 : 6;
}

int main(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    if (cfg.ring_capacity != 1024 || cfg.sink_capacity != 1023 ||
        c30e_cctv_capture_usable_ring_capacity(cfg.ring_capacity) != 1023)
        return 1;

    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.byte_budget = 1024;
    c30e_cctv_capture *capture = NULL;
    c30e_cctv_capture_context_init(&capture, &cfg);
    if (capture) return 2;

    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 17;
    cfg.sink_capacity = 30;
    capture = NULL;
    c30e_cctv_capture_context_init(&capture, &cfg);
    if (capture) return 3;

    if (run_profile(17, 31, 32) != 0) return 4;
    if (run_default_profile() != 0) return 7;
    puts("resource: 1024/1023 default; one registry; normalized capacity and bounds pass");
    return 0;
}
