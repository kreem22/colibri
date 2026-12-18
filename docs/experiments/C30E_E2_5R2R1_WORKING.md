# C30E E2.5R2R1 — Deterministic Observation Integrity and Resource Eligibility Architecture Decision

**Status: IMPLEMENTED FOR INDEPENDENT E2.6 REVIEW — no self-acceptance.**

**Authorized baseline:** `fdbf5206c64b031f29de238f3e5fa1f84a9c6cad`.
Before modification, local HEAD and the `fork/feature-C30E-CCTV` tracking ref
were the authorized baseline; the actual remote branch was verified with
`git ls-remote`. Unrelated untracked artifacts were preserved.

This is qualification-tool and documentation work only. Production source,
schema, recorder, frozen validator, capture adapters, Metal backend, kernels,
Makefile, accepted exporter, descriptors, authority pins, and historical
evidence are protected and unchanged. No model launch, Metal dispatch,
production service execution, scheduling implementation, optimization, E3, E4,
E5, or C31 occurred.

## 1. F01 — independent expectation provenance

`c/tests/test_c30e_cctv_e25r2.c` no longer copies producer ID, producer
sequence, or task identity out of `sink.events` to build validator
expectations. Each controlled scenario has an independently declared emission
plan. The only runtime-assigned value is producer identity, obtained from the
recorder's legitimate allocation authority before observation. Producer
sequence follows the accepted recorder contract: each successful reservation
increments the producer's accepted sequence exactly once.

The fixture reconciles event family, identity, sequence, task/parent identity,
state, and EDGE direction/type/observed/source payload against that plan. A
copied producer-sequence corruption is fed back through the frozen validator
to prove that an incorrect observation cannot redefine the independent
expectation. Dependency facts are bound to the actual recorded EDGE payload
and actual validator outcome.

`c/tests/e25r2_dependency_fixture.py` separately declares the same controlled
truth as fixture inputs and compares it with recorded bytes; it does not use
recorded bytes to generate expectations. Report fields are measured outcomes
or explicit scope limitations.

## 2. F02 — genuine deterministic counterexamples

The existing missing-EDGE control is preserved. Additional actual fixture
scenarios establish and independently reconcile:

1. two tasks share a parent without a dependency EDGE;
2. temporally ordered tasks have no observed dependency;
3. two independent tasks both become READY before either is ASSIGNED;
4. one ready task becomes ASSIGNED and BEGIN while the other remains READY;
5. a task has CREATED but no READY observation;
6. a task has ASSIGNMENT but no READY observation.

Missing readiness remains unavailable; it is not inferred from assignment,
creation, eligibility, containment, or temporal order. Raw recorder
preservation is separated from validator classification and lifecycle
qualification: the recorder preserves ASSIGNMENT without READY because the
accepted recorder contract does not require it to reject that sequence. No
production READY/ASSIGNED observation or scheduler intelligence is claimed.

## 3. F03 — campaign and phase verdict authority

`c/tests/e25_integrated_qualification.py` now separates:

- campaign execution success;
- evidence integrity;
- mandatory requirement disposition;
- technical phase qualification;
- eligibility for independent review; and
- independent acceptance, which is always `NOT_ASSESSED_BY_CAMPAIGN`.

Technical phase qualification fails closed if any required control,
reconciliation, integrity verification, or mandatory obligation fails.
Focused negative controls cover failed qualification with zero blockers and
failed evidence integrity.

`SHA256SUMS` covers all compact evidence artifacts except the finalized
verdict and verification transcript. The excluded `phase-verdict.json` binds
the verified manifest digest and tested implementation revision, avoiding
circular hashing.

## 4. A04 — architectural investigation and recommendation

The source-grounded decision record is
`docs/experiments/C30E_RESOURCE_ELIGIBILITY_ARCHITECTURE_DECISION.md`.

