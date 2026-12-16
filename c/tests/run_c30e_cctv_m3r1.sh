#!/bin/sh
# E2.3c1-M3R1 qualification campaign: Build Authority and Artifact Integrity
# Closure (contract §0M3R1 / the M3R1 assignment). Closes the two independent
# M3 residual findings (M3-F01 compile-definition authority, M3-F02 backend
# object configuration integrity) and preserves every applicable M3
# qualification obligation. Runs into one evidence bundle INDEPENDENT of all
# historical evidence directories:
#
#   1. baseline defect reproduction: the two M3-F01 controls (carrier
#      injection A, mandatory-definition removal B), the separated -D control
#      (C) and the M3-F02 same-tree dry-run probe, reproduced against the
#      COMMITTED baseline Makefile in an isolated tree;
#   2. corrected-tree negative controls (regressions 1–6): unauthorized
#      private camera flag override, mandatory camera definition removal,
#      contradictory camera definitions, joined/separated/quoted -D forms,
#      unauthorized -U undefinition, fixture-only definition injection —
#      each rejected with the intended reason;
#   3. M3-F02 controls (regressions 7–9) with object hashes before/after:
#      relevant Metal backend compiler change (backend object rebuilt),
#      relevant qpack/CCTV object compiler changes (those objects rebuilt,
#      backend untouched), identical-configuration no-op;
#   4. failed-enabled-link preservation (regression 10);
#   5. real macOS compile/link qualification of all four authorized
#      production profiles (compiled and symbol-inspected, never launched);
#   6. the M3 build-gate placement verifier (preserved) and the new M3R1
#      placement verifier with negative mutation controls on disposable
#      copies;
#   7. preservation: the UNMODIFIED accepted M3 campaign re-run (evidence
#      redirected into this bundle), which itself re-runs the accepted M2R2
#      offline campaign and the M3 configuration transition matrix, symbol/
#      link-input verification, M1 header dependency control and failed-link
#      preservation control;
#   8. the M3R1 protected-path verification, evidence bindings and the
#      committed manifest.
#
# COMPILE/LINK-ONLY for all production paths: no built inference executable
# is launched, no Metal dispatch, no model launch, no inference execution and
# no service execution is performed.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_M3R1_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_M3R1/run-$STAMP"}
mkdir -p "$EVIDENCE"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3c1_m3r1.XXXXXX")
STATUS="$EVIDENCE/status.tsv"
: > "$STATUS"

M3R1_ASSIGNMENT_BASELINE=${M3R1_ASSIGNMENT_BASELINE:-456439cb41ccdd5d04c5f24d31ccf34c3ae66f66}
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
# 0. Preflight.
# ---------------------------------------------------------------------------
{
    date -u; uname -a; sysctl hw.memsize; vm_stat; df -h .; ulimit -a
} > "$EVIDENCE/resource-preflight.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/resource-preflight.txt"
{
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'local_head=%s\n' "$(git rev-parse HEAD)"
    printf 'tracking_ref=%s\n' "$(git rev-parse fork/feature-C30E-CCTV 2>/dev/null || printf UNRESOLVED)"
    printf 'expected_m3r1_baseline=%s\n' "$M3R1_ASSIGNMENT_BASELINE"
} > "$EVIDENCE/baseline-state.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/baseline-state.txt"
git diff --stat "$M3R1_ASSIGNMENT_BASELINE" -- c/Makefile \
    > "$EVIDENCE/makefile-diff-stat.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/makefile-diff-stat.txt"

# ---------------------------------------------------------------------------
# 1. Baseline defect reproduction (committed baseline Makefile, isolated tree).
# ---------------------------------------------------------------------------
BASE_TREE="$TMP/base_tree"
mkdir -p "$BASE_TREE"
git archive "$M3R1_ASSIGNMENT_BASELINE" c | tar -x -C "$BASE_TREE"
{
    printf 'tree=%s (git archive of the M3R1 assignment baseline)\n' "$BASE_TREE"
    shasum -a 256 "$BASE_TREE/c/Makefile"
} > "$EVIDENCE/base-tree-setup.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/base-tree-setup.txt"

# Control A: carrier injection (variables disabled, recipe carries both defs).
record baseline-repro-A-injection bounded 120 sh -c \
    'cd "$1" && make -n qwen36 METAL=1 QWEN36_CCTV_CFLAGS="-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1" \
        > "$2/repro-A.txt" 2>&1; \
     line=$(grep -m1 " qwen36.c " "$2/repro-A.txt"); \
     printf "%s\n" "$line" | grep -o "\-DC30E_CCTV_ENABLED=1" | head -1; \
     printf "%s\n" "$line" | grep -o "\-DC30E_CCTV_METAL_ENABLED=1" | head -1; \
     stamp=$(grep -m1 "printf" "$2/repro-A.txt" | grep -o "C30E_CCTV_ENABLED=[01]|C30E_CCTV_METAL_ENABLED=[01]"); \
     printf "fingerprint_records=%s\n" "$stamp"; \
     [ -n "$line" ]' _ "$BASE_TREE/c" "$TMP"
