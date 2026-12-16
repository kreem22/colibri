#!/bin/sh
# E2.3c1-M3 qualification campaign: Metal Camera Production Build Gate
# (contract §0M3 / the M3 assignment). Runs the bounded M3 build-gate
# qualification into one evidence bundle, INDEPENDENT of all historical
# evidence directories:
#
#   1. build inventory and gate qualification in a DISPOSABLE build tree
#      (baseline sources via git archive + the amended c/Makefile overlay;
#      never the real source tree; built executables are NEVER launched):
#      the four valid configurations (ordinary CPU, CPU camera, ordinary
#      Metal, Metal camera) qualify through the required same-tree
#      configuration transitions — ordinary CPU -> CPU camera -> ordinary
#      CPU; ordinary Metal -> Metal camera -> ordinary Metal; CPU camera ->
#      Metal camera -> CPU camera; Metal camera -> identical Metal camera
#      (no-op incremental behavior) — plus the M1-header touch rebuild
#      proof, per-configuration symbol tables (executable + objects), the
#      effective compile definitions and the real link inputs;
#   2. compile-definition authority and qpack compatibility: the Qwen-
#      target-private camera definition, the final-expansion injection
#      checks, compiled-vs-active qpack evidence (the Metal camera build
#      links the qpack objects as compiled support while the accepted
#      caller-side active-qpack exclusion is preserved in the byte-identical
#      qwen36.c and re-verified by the M2R1 verifier in the M2R2 re-run);
#   3. the failed-enabled-link preservation control (the accepted
#      temporary-executable/atomic-replacement behavior: a deliberately
#      failed enabled link does not overwrite the prior valid executable or
#      advance the successful configuration record);
#   4. focused negative build-gate controls — each must demonstrate the
#      intended rejection reason (invalid variable values, missing CCTV /
#      Metal prerequisites, missing explicit opt-in, unsupported
#      accelerator combinations, unauthorized compile-definition injection
#      on every externally suppliable channel, fixture-only definition
#      injection) — plus the build-gate placement verifier with its
#      negative mutation controls on DISPOSABLE Makefile copies;
#   5. preservation: the complete accepted M2R2 offline qualification
#      campaign re-run UNMODIFIED on the M3 tree (evidence redirected into
#      this bundle). Its assignment-scoped protected-path checker predates
#      the M3 authorization for c/Makefile, so the re-run is expected to
#      pass every qualification step and report exactly the authorized
#      c/Makefile change at its scoped checker; the M3 protected-path
#      checker covers the M3 scope;
#   6. the M3 protected-path verification against the M3 assignment
#      baseline, the evidence bindings and the committed manifest.
#
# COMPILE/LINK-ONLY for all production paths: no built inference executable
# is launched, no Metal dispatch, no model launch, no inference execution and
# no service execution is performed. The accepted M2R2 model-free fixtures
# (synthetic backend stubs — never real inference) are re-run by that
# campaign as its accepted qualification content.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_M3_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_M3/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3c1_m3.XXXXXX")
STATUS="$EVIDENCE/status.tsv"
: > "$STATUS"

M3_ASSIGNMENT_BASELINE=${M3_ASSIGNMENT_BASELINE:-85681d0f5e18a60ff7011ef5b0cb7ebfe3e5cf38}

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
# the deliberately failed enabled link and the placement-verifier negative
# controls: the defect/mutation must be detected).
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

# ---------------------------------------------------------------------------
# 0. Preflight: environment, baseline state and the authorized Makefile diff.
# ---------------------------------------------------------------------------
{
    date -u
    uname -a
    sysctl hw.memsize
    vm_stat
    df -h .
    ulimit -a
} > "$EVIDENCE/resource-preflight.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/resource-preflight.txt"

{
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'local_head=%s\n' "$(git rev-parse HEAD)"
    printf 'tracking_ref=%s\n' "$(git rev-parse fork/feature-C30E-CCTV 2>/dev/null || printf UNRESOLVED)"
    printf 'expected_m3_baseline=%s\n' "$M3_ASSIGNMENT_BASELINE"
    printf 'worktree_status_porcelain=\n'
    git status --porcelain | sed 's/^/  /'
} > "$EVIDENCE/baseline-state.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/baseline-state.txt"
head_sha=$(git rev-parse HEAD)
if [ "$head_sha" != "$M3_ASSIGNMENT_BASELINE" ]; then
    printf 'BASELINE-MISMATCH: local HEAD %s != expected %s\n' \
        "$head_sha" "$M3_ASSIGNMENT_BASELINE" >> "$EVIDENCE/baseline-state.txt"
fi

git diff --stat "$M3_ASSIGNMENT_BASELINE" -- c/Makefile \
    > "$EVIDENCE/makefile-diff-stat.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/makefile-diff-stat.txt"

# ---------------------------------------------------------------------------
# 1. Disposable build tree: baseline sources + the amended Makefile overlay.
# ---------------------------------------------------------------------------
BUILD_TREE="$TMP/tree"
mkdir -p "$BUILD_TREE"
git archive "$M3_ASSIGNMENT_BASELINE" c | tar -x -C "$BUILD_TREE"
cp c/Makefile "$BUILD_TREE/c/Makefile"
{
    printf 'tree=%s\n' "$BUILD_TREE"
    printf 'overlay: working-tree c/Makefile onto the baseline git archive\n'
    shasum -a 256 "$BUILD_TREE/c/Makefile" c/Makefile
} > "$EVIDENCE/build-tree-setup.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/build-tree-setup.txt"

MAKE_METCAM="METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1"

