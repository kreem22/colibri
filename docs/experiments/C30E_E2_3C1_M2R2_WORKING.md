# E2.3c1-M2R2 Continuation Checkpoint (working document)

Assignment: E2.3c1-M2R2 Publication Registration Safety Closure.
Branch: feature-C30E-CCTV. Baseline (verified local HEAD == tracking ref ==
remote HEAD): 9f639d9f696c15db3215af9f1f894eae199461ee.

## Review disposition (input)
- M2R1 evidence independently verified 246/246; campaign 242/242; protected
  paths confirmed. M2-F01/F02 ACCEPTED. M2-F03 premature-discard/ownership
  defects corrected. ONE residual: publication-registration input
  validation in q36_cctv_gpu_fold().

## Defects (independently reproduced)
- A (~9746): `outputs=NULL` + SUBMITTED/PUBLISHED fold → null dereference at
  `(uintptr_t)outputs[s]` (per-element NULL check happens AFTER the cast).
- B (~9747): GEMV covered=slice_units=2^62 → `slice_u * sizeof(float)` wraps
  to 0 → zero-length pending interval registered.
- C (~9661): MULTI dispatch=2, covered=2, slice_units=2^63+1 →
  `output_count * slice_units` wraps to 2 → inconsistent geometry accepted.
  Also: `slice_units &&` guard skips the product check when slice_units==0
  (zero geometry accepted).

## Adapter facts (verified)
- Adapter REJECTS NOT_SUBMITTED+PUBLISHED (publication at most NOT_PUBLISHED)
  → contradictory refusal+publication never reaches registration.
- Adapter validates covered % dispatch for SUBMITTED; NO upper bound on
  covered_units → 2^62 / 2^64-8 pass the adapter; baseline registration
  proceeds (probe reproduces with the REAL adapter, no stub needed).

## Fix design (smallest sufficient, c/qwen36.c only)
1. SUBMITTED cross-check (defect C + zero geometry + obligation 1):
   reject `!slice_units`, `slice_units > UINT64_MAX / sizeof(float)`,
   `output_count < 1`, `(uint64_t)output_count > UINT64_MAX / slice_units`
   BEFORE the multiplication; then covered == output_count*slice_units and
   covered % dispatch. Malformed geometry → translation failure (nothing
   folded; established treatment for inconsistent observations).
2. Registration block (defects A/B + obligations 2/3/4/5):
   - `!outputs || output_count < 1` check BEFORE any dereference → honest
     registration failure (matching_failures + EXCL_MATCHING +
     pending_overflow); the folded backend facts are preserved (obligation
     7 — same established pattern as the existing invalid-interval path).
   - `slice_u = covered/dispatch` validated BEFORE conversion:
     `!slice_u || slice_u > UINTPTR_MAX / sizeof(float)` → same honest
     registration failure; `bytes` computed once after validation.
   - Existing per-element NULL/address-overflow checks unchanged.
   - Early refusals (NOT_SUBMITTED) never reach these blocks → requirement 8
     preserved (no publication-only requirements on refused commands).
3. M0R3/M2R1 settlement rules, match_exact, interval_settlement: UNCHANGED.

## Fixtures (new, in test_qwen36_cctv_metal.c) — 8 scenarios
- pubreg-null-array: A (SUBMITTED+PUBLISHED, outputs=NULL) → folded (backend
  facts preserved), matching failure recorded, no obligation, no crash.
- pubreg-null-destination: MULTI dispatch=2, outputs={valid,NULL} → existing
  per-element path → no obligation, failure recorded.
- pubreg-quantity-overflow: C exact case (MULTI 2/2/2^63+1) + product-wrap
  case (MULTI 8/8, covered=2^64-8, slice_units=2^62-1) → translation
  failures, nothing folded.
- pubreg-conversion-overflow: B exact (GEMV covered=slice_units=2^62) →
  translation failure, nothing folded, no obligation.
- pubreg-address-overflow: address near UINTPTR_MAX → registration failure,
  no obligation.
