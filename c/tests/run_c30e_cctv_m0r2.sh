#!/bin/sh
# E2.3c1-M0R2 qualification campaign: the residual obligations (1-4) of
# the independent review of E2.3c1-M0R (contract §0RR:
# docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md):
# exact slice accounting, authoritative final scope closure, fixture-only
# outcome isolation, and exact context identity (typed complete-identity
# settlement tokens). Runs the complete bounded campaign into one evidence
# bundle:
#
#   1. baseline defect-detection demonstration: three baseline-API-only
#      probes (obligations 1-3) are built against an isolated extraction
#      of the assignment baseline adapter and MUST fail (defect
#      reproduced; the exact reviewer symptoms are recorded). Obligation
#      4 (exact context identity) corrects a structural hash-compression
#      weakness with no baseline-observable failure; its regression
#      (t54) runs on the corrected tree. The corrected-tree regressions
#      for all obligations are the focused fixture groups t51-t54 (the
#      M0R2 token ABI change makes the old-API probes baseline-only).
#   2. compile-OFF controls (the accepted compile-off fixture rebuilt with
#      the adapter sources, plus the focused GPU-stub probe extended with
#      the typed complete-identity token interfaces: every GPU constructor
#      reports DISABLED without C30E_CCTV_ENABLED, the scope metadata
#      stays zeroed, no recorder linkage is exercised);
#   3. the 54 standalone adapter fixture groups — the 34 accepted CPU
#      groups, the 11 M0 GPU groups and the 5 M0R regressions preserved
#      (adapted only where the M0R2 refinements legitimately require it)
#      plus the 4 M0R2 regressions (t51-t54) — under a strict normal
#      build;
#   4. the same 54 groups under a fail-fast ASan+UBSan build;
#   5. protected-path check against the M0R2 assignment baseline;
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
EVIDENCE=${C30E_M0R2_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_M0R2/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3c1_m0r2.XXXXXX")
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
M0R2_ASSIGNMENT_BASELINE=${M0R2_ASSIGNMENT_BASELINE:-c2e67b5b7fb743298732aa62ef6095f5e50b357c}
BASE_TREEDIR="$TMP/base-tree"
mkdir -p "$BASE_TREEDIR"
git archive "$M0R2_ASSIGNMENT_BASELINE" \
    c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
    c/c30e_cctv_observer.c c/c30e_cctv_observer.h | tar -x -C "$BASE_TREEDIR"
{
    printf 'baseline_revision=%s\n' "$(git rev-parse "$M0R2_ASSIGNMENT_BASELINE^{commit}")"
    printf 'baseline_capture_sha256='
    shasum -a 256 "$BASE_TREEDIR/c/c30e_cctv_capture.c" | cut -d' ' -f1
    printf 'baseline_header_sha256='
    shasum -a 256 "$BASE_TREEDIR/c/c30e_cctv_capture.h" | cut -d' ' -f1
} > "$EVIDENCE/baseline-binding.txt"
printf 'exit_status=0\n' >> "$EVIDENCE/baseline-binding.txt"

# ---------------------------------------------------------------------------
# 1. Probe sources (baseline-API only; one per defect).
# ---------------------------------------------------------------------------
cat > "$TMP/probe_r1.c" <<'EOF'
/* M0R2 detection probe R1 (obligation 1): exact slice accounting. The
 * reviewer's reproduction — a three-slice 300-unit command with slice 1
 * settled at 300 units — and the settlement-mode bypass (aggregate on a
 * multi-slice command) must both be refused. Baseline-API only. */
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
    int bad = 0;
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 1024;
    cfg.sink_capacity = 1023;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    CHECK(ctx != NULL, "context allocated");
    CHECK_EQ(c30e_cctv_capture_begin(ctx), C30E_CCTV_CAPTURE_OK, "begin");
    c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED);
    c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN);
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
    /* Scenario a: the reviewer's incorrect per-slice quantity. */
    c30e_cctv_capture_status rc = c30e_cctv_capture_gpu_command_settle_slice(
        ctx, tok, 1, 300, C30E_GPU_DISPOSITION_CONSUMED);
    fprintf(stderr, "slice1x300 -> status=%llu (must refuse: per-slice units are 100)\n",
            (unsigned long long)rc);
    if (rc == C30E_CCTV_CAPTURE_OK) bad = 1;
    /* Scenario b: settlement-mode bypass on a fresh multi-slice command
     * (identified slices + unidentified aggregate remainder). */
    uint64_t tok2 = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(ctx, moe, &f, &tok2),
             C30E_CCTV_CAPTURE_OK, "second three-slice command");
    c30e_cctv_capture_gpu_command_settle_slice(ctx, tok2, 1, 100,
                                               C30E_GPU_DISPOSITION_CONSUMED);
    c30e_cctv_capture_gpu_command_settle_slice(ctx, tok2, 2, 100,
                                               C30E_GPU_DISPOSITION_CONSUMED);
    rc = c30e_cctv_capture_gpu_command_disposition(
        ctx, tok2, 100, C30E_GPU_DISPOSITION_CONSUMED);
    fprintf(stderr, "aggregate bypass -> status=%llu (must refuse: multi-slice command)\n",
            (unsigned long long)rc);
    if (rc == C30E_CCTV_CAPTURE_OK) bad = 1;
    (void)c30e_cctv_capture_context_destroy(&ctx);
    if (bad) exit(1);
    puts("PROBE R1 OK");
    return 0;
}
EOF
cat > "$TMP/probe_r2.c" <<'EOF'
/* M0R2 detection probe R2 (obligation 2): authoritative final scope
 * closure. A finalized GPU scope must never remain OPEN: the owning
 * forward's end closes admission explicitly, and an empty scope records
 * its state without remaining OPEN. Baseline-API only. */
