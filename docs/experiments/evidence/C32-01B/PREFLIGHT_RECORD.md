# C32-01B Preflight Record

Campaign: C32-01B — Controlled Real-Model Profitability Screen
Branch: exp/c31-01-cooperative-prefill
Runner: c/campaigns/c32_01b/runner.py (frozen, unmodified)
Executor: /opt/homebrew/bin/python3
Cwd: repository root

## Preflight run (after owner authorization)

Command:

    /opt/homebrew/bin/python3 c/campaigns/c32_01b/runner.py preflight

Result: exit 0 — PASSED. No state mutation; campaign not initialized.
Runner-enforced conditions observed: port 8001 available, magnitude-inference
idle, no competing inference workloads, engine identity
29c22a9d61d02f8eb4f3e61e574d4572c495fa77f164efe443f57d00092bc2e0
(experimental binary) matches ledger engine_sha256; canonical production
binary 4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1
present and unchanged.

## Follow-on initialization

Command:

    /opt/homebrew/bin/python3 c/campaigns/c32_01b/runner.py init --owner-approved

Result: exit 0 — live campaign initialized at
~/colibri/Colibri-Research-Archive/C32-01B/live/ (initialized=true in ledger).

No further preflight reruns were performed between arms; the frozen runner
enforced all per-arm conditions itself.

## Restrictions observed

No implementation, runner, policy, or production changes. No model launch,
Metal dispatch, or live campaign initialization beyond the single owner-approved
init. CCTV R3 remains STOPPED.
