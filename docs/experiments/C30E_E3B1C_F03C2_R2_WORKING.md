# E3B1C-F03C2-R2 — Qualification Reconciliation

**Assignment:** E3B1C-F03C2-R2 — Qualification Reconciliation.
**Authorized review baseline:** `703fc9e4bf9d0165ca007d907c1f2a1898f3becd`.
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
**Branch:** `review/C30E-F01-ownership`.
**Date (UTC):** 2026-12-22.

---

## 0. Context

Independent review identified discrepancies between the R1 completion report and committed implementation. This assignment reconciles every R1 requirement against actual implementation and closes confirmed residuals. No architecture redesign.

## 1. Requirement reconciliation

| Requirement | Implementation location | Actual behavior | Control | Expected result | Discrepancy |
|---|---|---|---|---|---|
| Build/execution identity | `spawn_role`, `main` | Supervisor invokes producer/receiver via `execl` with explicit executable path; executable SHA-256 recorded | All controls | Executable path explicit | R1 used hardcoded `/tmp` path — FIXED |
| Verified normal completion observation | `control_normal`, receiver verdict | Supervisor waits for producer exit 0, passes completion_observed=1; receiver validates accepted + integrity + attempt_binding + abi + export_success + completion_observed | Control 1 | accepted=1, all facts distinct | R1 did not validate completion-observation outcomes — FIXED |
| Aggregate resource-ceiling accounting | `control_aggregate`, receiver accept path | Receiver-owned copies (64 MiB + 1) breach ceiling → aggregate_exceeded refusal | Control 5 | exit 14 | R1 only tested insufficient capacity — FIXED |
| Receiver provisioning bounds | `role_receiver` | File size validated against 64 MiB ceiling BEFORE malloc | All receiver controls | Refusal if size exceeds ceiling | R1 validated after malloc — FIXED |
| Logical-record preservation at receiving boundary | `role_receiver` | Receiver verifies blob size matches file size after acceptance | Control 8 | accepted + blob size match | R1 verified only at producer — FIXED |
| Normal cleanup outcomes | `verify_cleanup` | Supervisor verifies temp file and directory removed after each control | All controls | Cleanup verified | R1 did not verify cleanup — FIXED |
| Misleading control names/verdict descriptions | `role_supervisor`, receiver printf | Controls renamed; verdict prints attempt_binding not provenance | All controls | Honest descriptions | R1 used "provenance" — FIXED |
| Attempt binding vs authenticated provenance | receiver printf, verdict | Attempt binding reported as attempt_binding; authenticated provenance NOT claimed | Control 3 | attempt_mismatch refusal | R1 conflated — FIXED |

## 2. Qualification provenance

- **Implementation SHA:** `45da0f1a7b3f3e7b44ad86608cccb8aa866c39ee` (committed before qualification).
- **Build configuration:** Apple clang 21.0.0, `arm64-apple-darwin27.2.0`; normal (`-O1`) and fail-fast ASan/UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`).
- **Executable checksums:** normal `b5a4b263587e9e11a104bdba41dc389087d9d7a8c5422fcfc2fba1eab696cc32`; ASan+UBSan `f11bcf83f65e1b6db8d064bda21d45c3952e6cf2467bb2730ae31112ed5ad9f9`.
- **Actual execution commands:** `/tmp/f03c2-r2-normal supervisor /tmp/f03c2-r2-normal` and `/tmp/f03c2-r2-asan supervisor /tmp/f03c2-r2-asan` (from `git archive 45da0f1a…` extracted to clean temp directory).
- **Individual control outcomes:** 8/8 PASS under normal AND fail-fast ASan+UBSan, exit 0, zero sanitizer reports.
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
| Logical record preservation | ESTABLISHED | Control 8: accepted + receiver-side blob size match |

## 4. Publication

- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2_R2/` (logs, `SHA256SUMS`).
- **Working record:** this document.
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md` (append-only).
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** prototype feasibility established; NOT production qualification; NOT self-accepted. **STOP for independent review.**
