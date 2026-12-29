# CPRP-01-F — Target Model Inventory

**Assignment:** CPRP-01-F — Common Computational Foundation
**Revision pin:** `68e944f86502584ec38ea9ff20386ee6ae6fa440` (CPRP-01-S-ARCHIVE)
**Method:** header-only GGUF parse of an already-present local file (`tools/gguf_header_inspect.py`). Read-only file inspection; no tensor data read, no model load, no inference, no Metal dispatch, no download.
**Machine-readable companion:** [model-inventory.json](model-inventory.json), raw header dump [model-gguf-header.json](model-gguf-header.json)
**Review-Status:** PENDING

## 1. Model file identity

| Property | Value |
|---|---|
| Path | `/Users/creemac/.lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.gguf` |
| Size | 11,819,399,456 bytes (11.819 GB decimal / 11.006 GiB) |
| SHA-256 | `627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203` |
| mtime | 2026-11-07 19:17:22 local |
| GGUF version | 3 (55 KV entries, 753 tensors, alignment 32) |
| Header end / data start | 10,991,364 / 10,991,392 bytes |
| Quantized by | Unsloth (UD dynamic), imatrix: `imatrix_unsloth.gguf`, 510 entries, 77 chunks |
| License | apache-2.0 (base model Qwen/Qwen3.6-35B-A3B) |
| Colibri sidecar | `...UD-IQ2_XXS.colibri/` (mode `link`, arch `qwen35moe`, 1 shard); this is the path `canonical.sh` actually loads |

File-integrity checks: tensor offsets are gap-free (0 gaps), last tensor ends exactly at EOF (0 tail bytes), and per-tensor byte sums reconcile to the file size exactly (§5).

## 2. Architecture metadata (from GGUF KV, cross-checked against sidecar `config.json`)

| Field | GGUF value | HF config cross-check |
|---|---|---|
| Architecture | `qwen35moe` | `Qwen3_5MoeForCausalLM` / `qwen3_5_moe_text` |
| Blocks | 41 (40 main + 1 NextN/MTP) | 40 hidden layers + `nextn_predict_layers=1` |
| Hidden size | 2048 | 2048 |
| Vocab | 248,320 (GPT-2 BPE, pre `qwen35`, 247,587 merges) | 248,320 |
| Context | 262,144 | 262,144 |
| Full attention | every 4th layer (`full_attention_interval=4`) → layers 3,7,11,15,19,23,27,31,35,39 (+NextN 40); 30 linear-attention layers | `layer_types` identical |
| Attention heads | 16 Q / 2 KV (GQA), key/value length 256 | 16 / 2, head_dim 256 |
| RoPE | dim 64, sections [11,11,10,0], theta 1e7, partial factor 0.25 | same |
| Routed experts | 256 per layer, top-8 | 256 / 8 |
| Expert FFN intermediate | 512 | 512 |
| Shared expert FFN | 512 | 512 |
| Linear-attention (DeltaNet/GLA) params | conv kernel 4, state size 128, group count 16, time-step rank 32, inner size 4096 | conv 4; key/value head dim 128; 16 K-heads / 32 V-heads |
| Embedding tying | separate `token_embd.weight` and `output.weight` | `tie_word_embeddings: false` |
| Activation | SiLU | SiLU |

The roadmap's documented shape (40 layers, 30 DeltaNet / 10 full attention, 256 experts, top-8, MoE intermediate 512) is **confirmed** against actual metadata, with the addition that the file carries a 41st NextN (MTP draft) block.

## 3. Tensor inventory and block representation

753 tensors. Routed experts are **packed per layer as 3D tensors** — the third dimension is the expert index:

| Tensor (pattern) | Count | Dims | Type(s) | Bytes |
|---|---|---|---|---|
| `blk.N.ffn_down_exps.weight` | 41 | [512, 2048, 256] | IQ3_XXS / IQ4_XS / Q3_K | 4,345,298,944 |
| `blk.N.ffn_gate_exps.weight` | 41 | [2048, 512, 256] | IQ2_XXS / IQ2_S / Q2_K | 2,873,098,240 |
| `blk.N.ffn_up_exps.weight` | 41 | [2048, 512, 256] | IQ2_XXS / IQ2_S / Q2_K | 2,873,098,240 |
| `blk.N.attn_qkv.weight` (linear layers) | 30 | [2048, 8192] | Q5_K | 346,030,080 |
| `token_embd.weight` / `output.weight` | 1+1 | [2048, 248320] | Q4_K | 286,064,640 each |
| `blk.N.ssm_out.weight` | 30 | [4096, 2048] | Q6_K | 206,438,400 |
| `blk.N.attn_gate.weight` | 30 | [2048, 4096] | Q5_K | 173,015,040 |
| `blk.N.attn_q.weight` (full-attn) | 11 | [2048, 8192] | Q5_K/Q6_K | 129,105,920 |
| `blk.N.ffn_gate_inp.weight` (router) | 41 | [2048, 256] | BF16/F32 | 84,934,656 |
| `blk.N.attn_output.weight` | 11 | [4096, 2048] | Q5_K/Q6_K | 64,552,960 |
| `blk.N.ffn_{gate,up}_shexp.weight` | 41+41 | [2048, 512] | Q5_K/Q6_K | 59,392,000 |
| `blk.N.ffn_down_shexp.weight` | 41 | [512, 2048] | Q6_K/Q8_0 | 35,520,512 |
| `blk.N.nextn.eh_proj.weight` | 1 | [4096, 2048] | Q8_0 | 8,912,896 |
| `blk.N.attn_k/v.weight` | 11+11 | [2048, 512] | Q5_K/Q6_K | 16,138,240 |
| `blk.N.ssm_alpha/beta.weight` | 30+30 | [2048, 32] | F32 | 15,728,640 |
| `blk.N.ssm_conv1.weight` | 30 | [4, 8192] | F32 | 3,932,160 |
| norms (`attn_norm`, `post_attention_norm`, `attn_{q,k}_norm`, `ssm_norm`, `ffn_gate_inp_shexp`, `output_norm`, `nextn.{enorm,hnorm,shared_head_norm}`) | — | — | F32 (router-gate BF16/F32) | ~0.75 MB |
| `blk.N.ssm_a`, `blk.N.ssm_dt.bias` | 30+30 | [32] | F32 | 7,680 |

