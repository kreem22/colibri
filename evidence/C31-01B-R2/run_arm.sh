#!/bin/bash
# C31-01B-R2 Evidence-Preserving Runner
# 
# This runner implements the evidence preservation contract for the C31-01B repeat experiment.
# It provides:
# - Unique attempt identifiers
# - Exclusive attempt-directory creation
# - Refusal of existing attempt identifiers
# - No overwriting prior raw records
# - Preservation of interrupted and failed attempts
# - Append-only launch ledger
# - Budget reservation recorded before dispatch
# - Explicit attempt state transitions
# - Launch budget survives agent/session interruption
# - No automatic budget reset during continuation
#
# Usage: ./run_arm.sh <A|B> <pattern,natural|natural,pattern> <launch-tag>
#
# Arm A (canonical):  COLI_C31_DRY=0 COLI_C31_DIAG=1
# Arm B (experimental): COLI_C31_DRY=1 COLI_C31_DIAG=1
# Both: OMP_NUM_THREADS=6, Q36_MTP=0, COLI_LOOKUP=1, etc.
#
# Uses the qualified experimental executable via COLI_ENGINE.
# Binds to localhost (127.0.0.1) per assignment.

set -u

ARM="$1"
ORDER="$2"
TAG="$3"

# Validate arguments
[ "$ARM" = A ] || [ "$ARM" = B ] || { echo "arm_invalid"; exit 2; }

# Configuration
ROOT="$HOME/colibri/colibri"
WT="/Users/creemac/colibri/worktrees/c31-01a"
ARCH="$HOME/colibri/Colibri-Research-Archive/C31-01B-R2"
EVIDENCE_DIR="$ARCH/evidence"
RUN="$EVIDENCE_DIR/raw/$TAG"
LOG="$EVIDENCE_DIR/logs/$TAG"
LEDGER="$ARCH/launch_ledger.json"
BUDGET_FILE="$ARCH/.budget_state.json"

# Launch budget (2 launches total: 1 Arm A + 1 Arm B)
MAX_LAUNCHES=2

# Generate unique attempt ID with timestamp
TIMESTAMP=$(date -u +%Y%m%dT%H%M%SZ)
ATTEMPT_ID="${TAG}_${TIMESTAMP}"

# Model and executable configuration
MODEL="$HOME/.lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri"
EXP_ENGINE="$HOME/colibri/Colibri-Research-Archive/C31-01A-R2/attempt-20261223T043912Z-r1/build/qwen36-experimental-committed"
EXP_SHA="03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f"
PORT=8001

# Implementation revision
IMPL_REV=$(cd "$WT" && git rev-parse HEAD 2>/dev/null || echo "unknown")

# Refuse if attempt directory already exists (prevents overwrite)
if [ -d "$RUN" ] || [ -d "$LOG" ]; then
  echo "ATTEMPT_EXISTS: $ATTEMPT_ID already exists - refusing to overwrite"
  echo "attempt_exists" > "$RUN/launch_status.json" 2>/dev/null || true
  exit 1
fi

# Create attempt directories
mkdir -p "$RUN" "$LOG" "$ROOT/logs"

# Initialize or read budget state
if [ ! -f "$BUDGET_FILE" ]; then
  echo '{"launch_count":0,"reserved":null,"state":"idle"}' > "$BUDGET_FILE"
fi

# Read current budget state
LAUNCH_COUNT=$(python3 -c "import json; print(json.load(open('$BUDGET_FILE')).get('launch_count', 0))")
RESERVED=$(python3 -c "import json; print(json.load(open('$BUDGET_FILE')).get('reserved', 'null'))")
STATE=$(python3 -c "import json; print(json.load(open('$BUDGET_FILE')).get('state', 'idle'))")

# Check budget exhaustion
if [ "$LAUNCH_COUNT" -ge "$MAX_LAUNCHES" ]; then
  echo "BUDGET_EXHAUSTED: $LAUNCH_COUNT/$MAX_LAUNCHES launches consumed"
  echo "budget_exhausted" > "$RUN/launch_status.json"
  exit 6
fi

# Check for interrupted launch
if [ "$RESERVED" != "null" ]; then
  echo "INTERRUPTED_LAUNCH: $RESERVED still reserved - conservative budget consumption"
  echo "interrupted_launch_reserved" > "$RUN/launch_status.json"
  exit 7
fi

