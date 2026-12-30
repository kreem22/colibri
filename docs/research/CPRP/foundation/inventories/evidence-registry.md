# CPRP-01-F — Historical Evidence Registry

**Revision pin:** `68e944f86502584ec38ea9ff20386ee6ae6fa440`.
**Provenance labels:** [M] measured on target-class host under stated config · [H] historical record quoted from handover/source comments (not re-measured here) · [D] derived arithmetic · [U] unresolved / unavailable.
**Rule applied:** no historical assumption is presented as a current measurement; superseded claims are listed with their supersession source.
**Review-Status:** PENDING

Primary authorities: canonical handover `docs/sessions/COLIBRI_SESSION_HANDOVER.md` (C-series table at lines 570–592; C32 sections at head), frozen predecessor plan at `501bf3ba` (linked from handover), evidence trees `docs/experiments/evidence/`, CPRP-01 archive `docs/research/CPRP/CPRP-01/` (with its independent-review findings that supersede parts of S1/S2/S3).

Machine-readable companion: [evidence-registry.json](evidence-registry.json)

## 1. Kernel / math programme (C11–C29)

### C11 — fused ARM IQ2/IQ3 kernels [M/H]
Recorded MoE block ~42.7 → ~28.4 ms; plain decode ~14.43–14.59 tok/s on the tested workload (handover:570). Early CPU/quant/cache programme; C3 mmap streaming with read-ahead/discard; C8 Metal investigation. Applicability: establishes the fused-kernel baseline the target still runs; per-phase verdicts delegated to original phased plans — do not invent missing bindings.

### C12 — stage timing instrumentation [M/H]
Cold/reuse workload matrix; long-context prefill superlinear, attention major long-context cost (handover:571). Pilot 1K/4K/12K/32K/64K **not interchangeable** with later optimized baseline; prefill drifts up to ~30%; paired/interleaved comparison essential. Applicability: measurement-methodology constraint for CPRP-02/03.

### C13 — exact prefix/state reuse [M/H]
Qualified for tested cases: disk restore, live reuse, divergence/reset/truncation, cross-process equality, bounded cache pruning, multiplexed live reuse; `COLI_PROMPT_CACHE_GB` (handover:572). Applicability: Direction 11 / U9 prior art — mechanism exists and was qualified for tested cases; real-workload hit rates remain [U].

### C14 — Q36_HYBRID_GB RAM copies + mmap cold experts [M/H]
Default OFF. Pressure experiment null/noise-limited; 0/2 GB under 5 GB co-tenant hog; 4 arms × 2, identical shas; no demonstrated steady-state TTFT win; decode variation ±40–95% across turns (handover:573). Applicability: hybrid promote path exists in source (memory atlas §1.1) but has no demonstrated win; do not adopt by default.

### C15 — attention prefill: row-block rejected, SGEMM adopted [M/H]
Row-blocked bit-exact but ~7.5% slower → rejected as default. Accelerate SGEMM prefill adopted by user 2026-11-15 (`Q36_ATTN_SGEMM=0` scalar rollback): 12K attention −76.8%, TTFT −34.7% initial A/B; 16K/24K attention −79–82%, TTFT −37–48% adoption sweep. **Not bit-exact by design** — tolerance contract (rel 1.8e-05 scores / 2.4e-06 ctx gate); one valid-continuation argmax flip at an agent-session turn; each build deterministic (handover:574; source `qwen36.c:2505-2523`). Applicability: **active default on target**; Direction 06/08 must treat prefill attention as tolerance-contract, and C27/C28 negatives do not touch it.

### C16/C21 — Q4_K_M / UD-IQ3_XXS comparisons [M/H]
Generic decode path caused slower decode; IQ3/Q4 individually corrected a Fibonacci example; single examples did not establish quality dominance; superseded by C23 (handover:575).

### C17 — dense 27B + Metal exploration [H]
Separate model/workload; not proof of 35B MoE benefit (handover:576).

### C18 — decode-once ARM grid dots [M/H]
Adopted default ON (`Q36_EXPERT_DEC1=0` rollback). 12/12 output hashes identical; MoE −33–49% (12K ~44.1% mean reduction); 12K TTFT −13.7/−24.0% (~19% mean); decode within drift. Gate was ≥20% MoE improvement; real-model A/B met it (handover:577). Source: `ggml_quants.h:2072-2100`. Applicability: **active on target**; the C18 decode-once path is part of the canonical decode kernel set (atlas §6.4).

### C19 — C18 Optima producer/consumer workforce [H]
Parked behind C15, ~0.1% lever in relevant prefill work; not adopted (handover:578).

