# E2.3c1-M2R1 Continuation Checkpoint (working document)

Assignment: E2.3c1-M2R1 Caller Observation Integrity Closure.
Branch: feature-C30E-CCTV. Baseline (verified local HEAD == fork remote == expected):
41c7b22b7b60ed52f19cd3def82e82b6beb3210f.

## Status legend
- [x] done, [~] in progress, [ ] remaining

## Phase 0 — baseline verification  [x]
- local HEAD 41c7b22b…, `git ls-remote fork refs/heads/feature-C30E-CCTV` = 41c7b22b…,
  tracking ref = 41c7b22b…. All equal expected baseline. Worktree has only pre-existing
  untracked artifacts (build dirs, older experiment docs/evidence).

## Key source facts established (verified by reading)
- `q36_cctv_backend_ok()` at c/qwen36.c ~10357: excludes g_vk_chain (ifdef COLI_VULKAN),
  g_cuda_chain (ifdef COLI_CUDA), g_q36_mtp.on. MISSING: qpack, VK/CUDA tiers, vk dense.
- `q36_cctv_forward_eligible()` ~10369: selected/admitted/context, g_q36_rowwise,
  g_q36_mux_slots!=1, backend_ok, topology_ok, metal_iq2_requested && !gpu_admitted.
- moe() routing ~8270: qt_rows = qt_ready()&&qt_experts_on()&&!(muse&&S>=16);
  use_gq = g_gguf && !vkt_ready() && !qt_rows; use_qq = !use_gq && qq_active();
  use_qt = !use_gq&&!use_qq&&qt_rows; use_vk = …&&vkt_ready(); use_xf = …&&xf_mode(m).
- Predicate availability in ALL builds (stubs exist): qq_active() (qwen36_qpack.h:107 stub 0),
  vkt_ready() (vk_tier.h:398 stub 0), qt_ready()/qt_experts_on() (qwen36_tier.h stubs 0).
  g_vk_chain only under COLI_VULKAN (qwen36_chain.h:135, include guarded ~10231);
  g_cuda_chain only under COLI_CUDA (qwen36_cuda_chain.h:137, include ~10306);
  g_vk_ready/g_vk_dense under COLI_VULKAN (~854-858; g_vk_dense default 1).
- Fixture build (c/tests/test_qwen36_cctv_metal.c includes ../qwen36.c) defines
  -DCOLI_METAL -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 + test macros; NO
  COLI_VULKAN/COLI_CUDA/QWEN36_QPACK => chain globals absent, tier predicates stub-0.
  g_q36_mtp exists (qwen36_mtp.h included unconditionally ~10235).
- M1 trace (c/c30e_e1_iq2_gpu_trace.h; backend c/backend_metal.mm PROTECTED):
  iq2_trace_init (mm:1182): memset 0, version, kind, submission=NOT_SUBMITTED,
  observed/effective=UNKNOWN, publication=UNKNOWN, refusal=ADMISSION, dispatch=0.
  Early refusals BEFORE iq2_trace_workload: (a) BackendCallGuard inactive ->
  refusal stays ADMISSION; (b) after `result->refusal=ARGUMENT; iq2_trace_refusal(ARGUMENT)`
  the arg/width/size/destination guards return -> refusal=ARGUMENT. All have
  dispatch_count=0, covered_units=0, geometry=0, timestamps=0.
  iq2_trace_workload (mm:1201) sets dispatch/geometry/covered ONLY after guards.
  MULTI early refusal same pattern (mm:3083+): guards incl. count<=0||count>512, batch,
  per-destination overlap validation -> all ARGUMENT, dispatch=0.
- Fold call sites: GEMV try/try_act (outputs={y},1,S*O); try2_act two GEMV folds;
  MULTI multi_w_raw (y,count,S*O) at ~3448; E1 begin/begin_slices precede each.
- M2 fold defect (M2-F02): `if (!trace->dispatch_count || >512) translation_failure`
  at ~9517 BEFORE refused-command normalization => authentic early refusal becomes
  translation failure. Fix: recognize exact early-refusal fact pattern; caller-established
  attempted multiplicity (GEMV/GEMM=1 & output_count==1; MULTI=output_count in 1..512);
  never fabricate geometry/covered/timestamps; strict obligations unchanged for
  SUBMITTED/SUBMISSION_UNKNOWN and for dispatch!=0.