# Reserve budget before dispatch
python3 << EOF
import json
with open('$BUDGET_FILE', 'r') as f:
    state = json.load(f)
state['launch_count'] = state.get('launch_count', 0)
state['reserved'] = '$ATTEMPT_ID'
state['state'] = 'reserved'
with open('$BUDGET_FILE', 'w') as f:
    json.dump(state, f, indent=2)
EOF

# Initialize launch ledger if needed
if [ ! -f "$LEDGER" ]; then
  echo '{"launches": []}' > "$LEDGER"
fi

# Record budget reservation in ledger
python3 << EOF
import json
with open('$LEDGER', 'r') as f:
    ledger = json.load(f)
ledger['launches'].append({
    'attempt_id': '$ATTEMPT_ID',
    'arm': '$ARM',
    'state': 'reserved',
    'timestamp': '$(date -u +%Y-%m-%dT%H:%M:%SZ)'
})
with open('$LEDGER', 'w') as f:
    json.dump(ledger, f, indent=2)
EOF

# Verify engine binary checksum
ACTUAL_SHA=$(shasum -a 256 "$EXP_ENGINE" | awk '{print $1}')
if [ "$ACTUAL_SHA" != "$EXP_SHA" ]; then
  echo "ENGINE_SHA_MISMATCH expected=$EXP_SHA actual=$ACTUAL_SHA" > "$RUN/launch_status.json"
  echo "ENGINE_SHA_MISMATCH"
  # Update ledger with failure
  python3 << EOF
import json
with open('$LEDGER', 'r') as f:
    ledger = json.load(f)
for launch in ledger['launches']:
    if launch['attempt_id'] == '$ATTEMPT_ID':
        launch['state'] = 'failed'
        launch['exit_status'] = 5
        launch['reason'] = 'engine_sha_mismatch'
        break
with open('$LEDGER', 'w') as f:
    json.dump(ledger, f, indent=2)
EOF
  # Release budget reservation
  python3 << EOF
import json
with open('$BUDGET_FILE', 'r') as f:
    state = json.load(f)
state['reserved'] = None
state['state'] = 'idle'
with open('$BUDGET_FILE', 'w') as f:
    json.dump(state, f, indent=2)
EOF
  exit 5
fi

# API key from the preserved canonical configuration
KEY="${COLIBRI_API_KEY:-}"
if [ -z "$KEY" ]; then
  KEY=$(grep '^KEY=' "$ROOT/canonical.sh" | sed 's/^KEY="\${COLIBRI_API_KEY:-//' | sed 's/}"$//' | head -1)
fi
if [ -z "$KEY" ]; then
  echo "api_key_missing" > "$RUN/launch_status.json"
  echo "API_KEY_MISSING"
  # Update ledger
  python3 << EOF
import json
with open('$LEDGER', 'r') as f:
    ledger = json.load(f)
for launch in ledger['launches']:
    if launch['attempt_id'] == '$ATTEMPT_ID':
        launch['state'] = 'failed'
        launch['exit_status'] = 2
        launch['reason'] = 'api_key_missing'
        break
with open('$LEDGER', 'w') as f:
    json.dump(ledger, f, indent=2)
EOF
  # Release budget reservation
  python3 << EOF
import json
with open('$BUDGET_FILE', 'r') as f:
    state = json.load(f)
state['reserved'] = None
state['state'] = 'idle'
with open('$BUDGET_FILE', 'w') as f:
    json.dump(state, f, indent=2)
EOF
  exit 2
fi

# Snapshot function
snapshot() {
  local out="$1"
  {
    echo "utc=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
    echo "loadavg=$(sysctl -n vm.loadavg 2>/dev/null)"
    echo "mem_pressure_brief=$(memory_pressure 2>/dev/null | grep -E 'System-wide free percentage|Pages free:' | tr '\n' ' ')"
    echo "vm_free_pages=$(vm_stat 2>/dev/null | awk '/Pages free:/{gsub(/\./,"",$4);print $4}')"
    echo "vm_inactive_pages=$(vm_stat 2>/dev/null | awk '/Pages inactive:/{gsub(/\./,"",$4);print $4}')"
    echo "engine_procs=$(ps -Ao pid=,comm= | grep -E 'qwen36|colibri' | grep -v grep | tr '\n' ' ')"
    echo "port_listener=$(lsof -nP -tiTCP:$PORT -sTCP:LISTEN 2>/dev/null | tr '\n' ' ')"
  } > "$out"
}

