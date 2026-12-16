#!/bin/sh
# E2.3c1-M1 protected-path verification.
#
# Confirms that no path outside the assignment's authorized scope differs
# from the assignment baseline. E2.3c1-M1 authorizes the Metal backend
# observation ABI stage: c/backend_metal.h, c/backend_metal.mm and the new
# private trace header c/c30e_e1_iq2_gpu_trace.h; the focused compile-only
# qualification test c/tests/test_c30e_e1_iq2_gpu_trace_abi.c; the
# source-placement verifier c/tools/verify_c30e_m1_trace_placement.py; the
# scoped M1 qualification runner c/tests/run_c30e_cctv_m1.sh; this scoped
# checker; the Metal camera installation contract; the scoped M1 evidence
# and the handover.
# Everything else is protected: the accepted capture adapter
# (c30e_cctv_capture.*), the recorder (c30e_cctv_observer.*), the validator
# (c30e_cctv_validator.*), the frozen schema, the E1 result header
# (c30e_e1_iq2_result.h), the Qwen production source and its fixtures, the
# Makefile, the inference kernels, frozen E1, existing production binaries,
# the accepted M0/M0R/M0R2/M0R3 runner/checkers and all historical evidence
# (including the C30E_E2_3C1_M0, -M0R, -M0R2 and -M0R3 evidence directories)
# must be byte-identical to the baseline.
# Usage: check_c30e_protected_paths_m1.sh <baseline-rev>
set -eu
BASELINE=${1:?usage: $0 <baseline-rev>}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# Authorized scope (E2.3c1-M1 assignment: the Metal backend observation
# ABI, focused compile-only qualification, scoped runner/checker, Metal
# contract, scoped evidence and handover). Everything else is protected.
changed=$(git diff --name-only "$BASELINE" HEAD)
if [ -z "$changed" ]; then
    echo "protected-paths: baseline $BASELINE unchanged (no committed differences)"
    exit 0
fi
bad=0
for path in $changed; do
    case "$path" in
    c/backend_metal.h|\
    c/backend_metal.mm|\
    c/c30e_e1_iq2_gpu_trace.h|\
    c/tests/test_c30e_e1_iq2_gpu_trace_abi.c|\
    c/tools/verify_c30e_m1_trace_placement.py|\
    c/tests/run_c30e_cctv_m1.sh|\
    tests/check_c30e_protected_paths_m1.sh|\
    docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md|\
    docs/experiments/evidence/C30E_E2_3C1_M1/*|\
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