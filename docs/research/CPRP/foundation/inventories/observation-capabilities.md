# CPRP-01-F — Observation Capability Inventory

**Revision pin:** `68e944f86502584ec38ea9ff20386ee6ae6fa440`.
**Question answered:** what can existing profilers/observers establish, and what remains unavailable without new experiments?
**Review-Status:** PENDING

## 1. Existing observation surfaces (present at baseline)

### 1.1 M-PROF phase timers (`COLI_TIMERS=1`)

- Anchors: `c/qwen36.c:2288-2300` (`tm_on`, `g_tm_dec[6]`, `g_tm_pre[6]`), `tm_add` call sites throughout.
- Phase slots: `0=deltanet 1=attention 2=moe_total 3=shared 4=router 5=lm_head` (comment `2293`), separate decode/prefill accumulators, token counters.
- DeltaNet sub-stages: `g_dn_sub[4]` (proj, conv+split, l2n+rec, norm+out — decode) and `g_dn_pre_sub[4]` (proj, conv, state+norm, out_proj — prefill), `c/qwen36.c:2297-2298`.
- CUDA-tier phases `g_qt_iss/g_qt_cpu/g_qt_tak` (inactive on target); expert_ffn load-vs-compute `g_xf_load/g_xf_run` (inactive on target).
- **Establishes:** per-phase wall-clock shares per token/chunk on a real run. **Does not establish:** causal attribution, worker topology, cache/DRAM/SSD traffic, or anything without a live run. Canonical profile runs with `COLI_TIMERS=1` (handover:483), so historical phase shares exist in past records but are workload-bound (C12 drift caveat).

### 1.2 Request-scoped exec ledger (`Q36_EXEC_PROFILE=1`, C30b/C30d)

