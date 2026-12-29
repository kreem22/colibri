# CPRP-01-F — Computational Atlas

**Revision pin:** all line numbers and symbols verified at `68e944f86502584ec38ea9ff20386ee6ae6fa440` (worktree `/Users/creemac/colibri/cprp-01-foundation`, `git rev-parse HEAD` confirmed).
**Method:** read-only source inspection. No execution, no inference, no Metal dispatch. Facts below are source facts; measured claims are quoted from historical records and labelled as such.
**Review-Status:** PENDING

Companion documents: [model inventory](model-inventory.md) · [memory/state atlas](memory-state-atlas.md) · [evidence registry](evidence-registry.md) · [coverage matrix](coverage-matrix.md) · [observation capabilities](observation-capabilities.md)

## 0. Canonical target execution profile

The canonical IQ2 profile (handover `docs/sessions/COLIBRI_SESSION_HANDOVER.md:483`) is: Qwen3.6-35B-A3B UD-IQ2_XXS GGUF, port 8001, `OMP_NUM_THREADS=6`, `COLI_TIMERS=1`, MTP off, prompt cache and speculative prompt lookup per experiment. This atlas describes the **active path for that profile on the M4 host**: CPU-only (no CUDA/Vulkan tier), Metal IQ2 expert path **off** (`COLI_METAL_IQ2_XXS` unset → `q36_iq2_metal_enabled()` returns 0, `c/qwen36.c:840-848`), zero-copy GGUF experts **on** (`Q36_GQ_ZC` unset → default 1, `c/qwen36.c:5380-5384`).

Engine entry: `step_ex_control` (`c/qwen36.c:12999`) handles both prefill (S>1, chunked) and decode (S=1); `step` (`c/qwen36.c:13227`) is the single-stream decode wrapper; `q36_step_rows` (multiplexed, `c/qwen36.c:~13290`) serves `KV_SLOTS>1`. Phase signal: `q36_prefill_active()` = `g_q36_prefill_timing != NULL` (`c/qwen36.c:11219`).

## 1. Layer loop

`layers_forward_control` (`c/qwen36.c:12393`), called via `layers_forward_range` (`c/qwen36.c:12492`):

Per layer `i` (0..39 main; block 40 is the NextN/MTP draft layer, loaded by `c/qwen36_mtp.h`):

1. `rmsnorm_row` with `l->in_ln` → `nrm` (`c/qwen36.c:12407`)
2. Sublayer dispatch (`c/qwen36.c:12412-12431`):
   - `c->is_attn[i]` → `attention()` (full attention; 10 main layers: 3,7,11,15,19,23,27,31,35,39)
   - `c->lfm3` → `shortconv()` (LFM3 arch only; **not** the target)
   - else → `deltanet()` (30 main layers)
3. Optional post norms (`muse`/`lfm3` branches; target uses neither), residual `q36_residual(x, tmp, l->ra_a, l->ra_b, ...)`
4. **Prefetch hooks**: `pilot_prefetch(m, i+1, x, S)` when `g_pilot >= 1 && S <= 8` (`c/qwen36.c:12439-12440`); `i+2` at `g_pilot >= 2` (`12478-12479`); `i+3` at `g_pilot >= 3` (`12480-12481`)
5. `rmsnorm_row` with `l->post_ln`, then `moe()` (`c/qwen36.c:12465`)
6. Post-FFN norms, residual `q36_residual(x, tmp, l->rf_a, l->rf_b, ...)`

Typed-camera envelopes (C30E CCTV) wrap each boundary when observing (`q36_cctv_layer_enter/op_enter/moe_enter`, compile-time `C30E_CCTV_ENABLED`).

## 2. Embedding

`q36_embed_row` (`c/qwen36.c:12602`): GGUF mode keeps `token_embd` rows in file type (target: Q4_K, 286,064,640 B) and decodes each row on demand via `gq_dequant_row` × `.scale` (`embed_gq`/`embed_type`/`embed_rb`/`embed_gs`, `c/qwen36.c:12612-12615`). No embedding matmul; per-token row decode.

## 3. Full attention (`attention`, `c/qwen36.c:6846`)

