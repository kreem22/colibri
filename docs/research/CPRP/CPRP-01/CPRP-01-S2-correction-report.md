# CPRP-01-S2-CORRECTION — Focused Correction and New Discoveries

**Baseline:** `7006f5100cdf3eac21177b71a63e2bd632e26145` (read-only via `git show <rev>:<path>`)
**Target:** Qwen3.6-35B-A3B UD-IQ2_XXS MoE on Apple M4 MacBook Air (16 GB unified, fanless)
**Status:** Read-only research deliverable. No implementation, no experiments, no repository changes.

---

## 1. Executive correction

The S2 report's central premise was **wrong**: it claimed Colibri has no ARM NEON kernel for MoE and runs the scalar reference in `c/expert_ffn.h` on M4. That is false for the target execution path.

**What is actually true:**

- `c/expert_ffn.h` (AVX2/AVX-VNNI/SSE2/scalar, x86) is **not** the target path on ARM. Its `xf_dot_f32`/`xf_dot_i8` SIMD is x86-only and its scalar fallback exists only as a generic reference; nothing in it runs on M4 for the IQ2_XXS MoE path.

- The actual ARM execution path is `c/qwen36.c`: `moe_gq_decode` (S==1 decode fast path, ~line 7742) and `moe_gq_run` (~line 9890), which dispatch to **existing native ARM fused IQ2/IQ3 kernels** in `c/ggml_quants.h`:
  - `gq_dot_arm_iq2_xxs` / `gq_dot_arm_iq3_xxs` (fused sub-block decode + dot, no unpack buffer)
  - `gq_dot_arm_iq2_s` / `gq_dot_arm_iq3_s` (C22, fused IQ2_S/IQ3_S)
  - `gq_dot_arm_q4_k` / `gq_dot_arm_q5_k` (C24, fused Q4_K/Q5_K with exact min term)
  - `gq_arm_dot2` (`vdotq_s32` via FEAT_DotProd or `vmull`/`vpaddlq` fallback)
  - `GQ_DOT_GRID_ARM` (fused row dots with `vaddvq` accumulator)
  - C18 `gq_dec1` decode-once path (S>1, XXS types, stack scratch `dw`/`ds`)

- The dispatch condition (from `gq_row_all`, ARM section) selects the fused ARM grid path when:
  `((t == GQ_IQ2_XXS || t == GQ_IQ3_XXS) || ((t == GQ_IQ2_S || t == GQ_IQ3_S || t == GQ_Q4_K || t == GQ_Q5_K) && a->S == 1 && gq_fuse())) && I % 256 == 0`.
  C18 decode-once applies when `a->S > 1 && (t == GQ_IQ2_XXS || t == GQ_IQ3_XXS) && gq_dec1() && I <= 16384`.
  From S=4, `gq_rows_f8` takes over, so fused kernels keep S<=3.

- **9 ms is NOT SSD read latency.** It models the packed IQ2 weight byte volume (66 bytes/256-block for IQ2_XXS) divided by bandwidth — a theoretical byte-volume floor, not an I/O measurement. Correcting this invalidates the "9 ms < 17 ms is physically backwards" contradiction in S2; they measure different quantities (packed bytes vs unpacked DRAM residency).

**Consequence:** S2's top recommendation (write a native ARM packed-int4 dot kernel) addresses a problem that is **already solved** for the target path. C18, C22, C24 are existing optimizations, not gaps. The correction must reframe: investigate opportunities **within** the existing ARM kernels, not replace them.

---

## 2. What the existing ARM kernels already do (baseline, `7006f510`, `c/ggml_quants.h`)

### 2.1 Fused IQ2_XXS dot — `gq_dot_arm_iq2_xxs` (~lines 1998–2030)

