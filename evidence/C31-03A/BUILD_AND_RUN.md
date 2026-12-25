# C31-03A — qualification build & run commands

All commands from `c/` in the c31-01a worktree @ 5d2aba0b (plus the test file).
No production source file was modified; `c/tests/qual_c31_acquire.c` is new and
test-only.

```sh
# normal build
clang -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/qual_c31_acquire.c \
  -o build/c31-03a/qual-c31-acquire \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl

# ASAN+UBSAN build
clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/qual_c31_acquire.c \
  -o build/c31-03a/qual-c31-acquire-asan \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl \
  -fsanitize=address,undefined

# full suite (51 checks; individual scenarios: two_resident one_resident
# two_nonresident insufficient_cap queued busy conservation output_identity)
./build/c31-03a/qual-c31-acquire
ASAN_OPTIONS=detect_leaks=0 ./build/c31-03a/qual-c31-acquire-asan

# Phase 4 reconciliation (strict C31-02B loader)
/opt/homebrew/bin/python3 ../evidence/C31-03A/economic_reconciliation.py \
  ../evidence/C31-02B/LAUNCH/gateway.log
```

Recorded results (this directory):
- `qual_acquire_run.jsonl` — normal build, 51/51 checks pass, exit 0.
- `qual_acquire_asan_run.jsonl` + `.stderr.txt` — ASAN/UBSAN build, 51/51 pass,
  exit 0, no sanitizer findings. The single stderr line is the expected canonical
  `all 2 expert slots held, none loading` abort message from the forked child of
  the cap==2 scenario (the parent asserts exit status 1).
- `economic_reconciliation.json` — Phase 4 output.
