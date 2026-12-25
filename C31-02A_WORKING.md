# C31-02A — Real-Workload Cooperation Opportunity Mapping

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

Storage is capped at 64 snapshots and 32 groups per snapshot. Snapshots beyond
the limit and group lists beyond 32 are explicitly truncated/dropped.
Snapshot residency is read under the existing cache mutex and is not promoted,
held, or used to change cache accounting or ownership.

The offline analyzer in `c/tests/analyze_c31_opportunity.py` evaluates current
8--16 prefix eligibility, 1--16 alternative widths supported by PRE-C31 task
shapes, adjacent pairs, symmetric/asymmetric widths, quantization, integer
support, and snapshot residency. Results are hypothetical candidate counts,
not performance gains or cooperative completions.

## Qualification

Model-free fixtures cover disabled no-op, canonical output preservation,
ordered reconstruction, candidate conservation, asymmetric widths,
nonresident groups, unsupported quantization, overflow/truncation, bounded
storage, and cache ownership/accounting. Normal and fail-fast ASan/UBSan
fixtures were run post-commit. ASan leak detection was disabled; no leak
claim is made.

## Next experiment

One subsequent real-model launch may run one observation-only campaign:
one server launch, one exclusive archive directory, independent launch
budget, and the accepted C31-01B benchmark mechanics reused unchanged.
Set `COLI_C31_DRY=0` and `COLI_C31_OPPORTUNITY_OBS=1`; use canonical
outputs only. Do not set a cooperative eligibility expansion, add a
performance gate, modify the historical runner, or reset C31-01B live
campaign state. The campaign must classify joint ordered widths and snapshot
residency; preserve explicit truncation/incomplete fields.
