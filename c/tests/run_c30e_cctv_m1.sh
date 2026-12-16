#!/bin/sh
# E2.3c1-M1 qualification campaign: the Metal backend observation ABI
# (contract §5 M1 boundary; §0.5 binding clock decision): the private
# plain-C ColiIq2GpuTrace ABI, optional traced variants of the three
# synchronous IQ2_XXS outcome paths (existing symbols delegate with
# trace=NULL), trace facts at the actual execution boundaries, and the
# compile-only qualification obligations. Runs the complete bounded
# campaign into one evidence bundle:
#
#   1. compile-only production configuration of backend_metal.mm plus the
#      defined-symbol check (existing outcome symbols preserved, traced
#      variants additive);
#   2. compile-only lifetime-test configuration (-DCOLI_METAL_LIFETIME_TEST)
#      plus the defined-symbol check;
#   3. frozen-E1 structure and existing-symbol compatibility against an
#      isolated extraction of the assignment baseline (the E1 result header
#      and backend_metal.h are byte-identical; the baseline object defines
#      the three accepted outcome symbols; the corrected object defines
#      them plus the three traced variants);
#   4. plain-C and Objective-C++ ABI compatibility checks (compile-only:
#      the frozen E1 layout, the bounded typed trace layout and the
#      consistent declarations across the C/ObjC++ boundary);
#   5. source-placement verification of the trace markers at the §1.2
#      boundaries, with negative controls for a missing marker, a misplaced
#      marker and a missing fresh-state init (each mutation MUST fail the
#      verifier);
#   6. the 55 accepted adapter fixture groups (preservation: the adapter,
#      recorder, validator and schema are untouched by this stage);
#   7. protected-path check against the M1 assignment baseline;
#   8. evidence manifest, source/executable bindings and manifest
#      verification.
#
# COMPILE-ONLY: no backend executable is linked or run, no Metal device,
# dispatch or model launch is performed, and no inference is executed.
# The recorder, validator, schema, Makefile, Qwen production source,
# inference kernels, frozen E1 and historical evidence are not modified.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_M1_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_M1/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3c1_m1.XXXXXX")
STATUS="$EVIDENCE/status.tsv"
: > "$STATUS"

M1_ASSIGNMENT_BASELINE=${M1_ASSIGNMENT_BASELINE:-df50a963e0c5f2c75793ce013acc0c2bb5b681b8}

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

