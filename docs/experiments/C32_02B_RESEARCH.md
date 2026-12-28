# C32-02B — Within-Call Cooperative Computational Coverage and Economic Ceiling

Type: architectural research / offline economic analysis. Zero inference
launches, zero Metal dispatches, no kernel or workforce modifications.
Baseline: accepted C32-02A-R5 (`9bff0e8a2c1a576be404d4867e2185e2a59a31ee`).
Evidence: `docs/experiments/evidence/C32-02B/` (REPORT.md, results.json,
qualification_log.txt). Sources: `c/campaigns/c32_02b/`.
Disposition: **NO-GO** for further within-call cooperation research within the
evaluated envelope. Review-Status: PENDING (C32-02B-Q).

## 0. Continuity

All seven accepted headline economics values were independently reproduced with
exact float equality before any new analysis (grouped-call coverage 0.85;
expert-group coverage 1.0053%; paired-row coverage 0.6395%; selected-pair
reduction 21.8948%; selected-call reduction 4.3343%; direct pair savings
0.113138%; zero-cost ceiling 0.516735%). The frozen matching contract and
hurdles (1% whole-prefill; 5% selected-call) are preserved unchanged. The
exploratory population remains separate from the frozen population throughout.

## B01 — Why 85% grouped-call coverage yields ~1% expert-group coverage

Source-path inventory: `c/campaigns/c32_02b/structural_paths.json` (33
symbol+line-anchored entries over `c/qwen36.c`, validated programmatically).

The engine's cooperation policy is **one attempt per grouped call**:

1. The adjacent-pair selector (`c31_select_adjacent_pair`) runs inside the
   selection span of a grouped call and may propose a candidate pair.
2. A single attempt hook tries acquisition exactly once
   (`c31_acquire_pair_attempt_at`); success latches `c31_attempted`.
3. From then on, every remaining nonempty group in that call executes the
   canonical sequential path. The observer records all opportunities, but the
   opportunity contract is explicitly read-only: the observer's candidate list
   is "not consulted by c31_pair_attempt or any scheduler."

Measured consequence: of 400 grouped calls, 340 selected a pair (85%); each
contributes exactly 2 expert groups, giving 680/67640 ≈ 1.0053% expert-group
coverage. The selector in fact surfaced **1880 candidate instances** (mean 4.70
per call; only 340 calls had any candidate; 1540 candidate instances were
never attempted because the policy attempts at most one per call).

Distinctions required by the assignment:

- **Structural candidates:** 1880 measured instances (bounded by adjacency +
  shape compatibility + nonempty groups).
- **Qualified eligible candidates:** unknown — admission (distinct experts,
  free slot, no in-flight loads, victim feasibility, CPU-only build) was only
  evaluated for the single selected attempt; eligibility of unselected
  candidates was never observed.
- **Selected attempts:** 340 (measured).
- **Completed cooperation:** 340 completed pairs (measured).
- **Unmeasured opportunities:** all other candidates (no eligibility, timing,
  or workload data exists for them).

Architectural constraints beyond the selected pair: the attempt latch, the
single-victim cache admission, canonical ordered accumulation with owner
release, and the CPU-only gate. The time-weighted coverage of candidates is
**unknown** (candidate widths and per-group walls do not exist in evidence);
the instance-count bound is 2×1880/67640 = **5.56% max group coverage** even
if every candidate were attempted.

## B02 — Evidence coverage inventory

Machine-readable: `results.json → b02_evidence_inventory` (per-arm, per-record
presence flags derived from actual native records).

**Available** per measured request / grouped call / layer: candidate counts and
selection positions; expert-group counts; routed-row counts; selected pair
widths and dimensions; grouped-call and pair walls; preparation, helper
creation, worker configuration, acquisition, synchronization/join,
accumulation, canonical continuation and release spans; outcomes and
completeness gates.

**Does not exist** (must not be reconstructed from guesses): per-group
execution wall times; unselected candidate identities/widths; per-group cache
states; computational workloads (FLOPs/MACs/token-level work); refusal reason
codes; per-group routed-row distribution within a call.

Measured overhead decomposition (340 completed pairs, mean pair wall 1.4419 ms,
mean 21.98 pair rows, per-expert widths 8–16): fixed per-attempt overhead
≈ **2.03%** of pair wall; acquisition 4.89%; completion join 12.69%; helper
creation 1.12%; ordered accumulation 0.65%. Helper body (85.96%) and caller
body (79.58%) are concurrent and are never summed.

