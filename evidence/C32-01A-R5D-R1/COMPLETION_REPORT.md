# C32-01A-R5D-R1 Evidence and Handoff

## Scope and disposition

- Assignment: C32-01A-R5D-R1 — Native-to-Parser Contract Closure.
- Authorized baseline: `6c71aac9af8618237c0379ea625a39ef07992fe8`.
- Branch: `exp/c31-01-cooperative-prefill`.
- Implementation commit: `e4a6e4b9172abe8dcbe57c7fa14773e3cc1425b0`.
- Review status: pending independent review.
- No model launch, Metal dispatch, live campaign initialization, production
  binary replacement, or protected-branch update was performed.

## Native-to-parser closure

- F01: all 28 distinct original native records across ZC=0 and ZC=1 were
  accepted by the actual parser. The two refusal-after-preparation records
  remain refusals and are classified `refusal_with_acquisition`; they are not
  counted as completed pairs.
- F02: focused tests cover the causal-victim-slot mutation and incomplete
  absent-expert acquisition mutation. Both malformed histories are rejected.
- F03: the native analyzer control preserves 7 completed, 4 canonical, 2
  refused, and 1 no-candidate outcomes. It reports 11 valid calls, 2 refusal
  mismatches, 7 matching completed pairs, and combined coverage 11/13.
- The complete 43-test runner suite passed. Native C32 qualification passed
  for normal and ASan/UBSan builds with ZC=0/1.

## Legacy qualification and preflight

- C31-03C-R1 and C31-04A qualification commands passed.
- C31-05A's full script stopped after a normal ZC=0 run of
  `qual-c31-acquire-r1` segfaulted. A narrow repeat of that executable with
  ZC=0 exited 0 and produced the preserved rerun output under
  `c31-05a/repro/`. Since the failure did not reproduce, the corresponding
  ASan/UBSan rerun was not run. The complete C31-05A matrix therefore remains
  unverified; the transient failure is retained for independent review.
- Preflight passed with `live_campaign_initialized=false`,
  `launches_consumed=0`, `future_launch_budget=4`, and engine SHA-256
  `29c22a9d61d02f8eb4f3e61e574d4572c495fa77f164efe443f57d00092bc2e0`.

## Key evidence

- `native-qualification/native-parser-conformance.json`
- `native-qualification/native-analyzer-control.json`
- `preflight.json`
- `c31-03c-r1/`, `c31-04a/`, and `c31-05a/` qualification records
- `c31-05a/repro/` exact rerun stdout, stderr, and exit status

All copied evidence files are covered by `SHA256SUMS`. The external source
archive remains at `~/colibri/Colibri-Research-Archive/C32-01A-R5D-R1/`.

STOP FOR INDEPENDENT REVIEW.
