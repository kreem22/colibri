# E2.3c1-M — Synchronous Metal Computational Camera Installation Contract

**Disposition:** architectural investigation and installation design only. This
document authorizes no implementation, build, model launch, production
execution, camera installation, adapter/recorder/validator change, Makefile
change, Metal execution or optimization. It is the design input for an
independent architecture review; no source file is modified by it.

**Assignment baseline:** `9101218af452e7653d12e8bbb0123ec7714ab2de`
(branch `feature-C30E-CCTV`; local HEAD and `fork/feature-C30E-CCTV` verified
equal before this investigation). All line citations below bind to that
revision.

**Accepted predecessors:** E2.3c1-A-R4 (typed adapter, frozen API),
E2.3c1-Q / -Q-R1 / -Q-R2 / -Q-R2-E (CPU camera installation and qualification;
independently accepted within its bounded offline implementation,
source-placement and evidence qualification scope — recorded in handover §37).
The accepted CPU 805-event allocation plan (726 computational + 3 lifecycle +
76 reserved C30d; 218 unallocated usable slots), the 1,024 physical / 1,023
usable ring, single-producer ownership and the 64 MiB aggregate ceiling are
preserved by this design unless a separately reviewed amendment proves
necessary (§3.5).

**Authority documents read:** handover §§30–36; `C30E_E2_3C1_COMPUTATIONAL_CAMERA_CONTRACT.md`
(initial contract, incl. §4 schema limitations and §5 decomposition);
`C30E_E2_3C1_COMPUTATIONAL_CAMERA_CONTRACT_R1.md` (cameras C7/C8 §2.8–2.9,
capacity §6, adapter-extension sketch §7, E2.3c1-A assignment amendment);
`C30E_E2_3_PRODUCTION_OBSERVER_INTEGRATION_PLAN.md` (§2.1 synchronous-Metal
invariant, §4 data flow, §7 decision 4, §8 rejected alternatives);
`C30E_CPU_METAL_EXECUTION_SURVEILLANCE.md` (§3 Metal reality check and tier
table, §4 trace contract, §5 observer architecture, §7 E1 safety contract);
E1 final decision package row 5 (accepted D1–D4 ordinary pinned path:
registration→submission→Completed→publication→consumer with per-phase
conservation); frozen adapter/recorder/validator headers.

---

## 0. E2.3c1-M0 binding review corrections (superseding)

The independent architecture review accepted the architectural direction
subject to the following binding corrections. They are decisions, not
proposals, and supersede any conflicting detail below (explicitly flagged in
§2.2, §3.3 and §3.4). The M0 implementation and qualification recorded in
handover §38 reflect exactly these corrections.

**0.1 Event budget and profile.** Authorize an additive GPU observation
profile with no more than 16 admitted commands per forward and two admitted
forwards per selected request. Retain the actual ENCODE boundary as a
distinct event, followed by COMMIT, observed COMPLETED, PUBLISHED and
eventual CONSUMED or DISCARDED — but only where those facts actually exist.
Reserve a maximum of five events per admitted command: 2 × 16 × 5 = 160 GPU
events. Preserve the existing 805-event CPU allocation. Total planned
allocation is 965 of 1,023 usable slots, leaving 58 unallocated. Represent
GPU scope closure in bounded external metadata only — do not invent a
closure event or overload an existing event family. The 16-command cap is a
mathematical admission bound independent of total workload multiplicity.
Corrected full-coverage estimates: 2,048 ring slots cannot accommodate this
document's own estimated GPU-only demand of ~4,704 events, so the earlier
"ring amendment (1,024→2,048) is the only path to full coverage" statement
is withdrawn; full coverage remains out of scope at any ring size considered
here. The accepted CPU profile does not impose a 64-row prefill limit: 64 is
the backend chunk limit (`coli_iq2_multi_outcome` batch ≤ 64 and the Qwen
64-row chunking), not a forward-size limit. Actual workload multiplicity is
bound separately during caller installation (M2), not assumed here.

**0.2 Typed GPU constructors.** Implement the smallest additive adapter
extension necessary for synchronous GPU command result and disposition
recording (realized by M0). Preserve the existing CPU API, default
behaviour, statuses, lifecycle guarantees and accepted evidence semantics.
GPU observation requires explicit opt-in profile admission
(`c30e_cctv_capture_gpu_profile_admit`); existing CPU contexts remain
unaffected. Validate all command facts before emission — submission,
observed and effective terminal states, publication, refusal reason,
identity, timing availability and parent ownership. Use explicit translation
between E1 and CCTV enums; do not assume their numeric values are identical
(e.g. `ColiIq2Refusal::TEST_INJECTED = 6` versus schema
`C30E_GPU_REFUSAL_TEST_INJECTED = 7`; `ColiIq2Refusal::UNKNOWN = 0` versus
`C30E_GPU_REFUSAL_NONE = 0` — an E1 unknown refusal translates to schema
NONE only when submission is SUBMITTED, otherwise the outcome is explicitly
incomplete). Unknown or unsupported outcomes remain unavailable or explicitly
incomplete; an unknown terminal is never translated into an observed error or
a successful completion.

**0.3 Admission versus settlement.** Separate admission closure from
settlement closure. When the command cap is reached, refuse new commands
while preserving the reserved terminal capacity and permitting already-
admitted commands to record their subsequent consumption or discard.
Prevent duplicate settlement, stale-token settlement, wrong-context
settlement and settlement against an unrelated forward or parent. If parent
closure or request cancellation leaves unresolved commands, record honest
incomplete metadata; do not fabricate consumption or discard.

**0.4 Multi-dispatch command semantics.** A MULTI command can publish
several output slices. Define command-level disposition only after
reconciling all published output units. Emit CONSUMED only when the complete
published output is consumed, and DISCARDED only when the complete published
output is discarded. Mixed or unresolved dispositions are represented
honestly through bounded metadata, with command-level disposition explicitly
unavailable where necessary. Do not emit both CONSUMED and DISCARDED as
direct command-level facts for the same command — the frozen validator
prohibits this combination (`C30E_V_GPU_RULE_TERMINAL_EXCL` →
`C30E_V_FK_GPU_LIFECYCLE_CONFLICT`, an ERROR finding). Do not infer CPU
recomputation merely from GPU refusal, error or discard; actual fallback
execution belongs to subsequent caller-side observation (M2).

**0.5 Clock authority.** Use checked `CLOCK_MONOTONIC` host-nanosecond
timestamps consistently with the accepted adapter (`capture_now`). The
current backend `mnow()` uses `mach_absolute_time()` converted through the
Mach timebase; its origin must not be assumed interchangeable with the
adapter clock. The future backend trace contract (M1) is specified
accordingly: backend-supplied values are bounded typed facts and, where
durations are needed, checked monotonic deltas within the single backend
clock (deltas are origin-independent); absolute host-stage placement is
performed by the adapter's checked clock or by an explicitly qualified
conversion — never by silently mixing origins. The Metal backend is not
modified in this assignment. Distinguish actual observation timestamps
(payload host-stage fields at the observed boundaries) from recorder
reservation timestamps (header `timestamp_ns` stamped by the recorder at
reserve/commit). GPU device execution interval, the SCHEDULED state and
unqualified clock correlations remain unavailable.

**0.6 Standalone qualification.** Implement focused model-free adapter
fixtures (M0: scenarios t35–t45 of
`tests/test_c30e_cctv_capture_fixtures.c`) covering: successful GPU command
lifecycle; refused and failed command paths; unknown and malformed facts;
multiple output slices and mixed dispositions; the exact 16-command cap and
two-forward capacity; admission closure with pending legitimate settlements;
duplicate and stale disposition rejection; parent and request cancellation;
identity and ownership; loss accounting and privacy; runtime-OFF
noninterference; and frozen validator compatibility using independent
expectations. Preserve all 34 accepted CPU adapter fixture groups and their
existing normal and fail-fast ASan/UBSan qualification. Verify the 965-event
bound and the 64 MiB aggregate resource ceiling using actual allocation
evidence (adapter allocation counters, `aggregate_allocation_bound`,
drained `event_count`), not assumptions. Do not claim whole-request
completeness, device execution duration, critical-path eligibility or valid
recoverable-time estimates.

**0.7 Authorized scope (M0).** Only the capture adapter
(`c/c30e_cctv_capture.c/.h`), additive adapter-owned interfaces, focused
standalone fixtures (`tests/test_c30e_cctv_capture_fixtures.c`), the test
runner, the Metal contract (this document), scoped evidence and the handover
may change. No recorder, validator, schema, `backend_metal.mm`, Qwen
production call site, Makefile or inference-kernel changes. No model
launches, Metal execution or optimization. Commit all manifest-listed
evidence, including ignored log files where required; verify the manifest
against an isolated extraction of the committed Git tree. Push and verify
remote HEAD equals local HEAD. Do not self-accept. Stop for independent
review before M1.

---

## 0R. E2.3c1-M0R independent-review corrections (superseding)

An independent review verified all 13 committed M0 evidence hashes and
independently reran all 45 standalone fixture groups successfully, then
exposed five additional model-free adversarial failures. The M0R
corrections below are decisions, not proposals, and supersede any
conflicting detail in §0 or below. They were applied and qualified before
the M0R record was written (handover §39). No recorder, validator, schema,
Metal backend, Makefile, Qwen production source or inference-kernel change;
no Metal execution, model launch or optimization.

**0R.1 Complete command-fact validation (M0-F01).** The command constructor
validates an explicit, complete fact matrix before any identity allocation,
slot write or emission, mirroring the accepted E1 v2 observation model
(`e1_iq2_op_v2_observe`) with CCTV-native domains: submission/refusal
trichotomy (a refusal reason exists exactly for a not-submitted command);
not-submitted commands carry no terminal, encode, units or stage timestamps;
submission-unknown commands assert only the known covered units and remain
explicitly incomplete; submitted commands carry real units; a contradictory
observed/effective terminal pair (both known and different) is refused;
publication asserts an observed AND effective completion; GEMV/GEMM are
single-dispatch kinds (dispatch multiplicity 1) while only MULTI carries a
slice count; a submitted dispatch has no zero-sized geometry axis; a stage
timestamp exists only for a stage that can honestly have occurred, in
checked monotonic order. Terminal facts are driven by the actual OBSERVED
terminal: a DIRECT observed completion or error is never derived from a
contradictory effective terminal, and an unknown observation stays
explicitly incomplete without fabrication. Production injection facts are
rejected; the fixture-only effective-error injection domain has exactly one
build-gated carrier
(`c30e_cctv_capture_test_gpu_command_result_injected`), which requires the
exact combination (submitted, observed COMPLETED, effective ERROR, injection
flag, not published), preserves the actual observed terminal in the footage
and distinguishes the injected outcome only in bounded metadata
(`commands_injected`; scope metadata version 2).

**0R.2 Complete MULTI reconciliation (M0-F02).** Every legitimate output
disposition accumulates until all published output units are reconciled; a
mixed disposition never terminates reconciliation early. Command-level
CONSUMED or DISCARDED is emitted only for a complete homogeneous
reconciliation; a complete mixed reconciliation marks the command-level
disposition explicitly unavailable (no event; TERMINAL_EXCL is never
violated), and an unresolved reconciliation remains explicitly unavailable.
The aggregate-unit interface cannot distinguish a repeated settlement of one
slice from the settlement of a different slice, so an additive bounded
slice-identity interface is introduced:
`c30e_cctv_capture_gpu_command_settle_slice(ctx, token, slice_id, units,
disposition)` with `slice_id` in 1..dispatch_count and a fixed per-slot
bitmap — a slice settles AT MOST ONCE, so duplicate (including duplicate
partial) slice accounting is refused while the settlement of a different
slice is accepted. An overshoot refusal does not mark the slice. The
aggregate interface is retained for unattributed partial accumulation; both
interfaces share the completion rule and the overshoot bound.

