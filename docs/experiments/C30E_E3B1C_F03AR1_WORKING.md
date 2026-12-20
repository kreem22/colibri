# E3B1C-F03AR1 — Cooperative Export Boundary Closure

**Assignment:** E3B1C-F03AR1 — Cooperative Export Boundary Closure.  
**Authorized review baseline:** `daa9a947fc31d9bfb8099065635359300900764e`.  
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.  
**Branch:** `review/C30E-F01-ownership`.  
**Date (UTC):** 2026-12-22.

---

## 0. Context

Independent review verified the F03A publication (all seven checksums,
protected-branch preservation) and accepted the cooperative export concept at
the **prototype feasibility level**. This assignment closes the component
boundary defects identified before any cross-process transport implementation.
Only the cooperative prototype and its focused controls are modified; the
accepted capture, observer, schema, production engine, frozen validator,
historical reader, debugger path and previous evidence are preserved
unmodified (verified: `git diff` over those paths is empty).

## 1. Continuity (verified before modification)

| Fact | Value | Status |
|---|---|---|
| Registered review worktree | `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review` | present in `git worktree list` |
| Local HEAD | `daa9a947fc31d9bfb8099065635359300900764e` | == authorized baseline |
| Local branch | `review/C30E-F01-ownership` | == assigned branch |
| Actual remote review ref | `fork` → `refs/heads/review/C30E-F01-ownership` = `daa9a947…` | == local HEAD |
| Protected local branch | `feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Actual remote protected ref | `fork` → `refs/heads/feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Worktree cleanliness | clean before modification | no foreign state touched |

## 2. Defects closed

### F01 — Aggregate allocation enforcement

The exporter checked destination capacity but did not enforce the single 64 MiB
aggregate ceiling. Independent reproduction: existing allocation bound = 64 MiB,
additional transfer = 528 bytes, export incorrectly returned OK.

**Fix.** Before any destination write, the exporter now enforces checked
aggregate allocation accounting:

```
aggregate_allocation_bound + total_size  <=  C30E_COOP_AGGREGATE_CEILING_BYTES (64 MiB)
```

using checked addition (overflow is detected, never wrapped). The accounting
uses the **full provisioned transfer storage** — the complete blob (header +
scalars + manifest + stats + scope + all event records = `layout.total_size`),
not merely the bytes eventually written. A breach or overflow is refused with
`C30E_COOP_EXPORT_AGGREGATE_EXCEEDED` and publishes nothing (`written = 0`).

**Controls.** Exact ceiling (bound + transfer == 64 MiB → allowed), ceiling
breach (bound = 64 MiB with any transfer > 0 → refused; the independent repro),
and arithmetic overflow (bound near `UINT64_MAX` → refused, no wraparound).

### F02 — Source extent and evidence consistency

The exporter accepted `event_count` without reconciling it against
`events_drained` and `sink_allocation_bytes`. Independent reproduction:
`event_count = 2`, `events_drained = 1`, recorded sink extent = 512 bytes,
export incorrectly returned OK (the independent test used sufficient real
backing storage to avoid an actual out-of-bounds read).

**Fix.** Before copying any event record, the exporter establishes
source-grounded extent and consistency checks derived from the accepted capture
implementation:

- In genuine finalize, `ev->events_drained = ctx->sink.count` **and**
  `ev->event_count = ctx->sink.count`, so `event_count == events_drained` is a
  source-grounded invariant.
- The sink event array is `calloc(sink_capacity, sizeof(c30e_cctv_event))` with
  `sink_allocation_bytes = sink_capacity * sizeof(c30e_cctv_event)`, so the
  recorded extent always backs every drained record:
  `event_count * sizeof(c30e_cctv_event) <= sink_allocation_bytes`.
- These relationships hold under loss conditions (overflow/discard change
  stats, not the `sink.count` identity or the allocated extent).

A claimed `event_count` exceeding `events_drained`, or a recorded sink extent
too small to back `event_count` records, is refused with
`C30E_COOP_EXPORT_EVIDENCE_INCONSISTENT` before any event record is copied.

The prototype **asserts the actual `sizeof(c30e_cctv_event)`** (compile-time
`_Static_assert`), not only the maximum event-size constant.

