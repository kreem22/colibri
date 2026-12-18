# C30E E2.4CR2 — Complete SVG Document Integrity Closure (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.**

**Authorized baseline:** `8fb06f7d00997b54e05c6bd474799b2eaa12386e`.
Verified before modification: local HEAD, tracking ref and actual remote
`git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`8fb06f7d00997b54e05c6bd474799b2eaa12386e` on branch `feature-C30E-CCTV`.

E2.4B–E2.4CR1 accepted findings were not reopened: 128/128 committed
controls, five E2.4CR1 closures, eight accepted A/B/C/D hashes, both export
identities, publication scope and protected paths all preserved.

## 1. Independent residual reproduced on the committed baseline

A pristine detached worktree of baseline `8fb06f7d` was used. All eight
residual mutations plus the publication variant of A were incorrectly
ACCEPTED (evidence: `repro-baseline.txt`):

| Finding | Mutation | Baseline result |
|---|---|---|
| A | CSS appended inside `<style>` hiding all mark classes | ACCEPTED |
| Apub | Mutation A through the real four-file publication mechanism | ACCEPTED (published SVG with hidden marks) |
| B | SVG namespace declaration removed | ACCEPTED |
| C | Namespace replaced with `urn:unrelated` | ACCEPTED |
| D | Additional graphical shape inside an event-mark group (globally valid state) | ACCEPTED |
| E | Unauthorized text inserted between XML elements (tail injection) | ACCEPTED |
| F | Containment polygon moved outside the viewBox | ACCEPTED |
| G | Main heading text moved outside the viewBox | ACCEPTED |
| H | XML comment with synthetic privacy sentinel inserted | ACCEPTED |

Root cause confirmed: the E2.4CR1 verifier validated selected properties
(semantic per-record checks, element/attribute allowlists) rather than the
complete document structure and presentation; element-name/attribute-name
allowlists alone do not establish document integrity.

## 2. Root-cause correction (no mutation-specific conditions)

`c/tests/c30e_cctv_export/formats.py` gains a comprehensive closed-document
verification layer (`_check_svg_closed_document`) on top of the existing
semantic layer (which is retained unchanged so precise per-record diagnostics
and all existing controls are preserved):

- **Independent expected projection:** `_expected_svg_bytes(model)` constructs
  the complete expected SVG document from the single canonical model plus the
  fixed E2.4C presentation contract constants (canvas 1200, margin 32,
  60-column grid, 16px steps, lane stacking accumulation, fixed stylesheet,
  fixed annotation texts). The renderer is never invoked as an oracle. The
  projection was verified byte-identical to the frozen legitimate artifacts
  for both retained subjects (positive acceptance preserved).
- **Complete structural agreement:** both documents are parsed with an
  identical recording TreeBuilder and compared node-by-node: exact root tag
  with SVG namespace URI, exact element hierarchy/order/multiplicity,
  complete attribute name/value sets, text content (titles, descriptions,
  metadata, heading, header, legend, lane titles, annotations), and exact
  tail text. Any missing, added, duplicated, reordered, contradictory or
  hidden element/attribute/text/tail fails
  (`svg_document_mismatch:<path>:<reason>`).
- **Parser-discarded content accounted for:** the recording TreeBuilder
  captures comments and processing instructions that default parsing
  silently discards; raw checks additionally reject `<!--`, `<!DOCTYPE` and
  any `<?` beyond the single exact XML declaration
  (`svg_unauthorized_comment`, `svg_unauthorized_doctype`,
  `svg_unauthorized_processing_instruction`, `svg_declaration_mismatch`).
  Namespace removal/replacement fails the root tag comparison.
- **Stylesheet policy:** the fixed ten-rule stylesheet is part of the expected
  projection; appended/modified CSS (including `display:none` hiding rules)
  fails text agreement. No general-purpose CSS parser is introduced.
- **Geometry:** absolute lane geometry, mark placement, legend and annotation
  positions follow the deterministic contract layout inside the expected
  projection; canvas dimensions are bound to the computed contract height.
  Every coordinate is additionally checked finite (`math.isfinite`), bounded
  (inside the declared viewBox) and well-formed for polygons, text and
  rect/circle attributes (`svg_coordinate_not_finite`,
  `svg_coordinate_out_of_bounds`, `svg_coordinate_malformed`).
- **No second decoder/validator/dependency:** verification remains grounded
  in the shared canonical model; Python standard library only.

Post-correction repro (`repro-corrected.txt`): A, Apub, B, C, D, E, F, G, H
all REJECTED with precise structural diagnostics; legitimate artifacts for
both subjects still accepted.

## 3. Qualification

- All 128 existing controls preserved and passing (no control weakened).
- Systematic bounded mutation matrix (tests 43–44): 41 representative
  mutations across both subjects covering namespace/document structure
  (removed/replaced namespace, removed declaration, added doctype, role and
  aria-label changes), missing/added/duplicated/reordered elements (title,
  metadata, style, legend item, lane rect, marks duplicated/removed/
  reordered, extra text/rect injected, header lines swapped), missing/
  additional/contradictory attributes (mark attribute removal/addition,
  class/family contradiction), stylesheet manipulation and hidden marks
  (appended hiding CSS, modified rule), arbitrary text/comments/PIs/tails,
  canvas/lane/text/graphical geometry (heading moved, heading text changed,
  canvas resized, lane rect moved/removed, lane title changed, mark moved,
  mark geometry changed, non-finite `NaN` and malformed coordinates),
  relationship marks (containment removed/moved/fabricated/relation changed)
  and event-specific semantic contradictions (record_ref corrupted, state
  substituted with a globally valid donor state).
- Publication controls (tests 45–46): the hidden-marks stylesheet mutation
  (finding A) and comment injection through the actual `CLI.publish`
  mechanism are rejected; no published target and no staging residue.
- Positive controls retained (tests 42, 30, 31, baseline publication tests).
- Combined: **132/132 passing, 0 failures, 0 errors, 0 skipped**.
- Structural verification coverage matrix:
  `structural-verification-coverage.json` in the evidence directory.

## 4. Output preservation (verified)

Both retained subjects regenerated in disposable storage (two runs per
subject, different cwd/temp/locale/TZ); all four formats byte-identical
across runs and unchanged versus the committed E2.4C/E2.4CR1 verified hash
records:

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

Full hashes: `verified-hashes.json`. Export identities unchanged: 889
`6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98`, 17
`88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200`.

`render.py` was NOT modified: no defect in the genuine retained SVG artifacts
was found (the residual findings are verifier negative controls). No output
change was required; no STOP condition triggered. Historical evidence was not
regenerated in place; no duplicate large artifacts retained.

Binding limitations preserved: 889 INDETERMINATE mask 9; 17
COMPLETE_FOR_PROFILE; 965 capture plan; 16/forward cap; two-forward limit;
single producer; 64 MiB ceiling; containment ≠ dependency; envelopes ≠
occupancy; critical-path/recoverable-time UNKNOWN; unavailable dimensions
unavailable; trace export blocked by `CLOCK_QUALIFICATION_REQUIRED`.

## 5. Changed paths (authorized scope only)

- `c/tests/c30e_cctv_export/formats.py` — closed-document verification layer
- `c/tests/test_c30e_cctv_export_formats.py` — mutation matrix tests 43–44,
  publication controls 45–46
- `docs/experiments/C30E_E2_4CR2_WORKING.md` — this record
- `docs/experiments/evidence/C30E_E2_4CR2/run-20261218T055311Z/` — compact
  evidence (baseline/corrected repro, control results, verified hashes,
  coverage matrix, mutation qualification, resource report)
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` — append-only entry

All other tracked paths protected and unchanged: no production/recorder/
schema/frozen-validator/capture-adapter/Makefile/previous-tooling/historical-
evidence changes; no new dependencies; no model/Metal/LLDB/network/
optimization; no E2.4D/E2.5/C31.

## 6. Resource measurements and method

Offline, stdlib-only. Process-wide `ru_maxrss` and wall time recorded per
subject in `resource-report.json` (harness process hosts the test runner, so
RSS is an upper bound, not export-only). 889-subject export ≈ 0.12 s wall.
No model launch, Metal execution, LLDB or network use by the exporter.

## 7. Remaining limitations and blockers

- The closed-document verifier binds the fixed E2.4C presentation contract;
  any future presentation change requires a documented contract basis and a
  synchronized projection update.
- Qualified trace export remains blocked by design.
- Resource measurement is process-wide (harness), reported honestly.
- No blockers. Awaiting independent review; no self-acceptance; E2.4D not
  started.