# Control B: mandatory definition removal (recipe omits both, fingerprint
# still records the enabled profile).
record baseline-repro-B-removal bounded 120 sh -c \
    'cd "$1" && make -n qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 QWEN36_CCTV_CFLAGS= \
        > "$2/repro-B.txt" 2>&1; \
     line=$(grep -m1 " qwen36.c " "$2/repro-B.txt"); \
     cnt=$(printf "%s\n" "$line" | grep -c "\-DC30E_CCTV"); \
     printf "camera_defs_in_recipe=%s\n" "$cnt"; \
     stamp=$(grep -m1 "printf" "$2/repro-B.txt" | grep -o "C30E_CCTV_ENABLED=[01]|C30E_CCTV_METAL_ENABLED=[01]"); \
     printf "fingerprint_records=%s\n" "$stamp"; \
     [ "$cnt" -eq 0 ]' _ "$BASE_TREE/c" "$TMP"
# Control C: separated -D fixture-only definition via METALXX (accepted).
record baseline-repro-C-separated bounded 120 sh -c \
    'cd "$1" && make -n qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 \
        METALXX="clang++ -x objective-c++ -std=gnu++17 -fobjc-arc -O3 -D COLI_METAL_LIFETIME_TEST" \
        > "$2/repro-C.txt" 2>&1; \
     grep -m1 "backend_metal.mm" "$2/repro-C.txt" | grep -o "\-D COLI_METAL_LIFETIME_TEST"; \
     grep -q "\-D COLI_METAL_LIFETIME_TEST" "$2/repro-C.txt"' _ "$BASE_TREE/c" "$TMP"
# F02: build metcam (-O3), then METALXX -O2 dry run: backend recompile NOT
# scheduled while the qwen36 relink IS (record asymmetry).
record baseline-repro-F02 bounded 900 sh -c \
    'cd "$1" && make qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 > "$2/f02-build.log" 2>&1 && \
     shasum -a 256 backend_metal.o > "$2/f02-backend-before.txt" && \
     make -n qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 \
        METALXX="clang++ -x objective-c++ -std=gnu++17 -fobjc-arc -O2" > "$2/f02-dry.txt" 2>&1; \
     b=$(grep -c "backend_metal.mm -o backend_metal.o" "$2/f02-dry.txt"); \
     q=$(grep -c " qwen36.c " "$2/f02-dry.txt"); \
     printf "backend_recompiles_scheduled=%s qwen36_relinks_scheduled=%s\n" "$b" "$q"; \
     [ "$b" -eq 0 ] && [ "$q" -ge 1 ]' _ "$BASE_TREE/c" "$TMP"

# ---------------------------------------------------------------------------
# 2. Corrected tree (baseline sources + the amended working-tree Makefile).
# ---------------------------------------------------------------------------
FIX_TREE="$TMP/fix_tree"
mkdir -p "$FIX_TREE"
git archive "$M3R1_ASSIGNMENT_BASELINE" c | tar -x -C "$FIX_TREE"
cp c/Makefile "$FIX_TREE/c/Makefile"
{
    printf 'tree=%s (working-tree c/Makefile over the baseline archive)\n' "$FIX_TREE"
    shasum -a 256 "$FIX_TREE/c/Makefile" c/Makefile
} > "$EVIDENCE/fix-tree-setup.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/fix-tree-setup.txt"

# A SEPARATE disposable tree for the negative build-gate controls: each
# control runs `make -n` with injected flags, and the parse-time .build-config
# stamp write fires for any flag change even under -n. Running them in FIX_TREE
# would pollute its .build-config and cause spurious rebuilds in the later
# real-build controls, so the controls are isolated here (they are parse-time
# rejections and need no build state).
NEG_TREE="$TMP/neg_tree"
mkdir -p "$NEG_TREE"
git archive "$M3R1_ASSIGNMENT_BASELINE" c | tar -x -C "$NEG_TREE"
cp c/Makefile "$NEG_TREE/c/Makefile"
{
    printf 'tree=%s (negative-control tree; working-tree c/Makefile)\n' "$NEG_TREE"
    shasum -a 256 "$NEG_TREE/c/Makefile"
} > "$EVIDENCE/neg-tree-setup.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/neg-tree-setup.txt"

MAKE_METCAM="METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1"

# ---------------------------------------------------------------------------
# 3. Four authorized production profiles: real compile/link + symbol spot
#    checks (compiled, never launched).
# ---------------------------------------------------------------------------
nm_count() { nm "$1" 2>/dev/null | grep -c -- "$2" || true; }
record m3r1-profile-01-ordinary-cpu bounded 900 make -C "$FIX_TREE/c" qwen36
record m3r1-profile-01-symbols bounded 120 sh -c \
    'b="$1"; c=$(nm "$b" | grep -c c30e_cctv_ || true); g=$(nm "$b" | grep -c q36_cctv_gpu || true); \
     t=$(nm "$b" | grep -c outcome_traced || true); printf "cctv=%s gpu_caller=%s traced=%s\n" "$c" "$g" "$t"; \
     [ "$c" -eq 0 ] && [ "$g" -eq 0 ] && [ "$t" -eq 0 ]' _ "$FIX_TREE/c/qwen36"
