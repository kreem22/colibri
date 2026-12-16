#!/bin/sh
# E2.3c1-Q qualification campaign: Qwen logical and CPU computational camera
# installation. Runs the complete bounded campaign into one evidence bundle:
#
#   1. production CPU build gate controls (C30E_CCTV_ENABLED=1 link + symbol
#      control, =0 link-exclusion control, accelerated/test-hook gate
#      rejections) — compiled without launching a model or service;
#   2. the 34 accepted standalone adapter fixture groups (normal and
#      fail-fast ASan+UBSan), preserved unchanged;
#   3. the accepted production lifecycle regressions (normal and sanitizer),
#      preserved unchanged;
#   4. the new typed computational camera integration fixtures (normal and
#      fail-fast ASan+UBSan), driving the exact production camera functions
#      model-free;
#   5. runtime-OFF noninterference (within the typed and lifecycle fixtures);
#   6. evidence manifest, source/executable bindings and protected-path check.
#
# No model launch, service execution, GPU implementation, live inference or
# optimization is performed. The recorder, validator, Qwen production source
# outside the authorized camera installation, Metal backend, Makefile,
# inference kernels and historical evidence are not modified.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_Q_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_Q/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/qwen36_cctv_q.XXXXXX")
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

# Build from tracked source in a fresh tree; overlay only the working-tree
# camera installation, its fixtures and this runner. No workspace executable or
# object is touched.
git archive HEAD c | tar -x -C "$TMP"
cp c/qwen36.c "$TMP/c/qwen36.c"
cp c/tests/test_qwen36_cctv_lifecycle.c "$TMP/c/tests/"
cp c/tests/test_qwen36_cctv_typed.c "$TMP/c/tests/"
cp c/tests/run_qwen36_cctv_q.sh "$TMP/c/tests/"

OMP_INC=${OMP_INC:-/opt/homebrew/opt/libomp/include}
OMP_LIB=${OMP_LIB:-/opt/homebrew/opt/libomp/lib}
MAKE_CCTV_OFF="C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0"
LIFE_WARN="EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations -Wno-deprecated-pragma -Wno-unused-variable"

# ---------------------------------------------------------------------------
# 1. Production CPU build gate controls (compiled, never launched).
# ---------------------------------------------------------------------------
record gate-on-build bounded 600 make -C "$TMP/c" qwen36 \
    C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-on-link-control sh -c \
    'grep -F -- "-o qwen36" "$1" >/dev/null && grep -F -- "qwen36_c30e_cctv_observer.o" "$1" && grep -F -- "qwen36_c30e_cctv_capture.o" "$1"' sh "$EVIDENCE/gate-on-build.log"
record gate-on-symbol-control sh -c \
    'nm "$1" > "$2" && grep -q c30e_cctv_capture_context_init "$2" && ! grep -q c30e_cctv_capture_test_ "$2" && ! grep -q q36_cctv_test_ "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-on.nm.txt"
record gate-off-build bounded 600 make -C "$TMP/c" qwen36 $MAKE_CCTV_OFF
record gate-off-symbol-control sh -c \
    'nm "$1" > "$2" && ! grep -q c30e_cctv_ "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-off.nm.txt"
record accelerated-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 METAL=1' sh "$TMP/c"
record test-hook-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_CAPTURE_TEST' sh "$TMP/c"

# ---------------------------------------------------------------------------
# 2. The 34 accepted standalone adapter fixture groups (preserved unchanged).
# ---------------------------------------------------------------------------
record adapter-normal-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS \
    -o "$TMP/adapter_fixtures" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_capture_fixtures.c -lpthread
record adapter-normal-fixtures bounded 300 "$TMP/adapter_fixtures"
record adapter-san-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -g -o "$TMP/adapter_fixtures_san" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_capture_fixtures.c -lpthread
record adapter-san-fixtures bounded 300 env \
    ASAN_OPTIONS=halt_on_error=1:abort_on_error=1 \
    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 "$TMP/adapter_fixtures_san"

