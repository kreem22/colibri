#!/bin/sh
# E2.3c1-M0 protected-path verification.
#
# Confirms that no path outside the assignment's authorized scope differs
# from the assignment baseline. E2.3c1-M0 authorizes the additive GPU
# sub-scope extension of the capture adapter (c/c30e_cctv_capture.c/.h),
# the focused standalone adapter fixtures
# (tests/test_c30e_cctv_capture_fixtures.c), the scoped M0 qualification
# runner and this scoped checker, the Metal camera installation contract,
# the scoped evidence and the handover.
# Everything else is protected: the recorder (c30e_cctv_observer.*), the
# validator (c30e_cctv_validator.*), the Metal backend (backend_metal.*),
# the Makefile, Qwen production source and its fixtures, inference
# kernels, frozen E1, existing production binaries and all historical
# evidence (including the E2.3c1-A, -R1, -R2, -R3, -R4, -Q, -Q_R1 and
# -Q_R2 evidence directories) must be byte-identical to the baseline.
# Usage: check_c30e_protected_paths.sh <baseline-rev>
set -eu
BASELINE=${1:?usage: $0 <baseline-rev>}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# Authorized scope (E2.3c1-M0 assignment: the additive capture-adapter GPU
# sub-scope, focused standalone fixtures, scoped runner/checker, Metal
# contract, scoped evidence and handover). Everything else is protected.
changed=$(git diff --name-only "$BASELINE" HEAD)
if [ -z "$changed" ]; then
    echo "protected-paths: baseline $BASELINE unchanged (no committed differences)"
    exit 0
fi
bad=0
for path in $changed; do
    case "$path" in
    c/c30e_cctv_capture.c|\
    c/c30e_cctv_capture.h|\
    tests/test_c30e_cctv_capture_fixtures.c|\
    c/tests/run_c30e_cctv_m0.sh|\
    tests/check_c30e_protected_paths.sh|\
    docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md|\
    docs/experiments/evidence/C30E_E2_3C1_M0/*|\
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