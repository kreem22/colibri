# E3B1C-F03C1 — Cross-Process Qualification Contract

**Assignment:** E3B1C-F03C1 — Cross-Process Qualification Contract (design/planning only).
**Authorized review baseline:** `0a032bfc1aadaf5075220a16e919cf4c833f2b73`.
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
**Branch:** `review/C30E-F01-ownership`.
**Date (UTC):** 2026-12-22.

---

## 0. Context

The cooperative exporter (F03A/F03AR1) and the in-process transfer prototype (F03B/F03BR1/F03BR2/F03BR2-Q1) are qualified within their documented scopes. This assignment establishes a minimal, reviewable contract for qualification between **separate, explicitly cooperating local test components**. No implementation source changes; no live test-process launches; no debugger sessions; no production integration.

## 1. Existing capability inventory

| Capability | Status | Evidence |
|---|---|---|
| Cooperative export (bounded, checked arithmetic, 64 MiB ceiling) | Established — in-process prototype | F03A/F03AR1/F03B, 8/8 exporter controls |
| Transfer accept authority (receiver-independent checks, lifecycle, verdict separation) | Established — in-process prototype | F03BR2, 21/21 transfer controls, ASan+UBSan |
| Qualification provenance (exact source revision, build commands, exit statuses) | Established | F03BR2-Q1, evidence bound to implementation SHA |
| Cross-process evidence exchange | **Unqualified** — no cross-process implementation exists | — |
| Inherited-descriptor / memfd / mmap transport | **Unqualified** — modeled only (descriptor_id token + supervisor-provided buffer) | F03B §3 |
| Independent receiver acceptance across process boundary | **Unqualified** | — |
| Normal completion observation across processes | **Unqualified** — supervisor-observed flag only in-process | F03BR1 §2.6 |
| Resource release/ownership across processes | **Unqualified** — modeled overhead 4096 B | F03BR2 |
| Provenance qualification (producer identity across processes) | **Unqualified** | — |

## 2. Cross-process contract (minimum requirements)

Separate, explicitly cooperating local test components only. No general-purpose transport framework.

1. **Bounded evidence exchange.** Supervisor-provisioned bounded storage (memfd/mmap or equivalent inherited descriptor); producer never chooses a filesystem destination; declared lengths within provisioned capacity; 72-byte transport header inside storage (no double-count).
2. **Independent receiver acceptance.** Receiver independently verifies role/version, ABI compatibility, attempt identity, declared lengths vs bounds, section/event consistency, FNV-1a-64 integrity, publication state and producer completion outcome — never trusting a producer-written completion marker alone.
3. **Explicit cooperating producer provenance.** Producer identity/attempt binding recorded in the transport header; stale or mismatched attempts refused. Provenance is a separate verdict dimension, never folded into integrity.
4. **Normal completion observation.** Supervisor-observed completion flag AND producer export success, reported separately; acceptance requires both.
5. **Resource release and ownership.** Aggregate reconciled before any storage write (capture bound + provisioned storage + modeled overhead + owned copies ≤ 64 MiB); single 64 MiB ceiling preserved; failed production invalidates prior evidence; reuse refused.
6. **Refusal when required facts are unavailable.** Unavailable or unevaluated facts never appear as positively verified; verdict fields default to 0; refusal is the only safe outcome.
7. **Verdict separation.** `transfer_integrity_ok`, `provenance_ok`, `abi_compatible`, `capture_completeness_established` (always 0) reported independently.

## 3. Qualification matrix (fixture-level, synthetic data only)

| # | Obligation | Existing evidence | Remaining requirement | Expected result | Acceptance criterion | Limitations |
|---|---|---|---|---|---|---|
| 1 | Normal operation | F03BR2 in-process 21/21 | Cross-process fixture with supervisor-provisioned channel | Receiver accepts; integrity/provenance/ABI ok; completeness 0 | Acceptance verdict + checksums | In-process only today |
| 2 | Incomplete evidence | F03BR1 control 3/10/14/15 | Cross-process truncated/incomplete blob | Refusal (`blob_malformed` / `final_snapshot_unavailable`) | Refusal, nothing published | — |
| 3 | Unavailable provenance | F03BR1 control 11/12 | Cross-process mismatched attempt/descriptor | Refusal (`attempt_mismatch` / `descriptor_mismatch`) | Refusal | — |
| 4 | Resource-bound refusal | F03BR2 control 19 | Cross-process aggregate breach | Refusal (`aggregate_exceeded`), no wraparound | Refusal | — |
| 5 | Normal resource release | F03B/F03BR2 resource accounting | Cross-process release + ownership handback | Receiver-owned storage released; ceiling intact | Ceiling check passes; no leak | — |

## 4. Feasibility decision

**No architectural blocker identified.** The existing in-process prototype is the correct foundation; the smallest next implementation scope is a **supervisor-provisioned bounded shared-memory channel with an inherited descriptor**, exercised by a synthetic two-process fixture (producer + receiver), using only the existing exporter/transfer code paths. No production component modification. No debugger, signals, or external process inspection.

**Smallest next scope (NOT implemented here):** a test-side cross-process fixture reusing the accepted exporter and transfer accept logic, with supervisor-provisioned storage and explicit cooperating producer/receiver roles.

## 5. Publication

- **Working record:** this document.
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md` (append-only).
- **Boundaries observed:** no implementation source changes, no live test-process launches, no debugger sessions, no production authority issuance, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** contract established; NOT cross-process qualification; NOT production integration; NOT self-accepted. **STOP for independent review.**
