# C31-02B — Canonical Observer-Enabled Real-Model Launch (analysis)

Date: 2026-12-25. Worktree: /Users/creemac/colibri/worktrees/c31-01a @
8372176683183fdeb33a329e63c74db618f8009c (exp/c31-01-cooperative-prefill).
Observer engine: c/qwen36 (sha256
18c0b65721c388d51bdbf2028357866044cc4c1a947cf71fd9bc3e921407c154).
Runner: evidence/C31-02A-R3/campaign_runner.py (runner_sha256
9c7535467a15598ebbd0c72907dc89832f537b1bc7915a8f57064f613283f0da).
Authorization: C31-02B-R1 (owner). Single permitted launch; no retries.

## Ledger (live-ledger.jsonl)
init (budget 1, mode real) -> reserve 1798169578.89 -> finish ok=true
1798169685.45 (outcome_sha
ac3d75c5704ba5edb5ebeba9d58b814b573d2b4fe499378f0f97680c0a1c48f3).
Budget 1, consumed exactly once. No retries.

## Launch — ok=true, restored=true, classification=canonical_observer_enabled
client_exit=0 gateway_exit=0 engine_exit=0. Gateway pid 70138, client pid
70175, engine pid 70154 (started 1798169581.38, closed rc=0 at
1798169684.17). Preflight passed before the reservation was consumed:
protected refs, baseline ancestry, branch, clean tree, free port 8001, absent
pid/stop files, pinned observer/client/workload/GGUF identities, accepted Arm A
manifest identity, model-file and prompt-cache snapshots.

## Requests (5 measured + 1 process-level probe)
The warm-up probe (req-00-probe, client.log) is a process-level diagnostic, not
a measured request record; it is excluded from the five-request manifest.

| artifact         | kind    | max_tok | prompt_tok | TTFT s | prefill s | decode tok/s | content_sha256 (12) |
|------------------|---------|---------|------------|--------|-----------|--------------|---------------------|
| req-01-pattern   | pattern | 192     | 560        | 11.493 | 11.490    | 15.93        | bd5d50786786        |
| req-02-pattern   | pattern | 192     | 560        | 11.523 | 11.520    | 16.02        | bd5d50786786        |
| req-03-pattern   | pattern | 192     | 560        | 11.700 | 11.697    | 16.52        | bd5d50786786        |
| req-04-natural   | natural | 96      | 73         | 2.774  | 2.772     | 15.32        | 9650d0d6783c        |
| req-05-natural   | natural | 96      | 73         | 2.211  | 2.208     | 16.59        | 84f8a1ed7166        |

All 5 cold (reused_prompt_tokens=0, prefix_reuse_miss=prompt_not_longer).
finish_reason=length for all. started_utc 2026-12-25T03:33:01Z, finished_utc
2026-12-25T03:34:43Z. Workload c30d_workload.py (sha256 b6314031…), order
pattern,natural, model qwen3.6-colibri.

## Correctness vs accepted canonical Arm A
- Accepted Arm A manifest (evidence/C31-01B-R3/A/manifest.json) sha256 =
  92d75c893251a2d79712b38f0439f52c10fd3ef0c55a637a192305b72bc41b83 (matches
  the pinned identity).
- All 5 request identities (artifact_id, prompt_sha256, content_sha256, usage,
  finish_reason) match the accepted canonical Arm A. The three pattern requests
  are byte-identical (bd5d50786786…); the two natural requests match
  (9650d0d6783c…, 84f8a1ed7166…).

## Observer observation (c31_opportunity)
Exactly one c31_opportunity_summary: 240 observations, 240 emitted, 0 dropped,
0 truncated, 0 incomplete. All 240 snapshots schema-valid (runner observation()
validation passed). gateway.log contains 240 c31_opportunity snapshots and no
participation diagnostic (this is an opportunity-observation launch, not a
cooperative-participation launch).

## Shadow analysis (c/tests/analyze_c31_opportunity.py, offline)
Coverage: 240/240 complete snapshots; 41394 adjacent expert-group pairs
evaluated. Aggregate candidates:

- current_width_compatible: 1345
- quantization_kernel_compatible: 38319
- observed_resident: 53; observed_resident_available: 53
- evidenced_conditions_satisfied: 0
- hypothetical_complete_eligibility: 0 (current_first_prefix 0, later_adjacent 0)
- unknown_or_incomplete / pairs_with_unverified_conditions: 40819

Why 0 complete eligibility: of the 53 resident-available pairs, only 1 is
width-compatible (both widths in 8–16). 51 were refused at prefix_width (widths
outside 8–16, e.g. (1,2), (1,1), (4,2), (97,114), (31,124)); 2 at quant_family.
For the 51 prefix_width refusals the post-check conditions (kernel_contract,
weight_representation, nested_openmp, worker_budget, scratch_bound) are
unevaluated and reported as unverified, so hypothetical_complete_eligibility is
false. This is a hypothetical candidate count, not a completed cooperative pair
or a performance result.

## Preservation / restoration
- Prompt cache (.promptcache, 8 files) byte-identical before/after (postflight
  cache_snapshot comparison passed).
- Service restored (restored=true); port 8001 free after the run; no pidfile or
  stop file.
- Attempt SHA256SUMS verified OK for all artifacts; every published copy in this
  directory is byte-identical to the live attempt.

## Classification
canonical_observer_enabled — a valid, complete, correct single observer-enabled
real-model launch. The shadow analysis observed no hypothetically
complete-eligible cooperative pair under the current configuration (0/41394),
dominated by prefix_width refusals. This is NOT a cooperative performance result
and NOT proof that C31 is ineffective; it is a bounded observation of one launch.