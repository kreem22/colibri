# E3B1C-F03A — Debugger-Free Cooperative Evidence Export Prototype

**Assignment:** E3B1C-F03A — Debugger-Free Cooperative Evidence Export Prototype.  
**Authorized review baseline:** `997a6608d28aef3529bb9c1a240665cdc4f6dccc`.  
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.  
**Branch:** `review/C30E-F01-ownership`.  
**Date (UTC):** 2026-12-22.

---

## 0. Decision context

The independent architectural decision recorded in `C30E_E3B1C_F02B_B_WORKING.md`
(`REQUIRED_AUTHORITY_UNAVAILABLE`) blocks the debugger-dependent observation
route: complete descendant lifecycle authority is not established on the
installed host. Per that decision, LLDB process-ownership investigation is
**not** continued. This assignment instead investigates **cooperative export
of the existing finalized CCTV evidence without a debugger**.

## 1. Continuity (verified before modification)

| Fact | Value | Status |
|---|---|---|
| Registered review worktree | `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review` | present in `git worktree list` |
| Local HEAD | `997a6608d28aef3529bb9c1a240665cdc4f6dccc` | == authorized baseline |
| Local branch | `review/C30E-F01-ownership` | == assigned branch |
| Actual remote review ref | `fork` → `refs/heads/review/C30E-F01-ownership` = `997a6608…` | == local HEAD |
| Protected local branch | `feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Actual remote protected ref | `fork` → `refs/heads/feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Worktree cleanliness | clean before modification | no foreign state touched |

Read for continuity (authorized scope only): the F02B-B feasibility record;
`c/c30e_cctv_capture.h`, `c/c30e_cctv_capture.c` (evidence assembly, finalize
and release boundary), `c/tests/m5b_lldb.py` (the blocked debugger extraction
path), `c/tests/c30e_cctv_fresh_reader.py` (historical reader / frozen-validator
wrapper boundary), `c/tests/test_e3b1br2_observation_fixture.c` (accepted
genuine-capture fixture and release-boundary order), and the existing validator
boundary (`c/c30e_cctv_validator.h`, `c/tests/validate_c30e_cctv_fresh.c`).

## 2. Objective and result

**Question.** Can the existing finalized `c30e_cctv_evidence` object be exported
**cooperatively** at its existing release boundary, without a debugger?

**Result.** Yes — established at the prototype level. A minimal test-side
prototype consumes genuine finalized evidence from the unmodified
recorder/capture implementation and copies the approved pointer-free logical
records into caller-provided bounded storage at the existing release boundary
(immediately before `c30e_cctv_capture_evidence_release`). No new recorder; no
modification to the accepted capture implementation, schema, production engine,
frozen validator, historical reader or debugger extraction path.

### Files added (test-side only)

| File | Purpose |
|---|---|
| `c/tests/c30e_cctv_cooperative_export.h` | Prototype interface, bounds, honest limits. |
| `c/tests/c30e_cctv_cooperative_export.c` | Minimal cooperative export implementation. |
| `c/tests/test_e3b1c_f03a_cooperative_export.c` | Eight focused bounded deterministic controls. |

## 3. Evidence transfer (what is and is not exported)

Exported — approved pointer-free evidence only:

- run **manifest** (`c30e_cctv_run_manifest`, value copy);
- **final statistics** (`c30e_cctv_stats`, value copy);
- **scope** (`c30e_cctv_capture_scope`, value copy);
- **event records** (`event_count` × 512-byte records, copied individually);
- required **explicit scalar metadata** (quality/loss/cleanup facts, emission
  and allocation counters, identity bindings: capture_id, snapshot_run_id,
  request_sequence, forward_id, task_id).

Never exported:

- the pointer-containing `c30e_cctv_evidence` structure is **never** serialized
  as a whole; only its pointer-free value members and the separately allocated
  event records are copied;
- no process addresses, no unrestricted memory dumps, no prompt data, no
  completion data, no private paths.

Genuine capture facts are preserved verbatim — quality failures, emission loss,
abandonment, overflow and cleanup conditions — and completeness/success is
never fabricated. The prototype uses an explicitly distinct cooperative-
prototype evidence role/version (`c30e-f03a-cooperative-prototype-v1`, role 1,
magic `C30ECP01`) and makes **no** debugger-extraction, zero-inferior-write or
debugger-host-timing claim.

