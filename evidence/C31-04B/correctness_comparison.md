# Correctness Comparison — C31-04B

## All Five Requests Per Arm
- Arm A: req-01-pattern, req-02-pattern, req-03-pattern, req-04-natural, req-05-natural — all completed ✅
- Arm B: req-01-pattern, req-02-pattern, req-03-pattern, req-04-natural, req-05-natural — all completed ✅

## Historical Canonical Prompt/Content Identities
All prompt_sha256 and content_sha256 values match the canonical manifest (evidence/C31-01B-R3/A/manifest.json) for both arms:

| Artifact | Prompt SHA-256 | Content SHA-256 | Finish Reason | Tokens (C/P/T) |
|----------|---------------|-----------------|---------------|----------------|
| req-01-pattern | 71ebabf3... | bd5d5078... | length | 192/560/752 |
| req-02-pattern | c64116a6... | bd5d5078... | length | 192/560/752 |
| req-03-pattern | 1cb2fe8b... | bd5d5078... | length | 192/560/752 |
| req-04-natural | 0e0399d8... | 9650d0d6... | length | 96/73/169 |
| req-05-natural | 31fdfe27... | 84f8a1ed... | length | 96/73/169 |

## Identical Deterministic Outputs (Arm A vs Arm B)
All five content_sha256 values are identical between Arm A and Arm B:
- req-01: bd5d5078... = bd5d5078... ✅
- req-02: bd5d5078... = bd5d5078... ✅
- req-03: bd5d5078... = bd5d5078... ✅
- req-04: 9650d0d6... = 9650d0d6... ✅
- req-05: 84f8a1ed... = 84f8a1ed... ✅

## Identical Token Counts and Finish Conditions
All five requests show identical usage (completion_tokens, prompt_tokens, total_tokens) and finish_reason="length" in both arms ✅

## Cold Request States
- reused_prompt_tokens: 0 for all requests in both arms ✅
- prefix_reuse_source: "none" for all requests ✅

## Client, Gateway, and Engine Exit Outcomes
### Arm A
- engine_exit: 0, client_exit: 0, gateway_exit: 0 ✅
- Engine lifecycle: started (PID 82567) → closed (returncode 0) ✅

### Arm B
- engine_exit: 0, client_exit: 0, gateway_exit: 0 ✅
- Engine lifecycle: started (PID 84207) → closed (returncode 0) ✅

## Service and Prompt-Cache Restoration
- Arm A: restored=true ✅
- Arm B: restored=true ✅
- Cache file SHA-256 values identical between arms (all 8 pfx_*.bin files) ✅

## Conclusion
Correctness checks passed for both arms. Canonical deterministic output preserved.