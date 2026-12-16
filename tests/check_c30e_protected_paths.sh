#!/bin/sh
# E2.3c1-A-R4 protected-path verification.
#
# Confirms that no path outside the assignment's authorized scope differs
# from the assignment baseline. Protected components (recorder, validator,
# Qwen production source, Metal backend, Makefile, inference kernels, frozen
# E1, existing user binaries and historical evidence — including the E2.3c1-A,
# E2.3c1-A-R1, E2.3c1-A-R2 and E2.3c1-A-R3 evidence directories) must be
# byte-identical to the baseline. Usage:
# check_c30e_protected_paths.sh <baseline-rev>
set -eu
BASELINE=${1:?usage: $0 <baseline-rev>}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# Authorized scope (E2.3c1-A-R4 assignment: capture adapter, standalone
# fixtures, qualification runner, scoped evidence, contract corrections and
# handover). Everything else is protected.
changed=$(git diff --name-only "$BASELINE" HEAD)
if [ -z "$changed" ]; then
    echo "protected-paths: baseline $BASELINE unchanged (no committed differences)"
    exit 0
fi
bad=0
for path in $changed; do
    case "$path" in
    c/c30e_cctv_capture.c|c/c30e_cctv_capture.h|\
    tests/test_c30e_cctv_capture_fixtures.c|\
    tests/test_c30e_cctv_capture_perf.c|\
    tests/test_c30e_cctv_capture_compile_off.c|\
    tests/test_c30e_cctv_capture_cpp.cpp|\
    tests/test_c30e_cctv_capture_resource.c|\
    tests/test_c30e_cctv_capture_r1_baseline_ownership.c|\
    tests/test_c30e_cctv_capture_r2_baseline_cleanup.c|\
    tests/test_c30e_cctv_capture_r3_baseline_reservation.c|\
    tests/test_c30e_cctv_capture_r4_baseline_terminal_reservation.c|\
    tests/run_c30e_cctv_capture_fixtures.sh|\
    tests/check_c30e_protected_paths.sh|\
    docs/experiments/evidence/C30E_E2_3C1_A_R4/*|\
    docs/experiments/C30E_E2_3C1_COMPUTATIONAL_CAMERA_CONTRACT_R1.md|\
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
