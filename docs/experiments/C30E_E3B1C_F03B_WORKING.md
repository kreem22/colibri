# E3B1C-F03B — Bounded Cooperative Evidence Transfer

**Assignment:** E3B1C-F03B — Bounded Cooperative Evidence Transfer.  
**Authorized review baseline:** `058aec144d91fe69a973131b00cb7288a42ac4aa`.  
**Protected feature baseline:** `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.  
**Branch:** `review/C30E-F01-ownership`.  
**Date (UTC):** 2026-12-22.

---

## 0. Context

Independent review verified the F03AR1 committed scope, all seven checksums,
branch isolation and the F02/F03 corrections; those accepted corrections are
preserved. This assignment closes the remaining F01 allocation residual and
establishes a bounded cooperative transfer prototype with independent receiver
acceptance authority. Only the cooperative prototype/exporter and its focused
controls are modified; production capture, recorder, schema, engine, frozen
validator, historical extraction and debugger interfaces are unmodified
(verified: `git diff` over those paths is empty). No general-purpose transport
framework is introduced.

## 1. Continuity (verified before modification)

| Fact | Value | Status |
|---|---|---|
| Registered review worktree | `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review` | present in `git worktree list` |
| Local HEAD | `058aec144d91fe69a973131b00cb7288a42ac4aa` | == authorized baseline |
| Local branch | `review/C30E-F01-ownership` | == assigned branch |
| Actual remote review ref | `fork` → `refs/heads/review/C30E-F01-ownership` = `058aec14…` | == local HEAD |
| Protected local branch | `feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Actual remote protected ref | `fork` → `refs/heads/feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Worktree cleanliness | clean before modification | no foreign state touched |

## 2. F01 allocation residual — closed

The exporter's aggregate ceiling check previously accounted for
`layout.total_size` (the serialized bytes). It now accounts for the **actual
provisioned transfer storage** (`storage->capacity`), with checked arithmetic,
BEFORE any destination write:

```
aggregate_allocation_bound + storage->capacity  <=  64 MiB   (checked, no wrap)
```

Independent reproduction closed: required bytes 528, provisioned capacity 529,
existing allocation bound = 64 MiB − 528 → the true aggregate is 64 MiB + 1 and
is now **refused** (`C30E_COOP_EXPORT_AGGREGATE_EXCEEDED`), where the prior
accounting incorrectly returned OK. The single 64 MiB ceiling is preserved.

**Controls.** Exporter: exact ceiling (allowed), ceiling breach (refused),
arithmetic overflow (refused, no wraparound), and the capacity-slack breach
repro (bound accounts for the serialized blob, provisioned capacity is one byte
larger → refused). Transfer-level aggregate reconciliation is exercised in
§4/§5.

## 3. Bounded cooperative transfer prototype

`c/tests/c30e_cctv_cooperative_transfer.[ch]` builds on the accepted
cooperative exporter. It is the **smallest test-side transport**: a
supervisor-provisioned bounded storage channel with a **modeled inherited
descriptor** (`descriptor_id` token + supervisor-provided buffer). The producer
never chooses a filesystem destination; the storage is supervisor-provided.

- **Producer** (`c30e_coop_transfer_produce`): validates the channel and the
  genuine finalized evidence, computes the blob size via the accepted exporter's
  checked arithmetic, checks provisioned capacity, **reconciles the aggregate
  before any storage write**, exports the blob into the provisioned storage
  after a fixed 72-byte transport header, computes a bounded non-cryptographic
  FNV-1a-64 integrity checksum over the blob, and writes the transport header
  (role/version, attempt identity, declared lengths, capture aggregate bound,
  producer completion outcome, checksum, publication marker).
- **Receiver** (`c30e_coop_transfer_accept`): independently verifies — see §4.

The "inherited descriptor" is **modeled**: in a future cross-process
implementation the descriptor maps to an inherited fd (memfd/mmap) over the same
bounded storage. This prototype is descriptor-agnostic and qualified
**in-process only**. No cross-process qualification is claimed (§6).

## 4. Transfer acceptance authority

The receiver independently verifies, and a producer-written completion marker
alone NEVER establishes successful transfer:

1. **Expected transfer role and version** (magic, format version, role).
2. **Logical-record ABI compatibility** (blob evidence version, event record
   size, manifest schema version — alignment-safe memcpy decode).
3. **Attempt-specific identity** (header attempt_id == channel attempt_id;
   stale/mismatched attempt refused).
4. **Declared lengths vs actual storage bounds** (declared total/blob sizes
   within provisioned capacity).
5. **Section and event-record consistency** (re-derived blob total from
   event_count; event_count ≤ 965; events_drained == event_count; recorded sink
   extent backs every record; header capture bound cross-checked against the
   blob's own scalar record).
6. **Transfer integrity** (recomputed FNV-1a-64 checksum over the blob).
7. **Final publication state** (publication marker set; blob complete).
8. **Producer completion outcome** (producer status OK — verified alongside,
   not instead of, the independent checks above).

The verdict **distinguishes transfer integrity, provenance and capture
completeness**: `transfer_integrity_ok`, `provenance_ok`, `abi_compatible` and
`capture_completeness_established` are reported separately. Acceptance never
establishes capture completeness (always 0). No historical debugger metadata is
fabricated; the historical reader is not weakened; the conservative
frozen-validator interpretation is preserved.

## 5. Resource accounting

The aggregate is reconciled **before storage allocation** (producer) and **again
before accepting evidence** (receiver):

```
capture_aggregate_bound
+ provisioned_transfer_storage   (channel capacity; shared producer/receiver —
                                  counted ONCE, never double-counted)
