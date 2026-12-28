# CPRP-01-S3 — Uncertainty exploration and falsification

**Baseline:** `7006f5100cdf3eac21177b71a63e2bd632e26145`. **Scope:** read-only source inspection and external research; no new measurements, inference, implementation, or publication.

Evidence labels: **B** = baseline source observation; **H** = historical result recorded in existing source or handover, not independently reproduced; **E** = external research, not a result on this target; **?** = hypothesis or unknown. Effort estimates below are researcher time, not measured runtimes. “Model-free” means no model execution; examining an already available model file or historical trace is conditional on its presence and is distinguished from source-only work. No file or trace was downloaded or generated for this report.

The target path is **not** the scalar x86-oriented `expert_ffn.h` fallback. At the baseline, `moe_gq_decode` and `moe_gq_run` in [`c/qwen36.c`](https://github.com/JustVugg/colibri/blob/7006f5100cdf3eac21177b71a63e2bd632e26145/c/qwen36.c) reach native ARM fused kernels in [`c/ggml_quants.h`](https://github.com/JustVugg/colibri/blob/7006f5100cdf3eac21177b71a63e2bd632e26145/c/ggml_quants.h). The quoted 9 ms is an estimate based on packed byte volume and assumed bandwidth, **not an SSD latency measurement**. Source comments about C18/C22/C24 and the C25 handover are historical evidence rather than new measurements.

## 1. Consolidated uncertainty register

**Bounds used below:** if fraction `f` of end-to-end time is eliminated, speedup is at most `1/(1-f)` with all else unchanged. If a method avoids a fraction `b` of bytes on a truly bandwidth-limited path, its byte-only speedup is at most `1/(1-b)`, before overhead and contention. Neither bound establishes that its premise holds. In this register “exact” means preserving the specified numerical and state semantics; a real-number identity is not automatically bit-identical in floating point.

### U1 — Packed IQ2: activation-dependent lookup versus the existing dot

**Question and importance.** Can a T-MAC-style activation-dependent table evaluate the *actual* IQ2_XXS grid/sign encoding more cheaply than Colibri's fused ARM dot, including table setup and lookup costs? This determines whether alternative low-bit mathematics is a real candidate rather than a reimplementation of existing work.

**Competing hypotheses and evidence.** **B:** `gq_arm_sb_iq2_xxs`, `gq_arm_dot2`, `GQ_DOT_GRID_ARM`, and `gq_dot_arm_iq2_xxs` decode grid/sign information in registers and dot quantized activations; `gq_row_all` dispatches the native path when applicable. **E:** T-MAC [1] demonstrates activation-derived LUT/bitwise low-bit matrix multiplication for its own formats and workloads. **?:** IQ2 grid reuse across many output rows may amortize tables; alternatively sign patterns, scales, lookup bandwidth, setup, and register pressure can dominate. A generic W2A16 speedup is not evidence that the IQ2_XXS representation maps efficiently to that method.

**Bound.** At most the affected kernel's measured end-to-end fraction can be removed; lookup and scale work cannot be assumed zero. Algebraically exact sums can still change floating-point rounding/order.

**Cheapest discriminator / inputs / effort.** Source-only: derive an operation and working-set ledger for one 256-weight block, including grid IDs, signs, per-block scaling, table construction and all output rows sharing one activation; compare the baseline code and [1] without implementing either. Inputs: baseline sources and T-MAC description; roughly 2–4 hours. **Decision:** rule out table families whose mandatory table bytes or operations exceed plausible savings; otherwise retain a narrowly defined kernel candidate. **Remaining:** instruction throughput, cache behavior, setup amortization and bitwise agreement require experiments.

### U2 — Packed IQ2: codebook reuse and data layout

**Question and importance.** Do consecutive rows or co-routed experts reuse enough grid entries, and can packed rows be traversed in a layout that exploits reuse without expensive conversion? This distinguishes shared decode from the already-present per-row fusion.

**Competing hypotheses and evidence.** **B:** IQ2_XXS uses 66 packed bytes per 256 weights; `gq_row_all` also contains the C18 decode-once option for eligible multi-row activations, and `qwen36.c` chooses row/interleave paths. **?:** repeated grid IDs or a representation-preserving tile could reuse work; alternatively indices are too diverse, reordering destroys locality, or bookkeeping exceeds the saved decode. C18 is prior art, not proof that all alternative reuse is exhausted.

**Bound.** Even perfect grid reuse cannot remove mandatory sign/scale handling, activation arithmetic, or the packed weight information that remains necessary; no numerical ceiling is defensible without actual tensor types and shapes.

**Cheapest discriminator / inputs / effort.** First trace, on paper, which path and layout is selected for each shape and which rows actually share an activation. If the exact target GGUF is already local and reading it is permitted, inspect metadata and existing format definitions for tensor shapes/types; a pre-existing histogram would also discriminate reuse. Inputs: baseline sources; optional existing metadata/histogram; 1–3 hours excluding any new analysis tooling. **Decision:** prioritize or reject layout-specific codebook reuse. **Remaining:** actual grid frequency, cache behavior and performance if no relevant existing observations exist. A new scanner is implementation and is outside this assignment.

### U3 — SME/SME2: legal numeric representation and conversion

**Question and importance.** Which M4 SME/SME2 operations are exposed by the deployed compiler/OS, and can the actual IQ2 grid/sign/scaling pipeline feed them without making conversion dominate? This tests whether matrix acceleration is technically applicable, not just theoretically fast.

**Competing hypotheses and evidence.** **E:** Arm ACLE describes SME programming and streaming/ZA state [2]; independent Apple-silicon work reports M4 SME behavior [3]. **B:** the existing target IQ2 path is already NEON/fused. **?:** supported integer widening/accumulation plus reuse across several activations may pay for packing; alternatively supported types, packing, state transition or shape mismatch make SME unsuitable. M4 integer support, compiler availability, core sharing and scheduling should not be inferred solely from another chip or generic SME2 documentation. Public Accelerate APIs do not promise a particular internal matrix unit.

**Bound.** No benefit is possible where conversion and transition costs exceed saved compute. The end-to-end Amdahl bound depends on the actually selected affected fraction; peak FLOP/s is not that fraction.

**Cheapest discriminator / inputs / effort.** Compare official ACLE instruction/type and ABI requirements with the documented target compiler, deployment constraints and exact source operand formats; enumerate any unsupported assumptions explicitly. Inputs: [2], Apple/compiler documentation, baseline source and a known deployment configuration; 2–4 hours, no compilation. **Decision:** eliminate unsupported format/ABI paths or define a feasible tile and its required conversions. **Remaining:** actual OS exposure, emitted code, core behavior, transition cost and speed require permitted platform experiments.

### U4 — SME: workload shape and break-even

**Question and importance.** Do any existing prefill or resident dense operations have enough matrix dimensions and reuse for SME/Accelerate to amortize packing and compete with the selected baseline? Decode and prefill need separate answers.

**Competing hypotheses and evidence.** **B:** `moe_gq_decode` is the single-token fast path; `moe_gq_run`, `gq_matmul_act`, `gq_rows_f8` and C18 support prompt-side batching under their respective conditions. **E:** a matrix engine can achieve high throughput on favorable tiles [3]; that does not make single-token bandwidth or dispatch overhead disappear. **?:** batched prefill is compute-limited and suitable; or routed-expert fragmentation, small batches and memory movement erase the benefit.

**Bound.** A speedup of an individual operation cannot improve end-to-end time beyond its attributable fraction. A reusable activation tile saves repeated setup only for operations actually sharing it.

**Cheapest discriminator / inputs / effort.** Enumerate operand shapes, selected dispatch predicates, batch sizes and tensor types from baseline source and existing metadata; annotate which stages can share each packed tile. Inputs: source and any available metadata; 1–3 hours. **Decision:** choose whether any operation warrants a later matrix-engine experiment, rather than broadly proposing SME. **Remaining:** realized occupancy, break-even tile sizes, contention and fanless sustained performance.

### U5 — Movement: hidden materialization and selected paths

**Question and importance.** Which activation, row, expert, repack, scratch and output representations are written and reread along the *actual* target path, and at which cache/memory level? Avoiding a copy matters only if it exists and is on the critical path.

**Competing hypotheses and evidence.** **B:** the fused IQ2 decode path avoids a full float weight-unpack buffer; eligible C18 prefill decodes a weight row into scratch for reuse, and other prompt batching/row paths exist. **?:** scratch and activation preparation generate avoidable traffic; alternatively the materialization is profitable reuse or remains cache-resident. Whether C18 is selected for each target shape and whether C31 scheduling adds movement are unresolved; an unconditional “all prefill decodes once” claim is unjustified.

**Bound.** A representation-preserving design cannot save more actual transferred bytes than its eliminated writes and reads, and cache hits must not be counted as DRAM traffic. A useful scratch buffer can reduce total work despite its writes.

**Cheapest discriminator / inputs / effort.** Draw a source-level lifetime/ownership and bytes-per-logical-operation ledger for `expert_hold`, `gq_act_set`, `gq_row_all`, `gq_rows_f8`, `gq_matmul_act`, `moe_gq_decode`, and `moe_gq_run`; annotate dispatch predicates and cache-residency assumptions separately. Inputs: baseline source and target metadata if already available; 2–4 hours. **Decision:** identify specific redundant conversions versus justified reuse and reject nonexistent-copy proposals. **Remaining:** true cache-line transfers, allocator effects and critical-path costs need hardware counters or measurements.

### U6 — Movement: active-weight volume versus critical-path latency

**Question and importance.** Is token latency governed by packed-weight transfers, unpack/compute, expert acquisition, scheduling, or overlap between them? The answer changes which ceiling is meaningful.

**Competing hypotheses and evidence.** **B:** `expert_hold` and the fused row paths are involved, but source alone does not establish DRAM versus cache versus storage residency. The 9 ms packed-volume estimate is not a storage read. **H:** historical timings exist, but their workload and configuration must be checked before transfer. **?:** bytes dominate; alternatively decoding, dispatch or misses dominate, or several resources overlap.

**Bound.** Mandatory bytes divided by sustained bandwidth is a lower bound only for bytes that actually traverse the named bottleneck, under stated concurrency and cache assumptions; adding separate time estimates can double-count overlap. No validated target-specific bound can be computed without tensor types, residency and sustained bandwidth.

**Cheapest discriminator / inputs / effort.** Reconstruct a parametric per-token byte inventory by layer, selected experts and gate/up/down tensor type, then compare it with *existing* provenance-checked timing/counter records. Inputs: source, local GGUF metadata if present, historical logs and configuration; 2–4 hours. **Decision:** determine which competing explanations remain plausible and which missing observation would be decisive. **Remaining:** actual DRAM/SSD traffic, concurrency and hardware bottlenecks without new experiments.

### U7 — MoE routing: predictability at the correct granularity

**Question and importance.** How predictable are the actual next-token, same-layer expert *sets*, and how much lead time is available to act? Prediction is useful only when timely and more accurate than a simple baseline.

**Competing hypotheses and evidence.** **E:** MoE-Infinity [5] investigates expert-aware offloading and temporal locality for its own models and systems. **?:** target routing is sticky enough for a last-set or frequency predictor; alternatively churn, short lead time or skew make it ineffective. External results do not establish Qwen3.6 accuracy. Correctness-preserving prefetch must still execute the actual router's selected experts.

**Bound.** Perfect prediction cannot save more than uncovered expert-acquisition time; prefetch may contend with the critical path and cannot make required expert computation disappear. Prediction quality must account for top-k set overlap, false positives and bytes, not just top-1 accuracy.

**Cheapest discriminator / inputs / effort.** Inspect an *existing* target router trace, if one exists, for per-layer set overlap, consecutive-token transitions, expert bytes and lead time; compare constant-frequency and previous-set baselines. Inputs: existing trace with model, prompts, layers, timestamps and provenance; 2–4 hours to analyze with existing tools. If absent, evidence is unavailable within this assignment. **Decision:** whether predictive prefetch is worth a later controlled test. **Remaining:** causal latency benefit, contention, other prompt distributions and generalization.

### U8 — MoE routing: layers, requests and eviction

**Question and importance.** Is apparent expert locality actually reusable residency across layers or requests under a 16 GB budget, rather than merely correlated expert numbers?

**Competing hypotheses and evidence.** **B:** expert ownership and `expert_hold` must be tracked by layer as well as expert; identical numeric expert IDs in adjacent layers do not imply shared weights. **E:** database-style caching and MoE offload work motivate working-set and eviction analysis [5]. **?:** request order and known exact prefixes create reusable layer-specific expert working sets; or capacity pressure and reuse distance defeat a smarter policy.

**Bound.** Even an oracle cannot improve cache misses below the capacity-constrained optimum for a specified access sequence and object sizes; unlimited-cache hit rate is not a realistic bound. Retaining one expert can evict another.

**Cheapest discriminator / inputs / effort.** If existing traces include `(layer, expert, size, request, time)`, inspect reuse distance and compare documented current policy against an offline oracle or existing replay results; otherwise map cache identity, capacity and eviction semantics in source. Inputs: source and optionally existing traces/policy results; 2–4 hours source-only, more for existing-trace analysis. **Decision:** whether to investigate request-aware caching rather than cross-layer ID matching. **Remaining:** out-of-sample traces, actual OS page/cache behavior and overhead of an actionable policy.

### U9 — Reuse: exact prefixes and hybrid model state

**Question and importance.** Can repeated prefixes reuse *all* required state exactly across requests without paying more to retain or restore it than recomputation would cost?

**Competing hypotheses and evidence.** **B:** this target has both recurrent/DeltaNet and full-attention layers; a reusable prefix requires the appropriate recurrent state **and** attention KV, plus correct positions and execution/model identity. **E:** prefix reuse is established in serving systems; it is not automatically available or valuable for a single changing stream. **?:** shared prefixes are frequent and state snapshots are affordable; or prefix diversity and state-copy/memory pressure dominate.

**Bound.** A hit can avoid at most the prefill work for the identical, reusable prefix, less lookup, snapshot and restore costs; divergent suffixes still require their own work. Exact reuse does not mean lossy KV quantization.

**Cheapest discriminator / inputs / effort.** Inspect model state lifecycle and existing request logs for prefix identity, snapshot boundaries and sizes; enumerate model/version, tokens, positions, state and numerical-mode cache keys. Inputs: baseline state/KV paths and existing request traces, if available; 2–4 hours. **Decision:** whether exact snapshot reuse is applicable to the intended serving workload. **Remaining:** real hit rate, memory impact and restored-output equivalence require workload and correctness validation.

### U10 — Reuse: exact transformations versus approximation

**Question and importance.** Can repeated operations be eliminated or factored without changing the model, and which alternatives instead trade output quality for work?

**Competing hypotheses and evidence.** **B:** quantized activation setup and gate/up/down operations can share inputs in some call paths, but sharing must be established per dispatch and expert, not assumed. **?:** identical inputs/quantization parameters or exact zero conditions allow safe reuse; alternatively transformations only approximate equality. A small activation *sum* is not proof its dot product is small: positive and negative values can cancel. Threshold-skipping weights/experts, approximate activation matching and lossy KV/recurrent compression are quality-altering.

**Bound.** Exact factoring saves only duplicated work that actually exists; exact zeros yield no general savings without a measured distribution. Approximate skipping has no general quality guarantee from a scalar sum.

**Cheapest discriminator / inputs / effort.** Construct a dependency and numerical-equivalence proof for one gate/up pair: inputs, scales, ownership, rounding order, and existing `gq_act_set` calls. Inputs: baseline code; 1–2 hours. **Decision:** pursue only demonstrably duplicated setup or a separately labeled approximation requiring a quality budget. **Remaining:** whether numerical identity is bitwise, real-world duplication frequency, and any approximation's quality/latency effects.

### U11 — Speculation: economics independent of C25 MTP

**Question and importance.** Could a cheap prompt/cache/n-gram draft or another assistant reduce target work where C25's own draft/verification path did not? Acceptance rate alone cannot answer this.

**Competing hypotheses and evidence.** **H:** C25 reported 92.4% acceptance, but 11.28 tok/s with MTP off versus 9.70 on; provenance and exact workload should be checked. **E:** speculative decoding [6] can preserve the target distribution when its acceptance/correction algorithm is implemented correctly. **?:** a sufficiently cheap candidate source plus efficient verification is profitable; or verification, extra memory traffic and dispatch still exceed saved serial target passes. An n-gram proposal need not require another model, but still has lookup and verification costs.

**Bound.** For a specified verifier, throughput requires expected committed tokens divided by expected total draft + verification + bookkeeping time to exceed baseline tokens/time. High acceptance cannot overcome arbitrarily high draft or verifier cost. Numerical equality of greedy decoding and distributional equivalence of sampling are different requirements.

**Cheapest discriminator / inputs / effort.** Reconcile C25's existing logs/code by accounting for proposed and committed tokens, number of verification passes, draft cost, and target-only baseline; identify which costs a non-MTP proposer actually removes. Inputs: historical C25 artifacts and baseline code; 2–4 hours if records exist. **Decision:** reject alternatives that retain the dominant cost, or specify an independently cheap proposer. **Remaining:** acceptance distribution, verification scaling, memory contention and end-to-end throughput for the new method.

### U12 — Speculation: state and routing costs under verification

**Question and importance.** Can candidate verification share target weight work while correctly advancing or rolling back both recurrent state and attention KV, including per-token MoE routing?

**Competing hypotheses and evidence.** **B:** decode/prefill use different paths and a hybrid state architecture. **?:** multiple proposed tokens can be verified with enough batching to amortize expert weights; or sequential recurrent dependencies, changing expert sets, checkpoint/rollback and rejected suffixes negate the gain. Efficient speculative decoding on another transformer architecture does not prove efficient verification here.

**Bound.** No exact method may retain state updates from rejected tokens. Maximum avoided work is limited by the actual reusable verification work; serial dependencies constrain batching regardless of acceptance.

**Cheapest discriminator / inputs / effort.** Trace existing C25 state save/restore and verification call paths, marking dependencies, allocations, per-token routing and rejected-token cleanup. Inputs: baseline source and recorded C25 design/logs; 2–4 hours. **Decision:** determine whether a cheap drafter addresses the real bottleneck or a fundamentally different verifier/state scheme is needed. **Remaining:** actual batching behavior, correctness under rejection, and latency are experiment-only.

### U13 — Heterogeneous execution: overlap versus shared bandwidth

**Question and importance.** Can P-cores, E-cores and GPU perform complementary critical-path work concurrently without contending for unified memory or introducing synchronization overhead?

**Competing hypotheses and evidence.** **B:** `q36_iq2_metal_enabled` is disabled at the baseline; enabling or assuming a GPU path is not a baseline result. **E:** Metal exposes supported GPU compute primitives [4]. **?:** independent work overlaps profitably; or shared DRAM, cache eviction, launch/synchronization and small jobs make serial execution faster. macOS scheduling, core affinity, thermal behavior and SME sharing cannot be inferred from nominal core counts.

**Bound.** Perfectly overlapping independent tasks takes at least the maximum of their times; dependent work cannot overlap past its dependencies. Shared bandwidth imposes an aggregate byte limit, and added transfers cannot be treated as free on unified memory.

**Cheapest discriminator / inputs / effort.** Draw the dependency graph and per-resource traffic ledger for attention/recurrent state, MoE expert loads, gate/up/down and synchronization, using actual selected paths. Inputs: source and existing timing records if available; 2–3 hours. **Decision:** remove impossible overlap proposals and isolate plausible independent work. **Remaining:** scheduler placement, concurrency, GPU/CPU interference and sustained thermal performance.

### U14 — Heterogeneous execution: supported accelerators and placement

**Question and importance.** Is there a publicly supported, deployable route for the relevant operations on GPU or Neural Engine that respects this model's formats, state and memory limits?

**Competing hypotheses and evidence.** **E:** Metal provides publicly documented shader operations [4]; Core ML exposes compute-unit choices [7], not a general low-level public API to issue arbitrary ANE instructions. **?:** a supported converted subgraph can be placed efficiently; or unsupported quantization, dynamic MoE routing, state conversion and partition crossings dominate. A vendor throughput number is neither a guarantee of placement nor target throughput.

**Bound.** Offload cannot save more than the work placed on the accelerator, and its net gain is reduced by conversion, synchronization, memory competition and any duplicated state. No quantitative end-to-end gain follows from advertised TOPS.

**Cheapest discriminator / inputs / effort.** Map each candidate operation's dynamic shapes, tensor formats, state and deployment requirements to documented Metal/Core ML interfaces; identify unsupported or unproven placement assumptions. Inputs: baseline model graph/source and public documentation; 2–4 hours. **Decision:** eliminate inaccessible paths and retain only supported, concretely bounded partitions. **Remaining:** actual placement, memory footprint, latency and numerical correctness require implementation and experiments.

## 2. Most consequential unresolved questions

1. **What is actually on the critical path?** The packed-weight floor, cache traffic, scheduling and compute explanations imply different optimizations; source alone does not separate them (U5–U6).
2. **What are the exact target tensor types, dimensions and dispatches?** Without them, the cost of IQ2 reformulation, prefill reuse and accelerator packing is not anchored to the target (U1–U4).
3. **Is candidate verification fundamentally cheap enough on this hybrid MoE model?** C25's high acceptance did not produce a speedup, and its loss mechanism is not established (U11–U12).
4. **Do real routing and request traces provide actionable locality under the actual capacity?** Predictability on other models does not establish useful prefetch or cache hits here (U7–U9).
5. **What can execute concurrently on this platform without moving the bottleneck?** P/E/GPU placement and SME support do not by themselves prove usable overlap (U3, U13–U14).

## 3. External research and transfer limits

1. [T-MAC, Microsoft](https://github.com/microsoft/T-MAC) — table-lookup low-bit CPU matrix multiplication. Relevant to activation-dependent arithmetic; its published kernels/formats are not evidence of a drop-in IQ2_XXS win.
2. [Arm C Language Extensions, including SME](https://arm-software.github.io/acle/main/acle.html) — programming model, types, attributes and state requirements. Architectural availability is distinct from the M4/compiler/OS configuration.
3. [“Hello SME!”](https://arxiv.org/abs/2409.18779) — independently studied Apple SME behavior. Useful for hypotheses about matrix throughput; experiments, chip revision, data type and operating conditions must match before numbers transfer.
4. [Apple: Running inline ML operations in a shader with Metal 4](https://developer.apple.com/documentation/metal/running-inline-ml-operations-in-a-shader-with-metal-4) — public GPU matrix operations, not evidence that arbitrary IQ2 grid kernels, device/OS combinations, or baseline dispatches are supported.
5. [MoE-Infinity](https://arxiv.org/abs/2401.14361) — expert-aware offloading and reuse. Relevant to trace and working-set questions; locality is model-, sequence-, policy- and capacity-dependent.
6. [Fast Inference from Transformers via Speculative Decoding](https://arxiv.org/abs/2211.17192) — exact sampling with draft/verification under the algorithm's conditions. Acceptance and speedup depend on both proposer and verifier.
7. [Apple Core ML compute units](https://developer.apple.com/documentation/coreml/mlcomputeunits) — supported compute-unit selection; the framework's choices do not establish specific Neural Engine placement or provide arbitrary low-level ANE instructions.
8. [FlexGen](https://arxiv.org/abs/2303.06865) — capacity-aware scheduling and reuse across batches. Its hardware and dense-model scheduling are not automatically transferable to this single-stream hybrid MoE workload.

## 4. Model-free investigations, ordered by information per effort

These are **proposals**, not work performed here. They are ordered by likely information gained per effort, not by estimated optimization payoff.

1. **Dispatch and representation map (U2, U4, U5):** trace baseline predicates for S=1 versus prefill, C18, f8/interleaving, tensor types and scratch lifetimes. Source-only; 2–4 hours. It can eliminate multiple nonexistent or already-solved proposals at once.
2. **Verify available target metadata and historical provenance (U4, U6, U11):** if already present, read tensor shapes/types and correlate old measurements with revision, flags and workload. Source/metadata/logs only; 1–3 hours. No download. Missing records remain missing.
3. **C25 cost and state accounting (U11–U12):** decompose recorded draft, verification, acceptance, state handling and committed tokens; source plus existing logs, 2–4 hours. Separates cheap-proposer ideas from verifier-bound ones.
4. **Packed-IQ2 feasibility ledger (U1–U2):** derive table size, setup, sign/scale work and exactness for one block and reuse unit against the existing fused path. Source/paper, 2–4 hours. Reject unamortizable formulations before experimentation.
5. **Dependency and byte ledger (U5–U6, U13):** document representations, transfer boundaries, critical dependencies and overlap assumptions. Source plus existing metadata, 2–4 hours; this produces bounds, not measurements.
6. **SME/API compatibility matrix (U3, U4, U14):** map supported formats, toolchain/OS constraints, state transitions and real shapes to public documentation; 2–4 hours. Mark platform-specific uncertainties explicitly.
7. **Existing-trace locality analysis (U7–U9):** only if suitable target traces and existing analysis tools exist; compare previous-set/frequency baselines, layer-specific reuse distance and prefix identity. Several hours or more depending on trace quality. Do not generate traces or build tooling under this assignment.

## 5. Questions that remain experiment-only

- Measured IQ2 lookup versus NEON throughput, table construction cost, cache traffic, correctness and energy across relevant token/batch shapes.
- Actual M4 SME instruction availability in the deployed toolchain, generated code, transition/packing costs, unit sharing, and sustained thermal performance.
- Hardware-level cache/DRAM/SSD traffic and overlap, true critical path, scheduler placement, GPU/CPU contention and memory-pressure effects.
- Target routing/prefix statistics if representative traces do not already exist; the latency effect of an actionable prefetch or cache policy.
- Causal performance and correctness of a new speculative proposer/verifier, especially rejection rollback for both recurrent state and attention KV.
- Quality and distributional changes from approximate reuse, lossy cache formats or expert/activation skipping. Source inspection cannot certify quality.

## 6. Additional architectural opportunities and falsifiers

These are **research hypotheses**, not claims of novelty against all prior work and not recommendations to implement.

1. **Encoding-aware table factorization:** factor IQ2 grid, sign and scale structure into the smallest activation-derived tables that can be shared across the rows actually visited. Falsify with the U1 ledger if mandatory setup/table traffic exceeds reusable decode work, or if bitwise requirements forbid the reordered accumulation.
2. **Joint lifetime optimization instead of “remove all scratch”:** select the boundary at which packed weights, decoded row fragments and quantized activations are retained or recomputed, with cache capacity and ownership explicit. Falsify if the baseline already shares the same representation over the entire useful lifetime, or if the ledger shows no redundant movement.
3. **Capacity-aware expert prefetch admission:** predict not just whether an expert will be used, but whether arriving early improves the critical path after eviction, bytes and contention are charged. Falsify if existing traces show too little lead time or an oracle has little capacity-constrained headroom.
4. **Exact hybrid-state prefix snapshots with admission control:** cache the combined recurrent and KV state only at sufficiently reusable prefixes, accounting for snapshot size and identity. Falsify if request traces show negligible repeat prefixes or restoring snapshots costs as much as recomputation. This is distinct from quality-altering state compression.
5. **Verifier-first speculation accounting:** evaluate whether target verification/state management can reuse work before considering which cheap draft mechanism to attach. Falsify when existing C25 accounting shows a proposer-independent verification floor above baseline. This is a research reframing, not evidence that a different drafter will succeed.
6. **Resource-complementary scheduling:** consider a GPU or E-core task only when a dependency graph shows independent work with an explicit combined-bandwidth budget, rather than assuming “more processors” means more throughput. Falsify if the work is serial or aggregate traffic already saturates the shared bottleneck.

No numerical probabilities are assigned: neither the target-specific performance distributions nor the necessary traces are established. No repository files were modified, and no builds, benchmarks, inference, Metal dispatches, downloads, commits or pushes were performed.
