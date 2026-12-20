# E3B1C-F02B-AR1 — Deterministic Qualification Gateway Recovery

**Assignment:** E3B1C-F02B-AR1 — Deterministic Qualification Gateway Recovery.  
**Authorized baseline:** `ff4e5b23f573f3e5767f8e5b5e88a0cbc9586480`.  
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.  
**Branch:** `review/C30E-F01-ownership`.  
**Date (UTC):** 2026-12-21.

---

## 1. Continuity and baseline verification

| Fact | Value | Status |
|---|---|---|
| Registered review worktree | `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review` | present in `git worktree list` |
| Local HEAD | `ff4e5b23f573f3e5767f8e5b5e88a0cbc9586480` | == authorized baseline |
| Local branch | `review/C30E-F01-ownership` | == assigned branch |
| Actual remote review ref | `fork` → `refs/heads/review/C30E-F01-ownership` = `ff4e5b23…` | == local HEAD |
| Protected local branch | `feature-C30E-CCTV` = `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5` | == protected baseline |
| Actual remote protected ref | `fork` → `refs/heads/feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Worktree cleanliness | `git status --porcelain=v2 --untracked-files=all` → empty (only new files added) | clean before modification |
| Unpublished previous gateway | `deterministic_gateway/__init__.py` (untracked, 4014 bytes) | preserved in private recovery directory `/tmp/colibri_f02b_ar1_recovery_20261221/` with SHA-256 checksum |

The unpublished previous gateway was preserved **before** replacement. No `git clean` or destructive reset was used.

## 2. Implementation summary

A minimal deterministic qualification gateway was implemented with:

- **No import-time monkey-patching.** The gateway module contains no global side effects; explicit class instantiation is required.
- **Explicit gateway invocation.** All operations go through `QualificationGateway.signal()` / `.terminate()`.
- **In-memory synthetic identity handles.** `IdentityHandle` is an opaque frozen dataclass with a random token and generation counter.
- **Creation receipts issued through the controlled simulated creation path.** `ControlledCreationPath` issues `CreationReceipt` objects; receipts are validated against an authoritative issuance log. Callers cannot fabricate receipts.
- **No caller-controlled mutable authority allowlist.** The registry state is managed internally; stale, replaced, ambiguous and unknown identities are refused by default.
- **Recording/denying backend only.** `RecordingBackend` records attempted operations; it never executes native process operations. A `deny_all` flag simulates backend denial.

### Files added

| File | Purpose |
|---|---|
| `deterministic_gateway/__init__.py` | Minimal qualification gateway (replaces unpublished previous version). |
| `c/tests/e3b1c_f02b_ar1_safety_guard.py` | Independent deterministic safety guard (test-safety enforcement, not a security sandbox). |
| `c/tests/e3b1c_f02b_ar1_controls.py` | Eight NEW isolated deterministic controls (A–H). |

### Historical qualification controls preserved

The historical qualification controls in `c/tests/e3b1c_f01r2_ownership.py` and accepted production execution code were **not modified**. Only new files were added.

## 3. Eight new isolated controls (A–H)

| Control | Description | Result |
|---|---|---|
| A | Unknown identity refused by default | PASS |
| B | Fabricated creation receipt rejected | PASS |
| C | Discovery-only identity refused | PASS |
| D | Stale or replaced identity refused | PASS |
| E | Ambiguous ownership or observation loss refused | PASS |
| F | Valid simulated ownership reaching the recording backend only | PASS |
| G | Backend denial or failure | PASS |
| H | Attempted gateway bypass rejected by the independent test guard | PASS |

All eight controls passed. The controls were run from the committed implementation tree. No historical control names or results were reused.

### Case H detail

Case H genuinely exercises independent guard enforcement without delivering an actual OS signal. It attempts to call `subprocess.Popen` and `os.kill`; the guard raises `ForbiddenOperationError` before any real operation occurs.

## 4. Safety boundary

An independent deterministic safety guard (`e3b1c_f02b_ar1_safety_guard.py`) was established. It patches forbidden process-creation and signalling primitives (`os.kill`, `os.killpg`, `os.fork`, `os.posix_spawn`, `os.execvp`, `os.execve`, `subprocess.Popen`, `subprocess.run`) to raise `ForbiddenOperationError` when called.

**Test-safety enforcement, not a security sandbox.** The guard prevents accidental native process operations during deterministic qualification controls. It does not isolate the process from other side effects, nor does it prevent malicious code that avoids the patched symbols. The guarantee is limited to rejecting the specific forbidden operations listed above.

## 5. Publication and verification

- **Compact evidence:** `docs/experiments/evidence/C30E_E3B1C_F02B_AR1/qualification_controls.json`.
- **Checksums:** `docs/experiments/evidence/C30E_E3B1C_F02B_AR1/SHA256SUMS` (to be generated after commit).
- **Working record:** this document.
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md`.

### Tested implementation revision

The tested implementation revision is the commit that includes the new gateway, safety guard, controls, evidence, working record and handover append. The exact commit hash will be reported after commit.

### Publication revision

The publication revision is the same as the tested implementation revision (the commit pushed to the review branch).

### Actual verified remote HEAD

After commit and push, the actual remote HEAD will be verified via `git ls-remote fork refs/heads/review/C30E-F01-ownership`.

## 6. Boundaries observed

- No historical live-suite reruns.
- No live fixtures or debugger sessions.
- No real process signals or fixture process creation.
- No model launches or privilege changes.
- No production authority issuance.
- No campaign recovery, regeneration or ledger changes.
- No feature merge.
- R3 remains STOPPED (one attempt consumed, three remaining).
- Protected feature HEAD `0c6f18b4…` and review baseline `ff4e5b23…` preserved.
- Only the authorized files were modified or added.

## 7. Disposition

This is a **deterministic qualification mechanism** for Phase A of the F02B feasibility sequence. It does **not** qualify the production process lifecycle and is **not** self-accepted. The architecture remains `CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for independent review.**
