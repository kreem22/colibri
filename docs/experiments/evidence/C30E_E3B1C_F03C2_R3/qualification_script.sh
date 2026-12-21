#!/bin/bash
set -u
QUAL=/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/f03c2-r3-qual
EV="$QUAL/evidence-stage"
cd "$QUAL" || exit 99
mkdir -p "$EV"
rm -f "$EV"/build_*.log "$EV"/*.exec.log "$EV"/*.exit "$EV"/cross_*.log "$EV"/*regression*.log

COMMON=(-std=c11 -O1 -DC30E_CCTV_ENABLED=1 -Ic)
ASAN=(-fsanitize=address,undefined -fno-sanitize-recover=all)
XS=(c/tests/test_e3b1c_f03c2_cross_process.c c/tests/c30e_cctv_cooperative_transfer.c c/tests/c30e_cctv_cooperative_export.c c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c)
TS=(c/tests/test_e3b1c_f03b_cooperative_transfer.c c/tests/c30e_cctv_cooperative_transfer.c c/tests/c30e_cctv_cooperative_export.c c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c)
ES=(c/tests/test_e3b1c_f03a_cooperative_export.c c/tests/c30e_cctv_cooperative_export.c c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c)

echo "=== BUILD CONFIGURATION ===" | tee "$EV/build_config.txt"
clang --version | head -3 | tee -a "$EV/build_config.txt"
echo "target: $(clang -dM -E -x c /dev/null | grep __clang_major__)" | tee -a "$EV/build_config.txt"
echo "impl_sha: 4bfa79f55f2fb3e475a435f17e318448fd073e97" | tee -a "$EV/build_config.txt"
echo "test_source_sha256: $(shasum -a 256 c/tests/test_e3b1c_f03c2_cross_process.c | awk '{print $1}')" | tee -a "$EV/build_config.txt"

build() {
  local logfile="$1"; shift
  local cmdstr="clang ${COMMON[*]} $*"
  printf '$ %s\n' "$cmdstr" > "$logfile"
  clang "${COMMON[@]}" "$@" >> "$logfile" 2>&1
  local rc=$?
  echo "exit=$rc" >> "$logfile"
  echo "$rc"
}

echo "normal cross build exit=$(build "$EV/build_cross_normal.log" "${XS[@]}" -lpthread -o "$EV/test_cross_normal")"
echo "normal transfer build exit=$(build "$EV/build_transfer_normal.log" "${TS[@]}" -lpthread -o "$EV/test_transfer_normal")"
echo "normal export build exit=$(build "$EV/build_export_normal.log" "${ES[@]}" -lpthread -o "$EV/test_export_normal")"
echo "asan cross build exit=$(build "$EV/build_cross_asan.log" "${ASAN[@]}" "${XS[@]}" -lpthread -o "$EV/test_cross_asan")"
echo "asan transfer build exit=$(build "$EV/build_transfer_asan.log" "${ASAN[@]}" "${TS[@]}" -lpthread -o "$EV/test_transfer_asan")"
echo "asan export build exit=$(build "$EV/build_export_asan.log" "${ASAN[@]}" "${ES[@]}" -lpthread -o "$EV/test_export_asan")"

echo "=== EXECUTABLE SHA-256 ===" | tee "$EV/executable_sha256.txt"
shasum -a 256 "$EV"/test_cross_normal "$EV"/test_cross_asan "$EV"/test_transfer_normal "$EV"/test_transfer_asan "$EV"/test_export_normal "$EV"/test_export_asan | tee -a "$EV/executable_sha256.txt"

run_exec() {
  local outlog="$1"; local exitfile="$2"; local label="$3"; shift 3
  printf '$ %s\n' "$*" > "$outlog"
  "$@" >> "$outlog" 2>&1
  local rc=$?
  echo "exit=$rc" >> "$outlog"
  echo "$rc" > "$exitfile"
  echo "$label exit=$rc"
}

run_exec "$EV/cross_process_normal.log" "$EV/cross_process_normal.exit" cross_normal "$EV/test_cross_normal" supervisor "$EV/test_cross_normal"
run_exec "$EV/cross_process_asan.log" "$EV/cross_process_asan.exit" cross_asan "$EV/test_cross_asan" supervisor "$EV/test_cross_asan"
run_exec "$EV/transfer_regression_normal.log" "$EV/transfer_regression_normal.exit" transfer_normal "$EV/test_transfer_normal"
run_exec "$EV/transfer_regression_asan.log" "$EV/transfer_regression_asan.exit" transfer_asan "$EV/test_transfer_asan"
run_exec "$EV/exporter_regression_normal.log" "$EV/exporter_regression_normal.exit" export_normal "$EV/test_export_normal"
run_exec "$EV/exporter_regression_asan.log" "$EV/exporter_regression_asan.exit" export_asan "$EV/test_export_asan"

echo "=== SANITIZER REPORT SCAN ===" | tee "$EV/sanitizer_scan.txt"
for f in "$EV"/cross_process_asan.log "$EV"/transfer_regression_asan.log "$EV"/exporter_regression_asan.log; do
  n=$(grep -c -E 'ERROR: AddressSanitizer|runtime error:|ERROR: UndefinedBehaviorSanitizer' "$f" || true)
  echo "$(basename "$f"): sanitizer_reports=$n" | tee -a "$EV/sanitizer_scan.txt"
done