#include "c30e_cctv_capture.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CHECK(c, m) do { if (!(c)) { \
    fprintf(stderr, "PROBE FAIL: %s (line %d)\n", m, __LINE__); exit(1); } } while (0)
#define CHECK_EQ(a, b, m) do { uint64_t _a = (uint64_t)(a), _b = (uint64_t)(b); \
    if (_a != _b) { fprintf(stderr, "PROBE FAIL: %s (%llu != %llu, line %d)\n", \
        m, (unsigned long long)_a, (unsigned long long)_b, __LINE__); exit(1); } } while (0)

static int open_env(c30e_cctv_capture **ctx, c30e_cctv_capture_handle *fwd,
                    c30e_cctv_capture_handle *layer,
                    c30e_cctv_capture_handle *moe) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_DETAILED;
    cfg.ring_capacity = 1024;
    cfg.sink_capacity = 1023;
    c30e_cctv_capture_context_init(ctx, &cfg);
    if (!*ctx) return -1;
    if (c30e_cctv_capture_begin(*ctx) != C30E_CCTV_CAPTURE_OK) return -2;
    c30e_cctv_capture_emit_task_state(*ctx, C30E_TASK_CREATED);
    c30e_cctv_capture_emit_task_state(*ctx, C30E_TASK_BEGIN);
    if (c30e_cctv_capture_gpu_profile_admit(*ctx, 16, 7, 3) !=
        C30E_CCTV_CAPTURE_OK) return -3;
    if (c30e_cctv_capture_forward_begin(*ctx, 17, C30E_PHASE_PREFILL, fwd) !=
        C30E_CCTV_CAPTURE_OK) return -4;
    if (c30e_cctv_capture_envelope_begin(*ctx, *fwd, C30E_CAPTURE_LAYER, 0,
                                         layer) != C30E_CCTV_CAPTURE_OK)
        return -5;
    if (c30e_cctv_capture_envelope_begin(*ctx, *layer, C30E_CAPTURE_MOE, 0,
                                         moe) != C30E_CCTV_CAPTURE_OK)
        return -6;
    return 0;
}

