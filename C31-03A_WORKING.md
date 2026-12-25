# C31-03A — Cooperative Expert Acquisition Feasibility (working record)

**Baseline (verified 2 turns running):** 5d2aba0bfc3abb8532989e5a0af5b3503224940f @
exp/c31-01-cooperative-prefill; tracked tree clean; remote HEAD matches.
Untracked: this file, c/.c30e-cctv-build-config (leftover, untouched).

**Objective:** Can cooperation run on consecutive required experts acquired via
the existing canonical cache-acquisition mechanism (expert_fetch/expert_hold),
instead of relying on prior simultaneous residency?

**Owner's reconciliation (C31-02B):** 240/240 snapshots; 41394 adjacent pairs;
38319 quant/kernel-compatible; 1223 also width 8–16; 0 simultaneously
resident+available. 53 resident-available; 51 quant/kernel-compatible resident;
47 asymmetric; only 3 match measured task shapes (all 1+1). Observer captures
residency before the expert loop, not at dispatch boundaries.

---

## PHASE 1 — SOURCE-GROUNDED FEASIBILITY: COMPLETE

### Mechanism inventory (c/qwen36.c @ 5d2aba0b)
- `expert_fetch(m,layer,eid,&out,hold)` L6470 — under `g_pilot_mx`:
  hit → LRU touch + optional hold; `is_queued` → unlock/sleep(1ms)/retry
  (canonical wait); miss → allocate (n<cap) or `slot_victim` evict →
  `cache_hide` → **unlock** → `load_expert_merged` (outside lock) → **lock** →
  `cache_publish` + pinned + recency → optional hold → unlock.
- `expert_hold` = `expert_fetch(hold=1)` L6537.
- `slot_hold/slot_release` L2240 — atomic `busy`; release-without-hold → abort().
- `slot_victim` L2254 — LRU; **skips eid<0 (loading), busy, pinned** (unless
  allow_pinned); Vulkan-tier expert first.
- All-held abort L6495-6519 — no victim: if any slot loading → unlock/sleep/
  retry; else `exit(1)` "all N expert slots held, none loading".
- Design note L6496: "Only this thread holds (the PILOT worker never does) and
  a moe run holds fewer slots than cap."
- `pilot_realload` L12013 — PILOT load; `slot_victim` (skips held); **gives up**
  if no victim (clears is_queued, L12022). **Never holds.**
- `pilot_worker` L12037 — drains pilot_q → pilot_realload. Never holds.
- `moe_gq_run` canonical loop L8728-8946 — per expert e ascending:
  `expert_hold(e)` → compute → `slot_release(e)`. **Holds exactly one slot.**
- `c31_pair_attempt` L8514 — first two non-empty groups e1<e2; requires BOTH
  resident (`slot_indexed`), not queued, not busy; `slot_hold` both; helper
  thread (3 omp) computes e2, caller (3 omp) computes e1; `c31_cache_commit`
  revalidates; accumulate e1→e2; release both. Refusals incl. NOT_RESIDENT.
- `c31_cache_commit` L8498 — under lock: `slot_indexed(e1)==s1 &&
  slot_indexed(e2)==s2`; adds 2 hits + recency.
- `load_expert_merged` L6137 — GGUF/colibri packed slab or container st_store;
  runs **outside** g_pilot_mx; touches only the target slot; OOM/I/O → exit(1).
- `slot_ensure_allocated` L6028 — OOM → exit(1) (canonical, fatal).

### Canonical capacity
- Gateway RAM plan: "0 expert cache slots/layer, below one token's route;
  starting at 8" (evidence/C31-02B/LAUNCH/gateway.log). No "auto-sized" line →
  engine received cap=8 explicitly. **Canonical cap = 8 slots/layer.**
- floor = max(implicit_cap=8, top_k=8) for qwen36 (openai_server.py L6708).
- Engine auto-sizing (qwen36_cap_for_ram) only when cap<=0 — not used here.

