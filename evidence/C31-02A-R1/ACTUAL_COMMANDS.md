# C31-02A-R1 actual qualification commands

All commands ran from the committed `359e04d?` implementation baseline plus
R1 implementation commit `8a01a8ae`.

```sh
cd c
clang -DC31_QUAL_BASELINE -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/qual_c31.c \
  -o build/c31-02a-r1/qual-c31-baseline-postcommit \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl
clang -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/qual_c31.c \
  -o build/c31-02a-r1/qual-c31-normal-postcommit \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl
clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -Xclang -fopenmp \
  -I/opt/homebrew/opt/libomp/include tests/qual_c31.c \
  -o build/c31-02a-r1/qual-c31-asan-ubsan-postcommit \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl \
  -fsanitize=address,undefined
ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
  env -u COLI_C31_DRY -u COLI_C31_DIAG -u COLI_C31_OPPORTUNITY_OBS \
  build/c31-02a-r1/qual-c31-asan-ubsan-postcommit observer \
  build/c31-02a-r1/refs
python3 c/tests/test_c31_opportunity.py
python3 c/tests/analyze_c31_opportunity.py c/tests/c31_opportunity_fixture.jsonl
```
