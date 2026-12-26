# C32-00 economic reconciliation correction

The historical
[`C32_ECONOMIC_RECONCILIATION.md`](C32_ECONOMIC_RECONCILIATION.md) is
preserved unchanged. Its phrase “the diagnostic's observed nonempty-group
range is 107–230 rows” is incorrect.

**107–230 is the observed range of nonempty expert-group counts per grouped
call in the C31-05B diagnostic, not a row-width range.** It does not describe
the routed rows in a group, selected-pair rows, total routed rows, or
computational work. The original C32-00 conclusion remains: group-count
coverage is descriptive only and is not proportional to work.

The 206 selected pairs' recorded routed widths sum to 2,280 rows for the
first expert and 2,273 for the second, 4,553 routed-row occurrences total.
Those are selected-pair numerators only; C31-05B has no all-group routed-row
denominator, so routed-row coverage and computational-cost coverage remain
unestablished. C32-01A's new observer records per-call routed-row totals for
future matched screening; it does not retroactively change the historical
C31-05B record.
