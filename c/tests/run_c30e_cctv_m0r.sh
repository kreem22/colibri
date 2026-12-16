#!/bin/sh
# E2.3c1-M0R qualification campaign: the five independently observed M0
# defect corrections (M0-F01..M0-F05) of the additive GPU sub-scope of the
# capture adapter (contract §0R:
# docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md).
# Runs the complete bounded campaign into one evidence bundle:
#
#   1. baseline defect-detection demonstration: five baseline-API-only
#      probes (one per defect) are built against an isolated extraction of
#      the assignment baseline adapter and MUST fail (defect reproduced);
#      the same probes built against the corrected tree MUST pass;
#   2. compile-OFF controls (the accepted compile-off fixture rebuilt with
#      the adapter sources, plus the focused GPU-stub probe extended with
#      the additive slice interface: every GPU constructor reports
#      DISABLED without C30E_CCTV_ENABLED, the scope metadata stays
#      zeroed, no recorder linkage is exercised);
#   3. the 50 standalone adapter fixture groups — the 34 accepted CPU
#      groups, the 11 accepted M0 GPU groups (adapted only where the M0R
#      API refinement requires it) and the 5 M0R regressions (t46-t50) —
#      under a strict normal build;
#   4. the same 50 groups under a fail-fast ASan+UBSan build;
#   5. protected-path check against the M0R assignment baseline;
#   6. evidence manifest, source/executable bindings and manifest
#      verification.
#
# No model launch, service execution, Metal execution, production-binary
# build or optimization is performed. The recorder, validator, schema,
# Metal backend, Makefile, Qwen production source, inference kernels,
# frozen E1, existing production binaries and all historical evidence are
# not modified.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_M0R_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_M0R/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3c1_m0r.XXXXXX")
STATUS="$EVIDENCE/status.tsv"
: > "$STATUS"

record() {
    name=$1
    shift
    log="$EVIDENCE/$name.log"
    {
        printf 'COMMAND:'
        for arg do printf ' %s' "$arg"; done
        printf '\n'
    } > "$log"
    if "$@" >> "$log" 2>&1; then result=0; else result=$?; fi
    printf 'exit_status=%s\n' "$result" >> "$log"
    printf '%s\t%s\n' "$name" "$result" >> "$STATUS"
    cat "$log"
    [ "$result" -eq 0 ]
}

# record_defect: runs a baseline-built probe and requires a NONZERO exit —
# the defect must be reproduced on the baseline. A zero exit would mean
# the baseline does not exhibit the defect and the demonstration is
# invalid (the step fails).
record_defect() {
    name=$1
    shift
    log="$EVIDENCE/$name.log"
    {
        printf 'COMMAND:'
        for arg do printf ' %s' "$arg"; done
        printf '\n'
        printf 'EXPECTATION: nonzero exit (defect reproduced on baseline)\n'
    } > "$log"
    if "$@" >> "$log" 2>&1; then result=0; else result=$?; fi
    if [ "$result" -eq 0 ]; then
        printf 'exit_status=0\n' >> "$log"
        printf 'DEFECT-NOT-REPRODUCED\n' >> "$log"
        printf '%s\t1\n' "$name" >> "$STATUS"
        cat "$log"
        return 1
    fi
    printf 'exit_status=%s (defect reproduced on baseline)\n' "$result" >> "$log"
    printf '%s\t0\n' "$name" >> "$STATUS"
    cat "$log"
    return 0
}

bounded() {
    seconds=$1
    shift
    python3 - "$seconds" "$@" <<'PY'
import os, signal, subprocess, sys
timeout = int(sys.argv[1])
command = sys.argv[2:]
try:
    process = subprocess.Popen(command, start_new_session=True)
except OSError as error:
    print("BOUND_LAUNCH_ERROR %s" % error)
    sys.exit(127)
try:
    rc = process.wait(timeout=timeout)
except subprocess.TimeoutExpired:
    os.killpg(process.pid, signal.SIGKILL)
    process.wait()
    print("BOUND_TIMEOUT seconds=%d command=%s" % (timeout, " ".join(command)))
    sys.exit(124)
sys.exit(rc)
PY
}

{
    date -u
    uname -a
    sysctl hw.memsize
    vm_stat
    df -h .
    ulimit -a
} > "$EVIDENCE/resource-preflight.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/resource-preflight.txt"

