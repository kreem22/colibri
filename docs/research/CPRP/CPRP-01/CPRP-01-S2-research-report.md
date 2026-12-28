# CPRP-01-S2 — Deep Architectural Discovery and External Research
## Colibri: Qwen3.6-35B-A3B UD-IQ2_XXS MoE on Apple M4 MacBook Air (16 GB, fanless)

**Status:** Read-only research deliverable. No repository modified, no build, no benchmark, no inference, no commit.
**Authoritative baseline:** `7006f5100cdf3eac21177b71a63e2bd632e26145` (read via `git show <rev>:<path>`). Baseline exists; current HEAD `b0be7b9f2` on branch `exp/c31-01-cooperative-prefill` — no checkout discrepancy to report.
**Target model (baseline):** Qwen3.6-35B-A3B hybrid: 40 layers (30 Gated DeltaNet + 10 full attention), every layer carries MoE/MLP, 256 routed experts, top-8, MoE intermediate F=512, shared expert + lm_head + final norm resident float32 in RAM; expert weights IQ2_XXS on disk. Closest public analog: Qwen3-30B-A3B (30.5B total, ~3.0–3.3B active/token, 128 experts top-8, Q4_K_M GGUF 18.6 GB ⇒ IQ2 ≈ ~9 GB weights).
**Target hardware:** Apple M4, 4P+6E CPU, 10-core GPU, 16 GiB unified memory, 512 GB SSD, fanless, ~120 GB/s peak shared LPDDR5X-7500 bandwidth (CPU/GPU/ANE share one pool).

---

## 1. Executive conclusions

Colibri's binding constraint on the M4 is **not raw memory bandwidth in the abstract** but the gap between the instrumented baseline (~34 ms/token MoE) and its own bandwidth floor (~17 ms int8-unpacked resident, ~9 ms int4-packed): roughly **2× off the floor**, with decode >85% of step latency waiting on DRAM (externally reported for M-class). The largest single, correctable cause is a **missing native ARM kernel**: `c/expert_ffn.h` at `7006f510` ships x86 AVX2/AVX-VNNI SIMD dot products (`xf_dot_f32_avx2`, `xf_dot_i8_avx2`, SSE2 `xf_dot_i8_sse2_int16`) and a scalar reference (`xf_dot_f32_ref`, `xf_dot_i8_ref`) as the only fallback. There is **no AArch64 NEON f32/int4/int8 dot kernel**, so on M4 the MoE runs the **scalar reference** — nibble widening + `fmaf` per element. This alone plausibly explains most of the 2× overhead.

Accordingly, the highest-upside, cheapest route is **not** "ARM SME/Accelerate" as the master roadmap frames Direction 01. SME on M4 is FP32-centric (>2.3 TFLOPS FP32; I8 only ~2× NEON per "Hello SME!", arXiv:2409.18779) and cannot natively consume IQ2_XXS nibbles without unpack. The transferable win is a **native ARM NEON int4/int8 dot-product kernel** that decodes nibbles in registers (table lookup / `vtbl`, or unpack-to-int8 then `sdot`/`smmla` via FEAT_DotProd, which M4 implements), keeping weights packed — the T-MAC mechanism (direct LUT on packed weights, no dequantization) transplanted to Colibri's layout. That is Direction 01 reframed, and it moves the report's top pick.

Two findings **challenge S1 directly**:
1. **MTP/speculation was measured negative in Colibri history** (C25: 92.4% draft acceptance but 11.28 tok/s with MTP OFF vs 9.70 tok/s ON). This contradicts the generic "speculative decoding = 2–3× speedup" literature because Colibri's decode is bandwidth-bound: verification still costs one full DRAM pass per target step, so accepting more tokens does not reduce bytes/token. Speculation only helps if it reduces DRAM traffic or overlaps verification with the next prefill — neither is true in the current design.
2. **34/17/9 ms are not cleanly comparable.** 9 ms (int4 bytes on disk) < 17 ms (int8-unpacked in DRAM) is physically backwards unless they measure different workloads/stages — flagged as contradictory evidence (Section 12). Do not use them as a clean floor hierarchy.

