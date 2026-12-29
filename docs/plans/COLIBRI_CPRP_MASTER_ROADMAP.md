# Colibri Master Research Roadmap — Probabilistic Research Planning (CPRP)

**Version:** 1.0 | **Created:** 2026-12-28
**Status:** Proposed clean-slate research master; documentation only. Research execution awaits owner authorization.
**Repository:** `kreem22/colibri` | Authorized experimental branch: `exp/c31-01-cooperative-prefill`
**Inherited technical checkpoint:** `501bf3ba05219416e01cc0e2322a019b107dc7a4` (C32-03A-R2, independently accepted within its model-free qualification scope)
**Owner:** Shilajit | **Scope:** Colibri architectural research, primarily Apple Silicon M4 and Qwen3.6-35B-A3B UD-IQ2_XXS.

## 0. Navigation, continuity and backtracking

This master changes how we select future research, not what historical evidence established. Preserve the earlier documents, immutable evidence, source revisions, and failed experiments. Read the session handover first when resuming. The old phased plan and handover link back here. A later document must link back to this master rather than silently replace it.

Exploratory inputs and corrections: [CPRP-01 research archive](../research/CPRP/CPRP-01/README.md). Independent review is pending; this does not constitute formal CPRP-01 completion.

Computational foundation: [CPRP-01-F foundation](../research/CPRP/foundation/README.md) (baseline `68e944f86`, JIRA DEV-30) — model inventory, computational/memory-state atlases, evidence registry, 14×14 coverage matrix, observation capability inventory. Model-free; Review-Status PENDING; supports CPRP-01-Q, does not replace it. **R1 integrity closure** (baseline `13efd7219`): five review findings closed — ARM dispatch accuracy (x86-only paths corrected), explicit per-block quantization records (41 blocks), mutually exclusive byte accounting (31,053,824 B double-count removed), C32-01B live evidence reconciled (cache=8/layer, 0 hits / 824 misses / 824 loads), SHA-256 provenance (fresh hash + historical cross-validation); reproducible verification `tools/verify_foundation_r1.py` 72/72.

