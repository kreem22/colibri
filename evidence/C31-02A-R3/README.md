# C31-02A-R3 — Executable One-Launch Campaign Closure

Baseline: 38936517000a5dc5524483984148916e94056dce (exp/c31-01-cooperative-prefill).
Accepted observer implementation: 8a01a8aebe34da2e5488c98d7addc9c541d170f3.
Observer executable SHA256: 18c0b65721c388d51bdbf2028357866044cc4c1a947cf71fd9bc3e921407c154.

This is a new, separate adaptation of the proven C31-01B-R2B infrastructure
(22 model-free tests, successful real-model A/B execution) for a single
canonical observer-enabled launch. The historical R2B implementation and its
completed campaign are untouched.

## Campaign enforcement

- Exactly one authorized launch reservation (ledger budget 1).
- Persistent budget across session interruptions (on-disk ledger; an
  outstanding reservation blocks further launches until the owner inspects).
- Exclusive campaign directory creation (mkdir mode 0700, never replaced).
- Pinned observer executable (c/qwen36, SHA256 18c0b657…).
- Pinned workload, client and model identities (c30d_workload.py b6314031…,
  benchmark_client.py 6a972b60…, GGUF 627e2b05…, model file hashes).
- COLI_C31_DRY=0 and COLI_C31_OPPORTUNITY_OBS=1.
- Established canonical benchmark configuration (R2B Arm A environment).
- Actual gateway and benchmark-client execution.
- Actual engine, gateway and client outcomes (engine lifecycle wrapper).
- Observation summary validation (exactly one c31_opportunity_summary,
  consistent coverage, schema-valid snapshots, at least one emitted snapshot).
- Verified evidence manifests (per-attempt SHA256SUMS, verified after write).
- Prompt-cache preservation (snapshot before, compare after).
- Service restoration (port free, no pidfile/stop file, restored flag).
- No automatic retries.
- Deterministic request identities and output hashes compared against the
  accepted canonical Arm A (evidence/C31-01B-R3/A/manifest.json, pinned
  SHA256 92d75c89…).

## Qualification (no inference)

From repository root:
```sh
cd evidence/C31-02A-R3
PYTHONDONTWRITEBYTECODE=1 /opt/homebrew/bin/python3 -m unittest -v test_campaign_runner
```

Tests call the real execute() function with actual harmless subprocesses for
gateway, client and engine. The fixture gateway uses the same lifecycle
observation wrapper as the real launcher. They use a separate temporary
campaign, not the real archive. Synthetic fixture reports are not real-model
measurements.

## Future live campaign execution (only after separate owner authorization)

The following are documentation of the intended commands, not an instruction
to execute now. No real campaign is initialized by this patch.

```sh
# From the experimental worktree root, only following separate approval:
# python3 evidence/C31-02A-R3/campaign_runner.py init --owner-approved
# python3 evidence/C31-02A-R3/campaign_runner.py run --owner-approved
```

Fixed archive destination: ~/colibri/Colibri-Research-Archive/C31-02A-R3/live/.
Do not reset or remove it. A failure requires orchestration review, not a new
campaign or retry. The runner reserves the single launch before dispatch,
holds one campaign lock, refuses corrupt/interrupted state, and prohibits
retries. Real preflight reads a large GGUF and may take time. No raw
credentials are retained; an ephemeral loopback key is generated per launch.

## Restrictions observed

- No C source changes; no observer redesign.
- No historical runner changes; R2B live campaign untouched.
- No real campaign initialization; no model launches; no Metal dispatches.
- No production changes; no eligibility expansion; no feature merge; no CCTV R3 changes.