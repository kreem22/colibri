# CPRP-01-F — Common Computational Foundation

**Assignment:** CPRP-01-F — research foundation and evidence engineering for Colibri's independent CPRP research teams.
**Baseline:** `68e944f86502584ec38ea9ff20386ee6ae6fa440` · **JIRA:** DEV-30 · **Review-Status:** PENDING

Establishes facts, not optimizations. Model-free inspection only: zero inference launches, zero Metal dispatches, zero model downloads, no engine changes.

## Start here

→ **[foundation-report.md](foundation-report.md)** — consolidated report: mission compliance, headline findings, corrections, limitations, next allowed action.

## Deliverables

| Document | Content |
|---|---|
| [inventories/model-inventory.md](inventories/model-inventory.md) | Target GGUF identity, architecture metadata, tensor inventory, quant mix, exact byte accounting, unavailable-information list |
| [inventories/model-inventory.json](inventories/model-inventory.json) | Machine-readable model inventory |
| [inventories/model-gguf-header.json](inventories/model-gguf-header.json) | Raw header parse: all 55 KV entries + all 753 tensor records (name, dims, type, offset, bytes) |
| [inventories/computational-atlas.md](inventories/computational-atlas.md) | Revision-pinned source paths: prefill, decode, attention, DeltaNet, routed/shared experts, dense trunk, output projection; dispatch conditions, alternative kernels, active-path assumptions, env flags |
| [inventories/memory-state-atlas.md](inventories/memory-state-atlas.md) | Expert cache identities/residency/ownership/eviction/prefetch, mapped vs copied weights, representation changes, scratch lifetimes, KV + recurrent-state allocation |
| [inventories/evidence-registry.md](inventories/evidence-registry.md) | Historical evidence index (C11–C32, CPRP-01 archive) with provenance labels, negative-result index, unresolved findings |
| [inventories/evidence-registry.json](inventories/evidence-registry.json) | Machine-readable evidence registry |
| [inventories/coverage-matrix.md](inventories/coverage-matrix.md) | 14 CPRP directions × 14 S3 uncertainties: classification, anchors, existing optimizations, missing information |
| [inventories/coverage-matrix.csv](inventories/coverage-matrix.csv) | Machine-readable coverage matrix |
| [inventories/observation-capabilities.md](inventories/observation-capabilities.md) | What existing profilers/observers establish vs what needs new experiments |
| [qualification/QUALIFICATION.md](qualification/QUALIFICATION.md) | Internal review cycles, unit audit, anchor verification, provenance audit, publication verification |
| [tools/gguf_header_inspect.py](tools/gguf_header_inspect.py) | The header-only GGUF inspector used (read-only; no tensor data read) |
| [WORKING.md](WORKING.md) | Process record: progress log, reading list, constraints |

## Authority and navigation

- Master roadmap: [docs/plans/COLIBRI_CPRP_MASTER_ROADMAP.md](../../../plans/COLIBRI_CPRP_MASTER_ROADMAP.md)
- Canonical handover: [docs/sessions/COLIBRI_SESSION_HANDOVER.md](../../../sessions/COLIBRI_SESSION_HANDOVER.md)
- CPRP-01 exploratory archive (inputs; partially superseded): [docs/research/CPRP/CPRP-01/README.md](../CPRP-01/README.md)

## Reading order for research teams

1. foundation-report.md (orientation, ~10 min)
2. The atlas for your area (computational / memory-state)
3. coverage-matrix rows for your direction(s) + the S3 uncertainties
4. evidence-registry entries you will build on — respect provenance labels and scoped negatives
5. observation-capabilities before proposing any measurement

## Rules inherited from the roadmap

- Historical assumptions are not current measurements; scoped negatives are not direction closures.
- Indeterminate cells must not be filled with invented probabilities.
- Anchors are baseline-pinned; re-anchor on later revisions, never rewrite historical manifests.
- No self-acceptance; this foundation awaits CPRP-01-Q independent review.