# ---------------------------------------------------------------------------
# 2. State capture helpers (hashes, stamps, object presence, symbol counts).
# ---------------------------------------------------------------------------
dump_state() {
    ds_out=$1; ds_bin=$2
    {
        printf 'binary=%s\n' "$ds_bin"
        shasum -a 256 "$ds_bin" 2>/dev/null || printf 'BINARY-MISSING\n'
        printf 'config_stamp=%s\n' \
            "$(cat "$BUILD_TREE/c/.c30e-cctv-build-config" 2>/dev/null || printf MISSING)"
        printf 'build_config_stamp_sha256=%s\n' \
            "$(shasum -a 256 "$BUILD_TREE/c/.build-config" 2>/dev/null | cut -d' ' -f1)"
        for obj in qwen36_c30e_cctv_observer.o qwen36_c30e_cctv_capture.o \
                   backend_metal.o qwen36_qpack.o qpack.o; do
            if [ -f "$BUILD_TREE/c/$obj" ]; then
                printf 'object=%s sha256=%s\n' "$obj" \
                    "$(shasum -a 256 "$BUILD_TREE/c/$obj" | cut -d' ' -f1)"
            else
                printf 'object=%s ABSENT\n' "$obj"
            fi
        done
        if [ -f "$ds_bin" ]; then
            printf 'nm_cctv=%s\n' "$(nm "$ds_bin" | grep -c c30e_cctv_ || true)"
            printf 'nm_q36_cctv_gpu=%s\n' "$(nm "$ds_bin" | grep -c q36_cctv_gpu || true)"
            printf 'nm_traced=%s\n' "$(nm "$ds_bin" | grep -c outcome_traced || true)"
            printf 'nm_traced_undefined=%s\n' "$(nm -u "$ds_bin" | grep -c outcome_traced || true)"
            printf 'nm_qq=%s\n' "$(nm "$ds_bin" | grep -c ' _qq_' || true)"
            printf 'nm_validator=%s\n' "$(nm "$ds_bin" | grep -c c30e_cctv_validator || true)"
            printf 'nm_test_hooks=%s\n' \
                "$(nm "$ds_bin" | grep -c 'c30e_cctv_capture_test\|c30e_cctv_test_hook\|c30e_metal_lifetime' || true)"
        fi
    } > "$ds_out"
    cat "$ds_out"
}

state_hash() {
    sed -n 's/^\([0-9a-f]\{64\}\) .*/\1/p' "$1" | head -1
}

state_stamp() {
    grep '^config_stamp=' "$1" | cut -d= -f2-
}

# expect_counts <state-file> <key>=<n>|<key>>=<n> ...
expect_counts() {
    ec_file=$1; shift
    ec_fail=0
    for spec in "$@"; do
        case "$spec" in
            *">="*) ec_key=${spec%%">="*}; ec_op="ge"; ec_val=${spec#*">="} ;;
            *) ec_key=${spec%%=*}; ec_op="eq"; ec_val=${spec#*=} ;;
        esac
        ec_actual=$(grep "^$ec_key=" "$ec_file" | head -1 | cut -d= -f2)
        if [ -z "$ec_actual" ]; then
            printf 'MISSING-KEY %s\n' "$ec_key"; ec_fail=1; continue
        fi
        case "$ec_op" in
            eq) [ "$ec_actual" -eq "$ec_val" ] || { \
                    printf 'COUNT-MISMATCH %s expected=%s actual=%s\n' \
                        "$ec_key" "$ec_val" "$ec_actual"; ec_fail=1; } ;;
            ge) [ "$ec_actual" -ge "$ec_val" ] || { \
                    printf 'COUNT-MISMATCH %s expected>=%s actual=%s\n' \
                        "$ec_key" "$ec_val" "$ec_actual"; ec_fail=1; } ;;
        esac
    done
    [ "$ec_fail" -eq 0 ]
}

# ---------------------------------------------------------------------------
# 3. Configuration transitions + per-configuration build/symbol qualification
#    (ONE disposable tree, no make clean, no inference execution).
#
#    T1  ordinary CPU -> CPU camera -> ordinary CPU      (steps 01-03)
#    T2  ordinary Metal -> Metal camera -> ordinary Metal (steps 04-06)
#    T3  CPU camera -> Metal camera -> CPU camera         (steps 07-09)
#    T4  Metal camera -> identical Metal camera (no-op)   (steps 10-11)
#    +   M1 private trace header change -> rebuild/relink (step 12)
# ---------------------------------------------------------------------------
record m3-build-01-ordinary-cpu-fresh bounded 900 \
    make -C "$BUILD_TREE/c" qwen36
record m3-state-01-ordinary-cpu dump_state \
    "$EVIDENCE/state-01-ordinary-cpu.txt" "$BUILD_TREE/c/qwen36"
record m3-symbol-check-01-ordinary-cpu expect_counts \
    "$EVIDENCE/state-01-ordinary-cpu.txt" \
    nm_cctv=0 nm_q36_cctv_gpu=0 nm_traced=0 nm_qq=0 nm_validator=0 nm_test_hooks=0

record m3-build-02-cpu-camera bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 C30E_CCTV_ENABLED=1
record m3-state-02-cpu-camera dump_state \
    "$EVIDENCE/state-02-cpu-camera.txt" "$BUILD_TREE/c/qwen36"
# CPU camera: the accepted adapter/recorder objects are linked and their
# symbols present; NO Metal camera caller integration; no Metal backend.
record m3-symbol-check-02-cpu-camera expect_counts \
    "$EVIDENCE/state-02-cpu-camera.txt" \
    "nm_cctv>=1" nm_q36_cctv_gpu=0 nm_traced=0 nm_qq=0 nm_validator=0 nm_test_hooks=0
