#!/bin/sh
# C31-04A: original C31 controls and preserved acquisition qualifications.
# Run from c/ in the exp/c31-01-cooperative-prefill worktree.
# Usage: ./tests/run_c31_04a_qualification.sh <raw-output-dir>
set -eu
RAW="${1:?raw output dir required}"
mkdir -p "$RAW" build/c31-04a "$RAW/c31-reference"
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
    echo "$name exit=$rc"
}

run_expected_failure() {
    name="$1"; marker="$2"; shift 2
    echo "+ $*" >> "$CMDS"
    if "$@" > "$RAW/$name.jsonl" 2> "$RAW/$name.stderr.txt"; then
        rc=0
    else
        rc=$?
    fi
    if [ "$rc" -ne 0 ] && grep -Fq "$marker" "$RAW/$name.stderr.txt" &&
       ! grep -Eq 'AddressSanitizer:|runtime error:' "$RAW/$name.stderr.txt"; then
        echo "EXPECTED_FAILURE $rc $name marker=$marker" >> "$CMDS"
        echo "$name expected-failure-control exit=$rc"
    else
        echo "UNEXPECTED_EXIT $rc $name marker=$marker" >> "$CMDS"
        echo "$name unexpected-exit=$rc"
        FAILURES=1
    fi
}

build() {
    name="$1"; shift
    echo "+ $*" >> "$CMDS"
    if "$@" 2> "$RAW/$name.stderr.txt"; then
        echo "BUILD 0 $name" >> "$CMDS"
    else
        rc=$?
        echo "BUILD $rc $name" >> "$CMDS"
        FAILURES=1
    fi
}

COMMON="-O1 -g -fno-omit-frame-pointer -Xclang -fopenmp -I/opt/homebrew/opt/libomp/include"
LIBS="-lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=all"

build qual-c31-baseline clang $COMMON -DC31_QUAL_BASELINE \
    tests/qual_c31.c -o build/c31-04a/qual-c31-baseline $LIBS
build qual-c31 clang $COMMON tests/qual_c31.c -o build/c31-04a/qual-c31 $LIBS
build qual-c31-asan clang $COMMON $SAN tests/qual_c31.c \
    -o build/c31-04a/qual-c31-asan $LIBS $SAN

for t in qual_c31_acquire qual_c31_acquire_b qual_c31_acquire_c qual_c31_acquire_r1; do
    case "$t" in
        qual_c31_acquire)   base="qual-c31-acquire" ;;
        qual_c31_acquire_b) base="qual-c31-acquire-b" ;;
        qual_c31_acquire_c) base="qual-c31-acquire-c" ;;
        qual_c31_acquire_r1) base="qual-c31-acquire-r1" ;;
    esac
    build "$base" clang $COMMON "tests/$t.c" -o "build/c31-04a/$base" $LIBS
    build "$base-asan" clang $COMMON $SAN "tests/$t.c" \
        -o "build/c31-04a/$base-asan" $LIBS $SAN
done

if [ "$FAILURES" -ne 0 ]; then
    echo "build failures; see $CMDS" >&2
    exit 1
fi

run baseline-reference_generation ./build/c31-04a/qual-c31-baseline "$RAW/c31-reference"
run baseline-decode_reference ./build/c31-04a/qual-c31-baseline "$RAW/c31-reference" decode
run baseline-exact_reference ./build/c31-04a/qual-c31-baseline "$RAW/c31-reference" exact

SCENARIOS="A A0 B C D E F F2 N SW G H helper-create no-diag exact representation nested budget busy queued observer scratch-bound postfail act-fail join-fail fatal-body wbudget wbudget-limit"
for scenario in $SCENARIOS; do
    for zc in 0 1; do
        case "$scenario" in
            join-fail)
                run_expected_failure "qual_c31_${scenario}_zc${zc}" \
                    "pthread_join failed" env Q36_GQ_ZC="$zc" \
                    ./build/c31-04a/qual-c31 "$scenario" "$RAW/c31-reference"
                run_expected_failure "qual_c31_${scenario}_asan_zc${zc}" \
                    "pthread_join failed" env \
                    ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
                    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
                    Q36_GQ_ZC="$zc" ./build/c31-04a/qual-c31-asan "$scenario" "$RAW/c31-reference"
                ;;
            fatal-body)
                run_expected_failure "qual_c31_${scenario}_zc${zc}" \
                    "dispatched pair failed" env Q36_GQ_ZC="$zc" \
                    ./build/c31-04a/qual-c31 "$scenario" "$RAW/c31-reference"
                run_expected_failure "qual_c31_${scenario}_asan_zc${zc}" \
                    "dispatched pair failed" env \
                    ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
                    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
                    Q36_GQ_ZC="$zc" ./build/c31-04a/qual-c31-asan "$scenario" "$RAW/c31-reference"
                ;;
            wbudget-limit)
                run "qual_c31_${scenario}_zc${zc}" env OMP_THREAD_LIMIT=5 OMP_NUM_THREADS=6 \
                    Q36_GQ_ZC="$zc" ./build/c31-04a/qual-c31 "$scenario" "$RAW/c31-reference"
                run "qual_c31_${scenario}_asan_zc${zc}" env OMP_THREAD_LIMIT=5 OMP_NUM_THREADS=6 \
                    ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
                    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
                    Q36_GQ_ZC="$zc" ./build/c31-04a/qual-c31-asan "$scenario" "$RAW/c31-reference"
                ;;
            *)
                run "qual_c31_${scenario}_zc${zc}" env Q36_GQ_ZC="$zc" \
                    ./build/c31-04a/qual-c31 "$scenario" "$RAW/c31-reference"
                run "qual_c31_${scenario}_asan_zc${zc}" env \
                    ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
                    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
                    Q36_GQ_ZC="$zc" ./build/c31-04a/qual-c31-asan "$scenario" "$RAW/c31-reference"
                ;;
        esac
    done
done

for base in qual-c31-acquire qual-c31-acquire-b qual-c31-acquire-c qual-c31-acquire-r1; do
    for zc in 0 1; do
        run "${base}_zc${zc}" env Q36_GQ_ZC="$zc" "./build/c31-04a/$base"
        run "${base}_asan_zc${zc}" env \
            ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
            UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
            Q36_GQ_ZC="$zc" "./build/c31-04a/$base-asan"
    done
done

run r1_second_allocation_asan_cleanup_accounting env \
    ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1 \
    UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
    Q36_GQ_ZC=0 ./build/c31-04a/qual-c31-acquire-r1-asan --second-allocation-control

find build/c31-04a -maxdepth 1 -type f -name 'qual-c31*' -exec shasum -a 256 {} + |
    sort -k2 > "$RAW/executable-sha256.txt"
echo "SHA256SUMS $?" >> "$CMDS"
if [ "$FAILURES" -ne 0 ]; then
    echo "qualification failures; see $CMDS" >&2
    exit 1
fi
