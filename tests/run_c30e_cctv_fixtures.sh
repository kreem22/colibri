#!/bin/sh
# C30e E2.1b — isolated fixture runner with bounded execution timeout.
# This script is PROVIDED ONLY; it has not been executed.
set -eu

cd "$(dirname "$0")/.."
OUT="${TMPDIR:-/tmp}/c30e_e2_1b_fixtures"
mkdir -p "$OUT"

echo "== compile fixture 1 (compile-disabled argument non-evaluation) =="
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=0 \
  -o "$OUT/test_c30e_cctv_compile_off" \
  tests/test_c30e_cctv_compile_off.c

echo "== compile fixtures 2-15 (against standalone recorder only) =="
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 \
  -o "$OUT/test_c30e_cctv_fixtures" \
  c/c30e_cctv_observer.c tests/test_c30e_cctv_fixtures.c -lpthread

echo "== run fixture 1 (timeout 10s) =="
timeout 10s "$OUT/test_c30e_cctv_compile_off"

echo "== run fixtures 2-15 (timeout 10s) =="
timeout 10s "$OUT/test_c30e_cctv_fixtures"

echo "ALL FIXTURES COMPLETED"