Shape facts (target): H=16 Q heads, KV=2 (GQA 8:1), head_dim=256, partial rotary dim 64 (sections [11,11,10,0]), theta 1e7.

1. **Projections** (`6864-6866`): `qtd_batch` (device-tier VRAM handles; inactive on canonical CPU profile) else `matmul_d` for q/k/v. Q output carries a per-head gate split (query ‖ gate) when `qdim > hd` (`6858`); for the target full-attention layers `attn_q` is [2048, 8192] = 16 heads × (256 query + 256 gate).
2. **Q/K norms + RoPE** (`6883-6906`): `rmsnorm_row` per head (`l->qn`, `l->kn`), then `rope_head_partial` (mrope/lfm3/nope variants exist for other archs).
3. **KV write** (`6907-6922`): FP16 rounding via `kv16_round` when `q36_kv16()` (default; `Q36_KV=f32` switches to FP32, `c/qwen36.c:2455-2457`), then `q36_kv_put` per (row, kv-head) at absolute position. Sliding-window ring path exists (`kv_ring`) for window layers — not the target.
4. **Score/context dispatch** (four mutually exclusive paths):
   - **C15 Accelerate SGEMM prefill** (`6934-6944`): condition `q36_attn_sgemm() && !multiplexed && !rowwise-verify && !ring && !window && !sinks && hd==kvd && S>1`. **Default ON** (adopted 2026-11-15 per source comment; `Q36_ATTN_SGEMM=0` restores scalar). NOT bit-exact by design — tolerance contract (historical gate: rel 1.8e-05 scores / 2.4e-06 ctx; historical adoption sweep: cold TTFT −37..−48% at 16K/24K). Runs serially inside Accelerate's own thread pool; ledger books engine-side wall only (`XPRE_ATTN_SGEMM`).
   - **Row-blocked prefill** (`6945-7013`): `Q36_ATTN_ROWBLOCK=N` (default 0/off, `c/qwen36.c:2479-2487`), N query rows per cache pass, bit-exact by construction, OpenMP.
   - **C29 GQA decode tile** (`7014-7049`): `S==1 && Q36_ATTN_GQA_TILE=2` (default off; only tile 2 eligible per C29, `c/qwen36.c:2498-2503`), bit-exact, 8 independent tasks (2 KV heads × 4 tiles).
   - **Reference loop** (`7050-7113`): per (head, row) OpenMP `collapse(2)`; decode default. Window/sinks/multiplexed rows keep this path.
5. **Output** (`7114-7148`): optional per-head output RMS norm (muse), gate application `ctx * sigmoid(gate)` (target: gate present), output projection `matmul_d(out, ag, &l->o, S, H*hd, D)` or tier handle.

Scratch: `q/k/vv/query/gate/ctx/ag` falloc per call; decode score rows from shared `m->attn_sc` (per-thread).

## 4. DeltaNet / gated linear attention (`deltanet`, `c/qwen36.c:10749`)

Shape facts (target): vh=32 value heads, vk=16 key heads (rep=2), kdim=vdim=128, conv kernel 4, conv_dim=8192 (=2·16·128 + 32·128), inner value_dim=4096, state S[h]=[128,128] FP32 per head.

