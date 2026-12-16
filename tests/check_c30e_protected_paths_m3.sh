#!/bin/sh
# E2.3c1-M3 protected-path verification.
#
# Confirms that no path outside the assignment's authorized scope differs
# from the assignment baseline. E2.3c1-M3 (Metal Camera Production Build
# Gate) authorizes: the production Makefile c/Makefile (previously protected;
# explicitly authorized by the M3 assignment — the ONLY authorized production
# file); the focused M3 build-qualification runner (c/tests/
# run_c30e_cctv_m3.sh); the new M3 build-gate placement verifier
# (c/tools/verify_c30e_m3_build_gate.py); this scoped checker; the new M3
# evidence (docs/experiments/evidence/C30E_E2_3C1_M3/*); the installation
# contract binding amendment; the session handover and the M3 working
# checkpoint document. Everything else is protected: qwen36.c and ALL other
# production sources (the accepted capture adapter c30e_cctv_capture.*, the
# recorder c30e_cctv_observer.*, the validator c30e_cctv_validator.*, the
# frozen schema, the M1 backend backend_metal.mm/.h and the private trace
# header c30e_e1_iq2_gpu_trace.h, the frozen E1 result header
# c30e_e1_iq2_result.h, the E1 headers/accounting, the qpack sources, the
# inference kernels), the other engines, the accepted M0-M2R2 runner/verifier/
# fixture/stub/probe/checker files (unmodified in M3) and ALL historical
# evidence (including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1, -M2,
# -M2R1 and -M2R2 evidence directories) must be byte-identical to the
# baseline.
# Usage: check_c30e_protected_paths_m3.sh <baseline-rev>
set -eu
BASELINE=${1:?usage: $0 <baseline-rev>}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# Authorized scope (E2.3c1-M3 assignment: the build-gate amendment in
# c/Makefile, the focused M3 runner/verifier/checker, contract amendment,
# scoped evidence, working checkpoint and handover). Everything else is
# protected. Both the committed range (baseline..HEAD) and the working tree
# against the baseline are checked: a protected path may not differ in
# either.
changed=$(git diff --name-only "$BASELINE" HEAD)
worktree_changed=$(git diff --name-only "$BASELINE")
all_changed=$(printf '%s\n%s\n' "$changed" "$worktree_changed" | sort -u | grep -v '^$' || true)
if [ -z "$all_changed" ]; then
    echo "protected-paths: baseline $BASELINE unchanged (no differences)"
    exit 0
fi
bad=0
# Split on newlines only, with globbing disabled: M3 evidence step names
# may contain spaces and bracket characters (the invalid opt-in values "1 "
# and " 1"), and a protected path must never be broken into fragments or
# rewritten by whitespace splitting or pathname expansion.
set -f
OLD_IFS=$IFS
IFS='
'
for path in $all_changed; do
    case "$path" in
    c/Makefile| \
    c/tests/run_c30e_cctv_m3.sh| \
    c/tools/verify_c30e_m3_build_gate.py| \
    tests/check_c30e_protected_paths_m3.sh| \
    docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md| \
    docs/experiments/C30E_E2_3C1_M3_WORKING.md| \
    docs/experiments/evidence/C30E_E2_3C1_M3/*| \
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