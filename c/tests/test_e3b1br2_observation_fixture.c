/*
 * E3B1BR2 — small model-free observation-connection fixture (test-side).
 *
 * Qualifies the ACTUAL debugger/extraction route without any model:
 *   - speaks the accepted M5BR2 protocol on live stdio pipes (the same
 *     READY/STAT/ACCEPT/DATA/DONE records the production server emits);
 *   - drives the GENUINE recorder/capture implementation (the unmodified
 *     c30e_cctv_observer.c / c30e_cctv_capture.c sources, compiled with
 *     production gating only - no test hooks, no fixture injection);
 *   - calls the GENUINE c30e_cctv_capture_evidence_release at the accepted
 *     release boundary, where the accepted LLDB extraction mechanism
 *     (c/tests/m5b_lldb.py) takes the read-only finalized-evidence dump;
 *   - reports E1 accounting on stderr in the accepted source report format.
 *
 * The accounting lines and the protocol payload are fixture behaviour: this
 * program is NOT a model, NOT a backend and NOT inference evidence. It
 * qualifies the observation connection (supervisor -> live pipes -> LLDB ->
 * release-boundary extraction -> provenance-bound fresh reader), never
 * computational participation.
 *
 * Build (test-side, production gating only):
 *   clang -O1 -DC30E_CCTV_ENABLED=1 -Ic \
 *       c/tests/test_e3b1br2_observation_fixture.c \
 *       c/c30e_cctv_observer.c c/c30e_cctv_capture.c -lpthread -o fixture
 *
 * Scenario selection (environment C30E_E3B1BR2_SCENARIO):
 *   normal          full protocol + capture + release, exit 0
 *   no_release      capture never finalizes/releases (extraction failure)
 *   protocol_break  malformed protocol record after the request
 *   bad_exit        full flow, inferior exit status 7
 *   hang            stalls before the request (deadline/cleanup control)
 */
#include "c30e_cctv_capture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void write_all(const char *data, size_t len) {
    size_t done = 0;
    while (done < len) {
        ssize_t n = write(STDOUT_FILENO, data + done, len - done);
        if (n <= 0) {
            /* The protocol endpoint disappeared; nothing sane is left to do. */
            _exit(3);
        }
        done += (size_t)n;
    }
}

static void emit(const char *text) { write_all(text, strlen(text)); }

/* Read exactly one newline-terminated protocol line (bounded). Returns the
 * length including the newline, or -1 when the endpoint closed/overflowed. */
static long read_line(char *buf, size_t capacity) {
    size_t total = 0;
    for (;;) {
        char c;
        ssize_t n = read(STDIN_FILENO, &c, 1);
        if (n <= 0) {
            return -1;
        }
        if (total + 1 >= capacity) {
            return -1;
        }
        buf[total++] = c;
        if (c == '\n') {
            buf[total] = '\0';
            return (long)total;
        }
    }
}

static int env_flag(const char *name) {
    const char *value = getenv(name);
    return value && value[0] == '1' && value[1] == '\0';
}

static const char *scenario(void) {
    const char *value = getenv("C30E_E3B1BR2_SCENARIO");
    return value ? value : "normal";
}