record m3-symbol-check-02b-cpu-camera-objects bounded 120 sh -c \
    'grep -q "^object=qwen36_c30e_cctv_observer.o sha256=" "$1" && \
     grep -q "^object=qwen36_c30e_cctv_capture.o sha256=" "$1" && \
     grep -q "^object=backend_metal.o ABSENT" "$1" && \
     grep -q "^object=qwen36_qpack.o ABSENT" "$1"' _ \
    "$EVIDENCE/state-02-cpu-camera.txt"

record m3-build-03-ordinary-cpu-return bounded 900 \
    make -C "$BUILD_TREE/c" qwen36
record m3-state-03-ordinary-cpu dump_state \
    "$EVIDENCE/state-03-ordinary-cpu.txt" "$BUILD_TREE/c/qwen36"
record m3-symbol-check-03-ordinary-cpu expect_counts \
    "$EVIDENCE/state-03-ordinary-cpu.txt" \
    nm_cctv=0 nm_q36_cctv_gpu=0 nm_traced=0 nm_qq=0 nm_validator=0 nm_test_hooks=0
record m3-transition-check-t1 bounded 120 sh -c \
    'h1=$(sed -n "s/^\([0-9a-f]\{64\}\) .*/\1/p" "$1" | head -1); \
     h2=$(sed -n "s/^\([0-9a-f]\{64\}\) .*/\1/p" "$2" | head -1); \
     h3=$(sed -n "s/^\([0-9a-f]\{64\}\) .*/\1/p" "$3" | head -1); \
     [ -n "$h1" ] && [ -n "$h2" ] && [ -n "$h3" ] && \
     [ "$h1" != "$h2" ] && [ "$h2" != "$h3" ]' _ \
    "$EVIDENCE/state-01-ordinary-cpu.txt" "$EVIDENCE/state-02-cpu-camera.txt" \
    "$EVIDENCE/state-03-ordinary-cpu.txt"

record m3-build-04-ordinary-metal bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 METAL=1
record m3-state-04-ordinary-metal dump_state \
    "$EVIDENCE/state-04-ordinary-metal.txt" "$BUILD_TREE/c/qwen36"
# Ordinary Metal: the real M1 backend is linked (its additive traced
# definitions legitimately exist — presence alone is NOT camera evidence);
# the compiled qpack support is preserved; NO CCTV symbols, NO camera caller.
# Note: stale CCTV objects may remain on disk from an earlier CPU-camera
# build (make never deletes); they are NOT link inputs — the configuration
# fingerprint's OBJ field and the explicit link list bind the real inputs,
# and the executable carries no CCTV symbols.
record m3-symbol-check-04-ordinary-metal expect_counts \
    "$EVIDENCE/state-04-ordinary-metal.txt" \
    nm_cctv=0 nm_q36_cctv_gpu=0 "nm_traced>=1" "nm_qq>=1" \
    nm_traced_undefined=0 nm_validator=0 nm_test_hooks=0
record m3-symbol-check-04b-ordinary-metal-objects bounded 120 sh -c \
    'tr=$(grep "^nm_traced=" "$1" | cut -d= -f2); qq=$(grep "^nm_qq=" "$1" | cut -d= -f2); \
     [ "$tr" -ge 1 ] && [ "$qq" -ge 1 ] && \
     grep -q "^object=backend_metal.o sha256=" "$1" && \
     grep -q "^object=qwen36_qpack.o sha256=" "$1" && \
     grep -q "^object=qpack.o sha256=" "$1" && \
     case "$(grep "^config_stamp=" "$1")" in \
         *qwen36_c30e_cctv*) echo "CCTV objects present in link inputs"; exit 1;; \
     esac' _ \
    "$EVIDENCE/state-04-ordinary-metal.txt"

record m3-build-05-metal-camera bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 $MAKE_METCAM
record m3-state-05-metal-camera dump_state \
    "$EVIDENCE/state-05-metal-camera.txt" "$BUILD_TREE/c/qwen36"
# Metal camera: accepted adapter + recorder linked, the real M1 backend's
# traced symbols available and ALL resolved (no unresolved traced ABI
# references), the production caller integration compiled, qpack compiled
# support preserved, no validator/test/synthetic symbols.
record m3-symbol-check-05-metal-camera expect_counts \
    "$EVIDENCE/state-05-metal-camera.txt" \
    "nm_cctv>=1" "nm_q36_cctv_gpu>=1" "nm_traced>=1" "nm_qq>=1" \
    nm_traced_undefined=0 nm_validator=0 nm_test_hooks=0
record m3-symbol-check-05b-metal-camera-objects bounded 120 sh -c \
    'cctv=$(grep "^nm_cctv=" "$1" | cut -d= -f2); gpu=$(grep "^nm_q36_cctv_gpu=" "$1" | cut -d= -f2); \
     tr=$(grep "^nm_traced=" "$1" | cut -d= -f2); qq=$(grep "^nm_qq=" "$1" | cut -d= -f2); \
     [ "$cctv" -ge 1 ] && [ "$gpu" -ge 1 ] && [ "$tr" -ge 1 ] && [ "$qq" -ge 1 ] && \
     grep -q "^object=qwen36_c30e_cctv_observer.o sha256=" "$1" && \
     grep -q "^object=qwen36_c30e_cctv_capture.o sha256=" "$1" && \
     grep -q "^object=backend_metal.o sha256=" "$1"' _ \
    "$EVIDENCE/state-05-metal-camera.txt"

record m3-build-06-ordinary-metal-return bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 METAL=1
record m3-state-06-ordinary-metal dump_state \
    "$EVIDENCE/state-06-ordinary-metal.txt" "$BUILD_TREE/c/qwen36"
record m3-symbol-check-06-ordinary-metal expect_counts \
    "$EVIDENCE/state-06-ordinary-metal.txt" \
    nm_cctv=0 nm_q36_cctv_gpu=0 nm_traced_undefined=0 nm_validator=0 nm_test_hooks=0

