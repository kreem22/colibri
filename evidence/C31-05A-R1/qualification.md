# C31-05A-R1 qualification

Implementation: `afeb22359118e10fcb4179b56dadbe51142cc550`, descended from
authorized baseline `edc7ce08a2885448c7dc279c3663b238cacbfb31`.

## F01: phase isolation and accounting

The adjacent path scans candidates only for grouped prompt-prefill calls.
Other grouped phases record unsupported calls but do not scan candidates or
enter cooperative preparation. Independent-process fixture controls exercise
both phases and verify conservation, canonical continuation, finite
byte-identical output, ordering, one attempt, refusal and no replay after
post-dispatch failure. Positive controls complete actual work at `moe_gq_run`;
they include acquired experts and later-position completion.

The bounded conservation relationships, diagnostic scope and precise
partial preparation-timing boundary are in
`c/campaigns/c31_05b/README.md`. Candidate instances are not runtime
eligibility, and a call without a candidate is not a failed dispatch.

## F02: runner and preflight

The actual historical C31-04A parser rejects a C31-05A summary with
`Refusal: preparation diagnostic shape`: its exact preparation-key set does
not include the added timing fields. The historical files were not edited.

`PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c31_05b/test_runner.py`:
27 tests passed, including harmless actual gateway/client subprocesses,
exclusive creation, reservations, immutable attempts, output identity,
lifecycle and restoration controls. Tests cover no candidate, all refusals,
prefix, later and acquired completion, missing/malformed/duplicate diagnostics,
inconsistent accounting, post-dispatch failure, NaN, infinity and negative
timing. The actual adapter parser also accepted five actual C31 summary
variants emitted by the boundary qualification: prefix, later, no-candidate,
refused, and unsupported phase. Historical
`PYTHONDONTWRITEBYTECODE=1 python3 evidence/C31-04A/test_runner.py`: 25 passed.

The actual, non-mutating
`PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c31_05b/runner.py preflight`
exited 0 and passed at implementation HEAD. It verified the executable,
source blob, model/GGUF, workload, client and canonical output identities,
protected local refs, service/port conditions and campaign absence. It
initialized no live campaign and consumed no launches. A compact preflight
record is in `raw/preflight-redacted.json`; the full original record is
retained locally in the archive.

## F03: committed-tree regression qualification

From `c/` at implementation commit:

```
./tests/run_c31_04a_qualification.sh /tmp/c31-05ar1-full-committed
```

Exit 0. The command ledger in `raw/qualification-commands.txt` records the
exact build/run commands and statuses: 11 successful builds, 124 successful
runs and eight expected-failure controls; no unexpected exits, false checks
or sanitizer error markers. It includes the original `qual_c31.c` baseline
and scenario suite and all four acquisition suites, including the expanded
R1 suite, normal and ASan/UBSan, both zero-copy modes.

R1 has one expected resident-only reservation skip with `Q36_GQ_ZC=0`, and
eight skips with `Q36_GQ_ZC=1` because that path lacks the per-slot allocation
or pointer states required by those controls. Both normal and sanitizer runs
report zero failures. Sanitizer builds use
`-fsanitize=address,undefined -fno-sanitize-recover=all`; runs set
`ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. LeakSanitizer was not run;
explicit cache/hold and targeted allocation/free controls remain in place.

`python3 c/tests/test_c31_opportunity.py` passed. The original observation
reconciliation again returned 240 snapshots, 3 first-prefix-compatible, 206
with any adjacent candidate, 203 later-only, and 1,223 candidate instances.

## Experimental executable

The CPU executable at `c/build/c31-05a-r1/qwen36-experimental` has SHA-256
`155d9d887baddc0148a9e46cfc2a74ab3599b87e5c9b2bca9c685a6884b0aec2`.
Rebuilding committed source with the same executable basename produced the
same bytes and digest. An initial rebuild under a different basename differed
because the macOS binary code-signature identifier incorporates the basename;
that unsuccessful comparison and both build logs are retained in the archive.
The canonical production executable was not replaced.

No model launch, Metal dispatch, or live campaign initialization occurred.
