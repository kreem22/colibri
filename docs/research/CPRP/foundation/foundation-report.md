# CPRP-01-F — Common Computational Foundation: Consolidated Report

**Assignment:** CPRP-01-F — Common Computational Foundation (research foundation and evidence engineering)
**Baseline:** `68e944f86502584ec38ea9ff20386ee6ae6fa440` (CPRP-01-S-ARCHIVE)
**Worktree:** `/Users/creemac/colibri/cprp-01-foundation` (isolated, detached at baseline)
**Destination:** `fork/exp/c31-01-cooperative-prefill` (verified fast-forward)
**JIRA:** DEV-30
**Review-Status:** PENDING — submitted for independent architectural review

## 1. Mission and scope compliance

Establish the authoritative technical foundation for Colibri's upcoming independent CPRP research teams: **facts, not optimizations**.

Boundary compliance (verified at publication, see [qualification](qualification/QUALIFICATION.md)):
- Zero inference launches; zero Metal dispatches; zero model downloads.
- No production engine or kernel modifications; no optimization implementation.
- Model-free inspection only: GGUF **header** parse (read-only), source reading, offline arithmetic.
- Original checkout (`/Users/creemac/colibri/colibri` at `b0be7b9f2`, untracked work) untouched; historical evidence untouched.
- All work in a clean isolated worktree at the baseline revision.

## 2. Required outcomes → deliverables map

| # | Required outcome | Deliverable |
|---|---|---|
| 1 | Target model inventory | [inventories/model-inventory.md](inventories/model-inventory.md) + [model-inventory.json](inventories/model-inventory.json) + raw header dump [model-gguf-header.json](inventories/model-gguf-header.json) + inspector [tools/gguf_header_inspect.py](tools/gguf_header_inspect.py) |
| 2 | Computational atlas | [inventories/computational-atlas.md](inventories/computational-atlas.md) |
| 3 | Memory and state atlas | [inventories/memory-state-atlas.md](inventories/memory-state-atlas.md) |
| 4 | Historical evidence registry | [inventories/evidence-registry.md](inventories/evidence-registry.md) + [evidence-registry.json](inventories/evidence-registry.json) |
| 5 | Roadmap coverage matrix (14 directions × 14 S3 uncertainties) | [inventories/coverage-matrix.md](inventories/coverage-matrix.md) + [coverage-matrix.csv](inventories/coverage-matrix.csv) |
| 6 | Observation capability inventory | [inventories/observation-capabilities.md](inventories/observation-capabilities.md) |
| — | Qualification records | [qualification/QUALIFICATION.md](qualification/QUALIFICATION.md) |
| — | Process record | [WORKING.md](WORKING.md) |

## 3. Headline findings (all source-bound; measured claims labelled)

### 3.1 Target model identity (outcome 1)

- File: `Qwen3.6-35B-A3B-UD-IQ2_XXS.gguf`, 11,819,399,456 B, SHA-256 `627e2b05…41203`, GGUF v3, 753 tensors, 55 KV entries, alignment 32, gap-free offsets, exact byte reconciliation.
- Architecture `qwen35moe`: 41 blocks (40 main + 1 NextN/MTP), hidden 2048, vocab 248,320, context 262,144; 30 DeltaNet/GLA + 10 full-attention layers (interval 4); GQA 16Q/2KV, head_dim 256, partial rotary 64; 256 routed experts top-8, MoE intermediate 512, shared expert 512; DeltaNet: conv 4, state 128, 16 K-heads/32 V-heads, inner 4096.
- **The file is not uniformly IQ2_XXS**: gate/up IQ2_XXS (layers 0–38 except 39 = IQ2_S), down mostly IQ3_XXS (34/38/39 = IQ4_XS), NextN layer Q2_K/Q3_K. Dense trunk Q5_K/Q6_K/Q8_0; embeddings/output Q4_K (untied); norms F32; router BF16/F32.
- Routed experts (layers 0–39) = 9,799,991,296 B = **83.0% of tensor data**; exactly equals Colibri's own `.coli_analysis.json` `expert_bytes` (independent agreement).
- The roadmap's documented shape is confirmed; additions: 41st NextN block, per-layer UD quant mix, separate output.weight.

### 3.2 Active computational path (outcome 2)

