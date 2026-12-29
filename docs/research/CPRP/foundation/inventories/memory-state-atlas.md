# CPRP-01-F — Memory and State Atlas

**Revision pin:** all line numbers verified at `68e944f86502584ec38ea9ff20386ee6ae6fa440`.
**Method:** read-only source inspection; no execution. Byte figures marked (derived) are arithmetic from the model inventory and source constants, not measurements.
**Review-Status:** PENDING

Companion: [computational atlas](computational-atlas.md) · [model inventory](model-inventory.md)

## 1. Weight residency models

### 1.1 Routed experts — GGUF zero-copy (canonical target path)

- `gguf_zc_init` (`c/qwen36.c:5380`): one read-only `mmap` per GGUF shard (`compat_map_readonly`), `MADV_RANDOM` (scattered per-expert access; no readahead — "WILLNEED does the fetching", comment `5372-5373`). `Q36_GQ_ZC` unset → **default ON** (`5383`).
- A slot then points straight into the file's mapped bytes: `Slot.zcg/zcu/zcd` (`c/qwen36.c:1985`); `slot_ensure_allocated` (`6031-6046`) allocates **no buffer** when `g_zc > 0` and the layer is not interleaved (`gguf_expert_ilv` false — true for the target: IQ2_XXS/IQ3_XXS have no R16 form, `ggml_quants.h:141-155`). `gq_slot_W` answers with the mapped pointers.
- **Consequence (source fact):** "The OS page cache becomes the expert cache: an eviction drops only the slot's index, the file's pages stay" (`5368-5370`). Engine-level eviction ≠ physical page eviction.
- Copied path (`Q36_GQ_ZC=0`): `load_expert_merged` preads the expert's three matrices into `Slot.gqe` (per-slot buffer `gqe_max` = largest expert, `Model.gqe_max`); `q36_hybrid_promote` (`6560+`) can promote a pinned mmap expert to an owned RAM copy without holding the cache mutex.
- Per-expert byte sizes (derived from inventory): typical 942,080 B (IQ2_XXS gate 270,336 + up 270,336 + IQ3_XXS down 401,408); max 1,228,800 B (layers 34/38/39 with IQ4_XS/IQ2_S); `.coli_analysis.json` agrees (typical/max).

### 1.2 Expert cache identity, ownership, eviction

