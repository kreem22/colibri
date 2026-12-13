# C30e E2.3a — Production Camera Placement and Integration Architecture

**Disposition:** architecture proposal for independent review. This is not an
implementation authorization, production qualification, target-execution
authorization, or live-observation result.

**Inspected source baseline:** `0d50f607ef047ab61e50e75e6a685e6a896a2c7d`
(`feature-C30E-CCTV`, remote `fork`). The checked `c/qwen36.c` and
`c/backend_metal.mm` match their frozen E1 source identities. The accepted
recorder source and header match `e817e3c5fde0283fa7d975d6894486ae51fe31cd`;
the accepted validator source and header match
`b9a2d250a3f3afe553c8234be23ed2fa6191007a`. No model, binary, service, test,
or runtime was launched for this audit.

## 1. Authority and reconciled status

This plan refines, but does not replace, the authoritative contracts:

- [C30e CPU + Metal execution surveillance](C30E_CPU_METAL_EXECUTION_SURVEILLANCE.md),
  especially §§2–5, 7 and 11.
- [Preinstallation observer contract](C30E_PREINSTALLATION_OBSERVER_CONTRACT.md),
  especially §§1–4 and 6–7. Its historical line numbers and proposal-time
  status are not current source locations or current acceptance status.
- [C30d baseline and qualification](C30D_BASELINE_AND_QUALIFICATION.md) and
  its [70-entry task catalogue](C30D_INDEPENDENT_TASK_CATALOGUE.md) /
  [summary](C30D_TASK_CATALOGUE_SUMMARY.md).
- [E1 final acceptance ledger](C30E_E1_FINAL_ACCEPTANCE_PROPOSAL.md) and
  [decision package](C30E_E1_FINAL_DECISION_PACKAGE.md).
- [E2.2f evidence package](evidence/C30E_E2_2F/qualification-results.md)
  and its verified `SHA256SUMS`.

E2.2f is independently accepted within its bounded standalone scope. Its 235
independent checks passed in each normal and fail-fast ASan+UBSan campaign;
real nonempty recorder-to-validator integration and the removed-evidence
counterexample passed; all 18 allocation failure sites failed closed in both
campaigns; scratch remains 62,980,096 bytes against the 64 MiB ceiling.
Supplemental header binding and a fresh accepted-recorder compatibility run
addressed the M4 evidence-binding observations. No substantive validator defect
was reproduced in that matrix. Leak detection is not qualified. The accepted
recorder and validator remain unchanged. Production observation is still
unqualified; `analysis_eligibility`, critical-path eligibility, and
recoverable-time eligibility remain UNKNOWN.

E1 is accepted only within its approved ordinary pinned CPU/Metal observation
profile. D1–D4, gathered D3, current numerical/reference limits, normal
speculation safety gates, and all E1 exclusions remain binding. In particular,
real Metal driver `Error`, GPU down/KV, qpack/alternate families, layer-wide
fusion, dynamic backend alternation, physical core residency, and broader
model equivalence are not qualified by this design.

The checked current source contains the 19-region C30d accounting and exact
prefill signal. `C30E_CCTV_ENABLED` currently gates the recorder emission
macro only; `c/Makefile` has no production observer integration, and its
Metal build switch is not an observer gate. The accepted recorder remains a
standalone component. Current source facts below supersede historical line
numbers in the preinstallation proposal.

## 2. Recommended architecture and invariants

### 2.1 Minimal first installation

Use the accepted recorder and validator unchanged. Add one small, model-neutral
capture adapter between Qwen's source adapter and the existing recorder API.
The adapter owns only fixed run/request/forward context and translates
allowlisted events into schema-v1 records. It must not validate evidence while
inference is running: copy/collect, retire, and shut down the recorder, then
pass caller-owned immutable evidence to the standalone validator.

For the first supported profile, keep the recorder's **single producer on the
existing engine-serving thread** and bind that same thread as the collector.
Capture the first engine-served request attempt per recorder run; assign its
request ID at `q36_serve_start()` entry and finalize at that attempt's terminal.
Leave the recorder OFF for later requests while the engine itself continues
normally. Do not reinitialize the recorder in-process without separate
lifecycle qualification. Collect once after the request attempt's terminal,
outside measured C30d regions; the fixed ring must hold the pre-registered
event cap or account the overflow as loss.
Do not add a collector thread, OMP producer registrations, callback producer,
barrier, GPU wait, queue, scheduler, or per-event allocation. The C30d worker
ledger already owns per-worker elapsed-body summaries; emit those summaries
from the existing serial owner after the region completes. This preserves
recorder owner/retirement rules without changing worker execution. It does not
create direct OS scheduled-time, physical-core, or barrier-wait evidence.