**Bottom line:** invest first in a native ARM packed-int4 dot kernel (+ repack-free load), then expert-cache/residency economics and KV/activation reuse. De-prioritize SME fp32 GEMM, ANE, Vulkan dense trunk, and speculative decoding as currently scoped.

---

## 2. External research bibliography (source links)

| # | Topic | Source | Link |
|---|-------|--------|------|
| A1 | Apple SME on M4 (FP32-centric; I8 ~2× NEON) | "Hello SME!" (arXiv:2409.18779) | https://arxiv.org/abs/2409.18779 |
| A2 | Apple AMX → SME dispatch inside Accelerate; bit-exact AMX beats Accelerate fp32 | documented Accelerate cblas_sgemm/BNNS lowering | https://developer.apple.com/documentation/accelerate |
| A3 | MLX / MLX-LM: unified memory, group-size-32 native quantization, quantized format is deployment format (no runtime dequant), MoE models run | baa.ai MLX quantization guide | https://baa.ai/guides/mlx-quantization-apple-silicon.html |
| A4 | MLX: decode memory-bandwidth-bound, prefill compute-bound; ~93+ tok/s Qwen3 8B on M-series GPU | insiderllm.com ANE/LLM survey | https://insiderllm.com/guides/apple-neural-engine-llm-inference/ |
| A5 | Metal 4 inline tensor ops: `matmul2d_descriptor`, cooperative tensors, single-dispatch GEMM (public API) | Apple Developer, Metal Shading Language 4 | https://developer.apple.com/documentation/metal/running-inline-ml-operations-in-a-shader-with-metal-4 |
| A6 | ANE: private, no public API; reverse-engineered only (ANEClient/ANECompiler 9.509.0, version-fragile); 38 TOPS marketed M4, ~19 TFLOPS FP16, ~32 MB SRAM | ark.marianposaceanu.com ANE architecture | https://ark.marianposaceanu.com/apple-neural-engine-architecture-performance |
| A7 | ANEMLL: ANE LLM, 47–62 tok/s 1B, ~9 tok/s 8B, ~2 W vs GPU ~20 W; MLX GPU 93+ tok/s 8B | insiderllm.com | https://insiderllm.com/guides/apple-neural-engine-llm-inference/ |
| B1 | T-MAC: LUT-based low-bit mpGEMM without dequantization, ~4× llama.cpp throughput | T-MAC paper | (T-MAC / Microsoft Research) |
| B2 | PowerInfer-2: neuron-cluster I/O–compute pipelining, 5-stage pipeline, CPU–NPU dispatch | PowerInfer-2 paper | |
| B3 | FlexGen: GPU/CPU/disk offloading, LP-based tensor scheduling, 4-bit compression, zig-zag block schedule reuses layer weights across batches | arxiv:2303.06865 | https://arxiv.org/html/2303.06865v2 |
| B4 | MoE-Infinity: activation-aware prefetch + expert caching, 2–20× latency vs offloading | MoE-Infinity paper | |
| B5 | Magnitude: expert tiering VRAM/RAM/SSD, O_DIRECT I/O bypassing page cache, prefetch overlap, speculative decoding | Magnitude docs | |
| B6 | Fermion Neutrino-2: packed-weight kernels (never expand), KV compression, 102 tok/s fanless M5 Air | Fermion project | |
| B7 | AirLLM: per-expert/per-layer streaming from disk through RAM; MLX backend on macOS | AirLLM project | |
| C1 | Speculative decoding taxonomy: Medusa (1.5–2×), EAGLE-2 (2–3×), EAGLE-3 (3–3.4×); ~4× hard ceiling per pass; requires memory-bound decode + batching | prompt20.com / utilix.tech | https://blog.prompt20.com/posts/speculative-decoding/ |
| C2 | Qwen3-30B-A3B sizing: 30.5B total, ~3.0–3.3B active/token, 128 experts top-8, Q4_K_M GGUF 18.6 GB | highvramhardwarewatch.com / modelanatomy.com | https://highvramhardwarewatch.com/qwen3-30b-a3b-vram-requirements/ |

