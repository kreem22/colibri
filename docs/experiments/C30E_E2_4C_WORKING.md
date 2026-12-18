# C30E E2.4C — Human-Readable Footage and Sequence Visualization (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.**

**Authorized baseline:** `136a47b47a926cae9db104d3964148ecc051b108`.
Verified before modification: local HEAD, tracking ref and actual remote
`git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`136a47b47a926cae9db104d3964148ecc051b108` on branch `feature-C30E-CCTV`.

## 1. Implementation summary

E2.4C implements the two remaining export formats and extends atomic
publication from two files to exactly four (A `footage.json`, B `review.md`,
C `sequence.svg`, D `ledger.jsonl`), all derived from the single canonical
interpretation model. No accepted A/D semantics, descriptor, authority binding
or interpretation was reopened.

- `c/tests/c30e_cctv_export/render.py`
  - `render_review(model)`: deterministic fixed-template Markdown (output B)
    with all eight required sections (identity/status, evidence bindings,
    interpretation/provenance, six coverage layers, task/envelope summary,
    per-command GPU lifecycle table, limitations/privacy, traceability
    legend). Every interpolated value is Markdown-context escaped
    (`_md_escape`/`_md_code`): `& < >` entities, backtick/bracket entities,
    pipe/backslash escaping, CR/LF entities. No raw HTML, comments, links,
    images, local paths or raw logs. Exact integer fidelity from the model;
    no retained-subject counts hardcoded.
  - `render_svg(model)`: deterministic static self-contained SVG (output C)
    with prominent heading `NO TIME AXIS — ORDER/LIFECYCLE VIEW ONLY`,
    export identity/profile, classification and unqualified mask, bounded
    scope, `Critical path: UNKNOWN`, `Recoverable time: UNKNOWN`, limitations
    and traceability legend. Presentation lanes per selected forward with
    ordinal marks derived from source identities and record order only.
    Every supplied event represented exactly once as `mark-<record_index>`
    with an exact `record_ref` in the mark `<title>`. TASK/GPU/other marks,
    parent-containment markers and source-derived dependency-evidence notes
    are visually distinct; no dependency edges are fabricated from
    containment. Observed GPU states only (ENCODE/COMMIT/COMPLETED/
    PUBLISHED/CONSUMED/ERROR/REFUSED/DISCARDED where present); no invented
    intermediate states. Deterministic XML metadata block carries export
    identity, profile, classification, masks and limitations. No time axis,
    timestamp-derived geometry, duration bars, intervals, SCHEDULED,
    scripts, animation, foreignObject, links, images or external resources.
- `c/tests/c30e_cctv_export/formats.py` (new)
  - Contract-aware verification for B and C grounded in the shared model and
    contract (§7.3, §7.4, §7.6, §8, §9, §10.4). Never re-decodes evidence,
    never parses output A as a second interpretation, never recomputes
    validator verdicts, and is not a second evidence validator.
  - `check_review`: size cap, UTF-8, LF-only, final newline, forbidden
    content tokens (script/html/img/iframe/comments/javascript:/http(s)/
    links), local-path pattern, all eight sections, required literals
    (identity, profile, classification, authority, UNKNOWN critical path and
    recoverable time, non-override statement, six coverage layer labels,
    containment/occupancy statements), every model limitation, every input
    digest/length, observed counts, per-command rows and observed states,
    historical non-override.
  - `check_svg`: size cap, well-formed XML, allowed element/attribute policy
    (rejects script/foreignObject/image/animate/set/use/a/link/textPath and
    href/on*/animation attributes and `url(`/`@import` substrings), required
    literals and metadata, every event represented exactly once by a
    deterministic mark id, no host timestamp value rendered, no SCHEDULED /
    interval / exclusive-occupancy tokens, fixed 12x12/6r mark geometry (no
    bars), and every rendered `data-state` grounded in observed source states.
- `c/tests/c30e_cctv_export/cli.py`
  - `publish()` now takes the four-file payload map, enforces per-output caps
    (A 134,217,728; B 67,108,864; C 67,108,864; D 134,217,728) and combined
    cap 268,435,456 without truncation; retains accepted staging, fsync,
    read-back verification, atomic rename, existing-target refusal and
    failure cleanup. `cross_check_all()` composes the accepted A/D byte-exact
    checks with the new B/C contract checks inside the publication unit.
  - Trace gate: `--trace-format` requests are refused with
    `CLOCK_QUALIFICATION_REQUIRED` before any preparation; no flag,
    conversion or synthetic coordinate bypasses it. `trace.json` not
    implemented.
- Python standard library only. No model launch, inference, Metal, LLDB,
  network or optimizer. No E2.4D/E2.5/C31 work.

## 2. Publication-test adaptation (documented per §9)

Two-file publication tests required mechanical adaptation to the four-file
unit; original integrity purposes preserved:

- `test_05_889_positive_export`: output-directory expectation extended from
  {footage.json, ledger.jsonl} to the exact four-file set.
- `test_67_publication_failure_blocks_output`,
  `test_80_publication_failure_fabricated_gpu_duration`,
  `test_81_publication_failure_incorrect_footage_digest`: call
  `CLI.publish` with the payload map (adding correctly rendered B/C beside
  the mutated A or D) instead of positional A/D arguments. Each still
  asserts the identical failure obligations: publication refused, no target
  directory created, no `.c30e-export-*` staging residue.

## 3. Controls

- Baseline regression: 86/86 accepted substantive controls preserved and
  passing (`test_c30e_cctv_export.py`).
- New focused format controls: 31/31 passing
  (`test_c30e_cctv_export_formats.py`, tests 01–31).
- Combined suites: **117/117 passing, 0 failures, 0 errors, 0 skipped**
  (recorded in `control-results.json`).

### 3.1 Requirement-to-test matrix (Q01–Q17, contract §10.2)

| Req | Obligation | E2.4C controls (new) | Baseline controls (preserved) | Boundary |
|---|---|---|---|---|
| Q01 | Deterministic byte-identical A/B/C/D and export_id | fmt test_23; closure run: 2 runs/subject, different cwd/temp/locale/TZ, all four outputs byte-identical | test_40 | — |
| Q02 | Authority binding, fail-closed classification | — | test_05, test_06, test_18–test_23 | — |
| Q03 | Historical preservation / no override | fmt test_06 (B renders non-override) | test_21, test_22, test_63, test_72, test_73, test_79 | — |
| Q04 | Structural decode / portability / descriptor | — | test_01–test_04, test_24–test_31 | — |
| Q05 | Integer fidelity and canonical encoding | — | test_08, test_56–test_58, test_82–test_86 | — |
| Q06 | Temporal non-fabrication | fmt test_14 (no time axis/timestamps), test_15 (no fabricated GPU states) | test_12, test_33–test_35, test_78 | Qualified clock semantics deferred to E2.4D |
| Q07 | Coverage / layer separation | fmt test_03 (six layers), test_21 (cross-format counts) | test_11, test_39, test_53–test_55 | — |
| Q08 | Relationship semantics | fmt test_06 (containment ≠ dependency in B), test_16 (SVG kind distinction) | test_36 | — |
| Q09 | Lifecycle/refusal/error/discard fidelity | fmt test_15 (observed states only), check_review per-command rows/states | test_37 | — |
| Q10 | Conservation/stats verbatim, no second validator | — | test_38 | — |
| Q11 | Privacy allowlist, no forbidden ingestion | fmt test_04 (no local paths in B), test_10 (forbidden content rejected) | test_32, test_48–test_52 | — |
| Q12 | Hostile/malformed input | fmt test_07 (hostile Markdown escaping), test_17–test_19 (SVG forbidden elements/refs/malformed XML) | test_28–test_31 | — |
| Q13 | Bounded resources and output limits | fmt test_24 (all caps), test_25 (oversize B rejected) | test_43, test_53, test_54 | — |
| Q14 | Atomic publication and failure handling | fmt test_26 (failure leaves no target/staging), test_27 (existing target preserved), test_28 (exactly four files) | test_41, test_42, test_67, test_80, test_81 | — |
| Q15 | Format contracts A/B/C/D | fmt test_01–test_22, test_30, test_31 | test_56–test_58 | — |
| Q16 | Traceability and immutable inputs | fmt test_12 (every event represented/referenced) | test_07, test_45–test_47, test_64–test_66, test_74 | — |
| Q17 | Boundary / non-interference | fmt test_29 (trace refusal, no output created) | test_44 (static boundary audit) | trace.json deferred to qualified-clock assignment (E2.4D) |

Obligations requiring a qualified clock artifact (trace export, time-axis
geometry) are boundary-documented to E2.4D and were not claimed as passed.
No unexecuted obligation is claimed.

## 4. Accepted-evidence interpretations (verified, not hardcoded)

889-event subject: export_id
`6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98`,
canonical INDETERMINATE (code 0), unqualified mask 9 = IDENTITY|RELATIONSHIP,
729 TASK / 160 GPU records, 243/32/275 distinct IDs, 29 GEMV + 3 MULTI,
32 admitted commands, 16/forward cap, two selected forwards, 3,902 E1
request-wide commands rendered as a separate supplied caller assertion,
six historical attestations non-overriding. 17-event subject: export_id
`88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200`,
COMPLETE_FOR_PROFILE, unqualified mask 0, separate model-free fixture
identity preserved. All values are read from the accepted model and
bindings; renderers contain no retained-subject count literals.

## 5. Output preservation and hashes

A/D regenerated in disposable storage for both subjects and verified
byte-identical to the pinned accepted hashes (STOP conditions not triggered):

| Subject | Output | SHA-256 | Bytes |
|---|---|---|---|
| 889 | footage.json | `1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af` | 1,568,083 |
| 889 | ledger.jsonl | `026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0` | 1,591,894 |
| 889 | review.md (B) | `28d4f42dc789b671a460dbd0c11f15eadad6b953295f2e64d465d557b013f01d` | 12,947 |
| 889 | sequence.svg (C) | `f60378cc101533819ec3ce278bf0425d67692c7215d3603640504631d471b426` | 295,572 |
| 17 | footage.json | `707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc` | 40,027 |
| 17 | ledger.jsonl | `30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e` | 36,513 |
| 17 | review.md (B) | `0316ca01a7d91ebda7d5345eb689a3492a8b4327a8eda542d25db949c453988b` | 6,200 |
| 17 | sequence.svg (C) | `05bc205e88d8a5ecd3be9a78a55711a3f678a535ca4ee7c4d91877ef56bd8615` | 9,752 |

Both export identities unchanged. All outputs far below caps (max 1.6 MB vs
67–134 MB caps; combined max ~3.5 MB vs 268,435,456).

## 6. Retained B/C examples

Full review.md and sequence.svg for both accepted subjects retained at
`docs/experiments/evidence/C30E_E2_4C/run-20261218T050421Z/subject-889/` and
`.../subject-17/`. A/D output files and original input blobs were not
duplicated. Compact records: `verified-hashes.json`, `control-results.json`,
`resource-report.json` in the same run directory.

## 7. Resource observations

Offline, stdlib-only, deterministic. 889-subject export wall time ≈ 0.12 s,
17-subject ≈ 0.003 s per run (process-wide maxrss recorded in
`resource-report.json`; the harness process also hosts the test runner, so
the figure is an upper bound, not an export-only measurement). No model,
Metal, LLDB, network or recorder access at any point.

## 8. Changed paths (authorized scope only)

- `c/tests/c30e_cctv_export/render.py` (B/C renderers added)
- `c/tests/c30e_cctv_export/formats.py` (new — B/C contract verification)
- `c/tests/c30e_cctv_export/cli.py` (four-file publication, caps, cross-check composition, trace gate)
- `c/tests/test_c30e_cctv_export.py` (publication-test adaptation only, §2)
- `c/tests/test_c30e_cctv_export_formats.py` (new — 31 format controls)
- `docs/experiments/C30E_E2_4C_WORKING.md` (this record)
- `docs/experiments/evidence/C30E_E2_4C/run-20261218T050421Z/` (new evidence)
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` (append-only entry)

Protected paths (production sources, Makefile, backend, kernels, recorder,
capture adapter, schema, frozen validator, historical evidence, pinned
descriptors) untouched.

## 9. Remaining limitations and blockers

- Qualified trace export remains blocked by design
  (`CLOCK_QUALIFICATION_REQUIRED`); trace.json not implemented.
- GPU device intervals, clock error, SCHEDULED, per-dispatch MULTI chains,
  whole-request coverage and authenticated caller provenance remain
  unavailable as accepted; critical-path and recoverable-time eligibility
  remain UNKNOWN in all outputs.
- Resource measurement is process-wide (harness), reported honestly.
- No blockers. Awaiting independent review; no self-acceptance; E2.4D not
  started.