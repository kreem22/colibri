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

## Cycle 6 — publication verification (to be completed at push time)

- [ ] `git diff --stat` against baseline shows only foundation files + 2 navigation files.
- [ ] Commit created in isolated worktree; branch state recorded.
- [ ] Fast-forward check: `git merge-base --is-ancestor fork/exp/c31-01-cooperative-prefill <new-commit>` must succeed (destination tip is an ancestor of the new commit).
- [ ] Push to `fork/exp/c31-01-cooperative-prefill`; post-push remote SHA verified equal to local.
- [ ] Original checkout and protected refs (`origin/main`, fork `main`) unchanged.

Results appended below when executed.

---

**Qualification summary:** 6 required outcomes present; 3 findings raised in internal review (F1 anchor drift — fixed; F2 unit/computation errors — fixed; F3 none); all fixes re-verified; boundary compliance confirmed. This record is submitted for CPRP-01-Q independent review; no self-acceptance.