record m3-build-07-cpu-camera-t3 bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 C30E_CCTV_ENABLED=1
record m3-state-07-cpu-camera dump_state \
    "$EVIDENCE/state-07-cpu-camera.txt" "$BUILD_TREE/c/qwen36"

record m3-build-08-metal-camera-t3 bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 $MAKE_METCAM
record m3-state-08-metal-camera dump_state \
    "$EVIDENCE/state-08-metal-camera.txt" "$BUILD_TREE/c/qwen36"

record m3-build-09-cpu-camera-t3-end bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 C30E_CCTV_ENABLED=1
record m3-state-09-cpu-camera dump_state \
    "$EVIDENCE/state-09-cpu-camera.txt" "$BUILD_TREE/c/qwen36"

record m3-build-10-metal-camera-t4 bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 $MAKE_METCAM
record m3-state-10-metal-camera dump_state \
    "$EVIDENCE/state-10-metal-camera.txt" "$BUILD_TREE/c/qwen36"

# T4: identical settings -> no-op incremental build (nothing recompiled or
# relinked; executable and configuration stamp unchanged).
record m3-build-11-metal-camera-noop bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 $MAKE_METCAM
record m3-noop-check-11 bounded 120 sh -c \
    'grep -q "up to date" "$1" && ! grep -q "^clang" "$1" && ! grep -q "^rm -f" "$1"' _ \
    "$EVIDENCE/m3-build-11-metal-camera-noop.log"
record m3-state-11-metal-camera dump_state \
    "$EVIDENCE/state-11-metal-camera.txt" "$BUILD_TREE/c/qwen36"
record m3-noop-preservation-11 bounded 120 sh -c \
    's1=$(grep "^config_stamp=" "$1" | cut -d= -f2-); \
     s2=$(grep "^config_stamp=" "$2" | cut -d= -f2-); \
     [ "$s1" = "$s2" ] || exit 1; \
     h1=$(sed -n "s/^\([0-9a-f]\{64\}\) .*/\1/p" "$1" | head -1); \
     h2=$(sed -n "s/^\([0-9a-f]\{64\}\) .*/\1/p" "$2" | head -1); \
     [ -n "$h1" ] && [ "$h1" = "$h2" ]' _ \
    "$EVIDENCE/state-10-metal-camera.txt" "$EVIDENCE/state-11-metal-camera.txt"

# M1 private trace header change -> backend object recompile + qwen36 relink.
record m3-header-touch-12 bounded 120 touch "$BUILD_TREE/c/c30e_e1_iq2_gpu_trace.h"
record m3-build-12-header-rebuild bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 $MAKE_METCAM
record m3-header-rebuild-check-12 bounded 120 sh -c \
    'grep -q "backend_metal.mm -o backend_metal.o" "$1" && grep -q " qwen36.c " "$1"' _ \
    "$EVIDENCE/m3-build-12-header-rebuild.log"
record m3-state-12-after-header dump_state \
    "$EVIDENCE/state-12-after-header.txt" "$BUILD_TREE/c/qwen36"

# ---------------------------------------------------------------------------
# 4. Effective compile definitions, real link inputs and caller/backend
#    traced-ABI references (compile-only; nothing launched).
# ---------------------------------------------------------------------------
record m3-dryrun-capture bounded 120 sh -c \
    'cd "$2" && make -n -B qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 \
        > "$1/dryrun.txt" 2>&1 && \
     grep -m1 " qwen36.c " "$1/dryrun.txt" > "$1/link-command.txt" && \
     awk "{ci=0; for(i=1;i<=NF;i++){ if(\$i==\"clang\") ci=i; \
          if(\$i==\"qwen36.c\"){ if(ci){ for(j=ci+1;j<i;j++) printf \"%s \", \$j; printf \"\n\"; exit } } }}" \
        "$1/link-command.txt" > "$1/caller-flags.txt"; \
     sz=$(wc -c < "$1/caller-flags.txt" 2>/dev/null || echo 0); \
     printf "caller_flags_bytes=%s\n" "$sz"; \
     [ "$sz" -gt 50 ]' _ "$TMP" "$BUILD_TREE/c"

# Standalone caller compile with the EXACT recipe flags: proves the accepted
# production caller integration compiles in the qualified configuration and
# references the traced ABI (undefined here; resolved by backend_metal.o).
record m3-caller-standalone-compile bounded 600 sh -c \
    'cd "$1" && clang $(cat "$2/caller-flags.txt") -c qwen36.c -o "$2/qwen36_caller.o"' _ \
    "$BUILD_TREE/c" "$TMP"
record m3-caller-standalone-symbols bounded 120 sh -c \
    'nm "$1/qwen36_caller.o" > "$1/caller-symbols.nm.txt"; \
     u=$(nm "$1/qwen36_caller.o" | grep -c "U _coli_iq2.*outcome_traced" || true); \
     d=$(nm "$1/qwen36_caller.o" | grep -c "t _q36_cctv_gpu_fold" || true); \
     printf "traced_undefined=%s caller_fold_defined=%s\n" "$u" "$d"; \
     [ "$u" -ge 1 ] && [ "$d" -ge 1 ]' _ "$TMP"
record m3-backend-object-symbols bounded 120 sh -c \
    'nm "$1/c/backend_metal.o" > "$2/backend-object-symbols.nm.txt"; \
     d=$(nm "$1/c/backend_metal.o" | grep -c "T _coli_iq2.*outcome_traced" || true); \
     printf "traced_defined_in_backend=%s\n" "$d"; [ "$d" -eq 3 ]' _ \
    "$BUILD_TREE" "$TMP"

