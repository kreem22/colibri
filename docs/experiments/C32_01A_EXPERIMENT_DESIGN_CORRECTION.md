# C32-01A correction to the C32 profitability design

## Authority and preserved history

This supplement corrects and bounds the proposal in
[`C32_EXPERIMENT_DESIGN.md`](C32_EXPERIMENT_DESIGN.md). The accepted C32-00
design remains preserved as historical research. This supplement is the
current proposed design for independent review; it does not authorize
execution.

The incorrect “107–230 rows” statement is corrected separately in
[`C32_01A_ECONOMIC_CORRECTION.md`](C32_01A_ECONOMIC_CORRECTION.md), without
rewriting the C32-00 reconciliation.

## One four-launch screening matrix

Each condition is a fresh server launch. There is no runtime switch, cache
reset, or policy change inside a measured launch.

| Order | Launch | Cooperation | C32 observer | Contrast purpose |
|---:|---|---|---|---|
| 1 | A0 | canonical | off | Baseline for observer-off A/B and canonical observer calibration |
| 2 | B0 | existing adjacent C31 policy | off | Observer-off cooperation contrast |
| 3 | B1 | existing adjacent C31 policy | on | Observer-on cooperation and matched pair/call measurements |
| 4 | A1 | canonical | on | Canonical observer-only selection and observer-on contrast |

The observer-off policy contrast is A0 versus B0. The observer-on contrast is
B1 versus A1; it is deliberately reversed in order. The observer calibration
is A1 versus A0 for canonical execution and B1 versus B0 for cooperative
execution. These are separate-server, single-launch comparisons. The native
prefill, native MoE-prefill, and client-wall changes are recorded for both
policy configurations. Selection spans are reported separately for A1/B1.
No effect is subtracted from the observed economics.

Four launches produce **two launch-pair contrasts**, not repeated server
environments. Report the two contrasts separately. Requests/repetitions are
conditional blocks within their observed launch pair; grouped calls, expert
groups, timestamps, and requests are not independent launch-level
replications. No generalizable performance qualification follows from this
screen.

## Workload and time feasibility

The original proposal's 20 repetitions for each of five identities would
require 50 measured requests per launch. The preserved C31-05B client-wall
totals were 97.553302 s for A and 98.096963 s for B over five measured
requests. Linear scaling gives about 978 s (16.3 minutes) per 50-request
launch, or about 65.2 minutes for four launches before startup, probes,
cooldowns, or shutdown. That workload cannot fit a 60-minute window.

The corrected screen uses **two repetitions of each of the five pinned
request identities per launch**: ten measured requests per launch, plus the
existing one unmeasured probe for each client pass. The measured workload
projects to about 196 seconds per launch from C31-05B's observed client
totals. This is a planning estimate, not live validation.

The runner enforces a 60-minute absolute window starting when the future
campaign is explicitly initialized, a four-launch ceiling, a 12-minute
per-launch deadline, 60-second minimum cooldowns, and a 45-second shutdown
reserve. Before each reservation it requires enough remaining time for every
remaining 12-minute launch slot, intervening cooldowns, and shutdown. The
worst-case reservation plan is 3,105 seconds (51 minutes 45 seconds), leaving
495 seconds for start delay and supervision. A launch that cannot fit is
refused before reservation; a launch that exceeds its slot is stopped and the
campaign cannot be repaired or retried. The 12-minute slot is roughly 3.7
times the projected measured client workload, but does not guarantee
completion.

## Matching, controls, and observer interference

The runner pins executable/source/model/workload identities, keeps the same
five request identities and order, requires zero reused prompt tokens, and
records request/repetition identity. The observer-on comparison additionally
matches request/repetition, layer, grouped-call ID, ordered expert IDs, routed
widths/dimensions, and observed cache residency/slot/hit/miss/load states.
Mismatches remain recorded and are excluded from matched ratios. No
additional expert loads, replay, rerouting, accumulation reorder, or cache
reset is permitted.

The observer-overhead calibration is executable within the same four
launches: compare A1 with A0 for canonical execution, and B1 with B0 for
cooperative execution. Record native `prefill_s`, native `prefill_moe_s`,
client-wall totals, and direct selection-span totals. If either canonical or
cooperative observer-on/off native-prefill shift is at least 1%, flag it as
comparable to the provisional whole-prefill hurdle. In that case the
whole-prefill profitability conclusion is unresolved; do not subtract a
modeled correction. These comparisons conflate observer cost with launch,
cache, and host variability, so a shift below 1% does not prove zero
instrumentation effect. No selected-call instrumentation correction is
inferred from a whole-prefill delta.

## Repetition and decision rules

Each launch-pair contrast contains ten measured request/repetition blocks
(five identities, two repetitions). Report all block values, request
identity strata, mismatches, and the two launch-pair summaries separately.
The runner produces deterministic 95% paired percentile-bootstrap intervals
by resampling request blocks within identity. These intervals are explicitly
conditional on the two launches; they are not launch-level uncertainty
intervals and must not be represented as independent-host evidence. Do not
resample expert groups or timestamp spans as independent samples.

Report three distinct levels:

1. **Selected expert pair:** directly measured canonical pair wall versus
   completed cooperative pair wall. A positive local pair result is useful
   evidence even if it does not move prefill.
2. **Selected grouped MoE call:** full grouped-call wall, including selection,
   attempt/setup, all groups, and continuation. The provisional worthwhile
   effect is at least a 5% reduction, with the conditional 95% interval's
   beneficial lower bound at or above 5%.
3. **Whole native prefill:** directly measured prefill wall, with native
   `prefill_s` as a parallel measurement. The provisional hurdle is at least
   a 1% reduction, with the conditional 95% interval's beneficial lower
   bound at or above 1%, and no observer-interference flag at that scale.

The 5% selected-call and 1% whole-prefill thresholds remain provisional
research criteria subject to independent review. Pair, call, and prefill
results are reported separately: a pair win is not a grouped-call win, and a
local or grouped-call win is not an end-to-end win. Correctness, process,
ownership, artifact, and restoration gates must pass. If the fixed screen is
inconclusive, stop; do not repeat it solely to obtain a preferred outcome.

## Future architecture boundary

The progression remains **C31 — establish cooperation; C32 — establish
profitability; C33 — establish intelligent coordination**. Dynamic workforce
allocation, multiple cooperative pairs, persistent workers, and CPU–Metal
cooperation remain future research candidates. C31-05B's descriptive timing
does not adopt or reject any of them, and C32-01A implements none of them.

## Authorization boundary

The actual isolated runner passed harmless subprocess fixtures and the
non-mutating preflight. It has not initialized the live campaign or launched
the model. Any live screen requires independent review and fresh explicit
owner authorization for this exact executable, workload, four-launch matrix,
12-minute launch slots, 60-minute window, host supervision, and restoration
plan. No C31 policy/eligibility expansion or C33 coordination work is
authorized.