# ---------------------------------------------------------------------------
# 0. Assignment baseline isolation (detection demonstration target).
# ---------------------------------------------------------------------------
M0R_ASSIGNMENT_BASELINE=${M0R_ASSIGNMENT_BASELINE:-bb91f0d71af451bb462d2dd013b3e6ce4adad901}
BASE_TREEDIR="$TMP/base-tree"
mkdir -p "$BASE_TREEDIR"
git archive "$M0R_ASSIGNMENT_BASELINE" \
    c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
    c/c30e_cctv_observer.c c/c30e_cctv_observer.h | tar -x -C "$BASE_TREEDIR"
{
    printf 'baseline_revision=%s\n' "$(git rev-parse "$M0R_ASSIGNMENT_BASELINE^{commit}")"
    printf 'baseline_capture_sha256='
    shasum -a 256 "$BASE_TREEDIR/c/c30e_cctv_capture.c" | cut -d' ' -f1
    printf 'baseline_header_sha256='
    shasum -a 256 "$BASE_TREEDIR/c/c30e_cctv_capture.h" | cut -d' ' -f1
} > "$EVIDENCE/baseline-binding.txt"
printf 'exit_status=0\n' >> "$EVIDENCE/baseline-binding.txt"

# ---------------------------------------------------------------------------
# 1. Probe sources (baseline-API only; one per defect).
# ---------------------------------------------------------------------------
cat > "$TMP/probe_f01.c" <<'EOF'
/* M0R detection probe F01: contradictory observed/effective terminal facts
 * must be refused before any emission (reviewer-observed defect: an
 * observed ERROR with effective COMPLETED and publication PUBLISHED was
 * accepted and emitted a GPU chain). Baseline-API only. */
#include "c30e_cctv_capture.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CHECK(c, m) do { if (!(c)) { \
    fprintf(stderr, "PROBE FAIL: %s (line %d)\n", m, __LINE__); exit(1); } } while (0)
#define CHECK_EQ(a, b, m) do { uint64_t _a = (uint64_t)(a), _b = (uint64_t)(b); \
    if (_a != _b) { fprintf(stderr, "PROBE FAIL: %s (%llu != %llu, line %d)\n", \
        m, (unsigned long long)_a, (unsigned long long)_b, __LINE__); exit(1); } } while (0)

int main(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 1024;
    cfg.sink_capacity = 1023;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "created");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "begin record");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_OK, "admit");
    c30e_cctv_capture_handle fwd = {0}, layer = {0}, moe = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 17, C30E_PHASE_PREFILL, &fwd),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, fwd, C30E_CAPTURE_LAYER, 0, &layer),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, layer, C30E_CAPTURE_MOE, 0, &moe),
             C30E_CCTV_CAPTURE_OK, "moe");
    c30e_cctv_gpu_command_facts f;
    memset(&f, 0, sizeof(f));
    f.kind = C30E_GPU_COMMAND_GEMV;
    f.submission = C30E_GPU_SUBMISSION_SUBMITTED;
    f.observed_terminal = C30E_GPU_TERMINAL_ERROR;      /* actual observation */
    f.effective_terminal = C30E_GPU_TERMINAL_COMPLETED; /* contradictory */
    f.publication = C30E_GPU_PUBLICATION_PUBLISHED;
    f.refusal = C30E_GPU_REFUSAL_NONE;
    f.layer = 0;
    f.dispatch_count = 1;
    f.grid_x = 64; f.grid_y = 1; f.grid_z = 1;
    f.threadgroup_x = 128; f.threadgroup_y = 1; f.threadgroup_z = 1;
    f.covered_units = 100;
    f.host_encode_ns = 1000; f.host_commit_ns = 2000; f.host_completed_ns = 3000;
    c30e_cctv_gpu_scope before, after;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &before),
             C30E_CCTV_CAPTURE_OK, "scope before");
    uint64_t tok = 1;
    c30e_cctv_capture_status rc = c30e_cctv_capture_gpu_command_result(
        ctx, moe, &f, &tok);
    fprintf(stderr, "observed ERROR + effective COMPLETED + PUBLISHED -> status=%llu token=%llu\n",
            (unsigned long long)rc, (unsigned long long)tok);
    CHECK_EQ(rc, C30E_CCTV_CAPTURE_INVALID_STATE,
             "contradictory terminals refused");
    CHECK_EQ(tok, 0u, "no token for contradictory facts");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &after),
             C30E_CCTV_CAPTURE_OK, "scope after");
    CHECK_EQ(after.gpu_events_emitted, before.gpu_events_emitted,
             "nothing emitted for contradictory facts");
    CHECK_EQ(after.commands_admitted[0], 0u, "no command admitted");
    (void)c30e_cctv_capture_context_destroy(&ctx);
    puts("PROBE F01 OK");
    return 0;
}
EOF
cat > "$TMP/probe_f02.c" <<'EOF'
/* M0R detection probe F02: a three-slice command with 300 published units
 * settled 100 consumed / 100 discarded / 100 consumed must reconcile
 * completely; a mixed disposition must not terminate reconciliation early
 * (reviewer-observed defect: the second settlement prematurely marked the
 * command mixed and closed it; the third settlement was refused). */
