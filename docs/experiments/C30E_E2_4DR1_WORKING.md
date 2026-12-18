# C30E E2.4DR1 — Independent Reconciliation and Qualification Authority Closure (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.**

**Authorized baseline:** `0ea598b50e2ccd3702f3932f82e2ccbdfa0716af`.
Verified before modification: local HEAD, tracking ref `fork/feature-C30E-CCTV`
and actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`0ea598b50e2ccd3702f3932f82e2ccbdfa0716af` on branch `feature-C30E-CCTV`.

This is a qualification-tool correction campaign. No exporter implementation
file, accepted control, descriptor, binding, authority pin, historical
evidence, contract or production source was modified. No model launch, Metal
execution, LLDB, live service, clock calibration, optimization, E2.5, E3 or
C31 was performed or is authorized.

## 1. F01 — independent reconciliation integrity

### Reproduction against the committed baseline

All eight findings were reproduced on the committed baseline
(`0ea598b5`). Each corrupted artifact set was structurally valid and was
**incorrectly accepted with 14/14 checks passing**:

| Finding | Corruption | Baseline result |
|---|---|---|
| A | Ledger `subject_classification.unqualified_mask` 9 → 0 with contradictory names | ACCEPTED 14/14 |
| B | Ledger event header `task_id` changed | ACCEPTED 14/14 |
| C | Ledger TASK lifecycle code/name changed | ACCEPTED 14/14 |
| D | SVG event `data-state` CREATED → BEGIN | ACCEPTED 14/14 |
| E | SVG record-reference title offset 0 → 512 | ACCEPTED 14/14 |
| F | Markdown coverage status UNAVAILABLE → COMPLETE | ACCEPTED 14/14 |
| G | Historical ledger `export_id` → 64 zeroes | ACCEPTED 14/14 |
| H | Corresponding A/D `record_ref.role` events → stats | ACCEPTED 14/14 |

Root cause confirmed: the committed checker derived its expectations by
comparing the artifacts **with each other** and by matching loose substrings,
so two corrupted artifacts that agreed with each other satisfied the
obligation, and a semantic field could be satisfied by an unrelated
occurrence elsewhere in an artifact.

### Structural correction

`c/tests/e24d_independent_check.py` now derives every expectation from the
source bytes and the reviewed authority inputs. It still does not import the
exporter package, does not invoke `cross_check`/`cross_check_all`, does not
invoke the evidence decoder, model builder or any renderer, and is not a
second production validator, interpretation pipeline or publication
authority.

- **Source-grounded export identity.** The identity is recomputed from the
  actual input file digests using the documented identity derivation, so two
  corrupted artifacts that agree with each other cannot satisfy it.
- **Reviewed authority.** Canonical classification and codes, all dimension
  masks and mask-name lists, names, eligibility, completeness, findings
  semantics and the fixed plus attestation-derived limitation set come from
  the reviewed canonical attestation and the reviewed historical attestations.
- **Source bytes.** Per-record identity, lifecycle state and record
  references are decoded from the source event bytes with a minimal
  descriptor-driven reader.
- **Context-specific Markdown.** Every classification and coverage fact is
  checked inside its own review section; the §10.3 twelve-group coverage
  layers are checked in §4.1–§4.6.
- **Context-specific SVG.** Every mark is checked for its ordinal identity,
  its title record reference (role, index, offset, size), its title observed
  state and its shape `data-state`/`data-family` against the source record.

The checker now reports **25 obligations per subject**, all passing on both
retained subjects:

`a_parses`, `d_parses`, `b_parses`, `c_parses`,
`export_identity_source_grounded`, `export_identity_shared`,
`source_record_alignment`, `source_record_count`, `source_record_order`,
`record_ref_role_index_offset_size`, `event_identity_source_grounded`,
`a_d_event_agreement`, `event_lifecycle_source_grounded`,
`svg_marks_source_grounded`, `canonical_classification`, `dimension_masks`,
`canonical_semantics`, `historical_identities`, `evidence_input_bindings`,
`resource_facts`, `markdown_sections`, `markdown_coverage_context`,
`relationship_non_fabrication`, `temporal_non_fabrication`,
`fixed_limitations`.

