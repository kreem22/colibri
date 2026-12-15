# E2.3c1-R1 — Computational Camera Contract: Semantics and Budget Refinement

**Disposition:** accepted as supporting architectural analysis; its 860-event
profile and public reserve/commit sketch are superseded by the E2.3c1-A
assignment amendment below. This document alone authorized no implementation,
build, model launch, production execution, camera installation, recorder
change, Metal enablement or optimization.

**Accepted predecessor:** E2.3b2 is independently accepted within its
restricted offline CPU integration scope at
`0872d004805b0fd730783bfa5a9d8788d81485bd`: 76/76 campaign steps,
23/23 normal and sanitized execution scenarios, 103/103 committed manifest
entries verified, protected components unchanged. E2.3c1 initial contract is
recorded at `59d28be7a0c0ea4efc87d603bb0cb0b52da35231`.

**Architectural baseline:** reuse the accepted C2–C6 placement architecture in
`C30E_E2_3_PRODUCTION_OBSERVER_INTEGRATION_PLAN.md`. The checked Qwen source
has 40 layers: 10 full-attention layers and 30 DeltaNet layers. C30d has 19
named regions, and its worker summaries are emitted by the serving thread.
The recorder remains one producer, one collector, one terminal drain, fixed
preallocation, a 1,024-slot physical ring with 1,023 usable events for this
profile, and a 64 MiB aggregate capture ceiling.

---

## 1. C1-F01 — Correct Computational Multiplicity

### 1.1 Actual emission sites and their multiplicities

The initial contract's formula `4 + 21F + 120R` treated a prefill forward as a
single row (`R = F`). This is incorrect. The actual source emission sites are:

| Site | Function | Multiplicity | Notes |
|------|----------|--------------|-------|
| Request attempt | `q36_serve_start()` | 1 per selected attempt | Random request ID assigned here |
| Prefill forward | `step_ex_control()` | `S = np - reuse` rows | Batched prompt tail; one call |
| Decode forward | `q36_step_rows()` → `step()` | 1 row per call | S=1 ordinary decode |
| Verify forward | `q36_spec_step()` | `k+1` rows per verify | Picked token + up to 7 MTP drafts |
| Layer entry/exit | `layers_forward_control()` | 40 layers × rows visited | Loops `i = layer_begin..layer_end` |
| Attention/KV | `attention()` + `q36_kv_put()` | 10 layers × rows visited | Region envelopes per phase |
| DeltaNet state | `deltanet()` + `q36_exec_worker()` | 30 layers × rows on per-row path | Not prefill batched path |
| MoE routing/compute | `moe()` / `moe_gq_*()` | 40 layers × rows visited | Whole-MoE envelope + inner regions |
| C30d summaries | `q36_exec_emit()` | 19 regions per phase | Request-scoped, not per-forward |

### 1.2 Corrected multiplicity variables

Let:
- `P` = prefill rows actually processed (`np - reuse`, not prompt length)
- `D` = ordinary decode forwards (each S=1)
- `V` = verify forwards (each processes `k+1` rows, `k ≤ 7`)
- `R_verify` = total verify rows = `Σ(k_i + 1)` over all verifies
- `R` = total row-visits on the per-row path = `P + D + R_verify`

**Important distinction:** Prefill uses the batched path through layers (one
`layers_forward_control` call with `S = P`). The per-row DeltaNet recurrence
and MoE grouping are NOT executed per row during prefill — they are batched.
Only decode (S=1) and verify rows take the per-row path.

### 1.3 Layer-visit counts by path

| Path | Layer visits | DeltaNet visits | Attention visits | MoE visits |
|------|-------------|-----------------|------------------|------------|
| Prefill (batched) | 40 × 1 call | 30 × 1 call (batched) | 10 × 1 call (batched) | 40 × 1 call (batched) |
| Decode (per-row) | 40 × D | 30 × D | 10 × D | 40 × D |
| Verify (per-row) | 40 × R_verify | 30 × R_verify | 10 × R_verify | 40 × R_verify |

### 1.4 Model configuration binding

The 40-layer assumption (10 attention + 30 DeltaNet) is bound to the
currently supported Qwen3.6-35B-A3B configuration in `qwen36.c`. Other
configurations (different layer counts, attention/DeltaNet splits, MoE
topologies) are **not covered by this contract**. A separate approved adapter
and qualification matrix would be required per §2.5 of the integration plan.

**E2.3c1-A-R2 clarification (R1-F01):** the inspected `qwen36.c` configuration
binds the split as interleaved attention, `is_attn[i] = (i % 4 == 3)`: the
Attention layers are 3, 7, 11, 15, 19, 23, 27, 31, 35, 39 and every other
layer (0–39) is DeltaNet. The camera profile binds to exactly this topology;
an operation kind contradicting the binding is explicitly refused, and no
contiguous 0–9/10–39 split is assumed or substituted.

**Disposition for other configurations:** UNAVAILABLE. The camera contract
does not generalize; it binds to the inspected source facts.

---

## 2. C1-F02 — Timing Semantics

For every proposed camera, the exact observation boundary, event family,
schema fields, timestamp meaning, duration source, units, clock authority,
required identity, terminal state, and record multiplicity are specified
below.

### 2.1 Camera C0 — Recorder/Run Lifecycle

