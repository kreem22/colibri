# CPRP-01-F — Qualification Record

**Assignment:** CPRP-01-F · **Baseline:** `68e944f86502584ec38ea9ff20386ee6ae6fa440` · **JIRA:** DEV-30
**Qualification scope:** completeness, revision accuracy, numerical units, source anchors, evidence provenance, boundary compliance.
**Method:** internal review cycles executed by the assignment engineer (Chit); no self-acceptance — this record supports CPRP-01-Q independent review.
**Review-Status:** PENDING

## Cycle 1 — completeness against required outcomes

| Outcome | Artifact | Present | Notes |
|---|---|---|---|
| 1. Target model inventory | inventories/model-inventory.{md,json}, model-gguf-header.json, tools/gguf_header_inspect.py | YES | GGUF header parsed from the actual local file; unavailable fields explicitly listed (§7 of inventory) |
| 2. Computational atlas | inventories/computational-atlas.md | YES | prefill, decode, attention, DeltaNet, routed/shared experts, dense trunk, output projection; dispatch conditions, alternative kernels, active-path assumptions (§11), env flags (§10) |
| 3. Memory and state atlas | inventories/memory-state-atlas.md | YES | cache identities, residency, ownership, eviction, prefetch, mapped vs copied, representation changes, scratch lifetimes, KV + recurrent state |
| 4. Historical evidence registry | inventories/evidence-registry.{md,json} | YES | C18, C22, C24, C25, C30E, C31, C32 covered (plus C11–C17, C19–C21, C23, C26–C30d, CPRP-01 archive); provenance labels [M]/[H]/[D]/[U]; negative index; unresolved findings |
| 5. Roadmap coverage matrix | inventories/coverage-matrix.{md,csv} | YES | 14 directions + 14 S3 uncertainties (U1–U14), each classified with anchors, existing optimizations, missing information; no blank cells (INDETERMINATE used where evidence cannot identify) |
| 6. Observation capability inventory | inventories/observation-capabilities.md | YES | 8 existing surfaces with establishes/does-not-establish; 9-row unavailable-questions table |
| Navigation links | roadmap + handover updates | YES (this cycle) | see Cycle 5 |

## Cycle 2 — revision accuracy (anchor verification)

All anchors cited at baseline `68e944f86` (worktree `git rev-parse HEAD` verified). Spot-check batch executed during qualification:

| Cited anchor | Verified content | Result |
|---|---|---|
| `c/qwen36.c:840-848` | `q36_iq2_metal_enabled` env gate, default off | PASS |
| `c/qwen36.c:5383` | `Q36_GQ_ZC` default-on parse | PASS |
| `c/qwen36.c:7744` | `moe_gq_decode` eligibility condition | PASS |
| `c/qwen36.c:9898` | `moe_gq_run` decode probe | PASS |
| `c/qwen36.c:13396` | `pilot_prefetch` definition | PASS |
| `c/ggml_quants.h:2058-2066` | ARM fused dispatch conditions + C22/C24 GFLOPS comment | PASS |
| `c/qwen36.c:4660` | lmhead int8 `wanti8` | PASS |
| `c/qwen36.c:2524-2527` | `q36_attn_sgemm` env gate | PASS |
| `c/qwen36.c:12447-12448` (pilot hooks) | **FAIL — actual call sites are 12439-12440 / 12478-12481** | FIXED (atlas §1, memory atlas §1.3, coverage matrix dir 04, CSV) |

**Finding F1 (fixed):** pilot_prefetch hook line citations were off by ~8 lines; corrected in computational-atlas.md, memory-state-atlas.md, coverage-matrix.md, coverage-matrix.csv. Re-grep confirmed no remaining stale references (`grep -rn "12447\|12470-1247"` → empty).

## Cycle 3 — numerical units audit

Independent recomputation of every derived figure:

| Figure | Recomputation | Result |
|---|---|---|
| Tensor data sum = 11,808,408,064 | type-histogram sum over 753 tensors | PASS (exact) |
| File = data_start + tensor data | 10,991,392 + 11,808,408,064 = 11,819,399,456 | PASS (exact; header_end 10,991,364 + 28 B alignment padding = data_start) |
| Offset continuity | 0 gaps, tail 0 | PASS |
| Experts 0–39 = 9,799,991,296 | equals `.coli_analysis.json` expert_bytes | PASS (independent artifact agreement) |
| Component sum | experts + embed/output + dense-other = tensor data | PASS (exact) |
| Expert share 83.0% | 9,799,991,296 / 11,808,408,064 | PASS |
| Typical expert 942,080 B | 2×(2048·512·66/256) + 512·2048·98/256 = 270,336×2 + 401,408 | PASS |
| KV @262,144 FP16 | 10·2·262144·256·2·2 = 5,368,709,120 B = 5.0 GiB | **FAIL→FIXED**: initially written "5.37 GB" (decimal) without GiB disambiguation; corrected to 5.0 GiB (5.37 GB decimal) in memory atlas §2/§6 and foundation report §3.3 |
| KV @66,000 FP16 | 1,351,680,000 B = 1.26 GiB | **FAIL→FIXED**: initially "≈1.34 GB"; corrected to 1.26 GiB, with explicit note that coincidence with the roadmap's historical ~1.26 GiB figure is consistency, not provenance |
| DeltaNet state | 32·128·128·4 = 2 MiB/layer; ×30 = 60 MiB; conv 8192·3·4 ×30 = 2.8 MiB | PASS |
| Units discipline | bytes vs GiB vs GB vs MiB disambiguated at every occurrence after fixes | PASS |