static void emit_accounting(void) {
    int metal = getenv("COLI_METAL_IQ2_XXS") && getenv("COLI_METAL_IQ2_XXS")[0] == '1';
    char line[1024];
    snprintf(line, sizeof line,
             "[qwen36 iq2] requested=%d backend_initialized=%d registration_state=%d "
             "confirmed_dispatched_completed_host_matrices=%d "
             "eligible_cpu_fallback_completed_matrices=%d pending_cpu=0 "
             "failed_attempt_submission=unknown snapshot=process_cumulative\n",
             metal, metal, metal, metal ? 4 : 0, metal ? 0 : 4);
    fputs(line, stderr);
    snprintf(line, sizeof line,
             "[qwen36 c30e-e1-iq2] operations=2 invalid=0 "
             "prefill=GPU:%d/CPU:%d/DISCARDED_GPU:0 decode=GPU:%d/CPU:%d/DISCARDED_GPU:0 "
             "units=output_row_dot_products\n",
             metal ? 4 : 0, metal ? 0 : 4, metal ? 4 : 0, metal ? 0 : 4);
    fputs(line, stderr);
    fflush(stderr);
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    const char *mode = scenario();
    if (!strcmp(mode, "hang")) {
        emit("\x01\x01READY\x01\x01\nSTAT 0 0.00 0.0 1.45\n");
        for (;;) {
            sleep(1);
        }
    }

    /* Accepted M5BR2 handshake: READY marker + load statistics. */
    emit("\x01\x01READY\x01\x01\nSTAT 0 0.00 0.0 1.45\n");

    /* Accepted request frame: "SUBMIT 1 0 <len> 2 0 1\n" + payload + "\n". */
    char line[4096];
    if (read_line(line, sizeof line) < 0) {
        return 3;
    }
    {
        /* Parse the payload length (fourth whitespace field). */
        char *cursor = line;
        int field = 0;
        long payload_len = -1;
        char *token;
        while ((token = strsep(&cursor, " \t\n")) != NULL) {
            if (*token == '\0') {
                continue;
            }
            field++;
            if (field == 4) {
                payload_len = strtol(token, NULL, 10);
                break;
            }
        }
        if (payload_len < 0 || payload_len > 65536) {
            return 3;
        }
        char *payload = malloc((size_t)payload_len + 2);
        if (!payload) {
            return 3;
        }
        long got = 0;
        while (got < payload_len) {
            ssize_t n = read(STDIN_FILENO, payload + got,
                             (size_t)(payload_len - got));
            if (n <= 0) {
                free(payload);
                return 3;
            }
            got += n;
        }
        char terminator;
        if (read(STDIN_FILENO, &terminator, 1) != 1 || terminator != '\n') {
            free(payload);
            return 3;
        }
        free(payload);
    }

    if (!strcmp(mode, "protocol_break")) {
        emit("GARBAGE RECORD 9 9\n");
        return 0;
    }

    /* Accepted E1 accounting report format (fixture behaviour, not inference
     * evidence). Emitted once, after the request is accepted. */
    emit_accounting();

    /* Genuine capture lifecycle for observer-ON arms. The no_release control
     * simulates the production shape where the observation opportunity is
     * never admitted: no capture begins, no finalize, and the release
     * boundary is never reached, so the extraction never happens. */
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *evidence = NULL;
    int capture_started = 0;
    if (env_flag("C30E_CCTV") && strcmp(mode, "no_release")) {
        c30e_cctv_capture_config cfg;
        c30e_cctv_capture_config_set_defaults(&cfg);
        cfg.runtime_tier = C30E_CCTV_TIER_BASELINE;
        c30e_cctv_capture_context_init(&ctx, &cfg);
        if (!ctx) {
            fputs("fixture: capture context init failed\n", stderr);
            return 4;
        }
        if (c30e_cctv_capture_begin(ctx) != C30E_CCTV_CAPTURE_OK) {
            fputs("fixture: capture begin failed\n", stderr);
            return 4;
        }
        capture_started = 1;
        if (c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED)
                != C30E_CCTV_CAPTURE_OK
            || c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN)
                != C30E_CCTV_CAPTURE_OK) {
            fputs("fixture: task lifecycle emission failed\n", stderr);
            return 4;
        }
    }

    /* Accepted response records. */
    emit("ACCEPT 1 12\n");
    emit("DATA 1 1\no\n");
    emit("DATA 1 1\nk\n");
    emit("DONE 1 STAT 2\n");

    if (capture_started) {
        /* Request terminal, then the genuine finalize (production order:
         * terminal state before the accepted END lifecycle terminal). */
        if (c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_END)
                != C30E_CCTV_CAPTURE_OK) {
            fputs("fixture: task terminal emission failed\n", stderr);
            return 4;
        }
        if (c30e_cctv_capture_finalize(ctx, &evidence)
                != C30E_CCTV_CAPTURE_OK
            || !evidence) {
            fputs("fixture: capture finalize failed\n", stderr);
            return 4;
        }
        if (c30e_cctv_capture_context_destroy(&ctx)
                != C30E_CCTV_CAPTURE_OK) {
            fputs("fixture: capture context destroy failed\n", stderr);
            return 4;
        }
        ctx = NULL;
        /* Accepted release boundary: the LLDB breakpoint dumps the
         * finalized evidence read-only immediately before this call frees
         * it. The inferior never calls or writes; the dump is debugger-side. */
        c30e_cctv_capture_evidence_release(evidence);
        evidence = NULL;
    }

    return !strcmp(mode, "bad_exit") ? 7 : 0;
}