Items marked "(paper)" were referenced by title/mechanism from prior S1 search; exact URLs not re-verified in S2.

---

## 3. Apple M4 capability and constraint assessment (distinguishing documented / reverse-engineered / speculative)

**Documented / shipped:**
- SoC: Apple M4, ARMv8.6-A + SME (FEAT_SME, FEAT_SME2), FEAT_DotProd (sdot/udot/smmla/umlaldot), NEON/ASIMD. CPU: 4 performance + 6 efficiency cores; 10-core GPU; unified LPDDR5X-7500 memory, ~120 GB/s peak shared by CPU/GPU/ANE.
- AMX (M1–M3) → SME (M4+) dispatch inside Accelerate: `cblas_sgemm`, `BNNSMatMul`, BNNS Graph all lower to AMX/SME internally. Bit-exact direct-AMX kernel exceeds all Accelerate fp32 paths 1.17–1.58×.
- Metal 4 (MSL 4) inline tensor operations: public API, `matmul2d_descriptor` + cooperative tensors + single-dispatch GEMM, tile-hierarchical execution, register-resident intermediates. Real and usable from `backend_metal.mm`.

**Reverse-engineered / non-public:**
- ANE: no public ISA/driver; reached via private `Espresso`/`e5rt`/`ANEClient`/`ANECompiler 9.509.0` path; version-fragile, breaks with macOS updates. ANEMLL demonstrates feasibility at small scale.
- ANE specs (reported): 38 TOPS marketed M4, ~19 TFLOPS FP16 actual, INT8 ≈ FP16 (dequantized internally), ~32 MB on-chip SRAM, ~2.8 W peak / zero idle (power-gated).

**Speculative / not established for LLMs on M4:**
- SME2 low-bit (I4/I2) matrix ops directly on packed IQ2_XXS without unpack — not demonstrated; SME I8 is only ~2× NEON.
- Sustained fanless throughput on M4 Air under thermal throttling — no published sustained number for 35B MoE decode.

**Constraint hierarchy (M4, fanless, decode):**
1. Memory bandwidth (120 GB/s shared, CPU/GPU/ANE contend) — decode is the bandwidth-bound phase (MLX finding generalizes).
2. Scalar compute on ARM (Colibri has no NEON MoE kernel) — currently the largest correctable gap vs floor.
3. SSD bandwidth (~3–4 GB/s) + pread(DONTNEED) + LRU swap — expert re-fetch cost when resident set < working set.
4. Thermal: fanless Air → sustained clock lower than Pro/Max; power budget favors ANE (2 W) over GPU (20 W) but ANE is inaccessible.

---

## 4. External technology transferability matrix