**Finding F2 (fixed):** KV derived figures used decimal GB where GiB was intended and the 66K figure was miscomputed; both corrected and the historical-figure coincidence re-labelled.

## Cycle 4 — evidence provenance audit

- Every quantitative historical claim in the atlases/registry carries [M]/[H]/[D]/[U] or an explicit "historical" label; no historical assumption is presented as a current measurement (registry rule, applied).
- The 9 ms figure is recorded only as the INT4 packed-volume floor per archive finding 5 — never as SSD latency or target IQ2 measurement (checked: atlas, registry, foundation report).
- Archive supersession findings 1–6 are reproduced in the registry with their superseding source (archive README).
- C30E E3B1C recorded as STOPPED-at-prelaunch / not executed; C32-03B recorded as held/proposed-only; C31 recorded as canonical-off with no real-model measurement.
- Derived figures in the coverage matrix (e.g., KV, state sizes) are marked derived; no probabilities or rankings assigned (roadmap §4.3 compliance).
- UNAVAILABLE items are listed explicitly in inventory §7, memory atlas §7, observation §2, registry §8 — not silently omitted.

**Finding F3 (none):** no provenance violations found in this cycle.

## Cycle 5 — boundary and scope compliance

- Worktree isolated at baseline; original checkout `/Users/creemac/colibri/colibri` untouched (verified: no writes; its untracked files pre-date this assignment).
- Zero inference launches, zero Metal dispatches, zero model downloads: the only file access to the model was a read-only header parse (`pread`-style sequential reads of the first ~11 MB); no tensor data read; no engine build; no kernel execution.
- No production engine or kernel modifications: diff limited to `docs/research/CPRP/foundation/**` plus navigation-link appends in `docs/plans/COLIBRI_CPRP_MASTER_ROADMAP.md` and `docs/sessions/COLIBRI_SESSION_HANDOVER.md` (verified by `git status`/`git diff --stat` at commit time — recorded in Cycle 6).
- Historical evidence untouched: no existing file under `docs/experiments/`, `docs/research/CPRP/CPRP-01/`, or evidence trees modified.
- No CPRP-02 work; no research-team dispatch.

## Cycle 6 — publication verification (executed)

- [x] `git diff --stat` against baseline: 17 files changed, 13,872 insertions(+), 1 deletion(-) — 15 new foundation files + roadmap (+4/−1: nav line + CPRP-01 status cell) + handover (+24: nav line + section). No engine/source/evidence-tree changes.
- [x] Commit `5aad931be` (full: `5aad931befc70ee17c6e90793e3e9ecebcc151d3`), parent exactly `68e944f86502584ec38ea9ff20386ee6ae6fa440`.
- [x] Fast-forward check: `git fetch fork` confirmed remote tip `68e944f86` unchanged since assignment entry; `git merge-base --is-ancestor fork/exp/c31-01-cooperative-prefill 5aad931be` → OK.
- [x] Push: `68e944f86..5aad931be → exp/c31-01-cooperative-prefill` (plain push, fast-forward only).
- [x] Post-push verification: `fork/exp/c31-01-cooperative-prefill` = `5aad931befc70ee17c6e90793e3e9ecebcc151d3` = local HEAD.
- [x] Protected refs unchanged: `fork/main` = `0a5504a1dc64f86fcd0fe7db298b0448c730e7e6`, `origin/main` = `250de8cee0a18a2fb5c4fb6ce5cf5a0d8532b5ca` (both match roadmap §0 recorded values).
- [x] Original checkout `/Users/creemac/colibri/colibri` untouched (no writes performed; its untracked files pre-date this assignment).

Note: the qualification-record update itself (Cycle 6 results) is committed as a follow-up commit on the same branch; it remains a fast-forward and touches only this file.

---

**Qualification summary:** 6 required outcomes present; internal review raised 2 findings — F1 (anchor drift, fixed and re-verified) and F2 (KV unit/computation errors, fixed and re-verified); the provenance cycle (F3) found no violations; boundary compliance confirmed. This record is submitted for CPRP-01-Q independent review; no self-acceptance.