### C20 — CPU disk prompt cache for KV_SLOTS=2 [M/H]
Adopted; `q36_pcache_ok()` lifts old mux restriction on CPU. 0.21–0.50 s disk restore vs ~100–110 s cold, matched outputs, no cross-slot contamination, corrupted payload falls back cold, ~12.9–13 tok/s aggregate restored decode; device chains remain gated (handover:579). Applicability: prefix-cache economics prior art (Direction 11); on-disk `.promptcache` artifacts exist on this host (memory atlas §2).

### C22 — fused S=1 IQ2_S/IQ3_S candidate [M/H]
Consult C22 detailed phased-plan entry for precise disposition/scope (handover:580). Source comment records fused-vs-generic GFLOPS: 29.5/24.2 vs 13-18/23 (C22) at S=1 only for IQ2_S/IQ3_S/Q4_K/Q5_K (`ggml_quants.h:2058-2066`). Applicability: target layer-39 gate/up is IQ2_S — the S=1 fused ARM path covers it; S>1 uses the generic ARM unpack + `gq_dot_i8` path. gq_rows_f8 is x86-only and is not the target ARM S>1 path.

### C23/C24 — graded evaluation + fused S=1 Q4_K/Q5_K [M/H]
`Q36_EXPERT_FUSE` default ON. User closed container decision 2026-11-18: IQ2_XXS. Tri-batch 21/25 each × three quants × two rounds; same-session decode ~10.3/8.9/6.6 tok/s; short TTFT 1/1.4/2.1×; disk 11.8/14.1/22.7 GB. Quality score did not separate tested quants; do not claim universal equality (handover:581). C24 fused kernels bit-exact, 40-42/47-52 GFLOPS (source comment). Applicability: **the target quant (IQ2_XXS) was the user's closed decision**; Q4_K/Q5_K fused kernels apply to dense trunk types, not experts.

### C25 — MTP negative on IQ2 [M/H]
11.28 tok/s OFF vs 9.70 ON (~14% slower) despite 92.4% acceptance / 1.92 tokens per forward; keep off. DeltaNet prefill stage profile complete: 10,924-token cold, total 344.2 s; DeltaNet 102.3 s (29.7%): input projections 56.0, conv 10.7, recurrence+norm 16.0, output 19.6 s. Projection candidate only, no kernel change (handover:582). Applicability: **high acceptance ≠ profitability** (roadmap prior-finding); MTP head exists in source (atlas §9) but canonical profile keeps it off; the DeltaNet prefill stage split is a historical profile on one workload, not a current measurement.

### C26 — IQ2 profile + microbench [M/H]
No new kernel justified. Cold ~10.9K TTFT 358–361 s; decode 7.34 tok/s at ~10.95K; MoE floor, rising attention. Prefill expert matmul 85.7% of MoE in diagnostic. Existing dispatch: S=1 fused, S≥4 decode-once wins vs always fused; Q3_K/Q2_K only in disabled MTP head for inspected containers; no ordinary-path Q3_K optimization (handover:583). Applicability: the 85.7% figure is a historical diagnostic share on one workload; Direction 01/07 screens must use it as [H] only.

### C27 — Accelerate SGEMV decode attention gate [M/H]
Negative at long context: parallel outer SGEMV recheck 12K/24K/49K 0.99/1.13/0.75× (VECLIB=1); short 4K win insufficient; per-token widening and persistent fp32 mirror rejected (handover:584). Applicability: decode attention SGEMV alternatives ruled out **in tested regime only**; C15 prefill SGEMM unaffected.

### C28 — handwritten NEON fp16 KV dot/AXPY [M/H]
Bit-exact, negative long-context performance: 0.96/0.87/0.93× at 12K/24K/49K; compiler already vectorizes (handover:585). Applicability: KV dot/axpy micro-optimization ruled out in tested regime; keep baseline.

### C29 — GQA locality tile-2 [M/H]
Microbench exact: 1.01/1.06/1.13× at 12K/24K/49K; serving A/B inconclusive (21.8K arms drifted thermally/systemically; exact shas, no performance verdict). `Q36_ATTN_GQA_TILE=2` opt-in only; default OFF (handover:586; source `2498-2503`). Applicability: decode attention tile exists but is not canonical; Direction 06 screens should note the inconclusive serving result.

## 2. Worker topology and instrumentation (C30a–C30d)

### C30a — worker topology baseline [M/H]
Auto/6/4/5 OMP descriptive only; one valid ordered arm per setting: prefill 282.416/227.987/278.019/261.752 s; decode 11.348/11.882/11.217/11.167 tok/s. Two invalid attempts retained (shared disk snapshot; repeat not live reuse); no change to canonical OMP=6 (handover:587). Applicability: canonical worker count is a convention, not a proven optimum; P/E-core placement uncontrolled [U].

