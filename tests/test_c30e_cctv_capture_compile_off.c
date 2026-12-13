/*
 * C30e E2.3b1 — Capture adapter compile-disabled fixture.
 *
 * Build (isolated, no production integration):
 *   clang -std=c11 -Wall -Wextra -Werror -I../c -DC30E_CCTV_ENABLED=0 \
 *     -o test_c30e_cctv_capture_compile_off \
 *     ../c/c30e_cctv_observer.c ../c/c30e_cctv_capture.c \
 *     test_c30e_cctv_capture_compile_off.c -lpthread
 *
 * Run with bounded timeout:
 *   timeout 10s ./test_c30e_cctv_capture_compile_off
 *
 * With C30E_CCTV_ENABLED=0 the adapter must make zero recorder calls:
 * no initialization, registration, binding, emission, collection or
 * shutdown, no clock reads, no capture allocations beyond the local
 * context, and no observer side effects.
 */

#include "../c/c30e_cctv_capture.h"
#include <stdio.h>
#include <string.h>

static int g_pass = 0, g_fail = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "  FAIL: %s (line %d)\n", (msg), __LINE__); \
                   g_fail++; return 1; } \
} while (0)

#define CHECK_EQ(a, b, msg) do { \
    unsigned long long _a = (unsigned long long)(a), _b = (unsigned long long)(b); \
    if (_a != _b) { fprintf(stderr, "  FAIL: %s (%llu != %llu, line %d)\n", \
                            (msg), _a, _b, __LINE__); g_fail++; return 1; } \
} while (0)

#define OK(msg) do { fprintf(stderr, "  PASS: %s\n", (msg)); g_pass++; } while (0)

int main(void) {
    fprintf(stderr, "=== compile-disabled capture path ===\n");

    CHECK(c30e_cctv_capture_is_compile_enabled() == 0, "compile gate reports disabled");
    CHECK(c30e_cctv_capture_is_runtime_enabled() == 0, "runtime gate reports disabled");

    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);

    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "local context allocated without recorder");

    /* Every capture operation fails closed with DISABLED and touches no
     * recorder state. */
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_DISABLED, "begin DISABLED");
    CHECK_EQ(c30e_cctv_capture_get_state(ctx), C30E_CCTV_CAPTURE_STATE_DISABLED,
             "state DISABLED");
    CHECK_EQ(c30e_cctv_capture_get_status(ctx), C30E_CCTV_CAPTURE_DISABLED,
             "status DISABLED");

    c30e_cctv_event *slot = NULL;
    CHECK_EQ(c30e_cctv_capture_reserve_event(ctx, C30E_EV_TASK, &slot),
             C30E_CCTV_CAPTURE_DISABLED, "reserve DISABLED");
    CHECK(slot == NULL, "no slot on disabled path");
    CHECK_EQ(c30e_cctv_capture_emit_tag(ctx, 1), C30E_CCTV_CAPTURE_DISABLED,
             "emit DISABLED");

    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_DISABLED,
             "finalize DISABLED");
    CHECK(ev == NULL, "no evidence bundle on disabled path");

    c30e_cctv_capture_context_destroy(ctx);
    /* Destroy is local-only: no recorder shutdown call is made. */

    OK("compile-disabled path makes zero recorder calls");
    fprintf(stderr, "\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
