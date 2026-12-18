# C30E Resource Eligibility Architecture Decision

**Disposition: RECOMMENDATION ONLY — A04 remains BLOCKED pending independent architectural acceptance.**

**Investigated baseline:** `fdbf5206c64b031f29de238f3e5fa1f84a9c6cad`.
This record does not implement an observer, schema, recorder, validator, exporter,
kernel, scheduler, or production resource decision.

## 1. Question and decision vocabulary

The required fact is a decision about one independently computational-ready
task: whether that task is eligible for an execution resource, and, when it is
not, the authoritative reason. It is not a statement that a resource is
currently idle, that a task has been assigned, that work has started or
finished, or that a resource was utilized.

These concepts are distinct:

- **computational readiness**: the task's inputs/dependencies permit it to run;
- **resource eligibility**: this task could run on the selected resource class
  under the implemented capability and admission rules;
- **resource availability**: a resource is currently free enough to accept work;
- **assignment**: ownership of ready work was selected;
- **execution**: the selected work actually ran;
- **utilization**: measured resource occupancy or work performed.

## 2. Actual production authority found

### 2.1 Caller-side Metal eligibility and fallback

The production caller decides operation-level Metal eligibility in
`c/qwen36.c:3236-3285` (`q36_iq2_xxs_metal_try`) and
`c/qwen36.c:3287-3328` (`q36_iq2_xxs_metal_try_act`):

- `:3238-3243` refuses a non-IQ2_XXS or unsupported shape and records the
  shape reason;
- `:3245-3247` refuses when the Metal path is disabled;
- `:3249-3253` refuses activation preparation failure;
- `:3263-3270` invokes the actual backend and, only for an admitted camera
  trace, folds its result at the backend boundary;
- `:3279-3284` distinguishes successful dispatch from dispatch failure.

These are operation/matrix decisions. They do not carry a logical task ID and
are not a task scheduler. The E1 counters at `c/qwen36.c:124-129,487-493` are
process counters, not task-bound decisions.

The D2 and D3 paths similarly decide at operation level:
`c/qwen36.c:3401-3412` controls opt-in batched/fused dispatch, and
`c/qwen36.c:3426-3429` states that a multi-dispatch returns CPU fallback unless
every weight resolves and the command buffer completes.

### 2.2 Backend capability, resource, execution, and refusal distinctions

The Metal backend owns lower-level capability and execution facts:

- `c/backend_metal.mm:2790-2806` initializes a fresh trace/result and rejects
  absent device, absent IQ2 pipeline, incompatible width, invalid arguments, or
  invalid geometry;
- `:2818-2823` resolves the weight buffer and distinguishes resolve failure;
- `:2839-2851` may allocate/copy a weight buffer, with allocation refusal
  classified as a resource refusal at `:2846`;
- `:2857-2865` allocates activation/output scratch and classifies allocation
  failure as resource refusal;
- `:2871-2889` creates/encodes the command and classifies encoder failure;
- `:2894-2905` submits, waits, and records the actual terminal;
- `:2911-2919` classifies command-buffer failure and publishes output only
  after completion.

`c/backend_metal.h:107-125` describes the D2/D3 caller contract: unsupported
results return zero for safe CPU fallback; D3 is atomic across its weight
set. `c/backend_metal.h:127-137` distinguishes device initialization and
checked mapping registration refusals. These are capability, mapping,
allocation, dispatch, and execution outcomes—not a decision that a named task
is ready but resource-ineligible.

### 2.3 CPU/OpenMP path

CPU work is launched directly through OpenMP pragmas, for example
`c/qwen36.c:2577-2583`, `:3194-3213`, and `:3790-3791`. These pragmas select
or schedule work at function/loop scope. No accepted source path represents a
logical task becoming READY, then being denied a CPU resource because of a
resource-eligibility policy, then being bound to that same task.

### 2.4 Capture admission is not resource eligibility

`c/c30e_cctv_capture.h:415-432` describes observer GPU-profile admission. It
verifies the observation ring/sink/resource configuration before GPU
observation admission and explicitly refuses an incompatible configuration.
That is **capture-admission policy**, not the eligibility of computational work.
It occurs before any command and is not bound to a READY task.

