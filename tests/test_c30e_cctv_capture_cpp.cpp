#include "c30e_cctv_capture.h"
#include "c30e_cctv_capture.h"

#include <cstring>

int main() {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 8;
    cfg.sink_capacity = 7;

    c30e_cctv_capture *capture = nullptr;
    c30e_cctv_capture_context_init(&capture, &cfg);
    if (!capture ||
        c30e_cctv_capture_begin(capture) != C30E_CCTV_CAPTURE_OK ||
        c30e_cctv_capture_emit_task_state(capture, C30E_TASK_COMPLETED) !=
            C30E_CCTV_CAPTURE_OK) return 1;

    c30e_cctv_evidence *evidence = nullptr;
    if (c30e_cctv_capture_finalize(capture, &evidence) !=
            C30E_CCTV_CAPTURE_OK ||
        !evidence || !evidence->final_snapshot_available ||
        evidence->event_count != 1 ||
        std::memcmp(evidence->snapshot_run_id,
                    evidence->manifest.run_id, 16) != 0) return 2;

    c30e_cctv_capture_evidence_release(evidence);
    return c30e_cctv_capture_context_destroy(&capture) ==
                   C30E_CCTV_CAPTURE_OK ? 0 : 3;
}
