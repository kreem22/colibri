# C30e E2.1 Phase B2 — controlled standalone runtime qualification

Tested source: `8e3444ba42a8b7c03be24331ddf6cb8894e69b7d` on
`feature-C30E-CCTV`. This is a new source-bound round, not a replacement or
retry of the original 31-fixture execution. Results are pending independent
evidence review and do not constitute full E2.1 acceptance.

## Preflight

The tested commit matched local HEAD and the fork branch. Tracked files were
clean; existing untracked files were preserved. The four E1 production files
had no diff against `ca54aed12a9556d479917631c3cee006e0852ce8`, and
`feature-IQ2_XXS` remained at that commit. The original durable evidence
manifest SHA-256 was
`73635324a11cbf673c0ab1ee57f684aae0b93d4197162ccd12db0bbeb0832ec1`;
all 30 recorded file hashes verified.

The architect authorized execution with Brewer running. At 08:08:00 and
08:08:15 UTC on 2026-12-11, the memory-free indicator was 68% and 67%,
swap used was 903.31 MiB at both samples, and swap-in and swap-out counters
were unchanged (172285 and 457061 respectively). Compressor occupancy was
185128 and 189377 pages of 16384 bytes. The host had 16 GiB physical memory
and 57 GiB available disk. These are brief point samples, not a continuous
resource trace. No service operation was performed.

## Build and execution

Durable directory:
`/Users/creemac/Documents/C30E_evidence/phase_b2_8e3444ba_p6teacwz/`.
`binding.json` records exact source SHA-256 hashes, compiler, host and
preflight details. Build JSON files record the exact argument vectors and
commands; build stdout and stderr are retained. Apple clang 21.0.0
(`clang-2100.4.1.1`) targeted arm64 macOS 27.2.1. No production Makefile
was used. Commands below were run once, with `OUT` set to the durable
directory:

```sh
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=0 -o "$OUT/t01" tests/test_c30e_cctv_compile_off.c
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 -o "$OUT/t02" c/c30e_cctv_observer.c tests/test_c30e_cctv_fixtures.c -lpthread
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_TEST_HOOKS=1 -o "$OUT/t03" c/c30e_cctv_observer.c tests/test_c30e_cctv_hardening.c -lpthread
```

Each executable was invoked once via Python `subprocess.run` with a 30-second
timeout. Exit status, elapsed monotonic time, stdout, stderr and executable
SHA-256 are retained in the corresponding result and log files.

| Executable | Fixtures passed | Exit | Elapsed seconds | SHA-256 |
|---|---:|---:|---:|---|
| `t01` | 1/1 | 0 | 0.875 | `e6abebbe19190a6a3c59eb25bb098d3a28b87ca120d3b1f88ed8098f74fb72dc` |
| `t02` | 14/14 | 0 | 0.347 | `52eaf9d76f4952ba3259b356565e43e38257184f7ff49e10d044441cfed6c5ef` |
| `t03` | 22/22 | 0 | 0.382 | `70ec0b0673c8a6523e1e35ea62137665a8de2cd0275a11c4a4389aeeae5809` |

Total: **37/37 passed**, zero reported failures, skips, or timeouts; no
executable was retried. The B2 evidence `manifest.json` records hashes of
22 files; its SHA-256 is
`48ab7523fe42c5cf191dd71161292e6514631bda08bc399e1949fe09acaaf355`.

## Fixtures 31–37: scope of observed passes

The output reports fixture-level PASS, not individual counter values. The
following values and identities describe assertions exercised by each
passing fixture, rather than separately printed observations.

| Fixture | Coverage and passing assertions |
|---|---|
| 31 | Simulated lifecycle-state injection, not actual concurrent shutdown; abandoned reservation and later recovery. |
| 32 | Actual shutdown interleaving with admitted reserve: refusal and recovery, exact `(pid,0,4100)` and `(pid,1,4101)`, conservation and eventual shutdown. Its isolation preamble passed, but does **not** guarantee shutdown observed nonzero in-flight before reserve resumed; it is not deterministic proof of that guard. |
| 33 | Actual shutdown between reserve and commit: collector bind refused while admission closed, commit refused, abandonment and ACTIVE restoration, then exact `(pid,1,4201)` and conservation. |
| 34 | Actual shutdown with admitted collector: three collected identities `(pid,0,4300)` through `(pid,2,4302)`, refusal, conservation and eventual shutdown. |
| 35 | Scheduler-dependent publication/collection after actual shutdown refusal: identities `(pid,0,4400)` through `(pid,2,4402)`, conservation and eventual destruction. Overlap is not guaranteed by a pass. |
| 36 | Actual destruction and reinitialization: first `(pid,0,4500)`, second `(pid,0,4501)`, final snapshots and second-run conservation. |
| 37 | Scheduler-dependent concurrent producer/collector slot reuse: 200 identities `(pid,0..199,4600..4799)`, conservation and retry reconciliation assertions passed. The retry count is not printed, so its numeric value is not available from this evidence. |

Deterministic schedules exercise selected interleavings, not universal
concurrency correctness. No sanitizer, production build, model launch, binary
replacement or service operation was performed. Stop for independent
evidence review before any further qualification.