For each activation row and each expert weight row:
1. Decodes IQ2_XXS sub-blocks (256 weights packed in 66 bytes) directly to `int8x16` registers via grid lookup + sign multiply (`gq_arm_sb_iq2_xxs`) — **no intermediate float unpack buffer**.
2. Dots against quantized int8 activation via `gq_arm_dot2`: FEAT_DotProd `vdotq_s32` on M4, or `vmull_s8`/`vpaddlq_s16` fallback.
3. Scales by `d * dxs[xb]` (per-block weight scale × per-block activation scale) via `vmlaq_n_f32`.
4. Accumulates with `vaddvq_f32` horizontal add at the end.

This is bit-identical to the scalar reference (C18 microbenchmark precheck maxdiff 0.0).

### 2.2 C18 decode-once — `gq_dec1` (~lines 2050–2120)

For S>1 (prefill), decodes each expert weight row **once** into stack scratch `dw[I]` (int8) + `ds[I/32]` (float scale), then dots every activation row against the shared decode. Bounded: `I <= 16384`, `I % 256 == 0`. Same bits as fused kernel. Measured MoE −33% to −49% prefill, decode unchanged (within drift), A/B sha-identical outputs.

### 2.3 C22 fused IQ2_S/IQ3_S — `gq_dot_arm_iq2_s` / `gq_dot_arm_iq3_s` (~lines 1967–1997)

Fused ARM sub-block decoders for IQ2_S/IQ3_S (the UD-IQ3_XXS decode regime), avoiding the 62–66% buffer round-trip cost of generic unpack + `gq_dot_i8`. Measured 29.5/24.2 GFLOPS flat at S==1 vs 13–14 GFLOPS generic.

### 2.4 C24 fused Q4_K/Q5_K with min term — `gq_dot_arm_q4_k` / `gq_dot_arm_q5_k` (~lines 1998–2030)

Fused Q4_K/Q5_K dots carrying `gq_dot_i8`'s exact min-term `fmaf` chain. Bench-verified bit-exact (phaseC24_bench_*), 2.22–2.26× / 1.98× speedup at S==1. Only ~1.1× end-to-end at Q4_K_M due to bandwidth bound (+66% expert bytes).

---

## 3. Opportunities within the existing ARM kernels (new discoveries)

### ND-1' — Scale-factor hoisting across gate/up pairs

**Observation:** `moe_gq_decode` computes gate I×D and up I×D expert rows for the **same activation row**. Both go through the same `gq_dot_arm_*` dot, which scales by `d * dxs[xb]` where `dxs[xb]` is the **per-block activation scale** (identical for gate and up since they read the same `x`).

**Opportunity:** The per-block activation scales `dxs[xb]` and the activation quantized codes `xq[b*32+i]` are computed once per row (`gq_quant_act`) but the dot kernel reloads them per expert. Gate and up could share a single `gq_act_set` call and reuse `dxs`/`xs` across both dots.

**Why Colibri may not already exploit it:** `gq_matmul_act` and the gate/up paths are separate call sites; the activation struct `gq_act` is per-call. No cross-expert reuse of activation quantization state is evident.

**Why it might fail:** Gate and up expert rows differ; the dot itself is the cost, not the scale load. If `gq_dot_arm_*` is already memory-bandwidth-bound on weight bytes, reusing activation scales saves only a few dozen bytes per row.

**Must be true:** Gate/up share the same activation row and quantization parameters; activation quantize cost is non-trivial vs dot cost.

**Cheapest investigation:** Model bytes: activation quantize = `I` int8 codes + `I/32` scales + `I/16` sums. Dot reads `I` weight bytes (packed) + `I/32` weight scales. Activation reuse saves `~1.31× I` bytes per expert pair (gate+up share one quantize). At F=512, H unknown, savings = `2 × 1.31 × H` bytes/token vs total `~122,880 × H` bytes/token active weights — ~2% at best. **Model-free; quantify activation quantize vs dot cycles on M4.**

### ND-2' — Zero-skip on IQ2_XXS sub-blocks

**Observation:** IQ2_XXS packs 256 int2 weights into 66 bytes with per-block scales. Many sub-blocks may be all zeros or near-zero (sparse expert weights post-training).

