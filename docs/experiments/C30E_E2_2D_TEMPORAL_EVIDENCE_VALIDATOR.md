# C30e E2.2d — Standalone Temporal Evidence and Clock Validator

**Design contract and implementation record.** Implements E2.2d on branch
`feature-C30E-CCTV`, extending accepted E2.2c-R2.

| Binding | Value |
|---|---|
| Accepted E2.2c-R2 implementation | `97a4ef6e72fc73fbfec101b857b52c5f048e49f8` |
| Accepted E2.2c-R2 evidence HEAD | `6c85b2576a17584375154af48d5ca8b008b9ad0d` |
| Recorder baseline | `e817e3c5fde0283fa7d975d6894486ae51fe31cd` |
| Contract / profile / provenance | v5 / v5 / v4 |
| Recorder schema | v1 (`c30e-cctv/v1`) |
| Scope | validator source, fixtures, qualification evidence only |

No recorder changes, no E1 production-file changes, no conservation equations,
no critical-path computation, no performance optimization, no production
instrumentation, no model launches, no service operations, no authentication,
no live inspection, no GPU/host conversion, no new calibration, no driver
instrumentation and no live clock sampling.

---

## 1. What the accepted recorder actually supplies

Read from `c/c30e_cctv_observer.h` and `c/c30e_cctv_observer.c` at the baseline
above; these are facts about the schema, not proposed semantics.

1. `c30e_cctv_event_header.timestamp_ns` (`uint64_t`) is assigned **once**, in
   `c30e_cctv_reserve_event()` (`observer.c:618`) from `now_ns()`, which is
   `clock_gettime(CLOCK_MONOTONIC, ...)` (`observer.c:116-119`). `memset`
   precedes the stamp, and neither commit nor `emit_tag` re-stamps it. It is a
   **reservation/recording timestamp**, not the exact instant of the underlying
   operation, a host-observation receipt time, or an operation begin/end.
2. `header.clock_domain` is one byte. The only enumerated values are
   `C30E_CLOCK_HOST_MONOTONIC = 1` and `C30E_CLOCK_UNAVAILABLE = 255`
   (`observer.h:104`). There is **no** GPU-device clock domain in the schema.
3. `header.observation_grade` is
   `C30E_GRADE_DIRECT = 1`, `INFERRED = 2`, `UNAVAILABLE = 3`
   (`observer.h:105`). The recorder writes DIRECT unconditionally.
4. `header.validity_flags` is a raw byte that the recorder sets to literal `1`.
   **No code or header comment defines any bit meaning.** E2.2d therefore does
   not interpret bits; it applies an explicit whole-byte acceptance rule
   declared by the profile (§3.3).
5. Every family payload time field is schema-only: `observer.c` never writes
   `elapsed_ns`, `scheduled_cpu_ns`, `scheduled_in_ns`, `scheduled_out_ns`,
   `wait_ns`, any GPU stage time, `gpu_time_valid`, `clock_error_ns`,
   `sample_gap_ns`, `duration_ns`, `clock_calibration_error_ns` or
   `overhead_sample_ns`. They are caller-supplied data, not recorder-attested
   measurement, and are admitted only through the accepted evidence boundary.
6. GPU states are `ENCODE=1, COMMIT=2, SCHEDULED=3, COMPLETED=4, PUBLISHED=5,
   CONSUMED=6, DISCARDED=7, ERROR=8, REFUSED=9` (`observer.h:126-130`).
   Publication, discard, error and refusal have **no timestamp fields** — only
   state values (and `refusal_reason`).
7. TASK states are `CREATED=1 … GPU_DISCARDED=11` (`observer.h:113-119`). The
   numeric order is **not** a lifecycle sequence.
8. The manifest has no clock-origin or tick-origin field. Two records with the
   same run ID and the same domain byte do not prove a shared clock origin.

Consequences carried into this contract: a valid timestamp of `0` is not
missing; equal timestamps are not invalid; ordering is never inferred from
event-array position or producer sequence; and reservation timestamps are never
used as operation times.

---

## 2. Reused evidence boundary (no second admission path)

The temporal engine reuses the E2.2c accepted boundary verbatim:

* `record_valid[i]` is the authoritative set of structurally admitted records.
  Rejected, truncated, mis-sized, unsupported, run-mismatched, duplicate,
  conflicting, out-of-order or ambiguous-wrap records remain excluded.
* Each admitted record is recovered with the same bounded `v_copy_event()`.
* Logical task identity is `(run_id, task_id)`; producer id is provenance, not
  identity. A producer change neither creates a different task nor makes two
  clocks incompatible.
* Task resolution uses the existing bounded task index. Only a direct TASK
  observation with an unambiguous validated context binding is authoritative.
  Candidate-only, inferred, unavailable or context-ambiguous observations are
  retained as non-authoritative evidence and cannot establish a definitive
  temporal fact.
* Parent/containment and dependency edges are read from the accepted graph but
  are **never** converted into temporal constraints.

A temporal finding never re-admits a record that graph validation rejected, and
never turns an inferred or unavailable observation into an authoritative one.

