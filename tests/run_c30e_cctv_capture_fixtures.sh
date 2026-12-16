#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_R2_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_A_R4/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3b1_r2.XXXXXX")
STATUS="$EVIDENCE/status.tsv"
: > "$STATUS"

record_step() {
    name=$1
    shift
    log="$EVIDENCE/$name.log"
    {
        printf 'COMMAND:'
        for arg do printf ' %s' "$arg"; done
        printf '\n'
    } > "$log"
    if "$@" >> "$log" 2>&1; then
        result=0
    else
        result=$?
    fi
    printf 'exit_status=%s\n' "$result" >> "$log"
    printf '%s\t%s\n' "$name" "$result" >> "$STATUS"
    cat "$log"
    [ "$result" -eq 0 ]
}

record_bounded() {
    name=$1
    shift
    record_step "$name" perl -e 'alarm shift; exec @ARGV' 120 "$@"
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

BASELINE_REV=6ce24d116e4cf86cdb12a9ae211c354c54f556fc
R1_REV=ab9bbd80896c82ab5a14d1a6978e5dcf3c9c9cca
git show "$BASELINE_REV:c/c30e_cctv_capture.c" > "$TMP/c30e_cctv_capture.c"
git show "$BASELINE_REV:c/c30e_cctv_capture.h" > "$TMP/c30e_cctv_capture.h"
record_step baseline-build clang -std=c11 -Wall -Wextra -Werror \
    -DC30E_CCTV_ENABLED=1 -I"$TMP" -Ic -o "$TMP/baseline_ownership" \
    c/c30e_cctv_observer.c "$TMP/c30e_cctv_capture.c" \
    tests/test_c30e_cctv_capture_r1_baseline_ownership.c -lpthread
record_bounded baseline-ownership-reproduction "$TMP/baseline_ownership"

# R2 residual cleanup counterexamples: built from the UNCHANGED R1 source and
# run one case per isolated process so recorder globals cannot contaminate a
# later case. These preserve the exact pre-correction failure state.
mkdir -p "$TMP/r1"
git show "$R1_REV:c/c30e_cctv_capture.c" > "$TMP/r1/c30e_cctv_capture.c"
git show "$R1_REV:c/c30e_cctv_capture.h" > "$TMP/r1/c30e_cctv_capture.h"
record_step baseline-cleanup-build clang -std=c11 -Wall -Wextra -Werror \
    -I"$TMP/r1" -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST \
    -DC30E_CCTV_TEST_HOOKS -o "$TMP/baseline_cleanup" \
    c/c30e_cctv_observer.c "$TMP/r1/c30e_cctv_capture.c" \
    tests/test_c30e_cctv_capture_r2_baseline_cleanup.c -lpthread
for r2case in A B C D; do
    record_bounded "baseline-cleanup-$r2case" "$TMP/baseline_cleanup" "$r2case"
done

# E2.3c1-A-R3 R2-F01 pre-admission lifecycle reservation counterexample
# reproduction. Both independently reported counterexamples must reproduce
# against the unchanged assignment baseline (exit 0 only if they do), and
# the corrected adapter must refuse typed admission explicitly in both
# cases without fabricated recorder loss while preserving the legacy
# lifecycle-only behavior and the legitimate request terminal capacity.
R3_ASSIGNMENT_BASELINE=57ba04ecd5ddec7680c731400aeb1f673081d441
mkdir -p "$TMP/r3"
git show "$R3_ASSIGNMENT_BASELINE:c/c30e_cctv_capture.c" > "$TMP/r3/c30e_cctv_capture.c"
git show "$R3_ASSIGNMENT_BASELINE:c/c30e_cctv_capture.h" > "$TMP/r3/c30e_cctv_capture.h"
record_step r3-baseline-build clang -std=c11 -Wall -Wextra -Werror \
    -I"$TMP/r3" -Ic -DC30E_CCTV_ENABLED=1 \
    -o "$TMP/r3_repro_baseline" \
    c/c30e_cctv_observer.c "$TMP/r3/c30e_cctv_capture.c" \
    tests/test_c30e_cctv_capture_r3_baseline_reservation.c -lpthread
record_bounded r3-baseline-reproduction "$TMP/r3_repro_baseline" baseline
record_step r3-fixed-build clang -std=c11 -Wall -Wextra -Werror \
    -Ic -DC30E_CCTV_ENABLED=1 -o "$TMP/r3_repro_fixed" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    tests/test_c30e_cctv_capture_r3_baseline_reservation.c -lpthread
record_bounded r3-fixed-reproduction "$TMP/r3_repro_fixed" fixed

# E2.3c1-A-R4 R3-F01 terminal-reservation counterexample reproduction.
# Both independently reported counterexamples must reproduce against the
# unchanged assignment baseline (exit 0 only if they do), and the corrected
# adapter must establish the general invariant: typed admission refused when
# the existing lifecycle sequence compromised the terminal reservation,
# nonterminal records never consuming the dedicated terminal slot after
# admission, and the legitimate request terminal remaining emittable.
R4_ASSIGNMENT_BASELINE=813687de78e4d269ae93ce29e372b7e61a8e6b66
mkdir -p "$TMP/r4"
git show "$R4_ASSIGNMENT_BASELINE:c/c30e_cctv_capture.c" > "$TMP/r4/c30e_cctv_capture.c"
git show "$R4_ASSIGNMENT_BASELINE:c/c30e_cctv_capture.h" > "$TMP/r4/c30e_cctv_capture.h"
record_step r4-baseline-build clang -std=c11 -Wall -Wextra -Werror \
    -I"$TMP/r4" -Ic -DC30E_CCTV_ENABLED=1 \
    -o "$TMP/r4_repro_baseline" \
    c/c30e_cctv_observer.c "$TMP/r4/c30e_cctv_capture.c" \
    tests/test_c30e_cctv_capture_r4_baseline_terminal_reservation.c -lpthread
record_bounded r4-baseline-reproduction "$TMP/r4_repro_baseline" baseline
record_step r4-fixed-build clang -std=c11 -Wall -Wextra -Werror \
    -Ic -DC30E_CCTV_ENABLED=1 -o "$TMP/r4_repro_fixed" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    tests/test_c30e_cctv_capture_r4_baseline_terminal_reservation.c -lpthread
record_bounded r4-fixed-reproduction "$TMP/r4_repro_fixed" fixed

record_step normal-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST \
    -DC30E_CCTV_TEST_HOOKS -o "$TMP/r1_fixtures" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    c/c30e_cctv_validator.c tests/test_c30e_cctv_capture_fixtures.c -lpthread
record_bounded normal-fixtures "$TMP/r1_fixtures"

record_step sanitizer-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST \
    -DC30E_CCTV_TEST_HOOKS -fsanitize=address,undefined \
    -fno-sanitize-recover=all -fno-omit-frame-pointer -g \
    -o "$TMP/r1_fixtures_sanitized" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    c/c30e_cctv_validator.c tests/test_c30e_cctv_capture_fixtures.c -lpthread
record_step sanitizer-fixtures env \
    ASAN_OPTIONS=halt_on_error=1:abort_on_error=1 \
    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
    perl -e 'alarm 120; exec @ARGV' "$TMP/r1_fixtures_sanitized"

record_step compile-off-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=0 -o "$TMP/compile_off" \
    c/c30e_cctv_capture.c tests/test_c30e_cctv_capture_compile_off.c
record_bounded compile-off-control "$TMP/compile_off"
nm -u "$TMP/compile_off" > "$EVIDENCE/compile-off-undefined-symbols.txt"
if grep -E 'c30e_cctv_|_calloc|_malloc|clock_gettime' \
    "$EVIDENCE/compile-off-undefined-symbols.txt" > /dev/null; then
    printf 'compile-off link exclusion failed\n' >> "$EVIDENCE/status.txt"
    exit 1
fi
printf 'compile-off-link-exclusion=PASS\n' >> "$EVIDENCE/status.txt"

record_step resource-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -o "$TMP/resource" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    tests/test_c30e_cctv_capture_resource.c -lpthread
record_bounded resource-controls "$TMP/resource"

record_step cpp-c-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -c c/c30e_cctv_observer.c \
    -o "$TMP/observer.o"
record_step cpp-adapter-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -c c/c30e_cctv_capture.c \
    -o "$TMP/capture.o"
record_step cpp-caller-build clang++ -std=c++17 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -o "$TMP/cpp_caller" \
    "$TMP/observer.o" "$TMP/capture.o" \
    tests/test_c30e_cctv_capture_cpp.cpp -lpthread
record_bounded cpp-caller-control "$TMP/cpp_caller"

# E2.3c1-A-R4 performance qualification campaign (repeated, model-free,
# actual typed constructor + recorder paths). The qualification campaign is
# the 10-warmup/100-measured run; the sanitized build is a bounded
# correctness smoke only and its numbers are never used as targets.
record_step perf-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST \
    -o "$TMP/perf" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    tests/test_c30e_cctv_capture_perf.c -lpthread
record_bounded perf-campaign "$TMP/perf"
record_step perf-sanitizer-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -g -o "$TMP/perf_sanitized" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c \
    tests/test_c30e_cctv_capture_perf.c -lpthread
record_bounded perf-sanitized-smoke env \
    ASAN_OPTIONS=halt_on_error=1:abort_on_error=1 \
    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
    perl -e 'alarm 120; exec @ARGV' "$TMP/perf_sanitized" --smoke

# Protected-path verification against the R4 assignment baseline.
record_step protected-paths-check sh tests/check_c30e_protected_paths.sh \
    "$R4_ASSIGNMENT_BASELINE"

{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'baseline_adapter_revision=%s\n' "$BASELINE_REV"
    printf 'r1_adapter_revision=%s\n' "$R1_REV"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    shasum -a 256 \
        c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        tests/test_c30e_cctv_capture_fixtures.c \
        tests/test_c30e_cctv_capture_perf.c \
        tests/test_c30e_cctv_capture_compile_off.c \
        tests/test_c30e_cctv_capture_cpp.cpp \
        tests/test_c30e_cctv_capture_resource.c \
        tests/test_c30e_cctv_capture_r1_baseline_ownership.c \
        tests/test_c30e_cctv_capture_r2_baseline_cleanup.c \
        tests/test_c30e_cctv_capture_r3_baseline_reservation.c \
        tests/test_c30e_cctv_capture_r4_baseline_terminal_reservation.c \
        tests/check_c30e_protected_paths.sh \
        tests/run_c30e_cctv_capture_fixtures.sh
    shasum -a 256 "$TMP/baseline_ownership" "$TMP/baseline_cleanup" \
        "$TMP/r3_repro_baseline" "$TMP/r3_repro_fixed" \
        "$TMP/r4_repro_baseline" "$TMP/r4_repro_fixed" \
        "$TMP/r1_fixtures" "$TMP/r1_fixtures_sanitized" \
        "$TMP/compile_off" "$TMP/resource" "$TMP/cpp_caller" \
        "$TMP/perf" "$TMP/perf_sanitized"
} > "$EVIDENCE/bindings.txt"
printf 'exit_status=0\n' >> "$EVIDENCE/bindings.txt"
shasum -a 256 "$STATUS" "$EVIDENCE/resource-preflight.txt" \
    "$EVIDENCE/bindings.txt" "$EVIDENCE/compile-off-undefined-symbols.txt" \
    "$EVIDENCE/baseline-build.log" \
    "$EVIDENCE/baseline-ownership-reproduction.log" \
    "$EVIDENCE/baseline-cleanup-build.log" \
    "$EVIDENCE/baseline-cleanup-A.log" "$EVIDENCE/baseline-cleanup-B.log" \
    "$EVIDENCE/baseline-cleanup-C.log" "$EVIDENCE/baseline-cleanup-D.log" \
    "$EVIDENCE/r3-baseline-build.log" \
    "$EVIDENCE/r3-baseline-reproduction.log" \
    "$EVIDENCE/r3-fixed-build.log" \
    "$EVIDENCE/r3-fixed-reproduction.log" \
    "$EVIDENCE/r4-baseline-build.log" \
    "$EVIDENCE/r4-baseline-reproduction.log" \
    "$EVIDENCE/r4-fixed-build.log" \
    "$EVIDENCE/r4-fixed-reproduction.log" \
    "$EVIDENCE/normal-build.log" "$EVIDENCE/normal-fixtures.log" \
    "$EVIDENCE/sanitizer-build.log" "$EVIDENCE/sanitizer-fixtures.log" \
    "$EVIDENCE/compile-off-build.log" "$EVIDENCE/compile-off-control.log" \
    "$EVIDENCE/resource-build.log" "$EVIDENCE/resource-controls.log" \
    "$EVIDENCE/cpp-c-build.log" "$EVIDENCE/cpp-adapter-build.log" \
    "$EVIDENCE/cpp-caller-build.log" "$EVIDENCE/cpp-caller-control.log" \
    "$EVIDENCE/perf-build.log" "$EVIDENCE/perf-campaign.log" \
    "$EVIDENCE/perf-sanitizer-build.log" \
    "$EVIDENCE/perf-sanitized-smoke.log" \
    "$EVIDENCE/protected-paths-check.log" \
    > "$EVIDENCE/evidence-output-hashes.txt"

rm -f "$TMP/c30e_cctv_capture.c" "$TMP/c30e_cctv_capture.h" \
    "$TMP/baseline_ownership" "$TMP/baseline_cleanup" "$TMP/r1_fixtures" \
    "$TMP/r1_fixtures_sanitized" "$TMP/compile_off" "$TMP/resource" \
    "$TMP/observer.o" "$TMP/capture.o" "$TMP/cpp_caller" \
    "$TMP/perf" "$TMP/perf_sanitized" \
    "$TMP/r3_repro_baseline" "$TMP/r3_repro_fixed" \
    "$TMP/r4_repro_baseline" "$TMP/r4_repro_fixed"
rm -r "$TMP/r1" "$TMP/r3" "$TMP/r4"
if [ -d "$TMP/r1_fixtures_sanitized.dSYM" ]; then
    rm -r "$TMP/r1_fixtures_sanitized.dSYM"
fi
if [ -d "$TMP/perf_sanitized.dSYM" ]; then
    rm -r "$TMP/perf_sanitized.dSYM"
fi
rmdir "$TMP"

printf 'All R4 bounded controls passed. Evidence: %s\n' "$EVIDENCE"
