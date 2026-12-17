#!/bin/sh
# E2.3c1-M5A: one bounded REAL Metal qualification evidence bundle.
# No model, model inference or service is launched. The only device workloads
# are deterministic model-free GEMV/MULTI operations through the real backend.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
BASE=f4ba560ec1432332784aeb029f891318a07c8227
STAMP=$(date -u +%Y%m%dT%H%M%SZ)
EVIDENCE=${C30E_M5A_EVIDENCE_DIR:-"docs/experiments/evidence/C30E_E2_3C1_M5A/run-$STAMP"}
[ ! -e "$EVIDENCE" ] || { echo "evidence directory already exists: $EVIDENCE" >&2; exit 1; }
mkdir -p "$EVIDENCE/overhead/on" "$EVIDENCE/overhead/off"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_3c1_m5a.XXXXXX")
STATUS="$EVIDENCE/status.tsv"
: > "$STATUS"

record() {
    name=$1; shift
    log="$EVIDENCE/$name.log"
    { printf 'COMMAND:'; for arg do printf ' %s' "$arg"; done; printf '\n'; } > "$log"
    if "$@" >> "$log" 2>&1; then rc=0; else rc=$?; fi
    printf 'exit_status=%s\n' "$rc" >> "$log"
    printf '%s\t%s\n' "$name" "$rc" >> "$STATUS"
    [ "$rc" -eq 0 ]
}
record_to() {
    name=$1; rel=$2; shift 2
    log="$EVIDENCE/$rel"
    { printf 'COMMAND:'; for arg do printf ' %s' "$arg"; done; printf '\n'; } > "$log"
    if "$@" >> "$log" 2>&1; then rc=0; else rc=$?; fi
    printf 'exit_status=%s\n' "$rc" >> "$log"
    printf '%s\t%s\n' "$name" "$rc" >> "$STATUS"
    [ "$rc" -eq 0 ]
}
bounded() {
    seconds=$1; shift
    python3 - "$seconds" "$@" <<'PY'
import os, signal, subprocess, sys
seconds = int(sys.argv[1]); command = sys.argv[2:]
try: p = subprocess.Popen(command, start_new_session=True)
except OSError as e: print("BOUND_LAUNCH_ERROR", e); sys.exit(127)
try: rc = p.wait(timeout=seconds)
except subprocess.TimeoutExpired:
    os.killpg(p.pid, signal.SIGKILL); p.wait()
    print("BOUND_TIMEOUT seconds=%d command=%s" % (seconds, " ".join(command)))
    sys.exit(124)
sys.exit(rc)
PY
}

record baseline sh -c '
    set -eu
    [ "$(git branch --show-current)" = feature-C30E-CCTV ]
    [ "$(git rev-parse HEAD)" = "$1" ]
    [ "$(git rev-parse "@{upstream}")" = "$1" ]
    [ "$(git ls-remote fork refs/heads/feature-C30E-CCTV | cut -f1)" = "$1" ]
    printf "local=%s\ntracking=%s\nremote=%s\n" "$1" "$1" "$1"
' _ "$BASE"
record environment sh -c '{
    date -u; uname -a; uname -m; sw_vers; clang --version; clang++ --version;
    xcrun --sdk macosx --show-sdk-version; system_profiler SPDisplaysDataType;
    sysctl hw.memsize; vm_stat; df -h .; ulimit -a
}'
OMP_INC=${OMP_INC:-/opt/homebrew/opt/libomp/include}
OMP_LIB=${OMP_LIB:-/opt/homebrew/opt/libomp/lib}
CFLAGS="-O1 -Xclang -fopenmp -I$OMP_INC -Ic -DCOLI_METAL -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS -DC30E_CCTV_INTEGRATION_TEST -Wno-deprecated-declarations -Wno-deprecated-pragma"
record backend-build clang++ -x objective-c++ -std=gnu++17 -fobjc-arc -O3 \
    -Wno-deprecated-declarations -DCOLI_METAL -c c/backend_metal.mm \
    -o "$TMP/backend_metal.o"
# shellcheck disable=SC2086 # deliberate bounded compiler option splitting
record harness-build clang $CFLAGS \
    c/tests/test_qwen36_cctv_m5a_live.c \
    c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
    "$TMP/backend_metal.o" -lpthread -lm -lc++ -L"$OMP_LIB" -lomp \
    -framework Accelerate -framework Metal -framework Foundation \
    -o "$TMP/m5a_live"
record linkage sh -c '
    set -eu; tmp=$1
    for obj in "$tmp/backend_metal.o" "$tmp/m5a_live"; do
        echo "OBJECT=$obj"
        nm "$obj" | grep " T _coli_iq2_gemv_outcome_traced$"
        nm "$obj" | grep " T _coli_iq2_multi_outcome_traced$"
    done
    [ "$(nm "$tmp/m5a_live" | grep -c " T _coli_iq2_gemv_outcome_traced$")" -eq 1 ]
    [ "$(nm "$tmp/m5a_live" | grep -c " T _coli_iq2_multi_outcome_traced$")" -eq 1 ]
    ! nm "$tmp/m5a_live" | grep -q "stub_script\|m4_backend_stub"
    otool -L "$tmp/m5a_live"
' _ "$TMP"