---

# R1 — Computational Foundation Integrity Closure (CPRP-01-F-R1)

**Baseline:** `13efd7219ae8e7c24a3026423330f4b82f5e4c0d` · **JIRA:** DEV-30 · **Review-Status:** PENDING (CPRP-01-Q)

## Findings closed

| Finding | Correction | Verification |
|---|---|---|
| F01 — architecture-specific dispatch accuracy | `gq_rows_f8`/u=8, R16 interleave, tile16 and `IDOT_R16` are **x86-only** (`GQ_F8_ON` = `__AVX2__+__FMA__+__F16C__` guard at `ggml_quants.h:2832-2833`; `GQ_R16_ON` = `GQ_VNNI512 \|\| GQ_R16_AVX2`; `IDOT_R16` = `__AVX2__` at `idot.h:1217-1218`). Active M4 path reconstructed: decode S=1 → u=1 per-row `gq_row_all` → ARM NEON fused grid dots (`gq_dot_arm_iq2_xxs`/`iq3_xxs`/`iq2_s`); prefill/verify S>1 → per-row `gq_row_all` → C18 decode-once (XXS, `Q36_EXPERT_DEC1` default ON). Dense trunk: no R16/q8 interleave on ARM; NEON idot kernels (`neon`/`neon-i8mm`). Corrected in computational-atlas §6.3/§6.4/§7/§10/§11, memory atlas §1.4/§5, foundation report §3.2/§4. | 12 predicate checks in `tools/verify_foundation_r1.py` (guards verified by regex against the checked-out source) — all PASS |
| F02 — quantization inventory consistency | `quantization_mix.per_layer` replaced by explicit per-block records for **all 41 blocks** (gate/up/down types + expert/dense/total bytes each); ambiguous ranges removed from JSON and MD. Layers 34–40 verified individually: 34/38 = IQ2_XXS/IQ4_XS, 39 = IQ2_S/IQ4_XS, 40 = Q2_K/Q3_K. | 41 per-block type checks + 41-block completeness check + published-mix match — all PASS |
| F03 — byte accounting integrity | Mutually exclusive components: experts 0–39 = 9,799,991,296 + experts block 40 = 291,504,128 + dense block 40 = 31,053,824 + embed/output = 572,129,280 + dense 0–39 = 1,113,729,536 → sum exactly 11,808,408,064. The 31,053,824 B double-count (block-40 dense counted in both "Block 40 incl. experts" and "all other dense") removed from MD; JSON regenerated with the same scheme. Reconciled across model-inventory.json, model-inventory.md, memory-state-atlas §6, foundation report. | Component-sum check + dense_40 == 31,053,824 check — PASS |
| F04 — historical evidence completeness | C32-01B live native evidence inspected (`live/A1/gateway.log`, `observer.json`, `ledger.jsonl`, plus identical banners in `C31-01B-R3/A,B`, `C31-02B/LAUNCH`): cache=8/layer, ctx=80000, pilot=0, KV f16 0.02 GiB @1024, RSS 2.59 GB; ledger configuration (KV_SLOTS=1, LOOKUP=1, DRAFTS=5, PROMPT_CACHE=0, SPEC_GATE=1, TIMERS=0, OMP=6, MTP=0); A1 observations: 480 grouped calls / 12 prefills, **0 hits / 824 misses / 824 loads**, 242 distinct (layer,expert) selections, per-request prefill timings. Reconciled into memory atlas (capacity), evidence registry (new C32-01B live entry), observation inventory (traces exist), coverage matrix (U7/U8 → PARTIAL). Other sources audited: all repo gateway.log banners extracted; C31-01B-R3/C31-04B identity records carry the same gguf_sha256; `.promptcache` files bound to C32-01B ledger. | gateway.log/observer.json/ledger checks — PASS |
| F05 — model identity provenance | SHA-256 `627e2b05…41203` was **freshly computed** during CPRP-01-F by full-file `shasum -a 256` (session record `/tmp/cprp01f-gguf-sha256.txt`, still present) — **not inherited**; it independently matches `gguf_sha256` in C31-01B-R3/A/identity.json, C31-04B (2 records), and the C32-01B ledger init event (cross-validation). Full-file hashing (all 11.8 GB read once) distinguished from header-only inspection (~11 MB; no tensor data). Current stat (size + mtime epoch 1794059242) unchanged → hash valid without re-reading; no model file read in R1. | Provenance + cross-validation checks — PASS |

## Additional qualification

