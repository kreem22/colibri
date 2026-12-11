# C30e E2.1 B1.1 — actual shutdown during event emission (source preparation only)

Base: `68c80a4c` on `feature-C30E-CCTV`. The deterministic fixture for this
schedule was prepared in `28366f38` as hardening fixture 33
(`t33_shutdown_between_reserve_and_commit`); this B1.1 revision strengthens
its step-7 assertions. No executable was built and no fixture was executed.
Fixture 31 remains separate simulated lifecycle-state injection; this fixture
exercises the real `c30e_cctv_shutdown()`.

## Hooks used by this schedule (compile-gated, minimal)

Both hooks exist only under `C30E_CCTV_TEST_HOOKS` and never write `g_life`:

| Hook | Position | Guarantee when pause is reached |
|---|---|---|
| `C30E_CCTV_TEST_PAUSE_EMIT_BEFORE_COMMIT` | in `emit_tag`, after `reserve_event` returns a real reservation and the event is filled, before commit admission | Producer holds a real outstanding reservation `(pid, seq 0, tag 4200)` |
| `C30E_CCTV_TEST_PAUSE_SHUTDOWN` | in `c30e_cctv_shutdown()`, after the real store `g_life = LIFE_SHUTTING_DOWN` and after `pthread_mutex_unlock(&g_life_lock)` | Admission is really closed; lifecycle mutex is **not** held |

`c30e_cctv_test_shutdown_entered()` reports that real store. Pause waits are
atomic spin/yield loops in the observer; fixture waits are bounded atomic
stage waits (`wait_pause_reached`, `wait_shutdown_entered`, `wait_stage`).

## Deterministic interleaving schedule

1. Main inits the recorder (tier `DETAILED`, ring capacity 8), arms both
   pauses above, and creates the producer thread.
2. Producer registers and calls `c30e_cctv_emit_tag(pid, 4200)`; it reserves
   seq 0 and pauses before commit (`stage` not yet set).
3. Main observes the emit pause, then creates a separate thread calling the
   real `c30e_cctv_shutdown()`.
4. Shutdown thread stores `LIFE_SHUTTING_DOWN`, releases `g_life_lock`, and
   pauses. Main verifies via `c30e_cctv_test_shutdown_entered()` and the
   shutdown pause bit. Admission is now closed by the real implementation.
5. Main releases the producer only. Its commit admission sees
   `SHUTTING_DOWN`, so `emit_tag` returns `C30E_CCTV_BUSY` and abandons its
   own reservation/cursor (seq 0 is consumed, never published). Producer
   signals `stage = 1` and waits at `allow_second`.
6. Main releases the shutdown thread and joins it. Shutdown's
   in-flight/outstanding/active-producer checks refuse destruction because
   the producer is still registered and active: return `C30E_CCTV_BUSY`,
   `shutdown_refusals` increments, `LIFE_ACTIVE` is restored.
7. Before any further publication, main asserts: `c30e_cctv_active(DETAILED)`
   is true (ACTIVE restored), `outstanding == 0`, `abandoned == 1`,
   `committed == 0`, `shutdown_refusals == 1`. The producer is gated, so the
   counters are stable.
8. Main opens `allow_second`; producer emits tag `4201` (seq 1) successfully
   and retires. Main (now collector) binds, collects exactly 1 event, and
   verifies the exact identity `(pid, 1, 4201)`; final accounting is
   attempted=accepted=2, committed=collected=1, abandoned=1,
   outstanding=pending=0, shutdown_refusals=1, and conservation holds.
9. Main unbinds the collector, frees the sink, and completes quiescent
   `c30e_cctv_shutdown()` with `C30E_CCTV_OK`.

## Failure-path review

All waits between thread creation and joins use bounded `CHECK_SOFT`, never
early `return`. Both hook pauses are released unconditionally before any
join, and `allow_second` is set before joining the producer, so a failed
wait cannot deadlock a stack-owned worker. Hook state is reset after the
worker joins. If the producer thread cannot be created, no pause is armed
against it and no shutdown thread is started. The fixture's sink is created
and freed on the main thread only.

## Prepared standalone commands (not executed)

Syntax-only verification was performed for this revision (see below). The
following build/run commands are prepared for a future, separately
authorized runtime gate and were **not** run here:

```sh
OUT="$(mktemp -d "${TMPDIR:-/tmp}/c30e_e2_1_b1_1.XXXXXX")"
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_TEST_HOOKS=1 \
  -o "$OUT/test_c30e_cctv_hardening" \
  c/c30e_cctv_observer.c tests/test_c30e_cctv_hardening.c -lpthread
timeout 10s "$OUT/test_c30e_cctv_hardening"   # fixtures 16-37; B1.1 is #33
```

Syntax-only checks performed (no linking, no execution):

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

Production files (`c/Makefile`, `c/colibri.c`, `c/qwen36.c`,
`c/backend_metal.mm`) are unchanged. B1.2 was not begun. Stopping for
independent source review; no runtime or sanitizer claim is made.
