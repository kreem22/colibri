#include "c/c30e_cctv_validator.c"
#include <inttypes.h>
#include <stdio.h>

int main(void) {
    uint64_t total = 0;
#define ADD(count, type) do { \
    uint64_t n_ = (uint64_t)(count); \
    uint64_t size_ = (uint64_t)sizeof(type); \
    if (size_ != 0 && n_ > UINT64_MAX / size_) return 2; \
    uint64_t bytes_ = n_ * size_; \
    if (bytes_ > UINT64_MAX - total) return 2; \
    total += bytes_; \
    printf("%-24s count=%" PRIu64 " size=%" PRIu64 " bytes=%" PRIu64 "\n", \
           #type, n_, size_, bytes_); \
} while (0)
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
    printf("aggregate_payload_bytes=%" PRIu64
           " aggregate_payload_MiB=%.6f ceiling_bytes=%" PRIu64 "\n",
           total, (double)total / (1024.0 * 1024.0),
           (uint64_t)C30E_V_MAX_SCRATCH_BYTES);
    return total > C30E_V_MAX_SCRATCH_BYTES ? 1 : 0;
}
