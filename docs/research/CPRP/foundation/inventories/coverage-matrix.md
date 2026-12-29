# CPRP-01-F — Roadmap Coverage Matrix

**Revision pin:** `68e944f86502584ec38ea9ff20386ee6ae6fa440`.
**Classification key:**
- **EXISTING** — mechanism present in baseline source (anchor cited); its *profitability* may still be unqualified.
- **PARTIAL** — mechanism or scoped evidence exists; key question remains open.
- **UNEXPLORED** — no mechanism or scoped evidence found in baseline source/history during this pass.
- **INDETERMINATE** — evidence cannot identify the answer from source/history alone (missing traces, platform facts, or experiments).

"Existing optimization" = an optimization already in the tree that a CPRP team must not re-propose as new. "Missing information" = what CPRP-02..05 must acquire.

Machine-readable companion: [coverage-matrix.csv](coverage-matrix.csv)

## A. The 14 CPRP research directions (master roadmap §3)

| Dir | Name | Classification | Source anchors (baseline) | Existing optimizations | Historical evidence | Missing information |
|---|---|---|---|---|---|---|
| 01 | ARM SME / Accelerate matmul | PARTIAL | `c/ggml_quants.h:1975-2100` (NEON fused grid dots); `c/qwen36.c:2524-2530,6743` (Accelerate SGEMM prefill attention); `c/idot.h` (K1c AMX = Intel-x86 only) | C11/C18/C22/C24 fused ARM IQ2/IQ3 dots; C15 SGEMM prefill attention (default ON) | C26 microbench: no new kernel justified in tested shapes; C27/C28 decode-attention negatives | M4 SME/SME2 support in deployed toolchain; shape/break-even analysis at actual IQ2 shapes; conversion costs |
| 02 | CPU/GPU intra-op splitting | UNEXPLORED (target) | CUDA/Vulkan tier paths exist (`c/qwen36.c:10349-10353`, `backend_vulkan`, `qwen36_cuda_chain.h`) but inactive on canonical CPU profile | None for CPU/GPU split on target | FusionML 1.15–1.38× is external (different host/model) | Whether any split hides synchronization on shared-bandwidth M4; operator inventory of eligible ops |
| 03 | DFlash / cost-aware speculative verify | PARTIAL | `c/qwen36_mtp.h` (GGUF-native MTP head, block 40); `c/qwen36.c:100-101,11008-11010` (spec rows, snapshots, rollback); prompt lookup separate | MTP head + verify scaffolding exist | C25 negative on IQ2 (11.28 off vs 9.70 on despite 92.4% acceptance) | Draft/verify economics on hybrid model; rollback cost accounting; DFlash compatibility unexamined |
| 04 | Cost-aware expert prefetch | EXISTING (mechanism) / PARTIAL (economics) | `c/qwen36.c:13396` (pilot_prefetch), `13360-13381` (pilot_realload), `13383` (worker), `12439-12481` (hooks), `5963-5970` (SMOOTH/CONF_LIMIT) | Confidence-limited candidates, EMA smoothing, async queue (4096), never steals held slots | Archive finding 4: mechanism exists; profitability unqualified | Real route/stall traces; precision/recall/timeliness/wasted-bytes accounting |
| 05 | Expert storage layout / I-O pipelining | EXISTING (mechanism) / PARTIAL | `c/qwen36.c:5380-5436` (zero-copy mmap, MADV_RANDOM), `6473-6543` (fetch/evict), `6007-6021` (cap for RAM) | Mapped expert access = OS page cache as expert cache; LRU + pinned hot set | C14 hybrid copies negative; C3 mmap streaming history | GGUF physical extent/reuse analysis; contiguous-vs-scattered read model; actual cap/hit rates |
| 06 | KV / recurrent-state efficiency | PARTIAL | `c/qwen36.c:2455-2477` (kv16 FP16 KV), `14209-14280` (ensure_kv), `10749+` (DeltaNet FP32 state 2 MiB/layer) | FP16 KV default; FP32 DeltaNet state; ring support for window layers | C27/C28 negatives (tested regimes only); roadmap ~1.26 GiB @66K historical figure | Quantized-state research (KIVI/TurboQuant) unexamined; quality gates; actual long-context mix |
| 07 | T-MAC / fused packed math | UNEXPLORED (alternative math) | `c/ggml_quants.h:1975-1997` (existing codebook grid dots — not T-MAC activation LUT) | IQ2 codebook path already strong (C18/C22/C24) | C26: no new kernel justified; C18/C26 test vectors exist | Paper-equivalence proof for IQ2_XXS grid/sign encoding; LUT construction/amortization ledger |
| 08 | Metal 4 fusion / inline tensor ops | PARTIAL | `c/backend_metal.mm`, `c/qwen36.c:840-848` (COLI_METAL_IQ2_XXS gate, default off), `5438+` (ZC registration), `7800-7900` (metal_gu dispatch) | Native Metal IQ2 GEMV/GEMM exist; typed observation (C32-03A) | C30E E1 capability qualification; E3B1C four-arm campaign STOPPED at prelaunch (not executed) | Real-model prefill/Metal-path qualification; observer overhead; launch/barrier vs fusion savings |
| 09 | Cost-aware pair selection (C32-03B) | EXISTING (infra) / NEGATIVE (scoped) | `c/qwen36.c:7996+` (C31 pair machinery, COLI_C31_DRY canonical off), `c/campaigns/c32_03a/` | C32-03A observer qualified model-free (110/110) | C32-02B NO-GO in scope + 1% hurdle; C32-03B held, proposed only | Conditional cost distributions; if selected: matched arms, launch caps, observer interference limits |
| 10 | Broader cooperative coverage | INDETERMINATE | C32-02B analysis artifacts (`evidence/C32-02B-R1/`) | None beyond scoped analysis | NO-GO (selected pair) / INDETERMINATE (broader) | Heterogeneous costs, admission feasibility, true overlap — no new implementation justified on present evidence |
| 11 | Eliminate work / reuse state | EXISTING (mechanism) / PARTIAL (workload) | `c/kv_prefix.h` (fed[] record, taint), `c/qwen36.c:13857,13896,15612` (prompt cache budgets, pcache_ok), `13258-13287` (Q36Seq state) | Exact prefix reuse + disk prompt cache (C13/C20 qualified for tested cases) | C13/C20 accepted; on-disk `.promptcache` 8 files / 2.88 GB on this host | Privacy-safe prefix-identity analysis of real agent workloads; hybrid-state snapshot economics |
| 12 | Architecture / structured sparsity | UNEXPLORED | None found in baseline for target | None | Neutrino-2 figures are external/different model | License/source audit; analytical bytes; quality gate — model replacement is a different decision |
| 13 | ANE / wider heterogeneous | UNEXPLORED / INDETERMINATE | None for ANE in baseline | None | FusionML layer-level ANE dispatch overhead negative (external) | Core ML op/format support mapping; transfer lower bound; placement feasibility |
| 14 | Phase-aware predictive planner | UNEXPLORED (synthesis layer) | Exec ledger (`c/qwen36.c:800+`) is observation, not policy | None | Roadmap: integrate only proven components | Policy tables after components proven; regret/decision-cost simulation |