#include "c30e_cctv_capture.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CHECK(c, m) do { if (!(c)) { \
    fprintf(stderr, "PROBE FAIL: %s (line %d)\n", m, __LINE__); exit(1); } } while (0)
#define CHECK_EQ(a, b, m) do { uint64_t _a = (uint64_t)(a), _b = (uint64_t)(b); \
    if (_a != _b) { fprintf(stderr, "PROBE FAIL: %s (%llu != %llu, line %d)\n", \
        m, (unsigned long long)_a, (unsigned long long)_b, __LINE__); exit(1); } } while (0)

int main(void) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 1024;
    cfg.sink_capacity = 1023;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "created");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "begin record");
    CHECK_EQ(c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3),
             C30E_CCTV_CAPTURE_OK, "admit");
    c30e_cctv_capture_handle fwd = {0}, layer = {0}, moe = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 17, C30E_PHASE_PREFILL, &fwd),
             C30E_CCTV_CAPTURE_OK, "forward");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, fwd, C30E_CAPTURE_LAYER, 0, &layer),
             C30E_CCTV_CAPTURE_OK, "layer");
    CHECK_EQ(c30e_cctv_capture_envelope_begin(ctx, layer, C30E_CAPTURE_MOE, 0, &moe),
             C30E_CCTV_CAPTURE_OK, "moe");
    c30e_cctv_gpu_command_facts f;
    memset(&f, 0, sizeof(f));
    f.kind = C30E_GPU_COMMAND_MULTI;
    f.submission = C30E_GPU_SUBMISSION_SUBMITTED;
    f.observed_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f.effective_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f.publication = C30E_GPU_PUBLICATION_PUBLISHED;
    f.refusal = C30E_GPU_REFUSAL_NONE;
    f.encoded = 1;
    f.layer = 0;
    f.dispatch_count = 3;
    f.grid_x = 64; f.grid_y = 1; f.grid_z = 1;
    f.threadgroup_x = 128; f.threadgroup_y = 1; f.threadgroup_z = 1;
    f.covered_units = 300;
    f.host_encode_ns = 1000; f.host_commit_ns = 2000; f.host_completed_ns = 3000;
    uint64_t tok = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(ctx, moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "three-slice command");
    c30e_cctv_gpu_scope s;
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 ctx, tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "slice 1 consumed");
    c30e_cctv_capture_status rc2 = c30e_cctv_capture_gpu_command_disposition(
                 ctx, tok, 100, C30E_GPU_DISPOSITION_DISCARDED);
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope after slice 2");
    fprintf(stderr, "slice 2 status=%llu commands_mixed=%llu (must stay 0: mixed accumulates)\n",
            (unsigned long long)rc2, (unsigned long long)s.commands_mixed);
    CHECK_EQ(rc2, C30E_CCTV_CAPTURE_OK, "slice 2 discarded accepted");
    CHECK_EQ(s.commands_mixed, 0u, "mixed does not close the command early");
    c30e_cctv_capture_status rc3 = c30e_cctv_capture_gpu_command_disposition(
                 ctx, tok, 100, C30E_GPU_DISPOSITION_CONSUMED);
    fprintf(stderr, "slice 3 status=%llu (must be OK: reconciliation complete)\n",
            (unsigned long long)rc3);
    CHECK_EQ(rc3, C30E_CCTV_CAPTURE_OK, "third legitimate settlement accepted");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope final");
    CHECK_EQ(s.commands_mixed, 1u, "complete mixed reconciliation unavailable");
    CHECK_EQ(s.commands_settled, 0u, "no command-level disposition for mixed");
    (void)c30e_cctv_capture_context_destroy(&ctx);
    puts("PROBE F02 OK");
    return 0;
}
EOF
cat > "$TMP/probe_f03.c" <<'EOF'
/* M0R detection probe F03: a GPU settlement token retained from a
 * destroyed context must not settle a numerically colliding command token
 * in a subsequent context (reviewer-observed defect: the stale token
 * successfully settled the new command). Baseline-API only. */