- Anchor: `c/qwen36.c:2301-2340` — 19 regions (`XPRE_ATTN, XDEC_ATTN, XVERIFY_ATTN, XPRE_ATTN_SGEMM, XPRE_DN_CONV, XPRE_DN_REC, XDEC_DN_REC, XVERIFY_DN_REC, XPRE_MOE, XDEC_MOE_GU, XDEC_MOE_DOWN, XDEC_MOE_MATMUL, XVERIFY_MOE, XVERIFY_MOE_WHOLE, XVERIFY_MOE_HOLD, XPRE_MOE_WHOLE, XPRE_MOE_HOLD, XDEC_MOE_WHOLE, XDEC_MOE_HOLD`), per-region `wall_ms, capacity_ms, body_ms, body[64], calls, team_min/max, used[64]`.
- Accounting rules (C30d comment `2306-2327`): envelopes vs inner regions — only envelopes sum into the wall ledger, never parent+child; SGEMM prefill booked as serial engine-side wall (Accelerate's pool is opaque); DeltaNet recurrence = one call per layer per row on per-row paths (30 layers × rows).
- **Establishes:** per-region wall/team/workers/body/unassigned capacity per request. **Does not establish:** causal stall or utilization claims from "unassigned capacity" (explicitly named as possibly barriers/scheduling/page-cache stalls/boundaries); CPU time; hardware counters.

### 1.3 C32-03A native cost observer (qualified, model-free)

- Anchors: `c/campaigns/c32_03a/` (`observer.py`, `native_records.py`, `offline_analysis.py`, `capacity_contract.json`, `structural_paths.json`, qualification tests); native producer in `c/qwen36.c` (`c32_econ_*`, `C32EconRecord`, capacity contract `C32_ECON_CALL_CAPACITY=512`, `C32_03A_GROUP_CAPACITY=32768`, `C32_03A_CAND_CAPACITY=32768`).
- Contract: single authoritative capacity contract binds native macros to consumer fields; `test_capacity_contract.py` rejects silent divergence; historical scale reference from accepted C32-01B live A1 observer.json (40 grouped calls/request; 5,214–7,835 nonempty groups; 73–283 structural candidates).
- Observer design rules: disabled by default; containment convention (parent.start ≤ child.start ≤ child.end ≤ parent.end); bounded records with explicit overflow; evidence ontology `measured/bounded/hypothetical/unknown` — hypothetical never acquires measured authority; never executes a model or dispatches work.
- **Establishes (within model-free qualification scope, accepted C32-03A-R2):** per-expert-group execution boundaries with identities and timing parent-child relations; structural cooperation candidate association; integrity/capacity behavior.
- **Does not establish:** real-model prefill behavior, Metal path, multithreaded timing, observer overhead, cooperative profitability (roadmap §0). C32-03B campaign on hold, proposed only.

### 1.4 C30E CCTV typed camera (compile-time `C30E_CCTV_ENABLED`)

- Anchors: `c/c30e_cctv_capture.{c,h}`, `c30e_cctv_observer.{c,h}`, `c30e_cctv_validator.{c,h}`; hooks in `c/qwen36.c` (`q36_cctv_layer_enter/leave`, `q36_cctv_op_enter/leave` for attention/DeltaNet, `q36_cctv_moe_enter/leave`, `q36_cctv_forward_enter/leave/cancel`, GPU window hooks `12144-12151`).
- E-series evidence: capability qualification (E1), integrity closures (E2.2B–F), footage decoder/export (E2.4B–D), deterministic observer qualification (E2.5/2.6), runtime execution gates (E3B0/B1). **E3B1C four-arm campaign stopped at prelaunch — not executed** (handover:7981-7991).
- **Establishes:** forward/layer/op/MoE envelopes with typed records when a qualified campaign runs; CPU/Metal execution surveillance architecture.
- **Does not establish:** compute participation from flags (handover:7887: positive CPU-path evidence and absence of unintended Metal execution remain unavailable); any real-model numbers (campaign not executed).

### 1.5 C30E E1 IQ2 accounting / GPU trace headers

- Anchors: `c/c30e_e1_iq2_accounting.h`, `c30e_e1_iq2_gpu_trace.h`, `c30e_e1_iq2_result.h`, `c30e_e1_qual_capture.h`, `c30e_prefill_capture.h`; E1 cleanhost qualification docs (`docs/experiments/C30E_E1_*`).
- In-engine counters: `g_q36_iq2_metal/fallback[phases]`, eligible/ineligible matrices, GPU-returned vs fallback-complete matrices, GU matrices read (`c/qwen36.c:115-129`); E1v2 per-phase consumed/discarded/completed/published/error/cpu counters (`192-208`).
- **Establishes:** IQ2 Metal-vs-CPU attempt/fallback accounting when the Metal path is enabled in a qualified build. **Does not establish:** target-profile numbers (Metal off by default; E3B1C not executed).

### 1.6 Route and cache telemetry

- Route traces: `C30E_ROUTER_TRACE` (per-token per-layer top-k ids+weights, `c/qwen36.c:10540-10552`), `C30E_ROUTE_TRACE` (decode path, `7755-7765`), `ROUTE_DEBUG` (last-token margin, `10518-10522`).
- Cache counters: `m->hits/miss/clock/t_disk`; `m->ehit[layer][expert]` touch bitmap (`6441-6471`); `m->freq` frequency table; `m->seen` resident-collecting; `is_pinned`/`is_queued` tables; CACHE_ROUTE/ROUTE_AGREE meters (`RouteStats`, `2006-2011`).
- Prefill capture: `C30E_PREFILL_CAPTURE`/`C30E_PREFILL_SELECT` (activations, routes, batch metadata at a selected row, `12450-12462`).
- Prefix reuse taxonomy: `prefix_reuse_source` ∈ {live_state, pin_snapshot, disk_snapshot, none}; `prefix_reuse_miss` ∈ {disabled, tainted_state, no_live_state, prompt_not_longer, divergent_prefix, state_not_reusable, ring_window_unavailable, logprobs_requires_full_prompt, no_matching_disk_snapshot} (`c/tools/serve_observer.py:36-43`).
- **Establishes:** when a run is instrumented: chosen experts/weights/margins, touch/frequency/pin/queue state, prefix-reuse outcomes. **R1 (F04) correction — target traces DO exist:** the C32-01B live campaign (`docs/experiments/evidence/C32-01B/live/`, accepted historical evidence) contains exactly this class of data for its configuration: A1 `observer.json` with 480 grouped calls / 12 prefill requests, per-call selected expert identities and widths (242 distinct (layer, expert) selections), and cache observations (0 hits / 824 misses / 824 loads at cap=8/layer). What remains unavailable: full per-token top-8 route distributions and current-canonical-profile traces.

### 1.7 serve_observer.py (passive session recorder)

- Anchor: `c/tools/serve_observer.py` (402 lines). Requires server launched with `COLI_LOG_TIMINGS=/path/server-timings.jsonl` + `COLI_TIMERS=1`.
- Records: `engine_ttft_s, request_to_engine_done_s, decode_tokens_per_sec, prompt_tokens, reused_prompt_tokens, prefill_s, prefill_deltanet_s, prefill_attention_s, prefill_moe_s, prefill_dn_*_s, prefill_moe_mm/act/hold_s, prefill_moe_experts/pairs/calls, decode_*_s` + host load.
- Privacy by construction: never reads prompts, completions, credentials, or request bodies.
- **Establishes:** request-level TTFT/decode-rate/phase shares + host load during real client sessions. **Does not establish:** kernel-level attribution; anything without a live server run.

### 1.8 IQ2 verbose / fallback-reason reporting

- Anchors: `q36_iq2_verbose_on` / `q36_iq2_verbose_report` (`c/qwen36.c:132-139, 628-664`), `q36_iq2_fb_report` (`751-764`), fallback reasons enum (`Q36_IQ2_FB_CALLS/TYPE/UNREG/DOWN`, `749`).
- **Establishes:** per-phase IQ2 Metal attempt/fallback counts and refusal reasons when enabled. **Does not establish:** target-profile data (default off).

## 2. What existing observers CANNOT establish without new experiments

| Question | Why unavailable | Cheapest future acquisition (proposal only, not authorized here) |
|---|---|---|
| Actual expert-cache capacity/hit-miss/stall share on this host | **R1 (F04): historical caps ARE recorded** — C32-01B live evidence: cache=8/layer, 0 hits / 824 misses / 824 loads (A1 observer.json, campaign configuration) | Current-canonical-profile run with `COLI_TIMERS=1` + ehit/hits/miss readout for present-day behavior |
| Real route distributions / prefetch precision-recall | Pair-level selections + cache observations exist (C32-01B A1, R1 F04); full per-token top-8 census and current-profile traces do not | Predictability analysis on existing C32-01B selections; bounded trace capture under existing C30E conventions for more |
| DRAM/SSD/cache traffic, true critical path | No hardware counters in engine; "unassigned capacity" is not a stall claim | Platform counter profiling (separately authorized; may serialize passes) |
| M4 SME availability/conversion cost | No SME code or toolchain probe in baseline | Toolchain/feature check (model-free) then synthetic kernel comparison (authorized later) |
| Metal path real-model behavior | Gate default off; E3B1C stopped at prelaunch | The held C32-03B/E3B1C-style campaign (owner authorization required) |
| Observer overhead | C32-03A qualified model-free only | Paired observer-on/off launches (C32-03B proposal shape) |
| Prefix hit rates on real agent workloads | Taxonomy + disk artifacts exist; workload analysis not done | Privacy-safe prefix-identity analysis (Direction 11 screen) |
| Thermal/sustained clocks, P/E placement | Engine does not control affinity; C30a descriptive only | Controlled host-condition runs |
| Speculative verify/rollback economics | C25 scoped negative; scaffolding mapped | C25 cost decomposition (source+logs) then matched experiment |

## 3. Usage constraints carried from history

1. Historical C32-02B standalone source-anchor tests fail on newer engine line numbers; immutable-origin replay vs current-source anchors are distinct qualifications (roadmap §0) — do not rewrite historical manifests.
2. C12: prefill drifts up to ~30%; paired/interleaved comparison essential; client first-output vs engine TTFT are separate metrics.
3. C30b: reverse-order rows without `exec_*` are not C30b evidence.
4. C30E: compute participation is never inferred from flags.
5. C32-03A ontology: `hypothetical` quantities never acquire `measured`/`bounded` authority.
6. All observation surfaces are opt-in except the always-on counters (hits/miss/clock/t_disk/ehit/freq), which are in-memory only and not persisted by the engine.
