#!/bin/sh
# E2.3c1-Q qualification campaign: Qwen logical and CPU computational camera
# installation. Runs the complete bounded campaign into one evidence bundle:
#
#   1. production CPU build gate controls (C30E_CCTV_ENABLED=1 link + symbol
#      control, =0 link-exclusion control, accelerated/test-hook gate
#      rejections) — compiled without launching a model or service;
#   2. the 34 accepted standalone adapter fixture groups (normal and
#      fail-fast ASan+UBSan), preserved unchanged;
#   3. the accepted production lifecycle regressions (normal and sanitizer),
#      preserved unchanged;
#   4. the new typed computational camera integration fixtures (normal and
#      fail-fast ASan+UBSan), driving the exact production camera functions
#      model-free (helper-level integration qualification);
#   4b. helper-level source-mutation controls (preserved from Q-R1);
#   4c. bounded production source-placement verification: a focused structural
#      check of the actual camera hook invocations inside the production
#      functions, plus negative source-mutation controls proving the check
#      detects removed/mispositioned production hooks for the intended reason;
#   5. runtime-OFF noninterference (within the typed and lifecycle fixtures);
#   6. evidence manifest, source/executable bindings and protected-path check.
#
# No model launch, service execution, GPU implementation, live inference or
# optimization is performed. The recorder, validator, Qwen production source
# outside the authorized camera installation, Metal backend, Makefile,
# inference kernels and historical evidence are not modified.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_Q_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_Q/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/qwen36_cctv_q.XXXXXX")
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

# Build from tracked source in a fresh tree; overlay only the working-tree
# camera installation, its fixtures and this runner. No workspace executable or
# object is touched.
git archive HEAD c | tar -x -C "$TMP"
cp c/qwen36.c "$TMP/c/qwen36.c"
cp c/tests/test_qwen36_cctv_lifecycle.c "$TMP/c/tests/"
cp c/tests/test_qwen36_cctv_typed.c "$TMP/c/tests/"
cp c/tests/run_qwen36_cctv_q.sh "$TMP/c/tests/"

OMP_INC=${OMP_INC:-/opt/homebrew/opt/libomp/include}
OMP_LIB=${OMP_LIB:-/opt/homebrew/opt/libomp/lib}
MAKE_CCTV_OFF="C30E_CCTV_ENABLED=0 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0"
LIFE_WARN="EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations -Wno-deprecated-pragma -Wno-unused-variable"

# ---------------------------------------------------------------------------
# 1. Production CPU build gate controls (compiled, never launched).
# ---------------------------------------------------------------------------
record gate-on-build bounded 600 make -C "$TMP/c" qwen36 \
    C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0
record gate-on-link-control sh -c \
    'grep -F -- "-o qwen36" "$1" >/dev/null && grep -F -- "qwen36_c30e_cctv_observer.o" "$1" && grep -F -- "qwen36_c30e_cctv_capture.o" "$1"' sh "$EVIDENCE/gate-on-build.log"
record gate-on-symbol-control sh -c \
    'nm "$1" > "$2" && grep -q c30e_cctv_capture_context_init "$2" && ! grep -q c30e_cctv_capture_test_ "$2" && ! grep -q q36_cctv_test_ "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-on.nm.txt"
record gate-off-build bounded 600 make -C "$TMP/c" qwen36 $MAKE_CCTV_OFF
record gate-off-symbol-control sh -c \
    'nm "$1" > "$2" && ! grep -q c30e_cctv_ "$2"' sh "$TMP/c/qwen36" "$EVIDENCE/gate-off.nm.txt"
record accelerated-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 METAL=1' sh "$TMP/c"
record test-hook-gate-rejection sh -c \
    '! make -C "$1" -n qwen36 C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_CAPTURE_TEST' sh "$TMP/c"

# ---------------------------------------------------------------------------
# 2. The 34 accepted standalone adapter fixture groups (preserved unchanged).
# ---------------------------------------------------------------------------
record adapter-normal-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS \
    -o "$TMP/adapter_fixtures" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_capture_fixtures.c -lpthread
