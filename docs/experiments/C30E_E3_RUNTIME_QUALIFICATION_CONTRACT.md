# C30E E3 — Runtime Observer Qualification Contract

**Status: PROPOSED E3A CAMPAIGN CONTRACT — readiness only, no runtime execution.**

**Authorized baseline:** `8ae15ccef6859be7a98a6b065b916fd5382d49f0`.

This is a source-grounded proposal for a later, separately authorized Phase E3
campaign. It does not launch a model, initialize a production service, dispatch
Metal work, perform clock calibration, or grant any launch authority. Historical
STOP statements remain binding in their historical context; the new binding
independent E2 acceptance supersedes only the E2 stop for this E3A review gate.

## 1. Binding E2 acceptance and qualification boundary

Independent review records E2 as
`ACCEPTED_WITHIN_CURRENT_SUPPORTED_E2_SCOPE` at the authorized baseline. The
48-obligation matrix is preserved: 32 accepted-evidence, 5 integrated
deterministic, 2 component-level deterministic, 5 explicit supported-profile
limitations, 3 runtime-deferred obligations, and A04 deferred to a future
computational orchestration gate as a mandatory obligation.

A02 and A03 remain component-level fixture qualifications, not production
dataflow discovery or scheduling intelligence. A04 is not qualified, removed or
waived. This contract does not reopen E2.

## 2. Effective supported execution profile

### 2.1 Build and execution settings

Reference production build identity:

```text
make qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1
```

The accepted reference executable is Mach-O arm64 with SHA-256
`4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`.
Any future launch must rebuild or copy into an isolated runtime directory,
re-bind the current protected source/build configuration, and compare executable
and backend-object identities before admission. The original installed binary,
service configuration, model files, and persistent state are never modified.

Supported campaign settings are deliberately narrow:

| Dimension | Supported profile |
|---|---|
| CPU-only | Metal-capable build, runtime `COLI_METAL_IQ2_XXS=0`; positive CPU path must be observed |
| Genuine Metal-requested | `COLI_METAL_IQ2_XXS=1`, `COLI_METAL_IQ2_ZC_REG=1`, `Q36_GQ_ZC=1`, with actual registration and command evidence required |
| Observer OFF | `C30E_CCTV` absent; no recorder side effects claimed solely from the flag |
| Observer ON | `C30E_CCTV=1`; one ordinary text SUBMIT selected per process |
| Production observer tier | `C30E_CCTV_TIER_BASELINE` only (`qwen36.c:13053-13088`) |
| Slots / context | `KV_SLOTS=1`, `Q36_MAXT=64` |
| Sampling | deterministic temperature 0, top-p 1, maximum 2 generated tokens |
| Workers | `OMP_NUM_THREADS=6`; accepted one expert-cache slot per layer |
| Cache / reuse | `COLI_PROMPT_CACHE=0`; fresh process and no logical reuse |
| Speculation | `Q36_MTP=0`, `COLI_LOOKUP=0`; no force flags |
| Batched / fused | `COLI_METAL_IQ2_XXS_BATCH=1`, `COLI_METAL_IQ2_FUSE_GU=0` |
| Accounting | `Q36_E1_ACCOUNTING=1`, `COLI_TIMERS=1`, `Q36_ZC_VERBOSE=1` |
| Other | `Q36_EXP_I8=0`, `PILOT=0`, `WIDE=1` |

The supported profile matches the successful M5BR2 direct-driver configuration.
The M5BR1 and M5BR2 attempts remain separate historical launch budgets and are
not silently reused as E3 execution authority.

No distinct light or detailed arm is proposed. Production explicitly sets the
BASELINE tier at `c/qwen36.c:13059`; the standalone recorder's support for a
DETAILED tier does not make a production light/detailed comparison reachable.
An additional arm would require a separate source and contract amendment.

### 2.2 Exclusions

The following are not supported by this campaign:

- `COLI_CUDA`, `COLI_VULKAN`, `COLI_XDNA`, qpack/`QWEN36_QPACK*`, CLEF paths,
  images or multimodal requests;
- prompt-cache directories or logical reuse, `Q36_MTP_FORCE`, `Q36_SPEC_FORCE`,
  MTP/lookup/speculative verify, mux/multiplexed execution;
- Metal lifetime/residency/untracked/spinner test variants, fixture-only capture
  or test hooks, asynchronous MoE observation, backend substitution;
- unsupported shapes or trunk IQ2 projection, which remains outside the accepted
  path; any flag-only or silently fallen-back Metal claim;
