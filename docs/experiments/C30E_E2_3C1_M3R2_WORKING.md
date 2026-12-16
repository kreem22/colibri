# E2.3c1-M3R2 Continuation Checkpoint (working document)

Assignment: E2.3c1-M3R2 Compiler Profile Definition Closure.
Branch: feature-C30E-CCTV. Baseline (verified local HEAD == tracking ref ==
remote HEAD): f72b3a146f560cbbb2a7d59b8ae7bd16fc206c2e ("Record verified
E2.3c1-M3R1 push").

## Review disposition (input)
- Independent review ACCEPTS M3-F02 (build + object configuration
  qualification scope). The original three M3-F01 controls now correctly
  reject the reviewed injection/removal attempts. A NARROW RESIDUAL remains
  in the M3-R1 compiler flag validation logic. Close it only; do NOT reopen
  M3-F02 or the camera architecture.

## Residual findings (reproduced against committed Makefile f72b3a14)
- A (over-broad rejection): `EXTRA_CFLAGS='-D REVIEW_FLAG=1'` (legitimate
  separated non-camera def) WRONGLY rejected by the M3R1 unconditional bare
  -D token filter. REPRODUCED.
- B (quoted accelerator): `EXTRA_CFLAGS='-D"COLI_METAL"'` on a CPU-camera
  profile WRONGLY permitted into the production recipe (quote-normalized
  check lacked the -DCOLI_METAL operand; early gate didn't normalize quotes).
  REPRODUCED.
- C (qpack removal): `EXTRA_LDFLAGS=-UQWEN36_QPACK` WRONGLY permitted after
  the internal -DQWEN36_QPACK (check lacked the -UQWEN36_QPACK operand).
  REPRODUCED.

## Fix design (c/Makefile only — checks 5/6 of the definition authority block)
- Check 5 (revised): OPERAND-validated equivalent forms. Removed the
  over-broad bare -D/-U token rejection (fixes A). Quote-normalized channels
  (carrier excluded). Patterns: camera/fixture joined -D, every -U undefinition
  of camera/fixture/accelerator/qpack, and bare operand tokens (separated/
  quoted forms) for every protected name. Bare operands never match the
  internal joined -DCOLI_METAL/-DQWEN36_QPACK (those begin with -D).
- Check 6 (new): accelerator/qpack joined -D authority on PURELY EXTERNAL
  channels (CC EXTRA_CFLAGS LDFLAGS EXTRA_LDFLAGS METALXX QWEN36_LDFLAGS
  QWEN36_CCTV_LDFLAGS — excluding CFLAGS/QWEN36_CFLAGS which carry the
  internal -DCOLI_METAL/-DQWEN36_QPACK, and the carrier). Rejects finding B.
- Preserved: origin checks (3a/3b), COLI_METAL consistency (4), M3 final
  checks 1/2 (byte-identical, fire first for accepted tokens), internal
  -DCOLI_METAL/-DQWEN36_QPACK, qpack support, active-qpack exclusion,
  isolated fixture compilation, ordinary CPU/Metal builds.
- Documented supported flag syntax in the Makefile.

## Historical verifier supersession
- verify_c30e_m3r1_build_gate.py preserved byte-identical. Its
  equivalent-forms-patterns + equivalent-forms-check needles encode the M3R1
  bare -D/-U spelling that M3R2 supersedes → against the corrected Makefile
  EXACTLY those 2 checks fail (all other M3R1 checks pass). The M3R2 campaign
  documents this confinement. New scoped verifier verify_c30e_m3r2_build_gate.py
  (12 checks) carries the equivalent (strengthened) obligation + 6 mutations.

## M3R2 campaign plan (c/tests/run_c30e_cctv_m3r2.sh)
- Baseline repro A/B/C; corrected A (permitted) / B,C (rejected); positive
  controls (joined/separated/quoted non-camera defs + undefinitions).
- M3 (20) + M3R1 (12) negative controls re-run (same tokens) in NEG_TREE.
- Four profiles + symbols; M3-F02 object-hash controls; transition matrix;
  no-op; header dependency; failed-link preservation.
- M3 verifier (passes) + M3R2 verifier (passes) + 6 mutations + M3R1
  supersession documentation.
- M2R2 campaign re-run UNMODIFIED (evidence redirected) + analysis.
- M3R2 protected-path checker + bindings + manifest.

## Status (FINAL — campaign complete, pre-commit)
- [x] Baseline verification (local/tracking/remote all f72b3a14)
- [x] Findings A/B/C reproduced against the committed Makefile
- [x] Makefile fix (check 5 operand-validated + check 6 accelerator/qpack
      external authority + flag-syntax documentation)
- [x] Fix verification: A permitted, B/C rejected, positive controls
      permitted, 12 M3R1 + 7 spot M3 negative controls preserved, 4 profiles
      build with internal defs preserved, M3R1 verifier supersession confined
      to exactly 2 checks, M3R2 verifier 12/12 + 6 mutations OK
- [x] Full M3R2 campaign PASS:
      docs/experiments/evidence/C30E_E2_3C1_M3R2/run-20261216T172721Z/
      105 status steps; every M3R2 qualification step exit 0 (32 negative
      controls, 5 positive, corrected A/B/C, 4 profiles, F02 object hashes,
      matrix, header dep, failed-link, M3+M3R2 verifiers, 6 mutations,
      supersession doc); M2R2 re-run raw exit 1 = expected scoped-checker
      outcome (analysis PASS: 272/272 qualification steps, 773 flagged paths
      all within the combined M3/M3R1/M3R2 scope); manifest 400/400 OK,
      0 failed, SHA256SUMS = 0c2f8c62cf3ecd79610105d96f089985eb6845eefad701a2f325ab5583c978c1;
      protected-paths-m3r2 PASS (pre-commit).
- [x] Contract §0M3R2 amendment (binding) + handover §48 (incl. the
      independent M3 review disposition).
- [x] Post-commit protected-path check (committed range + worktree): PASS
- [x] Isolated committed-tree manifest verification: 400/400 OK, 0 failed,
      0 unreadable; extracted SHA256SUMS = 0c2f8c62...978c1
- [x] Commit 1: 9ebb07a2864fc5f1ca6721391250f57cecfb5e6e (409 files)
- [x] Push: fork/feature-C30E-CCTV f72b3a14..9ebb07a2; remote HEAD
      (git ls-remote) == local HEAD == 9ebb07a2...
- [x] Handover §48.7 push record + commit 2 + push + re-verification
      (this commit)

## Final state
Assignment complete pending independent review. Stop for review.
M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.