---

## 3. Versioned temporal rules

### 3.1 Clock scope — required for comparison

`profile.clock_scope`:

| Value | Meaning |
|---|---|
| `C30E_V_CLOCK_SCOPE_NONE` (0) | No cross-record comparison is licensed. Per-record format checks still run. |
| `C30E_V_CLOCK_SCOPE_PRODUCER` (1) | Cross-record comparison only inside one `producer_id` of the declared run. |
| `C30E_V_CLOCK_SCOPE_RUN` (2) | Cross-record comparison across producers of the declared run. |

Comparability is **not** established by a matching domain byte or a shared run
ID. It additionally requires a well-formed, run-bound provenance assertion
`clock_scope_comparable == 1` from a nonzero source. Missing or unproven scope
emits `CLOCK_SCOPE_UNPROVEN`; every cross-record relation is then
`INCOMPARABLE`, never a contradiction and never a zero.

### 3.2 Supported domains and availability

`profile.supported_clock_domains` is a versioned bitmask:
bit 0 = `C30E_CLOCK_HOST_MONOTONIC`, bit 1 = `C30E_CLOCK_UNAVAILABLE`.
An admitted record whose domain bit is absent emits
`CLOCK_UNSUPPORTED_DOMAIN` (WARNING, non-definitive). A supported
`C30E_CLOCK_UNAVAILABLE` domain emits `TIMESTAMP_UNAVAILABLE`; its value is not
compared and is never treated as zero. No GPU device domain exists in this
schema, and none is added.

### 3.3 Validity declaration (no invented bit meanings)

`profile.validity_policy`:

| Value | Rule |
|---|---|
| `C30E_V_VALIDITY_BASELINE` (0) | Accept only the recorder-baseline whole byte `validity_flags == 1`. A different byte is `TIMESTAMP_VALIDITY_INVALID` (ERROR). This is a whole-byte acceptance rule; **no bit semantics are asserted**. |
| `C30E_V_VALIDITY_UNSPECIFIED` (1) | Accept any byte but emit `TIMESTAMP_VALIDITY_UNSPECIFIED` (WARNING); the timestamp remains `UNCERTAIN`. |

### 3.4 Timestamp classes

Supported domain + accepted validity + comparable scope gives `COMPARABLE`.
Anything else is one of `MALFORMED`, `UNAVAILABLE`, `INCOMPARABLE` or
`UNCERTAIN`, each with its own finding and severity. Zero and equal values are
preserved as facts; no rule treats them as missing or contradictory.

### 3.5 Operation vs reservation time

The header timestamp is **reservation time**. It is used only for domain,
validity, zero/equality and scope facts. It is never used to order task
lifecycle states, to order one task against another, or to assert an impossible
operation ordering. Emitting `RESERVATION_TIME_NOT_OPERATION` (INFO) records
this limitation whenever reservation values are observed.

### 3.6 Operation timestamps and intervals

Only payload fields can carry operation times. Comparisons are permitted only
within one admitted record (so no cross-record quadratic matching), in a
supported host domain, with accepted validity, with DIRECT grade for a
definitive result, and under an explicitly enabled rule bit:

| Rule bit | Checked field(s) |
|---|---|
| `C30E_V_GPU_RULE_CPU_SCHEDULE_INTERVAL` | `cpu.scheduled_in_ns <= cpu.scheduled_out_ns` (host-monotonic observation, distinct from task elapsed/wall time) |
| `C30E_V_GPU_RULE_HOST_STAGE_ORDER` | `host_encode_ns <= host_commit_ns <= host_scheduled_ns <= host_completed_ns <= host_consumed_ns` |
| `C30E_V_GPU_RULE_EXEC_INTERVAL` | `gpu_start_ns <= gpu_end_ns` (GPU timing lane; never compared to host fields) |

GPU stage and execution checks additionally require `gpu_time_valid == 1`
(`GPU_TIMING_UNAVAILABLE` otherwise) and a run-bound provenance assertion
`gpu_timing_origin_qualified == 1` (`CLOCK_SCOPE_UNPROVEN` otherwise). No
calibration is inferred from either field.

`gpu_start_ns`/`gpu_end_ns` are never compared to host stage values or to CPU
scheduling values. No queue delay, GPU/CPU overlap, exclusive execution time,
utilization or recoverable time is computed.

### 3.7 Clock-error metadata

`profile.clock_error_policy`:

| Value | Rule |
|---|---|
| `C30E_V_CLOCK_ERROR_OPTIONAL` (0) | `clock_error_ns` is data. A nonzero value is treated as unqualified uncertainty: a reversal is `INTERVAL_UNCERTAIN`, never decisive. |
| `C30E_V_CLOCK_ERROR_REQUIRED` (1) | GPU comparison requires run-bound provenance `clock_error_qualified == 1` and `clock_error_ns <= profile.max_clock_error_ns`; otherwise `GPU_CLOCK_ERROR_UNQUALIFIED` or `GPU_CLOCK_ERROR_BOUND_EXCEEDED` and the comparison is non-definitive. |

