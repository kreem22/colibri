# C32-03A — Proposed Minimum C32-03B Measurement Campaign (prepared, not executed)

Assignment: C32-03A
Baseline: `e14a528d3136538e43b812ebb24c63da2fc8e470`
Branch: `exp/c31-01-cooperative-prefill`
Mode: proposed only; no model launch, no Metal dispatch, no C32-03B execution
Review-Status: PENDING

This document proposes the smallest useful future campaign. It has not
been executed and is not authorized.

## 1. Campaign question set

1. How much canonical prefill elapsed time belongs to
   candidate-associated expert groups?
2. Are the currently selected pairs relatively expensive or
   inexpensive?
3. Could cost-aware selection under the existing one-attempt-per-call
   constraint materially increase affected elapsed-time coverage?
4. Which additional observations are required to estimate dynamic
   eligibility?
5. What measurement overhead or observer interference would
   invalidate the result?

## 2. Canonical-only observation first

Canonical-only cost observation (per expert-group wall times and the
whole-prefill wall, from the existing C32 economic observer records)
answers question 1: it attributes elapsed time to candidate-associated
groups without any cooperative execution. It does not answer
questions 2-4, because unselected candidates are never executed and
their cost is unknown.

## 3. Minimum useful request population

* Requests: 12 (same population convention as the accepted C32-01B
  screening: 12 requests per arm).
* Arms: 2 (observer-enabled, observer-control).
* Total model requests: 24 (2 arms x 12 requests).

Exact proposed budgets:

* Model launches: 24 (2 arms x 12 requests), zero retries.
* Inference requests: 24.
* Observer-enabled condition: the C32-03A observation records must be
  produced (candidate-to-group association, per-group wall times,
  structural candidate enumeration from the source-path inventory).
* Control condition: same requests without the new observation
  records; existing C32 observer records remain available for
  comparison.
* Model-free qualification is already complete (33/33 tests); this
  campaign adds live observation only and requires separate
  authorization.

## 4. Required observations

* Per expert-group wall times for every nonempty expert of every
  grouped call (canonical execution boundaries).
* Whole-prefill wall per request.
* Structural candidate enumeration per grouped call (adjacent pairs
  passing the shape gate; first latched as selected).
* Selected-pair cost (sum of the selected pair's member group walls)
  and the selected-pair reduction versus the canonical execution.
* Candidate-associated group share of the whole-prefill elapsed time.
* Dynamic eligibility observations: cache residency/hit/miss/load
  facts per expert, refusal reason codes, and the one-attempt-per-call
  attempt status. These are required before any eligibility or
  profitability conclusion.

## 5. Stopping criteria

* The campaign stops when all 24 requests are complete or a request
  fails, with the failure recorded (preserve negative evidence).
* A request is usable only if its prefill record is complete
  (`complete: true`, `dropped_calls == 0`) and all observed group
  records reconcile with the structural inventory.
* Analysis is published only if the structural path inventory still
  validates at the campaign revision.

## 6. Expected discriminatory value

* Coverage: the share of whole-prefill elapsed time belonging to
  candidate-associated groups.
* Selected-pair relative cost: whether selected pairs are expensive
  or inexpensive relative to unselected candidate opportunities.
* Potential coverage increase under the one-attempt-per-call constraint:
  a bound from the per-call maximum candidate cost (overlap-safe).

## 7. Limitations and uncertainty

* Canonical-only observation does not establish dynamic eligibility
  or profitability of any cooperative attempt.
* Timing on one host does not establish cross-host invariance.
* Observer overhead and interference are unknown until a live
  observer-enabled versus control comparison is measured; any
  overhead difference invalidates the result.
* This campaign is proposed only; no execution without independent
  qualification and separate authorization.
