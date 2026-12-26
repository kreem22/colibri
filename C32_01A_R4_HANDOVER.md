# C32-01A-R4 — Handover & Completion Report

**Assignment:** Implementation Integrity and Qualification Recovery
**Status:** COMPLETE for the engineering and qualification scope; STOPPED for independent review.
**Branch:** `exp/c31-01-cooperative-prefill`
**Authorized baseline:** `fa5b7c75c3a1478bc320978e8d757bdc20e5e9f5`
**Implementation commit:** `818aec434008ded61cbef74c0de9258b7361c3c9`

## F05 discrepancy reconciliation (R3 archive)
- R3 archived runner qualification log is byte-identical to R2's (11 tests), while R3's completion report claimed 14 passing tests.
- Checksum integrity verified but is not evidence of freshness.
- Historical records preserved unchanged; new R4 evidence generated from the corrected implementation.

## Residual closure matrix

### F01 — Executable identity and qualification provenance
- **Baseline defect:** R3 pinned the previous R2 executable digest; R3 modified `qwen36.c` without rebuilding.
- **Correction:** Corrected native source built in `c/build/c32-01a/qwen36-experimental`; digest `f536c4d3...` pinned in `runner.py`. `init()` now validates the full stable binding contract (baseline, source blob, engine, client, workload, gguf, manifest, runner, gateway, repetitions, launch order).
- **Discriminating controls:** `test_f01_engine_substitution_refused`, `test_f01_invalid_identity_refused`, reservation-boundary engine digest check.

### F02 — Economic verdict consistency
- **Baseline defect:** `observer_on_off_consistency_verdict` used the same condition as `observer_interference_verdict`.
- **Correction:** Separate verdicts; explicit contrasts `a1_vs_a0`, `b1_vs_b0`, `b0_vs_a0`, `b1_vs_a1`; consistency verdict compares observer-off and observer-on policy-contrast signs; interference verdict remains the material-shift guard.
- **Controls:** `test_f02_verdicts_and_f03_coverage`, `test_f02_material_interference_and_f03_coverage`.

### F03-A — Matching population and coverage integrity
- **Correction:** Coverage report with canonical/cooperative structural populations, selected calls, attempted/completed/refused pairs, matched calls/pairs, unmatched observations with reasons, conservation identity, duplicate-identity rejection.
- **Controls:** `test_f02_verdicts_and_f03_coverage`, `test_missing_duplicate_and_malformed_records_are_rejected`.

### F03-B — Statistical qualification
- **Correction:** `_conditional_block_interval` validates unique block identities (artifact+repetition), rejects duplicate identities, enforces positive denominators, returns None for single usable observation.
- **Controls:** `test_f03_b_single_observation_yields_no_interval`.

### F03-C — Native cache observation correction
- **Baseline defect:** `r->cache_pre_pair_resident` referenced but never defined; no joint observation; canonical path recorded per-expert access-time residency.
- **Correction:** Added `cache_joint_observed` and `cache_pre_pair_resident` to `C32EconRecord`; cooperative path sets joint observation under the admission lock (both experts read under one hold); canonical path now performs a joint observation before the expert loop (observational only, no acquisition/recency/holds); JSON emission updated; `cache_joint_observed` emitted.
- **Native controls:** All four residency combinations (`both_resident`, `a_resident_b_absent`, `a_absent_b_resident`, `both_absent`), equivalent canonical/cooperative observation boundaries, acquisition-changes-residency-after-observation, missing/unavailable observation, disabled observer, successful cooperative completion, refusal/canonical continuation, post-dispatch failure without replay, cache/ownership conservation, finite byte-identical output, canonical accumulation ordering.

### F04 — Actual resource supervision
- **Baseline defect:** watchdog did not supervise the inference engine; client supervision began after exit; 16 GiB threshold inadequate; no aggregate/host pressure; termination test self-terminated.
- **Correction:** Watchdog now supervises gateway, client and engine pids (engine pid read from lifecycle file); host memory pressure and aggregate owned-process RSS limits; injectable measurements; stop reason recorded; non-success outcome on violation.
- **Controls:** `test_f04_gateway_resource_violation_during_readiness`, `test_f04_host_pressure_violation_stops_campaign`, `test_f04_clean_execution_has_no_watchdog_stop`, `test_f04_watchdog_stops_owned_subprocess`, `test_f04_resource_monitoring_recorded`.

### F05 — Evidence identity and preservation
- **Correction:** Historical records preserved unchanged; R4 evidence generated from the corrected implementation; SHA256SUMS manifests generated and verified for all three raw evidence directories.

## Completion report
- **Engineering agent:** Collaborative Intelligence Agent (CoffeeTime Brewer)
- **Actual model ID:** thinkingmachines/inkling-2-mini
- **Provider:** CoffeeTime / Brewer
- **Runtime/harness:** Local repository shell / Python `unittest` / Clang model-free qualification suite
- **Reasoning mode:** Structured analytical closure
- **Session:** FRESH
- **Assignment:** C32-01A-R4
- **Status:** COMPLETE for the engineering and qualification scope; STOPPED for independent review.
- **Model launches consumed:** 0
- **Metal dispatches consumed:** 0
- **C32-01B readiness:** NOT initiated; requires independent acceptance of R4.
- **Remaining limitations:** Zero live model launches; model-free qualification and fixtures exercised; ASan/UBSan cleanliness does not establish race-freedom; LeakSanitizer not available/disabled (detect_leaks=0).
- **Blocker:** STOP FOR INDEPENDENT REVIEW.