The current accepted Metal IQ2 calls are synchronous at the Qwen call sites.
Record actual submission, observed/effective terminal, publication, fallback,
and later consumption/discard at their source boundaries. Do not create an
asynchronous completion queue or add a Metal callback for this profile.
If a future path is asynchronous or invoked on a different producer thread,
it is out of this installation profile until a separately reviewed ownership
and bounded-completion design exists.

### 2.2 Gates, ownership and failure policy

- **Disabled by default:** production build excludes observer integration unless
  the existing `C30E_CCTV_ENABLED` compile-time option enables it; runtime
  capture is separately opted in at engine initialization. The current macro
  does not link the recorder into the production target. With either gate off,
  do not initialize the recorder, generate identifiers, read clocks, allocate
  buffers, open files/sockets, register producers, or start threads. Keep one
  outer per-engine/per-request branch rather than an `active()` probe at every
  arithmetic call.
- **Explicit configuration:** pass a fully populated recorder config. Do not
  call `c30e_cctv_init(NULL)`: its current API default is detailed tracing, not
  OFF. Check the return code. Recorder init/registration/collector/sink failure
  changes only observation status; inference continues under its existing
  behavior.
- **One owner and one capture window:** initialize before the selected request
  attempt and register/bind on the engine-serving thread. At its normal,
  refused, cancelled or failed terminal, collect once, retire on that same
  owner, unbind, and shut down; then retain final stats. Later engine requests
  run with capture OFF. Never treat a refused or incomplete shutdown as a
  successful snapshot.
- **Visible loss:** preserve recorder stats and final counters. If the sink is
  full, do not claim a complete trace; retire and explicitly discard only
  pending records when necessary to let shutdown finish, retaining the
  resulting `lost` and epoch values. Capacity/retired/shutdown drops, event
  loss, unsupported profile, and init failure remain explicit non-success
  capture states. None stops inference or becomes a zero-work observation.
  Keep an allowlisted wrapper-level capture status separate from recorder
  events, so init/registration failure (when no event can be emitted) and
  finalization failure remain visible without corrupting the inference output
  protocol. Bind successful status to the recorder run ID; bind failures
  without a run ID to the invocation's local evidence record. Do not include
  request payload or environment values.
- **Bounded memory and volume:** one ring, one caller-owned sink, fixed context,
  and no data-dependent index. Preflight the sum of recorder ring payload,
  ring metadata, sink payload, context, and serialization staging against one
  proposed **64 MiB aggregate capture-memory ceiling**. Derive event capacities
  using the 512-byte maximum event size and checked arithmetic; never resize
  during a run. The split between ring and sink and the event cap must be
  pre-registered from the source-bound camera budget and approved before
  implementation. A cap hit is explicit loss/incomplete evidence, not an
  adaptive resize or an execution-policy change. The existing
  `c30e_cctv_sink_offer()` (`c/c30e_cctv_observer.c:824`) linearly scans
  retained events for duplicates; collecting N events therefore has
  O(N²)-class comparison work. The 64 MiB ceiling is a hard upper bound, not a
  recommended fill target. Set and test a substantially bounded event cap
  before implementation; if its collection cost cannot meet the separately
  approved overhead budget, stop and request a separately authorized recorder
  improvement rather than adding an index or changing the accepted API here.

### 2.3 Identity, authority and privacy

Generate a random recorder request ID at the selected engine request-attempt
entry; never copy the wire/request ID, prompt, completion, token IDs, payload,
environment, model path/name, credentials, or raw state. Use monotonically
checked run-local forward IDs. Build task IDs from a fixed namespace plus
request/forward/layer and an allowlisted operation code; parent IDs link task
envelopes without claiming static dependencies as observations. Producer IDs
and sequence are recorder-owned. Use `source_symbol` and pipeline labels only
from a compile-time allowlist.

Map actual state transitions to DIRECT; a catalogue edge or earliest-possible
readiness derived from source is INFERRED with a named rule; unsupported or
missing data is UNAVAILABLE with a reason. Do not serialize a default zero as
an observed count. Distinguish logical task, CPU body, Metal command, dispatch,
publication, first consumption, cancellation and discarded work. The accepted
E2.2f validator is not an authenticator: caller provenance remains caller
assertion and must be bound to the exact run/source in the evidence package.

