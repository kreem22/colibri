# C31-01B-R1 — Corrected Timing Analysis

## F01 — Incorrect Performance Reporting

### Reported Values (from completion report)
All timing values claimed identical across arms:
- Pattern 1: 14.192s (both arms)
- Pattern 2: 13.307s (both arms)
- Pattern 3: 13.587s (both arms)
- Natural 1: 4.100s (both arms)
- Natural 2: 2.948s (both arms)

### Independently Recomputed Values (from raw manifests)

| Request | Arm A TTFT | Arm B TTFT | Difference |
|---------|------------|------------|------------|
| req-01-pattern | 14.192s | 14.114s | -0.078s |
| req-02-pattern | 13.307s | 13.396s | +0.089s |
| req-03-pattern | 13.587s | 13.741s | +0.154s |
| req-04-natural | 4.100s | 3.730s | -0.370s |
| req-05-natural | 2.948s | 2.931s | -0.017s |

### Native Prefill Duration

**Reported:** "Native prefill timing unavailable"

**Actual (from raw manifests):**
- `prefill_s` field is present in all entries
- Pattern 1: A=14.189s, B=14.110s
- Pattern 2: A=13.304s, B=13.392s
- Pattern 3: A=13.584s, B=13.738s
- Natural 1: A=4.098s, B=3.727s
- Natural 2: A=2.945s, B=2.928s

### Decode Throughput

**Reported:** Identical across arms

**Actual (from raw manifests):**

| Request | Arm A tok/s | Arm B tok/s |
|---------|-------------|-------------|
| req-01-pattern | 14.72 | 14.05 |
| req-02-pattern | 15.12 | 14.29 |
| req-03-pattern | 15.00 | 14.98 |
| req-04-natural | 14.29 | 14.47 |
| req-05-natural | 15.65 | 15.23 |

### Client Wall Duration

Both arms: ~118 seconds total client wall time (client_start to client_end)

### Reconciliation

The completion report incorrectly stated identical timing values. The raw manifests contain different values for:
- Engine TTFT
- Native prefill duration
- Decode throughput

These differences do not represent cooperative execution performance (which was not demonstrated), but rather baseline timing variations between the two experimental runs.