## 4. Resource and execution boundaries

Accepted capture limits preserved and accounted:

- **965-event bound** (805 lifecycle + 160 GPU allocation plan; the same
  implausible-count bound the accepted extraction mechanism uses) — enforced by
  `C30E_COOP_MAX_EVENTS`;
- **512-byte event records** (`C30E_CCTV_MAX_EVENT_SIZE`, compile-time asserted);
- **16 commands per eligible forward** and the **two-forward limit** are enforced
  by the accepted capture implementation; the prototype does not alter them and
  its 965-event bound covers the full planned allocation;
- **single producer** per ring is an accepted capture property;
- **64 MiB single aggregate ceiling**: the prototype exposes its exact required
  transfer storage (`c30e_coop_export_required_bytes`) so the additional
  transfer storage is accounted against the ceiling. Observed: a 3-event capture
  requires 2064 bytes; aggregate (recorder bound + transfer) = 1,583,776 bytes
  ≤ 64 MiB.

All size arithmetic is checked (no overflow/wraparound); all writes are bounded
by the pre-validated caller capacity; the blob is written only after every
validation and the capacity check succeed, so a failure can never publish a
partial successful blob (all-or-nothing: any non-OK status sets `written = 0`).

The prototype adds **no** background workers, subprocesses, debugger sessions or
unbounded I/O to the transfer path; it is pure in-memory bounded computation.

## 5. Qualification (bounded deterministic component controls)

Eight controls, run from the committed implementation tree
(`0438d144f62212dee6e82dadf641915107bad68d`), all PASS, exit 0:

| # | Control | Covers |
|---|---|---|
| 1 | genuine capture + finalize + export | genuine evidence consumed; successful finalization; transfer storage within ceiling |
| 2 | exact preservation | exported manifest/stats/scope/event records/scalars byte-exact vs evidence |
| 3 | observer-OFF | OFF tier → DISABLED, no evidence; export refuses, publishes nothing |
| 4 | capacity boundary + overflow | R−1 refused (buffer untouched), R and R+128 succeed; 966 refused; malformed refused |
| 5 | missing/invalid evidence | NULL / wrong version / no final snapshot / zero capacity all refused, written=0 |
| 6 | no partial success | every failure path: written=0, buffer untouched, no magic published |
| 7 | ownership + release | export const/non-retaining; independent copies; accepted release order clean |
| 8 | frozen-validator compatibility | frozen validator public API accepts exported records structurally |

The frozen validator (`c/c30e_cctv_validator.c`, unmodified) is exercised
through its public API with a conservative profile. Observed: API `OK`,
classification `INDETERMINATE`, completeness `0`, 11 non-structural findings,
**zero structural findings**. This demonstrates **shared logical-record
compatibility** (the exported records are structurally acceptable to the frozen
validator) and is explicitly **distinct from complete extraction qualification**
— no completeness, provenance or debugger-host timing claim is made or
established.

Execution safety: the controls are a single self-contained bounded executable;
no subprocesses, no debugger sessions, no process signals, no hang injection, no
forced termination, no numeric-PID operations, no model launches, no Metal
dispatch. The genuine recorder/capture runs in-process in memory. Safe execution
was established, so the compiled prototype was run; the unresolved boundary is
recorded in §6 (production integration and its qualifications remain pending).

## 6. Production integration recommendation (NOT implemented)

**Smallest future integration point.** The cooperative export already sits at
the existing release boundary — the same point where the blocked debugger route
took its read-only dump (immediately before `c30e_cctv_capture_evidence_release`
in the production teardown path). The smallest integration is to have the
**supervisor** provision a **bounded shared buffer** (an mmap'd anonymous shared
region, or an inherited fixed-capacity descriptor/memfd) **before** the
supervised process reaches the release boundary, and at that boundary call
`c30e_coop_export_finalize_evidence(evidence, &storage)` where `storage` is that
supervisor-provisioned bounded buffer. The engine is given **no arbitrary output
path** — the transfer target is caller-provided bounded storage exactly as the
prototype requires — keeping the transfer bounded, supervisor-accounted and free
of engine-side I/O policy. An inherited descriptor variant passes only the
capacity/handle through the existing controlled launch channel.