The one-request header cannot honestly describe an aggregate `q36_step_rows`
forward containing multiple conversations unless each row/task is emitted
with its own request mapping. The first accepted installation profile should
therefore be one selected request and single-slot. If existing
multi-slot/multiplexed execution is selected, leave inference unchanged but
mark observation unsupported or unqualified; never mix request identities or
imply complete coverage. A subsequent sequential request is not silently
captured after the one-run recorder has shut down.

### 2.4 Clock and execution semantics

Recorder timestamps use host `CLOCK_MONOTONIC`
(`c/c30e_cctv_observer.c:117`); `qwen36.c:2243` uses the same named host
clock for C30d timing. Keep
C30d's double-millisecond timers and all 19 region names/ownership/envelope
rules intact. Worker `body` is elapsed time, not scheduled CPU time; configured
workers, actual team participants and physical core residency remain separate.
No `capacity - body` inference.

The schema-v1 event header has host-monotonic and unavailable clock domains;
it has no distinct Mach-relative host-time or raw-GPU-counter domain. The
backend reads `GPUStartTime`/`GPUEndTime` after waits in existing diagnostic
paths and GEMV profiling; these are Mach-relative host-time seconds, and the
accepted E1 outcome does not expose a consistently qualified interval for
each IQ2 command. Do not put an unconverted value in a host-monotonic field.
First installation may record host encode, commit, return/completion-observed,
publication and consumption boundaries; GPU interval is unavailable unless a
bounded paired-origin conversion,
precision/error record, and validator-compatible provenance representation
are reviewed and qualified. Raw GPU-counter samples are not part of this
profile. No extra wait or clock calibration is added just to improve a trace.

### 2.5 Model-independent boundary

Reusable generic concepts are recorder lifecycle/ownership, run/request/task
identity, producer sequence, event loss, direct/inferred/unavailable authority,
host clock provenance, bounded resource records, and validator admission.
Qwen-specific adapters assign meaning to prefill/decode/verify, forward/layer,
attention, DeltaNet recurrence, MoE routing/grouping, speculation settlement,
and IQ2 CPU/Metal operations. Do not encode those meanings into a generic
recorder API or validator field names. A future model family would need its
own approved adapter and qualification matrix; do not add Hy4, Engram, model
loading, distributed inference, or speculative schema generalization here.

## 3. Source-bound camera placement matrix

Insertion boundaries below are source-supported proposals, not observations
already installed or measured. Line references name the inspected
`0d50f607ef047ab61e50e75e6a685e6a896a2c7d` checkout; source hashes above bind
the two protected production files. “Smallest control” is a future offline
deterministic test, not permission to run a model or service. For every row,
the disabled behavior is identical: compile-disabled code is absent; if the
integration is compiled but runtime-OFF, the single outer capture gate prevents
camera calls, timestamp/ID generation, recorder access and allocation. No
camera changes request or model behavior when OFF.

