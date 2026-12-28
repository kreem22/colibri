# CPRP-01 — Independent Architectural Assessment, Colibri on M4 MacBook Air / Qwen3.6-35B-A3B UD-IQ2_XXS

**Baseline verified:** commit `7006f5100cdf3eac21177b71a63e2bd632e26145` exists; current HEAD `b0be7b9f2` on `exp/c31-01-cooperative-prefill`. No checkout changes made. All findings are model-free; zero inference/Metal/build activity performed.

## 1. Executive assessment

Colibri's binding constraint on the M4 MacBook Air is **memory bandwidth and expert I/O, not raw compute**. The roadmap's own source notes give the anchor numbers: at full expert residency, MoE costs **34 ms/token** against a DRAM bandwidth floor of **17 ms** for int8-unpacked experts and **9 ms** for the int4 bytes actually on disk (`c/expert_ffn.h`). Decode is therefore ~2× off the bandwidth floor even when nothing is being fetched from disk; any uncached expert triggers a ~100 MB+ SSD read on a fanless 16 GiB unified-memory machine where CPU, GPU and ANE share one 120 GB/s (peak) memory pool. Prefill is compute-plus-KV-traffic bound over long prompts.

Consequently, directions that attack **per-token bytes moved** (expert layout/prefetch, KV/state compression, exact work reuse) have the highest expected value per engineering hour; directions that attack **compute speed of an already bandwidth-bound path** (generic SME kernels, CPU/GPU splitting, Metal 4 fusion without a new bottleneck) have low ceilings; and directions whose history is already negative (cooperative pair selection, broader cooperation, ANE offload) should stay parked unless genuinely new evidence appears.

Probabilities below are subjective research priors (decimals, e.g. 0.40 = 40%), not measured statistics. "Conditional range" assumes the direction is implemented well *and* its key assumption holds. "End-to-end" means TTFT for prefill-phase gains, tokens/s for decode-phase gains, and context-length/headroom for memory-capacity gains — I score each phase separately because no single direction moves all three.

## 2. Ranked table (all 14 directions)

Ranked by **value of investigating** (expected decision value × cheapness of falsification), not by best-case upside.

| Rank | Dir | P(≥5%) | P(≥20%) | Conditional range if successful | Complexity | Principal constraint | Key unknown | Cheapest discriminating screen | Conf. |
|-----|-----|--------|---------|----------------------------------|------------|----------------------|-------------|-------------------------------|-------|
| 1 | 11 — Eliminate work / reuse state | 0.55 | 0.20 | Prefill/TTFT +10–60% on repeated prefixes; decode ~0%; capacity neutral | Low–medium | Cache invalidation, state restore cost, privacy | Share of repeated work in real agent sessions | Privacy-safe prefix-identity analysis of historical sessions | 0.70 |
| 2 | 06 — KV / recurrent-state efficiency | 0.50 | 0.15 | Prefill bandwidth −25–50%; capacity +2–4× at long context; decode BW −10–25% | Medium–high (quality gate) | KV traffic in prefill; DeltaNet recurrence state size | True long-context mix + quality impact of quantized state | Byte accounting from allocations; KIVI/TurboQuant bounds on paper | 0.65 |
| 3 | 04 — Cost-aware expert prefetch | 0.40 | 0.08 | TTFT +5–25%; decode stall cut proportional to miss share | Low–medium | SSD bandwidth vs resident cache | Actual stall share of end-to-end time | Offline replay of `pilot_prefetch` + LRU traces (hit/wasted bytes) | 0.70 |
| 4 | 05 — Expert storage layout / pipelining | 0.45 | 0.12 | Decode +5–30% when misses dominate; warm-up TTFT | Medium | SSD read rate; unified memory (no separate VRAM pool) | Layout gain over existing readahead/LRU | GGUF extent calc + sequential-vs-scattered read model from traces | 0.60 |
| 5 | 01 — ARM SME / Accelerate matmul | 0.40 | 0.08 | Prefill +5–25%; decode +0–8% | Medium–high | Decode is BW-bound; M4 SME support unverified | Whether SME/Accelerate beats tuned NEON at IQ2 shapes | Feature check + roofline bound with existing shapes | 0.65 |
| 6 | 08 — Metal 4 fusion / inline tensor ops | 0.35 | 0.08 | Prefill +5–20%; decode +0–10% | Medium–high | Existing native Metal IQ2 kernels; barriers serialize | Launch/barrier overhead vs fusion savings | Source/feature audit; count barriers + intermediate bytes | 0.55 |
| 7 | 03 — DFlash / cost-aware speculative verify | 0.30 | 0.10 | Decode +10–60% if acceptance × draft-cost clears break-even | High | Draft model memory vs target cache; download not authorized | Draft/tokenizer compatibility + real acceptance on Qwen3.6 | Replay `spec_draft.h` gate traces; analytical break-even (no model launch) | 0.50 |
| 8 | 14 — Phase-aware predictive planner | 0.25 | 0.05 | Integration +5–15% only after components proven | Medium–high | Must not probe expensive modes live | Policy regret vs static baseline | Offline simulation over frozen shapes/workloads | 0.55 |
| 9 | 07 — T-MAC / fused packed math | 0.25 | 0.05 | +5–20%, shape-dependent | High | Existing IQ2 codebook path already strong | Whether activation-LUT beats codebook lookup on M4 | Paper equivalence proof; existing test vectors (C18/C26) | 0.50 |
| 10 | 02 — CPU/GPU intra-op splitting | 0.25 | 0.04 | Prefill +5–18%; decode ~0 | High | Shared bandwidth, sync/contention | Whether any split hides synchronization | Operator inventory + solo/concurrent roofline | 0.55 |
| 11 | 12 — Architecture / structured sparsity | 0.15 | 0.05 | Model-dependent; not same-model speedup | High (new quality gate) | Quality-altering; license/kernel transplant | Whether any open path preserves Qwen outputs | Analytical bytes; license/source audit | 0.45 |
| 12 | 09 — Cost-aware pair selection (C32-03B) | 0.15 | 0.02 | +2–8% conditional on held proposal | Medium | One-attempt constraint; observer overhead | Conditional cost distributions | Accepted C32 evidence + C32-03A qualification | 0.60 |
| 13 | 13 — ANE / wider heterogeneous | 0.10 | 0.01 | +0–10% in narrow subgraphs | High | ANE cannot run arbitrary GGUF/IQ2; dispatch overhead | Which subgraphs (if any) qualify | Op/format support + transfer lower bound | 0.50 |
| 14 | 10 — Broader cooperative coverage | 0.08 | 0.01 | +3–10% if any real overlap exists | High | C32-02B NO-GO/INDETERMINATE priors | Whether true overlap is achievable | Conditional coverage bounds from traces | 0.55 |