All eight findings are now rejected, each by its own obligation:
A → `dimension_masks`; B → `a_d_event_agreement`; C →
`a_d_event_agreement`; D, E → `svg_marks_source_grounded`; F →
`markdown_coverage_context`; G → `export_identity_shared` +
`historical_identities`; H → `record_ref_role_index_offset_size`.

### Systematic bounded mutation corpus

A 23-case explicitly enumerated corpus (no randomness, no unbounded fuzzing,
no retained outputs) is exercised over the obligation classes: identity
(A/B), canonical classification and masks, names/eligibility/completeness
semantics, source record count and order, record-reference role/index/offset/
size, A/D event identity/lifecycle/payload, SVG mark reference and observed
state, context-specific Markdown coverage, historical identity and
non-override semantics, evidence input bindings and resource facts,
relationship and temporal non-fabrication, and the fixed limitation set.
Every case is rejected by its own obligation. The legitimate artifact set
satisfies every obligation for both subjects.

## 2. F02 — campaign verdict authority

### Reproduction against the committed baseline

Supplying `build_matrix()` with **SKIP for every individually referenced
control** returned **PASS for all 17 requirement rows**. Control ranges were
reported as `SEE_RANGE`, which never carried an outcome, and the verdict
recorded rather than enforced the protected-path scope, the resource-target
compliance, the control process exit status and the committed range.

### Correction

`c/tests/e24d_campaign.py` now constructs the matrix, the focused-group
coverage and the campaign verdict under one discipline:

- Only an **actual PASS** qualifies a control. `SKIP`, `FAIL`, `ERROR`,
  missing, unresolved and ambiguous controls never qualify a requirement.
- Every control range is expanded into its **exact test identities**; no
  range is ever a qualification result in its own right, and an empty
  expansion is `MISSING`.
- Ambiguous control identities (one reference matching several tests) are
  `AMBIGUOUS` and do not qualify.
- The twelve focused control groups use the same discipline.
- The expected baseline is **enforced before any campaign work**; a wrong
  baseline aborts with no control run.
- The control child process exit status and the actual control results are
  both checked.
- Resource-target compliance is an explicit verdict outcome.
- The protected-path scope is **enforced** (not merely recorded): a changed
  path outside the authorized scope fails the verdict.
- The evidence is bound to the actual committed range (baseline, HEAD, the
  commit list and the changed-path set since the baseline).
- The retained manifest and the final verdict are computed from one
  authority function, so they cannot disagree.

Negative controls for the qualification mechanism itself (all exercised in
disposable storage): deliberately skipped, failed, errored and missing
controls; an ambiguous identity; range expansion; focused-group discipline; a
wrong baseline; a non-zero control process; an exceeded resource target; an
unauthorized changed path; and a campaign that aborts before work on a wrong
baseline. The SKIP-for-everything reproduction now yields **0/17 rows PASS**.

## 3. F03 — remaining focused qualification gaps

**Q08 — relationships (component tier, real components).** Self-links,
cycles, missing endpoints and parent identities are exercised through the real
decoder and the real model/ledger projection on a synthetic bundle whose
family and count structure is unchanged, so the real model builder accepts
the fixture without any change to the pinned authority. The self-reference is
preserved verbatim (no repair), a two-node cycle yields exactly one
containment fact per parent-bearing record (no transitive closure, no
synthesised edge), a missing endpoint stays missing with no invented parent
and no derived dependency, and zero versus non-zero parent identities remain
distinct.