Clock-error qualification is deliberately **separate** from comparability: a
verified host origin makes the fields comparable, while unqualified or
out-of-bound error metadata downgrades a reversal from `INTERVAL_REVERSED` to
`INTERVAL_UNCERTAIN`. It does not fabricate an incomparable clock lane. A
reversal is decisive only with DIRECT evidence; inferred evidence yields
`INTERVAL_UNCERTAIN`. All differences and uncertainty bounds use checked
arithmetic. A field pair that would underflow or an error bound that would
overflow is `TEMPORAL_ARITHMETIC_BOUNDARY` and is never wrapped.

### 3.8 Lifecycle ordering rules (explicit, not numeric)

TASK rules (`profile.lifecycle_rule_mask`):

* `BEGIN_BEFORE_END`, `END_BEFORE_COMPLETED`, `BEGIN_BEFORE_TERMINAL` are
  declared but **not enforceable from this schema**, because TASK payloads
  carry only durations (`elapsed_ns`, `scheduled_cpu_ns`) and no absolute
  operation timestamps. Requesting them yields
  `TEMPORAL_COVERAGE_MISSING` (a stated coverage limitation), never a fabricated
  timestamp and never a definitive ordering.
* `CANCEL_COMPLETED_EXCL` and `GPU_COMPLETE_DISCARD_EXCL` are state-fact
  contradictions, asserted only when both states are direct, authoritative and
  context-unambiguous; otherwise they degrade to
  `LIFECYCLE_TEMPORAL_UNCERTAIN`.

GPU rules (`profile.gpu_rule_mask`):

* Host-stage order, execution interval and CPU schedule interval are checked
  per §3.6.
* `COMPLETED_PUBLISHED` and `PUBLISHED_CONSUMED` are **presence** rules: a
  missing later state is a `TEMPORAL_COVERAGE_MISSING` limitation, not a
  contradiction. Completed does not imply published; published does not imply
  consumed. There are no timestamps for these states.
* `TERMINAL_EXCL` makes DISCARDED and CONSUMED exclusive for one command under
  direct, qualified evidence.

Repeated observations of the same state are legitimate; repetition alone is
never a conflict. Cancellation, recomputation (`CPU_RECOMPUTED`), discard,
error and refusal are distinct outcomes and are not forced into one linear
sequence.

### 3.9 Relationships are not temporal constraints

No dependency type (`DATA`, `STATE`, `BARRIER`, `RESOURCE`, `POLICY`) imposes a
universal predecessor-END-before-successor-BEGIN rule. Containment remains
attribution, separate from causality. Child durations are neither subtracted
from nor summed into a parent envelope. `TEMPORAL_DEPENDENCY_NO_CONSTRAINT`
(INFO) records this decision.

---

## 4. Findings, qualification and classification

New clock findings are handled by a dedicated clock qualifier so that a clock
problem does **not** unqualify previously qualified identity, sequence, loss or
relationship dimensions. `implemented_dimensions_valid` additionally requires
the CLOCK dimension to be both evaluated and qualified. `dimensions_evaluated`
and `dimensions_interrupted` continue to record execution, not evidence
quality. Allocation failure, probe exhaustion, `C30E_V_FK_TEMPORAL_LIMIT` and
diagnostic truncation are explicit fail-closed outcomes that mark the CLOCK
dimension unqualified and prevent COMPLETE_FOR_PROFILE.

`C30E_V_DIM_CLOCK` is now in `C30E_V_IMPLEMENTED_DIMENSIONS`;
`C30E_V_DIM_CONSERVATION` remains unimplemented. Consequently
`completeness_established` is still always false and `TRACE_COMPLETION_UNQUALIFIED`
is still always emitted: **overall trace completeness remains unqualified**.
`analysis_eligibility` remains `C30E_V_ELIG_UNKNOWN`: no critical path is
computed or licensed, and incomplete lifecycle, dependency and conservation
evidence forbids a recoverable-time claim.

---

## 5. Algorithm and resource envelope

Temporal Correlation is bounded and linear:

* one bounded pass over `record_valid[]` (no re-validation of rejected records);
* one bounded insert/lookup per GPU command into an open-addressed table with a
  64-probe budget;
* constant-time per-record interval checks and per-task aggregates;
* no sorting, no recursion and no quadratic observation matching.

Work is `O(64 * (R + G))` where `R` is admitted records and `G` is GPU command
groups; each task aggregate is `O(V)`. The measured aggregate scratch payload
(including all validator dimensions) is reported in the qualification record
and remains below the single 64 MiB ceiling. Temporal scratch is **not** a
separate allowance.

---

## 6. Downstream constraints for E2.2e

E2.2e must not treat this dimension as temporal completeness or critical-path
eligibility. Conservation remains unimplemented; the four recorder equations
are unchecked here. E2.2e must rebuild for the v5 layouts, interpret clock
qualification independently of relationship qualification, and preserve the
INFO limitations (reservation time, no dependency temporal rule, completed /
published / consumed separation, unenforceable TASK ordering rules).

---

*End of E2.2d design contract. Stop for independent review before E2.2e.*
