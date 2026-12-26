# Measurements — C31-04B (Descriptive Only; One A/B Pair Is Not Performance Qualification)

## Arm A — Native Prefill Timing

| Artifact | Prefill (s) | TTFT (s) | Prompt Tokens | Decode ms/token | Decode tok/s | Total (s) |
|----------|------------|----------|---------------|-----------------|--------------|-----------|
| req-01-pattern | 11.34006 | 11.343373 | 560 | 62.76 | 15.93 | 23.40 |
| req-02-pattern | 11.724473 | 11.727913 | 560 | 62.83 | 15.92 | 23.79 |
| req-03-pattern | 12.228306 | 12.231916 | 560 | 65.38 | 15.29 | 24.79 |
| req-04-natural | 3.123993 | 3.126469 | 73 | 66.89 | 14.95 | 9.39 |
| req-05-natural | 2.241125 | 2.243660 | 73 | 62.62 | 15.97 | 8.28 |

## Arm B — Native Prefill Timing

| Artifact | Prefill (s) | TTFT (s) | Prompt Tokens |
|----------|------------|----------|---------------|
| req-01-pattern | 11.778934 | 11.782014 | 560 |
| req-02-pattern | 12.356720 | 12.360336 | 560 |
| req-03-pattern | 12.518662 | 12.522925 | 560 |
| req-04-natural | 2.739462 | 2.741795 | 73 |
| req-05-natural | 2.263973 | 2.266813 | 73 |

## Available Memory and Resource Observations
- System-wide memory free: 46% (pre-campaign), 80% (recheck)
- Swap used: 264.88 MB (unchanged throughout campaign)
- Pages free: 5171 (pre-A) → 29026 (post-A) → 5394 (pre-B) → 20980 (post-B)

## Disclaimer
These are descriptive measurements from one A/B pair, not statistically qualified performance. No speedup claim or production adoption.