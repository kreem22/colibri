# E3B1C-F03C2-R3 — Scoped Prototype Closure

**Assignment:** E3B1C-F03C2-R3 — Scoped Prototype Closure.
**Authorized review baseline:** `e31bb34009b7f3983e923eeb026074f4788ab18e`.
**Implementation commit:** `4bfa79f55f2fb3e475a435f17e318448fd073e97`.
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
**Branch:** `review/C30E-F01-ownership`.
**Date (UTC):** 2026-12-21.

---

## 0. Continuity and baseline verification

`git worktree list` located the registered review worktree
(`/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review`).
Before modification: local review HEAD `e31bb340…`, actual `fork` remote review
ref `e31bb340…`, protected local/remote feature ref `0c6f18b4…` — all matched
their baselines; worktree clean; no upstream configured. The current
implementation revision `45da0f1a…` (R2) is the parent of the authorized review
baseline. Read for continuity: `docs/sessions/COLIBRI_SESSION_HANDOVER.md`
(E3B1C/F03C2/R2 entries), `docs/experiments/C30E_E3B1C_F03C2_R2_WORKING.md`,
`c/tests/test_e3b1c_f03c2_cross_process.c`, and the R2 evidence logs. No
baseline discrepancy was found; no unrelated changes were touched.

## 1. Authorized corrections A–D (implementation)

Only `c/tests/test_e3b1c_f03c2_cross_process.c` was modified. No production
component, architecture, exporter, receiver-acceptance contract, campaign,
ledger or protected path changed.

- **A — Completion observation.** The producer no longer asserts supervisor
  completion observation. The supervisor now obtains and validates the
  completion outcome (producer exit status plus artifact header verification)
  via `validate_completion_outcome()` and derives the `completion_observed`
  argument from it. New discriminating control `completion_validation_gating`.
- **B — Resource accounting.** Normal controls declare the ACTUAL receiver-owned
  allocation (`owned_copy_bytes=2144`, the artifact size) instead of `0`; the
  receiver verdict prints `owned_copy_bytes`. The aggregate-ceiling control
  remains a SYNTHETIC accounting-only negative control at `67108865` (64 MiB + 1).
  The single 64 MiB ceiling is preserved.
- **C — Logical-record preservation.** `verify_reference_records()` compares
  decoded event records at the receiving boundary against a KNOWN SYNTHETIC
  REFERENCE (family and task-state sequence `{CREATED, BEGIN, END}` plus count),
  not merely declared-length equality. New refusal code 15 and discriminating
  control `record_content_mismatch_refusal` (tampered record with re-signed
  checksum, detected only by content comparison).
- **D — Terminology.** Control 3 renamed `attempt_mismatch_refusal`; attempt
  binding is distinguished from authenticated producer provenance, which is NOT
  introduced and remains NOT QUALIFIED.

Full mapping: `docs/experiments/C30E_E3B1C_F03C2_R3_RECONCILIATION.md`.

## 2. Qualification (post-commit, bound to exact SHA)

Implementation was committed before qualification. Sources were taken from
`git archive 4bfa79f55f2fb3e475a435f17e318448fd073e97` extracted to a clean temp
directory; the test source SHA-256 is
`bd1675a7d8edfcac7290b6cba7a8f8a259596c97761531599207d3afbecde57d`.

- Build: Apple clang 21.0.0 (clang-2100.4.1.1), `arm64-apple-darwin27.2.0`;
  `-std=c11 -O1 -DC30E_CCTV_ENABLED=1 -Ic`; fail-fast adds
  `-fsanitize=address,undefined -fno-sanitize-recover=all`; `-lpthread`.
  Six builds exited 0. Executable SHA-256 values are recorded in
  `evidence/C30E_E3B1C_F03C2_R3/executable_sha256.txt` and `qualification_record.md`.
- Execution: six commands (normal + fail-fast for fixture, transfer regression,
  exporter regression) all exited 0; exact commands are the first line of each
  log and are reproduced by `evidence/C30E_E3B1C_F03C2_R3/qualification_script.sh`.
- Outcomes: fixture 10/10 PASS (eight retained obligations + two new
  discriminating controls), transfer regression 21/21 PASS, exporter regression
  8/8 PASS — in BOTH normal and fail-fast configurations. Zero sanitizer reports.

Actual measurements, modeled quantities and unverified claims are separated in
`evidence/C30E_E3B1C_F03C2_R3/qualification_record.md`.

## 3. Publication

- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2_R3/` (logs, exit
  statuses, qualification record, `SHA256SUMS`).
- **Working record:** this document.
- **Requirement-to-evidence reconciliation:**
  `docs/experiments/C30E_E3B1C_F03C2_R3_RECONCILIATION.md`.
- **Handover append:** append-only entry in
  `docs/sessions/COLIBRI_SESSION_HANDOVER.md`.
- **Evidence publication commit:** separate commit after the implementation
  commit (post-commit qualification).

## 4. Boundaries and disposition

No production component modifications; no unrelated process interaction; no
debugger sessions or external process inspection; no native signals or forced
termination; no deliberately hanging fixtures; no privilege changes; no model
launches or Metal dispatch; no production authority issuance; no feature merge;
no campaign or ledger modification; no research archive/workspace cleanup.

Prototype feasibility established for the bounded, cooperative, synthetic
cross-process fixture. NOT authenticated provenance (remains NOT QUALIFIED),
NOT production lifecycle qualification, NOT production integration, NOT campaign
recovery, NOT general-purpose transport. R3 campaign remains STOPPED (one
attempt consumed, three remaining). This is not self-accepted.
**STOP for independent review.**