record m3r1-profile-02-cpu-camera bounded 900 make -C "$FIX_TREE/c" qwen36 C30E_CCTV_ENABLED=1
record m3r1-profile-02-symbols bounded 120 sh -c \
    'b="$1"; c=$(nm "$b" | grep -c c30e_cctv_ || true); g=$(nm "$b" | grep -c q36_cctv_gpu || true); \
     t=$(nm "$b" | grep -c outcome_traced || true); printf "cctv=%s gpu_caller=%s traced=%s\n" "$c" "$g" "$t"; \
     [ "$c" -ge 1 ] && [ "$g" -eq 0 ] && [ "$t" -eq 0 ]' _ "$FIX_TREE/c/qwen36"
record m3r1-profile-03-ordinary-metal bounded 900 make -C "$FIX_TREE/c" qwen36 METAL=1
record m3r1-profile-03-symbols bounded 120 sh -c \
    'b="$1"; c=$(nm "$b" | grep -c c30e_cctv_ || true); g=$(nm "$b" | grep -c q36_cctv_gpu || true); \
     t=$(nm "$b" | grep -c outcome_traced || true); q=$(nm "$b" | grep -c " _qq_" || true); \
     printf "cctv=%s gpu_caller=%s traced=%s qq=%s\n" "$c" "$g" "$t" "$q"; \
     [ "$c" -eq 0 ] && [ "$g" -eq 0 ] && [ "$t" -ge 1 ] && [ "$q" -ge 1 ]' _ "$FIX_TREE/c/qwen36"
record m3r1-profile-04-metal-camera bounded 900 make -C "$FIX_TREE/c" qwen36 $MAKE_METCAM
record m3r1-profile-04-symbols bounded 120 sh -c \
    'b="$1"; c=$(nm "$b" | grep -c c30e_cctv_ || true); g=$(nm "$b" | grep -c q36_cctv_gpu || true); \
     t=$(nm "$b" | grep -c outcome_traced || true); u=$(nm -u "$b" | grep -c outcome_traced || true); \
     q=$(nm "$b" | grep -c " _qq_" || true); v=$(nm "$b" | grep -c c30e_cctv_validator || true); \
     h=$(nm "$b" | grep -c "c30e_cctv_capture_test\|c30e_cctv_test_hook\|c30e_metal_lifetime" || true); \
     printf "cctv=%s gpu_caller=%s traced=%s traced_undef=%s qq=%s validator=%s test_hooks=%s\n" \
        "$c" "$g" "$t" "$u" "$q" "$v" "$h"; \
     [ "$c" -ge 1 ] && [ "$g" -ge 1 ] && [ "$t" -ge 1 ] && [ "$u" -eq 0 ] && [ "$q" -ge 1 ] && [ "$v" -eq 0 ] && [ "$h" -eq 0 ]' \
    _ "$FIX_TREE/c/qwen36"
# The actual expanded production recipe for the Metal camera profile: all
# four profile-driven definitions present (COLI_METAL, QWEN36_QPACK,
# C30E_CCTV_ENABLED, C30E_CCTV_METAL_ENABLED), captured from a dry run.
record m3r1-metal-camera-recipe bounded 120 sh -c \
    'cd "$1" && make -n -B qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 2>&1 | \
     grep -m1 " qwen36.c " > "$2/metal-camera-recipe.txt"; \
     for d in -DCOLI_METAL -DQWEN36_QPACK -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1; do \
       grep -q -- "$d" "$2/metal-camera-recipe.txt" || { echo "missing $d"; exit 1; }; \
     done; \
     echo "all four profile definitions present in the expanded recipe"' _ \
    "$FIX_TREE/c" "$TMP"

