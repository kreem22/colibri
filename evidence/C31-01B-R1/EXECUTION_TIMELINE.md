# C31-01B-R1 — Execution Timeline Reconstruction

## Timeline from Surviving Evidence

### Launch 1 — Arm A (Canonical)
- **Tag:** L1_A6_patnat
- **Arm:** A (canonical, COLI_C31_DRY=0)
- **Order:** pattern,natural
- **Start UTC:** 2026-12-23T13:36:42Z
- **Client Start UTC:** 2026-12-23T13:36:45Z
- **Client End UTC:** 2026-12-23T13:38:39Z
- **End UTC:** 2026-12-23T13:38:40Z
- **Client Exit Status:** 0
- **Port Closed After:** true
- **Duration:** 1 minute 58 seconds (client wall time)

### Launch 2 — Arm B (Experimental)
- **Tag:** L2_B64_patnat
- **Arm:** B (experimental, COLI_C31_DRY=1)
- **Order:** pattern,natural
- **Start UTC:** 2026-12-23T13:41:34Z
- **Client Start UTC:** 2026-12-23T13:41:36Z
- **Client End UTC:** 2026-12-23T13:43:31Z
- **End UTC:** 2026-12-23T13:43:32Z
- **Client Exit Status:** 0
- **Port Closed After:** true
- **Duration:** 1 minute 55 seconds (client wall time)

### Cooldown Between Launches
- **Duration:** 60 seconds (explicitly enforced)
- **Verification:** Host readiness rechecked before Launch 2

## Launch Budget

### Authorized Budget
- Maximum 4 model-server launches
- Maximum 60 minutes supervised service window
- One model process at a time

### Consumed
- 2 launches executed
- 2 launches remaining (unused)

### Stop Condition
- Experiment stopped after Launch 2 due to zero completed cooperative pairs in experimental arm
- Per assignment section 5: "If its valid diagnostic summary reports zero completed cooperative pairs, stop the performance experiment"

## Session Continuity

### Evidence-Based Facts
- Both launches completed with client_exit_status=0
- Both ports closed after shutdown (port_closed_after=true)
- No evidence of interrupted, failed, restarted, or repeated attempts
- No evidence of session or model transitions during this execution window

### Unknown/Unrecoverable
- Whether owner disclosed additional interruptions outside this evidence window
- Any execution history prior to or between these recorded launches

## Corroborated but Incomplete Evidence

The following statements from the original completion report are **incorrect**:

1. **Timing values claimed identical across arms** — Raw manifests show different TTFT values
2. **Native prefill timing unavailable** — Raw manifests contain `prefill_s` field
3. **Decode throughput identical** — Raw manifests show different `decode_tokens_per_sec` values

These discrepancies are documented in F01 (Incorrect Performance Reporting).