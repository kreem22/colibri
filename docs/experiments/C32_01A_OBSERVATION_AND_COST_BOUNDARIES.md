# C32-01A bounded cooperation observer

## Status and scope

C32-01A adds an opt-in, bounded observer to the accepted C31 execution path.
It does not change the selector, eligibility checks, cooperation policy,
workforce budget, or canonical fallback. The observer is enabled only when
`COLI_C32_ECON_OBS=1`; any unset, empty, or other value leaves observation
disabled. The environment value is cached for the process.

The observer supports a future bounded profitability screen. It is not a
performance result, production qualification, or authorization to launch a
model. C32-01A used no model launches and no Metal dispatches.

## Record contract

- One fixed-capacity array holds at most 512 grouped-call records per prefill.
  Calls beyond capacity increment the dropped count and mark the prefill
  incomplete; the runner rejects incomplete or overflowed records.
- Records contain integer request/call/layer identities, dimensions, routed
  row/group counts, selected expert IDs and widths, observed cache state,
  outcomes, and monotonic nanosecond spans. `parent_request_id` and
  `pair_parent_call_id` explicitly link a selected pair to its request and
  grouped call.
- The canonical observer invokes the existing structural adjacent-pair scan
  for measurement only. It never acquires the pair or dispatches it
  cooperatively. Canonical expert execution and accumulation remain unchanged.
- In the cooperative arm, the existing C31 selector and acquisition path
  remain authoritative. The observer only records the chosen pair and the
  execution path actually taken.
- The canonical and cooperative records are matched by the predeclared
  request/repetition map, grouped-call ID, layer, ordered experts, dimensions,
  routed widths, and cache observations. Cache residency, slot IDs, hits,
  misses, and loads are all validated and compared. Differences are retained
  as mismatches and excluded from matched-cost ratios.
- Per-call `routed_rows` is the routed-row denominator at that grouped-call
  boundary. The prefill summary sums routed rows over its recorded grouped
  calls. `nonempty_groups` is a separate count. Neither row count nor group
  count is a computational-cost denominator.
- No prompt text, generated text, model weights, tensor values, or
  per-token-sized records are stored. No allocation, I/O, or observer mutex
  occurs in the computational hot path; records are emitted after the
  prefill. The process-exit fallback marks an interrupted record incomplete.

The observer is process-global and qualified for the runner's single active
KV slot and serial prefill request flow. Multi-slot concurrent inference,
Metal execution, and production use are outside this qualification.

## Measured boundaries

All observer timestamps use `CLOCK_MONOTONIC`. Pair, grouped-call, and
prefill walls are measured directly; component spans explain, but do not
replace, their enclosing wall intervals.

| Level/component | Boundary and interpretation |
|---|---|
| Candidate selection | Direct span around the adjacent structural scan. It is outside `pair_wall` and inside `grouped_call_wall`; canonical-arm selection is observer-induced work. |
| Canonical selected pair | `pair_wall` encloses ordinary serial execution of the two selected adjacent experts, including their canonical cache holds and releases. |
| Cooperative selected pair | `pair_wall` starts at the selected pair's canonical position and ends after the actual attempt, including admission/acquisition, scratch allocation, worker setup, helper creation, compute, join, ordered accumulation, scratch release, and owned-cache release. A refused attempt includes its attempt and canonical fallback for that pair; only completed pairs enter the pair-level comparison. |
| Canonical continuation | Separate span from release of the second selected expert through the remaining canonical groups in the same grouped call. It does not include subsequent layers or the rest of prefill. |
| Complete grouped MoE call | `grouped_call_wall` encloses `moe_gq_run`: route/group construction and temporary allocations, selection, all expert groups, canonical continuation, and grouped-call cleanup. It is the selected-call economic boundary, not the native whole-MoE-prefill timer. |
| Complete native prefill | `prefill_wall_ns` encloses the measured `step_ex_control` prefill. The normal native `prefill_s` timer has a nearly identical but not bit-identical outer boundary; both are parent intervals containing grouped MoE work. |
| Native MoE prefill | `prefill_moe_s` accumulates elapsed wall time around each layer's `moe()` call in `g_tm_pre[2]`. Layer calls are sequential, and the sum includes the selected path and continuation. It is a broader diagnostic than one selected grouped call. |
| Client request | `client_wall_s` includes prefill, generation, and client/gateway time. It is not additive to prefill or MoE time. |

`caller_body` and `helper_body` overlap by design. Never add their durations.
`completion_join` begins after the caller body and captures the remaining join
wait; it is not an independent compute duration. Admission, acquisition,
scratch allocation, worker configuration, helper creation, ordered
accumulation, scratch release, and ownership release are separately timed.
Selection is separately visible and is included in complete grouped-call and
prefill walls.

The future runner reports pair, grouped-call, and whole-prefill economics
separately. It also reports observer-on/off native `prefill_moe_s`, `prefill_s`,
and client-wall contrasts. Those contrasts combine observer work with
launch/session variability; they are not subtracted as a guessed correction.

## Qualification boundary

Model-free fixtures establish disabled-path output identity, canonical
observer-only selection, cooperative completion, nonresident acquisition,
refusal and no-candidate records, unsupported-phase isolation, post-dispatch
failure behavior, interval validity, capacity overflow handling, finite and
byte-identical outputs, canonical accumulation order, ownership conservation,
and absence of cooperative replay. The full command/result ledger is in
[`C32_01A_QUALIFICATION.md`](C32_01A_QUALIFICATION.md).

These fixtures do not establish live observer overhead, model-specific
profitability, Metal behavior, multi-slot safety, or host-independent
performance.
