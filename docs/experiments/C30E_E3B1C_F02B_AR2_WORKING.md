# E3B1C-F02B-AR2 — Deterministic Authority Invariant Closure

**Assignment:** E3B1C-F02B-AR2 — Deterministic Authority Invariant Closure.  
**Authorized baseline:** `48a40f728362514e793354e59b3f23ca3c88deb8`.  
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.  
**Branch:** `review/C30E-F01-ownership`.  
**Date (UTC):** 2026-12-22.

---

## 1. Continuity and baseline verification (before modification)

| Fact | Value | Status |
|---|---|---|
| Registered review worktree | `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review` | present in `git worktree list` |
| Local HEAD | `48a40f728362514e793354e59b3f23ca3c88deb8` | == authorized baseline |
| Local branch | `review/C30E-F01-ownership` | == assigned branch |
| Actual remote review ref | `fork` → `refs/heads/review/C30E-F01-ownership` = `48a40f72…` | == local HEAD |
| Protected local branch | `feature-C30E-CCTV` = `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5` | == protected baseline |
| Actual remote protected ref | `fork` → `refs/heads/feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Worktree cleanliness | `git status --porcelain=v2 --untracked-files=all` → empty | clean before modification |
| AR1 evidence | `docs/experiments/evidence/C30E_E3B1C_F02B_AR1/` (6 checksums) | all six SHA-256 values re-verified against working tree; preserved unmodified |

Read for continuity (only the authorized scope): the AR1 gateway
(`deterministic_gateway/__init__.py`), AR1 safety guard
(`c/tests/e3b1c_f02b_ar1_safety_guard.py`), AR1 controls
(`c/tests/e3b1c_f02b_ar1_controls.py`), AR1 working record
(`C30E_E3B1C_F02B_AR1_WORKING.md`), the accepted F02AR1 contract
(`C30E_E3B1C_F02AR1_WORKING.md`, §F03 enforceable boundary and §F04 safe
experiment resolution), AR1 evidence and the session handover.

The existing Case H was **not executed** at any point (it contained the
forbidden `os.kill(1, 9)` operation).

## 2. Corrections (F01–F04)

### F01 — Creation authority binding

`IdentityRegistry.register()` previously validated only that the receipt
existed in the issuance log; it did not bind the receipt to the supplied
identity. It now requires exact correspondence between the issued receipt,
the authoritative creation record and the supplied identity handle:
`receipt.identity_token == identity.token` **and**
`receipt.sequence == identity.generation`. A genuine receipt presented for
another identity token or another generation is rejected with `ValueError`.

### F02 — Authority lifecycle

One consistent authority invariant is implemented in a single place,
`IdentityRegistry.authority_decision(identity)`, and consumed by every
gateway request (no independent symptom-specific conditions):

1. a record exists for the supplied token;
2. the record handle equals the supplied handle exactly (token AND
   generation) — requests validate the complete identity handle;
3. the record state is `BOUND` — stale/replaced/ambiguous/unknown refused
   (ambiguity and observation loss remain fail-closed);
4. the record carries a receipt;
5. the receipt is valid in the authoritative issuance log;
6. the receipt is bound to the exact supplied identity handle.

Lifecycle consequences, enforced at the write paths:

- **Receipt replay cannot restore revoked authority:** re-registering a
  non-`BOUND` identity is refused even with a genuine receipt.
- **Replacement invalidates the previous identity:** `IdentityRegistry.
  replace()` marks the old record `REPLACED` and registers the new
  identity/receipt atomically; the old identity can no longer be signalled
  and its receipt cannot be replayed.
- **Public lookup cannot mutate internal authority:** `IdentityRegistry.
  get()` returns a defensive copy.
- **Duplicate registration cannot erase revocation:** re-registration of a
  revoked identity is refused; idempotent re-registration of the same
  bound identity+receipt is a no-op; a different receipt for a bound
  identity is refused.

### F03 — Safe test enforcement

- The Case H operation `os.kill(1, 9)` is **removed**. No control attempts
  a real signal using a system PID, an invented numeric PID or any
  unrelated target.
- The independent guard is installed and verified (`verify_installation`,
  identity check, nothing called) **before** the qualification gateway
  module is loaded; the controls module raises `SystemExit` if the
  fail-closed precondition is not met.
- Bypass attempts are exercised **exclusively against inert
  recording/denying substitutes**: each substitute records a bounded,
  non-sensitive attempt summary and raises `ForbiddenOperationError`; the
  original primitive is never called, so no real process is exposed to the
  operation even if the mechanism under test is defective.
- Guard installation, coverage (all twelve forbidden symbols) and refusal
  are verified; the guard is removed only after all guarded code has
  executed, and restoration is verified (`guard_restored: true`).
- The guard docstring states honestly that Python monkey-patching is **not
  a general security sandbox**; the guarantee is limited to the listed
  forbidden operations when installed and verified before guarded code
  runs.

### F04 — Verification completeness

The existing eight control families were strengthened **in place** (no
second redundant suite):

| Family | AR1 | AR2 strengthening |
|---|---|---|
| A | unknown identity refused | + terminate refusal, `qualified=False` assertion |
| B | fabricated receipt rejected | + genuine receipt for **wrong identity**, genuine receipt for **wrong generation**, mismatched-handle request refused |
| C | discovery-only refused | + discovered **token with guessed generation** refused (complete-handle validation) |
| D | stale refused | + **receipt replay after revocation** refused, **actual simulated replacement** invalidates previous identity, old receipt replay after replacement refused |
| E | ambiguous refused | + **mutation attempts against returned authority records** cannot mutate internal authority |
| F | valid synthetic ownership | **preserved** (signal + terminate accepted, qualified) |
| G | backend denial | + **backend exception** remains unqualified (no propagation), **backend override attempt** cannot override a negative gateway decision |
| H | real `os.kill(1,9)` + real `Popen` attempt | **rewritten**: guard installation/coverage/refusal verified via inert substitutes; defective stand-in bypass refused; **zero real signals** |

A backend response can never override a negative gateway authority
decision (the negative path returns the gateway decision without consulting
the backend result), and unknown or exceptional outcomes remain
unqualified (`accepted=False`, `qualified=False`).

## 3. Publication and verification

- **Implementation revision (tested):** `d1c507c859d59a2c82774bb4e3b2bf7651a4e9bc`
  (commit `E3B1C-F02B-AR2: close F01-F04 …`). The corrected deterministic
  controls were executed **only from this committed tree** (worktree clean
  at execution; tracked state == committed state).
- **Results:** all eight control families PASS (8/8), exit code 0.
  Evidence: `docs/experiments/evidence/C30E_E3B1C_F02B_AR2/qualification_controls.json`.
- **Mutation verification (discrimination evidence, scratch copies only,
  not published as controls):** removing the F01 binding check → control B
  fails; allowing replay to restore revoked authority → control D fails;
  allowing a backend response to override a negative decision → the
  refusal-asserting controls (A, B, C, D, E, G) fail; making the guard
  substitute non-refusing → control H fails. The suite detects each
  targeted defect class.
- **Checksums:** `docs/experiments/evidence/C30E_E3B1C_F02B_AR2/SHA256SUMS`
  (generated after the evidence publication commit's file set was final).
- **Evidence publication commit:** separate commit containing the AR2
  evidence, this working record and the handover append, establishing
  post-commit qualification (results were produced from the implementation
  commit before the evidence commit existed).
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md`
  (append-only; AR1 and all historical entries preserved).

### Actual verified remote HEADs

After commit and push, verified via `git ls-remote fork`:

- `refs/heads/review/C30E-F01-ownership` = (reported in the handover entry
  and final session report; must equal the local evidence-publication HEAD)
- `refs/heads/feature-C30E-CCTV` = `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`
  (protected feature HEAD, unchanged)

## 4. Boundaries observed

- No live fixtures; no real process creation or real process signals by
  qualification controls; no debugger sessions; no model launches.
- No production lifecycle modification; no campaign recovery, regeneration
  or ledger changes; no feature merge or advance.
- AR1 evidence (`C30E_E3B1C_F02B_AR1/`) and all historical controls
  preserved unmodified.
- Only the existing review branch was committed and pushed.
- R3 remains STOPPED (one attempt consumed, three remaining).
- Protected feature HEAD `0c6f18b4…` preserved.

## 5. Disposition

F01–F04 are closed at the mechanism level within the deterministic
qualification scope. This does **not** qualify the production process
lifecycle and is **not** self-accepted. The architecture remains
`CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for
independent review.**