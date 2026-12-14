#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
EVIDENCE=${C30E_I1_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3B2_I1/run-$(date -u +%Y%m%dT%H%M%SZ)"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T}/qwen36_cctv_i1.XXXXXX")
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
import os
import signal
import subprocess
import sys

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

# Build from tracked source in a fresh tree; overlay only this committed runner's
# affected test target and harness. No workspace executable/object is touched.
git archive HEAD c | tar -x -C "$TMP"
cp c/Makefile "$TMP/c/Makefile"
cp c/qwen36.c "$TMP/c/qwen36.c"
cp c/tests/test_qwen36_cctv_lifecycle.c "$TMP/c/tests/"
cp c/tests/run_qwen36_cctv_lifecycle.sh "$TMP/c/tests/"

R1="$TMP/r1"
mkdir -p "$R1/c"
git archive 0b11018243403c411453ca9f03691bf07037798c c | tar -x -C "$R1"
cat > "$R1/c/tests/baseline_decode_stop.c" <<'EOF'
#define main qwen36_main_unused
#include "../qwen36.c"
#undef main
#include <stdio.h>
#include <stdlib.h>
int main(void) {
    setenv("SERVE","1",1);
    setenv("C30E_CCTV","1",1);
    unsetenv("CLEF_RECORDS");
    unsetenv("CLEF_TOKENIZE");
    g_q36_mux_slots=1;
    g_clef=0;
    g_pending_image.present=0;
    c30e_cctv_capture_test_reset();
    if (!q36_cctv_test_select()) return 2;
    q36_cctv_test_accept();
    q36_cctv_test_mark_control(0);
    int before=q36_cctv_test_outcome();
    q36_cctv_test_mark_ordinary_terminal();
    int after=q36_cctv_test_outcome();
    printf("decode-stop-before=%d decode-stop-after=%d\n",before,after);
    return before==3 && after==1 ? 0 : 1;
}
EOF
record baseline-r1-decode-stop bounded 180 sh -c \
    'clang -O1 -Xclang -fopenmp -I/opt/homebrew/opt/libomp/include -I"$1" -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_INTEGRATION_TEST "$1/tests/baseline_decode_stop.c" "$1/c30e_cctv_observer.c" "$1/c30e_cctv_capture.c" -lpthread -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -o "$1/tests/baseline_decode_stop" && "$1/tests/baseline_decode_stop"' sh "$R1/c"

record gate-default-build bounded 180 make -C "$TMP/c" qwen36 \
    METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-default-symbol-control sh -c \
    'nm "$1" > "$2" && ! grep -q c30e_cctv_ "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-default.nm.txt"
shasum -a 256 "$TMP/c/qwen36" > "$EVIDENCE/gate-executable-hashes.txt"
record gate-explicit-off-control bounded 180 make -C "$TMP/c" qwen36 \
    C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-on-build bounded 180 make -C "$TMP/c" qwen36 C30E_CCTV_ENABLED=1 \
    METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-on-symbol-control sh -c \
    'nm "$1" > "$2" && grep -q c30e_cctv_capture_context_init "$2" && ! grep -q c30e_cctv_capture_test_ "$2" && ! grep -q c30e_cctv_test_inject "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-on.nm.txt"
shasum -a 256 "$TMP/c/qwen36" >> "$EVIDENCE/gate-executable-hashes.txt"
record gate-off-rebuild bounded 180 make -C "$TMP/c" qwen36 C30E_CCTV_ENABLED=0 \
    METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-off-after-on-symbol-control sh -c \
    'nm "$1" > "$2" && ! grep -q c30e_cctv_ "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-off.nm.txt"
shasum -a 256 "$TMP/c/qwen36" >> "$EVIDENCE/gate-executable-hashes.txt"
record disabled-metal-build bounded 180 make -C "$TMP/c" qwen36 C30E_CCTV_ENABLED=0 \
    METAL=1 CUDA=0 HIP=0 VK=0 XDNA=0
record disabled-metal-symbol-control sh -c \
    'nm "$1" > "$2" && ! grep -q c30e_cctv_ "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-metal.nm.txt"
shasum -a 256 "$TMP/c/qwen36" >> "$EVIDENCE/gate-executable-hashes.txt"
record invalid-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=2' sh "$TMP/c"
record accelerated-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 METAL=1' sh "$TMP/c"
record accelerated-flag-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DCOLI_METAL' sh "$TMP/c"
record test-hook-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_CAPTURE_TEST' sh "$TMP/c"
record test-hook-valued-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_TEST_HOOKS=1' sh "$TMP/c"
record conflicting-gate-definition-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=0 EXTRA_CFLAGS=-DC30E_CCTV_ENABLED=1' sh "$TMP/c"

record excluded-qwen38-build bounded 180 make -C "$TMP/c" qwen38 \
    C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record excluded-qwen38-symbol-control sh -c \
    'nm "$1" > "$2" && ! grep -q c30e_cctv_ "$2"' sh "$TMP/c/qwen38" "$EVIDENCE/excluded-qwen38.nm.txt"

