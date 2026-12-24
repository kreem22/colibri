# C31-02A-R2 — Analyzer Closure and Observation Readiness

## F06

The corrected analyzer separates cache availability from hypothetical complete
eligibility. Busy, queued, distinct-slot, weight-representation and residency
fields do not become eligibility without quantization/kernel and width checks.
The current prefix and later adjacent pairs are reported separately. Global
restrictions mark candidates unknown; prefix-pair refusals are applied only to
the first pair. Aggregate records are computed from final candidate records.

## F07

Summary `observations`, `emitted`, `dropped`, `truncated` and `incomplete`
must reconcile exactly. `truncated` and `incomplete` equal snapshot flags.
Adjacent-pair metadata equals captured width-array length minus one. A summary
with 10000 truncated/incomplete records is rejected.

## F08

The deleted `C31-02A_WORKING.md` was restored from the permanent C31-02A
archive. The exact original failed transcript is preserved separately in
R2 evidence and archive with its original SHA256:
`c0b8656461a829ec6a6a5d3446c75d715a0137dd39d778a043b103584f6eb844`.

## Campaign readiness

The campaign adapter is a harmless fixture-only wrapper. It does not initialize
or execute a campaign. It pins `COLI_C31_DRY=0`,
`COLI_C31_OPPORTUNITY_OBS=1`, the accepted observer implementation and a newly
built binary identity. The R2B live campaign is untouched.