#include "c30e_cctv_capture.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CHECK(c, m) do { if (!(c)) { \
    fprintf(stderr, "PROBE FAIL: %s (line %d)\n", m, __LINE__); exit(1); } } while (0)
#define CHECK_EQ(a, b, m) do { uint64_t _a = (uint64_t)(a), _b = (uint64_t)(b); \
    if (_a != _b) { fprintf(stderr, "PROBE FAIL: %s (%llu != %llu, line %d)\n", \
        m, (unsigned long long)_a, (unsigned long long)_b, __LINE__); exit(1); } } while (0)

static int open_admitted(c30e_cctv_capture **out_ctx,
                         c30e_cctv_capture_handle *fwd,
                         c30e_cctv_capture_handle *layer,
                         c30e_cctv_capture_handle *moe) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 1024;
    cfg.sink_capacity = 1023;
    c30e_cctv_capture_context_init(out_ctx, &cfg);
    if (!*out_ctx) return -1;
    if (c30e_cctv_capture_begin(*out_ctx) != C30E_CCTV_CAPTURE_OK) return -2;
    if (c30e_cctv_capture_emit_task_state(*out_ctx, C30E_TASK_CREATED) !=
        C30E_CCTV_CAPTURE_OK) return -3;
    if (c30e_cctv_capture_emit_task_state(*out_ctx, C30E_TASK_BEGIN) !=
        C30E_CCTV_CAPTURE_OK) return -4;
    if (c30e_cctv_capture_gpu_profile_admit(*out_ctx, 16, 7, 3) !=
        C30E_CCTV_CAPTURE_OK) return -5;
    if (c30e_cctv_capture_forward_begin(*out_ctx, 17, C30E_PHASE_PREFILL, fwd) !=
        C30E_CCTV_CAPTURE_OK) return -6;
    if (c30e_cctv_capture_envelope_begin(*out_ctx, *fwd, C30E_CAPTURE_LAYER, 0,
                                         layer) != C30E_CCTV_CAPTURE_OK)
        return -7;
    if (c30e_cctv_capture_envelope_begin(*out_ctx, *layer, C30E_CAPTURE_MOE, 0,
                                         moe) != C30E_CCTV_CAPTURE_OK)
        return -8;
    return 0;
}

static void happy(c30e_cctv_gpu_command_facts *f) {
    memset(f, 0, sizeof(*f));
    f->kind = C30E_GPU_COMMAND_GEMV;
    f->submission = C30E_GPU_SUBMISSION_SUBMITTED;
    f->observed_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f->effective_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f->publication = C30E_GPU_PUBLICATION_PUBLISHED;
    f->refusal = C30E_GPU_REFUSAL_NONE;
    f->encoded = 1;
    f->layer = 0;
    f->dispatch_count = 1;
    f->grid_x = 64; f->grid_y = 1; f->grid_z = 1;
    f->threadgroup_x = 128; f->threadgroup_y = 1; f->threadgroup_z = 1;
    f->covered_units = 100;
    f->host_encode_ns = 1000; f->host_commit_ns = 2000; f->host_completed_ns = 3000;
}