record gate-dry-run-control sh -c \
    'make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 > "$2"' sh "$TMP/c" "$EVIDENCE/gate-dry-run.txt"
record gate-dry-run-then-build bounded 180 make -C "$TMP/c" qwen36 \
    C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-change-unrelated-then-qwen bounded 180 sh -c \
    'make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && make -C "$1" qwen38 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && nm "$1/qwen36" > "$1/r2.nm" && grep -q c30e_cctv_capture_context_init "$1/r2.nm"' sh "$TMP/c"
record gate-change-dryrun-then-qwen bounded 180 sh -c \
    'make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && nm "$1/qwen36" > "$1/r2.nm" && grep -q c30e_cctv_capture_context_init "$1/r2.nm"' sh "$TMP/c"
record failed-enabled-retry bounded 180 sh -c \
    'rm -f "$1/qwen36" && ! make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_LDFLAGS=-Wl,-not-an-option >/dev/null 2>&1 && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && nm "$1/qwen36" > "$1/r2.nm" && grep -q c30e_cctv_capture_context_init "$1/r2.nm"' sh "$TMP/c"
record missing-private-object-rebuild bounded 180 sh -c \
    'rm -f "$1/qwen36_c30e_cctv_observer.o" "$1/qwen36_c30e_cctv_capture.o" && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && nm "$1/qwen36" > "$1/r2.nm" && grep -q c30e_cctv_capture_context_init "$1/r2.nm"' sh "$TMP/c"
record existing-object-reuse bounded 180 sh -c \
    'make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && test -f "$1/qwen36_c30e_cctv_observer.o" && test -f "$1/qwen36_c30e_cctv_capture.o" && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && nm "$1/qwen36" > "$1/r2.nm" && grep -q c30e_cctv_capture_context_init "$1/r2.nm"' sh "$TMP/c"
record effective-compile-flag-change bounded 180 sh -c \
    'make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O0 >/dev/null && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O1 >/dev/null && nm "$1/qwen36" > "$1/r2.nm" && grep -q c30e_cctv_capture_context_init "$1/r2.nm"' sh "$TMP/c"

record phase2-with-cctv-build bounded 180 make -C "$TMP/c" qwen36-phase2-stats-check \
    C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0

record normal-build bounded 180 make -C "$TMP/c" tests/test_qwen36_cctv_lifecycle \
    C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 \
    'EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations -Wno-deprecated-pragma -Wno-unused-variable'
cp "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$TMP/c/tests/test_qwen36_cctv_lifecycle.normal"
for case_name in off excluded rejected normal cancel stop degraded alloc-fail init-fail transient persistent release prefill-cancel prefill-stop decode-cancel decode-stop ordinary-terminal alloc-fail-normal alloc-fail-stop alloc-fail-cancel init-fail-normal init-fail-stop init-fail-cancel; do
    record "normal-$case_name" bounded 30 "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$case_name"
done

record sanitizer-build bounded 180 make -C "$TMP/c" -B tests/test_qwen36_cctv_lifecycle \
    C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 \
    'EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations -Wno-deprecated-pragma -Wno-unused-variable -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer' \
    'EXTRA_LDFLAGS=-fsanitize=address,undefined'
cp "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$TMP/c/tests/test_qwen36_cctv_lifecycle.asan-ubsan"
for case_name in off excluded rejected normal cancel stop degraded alloc-fail init-fail transient persistent release prefill-cancel prefill-stop decode-cancel decode-stop ordinary-terminal alloc-fail-normal alloc-fail-stop alloc-fail-cancel init-fail-normal init-fail-stop init-fail-cancel; do
    record "sanitizer-$case_name" bounded 30 env ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 \
        UBSAN_OPTIONS=halt_on_error=1 "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$case_name"
done

{
    shasum -a 256 c/qwen36.c c/Makefile c/c30e_cctv_capture.c \
        c/c30e_cctv_capture.h c/c30e_cctv_observer.c \
        c/c30e_cctv_observer.h c/tests/test_qwen36_cctv_lifecycle.c \
        c/tests/run_qwen36_cctv_lifecycle.sh \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle.normal" \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle.asan-ubsan" \
        "$TMP/c/qwen36"
} > "$EVIDENCE/bindings.txt"
shasum -a 256 "$EVIDENCE"/*.log "$STATUS" \
    "$EVIDENCE/resource-preflight.txt" "$EVIDENCE/bindings.txt" \
    "$EVIDENCE/gate-executable-hashes.txt" \
    "$EVIDENCE"/gate-*.nm.txt "$EVIDENCE/excluded-qwen38.nm.txt" \
    "$EVIDENCE/gate-dry-run.txt" \
    > "$EVIDENCE/evidence-output-hashes.txt"
shasum -a 256 -c "$EVIDENCE/evidence-output-hashes.txt" \
    > "$EVIDENCE/manifest-verification.txt"
