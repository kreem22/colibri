# C30e E2.1 Phase B1 — actual-concurrency source preparation (not executed)

Base: `68c80a4c`. This is source preparation only. No executable was linked,
no fixture or sanitizer was run, and the preserved first-execution evidence was
not rerun or modified. Fixture 31 remains **simulated lifecycle-state
injection** and is not substituted for fixtures 32-37.

## Compile-gated hooks

`C30E_CCTV_TEST_HOOKS` adds an atomic bitmask pause mechanism. A pause is
reached only after the real operation at that point:

| Point | Real operation already completed |
|---|---|
| `RESERVE` | `ops_enter` returned admitted |
| `EMIT_BEFORE_COMMIT` | a real reservation was created and filled |
| `COLLECT` | `ops_enter` and collector-owner validation succeeded |
| `SHUTDOWN` | shutdown really stored `LIFE_SHUTTING_DOWN` and released the lifecycle mutex |

`c30e_cctv_test_shutdown_entered()` reports the real store. Hooks do not write
`g_life` except the separate pre-existing fixture-31 forced-state hook. Without
`C30E_CCTV_TEST_HOOKS`, no pause code is compiled.

## Deterministic schedules and expectations

### 32 — actual shutdown vs admitted reserve
Producer pauses inside `reserve_event` after admission. Main starts a thread
calling the real `c30e_cctv_shutdown()`; it stores SHUTTING_DOWN and pauses.
Main releases reserve first: the reservation (`4100`, seq 0) completes; then
releases shutdown. Shutdown observes outstanding=1 and returns BUSY/restores
ACTIVE. Producer commits seq 0 and emits seq 1 (`4101`), retires.
Expected: attempted=accepted=committed=2, abandoned=outstanding=0,
shutdown_refusals=1, exact collection, eventual shutdown OK.

### 33 — actual shutdown between reserve and commit in `emit_tag`
Producer pauses after a real reservation (`4200`) and before commit admission.
Actual shutdown stores SHUTTING_DOWN and pauses. Main releases the producer:
commit admission sees SHUTTING_DOWN, returns BUSY, and `emit_tag` abandons only
its own reservation/cursor. Main then releases shutdown; its active-producer
check returns BUSY/restores ACTIVE. Producer emits `4201` (seq 1) and retires.
Expected: attempted=accepted=2, committed=1, abandoned=1, outstanding=0,
shutdown_refusals=1, exact `(pid,1,4201)` collection, eventual shutdown OK.

### 34 — actual shutdown vs admitted collector
Main preloads `(p,0..2,4300..4302)`. Collector thread binds and pauses inside
`collect` after admission/owner validation. Actual shutdown stores
SHUTTING_DOWN and pauses. Main releases collect: it drains exactly 3, then main
releases shutdown; bound-collector/active-producer checks return BUSY. Collector
unbinds after shutdown joins.
Expected: collected=3, pending=outstanding=0, shutdown_refusals=1, exact
identities, eventual shutdown OK.

### 35 — refusal, publication, concurrent collection, destruction
Producer publishes `4400`, signals stage 1. Main runs actual shutdown to
completion and expects BUSY (active producer). Collector binds and waits;
producer resumes (`4401`, `4402`) and retires while collector concurrently
drains. Expected: all three emissions OK, collected=3, pending=outstanding=0,
shutdown_refusals=1, exact identities, eventual actual shutdown destroys.

### 36 — reinit after actual destruction
First run uses an actual shutdown thread to destroy storage; final snapshot is
attempted=committed=collected=registrations=1. Reninit resets live accounting
and invalidates the final snapshot. Because `g_next_id` resets only on init,
the second producer is id 0, sequence 0, tag `4501`; its final snapshot is
checked independently.

### 37 — concurrent producer/collector slot reuse
Producer and collector run concurrently on a capacity-8 ring (not alternating
batches). The producer retries only capacity-class `EXHAUSTED` results with the
same tag, yielding between attempts; collector loops until 200 events or the
producer is done and no events remain. Expected: accepted=committed=collected
=200, pending=outstanding=0, exact `(pid,0..199,4600..4799)`, conservation.

## Synchronization and failure-path review

Fixtures 32-35 use bounded atomic stage waits and always release hook pauses
and fixture gates before joining created workers. Fixture 34’s collector waits
for explicit unbind permission, preventing a race with shutdown’s bound check.
Fixture 35 sets both producer/collector gates on every post-create path before
joins. Fixture 37’s producer retries are bounded; its collector exits when the
producer is done and a collect returns zero, or at its iteration bound. All
worker-owned sinks are freed only after joins. Once any fixture fails, later
fixtures are skipped by the existing runner logic.

## Prepared (not executed) commands

```sh
OUT="$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_1_b1.XXXXXX")"
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=0 \
  -o "$OUT/t01_compile_off" tests/test_c30e_cctv_compile_off.c
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 \
  -o "$OUT/t02_base" c/c30e_cctv_observer.c \
  tests/test_c30e_cctv_fixtures.c -lpthread
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_TEST_HOOKS=1 \
  -o "$OUT/t03_hardening" c/c30e_cctv_observer.c \
  tests/test_c30e_cctv_hardening.c -lpthread
# Future bounded runs only, under separate authorization:
# timeout 10s "$OUT/t01_compile_off"
# timeout 10s "$OUT/t02_base"
# timeout 10s "$OUT/t03_hardening"
```

Syntax-only verification with `-Wall -Wextra` passed for the observer,
fixtures, header, and runner shell syntax. This is not runtime evidence.
Sanitizers, production integration, and E2.1 acceptance remain future,
separately authorized gates.