| Predecessor / authority | Purpose |
|---|---|
| [Canonical session handover](../sessions/COLIBRI_SESSION_HANDOVER.md) | Resume state, engineering protocol, acceptance and historical decisions |
| [Original TTFT, prefill and throughput phased plan](../experiments/DEV_PHASED_PLAN_TTFT_AND_THROUGHPUT.md) | C-series history, objectives, prior measurements and negative findings |
| [Frozen predecessor handover at 501bf3ba](https://github.com/kreem22/colibri/blob/501bf3ba05219416e01cc0e2322a019b107dc7a4/docs/sessions/COLIBRI_SESSION_HANDOVER.md) | Immutable handoff before CPRP |
| [Frozen predecessor phased plan at 501bf3ba](https://github.com/kreem22/colibri/blob/501bf3ba05219416e01cc0e2322a019b107dc7a4/docs/experiments/DEV_PHASED_PLAN_TTFT_AND_THROUGHPUT.md) | Backtrack to pre-CPRP roadmap |
| [C32-02A-R5 accepted economic evidence](../experiments/evidence/C32-02A-R5/REPORT.md) | Native evidence integrity and offline economics |
| [C32-02B-R1 research disposition](../experiments/evidence/C32-02B-R1/REPORT.md) | Separate observed selected-pair NO-GO, inconclusive screen, broader cooperation INDETERMINATE |
| [C32-03A-R2 model-free qualification](../experiments/evidence/C32-03A-R2/REPORT.md) | Native observation infrastructure and integrity/capacity qualification |
| [C32-03A observation contract](../experiments/C32_03A_OBSERVATION_CONTRACT.md) | Meaning and limitations of canonical per-group timing |
| [C32-03B proposed campaign](../experiments/C32_03A_CAMPAIGN.md) | Preserved proposed experiment, not executed or authorized |

Fork `main` remains `0a5504a1dc64f86fcd0fe7db298b0448c730e7e6` and is unprotected; protected upstream `origin/main` is `250de8cee0a18a2fb5c4fb6ce5cf5a0d8532b5ca`. References to original checkout, upstream origin and past worktree locations are historical; verify actual state in every assigned session. No resets, cleans, stashes, destructive synchronizations or engine changes are authorized by this document.

### Prior findings we must not forget

- The observed selected-pair policy is economically NO-GO within its tested scope and 1% direct-savings hurdle. C32-02B-R1 does **not** invalidate all broader cooperation. Uniform-coverage sensitivities are hypothetical in either direction.
- C32-03A-R2 is independently accepted within its model-free qualification scope only; real-model prefill, Metal path, multithreaded timing, observer overhead and cooperative profitability remain unqualified. C32-03B remains on hold pending CPRP portfolio evaluation; its proposed one persistent observer-on launch plus one separately authorized observer-off launch remains unexecuted and unauthorized.
- The predecessor C25 MTP test was negative despite reported 92.4% draft acceptance (pinned plan records 11.28 tok/s OFF versus 9.70 ON). High acceptance alone is not profitability. C26 found no new IQ2 fused/decode-once kernel advantage in its tested shapes. C27/C28 long-context attention SGEMV/NEON gates were negative. Preserve all scoped conclusions; a distinct algorithm or regime may merit a new test, never a blind rerun.
- Historical C32-02B standalone source-anchor tests fail on newer engine line numbers; immutable-origin replay and separately mapped current-source anchors are distinct qualifications. Do not rewrite historical manifests to make evolving documentation match.

## 1. The new research philosophy: choose the problem before optimizing a solution

A faster road is not useful if taking a train or flight is more effective. Likewise, more sophisticated cooperative scheduling may not be the best way to improve inference. CPRP operates above individual implementation assignments.

1. Enumerate distinct improvement paradigms as well as variants inside each paradigm. Maintain an open candidate register and a baseline/no-change option.
2. Model the workload, resources, bottleneck and maximum attainable improvement before engineering.
3. Use measured evidence, mathematical limits, uncertain ranges, and explicitly labelled assumptions. Do not generate arbitrary probabilities to fill a table.
4. Rank the *value of investigating* a direction, not simply the apparent performance of its best case.
5. Select the cheapest discriminating evidence acquisition. Check whether a result could change the decision.
6. Recalculate the entire portfolio after each qualification checkpoint. A parked route may become worthwhile later; a route with insufficient scoped ceiling should stop.
7. Authorize implementation only if justified by a bounded economic opportunity, correctness contract, available resources, and next evidence gate.

Separate three layers: **research meta-planner** (what merits investigation), **execution planner** (how a supported operation is scheduled), **executor/observer** (performs and observes). Research planning is primarily offline. Runtime plan selection must be materially cheaper than its expected benefit; do not put a heavy simulation inside every token's critical path.

### Objectives and comparable workloads

- Minimize cold and warm TTFT/prefill time, improve single-stream decode throughput, and preserve or improve agent-session latency and useful concurrency.
- Maintain numerical/semantic correctness, realistic memory headroom, deterministic qualification, reliability, thermal sustainability, and platform compatibility.
- Compare each route on the same declared target model, quantization, context, output workload, execution policy and host conditions. Report throughput separately from latency and request-level gains separately from kernel speedups.
- The legacy 1% direct whole-prefill hurdle is a scoped C32 screening criterion, not a universal decision threshold. For CPRP, declare metric-specific materiality and resource/quality constraints before scoring. Accuracy-changing methods require separate owner-approved quality contracts.

## 2. Reference machine and existing implementation

| Item | Baseline knowledge / authority |
|---|---|
| Apple M4 MacBook Air | 4 performance + 6 efficiency CPU cores, 10 GPU cores on owner's machine, 16 GiB unified memory, 512 GB SSD; Apple advertises 120 GB/s peak shared memory bandwidth. [Apple tech specs](https://support.apple.com/en-sg/122209) |
| CPU matrix capabilities | NEON, feature-dependent Arm SME/SME2, Accelerate; probe actual instruction support and supported kernels before use. Apple AMX and Intel AMX are different ISAs. |
| GPU | Metal; Metal 4 tensor facilities are API/feature dependent. Dedicated M5 GPU Neural Accelerators must not be credited to M4. |
| Neural Engine | Core ML-accessible in appropriate graphs; not assumed to be a general programmable low-bit kernel target. |
| Model | Qwen3.6-35B-A3B UD-IQ2_XXS: documented 40 layers, 30 DeltaNet / 10 full attention, 256 routed experts, top-8, MoE intermediate 512. Reconcile against actual model metadata before calculations. |
| Existing code | `c/qwen36.c`, `c/ggml_quants.h`, `c/idot.h`, `c/expert_ffn.h`, `c/backend_metal.mm`, `c/kv16.h`, `c/qwen36_mtp.h`, `c/tools/serve_observer.py`, `c/campaigns/c32_03a/`, and handover-linked CCTV components. |

The preliminary source review found fused ARM IQ2 grid dots, multi-row decode-once paths, native Metal IQ2 GEMV/GEMM, Accelerate SGEMM, memory-mapped expert access and an LRU-based cache, asynchronous `pilot_prefetch()` using future-layer scores/EMA/confidence, prompt lookup and MTP speculative verification. `idot.h`'s existing K1c AMX path uses Intel AMX tiles guarded by x86 feature macros. It is not an Apple implementation. The algorithmic intent can have a native macOS equivalent, via public supported APIs or a separately written ARM SME kernel; Intel binaries/instructions are not portable to Apple Silicon.

This is targeted source inspection, not proof that every candidate below is absent elsewhere. CPRP-01 must verify coverage across the actual tree and prior experiments, including upstream functionality. No new performance figures have been measured for CPRP.

## 3. Numbered research directions (initial candidate register)

Direction numbers are stable identifiers, **not a predetermined implementation order**. Initial labels indicate research interest, not measured probability or approval to build. Every entry must acquire source anchors, baseline evidence, cost and quality envelopes, and a cheapest falsifying test in CPRP-01–05.

### Direction 01 — Native Apple matrix acceleration (ARM SME / SME2, Accelerate)

**Interest:** High. **Primary phase:** Compute-heavy prefill; decode only if shapes justify it.

Write a macOS/ARM-specific matrix-tile implementation of the algorithmic role played by Intel AMX in `idot.h`, rather than porting Intel instructions. Compare the existing NEON IQ2 path, Accelerate-supported paths, and feature-gated SME/KleidiAI-inspired matmul. M4 feature detection, supported compiler/SDK and thread behavior are required; never infer support from a family name or benchmark banner. Start with actual input/weight shapes and quant formats. IQ2_XXS is a codebook representation, not plain INT2 or Q4_0; account for unpacking, packing, workspace, scale application, fallback, and weight residency. Prefer keeping the existing checkpoint and mathematical contract.

**Cheapest screen:** inspect ISA/build support and exact dispatch paths; analytically bound matrix and repacking cost using C26 and current shape distributions. Later authorized synthetic kernel comparison on the Mac: cold vs reused packing, S=1 and realistic multi-row sizes, equal precision, reference correctness, P/E-core and contention effects. Reject if net full-path ceiling is insufficient.

Sources: [Arm macOS KleidiAI/SME build guide](https://learn.arm.com/learning-paths/laptops-and-desktops/macos-hermes-gemma4-llamacpp/2_build_llamacpp/), [llama.cpp build documentation](https://github.com/ggml-org/llama.cpp/blob/master/docs/build.md), [Arm SME2](https://www.arm.com/technologies/sme2/).

### Direction 02 — Heterogeneous CPU/GPU intra-operation splitting

**Interest:** High. **Primary phase:** Prefill.

Distinct from C31's adjacent-expert cooperation: explore partitioning a sufficiently large operator by independent output/token rows across CPU and GPU. Use explicit dependency/materialization and completion boundaries, correct ownership, contention-aware ratios, and canonical accumulation. FusionML reports 1.15–1.38x decoder-block prefill and 1.18–1.25x TTFT in its tested MLX/Qwen2.5-7B setting, neutral decode. These are external claims, not M4 Colibri speed estimates. MLX lazy-graph serialization may not apply directly to native C/Metal; the shared bandwidth and synchronization lesson still matters.

**Cheapest screen:** inventory eligible expensive operators beyond MoE pairs, including dense and DeltaNet input/output projections; model solo and concurrent rates, memory contention and dependency critical path. Use existing observations first. Later compare matched-materialized input, CPU-only, GPU-only, concurrent split with real completion, including output assembly and scratch. A split that hides overhead by timing submission instead of completion fails.

Source: [FusionML: Prefill, Not Decode](https://arxiv.org/abs/2607.22785).

### Direction 03 — DFlash / DFlash 2 and cost-aware speculative verification

**Interest:** High. **Primary phase:** Decode, long agent responses.

Block diffusion drafts multiple tokens together; target verification can amortize target passes. Public Qwen3.6-35B-A3B draft checkpoints are listed. Compare with existing prompt lookup and MTP rather than rediscovering speculation. C25 is a negative prior for existing MTP, not proof that all draft methods fail. Check checkpoint/tokenizer/architecture, draft features, target quantization and verification/rollback compatibility; no assumption of greedy equality or distribution preservation without appropriate tests. Drafter memory competes with target cache. Cost model: expected committed tokens divided by total draft + verify + synchronization + rollback time. Optimize throughput, not just acceptance.

**Cheapest screen:** inspect compatibility and existing verifier transactions; replay any historical acceptance/verification traces; size draft memory and analytical break-even. No draft download or model launch is authorized here. A later matched experiment must compare plain, best existing speculation and new draft without hiding startup or failed attempts.

Sources: [DFlash paper](https://arxiv.org/abs/2602.06036), [DFlash source/checkpoints](https://github.com/z-lab/dflash), [Cost-aware Diffusion Draft Trees](https://arxiv.org/abs/2606.01813), [DFlare](https://arxiv.org/abs/2606.02091), [FlashMap](https://arxiv.org/abs/2610.24365).

### Direction 04 — Probability-, deadline- and cost-aware expert prefetch

**Interest:** High. **Primary phase:** Both; especially storage/cache stalls.

Colibri already provides `pilot_prefetch()`, confidence-based selection, EMA smoothing, asynchronous loading and residency checks; do not resurrect a generic prefetch project. Improve the decision: expected avoided stall = probability of use before deadline x avoidable stall cost minus actual marginal prefetch cost and expected eviction/reload cost, under cache and I/O budget. A high-probability resident or cheap expert may not be worth prefetching; a lower-probability expensive miss may. Never change native router selection to fabricate hits. Distinguish prefetch precision, recall, timeliness, SSD bytes, canceled/wasted reads, later evictions and true critical-path benefit.

**Cheapest screen:** offline replay of genuine activation/cache traces, LRU/known current policy, frequency/recency, probability-cost-deadline policy, and clairvoyant Belady-style reference for the same capacity/variable size model. Belady is an offline ideal under specific assumptions, not deployable future knowledge or a universal weighted-cost optimum. Separate training and held-out sequences; report missing trace fields. If adequacy is unknown, design only the minimum observation needed.

Sources: [Magnitude](https://github.com/magnitudedev/magnitude), [MoE-Infinity](https://arxiv.org/abs/2401.14361), [Apple LLM in a Flash](https://machinelearning.apple.com/research/efficient-large-language).

### Direction 05 — Expert storage layout, residency and I/O/compute pipelining

**Interest:** High if measured storage stalls dominate. **Primary phase:** Both, memory-constrained regimes.

AirLLM streams transformer layers and overlaps loading/compute. Magnitude describes expert-level storage tiers and predictive loading, plus per-hardware kernel specialization. Colibri already streams experts, has mapped and copied storage paths and asynchronous hints; investigate finer deadline-based batching, coalesced expert gate/up/down layout, read granularity, pinned hot sets, packed storage, bounded memory residency, and load/compute overlap. Apple's LLM in a Flash models contiguous reads/reuse; PowerInfer-2 uses neuron-cluster-level scheduling and I/O pipelining. Their sparsity and hardware assumptions are not interchangeable with Qwen on M4. Unified memory is not discrete VRAM plus a second independent RAM pool.

**Cheapest screen:** calculate GGUF physical extents, bytes and reuse from native traces; model contiguous vs scattered reads, cold vs warm page cache, I/O queue depth, prefetch interference and memory headroom. Treat optional expert sidecar/reorder as format and integrity work only after evidence, with byte-identical tensors. No new disk stress or model loading during offline stages.

Sources: [AirLLM](https://github.com/lyogavin/airllm), [Magnitude FAQ](https://github.com/magnitudedev/magnitude/blob/main/docs/faq.mdx), [Apple LLM in a Flash](https://arxiv.org/abs/2312.11514), [PowerInfer-2](https://arxiv.org/abs/2406.06282), [example experimental expert sidecar layout](https://github.com/alexschiltmans/llama.cpp-per-layer-experts/blob/per-layer-experts/docs/moe-ssd-streaming.md). The last is community evidence on a different host/model; verify independently.

### Direction 06 — KV cache / recurrent-state memory efficiency

**Interest:** High for long-context agents. **Primary phase:** Long-context decode, prefill/memory capacity.

Audit full-attention KV and DeltaNet recurrent state separately. Explore KIVI-style asymmetric quantization, TurboQuant, Fermion-KV research, layouts that reuse shared GQA K/V reads, and compressed/fused attention with no large FP16 expansion. Historical FP16 footprint of roughly 1.26 GiB at ~66K context would ideally scale to 0.315 GiB at four bits/value only if that whole payload were quantizable; metadata, mixed state, implementation overhead and actual context limit alter that estimate. Reclaimed memory may increase expert residency; avoid double-counting this interaction. Quality-altering quantization needs long-context retrieval, logits/token/task quality and recurrence/restore checks. The C27/C28 negative gates rule out only their tested widening/SGEMV/NEON alternatives.

**Cheapest screen:** derive byte accounting from actual cache/state allocation and attention phase evidence; quantify capacity and bandwidth envelopes including extra decoding work. Distinguish exact layout changes from approximate compression. No automatic adoption of a new codec.

Sources: [KIVI](https://arxiv.org/abs/2402.02750), [Google TurboQuant](https://research.google/blog/turboquant-redefining-ai-efficiency-with-extreme-compression/), [Fermion Research Neutrino-2 / Fermion-KV](https://www.fermionresearch.com/research/neutrino-2/).

### Direction 07 — Alternative low-bit mathematics, T-MAC and fused packed kernels

**Interest:** Investigate. **Primary phase:** Both, shape-dependent.

Microsoft T-MAC uses activation-dependent lookup tables for low-bit mixed-precision dot products rather than conventional weight expansion. Colibri already has IQ2 codebook tables, fused ARM integer dots and multi-row decode-once; do not mistake existing codebook lookup for T-MAC's full activation-partial-sum method. Compare direct packed execution, tile reuse, precomputed partials and microkernel dispatch. Fermion's packed SIMD/GPU register kernels illustrate the principle of avoiding global expansion; its model and proprietary kernels are not assumed reusable. Preserve IQ2 arithmetic, scale and rounding requirements unless a quality-altering route is explicitly authorized.

**Cheapest screen:** prove format/operation equivalence on paper; estimate LUT construction, lookup density, cache pressure and amortization over actual S and shape. Review C18/C26 negative results and exploit existing test vectors. Later matched synthetic oracle before any engine integration.

Sources: [T-MAC paper](https://arxiv.org/abs/2407.00088), [Microsoft T-MAC repository](https://github.com/microsoft/T-MAC), [Fermion research](https://www.fermionresearch.com/research/neutrino-2/).

### Direction 08 — Metal 4 tensor operations, kernel fusion and hardware-specific compilation

**Interest:** Investigate. **Primary phase:** GPU prefill and bandwidth-limited decode where justified.

Review Metal 4 inline tensor operations, cooperative tensors, fused quantized gate/up/activation/down stages, command-buffer grouping, persistent resource reuse and hardware-tuned tiling. Colibri already has native Metal IQ2 GEMV/GEMM and typed observation; do not repeat those without a new bottleneck or feature. Magnitude describes hardware-tailored compilation; evaluate open implementation and license prerequisites. Apple M5 GPU neural accelerators are not on M4; use M4-compatible capability and fallback contracts. Do not assume Metal 4 alone accelerates sub-2-bit memory access, or that a GPU dispatch is free.

**Cheapest screen:** source and feature audit; count launches, dependency barriers, intermediate bytes, peak workspace and format conversions. Use existing CCTV evidence. Apple counter profiling may serialize passes; use such data to diagnose, not claim overlapping wall-time gains. Fresh dispatches/profiles need later authorization.

Sources: [Apple Metal ML passes](https://developer.apple.com/documentation/metal/machine-learning-passes), [Inline ML operations with Metal 4](https://developer.apple.com/documentation/metal/running-inline-ml-operations-in-a-shader-with-metal-4), [Apple GPU performance counters](https://developer.apple.com/documentation/xcode/analyzing-apple-gpu-performance-using-counter-statistics), [Apple M5 GPU neural accelerators](https://machinelearning.apple.com/research/exploring-llms-mlx-m5), [Magnitude engine architecture](https://github.com/magnitudedev/magnitude/blob/main/inference/README.md).

### Direction 09 — Cost-aware cooperative pair selection (C32-03B predecessor)

**Interest:** Investigate; existing qualified observation infrastructure.

Choose the most economically valuable eligible expert pair under existing one-attempt constraints instead of first compatible pair. Canonical selected/unselected cost distributions can bound conditional opportunity, not determine admission or cooperative profitability. Keep C32-03B proposal intact and held. Do not interpret structural group count as elapsed coverage. No automatic two-launch campaign.

**Cheapest screen:** use accepted C32 evidence and C32-03A qualification; if currently available traces cannot identify costs, record the unresolved sensitivity and cost of the proposed experiment against other candidates. If selected by CPRP-Q, preserve matched arms, external request inventory, observer interference limitations and launch caps.

### Direction 10 — Broader cooperative coverage

**Interest:** Parked / INDETERMINATE. **Primary phase:** Prefill.

Multiple pairs, general worker scheduling or expert-group cooperation beyond one attempt per grouped call. Preserve C32-02B-R1's exact decision scopes. More work units do not imply more saved work. Need heterogeneous costs, admission feasibility, true overlap, scheduling/memory overhead and numerical order. Under present evidence, no new implementation is justified.

**Cheapest screen:** conditional coverage bounds and trace-based cost comparisons; only reopen when new evidence could change the decision.

### Direction 11 — Eliminate work and reuse computational state

**Interest:** Investigate across real agent workloads.

Treat exact computation avoidance as its own paradigm: prefix reuse, verified cached states, shared prompts across sessions, stable context reuse, avoiding redundant representation conversions, recomputation or copies. Distinguish exact reuse from approximations that change outputs. Include prefill batching/chunking when correct for hybrid recurrent dependencies; avoid sacrificing interactive latency solely for throughput. Look at existing prompt cache, C13/C14/C18 and serving state history before proposing anything.

**Cheapest screen:** privacy-safe, source-bound historical agent workload and cache identity analysis, theoretical repeated-work ceiling, accounting for invalidation, cache pressure and state restoration. No raw prompts or private tool payloads in published evidence.

### Direction 12 — Operation representation, model architecture and structured sparsity

**Interest:** Exploratory; separate quality gate.

Fermion Research's Neutrino-2 is a useful demonstration of a compact low-bit model + custom packed kernels + compressed cache + small draft head as a co-designed stack. Its vendor-reported M5 Air benchmark (44.4 tok/s without draft head, 102.1 tok/s with it, 17.3 tok/s CPU-only) is for a different looped model and host, not an achievable Colibri/Qwen projection. Distinguish open-source agent software, available binaries, model-license terms and proprietary kernels; do not assume freedom to transplant them. Compare existing checkpoint-preserving optimizations first. Structured 2:4 sparsity or trained ultra-low-bit representations can reduce bytes but can alter quality and require different kernels; do not prune or requantize Qwen without approved evaluation.

**Cheapest screen:** analytical bytes/active-parameter and format comparison, public benchmark conditions and license/source availability. Use matched quality constraints; model replacement is a different decision from speeding up the same model.

Sources: [Neutrino-2 research](https://www.fermionresearch.com/research/neutrino-2/), [model card](https://huggingface.co/FermionResearch/Neutrino-2), [metalSPARSE](https://arxiv.org/abs/2611.14545).

### Direction 13 — ANE and wider heterogeneous resources

**Interest:** Exploratory, lower initial priority.

Assess whether coherent large subgraphs (or a small independent draft) can use Core ML/ANE while CPU/GPU execute other work. Do not assume ANE runs arbitrary GGUF/IQ2_XXS operators, shares an independent bandwidth budget, or accepts fine-grained per-expert placement. FusionML reports that measured layer-level ANE dispatch overhead made that approach unattractive in its experiments. Existing Colibri backends and external elastic-resource work remain separate, but the portfolio can consider remote devices where data movement and latency permit. No distributed execution, service deployment or remote model launch authorized.

**Cheapest screen:** operation/format support, dispatch granularity, semantic and memory constraints, transfer/communication lower bound, fallback feasibility. Only if a useful workload remains, propose isolated qualification.

### Direction 14 — Phase-aware, predictive execution planner

**Interest:** Architectural synthesis, not a premature implementation.

Learn hardware/shape/regime-specific choices from accepted evidence (canonical baseline, CPU kernels, GPU kernels, overlap/split, bounded cache policy, drafting). Separate prefill from ordinary decode and speculative verify. Store small reusable policy tables calibrated offline; use cheap runtime selection, explicit uncertainty, baseline fallback and hysteresis. Do not probe multiple expensive modes during live memory pressure simply to choose among them. Integrate only proven components, no speculative monolithic scheduler.

**Cheapest screen:** simulate selected policies over frozen workload shapes, cache/thermal/memory states; report regret, decision cost, fallback and uncertainty. Cross-check interacting optimizations in a common model, not by adding isolated speedups.

## 4. Mathematical authority: probability is an output, not a label

### 4.1 First screen: physical opportunity and hard bounds

Extend the [Roofline model](https://escholarship.org/uc/item/5tz795vq) with storage, cache and dependencies. With consistent units, each resource contributes a lower bound on elapsed time: FLOPs/effective compute, DRAM bytes/effective bandwidth, SSD bytes/effective read rate. For concurrent resources use max of appropriate lower bounds; enforce dependencies, shared DRAM budget, dispatch/completion and serial critical paths; do not simply sum overlapping spans or treat advertised peak as measured bandwidth. An optimization limited to fraction f of the original critical wall time cannot remove more than f without a separately justified systemic effect. For local fractional time reduction r and incremental overhead o normalized to baseline, scoped net = f*r - o. A speedup multiple s implies r=1-1/s, not s-1. Avoid double-counting overhead already in measured r.

For decode, tokens/s from measured DRAM bytes/token gives a bandwidth-only ceiling, not a prediction. For speculative decoding, compute expected committed tokens per elapsed draft+verify transaction. For storage, distinguish cache hits, physical reads, useful bytes and observed stalls. For whole-workload predictions use actual critical-path intervals and dependencies. Any bound whose premises are unverified is conditional.

### 4.2 Uncertainty and probability

- **Observed:** source-bound measurements, workload populations, repeatability and limitations. Keep measured values separate from fitted distributions.
- **Derived:** calculations with explicit units and auditable input provenance.
- **Bounded:** only conclusions that follow from stated upper/lower bounds.
- **Assumption-dependent:** elicited ranges, priors and sensitivity scenarios. Do not claim calibrated empirical confidence.
- **Indeterminate:** unidentifiable parameters or absent evidence. Never fill missing fields with zero, equal probabilities or subjective percentages disguised as data.

Define event S = meeting the predeclared improvement hurdle AND satisfying correctness, memory, thermal/resource and reliability constraints. Estimate P(S | evidence, assumptions) only with defensible distributions or bounds. A scoped hard upper bound below hurdle implies mathematical rejection in that scope. Where distributions are justified, sample correlated variables (shared-memory contention, cache misses, workload length, draft acceptance, host state), report quantiles, sensitivity, sample count, RNG seed and held-out validation. Monte Carlo sample count does not create real-world evidence. Use interval analysis when probabilities are not identifiable. Repeated prompts/related calls are not independent samples; account for clustering. Preserve both favorable and unfavorable counterexamples. Probabilities update with new measurements under an explicit likelihood/model and uncertainty; no arbitrary precision.

### 4.3 Prioritize investigations rather than implementations

Estimate expected value of a research action based on outcomes, probability/uncertainty, upside/downside, engineering time, host time, inference/dispatch count, risk, dependencies, transferability and *whether the result can change the selected route*. A simple P(success) x gain / cost heuristic may be shown only as a declared assumption-dependent screen; use expected utility or expected value of sample information (EVSI) when inputs support it. Consider cheap falsification, no-change option, and dominance of routes by other candidates. Where weights are not owner-approved use sensitivity/Pareto comparison rather than inventing scores. Distinguish an investigation priority from deployment priority. Keep explicit reasons for parked/closed routes and what new evidence would reopen them.

## 5. Phased research execution — next moves, not authorization

| Assignment | Scope / independently checkable exit | Status |
|---|---|---|
| CPRP-01 | Broad shallow source + historical evidence inventory across Directions 01–14; actual revision-specific symbols/locations; existing/partial/new/unknown classification; missed external ideas; preserve historical outcomes; machine-readable registry, references, unknowns and cheapest discriminating screens. | FOUNDATION DELIVERED (CPRP-01-F, baseline `68e944f86`, [foundation](../research/CPRP/foundation/README.md), JIRA DEV-30); Review-Status PENDING — CPRP-01-Q independent review not started |
| CPRP-01-Q | Independent review of completeness, source anchors, baseline correctness, novelty claims and scope. | PENDING |
| CPRP-02 | Hardware/workload computational cost model: M4 constraints, existing trace/input inventory, resource and critical-path model, measured vs assumed constants, reproducible dimension/unit checks, theoretical bounds. No fresh live calibration. | NOT STARTED |
| CPRP-02-Q | Independent oracle reproduction, dimension/bound/overlap negative controls and measurement-authority audit. | PENDING |
| CPRP-03 | Offline replay of eligible historical traces: cache/prefetch/scheduling and other candidates supported by evidence; exact baseline replay and held-out validation; explicitly refuse unavailable quantities. | NOT STARTED |
| CPRP-03-Q | Independent replay, mutation controls, causality and external validity review. | PENDING |
| CPRP-04 | Candidate economic envelopes, conditional probability/range model, model-free reproducible simulation and sensitivity; no invented empirical probabilities. | NOT STARTED |
| CPRP-04-Q | Independent calculation, alternative assumptions and ranking stability review; challenge false confidence. | PENDING |
| CPRP-05 | Compare full portfolio using feasibility, expected decision value and investigation cost; propose minimal ordered experiment budget, explicit stop/reopen conditions and artifact identities. | NOT STARTED |
| CPRP-Q | Independent cross-phase decision: accept model-free planning, choose next justified route (possibly C32-03B or an entirely different paradigm), or stop if evidence is inadequate. Owner decides whether to authorize a specific experiment. | PENDING |

At each assignment: consult this master and canonical handover, verify authorized branch/HEAD and clean isolated worktree, preserve the original checkout and protected refs, log actual engineer/agent/provider/model/reasoning/session provenance and Review-Status: PENDING, scope work, archive negative as well as positive evidence, independently review before proceeding. Subagents must receive the actual isolated worktree path + verified revision, same restrictions, and explicit scope. No automatic inference launches, Metal dispatches, runtime changes, service restarts, model downloads or engine implementation; any Mac synthetic measurement or hardware probe that executes kernels requires a separately reviewed authorization and budget. Read-only repository inspection, offline arithmetic/tests and model-free constructed fixtures are the intended planning activities.

**Status update discipline:** For each phase record baseline, evidence and immutable revision links, acceptance scope, decision and next allowed action. Do not update past reports/manifests; append navigation or status to evolving documents only. Publish approved documentation/research code only on the authorized experimental branch per established protocol. No self-acceptance. Hold after publication/qualification for independent reviews and owner authorization of new phases.

## 6. First resume card

- Current technical checkpoint: `501bf3ba05219416e01cc0e2322a019b107dc7a4`.
- New master introduced as a documentation-only successor; old roadmap remains navigable.
- C32-03A-R2: independently accepted within its model-free qualification scope only.
- C32-03B: on hold pending CPRP portfolio evaluation; proposed only, not canceled, no inference authorization.
- Next eligible assignment after explicit owner instruction: **CPRP-01**, broad model-free source and evidence research.
- No model launches, Metal dispatches, engine edits or qualification experiments performed to create this document.
- No calculated probability rankings or new benchmark claims in this master. The initial research-interest ordering reflects preliminary external research and targeted source review, not completed CPRP-01.
