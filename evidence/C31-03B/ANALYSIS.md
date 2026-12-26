# C31-03B — Cooperative Expert Acquisition Contract Closure

**Assignment:** C31-03B — close the remaining acquisition safety obligations
(F01–F05) before expanding actual C31 runtime eligibility.
**Baseline:** 89fb19d5cfadf1e45974bb3ab3cdc454fa39b97d @
exp/c31-01-cooperative-prefill (worktree ~/colibri/worktrees/c31-01a).
**Protected refs (verified unchanged before and after):**
feature-C30E-CCTV=0c6f18b4, review/C30E-F01-ownership=9b8a4ad8,
exp/pre-c31-05-phase-workers=2b468176.
**Scope:** test-only. No production source file modified. No production
eligibility expansion. No real-model launches. No Metal dispatches. No
scheduler or persistent workforce framework. R3 remains STOPPED.

---

## F01 — Canonical acquisition fidelity: COMPLETE

The fixture is a bounded file-backed synthetic GGUF expert-packed-v1
container (one layer, 32 experts, IQ2_XXS gate/up + IQ3_XXS down,
HIDDEN=256, INTER=256, ~1.9 MB). It exercises the REAL canonical
acquisition path end-to-end, not a reimplementation:

- `gguf_open` + `gguf_map_experts` (real mapping/validation, real
  `gguf_expert_scales`/`gguf_expert_held`).
- `expert_fetch` hit path (real `slot_indexed` + `slot_hold`).
- `expert_fetch` miss path: `slot_ensure_allocated` (real malloc, real
  OOM->exit(1)) or `slot_victim` (skips busy/loading/pinned) ->
  `cache_hide` -> real `load_expert_merged` (pread I/O on the pread path;
  zero-copy mmap pointers on the Q36_GQ_ZC=1 path) -> `cache_publish` ->
  `slot_hold`.
- `pilot_realload` (the real background loader) for the queued fixture.
- Loaded bytes verified byte-identical to the file's deterministic slabs
  (both pread and mmap modes).

No second implementation of the acquisition algorithm is qualified. The
C31-03A in-memory substitution is retained unchanged (preserved suite).

Controls (73 total, normal build, both ZC modes; 72 under ASan):
container parses, resident bytes match file, hit same slot, miss real
load (miss counted once, indexed, bytes match), victim skips held A,
loading slot never victim, queued real load via pilot_realload (waited,
published, bytes match), accounting (2 hits / 1 miss).

## F02 — Ownership and admission safety: COMPLETE

Admission contract: a conservative single-lock predicate
(`c31b_admission`) evaluates, under g_pilot_mx, whether B can be secured
while A is held — resident, free slot, or an evictable victim excluding
A's slot — before any cooperative dispatch. Unsafe acquisition is refused
BEFORE dispatch and without relying on the canonical all-held exit(1).

Race scope (documented, not assumed): the single-holder invariant — only
the moe thread holds (PILOT never holds; no tier; no CUDA). The predicate
runs under the lock; the subsequent acquisition re-enters the canonical
`expert_fetch`, which re-validates under the lock. Check-then-unlock
sequencing is NOT relied upon: the hold itself is the atomic admission.

Controls: both resident admit; A resident + B absent admit; both absent
admit; full cache with valid victim admit; A held + B queued admit
(bounded wait); insufficient capacity refuse (cap=1, A held — orchestrator
refuses, A untouched); second-acquisition failure refuse (cap=2, A + C
held); queued-forever refuse (no victim); busy-B refuse (pre-hold);
conservation on refusal (no holds taken); allocation failure (canonical
exit(1), forked child; skipped under ASan/ZC=1 — no allocation exists).

## F03 — Combined acquisition and cooperation: COMPLETE

Acquired experts are dispatched through the REAL cooperative helper
mechanism: `c31_helper_once` + pthread_create/join fence, caller body on
the invoking thread, both 3-thread teams (aggregate requested 6),
post-dispatch revalidation via `c31_cache_commit`, accumulation A→B after
verified join, both holds released.