### How to read P(≥5%) vs P(≥20%)
- P(≥5%) is "worth a cheap screen" territory. Nearly every direction clears 0.25 because prefill/decode have multiple independent levers; the discriminating information is the **cheapness of elimination** and the **conditional ceiling**.
- P(≥20%) is low everywhere because no single direction attacks more than one phase, and decode is bandwidth-bound with a hard ~9–17 ms/token floor.

## 3. Top five directions worth investigating

1. **Direction 11 — Eliminate work / reuse computational state.** Cheapest screen (privacy-safe trace identity analysis), no quality risk (exact reuse only), and agent workloads (repeated system prompts, code edits, quotes) are exactly where prefix reuse shines. Ceiling is high (TTFT can drop to near-zero on hits) and it composes with everything else. If the trace analysis shows little repetition, the direction dies cheaply.

2. **Direction 06 — KV cache / recurrent-state memory efficiency.** Largest memory-capacity lever: prefill KV traffic and DeltaNet recurrence state are quantifiable from allocations today; KIVI-style int8 KV or TurboQuant-style compression could double context and cut prefill bytes. Needs a quality contract (retrieval NLL, recurrence restore), but the *screen* is pure arithmetic. Also reclaimed capacity feeds expert residency — a double win the roadmap correctly warns not to double-count.

3. **Direction 04 — Cost-aware, deadline-aware expert prefetch.** Colibri already has `pilot_prefetch()` with EMA/confidence; the improvement is purely in the *decision rule* (expected avoided stall − marginal prefetch cost − eviction/reload cost). No new mechanism, no model launch, offline trace replay suffices. If stall share is small, this is eliminated at near-zero cost.

4. **Direction 05 — Expert storage layout, residency, I/O/compute pipelining.** Complements #3: coalesced gate/up/down layout, pinned hot sets, load/compute overlap. Unified memory makes AirLLM-style "VRAM→RAM streaming" less dramatic, but expert misses from SSD are the dominant warm-up cost. Byte-identical tensors only (integrity work deferred until evidence).

5. **Direction 01 — Native ARM SME/Accelerate matrix acceleration.** The idot.h AMX path is x86-only and non-portable; the existing NEON path is the M4 baseline. Prefill (dense attention/DeltaNet projections) is compute-bound enough for a tuned tile kernel to matter. Screen first: does M4 actually expose SME/SME2, and does the roofline show headroom over NEON at IQ2 shapes? Reject quickly if not.

## 4. Directions with apparently limited economic potential

- **Direction 09 (cost-aware cooperative pair selection) and Direction 10 (broader cooperation):** C32-02A-R5/C32-02B-R1 already show selected-pair NO-GO within scope and broader cooperation INDETERMINATE with NO-GO structural tendencies ("more work units ≠ more saved work"). Shared unified memory means CPU and GPU contend for the same 120 GB/s; cooperation must create real overlap, not just more submitted work. Reopen only if new trace evidence identifies conditional savings exceeding observer/synchronization overhead.
- **Direction 02 (CPU/GPU intra-op splitting):** FusionML's 1.15–1.38× are external MLX claims; on Colibri's shared-bandwidth, native C/Metal stack, partitioning an operator adds copy/assembly/sync costs with no new bandwidth. Low ceiling, high complexity.
- **Direction 13 (ANE / heterogeneous):** ANE cannot be assumed to run arbitrary GGUF/IQ2_XXS operators, shares the same memory system, and FusionML found layer-level ANE dispatch overhead unattractive. Lowest priority.

