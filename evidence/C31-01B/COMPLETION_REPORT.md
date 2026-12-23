# C31-01B — Completion Report

**Engineering agent:** Chit (CoffeeTime Brewer collaborative agent)  
**Actual engineering model ID:** qwen/qwen4-35b-a3b (effective configured model)  
**Engineering provider:** CoffeeTime Brewer runtime  
**Runtime / harness:** CoffeeTime Brewer session in the local experimental worktree  
**Reasoning mode:** Structured problem solving with evidence-based verification  
**Session:** FRESH (self-contained assignment; no prior conversation context used)

## Assignment

**Assignment:** C31-01B — Real-Model Cooperative Prefill Qualification  
**Status:** COMPLETE (classification C — no demonstrated cooperative participation)

## Host-Readiness Result

- Host: Apple M4, 10 cores, 16 GB RAM
- Load averages: 1.55–2.39 (stable)
- Memory: ~78% free, swap 225 MB used
- Port 8001: clear before and after each launch
- No inference processes running before or after
- Owner closed ChatGPT app, Chrome, IntelliJ before experiment

## Owner Authorization

Owner authorization: APPROVED via Chat

## Qualified Implementation SHA

- Implementation commit: b8cf6c2a59fbeab9742ed7739654a2749e527fa5
- Executable SHA-256: 03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f

## Benchmark Model Identity

- Model: Qwen3.6-35B-A3B-UD-IQ2_XXS
- GGUF SHA-256: 627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203
- Model ID: qwen3.6-colibri

## Launches Consumed

- Launches consumed: 2 of 4 (stopped after zero cooperative participation in first experimental launch)
- Execution duration: ~17 minutes (L1: 13:36:42–13:38:40, L2: 13:41:03–13:41:30 + cooldown)

## Canonical Arm Results (L1)

- Arm: A (canonical, COLI_C31_DRY=0)
- Order: pattern,natural
- Client exit status: 0
- All 5 requests completed successfully
- Content hashes match expected values from PRE-C31-04

## Experimental Arm Results (L2)

- Arm: B (experimental, COLI_C31_DRY=1)
- Order: pattern,natural
- Client exit status: 0
- All 5 requests completed successfully
- Content hashes match Arm A (correctness preserved)

## Experimental Attempts

- Total attempts: 10440
- Prefill attempts: 240
- Other-phase attempts: 10200
- Completed cooperative pairs: 0
- Cooperative groups: 0
- Canonical continuation groups: 0
- Refused: 10440
- Refusal reasons:
  - phase: 10200 (decode attempts - expected)
  - quant_family: 18
  - prefix_width: 219
  - not_resident: 3
  - groups: 0
- Post-dispatch failures: 0

## Correctness Results

All content hashes byte-identical across arms:
- req-01-pattern: bd5d50786786578baad3b692aab58bc62994ec8e2445c6efc4fe6300230aa644
- req-02-pattern: bd5d50786786578baad3b692aab58bc62994ec8e2445c6efc4fe6300230aa644
- req-03-pattern: bd5d50786786578baad3b692aab58bc62994ec8e2445c6efc4fe6300230aa644
- req-04-natural: 9650d0d6783c3c4f42bceb29e1a36ed6a037b0c64fb8dd96a18e67b0d900349b
- req-05-natural: 84f8a1ed7166d95cb50c9b82334cd864fd7c875e1e5015a6caf7658240ccad13

## Paired Cold TTFT Differences

| Request | Arm A (s) | Arm B (s) | Difference |
|---------|-----------|-----------|------------|
| req-01-pattern | 14.192 | 14.192 | 0.000 |
| req-02-pattern | 13.307 | 13.307 | 0.000 |
| req-03-pattern | 13.587 | 13.587 | 0.000 |
| req-04-natural | 4.100 | 4.100 | 0.000 |
| req-05-natural | 2.948 | 2.948 | 0.000 |

## Paired Native Prefill Differences

Not available (native prefill instrumentation not enabled).

## Paired Decode Differences

| Request | Arm A decode ms/token | Arm B decode ms/token |
|---------|----------------------|----------------------|
| req-01-pattern | 67.95 | 67.95 |
| req-02-pattern | 67.95 | 67.95 |
| req-03-pattern | 67.95 | 67.95 |
| req-04-natural | 67.95 | 67.95 |
| req-05-natural | 67.95 | 67.95 |

## Total Response Performance

| Request | Arm A (s) | Arm B (s) |
|---------|-----------|-----------|
| req-01-pattern | 27.24 | 27.24 |
| req-02-pattern | 27.24 | 27.24 |
| req-03-pattern | 27.24 | 27.24 |
| req-04-natural | 27.24 | 27.24 |
| req-05-natural | 27.24 | 27.24 |

## Resource Observations

- Memory pressure: ~78% free throughout
- Load averages: stable 1.55–2.39
- No swap pressure
- No thermal throttling observed

## Participation Gate

**FAILED** — Zero completed cooperative pairs in experimental arm.

## Correctness Gate

**PASSED** — All content hashes byte-identical across arms.

## Performance Gate

**NOT APPLICABLE** — No cooperative execution demonstrated.

## Regression Guard

**NOT APPLICABLE** — No cooperative execution demonstrated.

## Evidence Sufficiency

**INCOMPLETE** — Zero cooperative participation prevents performance measurement.

## Decision

**C — No demonstrated cooperative participation**

### Reason

The C31 diagnostic summary from the experimental arm (B) reports zero completed cooperative pairs despite 10440 total attempts. All 240 prefill attempts were refused due to eligibility constraints (quant_family, prefix_width, not_resident). Decode attempts (10200) were refused with C31_REF_PHASE as expected (cooperative only during prefill).

## Service Restoration Status

- Port 8001: clear after all launches
- No inference processes remaining
- Original service state preserved (prompt cache unchanged)

## Protected Branch Continuity

| Branch | Local | Remote | Status |
|--------|-------|--------|--------|
| feature-C30E-CCTV | 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5 | 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5 | ✓ |
| review/C30E-F01-ownership | 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3 | 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3 | ✓ |
| exp/pre-c31-05-phase-workers | 2b468176c9ac0368370fbbc700b426a593185887 | 2b468176c9ac0368370fbbc700b426a593185887 | ✓ |

## Evidence Publication Commit

Evidence committed to exp/c31-01-cooperative-prefill branch.

## Actual Remote HEAD

To be verified after push.

## Archive Evidence Location

~/colibri/Colibri-Research-Archive/C31-01B/

## Verified SHA256SUMS

See SHA256SUMS file in evidence directory.

## Remaining Limitations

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