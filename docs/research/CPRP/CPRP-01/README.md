# CPRP-01 exploratory research archive

**Assignment:** CPRP-01-S-ARCHIVE — Research Preservation  
**Status:** Exploratory research inputs; independent review pending. This archive is not formal CPRP-01 completion or acceptance.  
**Research baseline and source authority:** `7006f5100cdf3eac21177b71a63e2bd632e26145`. Claims about implementation must be checked against this revision, not the original checkout's branch name or its later/earlier working tree.

At entry, the authorized fork branch was at the baseline; the original checkout was at `b0be7b9f2cfa3754b2786d04521d85c01748ba4b` with pre-existing untracked work. The archive was prepared in a separate detached worktree, without synchronizing or cleaning that checkout.

## Inventory and provenance

| Artifact | Original source and status |
|---|---|
| [S1 assessment](CPRP-01-S1-assessment.md) | The standalone assessment beginning with its `# CPRP-01 — Independent Architectural Assessment` heading was extracted exactly from the original S1 assistant response in this Copilot session's local session store. No surrounding conversation was copied. There was no separate S1 scratchpad file. |
| [S2 research report](CPRP-01-S2-research-report.md) | Copied byte-for-byte from the original session scratchpad. Its original findings and mistakes are retained. |
| [S2 correction report](CPRP-01-S2-correction-report.md) | Copied byte-for-byte from `docs/experiments/CPRP-01-S2-correction-report.md` in the original checkout, where the scratchpad file had previously been moved at the owner's request. It corrects parts of S2 but itself contains claims superseded below. |
| [S3 uncertainty report](CPRP-01-S3-uncertainty-report.md) | Copied byte-for-byte from the original session scratchpad. Its uncertainties and prior interpretations are preserved, not certified. |
| [SHA-256 manifest](SHA256SUMS) | Checksums cover the four report files, excluding this index and the manifest itself. For S1, the comparison source is the exact extracted report text, not a pre-existing file. |

**Missing artifacts:** No standalone S1 scratchpad file was found; its original report text was recovered from the session store as described above. No other required report is missing. Session checkpoints and raw conversations are not archived.

**Engineer and harness:** These research reports were produced in a GitHub Copilot App session. The assignment describes the earlier research as Nemotron; the archive has not independently established the actual model/provider for each report, so that attribution remains unverified. For this archival operation, Copilot is in Auto mode, which dynamically selects the model; the actual underlying model and provider are not independently established here. Do not infer either from a session title or an earlier assignment.

## Independent review findings and superseded claims

The original documents are historical artifacts, not authorities where they contradict the source or these findings:

1. The scalar fallback in [`expert_ffn.h`](../../../../c/expert_ffn.h) does **not** establish that the target GGUF IQ2_XXS execution uses that kernel. Review the actual [`qwen36.c`](../../../../c/qwen36.c) `moe_gq_decode` / `moe_gq_run` dispatch and its conditions.
2. Native ARM IQ2/IQ3 fused kernels already exist in [`ggml_quants.h`](../../../../c/ggml_quants.h), including `gq_dot_arm_iq2_xxs`, `gq_dot_arm_iq3_xxs` and related dispatch. S1/S2 claims implying that the target lacks a native ARM path are superseded.
3. Shared activation preparation already exists in the target decode path: `moe_gq_decode` prepares `pax` with `gq_act_set` and uses it for gate/up operations. The S2 correction's suggestion that this sharing is absent is superseded; any further duplication claim needs a specific path and proof.
4. Cross-layer predictive prefetch already exists: `pilot_prefetch` predicts future-layer experts and is called for later layers in `qwen36.c`. Generic claims of an absent cross-layer mechanism are superseded. Its profitability and any improved policy remain unqualified.
5. The historical **9 ms** figure in `expert_ffn.h` describes the packed **INT4 byte-volume** floor in its documented context; it is not measured SSD read latency and is not a qualified target IQ2 measurement. Interpretations in the original reports that label it an IQ2 byte floor, or use it to establish target-specific economics, are superseded.
6. All subjective probability estimates in these reports are exploratory and unqualified. They are not measured probabilities, acceptance decisions or justification for implementation.

The source establishes the existence and conditions of code paths, not their measured target bottlenecks or end-to-end speed. For example, external SME throughput, the C25 MTP historical result, and source comments on prior kernels are not fresh measurements from this archive. Claims about the target's actual tensor mix, route distributions, cache traffic, speedups, energy and model quality remain unverified here.

## External references and availability

The reports retain their original citations and availability claims. For navigation, representative public sources include [T-MAC](https://github.com/microsoft/T-MAC), [Arm ACLE](https://arm-software.github.io/acle/main/acle.html), [Hello SME!](https://arxiv.org/abs/2409.18779), [MoE-Infinity](https://arxiv.org/abs/2401.14361), [speculative decoding](https://arxiv.org/abs/2211.17192), and [Metal inline ML operations](https://developer.apple.com/documentation/metal/running-inline-ml-operations-in-a-shader-with-metal-4). T-MAC, Hello SME! and MoE-Infinity were accessible when checked during S3; continued availability, licensing, model compatibility and all other referenced pages were not requalified by this archive. External results on other models or hardware are not target measurements.

## Remaining uncertainties and status

The key unresolved questions include the target GGUF's actual tensor types and shapes; path selection and representation materialization; decode/prefill bottlenecks; IQ2 table feasibility and exact numerical behavior; M4 SME support and conversion costs; expert/prefix locality under real cache pressure; speculative verification and hybrid-state rollback economics; and CPU/GPU/ANE contention and deployment constraints. S3 records competing hypotheses, conditional bounds and proposed discriminating investigations; none constitutes an authorized experiment.

Preserve the [master roadmap](../../../plans/COLIBRI_CPRP_MASTER_ROADMAP.md), its 14 directions and qualification gates, and the [canonical handover](../../../sessions/COLIBRI_SESSION_HANDOVER.md). Historical acceptance and evidence are unchanged. Stop for independent review; no formal CPRP-01 acceptance, CPRP-02 work, implementation or inference is authorized by this archive.
