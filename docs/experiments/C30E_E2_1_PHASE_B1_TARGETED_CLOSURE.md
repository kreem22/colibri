# C30e E2.1 Phase B1 — targeted fixture closure (source preparation only)

Base: `28366f38` (plus `4ed231ea`, the B1.1 step-7 strengthening of fixture
33). Independent review accepted the compile-gated hook architecture and the
principal actual-shutdown schedules. This revision makes only the five
focused corrections below in `tests/test_c30e_cctv_hardening.c`. No observer
code, production file, or first-execution evidence was changed. No executable
was built and no fixture was run.

## 1. Fixture 35 — missed-stage race eliminated

The producer sets stage 2 and immediately continues (emits, retires, stage
3); main's `wait_stage(..., 2)` could therefore time out *because the worker
succeeded too quickly*. Added `wait_stage_at_least()` accepting any stage
`>= 2`, and made both stage waits return immediately on the explicit failure
state `-1` instead of spinning to the bound. Overshoot to stage 3 is now a
pass; `-1` remains a distinct failure.

## 2. Fixtures 35 and 37 — premature collector termination eliminated

Both collectors broke out of their loop when a zero-event `collect()` was
followed by observing producer completion. Events committed between that
zero `collect()` and the completion observation could be stranded. Each
collector now performs a **final drain** after observing producer
completion: it keeps collecting until the expected count is reached or a
collect on the quiescent ring returns zero. The producer signals completion
only after its last emit and retire, so no new events can appear during the
drain, and the drain is bounded by the expected event count.

## 3. Fixture 37 — retry reconciliation

The producer thread independently counts one retry per capacity
(`EXHAUSTED`) refusal it retries with the same tag. The fixture now asserts,
independently of that counter:

- `dropped_capacity == retries` and `attempted == 200 + retries`;
- all other drop categories are zero (`dropped_retired`,
  `dropped_shutdown`, `dropped_conflict`, `dropped_invalid`,
  `dropped_admission`, `dropped_allocation`);
- `abandoned == outstanding == lost == owner_violations ==
  shutdown_refusals == 0`.

If an `EXHAUSTED` result were caused by anything other than ring capacity,
at least one zero assertion or the reconciliation equality would fail.

## 4a. Collector-bind refusal while admission is closed (fixture 33)

While the real shutdown thread is paused after storing
`LIFE_SHUTTING_DOWN` and releasing the lifecycle mutex — and before the
producer is released — main calls `c30e_cctv_collector_bind()` and asserts
`C30E_CCTV_BUSY`. No collector is bound yet at that point in fixture 33, so
the refusal is attributable to the lifecycle state alone. The attempt is
made only after the shutdown pause is confirmed reached, so a failed wait
cannot half-bind and corrupt the later successful bind; the existing final
accounting now also asserts `owner_violations == 0`.

## 4b. In-flight guard isolation (fixture 32, phase A)

Existing fixtures 32–34 release the admitted operation before resuming
shutdown, so their refusals are attributable to outstanding reservations,
a bound collector, or an active producer — **not** used here as proof of the
in-flight guard. Fixture 32 gains a preamble that isolates it:

1. Worker registers a producer, retires it, signals stage 1, then calls
   `reserve_event` on the retired ring and pauses after real admission
   (`ops_inflight = 1`), before any reservation is created.
2. At the pause, every other shutdown precondition is absent by
   construction: `outstanding = 0` (no reservation exists),
   `collector_bound = false` (nothing bound), no active producer (the only
   producer is retired), `pending = 0` (nothing emitted).
3. Main starts the real shutdown, confirms the post-store pause, then
   releases the shutdown pause first and the reserve pause immediately
   after.
4. Shutdown can proceed only after the in-flight reserve leaves; the
   reserve's post-pause ring access (attempted/dropped_retired) is recorded
   in the final snapshot taken at destruction: `attempted =
   dropped_retired = 1`, `accepted = committed = outstanding = pending =
   shutdown_refusals = owner_violations = 0`, shutdown returns `OK`, and
   the recorder is OFF. The fixture then reinitializes and runs its original
   admitted-reserve schedule unchanged.

Residual scheduler dependence, stated explicitly: if the main thread were
descheduled between its two adjacent pause-release stores long enough for
shutdown's bounded 1,000,000-yield spin to exhaust while the worker remains
paused, shutdown would return `BUSY` instead of `OK` and the fixture would
fail loudly on the `OK` assertion — it cannot pass spuriously.

## 5. Bounded failure handling; deterministic vs scheduler-dependent

Bounded waits inventory (all unchanged in bound, strengthened in meaning):
stage waits 2,000,000 yields with immediate `-1` failure exit; collector
loops 5,000,000 iterations; producer per-tag retries 1,000,000; shutdown's
own in-flight spin 1,000,000 yields in the observer. In fixtures 32–35 all
hook pauses and fixture gates are released before any join of a created
worker, including on failed waits and thread-create failures; worker-owned
sinks are freed only after joins.

| Coverage | Kind |
|---|---|
| Fixture 32 (incl. phase A), 33 (incl. bind refusal), 34 | Deterministic pause-ordered schedules against the real shutdown |
| Fixture 35 publication/collection overlap | Scheduler-dependent overlap; exact identities/accounting are timing-invariant, stage-2 overshoot and final drain are now race-free |
| Fixture 37 concurrent reuse | Scheduler-dependent stress; retry *count* is schedule-dependent and is reconciled against recorder counters rather than asserted to a fixed value |

## Verification (syntax-only, no execution)

```sh
clang -fsyntax-only -Wall -Wextra -std=c11 -Ic \
  -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_TEST_HOOKS=1 \
  c/c30e_cctv_observer.c tests/test_c30e_cctv_hardening.c
clang -fsyntax-only -Wall -Wextra -std=c11 -Ic \
  -DC30E_CCTV_ENABLED=1 c/c30e_cctv_observer.c tests/test_c30e_cctv_fixtures.c
clang -fsyntax-only -std=c11 -Ic -DC30E_CCTV_ENABLED=0 \
  tests/test_c30e_cctv_compile_off.c
clang -fsyntax-only -std=c11 -Ic c/c30e_cctv_observer.h
sh -n tests/run_c30e_cctv_fixtures.sh
git diff --check
```

All passed. Production files are unchanged
(`c/Makefile`, `c/colibri.c`, `c/qwen36.c`, `c/backend_metal.mm` show no
diff). Stopping for independent review. Next gate: controlled runtime
qualification.