record adapter-normal-fixtures bounded 300 "$TMP/adapter_fixtures"
record adapter-san-build clang -std=c11 -Wall -Wextra -Werror -Ic \
    -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -g -o "$TMP/adapter_fixtures_san" \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_capture_fixtures.c -lpthread
record adapter-san-fixtures bounded 300 env \
    ASAN_OPTIONS=halt_on_error=1:abort_on_error=1 \
    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 "$TMP/adapter_fixtures_san"

# ---------------------------------------------------------------------------
# 3. Accepted production lifecycle regressions (preserved unchanged).
# ---------------------------------------------------------------------------
LIFECYCLE_CASES="off excluded rejected normal cancel stop degraded alloc-fail init-fail transient persistent release prefill-cancel prefill-stop decode-cancel decode-stop ordinary-terminal"
record lifecycle-normal-build bounded 600 make -C "$TMP/c" \
    tests/test_qwen36_cctv_lifecycle $MAKE_CCTV_OFF "$LIFE_WARN"
cp "$TMP/c/tests/test_qwen36_cctv_lifecycle" \
   "$TMP/c/tests/test_qwen36_cctv_lifecycle.normal"
for case_name in $LIFECYCLE_CASES; do
    record "lifecycle-$case_name" bounded 60 \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle" "$case_name"
done
record lifecycle-san-build bounded 600 make -C "$TMP/c" -B \
    tests/test_qwen36_cctv_lifecycle $MAKE_CCTV_OFF \
    "EXTRA_CFLAGS=-Werror -Wno-deprecated-declarations -Wno-deprecated-pragma -Wno-unused-variable -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" \
    "EXTRA_LDFLAGS=-fsanitize=address,undefined"
cp "$TMP/c/tests/test_qwen36_cctv_lifecycle" \
   "$TMP/c/tests/test_qwen36_cctv_lifecycle.asan-ubsan"
for case_name in $LIFECYCLE_CASES; do
    record "lifecycle-san-$case_name" bounded 60 \
        env ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 \
        UBSAN_OPTIONS=halt_on_error=1 \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle.asan-ubsan" "$case_name"
done

# ---------------------------------------------------------------------------
# 4. Typed computational camera integration fixtures (new).
# ---------------------------------------------------------------------------
TYPED_CASES="off admission-fail prefill-batched prefill-single-row reuse two-forward validator third-forward topology-unsupported topology-dense topology-mixed-dense topology-expert-count topology-routing-width excluded-paths verify-close abort-before-layer cancel-between-layers partial-failure privacy-ownership"
TYPED_CFLAGS="-O1 -Xclang -fopenmp -I$OMP_INC -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_INTEGRATION_TEST"
record typed-normal-build clang $TYPED_CFLAGS \
    c/tests/test_qwen36_cctv_typed.c \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/typed_fixtures"
for case_name in $TYPED_CASES; do
    record "typed-$case_name" bounded 60 \
        env DYLD_LIBRARY_PATH="$OMP_LIB" "$TMP/typed_fixtures" "$case_name"
done
record typed-san-build clang $TYPED_CFLAGS \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -g \
    c/tests/test_qwen36_cctv_typed.c \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
    -o "$TMP/typed_fixtures_san"
for case_name in $TYPED_CASES; do
    record "typed-san-$case_name" bounded 60 \
        env DYLD_LIBRARY_PATH="$OMP_LIB" \
        ASAN_OPTIONS=halt_on_error=1:abort_on_error=1:detect_leaks=0 \
        UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
        "$TMP/typed_fixtures_san" "$case_name"
done

