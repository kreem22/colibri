# C31-03C-R1 — Acquisition Integrity and Qualification Closure (working record)

**Authorized baseline:** `17ed7f1b6d89102e4db90fe89fd1c4200c65f2d8` @
exp/c31-01-cooperative-prefill (worktree ~/colibri/worktrees/c31-01a).

**Protected refs (must remain unchanged):**
- feature-C30E-CCTV = 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5
- review/C30E-F01-ownership = 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3
- exp/pre-c31-05-phase-workers = 2b468176c9ac0368370fbbc700b426a593185887

**Objective:** correct the independently identified F01-F07 defects in the
actual integrated acquisition implementation. No redesign, no new
orchestration, no eligibility expansion, no production default changes.

**Opt-in:** COLI_C31_DRY=1 AND COLI_C31_ACQUIRE=1 (evaluated live on every call).

## Phases
- [x] F01 — reproduce hold leak on baseline; independent per-expert ownership;
      four residency combinations; scratch/helper/rollback; sentinel handling.
- [x] F02 — remove cached gate; independent-process A/A2/B/C qualification;
      positive participation controls and negative controls.
- [x] F03 — refuse queued/loading pair experts; deterministic PILOT interleavings.
- [x] F04 — refuse busy A and busy B; preserve representation checks and verify
      post-acquisition pre-dispatch representation.
- [x] F05 — reconcile canonical accounting; preparation counters separate from
      completed cooperative execution.
- [x] F06 — recoverable experimental slot allocation with bounded fault
      injection; canonical fatal behavior untouched.
- [x] F07 — preserve all qualification suites; normal and fail-fast
      ASan/UBSan (-fno-sanitize-recover=all); explicit skips.
- [x] Evidence + publication — archive, separate commits, push, verify.

**Implementation commit:** 58eb9edeb299cfbc9e7d4930b3bf8a2c16dad23d
**Actual remote HEAD:** `bd6373da23200e9909ee1be42a1631ea13f7e405` (fork/exp/c31-01-cooperative-prefill; final publication HEAD in completion report)
**Protected refs verified unchanged:** see handover append.

## Constraints
No real-model launches; no Metal dispatches; no production eligibility expansion;
no production default changes; no CCTV/R3 changes; preserve Brewer config/state.
R3 remains STOPPED. STOP FOR INDEPENDENT REVIEW.