| Property | Value |
|----------|-------|
| Observation boundary | `c30e_cctv_init()` entry → `c30e_cctv_shutdown()` return |
| Event family | `C30E_EV_OBSERVER` (schema v1) |
| Timestamp | Host `CLOCK_MONOTONIC` at API entry/exit |
| Duration | `duration_ns` in observer event; wall time between init and final stats capture |
| Units | Nanoseconds (host monotonic) |
| Clock authority | Host `CLOCK_MONOTONIC` (same as C30d) |
| Required identity | Run ID (random 16B), producer ID, registry slot |
| Terminal state | `C30E_TASK_COMPLETED` (init success) or `C30E_TASK_CANCELLED` (init failure/refused shutdown) |
| Record multiplicity | 1 observer event per run (init), 1 per shutdown attempt |

**Note:** Terminal-only record is acceptable here because the duration is
directly measured at the API boundary.

### 2.2 Camera C1 — Request Admission and Terminal

| Property | Value |
|----------|-------|
| Observation boundary | `q36_serve_start()` entry (after ACCEPT) → terminal (NORMAL/CANCELLED/START_FAILED/STOPPED) |
| Event family | `C30E_EV_REQUEST` + `C30E_EV_TASK` |
| Timestamp | Host `CLOCK_MONOTONIC` at admission and terminal |
| Duration | Request wall time (ns); no CPU/GPU breakdown at this level |
| Units | Nanoseconds (host monotonic) |
| Clock authority | Host `CLOCK_MONOTONIC` |
| Required identity | Request ID (random 16B), request task ID |
| Terminal state | `C30E_TASK_COMPLETED` / `C30E_TASK_CANCELLED` / `C30E_TASK_CPU_DIRECT` (error) |
| Record multiplicity | 1 REQUEST event + 1 terminal TASK event per attempt |

**Note:** Terminal-only record for the REQUEST event is acceptable; the
duration is the measured wall time between admission and terminal.

### 2.3 Camera C2 — Forward, Phase, Layer Envelope

| Property | Value |
|----------|-------|
| Observation boundary | `step_ex_control()` / `q36_step_rows()` entry → return; `layers_forward_control()` entry → return |
| Event family | `C30E_EV_PHASE` + `C30E_EV_TASK` |
| Timestamp | Host `CLOCK_MONOTONIC` at function entry/exit |
| Duration | `elapsed_ns` = wall time at source boundary |
| Units | Nanoseconds (host monotonic) |
| Clock authority | Host `CLOCK_MONOTONIC` |
| Required identity | Forward ID (monotonic), layer (0–39), phase (PREFILL/DECODE/VERIFY), task ID, parent task ID (request/forward) |
| Terminal state | `C30E_TASK_COMPLETED` / `C30E_TASK_CANCELLED` (abort/poll) |
| Record multiplicity | 1 PHASE event per forward; 1 TASK event per layer entry+exit (BEGIN/END) |

**Critical:** Do not infer layer duration from neighboring event timestamps.
Each layer's `BEGIN`/`END` pair must be emitted at the actual source
boundary in `layers_forward_control()`. A forward abort closes child
envelopes as `C30E_TASK_CANCELLED`; it cannot be promoted to completed by a
later request terminal.

### 2.4 Camera C3 — Attention and KV Boundary

| Property | Value |
|----------|-------|
| Observation boundary | `attention()` entry → exit; `q36_kv_put()` calls within |
| Event family | `C30E_EV_TASK` (operation) + `C30E_EV_EDGE` (KV write ordering) |
| Timestamp | Host `CLOCK_MONOTONIC` at region entry/exit (C30d regions) |
| Duration | C30d region `wall_ms` (direct); KV edge has no duration |
| Units | Milliseconds (C30d) / none (edge) |
| Clock authority | Host `CLOCK_MONOTONIC` (C30d) |
| Required identity | Layer, phase, row range, operation code (`attn`/`kv_put`) |
| Terminal state | `C30E_TASK_COMPLETED` / `C30E_TASK_CANCELLED` |
| Record multiplicity | 1 TASK event per attention region call (4 regions × phase); 1 EDGE event per `q36_kv_put` batch (inferred from catalogue) |

**Note:** Position-order/data edges are INFERRED with source rule
`kv_ring_write_order` unless an event boundary witnesses them. No per-element
hooks. SGEMM prefill path is `pre_attn_sgemm` region (team=1, workers=0).

### 2.5 Camera C4 — DeltaNet State and Recurrence

| Property | Value |
|----------|-------|
| Observation boundary | `deltanet()` entry → exit; per-row state-generation transition; rollback/settlement at `q36_spec_rollback()` / `q36_spec_settle()` |
| Event family | `C30E_EV_TASK` + `C30E_EV_EDGE` |
| Timestamp | Host `CLOCK_MONOTONIC` at C30d region boundaries (`pre_dn_conv`, `pre_dn_rec`, `dec_dn_rec`, `verify_dn_rec`) |
| Duration | C30d region `wall_ms` (direct); state-transition edge has no duration |
| Units | Milliseconds (C30d) / none (edge) |
| Clock authority | Host `CLOCK_MONOTONIC` (C30d) |
| Required identity | Layer (DeltaNet layers only), phase, row, state-generation marker |
| Terminal state | `C30E_TASK_COMPLETED` / `C30E_TASK_CANCELLED` (abort) / `C30E_TASK_CPU_RECOMPUTED` (fallback) |
| Record multiplicity | 1 TASK event per DeltaNet region call (4 regions × phase); 1 EDGE event per state-generation transition (INFERRED from layer completion order) |