1. **Projections** (`10766-10786`): `dn_qkv` [2048→8192] and `dn_z` [2048→4096] via `matmul_d` (or `qt_dnproj_matmul_batch` device path — inactive on canonical profile); `dn_b`, `dn_a` [2048→32] always CPU `matmul`. Block size `dnproj_batch_rows` (32 MiB bound, ≤256 rows, `c/qwen36.c:10735-10740`).
2. **GPU decode path** (`10792-10815`): `S==1 && m->dn_dev && qt_dn_gpu_ready(layer)` — gates on CPU, rest in one device chain; host state canonical, `dn_gpu_push/pull` hand-over (`10687-10706`). **Inactive on canonical profile** (`Q36_DN_GPU=1` required, `dn_gpu_env_on` `c/qwen36.c:10712-10717`).
3. **CPU prefill block path** (`10822-10905`): rows>1, non-multiplexed: conv by channel (OpenMP, SiLU, ring carry `DN_conv[layer]` [conv_dim, 3]), then per value head recurrence with state in one core's cache: decay `S *= exp(g)`, `kv = kᵀS`, `delta = (v − kv)·beta`, `S += k⊗delta`, `out = qᵀS`, per-head gated RMS norm × SiLU(z). Bit-identical to per-row path by construction (comment `10817-10821`).
4. **CPU per-row decode path** (`10906-11010`): serial conv (~33k FLOP, no fork), q/k repeat_interleave (head h takes key head h/rep — HF semantics, `10930-10937`), per-head L2 norm (q scaled 1/√kdim), OpenMP-parallel recurrence over 32 heads (ledger `XDEC_DN_REC` / `XVERIFY_DN_REC` / `XPRE_DN_REC`), snapshot rows for speculative rollback (`11008-11010`, `q36_spec_rollback`).
5. **Gates**: `beta = sigmoid(b)`, `g = −exp(A_log)·softplus(a + dt_bias)` (or direct variant `g_ssm_a_direct`), `egh = exp(g)` (`10800-10804`, `10912-10915`).
6. **Output projection**: `dn_out` [4096→2048] via `matmul_d` (tail of function, `~11010-11060`).

State: `m->DN_rec[layer]` (32×128×128 FP32 = 2 MiB/layer) and `m->DN_conv[layer]` (8192×3 FP32 = 96 KiB/layer); per-conversation copies in `Q36Seq` (`c/qwen36.c:2035-2043`, alloc `13258-13280`).

## 5. MoE routing (`moe_ex`, `c/qwen36.c:10308`)

1. Router logits: `matmul_d(logits, x, &l->gate, S, D, E)` — `ffn_gate_inp` [2048, 256] BF16/F32 in file; int8-converted trunk regime applies (see §8).
2. `router_probs` (softmax); optional momentum EMA blend `m->pilot_smooth` (SMOOTH env, default 0.3, `c/qwen36.c:5963-5965`) for prefetch only.
3. Group-limited top-k (n_group/topk_group; target config has no grouping → all experts eligible, `10462-10480`).
4. Selection: `route_select` (CACHE_ROUTE lever, `g_cache_route`) or plain argmax top-K with optional router bias `selb` (`10482-10500`). Non-finite-logit degradation: slot's own index, weight 0 (`10502-10516`).
5. HF renormalization of top-k weights (unconditional, `10530-10532`).
6. Frequency counting `m->freq` (hot-pin warmup), `m->seen` (resident collecting), C30E route capture/traces (`C30E_ROUTER_TRACE`, `ROUTE_DEBUG`).

## 6. Routed expert execution

### 6.1 Tier dispatch (`moe_ex`, `c/qwen36.c:10347-10353`)

| Path | Condition | Target status |
|---|---|---|
| `use_gq` | `g_gguf && !vkt_ready() && !qt_rows` | **ACTIVE** (GGUF experts, no device tier) |
| `use_qq` | qpack container active | inactive |
| `use_qt` | CUDA tier rows | inactive (no CUDA build path on target) |
| `use_vk` | Vulkan tier ready | inactive |
| `use_xf` | xf16 format mode | inactive |
| scalar fallback | else (`matmul_qe/matmul_qd` + `slot_ensure_int8`) | inactive for target |

Shared expert: `qwen_shared_experts_cpu` (`c/qwen36.c:7160-7215`) for CPU paths — batched across prompt rows (`QWEN_SHARED_BATCH`, 32 MiB activation bound), SiLU(gate)·up, optional `sh_gate` sigmoid scaling, added ungated to output.

### 6.2 `moe_gq_run` (`c/qwen36.c:9890`) — prefill, verify, and S=1 fallback

