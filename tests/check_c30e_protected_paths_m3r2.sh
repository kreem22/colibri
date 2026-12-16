#!/bin/sh
# E2.3c1-M3R2 protected-path verification.
#
# Confirms that no path outside the assignment's authorized scope differs
# from the assignment baseline. E2.3c1-M3R2 (Compiler Profile Definition
# Closure) authorizes: the production Makefile c/Makefile (the ONLY
# authorized production file — the M3-F01 residual operand-validated
# definition correction); the focused M3R2 build-qualification runner
# (c/tests/run_c30e_cctv_m3r2.sh); the new M3R2 build-gate placement verifier
# (c/tools/verify_c30e_m3r2_build_gate.py); this scoped checker; the new M3R2
# evidence (docs/experiments/evidence/C30E_E2_3C1_M3R2/*); the installation
# contract binding amendment (§0M3R2); the session handover (§48) and the M3R2
# working checkpoint document. Everything else is protected: c/qwen36.c and
# ALL other production sources (the accepted capture adapter
# c30e_cctv_capture.*, the recorder c30e_cctv_observer.*, the validator
# c30e_cctv_validator.*, the frozen schema, the M1 backend backend_metal.mm/.h
# and the private trace header c30e_e1_iq2_gpu_trace.h, the frozen E1 result
# header c30e_e1_iq2_result.h, the E1 headers/accounting, the qpack sources,
# the inference kernels), the other engines, the accepted M3/M3R1 runners,
# verifiers and checkers (run_c30e_cctv_m3.sh, verify_c30e_m3_build_gate.py,
# check_c30e_protected_paths_m3.sh, run_c30e_cctv_m3r1.sh,
# verify_c30e_m3r1_build_gate.py, check_c30e_protected_paths_m3r1.sh and the
# M3/M3R1 working documents — unmodified in M3R2; the M3R1 verifier is
# preserved byte-identical and its superseded equivalent-forms needles are
# documented in §0M3R2/§48), the accepted M0–M2R2 runner/verifier/fixture/
# stub/probe/checker files and ALL historical evidence (including the
# C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1, -M2, -M2R1, -M2R2, -M3 and -M3R1
# evidence directories) must be byte-identical to the baseline.
# Usage: check_c30e_protected_paths_m3r2.sh <baseline-rev>
set -eu
BASELINE=${1:?usage: $0 <baseline-rev>}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# Authorized scope (E2.3c1-M3R2 assignment: the operand-validated definition
# correction in c/Makefile, the focused M3R2 runner/verifier/checker, contract
# amendment, scoped evidence, working checkpoint and handover). Everything
# else is protected. Both the committed range (baseline..HEAD) and the working
# tree against the baseline are checked: a protected path may not differ in
# either.
changed=$(git diff --name-only "$BASELINE" HEAD)
worktree_changed=$(git diff --name-only "$BASELINE")
all_changed=$(printf '%s\n%s\n' "$changed" "$worktree_changed" | sort -u | grep -v '^$' || true)
if [ -z "$all_changed" ]; then
    echo "protected-paths: baseline $BASELINE unchanged (no differences)"
    exit 0
fi
bad=0
# Split on newlines only, with globbing disabled: M3R2 evidence step names
# may contain spaces and bracket characters, and a protected path must never
# be broken into fragments or rewritten by whitespace splitting or pathname
# expansion.
set -f
OLD_IFS=$IFS
IFS='
'
for path in $all_changed; do
    case "$path" in
    c/Makefile| \
    c/tests/run_c30e_cctv_m3r2.sh| \
    c/tools/verify_c30e_m3r2_build_gate.py| \
    tests/check_c30e_protected_paths_m3r2.sh| \
    docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md| \
    docs/experiments/C30E_E2_3C1_M3R2_WORKING.md| \
    docs/experiments/evidence/C30E_E2_3C1_M3R2/*| \
    docs/sessions/COLIBRI_SESSION_HANDOVER.md)
        ;;
    *)
        echo "PROTECTED PATH CHANGED: $path" >&2
        bad=1
        ;;
    esac
done
IFS=$OLD_IFS
set +f
if [ "$bad" -ne 0 ]; then
    echo "protected-paths: FAIL (changes outside the authorized scope)" >&2
    exit 1
fi
echo "protected-paths: baseline $BASELINE unchanged outside the authorized scope"