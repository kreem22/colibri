# C32-01A-R3 — Handover & Completion Report

**Assignment:** Independent Implementation and Qualification Recovery
**Status:** COMPLETE for the engineering and qualification scope; STOPPED for independent review.
**Branch:** `exp/c31-01-cooperative-prefill`
**Authorized baseline:** `790db7c3dfece0cfdaf9a282a2de32c5e32f1a10`

## Residual Closure Matrix (F01, F02, F03-A/B/C, F04, F05)

### F01 — Real Identity Enforcement
- **Baseline defect:** `C32_TEST_SUBSTITUTE_ENGINE` artificially triggered refusal; no executable digest verification.
- **Correction:** Removed the artificial switch. Enforced SHA-256 identity against an independently established contract (`EXPECTED_ENGINE_SHA256`) at preflight, initialization and reservation boundaries.
- **Discriminating negative control:** `test_f01_engine_substitution_refused` substitutes a non-qualified binary and asserts refusal.
- **Evidence:** `c/campaigns/c32_01b/runner.py` (`_verify_engine_identity`, `real_spec.preflight`, `execute` reservation boundary).

### F02 — Separate Economic Verdicts
- **Baseline defect:** Contradictory observer-on/off outcomes and coverage requirements not adequately enforced.
- **Correction:** Preserved separate pair, selected-call and whole-prefill verdicts; added explicit `observer_on_off_consistency_verdict`, `observer_interference_verdict` and `insufficient_matching_verdict`.
- **Evidence:** `c/campaigns/c32_01b/runner.py` (`analyze` verdicts).

### F03-A — Eligible-vs-Matched Coverage
- **Baseline defect:** `len(pair_rows) >= 8 and len(call_rows) >= 8` absolute counts.
- **Correction:** Computed actual eligible-versus-matched pair and call coverage; enforced >= 80% in verdicts and criteria.
- **Evidence:** `c/campaigns/c32_01b/runner.py` (`analyze` coverage block).

### F03-B — Bootstrap Single-Observation Guard
- **Baseline defect:** A single usable observation produced a confidence interval via repeated resampling.
- **Correction:** `_conditional_block_interval` returns None unless at least two distinct matched request blocks exist.
- **Evidence:** `c/campaigns/c32_01b/runner.py` (`_conditional_block_interval`).

### F03-C — Joint Pre-Pair Residency
- **Baseline defect:** Individual expert access-time residency recorded as cache observation; not equivalent to joint pre-pair residency.
- **Correction:** Added `cache_pre_pair_resident` to the native C record, set at admission time under lock (both experts resident before pair admission), emitted in JSON, and included in Python mismatch comparison.
- **Evidence:** `c/qwen36.c` (struct, admission block, JSON emission), `c/campaigns/c32_01b/runner.py` (`_record_mismatches`).

### F04 — Live Resource Supervision
- **Baseline defect:** `_collect_resources()` sampled `RUSAGE_SELF` only; 32 GiB runner RSS threshold ineffective on 16 GiB target.
- **Correction:** Added `_ResourceWatchdog` running during `execute()` while owned subprocesses are alive; 16 GiB host threshold; watchdog stop recorded in outcome.
- **Discriminating negative control:** `test_f04_watchdog_stops_owned_subprocess`.
- **Evidence:** `c/campaigns/c32_01b/runner.py` (`_ResourceWatchdog`, `execute`).

### F05 — Archive Manifest
- **Baseline defect:** Comprehensive research archive SHA256SUMS manifest claimed in R2 completion report was absent.
- **Correction:** Preserved all historical R2 evidence; generated and verified a genuine SHA256SUMS manifest over the full archive.
- **Evidence:** `C32-01A-R3/SHA256SUMS`.

## Completion Report
- **Model launches consumed:** 0
- **Metal dispatches consumed:** 0
- **Remaining limitations:** Zero live model launches; model-free qualification and fixtures exercised.
- **Blocker:** STOP FOR INDEPENDENT REVIEW.
