# C30e E2.1e — Fixture Synchronization and Reservation Closure (source-only)

Starting point: `89abaaa9` on `feature-C30E-CCTV`. Targeted, surgical corrections
to fixture synchronization and to the reserve/commit shutdown interleaving. The
recorder architecture is preserved; no observer features, no production
changes, no completion queue/camera/clock/Perfetto work, no E2.2/E3/E4/C31/Hy4.
Producer turnover beyond the lifetime limit stays deferred.

No executable builds, fixture execution, model launches or service operations
were performed. Syntax-only checks are the sole verification. No runtime
qualification is claimed. The next gate (isolated standalone fixture compile
and execution) requires explicit authorization.

## 1. Fixture 16 — genuine two-phase handshake per batch

Ring capacity 8 gives 7 usable slots; each batch emits 6, so no capacity drop
is possible. Three batches force wraparound and slot reuse. Schedule per batch:

```
producer: emit 6 events -> B1 ack -> B2 ack -> (next batch)
collector:                 B1 ack -> collect exactly 6 -> B2 ack
```

B1 = both participants acknowledge publication; B2 = both acknowledge
collection. The producer cannot start batch N+1 before B2 of batch N. Total:
6 completed barrier generations (2 per batch × 3 batches), asserted via
`hb_generation(&bar) == 6`. Every emission result is checked; all 18 identities
and payload tags are verified.

## 2. Fixtures 26 and 27 — no overlap between negative checks and owner ops

Both fixtures now use three generations, with the owner blocked while the main
thread performs and completes all negative assertions:

- **26**: worker registers -> B1 -> owner blocked at B2 while main performs the
  unauthorized reserve and both stats samples/counter assertions -> B2 releases
  owner -> owner emits -> B3 after emit -> retire. Main joins after B3.
  Expected: unauthorized reserve NULL, owner ring counters unchanged,
  `owner_violations +1`, owner's later emit OK and verified.
- **27**: worker reserves -> B1 -> owner blocked at B2 while main performs both
  wrong-thread commits and all stats assertions -> B2 releases owner -> owner
  performs wrong-pointer, NULL and valid commits -> B3 -> retire. Main joins
  after B3. Expected: refusals do not decrement `outstanding` or publish;
  owner's correct commit succeeds; `committed=1, abandoned=0, outstanding=0,
  owner_violations=4`.

## 3. Fixture 28 — matched barrier generations

The unmatched final barrier is removed. The worker waits exactly once after its
transfer sequence; main arrives exactly once at that barrier and then joins.
`hb_generation(&bar) == 1` is asserted. All main-thread assertions between
`pthread_create` and `pthread_join` use `CHECK_SOFT` so a failure cannot skip
the barrier or the join.

## 4. emit_tag shutdown between reserve and commit

Previously, a shutdown refusal at commit left the just-reserved event as an
unrecoverable outstanding reservation (`emit_tag` returned without publishing
and the caller had no pointer to commit). Now:

- If `c30e_cctv_commit_event` returns non-OK, `emit_tag` calls
  `abandon_own_reservation`, which revalidates owner token and exact reservation
  pointer, rolls `reserve_next` back, increments `abandoned`, clears the open
  reservation and busy gate, and decrements `outstanding`.
- The helper intentionally takes no admission gate: the ring cannot be freed
  while `outstanding != 0` (shutdown refuses on that precondition), so the view
  is stable even during a temporary SHUTTING_DOWN transition. Publication stays
  lock-free; ownership and accounting invariants are unchanged.
- A compile-gated fixture hook (`C30E_CCTV_TEST_HOOKS`) presents SHUTTING_DOWN
  at exactly one commit admission and restores ACTIVE immediately afterwards,
  making the interleaving deterministic. It is never linked into production.

**Fixture 31** (single-threaded, deterministic): first `emit_tag` returns BUSY;
stats show `attempted=1, accepted=1, abandoned=1, outstanding=0, committed=0`
and conservation holds. A second `emit_tag` succeeds (sequence 1, because the
abandoned attempt still counts as accepted), is collected and verified, and
shutdown succeeds. No stranded reservation, no permanent obstruction.

## 5. Fixture failure cleanup

Between `pthread_create` and `pthread_join`, every assertion in fixtures 16/26/
27/28 uses `CHECK_SOFT`: it records the failure but never returns early. All
barrier generations therefore complete on both normal and failure paths, the
worker is always joined, and the stack-resident barrier is freed only after the
join — no background thread can access an expired stack object, and no failed
fixture can contaminate the next one. Error paths in workers perform the same
number of `hb_wait` calls as the success path. `create` failures free the
barrier before returning (no worker exists). `OK(...)` is printed only when no
assertion failed in that fixture.

## 6. Live statistics are not transactional

Each field of `c30e_cctv_get_stats` is read atomically, but the aggregate is not
a transactionally consistent point-in-time view: fields may be sampled on
either side of a concurrent producer/collector update. Exact conservation
assertions therefore require quiescence or explicit synchronization with the
participants — which is why the threaded fixtures use handshake barriers before
sampling. Across lifecycle boundaries: the final snapshot is frozen immediately
before successful destruction; OFF-state event attempts affect live stats
(`attempted` + `dropped_shutdown`) only; a later successful init resets all
live counters and invalidates the final snapshot. Live counters from different
runs must not be compared.

## 7. Scope / limitations

Unchanged: `c/Makefile`, `c/colibri.c`, `c/qwen36.c`, `c/backend_metal.mm`;
`feature-IQ2_XXS` at `ca54aed1`. Deferred: completion queue, clock calibration,
Perfetto, privacy filtering, trace validation, automatic collector thread,
advanced analysis, production integration, producer turnover. Source-level
closure only.
