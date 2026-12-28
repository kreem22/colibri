# C32-02B Evidence Report — Within-Call Cooperative Computational Coverage and Economic Ceiling

Assignment: C32-02B (offline architectural research and economic analysis)
Baseline: `9bff0e8a2c1a576be404d4867e2185e2a59a31ee` (accepted C32-02A-R5)
Branch: `exp/c31-01-cooperative-prefill`
Mode: strictly offline — zero inference launches, zero Metal dispatches, no kernel modifications
Disposition: **NO-GO** (see `b05_disposition` in `results.json`)

## 1. Reproduction of accepted baseline economics (PASS)

`c/campaigns/c32_02b/analysis.py --repo . --out results.json` re-derives all seven
accepted headline quantities from the frozen native evidence with exact float
equality (bit-identical, `==` on floats, not tolerance):

| Quantity | Accepted value | Reproduced |
|---|---|---|
| grouped_call_coverage | 0.85 | exact |
| expert_group_coverage | 0.010053222945002957 (680/67640) | exact |
| pair_row_coverage | 0.006395468236582694 (7474/1168640) | exact |
| selected_pair_reduction | 0.21894835453363581 | exact |
| selected_call_reduction | 0.04334260354562347 | exact |
| direct_pair_savings_share | 0.001131381902486679 | exact |
| zero_cost_pair_ceiling | 0.005167345993060985 | exact |

The accepted C32-02A qualification suite (54 tests) was re-run unchanged: **54/54 OK**.
Native evidence preservation: all 7 frozen inputs verified against the frozen R5
authority before and after every analysis run; `git status` confirms no
modification to `c/campaigns/c32_02a`, `docs/experiments/evidence/C32-01B`, or `c/qwen36.c`.

## 2. B01 — Structural source-path inventory

`c/campaigns/c32_02b/structural_paths.json` (33 entries) maps the engine control
path in `c/qwen36.c` with symbol+line anchors, validated programmatically
(symbol must appear within a small line window). Key structural facts:

- Grouped calls select at most **one adjacent expert pair per call**
  (`c31_select_adjacent_pair` → single attempt hook), latched by `c31_attempted`.
- After the attempted pair, all remaining nonempty groups run canonical sequentially;
  the observer's opportunity record is explicitly **not consulted by the scheduler**
  (read-only contract, `C31_OP_GROUP_LIMIT` comment).
- The cooperative path is CPU-only; Metal-enabled builds refuse every attempt.
- Admission requires distinct experts, free slots, no in-flight loads, and LRU-victim
  feasibility (`slot_victim`); cache effects enter timing through acquisition.

**Why 85% grouped-call coverage collapses to ~1% expert-group coverage:** the
attempt policy is per-call, not per-candidate. Measured population: 400 grouped
calls, 340 selected a pair (85%), each contributing exactly 2 expert groups →
680/67640 ≈ 1.0053%. The selector found 1880 candidate instances (mean 4.70 per
call; 1540 never attempted). Even attempting **every** candidate would bound
group coverage at 2×1880/67640 = **5.56%** — the structural ceiling of the
current candidate class.

## 3. B02 — Evidence coverage inventory

Machine-readable inventory: `results.json → b02_evidence_inventory`.

Available per measured request/grouped call/layer: candidate counts and selected
pair positions, expert-group and routed-row counts, selected pair widths,
grouped-call and pair walls, preparation/helper/acquisition/synchronization/
accumulation span timings, canonical continuation walls, and outcome codes.

**Does not exist in native evidence (must not be guessed):** per-group execution
wall times; unselected candidate identities and widths; per-group cache states;
computational workloads (FLOPs/MACs); refusal reason codes; per-group routed-row
distribution. These bound every downstream construct's class.

## 4. B03 — Overhead decomposition and economic model

Measured overhead decomposition over 340 completed pairs (mean pair wall 1.4419 ms,
mean 21.98 pair rows):

- fixed per-attempt overhead (selection + configuration + helper creation +
  scratch + join tail): ≈ **2.03%** of pair wall
- acquisition: 4.89%; completion join: 12.69%
- helper body 85.96% and caller body 79.58% are **concurrent** — never summed

