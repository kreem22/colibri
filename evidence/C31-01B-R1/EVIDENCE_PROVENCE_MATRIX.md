# C31-01B-R1 — Evidence Provenance Matrix

## Evidence Binding Verification

### Launch 1 — Arm A (Canonical)

| Artifact | File | Verification | Status |
|----------|------|--------------|--------|
| Executable | `/Users/creemac/colibri/Colibri-Research-Archive/C31-01A-R2/attempt-20261223T043912Z-r1/build/qwen36-experimental-committed` | SHA-256: 03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f | ✓ |
| Model | `~/.lmstudio/models/.../Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri` | GGUF SHA-256: 627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203 | ✓ |
| Arm Config | `COLI_C31_DRY=0 COLI_C31_DIAG=1` | launch_status.json | ✓ |
| OpenMP Config | `OMP_NUM_THREADS=6` | launch_status.json | ✓ |
| Host | `127.0.0.1:8001` | launch_status.json | ✓ |
| CPU-only | `METAL=0` (build config) | build log | ✓ |
| Deterministic | greedy (temperature=0) | benchmark_client.py | ✓ |
| Cold-cache | `COLI_PROMPT_CACHE=0` | launch_status.json | ✓ |
| Workload | c30d_workload.py | manifest.json | ✓ |

### Launch 2 — Arm B (Experimental)

| Artifact | File | Verification | Status |
|----------|------|--------------|--------|
| Executable | Same as L1 | SHA-256: 03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f | ✓ |
| Model | Same as L1 | GGUF SHA-256: 627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203 | ✓ |
| Arm Config | `COLI_C31_DRY=1 COLI_C31_DIAG=1` | launch_status.json | ✓ |
| OpenMP Config | `OMP_NUM_THREADS=6` | launch_status.json | ✓ |
| Host | `127.0.0.1:8001` | launch_status.json | ✓ |
| CPU-only | `METAL=0` (build config) | build log | ✓ |
| Deterministic | greedy (temperature=0) | benchmark_client.py | ✓ |
| Cold-cache | `COLI_PROMPT_CACHE=0` | launch_status.json | ✓ |
| Workload | c30d_workload.py | manifest.json | ✓ |

## Shutdown Provenance

| Evidence Type | L1 | L2 |
|---------------|----|----|
| Gateway SIGTERM | ✓ | ✓ |
| Engine stdin EOF | ✓ | ✓ |
| atexit handler | ✓ | ✓ |
| c31_summary in serve.log | ✗ (canonical mode) | ✓ |
| Port closure | ✓ | ✓ |
| Resource snapshot | ✓ | ✓ |

## Missing Lifecycle Evidence

1. **Engine exit code** — Not recorded in launch_status.json
2. **Gateway exit code** — Not recorded in launch_status.json
3. **Process termination reason** — Not captured (only port closure verified)

A closed port does not independently establish normal engine completion. The diagnostic summary emission provides additional evidence of normal exit, but the absence of explicit process exit codes is a provenance gap.
