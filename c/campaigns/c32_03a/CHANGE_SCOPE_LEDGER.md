# C32-03A change-scope ledger

Assignment: C32-03A
Baseline: `e14a528d3136538e43b812ebb24c63da2fc8e470`
Branch: `exp/c31-01-cooperative-prefill`

## Authorized changes (observation-only scope)

New files only; no existing engine source file was modified.

* `c/campaigns/c32_03a/observer.py` — opt-in observation
  infrastructure: structural source-path inventory validation,
  structural model (groups, adjacent candidates, first-latched
  selection, one-attempt policy), observed record loading and strict
  validation, candidate-to-group association, bounded record capacity
  with explicit overflow reporting.
* `c/campaigns/c32_03a/offline_analysis.py` — offline
  candidate-cost association and accounting utilities.
* `c/campaigns/c32_03a/structural_paths.json` — versioned source-path
  inventory (54 entries, symbols near 1-based line anchors).
* `c/campaigns/c32_03a/fixtures/structural.json` — deterministic
  structural description fixture.
* `c/campaigns/c32_03a/fixtures/observed.json` — deterministic
  observed record fixture.
* `c/campaigns/c32_03a/test_observer.py` — model-free qualification
  suite (Q01-Q11 plus negative controls).
* `c/campaigns/c32_03a/test_offline_analysis.py` — model-free
  qualification suite (Q06, Q12-Q15 plus negative controls).
* `docs/experiments/C32_03A_RESEARCH.md` — technical research report.
* `docs/experiments/C32_03A_OBSERVATION_CONTRACT.md` — cost
  observation ontology and versioned schema contract.
* `docs/experiments/C32_03A_CAMPAIGN.md` — proposed minimum
  C32-03B campaign (prepared, not executed).
* `docs/experiments/evidence/C32-03A/` — evidence records
  (`REPORT.md`, `results.json`, `qualification_log.txt`, `SHA256SUMS`).

## Prohibited (not changed)

* Model inference launches; zero consumed.
* Metal dispatches; zero consumed.
* Computational kernel algorithm changes.
* Changes to expert selection or cooperative admission policy.
* Additional cooperative attempts.
* Alternative workforce or scheduler implementation.
* Production default changes.
* Reclassification or modification of historical native evidence.
* Relaxation of accepted economic hurdles.
* C32-03B execution; no C33 implementation; no HY integration.
* Protected main modifications.

## Verification performed

* Structural path inventory validates against `c/qwen36.c`.
* Model-free qualification: 33/33 tests pass (negative controls
  included).
* Accepted C32 evidence checksums unchanged.
* R1 supersedes the original statement "no engine source file modified":
  `c/qwen36.c` now carries the opt-in (default-off) native C32-03A
  record producer under `COLI_C32_ECON_OBS=1`; `c/tests/qual_c32_econ.c`
  gained a `C32_ECON_MAIN_NAME` rename hook only. No kernel, selection,
  cooperation-policy, cache or accumulation change.
* New R1 files: `native_records.py`, `test_native.py`,
  `test_r1_integrity.py`, `c/tests/qual_c32_03a_native.c`,
  `c/tests/run_c32_03a_native.sh`, evidence `C32-03A-R1/`.
* Model-free qualification (R1): 69/69 Python tests plus native harness
  in four configurations. Zero inference, zero Metal dispatches.

## C32-03A-R2 corrective scope (baseline `a04826b6be95f6351653247019d754f5b3160b67`)

* F08: `native_records.py` completeness authority rewritten with strict
  mandatory-field/type validation, exact declared-vs-received call/group/
  candidate reconciliation, unique identities and positions, native
  candidate adjacency/width/selected-pair consistency and attempt/group
  status consistency. Malformed records raise `ObservationError`;
  legitimately incomplete observations stay diagnostic-only. The R1
  overflow fixture's impossible aggregate occupancy is rejected rather
  than exempted; its archived bytes are untouched. Only the model-free
  harness pressure setup is corrected to register all occupied group slots
  and their parent calls, explicitly incomplete and unexecuted.
* F09: single authoritative capacity contract
  `capacity_contract.json` (512 calls, 32,768 groups, 32,768 candidates),
  checked against the native C macros on every import and defaulting
  `ObserverConfig` accordingly; `validate_observed` uses an O(n) expert
  index for production-scale populations.
* F10: Q14 evidence test separates historical-origin verification
  (`C32-02B-R1` at `e14a528d`, `C32-02B` at `166523e7`, earlier R1
  implementation at `2ac50ad7`), current immutable-evidence preservation,
  and intentionally evolving session documentation; no historical
  manifest or archived result was rewritten.
* F11: `docs/experiments/C32_03A_CAMPAIGN.md` revised to two persistent
  launches max, matched request populations/ordering, explicit canonical
  config and verified observer-only selection, external inventory
  reconciliation, explicit observer-interference and launch-to-launch
  variability limits, no automatic retries. Not executed.
* New tests: `test_r2_integrity.py` (five R1 negative controls reproduced
  on baseline and rejected after correction, plus F08 regressions),
  `test_capacity_contract.py` (constructed model-free fixtures from
  genuine native harness record shape).
* `qualify_r2.py` is a create-only offline reproduction entry point:
  current C32-03A 110/110, unchanged C32-02A 54/54, unchanged C32-02B
  50/50 at its immutable origin; all 33 historical anchors separately
  revalidated on current source. Direct current-line-number invocation of
  the frozen C32-02B suite still fails (33 errors / 1 failure); this
  inherited R1 limitation is preserved and disclosed, not relabeled PASS.
* No computational kernel, cache policy, cooperative execution,
  accumulation or `c/qwen36.c` source change; zero inference launches,
  zero Metal dispatches.
