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
    return 0;
}
