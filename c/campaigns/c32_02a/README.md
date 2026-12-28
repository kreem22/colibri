# C32-02A-R4 offline reconciliation

Review: **PENDING**. No independent acceptance; no C32-02B authorization.
R4 adds the native evidence completeness gate closing independently confirmed
defect F05; all R3 economic results are unchanged.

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

The committed current result/report live here. The authoritative R4 archive is
`docs/experiments/evidence/C32-02A-R4/published/`; it supersedes the R3 archive,
which is preserved unchanged as history. Both R4 copies are regenerated together.
Historical external `Colibri-Research-Archive/C32-02A/` and `C32-02A-R2/` are
preserved, superseded historical records, **not current publication candidates**.
Their stale JSON and checksum-valid R2 publication must not be used as R3/R4
results. The R3 report inventories all affected artifacts and superseding
evidence; the R4 report documents the F05 defect, the completeness gate and its
qualification.

Publication is additionally **anchored to the authorized native evidence**:
before any target is written, `publication.py` re-hashes the actual evidence
files and compares them against the `input_sha256` digests recorded in the
committed result. Regeneration from a synthetic or mutated fixture is refused
even when that fixture is fully self-consistent and passes the completeness
gate. Fixture integrity is never evidence authenticity.

Manifests are relative to their containing directory and exclude themselves:

```sh
(cd c/campaigns/c32_02a && shasum -a 256 -c SHA256SUMS.corrected)
(cd docs/experiments/evidence/C32-02A-R4/published && shasum -a 256 -c SHA256SUMS)
(cd docs/experiments/evidence/C32-01B && shasum -a 256 -c SHA256SUMS.corrected)
```

## Native evidence completeness gate (F05 closure)

R3 derived expected call identities from the **union of observed A1/B1
identities**, so symmetric record omissions were invisible: deleting the same
call from both arms still yielded exit 0, `complete`, and an accepted
publication. R4 gates economic conclusions on evidence completeness **before**
any publication eligibility. Requirements are derived from the actual C32-01B
runner observer contract (`c/campaigns/c32_01b/runner.py`), never from equality
between two observation populations:

- observer declared `call_count` reconciled against actual call records;
- per-request prefill `grouped_calls`/`recorded_calls` counters reconciled
  against actual recorded call identities (contiguous `1..grouped_calls`);
- prefill completion `complete is True`, `dropped_calls == 0`, unique integer
  request identities covering all 12 declared prefill requests;
- all required measured requests present (missing measured evidence refuses);
- call-level `incomplete` indicators and duplicate `(request_id, call_id)`
  identities counted and refused;
- every call attached to its request's prefill summary.

A clean gate records `completeness.status: verified` with per-arm summaries.
Any violation sets `status: violations`, adds the `completeness gate` refusal
reason, forces `status: insufficient_evidence` with exit **2**, and nulls all
ratio/reduction/coverage/share/savings/ceiling conclusions in both populations
while preserving diagnostic counts and accumulated ns. The established
diagnostic status and exit contracts (0/1/2) are unchanged; the gate only ever
withholds publication eligibility, never fabricates completeness. Equality
between arms establishes nothing: the gate reconciles declarations against
records and the runner contract against both.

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

All 38 R3 tests are retained unchanged (22 unit + 16 production-path). Ten
additional R4 tests (48 total) exercise the completeness gate through the
production CLI: symmetric deletion of a strictly matched selected call,
symmetric deletion of a non-selected call, declared-vs-actual count
disagreement (both directions), incomplete prefill, nonzero dropped calls,
duplicate prefill identity, missing required measured-request evidence,
publication refusal preserving existing targets, the R3-baseline defect
demonstration vs R4 closure on the same disposable evidence, and a fully
self-consistent synthetic fixture that passes the gate but is refused by the
native-evidence anchor.

Negative controls execute the exact R2 production script and the exact R3
production script from baseline Git objects against disposable copies of
committed native records. The same independent metadata and lifecycle
assertions fail for R2 (R3) and pass for R3 (R4). Qualification saves the
actual R2 traceback/metadata discrepancy, the F05 defect reproduction and
closure, economics-unchanged comparison against the R3 publication, byte-by-byte
native preservation, and full test output under
`docs/experiments/evidence/C32-02A-R4/`.

No inference executable, model, Metal dispatch, service, native campaign runner,
or kernel is executed by these commands. Do not run general model/oracle suites
for this offline-only assignment.
