# C31-03A — Cooperative Expert Acquisition Feasibility (analysis)

Date: 2026-12-25. Worktree: /Users/creemac/colibri/worktrees/c31-01a @
5d2aba0bfc3abb8532989e5a0af5b3503224940f (exp/c31-01-cooperative-prefill).
Authorization: C31-03A (owner). C31-02B independently accepted.
Working record: C31-03A_WORKING.md (worktree root).

## Question

Can C31 cooperation operate on **consecutive required experts acquired through
the existing canonical cache-acquisition mechanism** (`expert_fetch` /
`expert_hold`), rather than relying on prior simultaneous residency — the
condition the C31-02B observation showed is never met (0 of 1223
width+quant-compatible adjacent pairs simultaneously resident)?

## Verdict

**Feasible.** Holding two consecutive required experts through the canonical
mechanism is safe for cap >= 2 (canonical cap = 8), with no new deadlock, no
all-held abort on the pair path, canonical output identity, and hold/release
conservation — established by source inspection (Phase 1) and a 51-check
model-free qualification (Phase 3). Acquisition overhead, memory pressure and
cache disruption do not structurally eliminate the measured cooperation benefit
(Phase 4). Safe acquisition IS established, so per the assignment's stop rule
there is no blocker to report.

## 1. Source-grounded feasibility (qwen36.c @ 5d2aba0b)

Mechanism inventory and the full risk table (R1–R8) are in C31-03A_WORKING.md.
Key facts:

- `expert_fetch` (L6470): hit → LRU touch + optional hold; `is_queued` →
  unlock/sleep(1ms)/retry; miss → allocate or `slot_victim` evict →
  `cache_hide` → unlock → `load_expert_merged` (outside lock) → lock →
  `cache_publish` + recency → optional hold.
- `slot_victim` (L2254) skips loading (eid<0), busy (held) and pinned slots —
  **a held expert A can never be evicted or corrupted by B's acquisition**
  (R1). PILOT (`pilot_realload` L12013, `pilot_worker` L12037) never holds and
  never evicts held slots.
- The all-held abort (L6495–6519) requires every slot busy/loading with nothing
  publishing; with a single holder and two holds at cap >= 2 it is unreachable
  during a pair (R2) — the pair's compute reads the held slots, it fetches
  nothing (R7).
- Queued B waits on the canonical sleep-retry loop, bounded by load completion
  or PILOT give-up (R3); load I/O failure and slot-allocation OOM remain
  canonical fatal exits, not acquisition-specific (R4, R5).
- Canonical capacity: cap = 8 slots/layer (gateway RAM plan line,
  evidence/C31-02B/LAUNCH/gateway.log; floor max(implicit 8, top_k 8),
  openai_server.py L6708). Two held slots leave 6 for victims.

## 2. Execution contract (candidate, as assigned)

Acquire A via `expert_hold` → acquire B via `expert_hold` → compute
independently with the existing qualified cooperative body (`c31_expert_body`,
3+3 OpenMP threads = the existing 6-thread budget) → join → accumulate A then B
in canonical ascending order → release both holds. Invariants I1–I9 (working
record): A held before B's acquisition; both holds released on every exit path;
accumulation order = canonical; no fetch under `g_pilot_mx`; cap >= 2; busy →
refuse / queued → canonical wait; post-dispatch revalidation unchanged; no new
worker budget; no prefetch. Cache-timing effects (victim identity, recency
shifts) are explicitly separated from correctness invariants.

## 3. Model-free qualification

Test-only harness `c/tests/qual_c31_acquire.c` (new file; includes
`../qwen36.c` with QWEN36_NO_MAIN + COLI_C31_QUAL_TEST; **no production source
modified**; the experimental orchestrator exists only in the test). The real
`load_expert_merged` needs a container and is not model-free; the fixture
exercises the REAL `expert_fetch` end-to-end for the hit, queued-wait and
all-held-abort branches, and substitutes only the disk read with a deterministic
synthetic fill on the direct-miss path (the substituted step is invariant
production code: outside the lock, touches only the target slot).

Coverage (assignment list → 51 checks, all passing, normal + ASAN/UBSAN):

