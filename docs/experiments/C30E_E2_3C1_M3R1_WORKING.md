# E2.3c1-M3R1 Continuation Checkpoint (working document)

Assignment: E2.3c1-M3R1 Build Authority and Artifact Integrity Closure.
Branch: feature-C30E-CCTV. Baseline (verified local HEAD == tracking ref ==
remote HEAD): 456439cb41ccdd5d04c5f24d31ccf34c3ae66f66 ("Record verified
E2.3c1-M3 push").

## Review disposition (input)
- M3 acceptance WITHHELD for two residual findings (M3-F01, M3-F02). M0–M2R2
  acceptance unchanged. Close the findings only; do not reopen the camera
  architecture.

## Baseline reproductions (verified 2026-12-19, disposable tree, committed
## Makefile 456439cb)
- A (injection): `make -n qwen36 METAL=1 QWEN36_CCTV_CFLAGS="-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1"`
  → recipe carries BOTH camera defs while variables disabled; fingerprint
  records disabled. REPRODUCED.
- B (removal): `... C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 QWEN36_CCTV_CFLAGS=`
  → recipe carries NEITHER mandatory def; fingerprint records
  `C30E_CCTV_ENABLED=1|C30E_CCTV_METAL_ENABLED=1`. REPRODUCED.
- C (separated -D): `METALXX="... -D COLI_METAL_LIFETIME_TEST"` → accepted
  (token filter misses separated form); backend compile carries the
  fixture-only def. REPRODUCED.
- F02: metcam built (-O3), then `make -n ... METALXX="... -O2"` → backend
  recompiles scheduled = 0, qwen36 relink scheduled ≥ 1 → success record
  could describe compiler inputs different from the linked backend object.
  REPRODUCED.

## Make 3.81 semantics (tested)
- override in makefile + cli assignment → makefile value wins, origin=
  "override" (origin check cannot detect the attempt under override).
- plain assignment + cli → cli wins, origin="command line".
- plain + env + -e → env wins, origin="environment override".
- plain + env (no -e) → makefile wins, origin="file".
- `CFLAGS += -DCOLI_METAL` with cli `CFLAGS=` → += IGNORED (cli vars cannot
  be modified by makefile assignments) → CFLAGS= drops COLI_METAL (removal
  vector).

## Fix design (smallest sufficient)
### M3-F01 (c/Makefile, qwen36 authority block; OLD checks 1566-1571 kept
### byte-identical so the accepted M3 negative-control tokens still fire)
- New check 3 (origin authority): reject command-line/environment assignment
  attempts to QWEN36_CCTV_CFLAGS and QWEN36_CFLAGS (`$(filter command line
  environment%,$(origin VAR))`) — exclusive Make control of the carriers.
- New check 4 (profile consistency): METAL=1 requires -DCOLI_METAL present
  in the effective QWEN36_CFLAGS (catches the cli CFLAGS= removal vector).
- New check 5 (equivalent forms): quote-normalized channels (subst both
  quote chars away), every external channel except the internal carrier:
  bare `-D`/`-U` tokens (separated forms), quoted/joined camera defs,
  -U camera/ COLI_METAL undefinition forms, quoted/joined fixture-only defs.
- Rationale: override masks origin, so origin checks REPLACE override for
  the carriers (explicit rejection with intended reason; internal value
  applies when no attempt). Old checks fire FIRST for the accepted M3
  negative controls (token compatibility verified control-by-control).
### M3-F02 (backend object configuration dependency)
- METAL_BACKEND_CONFIG := $(METALXX); stamp .metal-backend-build-config
  written ONLY on successful backend_metal.o rebuild (success semantics like
  the CCTV fingerprint); parse-time comparison + .PHONY force target
  backend-metal-config-changed; backend_metal.o rule gains
  $(METAL_BACKEND_CONFIG_FORCE) prereq. backend_metal.mm/ABI/kernels
  untouched. qpack/CCTV objects: already covered by .build-config (CC/CFLAGS)
  + CCTV force (CCTV defs) — inspected + demonstrated, no change needed.
  Engines relink when the backend object rebuilds (it is their prereq).

## M3R1 campaign plan
- Runner c/tests/run_c30e_cctv_m3r1.sh + verifier
  c/tools/verify_c30e_m3r1_build_gate.py + checker
  tests/check_c30e_protected_paths_m3r1.sh; evidence
  docs/experiments/evidence/C30E_E2_3C1_M3R1/run-<stamp>/ (new dir).
- Baseline defect reproduction (A/B/C/F02) via git archive 456439cb tree.
- Corrected negative controls (regressions 1–6) with intended reasons +
  actual expanded recipes.
- F02 controls (7–8): METALXX change → backend object hash CHANGES +
  relink; CC/CFLAGS change → qpack/CCTV object hashes change; identical →
  no-op (object hashes unchanged).
- No-op (9) + failed-link preservation (10).
- Four profiles real compile/link + symbols (M3 obligations preserved).
- M3 transition matrix / symbols / header-dep / failed-link: rerun by
  re-running the UNMODIFIED accepted M3 runner (evidence redirected; its
  nested M2R2 re-run covers the accepted M2R2 campaign). M3 runner token
  compatibility verified (old checks preserved first).
- Contract §0M3R1 + handover §47.

## Status (FINAL — campaign complete, pre-commit)
- [x] Baseline verification (local/tracking/remote all 456439cb)
- [x] Make semantics tests (override/origin/env/+=)
- [x] Baseline reproductions A/B/C + F02 (disposable tree) — ALL REPRODUCED
- [x] Makefile fix: F01 (origin carrier authority x2, COLI_METAL consistency,
      equivalent-forms quote-normalized/bare-D/-U check) + F02 (METALXX
      backend config stamp + force dep + success-conditional write). Old M3
      final checks preserved byte-identical (token compatibility verified).
- [x] Fix verification: controls A/B/C + 7 more negative forms REJECTED with
      intended reasons; 4 profiles build; no-op preserved; METALXX change →
      backend object hash CHANGES + relink + stamps; EXTRA_CFLAGS=-O1 →
      qpack/CCTV hashes change, backend untouched; clean O3→O1 confirmed.
- [x] M3R1 runner/verifier/checker written; verifier 17/17 PASS; 9 mutations
      detected; F02 dump/grep logic smoke-tested (fixed path-prefix patterns);
      negative controls isolated in NEG_TREE (.build-config parse-time
      pollution would otherwise break the F02 no-op).
- [x] Full M3R1 campaign PASS:
      docs/experiments/evidence/C30E_E2_3C1_M3R1/run-20261216T163146Z/
      80 status steps; every M3R1 qualification step exit 0; M2R2 re-run raw
      exit 1 = expected scoped-checker outcome (analysis PASS: 272/272
      qualification steps, flagged exactly the authorized M3/M3R1 scope);
      manifest 376/376 OK, 0 failed, SHA256SUMS =
      d40443c27fdf01ea62835fbb8d318249c4c78152a3e2cf015db2d37e49a9fec5;
      protected-paths-m3r1 PASS (pre-commit).
- [x] Contract §0M3R1 amendment (binding) + handover §47 (incl. the
      independent M3 review findings and their disposition).
- [x] Post-commit protected-path check (committed range + worktree): PASS
- [x] Isolated committed-tree manifest verification: 376/376 OK, 0 failed,
      0 unreadable; extracted SHA256SUMS = d40443c2...9fec5
- [x] Commit 1: fdab7cd20e0d308519672ee657ff9ab5b987ee18 (385 files)
- [x] Push: fork/feature-C30E-CCTV 456439cb..fdab7cd2; remote HEAD
      (git ls-remote) == local HEAD == fdab7cd2...
- [x] Handover §47.6 push record + commit 2 + push + re-verification
      (this commit)

## Final state
Assignment complete pending independent review. Stop for review.
M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.