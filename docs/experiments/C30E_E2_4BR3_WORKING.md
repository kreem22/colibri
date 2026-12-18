# C30E E2.4BR3 — Structural Publication Integrity Closure (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.** This is the
E2.4BR3 deliverable only. No model launch, Metal execution, E2.4C/D, E2.5, E3,
C31, optimization or self-acceptance is authorized or performed.

**Baseline verification:** local HEAD, tracking `fork/feature-C30E-CCTV` and
actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`7945055a39da5c6f0a8d2ca2b3cf54f890aa42d9` before modification.

## 1. Findings baseline → correction

Seven independently reproduced mutations that were incorrectly accepted by the
committed `cross_check()` (selected field-selection approach) were each reproduced
against the committed baseline before any correction, then all rejected after
the structural correction:

- **A — ledger canonical `unqualified_names` replaced with []** (889 subject) — rejected (`ledger_meta_structural_mismatch`).
- **B — ledger canonical `completeness_established` changed to true** (889 INDETERMINATE subject) — rejected.
- **C — ledger `findings_total` changed from null to 332** — rejected.
- **D — GPU observation `semantics.duration_claim` changed from null to 42** — rejected (`event_line_structural_mismatch`).
- **E — historical attestation `export_id` replaced with 64 zeros** — rejected (`historical_line_structural_mismatch`).
- **F — historical attestation `record_kind` replaced with `gpu_observation`** — rejected.
- **G — footage `inputs[0].sha256` replaced with 64 zeros** (export_id preserved, ledger valid) — rejected (`footage_structural_mismatch`).

Missing-field, unexpected-field, envelope-metadata, unavailable-timing-semantics
and contradictory-historical-content mutations are also rejected with the same
structural control.

## 2. Structural integrity correction

`cross_check()` now performs complete structural verification against the single
canonical interpretation model:

- **footage.json:** byte-for-byte equality with the canonical serialization of
  the shared model; any contradictory, omitted or unexpected field fails
  (`footage_structural_mismatch`). Canonical serialization is enforced.
- **ledger.jsonl:** exact expected meta-object equality (all top-level and
  nested fields: `inputs` bindings, `source_binding` identity/digests,
  classification masks/names/flags, findings availability, coverage authority
  and scopes, limitations, historical count, record count); exact expected event
  line equality in exact source order (envelope fields, record kind, record_ref,
  evidence class, structural status, header, payload, semantics); exact expected
  historical attestation summary equality; canonical per-line serialization and
  trailing-whitespace rejection; exact record counts. Dedicated failure codes per
  structural layer.

No second evidence interpretation pipeline or second validator introduced; no
validator verdicts recomputed.

## 3. Regression and publication qualification

- Controls: 81/81 passing (67 prior + 14 new).
- Both retained exports byte-identical to E2.4BR2 (hashes below).
- Both export identities unchanged.
- 889 subject: footage SHA256 `1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af`, ledger SHA256 `026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0`.
- 17 subject: footage SHA256 `707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc`, ledger SHA256 `30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e`.

## 4. Authorized changes

- `c/tests/c30e_cctv_export/cli.py` — structural cross-output verification.
- `c/tests/c30e_cctv_export/qualify.py` — baseline pin updated to authorized baseline.
- `c/tests/test_c30e_cctv_export.py` — 14 new structural controls (tests 68–81).
- New E2.4BR3 working record and evidence directory.
- Append-only session handover entry.

No production sources, Makefile, recorder, schema, capture adapter, frozen
validator, pinned input artifacts or historical evidence were modified. No
new dependencies, model launch, Metal execution, LLDB, optimization, E2.4C/D
or C31 work.

## 5. Evidence

`docs/experiments/evidence/C30E_E2_4BR3/run-20261218T034801Z/` contains
`control-results.json`, `resource-report.json`, `evidence-manifest.json`,
retained footage.json/ledger.jsonl exports and resource observations.
