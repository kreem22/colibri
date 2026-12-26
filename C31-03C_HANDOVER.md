# C31-03C — Handover

**Assignment:** Guarded Acquisition Integration and Safety Closure
**Status:** COMPLETE for the engineering and qualification scope; STOPPED for independent review.
**Branch:** `exp/c31-01-cooperative-prefill`
**Authorized baseline:** `e2b7c87da4345b8657670f9c550c362fa4e95ed3`
**Implementation commit:** `0e68e743` (repo)
**Test commit:** `f37ee7d4` (repo)
**Evidence commit:** `c8c5a4db` (repo)
**Actual remote HEAD:** `f01d0989cd906011e5de9b131eff496e1ae126ff` (fork/exp/c31-01-cooperative-prefill)
**Engineering agent:** CoffeeTime Brewer collaborative agent (Chit).
**Actual engineering model ID:** `thinkingmachines/inkling-2-mini` (effective configured model).
**Engineering provider:** Not exposed by the runtime; routed via the CoffeeTime Brewer harness.
**Runtime / harness:** CoffeeTime Brewer session in the local experimental worktree; clang/Makefile build and the model-free C qualification harness.
**Reasoning mode:** Not exposed by the runtime.
**Session:** FRESH (self-contained assignment; no prior conversation context used).

## Finding reconciliation

- **F01 — Admission defect:** cap=1, A=3 absent, B=7 resident: c31b_admission()
  returned ADM_OK; acquiring A evicted B; holding A left no victim for B;
  observed "qwen36: layer 0: all 1 expert slots held, none loading" exit 1.
  Fixed: c31_admission_locked() establishes simultaneous securability — A's
  acquisition must not evict B's resident slot, and B must be securable after
  A is held. cap=1: refuse. cap=2, B LRU: refuse. cap=2, B most recent: admit.
- **F02 — Ownership contract:** reservation and hold happen under a single
  lock hold (g_pilot_mx). Resident experts are held under the lock. Absent
  experts are reserved (slot marked loading) under the lock; PILOT cannot
  evict reserved slots. Load happens outside the lock (canonical). Publish and
  hold happen under the lock after the load. Race scope: the single-holder
  invariant.
- **F03 — Accounting separation:** ownership validation (slot_indexed, busy,
  gq_slot_W) is separate from accounting (hits/misses). Exactly one logical
  demand access per required expert: resident = 1 hit, absent = 1 miss.
  c31_cache_commit is NOT called in the acquisition path (it records 2 hits
  for the resident-only pair mechanism).
- **F04 — Dispatch boundary:** C31_REFUSED (pre-dispatch refusal), C31_COMPLETED
  (success), C31_FAILED (post-dispatch failure). Pre-dispatch refusal permits
  canonical continuation. Post-dispatch failure never becomes a refusal that
  permits replay. Scratch and cache ownership are not released while helper
  completion remains unestablished. pthread join-failure handling, kernel
  initialization and accumulation ordering are preserved.
- **F05 — Integrated qualification:** moe_gq_run with COLI_C31_DRY=1 AND
  COLI_C31_ACQUIRE=1. Byte-identical output vs canonical reference (all experts
  resident). Hold/release conservation. Access accounting. Realistic top-8
  routing (12 rows, 9 nonempty groups, pair = first two groups in canonical
  ascending order). Preserved eligibility restrictions.

## Qualification

- C31-03A preserved suite (normal + ASan): 50/50 pass, exit 0.
  NOTE: the C31-03A narrative claims 51 checks; the committed evidence files
  contain 50 checks. This discrepancy is preserved and reported, not silently
  corrected.
- C31-03B preserved suite (normal + ASan): 73/73 pass (normal), 72/72 + 1
  skipped (ASan), exit 0.
- C31-03C suite (normal + ASan, both ZC modes): 13/13 pass, exit 0.

## Continuity, limits, and gate

The experimental branch, authorized baseline, protected feature baseline,
CCTV checkpoint, and PRE-C31 checkpoint remain present locally. The protected
remote feature/CCTV/PRE-C31 refs were verified unchanged before and after
publication. No push of protected branches, no merge, no CCTV change, no
production configuration change, and no canonical executable replacement
occurred.

**C31-03C readiness:** NOT AUTHORIZED for eligibility expansion. Independent
review and subsequent explicit authorization are required. R3 remains STOPPED.

**Model launches consumed:** 0.
**Metal dispatches consumed:** 0.
**Blocker:** Independent review before any eligibility expansion.
