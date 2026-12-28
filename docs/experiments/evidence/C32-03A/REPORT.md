# C32-03A — Computational Cost Visibility and Observer Design

Assignment: C32-03A
Baseline: `e14a528d3136538e43b812ebb24c63da2fc8e470`
Branch: `exp/c31-01-cooperative-prefill`
Mode: strictly offline; zero inference launches, zero Metal dispatches
Review-Status: PENDING

## Deliverables

- Technical research report: `docs/experiments/C32_03A_RESEARCH.md`
- Computational source-path inventory: `c/campaigns/c32_03a/structural_paths.json` (54 entries, validated against `c/qwen36.c`)
- Cost observation ontology and versioned schema: `docs/experiments/C32_03A_OBSERVATION_CONTRACT.md`
- Observation-only implementation: `c/campaigns/c32_03a/observer.py`, `c/campaigns/c32_03a/offline_analysis.py`
- Offline candidate-cost association and accounting utilities: `c/campaigns/c32_03a/offline_analysis.py`
- Model-free qualification fixtures and execution evidence: `c/campaigns/c32_03a/fixtures/`, `c/campaigns/c32_03a/test_observer.py`, `c/campaigns/c32_03a/test_offline_analysis.py`
- Proposed minimum C32-03B campaign: `docs/experiments/C32_03A_CAMPAIGN.md`
- Change-scope ledger: `c/campaigns/c32_03a/CHANGE_SCOPE_LEDGER.md`

## Qualification

- Model-free observer suite: 25/25 passed.
- Model-free offline analysis suite: 8/8 passed.
- Total: 33/33 passed.
- Negative controls deliberately violate the observation contract
  (duplicate group identity, missing group identity, unknown call,
  interval escape, zero-length expert interval, missing call wall,
  missing timing field, capacity overflow, disabled observer, fixture
  mutation).
- Deterministic regeneration: byte-identical.

## Result summary (synthetic fixture)

- Structural candidate instances: 7 (mean 2.33 per call with candidates).
- Selected pairs: 2 (first shape-compatible adjacent pair per call).
- Unselected candidates: 5.
- Candidate-associated group share of whole-prefill elapsed time:
  request 1: 48000 / 99000 ns = 0.484848...; request 2: 80000 / 100000 ns = 0.8.
- Distinct candidate group bound: 9 of 12 observed groups.

No real-model data is claimed; the fixtures are deterministic synthetic
records. Live observation and profitability remain unauthorized.

## Preservation

Accepted C32 evidence (C32-02B-R1, C32-02A-R5, C32-01B) is unchanged;
its SHA256SUMS verify.