| Camera | Current source and insertion boundary | Record, identity and evidence grade | Obligations, blind spots, control and regression surface |
|---|---|---|---|
| C0 — recorder/run lifecycle | `c/c30e_cctv_observer.c:190-386, 490-539, 762-815`; Qwen engine setup/cleanup. Initialize after effective capture configuration is known and before the first selected `q36_serve_start()` attempt; finalize before backend/model teardown. | Manifest/run ID; one random request ID for that attempt; producer identity/sequence; explicit lifecycle result and final accounting. Direct for API results and copied stats. Host monotonic timestamp. | Must prove owner-thread registration, collector binding, one post-terminal drain, retirement, shutdown, post-shutdown final stats and sink ownership. Init/registration/sink failure leaves inference operational and capture unavailable. The recorder has a lifetime registration limit (default 8), no slot reuse, one collector, and rejects shutdown with live producers/pending records. Smallest control: OFF, init failure, successful empty run, sink-full finalization, and refused shutdown; adapter/recorder fixture only. Regression surface: adapter, build gate, engine cleanup ordering. |
| C1 — request admission and terminal | `c/qwen36.c:11773` `q36_serve_start()`; `12026` `serve_one_turn()`; `11612` `serve_data()`. Assign the request ID at `q36_serve_start()` entry; mark admission only at the actual ACCEPT boundary; close after normal terminal, rejection, cancellation, or error. | REQUEST plus TASK lifecycle events; random request ID, terminal reason enum, counts only. Parent request task. Direct engine acceptance/emission; client receipt is unavailable. | A failed `q36_serve_start` is not a forward. Do not log `q->id`, payload or output bytes. `serve_data`/stdout does not establish client delivery. Smallest control: accepted request, refused context, EOS/limit, STOP and CANCEL; source-level driver fixture. Regression surface: request wrapper and terminal paths only. |
| C2 — forward, phase and layer envelope | `c/qwen36.c:9429-9638` `step_ex_control()`, `9703-9779` `q36_step_rows()`, `9016-9094` `layers_forward_control()`, `8998` `q36_prefill_active()`, request phase setup at `11955-11962`. Begin/end only at the existing control-flow boundaries; do not infer phase solely from row width. | PHASE/TASK events with request, checked forward ID, phase, position/row range, layer, task/parent IDs. Direct for function entry/return, phase context, position and abort; static task edges separately inferred. | Distinguish prompt prefill, ordinary decode and verify from actual caller context; S>1 can be mux decode. Layer poll/forward abort and incomplete output must terminate as aborted, not completed. Smallest control: prefill, S=1 decode, controlled verify, prompt abort before/after a layer, and a multi-request mux that remains unqualified. Regression surface: qwen36 request context and layer boundary. |
| C3 — attention and KV boundary | `c/qwen36.c:6674-6965` `attention()`, including projections, K/V writes, traversal, C30d region exits and ring writes. Instrument the function/region envelopes and the existing `q36_kv_put` calls only; no per-element hooks. | TASK/EDGE events with layer, phase, row/position range and operation code; direct at actual K/V write and region boundary. Position-order/data edges from catalogue are inferred unless an event boundary witnesses them. | Preserve C30d `pre_attn`, `pre_attn_sgemm`, `dec_attn`, `verify_attn`, parent/subset semantics. KV write-before-score and ring write-after-score stay unchanged. No token IDs, KV contents, logits, or invented Accelerate worker topology. Smallest control: ordinary position, sliding-ring order, S>1 prefill vs verify and opaque SGEMM team=1/workers=0. Regression surface: attention-only Qwen adapter; no kernel changes. |
| C4 — DeltaNet state and recurrence | `c/qwen36.c:8528-8823` `deltanet()`, existing projection/conv/recurrence/exit boundaries and `q36_exec_worker` summary; `10899-10917` rollback/settlement. | TASK/EDGE events with layer, phase, row and a proposed run-local state-generation marker; direct only where the marker is advanced at an actual source transition. Internal state values remain private. | Rows mutate the same recurrence/ring in order; prompt block and serial/mux paths differ. Report CPU-direct only where the actual CPU path ran; GPU state path is outside approved E1 observation profile. A missing snapshot, fallback or aborted row is unresolved, not zero. Smallest control: two-row carried state, accepted verify, rejected verify/rollback and aborted forward. Regression surface: DeltaNet state-transition adapter; no recurrence change. |
| C5 — routing, expert grouping and slot use | `c/qwen36.c:7570-7830` `moe_gq_decode()`; `7831-8085` `moe_gq_run()`; `6313-6377` `expert_fetch()` / `expert_hold()`. Place at actual route/group completion, hold/fetch result, compute attempt and release. | TASK/EDGE/resource events with layer, phase, ephemeral expert/slot identity if privacy review allows, row/pair counts, work-unit type and parent MoE ID. Direct at source transition; catalogue predecessor edges inferred. | Preserve whole-MoE envelopes vs hold/GU/down subsets and ordered accumulation. A slot hold or WILLNEED hint is not residency; page faults occur in compute. Do not record route weights/logits or raw model data. Smallest control: hit, miss/load, queued retry, hold/release, grouped rows, and refusal; existing cache fixture plus adapter fixture. Regression surface: MoE routing/fetch/compute boundaries. |
| C6 — CPU worker and barrier evidence | `c/qwen36.c:2299-2324` C30d timer/worker helpers; `6674-6965`, `7570-7830`, `8528-8823` existing parallel regions; `2324-2350` `q36_exec_emit()`. Emit per-worker summaries from the existing engine thread after each completed region or at the existing request summary point. | TASK/CPU events: configured team, actual team, logical OpenMP worker ID, C30d elapsed body and wall/capacity totals, operation/phase/layer. Direct for existing counters. OS tid, runnable/scheduled time, physical core and barrier wait are UNAVAILABLE. | No worker-owned CCTV rings or instrumentation barriers. `g_exec` is gated by `Q36_EXEC_PROFILE`; absence means worker timing is unavailable, not zero. Preserve all 19-region exact names, parent/subset relation, and opaque SGEMM accounting. Smallest control: same 19-region fixture with uneven workers and existing barrier, compare emitted sums to `g_exec`; regression surface: C30d summary adapter only. |
| C7 — Metal IQ2 operation and CPU fallback | `c/qwen36.c:3172-3265, 3300-3360` IQ2 attempt wrappers; `305-406` E1 observation/acceptance helpers; decode/pre-fill call sites `7570-7830, 7831-8085`. | GPU/TASK events from accepted `ColiIq2Result`: submission, observed/effective terminal, publication/refusal, followed by direct consume/discard/CPU recompute. Parent logical operation/task ID; local command ID if created at the actual backend call; dispatch IDs only where actually emitted. | Qwen caller proves API result; backend direct command markers are needed to prove encode/commit and actual terminal. CPU recomputation is a distinct child operation, not success of the refused GPU attempt. Do not change E1 policy or probe disabled shapes. Smallest control: accepted GEMV, unsupported shape/refusal, pre-submit failure, actual Completed and publication, caller fallback, and removed/discarded output; existing E1 result fixtures plus adapter test. Regression surface: qwen36 adapter and the separately owned backend camera. |
| C8 — Metal encode, commit, terminal and publication | `c/backend_metal.mm:2686-2805` GEMV, `2821-2912` GEMM, `2926-3035` multi; actual resolve/dispatch/commit/wait/copy boundaries. | GPU events at encode, commit, observed terminal, publication and caller consumption. Instrumentation would assign run-local logical device/queue/command/encoder/dispatch IDs at their actual creation/use boundaries, never an address or hardware serial. Direct only when taken at the source boundary. | Current calls are synchronous and already wait; do not add waits. A multi call is one command/encoder with multiple dispatches, all-or-none resolve before commit. GPU duration is unavailable without valid clock provenance. Distinguish `Completed` from output publication and publication from first Qwen consumption. Smallest control: one-command/two-dispatch success, resolve refusal before commit, synthetic terminal Error fixture (not physical device loss), unpublished and discarded output. E3 alone can establish actual-device behavior. Regression surface: backend_metal.mm and generic adapter, isolated backend fixtures only. |
| C9 — mapping, registration, lease and memory | `c/qwen36.c:5232-5388, 5727-5735` zero-copy mapping/registration; `c/backend_metal.mm:1594-1742` register/lease/resolve, `1657-1701` retire/drain, `1795-1840` shutdown, `1867-1873` Metal memory query. | RESOURCE events for requested/mapped/registered/allocated counts and validity, with run-local range/slot identities and explicit units. Direct for successful API return and source counters; physical residency/attribution unavailable. | Never conflate mapped, registered, allocated, charged, and physically resident bytes. Registration refusal, partial allocation and unregister drain remain visible. Do not add registrations or extend resource lifetime for observation. Smallest control: successful bounded registration, refusal, lease-drain/unregister, and counter-unit check. Regression surface: source adapter and backend resource boundary; no E1 lifecycle changes. |
| C10 — cancellation, failure, verify settlement | `c/qwen36.c:10043` `q36_prefill_abort()`; `10899-10917` rollback/settlement; `12068-12076` serve cancellation and `12026-12120` terminal. | TASK lifecycle state and EDGE to rollback/discard; direct at return/failure/rollback. Retain the request/forward parent and the precise row count retained; no token IDs. | A failed/cancelled forward may have advanced some internal state and then reset; never label it fully observed/complete. Verify `keep` and rollback govern state; cancellation is not equivalent to normal terminal. Smallest control: prefill abort, cancellation after emitted data, verify partial acceptance/rejection and ordinary continuation. Regression surface: terminal adapters only. |
| C11 — process/host resource sample | Existing engine/process boundary; any future sample source must be named and versioned in the run manifest. Sample only at approved low-rate control boundaries, not in compute loops. | RESOURCE event with metric name, value, unit, source, validity and sample gap; direct for OS/API readings, proxy for system-wide activity. | RSS, mapped size, Metal allocation, page activity, memory pressure, and thermal state are different claims. Do not claim physical residency, expert fault causality, bandwidth, power, or GPU occupancy from unsupported counters. Smallest control: deterministic source/unit/invalid-sample fixture; live sampling requires separate E3 authorization. Regression surface: optional sampler only. |

