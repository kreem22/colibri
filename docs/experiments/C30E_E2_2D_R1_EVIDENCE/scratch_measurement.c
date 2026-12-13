#include "c/c30e_cctv_validator.c"
#include <stdio.h>

/* Maximum aggregate validator scratch payload; no temporal-only allowance. */
int main(void) {
    uint64_t total = 0;
#define ADD(count, type) total += (uint64_t)(count) * sizeof(type)
    ADD(131072, v_obs_slot);
    ADD(131072, v_exp_slot);
    ADD(131072, v_prod_slot);
    ADD(131072, v_context_slot);
    ADD(65536, v_pair);
    ADD(65536, v_parent_observation);
    ADD(65536, uint8_t);
    ADD(131072, v_task_slot);
    ADD(65536, v_task_node);
    ADD(131072, v_edge_slot);
    ADD(131072, v_edge_slot);
    ADD(65536, v_dep_edge);
    ADD(65536, size_t);
    ADD(65536, size_t);
    ADD(65536, size_t);
    ADD(65536, size_t);
    ADD(65536, v_task_time);
    ADD(131072, v_gpu_slot);
#undef ADD
    printf("sizeof task_time=%zu gpu=%zu\n",
           sizeof(v_task_time), sizeof(v_gpu_slot));
    printf("maximum validator scratch bytes=%llu MiB=%.6f ceiling=%llu\n",
           (unsigned long long)total, (double)total / (1024.0 * 1024.0),
           (unsigned long long)C30E_V_MAX_SCRATCH_BYTES);
    return total > C30E_V_MAX_SCRATCH_BYTES;
}
