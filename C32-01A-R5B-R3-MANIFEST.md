# C32-01A-R5B-R3 Comprehensive Manifest

## Assignment
C32-01A-R5B-R3 — Complete F02b, F03, F05 outstanding findings from independent review of C32-01A-R5B-R2.

## Base Commit
`edc1581c` C32-01A-R5B-R2: F02a — Require positive joint-observation validity for economic matching

## Implementation Commits
- `fa11ac59` C32-01A-R5B-R3: F02b — Separate joint and per-access observation state
- `94ce5347` C32-01A-R5B-R3: F03 — Discriminating native fixture for joint observation boundary

## Branch
`exp/c31-01-cooperative-prefill` (authorized fork branch)

## F02b — Native Joint-vs-Access Contract Correction

### Problem
The native `c32_econ_cache_result()` latched `cache_observed[side]` on first call, conflating the joint pre-pair snapshot (passed with hit=0, miss=0, load=0) with the first per-expert acquisition-time observation (passed with hit/miss/load transitions). This made joint and per-access state indistinguishable.

### Correction
1. Added `cache_access_observed[2]` field to `C32EconRecord` struct (`c/qwen36.c` line 8129)
2. Modified `c32_econ_cache_result()` to set `cache_access_observed[side] = 1` when any hit/miss/load transition occurs, distinct from the joint pre-pair snapshot
3. Updated JSON emit to include `cache_access_observed` field
4. Added backward-compatible validation in Python parser (`runner.py`): optional field, validated when present
5. Added `cache_access_observed` to `_record_mismatches()` field comparison
6. Updated all test record constructions in `test_runner.py` to include `cache_access_observed: [true, true]`

### Native Qualification (qual_c32_econ.c)
Added `test_cache_access_observation_validity()` verifying:
- Cooperative acquisition with both absent: `cache_access_observed=[true,true]`, miss/load set
- Refusal before acquisition: access observation coherence (observed ⇒ transition, unobserved ⇒ no transition)
- Canonical path with both resident: `cache_access_observed=[true,true]`, hit set

## F03 — Discriminating Qualification Fixture

Added `test_later_position_eviction_discrimination()` to `qual_c32_econ.c`:
- Verifies `cache_joint_observed` is set at the actual selected-pair execution boundary
- Verifies `cache_access_observed` is set when acquisition occurs
- Verifies `selected_position` and `preceding_groups` are recorded
- Discriminates against the old pre-loop observation boundary

## F05 — Comprehensive Manifest with Native Logs

### Qualification Results (all PASS)
| Step | Command | Result |
|------|---------|--------|
| Python py_compile | `python3 -m py_compile runner.py fixture.py test_runner.py` | PASS |
| Python unittest | `python3 -m unittest -v test_runner` | PASS (36 tests, 0 failures) |
| Normal build | `clang -O1 -g ... qual_c32_econ.c` | PASS |
| ASan/UBSan build | `clang -O1 -g -fsanitize=address,undefined ... qual_c32_econ.c` | PASS |
| Normal ZC=0 | `Q36_GQ_ZC=0 qual-c32-econ` | PASS (0 failures) |
| ASan ZC=0 | `ASAN_OPTIONS=... Q36_GQ_ZC=0 qual-c32-econ-asan` | PASS (0 failures) |
| Normal ZC=1 | `Q36_GQ_ZC=1 qual-c32-econ` | PASS (0 failures) |
| ASan ZC=1 | `ASAN_OPTIONS=... Q36_GQ_ZC=1 qual-c32-econ-asan` | PASS (0 failures) |
| SHA256 inventory | `shasum -a 256 qual-c32-econ qual-c32-econ-asan` | PASS |

### Evidence Archive
`~/colibri/Colibri-Research-Archive/C32-01A-R5B-R3/` with verified `checksums.sha256`

### Native Logs
All JSONL native logs archived:
- `c32-normal-zc0.jsonl`, `c32-normal-zc1.jsonl`
- `c32-asan-zc0.jsonl`, `c32-asan-zc1.jsonl`
- `runner-fixtures.stdout.txt`, `runner-fixtures.stderr.txt`
- Build stderr for normal and ASan

## F04 — Binary Isolation Recovery Investigation (NO BINARY MODIFIED)

### Canonical Binary Identity
The canonical production binary SHA-256 `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1` is documented in:
- PRE-C31-03/PREFLIGHT_AND_CONFIG.md and COMPLETION_REPORT.md
- PRE-C31-04/PREFLIGHT_AND_CONFIG.md and COMPLETION_REPORT.md
- PRE-C31-06/PREFLIGHT_AND_CONFIG.md and COMPLETION_REPORT.md
- PRE-C31-07W/before.json and after.json
- evidence/C30E_E2_3C1_M5B/source-sha256.txt
- evidence/C30E_E2_3C1_M5BR2/prelaunch-gate.json

### Current State
- `c/qwen36` (production default): SHA-256 `60f00cb67f3ffc8c0d9721944a635a578236b03ca96fcda9caa37d719bcdc861` — overwritten in R5B-R1
- `c/build/c32-01a/qwen36-experimental` (designated experimental): SHA-256 `f536c4d340dc2839ec412ef2cb7c629adc5ae2eae742596f0c8ad66b67aba1c2` — intact

### Backup Search
Searched archived binary backups:
- C31-01A-R1/attempt-20261223T035058Z-final3/source/c/qwen36: `8f2b5090...` (no match)
- C31-01A-R1/attempt-20261223T034916Z-final2/source/c/qwen36: `8f2b5090...` (no match)
- PRE-C31-12A/attempt-e572a009/source-and-build/c/qwen36: `6f8da2b0...` (no match)
- PRE-C31-12A/implementation/c/qwen36: `7f84d348...` (no match)
- C31-01A-R2/attempt-20261223T043912Z-r1/source/c/qwen36: `03fd4b15...` (no match)

**No verified backup matches the canonical hash `4945ff48...`.**

### Recovery Proposal (FOR OWNER AUTHORIZATION — NOT EXECUTED)
Per reviewer guidance:
1. **Option A (recommended):** Isolated rebuild from protected feature baseline `0c6f18b4` with documented accepted build settings, identity/qualification — not a claim of exact restoration
2. **Option B:** Restore from verified backup — no matching backup found
3. **Option C:** Accept current state as new baseline

**No binary modifications performed.** Owner authorization required before any restoration.

## Preserved Corrections
- F02a (accepted): Joint-observation validity gate for economic matching — unchanged
- F04 (accepted read-only): Binary isolation reconciliation — unchanged

## Restrictions Honored
- Zero real-model launches ✓
- Zero Metal dispatches ✓
- No live campaign initialization ✓
- No watchdog corrections ✓
- No final campaign integration ✓
- No production default changes ✓
- No protected-branch modifications ✓
- No binary modifications ✓
- R3/CCTV remains STOPPED ✓
- STOP FOR INDEPENDENT REVIEW ✓

## Next Action
Independent review of R3 completion. Owner decision on F04 recovery (Option A/B/C) may remain an explicit blocker.