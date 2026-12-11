# C30e E2.1d — Targeted Recorder Correctness Closure (source-only)

Starting point: `7b0d70a5` on `feature-C30E-CCTV`. This change is a targeted
correctness closure of the accepted E2.1c recorder architecture. No redesign,
no new cameras/completion queue/clock calibration/Perfetto/production
integration, no E2.2/E3/E4/C31/Hy4 work. No executable builds, fixture
execution, model launches or service operations were performed; syntax-only
checks are the sole verification. No runtime qualification is claimed.

## 1. Lifecycle admission memory ordering

The admission protocol is:

```
operation:        F_ADD(g_ops_inflight, +1, seq_cst);
                  if LOAD(g_life, seq_cst) == ACTIVE: proceed;
                  else F_ADD(g_ops_inflight, -1, seq_cst); refuse.
shutdown:         STORE(g_life, SHUTTING_DOWN, seq_cst);
                  spin until LOAD(g_ops_inflight, seq_cst) == 0 (bounded);
                  ... verify quiescence, snapshot, free, STORE(g_life, OFF) ...
operation leave:  F_ADD(g_ops_inflight, -1, seq_cst).
```

All four cross-atomic operations are `seq_cst`, so they lie in one total order
`S` (respecting program order). With only acquire/release on two *different*
atomics, the classic store-buffering outcome (operation sees ACTIVE while
shutdown sees zero in flight) is permitted; `seq_cst` forbids it.

### Happens-before / interleaving argument

1. **Operation admitted before shutdown.** If the operation's `LOAD(g_life)`
   reads ACTIVE, that load precedes shutdown's `STORE(SHUTTING_DOWN)` in `S`.
   The operation's increment precedes its own load, hence precedes the store,
   hence precedes shutdown's `LOAD(g_ops_inflight)`. A seq_cst load reads the
   last modification in `S`, so it sees this operation's increment (or a later
   value). Shutdown cannot reach the free while this operation is in flight.
   When shutdown's load finally reads zero, it reads the value produced by the
   operation's `ops_leave` release; that leave synchronizes-with the load, so
   all prior ring accesses happen-before the subsequent `free()`.

2. **Operation attempting admission during shutdown.** If the operation's
   `LOAD(g_life)` follows shutdown's `STORE(SHUTTING_DOWN)` in `S`, it reads
   SHUTTING_DOWN (or the later OFF), decrements the count and returns without
   dereferencing `g_rings`. It can therefore never touch storage that shutdown
   is destroying. If its increment happens before shutdown's inflight load,
   shutdown observes a nonzero count and does not destroy; if after, the
   operation still refuses because the life store already precedes its load
   in `S`.

3. **Shutdown refusal and restoration.** If any quiescence precondition fails
   (in-flight operations, outstanding reservation, bound collector, live
   producer, head != tail), shutdown stores ACTIVE (seq_cst) before unlocking
   and returning BUSY/INCOMPLETE, and increments `shutdown_refusals`. Because
   that restoring store follows the SHUTTING_DOWN store in `S`, no admitted
   operation is stranded; operations attempted in the window see SHUTTING_DOWN
   and refuse, and operations after restoration see ACTIVE and proceed. The
   failed shutdown has freed nothing.

4. **Successful destruction.** Only after all preconditions hold does the
   shutdown path snapshot accounting, free the event store and ring array, and
   store OFF. No operation can be admitted after SHUTTING_DOWN and before OFF,
   and every operation admitted before it is accounted in the in-flight count
   that shutdown drained; therefore no ring access can race the free.

5. **Reinitialization.** `init` holds `g_life_lock`, requires `LIFE_OFF`, and
   publishes fresh pointers before storing ACTIVE. A stale refused operation
   cannot re-enter: it only dereferences rings on an ACTIVE load that occurred
   before destruction. Fresh operations observe the new ACTIVE store and the
   new pointers, which were written before it under the same mutex.

Shutdown remains bounded: the spin is capped; a stuck hot-path operation
causes a BUSY refusal with ACTIVE restored, never an unbounded wait. The
publication hot path takes no mutex (only atomics).

## 2. Rejected operations cannot modify legitimate ownership

