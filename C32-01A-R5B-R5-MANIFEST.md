# C32-01A-R5B-R5 Comprehensive Manifest

Assignment: C32-01A-R5B-R5 — Temporal Cache Contract and Canonical Recovery.

Authorized baseline: `55acbbbb6ba1b1ecf79cfe8bbaded9913c4f0d1d`
Implementation commit: `45cce3e9ed58b47004e95dd463cfd7fcde9b9ca4`
Branch: `exp/c31-01-cooperative-prefill` (fork only)

## F01 — Temporal cache observation contract
- Reproduced BEFORE correction with a deterministic file-backed native fixture
  (`test_r5_temporal_eviction_transition`, selected pair `[4,11]`, initial
  cache `{11@slot0, 13@slot1}`, cap=2): canonical acquisition of e=4 evicted
  resident e=11; e=11 then recorded miss/load. Verbatim native record
  `cache_pre_resident=[false,true]`, `cache_pre_slot=[-1,0]`,
  `cache_hit=[false,false]`, `cache_miss=[true,true]`,
  `cache_load=[true,true]`, `cache_slot=[0,1]`.
- Baseline `observer_records()` rejected the legitimate record with
  `Refusal("cache miss/load contradicts joint pre-pair residency")`; corrected
  parser accepts it (`f01-baseline-parser-reproduction.json`,
  `f01-corrected-parser-outcome.json`).
- Smallest source correction confined to `observer_records()` temporal
  reachability checks; joint snapshot immutable, acquisition observations
  independent, causal eviction verified, malformed transitions refused,
  unavailable/historical records excluded, 80% gate and all other validation
  unchanged.

## F02 — Canonical production recovery (COMPLETED)
- Verified candidate and production SHA-256, candidate against original M5B
  historical archive, and no running process using production executable.
- Immutable backup:
  `~/colibri/Colibri-Research-Archive/C32-01A-R5B-R5/production-backup/qwen36-pre-r5b-r5-60f00cb67f3ffc8c0d9721944a635a578236b03ca96fcda9caa37d719bcdc861`
  SHA-256 `60f00cb67f3ffc8c0d9721944a635a578236b03ca96fcda9caa37d719bcdc861`.
- Atomic replacement via same-filesystem temporary file and `mv -f`.
- `c/qwen36` before: `60f00cb6...`; after:
  `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`
  (byte-identical historical canonical). Staged R5B-R4 candidate unchanged.
- Exact rollback procedure in `f02-rollback-instructions.md`.

## F03 — Qualification and binary isolation
- Native normal and fail-fast ASan/UBSan, Q36_GQ_ZC=0/1: exit 0, `failures:0`,
  0 sanitizer diagnostics (not proof of race-freedom).
- Python: `py_compile` exit 0, 42/42 unittest tests OK, analyzer qualification
  exit 0. Native-emitter-to-parser conformance exit 0 for all 4 native logs
  and both arms, including the temporal record.
- Mutation control removing temporal reachability guards: exit 1, 2 negative
  controls fail.
- C31-04A regression exit 0 (287 command records, 8 expected failures, 0
  unexpected exits); C31-05A regression exit 0 (26 PASS commands).
- Canonical numerical preservation: byte-identical finite output; ownership
  conserved (no busy slots).
- Existing experimental binary preserved:
  `c/build/c32-01a/qwen36-experimental` `f536c4d3...`.
- Fresh experimental:
  `c/build/c32-01a/qwen36-r5b-r5-experimental`
  SHA-256 `29c22a9d61d02f8eb4f3e61e574d4572c495fa77f164efe443f57d00092bc2e0`.
- Final campaign identity pins NOT updated (reserved for R5D).

## Evidence
Full archive: `~/colibri/Colibri-Research-Archive/C32-01A-R5B-R5/` with
`completion_report.md`, `commands.txt`, `SHA256SUMS`, baseline reproduction,
corrected native logs, parser/analyzer/mutation outcomes, F02 restoration
record and rollback instructions, failed attempts, and binary identities.

STOP FOR INDEPENDENT REVIEW. This work is not self-accepted.
