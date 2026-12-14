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

assert_qwen36_link() {
    grep -F -- '-o qwen36' "$1" >/dev/null
}

assert_qwen36_cctv_compile_and_link() {
    grep -F -- '-c c30e_cctv_observer.c -o qwen36_c30e_cctv_observer.o' "$1" >/dev/null
    grep -F -- '-c c30e_cctv_capture.c -o qwen36_c30e_cctv_capture.o' "$1" >/dev/null
    grep -F -- '-o qwen36' "$1" >/dev/null
    grep -F -- 'qwen36_c30e_cctv_observer.o' "$1" >/dev/null
    grep -F -- 'qwen36_c30e_cctv_capture.o' "$1" >/dev/null
}

assert_qwen36_off_link() {
    grep -F -- '-o qwen36' "$1" >/dev/null
    ! grep -F -- 'qwen36_c30e_cctv_' "$1" >/dev/null
}

record_build_binding() {
    shasum -a 256 "$TMP/c/qwen36" "$TMP/c/.c30e-cctv-build-config" \
        "$TMP/c/.build-config" "$TMP/c/qwen36_c30e_cctv_observer.o" \
        "$TMP/c/qwen36_c30e_cctv_capture.o" > "$EVIDENCE/$1.bindings.txt"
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
assert_qwen36_link "$EVIDENCE/gate-default-build.log"
assert_qwen36_off_link "$EVIDENCE/gate-default-build.log"
record gate-default-symbol-control sh -c \
    'nm "$1" > "$2" && ! grep -q c30e_cctv_ "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-default.nm.txt"
shasum -a 256 "$TMP/c/qwen36" > "$EVIDENCE/gate-executable-hashes.txt"
record gate-explicit-off-control bounded 180 make -C "$TMP/c" qwen36 \
    C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
! grep -F -- '-o qwen36' "$EVIDENCE/gate-explicit-off-control.log" >/dev/null
record gate-on-build bounded 180 make -C "$TMP/c" qwen36 C30E_CCTV_ENABLED=1 \
    METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
assert_qwen36_cctv_compile_and_link "$EVIDENCE/gate-on-build.log"
record_build_binding gate-on-build
record gate-on-symbol-control sh -c \
    'nm "$1" > "$2" && grep -q c30e_cctv_capture_context_init "$2" && ! grep -q c30e_cctv_capture_test_ "$2" && ! grep -q c30e_cctv_test_inject "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-on.nm.txt"
shasum -a 256 "$TMP/c/qwen36" >> "$EVIDENCE/gate-executable-hashes.txt"
record gate-off-rebuild bounded 180 sh -c \
    'make -C "$1" qwen38 C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 && make -C "$1" qwen36 C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0' sh "$TMP/c"
assert_qwen36_off_link "$EVIDENCE/gate-off-rebuild.log"
record_build_binding gate-off-rebuild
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

record gate-off-unrelated-on-then-qwen bounded 180 sh -c \
    'make -C "$1" qwen38 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 && nm "$1/qwen38" > "$1/r3-qwen38-on.nm" && ! grep -q c30e_cctv_ "$1/r3-qwen38-on.nm" && nm "$1/qwen36" > "$1/r3-qwen36-on.nm" && grep -q c30e_cctv_capture_context_init "$1/r3-qwen36-on.nm"' sh "$TMP/c"
assert_qwen36_cctv_compile_and_link "$EVIDENCE/gate-off-unrelated-on-then-qwen.log"
nm "$TMP/c/qwen38" > "$EVIDENCE/excluded-qwen38.nm.txt"
! grep -q c30e_cctv_ "$EVIDENCE/excluded-qwen38.nm.txt"
record_build_binding gate-off-unrelated-on-then-qwen
record excluded-qwen38-symbol-control sh -c \
    'nm "$1" > "$2" && ! grep -q c30e_cctv_ "$2"' sh "$TMP/c/qwen38" "$EVIDENCE/excluded-qwen38.nm.txt"

record gate-dry-run-off-build bounded 180 make -C "$TMP/c" qwen36 \
    C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
assert_qwen36_off_link "$EVIDENCE/gate-dry-run-off-build.log"
record gate-dry-run-control sh -c \
    'shasum -a 256 "$1/qwen36" "$1/.c30e-cctv-build-config" "$1/.build-config" > "$2.before" && make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 > "$2" && shasum -a 256 "$1/qwen36" "$1/.c30e-cctv-build-config" "$1/.build-config" > "$2.after" && cmp "$2.before" "$2.after" && grep -F -- "-o qwen36" "$2"' sh "$TMP/c" "$EVIDENCE/gate-dry-run.txt"
record gate-dry-run-then-build bounded 180 make -C "$TMP/c" qwen36 \
    C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
assert_qwen36_cctv_compile_and_link "$EVIDENCE/gate-dry-run-then-build.log"
record_build_binding gate-dry-run-then-build
record gate-flag-unrelated-then-qwen bounded 180 sh -c \
    'make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O0 && make -C "$1" qwen38 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O1 && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O1 && nm "$1/qwen36" > "$1/r3-flag-unrelated.nm" && grep -q c30e_cctv_capture_context_init "$1/r3-flag-unrelated.nm"' sh "$TMP/c"
grep -F -- '-O0' "$EVIDENCE/gate-flag-unrelated-then-qwen.log" >/dev/null
grep -F -- '-O1' "$EVIDENCE/gate-flag-unrelated-then-qwen.log" >/dev/null
assert_qwen36_cctv_compile_and_link "$EVIDENCE/gate-flag-unrelated-then-qwen.log"
record_build_binding gate-flag-unrelated-then-qwen
record gate-change-dryrun-then-qwen bounded 180 sh -c \
    'make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O0 && make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O1 > "$2" && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O1 && nm "$1/qwen36" > "$1/r3-flag-dryrun.nm" && grep -q c30e_cctv_capture_context_init "$1/r3-flag-dryrun.nm"' sh "$TMP/c" "$EVIDENCE/effective-compile-flag-dry-run.txt"
grep -F -- '-O1' "$EVIDENCE/effective-compile-flag-dry-run.txt" >/dev/null
assert_qwen36_cctv_compile_and_link "$EVIDENCE/gate-change-dryrun-then-qwen.log"
record_build_binding gate-change-dryrun-then-qwen
record failed-enabled-retry bounded 180 sh -c \
    'make -C "$1" qwen36 C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 >/dev/null && shasum -a 256 "$1/qwen36" > "$2/off-executable.sha256" && cp "$1/.c30e-cctv-build-config" "$2/off-config.stamp" && ! make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_LDFLAGS=-lcolibri_c30e_missing > "$1/r3-failed-link.log" 2>&1 && cat "$1/r3-failed-link.log" && test -f "$1/qwen36" && shasum -a 256 "$1/qwen36" > "$2/after-failed-executable.sha256" && cmp "$2/off-executable.sha256" "$2/after-failed-executable.sha256" && cmp "$2/off-config.stamp" "$1/.c30e-cctv-build-config" && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 && nm "$1/qwen36" > "$1/r3-retry.nm" && grep -q c30e_cctv_capture_context_init "$1/r3-retry.nm"' sh "$TMP/c" "$EVIDENCE"
assert_qwen36_cctv_compile_and_link "$EVIDENCE/failed-enabled-retry.log"
record_build_binding failed-enabled-retry
record missing-private-object-rebuild bounded 180 sh -c \
    'rm -f "$1/qwen36_c30e_cctv_capture.o" && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 && test -f "$1/qwen36_c30e_cctv_capture.o" && nm "$1/qwen36" > "$1/r3-missing-object.nm" && grep -q c30e_cctv_capture_context_init "$1/r3-missing-object.nm"' sh "$TMP/c"
grep -F -- '-c c30e_cctv_capture.c -o qwen36_c30e_cctv_capture.o' "$EVIDENCE/missing-private-object-rebuild.log" >/dev/null
assert_qwen36_link "$EVIDENCE/missing-private-object-rebuild.log"
record_build_binding missing-private-object-rebuild
record existing-object-reuse bounded 180 sh -c \
    'shasum -a 256 "$1/qwen36" "$1/.c30e-cctv-build-config" "$1/.build-config" "$1/qwen36_c30e_cctv_observer.o" "$1/qwen36_c30e_cctv_capture.o" > "$2.before" && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 && shasum -a 256 "$1/qwen36" "$1/.c30e-cctv-build-config" "$1/.build-config" "$1/qwen36_c30e_cctv_observer.o" "$1/qwen36_c30e_cctv_capture.o" > "$2.after" && cmp "$2.before" "$2.after" && nm "$1/qwen36" > "$1/r3-reuse.nm" && grep -q c30e_cctv_capture_context_init "$1/r3-reuse.nm"' sh "$TMP/c" "$EVIDENCE/existing-object-reuse.bindings.txt"
! grep -F -- '-o qwen36' "$EVIDENCE/existing-object-reuse.log" >/dev/null
record effective-compile-flag-change bounded 180 sh -c \
    'make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O0 && make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O1 > "$2/effective-compile-flag-dry-run.txt" && make -C "$1" qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 EXTRA_CFLAGS=-O1 && nm "$1/qwen36" > "$1/r3-flags.nm" && grep -q c30e_cctv_capture_context_init "$1/r3-flags.nm"' sh "$TMP/c" "$EVIDENCE"
grep -F -- '-O0' "$EVIDENCE/effective-compile-flag-change.log" >/dev/null
grep -F -- '-O1' "$EVIDENCE/effective-compile-flag-change.log" >/dev/null
grep -F -- '-O1' "$EVIDENCE/effective-compile-flag-dry-run.txt" >/dev/null
grep -F -- '-c c30e_cctv_observer.c -o qwen36_c30e_cctv_observer.o' "$EVIDENCE/effective-compile-flag-change.log" >/dev/null
assert_qwen36_cctv_compile_and_link "$EVIDENCE/effective-compile-flag-change.log"
record_build_binding effective-compile-flag-change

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
        "$TMP/c/qwen36" "$TMP/c/qwen36_c30e_cctv_observer.o" \
        "$TMP/c/qwen36_c30e_cctv_capture.o" \
        "$TMP/c/.c30e-cctv-build-config" "$TMP/c/.build-config"
} > "$EVIDENCE/bindings.txt"
(
    cd "$EVIDENCE"
    find . -type f ! -name evidence-output-hashes.txt \
        ! -name manifest-verification.txt | LC_ALL=C sort |
        while IFS= read -r path; do shasum -a 256 "$path"; done
) > "$EVIDENCE/evidence-output-hashes.txt"
(
    cd "$EVIDENCE"
    shasum -a 256 -c evidence-output-hashes.txt
) > "$EVIDENCE/manifest-verification.txt"