# Object symbol tables (evidence).
record m3-object-nm-dump bounded 120 sh -c \
    'for obj in qwen36_c30e_cctv_observer.o qwen36_c30e_cctv_capture.o \
               backend_metal.o qwen36_qpack.o qpack.o; do \
        printf "=== %s ===\n" "$obj"; nm "$1/c/$obj"; done > "$2/object-symbol-tables.nm.txt"' _ \
    "$BUILD_TREE" "$TMP"
record m3-executable-nm-dump-metcam bounded 120 sh -c \
    'nm "$1/c/qwen36" > "$2/metal-camera-executable-symbols.nm.txt"' _ \
    "$BUILD_TREE" "$TMP"

# ---------------------------------------------------------------------------
# 5. Qpack compiled-vs-active evidence (compiled support preserved; the
#    active-qpack exclusion is caller-side runtime logic in the byte-identical
#    qwen36.c — re-verified by the M2R1 verifier in the M2R2 re-run).
# ---------------------------------------------------------------------------
record m3-qpack-compiled-evidence bounded 120 sh -c \
    'bin="$1/c/qwen36"; stamp=$(cat "$1/c/.c30e-cctv-build-config"); \
     case "$stamp" in *-DQWEN36_QPACK*) ;; *) echo "qpack definition missing from fingerprint"; exit 1;; esac; \
     case "$stamp" in *qwen36_qpack.o*qpack.o*) ;; *) echo "qpack objects missing from fingerprint"; exit 1;; esac; \
     qq=$(nm "$bin" | grep -c " _qq_" || true); \
     printf "qq_symbols_in_executable=%s\n" "$qq"; [ "$qq" -ge 1 ]' _ "$BUILD_TREE"
record m3-qpack-source-facts bounded 120 sh -c \
    'grep -n "qq_active" c/qwen36.c | head -4 > "$1/qpack-source-facts.txt"; \
     grep -n "qq_active" c/qwen36_qpack.h >> "$1/qpack-source-facts.txt"; \
     git diff --quiet "$2" -- c/qwen36.c && echo "qwen36.c byte-identical to baseline" \
         >> "$1/qpack-source-facts.txt"' _ "$TMP" "$M3_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 6. Failed-enabled-link preservation (Q-stage mechanism: a deliberately
#    missing link library fails the actual enabled CCTV link recipe; the
#    prior valid executable and the successful configuration record must
#    survive, and no temporary executable may be left behind).
# ---------------------------------------------------------------------------
record m3-failed-link-pre-state dump_state \
    "$EVIDENCE/state-failed-link-pre.txt" "$BUILD_TREE/c/qwen36"
record_expect_fail m3-failed-link-attempt bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 $MAKE_METCAM \
    EXTRA_LDFLAGS=-lcolibri_c30e_missing
record m3-failed-link-post-state dump_state \
    "$EVIDENCE/state-failed-link-post.txt" "$BUILD_TREE/c/qwen36"
record m3-failed-link-preservation bounded 120 sh -c \
    'pre_bin=$(sed -n "s/^\([0-9a-f]\{64\}\) .*/\1/p" "$1" | head -1); \
     post_bin=$(sed -n "s/^\([0-9a-f]\{64\}\) .*/\1/p" "$2" | head -1); \
     pre_stamp=$(grep "^config_stamp=" "$1" | cut -d= -f2-); \
     post_stamp=$(grep "^config_stamp=" "$2" | cut -d= -f2-); \
     [ -n "$pre_bin" ] && [ "$pre_bin" = "$post_bin" ] || exit 1; \
     [ "$pre_stamp" = "$post_stamp" ] || exit 1; \
     [ ! -e "$3/c/qwen36.c30e-cctv-tmp" ] || exit 1' _ \
    "$EVIDENCE/state-failed-link-pre.txt" "$EVIDENCE/state-failed-link-post.txt" \
    "$BUILD_TREE"
# Recovery: the tree builds again with valid flags after the failed attempt.
record m3-failed-link-recovery bounded 900 \
    make -C "$BUILD_TREE/c" qwen36 $MAKE_METCAM
record m3-failed-link-recovery-state dump_state \
    "$EVIDENCE/state-failed-link-recovery.txt" "$BUILD_TREE/c/qwen36"

# ---------------------------------------------------------------------------
# 7. Negative build-gate controls: each must reject with the INTENDED reason.
#    gate_control is self-contained (log + status); under set -e an
#    unexpected outcome aborts the campaign with the evidence in place.
# ---------------------------------------------------------------------------
gate_control() {
    gc_name=$1; gc_token=$2; shift 2
    gc_log="$EVIDENCE/$gc_name.log"
    {
        printf 'COMMAND: make -C %s qwen36' "$BUILD_TREE/c"
        for arg do printf ' %s' "$arg"; done
        printf '\nEXPECTED REJECTION TOKEN: %s\n' "$gc_token"
    } > "$gc_log"
    gc_rc=0
    make -C "$BUILD_TREE/c" qwen36 "$@" >> "$gc_log" 2>&1 || gc_rc=$?
    printf 'exit_status=%s\n' "$gc_rc" >> "$gc_log"
    if [ "$gc_rc" -eq 0 ]; then
        printf 'NOT-REJECTED\n' >> "$gc_log"
        printf '%s\t1\n' "$gc_name" >> "$STATUS"
        return 1
    fi
    if ! grep -qF -- "$gc_token" "$gc_log"; then
        printf 'REJECTION-TOKEN-MISSING\n' >> "$gc_log"
        printf '%s\t1\n' "$gc_name" >> "$STATUS"
        return 1
    fi
    printf 'rejection-token-present\n' >> "$gc_log"
    printf '%s\t0\n' "$gc_name" >> "$STATUS"
    return 0
}