run_case() {
    case_name=$1
    scenario=${2:-$1}
    mkdir -p "$EVIDENCE/$case_name"
    record "$case_name" bounded 60 env M5A_OUT="$EVIDENCE/$case_name" \
        DYLD_LIBRARY_PATH="$OMP_LIB" "$TMP/m5a_live" "$scenario"
}
run_case off-gemv
run_case gemv
run_case off-multi
run_case multi
record on-off-gemv-outputs cmp "$EVIDENCE/off-gemv/outputs.bin" "$EVIDENCE/gemv/outputs.bin"
record on-off-multi-outputs cmp "$EVIDENCE/off-multi/outputs.bin" "$EVIDENCE/multi/outputs.bin"
record on-off-references sh -c '
    cmp "$1/off-gemv/reference.bin" "$1/gemv/reference.bin" &&
    cmp "$1/off-multi/reference.bin" "$1/multi/reference.bin" &&
    sed "s/mode=OFF/mode=CAMERA/" "$1/off-gemv.log" | grep "^E1 " > "$1/off-gemv-e1.txt" &&
    sed "s/mode=ON/mode=CAMERA/" "$1/gemv.log" | grep "^E1 " > "$1/gemv-e1.txt" &&
    cmp "$1/off-gemv-e1.txt" "$1/gemv-e1.txt" &&
    sed "s/mode=OFF/mode=CAMERA/" "$1/off-multi.log" | grep "^E1 " > "$1/off-multi-e1.txt" &&
    sed "s/mode=ON/mode=CAMERA/" "$1/multi.log" | grep "^E1 " > "$1/multi-e1.txt" &&
    cmp "$1/off-multi-e1.txt" "$1/multi-e1.txt"
' _ "$EVIDENCE"
# A second fresh process proves subsequent-run isolation without another bundle.
run_case gemv-repeat gemv
record subsequent-run-output cmp "$EVIDENCE/gemv/outputs.bin" "$EVIDENCE/gemv-repeat/outputs.bin"

# Predetermined bounded overhead protocol: 6 equivalent process pairs; each
# process performs 2 warmups + 8 measured operations. ON uses 10 commands in
# one forward, below the 16-command cap. OFF uses the identical workload.
for i in 01 02 03 04 05 06; do
    record_to "overhead-off-$i" "overhead/off/pair-$i.log" \
        bounded 120 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        "$TMP/m5a_live" overhead-off
    record_to "overhead-on-$i" "overhead/on/pair-$i.log" \
        bounded 120 env DYLD_LIBRARY_PATH="$OMP_LIB" \
        "$TMP/m5a_live" overhead-on
done
record overhead-analysis python3 c/tools/analyze_c30e_m5a_overhead.py "$EVIDENCE/overhead"
cp "$EVIDENCE/overhead-analysis.log" "$EVIDENCE/overhead-summary.txt"

# Reuse accepted compile-OFF/profile evidence through ONE unchanged M4R1
# campaign. It also rechecks all accepted caller/adapter/validator regressions.
# Its output is nested in this single M5A bundle; no separate run is created.
record regression-m4r1 env \
    C30E_M4_EVIDENCE_DIR="$EVIDENCE/regression-m4r1" \
    M4_ASSIGNMENT_BASELINE=361f56687f3021b63e36941890823c6f960e56f2 \
    sh c/tests/run_c30e_cctv_m4.sh

record protected-paths sh tests/check_c30e_protected_paths_m4.sh \
    361f56687f3021b63e36941890823c6f960e56f2
record protected-production-diff git diff --exit-code "$BASE" -- \
    c/qwen36.c c/backend_metal.mm c/backend_metal.h c/Makefile \
    c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
    c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
    c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
    c/c30e_e1_iq2_gpu_trace.h c/c30e_e1_iq2_result.h \
    c/tests/test_qwen36_cctv_metal.c c/tests/run_c30e_cctv_m4.sh
record historical-evidence-diff git diff --exit-code "$BASE" -- \
    docs/experiments/evidence

{
    printf 'base_revision=%s\n' "$BASE"
    printf 'branch=feature-C30E-CCTV\n'
    printf 'evidence_directory=%s\n' "$EVIDENCE"
    printf 'backend=c/backend_metal.mm (genuine; no stub)\n'
    printf 'operations=GEMV MULTI; I=256 O=8; MULTI slices=2\n'
    printf 'overhead=6 pairs; 2 warmup + 8 measured per process\n'
    printf 'gpu_device_intervals=UNAVAILABLE\nclock_error=UNAVAILABLE\nscheduled=UNAVAILABLE\n'
    printf 'critical_path_eligibility=UNKNOWN\nrecoverable_time_eligibility=UNKNOWN\n'
} > "$EVIDENCE/bindings.txt"
shasum -a 256 \
    c/tests/test_qwen36_cctv_m5a_live.c c/tests/run_c30e_cctv_m5a.sh \
    c/tests/verify_c30e_cctv_m5a.sh c/tools/analyze_c30e_m5a_overhead.py \
    c/qwen36.c c/backend_metal.mm c/backend_metal.h c/Makefile \
    c/c30e_cctv_capture.c c/c30e_cctv_capture.h \
    c/c30e_cctv_observer.c c/c30e_cctv_observer.h \
    c/c30e_cctv_validator.c c/c30e_cctv_validator.h \
    c/c30e_e1_iq2_gpu_trace.h c/c30e_e1_iq2_result.h \
    docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md \
    > "$EVIDENCE/source-sha256.txt"
shasum -a 256 "$TMP/m5a_live" "$TMP/backend_metal.o" \
    > "$EVIDENCE/executable-sha256.txt"
awk '$2 == 0 {ok++} $2 != 0 {bad++} END {printf "status_ok=%d status_failed=%d\n",ok,bad+0; exit bad!=0}' \
    "$STATUS" > "$EVIDENCE/status-summary.txt"
(
    cd "$EVIDENCE"
    find . -type f ! -name SHA256SUMS -print0 | sort -z | \
        xargs -0 shasum -a 256 > SHA256SUMS
    shasum -a 256 -c SHA256SUMS > manifest-verify.txt
)