- pubreg-zero-geometry: slice_units=0 SUBMITTED+PUBLISHED (currently
  accepted!) → translation failure.
- pubreg-valid-settlement: valid GEMV + noncontiguous MULTI publication →
  exact settlement (consumption) preserved.
- pubreg-refusal-no-destination: authentic early refusals (GEMV+MULTI) with
  outputs=NULL → still valid refused-command footage (requirement 8).

## Baseline probe: c/tests/probe_c30e_m2r2_pubreg.c
- Mode a: fork(); child folds null-array publication (baseline: SIGSEGV);
  parent reports. exit 0 = defect reproduced, 1 = absent.
- Mode b: GEMV 2^62 fold; inspect g_q36_cctv_gpu_pending (same TU):
  pending_live==1 && slice_end==slice_begin (zero-length) = defect.
- Mode c: MULTI 2/2/2^63+1 fold; pending_live==1 (false obligation from
  inconsistent geometry) = defect.
- Baseline = isolated git archive 9f639d9f. Runner: record a/b/c (exit 0);
  corrected-tree control: record_expect_fail (exit 1).

## Verifier: c/tools/verify_c30e_m2r2_caller_placement.py (new; M2R1's kept)
Checks (needles derived from the final fix): submitted-geometry-validated,
registration-destination-validated, registration-conversion-validated +
mutations. M2R1 verifier still 9/9 (needles unaffected — verify).

## Runner: c/tests/run_c30e_cctv_m2r2.sh (new)
All M2R1 campaign steps (242) + new fixtures (normal+san) + probe steps +
M2R2 verifier + mutations + protected-path checker (new, baseline 9f639d9f)
+ bindings/manifest. ALL SIX optin variants both configs (preserved).

## Docs
- Contract §0M2R2 amendment; handover §45; protected paths before/after
  commit; commit + push fork/feature-C30E-CCTV; remote==local verify; stop.

## Status
- [x] Baseline verified (local/tracking/remote all 9f639d9f).
- [x] Code fix (cross-check + registration validation) — compiles; all 62
      fixtures pass normal AND ASan/UBSan (62 + 6 optin san).
- [x] 8 pubreg fixtures added; probe_c30e_m2r2_pubreg.c (a/b/c): baseline
      reproduces all three exactly (exit 0; mode a via forked child SIGSEGV);
      corrected tree negative (exit 1).
- [x] verify_c30e_m2r2_caller_placement.py: 4/4 corrected, 0/4 M2R2 baseline.
- [x] run_c30e_cctv_m2r2.sh (M2R1 runner + M2R2 steps; 5 M2R2 mutations);
      check_c30e_protected_paths_m2r2.sh (pre-check PASS).
- [x] Contract §0M2R2 amendment inserted (before campaign bindings step).
- [x] Campaign COMPLETE: run-20261216T134702Z — 273 recorded steps, all
      exit 0; manifest 277 entries OK / 0 FAILED; SHA256SUMS hash
      d95cd6be461fb132bb6acca3b9bdb2fc5ff731e9f787e6b9ed71c7787f8d5a99;
      bindings contract hash == amended contract (6da6372c...) VERIFIED.
- [x] Handover §45.1–45.4 appended.
- [x] Protected-path pre-commit: PASS (exit 0).
- [x] Commit 82c81bbc5bfae17fedbb3545621d1c0efdd5716a (288 files; .log
      force-staged; ignore policy unchanged).
- [x] Post-commit protected-path check: PASS. Isolated committed-tree
      manifest verification (git archive 82c81bbc): 277/277 OK, 0 FAILED;
      extracted SHA256SUMS == d95cd6be...8d5a99.
- [x] Pushed fork/feature-C30E-CCTV (9f639d9f..82c81bbc); remote HEAD ==
      local HEAD == 82c81bbc5bfae17fedbb3545621d1c0efdd5716a.
- [x] Handover §45.5 push record appended; commit B (record commit);
      push; re-verify remote == local. STOP for independent review.