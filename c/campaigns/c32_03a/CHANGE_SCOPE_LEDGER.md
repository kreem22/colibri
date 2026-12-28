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