## 5. High-potential but highly uncertain directions

- **Direction 03 (DFlash / cost-aware speculative verification):** Could be the single largest decode gain (+10–60% tok/s), but it is contingent on a compatible draft checkpoint (download not authorized here), tokenizer/architecture match, and real acceptance × depth clearing break-even — and C25's MTP test was negative despite 92.4% draft acceptance ("high acceptance alone is not profitability"). Investigate via trace replay and break-even analysis first; no model launch.
- **Direction 12 (operation representation / structured sparsity / model replacement):** Fermion Neutrino-2 shows what a co-designed stack can do, but its 44/102 tok/s figures are a different model on M5 Air. Transplanting kernels or replacing Qwen changes the decision from "speed up this model" to "serve a different model" — a separate owner decision with license and quality gates. Worth an analytical screen only.
- **Direction 07 (T-MAC / alternative low-bit math):** Colibri's IQ2 is already a codebook lookup; T-MAC's activation-dependent LUT is unproven against it on M4 at actual shapes. Unquantifiable until a paper-equivalence check and synthetic oracle are done.

## 6. Missing research directions (fundamentally different approaches)

The roadmap covers kernel speedups, storage, speculation, and cooperation well. It has little on:

1. **Continuous batching / cross-request prefill batching.** Colibri appears single-stream oriented; agent sessions create natural concurrency. Batching prefill across requests amortizes compute and KV traffic and improves useful concurrency — a scheduling, not kernel, change.
2. **FlashAttention-style tiled attention for prefill.** Attention prefill re-reads KV per head per block; tiling reduces memory traffic. The roadmap's 06 covers KV *size*, not prefill *traffic* during attention computation.
3. **Early-exit / adaptive layer skipping ("less computation").** Skip DeltaNet or attention layers when confident (e.g., low-entropy router/token distributions). Fits the "perform less computation" paradigm; needs a quality gate.
4. **P/E-core asymmetric scheduling.** 4P + 6E cores: dispatch I/O, prefetch, and observer work to efficiency cores while performance cores run compute — relevant on a fanless machine where total package power is capped.
5. **Wider activation quantization.** `idot.h` quantizes activations to i8 for the dense trunk; expert FFN activations stay f32 (`expert_ffn.h`). i8 expert activation is opt-in and unblessed — an ablation could cut expert matmul bytes.
6. **Speculative prefill from a shared prefix cache** (related to 11 but distinct: drafted tokens drawn from a cached prefix have higher acceptance, combining 03 + 11).

## 7. Promising combinations

- **04 + 05:** Attack expert stalls from both sides — smarter admission (when to prefetch) and cheaper/overlapped reads (how to prefetch). The combined stall reduction can exceed either alone, and both are offline-screenable.
- **06 + 11:** Compact KV/state frees capacity for more resident experts *and* prefix reuse cuts prefill work — capacity and compute move together, the two multipliers that compose.
- **03 + 11:** Prefix-cache-derived drafts raise acceptance, fixing speculation's weakest link (draft quality) while speculation amortizes target passes.
- **01 + 08 + 14:** Direction 14 is the integration layer: once 01 (CPU tile kernels) and 08 (Metal fusion) are individually proven, a phase-aware planner selects prefill vs decode paths with baseline fallback. Never implement 14 before its components have evidence.

## 8. Three cheapest model-free investigations (highest understanding-per-hour)

1. **Roofline + byte accounting from existing traces/instrumentation.** Compute decode ms/token vs the DRAM floor (34 ms measured vs 17 ms int8-unpacked vs 9 ms int4 on disk) and prefill ops/byte vs the compute roof. Quantifies the headroom for every bandwidth/compute direction with zero new execution. Output: a per-phase bound table that makes half the rankings above falsifiable on paper.
2. **Offline replay of `pilot_prefetch` + LRU residency traces.** Hit rate, wasted bytes, canceled reads, stall attribution per expert. Confirms or eliminates Direction 04 and bounds Direction 05 — no new disk stress, no model loading.
3. **Privacy-safe prefix-identity analysis of historical agent sessions.** Fraction of prompt tokens covered by earlier prefixes, invalidation rate, reuse distance. Sets the ceiling for Direction 11 and simultaneously sizes the prefill-tiling opportunity (prompt KV traffic per token). No raw prompts or private payloads in evidence.

## 9. Boundary note

Per the assignment's strict boundaries: read-only repository access only; no files modified; no model inference, Metal dispatches, builds, benchmarks, or commits. Probability estimates are labeled subjective priors and should be replaced with evidence-derived numbers in CPRP-02/CPRP-04 before any implementation is authorized.