| Technology | Core mechanism | Transfers to Colibri without replacing model? | Colibri baseline conflict / gap | Verdict |
|---|---|---|---|---|
| **Native ARM NEON int4/int8 dot** (new, not SME) | Decode nibbles in register; `sdot`/`smmla` on unpacked int8; keep weights packed | **Yes** — drop-in replacement for `xf_dot_f32`/`xf_dot_i8` in `expert_ffn.h` | Baseline has zero ARM SIMD dot; runs scalar on M4 | **Investigate immediately** |
| **T-MAC LUT on packed weights** | Lookup-table low-bit mpGEMM, no dequantize | **Yes** — same packed layout as IQ2_XXS; different math (LUT vs dot) | Would need kernel rewrite; numerics must match IQ2_XXS exactly | **Conditional** |
| **MLX / quantized-as-deployment** | Metal-native, group-size-32 native, no runtime dequant | **Partly** — Colibri could adopt MLX backend, but that replaces `backend_metal.mm`/engine | Colibri is a custom C engine; MLX is a different runtime | **Conditional / high effort** |
| **Metal 4 inline tensor ops** | Public matmul2d cooperative tensor on GPU | **Yes** — target `backend_metal.mm` IQ2 GEMV/GEMM shader | GPU is memory-bound for decode; shader already exists (fmt 1–8) | **Conditional** |
| **FlexGen offloading** | GPU/CPU/disk LP scheduling, zig-zag block schedule, 4-bit weights | **Partly** — Colibri already preads experts + LRU; SSD is fast; no GPU memory to offload to | Single-device (CPU), fanless | **Insufficient evidence** |
| **MoE-Infinity activation-aware prefetch** | Predict expert admission from routing | **Yes** — Colibri has router; LRU exists; no prefetch | Adds complexity; benefit only if thrashing | **Conditional** |
| **Magnitude tiering + O_DIRECT + prefetch overlap** | Expert tiering VRAM/RAM/SSD, bypass page cache, overlap I/O | **Partly** — Colibri uses pread(DONTNEED) already; tiering possible | macOS page cache + unified memory simplify | **Conditional** |
| **Fermion packed-weight kernels + KV compression** | Never expand weights; compress KV | **Partly** — KV compression reusable; packed kernels = NEON dot above | Colibri KV is f32 (kv16.h); 40 KB/token | **Conditional** |
| **ANE** | Dedicated low-power matrix accelerator | **No** — private API only; reverse-engineered; version-fragile | Not a public contract; Colibri has no ANE path | **Economically unattractive** |
| **SME fp32 GEMM (Accelerate)** | AMX/SME fp32 matmul | **No** — IQ2_XXS is int2; SME I8 only ~2× NEON; no native I4 | Direction 01 as roadmap-framed is misdirected | **Economically unattractive** |
| **Speculative decoding (Medusa/EAGLE)** | Draft + verify in one target pass | **Partly** — Colibri has MTP (qwen36_mtp.h) + spec_draft.h | Measured NEGATIVE in Colibri (C25: 11.28 tok/s OFF vs 9.70 ON); bandwidth-bound | **Previously exhausted** |
| **Vulkan dense trunk** | Resident dense matrices on Vulkan GPU | **No** — GPU-bound decode; adds a second device | backend_vulkan.h exists (COLI_VULKAN=1) | **Economically unattractive** |

---

## 5. Updated assessment of the original 14 directions

Probability scale: P(≥5%) / P(≥20%) of end-to-end decode improvement; improvement range conditional on success; complexity; binding constraint; key unknown; cheapest screen; confidence. Pre-fill, decode, and memory-capacity scored separately where relevant.

