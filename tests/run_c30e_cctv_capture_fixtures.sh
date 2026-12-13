#!/bin/sh
# C30e E2.3b1 — isolated capture-adapter fixture runner (macOS-compatible).
# PROVIDED ONLY; not part of production builds.
set -eu

cd "$(dirname "$0")/.."

OUT="$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3b1.XXXXXX")"
echo "fixture output: $OUT"

run_bounded() {
    if command -v timeout >/dev/null 2>&1; then
        timeout 60s "$@"
    elif command -v perl >/dev/null 2>&1; then
        perl -e 'alarm shift; exec @ARGV' 60 "$@"
    else
        echo "ERROR: no bounded execution mechanism available" >&2
        return 1
    fi
}

echo "== fixture: compile-disabled capture path (zero recorder calls) =="
clang -std=c11 -Wall -Wextra -Werror -Ic -DC30E_CCTV_ENABLED=0 \
    -o "$OUT/test_c30e_cctv_capture_compile_off" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    tests/test_c30e_cctv_capture_compile_off.c -lpthread
run_bounded "$OUT/test_c30e_cctv_capture_compile_off"

echo "== fixtures 1-11: capture adapter lifecycle and identity =="
clang -std=c11 -Wall -Wextra -Werror -Ic -DC30E_CCTV_ENABLED=1 \
    -DC30E_CCTV_CAPTURE_TEST \
    -o "$OUT/test_c30e_cctv_capture_fixtures" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    tests/test_c30e_cctv_capture_fixtures.c -lpthread
run_bounded "$OUT/test_c30e_cctv_capture_fixtures"

echo "ALL CAPTURE FIXTURES COMPLETED (artifacts in $OUT)"