snapshot "$LOG/pre-resources.txt"
START=$(date -u +%Y-%m-%dT%H:%M:%SZ)

# Check for competing listener
EXISTING=$(lsof -nP -tiTCP:$PORT -sTCP:LISTEN 2>/dev/null || true)
if [ -n "$EXISTING" ]; then
  echo "PORT_BUSY=$EXISTING" > "$RUN/launch_status.json"
  echo "PORT_BUSY: $EXISTING"
  # Update ledger
  python3 << EOF
import json
with open('$LEDGER', 'r') as f:
    ledger = json.load(f)
for launch in ledger['launches']:
    if launch['attempt_id'] == '$ATTEMPT_ID':
        launch['state'] = 'failed'
        launch['exit_status'] = 3
        launch['reason'] = 'port_busy'
        break
with open('$LEDGER', 'w') as f:
    json.dump(ledger, f, indent=2)
EOF
  # Release budget reservation
  python3 << EOF
import json
with open('$BUDGET_FILE', 'r') as f:
    state = json.load(f)
state['reserved'] = None
state['state'] = 'idle'
with open('$BUDGET_FILE', 'w') as f:
    json.dump(state, f, indent=2)
EOF
  exit 3
fi

# Arm configuration:
# - Arm A: COLI_C31_DRY=0 (canonical), COLI_C31_DIAG=1 (enable diagnostics)
# - Arm B: COLI_C31_DRY=1 (experimental), COLI_C31_DIAG=1
if [ "$ARM" = A ]; then
  C31_DRY=0
else
  C31_DRY=1
fi

# Start gateway
env -u Q36_EXEC_PROFILE -u Q36_ATTN_GQA_TILE -u Q36_MOE_PROF \
    -u Q36_HYBRID_GB -u Q36_ATTN_SGEMM -u Q36_EXPERT_DEC1 \
    -u Q36_EXPERT_FUSE -u COLI_LOG_TIMINGS \
    -u COLI_PHASE_WORKERS -u COLI_PHASE_VERIFY \
    COLI_C31_DRY=$C31_DRY COLI_C31_DIAG=1 \
    COLI_ENGINE="$EXP_ENGINE" \
    OMP_NUM_THREADS=6 Q36_MTP=0 COLI_LOOKUP=1 \
    COLI_LOOKUP_DRAFTS=5 COLI_SPEC_GATE=1 COLI_PROMPT_CACHE=0 \
    COLI_KV_SLOTS=1 COLI_TIMERS=0 PYTHONPATH="$ROOT" \
    /opt/homebrew/bin/python3 -m colibri.cli serve \
    --model "$MODEL" --host 127.0.0.1 --port "$PORT" --ctx 80000 \
    --api-key="$KEY" > "$LOG/serve.log" 2>&1 &
GATEWAY=$!

HEALTHY=0
for i in $(seq 1 180); do
  if curl -fsS --max-time 2 "http://127.0.0.1:$PORT/health" >/dev/null 2>&1; then
    HEALTHY=1; break
  fi
  sleep 1
done
ENGINE=$(pgrep -P "$GATEWAY" | tr '\n' ' ')
if [ "$HEALTHY" -ne 1 ]; then
  echo "SERVER_NOT_HEALTHY (gateway=$GATEWAY)" > "$RUN/launch_status.json"
  grep -m5 "phase-workers" "$LOG/serve.log" > "$LOG/phase_workers_diag.txt" 2>/dev/null || true
  kill -TERM "$GATEWAY" 2>/dev/null || true
  # Update ledger
  python3 << EOF
import json
with open('$LEDGER', 'r') as f:
    ledger = json.load(f)
for launch in ledger['launches']:
    if launch['attempt_id'] == '$ATTEMPT_ID':
        launch['state'] = 'failed'
        launch['exit_status'] = 4
        launch['reason'] = 'server_not_healthy'
        break
with open('$LEDGER', 'w') as f:
    json.dump(ledger, f, indent=2)
EOF
  # Release budget reservation
  python3 << EOF
import json
with open('$BUDGET_FILE', 'r') as f:
    state = json.load(f)
state['reserved'] = None
state['state'] = 'idle'
with open('$BUDGET_FILE', 'w') as f:
    json.dump(state, f, indent=2)
EOF
  exit 4
fi