**Critical:** The state-generation marker is a run-local monotonic counter
advanced at actual `deltanet()` return for per-row paths. Prefill batched
path does NOT advance it per row. Rollback is a state transition (edge),
not a successful verify. A refused/failed GPU state path is UNAVAILABLE
(outside E1 profile).

### 2.6 Camera C5 — MoE Routing, Fetch, Compute, Settlement

| Property | Value |
|----------|-------|
| Observation boundary | `moe()` / `moe_gq_*()` entry → exit; `expert_fetch()` / `expert_hold()` result; `q36_exec_moe_enter()` / `q36_exec_moe_end()` |
| Event family | `C30E_EV_TASK` (whole-MoE envelope) + `C30E_EV_RESOURCE` (slot/expert) + `C30E_EV_EDGE` (routing→fetch→compute→settle) |
| Timestamp | Host `CLOCK_MONOTONIC` at C30d region boundaries (`pre_moe`, `pre_moe_whole`, `pre_moe_hold`, `dec_moe_gu`, `dec_moe_down`, `dec_moe_matmul`, `dec_moe_whole`, `dec_moe_hold`, `verify_moe`, `verify_moe_whole`, `verify_moe_hold`) |
| Duration | C30d region `wall_ms` for envelopes; inner regions are subsets (not additive) |
| Units | Milliseconds (C30d) |
| Clock authority | Host `CLOCK_MONOTONIC` (C30d) |
| Required identity | Layer, phase, ephemeral expert/slot identity (if privacy allows), row/pair counts, parent MoE task ID |
| Terminal state | `C30E_TASK_COMPLETED` / `C30E_TASK_CANCELLED` / `C30E_TASK_CPU_RECOMPUTED` (fallback) / `C30E_TASK_GPU_REFUSED` |
| Record multiplicity | 1 whole-MoE envelope TASK per layer-row visit; inner region TASK events per C30d call (not per expert) |

**Schema limitation (reiterated):** Schema-v1 has no dedicated operation-stage
field for the four distinct MoE stages. The whole-MoE envelope alone cannot
establish which internal operation caused its cost. See §4 for disposition.

### 2.7 Camera C6 — C30d Worker Summaries

| Property | Value |
|----------|-------|
| Observation boundary | `q36_exec_emit()` after request terminal (serving thread) |
| Event family | `C30E_EV_CPU` + `C30E_EV_RESOURCE` |
| Timestamp | Host `CLOCK_MONOTONIC` at emission point (after region completes) |
| Duration | C30d `body_ms` per worker (elapsed, NOT scheduled CPU time) |
| Units | Milliseconds (C30d elapsed) |
| Clock authority | Host `CLOCK_MONOTONIC` (C30d) |
| Required identity | Region (0–18), configured team, actual team, logical OpenMP worker ID, calls, wall/capacity/body totals |
| Terminal state | `C30E_TASK_COMPLETED` (summary emission) |
| Record multiplicity | Up to 64 worker entries per region × 19 regions = 1,216 entries max per request; emitted as a batched summary, not per-worker events |

**Critical corrections from initial contract:**
- The C30d ledger is **request-scoped**, not per-forward. One emission per
  request at `q36_exec_emit()`, not 19 per forward.
- Parent envelopes (`*_whole`, `*_hold`) and child regions overlap; only
  envelopes may be summed into top-level wall ledger.
- `body_ms` is **elapsed time within the worker loop**, not OS scheduled CPU
  time. Physical core residency and barrier wait are UNAVAILABLE.
- `pre_attn_sgemm` has team=1, workers=0 (Accelerate opaque pool).
- DeltaNet recurrence regions (`pre_dn_rec`, `dec_dn_rec`, `verify_dn_rec`)
  are called once per DeltaNet layer per row on the per-row path (30 ×
  decode rows, 30 × verify rows). Prefill uses batched path (not counted here).

### 2.8 Camera C7 — Metal IQ2 Operation and CPU Fallback

| Property | Value |
|----------|-------|
| Observation boundary | IQ2 attempt wrappers in `qwen36.c` (`q36_e1_v2_*`) and `backend_metal.mm` encode/commit/terminal |
| Event family | `C30E_EV_GPU` + `C30E_EV_TASK` (CPU fallback) |
| Timestamp | Host `CLOCK_MONOTONIC` at submission, observed terminal, publication, consumption |
| Duration | Host `encode_ns`, `commit_ns`, `scheduled_ns` (direct); GPU `start_ns`/`end_ns` UNAVAILABLE without qualified clock conversion |
| Units | Nanoseconds (host); GPU interval UNAVAILABLE |
| Clock authority | Host `CLOCK_MONOTONIC` for host fields; GPU clock domain UNAVAILABLE |
| Required identity | Logical device/queue/command/encoder/dispatch IDs (run-local); parent logical operation task ID |
| Terminal state | `C30E_GPU_COMPLETED` / `C30E_GPU_REFUSED` / `C30E_GPU_DISCARDED` / `C30E_GPU_PUBLISHED` / `C30E_GPU_CONSUMED` |
| Record multiplicity | 1 GPU event per IQ2 command (encode→commit→terminal→publication→consume/discard chain); 1 CPU fallback TASK event if refused |

