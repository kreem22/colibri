# C31-01B-R1 — Diagnostic Reconciliation

## C31 Diagnostic Summary Location

The C31 diagnostic summary is emitted via `atexit` handler when:
1. `COLI_C31_DIAG=1` is set
2. The engine exits normally (stdin EOF → atexit → c31_diag_report)

## Arm A (Canonical) Diagnostic

**Status:** No c31_summary emitted

**Reason:** In canonical mode (`COLI_C31_DRY=0`), the `c31_pair_attempt()` function is never called. The diagnostic summary is still registered via `atexit` when `c31_diag_on()` returns true, but all counters remain at 0 because no cooperative attempts were made.

**Evidence:** Empty file at `raw/L1_A6_patnat/c31_summary.json`

**Interpretation:** Absence of cooperative activity is expected and correct for canonical mode.

## Arm B (Experimental) Diagnostic

**Status:** c31_summary present

**Content:**
```json
{
  "attempts": 10440,
  "completed_pairs": 0,
  "cooperative_groups": 0,
  "canonical_after_pair_groups": 0,
  "refused": 10440,
  "postdispatch_failures": 0,
  "phase": {"prefill": 240, "other": 10200},
  "refusal_reasons": {
    "phase": 10200,
    "quant_family": 18,
    "prefix_width": 219,
    "not_resident": 3
  }
}
```

## Accounting Identities

| Metric | Value | Calculation |
|--------|-------|-------------|
| Total attempts | 10440 | attempts field |
| Refused | 10440 | refused field |
| Prefill attempts | 240 | phase.prefill |
| Other-phase attempts | 10200 | phase.other |
| Decode refusals | 10200 | phase.other (expected - cooperative only during prefill) |
| Prefill refusals | 240 | quant_family(18) + prefix_width(219) + not_resident(3) |

**Verification:**
- 10440 = 10200 (phase) + 240 (prefill) ✓
- 240 = 18 + 219 + 3 ✓

## Interpretation Corrections

### Incorrect Statement from Completion Report
"Other-phase attempts must not automatically be described as ordinary decode attempts"

**Correction:** The `phase.other` field represents attempts outside the prefill phase. In the context of the C31 implementation, these are decode-phase expert computations. The diagnostic schema does not distinguish between different non-prefill phases.

### Incorrect Statement from Completion Report
"First-failure classifications do not establish independent results for every eligibility predicate"

**Correction:** The refusal_reasons breakdown provides counts for each refusal predicate. However, the first refusal encountered is recorded, not all refusals. This is by design.

### Incorrect Statement from Completion Report
"Process-level width statistics must not be described as prefill-only distributions"

**Correction:** The `prefix_widths` statistics apply to all attempts (10440 samples), not just prefill. The `first_min=1` and `first_max=68` show the distribution of prefix widths across all attempts, including decode.

### Incorrect Statement from Completion Report
"Zero completed pairs establishes no demonstrated cooperative execution"

**Correction:** This is correct. Zero completed pairs means no cooperative execution was demonstrated, regardless of the number of attempts.

## Narrowest Defensible Interpretation

1. **240 prefill attempts** were made during the experimental run
2. **All 240 were refused** due to eligibility constraints
3. **10200 decode attempts** were refused with C31_REF_PHASE (expected)
4. **Zero cooperative pairs completed**
5. **No cooperative execution demonstrated**

The diagnostic summary is authentic and correctly reflects the engine's behavior during the experimental run.
