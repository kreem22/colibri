# C31-03B — qualification build & run commands

All commands from `c/` in the c31-01a worktree @ 89fb19d5 (plus the new
test file `c/tests/qual_c31_acquire_b.c`). No production source file was
modified.

```sh
# normal build (pread path)
clang -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/qual_c31_acquire_b.c \
  -o build/c31-03b/qual-c31-acquire-b \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl

# ASAN+UBSAN build
clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/qual_c31_acquire_b.c \
  -o build/c31-03b/qual-c31-acquire-b-asan \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl \
  -fsanitize=address,undefined

# preserved C31-03A suite (normal + ASAN), from committed source
clang -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/qual_c31_acquire.c \
  -o build/c31-03a/qual-c31-acquire \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl

# runs (ZC=0 pread path, ZC=1 zero-copy mmap path)
Q36_GQ_ZC=0 ./build/c31-03b/qual-c31-acquire-b
Q36_GQ_ZC=1 ./build/c31-03b/qual-c31-acquire-b
ASAN_OPTIONS=detect_leaks=0 Q36_GQ_ZC=0 ./build/c31-03b/qual-c31-acquire-b-asan
ASAN_OPTIONS=detect_leaks=0 Q36_GQ_ZC=1 ./build/c31-03b/qual-c31-acquire-b-asan
./build/c31-03a/qual-c31-acquire
ASAN_OPTIONS=detect_leaks=0 ./build/c31-03a/qual-c31-acquire-asan
```

Recorded results (this directory, `raw/`):
- `qual_acquire_b_run.jsonl` — normal, ZC=0: 73/73 pass, exit 0.
- `qual_acquire_b_run_zc1.jsonl` — normal, ZC=1: 72/72 pass + 1 skipped
  (alloc-failure control: no allocation exists on the mmap path), exit 0.
- `qual_acquire_b_asan_run.jsonl` / `_zc1.jsonl` — ASAN/UBSAN, both modes:
  72/72 pass, exit 0, no sanitizer diagnostic.
- `qual_c31_acquire_preserved_run.jsonl` / `_asan_run.jsonl` — preserved
  C31-03A controls: 50/50 pass, exit 0, no sanitizer findings.

Executable SHA-256 (this tree):
- qual-c31-acquire-b: 9de66e7b6126a1d0f6b25fecddcd0d94756a803d1d393339287229be0beb04ec
- qual-c31-acquire-b-asan: 18d49e9b5df1af59a45c769253e0638fd59d3b2b059398860da5674c0bf531c5
- qual-c31-acquire (preserved): ee0ae7d0ca0bf1a63ee4911d4ecf457a90f28c8634d560417ec3d750bcaf6d96
- qual-c31-acquire-asan (preserved): 52c9be2f3a69d1ccdc31259fe7b451f902fbbe2927237337bd925f07a3ce92d4

Test source SHA-256:
- qual_c31_acquire_b.c: 08dae22a3cd20c57e20367e2309b233e974ca378e3f946dd98cb84b815e467f9

The synthetic container (/tmp/c31-03b-synthetic.gguf, ~1.9 MB) is generated
by the test at startup; it is not committed.
