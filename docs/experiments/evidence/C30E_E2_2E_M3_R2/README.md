# E2.2e-M3-R2 development evidence

This bundle records corrective development only. It is not independent
qualification or acceptance. The independently accepted baseline remains
`4266c15a8053ab32d1079c2f8f764534edd2cd5f`; M4 is not authorized.

## Terminal-finding counterexample

The original implementation was extracted without changing a historical
checkout from `bfe3261d011246f3e8d26325dba1d9dcf8668090` with:

```sh
git show bfe3261d011246f3e8d26325dba1d9dcf8668090:c/c30e_cctv_validator.c > /tmp/c30e-m3-r2-baseline/c30e_cctv_validator.c
```

Its SHA-256 is recorded in `hashes.txt`. The qualified positive fixture
requires 8 findings, including terminal `EVIDENCE_COMPLETE`. At capacity 7,
the historical source reports `truncated=1`, `complete=1`,
`classification=INDETERMINATE`, and no retained terminal finding. Capacities 8
and 9 are untruncated positive results. The exact baseline output is in
`baseline-run.log`.

The isolated historical-source build and bounded run were:

```sh
clang -std=c11 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -DC30E_R2_BOUNDARY_ONLY -DC30E_R2_BASELINE_REPRO -Ic -o /tmp/c30e-m3-r2-baseline/test_baseline /tmp/c30e-m3-r2-baseline/c30e_cctv_validator.c tests/test_c30e_cctv_validator.c
perl -e 'alarm shift; exec @ARGV' 30 /tmp/c30e-m3-r2-baseline/test_baseline
```

Both exit statuses: 0. `baseline-build.log` is empty; `baseline-run.log`
contains the full output.

The permanent v181 regression exercises all three capacities. On the corrected
source, capacity 7 reports `complete=0`, `INDETERMINATE`, and no terminal
finding; capacities 8 and 9 report consistent complete results. See
`fixtures-run.log`.

## Final bounded development verification

Strict build command:

```sh
clang -std=c11 -Wall -Wextra -Werror -Wno-unused-parameter -Ic -o /tmp/c30e-m3-r2-final tests/test_c30e_cctv_validator.c c/c30e_cctv_validator.c
```

Build exit status: 0; compiler output is retained in `strict-build.log`.

Bounded execution command:

```sh
perl -e 'alarm shift; exec @ARGV' 30 /tmp/c30e-m3-r2-final
```

Execution exit status: 0; complete output in `fixtures-run.log` reports 186
passed, 0 failed, `OVERALL: PASS`. This retains v01-v180 and adds v181-v186.

The final source, header, test and executable SHA-256 bindings are in
`hashes.txt`. The exact fresh resource preflight output is in
`resource-preflight.txt`.

## Scope and disposition

R2 changes are limited to the standalone validator, its focused fixtures, this
evidence bundle, the continuation ledger and the authoritative handover.
Recorder/E1 production files are untouched; no dynamic index or scratch
allocation was added. The 64 MiB ceiling remains unchanged. M3-R2 is proposed
for independent review; qualification candidate remains unestablished.
