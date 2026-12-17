/* E2.3c1-M5B: qualification-only layout facts for read-only LLDB extraction. */
#include <stdio.h>
#include <stddef.h>
#include "../c30e_cctv_capture.h"
int main(void) {
    printf("evidence_size=%zu\n", sizeof(c30e_cctv_evidence));
    printf("event_size=%zu\n", sizeof(c30e_cctv_event));
    printf("manifest_size=%zu\n", sizeof(c30e_cctv_run_manifest));
    printf("stats_size=%zu\n", sizeof(c30e_cctv_stats));
    printf("event_count_offset=%zu\n", offsetof(c30e_cctv_evidence, event_count));
    printf("events_offset=%zu\n", offsetof(c30e_cctv_evidence, events));
    printf("manifest_offset=%zu\n", offsetof(c30e_cctv_evidence, manifest));
    printf("stats_offset=%zu\n", offsetof(c30e_cctv_evidence, final_stats));
    printf("quality_status_offset=%zu\n", offsetof(c30e_cctv_evidence, quality_status));
    printf("final_snapshot_available_offset=%zu\n", offsetof(c30e_cctv_evidence, final_snapshot_available));
    printf("abandoned_offset=%zu\n", offsetof(c30e_cctv_evidence, abandoned));
    printf("emission_loss_offset=%zu\n", offsetof(c30e_cctv_evidence, emission_loss));
    printf("collection_failure_offset=%zu\n", offsetof(c30e_cctv_evidence, collection_failure));
    printf("sink_overflow_offset=%zu\n", offsetof(c30e_cctv_evidence, sink_overflow));
    printf("discarded_events_offset=%zu\n", offsetof(c30e_cctv_evidence, discarded_events));
    printf("cleanup_failed_offset=%zu\n", offsetof(c30e_cctv_evidence, cleanup_failed));
    printf("events_drained_offset=%zu\n", offsetof(c30e_cctv_evidence, events_drained));
    printf("emission_attempts_offset=%zu\n", offsetof(c30e_cctv_evidence, emission_attempts));
    printf("emission_refusals_offset=%zu\n", offsetof(c30e_cctv_evidence, emission_refusals));
    printf("aggregate_allocation_bound_offset=%zu\n", offsetof(c30e_cctv_evidence, aggregate_allocation_bound));
    printf("recorder_allocation_limit_offset=%zu\n", offsetof(c30e_cctv_evidence, recorder_allocation_limit));
    printf("recorder_allocated_bytes_offset=%zu\n", offsetof(c30e_cctv_evidence, recorder_allocated_bytes));
    printf("sink_allocation_bytes_offset=%zu\n", offsetof(c30e_cctv_evidence, sink_allocation_bytes));
    printf("context_allocation_bytes_offset=%zu\n", offsetof(c30e_cctv_evidence, context_allocation_bytes));
    printf("evidence_allocation_bytes_offset=%zu\n", offsetof(c30e_cctv_evidence, evidence_allocation_bytes));
    printf("collect_calls_offset=%zu\n", offsetof(c30e_cctv_evidence, collect_calls));
    printf("cleanup_error_mask_offset=%zu\n", offsetof(c30e_cctv_evidence, cleanup_error_mask));
    printf("capture_id_offset=%zu\n", offsetof(c30e_cctv_evidence, capture_id));
    printf("snapshot_run_id_offset=%zu\n", offsetof(c30e_cctv_evidence, snapshot_run_id));
    printf("request_sequence_offset=%zu\n", offsetof(c30e_cctv_evidence, request_sequence));
    printf("forward_id_offset=%zu\n", offsetof(c30e_cctv_evidence, forward_id));
    printf("task_id_offset=%zu\n", offsetof(c30e_cctv_evidence, task_id));
    printf("scope_offset=%zu\n", offsetof(c30e_cctv_evidence, scope));
    printf("scope_size=%zu\n", sizeof(c30e_cctv_capture_scope));
    printf("run_id_bytes=%d\n", C30E_CCTV_RUN_ID_BYTES);
    return 0;
}
