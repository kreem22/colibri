# E2.3c1-M3 Continuation Checkpoint (working document)

Assignment: E2.3c1-M3 Metal Camera Production Build Gate.
Branch: feature-C30E-CCTV. Baseline (verified local HEAD == tracking ref ==
remote HEAD, 2026-12-19): 85681d0f5e18a60ff7011ef5b0cb7ebfe3e5cf38
("Record verified E2.3c1-M2R2 push").

## Review disposition (input)
- Independent reviewer ACCEPTED M2–M2R2 (model-free implementation, caller
  integration, production-source placement, offline evidence qualification):
  remote revision verified; 277/277 committed evidence hashes verified;
  recorded 273-step campaign intact; all three publication-registration
  residuals closed; protected-path preservation verified.
- Record this acceptance in handover §46 (to be written).
- Actual inference/device execution remains DEFERRED.

## Authorized scope (M3)
- Production file: c/Makefile (previously protected; now explicitly
  authorized). ONLY production change — qwen36.c and all other sources stay
  byte-identical.
- New: focused M3 build qualification tests, scoped runner + verifier,
  protected-path checker, new M3 evidence directory, contract §0M3
  amendment, handover §46.
- Do NOT execute the built inference executables. No model launch, no Metal
  execution, no new runtime behavior/synchronization.

## Key verified facts (inventory, M3.1)
- Gate: c/Makefile:40–62. C30E_CCTV_ENABLED ?= 0; injection checks on
  CFLAGS/EXTRA_CFLAGS; CCTV=1 rejects any of CUDA/CUDA_DLL/HIP/HIP_DLL/
  METAL/VK/XDNA == 1 (line 52–55) — the prohibited combination to amend.
- METAL block: c/Makefile:713–725 (METAL ?= 0 at 715; macOS-only error at
  719–721; CFLAGS += -DCOLI_METAL at 722; METAL_OBJ = backend_metal.o at
  724). Gate at 40–62 evaluates BEFORE line 722, so external -DCOLI_METAL
  injection checks remain valid for the Metal camera profile.
- QWEN36_CFLAGS/LDFLAGS: 1459–1467 (NOCUDA_* when no CUDA-family).
- qpack: 1481–1488 — METAL=1 compiles qwen36_qpack.o + qpack.o and adds
  -DQWEN36_QPACK to QWEN36_CFLAGS (compile-time support only; activation is
  the runtime QWEN36_QPACK container env → qq_active()).
- CCTV objects: 1489–1498 (observer.o + capture.o; -DC30E_CCTV_ENABLED=1;
  -luuid on Linux only).
- Fingerprint: 1499–1506 (.c30e-cctv-build-config; qwen36-cctv-config-changed
  .PHONY force target). Link recipe 1530–1531 (tmp + atomic mv when CCTV=1;
  stamp written only after successful link).
