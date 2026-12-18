# C30E E2.4DR1R1 — Campaign Fail-Closed Authority Closure (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.**

**Authorized baseline:** `173a8110087493d321e34a4912bb550539ff26cd`.
Verified before modification: local HEAD, tracking ref `fork/feature-C30E-CCTV`
and actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`173a8110087493d321e34a4912bb550539ff26cd` on branch `feature-C30E-CCTV`.

Qualification-tool correction only. The independent reconciliation checker, the
exporter implementation, the accepted descriptors and authority pins, the
production sources, the historical evidence and the previously accepted
control obligations are **not** modified. No model launch, Metal execution,
LLDB, optimization, E2.5, E3 or C31.

**Accepted continuity is not reopened:** the 221 accepted controls, the 25/25
independent reconciliation of both subjects, the eight F01 mutations, the
accepted F01 and F03 findings, the eight output hashes, the two export
identities, the 14 committed manifest entries, the authorized committed scope
and the accepted EDGE refusal under the pinned descriptor are carried
forward unchanged.

## 1. F02 residual A — control resolution

### Reproduction against the committed baseline

`resolve_control("formats.test_01..test_02", …)` was independently reproduced
as incorrectly qualifying in all three scenarios:

| Scenario | Committed baseline | Corrected |
|---|---|---|
| A1 — test 01 PASS, test 02 SKIP | **PASS** (incorrect) | `SKIP` |
| A2 — test 01 PASS, test 02 missing | **PASS** (incorrect) | `MISSING` |
| A3 — test 01 ambiguous, test 02 missing | **PASS** (incorrect) | `AMBIGUOUS` |

Two root causes confirmed. First, range expansion derived the *required*
identities from the executed results, so a required control that never ran
simply disappeared from the requirement. Second, the outcome aggregation used
`sorted(outcomes)[0]`, which selects `PASS` when a non-passing outcome is also
present (`sorted(["PASS", "SKIP"])[0] == "PASS"`), and ambiguity inside a range
was not detected at all. A related form of the same defect raised an
unhandled `KeyError` instead of failing closed.

### Structural correction (`c/tests/e24d_campaign.py`)

- **Independently established required inventory.** The complete 231-control
  inventory is derived statically from the *declared* test methods of the four
  control suites (`required_control_inventory()`). It is a declaration of
  required obligations, never an execution result, so a control that failed to
  run can no longer drop out of the requirement.
- **Exactly one expected identity and an actual PASS.** Every required
  control must resolve to exactly one expected test identity whose executed
  outcome is `PASS`. `MISSING`, `SKIP`, `FAIL`, `ERROR`, `UNKNOWN` and
  `AMBIGUOUS` never qualify, and the reported status is the most severe
  non-passing outcome (never a `PASS` selected by ordering).
- **Ranges expand against the required inventory.** `expand_control_range()`
  expands over the required inventory rather than over executed results; an
  empty expansion is `MISSING`.
- **Explicit inventories replace ranges.** The two range references
  (`formats.test_01..test_21`, `base.test_56..test_66`) are replaced by the
  complete explicit 32-identity inventory, so no requirement depends on range
  expansion at all.
- **Completeness is a verdict outcome.** The new
  `required_controls_complete` outcome requires every one of the 231
  required controls to have been executed exactly once and to have passed;
  a skipped or missing required control makes the campaign incomplete even if
  every matrix row would otherwise qualify.

The SKIP-for-everything reproduction now yields **0/17 rows PASS**, as before;
the range scenarios A1–A3 now fail closed with `SKIP`, `MISSING` and
`AMBIGUOUS` respectively.

## 2. F02 residual B — protected-path authority

### Reproduction against the committed baseline

`protected_path_scope()` was reproduced as incorrectly permitting:

- `c/tests/e24d_campaign.py.bak` (prefix match on an authorized file name)
- `docs/experiments/evidence/C30E_E2_4D/run-…/control-results.json`
- `docs/experiments/evidence/C30E_E2_4DR1/run-…/control-results.json`

Root cause: unrestricted prefix matching was applied uniformly to file
authorizations and directory authorizations, and the directory authorizations
recursively covered already accepted historical evidence trees.

### Structural correction

- **Exact file authorizations.** The scope profile lists the authorized files
  by exact path and matches them exactly. A lookalike file name
  (`…campaign.py.bak`, `…campaign.py.orig`), a path with an extra component
  (`…campaign.py/evil`) and a sibling with a similar name are all outside the
  scope.
- **One explicitly authorized new evidence boundary.** Only the new
  `docs/experiments/evidence/C30E_E2_4DR1R1/` tree is authorized, and only at
  the `run-<timestamp>/<file>` level. Sibling directories, nested trees and
  sibling campaign evidence directories are outside the scope. Earlier evidence
  trees (E2.4D, E2.4DR1) are historical and are **not** recursively
  authorized.
- **Protected dirty content cannot qualify a different tree.** The verdict now
  requires that no dirty tracked path lies outside the authorized scope and no
  dirty tracked path lies in the code tree (`protected_dirty_content_absent`),
  and that the tested implementation is exactly the recorded revision
  (`implementation_commit_bound`, derived inside the authority function so it
  cannot be asserted independently of its inputs). A campaign run against a
  dirty implementation tree therefore fails closed — demonstrated by the
  pre-commit trial run, which failed on exactly these two outcomes.
