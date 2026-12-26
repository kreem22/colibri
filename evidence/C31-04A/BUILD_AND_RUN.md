# C31-04A build and qualification record

## Implementation executable

Pinned implementation revision:
`777ca8c2c04fc6d01d967ac71f26883795f0b4f0`.

The experimental executable was built from that committed `c/qwen36.c` using
the production CPU build profile from `c/Makefile`, with output directed
outside the worktree so the pre-existing untracked
`c/.c30e-cctv-build-config` remained untouched:

```sh
cd c
clang -O3 -Xclang -fopenmp -I/opt/homebrew/opt/libomp/include \
  -Wall -Wextra -Wno-unused-parameter -Wno-misleading-indentation \
  -Wno-unused-function qwen36.c \
  -o "$HOME/colibri/Colibri-Research-Archive/C31-04A/build/qwen36-experimental" \
  -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate
```

Executable SHA-256:
`00a2e07cb862bc4f4622dcff624e544e21cd20c9c6107411f0740caaefc1436e`.
The runner pins both this digest and the full implementation revision.

## Original and acquisition qualifications

From `c/`, the final complete run was:

```sh
./tests/run_c31_04a_qualification.sh \
  ../evidence/C31-04A/raw/qualification-20261226-r4
```

The driver rebuilt the original `qual_c31.c` baseline/normal/sanitized
executables and the preserved `qual_c31_acquire`,
`qual_c31_acquire_b`, `qual_c31_acquire_c`, and `qual_c31_acquire_r1`
executables. It exercised the original scenario controls with both
`Q36_GQ_ZC=0` and `Q36_GQ_ZC=1`; normal and ASan/UBSan results are recorded
independently. The deliberate `join-fail` and `fatal-body` negative controls
must exit nonzero with their expected fatal marker; all eight expected-failure
runs did so and had no ASan/UBSan error marker. The `wbudget-limit` control
uses `OMP_THREAD_LIMIT=5 OMP_NUM_THREADS=6`.

The preserved acquisition suite results were:

| Suite | Checks per run | ZC=0 skips | ZC=1 skips | Result |
|---|---:|---:|---:|---|
| `qual_c31_acquire` | 50 | 0 | 0 | normal and ASan/UBSan pass |
| `qual_c31_acquire_b` | 73 | 0 | 0 | normal and ASan/UBSan pass |
| `qual_c31_acquire_c` | 13 | 0 | 0 | normal and ASan/UBSan pass |
| `qual_c31_acquire_r1` | 48 / 41 | 1 | 8 | normal and ASan/UBSan pass |

R1 checks require all four independent subprocess arms A, A2, B, and C to
exit successfully. B (resident-only) and C (acquisition enabled) each record
one completed pair, positive participation, and byte-identical output against
their canonical counterpart. The zero-pair negative control is rejected.
ZC-specific skips are reported as skips, not passes.

The second-slot-allocation control with `Q36_GQ_ZC=0` sets the ordinal fault
counter to 2. It observes two allocation attempts, one successful allocation,
one free, two reservation rollbacks, an unchanged seven-slot cache occupancy,
no loading/empty reservation, consistent expert index, no held target slots,
and byte-identical canonical continuation. The second-scratch-allocation
control also observes two attempts, one success and one free; both loaded
expert holds are released and canonical continuation is byte-identical.

Sanitizer builds use `-fsanitize=address,undefined -fno-sanitize-recover=all`;
runs use `ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. macOS leak detection was
not enabled; the targeted rollback controls use explicit allocation/free
counters and cache/hold assertions. This is not a LeakSanitizer result.

The final raw command log, per-run stdout/stderr, and executable digests are
in `raw/qualification-20261226-r4/`. Earlier C31-04A `r1`, `r2`, and `r3`
runs are retained for audit under
`~/colibri/Colibri-Research-Archive/C31-04A/preliminary/`; they are
preliminary and superseded by `r4`.

## Campaign infrastructure

Harmless real subprocess fixtures:

```sh
python3 evidence/C31-04A/test_runner.py
```

Result: 25 tests passed. These exercise positive participation, valid
zero-participation classification, refusal diagnostics, workload/output
identity checks, explicit A/B switch values, runner budget/ledger handling,
artifact preservation, child-process lifecycle and failure handling.

The actual real-model preflight was run separately with:

```sh
python3 evidence/C31-04A/runner.py preflight
```

It passed. The captured report is
`~/colibri/Colibri-Research-Archive/C31-04A/preflight.json`; it reports
`live_campaign_initialized=false`, `launches_consumed=0`, and
`future_launch_budget=2`. It verifies protected refs, branch/baseline ancestry, committed engine source,
experimental executable digest, reference runner digest, model/GGUF/workload/
client identities, port and service files, and campaign absence. It did not initialize the campaign or launch a model.

The prepared future comparison uses the same pinned executable, model,
workload, client, six-worker configuration and deterministic
`pattern,natural` request order in both arms. Arm A explicitly sets
`COLI_C31_DRY=0` and `COLI_C31_ACQUIRE=0`; Arm B explicitly sets both to `1`.
It has a two-launch budget, no retry path, cold-request and canonical output
identity checks, and post-run service/cache restoration checks. Native prefill
timings are descriptive only; a single A/B pair cannot establish performance.
A valid zero-pair result is classified `no_participation`, never a performance
success. No live campaign initialization, model launch, or Metal dispatch was
performed.
