# C31-03B — Handover

**Assignment:** Cooperative Expert Acquisition Contract Closure
**Status:** COMPLETE for the engineering and qualification scope; STOPPED for independent review.
**Branch:** `exp/c31-01-cooperative-prefill`
**Authorized baseline:** `89fb19d5cfadf1e45974bb3ab3cdc454fa39b97d`
**Implementation commit:** recorded in `evidence/C31-03B/implementation-commit.txt` (repo) and in the archive.
**Evidence publication commit:** recorded in the research archive (`~/colibri/Colibri-Research-Archive/C31-03B/evidence-commit.txt`) after publication.
**Engineering agent:** CoffeeTime Brewer collaborative agent (Chit).
**Actual engineering model ID:** `thinkingmachines/inkling-2-mini` (effective configured model).
**Engineering provider:** Not exposed by the runtime; routed via the CoffeeTime Brewer harness.
**Runtime / harness:** CoffeeTime Brewer session in the local experimental worktree; clang/Makefile build and the model-free C qualification harness.
**Reasoning mode:** Not exposed by the runtime.
**Session:** FRESH (self-contained assignment; no prior conversation context used).

## Finding reconciliation

- **F01 — Canonical acquisition fidelity:** the fixture is a bounded
  file-backed synthetic GGUF expert-packed-v1 container (one layer, 32
  experts, IQ2_XXS gate/up + IQ3_XXS down, HIDDEN=256, INTER=256). The
  REAL canonical acquisition path is exercised end-to-end: gguf_open +
  gguf_map_experts, expert_fetch hit/miss (slot_ensure_allocated /
  slot_victim / cache_hide / real load_expert_merged / cache_publish /
  slot_hold), pilot_realload for the queued fixture, loaded bytes verified
  byte-identical to the file's deterministic slabs in both pread and
  zero-copy mmap modes. No second implementation of the acquisition
  algorithm is qualified.
- **F02 — Ownership and admission safety:** a conservative single-lock
  admission predicate (c31b_admission) refuses unsafe acquisitions BEFORE
  any cooperative dispatch and without relying on the canonical all-held
  exit(1). Race scope is the single-holder invariant (only the moe thread
  holds; PILOT never holds; no tier) — documented, not assumed. 11
  discriminating controls: both resident, A resident + B absent, both
  absent, full cache with valid victim, A held + B queued, insufficient
  capacity, second-acquisition failure, queued-forever, busy-B,
  conservation on refusal, allocation failure (canonical exit(1), forked
  child; skipped under ASan/ZC=1).
- **F03 — Combined acquisition and cooperation:** acquired experts are
  dispatched through the REAL cooperative helper mechanism (c31_helper_once
  + pthread_create/join fence, caller body on the invoking thread, both
  3-thread teams, aggregate requested 6, post-dispatch revalidation via
  c31_cache_commit, accumulation A→B after verified join, both holds
  released). Fixture: realistic top-8 routing (12 rows, 9 nonempty
  groups, pair = first two groups in canonical ascending order — e1=4,
  e2=11 — remaining 7 groups all IDs > 11). Pair experts non-resident ->
  acquired; remaining 7 groups processed by the REAL moe_gq_run. Controls:
  pair completed via helper, budget restored, pair published and released,
  no replay (pair entries excluded from continuation routing),
  continuation finite and BYTE-IDENTICAL to the canonical reference,
  body-failure path (no partial accumulation, holds released, no canonical
  replay).
- **F04 — Cache economics:** measured from identical initial cache states
  (file-backed container, cap=3, resident {A,V1,V2}): quiescent — canonical
  and acquisition choose the SAME victim (A's hold-touch makes A the most
  recent); 1 hit + 1 miss each. Background (PILOT publishes 11, 13 between
  A's hold and B's fetch) — canonical evicts A (victim at B's load) and
  re-loads it downstream; acquisition keeps A and evicts 11 instead;
  measured canonical 1 hit + 2 misses, acquisition 2 hits + 1 miss.
  "Zero incremental I/O" holds for the pair itself (measured), NOT as an
  invariant once background activity shifts victim identities (±1 load per
  shifted victim, sign depends on subsequent access order). "Bounded
  additional misses" is measured — bounded by the number of victim-identity
  shifts, not by a constant. Modeled costs (transient 25% slot occupancy,
  no persistent growth, <= 64 MiB scratch) are distinct from measured
  counts.
- **F05 — Remaining eligibility obligations:** the five conditions are
  call-site conditions, established at the admission point (before
  dispatch), independent of residency. kernel_contract and scratch_bound
  are ordered guards that are implied/unreachable within the pinned
  envelope (quant family + width 8–16 + D,I %256); weight_representation,
  nested_openmp and worker_budget are reachable refusals (verified
  against the REAL c31_pair_attempt and the orchestrator's gated dispatch).
  The 1223 hypothetical candidates vs the 45 previously-benchmarked-shape
  candidates is preserved; no runtime eligibility is inferred from
  historical snapshot data.

## Qualification

- C31-03A preserved suite (rebuilt from committed source, normal + ASan):
  50/50 checks pass, exit 0, no sanitizer findings. NOTE: the C31-03A
  narrative (ANALYSIS.md, working doc) claims 51 checks; the committed
  evidence files contain 50 checks. This discrepancy is preserved and
  reported, not silently corrected.
- C31-03B suite (normal, both ZC modes): 73/73 (ZC=0), 72/72 + 1 skipped
  (ZC=1; alloc-failure control has no allocation to fail).
- C31-03B suite (fail-fast ASan/UBSan, both ZC modes): 72/72 pass, exit 0,
  no AddressSanitizer or UBSan diagnostic. ASan leak detection disabled
  (detect_leaks=0); no leak qualification claimed.
- Concurrency limitations: ASan/UBSan does not prove race-freedom; the
  admission contract's race scope is the single-holder invariant; the
  queued fixture exercises one publisher thread; no TSan run was performed.

## Continuity, limits, and gate

The experimental branch, authorized baseline, protected feature baseline,
CCTV checkpoint, and PRE-C31 checkpoint remain present locally. The
protected remote feature/CCTV/PRE-C31 refs were verified unchanged before
and after publication. No push of protected branches, no merge, no CCTV
change, no production configuration change, and no canonical executable
replacement occurred. The pre-existing untracked `c/.c30e-cctv-build-config`
is preserved. Earlier research artifacts and failed attempts remain
archived.

**C31-03B readiness:** NOT AUTHORIZED for eligibility expansion. Independent
review and subsequent explicit authorization are required. R3 remains
STOPPED.

**Model launches consumed:** 0.
**Metal dispatches consumed:** 0.
**Blocker:** Independent review before any eligibility expansion.
