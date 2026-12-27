#!/bin/sh
# C31-05A: adjacent-policy plus preserved acquisition qualification suites.
# Run from any directory: tests/run_c31_05a_qualification.sh <raw-output-dir>
set -eu
RAW="${1:?raw output dir required}"
ROOT="$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)"
case "$RAW" in /*) ;; *) echo "absolute output path required" >&2; exit 2 ;; esac
if [ -e "$RAW" ]; then
    echo "refusing to overwrite qualification output: $RAW" >&2
    exit 2
fi
mkdir -p "$RAW/bin" "$RAW/tmp"
export TMPDIR="$RAW/tmp"
BIN="$RAW/bin"
CMDS="$RAW/commands.txt"
: > "$CMDS"
FAILURES=0

run() {
    name="$1"; shift
    echo "+ $*" >> "$CMDS"
    if "$@" > "$RAW/$name.jsonl" 2> "$RAW/$name.stderr.txt"; then
        rc=0
    else
        rc=$?
        FAILURES=1
    fi
    echo "EXIT $rc $name" >> "$CMDS"
}

COMMON="-O1 -g -fno-omit-frame-pointer -Xclang -fopenmp -I/opt/homebrew/opt/libomp/include"
LIBS="-lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=all"
TESTS="qual_c31_acquire qual_c31_acquire_b qual_c31_acquire_c qual_c31_acquire_r1"

cd "$ROOT"
run opportunity-reconciliation-test python3 c/tests/test_c31_opportunity.py

for t in $TESTS; do
    case "$t" in
        qual_c31_acquire) base="qual-c31-acquire" ;;
        qual_c31_acquire_b) base="qual-c31-acquire-b" ;;
        qual_c31_acquire_c) base="qual-c31-acquire-c" ;;
        qual_c31_acquire_r1) base="qual-c31-acquire-r1" ;;
    esac
    echo "+ clang $COMMON c/tests/$t.c -o $BIN/$base $LIBS" >> "$CMDS"
    clang $COMMON "c/tests/$t.c" -o "$BIN/$base" $LIBS \
        2> "$RAW/${base}-normal-build.stderr.txt"
    echo "PASS clang normal $t" >> "$CMDS"
    echo "+ clang $COMMON $SAN c/tests/$t.c -o $BIN/$base-asan $LIBS $SAN" >> "$CMDS"
    clang $COMMON $SAN "c/tests/$t.c" -o "$BIN/$base-asan" \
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
        run "${base}-zc${zc}" env Q36_GQ_ZC="$zc" "$BIN/$base"
        run "${base}-asan-zc${zc}" env ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
            UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
            Q36_GQ_ZC="$zc" "$BIN/$base-asan"
    done
done

find "$BIN" -maxdepth 1 -type f -name 'qual-c31-acquire*' \
    -exec shasum -a 256 {} + | sort -k2 > "$RAW/executable-sha256.txt"
echo "PASS executable SHA256 inventory" >> "$CMDS"
exit "$FAILURES"
