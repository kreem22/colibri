#!/bin/sh
# C32-03A-R1 native observation qualification: model-free, zero inference,
# zero Metal dispatch.  Usage: tests/run_c32_03a_native.sh <new absolute raw dir>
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
mkdir -p "$RAW"
BUILD="$RAW/build"
mkdir -p "$BUILD"
COMMON="-O1 -g -fno-omit-frame-pointer -Xclang -fopenmp -I/opt/homebrew/opt/libomp/include"
LIBS="-lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=all"
cd "$ROOT"
clang $COMMON c/tests/qual_c32_03a_native.c -o "$BUILD/qual-c32-03a-native" $LIBS \
    2> "$RAW/normal-build.stderr.txt"
echo "PASS clang normal qual_c32_03a_native.c" >> "$RAW/commands.txt"
clang $COMMON $SAN c/tests/qual_c32_03a_native.c -o "$BUILD/qual-c32-03a-native-asan" \
    $LIBS $SAN 2> "$RAW/asan-build.stderr.txt"
echo "PASS clang fail-fast ASan/UBSan qual_c32_03a_native.c" >> "$RAW/commands.txt"
for zc in 0 1; do
    env Q36_GQ_ZC="$zc" "$BUILD/qual-c32-03a-native" \
        > "$RAW/native-normal-zc${zc}.stdout.jsonl" 2> "$RAW/native-normal-zc${zc}.stderr.jsonl"
    echo "PASS normal native fixture Q36_GQ_ZC=$zc" >> "$RAW/commands.txt"
    env ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
        UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 Q36_GQ_ZC="$zc" \
        "$BUILD/qual-c32-03a-native-asan" \
        > "$RAW/native-asan-zc${zc}.stdout.jsonl" 2> "$RAW/native-asan-zc${zc}.stderr.jsonl"
    echo "PASS ASan/UBSan native fixture Q36_GQ_ZC=$zc" >> "$RAW/commands.txt"
done
shasum -a 256 "$BUILD/qual-c32-03a-native" "$BUILD/qual-c32-03a-native-asan" \
    > "$RAW/qualification-executables.sha256"
rm -rf "$BUILD"