- M2-F03 defects: q36_cctv_gpu_abandon_region (~9768): ANY overlap settles whole GEMV/GEMM
  aggregate or per-slice MULTI as DISCARDED; begin_hook == scratch_hook == abandon_region.
  Region count silently truncated to Q36_CCTV_GPU_PENDING_SLICES (16) at ~9781.
  Pending struct: token, forward, kind, dispatch_count, published_units, slice_units,
  slice_begin[16], slice_end[16], slice_settled u16, live.
  settle_matched: MULTI -> settle_slice(slice+1, slice_units, disp); else aggregate
  disposition(published_units). match_exact: exact interval+quantity, current forward only,
  ambiguity -> matching failure, never settles.
- Scratch/begin hook call sites: q36_e1_v2_cpu_scratch_write (~249 def; sites 3598, 7574+,
  7772+, 8042+…) and q36_e1_v2_begin_slices (342,344,616,3345,3499,3540…).
  E1 v2 invalidate_reused_slices: ANY overlap -> fail_entry("abandoned output reused")
  (invalidates old entry; E1 model). Camera must be stricter per M2-F03.
- Contract: §0R3 settlement rules (atomic aggregate; exact slice identities; exact
  conservation). §1.8 discard = Qwen-side at cpu_scratch_write / abandoned-output reuse.
  §0M2.1 exclusions: async MoE, Vulkan/CUDA/HIP/XDNA, active qpack, MTP, spec verify.
- Runner c/tests/run_c30e_cctv_m2.sh: M2_CASES (36), optin-invalid 6 values normal but
  only 3 under sanitizer (qualification correction target), protected-path checker
  tests/check_c30e_protected_paths_m2.sh, placement verifier
  c/tools/verify_c30e_m2_caller_placement.py + mutation controls.

## PROGRESS (updated)
- [x] M2-F01 code: exclusion bit ACCELERATED_PROFILE (1u<<11); admit branch;
      pure helper q36_cctv_accel_profile_active + backend_ok reconciliation
      (vk_chain/vk_dense ifdef VK, cuda_chain ifdef CUDA, vkt_ready/qt_ready/
      qq_active unconditional stubs documented, mtp). Source proofs documented
      (HIP/XDNA absent from qwen36.c — grep verified; async MoE only via CUDA
      tier use_qt, excluded by cuda_tier; spec-verify via rowwise+verify boundary).
- [x] M2-F02 code: fold early-refusal recognition (exact M1 init+early-return
      pattern; caller-established multiplicity; strict path unchanged);
      fold internals use established `dispatch`.
- [x] M2-F03 code: slice_invalid bitmap; reclaims counter + test accessor;
      interval_settlement core (validated regions, sorted union coverage,
      authoritative full-coverage DISCARDED / partial invalidate / begin
      reclaim-only never settle); match_exact skips invalid slices;
      REGION_MAX=512 honest over-bound refusal (no silent truncation);
      test entries test_scratch/test_begin.
- [x] Fixtures: 18 new scenarios in test_qwen36_cctv_metal.c (eligibility x3,
      early-refusal x4, disposition x11). ALL PASS normal + ASan/UBSan.
      All 36 existing M2 + 6 optin-invalid PASS normal + san (6 variants under
      BOTH configs — qualification correction demonstrated).
      19 typed CPU scenarios PASS. Compile checks: fixture config OK;
      -DCOLI_CUDA OK; -DQWEN36_QPACK OK; -DCOLI_VULKAN FAILS at baseline too
      (pre-existing 'wpl' undeclared in VK tier warm-start, qwen36.c:14883 —
      documented, out of scope).
- [x] Baseline detection probes: c/tests/probe_c30e_m2r1_baseline.c
      (modes f02/f03a/f03b). Baseline tree (git archive 41c7b22b): all
      three defects EXACTLY reproduced (exit 0 each). Corrected tree:
      all three absent (exit 1 — negative control).
- [x] M2R1 verifier: c/tools/verify_c30e_m2r1_caller_placement.py
      (9 checks: backend-ok-reconciled, accel-exclusion-admit,
      early-refusal-translation, scratch-authoritative, begin-reclaim-only,
      disposition-core, region-bound-honest, silent-truncation-absent,
      match-exact-invalid-skip). 9/9 PASS corrected; 0/9 FAIL baseline.
      M2 verifier (preserved) still 17/17 PASS on corrected source.
