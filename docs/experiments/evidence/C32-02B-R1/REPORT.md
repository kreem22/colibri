# C32-02B-R1 — Architectural Disposition and Economic Bound Correction

Assignment: C32-02B-R1  
Baseline: `166523e7dd0b88b21605505fd3327b79f0ae796a`  
Branch: `exp/c31-01-cooperative-prefill`  
Mode: strictly offline; zero inference launches, zero Metal dispatches  
Review-Status: PENDING

This correction preserves the original C32-02B report and historical evidence.
It supersedes the earlier interpretation of the hypothetical coverage
calculation, break-even conditions, overhead aggregate, and broad NO-GO
disposition. The seven accepted C32-02A-R5 headline economics remain unchanged.

## F01 — Hypothetical coverage remains hypothetical

The uniform-per-group elapsed-time construct gives 3.562018% hypothetical
affected coverage. Applying the measured selected-pair reduction rate of
21.894835% with zero *additional* overhead yields 0.779898% conditional net
benefit. The arithmetic is correct, but neither the coverage input nor the
result is a bound: the native evidence lacks time-weighted coverage for
unselected candidates. The below-hurdle result therefore cannot establish an
unconditional NO-GO for broader cooperation.

The same evidence-class restriction applies in both directions. Conditional
scenarios above the hurdle do not establish GO; scenarios below it do not
establish NO-GO.

## F02 — Break-even values and counterexamples

Under the explicitly conditional model

    net = affected elapsed-time share × achievable reduction
           − additional normalized overhead

and zero additional overhead:

| Sensitivity scenario | Conditional net benefit | Interpretation |
|---|---:|---|
| 5% coverage × 21.894835% measured reduction | 1.094742% | Counterexample sensitivity; not a runtime prediction |
| 3.562018% uniform-construct coverage × 30% reduction | 1.068605% | Counterexample sensitivity; not a runtime prediction |

At the measured pair reduction rate, the break-even affected coverage for the
1% hurdle is 4.567287%, or 1.282219 times the hypothetical uniform construct.
These calculations do not imply that either coverage or reduction is attainable
for an unmeasured policy. Results and input classes are machine-readable in
`results.json`.

## F03 — Separate decision scopes

1. **Observed selected-pair workload, non-pair costs unchanged: NO-GO** against
   the 1% direct-savings hurdle. Measured direct savings are 0.113138% of
   prefill. Even making the observed selected-pair work free caps direct savings
   at 0.516735%. This ceiling applies only to the observed selected-pair
   workload and does not generalize to another selector or broader policy.
2. **Historical bounded runtime profitability screen: `screening_inconclusive`**,
   as recorded in the C32-01B completion report. This is a separate historical
   screening result, not a C32-02B economic conclusion.
3. **Broader within-call cooperation: INDETERMINATE.** Time-weighted candidate
   coverage and unselected workload distribution are unknown. Neither
   hypothetical favorable nor unfavorable scenarios determine this disposition.
4. **Further implementation and inference experimentation: NOT AUTHORIZED.**

The structural 5.558841% distinct expert-group coverage ceiling is a count
bound only. It is not an elapsed-time or computational-cost bound.

## Measured spans and incremental-overhead assumptions

The 2.029218% pair-wall aggregate is a measured component-span aggregate over
completed pairs, not a comprehensive or pure-overhead total. It includes
admission, worker configuration/restore, helper creation, scratch
allocation/release, and ownership release. It excludes selection (0.106071%)
and completion join (12.691795%). Completion join absorbs body imbalance and
is not treated as pure overhead. Caller and helper body spans overlap and are
not summed.

The measured selected-pair reduction is end-to-end and already includes the
observed implementation costs. No measured span aggregate is subtracted from
that reduction a second time. Any additional whole-prefill overhead used in
future-work scenarios is separately labeled hypothetical and is not an
established bound.

## Proposed measurement and authorization boundary

The candidate-width and per-group-wall measurement proposal requires observer
instrumentation during model requests. It is a **future live inference
experiment**, not offline analysis. Its proposed budget is 24 model requests
(2 arms × 12 requests), subject to separate authorization, observer-change
review, and the C32-01B completeness contract. It was not executed and is not
authorized by R1.

## Qualification

- C32-02B qualification: **50/50 passed** (schema `colibri-c32-02b-analysis-v2`;
  all 41 prior test cases retained;
  the two earlier disposition assertions now verify the corrected conditional
  semantics, and nine sensitivity/disposition/preservation controls were
  added).
- Accepted C32-02A suite: **54/54 passed**, run through unittest discovery
  without modifying its source, historical qualification artifacts, or
  published results.
- All seven accepted headline economics were reproduced exactly:
  grouped-call coverage 0.85; expert-group coverage 0.010053222945002957;
  paired-row coverage 0.006395468236582694; selected-pair reduction
  0.21894835453363581; selected-call reduction 0.04334260354562347; direct
  pair savings share 0.001131381902486679; zero-cost pair ceiling
  0.005167345993060985.
- Deterministic regeneration and the frozen seven-input native authority are
  recorded in `qualification_log.txt` and `results.json`.

No engine, selector, observer, workforce, scheduler, kernel, native evidence,
accepted C32-02A source, or protected-main changes are part of this correction.
