# E3B1C-F03C2 — Cooperative Cross-Process Fixture Qualification

**Assignment:** E3B1C-F03C2 — Cooperative Cross-Process Fixture Qualification.
**Authorized review baseline:** `cb47d072091e3c029bfc3459cd076d49cf46bede`.
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
**Branch:** `review/C30E-F01-ownership`.
**Date (UTC):** 2026-12-22.

---

## 0. Context

Establish whether the accepted cooperative transfer prototype can operate between separate, explicitly cooperating local test components. Synthetic evidence only; ordinary local communication facilities (supervisor-provisioned bounded temp file); no debugger sessions, no signals, no forced termination, no hanging processes, no production engine interaction.

## 1. Implementation

`c/tests/test_e3b1c_f03c2_cross_process.c` — synthetic two-process fixture.

- **Producer** (separate process): builds genuine finalized evidence via the accepted capture lifecycle, exports via the accepted `c30e_coop_transfer_produce` into a supervisor-provisioned bounded memory channel, verifies logical-record preservation (layout event_count vs source), writes header+blob to the supervisor-provisioned temp file.
- **Receiver** (separate process): reads the temp file, reconstructs the channel in memory, runs the accepted `c30e_coop_transfer_accept`, prints the verdict, frees storage (normal resource release).
- **Supervisor**: forks producer/receiver children, waits, checks exit codes and verdicts. No signals, no forced termination.

The existing exporter and receiver-acceptance contract are reused unchanged. No general-purpose transport framework.

## 2. Qualification contract refinements

- **Attempt binding vs authenticated provenance:** the fixture distinguishes attempt binding (attempt_id match) from authenticated producer provenance (never claimed — the checksum is transfer integrity only, not provenance authentication).
- **Header and resource accounting derived from actual implementation representation:** the fixture reads `declared_blob_size` from the actual transfer header and `c30e_coop_layout` from the actual exporter, not historical documentation constants.
- **Producer export success vs independently observed normal completion:** the verdict reports `export_success` and `producer_completion_observed` separately; acceptance requires both.

## 3. Focused qualification

| # | Control | Result |
|---|---|---|
| 1 | Normal cooperative exchange | PASS (accepted; integrity/provenance/ABI ok; completeness 0) |
| 2 | Incomplete evidence refusal | PASS (refused: lengths_exceed_bounds) |
| 3 | Unavailable provenance refusal | PASS (refused: attempt_mismatch) |
| 4 | Unavailable completion evidence refusal | PASS (refused: completion_not_observed) |
| 5 | Resource-ceiling enforcement | PASS (producer refused: capacity_insufficient) |
| 6 | Normal resource release | PASS (accepted; storage freed) |
| 7 | Logical record preservation | PASS (accepted; layout event_count matches source) |

**Builds:** normal and fail-fast ASan+UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`), 7/7 PASS, exit 0, zero sanitizer reports. Regression controls preserved: transfer 21/21 and exporter 8/8 PASS.

## 4. Resource accounting

Single 64 MiB aggregate ceiling preserved. Producer reconciles aggregate before any storage write (capture bound + provisioned storage + modeled overhead 4096 B, checked arithmetic). Receiver reconciles again before accepting. Modeled quantities (4096 B overhead) documented separately from measured quantities (actual file size, actual blob size). No double-counting of shared storage.

## 5. Publication

- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2/` (logs, `SHA256SUMS`).
- **Working record:** this document.
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md` (append-only).
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** prototype feasibility established; NOT production qualification; NOT self-accepted. **STOP for independent review.**
