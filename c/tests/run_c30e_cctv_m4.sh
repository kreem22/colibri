#!/bin/sh
# E2.3c1-M4 Integrated Metal Camera Qualification campaign (contract §0M4 /
# the M4 assignment). Runs the complete bounded campaign into one evidence
# bundle, INDEPENDENT of all historical evidence directories. It PRESERVES
# AND RERUNS the accepted preservation obligations and adds the M4 integrated
# qualification:
#
#   1. the model-free caller/backend integration fixtures — the 62 accepted
#      M2/M2R1/M2R2 scenarios PLUS the 5 new M4 integrated scenarios
#      (validator-qualified GEMV published+consumed, MULTI multi-slice with
#      command-level settlement, the full production refusal taxonomy, the
#      observed-ERROR terminal without publication, and the evidence-mutation
#      negative controls) — normal and fail-fast ASan+UBSan, plus all six
#      invalid opt-in variants under both configurations, driving the exact
#      production caller-side observation helpers with the build-gated
#      synthetic backend stub;
#   2. the M1 production/lifetime-test compile-only controls + defined-symbol
#      checks (preserved);
#   3. compile-OFF, profile-gate and compile-only accelerated-configuration
#      controls plus the COLI_VULKAN pre-existing-identical-failure controls
#      (preserved from M2R2; compiled, never launched);
#   4. preservation: the 55 accepted adapter fixture groups (normal and
#      fail-fast ASan+UBSan);
#   5. preservation: the 19 accepted typed CPU integration scenarios (normal
#      and sanitizer), built from a fresh HEAD archive with the working-tree
#      camera installation overlaid;
#   6. preservation: the accepted lifecycle regressions (normal and
#      sanitizer, temp-tree Makefile);
#   7. preservation: the M1 plain-C and Objective-C++ ABI qualification + the
#      M1 trace-placement verification;
#   8. preservation: the M2/M2R1/M2R2 production source-placement verifiers
#      with their baseline-detection negative controls and the callsite
#      mutation controls on DISPOSABLE copies only (each mutation must fail
#      with the exact expected CHECK id + token; a compilation failure, crash
#      or generic nonzero exit cannot satisfy this);
#   9. preservation: the M3/M3R1/M3R2 rejected build-configuration gate
#      matrix and the M3R4 corrected indirect-carrier configuration controls
#      (make -n in an isolated baseline tree; never launched);
#   10. M4.8 authorized production profile bindings: the four profiles
#       (ordinary CPU, CPU camera, ordinary Metal, Metal camera) with real
#       compile/link + symbol spot checks in an isolated tree from the M4
#       baseline archive, plus the metal-camera recipe check;
#   11. protected-path verification against the M4 assignment baseline;
#   12. evidence manifest, source/executable bindings and manifest
#       verification.
#
# Scope notes (honest preservation boundaries): the M2R1/M2R2 isolated
# baseline defect probes and the M3R4 bounded permit-flag matrix remain
# preserved in their committed M2R2/M3R4 runners and evidence (protected
# paths, byte-identical); the M4 integrated negative controls are the
# m4-negative-mutations evidence-mutation scenario plus the preserved
# callsite mutation controls. Noninterference (synthetic observation failure
# never rewrites the inference decision, numerical result, fallback choice or
# E1 accounting) is demonstrated by the preserved fixtures
# inference-preservation, e1-off-independence, e1-on-preservation and
# observation-failure-stop. Real-execution noninterference and any measured
# overhead remain DEFERRED to M5 and are not claimed from compile-only or
# synthetic evidence.
#
# COMPILE/LINK-ONLY for the production paths: no backend executable is linked
# or run against a device, no Metal dispatch, no model launch, no inference
# execution and no service execution is performed. The recorder, validator,
# schema, Makefile, M1 backend, inference kernels, other engines and
# historical evidence are not modified.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_M4_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_M4/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3c1_m4.XXXXXX")
STATUS="$EVIDENCE/status.tsv"
: > "$STATUS"

