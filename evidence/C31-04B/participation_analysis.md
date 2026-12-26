# Participation Analysis — C31-04B Arm B

## Summary Counters
| Metric | Value |
|--------|-------|
| Total attempts | 9080 |
| Prefill attempts | 240 |
| Completed cooperative pairs | 3 |
| Cooperative groups | 6 |
| Canonical continuation groups | 572 |
| Refused | 9077 |
| Post-dispatch failures | 0 |

## Refusal Distribution
| Reason | Count |
|--------|-------|
| phase | 8840 |
| quant_family | 18 |
| prefix_width | 219 |
| All other reasons | 0 |

## Preparation Accounting
| Metric | Value |
|--------|-------|
| ehit_marks | 6 |
| hits | 0 |
| misses | 6 |
| loads | 6 |
| refusals | 9077 |
| rollbacks | 0 |
| owned_releases | 6 |

## Requested Team Configuration
- Requested team sizes: [3, 3]
- Requested aggregate: 6

## Nonresident Participation Analysis

### Conservative Lower Bound on Completed Pairs Involving Initially Absent Experts

**Lower bound: 3 completed pairs**

### Derivation

1. All 6 preparation loads were misses (hits=0, misses=6, loads=6). This means every expert that passed through the preparation path was initially absent (not resident). No already-resident experts were used.

2. All 3 completed pairs succeeded with 0 post-dispatch failures.

3. Since every expert loaded via preparation was initially absent (all misses, zero hits), and all 3 completed pairs involved expert participation through the preparation path, every completed pair necessarily involved at least one initially absent expert.

4. Therefore, the conservative lower bound on completed cooperative pairs involving an initially absent expert is 3.

### Distinction: Completed Cooperative Computation vs Pre-Dispatch Preparation

- Preparation loads (6) represent expert acquisition events, not completed cooperative pairs.
- Completed cooperative pairs (3) represent actual cooperative computation that completed successfully.
- Aggregate preparation loads alone do not establish successful cooperation; the completed_pairs counter (3) with 0 post-dispatch failures establishes actual completed cooperative computation.

### Classification
Cooperation involving initially absent experts: ESTABLISHED (lower bound = 3 completed pairs)