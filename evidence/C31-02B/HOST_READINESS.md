# C31-02B-R1 — Updated host-readiness report

Time: 08:42 local · Host uptime: 14 h 26 m · Hardware: 10 cores, 16 GB RAM
Purpose: re-confirm host readiness for the remaining single permitted
observer-enabled launch after the C31-02B-R1 preflight correction.

## 1. Port 8001 — FREE
- No listeners on TCP 8001.
- No `coli-serve-8001.pid` / `coli-serve-8001.stop` files.

## 2. Inference / model processes — NONE
- No `qwen36`, `colibri`, `llama`, `ollama`, `mlx`, or `lmstudio` processes.

## 3. Brewer and dependencies — PRESERVED
- Café/Brewer runtime (Java, PID 74843) running and untouched; its idle
  `brewer postgres` backend is also present. Inspection only; nothing started,
  signaled, or killed.

## 4. Load / background activity
- Load average 1.60 / 1.82 / 1.90 (10 cores) — light.
- Top CPU: WindowServer ~17%, iTerm2 ~12%, Brewer ~6%, brewer-postgres ~1%.
  All interactive/idle; no sustained background computation.

## 5. Memory — HEALTHY
| | |
|---|---|
| Total | 16.0 GB |
| Free | 0.16 GB |
| Inactive (reclaimable) | 6.27 GB |
| Active | 6.30 GB |
| Wired | 1.93 GB |
| Compressed | 1.88 GB |
| Swap used | 80.94 MB / 1.0 GB |

- Reclaimable/available (free + inactive) ≈ 6.4 GB; compression is low and
  swap is nearly untouched. The 11 GB GGUF is mmap'd (engine RSS ~1.07 GB after
  load in the prior C31-01B-R3 run), so this is sufficient headroom.

## 6. Disk — AMPLE
- 108 GiB available; 11 GB GGUF fits.

## 7. Live campaign directory — INITIALIZED BUT UNCONSUMED
- `~/colibri/Colibri-Research-Archive/C31-02A-R3/live/` exists with exactly one
  `init` ledger record, **zero** reservations, and **no** attempt directory.
- Per owner authorization C31-02B-R1 this initialized-but-unconsumed campaign is
  to be continued; it must not be deleted, reset, recreated, or reinitialized.

## Assessment
READY for the remaining single permitted launch. Port free, no inference
processes, no stale pid/stop files, memory and disk adequate, Brewer preserved,
and the campaign is in the expected initialized-but-unconsumed state.

Per the assignment, execution of the remaining launch still requires explicit
owner authorization (STOP before the launch).