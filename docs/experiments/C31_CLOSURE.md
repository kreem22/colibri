# C31 closure: bounded cooperation established

**Status:** C31's bounded cooperation objective is established. This is not
production qualification, an adoption decision, or permission to broaden
execution eligibility.

## Evidence boundary

This closure reconciles the authorized C31 branch at
`34573706d5fedaff84c5aaa8c716a7541c022244`, the accepted implementation
`afeb22359118e10fcb4179b56dadbe51142cc550`, the PRE-C31 phase-worker research
at `2b468176c9ac0368370fbbc700b426a593185887`, and the preserved C31-05B
records under `evidence/C31-05B/` and
`~/colibri/Colibri-Research-Archive/C31-05B/`.

The implementation adds a guarded, opt-in adjacent-pair path to grouped CPU
MoE prefill. It leaves canonical behavior as the default. C31-05B used that
path for one supervised real-model A/B campaign. Earlier C31 acquisition,
ownership, and lifecycle qualification records remain in their original
locations; this closure does not replace or rewrite them.

## Reconciled results

| Question | Established result | Boundary |
|---|---|---|
| Structural opportunity | 1,223 structurally compatible adjacent-pair instances were observed across 240 prefill grouped calls; 206 calls had at least one candidate. | A structural match is not a runtime-admission result. One candidate was selected per eligible call; the first compatible pair in expert order was selected. |
| Runtime eligibility | All 206 selected attempts passed the bounded runtime checks; 0 refusals and 0 post-dispatch failures. | This says nothing about the runtime eligibility of the 1,017 unselected structural candidates. |
| Completed computation | 206 pairs completed: 3 at the prefix and 203 later in canonical group order, covering 412 expert groups. The 6,944 groups before and 28,391 after remained canonical. | This is actual cooperative computation in the tested profile, not a count-based speedup estimate. |
| Correctness | All five request output digests, prompt digests, token counts, and finish conditions matched between A, B, and the pinned canonical identities. | Digest and final-output agreement do not prove every intermediate tensor or all future inputs bit-identical. |
| Ownership and lifecycle | The cooperative arm recorded 412 misses, 412 loads, and 412 owned releases, with no refusal or rollback. Both arms exited cleanly; cache/model hashes were restored and verified. Earlier model-free qualification covers additional refusal, rollback, failure, and ownership cases. | The real-model run exercised successful misses, not every cache state, contention schedule, or failure interleaving. It is not a universal proof of ownership safety. |
| Performance profitability | Not established. The sole A/B pair is descriptive, sequential, and affected by host/session variability. | No matched per-pair serial counterfactual, per-pair cooperative duration, or repeated inferential performance result exists. |

## Qualified execution envelope

The claim is limited to the exact guarded path and observed profile:

- CPU-only grouped Qwen3.6 prefill on the pinned IQ2_XXS gate/up and IQ3_XXS
  down-projection representation.
- One structurally compatible adjacent pair per grouped call; both groups
  have 8–16 routed rows and satisfy the compiled kernel and dimension checks.
- A six-thread requested aggregate, implemented as a three-thread caller team
  plus a transient helper thread with a three-thread team. This is a requested
  runtime budget, not measured physical-core occupancy.
- The selected expert slots are admitted/reserved and held through computation;
  absent experts are loaded and published through the guarded cache path.
- The two expert bodies run concurrently; the helper is joined before ordered
  accumulation, scratch release, and owned-slot release. The other expert
  groups continue canonically in their original order.
- Unsupported phases, nested OpenMP, profiler/execution-profile modes,
  unsupported quantization/runtime envelopes, invalid dimensions/widths,
  unsafe slot states, and resource failures refuse before dispatch. A
  post-dispatch failure terminates rather than replaying partially accumulated
  work canonically.
- All gates remain opt-in. No production default, broad scheduler, or
  eligibility expansion is established.

PRE-C31's 6/4 phase-worker prototype and demand-observation work provide
useful prior research, but neither establishes cooperation profitability.
The C31 pair's 3+3 request budget is a separate, narrowly admitted execution
shape; it is not dynamic workforce allocation.

## Closure and remaining limitations

C31 established that a bounded, guarded cooperative prefill computation can
be selected, admitted, completed, accumulated in canonical group order, and
restored without an observed correctness or lifecycle failure in the tested
envelope. C31 did **not** establish that the work is profitable, production
qualified, portable to another model/host/backend, or safe to enable by
default.

The 05B evidence is one fixed-order A-then-B campaign on one host, with five
cold deterministic requests (three pattern and two natural). Concurrent host
applications were present. It contains no per-pair timestamps, no total
routed-row denominator, no workload-weighted compute denominator, no
serial-equivalent pair cost, and no repeated confidence interval. The
available 13.002 ms preparation aggregate is only a partial interval. See
[`C32_ECONOMIC_RECONCILIATION.md`](C32_ECONOMIC_RECONCILIATION.md) and
[`C32_EXPERIMENT_DESIGN.md`](C32_EXPERIMENT_DESIGN.md).

**C31 closure verdict:** bounded cooperation established; performance
qualification and production qualification not established. R3 remains
STOPPED.