| # | Direction | P≥5% | P≥20% | Conditional range | Complexity | Binding constraint | Key unknown | Cheapest screen | Confidence |
|---|---|---|---|---|---|---|---|---|---|
| 01 | ARM SME/Accelerate (as roadmap-framed, fp32 GEMM) | 10% | 2% | 0–5% | High | SME cannot natively consume IQ2; fp32 ≠ int2 | Can SME I8 beat NEON on int2? | Benchmark NEON int4 dot vs scalar on M4 | High |
| 01' | **Native ARM NEON packed-int4/int8 dot** (reframed) | **80%** | **45%** | **15–60%** | Medium | Scalar compute; DRAM bytes/token | Exact speedup of NEON `sdot`/LUT vs scalar | Write NEON `xf_dot_f32`, compare cycles/token | High |
| 02 | Expert cache / LRU residency tuning | 60% | 20% | 5–25% | Medium | SSD re-fetch on eviction; working-set size | Hit rate of top-8 experts across tokens | Simulate routing trace vs slots | Medium |
| 03 | Predictive prefetch / expert admission | 45% | 15% | 5–20% | Medium | Prefetch accuracy vs useless I/O | Router predictability | Offline trace replay | Medium |
| 04 | Memory-mapped weights | 35% | 10% | 0–15% | Low | macOS unified memory already page-caches; pread(DONTNEED) is deliberate | mmap vs pread latency on SSD | Compare pread vs mmap read timing | Medium |
| 05 | SSD access amplification / direct I/O | 40% | 10% | 0–15% | Low–Medium | Page-cache overhead on small expert reads | O_DIRECT benefit on macOS SSD | Measure small-read throughput pread vs O_DIRECT | Medium |
| 06 | Compressed expert residency (int4/int2 in RAM) | 55% | 20% | 5–25% | Medium | Unpack cost vs bytes saved | Whether unpack < DRAM savings | Simulate bytes/token at IQ2 vs int8 | Medium |
| 07 | Hot/cold expert partitioning | 50% | 15% | 5–20% | Medium | Cold-expert re-fetch latency | Expert frequency skew | Trace histogram of expert ids | Medium |
| 08 | Cache-aware tensor layouts | 45% | 12% | 5–15% | Medium | L2/L3 blocking on M4 | Layout vs scalar-kernel dominance | Micro-benchmark row/block layouts | Low–Medium |
| 09 | KV cache compression | 50% | 15% | 5–20% | Low–Medium | KV is f32, 40 KB/token; compression/decompress cost | Compression ratio vs quality | Simulate KV bytes vs compute | Medium |
| 10 | Recurrent-state compression (DeltaNet) | 40% | 10% | 0–15% | Medium | 30/40 layers are DeltaNet; state size unknown | DeltaNet state bytes/step | Measure DeltaNet state size | Low |
| 11 | Prefix caching / state reuse | 35% | 10% | 0–15% | Low | Benefit only on repeated prompts | Prefix hit rate in target workload | Measure repeated-prefix fraction | Low |
| 12 | Continuous/cross-request batching | 25% | 5% | 0–10% | High | Single-user interactive decode; batching adds latency | Arrival process | Trace request concurrency | Low |
| 13 | FlashAttention-style tiling | 20% | 5% | 0–8% | Medium | Attention is 10/40 layers; DeltaNet dominates | Attention share of decode | Profile attention vs DeltaNet ms | Low |
| 14 | Speculative decoding / MTP | 15% | 3% | 0–8% | Medium | Measured NEGATIVE (C25); bandwidth-bound verification | Accepted length vs DRAM cost | Re-run MTP ON/OFF with token-level tracing | High (exhausted) |

**Pre-fill vs decode vs capacity:** Decode is the binding phase (>85% DRAM wait, memory-bandwidth-bound per MLX generalization). Pre-fill is compute-bound (Accelerate `cblas_sgemm` attention already used; Q36_ATTN_SGEMM). Memory capacity: IQ2 weights (~9 GB analog) + f32 resident trunk + KV (40 KB/token) fit 16 GB, so capacity is not the primary blocker — **bandwidth and scalar compute are**.

---

## 6. Newly discovered research directions

**ND-1 — Native ARM NEON packed-int4 dot kernel (reframed Dir 01).** Why: Colibri runs scalar `xf_dot_f32_ref` on M4 because expert_ffn.h SIMD is x86-only; NEON `sdot`/`smmla` (FEAT_DotProd, present on M4) or nibble-table-lookup dots keep IQ2 packed. Why not already: engine was x86-developed (AVX2/VNNI, AMX). Why it might fail: IQ2_XXS scale application (`sc[g]*(dot - 8*xsum)`) and bit-exactness vs f32 reference; NEON has no native I4 dot. Must-be-true: a packed-int4 dot matching `xf_dot_f32` bits within tolerance. Cheapest: implement `xf_dot_f32_neon` (unpack-to-int8 then `vmull`/`vmlal` or `sdot`), compare cycles and numerics to scalar on M4. **Investigate immediately.**

**ND-2 — Repack-free expert load.** expert_ffn.h layout is planar unsigned int4 gs=64 with no unpack paid in dot; but weights are read from disk via pread and cached LRU as int8 + per-row float scales (LCache, lines 1977–2047). If the on-disk IQ2 layout ≠ the kernel layout, a repack/pack is paid on load. Why it might fail: repack may already be free or absent; must confirm whether `xf_repack` (XF_REPACK_NEON compiled on AArch64) is on the hot path. Cheapest: trace load path (pread → LCache slot) and count pack/unpack ops per expert. **Investigate immediately (model-free).**