Canonical profile = CPU-only, Metal IQ2 **off** (`COLI_METAL_IQ2_XXS` unset), zero-copy experts **on** (`Q36_GQ_ZC` default 1), MTP off, OMP=6. Full dispatch chain mapped with baseline line anchors: layer loop → attention (C15 SGEMM prefill default ON, tolerance contract; scalar decode; C29 tile opt-in) / DeltaNet (CPU block + per-row paths; GPU chain inactive) → MoE routing (softmax, top-8, HF renorm) → `moe_gq_run`/`moe_gq_decode` → ARM fused kernels (`gq_rows_f8` u=8 grouping; C18 decode-once default ON; fused grid dots) → shared expert (batched CPU) → dense trunk (int8 C9/C10 conversion default; idot kernels) → lm_head (int8). 30+ environment flags inventoried with defaults and effects.

### 3.3 Memory and state (outcome 3)

- Experts: zero-copy mmap (MADV_RANDOM), slots hold no weight bytes for non-interleaved types; **OS page cache is the de-facto expert cache**; engine eviction drops only the index. LRU + busy-hold + pinned semantics fully mapped; capacity resolution formula mapped (actual per-run cap UNAVAILABLE — no run record).
- Prefetch: PILOT worker + confidence-limited candidates + EMA + 4096-entry queue; never steals held slots; profitability unqualified.
- KV: FP16 default (derived 5.0 GiB at full 262,144 context; 1.26 GiB at 66,000 positions — derived, coinciding with the roadmap's historical ~1.26 GiB figure); growth copies rows; per-conversation Q36Seq; `kv_prefix` fed[]-record reuse + disk prompt cache (C13/C20).
- DeltaNet state: FP32, 2 MiB/layer × 30 = 60 MiB + conv rings 2.8 MiB (derived); snapshot/rollback for speculation.
- Representation changes: dense int8 requantization at load (default), R16 interleave (Q36_ILV16), KV FP16 rounding, activation int8 quantization; experts stay file-typed under zero-copy.
- Scratch lifetimes tabulated (static shared decode scratch, per-call falloc, thread-local unpack buffers, bounded C18 stack scratch).

### 3.4 Historical evidence (outcome 4)

Registry of 30+ entries with provenance labels [M]/[H]/[D]/[U]: C11–C31 programme (handover table lines 570–592), C30E CCTV (E3B1C **stopped at prelaunch, not executed**), C31 cooperative-pair (canonical off, no real-model measurement), C32-01/02A/02B/02B-R1/03A (NO-GO scoped; INDETERMINATE broader; observer accepted model-free only), CPRP-01 archive with its six supersession findings. Negative-result index with reopen conditions. Eight unresolved findings carried forward.

### 3.5 Coverage (outcome 5)

14 directions × 14 uncertainties classified EXISTING/PARTIAL/UNEXPLORED/INDETERMINATE with anchors, existing optimizations, evidence, and missing information. Notable: U5 (materialization) largely resolved by the atlases; Directions 04/05/11 have qualified mechanisms with unqualified economics; 02/10/13 and U7/U13 are indeterminate from source/history alone. No rankings or probabilities assigned (roadmap §4.3).

### 3.6 Observation capability (outcome 6)

Eight existing surfaces inventoried (M-PROF timers, exec ledger, C32-03A observer, CCTV, E1 IQ2 accounting, route/cache telemetry, serve_observer, IQ2 verbose) with what each establishes/does not establish, plus a nine-row table of questions requiring new experiments and their cheapest future acquisition (proposals only).

## 4. Corrections to historical claims established here

1. The target's expert mix is **not** uniform IQ2_XXS (down projections mostly IQ3_XXS; layers 34/38/39/40 deviate) — per-layer table in inventory §3.
2. `block_count=41`: the GGUF carries the NextN/MTP draft layer as block 40 (Q2_K/Q3_K experts, Q8_0 eh_proj) — relevant to Direction 03 and MTP accounting.
3. The 9 ms figure remains the INT4 packed-volume floor (archive finding 5) — **not** restated as any target measurement here.
4. GGUF v3 dimension encoding is uint64 (matches `c/gguf.h` baseline parser); documented in the inventory to prevent future parser mistakes.

## 5. Limitations

- No execution of any kind: all runtime behavior claims are source facts or labelled historical records.
- Actual per-run cache capacity, route distributions, stall shares, thermal effects: UNAVAILABLE (listed explicitly).
- Line anchors are baseline-pinned; later revisions drift (roadmap §0 anchor-drift warning applies).
- This foundation does not rank, score, or prioritize directions; that is CPRP-04/05 work with owner-approved weights.

## 6. Next allowed action

Stop for **CPRP-01-Q independent architectural review** (completeness, source anchors, baseline correctness, novelty claims, scope). No CPRP-02 work, no research-team dispatch, no implementation.
