# C31-03B — Cooperative Expert Acquisition Contract Closure (working record)

**Baseline (verified):** 89fb19d5cfadf1e45974bb3ab3cdc454fa39b97d @
exp/c31-01-cooperative-prefill (worktree ~/colibri/worktrees/c31-01a); tracked
tree clean at start except this file. Remote fork/exp/c31-01-cooperative-prefill
= 89fb19d5.

**Protected refs (must remain unchanged):**
- feature-C30E-CCTV = 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5
- review/C30E-F01-ownership = 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3
- exp/pre-c31-05-phase-workers = 2b468176c9ac0368370fbbc700b426a593185887

**Objective:** close the remaining acquisition safety obligations (F01–F05)
before any C31 runtime eligibility expansion. No production eligibility
expansion. Preserve C31-03A findings and all 51 controls.

**C31-03A state:** 51/51 controls pass (normal + ASan/UBSan) at 0e478633
(c/tests/qual_c31_acquire.c, test-only orchestrator, in-memory load
substitution). Evidence committed at 89fb19d5 (evidence/C31-03A/).
NOTE: no external archive dir ~/Colibri-Research-Archive/C31-03A/ exists —
C31-03A evidence lives only in git; C31-03B publishes a supplemental verified
checksum manifest for it (additive, no historical rewrite).

---

## Mechanism facts established (source, @ 89fb19d5)

- `expert_fetch` L6470: hit→hold; queued→unlock/sleep(1ms)/retry; miss→
  `slot_ensure_allocated` (n<cap) or `slot_victim` (skips eid<0, busy, pinned
  unless allowed) → `cache_hide` → unlock → `load_expert_merged` (outside
  lock) → lock → `cache_publish` + hold. All-held+nothing-loading → exit(1).
- `load_expert_merged` GGUF packed path L6205: real `gguf_read` (pread) of
  eb_g+eb_u+eb_d at eid*stride into s->gqe. IQ2_XXS/IQ3_XXS have no R16 form
  (gq_r16_base list) → held types == file types, ilv=0, no repack.
- `slot_ensure_allocated` L6028: GGUF mode mallocs m->gqe_max (set by
  `gguf_map_experts`); g_zc off by default → copy path (real file I/O).
- GGUF parser (c/gguf.h): expert-packed-v1 container validated by
  `gguf_map_experts` L5550 (colibri.layout / expert_types u32[3L] /
  expert_bytes u64[3L] / expert_stride u64[L]; packed tensor ne=[stride,
  n_experts]; eb_* must equal gq_row_bytes of declared types).
- Row bytes: IQ2_XXS 66B/256elem, IQ3_XXS 98B/256elem; rows must be whole
  blocks. gq_int_ok: I%32==0. Minimal kernel-valid dims: HIDDEN=256,
  INTER=256 → per-expert 256*66*2 + 256*98 = 58880 B; 16 experts ≈ 0.9 MB file.
- `c31_pair_attempt` L8514: five call-site conditions before dispatch —
  kernel_contract L8554 (D,I%16, gq_int_ok), weight_representation L8557
  (hb_* == row_bytes*dim), nested_openmp L8565, worker_budget L8575
  (>=6 threads, thread_limit, procs, !dynamic), scratch_bound L8585
  (c31_scratch_bytes <= 64 MiB). All independent of residency.
- Cooperative mechanism (real): C31Helper + c31_helper_once L8442 (3 omp
  threads) + pthread_create/join fence; caller body 3 omp threads; aggregate
  requested 6; accumulate A→B after verified join; release both.

## Phases

- [x] PHASE 0 — recon: branch/baseline/protected refs; C31-03A state; source
      mechanism inventory (above).
- [x] PHASE 1 — F01 file-backed fixture: synthetic expert-packed-v1 GGUF,
      real gguf_open + gguf_map_experts + real expert_fetch end-to-end
      (miss→allocate/victim→hide→real load→publish→hold). No acquisition
      algorithm reimplementation.
- [x] PHASE 2 — F02 admission contract: conservative admission predicate
      (holds, busy, loading slots, queued, evictable victims, cap), refusal
      before dispatch, never via the all-held exit(1); race-scope documented
      (single-holder invariant). Fixtures for all 9 assignment cases.
- [x] PHASE 3 — F03 combined acquisition + cooperation: real helper mechanism
      (c31_helper_once/pthread/join), independent scratch, budget<=6,
      realistic top-8 routing with 9 nonempty groups, canonical continuation
      via real moe_gq_run on the remaining groups, no replay, byte-identical.
- [x] PHASE 4 — F04 cache economics: canonical vs acquisition from identical
      initial states; measured hits/misses/loads/victims/evicted identities;
      reconcile zero-incremental-I/O and bounded-additional-misses claims;
      modeled vs measured separated.
- [x] PHASE 5 — F05 eligibility obligations: runtime establishment point for
      kernel_contract, weight_representation, nested_openmp, worker_budget,
      scratch_bound; discriminating refusal controls on an acquired pair;
      1223-vs-45 distinction preserved.
- [x] PHASE 6 — qualification: preserve 51 controls (rebuild + rerun
      qual_c31_acquire from committed source); new controls normal +
      fail-fast ASan/UBSan; limitations reported.
- [ ] PHASE 7 — evidence + publication: archive under
      ~/colibri/Colibri-Research-Archive/C31-03B/ (source identity, build
      commands, executable checksums, raw results, failure evidence, economic
      reconciliation, SHA256SUMS); supplemental C31-03A manifest; separate
      implementation/evidence commits; push ONLY
      exp/c31-01-cooperative-prefill; verify remote HEAD + protected refs.
      STOP for independent review.

## Constraints (restated)

No real-model launches; no Metal dispatches; no production eligibility
expansion; no new scheduler/persistent workforce; no production default
changes; no feature merges; no research deletion; no CCTV/R3 changes;
preserve Brewer config and application state.
