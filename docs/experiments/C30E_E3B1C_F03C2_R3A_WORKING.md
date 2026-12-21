# E3B1C-F03C2-R3A — Final Completion Gate

**Assignment:** E3B1C-F03C2-R3A — Final Completion Gate.
**Authorized review baseline:** `629445689c026d5c9de1296f709d40f721150b7f`.
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
**Branch:** `review/C30E-F01-ownership`.
**Date (UTC):** 2026-12-22.

---

## 0. Context

Independent review verified R3 publication: 23/23 evidence checksums, exact tested source checksum, implementation/evidence separation, protected branch continuity. Requirements B, C and D are accepted within the documented synthetic fixture scope. A single residual remains in requirement A: the completion-observation operation must succeed before its resulting status is interpreted; an unsuccessful or unavailable observation must not become evidence of successful normal completion; observation failure must be distinguished from an observed unsuccessful producer outcome.

## 1. Authorized correction (requirement A residual)

Only `c/tests/test_e3b1c_f03c2_cross_process.c` was modified. No production component, architecture, exporter, receiver-acceptance contract, campaign, ledger or protected path changed.

**Correction:** `validate_completion_outcome` now returns a tri-state:
- `1` = observation succeeded AND producer outcome successful (completion observed)
- `0` = observation succeeded AND producer outcome unsuccessful (observed unsuccessful producer outcome)
- `-1` = observation FAILED (artifact unavailable / short header / read error)

An observation failure (`-1`) is NOT evidence of successful normal completion and is distinguished from an observed unsuccessful producer outcome (`0`). The completion-observation operation (reading the artifact) must succeed before its resulting status is interpreted.

**Caller update:** all callers now use `validated == 1 ? "1" : "0"` instead of `validated ? "1" : "0"`, ensuring observation failure (`-1`) does not map to completion_observed=1.

**New discriminating control:** `observation_failure_distinction` (control 11). The artifact is removed before supervisor validation, so the observation operation FAILS (`validated == -1`). This is DISTINCT from control 9's observed unsuccessful producer outcome (`validated == 0`). Neither may be reported as successful completion (`validated == 1`).

## 2. Qualification provenance

- **Implementation SHA:** `a10730d452d505c4f802884092feb40d19ba468a` (committed before qualification).
- **Tested source SHA-256:** `883abdac5abf143ebae33d267cdd980449396c1aa393a0164379acb66b05ea07`.
- **Build configuration:** Apple clang 21.0.0, `arm64-apple-darwin27.2.0`; normal (`-O1`) and fail-fast ASan/UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`).
- **Executable checksums:** normal `d31d5181d0231c644c0da65db551234aec9f3ff7b75c9ac7cb073788a77132b6`; ASan+UBSan `d2077a6a8bc8ea2fb33503b7f2f885f5dc8a018ac399c67163de3560438d624f`.
- **Actual execution commands:** `/tmp/f03c2-r3a-normal supervisor /tmp/f03c2-r3a-normal` and `/tmp/f03c2-r3a-asan supervisor /tmp/f03c2-r3a-asan` (from `git archive a10730d4…` extracted to clean temp directory).
- **Individual control outcomes:** 11/11 PASS under normal AND fail-fast ASan+UBSan, exit 0, zero sanitizer reports.
- **Execution exit statuses:** supervisor exit 0.

## 3. Acceptance matrix

| Obligation | Verdict | Evidence |
|---|---|---|
| Normal cooperative exchange | ESTABLISHED | Control 1: accepted=1, integrity=1, attempt_binding=1, abi=1, export_success=1, completion_observed=1, completeness=0 |
| Independent receiver acceptance | ESTABLISHED | Control 1: receiver independently verifies via accept path |
| Incomplete evidence refusal | ESTABLISHED | Control 2: lengths_exceed_bounds (exit 10) |
| Unavailable provenance refusal | ESTABLISHED (attempt binding only) | Control 3: attempt_mismatch (exit 11); authenticated provenance NOT established |
| Unavailable completion evidence refusal | ESTABLISHED | Control 4: completion_not_observed (exit 12) |
| Aggregate resource-ceiling enforcement | ESTABLISHED | Control 5: aggregate_exceeded (exit 14) |
| Insufficient capacity refusal | ESTABLISHED | Control 6: capacity_insufficient (exit 2) |
| Normal resource release | ESTABLISHED | Control 7: accepted + cleanup verified |
| Logical record preservation | ESTABLISHED | Control 8: accepted + receiver-side content check |
| Completion validation gating | ESTABLISHED | Control 9: observed unsuccessful (validated=0) → completion_not_observed |
| Record content mismatch refusal | ESTABLISHED | Control 10: record_content_mismatch (exit 15) |
| Observation failure distinction | ESTABLISHED | Control 11: observation failure (validated=-1) distinct from observed unsuccessful (validated=0) |

## 4. Publication

- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2_R3A/` (logs, `SHA256SUMS`).
- **Working record:** this document.
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md` (append-only).
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 campaign remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** prototype feasibility established; NOT production qualification; NOT self-accepted. **STOP for independent review.**
