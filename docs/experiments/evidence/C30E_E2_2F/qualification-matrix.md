# E2.2f independent standalone qualification matrix

Status at creation: planned, before execution. This matrix separates the
accepted E2.2e implementation and development fixture outcomes from the
independent E2.2f examination. Each expected disposition below is derived
from the accepted recorder lifecycle (`c/c30e_cctv_observer.[ch]`), the
versioned E2.2e contract (`docs/experiments/C30E_E2_2E_CONSERVATION_COMPLETENESS_VALIDATOR.md`),
and public validator interface v7/profile v6/provenance v6. No expected result
is obtained by copying an implementation branch or its fixture assertion.

## Evidence setup and boundaries

| ID | Independent evidence/action | Contract-derived expected result |
|---|---|---|
| BIND-1 | Verify the M4 checksum manifest; bind the accepted source commit, public header, executables and original run logs. | Existing artifacts retain their bytes. Missing bindings are supplemented in a distinct E2.2f amendment, never retroactively fabricated. |
| REC-1 | Run accepted recorder locally; register one producer; emit and collect a nonempty direct TASK event; retire producer; unbind collector; shut down; copy manifest/final stats. | Real collected identity and counters reconcile; offline validator may complete only if independently declared expectations and all mandatory scopes are qualified. |
| REC-2 | Remove the collected event from REC-1 input while retaining unchanged final stats and expectations. | Missing expected identity and collected-footage mismatch prevent completeness; balance alone cannot recover the removed evidence. |
| POS-1 | Independently constructed nonempty TASK trace with explicit one-event expectation and complete scope. | COMPLETE_FOR_PROFILE only with all six mandatory dimensions qualified, four equations balanced, positive terminal finding, and eligibility UNKNOWN. |
| POS-2 | Independently declared empty expectation and zero FINAL counters, complete cumulative scope. | Empty trace may be complete; empty records without independent empty-set declaration may not. |

## Six-dimensional adversarial cases

| ID | Transformation / independently asserted fact | Required disposition |
|---|---|---|
| ID-1 | Exact duplicate identity and byte-identical payload. | Duplicate is not a second unique observation; it cannot inflate coverage. |
| ID-2 | Same identity with conflicting payload, then a third identity-colliding record making the retained identity ambiguous. | Conflicts invalidate the original indexed identity for expectations and admitted reconciliation; no false complete result. |
| ID-3 | Equal raw count but replace one expected identity with another or omit independent expectations. | Counts cannot substitute for identity-set agreement; incomplete or indeterminate, never complete. |
| SQ-1 | Permute distinct sequences under both asserted producer ordering and no-order contract. | Declared-order violation is surfaced; without ordering authority, no unsupported order conclusion is made. |
| SQ-2 | Remove a sequence and vary wrap evidence, including saturated header epoch. | Gap is not assigned an exact cause/loss count; uncertain wrap cannot qualify sequence. |
| LS-1 | Exercise declared drops, abandoned reservations, explicit discard, registration admission failure, initialization allocation failure and control counters separately. | Event loss categories remain distinct; E4-only admission is not emission loss; out-of-band counters do not enter equations. |
| LS-2 | Balanced accounting with missing/contradictory footage or known declared loss. | No completeness; no counter balance can create observations. |
| REL-1 | Independently scoped root/child and observed dependency DAG; mutate dependency to self-link/cycle and remove an endpoint. | Valid graph may qualify; cycle, absent authoritative endpoint or ambiguity prevents relationship qualification. |
| REL-2 | Replace direct relation evidence with inferred evidence or omit independent relationship coverage. | Inference is not direct authority; unqualified relationship dimension blocks completeness. |
| CLK-1 | Direct comparable host timing with valid intervals, then reverse interval or declare incompatible clock scope. | Valid scoped evidence may qualify; reversed/incomparable timing cannot be promoted. |
| CLK-2 | Genuine applicable GPU fields with absent availability under OPTIONAL and REQUIRED policies, and inferred timing. | Optional absence is not observed timing; REQUIRED absence and inferred timing cannot establish required authoritative coverage. |

## Conservation, completeness and fail-closed boundaries

| ID | Adversarial case | Required disposition |
|---|---|---|
| ACC-1 | Independently mutate each E1–E4 LHS/RHS term at zero, one, `UINT64_MAX`, and checked-add overflow boundaries; include simultaneous discrepancies. | Each equation is independently classified; overflow is not equality; no wraparound arithmetic yields a false balance. |
| ACC-2 | Balance E1–E4 while provenance is missing, unbound, incoherent, LIVE, wrap-unknown, or FINAL with pending/outstanding work. | No authoritative conservation success and no definitive corruption solely from unqualified discrepancies; no completeness. |
| ACC-3 | Full-width E5 consistency with qualified scope, mismatch, absent scope and arithmetic overflow; set unrelated control counters. | E5 is checked only under its policy and authority; control counters remain excluded. |
| REC-3 | Cumulative collected events exceed the manifest's aggregate simultaneous recorder capacity but remain within validator bounds; separately declare subset/unknown footage. | Ring/storage capacity does not cap cumulative evidence; only complete-cumulative scope licenses decisive collected-count reconciliation. |
| SNAP-1 | FINAL zero-work and settled QUIESCENT cutoffs; separately add pending or outstanding work; use LIVE discrepancy. | Only coherent, settled FINAL supports finality; unresolved QUIESCENT work blocks overall completeness; LIVE discrepancy is unqualified rather than definitive corruption. |
| GATE-1 | Disable accounting or clear profile required-dimension bits while leaving mandatory contract obligations unmet. | Disabled policy cannot bypass mandatory completeness safeguards. |
| GATE-2 | Break one dimension at a time and combine individually plausible dimensions into a false-completeness trace. | The corresponding public unqualified/interrupted masks agree with aggregate validity and classification; no positive finding or flag on non-complete verdict. |
| API-1 | Malformed version/size/pointer combinations. | API failure initializes a non-complete report; failure cannot establish completeness. |
| BOUND-1 | Diagnostic capacities immediately below/at/above terminal finding; bounded probe exhaustion; independently injected allocation failures. | Truncation/resource interruption is fail-closed; no complete state on interrupted or truncated output. |

## Metamorphic invariants

The harness records deterministic case identifiers and input mutations. For
every returned report, independently check:

1. `COMPLETE_FOR_PROFILE` iff `completeness_established` is true and the
   terminal `EVIDENCE_COMPLETE` finding is present exactly once.
2. Complete verdicts have API status OK, no truncation/interruption,
   `implemented_dimensions_valid`, all six dimensions evaluated, and no
   mandatory unqualified dimension.
3. No incomplete, interrupted, unqualified, contradictory, or truncated
   result is complete.
4. Balanced conservation alone is never sufficient for complete trace
   coverage; API failure never establishes completeness.
5. `analysis_eligibility` is UNKNOWN on every report.

Normal and fail-fast sanitizer execution is bounded and source-bound. Any
unexpected actual result is retained as a minimized E2.2f finding, and that
affected qualification path stops. No production source modification,
observer integration, model launch, service operation, or live inspection is
within this assignment.
