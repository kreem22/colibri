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

---

# C31-03C-R1 — Acquisition Integrity and Qualification Closure (append-only)

**Assignment:** C31-03C-R1
**Status:** COMPLETE for engineering and qualification scope; STOPPED for independent review (not self-accepted).
**Authorized baseline:** `17ed7f1b6d89102e4db90fe89fd1c4200c65f2d8`
**Branch:** `exp/c31-01-cooperative-prefill`
**Implementation commit:** `58eb9edeb299cfbc9e7d4930b3bf8a2c16dad23d`
**Evidence commit:** `145234093949e40fc7d075bb06dd684cfa6c598f`
**Actual remote HEAD (verified via git ls-remote fork):** `145234093949e40fc7d075bb06dd684cfa6c598f`
**Protected branch continuity (verified via git ls-remote fork):**
- feature-C30E-CCTV = `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5` (unchanged)
- review/C30E-F01-ownership = `9b8a4ad8a7c8f289f21fece444238a43fee6e1d3` (unchanged)
- exp/pre-c31-05-phase-workers = `2b468176c9ac0368370fbbc700b426a593185887` (unchanged)

**Engineering agent:** CoffeeTime Brewer collaborative agent (Chit).
**Actual engineering model ID:** `hy4-flash-free` (opencode/hy4-flash-free).
**Provider:** opencode.
**Runtime / harness:** OpenCode in the local experimental worktree
(`/Users/creemac/colibri/worktrees/c31-01a`), clang/Makefile-free
model-free C qualification harness.
**Reasoning mode:** Not exposed by the runtime.
**Session:** FRESH (self-contained assignment; no prior conversation context used).

## Reproduction and closure
- F01 baseline: `F01 result=C31_REFUSED A.busy=1 B.busy=1` (both absent,
  helper-create failure). Corrected: `A.busy=0 B.busy=0`. Independent
  per-expert `C31Ownership` flags; all four residency combinations;
  scratch/helper/slot-allocation failures and rollback; victim eid 0 and
  absent victim -1 sentinel controls; negative control detects an injected
  leak.
- F02 baseline: same-process `dry=0 acquire=1 pair_delta=0 byte_identical=true`
  (cached `c31_dry_mode()`). Corrected: `dry=1 acquire=1 pair_delta=1`.
  Gates evaluated live; four independent processes (A, A2, B, C) with env set
  before first runtime evaluation; positive participation enforced;
  negative control rejects zero pairs with byte-identical output.
- F03: queued and loading pair experts refused; deterministic PILOT
  interleavings; no duplicate publication or index loss.
- F04: busy A and busy B refused; hybrid/weight-pointer conditions preserved;
  post-acquisition pre-dispatch representation verified.
- F05: canonical hits/misses, recency, ehit marks, loads, t_disk, index and
  hold/release reconciled; `c31_diag.preparation` records preparation cost
  separately from completed cooperative execution; refusal followed by
  canonical execution reports nonzero preparation cost.
- F06: experimental-only recoverable `c31_slot_ensure_allocated()` with
  bounded deterministic fault injection; canonical fatal OOM behavior intact.
- F07: preserved C31-03A (50), C31-03B (73), C31-03C (13) suites; R1 suite
  41 checks + 1 skip (ZC=0) / 39 checks + 3 skips (ZC=1); normal and
  fail-fast ASan/UBSan (`-fno-sanitize-recover=all`), all exit 0, no
  sanitizer diagnostics. Sanitizer results do not prove race-freedom.

## Accounting and qualification summary
- Actual completed cooperative pairs in independent-arm qualification: B = 1,
  C = 1, A = 0, A2 = 0; all outputs byte-identical; order trace `[4,11]`
  followed by canonical ascending `[13,14,15,25,28,30,31]`, no replay.
- Ownership conservation: `prep_owned_releases` equals acquired holds on every
  completion, refusal and post-dispatch failure; zero leaked holds in all
  controls.
- Cache accounting: acquisition path matches canonical `expert_fetch` access
  contract; `cache_index_consistent(1)` holds in every control.
- Skipped controls: 1 (ZC=0) / 3 (ZC=1), listed in `evidence/C31-03C-R1/ANALYSIS.md`.
- Archive location: `~/colibri/Colibri-Research-Archive/C31-03C-R1/`.
- Model launches consumed: 0. Metal dispatches consumed: 0.
- Remaining limitations: no real-model or Metal/tier qualification, no
  eligibility expansion, multi-holder concurrency outside single-holder
  invariant; canonical fatal OOM path preserved by source inspection only.
- Blocker / recommended next action: independent review before any
  eligibility expansion; R3 remains STOPPED. STOP FOR INDEPENDENT REVIEW.

**Final publication note:** evidence commit `bd6373da23200e9909ee1be42a1631ea13f7e405`
(handover append + verified archive SHA256SUMS) pushed to
`fork/exp/c31-01-cooperative-prefill`; `git ls-remote fork` verified that HEAD
and all three protected refs unchanged. This handover append records the
verified HEAD at its push boundary; see the mandatory completion report for
the final remote HEAD after this append.
