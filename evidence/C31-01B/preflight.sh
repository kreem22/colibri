#!/bin/bash
# C31-01B preflight verification
# Run before each model launch

set -e

echo "=== C31-01B Preflight Verification ==="
echo "UTC: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
echo ""

# 1. Verify qualified executable
echo "1. Qualified executable:"
EXP_ENGINE="$HOME/colibri/Colibri-Research-Archive/C31-01A-R2/attempt-20261223T043912Z-r1/build/qwen36-experimental-committed"
EXP_SHA="03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f"
ACTUAL_SHA=$(shasum -a 256 "$EXP_ENGINE" | awk '{print $1}')
if [ "$ACTUAL_SHA" = "$EXP_SHA" ]; then
  echo "   ✓ Executable SHA verified: $ACTUAL_SHA"
else
  echo "   ✗ Executable SHA MISMATCH"
  echo "     expected: $EXP_SHA"
  echo "     actual:   $ACTUAL_SHA"
  exit 1
fi

# 2. Verify model
echo "2. Model verification:"
MODEL="$HOME/.lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri"
MODEL_SHA="627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203"
if [ -d "$MODEL" ]; then
  GGUF="$HOME/.lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.gguf"
  if [ -f "$GGUF" ]; then
    GGUF_SHA=$(shasum -a 256 "$GGUF" | awk '{print $1}')
    if [ "$GGUF_SHA" = "$MODEL_SHA" ]; then
      echo "   ✓ Model GGUF SHA verified: $GGUF_SHA"
    else
      echo "   ✗ Model GGUF SHA MISMATCH"
      echo "     expected: $MODEL_SHA"
      echo "     actual:   $GGUF_SHA"
      exit 1
    fi
  else
    echo "   ✗ GGUF file not found"
    exit 1
  fi
else
  echo "   ✗ Model directory not found"
  exit 1
fi

# 3. Verify protected branches
echo "3. Protected branch continuity:"
WT="$HOME/colibri/worktrees/c31-01a"
cd "$WT"
for b in feature-C30E-CCTV review/C30E-F01-ownership exp/pre-c31-05-phase-workers; do
  local=$(git rev-parse $b 2>/dev/null || echo "missing")
  remote=$(git rev-parse fork/$b 2>/dev/null || echo "missing")
  if [ "$local" = "$remote" ] && [ "$local" != "missing" ]; then
    echo "   ✓ $b: local==remote==$local"
  else
    echo "   ✗ $b: local=$local remote=$remote"
    exit 1
  fi
done

# 4. Verify no existing listener on port 8001
echo "4. Port 8001 availability:"
if lsof -nP -iTCP:8001 -sTCP:LISTEN >/dev/null 2>&1; then
  echo "   ✗ Port 8001 already in use"
  lsof -nP -iTCP:8001 -sTCP:LISTEN
  exit 1
else
  echo "   ✓ Port 8001 is clear"
fi

# 5. Verify no inference processes
echo "5. No inference processes:"
if ps -Ao pid,comm | grep -qE 'qwen36|llama|colibri-server'; then
  echo "   ✗ Inference processes detected"
  ps -Ao pid,comm | grep -E 'qwen36|llama|colibri-server'
  exit 1
else
  echo "   ✓ No inference processes running"
fi

# 6. Verify benchmark client
echo "6. Benchmark client:"
CLIENT="$HOME/colibri/Colibri-Research-Archive/PRE-C31-06/benchmark_client.py"
if [ -f "$CLIENT" ]; then
  echo "   ✓ Benchmark client found: $CLIENT"
else
  echo "   ✗ Benchmark client not found"
  exit 1
fi

# 7. Verify workload generator
echo "7. Workload generator:"
WORKLOAD="$HOME/colibri/colibri/researchLogs/logs/colibri-c12-workloads/c30d_workload.py"
if [ -f "$WORKLOAD" ]; then
  echo "   ✓ Workload generator found: $WORKLOAD"
else
  echo "   ✗ Workload generator not found"
  exit 1
fi

echo ""
echo "=== Preflight PASSED ==="