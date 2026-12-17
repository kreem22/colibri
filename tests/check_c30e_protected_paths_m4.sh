#!/bin/sh
# E2.3c1-M4 protected-path verification.
#
# Confirms that no path outside the assignment's authorized scope differs
# from the assignment baseline. E2.3c1-M4 (Integrated Metal Camera
# Qualification) authorizes: the additive M4 integrated fixture extension in
# the caller fixture suite c/tests/test_qwen36_cctv_metal.c (five new
# validator-qualified scenarios + shared plan/qualification helpers; the 62
# accepted caller scenarios are unchanged); the M4 qualification campaign
# runner (c/tests/run_c30e_cctv_m4.sh); this scoped checker; the new M4
# evidence (docs/experiments/evidence/C30E_E2_3C1_M4/*); the installation
# contract binding amendment (§0M4); the session handover (§51) and the M4
# working checkpoint document. Everything else is protected: c/qwen36.c and
# ALL other production sources (the accepted capture adapter c30e_cctv_capture.*,
# the recorder c30e_cctv_observer.*, the frozen validator c30e_cctv_validator.*,
# the frozen schema, the M1 backend backend_metal.mm/.h and the private trace
# header c30e_e1_iq2_gpu_trace.h, the frozen E1 result header
# c30e_e1_iq2_result.h, the E1 headers/accounting, the qpack sources, the
# inference kernels), the other engines, the production Makefile c/Makefile,
# the accepted M0–M3R4 runners, verifiers, checkers, fixtures, stubs and
# probes (run_c30e_cctv_m*.sh, verify_c30e_m*.py,
# check_c30e_protected_paths_*.sh, test_qwen36_cctv_typed.c,
# test_qwen36_cctv_lifecycle.c, test_c30e_e1_iq2_gpu_trace_abi.c,
# tests/test_c30e_cctv_capture_fixtures.c, the baseline probes) and ALL
# historical evidence (including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1,
# -M2, -M2R1, -M2R2, -M3, -M3R1, -M3R2, -M3R3, -M3R4, -Q, -Q_R1, -Q_R2, -A
# and -A_R1..R4 evidence directories) must be byte-identical to the baseline.
# Usage: check_c30e_protected_paths_m4.sh <baseline-rev>
set -eu
BASELINE=${1:?usage: $0 <baseline-rev>}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# Authorized scope (E2.3c1-M4 assignment: integrated fixtures, qualification
# runner, scoped checker, contract amendment, scoped evidence, working
# checkpoint and handover). Everything else is protected. Both the committed
# range (baseline..HEAD) and the working tree against the baseline are
# checked: a protected path may not differ in either.
changed=$(git diff --name-only "$BASELINE" HEAD)
worktree_changed=$(git diff --name-only "$BASELINE")
all_changed=$(printf '%s\n%s\n' "$changed" "$worktree_changed" | sort -u | grep -v '^$' || true)
if [ -z "$all_changed" ]; then
    echo "protected-paths: baseline $BASELINE unchanged (no differences)"
    exit 0
fi
bad=0
# Split on newlines only, with globbing disabled: M4 evidence step names may
# contain spaces and bracket characters, and a protected path must never be
# broken into fragments or rewritten by whitespace splitting or pathname
# expansion.
set -f
OLD_IFS=$IFS
IFS='
'
for path in $all_changed; do
    case "$path" in
    c/tests/test_qwen36_cctv_metal.c| \
    c/tests/run_c30e_cctv_m4.sh| \
    tests/check_c30e_protected_paths_m4.sh| \
    docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md| \
    docs/experiments/C30E_E2_3C1_M4_WORKING.md| \
    docs/experiments/evidence/C30E_E2_3C1_M4/*| \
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