### 2.5 Consequence

No actual source path independently establishes computational readiness and a
task-level resource-eligibility decision for the same task. The accepted
observation schema can preserve TASK states, but no accepted production
authority supplies the A04 fact. A READY event plus an unrelated refusal
would be a fabricated conjunction.

## 3. Options

### Option A — existing schema and decision authority, no modification

**Not applicable.** The schema can represent task states and existing generic
resource records, but no production decision authority emits the required
task-bound decision. Observation capability cannot repair a missing decision.
Adding only a synthetic fixture would prove recorder mechanics, not A04.

### Option B — extend an existing real task-level decision authority

**Not applicable on the investigated source.** No such authority exists. The
Metal caller decisions are operation-bound; backend refusals are
capability/resource/execution outcomes; capture admission is observation
policy; OpenMP dispatch has no logical task decision object. Therefore there
is no existing owner to extend narrowly without first inventing the task-level
authority.

### Option C — future computational orchestration gate owns task-level eligibility

**Applicable and recommended.** A future orchestration gate would own an
explicit decision for a named task after computational readiness has been
independently established and before assignment/dispatch.

Required properties if independently authorized and implemented later:

- **Decision ownership:** computational orchestration/policy owner; the Metal
  backend remains the authority for backend capability/execution failures, and
  the capture adapter remains the authority for observation admission.
- **Semantics and identity binding:** bind run/request/forward, task ID,
  operation/resource class, eligibility decision, authoritative reason,
  policy/profile revision, and decision time. READY and eligibility must be
  independently sourced facts for the same task. A refusal reason must
  distinguish capability, current availability, admission policy, and
  execution failure.
- **Observation site:** immediately after the orchestration decision and before
  assignment/dispatch. This is the only site that can truthfully join an
  independently READY task with the policy decision.
- **Schema/compatibility:** a new versioned observation family or explicitly
  versioned resource-decision payload is required. It must not reinterpret
  existing TASK, EDGE, or capture-admission records. Old exporters must reject
  or explicitly exclude the new family; no silent reinterpretation.
- **Validator/exporter:** validate task existence and READY evidence
  independently; require exact decision identity and allowed reason
  semantics; preserve an absent decision as UNAVAILABLE. Exporters must
  preserve decision owner, revision, reason, and task binding and must not
  infer eligibility from idle capacity, unified-memory size, assignment, or
  execution.
- **Resource accounting/event budget:** one decision record per task decision
  is a new bounded event class. The existing 965-event plan, 16-command cap,
  two-forward limit, single producer, and 64 MiB ceiling cannot be silently
  exceeded. A separately approved budget/allocation revision is required.
- **Qualification:** positive eligible and ineligible cases; independent
  READY-to-same-task binding; reason taxonomy; missing-decision UNAVAILABLE;
  no inference from creation, assignment, containment, availability, or
  execution; validator and exporter regression; normal and sanitizer fixture
  execution; later authorized production runtime qualification.
- **Fabrication risk:** an extension that merely labels an existing operation
  refusal as task eligibility would fabricate readiness and ownership. Idle
  GPU capacity, available unified memory, or CPU fallback do not establish
  eligibility.
- **Smallest justified intervention:** first a separately authorized
  orchestration decision interface and observer-contract extension, then a
  component fixture, then later runtime qualification. Do not modify the
  current recorder, validator, exporter, capture adapter, Metal backend, or
  kernels as part of this architectural investigation.

## 4. Recommendation

**Recommend Option C, with no implementation under this assignment.** The
source-grounded reason is not merely a schema gap: the actual owner that
could truthfully decide task-level eligibility does not exist. Current Metal
refusals are operation-level capability/allocation/encode/execution outcomes;
CPU/OpenMP dispatch is not a named-task policy decision; capture admission is
observation policy. Only a future orchestration gate can establish readiness,
resource eligibility, and assignment as separate ordered facts for one task.

A04 therefore remains **BLOCKED**, not qualified and not formally deferred.
Changing its mandatory status or accepting Option C requires an explicit
independent architectural acceptance decision.
