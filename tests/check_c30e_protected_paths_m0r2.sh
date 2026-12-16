#!/bin/sh
# E2.3c1-M0R2 protected-path verification.
#
# Confirms that no path outside the assignment's authorized scope differs
# from the assignment baseline. E2.3c1-M0R2 authorizes the residual
# obligations (1-4) of the independent review of E2.3c1-M0R - exact slice
# accounting, authoritative final scope closure, fixture-only outcome
# isolation and exact context identity - of the additive GPU sub-scope of
# the capture adapter (c/c30e_cctv_capture.c/.h), the focused
# standalone adapter fixtures (tests/test_c30e_cctv_capture_fixtures.c),
# the scoped M0R2 qualification runner, this scoped checker, the Metal
# camera installation contract, the scoped M0R2 evidence and the handover.
# Everything else is protected: the recorder (c30e_cctv_observer.*), the
# validator (c30e_cctv_validator.*), the Metal backend (backend_metal.*),
# the Makefile, Qwen production source and its fixtures, inference
# kernels, frozen E1, existing production binaries and all historical
# evidence (including the E2.3c1-A, -R1, -R2, -R3, -R4, -Q, -Q_R1, -Q_R2
# and -M0 evidence directories and the accepted M0 runner/checker) must be
# byte-identical to the baseline.
# Usage: check_c30e_protected_paths_m0r2.sh <baseline-rev>
set -eu
BASELINE=${1:?usage: $0 <baseline-rev>}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# Authorized scope (E2.3c1-M0R2 assignment: the residual obligations 1-4
# of the capture-adapter GPU sub-scope, focused standalone fixtures, scoped
# runner/checker, Metal contract, scoped evidence and handover). Everything
# else is protected.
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
    c/tests/run_c30e_cctv_m0r2.sh|\
    tests/check_c30e_protected_paths_m0r2.sh|\
    docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md|\
    docs/experiments/evidence/C30E_E2_3C1_M0R2/*|\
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