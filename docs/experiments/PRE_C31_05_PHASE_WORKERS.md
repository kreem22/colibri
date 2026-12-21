# PRE-C31-05 — opt-in phase-aware worker-budget prototype

Experimental only. This branch is not a production default and is not to be
merged into the protected feature or accepted review branches.

## What changed

Two files in `c/` plus a focused model-free test:

- `c/phase_workers.h` — opt-in helper. Reads `COLI_PHASE_WORKERS=<prefill>/<decode>`
  and optional `COLI_PHASE_VERIFY=decode|prefill` (default `decode`). With the
  variable unset, or on any invalid/unsupported value, every helper is a no-op
  and a diagnostic is printed; existing behavior is unchanged.
- `c/qwen36.c` — include the helper; initialize it once in `main()` immediately
  after `coli_omp_tune_threads()` (so the startup ICV is captured before model
  scratch is sized); set the prefill budget at the real prefill boundaries; set
  the decode budget at the decode/verify phase transitions (`q36_perf_phase()`
  and the mux decode path); restore the startup budget at each request end.

Nothing else: no thread is created, destroyed or bound by this code. libgomp
owns the pool; the only operation is the standard runtime call
`omp_set_num_threads()` on the engine thread (an API whose effect is immediate).

## Phase classification (explicit)

| Phase | Boundary in source | Budget |
|---|---|---|
| Prefill | `q36_serve_start()` around `g_q36_prefill_timing = &prefill_timing`; also the `generate()` and cache-qualification prefill calls | `prefill` |
| Ordinary decode | `q36_perf_phase(Q36_PERF_DECODE)` (single-row `step`), `q36_step_rows()` (mux) | `decode` |
| Speculative verification | `q36_perf_phase(Q36_PERF_VERIFY)` before `step_ex(..., S, ...)` | `COLI_PHASE_VERIFY`: `decode` by default, `prefill` optional — never an implicit classification |
| MTP draft (MTP stays off in PRE-C31) | `q36_perf_phase(Q36_PERF_MTP_DRAFT)` | `decode` (decode-shaped) |

The default `verify=decode` deliberately matches the condition under which
PRE-C31-04 measured the pattern-decode gain: lookup was enabled and its
verifies were part of the decode metric. Choosing `verify=prefill` is a
sensitivity arm, not a change to this prototype's default.

## Configuration and limits

- Candidate: `OMP_NUM_THREADS=6 COLI_PHASE_WORKERS=6/4 COLI_PHASE_VERIFY=decode`.
- Both budgets must be integers `1..startup ICV`. The ceiling is mandatory:
  `qwen36.c` sizes `m->attn_sc` from `omp_get_max_threads()` at model load, so a
  larger phase budget would index past that scratch. Values above the ceiling,
  non-integers, missing/extra separators and an invalid verify policy are all
  refused with a diagnostic and leave behavior unchanged.
- No model-specific geometry is hardcoded; the variable is generic.
- The canonical defaults (`canonical.sh`, `config.yaml`, `omp_tune.h`) are not
  changed. Unset variable ⇒ exact prior behavior.

## Verification performed (no model launch)

- `c/tests/test_phase_workers.c` — model-free: disabled no-op; 6/4 ICV and real
  OpenMP team size per phase; `verify=decode` vs `verify=prefill`; five
  set→restore cycles with no drift; 12 invalid configurations refused; 6/6
  accepted. PASS.
- `make -C c qwen36` — builds cleanly (only the pre-existing `cblas_sgemm`
  deprecation and unused-variable warnings).
- Model-free startup: no `COLI_PHASE_WORKERS` ⇒ no diagnostic (disabled);
  `=6/4` ⇒ `enabled: prefill=6 decode=4 verify=decode base=6`; `=7/4` ⇒ refused.

## Known limitations

- The PILOT prefetch pthread is created by the engine and may enter its own
  OpenMP regions; its ICV is not switched by this prototype (it uses the startup
  value). It is I/O/router prefetch, not a phase kernel; documented, not hidden.
- `omp_set_num_threads()` controls the requested team, not measured physical
  core occupancy. No power/energy claim is made.
- Only the single-request (`KV_SLOTS=1`) profile used by PRE-C31-04 is
  performance-relevant; mux decode is wired but unmeasured here.
- This is an opt-in prototype, not a scheduler, workforce framework or C19
  Optima implementation; no production default is adopted.
