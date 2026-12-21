# E3B1C-F03BR1 — Transfer Acceptance Authority Closure

**Assignment:** E3B1C-F03BR1 — Transfer Acceptance Authority Closure.
**Authorized review baseline:** `662251f999483f24af4bf111f402abc5e2016213`.
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
**Branch:** `review/C30E-F01-ownership`.
**Date (UTC):** 2026-12-22.

---

## 0. Context

Independent review verified all ten checksums, committed scope, branch isolation
and closure of the exporter allocation residual. Independent synthetic execution
against F03B reproduced six counterexamples (A–F). This assignment establishes
**one receiver-owned acceptance contract** rather than independent symptom
fixes, and preserves the accepted F03B results.

## 1. Counterexamples reproduced against the committed baseline

Built and run against the committed baseline (`662251f9…`) before modification:

| # | Counterexample | Baseline result |
|---|---|---|
| A | `declared_total_size = 0` | **accepted** |
| B | Old payload relabelled with a new attempt ID without changing its checksum | **accepted** |
| C | Changed channel `descriptor_id` | **accepted** |
| D | Successful production followed by failed production into the same channel | old evidence **accepted** |
| E | Blob `header_size = 0` with recomputed checksum | **accepted** |
| F | Blob `final_snapshot_available = 0` with recomputed checksum | **accepted** |

Evidence: `docs/experiments/evidence/C30E_E3B1C_F03BR1/counterexample_reproduction.log`.

## 2. Receiver-owned acceptance contract

One contract in `c/tests/c30e_cctv_cooperative_transfer.[ch]`:

1. **Declared total size reconciled exactly** against checked header size + blob size.
2. **Complete required blob format** validated: magic, format version, role,
   header size (`C30E_COOP_HEADER_SIZE`), blob total, evidence version,
   section boundaries (scalars → manifest → stats → scope → events),
   `final_snapshot_available == 1`, `event_count ≤ 965`, `events_drained == event_count`,
   sink extent backs every record, header capture bound cross-checked against the
   blob's own scalar record.
3. **Fresh, single-use, supervisor-owned attempt and channel identity.**
   The channel carries a publication lifecycle (`FRESH`/`PUBLISHED`/`INVALIDATED`)
   and a supervisor-observed completion flag. The producer refuses reuse
   (`ATTEMPT_REUSED`) and invalidates the channel on any failure. The receiver
   rejects any channel not in `PUBLISHED` state (`LIFECYCLE_INVALID`).
4. **Transport metadata bound into integrity verification.** The FNV-1a-64
   checksum covers the transport metadata (attempt_id, descriptor_id, declared
   sizes, capture aggregate bound, producer_status) AND the blob. The header is
   not presented as authenticated provenance; the checksum is transfer
   integrity only.
5. **Publication lifecycle.** A failed or incomplete production operation
   invalidates prior evidence via the existing interface (channel state set to
   `INVALIDATED`); reuse is refused. Old evidence is never acceptable as the
   current attempt's successful result.
6. **Exporter success separated from producer completion evidence.** The verdict
   reports `export_success` (producer_status == export OK) and
   `producer_completion_observed` (supervisor-observed completion flag AND
   export success) separately. Acceptance requires both.
7. **Aggregate allocation reconciled against receiver-owned provisioning facts**
   including modeled overhead (4096 B) and additional owned copies
   (`owned_copy_bytes` parameter to the accept path). The single 64 MiB ceiling
   is preserved.
8. **Verdict terminology honest.** The verdict distinguishes `format_compatible`,
   `transfer_integrity_ok`, `attempt_binding_ok`, `provenance_ok`,
   `export_success`, `producer_completion_observed`, `abi_compatible` and
   `capture_completeness_established` (always 0). Unavailable or unevaluated
   facts never appear as positively verified.

## 3. Focused qualification

Nine pre-existing transfer controls preserved (valid; observer-OFF; capacity;
incomplete; corrupted/malformed; stale attempt; producer completion failure;
exact preservation + frozen-validator; resource accounting) plus eight new
discriminating controls:

| # | Control | Result |
|---|---|---|
| 10 | declared_total_size = 0 | refused (`total_size_mismatch`) |
| 11 | relabelled attempt, checksum unchanged | refused (`checksum_mismatch`) |
| 12 | descriptor_id changed | refused (`descriptor_mismatch`) |
| 13 | reused channel / failed production | refused (`lifecycle_invalid`) |
| 14 | blob header_size = 0 | refused (`header_size_mismatch`) |
| 15 | final_snapshot_available = 0 | refused (`final_snapshot_unavailable`) |
| 16 | receiver-owned completion | refused without supervisor observation; accepted with it |
| 17 | accept-path resource accounting | refused on owned-copy breach; accepted without |

**Builds:** transfer 17/17 and exporter 8/8 PASS under **normal** and **fail-fast
ASan+UBSan** (`-fsanitize=address,undefined -fno-sanitize-recover=all`), zero
sanitizer reports, exit 0.

## 4. Publication and verification

- **Tested implementation revision:** this working tree (implementation commit).
- **Results:** transfer 17/17 and exporter 8/8 PASS, exit 0, zero sanitizer reports.
  Evidence: `docs/experiments/evidence/C30E_E3B1C_F03BR1/cooperative_transfer_controls_normal.log`,
  `cooperative_transfer_controls_asan.log`, `cooperative_export_controls_normal.log`,
  `cooperative_export_controls_asan.log`, `counterexample_reproduction.log`,
  `cooperative_transfer_verdict.json`, `SHA256SUMS`.
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md`
  (append-only; all historical entries preserved).

## 5. Boundaries observed

- No model launches; no approved engine execution; no Metal dispatch; no
  production authority issuance.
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

## 6. Disposition

The six counterexamples are closed by one receiver-owned acceptance contract;
the existing nine transfer and eight exporter control families are preserved
with discriminating controls added for A–F and for receiver-owned completion
and resource accounting. This is **not** cross-process transport qualification,
**not** provenance qualification, **not** production integration, and **not**
self-accepted. **STOP for independent review.**
