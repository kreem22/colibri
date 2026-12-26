# C32-00 proposed profitability experiment

## One recommended next experiment

**C32-01: instrumented, paired canonical-versus-cooperative prefill crossover.**
Use the same pinned CPU executable, model, deterministic request set, and
selected expert-pair workloads in a supervised, counterbalanced comparison.
Measure both the complete selected MoE-call wall and whole-prefill wall. Do
not implement this experiment in C32-00; it requires independent review and
new explicit owner authorization.

This is not a repeat of C31-05B. It adds the missing bounded event trace,
matched serial counterfactual, repeated blocks, and counterbalanced order.
The existing one-pair A/B result remains descriptive and is not rerun merely
because it is inconclusive.

## Bounded observation mechanism required

The current aggregate diagnostic cannot establish pair cost. C32-01 requires
one compile/runtime-gated, bounded observer, enabled only for the predeclared
sampled pairs. It must use fixed-size in-memory records, avoid allocation,
formatting, locks, and I/O in inner loops, and flush only at request end.
Record a request/block key, layer, selected expert identifiers, both routed
row counts, structural candidate count and position, cache hit/miss/residency
state, worker request, and monotonic timestamps for:

- selection start/end;
- admission/reservation and expert acquisition/load/publication;
- scratch allocation;
- worker configuration and helper creation;
- caller-body start/end and helper-body start/end;
- join return;
- ordered accumulation;
- scratch free and ownership release;
- full MoE grouped-call and whole-prefill boundaries.

The canonical control must trace the same selected experts and routed rows
through canonical execution. Pair and call records must retain explicit
parent/child IDs so overlaps are visible. The observer must record the
cooperative pair's full wall span directly; helper and caller body spans
overlap and must not be added. If costs are derived by subtraction, their
boundaries must be disjoint and reconcile to the encompassing call interval.
Do not capture prompts, generated text, tensor contents, or model weights.

Instrument only the required bounded sample. Measure timer-call/observer
overhead with a calibration control and an observer-on canonical control;
report that cost separately. Compare against observer-off whole-prefill
measurements to confirm the observer has not moved the result. If the
instrumentation effect is comparable to the proposed minimum benefit, the
measurement is invalid and stops; do not subtract a guessed correction.

## Comparable work and cache controls

- Pin source revision, executable hash, model hash, CPU-only backend,
  quantization, six-thread request ceiling, and deterministic sampling.
- Reuse the C31-05B five-request identities, with identical prompt hashes and
  fresh prompt state for each request. Preserve prefill tokens, context, and
  model settings; cap generation at one token to keep the launch budget
  bounded, and verify that prefill timing is unchanged and the next-token
  output remains correct. Require `reused_prompt_tokens=0` for every sample.
- Match canonical and cooperative observations by request/block, layer,
  selected expert IDs, row counts, and dimensions. Report unmatched pairs;
  do not replace them with group-count averages.
- Predeclare the cache regime. The primary comparison must hold expert-slot
  residency state constant between matched observations. Record host page-cache
  state and classify unavoidable differences rather than claiming a cold-cache
  match. Report acquisition/load/setup separately from compute-only intervals;
  do not conflate an easier warm-cache result with the C31-05B all-miss path.
- Keep the repeated prompt inputs from turning into cache-reuse samples:
  reset/disable prompt-prefix reuse between requests and verify the zero-reuse
  invariant. Preserve the same ordered workload and expert-cache starting
  procedure for matched blocks in each arm; record per-pair slot state and
  stratify any unavoidable residency mismatch.
- Preserve C31 refusal and output behavior. A post-dispatch failure, missing
  observer record, mismatched workload identity, or failed restoration
  invalidates the run.

## Order, variability, and repetitions

Run **20 matched blocks per request identity** (100 matched request blocks over
the five fixed identities), with the canonical/cooperative order randomized
and counterbalanced in advance. Use four supervised server launches, two per
condition, sequenced as a randomized ABBA/BAAB crossover; distribute each
condition's blocks across both launches. Pair blocks across launches 1–2 and
3–4, so one matched half is A/B and the other B/A; randomize prompt order
within each launch from a committed seed. This yields 50 requests per launch
and 100 matched request blocks total, with 100 observations per condition. Do
not run competing experiments on the host. Capture host pressure, CPU/thermal
state, memory, process load, and launch identity. Exclusion rules must be
declared before seeing timings.

The inferential unit is the matched request block, not each expert group or
each timestamp. Compute paired effects and a 95% bootstrap confidence
interval by resampling matched blocks within request identity and opposite-order
launch-pair strata. Report the two launch-pair contrasts and launch-level
sensitivity separately; four launches do not support generalization to other
hosts or sessions. Report all five request identities and cache strata; do not
treat hundreds of within-request groups as independent replications. The
20-block sample count is fixed before the confirmatory run; there is no
optional extension or retry because the result is inconclusive.

## Correctness, cost, and decision criteria

Run correctness checks separately from timed intervals: compare per-expert
outputs and accumulated MoE outputs against canonical execution bit-for-bit;
compare final outputs, prompt identities, token counts, and finish conditions;
check cache ownership, release balance, process lifecycle, and state
restoration. Any mismatch or lifecycle failure is a correctness stop, not a
performance tradeoff.

Pre-register:

- **Primary local metric:** paired full selected MoE grouped-call wall,
  including selection, acquisition, scratch, helper creation, overlapping
  computation, join, accumulation, release, and canonical continuation.
- **End-to-end gate:** paired whole native prefill wall. Client request wall,
  TTFT, and decode are reported separately as secondary results; do not infer
  prefill savings from request totals.
- **Minimum worthwhile effect:** at least a 5% reduction in the primary
  selected-call wall and at least a 1% reduction in whole-prefill wall, with
  each corresponding 95% interval's beneficial lower bound exceeding that
  metric's threshold. The 1% prefill hurdle is about 0.46 seconds across the
  five observed prefill totals, preventing a small local saving from being
  labeled economically useful when the affected work is a small fraction of
  prefill. These are proposed engineering decision thresholds, not effects
  inferred from C31-05B.
- **Decision:** qualify the bounded C32 result only if correctness and resource
  gates pass, both minimum effects are met, and no material request-phase
  regression appears. If the confidence interval excludes benefit or the
  measured effect is below the minimum, reject profitability for this envelope.
  If the fixed sample leaves the interval overlapping the threshold, report
  inconclusive and stop; do not repeat solely to obtain a preferred outcome.

Kernel/grouped-call profitability and end-to-end profitability are distinct.
A local win without whole-prefill movement is not an end-to-end success. The
timed pair decomposition explains the call; it does not replace either wall
metric.

## Budget and authorization boundary

Proposed ceiling: **four model-server launches total**, **one supervised
60-minute window**, one pinned host, no retry, no Metal dispatch, and no
parallel campaign. Stop when the fixed workload finishes or the window ends.
The budget is a proposal for a future authorization, not authorization to
launch. Any invalid run, host instability, or incomplete restoration stops the
campaign and requires a separate owner decision before further work.

Required before C32-01: independent review of C32-00; explicit owner approval
for the bounded observer/test-only measurement hook, exact executable and
workload, four-launch ceiling, host window, data handling, and restore plan.
This assignment used **zero** model launches and **zero** Metal dispatches.
No source or instrumentation change is included here.
