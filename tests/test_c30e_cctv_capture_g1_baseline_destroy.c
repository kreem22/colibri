/* Build only against the unchanged R2 adapter: isolated destroy ambiguity. */
#include "c30e_cctv_capture.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc != 2 || (strcmp(argv[1], "released") &&
                      strcmp(argv[1], "retained"))) return 2;
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 16;
    cfg.sink_capacity = 15;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    if (!ctx || c30e_cctv_capture_begin(ctx) != C30E_CCTV_CAPTURE_OK ||
        c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED) !=
            C30E_CCTV_CAPTURE_OK) return 3;
    c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_COLLECT |
                                           C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
    c30e_cctv_evidence *ev = NULL;
    int fin = c30e_cctv_capture_finalize(ctx, &ev);
    if (fin != C30E_CCTV_CAPTURE_FINALIZE_FAILED || ev) return 4;
    if (!strcmp(argv[1], "retained"))
        c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
    else
        c30e_cctv_capture_test_reset();
    int result = c30e_cctv_capture_context_destroy(ctx);
    /* Do not dereference ctx: the released case freed it. An active owned
       recorder demonstrates retention; OFF demonstrates successful teardown. */
    int tier = c30e_cctv_get_tier();
    int owner = c30e_cctv_collector_is_owner();
    c30e_cctv_stats stats = {0};
    c30e_cctv_get_stats(&stats);
    printf("case=%s finalize=%d evidence=none destroy=%d tier=%d "
           "collector_owner=%d pending=%llu outstanding=%llu\n",
           argv[1], fin, result, tier, owner,
           (unsigned long long)stats.pending,
           (unsigned long long)stats.outstanding);
    if (result != C30E_CCTV_CAPTURE_FINALIZE_FAILED) return 5;
    if (!strcmp(argv[1], "released"))
        return tier == C30E_CCTV_TIER_OFF && !owner ? 0 : 6;
    /* Deliberately exit the isolated process with retained ownership. No
       unsupported retry-budget reset or force-free is performed. */
    return tier == C30E_CCTV_TIER_DETAILED && owner && stats.pending == 1 ? 0 : 7;
}