| Fixture | Result |
|---|---|
| Two resident experts | real expert_hold hit ×2, distinct, both held, held slot never victim |
| One resident + one nonresident | A hit-held; B miss-path acquired; A still indexed/held/not-victim |
| Two nonresident | A acquired+held before B; A never victim |
| Insufficient capacity | cap=1: no second hold possible (no victim); cap=2 all-held: canonical exit(1) in forked child |
| Queued / in-flight | real expert_fetch waits on is_queued, holds after publish (waited >= 60 ms); PILOT give-up clears queued without publishing |
| Busy slots | hit path holds busy slot (busy=2), releases back; busy never victim |
| Hold/release conservation | busy 1+1 → 0+0, no underflow, indices stable, recency/ehit accounted |
| Canonical output + accounting | orchestrator pair output **byte-identical** to canonical `moe_gq_run` for a 2-group route; both indexed, released, ehit marked |

Defect found during qualification was **fixture-side, not production**: the
queued fixture's publisher published into a pre-allocated slot without
accounting it in the layer cache (`lc->n`), which production never does
(`pilot_realload` uses `s = &lc->slots[lc->n++]` or a victim within `n`);
`slot_indexed` then rejected the slot and the waiter fell through to the real
miss path (`load_expert_merged` → SIGSEGV at 0x0, crash report
qual-c31-acquire-2026-12-25-184629). Fixed by accounting the slot exactly like
production; documented in the working record.

Evidence: `qual_acquire_run.jsonl` (51/51, exit 0),
`qual_acquire_asan_run.jsonl` + `.stderr.txt` (51/51, exit 0, no sanitizer
findings), `BUILD_AND_RUN.md` (exact commands).

## 4. Economic assessment

`economic_reconciliation.py` reuses the strict C31-02B loader; output
`economic_reconciliation.json`. Reconciliation with the owner's numbers is
exact: 240/240 snapshots, 41394 adjacent pairs, 38319 quant/kernel-compatible,
**1223 width(8–16)+quant-compatible candidate pair-instances**.

- **Overlap vs disjoint:** candidates appear in 206/240 snapshots (~5.9 per
  snapshot). Maximum mutually disjoint pairs per forward pass (exact path
  independent set): **1018** — taking only disjoint pairs per pass costs 205
  instances (17%) to overlap. 634 unique (layer, e1, e2) identities; 355 recur
  across snapshots.
- **Shapes:** 81 distinct width shapes, dominated by (9,9)/(8,8)/(8,9)…; only
  **45/1223** instances are previously measured shapes (38 (8,8), 7 (16,16)).
- **Acquisition overhead ≈ 0 incremental I/O:** the canonical loop loads B
  anyway; acquisition only moves B's load earlier. Canonical wall
  loadA+computeA+loadB+computeB vs acquisition wall loadA+loadB+
  max(computeA,computeB) — same bytes, the win is compute overlap. (Loading B
  concurrently with A's compute would also hide B's I/O, but was not taken: it
  edges toward prefetch and changes cache timing more.)
- **Memory pressure:** transient 2 of 8 slots during the pair; scratch
  unchanged (two C31Scratch allocs, <= 64 MB bound, same as the existing
  resident pair attempt).
- **Cache disruption:** bounded — B's victim is chosen while A is held, so
  victim identity/recency can differ from canonical; worst case one extra miss
  later, offset by B ending resident in both schemes. Changes which experts are
  resident when, never the output.
- **Candidate counts ≠ speedup:** residency-at-dispatch was 0 for all 1223
  instances (precisely the condition acquisition removes), but
  kernel_contract, weight_representation, nested_openmp, worker_budget and
  scratch_bound remain unverified for these pairs, and only 45 sit at shapes
  with a measured benefit. No new performance claim is made.

## 5. Recommended next action

Feasibility is established and isolated. Suggested next step for the owner:

1. **C31-03B (proposed):** verify the remaining unverified post-check
   conditions (kernel_contract, weight_representation, nested_openmp,
   worker_budget, scratch_bound) for the width 8–16 candidate population, and
   qualify the acquisition orchestrator against the real container load path
   (the guarded `load_expert_merged` hook noted in the working record) — still
   model-free or with the accepted canonical model under a separate
   authorization.
2. Only after that, a bounded real-model participation launch to measure
   whether acquired-pair cooperation reproduces the C31-01/02A benefit at
   (8,8)/(16,16)-class shapes — one launch, budget 1, same preflight discipline
   as C31-02B.

No production eligibility change, no scheduler, no merge is proposed.

## Constraints honored

No real model launches; no production eligibility changes; no C31 scheduler; no
C19 expansion; no Metal dispatch; no benchmark infrastructure redesign; no
feature merge; no CCTV R3 changes. The experimental acquisition implementation
exists only inside the test file. Historical evidence preserved untouched
(C31-02B SHA256SUMS still verify).

**STOP — awaiting independent review.**