**Q08 — EDGE records (component tier, with an honest residual).** Under the
**accepted** descriptor the `source_rule` label policy admits no value, so the
real decoder refuses an unlabeled EDGE relationship observation with the
deterministic diagnostic `PRIVACY:label_not_in_source_policy:source_rule`
rather than admitting it. The observed/unobserved EDGE distinction is
therefore only reachable through a locally scoped **synthetic descriptor
variant** (a deep copy whose `source_rule` policy admits one synthetic
label); the real decoder and the real relationship projection are then
exercised on EDGE records with `observed` 1 and 0, and both are preserved
without inference. The pinned descriptor is asserted byte-identical before
and after. **Residual:** under the accepted descriptor an EDGE observation is
not decodable, and no accepted subject carries one; changing the protected
descriptor is not authorized.

**Q10 — conservation facts (component tier, real components).** Non-zero
`lost`, `pending`, `abandoned`, the six `dropped_*` counters, `outstanding`,
`owner_violations` and `shutdown_refusals` are decoded verbatim by the real
stats decoder, and a saturated `drop_epoch = 255` is preserved by the real
event decoder. Feeding non-zero loss through the real model builder leaves the
raw counters verbatim, keeps
`stats_interpretation: verbatim_no_exporter_conservation_verdict`, keeps the
qualified conclusion `NOT_ESTABLISHED_BY_EXPORTER` with
`raw_stats_preserved: true`, and keeps `findings_total`/`findings_truncated`
unavailable. No conservation success is inferred and no attestation is
manufactured.

**Q13 — resource boundaries (real enforcement, bounded caps).** The aggregate
input cap is enforced by the real preparation path at the accepted boundary
and refused one byte over it (`LIMIT:total_input_bytes`). Each per-role
limit is enforced the same way with a bounded lowered-cap injection, refusing
one byte over the cap with `LIMIT:<role>:file_too_large`. Input accounting
now distinguishes the copied **source-role** bytes (10,409 for the 17
subject; 456,779 for the 889 subject) from the **complete input set**
(26,264 and 481,415), which additionally carries the descriptor, bindings,
canonical attestation, historical attestations and the scope context
(15,855 and 24,636 authority bytes). The managed-workspace figure is
documented as the exporter's own fixed-per-record estimate of owned decoded
structures, indexes, render buffers and caches — explicitly **not** a process
measurement, excluding the interpreter and OS baseline, the retained input
bytes on disk and the output bytes. The 965-event profile and the 16 MiB /
128 MiB targets are unchanged.

**Q11 — file-access audit (runtime, calibrated).** The audit now spans
preparation, rendering **and** publication and instruments `builtins.open`,
`io.open`, `os.open`, `os.stat`, `os.lstat`, `os.listdir`, `os.scandir` and
`os.walk`. A deliberate calibration control proves the instrumentation
observes a forbidden access, so a clean audit is meaningful. Six forbidden
neighbouring files (including `prompt.txt`, `request.bin`, `environment.json`
and a validator log) are never opened and the evidence directory is never
enumerated. The sentinel reaches no artifact, stdout, stderr or diagnostic.

## 4. Controls and regression

**221/221 passing, 0 failures, 0 errors, 0 skipped**, exit status 0, command
`python3 -m unittest test_c30e_cctv_export test_c30e_cctv_export_formats test_c30e_cctv_export_e24d test_c30e_cctv_export_e24dr1`.

- Accepted 134 controls: unchanged and passing.
- E2.4D controls: all 55 obligations preserved (the four independent-checker
  controls were re-pointed at the corrected source-grounded API; the
  obligations they assert are unchanged and strengthened).
- E2.4DR1 controls: 32 new bounded controls.

## 5. Campaign verdict

`campaign-verdict.json` — **16/16 outcomes true**:

`baseline_match`, `control_process_exit_ok`, `controls_ok`,
`q01_q17_complete`, `focused_groups_complete`, `mutation_corpus_clean`,
`privacy_audit_passed`, `execution_boundary_passed`,
`atomic_publication_passed`, `independent_cross_check_passed`,
`output_hashes_match`, `export_identities_match`,
`resource_targets_within_budget`, `protected_path_scope_respected`,
`committed_range_bound`.

## 6. Measurements and preservation

