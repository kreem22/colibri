# C31-03C-R1 — actual commands and exit outcomes

All commands executed from `c/` in `/Users/creemac/colibri/worktrees/c31-01a`
@ implementation commit `58eb9edeb299cfbc9e7d4930b3bf8a2c16dad23d`.

## Reproduction before correction (committed baseline 17ed7f1b)

```
clang -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/repro_f01_f02.c \
  -o build/repro-f01-f02 \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl
Q36_GQ_ZC=0 ./build/repro-f01-f02
```
Exit 0; output in `baseline/repro_baseline_F01_F02.stdout.txt`:
`F01 result=C31_REFUSED A.busy=1 B.busy=1`;
`F02 same_process dry=0 acquire=1 ... pair_delta=0 byte_identical=true`.

## Normal and fail-fast ASan/UBSan qualification driver

```
./tests/run_c31_03c_r1_qualification.sh <raw-output-dir>
```
The script logs every build and run command plus its exit code to
`raw/commands.txt` and writes raw stdout (JSONL) and stderr separately.
Common flags: `-O1 -g -fno-omit-frame-pointer -Xclang -fopenmp
-I/opt/homebrew/opt/libomp/include`; link `-lm
-L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl`.
Sanitizer builds add `-fsanitize=address,undefined -fno-sanitize-recover=all`
to both compile and link; sanitizer runs set
`ASAN_OPTIONS=detect_leaks=0:halt_on_error=1`
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`.
Each suite runs with `Q36_GQ_ZC=0` (pread) and `Q36_GQ_ZC=1` (zero-copy mmap).

| Run (raw file prefix) | ZC=0 normal | ZC=0 ASan/UBSan | ZC=1 normal | ZC=1 ASan/UBSan |
|---|---|---|---|---|
| qual_c31_acquire (C31-03A preserved) | 50 pass, exit 0 | 50 pass, exit 0 | 50 pass, exit 0 | 50 pass, exit 0 |
| qual_c31_acquire_b (C31-03B preserved) | 73 pass, exit 0 | 73 pass, exit 0 | 73 pass, exit 0 | 73 pass, exit 0 |
| qual_c31_acquire_c (C31-03C preserved) | 13 pass, exit 0 | 13 pass, exit 0 | 13 pass, exit 0 | 13 pass, exit 0 |
| qual_c31_acquire_r1 (R1) | 41 pass + 1 skip, exit 0 | 41 pass + 1 skip, exit 0 | 39 pass + 3 skips, exit 0 | 39 pass + 3 skips, exit 0 |

No `AddressSanitizer`, `UndefinedBehaviorSanitizer`, or `runtime error:`
diagnostic appeared in any stderr file. Skipped controls are recorded as
`{"kind":"skip",...}` lines and are not counted as passing checks.

## Corrected independent F01/F02 reproduction

```
clang -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/repro_f01_f02.c \
  -o build/c31-03c-r1/repro-f01-f02-corrected \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl
Q36_GQ_ZC=0 ./build/c31-03c-r1/repro-f01-f02-corrected
```
Exit 0; `raw/repro_f01_f02_corrected.stdout.txt`:
`F01 result=C31_REFUSED A.busy=0 B.busy=0`;
`F02 same_process dry=1 acquire=1 ... pair_delta=1 byte_identical=true`.

## Executable SHA-256 (from `raw/executable-sha256.txt`)

```
2881b8c4b426976d81d6e2199725e0759f55d3cf5254d0dcaebc499a01dd09fa  build/c31-03c-r1/qual-c31-acquire
e86c491523677ca11182125e140f4e34e80b294adb8e8ce298478e69bd04785a  build/c31-03c-r1/qual-c31-acquire-asan
cd7703037f51f6655eb62b0bb865935b2d4fd44727f9464d1448da59968c6d23  build/c31-03c-r1/qual-c31-acquire-b
f7013961c32d78c99a7c6489f4ce7111f4ff2bc1a97362e25af94d5a982554b5  build/c31-03c-r1/qual-c31-acquire-b-asan
0e6306551de98c7060d852d8bc4225aa8df557db1313a046a2d9490f0c23b257  build/c31-03c-r1/qual-c31-acquire-c
0382ba90002e8ec5a48d5a0e7297b51404be42b70596a4f004ad3bea3a71b0d7  build/c31-03c-r1/qual-c31-acquire-c-asan
c7e7cc98a419e70db9bef1b20750e99f424251a03faa8d34fc7038da4d4f334a  build/c31-03c-r1/qual-c31-acquire-r1
0b37b723d8558b0e488d48027075b7075c73d99816d3241d076973eef3127fa1  build/c31-03c-r1/qual-c31-acquire-r1-asan
```

Baseline reproduction executable:
`440eb5e3c8be77933ade5b37a317766fa8d0c0018f1cf87894bddd31c57ef1f8`.
