# C32-03A — Proposed Minimum C32-03B Measurement Campaign (prepared, not executed)

Assignment: C32-03A (revised by C32-03A-R1)
Baseline: `7815dbabac38378e6d79dada428891affa44c6a1`
Mode: proposed only; no model launch, no Metal dispatch, no C32-03B execution
Review-Status: PENDING

This is a proposal. It is not executed and not authorized.

## 1. What canonical-only per-group timing can and cannot show

Can support:

* Selected versus unselected structural candidate cost comparison
  (every nonempty group executes canonically and is timed).
* Conditional cost-weighted opportunity bounds under the existing
  one-attempt-per-call policy, conditional on admission being granted.

Cannot establish:

* Dynamic admission (free slots, in-flight loads, busy slots, victim
  feasibility) for unattempted candidates.
* Actual cooperative profitability for any unattempted candidate;
  cooperative cost is never measured when the canonical path runs.

Any statement about those requires a separate, separately authorized
cooperative measurement and is out of scope here.

## 2. Requests versus model launches

A request is one prefill observed by the native record stream. A model
launch is one process start with a model load. These are not equated.
One launch can serve multiple sequential requests if the engine
architecture supports it (the observer resets per request via
`c32_econ_request_begin`); this must be confirmed by the C32-03A-Q
reviewer before launch. Absent that confirmation, assume one launch per
request.

## 3. Minimum useful campaign

* Arm: single observer-enabled canonical arm
  (`COLI_C32_ECON_OBS=1`, cooperation as in the accepted default). The
  native model-free harness already shows disabled-path output equality;
  an observer-disabled control is only needed to bound observer
  overhead and is optional for the cost-share questions.
* Requests: 12 distinct prompts (accepted C32-01B screening population
  size), zero retries.
* Launches: 12 if one request per launch; fewer only with the
  architectural confirmation in section 2. Optional overhead control:
  +12 observer-disabled requests/launches, only if overhead is itself
  a decision criterion.
* Budget cap: at most 12 launches (24 only if the optional control is
  authorized). Metal dispatches: only those of the normal inference
  path, none beyond it.

## 4. Required records and stopping criteria

* Native `colibri-c32-03a-native-v1` stream per request, consumed by
  `native_records.py` with strict reconciliation.
* A request is usable only if the observation is `complete`
  (no overflow, no missing intervals); otherwise it is diagnostic and
  excluded from economic results, and reported as such.
* Stop on first failed request, preserving negative evidence.
* Publish only if the structural path inventory still validates.

## 5. Decision value

* Share of prefill elapsed time in candidate-associated groups.
* Selected versus unselected candidate cost distribution.
* Conditional opportunity upper bound if cost-aware selection were
  admitted under the one-attempt policy.

## 6. Limitations

* Single host; observer overhead unmeasured unless the optional
  control is run; results are conditional on admission.
* No go/no-go on cooperation profitability can come from this campaign.
