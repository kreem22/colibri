# E3B1C-F03C2-R3 — requirement-to-evidence reconciliation

**Implementation under qualification:** `4bfa79f55f2fb3e475a435f17e318448fd073e97`
**Authorized review baseline:** `e31bb34009b7f3983e923eeb026074f4788ab18e`
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`

Each row maps an authorized correction A–D and a qualification obligation to the
exact implementation location, the observed behavior, the discriminating
control/evidence, and the resulting disposition. All evidence is bound to the
implementation SHA above.

## A — Completion observation

| Aspect | Record |
|---|---|
| Change | `role_producer` no longer sets `supervisor_completion_observed=1` (producer cannot assert supervisor observation); new supervisor helper `validate_completion_outcome()` obtains and validates producer exit status + artifact header (magic/version/role/attempt/producer_status/publication marker/total size vs actual file size) before completion is reported; normal controls derive the `completion_observed` argument from that validation. |
| Discriminating control | `completion_validation_gating` (control 9): a valid artifact exists but the supervisor obtains a failed outcome (`producer_rc=2`); `completion_outcome_validated=0`, receiver verdict `completion_observed=0`, refusal `completion_not_observed` (exit 12). |
| Evidence | `cross_process_normal.log`, `cross_process_asan.log`: `completion_outcome_validated=1` in the three validated normal controls, `=0 cause=producer_exit` in control 9; both `TOTAL 10 FAILURES 0`. |
| Disposition | ESTABLISHED: normal completion is reported only after the supervisor has obtained and validated the completion outcome. The failed-outcome case is a synthetic, modeled substitution (limitation retained). |

## B — Resource accounting

| Aspect | Record |
|---|---|
| Change | Normal controls (1, 7, 8) and controls 9/10 pass the ACTUAL receiver-owned allocation (the artifact size, printed as `owned_copy_bytes=2144`) instead of `0`; the aggregate-ceiling control remains a SYNTHETIC accounting-only negative control at `67108865` (64 MiB + 1). Receiver verdict now prints `owned_copy_bytes`. Single 64 MiB ceiling unchanged (`C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX`). Accept path still reconciles capture bound + provisioned storage + modeled overhead + owned copies before allocation/acceptance. |
| Discriminating control | `aggregate_ceiling_refusal` (control 5): synthetic `owned_copy_bytes=67108865` → `aggregate_exceeded` (exit 14); normal controls with actual allocation → accepted. |
| Evidence | `cross_process_normal.log`, `cross_process_asan.log`: normal/actual `owned_copy_bytes=2144` vs synthetic `owned_copy_bytes=67108865` with distinct refusals; both `TOTAL 10 FAILURES 0`. |
| Disposition | ESTABLISHED: actual allocation accounting distinguished from synthetic accounting-only negative control; 64 MiB aggregate ceiling preserved. |

## C — Logical-record preservation

| Aspect | Record |
|---|---|
| Change | `verify_reference_records()` at the receiving boundary decodes event records from the blob (alignment-safe `memcpy`) and compares event family and task-state sequence against a KNOWN SYNTHETIC REFERENCE `{CREATED, BEGIN, END}` plus the observed event count — content equality, not merely declared-length equality. New refusal code 15. |
| Discriminating control | `record_content_mismatch_refusal` (control 10): one event's `task_state` is altered and the integrity checksum is re-signed so lengths, sections and checksum still pass; only content comparison detects it → receiver prints `logical-record content mismatch at receiving boundary`, exit 15. |
| Evidence | `cross_process_normal.log`, `cross_process_asan.log`: control 8 accepted with content check active; control 10 refused with the content-mismatch line; both `TOTAL 10 FAILURES 0`. Producer-side source-vs-blob event `memcmp` retained. |
| Disposition | ESTABLISHED: logical-record content preservation verified at the receiving boundary against known synthetic reference records. |

## D — Verdict and control terminology

| Aspect | Record |
|---|---|
| Change | Control 3 renamed `unavailable_provenance_refusal` → `attempt_mismatch_refusal` (`control_attempt_binding`); comments/header state attempt binding explicitly and that authenticated producer provenance is NOT introduced / NOT QUALIFIED. Receiver verdict already reports `attempt_binding`, not provenance. No authenticated-provenance infrastructure added. |
| Discriminating control | `attempt_mismatch_refusal` (control 3): wrong `attempt_id` → `attempt_mismatch` (exit 11). |
| Evidence | `cross_process_normal.log`, `cross_process_asan.log`: `CONTROL attempt_mismatch_refusal PASS` and receiver verdict `attempt_binding=0 ... reject=attempt_mismatch`. |
| Disposition | ESTABLISHED: attempt binding distinguished from authenticated producer provenance; authenticated provenance remains NOT QUALIFIED. |

## Qualification obligations preserved

| Obligation | Evidence | Result |
|---|---|---|
| Eight fixture-control obligations (A–D corrections applied) | `cross_process_normal.log`, `cross_process_asan.log` | 10/10 PASS each (eight retained + two new discriminating controls) |
| 21 transfer regression controls | `transfer_regression_normal.log`, `transfer_regression_asan.log` | 21/21 PASS each |
| 8 exporter regression controls | `exporter_regression_normal.log`, `exporter_regression_asan.log` | 8/8 PASS each |
| Post-commit qualification | `qualification_record.md` (git archive of implementation SHA) | bound to `4bfa79f55f2fb3e475a435f17e318448fd073e97` |

## Acceptance-scope boundary

Prototype feasibility only. Authenticated production provenance, production
lifecycle qualification, production integration, campaign recovery and
general-purpose transport infrastructure are outside this assignment and are
NOT claimed. R3 campaign remains STOPPED (one attempt consumed, three
remaining); no campaign, ledger, feature-merge or production change occurred.