## B. The 14 S3 uncertainties (CPRP-01-S3 register U1–U14)

| U | Question (abridged) | Classification | Source/evidence anchors | What would resolve it |
|---|---|---|---|---|
| U1 | T-MAC-style activation LUT vs existing fused IQ2 dot | PARTIAL | `ggml_quants.h:1975-2100` (existing dot); C18/C22/C24/C26 records | Operation/working-set ledger for one 256-weight block vs T-MAC description (paper-only, 2–4 h) |
| U2 | Codebook reuse / data layout across rows/experts | PARTIAL | C18 decode-once exists (`ggml_quants.h:2072-2100`); `gq_row_all` dispatch mapped (atlas §6.4) | Grid-frequency histogram or paper trace of which path/shape is selected (no new scanner under this assignment) |
| U3 | M4 SME legal numeric representation / conversion | UNEXPLORED | `idot.h` K1c = Intel AMX (not Apple); no SME code in baseline | ACLE vs deployed compiler/OS matrix; format/ABI enumeration (2–4 h, no compilation) |
| U4 | SME workload shape / break-even | UNEXPLORED | Dispatch predicates mapped (atlas §3, §6); shapes from inventory | Operand-shape enumeration + dispatch predicates + batch sizes (1–3 h, source+metadata) |
| U5 | Hidden materialization on actual target path | RESOLVED-BY-ATLAS (this foundation) | Atlas §5-§7: decode path shares `pax` activation (archive finding 3); prefill gathers rows into X scratch; C18 decodes row once for S>1; dense int8-converted at load | Hardware cache-line transfers / critical-path costs remain experiment-only |
| U6 | Active-weight volume vs critical-path latency | PARTIAL | Byte accounting exact (inventory §5); 9 ms = INT4 packed-volume floor, NOT SSD latency (archive finding 5) | Parametric per-token byte inventory vs provenance-checked timing records; actual DRAM/SSD traffic experiment-only |
| U7 | MoE routing predictability at correct granularity | PARTIAL (R1, F04) | **C32-01B A1 live evidence**: 242 distinct (layer, expert) selections + per-call selected identities/widths across 12 prefill requests (`observer.json`); trace hooks exist (`C30E_ROUTER_TRACE`, `ROUTE_DEBUG`) | Predictability analysis on the existing C32-01B selections (pair-level, campaign config); full per-token top-8 census still requires a new instrumented run |
| U8 | Expert locality reusable across layers/requests under 16 GB | PARTIAL (R1, F04) | Cache identity/eviction semantics mapped (memory atlas §1.2); **C32-01B A1: cache=8/layer, 0 hits / 824 misses / 824 loads across 824 observed accesses** — direct evidence of miss-dominated behavior at that cap | Reuse-distance analysis on the existing C32-01B selections at cap=8; current-profile and larger-cap behavior require a new qualified run |
| U9 | Exact prefix reuse of hybrid state | PARTIAL | `kv_prefix.h` record+invariant; Q36Seq per-conversation state; C13/C20 accepted for tested cases | Workload prefix-identity analysis (privacy-safe); snapshot/restore cost accounting |
| U10 | Exact transformations vs approximation | PARTIAL | `gq_act_set` sharing mapped (atlas §6.3); archive finding 3 supersedes "sharing absent"; int8 requantization = approximation (load_tq C9/C10) | Dependency/equivalence proof per dispatch; approximation quality budgets are owner decisions |
| U11 | Speculation economics independent of C25 MTP | PARTIAL | C25 negative scoped; MTP head + verify scaffolding mapped (atlas §9) | C25 cost/state accounting decomposition (source + existing logs, 2–4 h); cheap-proposer ideas unexamined |
| U12 | Verification batching on hybrid model | PARTIAL | Snapshot/rollback machinery mapped (`snap_rows`, `snap_conv`, `q36_spec_rollback`); per-token routing in verify loop | Trace C25 state save/restore + verification call paths; batching behavior experiment-only |
| U13 | Heterogeneous overlap vs shared bandwidth | INDETERMINATE | Metal IQ2 off at baseline (`qwen36.c:840-848`); C30E flags-not-compute finding (handover:7887) | Dependency graph + per-resource traffic ledger (source, 2–3 h); concurrency/thermal experiment-only |
| U14 | Supported accelerators / placement (GPU/ANE) | UNEXPLORED | Metal backend exists (IQ2 kernels); no Core ML/ANE path in baseline | Op/format/state mapping to documented Metal/Core ML interfaces (2–4 h); placement experiment-only |

