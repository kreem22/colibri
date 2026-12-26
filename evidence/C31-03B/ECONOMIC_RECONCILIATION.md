# C31-03B — Cache economics reconciliation (measured)

All numbers below are measured by the test fixture (file-backed synthetic
container, cap=3, resident {A,V1,V2}, real loads), not modeled.

## Quiescent (no background activity)

| scheme | hits | misses | loads | victim at B's load |
|---|---|---|---|---|
| canonical (A released before B) | 1 | 1 | 1 | V1 |
| acquisition (A held during B) | 1 | 1 | 1 | V1 |

A's hold-touch makes A the most recent, so A is never the LRU victim; both
schemes evict the same expert. "Zero incremental I/O" holds for the pair
itself — measured, not assumed.

## Background (PILOT publishes 11, 13 between A's hold and B's fetch)

| scheme | hits | misses | loads | victim at B's load | A after pair |
|---|---|---|---|---|---|
| canonical (A released before B) | 1 | 2 | 2 | A (evicted) | A re-loaded downstream |
| acquisition (A held during B) | 2 | 1 | 1 | 11 (evicted) | A stays resident |

Background loads (pilot_realload): 2 in both schemes (11 and 13).

## Reconciliation of the C31-03A claims

- "Zero incremental I/O": NOT an invariant. It holds for the pair's own
  loads (measured: 1 load each), but once background activity shifts victim
  identities, the downstream delta is ±1 load per shifted victim, with the
  sign depending on the subsequent access order (canonical evicted A here;
  acquisition kept A).
- "Bounded additional misses": measured — the delta is bounded by the
  number of victim-identity shifts (1 here), not by a constant. In the
  quiescent case the delta is 0.
- Modeled costs (C31-03A): transient 2 of cap=8 slots (25%) during the
  pair; no persistent growth; scratch unchanged (<= 64 MiB bound). These
  are distinct from the measured counts above.

## Eligibility reconciliation (1223 vs 45)

- 1223: hypothetical candidate pair-instances from C31-02B snapshots
  (41394 adjacent pairs; 38319 quant/kernel-compatible; 1223 also
  width 8–16).
- 45: candidates matching previously benchmarked pair shapes (38 (8,8) +
  7 (16,16)).
- No runtime eligibility is inferred from either number; eligibility is
  established per-call at runtime by the admission gates (F05).
