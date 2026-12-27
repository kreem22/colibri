# C32-01B Completion Report

Campaign: C32-01B — Controlled Real-Model Profitability Screen
Branch: exp/c31-01-cooperative-prefill
Authorized baseline: 6852547bf41cd62f9c58d21e57bd3f190907faa6
Runner: c/campaigns/c32_01b/runner.py (frozen, unmodified)
Executor: /opt/homebrew/bin/python3
Cwd: repository root

## Campaign execution

Owner confirmed the 60-minute supervised window and all four authorized launches
before initialization. Preflight passed (exit 0), then
`init --owner-approved` set initialized=true.

Frozen arm order, maximum four launches, 60-second cooldown between arms,
maximum 720 seconds per launch, two repetitions per arm, ten measured requests
and two probes per arm:

| Arm | Command | Result |
|-----|---------|--------|
| A0 | runner.py run --arm A0 --owner-approved | exit 0, ok: true |
| B0 | runner.py run --arm B0 --owner-approved | exit 0, ok: true |
| B1 | runner.py run --arm B1 --owner-approved | exit 0, ok: true |
| A1 | runner.py run --arm A1 --owner-approved | exit 0, ok: true |

All four arms: outputs_identical_to_canonical: true, restored: true,
watchdog_stop_reason: null. Service restored after each arm. No retries,
no replacement launches.

## Analysis

Command: runner.py analyze (exit 0, existing analyzer unmodified)
Analyzer output preserved at:
docs/experiments/evidence/C32-01B/live/analysis.json

## Bounded screening verdicts

| Dimension | Verdict |
|-----------|---------|
| Overall bounded screening outcome | screening_inconclusive |
| Pair-level economics | inconclusive |
| Selected-call economics | inconclusive |
| Whole-prefill economics | inconclusive |
| Matching coverage | insufficient_matching |
| Observer interference | material_interference |
| Observer on/off consistency | contradictory_observer_on_off |

## Key metrics (from analyzer JSON)

- Attempted pairs: 340; completed pairs: 340; matched pairs: 43/340
- Combined matching coverage: 0.1264705882352941 (43/340); hurdle: frozen 80% matching
  requirement — NOT met
- Selected call fraction of prefill grouped calls: 0.1075; 5% selected-call
  hurdle — NOT met
- Canonical pair elapsed-time fraction of matched prefill calls: 0.0005517
- Canonical pair elapsed-time fraction of selected calls: 0.0066586; 1%
  whole-prefill hurdle — NOT met
- Participation coverage: 18.1%
- Observer contrast b1_vs_b0 (cooperative observer shift): -0.0092; a1_vs_a0
  canonical observer shift: +0.1106; material observer interference detected
- Unmatched calls: 297 (cache_slot reason)
- Engine identity confirmed: experimental 29c22a9d... matches ledger engine_sha256

## Conclusion

The bounded screen is inconclusive: matching coverage, selected-call economics,
and whole-prefill economics all fall below their frozen hurdles, and observer
interference is material with contradictory on/off consistency. This is a valid
research outcome; thresholds were not reinterpreted. No host-independent
performance qualification is claimed from this bounded screen.

## Evidence preservation

Complete live campaign preserved unchanged at
docs/experiments/evidence/C32-01B/live/ (raw request records, native observation
logs, diagnostic summaries, analysis JSON, launch ledger, resource observations,
lifecycle results, preflight record, per-arm checksums). Checksum manifest
SHA256SUMS.corrected covers the evidence population and excludes itself;
verification working directory: repository root
(/Users/creemac/colibri/colibri).

No credentials, model weights, private configuration, or unnecessary large
binaries committed. CCTV R3 remains STOPPED.
