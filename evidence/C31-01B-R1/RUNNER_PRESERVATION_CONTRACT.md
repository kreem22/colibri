# C31-01B-R1 — Runner Preservation Contract

## Identified Overwrite Risk

The C31-01B runner (`run_arm.sh`) uses:
```bash
mkdir -p "$RUN" "$LOG"
```

This permits an existing attempt directory to be reused during resumed or repeated execution.

### Artifacts at Risk of Overwrite

| Artifact | Path Pattern | Risk |
|----------|--------------|------|
| c31_summary.json | $RUN/c31_summary.json | High |
| launch_status.json | $RUN/launch_status.json | High |
| manifest.json | $RUN/manifest.json | High |
| req-XX-*.json | $RUN/req-XX-*.json | High |
| client.out | $LOG/client.out | High |
| client.err | $LOG/client.err | High |
| serve.log | $LOG/serve.log | High |
| phase_workers_diag.txt | $LOG/phase_workers_diag.txt | High |
| pre-resources.txt | $LOG/pre-resources.txt | Medium |
| post-resources.txt | $LOG/post-resources.txt | Medium |

### Current Evidence Status

The surviving evidence establishes that no overwrite occurred during this execution window:
- Launch timestamps are sequential and non-overlapping
- Launch status records show different start/end times
- Manifest files contain different content hashes
- No evidence of duplicate or missing requests

However, the runner design does not prevent future overwrites.

## Proposed Evidence-Preserving Runner Contract

### 1. Unique Attempt Directories
```bash
# Generate unique attempt ID
TIMESTAMP=$(date -u +%Y%m%dT%H%M%SZ)
ATTEMPT_ID="${TAG}_${TIMESTAMP}"
RUN="$ARCH/raw/$ATTEMPT_ID"
LOG="$ARCH/logs/$ATTEMPT_ID"

# Refuse if directory exists
if [ -d "$RUN" ] || [ -d "$LOG" ]; then
  echo "ATTEMPT_EXISTS: $ATTEMPT_ID already exists"
  exit 1
fi
```

### 2. Refusal of Existing Attempt Identifiers
- Launch tags must be unique
- Runner exits with error if attempt directory exists
- No silent overwrite

### 3. Persistent Append-Only Launch Ledger
```bash
LEDGER="$ARCH/launch_ledger.json"
# Append each launch record, never modify existing entries
```

### 4. Launch-Budget Consumption Recorded Before Dispatch
```bash
# Record budget consumption before model launch
echo "{\"launch\":$COUNT,\"arm\":\"$ARM\",\"timestamp\":\"$START_UTC\"}" >> "$LEDGER"
```

### 5. Explicit Attempt States
```json
{
  "attempt_id": "L1_A6_patnat_20261223T133642Z",
  "state": "pending|running|completed|failed|interrupted",
  "arm": "A|B",
  "c31_dry": 0|1,
  "start_utc": "...",
  "end_utc": "...",
  "exit_status": 0|1,
  "c31_summary": {...}
}
```

### 6. Preservation of Failed and Interrupted Attempts
- Failed launches still produce evidence
- Interrupted launches preserve partial logs
- No automatic cleanup of failed attempts

### 7. Safe Continuation Without Resetting Launch Budget
- Budget tracked in persistent ledger
- Resume reads current budget state
- No silent budget reset

## Design Only

This is a design proposal. No modifications to the benchmark runner are authorized.

## Current Evidence Sufficiency

The existing evidence is sufficient for this audit because:
1. Sequential execution with no overlap
2. Different timestamps in launch records
3. Different content in manifest files
4. No indication of directory reuse

However, the runner design flaw remains a risk for future experiments.