### Camera decisions by evidence grade

Direct: engine request acceptance/termination, phase/forward/layer entry and
exit, source-level slot/registration/lease transitions, existing C30d timer
outputs, E1 result status, Metal dispatch/commit/terminal/publication only when
instrumented exactly at those source boundaries, and explicit Qwen
consumption/fallback/rollback.

Inferred: catalogue dependency edges, static readiness lower bounds, or a
logical CPU/GPU relation not witnessed at runtime. Label the source rule.

Unavailable: OS scheduled time, physical P/E-core residency, barrier wait
duration, client receipt, physical GPU-core occupancy, unvalidated Metal/host
clock comparison, resource-fault causality, GPU KV execution, and any event
lost or never observed. Never promote these categories from an API declaration
or a requested environment flag.

## 4. Integration data flow

```text
compile gate + runtime opt-in
        |
single engine-thread capture context -- random run/request IDs, checked forward/task IDs
        |                                 |
Qwen logical/CPU boundaries               | synchronous Metal call context
        |                                 v
C30d worker summaries             backend source markers + E1 outcome
        \                                 /
         one recorder producer ring (bounded, no new thread)
                       |
           existing engine thread collects at safe boundaries
                       |
       caller-owned bounded sink + exact recorder/final counters
                       |
       shutdown/retire -> offline validator -> bounded export
```