### C30b — request-scoped exec profile [H]
Opt-in `Q36_EXEC_PROFILE=1`, per-region wall/team/workers/body/unassigned capacity; reverse-order rows without `exec_*` are not C30b evidence; no causal stall/utilization claims from unassigned capacity (handover:588). Source: 19 ledger regions (`qwen36.c:800+`), envelopes vs inner regions (C30d).

### C30c — task/dependency map [H]
Source-derived, investigation only; 70 independent-task catalogue entries; separates mathematically mandatory/data/shared-resource/implementation/barrier dependencies; verify width 1–6; timer attribution gaps; mmap expert holds ≠ physical residency (handover:589). Applicability: directly relevant to CPRP-02 critical-path modeling — use as starting inventory, re-verify at baseline.

### C30d — instrumentation/accounting corrected [M/H]
Runtime-qualified in historical r2 scope; no scheduler/allocation/kernel/numerical change (handover:590).

## 3. C30E — CPU+Metal CCTV observation programme [infrastructure]

Unified CPU + Metal CCTV; observation architecture and E1 capability qualification before production installation (handover:591; §§6–10 of handover). Components at baseline: `c/c30e_cctv_capture.{c,h}`, `c30e_cctv_observer.{c,h}`, `c30e_cctv_validator.{c,h}`, `c30e_e1_iq2_accounting.h`, `c30e_e1_iq2_gpu_trace.h`, `c30e_e1_iq2_result.h`, `c30e_e1_qual_capture.h`, `c30e_prefill_capture.h`; evidence tree `docs/experiments/evidence/C30E_*` (E1 cleanhost, E2 series incl. 2.1 shutdown/inflight-guard, 2.2B–2.2F identity/validator, 2.3C1 M0–M5B cache/accounting, 2.4B–2.4D footage decoder/export/serialization, 2.5/2.6 deterministic observer qualification, E3B0/B1 runtime execution gates, E3B1C four-arm prelaunch STOP).

Key recorded dispositions (handover §§6–10 + evidence dirs):
- E3B0R2 final execution safety closure (2026-12-19); E3B1A/B production observation adapter + controlled runtime observation; **E3B1C four-arm campaign stopped at prelaunch** (handover:7981-7991) — proposed campaign (A cpu-off, B cpu-on, C metal-off, D metal-on; one attempt per arm, four launches max, zero retries) **was not executed** (handover:7987).
- CPU/Metal continuity finding (handover:7887): `Q36_GQ_ZC` selects host zero-copy mmap expert; `COLI_METAL_IQ2_XXS`/`COLI_METAL_IQ2_ZC_REG` select Metal IQ2 request/registration; E3B0 had zeroed `Q36_GQ_ZC` for CPU arms (would have changed host memory profile); corrected CPU config keeps accepted common host profile (`Q36_GQ_ZC=1`, batch 1, fuse-GU 0) and disables only Metal IQ2 request/registration. **Compute participation still not inferred from flags** — positive CPU-path evidence and absence of unintended Metal execution remain unavailable.
- Applicability: the observation infrastructure is the primary existing capability for CPRP teams (see observation-capabilities.md); no real-model prefill/Metal-path/multithreaded-timing/observer-overhead qualification exists (roadmap §0 prior findings).

## 4. C31 — cooperative prefill experiments [infrastructure + negative/parked]

- **C31-01A** (handover `C31_01A_HANDOVER.md`): transient cooperative-pair experiment in `moe_gq_run` grouped loop only; prompt prefill only; first two nonempty expert groups; widths 8–16; IQ2_XXS gate/up + IQ3_XXS down; both experts resident and holdable; one transient helper (3+3 teams incl. callers); both bodies complete before canonical-order accumulation; helper never touches cache/routing/out. Switch `COLI_C31_DRY` unset/0 canonical byte-for-byte. 11 model-free scenarios × {ASan/UBSan, normal} all pass. **No real-model measurement, no performance claims** (C31-01B was the measurement step).
- **C31-01B/R-series, C31-02A, C31-03A/B/C**: handover files at repo root (`C31_01A_R1/R2_HANDOVER.md`, `C31-02A*_HANDOVER.md`, `C31-03A_WORKING.md`, `C31-03B_HANDOVER.md`, `C31-03C_WORKING.md`); research archive `Colibri-Research-Archive/C31-01A-R1/R2` (outside repo, historical).
- Roadmap prior finding: "The observed selected-pair policy is economically NO-GO within its tested scope and 1% direct-savings hurdle" (roadmap §0).
- Applicability: Directions 09/10 inherit these scopes; C31 code remains in the tree behind `COLI_C31_DRY` (canonical off) — atlas §6.2.