- backend_metal.o rule: 1201–1202 — deps backend_metal.mm backend_metal.h
  affine_quant.h; MISSING c30e_e1_iq2_gpu_trace.h / c30e_e1_iq2_result.h
  (both #included by backend_metal.mm:6,9) → add (M3.5).
- qwen36$(EXE) rule 1530 compiles qwen36.c in the recipe; qwen36.c includes
  c30e_e1_iq2_accounting.h (41), c30e_cctv_capture.h (44),
  c30e_e1_iq2_result.h (47), c30e_e1_iq2_gpu_trace.h (59) → add as prereqs
  so header changes trigger relink (M3.5/M3.6).
- Adapter/recorder sources include NO M1 headers (no new deps needed).
- Caller predicate (qwen36.c:55–60, accepted M2, DO NOT MODIFY):
  C30E_CCTV_ENABLED && C30E_CCTV_METAL_ENABLED && COLI_METAL →
  Q36_CCTV_METAL_CAMERA.
- Eligibility (accepted M2R1): q36_cctv_backend_ok() →
  q36_cctv_accel_profile_active(..., qq_active(), ...) excludes ACTIVE qpack
  (qwen36.c:10631–10658); qq_active() is a compile-time zero stub without
  QWEN36_QPACK (qwen36_qpack.h:107) and a runtime container check with it.
  Compiled qpack ≠ active qpack: no build-gate conflict; do not remove qpack.
- COLI_METAL_LIFETIME_TEST: fixture-only backend definition (M1 lifetime
  harness); production must never carry it.
- Environment: Apple clang 21, GNU Make 3.81 (macOS system make; $(file)
  fallback path active), homebrew libomp, 16 GB. Probe builds: ordinary CPU
  5.3 s, ordinary Metal 6.4 s (qwen36.c -O3 direct-in-recipe).

## Design (M3.2–M3.6) — c/Makefile only
1. C30E_CCTV_METAL_ENABLED ?= 0 beside C30E_CCTV_ENABLED; must be exactly
   0 or 1.
2. Injection authority: reject -DC30E_CCTV_METAL_ENABLED% in CFLAGS/
   EXTRA_CFLAGS (existing channel check) AND extend the final-expansion
   check over every externally suppliable channel the production qwen36
   recipe expands: CC, CFLAGS, EXTRA_CFLAGS, METALXX, QWEN36_CFLAGS,
   QWEN36_CCTV_CFLAGS, QWEN36_LDFLAGS, QWEN36_CCTV_LDFLAGS — for
   fixture-only defs (C30E_CCTV_CAPTURE_TEST/TEST_HOOKS/INTEGRATION_TEST,
   COLI_METAL_LIFETIME_TEST) and for Make-controlled defs
   (C30E_CCTV_ENABLED, C30E_CCTV_METAL_ENABLED) outside their legitimate
   internal carrier (QWEN36_CCTV_CFLAGS).
3. Gate matrix (all pre-compile/link errors):
   - METAL_CAMERA=1 requires CCTV=1 AND METAL=1 (explicit errors each).
   - METAL_CAMERA=1 excludes CUDA/CUDA_DLL/HIP/HIP_DLL/VK/XDNA.
   - CCTV=1 excludes CUDA/CUDA_DLL/HIP/HIP_DLL/VK/XDNA (unchanged list
     minus the Metal exception).
   - CCTV=1 + METAL=1 requires METAL_CAMERA=1 (explicit opt-in error).
   - Existing macOS restriction (719–721) and external -DCOLI_METAL/
     -DCOLI_CUDA/-DCOLI_VULKAN/-DCOLI_XDNA/-DQWEN36_QPACK injection checks
     for CCTV=1 preserved.
4. QWEN36_CCTV_CFLAGS: += -DC30E_CCTV_METAL_ENABLED=1 only when
   CCTV=1 && METAL_CAMERA=1 (Qwen-target-private; no shared CFLAGS change).
5. Fingerprint C30E_CCTV_CONFIG extended: + C30E_CCTV_METAL_ENABLED,
   METAL, METALXX, target-private/link object lists (QWEN36_CCTV_OBJ,
   QWEN36_QPACK_OBJ, QWEN36_TIER_OBJ, METAL_OBJ).
6. backend_metal.o deps += c30e_e1_iq2_gpu_trace.h c30e_e1_iq2_result.h;
   qwen36$(EXE) prereqs += the four qwen36.c-included c30e headers.
7. Tmp/atomic-replacement link behavior: unchanged (already CCTV=1-wide).

## Campaign plan (M3.7/M3.8)
- New scoped runner c/tests/run_c30e_cctv_m3.sh + verifier
  c/tools/verify_c30e_m3_build_gate.py + checker
  tests/check_c30e_protected_paths_m3.sh; evidence under
  docs/experiments/evidence/C30E_E2_3C1_M3/run-<stamp>/ (new dir; historical
  untouched).
- Four valid configurations built for real in DISPOSABLE trees (never the
  real source tree; never executed): ordinary CPU / CPU camera / ordinary
  Metal / Metal camera; nm symbol tables + link inputs + effective defs.
- Transition matrix in ONE disposable tree (same-tree, no make clean):
  CPU→CPUcam→CPU; Metal→Metalcam→Metal; CPUcam→Metalcam→CPUcam;
  Metalcam→identical (no-op incremental). Header touch (M1 trace header) →
  rebuild/relink proof.
- Failed-enabled-link preservation: corrupt a link input object in the
  disposable tree → link fails → prior executable + config stamp untouched.
- Negative gate controls (each must show the INTENDED error token): invalid
  values (2/true/"1 "/" 1"/01), missing CCTV prereq, missing Metal prereq,
  missing explicit opt-in, unsupported accelerators (CUDA/VK...), external
  CCTV-def injection (CFLAGS/EXTRA_CFLAGS/CC/QWEN36_CCTV_CFLAGS override),
  fixture-only def injection (incl. COLI_METAL_LIFETIME_TEST).
- Qpack compatibility demonstration: Metal camera build links qpack objects
  (compiled support) while caller-side active-qpack exclusion is preserved
  (source placement + M2R1 eligibility fixtures rerun; compiled ≠ active).
- M2R2 campaign re-run: UNMODIFIED script on the M3 tree with evidence
  redirected (C30E_M2R2_EVIDENCE_DIR) into the M3 evidence dir. KNOWN
  EXPECTED OUTCOME: qualification steps 1–9 (272 steps) pass — including
  lifecycle regressions under the NEW Makefile; the campaign's step-10
  M2R2-SCOPED protected-path checker reports the M3-authorized c/Makefile
  change (its scope predates the M3 authorization). The M3 protected-path
  checker covers the M3 scope. Wrapper asserts: first (and only) nonzero
  step is protected-paths-check and its log shows exactly
  "PROTECTED PATH CHANGED: c/Makefile".
- Vulkan baseline compile limitation preserved (M2R2 controls rerun).

## Status (FINAL — campaign complete, pre-commit)
- [x] Baseline verification (local/tracking/remote all 85681d0f)
- [x] Handover §§37–45, contract §0M2R2/§5-M3, Makefile inventory read
- [x] Makefile amendment (gate, private def, injection authority, fingerprint,
      header deps, NOCUDA parse-order fix)
- [x] M3 runner/verifier/checker written and debugged (5 harness iterations:
      function-under-bounded, shell >= redirection, stale-object expectation,
      dry-run cwd, qpack stamp path, mutation fn arity)
- [x] Full M3 campaign PASS:
      docs/experiments/evidence/C30E_E2_3C1_M3/run-20261216T145632Z/
      87 status steps; every M3 qualification step exit 0; M2R2 re-run raw
      exit 1 = expected scoped-checker outcome (analysis PASS: 272/272
      qualification steps, flagged exactly c/Makefile); manifest 384/384 OK,
      SHA256SUMS = 4cf0974d662613e24ebf3392d23eca13064203eb5ff07dae3b2b62367d84b04e;
      protected-paths-m3 PASS (pre-commit)
- [x] Contract §0M3 amendment + §5 M3 pointer
- [x] Handover §46 (46.1–46.4) incl. the independent M2–M2R2 acceptance record
- [x] Post-commit protected-path check (committed range + worktree): PASS
- [x] Isolated committed-tree manifest verification: 384/384 OK, 0 failed,
      0 unreadable; extracted SHA256SUMS = 4cf0974d...b04e
- [x] Commit 1: 292ba6666760df4d747b991752b0cc0a6dcc86ec (393 files)
- [x] Push: fork/feature-C30E-CCTV 85681d0f..292ba666; remote HEAD
      (git ls-remote) == local HEAD == 292ba666...
- [x] Handover §46.5 push record + commit 2 + push + re-verification
      (this commit)

## Final state
Assignment complete pending independent review. Stop for review.
M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.