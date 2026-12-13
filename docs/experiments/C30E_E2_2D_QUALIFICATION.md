# C30e E2.2d — Qualification Record

**Status:** implementation and bounded qualification complete; **stop for
independent review before E2.2e**. All claims below are scoped to the offline
validator and its supplied inputs.

| Binding | Value |
|---|---|
| E2.2d implementation commit | `ad3f392d12c24280bfd94d85c939cd0d43932d33` |
| Earlier E2.2d source commits | `c1b8e5393dca1a4822fe66a8459c765dc9d27752` (initial), `cd9fa33aed175ae30b481f6a6d7404d3adaa9e53`, `f5619ea6766a6c5d9c5c1a7845d2bad61a15fa7c` (evidence only) |
| Branch | `feature-C30E-CCTV` |
| Accepted E2.2c-R2 implementation | `97a4ef6e72fc73fbfec101b857b52c5f048e49f8` |
| Accepted E2.2c-R2 evidence HEAD | `6c85b2576a17584375154af48d5ca8b008b9ad0d` |
| Recorder baseline | `e817e3c5fde0283fa7d975d6894486ae51fe31cd` |
| Contract / profile / provenance | v5 / v5 / v4 |
| Recorder schema | v1 (`c30e-cctv/v1`) |

No recorder source, E1 production file, prior evidence artifact or existing
uncommitted documentation was changed. Only validator source, its fixtures and
new E2.2d evidence were added.

---

## 1. Source, compiler, executables and commands

Exact source and executable SHA-256 bindings are in
`C30E_E2_2D_EVIDENCE/source-and-executables.sha256`. The complete commands,
timeouts, environment, streams, status files, preflight and the preserved
initial invocation error are in `C30E_E2_2D_EVIDENCE/qualification-commands.txt`.
`SHA256SUMS` binds every evidence artifact except itself; its SHA-256 is
`324fcac59e9cb761d9d98706f0cc8d6212368aeaf064e35a13f2da1ddb9258a8`.

Fresh preflight (`resource-preflight.log`, `2026-12-13T05:55:33Z`): Apple clang
21.0.0 (`clang-2100.4.1.1`), target `arm64-apple-darwin27.2.0`, macOS `27.2.0`,
16 GiB physical memory, 47 GiB filesystem free, default 8,176 KiB stack. No
nonstandard stack setting was used. Every build and run had a 60-second hard
timeout.

| Qualification | Build exit | Run exit / timeout | Result |
|---|---:|---:|---|
| Normal validator fixtures | 0 | 0 / 60 s | 108 passed, 0 failed |
| Fail-fast ASan + UBSan fixtures | 0 | 0 / 60 s | 108 passed, 0 failed; no sanitizer report |
| Accepted-recorder manifest compatibility | 0 | 0 / 60 s | PASS after recorder shutdown |
| Aggregate scratch payload measurement | 0 | 0 / 60 s | 58,785,792 bytes (56.062500 MiB) |