**Critical:** GPU elapsed time is UNAVAILABLE until a reviewed Mach-relative-to-host
clock representation exists. Do not put GPU timestamps into host-monotonic
field. CPU recomputation is a distinct child operation (`C30E_TASK_CPU_RECOMPUTED`), not success of the refused GPU attempt.

### 2.9 Camera C8 — Metal Encode, Commit, Terminal, Publication

| Property | Value |
|----------|-------|
| Observation boundary | `backend_metal.mm` GEMV/GEMM/multi actual resolve/dispatch/commit/wait/copy boundaries |
| Event family | `C30E_EV_GPU` |
| Timestamp | Host `CLOCK_MONOTONIC` at encode, commit, observed terminal, publication, first consumption |
| Duration | Host-side intervals only; GPU interval UNAVAILABLE |
| Units | Nanoseconds (host) |
| Clock authority | Host `CLOCK_MONOTONIC` |
| Required identity | Run-local logical IDs at actual creation/use boundaries |
| Terminal state | `C30E_GPU_ENCODE` → `C30E_GPU_COMMIT` → `C30E_GPU_COMPLETED` → `C30E_GPU_PUBLISHED` → `C30E_GPU_CONSUMED` / `C30E_GPU_DISCARDED` |
| Record multiplicity | 1 event per state transition per command; multi-dispatch = 1 command/encoder, all-or-none resolve |

**Note:** Current calls are synchronous and already wait. No extra waits added.
A multi call is one command/encoder with multiple dispatches.

### 2.10 Camera C9 — Mapping, Registration, Lease, Memory

| Property | Value |
|----------|-------|
| Observation boundary | Zero-copy mapping/registration in `qwen36.c` and `backend_metal.mm` register/lease/resolve/retire |
| Event family | `C30E_EV_RESOURCE` |
| Timestamp | Host `CLOCK_MONOTONIC` at API return |
| Duration | None (instantaneous resource transition) |
| Units | Bytes (counts), nanoseconds (sample gap) |
| Clock authority | Host `CLOCK_MONOTONIC` |
| Required identity | Run-local range/slot identities, explicit units |
| Terminal state | `C30E_TASK_COMPLETED` (registration success) / `C30E_TASK_CANCELLED` (refusal) |
| Record multiplicity | 1 RESOURCE event per successful registration/lease/resolve; 1 per refusal/drain |

### 2.11 Camera C10 — Cancellation, Failure, Verify Settlement

| Property | Value |
|----------|-------|
| Observation boundary | `q36_prefill_abort()`, `q36_spec_rollback()`, `q36_spec_settle()`, serve cancellation/terminal |
| Event family | `C30E_EV_TASK` + `C30E_EV_EDGE` (rollback/discard) |
| Timestamp | Host `CLOCK_MONOTONIC` at source boundary |
| Duration | None (transition events) |
| Units | None |
| Clock authority | Host `CLOCK_MONOTONIC` |
| Required identity | Parent request/forward/task ID, precise row count retained |
| Terminal state | `C30E_TASK_CANCELLED` / `C30E_TASK_CPU_RECOMPUTED` / rollback edge |
| Record multiplicity | 1 terminal TASK event per aborted forward; 1 EDGE per rollback/settlement |

**Critical:** A failed/cancelled forward may have advanced some internal state
then reset; never label it fully observed/complete. Verify `keep` and
rollback govern state; cancellation is not equivalent to normal terminal.

### 2.11 Camera C11 — Process/Host Resource Sample

| Property | Value |
|----------|-------|
| Observation boundary | Approved low-rate control boundaries only (not in compute loops) |
| Event family | `C30E_EV_RESOURCE` |
| Timestamp | Host `CLOCK_MONOTONIC` at sample point |
| Duration | `sample_gap_ns` since previous sample |
| Units | Metric-specific (bytes, percent, etc.) |
| Clock authority | Host `CLOCK_MONOTONIC` |
| Required identity | Metric name, value, unit, source, validity |
| Terminal state | `C30E_TASK_COMPLETED` |
| Record multiplicity | 1 per sample point (low rate, e.g., per request phase) |

---

## 3. C1-F03 — C30d Reconciliation

### 3.1 Actual C30d ledger structure (request-scoped)

The C30d ledger in `qwen36.c` is **request-scoped**, not per-forward. Key
facts:

- 19 regions (`Q36_EXEC_REGIONS = 19`), fixed names in `q36_exec_emit()`
- Up to 64 worker entries per region (`Q36_EXEC_THREADS = 64`)
- Per-region: `wall_ms`, `capacity_ms` (wall × team), `body_ms` (sum of worker elapsed), `calls`, `team_min`, `team_max`, `used[64]`
- Parent envelopes (`*_whole`, `*_hold`) and child regions overlap:
  - `pre_moe_whole` ⊃ `pre_moe` + `pre_moe_hold`
  - `dec_moe_whole` ⊃ `dec_moe_gu` + `dec_moe_down` + `dec_moe_matmul` + `dec_moe_hold`
  - `verify_moe_whole` ⊃ `verify_moe` + `verify_moe_hold`