The adapter's context is fixed-size and thread-local only for the existing
engine-serving thread. No per-request map/index is introduced. Task IDs are
deterministic within the run and checked for overflow. `parent_task_id` links a
logical operation to backend and CPU-fallback children. One GPU command can
contain multiple dispatches; the task graph records both levels without adding
command GPU time to CPU parent time. Retry/fallback adds physical attempt work
but does not duplicate logical demand.

The approved first profile is one request per trace. If a batch/mux contains
independent requests, the trace is marked unsupported/unqualified without
changing the execution. The initial cameras do not record all intermediate
norms, residuals, activation values, or every cache access; C30d envelopes
remain authoritative for their accepted aggregates. This is descriptive
footage, not a complete critical-path graph.

## 5. Dependency-aware implementation stages (proposed only)

No implementation stage below is authorized by E2.3a. Each stage requires a
new explicit assignment after independent architecture review. Every stage
keeps the accepted recorder/validator, E1 branch, C30d output semantics, and
inference policy protected. The aggregate capture allocation stays below the
64 MiB proposal in §2.2; no dynamic indexes, per-event allocation, extra
threads, model scratch, or GPU waits.

| Stage | Required predecessors | Future source scope and invariant | Resource budget | Deliverable, deterministic checks and evidence | Stop/acceptance boundary |
|---|---|---|---|---|
| E2.3a — placement/architecture audit | E2.2f accepted; current sources reconciled | Documentation only: this plan and handover. No production source. | No runtime allocation, process, or capture; docs-only. | Matrix, architecture, phased dependencies, qualification plan, unresolved decisions and exact source bindings. | Current assignment. Stop for independent architecture review; no E2.3b work until separately authorized. |
| E2.3b — capture foundation, lifecycle and identity | Independent approval of E2.3a | New small generic capture adapter plus only required build-gate and Qwen init/finalization wiring. Do not edit accepted recorder/validator. One producer and collector on serving thread; one selected request attempt/run; one post-terminal drain; later requests remain capture-OFF; random IDs; fixed context; fail-open-to-inference. | One ring and one caller-owned sink; combined ring, sink, metadata, context and staging <=64 MiB hard ceiling. Event cap lower as required by sink cost; no extra thread or model scratch. | Offline adapter tests for compile/runtime OFF (no init/clock/IDs/alloc), ON init failure, producer ownership, request/forward ID uniqueness/overflow, wrapper-level failure status, sink bounds/full, linear sink-cost/event-cap bound, drain/retire/shutdown and final stats; source/hash-bound logs and exact memory calculation. | Pass only if failure cannot prevent inference, capture loss is explicit, and zero extra worker/collector/GPU thread or wait exists. Stop before camera installation for independent review. |
| E2.3c — Qwen logical and CPU cameras | E2.3b accepted and its context API frozen | `c/qwen36.c` request/forward/layer, C30d summary, attention/DeltaNet/MoE/fallback/rollback boundaries. No kernel/math/policy changes. | No increase to E2.3b ring/sink/context budget; fixed event set and no new per-worker allocation, index, or synchronization. | Deterministic source-adapter tests for phase/request IDs, abort/cancel/verify settlement, event-to-C30d 19-region reconciliation, worker-body sums, disabled-path output/state equality and privacy allowlist. No OS scheduling claim. | Accept only direct/inferred/unavailable labels correct, all abort/fallback paths fail closed and C30d baseline unchanged. Stop before Metal cameras. |
| E2.3d — synchronous Metal cameras | E2.3b accepted; E2.3c adapter contract frozen | `c/backend_metal.mm` current IQ2 calls and generic adapter; actual call IDs, dispatch/commit/status/publication; no alternate kernel or API behavior. Qwen call sites bind task IDs only. | Same E2.3b aggregate cap; fixed local IDs only, no callback queue, dynamic dispatch index, GPU wait or new scratch. | Offline backend fixtures for no-commit refusal, one dispatch, multi-dispatch one-command, synthetic successful terminal/publication, injected terminal handling, CPU fallback and consume/discard. Clock fields remain unavailable absent reviewed conversion. Preserve E1 actual Driver Error limitation. | Pass only if no extra wait/callback/sync, no claimed event from an unsubmitted command, and GPU status/publication/consumption remain separate. Stop before runtime. |
| E2.3e — bounded resource cameras and integrated offline closure | E2.3c and E2.3d independently accepted | Source-level mapping/registration/lease and host sample adapter. No ownership changes, resource policy, scheduler, or model-specific payload capture. | Reuse the same 64 MiB capture budget; no additional index, model allocation, or unbounded sample buffer. | Check units and scope for mapped/registered/allocated/RSS; registration refusal/drain; counter and event conservation; maximum run, ring/sink exhaustion, privacy; end-to-end recorder-to-validator traces with positive, incomplete and interrupted cases. Exact source, executable, logs, manifests and artifact checksums. | Pass only with complete capture accounting, bounded aggregate memory, privacy and C30d/E1 invariants. Does not qualify runtime overhead or live GPU behavior. |
| E2.3f — installation integrity review | E2.3e accepted | Read-only independent review of installed cameras against current source and accepted contracts. | Read-only; no process, allocation, or capture. | Independent source-bound placement diff, enabled/disabled noninterference, outcome conservation, coverage and limitation audit; stable findings and evidence manifest. | Stop for independent acceptance. Runtime execution still needs separate E3 authorization. |

