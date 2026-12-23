# C31-01A-R1 — Handover

**Assignment:** Real-Workload Eligibility and Integration Closure
**Status:** COMPLETE for the engineering and qualification scope; STOPPED for independent review.
**Branch:** `exp/c31-01-cooperative-prefill`
**Authorized baseline:** `544752f44efa4d9feff3e6a6a8c3782fd80802a5`
**Original implementation:** `7d7241646fc90f6280e42f13f015ee366e9b30b7`
**Implementation commit:** `25e054305ea641cd7cbae31d1fe961c453df1bf7`
**Separate evidence commit:** recorded in `C31-01A-R1/evidence-commit.txt` in the research archive.
**Engineering agent:** GitHub Copilot coding agent; selected custom-agent identity is not exposed.
**Actual engineering model ID:** Not exposed; Auto selects dynamically.
**Engineering provider:** Not exposed; Auto routing.
**Runtime / harness:** Copilot App session in the local experimental worktree; clang/Makefile build and the model-free C qualification harness.
**Reasoning mode:** Not exposed by the runtime.
**Session:** RESUMED.

## Finding reconciliation

- **F01 — Eligibility:** Removed the exactly-two-whole-layer-groups restriction. Only the first two nonempty groups in canonical order are considered for the one permitted pair; later groups are never searched for a substitute. Eligible work continues through remaining groups canonically. Realistic fixture: 256 experts, top-8 distinct routes per token, 9 nonempty groups with gaps and an odd count; the first two groups complete cooperatively and the following 7 complete canonically.
- **F02 — Lifecycle:** Uses a transient, one-shot helper. Synchronization results are checked; output accumulation and provisional resource release require verified completion. No cancellation or persistent worker loop is introduced.
- **F03 — Failure/fallback:** Pre-dispatch refusal releases provisional state before canonical fallback. Post-dispatch computation or lifecycle failure is distinct, is never replayed canonically, and preserves fatal canonical failure behavior if complete output cannot be established.
- **F04 — Cache accounting:** Cooperative resident hits follow the canonical hit accounting, recency, and expert-access marking semantics. Refused admission leaves cache accounting/state unchanged. Cache operations remain caller-owned; the pair admits no additional cache slots. Busy and PILOT-queued slots are refused.
- **F05 — Scratch/kernel contract:** Partial `gq_act_set()` allocation failure frees safely owned activation buffers. Scratch for both experts, quantization allocations, and reachable down-projection storage is checked with overflow-safe arithmetic and the 64 MiB incremental ceiling. Unsupported exact/representation/kernel configurations, insufficient budgets, and nested OpenMP contexts are refused; invoking-thread OpenMP settings are preserved. Aggregate requested team size is at most 6; actual in-kernel team sizes were not measured.
- **F06 — Evidence:** Bounded diagnostics are opt-in. The successful realistic fixture records one attempt, one completed pair, two cooperative groups, seven canonical continuation groups, prefill phase, nine nonempty groups, 10/10 prefix widths, and requested teams `[3,3]`. Disabled/unset execution is canonical and is not counted as a cooperation attempt. No observation-only mode was added.

## Qualification and executable

The final committed source was exported into a unique attempt directory and qualified against canonical outputs built from the committed pre-C31 source. The complete final attempt is:

`~/colibri/Colibri-Research-Archive/C31-01A-R1/attempt-20261223T035058Z-final3/`

The fixture verifies finite and byte-identical output, ordered and complete canonical continuation, input/weight/routing preservation, cache accounting and access marks, partial allocation cleanup, helper creation refusal, successful helper completion, body/join failures, exact-mode refusal, and the worker/scratch bounds. The two intentionally fatal lifecycle controls exited 1 as expected; they did not produce sanitizer reports.

- Normal qualification: **25/25 scenario outcomes matched expectations** (23 passed with status 0; `join-fail` and `fatal-body` terminated with expected status 1).
- Fail-fast ASan/UBSan qualification: **25/25 scenario outcomes matched expectations**, with no AddressSanitizer or UBSan diagnostic. ASan leak detection was disabled; dedicated allocation tracking controls passed.
- Pre-C31 disabled-path comparison: passed for unset and `0` switch values.
- Production executable: built from the experimental commit in the archive's extracted source tree; no model was loaded or launched, no inference was run, no Metal dispatch occurred, and the installed canonical executable was not replaced.
- Build command: `cd <attempt>/source/c && make qwen36 CC=clang METAL=0 C30E_CCTV_ENABLED=0 C30E_CCTV_METAL_ENABLED=0`
- Executable SHA-256: `8f2b5090eb55c2e598e62980c772b9dd7c173fe1677f81dd36d39c94a513e435`

See the attempt's build logs, source and reference hashes, per-scenario normal and sanitizer records, execution-accounting records, and continuity snapshots for complete commands/results and identities. A prior sanitizer launch used invalid `env` option ordering and returned command status 127 before executing scenarios; that failed attempt is retained unchanged. The corrected, fresh final attempt above passed.

## Continuity, limits, and gate

The experimental baseline, original implementation, protected feature baseline, CCTV checkpoint, and PRE-C31 checkpoint remain present locally. The protected remote feature/CCTV/PRE-C31 refs were verified unchanged. No push, merge, protected-branch change, CCTV change, production configuration change, or canonical executable replacement occurred. The pre-existing untracked `c/.c30e-cctv-build-config` was preserved. Earlier research artifacts and failed attempts remain archived.

**C31-01B readiness:** NOT AUTHORIZED. Independent review and subsequent explicit authorization are required. No real-model execution is authorized by this handover. R3 remains STOPPED.

**Remaining limitations:** No real model or GGUF load-path execution was performed; no real inference or performance measurement was performed; requested OpenMP team sizes are not measurements of actual in-kernel teams; ASan leak detection was disabled. The qualification is focused and does not establish race-freedom outside its exercised controls.

**Model launches consumed:** 0.
**Metal dispatches consumed:** 0.
**Blocker:** Independent review before any C31-01B authorization.