gate_control m3-negative-invalid-metalcam-2 \
    "C30E_CCTV_METAL_ENABLED must be exactly 0 or 1" \
    C30E_CCTV_METAL_ENABLED=2 METAL=1 C30E_CCTV_ENABLED=1
gate_control m3-negative-invalid-metalcam-true \
    "C30E_CCTV_METAL_ENABLED must be exactly 0 or 1" \
    C30E_CCTV_METAL_ENABLED=true METAL=1 C30E_CCTV_ENABLED=1
gate_control m3-negative-invalid-metalcam-01 \
    "C30E_CCTV_METAL_ENABLED must be exactly 0 or 1" \
    C30E_CCTV_METAL_ENABLED=01 METAL=1 C30E_CCTV_ENABLED=1
gate_control m3-negative-invalid-metalcam-trailing \
    "C30E_CCTV_METAL_ENABLED must be exactly 0 or 1" \
    "C30E_CCTV_METAL_ENABLED=1 " METAL=1 C30E_CCTV_ENABLED=1
gate_control m3-negative-invalid-cctv-2 \
    "C30E_CCTV_ENABLED must be exactly 0 or 1" \
    C30E_CCTV_ENABLED=2
gate_control m3-negative-without-cctv \
    "requires C30E_CCTV_ENABLED=1" \
    C30E_CCTV_METAL_ENABLED=1 METAL=1
gate_control m3-negative-without-metal \
    "requires METAL=1" \
    C30E_CCTV_METAL_ENABLED=1 C30E_CCTV_ENABLED=1
gate_control m3-negative-without-optin \
    "requires the explicit C30E_CCTV_METAL_ENABLED=1 Metal camera profile" \
    METAL=1 C30E_CCTV_ENABLED=1
gate_control m3-negative-metalcam-vk \
    "disable CUDA/HIP/Vulkan/XDNA" \
    C30E_CCTV_METAL_ENABLED=1 METAL=1 C30E_CCTV_ENABLED=1 VK=1
gate_control m3-negative-metalcam-cuda \
    "disable CUDA/HIP/Vulkan/XDNA" \
    C30E_CCTV_METAL_ENABLED=1 METAL=1 C30E_CCTV_ENABLED=1 CUDA=1
gate_control m3-negative-cctv-vk \
    "qualified only for the CPU-only or explicit Metal-camera qwen36 target" \
    C30E_CCTV_ENABLED=1 VK=1
gate_control m3-negative-inject-metalcam-cflags \
    "must be controlled by the Make variable, not an externally supplied compile definition" \
    C30E_CCTV_ENABLED=1 CFLAGS=-DC30E_CCTV_METAL_ENABLED=1
gate_control m3-negative-inject-cctv-cflags \
    "must be controlled by the Make variable, not an externally supplied compile definition" \
    C30E_CCTV_ENABLED=1 CFLAGS=-DC30E_CCTV_ENABLED=1
gate_control m3-negative-inject-capture-test \
    "production builds may not supply CCTV test-hook compile definitions" \
    C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_CAPTURE_TEST
gate_control m3-negative-inject-lifetime-test \
    "production builds may not supply CCTV test-hook compile definitions" \
    EXTRA_CFLAGS=-DCOLI_METAL_LIFETIME_TEST
gate_control m3-negative-inject-colibri-metal \
    "does not support externally supplied accelerated backend or qpack compile flags" \
    C30E_CCTV_ENABLED=1 EXTRA_CFLAGS=-DCOLI_METAL
gate_control m3-negative-override-cctv-cflags \
    "fixture-only compile definitions" \
    "QWEN36_CCTV_CFLAGS=-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST" \
    C30E_CCTV_ENABLED=1
gate_control m3-negative-override-qw6-cflags \
    "must be controlled by the Make variables, not an externally supplied flag channel" \
    "QWEN36_CFLAGS=-DC30E_CCTV_METAL_ENABLED=1" \
    C30E_CCTV_ENABLED=1
gate_control m3-negative-inject-cc \
    "must be controlled by the Make variables, not an externally supplied flag channel" \
    "CC=clang -DC30E_CCTV_METAL_ENABLED=1" \
    C30E_CCTV_ENABLED=1
gate_control m3-negative-inject-metalxx \
    "fixture-only compile definitions" \
    "METALXX=clang++ -DCOLI_METAL_LIFETIME_TEST" \
    $MAKE_METCAM

# ---------------------------------------------------------------------------
# 8. Build-gate placement verifier + negative mutation controls (disposable
#    Makefile copies; the committed/working tree is never mutated).
# ---------------------------------------------------------------------------
M3_VERIFIER=c/tools/verify_c30e_m3_build_gate.py
record m3-placement-verify python3 "$M3_VERIFIER" c/Makefile

MUT_TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_m3_buildgate.XXXXXX")
gate_mutation_control() {
    gmc_check=$1; gmc_token=$2; gmc_pyedit=$3
    gmc_name="mutation-$gmc_check"
    gmc_dir="$MUT_TMP/$gmc_name"
    mkdir -p "$gmc_dir"
    cp c/Makefile "$gmc_dir/Makefile"
    if ! python3 -c "$gmc_pyedit" "$gmc_dir/Makefile"; then
        printf 'mutation %s: EDIT FAILED\n' "$gmc_name"; return 1
    fi
    out=$(python3 "$M3_VERIFIER" "$gmc_dir/Makefile" 2>&1) && rc=0 || rc=$?
    printf '%s\n' "$out"
    if [ "$rc" -eq 0 ]; then
        printf 'mutation %s: NOT DETECTED\n' "$gmc_name"; return 1
    fi
    if printf '%s' "$out" | grep -q 'verifier-error'; then
        printf 'mutation %s: verifier error is not detection\n' "$gmc_name"; return 1
    fi
    failed=$(printf '%s' "$out" | grep -c '^CHECK .*: FAIL' || true)
    if [ "$failed" -ne 1 ]; then
        printf 'mutation %s: expected exactly one failed check, got %s\n' \
            "$gmc_name" "$failed"
        return 1
    fi
    if ! printf '%s' "$out" | grep -q "^CHECK $gmc_check: FAIL \[$gmc_token\]"; then
        printf 'mutation %s: wrong check/token failure\n' "$gmc_name"
        return 1
    fi
    printf 'mutation %s: detected (%s [%s])\n' "$gmc_name" "$gmc_check" "$gmc_token"
    return 0
}