- S==1: probes `moe_gq_decode` first (`9896-9901`, ledger `XDEC_MOE_WHOLE`); `GQ_NODECODE=1` skips the probe.
- S>1: counting-sort tokens by expert (`cnt/tok/wt`, `9917-9927`), per-expert group loop (`9996+`):
  - `expert_hold` per expert (ledger `XPRE_MOE_HOLD`/`XVERIFY_MOE_HOLD`), C32 econ observation hooks, C31 cooperative-pair experiment hooks (`COLI_C31_DRY`, default canonical off).
  - Rows gathered into `X` scratch; gate/up: `gq_act_set(&act, X, n, D)` (int8 activation quantization, `ggml_quants.h:1370`) then `gq_matmul2_act` (fused pair) or Metal attempt `q36_iq2_xxs_metal_try2_batch` (off on target) → CPU `gq_matmul2_act` (`ggml_quants.h:3354`); fallback `gq_matmul` per matrix.
  - SiLU gate, per-expert scales `gx->sg/su` if present (target file has none — `.scale` factors NULL per inventory).
  - Down: `gq_matmul(Y, G, slot, gx->hd, n, I, D)` (`ggml_quants.h:3255` `gq_matmul_act` dispatch).
  - Accumulate `out[token] += w · Y` in token order.
- Prefill expert matmul share: historical C26 diagnostic — 85.7% of MoE time (handover:583).

### 6.3 `moe_gq_decode` (`c/qwen36.c:7742`) — S=1 fast path

