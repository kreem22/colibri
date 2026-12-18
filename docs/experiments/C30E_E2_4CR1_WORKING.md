# C30E E2.4CR1 — Human-Readable and Visual Output Integrity Closure (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.**

**Authorized baseline:** `ec5890ea11a8362a81a3a7c411815364ab23c7fa`.
Verified before modification: local HEAD, tracking ref and actual remote
`git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`ec5890ea11a8362a81a3a7c411815364ab23c7fa` on branch `feature-C30E-CCTV`.

## 1. Independent findings reproduced on the committed baseline

A pristine detached worktree of baseline `ec5890ea` was used to exercise the
committed verifier. All five independent review mutations were incorrectly
ACCEPTED (evidence: `repro-baseline.txt`):

| Finding | Mutation | Baseline result |
|---|---|---|
| F01 | First Markdown coverage `Status: UNAVAILABLE` → `Status: COMPLETE` | ACCEPTED |
| F02 | Append `<div>unexpected raw markup</div>` | ACCEPTED |
| F03 | First SVG observation `data-state` CREATED → BEGIN (identity retained) | ACCEPTED |
| F04 | First SVG observation record-reference byte offset 0 → 512 | ACCEPTED |
| F05 | First SVG mark `x` 32 → 999999 (outside viewBox) | ACCEPTED |

Root cause confirmed: the E2.4C verifier predominantly checked substring
presence, global state membership, mark identities and selected
element/attribute restrictions; none established complete agreement between
the rendered artifact and the canonical model in correct semantic context.

## 2. Root-cause correction (no mutation-specific conditions)

`c/tests/c30e_cctv_export/formats.py` was rewritten as a complete,
deterministic, contract-aware output-integrity verifier following the
E2.4BR3/BR3R1 lesson: expectations are constructed independently from the
single canonical model (the renderer is never re-executed as an oracle), no
second evidence decoder, interpretation pipeline or evidence validator is
introduced, and validator verdicts are never recomputed.

### 2.1 Markdown integrity (output B)

- The contract-required projection is reconstructed line-by-line from the
  canonical model (`_expected_review_lines`), covering all eight sections:
  export identity and input bindings, canonical classification and masks,
  historical attestation authority and non-override, findings availability,
  six coverage layers, observed counts, per-command lifecycle facts with
  source references, all limitations and privacy notices, traceability legend.
- The artifact is compared line-by-line against that model-grounded
  projection. Every value is bound to its own semantic context (its template
  line), so an unrelated occurrence of a correct number/identifier/state
  cannot satisfy an incorrect field. Added content fails
  (`review_unauthorized_content`), omitted content fails
  (`review_omitted_content`), altered content fails
  (`review_line_contradiction`).
- Privacy/escaping policy strengthened: ANY raw `<` is rejected
  (`review_raw_html`) — not merely selected tag names; escaped entities are
  the only permitted form. Forbidden-content tokens and local-path patterns
  retained.

### 2.2 SVG integrity (output C)

Per source event, the graphical representation is now verified exactly:

- Mark identity and sequence: the document-order sequence of `mark-<index>`
  groups must equal the deterministic lane/ordinal sequence derived from the
  model (sorted selected forwards, source event order). Injected, omitted or
  reordered marks fail.
- Record reference: each mark's `<title>` must equal the exact model-bound
  `record_ref role/index/offset/length/state` string for THAT event
  (`svg_mark_record_ref_mismatch`).
- Family and kind: shape tag/class/`data-family` must match the event family
  (TASK square, GPU circle, other rectangle) (`svg_mark_family_mismatch`).
- Observed state: each mark's `data-state` must equal its own event's
  observed state — global membership is no longer sufficient
  (`svg_mark_state_mismatch`).
- Relationship semantics: parent-containment marker present iff the model
  records containment for that record, carrying
  `parent_containment_not_dependency`; fabricated containment fails
  (`svg_mark_containment_mismatch`).
- Deterministic placement: within each lane, marks must follow the ordinal
  grid (60 columns, 16px steps) relative to the lane origin
  (`svg_mark_placement_mismatch`).
- Visibility: every rect/circle must lie fully inside the declared viewBox
  with positive dimensions; out-of-canvas or hidden geometry fails
  (`svg_mark_out_of_bounds`).
- Text/metadata/title/desc: every `<text>` element in document order must
  equal the model-grounded expected text projection (heading, identity,
  profile, classification, masks, UNKNOWN critical path/recoverable time,
  bounded scope, legend, lane titles, traceability, limitations); the XML
  metadata block must exactly match the model-bound export identity,
  profile, classification, mask and limitations
  (`svg_text_*`, `svg_metadata_mismatch`, `svg_title_mismatch`,
  `svg_desc_mismatch`, `svg_aria_label_mismatch`).
- Retained: element/attribute allowlist and policy, external-reference
  rejection, timestamp non-rendering, SCHEDULED/interval/occupancy token
  rejection, fixed 12x12/r6 mark geometry, lane count, and the global
  observed-state bound as a secondary check.

### 2.3 Publication integrity

`cli.py` unchanged: exact-byte A/D checks, caps, staging/fsync/read-back,
atomic rename, existing-target refusal and failure cleanup all preserved.
Contradictory B/C content now fails inside `cross_check_all` before rename.
New focused publication controls (tests 40–41) prove a Markdown contradiction
and an SVG semantic contradiction each leave no published target and no
staging directory.

### 2.4 Renderers

`render.py` unchanged: no concrete B/C rendering defect was found, so both B
and C outputs remain byte-identical to the committed E2.4C evidence (no
unneeded visual redesign).

## 3. Qualification

- Existing 117 substantive control obligations: all preserved and passing
  (no control weakened; E2.4C controls 01–31 unchanged in intent).
- 11 new focused controls (tests 32–42): F01–F05 regressions with intended
  diagnostic reasons, omitted content, extra content, incorrect
  record-specific semantics (globally valid state assigned to the wrong
  mark), Markdown/SVG publication failure controls, and a positive
  both-subjects full cross-check control.
- Combined: **128/128 passing, 0 failures, 0 errors, 0 skipped**
  (`control-results.json`).
- Post-correction mutation repro: all five findings REJECTED for the intended
  reasons — F01 `review_line_contradiction`, F02 `review_raw_html`, F03
  `svg_mark_state_mismatch:0`, F04 `svg_mark_record_ref_mismatch:0`, F05
  `svg_mark_out_of_bounds` (evidence: `repro-corrected.txt`); legitimate
  renders for both subjects still accepted.
- Requirement-to-test matrix: no E2.4C row changes required; E2.4CR1 rows are
  additive — Q12 (hostile content) strengthened by tests 33/37/38, Q14
  (publication failure) by tests 40/41, Q15 (format contracts) by tests
  32/34–36/39/42. E2.4D/clock-qualification boundaries unchanged.

## 4. Output preservation (verified)

Both retained subjects regenerated in disposable storage; two runs per
subject under different cwd/temp/locale/TZ produced byte-identical outputs
for all four formats:

| Subject | Output | SHA-256 | Status |
|---|---|---|---|
| 889 | footage.json | `1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af` | pinned match |
| 889 | ledger.jsonl | `026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0` | pinned match |
| 889 | review.md | `28d4f42dc789b671a460dbd0c11f15eadad6b953295f2e64d465d557b013f01d` | unchanged vs E2.4C |
| 889 | sequence.svg | `f60378cc101533819ec3ce278bf0425d67692c7215d3603640504631d471b426` | unchanged vs E2.4C |
| 17 | footage.json | `707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc` | pinned match |
| 17 | ledger.jsonl | `30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e` | pinned match |
| 17 | review.md | `0316ca01a7d91ebda7d5345eb689a3492a8b4327a8eda542d25db949c453988b` | unchanged vs E2.4C |
| 17 | sequence.svg | `05bc205e88d8a5ecd3be9a78a55711a3f678a535ca4ee7c4d91877ef56bd8615` | unchanged vs E2.4C |

Export identities unchanged: 889
`6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98`, 17
`88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200`.
889 canonical INDETERMINATE mask 9; 17 COMPLETE_FOR_PROFILE; six
non-overriding historical attestations; coverage/resource limits, GPU timing
and SCHEDULED unavailable, critical-path/recoverable-time UNKNOWN and the
trace gate (`CLOCK_QUALIFICATION_REQUIRED`) all preserved.

No duplicate large output files or input blobs committed; no new B/C examples
retained because their contents are unchanged.

## 5. Changed paths (authorized scope only)

- `c/tests/c30e_cctv_export/formats.py` — rewritten B/C integrity verifier
- `c/tests/test_c30e_cctv_export_formats.py` — new controls 32–42
- `docs/experiments/C30E_E2_4CR1_WORKING.md` — this record
- `docs/experiments/evidence/C30E_E2_4CR1/run-20261218T053554Z/` — compact
  qualification evidence (hashes, controls, resource report, baseline and
  corrected mutation repro records)
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` — append-only entry

`render.py` and `cli.py` required no changes. Protected paths untouched: no
production/Makefile/backend/kernel/recorder/capture-adapter/schema/frozen-
validator/historical-evidence/descriptor/pinned-authority changes; no new
dependencies; no model/Metal/LLDB/optimization; no E2.4D/E2.5/C31.

## 6. Remaining limitations and blockers

- Qualified trace export remains blocked by design
  (`CLOCK_QUALIFICATION_REQUIRED`); trace.json not implemented.
- Unavailable dimensions remain unavailable as accepted.
- The Markdown verifier reconstructs the fixed E2.4C template from the model;
  any future template change requires a documented contract basis and a
  synchronized verifier update (same discipline as the BR3R1 ledger gate).
- Resource measurement is process-wide (harness), reported honestly.
- No blockers. Awaiting independent review; no self-acceptance; E2.4D not
  started.