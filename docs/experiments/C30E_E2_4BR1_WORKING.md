# C30E E2.4BR1 — Export Integrity Closure (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.** This is the
E2.4BR1 deliverable only. No model launch, Metal execution, E2.4C/D, E2.5, E3,
C31, optimization or self-acceptance is authorized or performed.

**Baseline verification:** local HEAD, tracking `fork/feature-C30E-CCTV` and
actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`c614e31a9c00295e29ec07ac947dd471e58cbc71` before modification.

## 1. Findings baseline → correction

- **F01 — input integrity and snapshot consistency:** reproduce — the exported
  scope-context input entry showed length 0 and SHA-256
  `4fecc74c…` ( recomputed from canonical bytes), not the original 468-byte /
  `e8ea3489…` input. Correction — CLI preparation reads each explicit bounded role
  once and carries the verified bytes and metadata through the pipeline; the
  model's scope-context input entry now carries the actual verified length,
  length/digest of the exact original input bytes, and the historical/canonical
  byte-length/SHA-256 consistently (`canonical_byte_length`,
  `scope_context_meta`). F01 controls accept exact 468-byte/`e8ea…` preservation
  and a tamper-after-verify control.
- **F02 — diagnostic privacy:** reproduce — `C.strict_json(b'{"HARmless-SENTINEL":1,"HARmless-SENTINEL":2}', "attestation")`
  exposed the sentinel in the exception detail. Correction — all diagnostic paths
  now emit fixed error codes with trusted role/field identifiers only: duplicate
  keys, float/constant tokens, unknown metadata/extraction fields, hostile
  labels (`label_not_in_source_policy` emits only the pinned policy name),
  invalid numeric values, unknown subject identifiers, non-ASCII/detached-digest
  mismatches, and unknown metadata field keys (unknown subject identifier).
  Sentinel-based controls prove no rejected content is disclosed.
- **F03 — approved resource-profile enforcement:** reproduce — `decode_events`
  accepted 966 structurally valid records under the generic 65,536-event limit.
  Correction — `MAX_EVENTS=965`, `MAX_EVENT_FILE_BYTES=965*512`,
  count×record-size checked pre-allocation, `MAX_HISTORICAL_ATTESTATIONS=8`,
  per-file limits enforced during individually bounded role reads, followed by an aggregate
  byte-total check after reads (before decode/allocation), 64 MiB capture ceiling unchanged.
  Worst-case aggregate bound from existing per-role caps and the historical-attestation cap:
  965*512 (events) + 4096 (manifest) + 4096 (stats) + 4096 (scope) + 65536 (metadata)
  + 65536 (extraction, worst case) + 262144 (descriptor) + 524288 (canonical attestation)
  + 8*524288 (historical attestations) + 65536 (scope_context) + 65536 (bindings)
  = 5,749,248 bytes, comfortably below the 50,331,648-byte MAX_INPUT_TOTAL_BYTES. Real boundary controls: 965-record acceptance and 966-record
  rejection (built from real retained events, not a mocked constant alone).
- **F04 — standalone ledger contract:** correction — ledger meta record is now
  explicitly `record_kind=ledger_meta`, carries canonical classification/code,
  evaluated and unqualified dimension masks **and names**
  (`dimensions_evaluated_names`, `dimensions_interrupted_names`,
  `unqualified_names`), `implemented_dimensions_valid`,
  `completeness_established`, `analysis_eligibility`, coverage authority
  consistent with footage.json, conservation authority, findings availability,
  source/binding info (`attestation_id`, `source_artifact`, `authority`),
  limitations, historical count, record count. Cross-output checks now compare
  coverage status/reason, conservation authority, limitations, classification,
  masks and per-event record_ref/export_id — so the meta remain understandable
  without footage.json. One observation record per source event in exact input
  order (tested). Presentation groupings never replace the original sequence.

## 2. Authorized changes

- `c/tests/c30e_cctv_export/contract.py` — 965-event profile limits, fixed diagnostics.
- `c/tests/c30e_cctv_export/descriptor.py` — fixed diagnostics; verified byte-path helpers.
- `c/tests/c30e_cctv_export/inputs.py` — fixed diagnostics; pre-read/snapshot support.
- `c/tests/c30e_cctv_export/decode.py` — count×size limit arithmetic.
- `c/tests/c30e_cctv_export/model.py` — exact verified input meta for scope_context/canonical.
- `c/tests/c30e_cctv_export/render.py` — ledger meta record.
- `c/tests/c30e_cctv_export/cli.py` — single-read preparation, extended cross-output checks.
- `c/tests/c30e_cctv_export/qualify.py` — baseline pin.
- `c/tests/test_c30e_cctv_export.py` — 14 new controls (tests 45–58).
- New working record and handover entry (append-only).
- New evidence directory `docs/experiments/evidence/C30E_E2_4BR1/run-*`.

No production source, Makefile, recorder, capture adapter, schema, frozen
validator, historical evidence or historical E2.4B artifacts were modified.

## 3. Results

- **Controls: 58/58 passing** (`control-results.json`).
- 889 subject: `export_id=6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98`,
  footage.json and ledger.jsonl published atomically. **Hash/ID change explained:** the previous exported scope-context input entry used a recomputed canonical-bytes digest (SHA-256 `4fecc74c…`, length 0) instead of the exact original input bytes (`e8ea3489…`, 468 bytes). Correcting the input binding changes `export_id` and both output hashes; footage/ledger content otherwise preserved.
- 17 subject: `export_id=88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200` (unchanged, as expected — its input set is unaffected).
- Historical artifacts, 6 non-overriding attestations and the canonical classification
  unchanged; findings_written/total/truncated semantics preserved; coverage, mask,
  limitations and evidence classes preserved.

## 4. Known limitations

- Scope-context `source_artifact` (`logical_name`/`byte_length`/`sha256`) remains an
  external caller assertion with **no committed E1 source artifact digest**; the
  exporter preserves it verbatim and does not fabricate a binding. No runtime log ingestion was introduced.
- Diagnostic privacy proves non-disclosure, not no-read behaviour: rejected files are
  still opened and read once (to fail closed), so a forbidden-file absence claim is not made.
- Resource observations remain separate from fixed managed-workspace estimates: peak child
  RSS is reported separately from the fixed per-record estimate.
- 965-event profile enforcement is limited to the approved bounded profile; no generic larger profile is qualified.
- No authentication is claimed — bindings prove byte equality only.
