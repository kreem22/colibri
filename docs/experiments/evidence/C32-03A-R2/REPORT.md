# C32-03A-R2 — Native observation integrity and production-scale readiness

Baseline: `a04826b6be95f6351653247019d754f5b3160b67`
Publication: `fork/exp/c31-01-cooperative-prefill` (verify actual remote HEAD after push)
Isolated worktree: `/Users/creemac/colibri/c32-02a-r3-isolated`
Mode: zero inference launches, zero Metal dispatches, model-free only.
Review-Status: PENDING (STOP for independent C32-03A-Q review; no self-acceptance).

## Corrected findings

* **F08 — completeness authority** (`c/campaigns/c32_03a/native_records.py`):
  strict mandatory-field/type checks on every entry path; declared
  `grouped_calls`, `recorded_calls`, `dropped_calls`, request/call group
  and candidate expected/recorded/dropped totals reconciled against actual
  records; exact request/call identity coverage; unique group identities
  and positions; candidate membership, adjacency, widths, position and
  selected-pair consistency; attempt status vs group execution status.
  Malformed records raise `ObservationError`; legitimate truncation stays diagnostic-only
  (`partial_diagnostic`, no economic fields).
  Sparse candidate positions are group positions, not candidate ordinals.
  Partial records still pass timing/containment validation and capacity
  bounds. `observe_requests` additionally checks whole-request identities
  and order against an external inventory. Missing groups and candidates
  are never reconstructed or granted Python-inferred native eligibility.
* **F09 — production-scale capacity**: single authoritative contract
  `c/campaigns/c32_03a/capacity_contract.json` (512 calls, 32,768 groups,
  32,768 candidates) verified against `C32_ECON_CALL_CAPACITY`,
  `C32_03A_GROUP_CAPACITY` and `C32_03A_CAND_CAPACITY` in `c/qwen36.c`
  on import. `ObserverConfig` defaults now match the producer;
  `validate_observed` uses an O(n) expert index. Constructed model-free
  fixtures derived from genuine native harness record shape qualify
  512, 513, 540, 5,214, 7,835, 32,768 (exact), 32,769 (overflow),
  512 calls (exact) and 513 calls (overflow). Measured historical C32-01B
  A1 evidence independently confirms 5,214–7,835 nonempty groups per
  request (`final/historical-scale-and-lifecycle.json`); constructed fixtures are never
  represented as measured production evidence.
  The 540-group control is 60 nine-group calls. Historical-scale cases use
  40 calls; production-shaped fixtures never exceed 256 groups per call.
  Exact 512/513 candidate populations also produce complete economics.
  At 32,768 candidates, group capacity necessarily fills first because
  `candidates <= groups - calls` for complete adjacency data. That boundary
  and +1 consumer case are diagnostic, not fabricated complete observations.
  An explicitly abstract, non-Qwen-shaped 32,767-candidate single-call
  fixture qualifies the largest possible complete candidate population.
* **F10 — historical evidence versioning**: `test_c32_02b_r1_evidence_checksums_verify`
  now separates historical manifest verification against originating
  immutable revisions (`e14a528d`, `166523e7`, earlier `2ac50ad7`),
  current immutable-evidence preservation, and intentionally evolving
  session documentation. No historical manifest or archived result was
  rewritten.
* **F11 — campaign budget and execution contract**:
  `docs/experiments/C32_03A_CAMPAIGN.md` revised to one persistent launch
  for the canonical observer-enabled arm plus at most one separate
  observer-disabled launch subject to separate authorization, matched
  request populations/order, explicit canonical configuration, verified
  observer-only selection, external campaign inventory identity
  reconciliation, explicit observer-interference and launch-to-launch
  variability limits, and no automatic retries or extra launches.
  C32-03B not executed.

## Qualification results