- Only envelopes may be summed into top-level wall ledger; never parent + child
- Prefill and speculative verification are separated by the engine's own
  prefill signal, NOT by row count `S`
- DeltaNet recurrence regions (`pre_dn_rec`, `dec_dn_rec`, `verify_dn_rec`)
  are called once per DeltaNet layer per row on the per-row path
- `pre_attn_sgemm`: team=1, workers=0 (Accelerate opaque pool)
- Emission: `q36_exec_emit()` called once per request at terminal, from the
  serving thread, outside measured regions

### 3.2 Corrected event mapping

The initial contract's "19 events per forward" assumption is **incorrect**.
The correct mapping is:

| C30d emission | Camera event(s) | Multiplicity |
|---------------|-----------------|--------------|
| `q36_exec_emit()` (once per request) | 1 batched `C30E_EV_OBSERVER` or `C30E_EV_RESOURCE` summary | 1 per request |
| Per-region totals (19 regions) | `C30E_EV_CPU` / `C30E_EV_RESOURCE` with region totals | 19 per request |
| Per-worker bodies (up to 64 × 19) | Included in region summary as `body_ms`, `worker_min/max`, `workers` | Aggregated, not per-worker events |

**Schema limitation:** The accepted schema-v1 task/CPU/resource payloads do not
provide a dedicated field for "request-scoped C30d summary with 19 region
totals and up to 64 worker bodies each." The initial contract proposed
per-forward summaries; this is honestly UNAVAILABLE without a schema
extension. The camera must either:
1. Emit one request-scoped summary event with aggregated region totals (losing
   per-worker detail), or
2. Mark per-worker detail as UNAVAILABLE with reason "schema-v1 lacks
   request-scoped C30d summary payload."

**Do not** represent worker-body time as scheduled CPU time. **Do not**
introduce new worker instrumentation or force-enable C30d. If the accepted
schema cannot represent a field honestly, identify that limitation (done
above).

---

## 4. C1-F04 — Useful MoE Visibility

### 4.1 Can schema-v1 distinguish MoE stages without extension?

**Investigation result:** No. The accepted schema-v1 `C30E_EV_TASK` payload
has:
- `task_state` (enum: created/ready/assigned/begin/end/completed/cancelled/cpu_direct/cpu_recomputed/gpu_completed/gpu_discarded)
- `work_units`, `work_rows`, `elapsed_ns`, `scheduled_cpu_ns`
- `source_symbol` (allowlisted, 64 chars)
- No operation-stage field

The whole-MoE envelope (`pre_moe_whole`, `dec_moe_whole`, `verify_moe_whole`)
is one TASK event per layer-row visit. Its `elapsed_ns` is the C30d
`wall_ms` × 1e6. This **cannot** distinguish routing vs fetch/hold vs compute
vs settlement.

The inner C30d regions (`pre_moe`, `pre_moe_hold`, `dec_moe_gu`,
`dec_moe_down`, `dec_moe_matmul`, `dec_moe_hold`, etc.) are separate region
calls with their own `wall_ms`. These **could** be emitted as separate TASK
events with `source_symbol` = region name (e.g., "dec_moe_gu"). However:
- They are subsets of the envelope (not additive)
- `source_symbol` is a compile-time allowlist string, not a typed enum
- The validator does not authenticate caller provenance
- No schema field marks "this is an inner region of a MoE envelope"

### 4.2 Proposed maximal visibility within schema-v1

Without a schema extension, the maximal honest representation is:

| Emission | Event family | source_symbol | Coverage |
|----------|--------------|---------------|----------|
| Whole-MoE envelope (per layer-row) | `C30E_EV_TASK` | `moe_whole` | Total wall time, parent task ID |
| Inner region `pre_moe` | `C30E_EV_TASK` | `pre_moe` | Routing + grouping wall time (subset) |
| Inner region `pre_moe_hold` | `C30E_EV_TASK` | `pre_moe_hold` | Hold/wall time (subset) |
| Inner region `dec_moe_gu` | `C30E_EV_TASK` | `dec_moe_gu` | Group-up wall time (subset) |
| Inner region `dec_moe_down` | `C30E_EV_TASK` | `dec_moe_down` | Group-down wall time (subset) |
| Inner region `dec_moe_matmul` | `C30E_EV_TASK` | `dec_moe_matmul` | Compute wall time (subset) |
| Inner region `dec_moe_hold` | `C30E_EV_TASK` | `dec_moe_hold` | Hold wall time (subset) |
| Analogous verify regions | `C30E_EV_TASK` | `verify_moe` / `verify_moe_hold` | Verify subsets |

**Analytical limitations (explicit):**
1. Inner regions are **not additive** to the envelope; they overlap.
2. `source_symbol` is a string, not a validated enum; no machine-checkable
   "this is a MoE sub-stage" property.
3. No provenance authentication: a malicious or buggy adapter could emit
   `source_symbol = "dec_moe_gu"` for non-MoE work.
4. Route weights, logits, expert weights, residency, page-fault causality
   remain UNAVAILABLE.