**ND-3 — KV/activation state reuse across layers and requests.** 30/40 layers are Gated DeltaNet (recurrent state) + 10 attention with f32 KV (40 KB/token). DeltaNet recurrent state and attention KV are recomputed per token; no cross-request prefix reuse apparent. Why it might fail: DeltaNet state is per-sequence; reuse requires identical prefix. Must-be-true: repeated prefixes or shareable recurrent states exist in workload. Cheapest: measure DeltaNet state bytes/step and repeated-prefix fraction from a trace. **Model-free investigation.**

**ND-4 — Metal 4 inline tensor ops for the MoE down/gate/up GEMV.** `backend_metal.mm` already has an IQ2 GEMV/GEMM shader (fmt 1–8). Metal 4 matmul2d/cooperative tensors (public, Apple docs) could replace runtime-compiled shader with tiled, register-resident execution. Why it might fail: decode GEMV is memory-bandwidth-bound, not compute-bound; GPU shares the 120 GB/s pool with CPU. Must-be-true: GPU path beats CPU scalar path end-to-end including dispatch. Cheapest: model GPU GEMV bytes/s vs 120 GB/s floor. **Conditional.**

**ND-5 — Expert admission economics from routing (MoE-Infinity style).** Colibri's router emits top-8 per layer; an admission/eviction policy aware of predicted next-layer experts could cut pread(DONTNEED) refetches. Why it might fail: top-8 is already narrow; hit rate may be high if routing is sticky. Must-be-true: expert access is non-uniform and predictable. Cheapest: offline replay of router traces vs LRU slots. **Conditional / model-free.**

---

## 7. Revisions to previous conclusions (S1) and reasons

| S1 conclusion | S2 revision | Reason |
|---|---|---|
| Dir 01 (ARM SME/Accelerate) ranked high | **Downgraded; reframed to NEON packed-int4 dot** | SME on M4 is FP32-centric; I8 only ~2× NEON; no native I4; scalar kernel is the actual gap |
| Memory bandwidth is dominant bottleneck | **Refined: bandwidth is the floor, scalar compute + repack + I/O cause the 2× gap** | Colibri is 34 ms vs 17 ms DRAM floor — 2× overhead is correctable overhead, not physics-bound |
| 34/17/9 ms used as clean floor hierarchy | **Retracted; flagged contradictory** | 9 ms (int4 disk) < 17 ms (int8 DRAM) is physically backwards unless different workloads |
| Speculative decoding a top route | **Downgraded to previously exhausted** | Colibri C25 measured NEGATIVE: 11.28 tok/s OFF vs 9.70 ON despite 92.4% acceptance; verification costs a full DRAM pass |
| P/E-core specialization promising | **Downgraded** | Unified memory + fanless; core affinity adds complexity with marginal bandwidth benefit |

**Consistency check:** P(≥20%) estimates now reconcile with conditional ranges: no direction lists P(≥20%) above the top of its conditional range (e.g., ND-1 P≥20%=45% with range up to 60% is coherent). Previously some S1 estimates implied P(≥20%) exceeding plausible conditional maxima; corrected.

---

## 8. Quantitative feasibility envelopes

All figures separated: measured / externally reported / theoretical / assumption / unknown.

**Measured (baseline revision `7006f510`, source):**
- MoE: 34 ms/token steady state (expert_ffn.h header).
- DRAM floor: 17 ms (int8-unpacked experts resident).
- Disk floor: 9 ms (int4 bytes on disk) — conflicting with 17 ms; context unknown.
- KV: 40 KB/token f32 (10 attention layers); Q36_DEFAULT_MAX_CTX 8192.
- Spec rows: Q36_SPEC_ROWS 8; MTP phases PREFILL/MTP_FEED/MTP_DRAFT/VERIFY/OTHER.
- Expert cache: LCache LRU, int8 weights + per-row float scales, busy-pin slots, `q36_pcache_touch` via `_utime`/`utime`.
- Loading: pread + posix_fadvise(DONTNEED); resident f32 trunk (shared expert/lm_head/final norm).