Fixture: realistic top-8 routing (12 rows, 9 nonempty groups, pair = first
two groups in canonical ascending order — e1=4, e2=11 — with the remaining
7 groups all having IDs > 11). Pair experts non-resident -> acquired via
real `expert_hold`; remaining 7 groups processed by the REAL `moe_gq_run`
(canonical continuation).

Controls: pair widths 12; resident bytes match file before dispatch;
pair completed via helper (h.ok, join rc, budget restored); pair
published and released; no replay (pair entries excluded from continuation
routing); continuation finite and BYTE-IDENTICAL to the canonical
reference (all-resident, DRY unset); body-failure path (helper body fails
-> no partial accumulation, holds released, no canonical replay).

## F04 — Cache economics: COMPLETE (measured)

Measured from identical initial cache states (file-backed container,
cap=3, resident {A,V1,V2}):

- Quiescent (no background activity): canonical and acquisition choose the
  SAME victim at B's load (A's hold-touch makes A the most recent, so A is
  never the LRU). Both: 1 hit + 1 miss for the pair. "Zero incremental
  I/O" holds for the pair itself — measured, not assumed.
- Background (PILOT publishes 11, 13 between A's hold and B's fetch):
  canonical evicts A (victim at B's load) -> A re-loaded downstream;
  acquisition keeps A (busy) and evicts 11 instead -> A stays resident.
  Measured: canonical 1 hit + 2 misses; acquisition 2 hits + 1 miss
  (delta = 1 load, sign depends on subsequent access order).

Reconciliation: "zero incremental I/O" is NOT an invariant once background
activity shifts victim identities (measured delta ±1 load per shifted
victim); "bounded additional misses" is measured — the delta is bounded
by the number of victim-identity shifts, not by a constant. Modeled costs
(C31-03A ANALYSIS: 25% transient slot occupancy, no persistent growth) are
distinct from measured counts (above).

## F05 — Remaining eligibility obligations: COMPLETE

The five conditions are call-site conditions, established at the admission
point (before dispatch), independent of residency:

| condition | runtime establishment | reachable refusal |
|---|---|---|
| kernel_contract | c31_pair_attempt L8554 (D,I %16, gq_int_ok) | implied under the pinned quant family + width envelope (D,I %256 => %32); unreachable without violating the quant/width pins — documented, not fabricated |
| weight_representation | L8557 (hb_* == row_bytes*dim) | reachable — REF_REPRESENTATION verified |
| nested_openmp | L8565 (omp_in_parallel) | reachable — REF_NESTED verified |
| worker_budget | L8575 (>=6 threads, thread_limit, procs, !dynamic) | reachable — REF_BUDGET verified |
| scratch_bound | L8585 (c31_scratch_bytes <= 64 MiB) | unreachable for width<=16 (ordered after WIDTH; bound arithmetic verified: 12-row pair = 656 KB << 64 MiB); load-bearing only if the width envelope grows |

The 1223 hypothetical candidates (C31-02B snapshots) vs the 45 candidates
matching previously benchmarked pair shapes (38 (8,8) + 7 (16,16)) is
preserved: no runtime eligibility is inferred from historical snapshot
data; eligibility is established per-call at runtime by the admission
gates.

## Qualification

- C31-03A preserved suite (rebuilt from committed source, normal + ASan):
  50/50 checks pass, exit 0, no sanitizer findings. NOTE: the C31-03A
  narrative (ANALYSIS.md, working doc) claims 51 checks; the committed
  evidence files contain 50 checks. This discrepancy is preserved and
  reported, not silently corrected.
- C31-03B suite (normal, both ZC modes): 73/73 (ZC=0), 72/72 + 1 skipped
  (ZC=1; alloc-failure control has no allocation to fail).
- C31-03B suite (fail-fast ASan/UBSan, both ZC modes): 72/72 pass, exit 0,
  no AddressSanitizer or UBSan diagnostic. ASan leak detection disabled
  (detect_leaks=0); no leak qualification claimed.
- Discriminating controls for F01–F05: 73 checks (normal).
- Concurrency limitations: ASan/UBSan does not prove race-freedom; the
  admission contract's race scope is the single-holder invariant; the
  queued fixture exercises one publisher thread; no TSan run was performed.

## Recommended next action

Independent review of this evidence set. No production eligibility
expansion is authorized by this assignment.