int main(void) {
    int bad = 0;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_handle fwd = {0}, layer = {0}, moe = {0};
    CHECK(open_env(&ctx, &fwd, &layer, &moe) == 0, "context open");
    c30e_cctv_gpu_command_facts f;
    memset(&f, 0, sizeof(f));
    f.kind = C30E_GPU_COMMAND_GEMV;
    f.submission = C30E_GPU_SUBMISSION_SUBMITTED;
    f.observed_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f.effective_terminal = C30E_GPU_TERMINAL_COMPLETED;
    f.publication = C30E_GPU_PUBLICATION_PUBLISHED;
    f.refusal = C30E_GPU_REFUSAL_NONE;
    f.encoded = 1;
    f.layer = 0; f.dispatch_count = 1;
    f.grid_x = 64; f.grid_y = 1; f.grid_z = 1;
    f.threadgroup_x = 128; f.threadgroup_y = 1; f.threadgroup_z = 1;
    f.covered_units = 100;
    f.host_encode_ns = 1000; f.host_commit_ns = 2000; f.host_completed_ns = 3000;
    uint64_t tok = 0;
    CHECK_EQ(c30e_cctv_capture_gpu_command_result(ctx, moe, &f, &tok),
             C30E_CCTV_CAPTURE_OK, "command");
    CHECK_EQ(c30e_cctv_capture_gpu_command_disposition(
                 ctx, tok, 100, C30E_GPU_DISPOSITION_CONSUMED),
             C30E_CCTV_CAPTURE_OK, "settled");
    c30e_cctv_capture_envelope_end(ctx, moe);
    c30e_cctv_capture_envelope_end(ctx, layer);
    c30e_cctv_capture_envelope_end(ctx, fwd);
    c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED);
    c30e_cctv_evidence *ev = NULL;
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize");
    c30e_cctv_gpu_scope s;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope");
    fprintf(stderr, "finalized below cap: admission=%u closure=%u "
                    "(must not remain OPEN/OPEN)\n",
            s.admission_closed[0], s.closure[0]);
    if (s.admission_closed[0] == C30E_GPU_ADMISSION_OPEN ||
        s.closure[0] == C30E_GPU_CLOSURE_OPEN) bad = 1;
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);

    /* Empty scope: must not remain OPEN after finalization. */
    CHECK(open_env(&ctx, &fwd, &layer, &moe) == 0, "context 2 open");
    c30e_cctv_capture_envelope_end(ctx, moe);
    c30e_cctv_capture_envelope_end(ctx, layer);
    c30e_cctv_capture_envelope_end(ctx, fwd);
    c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_COMPLETED);
    CHECK_EQ(c30e_cctv_capture_finalize(ctx, &ev), C30E_CCTV_CAPTURE_OK,
             "finalize empty");
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &s),
             C30E_CCTV_CAPTURE_OK, "scope empty");
    fprintf(stderr, "finalized empty: admission=%u closure=%u "
                    "(must not remain OPEN/OPEN)\n",
            s.admission_closed[0], s.closure[0]);
    if (s.admission_closed[0] == C30E_GPU_ADMISSION_OPEN ||
        s.closure[0] == C30E_GPU_CLOSURE_OPEN) bad = 1;
    c30e_cctv_capture_evidence_release(ev);
    (void)c30e_cctv_capture_context_destroy(&ctx);
    if (bad) exit(1);
    puts("PROBE R2 OK");
    return 0;
}
EOF
cat > "$TMP/probe_r3.c" <<'EOF'
/* M0R2 detection probe R3 (obligation 3): fixture-only outcome isolation.
 * The production entry point must reject the fixture-only
 * C30E_GPU_REFUSAL_TEST_INJECTED refusal reason. Baseline-API only. */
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
    c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED);
    c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN);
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
    f.submission = C30E_GPU_SUBMISSION_NOT_SUBMITTED;
    f.refusal = C30E_GPU_REFUSAL_TEST_INJECTED;   /* fixture-only marker */
    f.publication = C30E_GPU_PUBLICATION_NOT_PUBLISHED;
    f.layer = 0; f.dispatch_count = 1; f.threadgroup_x = 128;
    c30e_cctv_gpu_scope before, after;
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &before),
             C30E_CCTV_CAPTURE_OK, "scope before");
    uint64_t tok = 1;
    c30e_cctv_capture_status rc = c30e_cctv_capture_gpu_command_result(
        ctx, moe, &f, &tok);
    CHECK_EQ(c30e_cctv_capture_get_gpu_scope(ctx, &after),
             C30E_CCTV_CAPTURE_OK, "scope after");
    fprintf(stderr, "TEST_INJECTED refusal -> status=%llu events_delta=%llu "
                    "(must refuse)\n",
            (unsigned long long)rc,
            (unsigned long long)(after.gpu_events_emitted -
                                 before.gpu_events_emitted));
    CHECK_EQ(rc, C30E_CCTV_CAPTURE_INVALID_STATE,
             "fixture-only refusal reason rejected");
    CHECK_EQ(tok, 0u, "no token");
    (void)c30e_cctv_capture_context_destroy(&ctx);
    puts("PROBE R3 OK");
    return 0;
}
EOF
# ---------------------------------------------------------------------------
# 2. Baseline detection demonstration: each probe must FAIL on the isolated
#    baseline extraction (defect reproduced) and PASS on the corrected tree.
# ---------------------------------------------------------------------------
# The M0R2 token ABI change (typed complete-identity tokens) makes the
# old-API probes baseline-only; the corrected-tree regressions for the
# same obligations are the focused fixture groups t51-t54 (step 3).
for p in r1 r2 r3; do
    record "probe-${p}-baseline-build" clang -std=c11 -Wall -Wextra -Werror \
        -I"$BASE_TREEDIR/c" -DC30E_CCTV_ENABLED=1 \
        "$BASE_TREEDIR/c/c30e_cctv_observer.c" "$BASE_TREEDIR/c/c30e_cctv_capture.c" \
        "$TMP/probe_${p}.c" -o "$TMP/probe_${p}_baseline"
    record_defect "probe-${p}-baseline-detect" bounded 60 "$TMP/probe_${p}_baseline"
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
/* E2.3c1-M0R2 compile-OFF GPU stub probe: every GPU constructor (including
 * the typed complete-identity token interfaces) reports DISABLED on the
 * shared disabled handle without C30E_CCTV_ENABLED, the scope metadata
 * stays zeroed and no recorder linkage is exercised. */