## 5. C32 — economic observation and cooperation screens [infrastructure + negative]

- **C32-01A/B** (profitability screen integrity closure; `C32_01A_R1_HANDOVER.md`, evidence `C32-01A-R5A`, `C32-01A-R5D-R2`, `C32-01B`): identity enforcement, observer-interference policy (≥1% shift blocks affirmative whole-prefill verdict), cache/statistical integrity; A1 measured range 540 / historical-scale 5,214/7,835 (handover:38).
- **C32-01B live native evidence (R1, F04 — previously overlooked in the original foundation):** `docs/experiments/evidence/C32-01B/live/` is accepted historical evidence of real target-model runs, not a constructed fixture. Contents established during this audit:
  - **Runtime configuration (every arm's `gateway.log`; identical banner also in `C31-01B-R3/A,B` and `C31-02B/LAUNCH`):** `cache=8/layer bits=4 ctx=80000 pilot=0 wide=1 hot=0 smooth=0.30 conf=0.92`; RAM plan "0 expert cache slots/layer, below one token's route; starting at 8"; KV float16 0.02 GiB at 1024 positions; RSS after load 2.59 GB; expert format "GGUF native ggml types".
  - **Campaign identity (`live/ledger.jsonl` init event):** `gguf_sha256` = `627e2b05…41203` (**independently matches the foundation's freshly computed hash**), `gguf_metadata_sha256`, engine_sha256, source_blob, workload_sha256, launch_order [A0,B0,B1,A1], repetitions 2, model_files + prompt_cache_files SHA-256 identities (the 8 on-disk `.promptcache` files are bound to this campaign), and configuration (`COLI_KV_SLOTS=1`, `COLI_LOOKUP=1`, `COLI_LOOKUP_DRAFTS=5`, `COLI_PROMPT_CACHE=0`, `COLI_SPEC_GATE=1`, `COLI_TIMERS=0`, `OMP_NUM_THREADS=6`, `Q36_MTP=0`).
  - **Cache and routing observations (A1 `observer.json`, 480 grouped calls over 12 prefill requests):** 824 observed selected-pair cache accesses — **0 hits, 824 misses, 824 loads** at cap=8/layer; 242 distinct (layer, expert) selections; per-call selected expert identities and widths (e.g. layer 1 → experts [56,58] widths [14,11]); per-request `prefill_moe_s` timings (e.g. 10.15/9.27/11.49/4.06/2.69 s across the five request identities, two repetitions); prefill wall min/median/max 3.37/14.25/21.67 s.
  - **Applicability:** target-model, target-host evidence under the campaign's configuration (experimental engine build, ctx=80000, pilot=0). It corrects the original foundation's "actual cap UNAVAILABLE / no run record in repo" claim and upgrades U7/U8 from evidence-absent to partially evidenced. Full per-token top-8 route distributions and current-canonical-profile behavior remain unavailable.
- **C32-02A-R5** (accepted economic evidence; `docs/experiments/evidence/C32-02A-R5/REPORT.md`; roadmap table): native evidence integrity and offline economics; independently accepted within its qualification scope; 54/54 test suite retained unchanged by later work.
- **C32-02B** (within-call cooperative coverage; `evidence/C32-02B/`): **NO-GO** for the observed selected-pair policy within tested scope and 1% direct-savings hurdle; broader cooperation **INDETERMINATE**; uniform-coverage sensitivities hypothetical in either direction (roadmap §0; handover:144-203).
- **C32-02B-R1** (architectural disposition + economic bound correction; `evidence/C32-02B-R1/`; review PENDING): strictly offline corrective research; schema `colibri-c32-02b-analysis-v2`; all 41 prior C32-02B analyses re-validated; 54/54 C32-02A suite passed unchanged; all seven accepted economics records re-verified (handover:84-141).
- **C32-03A-R1/R2** (native cost observer; `evidence/C32-03A-R2/`; review PENDING): observation infrastructure + integrity/capacity qualification; **110/110 C32-03A tests, 54/54 C32-02A, 50/50 C32-02B replayed**; all 57 current source anchors validate; all 33 historical C32-02B anchors replay via immutable-origin (handover:61-75). **Independently accepted within model-free qualification scope only**; real-model prefill, Metal path, multithreaded timing, observer overhead, cooperative profitability remain unqualified (roadmap §0). C32-03B campaign **on hold, proposed only, not executed** (roadmap §0, §6).
- Historical C32-02B standalone source-anchor tests fail on newer engine line numbers; immutable-origin replay vs separately mapped current-source anchors are distinct qualifications (roadmap §0). Applicability: CPRP teams must not rewrite historical manifests.

## 6. CPRP-01 exploratory archive (S1/S2/S3) [exploratory, partially superseded]

`docs/research/CPRP/CPRP-01/` (README + S1 assessment + S2 research report + S2 correction + S3 uncertainty report + SHA256SUMS). Status: exploratory inputs; independent review pending; **not formal CPRP-01 completion**. The archive README records six independent-review findings that supersede parts of S1/S2/S3:
1. `expert_ffn.h` scalar fallback does **not** establish the target IQ2_XXS execution uses it (actual dispatch: `moe_gq_decode`/`moe_gq_run` → native ARM fused kernels).
2. Native ARM IQ2/IQ3 fused kernels already exist (`gq_dot_arm_iq2_xxs`, `gq_dot_arm_iq3_xxs`, dispatch in `ggml_quants.h`) — S1/S2 "no native ARM path" claims superseded.
3. Shared activation preparation already exists in target decode (`moe_gq_decode` prepares `pax` with `gq_act_set`, shared for gate/up) — S2-correction "sharing absent" superseded.
4. Cross-layer predictive prefetch already exists (`pilot_prefetch` for later layers) — "absent cross-layer mechanism" claims superseded; profitability unqualified.
5. The historical **9 ms** figure in `expert_ffn.h` is the packed **INT4 byte-volume floor** in its documented context — not measured SSD latency, not a qualified target IQ2 measurement.
6. All subjective probability estimates in S1/S3 are exploratory, unqualified — not measured probabilities or acceptance decisions.

Applicability: S3's U1–U14 uncertainty register is the input to the coverage matrix; its evidence labels (B/H/E/?) are preserved; none of its proposals constitutes an authorized experiment.

## 7. Negative-result index (do-not-blindly-rerun)

| Result | Scope of negativity | Reopen condition |
|---|---|---|
| C14 hybrid RAM copies | no demonstrated steady-state TTFT win under pressure | new evidence of co-tenant pressure regime |
| C15 row-blocked attention | ~7.5% slower than scalar (bit-exact) | fundamentally different tiling |
| C19 Optima workforce | ~0.1% lever | new measured opportunity |
| C25 MTP on IQ2 | ~14% slower despite 92.4% acceptance | different drafter/verifier economics (U11) |
| C26 new IQ2 kernel | no advantage in tested shapes | distinct algorithm/regime |
| C27 SGEMV decode attention | 0.99/1.13/0.75× at 12K/24K/49K | different regime (not blind rerun) |
| C28 NEON fp16 KV dot | 0.96/0.87/0.93× long context | compiler already vectorizes |
| C29 GQA tile serving A/B | inconclusive (thermal drift) | controlled serving A/B |
| C32-02B selected-pair policy | NO-GO within scope + 1% hurdle | broader cooperation is INDETERMINATE, not closed |
| C31 cooperative pair | economically NO-GO in tested scope | C32-03B held proposal only |

## 8. Unresolved findings carried forward (registry view)

- [U] Actual per-run expert cache capacity / hit-miss / stall share on the target host (no run record in repo).
- [U] Real route distributions, prefix hit rates, reuse distances under actual capacity.
- [U] CPU/GPU/ANE contention, P/E-core placement, thermal sustainability.
- [U] M4 SME support in deployed toolchain; conversion costs.
- [U] IQ2 table feasibility / exact numerical behavior of T-MAC-style alternatives on this representation.
- [U] Speculative verification/state-rollback economics on the hybrid model (C25 negative is scoped).
- [U] Observer overhead and real-model prefill/Metal-path qualification for C32-03A infrastructure.
- [U] Whether C18/C22/C24 fused kernels are selected for every target shape (dispatch conditions mapped in atlas; per-shape selection not measured).

## 9. Provenance caveats

- All [M]/[H] figures above are historical, bound to their stated workload/config/revision; none is a CPRP measurement.
- The CPRP-01 archive's own attribution note: S1/S2/S3 were produced in a GitHub Copilot App session; actual model/provider per report not independently established — do not infer from session titles.
- External results (T-MAC, Hello SME!, MoE-Infinity, FusionML, Neutrino-2, etc.) are not target measurements; availability/licensing not requalified here.
- Frozen predecessor references: handover at `501bf3ba` and phased plan at `501bf3ba` (immutable links in roadmap §0).
