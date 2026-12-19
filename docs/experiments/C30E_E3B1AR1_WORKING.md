# C30E E3B1AR1 — End-to-End Observation Integration

**Status: IN PROGRESS · WORKFLOW INTEGRATION — accounting interpretation, recorder evidence, comparison validation.**

**Authorized baseline:** `e81164a9774812e7006df64c1953de94f25022dc`.

**Actual Colibri model launches consumed: ZERO**. No Metal dispatch, no service start or termination, no clock calibration, no optimization, no E4/E5/C31.

---

## 1. Continuity

Before modification, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and the actual remote (`git ls-remote fork refs/heads/feature-C30E-CCTV`) were all `e81164a9774812e7006df64c1953de94f25022dc`. The E3 runtime qualification contract, E3A readiness record, E3B0R1, E3B0R2 and E3B1A working records and the append-only handover were read. The four-arm, four-launch, one-per-arm, zero-retry, single-model contract is unchanged; E2 was not reopened and E3 was not redesigned.

## 2. Accounting Interpretation — F01/F02/F03

### 2.1 Issue: `positive_cpu_execution` incorrectly based on GPU dispatch count

**Problem:** The original implementation used `bool(cpu_fallback) or bool(confirmed_gpu)` to establish positive CPU execution. This incorrectly established CPU execution when `confirmed_dispatched_completed_host_matrices > 0` without actually running CPU fallback.

**Source semantics:** From `c/qwen36.c`:
- `g_q36_e1_iq2_gpu_return_matrices` (→ `confirmed_dispatched_completed_host_matrices`) counts matrices dispatched to GPU, NOT CPU execution.
- `g_q36_eq2_fallback_complete_matrices` (→ `eligible_cpu_fallback_completed_matrices`) counts matrices that completed on CPU via fallback.

**Correction:** `positive_cpu_execution` now requires `bool(cpu_fallback)` only.

### 2.2 Issue: Missing `registration_state` establishing absence of metal

**Problem:** The original implementation checked `requested is False and backend_initialized is False and (confirmed_gpu or 0) == 0` to establish absence of unintended metal, but did not verify `registration_state`.

**Source semantics:** From `c/qwen36.c` lines 5435-5527:
- `g_iq2_zc_state = 0` → registration not attempted/not needed
- `g_iq2_zc_state = 1` → registration success
- `g_iq2_zc_state = 2` → registration failure

**Correction:** `absence_of_unintended_metal` now requires `registration_state == "0"` (explicit no-registration).

### 2.3 Issue: Failed registration establishing genuine metal submission

**Problem:** The original implementation used `backend_initialized is True and registration_state is not None and bool(confirmed_gpu)`, which accepted any non-None `registration_state`.

**Source semantics:** `registration_state=2` means registration failed, not succeeded.

**Correction:** `genuine_metal_registration_and_submission` now requires `registration_state == "1"` (success).

**Test results:**
- CPU fallback completions correctly establish positive CPU execution
- Missing `registration_state` does not establish absence of metal
- `registration_state=2` (failed) does not establish genuine metal registration
- `registration_state=1` (success) with backend and GPU dispatch establishes genuine metal registration

## 3. Recorder Evidence Authority — F04

### 3.1 Issue: Invalid SHA256 digest accepted as evidence

**Problem:** The original implementation did not validate that `extraction_manifest_sha256` was a valid 64-character hex string.

**Correction:** Added validation `isinstance(manifest_sha, str) and re.fullmatch(r"[0-9a-fA-F]{64}", manifest_sha)` before accepting the digest.

**Test results:** Digests without proper SHA256 format are refused.

## 4. Comparison Authority — F05

### 4.1 Issue: Invalid digest equality producing OBSERVED status

**Problem:** The original implementation compared digest strings directly without validating format, so equal invalid digests (e.g., "not-a-digest") would produce `OBSERVED` status.

**Correction:** Added `is_valid_digest()` helper function that validates SHA256 format before comparison. Both digests must be valid 64-character hex strings for equality to be `OBSERVED`.

**Test results:** Invalid digests now produce `UNAVAILABLE` status.

## 5. Integrated Workflow — F06

All existing components compose into one coherent observation workflow:

```
Fresh admission
    -> verified invocation and authority
    -> durable reservation
    -> supervisor-owned process creation
    -> accepted protocol interaction
    -> runtime monitoring
    -> accounting extraction
    -> observer evidence extraction where applicable
    -> verification and frozen validation
    -> owned cleanup
    -> persistent finalization
    -> permitted publication
    -> within-path comparison
```

The four-arm rehearsal exercises deterministic protocol stand-ins:
- Normal completion
- Nonzero exit (EOF)
- Malformed output
- Deadline/resource stop
- Incomplete observer evidence

## 6. Evidence

Run output saved to:
`docs/experiments/evidence/C30E_E3B1AR1/run-20261219T030916Z/`

## 7. Protected Scope

Modified files:
- `c/tests/e3b1a_production_adapter.py` (accounting interpretation, evidence binding, comparison validation)
- `c/tests/test_e3b1a_adapter.py` (test updates)

No production source, schema, recorder, validator, capture adapter, Metal backend, kernel, Makefile, exporter, descriptor, authority pin, binding campaign contract or historical evidence was changed.

## 8. Remaining Unsupported Facts

- Actual CPU-path participation and absence of unintended Metal execution: unestablished (configuration is not evidence).
- Fresh host admission: not granted (refused by competing activity).
- Real-engine launch authority: NOT GRANTED; only `SYNTHETIC_ONLY` authority exists.
- Statistical performance qualification, clock qualification, E4/E5/C31: out of scope.

**STOP for independent review. No self-acceptance. The four-arm runtime campaign must not start.**