## C. Cross-cutting notes

1. **Existing ≠ profitable.** Directions 04/05/11 have qualified mechanisms with unqualified economics; the archive's supersession findings (README 1–6) must be read before proposing anything in those areas.
2. **Negatives are scoped.** C14/C15-rowblock/C19/C25/C26/C27/C28/C29/C31/C32-02B each close a *tested regime*, not a direction (evidence registry §7).
3. **Indeterminate cells are not zero.** Direction 02/10/13 lack identifiable evidence from source/history alone; per roadmap §4.2 they must not be filled with invented probabilities. (R1: U7/U8 upgraded from indeterminate/absent to PARTIAL via the C32-01B live evidence; U13 remains indeterminate.)
4. **Anchor drift.** Line numbers are baseline-pinned; historical C32-02B standalone anchor tests already fail on newer engine line numbers (roadmap §0) — teams must re-anchor, never rewrite historical manifests.
5. **This matrix is a coverage map, not a ranking.** No probability or priority scores are assigned (roadmap §4.3: weights not owner-approved).

## D. Direction ↔ uncertainty mapping (R1 — explicit connection)

Which S3 uncertainties bear on each research direction. "—" = no S3 uncertainty directly bears on the direction's core question.

| Dir | Primary uncertainties | Supporting uncertainties |
|---|---|---|
| 01 (SME/Accelerate) | U3 (SME legality/conversion), U4 (SME shape/break-even) | U6 (byte vs critical path) |
| 02 (CPU/GPU split) | U13 (overlap vs shared bandwidth), U14 (supported placement) | U5 (materialization) |
| 03 (speculative verify) | U11 (speculation economics), U12 (verification batching) | U9 (hybrid-state reuse) |
| 04 (expert prefetch) | U7 (routing predictability), U8 (locality/eviction) | U6 (byte vs critical path) |
| 05 (storage layout/I-O) | U6 (active-weight volume vs latency), U8 (locality/eviction) | U5 (materialization) |
| 06 (KV/state efficiency) | U9 (exact prefix/hybrid state) | U6, U10 (exact vs approximate) |
| 07 (T-MAC/low-bit math) | U1 (activation LUT vs fused dot), U2 (codebook reuse/layout) | U10 |
| 08 (Metal 4 fusion) | U13 (overlap vs bandwidth), U14 (supported placement) | U5, U6 |
| 09 (pair selection C32-03B) | U7 (routing predictability) | U8, U13 |
| 10 (broader cooperation) | U13 (overlap vs shared bandwidth) | U7, U8 |
| 11 (work elimination/reuse) | U9 (exact prefix/hybrid state), U10 (exact vs approximation) | U8 |
| 12 (architecture/sparsity) | U10 (exact vs approximation) | — |
| 13 (ANE/heterogeneous) | U14 (supported accelerators/placement), U13 | — |
| 14 (phase-aware planner) | U4 (shape/break-even), U13 (overlap) | U6, U7, U8, U11 |

Every uncertainty U1–U14 appears at least once: U1→07 · U2→07 · U3→01 · U4→01,14 · U5→02,05,08 · U6→01,04,05,06,08,14 · U7→04,09,10,14 · U8→04,05,06,09,10,11,14 · U9→03,06,11 · U10→06,07,11,12 · U11→03,14 · U12→03 · U13→02,08,09,10,13,14 · U14→02,08,13.