**0R.3 Context-bound GPU tokens (M0-F03).** GPU settlement tokens are bound
to the owning capture identity as well as the command identity. At profile
admission the adapter derives a bounded context tag from its own run/request
identity (capture_id, request_id, request_sequence — random per begin, never
a raw pointer, no global state, no new synchronization, accepted CPU handle
ABI untouched); the token embeds the tag's upper 58 bits and the run-local
command identity's 6 bits (bounded by the 2×16 admission cap). Token
equality therefore implies context-tag AND command-identity equality: a
token retained from a destroyed context can never settle a numerically
colliding command in a subsequent context. Footage task identities, the
existing ownership, parent and forward checks, and the refused-settlement
guarantees (emit nothing; modify no other command's disposition) are
preserved.

**0R.4 Authoritative scope closure (M0-F04).** Admission and settlement
closure are separate authoritative state transitions. Per-forward
settlement closure has the priority: sticky OBSERVATION_FAILURE (set by the
loss path and the identity-exhaustion path; never overwritten by a later
recomputation) > INCOMPLETE (any unresolved or incompletely observed
command: unknown submission, unknown/OTHER observed terminal, or unknown
publication) > OPEN (admission still open or legitimate pending
settlements) > MIXED (additive closure state: fully reconciled with an
explicitly unavailable command-level disposition) > COMPLETE (closed
admission and every command accounted for with a complete observation). An
incomplete, mixed or unresolved observation is never represented as fully
reconciled or completely observed; settlement closure never claims COMPLETE
while command admission remains open. Closure recomputation is bounded by
the forward's admitted command count and runs on every command/settlement
state change; empty GPU scopes keep honest partial metadata (no fabricated
closure, no invented recorder events).

**0R.5 Actual capacity admission (M0-F05).** GPU profile admission verifies
the ACTUAL ring, sink and resource configuration against the authorized
805 + 160 = 965-event allocation before any GPU admission or emission: the
approved 1,024-physical / 1,023-usable ring (965 planned, 58 unallocated,
dedicated terminal reservations preserved — a smaller ring or any
non-approved ring cannot carry the authorized allocation accounting), a
sink able to drain the full planned allocation (≥ 965), the planned event
bytes within the recorder's authorized budget, and the preserved 64 MiB
aggregate ceiling. An incompatible configuration is refused explicitly with
no GPU admission state and no emission. The accepted CPU-only behaviour and
CPU fault-injection fixtures are unchanged (the verification exists only
inside GPU profile admission).

**0R.6 Qualification and preservation (M0R).** Five deterministic
regressions (t46–t50 of `tests/test_c30e_cctv_capture_fixtures.c`)
reproduce the five independently observed failures; each passes after the
correction. Baseline detection is demonstrated by five baseline-API-only
probes (embedded in `c/tests/run_c30e_cctv_m0r.sh`) that are built against
an isolated extraction of the assignment baseline and MUST fail there
(defect reproduced) while passing against the corrected tree. All 45
existing fixture obligations are preserved; fixtures were adapted only
where the M0R API refinement legitimately requires it (scope version 2;
closure expectations that encoded the M0-F04 defect; footage task-identity
and per-command census checks that assumed token == task identity; the
command-fact matrix adaptations above). The campaign runs strict normal and
fail-fast ASan/UBSan qualification, frozen-validator compatibility (t44),
allocation-bound verification (t45: 965 drained events, 160 GPU + 805 CPU,
aggregate bound within 64 MiB), compile-OFF/runtime-OFF controls and the
protected-path check against the M0R assignment baseline. The 965-event
allocation and the 64 MiB aggregate ceiling are preserved. Critical-path
and recoverable-time eligibility remain UNKNOWN. This executor does not
self-accept; the record stops for independent review before M1.

---

## 0RR. E2.3c1-M0R2 residual corrections (superseding)

An independent review verified all 34 committed M0R evidence hashes and
independently reran all 50 existing fixture groups successfully; the
original five failure reproductions are resolved. The review exposed four
residual obligations. The M0R2 corrections below are decisions, not
proposals, and supersede any conflicting detail in §0, §0R or below. They
were applied and qualified before the M0R2 record was written (handover
§40). No recorder, validator, schema, Metal backend, Makefile, Qwen
production source or inference-kernel change; no Metal execution, model
launch or optimization. The 965-event allocation plan, the 64 MiB
aggregate ceiling, all accepted CPU adapter semantics, the GPU scope and
terminal reservations, and the frozen recorder/validator contracts are
preserved.

**0RR.1 Exact slice accounting.** The expected work units are bound to the
individual output slices from the actual synchronous command geometry: a
submitted command's covered units must divide exactly by its dispatch
multiplicity (the supported uniform MULTI output geometry) and the exact
per-slice units are derived at the publication boundary; a non-uniform
geometry is refused. A slice settles at most once with exactly its derived
units — an incorrect per-slice quantity is refused WITHOUT modifying the
slice bitmap or the reconciliation counters — and every declared slice
identity must receive exactly one complete disposition before the
command-level settlement fact may be emitted (with exact quantities and
one settlement per slice, the aggregate reaches the published total if and
only if every declared slice has settled). The aggregate disposition
interface is restricted to unambiguous complete single-output commands
(dispatch multiplicity 1): it is refused for multi-slice commands, so
callers can never bypass exact slice accounting by mixing identified and
unidentified settlements. Mixed-disposition semantics and the frozen
validator are preserved: mixed dispositions accumulate without terminating
reconciliation early, the command-level CONSUMED/DISCARDED fact follows
only from a complete homogeneous reconciliation, and a mixed or unresolved
command-level disposition remains explicitly unavailable.

**0RR.2 Authoritative final scope closure.** GPU admission is closed
explicitly when the owning forward ends, is cancelled, or is abandoned (all
funnel through the forward-frame pop). Admission closure reasons are
distinguishable and additive: CAP (the mathematical bound), FORWARD_CLOSED
(normal forward end/cancellation/abandonment) and OBSERVATION_FAILURE (a
loss or identity exhaustion); the first authoritative reason wins and is
never overwritten. Settlement closure gains the additive NO_COMMANDS state:
an empty forward with closed admission explicitly records "no observed
commands" without claiming observation completeness and without
fabricating events. A finalized GPU scope never remains OPEN: pending
unresolved commands stay INCOMPLETE, and fully reconciled admitted commands
may close as COMPLETE only within the explicitly declared per-forward
observation scope (the commands admitted for that forward) — never
whole-request or whole-profile completeness.

**0RR.3 Fixture-only outcome isolation.** Every fixture-only outcome
marker is rejected through production entry points, including the
C30E_GPU_REFUSAL_TEST_INJECTED refusal reason (the production refusal
taxonomy is the remaining allowlisted domain; the build-gated injection
carrier rejects the marker too). Any unknown outcome dimension required
for complete observation stays explicitly incomplete even when another
terminal dimension is known: an unknown effective terminal with a known
observed terminal records the command as explicitly incompletely observed
(the footage preserves the observed terminal; the closure is never a
complete-observation claim).

**0RR.4 Exact context identity.** The compressed 58-bit hashed settlement
tag is replaced by a bounded typed representation
(`c30e_cctv_gpu_token`) carrying the FULL adapter-owned capture/request
identity (capture_id, request_id — the run/request identities assigned at
begin) plus the run-local command identity. Settlement compares the
complete identity exactly; there is no hashed compression and therefore no
hash-induced aliasing beyond the assigned UUID identities themselves. No
mathematical collision-freedom claim is made for generated UUIDs; the
requirement is exact matching of distinct assigned identities. No raw
pointers, no global synchronization, no accepted CPU handle ABI changes;
footage task identities, ownership/parent/forward checks and the
refused-settlement guarantees are preserved.

**0RR.5 Qualification and preservation (M0R2).** Four focused deterministic
regressions (t51–t54 of `tests/test_c30e_cctv_capture_fixtures.c`) cover
the residual obligations: exact slice accounting (incorrect per-slice
quantities, settlement-mode bypass, incomplete slice coverage), final
scope closure below cap (forward end/cancellation/abandonment, cap
first-reason preservation, empty scope), production rejection of
fixture-only refusal reasons (and the unknown-effective-dimension
incompleteness), and exact context identity with stale-token rejection
across a real command-number collision. All 50 previously established
qualification obligations are preserved; fixtures were adapted only where
the M0R2 refinements legitimately require them (typed tokens; aggregate
restriction for multi-slice commands; closure expectations that encoded
the residual defect; the fixture-only refusal taxonomy; and the Linux
portability fix in t48 — PRIu64 receives its matching uint64_t argument
type rather than an unsigned-long-long cast). Baseline detection is
demonstrated by three baseline-API-only probes (embedded in
`c/tests/run_c30e_cctv_m0r2.sh`) that are built against an isolated
extraction of the assignment baseline and MUST fail there (the exact
reviewer symptoms: slice-1-at-300 accepted, aggregate bypass accepted,
finalized scope OPEN/OPEN, fixture-only refusal accepted with footage);
obligation 4 corrects a structural hash-compression weakness with no
baseline-observable failure, so its regression (t54) runs on the corrected
tree. The campaign runs strict normal and fail-fast ASan/UBSan
qualification, frozen-validator compatibility (t44), allocation-bound
verification (t45: 965 drained events, 160 GPU + 805 CPU, aggregate bound
within 64 MiB), compile-OFF/runtime-OFF controls (the compile-OFF GPU stub
probe extended with the typed token interfaces) and the protected-path
check against the M0R2 assignment baseline. Critical-path and
recoverable-time eligibility remain UNKNOWN. This executor does not
self-accept; the record stops for independent review before M1.

---

## 0R3. E2.3c1-M0R3 final exact settlement closure (superseding)

An independent review verified all 20 committed M0R2 evidence hashes and
independently passed all 54 fixture groups under normal and fail-fast
ASan/UBSan builds. One residual settlement loophole was independently
reproduced on a GEMV command publishing 100 units: (A) aggregate
CONSUMED(50) followed by another aggregate CONSUMED(50) incorrectly
settled the command; (B) aggregate CONSUMED(50) followed by identified
slice 1 CONSUMED(100) incorrectly settled the command despite reconciling
150 of 100 published units. The M0R3 corrections below are decisions, not
proposals, and supersede any conflicting detail in §0, §0R, §0RR or below.
The correction is minimal and does not expand the architecture. No
recorder, validator, schema, Metal backend, Makefile, Qwen production
source or inference-kernel change; no model launch, Metal execution,
optimization or M1 implementation. The 805 CPU + 160 GPU = 965-event
allocation, the 64 MiB ceiling, all accepted CPU adapter semantics, the
GPU scope and terminal reservations, the frozen recorder/validator
contracts and all historical evidence are preserved.

**0R3.1 Atomic complete aggregate settlement.** Aggregate settlement is
atomic, complete and unambiguous for a single-output command: the quantity
must equal the complete published total exactly, in one disposition.
Partial, excessive and repeated quantities are refused before any
settlement state is modified (only the refusal counter changes), so a
rejected operation emits nothing, leaves the accounting intact, and a
subsequent legitimate complete settlement succeeds. The defective partial
aggregate accumulation is no longer available and no fixture encodes it as
an expected success.

**0R3.2 Exact slice identities for MULTI, including multiplicity one.**
MULTI settlement uses exact slice identities in every case, including the
multiplicity-one case; the aggregate interface is refused for MULTI
commands. Single-output commands settle through the atomic complete
aggregate interface; the slice interface is refused for them. Mixing
aggregate and identified settlement is prevented in both directions.

**0R3.3 Exact conservation at command-level settlement.** Command-level
settlement requires exact conservation: the reconciled total must equal
the published total exactly, never merely reach or exceed it
(`gpu_settle_finalize` enforces the equality and refuses otherwise without
emitting). Legitimate incremental reconciliation across distinct
identified slices, mixed-disposition semantics (complete mixed
reconciliation remains explicitly unavailable), unresolved closure and
exact context identity are preserved.

**0R3.4 Reconciled fixtures and documentation.** Earlier fixtures and API
documentation are reconciled with these rules while preserving their
substantive obligations: multi-slice commands settle through exact slice
identities (mixed reconciliation across slices; multiplicity-one exact
slice case), single-output commands settle through one atomic complete
aggregate disposition, and refusal/count expectations are updated to the
corrected semantics. The focused regression t55 reproduces both independent
findings against the corrected tree and verifies rejection, intact
accounting (except refusal counters), emission-free refusals and the
success of the subsequent legitimate complete settlement. Baseline
detection uses one dual-tree probe (the typed-token API is present in both
trees): it must fail on the isolated baseline extraction (findings A and
B reproduced) and pass on the corrected tree.

**0R3.5 Qualification and preservation (M0R3).** All existing and new
fixtures run under strict normal and fail-fast ASan/UBSan builds;
compile-OFF, runtime-OFF, frozen-validator compatibility and
resource qualification are preserved. The campaign is
`sh c/tests/run_c30e_cctv_m0r3.sh`. Critical-path and recoverable-time
eligibility remain UNKNOWN. This executor does not self-accept; the record
stops for independent review.

---

## 0M1. E2.3c1-M1 — Backend observation ABI implementation record (superseding)

Independent acceptance of M0 through M0R3 is granted within the bounded
standalone qualification scope (handover §42). The E2.3c1-M1 backend
observation ABI was implemented exactly within the §5 M1 boundary and the
§0.5 binding clock decision; this section records the implementation
decisions and supersedes any conflicting detail below (explicitly flagged
in §2.1/§4.1, which proposed the backend `mnow()` origin for trace
timestamps — the §0.5 decision and this record supersede it). No adapter,
recorder, validator, schema, E1 result header, Qwen source, Makefile or
kernel change; no model launch, inference execution or actual Metal
dispatch; M2/M3 not begun.

**0M1.1 Private trace ABI.** `c/c30e_e1_iq2_gpu_trace.h` introduces the
private plain-C `ColiIq2GpuTrace` ABI: a bounded fixed-size structure of
typed facts only — version, command kind (GEMV/GEMM/MULTI), submission,
observed/effective terminal, publication, refusal and injection domains
mirroring the frozen E1 `ColiIq2Result` enums (explicit translation to the
CCTV schema domains remains the caller's responsibility), the actual
dispatch multiplicity, the checked per-dispatch geometry, the covered
output units in E1 unit semantics, and the three host-stage timestamps.
No pointers, GPU addresses, model data or raw Metal handles enter the ABI.
The header builds on the frozen E1 result header and never includes or
references the CCTV adapter; backend code does not import or invoke the
adapter.

**0M1.2 Traced variants and preserved symbols.** Optional traced variants
(`coli_iq2_gemv_outcome_traced`, `coli_iq2_gemm_outcome_traced`,
`coli_iq2_multi_outcome_traced`) carry the identical arguments plus the
trace pointer. The existing accepted symbols keep their exact signatures
and delegate with `trace=NULL`; `ColiIq2Result` and its ABI remain
byte-identical (verified against the baseline: the E1 result header and
`backend_metal.h` are unchanged, and the baseline object defines exactly
the three accepted outcome symbols while the corrected object defines them
plus the three traced variants). A NULL trace incurs zero additional clock
reads and zero observation overhead.

**0M1.3 Boundary placement.** Trace facts are recorded only at the actual
§1.2 execution boundaries: fresh state initialization on entry (no stale
facts across early returns or successive calls); admission/refusal (the
init state is the admission-refused state; every refusal assignment is
mirrored); the checked workload facts after validation (actual dispatch
multiplicity, checked per-dispatch geometry — uniform across MULTI
dispatches — and covered output units); successful encoding (after
`endEncoding`); the actual command-buffer commit (together with the
SUBMITTED flag, in both the production path and the lifetime-test
submission helper); the observed terminal after the existing completion
wait (mirroring the E1 classification exactly — the observed terminal
comes from the actual command-buffer status, never from the effective
result; completion is never manufactured from an effective outcome); the
effective terminal outcome and the fixture-only injection flag; and the
actual output publication (only after the successful output copy).
Requested work is never reported as successfully published work.

**0M1.4 Clock domain (§0.5 binding decision).** Host-stage timestamps are
checked `CLOCK_MONOTONIC` host-nanosecond observations — the same clock
domain as the adapter's checked observation clock — read only when the
trace pointer is non-NULL, with the same checked validation as the
adapter (a failed or out-of-range read leaves the timestamp explicitly
unavailable, 0, never fabricated). The backend `mnow()` (`mach_absolute_time`
timebase) origin is not used for trace timestamps and is not interchangeable
with the adapter clock. No GPU device execution interval, SCHEDULED state
or unqualified clock correlation is reported; `gpu_execution_ns` remains
unconsumed by the camera.

**0M1.5 Noninterference.** No new synchronization, waits, callbacks,
allocations, file writes or Metal commands. Leases
(`SlabLeaseScope`/`lease_bag_submit`/owner-hold), the completion wait,
publication ordering, numerical behaviour, CPU fallback semantics and all
existing E1 behaviour are preserved; the existing lifetime-test terminal
gate and injection semantics are preserved unchanged (the traced helper
records the same facts as the production path).

**0M1.6 Qualification (compile-only).** The M1 stage is compile-only:
production and lifetime-test configurations of `backend_metal.mm` compile
cleanly (zero new warnings; defined-symbol checks); plain-C and
Objective-C++ ABI compatibility checks pin the frozen E1 layout, the
bounded trace layout and the consistent declarations across the boundary;
the source-placement verifier checks the trace markers at the §1.2
boundaries with negative controls for a missing marker, a misplaced marker
and a missing fresh-state init (each mutation must fail the verifier); the
55 accepted adapter fixture groups are preserved and pass; the
protected-path check verifies the authorized scope against the assignment
baseline. No backend executable is linked or run; no Metal device,
dispatch or model launch is performed. Critical-path and recoverable-time
eligibility remain UNKNOWN. This executor does not self-accept; the record
stops for independent review. M2/M3 are not begun.

---

## 0M2. E2.3c1-M2 — Qwen caller installation record (superseding)

Independent acceptance of M0 through M0R3 and of M1 (within its bounded
compile-only and source-placement qualification scope) is granted
(handover §§38–42). The E2.3c1-M2 Qwen caller installation was implemented
exactly within the §5 M2 boundary; this section records the implementation
decisions and supersedes any conflicting detail below (explicitly flagged in
§1.4, §2.4, §3.1 and §3.4). The production Makefile is protected in M2: the
new compile-time profile is wired into it only in the separately authorized
M3 stage. No adapter, recorder, validator, schema, E1 result header, E1
headers/accounting, M1 backend, kernel, other-engine or historical-evidence
change; no model launch, inference execution, service execution or actual
Metal dispatch; M3/M4/M5 not begun.

**0M2.1 Source inventory revalidation (M2.1).** The §1.4 inventory was
revalidated against baseline `9c331671643dec732bce421d4d92955abbc9c73e`.
Direct backend invocation sites (all synchronous on the engine-serving
thread): `q36_iq2_xxs_metal_try` (GEMV, trunk), `q36_iq2_xxs_metal_try_act`
(GEMV, act-quantized/down path — structurally ineligible in this checkpoint,
`FB_DOWN` recorded), `q36_iq2_xxs_metal_try2_act` (two sequential GEMV
commands, gate+up), `q36_iq2_xxs_metal_multi_w_raw` (MULTI). Indirect
wrappers: `q36_iq2_xxs_metal_multi_w`, `q36_iq2_xxs_metal_try2_batch`,
`matmul_d`, `moe_gq_decode`, `moe_gq_run`; the `moe_vk_gq_cpu` rows are on
the excluded Vulkan tier. **GEMM remains caller-absent**: no
`coli_iq2_gemm*` reference exists in `c/qwen36.c` or `c/colibri.c` at this
revision; the GEMM kind is covered synthetically only and no artificial
production caller was created. The single-producer/serial-execution
determination (§1.5) is reconfirmed unchanged. The accepted topology binding
(Qwen3.6-35B-A3B, 40 layers, interleaved Attention/DeltaNet, 256 experts,
top-8, no dense/LFM3 variant, single-slot ordinary serving, accepted
prefill/ordinary-decode boundaries, maximum two admitted forwards) is
unchanged; asynchronous MoE, Vulkan/CUDA/HIP/XDNA, active qpack, MTP and
speculative verification remain excluded.

**0M2.2 Corrected workload assumptions (M2.1).** The obsolete workload
assumptions in earlier sections are corrected as follows. The 64-row figure
is the backend MULTI per-call batch chunk limit (`coli_iq2_multi_outcome`
batch ≤ 64; the Qwen caller chunks S>1 forwards at ⌈S/64⌉), NOT an
admitted-forward size limit: the accepted CPU profile imposes no 64-row
prefill limit (§0.1). Actual workload multiplicity is bound for the supported
profile: default decode 2·L·K = 640 GEMV commands; fuse-on decode L = 40
MULTI commands (count = 2K = 16 dispatches); batched prefill
Σ_e ⌈n_e/64⌉ MULTI commands (count = 2, ≤ K·P/64 + 256). The approved
16-command per-forward cap is the mathematical admission bound and limits
observation independently of these multiplicities; footage is explicitly
partial with a declared cap (§3.4).

**0M2.3 Trunk projection format binding (M2.1).** The trunk IQ2 projection
format could NOT be established from source-verified facts in this
environment (no checkpoint available; the documented dense trunk formats are
the int8/int4 group-scale family, not IQ2_XXS). Per the stop condition, the
capacity plan declares **T = 0 with explicit refusal**: no trunk IQ2
projection coverage is claimed. Runtime trunk GEMV commands, should a
different checkpoint engage them through `matmul_d`, are observed through
the same call sites and count against the same per-forward cap; this is a
coverage limitation, documented, never fabricated.

**0M2.4 Compile-time profile and runtime opt-in (M2.2).** The Metal camera
compile-time profile is `C30E_CCTV_METAL_ENABLED` (compile definition). It
is formally wired into the production Makefile only in M3; in M2 it is
supplied exclusively by scoped direct compile commands (the production
Makefile gate is protected and unchanged). The M2 production code gate is
`C30E_CCTV_ENABLED && C30E_CCTV_METAL_ENABLED && COLI_METAL` (macro
`Q36_CCTV_METAL_CAMERA`): Metal being compiled in never makes the camera
eligible by itself, and no backend initialization or configuration change is
performed to force eligibility. The runtime opt-in is `C30E_CCTV_METAL`
with the exact accepted value `1`; unset, `0` and every other value are
excluded (recorded `NO_OPTIN`). The opt-in never independently activates
recording: it requires the accepted C30E_CCTV request selection, admission
and the open computational observation window. GPU profile admission
(`c30e_cctv_capture_gpu_profile_admit`) is performed once per eligible
context at request ACCEPT (after begin, before the first GPU command) with
cap 16 and the run-local logical identities device=1, queue=1 (compile-time
constants; never hardware identifiers or raw handles). Admission is bound to
the actual execution profile: when the Metal IQ2 engagement env is absent,
no admission is performed and `METAL_NOT_REQUESTED` is recorded. **An
accelerated request never silently qualifies under the accepted CPU-only
profile**: whenever Metal IQ2 is requested but GPU observation is not
admitted (opt-in absent, profile unsupported or admission failed), the
request is excluded from the typed profile (`ACCELERATED_UNOBSERVED`;
lifecycle-only evidence) and no GPU observation is fabricated. Admission
failure changes only observation eligibility; inference continues unchanged.

**0M2.5 Trace acquisition and translation (M2.3).** Traced variants are
requested only at the actual backend invocation boundaries while the
observation window is open, the profile is admitted and the cap permits;
otherwise the accepted untraced symbols run unchanged (NULL-trace
equivalence preserved). Every traced call uses fresh per-call
`ColiIq2GpuTrace` storage; the existing `ColiIq2Result` channel and all E1
accounting calls/values are preserved. CCTV observation is independent of
`Q36_E1_ACCOUNTING`, of the E1 active-entry state and of the E1
early-return guards (the boundary hooks run before every E1 guard). The
explicit E1→CCTV translation never assumes numeric equality: kind,
submission, terminal, publication and refusal domains are translated through
explicit tables. Binding translation decisions: (a) `encoded` is established
from the audited backend path (`submission == SUBMITTED` ⟹ encoding
completed before the actual commit; a refused command never encoded), not
solely from timestamp availability; (b) a refused command's checked requested
workload geometry is normalized to the accepted adapter domain (no executed
work units, no stage timestamps) without fabrication; (c) an OTHER/UNKNOWN
observed terminal's post-wait timestamp is NEVER transferred into the
field reserved for COMPLETED/ERROR; zero stays unavailable; (d) E1
`REFUSAL_UNKNOWN` is not an established refusal: it translates to schema
NONE only where the outcome facts support that interpretation — a submitted
command or a submission-unknown command (the accepted adapter domain requires
NONE for both); for a not-submitted command the translation fails (no
fabricated category); (e) trace/result inconsistency, malformed versions,
domains, geometry and timestamp orders are caller-side translation failures
with explicit metadata, never folded; (f) production fixture-only injection
and TEST_INJECTED refusal markers are rejected. Observations are recorded
through `c30e_cctv_capture_gpu_command_result` under the innermost open
computational envelope (MoE > op > layer; a forward-level-only parent carries
no bound layer and is skipped honestly); publication is never automatic
consumption.

**0M2.6 Caller-side output settlement (M2.4).** Bounded fixed-size pending
state (16 commands × ≤16 slices, derived from the approved cap and the
supported-profile maximum dispatch multiplicity 2·topk) holds the published
GPU output obligations: the full context-bound `c30e_cctv_gpu_token`, the
owning forward, kind, dispatch multiplicity, exact published quantity and
the per-slice uniform units. Private address intervals exist solely in this
caller-side matching state and are never exposed in footage, reports or
committed evidence. Settlement follows the accepted M0R3 rules: GEMV/GEMM
settle through the atomic complete aggregate disposition with the exact
published quantity; MULTI (including multiplicity one) settles through exact
1-based slice identities, every slice at most once; mixed disposition remains
explicitly unavailable; exact conservation is required. The consumption
boundary is the actual caller output read (the E1 v2 accept sites); the
discard boundaries are the CPU scratch overwrite / abandoned-output-reuse
sites (overlap matching: the overwrite region abandons every live published
output within it, including whole commands, individual slices and partial
batch chunks). Disposition is recorded only when an actual caller boundary
establishes it; a failed GPU command never establishes that an earlier
published output was discarded; requested fallback is never treated as proof
of discard. Intervals, quantities, overflow and ownership are validated
before any settlement state is modified; ambiguous, duplicate, stale and
cross-scope matches never settle and are recorded as caller-side matching
failures. The boundaries covered include ordinary consumption, adjacent and
disjoint destination intervals, noncontiguous MULTI destinations, batched
gate/up chunks, multiple commands within one E1 logical operation,
first-GEMV-succeeds/second-fails, successful publication followed by CPU
overwrite, partial batch success followed by fallback, scratch-buffer reuse,
identical addresses reused across operations, and duplicate/stale/ambiguous
consumer matches.

**0M2.7 Cap, ownership and final closure (M2.5).** The 16-command limit is
enforced independently for each admitted forward and counts admitted commands
(trace requests), not output slices, projections or successful outcomes; the
caller-side cap closure is recorded when the cap is REACHED (a forward ending
exactly at the cap records it honestly) and is distinguishable from
observation failure. After the cap, computation proceeds normally on the
untraced path, no new traced observation is requested, and existing
legitimate pending settlements remain permitted. The adapter closes GPU
admission on the forward frame pop (CAP / FORWARD_CLOSED /
OBSERVATION_FAILURE, first authoritative reason wins — M0R2); the caller
closes its per-forward GPU window at the same lifecycle (forward
end/cancellation/abandonment), preserves completed legitimate settlements,
retains pending-unresolved obligations honestly, clears caller-side matching
state at its correct lifetime and prevents stale tokens crossing scope
boundaries. Cancellation and abandonment semantics and the request lifecycle
terminal reservation are preserved. At request closure the bounded final GPU
scope metadata is captured (`c30e_cctv_capture_get_gpu_scope`) BEFORE context
destruction; caller-side admission, translation and matching failure metadata
are retained separately until process exit. Final qualification must
consider BOTH the adapter scope metadata and the caller-side observation
metadata; a reconciled adapter subset cannot conceal an incomplete caller
observation. No finalized GPU scope remains OPEN; no closure event is
invented and no existing field overloaded.

**0M2.8 Resource and noninterference (M2.6).** The approved allocation is
preserved: 805 CPU + 160 GPU = 965 planned events, 1,024 physical / 1,023
usable ring, 58 unallocated slots, 64 MiB aggregate ceiling. The M2 addition
is bounded fixed-size static storage only (the pending table ≈ 4.6 KB; the
observation counters, exclusion bitmask and the captured final scope are
bounded); the trace structs are caller-stack fixed-size; no per-event
allocation, no new synchronization, no new producer, no additional GPU
command, device wait, callback or hot-path file write. Existing numerical
operations, output destinations, lease lifetimes, fallback decisions,
computational execution ordering, E1 totals/semantics and the accepted CPU
camera behavior are preserved. Observation success or failure never rewrites
inference results or return values.

**0M2.9 Model-free qualification (M2.7).** Qualification is model-free:
representative synthetic backend traces drive the actual caller observation
helpers and the accepted adapter through a build-gated TEST-ONLY synthetic
backend stub (`c/tests/test_qwen36_cctv_metal_backend_stub.c/.h`) that never
touches a Metal device. No Metal dispatch, inference execution, model launch
or service execution is performed; the production Makefile is unchanged.
The fixture suite (`c/tests/test_qwen36_cctv_metal.c`, one process per
scenario) covers: valid GEMV lifecycle and consumption; synthetic GEMM
translation (no production caller); MULTI with one and multiple slices;
every production backend refusal category; caller-side gates that never
invoke the backend; observed ERROR, OTHER and UNKNOWN terminals; unknown
effective terminal and publication; missing/inconsistent timestamps;
malformed trace versions, domains and geometry; trace/result inconsistency;
fixture-only outcome isolation; exact aggregate and slice settlement;
legitimate incremental MULTI reconciliation; mixed disposition; incorrect
quantities and duplicate settlements; aggregate/identified mixing refusal;
first-GEMV-succeeds-second-fails; partial batch success followed by CPU
fallback; scratch reuse; invalid/overflowing/ambiguous intervals; cross-
forward and stale-token rejection; parent cancellation and
pending-unresolved closure; explicit opt-in and invalid-value exclusion;
unsupported-profile and accelerated-request exclusion; independent
two-forward caps; the 16-command admission maximum with computation
continuation and post-cap settlement; caller failure metadata; final scope
cleanup; compile-OFF/runtime-OFF and E1-accounting-OFF independence;
synthetic inference result and fallback preservation; and privacy
(logical identities and allowlisted labels only). The production
source-placement verifier (`c/tools/verify_c30e_m2_caller_placement.py`)
checks the actual hook placement (trace acquisition, translation/folding,
consumer/discard hooks, eligibility, cap, admission, terminal cleanup) with
negative mutation controls on disposable copies (each mutation must fail
with the exact expected CHECK id + token; the committed tree is never
mutated; a compilation failure or generic nonzero exit is never detection).
Preservation: all 55 accepted adapter fixture groups, the 19 accepted typed
CPU integration scenarios, the accepted lifecycle regressions and the
relevant M1 ABI/source-placement controls are rerun (normal and fail-fast
ASan/UBSan where applicable). Qualification classification: standalone
adapter (preserved groups); synthetic caller/backend integration (the M2
fixtures — helper-level integration, NOT actual inference execution);
production-source placement (the verifier + negative controls); compile-only
(the production gate controls); actual inference/device execution: DEFERRED
(M4/M5, separately assigned). Frozen-validator compatibility for the GPU
command chains is inherited from the accepted adapter fixture groups
(independent expectations, t44); the M2 caller footage passes the identical
accepted constructors and is structurally chain-verified at the caller
level; the validator is not modified.

**0M2.10 Limitations.** Actual inference/device execution qualification is
DEFERRED (weights required; M4/M5 separately assigned). Trunk IQ2 projection
coverage is excluded (T=0 declared, 0M2.3). Per-dispatch MULTI chains, GPU
device intervals/clock error, the SCHEDULED state and parented per-command
CPU-fallback TASK records remain the declared §2.6 unavailable items.
Critical-path and recoverable-time eligibility remain UNKNOWN. This executor
does not self-accept; the record stops for independent review before M3.

---

## 0M2R1. E2.3c1-M2R1 — Caller Observation Integrity Closure (superseding)

The M2 committed evidence manifest was independently verified (185/185
entries match) and the recorded 181-step qualification campaign is intact.
Independent acceptance of M2 is WITHHELD SOLELY for the three residual
obligations below (M2-F01, M2-F02, M2-F03). The architecture is not
reopened: the accepted adapter, recorder, validator, schema, frozen E1
interfaces, the accepted M1 backend observation ABI, backend_metal.mm, the
Makefile, the kernels and the other engines are untouched; the corrections
are confined to the Qwen caller production source (c/qwen36.c), its
model-free fixtures, the scoped runners/verifiers/checkers and this
contract. Production changes are restricted to c/qwen36.c; the accepted M2
runner, verifier, fixtures and stub are preserved byte-identical (the M2R1
campaign adds new scoped equivalents). This section records the binding
corrections and supersedes any conflicting detail below (explicitly flagged
in §0M2).

**0M2R1.1 M2-F01 — exact execution-profile eligibility (binding).** The
typed-camera eligibility predicate `q36_cctv_backend_ok()` is reconciled
with the ACTUAL execution-path selection predicates (the same facts moe()
routing consults: use_gq/use_qq/use_qt/use_vk/use_xf). The binding facts,
consulted through the pure production helper
`q36_cctv_accel_profile_active(vk_chain, cuda_chain, vk_dense, vk_tier,
cuda_tier, qpack, mtp)` (any active fact excludes):
- the Vulkan dense chain (`g_vk_chain`) and the Vulkan dense trunk device
  copy (`g_vk_dense`), read under `COLI_VULKAN` (the globals exist only in
  that configuration);
- the CUDA dense chain (`g_cuda_chain`), read under `COLI_CUDA`;
- the INDEPENDENTLY ENGAGED Vulkan routed-expert tier (`vkt_ready()`) and
  CUDA expert tier (`qt_ready()`): a tier can be engaged without its dense
  chain (the tier inits are decided independently of the chain decisions),
  so full-chain enablement alone is NEVER treated as proof that the
  unsupported acceleration is absent; both predicates exist in every build
  and are compile-time zero stubs where the feature is not compiled
  (vk_tier.h, qwen36_tier.h) — consulting them is never a fabricated fact;
- an ACTIVE QPACK container (`qq_active()`, the same fact moe() routing
  consults for use_qq; stub-zero without QWEN36_QPACK);
- MTP draft work (`g_q36_mtp.on`).
The COLI_METAL_IQ2_XXS environment variable is NEVER relied on as proof
that unsupported acceleration is absent. Documented source proofs replace
unnecessary logic (obligation 4): HIP/XDNA have no code path anywhere in
c/qwen36.c (separate engine builds, unreachable within this engine);
asynchronous MoE execution exists only inside the CUDA expert tier
(moe()'s use_qt async-group branch), already excluded by the cuda_tier
fact — every other routed-expert dispatch is synchronous on the
engine-serving thread (contract §1.5; the qpack split-forward contract
states today's dispatch is synchronous); speculative verification is
excluded per call through `g_q36_rowwise` and the documented
`q36_cctv_verify_boundary` closure. Unsupported execution produces honest
lifecycle-only evidence: profile admission records the explicit
`Q36_CCTV_GPU_EXCL_ACCELERATED_PROFILE` exclusion (bit 11) and performs NO
GPU admission; the forward never opens the computational window — never a
CPU-only claim and never a qualified Metal computational coverage claim.
Inference behavior, backend selection, initialization and fallback
decisions are unchanged (admission failure changes only observation
eligibility). Positive and negative model-free eligibility fixtures
exercise the actual production predicate (the exhaustive fact matrix, the
actual MTP state fact, the supported-profile positive control); the wiring
from the actual facts is qualified by the M2R1 source-placement verifier
and the compile-only accelerated-configuration controls (COLI_CUDA and
QWEN36_QPACK compile; the COLI_VULKAN configuration has a PRE-EXISTING
baseline compile failure — the 'wpl' Vulkan tier warm-start defect,
identical on baseline and corrected, documented and out of the authorized
scope).

**0M2R1.2 M2-F02 — early backend refusal translation (binding).** The
accepted M1 backend initializes every fresh trace with dispatch_count=0
(`iq2_trace_init`: refusal ADMISSION, NOT_SUBMITTED, UNKNOWN
terminals/publication) and the admission guard (`BackendCallGuard`) and
the argument/width/size/destination guards can all return BEFORE
`iq2_trace_workload()` populates the checked geometry. The M2 fold rejected
every zero-dispatch trace before refused-command normalization, so an
authentic early M1 refusal became a caller translation failure instead of
truthful refused-command footage. The corrected fold (M1 UNCHANGED)
recognizes exactly that fact pattern: dispatch_count=0 with
submission=NOT_SUBMITTED, refusal ∈ {ADMISSION, ARGUMENT}, observed/
effective terminal UNKNOWN, publication UNKNOWN, covered_units=0, all
geometry and stage timestamps zero (the trace/result consistency check and
the fixture-only isolation still run first). The attempted command identity
and multiplicity are established INDEPENDENTLY by the actual caller (the
backend-path kind and the output geometry it passed to the boundary — the
same arguments handed to the backend): a single-output command attempted
one dispatch; a MULTI command attempted output_count dispatches (the
backend's own admitted 1..512 domain). An invalid or indeterminate command
never receives an invented multiplicity, and NO checked or executed
workload geometry is fabricated: the refused command keeps zero executed
units, absent stage timestamps and the actual refusal classification
through the existing not-submitted normalization. ANY other
dispatch_count=0 trace (submitted, submission-unknown, carrying checked
geometry/covered units/timestamps, or a refusal category the backend only
reaches after the workload check — RESOLVE/RESOURCE/ENCODE) remains a
malformed or contradictory trace and a translation failure; the strict
validation obligations for SUBMITTED and SUBMISSION-UNKNOWN traces are
unchanged. Fixtures reproduce the exact M1 initialization and early-return
fact combinations for GEMV (ADMISSION and ARGUMENT), MULTI and synthetic
GEMM (GEMM remains caller-absent in production; no artificial production
caller was created); dispatch_count is never prepopulated. Baseline
detection: the isolated baseline extraction reproduces the defect exactly
(authentic early GEMV/MULTI refusals become translation failures) through
the baseline probe, and the probe is a negative control on the corrected
tree.

**0M2R1.3 M2-F03 — exact caller output disposition (binding).** The
caller-side ownership and interval matching logic is corrected while
M0R3's exact settlement rules are preserved unchanged. Binding semantics
of `q36_cctv_gpu_interval_settlement` (the shared core):
- A command or identified MULTI slice is settled as DISCARDED ONLY when
  the actual production boundary establishes COMPLETE abandonment of that
  logical output (obligation 1). Full overwrite coverage (exact union
  coverage of the slice interval by the validated region set) is sufficient
  evidence AT AN AUTHORITATIVE OVERWRITE BOUNDARY — the caller-observed CPU
  scratch overwrite / abandoned-output reuse sites (contract §1.8) — and
  settles through the unchanged M0R3 interfaces (identified slice for
  MULTI, atomic complete aggregate for single-output commands)
  (obligation 2).
- Partial byte-range overlap is NOT independently sufficient proof of
  complete logical abandonment (obligation 3). No production call site
  currently proves complete abandonment from partial physical overlap, so
  no call-site qualification is claimed (obligation 4). Otherwise the
  affected slice is invalidated: an honest unresolved obligation retained
  to closure with explicit matching/observation failure metadata (the
  dedicated `g_q36_cctv_gpu_reclaims` counter plus the EXCL_MATCHING
  exclusion; the obligation is never settled, never fabricated away)
  (obligation 5).
- An invalidated (reclaimed or partially overwritten) slice can NEVER
  settle as consumed merely because its address and original quantity
  match: the exact consumer match skips invalid slices (obligation 6).
- Starting an operation, requesting fallback or receiving a backend refusal
  must not by itself establish complete discard (obligation 7): the begin
  hook reclaims (invalidates overlapping live slices — the new operation's
  destination claim) and NEVER settles; only the authoritative scratch
  boundary settles at full coverage.
- Preserved (obligation 8): legitimate scratch reuse, actual CPU overwrite
  (full-coverage DISCARDED), ordinary consumption, noncontiguous MULTI
  destinations, mixed settlement (per-slice dispositions; mixed commands
  remain without a command-level fact, per M0R3) and multiple commands per
  logical operation.
- Validation precedes any dereference or settlement-state modification
  (obligation 9): destination array, count, quantity multiplication,
  byte-size conversion and interval-end arithmetic are all validated
  before the region set is used; a malformed call records explicit failure
  metadata and modifies no settlement state.
- The silent truncation of region counts to the pending-slice bound is
  REMOVED (obligation 10): the region representation is bounded by
  `Q36_CCTV_GPU_REGION_MAX` (512 — the largest production region count, the
  MULTI command domain; every other hook call site passes 1..128), and a
  count beyond the bound is refused with explicit failure metadata — never
  silently truncated, never losing relevant ownership information.
- All matching state stays bounded and private (obligation 11): the region
  representation is a stack-local sorted array; private address intervals
  exist solely in the matching state and are NEVER exposed in footage,
  reports or evidence. The added state is one `uint16_t` per pending
  command and one bounded counter.
Baseline detection: the isolated baseline extraction reproduces defect A
(one unit of a 100-unit GEMV publication settling all 100 units DISCARDED)
and defect B (a bare operation begin settling complete discard) exactly
through the baseline probe; the corrected behavior is demonstrated with the
actual production caller helpers (the eleven disposition fixtures, the
twelve regression cases of the assignment including invalid/null arrays,
quantity/address overflow, over-bound region counts, identical-address
reuse, partial-overwrite-then-consumption and the preserved
partial-batch-fallback behavior).

**0M2R1.4 Qualification correction and campaign (binding).** The M2
campaign exercised six invalid opt-in variants normally but only three
under sanitizers; the corrected M2R1 campaign exercises ALL SIX in BOTH
configurations. The corrected campaign (`sh
c/tests/run_c30e_cctv_m2r1.sh`) runs: the 36 accepted M2 integration
scenarios plus the 18 M2R1 correction fixtures (normal and fail-fast
ASan/UBSan); strict normal builds; the compile-OFF/runtime-OFF and
profile-gate controls; the compile-only accelerated-configuration controls;
the 55 accepted adapter fixture groups, the 19 typed CPU scenarios and the
17 lifecycle regressions (normal and sanitizer); the accepted M1 ABI and
placement controls; the accepted M2 source-placement verifier and its
negative mutation controls (preserved) plus the M2R1 verifier and its
negative mutation controls (each mutation on a DISPOSABLE copy must fail
with the exact expected CHECK id + reason token — the exact failed
obligation; a compilation failure, crash or generic nonzero exit is never
detection); the isolated-baseline defect reproduction (f02/f03a/f03b) and
its corrected-tree negative control; and protected-path verification
against the M2R1 assignment baseline. Evidence is created independently of
all historical evidence directories
(`docs/experiments/evidence/C30E_E2_3C1_M2R1/run-<stamp>/`), with a
committed manifest verified from an isolated committed-tree extraction;
manifest-listed logs are force-staged against the repository-wide *.log
rule (the general ignore policy is unchanged). Qualification classification
is kept distinct and honest: standalone adapter (preserved groups);
synthetic caller/backend integration (the M2/M2R1 fixtures — helper-level
integration with synthetic backend traces, NOT actual inference execution);
production-source placement (the verifiers + negative controls);
compile-only (the production gate and accelerated-configuration controls);
actual inference/device execution: DEFERRED (M4/M5, separately assigned).
Caller-side observation failure metadata and adapter scope closure are
inspected together: complete observation is NOT claimed while either
channel records unresolved or failed obligations.

**0M2R1.5 Preserved invariants and limitations.** Preserved unchanged: the
805 CPU + 160 GPU = 965-event allocation, the 1,024/1,023 ring, the 58
unallocated slots, the single 64 MiB resource ceiling, the per-forward
16-command GPU cap, single-producer ownership, the exact context-bound
settlement identity, inference behavior and numerical semantics; no new
synchronization, waits, callbacks or per-event allocations. No model
launch, no actual Metal execution, no optimization; M3 is not begun (the
production Makefile gate remains protected). Actual inference/device
execution qualification remains DEFERRED; trunk IQ2 projection coverage
remains excluded (T=0 declared, 0M2.3); per-dispatch MULTI chains, GPU
device intervals/clock error, the SCHEDULED state and parented per-command
CPU-fallback TASK records remain the declared §2.6 unavailable items.
Critical-path and recoverable-time eligibility remain UNKNOWN. This
executor does not self-accept; the record stops for independent review.
M3/M4/M5: NOT STARTED.

---

## 0M2R2. E2.3c1-M2R2 — Publication Registration Safety Closure (superseding)

The M2R1 evidence was independently verified (246/246 hashes), the recorded
campaign is intact (242/242 successful steps) and the protected-path
verification was independently confirmed. M2-F01 and M2-F02 are ACCEPTED;
the original M2-F03 premature-discard and ownership defects are corrected.
One narrow residual remained: publication-registration input validation in
`q36_cctv_gpu_fold()`. An independent extracted-function probe, compiled
with fail-fast UBSan and a controlled successful adapter stub, reproduced
three malformed-input negative controls (NOT claims of observed production
inference failures):
- A: valid publication facts with `outputs=NULL` and `output_count=1` →
  null-pointer dereference at the pending-obligation registration;
- B: GEMV publication with `covered_units` and `slice_units` equal to 2^62 →
  the unit-to-byte multiplication wraps to zero and a zero-length pending
  interval is registered;
- C: MULTI with `dispatch_count=2`, `covered_units=2` and `slice_units=
  2^63+1` → `output_count * slice_units` wraps to 2 and the inconsistent
  caller geometry is accepted.
This section records the binding correction and supersedes any conflicting
detail below (explicitly flagged in §0M2R1). The previously accepted
architecture is not reopened; the correction is the smallest sufficient
caller-side intervention in c/qwen36.c (the only authorized production
file): no adapter/recorder/validator/schema/E1/M1-backend/Makefile/kernel/
other-engine change, no additional allocations or synchronization, no
optimization, no model launch, no actual Metal execution, no M3.

**0M2R2.1 Publication-registration input validation (binding).** The
binding rules:
- The SUBMITTED publication geometry cross-check validates `output_count`
  and `slice_units` BEFORE multiplying them: zero publication geometry is
  rejected; `slice_units` is bounded to the float byte domain actually
  representable for output intervals (`slice_units <= UINT64_MAX /
  sizeof(float)`); the quantity multiplication is checked against the
  uint64 domain (`output_count <= UINT64_MAX / slice_units`) — a wrapped
  product is inconsistent geometry, never an accepted match. Malformed
  geometry is a translation failure (the established treatment for
  internally inconsistent observations): nothing is folded, no obligation
  is created (requirements 1, 5).
- The pending-obligation registration validates the destination array and
  count BEFORE any dereference (`outputs` and `output_count >= 1`), and
  validates the unit-to-byte conversion against the actual representable
  `uintptr_t` domain BEFORE the multiplication/conversion
  (`slice_u >= 1` and `slice_u <= UINTPTR_MAX / sizeof(float)`), rejecting
  zero-length intervals. A publication that cannot be associated with a
  valid output interval records explicit caller-side observation failure
  metadata (the matching-failure counter + EXCL_MATCHING exclusion +
  pending-overflow counter) and registers NO obligation — never a false
  address association, never a false settlement obligation, never
  fabricated work (requirements 2, 3, 4, 6, 7). The independently
  established backend command facts are preserved where legitimately
  possible: the command result folds before the registration, exactly as
  in the accepted M2 invalid-interval path.
- Authentic early backend refusals remain valid even when no publication
  destination is available: refused commands never reach the publication
  registration (publication is at most NOT_PUBLISHED — the adapter itself
  refuses NOT_SUBMITTED+PUBLISHED), so no publication-only requirement is
  imposed on them (requirement 8). Submitted NOT-published commands
  (e.g. error terminals) likewise register no obligation.
- All M2R1 exact overwrite-union, invalidation, reclaim and settlement
  rules are preserved unchanged (requirement 9), as are valid GEMV, GEMM
  and MULTI publications including noncontiguous MULTI destinations
  (requirement 10). The 965-event allocation, the 16-command per-forward
  GPU cap, the 64 MiB ceiling, single-producer ownership, the exact
  context identity and inference semantics are preserved.

**0M2R2.2 Qualification (binding).** The corrected campaign is `sh
c/tests/run_c30e_cctv_m2r2.sh`. It PRESERVES AND RERUNS the complete
accepted M2R1 qualification obligations (all 242 previous campaign steps:
the 36 M2 + 18 M2R1 fixtures normal and fail-fast ASan/UBSan, all six
invalid opt-in variants under both configurations, the compile-OFF/
profile-gate and accelerated-configuration controls, the 55 adapter
fixture groups, the 19 typed CPU scenarios, the 17 lifecycle regressions,
the M1 ABI/placement controls, the M2/M2R1 verifiers with their negative
mutation controls, the M2R1 baseline probe detection and negative control,
and the protected-path verification) and adds:
- the 8 M2R2 publication-registration fixtures (normal AND fail-fast
  ASan/UBSan) exercising the actual `q36_cctv_gpu_fold()` production
  helper: null destination array; null individual destination; quantity
  multiplication overflow (the exact reproduced case and a product-wrap
  case); unit-to-byte conversion overflow (the exact reproduced case);
  address-end overflow; zero publication geometry; valid publication with
  subsequent exact settlement (GEMV and noncontiguous MULTI); authentic
  non-publication and early refusal with NO destination array. Malformed
  cases are never classified as successful observations: they must produce
  explicit failure metadata and no false obligation.
- baseline detection for the three independently reproduced defects using
  the ISOLATED baseline source (`git archive` of the M2R2 baseline
  `9f639d9f…`): the M2R2 probe reproduces A exactly (forked child dies with
  SIGSEGV — the probe survives and reports it), B exactly (zero-length
  pending interval inspected in the pending table) and C exactly (false
  obligation from the wrapped product), and is a negative control on the
  corrected tree (no defect reproduces).
- the new M2R2 source-placement verifier (4 checks: submitted-geometry-
  validated, registration-destination-validated,
  registration-conversion-validated, unvalidated-conversion-absent) with
  five negative mutation controls on DISPOSABLE copies — each mutation
  fails with the exact expected CHECK id + reason token; the accepted M2
  and M2R1 verifiers are preserved byte-identical and still pass on the
  corrected source.
Evidence is created independently of all historical evidence directories
(`docs/experiments/evidence/C30E_E2_3C1_M2R2/run-<stamp>/`), with a
committed manifest verified from an isolated committed-tree extraction;
manifest-listed logs are force-staged against the repository-wide *.log
rule (the general ignore policy is unchanged). Qualification classification
is unchanged and honest: standalone adapter (preserved groups); synthetic
caller/backend integration (the M2/M2R1/M2R2 fixtures — helper-level
integration with synthetic backend traces, NOT actual inference
execution); production-source placement (the verifiers + negative
controls); compile-only (the production gate and accelerated-configuration
controls); actual inference/device execution: DEFERRED (M4/M5, separately
assigned). Caller-side observation failure metadata and adapter scope
closure are inspected together; complete observation is NOT claimed while
either channel records unresolved or failed obligations.

**0M2R2.3 Limitations.** The reproduced defects are malformed-input
negative controls, not observed production inference failures: the
production call sites always pass valid destination arrays and supported
profile geometries; the correction closes the caller-side trust boundary
so a malformed observation can never crash inference, fabricate an address
association or create a false settlement obligation. Actual
inference/device execution qualification remains DEFERRED; the §2.6
unavailable items and the T=0 trunk declaration are unchanged.
Critical-path and recoverable-time eligibility remain UNKNOWN. This
executor does not self-accept; the record stops for independent review.
M3/M4/M5: NOT STARTED.

---

## 0M3. E2.3c1-M3 — Metal Camera Production Build Gate (superseding)

The M2–M2R2 record was independently ACCEPTED within the model-free
implementation, caller integration, production-source placement and
offline evidence qualification scope (remote revision independently
verified; 277/277 committed evidence hashes verified; the recorded
273-step campaign intact; all three publication-registration residuals
closed; protected-path preservation verified). Actual inference/device
execution remains DEFERRED.

This assignment (E2.3c1-M3) authorizes the §5 M3 build-gate amendment with
separate authorization for the protected file: `c/Makefile` is the ONLY
authorized production file. It does NOT reopen the accepted architecture:
`c/qwen36.c` (with its accepted compile-time camera predicate
`C30E_CCTV_ENABLED && C30E_CCTV_METAL_ENABLED && COLI_METAL`), the capture
adapter, recorder, validator, schema, frozen E1 result header, E1
headers/accounting, the M1 backend observation ABI (`backend_metal.mm`,
`c30e_e1_iq2_gpu_trace.h`), the inference kernels, the other engines and
all historical evidence stay byte-identical. No new runtime behavior, no
new synchronization, no model launch, no service launch, no actual Metal
execution, no optimization. The built inference executables are compiled
and inspected but NEVER launched in this assignment.

**0M3.1 Build-gate amendment (binding).** The Makefile gate is amended so
an explicitly selected, production-built Qwen3.6 Metal computational camera
exists, without changing inference behavior, camera architecture, backend
selection or the existing default build:

- New Make-controlled variable `C30E_CCTV_METAL_ENABLED ?= 0`, required to
  be exactly 0 or 1 (the existing `C30E_CCTV_ENABLED` validation pattern).
- The authorized Metal camera build requires all three explicit settings:
  `make qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1`. No
  option is implicitly enabled.
- Configuration matrix (all combinations not listed fail explicitly BEFORE
  compilation or linking):
  - METAL=0 CCTV=0 CAMERA=0: existing ordinary CPU build (unchanged);
  - METAL=0 CCTV=1 CAMERA=0: existing accepted CPU camera build (unchanged);
  - METAL=1 CCTV=0 CAMERA=0: existing ordinary Metal build (unchanged,
    including compiled qpack support);
  - METAL=1 CCTV=1 CAMERA=1: the new qualified Metal camera build;
  - Metal camera enabled without CCTV → explicit error; Metal camera
    enabled without METAL → explicit error; CCTV enabled with Metal but
    without the explicit Metal camera profile → explicit error;
    CUDA/CUDA_DLL/HIP/HIP_DLL/Vulkan/XDNA remain excluded from every
    qualified camera profile.
- The existing macOS restriction for METAL=1 is preserved unchanged.
- The amendment reconciles with the accepted qwen36.c compile-time
  predicate above: all three compile definitions come from the authorized
  Make variables; qwen36.c was NOT modified to accommodate Makefile
  configuration errors.

**0M3.2 Compile-definition authority (binding).** The new camera compile
definition `-DC30E_CCTV_METAL_ENABLED=1` is carried ONLY by the
Qwen-target-private `QWEN36_CCTV_CFLAGS` (never by the shared CFLAGS or any
other engine build or the shared backend). The existing protection against
externally supplied CCTV compile definitions is preserved and extended to
reject unauthorized direct injection of the new Metal camera definition
(including attempts to bypass the caller-side profile predicate): every
externally suppliable flag channel the production qwen36 recipe expands
(CFLAGS, EXTRA_CFLAGS, LDFLAGS, EXTRA_LDFLAGS, CC, METALXX, QWEN36_CFLAGS,
QWEN36_CCTV_CFLAGS, QWEN36_LDFLAGS, QWEN36_CCTV_LDFLAGS) is checked — for
fixture-only definitions (C30E_CCTV_CAPTURE_TEST, C30E_CCTV_TEST_HOOKS,
C30E_CCTV_INTEGRATION_TEST, COLI_METAL_LIFETIME_TEST) on every channel, and
for the Make-controlled definitions (C30E_CCTV_ENABLED,
C30E_CCTV_METAL_ENABLED) outside their single legitimate internal carrier.
Production never contains the test-hook definitions or any synthetic
backend substitution; legitimate explicitly isolated test targets and
direct fixture compilation are preserved unchanged (the lifecycle test
target's own fixture definitions are recipe-internal and unaffected).

**0M3.3 Qpack compatibility (binding).** The ordinary METAL=1 Qwen build
compiles its qpack support (qwen36_qpack.o + qpack.o, -DQWEN36_QPACK);
this ordinary capability is preserved — qpack was NOT removed to obtain a
successful camera build. Compiled qpack support is NOT evidence of active
qpack computation: qpack is ACTIVATED only at runtime by the
QWEN36_QPACK container (the `qq_active()` selection fact). The accepted
M2R1 caller eligibility logic (`q36_cctv_backend_ok` →
`q36_cctv_accel_profile_active`, including `qq_active()`) excludes an
ACTIVE qpack container; the build-gate amendment does not change that
caller-side logic, so an active qpack request can never qualify as the
supported synchronous IQ2 Metal camera profile (profile admission records
the explicit accelerated-profile exclusion). The qualified build
configuration compiles the reconciled eligibility predicate with qpack
support compiled in (compile-only controls), and the M2R1 eligibility
fixtures/verifier are re-run in the M3 campaign. No build-semantics
conflict with this binding was found; no inference change was necessary.

**0M3.4 Object and link integrity (binding).** The qualified Metal camera
build wires the accepted target-private adapter and recorder objects
(existing `QWEN36_CCTV_OBJ`) and links the real, accepted M1
`backend_metal.o`; it never links synthetic Metal backend stubs,
fixture-only adapters, offline validator objects or test-hook-bearing
objects. The M1 private trace and frozen E1 result headers are now real
prerequisites: `backend_metal.o` depends on `c30e_e1_iq2_gpu_trace.h` and
`c30e_e1_iq2_result.h` (both #included by `backend_metal.mm`), and the
`qwen36` link depends on the headers `qwen36.c` includes (the E1 accounting
header, the CCTV adapter header, the frozen E1 result header and the M1
trace header), so a stale object cannot silently satisfy a production link
after a relevant configuration or header change. The accepted
temporary-executable and atomic-replacement behavior for enabled CCTV
links is preserved: a deliberately failed enabled link does not overwrite
a previously valid executable or falsely advance the successful
configuration record. `backend_metal.mm`, its ABI and every computational
kernel are untouched.

**0M3.5 Configuration fingerprint (binding).** The accepted Qwen CCTV
configuration fingerprint (`.c30e-cctv-build-config`) is extended to bind
the new Metal camera profile: `C30E_CCTV_METAL_ENABLED`, `METAL`, the
actual compilers (CC, METALXX), the compile definitions (the actual
QWEN36_CFLAGS + QWEN36_CCTV_CFLAGS expansion), the link inputs and the
target-private/backend object lists. A latent parse-time ordering defect
in the accepted fingerprint comparison was found and fixed: the
`NOCUDA_CFLAGS`/`NOCUDA_LDFLAGS` definitions now precede the Qwen section
so the fingerprint expands correctly at parse time (they are recursive
assignments; every recipe reference expands at execution time exactly as
before — no build behavior change beyond the corrected comparison). Real
rebuild/relink behavior is demonstrated for the required transitions in
the SAME disposable build tree without `make clean` (ordinary CPU → CPU
camera → ordinary CPU; ordinary Metal → Metal camera → ordinary Metal; CPU
camera → Metal camera → CPU camera; Metal camera → identical Metal camera
settings with appropriate no-op incremental behavior), and a relevant M1
header change triggers the recompilation/relink. Build artifacts are never
regenerated or committed into the real source tree.

**0M3.6 Qualification (binding).** Real compile/link qualification was
performed on the available macOS development environment for all four
valid configurations (compiled and symbol-inspected, never launched):
per-configuration executable and object symbol tables, effective compile
definitions and real link inputs; the focused negative build-gate controls
(invalid variable values, missing prerequisites, missing explicit opt-in,
unsupported accelerator combinations, unauthorized compile-definition
injection on every checked channel, fixture-only definition injection),
each demonstrating the intended rejection reason; the failed-link
preservation control; and the build-gate placement verifier with its
negative mutation controls on disposable copies. The accepted M2R2 offline
qualification campaign was preserved and re-run UNMODIFIED on the M3 tree
(with its evidence redirected into the M3 bundle); its assignment-scoped
protected-path checker predates the M3 authorization for `c/Makefile` and
therefore reports exactly the authorized change, while the M3
protected-path checker covers the M3 scope. The documented Vulkan baseline
compile limitation is preserved (not fixed in M3).

Qualification classification is honest and bounded: build configuration
qualification; real compile/link qualification (compiled, never launched);
model-free synthetic integration qualification (the re-run M2R2 campaign's
fixtures — helper-level integration with synthetic backend traces, NOT
actual inference execution); actual device execution: DEFERRED (M4/M5,
separately assigned).

**0M3.7 Runtime opt-in separation.** The runtime camera opt-in remains
separate: `C30E_CCTV_METAL=1`. A production binary containing the camera
does not by itself prove that the runtime camera is enabled, that Metal
submitted work, or that any actual inference was observed.

**0M3.8 Limitations.** GPU device execution intervals, the SCHEDULED state
and unqualified clock correlations remain UNAVAILABLE (§2.6 unchanged);
the T=0 trunk declaration is unchanged; the 805 CPU + 160 GPU = 965-event
allocation, the 16-command per-forward GPU cap, the 64 MiB ceiling, the
exact context-bound settlement identity and the single-producer invariant
are unchanged. Critical-path and recoverable-time eligibility remain
UNKNOWN. This executor does not self-accept; the record stops for
independent review. M4/M5: NOT STARTED.

---

## 0M3R1. E2.3c1-M3R1 — Build Authority and Artifact Integrity Closure (superseding)

Independent M3 review verified the remote revision, the evidence manifest
SHA-256 and 384-entry inventory, the committed Makefile source binding, the
selected committed evidence files, the recorded qualification campaign and
the actual production Makefile recipe expansion through independent dry-run
probes. M3 acceptance is WITHHELD for two residual findings within the
original M3 requirements; M0–M0R3, M1 and M2–M2R2 acceptance is unchanged.
This assignment closes those two findings only and does NOT reopen the
accepted camera architecture. The previously protected `c/Makefile` remains
the only authorized production file; `c/qwen36.c`, the capture adapter,
recorder, validator, schema, frozen E1 interfaces, the M1 backend ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the computational kernels,
the other engines and all historical evidence stay byte-identical. No new
runtime behavior, no new synchronization, no model launch, no service
launch, no actual Metal execution, no optimization. Built inference
executables are compiled and inspected but NEVER launched.

**0M3R1.1 M3-F01 — compile-definition authority (binding).** Independent
examination found that `QWEN36_CCTV_CFLAGS` is externally overridable (a
command-line assignment overrides any Makefile assignment) but was excluded
from the final Make-controlled definition injection check, and that the
existing token filter does not reject the separated `-D <def>` argument form.
Three baseline controls were independently reproduced against the committed
Makefile in an isolated dry-run environment (NOT claims of successful
unauthorized production linking or observed runtime failure): (A) injection
— `QWEN36_CCTV_CFLAGS="-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1"`
permits the production recipe to carry both definitions while the authorized
variables remain disabled; (B) removal — `QWEN36_CCTV_CFLAGS=` with the
camera variables enabled permits the recipe to omit both mandatory
definitions while the fingerprint still records the enabled profile;
(C) a separated `-D COLI_METAL_LIFETIME_TEST` in `METALXX` is accepted by
the token filter. The smallest sufficient correction (c/Makefile only):
- Carrier authority: `QWEN36_CCTV_CFLAGS` and `QWEN36_CFLAGS` are
  Make-controlled; a command-line or environment-overridden assignment to
  either is rejected before any recipe runs (origin-based detection — an
  in-makefile `override` directive would mask the detection signal because
  origin then reports "override"). With no attempt the internal assignment
  applies, so the authorized Make variables exclusively control the
  production camera definitions and external assignments cannot inject,
  remove, contradict or undefine them.
- Profile consistency: a `METAL=1` build must actually carry `-DCOLI_METAL`
  in the effective qwen36 flags; a command-line `CFLAGS=` override silently
  drops the internal `CFLAGS += -DCOLI_METAL` addition (a makefile `+=`
  cannot modify a command-line variable), so the camera predicate would
  compile out while the fingerprint records the enabled profile. This is
  rejected.
- Equivalent forms: literal quotes are stripped from every external channel
  (the internal carrier excluded) so quoted forms collapse into token forms;
  the bare `-D`/`-U` tokens catch every separated form; the `-U` patterns
  catch undefinition of the mandatory camera/`COLI_METAL` definitions; the
  joined/quoted fixture-only patterns catch those on the external channels.
  The two accepted M3 final-expansion checks are preserved byte-identical
  (they fire first for the accepted M3 negative-control tokens). Legitimate
  non-camera compiler flags, isolated fixture compilation, accepted test
  infrastructure, the Qwen-target-private definition scope, ordinary Metal
  qpack support and the accepted active-qpack runtime exclusion are all
  preserved.

**0M3R1.2 M3-F02 — object configuration integrity (binding).** The
`C30E_CCTV_CONFIG` fingerprint includes `METALXX`, but the `backend_metal.o`
rule had no corresponding configuration-sensitive rebuild dependency: a
same-tree dry-run probe showed that changing the backend compiler
optimization from `-O3` to `-O2` schedules a Qwen relink without scheduling
`backend_metal.o` recompilation, so a successful configuration record could
describe compiler inputs different from those that produced the linked
backend object. The smallest sufficient correction (c/Makefile only): the
backend object's effective compiler configuration is `METALXX`; a dedicated
`.metal-backend-build-config` stamp (written ONLY when the backend object is
successfully rebuilt — the same success semantics as the CCTV fingerprint)
plus a parse-time comparison and a `.PHONY` force target make
`backend_metal.o` depend on `$(METAL_BACKEND_CONFIG_FORCE)`. A changed
`METALXX` therefore invalidates and rebuilds the backend object; an identical
configuration remains an incremental no-op, and shared Metal backend reuse is
preserved whenever the effective configuration is genuinely identical. The
M1 private trace / frozen E1 result header dependencies are preserved, and
the qpack/CCTV objects remain covered by `.build-config` (CC/CFLAGS) and the
CCTV force (CCTV definitions) — inspected, no change needed. Engines relink
whenever the backend object rebuilds (it is their prerequisite). The success
executable configuration record accurately describes the linked artifacts;
failed enabled links still preserve the previous valid executable and its
successful configuration record. `backend_metal.mm`, its ABI and every
computational kernel are untouched. No global forced recompilation and no
broad build-system redesign.

**0M3R1.3 Qualification (binding).** `sh
c/tests/run_c30e_cctv_m3r1.sh`, evidence
`docs/experiments/evidence/C30E_E2_3C1_M3R1/run-<stamp>/` (new independent
directory; historical evidence untouched). The two M3-F01 controls, the
separated `-D` control and the M3-F02 dry-run probe were REPRODUCED against
the committed baseline Makefile in an isolated tree. Corrected-tree negative
controls (regressions 1–6: unauthorized private camera flag override,
mandatory camera definition removal, contradictory camera definitions,
joined/separated/quoted `-D` forms, `-U` undefinition, fixture-only
injection) each reject with the intended reason. M3-F02 controls (regressions
7–9) record OBJECT hashes before/after: a relevant Metal backend compiler
change rebuilds the backend object (hash changes) and relinks; relevant
qpack/CCTV object compiler changes rebuild those objects (hashes change)
while the backend object (METALXX unchanged) is untouched; an identical
configuration is a no-op. Failed-enabled-link preservation (regression 10)
holds. Real macOS compile/link qualification of all four authorized profiles
(compiled and symbol-inspected, never launched). Preservation re-runs: the
M3 configuration transition matrix (the four camera-configuration sequences),
M3 symbol/link-input verification, the M1 header dependency control and the
failed-link preservation control, and the accepted M2R2 offline regression
campaign re-run UNMODIFIED (272/272 qualification steps pass; its
M2R2-scoped protected-path checker predates the M3/M3R1 authorizations and
reports exactly the authorized scope changes; the M3R1 protected-path checker
covers the M3R1 scope). A new M3R1 build-gate placement verifier (17 checks)
with 9 negative mutation controls on disposable copies. Classification is
honest and bounded: dry-run recipe qualification; actual compile/link
qualification (compiled, never launched); model-free synthetic integration
qualification (the re-run M2R2 fixtures); actual device execution: DEFERRED
(M4/M5, separately assigned). The runtime camera opt-in remains separate
(`C30E_CCTV_METAL=1`).

**0M3R1.4 Limitations.** GPU device execution intervals, the SCHEDULED state
and unqualified clock correlations remain UNAVAILABLE (§2.6 unchanged); the
T=0 trunk declaration is unchanged; the 805 CPU + 160 GPU = 965-event
allocation, the 16-command per-forward GPU cap, the 64 MiB ceiling, the exact
context-bound settlement identity and the single-producer invariant are
unchanged. The documented Vulkan baseline compile limitation is preserved
(not fixed). The reproduced findings are build-authority/integrity negative
controls, not observed production inference failures. Critical-path and
recoverable-time eligibility remain UNKNOWN. This executor does not
self-accept; the record stops for independent review. M4/M5: NOT STARTED.

---

## 0M3R2. E2.3c1-M3R2 — Compiler Profile Definition Closure (superseding)

Independent review ACCEPTS M3-F02 within its build and object configuration
qualification scope, and the original three M3-F01 controls (carrier
injection, mandatory-definition removal, separated `-D`) now correctly reject
the reviewed attempts. A narrow residual remains in the M3-R1 compiler flag
validation logic. This assignment closes that residual only. M3-F02 and the
accepted camera architecture are NOT reopened. `c/Makefile` remains the only
authorized production file; `c/qwen36.c`, the capture adapter, recorder,
validator, schema, frozen E1 interfaces, the M1 backend ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the qpack sources, the
computational kernels, the other engines, the accepted M3/M3R1 runners,
verifiers, checkers and working documents, and all historical evidence stay
byte-identical. No new runtime behavior, no new synchronization, no model
launch, no service launch, no actual Metal execution, no optimization. Built
inference executables are compiled and inspected but NEVER launched. No
general-purpose shell parser and no unbounded command security framework is
introduced; the correction is GNU-Make `filter`/`subst` token validation only.
The accepted backend compiler fingerprint mechanism is unchanged (no specific
M3-F02 regression was established).

**0M3R2.1 The residual finding (independently reproduced).** Against the
exact committed Makefile, in an isolated dry-run environment (recipe-level
findings, NOT claims of observed runtime failures):
- A (over-broad rejection): a LEGITIMATE separated non-camera definition
  `EXTRA_CFLAGS='-D REVIEW_FLAG=1'` was rejected by the M3R1 unconditional
  bare `-D` token filter. The M3 baseline permitted this ordinary
  non-camera compiler definition; the M3R1 bare `-D`/`-U` token rejection was
  too broad (it validated the presence of a bare option, not the operand).
- B (quoted accelerator definition): `EXTRA_CFLAGS='-D"COLI_METAL"'` on a
  CPU-camera profile (`METAL=0 C30E_CCTV_ENABLED=1`) was permitted into the
  production compiler recipe despite selecting the CPU camera profile — the
  quote-normalized channel check lacked the accelerator `-DCOLI_METAL`
  operand, and the early joined-form gate did not normalize quotes.
- C (qpack definition removal): `EXTRA_LDFLAGS=-UQWEN36_QPACK` was permitted
  after the internally generated `-DQWEN36_QPACK` in the production compiler
  recipe; a separate compiler preprocessor probe confirms the resulting
  `-D`/`-U` sequence removes the qpack definition. The M3R1 check lacked the
  `-UQWEN36_QPACK` undefinition operand.

**0M3R2.2 Correction (binding; c/Makefile only).** The smallest sufficient
correction to the compile-definition validation:
- Operand-validated equivalent forms: the definition/undefinition OPERAND is
  validated, not the mere presence of a bare `-D`/`-U` option. The over-broad
  bare `-D`/`-U` token rejection is REMOVED, so a legitimate joined or
  separated non-camera compiler definition (`-DREVIEW=1`, `-D REVIEW=1`,
  `-UNDEBUG`, `-U REVIEW`, and their quoted forms) stays permitted. Protected
  definitions are rejected in joined (`-DNAME`/`-UNAME`), separated
  (`-D NAME`/`-U NAME`, via the bare operand token) and ordinary quoted
  (`-D"NAME"`, via quote normalization) forms.
- Consistent equivalent-form validation across the protected set: the camera
  definitions (C30E_CCTV_ENABLED, C30E_CCTV_METAL_ENABLED), the fixture-only
  definitions (C30E_CCTV_CAPTURE_TEST, C30E_CCTV_TEST_HOOKS,
  C30E_CCTV_INTEGRATION_TEST, COLI_METAL_LIFETIME_TEST), the accelerator
  definitions (COLI_METAL, COLI_CUDA, COLI_VULKAN, COLI_XDNA) and the qpack
  definition (QWEN36_QPACK). Every `-U` undefinition of a protected
  definition is rejected on every external channel (the internally generated
  profile definitions are joined `-D`, never `-U`).
- Accelerator/qpack definition authority: `-DCOLI_METAL` and
  `-DQWEN36_QPACK` are internally profile-driven (added by `METAL=1` in
  CFLAGS / QWEN36_CFLAGS); `-DCOLI_CUDA`/`-DCOLI_VULKAN`/`-DCOLI_XDNA` are
  internally profile-driven by their backend switches. A new check rejects
  these JOINED forms on every purely external channel — every externally
  suppliable channel EXCEPT the channels that carry the internal profile
  definitions (CFLAGS, QWEN36_CFLAGS) and the internal camera carrier — so
  the internally generated authorized COLI_METAL/QWEN36_QPACK definitions are
  preserved while an externally injected accelerator/qpack definition (in any
  joined/separated/quoted form) is rejected. Effective compiler definitions
  therefore agree with the declared production build profile.
- Preserved unchanged: the accepted carrier-origin checks (QWEN36_CCTV_CFLAGS,
  QWEN36_CFLAGS), the METAL=1 COLI_METAL profile-consistency check, the two
  accepted M3 final-expansion checks (byte-identical; they fire first for the
  accepted M3/M3R1 negative-control tokens), the Qwen-target-private
  definition scope, legitimate ordinary CPU and Metal build capabilities,
  isolated fixture compilation, and the M3-F02 backend fingerprint mechanism.
- Supported flag syntax (documented in the Makefile): additional NON-camera
  flags are supplied through EXTRA_CFLAGS / EXTRA_LDFLAGS in the ordinary
  joined (`-DNAME[=value]`, `-UNAME`) or separated (`-D NAME[=value]`,
  `-U NAME`) form; the protected definitions are never supplied through a
  flag channel in any form and are produced only by the authorized Make
  variables and the internal carrier QWEN36_CCTV_CFLAGS.

**0M3R2.3 Historical verifier supersession (documented).** The historical
M3R1 placement verifier (`c/tools/verify_c30e_m3r1_build_gate.py`) is
preserved byte-identical. Its `equivalent-forms-patterns` and
`equivalent-forms-check` needles encode the M3R1 exact spelling (the bare
`-D`/`-U` token rejection) that this correction necessarily supersedes;
against the corrected Makefile EXACTLY those two checks fail and every other
M3R1 check still passes (the M3R2 campaign documents this confinement). The
equivalent obligation is carried — strengthened — by the new scoped M3R2
verifier (`c/tools/verify_c30e_m3r2_build_gate.py`, 12 checks: operand-
validated equivalent forms, accelerator/qpack external authority, preserved
origin/consistency/internal-definition/M3-final checks, and the absence of
the over-broad bare `-D`/`-U` rejection), with negative mutation controls on
disposable copies. No historical qualification obligation is weakened.

**0M3R2.4 Qualification (binding).** `sh
c/tests/run_c30e_cctv_m3r2.sh`, evidence
`docs/experiments/evidence/C30E_E2_3C1_M3R2/run-<stamp>/` (new independent
directory; historical evidence untouched). Findings A, B and C were
REPRODUCED against the committed baseline Makefile. Corrected behavior
verified: A permitted with the correct compiler argument; B and C rejected
before compilation/linking. Positive controls for legitimate joined,
separated, quoted non-camera definitions and undefinitions. All original M3
(20) and M3R1 (12) negative-control obligations re-run against the corrected
Makefile with their intended rejection reasons. All four authorized
production profiles compiled and symbol-inspected (never launched). M3-F02
regression qualification (object hashes before/after), the configuration
transition matrix, incremental no-op, M1 header dependency control and
failed-link preservation re-run. The accepted M2R2 offline qualification
campaign re-run UNMODIFIED (evidence redirected into this bundle): 272/272
qualification steps pass; its M2R2-scoped protected-path checker predates the
M3/M3R1/M3R2 authorizations and reports exactly the authorized scope changes;
the M3R2 protected-path checker covers the M3R2 scope. Classification is
honest and bounded: dry-run recipe qualification; actual compile/link
qualification (compiled, never launched); model-free synthetic integration
qualification (the re-run M2R2 fixtures); actual device execution: DEFERRED
(M4/M5, separately assigned). The runtime camera opt-in remains separate
(`C30E_CCTV_METAL=1`).

**0M3R2.5 Limitations.** The reproduced findings are recipe-level
build-validation negative controls, not observed production inference
failures. GPU device execution intervals, the SCHEDULED state and unqualified
clock correlations remain UNAVAILABLE (§2.6 unchanged); the T=0 trunk
declaration is unchanged; the 805 CPU + 160 GPU = 965-event allocation, the
16-command per-forward GPU cap, the 64 MiB ceiling, the exact
context-bound settlement identity and the single-producer invariant are
unchanged. The documented Vulkan baseline compile limitation is preserved.
Critical-path and recoverable-time eligibility remain UNKNOWN. This executor
does not self-accept; the record stops for independent review. M4/M5:
NOT STARTED.

---

## 0M3R3. E2.3c1-M3R3 — External Definition Authority Closure (superseding)

Independent review ACCEPTS E2.3c1-M3R2 within the compiler-profile definition
closure scope: the three original M3R1 residual controls are closed, the M3R2
placement verifier passed 12/12 independently, the evidence manifest SHA-256
matched, the selected evidence hashes (23/23) and selected protected source
blobs (20/20) matched, and the M3-F02 object-integrity acceptance is retained.
M3-F01 acceptance remains WITHHELD for one narrow root-cause issue in external
definition authority and exact macro-name validation. This assignment closes
that residual only. The accepted camera architecture and the backend compiler
fingerprint mechanism (M3-F02) are NOT reopened. `c/Makefile` remains the only
authorized production file; `c/qwen36.c`, the capture adapter, recorder,
validator, schema, frozen E1 interfaces, the M1 backend ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the qpack sources, the
computational kernels, the other engines, the accepted M3/M3R1/M3R2 runners,
verifiers, checkers and working documents, and all historical evidence stay
byte-identical. No new runtime behavior, no new synchronization, no model
launch, no service launch, no actual Metal execution, no optimization. Built
inference executables are compiled and inspected but NEVER launched. No
general-purpose shell parser and no unbounded command-security framework is
introduced; the correction is GNU-Make `filter`/`subst`/`patsubst`/`word` token
validation only. The accepted backend compiler fingerprint mechanism is
unchanged.

**0M3R3.1 The residual findings (independently reproduced).** Against the exact
committed Makefile (baseline aadb34b2), in an isolated dry-run environment
(recipe-level findings, NOT claims of observed runtime failures):
- A (external definition authority): a QUOTED external accelerator definition
  `CFLAGS='-D"COLI_METAL"'` on a CPU-camera profile (`METAL=0 C30E_CCTV_ENABLED=1`)
  exited 0 and the unauthorized definition appeared in the CPU-camera production
  compiler recipe; the equivalent quoted `QWEN36_QPACK` injection through CFLAGS
  also passed. The final accelerator/qpack authority check excluded CFLAGS and
  QWEN36_CFLAGS because those channels also carry the internally generated
  profile definitions — but an externally assigned CFLAGS carries NO internal
  definition (a command-line assignment suppresses the makefile `+=`), so its
  whole value is external and was left unchecked.
- B (exact protected macro name): a LEGITIMATE distinct macro name
  `EXTRA_CFLAGS='-D COLI_METAL_REVIEW=1'` on the Metal camera profile was
  WRONGLY rejected: the macro is distinct from COLI_METAL, but the
  prefix-based protected-name patterns (`COLI_METAL%`) matched it. The prefix
  behavior is systemic across the early gates, the M3 final-expansion checks
  and the equivalent-forms/accelerator checks.

**0M3R3.2 Correction (binding; c/Makefile only).** The smallest sufficient
root-cause correction:
- External definition authority (origin-aware): the dual-carrier channels CFLAGS
  and QWEN36_CFLAGS are validated ONLY when externally assigned (command line /
  environment origin); a file-built channel keeps the authorized internal
  -DCOLI_METAL / -DQWEN36_QPACK definitions and receives external flags through
  the separately validated EXTRA_CFLAGS / EXTRA_LDFLAGS channels. An externally
  assigned channel carries no internal definition, so its whole value is
  validated; externally supplied definitions are never exempted merely because
  their channel also carries authorized internal definitions. This rejects a
  quoted, separated or joined externally injected accelerator/qpack definition
  through an external CFLAGS while preserving the internally generated
  authorized definitions.
- Exact protected macro-name validation: every externally suppliable channel
  value is quote/whitespace normalized and the ordinary separated `-D/-U ` form
  is collapsed to the joined form; the ACTUAL macro name of every `-D`/`-U`
  operand (the operand up to the first `=`) is extracted and compared EXACTLY
  against the protected set (camera: C30E_CCTV_ENABLED, C30E_CCTV_METAL_ENABLED;
  fixture-only: C30E_CCTV_CAPTURE_TEST, C30E_CCTV_TEST_HOOKS,
  C30E_CCTV_INTEGRATION_TEST, COLI_METAL_LIFETIME_TEST; accelerator: COLI_METAL,
  COLI_CUDA, COLI_VULKAN, COLI_XDNA; qpack: QWEN36_QPACK). A distinct legitimate
  macro name sharing a protected prefix (COLI_METAL_REVIEW) is NOT rejected; a
  token that is not a -D/-U operand is never treated as one; no ad hoc prefix
  filters remain.
- Profile consistency preserved: the internally generated authorized COLI_METAL
  and QWEN36_QPACK definitions, all four authorized profiles, the private camera
  definition carrier (QWEN36_CCTV_CFLAGS), the active-qpack runtime exclusion,
  isolated fixture compilation and ordinary engine build capability are
  preserved. The accepted carrier-origin checks (QWEN36_CCTV_CFLAGS,
  QWEN36_CFLAGS), the METAL=1 COLI_METAL profile-consistency check and the two
  accepted M3 final-expansion checks (error messages byte-identical) are
  preserved. No inference behavior change.

**0M3R3.3 Historical verifier supersession (documented).** The historical M3,
M3R1 and M3R2 placement verifiers are preserved byte-identical. Their
implementation-specific PREFIX-pattern needles encode the spellings this
root-cause correction necessarily supersedes; against the M3R3-corrected
Makefile the confined failures are EXACTLY: M3 verifier
`injection-metal-camera-def`, `injection-lifetime-test`,
`final-expansion-channels` (3); M3R1 verifier `equivalent-forms-check`,
`equivalent-forms-patterns`, `equivalent-forms-quote-normalization` (3); M3R2
verifier `equivalent-forms-operand-patterns`,
`accelerator-qpack-external-channels` (2). Every other check of each historical
verifier still passes (the M3R3 campaign documents each confinement). The
equivalent — strengthened — obligation is carried by the new scoped M3R3
verifier (`c/tools/verify_c30e_m3r3_build_gate.py`, 23 checks: the protected
set, exact-name normalization/extraction, the origin-aware authority channels,
check (5)/(6) exact-name validation, the preserved origin/consistency/
internal-definition/M3-final checks and error messages, and the absence of the
prefix-pattern root cause), with negative mutation controls on disposable
copies. No historical qualification obligation is weakened.

**0M3R3.4 Qualification (binding).** `sh c/tests/run_c30e_cctv_m3r3.sh`,
evidence `docs/experiments/evidence/C30E_E2_3C1_M3R3/run-<stamp>/` (new
independent directory; historical evidence untouched). Findings A (and the
equivalent QWEN36_QPACK injection) and B were REPRODUCED against the committed
baseline Makefile. Corrected behavior verified: quoted COLI_METAL and quoted
QWEN36_QPACK through an external CFLAGS rejected before compilation/linking
(internally-profile-driven authority); the legitimate COLI_METAL_REVIEW
definition permitted with the correct effective compiler flag. The bounded
table-driven control matrix (60 cases) establishes the root-cause obligation:
the protected definition names in joined/separated/quoted definition and
undefinition forms on the relevant externally configurable flag channels
(rejected), legitimate distinct names sharing protected prefixes (permitted),
and the authorized internal definitions and all four production profiles
(preserved). All original M3 (20), M3R1 (12) and M3R2 (2) negative-control
obligations re-run against the corrected Makefile with their intended rejection
reasons. All four authorized production profiles compiled and symbol-inspected
(never launched). M3-F02 regression qualification (object hashes before/after),
the configuration transition matrix, incremental no-op, M1 header dependency
control and failed-link preservation re-run. The accepted M2R2 offline
qualification campaign re-run UNMODIFIED (evidence redirected into this bundle):
272/272 qualification steps pass; its M2R2-scoped protected-path checker
predates the M3/M3R1/M3R2/M3R3 authorizations and reports exactly the
authorized scope changes; the M3R3 protected-path checker covers the M3R3 scope.
Classification is honest and bounded: dry-run recipe qualification; actual
compile/link qualification (compiled, never launched); model-free synthetic
integration qualification (the re-run M2R2 fixtures); actual device execution:
DEFERRED (M4/M5, separately assigned). The runtime camera opt-in remains
separate (`C30E_CCTV_METAL=1`).

**0M3R3.5 Limitations.** The reproduced findings are recipe-level
build-validation negative controls, not observed production inference failures.
GPU device execution intervals, the SCHEDULED state and unqualified clock
correlations remain UNAVAILABLE (§2.6 unchanged); the T=0 trunk declaration is
unchanged; the 805 CPU + 160 GPU = 965-event allocation, the 16-command
per-forward GPU cap, the 64 MiB ceiling, the exact context-bound settlement
identity and the single-producer invariant are unchanged. The documented Vulkan
baseline compile limitation is preserved. Critical-path and recoverable-time
eligibility remain UNKNOWN. This executor does not self-accept; the record
stops for independent review. M4/M5: NOT STARTED.

---

## 0M3R4. E2.3c1-M3R4 — Indirect Flag Carrier Authority Closure (superseding)

Independent review ACCEPTS E2.3c1-M3R3 within the external definition authority
closure scope: all three previous residuals are closed, the M3R3 placement
verifier passed 23/23 independently, the evidence manifest SHA-256 matched, the
selected evidence hashes (28/28) and selected protected source blobs (22/22)
matched, and the M3-F02 object-integrity acceptance is retained. ONE narrow
residual remains in the M3-F01 compiler flag validation: indirect
Make-controlled flag carriers. This assignment closes that residual only. The
accepted camera architecture, the backend compiler fingerprint (M3-F02) and the
accepted M3R3 exact-name validator are NOT reopened/redesigned. `c/Makefile`
remains the only authorized production file; `c/qwen36.c`, the capture adapter,
recorder, validator, schema, frozen E1 interfaces, the M1 backend ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the qpack sources, the
computational kernels, the other engines, the accepted M3/M3R1/M3R2/M3R3
runners, verifiers, checkers and working documents, and all historical evidence
stay byte-identical. No new runtime behavior, no new synchronization, no model
launch, no service launch, no actual Metal execution, no optimization. Built
inference executables are compiled and inspected but NEVER launched. No
general-purpose security framework is introduced; the correction extends only
the carrier-channel list of the accepted M3R3 GNU-Make filter/subst/patsubst/
word exact-name validator. The accepted backend compiler fingerprint mechanism
is unchanged.

**0M3R4.1 The residual finding (independently reproduced).** Against the exact
committed Makefile (baseline f1447dcc), in an isolated dry-run environment
(recipe-level findings, NOT claims of observed unauthorized executable creation
or inference):
- In the supported (non-CUDA) camera profiles the production Qwen recipe takes
  its compile/link flags from QWEN36_CFLAGS / QWEN36_LDFLAGS, which DERIVE from
  the internal carrier variables NOCUDA_CFLAGS / NOCUDA_LDFLAGS (finite chain:
  QWEN36_CFLAGS -> NOCUDA_CFLAGS -> CFLAGS; QWEN36_LDFLAGS -> NOCUDA_LDFLAGS ->
  LDFLAGS). NOCUDA_CFLAGS remains externally overridable (a command-line
  assignment suppresses the makefile filter-out derivation) but was NOT included
  in the normalized external definition-authority checks. The downstream QWEN36_*
  variables have file origin, so an externally supplied contribution was wrongly
  treated as internal merely because the downstream variable has file origin.
- `make -n qwen36 METAL=0 C30E_CCTV_ENABLED=1 NOCUDA_CFLAGS='-D"COLI_METAL"'`
  exited 0 and placed the quoted unauthorized `-D"COLI_METAL"` in the CPU-camera
  production compiler recipe; the equivalent separated
  `NOCUDA_CFLAGS='-D C30E_CCTV_INTEGRATION_TEST'` also exited 0 and placed the
  unauthorized fixture definition in the recipe.

**0M3R4.2 Correction (binding; c/Makefile only).** The smallest sufficient
intervention, reusing the accepted M3R3 exact-name validator UNCHANGED:
- Indirect flag-carrier authority (origin-aware): each indirect carrier
  NOCUDA_CFLAGS / NOCUDA_LDFLAGS contributes its value to the definition-
  authority channels ONLY when it is itself externally assigned (command line /
  environment origin); a file-built carrier keeps deriving from CFLAGS /
  LDFLAGS, whose external content already arrives through the separately
  validated EXTRA_CFLAGS / EXTRA_LDFLAGS channels and whose internal profile
  definitions are authorized. An externally supplied contribution is therefore
  NEVER treated as internal merely because the downstream QWEN36_CFLAGS /
  QWEN36_LDFLAGS variable has file origin.
- The accepted M3R3 exact-name validator (quote/whitespace normalization,
  separated-form collapse, operand macro-name extraction, exact protected-set
  membership) is reused UNCHANGED — only the carrier-channel list is extended.
  No general-purpose security framework; no investigation of arbitrary malicious
  Makefile replacement, compiler substitution or unsupported shell syntax.
- Profile consistency preserved: the internally generated authorized COLI_METAL
  and QWEN36_QPACK definitions, all four authorized profiles, the private camera
  definition carrier, the active-qpack runtime exclusion, isolated fixture
  compilation and ordinary engine build capability are preserved. The accepted
  carrier-origin checks, the METAL=1 COLI_METAL profile-consistency check and
  the two accepted M3 final-expansion checks are preserved. No inference
  behavior change.

**0M3R4.3 Historical verifier supersession (documented).** The historical M3,
M3R1 and M3R2 placement verifiers are preserved byte-identical with the SAME
supersession as M3R3 (against the M3R4-corrected Makefile the confined failures
are EXACTLY: M3 verifier injection-metal-camera-def, injection-lifetime-test,
final-expansion-channels (3); M3R1 verifier equivalent-forms-check,
equivalent-forms-patterns, equivalent-forms-quote-normalization (3); M3R2
verifier equivalent-forms-operand-patterns,
accelerator-qpack-external-channels (2)). The M3R3 verifier is preserved
byte-identical and PASSES UNCHANGED (23/23) against the M3R4 Makefile — the M3R4
correction only extends the carrier-channel list, so every M3R3 needle is still
present. The equivalent obligation is carried by the new scoped M3R4 verifier
(`c/tools/verify_c30e_m3r4_build_gate.py`, 19 checks: the indirect-carrier
origin-aware helpers, the extended authority channels, the reused M3R3
validator, the preserved origin/consistency/internal-definition checks and error
messages, and the absence of the prefix-pattern root cause), with negative
mutation controls on disposable copies. No historical qualification obligation
is weakened.

**0M3R4.4 Qualification (binding).** `sh c/tests/run_c30e_cctv_m3r4.sh`,
evidence `docs/experiments/evidence/C30E_E2_3C1_M3R4/run-<stamp>/` (new
independent directory; historical evidence untouched). Both residual findings
were REPRODUCED against the committed baseline Makefile. Corrected behavior
verified: both indirect-carrier injections rejected before compilation/linking;
a legitimate distinct NOCUDA_CFLAGS definition permitted with the correct
effective compiler flag. The bounded table-driven control matrix (the M3R3
protected-definition matrix re-run PLUS an 18-case M3R4 indirect flag-carrier
chain: NOCUDA_CFLAGS / NOCUDA_LDFLAGS injection in joined/separated/quoted
definition and undefinition forms rejected; legitimate indirect-carrier flags
permitted; file-built indirect carriers preserve the internal profile
definitions) establishes the root-cause obligation. All original M3 (20), M3R1
(12), M3R2 (2) and M3R3 negative-control obligations re-run against the
corrected Makefile with their intended rejection reasons. All four authorized
production profiles compiled and symbol-inspected (never launched). M3-F02
regression qualification (object hashes before/after), the configuration
transition matrix, incremental no-op, M1 header dependency control and
failed-link preservation re-run. The accepted M2R2 offline qualification
campaign re-run UNMODIFIED (evidence redirected into this bundle): 272/272
qualification steps pass; its M2R2-scoped protected-path checker predates the
M3/M3R1/M3R2/M3R3/M3R4 authorizations and reports exactly the authorized scope
changes; the M3R4 protected-path checker covers the M3R4 scope. Classification
is honest and bounded: dry-run recipe qualification; actual compile/link
qualification (compiled, never launched); model-free synthetic integration
qualification (the re-run M2R2 fixtures); actual device execution: DEFERRED
(M4/M5, separately assigned). The runtime camera opt-in remains separate
(`C30E_CCTV_METAL=1`).

**0M3R4.5 Limitations.** The reproduced findings are recipe-level
build-validation negative controls, not observed production inference failures
or unauthorized executable creation. GPU device execution intervals, the
SCHEDULED state and unqualified clock correlations remain UNAVAILABLE (§2.6
unchanged); the T=0 trunk declaration is unchanged; the 805 CPU + 160 GPU =
965-event allocation, the 16-command per-forward GPU cap, the 64 MiB ceiling,
the exact context-bound settlement identity and the single-producer invariant
are unchanged. The documented Vulkan baseline compile limitation is preserved.
This correction does NOT investigate arbitrary malicious Makefile replacement,
compiler substitution or unsupported shell syntax (out of scope). Critical-path
and recoverable-time eligibility remain UNKNOWN. This executor does not
self-accept; the record stops for independent review. M4/M5: NOT STARTED.

---

## 0M4. E2.3c1-M4 — Integrated Metal Camera Qualification (superseding)

Independent review ACCEPTS E2.3c1-M3 and the M3R1–M3R4 correction stages within
the documented production build-profile, definition-authority and object-integrity
scope: both indirect-carrier residuals closed; the M3R4 placement verifier passed
19/19; the preserved M3R3 verifier 23/23; the evidence manifest SHA-256 matched;
selected evidence (36/36) and selected protected source blobs (24/24) matched;
four valid build recipe expansions; identical-configuration no-op; changed
METALXX schedules trigger backend recompilation. The accepted camera
architecture, the backend compiler fingerprint (M3-F02) and the accepted
build-gate validators are NOT reopened/redesigned. M4 qualifies the assembled
synchronous Metal computational camera as an INTEGRATED observation system —
synthetic backend result/trace -> actual production caller observation helpers
-> accepted typed capture adapter -> actual recorder -> immutable copied
evidence -> frozen offline validator -> independently expected outcome — using
bounded model-free fixtures and independent offline validation. The production
implementation remains frozen at M3: `c/qwen36.c`, the capture adapter,
recorder, frozen validator and schema, the M1 backend (`backend_metal.mm`,
`c30e_e1_iq2_gpu_trace.h`), the frozen E1 result header, the qpack sources,
the computational kernels, the other engines, the production Makefile, the
accepted M0–M3R4 runners/verifiers/checkers and ALL historical evidence remain
byte-identical. No new runtime behavior, no new synchronization, no model
launch, no service launch, no actual Metal execution, no inference execution,
no optimization. No synthetic trace or mock computation is described as a
witnessed Metal command-buffer execution. All actual device execution remains
DEFERRED (M5, separately assigned).

**0M4.1 Evidence tiers and integration matrix (binding).** The M4 evidence
tiers are explicitly distinguished and mapped to fixtures (the finalized
requirement-to-fixture matrix is recorded in
`docs/experiments/C30E_E2_3C1_M4_WORKING.md`): standalone adapter qualification
(the 55 accepted adapter fixture groups); M1 backend compile/declaration/
placement qualification (the preserved compile-only controls, ABI qualification
and trace-placement verifier); M2 caller-helper qualification (the 62 accepted
caller scenarios asserting in-process facts); synthetic backend-trace
integration (the new M4 integrated scenarios drive scripted synthetic traces
through the ACTUAL production caller observation helpers, the accepted typed
capture adapter and the actual recorder); production-source placement
qualification (the M1/M2/M2R1/M2R2 placement verifiers with negative mutation
controls on disposable copies only); M3 production compilation/linkage
qualification (the four-profile compile/link bindings and the rejected-
configuration gate matrix re-run); actual inference/device execution: DEFERRED
to M5. The representative model-free integrated fixtures require valid footage
and independent expectations — source-derived emission plans recorded AT DRIVE
TIME, never reconstructed from footage — not only successful helper returns or
local counters.

**0M4.2 Integrated command lifecycle and failure matrix (binding).** The
integrated chain is qualified for: GEMV published+consumed (m4-integrated-gemv:
ENCODE->COMMIT->COMPLETED->PUBLISHED->CONSUMED); MULTI command-level
settlement, with the qualification tiers explicitly distinguished (M4R1
reconciliation — the prior wording overclaimed integrated coverage of
multiplicity one): the integrated validator-qualified tier is
m4-integrated-multi — TWO MULTI commands, EACH driven with TWO
slices/dispatches (count=2 per command) sharing one batched activation,
noncontiguous destination pairs, per-slice exact identified-slice
reconciliation via q36_e1_v2_accept emitting one command-level CONSUMED per
command; MULTI multiplicity one (single-slice) is covered at the CALLER tier
by the preserved multi-one-slice scenario (with multi-many-slices and
multi-mixed), re-run unchanged in the M4 campaign with in-process independent
cross-checks; these caller scenarios assert in-process facts and are NOT
frozen-validator-qualified; the ACTUAL production refusal taxonomy (m4-integrated-refused: all
five refusal categories ADMISSION/ARGUMENT/RESOLVE/RESOURCE/ENCODE driven
through the actual production wrapper; the fixture attests the accepted
CPU-fallback completion contract — the caller-side completion witness after
each failed GPU attempt — exactly as the accepted caller scenarios do; no
production code was modified); and the observed ERROR terminal without
publication (m4-integrated-error: ENCODE->COMMIT->ERROR with no fabricated
stage, no settlement obligation, the command closing unpublished and the
wrapper return unchanged). Each scenario asserts the frozen-validator
classification COMPLETE_FOR_PROFILE with honest unavailable dimensions (GPU
device execution intervals, the SCHEDULED state and clock error remain
UNAVAILABLE), accounting reconciliation (observed=calculated, discarded=0,
excess=0) and in-process contract-backed cross-checks, with API success
asserted separately from qualification. No error path fabricates a stage,
completes an unknown outcome or consumes unpublished output. Per-dispatch
chains inside MULTI are NOT fabricated (UNAVAILABLE, preserved). Caller-side
exclusion without backend invocation, the observed/effective terminal
distinction, unknown submission or terminal dimensions, missing timing facts,
fixture-only injection isolation, malformed and contradictory trace facts and
exact geometry/covered-unit conservation remain covered by the preserved
accepted caller scenarios (eligibility-*, early-refusal-*, error/other/
unknown-terminal, missing-/inconsistent-timestamps, malformed-*,
trace-result-mismatch, fixture-only-isolation) re-run unchanged in the M4
campaign.

**0M4.3 Settlement and ownership coverage (binding).** Aggregate settlement
for single-output commands and exact identified slices for MULTI commands are
qualified by the integrated GEMV (published+consumed) and MULTI (command-level
CONSUMED) scenarios. Homogeneous consumed/discarded settlement, legitimate
incremental MULTI reconciliation, mixed disposition without contradictory
terminal events, duplicate slices and incorrect quantities, aggregate/
identified mixing refusal, output-interval aliasing, stale-token and
cross-context rejection, reused scratch destinations, partial paired GEMV
failure, partial batched success followed by CPU fallback, consumption after
admission-cap closure, parent cancellation and pending-unresolved cleanup, and
subsequent-request noninterference remain covered by the accepted
disposition-* (11), pubreg-* (8), stale-token-forward, parent-cancel-pending,
scratch-reuse, ambiguous-match, duplicate-settle, wrong-quantity,
first-second-gemv, partial-batch-fallback and no-stale-after-finish scenarios,
re-run unchanged. Observation holds no stale ownership after the corresponding
computational lifetime ends, and caller failure metadata cannot be hidden by a
successful adapter subset closure (preserved assertions). Private address
intervals remain private.

**0M4.4 Capacity and validator qualification (binding).** The actual
integrated resource bound — 805 CPU events + 160 GPU events = 965 planned
events, the 16-command GPU limit in each of two eligible forwards and the
maximum authorized event allocation — is qualified by the preserved cap-16,
two-forward-caps, final-scope-cleanup and observation-failure-stop scenarios
re-run in the M4 campaign: the admission cap cannot be exceeded; extra
computations proceed without GPU observation; already-admitted commands retain
settlement capacity; second-forward accounting is independent; lifecycle and
reserved capacity remain intact; no overflow or silent evidence truncation.
The frozen validator qualifies supported-scope conservation and identity with
independent expectations; its strict cross-scope identity model limitation is
preserved and maximal capacity/identity qualification is separated from
unsupported multi-scope validator assertions. The validator was NOT modified
and no expectations were fabricated to obtain a completeness decision.
Critical-path and recoverable-time eligibility remain UNKNOWN.

**0M4.5 Negative controls (binding).** Evidence-mutation negative controls
(m4-negative-mutations) run EXCLUSIVELY on disposable in-process copies of
captured evidence against the FROZEN validator: the unmutated control qualifies
COMPLETE_FOR_PROFILE, and mutations M0–M8 are each detected with the intended
finding (M0 drop GPU PUBLISHED -> the committed fixture asserts EXPECTED_MISSING
against the independent source-derived plan (non-complete classification, at
least one non-INFO finding, required finding kind EXPECTED_MISSING); the
committed normal AND sanitizer evidence both record class=DESCRIPTIVE_INCOMPLETE
with WARNING-severity TEMPORAL_COVERAGE_MISSING, SEQUENCE_GAP, EXPECTED_MISSING
and RECONCILIATION_CONTRADICTION — GPU_LIFECYCLE_CONFLICT is NOT recorded by
the committed evidence and is NOT claimed (M4R1 accuracy correction);
M1 duplicate GPU COMMIT -> INVALID + DUPLICATE_KEY; M2 reparent to a
nonexistent task -> INVALID + PARENT_MISSING; M3 fabricated gpu_time_valid with
zero device interval -> in-process contract audit rejection — the frozen
validator's honest OPTIONAL scoping does not re-derive payload availability
consistency, observed and recorded, NOT a validator defect claim; M4 MoE
COMPLETED -> CANCELLED -> INDETERMINATE -> TASK_LIFECYCLE_COVERAGE_MISSING; M5
CONSUMED moved to a foreign command id -> in-process audit rejection; M6 drop
request COMPLETED -> DESCRIPTIVE_INCOMPLETE + TASK_LIFECYCLE_COVERAGE_MISSING;
M7 drop GPU COMMIT with stats still claiming 17 -> DESCRIPTIVE_INCOMPLETE +
RECONCILIATION_CONTRADICTION; M8 drop CONSUMED and decrement every recorder
counter consistently -> DESCRIPTIVE_INCOMPLETE + EXPECTED_MISSING against the
independent plan). The required integrated-regression categories are covered by
these evidence controls plus the preserved placement mutation controls:
missing backend observation / missing or misplaced actual consumer hook /
incorrect trace folding boundary (the accept-hook, scratch-hook-position,
multi-trace and request-finish mutations); incorrect enum translation (the
caller-multiplicity mutation); unsupported execution profile admitted /
E1-accounting gate incorrectly controlling CCTV (the admission,
accelerated-exclusion and gate mutations plus the eligibility and
e1-independence fixtures); missing cap enforcement (the region-bound mutation
plus the cap fixtures); publication mistaken for consumption and incorrect
discard/overwrite boundary (M0/M5 and the disposition fixtures); missing
closure or cleanup (the final-scope-cleanup fixture). A compilation failure,
crash or generic nonzero exit does NOT establish successful detection of a
semantic defect.

**0M4.6 Preservation and noninterference campaign (binding).** `sh
c/tests/run_c30e_cctv_m4.sh` re-runs the accepted preservation set into one new
independent evidence bundle: all 55 accepted adapter fixture groups; all 19
accepted typed CPU integration scenarios; the accepted lifecycle regression
obligations; the M1 plain-C and Objective-C++ ABI qualification plus the M1
production/lifetime-test compile-only controls; the 62 accepted M2/M2R1/M2R2
caller fixtures (the 61 named scenarios plus optin-invalid driven across its
six invalid env values); the M2/M2R1/M2R2 production source-placement
verifiers with their baseline detections; the M3 (20), M3R1 (12) and M3R2 (2)
rejected-configuration gate matrix plus the M3R4 corrected indirect-carrier
configuration controls (make -n dry runs in an isolated baseline tree); and
the five new M4 integrated scenarios — every model-free fixture under strict
normal AND fail-fast ASan/UBSan configurations. Compile-OFF and runtime-OFF
isolation are preserved (compile-off + defined-symbol controls; optin-off,
metal-not-requested, observation-failure-stop). Synthetic observation failure
does not change the synthetic inference decision, numerical result, fallback
choice or existing E1 accounting behavior (inference-preservation,
e1-off-independence, e1-on-preservation re-run unchanged). The M2R1/M2R2
isolated baseline defect probes and the M3R4 bounded permit-flag matrix are
NOT re-executed by the M4 runner; they remain preserved byte-identical in their
committed M2R2/M3R4 runners and evidence (protected paths). Where
noninterference cannot be established without real execution, that part is
explicitly DEFERRED to M5. No measured real-world camera overhead is claimed
from compile-only or synthetic evidence.

**0M4.7 Privacy, resource and evidence closure (binding).** All new emitted
footage and metadata contain only the permitted logical identities and labels:
no raw GPU addresses, output-buffer pointers, hardware handles, model data,
prompts or credentials (privacy-identities re-run; the M4 scenario
cross-checks assert the logical identity/label fields). The evidence campaign
binds the exact predecessor and implementation SHA (M4 assignment baseline
248c39015601ed6c4d0e86adcb61495c964bcd89), the relevant source hashes,
compiler identity and build flags, executable/object hashes, the exact commands
and execution classifications, exit statuses and fixture counts, the resource
measurements and the positive/negative control results, with a SHA256SUMS
manifest, manifest verification and the scoped protected-path checker.
Explicit deferred capabilities are recorded: actual device submission and
execution qualification; GPU device-side execution interval; SCHEDULED
observation; qualified GPU/host clock correlation; whole-request/full-profile
coverage; critical-path and recoverable-time eligibility. No performance or
optimization claim is authorized.

**0M4.8 Authorized scope and checkpoint (binding).** Authorized M4 files:
`c/tests/test_qwen36_cctv_metal.c` (the ADDITIVE integrated fixture extension
only — the 62 accepted caller scenarios and their assertions are unchanged);
`c/tests/run_c30e_cctv_m4.sh` (qualification runner);
`tests/check_c30e_protected_paths_m4.sh` (scoped protected-path checker); this
contract amendment (§0M4); the M4 evidence (`docs/experiments/evidence/
C30E_E2_3C1_M4/*`); the session handover (§51) and the M4 working checkpoint
document. The production implementation remains frozen at M3; qualification
discovered NO production defect (the only production-contract interaction is
the fixture-side CPU-fallback completion witness, an accepted caller
obligation). The M4 qualification campaign executed green end-to-end
(validation run run-20261217T063908Z: 317/317 steps, 0 failures; manifest
verification 322/322 OK; all five M4 scenarios COMPLETE_FOR_PROFILE under
normal and sanitizer configurations); the final evidence run is re-executed
after this amendment (the bindings hash the amended contract) into the
committed evidence directory. This executor does NOT self-accept; the record
stops for independent review. M5: NOT STARTED.

---

## 0M4R1. E2.3c1-M4R1 — Qualification Record Closure (superseding)

Independent review of E2.3c1-M4 verified the remote revision, the selected
protected source blobs, the integrated scenario implementations, the 317
successful campaign status records, the selected evidence hashes and the
production refusal translation taxonomy, and directed this narrowly bounded
qualification-record closure (assignment E2.3c1-M4R1). M0–M3R4 are NOT
reopened and M4 is NOT redesigned. Baseline verified before any change:
branch `feature-C30E-CCTV`; local HEAD, the `fork/feature-C30E-CCTV`
tracking reference and the actual remote HEAD (`git ls-remote fork
refs/heads/feature-C30E-CCTV`) ALL equal
`361f56687f3021b63e36941890823c6f960e56f2` ("Record verified E2.3c1-M4
push"). This closure amends ONLY: this contract (the two §0M4 accuracy
corrections recorded below plus this superseding section), the M4 working
checkpoint document, the session handover (§52) and ONE new campaign
evidence directory under `docs/experiments/evidence/C30E_E2_3C1_M4/`. All
production sources, test sources, scripts, accepted tools, the schema, the
frozen validator and ALL historical evidence remain byte-identical. No
executable modification was necessary or authorized; any such necessity
would STOP the closure and require separate authorization. No actual Metal
execution, model launch, inference or service execution was performed; no
performance claim is made.

**0M4R1.1 Production refusal taxonomy — closed (interpretation 2).** The
independent reviewer selects interpretation 2. The qualified production
refusal taxonomy is EXACTLY the five caller-producible categories driven
through the actual production wrapper by `m4-integrated-refused`:
ADMISSION, ARGUMENT, RESOLVE, RESOURCE, ENCODE. Support (frozen schema and
production translation, both unmodified):

- The frozen schema enum `c30e_gpu_refusal` (`c/c30e_cctv_observer.h`)
  reserves NONE=0, ADMISSION=1, ARGUMENT=2, RESOLVE=3, RESOURCE=4,
  ENCODE=5, UNSUPPORTED=6, TEST_INJECTED=7.
- `C30E_GPU_REFUSAL_UNSUPPORTED` (6) exists in the frozen schema but has NO
  production mapping through the qualified Qwen caller: the production
  translation `q36_cctv_gpu_translate_refusal` (`c/qwen36.c`) maps only
  ADMISSION/ARGUMENT/RESOLVE/RESOURCE/ENCODE and returns a translation
  failure (GPU exclusion) for every other value; the symbol appears nowhere
  else in production or test sources. No artificial producer was added for
  it, and no sixth production refusal may be fabricated.
- The E1 backend refusal domain (`ColiIq2Refusal`, `c/c30e_e1_iq2_result.h`;
  documented in `c/c30e_e1_iq2_gpu_trace.h`) contains no unsupported
  category: 0 unknown, 1 admission, 2 argument, 3 resolve, 4 resource,
  5 encode, 6 test-injected [fixture-only].
- UNKNOWN is not a demonstrated refusal category: E1 `REFUSAL_UNKNOWN`
  translates to schema NONE — the ABSENCE of a refusal — only where the
  submission facts support that interpretation (SUBMITTED or
  SUBMISSION_UNKNOWN), and the translation fails otherwise; it is never a
  schema refusal category.
- TEST_INJECTED remains fixture-only: the production fold rejects
  `trace->injected` and `COLI_IQ2_REFUSAL_TEST_INJECTED` outright
  (translation failure), and the schema value is reachable only through the
  build-gated test hooks.

**0M4R1.2 M4-F01 — negative-control record accuracy (corrected).** The
§0M4.5 description of the M0 drop-PUBLISHED mutation was inaccurate and is
corrected in place by this amendment. The committed fixture
(`case_m4_negative_mutations` in `c/tests/test_qwen36_cctv_metal.c`)
asserts EXPECTED_MISSING against the independent source-derived plan: the
frozen validator must return a non-COMPLETE_FOR_PROFILE classification with
at least one non-INFO finding and the required finding kind EXPECTED_MISSING.
The committed normal AND sanitizer evidence
(`run-20261217T064820Z/m4-m4-negative-mutations.log` and
`m4-san-m4-negative-mutations.log`) both record
`neg-m0-drop-published class=DESCRIPTIVE_INCOMPLETE` with WARNING-severity
TEMPORAL_COVERAGE_MISSING, SEQUENCE_GAP, EXPECTED_MISSING and
RECONCILIATION_CONTRADICTION findings. GPU_LIFECYCLE_CONFLICT is NOT
recorded by the committed evidence in either configuration and is NOT
claimed. The frozen validator and the mutation fixture were NOT modified to
match documentation; the documentation was reconciled to the committed
assertions and recorded findings.

**0M4R1.3 M4-F02 — resource qualification accuracy (corrected).** Two
distinct measurements are explicitly separated:

- A. Aggregate camera allocation ceiling (the 64 MiB capture allocation
  bound). Evidence: the accepted adapter capacity fixture's allocation
  evidence, recorded identically in the committed normal and sanitizer
  adapter logs (`run-20261217T064820Z/adapter-normal-fixtures.log` and
  `adapter-san-fixtures.log`: "M0 capacity: allocation_sites=3
  aggregate_bound=1581712 bytes (ceiling 67108864)"): 3 allocation sites,
  aggregate bound 1,581,712 bytes against the 67,108,864-byte (64 MiB)
  ceiling — the bound is far below the ceiling. The capacity scenarios
  cap-16, two-forward-caps, final-scope-cleanup and
  observation-failure-stop exit 0 under both configurations.
- B. Evidence directory storage size — a separate on-disk storage
  measurement of the evidence bundles themselves (the committed M4 evidence
  tree is ≈2.8 MiB for 648 files; each run ≈1.4 MiB). It is NOT proof of
  compliance with the camera allocation ceiling and is never offered as
  such.

Preserved unchanged: the accepted 965-event allocation plan (805 CPU + 160
GPU), the 16-command per-forward GPU cap and the single 64 MiB resource
ceiling. The M4R1 closure run re-verifies A from its own fresh evidence.

**0M4R1.4 M4-F03 — MULTI evidence tier accuracy (reconciled).** The actual
qualification tiers are recorded without overclaim (§0M4.2 corrected in
place): the integrated validator-qualified tier is `m4-integrated-multi` —
TWO MULTI commands, EACH driven with TWO slices/dispatches sharing one
batched activation, noncontiguous destination pairs, per-slice exact
identified-slice reconciliation and one command-level CONSUMED per command,
COMPLETE_FOR_PROFILE under normal and sanitizer builds; MULTI multiplicity
one (single-slice) is covered at the CALLER tier by the preserved
`multi-one-slice` scenario (with `multi-many-slices` and `multi-mixed`),
re-run unchanged with in-process independent cross-checks, NOT
frozen-validator-qualified. Assignment determination (the original M4
assignment, read for this closure): the integration-fixture obligation is
M4.1's "a representative model-free integrated fixture ... [with] valid
footage and independent expectations"; the M4.2 matrix bullet "MULTI with
multiplicity one and multiple slices" does NOT expressly mandate a
frozen-validator-qualified integrated scenario for every MULTI multiplicity
configuration, and the assignment's frozen-validator obligation (M4.4) is
scoped to capacity/conservation/identity qualification. One-slice integrated
validator coverage was therefore NOT expressly mandatory; the residual was
the documentation overclaim, now reconciled. No implementation work was
added. If independent review later disagrees with this determination, the
precise residual obligation would be an integrated validator-qualified
scenario driving a single-slice MULTI command — new implementation work
requiring separate authorization; it is NOT silently absorbed here.

**0M4R1.5 Closure evidence run (binding).** The existing M4 campaign runner
(`c/tests/run_c30e_cctv_m4.sh`) is re-executed UNMODIFIED — no file change;
only its documented environment interface is used (`M4_ASSIGNMENT_BASELINE`
set to the M4R1 baseline
`361f56687f3021b63e36941890823c6f960e56f2`; the evidence directory takes
the runner's default `run-<UTC stamp>` form under the M4 evidence tree) —
into ONE new evidence run whose exact directory is recorded in the M4
working document and handover §52. The run binds: base_revision
361f5668..., this amended contract (bindings.txt contract hash), and the
protected-path verification against the M4R1 baseline. Required results,
verified before publication: every status record exit 0 (317 records, 0
failures); all five M4 integrated scenarios green under normal AND
fail-fast ASan/UBSan; the M0 negative-control detection exactly as recorded
in 0M4R1.2; the allocation evidence exactly as recorded in 0M4R1.3; SHA256
manifest completeness and integrity (manifest verification all OK, 0
FAILED, re-verified independently); bindings hashing THIS amended contract;
protected paths PASSED against
`361f56687f3021b63e36941890823c6f960e56f2`; and isolated committed-tree
extraction consistency for the bound sources and the manifest. Historical
M4 evidence (`run-20261217T063908Z`, `run-20261217T064820Z`) remains
preserved byte-identical. No repeated campaign without a concrete,
documented failure requiring investigation.

**0M4R1.6 Status and limits.** Qualification-record closure complete for
the authorized scope; the executor does NOT self-accept; the record stops
for independent review. M5: NOT STARTED. Critical-path eligibility:
UNKNOWN. Recoverable-time eligibility: UNKNOWN. Actual Metal execution
DEFERRED. All binding limitations of §0M4 remain in force.

---

## 0M5A. E2.3c1-M5A — Real Metal Command Observation (superseding)

Assignment E2.3c1-M5A explicitly authorizes bounded, model-free execution on
the local Apple Silicon Metal device. Branch `feature-C30E-CCTV`; local HEAD,
the `fork/feature-C30E-CCTV` tracking reference and actual remote HEAD were all
verified as `f4ba560ec1432332784aeb029f891318a07c8227` before changes. The
assignment records M0–M4R1 independently ACCEPTED within their documented
implementation, build and offline qualification scopes. Those stages are NOT
reopened. Full model loading/inference and service execution remain forbidden,
as do M5B, C31, optimization, kernel changes and production timing redesign.
This executor does not self-accept; M5A stops for independent review.

**0M5A.1 Authorized implementation route (binding).** The only executable
addition is the qualification-specific harness
`c/tests/test_qwen36_cctv_m5a_live.c`, its scoped runner/verifier and overhead
analysis tool. The harness includes the unmodified `qwen36.c` using the accepted
M4 integration-test boundary route, but links the genuine unmodified
`backend_metal.mm`; no backend stub may satisfy positive evidence. Page-aligned
bounded IQ2_XXS weights are registered with `coli_metal_register_checked` and
unregistered before host free. GEMV drives `q36_iq2_xxs_metal_try`; MULTI drives
`q36_iq2_xxs_metal_multi_w` with two identified noncontiguous output slices.
The genuine traced backend supplies every submission, terminal, publication and
host-stage fact. Caller settlement uses `q36_e1_v2_accept`. The existing typed
capture adapter, recorder, schema, E1 ABI and frozen validator are unmodified.
No parallel production camera path, synchronization, callback, clock, wait or
production observation mechanism is introduced. Protected production changes
would require a STOP and separate authorization; preflight established that
none is required.

**0M5A.2 Build, workload and numerical controls (binding).** The intended C
profile is `-O1 -Xclang -fopenmp` with the accepted camera/test definitions and
Homebrew libomp; the genuine backend is compiled as Objective-C++17 with ARC,
`-O3` and `-DCOLI_METAL`. Linkage includes Metal, Foundation, Accelerate, libomp,
libm, pthread and libc++; object/executable symbol inspection must establish the
genuine traced GEMV and MULTI definitions and absence of stub satisfaction.
The deterministic workload is I=256, O=8. Expected outputs are independently
computed BEFORE Metal execution with the accepted CPU integer IQ2 reference;
all values must be finite and normalized maximum absolute error must be <=1e-5.
Positive qualification uses one real GEMV command and one real two-slice MULTI
command, each in a fresh process and one eligible forward. Runtime OFF and ON
use the same executable and identical inputs; output/reference bytes, return
status and E1 submitted/completed/published/consumed accounting are compared.
A second fresh-process GEMV run checks subsequent-run isolation. Accepted M4R1
compile-OFF/profile evidence is preserved and requalified once through the
unmodified campaign runner rather than reinterpreted as live execution.

**0M5A.3 Evidence and resource bounds (binding).** Every positive command must
demonstrate ENCODE -> COMMIT -> COMPLETED -> PUBLISHED -> CONSUMED through real
backend facts, numerical publication correctness, exact output settlement,
clean recorder closure and frozen-validator COMPLETE_FOR_PROFILE against
source-derived expectations recorded at drive time. Wrapper success alone is
insufficient. Immutable copied manifest/stats/event records, numerical outputs,
environment/linkage/source/executable hashes, statuses, findings, allocation
facts and protected-path checks are bound into ONE scoped M5A evidence directory
with a verified SHA256 manifest and isolated committed-tree verification.
Capacity remains 805 CPU + 160 GPU = 965 planned events, 16 GPU commands per
eligible forward, at most two eligible forwards, 1024 physical / 1023 usable
ring slots, single-producer ownership, reserved terminal capacity and a single
64 MiB aggregate camera allocation ceiling. Actual allocation fields, never
evidence-directory storage size, are authoritative. Per-positive/control
process timeout is 60 seconds; overhead-process timeout is 120 seconds.

**0M5A.4 Bounded host-overhead observation (binding).** Exactly six equivalent
OFF/ON process pairs use two warm-up and eight measured GEMV operations per
process (ten ON commands in one forward, below the 16-command cap). Raw
host-monotonic wrapper samples, initialization and collection/validation
durations and variability are retained. Host-visible operation duration is NOT
GPU kernel duration. The result supports only a bounded model-free observation;
production inference overhead, throughput, critical-path eligibility and
recoverable-time eligibility remain UNKNOWN, including when samples are noisy.

**0M5A.5 Preserved limitations and completion stop.** GPU device-side intervals
and qualified GPU/host clock error remain UNAVAILABLE; SCHEDULED remains
UNAVAILABLE; per-dispatch lifecycle chains inside MULTI remain UNAVAILABLE;
parented per-command CPU-fallback TASK records, whole-request/full-profile
coverage, caller-provenance authentication and async MoE observation remain
UNAVAILABLE; trunk IQ2 projection coverage remains T=0. Live coverage applies
ONLY to operations genuinely executed and witnessed. This model-free real Metal
workload is NOT actual Qwen model inference. Historical evidence and all
accepted M0–M4R1 sources/tools remain preserved. Publication is limited to the
authorized additive harness/runner/verifier/analysis files, this amendment, the
M5A working document, session handover append and the scoped evidence directory.
After manifest, isolated-tree and actual remote-HEAD verification, STOP for
independent review. No self-acceptance. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.

## 0M5B. E2.3c1-M5B — Live Qwen Computational Camera Qualification (blocked record)

Assignment E2.3c1-M5B authorized bounded actual Qwen text inference against the
accepted synchronous IQ2_XXS Metal production profile. The local/tracking/actual
remote baseline was `5eae4837c78179f91738c5aecbe7f4258d7982dd`; assignment-
supplied M0–M5A acceptance and M5A publication closure were preserved.

**0M5B.1 Actual bounded execution.** Exactly four full model-launch attempts were
made with one existing canonical Qwen3.6-35B-A3B UD-IQ2_XXS model, one synthetic
56-byte/12-token prompt, at most two generated tokens, deterministic sampling,
64-token context, one slot and no service listener. The first OFF and the timed
ON attempts reached their load timeouts before READY; the bounded-cache OFF arm
completed normally; the final ON arm completed under LLDB. OFF and ON output
bytes matched (`0a0a3c7468696e6b3e`), but this does not establish model-state
equivalence. The ON timed comparison is UNAVAILABLE.

**0M5B.2 No positive Metal qualification.** The successful ON inference reported
that zero-copy gate/up registration was not enabled and its E1 accounting showed
CPU-only IQ2 execution with zero GPU submitted/completed/published/consumed
units in prefill and decode. Consequently real-inference GEMV and MULTI are both
unobserved. No request admission, command lifecycle, publication, consumption,
capacity, allocation or final observation-closure claim is established from
recorder evidence.

**0M5B.3 Extraction defect and hard stop.** The additive read-only LLDB route
reached the genuine `c30e_cctv_capture_evidence_release` boundary after request
completion, but its first callback omitted `import lldb` and exited without
copying finalized evidence. The import defect is corrected in the additive tool
and a no-model import check passes, but no corrected extraction has occurred.
The four-launch budget is exhausted; no further inference was run. Frozen-
validator status and all evidence-dependent dimensions are UNAVAILABLE. This is
a BLOCKED qualification record, not M5B acceptance. Any new launch, Metal
registration experiment or corrected-callback validation needs separate
authorization. No optimization, C31 or self-acceptance. Critical-path and
recoverable-time eligibility remain UNKNOWN.

---

## 0M5BR1. E2.3c1-M5BR1 — Metal Runtime and Evidence Extraction Closure (partial)

Baseline `1f38f5b036b0a792d85cd5d326db5d0dba6c8516` was verified locally, at the
tracking reference and actual remote. The M5B failure remains preserved. The
production runtime requires Metal enablement plus zero-copy mapping/registration;
this continuation bound `COLI_METAL_IQ2_XXS=1`, `COLI_METAL_IQ2_ZC_REG=1`,
`Q36_GQ_ZC=1`, `COLI_METAL_IQ2_XXS_BATCH=1`, `COLI_METAL_IQ2_FUSE_GU=0` and the
accepted exclusions. Environment alone was not treated as execution evidence.

**0M5BR1.1 Extraction gate.** The corrected LLDB mechanism exports only logical,
pointer-free evidence and scalar metadata, never raw addresses, pointer-bearing
evidence or unrestricted memory. The model-free genuine-Metal gate extracted 17
events byte-identically to the finalized M5A records, reconciled ordering,
identity and settlement, passed the unchanged frozen validator
COMPLETE_FOR_PROFILE and rejected missing/truncated/malformed controls. The
prelaunch gate then authorized at most two model launches.

**0M5BR1.2 Genuine ON inference.** The first launch completed actual Qwen text
inference with 78 registered zero-copy ranges (5,399,347,200 bytes), positive
prefill/decode GPU accounting, no fallback and successful finalized extraction:
889 events, 32 admitted commands (16 per forward), all with ENCODE -> COMMIT ->
COMPLETED -> PUBLISHED -> CONSUMED. Actual kinds were 29 GEMV and 3 MULTI. The
aggregate bound was 1,581,712 bytes, below 64 MiB, with no loss or cleanup
failure. Frozen-validator `validator-r6.log` reports COMPLETE_FOR_PROFILE, 63
dimensions and zero unqualified. Its expectation/provenance independence remains
for independent review; no self-acceptance is implied.

**0M5BR1.3 OFF limitation and stop.** The second launch established identical
registration and E1 accounting lines, but the driver's buffered-stdout/select
watchdog failed to preserve DONE/output bytes. The watchdog implementation was
corrected without another launch. OFF/ON output/token and timing comparisons are
UNAVAILABLE; full numerical/KV/recurrent-state equivalence is not claimed.
Exactly two launches were used and no third is authorized. Status is PARTIAL,
not complete noninterference qualification. All prior unavailable dimensions,
bounded coverage and UNKNOWN critical-path/recoverable-time eligibility remain.
STOP for independent review. No optimization or C31.

---

## 0M5BR2. E2.3c1-M5BR2 — Qualification Closure

Baseline `b18eab13a9e3806385de21281d911424ba759000` was verified locally, at the
tracking reference and actual remote. No accepted production implementation,
Metal runtime configuration, bounded camera architecture or historical evidence
was reopened. Exactly two further model launches were authorized and consumed.

**0M5BR2.1 F01 expectation provenance.** The independent 17-event model-free
fixture plan passes the unchanged frozen validator COMPLETE_FOR_PROFILE with 63
dimensions and zero unqualified; extracted/fixture manifest, stats and events
retain identical Git blob identities. The 889-event plan is source/request-bound
for request/two-forward/40-layer topology, task and parent identities, admission
caps, ordering and settlement: 729 TASK + 160 GPU = 889 events and 242 parents.
Exact realized GEMV/MULTI route ordering is execution-dependent, not independently
predicted, so independence assertions are intentionally cleared. The validator
therefore reports INDETERMINATE with unqualified mask 9 (IDENTITY|RELATIONSHIP),
not COMPLETE_FOR_PROFILE. Missing-event, wrong-task, wrong-parent, wrong-order
and incomplete-settlement controls are all explicitly detected. All six
historical validator iterations and byte-equivalence evidence are preserved.

**0M5BR2.2 F02 protocol qualification and matched execution.** The direct driver
uses unbuffered deadline-aware framed reads, exact-length payload handling,
request-identity/length validation, a bounded watchdog and incremental raw and
parsed preservation on success and failure. Twelve model-free synthetic controls
passed: READY/STAT, ACCEPT/DATA/DONE, coalesced records, fragmented lines and
payloads, delayed output, early/late EOF, truncated payload, malformed and
negative lengths, wrong ACCEPT/DATA/DONE identities and missing DONE.

The prelaunch gate passed before either launch. OFF and ON then completed direct
protocol inference, each generating two tokens with bytes
`0a0a3c7468696e6b3e`, DONE and exit 0. Only C30E_CCTV differs in the recorded
matched environments. Both registered 78 ranges / 5,399,347,200 bytes and have
identical positive E1 GPU accounting with zero fallback/discard/pending work.
Output bytes also match preserved M5BR1 ON. These bytes and counts do not
establish token identity equivalence. Full numerical/KV/recurrent-state
equivalence is UNAVAILABLE. One pair supplies descriptive timing only, not a
statistically reliable overhead claim. Accepted M5BR1 footage supplies genuine
camera extraction qualification; no additional debugger launch was made.

All prior unavailable dimensions and the 965-event plan, 16-command cap,
two-forward limit, single producer and 64 MiB ceiling are preserved. F01 is
closed with the declared independence limitation; F02 is closed. Status is
executor-reported qualification closure, not independent acceptance. STOP for
independent review. No optimization or C31. Critical-path and recoverable-time
eligibility remain UNKNOWN.

---

## 1. Actual execution-boundary inventory

### 1.1 The three synchronous IQ2_XXS backend paths

All three paths live in `c/backend_metal.mm` and share one lifecycle skeleton.
Each is synchronous at the Qwen call site: the call returns only after
`[cb waitUntilCompleted]` and, on success, after the host output copy.

| Path | Entry (public) | Outcome function | Dispatch shape |
|---|---|---|---|
| GEMV (S=1) | `coli_metal_iq2_xxs_gemv` / `_profile` (backend_metal.mm:2806–2819) | `coli_iq2_gemv_outcome` (:2686) | one threadgroup grid `((O+3)/4,1,1)×128` |
| GEMM (D2, batch rows ≤64) | `coli_metal_iq2_xxs_gemm` (:2915) | `coli_iq2_gemm_outcome` (:2821) | one dispatch, grid `((O+3)/4,batch,1)` |
| Multi (D3, count ≤512 matrices) | `coli_metal_iq2_xxs_multi` (:3046) | `coli_iq2_multi_outcome` (:2925) | one command buffer, `count` dispatches, one wait, scatter after completion |

**Critical inventory fact (verified by caller search at baseline):**
`coli_iq2_gemm_outcome` / `coli_metal_iq2_xxs_gemm` have **no production
caller** in `c/qwen36.c` or `c/colibri.c` at this revision. The Qwen S>1
expert path reaches the backend exclusively through
`coli_iq2_multi_outcome` (count=2 per 64-row chunk, qwen36.c:3407). The D2
GEMM kernel is backend/test surface only. The camera design therefore binds
its capacity plan to GEMV and MULTI commands; the GEMM kind remains covered by
the proposed ABI for completeness and is declared unreachable in the supported
Qwen profile (§3.1).

### 1.2 Boundary sequence inside each outcome function

Verified identical for GEMV/GEMM/MULTI (line numbers from
`coli_iq2_gemv_outcome`, backend_metal.mm:2686–2805):

1. **Result mandatory.** `if (!result) return 0;` — fresh
   `ColiIq2Result` written per call; initialized
   `NOT_SUBMITTED / TERMINAL_UNKNOWN×2 / PUBLICATION_UNKNOWN / REFUSAL_ADMISSION`
   (c/c30e_e1_iq2_result.h:14–43). This private plain-C ABI is the existing
   typed observation channel; the public `backend_metal.h` boolean symbols
   remain unchanged.
2. **Admission.** `BackendCallGuard call;` (:1058) — shared lock on
   `g_teardown_admission_mtx` plus registry lock; `active` only when
   `!g_registry_closed` (:1048). `!call.active` → return 0 with refusal left
   at `ADMISSION`. This is the boundary that distinguishes a real attempt from
   a call during shutdown/teardown.
3. **Argument validation.** device/pipeline readiness (`g_dev`, `g_iq2_xxs`,
   `g_iq2_gemm`, `g_iq2_width_ok`), null pointers, `I%256==0`, batch/count
   ranges (GEMM `batch≤64`; MULTI `count≤512`, `batch≤64`) → refusal
   `ARGUMENT`.
4. **Geometry overflow checks** (row bytes, output bytes, scratch sizes) →
   refusal `ARGUMENT` (no submission).
5. **Resource resolve.** `SlabLeaseScope` RAII (:1128) then
   `resolve(weights, wbytes, &wa)` (:1723): validates the complete range
   against one active registration and acquires its lease under `g_slab_mtx`.
   Failure → refusal `RESOLVE`. Zero-copy callers (`tp==NULL`, the expert
   path) fall back to CPU as a unit; the copy-buffer caller path
   (`newBufferWithBytes`) failure → refusal `RESOURCE`.
   MULTI additionally validates **all destinations before any resolve**
   (null/overlap/overflow checks) and resolves **every weight before
   encoding** — a single unresolved pointer makes the whole call a CPU
   fallback, never a partially resolved GPU result (:2947–2975).
6. **Scratch serialization.** `std::lock_guard<std::mutex> lk(g_iq2_mtx)`
   around the shared scratch buffers (`g_iq2_xq`, `g_iq2_dx`, `g_iq2_y` /
   `g_iq2_ymulti`); `ensure()` growth failure → refusal `RESOURCE`. This is
   an existing lock; the camera adds none.
7. **Activation staging.** `memcpy` of quantized activations into the scratch
   MTLBuffers (weights are zero-copy registered slabs; activations are copied).
8. **Encode.** `[g_queue commandBuffer]` → `[cb computeCommandEncoder]`; nil
   encoder → refusal `ENCODE`. Pipeline state, buffers, offsets and
   `dispatchThreadgroups` are encoded; `[e endEncoding]`.
9. **Submission (the real device boundary).**
   `lease_bag_submit(cb, &lease_scope.bag); [cb commit];` then
   `result->submission = COLI_IQ2_SUBMITTED` (:2787–2790). The SUBMITTED flag
   is set **only after commit**; every refusal above is an attempt with no
   device work. `lease_bag_submit` (:1133) transfers the slab leases into a
   heap-owned bag released by the command buffer's existing
   `addCompletedHandler` — the camera adds no completion handler.
10. **Observed completion.** `[cb waitUntilCompleted]; status = cb.status`
    (the existing synchronous wait — not added by observation);
    `iq2_result_terminal()` (:1222) classifies observed vs effective terminal
    and sets `publication = NOT_PUBLISHED`. Under the lifetime-test gate the
    effective terminal can differ from observed (simulated error after a real
    Completed → `injected` flag); in production they coincide.
11. **Error terminal.** `status != Completed` → bounded stderr diagnostic,
    return 0. The caller falls back to CPU; completed-but-unpublished work is
    discarded (E1 accounts it as completed-unpublished/discarded, never as
    success).
12. **Publication.** `memcpy(y, [g_iq2_y contents], y_bytes)` then
    `result->publication = COLI_IQ2_PUBLISHED` (:2799–2801). Publication is
    the completed host output copy. MULTI scatters all `count` outputs before
    setting PUBLISHED.
13. **Optional profiling timing.** `ColiMetalIq2Timing` (backend_metal.h:95–113)
    is filled only when `timing != NULL`; `gpu_execution_ns` is the
    `GPUStartTime..GPUEndTime` interval (Mach-relative host time, zero until
    completion). The camera does not consume this field (§4.2).

### 1.3 Ownership and synchronization (preserved, not extended)

- `BackendCallGuard` (:1058): teardown admission + guarded-call count;
  shutdown waits for drain (`g_guarded_calls_drained`). Comment at :1056:
  "A guarded public call retains backend state through host output
  consumption, not merely until the GPU completion handler releases the
  mapping lease."
- `SlabLeaseScope`/`SlabLeaseBag`/`lease_bag_submit` (:1116–1151): synchronous
  lease coverage through commit; completion-handler release; RAII unwind for
  pre-submit failures. E1 safety contract (surveillance §7) is implemented by
  this machinery; the camera must not disturb it.
- `g_iq2_mtx`: scratch-buffer serialization (existing).
- `g_slab_mtx`: registry + lease serialization (existing).
- `coli_metal_owner_hold/release` (backend_metal.h:135–139; qwen36.c:3435,
  3466): the dense `matmul_d` path pins the registered mapping across the
  Metal attempt **and** the CPU fallback. Preserved unchanged.

### 1.4 Qwen call sites and gates (c/qwen36.c at baseline)

Gates:

- `q36_iq2_metal_enabled()` (:795): compile gate `COLI_METAL` (Makefile
  `METAL=1` → `-DCOLI_METAL`, c/Makefile:715–725) + runtime env
  `COLI_METAL_IQ2_XXS` + `coli_metal_init()` via `pthread_once`;
  `c30e_force_cpu` under `C30E_FIRST_DIVERGENCE`.
- `q36_iq2_expert_metal_enabled()` (:5387): metal enabled + zero-copy state
  resolved + (copied-slot registration via `q36_iq2_gq_alloc` →
  `coli_metal_register_checked`, qwen36.c:847–858, or successful zero-copy
  gate/up shard registration `q36_iq2_zc_register`, :5293, which requires
  `COLI_METAL_IQ2_ZC_REG=1` and bounds each range by device
  `maxBufferLength`, split at 16 KiB-aligned expert boundaries).
- D2 batch: `q36_iq2_batch_on()` — env `COLI_METAL_IQ2_XXS_BATCH` (opt-in).
- D3 fuse: `q36_iq2_fuse_gu_on()` — env `COLI_METAL_IQ2_FUSE_GU` (opt-in).

Call sites (every one synchronous on the calling thread):

| # | Site | Path | Backend entry | Shape gate | Notes |
|---|---|---|---|---|---|
| 1 | `matmul_d` :3425 (try at :3436) | dense/GGUF projection GEMV | `q36_iq2_xxs_metal_try` → `coli_iq2_gemv_outcome` | `t==GQ_IQ2_XXS`, `S==1`, `gq_int_ok` | owner-hold spans attempt+fallback (:3435/:3466); accept at :3439; CPU-scratch discard at :3456 |
| 2 | `q36_iq2_xxs_metal_try` :3175 | tensor-cached GEMV | gemv_outcome | S==1 | E1 record + fallback counters |
| 3 | `q36_iq2_xxs_metal_try_act` :3209 | act-quantized GEMV (down) | gemv_outcome | S==1 | down is **structurally ineligible** in this checkpoint (IQ3_XXS/IQ4_XS/Q3_K, never IQ2 — :7762 comment); `Q36_IQ2_FB_DOWN` recorded, branch kept honest |
| 4 | `q36_iq2_xxs_metal_try2_act` :3244 | gate+up as two sequential GEMV outcomes | gemv_outcome ×2 | S==1 | partial failure (first ok, second fail) recorded with `gpu_completed_rows` (E1_REASON_COMPLETION) |
| 5 | `q36_iq2_xxs_metal_multi_w_raw` :3303 | D3 multi | `coli_iq2_multi_outcome` (:3310) | `a->S∈[1,64]`, `count∈[1,512]`, expert-enabled, `gq_int_ok` | E1 v2 observe with `count*S*O` units and per-slice outputs |
| 6 | `q36_iq2_xxs_metal_multi_w` :3346 | D3 wrapper | via #5 | shape/enabled gates + E1 records + `FB_DISPATCH` | |
| 7 | `q36_iq2_xxs_metal_try2_batch` :3371 | gate+up pair | S==1 → #4 (fuse off) or #6 count=2 (fuse on); S>1 → batch required (`FB_BATCH_OFF` else), chunked ⌈S/64⌉ × #5 count=2 (:3407) | per chunk | |
| 8 | `moe_gq_decode` :7573 (expert gate/up) | decode expert path | fuse on → #6 `count=2n` (:7666); fuse off → #7 per expert (:7681) | `metal_gu` gate (:7650–7657: n>0, type IQ2×2, expert-enabled) | fallback recompute `gq_matmul2_act` (:7672/:7686) + `q36_e1_iq2_cpu_done`; discard via `q36_e1_v2_cpu_scratch_write` (:7669); consumption accepts at :7732–7733 (SwiGLU read) and :7822 |
| 9 | `moe_gq_run` S>1 expert loop :7867 (batched prefill/verify) | batched expert path | #7 per expert (:7915) with `act.S=n` rows | `gq_int_ok` + `gq_act_set` | serial expert loop on the calling thread; fallback recompute + `cpu_done` (:7920–7935 region); chunked consumption accepts at :7993–7994 |
| 10 | `moe_vk_gq_cpu` :7429/7440/7457 | Vulkan-tier CPU-miss rows | #2 per row gate/up/down | Vulkan path | **out of the supported CPU-only profile** (`use_gq` excludes `vkt_ready()`); documented exclusion, not observed |

### 1.5 Threading determination (single-producer invariant)

- `moe_gq_decode` runs on the engine thread: explicit source comment at
  qwen36.c:7606–7607 ("moe() runs on the engine's thread; the worker threads
  get these through the local pointers below"). The OMP regions inside it
  (:7632/:7635 int8 slot conversion, :7697 `XDEC_MOE_GU` CPU rows, :7749/:7790
  down CPU) are the **non-Metal** paths; the Metal branches (:7660–7730) are
  serial.
- `moe_gq_run` S>1: the expert loop (:7867) and its Metal branch (:7915) are
  serial on the calling thread; `q36_e1_v2_accept` chunk loop (:7990–7994)
  likewise.
- All consumption sites (§1.4 rows 1, 8, 9) are on the same serving thread.

**Determination:** in the supported single-slot profile every synchronous IQ2
Metal dispatch and every consumption/discard boundary executes on the
engine-serving thread. The recorder's single-producer invariant is preserved
without any new producer registration, per-worker staging or cross-thread
queue. (The async `moe_submit_impl` MoE path and the Vulkan/CUDA chains are
excluded — §1.6.)

### 1.6 Out-of-scope backend paths (excluded by design, not by omission)

- **Async MoE** (`moe_submit_impl`, backend_metal.mm:3050+): encode+commit
  without wait; integration plan §2.1 places asynchronous or
  different-thread paths out of this installation profile until a separately
  reviewed ownership/completion design exists. Excluded.
- **Vulkan/CUDA chains, qpack, `coli_metal_gemm` (fmt 1/2/4, colibri.c:1437),
  `coli_metal_attn_decode`, `coli_metal_layer_decode`, `coli_metal_rtop8`,
  affine/slot matmuls, elementwise ops, training kernels:** not IQ2_XXS
  synchronous GEMV/GEMM/multi paths; the assignment boundary and the accepted
  CPU profile's `EXCLUDE_ACCELERATED` semantics keep them out. The
  `moe_vk_gq_cpu` IQ2 call sites (§1.4 row 10) are on the Vulkan tier and
  excluded.
- **Lifetime-test hooks** (`COLI_METAL_LIFETIME_TEST`): fixture-only fault
  injection and terminal gating; never production.

### 1.7 Existing E1 outcome/accounting mechanisms (the consumption model to mirror)

- `ColiIq2Result` (c30e_e1_iq2_result.h): submission / observed+effective
  terminal / publication / refusal / injected — the backend's typed
  per-call facts. E1-accepted ABI; **byte-identical preservation required**.
- `e1_iq2_op_v2` (c30e_e1_iq2_accounting.h:167+): one logical operation per
  `q36_e1_v2_begin/begin_slices` (thread-local `g_q36_e1_v2_active`, opt-in
  `Q36_E1_ACCOUNTING`); `q36_e1_v2_observe` (qwen36.c:308) folds each
  `ColiIq2Result` into per-command observations and per-slice dispositions
  (`UNRESOLVED → CONSUMED` at `q36_e1_v2_accept` :388 on the actual output
  read, `→ DISCARDED` at CPU-scratch overwrite / abandoned-output reuse);
  `q36_e1_v2_finish` (:334) finalizes owner-serialized with preflighted
  totals and per-phase counters; incomplete evidence is retained, never
  zeroed.
- Legacy `e1_iq2_account` state machine + `q36_e1_iq2_record*` family;
  fallback counters `q36_iq2_fb` (:720) with reasons
  `CALLS/GPU/TYPE/UNREG/DISPATCH/DOWN/BATCH_OFF` (:701–703).
- Phase source `q36_e1_phase()` (:435).

This is the proven caller-side consumption model: **publication is
backend-observed; consumption/discard is caller-observed.** The camera design
(§2) mirrors it rather than inventing a new one.

### 1.8 Consumption-boundary classification (backend vs Qwen-side)

| Fact | Observed at | Why |
|---|---|---|
| Admission refusal (teardown/shutdown) | backend (`BackendCallGuard`) | registry state is backend-internal |
| Argument/resolve/resource/encode refusal | backend outcome function | refusal taxonomy lives there; maps 1:1 to `c30e_gpu_refusal` |
| Real device submission | backend (`[cb commit]` + SUBMITTED flag) | commit instant is backend-internal |
| Observed/effective terminal | backend (`waitUntilCompleted` + `cb.status`) | command-buffer status is backend-internal |
| Publication | backend (output copy + PUBLISHED flag) | copy completion is backend-internal |
| **Consumption** (output actually read as activation) | **Qwen-side** (`q36_e1_v2_accept` sites) | the backend cannot know later caller reads |
| **Discard** (CPU recompute overwrite, abandoned output reuse) | **Qwen-side** (`q36_e1_v2_cpu_scratch_write` / fallback recompute sites) | caller decision |
| CPU fallback/recompute as a logical operation | **Qwen-side** (fallback branch + `cpu_done`) | caller decision and recompute completion |
| Envelope parentage (which layer/MoE envelope a command belongs to) | **Qwen-side** (camera state) | only Qwen knows the camera envelopes; the backend is model-neutral |

---

## 2. Shared observation contract

### 2.1 Identity propagation across the C/Objective-C++ boundary

The proven pattern is the existing private result ABI: a plain-C struct in a
C header, filled by `extern "C"` backend code, read by the C caller on the
same thread, immediately per call (no thread-local "last status", no stored
pointers). The proposal extends that pattern without touching it:

- **New private header** `c/c30e_e1_iq2_gpu_trace.h` (plain C, `extern "C"`):
  a bounded `ColiIq2GpuTrace` struct carrying only typed facts —
  command kind (allowlist GEMV/GEMM/MULTI), submission, observed/effective
  terminal, publication, refusal (1:1 `c30e_gpu_refusal` values), injected
  flag, dispatch multiplicity, bounded grid/threadgroup geometry, covered
  work units, and host-monotonic `host_encode_ns` / `host_commit_ns` /
  `host_completed_ns` read with the backend's existing `mnow()` **only when
  the trace pointer is non-NULL**.
- **No raw identifiers cross the boundary.** No MTLBuffer pointers, GPU
  addresses, slab registrations, queue handles or model data enter the trace
  or the footage. All recorder-visible identities are adapter-assigned
  run-local integers (§2.3).
- **Existing ABI untouched.** `ColiIq2Result` stays byte-identical (E1
  acceptance preservation); public `backend_metal.h` boolean symbols keep
  their signatures. New traced variants (`coli_iq2_gemv_outcome_traced` and
  siblings, or an internal trace parameter with the existing symbols
  delegating with `trace=NULL`) are additive; with `trace==NULL` the backend
  executes exactly as today, including zero additional clock reads.

### 2.2 Smallest proposed adapter extension (separately reviewed; additive only)

> **Superseded in detail by §0.1–§0.3 (binding):** the implemented M0
> extension retains the actual ENCODE boundary as a distinct event
> (up to five events per admitted command: ENCODE?, COMMIT, COMPLETED|ERROR?,
> PUBLISHED?, CONSUMED|DISCARDED), represents GPU scope closure in bounded
> external metadata only (no closure records), requires explicit opt-in
> profile admission, validates every fact before emission, and separates
> admission closure from settlement closure. The two-constructor shape and
> the additive/no-CPU-impact constraints below remain binding.

The frozen adapter has no production GPU event constructor; the recorder
schema already carries `c30e_cctv_gpu_event` (c30e_cctv_observer.h:215–228)
with the full state enum (`C30E_GPU_ENCODE/COMMIT/SCHEDULED/COMPLETED/
PUBLISHED/CONSUMED/DISCARDED/ERROR/REFUSED`, :126–130) and refusal taxonomy
(:132–137). The smallest honest extension is **two typed constructors plus
bounded sub-scope metadata**, all under the same `C30E_CCTV_ENABLED` gate:

```c
/* Typed facts of one backend command, supplied by the caller from the
 * private trace at the actual backend boundary. Allowlisted kinds only;
 * no raw payload, address, label or model data. */
typedef struct {
    uint8_t  kind;              /* C30E_GPU_CMD_GEMV | _GEMM | _MULTI */
    uint8_t  submission;        /* NOT_SUBMITTED | SUBMITTED */
    uint8_t  observed_terminal, effective_terminal;
    uint8_t  publication;       /* UNKNOWN | PUBLISHED | NOT_PUBLISHED */
    uint8_t  refusal;           /* c30e_gpu_refusal value */
    uint8_t  injected;          /* fixture-only effective-error-after-completed */
    uint32_t layer;             /* bound computational layer, 0..39 */
    uint32_t dispatch_count;    /* 1 (GEMV/GEMM) | count (MULTI) */
    uint32_t grid_x, grid_y, threads_per_tg;  /* bounded geometry */
    uint64_t covered_units;     /* output dot products, E1 unit semantics */
    uint64_t host_encode_ns, host_commit_ns, host_completed_ns;
} c30e_cctv_gpu_command_facts;

/* Emits the backend-observed chain for one command under `parent` (the
 * innermost open computational envelope) with an adapter-assigned run-local
 * command token; returns the token for the later disposition. Refuses
 * (explicit status) outside an admitted window, over the declared cap, or
 * when the context is not active. */
c30e_cctv_capture_status c30e_cctv_capture_gpu_command_result(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    const c30e_cctv_gpu_command_facts *facts, uint64_t *out_token);

/* Emits the caller-observed terminal fact at the actual consumption
 * boundary. Refuses stale/closed tokens (backstop for LIFO violations). */
c30e_cctv_capture_status c30e_cctv_capture_gpu_command_disposition(
    c30e_cctv_capture *ctx, uint64_t token, uint8_t consumed_or_discarded);
```

Event chains emitted per command (each event carries adapter-stamped or
trace-supplied host timestamps; `gpu_time_valid=0` always; `gpu_start_ns` /
`gpu_end_ns` remain zero and are never asserted in the validator timing map):

- **Refused** (submission==NOT_SUBMITTED): 1 `REFUSED` event with
  `refusal_reason`; `covered_units=0`.
- **Submitted, terminal ERROR/OTHER**: `COMMIT` (host_commit_ns) → `ERROR`
  (host_completed_ns). 2 events.
- **Submitted, COMPLETED**: `COMMIT` → `COMPLETED` (host_completed_ns) →
  `PUBLISHED` (stamped at the caller-side constructor instant, grading the
  publication fact as DIRECT-witnessed at the return boundary) →
  `CONSUMED` or `DISCARDED` (disposition constructor, stamped at the actual
  caller boundary). 4 events.
- **Sub-scope terminal**: one explicit GPU sub-scope closure record per
  admitted forward (disposition: COMPLETE_FOR_CAP / PROFILE_LIMIT /
  OBSERVATION_FAILURE / WINDOW_CLOSED), 2 per request at the two-forward
  limit.

Invariant: no GPU constructor is a lifecycle record; the GPU sub-scope
accounting is separate from the R3-F01 lifecycle terminal reservation, which
is untouched. The accepted CPU constructor set, scope metadata semantics and
all existing statuses/behaviors are unchanged (additive extension).

### 2.3 Identity assignment (privacy-safe, validator-compatible)

The validator requires command-scoped GPU aggregation: `device_id` and
`command_id` nonzero; queue/encoder/dispatch plus task/context identity
consistent across the command (c30e_cctv_validator.h:181–191).

- `device_id`, `queue_id`: engine-level run-local logical constants bound by
  the installation profile (the backend has exactly one `g_dev`/`g_queue`);
  nonzero; never hardware UUIDs or addresses.
- `command_id`: adapter-assigned run-local monotonic (checked overflow), one
  per `gpu_command_result`; constant across the command's chain events.
- `encoder_id`: one per command buffer (adapter run-local); `dispatch_id`:
  constant logical identity per command at the declared command-level chain
  granularity; `dispatch_count` is carried in sub-scope metadata. Per-dispatch
  events are rejected on capacity grounds (§3.3) and declared unavailable.
- `layer`, `phase`, `forward_id`, `task_id`, `parent_task_id`: inherited from
  the adapter's existing request/forward/layer identity machinery and the
  parent envelope handle.
- `pipeline_label`: compile-time allowlisted strings
  (`iq2_xxs_gemv` / `iq2_xxs_gemm` / `iq2_xxs_multi`); no model names,
  pointers or payload.

### 2.4 Where observation happens (backend markers + caller folding)

Following integration-plan §4 ("backend source markers + E1 outcome → one
recorder producer ring"): the backend fills the optional trace at its actual
boundaries; **Qwen camera code** (which already owns the adapter context and
runs on the serving thread) folds trace facts into the adapter constructors
at the call-return boundary, and emits dispositions at the consumption/
discard boundaries (§1.8). The backend never touches the adapter, never
holds an adapter context, and gains no knowledge of capture state beyond the
non-NULL trace pointer. This preserves adapter ownership, keeps the backend
model-neutral, and requires no new synchronization.

### 2.5 Validator compatibility (no validator change)

The camera emits only host-stage timing facts. Under
`C30E_V_GPU_TIMING_OPTIONAL` the absent GPU device interval does not
unqualify CLOCK; the per-record timing map asserts only
`C30E_V_TIME_GPU_HOST_COMMIT/COMPLETED/CONSUMED` bits actually populated;
`gpu_time_valid=0`; `C30E_V_TIME_GPU_START/END` are never asserted. The
existing GPU rules (HOST_STAGE_ORDER, COMPLETED_PUBLISHED,
PUBLISHED_CONSUMED, TERMINAL_EXCL, command-scoped aggregation) are satisfied
by the chain semantics of §2.2. `C30E_V_CROSS_SCOPE_PERMITTED` semantics are
unchanged. No schema or validator modification is required or proposed.

### 2.6 Requirements that the frozen schema/validator/adapter cannot satisfy

Explicit, honest limitations (no field overloading, no conversion smuggling):

1. **GPU device interval and clock error**: schema-v1 has no Mach-relative→
   host clock domain; `gpu_start_ns`/`gpu_end_ns`/`clock_error_ns` remain
   UNAVAILABLE (surveillance §3 tier table; contract §4; integration plan §7
   decision 4). A reviewed clock-representation qualification is a separate
   future decision.
2. **SCHEDULED state**: no host-witnessable boundary exists without a
   completion handler or callback (prohibited for this profile); declared
   unobserved, never fabricated.
3. **Per-dispatch chains inside MULTI**: capacity-rejected (§3.3); command-
   level chain plus declared `dispatch_count` only.
4. **Parented per-command CPU-fallback TASK records**: the frozen constructor
   set has no parented TASK constructor (`emit_task_state` is the lifecycle
   constructor; adding parented TASK records mid-request would collide with
   the accepted lifecycle terminal reservation semantics). Fallback facts are
   carried by `REFUSED`/`ERROR` refusal reasons plus bounded sub-scope
   counters; the existing E1 ledger remains the authoritative unit accounting.
   A parented-TASK constructor is a larger amendment and is deferred.
5. **Full-coverage per-command footage**: impossible within the 218 unallocated
   slots at source-backed multiplicity (§3.3); the bounded-cap profile (§3.4)
   is the smallest honest option that preserves every accepted invariant.
6. **Caller-provenance authentication**: unchanged validator limitation.
7. **Async MoE path**: out of profile (§1.6); requires a reviewed ownership/
   completion architecture before any observation.

---

## 3. Capacity and resource qualification design

### 3.1 Source-backed command multiplicity (supported Qwen3.6-35B-A3B profile)

Topology binding (accepted, Q-R2): 40 layers, interleaved attention
`is_attn[i]=(i%4==3)`, 256 experts, top-8 routing, no dense layer, IQ2_XXS
gate/up only; **down structurally ineligible** (qwen36.c:7762–7764,
`FB_DOWN` recorded). Single-slot ordinary serving; the detailed window is the
accepted two forwards (one batched prefill with actual rows P, one ordinary
single-row decode).

Let `K=8` (topk), `L=40` (layers), `P` = actual prefill rows (≤64 under the
CPU profile's admission), `n_e` = rows routed to expert e (Σn_e = K·P for
prefill; n_e=1 per routed expert for decode), `T` = trunk IQ2 projections per
layer via `matmul_d` (**checkpoint-format fact; 0 ≤ T ≤ 7**; q/k/v/o = 4 and
shared-expert g/u/d = 3, all requiring S==1 and IQ2 trunk weights — the
installation must bind T from source-verified format facts or declare T=0
with explicit refusal, exactly as Q-R2 bound the topology; this investigation
does not establish the trunk format).

Backend commands per forward (env-variant dependent; the camera declares the
engaged variant from source-verified env facts at installation and never
changes configuration to force eligibility):

| Variant | Decode forward (S=1) | Prefill forward (S=P) |
|---|---|---|
| Default (fuse off, batch off) | expert: L·K·2 = **640 GEMV** (try2_act per expert, :7681→:3244); trunk: L·T GEMV (S==1); down: 0 | expert: **0** (`FB_BATCH_OFF` caller-side gate, no backend call); trunk: **0** (S>1 shape gate at :3178, no backend call) |
| Fuse on (`COLI_METAL_IQ2_FUSE_GU=1`) | expert: L·1 = **40 MULTI** (count=2K=16 dispatches, :7666); trunk: L·T GEMV | expert: 0; trunk: 0 |
| Batch on (`COLI_METAL_IQ2_XXS_BATCH=1`), fuse off | as default | expert: **Σ_e ⌈n_e/64⌉ MULTI** (count=2, :3407 via :7915); worst case min(256, K·P) commands for P≤64 (≤ **256 MULTI**); trunk: 0 |
| Both on | expert: 40 MULTI | expert: Σ⌈n_e/64⌉ MULTI (same bound) |

GEMM (D2): **0 commands** in every Qwen variant at this revision (§1.1 — no
production caller); the kind remains in the ABI for completeness and is
declared unreachable in the supported profile.

Caller-side logical refusals that never reach the backend (shape/disabled/
batch-off gates) are accounted by the existing E1/fallback counters and are
declared intentional exclusions of GPU footage — they are not device attempts
and must not be fabricated as `REFUSED` GPU events.

### 3.2 Event multiplicity per command variant

| Variant | GPU events | Sub-scope counters |
|---|---|---|
| Refused (admission/argument/resolve/resource/encode) | 1 (`REFUSED`) | fallback_refused +1 |
| Submitted, error/other terminal | 2 (`COMMIT`,`ERROR`) | fallback_error +1 (recompute follows) |
| Completed, consumed | 4 (`COMMIT`,`COMPLETED`,`PUBLISHED`,`CONSUMED`) | — |
| Completed, discarded (published then overwritten by fallback recompute / abandoned reuse) | 4 (`COMMIT`,`COMPLETED`,`PUBLISHED`,`DISCARDED`) | fallback_recomputed +1 |

Worst case per command: **4 events**. (Per-command parented CPU TASK records
are deferred, §2.6 item 4; fallback facts otherwise live in bounded
sub-scope counters, outside the recorder schema, following the A-amendment
pattern.)

### 3.3 Sufficiency proof: the 218 unallocated slots are NOT sufficient for full coverage

> **Corrected by §0.1 (binding):** the earlier claim that "a separately
> reviewed ring amendment (1,024→2,048) is the only path to full coverage"
> is withdrawn — 2,048 ring slots cannot accommodate this section's own
> estimated GPU-only demand of ~4,704 events. Full coverage remains out of
> scope; the insufficiency conclusion below stands and is strengthened.

Worst-case full-coverage GPU event demand per request (two forwards):

- Default decode (no trunk IQ2): 640 commands × 4 = **2,560** events.
- Default decode + trunk (T=7): +280 commands × 4 = +1,120 → **3,680**.
- Prefill batch-on (P=64): ≤256 MULTI × 4 ≤ **1,024**.
- Combined worst ≈ **4,704 GPU events** + sub-scope terminals.

Even the smallest supported expert variant alone (fuse-on decode: 40 × 4 =
160 events) plus sub-scope terminals (2) consumes 162 of 218 slots, leaving
no room for any prefill, trunk or margin events — and the camera must observe
the actual engaged configuration, not a forced one. **Conclusion:** full
per-command coverage cannot fit the 218 unallocated slots; assuming their
availability would violate the accepted allocation plan. A separately reviewed
ring amendment (1,024→2,048) is the only path to full coverage and is
**not** proposed as the default (it changes an accepted architectural bound).

### 3.4 Proposed bounded Metal observation profile (smallest sufficient)

> **Superseded by §0.1 (binding):** the authorized profile reserves a
> maximum of FIVE events per admitted command (ENCODE?, COMMIT,
> COMPLETED|ERROR?, PUBLISHED?, CONSUMED|DISCARDED) — 2 × 16 × 5 = 160 GPU
> events; with the preserved 805-event CPU plan the total is 965 of 1,023
> usable slots, leaving 58 unallocated (not the 130/88 figures below).
> GPU scope closure is bounded external metadata only — there are no GPU
> closure events. The cap is a mathematical admission bound independent of
> workload multiplicity; actual workload multiplicity is bound at M2 caller
> installation.

**Admission.** GPU sub-scope opens only inside the accepted detailed window:
context active, request selected+admitted, within the two admitted forwards,
supported topology binding intact, serving-thread producer, single-slot
execution. The engaged env variant (fuse/batch/zc) is declared from
source-verified facts at installation. Metal not engaged → the sub-scope
records the intentional exclusion `metal_not_engaged` and emits zero GPU
events (no fabrication).

**Declared per-forward command cap `C_gpu = 16`** (a candidate for the
reviewer; the mechanism, not the number, is the deliverable). Commands are
admitted in issue order; at the cap the forward's GPU sub-scope closes with
disposition `PROFILE_LIMIT` and further commands in that forward are not
observed (explicit scope fact, never silent truncation, never recorder loss).
The next admitted forward opens its own sub-scope with its own counter.

**Reserved terminal capacity.** Within the request budget: 2 GPU sub-scope
closure records (one per admitted forward) are explicitly reserved; the
request lifecycle terminal remains inside the accepted 805-event plan; the 76
reserved C30d slots are untouched; the R3-F01 lifecycle terminal reservation
invariant is untouched (GPU constructors are not lifecycle records).

**Worst-case event bound.** 2 forwards × C_gpu × 4 + 2 = **130 events** for
the GPU sub-scope (C_gpu=16). Proposed consumption: 130 of the 218 unallocated
slots; **88 slots remain unallocated and are not authorized** beyond this
declared plan. This consumption is proposed by this contract and requires the
independent review's authorization — it is not assumed.

**Loss accounting.** The adapter's existing overflow/loss counters
(`emission_loss`, `sink_overflow`, `discarded_events`, `final_stats.lost`,
`drop_epoch`) remain authoritative for recorder loss. GPU scope-closure facts
(cap, per-forward observed count, closure disposition, fallback counters) live
in bounded sub-scope metadata **outside the recorder schema**, mirroring the
accepted scope-metadata pattern. An observation failure inside a GPU
constructor sets the existing `observation_failure` scope fact and stops
further GPU observation for the window; inference is unaffected.

**Scope closure.** GPU sub-scope closes at: forward end (normal), cap
PROFILE_LIMIT, observation failure, request terminal (close/cancel before the
lifecycle terminal, exactly as the typed CPU envelopes do in
`q36_cctv_finish_selected`, qwen36.c:11888+), or window closure by an
unsupported invocation (the existing closure dispositions). Disposition
records are emitted once, exactly per forward.

**Coverage honesty.** At C_gpu=16 the default decode variant (640 commands)
yields footage of the first 16 commands (~1 layer of 40); the fuse-on variant
(40 commands) yields 16 of 40. The footage is explicitly partial with a
declared cap; `COMPLETE_FOR_PROFILE` remains conditional on independently
expected values that include the declared cap and closure dispositions. No
whole-request completeness claim is made (unchanged validator limitation,
R1 §5.2).

### 3.5 Preserved invariants

- CPU 805-event allocation plan: **unchanged** (726 + 3 + 76).
- Ring: 1,024 physical / 1,023 usable: **unchanged**.
- Single producer (serving thread), single collector, single terminal drain:
  **unchanged** (§1.5 determination).
- 64 MiB aggregate ceiling: **unchanged** (GPU sub-scope adds fixed-size
  adapter staging and ≤130 ring-slot consumption; no per-event allocation;
  the aggregate remains far below the ceiling).
- Frozen E1 computational behaviour: **unchanged** (ColiIq2Result ABI
  byte-identical; E1 opt-in accounting untouched; camera trace is additive
  and NULL by default).
- No new synchronization, no completion callbacks, no per-event allocation,
  no new drains, no schema feature.

---

## 4. Timing and noninterference

### 4.1 Existing host observation boundaries only

The camera stamps at boundaries that already exist in source: the backend
outcome-function boundaries (§1.2 steps 8–12: encode end, commit, post-wait
status, output copy) and the caller consumption/discard boundaries (§1.8:
accept sites, CPU-scratch overwrite, fallback recompute). Host timestamps
come from the backend's existing `mnow()` clock (mach timebase, already used
by the profiling-timing path) read **only when the trace pointer is
non-NULL**, and from the adapter's existing host-monotonic observation clock
at constructor instants. No new clock authority is introduced.

### 4.2 GPU elapsed time remains UNAVAILABLE

- No additional GPU waits: the existing `[cb waitUntilCompleted]` stays; no
  `waitUntilCompleted` is added for observation (surveillance §3 tier table).
- No completion callbacks: the existing lease `addCompletedHandler` is
  untouched; no handler is added for tracing.
- `gpu_execution_ns` (GPUStartTime..GPUEndTime) is **not consumed** by the
  camera: it is Mach-relative host time requiring an unqualified origin
  conversion; `gpu_start_ns`/`gpu_end_ns` remain zero; `gpu_time_valid=0`;
  the validator timing map never asserts START/END bits.
- GPU execution duration is **never inferred** from host
  submission-to-completion duration: `host_completed_ns − host_commit_ns`
  conflates queueing, execution and host wakeup and is recorded only as the
  host-stage facts they are (separate ranges per surveillance §4; the union
  is never called "kernel time").
- No allocations, locks or file writes are added for observation: the trace
  struct is caller-stack fixed-size; the adapter's fixed staging is
  unchanged; the sink/drain path is unchanged.

### 4.3 Preserved backend semantics

Metal lease ownership (SlabLeaseScope/lease_bag_submit/owner-hold), command
completion (waitUntilCompleted + status), publication (output copy + flag),
numerical behaviour (no kernel, arithmetic, ordering or fallback-decision
change) and CPU fallback semantics (every fallback branch executes exactly as
today; the camera observes it, never causes or alters it). Capture failures
change only observation status; inference continues under existing behavior;
refusals are explicit statuses, never silent.

### 4.4 Observer failure policy

Mirrors the accepted CPU camera: an adapter refusal/failure inside a GPU
constructor sets the existing observation-failure scope fact, stops further
GPU observation for the window (honest permanent exclusion for the sub-scope),
is counted, and never alters inference or fabricates GPU facts. A genuine
observation limitation is preserved as honest incomplete classification.

---

## 5. Implementation decomposition (minimal ordered plan)

No stage below is authorized by this document. Each requires the independent
architecture review's decision and, where marked, separate authorization for
protected files. Sequential order is required (no parallel source change).

### M0 — Adapter contract amendment (GPU sub-scope)

- **Files:** `c/c30e_cctv_capture.h`, `c/c30e_cctv_capture.c` (adapter-owned;
  frozen API — additive only).
- **Dependency:** independent review of this contract.
- **Rationale:** §2.2 — the only missing constructor family for honest GPU
  lifecycle footage.
- **Changes:** two GPU constructors (§2.2), bounded GPU sub-scope metadata
  (cap, per-forward observed count, closure disposition, fallback counters)
  outside the recorder schema, cap/window/LIFO admission, run-local command
  identity (§2.3). Existing constructors, statuses, scope semantics and the
  R3-F01 terminal reservation untouched.
- **Verification obligation:** standalone adapter fixtures — positive chains
  per kind/variant; refusal and error chains; cap admission and PROFILE_LIMIT
  closure; stale-token disposition refusal; LIFO nesting under MoE/layer
  envelopes; reserved-terminal preservation; loss accounting; privacy (no
  pointers/addresses in footage); OFF noninterference; all 34 accepted groups
  unchanged.
- **Acceptance gate:** independent review; no validator/recorder change
  required (§2.5).

### M1 — Backend observation ABI (trace fill at actual boundaries)

- **Files:** `c/backend_metal.h`, `c/backend_metal.mm`, new private
  `c/c30e_e1_iq2_gpu_trace.h`.
- **Dependency:** none structurally; sequenced after M0 review to preserve
  sequential-source discipline.
- **Rationale:** §2.1 — bounded typed facts at the real boundaries without
  touching the E1-accepted ABI.
- **Changes:** `ColiIq2GpuTrace` struct; optional trace parameter through the
  three internal outcome functions (fill at encode/commit/completed/publication
  boundaries; `mnow()` only when trace≠NULL); new traced public variants;
  existing symbols delegate with trace=NULL. `ColiIq2Result` byte-identical.
- **Verification obligation:** compile-only qualification at this stage (no
  Metal execution authorized); E1 ABI byte-compatibility proof; trace-fill
  boundary review against §1.2; existing lifetime-test harness hooks reused
  for later fixture stages.
- **Acceptance gate:** review; protected-path verification (backend is
  protected outside this stage's authorization).

### M2 — Qwen caller installation (folding, consumption, cap, eligibility)

- **Files:** `c/qwen36.c`, new `c/tests/test_qwen36_cctv_metal.c`,
  `c/tests/run_qwen36_cctv_q.sh` (extension), call-site verifier extension.
- **Dependency:** M0 + M1 accepted.
- **Rationale:** §2.4 — only Qwen owns the adapter context, the envelopes and
  the consumption boundaries.
- **Changes:** at each IQ2 call site (§1.4 rows 1–9): when the typed camera is
  active, the GPU sub-scope is open and the cap is not reached, fold the trace
  into `gpu_command_result` under the innermost open envelope (MoE envelope
  inside `moe()`/`moe_gq_*`, operation envelope inside `attention()`/
  `deltanet()`, else layer); bounded fixed-size pending-command staging (≤C_gpu
  entries × {token, output base, units}) mirroring the proven E1 v2 slice-
  interval matching; `gpu_command_disposition` at accept/discard sites;
  per-forward cap counter and sub-scope closure; eligibility = the accepted
  CPU gates (selected+admitted+context, single-slot, serving thread,
  two-forward window, supported topology) plus Metal-engaged facts; env
  variant declaration. No inference behavior change; capture failure never
  alters inference.
- **Verification obligation:** model-free helper-level fixtures (synthetic
  traces driving the exact `q36_iq2_*` wrappers — honestly classified as
  helper-level integration, synthetic operations, NOT actual inference);
  call-site placement verifier extension + negative mutation controls
  (Q-R2 pattern); cap-exceeded, refusal/error variant, stale-token,
  consumption-after-close, OFF noninterference, privacy and cleanup
  controls; all 34 adapter groups + lifecycle regressions + 19 typed CPU
  scenarios preserved.
- **Acceptance gate:** review; bounded campaign; honest evidence
  classification.

### M3 — Build-gate amendment (protected file; separate authorization required)

*Implemented as E2.3c1-M3 under the separate authorization recorded in §0M3
(the binding record; this section remains the original proposal).*

- **Files:** `c/Makefile` (PROTECTED — proposal only in this assignment).
- **Dependency:** M0–M2 design accepted.
- **Rationale:** the accepted gate hard-errors `C30E_CCTV_ENABLED=1` with
  `METAL=1`/`-DCOLI_METAL` (c/Makefile:52–58); a qualified Metal camera
  combination does not exist today.
- **Changes (proposed):** a new qualified gate variable (e.g.
  `C30E_CCTV_METAL_ENABLED=1` implying `METAL=1` + CCTV objects + trace ABI +
  the declared Metal profile), preserving: compile-OFF default with zero
  `c30e_cctv_` symbols; no test-hook definitions in production; link/symbol
  controls in both directions; the existing CPU-only gate unchanged.
- **Verification obligation:** gate-ON/gate-OFF build + symbol controls
  (compiled, never launched); no execution.
- **Acceptance gate:** review + explicit separate authorization for the
  protected file.

### M4 — Model-free qualification fixtures and negative controls

- **Files:** `c/tests/test_qwen36_cctv_metal.c` (extension), runner,
  verifier, scoped evidence directory.
- **Dependency:** M2.
- **Rationale:** bounded offline proof before any live Metal step.
- **Coverage:** per-kind chains; refusal taxonomy (all six codes); error
  terminal; cap admission/closure; consumption/discard boundaries; LIFO and
  stale-token refusal; privacy (no pointers/addresses/labels beyond
  allowlist); ownership/cleanup/subsequent-request noninterference;
  compile-OFF/runtime-OFF noninterference; placement verifier + mutation
  controls; evidence manifest with source/executable bindings.
- **Acceptance gate:** review; fail-closed on any fabrication.

### M5 — Live Metal qualification (separately authorized; NOT this assignment)

- Real device dispatch/completion proof (positive GPU submission witnessed,
  per surveillance work-package item 4), observer on/off overhead bounds,
  bounded run with the declared cap, protected-path and budget re-verification.
- Requires its own assignment, authorization and evidence plan. No model
  launch, service execution or performance claim is authorized here.

### Requirements not satisfiable within the frozen schema/validator/adapter

Restated for the reviewer (§2.6): GPU device interval/clock error; SCHEDULED
state; per-dispatch MULTI chains; parented per-command CPU-fallback TASK
records; full-coverage footage within 218 slots; provenance authentication;
async MoE observation. Each is declared UNAVAILABLE/excluded with reason —
none is worked around, overloaded or fabricated.

---

## 6. Stop conditions

Stop and return for review if: the reviewer requires full-coverage footage
(ring amendment — separate architectural decision); GPU device intervals
become required (clock-domain qualification — separate decision); per-command
parented CPU TASK records become required (larger adapter amendment); the
async MoE path becomes in-scope (new ownership architecture); the trunk
format binding (T) cannot be source-verified at installation (declare T=0
with explicit refusal rather than assume); the cap mechanism cannot preserve
the reserved terminal capacity under a proposed C_gpu (recompute the bound;
do not consume margin slots silently); or any qualification step would require
a model launch, service execution or Metal execution without separate
authorization.

Critical-path and recoverable-time eligibility remain UNKNOWN.

## 7. Authorization boundary

This document authorizes documentation only: the contract itself and the
handover record. It authorizes no production source modification, no
adapter/recorder/validator modification, no Makefile change, no compilation,
no model launch, no Metal execution, no service operation and no
optimization. Implementation begins only after independent architecture
review, in the staged order M0→M5, with each protected-file stage separately
authorized.