**Opportunity:** In `gq_arm_sb_iq2_xxs`, if a decoded sub-block is all zero, skip the `gq_arm_dot2` and `vmlaq_n_f32` entirely. With the grid lookup producing `int8x16`, a `vceqq_s8` zero-test followed by conditional skip could save compute.

**Why Colibri may not already exploit it:** The fused kernel unconditionally dots every sub-block. No sparsity exploitation in `ggml_quants.h` ARM kernels.

**Why it might fail:** Branch misprediction on random sparse patterns; zero sub-blocks may be rare in trained MoE weights; the `vdotq_s32` itself is cheap — the memory load of weight bytes may dominate, and skipping the dot doesn't save the load.

**Must be true:** Measurable fraction of all-zero sub-blocks in Qwen3.6-35B-A3B IQ2_XXS experts; dot cost > branch cost.

**Cheapest investigation:** Histogram of zero sub-blocks from the GGUF file (offline, no inference). **Model-free.**

### ND-3' — SME2 FP32 for the resident f32 dense trunk

**Observation:** The shared expert, lm_head, and final norm are resident f32 in RAM. `moe_gq_decode` down-projection `gq_matmul_act` and the dense trunk use f32 matmul. SME on M4 delivers >2.3 TFLOPS FP32 (documented) vs NEON.

