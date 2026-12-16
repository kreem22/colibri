# E2.3c1-M3R4 Continuation Checkpoint (working document)

Assignment: E2.3c1-M3R4 Indirect Flag Carrier Authority Closure.
Branch: feature-C30E-CCTV. Baseline (verified local HEAD == tracking ref ==
remote HEAD): f1447dccdbc43fe3114bb9db964101dd35aabd95 ("Record verified
E2.3c1-M3R3 push"). Worktree held only unrelated pre-existing untracked
artifacts at start.

## Independent review disposition (input)
- Independent M3R3 review ACCEPTS: all three previous residuals closed;
  placement verifier 23/23; evidence manifest SHA-256 matched; selected
  evidence 28/28; selected protected source blobs 22/22; M3-F02 retained.
- ONE REMAINING RESIDUAL: QWEN36_CFLAGS derives its value from NOCUDA_CFLAGS
  in the supported (non-CUDA) camera profiles. NOCUDA_CFLAGS remains externally
  overridable but was NOT included in the normalized external definition-
  authority checks. Do NOT reopen accepted architecture / M3-F02 / the M3R3
  exact-name validator.

## Residual findings (reproduced against committed baseline f1447dcc)
- 1: `make -n qwen36 METAL=0 C30E_CCTV_ENABLED=1 NOCUDA_CFLAGS='-D"COLI_METAL"'`
  → exit 0; quoted `-D"COLI_METAL"` reaches the CPU-camera production compiler
  recipe (observer/capture/qwen36 compile + link lines). REPRODUCED.
- 2: `make -n qwen36 METAL=0 C30E_CCTV_ENABLED=1
  NOCUDA_CFLAGS='-D C30E_CCTV_INTEGRATION_TEST'` → exit 0; the separated fixture
  definition reaches the recipe. REPRODUCED.
- Root cause: finite dependency chain QWEN36_CFLAGS → NOCUDA_CFLAGS → CFLAGS
  (and QWEN36_LDFLAGS → NOCUDA_LDFLAGS → LDFLAGS). The downstream QWEN36_*
  variables have file origin, but NOCUDA_CFLAGS/NOCUDA_LDFLAGS are externally
  overridable (a command-line assignment suppresses the makefile filter-out
  derivation). They were not in the normalized authority channels.

## Root-cause correction design (c/Makefile only)
Smallest sufficient intervention — reuse the accepted M3R3 exact-name validator
UNCHANGED; extend only the carrier-channel list:
- Add origin-aware indirect-carrier contribution helpers:
  `c30e_ext_nocuda_cflags` / `c30e_ext_nocuda_ldflags` = the carrier value ONLY
  when that carrier is itself externally assigned (command line / environment);
  empty when file-built (a file-built carrier derives from CFLAGS/LDFLAGS, whose
  external content already arrives through the separately validated EXTRA_*
  channels and whose internal profile definitions are authorized).
- Append both contributions to `c30e_authority_channels` (consumed by the
  existing normalized checks (5)/(6)). An externally supplied contribution is
  therefore NEVER treated as internal merely because the downstream QWEN36_*
  variable has file origin.
- Coverage map (bounded chain): joined fixture/camera via NOCUDA_* were already
  caught by the M3 final-expansion checks over the raw QWEN36_* channels; the
  M3R4 correction adds the separated/quoted/accelerator/undefinition forms via
  the exact-name authority. NOCUDA_LDFLAGS was already covered incidentally via
  the raw QWEN36_LDFLAGS channel; the explicit origin-aware contribution makes
  that authority direct and robust.
- Preserved: internal -DCOLI_METAL/-DQWEN36_QPACK, all four profiles, private
  camera carrier, active-qpack exclusion, isolated fixture compilation, ordinary
  engine builds, carrier-origin checks, METAL=1 COLI_METAL consistency, M3
  final-expansion checks, M3-F02 fingerprint. No runtime/inference change.

## Verification of the correction (dry-run, pre-campaign)
- Finding 1 → rejected ("internally profile-driven", check 6).
- Finding 2 → rejected ("unauthorized compiler definition forms", check 5).
- Joined/quoted/separated COLI_METAL, QWEN36_QPACK, COLI_CUDA, fixture/camera,
  -U forms, and NOCUDA_LDFLAGS injections → rejected with the intended reasons.
- Legitimate NOCUDA_CFLAGS/NOCUDA_LDFLAGS (ordinary + distinct COLI_METAL_REVIEW)
  → permitted with the correct effective flag.
- Four profiles expand exit 0; file-built Metal camera recipe carries all four
  internal profile definitions.
- M3R3 verifier passes 23/23 unchanged (the correction only extends the channel
  list; every M3R3 needle still present). M3/M3R1/M3R2 verifier supersession
  unchanged from M3R3 (M3:3, M3R1:3, M3R2:2).

## Deliverables
- c/Makefile (only production change); c/tests/run_c30e_cctv_m3r4.sh;
  c/tools/verify_c30e_m3r4_build_gate.py (19 checks);
  tests/check_c30e_protected_paths_m3r4.sh;
  evidence docs/experiments/evidence/C30E_E2_3C1_M3R4/run-<stamp>/;
  contract §0M3R4; handover §50; this working document.
- Bounded M3R4 indirect-carrier control matrix (18 cases) + M3R3 matrix (60) +
  M3(20)/M3R1(12)/M3R2(2) negative controls + four profiles + M3-F02 +
  transition matrix + M2R2 re-run UNMODIFIED + verifiers with mutations +
  protected-path before/after commit + isolated committed-tree manifest
  verification + commit/push/remote-HEAD verify.

## Campaign result (run-20261216T200526Z)
- Evidence: docs/experiments/evidence/C30E_E2_3C1_M3R4/run-20261216T200526Z/
  (477 files; manifest SHA256SUMS 475 entries, `shasum -a 256 -c` 475/475 OK,
  0 failed; SHA256SUMS self-hash
  08c3683abde004b9fe2d87ee458623d3154334fcea249425b145bbc674f0da22).
- 180 recorded campaign steps; every M3R4 qualification step exited 0. The only
  nonzero is m2r2-rerun-campaign (raw exit 1 = the expected M2R2-scoped
  protected-path outcome), analyzed PASS by m2r2-rerun-analysis (272/272
  qualification steps; flagged paths confined to the combined authorized scope).
- Baseline repro 1+2 reproduced; corrected 1+2 rejected ("internally
  profile-driven" / "unauthorized compiler definition forms"), legit distinct
  NOCUDA_CFLAGS permitted with the correct flag.
- M3R4 indirect-carrier matrix 18/18; M3R3 matrix 60/60; M3(20)+M3R1(12)+
  M3R2(2)=34 negative controls re-run; four profiles compiled+symbol-inspected
  (never launched); M3-F02 object-hash regressions; transition matrix; no-op;
  M1 header dependency; failed-link preservation — all pass.
- Verifiers: M3R4 (19 checks) PASS; M3R3 (23) PASS unchanged; M3 supersession
  confined to 3, M3R1 to 3, M3R2 to 2 (each documented); 5 mutation controls
  detected.
- protected-paths-m3r4 PASS (pre-commit working tree vs baseline).

## Status
- [x] Baseline verified (local == tracking == remote == f1447dcc).
- [x] Handover §§46-49, contract §0M3R3, M3R3 tooling read.
- [x] Findings 1 + 2 reproduced against committed baseline.
- [x] Indirect-carrier origin-aware correction implemented + dry-run verified.
- [x] M3R4 runner/verifier(19)/checker; M3R3 verifier passes unchanged.
- [x] Campaign run; evidence (run-20261216T200526Z); contract §0M3R4;
      handover §50 (50.1-50.6); working document.
- [x] Work commit 8fa193b2b0da3fc31d6f6b1c688d3eb4ea87d414 (484 files) pushed
      to fork/feature-C30E-CCTV; remote HEAD verified equal. Protected-path
      check passed pre-commit and post-commit; manifest verified from an
      isolated `git archive 8fa193b2` extraction (475/475 OK; SHA256SUMS
      08c3683abde004b9fe2d87ee458623d3154334fcea249425b145bbc674f0da22).
- [ ] Record commit (handover §50.7 + this working-document push record) +
      push + re-verify remote HEAD == final local SHA. Stop for independent
      review. Do not begin M4 or M5.