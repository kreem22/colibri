#!/bin/sh
# E2.3c1-M2 qualification campaign: the Qwen caller installation (contract
# §0M2 / §5 M2 boundary). Runs the complete bounded campaign into one
# evidence bundle:
#
#   1. the M2 model-free caller/backend integration fixtures (normal and
#      fail-fast ASan+UBSan), driving the exact production caller-side
#      observation helpers with the build-gated synthetic backend stub;
#   2. compile-OFF and profile-gate controls (CCTV-off and
#      Metal-profile-without-CCTV builds carry zero c30e_cctv symbols; the
#      runtime opt-in is exercised by the fixture scenarios);
#   3. preservation: the 55 accepted adapter fixture groups (normal and
#      fail-fast ASan+UBSan), the 19 accepted typed CPU integration
#      scenarios (normal and fail-fast ASan+UBSan), the accepted lifecycle
#      regressions (normal and fail-fast ASan+UBSan) and the relevant M1
#      ABI/source-placement controls;
#   4. bounded production source-placement verification of the M2 hooks in
#      the actual production functions, with negative mutation controls on
#      DISPOSABLE copies (each mutation must fail with the exact expected
#      CHECK id + token; the committed tree is never mutated);
#   5. protected-path verification against the M2 assignment baseline;
#   6. evidence manifest, source/executable bindings and manifest
#      verification.
#
# COMPILE/LINK-ONLY for the production paths: no backend executable is
# linked or run against a device, no Metal dispatch, no model launch, no
# inference execution and no service execution is performed. The recorder,
# validator, schema, Makefile, M1 backend, inference kernels, other engines
# and historical evidence are not modified.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_M2_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_M2/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3c1_m2.XXXXXX")
STATUS="$EVIDENCE/status.tsv"
: > "$STATUS"

M2_ASSIGNMENT_BASELINE=${M2_ASSIGNMENT_BASELINE:-9c331671643dec732bce421d4d92955abbc9c73e}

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
        return 1
    fi
    printf 'exit_status=%s (mutation detected)\n' "$result" >> "$log"
    printf '%s\t0\n' "$name" >> "$STATUS"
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

OMP_INC=${OMP_INC:-/opt/homebrew/opt/libomp/include}
OMP_LIB=${OMP_LIB:-/opt/homebrew/opt/libomp/lib}
MAKE_OFF="C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0"
M2_FIXTURE_CFLAGS="-O1 -Xclang -fopenmp -I$OMP_INC -Ic -DCOLI_METAL \
-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST \
-DC30E_CCTV_TEST_HOOKS -DC30E_CCTV_INTEGRATION_TEST \
-Wno-deprecated-declarations -Wno-deprecated-pragma"
M2_CASES="gemv-lifecycle gemm-synthetic multi-one-slice multi-many-slices \
multi-mixed refusals-all caller-gates error-terminal other-terminal \
unknown-terminal missing-timestamps inconsistent-timestamps malformed-version \
malformed-domains trace-result-mismatch fixture-only-isolation first-second-gemv \
partial-batch-fallback scratch-reuse ambiguous-match duplicate-settle \
wrong-quantity stale-token-forward parent-cancel-pending cap-16 \
two-forward-caps optin-off metal-not-requested observation-failure-stop \
final-scope-cleanup e1-off-independence e1-on-preservation \
inference-preservation no-stale-after-finish privacy-identities"

# ---------------------------------------------------------------------------
# 1. M2 model-free caller/backend integration fixtures (normal).
# ---------------------------------------------------------------------------
record m2-fixture-build clang $M2_FIXTURE_CFLAGS \
    c/tests/test_qwen36_cctv_metal.c \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    c/tests/test_qwen36_cctv_metal_backend_stub.c \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/m2_fixtures"
for case_name in $M2_CASES; do
    record "m2-$case_name" bounded 60 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        "$TMP/m2_fixtures" "$case_name"
done
for value in "0" "2" "true" "1 " " 1" "01"; do
    record "m2-optin-invalid[$value]" bounded 60 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        "$TMP/m2_fixtures" optin-invalid "$value"
done

# ---------------------------------------------------------------------------
# 2. M2 fixtures under strict fail-fast ASan/UBSan.
# ---------------------------------------------------------------------------
record m2-fixture-san-build clang $M2_FIXTURE_CFLAGS \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -g \
    c/tests/test_qwen36_cctv_metal.c \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    c/tests/test_qwen36_cctv_metal_backend_stub.c \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/m2_fixtures_san"
for case_name in $M2_CASES; do
    record "m2-san-$case_name" bounded 60 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        ASAN_OPTIONS=halt_on_error=1:abort_on_error=1:detect_leaks=0 \
        UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
        "$TMP/m2_fixtures_san" "$case_name"
