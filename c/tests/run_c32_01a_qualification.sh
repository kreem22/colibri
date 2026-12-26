#!/bin/sh
# C32-01A model-free observer and runner qualification.
# Run from any directory: tests/run_c32_01a_qualification.sh <new raw-output-dir>
set -eu
RAW="${1:?raw output dir required}"
case "$RAW" in
    /*) ;;
    *) echo "raw output directory must be absolute" >&2; exit 2 ;;
esac
ROOT="$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)"
if [ -e "$RAW" ]; then
    echo "refusing to overwrite qualification output: $RAW" >&2
    exit 2
fi
mkdir -p "$RAW" "$ROOT/c/build/c32-01a"
COMMON="-O1 -g -fno-omit-frame-pointer -Xclang -fopenmp -I/opt/homebrew/opt/libomp/include"
LIBS="-lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=all"

cd "$ROOT"
python3 -m py_compile c/campaigns/c32_01b/runner.py \
    c/campaigns/c32_01b/fixture.py c/campaigns/c32_01b/test_runner.py
echo "PASS python3 -m py_compile C32-01B runner and fixtures" >> "$RAW/commands.txt"
(
    cd c/campaigns/c32_01b
    python3 -m unittest -v test_runner
) > "$RAW/runner-fixtures.stdout.txt" 2> "$RAW/runner-fixtures.stderr.txt"
echo "PASS python3 -m unittest -v test_runner" >> "$RAW/commands.txt"

clang $COMMON c/tests/qual_c32_econ.c -o c/build/c32-01a/qual-c32-econ \
    $LIBS 2> "$RAW/c32-normal-build.stderr.txt"
echo "PASS clang normal qual_c32_econ.c" >> "$RAW/commands.txt"
clang $COMMON $SAN c/tests/qual_c32_econ.c \
    -o c/build/c32-01a/qual-c32-econ-asan $LIBS $SAN \
    2> "$RAW/c32-asan-build.stderr.txt"
echo "PASS clang fail-fast ASan/UBSan qual_c32_econ.c" >> "$RAW/commands.txt"

for zc in 0 1; do
    env Q36_GQ_ZC="$zc" c/build/c32-01a/qual-c32-econ \
        > "$RAW/c32-normal-zc${zc}.jsonl" \
        2> "$RAW/c32-normal-zc${zc}.stderr.txt"
    echo "PASS normal C32 model-free fixture Q36_GQ_ZC=$zc" >> "$RAW/commands.txt"
    env ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
        UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
        Q36_GQ_ZC="$zc" c/build/c32-01a/qual-c32-econ-asan \
        > "$RAW/c32-asan-zc${zc}.jsonl" \
        2> "$RAW/c32-asan-zc${zc}.stderr.txt"
    echo "PASS fail-fast ASan/UBSan C32 model-free fixture Q36_GQ_ZC=$zc" >> "$RAW/commands.txt"
done

shasum -a 256 c/build/c32-01a/qual-c32-econ \
    c/build/c32-01a/qual-c32-econ-asan > "$RAW/qualification-executables.sha256"
echo "PASS qualification executable SHA256 inventory" >> "$RAW/commands.txt"
