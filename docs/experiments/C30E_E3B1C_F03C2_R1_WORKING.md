# E3B1C-F03C2-R1 — Fixture Qualification Closure

**Assignment:** E3B1C-F03C2-R1 — Fixture Qualification Closure.
**Authorized review baseline:** `719cfe65345cab6cd29639402bda0bdcfb0cee84`.
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
**Branch:** `review/C30E-F01-ownership`.
**Date (UTC):** 2026-12-22.

---

## 0. Context

Independent review verified branch continuity, implementation/evidence separation, all four evidence checksums and protected-source preservation. This assignment closes the remaining fixture qualification gaps before advancing toward production eligibility.

## 1. Build and execution identity

- **Tested implementation revision:** `719cfe65345cab6cd29639402bda0bdcfb0cee84` (this working tree).
- **Executable identity (normal):** `/tmp/test_e3b1c_f03c2_cross_process`, SHA-256 `55c4207ac39ccada16d0fa62e246e0779924cbc6cceb5b03a830438dcce3d41d`.
- **Executable identity (ASan+UBSan):** `/tmp/test_e3b1c_f03c2_cross_process_asan`, SHA-256 `d46594027a5b4f83a951a42fb46df95ee2f5372e764fffbcba908be3d7ac77ae`.
- **Build commands:**
  - Normal: `clang -std=c11 -O1 -DC30E_CCTV_ENABLED=1 -Ic c/tests/test_e3b1c_f03c2_cross_process.c c/tests/c30e_cctv_cooperative_transfer.c c/tests/c30e_cctv_cooperative_export.c c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c -lpthread -o /tmp/test_e3b1c_f03c2_cross_process`
  - ASan+UBSan: same with `-fsanitize=address,undefined -fno-sanitize-recover=all`
- **Execution:** supervisor invokes producer/receiver via `execl` with the explicit executable path (no assumed location).

## 2. Completion and verdict consistency

- Completion-observation outcomes are validated before reporting successful normal completion (receiver exit code 0 only on accepted verdict with integrity/provenance/ABI ok and completeness 0).
- Attempt binding, transfer integrity, producer provenance, export success and observed completion are kept as distinct facts; authenticated provenance is NOT claimed.

## 3. Resource accounting

- Receiver reads the temp file into its own independently owned memory (not shared storage); `owned_copy_bytes` = file size passed to the accept path.
- Producer accounts for its own provisioned storage; aggregate reconciled before any storage write (capture bound + provisioned storage + modeled overhead 4096 B, checked arithmetic).
- Single 64 MiB aggregate ceiling preserved.
- Aggregate-ceiling qualification (control 5) distinguished from insufficient-capacity qualification (producer refusal).

## 4. Discriminating controls

| # | Control | Expected refusal | Result |
|---|---|---|---|
| 1 | Normal cooperative exchange | accepted | PASS |
| 2 | Incomplete evidence refusal | lengths_exceed_bounds (exit 10) | PASS |
| 3 | Unavailable provenance refusal | attempt_mismatch (exit 11) | PASS |
| 4 | Unavailable completion evidence refusal | completion_not_observed (exit 12) | PASS |
| 5 | Resource-ceiling enforcement | producer refused (exit 2) | PASS |
| 6 | Normal resource release | accepted + storage freed | PASS |
| 7 | Logical record preservation | accepted + event records match source | PASS |

- Each negative control verifies its intended refusal outcome (exit code), not merely an unsuccessful exit.
- Test infrastructure failures (file missing, read error, allocation failure) are distinguished from expected validation refusals (exit 1 vs 10/11/12/13).
- Logical-record preservation strengthened beyond event-count equality: producer compares actual event records (`memcmp` of source vs exported blob).
- Normal resource release verified explicitly (receiver frees storage; exit 0).

## 5. Qualification evidence

- **Regression controls preserved:** transfer 21/21 and exporter 8/8 PASS.
- **Fixture controls:** 7/7 PASS under normal AND fail-fast ASan+UBSan, exit 0, zero sanitizer reports.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2_R1/` (logs, `SHA256SUMS`).
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** prototype feasibility established; NOT production qualification; NOT self-accepted. **STOP for independent review.**