**Opportunity:** Route the resident f32 dense matrices (shared expert, lm_head, final norm) through SME2/Accelerate `cblas_sgemm` or BNNS rather than NEON or scalar. The MoE expert dots stay on NEON (they're int2), but the f32 trunk gets SME.

**Why Colibri may not already exploit it:** Colibri's dense path appears to use its own kernels; `Q36_ATTN_SGEMM` gates Accelerate for attention but the trunk path is unclear from source read.

**Why it might fail:** The trunk is a small fraction of decode (MoE is 256 experts top-8 × 40 layers); SME FP32 doesn't touch the bandwidth-bound MoE dot. Amdahl limits end-to-end gain.

**Must be true:** Trunk f32 matmul is >10% of decode time; SME path beats existing NEON path for the trunk shapes.

**Cheapest investigation:** Profile trunk vs MoE ms/token from existing instrumentation (`q36_e1_iq2_cpu_done` hooks). **Model-free.**

### ND-4' — P/E-core pinning for MoE decode threads

**Observation:** M4 has 4 P-cores + 6 E-cores sharing unified memory. `moe_gq_decode` / `moe_gq_run` run on whatever core pthreads land on. The 30 DeltaNet + 10 attention layers plus MoE expert dots could be partitioned: MoE weight dots on P-cores, activation quantize and housekeeping on E-cores.

**Opportunity:** Explicit core affinity: pin the fused `gq_dot_arm_*` dot kernel threads to P-cores, leave E-cores for activation quantize, LRU management, and SSD I/O. Reduces P-core contention from background macOS tasks.

**Why Colibri may not already exploit it:** No `pthread_setaffinity_np` or `thread_policy` calls evident in `qwen36.c` MoE path.

**Why it might fail:** macOS scheduler already does this reasonably; fanless thermal means P-cores throttle together; pinning may hurt if E-cores are needed for burst.

**Must be true:** MoE decode is P-core compute-bound for some phase; scheduler is misplacing threads.

**Cheapest investigation:** Check `qwen36.c` for existing affinity calls (grep `pthread_setaffinity`/`thread_affinity`). If none, the idea is untested. **Model-free code check.**

### ND-5' — Activation-sum gating (skip expert when activation block sum ≈ 0)

**Observation:** `gq_quant_act` computes per-16 lane sums `xs[2b], xs[2b+1]` and per-block `dxs[b]`. If an entire 32-wide activation block is near zero, its dot with any expert weight row contributes ~nothing.

**Opportunity:** Before dispatching an expert dot, test whether the activation row's `xs`/`dxs` indicate near-zero blocks. Skip dots for blocks where `|sum| < epsilon`. This is a form of activation-driven sparse compute.

**Why Colibri may not already exploit it:** `gq_dot_arm_*` dots every block unconditionally. No activation-magnitude gating.

**Why it might fail:** Activations are rarely exactly zero; threshold tuning affects quality; branch overhead may exceed dot savings; the dot is already fast via `vdotq_s32`.

**Must be true:** Measurable fraction of near-zero activation blocks; quality impact acceptable.

**Cheapest investigation:** Offline trace: histogram of activation block sums from a calibration run. **Model-free (trace only, no new inference).**

### ND-6' — Cross-layer expert residency (temporal locality)

**Observation:** The same expert ID may be routed in consecutive layers. Colibri's LCache LRU evicts on pressure, but there's no explicit "keep expert across adjacent layers" policy.

**Opportunity:** When expert `e` is used in layer `l`, prefetch/pin it for layer `l+1` if router history shows high cross-layer correlation. This is different from ND-5 (predictive prefetch within a layer); this exploits cross-layer temporal locality.

**Why Colibri may not already exploit it:** LRU is global, not layer-aware. No cross-layer pinning in `qwen36.c` LCache.

**Why it might fail:** Top-8 routing may be pseudo-random across layers; cross-layer correlation may be low; pinning increases resident set and eviction pressure elsewhere.

**Must be true:** Expert IDs are correlated across adjacent layers (measurable from router traces).

**Cheapest investigation:** Offline router trace replay: cross-layer expert ID correlation histogram. **Model-free.**

### ND-7' — KV cache int8 compression for attention layers

**Observation:** 10/40 layers are full attention with f32 KV (40 KB/token, Q36_DEFAULT_MAX_CTX 8192). KV is recomputed per token and stored f32.

**Opportunity:** Compress KV to int8 (per-head or per-tensor scales) in the KV cache, decompress on read. 4× KV bytes reduction → 40 KB → 10 KB/token. Attention is 25% of layers; even partial KV compression helps bandwidth.

**Why Colibri may not already exploit it:** KV is f32 (`kv16.h`); no compression path evident.

**Why it might fail:** INT8 KV quantization degrades quality (known issue); decompression adds latency; attention is only 10/40 layers, DeltaNet dominates the rest.

**Must be true:** INT8 KV quality loss < acceptable threshold for Qwen3.6-35B-A3B; bandwidth saved > decompress cost.

**Cheapest investigation:** Quality gate: int8-quantize KV from a checkpoint, compare perplexity (offline, no inference on target). **Model-free (offline quantization test).**

---

## 4. Compressed execution techniques and low-bit math (new research)

### ND-8 — Direct LUT on packed IQ2 (T-MAC style, no decode-to-int8)

**Observation:** The existing `gq_arm_sb_iq2_xxs` decodes IQ2 nibbles to int8x16 then dots. T-MAC uses a lookup table indexed by the packed code directly, avoiding the decode step.

**Opportunity:** Replace the grid-lookup-decode-then-dot with a single LUT: for each 2-bit code (4 values: -2,-1,0,+1 after unbias) × activation int8 code, precompute the product. The dot becomes table lookups + accumulations. With 4 weight codes × 256 activation codes = 1024 entries per block, fits in L1.

**Why Colibri may not already exploit it:** The kernel uses grid lookup + `vdotq_s32`, which is already efficient. T-MAC LUT is a different math structure.

**Why it might fail:** IQ2_XXS has per-block scales and bias; the LUT must incorporate `scale × code` per block, making it `4 × 256 × num_blocks` entries — too large for L1 across many blocks. Numerics must match bit-exact.

**Must be true:** LUT fits in cache; bit-exact match with existing decode+dot; LUT lookup faster than `vdotq_s32` on M4.

**Cheapest investigation:** Cycle model: LUT load (L1) + add vs `vdotq_s32` + scale. **Model-free.**

### ND-9 — Packed-scale fusion (precompute scale×code)

**Observation:** IQ2_XXS stores 2-bit codes + per-block scale. The dot computes `scale × (code · activation)`. If codes are mostly {-1, 0, +1}, precomputing `scale × code` as int8 per weight would convert IQ2 (0.25 B/w) to int8 (1 B/w) — 4× bytes — but saves the scale multiply.

**Opportunity:** Not a win (4× bytes). Instead: exploit that `scale` is shared across 32 weights in a block. The existing kernel already does `vmlaq_n_f32(acc, p, scale × dxs[xb])` — one scale multiply per block, not per weight. This is already optimal.

**Assessment:** Existing kernel is already near-optimal for scale application. **No further gain here.**

---

## 5. Apple Silicon–specific approaches (new research)

### ND-10 — ANE for f32 dense trunk (conditional on private API)

**Observation:** ANE delivers ~19 TFLOPS FP16 at ~2 W (reverse-engineered, marketed 38 TOPS INT8). The resident f32 trunk (shared expert, lm_head, final norm) could run on ANE.

**Why Colibri may not already exploit it:** ANE has no public API; reverse-engineered only; version-fragile. Colibri has no ANE path.

**Why it might fail:** ANE SRAM ~32 MB — too small for 35B-scale weights; weights must stream from unified memory, making ANE bandwidth-bound too; private API breaks on macOS updates.

**Verdict:** Economically unattractive for Colibri (same conclusion as S2, but now for the right reason: ANE can't help the bandwidth-bound MoE dot anyway).

### ND-11 — Metal 4 matmul2d for MoE down-projection GEMV

**Observation:** `backend_metal.mm` already has an IQ2 GEMV/GEMM shader (fmt 1–8). Metal 4 matmul2d/cooperative tensors (public API) could replace runtime-compiled shader with tiled register-resident execution.

**Why Colibri may not already exploit it:** Existing shader works; Metal 4 migration is engineering work.

**Why it might fail:** Decode GEMV is memory-bandwidth-bound; GPU shares 120 GB/s pool with CPU; dispatch overhead may dominate for small GEMVs.

**Verdict:** Conditional. Model GPU GEMV bytes/s vs 120 GB/s floor first.

---

## 6. Corrected assessment: what's exhausted vs. what remains

### Previously exhausted (C18, C22, C24 exist and are adopted)

| Optimization | Status | Evidence |
|---|---|---|
| ARM fused IQ2_XXS dot | EXISTS | `gq_dot_arm_iq2_xxs` in `ggml_quants.h` @ `7006f510` |
| C18 decode-once | EXISTS, DEFAULT ON | `gq_dec1`, prefill −33% to −49%, A/B sha-identical |
| C22 fused IQ2_S/IQ3_S | EXISTS | `gq_dot_arm_iq2_s`/`iq3_s`, 29.5/24.2 GFLOPS S==1 |
| C24 fused Q4_K/Q5_K | EXISTS | `gq_dot_arm_q4_k`/`q5_k`, bit-exact, 2.22–2.26× S==1 |
| `gq_arm_dot2` with FEAT_DotProd | EXISTS | `vdotq_s32` on M4, vmull/vpaddl fallback |
| C31 adjacent-pair cooperation | EXISTS | `c31` in `moe_gq_run` |
| Metal fused gate/up | EXISTS | `q36_iq2_xxs_metal_*`, gated by `q36_iq2_metal_enabled()` |
| C25 MTP speculation | NEGATIVE | 92.4% acceptance, 11.28 tok/s OFF vs 9.70 ON |

### What remains (new opportunities, not previously identified)

ND-1' through ND-11 above. The highest-upside, cheapest to investigate:

1. **ND-1' (scale hoisting gate/up)** — model-free, ~2% byte savings at best, but zero implementation risk if activation reuse is already partially present.
2. **ND-2' (zero-sub-block skip)** — model-free histogram from GGUF file; could save compute if sparsity is high.
3. **ND-3' (SME2 for f32 trunk)** — model-free profile check; Amdahl-limited but complementary to MoE work.
4. **ND-4' (P/E-core pinning)** — model-free code check; if no affinity calls exist, worth testing.
5. **ND-5' (activation-sum gating)** — model-free trace histogram; quality risk.
6. **ND-6' (cross-layer expert residency)** — model-free router trace replay.
7. **ND-7' (int8 KV compression)** — offline quality test; attention is 25% of layers.
8. **ND-8 (direct LUT on packed IQ2)** — model-free cycle model; numerics risk.

---

## 7. Corrected probability assessments (decode-focused, replacing S2 Section 5)

| Direction | P≥5% | P≥20% | Conditional range | Notes |
|---|---|---|---|---|
| ND-1' scale hoisting gate/up | 30% | 5% | 0–5% | Small byte savings; Amdahl-limited |
| ND-2' zero-sub-block skip | 40% | 10% | 5–15% | Depends on weight sparsity (unknown) |
| ND-3' SME2 f32 trunk | 35% | 8% | 3–10% | Trunk is minor fraction of decode |
| ND-4' P/E-core pinning | 25% | 5% | 0–8% | Scheduler may already handle this |
| ND-5' activation-sum gating | 30% | 5% | 0–10% | Quality risk; activation rarely zero |
| ND-6' cross-layer residency | 45% | 15% | 5–20% | If router correlation is high |
| ND-7' int8 KV compression | 40% | 10% | 5–15% | Attention is 10/40 layers; quality risk |
| ND-8 direct LUT packed IQ2 | 20% | 3% | 0–8% | Numerics risk; existing kernel already good |
| C18/C22/C24 (existing) | 100% | 100% | Already realized | Not a future opportunity |

**Overall decode headroom:** The existing ARM fused kernels already achieve ~29–30 GFLOPS at S==1 vs ~13–14 GFLOPS generic. The remaining 34 ms → 17 ms gap is likely **not** scalar compute (that's fixed) but memory bandwidth and I/O. ND-6' (cross-layer residency) and ND-7' (KV compression) attack bytes/token directly — highest remaining upside.

---

## 8. Corrected 9 ms interpretation

**9 ms = packed IQ2 weight byte volume / bandwidth**, a theoretical floor based on `66 bytes/256-block` for IQ2_XXS. It is **not** SSD read latency. This means:

- 34 ms (measured MoE) vs 17 ms (int8-unpacked DRAM floor) vs 9 ms (packed byte volume floor) are **not** a clean hierarchy measuring the same thing.
- The true physical floor for decode is bounded by packed bytes read from memory: if all active IQ2 weights are resident, minimum = packed bytes / bandwidth. The 9 ms figure represents this floor only if weights are resident and bandwidth is fully utilized.
- SSD read latency is separate and only applies on expert cache misses (refetch).

**Corrected conclusion:** The 2× gap (34 vs 17 ms) is not fully explained by scalar compute (the ARM kernels are already fused and fast). The remaining gap is more likely memory bandwidth contention, I/O refetches, or activation quantize overhead — not missing SIMD.

---

## 9. Ranked model-free investigations (corrected)

1. **Confirm no `pthread_setaffinity_np`/`thread_affinity` in MoE path** (`qwen36.c`, `ggml_quants.h`). Zero cost. Informs ND-4'.
2. **Histogram of zero sub-blocks in IQ2_XXS GGUF experts** (offline file read, no inference). Zero cost. Informs ND-2'.
3. **Cross-layer expert ID correlation from router trace** (offline trace replay, no inference). Zero cost. Informs ND-6'.
4. **Activation block-sum histogram from calibration trace** (offline). Zero cost. Informs ND-5'.
5. **Profile trunk vs MoE ms/token from existing `q36_e1_iq2_cpu_done` hooks.** Zero cost. Informs ND-3'.
6. **INT8 KV offline quality test** (quantize checkpoint KV, compare perplexity). No target inference. Informs ND-7'.

---

## 10. Read-only boundaries honored

- Baseline inspected only via `git show 7006f510:<path>`. No files modified, no builds, no benchmarks, no inference, no Metal dispatches, no model downloads, no branch/worktree changes, no commits, no formal acceptance.
- All findings derived from source code at `7006f510` and external research cited in S2 bibliography (arXiv:2409.18779, Apple developer docs, MLX guides, T-MAC, PowerInfer-2, MoE-Infinity, Fermion, insiderllm.com ANE/MLX surveys).
