/*
 * Reproduces B1-F01 against the reviewed, unmodified E2.3b1 adapter.
 * Compile with c/c30e_cctv_capture.[ch] extracted from commit
 * 6ce24d116e4cf86cdb12a9ae211c354c54f556fc and the unchanged accepted
 * recorder. A successful run demonstrates the defect; this is not a
 * post-fix regression test.
 */
#include "c30e_cctv_capture.h"

#include <stdio.h>
#include <string.h>

static int start_foreign(c30e_cctv_config *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->tier = C30E_CCTV_TIER_DETAILED;
    cfg->byte_budget = C30E_CCTV_DEFAULT_BYTE_BUDGET;
    cfg->ring_capacity = 256;
    cfg->max_producers = C30E_CCTV_MAX_PRODUCERS;
    return c30e_cctv_init(cfg);
}

static int no_owner_case(void) {
    c30e_cctv_config cfg;
    if (start_foreign(&cfg) != C30E_CCTV_OK) return 1;

    c30e_cctv_capture_config adapter_cfg;
    c30e_cctv_capture_config_set_defaults(&adapter_cfg);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &adapter_cfg);
    if (!ctx || c30e_cctv_capture_begin(ctx) != C30E_CCTV_CAPTURE_OK) return 2;
    c30e_cctv_capture_context_destroy(ctx);

    if (c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF) return 3;
    fprintf(stderr, "BASELINE DEFECT: adapter adopted and shut down an idle foreign recorder\n");
    return 0;
}

static int occupied_producer_case(void) {
    c30e_cctv_config cfg;
    if (start_foreign(&cfg) != C30E_CCTV_OK) return 1;
    uint32_t foreign_id = UINT32_MAX;
    if (c30e_cctv_producer_register(&foreign_id) != C30E_CCTV_OK) return 2;

    c30e_cctv_capture_config adapter_cfg;
    c30e_cctv_capture_config_set_defaults(&adapter_cfg);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &adapter_cfg);
    c30e_cctv_stats before, after;
    c30e_cctv_get_stats(&before);
    if (!ctx) return 3;
    (void)c30e_cctv_capture_begin(ctx);
    c30e_cctv_get_stats(&after);
    c30e_cctv_capture_context_destroy(ctx);

    if (after.registrations != before.registrations + 1u ||
        c30e_cctv_get_tier() != C30E_CCTV_TIER_DETAILED) return 4;
    fprintf(stderr, "BASELINE DEFECT: adapter mutated occupied foreign producer registry\n");
    if (c30e_cctv_producer_retire(foreign_id) != C30E_CCTV_OK) return 5;
    return c30e_cctv_shutdown() == C30E_CCTV_OK ? 0 : 6;
}

static int bound_collector_case(void) {
    c30e_cctv_config cfg;
    if (start_foreign(&cfg) != C30E_CCTV_OK) return 1;
    if (c30e_cctv_collector_bind() != C30E_CCTV_OK) return 2;

    c30e_cctv_capture_config adapter_cfg;
    c30e_cctv_capture_config_set_defaults(&adapter_cfg);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &adapter_cfg);
    c30e_cctv_stats before, after;
    c30e_cctv_get_stats(&before);
    if (!ctx) return 3;
    (void)c30e_cctv_capture_begin(ctx);
    c30e_cctv_get_stats(&after);
    c30e_cctv_capture_context_destroy(ctx);

    if (after.shutdown_refusals <= before.shutdown_refusals ||
        !c30e_cctv_collector_is_owner()) return 4;
    fprintf(stderr, "BASELINE DEFECT: adapter touched foreign-bound recorder lifecycle counters\n");
    if (c30e_cctv_collector_unbind() != C30E_CCTV_OK) return 5;
    return c30e_cctv_shutdown() == C30E_CCTV_OK ? 0 : 6;
}

int main(void) {
    int rc = no_owner_case();
    if (rc != 0) {
        fprintf(stderr, "baseline idle-recorder case failed at step %d\n", rc);
        return 1;
    }
    rc = occupied_producer_case();
    if (rc != 0) {
        fprintf(stderr, "baseline occupied-producer case failed at step %d\n", rc);
        return 1;
    }
    rc = bound_collector_case();
    if (rc != 0) {
        fprintf(stderr, "baseline bound-collector case failed at step %d\n", rc);
        return 1;
    }
    fprintf(stderr, "BASELINE OWNERSHIP COUNTEREXAMPLES: 3/3 reproduced\n");
    return 0;
}
