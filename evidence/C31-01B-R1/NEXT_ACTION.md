# C31-01B-R1 — Recommended Next Action

## Recommendation: Clean Bounded Repeat with Corrected Evidence-Preserving Execution

### Reason for Repeat

The C31-01B experiment did not demonstrate cooperative participation due to strict eligibility constraints not being met by the workload. The refusal analysis shows:

1. **quant_family refusals (18):** Model quant family doesn't match GQ_IQ2_XXS/GQ_IQ3_XXS requirements
2. **prefix_width refusals (219):** Prefix widths outside 8-16 range (min=1, max=68)
3. **not_resident refusals (3):** Expert slots not resident

The experiment correctly stopped after the first experimental launch (Arm B) demonstrated zero cooperative pairs, per the assignment protocol.

However, to properly evaluate cooperative prefill performance, a repeat with a workload that meets eligibility is recommended.

### Minimum Necessary Launches

**2 launches** (A-B paired comparison):
- Launch 1: Arm A (canonical)
- Launch 2: Arm B (experimental)

This is sufficient to measure:
- Cold prefill TTFT difference
- Decode performance difference
- Correctness verification

### Required Runner Provenance Corrections

1. **Unique attempt directories:** Use timestamp-based unique IDs
2. **Refusal of existing directories:** Exit if attempt directory exists
3. **Persistent launch ledger:** Track budget consumption
4. **Explicit state tracking:** pending/running/completed/failed/interrupted
5. **Preservation of failed attempts:** No automatic cleanup

### Required Host-Readiness and Authorization Gates

1. Verify no inference processes running
2. Verify port 8001 clear
3. Verify memory pressure < 70%
4. Owner authorization before launch
5. 60-second cooldown between launches

### Required Normal Shutdown Evidence

1. SIGTERM to gateway
2. Engine stdin EOF
3. c31_summary in serve.log
4. Port closure verification
5. Resource snapshot post-shutdown

### Stop Conditions

Stop if:
- Zero completed cooperative pairs in experimental arm
- Correctness divergence detected
- Unsafe resource conditions
- Owner instruction to stop

### NOT Authorized

- No additional model launches in this assignment
- No C31 eligibility expansion
- No scheduler implementation
- No production source modifications
- C31-01C remains deferred

## Summary

The C31-01B experiment correctly identified that cooperative prefill was not demonstrated. A clean repeat with eligibility-aware workload design is recommended for C31-01C.