| Subject | Source-role input bytes | Complete input set | Output A/B/C/D | Managed workspace estimate | Peak child RSS | Wall |
|---|---|---|---|---|---|---|
| 889 | 456,779 | 481,415 | 1,568,083 / 12,947 / 295,572 / 1,591,894 | 1,952,896 | 57,311,232 | 0.137 s |
| 17 | 10,409 | 26,264 | 40,027 / 6,200 / 9,752 / 36,513 | 36,736 | 32,047,104 | 0.005 s |

Fresh bounded child processes; `ru_maxrss` reported in bytes (Darwin). Both
subjects remain within the 16 MiB managed-workspace and 128 MiB RSS targets;
the 67,108,864-byte capture ceiling is unchanged and kept separate from the
offline exporter budgets.

All eight A/B/C/D hashes and both export identities are unchanged (889
footage `1a3a8cabbf8e…`, ledger `026d4f56fc21…`, review `28d4f42dc789…`, svg
`f60378cc1015…`; 17 footage `707628098ac3…`, ledger `30ceb95ad066…`, review
`0316ca01a7d9…`, svg `05bc205e88d8…`; identities
`6c42e9166d98ede8…` and `88837f45994ea83f…`). The 889 classification remains
INDETERMINATE with unqualified mask 9 and the 17 classification remains
COMPLETE_FOR_PROFILE; all six 889 historical attestations are preserved and
non-overriding. Hashes and results are retained; no duplicate copies of
unchanged export artifacts are stored.

## 7. Changed paths (authorized scope only)

- `c/tests/e24d_independent_check.py` — source-grounded reconciliation
- `c/tests/e24d_campaign.py` — verdict authority, scope enforcement, input
  accounting
- `c/tests/test_c30e_cctv_export_e24d.py` — the four independent-checker
  controls re-pointed at the corrected API (55 obligations preserved)
- `c/tests/test_c30e_cctv_export_e24dr1.py` — 32 new E2.4DR1 controls
- `docs/experiments/C30E_E2_4DR1_WORKING.md` — this record
- `docs/experiments/evidence/C30E_E2_4DR1/run-20261218T101015Z/` — compact
  evidence (baseline verification, control results, Q01–Q17 matrix, focused
  control coverage, campaign verdict, mutation corpus, privacy audit,
  execution-boundary audit, resource report, atomic publication results,
  independent cross-format reconciliation for both subjects, protected-path
  verification, campaign results, evidence manifest) — 128 KiB
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` — append-only entry

All other tracked paths protected and unchanged
(`protected-paths.json`): no exporter implementation file, accepted control,
descriptor, binding, authority pin, historical evidence, contract or
production source was modified; no new dependency.

## 8. Remaining limitations

Every previously accepted limitation is preserved unchanged: 3,902 E1 GPU
commands are a different population from the 32 camera-admitted commands;
whole-request computational coverage, GPU device intervals, qualified GPU
clock error, per-dispatch MULTI chains, authenticated caller provenance,
`findings_total`/`findings_truncated` and full numerical/KV/recurrent-state
equivalence remain unavailable. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN. Trace export remains blocked by
`CLOCK_QUALIFICATION_REQUIRED`. No performance, optimization or production
eligibility claim is derived from this offline campaign.

**Stated residuals (not blockers):**

- **EDGE observations under the accepted descriptor.** The accepted
  descriptor's `source_rule` label policy admits no value, so an EDGE
  relationship observation is refused by the real decoder. The
  observed/unobserved EDGE distinction is qualified only through a locally
  scoped synthetic descriptor variant, explicitly labelled as such, with the
  pinned descriptor asserted unchanged. No accepted subject carries an EDGE
  observation. Making this reachable under the accepted descriptor would
  require changing a protected descriptor and is not authorized.
- **Relationship shapes absent from the retained evidence.** Self-links,
  cycles and missing endpoints are component-tier synthetic qualifications
  over the real decoder and model projection; the retained subjects remain
  the positive end-to-end evidence and no new canonical pin was created.

Awaiting independent review. No self-acceptance.
