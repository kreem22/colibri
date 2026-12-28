# C32-03A — Proposed C32-03B Measurement Campaign (prepared, not executed)

Assignment: C32-03A (revised by C32-03A-R2 F11)
Baseline: `a04826b6be95f6351653247019d754f5b3160b67`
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

## 2. Persistent-launch execution contract (F11)

A request is one prefill observed by the native record stream. A model
launch is one process start with a model load. These are not equated.

`c/campaigns/c32_01b/runner.py` already demonstrates multiple sequential
requests within a single model launch: each arm starts one gateway process,
verifies readiness (`lsof` TCP:8001 LISTEN for that PID plus HTTP
`/health`), runs the pinned client sequentially for the repetition blocks
(2 repetitions × 6 requests = 12 requests per launch in the C32-01B
runner: one probe plus five measured artifact identities per repetition),
then terminates the owned gateway, verifies exit status 0 and confirmed
service restoration. No automatic retry is performed; a failed reservation
or launch is preserved as negative evidence and stops the campaign.

This proposal therefore uses:

* **Arm A (canonical observer-enabled):** exactly ONE persistent model launch.
* **Arm A-off (observer-disabled control):** exactly ONE persistent model
  launch, executed only under separate authorization. Without that
  authorization only Arm A is eligible; no substitute launch is added.
* Total budget: at most TWO persistent model launches; zero automatic
  retries, zero rescue launches, zero additional arms.

Both arms must preserve the same external launch configuration except for
`COLI_C32_ECON_OBS`. Canonical execution configuration (matching the
accepted C32-01B canonical arm):

| Field | Canonical value |
|---|---|
| Engine | pinned qualified experimental executable (identity hash bound in external campaign inventory) |
| Gateway | `--host 127.0.0.1 --port 8001 --ctx 80000` |
| Environment | `OMP_NUM_THREADS=6`, `Q36_MTP=0`, `COLI_LOOKUP=1`, `COLI_LOOKUP_DRAFTS=5`, `COLI_SPEC_GATE=1`, `COLI_PROMPT_CACHE=0`, `COLI_KV_SLOTS=1`, `COLI_TIMERS=0` |
| Cooperation switches | `COLI_C31_DRY=0`, `COLI_C31_ACQUIRE=0`, `COLI_C31_DIAG=0` (observer-only selection; no cooperative attempt) |
| Observer switch | Arm A: `COLI_C32_ECON_OBS=1`; Arm A-off: `COLI_C32_ECON_OBS=0` |
| Client order | identical pinned prompt list and ordering in both arms |

### Verified observer-only selection

Every canonical selected pair must carry `selection_observer_only: true`
in the native call record and `attempt: "not_attempted"` (never
`"completed"`, `"refused"` or `"failed"`), with all recorded groups in
`canonical` status. The native consumer's F08 completeness authority
rejects any record where observer-only selection coexists with a
cooperative attempt or cooperative_completed group status. Any violation
stops the arm and preserves the failing evidence.

## 3. Request identity reconciliation

Request identities are bound to an **external campaign inventory** prepared
before launch (pinned artifact IDs, ordering, repetition index, engine
binary identity, gateway entry, client and workload digests). Both arms
must reconcile:

* exact equality of their ordered request identity list against the
  external inventory (no missing, duplicate, reordered or extra request);
* exact equality of the native `colibri-c32-03a-native-v1` prefill
  request IDs with the inventory and with the `c32_econ_prefill` summary
  records;
* exact call identity coverage (`call_id` contiguous prefix of
  `grouped_calls`, declared grouped-call totals equal to received call
  records);
* strict F08 consumer acceptance (mandatory fields, strict types,
  unique group identities/positions, candidate membership/widths/
  adjacency/position and selected-pair consistency, attempt/group status
  consistency, capacity contract).

A request is usable only if the observation is `complete` (no overflow,
no missing intervals) and `analyze()` yields `complete_economic_results:
true`; otherwise it is diagnostic and excluded from economic results, and
reported as such. Malformed records are rejected, not repaired. Legitimate
truncation produces `partial_diagnostic` only. Any launch-level failure
stops the campaign; no retry or extra launch is permitted.

## 4. Decision value

* Share of prefill elapsed time in candidate-associated groups.
* Selected versus unselected candidate cost distribution.
* Conditional opportunity upper bound if cost-aware selection were
  admitted under the one-attempt policy.

## 5. Limitations and observer interference

* Single host; canonical observer overhead is unmeasured unless the
  separately authorized observer-disabled control runs.
* Observer on/off is a **launch-to-launch contrast**, not a within-launch
  randomized comparison. Any observed shift combines observer overhead
  with launch-to-launch variability (thermal state, memory pressure,
  competing host work, cache warmness, scheduling); the two cannot be
  separated by this two-launch design and the shift is never subtracted
  from economic ratios. Launch-to-launch variability alone can exceed the
  1% whole-prefill hurdle, so an interference verdict is limited to these
  two launches and does not generalize.
* Results are conditional on admission under the existing one-attempt
  policy; no go/no-go on cooperation profitability can come from this
  campaign.
* Real-model prefill, Metal paths, multithreaded production timing and
  observer overhead remain unqualified until an authorized execution.
