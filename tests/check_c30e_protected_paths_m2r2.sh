#!/bin/sh
# E2.3c1-M2R2 protected-path verification.
#
# Confirms that no path outside the assignment's authorized scope differs
# from the assignment baseline. E2.3c1-M2R2 (Publication Registration
# Safety Closure) authorizes: the production source c/qwen36.c (the only
# authorized production file); the focused M2 model-free fixtures
# (c/tests/test_qwen36_cctv_metal.c); the new M2R2 isolated baseline
# detection probe (c/tests/probe_c30e_m2r2_pubreg.c); the new M2R2
# source-placement verifier (c/tools/verify_c30e_m2r2_caller_placement.py);
# the scoped M2R2 qualification runner (c/tests/run_c30e_cctv_m2r2.sh); this
# scoped checker; the Metal camera installation contract amendment; the
# scoped M2R2 evidence; the session handover and the M2R2 working checkpoint
# document. Everything else is protected: the accepted capture adapter
# (c30e_cctv_capture.*), the recorder (c30e_cctv_observer.*), the validator
# (c30e_cctv_validator.*), the frozen schema, the M1 backend
# (backend_metal.mm, c30e_e1_iq2_gpu_trace.h), the frozen E1 result header,
# the E1 headers/accounting, the Makefile, the inference kernels, other
# engines, existing production binaries, the accepted M2/M2R1 runner/
# verifier/fixture/stub/probe/checker files (unmodified in M2R2), the
# accepted M0/M0R/M0R2/M0R3/M1/M2/M2R1 runner/checkers and ALL historical
# evidence (including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1, -M2 and
# -M2R1 evidence directories) must be byte-identical to the baseline.
# Usage: check_c30e_protected_paths_m2r2.sh <baseline-rev>
set -eu
BASELINE=${1:?usage: $0 <baseline-rev>}
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# Authorized scope (E2.3c1-M2R2 assignment: publication registration
# safety closure in c/qwen36.c, focused fixtures/probe, scoped runner/
# checker/verifier, contract amendment, scoped evidence, working checkpoint
# and handover). Everything else is protected. Both the committed range
# (baseline..HEAD) and the working tree against the baseline are checked:
# a protected path may not differ in either.
changed=$(git diff --name-only "$BASELINE" HEAD)
worktree_changed=$(git diff --name-only "$BASELINE")
all_changed=$(printf '%s\n%s\n' "$changed" "$worktree_changed" | sort -u | grep -v '^$' || true)
if [ -z "$all_changed" ]; then
    echo "protected-paths: baseline $BASELINE unchanged (no differences)"
    exit 0
fi
bad=0
# Split on newlines only, with globbing disabled: M2R2 evidence step names
# may contain spaces and bracket characters (the invalid opt-in values "1 "
# and " 1"), and a protected path must never be broken into fragments or
# rewritten by whitespace splitting or pathname expansion.
set -f
OLD_IFS=$IFS
IFS='
'
for path in $all_changed; do
    case "$path" in
    c/qwen36.c|\
    c/tests/test_qwen36_cctv_metal.c|\
    c/tests/probe_c30e_m2r2_pubreg.c|\
    c/tools/verify_c30e_m2r2_caller_placement.py|\
    c/tests/run_c30e_cctv_m2r2.sh|\
    tests/check_c30e_protected_paths_m2r2.sh|\
    docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md|\
    docs/experiments/C30E_E2_3C1_M2R2_WORKING.md|\
    docs/experiments/evidence/C30E_E2_3C1_M2R2/*|\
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