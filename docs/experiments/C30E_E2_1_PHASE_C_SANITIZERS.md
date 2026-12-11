# C30e E2.1 Phase C — standalone sanitizer qualification

Tested source `8e3444ba42a8b7c03be24331ddf6cb8894e69b7d`, at
documentation HEAD `5fadca179e0f7dc3e36f06fe9fc996f72997e452`. Only the
B2 documentation differs between these commits. Tracked source was clean,
the four production files matched E1 baseline `ca54aed1`, and
`feature-IQ2_XXS` remained at that baseline. Existing untracked files were
left alone. The B2 manifest and all 22 entries, and the first-execution
manifest and all 30 entries, verified before execution.

## Resources and isolation

Brewer could remain running; no service operation was performed. A process
name check found no Colibri process and a listener check found none on ports
8001–8003. These are point-in-time checks, not continuous monitoring.

| Preflight, UTC 2026-12-11 | Free indicator | Swap used | Swap-in delta | Swap-out delta |
|---|---:|---:|---:|---:|
| C1, 08:12:07–08:12:22 | 74% → 74% | 273.25 MiB | 28 | 0 |
| C2, 08:13:02–08:13:17 | 74% → 74% | 273.25 MiB | 0 | 0 |

The 16 GiB host had 58 GiB available disk. Full resource samples are
retained with the evidence.

## Builds and results

Apple clang 21.0.0 (`clang-2100.4.1.1`) on arm64 macOS 27.2.1 compiled
three separate standalone executables for each configuration; no production
Makefile was invoked. C1 used `-O1 -g -fno-omit-frame-pointer
-fsanitize=address,undefined -fno-sanitize-recover=all`. C2 separately used
`-O1 -g -fno-omit-frame-pointer -fsanitize=thread`. Exact build argument
vectors, source hashes, compiler and host details are in the evidence.
`ASAN_OPTIONS=halt_on_error=1`,
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`, and
`TSAN_OPTIONS=halt_on_error=1` were used in their respective configurations;
inherited sanitizer options and `DYLD_INSERT_LIBRARIES` were cleared. No
diagnostic suppressions were supplied.

Each executable was run once under a 60-second timeout:

| Configuration | Compile-disabled | Base | Hardening | Total |
|---|---:|---:|---:|---:|
| C1 ASan+UBSan | 1/1, 0.590 s | 14/14, 0.411 s | 22/22, 0.414 s | 37/37 |
| C2 TSan | 1/1, 1.037 s | 14/14, 0.434 s | 22/22, 0.424 s | 37/37 |

All six runs exited zero, with no reported sanitizer findings, failures,
skips or timeouts. No executable was retried. `otool -L` records ASan runtime
linkage for C1 and TSan runtime linkage for C2; no unsupported runtime
condition was reported in these runs. This establishes the observed
configuration worked, not that every sanitizer capability or execution path
was exercised.

## Evidence and limitations

Durable artifacts are in
`/Users/creemac/Documents/C30E_evidence/phase_c_5fadca17_20261211T0812Z/`:
source and executable hashes, exact commands, settings, build and execution
stdout/stderr, statuses, timing, resource samples, runner and linkage.
`manifest.json` contains 48 file hashes; its SHA-256 is
`a31463c7cdce78731690ea025b91321aff418bab9e9d2fb691b088563a5ed097`.

Fixture 31 uses simulated lifecycle-state injection. Fixtures 32–34 use
actual shutdown interleavings; fixtures 35 and 37 have scheduler-dependent
coverage. Fixture 32's isolation preamble does not guarantee shutdown
observed nonzero in-flight before reserve resumed. Sanitizer success does
not resolve that limitation or prove universal concurrency correctness.
No recorder or fixture changes, production builds, model launches or
service operations were performed. Stop for independent review before final
E2.1 acceptance.
