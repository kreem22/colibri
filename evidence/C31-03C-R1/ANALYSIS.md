# C31-03C-R1 — Acquisition Integrity and Qualification Closure (analysis)

**Authorized baseline:** `17ed7f1b6d89102e4db90fe89fd1c4200c65f2d8` on
`exp/c31-01-cooperative-prefill`.
**Implementation commit:** `58eb9edeb299cfbc9e7d4930b3bf8a2c16dad23d`.
**Scope:** the single integrated experimental acquisition path in `c/qwen36.c`
(`c31_acquire_pair_attempt`), its gates, diagnostics and model-free
qualification. No redesign, no new orchestration/scheduler/workforce framework,
no production default change, no eligibility expansion, no model launches, no
Metal dispatches.

## Independent baseline reproductions (before correction)

Harness: `baseline/repro_f01_f02.c` (model-free, includes the production
`qwen36.c` verbatim from the committed baseline), compiled with
`clang -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp -I/opt/homebrew/opt/libomp/include`
and linked `-lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl`.
Executable SHA-256 `440eb5e3c8be77933ade5b37a317766fa8d0c0018f1cf87894bddd31c57ef1f8`.
Raw stdout/stderr: `baseline/repro_baseline_F01_F02.stdout.txt` /
`.stderr.txt`; exit 0.

- **F01:** A=3 absent, B=7 absent, cap=4, `c31_qual_pthread_create_fail=1`:
  `F01 result=C31_REFUSED A.busy=1 B.busy=1 published_A=1 published_B=1`.
  The single `held` flag only covered the initially resident expert(s), so a
  refusal after acquiring both absent experts leaked a hold on each.
- **F02:** same-process `setenv("COLI_C31_DRY","1")` and
  `setenv("COLI_C31_ACQUIRE","1")` after a canonical arm:
  `F02 same_process dry=0 acquire=1 canonical_pairs=0 experimental_pairs=0 pair_delta=0 byte_identical=true`.
  `c31_dry_mode()` cached its first value (0); the previously committed
  comparator reported a pass with zero cooperative execution.

Same harness compiled against the corrected implementation
(`raw/repro_f01_f02_corrected.stdout.txt`, exit 0):
- `F01 result=C31_REFUSED A.busy=0 B.busy=0 published_A=1 published_B=1`.
- `F02 same_process dry=1 acquire=1 canonical_pairs=0 experimental_pairs=1 pair_delta=1 byte_identical=true`.

## F01 — ownership conservation and hold leak closure

`C31Ownership` tracks `s[2]`, `held[2]`, `absent[2]`, `reserved[2]`,
`published[2]`, `free_res[2]`, `victim[2]`, `victim_eid[2]`,
`victim_pinned[2]`, `victim_used[2]` independently per expert. Every
`slot_hold()` performed by the operation is paired with exactly one
`slot_release()` through `c31_owned_release()` / `c31_owned_release_all()` on
every refusal, post-dispatch failure, and completion. `c31_diag.prep_owned_releases`
counts these releases.

All four initial residency combinations (both resident, A resident/B absent,
A absent/B resident, both absent) are exercised for success, deterministic
bounded scratch allocation failure, helper creation failure and reservation
rollback (`f01_r0..r3_*`). Rollback uses explicit flags, never an expert-ID
sentinel: `f01_rollback_victim_eid_zero_admission` (conservative refusal with
victim eid 0 pinned), `f01_rollback_victim_eid_zero_direct` (direct
`c31_owned_rollback` restoring eid 0, index and recency), and
`f01_rollback_absent_victim_minus_one` (free-slot rollback with absent victim
`-1`). `f01_negative_control_detects_leaked_holds` injects the exact baseline
leak and proves the detector flags it.

## F02 — gate evaluation and three-arm qualification

`c31_dry_mode()` and `c31_acquire_mode()` now evaluate the environment on
every call; canonical default remains 0. Each qualification configuration is
executed in an **independent process** with its environment established by
`fork` + `setenv`/`unsetenv` + `execv` before the first runtime evaluation of
`qwen36.c`:

- **A** — canonical, all 9 groups initially resident (`COLI_C31_DRY=0`):
  `pair_completed=0`.
- **A2** — canonical, 7 non-pair groups resident (matched cache state for C):
  `pair_completed=0`.
- **B** — resident-only C31, all 9 groups resident (`COLI_C31_DRY=1`,
  `COLI_C31_ACQUIRE=0`): `pair_completed=1`, positive participation,
  byte-identical to A.
- **C** — acquisition-enabled C31, 7 non-pair groups resident
  (`COLI_C31_DRY=1`, `COLI_C31_ACQUIRE=1`): `pair_completed=1`, positive
  participation, `prep_misses=2`, `prep_loads=2`, `prep_hits=0`,
  `prep_ehit_marks=2`, `prep_owned_releases=2`,
  `canonical_after_pair_groups=7`, `hits=7`, `t_disk>0`, byte-identical to A2.

Realistic distinct top-8 routing: 12 rows, 9 nonempty groups
`{4,11,13,14,15,25,28,30,31}`, 8 distinct experts per row, pair widths 12/12.
Accumulation order trace is `[4,11]` followed by canonical ascending
`[13,14,15,25,28,30,31]` (each group exactly once; no replay).
`positive_participation_gate(0, true) == 0` is asserted, and
`f02_negative_control_detects_missing_execution` runs a matched canonical arm
with zero cooperative pairs and byte-identical output and verifies that the
qualification gate rejects it with exit 3. Direct calls to
`c31_acquire_pair_attempt()` are never counted as integrated runtime execution
in the three-arm comparison.