int main(void) {
    c30e_cctv_capture *ctxA = NULL;
    c30e_cctv_capture_handle fA = {0}, lA = {0}, mA = {0};
    CHECK(open_admitted(&ctxA, &fA, &lA, &mA) == 0, "context A open");
    c30e_cctv_gpu_command_facts f;
    happy(&f);
    uint64_t tokA = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(ctxA, mA, &f, &tokA),
             C30E_CCTV_CAPTURE_OK, "context A command");
    CHECK(tokA != 0, "A token nonzero");
    /* Destroy context A, then open a fresh context whose first GPU command
     * consumes the same per-context identity sequence (colliding command
     * number). */
    (void)c30e_cctv_capture_context_destroy(&ctxA);
    c30e_cctv_capture *ctxB = NULL;
    c30e_cctv_capture_handle fB = {0}, lB = {0}, mB = {0};
    CHECK(open_admitted(&ctxB, &fB, &lB, &mB) == 0, "context B open");
    uint64_t tokB = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(ctxB, mB, &f, &tokB),
             C30E_CCTV_CAPTURE_OK, "context B command (colliding number)");
    fprintf(stderr, "stale token=%llu current token=%llu\n",
            (unsigned long long)tokA, (unsigned long long)tokB);
    CHECK(tokA != tokB, "tokens bound to owning capture identity");
    c30e_cctv_gpu_scope s0;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctxB, &s0),
             C30E_CCTV_CAPTURE_OK, "scope before stale attempt");
    c30e_cctv_capture_status rc = c30e_cctv_capture_gpu_command_disposition(
        ctxB, tokA, 100, C30E_GPU_DISPOSITION_CONSUMED);
    fprintf(stderr, "stale-token settlement status=%llu (must not be OK)\n",
            (unsigned long long)rc);
    CHECK(rc != C30E_CCTV_CAPTURE_OK, "stale token refused");
    c30e_cctv_gpu_scope s1;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctxB, &s1),
             C30E_CCTV_CAPTURE_OK, "scope after stale attempt");
    CHECK_EQ(s1.gpu_events_emitted, s0.gpu_events_emitted,
             "refusal emitted nothing");
    CHECK_EQ(s1.commands_settled, 0u, "no disposition modified");
    /* The current context's own token still settles its own command. */
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 ctxB, tokB, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "own token settles own command");
    (void)c30e_cctv_capture_context_destroy(&ctxB);
    puts("PROBE F03 OK");
    return 0;
}
EOF
cat > "$TMP/probe_f04.c" <<'EOF'
/* M0R detection probe F04: scope closure must be authoritative — an
 * unknown-terminal command must never be classified COMPLETE, and
 * settlement closure must never claim COMPLETE while command admission
 * remains open (both reviewer-observed defects). Baseline-API only. */
#include "c30e_cctv_capture.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CHECK(c, m) do { if (!(c)) { \
    fprintf(stderr, "PROBE FAIL: %s (line %d)\n", m, __LINE__); exit(1); } } while (0)
#define CHECK_EQ(a, b, m) do { uint64_t _a = (uint64_t)(a), _b = (uint64_t)(b); \
    if (_a != _b) { fprintf(stderr, "PROBE FAIL: %s (%llu != %llu, line %d)\n", \
        m, (unsigned long long)_a, (unsigned long long)_b, __LINE__); exit(1); } } while (0)

static int open_admitted(c30e_cctv_capture **out_ctx,
                         c30e_cctv_capture_handle *fwd,
                         c30e_cctv_capture_handle *layer,
                         c30e_cctv_capture_handle *moe) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 1024;
    cfg.sink_capacity = 1023;
    c30e_cctv_capture_context_init(out_ctx, &cfg);
    if (!*out_ctx) return -1;
    if (c30e_cctv_capture_begin(*out_ctx) != C30E_CCTV_CAPTURE_OK) return -2;
    if (c30e_cctv_capture_emit_task_state(*out_ctx, C30E_TASK_CREATED) !=
        C30E_CCTV_CAPTURE_OK) return -3;
    if (c30e_cctv_capture_emit_task_state(*out_ctx, C30E_TASK_BEGIN) !=
        C30E_CCTV_CAPTURE_OK) return -4;
    if (c30e_cctv_capture_gpu_profile_admit(*out_ctx, 16, 7, 3) !=
        C30E_CCTV_CAPTURE_OK) return -5;
    if (c30e_cctv_capture_forward_begin(*out_ctx, 17, C30E_PHASE_PREFILL, fwd) !=
        C30E_CCTV_CAPTURE_OK) return -6;
    if (c30e_cctv_capture_envelope_begin(*out_ctx, *fwd, C30E_CAPTURE_LAYER, 0,
                                         layer) != C30E_CCTV_CAPTURE_OK)
        return -7;
    if (c30e_cctv_capture_envelope_begin(*out_ctx, *layer, C30E_CAPTURE_MOE, 0,
                                         moe) != C30E_CCTV_CAPTURE_OK)
        return -8;
    return 0;
}

static void happy(c30e_cctv_gpu_command_facts *f) {
    memset(f, 0, sizeof(*f));
    f->kind = C30E_GPU_COMMAND_GEMV;
    f->submission = C30E_GPU_SUBMISSION_SUBMITTED;
    f->observed_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f->effective_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f->publication = C30E_GPU_PUBLICATION_PUBLISHED;
    f->refusal = C30E_GPU_REFUSAL_NONE;
    f->encoded = 1;
    f->layer = 0;
    f->dispatch_count = 1;
    f->grid_x = 64; f->grid_y = 1; f->grid_z = 1;
    f->threadgroup_x = 128; f->threadgroup_y = 1; f->threadgroup_z = 1;
    f->covered_units = 100;
    f->host_encode_ns = 1000; f->host_commit_ns = 2000; f->host_completed_ns = 3000;
}