Actual caller-side Metal eligibility/refusal is operation-bound
(`c/qwen36.c:3236-3285`, `3287-3328`). The backend distinguishes capability,
resolve, allocation/resource, encode, terminal/execution and publication
outcomes (`c/backend_metal.mm:2790-2919`). OpenMP calls dispatch directly
without a logical task decision object (for example
`c/qwen36.c:2577-2583`, `3194-3213`). GPU capture admission
(`c/c30e_cctv_capture.h:415-432`) is observation policy, not computational
resource eligibility.

**Recommendation: Option C.** No real task-level resource-eligibility
decision authority exists. A future computational orchestration gate must own
an explicit task-bound decision after independent readiness and before
assignment/dispatch. Option A is inapplicable because the decision does not
exist; Option B is inapplicable because there is no existing task-level owner
to extend. The record defines ownership, semantics, identity binding,
observation site, compatibility, validator/exporter, budget/accounting,
qualification, and fabrication-risk obligations for a separately authorized
future intervention.

**A04 remains BLOCKED.** It is not qualified, formally deferred, or changed in
mandatory status. Recommendation does not constitute architectural acceptance.

## 5. Regression and preservation

The accepted E2.4 authority (231 controls), E2.5R1 focused controls (4), both
25/25 subject reconciliations, eight output hashes, two export identities,
frozen-validator classifications, six non-overriding historical attestations,
48-row requirement matrix, 965-event plan, 16-command cap, two-forward limit,
single producer, and 64 MiB ceiling remain required unchanged.

The new compiled fixture is exercised in normal and fail-fast ASan/UBSan
configurations with actual compiler flags, commands, exit statuses, and
validator outcomes retained in compact evidence. The production 889-event
classification remains INDETERMINATE mask 9; the independent 17-event fixture
remains COMPLETE_FOR_PROFILE. Critical-path and recoverable-time eligibility
remain UNKNOWN. Trace export remains CLOCK_QUALIFICATION_REQUIRED.

## 6. Final bounded qualification record

**Tested implementation commit:** `3e1f9d36ba266380beabe1bdfee97483ebb32160`
(the final implementation commit; `fedeedaf` is its immediately preceding
implementation commit). The implementation was committed and pushed before
qualification and was exercised from an isolated clean checkout of that
commit. Local HEAD, tracking ref, and actual remote HEAD agreed at run time;
the authorized baseline remained an ancestor.

**Qualified compact evidence directory:**
`docs/experiments/evidence/C30E_E2_5R2R1/run-20260718T030000Z/`.

Final verification:

- accepted E2.4 authority: 231/231 PASS, zero failures/errors/skips;
- accepted E2.5R1 focused controls: 4/4 PASS;
- E2.5R2R1 focused controls: 12/12 PASS;
- eight focused fixture scenarios: all reconciled in normal and fail-fast
  ASan/UBSan builds; all compile and scenario exit statuses were zero;
- subjects 17 and 889: 25/25 each;
- all eight output hashes and both export identities matched;
- frozen-validator classification matched;
- protected paths unchanged and changed tracked paths within authorized scope;
- requirement matrix: 48 obligations retained — 32 accepted-qualified,
  5 new-integrated-qualified, 2 component-level deterministic, 5 explicit
  profile limitations, 3 deferred-runtime, and 1 BLOCKED mandatory obligation
  (A04);
- campaign execution verdict: success;
- evidence-integrity verdict: success;
- mandatory-requirement disposition: BLOCKED (A04);
- technical phase qualification: **NOT QUALIFIED** (fail closed);
- independent-review eligibility: yes;
- independent acceptance: **NOT ASSESSED / NEVER SELF-ASSERTED**.

The evidence manifest contains 12 checksum-covered compact artifacts. The
excluded final verdict binds the verified manifest SHA-256
`8084eae3bdfe5beed9d30b8261845a5ff877c978b8320a58edf8ea30eeb6c0c3` and the
tested implementation revision, avoiding circular hashing. The evidence-only
publication revision is recorded separately by the publication commit and is
not part of the tested implementation.

**STOP for independent E2.6 review. No self-acceptance.**
