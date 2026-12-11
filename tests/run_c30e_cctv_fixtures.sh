#!/bin/sh
# C30e E2.1e — isolated fixture runner (macOS-compatible).
# PROVIDED ONLY; not executed as part of this assignment.
set -eu

cd "$(dirname "$0")/.."

# Unique output directory: no production binaries or build artifacts are touched.
OUT="$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_1c.XXXXXX")"
echo "fixture output: $OUT"

# Bounded execution: GNU timeout where available, perl alarm on macOS.
run_bounded() {
    if command -v timeout >/dev/null 2>&1; then
        timeout 10s "$@"
    elif command -v perl >/dev/null 2>&1; then
        perl -e 'alarm shift; exec @ARGV' 10 "$@"
    else
        echo "ERROR: no bounded execution mechanism available" >&2
        return 1
    fi
}

echo "== fixture 1: compile-disabled argument non-evaluation =="
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=0 \
    -o "$OUT/test_c30e_cctv_compile_off" \
    tests/test_c30e_cctv_compile_off.c
run_bounded "$OUT/test_c30e_cctv_compile_off"

echo "== fixtures 2-15: base recorder =="
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 \
    -o "$OUT/test_c30e_cctv_fixtures" \
    c/c30e_cctv_observer.c tests/test_c30e_cctv_fixtures.c -lpthread
run_bounded "$OUT/test_c30e_cctv_fixtures"

echo "== fixtures 16-37: hardening (compile-gated allocation/shutdown hooks) =="
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_TEST_HOOKS=1 \
    -o "$OUT/test_c30e_cctv_hardening" \
    c/c30e_cctv_observer.c tests/test_c30e_cctv_hardening.c -lpthread
run_bounded "$OUT/test_c30e_cctv_hardening"

echo "ALL FIXTURES COMPLETED (artifacts in $OUT)"