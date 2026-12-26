# C31-03C — Guarded Acquisition Integration and Safety Closure (working record)

**Baseline (verified):** e2b7c87da4345b8657670f9c550c362fa4e95ed3 @
exp/c31-01-cooperative-prefill (worktree ~/colibri/worktrees/c31-01a).

**Protected refs (must remain unchanged):**
- feature-C30E-CCTV = 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5
- review/C30E-F01-ownership = 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3
- exp/pre-c31-05-phase-workers = 2b468176c9ac0368370fbbc700b426a593185887

**Objective:** move the qualified acquisition concept into one guarded
experimental execution path. No production default changes.

**Opt-in:** COLI_C31_DRY=1 AND COLI_C31_ACQUIRE=1.

## Phases
- [x] F01 — reproduce admission defect (cap=1, A absent, B resident); fix simultaneous securability.
- [x] F02 — ownership/atomicity contract (reservation under lock).
- [x] F03 — accounting separation (one logical demand access per expert).
- [x] F04 — dispatch boundary (REFUSED/COMPLETED/FAILED; no replay after post-dispatch failure).
- [x] F05 — integrated qualification via moe_gq_run.
- [x] Qualification — preserve C31-03A/B controls; normal + fail-fast ASan/UBSan.
- [x] Evidence + publication — archive, commits, push, verify.

**Actual remote HEAD:** `858c0778e4267ae9edc2ae32ec1bfbfb82f0cd5b` (fork/exp/c31-01-cooperative-prefill)
**Protected refs verified unchanged:**
- feature-C30E-CCTV = 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5
- review/C30E-F01-ownership = 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3
- exp/pre-c31-05-phase-workers = 2b468176c9ac0368370fbbc700b426a593185887

## Constraints
No real-model launches; no Metal dispatches; no production eligibility expansion;
no production default changes; no CCTV/R3 changes; preserve Brewer config and state.