5. A whole-MoE envelope alone cannot establish which internal operation
   caused its cost.

**Retain aggregate observation where necessary, but explicitly identify the
analytical limitations.** No schema or validator change is authorized.

---

## 5. C1-F05 — Bounded Observation Window

### 5.1 Fixed detailed observation window declaration

The detailed observation window is **one selected request attempt**, from
`q36_serve_start()` entry (after ACCEPT) through its terminal (NORMAL,
CANCELLED, START_FAILED, or STOPPED). Later requests execute with capture
OFF.

**Requirements satisfaction:**

| Requirement | Satisfaction |
|-------------|--------------|
| Inference continues unchanged beyond boundary | Yes — recorder OFF, engine unchanged |
| Intentional scope exclusions distinct from unexpected loss | Yes — explicit UNAVAILABLE with reason vs drop_epoch/loss counters |
| Reserve capacity for terminal/abort/scope records | Yes — 53-event diagnostic margin in 1,023 usable slots |
| No mid-operation abandonment of open envelopes | Yes — forward abort closes children as cancelled; request terminal finalizes |
| No adaptive resizing, hidden sampling, silent truncation | Yes — fixed ring, hard cap, fail-closed as incomplete |
| No additional drains or collector threads | Yes — same serving thread collects once post-terminal |
| Whole-request C30d summaries not misrepresented as window-local | Yes — C30d is request-scoped; window = one request |

### 5.2 Validator qualification of partial scope

The accepted validator (E2.2f contract v7 / profile v6 / provenance v6)
**cannot** qualify the declared partial scope without claiming whole-request
completeness, because:

- The validator checks event conservation equations (`attempted = accepted + drops`, `committed = collected + lost + pending`) over the **entire recorder run**
- It has no concept of "this run intentionally captured only one request"
- A run with capture OFF for later requests will show `dropped_shutdown` = 0 but `attempted` only for the captured request
- The validator would report "complete" if conservation holds for the captured events, which **misrepresents** the intentional partial scope

**Precise limitation:** The validator admits a trace as "conservation-valid"
without distinguishing "intentionally captured one request" from "captured
everything that happened." The camera contract must carry an explicit
`observation_scope = "single_request"` label in the run manifest (or
equivalent evidence record) that is **outside** the validator's scope. The
validator's "complete" judgment applies only to the captured subset, not to
the whole engine execution.

---

## 6. Revised Capacity and Overhead Contract

### 6.1 Explicit camera boundaries and worst-case event multiplicity

Using the corrected multiplicity from §1:

Let the initial profile be:
- 1 prefill with `P = 128` rows (typical prompt tail after reuse)
- `D = 4` ordinary decode forwards (S=1 each)
- 1 verify with `k = 1` (2 rows: picked + 1 MTP draft) → `R_verify = 2`
- Total row-visits on per-row path: `R = P + D + R_verify = 128 + 4 + 2 = 134`

**Event count formula (conservative, terminal-only for layers):**

| Component | Count |
|-----------|-------|
| Request attempt (C1) | 2 (REQUEST + terminal TASK) |
| Prefill forward (C2) | 1 PHASE + 40 layer TASK (batched, 1 call) |
| Decode forwards (C2) | 4 × (1 PHASE + 40 layer TASK) = 164 |
| Verify forward (C2) | 1 PHASE + 2 × 40 layer TASK = 81 |
| Attention/KV (C3) | Prefill: 10 regions; Decode: 4×10; Verify: 2×10 = 70 region TASK |
| DeltaNet state (C4) | Prefill: 0 (batched); Decode: 4×30; Verify: 2×30 = 180 region TASK |
| MoE whole envelope (C5) | Prefill: 40; Decode: 4×40; Verify: 2×40 = 280 TASK |
| MoE inner regions (C5) | 7 regions × (1 prefill + 4 decode + 2 verify) = 49 TASK (subset, not additive) |
| C30d request summary (C6) | 1 summary + 19 region totals = 20 RESOURCE/CPU |
| Metal IQ2 (C7/C8) | Estimate 40 layers × (decode+verify rows) × 5 states = too many — **aggregate only** |
| Terminal/abort/scope records | 10 (margin) |

**Total conservative estimate: ~950–1,050 events**

This **exceeds** the 1,023 usable slots for the worst case. The initial
profile must be reduced.

### 6.2 Conservative initial profile (fits 1,023 slots)

| Parameter | Value | Rationale |
|-----------|-------|-----------|
| Prefill rows `P` | ≤ 64 | After reuse; typical short prompt tail |
| Decode forwards `D` | ≤ 3 | Conservative |
| Verify rows `R_verify` | ≤ 2 | One verify, k=1 |
| Per-row path rows `R` | ≤ 69 | 64 + 3 + 2 |
| Layer TASK events (terminal-only) | 40 × (1 + 3 + 2) = 240 | Batched prefill = 1 call |
| Attention region TASK | 10 × (1 + 3 + 2) = 60 | |
| DeltaNet region TASK | 30 × (3 + 2) = 150 | Prefill batched = 0 |
| MoE whole envelope TASK | 40 × (1 + 3 + 2) = 240 | |
| C30d summary | 20 | Request-scoped |
| Request/phase/terminal | 20 | |
| MoE inner regions | Omitted (subset, not additive) | Schema limitation |
| Metal IQ2 | Aggregate only (1 per layer per forward) = 40 × 6 = 240 → **Too many** | Must aggregate further |
| **Total (with Metal aggregate)** | **~1,030** | **Still slightly over** |