record mutation-gate-declared gate_mutation_control gate-declared def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "C30E_CCTV_METAL_ENABLED ?= 0\n"
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-requires-cctv gate_mutation_control requires-cctv def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "C30E_CCTV_METAL_ENABLED=1 requires C30E_CCTV_ENABLED=1"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-REQUIRES-CCTV", 1))'
record mutation-requires-metal gate_mutation_control requires-metal def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "C30E_CCTV_METAL_ENABLED=1 requires METAL=1"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-REQUIRES-METAL", 1))'
record mutation-explicit-optin gate_mutation_control explicit-optin def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "requires the explicit C30E_CCTV_METAL_ENABLED=1 Metal camera profile"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-EXPLICIT-OPTIN", 1))'
record mutation-def-private gate_mutation_control metal-camera-def-private def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "QWEN36_CCTV_CFLAGS += -DC30E_CCTV_METAL_ENABLED=1\n"
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-injection-channel gate_mutation_control injection-metal-camera-def def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "ifneq ($(filter -DC30E_CCTV_METAL_ENABLED%,$(CFLAGS) $(EXTRA_CFLAGS)),)"
assert old in s
open(p, "w").write(s.replace(old, "# removed-injection-check", 1))'
record mutation-fingerprint gate_mutation_control fingerprint-binds-profile def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "C30E_CCTV_METAL_ENABLED=$(C30E_CCTV_METAL_ENABLED)|"
assert old in s
open(p, "w").write(s.replace(old, "", 1))'
record mutation-backend-deps gate_mutation_control backend-m1-header-deps def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = " c30e_e1_iq2_gpu_trace.h c30e_e1_iq2_result.h\n\t$(METALXX) -c backend_metal.mm"
assert old in s
open(p, "w").write(s.replace(old, "\n\t$(METALXX) -c backend_metal.mm", 1))'
record mutation-qwen36-deps gate_mutation_control qwen36-link-header-deps def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "qwen36$(EXE): qwen36.c c30e_e1_iq2_accounting.h c30e_cctv_capture.h c30e_e1_iq2_result.h c30e_e1_iq2_gpu_trace.h"
assert old in s
open(p, "w").write(s.replace(old, "qwen36$(EXE): qwen36.c", 1))'
record mutation-atomic-link gate_mutation_control atomic-link-preserved def-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "QWEN36_CCTV_LINK_OUTPUT = qwen36$(EXE).c30e-cctv-tmp"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-ATOMIC-LINK", 1))'
record mutation-shared-cflags-misplacement gate_mutation_control \
    no-shared-cflags-camera-def def-misplaced '
import sys
p = sys.argv[1]; s = open(p).read()
old = "CFLAGS   += -DCOLI_METAL\n"
assert old in s
open(p, "w").write(s.replace(old, old + "CFLAGS   += -DC30E_CCTV_METAL_ENABLED=1\n", 1))'
rm -rf "$MUT_TMP"

# ---------------------------------------------------------------------------
# 9. Preservation: the complete accepted M2R2 offline qualification campaign
#    re-run UNMODIFIED on the M3 tree (evidence redirected into this bundle).
#    Expected outcome: every qualification step passes; the M2R2-SCOPED
#    protected-path checker (whose authorized scope predates the M3
#    authorization for c/Makefile) reports exactly the authorized c/Makefile
#    change and fails; the M3 protected-path checker (section 10) covers the
#    M3 scope. The analysis below asserts precisely that — any other failed
#    step fails the analysis too.
# ---------------------------------------------------------------------------
M2R2_RERUN_EVIDENCE="$EVIDENCE/m2r2-rerun"
mkdir -p "$M2R2_RERUN_EVIDENCE"
{
    printf 'COMMAND: env C30E_M2R2_EVIDENCE_DIR=%s bounded 5400 sh c/tests/run_c30e_cctv_m2r2.sh\n' \
        "$M2R2_RERUN_EVIDENCE"
    printf 'EXPECTATION: nonzero campaign exit at the M2R2-scoped protected-path step (the authorized c/Makefile change); analyzed by m2r2-rerun-analysis\n'
} > "$EVIDENCE/m2r2-rerun-campaign.log"
m2r2_rc=0
bounded 5400 env C30E_M2R2_EVIDENCE_DIR="$M2R2_RERUN_EVIDENCE" \
    sh c/tests/run_c30e_cctv_m2r2.sh >> "$EVIDENCE/m2r2-rerun-campaign.log" 2>&1 || m2r2_rc=$?
printf 'campaign_exit_status=%s\n' "$m2r2_rc" >> "$EVIDENCE/m2r2-rerun-campaign.log"
printf 'm2r2-rerun-campaign\t%s\n' "$m2r2_rc" >> "$STATUS"

cat > "$TMP/analyze_m2r2_rerun.py" <<'PY'
"""E2.3c1-M3: analysis of the unmodified M2R2 campaign re-run on the M3
tree. Asserts the exact expected outcome: every qualification step passed;
the campaign exited nonzero at its assignment-scoped protected-path checker;
that checker reported exactly the M3-authorized scope changes (c/Makefile
must be among them, and no path outside the M3 authorized scope may appear).
"""
import os
import sys

