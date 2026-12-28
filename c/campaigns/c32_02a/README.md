# C32-02A-R5 offline reconciliation

Review: **PENDING**. No independent acceptance; no C32-02B authorization.
R5 closes the two remaining independently confirmed defects, F05-A (an
`incomplete=true` call was counted but never violated, so an incomplete call
could still yield `complete` and exit 0) and F05-B (publication anchoring read
expected digests from the derived result being regenerated, so a mutated input
with a self-consistent result could authorize its own publication); all
authentic-data economic results are unchanged.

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

The committed current result/report live here. The authoritative R5 archive is
`docs/experiments/evidence/C32-02A-R5/published/`; it supersedes the R4 and R3
archives, which are preserved unchanged as history. Both R5 copies are
regenerated together.
Historical external `Colibri-Research-Archive/C32-02A/` and `C32-02A-R2/` are
preserved, superseded historical records, **not current publication candidates**.
Their stale JSON and checksum-valid R2 publication must not be used as R3/R4/R5
results. The R3 report inventories all affected artifacts and superseding
evidence; the R4 report documents the F05 defect, the completeness gate and its
qualification; the R5 report documents the F05-A/F05-B defects, the frozen
native-evidence authority and their qualification.

Publication is additionally **anchored to an independently frozen native
evidence authority**: `c/campaigns/c32_02a/NATIVE_EVIDENCE_AUTHORITY.json`
lists the exact seven required native input identities and their SHA-256
digests, derived once from the authorized campaign evidence and cross-checked
against the published R4 and current results digests (see
`docs/experiments/evidence/C32-02A-R5/authority-provenance.json`). Before any
target is written, `publication.py` validates that inventory (unreadable,
malformed, missing, additional or non-hex entries are refused) and compares
the digests of the **actually consumed** input bytes against it, and also
requires the fresh result's `input_sha256` to equal the frozen authority.
Authorization is never derived from the mutable economic result being
regenerated, a regenerated archive, or a fixture; a modified derived result
cannot authorize changed native evidence, and regeneration never rewrites its
own evidence authority. Regeneration from a synthetic or mutated fixture is
refused even when that fixture is fully self-consistent and passes the
completeness gate. Fixture integrity is never evidence authenticity.

Manifests are relative to their containing directory and exclude themselves:

```sh
(cd c/campaigns/c32_02a && shasum -a 256 -c SHA256SUMS.corrected)
(cd docs/experiments/evidence/C32-02A-R5/published && shasum -a 256 -c SHA256SUMS)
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
- every call record's `incomplete` indicator is exactly `false`: a record with
  `incomplete=true` **or a missing indicator** emits an explicit violation
  citing the offending `(request_id, call_id)` identities (F05-A closure — the
  per-arm `incomplete_call_records` counter and the violation list always
  agree);
- duplicate `(request_id, call_id)` identities counted and refused;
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

All 48 R4 tests are retained unchanged. Six additional R5 tests (54 total)
exercise the two closures through the production path: an `incomplete=true`
measured call and a missing `incomplete` indicator each refuse publication
with the violation citing the exact call identity and consistent counters;
authority-inventory controls (the exact F05-B incomplete single-entry
inventory, additional entries, malformed digests, absent authority, mutated
and absent evidence); the R4-baseline anchor accepting a forged self-derived
inventory while R5 refuses it; authentic native evidence accepted against the
frozen authority; and publication refusal leaving all existing targets and the
authority file byte-identical.

Negative controls execute the exact R2 production script, the exact R3
production script and the exact R4 production script from baseline Git objects
against disposable copies of committed native records. The same independent
metadata and lifecycle assertions fail for R2 (R3) (R4) and pass for R3 (R4)
(R5). Qualification saves the actual R2 traceback/metadata discrepancy, the
F05 defect reproduction and closure, the F05-A incomplete-call reproduction
against exact R4 source and its R5 closure, the F05-B forged-inventory
reproduction against exact R4 source and its R5 closure by the frozen
authority, authority-provenance agreement, economics-unchanged comparison
against the R4 publication, byte-by-byte native preservation, and full test
output under `docs/experiments/evidence/C32-02A-R5/`.

No inference executable, model, Metal dispatch, service, native campaign runner,
or kernel is executed by these commands. Do not run general model/oracle suites
for this offline-only assignment.
