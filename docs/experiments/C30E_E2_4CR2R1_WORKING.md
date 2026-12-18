# C30E E2.4CR2R1 — Canonical SVG Serialization Closure (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.**

**Authorized baseline:** `1edd5934e520ebfd3374909121fc72b0d32e711a`.
Verified before modification: local HEAD, tracking ref
`fork/feature-C30E-CCTV` and actual remote
`git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`1edd5934e520ebfd3374909121fc72b0d32e711a` on branch `feature-C30E-CCTV`.

E2.4CR2 accepted findings were not reopened: 132/132 committed controls,
all eight E2.4CR2 findings closed, hidden-marks publication rejected, all
eight A/B/C/D hashes unchanged, both export identities unchanged, and
`_expected_svg_bytes(model)` byte-identical to genuine artifacts for both
subjects.

## 1. Independent residual reproduced on the committed baseline

A pristine detached worktree of baseline `1edd5934` was used. The three
independent-review serialization mutations plus the publication variant of A
were incorrectly ACCEPTED (evidence: `repro-baseline.txt`):

| Finding | Mutation | Baseline result |
|---|---|---|
| A | Additional unused namespace declaration `xmlns:unused="urn:PRIVATE_SENTINEL"` on the root element | ACCEPTED |
| Apub | Mutation A through the real four-file publication mechanism | ACCEPTED (published; target present) |
| B | Additional trailing LF after the canonical SVG | ACCEPTED |
| C | First `NO TIME AXIS` replaced with its numeric character entity `&#78;O TIME AXIS` | ACCEPTED |

Root cause confirmed: the E2.4CR2 closed-document verifier compares parsed XML
structures, but XML parsing discards or normalizes certain serialization
content. An unused namespace declaration is consumed by the parser and never
appears in the attribute set; bytes following the root element are not
retained (root tail is `None`); and an equivalent numeric character entity
decodes to the same parsed value. Structural agreement therefore does not
establish serialization integrity.

## 2. Root-cause correction (no mutation-specific conditions)

`c/tests/c30e_cctv_export/formats.py` — `check_svg` now computes the existing
independent projection `_expected_svg_bytes(model)` once and reuses it for
both the structural comparison and a final canonical serialization gate:

- The canonical projection bytes are passed into
  `_check_svg_closed_document` (replacing the previous inline recomputation),
  so the same computed bytes serve the node-by-node structural comparison.
- After every structural and semantic check has passed, the gate requires
  byte-exact agreement between the artifact and the projection
  (`data != expected_bytes` → `svg_serialization_mismatch`).
- The gate runs strictly after the existing semantic layer and the
  `_check_svg_closed_document` structural layer, so their precise
  per-record/structural diagnostics are preserved and are not shadowed
  (evidence: `diagnostic-preservation.txt` — the E2.4CR2 structural mutations
  still report their original diagnostics).
- No mutation-specific rules: any byte-level divergence from the canonical
  projection fails. No new parser, decoder or validator is introduced; the
  renderer is unchanged; Python standard library only.

Post-correction repro (`repro-corrected.txt`): A, B, C all REJECTED with
`svg_serialization_mismatch`; Apub REJECTED through the real publication
mechanism with no published target and no staging residue; the legitimate
artifact for both subjects is still accepted.

## 3. Qualification

- All 132 existing controls preserved and passing (no control weakened); two
  new controls added (tests 47–48), combined **134/134 passing, 0 failures,
  0 errors, 0 skipped** (`control-results.json`).
- Test 47: serialization mutations A, B and C are rejected for both subjects
  with the precise diagnostic `svg_serialization_mismatch`.
- Test 48: mutation A through the actual `CLI.publish` mechanism is refused;
  no published target and no staging residue.
- Positive acceptance preserved for both subjects (legitimate artifact
  accepted; full four-format cross-check passes).
- Output preservation (verified): both retained subjects regenerated in
  disposable storage (two runs per subject); all four formats byte-identical
  across runs and unchanged versus the committed verified hash records. All
  eight existing hashes and both export identities unchanged
  (`verified-hashes.json`):

  | Subject | Output | SHA-256 (prefix) | Status |
  |---|---|---|---|
  | 889 | footage.json | `1a3a8cabbf8e…` | pinned match |
  | 889 | ledger.jsonl | `026d4f56fc21…` | pinned match |
  | 889 | review.md | `28d4f42dc789…` | unchanged |
  | 889 | sequence.svg | `f60378cc1015…` | unchanged |
  | 17 | footage.json | `707628098ac3…` | pinned match |
  | 17 | ledger.jsonl | `30ceb95ad066…` | pinned match |
  | 17 | review.md | `0316ca01a7d9…` | unchanged |
  | 17 | sequence.svg | `05bc205e88d8…` | unchanged |

  Export identities unchanged: 889
  `6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98`, 17
  `88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200`.
- Qualification verified from the committed tree (fresh checkout of the
  committed revision re-runs the full control suite).

## 4. Changed paths (authorized scope only)

- `c/tests/c30e_cctv_export/formats.py` — canonical serialization gate
- `c/tests/test_c30e_cctv_export_formats.py` — serialization controls 47–48
- `docs/experiments/C30E_E2_4CR2R1_WORKING.md` — this record
- `docs/experiments/evidence/C30E_E2_4CR2R1/run-20261218T075406Z/` — compact
  evidence (baseline/corrected repro, diagnostic preservation, control
  results, verified hashes, changed-path verification)
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` — append-only entry

All other tracked paths protected and unchanged
(`changed-paths.json`): no production/recorder/schema/frozen-validator/
capture-adapter/Makefile/previous-tooling/historical-evidence changes; no new
dependencies; no model/Metal/LLDB/network/optimization; no E2.4D/E2.5/C31.
No duplicate copies of unchanged export artifacts are retained.

## 5. Limitations preserved

Binding limitations carried forward unchanged: 889 INDETERMINATE mask 9; 17
COMPLETE_FOR_PROFILE; 965 capture plan; 16/forward cap; two-forward limit;
single producer; 64 MiB ceiling; containment ≠ dependency; envelopes ≠
occupancy; critical-path and recoverable-time eligibility UNKNOWN;
unavailable dimensions unavailable; trace export remains blocked by
`CLOCK_QUALIFICATION_REQUIRED`. The closed-document verifier continues to
bind the fixed E2.4C presentation contract; any future presentation change
requires a documented contract basis and a synchronized projection update.

## 6. Remaining blockers

No blockers. Awaiting independent review; no self-acceptance; E2.4D not
started.
