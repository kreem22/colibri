# CPRP-01-F Working Document (process record)

**JIRA:** DEV-30 (Development Requests Project) — created 2026 assignment session; persists across compaction/restarts.
**Assignment:** CPRP-01-F — Common Computational Foundation
**Baseline:** `68e944f86502584ec38ea9ff20386ee6ae6fa440` (CPRP-01-S-ARCHIVE)
**Worktree:** `/Users/creemac/colibri/cprp-01-foundation` (detached HEAD at baseline)
**Destination:** `fork/exp/c31-01-cooperative-prefill` (verified fast-forward only)
**Review-Status:** PENDING

## Objective (unchanged)

Establish authoritative technical facts for upcoming independent CPRP research teams.
Six required outcomes: (1) target model inventory, (2) computational atlas,
(3) memory/state atlas, (4) historical evidence registry, (5) roadmap coverage matrix
(14 directions × 14 S3 uncertainties U1–U14), (6) observation capability inventory.
Deliverables under `docs/research/CPRP/foundation/`; navigation links added to master
roadmap and canonical handover. No optimizations, no inference, no Metal dispatches,
no downloads, no engine changes.

## Verified state

- [x] Baseline commit exists; is tip of `fork/exp/c31-01-cooperative-prefill`.
- [x] Original checkout `/Users/creemac/colibri/colibri` at `b0be7b9f2` with untracked work — DO NOT TOUCH.
- [x] Isolated worktree created at baseline (detached HEAD 68e944f86).
- [x] JIRA DEV-30 created (id 10035, project DEV, type Task).
- [x] Read: master roadmap (full), CPRP-01 archive README, S1 assessment, S3 uncertainty report (U1–U14).

## Reading still required

- [ ] S2 research report + S2 correction report (archive)
- [ ] Canonical handover `docs/sessions/COLIBRI_SESSION_HANDOVER.md` (8010 lines — strategic read)
- [ ] Source: `c/qwen36.c` dispatch paths (moe_gq_decode, moe_gq_run, gq_row_all, pilot_prefetch, expert_hold)
- [ ] Source: `c/ggml_quants.h` (ARM IQ2/IQ3 fused kernels), `c/expert_ffn.h`, `c/idot.h`
- [ ] Source: `c/backend_metal.mm`, `c/kv16.h`, `c/qwen36_mtp.h`, spec/draft paths
- [ ] Observation infra: `c/tools/serve_observer.py`, `c/campaigns/c32_03a/`, C30E CCTV components
- [ ] Evidence docs: C18, C22, C24, C25, C30E, C31, C32 (docs/experiments/, evidence/)
- [ ] Locate local GGUF model file(s); parse header metadata (model-free)

## Deliverable plan (docs/research/CPRP/foundation/)

- README.md — index/navigation
- foundation-report.md — consolidated narrative report
- inventories/model-inventory.{md,json} — GGUF metadata, tensors, byte accounting
- inventories/computational-atlas.md — revision-pinned source paths
- inventories/memory-state-atlas.md — caches, residency, scratch, KV, recurrent state
- inventories/evidence-registry.{md,json} — C18/C22/C24/C25/C30E/C31/C32 + others
- inventories/coverage-matrix.{md,csv} — 14 directions × 14 uncertainties
- inventories/observation-capabilities.md — profiler/observer inventory
- references/source-anchors.md — revision-pinned anchor table
- qualification/QUALIFICATION.md — internal review records, unit audit, provenance audit
- WORKING.md — this process record

## Progress log

- 2026 assignment session: setup complete; reference reading in progress.
- Cycle A: GGUF header parse (fixed u32→u64 dims per c/gguf.h baseline parser); SHA-256 identity; model inventory MD+JSON written; exact byte reconciliation (experts 0-39 = coli expert_bytes exactly).
- Cycle B: source reading complete (qwen36.c dispatch chain, ggml_quants.h kernels, expert cache, pilot, zero-copy, load_tq, ensure_kv, MTP, observation tooling, C-series evidence table).
- Cycle C: computational atlas, memory/state atlas, evidence registry MD+JSON, coverage matrix MD+CSV, observation capabilities, foundation report, README written.
- Cycle D (qualification): anchor spot-checks (F1: pilot hook lines 12447→12439-12481 FIXED), unit audit (F2: KV GiB/GB + 66K figure FIXED), provenance audit (F3: none), scope check pending commit.
- Cycle E: navigation links added to roadmap (§0 line + §5 CPRP-01 status) and handover (nav line + CPRP-01-F section). Commit + fast-forward publication next.

## Final state

All six required outcomes delivered under docs/research/CPRP/foundation/.
Publication: verified fast-forward to fork/exp/c31-01-cooperative-prefill (see qualification/QUALIFICATION.md Cycle 6 for recorded results).
Next allowed action: CPRP-01-Q independent architectural review. No CPRP-02, no team dispatch.

## Constraints reminder

Zero inference launches / Metal dispatches / model downloads / engine edits.
Preserve original checkout + historical evidence. Publish only via verified
fast-forward to fork/exp/c31-01-cooperative-prefill. Stop for independent review.
Do not begin CPRP-02 or dispatch teams.
## R1 tracking note (publication-time)

R1 published as `f879ababa` (verified fast-forward to fork/exp/c31-01-cooperative-prefill).
DEV-30 R1 completion comment and Confluence page updates were attempted at publication
time but the Atlassian MCP connection failed (all Jira/Confluence operations erroring;
reads and writes alike). Per governance this failure is recorded rather than silently
dropped: DEV-30 carries the CPRP-01-F completion + Confluence-link comments (10055,
10056) but NOT yet the R1 report; Confluence pages still show the pre-R1 content.
Both updates are pending connection recovery; the authoritative corrected content is
this git revision (f879ababa) and qualification/QUALIFICATION.md R1 section.

## R2 note

R2 closed the four residual findings: cross-artifact reconciliation (CSV U7/U8,
registry JSON, inventory JSON, IQ4_XS generic ARM path for layers 34/38/39),
published-artifact validation against the raw inventory, fail-closed required
evidence, and five negative controls (all REJECTED). Verifier: 60/60 normal,
5/5 negative controls rejected. DEV-30/Confluence sync retried at publication
time per assignment; pending status retained if Atlassian remains unavailable.

## R3 note

R3 closed F01 cross-artifact consistency and F02 exact published block identity.
C22 now distinguishes the S=1 fused ARM IQ2_S path from S>1 generic ARM unpack;
`gq_rows_f8` is explicitly x86-only. The foundation report U7 classification is
PARTIAL with C32-01B evidence. The verifier enforces exactly one record per block
0–40 and has 7 negative controls. Normal: 64/64; negative controls: 7/7 rejected.
