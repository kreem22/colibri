#!/bin/sh
# C31-03C-R1: normal + fail-fast ASan/UBSan qualification driver.
# Run from c/ in the exp/c31-01-cooperative-prefill worktree.
# Usage: ./tests/run_c31_03c_r1_qualification.sh <raw-output-dir>
set -u
RAW="${1:?raw output dir required}"
mkdir -p "$RAW" build/c31-03c-r1
CMDS="$RAW/commands.txt"
: > "$CMDS"

run() {
    name="$1"; shift
    echo "+ $*" >> "$CMDS"
    "$@" > "$RAW/$name.jsonl" 2> "$RAW/$name.stderr.txt"
    rc=$?
    echo "EXIT $rc $name" >> "$CMDS"
    echo "$name exit=$rc"
}

COMMON="-O1 -g -fno-omit-frame-pointer -Xclang -fopenmp -I/opt/homebrew/opt/libomp/include"
LIBS="-lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=all"

for t in qual_c31_acquire qual_c31_acquire_b qual_c31_acquire_c qual_c31_acquire_r1; do
    case "$t" in
        qual_c31_acquire)   exe="build/c31-03c-r1/qual-c31-acquire" ;;
        qual_c31_acquire_b) exe="build/c31-03c-r1/qual-c31-acquire-b" ;;
        qual_c31_acquire_c) exe="build/c31-03c-r1/qual-c31-acquire-c" ;;
        qual_c31_acquire_r1) exe="build/c31-03c-r1/qual-c31-acquire-r1" ;;
    esac
    clang $COMMON "tests/$t.c" -o "$exe" $LIBS 2> "$RAW/${t}_normal_build.stderr.txt"
    echo "BUILD $? $exe" >> "$CMDS"
    clang $COMMON $SAN "tests/$t.c" -o "${exe}-asan" $LIBS $SAN 2> "$RAW/${t}_asan_build.stderr.txt"
    echo "BUILD $? ${exe}-asan" >> "$CMDS"
done

for t in qual_c31_acquire qual_c31_acquire_b qual_c31_acquire_c qual_c31_acquire_r1; do
    case "$t" in
        qual_c31_acquire)    base="qual-c31-acquire" ;;
        qual_c31_acquire_b)  base="qual-c31-acquire-b" ;;
        qual_c31_acquire_c)  base="qual-c31-acquire-c" ;;
        qual_c31_acquire_r1) base="qual-c31-acquire-r1" ;;
    esac
    for zc in 0 1; do
        run "${t}_zc${zc}" env Q36_GQ_ZC="$zc" "./build/c31-03c-r1/$base"
        run "${t}_asan_zc${zc}" env \
            ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 \
            UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
            Q36_GQ_ZC="$zc" "./build/c31-03c-r1/${base}-asan"
    done
done

find build/c31-03c-r1 -maxdepth 1 -type f -name 'qual-c31-acquire*' -exec shasum -a 256 {} + | sort -k2 > "$RAW/executable-sha256.txt"
echo "SHA256SUMS $?" >> "$CMDS"