- dynamic backend alternation, concurrent large models, or any optimization,
  scheduler, E4, E5, or C31 work.

`q36_cctv_forward_eligible` explicitly excludes rowwise/speculative verify,
multiplexed execution, accelerated backend/MTP and unsupported topology
(`c/qwen36.c:10661-10667`). These are exclusions, not silent waivers of their
correctness obligations.

## 3. Common workload and evidence bindings

Every proposed arm uses the accepted non-sensitive M5B synthetic direct-driver
request, with maximum two generated tokens. Its payload is not republished in
this contract. The request header remains:

```text
SUBMIT 1 0 56 2 0 1
```

Model identity for each arm:

- Qwen3.6-35B-A3B UD-IQ2_XXS linked container;
- GGUF size 11,819,399,456 bytes;
- GGUF SHA-256 `627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203`;
- tokenizer SHA-256 `aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10`.

The M5BR2 prelaunch record supplies these hashes. Before any new arm, the model
identity must be freshly verified within the local qualification boundary;
historical presence alone is not sufficient. Only derived hashes and model
identity labels are published, never absolute model paths.

Each arm records only an allowlisted effective configuration: build/source/
object/executable hashes, compute and observer settings, slots/context/sampling,
cache/speculation exclusions, model hash, isolated state identity, and bounded
watchdogs. Raw inherited environments are prohibited.

## 4. Minimum proposed execution arms

**Maximum launch budget: exactly four model launches, one per arm, zero retries.**
These are proposed arms, not authorized launches.

| Arm | Purpose and acceptance criterion |
|---|---|
| CPU-only observer OFF | Establish CPU reference path and observer-off baseline. Complete READY/STAT, ACCEPT, two DATA records and DONE, exit 0, positive CPU execution/accounting, no Metal command claimed. |
| CPU-only observer ON | Compare with CPU OFF for within-path observer noninterference and CPU capture correctness. Same protocol/outcome and E1 accounting; closed CPU evidence with zero admitted-loss and no invented GPU activity. |
| Metal-requested observer OFF | Establish genuine Metal-requested reference path. Registration, eligible command submission, Completed, publication and first-consumer evidence required; silent fallback fails positive Metal qualification. |
| Metal-requested observer ON | Compare with Metal OFF for within-path observer noninterference and bounded GPU lifecycle. Same registration and accounting; admitted commands have ENCODE→COMMIT→COMPLETED→PUBLISHED→CONSUMED; closure and settlement reconciled. |

### 4.1 Common execution and correctness requirements

All four arms require:

- isolated executable and fresh isolated runtime state;
- model/source/executable identity and resource admission before launch;
- bounded model-load, request and shutdown watchdogs;
- owned-process-group-only cleanup and verified no surviving child;
- output-byte and generated-count comparison **within each compute path**;
- matching E1 accounting **within each compute path**;
- fallback and refusal classification by operation, with fallback never promoted
  to GPU execution;
- immutable bounded manifest/stats/scope/event extraction, accepted validator
  interpretation, privacy review, and closure/accounting reconciliation.

CPU-versus-Metal output comparison is a separate descriptive correctness
question, not a substitute for within-path OFF/ON noninterference. Existing
output-byte equality does not prove token identity, full numerical equivalence,
KV/recurrent-state equivalence, or ordered routing equivalence. No new numerical
tolerance or model-state criterion is created here. Full model/state comparisons
remain subject to the approved correctness contract and any strict cross-backend
failure is reported, not waived. No new prefill, decode, verify, long-context,
reuse, or upper-context qualification is claimed from these short smoke arms.

## 5. Resource and process safety

Host profile: Apple M4 MacBook Air, 16 GiB unified memory. Applicable accepted
resource controls include one large model instance, fresh isolation, bounded
watchdogs, no unauthorized process termination, preserved negative evidence, and
no unlimited retries.

### 5.1 Admission and monitoring

Before each proposed arm:

- free memory **≥40%**;
- absolute swap used **≤2600 MiB**;
- free disk **≥2 GiB**;
- no competing large-model or unresolved target/service process;
- source/executable/model identities and supported configuration verified;
- isolated state and cleanup authority established;
- all acceptance thresholds and remaining launch budget present.

Monitoring stops the current owned arm and remaining campaign on:

- free memory **<20%**;
- absolute swap used **>2900 MiB**;
- device Error or queue loss;
- correctness mismatch, process/restore instability, or loss of safety-critical
  readings;