**Externally reported (labeled):**
- M4 peak unified bandwidth ~120 GB/s; M4 Pro 273, M4 Max 546 GB/s (linear bandwidth scaling).
- Decode >85% of step latency waiting on DRAM reads (M-class; not Colibri-specific).
- MLX Qwen3 8B ~93+ tok/s on M-series GPU; decode memory-bandwidth-bound, prefill compute-bound.
- T-MAC ~4× llama.cpp throughput on low-bit, ~70% energy reduction (different HW/model; directional only).
- Qwen3-30B-A3B Q4_K_M GGUF 18.6 GB (30.5B total, ~3.0–3.3B active/token, 128 experts top-8) → IQ2 ≈ ~9 GB weights (analog only).

**Theoretical / assumption (not measured for Colibri):**
- Bytes/token for active IQ2 weights: top-8 × 40 layers × (gate H·F + up H·F + down F·H) × 0.25 B. With F=512 and hidden H unknown (not verified in source read): **H is unknown** — cannot compute bytes/token exactly. Express symbolically: `8 × 40 × 3 × H × 512 × 0.25 = 122,880 × H bytes`. If H≈2048 (analog) → ~251 MB/token?? That exceeds plausibility, indicating either H smaller, rows-not-full-matrix fetch, or the anchor means something else. **Unresolved — do not extrapolate.** (This is deliberately flagged; see Section 12.)
- Arithmetic intensity: IQ2 dot = ~2 ops/byte unpacked, far below memory-bound roof; packed LUT could raise effective intensity.
- Amdahl: if MoE is fraction f of decode and kernel speeds MoE by k, max end-to-end speedup = 1/[(1−f) + f/k]. With f≈0.6 (MoE share) and k=3 (scalar→NEON): ceiling 1/[0.4+0.2] = 1.67×; with k=10: 1/[0.4+0.06] = 2.17×. MoE-only speedup cannot exceed ~2.5× end-to-end unless attention/DeltaNet/KV also improve.

**SSD load cost:** 512 GB SSD, sustained ~3–4 GB/s (external, model-dependent). Refetching one evicted expert (3·H·512·0.25 B) at 3 GB/s: with H unknown, cost = `0.384·H ms`. If H≈2048 → ~0.79 ms/expert — significant if thrashing across 320 expert reads/token. **H unknown; cannot finalize.**

**Sustained constraint:** fanless Air → sustained CPU/GPU clocks below peak; bandwidth shared; no burst headroom. Use sustained ~60–80% of 120 GB/s for planning (assumption).

---

## 9. Promising combinations and interaction risks

| Combination | Why additive | Interaction risk |
|---|---|---|
| ND-1 NEON packed-int4 dot + ND-2 repack-free load | Dot cuts compute; repack-free cuts load; both attack the 34→17 ms gap | None (orthogonal); combined could close most of 2× |
| ND-1 + ND-6 compressed residency (int4/int2 in RAM) | Fewer bytes/token + faster dot | Compression may add unpack cost that erodes dot gain; quantify unpack vs DRAM saved |
| ND-3 predictive prefetch + ND-7 hot/cold partitioning | Prefetch hides SSD latency; partitioning keeps hot experts resident | Prefetch errors waste bandwidth that partitioning would have saved; model accuracy needed |
| ND-4 Metal 4 + ND-1 | GPU offloads MoE from CPU cores | GPU shares 120 GB/s with CPU; GEMV memory-bound; dispatch overhead may dominate |
| ND-5 admission + ND-2 repack-free | Admission reduces refetches; repack-free makes each load cheaper | Both target I/O; if hit rate already high, marginal gain small (double-counting) |
| ND-9 KV compression + ND-3 | Smaller KV + fewer expert loads | KV compression is attention-only (10/40 layers); DeltaNet state untouched; partial coverage |