rerun_dir, m3_baseline = sys.argv[1], sys.argv[2]

M3_SCOPE = (
    "c/Makefile",
    "c/tests/run_c30e_cctv_m3.sh",
    "c/tools/verify_c30e_m3_build_gate.py",
    "tests/check_c30e_protected_paths_m3.sh",
    "docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md",
    "docs/experiments/C30E_E2_3C1_M3_WORKING.md",
    "docs/experiments/evidence/C30E_E2_3C1_M3/",
    "docs/sessions/COLIBRI_SESSION_HANDOVER.md",
)

status_path = os.path.join(rerun_dir, "status.tsv")
if not os.path.isfile(status_path):
    print("ANALYSIS-FAIL: missing %s" % status_path)
    sys.exit(1)

steps = []
with open(status_path, "r", encoding="utf-8") as handle:
    for line in handle:
        line = line.rstrip("\n")
        if not line:
            continue
        name, _, code = line.rpartition("\t")
        steps.append((name, int(code)))

if len(steps) < 270:
    print("ANALYSIS-FAIL: only %d campaign steps recorded (expected >= 270)" % len(steps))
    sys.exit(1)

last_name, last_code = steps[-1]
if last_name != "protected-paths-check":
    print("ANALYSIS-FAIL: last recorded step is %s, expected protected-paths-check" % last_name)
    sys.exit(1)
if last_code == 0:
    print("ANALYSIS-FAIL: the M2R2-scoped protected-path checker unexpectedly passed")
    sys.exit(1)

unexpected = [(name, code) for name, code in steps[:-1] if code != 0]
if unexpected:
    print("ANALYSIS-FAIL: qualification steps failed before the scoped checker:")
    for name, code in unexpected:
        print("  %s exit=%s" % (name, code))
    sys.exit(1)

checker_log = os.path.join(rerun_dir, "protected-paths-check.log")
if not os.path.isfile(checker_log):
    print("ANALYSIS-FAIL: missing %s" % checker_log)
    sys.exit(1)
flagged = []
with open(checker_log, "r", encoding="utf-8", errors="replace") as handle:
    for line in handle:
        if line.startswith("PROTECTED PATH CHANGED: "):
            flagged.append(line[len("PROTECTED PATH CHANGED: "):].strip())
if not flagged:
    print("ANALYSIS-FAIL: the scoped checker failed without reporting a protected path change")
    sys.exit(1)
if "c/Makefile" not in flagged:
    print("ANALYSIS-FAIL: expected the authorized c/Makefile change to be reported")
    sys.exit(1)
outside = [p for p in flagged
           if not any(p == scope or p.startswith(scope) for scope in M3_SCOPE)]
if outside:
    print("ANALYSIS-FAIL: scoped checker reported paths outside the M3 authorized scope:")
    for p in outside:
        print("  %s" % p)
    sys.exit(1)

print("M2R2-RERUN-ANALYSIS: PASS")
print("  qualification steps passed: %d (all steps before the scoped checker)" % (len(steps) - 1))
print("  scoped protected-path checker: FAILED as expected (M2R2 scope predates the M3 authorization)")
print("  reported authorized changes: %s" % ", ".join(flagged))
sys.exit(0)
PY
record m2r2-rerun-analysis python3 "$TMP/analyze_m2r2_rerun.py" \
    "$M2R2_RERUN_EVIDENCE" "$M3_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 10. M3 protected-path verification against the M3 assignment baseline.
# ---------------------------------------------------------------------------
record protected-paths-m3 sh tests/check_c30e_protected_paths_m3.sh \
    "$M3_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 11. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'm3_assignment_baseline=%s\n' "$M3_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    printf 'campaign_executable_and_object_bindings:\n'
    shasum -a 256 \
        "$BUILD_TREE/c/qwen36" \
        "$BUILD_TREE/c/qwen36_c30e_cctv_observer.o" \
        "$BUILD_TREE/c/qwen36_c30e_cctv_capture.o" \
        "$BUILD_TREE/c/backend_metal.o" \
        "$BUILD_TREE/c/qwen36_qpack.o" \
        "$BUILD_TREE/c/qpack.o" \
        "$TMP/qwen36_caller.o" 2>/dev/null || true
    printf 'source_bindings:\n'
    shasum -a 256 \
        c/Makefile \
        c/tests/run_c30e_cctv_m3.sh \
        c/tools/verify_c30e_m3_build_gate.py \
        tests/check_c30e_protected_paths_m3.sh \
        c/qwen36.c \
        c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        c/backend_metal.mm c/backend_metal.h \
        c/c30e_e1_iq2_gpu_trace.h c/c30e_e1_iq2_result.h \
        c/c30e_e1_iq2_accounting.h \
        c/qwen36_qpack.c c/qpack.c \
        c/tests/run_c30e_cctv_m2.sh \
        c/tests/run_c30e_cctv_m2r1.sh \
        c/tests/run_c30e_cctv_m2r2.sh \
        c/tests/test_qwen36_cctv_metal.c \
        c/tests/test_qwen36_cctv_metal_backend_stub.c \
        c/tests/test_qwen36_cctv_typed.c \
        c/tests/test_qwen36_cctv_lifecycle.c \
        c/tools/verify_c30e_m1_trace_placement.py \
        c/tools/verify_c30e_m2_caller_placement.py \
        c/tools/verify_c30e_m2r1_caller_placement.py \
        c/tools/verify_c30e_m2r2_caller_placement.py \
        tests/check_c30e_protected_paths_m2r2.sh \
        docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md \
        docs/experiments/C30E_E2_3C1_M3_WORKING.md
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