int main(void) {
    int bad = 0;
    /* Part A: an unknown-terminal (OTHER) command must never close the
     * forward as COMPLETE. */
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_handle fwd = {0}, layer = {0}, moe = {0};
    CHECK(open_admitted(&ctx, &fwd, &layer, &moe) == 0, "context A open");
    c30e_cctv_gpu_command_facts f;
    happy(&f);
    f.observed_terminal = C30E_GPU_TERMINAL_OTHER;
    f.effective_terminal = C30E_GPU_TERMINAL_OTHER;
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    f.host_completed_ns = 0;
    uint64_t tok = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(ctx, moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "unknown-terminal command");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, moe),
             C30E_CCTV_CAPTURE_OK, "moe end");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, layer),
             C30E_CCTV_CAPTURE_OK, "layer end");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, fwd),
             C30E_CCTV_CAPTURE_OK, "forward end");
    c30e_cctv_gpu_scope s;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope A");
    fprintf(stderr, "unknown-terminal closure=%u (must not be COMPLETE=%u)\n",
            s.closure[0], (unsigned)C30E_GPU_CLOSURE_COMPLETE);
    if (s.closure[0] == C30E_GPU_CLOSURE_COMPLETE) {
        fprintf(stderr, "PROBE FAIL: unknown terminal classified COMPLETE\n");
        bad = 1;
    }
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Part B: settlement closure must not claim COMPLETE while command
     * admission remains open. */
    CHECK(open_admitted(&ctx, &fwd, &layer, &moe) == 0, "context B open");
    happy(&f);
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(ctx, moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "published command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 ctx, tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "settled");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope B");
    fprintf(stderr, "admission_closed=%u closure=%u (COMPLETE forbidden while admission open)\n",
            s.admission_closed[0], s.closure[0]);
    if (s.admission_closed[0] != (uint64_t)C30E_GPU_ADMISSION_OPEN ||
        s.closure[0] == C30E_GPU_CLOSURE_COMPLETE) {
        fprintf(stderr, "PROBE FAIL: COMPLETE claimed while admission open\n");
        bad = 1;
    }
    (void)c30e_cctv_capture_context_destroy(&ctx);
    if (bad) exit(1);
    puts("PROBE F04 OK");
    return 0;
}
EOF
cat > "$TMP/probe_f05.c" <<'EOF'
/* M0R detection probe F05: GPU profile admission must verify the actual
 * ring/sink/resource configuration against the authorized 965-event
 * allocation (reviewer-observed defect: a cap-16 GPU profile was admitted
 * against a 64-slot physical ring with only 63 usable slots). */
#include "c30e_cctv_capture.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CHECK(c, m) do { if (!(c)) { \
    fprintf(stderr, "PROBE FAIL: %s (line %d)\n", m, __LINE__); exit(1); } } while (0)
#define CHECK_EQ(a, b, m) do { uint64_t _a = (uint64_t)(a), _b = (uint64_t)(b); \
    if (_a != _b) { fprintf(stderr, "PROBE FAIL: %s (%llu != %llu, line %d)\n", \
        m, (unsigned long long)_a, (unsigned long long)_b, __LINE__); exit(1); } } while (0)

int main(void) {
    /* The reviewer's exact configuration: 64-slot physical ring, 63 usable.
     */
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 64;
    cfg.sink_capacity = 63;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED),
             C30E_CCTV_CAPTURE_OK, "created");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN),
             C30E_CCTV_CAPTURE_OK, "begin record");
    c30e_cctv_capture_status rc = c30e_cctv_capture_gpu_profile_admit(
        ctx, 16, 7, 3);
    fprintf(stderr, "cap-16 admission against 64-slot ring -> status=%u (must refuse)\n",
            (unsigned)rc);
    CHECK_EQ(rc, C30E_CCTV_CAPTURE_INVALID_STATE,
             "incompatible capacity refused");
    c30e_cctv_gpu_scope scope;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &scope),
             C30E_CCTV_CAPTURE_OK, "scope after refusal");
    CHECK_EQ(scope.admitted, 0u, "no GPU admission state created");
    CHECK_EQ(scope.gpu_events_emitted, 0u, "nothing emitted");
    /* The accepted CPU-only behaviour is preserved on the same context. */
    c30e_cctv_capture_handle fwd = {0};
    CHECK_EQ(c30e_cctv_capture_forward_begin(ctx, 17, C30E_PHASE_PREFILL, &fwd),
             C30E_CCTV_CAPTURE_OK, "CPU-only forward preserved");
    CHECK_EQ(c30e_cctv_capture_envelope_end(ctx, fwd),
             C30E_CCTV_CAPTURE_OK, "forward end");
    CHECK_EQ(c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED),
             C30E_CCTV_CAPTURE_OK, "terminal preserved");
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    size_t gpu = 0;
    for (size_t i = 0; i < ev->event_count; i++)
        if (ev->events[i].hdr.event_family == C30E_EV_GPU) gpu++;
    CHECK_EQ(gpu, 0u, "zero GPU events");
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);
    puts("PROBE F05 OK");
    return 0;
}
EOF

