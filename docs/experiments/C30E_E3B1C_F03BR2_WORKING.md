# E3B1C-F03BR2 — Transfer Safety Invariant Closure

**Assignment:** E3B1C-F03BR2 — Transfer Safety Invariant Closure.
**Authorized review baseline:** `bf6642f177c21a9ec0d667237b91b267a1a3ec2f`.
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
**Branch:** `review/C30E-F01-ownership`.
**Date (UTC):** 2026-12-22.

---

## 0. Context

Independent source review identified four residuals in the F03BR1 receiver-owned
acceptance contract. This assignment reproduces them against the committed
baseline and closes them under three simple invariants. All F03BR1 improvements
and qualification obligations are preserved.

## 1. Residuals reproduced against the committed baseline

| # | Residual | Baseline result |
|---|---|---|
| F01 | `produce(NULL)` returns `INVALID_ARGS` before invalidating the channel | stale evidence **accepted** |
| F02 | accept path computes `OVERHEAD + owned_copy_bytes` before checked arithmetic | `UINT64_MAX` owned copies **accepted** (wrap) |
| F03 | receiver reads `final_snapshot_available` before establishing scalar-section extent | field read beyond validated bounds |
| F04 | verdict fields default to positive values before checks are evaluated | unevaluated checks reported as verified |

Evidence: `docs/experiments/evidence/C30E_E3B1C_F03BR2/residual_reproduction.log`.

## 2. Three invariants

- **No failed operation leaves acceptable stale evidence.** Every failed
  production involving an existing channel invalidates its publication authority
  (channel state set to `INVALIDATED`), including the NULL-evidence early return.
- **No unchecked arithmetic participates in resource accounting.** All
  intermediate additions (capture bound + storage + overhead + owned copies) are
  checked; the accept path passes overhead and owned copies separately.
- **No field is accessed before its extent is validated.** The complete minimum
  structural extent (header + scalar section) is established before any
  section-specific field is read; every field read and section traversal is
  justified by validated bounds.

## 3. Corrections

- **F01:** `produce()` invalidates the channel on the NULL-evidence early return
  (and all other failure paths already invalidate).
- **F02:** `c30e_coop_transfer_aggregate_within_ceiling` takes `mapping_overhead`
  and `owned_copy_bytes` separately; all intermediate additions are checked.
- **F03:** minimum structural extent (`C30E_COOP_BLOB_SCALARS_OFFSET +
  C30E_COOP_BLOB_SCALARS_SIZE`) established before reading any section-specific
  field; truncated blobs at section boundaries refused.
- **F04:** verdict fields default to 0; `integrity_ok` and `abi_ok` are set to 1
  only when the full validation passes; `format_ok`, `attempt_ok` and
  `provenance_ok` are set to 1 only when their checks are evaluated and pass.
  The completion-control diagnostic now prints the separate refusal and
  acceptance outcomes.

## 4. Focused qualification

Preserved 17 transfer and 8 exporter controls, plus 4 new discriminating controls:

| # | Control | Result |
|---|---|---|
| 18 | F01: published channel, `produce(NULL)` | stale evidence refused (`lifecycle_invalid`) |
| 19 | F02: `UINT64_MAX` and boundary values | refused (no wrap); exact accepted; over-by-one refused |
| 20 | F03: truncated blobs at section boundaries | header-only and zero-blob refused (`blob_malformed`) |
| 21 | F04: rejected validation | unevaluated fields reported as 0 |

**Builds:** transfer 21/21 and exporter 8/8 PASS under **normal** and **fail-fast
ASan+UBSan** (`-fsanitize=address,undefined -fno-sanitize-recover=all`), zero
sanitizer reports, exit 0.

## 5. Publication and verification

- **Tested implementation revision:** this working tree (implementation commit).
- **Results:** transfer 21/21 and exporter 8/8 PASS, exit 0, zero sanitizer reports.
  Evidence: `docs/experiments/evidence/C30E_E3B1C_F03BR2/` (logs,
  `cooperative_transfer_verdict.json`, `SHA256SUMS`).
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md`
  (append-only; all historical entries preserved).

## 6. Boundaries observed

- No model launches; no engine execution; no Metal dispatch; no production
  authority issuance.
- No debugger sessions, suspension, descendant topology, numeric-PID signalling,
  forced termination or deliberate hanging fixtures.
- No R3 recovery, migration or ledger modification; no campaign regeneration or
  budget changes; no feature merge; no optimization or performance claims.
- No filesystem destination chosen by the producer; no cross-process transfer
  implementation.
- Production capture, recorder, schema, engine, frozen validator, historical
  extraction and debugger interfaces unmodified.
- R3 remains STOPPED (one attempt consumed, three remaining).
- Protected feature HEAD `0c6f18b4…` preserved.

## 7. Disposition

The four residuals are closed under three simple invariants; all F03BR1
improvements and qualification obligations are preserved. This is **not**
cross-process transport qualification, **not** provenance qualification, **not**
production integration, and **not** self-accepted. **STOP for independent review.**
