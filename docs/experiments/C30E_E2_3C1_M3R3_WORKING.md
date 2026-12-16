# E2.3c1-M3R3 Continuation Checkpoint (working document)

Assignment: E2.3c1-M3R3 External Definition Authority Closure.
Branch: feature-C30E-CCTV. Baseline (verified local HEAD == tracking ref ==
remote HEAD == expected): aadb34b23794f135ad8345738cac2489d961298b ("Record
verified E2.3c1-M3R2 push"). Worktree held only unrelated pre-existing
untracked artifacts at start.

## Independent review disposition (input)
- M3R2 ACCEPTED: three original M3R1 residual controls closed; M3R2 placement
  verifier 12/12; evidence manifest SHA-256 matched; selected evidence 23/23;
  selected protected source blobs 20/20; M3-F02 object integrity retained.
- M3-F01 acceptance WITHHELD for one narrow root-cause issue: external
  definition authority + exact macro-name validation. Do NOT reopen accepted
  architecture or the backend compiler fingerprint (M3-F02).

## Residual findings (reproduced against committed baseline aadb34b2)
- A (external authority): `make -n qwen36 METAL=0 C30E_CCTV_ENABLED=1
  CFLAGS='-D"COLI_METAL"'` → exit 0; `-D"COLI_METAL"` reaches the CPU-camera
  production compiler recipe (observer/capture/qwen36 compile + link lines).
  Equivalent quoted `-D"QWEN36_QPACK"` via CFLAGS also passes. Root cause: the
  final accelerator/qpack authority check (Makefile check 6) EXCLUDES CFLAGS /
  QWEN36_CFLAGS because those channels carry the internal -DCOLI_METAL /
  -DQWEN36_QPACK; but a command-line CFLAGS carries NO internal definition (the
  makefile `+=` is suppressed), so its whole value is external and unchecked.
- B (exact name): `make -n qwen36 METAL=1 C30E_CCTV_ENABLED=1
  C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS='-D COLI_METAL_REVIEW=1'` → exit 2,
  WRONGLY rejected. Root cause: prefix-based protected-name patterns
  (`COLI_METAL%`) match the DISTINCT legitimate macro COLI_METAL_REVIEW. The
  prefix bug is systemic (early gates lines 49-56/91, M3 final checks 1584/1587,
  check 5 bare operands, check 6) — distinct names sharing a protected prefix
  are rejected in joined/separated/quoted -D and -U forms on baseline.

## Root-cause correction design (c/Makefile only)
Introduce exact macro-name validation + origin-aware external authority:
- Protected set (exact names): C30E_CCTV_ENABLED, C30E_CCTV_METAL_ENABLED,
  C30E_CCTV_CAPTURE_TEST, C30E_CCTV_TEST_HOOKS, C30E_CCTV_INTEGRATION_TEST,
  COLI_METAL_LIFETIME_TEST, COLI_METAL, COLI_CUDA, COLI_VULKAN, COLI_XDNA,
  QWEN36_QPACK. Subsets: CAMERA, FIXTURE, ACCEL_QPACK.
- `c30e_norm`: strip literal quotes, collapse whitespace runs, collapse the
  ordinary separated `-D/-U ` form into the joined form → every documented
  syntax (-DNAME, -DNAME=value, -D NAME, -D NAME=value, -UNAME, -U NAME, quoted
  equivalents) reduces to a joined -D/-U token. GNU-Make filter/subst only; no
  shell parser; no prefix filters.
- `c30e_tokname` / `c30e_def_names` / `c30e_undef_names`: extract the ACTUAL
  macro name (before first '=') from each -D / -U operand and compare EXACTLY
  against a subset. Distinct names sharing a prefix are NOT matched; tokens that
  are not -D/-U operands are ignored.
- Origin-aware authority: CFLAGS / QWEN36_CFLAGS also carry the internal
  -DCOLI_METAL / -DQWEN36_QPACK, so they are validated ONLY when the channel is
  externally assigned (`$(origin X)` = command line / environment). A file-built
  channel keeps the authorized internal definitions and receives external flags
  through the separately validated EXTRA_CFLAGS / EXTRA_LDFLAGS. Parse-order
  confirmed: the early gates (before the internal `CFLAGS += -DCOLI_METAL`) never
  see the internal definition; checks 5/6 (after it) must use origin-aware
  external contribution.
- Check roles preserved (error tokens unchanged): early gates + M3 final checks
  stay -D-only joined (exact); check 5 = -D CAMERA/FIXTURE (all forms) + -U of
  the whole protected set (all forms) on every channel except the internal
  carrier; check 6 = -D ACCEL_QPACK authority on the external channels incl.
  origin-aware CFLAGS/QWEN36_CFLAGS. This keeps corrected-B ("internally
  profile-driven", check 6) and the -U controls ("unauthorized compiler
  definition forms", check 5) firing from the same checks as baseline.

## Preserved
Checks 1/2 (early value gates, exact-matched), carrier-origin checks (3a/3b),
METAL=1 COLI_METAL consistency (4), M3 final checks 1/2, internal
-DCOLI_METAL / -DQWEN36_QPACK, QWEN36_CCTV_CFLAGS private carrier, active-qpack
runtime exclusion, isolated fixture compilation, ordinary CPU/Metal builds, the
four production profiles, M3-F02 fingerprint. No runtime/synchronization/
inference change; no model/service launch; no actual Metal execution.

## Deliverables
- c/Makefile (only production change); c/tests/run_c30e_cctv_m3r3.sh;
  c/tools/verify_c30e_m3r3_build_gate.py; tests/check_c30e_protected_paths_m3r3.sh;
  evidence docs/experiments/evidence/C30E_E2_3C1_M3R3/run-<stamp>/;
  contract §0M3R3; handover §49; this working document.
- Bounded table-driven control matrix (protected names x joined/separated/quoted
  x -D/-U x external channels x distinct-prefix names x internal defs x 4
  profiles). Baseline repro A/B; corrected A(reject)/A2(reject)/B(permit);
  M3/M3R1/M3R2 negative controls re-run; four profiles compile+symbols; M3-F02
  object-hash regressions; M2R2 offline campaign re-run UNMODIFIED; verifiers
  (M3/M3R1/M3R2 preserved + M3R3 new) with mutation controls and documented
  supersession; protected-path check before+after commit; isolated committed-tree
  manifest verification; commit + push fork/feature-C30E-CCTV; verify remote HEAD.

## Campaign result (run-20261216T192950Z)
- Evidence: docs/experiments/evidence/C30E_E2_3C1_M3R3/run-20261216T192950Z/
  (459 files; manifest SHA256SUMS 457 entries, `shasum -a 256 -c` 457/457 OK,
  0 failed; SHA256SUMS self-hash
  207af58848b9322ad6242aa0cc688d7b95641581ec648ae82040f9162e4e35a6).
- 162 recorded campaign steps; every M3R3 qualification step exited 0. The only
  nonzero is m2r2-rerun-campaign (raw exit 1 = the expected M2R2-scoped
  protected-path outcome), analyzed PASS by m2r2-rerun-analysis (272/272
  qualification steps; flagged paths confined to the combined authorized scope).
- Baseline repro A/A2/B reproduced; corrected A/A2 rejected
  ("internally profile-driven"), B permitted with the correct flag.
- Control matrix 60/60; M3(20)+M3R1(12)+M3R2(2)=34 negative controls re-run;
  four profiles compiled+symbol-inspected (never launched); M3-F02 object-hash
  regressions; transition matrix; no-op; M1 header dependency; failed-link
  preservation — all pass.
- Verifiers: M3R3 (23 checks) PASS; M3 supersession confined to 3 checks, M3R1
  to 3, M3R2 to 2 (each documented); 5 mutation controls detected.
- protected-paths-m3r3 PASS (pre-commit working tree vs baseline).

## Status
- [x] Baseline verified (local == tracking == remote == aadb34b2).
- [x] Handover §§46-48, contract §0M3R2, M3R2 runner/verifier/checker/working
      doc read; M3R2 tooling structure understood.
- [x] Findings A + A2 + B reproduced against committed baseline.
- [x] Exact-name + origin-aware design prototyped and unit-verified in a scratch
      Makefile (all forms/subsets/distinct-names behave correctly).
- [x] c/Makefile correction implemented + tested (control suite 43/44 with the
      single expectation corrected to the early-gate token; four profiles expand).
- [x] M3R3 runner/verifier/checker; campaign; evidence (run-20261216T192950Z).
- [x] Contract §0M3R3; handover §49 (49.1-49.6); working document.
- [x] Work commit 4f833a46700796999e4051d8a7b59a26508ea835 (466 files) pushed
      to fork/feature-C30E-CCTV; remote HEAD verified equal. Protected-path
      check passed pre-commit and post-commit; manifest verified from an
      isolated `git archive 4f833a46` extraction (457/457 OK; SHA256SUMS
      207af58848b9322ad6242aa0cc688d7b95641581ec648ae82040f9162e4e35a6).
- [ ] Record commit (handover §49.7 + this working-document push record) +
      push + re-verify remote HEAD == final local SHA. Stop for independent
      review. Do not begin M4 or M5.