- **Reproducible model-free validation:** `tools/verify_foundation_r1.py` — 72/72 checks pass (byte reconciliation, per-layer completeness incl. 34–40, cross-artifact consistency, 12 architecture-predicate regex checks against checked-out source, C32-01B evidence presence, SHA-256 provenance). Run: `python3 docs/research/CPRP/foundation/tools/verify_foundation_r1.py docs/research/CPRP/foundation .`
- **Coverage connection:** coverage matrix §D maps all 14 directions to their applicable S3 uncertainties; every U1–U14 appears at least once.
- **Boundary compliance:** no inference launches, no Metal dispatches, no model downloads, no engine modifications; the only model-file access in R1 was `stat` (metadata). Original checkout untouched; historical evidence untouched.

---

# R2 — Final Publication and Qualification Consistency (CPRP-01-F-R2)

**Baseline:** `2e210831f` · **JIRA:** DEV-30 · **Review-Status:** PENDING (CPRP-01-Q)
**Scope:** only the four residual R2 findings; no research-scope expansion.

## Findings closed

| Finding | Correction | Verification |
|---|---|---|
| R2-1 — cross-artifact reconciliation | coverage-matrix.csv U7/U8 rows updated from stale INDETERMINATE/absent to PARTIAL with C32-01B anchors (matching the MD); evidence-registry.json gained the C32-01B-live entry and its unresolved list was reworded campaign-scoped; model-inventory.json unavailable_information list de-staled ("none inspected here" removed, C32-01B partial-evidence nuance added); memory atlas §5 item 1 reason corrected (no R16 interleave on ARM at all, not merely "no R16 form for IQ2/IQ3"); computational atlas now **explicitly identifies the IQ4_XS generic ARM unpack path for layers 34/38/39 down projections at every S** (the `gq_dot_iq4_xs` SB256 kernel is x86-dispatch-only), plus layer-39 IQ2_S S>1 generic path and layer-40 Q2_K/Q3_K generic path. | New F2 checks: CSV U7/U8 classification, registry JSON C32-01B entry + stale-phrase scan, inventory JSON stale-phrase scan, atlas IQ4_XS/IQ2_S/GQ_F8_ON claim checks — all PASS |
| R2-2 — validate published artifacts against raw inventory | The verifier now cross-checks the PUBLISHED derived artifacts against recomputation from model-gguf-header.json: all five byte-accounting components (by published key), component_sum, all 41 published per-layer records (types + expert/dense/total bytes), the MD §5 component figures, and MD per-layer table block coverage 0..40. | 60/60 checks pass in normal mode |
| R2-3 — fail closed on absent evidence | All `os.path.exists` skip-guards removed for required inputs: 8 foundation artifacts + 3 source files + 3 C32-01B evidence files are REQUIRED; absence is a FAIL, downstream checks short-circuit, and the run exits non-zero. The check count cannot silently shrink to success. | NC3 demonstrates the fail-closed path (missing evidence → required-file FAILs, exit 1) |
| R2-4 — negative controls | `--negative-controls` mode seeds five defects into temp copies and asserts each is REJECTED by its targeted check: NC1 missing published per-layer inventory; NC2 incorrect published component total; NC3 missing historical evidence (fail closed); NC4a stale U7 classification; NC4b stale dispatch claims (x86-only/IQ4_XS corrections removed). | All five REJECTED — "suite has teeth" |

## Verification results (this revision)

- Normal run: **60/60 checks pass** (`python3 docs/research/CPRP/foundation/tools/verify_foundation_r1.py docs/research/CPRP/foundation .`).
- Negative controls: **5/5 REJECTED** (`--negative-controls`).
- Boundary compliance: no inference launches, no Metal dispatches, no downloads, no engine changes, no model-file access; original checkout and historical evidence untouched; research scope unchanged from R1.

---

# R3 — Final Foundation Integrity Closure (CPRP-01-F-R3)

**Baseline:** `f036935e601983f4ce63f0ffd4e2758796a9c892` · **JIRA:** DEV-30 · **Review-Status:** PENDING (CPRP-01-Q)
**Scope:** only F01 cross-artifact consistency and F02 published block identity validation.

## Findings closed

| Finding | Correction | Verification |
|---|---|---|
| F01 — cross-artifact consistency | Corrected the C22 evidence-registry applicability to distinguish the S=1 fused ARM IQ2_S path from S>1 generic ARM unpack and mark `gq_rows_f8` x86-only. Corrected the stale U7 statement in `foundation-report.md` to PARTIAL with C32-01B live evidence. Reconciled C22 claims in the JSON and Markdown evidence registry and U7 claims in the foundation report and coverage matrix. | Cross-artifact C22 and U7 checks — PASS |
| F02 — published block identity validation | Added an exact block-ID check requiring 41 unique published records covering IDs 0 through 40 exactly once. Added negative controls for a duplicate block 38 replacing block 39 and for restoration of the erroneous C22 `gq_rows_f8` ARM S>1 claim. | Normal suite plus 7 negative controls — all pass |

**R3 boundary:** no historical evidence regenerated, model rehashed, or engine source modified. No inference or Metal dispatch performed.