# record_expect_fail: runs a command and requires a NONZERO exit (used for
# the placement-verifier negative controls: a mutation must be detected).
record_expect_fail() {
    name=$1
    shift
    log="$EVIDENCE/$name.log"
    {
        printf 'COMMAND:'
        for arg do printf ' %s' "$arg"; done
        printf '\nEXPECTATION: nonzero exit (mutation detected)\n'
    } > "$log"
    if "$@" >> "$log" 2>&1; then result=0; else result=$?; fi
    if [ "$result" -eq 0 ]; then
        printf 'exit_status=0\nMUTATION-NOT-DETECTED\n' >> "$log"
        printf '%s\t1\n' "$name" >> "$STATUS"
        cat "$log"
        return 1
    fi
    printf 'exit_status=%s (mutation detected)\n' "$result" >> "$log"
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
# 1. Compile-only production configuration + defined-symbol check.
# ---------------------------------------------------------------------------
record production-compile clang++ -x objective-c++ -std=gnu++17 -fobjc-arc \
    -O3 -Wno-deprecated-declarations -DCOLI_METAL \
    -c c/backend_metal.mm -o "$TMP/backend_prod.o"
record production-symbols-check sh -c '
    obj="'"$TMP"'/backend_prod.o"
    for sym in _coli_iq2_gemv_outcome _coli_iq2_gemm_outcome _coli_iq2_multi_outcome \
               _coli_iq2_gemv_outcome_traced _coli_iq2_gemm_outcome_traced \
               _coli_iq2_multi_outcome_traced; do
        nm "$obj" | grep -q " T ${sym}$" || { echo "MISSING $sym"; exit 1; }
    done
    echo "production object defines the 3 accepted outcome symbols + 3 traced variants"
'

# ---------------------------------------------------------------------------
# 2. Compile-only lifetime-test configuration + defined-symbol check.
# ---------------------------------------------------------------------------
record lifetime-compile clang++ -std=gnu++17 -fobjc-arc -O1 \
    -Wno-deprecated-declarations -DCOLI_METAL_LIFETIME_TEST \
    -c c/backend_metal.mm -o "$TMP/backend_lifetime.o"
record lifetime-symbols-check sh -c '
    obj="'"$TMP"'/backend_lifetime.o"
    for sym in _coli_iq2_gemv_outcome _coli_iq2_gemm_outcome _coli_iq2_multi_outcome \
               _coli_iq2_gemv_outcome_traced _coli_iq2_gemm_outcome_traced \
               _coli_iq2_multi_outcome_traced; do
        nm "$obj" | grep -q " T ${sym}$" || { echo "MISSING $sym"; exit 1; }
    done
    echo "lifetime-test object defines the 3 accepted outcome symbols + 3 traced variants"
'

# ---------------------------------------------------------------------------
# 3. Frozen-E1 structure and existing-symbol compatibility vs baseline.
# ---------------------------------------------------------------------------
record e1-header-frozen sh -c '
    git diff --quiet '"$M1_ASSIGNMENT_BASELINE"' -- c/c30e_e1_iq2_result.h \
        || { echo "E1 result header differs from baseline"; exit 1; }
    git diff --quiet '"$M1_ASSIGNMENT_BASELINE"' -- c/backend_metal.h \
        || { echo "backend_metal.h differs from baseline"; exit 1; }
    echo "frozen E1 result header and backend_metal.h byte-identical to baseline"
'
BASE_TREEDIR="$TMP/base-tree"
mkdir -p "$BASE_TREEDIR"
git archive "$M1_ASSIGNMENT_BASELINE" c | tar -x -C "$BASE_TREEDIR"
{
    printf 'baseline_revision=%s\n' "$(git rev-parse "$M1_ASSIGNMENT_BASELINE^{commit}")"
    printf 'baseline_backend_sha256='
    shasum -a 256 "$BASE_TREEDIR/c/backend_metal.mm" | cut -d' ' -f1
} > "$EVIDENCE/baseline-binding.txt"
printf 'exit_status=0\n' >> "$EVIDENCE/baseline-binding.txt"
record baseline-compile clang++ -x objective-c++ -std=gnu++17 -fobjc-arc \
    -O3 -Wno-deprecated-declarations -DCOLI_METAL \
    -c "$BASE_TREEDIR/c/backend_metal.mm" -o "$TMP/backend_base.o"
record baseline-symbol-compatibility sh -c '
    base="'"$TMP"'/backend_base.o"
    fixed="'"$TMP"'/backend_prod.o"
    for sym in _coli_iq2_gemv_outcome _coli_iq2_gemm_outcome _coli_iq2_multi_outcome; do
        nm "$base" | grep -q " T ${sym}$" || { echo "baseline missing $sym"; exit 1; }
        nm "$fixed" | grep -q " T ${sym}$" || { echo "corrected missing $sym"; exit 1; }
    done
    for sym in _coli_iq2_gemv_outcome_traced _coli_iq2_gemm_outcome_traced \
               _coli_iq2_multi_outcome_traced; do
        nm "$base" | grep -q " T ${sym}$" && { echo "baseline unexpectedly has $sym"; exit 1; }
        nm "$fixed" | grep -q " T ${sym}$" || { echo "corrected missing $sym"; exit 1; }
    done
    echo "existing symbols preserved; traced variants purely additive vs baseline"
'

# ---------------------------------------------------------------------------
# 4. Plain-C and Objective-C++ ABI compatibility checks (compile-only).
# ---------------------------------------------------------------------------
record abi-plain-c-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -c c/tests/test_c30e_e1_iq2_gpu_trace_abi.c -o "$TMP/abi_c.o"
record abi-plain-c-control sh -c '
    nm "'"$TMP"'/abi_c.o" | grep -q "U _coli_iq2_gemv_outcome_traced" || \
        { echo "traced symbol reference missing in C object"; exit 1; }
    echo "plain-C ABI object: frozen E1 layout, bounded trace layout, consistent declarations"
'
record abi-objcxx-build clang++ -x objective-c++ -std=gnu++17 -fobjc-arc \
    -Wall -Wextra -Werror -Ic \
    -c c/tests/test_c30e_e1_iq2_gpu_trace_abi.c -o "$TMP/abi_objxx.o"
record abi-objcxx-control sh -c '
    nm "'"$TMP"'/abi_objxx.o" | grep -q "U _coli_iq2_gemv_outcome_traced" || \
        { echo "traced symbol reference missing in ObjC++ object"; exit 1; }
    echo "Objective-C++ ABI object: identical layout and declarations across the boundary"
'

# ---------------------------------------------------------------------------
# 5. Source-placement verification + negative controls.
# ---------------------------------------------------------------------------
record placement-verify python3 c/tools/verify_c30e_m1_trace_placement.py \
    c/backend_metal.mm
python3 - "$TMP" <<'PY'
import sys
tmp = sys.argv[1]
with open("c/backend_metal.mm") as f:
    src = f.read()
# Missing-marker mutation (GEMV production commit stamp removed).
m = src.replace("  iq2_trace_submitted(trace);   /* actual commit boundary (§1.2 step 9) */\n",
                "", 1)
assert m != src
with open(tmp + "/mut_missing.c", "w") as f:
    f.write(m)
# Misplaced-marker mutation (GEMV encode stamp moved before endEncoding).
old = "  [e endEncoding];\n  if (trace) iq2_trace_stamp(trace, &trace->host_encode_ns);\n"
new = "  if (trace) iq2_trace_stamp(trace, &trace->host_encode_ns);\n  [e endEncoding];\n"
m = src.replace(old, new, 1)
assert m != src
with open(tmp + "/mut_misplaced.c", "w") as f:
    f.write(m)
# Missing-init mutation (GEMV fresh trace state removed).
m = src.replace("  iq2_trace_init(trace, C30E_E1_TRACE_KIND_GEMV);\n", "", 1)
assert m != src
with open(tmp + "/mut_noinit.c", "w") as f:
    f.write(m)
PY
record_expect_fail placement-negative-missing-marker \
    python3 c/tools/verify_c30e_m1_trace_placement.py "$TMP/mut_missing.c"
record_expect_fail placement-negative-misplaced-marker \
    python3 c/tools/verify_c30e_m1_trace_placement.py "$TMP/mut_misplaced.c"
record_expect_fail placement-negative-missing-init \
    python3 c/tools/verify_c30e_m1_trace_placement.py "$TMP/mut_noinit.c"

# ---------------------------------------------------------------------------
# 6. The 55 accepted adapter fixture groups (preservation).
# ---------------------------------------------------------------------------
record adapter-normal-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS \
    -o "$TMP/adapter_fixtures" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_capture_fixtures.c -lpthread
record adapter-normal-fixtures bounded 600 "$TMP/adapter_fixtures"

# ---------------------------------------------------------------------------
# 7. Protected-path verification against the M1 assignment baseline.
# ---------------------------------------------------------------------------
record protected-paths-check sh tests/check_c30e_protected_paths_m1.sh \
    "$M1_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 8. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'm1_assignment_baseline=%s\n' "$M1_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    shasum -a 256 \
        c/backend_metal.h c/backend_metal.mm c/c30e_e1_iq2_gpu_trace.h \
        c/c30e_e1_iq2_result.h \
        c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        c/tests/test_c30e_e1_iq2_gpu_trace_abi.c \
        c/tools/verify_c30e_m1_trace_placement.py \
        tests/test_c30e_cctv_capture_fixtures.c \
        c/tests/run_c30e_cctv_m1.sh \
        tests/check_c30e_protected_paths_m1.sh \
        docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md
    shasum -a 256 "$TMP/backend_prod.o" "$TMP/backend_lifetime.o" \
        "$TMP/backend_base.o" "$TMP/abi_c.o" "$TMP/abi_objxx.o" \
        "$TMP/adapter_fixtures"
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

rm -f "$TMP/backend_prod.o" "$TMP/backend_lifetime.o" "$TMP/backend_base.o" \
    "$TMP/abi_c.o" "$TMP/abi_objxx.o" "$TMP/adapter_fixtures" \
    "$TMP/mut_missing.c" "$TMP/mut_misplaced.c" "$TMP/mut_noinit.c"
rm -rf "$TMP"

grep -q ": OK$" "$EVIDENCE/manifest-verification.txt" && \
    ! grep -q "FAILED\|error" "$EVIDENCE/manifest-verification.txt" || {
    echo "manifest verification failed" >&2; exit 1; }
printf 'All E2.3c1-M1 bounded controls passed. Evidence: %s\n' "$EVIDENCE"