# ---------------------------------------------------------------------------
# 2. Baseline detection demonstration: each probe must FAIL on the isolated
#    baseline extraction (defect reproduced) and PASS on the corrected tree.
# ---------------------------------------------------------------------------
for p in f01 f02 f03 f04 f05; do
    record "probe-${p}-baseline-build" clang -std=c11 -Wall -Wextra -Werror \
        -I"$BASE_TREEDIR/c" -DC30E_CCTV_ENABLED=1 \
        "$BASE_TREEDIR/c/c30e_cctv_observer.c" "$BASE_TREEDIR/c/c30e_cctv_capture.c" \
        "$TMP/probe_${p}.c" -o "$TMP/probe_${p}_baseline"
    record_defect "probe-${p}-baseline-detect" bounded 60 "$TMP/probe_${p}_baseline"
    record "probe-${p}-corrected-build" clang -std=c11 -Wall -Wextra -Werror \
        -Ic -DC30E_CCTV_ENABLED=1 \
        c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
        "$TMP/probe_${p}.c" -o "$TMP/probe_${p}_corrected"
    record "probe-${p}-corrected-pass" bounded 60 "$TMP/probe_${p}_corrected"
done

# ---------------------------------------------------------------------------
# 3. Compile-OFF controls.
# ---------------------------------------------------------------------------
record compile-off-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=0 \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    -o "$TMP/test_c30e_cctv_compile_off" \
    tests/test_c30e_cctv_capture_compile_off.c
record compile-off-control bounded 60 "$TMP/test_c30e_cctv_compile_off"

cat > "$TMP/gpu_compile_off_probe.c" <<'EOF'
/* E2.3c1-M0R compile-OFF GPU stub probe: every GPU constructor (including
 * the additive slice-identity interface) reports DISABLED on the shared
 * disabled handle without C30E_CCTV_ENABLED, the scope metadata stays
 * zeroed and no recorder linkage is exercised. */
#include "c30e_cctv_capture.h"
#include <stdio.h>

int main(void) {
    if (c30e_cctv_capture_is_compile_enabled() != 0) return 1;
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    c30e_cctv_gpu_command_facts facts = (c30e_cctv_gpu_command_facts){0};
    facts.kind = C30E_GPU_COMMAND_GEMV;
    facts.submission = C30E_GPU_SUBMISSION_SUBMITTED;
    facts.effective_terminal = C30E_GPU_TERMINAL_COMPLETED;
    facts.publication = C30E_GPU_PUBLICATION_PUBLISHED;
    facts.refusal = C30E_GPU_REFUSAL_NONE;
    facts.layer = 0;
    facts.dispatch_count = 1;
    uint64_t token = 1;
    c30e_cctv_gpu_scope scope;
    if (c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3) !=
        C30E_CCTV_CAPTURE_DISABLED) return 2;
    if (c30e_cctv_capture_gpu_command_result(
            ctx, (c30e_cctv_capture_handle){0}, &facts, &token) !=
        C30E_CCTV_CAPTURE_DISABLED || token != 0) return 3;
    if (c30e_cctv_capture_gpu_command_disposition(
            ctx, 1, 100, C30E_GPU_DISPOSITION_CONSUMED) !=
        C30E_CCTV_CAPTURE_DISABLED) return 4;
    if (c30e_cctv_capture_gpu_command_settle_slice(
            ctx, 1, 1, 100, C30E_GPU_DISPOSITION_CONSUMED) !=
        C30E_CCTV_CAPTURE_DISABLED) return 5;
    if (c30e_cctv_capture_get_gpu_scope(ctx, &scope) !=
        C30E_CCTV_CAPTURE_DISABLED) return 6;
    if (scope.version != 0 || scope.admitted != 0 ||
        scope.gpu_events_emitted != 0) return 7;
    puts("gpu compile-off: DISABLED stubs, zeroed scope, no recorder linkage");
    return 0;
}
EOF
record gpu-compile-off-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=0 \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    -o "$TMP/gpu_compile_off_probe" "$TMP/gpu_compile_off_probe.c"
record gpu-compile-off-control bounded 60 "$TMP/gpu_compile_off_probe"