done
for value in "0" "2" "true"; do
    record "m2-san-optin-invalid[$value]" bounded 60 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        ASAN_OPTIONS=halt_on_error=1:detect_leaks=0 \
        UBSAN_OPTIONS=halt_on_error=1 \
        "$TMP/m2_fixtures_san" optin-invalid "$value"
done

# ---------------------------------------------------------------------------
# 3. Compile-OFF and profile-gate controls (compiled, never launched).
# ---------------------------------------------------------------------------
record compile-off-build clang -c -std=gnu11 -Xclang -fopenmp \
    -I"$OMP_INC" -Ic -O1 -Wno-deprecated-declarations \
    -Wno-deprecated-pragma c/qwen36.c -o "$TMP/qwen36_off.o"
record compile-off-symbol-control sh -c \
    '! nm "'"$TMP"'/qwen36_off.o" | grep -q c30e_cctv_'
record metal-profile-without-cctv-build clang -c -std=gnu11 -Xclang -fopenmp \
    -I"$OMP_INC" -Ic -O1 -DC30E_CCTV_METAL_ENABLED=1 -DCOLI_METAL \
    -Wno-deprecated-declarations -Wno-deprecated-pragma \
    c/qwen36.c -o "$TMP/qwen36_profile_only.o"
record metal-profile-without-cctv-symbol-control sh -c \
    '! nm "'"$TMP"'/qwen36_profile_only.o" | grep -q c30e_cctv_'
record metal-profile-without-cctv-gpu-symbol-control sh -c \
    '! nm "'"$TMP"'/qwen36_profile_only.o" | grep -q q36_cctv_gpu'

# ---------------------------------------------------------------------------
# 4. Preservation: the 55 accepted adapter fixture groups.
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
    -fno-omit-frame-pointer -g -o "$TMP/adapter_fixtures_san" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_capture_fixtures.c -lpthread
record adapter-san-fixtures bounded 600 env \
    ASAN_OPTIONS=halt_on_error=1:abort_on_error=1:detect_leaks=0 \
    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
    "$TMP/adapter_fixtures_san"

# ---------------------------------------------------------------------------
# 5. Preservation: the 19 accepted typed CPU integration scenarios.
# ---------------------------------------------------------------------------
# Build from tracked source in a fresh tree; overlay only the working-tree
# camera installation, its fixtures and this runner. No workspace executable
# or object is touched.
git archive HEAD c | tar -x -C "$TMP"
cp c/qwen36.c "$TMP/c/qwen36.c"
cp c/tests/test_qwen36_cctv_lifecycle.c "$TMP/c/tests/"
cp c/tests/test_qwen36_cctv_typed.c "$TMP/c/tests/"
cp c/tests/test_qwen36_cctv_metal.c "$TMP/c/tests/"
cp c/tests/test_qwen36_cctv_metal_backend_stub.c "$TMP/c/tests/"
cp c/tests/test_qwen36_cctv_metal_backend_stub.h "$TMP/c/tests/"
cp c/tools/verify_c30e_m2_caller_placement.py "$TMP/c/tools/"
cp c/tests/run_c30e_cctv_m2.sh "$TMP/c/tests/"
TYPED_CASES="off admission-fail prefill-batched prefill-single-row reuse \
two-forward validator third-forward topology-unsupported topology-dense \
topology-mixed-dense topology-expert-count topology-routing-width \
excluded-paths verify-close abort-before-layer cancel-between-layers \
partial-failure privacy-ownership"
TYPED_CFLAGS="-O1 -Xclang -fopenmp -I$OMP_INC -Ic -DC30E_CCTV_ENABLED=1 \
-DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_INTEGRATION_TEST \
-Wno-deprecated-declarations -Wno-deprecated-pragma"
record typed-normal-build clang $TYPED_CFLAGS \
    "$TMP/c/tests/test_qwen36_cctv_typed.c" \
    "$TMP/c/c30e_cctv_observer.c" "$TMP/c/c30e_cctv_capture.c" \
    "$TMP/c/c30e_cctv_validator.c" \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/typed_fixtures"
for case_name in $TYPED_CASES; do
    record "typed-$case_name" bounded 60 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        "$TMP/typed_fixtures" "$case_name"
done
record typed-san-build clang $TYPED_CFLAGS \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -g \
    "$TMP/c/tests/test_qwen36_cctv_typed.c" \
    "$TMP/c/c30e_cctv_observer.c" "$TMP/c/c30e_cctv_capture.c" \
    "$TMP/c/c30e_cctv_validator.c" \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/typed_fixtures_san"
for case_name in $TYPED_CASES; do
    record "typed-san-$case_name" bounded 60 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        ASAN_OPTIONS=halt_on_error=1:abort_on_error=1:detect_leaks=0 \
        UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
        "$TMP/typed_fixtures_san" "$case_name"