#include "c30e_cctv_capture.h"
#include <stdio.h>
#include <string.h>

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
    c30e_cctv_gpu_token token;
    memset(&token, 0, sizeof(token));
    c30e_cctv_gpu_scope scope;
    if (c30e_cctv_capture_gpu_profile_admit(ctx, 16, 7, 3) !=
        C30E_CCTV_CAPTURE_DISABLED) return 2;
    if (c30e_cctv_capture_gpu_command_result(
            ctx, (c30e_cctv_capture_handle){0}, &facts, &token) !=
        C30E_CCTV_CAPTURE_DISABLED || token.command_id != 0) return 3;
    if (c30e_cctv_capture_gpu_command_disposition(
            ctx, &token, 100, C30E_GPU_DISPOSITION_CONSUMED) !=
        C30E_CCTV_CAPTURE_DISABLED) return 4;
    if (c30e_cctv_capture_gpu_command_settle_slice(
            ctx, &token, 1, 100, C30E_GPU_DISPOSITION_CONSUMED) !=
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
# 4/5. The 54 standalone adapter fixture groups, normal and fail-fast.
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
record protected-paths-check sh tests/check_c30e_protected_paths_m0r2.sh \
    "$M0R2_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 7. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'm0r2_assignment_baseline=%s\n' "$M0R2_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    shasum -a 256 \
        c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        tests/test_c30e_cctv_capture_fixtures.c \
        tests/test_c30e_cctv_capture_compile_off.c \
        c/tests/run_c30e_cctv_m0r2.sh \
        tests/check_c30e_protected_paths_m0r2.sh \
        docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md
    shasum -a 256 "$TMP/adapter_fixtures" \
        "$TMP/adapter_fixtures_san" \
        "$TMP/test_c30e_cctv_compile_off" \
        "$TMP/gpu_compile_off_probe" \
        "$TMP/probe_r1_baseline" "$TMP/probe_r2_baseline" \
        "$TMP/probe_r3_baseline"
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
    "$TMP/probe_r1_baseline" "$TMP/probe_r2_baseline" \
    "$TMP/probe_r3_baseline"
rm -rf "$TMP"

grep -q ": OK$" "$EVIDENCE/manifest-verification.txt" && \
    ! grep -q "FAILED\|error" "$EVIDENCE/manifest-verification.txt" || {
    echo "manifest verification failed" >&2; exit 1; }
printf 'All E2.3c1-M0R2 bounded controls passed. Evidence: %s\n' "$EVIDENCE"