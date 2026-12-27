# C32-01A-R5B-R4 Comprehensive Manifest

Assignment: C32-01A-R5B-R4 — Native Qualification and Binary Isolation Closure.

## Base and implementation
- Authorized starting revision: `52b47ec37fb8f75806d5634e0a5ed2ba3203b0d5`
- Implementation commit: `5a9af7423107ac4b3a2a3746a0c1ee0fe4ace7ba`
- Branch: `exp/c31-01-cooperative-prefill` (fork only)

## F02b — Actual observation contract
- Explicit `observer_schema=2` emitted natively and required in
  `observer_records()`; `observer_schema=1` explicit historical declaration
  classified unavailable and excluded from economic matching.
- Mandatory joint-observation and per-access validity fields with coherence
  checks across joint residency/slot identity, acquisition-time observation,
  transitions/outcomes, and unavailable/incomplete observation.
- `_observation_classification()` matching guard requires valid observations in
  both arms; unavailable records remain in denominators.
- 39 Python tests OK; 19 parser-validation-removal failures and 3
  matching-guard-removal failures in isolated mutation controls.

## F03 — Discriminating native fixture
- File-backed routing selects `[13,14]` at `selected_position=2`,
  `preceding_groups=2`, `following_groups=1`, `candidate_count=1`;
  initial cache `{13@0,4@1}` with preceding group 11 evicting e=13.
- Execution-boundary joint observation `[false,false]` / `[-1,-1]` matches
  cooperative arm; obsolete pre-loop boundary observed `[true,false]` /
  `[0,-1]`.
- Baseline A (inverse `1b20263d`, exact `2dcdb333` pre-loop block) exit 1 on
  `r4_joint_observed_at_execution_boundary_not_pre_loop` for ZC=0/1;
  corrected B exit 0 with `failures:0` for ZC=0/1.

## F04 — Binary isolation and staged canonical recovery
- Staged candidate from `0c6f18b4` with reconciled M5B build config:
  `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`
  (byte-identical to historical canonical), isolated only, NOT installed.
- `c/qwen36` unchanged `60f00cb67f3ffc8c0d9721944a635a578236b03ca96fcda9caa37d719bcdc861`.
- `c/build/c32-01a/qwen36-experimental` unchanged
  `f536c4d340dc2839ec412ef2cb7c629adc5ae2eae742596f0c8ad66b67aba1c2`.
- Fresh experimental from implementation commit `5a9af742`:
  `29c22a9d61d02f8eb4f3e61e574d4572c495fa77f164efe443f57d00092bc2e0`
  (`c/build/c32-01a/qwen36-r5b-r4-experimental`); identity pins unchanged.

## Qualification
- Expanded C32 native normal and fail-fast ASan/UBSan: Q36_GQ_ZC=0/1, 0
  failures, 0 sanitizer diagnostics (not proof of race-freedom).
- C31-04A acquisition regression: exit 0; C31-05A adjacent-pair regression:
  exit 0; Python runner/analyzer regression: exit 0.
- Model launches: 0; Metal dispatches: 0.

## Evidence
Full evidence archive: `~/colibri/Colibri-Research-Archive/C32-01A-R5B-R4/`
with `completion_report.md`, `commands.txt`, `SHA256SUMS`, baseline and
mutation controls, native/sanitizer/C31/Python logs, staged recovery
assessment, and binary preservation records.

STOP FOR INDEPENDENT REVIEW. This work is not self-accepted.
