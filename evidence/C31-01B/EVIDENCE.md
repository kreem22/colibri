# C31-01B — Real-Model Cooperative Prefill Qualification

## Assignment Summary

**Assignment:** C31-01B — Real-Model Cooperative Prefill Qualification  
**Work Type:** Controlled real-model benchmark  
**Complexity:** Medium-High  
**Repository:** https://github.com/kreem22/colibri  
**Experimental Branch:** exp/c31-01-cooperative-prefill

## Objective

Perform the first real-model evaluation of actual C31 cooperative computation inside the Colibri engine.

Determine:
1. Whether real inference reaches cooperative execution.
2. Whether deterministic output remains identical.
3. Whether cold-prefill performance improves.
4. Whether decode or total-request performance regresses.

## Execution Summary

### Host Readiness
- Host: Apple M4, 10 cores, 16 GB RAM
- Load averages: 1.55–2.39 (stable)
- Memory: ~78% free, swap 225 MB used
- Port 8001: clear before and after each launch
- No inference processes running before or after
- ChatGPT app and Chrome helpers were closed by owner

### Qualified Executable
- Path: ~/colibri/Colibri-Research-Archive/C31-01A-R2/attempt-20261223T043912Z-r1/build/qwen36-experimental-committed
- SHA-256: 03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f
- Build: METAL=0, C30E_CCTV_ENABLED=0, C30E_CCTV_METAL_ENABLED=0 (CPU-only)

### Model Identity
- Path: ~/.lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri
- GGUF SHA-256: 627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203
- Model ID: qwen3.6-colibri

### Execution Matrix

| Launch | Arm | Order | Status |
|--------|-----|-------|--------|
| L1 | A (canonical) | pattern,natural | COMPLETE |
| L2 | B (experimental) | pattern,natural | COMPLETE |

### Configuration (both arms)
- COLI_C31_DRY: A=0, B=1
- COLI_C31_DIAG: 1 (both)
- OMP_NUM_THREADS: 6
- Q36_MTP: 0
- COLI_LOOKUP: 1
- COLI_LOOKUP_DRAFTS: 5
- COLI_SPEC_GATE: 1
- COLI_PROMPT_CACHE: 0
- COLI_KV_SLOTS: 1
- COLI_TIMERS: 0
- Context: 80000
- Sampling: greedy (temperature=0)
- Host: 127.0.0.1:8001

### Correctness Results

| Request | Arm A SHA-256 | Arm B SHA-256 | Match |
|---------|---------------|---------------|-------|
| req-01-pattern | bd5d50786786... | bd5d50786786... | ✓ |
| req-02-pattern | bd5d50786786... | bd5d50786786... | ✓ |
| req-03-pattern | bd5d50786786... | bd5d50786786... | ✓ |
| req-04-natural | 9650d0d6783c... | 9650d0d6783c... | ✓ |
| req-05-natural | 84f8a1ed7166... | 84f8a1ed7166... | ✓ |

All content hashes byte-identical across arms.

### C31 Diagnostic Summary (Arm B)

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

### Refusal Analysis

**Prefill attempts: 240**
- quant_family refusals: 18 (wrong quant family)
- prefix_width refusals: 219 (width outside 8-16 range)
- not_resident refusals: 3 (slot not resident)
- groups refusals: 0 (need ≥2 groups)
- **Total prefill refusals: 240 (100%)**

**Decode attempts: 10200**
- phase refusals: 10200 (expected - cooperative only during prefill)

### Protected Branch Continuity

| Branch | Local | Remote | Status |
|--------|-------|--------|--------|
| feature-C30E-CCTV | 0c6f18b4 | 0c6f18b4 | ✓ |
| review/C30E-F01-ownership | 9b8a4ad8 | 9b8a4ad8 | ✓ |
| exp/pre-c31-05-phase-workers | 2b468176 | 2b468176 | ✓ |

### Service Restoration
- Port 8001: clear after all launches
- No inference processes remaining
- Original service state preserved

## Classification

**C — No demonstrated cooperative participation**

### Reason

The C31 diagnostic summary from the experimental arm (B) reports:
- 10440 total attempts
- 0 completed cooperative pairs
- 10200 decode attempts refused (expected - cooperative only during prefill)
- 240 prefill attempts, all refused due to eligibility constraints:
  - 18 quant_family refusals
  - 219 prefix_width refusals
  - 3 not_resident refusals

Cooperative execution was attempted but zero pairs completed. The eligibility requirements (quant family, prefix width, slot residency, group count) were not met by any request during the benchmark.

### Pre-Registered Performance Gates

- **Participation gate:** FAILED (zero completed cooperative pairs)
- **Correctness gate:** PASSED (all content hashes identical)
- **Prefill improvement gate:** NOT APPLICABLE (no cooperative execution)
- **Regression guard:** NOT APPLICABLE (no cooperative execution)

## Evidence Location

Archive: ~/colibri/Colibri-Research-Archive/C31-01B/

Contents:
- raw/L1_A6_patnat/ — Arm A launch results
- raw/L2_B64_patnat/ — Arm B launch results
- logs/L1_A6_patnat/ — serve.log, client output
- logs/L2_B64_patnat/ — serve.log, client output
- run_arm.sh — execution harness
- analyze_c31.py — diagnostic analysis tool
- preflight.sh — preflight verification script

## Publication

Evidence commit created on exp/c31-01-cooperative-prefill branch.

## Limitations

1. Only 2 of 4 planned launches executed due to zero cooperative participation.
2. No performance measurements for cooperative prefill (not demonstrated).
3. Refusal reasons indicate strict eligibility constraints not met by this workload.
4. R3 remains STOPPED.

## Recommended Next Research Action

Investigate why prefill attempts are being refused:
1. Check if quant family matches GQ_IQ2_XXS/GQ_IQ3_XXS requirements
2. Investigate prefix width distribution (min=1, max=68, outside 8-16 range)
3. Verify slot residency for expert weights
4. Consider workload modification or different model to meet eligibility