### Parallelism assessment

No implementation work can begin in parallel before E2.3b because the
producer/context API and identity ownership are shared contracts. After E2.3b
is independently accepted and frozen, E2.3c and E2.3d are the only plausible
parallel pair: E2.3c owns `c/qwen36.c`; E2.3d owns `c/backend_metal.mm`; both
consume the fixed adapter ABI and do not edit the other's files. This is safe
only if E2.3d does not change the ABI and E2.3c does not install backend
markers. E2.3e spans both source areas and depends on both result semantics, so
it is sequential.
E2.3f is an independent reviewer, not a parallel implementer. No subagent or
parallel source change is requested by this plan.

## 6. Qualification obligations

### Offline deterministic verification (E2.3b–f)

1. **Disabled path:** compile-disabled and runtime-OFF controls must prove no
   recorder init, ID/clock calls, allocation, file/socket/thread, or altered
   inference configuration. Compare fixed model-free outputs/state and exact
   C30d output against the no-observer source. No observer-only change to
   binaries or numerical behavior can be waived by matching aggregate tokens.
2. **Capture and identity conservation:** check recorder equations, expected
   task/camera coverage, unique run/request/forward/task/producer identity,
   one parent/child relation per applicable record, and explicit truncation,
   overflow and API refusal. Distinguish committed, collected, explicitly
   discarded, pending and dropped events. Validate no double counting of C30d
   envelopes/subsets.
3. **Failure and cancellation:** prefill abort, request rejection, cancellation
   after emission, failure before submit, Metal refusal, terminal error,
   completed-but-unpublished, CPU recomputation, consumed output, discarded
   verify rows, sink full and finalization refusal each have distinct expected
   outcomes. Actual Metal driver loss remains untested and must fail closed if
   encountered.
4. **CPU:** reconcile emitted C30d worker-body/team summaries with existing
   counters for uneven work and all 19 regions. Do not report `scheduled_cpu_ns`,
   barrier wait, OS thread time, or physical core from those counters.
5. **Metal:** reconcile E1 submission/observed-terminal/effective-terminal/
   publication outcomes against actual backend markers; ensure a refusal has
   no command/dispatch success, one command's multiple dispatches retain
   identity, and Qwen first consumption is later than publication. For multi,
   prove each output slice is published once, nonoverlapping, and covers the
   declared `count × batch × O` units; a failed all-or-none resolve creates no
   partial GPU success. Do not add a `waitUntilCompleted`; the current IQ2
   calls already synchronously wait.
6. **Clock:** test host monotonic timestamps and event ordering. GPU timing
   requires finite ordered terminal timestamps, validated Mach-to-host origin,
   precision and uncertainty, plus a persisted conversion record accepted by
   the validator. Until then mark GPU-time unavailable and make no CPU/GPU
   overlap claim. No raw counter calibration or device timestamp sampling.
