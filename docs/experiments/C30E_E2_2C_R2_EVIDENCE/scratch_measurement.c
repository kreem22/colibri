#include "c/c30e_cctv_validator.c"
#include <stdio.h>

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
#undef ADD
    printf("sizeof obs=%zu exp=%zu producer=%zu context=%zu pair=%zu "
           "parent=%zu task_slot=%zu task_node=%zu edge_slot=%zu "
           "dep_edge=%zu size_t=%zu\n",
           sizeof(v_obs_slot), sizeof(v_exp_slot), sizeof(v_prod_slot),
           sizeof(v_context_slot), sizeof(v_pair),
           sizeof(v_parent_observation), sizeof(v_task_slot),
           sizeof(v_task_node), sizeof(v_edge_slot), sizeof(v_dep_edge),
           sizeof(size_t));
    printf("maximum validator scratch bytes=%llu MiB=%.6f\n",
           (unsigned long long)total, (double)total / (1024.0 * 1024.0));
    return total > C30E_V_MAX_SCRATCH_BYTES;
}