**Honest boundary.** The header documents the trusted-C-caller preconditions:
valid memory (`evidence->events` points to a live array of at least
`event_count` records), lifetime (valid and unmodified for the whole call), and
non-overlap (destination does not overlap inputs). The metadata reconciliation
is a **source-grounded consistency guard, NOT a proof that an arbitrary C
pointer is valid** — metadata checks cannot validate arbitrary pointers; a
caller that lies about both the count and the recorded extent is outside the
trusted-caller contract. Negative controls use **safely allocated synthetic
inputs**; no deliberately invalid pointer access is performed.

### F03 — Alignment-safe validator qualification

The control cast the exported manifest (offset 212) and statistics (offset 332)
locations to typed pointers; both require alignment 8 and `212 % 8 == 4`,
`332 % 8 == 4` — unaligned typed access (UB; flagged by UBSan).

**Fix.** The control now decodes into properly aligned local structures with
bounded `memcpy`; the frozen validator is unchanged and the cooperative wire
format is preserved. The validator receives the **actual exported snapshot
identity** (the decoded manifest run id, cross-checked against the exported
`snapshot_run_id`), not an identity substituted from another record.

**Strengthened preservation.** Exact-preservation verification now covers **all**
exported scalar metadata (every field of the 148-byte scalar block), including
**non-zero quality and loss facts** (a safely allocated synthetic evidence with
every quality/loss flag set is exported and verified verbatim).

## 3. Qualification

The eight original control families are preserved; focused negative subcases
were added for F01–F03.

| Build | Result |
|---|---|
| Normal (`clang -std=c11 -O1 -Wall -Wextra -DC30E_CCTV_ENABLED=1`) | 8/8 PASS, exit 0, no warnings |
| ASan+UBSan fail-fast (`-fsanitize=address,undefined -fno-sanitize-recover=all -g -O1`) | 8/8 PASS, exit 0, **zero sanitizer reports** |

The UBSan alignment sanitizer was independently probed (a misaligned typed
access at offset 4 for an 8-aligned type is flagged), confirming the sanitizer
configuration is active and that the F03 defect class is detectable; the fixed
memcpy-decode path is clean under the same sanitizer.

Observed F01/F02/F03 outcomes: aggregate exact-ceiling `ok`, breach
`aggregate_exceeded`, overflow `aggregate_exceeded`; count-mismatch and
extent-insufficient `evidence_inconsistent`; validator API `OK`, classification
`INDETERMINATE`, completeness `0`, identity bound to the exported snapshot.

**Export success is distinguished from capture completeness.** The frozen
validator's classification stays `INDETERMINATE` with completeness `0`; the
prototype demonstrates shared logical-record compatibility only. **No claim** of
cross-process atomic publication, provenance qualification or production
integration is made.

Execution safety: single self-contained bounded executable; no subprocesses, no
debugger sessions, no process signals, no forced-termination tests, no
numeric-PID operations, no model launches, no Metal dispatch. The genuine
recorder/capture runs in-process in memory.

## 4. Publication and verification

- **Implementation revision (tested):** `fc764c8082ddaa83f11c75c4702711dff03ea492`.
  The corrected controls were executed **only from this committed tree** (worktree
  clean at execution), in both normal and ASan+UBSan fail-fast builds.
- **Results:** 8/8 PASS, exit 0 (normal and sanitizer). Evidence:
  `docs/experiments/evidence/C30E_E3B1C_F03AR1/cooperative_export_controls.log`
  and `cooperative_export_verdict.json`.
- **Checksums:** `docs/experiments/evidence/C30E_E3B1C_F03AR1/SHA256SUMS`.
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

## 5. Boundaries observed

- No debugger sessions; no actual model launches; no Metal dispatch; no forced
  termination tests or numeric-PID signals.
- No cross-process transfer implementation yet; no production authority
  issuance; no campaign recovery or ledger modifications; no feature merge.
- Accepted capture, observer, schema, production engine, frozen validator,
  historical reader, debugger path and previous evidence preserved unmodified.
- R3 remains STOPPED (one attempt consumed, three remaining).
- Protected feature HEAD `0c6f18b4…` preserved.

## 6. Disposition

The cooperative-export component boundary defects F01–F03 are closed at the
prototype level with normal and fail-fast ASan/UBSan qualification. This is
**not** cross-process transport implementation, **not** provenance qualification,
**not** production integration, and **not** self-accepted. The architecture
remains `CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for
independent review.**