/* Compile-disabled C linkage and zero-recorder-dependency control. */
#include "c30e_cctv_capture.h"
#include "c30e_cctv_capture.h"

#include <stdio.h>

int main(void) {
    if (c30e_cctv_capture_is_compile_enabled() != 0 ||
        c30e_cctv_capture_is_runtime_enabled() != 0) return 1;

    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    c30e_cctv_capture *a = NULL, *b = NULL;
    c30e_cctv_capture_context_init(&a, &cfg);
    c30e_cctv_capture_context_init(&b, &cfg);
    if (!a || a != b ||
        c30e_cctv_capture_get_state(a) != C30E_CCTV_CAPTURE_STATE_DISABLED ||
        c30e_cctv_capture_begin(a) != C30E_CCTV_CAPTURE_DISABLED ||
        c30e_cctv_capture_emit_task_state(a, C30E_TASK_COMPLETED) !=
            C30E_CCTV_CAPTURE_DISABLED) return 2;

    c30e_cctv_evidence *evidence = NULL;
    if (c30e_cctv_capture_finalize(a, &evidence) !=
            C30E_CCTV_CAPTURE_DISABLED ||
        evidence != NULL) return 3;

    /* Typed computational constructors are compile-OFF no-ops too: every
     * one reports DISABLED on the shared disabled handle without touching
     * the recorder or allocating. */
    c30e_cctv_capture_handle h = {0};
    if (c30e_cctv_capture_forward_begin(a, 1, C30E_PHASE_DECODE, &h) !=
        C30E_CCTV_CAPTURE_DISABLED)
        return 5;
    if (c30e_cctv_capture_envelope_begin(a, h, C30E_CAPTURE_LAYER, 0, &h) !=
        C30E_CCTV_CAPTURE_DISABLED)
        return 6;
    if (c30e_cctv_capture_envelope_end(a, h) !=
        C30E_CCTV_CAPTURE_DISABLED)
        return 7;
    if (c30e_cctv_capture_envelope_abort(a, h) !=
        C30E_CCTV_CAPTURE_DISABLED)
        return 8;
    /* The read-only forward-identity getter is a compile-OFF no-op too:
     * it reports DISABLED and never writes the output value. */
    uint32_t fwd = 1;
    if (c30e_cctv_capture_get_forward_identity(a, 0, &fwd) !=
        C30E_CCTV_CAPTURE_DISABLED || fwd != 1)
        return 9;

    if (c30e_cctv_capture_context_destroy(&a) !=
        C30E_CCTV_CAPTURE_DISABLED || a != NULL ||
        c30e_cctv_capture_context_destroy(&a) != C30E_CCTV_CAPTURE_OK ||
        c30e_cctv_capture_context_destroy(NULL) != C30E_CCTV_CAPTURE_INVALID_STATE)
        return 4;

    puts("compile-off: shared disabled handle, zero capture allocations, no recorder linkage");
    return 0;
}
