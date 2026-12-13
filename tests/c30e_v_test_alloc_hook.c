#include <stddef.h>
#include <stdlib.h>

static size_t allocations_before_failure;
static int failure_armed;

void c30e_v_test_alloc_fail_after(size_t successful_allocations) {
    allocations_before_failure = successful_allocations;
    failure_armed = 1;
}

void c30e_v_test_alloc_fail_disable(void) {
    failure_armed = 0;
}

void *c30e_v_test_calloc(size_t count, size_t size) {
    if (failure_armed) {
        if (allocations_before_failure == 0) {
            failure_armed = 0;
            return NULL;
        }
        allocations_before_failure--;
    }
    return calloc(count, size);
}
