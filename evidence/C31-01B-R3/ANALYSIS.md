# C31-01B-R3 — Controlled Real-Model Participation Qualification (analysis)

Date: 2026-12-24. Worktree: /Users/creemac/colibri/worktrees/c31-01a @ 0b2e718a80b258eee9b86cf4381061cd1e43e921 (exp/c31-01-cooperative-prefill).
Engine: b8cf6c2a59fbeab9742ed7739654a2749e527fa5 (sha256 03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f).
Runner/gateway_entry: byte-identical to 7e48e020 (verified by empty git diff). Model-free tests: 22/22 pass (see test-transcript.log).

## Ledger (live-ledger.jsonl)
init -> A reserve 1798093230.93 -> A finish ok=true 1798093334.49 -> B reserve 1798094118.23 -> B finish ok=true 1798094221.88. Budget 2, both consumed. No retries.

## Arm A (canonical) — ok=true, restored=true
client_exit=0 gateway_exit=0 engine_exit=0. Engine pid 13170, started 1798093232.73, closed rc=0 at 1798093333.27.
5/5 requests, finish_reason=length, cold (reused_prompt_tokens=0, prefix_reuse_miss=prompt_not_longer).
TTFT s: 11.255 / 11.206 / 11.354 (pattern, 560 tok), 2.459 / 2.095 (natural, 73 tok).
Prefill s: 11.251 / 11.204 / 11.352 / 2.457 / 2.092. Decode tok/s: 16.04 / 16.16 / 16.15 / 15.82 / 16.79.

## Arm B (cooperative) — ok=true, restored=true, classification=no_participation
client_exit=0 gateway_exit=0 engine_exit=0. Engine pid 17205, started 1798094119.83, closed rc=0 at 1798094220.65.
5/5 requests, byte-identical content hashes to Arm A (all five match).
TTFT s: 11.391 / 11.257 / 11.424 / 2.620 / 2.078. Prefill s: 11.387 / 11.254 / 11.422 / 2.618 / 2.075.
Decode tok/s: 16.03 / 16.13 / 16.11 / 15.51 / 16.93.

## C31 diagnostic (Arm B gateway.log, c31_summary)
attempts=1880 completed_pairs=0 cooperative_groups=0 canonical_after_pair_groups=0 refused=1880 postdispatch_failures=0
phase: prefill=240 other=1640; requested_team_sizes=[3,3] requested_aggregate=6
refusal_reasons: phase=1640, prefix_width=219, quant_family=18, not_resident=3 (all others 0)
nonempty_groups: samples=1880 total=65178 min=8 max=230; prefix_widths first_min=1 first_max=68 second_min=1 second_max=95

Note: the warm-up probe (req-00-probe, client.log) is a process-level diagnostic, not a measured request record; it is excluded from the five-request manifest.

## Correctness / preservation
- SHA256SUMS verified OK for all artifacts in both arms.
- Prompt caches (.promptcache, 8 files) byte-identical before/after both arms (verified against identity.json snapshots).
- Outputs byte-identical across arms; workload/model/engine/client identities match pins.
- Service state restored (restored=true both arms); port 8001 free after runs.

## Classification: B — No cooperative participation demonstrated, with valid and complete execution evidence.
completed_pairs == 0. This is NOT a cooperative performance result and NOT proof that C31 is ineffective; refusals are dominated by phase (1640/1880) and prefix_width (219/1880), with quant_family 18 and not_resident 3.
Single A/B pair; no statistical speedup claim is made or implied.