done

# ---------------------------------------------------------------------------
# 6. Preservation: the accepted lifecycle regressions (temp-tree Makefile).
# ---------------------------------------------------------------------------
LIFE_CASES="off excluded rejected normal cancel stop degraded alloc-fail \
init-fail transient persistent release prefill-cancel prefill-stop \
decode-cancel decode-stop ordinary-terminal"
LIFE_WARN="EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations \
-Wno-deprecated-pragma -Wno-unused-variable"
record lifecycle-normal-build bounded 600 make -C "$TMP/c" \
    tests/test_qwen36_cctv_lifecycle $MAKE_OFF "$LIFE_WARN"
for case_name in $LIFE_CASES; do
    record "lifecycle-$case_name" bounded 60 \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$case_name"
done
record lifecycle-san-build bounded 600 make -C "$TMP/c" -B \
    tests/test_qwen36_cctv_lifecycle $MAKE_OFF \
    "EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations -Wno-deprecated-pragma -Wno-unused-variable -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" \
    "EXTRA_LDFLAGS=-fsanitize=address,undefined"
for case_name in $LIFE_CASES; do
    record "lifecycle-san-$case_name" bounded 60 env \
        ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 \
        UBSAN_OPTIONS=halt_on_error=1 \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$case_name"
done

# ---------------------------------------------------------------------------
# 7. Preservation: the relevant M1 ABI and source-placement controls.
# ---------------------------------------------------------------------------
record m1-abi-plain-c-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -c c/tests/test_c30e_e1_iq2_gpu_trace_abi.c -o "$TMP/abi_c.o"
record m1-abi-plain-c-control sh -c \
    'nm "'"$TMP"'/abi_c.o" | grep -q "U _coli_iq2_gemv_outcome_traced"'
record m1-abi-objcxx-build clang++ -x objective-c++ -std=gnu++17 -fobjc-arc \
    -Wall -Wextra -Werror -Ic \
    -c c/tests/test_c30e_e1_iq2_gpu_trace_abi.c -o "$TMP/abi_objxx.o"
record m1-abi-objcxx-control sh -c \
    'nm "'"$TMP"'/abi_objxx.o" | grep -q "U _coli_iq2_gemv_outcome_traced"'
record m1-placement-verify python3 c/tools/verify_c30e_m1_trace_placement.py \
    c/backend_metal.mm

# ---------------------------------------------------------------------------
# 8. M2 production source-placement verification + negative controls.
# ---------------------------------------------------------------------------
record m2-placement-verify python3 \
    c/tools/verify_c30e_m2_caller_placement.py c/qwen36.c
# The verifier MUST fail on the pre-M2 baseline (the installation is absent).
git show "$M2_ASSIGNMENT_BASELINE:c/qwen36.c" > "$TMP/qwen36_baseline.c"
record_expect_fail m2-placement-baseline-detection python3 \
    c/tools/verify_c30e_m2_caller_placement.py "$TMP/qwen36_baseline.c"

# Negative placement controls on DISPOSABLE copies only. Each mutation
# removes or mispositions one production M2 hook; the verifier must fail
# with the exact expected CHECK id + reason token and no verifier error.
# The committed/working tree is never mutated. A compilation failure, crash
# or arbitrary nonzero exit cannot satisfy this.
MUT_TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_m2_callsite.XXXXXX")
callsite_mutation_control() {
    cmc_check=$1; cmc_token=$2; cmc_pyedit=$3
    cmc_name="m2-callsite-mutation-$cmc_check"
    cmc_dir="$MUT_TMP/$cmc_name"
    mkdir -p "$cmc_dir"
    cp c/qwen36.c "$cmc_dir/qwen36.c"
    echo "mutation $cmc_name: applying to disposable copy"
    if ! python3 -c "$cmc_pyedit" "$cmc_dir/qwen36.c"; then
        echo "mutation $cmc_name: EDIT FAILED"; return 1
    fi
    out=$(python3 c/tools/verify_c30e_m2_caller_placement.py \
        "$cmc_dir/qwen36.c" 2>&1) && rc=0 || rc=$?
    printf '%s\n' "$out"
    if [ "$rc" -eq 0 ]; then
        echo "mutation $cmc_name: NOT DETECTED"; return 1
    fi
    if printf '%s' "$out" | grep -q 'verifier-error'; then
        echo "mutation $cmc_name: verifier error is not detection"; return 1
    fi
    failed=$(printf '%s' "$out" | grep -c '^CHECK .*: FAIL' || true)
    if [ "$failed" -ne 1 ]; then
        echo "mutation $cmc_name: expected exactly one failed check, got $failed"
        return 1
    fi
    if ! printf '%s' "$out" | grep -q "^CHECK $cmc_check: FAIL \[$cmc_token\]"; then
        echo "mutation $cmc_name: wrong check/token failure"
        return 1
    fi
    echo "mutation $cmc_name: detected ($cmc_check [$cmc_token])"
    return 0
}
record mutation-accept-hook callsite_mutation_control accept-hook hook-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    q36_cctv_gpu_accept_hook(output, units);
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-scratch-hook-position callsite_mutation_control scratch-hook hook-mispositioned '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    q36_cctv_gpu_scratch_hook((const float *const *)outputs, count,
                              slice_units);