+ mapping_overhead               (modeled alignment/mapping cost, 4096 B)
+ owned_copy_bytes               (additional receiver-owned copies)
<= 64 MiB
```

Transport metadata (the 72-byte header) lives INSIDE the provisioned storage and
is not added on top (no double-count). The 965-event bound, 512-byte records,
single producer and existing capture limits are preserved. All arithmetic is
checked. Control 9 exercises exact-ceiling, breach-by-one, overflow and
owned-copy accounting directly.

## 6. Focused qualification

Nine deterministic controls (failure injection is deterministic; no randomness,
no timing, no signals). Run from the committed implementation tree
`c7c1d91edb3bef3850e15a0d2a270841882f6d82`:

| # | Control | Result |
|---|---|---|
| 1 | valid cooperative transfer | PASS (accepted; integrity/provenance/ABI ok; completeness 0) |
| 2 | observer-OFF refusal | PASS (no evidence; produce refused; nothing published) |
| 3 | insufficient / excessive capacity | PASS (insufficient refused; excessive aggregate breach refused; exact ceiling ok; overflow refused) |
| 4 | incomplete transfer | PASS (marker cleared → publication_incomplete; declared overflow → lengths_exceed_bounds) |
| 5 | corrupted / malformed transfer | PASS (event-byte corruption → checksum_mismatch; blob magic → blob_malformed) |
| 6 | stale / mismatched attempt identity | PASS (attempt_mismatch; provenance_ok 0) |
| 7 | producer completion failure | PASS (producer_failed; marker-alone-with-corruption still refused) |
| 8 | exact preservation + frozen validator | PASS (events byte-exact; validator API OK, classification INDETERMINATE, completeness 0) |
| 9 | resource accounting | PASS (exact ceiling within; breach-by-one refused; overflow refused; owned copies accounted; shared storage once) |

**Builds:** transfer 9/9 and exporter 8/8 PASS under **normal** and **fail-fast
ASan+UBSan** (`-fsanitize=address,undefined -fno-sanitize-recover=all`), zero
sanitizer reports, exit 0.

**Export success is distinguished from capture completeness.** The frozen
validator's classification stays INDETERMINATE with completeness 0; the
prototype demonstrates shared logical-record compatibility only. No claim of
cross-process atomic publication, provenance qualification or production
integration.

### Cross-process qualification — precise blocker (NOT claimed)

A bounded direct-child model-free fixture was investigated but **not** used.
Safe cross-process qualification **cannot be established** within this
assignment's boundaries, for these precise reasons:

1. **Inherited-descriptor provisioning is not demonstrated.** The transfer
   requires supervisor-provisioned bounded shared storage with inherited
   descriptor semantics (memfd/mmap provisioning + inheritance to a direct
   child). The existing demonstrated direct-child mechanism (F02B-B) is
   cooperative `TASK_AUDIT_TOKEN` self-report over a creation-time pipe plus
   direct-child reaping — it does **not** demonstrate evidence-transfer
   descriptor provisioning.
2. **New executable identity / authorization binding is not established.** The
   producer would be a new executable requiring identity + authorization
   binding (code signature / build provenance / launch authorization) that is
   not qualified within this boundary.
3. **Verified bounded cleanup safety for a complete transfer fixture is new
   qualification.** Direct-child reaping is demonstrated, but integrating it
   with inherited-descriptor lifecycle, deterministic child exit and shared
   storage unmapping — under the no-signals / no-forced-termination /
   no-deliberate-hang boundary — is not established by existing evidence.

Accordingly the deterministic in-process results are **preserved** and **no
cross-process qualification is claimed from in-process simulation**. Establishing
cross-process qualification requires a separately authorized bounded
direct-child experiment with the provisioning + cleanup-safety qualification
above.

## 7. Publication and verification

- **Tested implementation revision:** `c7c1d91edb3bef3850e15a0d2a270841882f6d82`.
  The corrected controls were executed **only from this committed tree** (worktree
  clean at execution), in normal and fail-fast ASan+UBSan builds.
- **Results:** transfer 9/9 and exporter 8/8 PASS, exit 0, zero sanitizer
  reports. Evidence:
  `docs/experiments/evidence/C30E_E3B1C_F03B/cooperative_transfer_controls.log`
  and `cooperative_transfer_verdict.json`.
- **Checksums:** `docs/experiments/evidence/C30E_E3B1C_F03B/SHA256SUMS`.
- **Evidence publication revision:** separate commit after the implementation
  commit, establishing post-commit qualification (reported separately below).
- **Handover append:** entry appended to `docs/sessions/COLIBRI_SESSION_HANDOVER.md`
  (append-only; all historical entries preserved).

### Actual verified remote HEADs

After commit and push, verified via `git ls-remote fork` (reported in the
handover entry and the final session report):

- `refs/heads/review/C30E-F01-ownership` = (local evidence-publication HEAD)
- `refs/heads/feature-C30E-CCTV` = `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`
  (protected feature HEAD, unchanged)

## 8. Boundaries observed

- No actual model launches; no approved engine execution; no Metal dispatch; no
  production authority issuance.
- No debugger sessions, suspension, descendant topology, numeric-PID signalling,
  forced termination or deliberate hanging fixtures.
- No R3 recovery, migration or ledger modification; no campaign regeneration or
  budget changes; no feature merge; no optimization or performance claims.
- No filesystem destination chosen by the producer; no cross-process transfer
  implementation.
- Production capture, recorder, schema, engine, frozen validator, historical
  extraction and debugger interfaces unmodified; previous evidence preserved.
- R3 remains STOPPED (one attempt consumed, three remaining).
- Protected feature HEAD `0c6f18b4…` preserved.

## 9. Disposition

The F01 allocation residual is closed and a bounded cooperative transfer
prototype with independent receiver acceptance authority is established and
deterministically qualified in-process (normal + fail-fast ASan/UBSan). This is
**not** cross-process transport qualification, **not** provenance qualification,
**not** production integration, and **not** self-accepted. The architecture
remains `CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for
independent review.**