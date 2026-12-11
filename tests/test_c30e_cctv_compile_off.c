/*
 * C30e E2.1b — Fixture 1: actual compile-disabled argument non-evaluation.
 *
 * This translation unit MUST be compiled with C30E_CCTV_ENABLED=0 (or with
 * the macro undefined). The C30E_CCTV_EMIT_TAG macro then expands to
 * ((void)0), so its arguments are not evaluated at all.
 *
 * Build:
 *   clang -std=c11 -I../c -DC30E_CCTV_ENABLED=0 -o test_c30e_cctv_compile_off \
 *     test_c30e_cctv_compile_off.c
 *
 * Note: the observer implementation is intentionally NOT linked here. If
 * arguments were evaluated, the program would fail to link (undefined
 * reference to c30e_cctv_emit_tag) or the side effect would be observed.
 */

#include "../c/c30e_cctv_observer.h"
#include <stdio.h>

static volatile int g_side_effect = 0;

static uint32_t bump_id(void) { g_side_effect += 1; return 7; }
static uint64_t bump_tag(void) { g_side_effect += 100; return 99; }

int main(void) {
#if C30E_CCTV_COMPILE_ENABLED
    fprintf(stderr, "FAIL: fixture 1 must be built with C30E_CCTV_ENABLED=0\n");
    return 1;
#else
    /* Both argument expressions have side effects. With the disabled macro
     * they must not be evaluated. */
    C30E_CCTV_EMIT_TAG(bump_id(), bump_tag());
    if (g_side_effect != 0) {
        fprintf(stderr, "FAIL: disabled macro evaluated its arguments (%d)\n", g_side_effect);
        return 1;
    }
    fprintf(stderr, "PASS: compile-disabled macro did not evaluate arguments\n");
    return 0;
#endif
}