- Structures (`c/qwen36.c:1975-1995`): `Slot { eid, pinned, is_int4, g/u/d int8, g4/u4/d4 int4, pw planar, gqe GGUF copy, zcg/zcu/zcd zero-copy, t8 (Vulkan), gi8/ui8/di8 + rgi8/… (C10b), used (LRU clock), busy (hold count) }`; `LCache { slots, slot_by_expert[], n, cap }` per layer (`2000-2004`); `GqExp` per layer: tensor pointers g/u/d, file types tg/tu/td, per-expert strides eb_g/eb_u/eb_d, held types hg/hu/hd, packed/stride, per-expert `.scale` factors sg/su/sd (NULL for target file).
- Identity: `(layer, expert_id)`; `slot_by_expert` open index validated both sides in `slot_indexed` (`2205-2216`) — "stale bookkeeping can only become a cache miss, never a wrong-expert hit".
- Ownership/locking: global `g_pilot_mx` mutex around lookup/publish/evict; `slot_hold`/`slot_release` atomic busy counts (`2249-2255`) — a held slot is never evicted mid-compute; release-without-hold aborts.
- Eviction (`slot_victim`, `2257-2268`): least-recently-used (`used = ++m->clock`), skipping loading (`eid < 0`), busy, and pinned slots (pinned only as last resort, `allow_pinned`); Vulkan-tier-held experts go first (`vkt_ram_first`). Demand path waits (1 ms sleeps) when every slot is held/loading (`6500-6520`) — the old "steal slot mid-load" corruption fallback was deleted (comment `6502-6516`).
- Miss path (`expert_fetch_observed`, `6473-6543`): hit → clock update; queued (`is_queued`) → sleep+retry; miss → `cache_hide` → `load_expert_merged` (t_disk accumulated under lock) → `cache_publish` → pin per `is_pinned` table. Counters: `m->hits`, `m->miss`, `m->clock`, `m->t_disk`; per-(layer,expert) touch bitmap `m->ehit` (`6441-6471`, double-checked publish under mutex).
- Capacity resolution (`qwen36_cap_for_ram`, `6007-6021`): budget = RAM override or `resident_gb + avail_gb·0.88`; per-slot estimate `hidden·inter·(is_int4?1.5:3.0) + (2·inter+hidden)·4` bytes; `cap = room / slot_gb / layers`, clamped [1, n_experts]. "Auto" sentinel resolved in `model_init_range`; pure/testable (`2185-2197`). **R1 (F04) correction — historical caps ARE recorded:** the C32-01B live campaign (accepted historical evidence, `docs/experiments/evidence/C32-01B/live/`) records `cache=8/layer` for all four arms (A0/A1/B0/B1; identical banner in `C31-01B-R3/A,B` and `C31-02B/LAUNCH`) with the RAM plan log "0 expert cache slots/layer, below one token's route; starting at 8" — i.e. the budget derived 0–2 slots and the engine floored at 8. What remains unavailable is the cap under the *current* canonical profile (those runs used the campaign's own configuration: ctx=80000, pilot=0, OMP=6, MTP=0, KV_SLOTS=1, LOOKUP=1, PROMPT_CACHE=0).
- Hot pinning (`pin_hot_experts`, `6585-6640`): after `WARMUP` tokens (default 5, `5960`), pin top-frequency experts per layer (`is_pinned`, resident `pinned=1`); modes: fixed `hot_n`, dynamic (≥100 → fraction of layer total), hybrid (`Q36_HYBRID_GB` top routed GGUF experts copied into RAM per layer, C14 default OFF, `5950`, `2075`). Hybrid promote uses `q36_hybrid_promote` for mmap slots.
- Frequency counters `m->freq[layer][expert]` updated in routing (`10437-10440`, `10534-10537`); `m->seen` for resident-collecting mode (`COLIBRI_RESIDENT`).

### 1.3 Predictive prefetch (PILOT)

- `pilot_prefetch` (`13396`): called from the layer loop for layers i+1/i+2/i+3 when `g_pilot >= 1/2/3 && S <= 8` (`12439-12440`, `12478-12481`). Samples up to `g_wide`-scaled rows of the post-normed activation, runs the layer's router (`matmul_d` on int8 gate copy), optional EMA blend (`momentum_logits`, `SMOOTH` default 0.3), softmax, confidence-limited candidate set (`CONF_LIMIT` default 0.92, min topk, max topk·g_wide ≤ 128), sorted by expert id.
- Per candidate: resident → `tier_offer_slot` VRAM lookahead (non-GGUF only; "a GGUF's would write the slot's file rows unheld", `13452`); device-resident → skip; else queue `(layer, expert)` into `pilot_q` ring (4096 entries, atomic w/r) with `is_queued` flag; queue full → drop the prefetch.
- `pilot_worker` thread (`13383`) + `pilot_realload` (`13360-13381`): loads queued experts with the same victim rules but **never holds** and **drops the prefetch when no unpinned victim exists** (never steals a held slot). `is_queued` cleared per step (`13296-13299`).
- Profitability of this policy is **unqualified** (archive README finding 4: mechanism exists; benefit not established).

### 1.4 Dense trunk, embedding, lm_head residency

- Dense GGUF matrices: loaded to `w->gq` (file type). **R1 (F01): no R16 interleave occurs on ARM builds** — `q36_gq_held`'s interleave branch is inside `#ifdef GQ_R16_ON` (x86-only, `4414`), so `Q36_ILV16` has no effect on the target; the matrix stays in its file type until the int8 conversion. Then **converted to int8 per-row scales by default** (C9/C10, `4660-4697`; lm_head always, trunk unless `Q36_TRUNK_I8=0`); file blocks freed. Representation change = requantization (amax/127, clamp ±127), not bit-copy (source comment).
- int8 rows interleaved by 16 in place (`q36_trunk_q8_interleave`, `3684`; `Q36_ILV16`) for `matmul_q_idot_r16`: **compiled only under `#ifdef IDOT_R16` (x86-only, `idot.h:1217-1218`)** — not performed on the target; the trunk uses per-row `matmul_q_idot` with the NEON int8 kernels (`neon`/`neon-i8mm`). (R1 correction.)
- Embedding: `token_embd` kept in file type Q4_K (`embed_gq`, `embed_type`, `embed_rb`, `embed_gs`); per-row decode on demand (`q36_embed_row`, `12602`). Alternative regimes: f16 table (`COLI_DENSE_BITS=16`), native checkpoint rows (`embed_native`), f32 copy — inactive for target GGUF path.
- lm_head: `output.weight` Q4_K → int8 (C9): 286,064,640 B Q4_K → 508 MB int8 (derived from comment `4655-4658`; comment's "286 MB out, 508 MB in" is historical measurement context, the byte figures are arithmetic).
- DeltaNet dense weights (`dn_qkv`, `dn_z` QW; `dn_b/a/conv/dtbias/alog/norm` float; `dn_out` QW): loaded per `load_tq`/`load_norm_n` rules — same int8 conversion regime applies to QW matrices (dn_qkv/dn_z are Q5_K-class in file → int8-converted by default).
- Norms: F32 vectors (`in_ln`, `post_ln`, `q_norm`, `k_norm`, `ssm_norm`, `final_norm`, …).

### 1.5 MTP head state (`c/qwen36_mtp.h`)

- GGUF-native head = block 40: `eh_proj` Q8_0 [4096,2048], enorm/hnorm/shared_head_norm F32, own gated attention + routed experts (`dmoe=1`: `slab_g/u/d` one tensor each, file types stg/stu/std, eb_g/u/d strides, esg/esu/esd scales; `Q36_MTP_ZC=1` maps zero-copy, else copied slab ~130 MB per comment `156-170`), or dense FFN (`dmoe=2`).
- Own KV cache `Kc/Vc` [KV][stride][hd] at `q36_kv_es()`; draft bookkeeping `len/has_pend/pend/last/done_pos/done_tok`; counters `rows/drafts/kv_rows/ms/kv_ms`.
- Adaptive draft vocabulary (`Q36_MTP_VOCAB`, `draft_vocab.h`), `voc_gen/voc_reuse`.

## 2. KV cache (full-attention layers)

- Allocation (`ensure_kv`, `14209-14280`): per full-attn layer `K[i]`, `V[i]` = `kv_heads × rows × k_head_dim × es` bytes; `es` = 2 (FP16, default `q36_kv16`, `2455-2457`) or 4 (`Q36_KV=f32`). Row stride = `kv_cap` (allocation's capacity, not current length — reuse reads rows an earlier turn wrote, `14211-14217`).
- Growth: copies rows (per-head memcpy), 1.5× steps, min 1024, granularity 256, capped at `qwen36_max_ctx()`; sliding-window layers use a fixed ring (`q36_kv_rows`, `ring_pos`) — target has no window layers.
- Per-conversation KV: `Q36Seq { K[], V[], DN_rec[], DN_conv[], kv_len, kvp, mpos, rope_delta, ring_pos }` (`2035-2043`); `q36_seq_alloc/free` (`13258-13287`); `KV_SLOTS>1` serve multiplexing swaps conversation state (`q36_seq_swap`).
- Write path: `q36_kv_put` (kv16_pack FP16 rounding or memcpy) at absolute position (`6917-6922`); read path: `q36_kv_dot`/`q36_kv_axpy` (kv16_dot_lanes FP16 or f32 lanes).
- Derived footprint at full 262,144 context (arithmetic, not measurement): 10 layers × 2 KV heads × 262,144 × 256 × 2 B × 2 (K+V) = 5,368,709,120 B = **5.0 GiB FP16** (10.0 GiB FP32). At 66,000 positions: 1,351,680,000 B = **1.26 GiB FP16** — this derived figure coincides with the roadmap's historical "roughly 1.26 GiB at ~66K context" (Direction 06 text); the historical figure's exact position count is not recorded there, so treat the coincidence as consistent, not as provenance. **Both are derived, not measured.**
- Prefix record: `kv_prefix` (`c/kv_prefix.h`): `fed[]` token ids the state was built from, `len`, `cap`, `tainted` flag; invariant "fed[0..len-1] are exactly the token ids the current state was built from"; reuse = skip reset and prefill only the divergent tail; no snapshot/rewind; tainted states never reused. Disk prompt cache: `COLI_PROMPT_CACHE_GB`/`COLI_PROMPT_CACHE_MAX` budgets (`13857`, `13896`), `q36_pcache_ok()` (`15612`), C20 adopted for `KV_SLOTS=2` CPU (handover:579).
- **On-disk evidence (this host):** `.colibri/.promptcache/` holds 8 `pfx_*.bin` files, 2,879,649,172 B total (mtimes 2026-12-11/21) — prefix caching has been active; contents not parsed.

## 3. Recurrent state (DeltaNet layers)

- `m->DN_rec[layer]`: per value head S[h] = [kdim 128, vdim 128] FP32 = 64 KiB; × 32 heads = **2 MiB/layer**; × 30 layers = **60 MiB** (derived). `m->DN_conv[layer]`: [conv_dim 8192, convk−1=3] FP32 = 96 KiB/layer; × 30 = 2.8 MiB (derived).
- Persistence: carried across `step()` calls (prefill chunk → decode tokens); zeroed per new request (`q36_pin_state_free` region, `13470+` comment).
- Per-conversation copies in `Q36Seq` (`calloc` at alloc); multiplexed rows read each conversation's state (`10907`).
- GPU hand-over (inactive on target): `dn_dev_fresh` / `dn_host_stale` per layer; host arrays canonical; `dn_gpu_push/pull/invalidate` (`10687-10710`).
- Speculative rollback: verify rows snapshot state (`m->snap_rows`, `snap_conv[s][layer]`, `11008-11010`, shortconv `10744-10746`); `q36_spec_rollback` restores on rejection.

## 4. Scratch lifetimes (per-call vs persistent)

| Scratch | Lifetime | Anchor |
|---|---|---|
| Attention `q/k/vv/query/gate/ctx/ag` | per `attention()` call (falloc/free) | `6859-6869`, `7148` |
| Attention decode score rows `m->attn_sc` | persistent per-thread, sized `kv_cap` | `7035` |
| Row-blocked prefill `scb` | per call (rbn × threads × kv_cap) | `6962` |
| DeltaNet `qkvz/qkvb/zb/bb/ab/outrb/beta/gg/conv_out/q/k/outv/kv/delta` | per `deltanet()` call | `10766-10779` |
| DeltaNet prefill `conv_all` | per block (rows × conv_dim) | `10823` |
| MoE decode `GU/H/Y/AQ8/HQ8` | **static shared** (cap = max(2I,D)·64 = 131,072 floats + int8), grown on demand, never freed per call | `7779-7789` |
| MoE run `X/G/U/Y/AQ/HQ/AS`, `cnt/tok/wt/fill` | per `moe_gq_run` call (nmax = max tokens per expert) | `9929-9937` |
| `gq_act` buffers (q/d/s/l4) | per-act-struct, grown on demand (`gq_act_set`), freed by `gq_act_free`; decode path uses two statics `ax_s/ah_s` | `ggml_quants.h:1370-1385`, `7777` |
| Thread-local unpack buffers `gq_tw8/gq_tsw/gq_tmw` | `__thread`, grown on demand, kept | `ggml_quants.h:1404-1414` |
| C18 decode-once `dw/ds` | stack, bounded (I ≤ 16384 → 2 KB int8 + 256 scales) | `ggml_quants.h:2074-2076` |
| C10b int8 slot copies `gi8/ui8/di8` + `rgi8/…` | per-slot, allocated on first use (`q36_slot_i8`), cached by `i8_eid` | `7721-7739` |
| MTP `pend/last` rows | persistent head state | `qwen36_mtp.h:36-38` |
| Pilot queue `pilot_q[4096]`, `is_queued` | persistent | `13430-13445`, `5968` |

## 5. Representation changes (mapped vs copied vs converted)

1. **Experts (target):** mapped, file types, no copy (`Q36_GQ_ZC` default on; **no R16 interleave occurs on ARM builds at all** — `GQ_R16_ON` is x86-only, R1 F01). Copied regime exists (`Q36_GQ_ZC=0`) and hybrid promote (`Q36_HYBRID_GB`, C14 default OFF).
2. **Dense trunk + lm_head:** copied at load (GGUF bytes), then **converted to int8** (C9/C10 default) — file-type blocks freed. **R1 (F01): no R16 interleave on ARM builds** (`GQ_R16_ON`/`IDOT_R16` x86-only; `Q36_ILV16` has no effect on the target). `COLI_DENSE_IDOT=0`/`Q36_TRUNK_I8=0` keeps file blocks.
3. **KV cache:** FP16 rounding at write (`kv16_round`) — representation change from FP32 activations; `Q36_KV=f32` keeps FP32.
4. **Activations:** int8 quantization per call set (`gq_act_set`: per-32 group codes + scales + lane sums); C10b expert int8 (opt-in).
5. **Embedding:** file type Q4_K, decoded per row (no conversion regime for target).
6. **MTP slab:** copied or zero-copy mapped (`Q36_MTP_ZC`).

## 6. Accounting cross-checks (derived, exact — R1 F03 mutually exclusive)

- File 11,819,399,456 B = header 10,991,392 + tensor data 11,808,408,064 (gap-free, tail 0 — inventory §5).
- Mutually exclusive components (R1, F03): experts layers 0–39 = 9,799,991,296 B (83.0%) + experts block 40 = 291,504,128 B + dense block 40 = 31,053,824 B + embed/output = 572,129,280 B + dense layers 0–39 = 1,113,729,536 B → **sum exactly 11,808,408,064** (verified by `tools/verify_foundation_r1.py`). The previously published table double-counted block 40's dense tensors (31,053,824 B).
- Routed experts layers 0–39 equal `.coli_analysis.json` `expert_bytes` exactly; per-expert typical 942,080 B; per-layer typical 257.9 MiB (linear) / 252.1 MiB (full-attn).
- Full residency of all 10,240 experts (layers 0–39) would be 9.80 GB — exceeds the 16 GiB host's practical budget alongside KV/state/dense. **Historical caps ARE recorded (R1, F04):** C32-01B live evidence records `cache=8/layer` (all arms; RAM plan "0 expert cache slots/layer … starting at 8"), with A1 observer data showing **0 hits / 824 misses / 824 loads** across 824 observed selected-pair accesses at that cap. The cap under the *current* canonical profile remains unrecorded.
- DeltaNet state 60 MiB + conv rings 2.8 MiB (FP32, derived).
- KV at 262,144 ctx: 5.0 GiB FP16 (derived); at 66,000 positions: 1.26 GiB FP16 (derived). C32-01B banner records KV float16, 0.02 GiB at 1024 positions for its configuration (historical).

## 7. Explicitly unavailable (this atlas)

- Expert cache capacity, hit/miss rates and stall times under the *current* canonical profile — the C32-01B live evidence (R1, F04: cache=8/layer, 0 hits / 824 misses / 824 loads across 824 observed accesses) covers its own campaign configuration (ctx=80000, pilot=0, experimental engine build) only; current-profile behavior requires a new qualified run.
- OS page-cache behavior under the zero-copy regime (resident set, eviction pressure) — kernel-level, not observable from source.
- Real route distributions, prefix hit rates, reuse distances — workload-dependent.
- Thermal/sustained-clock effects; P/E-core placement (engine does not control affinity; C30a descriptive only).