- [x] Runner c/tests/run_c30e_cctv_m2r1.sh (54 fixture runs normal+san,
      6 optin variants BOTH configs, compile controls incl. accel-config
      compile-only + vulkan pre-existing-failure identity control, adapter
      55 groups x2, typed 19 x2, lifecycle 17 x2, M1 ABI+placement, M2
      verifier + 7 mutations, M2R1 verifier + 8 mutations, baseline probe
      x3 + negative x3, protected paths, bindings+manifest).
- [x] Protected-path checker tests/check_c30e_protected_paths_m2r1.sh.
- [x] Contract §0M2R1 amendment inserted (binding corrections).
- [~] Campaign: FIRST run bound the pre-amendment contract hash (amendment
      landed mid-run) — stale run deleted; FINAL campaign rerunning
      (run-<new stamp>). Verify bindings contract hash == final.
- [x] Handover §44.1–44.4 appended (evidence dir + manifest hash recorded).
- [x] Protected-path check pre-commit: PASS (exit 0).
- [x] Commit A b37018399b750084fd495afe524051f657f7f66a (257 files;
      .log force-staged; ignore policy unchanged).
- [x] Post-commit protected-path check: PASS (exit 0).
- [x] Isolated committed-tree manifest verification (git archive b3701839):
      246/246 OK, 0 FAILED, 0 unreadable; extracted SHA256SUMS ==
      e0a99a59...3230c.
- [x] Pushed fork/feature-C30E-CCTV (41c7b22b..b3701839); remote HEAD ==
      local HEAD == b37018399b750084fd495afe524051f657f7f66a.
- [x] Handover §44.5 push record appended; commit B (record commit);
      push; re-verify remote == local. STOP for independent review.

## Final campaign status
- Evidence: docs/experiments/evidence/C30E_E2_3C1_M2R1/run-20261216T131941Z/
  (248 files; 242 recorded steps, all exit 0; manifest SHA256SUMS 246
  entries, hash e0a99a590d8cac5f748dec5b81344e18d838f34b9b79cea5477650a9dda3230c;
  manifest verification 246 OK / 0 FAILED; bindings contract hash == final
  amended contract ddc78a9a...).
- Handover §44.1–44.4 appended.
- Remaining: protected-path pre-commit check; commit A; post-commit check;
  push; verify remote HEAD; §44 push record; commit B; push; re-verify.

## Implementation plan
### M2-F01 (c/qwen36.c only)
- [x] Add pure reconciliation helper `q36_cctv_accel_profile_active(vk_chain, cuda_chain,
      vk_tier, cuda_tier, vk_dense, qpack, mtp)` (OR of facts) so fixtures can exercise
      every combination model-free; backend_ok feeds it actual facts.
- [ ] backend_ok: add g_vk_dense (ifdef COLI_VULKAN), vkt_ready(), qt_ready(), qq_active()
      (unconditional; stubs 0 in non-accelerated builds — documented source proof),
      keep g_vk_chain/g_cuda_chain/g_q36_mtp.on.
- [ ] New exclusion bit Q36_CCTV_GPU_EXCL_ACCELERATED_PROFILE (1u<<11); recorded in
      q36_cctv_gpu_profile_admit() when backend_ok fails (skip admission; lifecycle-only).
- [ ] Document unreachable paths: HIP/XDNA absent from qwen36.c (grep proof), async MoE
      absent (synchronous by contract), spec-verify via g_q36_rowwise + verify boundary.
- [ ] Fixtures: eligibility-positive; eligibility-negative per reachable state (MTP via
      g_q36_mtp.on, mux, rowwise, topology, accelerated-unadmitted); eligibility-profile-matrix
      exercising the actual helper for qpack/vk-tier/cuda-tier/vk-dense/chain combos;
      compile-only accelerated-config control (-DCOLI_VULKAN -DCOLI_CUDA -DQWEN36_QPACK
      compile of qwen36.c, link/run NOT attempted).
### M2-F02 (c/qwen36.c only)
- [ ] Fold: split dispatch check; early-refusal recognition (exact M1 init+early-return fact
      pattern incl. trace/result consistency already checked upstream); caller-established
      attempted multiplicity; normalization (covered=0, geometry=0, timestamps=0, refusal
      category preserved, encoded=0); strict path unchanged otherwise.
- [ ] Fixtures: early-refusal GEMV (ADMISSION + ARGUMENT variants), early-refusal MULTI,
      synthetic GEMM early refusal, contradictory-trace negatives (dispatch=0 + SUBMITTED;
      dispatch=0 + covered>0; dispatch=0 + timestamps; dispatch=0 + RESOLVE), baseline
      detection fixture (isolated baseline source copy shows translation-failure) —
      runner adds a baseline-detection step using `git show baseline:c/qwen36.c`.