- **Append-only handover obligation.** The committed handover content must be
  an exact prefix of the current content; the new
  `handover_append_only_respected` outcome enforces it.

## 3. Focused qualification

Ten new bounded controls were added to
`c/tests/test_c30e_cctv_export_e24dr1.py` (tests 13–22):

- `test_13_range_mixed_pass_and_non_pass_does_not_qualify` (A1)
- `test_14_range_missing_required_identity_does_not_qualify` (A2)
- `test_15_range_ambiguous_identity_does_not_qualify` (A3)
- `test_16_range_expansion_uses_the_required_inventory` (required identities
  come from the inventory, not from the executed results)
- `test_17_required_inventory_must_be_complete_and_pass`
- `test_18_lookalike_filename_is_not_authorized` (B)
- `test_19_historical_evidence_directories_are_not_authorized` (B)
- `test_20_unauthorized_sibling_directory_is_not_authorized` (B)
- `test_21_exact_file_authorization_and_append_only_handover` (B)
- `test_22_dirty_protected_content_cannot_qualify` (B)

The twelve previously accepted campaign-verdict controls are preserved with
their obligations unchanged and re-pointed at the corrected authority.

**Controls: 231/231 passing, 0 failures, 0 errors, 0 skipped** (134 accepted +
55 E2.4D + 42 E2.4DR1), command
`python3 -m unittest test_c30e_cctv_export test_c30e_cctv_export_formats test_c30e_cctv_export_e24d test_c30e_cctv_export_e24dr1`.

## 4. Campaign verdict — actual outcome count

**The authoritative verdict function has 19 outcomes** (the pre-correction
function had **15**). The E2.4DR1 report and working record stated "16/16";
that count was wrong — it did not match the authoritative function. The
actual count is reported here from the function itself
(`campaign-verdict.json#/outcome_count`), not asserted by hand.

Outcomes: `baseline_match`, `control_process_exit_ok`, `controls_ok`,
`required_controls_complete`, `q01_q17_complete`, `focused_groups_complete`,
`mutation_corpus_clean`, `privacy_audit_passed`,
`execution_boundary_passed`, `atomic_publication_passed`,
`independent_cross_check_passed`, `output_hashes_match`,
`export_identities_match`, `resource_targets_within_budget`,
`protected_path_scope_respected`, `protected_dirty_content_absent`,
`handover_append_only_respected`, `implementation_commit_bound`,
`committed_range_bound`.

## 5. Commit binding

The campaign is bound to the **actual tested implementation commit**: the
implementation is committed first, and the campaign is then executed from an
isolated checkout of that commit, where the code tree is clean and the
`implementation_commit_bound` and `protected_dirty_content_absent` outcomes
are satisfied by construction rather than by assertion. The retained evidence
records that implementation commit, its baseline and the commit list. The
subsequent **evidence-only publication commit is identified separately** and
is not part of the tested implementation; no circular self-hashing of the
final commit is attempted.

## 6. Preservation

Both genuine independent reconciliations were re-run on both retained
subjects: **25/25 obligations each, 0 failures**. All eight A/B/C/D hashes
and both export identities are unchanged (889 footage `1a3a8cabbf8e…`, ledger
`026d4f56fc21…`, review `28d4f42dc789…`, svg `f60378cc1015…`; 17 footage
`707628098ac3…`, ledger `30ceb95ad066…`, review `0316ca01a7d9…`, svg
`05bc205e88d8…`; identities `6c42e9166d98ede8…` and `88837f45994ea83f…`). The
889 classification remains INDETERMINATE with unqualified mask 9 and the 17
classification remains COMPLETE_FOR_PROFILE; all six 889 historical
attestations are preserved and non-overriding. Resource, privacy,
execution-boundary and atomic-publication qualifications are unchanged and
passing.

## 7. Changed paths (authorized scope only)

- `c/tests/e24d_campaign.py` — fail-closed control resolution and protected
  path authority
- `c/tests/test_c30e_cctv_export_e24dr1.py` — ten new focused controls
- `docs/experiments/C30E_E2_4DR1R1_WORKING.md` — this record
- `docs/experiments/evidence/C30E_E2_4DR1R1/run-20261218T111520Z/` — compact
  evidence
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` — append-only entry

All other tracked paths protected and unchanged. The independent reconciliation
checker (`c/tests/e24d_independent_check.py`), the exporter implementation,
the accepted descriptors, authority pins, production sources, historical
evidence and the previously accepted control obligations are untouched.

## 8. Remaining limitations

Every previously accepted limitation is preserved unchanged: 3,902 E1 GPU
commands are a different population from the 32 camera-admitted commands;
whole-request computational coverage, GPU device intervals, qualified GPU
clock error, per-dispatch MULTI chains, authenticated caller provenance,
`findings_total`/`findings_truncated` and full numerical/KV/recurrent-state
equivalence remain unavailable. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN. Trace export remains blocked by
`CLOCK_QUALIFICATION_REQUIRED`. The EDGE refusal under the pinned descriptor
remains the accepted supported-profile boundary. No performance, optimization
or production eligibility claim is derived from this offline campaign.

**No blockers. No architectural redesign, no duplicate qualification
infrastructure and no new exporter functionality were introduced.**

Awaiting independent review. No self-acceptance.