## B03 — Conditional economic model and break-even

Model (used only under explicit independence and non-overlap assumptions):

    net whole-prefill benefit = affected baseline elapsed-time share (c)
                              × achievable reduction in affected work (r)
                              − additional normalized overhead (o)

Scenario grid: 3 coverage × 4 reduction × 3 overhead classes = 36 rows, each
tagged with input classes and a double-counting control (levels are never
summed; concurrent spans never added; the bound row never mixes group-coverage
with savings). Results (`results.json → b03_economic_model`):

- **Break-even coverage for the 1% hurdle:** 4.567% at measured pair
  efficiency (21.89%); 23.072% at measured selected-call efficiency (4.33%);
  2.000% only under the hypothetical idealized two-body efficiency (50%).
- **Current-policy impossibility (bounded):** the selected pair's entire wall
  is 0.5167% of prefill; making it free still falls **1.94×** short of 1%.
  Selected-pair coverage alone can never reach the whole-prefill hurdle, even
  at zero cost — the assignment's required demonstration.
- **Best favorable bound:** granting the hypothetical uniform-rows
  all-candidates coverage construct (3.562% of prefill wall) at the measured
  21.89% efficiency nets **0.780% < 1%**. Clearing the hurdle would require
  candidate time distribution >1.5× uniform AND near-ideal parallel
  efficiency simultaneously; no measured evidence supports either.

The measured reductions (21.89% pair, 4.33% call) enter as sensitivity inputs
only; they are not predictions for unmeasured cooperation, and no scenario
presents a hypothetical row as measured.

## B04 — Architectural alternatives (research only)

Register: `results.json → b04_alternatives_register`. Four alternatives, each
documented with mechanism, potential coverage, required assumptions, known
economic constraints, missing measurements, correctness/resource-conservation
obligations, and evidence sufficiency:

1. **Utilize currently eligible work** (attempt more of the 1540 unattempted
   candidates within the same call): coverage bounded at 5.56% group-level;
   eligibility unobserved; overhead per extra attempt ≈2% of affected wall;
   insufficient evidence.
2. **Broader structural coverage** (non-adjacent or multi-group cooperation):
   exceeds the current adjacency/shape contract; no eligibility or timing
   evidence exists; separate future authorization.
3. **Amortize repeated setup/coordination overhead:** measured fixed overhead
   is already only ~2% of pair wall; amortization cannot overcome the 1.94×
   zero-cost shortfall.
4. **Preserve canonical ordering and cache ownership while cooperating:** a
   correctness precondition for any variant, not an economic lever by itself.

None is sufficient to justify investigation on current evidence. Multiple-pair
execution, persistent workers, dynamic workforce coordination and CPU–Metal
coordination remain separately authorized future work under the C32/C33
boundary; none is implemented or authorized here.

## B05 — Disposition: NO-GO

Two or more independent grounds, all bounded or measured class:

1. current-policy-impossibility (bounded): 0.5167% < 1% even at zero cost.
2. selected-call-hurdle-miss (measured): 4.33% < 5% screening hurdle.
3. measured-efficiency-hypothetical-coverage-bound (bounded): best favorable
   construct nets 0.780% < 1%.

The pipeline refuses to emit a disposition resting on hypothetical-class
grounds (`UnsupportedExtrapolation`), so the unknown candidate time
distribution cannot convert into a positive economic conclusion.

**Minimal discriminating experiment — proposed, NOT executed:** if the reviewer
disputes the uniform-rows bound, the smallest discriminating measurement is
observer-only instrumentation of per-candidate width lists and per-group
canonical walls for one measured request per layer class (2 arms × 12 requests,
CPU-only, zero kernel changes), with the completeness gate extended to the new
fields. Prerequisites: separate authorization, engine observer change review,
new native campaign under the C32-01B contract. No experiment beyond the
authorized offline scope was executed.

## Qualification summary

- C32-02A frozen suite retained byte-unchanged: 54/54 OK.
- C32-02B suite: 41/41 OK (`c/campaigns/c32_02b/test_analysis.py`) covering all
  eleven section-9 requirements plus CLI and preservation controls.
- Deterministic regeneration verified (byte-identical double run); native
  evidence digests unchanged; no protected-main or original-checkout impact.

Review-Status: PENDING