Conditional model, used only with stated independence/non-overlap assumptions:

    net benefit = affected elapsed-time share × achievable reduction − normalized overhead

Break-even affected-coverage to reach the 1% whole-prefill hurdle:

| Reduction input | Class | Min coverage share (o=0) | With measured fixed overhead |
|---|---|---|---|
| measured selected-pair 21.89% | measured | 4.567% | 4.615% |
| measured selected-call 4.33% | measured | 23.072% | 23.314% |
| idealized two-body 50% | hypothetical | 2.000% | 2.021% |

**Impossibility under the current policy (bounded):** zero-cost selected-pair
ceiling = 0.5167% of prefill wall; shortfall vs the 1% hurdle = **1.94×**. No
overhead, perfect execution, or free coverage can close this gap.

**Best measured-efficiency bound:** even granting the explicitly hypothetical
uniform-rows all-candidates coverage construct (3.562% of prefill wall) at the
measured pair efficiency (21.89%), net benefit reaches only **0.780% < 1%**.
Clearing the hurdle would require simultaneously a candidate time distribution
>1.5× the uniform construct AND near-ideal parallel efficiency — neither is
supported by any measured evidence. Only the hypothetical-coverage ×
hypothetical-50%-efficiency grid rows clear the hurdle, and they are labeled.

## 5. B04 — Alternatives register

`results.json → b04_alternatives_register`: four conceptual alternatives
(utilization of eligible work; broader structural coverage; overhead
amortization; ordering/cache-preserving cooperation), each with mechanism,
coverage potential, assumptions, economic constraints, missing measurements,
correctness obligations, and an evidence-sufficiency flag. None is sufficient
to justify investigation on current evidence. All remain future-work candidates
under the C32/C33 research boundary; none implemented or authorized here.

## 6. B05 — Disposition: NO-GO

Grounds (all bounded or measured class; `compute_disposition` raises
`UnsupportedExtrapolation` if any ground is hypothetical-class):

1. **current-policy-impossibility (bounded):** max saving 0.5167% < 1% hurdle.
2. **selected-call-hurdle-miss (measured):** 4.33% < 5% screening hurdle.
3. **measured-efficiency-hypothetical-coverage-bound (bounded):** best
   favorable construct nets 0.780% < 1%.

NO-GO here rules out worthwhile improvement **within the evaluated envelope**;
it is not permission or prohibition for separately authorized future mechanisms
(multiple-pair execution, persistent workers, dynamic workforce, CPU–Metal
coordination).

**Minimal discriminating experiment (proposed, NOT executed):** observer-only
candidate width lists plus per-group canonical walls for one measured request
per layer class (2 arms × 12 requests, zero kernel changes), if the reviewer
disputes the uniform-rows bound. Prerequisites: separate authorization, engine
observer change review, new native campaign under the C32-01B contract.

## 7. Qualification

- C32-02A frozen suite: 54/54 OK (retained byte-unchanged).
- C32-02B suite (`c/campaigns/c32_02b/test_analysis.py`): **41/41 OK**, covering
  exact reproduction, evidence authority (mutated/missing/conflicting-authority
  rejection), native preservation before/after, structural-path drift rejection,
  coverage reconciliation, dimensional consistency, break-even algebra,
  zero-coverage/zero-benefit, overhead domination, measured/bounded/hypothetical
  separation, hypothetical-ground refusal (including a flipped positive bound),
  double-counting prevention, extrapolation rejection (non-numeric, non-finite,
  out-of-domain), and deterministic byte-identical regeneration.
- Full log: `qualification_log.txt`.
- Determinism: two consecutive runs produce byte-identical canonical JSON.

## 8. Provenance

- Source: `c/campaigns/c32_02b/analysis.py`, `structural_paths.json`, `test_analysis.py`
- Evidence authority: `c/campaigns/c32_02a/NATIVE_EVIDENCE_AUTHORITY.json` (frozen, read-only)
- Native inputs: `docs/experiments/evidence/C32-01B/live/{A0,A1,B0,B1}` (7 required identities, unmodified)
- This report and `results.json` are derived artifacts; regeneration is
  deterministic and anchored to the frozen authority, never to derived results.

Review-Status: PENDING