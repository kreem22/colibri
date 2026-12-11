# E2.1 targeted in-flight guard qualification

Reviewed and tested source: `e817e3c5fde0283fa7d975d6894486ae51fe31cd`.
This is a separate targeted round; earlier qualification results remain
bound to their original source revisions.

## Preflight

HEAD and the fork branch matched the reviewed commit, tracked files were
clean, `feature-IQ2_XXS` remained at `ca54aed1`, and the four E1 production
files matched that baseline. Existing untracked files were preserved. The
first-execution, B2 and Phase C manifests and all 30, 22 and 48 respective
entries verified.

On the 16 GiB host, an initial 15-second sample showed 57–58% memory-free,
249.25 MiB swap used, no change in swap-in/out counters and 53 GiB available
disk. Additional 15-second samples immediately before each configuration
are recorded in the evidence: normal 58–58%, ASan+UBSan 58–59%, TSan
58–58%; swap-in deltas were 0, 0 and 8 pages, and swap-out deltas were
zero. Brewer was not disturbed.

## Targeted results

Each configuration built one standalone executable and ran it once with
`--fixture-32`, under a 60-second timeout. All exited zero with one fixture
PASS and no failures, skips, timeouts, sanitizer findings or retries.

| Configuration | Elapsed seconds | Executable SHA-256 |
|---|---:|---|
| Normal | 0.656 | `6919f0e9f39bcb04b4cff1017018f1ead210e9502d162e3b0c1620b5dcfbecb2` |
| ASan+UBSan | 0.765 | `08915731601018d088ff809d1069085dfcff255a73aeae7c9b71dd6eebf86cea` |
| TSan | 1.072 | `141884bf7d94be0d189831e3360d611aaaec19849f12f8d313ee73c9cf7c261e` |

The fixture emits a single combined PASS, not separate A/B result lines.
That PASS requires the source assertions for both isolation schedules to
succeed before the original fixture 32 schedule runs:

* **A:** the real shutdown drain condition observes nonzero in-flight while
  reserve remains paused; after reserve completes its retired-ring access,
  shutdown succeeds and final accounting records the access.
* **B:** reserve remains paused through the bounded drain; actual shutdown
  returns BUSY, its refusal observation sees nonzero in-flight, and ACTIVE is
  restored. After release, exact live accounting and conservation hold and
  quiescent shutdown succeeds. Other refusal preconditions are excluded by
  the constructed lifecycle and accounting checks.
* **Original schedule:** actual shutdown refuses an outstanding reservation;
  subsequent publication, exact identities `(pid,0,4100)` and
  `(pid,1,4101)`, conservation and eventual shutdown pass.

The recorded assertions establish these selected schedules, not universal
concurrency correctness. Sanitizer runs detect only issues observable within
their supported instrumentation and executed paths.

## Evidence

The unique durable directory is
`/Users/creemac/Documents/C30E_evidence/inflight_e817e3c5__tob5upy/`.
It contains source and executable hashes, compiler and host information,
complete build commands, sanitizer options, per-configuration resource
samples, stdout, stderr, statuses and elapsed times. The ASan+UBSan and TSan
flags and options match Phase C; no diagnostic suppressions were supplied.
Its 25-entry `manifest.json` has SHA-256
`d289c7fea798dd05136008f365398303d8b5f9373a302138925124a8cfe8b702`.

No production build, model launch, service operation or source repair was
performed. Stop for final independent E2.1 acceptance review.