### Eligible configuration (C31-02B)
- No CUDA tier (qt_ready false — quant refusals were reached, not tier).
- colibri container, IQ2_XXS/IQ2_XXS/IQ3_XXS, OMP 6 threads, prefill S>1.
- Only holder in this config: the moe thread (no tier → qt_cpu_misses/xf paths
  inactive; PILOT never holds).

### VERDICT: SAFE to hold two consecutive required experts, cap >= 2.
Canonical cap=8 gives 6 free slots during a pair. Reasoning:
1. **Protection:** A held (busy) → `slot_victim` never selects it → B's
   acquisition (evict/load) cannot evict or corrupt A. PILOT also never evicts
   held slots and never holds.
2. **No new deadlock:** expert_fetch waits (queued, all-loading) are canonical
   sleep-retry loops resolving when loads publish/complete. Acquisition calls
   expert_fetch **outside** g_pilot_mx (it locks internally) → no lock ordering.
   Single mutex, no nesting.
3. **All-held abort unreachable during pair:** needs all cap slots busy/loading
   with nothing publishing. Cap>=2 + single holder + 2 holds → cap-2 >= 0 slots
   remain for victims. A third fetch during the pair does not exist (helper
   computes from held B, caller from held A, neither fetches). cap==2 edge:
   third fetch would abort, but none occurs; after release the loop continues.
4. **Queued B:** canonical wait until PILOT publishes or gives up (is_queued
   cleared) → then hit or self-load. Bounded by I/O completion.
5. **Accounting:** B miss → canonical miss/load/publish (m->miss++, recency,
   ehit). c31_cache_commit adds the pair's 2 hits. Same rules as any fetch.
6. **Output identity:** accumulate A→B (ascending) = canonical loop order.
   c31_expert_body = same ops as canonical per-expert path (existing qual suite
   proves byte-identical for resident case; acquired slots carry same bytes).
7. **Scratch:** unchanged (c31_scratch_bytes <= 64 MB bound).
8. **Memory pressure:** 2 slots occupied during pair (25% of cap=8 layer cache);
   released after. No persistent growth.

### "Second acquisition not safe merely because first succeeded" — risks addressed
- R1 B evicts A? No — A busy, slot_victim skips. [fixture]
- R2 B aborts (all held)? cap>=2 + single holder → no. [fixture: cap==2 edge]
- R3 B queued → wait; PILOT gives up → self-load. Bounded. [fixture]
- R4 B load I/O fail → exit(1), canonical, not acquisition-specific. [source]
- R5 B slot alloc OOM → exit(1), canonical. [source]
- R6 A released mid-acquisition? No — busy until explicit release. [fixture]
- R7 fetch during compute? No — bodies compute from held slots. [source]
- R8 commit fails (slot changed)? Holds keep slot_indexed stable. [fixture]

