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

record gate-default-build make -C "$TMP/c" qwen36 \
    METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-default-symbol-control sh -c \
    '! nm "$1" | grep -q c30e_cctv_' sh "$TMP/c/qwen36"
shasum -a 256 "$TMP/c/qwen36" > "$EVIDENCE/gate-executable-hashes.txt"
record gate-explicit-off-control make -C "$TMP/c" qwen36 \
    C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-on-build make -C "$TMP/c" qwen36 C30E_CCTV_ENABLED=1 \
    METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-on-symbol-control sh -c \
    'nm "$1" | grep -q c30e_cctv_capture_context_init' sh "$TMP/c/qwen36"
shasum -a 256 "$TMP/c/qwen36" >> "$EVIDENCE/gate-executable-hashes.txt"
record gate-off-rebuild make -C "$TMP/c" qwen36 C30E_CCTV_ENABLED=0 \
    METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-off-after-on-symbol-control sh -c \
    '! nm "$1" | grep -q c30e_cctv_' sh "$TMP/c/qwen36"
shasum -a 256 "$TMP/c/qwen36" >> "$EVIDENCE/gate-executable-hashes.txt"
record disabled-metal-build make -C "$TMP/c" qwen36 C30E_CCTV_ENABLED=0 \
    METAL=1 CUDA=0 HIP=0 VK=0 XDNA=0
record disabled-metal-symbol-control sh -c \
    '! nm "$1" | grep -q c30e_cctv_' sh "$TMP/c/qwen36"
shasum -a 256 "$TMP/c/qwen36" >> "$EVIDENCE/gate-executable-hashes.txt"
record invalid-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=2' sh "$TMP/c"
record accelerated-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 METAL=1' sh "$TMP/c"
record accelerated-flag-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DCOLI_METAL' sh "$TMP/c"

record normal-build make -C "$TMP/c" tests/test_qwen36_cctv_lifecycle \
    C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 \
    'EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations -Wno-deprecated-pragma -Wno-unused-variable'
cp "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$TMP/c/tests/test_qwen36_cctv_lifecycle.normal"
for case_name in off excluded rejected normal cancel stop degraded alloc-fail init-fail transient persistent release; do
    record "normal-$case_name" "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$case_name"
done

record sanitizer-build make -C "$TMP/c" -B tests/test_qwen36_cctv_lifecycle \
    C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0 \
    'EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations -Wno-deprecated-pragma -Wno-unused-variable -O1 -fsanitize=address,undefined -fno-omit-frame-pointer' \
    'EXTRA_LDFLAGS=-fsanitize=address,undefined'
cp "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$TMP/c/tests/test_qwen36_cctv_lifecycle.asan-ubsan"
for case_name in off excluded rejected normal cancel stop degraded alloc-fail init-fail transient persistent release; do
    record "sanitizer-$case_name" env ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 \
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
    > "$EVIDENCE/evidence-output-hashes.txt"
shasum -a 256 -c "$EVIDENCE/evidence-output-hashes.txt" \
    > "$EVIDENCE/manifest-verification.txt"
