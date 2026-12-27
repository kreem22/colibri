# C32-02A-R3 offline reconciliation

Review: **PENDING**. No independent acceptance; no C32-02B authorization.

From the repository root, using only Python's standard library:

```sh
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/publication.py --regenerate
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/qualification.py
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/publication.py
git diff --check
```

`publication.py` is the authoritative regeneration and publication-freshness
entry point. With no flag it **checks**, without repairing anything. It runs the
actual `offline_analysis.py` CLI in disposable staging, requires exit 0 and a
complete schema-2 result, compares the **entire recursive schema and values**
and deterministic report against both publication copies, and verifies manifests.
Equal field counts or valid checksums alone are insufficient. Input content
digests bind the result to all seven consumed native files. Absolute checkout
paths and wall-clock execution timestamps are not result identity.

The committed current result/report live here. The authoritative R3 archive is
`docs/experiments/evidence/C32-02A-R3/published/`. Both are regenerated together.
Historical external `Colibri-Research-Archive/C32-02A/` and `C32-02A-R2/` are
preserved, superseded historical records, **not current publication candidates**.
Their stale JSON and checksum-valid R2 publication must not be used as R3 results.
The R3 report inventories all affected artifacts and superseding evidence.

Manifests are relative to their containing directory and exclude themselves:

```sh
(cd c/campaigns/c32_02a && shasum -a 256 -c SHA256SUMS.corrected)
(cd docs/experiments/evidence/C32-02A-R3/published && shasum -a 256 -c SHA256SUMS)
(cd docs/experiments/evidence/C32-01B && shasum -a 256 -c SHA256SUMS.corrected)
```

## Result contract and failure lifecycle

- `status: complete`, exit **0**: complete *offline descriptive reconciliation*,
  not acceptance of the profitability screen. No matching/hurdle is relaxed.
- `status: insufficient_evidence`, exit **2**: well-formed diagnostic JSON and
  human report, with reasons. Each population has `available` or
  `insufficient_evidence` status. Absent matched timing populations null their
  ratios, reductions and coverage/savings conclusions, rather than reporting
  zero benefit or failure. Counts and accumulated ns remain raw diagnostics.
  An empty matching denominator yields null matching coverage.
- Missing/invalid/zero whole-prefill timing nulls prefill-based conclusions.
  Zero row/group denominators null their respective coverage ratios. Incomplete,
  invalid, missing or non-slot-mismatched populations prevent complete publication.
- Invalid input, I/O/serialization errors: exit **1**, no successful result.
  Computation and both representations are prepared before output writes.
  `--out`/`--report` are diagnostic CLI outputs, not publication authorization.
  A previous successful snapshot may remain on disk after a failed attempt;
  its presence is never proof of current successful execution.
- The publication entry point runs the CLI in staging; **any nonzero analysis
  exit leaves publication targets untouched**, including existing snapshots.
  Only exit-0 complete results are eligible. JSON and report contain the same
  data; JSON null is expressly unavailable in the readable report.
- Each output file is replaced atomically by the CLI. Multiple files are not an
  OS-level transaction; interruption during explicit regeneration may leave
  inconsistent copies. The full freshness/manifest check must succeed before
  commit/push; it fails closed on any inconsistency. No durable publication
  claim is made by a partially completed regeneration.

`f01.unmatched_count` counts valid-selected intersecting identities rejected by
strict matching (each identity once), not the sum of differing fields.
`mismatch_field_distribution` counts each differing field independently.
`excluded_records` additionally reports missing, invalid and non-slot-mismatched
records encountered by the comparison. `unmatched_reason` is null, the single
field name, or `multiple_fields`. Policy comes from B1 identity, not a baseline
literal. Source-derived slot semantics and one-attempt enforcement remain
explicit source facts, not record-derived economic assumptions.

## Qualification

The original 22 tests are retained unchanged. Sixteen additional tests exercise
the production CLI, independent record arithmetic, timing/row/group/policy
mutations, zero matches, zero matching/coverage denominators, absent prefill
timing, invalid input, failure-publication isolation, report agreement,
deterministic bytes, fresh publication and checksum-valid stale publication.

Negative controls execute the exact R2 production script from baseline Git
objects against disposable copies of committed native records. The same
independent metadata and complete-lifecycle assertions fail for R2 and pass for
R3. Qualification saves the actual R2 traceback/metadata discrepancy, independent
arithmetic, byte-by-byte native preservation, and full test output under
`docs/experiments/evidence/C32-02A-R3/`.

No inference executable, model, Metal dispatch, service, native campaign runner,
or kernel is executed by these commands. Do not run general model/oracle suites
for this offline-only assignment.
