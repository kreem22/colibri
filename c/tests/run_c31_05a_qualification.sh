#!/bin/sh
# C31-05A: adjacent-policy plus preserved acquisition qualification suites.
# Run from any directory: tests/run_c31_05a_qualification.sh <raw-output-dir>
set -eu
RAW="${1:?raw output dir required}"
ROOT="$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)"
mkdir -p "$RAW" "$ROOT/c/build/c31-05a"
CMDS="$RAW/commands.txt"
: > "$CMDS"

COMMON="-O1 -g -fno-omit-frame-pointer -Xclang -fopenmp -I/opt/homebrew/opt/libomp/include"
LIBS="-lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=all"
TESTS="qual_c31_acquire qual_c31_acquire_b qual_c31_acquire_c qual_c31_acquire_r1"

cd "$ROOT"
python3 c/tests/test_c31_opportunity.py > "$RAW/opportunity-reconciliation-test.json"
echo "PASS python3 c/tests/test_c31_opportunity.py" >> "$CMDS"

for t in $TESTS; do
    case "$t" in
        qual_c31_acquire) base="qual-c31-acquire" ;;
        qual_c31_acquire_b) base="qual-c31-acquire-b" ;;
        qual_c31_acquire_c) base="qual-c31-acquire-c" ;;
        qual_c31_acquire_r1) base="qual-c31-acquire-r1" ;;
    esac
    clang $COMMON "c/tests/$t.c" -o "c/build/c31-05a/$base" $LIBS \
        2> "$RAW/${base}-normal-build.stderr.txt"
    echo "PASS clang normal $t" >> "$CMDS"
    clang $COMMON $SAN "c/tests/$t.c" -o "c/build/c31-05a/$base-asan" \
        $LIBS $SAN 2> "$RAW/${base}-asan-build.stderr.txt"
    echo "PASS clang ASan/UBSan $t" >> "$CMDS"
done

for t in $TESTS; do
    case "$t" in
        qual_c31_acquire) base="qual-c31-acquire" ;;
        qual_c31_acquire_b) base="qual-c31-acquire-b" ;;
        qual_c31_acquire_c) base="qual-c31-acquire-c" ;;
        qual_c31_acquire_r1) base="qual-c31-acquire-r1" ;;
    esac
    for zc in 0 1; do
        env Q36_GQ_ZC="$zc" "./c/build/c31-05a/$base" \
            > "$RAW/${base}-zc${zc}.jsonl" \
            2> "$RAW/${base}-zc${zc}.stderr.txt"
        echo "PASS normal $t Q36_GQ_ZC=$zc" >> "$CMDS"
        env ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
            UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
            Q36_GQ_ZC="$zc" "./c/build/c31-05a/$base-asan" \
            > "$RAW/${base}-asan-zc${zc}.jsonl" \
            2> "$RAW/${base}-asan-zc${zc}.stderr.txt"
        echo "PASS fail-fast ASan/UBSan $t Q36_GQ_ZC=$zc" >> "$CMDS"
    done
done

find c/build/c31-05a -maxdepth 1 -type f -name 'qual-c31-acquire*' \
    -exec shasum -a 256 {} + | sort -k2 > "$RAW/executable-sha256.txt"
echo "PASS executable SHA256 inventory" >> "$CMDS"
