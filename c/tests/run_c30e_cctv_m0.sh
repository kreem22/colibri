#!/bin/sh
# E2.3c1-M0 qualification campaign: the additive GPU sub-scope of the
# capture adapter (contract §0:
# docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md).
# Runs the complete bounded campaign into one evidence bundle:
#
#   1. compile-OFF controls (the accepted compile-off fixture rebuilt with
#      the adapter sources, plus a focused GPU-stub probe: every GPU
#      constructor reports DISABLED without C30E_CCTV_ENABLED, the scope
#      metadata stays zeroed, no recorder linkage is exercised);
#   2. the 45 standalone adapter fixture groups — the 34 accepted CPU
#      groups preserved unchanged plus the 11 focused GPU groups (t35-t45,
#      contract §0.6) — under a strict normal build;
#   3. the same 45 groups under a fail-fast ASan+UBSan build;
#   4. protected-path check against the M0 assignment baseline;
#   5. evidence manifest, source/executable bindings and manifest
#      verification.
#
# No model launch, service execution, Metal execution, production-binary
# build or optimization is performed. The recorder, validator, schema,
# Metal backend, Makefile, Qwen production source, inference kernels and
# historical evidence are not modified.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_M0_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_M0/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3c1_m0.XXXXXX")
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
# 1. Compile-OFF controls.
# ---------------------------------------------------------------------------
record compile-off-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=0 \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    -o "$TMP/test_c30e_cctv_compile_off" \
    tests/test_c30e_cctv_capture_compile_off.c
record compile-off-control bounded 60 "$TMP/test_c30e_cctv_compile_off"

cat > "$TMP/gpu_compile_off_probe.c" <<'EOF'
/* E2.3c1-M0 compile-OFF GPU stub probe: every GPU constructor reports
 * DISABLED on the shared disabled handle without C30E_CCTV_ENABLED, the
 * scope metadata stays zeroed and no recorder linkage is exercised. */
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
    if (c30e_cctv_capture_get_gpu_scope(ctx, &scope) !=
        C30E_CCTV_CAPTURE_DISABLED) return 5;
    if (scope.version != 0 || scope.admitted != 0 ||
        scope.gpu_events_emitted != 0) return 6;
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
# 2/3. The 45 standalone adapter fixture groups, normal and fail-fast.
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
# 4. Protected-path verification against the M0 assignment baseline.
# ---------------------------------------------------------------------------
M0_ASSIGNMENT_BASELINE=${M0_ASSIGNMENT_BASELINE:-2db7a6feb82b2ccf78d68f4598545cd2bfba4f33}
record protected-paths-check sh tests/check_c30e_protected_paths.sh \
    "$M0_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 5. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'm0_assignment_baseline=%s\n' "$M0_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    shasum -a 256 \
        c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        tests/test_c30e_cctv_capture_fixtures.c \
        tests/test_c30e_cctv_capture_compile_off.c \
        c/tests/run_c30e_cctv_m0.sh \
        tests/check_c30e_protected_paths.sh \
        docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md
    shasum -a 256 "$TMP/adapter_fixtures" \
        "$TMP/adapter_fixtures_san" \
        "$TMP/test_c30e_cctv_compile_off" \
        "$TMP/gpu_compile_off_probe"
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
    "$TMP/test_c30e_cctv_compile_off" "$TMP/gpu_compile_off_probe"
rm -rf "$TMP"

grep -q ": OK$" "$EVIDENCE/manifest-verification.txt" && \
    ! grep -q "FAILED\|error" "$EVIDENCE/manifest-verification.txt" || {
    echo "manifest verification failed" >&2; exit 1; }
printf 'All E2.3c1-M0 bounded controls passed. Evidence: %s\n' "$EVIDENCE"