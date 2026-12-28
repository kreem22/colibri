# C32-03A — Computational Cost Visibility and Observer Design (technical research report)

Assignment: C32-03A
Baseline: `e14a528d3136538e43b812ebb24c63da2fc8e470`
Branch: `exp/c31-01-cooperative-prefill`
Mode: strictly offline; zero inference launches, zero Metal dispatches
Review-Status: PENDING

This report records the source investigation (A01), the cost ontology
(A02), the observation infrastructure design and implementation (A03),
the candidate cost and eligibility boundaries (A04), the evidence and
publication contract (A05), the model-free qualification (A06) and the
prepared (not executed) C32-03B campaign proposal (A07). It is research
output; it does not claim self-acceptance.

## A01 — Existing computational path investigation

The Qwen grouped MoE execution path in `c/qwen36.c` was inspected
(`moe_gq_run` at line 9734, route counting at lines 9756-9766,
`c31_opportunity_observe` at line 9768, structural selection hooks at
lines 9796-9813, one-attempt hook at line 9841, the canonical expert
loop at line 9900, ordered accumulation at lines 9666-9675, canonical
continuation open at line 10099 and close at line 10122, grouped-call
wall close at line 10132). Boundaries and existing observation
coverage are inventoried in
[`c/campaigns/c32_03a/structural_paths.json`](../../c/campaigns/c32_03a/structural_paths.json)
(54 entries, validated against the engine source by
`observer.validate_structural_paths`). Existing observation
infrastructure that was reused without change: the C32 economic
observer spans (`c32_econ_start`/`c32_econ_end`, `c32_econ_call_begin`,
`c32_econ_cache_result`), the C31 opportunity snapshot, the C32-01B
runner record contract, the standalone CCTV schema contract and the
passive timing observer.

## A02 — Cost ontology

Separate measurable quantities are defined for structural workload,
observed execution cost and cooperation opportunity (see
[`C32_03A_OBSERVATION_CONTRACT.md`](C32_03A_OBSERVATION_CONTRACT.md)).
Routed widths, group counts, FLOP estimates and structural compatibility
are structural facts only; they are never substituted for observed
wall time. Quantities that cannot be isolated reliably are recorded as
`unknown`.

## A03 — Opt-in observation infrastructure

Implemented under `c/campaigns/c32_03a/`:

* `observer.py` — structural inventory validation, structural model
  (groups, adjacent candidates, first-latched selection, one-attempt
  policy), observed record loading and strict validation, candidate to
  group association, bounded record capacity with explicit overflow
  reporting. The observer is disabled by default and preserves the
  established interval containment semantics.
* `offline_analysis.py` — offline candidate-cost association and
  accounting: relative cost distribution of canonical expert groups,
  share of whole-prefill elapsed time attributable to candidate-associated
  groups (union; no double counting), selected vs unselected candidate
  cost distribution, and conservative opportunity bounds under the
  one-attempt-per-call policy.
* `structural_paths.json` — versioned source-path inventory (54
  entries).
* `fixtures/structural.json`, `fixtures/observed.json` — deterministic
  model-free fixtures.
* `test_observer.py`, `test_offline_analysis.py` — model-free
  qualification suite (Q01-Q15 with negative controls).

No engine source file was modified; no model launch and no Metal
dispatch was performed.

## A04 — Candidate cost and eligibility boundaries

* Candidate identity: adjacent nonempty expert-ID pairs that pass the
  structural shape gate; the first compatible pair is the selected
  pair; at most one cooperative attempt per grouped call.
* Structural compatibility (widths in [8,16] rows, quantization and
  representation rules) is not runtime admission: admission additionally
  requires prefill phase, free slots, no in-flight loads, no busy
  slots, LRU victim feasibility and CPU-only cooperative path.
* Unselected candidates are never executed by the observer; their cost
  is available only through observed group records of their member
  experts, and availability is reported explicitly.
* Overlapping candidate membership is accounted for by union over
  (request, call, expert) groups; candidate costs are per-candidate and
  may overlap, but additive coverage quantities never double count.

## A05 — Evidence and publication contract

Versioned schemas are listed in
[`C32_03A_OBSERVATION_CONTRACT.md`](C32_03A_OBSERVATION_CONTRACT.md).
Evidence for this assignment is under
[`docs/experiments/evidence/C32-03A/`](../evidence/C32-03A/) and
preserves the accepted C32 evidence unchanged.

## A06 — Model-free qualification

Qualification commands (from the repository root):

```text
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest c.campaigns.c32_03a.test_observer -v
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest c.campaigns.c32_03a.test_offline_analysis -v
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_03a/offline_analysis.py --out <path>
```

Negative controls deliberately violate the observation contract:
duplicate group identity, missing group identity, unknown call,
interval escape, zero-length expert interval, missing call wall,
missing timing field, capacity overflow, disabled observer, and
fixture mutation.

Result: 33/33 model-free tests pass. A successful model-free result
does not establish live observer overhead, real-model profitability or
production noninterference.

## A07 — Proposed minimum C32-03B campaign (prepared, not executed)

See [`C32_03A_CAMPAIGN.md`](C32_03A_CAMPAIGN.md).

## Disposition

This assignment establishes visibility, not optimization. It does not
implement a cost-aware selector, ranking policy or alternative
cooperative execution mechanism.
