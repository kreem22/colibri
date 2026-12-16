#!/bin/sh
# E2.3c1-Q-R2 protected-path verification.
#
# Confirms that no path outside the assignment's authorized scope differs
# from the assignment baseline. E2.3c1-Q-R2 authorizes the camera eligibility/
# placement corrections in c/qwen36.c, the focused integration fixtures, the
# bounded source-placement verifier and scoped qualification scripts, the
# scoped evidence and the handover.
# Everything else is protected: the accepted adapter (c/c30e_cctv_capture.*),
# the recorder (c30e_cctv_observer.*), the validator (c30e_cctv_validator.*),
# the Metal backend, the Makefile, inference kernels, frozen E1, existing
# production binaries and all historical evidence (including the E2.3c1-A,
# -R1, -R2, -R3, -R4 and -Q evidence directories) must be byte-identical to
# the baseline. Usage: check_c30e_protected_paths.sh <baseline-rev>
set -eu
BASELINE=${1:?usage: $0 <baseline-rev>}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# Authorized scope (E2.3c1-Q-R2 assignment: the qwen36.c camera eligibility/
# placement corrections, focused integration fixtures, the bounded call-site
# source-placement verifier, scoped qualification scripts, scoped evidence and
# handover). Everything else is protected.
changed=$(git diff --name-only "$BASELINE" HEAD)
if [ -z "$changed" ]; then
    echo "protected-paths: baseline $BASELINE unchanged (no committed differences)"
    exit 0
fi
bad=0
for path in $changed; do
    case "$path" in
    c/qwen36.c|\
    c/tests/test_qwen36_cctv_typed.c|\
    c/tests/check_qwen36_cctv_call_sites.py|\
    c/tests/run_qwen36_cctv_q.sh|\
    tests/check_c30e_protected_paths.sh|\
    docs/experiments/evidence/C30E_E2_3C1_Q_R1/*|\
    docs/experiments/evidence/C30E_E2_3C1_Q_R2/*|\
    docs/sessions/COLIBRI_SESSION_HANDOVER.md)
        ;;
    *)
        echo "PROTECTED PATH CHANGED: $path" >&2
        bad=1
        ;;
    esac
done
if [ "$bad" -ne 0 ]; then
    echo "protected-paths: FAIL (changes outside the authorized scope)" >&2
    exit 1
fi
echo "protected-paths: baseline $BASELINE unchanged outside the authorized scope"