The sanitizer build used `-fsanitize=address,undefined
-fno-sanitize-recover=all -fno-omit-frame-pointer` with
`ASAN_OPTIONS=halt_on_error=1:abort_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. The complete 328-line output
of each fixture run is retained in `normal-run.stderr.log` and
`asan-ubsan-run.stderr.log`.

The first build batch failed because an unquoted zsh variable was passed as a
single compiler argument. Those logs and statuses are retained as
`*-initial.*`; they are harness invocation errors, not validator results, and
no qualification claim rests on them. The corrected invocation is the one
recorded above.

---

## 2. Fixture obligations

All **92** existing obligations (v01–v92) are retained and pass unchanged in
scenario and assertion intent. Two were updated only to reflect the new v5
dimension semantics, with their original obligations preserved:

* **v26** now requires the still-unimplemented `C30E_V_DIM_CONSERVATION` to
  exercise `DIMENSION_NOT_IMPLEMENTED` (CLOCK is implemented in v5).
* **v51** now makes CLOCK unqualified through an unsupported domain byte. It
  still asserts RELATIONSHIP is independently qualified, and now correctly
  asserts that an unqualified implemented dimension makes
  `implemented_dimensions_valid` false.

Sixteen focused temporal regressions were added (v93–v108): valid same-clock
intervals with zero/equal timestamps; invalid validity byte, unsupported domain
and unavailable domain; identical domains with unproven scope; cross-producer
established scope; valid lifecycle timing and repeats; contradictory lifecycle
and reversed qualified host-stage intervals; cancellation, recomputation and
missing transitions; reservation time differing from operation time; inferred
and ambiguous bindings; comparable vs incomparable reversals; GPU
completed/published/consumed/discarded separation; unavailable GPU timing and
unqualified/out-of-bound clock-error metadata; no dependency/containment
temporal rule; checked arithmetic boundaries; bounded GPU probe exhaustion; and
diagnostic truncation. Positive fixtures assert actual CLOCK qualification
(`(unqualified_dimensions & C30E_V_DIM_CLOCK) == 0` plus
`implemented_dimensions_valid == 1`), not merely `C30E_V_OK`.

Recorder-manifest compatibility passes.

---

## 3. Semantic decisions

1. The header `timestamp_ns` is a **reservation** timestamp assigned from
   `CLOCK_MONOTONIC` at reservation. It establishes validity, zero/equality and
   scope facts, never operation ordering. `RESERVATION_TIME_NOT_OPERATION` is
   emitted when nonzero reservation values are observed.
2. Clock scope requires both a profile mode and a run-bound provenance
   assertion. A shared run ID or matching domain byte is not shared origin.
   Producer changes do not alter task identity or clock compatibility.
3. `validity_flags` has no documented bit semantics. The profile applies a
   versioned whole-byte acceptance rule only; no bit meaning is invented.
4. Domain 1 and domain 255 are the only supported domains. Unavailable
   timestamps are never converted to zero, and unsupported domains are
   non-definitive.
5. Operation-time comparisons are intra-record only: CPU scheduling interval,
   GPU host-stage chain and GPU execution interval. GPU lane fields are never
   compared with host fields. No conversion, calibration, queue delay, overlap,
   utilization or recoverable time is computed.
6. Clock-error qualification is separate from comparability. Unqualified or
   out-of-bound error metadata downgrades a reversal to UNCERTAIN; it does not
   fabricate an incomparable lane. Definitive reversal requires DIRECT evidence.
7. TASK lifecycle state order is not derived from numeric enum values. The
   three ordering rules that need absolute operation timestamps are explicitly
   reported as coverage limitations because TASK payloads carry only durations.
   Only exclusivity of direct terminal states is decisive.
8. GPU publication, consumption, discard, error and refusal have no timestamp
   fields; they remain separate state facts. Completed does not imply published
   and published does not imply consumed. Missing states are coverage gaps.
9. No dependency type imposes a universal predecessor-END-before-successor-
   BEGIN rule; containment remains attribution. Child durations are neither
   subtracted nor summed into parents.
10. Clock findings qualify only the CLOCK dimension; they never unqualify
    previously qualified identity, sequence, loss or relationship dimensions.
    Execution (`dimensions_evaluated`), interruption (`dimensions_interrupted`)
    and evidence qualification (`unqualified_dimensions`,
    `implemented_dimensions_valid`) stay distinct.

---

## 4. Algorithms, complexity and aggregate resource bounds

Temporal correlation is one bounded pass over `record_valid[]`, reusing the
accepted record boundary and existing task indexes. It uses:

* one bounded GPU command insert per accepted GPU record (open addressing,
  64-probe budget);
* constant-time per-record interval checks using checked subtraction and
  checked uncertainty-bound addition;
* one bounded aggregate pass over task nodes and GPU groups for lifecycle state
  constraints.

For `R` admitted records, `V` task nodes and `G` GPU command groups, temporal
work is `O(64 * (R + G))` time and `O(V + G)` space; there is no sorting, no
recursion and no quadratic observation matching. The retained E2.2c graph work
remains `O(64 * (R + V + L + X))` with iterative `O(V + L)` cycle passes.

The measured **aggregate** scratch payload at configured maxima is
**58,785,792 bytes (56.062500 MiB)**, below the single **64 MiB** ceiling. This
includes every validator dimension; temporal scratch is not a separate
allowance. The temporal contribution is `65,536 × 32` (`v_temporal_slot`) +
`65,536 × 32` (`v_task_time`) + `131,072 × 24` (`v_gpu_slot`) =
7,340,032 bytes. Existing limits (65,536 events/tasks/relationships,
8,192 retained findings, 64-probe budget) are unchanged. Allocation failure,
probe exhaustion, `TEMPORAL_LIMIT` and diagnostic truncation are explicit
fail-closed results that prevent COMPLETE_FOR_PROFILE.

---

## 5. Limitations and non-claims

* No conservation equations and no overall trace completeness:
  `C30E_V_DIM_CONSERVATION` remains unimplemented, so `completeness_established`
  is always false and `TRACE_COMPLETION_UNQUALIFIED` is always emitted.
* **Critical-path eligibility remains UNKNOWN** (`C30E_V_ELIG_UNKNOWN`). No
  critical path, recoverable time, performance optimization or production
  instrumentation was added.
* No GPU/host conversion, new calibration, driver instrumentation or live clock
  sampling. The manifest names no clock origin; comparability is a scoped
  caller assertion, not an authenticated fact.
* Publication, consumption, discard, error and refusal lack timestamp fields;
  their ordering cannot be validated from this schema.
* TASK BEGIN/END/COMPLETED ordering cannot be established from duration-only
  payloads; declared ordering rules remain explicit coverage limitations.
* Producer ordering and event-array position are never used as temporal
  evidence. Unresolved, inferred and unavailable observations never become
  authoritative temporal facts.
* All inputs remain untrusted; offline validation states the absence of
  independent corroboration (`INDEPENDENT_CORROBORATION_ABSENT`) and does not
  claim exhaustive real-world observation.

---

## 6. Downstream consequences for E2.2e

E2.2e must rebuild for contract/profile v5 and provenance v4 layouts and
explicitly interpret: clock qualification independent of relationship
qualification; candidate-only task identities; scoped, unauthenticated
clock-scope and clock-error assertions; and the revised
`implemented_dimensions_valid` meaning. It must not treat this dimension as
temporal completeness or critical-path eligibility, must not convert GPU/host
lanes, and must preserve the INFO limitations enumerated in section 5.
Conservation remains unimplemented; the four recorder conservation equations,
outstanding/pending accounting and loss categories are E2.2e work.

---

**Stop point:** E2.2d is committed and pushed for independent review. Do not
proceed to E2.2e until that review is complete.
