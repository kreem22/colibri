# C30E E2.5R2 — Deterministic Task Dependency, Readiness and Resource Eligibility Qualification

**Status: IMPLEMENTED FOR INDEPENDENT E2.6 REVIEW — no self-acceptance.**

**Authorized baseline:** `049fbde2758d461121de14ecc01742870be83c92`.
Before modification, local HEAD, tracking ref `fork/feature-C30E-CCTV`, and
actual remote `fork` HEAD were all the authorized baseline on branch
`feature-C30E-CCTV`. Unrelated untracked working-tree artifacts were preserved.

This is qualification-only work. No production source, observer schema,
recorder, frozen validator, exporter, descriptor, authority pin, Metal backend,
kernel, Makefile or historical evidence is modified. No model launch, Metal
dispatch, clock calibration, scheduling implementation, optimization, E3, E4,
E5 or C31 occurred.

## 1. Source-grounded capability inventory

| Capability | A: schema | B: recorder | C: interpretation | D: production emission | E: limitation |
|---|---|---|---|---|---|
| TASK_CREATED/READY/ASSIGNED/BEGIN/COMPLETED | Yes: `c/c30e_cctv_observer.h:113-119` | Yes: generic recorder reserve/commit accepts TASK states (`observer.c:564-635`) | Yes: validator tracks observed lifecycle (`validator.c:1703-1712`, `2865-2872`) | **No accepted production site emits READY or ASSIGNED**; production camera sites emit BEGIN/COMPLETED and request lifecycle only | Schema/state preservation is not readiness detection |
| Dependency EDGE | Yes: predecessor, successor, edge type, observed, source rule (`observer.h:121-124,193-198`) | Yes at component level: recorder accepts EDGE family | Yes: validator separates dependency from containment and matches independent expectations (`validator.c:2798-2828`, `3336+`) | No accepted production EDGE emitter | Accepted descriptor `source_rule` allowlist is empty (`descriptor json:39-45`), so EDGE remains refused end-to-end |
| Observed vs inferred relationship | Yes: observation grade and edge observed flag | Yes | Yes: observed/inferred/unavailable evidence classes (`validator.h:294-298`) | Direct TASK records only | Inferred edges do not become authoritative causal edges |
| Source-rule authority | Schema field exists | Preserved verbatim | Validator compares EDGE payload (`validator.c:810-816`) | No accepted production source rule | Accepted export policy admits none |
| Task identity and parent containment | Yes | Yes | Yes; containment and dependency are separate graphs (`validator.h:59-65`) | Production containment exists | Shared parent is not dependency |
| Resource eligibility/refusal | GPU refusal enum and generic resource family exist | Generic events can be recorded | GPU/resource facts can be interpreted | GPU refusal paths exist | No accepted task-level resource-eligibility decision links an independently READY task to refusal |
| Block reasons | TASK/CPU `block_reason` fields exist | Yes | Preserved, not promoted to causal inference | Some refusal paths exist | No accepted component establishes ready+resource-ineligible as one fact |

The accepted descriptor boundary is unchanged. No synthetic bytes are forced
through exporter admission.

## 2. A02 — known computational dependency chain

**Disposition: QUALIFIED_BY_COMPONENT_LEVEL_DETERMINISTIC_FIXTURE.**

`c/tests/test_c30e_cctv_e25r2.c` performs a controlled producer computation of
41 and a consumer computation that genuinely uses that result to compute 42.
It records producer task 10 and consumer task 20 through the actual accepted
recorder, plus one observed DATA EDGE 10→20 with source rule
`fixture_data_dependency`. The accepted frozen validator independently checks
the recorded graph against independently declared expectations and qualifies
its RELATIONSHIP dimension.

The fixture also removes only the EDGE while retaining task order and declared
expectations. The accepted validator leaves RELATIONSHIP unqualified, proving
that temporal order does not synthesize a dependency. Parent containment is
represented separately by the accepted validator and is never promoted to a
dependency edge.

This is component-level recorder/validator qualification, not retained
production footage and not end-to-end export evidence.

## 3. A03 — independently ready pair

**Disposition: QUALIFIED_BY_COMPONENT_LEVEL_DETERMINISTIC_FIXTURE.**

The same fixture records independent tasks 30 and 40. Both receive CREATED and
READY. Task 30 alone receives ASSIGNED and BEGIN; task 40 remains READY.
Focused controls reconcile the exact state sequences and reject the inference
of readiness from creation, eligibility, parent containment, absent dependency
or assignment.

This qualifies explicit READY/ASSIGNED/BEGIN preservation at component tier.
It does not claim production readiness detection or scheduling intelligence.

## 4. A04 — independently ready but resource-ineligible work

**Disposition: BLOCKED_UNSUPPORTED_MANDATORY_OBLIGATION.**

Task 50 is independently READY in the fixture, but the accepted schema has no
task-level resource-eligibility decision and no accepted production observation
site combines independent readiness with a resource refusal for the same task.
The M2-F01 resource/execution-profile refusal remains unrelated to task
readiness. A refusal alone cannot establish independent readiness.

No resource availability, contention, assignment, execution or scheduling
conclusion is fabricated. The smallest proposed separately authorized
intervention is a narrowly scoped task/resource decision observation contract
and production emitter, followed by a component fixture that binds READY to the
same task's resource refusal. That intervention is not authorized here.

## 5. Campaign versus phase verdict

`phase-verdict.json` now separates:

- campaign execution success;
- evidence integrity;
- the 48-row requirement-matrix disposition;
- remaining mandatory blockers;
- overall E2 qualification; and
- eligibility for independent E2.6 review.

A successful campaign does not mean E2 is qualified. A04 remains BLOCKED, so
`e2_qualified=false` while independent review remains eligible.

## 6. Regression and preservation

Previously accepted controls remain separate from newly added controls:

- accepted E2.4 authority: 231 controls;
- accepted E2.5R1 focused controls: 4;
- newly added E2.5R2 focused controls: 6.

The compiled E2.5R2 fixture passes normal and fail-fast ASan/UBSan builds. Both
subjects remain 25/25 independently reconciled; all eight output hashes, both
export identities, frozen-validator classifications and six non-overriding
historical attestations remain covered by the accepted campaign regression.

## 7. Final bounded qualification record

**Tested implementation commit:** `d2802cbb` (committed and pushed before the
isolated run; local HEAD, tracking ref and actual remote HEAD agreed).
**Compact evidence directory:**
`docs/experiments/evidence/C30E_E2_5R2/run-20260718T010000Z/`.

Final verification:

- accepted E2.4 authority: 231/231 PASS;
- accepted E2.5R1 focused controls: 4/4 PASS;
- newly added E2.5R2 focused controls: 6/6 PASS;
- normal and fail-fast ASan/UBSan compiled fixture: PASS;
- subject 17 and subject 889: 25/25 each;
- all eight hashes and both export identities: matched;
- frozen-validator classification: matched;
- protected paths: unchanged;
- evidence manifest: all entries verified;
- requirement matrix: 48 obligations retained; 32 accepted-qualified,
  5 new-integrated-qualified, 2 component-level deterministic, 5 explicit
  profile limitations, 3 deferred-runtime, and 1 BLOCKED mandatory obligation
  (A04);
- campaign execution verdict: success;
- overall E2 qualification verdict: **NOT QUALIFIED** because A04 remains
  mandatory and BLOCKED;
- independent E2.6 review eligibility: yes.

The evidence-only publication commit follows the tested implementation and is
not part of it.

## 8. Stop condition

Overall E2 remains pending because A04 is mandatory and BLOCKED. Stop for
independent E2.6 review. No self-acceptance and no E3 work.