* Python suite: **110/110 passed** (`final/c32-03a.log`): 69 retained
  original tests including corrected F10, 19 F08 controls, 16 F09 tests,
  six additional F10 checks. Final qualification runs after handover edits
  and binds source/documentation digests (`final/source-binding.json`).
* Five independent R1 negative controls reproduced against the exact
  baseline consumer blob (`a04826b6`, SHA-256
  `548ac71e7b742e0d5423f3ff344f7fe4300be14cb1c0b5a110ed14842940d43d`)
  plus its immutable observer dependency; all rejected after correction:
  `final/negative-controls.json`. Baseline falsely accepts four as complete
  economics; the missing-field control instead produces an untyped KeyError.
* Fresh native harness rerun (normal and fail-fast ASan/UBSan,
  `Q36_GQ_ZC=0,1`): four configurations, 0 failing checks; the corrected
  consumer passes 110/110 against fresh raw (`raw/native-final/`,
  `final/native-summaries.json`). Leak detection remains unqualified.
  The pressure setup now registers all occupied native groups/parent calls.
  Unexecuted pressure groups are `not_observed` and incomplete: this is
  constructed pressure, not measured computation. The original R1 overflow
  archive is unchanged and now rejected for its impossible 32,768-vs-four
  recorded-group claim. No producer/kernel/cache/cooperative code changed.
* Unchanged C32-02A suite: **54/54**, current tree (`final/c32-02a.log`).
* Unchanged C32-02B suite: **50/50**, immutable origin `e14a528d`
  (`final/c32-02b-origin.log`), not a current-engine execution claim.
* Structural anchors: 57/57 current anchors; all 33 historical C32-02B
  anchors separately revalidated on current source. Mapping uses unchanged
  source lines except the explicitly reviewed R1 pair-skip observation
  wrapper; its predicate/continue semantics are unchanged.
* Accepted checksum manifests verified: C32-02B-R1 and C32-02B at
  originating immutable revisions, current immutable entries of
  C32-02B-R1, C32-03A-R1 and C32-02A-R5/published, plus C32-01B A1
  historical archive and all R3/R4/R5 C32-02A manifests
  (`final/preservation.json`).

## Reproduction and preserved failures

From the authorized worktree root:

```sh
c/tests/run_c32_03a_native.sh /absolute/new/native-raw-directory
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_03a/qualify_r2.py \
  --native-raw /absolute/new/native-raw-directory --out /absolute/new/results-directory
```

These build/run only model-free synthetic-container fixtures and offline
Python suites, never inference or Metal. Outputs are create-only.
Historical replay uses a disposable source snapshot inside the authorized
worktree; it does not change the original checkout, protected refs or remotes.

Earlier `raw/` and `development-qualification*/` outputs are development
evidence, not final qualification. `review-pass-1.log` caught a zero-tick
pressure-call envelope; the fixture now waits for a positive timer tick
without inventing timestamps. First historical anchor mapping refused the
changed pair-skip line; the final mapping explicitly reviews that wrapper.

**Inherited limitation:** the frozen C32-02B suite invoked directly on
current R1/R2 engine line numbers gives 33 errors and one CLI failure
(16 pass), preserved in `raw/c32-02b-current-anchor-drift.log`. The relevant
source/inventory pair is unchanged from the R2 entry baseline. It is not
silently re-anchored or relabeled PASS. Historical replay and current-source
anchor revalidation are separate claims, not certification of that
historical standalone CLI on current lines. An earlier parallel run also
observed a temporary C32-02A test directory during a preservation check;
the final qualifier runs suites sequentially.

## Unqualified and limitations

No real-model prefill, Metal path, multithreaded production timing,
observer overhead or cooperative profitability is established. Candidate
costs remain conditional on admission under the one-attempt policy.
All constructed capacity fixtures are explicitly model-free and distinct
from measured production evidence.
F08–F11 correction claims and the explicit historical-CLI limitation await
independent C32-03A-Q review. No self-acceptance or C32-03B execution.