**Revised conservative profile (fits with margin):**

| Parameter | Value |
|-----------|-------|
| Prefill rows `P` | 32 |
| Decode forwards `D` | 2 |
| Verify rows `R_verify` | 2 (one verify, k=1) |
| Per-row path rows `R` | 36 |
| Layer TASK (terminal) | 40 × (1 + 2 + 2) = 200 |
| Attention region TASK | 10 × 5 = 50 |
| DeltaNet region TASK | 30 × 4 = 120 |
| MoE whole envelope TASK | 40 × 5 = 200 |
| C30d summary | 20 |
| Request/phase/terminal | 20 |
| Metal IQ2 aggregate | 40 × 5 = 200 (1 per layer per forward) |
| **Total** | **860** |
| **Margin** | **163 events (16%)** |

**This is the conservative initial profile.** It reserves capacity for
failure/lifecycle records and stays within 1,023 usable slots.

### 6.3 Aggregate allocation bound

- Physical ring: 1,024 slots (power of two)
- Usable events: 1,023 (one reserved for cursor distinction)
- Maximum event size: 512 bytes (schema-v1)
- Maximum event-store payload: 1,023 × 512 = 523,776 bytes (511.5 KiB)
- Ring metadata: ~1,024 × 24 bytes ≈ 24 KiB
- Sink payload (caller-owned): 1,023 × 512 = 523,776 bytes
- Context/serialization staging: ~64 KiB
- **Total aggregate capture memory: ~1.1 MiB** (well under 64 MiB ceiling)

The 64 MiB ceiling is a hard upper bound; this profile uses ~1.7% of it.

### 6.4 Defined collection-cost qualification

Qualification must measure collection and sink time at event counts:
- 145 events (minimal prefill-only)
- 300 events (typical short request)
- 600 events (moderate request)
- 860 events (conservative initial profile worst case)
- 1,023 events (capacity limit)

The existing `c30e_cctv_sink_offer()` has O(N²) duplicate scan. At 860
events, this is ~740k comparisons. At 1,023 events, ~1M comparisons.
Qualification must **fail closed as incomplete** if the cap is reached. No
adaptive resize, sampling, or silent truncation.

### 6.5 Separate capture-path and terminal-drain overhead criteria

| Path | Criterion |
|------|-----------|
| Capture (reserve/commit) | ≤ 50 ns/event overhead at 860 events (measured in fixture) |
| Terminal drain (collect) | ≤ 5 ms total for 860 events (O(N²) scan) |
| Sink verification | ≤ 10 ms for 860 events |
| Shutdown/final stats | ≤ 1 ms |

These are **qualification criteria**, not runtime guarantees. They must be
measured in the offline fixtures before any production integration.

### 6.6 Prefer fewer useful cameras

The conservative profile deliberately:
- Omits MoE inner regions (subset, not additive, schema limitation)
- Aggregates Metal IQ2 to one event per layer per forward (no encode/commit/terminal chain)
- Uses terminal-only layer events (no BEGIN/END pairs)
- Emits C30d as one request-scoped summary (not per-worker)

This prioritizes **semantically complete** observation of the request lifecycle
over **granular but incomplete** coverage of internal stages.

---

## 7. Smallest Implementable Shared Adapter Extension

The shared adapter (Assignment A) must add only:

```c
/* Fixed-size, run-local context */
typedef struct {
    uint8_t run_id[16];
    uint8_t request_id[16];
    uint32_t next_forward_id;
    uint64_t next_task_id;
    uint64_t request_task_id;
    uint32_t layer_count;        /* bound to 40 for Qwen */
    uint8_t active;              /* capture ON/OFF */
    uint32_t prefill_rows;       /* P */
    uint32_t decode_forwards;    /* D */
    uint32_t verify_rows;        /* R_verify */
} c30e_adapter_context;

/* Typed envelope for emission */
typedef struct {
    uint64_t task_id;
    uint64_t parent_task_id;
    uint32_t forward_id;
    uint32_t layer;
    uint8_t phase;               /* PREFILL/DECODE/VERIFY/MAINT */
    uint8_t operation;           /* allowlisted codes only */
    uint8_t authority;           /* DIRECT/INFERRED/UNAVAILABLE */
    uint8_t terminal;            /* completed/cancelled/failed/refused/rolled_back/discarded/incomplete */
    uint8_t abort_reason;
} c30e_adapter_envelope;

/* Translation helpers (no allocation, no locks) */
c30e_cctv_event *c30e_adapter_reserve_task(c30e_adapter_context *ctx,
    c30e_event_family family, uint8_t operation, uint8_t authority);
int c30e_adapter_commit_task(c30e_adapter_context *ctx,
    c30e_cctv_event *event, c30e_adapter_envelope *env);
```

