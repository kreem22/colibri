# C31-02A-R1 — Opportunity Evidence Closure

## Existing evidence reconciliation

PRE-C31-08 through PRE-C31-14, PRE-C31-CLOSE, C31-01A-R2, and C31-01B-R3
were reviewed. The PRE-C31 archive manifests and C31-01B-R3 SHA256SUMS were
re-verified with zero mismatches.

Measured profitable task shapes are PRE-C31-13R2/14 paired kernel shapes:
width 1+1, 8+8, and 16+16. PRE-C31-12B separately establishes real prefill,
decode, and verification distributions. It does not establish joint ordered
per-expert group widths.

Source-supported shape facts include the real grouped prefill loop,
IQ2_XXS/IQ2_XXS/IQ3_XXS or other quantization families, D=2048/I=512 in the
observed workload, and the canonical expert loop. Independent histograms do not
prove that two specific adjacent experts occur together at those widths.
Residency is not guaranteed by PRE-C31-12B, and C31-01B-R3 reports only
independent prefix-width, quantization-family, and residency refusal counts.

The evidence is insufficient for a new eligibility expansion.

## Eligibility contract

`c31_pair_attempt()` reconstructs nonempty experts in ascending expert id,
keeps only the first two, and preserves later groups for the canonical loop.
The first two are sufficient for C31-01A-R2's single transient prefix-pair
prototype; searching later pairs would broaden execution scope.

Both prefix widths must be 8--16 because PRE-C31 task-shape measurements
support this prototype boundary and C31-01A/01B established that exact range.
The width check is a conservative prototype-scope decision, not a correctness
invariant.

Simultaneous residency is required because the dispatched pair owns both slots
for the join and cache commit; a snapshot observed without holds cannot prove
future residency. Quantization, dimensions, representation, scratch bounds,
worker budget, no nested execution, and cache busy/queued checks are
correctness or safety invariants for the current cooperative implementation.
Phase, Metal/profiling/CCTV/I8/tier/exact-mode restrictions are prototype
isolation decisions.

## Observer and shadow analysis

`COLI_C31_OPPORTUNITY_OBS=1` enables bounded read-only snapshots in real
prefill grouped calls. It captures layer, forward width, canonical nonempty
groups and widths, quantization names and dimensions, integer-kernel eligibility,
snapshot resident/busy/queued observations, prefix pair widths, adjacent pair
availability, and the current first-failing reason.

Storage is capped at 512 emitted snapshots and 256 captured groups per
snapshot. The snapshot is reusable: no retained snapshot array is allocated;
completed snapshots are streamed once to stderr. Snapshots beyond 512 are
dropped and group lists beyond 256 are truncated. The reusable snapshot buffer
is approximately 256 * 7 * sizeof(int) plus metadata, under 8 KiB per call.
Output has no per-token logging and is bounded by 512 snapshot records plus one
summary. Snapshot residency is read only while holding the existing cache mutex;
captured busy, queued, distinct-slot and weight-representation fields are from
the same critical section. Unlock failure or cache-lock failure marks the
snapshot incomplete and never promotes it to resident or eligible.

The offline analyzer in `c/tests/analyze_c31_opportunity.py` strictly validates
mixed gateway logs and summaries. It separates width-compatible,
quantization/kernel-compatible, observed-resident, resident-and-available,
unknown/incomplete and measured-versus-exploratory candidates. Busy, queued,
missing integer-kernel evidence and incomplete cache snapshots are never
eligible. It does not treat 1+1, 8+8 or 16+16 as the full current eligibility
contract; 1+1 and asymmetric/intermediate pairs remain explicitly exploratory
unless independently supported. Results are hypothetical candidate counts,
not performance gains or cooperative completions.

## Qualification

Model-free C fixtures cover disabled no-op, enabled streaming, more than 32
groups, exact 512-observation ceiling, overflow at 513 observations,
256-group overflow, busy and queued groups, incomplete cache observations,
unsupported quantization, canonical output and cache/accounting preservation.
The strict analyzer has discriminating negative controls for missing integer
kernel evidence, busy/queued candidates, unsupported quantization and malformed
or inconsistent summaries. Normal and fail-fast ASan/UBSan qualification were
run from the committed source. ASan leak detection was disabled; no leak claim
is made.

## Next experiment

One subsequent real-model launch may run one observation-only campaign:
one server launch, one exclusive archive directory, independent launch
budget, and the accepted C31-01B benchmark mechanics reused unchanged.
Set `COLI_C31_DRY=0` and `COLI_C31_OPPORTUNITY_OBS=1`; use canonical
outputs only. The campaign must use five warm/measurement requests matching
the accepted C31-01B-R3 request shapes and process coverage, but its exclusive
evidence directory must be distinct from C31-01B-R2B live and C31-01B-R3
archives. Maximum budget: one launch and one server start/stop cycle.
Do not set a cooperative eligibility expansion, add a
performance gate, modify the historical runner, or reset C31-01B live
campaign state. The campaign must classify joint ordered widths and snapshot
residency; preserve explicit truncation/incomplete fields.