Eligibility (`7744`): `cache[layer].cap >= K && K <= 64 && gq_int_ok(hg,D) && gq_int_ok(hu,D) && gq_int_ok(hd,I)`; row grouping `u`: 16 if interleaved (target: no — no R16 interleave occurs on ARM builds, see §6.4), else 8 if `I%8==0 && D%8==0 && gq_f8_ok` for all three types. **R1 (F01) correction: on the ARM/M4 target `gq_f8_ok()` returns 0** — `GQ_F8_ON` is defined only under `#if defined(__AVX2__) && defined(__FMA__) && defined(__F16C__)` (`ggml_quants.h:2832-2833`, x86-only; the surrounding comment's throughput figures are i5-13500/Zen 4 measurements) — so the u=8 `gq_rows_f8` grouping is **not compiled and not reachable on the target**. The active target grouping is **u=1**: `gq_rows_u` executes its per-row loop → one `gq_row_all` call per output row (the ARM fused grid dot, §6.4). The u=8 path exists only in x86-64-v3 builds.

Flow:
1. Hold all K experts (`expert_hold` × n, ledger `XDEC_MOE_HOLD`); verify slot identity unchanged (`7766-7773`).
2. Shared static scratch `GU/H/Y` (cap = max(2I, D)·64) + int8 scratch `AQ8/HQ8` (`7779-7789`).
3. C10b int8 path (`Q36_EXP_I8`): per-expert int8 copies (`q36_slot_i8`, `7721-7739`) + `dense_act_i8` + `dot_i8i8` — **opt-in, not canonical**.
4. Default: `gq_act_set(pax, x, 1, D)` — activation quantized **once**, shared by all K experts' gate/up (`7812`).
5. Metal gate/up attempt (`metal_gu` requires `hg==hu==IQ2_XXS` + registered zero-copy experts; **off on target**) → CPU OpenMP over `n·2·gI` row groups (gI = I/u = 512 on target) → `gq_rows_u` (`7710-7718`): on the target **u=1 → one `gq_row_all` per output row** → ARM NEON fused grid dot (`7836-7852`, ledger `XDEC_MOE_GU`). (`gq_rows_f8` is the u=8 x86-only alternative — not compiled on ARM.)
6. SiLU + per-expert scales (`7855-7862`).
7. Down: `gq_act_set(pah, H, n, I)` — all n experts' hidden rows quantized in one call (`7924`); CPU OpenMP over `n·gD` rows → `gq_rows_u` per row (`7960-7975`, ledger `XDEC_MOE_DOWN`). Metal down structurally ineligible for this checkpoint (down is IQ3_XXS/IQ4_XS/Q3_K, never IQ2 — recorded as fallback reason `Q36_IQ2_FB_DOWN`, `7918-7920`).
8. Accumulation in **expert-id order** (insertion sort, `7985-7993`) — "same sums, same bits" as the general path.

### 6.4 Kernel layer (`c/ggml_quants.h`) — R1 (F01) architecture audit

**Build-flag architecture map (verified predicates):**

| Feature | Guard | Availability on ARM/M4 target |
|---|---|---|
| `GQ_F8_ON` (`gq_rows_f8`, `gq_f8_ok`) | `__AVX2__ && __FMA__ && __F16C__` (`2832-2833`) | **NO — x86-64-v3 only** |
| `GQ_R16_ON` (R16 interleaved kernels) | `GQ_VNNI512 \|\| GQ_R16_AVX2` (`2810-2812`); `GQ_VNNI512` = AVX-512 F/BW/VL/VNNI/VBMI + FMA (`38-40`) | **NO — x86 only** |
| `GQ_TILE16_BIAS` (tile16 prompt path) | VNNI512 branch (`2534`) or AVX2 branch (`2789`) | **NO — x86 only** |
| ARM fused grid dots + C18 decode-once | `__ARM_NEON && __aarch64__ && !__AVX2__` (`2057+`) | **YES — active target path** |
| `IDOT_R16` (int8 row interleave) | `__AVX2__` (`idot.h:1217-1218`) | **NO — x86 only** |
| idot int8 kernels | NEON `sdot`/i8mm `smmla` (`idot.h:64-67, 436+`) | **YES** — `neon` or `neon-i8mm` per build target features |
| `GQ_VNNI512` q2_0/row_512 dots | AVX-512 set (`38-40`) | NO — x86 only |

Kernel inventory (with corrected availability):

- `gq_act_set` (`1370`): int8 per-32-group quantization of activation rows (q int8[I], d f32[I/32], s i32[I/16], l4 lane sums) — architecture-independent. `gq_act_gather` (`1387`) copies rows for grouped MoE.
- `gq_row_all` (`2030`): one weight row × all activation rows. **ARM fused dispatch** (`2058-2100`, the active target path): `(IQ2_XXS|IQ3_XXS)` at any S, or `(IQ2_S|IQ3_S|Q4_K|Q5_K)` at S==1 with `gq_fuse()`, when `I%256==0`:
  - **C18 decode-once** (`Q36_EXPERT_DEC1`, default ON per handover:577; runtime gate `gq_dec1()` `1308`): S>1 XXS types, I≤16384 → decode the weight row once into stack scratch (`dw` int8[I], `ds` f32[I/32]), then dot every activation row; bits equal the fused kernel's. **This is the active prefill/verify expert kernel on the target** (via the `gq_matmul_act`/`gq_matmul2_act` per-row tails).
  - Fused grid dots: `gq_dot_arm_iq2_xxs` / `iq3_xxs` / `iq2_s` / `q4_k` / `q5_k` / `iq3_s` (`1994-1997` macro-generated, `gq_arm_sb_*` sub-block decoders). **Decode (S=1) target kernels: `gq_dot_arm_iq2_xxs` (gate/up, layers 0–38), `gq_dot_arm_iq3_xxs` (down, layers 0–33/35–37), `gq_dot_arm_iq2_s` (layer 39 gate/up, S==1 + `Q36_EXPERT_FUSE` default ON).**
  - **Generic ARM unpack path (R2 — explicit per-layer identification):** types outside the fused list fall through `gq_row_all`'s ARM branch past the Q8_0 case to `gq_unpack_row` + per-activation-row `gq_dot_i8` (thread-local scratch `gq_tw8/gq_tsw/gq_tmw`, `~2118-2126`). On the target this path serves:
    - **Layers 34, 38, 39 — down projections (IQ4_XS)** at every S: IQ4_XS is in neither fused group, so both decode (S=1) and prefill/verify (S>1) down matmuls take the generic unpack dot. (The `gq_dot_iq4_xs` SB256 kernel at `1628` is reachable only from the x86 dispatch tables — `gq_fdot_sb256`/`GQ_ROWS512` are AVX2-branch code.)
    - **Layer 39 — gate/up (IQ2_S) at S>1**: the fused IQ2_S kernel requires `a->S == 1`; prefill/verify rows take the generic unpack dot (decode S=1 keeps the fused kernel).
    - **Layer 40 (NextN) — Q2_K gate/up, Q3_K down**: generic unpack path (relevant only when MTP drafts are enabled; canonical profile keeps MTP off).
  - Historical C22/C24 numbers quoted in the source comment: generic unpack 13-18/23 GFLOPS vs fused 29.5/24.2 (C22) and 40-42/47-52 (C24, bit-exact) — **ARM measurements** (the S==1-only restriction for IQ2_S/IQ3_S/Q4_K/Q5_K comes from these results). The comment's "from S=4 the generic path rides gq_rows_f8" applies to x86 builds only; on ARM the S>1 generic path is the per-row unpack dot, and XXS types instead take C18 decode-once.
- `gq_rows_f8` (`3193`): 8 weight rows × 4 activation rows tiles — **x86-only** (`GQ_F8_ON`); not compiled on the target. (R1 correction: the original atlas presented this as the active decode grouping.)
- `gq_matmul_act` (`3255`): y = W·x on quantized activations. On ARM: R16 branch (`#ifdef GQ_R16_ON`) and f8 branch (`#ifdef GQ_F8_ON`) are both compiled out → **per-output-row tail loop over `gq_row_all`** (`~3345-3351`) → ARM fused dispatch / C18 decode-once.
- `gq_matmul2_act` (`3354`): fused gate+up pair over one activation block; same ARM tail behavior (per-row `gq_row_all` for y1 and y2).
- `gq_tile16_pack`/`gq_tile16_ok` (`3226-3253`): **x86-only** (`GQ_TILE16_BIAS` under VNNI512/AVX2 guards); the "46% of Flint's prompt" comment is an x86 measurement. Not compiled on the target.
- R16 interleaved forms (`137-155`): the type enum is architecture-independent, but **the R16 kernels (`GQ_R16_ON`) are x86-only** — on ARM, `q36_gq_held` (`qwen36.c:4414-4427`) returns the file's type unchanged (`#ifdef GQ_R16_ON` compiled out), so **no R16 interleave occurs at load time on the target**, for any type. (R1 correction: the original atlas implied Q36_ILV16 drives interleave on the target.)
- `gq_dot_q8_0` and the generic per-type dots: available on ARM (used for types outside the fused list, e.g. block 40's Q2_K/Q3_K when MTP is enabled).

## 7. Dense trunk (`matmul_d`, `c/qwen36.c:3570`)

Dispatch order:
1. **GGUF weights** (`w->gq`): Metal IQ2 attempt (`q36_iq2_xxs_metal_try`, off on target) → CPU `gq_matmul`; matrix scale `w->gs` applied after.
2. Vulkan dense (inactive).
3. f16 (`w->h`): `matmul_h`.
4. **int8/int4** (`w->q`/`w->q4`): `dense_idot_on()` → activation int8 (`dense_act_i8`) → `matmul_i4p_grouped_idot` (int4 planar) / `matmul_q_idot_r16` (interleaved int8, `IDOT_R16`) / `matmul_q_idot`; else `matmul_q_batch` (S>1, `dense_batch_on()`) or per-row `matmul_q`.
5. f32: `matmul`.

**Load-time representation changes** (`load_tq`, `c/qwen36.c:4605`) — R1 (F01) corrected for the ARM target:
- Dense GGUF matrices are read into `w->gq` (file type). **No R16 interleave occurs on ARM builds** (`q36_gq_held`'s interleave branch is inside `#ifdef GQ_R16_ON`, x86-only) — the matrix stays in its file type until the int8 conversion below. (The original atlas's "optionally R16-interleaved at load, Q36_ILV16 default on" applies to x86 builds only.)
- **C9/C10 int8 conversion (default ON for target)**: lm_head always; whole trunk unless `Q36_TRUNK_I8=0` (`4660-4697`): dequantize each row → per-row int8 scale amax/127 clamped ±127 → `w->q`/`w->sc`, file blocks freed. Source comment: "measured +30% on the M4" (historical); lm_head GEMV "~19 ms of a 21 ms row on Q4_K" (historical); head 286 MB Q4_K → 508 MB int8. **Requantization, not bit-copy** — outputs re-baselined once per source comment.
- `q36_trunk_q8_interleave` (`3684`): **compiled only under `#ifdef IDOT_R16` (x86-only, `idot.h:1217-1218`)** — not performed on the target; the trunk's int8 rows stay row-major and `matmul_q_idot_r16` is unavailable. (R1 correction: the original atlas presented the interleave as a target-path step.)
- `idot.h` (`c/idot.h`, included `c/qwen36.c:822`): integer dot kernels for the dense trunk (`COLI_DENSE_IDOT`, `COLI_DENSE_BITS`). **ARM paths exist and are active**: `IDOT_KERNEL` selects `"neon-i8mm"` (with `__ARM_FEATURE_MATMUL_INT8`) or `"neon"` (`idot.h:64-67`), with sdot/smmla tiled kernels (`436+`). Its K1c AMX path is Intel-x86-only (roadmap §2 confirms not an Apple implementation).
- `expert_ffn.h` (`c/expert_ffn.h`, included `c/qwen36.c:821`): planar int4 scalar fallback kernel + layer runner for container (non-GGUF) models; **not the target path** (archive README finding 1).

## 8. Output projection / logits

Final RMS norm (`m->final_norm`) → lm_head: `qt_lmhead_matmul` (device; inactive) else `matmul_d(logit, last, &m->lm_head, S, D, vocab)` (`c/qwen36.c:~13350`, `13210-13215` in `q36_step_rows`). lm_head = `output.weight` Q4_K [2048, 248320], int8-converted at load (C9, `4655-4697`), untied from embedding. `q36_logits_out` post-processes (temperature/top-k/p sampling config).

## 9. Speculative decoding (MTP + prompt lookup)

- **MTP head** (`c/qwen36_mtp.h`, included `c/qwen36.c:12550`): GGUF-native — block 40 IS the MTP layer (`blk.40.*` gated-attention + MoE layer, `blk.40.nextn.*` = eh_proj [4096,2048] Q8_0, enorm/hnorm/shared_head_norm). Pairs backbone h_p (post-final-norm) with embed(token p+1) through fc(cat(norms)), one gated full-attention/MoE decoder layer, shared lm_head. Own KV cache (`Kc/Vc`). `Q36_MTP=0` off (canonical profile: MTP off). `Q36_MTP_ZC=1` maps expert slab zero-copy. Draft vocab options `Q36_MTP_VOCAB`/`Q36_MTP_VOCAB_IDS`. Historical C25: negative on IQ2 (11.28 off vs 9.70 on tok/s despite 92.4% acceptance — handover:582).
- **Speculation scaffolding**: `g_q36_rowwise` (verify rows take decode-step bits, `c/qwen36.c:102`), `Q36_SPEC_ROWS=8`/`Q36_SPEC_SNAPS=7` (`100-101`), snapshot/rollback for DeltaNet state (`m->snap_rows`, `snap_conv`, `q36_spec_rollback`), verify ledger regions `XVERIFY_*`.
- **Prompt lookup**: separate mechanism (handover:483); not detailed here — flagged for CPRP-01 teams via observation inventory.

## 10. Environment flag inventory (dispatch-relevant)

| Flag | Default | Effect (source anchor) |
|---|---|---|
| `COLI_METAL_IQ2_XXS` | unset → off | Metal IQ2 expert/dense path enable (`qwen36.c:840-848`) |
| `COLI_METAL_IQ2_ZC_REG` | unset → off | Register zero-copy gate/up ranges for Metal (`5438+`) |
| `Q36_GQ_ZC` | unset → **on** | Zero-copy mmap experts; OS page cache is the expert cache (`5380-5384`) |
| `Q36_ZC_VERBOSE` | off | Print mapping (`5404`) |
| `Q36_ILV16` | on (x86 builds) | R16 interleave of held types — **no effect on ARM builds** (`GQ_R16_ON`/`IDOT_R16` are x86-only; `4414-4427`, `3683`) |
| `Q36_TRUNK_I8` | on | Dense trunk GGUF→int8 conversion (`4660`) |
| `COLI_DENSE_IDOT` / `COLI_DENSE_BITS` | build-dependent | int8 idot regime for dense (`idot.h`) |
| `Q36_EXP_I8` | off | C10b expert int8 idot path (`7721+`) |
| `Q36_EXPERT_DEC1` | on (C18) | Decode-once grid dots (`ggml_quants.h:2072+`) |
| `Q36_EXPERT_FUSE` | on (C23/C24) | Fused S=1 Q4_K/Q5_K (handover:581) |
| `Q36_ATTN_SGEMM` | **on** (C15) | Accelerate prefill attention (`2524-2530`) |
| `Q36_ATTN_ROWBLOCK` | 0 (off) | Row-blocked prefill attention (`2479`) |
| `Q36_ATTN_GQA_TILE` | 0 (off) | C29 GQA decode tile, only 2 eligible (`2498`) |
| `Q36_KV` | f16 | KV cache element type (`2455`) |
| `QWEN_SHARED_BATCH` | auto | Shared-expert row batching cap (`7160`) |
| `GQ_NODECODE` | off | Skip decode-kernel probe (`9894`) |
| `Q36_DN_GPU` | off | DeltaNet GPU chain (`10712`) |
| `Q36_MTP` / `Q36_MTP_ZC` / `Q36_MTP_VOCAB*` | off | MTP drafts (`qwen36_mtp.h`) |
| `COLI_C31_DRY` / `COLI_C31_PAIR_POLICY` | 0 / prefix | C31 cooperative-pair experiment (`7996+`, `9940+`) |
| `COLI_TIMERS` / `Q36_EXEC_PROFILE` | off | M-PROF phase timers / exec ledger (`2300+`, `800+`) |
| `SMOOTH` | 0.3 | Pilot momentum EMA (`5963`) |
| `CONF_LIMIT` | 0.92 | Pilot confidence candidate cap (`5970`) |
| `WARMUP` | 5 | Hot-pin warmup tokens (`5960`) |
| `COLIBRI_RESIDENT` | 0 | Resident-expert collection mode (`5966`) |
| `QT_PREFILL_REPLAN` | off | CUDA tier prefill replan (`6423`) |
| `ROUTE_DEBUG` / `C30E_ROUTER_TRACE` / `C30E_ROUTE_TRACE` | off | Route traces (`10518+`, `7755+`) |
| `C30E_PREFILL_CAPTURE` / `C30E_*` | off | C30E capture/qualification (`12450+`) |
| `OMP_NUM_THREADS` | 6 (canonical) | Worker count; not proof of core residency (handover:483) |

## 11. Active-path assumptions for the canonical target (explicit)

1. CPU-only: no CUDA/Vulkan tier (`use_gq` branch), no Metal IQ2 (env off), no DeltaNet GPU (`Q36_DN_GPU` off).
2. Experts: zero-copy mmap reads (`Q36_GQ_ZC` default on); slots hold no weight bytes for non-interleaved types (`slot_ensure_allocated`, `6031-6046`); OS page cache is the de-facto expert cache.
3. Expert held types = file types (IQ2_XXS gate/up, IQ3_XXS down for most layers). **No R16 interleave occurs on ARM builds at all** (`GQ_R16_ON` x86-only) — R1 correction.
4. Dense trunk: int8 per-row-scale conversion at load (C9/C10 default), **ARM NEON idot kernels** (`neon`/`neon-i8mm`); no R16/q8 interleave on ARM (`IDOT_R16` x86-only) — R1 correction; lm_head int8.
5. Attention: C15 SGEMM prefill default ON (tolerance contract, not bit-exact); scalar reference decode; KV FP16 default.
6. MoE decode: `moe_gq_decode` with **u=1 per-row `gq_row_all` → ARM fused grid dots** (`gq_dot_arm_iq2_xxs`/`iq3_xxs`/`iq2_s`); `gq_rows_f8`/u=8 is x86-only and unreachable — R1 correction. Activation quantized once per expert call set; accumulation in expert-id order. Prefill/verify: per-row `gq_row_all` → **C18 decode-once** for XXS types (S>1, `Q36_EXPERT_DEC1` default ON).
7. MTP off; prompt lookup per experiment config.
8. OpenMP 6 workers (canonical); P/E-core placement not controlled by the engine (historical C30a: worker topology descriptive only).

Anything not listed here is either inactive on the canonical profile or arch-specific (Muse Spark, LFM3, image/vision paths, CUDA/Vulkan chains) and is marked as such in the source.