#endif
    if (!q36_e1_v2_on()) return;"""
new = """#endif
    if (!q36_e1_v2_on()) return;
    q36_cctv_gpu_scratch_hook((const float *const *)outputs, count,
                              slice_units);"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-multi-trace callsite_mutation_control multi-boundary trace-request-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    ColiIq2GpuTrace *cctv_tp = q36_cctv_gpu_trace_request(&cctv_trace);
    int ok = cctv_tp
        ? coli_iq2_multi_outcome_traced(a->q, a->d, a->S, w, y, count, a->I,
                                        O, &observation, cctv_tp)
        : coli_iq2_multi_outcome(a->q, a->d, a->S, w, y, count, a->I, O,
                                 &observation);"""
new = """    ColiIq2GpuTrace *cctv_tp = NULL;
    int ok = coli_iq2_multi_outcome(a->q, a->d, a->S, w, y, count, a->I, O,
                                    &observation);
    (void)cctv_tp;"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-admission callsite_mutation_control admission admission-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    q36_cctv_gpu_profile_admit();
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-request-finish callsite_mutation_control request-finish scope-capture-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """        q36_cctv_gpu_request_finish();
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-accelerated-exclusion callsite_mutation_control eligibility accelerated-exclusion-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    if (q36_cctv_metal_iq2_requested() && !g_q36_cctv_gpu_admitted) return 0;
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-gate callsite_mutation_control gate gate-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "#define Q36_CCTV_METAL_CAMERA 1\n"
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
rm -rf "$MUT_TMP"

# ---------------------------------------------------------------------------
# 9. Protected-path verification against the M2 assignment baseline.
# ---------------------------------------------------------------------------
record protected-paths-check sh tests/check_c30e_protected_paths_m2.sh \
    "$M2_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 10. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'm2_assignment_baseline=%s\n' "$M2_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    shasum -a 256 \
        c/qwen36.c \
        c/tests/test_qwen36_cctv_metal.c \
        c/tests/test_qwen36_cctv_metal_backend_stub.c \
        c/tests/test_qwen36_cctv_metal_backend_stub.h \
        c/tools/verify_c30e_m2_caller_placement.py \
        c/tests/run_c30e_cctv_m2.sh \
        tests/check_c30e_protected_paths_m2.sh \
        c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        c/backend_metal.mm c/backend_metal.h \
        c/c30e_e1_iq2_gpu_trace.h c/c30e_e1_iq2_result.h \
        c/Makefile \
        tests/test_c30e_cctv_capture_fixtures.c \
        c/tests/test_qwen36_cctv_typed.c \
        c/tests/test_qwen36_cctv_lifecycle.c \
        c/tests/test_c30e_e1_iq2_gpu_trace_abi.c \
        c/tools/verify_c30e_m1_trace_placement.py \
        docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md
    shasum -a 256 "$TMP/m2_fixtures" "$TMP/m2_fixtures_san" \
        "$TMP/qwen36_off.o" "$TMP/qwen36_profile_only.o" \
        "$TMP/adapter_fixtures" "$TMP/adapter_fixtures_san" \
        "$TMP/typed_fixtures" "$TMP/typed_fixtures_san" \
        "$TMP/abi_c.o" "$TMP/abi_objxx.o"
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

rm -f "$TMP/m2_fixtures" "$TMP/m2_fixtures_san" "$TMP/qwen36_off.o" \
    "$TMP/qwen36_profile_only.o" "$TMP/adapter_fixtures" \
    "$TMP/adapter_fixtures_san" "$TMP/typed_fixtures" \
    "$TMP/typed_fixtures_san" "$TMP/abi_c.o" "$TMP/abi_objxx.o" \
    "$TMP/qwen36_baseline.c" "$TMP/c/qwen36.c"
rm -rf "$TMP"

grep -q ": OK$" "$EVIDENCE/manifest-verification.txt" && \
    ! grep -q ": FAILED" "$EVIDENCE/manifest-verification.txt" || {
    echo "manifest verification failed" >&2; exit 1; }
printf 'All E2.3c1-M2 bounded controls passed. Evidence: %s\n' "$EVIDENCE"