- capture loss above the pre-agreed threshold;
- breach of the accepted full-target runtime limit **120 seconds**.

The accepted direct-driver watchdogs remain model load 300 seconds, request 180
seconds, shutdown 30 seconds. If the full-target 120-second overall stop applies,
the effective limit is the stricter of those limits and must be enforced by the
external owned-process supervisor. **Independent review must confirm this
interaction before launch; no relaxed timeout is created here.** No service may
be stopped to make an arm fit these bounds.

### 5.2 Cleanup and service approval

Only the process group created by the campaign may receive termination signals.
A bounded graceful shutdown is followed by bounded forced termination only if
necessary, then verification of no surviving owned child and restoration of
runtime state. Partial and negative execution evidence is preserved.

If an existing model service must be stopped, the user must identify the exact
service/process and explicitly approve stopping it, including its owner,
service configuration, restart/restoration requirements, and acceptable timing.
No generic process kill or service restart is authorized. This E3A assignment
stops nothing and starts nothing.

## 6. Observation and timing authority

Keep these facts separate:

1. Host-observed request/task envelopes and reservation timestamps.
2. Actual command encode and commit.
3. Actual completion, publication and first-consumer settlement.
4. Metal command-buffer `GPUStartTime`/`GPUEndTime` values.
5. Qualified cross-clock comparison and uncertainty.
6. Resource samples and proxies.
7. Unsupported or unavailable observations.

Current backend code exposes host-stage command facts and, through the profiling
variant, a Metal command interval:

- `c/backend_metal.h:100-105` documents the profile API and `gpu_execution_ns`;
- `c/backend_metal.mm:2906-2910` reads `GPUEndTime-GPUStartTime` after completed
  synchronous execution;
- `c/c30e_cctv_capture.h:364-366` distinguishes checked host-stage timestamps
  and unavailable fields.

Command-buffer values are Mach-relative host time, not raw GPU ticks. They do
not require raw device-clock calibration, but comparison with application
`CLOCK_MONOTONIC` timestamps still requires validated origin, units, precision,
conversion and uncertainty. Existing interfaces can therefore support a
separately authorized **model-free command-host-time qualification** without
production modification. The accepted CCTV capture/exporter does not currently
carry a qualified cross-clock result, so no such result is claimed now.

Any required clock work must use a bounded, separately reviewed fixture with
paired bracketed host readings, recorded `mach_timebase_info`, bracket width,
precision, conversion residual/drift and explicit error bounds. Raw counter
samples, if ever used, require separate paired CPU/GPU calibration and capability
enumeration. None is performed in E3A.

Until independently qualified:

- `CLOCK_QUALIFICATION_REQUIRED` remains binding;
- critical-path and recoverable-time eligibility remain `UNKNOWN`;
- GPU occupancy, resource readiness and complete dependency graphs are not
  claimed;
- command host-time intervals are not physical utilization, critical paths or
  per-dispatch MULTI timings.

## 7. Observer perturbation contract

The following are proposed before any measurement. Values with an approved
source are reused; observer-performance limits are explicitly **REVIEW REQUIRED**
because no accepted end-to-end overhead threshold exists.

| Measure | Proposed acceptance | Authority |
|---|---|---|
| Model load watchdog | 300 s; outer target runtime limit 120 s where applicable | Existing driver/target gate |
| Request watchdog | 180 s | Existing driver |
| Shutdown watchdog | 30 s graceful, then bounded forced owned-group cleanup | Existing driver |
| Launch budget | 4 total; 1 per arm; 0 retries | E3A proposal, review required |
| Load time OFF/ON ratio | ON/OFF ≤1.25 | REVIEW REQUIRED |
| TTFT OFF/ON ratio | ON/OFF ≤1.25 | REVIEW REQUIRED |
| Request time OFF/ON ratio | ON/OFF ≤1.25 | REVIEW REQUIRED |
| Decode throughput loss | `(OFF−ON)/OFF ≤0.20` | REVIEW REQUIRED |
| Peak RSS overhead | `(ON−OFF)/OFF ≤0.10` | REVIEW REQUIRED |
| Capture allocation | ≤64 MiB, using actual allocation evidence | Accepted hard ceiling |
| Capture loss | 0 admitted events lost; no conservation failure | E3A proposal, review required |
| Completeness | closed admission, settled commands, no unresolved mandatory evidence | E3A proposal, review required |
| Cleanup/restoration | no surviving owned child, isolated state restored, no external process touched | Mandatory safety gate |