# ---------------------------------------------------------------------------
# 4b. Negative placement controls (E2.3c1-Q-R1 Q-F02): source-mutation
# controls on DISPOSABLE copies only. Each mutation removes or mispositions a
# production camera eligibility/boundary hook; the corresponding fixture
# scenario MUST then fail (nonzero exit), demonstrating the controls detect
# missing/misplaced hooks. The working tree is never mutated. mutation_control
# prints its progress to stdout (captured by record) and returns 0 only when
# the mutation is detected.
# ---------------------------------------------------------------------------
MUT_TMP=$(mktemp -d "${TMPDIR:-/tmp}/qwen36_cctv_q_mut.XXXXXX")
mutation_control() {
    # Variable names are prefixed to avoid shadowing the caller's globals in
    # POSIX sh (function variables are global unless declared local).
    mut_name=$1; mut_scenario=$2; mut_pyedit=$3
    mut_dir="$MUT_TMP/$mut_name"
    mkdir -p "$mut_dir/c/tests"
    # Minimal source closure (the typed fixture's includes): all c/ sources and
    # headers plus the fixture. Build artifacts are never copied; the working
    # tree is never mutated.
    cp c/*.c c/*.h "$mut_dir/c/"
    cp c/tests/test_qwen36_cctv_typed.c "$mut_dir/c/tests/"
    echo "mutation $mut_name: applying to disposable copy, scenario=$mut_scenario"
    if ! ( cd "$mut_dir" && python3 -c "$mut_pyedit" ); then
        echo "mutation $mut_name: EDIT FAILED"; return 1
    fi
    if ! ( cd "$mut_dir" && clang $TYPED_CFLAGS \
        c/tests/test_qwen36_cctv_typed.c \
        c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
        -lpthread -lm -L"$OMP_LIB" -lomp -framework Accelerate \
        -o typed_mut ); then
        echo "mutation $mut_name: BUILD FAILED"; return 1
    fi
    mut_rc=0
    ( cd "$mut_dir" && DYLD_LIBRARY_PATH="$OMP_LIB" ./typed_mut \
        "$mut_scenario" ) || mut_rc=$?
    if [ "$mut_rc" -eq 0 ]; then
        echo "mutation $mut_name: NOT DETECTED (scenario passed unexpectedly)"
        return 1
    fi
    echo "mutation $mut_name: detected (scenario exit=$mut_rc as required)"
    return 0
}
record mutation-moe-eligibility mutation_control \
    moe-eligibility topology-dense '
p="c/qwen36.c"; s=open(p).read()
old="c->n_layers == 40 && !c->lfm3 && c->is_attn != NULL &&\n                         c->n_experts == 256 && c->topk == 8;"
new="c->n_layers == 40 && !c->lfm3 && c->is_attn != NULL;"
assert old in s
open(p,"w").write(s.replace(old,new))'
record mutation-verify-close mutation_control \
    verify-close verify-close '
p="c/qwen36.c"; s=open(p).read()
old="""    c30e_cctv_capture_handle h = {0};
    c30e_cctv_capture_status rc = c30e_cctv_capture_forward_begin(
        g_q36_cctv_context, (uint32_t)rows, C30E_PHASE_VERIFY, &h);"""
new="""    c30e_cctv_capture_handle h = {0};
    c30e_cctv_capture_status rc = C30E_CCTV_CAPTURE_OK;
    if (0)"""
assert old in s
open(p,"w").write(s.replace(old,new))'
record mutation-op-kind mutation_control \
    op-kind validator '
p="c/qwen36.c"; s=open(p).read()
old="""        attention ? C30E_CAPTURE_ATTENTION : C30E_CAPTURE_DELTANET, layer,
        &g_q36_cctv_op);"""
new="""        attention ? C30E_CAPTURE_DELTANET : C30E_CAPTURE_ATTENTION, layer,
        &g_q36_cctv_op);"""
assert old in s
open(p,"w").write(s.replace(old,new))'
record mutation-layer-boundary mutation_control \
    layer-boundary two-forward '
p="c/qwen36.c"; s=open(p).read()
old="""static void q36_cctv_layer_enter(int layer) {
    if (!g_q36_cctv_observing) return;"""
new="""static void q36_cctv_layer_enter(int layer) {
    if (!g_q36_cctv_observing) return;
    if (layer == 7) return;"""
assert old in s
open(p,"w").write(s.replace(old,new))'
rm -rf "$MUT_TMP"

# ---------------------------------------------------------------------------
# 4c. Production source-placement qualification (E2.3c1-Q-R2). A bounded,
# model-free structural verifier checks the ACTUAL camera hook invocations
# inside the four production functions relative to their computational
# boundaries (not helper bodies, not a synthetic control-flow duplicate).
# The positive record requires every check to pass. Each negative control
# mutates a disposable copy of c/qwen36.c (the working tree is never touched),
# then requires a nonzero verifier exit, exactly one failed check, and that the
# failure is the expected CHECK id + reason token with no verifier error. A
# compile failure, crash or arbitrary nonzero exit cannot satisfy this.
# ---------------------------------------------------------------------------
record callsite-source-placement python3 \
    c/tests/check_qwen36_cctv_call_sites.py c/qwen36.c

CALLSITE_MUT_TMP=$(mktemp -d "${TMPDIR:-/tmp}/qwen36_cctv_q_callsite.XXXXXX")
callsite_mutation_control() {
    cmc_check=$1; cmc_token=$2; cmc_pyedit=$3
    cmc_name="callsite-mutation-$cmc_check"
    cmc_dir="$CALLSITE_MUT_TMP/$cmc_name"
    mkdir -p "$cmc_dir"
    cp c/qwen36.c "$cmc_dir/qwen36.c"
    echo "callsite-mutation $cmc_name: expected CHECK $cmc_check [$cmc_token]"
    if ! ( cd "$cmc_dir" && python3 -c "$cmc_pyedit" qwen36.c ); then
        echo "callsite-mutation $cmc_name: EDIT FAILED"; return 1
    fi
    cmc_out="$cmc_dir/verify.log"
    cmc_rc=0
    python3 c/tests/check_qwen36_cctv_call_sites.py \
        "$cmc_dir/qwen36.c" > "$cmc_out" 2>&1 || cmc_rc=$?
    if [ "$cmc_rc" -eq 0 ]; then
        echo "callsite-mutation $cmc_name: NOT DETECTED (verifier passed)"; return 1
    fi
    if grep -q 'verifier-error\|Traceback' "$cmc_out"; then
        echo "callsite-mutation $cmc_name: detected only by verifier error (rejected)"
        return 1
    fi
    cmc_fail_lines=$(grep -c '^CHECK .*: FAIL ' "$cmc_out" || true)
    if [ "$cmc_fail_lines" -ne 1 ]; then
        echo "callsite-mutation $cmc_name: expected exactly one failed check, got $cmc_fail_lines"
        return 1
    fi
    if ! grep -Fq "CHECK $cmc_check: FAIL [$cmc_token]" "$cmc_out"; then
        echo "callsite-mutation $cmc_name: wrong detection reason"; cat "$cmc_out"
        return 1
    fi
    echo "callsite-mutation $cmc_name: detected for intended reason (CHECK $cmc_check [$cmc_token], verifier exit=$cmc_rc)"
    return 0
}

record callsite-mutation-prefill-marker callsite_mutation_control \
    prefill-marker prefill-marker-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="        q36_cctv_phase_set(Q36_CCTV_PHASE_PREFILL);\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
record callsite-mutation-prefill-rows callsite_mutation_control \
    prefill-rows prefill-rows-mismatch '
import sys; p=sys.argv[1]; s=open(p).read()
old="step_ex_control(m, ids + reuse, np - reuse, reuse, 1,"
new="step_ex_control(m, ids + reuse, np, reuse, 1,"
assert s.count(old)==1
open(p,"w").write(s.replace(old,new))'
record callsite-mutation-full-restore callsite_mutation_control \
    full-restore-exclusion full-restore-prefill-fabricated '
import sys; p=sys.argv[1]; s=open(p).read()
old="    if (reuse == np) {   /* full disk resume: nothing left to prefill */\n        lo = pc_logit;"
new="    if (reuse == np) {   /* full disk resume: nothing left to prefill */\n        q36_cctv_phase_set(Q36_CCTV_PHASE_PREFILL);\n        lo = pc_logit;"
assert s.count(old)==1
open(p,"w").write(s.replace(old,new))'
record callsite-mutation-decode-marker callsite_mutation_control \
    decode-marker decode-marker-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="        q36_cctv_phase_set(Q36_CCTV_PHASE_DECODE);\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
record callsite-mutation-forward-enter callsite_mutation_control \
    forward-enter forward-enter-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="    q36_cctv_forward_enter(c, S);\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
record callsite-mutation-forward-leave callsite_mutation_control \
    forward-leave forward-leave-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="    q36_cctv_forward_leave();   /* typed camera: the forward completes at its computational boundary */\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
record callsite-mutation-cancel-stopped callsite_mutation_control \
    cancel-stopped cancel-stopped-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="        q36_cctv_forward_cancel();   /* typed camera: the aborted forward cancels its open subtree */\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
record callsite-mutation-cancel-failed callsite_mutation_control \
    cancel-failed cancel-failed-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="            q36_cctv_forward_cancel();   /* typed camera: a failed layer pass cancels the open forward */\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
record callsite-mutation-layer-enter callsite_mutation_control \
    layer-enter layer-enter-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="        q36_cctv_layer_enter(i);   /* typed camera: layer envelope (no-op when not observing) */\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
record callsite-mutation-op-attention callsite_mutation_control \
    op-attention op-attention-mispositioned '
import sys; p=sys.argv[1]; s=open(p).read()
old="            q36_cctv_op_enter(i, 1);   /* typed camera: Attention envelope at the actual call boundary */\n#endif\n            attention(m, l, i, nrm, S, pos_base, tmp);"
new="#endif\n            attention(m, l, i, nrm, S, pos_base, tmp);\n            q36_cctv_op_enter(i, 1);   /* MISPOSITIONED for control */"
assert s.count(old)==1
open(p,"w").write(s.replace(old,new))'
record callsite-mutation-op-deltanet callsite_mutation_control \
    op-deltanet op-deltanet-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="            q36_cctv_op_enter(i, 0);   /* typed camera: DeltaNet envelope at the actual call boundary */\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
record callsite-mutation-moe-boundary callsite_mutation_control \
    moe-boundary moe-boundary-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="        q36_cctv_moe_enter(i);   /* typed camera: whole-MoE envelope at the actual call boundary */\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
record callsite-mutation-verify-boundary callsite_mutation_control \
    verify-boundary verify-boundary-missing '
import sys; p=sys.argv[1]; s=open(p).read()
old="    q36_cctv_verify_boundary(&m->c, S);\n"
assert s.count(old)==1
open(p,"w").write(s.replace(old,""))'
rm -rf "$CALLSITE_MUT_TMP"

# ---------------------------------------------------------------------------
# 5. Protected-path verification against the Q assignment baseline.
# ---------------------------------------------------------------------------
Q_ASSIGNMENT_BASELINE=${Q_ASSIGNMENT_BASELINE:-797709687388308cfca3eb7017636be63078d7e6}
record protected-paths-check sh tests/check_c30e_protected_paths.sh \
    "$Q_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 6. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'q_assignment_baseline=%s\n' "$Q_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    shasum -a 256 \
        c/qwen36.c c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        c/tests/test_qwen36_cctv_lifecycle.c \
        c/tests/test_qwen36_cctv_typed.c \
        c/tests/check_qwen36_cctv_call_sites.py \
        c/tests/run_qwen36_cctv_q.sh \
        tests/test_c30e_cctv_capture_fixtures.c \
        tests/check_c30e_protected_paths.sh
    shasum -a 256 "$TMP/c/qwen36" \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle.normal" \
        "$TMP/c/tests/test_qwen36_cctv_lifecycle.asan-ubsan" \
        "$TMP/adapter_fixtures" "$TMP/adapter_fixtures_san" \
        "$TMP/typed_fixtures" "$TMP/typed_fixtures_san"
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

rm -f "$TMP/adapter_fixtures" "$TMP/adapter_fixtures_san" \
    "$TMP/typed_fixtures" "$TMP/typed_fixtures_san"
rm -rf "$TMP"

grep -q ": OK$" "$EVIDENCE/manifest-verification.txt" && \
    ! grep -q "FAILED\|error" "$EVIDENCE/manifest-verification.txt" || {
    echo "manifest verification failed" >&2; exit 1; }
printf 'All E2.3c1-Q bounded controls passed. Evidence: %s\n' "$EVIDENCE"