### Cache-timing changes (separate from correctness invariants)
- B's load evicts a victim chosen while A is held → victim may differ from
  canonical (where A releases before B's load). Recency timestamps shift.
- These change **which expert is resident when**, not the output. Correctness
  invariants (output identity, conservation, no abort/deadlock) are separate.

---

## PHASE 2 — PROPOSED EXECUTION CONTRACT: COMPLETE

Candidate (per assignment), refined against source:
1. Acquire A via `expert_hold` (canonical: hit→hold; miss→wait/load/hold;
   queued→wait). [A secured first]
2. Acquire B via `expert_hold` (same canonical mechanism). [B's evict cannot
   touch held A]
3. Compute independently via existing qualified cooperative mechanism
   (`c31_expert_body` ×2: caller body A + helper-thread body B, 3+3 omp threads
   = existing 6-thread budget; no new workers).
4. Join (completion fence).
5. Accumulate A then B in canonical ascending order (exact numerical order).
6. Release both holds (`slot_release` B, A — order immaterial; conservation).

Invariants:
- I1 A held before B acquisition begins (B cannot evict A).
- I2 Both holds released on EVERY exit path (success, body failure, scratch OOM)
  — conservation; release-without-hold underflow aborts.
- I3 Accumulation A→B = canonical order (numerical identity).
- I4 No expert_fetch call while holding g_pilot_mx (it locks internally).
- I5 cap >= 2 minimum; cap >= 3 preserves "hold fewer than cap"; canonical 8.
- I6 Busy slot → refuse (matches current C31_REF_BUSY eligibility); queued →
  canonical wait (bounded by load completion).
- I7 Post-dispatch revalidation (c31_cache_commit) catches residency surprise.
- I8 No new worker budget (3+3 = existing 6).
- I9 No prefetch — demand-driven; B would be loaded by canonical loop anyway.

Constraints honored: no uncontrolled prefetch, no additional worker budgets, no
persistent scheduler, production eligibility untouched (c31_pair_attempt
refusals unchanged; acquisition stays experimental/isolated).

---

## PHASE 3 — MODEL-FREE QUALIFICATION: COMPLETE

**Result: 51/51 checks pass, normal and ASAN/UBSAN builds, exit 0, no sanitizer
findings.** Evidence: evidence/C31-03A/qual_acquire_run.jsonl,
qual_acquire_asan_run.jsonl (+.stderr.txt), BUILD_AND_RUN.md.

**Approach decision:** NO qwen36.c edits (strict isolation). New self-contained
test `c/tests/qual_c31_acquire.c` includes ../qwen36.c (QWEN36_NO_MAIN +
COLI_C31_QUAL_TEST), reusing the qual_c31 harness pattern. The experimental
acquisition orchestrator lives ONLY in the test file.

**Load-step substitution (documented):** the real `load_expert_merged` needs a
container (GGUF packed slab / st_store) — not model-free. The fixture exercises
the real expert_fetch for hit/queued/abort branches, and for the direct-miss
cache logic uses the real primitives in canonical order (slot_victim →
cache_hide → deterministic synthetic fill → cache_publish → slot_hold). The
substituted load step is invariant production code (runs outside the lock,
touches only the target slot, identical whether or not A is held). A guarded
hook in load_expert_merged is noted as an option if the reviewer wants the full
real miss path, but is NOT added (conservative isolation).

**Fixtures (assignment list → coverage):**
1. Two resident experts → real expert_fetch hit ×2, both held. [empirical]
2. One resident + one nonresident → A hit-held; B miss-path primitives +
   synthetic fill; both held; A never victim. [empirical]
3. Two nonresident → both miss-path primitives; A held before B acquired. [empirical]
4. Insufficient cache capacity → cap=1: cannot hold two (single slot); cap=2:
   holds but third fetch aborts/waits (fork). [empirical + source]
5. Queued/in-flight → is_queued[B]=1 + publisher thread; real expert_fetch
   waits then hits. PILOT give-up (clears queued, no publish) → self-load. [empirical]
6. Busy slots → slot_hold[B]; expert_fetch hit returns busy slot (busy=2);
   contract refuses busy pre-hold (matches eligibility). [empirical]
7. Second-acquisition failure → cap=2, A held, B queued, other slot loading →
   wait; loader gives up → B self-load; all-held+nothing-loading → exit(1) (fork). [empirical]
8. Allocation failure → slot_ensure_allocated OOM → exit(1) canonical (source;
   fork + fail-size optional). [source + optional empirical]
9. Hold/release conservation → busy returns to 0 after release; no underflow
   abort; (malloc tracking optional). [empirical]
10. Canonical output + accounting → orchestrator pair compute (c31_expert_body
    ×2, accumulate A→B) == canonical sequential moe_gq_run for a 2-group route;
    hits/recency/ehit accounted. [empirical]

**Build/run (from c/):** see evidence/C31-03A/BUILD_AND_RUN.md.

**Defect found and fixed during qualification (test-fixture bug, not production):**
the queued fixture's publisher thread published expert B into a pre-allocated
slot without accounting the slot in the layer cache (`lc->n` stayed 1 while the
slot index was 1). Production never does this — `pilot_realload` picks its slot
via `s = &lc->slots[lc->n++]` or a victim already within `n` (qwen36.c L12019/
L12023) — so `slot_indexed` rejected the published slot (index >= n), the
waiter's `is_queued` check fell through to the real miss path, and
`load_expert_merged` dereferenced the absent container (SIGSEGV at 0x0,
confirmed in crash report qual-c31-acquire-2026-12-25-184629). Fix: the fixture
publisher now accounts the slot exactly like production before hiding/filling.
Crash report also proves the crash was fixture-side: frames were
load_expert_merged <- expert_fetch <- expert_hold <- test_queued.

---

## PHASE 4 — ECONOMIC ASSESSMENT: COMPLETE

Tool: evidence/C31-03A/economic_reconciliation.py (reuses the strict C31-02B
loader, so definitions match the published analysis). Output:
economic_reconciliation.json.

**Reconciliation with the owner's numbers — exact match:**
- 240/240 snapshots; 41394 adjacent pairs; 38319 quantization/kernel-compatible;
  **1223 width(8–16)+quant-compatible candidate pair-instances**.

**Overlap structure (new):**
- 206/240 snapshots contain >= 1 candidate (avg ~5.9 instances each).
- Max mutually DISJOINT candidate pairs per forward pass (exact path
  independent set): **1018** — overlap costs 205 instances (17%) if only
  disjoint pairs per pass can be attempted.
- 634 unique (layer, e1, e2) identities; 355 recur across >1 snapshot.
- Width shapes: 81 distinct; dominant (9,9) 41, (8,8) 38, (8,9) 35 …
  Only **45/1223 instances are previously measured shapes** (38 (8,8) + 7
  (16,16)); the rest are exploratory.

**Overhead / pressure / disruption assessment:**
1. *Acquisition overhead ≈ 0 incremental I/O.* B is loaded by the canonical
   loop anyway; acquisition only moves B's load earlier (before compute
   starts). Canonical wall: loadA + computeA + loadB + computeB; acquisition
   wall: loadA + loadB + max(computeA, computeB). Same bytes, same disk work;
   the win is the compute overlap. A refinement (loading B concurrently with
   A's compute) would hide B's I/O entirely but was NOT taken — it edges toward
   prefetch and changes cache timing more; the conservative contract keeps the
   load on the critical path.
2. *Memory pressure: transient 2 of cap=8 slots (25%) during the pair*,
   released after; no persistent growth; scratch unchanged (two C31Scratch
   allocs, same as the existing resident pair attempt, <= 64 MB bound).
3. *Cache disruption: bounded.* B's victim is chosen while A is held, so the
   victim identity and recency order can differ from canonical. Worst case is a
   shifted LRU order causing at most one extra miss at a later dispatch;
   partially offset because B ends resident in both schemes. This changes
   *which* experts are resident when, never the output.
4. *Candidate counts ≠ speedup.* Residency at dispatch was 0 for all 1223
   instances in the observation (that is exactly what acquisition removes), but
   kernel_contract, weight_representation, nested_openmp, worker_budget and
   scratch_bound remain unverified for these pairs, and only 45 instances sit
   at shapes with a measured cooperation benefit. The measured benefit itself
   comes from C31-01/02A campaigns; no new performance claim is made here.

**Conclusion:** acquisition overhead, memory pressure and cache disruption do
not structurally eliminate the measured computational cooperation benefit; the
dominant unknowns are the unverified post-check conditions and the shape mix.

## PHASE 5 — PUBLICATION: COMPLETE
evidence/C31-03A/: ANALYSIS.md (feasibility design, findings, qualification
evidence, recommended next action), BUILD_AND_RUN.md, qual_acquire_run.jsonl,
qual_acquire_asan_run.jsonl + .stderr.txt, economic_reconciliation.py +
.json. Implementation (test file) and evidence committed separately. Pushed
only exp/c31-01-cooperative-prefill; protected refs verified unchanged.
STOP for independent review.

**Constraints:** no real model launches; no production eligibility changes; no
C31 scheduler; no C19 expansion; no Metal dispatch; no benchmark redesign; no
feature merge; no CCTV R3 changes; experimental acquisition isolated; if safe
acquisition cannot be established, report blocker and stop.