# ---------------------------------------------------------------------------
# 4/5. The 50 standalone adapter fixture groups, normal and fail-fast.
# ---------------------------------------------------------------------------
record adapter-normal-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS \
    -o "$TMP/adapter_fixtures" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_capture_fixtures.c -lpthread
record adapter-normal-fixtures bounded 600 "$TMP/adapter_fixtures"
record adapter-san-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -g \
    -o "$TMP/adapter_fixtures_san" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_capture_fixtures.c -lpthread
record adapter-san-fixtures bounded 600 env \
    ASAN_OPTIONS=halt_on_error=1:abort_on_error=1 \
    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
    "$TMP/adapter_fixtures_san"

# ---------------------------------------------------------------------------
# 6. Protected-path verification against the M0R assignment baseline.
# ---------------------------------------------------------------------------
record protected-paths-check sh tests/check_c30e_protected_paths_m0r.sh \
    "$M0R_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 7. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'm0r_assignment_baseline=%s\n' "$M0R_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    shasum -a 256 \
        c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        tests/test_c30e_cctv_capture_fixtures.c \
        tests/test_c30e_cctv_capture_compile_off.c \
        c/tests/run_c30e_cctv_m0r.sh \
        tests/check_c30e_protected_paths_m0r.sh \
        docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md
    shasum -a 256 "$TMP/adapter_fixtures" \
        "$TMP/adapter_fixtures_san" \
        "$TMP/test_c30e_cctv_compile_off" \
        "$TMP/gpu_compile_off_probe" \
        "$TMP/probe_f01_baseline" "$TMP/probe_f02_baseline" \
        "$TMP/probe_f03_baseline" "$TMP/probe_f04_baseline" \
        "$TMP/probe_f05_baseline" \
        "$TMP/probe_f01_corrected" "$TMP/probe_f02_corrected" \
        "$TMP/probe_f03_corrected" "$TMP/probe_f04_corrected" \
        "$TMP/probe_f05_corrected"
} > "$EVIDENCE/bindings.txt"
printf 'exit_status=0\n' >> "$EVIDENCE/bindings.txt"
(
    cd "$EVIDENCE"
    find . -type f ! -name evidence-output-hashes.txt \
        ! -name manifest-verification.txt ! -name SHA256SUMS \
        | LC_ALL=C sort | while IFS= read -r path; do shasum -a 256 "$path"; done
) > "$EVIDENCE/evidence-output-hashes.txt"
(
    cd "$EVIDENCE"
    find . -type f ! -name SHA256SUMS | LC_ALL=C sort | \
        while IFS= read -r path; do shasum -a 256 "$path"; done
) > "$EVIDENCE/SHA256SUMS"
(
    cd "$EVIDENCE"
    shasum -a 256 -c SHA256SUMS
) > "$EVIDENCE/manifest-verification.txt" 2>&1

rm -f "$TMP/adapter_fixtures" "$TMP/adapter_fixtures_san" \
    "$TMP/test_c30e_cctv_compile_off" "$TMP/gpu_compile_off_probe" \
    "$TMP/probe_f01_baseline" "$TMP/probe_f02_baseline" \
    "$TMP/probe_f03_baseline" "$TMP/probe_f04_baseline" \
    "$TMP/probe_f05_baseline" \
    "$TMP/probe_f01_corrected" "$TMP/probe_f02_corrected" \
    "$TMP/probe_f03_corrected" "$TMP/probe_f04_corrected" \
    "$TMP/probe_f05_corrected"
rm -rf "$TMP"

grep -q ": OK$" "$EVIDENCE/manifest-verification.txt" && \
    ! grep -q "FAILED\|error" "$EVIDENCE/manifest-verification.txt" || {
    echo "manifest verification failed" >&2; exit 1; }
printf 'All E2.3c1-M0R bounded controls passed. Evidence: %s\n' "$EVIDENCE"