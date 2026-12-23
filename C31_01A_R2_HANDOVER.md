# C31-01A-R2 — Handover

**Assignment:** Canonical Isolation and Workforce Budget Closure
**Status:** COMPLETE for the engineering and qualification scope; STOPPED for independent review.
**Branch:** `exp/c31-01-cooperative-prefill`
**Authorized baseline:** `d6bb19173e74edad11e4926ee3e3502ce8c664cb`
**Implementation commit:** `b8cf6c2a59fbeab9742ed7739654a2749e527fa5`
**Evidence publication commit:** recorded in `C31-01A-R2/evidence-commit.txt` in the research archive.
**Engineering agent:** CoffeeTime Brewer collaborative agent (Chit).
**Actual engineering model ID:** `qwen/qwen4-35b-a3b` (effective configured model).
**Engineering provider:** Not exposed by the runtime; routed via the CoffeeTime Brewer harness.
**Runtime / harness:** CoffeeTime Brewer session in the local experimental worktree; clang/Makefile build and the model-free C qualification harness.
**Reasoning mode:** Not exposed by the runtime.
**Session:** FRESH (self-contained assignment; no prior conversation context used).

## Finding reconciliation

- **F01 — Workforce budget authority:** the admission check in
  `c31_pair_attempt()` required only `prev_threads >= 3` while the experimental
  path requests two teams of three threads (aggregate 6). Reproduced against the
  authorized committed baseline `d6bb1917`: worker budgets 3, 4, 5 were admitted
  to a six-thread operation. Corrected to require an explicitly sufficient
  six-worker budget (`prev_threads >= 6`); the redundant `prev_threads < 1`
  check is subsumed and removed. No dynamic workforce selector. OpenMP
  availability, nested-execution, dynamic-team, thread-limit, processor-count,
  and invoking-thread restoration checks are preserved. The invariant is stated
  in-source: the C31 experimental path must not increase the authorized
  computational budget; requested team sizes are not measured physical core
  occupancy. Budgets above six remain eligible (minimum threshold).
- **F02 — Canonical execution isolation:** the complete production-source diff
  against the protected feature baseline `0c6f18b4` was inspected. The only
  pre-existing function modified is the shared `ehit_mark()`; every other C31
  change is a pure insertion or is gated behind `c31_dry_mode()` /
  `c31_completed`. The `ehit_mark()` hardening is identified and justified as
  shared defensive hardening that must remain reachable in canonical mode (the
  experimental path requires its checked return; isolating it would reintroduce
  a data race and an allocation-failure SIGSEGV, both prohibited). Canonical
  numerical preservation is confirmed (success path byte-identical); canonical
  failure-path preservation is explicitly disclosed as changed (hardened), not a
  no-op.

## Qualification and executable

Canonical references were regenerated from the committed pre-C31 baseline
`0c6f18b4` and matched the R1 references exactly. The F01 admission discrepancy
was reproduced against the uncorrected committed baseline before correction.
The complete R2 attempt is:

`~/colibri/Colibri-Research-Archive/C31-01A-R2/attempt-20261223T043912Z-r1/`

- Normal qualification (committed tree): **27/27** scenario outcomes matched
  expectations (25 passed with status 0; `join-fail` and `fatal-body` exited 1
  as expected). The 25 C31-01A-R1 scenarios are preserved; `wbudget` and
  `wbudget-limit` are new.
- Fail-fast ASan/UBSan qualification (committed tree): **27/27** scenario
  outcomes matched expectations, with no AddressSanitizer or UBSan diagnostic.
- Sanitizer limitation: ASan leak detection was disabled (`detect_leaks=0`); no
  leak qualification is claimed. Dedicated allocation-tracking controls passed.
- Production experimental executable built from the committed implementation
  tree; SHA-256
  `03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f`. The
  installed canonical executable was not replaced. No model was loaded or
  launched; no inference was run; no Metal dispatch occurred.
- Build command: `cd <attempt>/source/c && make qwen36 CC=clang METAL=0 C30E_CCTV_ENABLED=0 C30E_CCTV_METAL_ENABLED=0`

See the attempt's build logs, source/reference/executable identities, F01
reproduction, worker-budget qualification matrix, canonical isolation audit,
per-scenario normal and sanitizer records, and verified SHA256SUMS.

## Continuity, limits, and gate

The experimental branch, authorized baseline, protected feature baseline, CCTV
checkpoint, and PRE-C31 checkpoint remain present locally. The protected remote
feature/CCTV/PRE-C31 refs were verified unchanged before and after publication.
No push of protected branches, no merge, no CCTV change, no production
configuration change, and no canonical executable replacement occurred. The
pre-existing untracked `c/.c30e-cctv-build-config` is preserved. Earlier
research artifacts and failed attempts remain archived.

**C31-01B readiness:** the existing opt-in diagnostics
(`COLI_C31_DIAG=1`) discriminate experimental attempts, eligibility refusals
(with reasons), successfully completed cooperative pairs, cooperative groups,
canonical continuation groups, and post-dispatch failures. An experimental run
with zero completed cooperative pairs must NOT be interpreted as a performance
measurement of cooperative execution. C31-01B is NOT AUTHORIZED; independent
review and subsequent explicit authorization are required. C31-01B was not
commenced. R3 remains STOPPED (one attempt consumed, three remaining).

**Remaining limitations:** No real model or GGUF load-path execution was
performed; no real inference or performance measurement was performed; requested
OpenMP team sizes are not measurements of actual in-kernel teams or physical
core occupancy; ASan leak detection was disabled; the qualification is focused
and does not establish race-freedom outside its exercised controls.

**Model launches consumed:** 0.
**Metal dispatches consumed:** 0.
**Blocker:** Independent review before any C31-01B authorization.