**New qualification required before any production integration (none of these is
implemented or qualified here):**

1. **Direct-child birth-bound authority.** The cooperative transfer runs inside
   the supervised process. To trust the exporter is the genuine supervised
   inferior, the transfer endpoint must be bound to birth-bound authority over
   the **direct child** — the one positive bounded result from F02B-B
   (cooperative `TASK_AUDIT_TOKEN` self-report over a creation-time pipe). The
   shared buffer/descriptor must be provisioned only to the birth-bound direct
   child, and the supervisor must verify the writer's identity against the
   creation-time token before accepting the blob. Debugger-created descendants
   remain outside our signalling/transfer authority.
2. **Transfer integrity and attempt provenance.** The blob needs an integrity
   seal (checksum over the exported sections) and per-attempt provenance binding
   (capture_id / request identity / attempt nonce) so the supervisor can
   attribute the blob to a specific supervised attempt and detect truncation,
   corruption or substitution. The prototype exports content but does not seal
   provenance.
3. **Crash / incomplete transfer refusal.** The supervisor must refuse to
   qualify a blob whose `written` length is short, whose sections are
   incomplete, or whose process crashed mid-transfer. The all-or-nothing
   `written` marker is the in-process guarantee; the cross-process guarantee
   (supervisor observes a complete sealed blob or nothing, including inferior
   death before/during export) is new qualification.
4. **Added memory and timing interference.** The cooperative export adds bounded
   transfer storage (≈2 KiB for a 3-event capture; worst case < 1 MiB for 965
   events) and an in-process copy at the release boundary. The added memory and
   the memcpy timing (up to 965 × 512 bytes before release) must be qualified as
   within the aggregate 64 MiB ceiling and as **not** perturbing the
   release-boundary timing semantics. The prototype accounts for storage but
   does not qualify timing interference.
5. **New executable identity and authorization binding.** If the cooperative
   export is compiled into a production executable, that executable's identity
   must be bound to the authorization permitting the transfer (code signature /
   build provenance / launch authorization) so the release-boundary export
   cannot be exercised by an unauthorized executable. The prototype is
   test-side only.

## 7. Publication and verification

- **Implementation revision (tested):** `0438d144f62212dee6e82dadf641915107bad68d`.
  The qualified controls were executed **only from this committed tree** (worktree
  clean at execution).
- **Results:** 8/8 PASS, exit 0. Evidence:
  `docs/experiments/evidence/C30E_E3B1C_F03A/cooperative_export_controls.log` and
  `cooperative_export_verdict.json`.
- **Checksums:** `docs/experiments/evidence/C30E_E3B1C_F03A/SHA256SUMS`.
- **Evidence publication:** separate commit after the implementation commit,
  establishing post-commit qualification.
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md`
  (append-only; all historical entries preserved).

### Actual verified remote HEADs

After commit and push, verified via `git ls-remote fork` (reported in the
handover entry and the final session report; must equal the local
evidence-publication HEAD):

- `refs/heads/review/C30E-F01-ownership` = (local evidence-publication HEAD)
- `refs/heads/feature-C30E-CCTV` = `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`
  (protected feature HEAD, unchanged)

## 8. Boundaries observed

- No actual model launches; no Metal dispatch; no debugger sessions; no
  privilege changes; no production source changes; no production authority
  issuance.
- No R3 recovery, migration or ledger changes; no campaign regeneration or
  budget changes; no feature merge, optimization, E4, E5 or C31.
- The accepted capture implementation, schema, production engine, frozen
  validator, historical reader and debugger extraction path are unmodified
  (verified: `git diff` over those paths is empty).
- R3 remains STOPPED (one attempt consumed, three remaining).
- Protected feature HEAD `0c6f18b4…` preserved.

## 9. Disposition

Cooperative export of the existing finalized CCTV evidence at the release
boundary is **established at the prototype level** with shared logical-record
compatibility demonstrated against the frozen validator. This is **not**
production integration, **not** complete extraction qualification, and **not**
self-accepted. The architecture remains
`CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for independent
review.**