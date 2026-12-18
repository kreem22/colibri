# C30E E2.4BR2 — Ledger Binding and Cross-Output Integrity Closure (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.** This is the
E2.4BR2 deliverable only. No model launch, Metal execution, E2.4C/D, E2.5, E3,
C31, optimization or self-acceptance is authorized or performed.

**Baseline verification:** local HEAD, tracking `fork/feature-C30E-CCTV` and
actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`302c22619688599fff2d885da9c558fe76517de0` before modification.

## 1. Findings baseline → correction

Five independently reproduced contradictions, each of which was
**incorrectly accepted** by the committed `cross_check()` before this change:

- **A — dimensions_interrupted_mask changed to 32** (ledger meta) — newly rejected (`interrupted_mask_disagreement`).
- **B — coverage.observed_records.events changed to 1** (ledger meta) — newly rejected (`observed_records_disagreement`).
- **C — source_binding.descriptor_sha256 replaced with zeros** — newly rejected (`source_binding_descriptor_sha_disagreement`).
- **D — first event record_kind changed to other_observation** — newly rejected (`record_kind_disagreement`).
- **E — final historical attestation does_not_override_canonical changed to false** — newly rejected (`historical_non_override_disagreement`).

All five were reproduced against the committed baseline before any correction,
then removed from acceptance after the correction.

## 2. Standalone ledger input bindings

`ledger_meta.inputs` now carries, derived directly from the single shared
model `model.inputs`, the same verified input roles, instances, media types,
byte lengths and SHA-256 digests that `footage.json` carries — without
requiring `footage.json` to be parsed. Roles and instances preserved:
`events`, `manifest`, `stats`, `scope`, `metadata`, optional `extraction`,
`descriptor`, `bindings`, `canonical_attestation`, each historical attestation
(one per instance), and optional `scope_context`. Original verified input
bytes, historical/canonical role separation, caller-supplied unauthenticated
authority and unavailable source-artifact digests are all preserved. No
second input-interpretation pipeline was introduced.

## 3. Cross-output integrity strengthening

`cross_check()` now verifies, against the shared model: export identity,
subject, profile, canonical classification code/name, evaluated/interrupted/
unqualified masks and names, findings_written, limitations, input bindings,
source-binding identity/digests, coverage authority (entire-model-request
status/reason, observed records, eligible forward scope, camera-admitted
command scope, conservation authority), historical attestation count and
per-record identities/classifications/findings/non-override status/authority,
event record kinds/ordering/references/headers/payloads/evidence classes and
structural statuses. Verification fails on contradictory rendered output, not
merely on normal renderer agreement. No validator verdicts are recomputed.

## 4. Test-quality closure

- Test 57 ineffective self-comparison replaced with a model-derived record-kind
  expectation; exact byte references (record_index, byte_offset = index×512,
  byte_length = 512) are asserted verbatim.
- New mutation controls 59–64 prove each of the five independently reproduced
  contradictions is rejected; a focused control proves standalone input digest
  bindings are present, non-empty, well-typed and digest-correct; absent or
  incorrect bindings are rejected.
- Test 67 exercises the publication failure path: a contradictory ledger cannot
  become a published target (`out` does not exist, no staging dirs remain).
- All 58 prior substantive obligations preserved (not weakened).

## 5. Resource-description precision (E2.4BR1 correction)

The E2.4BR1 working record stated that aggregate input checks run before reads.
The actual `cli.prepare` performs individually bounded per-role reads, then the
aggregate byte-total check after reads (before decode/allocation). The actual
behavior is now documented. Worst-case aggregate bound from existing per-role
caps and the historical-attestation cap:

- events: 965 × 512 = 494,080
- manifest: 4,096
- stats: 4,096
- scope: 4,096
- metadata: 65,536
- extraction (worst case): 65,536
- descriptor: 262,144
- canonical attestation: 524,288
- historical attestations: 8 × 524,288 = 4,194,304
- scope_context: 65,536
- bindings: 65,536
- **total: 5,749,248 bytes** (< 50,331,648-byte MAX_INPUT_TOTAL_BYTES)

No concrete approved-bound violation was found; no resource handling was
redesigned.

## 6. Regression and publication qualification

- Controls: 67/67 passing (58 prior + 9 new).
- 889 subject: export_id `6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98` (unchanged).
- 17 subject: export_id `88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200` (unchanged).
- footage.json outputs are byte-identical to retained E2.4BR1 outputs.
- ledger.jsonl hashes change only due to the authorized binding correction: the new top-level `inputs` object in the ledger_meta record. Event lines and historical attestation lines are unchanged.
- 889 canonical classification INDETERMINATE, mask 9; 17 COMPLETE_FOR_PROFILE; six non-overriding historical attestations; all other preserved invariants unchanged.

## 7. Authorized changes

- `c/tests/c30e_cctv_export/render.py` — ledger meta now carries verified `inputs` bindings.
- `c/tests/c30e_cctv_export/cli.py` — cross_check strengthened.
- `c/tests/c30e_cctv_export/qualify.py` — baseline pin updated to authorized baseline.
- `c/tests/test_c30e_cctv_export.py` — test 57 corrected; 9 new controls.
- `docs/experiments/C30E_E2_4BR1_WORKING.md` — precise resource-description correction only.
- New E2.4BR2 working record and evidence directory.
- Append-only session handover entry.

No production sources, Makefile, recorder, schema, capture adapter, frozen
validator, pinned input artifacts or historical evidence were modified. No
new dependencies, model launch, Metal execution, LLDB, optimization, E2.4C/D
or C31 work.

## 8. Evidence

`docs/experiments/evidence/C30E_E2_4BR2/run-20261218T032225Z/` contains
`control-results.json`, `resource-report.json`, `evidence-manifest.json`,
retained footage.json/ledger.jsonl exports and resource observations.