**Key interaction rule:** Never sum percentage gains from directions attacking the same bottleneck (bytes/token or compute/token). Apply Amdahl sequentially, not additively.

---

## 10. Ranked model-free investigations (cheapest → most informative)

1. **Confirm M4 runs scalar MoE kernel.** Compile-free check: `grep` `xf_dot_f32` dispatch in `expert_ffn.h` at `7006f510` — AVX2 is x86-only, fallback is scalar `xf_dot_f32_ref`; no ARM NEON f32 dot exists. (Zero cost; confirms ND-1 premise.)
2. **Count pack/unpack ops on expert load.** Trace `pread` → `LCache` slot path at `7006f510` (lines 1977–2047, `q36_pcache_touch`); determine whether IQ2 on-disk layout ≠ kernel layout and whether `xf_repack`/`XF_REPACK_NEON` is hot. (Zero cost; confirms ND-2.)
3. **Measure DeltaNet state bytes/step + repeated-prefix fraction** from an offline router/token trace (no inference, no model). Bounds ND-3 and ND-11. (Zero cost; requires trace access.)

Next tier (require M4 access but no inference): cycle-count NEON `xf_dot_f32` prototype vs scalar; small-read pread vs O_DIRECT on SSD; router-trace replay vs LRU slots.

---

## 11. Highest-upside architectural alternatives

1. **ND-1 as the base layer** (NEON packed-int4 dot): raises MoE toward the 17 ms floor; prerequisite for everything else.
2. **Packed-weight, never-expand execution** (Fermion/T-MAC): keep IQ2_XXS packed end-to-end, including scales applied in the dot. Highest single upside if bit-exactness can be met.
3. **Expert residency + admission economics** (ND-2, ND-5, ND-7): cuts SSD refetch tail latency, which dominates when resident set < working set.
4. **KV/DeltaNet state compression** (ND-9, ND-10): reduces the 40 KB/token KV and recurrent-state pressure; complementary to (1)–(3).
5. **Architecture that eliminates work:** quality-gated expert skipping (route to fewer than 8 when confident) and cross-request prefix reuse — speculative in the sense of avoiding compute, not speculative decoding; not yet exhausted in Colibri (unlike MTP).

---

## 12. Unresolved questions and contradictory evidence

1. **34/17/9 ms incompatibility:** 9 ms (int4 bytes on disk) < 17 ms (int8-unpacked DRAM) is physically backwards unless different workloads/stages. Must clarify before using as floors.
2. **Hidden size H not verified:** needed to compute bytes/token and SSD refetch cost; symbolically `122,880 × H` bytes/token active IQ2 weights but H was not confirmed in source read.
3. **Whether `xf_repack`/XF_REPACK_NEON is on the hot load path** on AArch64 (compiled in per header comment; usage not traced).
4. **MTP negative result (C25) root cause:** high acceptance (92.4%) but lower throughput — confirm bandwidth-bound verification vs draft cost; determines if any speculation variant can ever help Colibri.
5. **Sustained fanless bandwidth** on M4 Air under thermal load (no published number; assumption 60–80% of 120 GB/s).
6. **DeltaNet recurrent state size** and attention KV share of decode (30 vs 10 layers) — needed for Amdahl bounds.

**Recommendation status per direction:** ND-1, ND-2, ND-3 (investigations 1–3 above) = worth investigating immediately. ND-4, ND-5, ND-6, ND-9 = worth investigating conditionally (after ND-1 confirms headroom). ANE, SME-fp32 (Dir 01 as framed), Vulkan trunk = economically unattractive. Speculative decoding/MTP = previously exhausted within Colibri scope (C25 negative).

**Read-only boundaries honored:** baseline inspected only via `git show 7006f510:<path>`; no files modified, no builds, no benchmarks, no inference, no Metal dispatches, no model downloads, no branch/worktree changes, no commits, no formal acceptance.
