# C31-05B participation campaign adapter

This isolated adapter derives from the qualified C31-04A runner; historical
runner and records remain unchanged. It has no import-time launches. The
`preflight` action is read-only and refuses if the campaign already exists.
`init` and `run` require explicit owner approval, which this assignment does
not grant. The campaign must not be initialized or run as part of C31-05A-R1.

The future experiment has at most two launches in a 60-minute service window,
with persistent reservations and no retry. Both arms use the same pinned CPU
executable, historical model and workload, deterministic sampling, cold
request configuration, single slot, and six-worker envelope. Arm A sets
`COLI_C31_DRY=0`, `COLI_C31_ACQUIRE=0`, and leaves the pair policy unset.
Arm B sets both gates to `1`, `COLI_C31_PAIR_POLICY=adjacent`, and
`COLI_C31_DIAG=1`. The opportunity observer is not inherited.

The central questions are whether the real model completes cooperative pairs,
whether any completed pairs are at later positions, whether participation
materially exceeds the historical three completed pairs, and whether output,
ownership, and lifecycle invariants hold. Native prefill, TTFT, decode and
client wall time are descriptive. One A/B pair cannot establish profitability
or performance qualification. Zero candidates or all refusals are valid
nonparticipation if diagnostics and lifecycle are otherwise valid.

The coverage conservation contract for the adjacent arm is:

```
grouped_calls = prefill_calls + unsupported_calls
prefill_calls = without_candidates + with_candidates
with_candidates = selected_prefix + selected_later = attempts
attempts = completed_pairs + refused + postdispatch_failures
completed_pairs = completed_prefix + completed_later
completed_acquisition_pairs <= completed_pairs
```

Candidate instances may exceed selected calls. Structural compatibility is
not runtime eligibility; zero candidates is not a failed dispatch. A
post-dispatch failure is a qualification failure, not valid nonparticipation.
`grouped_calls` counts calls that enter the grouped path while the adjacent
policy and both gates are active; successful direct decode bypasses that path.

`preparation.elapsed_ms` starts inside the acquisition attempt after argument
setup and diagnostic activation, before counting groups and safety checks.
It includes those checks, admission/reservation, lock waits, expert reads and
publication, representation checks and scratch allocation. Successful
attempts stop timing before kernel-selector initialization and helper
creation. Early refusals are timed through refusal cleanup; helper-creation
refusals were already timed before creation. Pair selection, preceding
canonical work, helper creation, dispatch and computation, join, ordered
accumulation, and normal release are excluded. This partial, aggregated
interval is neither total acquisition nor cooperation cost.

Qualification uses `python3 c/campaigns/c31_05b/test_runner.py` with harmless
subprocesses. Actual non-mutating preflight must also pass before any future
owner-authorized use. The executable digest and source blob are pinned in the
adapter; rebuilds with a different digest require a reviewed new identity.
