# C32-01A implementation and qualification record

## Result

The opt-in observer and isolated C32-01B runner were qualified with model-free
fixtures. C31 regression suites passed after the final observer timing-boundary
change. The CPU-only experimental executable was built and pinned by SHA-256.
The actual runner preflight and its result are recorded in
[`../../evidence/C32-01A/runner-preflight.json`](../../evidence/C32-01A/runner-preflight.json)
and is included in the evidence checksum manifest.

No live campaign was initialized. Model launches: **0**. Metal dispatches:
**0**. The harmless runner fixtures launch only fake gateway/client
subprocesses. The actual non-mutating preflight passed against runner
SHA-256 `d4f54b66163328905285318874284b70c3b68ed9a088fd13e23d47f78f768a40`.
The final runner revision validates pair/call parent-child containment,
ordered selection/pair/continuation timing, and canonical ownership-release
containment. R3 remains STOPPED.

## Validation commands

Final C32 observer and C32-01B runner qualification
(`evidence/C32-01A/qualification-final-v5/`):

```text
sh c/tests/run_c32_01a_qualification.sh <absolute-evidence-output-directory>
```

Result: passed. The script records successful Python compilation, all runner
fixtures, normal C compilation, fail-fast ASan/UBSan compilation, and C32
model-free fixtures with `Q36_GQ_ZC=0` and `Q36_GQ_ZC=1`. The fixture covers
disabled-path identity, canonical observer-only selection, completed
cooperation, nonresident acquisition, refusal, no candidate,
unsupported-phase isolation, post-dispatch failure, interval validity,
capacity exhaustion, finite byte-identical outputs, ordered accumulation,
ownership release, and no cooperative replay. The isolated runner's seven
subprocess fixtures cover four-arm analysis, both launch-pair contrasts,
cache mismatches, malformed/missing/duplicate records, process failure,
interrupted reservations, and refusal before reservation when the complete
remaining budget cannot fit.

Accepted C31 regression qualification:

```text
sh c/tests/run_c31_05a_qualification.sh <evidence-output-directory>
```

Result: passed. It includes `test_c31_opportunity.py`, four preserved C31
acquisition fixtures, normal and ASan/UBSan builds, and `Q36_GQ_ZC=0/1`.
Final command-level outputs are retained under
`evidence/C32-01A/qualification-final-v5/`; earlier failed and retry
directories remain preserved alongside them.

The sanitizer runs use fail-fast AddressSanitizer and UndefinedBehaviorSanitizer
with `detect_leaks=0`. LeakSanitizer was not run. These model-free Apple
Accelerate/OpenMP checks do not qualify Metal, real-model runtime behavior,
multi-slot concurrency, or performance.

## Build and runner

The experimental executable was compiled from committed `c/qwen36.c` using
the inspected CPU-only clang recipe, with `METAL=0` and CCTV disabled. The
non-mutating `make -n qwen36` recipe was inspected from `c/`; the mutating
Make target was not run because it writes the CCTV build-config file. The
executable SHA-256 is `df2730c135bf33db514cabffc853dd3e937d3464b6f6876a062e79704ae92931`.

The runner's harmless process fixtures passed. It requires exclusive campaign
creation, an explicit owner approval for every future launch, four reserved
launch slots at most, bounded per-launch and aggregate artifacts, complete
observer records, workload/cache matching, output identity, process exits,
and service/model/cache restoration. The future campaign remains absent.
The actual non-mutating preflight does not create that campaign. The published
preflight JSON redacts local absolute workspace paths and prompt-cache
filenames/content hashes; its pass result, pinned executable identity, and
configuration shape remain available.

```text
PYTHONDONTWRITEBYTECODE=1 python3 -B c/campaigns/c32_01b/runner.py preflight
```

Result: passed. It verified the assigned branch and baseline, protected local
refs, committed source identity, pinned CPU executable and model/workload
identities, free port/lifecycle markers, and absent live campaign; it reported
four future launch slots, a 3,600-second window, and zero launches consumed.