7. **Privacy/resource:** reject forbidden event fields and values, verify
   allowlisted source/pipeline labels, calculate recorder+sink+metadata memory
   at maximum config with checked arithmetic, exercise allocation failure and
   ring/sink capacity, and retain every loss counter. Bound collector
   duplicate-scan work at the registered event cap; do not assume the memory
   ceiling itself is a safe event count. No raw model state,
   prompt, output, token ID, request wire ID, paths, or environment dump.
8. **Admission:** test actual copied recorder evidence after shutdown through
   the independently accepted validator, with positive nonempty, genuinely
   empty, incomplete and contradictory controls. Balanced counters alone do
   not qualify completeness. Preserve `analysis_eligibility=UNKNOWN` and the
   validator's critical-path/recoverable-time UNKNOWN behavior.

### E3 runtime verification (separate authorization)

Offline tests cannot establish production noninterference, end-to-end observer
overhead, effective Metal execution on the intended device, event drops under a
real request, OS resource source validity, or restoration of the actual
service. E3 requires a separate reviewed isolated execution authorization and
then-source/hash-bound controls. It must compare observer OFF and ON on the
same accepted model/workload/state/configuration, report distributions,
capture loss, and request-completion/tail latency (including the post-terminal
sink drain), prove actual Metal request/init/eligible dispatch/Completed/
publication/consumption (or explicit fallback), and verify numerical/state
behavior under the accepted E1 contract. No model or service is launched by
this E2.3a plan.

## 7. Unresolved decisions for independent architecture review

1. Approve the first capture profile as one request per trace; multi-slot
   `q36_step_rows` remains operational but observation is explicitly
   unsupported/unqualified until it can preserve per-request row identity.
2. Approve the single serving-thread producer/collector design and the
   no-extra-thread/no-worker-registration/no-new-barrier invariant. If direct
   per-worker or asynchronous GPU records become mandatory, return for a new
   ownership architecture rather than silently relaxing this boundary.
3. Approve the proposed 64 MiB **aggregate capture-memory** cap, including the
   caller-owned sink and metadata. Exact ring/sink/event capacities remain to
   be calculated and pre-registered from the camera plan before implementation.
4. Decide whether E3 requires command GPU intervals. The schema-v1 clock fields
   do not identify Mach-relative vs raw GPU domains; no conversion may be
   smuggled into host-monotonic fields. Any schema/validator change needs its
   own justified scope and acceptance; absent it, GPU interval remains
   unavailable.
5. Confirm the capture event list, operation allowlist, privacy treatment of
   layer/expert/slot identifiers, and whether C30d worker summaries are
   sufficient for the first installed CPU cameras. Barrier/OS scheduling facts
   remain unknown unless separately qualified through supported external
   evidence.
6. Confirm the allowed implementation source scopes and evidence budgets for
   E2.3b–f. None is authorized by this design decision.
7. Approve a one-selected-request capture window per recorder run, with later
   sequential service requests still executed but not observed after shutdown.
8. Resolve the accepted sink's O(N²)-class duplicate-check cost with a
   pre-registered event cap and measured offline/authorized overhead evidence.
   If the bounded cap is insufficient for useful footage, stop for separate
   authorization to change the recorder; do not silently add an index or
   claim full-run coverage.

## 8. Rejected alternatives

- Enabling observation by default, or letting recorder initialization failure
  fail an inference request.
- Keeping a process-long recorder active across arbitrary request volume with
  unbounded sink growth or unmeasured O(N²)-class collection cost.
- Reusing external request IDs, prompt/output text, token IDs, raw model state,
  environment dumps, or absolute paths as trace fields.
- One producer ring per worker or an observer collector thread in the first
  profile; current ownership/lifetime and extra synchronization do not justify
  it when the accepted C30d ledger can provide serially emitted worker
  summaries.
- Adding a new wait, barrier, callback, queue, scheduler or synchronization
  solely to make a timeline appear complete.
- Treating configured workers as participants, body as scheduled time,
  capacity minus body as idle/recoverable time, `Completed` as publication,
  publication as consumption, mapping as registration, registration as
  residency, or a requested Metal flag as GPU execution.
- Using static catalogue edges as runtime observations; filling unknown fields
  with zero; or deriving critical-path/recoverable-time results from a
  descriptive or truncated trace.
- Changing recorder/validator interfaces for a hypothetical model family,
  adding Hy4/Engram support, or expanding E1's accepted operation profile.
- Making E2.3a a target execution, live GPU inspection, performance study,
  optimization, scheduler project, or authorization for E2.3b.

**Next entry point:** independent architecture review of this document and
`docs/sessions/COLIBRI_SESSION_HANDOVER.md` §20. If approved, request a
separate E2.3b assignment; do not proceed directly into source changes.
