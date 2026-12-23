#!/bin/bash
# C31-01B — one model-server launch for cooperative prefill qualification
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
[ "$ARM" = A ] || [ "$ARM" = B ] || { echo "arm_invalid"; exit 2; }

ROOT="$HOME/colibri/colibri"
WT="/Users/creemac/colibri/worktrees/c31-01a"
ARCH="$HOME/colibri/Colibri-Research-Archive/C31-01B"
RUN="$ARCH/raw/$TAG"
LOG="$ARCH/logs/$TAG"
mkdir -p "$RUN" "$LOG" "$ROOT/logs"

MODEL="$HOME/.lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri"
EXP_ENGINE="$HOME/colibri/Colibri-Research-Archive/C31-01A-R2/attempt-20261223T043912Z-r1/build/qwen36-experimental-committed"
EXP_SHA="03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f"
PORT=8001

# Identity gate: refuse to launch unless the experimental binary matches the recorded checksum exactly.
ACTUAL_SHA=$(shasum -a 256 "$EXP_ENGINE" | awk '{print $1}')
if [ "$ACTUAL_SHA" != "$EXP_SHA" ]; then
  echo "ENGINE_SHA_MISMATCH expected=$EXP_SHA actual=$ACTUAL_SHA" > "$RUN/launch_status.json"
  echo "ENGINE_SHA_MISMATCH"; exit 5
fi

# API key from the preserved canonical configuration; never echoed or archived.
KEY="${COLIBRI_API_KEY:-}"
if [ -z "$KEY" ]; then
  KEY=$(grep '^KEY=' "$ROOT/canonical.sh" | sed 's/^KEY="\${COLIBRI_API_KEY:-//' | sed 's/}"$//' | head -1)
fi
[ -n "$KEY" ] || { echo "api_key_missing"; exit 2; }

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
    echo "promptcache_listing=$(find \"$MODEL/.promptcache\" -maxdepth 1 -type f -exec stat -f '%N %z %m' {} \; 2>/dev/null | sort | tr '\n' ';')"
  } > "$out"
}

snapshot "$LOG/pre-resources.txt"
START=$(date -u +%Y-%m-%dT%H:%M:%SZ)

# Refuse to start if a competing listener or engine already exists.
EXISTING=$(lsof -nP -tiTCP:$PORT -sTCP:LISTEN 2>/dev/null || true)
if [ -n "$EXISTING" ]; then
  echo "port_busy=$EXISTING" > "$RUN/launch_status.json"
  echo "PORT_BUSY: $EXISTING"; exit 3
fi

# Arm configuration:
# - Arm A: COLI_C31_DRY=0 (canonical), COLI_C31_DIAG=1 (enable diagnostics)
# - Arm B: COLI_C31_DRY=1 (experimental), COLI_C31_DIAG=1
# - Both: disable phase-aware workforce selection and optional instrumentation
if [ "$ARM" = A ]; then
  C31_DRY=0
else
  C31_DRY=1
fi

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
  echo "SERVER_NOT_HEALTHY" > "$RUN/launch_status.json"
  echo "SERVER_NOT_HEALTHY (gateway=$GATEWAY)"
  grep -m5 "phase-workers" "$LOG/serve.log" > "$LOG/phase_workers_diag.txt" 2>/dev/null || true
  kill -TERM "$GATEWAY" 2>/dev/null || true
  exit 4
fi

# Configuration-acceptance evidence: capture the engine's phase-workers diagnostic line
# (Arm B must show 'enabled: prefill=6 decode=4 verify=decode base=6'; Arm A must show none)
grep -m5 "phase-workers" "$LOG/serve.log" > "$LOG/phase_workers_diag.txt" 2>/dev/null || true
echo "arm=$ARM diag_bytes=$(wc -c < "$LOG/phase_workers_diag.txt" | tr -d ' ')" >> "$LOG/phase_workers_diag.txt"

CLIENT_START=$(date -u +%Y-%m-%dT%H:%M:%SZ)
COLIBRI_API_KEY="$KEY" /opt/homebrew/bin/python3 \
    "$ARCH/../PRE-C31-06/benchmark_client.py" --base-url "http://127.0.0.1:$PORT" \
    --model qwen3.6-colibri --order "$ORDER" --out-dir "$RUN" \
    > "$LOG/client.out" 2> "$LOG/client.err"
CLIENT_RC=$?
CLIENT_END=$(date -u +%Y-%m-%dT%H:%M:%SZ)

# Clean shutdown of this launch's server only.
# SIGTERM triggers graceful drain: stdin EOF -> engine atexit -> c31_summary in serve.log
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

# Extract C31 diagnostic summary from serve.log (emitted at engine exit via atexit)
grep -o '\{.*"kind":"c31_summary".*\}' "$LOG/serve.log" > "$RUN/c31_summary.json" 2>/dev/null || true

cat > "$RUN/launch_status.json" <<EOF
{
  "tag": "$TAG",
  "arm": "$ARM",
  "c31_dry": $C31_DRY,
  "c31_diag": 1,
  "omp_num_threads": 6,
  "host": "127.0.0.1",
  "engine_binary": "$EXP_ENGINE",
  "engine_sha256": "$ACTUAL_SHA",
  "order": "$ORDER",
  "start_utc": "$START",
  "client_start_utc": "$CLIENT_START",
  "client_end_utc": "$CLIENT_END",
  "end_utc": "$END",
  "client_exit_status": $CLIENT_RC,
  "port_closed_after": $(lsof -nP -tiTCP:$PORT -sTCP:LISTEN >/dev/null 2>&1 && echo false || echo true)
}
EOF
echo "TAG=$TAG ARM=$ARM C31_DRY=$C31_DRY ORDER=$ORDER CLIENT_RC=$CLIENT_RC"
exit $CLIENT_RC