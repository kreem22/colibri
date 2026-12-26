# C32-00 economic reconciliation

## Method and source

The figures below were recomputed from the preserved C31-05B raw records at
`~/colibri/Colibri-Research-Archive/C31-05B/live/`, not copied from the
rounded summary. For each arm, native MoE prefill is the sum of
`timings.prefill_moe_s` in its five `raw/req-*.json` records; native prefill
and client wall are the sums of the corresponding five records in
`outcome.json:native_prefill_timing.requests`. The source archive's SHA-256
manifests were verified. Machine-readable values and coverage are in
[`../../evidence/C32-00/reconciliation.json`](../../evidence/C32-00/reconciliation.json).

## Reproduced aggregate timing

| Quantity | A: canonical | B: participation observed | B − A | Interpretation |
|---|---:|---:|---:|---|
| Native MoE prefill | 31.589887 s | 31.561168 s | −0.028719 s (−0.0909%) | Whole MoE-prefill region across five requests; not a pair-only timer. |
| Native prefill | 45.597256 s | 46.219212 s | +0.621956 s (+1.3641%) | Whole native prefill across five requests. |
| Client request wall | 97.553302207933 s | 98.096962915995 s | +0.543660708062 s (+0.5573%) | Sum of five request walls, including decode and client/gateway work. |

These are arithmetic reproductions of the archived observations. One A-then-B
arm pair, different request-level timing variation, and concurrent host
activity make the deltas non-causal. The small lower B MoE total does not
establish a gain; the higher prefill and client totals do not establish that
cooperation caused a regression.

## Coverage dimensions

### Calls

- All grouped calls while the adjacent-policy diagnostic was active:
  **9,240 = 240 prefill + 9,000 unsupported-phase calls**.
- Prefill calls with a structural candidate: **206/240 = 85.8333%**;
  without a candidate: **34/240**.
- Selected attempts and completed cooperative calls: **206/240 = 85.8333%**
  of prefill grouped calls and **206/9,240 = 2.2294%** of all diagnostic
  grouped calls.
- The 1,223 structural instances are candidate instances, not 1,223 admitted
  or completed attempts. The selector chose one first compatible adjacent
  pair per candidate call. Eligibility of unselected alternatives was not
  tested.

### Groups

- Completed cooperative groups: **412**.
- Nonempty group count: **35,747**, consisting of 6,944 canonical preceding
  groups, 412 cooperative groups, and 28,391 canonical following groups.
- Group-count coverage: **412/35,747 = 1.1525%**.

This is a count ratio only. Group sizes vary (the diagnostic's observed
nonempty-group range is 107–230 rows), and even row count does not capture
quantized kernel cost, cache behavior, or wall time. Group count is not
proportional to work.

### Routed rows

The selected pair diagnostics record 2,280 rows in the first expert group and
2,273 in the second, **4,553 routed-row occurrences total** across the 206
selected pairs. The records do not provide total routed rows across all
canonical and cooperative groups in these calls. Therefore a routed-row
coverage percentage is **not established**. The first/second width totals are
selected-group row counts, not a denominator for the whole prefill.

### Computational cost

Computational-cost coverage is **not established**. There is no aggregate
per-group operation count or weighted workload denominator for all groups,
and no per-pair kernel duration. Structural candidates, call counts, group
counts, or selected routed rows cannot stand in for compute or time.

## Cost boundaries and timer reconciliation

Source inspection of the committed `moe_gq_run`, `c31_select_adjacent_pair`,
and `c31_acquire_pair_attempt_at` path establishes these boundaries:

| Component | Available evidence | What remains unknown |
|---|---|---|
| Candidate selection | Candidate and selected counts, positions, preceding/following group counts. Selection runs within the native MoE call. | No selection duration. |
| Admission/acquisition | 206 attempts; 412 misses and loads, 0 hits/refusals/rollbacks; partial aggregate preparation timer. | No admission, lock, load, or publication split and no per-attempt distribution. |
| Scratch allocation | Both pair scratch allocations are included in the partial preparation interval. | No isolated allocation time or allocation-cost distribution. |
| Worker configuration | Requested team sizes are 3+3, aggregate 6. | No team-configuration time or measured physical occupancy. |
| Helper creation | One transient `pthread_create` per completed pair; helper-create refusals are counted. | No creation duration. |
| Caller/helper computation | One expert body on the caller and one on the helper. | Neither body's duration nor the overlap interval is recorded. |
| Synchronization/join | Caller and helper completion is joined before output accumulation. | No wait duration or critical-path attribution. |
| Ordered accumulation | The two expert results are accumulated only after join, in canonical pair order. | No accumulation duration. |
| Cache ownership release | 412 owned releases recorded; releases occur after scratch cleanup and successful accumulation. | No release duration; successful-run counters do not cover every failure interleaving. |
| Canonical continuation | 6,944 preceding and 28,391 following groups counted. | No continuation duration attributable to this specific pair or its cache effects. |

The **13.002 ms** preparation aggregate starts inside each selected acquisition
attempt after arguments are prepared and before group/safety checks. It includes
those checks, admission/reservation, cache-lock waits, expert reads and
publication, representation checks, and both scratch allocations. It stops
before kernel-selector initialization and helper creation. Selection,
preceding canonical work, helper creation, caller/helper computation, join,
ordered accumulation, scratch free, ownership release, and following canonical
work are excluded. Its derived average of about 0.0631 ms per selected attempt
is still only the same partial interval, not total cooperation cost.

`prefill_moe_s` is the native wall interval for the whole MoE-prefill region,
including the selected path and its canonical continuation; caller and helper
work overlap inside that interval. `prefill_s` is the parent prefill wall
interval and includes MoE time. Client request wall includes prefill plus
decode and client/gateway work. These are nested or parent/child observations:
do not sum them, and do not add caller and helper durations if later measured.
Subintervals are reconciled to their enclosing wall only after overlap is
explicitly represented.

## Counterfactual boundary

Existing evidence is **insufficient to estimate equivalent serial pair cost**.
No timed canonical pair with the same experts, row counts, input, and cache
state is paired to any of the 206 cooperative pairs. The native A/B MoE total
mixes all layers, all groups, selection, setup, computation, continuation, and
environmental variation. A 13.002 ms partial preparation timer is not a valid
substitute for the missing serial or total cooperative interval. The required
bounded observation and matched comparison are specified in
[`C32_EXPERIMENT_DESIGN.md`](C32_EXPERIMENT_DESIGN.md).
