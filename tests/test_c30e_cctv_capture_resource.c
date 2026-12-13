#include "c30e_cctv_capture.h"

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
    return c30e_cctv_capture_context_destroy(capture) ==
                   C30E_CCTV_CAPTURE_OK ? 0 : 3;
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
    puts("resource: 1024/1023 default; one registry; normalized capacity and bounds pass");
    return 0;
}