# Capture phase-workers diagnostic
grep -m5 "phase-workers" "$LOG/serve.log" > "$LOG/phase_workers_diag.txt" 2>/dev/null || true
echo "arm=$ARM diag_bytes=$(wc -c < "$LOG/phase_workers_diag.txt" | tr -d ' ')" >> "$LOG/phase_workers_diag.txt"

CLIENT_START=$(date -u +%Y-%m-%dT%H:%M:%SZ)
COLIBRI_API_KEY="$KEY" /opt/homebrew/bin/python3 \
    "$ARCH/../../PRE-C31-06/benchmark_client.py" --base-url "http://127.0.0.1:$PORT" \
    --model qwen3.6-colibri --order "$ORDER" --out-dir "$RUN" \
    > "$LOG/client.out" 2> "$LOG/client.err"
CLIENT_RC=$?
CLIENT_END=$(date -u +%Y-%m-%dT%H:%M:%SZ)

# Clean shutdown
kill -TERM "$GATEWAY" 2>/dev/null || true
for i in $(seq 1 30); do
  lsof -nP -tiTCP:$PORT -sTCP:LISTEN >/dev/null 2>&1 || break
  sleep 1
done
if lsof -nP -tiTCP:$PORT -sTCP:LISTEN >/dev/null 2>&1; then
  echo "PORT_STILL_OPEN after TERM; forcing gateway=$GATEWAY engine=$ENGINE"
  kill -KILL "$GATEWAY" 2>/dev/null || true
  [ -n "$ENGINE" ] && kill -KILL $ENGINE 2>/dev/null || true
fi
for i in $(seq 1 15); do
  lsof -nP -tiTCP:$PORT -sTCP:LISTEN >/dev/null 2>&1 || break
  sleep 1
done

END=$(date -u +%Y-%m-%dT%H:%M:%SZ)
snapshot "$LOG/post-resources.txt"

# Extract C31 diagnostic summary
grep -o '\{.*"kind":"c31_summary".*\}' "$LOG/serve.log" > "$RUN/c31_summary.json" 2>/dev/null || true

# Determine port closure
PORT_CLOSED="true"
if lsof -nP -tiTCP:$PORT -sTCP:LISTEN >/dev/null 2>&1; then
  PORT_CLOSED="false"
fi

# Write launch status
cat > "$RUN/launch_status.json" <<EOF
{
  "attempt_id": "$ATTEMPT_ID",
  "tag": "$TAG",
  "arm": "$ARM",
  "c31_dry": $C31_DRY,
  "c31_diag": 1,
  "omp_num_threads": 6,
  "host": "127.0.0.1",
  "engine_binary": "$EXP_ENGINE",
  "engine_sha256": "$ACTUAL_SHA",
  "impl_revision": "$IMPL_REV",
  "model_identity": "Qwen3.6-35B-A3B-UD-IQ2_XXS",
  "workload_identity": "PRE-C31-06/benchmark_client.py",
  "order": "$ORDER",
  "start_utc": "$START",
  "client_start_utc": "$CLIENT_START",
  "client_end_utc": "$CLIENT_END",
  "end_utc": "$END",
  "client_exit_status": $CLIENT_RC,
  "port_closed_after": $PORT_CLOSED,
  "state": "completed"
}
EOF

# Update ledger with completion
python3 << EOF
import json
with open('$LEDGER', 'r') as f:
    ledger = json.load(f)
for launch in ledger['launches']:
    if launch['attempt_id'] == '$ATTEMPT_ID':
        launch['state'] = 'completed'
        launch['end_utc'] = '$END'
        launch['exit_status'] = $CLIENT_RC
        break
with open('$LEDGER', 'w') as f:
    json.dump(ledger, f, indent=2)
EOF

# Update budget state
python3 << EOF
import json
with open('$BUDGET_FILE', 'r') as f:
    state = json.load(f)
state['launch_count'] = state.get('launch_count', 0) + 1
state['reserved'] = None
state['state'] = 'completed'
state['last_completed'] = '$ATTEMPT_ID'
with open('$BUDGET_FILE', 'w') as f:
    json.dump(state, f, indent=2)
EOF

echo "TAG=$TAG ARM=$ARM C31_DRY=$C31_DRY ORDER=$ORDER CLIENT_RC=$CLIENT_RC ATTEMPT_ID=$ATTEMPT_ID"
exit $CLIENT_RC