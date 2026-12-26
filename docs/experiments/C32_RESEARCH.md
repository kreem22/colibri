# C32 research foundation: computational cooperation profitability

## Progression

Preserve the research sequence:

1. **C31 — Establish cooperation.** Closed as bounded cooperation established
   within the qualified execution envelope in
   [`C31_CLOSURE.md`](C31_CLOSURE.md). It is not production qualification.
2. **C32 — Establish profitability.** Determine whether the full cooperative
   path saves wall time against canonical execution on comparable workloads,
   after acquisition, scratch, helper, synchronization, accumulation, and
   continuation costs are accounted for.
3. **C33 — Establish intelligent coordination.** Only after C32 has reliable
   profitability evidence, study whether and how to coordinate multiple
   eligible computations or resources.

This document adds research questions, not execution policies. No source,
eligibility, scheduler, workforce, or production default change is authorized.

## What C31 establishes for C32

C31-05B independently reports 240 prefill grouped calls, 206 with a structural
candidate, 1,223 structural candidate instances, and 206 selected attempts,
completions, and acquisitions with no refusals or post-dispatch failures.
These establish call participation and actual completion in one bounded
profile. The cooperative work covers 412 groups among 35,747 nonempty groups.
Selected-pair row counts can be recovered, but a total routed-row denominator
and a computational-cost denominator cannot. Therefore neither the 86%
candidate-call coverage nor the 1.15% group-count coverage is a work or cost
coverage estimate.

The aggregate native MoE prefill totals are close across the one A/B pair,
while prefill and client totals are higher in B. These are descriptive
observations only: request order was A then B; there is one arm per condition;
the host had concurrent applications; and the run does not expose pair-level
work or timing. It neither proves a benefit nor establishes a regression.
Count proportions and the preparation timer cannot repair that counterfactual
gap.

## C32 questions

- What is the paired wall-time difference for an equivalent canonical pair
  versus the actual cooperative pair, with the same experts, routed rows,
  input, and cache state?
- How much of that difference is selection/admission/acquisition, allocation,
  thread creation, useful caller/helper computation, waiting/join, ordered
  accumulation, and ownership release?
- Does any local pair saving survive canonical continuation and move native
  MoE prefill and request prefill wall time?
- Are results stable across repeated, counterbalanced request blocks and host
  state, without changing output correctness or lifecycle behavior?
- What is the smallest repeatable effect that justifies the added execution
  complexity?

## Evidence standard

Use the single pre-registered experiment in
[`C32_EXPERIMENT_DESIGN.md`](C32_EXPERIMENT_DESIGN.md). Report measured
quantities separately from workload models and unresolved counterfactuals.
Never infer time or cost from a count of groups. Preserve C31's exact arithmetic
and lifecycle gates; measure full-call and end-to-end wall time in addition to
explaining subintervals. A confidence interval that overlaps the predeclared
worthwhile-effect boundary is inconclusive; it is not permission to rerun the
same live measurement without a new decision.

## Future architecture boundary

Dynamic workforce allocation, multiple cooperative pairs, persistent workers,
and CPU–Metal cooperation remain future research candidates. C31-05B's
descriptive totals neither adopt nor reject them. They belong after C32's
profitability result, within C33 coordination research and separately
authorized scopes. Do not mix these candidates into C32's first profitability
measurement.

## Decision

**C32 is a research stage, not an implementation milestone.** The next
experiment is only a proposal. It requires independent review and explicit
owner authorization before instrumentation, a model launch, or a Metal
dispatch. No experiment was launched for this assignment. R3 remains STOPPED.