The reported metrics are load time, TTFT, request time, generated tokens per
second, OFF/ON deltas and ratios, peak RSS, capture allocation, event accounting,
loss/completeness and cleanup. The 20% decode-loss and other performance numbers
are proposed diagnostic gates, not statistically established overhead budgets.
A minimal smoke campaign is not a reliable comparative performance study and
must not be reported as such. E4 owns formal matched/interleaved comparative
footage.

## 8. Privacy and evidence admission

No committed prompts, completion text, token IDs, credentials, absolute model
paths, raw inherited environment dumps, unrestricted memory dumps, raw process
arguments or other prohibited values are published. Correctness comparisons
occur only inside the authorized local qualification boundary. Public evidence
is limited to permitted derived metrics, classifications, counts, bounded hashes,
configuration allowlists and cleanup facts. Any actual-value privacy leak fails
qualification.

New runtime footage is not canonical by declaration. No new exporter authority
pin is created and no descriptor/admission rule is bypassed. The legitimate path
for later results is:

1. immutable local capture with privacy review;
2. accepted extraction and frozen-validator interpretation;
3. independent reviewer designation of evidence role and limitations;
4. explicit authorization of any new evidence admission or descriptor change;
5. only then, deterministic export through the accepted policy.

The 889-event production classification remains INDETERMINATE mask 9; the
independent 17-event fixture remains COMPLETE_FOR_PROFILE.

## 9. E01–E03 and Phase E3 requirement-to-evidence mapping

| Obligation | Proposed evidence | E3A disposition |
|---|---|---|
| E01: actual production CPU/Metal execution and effective path | Four isolated arms; source/model/build identity; effective environment; actual CPU path; registration/commit/completion/publication/consumer evidence; fallback classification; accepted extraction and validator | Proposed only; not executed and remains runtime-deferred |
| E02: GPU intervals, qualified clock error, SCHEDULED and CPU/GPU overlap | Separate model-free command-host-time qualification using existing profile API; documented origin conversion and uncertainty; raw counters only by separately authorized calibration | CLOCK_QUALIFICATION_REQUIRED; SCHEDULED/overlap UNKNOWN; no calibration performed |
| E03: whole-request coverage and full numerical/KV/recurrent-state/token equivalence | Within-path output bytes/count and E1 accounting as smoke checks; existing full-model correctness contract for any broader claim; explicit state/coverage limitations | Not established by smoke; no new tolerance or equivalence claim |
| Master: effective positive target paths | Positive CPU and genuine Metal arms with actual execution and lifecycle proof | Proposed; no launch |
| Master: device/OS enumeration and command host-time validation | Existing backend profile interface plus bounded origin/error qualification | Proposed only; no production change required for command host-time |
| Master: sequence/completeness/resource/privacy | Recorder/validator reconciliation, allocation/loss counters, memory/swap/resource preflight, actual-value privacy review | Model-free protocol and negative gate controls pass; runtime evidence not collected |
| Master: observer OFF/light/detailed correctness/latency/drops/perturbation | OFF/ON per compute path with predeclared thresholds; no production light/detailed tier exists | OFF/ON proposed; performance thresholds require review; no extra tier arm |
| Master: correctness for newly claimed paths | Existing approved numerical/state gate before any broader claim | Short smoke does not qualify new prefill/decode/verify/reuse/upper-context paths |
| A04: task-level resource eligibility before assignment | Future computational orchestration gate and independent qualification | Deferred mandatory; not addressed by E3A or converted into availability evidence |

## 10. E3A readiness gate

The focused read-only preflight `c/tests/e3a_runtime_readiness.py` checks current
baseline/executable identity, effective configuration, protocol and extraction
bindings, resource admission, concurrent large-model risk, launch budget,
thresholds, isolation and cleanup authority. It fails closed on every defect and
never grants runtime execution. Fifteen negative controls exercise its refusal
behavior. The accepted 12 model-free M5BR2 protocol controls are reused; no
historical campaign is rerun merely to increase counts.

A gate result is readiness for review only. Independent E3A acceptance and any
future launch authorization remain separate decisions. Current host and gate
results are recorded in `C30E_E3A_READINESS_RECORD.md`.

## 11. Protected boundaries and stop

The 965-event allocation, 16-command cap per eligible forward, two-forward limit,
single producer and single 64 MiB ceiling are unchanged. Production source,
recorder, validator, schema, capture adapter, Metal backend, kernels, Makefile,
exporter, descriptors, authority pins and historical evidence are protected.

**STOP for independent E3A review. No self-acceptance, runtime execution or
E3B.**