`c30e_cctv_commit_event` now validates, in order: (1) ring exists, (2) caller
owns the id (`owner_token`), (3) the event is non-NULL and is *exactly* the
ring's `open_reservation`, (4) only then the event's producer id and the busy
gate. Every rejection returns INVALID, increments the out-of-band
`owner_violations`, and touches no busy flag, reservation pointer, outstanding
counter, ring counter or cursor. NULL commits and absent reservations no
longer decrement `g_outstanding` (no underflow). The only abandonment paths
that roll back `reserve_next` are retirement-with-reservation and the defensive
commit-after-retire branch, restoring the cursor invariant
`reserve_next == head` (+1 while open).

`c30e_cctv_reserve_event` validates ownership before touching *any*
producer-owned counter or cursor; unauthorized attempts increment only the
global `owner_violations`. Capacity/retired/conflict drops are charged only to
the legitimate owner's atomic ring counters and advance the loss epoch.

## 3. Synchronized diagnostics, accounting and epoch

- All producer/collector counters and `retired` are atomic. `get_stats` enters
  the same admission gate; if the recorder is not admitting it reports only
  global counters. Snapshots taken while active are individually coherent;
  conservation holds exactly at quiescence. `get_manifest` and
  `get_final_stats` copy under `g_life_lock`; the final snapshot is taken
  immediately before destruction.
- `shutdown_refusals` counts BUSY/INCOMPLETE returns and is restored-to-ACTIVE
  only; OFF/non-initialized shutdown is a successful, uncounted no-op. An
  event attempt while not admitting is counted as `attempted` +
  `dropped_shutdown` (explicit OFF semantics) and advances the epoch.
- The loss epoch increments once per event lost to capacity, retired access,
  ownership conflict, shutdown admission or explicit discard. It does not
  advance for invalid ids, registration admission/allocation failures or API
  misuse. Stats carry the exact 64-bit count; the header view saturates at 255.
- Allocation injection is compile-gated behind `C30E_CCTV_TEST_HOOKS`; index 1
  fails the ring-descriptor calloc, index 2 the event-store calloc. The unused
  `config.inject_alloc_failure` field was removed.

## 4. Fixture expectations (reviewed against implementation, not executed)

| Fixture | Deterministic expectation |
|---------|---------------------------|
| 16 | 6-event batches over a capacity-8 ring (7 usable) with a 2-party handshake: collection forced between batches while producer active; 18 checked OK emissions, 18 exact identities, wraparound/reuse, no duplicates. |
| 22 | Sink A,B,C; expected {A,C} -> unexpected=1, missing=0; expected {A,C,D(absent)} -> unexpected=1, missing=1; duplicate A on a clean sink -> DUPLICATE, duplicates=1 with missing=unexpected=0; complete set still verifies OK. |
| 24 | Injection index 1 -> NOMEM after first calloc; index 2 -> NOMEM after second; tiny budget -> NOMEM; dropped_allocation == 3; then valid init and shutdown. |
| 26 | Wrong-thread reserve returns NULL; attempted/accepted/outstanding/capacity/retired/conflict ring counters unchanged; owner_violations +1; owner's later emit succeeds and verifies. |
| 27 | Wrong-thread commit and wrong-thread NULL commit refused (+2 violations, no mutation); owner's wrong-pointer and NULL commits refused (+2, reservation intact); owner's correct commit OK; committed=1, abandoned=0, outstanding=0, owner_violations=4. |
| 28 | Transfer refused while reservation outstanding; accepted after commit; old owner's reserve refused (+1 violation); new owner's events (seq 0/1) verified; new owner retires. |
| 29 | OFF shutdown OK and uncounted; two BUSY then one INCOMPLETE counted (3); final snapshot retains 3; OFF emission counted as attempted=1/dropped_shutdown=1; repeat OFF shutdown uncounted. |
| 30 | 300 capacity drops -> dropped_capacity=300, exact epoch=300; fresh event header epoch=255 (saturating); explicit discard -> lost=1, epoch=301; conservation holds. |

Existing fixtures 2-15 were retained and only extended for the revised
shutdown-refusal accounting and synchronized manifest accessor; no assertion
was weakened. Fixture 10 now verifies the manifest through the synchronized
copy and checks `buffer_capacity_events`.

## 5. Scope and limitations

Unchanged: production files `c/Makefile`, `c/colibri.c`, `c/qwen36.c`,
`c/backend_metal.mm`; `feature-IQ2_XXS` at `ca54aed1`. Deferred/incomplete:
completion queue, clock calibration/Metal conversion, Perfetto conversion,
privacy filtering, trace validation, automatic collector thread, advanced
analysis, production integration, producer turnover beyond the lifetime limit.
Runtime qualification is not claimed; this is source-level closure only.