**Invariants (unchanged from initial contract):**
- Allocate run/request IDs only after gates ON at selected request attempt
- Monotonic forward IDs, checked run-local task IDs
- Parent IDs describe observed logical containment
- Allowlisted operation labels only
- DIRECT at actual boundary, INFERRED with named rule, UNAVAILABLE with reason
- Terminal states: completed/cancelled/failed/refused/rolled_back/discarded/incomplete
- Never rewrite inference outcome (STOPPED/CANCELLED/NORMAL/START_FAILED)
- C30d summaries copied serially after region completes; not scheduled CPU time

---

## 8. C1-F01 through C1-F05 Disposition Summary

| Finding | Disposition |
|---------|-------------|
| **C1-F01 Computational multiplicity** | Corrected: prefill batched (1 call), decode/verify per-row; layer visits = 40 × (1 + D + R_verify); DeltaNet/MoE per-row only for decode/verify. 40-layer assumption bound to Qwen3.6-35B-A3B; other configs UNAVAILABLE. |
| **C1-F02 Timing semantics** | Specified for all 11 cameras: exact boundary, event family, timestamp, duration source, units, clock authority, identity, terminal state, multiplicity. Terminal-only acceptable only where duration directly measured. |
| **C1-F03 C30d reconciliation** | C30d is request-scoped (19 regions, up to 64 workers). Corrected from "19 per forward" to "1 summary + 19 region totals per request." Worker bodies are elapsed, not scheduled CPU. Schema limitation: no request-scoped C30d summary payload → per-worker detail UNAVAILABLE. |
| **C1-F04 MoE visibility** | Schema-v1 cannot distinguish 4 MoE stages. Maximal honest representation: whole-MoE envelope + inner regions as separate TASK events with `source_symbol` = region name. Analytical limitations explicit: non-additive, string not enum, no provenance, route weights/logits/residency UNAVAILABLE. No schema change authorized. |
| **C1-F05 Bounded window** | Window = one selected request attempt. Requirements satisfied. Validator limitation: cannot distinguish intentional partial scope from complete capture; requires explicit `observation_scope` label outside validator scope. |

---

## 9. Future Development Decomposition (unchanged ownership boundaries)

| Assignment | Ownership | Depends on | Boundary |
|------------|-----------|------------|----------|
| E2.3c1-A — shared adapter contract | adapter-owned headers/fixtures only | This contract independently approved | Freeze identity, authority, terminal states, privacy labels, 1,023-event profile, 860-event conservative profile, schema decision |
| E2.3c1-Q — Qwen logical/CPU cameras | `c/qwen36.c` and Qwen fixtures | A accepted; no schema change | Forward/phase/layer, attention/KV, DeltaNet, MoE aggregate, rollback, C30d request summary |
| E2.3c1-M — synchronous Metal camera | `c/backend_metal.mm` and backend fixtures | A accepted; Q ABI frozen | Encode/commit/terminal/publication/consume/discard only; no waits/callbacks |

Only Q and M are genuinely independent after A freezes ABI, identity
semantics, event budget, and operation labels. A owns no production source.

---

## 10. Stop Conditions

Stop and return for review if:
- The conservative profile exceeds 1,023 usable events
- Requires a new recorder index/thread/synchronization
- Needs per-event allocation
- Cannot preserve request identity
- Needs GPU waits or clock conversion
- Requires schema-v1 field overloading
- Requires MoE inner region emission that violates non-additive rule

E2.3c1-R1 ends with this refined docs-only contract and the handover
checkpoint; production execution remains separately unauthorized.

---

**End of E2.3c1-R1 Computational Camera Contract Refinement**

---

## E2.3c1-A assignment amendment (2026-12-15)

The independent reviewer decisions supplied with E2.3c1-A supersede R1's
proposed 860-event profile, one-request/one-window multiplicity and public
reserve/commit sketch. Preserve the preceding R1 analysis as historical
supporting evidence; do not use those superseded proposals as implementation
authority.

- Detailed scope is CPU-only, ordinary single-slot serving and the supported
  40-layer topology. It observes no more than the first two eligible actual
  main-trunk forward invocations. Prefill is one batched forward with actual
  rows; decode is one row. Verify/speculation, rollback and accelerated work
  are excluded. An unsupported invocation closes the window before it.
- Adapter constructors are limited to Forward, Layer, Attention, DeltaNet
  and whole-MoE envelopes; host-monotonic duration is measured at typed
  boundaries. Recorder reservation timestamps remain distinct. Request-to-
  forward containment is not a dependency edge.
- The fixed admission plan is 121 tasks × 3 events × two forwards = 726,
  plus three lifecycle events and 76 reserved optional C30d scalar metric
  events = 805 planned; 218 usable ring slots remain. The 76-event allowance
  does not authorize a compound C30d summary payload. The ring remains 1,024
  physical / 1,023 usable, with one producer, collector and terminal drain.
- Retain bounded scope/completeness metadata outside the recorder schema.
  Validator `COMPLETE_FOR_PROFILE` remains conditional on independent
  expectations, qualified cumulative footage scope and every other mandatory
  dimension. Recorder-run conservation is not whole-request completeness.
  Critical-path and recoverable-time eligibility remain UNKNOWN.
- No schema, validator, Qwen, Metal, Makefile, inference or production wiring
  change is authorized. Stop for independent review before Qwen wiring.

The E2.3c1-A implementation checkpoint and its unresolved qualification
obligations are recorded in the master handover. This amendment does not assert
independent acceptance.