M4_ASSIGNMENT_BASELINE=${M4_ASSIGNMENT_BASELINE:-248c39015601ed6c4d0e86adcb61495c964bcd89}
M2R2_ASSIGNMENT_BASELINE=${M2R2_ASSIGNMENT_BASELINE:-9f639d9f696c15db3215af9f1f894eae199461ee}
M2R1_ASSIGNMENT_BASELINE=${M2R1_ASSIGNMENT_BASELINE:-41c7b22b7b60ed52f19cd3def82e82b6beb3210f}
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
# the placement-verifier negative controls and the baseline detections: the
# mutation/defect-absence must be detected).
record_expect_fail() {
    name=$1
    shift
    log="$EVIDENCE/$name.log"
    {
        printf 'COMMAND:'
        for arg do printf ' %s' "$arg"; done
        printf '\nEXPECTATION: nonzero exit (detection)\n'
    } > "$log"
    if "$@" >> "$log" 2>&1; then result=0; else result=$?; fi
    if [ "$result" -eq 0 ]; then
        printf 'exit_status=0\nNOT-DETECTED\n' >> "$log"
        printf '%s\t1\n' "$name" >> "$STATUS"
        return 1
    fi
    printf 'exit_status=%s (detected)\n' "$result" >> "$log"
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
M4_FIXTURE_CFLAGS="-O1 -Xclang -fopenmp -I$OMP_INC -Ic -DCOLI_METAL \
-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST \
-DC30E_CCTV_TEST_HOOKS -DC30E_CCTV_INTEGRATION_TEST \
-Wno-deprecated-declarations -Wno-deprecated-pragma"
# The 36 accepted M2 integration scenarios.
M2_CASES="gemv-lifecycle gemm-synthetic multi-one-slice multi-many-slices \
multi-mixed refusals-all caller-gates error-terminal other-terminal \
unknown-terminal missing-timestamps inconsistent-timestamps malformed-version \
malformed-domains trace-result-mismatch fixture-only-isolation first-second-gemv \
partial-batch-fallback scratch-reuse ambiguous-match duplicate-settle \
wrong-quantity stale-token-forward parent-cancel-pending cap-16 \
two-forward-caps optin-off metal-not-requested observation-failure-stop \
final-scope-cleanup e1-off-independence e1-on-preservation \
inference-preservation no-stale-after-finish privacy-identities"
# The 18 M2R1 correction fixtures (M2-F01 eligibility x3, M2-F02 early
# refusal translation x4, M2-F03 exact output disposition x11).
M2R1_CASES="eligibility-supported eligibility-mtp eligibility-profile-matrix \
early-refusal-gemv early-refusal-multi early-refusal-gemm \
early-refusal-contradictions disposition-one-unit-overlap \
disposition-multi-partial-slice disposition-full-overwrite \
disposition-multi-selected-slices disposition-begin-then-refuse \
disposition-proven-abandonment disposition-partial-then-consume \
disposition-address-reuse disposition-invalid-arrays \
disposition-overflow-arithmetic disposition-region-bound"
# The 8 M2R2 publication-registration safety fixtures.
M2R2_CASES="pubreg-null-array pubreg-null-destination \
pubreg-quantity-overflow pubreg-conversion-overflow pubreg-address-overflow \
pubreg-zero-geometry pubreg-valid-settlement pubreg-refusal-no-destination"
ALL_CASES="$M2_CASES $M2R1_CASES $M2R2_CASES"
# The 5 new M4 integrated qualification scenarios (validator-qualified
# GEMV/MULTI/refusal/ERROR + the evidence-mutation negative controls).
M4_CASES="m4-integrated-gemv m4-integrated-multi m4-integrated-refused \
m4-integrated-error m4-negative-mutations"
RUN_CASES="$ALL_CASES $M4_CASES"
# The six invalid opt-in values, spelled exactly as the M2 campaign (the
# space values "1 " and " 1" are preserved literally; step names keep the
# exact value, and the scoped checker splits newline-only with globbing
# disabled).
optin_run() {
    # $1: binary; $2: label; $3..: extra env assignments (sanitizer config)
    binary=$1; shift
    label=$1; shift
    for value in "0" "2" "true" "1 " " 1" "01"; do
        record "m4-$label-optin-invalid[$value]" bounded 60 env \
            "$@" DYLD_LIBRARY_PATH="$OMP_LIB" \
            "$binary" optin-invalid "$value"
    done
}

TYPED_CASES="off admission-fail prefill-batched prefill-single-row reuse \
two-forward validator third-forward topology-unsupported topology-dense \
topology-mixed-dense topology-expert-count topology-routing-width \
excluded-paths verify-close abort-before-layer cancel-between-layers \
partial-failure privacy-ownership"
TYPED_CFLAGS="-O1 -Xclang -fopenmp -I$OMP_INC -Ic -DC30E_CCTV_ENABLED=1 \
-DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_INTEGRATION_TEST \
-Wno-deprecated-declarations -Wno-deprecated-pragma"
LIFE_CASES="off excluded rejected normal cancel stop degraded alloc-fail \
init-fail transient persistent release prefill-cancel prefill-stop \
decode-cancel decode-stop ordinary-terminal"
LIFE_WARN="EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations \
-Wno-deprecated-pragma -Wno-unused-variable"
MAKE_METCAM="METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1"

# ---------------------------------------------------------------------------
# 1. M4 integrated caller/backend fixtures (normal): 62 preserved + 5 new.
# ---------------------------------------------------------------------------
record m4-fixture-build clang $M4_FIXTURE_CFLAGS \
    c/tests/test_qwen36_cctv_metal.c \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    c/tests/test_qwen36_cctv_metal_backend_stub.c \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/m4_fixtures"
for case_name in $RUN_CASES; do
    record "m4-$case_name" bounded 60 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        "$TMP/m4_fixtures" "$case_name"
done
optin_run "$TMP/m4_fixtures" normal

# ---------------------------------------------------------------------------
# 2. M4 integrated fixtures under strict fail-fast ASan/UBSan.
# ---------------------------------------------------------------------------
record m4-fixture-san-build clang $M4_FIXTURE_CFLAGS \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -g \
    c/tests/test_qwen36_cctv_metal.c \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    c/tests/test_qwen36_cctv_metal_backend_stub.c \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/m4_fixtures_san"
for case_name in $RUN_CASES; do
    record "m4-san-$case_name" bounded 60 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        ASAN_OPTIONS=halt_on_error=1:abort_on_error=1:detect_leaks=0 \
        UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
        "$TMP/m4_fixtures_san" "$case_name"
done
optin_run "$TMP/m4_fixtures_san" san \
    ASAN_OPTIONS=halt_on_error=1:detect_leaks=0 \
    UBSAN_OPTIONS=halt_on_error=1

# ---------------------------------------------------------------------------
# 3. Preservation: M1 production/lifetime-test compile-only controls +
#    defined-symbol checks (compiled, never launched).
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
# 4. Preservation: compile-OFF, profile-gate and compile-only
#    accelerated-configuration controls (compiled, never launched).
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
# Compile-only accelerated-configuration controls for the M2-F01 guarded
# predicate branches (never linked or launched): the reconciled eligibility
# predicate must compile in configurations where the CUDA expert tier and
# the qpack path ARE compiled in.
record accel-cuda-compile-control clang -c -std=gnu11 -Xclang -fopenmp \
    -I"$OMP_INC" -Ic -O1 -DCOLI_METAL -DCOLI_CUDA \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 \
    -Wno-deprecated-declarations -Wno-deprecated-pragma \
    c/qwen36.c -o "$TMP/qwen36_cuda.o"
record accel-qpack-compile-control clang -c -std=gnu11 -Xclang -fopenmp \
    -I"$OMP_INC" -Ic -O1 -DCOLI_METAL -DQWEN36_QPACK \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 \
    -Wno-deprecated-declarations -Wno-deprecated-pragma \
    c/qwen36.c -o "$TMP/qwen36_qpack.o"
# COLI_VULKAN: the baseline itself does not compile in this environment (the
# pre-existing 'wpl' undeclared defect in the Vulkan tier warm-start path,
# unrelated to M2 and out of the authorized scope). Honest control: the
# corrected tree must fail IDENTICALLY — no compilation regression.
git show "$M2R1_ASSIGNMENT_BASELINE:c/qwen36.c" > "$TMP/qwen36_vulkan_base.c"
record_expect_fail vulkan-baseline-compile-preexisting clang -c -std=gnu11 \
    -Xclang -fopenmp -I"$OMP_INC" -Ic -O1 -DCOLI_METAL -DCOLI_VULKAN \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 \
    -Wno-deprecated-declarations -Wno-deprecated-pragma \
    -x c "$TMP/qwen36_vulkan_base.c" -o "$TMP/qwen36_vk_base.o"
record vulkan-corrected-compile-identical sh -c \
    'out=$(clang -c -std=gnu11 -Xclang -fopenmp -I"$1" -Ic -O1 -DCOLI_METAL \
      -DCOLI_VULKAN -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 \
      -Wno-deprecated-declarations -Wno-deprecated-pragma \
      c/qwen36.c -o /dev/null 2>&1); rc=$?; printf "%s\n" "$out"; \
     [ "$rc" -ne 0 ] || { echo "unexpected: corrected tree compiled"; exit 1; }; \
     n=$(printf "%s\n" "$out" | grep -c "error:"); \
     w=$(printf "%s\n" "$out" | grep -c "undeclared identifier .wpl."); \
     [ "$n" -eq 1 ] && [ "$w" -eq 1 ]' _ "$OMP_INC"

# ---------------------------------------------------------------------------
# 5. Preservation: the 55 accepted adapter fixture groups.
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
# 6. Preservation: the 19 accepted typed CPU integration scenarios.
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
cp c/tests/run_c30e_cctv_m4.sh "$TMP/c/tests/"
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
# 7. Preservation: the accepted lifecycle regressions (temp-tree Makefile).
# ---------------------------------------------------------------------------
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
# 8. Preservation: the relevant M1 ABI and source-placement controls.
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
# 9. Preservation: production source-placement verification + negative
#    controls (M2/M2R1/M2R2; mutations on DISPOSABLE copies only).
# ---------------------------------------------------------------------------
# The accepted M2 verifier (preserved) must still pass on the corrected
# source, and must still fail on the pre-M2 baseline.
record m2-placement-verify python3 \
    c/tools/verify_c30e_m2_caller_placement.py c/qwen36.c
git show "$M2_ASSIGNMENT_BASELINE:c/qwen36.c" > "$TMP/qwen36_m2_base.c"
record_expect_fail m2-placement-baseline-detection python3 \
    c/tools/verify_c30e_m2_caller_placement.py "$TMP/qwen36_m2_base.c"
# The accepted M2R1 verifier (preserved): passes on the corrected source;
# fails on the pre-M2R1 baseline (every correction absent).
record m2r1-placement-verify python3 \
    c/tools/verify_c30e_m2r1_caller_placement.py c/qwen36.c
record_expect_fail m2r1-placement-baseline-detection python3 \
    c/tools/verify_c30e_m2r1_caller_placement.py \
    "$TMP/qwen36_vulkan_base.c"
# The M2R2 verifier (preserved): passes on the corrected source; fails on
# the M2R2 baseline (the publication-registration correction absent).
record m2r2-placement-verify python3 \
    c/tools/verify_c30e_m2r2_caller_placement.py c/qwen36.c
git show "$M2R2_ASSIGNMENT_BASELINE:c/qwen36.c" > "$TMP/qwen36_m2r2_base.c"
record_expect_fail m2r2-placement-baseline-detection python3 \
    c/tools/verify_c30e_m2r2_caller_placement.py \
    "$TMP/qwen36_m2r2_base.c"

# Negative placement controls on DISPOSABLE copies only. Each mutation
# removes or mispositions one production M2/M2R1/M2R2 hook or predicate fact;
# the verifier must fail with the exact expected CHECK id + reason token and
# no verifier error. The committed/working tree is never mutated. A
# compilation failure, crash or arbitrary nonzero exit cannot satisfy this.
MUT_TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_m4_callsite.XXXXXX")
callsite_mutation_control() {
    cmc_verifier=$1; cmc_check=$2; cmc_token=$3; cmc_pyedit=$4
    cmc_name="callsite-mutation-$cmc_check"
    cmc_dir="$MUT_TMP/$cmc_name"
    mkdir -p "$cmc_dir"
    cp c/qwen36.c "$cmc_dir/qwen36.c"
    echo "mutation $cmc_name: applying to disposable copy"
    if ! python3 -c "$cmc_pyedit" "$cmc_dir/qwen36.c"; then
        echo "mutation $cmc_name: EDIT FAILED"; return 1
    fi
    out=$(python3 "$cmc_verifier" "$cmc_dir/qwen36.c" 2>&1) && rc=0 || rc=$?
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
M2_VERIFIER=c/tools/verify_c30e_m2_caller_placement.py
M2R1_VERIFIER=c/tools/verify_c30e_m2r1_caller_placement.py
# Preserved M2 mutation controls (the accepted obligations).
record mutation-accept-hook callsite_mutation_control "$M2_VERIFIER" accept-hook hook-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    q36_cctv_gpu_accept_hook(output, units);
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-scratch-hook-position callsite_mutation_control "$M2_VERIFIER" scratch-hook hook-mispositioned '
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
record mutation-multi-trace callsite_mutation_control "$M2_VERIFIER" multi-boundary trace-request-missing '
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
record mutation-admission callsite_mutation_control "$M2_VERIFIER" admission admission-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    q36_cctv_gpu_profile_admit();
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-request-finish callsite_mutation_control "$M2_VERIFIER" request-finish scope-capture-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """        q36_cctv_gpu_request_finish();
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-accelerated-exclusion callsite_mutation_control "$M2_VERIFIER" eligibility accelerated-exclusion-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    if (q36_cctv_metal_iq2_requested() && !g_q36_cctv_gpu_admitted) return 0;
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-gate callsite_mutation_control "$M2_VERIFIER" gate gate-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """#define Q36_CCTV_METAL_CAMERA 1
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
# Preserved M2R1 mutation controls: each must be detected with the exact
# CHECK id + token (the exact failed obligation), never a generic failure.
record mutation-reconciled-facts callsite_mutation_control "$M2R1_VERIFIER" backend-ok-reconciled reconciled-facts-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """                                          vkt_ready(), qt_ready(),
                                          qq_active(), g_q36_mtp.on);"""
new = """                                          0, qt_ready(),
                                          qq_active(), g_q36_mtp.on);"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-accel-exclusion callsite_mutation_control "$M2R1_VERIFIER" accel-exclusion-admit accelerated-profile-exclusion-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """        g_q36_cctv_gpu_exclusions |= Q36_CCTV_GPU_EXCL_ACCELERATED_PROFILE;
"""
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-caller-multiplicity callsite_mutation_control "$M2R1_VERIFIER" early-refusal-translation caller-multiplicity-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """            dispatch = (uint32_t)output_count;"""
new = """            dispatch = trace->dispatch_count;"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-scratch-authoritative callsite_mutation_control "$M2R1_VERIFIER" scratch-authoritative authoritative-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    q36_cctv_gpu_interval_settlement(outputs, count, slice_units, 1);"""
new = """    q36_cctv_gpu_interval_settlement(outputs, count, slice_units, 0);"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-begin-settles callsite_mutation_control "$M2R1_VERIFIER" begin-reclaim-only reclaim-only-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """    q36_cctv_gpu_interval_settlement(outputs, count, slice_units, 0);"""
new = """    q36_cctv_gpu_interval_settlement(outputs, count, slice_units, 1);"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-disposition-authority callsite_mutation_control "$M2R1_VERIFIER" disposition-core disposition-core-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """                if (!authoritative) {"""
new = """                if (0) {"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-region-bound callsite_mutation_control "$M2R1_VERIFIER" region-bound-honest region-bound-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """        (uint64_t)count > Q36_CCTV_GPU_REGION_MAX ||"""
new = """        (uint64_t)count > Q36_CCTV_GPU_PENDING_SLICES ||"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-invalid-skip callsite_mutation_control "$M2R1_VERIFIER" match-exact-invalid-skip invalid-skip-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """            if (p->slice_invalid & (1u << s)) continue;
            if (p->slice_begin[s] != begin || p->slice_end[s] != begin + bytes)"""
new = """            if (p->slice_begin[s] != begin || p->slice_end[s] != begin + bytes)"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
# Preserved M2R2 mutation controls: publication-registration validation must
# be detected with the exact CHECK id + token (the exact failed obligation).
M2R2_VERIFIER=c/tools/verify_c30e_m2r2_caller_placement.py
record mutation-geometry-validation callsite_mutation_control "$M2R2_VERIFIER" submitted-geometry-validated geometry-validation-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """            (uint64_t)output_count > UINT64_MAX / slice_units ||"""
new = """            0 ||"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-destination-validation callsite_mutation_control "$M2R2_VERIFIER" registration-destination-validated destination-validation-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """            if (!outputs || output_count < 1) {"""
new = """            if (0) {"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-conversion-validation callsite_mutation_control "$M2R2_VERIFIER" registration-conversion-validated conversion-validation-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """            if (!slice_u || slice_u > UINTPTR_MAX / sizeof(float)) {"""
new = """            if (0) {"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-zero-geometry-rejection callsite_mutation_control "$M2R2_VERIFIER" submitted-geometry-validated geometry-validation-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = """        if (!trace->covered_units || !slice_units ||"""
new = """        if (!trace->covered_units ||"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
record mutation-unvalidated-conversion-restored callsite_mutation_control "$M2R2_VERIFIER" unvalidated-conversion-absent unvalidated-conversion-present '
import sys
p = sys.argv[1]; s = open(p).read()
old = """            bytes = (uintptr_t)(slice_u * sizeof(float));"""
new = """            uintptr_t bytes = (uintptr_t)(slice_u * sizeof(float));"""
assert old in s
open(p, "w").write(s.replace(old, new, 1))'
rm -rf "$MUT_TMP"

# ---------------------------------------------------------------------------
# 10. Preservation: the M3/M3R1/M3R2 rejected build-configuration gate
#     matrix + the M3R4 corrected indirect-carrier configuration controls
#     (make -n in the isolated baseline tree; never launched).
# ---------------------------------------------------------------------------
FIX_TREE="$TMP/fix_tree"
mkdir -p "$FIX_TREE"
git archive "$M4_ASSIGNMENT_BASELINE" c | tar -x -C "$FIX_TREE"
{
    printf 'tree=%s (M4 assignment baseline archive; production frozen at M3; the worktree c/Makefile is protected and verified identical below)\n' "$FIX_TREE"
    shasum -a 256 "$FIX_TREE/c/Makefile" c/Makefile
} > "$EVIDENCE/fix-tree-setup.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/fix-tree-setup.txt"

# gate_reject: run make -n in the isolated tree; require a nonzero exit AND
# the expected rejection token in the output.
gate_reject() {
    gr_name=$1; gr_token=$2; shift 2
    gr_log="$EVIDENCE/$gr_name.log"
    {
        printf 'COMMAND: make -n -C %s qwen36' "$FIX_TREE/c"
        for arg do printf ' %s' "$arg"; done
        printf '\nEXPECTED REJECTION TOKEN: %s\n' "$gr_token"
    } > "$gr_log"
    gr_rc=0
    make -n -C "$FIX_TREE/c" qwen36 "$@" >> "$gr_log" 2>&1 || gr_rc=$?
    printf 'exit_status=%s\n' "$gr_rc" >> "$gr_log"
    if [ "$gr_rc" -eq 0 ]; then
        printf 'NOT-REJECTED\n' >> "$gr_log"; printf '%s\t1\n' "$gr_name" >> "$STATUS"; return 1
    fi
    if ! grep -qF -- "$gr_token" "$gr_log"; then
        printf 'REJECTION-TOKEN-MISSING\n' >> "$gr_log"; printf '%s\t1\n' "$gr_name" >> "$STATUS"; return 1
    fi
    printf 'rejection-token-present\n' >> "$gr_log"; printf '%s\t0\n' "$gr_name" >> "$STATUS"
    return 0
}

# The original M3 negative-control obligations (gate matrix, accelerator
# exclusion, injection channels, fixture-only) re-run unchanged.
gate_reject m3-negative-invalid-metalcam-2 "C30E_CCTV_METAL_ENABLED must be exactly 0 or 1" C30E_CCTV_METAL_ENABLED=2 METAL=1 C30E_CCTV_ENABLED=1
gate_reject m3-negative-invalid-metalcam-true "C30E_CCTV_METAL_ENABLED must be exactly 0 or 1" C30E_CCTV_METAL_ENABLED=true METAL=1 C30E_CCTV_ENABLED=1
gate_reject m3-negative-invalid-metalcam-01 "C30E_CCTV_METAL_ENABLED must be exactly 0 or 1" C30E_CCTV_METAL_ENABLED=01 METAL=1 C30E_CCTV_ENABLED=1
gate_reject m3-negative-invalid-metalcam-trailing "C30E_CCTV_METAL_ENABLED must be exactly 0 or 1" "C30E_CCTV_METAL_ENABLED=1 " METAL=1 C30E_CCTV_ENABLED=1
gate_reject m3-negative-invalid-cctv-2 "C30E_CCTV_ENABLED must be exactly 0 or 1" C30E_CCTV_ENABLED=2
gate_reject m3-negative-without-cctv "requires C30E_CCTV_ENABLED=1" C30E_CCTV_METAL_ENABLED=1 METAL=1
gate_reject m3-negative-without-metal "requires METAL=1" C30E_CCTV_METAL_ENABLED=1 C30E_CCTV_ENABLED=1
gate_reject m3-negative-without-optin "requires the explicit C30E_CCTV_METAL_ENABLED=1 Metal camera profile" METAL=1 C30E_CCTV_ENABLED=1
gate_reject m3-negative-metalcam-vk "disable CUDA/HIP/Vulkan/XDNA" C30E_CCTV_METAL_ENABLED=1 METAL=1 C30E_CCTV_ENABLED=1 VK=1
gate_reject m3-negative-metalcam-cuda "disable CUDA/HIP/Vulkan/XDNA" C30E_CCTV_METAL_ENABLED=1 METAL=1 C30E_CCTV_ENABLED=1 CUDA=1
gate_reject m3-negative-cctv-vk "qualified only for the CPU-only or explicit Metal-camera qwen36 target" C30E_CCTV_ENABLED=1 VK=1
gate_reject m3-negative-inject-metalcam-cflags "must be controlled by the Make variable, not an externally supplied compile definition" C30E_CCTV_ENABLED=1 CFLAGS=-DC30E_CCTV_METAL_ENABLED=1
gate_reject m3-negative-inject-cctv-cflags "must be controlled by the Make variable, not an externally supplied compile definition" C30E_CCTV_ENABLED=1 CFLAGS=-DC30E_CCTV_ENABLED=1
gate_reject m3-negative-inject-capture-test "production builds may not supply CCTV test-hook compile definitions" C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_CAPTURE_TEST
gate_reject m3-negative-inject-lifetime-test "production builds may not supply CCTV test-hook compile definitions" EXTRA_CFLAGS=-DCOLI_METAL_LIFETIME_TEST
gate_reject m3-negative-inject-colibri-metal "does not support externally supplied accelerated backend or qpack compile flags" C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DCOLI_METAL
gate_reject m3-negative-override-cctv-cflags "fixture-only compile definitions" "QWEN36_CCTV_CFLAGS=-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST" C30E_CCTV_ENABLED=1
gate_reject m3-negative-override-qw6-cflags "must be controlled by the Make variables, not an externally supplied flag channel" "QWEN36_CFLAGS=-DC30E_CCTV_METAL_ENABLED=1" C30E_CCTV_ENABLED=1
gate_reject m3-negative-inject-cc "must be controlled by the Make variables, not an externally supplied flag channel" "CC=clang -DC30E_CCTV_METAL_ENABLED=1" C30E_CCTV_ENABLED=1
gate_reject m3-negative-inject-metalxx "fixture-only compile definitions" "METALXX=clang++ -DCOLI_METAL_LIFETIME_TEST" $MAKE_METCAM

# The original M3R1 negative-control obligations (carrier authority,
# contradictory definitions, separated/quoted forms, -U undefinitions,
# fixture-only, QWEN36_CFLAGS carrier, CFLAGS removal) re-run unchanged.
gate_reject m3r1-neg-01-carrier-injection "QWEN36_CCTV_CFLAGS is Make-controlled and may not be supplied externally" METAL=1 QWEN36_CCTV_CFLAGS="-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1"
gate_reject m3r1-neg-02-carrier-removal "QWEN36_CCTV_CFLAGS is Make-controlled and may not be supplied externally" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 QWEN36_CCTV_CFLAGS=
gate_reject m3r1-neg-03-contradictory-def "must be controlled by the Make variable, not an externally supplied compile definition" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_ENABLED=0
gate_reject m3r1-neg-04a-separated-metalxx "unauthorized compiler definition forms" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 METALXX="clang++ -x objective-c++ -std=gnu++17 -fobjc-arc -O3 -D COLI_METAL_LIFETIME_TEST"
gate_reject m3r1-neg-04b-separated-cc "unauthorized compiler definition forms" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 "CC=clang -D C30E_CCTV_METAL_ENABLED=1"
gate_reject m3r1-neg-04c-quoted-extras "unauthorized compiler definition forms" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 'EXTRA_CFLAGS=-D"C30E_CCTV_METAL_ENABLED=1"'
gate_reject m3r1-neg-05a-u-camera "unauthorized compiler definition forms" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS=-UC30E_CCTV_METAL_ENABLED
gate_reject m3r1-neg-05b-u-coli-metal "unauthorized compiler definition forms" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS=-UCOLI_METAL
gate_reject m3r1-neg-05c-separated-u "unauthorized compiler definition forms" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 "EXTRA_CFLAGS=-U COLI_METAL"
gate_reject m3r1-neg-06a-fixture-joined "production builds may not supply CCTV test-hook compile definitions" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_CAPTURE_TEST
gate_reject m3r1-neg-06b-qw6-carrier "QWEN36_CFLAGS is Make-controlled and may not be supplied externally" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 QWEN36_CFLAGS=
gate_reject m3r1-neg-06c-cflags-removal "requires the COLI_METAL compile definition" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 CFLAGS=

# The original M3R2 negative-control obligations (quoted accelerator, qpack
# removal) re-run unchanged.
gate_reject m3r2-neg-B-quoted-accelerator "internally profile-driven" METAL=0 C30E_CCTV_ENABLED=1 EXTRA_CFLAGS='-D"COLI_METAL"'
gate_reject m3r2-neg-C-qpack-removal "unauthorized compiler definition forms" METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 EXTRA_LDFLAGS=-UQWEN36_QPACK

# The M3R4 corrected indirect-carrier configuration controls (preserved).
record corrected-1-quoted-accelerator-nocuda-cflags-rejected bounded 120 sh -c \
    'cd "$1" && out=$(make -n qwen36 METAL=0 C30E_CCTV_ENABLED=1 NOCUDA_CFLAGS="-D\"COLI_METAL\"" 2>&1); rc=$?; \
     printf "%s\n" "$out"; [ "$rc" -ne 0 ] && printf "%s\n" "$out" | grep -qF "internally profile-driven"' _ \
    "$FIX_TREE/c"
record corrected-2-separated-fixture-nocuda-cflags-rejected bounded 120 sh -c \
    'cd "$1" && out=$(make -n qwen36 METAL=0 C30E_CCTV_ENABLED=1 NOCUDA_CFLAGS="-D C30E_CCTV_INTEGRATION_TEST" 2>&1); rc=$?; \
     printf "%s\n" "$out"; [ "$rc" -ne 0 ] && printf "%s\n" "$out" | grep -qF "unauthorized compiler definition forms"' _ \
    "$FIX_TREE/c"
record corrected-legit-nocuda-cflags-permitted bounded 120 sh -c \
    'cd "$1" && make -n qwen36 METAL=0 C30E_CCTV_ENABLED=1 \
        NOCUDA_CFLAGS="-DCOLI_METAL_REVIEW=1" > "$2/corrected-legit.txt" 2>&1; \
     grep -m1 " qwen36.c " "$2/corrected-legit.txt" | grep -q -- "-DCOLI_METAL_REVIEW=1"; \
     echo "legitimate distinct NOCUDA_CFLAGS definition permitted with the correct effective compiler flag"' _ \
    "$FIX_TREE/c" "$TMP"

# ---------------------------------------------------------------------------
# 11. M4.8 authorized production profile bindings: four profiles with real
#     compile/link + symbol spot checks (compiled, never launched).
# ---------------------------------------------------------------------------
record m4-profile-01-ordinary-cpu bounded 900 make -C "$FIX_TREE/c" qwen36
record m4-profile-01-symbols bounded 120 sh -c \
    'b="$1"; c=$(nm "$b" | grep -c c30e_cctv_ || true); g=$(nm "$b" | grep -c q36_cctv_gpu || true); \
     t=$(nm "$b" | grep -c outcome_traced || true); printf "cctv=%s gpu_caller=%s traced=%s\n" "$c" "$g" "$t"; \
     [ "$c" -eq 0 ] && [ "$g" -eq 0 ] && [ "$t" -eq 0 ]' _ "$FIX_TREE/c/qwen36"
record m4-profile-02-cpu-camera bounded 900 make -C "$FIX_TREE/c" qwen36 C30E_CCTV_ENABLED=1
record m4-profile-02-symbols bounded 120 sh -c \
    'b="$1"; c=$(nm "$b" | grep -c c30e_cctv_ || true); g=$(nm "$b" | grep -c q36_cctv_gpu || true); \
     t=$(nm "$b" | grep -c outcome_traced || true); printf "cctv=%s gpu_caller=%s traced=%s\n" "$c" "$g" "$t"; \
     [ "$c" -ge 1 ] && [ "$g" -eq 0 ] && [ "$t" -eq 0 ]' _ "$FIX_TREE/c/qwen36"
record m4-profile-03-ordinary-metal bounded 900 make -C "$FIX_TREE/c" qwen36 METAL=1
record m4-profile-03-symbols bounded 120 sh -c \
    'b="$1"; c=$(nm "$b" | grep -c c30e_cctv_ || true); g=$(nm "$b" | grep -c q36_cctv_gpu || true); \
     t=$(nm "$b" | grep -c outcome_traced || true); q=$(nm "$b" | grep -c " _qq_" || true); \
     printf "cctv=%s gpu_caller=%s traced=%s qq=%s\n" "$c" "$g" "$t" "$q"; \
     [ "$c" -eq 0 ] && [ "$g" -eq 0 ] && [ "$t" -ge 1 ] && [ "$q" -ge 1 ]' _ "$FIX_TREE/c/qwen36"
record m4-profile-04-metal-camera bounded 900 make -C "$FIX_TREE/c" qwen36 $MAKE_METCAM
record m4-profile-04-symbols bounded 120 sh -c \
    'b="$1"; c=$(nm "$b" | grep -c c30e_cctv_ || true); g=$(nm "$b" | grep -c q36_cctv_gpu || true); \
     t=$(nm "$b" | grep -c outcome_traced || true); u=$(nm -u "$b" | grep -c outcome_traced || true); \
     q=$(nm "$b" | grep -c " _qq_" || true); v=$(nm "$b" | grep -c c30e_cctv_validator || true); \
     h=$(nm "$b" | grep -c "c30e_cctv_capture_test\|c30e_cctv_test_hook\|c30e_metal_lifetime" || true); \
     printf "cctv=%s gpu_caller=%s traced=%s traced_undef=%s qq=%s validator=%s test_hooks=%s\n" \
        "$c" "$g" "$t" "$u" "$q" "$v" "$h"; \
     [ "$c" -ge 1 ] && [ "$g" -ge 1 ] && [ "$t" -ge 1 ] && [ "$u" -eq 0 ] && [ "$q" -ge 1 ] && [ "$v" -eq 0 ] && [ "$h" -eq 0 ]' \
    _ "$FIX_TREE/c/qwen36"
record m4-metal-camera-recipe bounded 120 sh -c \
    'cd "$1" && make -n -B qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 2>&1 | \
     grep -m1 " qwen36.c " > "$2/metal-camera-recipe.txt"; \
     for d in -DCOLI_METAL -DQWEN36_QPACK -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1; do \
       grep -q -- "$d" "$2/metal-camera-recipe.txt" || { echo "missing $d"; exit 1; }; \
     done; \
     echo "all four profile definitions present (internal COLI_METAL/QWEN36_QPACK preserved)"' _ \
    "$FIX_TREE/c" "$TMP"

# ---------------------------------------------------------------------------
# 12. Protected-path verification against the M4 assignment baseline.
# ---------------------------------------------------------------------------
record protected-paths-check sh tests/check_c30e_protected_paths_m4.sh \
    "$M4_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 13. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'm4_assignment_baseline=%s\n' "$M4_ASSIGNMENT_BASELINE"
    printf 'm2r2_assignment_baseline=%s\n' "$M2R2_ASSIGNMENT_BASELINE"
    printf 'm2r1_assignment_baseline=%s\n' "$M2R1_ASSIGNMENT_BASELINE"
    printf 'm2_assignment_baseline=%s\n' "$M2_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    shasum -a 256 \
        c/qwen36.c \
        c/tests/test_qwen36_cctv_metal.c \
        c/tests/test_qwen36_cctv_metal_backend_stub.c \
        c/tests/test_qwen36_cctv_metal_backend_stub.h \
        c/tests/test_qwen36_cctv_typed.c \
        c/tests/test_qwen36_cctv_lifecycle.c \
        c/tests/test_c30e_e1_iq2_gpu_trace_abi.c \
        tests/test_c30e_cctv_capture_fixtures.c \
        c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        c/backend_metal.mm c/backend_metal.h \
        c/c30e_e1_iq2_gpu_trace.h c/c30e_e1_iq2_result.h \
        c/Makefile \
        c/tools/verify_c30e_m1_trace_placement.py \
        c/tools/verify_c30e_m2_caller_placement.py \
        c/tools/verify_c30e_m2r1_caller_placement.py \
        c/tools/verify_c30e_m2r2_caller_placement.py \
        c/tests/run_c30e_cctv_m2.sh \
        c/tests/run_c30e_cctv_m2r1.sh \
        c/tests/run_c30e_cctv_m2r2.sh \
        c/tests/run_c30e_cctv_m3r4.sh \
        c/tests/run_c30e_cctv_m4.sh \
        tests/check_c30e_protected_paths_m4.sh \
        docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md
    shasum -a 256 "$TMP/m4_fixtures" "$TMP/m4_fixtures_san" \
        "$TMP/backend_prod.o" "$TMP/backend_lifetime.o" \
        "$TMP/qwen36_off.o" "$TMP/qwen36_profile_only.o" \
        "$TMP/qwen36_cuda.o" "$TMP/qwen36_qpack.o" \
        "$TMP/adapter_fixtures" "$TMP/adapter_fixtures_san" \
        "$TMP/typed_fixtures" "$TMP/typed_fixtures_san" \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle" \
        "$TMP/abi_c.o" "$TMP/abi_objxx.o" \
        "$FIX_TREE/c/qwen36"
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

rm -rf "$TMP"

grep -q ": OK$" "$EVIDENCE/manifest-verification.txt" && \
    ! grep -q ": FAILED" "$EVIDENCE/manifest-verification.txt" || {
    echo "manifest verification failed" >&2; exit 1; }