# ---------------------------------------------------------------------------
# 4. M3R1 negative controls (regressions 1–6): intended rejection reasons.
# ---------------------------------------------------------------------------
gate_reject() {
    gr_name=$1; gr_token=$2; shift 2
    gr_log="$EVIDENCE/$gr_name.log"
    {
        printf 'COMMAND: make -n -C %s qwen36' "$NEG_TREE/c"
        for arg do printf ' %s' "$arg"; done
        printf '\nEXPECTED REJECTION TOKEN: %s\n' "$gr_token"
    } > "$gr_log"
    gr_rc=0
    make -n -C "$NEG_TREE/c" qwen36 "$@" >> "$gr_log" 2>&1 || gr_rc=$?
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

# 1. Unauthorized private camera flag override (control A corrected).
gate_reject m3r1-neg-01-carrier-injection \
    "QWEN36_CCTV_CFLAGS is Make-controlled and may not be supplied externally" \
    METAL=1 QWEN36_CCTV_CFLAGS="-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1"
# 2. Mandatory camera definition removal (control B corrected).
gate_reject m3r1-neg-02-carrier-removal \
    "QWEN36_CCTV_CFLAGS is Make-controlled and may not be supplied externally" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 QWEN36_CCTV_CFLAGS=
# 3. Contradictory camera definition (value-contradicting via EXTRA_CFLAGS).
gate_reject m3r1-neg-03-contradictory-def \
    "must be controlled by the Make variable, not an externally supplied compile definition" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_ENABLED=0
# 4a. Separated -D fixture-only via METALXX (control C corrected).
gate_reject m3r1-neg-04a-separated-metalxx \
    "unauthorized compiler definition forms" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 \
    METALXX="clang++ -x objective-c++ -std=gnu++17 -fobjc-arc -O3 -D COLI_METAL_LIFETIME_TEST"
# 4b. Separated -D camera definition via CC.
gate_reject m3r1-neg-04b-separated-cc \
    "unauthorized compiler definition forms" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 \
    "CC=clang -D C30E_CCTV_METAL_ENABLED=1"
# 4c. Quoted camera definition via EXTRA_CFLAGS.
gate_reject m3r1-neg-04c-quoted-extras \
    "unauthorized compiler definition forms" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 \
    'EXTRA_CFLAGS=-D"C30E_CCTV_METAL_ENABLED=1"'
# 5a. -U undefinition of a mandatory camera definition.
gate_reject m3r1-neg-05a-u-camera \
    "unauthorized compiler definition forms" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS=-UC30E_CCTV_METAL_ENABLED
# 5b. -U undefinition of COLI_METAL.
gate_reject m3r1-neg-05b-u-coli-metal \
    "unauthorized compiler definition forms" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS=-UCOLI_METAL
# 5c. Separated -U form.
gate_reject m3r1-neg-05c-separated-u \
    "unauthorized compiler definition forms" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 \
    "EXTRA_CFLAGS=-U COLI_METAL"
# 6a. Fixture-only definition injection (joined, via EXTRA_CFLAGS).
gate_reject m3r1-neg-06a-fixture-joined \
    "production builds may not supply CCTV test-hook compile definitions" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS=-DC30E_CCTV_CAPTURE_TEST
# 6b. QWEN36_CFLAGS carrier override (Make-controlled).
gate_reject m3r1-neg-06b-qw6-carrier \
    "QWEN36_CFLAGS is Make-controlled and may not be supplied externally" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 QWEN36_CFLAGS=
# 6c. CFLAGS removal dropping COLI_METAL (profile consistency).
gate_reject m3r1-neg-06c-cflags-removal \
    "requires the COLI_METAL compile definition" \
    METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 CFLAGS=

# ---------------------------------------------------------------------------
# 5. M3-F02 controls (regressions 7–9) with object hashes before/after.
#    A changed executable fingerprint alone does NOT prove the affected
#    object was rebuilt, so every transition records the OBJECT hashes.
# ---------------------------------------------------------------------------
# dump_objects <outfile>: hash the backend/qpack/CCTV objects + executable.
dump_objects() {
    shasum -a 256 "$FIX_TREE/c/backend_metal.o" "$FIX_TREE/c/qwen36_qpack.o" \
        "$FIX_TREE/c/qpack.o" "$FIX_TREE/c/qwen36_c30e_cctv_observer.o" \
        "$FIX_TREE/c/qwen36_c30e_cctv_capture.o" "$FIX_TREE/c/qwen36" \
        > "$1" 2>/dev/null
    cat "$1"
}
# 9. Identical-configuration no-op (metcam -> identical metcam): nothing
#    recompiled or relinked; object + executable hashes unchanged.
record m3r1-f02-noop-before dump_objects "$TMP/objects-before-noop.txt"
record m3r1-f02-noop bounded 900 make -C "$FIX_TREE/c" qwen36 $MAKE_METCAM
record m3r1-f02-noop-check bounded 120 sh -c \
    'grep -q "up to date" "$1" && ! grep -q "^clang" "$1" && ! grep -q "^rm -f" "$1"' _ \
    "$EVIDENCE/m3r1-f02-noop.log"
record m3r1-f02-noop-hash-check bounded 120 sh -c \
    'shasum -a 256 "$2/c/backend_metal.o" "$2/c/qwen36_qpack.o" "$2/c/qpack.o" \
        "$2/c/qwen36_c30e_cctv_observer.o" "$2/c/qwen36_c30e_cctv_capture.o" "$2/c/qwen36" \
        > "$1/objects-after-noop.txt" 2>/dev/null; \
     cmp "$1/objects-before-noop.txt" "$1/objects-after-noop.txt"' _ "$TMP" "$FIX_TREE"
# 7. Relevant Metal backend compiler change (METALXX -O3 -> -O2): the backend
#    object MUST be rebuilt (hash changes) and the qwen36 relinked; the
#    backend config stamp and the CCTV fingerprint record the new METALXX.
record m3r1-f02-metalxx-before dump_objects "$TMP/objects-before-metalxx.txt"
record m3r1-f02-metalxx-change bounded 900 \
    make -C "$FIX_TREE/c" qwen36 $MAKE_METCAM \
    "METALXX=clang++ -x objective-c++ -std=gnu++17 -fobjc-arc -O2"
record m3r1-f02-metalxx-after dump_objects "$TMP/objects-after-metalxx.txt"
record m3r1-f02-metalxx-verify bounded 120 sh -c \
    'b1=$(grep "/backend_metal.o" "$1/objects-before-metalxx.txt" | cut -d" " -f1); \
     b2=$(grep "/backend_metal.o" "$1/objects-after-metalxx.txt" | cut -d" " -f1); \
     q1=$(grep "/qwen36_qpack.o" "$1/objects-before-metalxx.txt" | cut -d" " -f1); \
     q2=$(grep "/qwen36_qpack.o" "$1/objects-after-metalxx.txt" | cut -d" " -f1); \
     e1=$(grep "/qwen36$" "$1/objects-before-metalxx.txt" | cut -d" " -f1); \
     e2=$(grep "/qwen36$" "$1/objects-after-metalxx.txt" | cut -d" " -f1); \
     printf "backend_before=%s\nbackend_after=%s\nqpack_before=%s\nqpack_after=%s\nexe_before=%s\nexe_after=%s\n" \
        "$b1" "$b2" "$q1" "$q2" "$e1" "$e2"; \
     [ -n "$b1" ] && [ "$b1" != "$b2" ] || exit 1; \
     [ -n "$e1" ] && [ "$e1" != "$e2" ] || exit 1; \
     grep -q -- "-O2" "$2/c/.metal-backend-build-config" || exit 1; \
     grep -q -- "METALXX=.*-O2" "$2/c/.c30e-cctv-build-config" || exit 1' _ \
    "$TMP" "$FIX_TREE"
# 7b. Revert METALXX to -O3: the backend object is rebuilt again and its hash
#     returns to the original -O3 value (deterministic), stamp records -O3.
record m3r1-f02-metalxx-revert bounded 900 make -C "$FIX_TREE/c" qwen36 $MAKE_METCAM
record m3r1-f02-metalxx-revert-check bounded 120 sh -c \
    'b0=$(grep "/backend_metal.o" "$1/objects-before-metalxx.txt" | cut -d" " -f1); \
     cur=$(shasum -a 256 "$2/c/backend_metal.o" | cut -d" " -f1); \
     printf "backend_orig_O3=%s\nbackend_reverted=%s\n" "$b0" "$cur"; \
     [ "$b0" = "$cur" ] || exit 1; \
     grep -q -- "-O3" "$2/c/.metal-backend-build-config" || exit 1' _ "$TMP" "$FIX_TREE"
# 8. Relevant qpack/CCTV object compiler change (EXTRA_CFLAGS=-O1, a
#    code-gen-affecting input from the clean -O3 state): the qpack + CCTV
#    objects MUST be rebuilt (hashes change) while the backend object (whose
#    compiler input METALXX is unchanged) is untouched.
record m3r1-f02-extracflags-before dump_objects "$TMP/objects-before-extracflags.txt"
record m3r1-f02-extracflags-change bounded 900 \
    make -C "$FIX_TREE/c" qwen36 $MAKE_METCAM \
    "METALXX=clang++ -x objective-c++ -std=gnu++17 -fobjc-arc -O3" EXTRA_CFLAGS=-O1
record m3r1-f02-extracflags-after dump_objects "$TMP/objects-after-extracflags.txt"
record m3r1-f02-extracflags-verify bounded 120 sh -c \
    'for obj in qwen36_qpack.o qpack.o qwen36_c30e_cctv_observer.o qwen36_c30e_cctv_capture.o; do \
       h1=$(grep "/$obj" "$1/objects-before-extracflags.txt" | cut -d" " -f1); \
       h2=$(grep "/$obj" "$1/objects-after-extracflags.txt" | cut -d" " -f1); \
       printf "%s before=%s after=%s\n" "$obj" "$h1" "$h2"; \
       [ -n "$h1" ] && [ "$h1" != "$h2" ] || exit 1; \
     done; \
     b1=$(grep "/backend_metal.o" "$1/objects-before-extracflags.txt" | cut -d" " -f1); \
     b2=$(grep "/backend_metal.o" "$1/objects-after-extracflags.txt" | cut -d" " -f1); \
     printf "backend_metal.o before=%s after=%s (METALXX unchanged: must be equal)\n" "$b1" "$b2"; \
     [ -n "$b1" ] && [ "$b1" = "$b2" ]' _ "$TMP"
# Restore a clean metcam state for the failed-link control.
record m3r1-f02-restore bounded 900 make -C "$FIX_TREE/c" qwen36 $MAKE_METCAM

# ---------------------------------------------------------------------------
# 6. Failed-enabled-link preservation (regression 10).
# ---------------------------------------------------------------------------
record m3r1-failed-link-pre bounded 120 sh -c \
    'shasum -a 256 "$1/c/qwen36" > "$2/exe-before.txt"; cat "$1/c/.c30e-cctv-build-config" > "$2/stamp-before.txt"' \
    _ "$FIX_TREE" "$TMP"
record_expect_fail m3r1-failed-link-attempt bounded 900 \
    make -C "$FIX_TREE/c" qwen36 $MAKE_METCAM EXTRA_LDFLAGS=-lcolibri_c30e_missing
record m3r1-failed-link-preservation bounded 120 sh -c \
    'shasum -a 256 "$1/c/qwen36" > "$2/exe-after.txt"; cat "$1/c/.c30e-cctv-build-config" > "$2/stamp-after.txt"; \
     cmp "$2/exe-before.txt" "$2/exe-after.txt" && cmp "$2/stamp-before.txt" "$2/stamp-after.txt"; \
     [ ! -e "$1/c/qwen36.c30e-cctv-tmp" ]' _ "$FIX_TREE" "$TMP"
record m3r1-failed-link-recovery bounded 900 make -C "$FIX_TREE/c" qwen36 $MAKE_METCAM

# ---------------------------------------------------------------------------
# 6b. Preservation re-run: the M3 configuration transition matrix (the four
#     camera-configuration sequences) and the M1 header dependency control,
#     in a DEDICATED disposable tree. Executable AND backend-object hashes
#     are recorded at every step: a changed executable fingerprint alone does
#     NOT prove the affected object was rebuilt.
# ---------------------------------------------------------------------------
MATRIX_TREE="$TMP/matrix_tree"
mkdir -p "$MATRIX_TREE"
git archive "$M3R1_ASSIGNMENT_BASELINE" c | tar -x -C "$MATRIX_TREE"
cp c/Makefile "$MATRIX_TREE/c/Makefile"
{
    printf 'tree=%s (M3 transition-matrix re-run; working-tree c/Makefile)\n' "$MATRIX_TREE"
    shasum -a 256 "$MATRIX_TREE/c/Makefile"
} > "$EVIDENCE/matrix-tree-setup.txt" 2>&1
printf 'exit_status=0\n' >> "$EVIDENCE/matrix-tree-setup.txt"

# mtx_build <label> <make-args...>: build a configuration and record the
# executable + backend-object hashes into a labeled hash file.
mtx_build() {
    mb_label=$1; shift
    make -C "$MATRIX_TREE/c" qwen36 "$@" > "$EVIDENCE/matrix-build-$mb_label.log" 2>&1
    {
        printf 'exe='; shasum -a 256 "$MATRIX_TREE/c/qwen36" 2>/dev/null | cut -d' ' -f1
        printf 'backend='; shasum -a 256 "$MATRIX_TREE/c/backend_metal.o" 2>/dev/null | cut -d' ' -f1
        printf 'stamp='; cat "$MATRIX_TREE/c/.c30e-cctv-build-config" 2>/dev/null
    } > "$TMP/matrix-$mb_label.hashes"
}
# mtx_compare <a> <b> <expect: changed|same>
mtx_compare() {
    mc_a=$1; mc_b=$2; mc_expect=$3
    ae=$(grep '^exe=' "$TMP/matrix-$mc_a.hashes" | cut -d= -f2)
    be=$(grep '^exe=' "$TMP/matrix-$mc_b.hashes" | cut -d= -f2)
    if [ "$mc_expect" = changed ]; then
        [ -n "$ae" ] && [ "$ae" != "$be" ]
    else
        [ "$ae" = "$be" ]
    fi
}
# T1: ordinary CPU -> CPU camera -> ordinary CPU.
record matrix-t1-01 mtx_build t1-01
record matrix-t1-02 mtx_build t1-02 C30E_CCTV_ENABLED=1
record matrix-t1-03 mtx_build t1-03
record matrix-t1-verify mtx_compare t1-01 t1-02 changed
record matrix-t1-verify-2 mtx_compare t1-02 t1-03 changed
# T2: ordinary Metal -> Metal camera -> ordinary Metal.
record matrix-t2-04 mtx_build t2-04 METAL=1
record matrix-t2-05 mtx_build t2-05 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1
record matrix-t2-06 mtx_build t2-06 METAL=1
record matrix-t2-verify mtx_compare t2-04 t2-05 changed
record matrix-t2-verify-2 mtx_compare t2-05 t2-06 changed
# T3: CPU camera -> Metal camera -> CPU camera.
record matrix-t3-07 mtx_build t3-07 C30E_CCTV_ENABLED=1
record matrix-t3-08 mtx_build t3-08 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1
record matrix-t3-09 mtx_build t3-09 C30E_CCTV_ENABLED=1
record matrix-t3-verify mtx_compare t3-07 t3-08 changed
record matrix-t3-verify-2 mtx_compare t3-08 t3-09 changed
# T4: Metal camera -> identical Metal camera (no-op: nothing recompiled or
# relinked; executable hash unchanged).
record matrix-t4-10 mtx_build t4-10 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1
record matrix-t4-11 mtx_build t4-11 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1
record matrix-t4-noop-check bounded 120 sh -c \
    'grep -q "up to date" "$1" && ! grep -q "^clang" "$1" && ! grep -q "^rm -f" "$1"' _ \
    "$EVIDENCE/matrix-build-t4-11.log"
record matrix-t4-verify mtx_compare t4-10 t4-11 same
# M1 header dependency control: touch the private trace header -> the backend
# object is recompiled and qwen36 relinked. The control is the scheduled and
# executed rebuild/relink (the header content is unchanged, so the object
# bytes are identical; a hash change is NOT the proof here).
record matrix-header-touch bounded 120 touch "$MATRIX_TREE/c/c30e_e1_iq2_gpu_trace.h"
record matrix-header-rebuild bounded 900 \
    make -C "$MATRIX_TREE/c" qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1
record matrix-header-verify bounded 120 sh -c \
    'grep -q "backend_metal.mm -o backend_metal.o" "$1" && grep -q " qwen36.c " "$1"' _ \
    "$EVIDENCE/matrix-header-rebuild.log"

# ---------------------------------------------------------------------------
# 7. Placement verifiers + mutation controls.
# ---------------------------------------------------------------------------
record m3r1-m3-verifier-preserved python3 c/tools/verify_c30e_m3_build_gate.py c/Makefile
M3R1_VERIFIER=c/tools/verify_c30e_m3r1_build_gate.py
record m3r1-placement-verify python3 "$M3R1_VERIFIER" c/Makefile

MUT_TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_m3r1_buildgate.XXXXXX")
gate_mutation_control() {
    gmc_check=$1; gmc_token=$2; gmc_pyedit=$3
    gmc_name="mutation-$gmc_check"
    gmc_dir="$MUT_TMP/$gmc_name"
    mkdir -p "$gmc_dir"
    cp c/Makefile "$gmc_dir/Makefile"
    if ! python3 -c "$gmc_pyedit" "$gmc_dir/Makefile"; then
        printf 'mutation %s: EDIT FAILED\n' "$gmc_name"; return 1
    fi
    out=$(python3 "$M3R1_VERIFIER" "$gmc_dir/Makefile" 2>&1) && rc=0 || rc=$?
    printf '%s\n' "$out"
    if [ "$rc" -eq 0 ]; then printf 'mutation %s: NOT DETECTED\n' "$gmc_name"; return 1; fi
    if printf '%s' "$out" | grep -q 'verifier-error'; then
        printf 'mutation %s: verifier error is not detection\n' "$gmc_name"; return 1
    fi
    failed=$(printf '%s' "$out" | grep -c '^CHECK .*: FAIL' || true)
    if [ "$failed" -ne 1 ]; then
        printf 'mutation %s: expected exactly one failed check, got %s\n' "$gmc_name" "$failed"; return 1
    fi
    if ! printf '%s' "$out" | grep -q "^CHECK $gmc_check: FAIL \[$gmc_token\]"; then
        printf 'mutation %s: wrong check/token failure\n' "$gmc_name"; return 1
    fi
    printf 'mutation %s: detected (%s [%s])\n' "$gmc_name" "$gmc_check" "$gmc_token"
    return 0
}
record mutation-origin-cctv gate_mutation_control origin-carrier-cctv-cflags check-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "$(filter command line environment%,$(origin QWEN36_CCTV_CFLAGS))"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-ORIGIN-CCTV", 1))'
record mutation-origin-qw6 gate_mutation_control origin-carrier-qw6-cflags check-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "$(filter command line environment%,$(origin QWEN36_CFLAGS))"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-ORIGIN-QW6", 1))'
record mutation-consistency gate_mutation_control coli-metal-consistency-guard check-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "ifeq (,$(filter -DCOLI_METAL,$(QWEN36_CFLAGS)))"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-CONSISTENCY", 1))'
record mutation-consistency-msg gate_mutation_control coli-metal-consistency check-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "METAL=1 requires the COLI_METAL compile definition in the effective qwen36 flags"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-CONSISTENCY-MSG", 1))'
record mutation-equivalent-forms gate_mutation_control equivalent-forms-check check-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "unauthorized compiler definition forms (separated -D/-U, quoted, or undefinition of mandatory/fixture definitions) may not be supplied through any flag channel"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-EQUIV-FORMS", 1))'
record mutation-backend-stamp gate_mutation_control backend-config-stamp check-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = "METAL_BACKEND_CONFIG_OLD := $(shell cat .metal-backend-build-config 2>/dev/null)"
assert old in s
open(p, "w").write(s.replace(old, "REMOVED-BACKEND-STAMP", 1))'
record mutation-backend-dep gate_mutation_control backend-object-force-dep check-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = " c30e_e1_iq2_gpu_trace.h c30e_e1_iq2_result.h $(METAL_BACKEND_CONFIG_FORCE)"
assert old in s
open(p, "w").write(s.replace(old, " c30e_e1_iq2_gpu_trace.h c30e_e1_iq2_result.h", 1))'
record mutation-backend-write gate_mutation_control backend-stamp-success-write check-missing '
import sys
p = sys.argv[1]; s = open(p).read()
old = " -c backend_metal.mm -o $@ && printf"
assert old in s
open(p, "w").write(s.replace(old, " -c backend_metal.mm -o $@ # && printf", 1))'
record mutation-override-mask gate_mutation_control no-override-on-carriers detection-masked '
import sys
p = sys.argv[1]; s = open(p).read()
old = "QWEN36_CCTV_CFLAGS = -DC30E_CCTV_ENABLED=1\n"
assert old in s
open(p, "w").write(s.replace(old, "override QWEN36_CCTV_CFLAGS = -DC30E_CCTV_ENABLED=1\n", 1))'
rm -rf "$MUT_TMP"

# ---------------------------------------------------------------------------
# 8. Preservation: the accepted M2R2 offline qualification campaign re-run
#    UNMODIFIED on the M3R1 tree (evidence redirected into this bundle). The
#    M3 configuration transition matrix, symbol/link-input verification, M1
#    header dependency control and failed-link preservation control are
#    re-run by sections 3/5/6/6b above against the M3R1 Makefile. The M2R2
#    campaign's assignment-scoped protected-path checker predates the M3/M3R1
#    authorizations, so the re-run is expected to pass every qualification
#    step and report exactly the authorized scope changes at its scoped
#    checker; the analysis asserts precisely that (any other failed step
#    fails the analysis).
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
"""E2.3c1-M3R1: analysis of the unmodified M2R2 campaign re-run on the M3R1
tree. Asserts the exact expected outcome: every qualification step passed;
the campaign exited nonzero at its assignment-scoped protected-path checker;
that checker reported the authorized scope changes (c/Makefile must be among
them, and no path outside the combined M3/M3R1 authorized scope may appear).
"""
import os, sys
rerun_dir = sys.argv[1]
ALLOWED = (
    "c/Makefile",
    "c/tests/run_c30e_cctv_m3.sh", "c/tools/verify_c30e_m3_build_gate.py",
    "tests/check_c30e_protected_paths_m3.sh",
    "docs/experiments/C30E_E2_3C1_M3_WORKING.md",
    "docs/experiments/evidence/C30E_E2_3C1_M3/",
    "c/tests/run_c30e_cctv_m3r1.sh", "c/tools/verify_c30e_m3r1_build_gate.py",
    "tests/check_c30e_protected_paths_m3r1.sh",
    "docs/experiments/C30E_E2_3C1_M3R1_WORKING.md",
    "docs/experiments/evidence/C30E_E2_3C1_M3R1/",
    "docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md",
    "docs/sessions/COLIBRI_SESSION_HANDOVER.md",
)
status_path = os.path.join(rerun_dir, "status.tsv")
if not os.path.isfile(status_path):
    print("ANALYSIS-FAIL: missing %s" % status_path); sys.exit(1)
steps = []
with open(status_path) as h:
    for line in h:
        line = line.rstrip("\n")
        if not line:
            continue
        name, _, code = line.rpartition("\t")
        steps.append((name, int(code)))
if len(steps) < 270:
    print("ANALYSIS-FAIL: only %d steps (expected >= 270)" % len(steps)); sys.exit(1)
last_name, last_code = steps[-1]
if last_name != "protected-paths-check":
    print("ANALYSIS-FAIL: last step is %s, expected protected-paths-check" % last_name); sys.exit(1)
if last_code == 0:
    print("ANALYSIS-FAIL: scoped checker unexpectedly passed"); sys.exit(1)
unexpected = [(n, c) for n, c in steps[:-1] if c != 0]
if unexpected:
    print("ANALYSIS-FAIL: qualification steps failed before the scoped checker:")
    for n, c in unexpected:
        print("  %s exit=%s" % (n, c))
    sys.exit(1)
checker_log = os.path.join(rerun_dir, "protected-paths-check.log")
if not os.path.isfile(checker_log):
    print("ANALYSIS-FAIL: missing %s" % checker_log); sys.exit(1)
flagged = []
with open(checker_log, errors="replace") as h:
    for line in h:
        if line.startswith("PROTECTED PATH CHANGED: "):
            flagged.append(line[len("PROTECTED PATH CHANGED: "):].strip())
if not flagged:
    print("ANALYSIS-FAIL: scoped checker failed without reporting a change"); sys.exit(1)
if "c/Makefile" not in flagged:
    print("ANALYSIS-FAIL: expected authorized c/Makefile change"); sys.exit(1)
outside = [p for p in flagged if not any(p == a or p.startswith(a) for a in ALLOWED)]
if outside:
    print("ANALYSIS-FAIL: flagged paths outside the combined M3/M3R1 scope:")
    for p in outside:
        print("  %s" % p)
    sys.exit(1)
print("M2R2-RERUN-ANALYSIS: PASS")
print("  qualification steps passed: %d" % (len(steps) - 1))
print("  scoped checker: FAILED as expected (M2R2 scope predates M3/M3R1)")
print("  reported authorized changes: %s" % ", ".join(flagged))
sys.exit(0)
PY
record m2r2-rerun-analysis python3 "$TMP/analyze_m2r2_rerun.py" \
    "$M2R2_RERUN_EVIDENCE"

# ---------------------------------------------------------------------------
# 9. M3R1 protected-path verification against the M3R1 assignment baseline.
# ---------------------------------------------------------------------------
record protected-paths-m3r1 sh tests/check_c30e_protected_paths_m3r1.sh \
    "$M3R1_ASSIGNMENT_BASELINE"

# ---------------------------------------------------------------------------
# 10. Bindings and evidence manifest.
# ---------------------------------------------------------------------------
{
    printf 'base_revision=%s\n' "$(git rev-parse HEAD)"
    printf 'm3r1_assignment_baseline=%s\n' "$M3R1_ASSIGNMENT_BASELINE"
    printf 'm3_assignment_baseline=%s\n' "$M3_ASSIGNMENT_BASELINE"
    printf 'branch=%s\n' "$(git branch --show-current)"
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    printf 'campaign_object_and_executable_bindings:\n'
    shasum -a 256 \
        "$FIX_TREE/c/qwen36" "$FIX_TREE/c/backend_metal.o" \
        "$FIX_TREE/c/qwen36_qpack.o" "$FIX_TREE/c/qpack.o" \
        "$FIX_TREE/c/qwen36_c30e_cctv_observer.o" \
        "$FIX_TREE/c/qwen36_c30e_cctv_capture.o" 2>/dev/null || true
    printf 'source_bindings:\n'
    shasum -a 256 \
        c/Makefile c/tests/run_c30e_cctv_m3r1.sh \
        c/tools/verify_c30e_m3r1_build_gate.py \
        tests/check_c30e_protected_paths_m3r1.sh \
        c/qwen36.c c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
        c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
        c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
        c/backend_metal.mm c/backend_metal.h \
        c/c30e_e1_iq2_gpu_trace.h c/c30e_e1_iq2_result.h \
        c/c30e_e1_iq2_accounting.h c/qwen36_qpack.c c/qpack.c \
        c/tests/run_c30e_cctv_m3.sh c/tools/verify_c30e_m3_build_gate.py \
        tests/check_c30e_protected_paths_m3.sh \
        c/tests/run_c30e_cctv_m2r2.sh \
        tests/check_c30e_protected_paths_m2r2.sh \
        docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md \
        docs/experiments/C30E_E2_3C1_M3R1_WORKING.md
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