# ---------------------------------------------------------------------------
# 3. Accepted production lifecycle regressions (preserved unchanged).
# ---------------------------------------------------------------------------
LIFECYCLE_CASES="off excluded rejected normal cancel stop degraded alloc-fail init-fail transient persistent release prefill-cancel prefill-stop decode-cancel decode-stop ordinary-terminal"
record lifecycle-normal-build bounded 600 make -C "$TMP/c" \
    tests/test_qwen36_cctv_lifecycle $MAKE_CCTV_OFF "$LIFE_WARN"
cp "$TMP/c/tests/test_qwen36_cctv_lifecycle" \
   "$TMP/c/tests/test_qwen36_cctv_lifecycle.normal"
for case_name in $LIFECYCLE_CASES; do
    record "lifecycle-$case_name" bounded 60 \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$case_name"
done
record lifecycle-san-build bounded 600 make -C "$TMP/c" -B \
    tests/test_qwen36_cctv_lifecycle $MAKE_CCTV_OFF \
    "EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations -Wno-deprecated-pragma -Wno-unused-variable -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" \
    "EXTRA_LDFLAGS=-fsanitize=address,undefined"
cp "$TMP/c/tests/test_qwen36_cctv_lifecycle" \
   "$TMP/c/tests/test_qwen36_cctv_lifecycle.asan-ubsan"
for case_name in $LIFECYCLE_CASES; do
    record "lifecycle-san-$case_name" bounded 60 \
        env ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 \
        UBSAN_OPTIONS=halt_on_error=1 \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle.asan-ubsan" "$case_name"
done

# ---------------------------------------------------------------------------
# 4. Typed computational camera integration fixtures (new).
# ---------------------------------------------------------------------------
TYPED_CASES="off admission-fail prefill-batched prefill-single-row reuse two-forward validator third-forward topology-unsupported excluded-paths verify-close abort-before-layer cancel-between-layers partial-failure privacy-ownership"
TYPED_CFLAGS="-O1 -Xclang -fopenmp -I$OMP_INC -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_INTEGRATION_TEST"
record typed-normal-build clang $TYPED_CFLAGS \
    c/tests/test_qwen36_cctv_typed.c \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/typed_fixtures"
for case_name in $TYPED_CASES; do
    record "typed-$case_name" bounded 60 \
        env DYLD_LIBRARY_PATH="$OMP_LIB" "$TMP/typed_fixtures" "$case_name"
done
record typed-san-build clang $TYPED_CFLAGS \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -g \
    c/tests/test_qwen36_cctv_typed.c \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/typed_fixtures_san"
for case_name in $TYPED_CASES; do
    record "typed-san-$case_name" bounded 60 \
        env DYLD_LIBRARY_PATH="$OMP_LIB" \
        ASAN_OPTIONS=halt_on_error=1:abort_on_error=1:detect_leaks=0 \
        UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
        "$TMP/typed_fixtures_san" "$case_name"
done

# ---------------------------------------------------------------------------
# 5. Protected-path verification against the Q assignment baseline.
# ---------------------------------------------------------------------------
Q_ASSIGNMENT_BASELINE=${Q_ASSIGNMENT_BASELINE:-797709687388308cfca3eb7017636be63078d7e6}
record protected-paths-check sh tests/check_c30e_protected_paths.sh \
    "$Q_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 6. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'q_assignment_baseline=%s\n' "$Q_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    shasum -a 256 \
        c/qwen36.c c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        c/tests/test_qwen36_cctv_lifecycle.c \
        c/tests/test_qwen36_cctv_typed.c \
        c/tests/run_qwen36_cctv_q.sh \
        tests/test_c30e_cctv_capture_fixtures.c \
        tests/check_c30e_protected_paths.sh
    shasum -a 256 "$TMP/c/qwen36" \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle.normal" \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle.asan-ubsan" \
        "$TMP/adapter_fixtures" "$TMP/adapter_fixtures_san" \
        "$TMP/typed_fixtures" "$TMP/typed_fixtures_san"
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
    "$TMP/typed_fixtures" "$TMP/typed_fixtures_san"
rm -rf "$TMP"

grep -q ": OK$" "$EVIDENCE/manifest-verification.txt" && \
    ! grep -q "FAILED\|error" "$EVIDENCE/manifest-verification.txt" || {
    echo "manifest verification failed" >&2; exit 1; }
printf 'All E2.3c1-Q bounded controls passed. Evidence: %s\n' "$EVIDENCE"