Full type histogram (bytes): IQ2_XXS 5,398,069,248 (78 tensors) · IQ3_XXS 3,802,136,576 (37) · Q5_K 764,149,760 (180) · Q4_K 572,129,280 (2) · IQ4_XS 427,819,008 (3) · Q6_K 264,929,280 (76) · Q2_K 176,160,768 (2) · IQ2_S 171,966,464 (2) · Q3_K 115,343,360 (1) · F32 104,624,640 (368) · Q8_0 10,027,008 (2) · BF16 1,052,672 (2).

### Per-layer quantization mix (UD dynamic)

| Layers | gate/up experts | down experts |
|---|---|---|
| 0–33, 35–37 | IQ2_XXS | IQ3_XXS |
| 34, 38 | IQ2_XXS | IQ4_XS |
| 39 | IQ2_S | IQ4_XS |
| 40 (NextN) | Q2_K | Q3_K |

Consequences for later phases (facts, not optimizations): the target's expert tensor mix is **not uniform IQ2_XXS** — the down projections are mostly IQ3_XXS, and five layers deviate. Any per-byte or per-kernel analysis must use the per-layer table above, not a single-type assumption. Block geometry: IQ2_XXS = 66 B / 256 weights; IQ3_XXS = 98 B / 256; IQ4_XS = 136 B / 256; Q2_K = 84 B / 256; Q3_K = 110 B / 256 (type table at `c/ggml_quants.h:99-135`, baseline).

## 4. Layer topology

- Blocks 0–39: pattern [linear, linear, linear, full] × 10 — 30 DeltaNet/GLA layers, 10 full-attention layers.
- Block 40: NextN/MTP draft layer (full attention + its own MoE + `eh_proj`, `enorm`, `hnorm`, `shared_head_norm`).
- Linear-layer QKV is fused: `attn_qkv` [2048, 8192] = 2048 (Q: 16 heads × 128) + 2048 (K: 16 × 128) + 4096 (V: 32 × 128); `ssm.inner_size` 4096 = 32 V-heads × 128; `ssm_out` [4096, 2048] and `attn_gate` [2048, 4096] form the gated output projection.

## 5. Byte accounting (reconciles exactly)

| Component | Bytes | % of tensor data |
|---|---|---|
| Routed expert tensors, layers 0–39 | 9,799,991,296 | 83.0% |
| Block 40 (NextN layer, incl. its experts) | 322,557,952 | 2.7% |
| `token_embd` + `output` (Q4_K) | 572,129,280 | 4.8% |
| All other dense tensors | 1,144,783,360 | 9.7% |
| **Tensor data total** | **11,808,408,064** | 100% |
| Header (KV + tensor table) | 10,991,392 | — |
| **File total** | **11,819,399,456** | — |

Cross-checks performed:
- Sum of per-tensor byte sizes = tensor data total (exact).
- GGUF-derived layers 0–39 expert bytes (9,799,991,296) **equal** Colibri's own loader analysis `expert_bytes` in `.coli_analysis.json` (signature `v14|config:1912:...|...gguf:11819399456:...`) — independent agreement between two artifacts.
- Per-expert typical bytes 942,080 (gate 270,336 + up 270,336 IQ2_XXS + down 401,408 IQ3_XXS) matches `.coli_analysis.json` `typical_expert_bytes`.
- `.coli_analysis.json` `per_cap_bytes` 38,281,216 = per-expert sum across layers 0–39; × 256 = `expert_bytes`. Consistent.

## 6. Sidecar and cache state observed on this host (facts, not behavior)

- `.colibri/` sidecar: `gguf.json` (link mode), `config.json`, `tokenizer*.json`, `.coli_analysis.json` (v14 signature, mtime 2026-11-08).
- `.colibri/.promptcache/`: 8 `pfx_*.bin` files, 2,879,649,172 bytes total (mtimes 2026-12-11 and 2026-12-21). Pre-existing prefix-cache artifacts; contents not parsed in this assignment. Relevant to Direction 11 / U9 as evidence that prefix caching has been active on this host.

## 7. Explicitly unavailable information

- Tensor data contents (weights) — header-only inspection; no tensor bytes read.
- Route/expert-selection distributions — require execution or existing traces (none inspected here).
- Runtime expert-cache residency/eviction/prefetch behavior — execution or traces.
- Actual KV/recurrent-state footprint at specific contexts — derivable only from engine source + config, not from the model file.
- Whether the NextN draft layer changes routing distributions — historical C25 evidence only.
- Full tokenizer merge table and chat template contents (present; sampled only; not needed for the atlas).

Nothing in this inventory was measured by executing the model. All numbers derive from the file header, sidecar metadata, and arithmetic on them.
