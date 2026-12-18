# C30E E2.5R1 — Qualification Authority and Evidence Binding Closure

**Status: IMPLEMENTED FOR INDEPENDENT E2.6 REVIEW — no self-acceptance.**

**Authorized baseline:** `b9539dc9d32086046fa47c68aaf5d4fdf43686c3`.
Before modification, local HEAD, tracking ref `fork/feature-C30E-CCTV`, and
actual remote `fork` HEAD were all the authorized baseline on branch
`feature-C30E-CCTV`.

This is additive qualification-tool correction only. The accepted E2.1–E2.4
implementation, E2.4DR1R1 qualification authority, frozen validator, recorder,
production observers, descriptors, pins and historical evidence are protected.
No model launch, Metal dispatch, clock calibration, optimization, E3 runtime
qualification or C31 work is authorized.

## 1. F01 — reuse of accepted campaign authority

The E2.5 baseline `run_controls()` parsed unittest prose. With all 231 controls
skipped it returned `ok=True` while also reporting `skipped=0`; this finding
was reproduced against the committed baseline before correction.

E2.5R1 reuses the accepted E2.4DR1R1 interfaces unchanged:

- `e24d_campaign.run_controls()` for exact per-control outcomes;
- `e24d_campaign.required_control_inventory()` for the complete declared
  231-control inventory; and
- `e24d_campaign.required_controls_outcome()` for the fail-closed completeness
  verdict.

E2.5R1 does not introduce another test-output parser. Missing, skipped, failed,
errored and ambiguous controls do not qualify. Four focused integration
controls in `c/tests/test_c30e_cctv_export_e25r1.py` cover complete inventory,
all-skipped, missing/failed/errored/ambiguous outcomes, and existing evidence
destination rejection.

## 2. F02 — immutable evidence and commit binding

The baseline created the evidence directory with `exist_ok=True` and wrote
`baseline.json` before verifying the authorized baseline. Consequently an
existing disposable evidence directory containing an invalid baseline was
overwritten despite campaign failure.

The correction:

- refuses any existing evidence-run destination before touching it;
- verifies the authorized baseline and committed/remote implementation before
  creating or writing evidence;
- binds the run to local HEAD == tracking ref == actual remote HEAD with a
  clean tracked worktree and the authorized baseline as ancestor;
- publishes only to a new evidence-run destination; and
- preserves the accepted checksum-finalization correction.

The focused control exercises actual rejection of an existing directory and
verifies every file remains byte-identical. Historical evidence is not modified.

## 3. F03 — requirement evidence authority

The 48-obligation matrix is corrected to expose unsupported mandatory facts.
The matrix now includes `BLOCKED_UNSUPPORTED_MANDATORY_OBLIGATION`.

### A02 — known dependency chain

**BLOCKED.** No accepted deterministic fixture establishes a known dependency
chain. Accepted controls
`RelationshipSemanticsControls.test_01_zero_and_nonzero_parent_identities_remain_distinct`,
`test_02_self_referencing_parent_is_not_repaired`,
`test_03_cycle_produces_no_closure_or_transitive_derivation`,
`test_04_missing_endpoint_is_not_invented`, and
`test_06_observed_and_unobserved_edge_records_are_preserved`
(`c/tests/test_c30e_cctv_export_e24dr1.py:725-894`) establish containment and
typed-edge semantics, not a dependency chain. Retained evidence records zero
observed dependency edges
(`docs/experiments/evidence/C30E_E2_4C/run-20261218T050421Z/subject-{17,889}/review.md`).
Parent containment is not promoted to dependency.

### A03 — independent ready pair

**BLOCKED.** M2-F01 `case_eligibility_supported`, `case_eligibility_mtp`, and
`case_eligibility_profile_matrix` (`c/tests/test_qwen36_cctv_metal.c:1527-1600`)
qualify execution-profile eligibility. They do not establish READY versus
ASSIGNED, and no accepted deterministic control establishes the required
independent-ready distinction.

### A04 — resource-ineligible independent work

**BLOCKED.** The M2-F01 eligibility and early-refusal controls establish
resource/execution-profile refusal, not independent task readiness. Resource
refusal is therefore not reused as proof of the combined obligation.

### C01 — outside admission versus missing/lost admitted evidence

Bounded admission remains qualified by the accepted in-flight, cap-16 and
965-record controls. The separate coverage fact is bound to
`ConservationFactsControls.test_03_nonzero_stats_do_not_produce_a_conservation_verdict`
(`c/tests/test_c30e_cctv_export_e24dr1.py:933-955`) and the real model fields
at `c/tests/c30e_cctv_export/model.py:239-245`: operations outside admission are
`UNOBSERVED`; missing/lost admitted evidence is
`NOT_ESTABLISHED_BY_EXPORTER`. A capture cap or resource counter does not by
itself establish admitted evidence loss.

No READY/ASSIGNED event, dependency edge, resource availability, evidence loss
or scheduling conclusion is fabricated. No protected production observer is
changed. The three unsupported mandatory obligations remain BLOCKED pending
independent E2.6 review; they are not qualified by unrelated offline controls.

## 4. Qualification and publication

The campaign must preserve and rerun all 231 accepted controls through the
accepted authority, run the focused E2.5R1 controls, and reproduce both
independent 25/25 reconciliations, all eight output hashes and both export
identities. The accepted EDGE refusal, `CLOCK_QUALIFICATION_REQUIRED` and
UNKNOWN eligibility limitations remain unchanged.

The tested implementation is committed and pushed before qualification. The
campaign is run from an isolated committed checkout. A later evidence-only
publication commit, if any, is identified separately and is not part of the
tested implementation. Compact evidence only is retained.

## 5. Final bounded qualification record

**Tested implementation commit:** `e47a82c5` (committed and pushed before the
isolated run; local HEAD, tracking ref and actual remote HEAD agreed).
**Qualified compact evidence directory:**
`docs/experiments/evidence/C30E_E2_5R1/run-20260718T000000Z/`.

Final verification:

- accepted authority: 231/231 controls PASS, required inventory complete,
  failures/errors/skipped all zero;
- focused E2.5R1 controls: 4/4 PASS;
- independent reconciliation: 25/25 for subject 17 and 25/25 for subject 889;
- all eight output hashes and both export identities matched;
- frozen-validator classification matched;
- protected paths were unchanged and authorized scope was respected;
- `SHA256SUMS` verified every compact evidence artifact with zero mismatches;
- requirement matrix: 32 accepted-qualified, 5 new-integrated-qualified,
  5 explicit-profile-limited, 3 deferred-runtime, and 3 BLOCKED mandatory
  obligations (A02/A03/A04).

The evidence-only publication commit follows the tested implementation and is
not part of it. No circular self-hashing of the publication commit is
attempted.

**STOP for independent E2.6 review. No self-acceptance.**
