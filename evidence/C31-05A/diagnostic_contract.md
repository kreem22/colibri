# C31-05A Diagnostic Contract

The existing bounded `c31_summary` aggregate is extended; no token-level or unbounded event stream is added. Selection diagnostics are collected only when dry-run and acquisition are both enabled and the valid policy is `adjacent`.

| Field | Meaning |
|---|---|
| `pair_selection.structural_candidates` | Number of structurally compatible adjacent pair positions across observed eligible grouped calls. It does not imply runtime eligibility. |
| `pair_selection.selected_samples` | Calls with at least one candidate, each selecting exactly the earliest canonical pair. |
| `position_min/max/total` | Zero-based selected pair position in the sequence of nonempty groups. |
| `preceding_groups_min/max/total` | Number of nonempty canonical groups before the selected pair. |
| `following_groups_min/max/total` | Number of nonempty canonical groups after the selected pair, as structurally present. |
| `canonical_before_pair_groups` | Preceding canonical groups actually completed before the one selected attempt. |
| `canonical_after_pair_groups` | Subsequent canonical groups actually completed after a successful pair. |
| `completed_pairs` | Cooperative pairs whose dispatch and completion succeeded. |
| `completed_acquisition_pairs` | Successfully completed pairs with at least one expert absent before the attempt and acquired for it; incremented only after completion. |
| `attempts`, `refused`, `postdispatch_failures` | Single-attempt count, pre-dispatch refusals, and dispatched failures, respectively. A refusal does not trigger a later-candidate retry. |
| `preparation` hit/miss/load/refusal/rollback/release counts | Aggregate cache and ownership preparation outcomes. |
| `preparation.elapsed_ms`, `timed_attempts` | Total elapsed attempt-preparation time and number of timed attempts; includes early refusals and is not a per-event trace. |
| `refusal_reasons` | Existing bounded refusal reason counters, including scratch, helper creation, slot allocation, and runtime-envelope refusals. |

Counters describe events only when diagnostic collection is enabled. On refusal, following-group counts remain structural selection context; `canonical_after_pair_groups` remains zero because no pair completed. On a post-dispatch failure, no canonical replay occurs and the grouped call terminates rather than returning an incomplete result.