## F03 — reservation and queue ownership

`c31_admission_locked()` refuses if either pair expert is queued
(`m->is_queued`) or if any layer slot is loading (`eid < 0`), in addition to
the pre-existing simultaneous securability check. Deterministic interleaving
controls through the real cache implementation:
`f03_queued_pair_expert_refusal` (PILOT queue entry + `pilot_realload`),
`f03_in_flight_loading_slot_refusal` (actual `cache_hide` in-flight window),
`f03_pilot_during_experimental_load_no_loss` (`pilot_realload` invoked at the
after-reservation hook while C31's reserved slots are `eid < 0`). Each checks
no duplicate publication, no index loss and hold conservation via
`cache_index_consistent(1)`. No general-purpose reservation framework; PILOT
is not disabled globally.

## F04 — busy slots and representation

Both busy A (`f04_busy_a_refused`) and busy B (`f04_busy_b_refused`) are
refused under `g_pilot_mx` before holds are taken; resident-only
`c31_pair_attempt` and hybrid promotion (`q36_hybrid_promote`, which holds the
slot during copy) remain unchanged. Resident weight pointers are checked in
admission; `c31_pair_ready_locked()` verifies both acquired slots' eids,
`slot_by_expert` index, busy holds and all three `gq_slot_W()` pointers after
acquisition and before dispatch (`f04_post_acquire_pre_dispatch_representation_refused`
on the pread path; skipped on zero-copy where no per-slot `gqe` pointer exists).

## F05 — accounting consistency

For an absent/resident pair, the acquisition path reproduces the canonical
`expert_fetch` access contract: `ehit_mark()` for both pair experts outside
`g_pilot_mx`; for resident experts `m->hits++` and `s->used = ++m->clock` plus
hold; for absent experts `m->miss++`, `cache_hide` + `s->used = ++m->clock`,
`load_expert_merged()` outside the lock, then under `g_pilot_mx`
`m->t_disk += t_read`, `cache_publish`, `pinned`, `s->used = ++m->clock`, hold.
`c31_cache_commit()` (which records two resident hits) is not called here.
Preparation accesses are recorded separately in `c31_diag.preparation`
(`ehit_marks`, `hits`, `misses`, `loads`, `refusals`, `rollbacks`,
`owned_releases`) from `completed_pairs` / `cooperative_groups`.
`f05_refusal_preparation_cost_recorded` shows a helper-create refusal followed
by canonical execution reports nonzero preparation cost (1 hit, 1 miss, 1
load, 2 ehit marks) and final accounting `hits +3`, `miss +1`.

## F06 — allocation and rollback

`c31_slot_ensure_allocated()` is an experimental-only recoverable variant that
returns 0 on allocation failure; canonical `slot_ensure_allocated()` is
untouched and retains fatal OOM behavior for all other callers. Bounded
deterministic fault injection (`c31_qual_slot_alloc_fail`,
`c31_qual_scratch_alloc_fail`) replaces huge allocation requests. Failures
return `C31_REFUSED` with rollbacks and hold release; no canonical fatal exit
occurs inside the experimental operation. On zero-copy mmap mode, no per-slot
weight allocation exists, so the slot-allocation fault control is explicitly
skipped.

## F07 — qualification integrity

- Preserved suites (unmodified sources): `qual_c31_acquire.c` (50 checks),
  `qual_c31_acquire_b.c` (73 checks), `qual_c31_acquire_c.c` (13 checks), all
  normal and fail-fast ASan/UBSan, ZC=0 and ZC=1, exit 0.
- R1 suite `qual_c31_acquire_r1.c`: 41 checks + 1 skip (ZC=0), 39 checks + 3
  skips (ZC=1), normal and ASan/UBSan, exit 0.
- Sanitizer builds use `-fsanitize=address,undefined -fno-sanitize-recover=all`
  and runs use `ASAN_OPTIONS=detect_leaks=0:halt_on_error=1`,
  `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. No sanitizer diagnostic
  appeared in any run. **Sanitizer clean does not prove race-freedom**; the
  concurrency argument is scope-limited to the single-holder invariant and the
  deterministic interleaving controls above.

## Skipped controls (distinct from passing)

1. `f01_r0_reservation_rollback` — both experts resident, no reservation to
   roll back (both ZC modes).
2. `f04_post_acquire_pre_dispatch_representation_refused` — ZC=1 only;
   zero-copy mmap slots have no per-slot `gqe` pointer to clear.
3. `f06_recoverable_slot_allocation_refusal` — ZC=1 only; zero-copy mmap path
   performs no per-slot weight allocation.

## Unverified conditions / limitations

- Real-model launches and Metal/E1 dispatches were not executed (prohibited by
  the assignment). Direct hardware/tier race behavior is not qualified here.
- Multi-holder concurrency (tier/hybrid promotion racing experimental
  acquisition) is outside the established single-holder invariant; admission
  conservatively refuses busy slots and known queued/loading slots.
- Canonical fatal OOM in `slot_ensure_allocated()` was not triggered (no huge
  allocations); it is preserved by source inspection and by routing only the
  experimental path through the recoverable variant.
- ASan/UBSan runs are not a proof of data-race freedom under arbitrary
  concurrent PILOT interleavings.
- Eligibility expansion remains unauthorized; R3 remains STOPPED.
