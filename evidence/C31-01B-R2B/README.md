# C31-01B-R2B — benchmark infrastructure replacement candidate

Baseline: 4481e62a0e4004a92f9ca9473ecc5871b4ce2a96. Engine implementation: b8cf6c2a59fbeab9742ed7739654a2749e527fa5. This is a new directory; no historical runner or evidence is replaced.

## Qualification (no inference)

From repository root:
```sh
cd evidence/C31-01B-R2B
PYTHONDONTWRITEBYTECODE=1 /opt/homebrew/bin/python3 -m unittest -v test_runner
```

Tests call the real execute() function, with actual harmless subprocesses for gateway, client and engine. The fixture gateway uses the same lifecycle observation wrapper as the proposed real launcher. They use a separate temporary campaign, not the real archive. Synthetic fixture reports are not real-model measurements. The actual historical A/B request records and B diagnostic were also parsed separately, read-only. See QUALIFICATION.log.

The runner reserves a launch before dispatch, holds one campaign lock, refuses corrupt/interrupted state, requires A before B, prohibits retries, and checks the previous attempt's file manifest before B. Fixed archive destination: ~/colibri/Colibri-Research-Archive/C31-01B-R2B/live/. Do not reset or remove it. A failure requires orchestration review, not a new campaign or retry. A zero-completion B is valid evidence of nonparticipation, not performance qualification.

The benchmark-only gateway_entry.py imports the existing gateway and wraps Engine.__init__/close to record actual process PID and poll outcomes; no engine/gateway source edits. It forwards to the original CLI and preserves its shutdown behavior (including its existing escalation policy if normal drain fails). A clean result requires one engine start, observed exit zero, no restart, gateway exit zero, client exit zero, matching request identities and cold state, and actual B diagnostic. This does not independently establish the precise engine shutdown route, signal provenance, or race freedom. The live gateway startup/shutdown path remains untested against a loaded model.

Prior to real execution, a separate owner authorization is required, with host-readiness report and confirmation. No real launches are authorized by this patch. The following are documentation of the intended commands, not an instruction to execute now:
```sh
# From experimental worktree root, only following separate approval:
# python3 evidence/C31-01B-R2B/runner.py init --owner-approved
# python3 evidence/C31-01B-R2B/runner.py run --arm A --owner-approved
# wait at least 60 seconds after A completion; review A before B
# python3 evidence/C31-01B-R2B/runner.py run --arm B --owner-approved
```

The actual engine hash, client hash, workload hash and linked GGUF hash are pinned. Model metadata and prompt cache file hashes are recorded, compared between arms, and cache hashes checked after each arm. Real preflight reads a large GGUF and may take time. No raw credentials are retained; an ephemeral loopback key is generated per launch and sent via environment. The runner is not a general-purpose process framework. It records observed process exits and refuses unresolved lifecycle, but cannot guarantee cleanup after a host crash or interruption. If an outstanding reservation or unresolved process exists, stop; the owner must inspect state before further action. No forced cleanup of unknown processes.

One A/B pair is for correctness and participation; performance is descriptive at most. No tuning of C31 eligibility, production change, R3 work or model launch is part of this candidate. No claim of real-world performance, qualification of actual inference, or remote publication.

Publication: apply this additive patch on the authorized experimental worktree only, re-run model-free tests from committed source, archive unique attempt records, verify protected refs, push only the experimental branch after review. Preserve all historical evidence.