### M2-F03 (c/qwen36.c only)
- [ ] Pending struct: add per-obligation state: `invalid` flag (partial overwrite / begin
      reclaim -> not settleable as CONSUMED; honest unresolved at close) — bounded.
- [ ] abandon_region rework: validate count/outputs/quantity/byte arithmetic BEFORE state
      modification (requirement 9); region truncation -> honest handling (requirement 10:
      if count > PENDING_SLICES, record overflow exclusion + matching failure, do NOT
      silently truncate; prove unreachability in supported profile if possible —
      supported max regions: scratch sites pass count<=2*... verify; begin_slices count<=?
      E1_V2_MAX_SLICES; decide and document).
- [ ] Coverage logic: full coverage of an obligation interval by the region union at an
      authoritative overwrite boundary -> DISCARDED (M0R3 rules unchanged); partial overlap
      -> invalidate obligation + matching/observation failure metadata + unresolved at
      close; no overlap -> untouched.
- [ ] begin_hook: must NOT settle DISCARDED merely because an operation begins
      (requirement 7). At begin: overlapping live obligations are reclaimed by the new
      operation's destination claim -> invalidate (honest unresolved), never CONSUMED later
      (requirement 6). Full-coverage discard at begin only where a production call site
      proves complete abandonment (requirement 4) — likely NONE at begin; document.
      scratch_hook (actual CPU overwrite boundary): full coverage -> DISCARDED; partial ->
      invalidate + failure metadata.
- [ ] match_exact: refuse to settle obligations marked invalid (requirement 6).
- [ ] Fixtures (12 listed in assignment): one-unit overlap of 100-unit GEMV; partial
      overlap of identified MULTI slice; complete overwrite of published output; complete
      overwrite of selected MULTI slices; new op begins then refuses; proven logical
      abandonment; partial overwrite then attempted consumption; identical addresses reused
      by new operations; invalid/null destination arrays; quantity/address overflow; region
      counts exceeding bound; existing partial-batch fallback behavior preserved.
- [ ] Baseline detection: isolated baseline source (git show 41c7b22b:c/qwen36.c) compiled
      with a probe harness reproducing defects A and B; corrected tree passes.
### Qualification runner (new c/tests/run_c30e_cctv_m2r1.sh; M2 runner preserved)
- [ ] All 36 M2 scenarios + new correction fixtures (normal + ASan/UBSan).
- [ ] ALL six invalid opt-in variants under BOTH normal and sanitizer configs.
- [ ] 55 adapter groups, 19 typed CPU, 17 lifecycle (normal+san), M1 ABI + placement,
      compile-OFF/runtime-OFF controls, production placement verification + negative
      mutation controls (extend verifier for new hooks/checks), protected-path check
      (new checker for M2R1 baseline), evidence manifest + isolated-tree verification.
- [ ] Negative controls must name the exact failed obligation (verifier CHECK id + token).
### Evidence + docs
- [ ] docs/experiments/evidence/C30E_E2_3C1_M2R1/run-<stamp>/ (new dir; SHA256SUMS;
      bindings.txt; status.tsv; logs committed incl. force-staged .log).
- [ ] Contract amendment §0M2R1 (binding corrections).
- [ ] Handover §44 (complete assignment record).
- [ ] Protected-path verification before AND after commit.
- [ ] Commit; push fork/feature-C30E-CCTV; verify remote HEAD == local HEAD. Stop.

## Constraints reminder
- Production changes ONLY in c/qwen36.c. Preserve byte-identical: adapter, recorder,
  validator, schema, E1 result/accounting headers, M1 ABI (c30e_e1_iq2_gpu_trace.h),
  backend_metal.mm, Makefile, kernels, other engines, historical evidence.
- Preserve 805+160=965 allocation, 16-command cap, 64 MiB ceiling, single producer,
  context-bound settlement identity, inference semantics. No new sync/waits/callbacks/
  per-event allocations. No model launch/Metal execution/optimization/M3.
- No addresses in footage/evidence. No self-acceptance. M3/M4/M5 NOT STARTED.
- Eligibility: CRITICAL=UNKNOWN, RECOVERABLE=UNKNOWN.

## Commands log
- (append as work proceeds)