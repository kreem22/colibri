# Colibri session handover

**Document ID:** COLIBRI_SESSION_HANDOVER  
**Revision:** 2.9 (E2.3c1-A typed adapter partial checkpoint)
**Intended repository path:** `docs/sessions/COLIBRI_SESSION_HANDOVER.md`  
**Project architect / approval owner:** Shilajit  
**Repository:** [kreem22/colibri](https://github.com/kreem22/colibri) (fork of [JustVugg/colibri](https://github.com/JustVugg/colibri))  
**Active workstream:** C30e E2.3c1-A, typed computational camera adapter; Qwen camera wiring remains unauthorized
**Status:** E2.2e is independently accepted within its tested implementation scope at `b9a2d250a3f3afe553c8234be23ed2fa6191007a`; E2.2f is independently accepted within its bounded standalone qualification scope. E2.3b1-R2 at `cf7ee619cd95f538105968c8312da874d52ea0b9` is independently accepted within its isolated standalone adapter qualification scope. E2.3b2 is independently accepted within its restricted offline CPU integration scope at `0872d004805b0fd730783bfa5a9d8788d81485bd`: 76/76 campaign steps, 23/23 normal and sanitized execution scenarios, and 103/103 committed manifest entries passed or verified; protected components were unchanged. E2.3c1-A implementation is executor-reported PARTIAL and pending independent review; production runtime behavior, leak detection and E2.4 export remain unqualified. Model launches and service operations remain unauthorized.

**Current checkpoint:** E2.3c1-A is executor-reported PARTIAL. Typed adapter constructors and scope metadata are implemented; 16 normal and fail-fast ASan+UBSan fixture groups pass. Exact capacity closure, repeated performance qualification, and several deterministic/validator controls remain open. No production camera wiring; independent review required.

> **Read this first in a fresh session.** This is the authoritative continuity record for engineering intent, decision history, approvals, scope and next action. It is not an override of source truth or a substitute for experiment-specific evidence. Reconcile it against the actual checkout, local continuation ledger and committed evidence before issuing or executing a new assignment. Do not reproduce this entire document into a new prompt. Retrieve the relevant detailed artifact. Do not restart closed experiments or assume pending work is authorized.

## 0. Resume card (highest priority)

| Item | Current state |
|---|---|
| Active development branch | `feature-C30E-CCTV` |
| Last independently accepted source | [`b9a2d250a3f3afe553c8234be23ed2fa6191007a`](https://github.com/kreem22/colibri/commit/b9a2d250a3f3afe553c8234be23ed2fa6191007a), E2.2e within tested implementation scope |
| Remote active branch | `fork/feature-C30E-CCTV`; E2.3c1-A partial checkpoint and handover follow-up pushed and verified through `8f6f19ba306620fbdcc95dce0aa322a050f7579c` |
| Frozen E1 branch | `feature-IQ2_XXS`, [`ca54aed12a9556d479917631c3cee006e0852ce8`](https://github.com/kreem22/colibri/commit/ca54aed12a9556d479917631c3cee006e0852ce8); remote comparison identical on 2026-12-13 |
| Accepted standalone recorder | `e817e3c5fde0283fa7d975d6894486ae51fe31cd`, schema v1 `c30e-cctv/v1` |
| Accepted validator interface | E2.2e contract v7 / profile v6 / provenance v6, accepted within tested implementation scope |
| Accepted validator qualification | E2.2e: 188/188 normal and fail-fast ASan+UBSan; 18-site allocation campaign, manifest compatibility and 62,980,096-byte scratch PASS. E2.2f: 235 independent checks in normal and fail-fast ASan+UBSan; real-recorder integration and 18-site allocation campaign PASS; leak detection not qualified. |
| E2.3a inspected baseline | Checkout and remote HEAD at assignment start: `0d50f607ef047ab61e50e75e6a685e6a896a2c7d`; E2.2f tests bind to accepted implementation `b9a2d250a3f3afe553c8234be23ed2fa6191007a` and qualification checkout `adda8f165ea199f8f7a25169798f71514e5cd49d`. |
| Working-tree continuity | E2.2f evidence commit was pushed normally and verified on `fork/feature-C30E-CCTV`; unrelated modified and untracked artifacts remain untouched. |
| Local ledger | `docs/experiments/C30E_E2_2E_CONTINUATION_LEDGER.md`; historical M1-M4 evidence and E2.2e acceptance are retained; E2.2f acceptance is recorded in §19. |
| Protected source | `c/Makefile`, `c/colibri.c`, `c/qwen36.c`, `c/backend_metal.mm` at frozen E1; `c/c30e_cctv_observer.c`, `c/c30e_cctv_observer.h` at recorder baseline |
| Aggregate scratch | Last accepted 62,980,096 bytes = 60.0625 MiB; hard ceiling 67,108,864 bytes = 64 MiB; headroom 4,128,768 bytes = 3.9375 MiB |
| Completeness | CONSERVATION is implemented and mandatory. E2.2e and E2.2f acceptance remain limited to their tested scopes; production observation is unqualified. |
| Critical-path eligibility | `C30E_V_ELIG_UNKNOWN` on every result, including `COMPLETE_FOR_PROFILE` |
| Immediate next action | Complete E2.3c1-A capacity/admission and fixture/performance gaps listed in §30; then stop for independent review before Qwen camera wiring. |
| New work authorized by this handover | E2.3c1-A adapter header/implementation, standalone fixtures/runner, scoped evidence, camera contract and handover amendments only. No production wiring, schema/validator, recorder, Qwen, Metal, Makefile, model/service execution or optimization. |

### Revision pointers (this document)

| Identity | Revision | Meaning |
|---|---|---|
| E2.2f tested checkout | `adda8f165ea199f8f7a25169798f71514e5cd49d` | Exact checkout used for independent harness builds; accepted production implementation source is the E2.2e commit below |
| E2.2f evidence commit | `30488ff28fc9d95d93f7663e3ac23bc5aa9a0e50` | Scoped evidence and handover checkpoint; pushed and verified on `fork/feature-C30E-CCTV` |
| E2.2f handover checkpoint | `be3e58485d98fa51e89e520f555348601fe17700` | Docs-only pointer update; pushed and verified on `fork/feature-C30E-CCTV` |
| Evidence/documentation commit | `651ee8f98ff194b4c03f23012a57838627b09c91` | Contains the verified 86-artifact M4 evidence package and ledger/handover update; pushed and verified on `fork/feature-C30E-CCTV` |
| Accepted E2.2e implementation | `b9a2d250a3f3afe553c8234be23ed2fa6191007a` | Independently accepted within tested implementation scope; contract v7 / profile v6 / provenance v6 |
| E2.2f qualification disposition | Independently accepted within bounded standalone scope | 235 independent checks in normal and fail-fast ASan/UBSan; real-recorder integration and 18-site allocation campaign passed. Leak detection not qualified; see §19 and evidence package. |
| E2.3a architecture proposal | `docs/experiments/C30E_E2_3_PRODUCTION_OBSERVER_INTEGRATION_PLAN.md` | Complete for independent architecture review only; implementation and runtime remain unauthorized. See §20. |
| E2.3b1 capture adapter foundation | `6ce24d116e4cf86cdb12a9ae211c354c54f556fc` | Generic capture adapter, one-shot lifecycle, identity, explicit capture status, bounded resources; 11 offline fixtures; pending independent review. See §21. |
| E2.3b1-R1 corrective development | `ab9bbd80896c82ab5a14d1a6978e5dcf3c9c9cca` | B1-F01 through B1-F06 corrections, bounded evidence run `docs/experiments/evidence/C30E_E2_3B1_R1/run-20261213T195800Z`; pushed and verified on `fork/feature-C30E-CCTV`; independent review pending. See §22. |
| E2.3b1-R2 residual closure | `cf7ee619cd95f538105968c8312da874d52ea0b9` | Independently accepted within isolated standalone scope; source checkpoint `aa1a70f0b9b255d73bd638f48bf87fc148f75f6e`, evidence `docs/experiments/evidence/C30E_E2_3B1_R2/run-20261214T000000Z`. See §23 and §24. |
| E2.3b2-I1-R3 final qualification | `2009ced6877bbf936e0d897e1e925e9acbe6c9b0` | Scoped source, build controls and final qualification evidence; 103/103 manifest entries verified from the committed tree. Executor-proposed I1-F02 closure pending independent review. See §29.5. |
| E2.3c1 camera contract | `docs/experiments/C30E_E2_3C1_COMPUTATIONAL_CAMERA_CONTRACT.md` | Docs-only typed adapter contract, 40-layer source-bound budget, 1,023-event initial profile, schema limitations and decomposition; pending independent architecture review. |
| E2.3c1-R1 camera refinement | `docs/experiments/C30E_E2_3C1_COMPUTATIONAL_CAMERA_CONTRACT_R1.md` | Docs-only refined semantics and budget: corrected multiplicity, 11 camera timing specs, C30d request-scoped reconciliation, MoE schema-v1 limitations, 860-event conservative profile, validator partial-scope limitation; pending independent architecture review. |
| E2.3c1-A source/evidence checkpoint | `56b9f34ea57efe2ac101ac0602f25490f4dd142e` | Executor-reported partial implementation with scoped fixture evidence; pushed and verified on `fork/feature-C30E-CCTV`; independent review not performed. See §30. |
| E2.3c1-A handover pointer | `8f6f19ba306620fbdcc95dce0aa322a050f7579c` | Docs-only checkpoint follow-up; current documentation commit is recorded by the next continuation. |
| Independently accepted HEAD | `4266c15a8053ab32d1079c2f8f764534edd2cd5f` | E2.2d-R3 baseline; last independently accepted engineering baseline |

A commit or successful push does not establish qualification or independent acceptance.

### 0.1 Current assignment routing

| Assignment | Engineer | Tier | Type of work | State |
|---|---|---|---|---|
| E2.2e-M1 accounting integrity | Hy | P1 | Development + Validation | Reported development checkpoint complete, 132/132 |
| E2.2e-M2 footage reconciliation | Hy | P1 | Development + Validation | Reported development checkpoint complete, 149/149 |
| E2.2e-M3-R2 residual decision integrity | Hy | P1 | Development + Validation | Accepted by independent architectural review within corrective-development scope; M3-F01 through M3-F06 technically closed; 186 retained/extended fixtures passed. This is not integrated E2.2e acceptance. |
| E2.2e-M4 integrated qualification | Hy | P1 | Qualification | Scoped campaign accepted within tested implementation scope at `b9a2d250a3f3afe553c8234be23ed2fa6191007a` |
| E2.2f independent standalone qualification | Independent architectural review | P1 | Validation / Qualification | Accepted within tested standalone scope; no production observation claim |
| E2.3a production camera placement and integration architecture | Current examiner; independent reviewer to be selected | P1 | Analysis / Design | Review proposal complete; no E2.3b implementation authorization |
| E2.3b1 generic capture adapter foundation | Independent reviewer | P1 | Corrective implementation / Validation | R2 independently accepted within isolated standalone scope at `cf7ee619cd95f538105968c8312da874d52ea0b9`; E2.3b2 authorized subject to gates A and B. |
| E2.3b2 lifecycle/build integration | Current executor; independent reviewer to be selected | P1 | Development / Validation | R3 offline build/lifecycle qualification proposed complete pending independent review; production runtime remains unqualified, see §29.5. |
| E2.3c1-R1 camera semantics and budget refinement | Current executor; independent reviewer to be selected | P1 | Analysis / Design | Docs-only refined contract; multiplicity, timing, C30d, MoE, bounded window corrected; implementation remains unauthorized. |
| E2.3c1-A typed computational camera adapter | Current executor; independent reviewer to be selected | P1 | Development / Qualification | Partial implementation and isolated fixture evidence at §30; Qwen/Metal wiring remains unauthorized. |

For every future copyable engineer assignment, place **Assigned engineer**, **Resource tier** and **Type of work** outside the prompt area. Use an appropriate label (Research, Analysis, Design, Development, Debugging, Validation, Qualification, Optimization, Documentation, Code Review); a secondary type may be added where useful. Do not insert these routing labels into the copyable prompt unless separately required by its own contract. The current M3 prompt is already delivered; this convention is prospective.

For future assignments, expose **Engineer**, **Type of work**, **Assignment**,
**Mode**, and **Commit and push authorization** outside the copyable prompt.

### 0.2 Mandatory continuity and checkpoint protocol

1. Read relevant handover sections and verify the actual repository baseline
   before acting.
2. Keep lengthy investigation reports, source excerpts, findings matrices,
   implementation narratives and test reports out of the conversation; record
   substantive findings, decisions, changes, evidence, failures, qualifications
   and unresolved obligations in the handover/evidence artifacts.
3. Update existing finding identifiers; preserve historical evidence and
   independent reviewer decisions. Never mark own work independently accepted.
4. At every meaningful stop, including partial completion, update this
   handover, commit authorized scoped changes and push normally to the
   designated branch.
5. Verify the remote commit. Never force-push, overwrite concurrent changes or
   stage unrelated files.
6. For read-only investigations, modify only this handover unless explicitly
   authorized otherwise.
7. Keep Development HEAD, Qualification candidate and Independently accepted
   HEAD distinct. A commit or push alone establishes neither qualification nor
   acceptance; for a handover-containing revision, record the containing
   commit rather than using a self-referential SHA.
8. Retrieve detailed historical evidence only as required. Preserve the
   accepted baseline and stop at the current authorized milestone.

## 1. Source hierarchy, confidence and maintenance

### 1.1 Status vocabulary

- **ACCEPTED (scoped):** an independent architectural decision accepts the named revision/evidence for precisely stated claims. It does not certify every path, model, device or future revision.
- **QUALIFICATION REPORTED:** bound execution results exist; an independent decision is still needed unless explicitly recorded as accepted. A passing result is not its own approval.
- **DEVELOPMENT CHECKPOINT (reported):** executor-reported implementation and development tests, possibly uncommitted. Not integrated qualification or independent acceptance.
- **PROPOSED / HYPOTHESIS:** design candidate, research conclusion or suggested experiment; no implementation or execution authorization follows from its presence here.
- **NEGATIVE / INCONCLUSIVE / SUPERSEDED:** retain the original result, scope, failure and subsequent derived dispositions. A superseded current-status statement is not an erased historical result.
- **UNKNOWN / UNAVAILABLE:** evidence not established; never substitute zero, success or a fabricated assertion.

### 1.2 Precedence and evidence limits

Actual checked-out source, exact Git object IDs, artifacts, verified hashes and execution logs control factual claims. Explicit architect acceptance and authorization control what is closed and what may happen next. For semantics, the current accepted contract and source take precedence over older draft descriptions. This handover indexes those authorities, summarizes decisions and tracks dependencies. If conflicting sources cannot be resolved, retain both, mark the issue and stop the dependent decision. Do not silently select the more convenient account.

The initial consolidation inspected the fork's committed documentation at R3, compared both remote branch tips, inspected the uploaded 2026-12-13 temporal-session transcript, and recovered prior project discussions plus the Brewer and OpenAI planning documents. Prior independent reviews of R2/R3 examined actual commit diffs, fixtures, logs and commands. They did **not** independently execute the binaries or recompute every evidence hash. The initial handover itself performs no tests. Local-only artifacts and pending work cannot be verified via a remote Git comparison. A Git SHA identifies source bytes, not semantic truth, runtime equivalence or independent authentication.

Use links relative to this file for committed documents; local-only references below are deliberately labeled. Repository documentation may contain older historical STOP statements. For example, the E1 master explicitly places its 2026-12-11 final acceptance above earlier unqualified status sections; the subsequent E2 authorization and acceptance are recorded in the conversation. Do not revive a historical stop as a current prohibition or use later authorization to retroactively validate an earlier failure.

### 1.3 Update discipline

After each meaningful handoff, update the resume card, milestone and decision ledgers, exact revision/evidence pointers, open obligations and next safe action. Keep prior accepted baselines and failed campaigns visible; append dated changes rather than silently rewriting history. Keep bulky source, output logs and fixture details in their owning artifacts. The handover is a compact map, not a second experimental ledger. Never include credentials, raw prompts, private tool payloads or personal process data in a public commit. If a reference is local-only, explicitly preserve its location/availability without claiming a fresh verification.

## 2. Project purpose and operating architecture

Colibri is a native C local inference engine. The upstream design streams MoE experts from disk when needed while keeping the required resident model state in memory; multiple engine families and CPU/GPU backends exist. Our fork work focuses on the Qwen3.6 path, especially running a large MoE effectively on constrained hardware for interactive agents. The objective is not a collection of isolated kernel microbench wins: minimize time to first token (TTFT), preserve useful decode throughput, reuse validated state, observe actual scheduling and memory behavior, and optimize only where qualified evidence shows opportunity.

Primary historical workload: Qwen3.6-35B-A3B GGUF `UD-IQ2_XXS` (40 layers, 30 DeltaNet / 10 full-attention, 256 routed experts, top-8, MoE intermediate 512); dense Qwen3.6-27B and other quants are comparison targets, not interchangeable evidence. The main research host is Apple Silicon M4 with 16 GiB unified memory (4 performance and 6 efficiency CPU cores, 10 GPU cores on the user's machine). OpenMP worker count is not proof of specific core residency. Historical service uses port 8001, OpenAI-compatible gateway `/v1`, `OMP_NUM_THREADS=6`, `COLI_TIMERS=1`, and MTP off for the canonical IQ2 profile; prompt cache, speculative prompt lookup and `KV_SLOTS` differ by experiment. MTP and prompt-lookup speculation are separate mechanisms. A historical observed service configuration is not today's runtime state; inspect it only under the appropriate authorization. Do not overwrite the live binary or alter `canonical.sh` as a restoration shortcut.

Key code: `c/qwen36.c`, `c/ggml_quants.h`, `c/backend_metal.mm`, `c/backend_metal.h`, `c/openai_server.py`, `c/serve_codec.h`, `c/decode_batch.h`, `kv_prefix.h`, `c/tools/serve_observer.py`, `c/c30e_cctv_observer.[ch]`, `c/c30e_cctv_validator.[ch]`. The last two are the standalone CCTV components. They are not currently a production instrumented runtime.

### 2.1 Architectural north star: observation before optimization

The user describes recursive automation as two cooperating layers: execution and an independent observer of execution. The observer itself must be observable and subject to validation. Colibri's CCTV work is a concrete implementation of that principle; Brewer is a parallel agent-orchestration project learning from this engineering practice. Keep the project repositories and assignments separate.

```mermaid
flowchart TD
    A[Architect / intent owner] --> O[Orchestrator / architectural collaborator]
    O --> D[Dependency-aware bounded assignments]
    D --> X[Executor / scoped engineers]
    X --> E[Source and execution evidence]
    X --> S[Bounded self-observation]
    S --> X
    E --> V[Independent observer / validator]
    V -->|Accepted within scope| G[Acceptance gate]
    V -->|Finding or unknown| O
    G --> O
    O <--> H[Persistent handover and continuation ledger]
    X --> H
    V --> H
```

These are logical roles, not a requirement to add services or models. In the runtime domain, CCTV observes CPU/GPU logical work, actual execution and resource conditions as correlated but non-additive dimensions. Validate the observation mechanism before relying on its footage. Establish completeness and critical-path eligibility separately. Only then rank the smallest useful C31 performance experiments. A C-series strategy is an individual computational/organizational lever; the proposed Cx concept would coordinate interacting strategies, not an approved autotuner or automatic scheduler implementation.

### 2.2 The inspector analogy: future trust boundary

The architect explicitly clarified: an inspector must be allowed to inspect the kitchen if authenticated as `VALIDATOR`; the inspected subsystem cannot arbitrarily deny authorized inspection just because the evidence is inconvenient. The offline validator currently consumes copied evidence, not live data, and has no auth implementation. A future authenticated, read-only role must provide independently executable, bounded, lifecycle-safe inspection, explicit availability/discrepancy reporting and auditability. Deny unauthorized access, protect secrets, and never treat a legitimately unsafe or unavailable inspection as zero activity. Authentication does not entitle an unbounded or destructive observer. Do not implement this interface in E2.2e or E2.2f unless separately authorized; the earlier local plan amendment was documentation only.

## 3. Engineering orchestration protocol (standing)

Adapted from the established Brewer continuity mechanism; original model labels are working aliases, not universal model capability rankings.

| Role / tier | Working labels | Routing guidance |
|---|---|---|
| Project architect | Shilajit | Owns intent, constraints, risk/scope approval, final project direction and user-authorized operational decisions |
| Architectural collaborator / independent reviewer | ChatGPT in this workflow | Read actual artifacts, plan bounded work, challenge claims, issue scoped prompts, decide scoped acceptance with user authority; do not assume executor report is proof |
| P1 | Hy | Difficult research, architecture, complex correctness and development (E2.2c/d/e-level work) |
| P2 | Terra / Sol / Astra / Copilot | Focused implementation, fixes, qualification, or independent review by a different execution boundary; e.g. E2.2d-R1–R3 corrections |
| P3 | Muse (High) | Small well-bounded tasks with concrete tests |
| Experimental | Nemotron if appropriate | Capability evaluation on bounded low-risk work before higher-risk autonomy |

Route by demonstrated capability, task complexity, actual availability, cost/quota and risk. Do not use expensive P1 resources for a straightforward P2 fix; do not route a complex correctness problem to a weaker model simply for speed. Keep the current engineer when it can finish; if a quota interruption occurs (our informal `OutOfGasException`), a replacement resumes from the recorded checkpoint. Do not presume a model label maps to a fixed provider/model ID.

### 3.1 Execution lifecycle

1. Understand the intent and actual outcome; read source and accepted contracts, not only chat summaries. Identify assumptions, constraints, risk and success criteria.
2. Classify the task. Simple: bounded intervention and concrete verification. Complex: dependency graph, scope, separate research/design/implementation/qualification as needed.
3. Parallelize genuinely independent investigations only. If A can change B's design, implementation, test oracle or interpretation, A must settle first. Different files and different engineers do not prove independence. Prefer read-only parallel exploration of schema, implementation and fixture harness; consolidate before mutation.
4. Document semantic decisions before code when changing contracts. Preserve accepted behavior. Make the smallest sufficient correction, not a speculative redesign.
5. Execute within the authorized file/action/resource envelope. Run fresh preflight, bounded builds/fixtures; observe failures; preserve exact output. Stop at first mandatory failure in controlled campaigns, no unsanctioned retry or repair.
6. Self-review and independent review are distinct. Challenge apparent successes, not only failures. Produce counterexamples against the unchanged baseline before correcting demonstrated defects. Test the actual classification, finding basis/severity and dimension state, not just API success or a green count.
7. Qualify against exact source/executable identity. Record version, commands, environment, timeouts, complete outputs, status, hashes, scope, failure and limitations. A previously accepted result can be reused only after demonstrating applicability of its source/binary/profile/evidence; keep original verdict and derived revalidation separate.
8. Accept or reject only within tested scope. A fixture pass is not proof of full correctness. An execution success can still be evidence-invalid. Advance dependent tasks only after their prerequisite gate is closed; do not manufacture independent approvals for internal checkpoints.
9. Persist a checkpoint and next action after each bounded segment. Do not restart research merely because context changed. Preserve unresolved obligations and negative evidence. If interrupted, maintain the fail-closed state; do not publish a half-finished interface as accepted.

### 3.2 Assignment and completion record templates

Routing information must appear before and outside the copyable prompt:

```text
Assigned engineer: <name / working label>
Resource tier: P1 | P2 | P3 | experimental
Type of work: <primary label> [ + secondary label ]
```

Prompt body: assignment ID, exact accepted baseline and working branch, objective, required source reads, dependency gate, allowed files/actions, invariants/non-goals, resource budget, semantic/test obligations, evidence package, commit policy, precise stop point. Explicitly state whether work is a development checkpoint or independent qualification. Never ask the executor to silently advance a dependent phase.

Completion ledger: assignment ID; actual engineer; base/HEAD/branch and working-tree state; modified files; semantic decisions and sources; attempted actions, command/status/evidence; tests and their assertion scope; failed attempts; resource usage; remaining defects/obligations; unchanged protected files; next safe entry point; whether commit/push occurred and whether it was authorized; what is independently accepted vs executor-reported. An interruption must leave a resume entry point, not merely a narrative.

### 3.3 Resource, evidence and operational discipline

- The 16 GiB host also serves normal user/Brewer work; never start two large model instances. Re-check host memory/free/swap activity, pressure, disk, compiler, limits, existing processes and ownership before approved work. Existing inactive swap allocation alone is not identical to ongoing pressure; use the phase-specific approved stop thresholds and actual measurements, not an invented universal threshold.
- Use bounded independent fixtures and isolated side binaries/cache/evidence first. Never stop/start live services, download models, change credentials, run long benchmarks or modify launchers without explicit authorization. Preserve and verify original process/binary/config/observer before and after authorized maintenance. No broad cleanup, reset, stash, clean or destructive Git actions on a dirty workspace. Do not touch unrelated modifications or artifacts.
- Source identity, executable identity, effective configuration and actual observed execution are distinct. Requested Metal does not prove Metal execution; positive dispatch/completion/consumption and fallback evidence are required. No silent CPU fallback may count as a Metal result.
- Preserve failure logs, exact commands, timeouts, exit statuses, preflight, source and executable SHA-256, manifest checks and original evidence files. Check manifest files actually exist and are tracked when intended; gitignored logs once caused evidence omissions. Shell quoting failures are harness errors, not a production defect or qualification result. Avoid overwriting negative evidence with later successes.
- Normal and fail-fast ASan+UBSan with `-fno-sanitize-recover=all`, `ASAN_OPTIONS=halt_on_error=1`, `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1` are current standalone-validator expectations. Preserve any stronger approved settings. Leak detection is not qualified on the demonstrated Apple sanitizer runtime. TSan is separately scoped (recorder E2.1), not implied by validator ASan/UBSan. A test timeout, sanitizer issue, unexpected tool failure or mandatory gate failure is a recorded stop, not an invitation to run until green.
- Keep privacy minimized: random run/request identities, safe fixed labels, counts and qualified telemetry, not raw prompts, URLs, secrets, request bodies, model paths or unsalted text hashes in production evidence. Private historical diagnostic artifacts remain private; do not promote them into public output.

## 4. Development history before CCTV (C-series)

Primary history: [TTFT/prefill/throughput phased plan](../experiments/DEV_PHASED_PLAN_TTFT_AND_THROUGHPUT.md) at `ca54aed1`, initially inspected `bc4b92509b214687423294a1ee320d3933faa018`; [earlier 10–15 tok/s plan](../experiments/DEV_PLAN_10TO15_TOKS.md) (referenced by the phased plan). Detailed workloads, drivers and verdicts are indexed there, under `researchLogs/logs/colibri-c12-workloads/` (moved from the historical `logs/logs/...`; do not use stale path). This section is historical evidence and design direction, not a fresh runtime certification of every feature on today's branch.

| ID | Historical decision / result | Scope and follow-up |
|---|---|---|
| C1–C11 | Earlier CPU/quant/cache optimization programme; C3 mmap streaming with read-ahead/discard; C8 Metal investigation; C11 fused ARM IQ2/IQ3 reduced recorded MoE block from ~42.7 to ~28.4 ms, plain decode ~14.43–14.59 tok/s on tested workload | Full early C-series inventory is delegated to original phased plans; do not invent per-phase verdicts or missing source bindings. MTP then slower than non-MTP on tested path. |
| C12 | Stage timing instrumentation, cold/reuse workload matrix; long-context prefill superlinear, attention major long-context cost | 1K/4K/12K/32K/64K pilot not interchangeable with later optimized baseline. Prefill drifts up to ~30%; paired/interleaved comparison essential. Client first-output vs engine TTFT separate. |
| C13 | Exact prefix/state reuse and snapshot retention qualified for tested cases; disk restore, live reuse, divergence/reset/truncation, cross-process equality, bounded cache pruning, multiplexed live reuse | `COLI_PROMPT_CACHE_GB`; old single-slot disk restriction superseded by C20 CPU result. Windows cross-build is not Windows runtime validation. No silent KV rewind. |
| C14 | `Q36_HYBRID_GB` RAM copies + mmap cold experts, default OFF. Pressure experiment null/noise limited; 0/2 GB under 5 GB co-tenant hog, 4 arms × 2, identical shas | No demonstrated steady-state TTFT win; decode variation ±40–95% across turns. Do not adopt by default. Checkpoint `779bcc2257d5bc4ae0e67c721e1843b918567b8a`. |
| C15 | Row-blocked attention bit-exact but ~7.5% slower; rejected as default. Accelerate SGEMM prefill path adopted by user 2026-11-15, `Q36_ATTN_SGEMM=0` scalar rollback | 12K attention −76.8%, TTFT −34.7% in initial A/B; 16K/24K attention −79–82%, TTFT −37–48% in adoption sweep. Approved numerical tolerance is not universal bit identity: agent replay and some prompt shapes can change argmax, each build deterministic. This is prefill, not S=1 decode. |
| C16/C21 | Q4_K_M / UD-IQ3_XXS quality/perf comparisons; generic decode path caused slower decode; IQ3/Q4 individually corrected a Fibonacci example | Single examples did not establish overall quality dominance; C23 tri-container evaluation superseded default selection. |
| C17 | Dense 27B and Metal exploration | Separate model/workload; not proof of 35B MoE benefit. CPU vs Metal correctness and support require explicit checks. |
| C18 | Decode-once ARM grid dots adopted default ON. `Q36_EXPERT_DEC1=0` rollback | 12/12 output hashes identical; MoE −33–49% (12K ~44.1% mean reduction), 12K TTFT −13.7/−24.0% (~19% mean), decode within drift. Gate was ≥20% MoE improvement; real-model A/B met it. |
| C19 | C18 Optima producer/consumer workforce idea parked behind C15, ~0.1% lever in relevant prefill work | Not adopted; do not prioritize without a new measured opportunity. |
| C20 | CPU disk prompt cache for `KV_SLOTS=2` adopted; `q36_pcache_ok()` lifts old mux restriction on CPU | 0.21–0.50 s disk restore vs ~100–110 s cold, matched outputs, no cross-slot contamination, corrupted payload falls back cold, ~12.9–13 tok/s aggregate restored decode; device chains remain gated. |
| C22 | Fused S=1 IQ2_S/IQ3_S candidate and kernel programme | Consult C22 detailed phased-plan entry for precise disposition and scope, not a new authorization. |
| C23/C24 | Graded evaluation set and fused S=1 Q4_K/Q5_K, `Q36_EXPERT_FUSE` default ON. User closed container decision 2026-11-18: IQ2_XXS | Tri-batch 21/25 each × three quants × two rounds, same-session decode ~10.3/8.9/6.6 tok/s, short TTFT 1/1.4/2.1×, disk 11.8/14.1/22.7 GB. Quality score did not separate tested quants. Do not claim universal equality. |
| C25 | MTP negative on IQ2: 11.28 off vs 9.70 on tok/s (~14% slower), despite 92.4% acceptance / 1.92 tokens per forward; keep off. DeltaNet prefill stage profile complete | 10,924-token cold, total 344.2 s; DeltaNet 102.3 s (29.7%): input projections 56.0, conv 10.7, recurrence+norm 16.0, output 19.6 s. Projection candidate only, no kernel change. |
| C26 | IQ2 profile + microbench, no new kernel justified | Cold ~10.9K TTFT 358–361 s; decode 7.34 tok/s at ~10.95K; MoE floor, rising attention. Prefill expert matmul 85.7% of MoE in diagnostic. Existing dispatch S=1 fused, S≥4 decode-once wins vs always fused; Q3_K/Q2_K only in disabled MTP head for inspected containers. No ordinary-path Q3_K optimization. |
| C27 | Accelerate SGEMV decode attention gate negative at long context; per-token widening and persistent fp32 mirror rejected | Parallel outer SGEMV recheck: 12K/24K/49K 0.99/1.13/0.75× (VECLIB=1), short 4K win insufficient. Mirror expensive and slower in tested long regime. |
| C28 | Handwritten NEON fp16 KV dot/AXPY bit-exact, negative long-context performance | 0.96/0.87/0.93× at 12K/24K/49K; compiler already emits vector instructions. Keep baseline. |
| C29 | GQA locality tile-2 microbench exact, serving A/B inconclusive | 1.01/1.06/1.13× at 12K/24K/49K microbench; 21.8K serving arms drifted thermally/systemically, exact shas but no performance verdict. `Q36_ATTN_GQA_TILE=2` opt-in only; default OFF. |
| C30a | Worker topology baseline auto / 6 / 4 / 5 OMP descriptive only | One valid ordered arm per setting: prefill 282.416/227.987/278.019/261.752 s; decode 11.348/11.882/11.217/11.167 tok/s. Two invalid attempts retained (shared disk snapshot, repeat not live reuse); no change to canonical OMP=6. |
| C30b | Opt-in request-scoped `Q36_EXEC_PROFILE=1`, per-region wall/team/workers/body/unassigned capacity | Reverse-order rows without `exec_*` are not C30b evidence; no claim of causal stall or utilization from unassigned capacity. C30d later fixes coverage. |
| C30c | Source-derived task/dependency map (investigation only), 70 independent-task catalogue entries referenced by C30d | Separates mathematically mandatory/data/shared-resource/implementation/barrier dependencies; verify width 1–6, timer attribution gaps, mmap expert holds not physical residency. Root cause of absent MoE hook refined by C30d. |
| C30d | Instrumentation / accounting corrected and runtime-qualified in historical r2 scope | See §5. No scheduler, allocation, kernel or numerical change. |
| C30e | Unified CPU + Metal CCTV; observation architecture and E1 capability qualification before production installation | Current workstream, see §§6–10. |
| C31 | Evidence-driven optimization after qualified footage and analysis | Not authorized. No worker/scheduler/fusion/device redesign now. |

### 4.1 Exact early C18 bindings and evidence entry points

- `af017361f7a9909ec46d112bd1115e8906ba8695` implementation, opt-in initially; `6c296e8dbee4ba71e317ef848ff2bd87e9639818` interleaved A/B scaffolding; `659523acc6b32211e34092a4012f116258b03763` verdict PASS and default adoption. All three commit identities and summaries inspected during handover.
- `researchLogs/logs/colibri-c12-workloads/phaseC18_ab_verdict.txt`, `phaseC18_ab_{base,dec1}_r{1,2}.jsonl` and A/B driver/summary/launcher are detailed evidence, not copied here.
- Useful later evidence names in the same directory: `phaseC14_pressure_verdict.txt`, `phaseC23_tri_batch_verdict.txt`, `phaseC23_eval_*.jsonl`, `phaseC25_mtp_probe_verdict.txt`, `phaseC25_dn_profile_verdict.txt`, `phaseC26_iq2_profile_verdict.txt`, `phaseC26_iq2_moe_profile_verdict.txt`, `phaseC26_iq2_microbench_verdict.txt`, `phaseC26_q3k_scope_audit.txt`, `phaseC27_decode_attention_gate_verdict.txt`, `phaseC28_neon_decode_attention_gate_verdict.txt`, `phaseC29_gqa_decode_attention_verdict.txt`, `phaseC29_gqa_ab.jsonl`, `phaseC30_worker_topology_verdict.txt`, `phaseC30r3_worker_topology_status.json`. These are indexed by the inspected phased plan; not individually hash-verified in this handover.
- [Real-agent observer](../experiments/REAL_AGENT_SERVING_OBSERVER.md), [execution architecture audit](../experiments/QWEN36_EXECUTION_ARCHITECTURE_AUDIT.md), [C30c task/dependency map](../experiments/C30C_TASK_DEPENDENCY_MAP.md), [C-series interaction feasibility](../experiments/C_SERIES_INTERACTION_EXPERIMENT_FEASIBILITY.md), [C30d independent task catalogue](../experiments/C30D_INDEPENDENT_TASK_CATALOGUE.md) are referenced by the phased plan; consult source at exact revision before using their detail.

## 5. C30d: the qualified aggregate observation baseline

Authority: [C30D_BASELINE_AND_QUALIFICATION.md](../experiments/C30D_BASELINE_AND_QUALIFICATION.md). Frozen checkpoint `8ac2b3c5125ecf236208904258ba9d7f5e9dd2b7`. Pre-edit baseline HEAD `4d8416f4`; original service and baseline raw evidence must be preserved.

| Binding | Exact reference |
|---|---|
| Production binary baseline SHA-256 | `be461e0dd59d530870e62095a35e6560e9aa71b982adc9a6e05bacd024792b91` |
| r2 scratch side binary `c/qwen36.c30d` SHA-256 | `f98b16a1c8cf10e67991c728f4cfab4e4942cf63947f53f00dabb129e8903c26` |
| r2 `c/qwen36.c` SHA-256 | `d16224b3d8f7c0c846c7993f67450ed400a3314c4ddb653adf514d330b462370` |
| r2 `c/ggml_quants.h` SHA-256 | `0359b3380af82a823e0995f57f24941df9c10d3956276c1df4b08abe87ce0097` |
| Baseline | `researchLogs/logs/c30d-baseline-20261201T065800Z/` |
| Historical r1 | `researchLogs/logs/c30d-runtime-20261202/` |
| Qualified r2 | `researchLogs/logs/c30d-runtime-r2-20261202/` |
| Offline/runtime gate | `researchLogs/logs/colibri-c12-workloads/c30d_preflight.py` |

C30c's include-order explanation alone was incomplete: `GQ_F8_ON` is an x86 AVX2/FMA/F16C branch absent on arm64; the include order is a second latent defect. Fix declarations/define before `st.h`; time actual generic `gq_matmul_act` / `gq_matmul2_act` row loops only when a MoE caller selects a region. The hooked and plain loops call the same row kernel. Dense matmul must not be mislabeled as MoE.

The 19-region ledger splits prompt prefill, ordinary decode and speculative verify by actual `q36_prefill_active()` context, not row width. Whole MoE envelopes and hold/load/inner/down subsets must never be added together. Accelerate SGEMM is observable only at the engine call boundary (`team=1`, `workers=0`, `body=0`, `capacity=wall`), not an invented internal thread topology. Summed worker body time can exceed wall time. Unassigned capacity is a noncausal residual, not measured lost work or a scheduler bottleneck. Speculative verify must not be added to prompt prefill ratios (r1's ~188% was a phase attribution error).

Historical r2 verdict (2026-12-02): 42 offline + 15 runtime = 57 checks PASS, 6 OFF/ON outputs identical, mandatory regions/relations and no over-account, original service restored; six short probes are not representative long-agent performance or new Metal/OMP=1 qualification. No scheduling/worker/kernel/numerical changes. E1 separately established only its stated applicability and diagnostic runtime scope. Do not rerun C30d or pool r1/r2 data without authorization.

## 6. C30e E0/E1: why capability qualification preceded CCTV installation

Primary authority: [CPU + Metal execution surveillance master](../experiments/C30E_CPU_METAL_EXECUTION_SURVEILLANCE.md), [preinstallation observer contract](../experiments/C30E_PREINSTALLATION_OBSERVER_CONTRACT.md), [E1 final consolidated acceptance ledger](../experiments/C30E_E1_FINAL_ACCEPTANCE_PROPOSAL.md). Read the latest disposition at the top of the master/ledger; the extensive older content documents how we got there, not open authorization.

- E0 investigated actual Metal support and call sites. Target ordinary IQ2 gate/up eligible on layers 0–38; heterogeneous CPU down; previously frozen production/C30d binaries `METAL=0`. Requested backend not proof of actual execution. Placement review accepted a source-bound CCTV design, not arbitrary backend capability expansion.
- D1–D4 safety, registration/ownership, dispatch→terminal→publication→consumption, once-only release, owner/mapping lifetime, fail-closed fallback and approved numerical/reference policy preserved. Ordinary pinned CPU and Metal-requested execution qualified separately. Optional fusion, GPU down/KV, qpack/alternate families, dynamic backend alternation, controlled Metal speculation, untested real-driver Error and broader orchestration remain deferred/unqualified. Do not weaken normal speculation safety gates. Actual driver Error is **UNTESTED, FAIL CLOSED ON OBSERVATION**, not a mandatory repeat experiment for this ordinary profile.
- Numerical policy: named integer max_norm ≤1e-5, f32 ≤0.01, batch-one identity and sole approved 256×1 exception where the original ledger applies. These local oracle bounds are not a fitted full-model tolerance. Preserve exact repeat/state evidence; cross-engine differences remain diagnostic; observed 2/30 cross-backend differing top choices reject strict universal interchangeability. No invented full-graph proof or automatic same-token policy.

### 6.1 E1 chronological decision and evidence ledger

| Campaign / checkpoint | Disposition and evidence |
|---|---|
| v4 target campaign | First arm monitor failure, stopped; retained original invalid campaign. Later process absence or v5 success does not repair v4. |
| v5, 2026-12-08 | 12 valid sequential CPU/Metal arms (ends 8/9/37, two repeats per cell), six exact within-backend repeat pairs; structural capture and effective execution accepted, no full mathematical correctness claim. Private `target-matrix-20261208-v5/campaign-reconciliation.json`, SHA-256 `505e85fc2bf1003629b7c071ea14d546f912619767fdf3dab908b7f2ee574c4d`. |
| P2 | Eight accepted entries: two explicitly revalidated CPU imports + six clean-host launches; S=64 gathered prefill and cold end192; four exact repeat pairs. With v5, 20 captures/10 repeat pairs. Closed; no repetition authorized. |
| R1a/R1b | Two model-free fixtures, independently scoped; DeltaNet recurrence, KV addressing/growth/stride, exact cache restore and corruption fail-closed; combined terminal fixture (dense 1/0, second-GEMV 2/1, later-chunk 130/128, standalone-GEMM 0/0 CPU/discarded counts), once-only release. Reported source checkpoints `5c091a69`, `fc2dfb63` on `4cb523ed` (prior conversation; full SHA not retrieved). |
| R3b | Production egress privacy qualification: v1 harness failure preserved, v2 valid, v3 review correction pass; fd secret channel, reject argv keys, fixed allowlisted fields/diagnostics, no raw payload leakage. Scope limited to tested egress boundaries. |
| R2/R3a original ten-spec run | Stopped at arm 0 CPU `cold_off`, `cold_prefill_accounting_missing`; CPU applicability issue, Metal gates unchanged. |
| R2/R3a recovery | Retained/revalidated arm 0; stopped at arm 1 CPU `cold_on_1`, missing mandatory `pre_moe` with verify regions present. Diagnostic driver lacked actual production prefill timing context. `c3b64947676437c264400b449f4c62c37043af41` recovery binding; fix `1c8a54445895aa115d2139777e4b68899c6b9b93` establishes/clears `g_q36_prefill_timing` around actual cold `step()`; `9191f604764c81d1eecc54c6f2ce3449e8e13582` refreshes readiness binding. |
| V3 execution | Stopped at Metal arm 6 `mode_region_call_relations` (3496 inner hooks vs 6798 expected). Six valid arms + 16 equal CPU comparisons. The missing 3302 = 2137 gathered + 1165 single-row verified bypassed hooks; 3496 + 3302 = 2×3399. Corrected Python validator using positive mixed-execution telemetry, not relaxed CPU/Metal gates. Preserve original arm-6 failure; separately bound revalidation only. |
| V3 recovery controls | `C30E_E1_R2R3A_V3_RECOVERY_CONTROL_05672D1B.json`: authorized control failed before tests because redundant `-f` rejected; 89 files preserved, no behavioral result. `..._75A23BE1.json`: separate authorization, 4 tests pass; seven retained arms revalidate, 19 due comparisons settled, ordinal 7 admission proven in disposable ledger; no target launch. |
| Final V3 recovery | Seven retained arms + only three new Metal launches (cold-on-2, two warm hits); 10 valid arms, 32 equal comparisons; milestones 19→23→26→32, warm readers restored own backend's cold-on-1 object. `5a8695c299e666a30cfa4d44603e8b39eeb6c8f6` finalization. |
| Historical lifecycle source investigation | `5e166d77` → `1c511eb6` → `8ae111e2` for `c/backend_metal.mm`, `.h`, `c/tests/test_iq2_xxs_metal.c`; eight properties resolved to verified dispositions with exact artifact scope. Distinguish freshly verified vs recorded-only hashes. |
| Final E1, 2026-12-11 | **QUALIFIED WITHIN APPROVED ORDINARY PINNED CPU/METAL OBSERVATION PROFILE**, independent architectural acceptance. No remaining mandatory ordinary-profile execution; no repeats. E2 eligible for separately authorized implementation (subsequently authorized). Frozen branch `ca54aed12a9556d479917631c3cee006e0852ce8`. |

### 6.2 E1 evidence index and non-claims

The acceptance ledger links exact per-arm paths, artifact hashes and the eight-row matrix. Use these instead of duplicating the entire campaign:

- [P2 clean-host record](../experiments/C30E_E1_CLEANHOST_20261210.md), [offline closure review](../experiments/C30E_E1_OFFLINE_CLOSURE_REVIEW_20261210.md), [finite closure proposal](../experiments/C30E_E1_REMAINING_CLOSURE_PROPOSAL_20261210.md), `C30E_E1_OFFLINE_CLOSURE_20261210.json`.
- `docs/experiments/C30E_E1_R1_20261210.json`, `C30E_E1_R3B_20261210.json`, `C30E_E1_R2R3A_READINESS_20261210.json`, `..._READINESS_V2_20261210.json`, `..._RESULTS_20261210.json`, `..._RECOVERY_PROPOSAL_20261210.json`, `..._RECOVERY_RESULTS_20261210.json`, `..._PHASE_FIX_20261210.json`, `..._READINESS_V3_20261210.json`, `..._V3_HARNESS_FIXES_20261210.json`, `..._V3_RESULTS_20261210.json`, `..._MIXED_HOOK_ANALYSIS_20261210.json`, the two V3 recovery control JSONs named above, and [final V3 recovery binding](../experiments/C30E_E1_R2R3A_V3_RECOVERY_RESULTS_20261210.json). All abbreviated names in this list expand with prefix `C30E_E1_R2R3A` in `docs/experiments/`.
- [Historical lifecycle investigation](../experiments/C30E_E1_HISTORICAL_LIFECYCLE_INVESTIGATION.md). Some historical hashes are recorded only; do not claim fresh artifact verification of them.
- Master records final recovery ledger SHA-256 `6e4279c3f9e43ebc54f5343aa6f09459ccac11de5a8f2488f8f69936f5ba9547` and final comparison report SHA-256 `286b1f1297c2a154f9f87752128a5df93e61835a6e01140b7a1f960313ae4670`. Mixed-qual-v2 hash `36969bccb39f5ac3da9ac2b878c86349907acddd22a581dc9c5e13d8970dfe48` is not the earlier V3 harness hash `d1b1e5143f31c99f6439128af3b5485ad3386474ee2a6ef42a14db3dd6804a73`.

E1 establishes the tested structural completeness, native selected-operation oracles, repeatability, scoped cold/warm continuation (64-token restore, ends 65/66), ordinary D1–D4 execution and scoped privacy/accounting. It does not establish all intermediate transitions, a complete mathematical state/logit oracle, universal numerical equivalence, upper-context runtime, speculative transactions, real driver faults, generic multi-worker C30d runtime certification in Metal, or all model families. No new 57/57 claim from OMP=1 diagnostics. Retain limitations even after acceptance. E1's scope is not evidence of production CCTV correctness.

## 7. E2: standalone observer and validator acceptance history

E2 was separately authorized following E1 closure. Development moved to `feature-C30E-CCTV` to protect the frozen IQ2 branch. The staged offline work deliberately separates the recorder, independent validator, production camera placement, export and live qualification. No production camera implementation exists by virtue of the standalone validator passing its fixtures.

### 7.1 Accepted baseline ledger

| Stage | Revision / evidence binding | Status and quantitative result |
|---|---|---|
| E2.1 standalone recorder | `e817e3c5fde0283fa7d975d6894486ae51fe31cd`; [targeted in-flight qualification](../experiments/C30E_E2_1_INFLIGHT_GUARD_QUALIFICATION.md) | Independently accepted in subsequent conversation; fixture 32 targeted normal/ASan+UBSan/TSan each one combined PASS, three selected schedules. Earlier phases remain bound to earlier revisions. |
| E2.2a semantic contract | `C30E_E2_2A_SEMANTIC_CONTRACT.md` (local-only at R3), subsequent accepted validator source incorporates contract | Accepted architectural scope; exact standalone document revision not verified remotely. |
| E2.2b identity/sequence/loss initial | `54b310bf` (recorded abbreviated SHA); [initial design](../experiments/C30E_E2_2B_IDENTITY_SEQUENCE_LOSS.md) | 26 retained initial fixture obligations; initial version superseded by R1/R2 corrections. |
| E2.2b-R1 | `3ebf3a1a542c63b517291359b9d4fba61da8de55`; [hardening record](../experiments/C30E_E2_2B_R1_VALIDATOR_HARDENING.md) | 52/52 normal/sanitized, scoped intermediate. Earlier tip `9bb6a6123f74c70b1f2291def5fc30d3cf56dd87`. |
| E2.2b-R2 | `43847d0afeb16722ef33a68bbcf770c5249f4999`; evidence tip `456c48c9b12df1c32ebbe2ab442f8fe0d9a7a759`; [evidence integrity record](../experiments/C30E_E2_2B_R2_EVIDENCE_INTEGRITY.md) | Accepted; 59/59 normal and fail-fast sanitizer, both manifest drivers PASS. |
| E2.2c relationship graph | [design record](../experiments/C30E_E2_2C_RELATIONSHIP_GRAPH_VALIDATOR.md); R1 source `e3e41f2ecab4b64d2925b8e31d92bfdfd58dd1fd`, R1 evidence HEAD `309b6a6f7c3e35d74f6bbdf28d4b6f613ce927e9`; [R1 qualification](../experiments/C30E_E2_2C_R1_QUALIFICATION.md) | Intermediate 89 retained obligations; evidence-grade closure required. |
| E2.2c-R2 | `97a4ef6e72fc73fbfec101b857b52c5f048e49f8`; evidence HEAD `6c85b2576a17584375154af48d5ca8b008b9ad0d`; [R2 qualification](../experiments/C30E_E2_2C_R2_QUALIFICATION.md) | **Accepted**, 92/92 normal/fail-fast sanitizer, 49.0625 MiB, six protected files unchanged. Contract/profile/provenance v4/v4/v3. |
| E2.2d temporal implementation | `ad3f392d12c24280bfd94d85c939cd0d43932d33`; evidence HEAD `4cbf8b50365efaffc1589a60fcb5c34b9e865457`; [design](../experiments/C30E_E2_2D_TEMPORAL_EVIDENCE_VALIDATOR.md), [qualification](../experiments/C30E_E2_2D_QUALIFICATION.md) | 108/108 normal/fail-fast sanitizer, 56.0625 MiB; review identified semantic defects; not accepted as final temporal baseline. v5/v5/v4 (qualification and design records; inspect source at pinned commit). |
| E2.2d-R1 | `5a1eabc16252e6b9d19282854537e462faf04968`; [R1 corrections](../experiments/C30E_E2_2D_R1_TEMPORAL_CORRECTIONS.md) | 112/112 normal/fail-fast sanitizer, 60.0625 MiB; accepted architectural corrections, F01/F02 residuals required closure. Contract/profile/provenance v6/v5/v5. |
| E2.2d-R2 | `22f35e194331c2cf2d8d6790ecc6d0b3db775d4d`; [R2 qualification](../experiments/C30E_E2_2D_R2_TEMPORAL_QUALIFICATION.md) | 114/114 both suites; F01/F02 substantially fixed; independent review found F03 inferred singleton authority bypass. Not final acceptance. |
| E2.2d-R3 | `4266c15a8053ab32d1079c2f8f764534edd2cd5f`; [R3 qualification](../experiments/C30E_E2_2D_R3_TEMPORAL_QUALIFICATION.md) | **Accepted scoped temporal closure**, 115/115 both suites, manifest PASS, 60.0625 MiB. Baseline F03 reproduced. Last accepted branch tip. |
| E2.2e M1/M2/M3 | Uncommitted working tree based on R3; continuation ledger | M1/M2 development checkpoints reported, M3 assigned. No accepted E2.2e revision yet. See §9. |
| E2.2f and later | No accepted execution/revision | Pending, gated on E2.2e independent acceptance. |

E2.1 targeted evidence (recorded local-only host directory): `/Users/creemac/Documents/C30E_evidence/inflight_e817e3c5__tob5upy/`, 25-entry `manifest.json` SHA-256 `d289c7fea798dd05136008f365398303d8b5f9373a302138925124a8cfe8b702`. The A schedule pauses real in-flight retired-ring reserve and observes shutdown drain; B holds reserve through bounded drain, actual BUSY/ACTIVE restoration then exact accounting; original schedule refuses outstanding reservation and later collects exact `(pid,0,4100)`, `(pid,1,4101)`. These are selected schedules, not universal concurrency proof. E2.1 earlier first/B2/C manifests with 30/22/48 entries remain separate.

E2.2b local evidence: `e22b_r1_3ebf3a1a_normal_san` (16-file manifest `76935088a2fe29e1bddfdf80a472f37a3800c2c87a17803e8eaa2ae247891a74`), `e22b_r2_43847d0a_normal_san` (60-file manifest `bd7270c7a9605a192feee6397658d5d82083c9b1a2bf621f5e9b22e8d145119a`), both under `/Users/creemac/Documents/C30E_evidence/`; intermediate `e22b_r2_5f19d473_normal_san` remains historical. Do not infer these directories are accessible from a fresh remote session.

Committed evidence directories under `docs/experiments/`: `C30E_E2_2C_R1_EVIDENCE/`, `C30E_E2_2C_R2_EVIDENCE/`, `C30E_E2_2D_EVIDENCE/`, `C30E_E2_2D_R1_EVIDENCE/`, `C30E_E2_2D_R2_EVIDENCE/`, [C30E_E2_2D_R3_EVIDENCE/](../experiments/C30E_E2_2D_R3_EVIDENCE/). Use their `SHA256SUMS`, source/executable bindings, commands, preflight, statuses and full output. E2.2d initial evidence manifest SHA-256 `9cd86f3f418b92393640b26ec795dd9762bb8cb5e109ae98911a9649046a796f`. Initial zsh build-batch invocation error and R1 sanitizer leak-option failure (exit 134) are retained; neither is a successful qualification. The successful sanitizer run excludes unsupported leak detection.

### 7.2 Accepted design invariants: recorder and base validator

The observer (`c/c30e_cctv_observer.[ch]`) is separate from the offline validator (`c/c30e_cctv_validator.[ch]`). `tests/test_c30e_cctv_validator.c` is the main fixture driver; `tests/test_c30e_cctv_validator_manifest.c` links both to obtain and validate a copied manifest after recorder shutdown, not to create a live dependency. The recorder's schema is v1 and its accepted files are protected. The validator consumes caller-owned immutable copied evidence with explicit lengths, versions, run/source binding, and caller-owned diagnostic output. It makes no recorder calls and performs no authentication or independent live corroboration.

- Event identity `(run_id, producer_id, producer_sequence)`; task identity `(run_id, task_id)` for nonzero task IDs. Producer is provenance, not task identity. Run/request/forward attributes and context are validated separately. A missing registration record is not proof of registered or unregistered activity.
- Safe bounded `memcpy` into aligned local event structs; reject unsupported family even if mask permits it, truncated or inconsistent size/schema/run; compare named semantic payload fields, not C padding or unused bytes. Duplicates are not two unique valid records; unresolved wrap makes apparent repeated identity ambiguous. A slot occupied in an index is not automatically an authoritative admitted record.
- Recorder ring capacity and byte budget constrain simultaneous storage, not cumulative footage. Aggregate capacity is `registry_slots * ring_capacity` with checked arithmetic; per-ring maximum is not aggregate maximum. `byte_budget` is configured, not a universal hard byte maximum. Bound cumulative input by validator limits.
- `aggregate_count_trusted` refers to `stats.accepted`; aggregate ≤ 2^32 can support a conservative per-producer nonwrap bound, above it does not prove wrap. Explicit scoped nonwrap assertion is separate. A profile wrap policy alone is not evidence. Publication-order assertion and identity are separate. Do not infer exact loss causes from sequence gaps.
- Missing vs explicitly empty independent expectations are distinct. Empty declared complete set must detect unexpected actual identities. Contradictory empty/nonempty declarations fail closed. Requirement flags cannot remove mandatory evidence. Drop/loss categories, epoch evidence and exact counts remain distinct; nonzero snapshot or header epoch prevents loss qualification under accepted R2 semantics.
- `record_valid[]` is the accepted record-admission boundary for graph/temporal consumers. Later passes cannot re-admit malformed/rejected/conflicting/ambiguous records. In E2.2e review specifically check whether original indexed records lose authority after later conflicts. M2's reported expectation guard needs source-level review, not automatic acceptance.
- API status (`C30E_V_OK`, `BAD_ARGUMENT`, `LIMIT`, `UNSUPPORTED`, `INTERNAL`) is not evidence classification. `dimensions_evaluated` reports completed checks; `dimensions_interrupted` records work cut short; `unqualified_dimensions` reports conclusions not established; `implemented_dimensions_valid` requires completed qualified implemented checks, not overall completeness. Classifications: `INVALID`, `DESCRIPTIVE_INCOMPLETE`, `INDETERMINATE`, `COMPLETE_FOR_PROFILE`. At R3 completeness is always unqualified because conservation is not implemented. At E2.2e only a positive predicate may license it; no initialization/default or missing-findings shortcut.

### 7.3 Relationship evidence decisions (E2.2c-R2)

Direct, inferred and unavailable evidence are distinct. Only a direct structurally admitted TASK event establishes an authoritative task definition. Candidate-only IDs (inferred/unavailable) can distinguish ambiguity from absence but cannot establish root, parent, lifecycle coverage, endpoint validity or decisive cycle. Direct observations establish context; inferred context disagreements create uncertainty, unavailable contexts do not establish conflicts. Only direct task observations count toward required lifecycle coverage. Parent/containment and execution-dependency DAGs are separate; repeated observations do not mean multiple relationships; distinct edge types remain distinct.

Definitive cycles require qualified direct endpoints and admitted observed edges. Inferred cycles are warning-grade; unavailable/ambiguous/conflicting-context relationships do not contribute to definitive adjacency. Missing endpoints are decisive only with complete/empty relationship **and** task-definition coverage plus usable run-bound provenance (`task_existence_independent`); relationship coverage alone is insufficient. Zero endpoints are absence/ambiguous, not graph nodes. Task definition coverage is a scoped caller assertion, not independent authentication or a separate expected-task-ID set. R2 corrected unavailable task and lifecycle authority, inferred parent contradictions, ambiguous cycles, weak task provenance and inconsistent aggregate flags.

Graph work bounded by `O(64 * (R + V + L + X))`, iterative Kahn `O(V+L)` cycle passes, sequence sorting `O(R log R)`. 64-probe budget; no recursive input-depth growth or quadratic matching. At E2.2c-R2 scratch 51,445,760 bytes (49.0625 MiB). This is configured allocation payload, not peak RSS (excludes caller input/findings and allocator bookkeeping).

### 7.4 Temporal evidence decisions (E2.2d-R3)

- `timestamp_ns` is assigned on reservation by host `CLOCK_MONOTONIC`, not operation begin/end or actual host receipt. Recorder writes `validity_flags=1` as a whole byte; no documented bit semantics. Only host-monotonic domain 1 and unavailable 255 exist in the accepted schema. Zero may be valid; equal timestamps may be valid. No fabricated operation time from sequence or array order. Payload timing fields are caller-supplied, not recorder-attested measurements.
- Comparable scope requires explicit profile mode and qualified run-bound provenance. Same domain/run ID alone does not prove common origin. CPU scheduling interval and GPU host stage/exec interval are intra-record comparisons under explicit origin/availability rules; GPU lane does not mix with host lane. No calibration or conversion. `timing_availability` per-record field mask determines population, not numeric value or `gpu_time_valid` alone. `clock_error_ns` is an aggregate pairwise absolute difference uncertainty bound, not two endpoint bounds to double.
- Numeric ordering is not enough to qualify evidence. Check comparable origin, error authority and DIRECT grade before qualifying positive or reversed intervals. Use checked absolute difference in either direction; unqualified error/grade yields uncertainty, not a false negative reversal. OPTIONAL missing-field severity differs from REQUIRED, but optional absence does not make inferred timing authoritative.
- Record-local CPU/GPU timing is distinct from task association and GPU command facts. Task lifecycle conclusions require resolved direct task and unambiguous context. Task operation ordering is often unimplementable from existing payload durations and must report coverage limitations; numeric enum order is not a lifecycle order. No universal dependency END-before-BEGIN, no containment-as-causality, no summing/subtracting child durations as exclusive time.
- GPU commands are scoped by nonzero device/command identity and consistent queue/encoder/dispatch/task/context. Separate encode/commit/scheduled/completed/published/consumed/discarded/error/refused. Completed does not imply published or consumed; completed then discarded is valid; direct contradictory terminal observations matter. Malformed state and grade must be checked even under timing-only profiles. State-only rules cannot qualify inferred-only command evidence.
- R1 defects D01–D05: reversed subtraction previously left false zero difference; task association could bypass authoritative resolution; missing stage values treated as zero; ordered numbers bypassed uncertainty and timing policy; command scope/inferred state coverage and completion+discard semantics needed correction. The R1 contract changed to v6/v5/v5 and added four fixture groups (v109–112).
- R2 F01: singleton ENCODE has no interval pair; per-field availability must be checked independently. F02: inferred-only terminal state and malformed grade/state consumed under timing-only profile. v113/v114 address these plus direct zero/optional absence/partial snapshots/terminal contradiction.
- R3 F03: available inferred singleton timestamp still bypassed grade check because `v_tpair()` was never invoked. `authority_missing` for applicable inferred host-stage observation now emits `TEMPORAL_COVERAGE_MISSING` WARNING / INFERENCE regardless of OPTIONAL/REQUIRED; unavailable remains distinct and no-applicable states gain no obligation. v115 table-driven ten cases. Baseline with new fixture, unchanged R2 implementation: 114 passed, 1 failed (`INFERRED singleton zero REQUIRED`); corrected: 115 passed, 0 failed normal/fail-fast sanitizer. This is an important model for future defect closure: demonstrate the test actually fails before repair.

Resource and version boundaries at accepted R3: limits 65,536 events, expected entries, tasks, relationship links/combined relationships; max retained findings 8,192; 64 bounded probes; one aggregate 64 MiB ceiling. R3 maximum payload 62,980,096 bytes (60.0625 MiB), no extra dynamic index; R1 scratch helper reused. Initial temporal scratch 58,785,792 bytes (56.0625 MiB). Do not label allocation payload as peak process memory, or use 64 MiB for each dimension separately. Limit/probe exhaustion/truncated diagnostics fail closed, with noncomplete classification and explicit dimension interruption. R3 header comment change does not introduce a new version.

## 8. E2.2e semantic contract: accounting, reconciliation, completeness

The detailed working draft and ledger must be read from the local checkout before implementation/review. This section captures the accepted assignment constraints and reported implementation checkpoints, not a certification of the in-progress v7 interface.

### 8.1 Recorder equations and category semantics

Accepted recorder source `c/c30e_cctv_observer.h` defines four conservation equations (local M1 calls them E1–E4; **these equation labels are not C30e phase E1 or E4**):

```text
E1: attempted = accepted + dropped_capacity + dropped_retired
                + dropped_shutdown + dropped_conflict + dropped_invalid
E2: accepted = committed + abandoned + outstanding
E3: committed = collected + lost + pending
E4: registrations_attempted = registrations + dropped_admission
```

Check each independently with checked uint64 arithmetic, no wrap or unsigned underflow, report equation identity, totals and discrepancies. Preserve balanced, contradiction, overflow, unavailable, unqualified and interrupted outcomes. Overflow in one equation must not obscure another result. Pending derives from actual ring occupancy and outstanding from open reservation presence, not residual arithmetic. `dropped_allocation` is initialization-level, `owner_violations` and `shutdown_refusals` out-of-band; none belongs to the emission equation. Registration admission failure belongs only to registration equation. Abandoned reservations and discarded committed events are different.

The recorder header/source also supports investigation of E5 full-width `drop_epoch` consistency against `dropped_capacity + dropped_retired + dropped_conflict + dropped_shutdown + lost`, under qualified coherent, run/capture-bound no-wrap counters. Do not include invalid IDs, admission/allocation failures, ownership violations or abandoned reservations. Header epoch saturates at 255; it is not an exact count. M1 reports E5 gated implementation; independently inspect actual counter paths and result mapping before acceptance. `FK_DECLARED_LOSS` in historical validator sums eight categories (`dropped_capacity`, `dropped_retired`, `dropped_shutdown`, `dropped_conflict`, `dropped_invalid`, `abandoned`, `lost`, `dropped_admission`); it is not exclusively lost collected records or necessarily a count of dropped emissions. Preserve its historical detection obligations; identify categories correctly and avoid double-counting.

### 8.2 Authority and scope are separate from numeric equality

`FINAL`, `QUIESCENT`, `LIVE`, missing and unsupported snapshot kinds differ. Coherent capture of a set of counters is not established by atomic individual reads. LIVE can contain transient inconsistencies and must not be treated as definitive recorder corruption from arithmetic alone. A balanced set does not prove coherence, no recorder-side wrap, no missing counter values, finality or scope. Checked validator arithmetic cannot detect every upstream counter wrap. Explicit, versioned, well-formed and run-bound provenance with nonzero source is required; flags are caller assertions, not authenticated. Existing `aggregate_count_trusted` was only for accepted count; do not reinterpret it as every counter's authority. Final shutdown lifecycle requirements must be grounded in actual recorder code. Quiescence can have pending/outstanding work; if cutoff completeness is supported, distinguish it from full lifetime completeness.

### 8.3 Reconciliation contract

Recorder consistency, recorder-level loss, footage coverage, validator-admitted identities, independent expectation coverage and semantic completeness are distinct. Compare `stats.collected` with authoritative unique admitted records only when accounting authority and footage collection-boundary/scope authority agree. Same run is not sufficient. Distinguish complete cumulative footage, declared subset, unknown selection. Matching counts do not establish same identities or same cutoff. A declared subset can balance (`admitted <= collected`) without proving cumulative completeness. Rejected, duplicate, ambiguous and conflicting records cannot cover missing identities; an occupied slot alone is not enough. Missing footage does not identify a recorder drop category. A count-consistent snapshot may still document actual event loss. Existing event/expectation indexes and `record_valid[]` should be reused; no second admission mechanism or new dynamic scratch.

### 8.4 Positive completeness and classification

Do not enable a dormant success branch merely by adding CONSERVATION to the implemented mask. Completion, interruption, evidence qualification, and classification are independent. The gate must positively require successful API evaluation, every mandatory dimension completed/qualified, no interruption/truncation, valid manifest/schema/run, qualified identity/order/nonwrap, complete independent expectations, accounting authority/coherence/no recorder wrap and all applicable equations, complete cumulative footage scope bound to accounting cutoff, authoritative identity reconciliation, required task/graph and temporal coverage, no relevant declared/unexplained loss or unresolved mandatory obligation. Clearing required-dimension or requirement flags cannot defeat the gate. Empty trace can qualify only with genuinely independent empty expectations and qualified matching zero accounting and coverage. A balanced subset, live snapshot or incomplete/weak evidence cannot open the gate. Define scope for quiescent cutoff (or disallow with explanation); do not silently hide pending/outstanding work.

Classification precedence previously used decisive contradiction > descriptive incompleteness > uncertainty > positive complete. M3 must review exact implementation, preserve established semantics unless explicitly corrected and tested; an API failure or truncated diagnostics must never leave a stale positive verdict. Single final decision path where practical, all flags/masks mutually consistent. `independent_corroboration` remains false for offline validation. No universal observability or independent authentication claim from `COMPLETE_FOR_PROFILE`. Critical-path eligibility remains UNKNOWN even for a qualified complete trace. No critical-path/recoverable time calculations or clock conversion in E2.2e.

## 9. E2.2e milestone ledger (historical checkpoint record)

**Historical source basis:** The rows below preserve M1-M4 checkpoint-era reports. At M4 start, M3-R2 was accepted only within corrective-development scope and E2.2e had not yet been independently accepted. These are historical start conditions; the subsequent acceptance is recorded in §§18–19 and in the continuation ledger. Do not conflate development counts with accepted R3.

| Checkpoint | Development result (reported) | State / decisions |
|---|---|---|
| Initial interruption | 115/115 retained | Draft contract + partial header. Removed premature CONSERVATION mask activation. Added coherence and recorder-side wrap authority requirements. Incomplete v7 API not accepted. |
| Second interruption | 116/116 | Preliminary four-equation evaluator, checked arithmetic, explicit caller assertions. Reconciliation, epoch/category semantics, independent dimension, gate and qualification still pending. Ledger created. |
| M1 completion | 132/132, exit 0; build `-Wall -Wextra` | E1–E4 checked, E5 gated, FINAL/QUIESCENT/LIVE authority, category handling, `FK_DECLARED_LOSS`, `v_finalize` precedence; v131 overflow case redesigned: E5 OVERFLOW, E1/E3 BALANCED, E2 CONTRADICTION, E4 BALANCED. v132 aggregate detail 2 (`dropped_capacity + lost`). No dynamic allocations; fail-closed mask. |
| M2 completion | 149/149, build/run exit 0, `OVERALL: PASS`; v01–v132 retained, v133–v149 new | Reconciliation and expectation guard implemented as reported below. No commit/push. Ledger updated; no M3 work at report time. |
| M3-R2 acceptance | **Accepted within corrective-development scope** | Independent architectural review accepted M3-R2; M3-F01 through M3-F06 technically closed; 186 retained/extended development fixtures pass. This does not constitute integrated E2.2e acceptance. |
| M4 | **Qualification campaign complete; pending independent review** | Hy / P1, Qualification. Candidate source commit is `b9a2d250a3f3afe553c8234be23ed2fa6191007a`; independent E2.2e acceptance remains outstanding. |

M4 start verification found edits only in `c/c30e_cctv_validator.c`, `tests/test_c30e_cctv_validator.c`, and `tests/test_c30e_cctv_validator_manifest.c`, plus scoped evidence artifacts. Numerous unrelated files were preserved unstaged. Protected recorder and E1 files matched their accepted source identities at M4 start and were reverified at M4 completion. M4 re-established the aggregate maximum at 60.0625 MiB.

### 9.1 M2 reported implementation and review obligations

- `v_reconciliation_pass()` gated on accounting authority AND `footage_scope_qualified` provenance; `admitted_unique` counts occupied obs slots with `record_valid==1`, checked `v_sub_u64` against `stats.collected`. Reported overflow -> CONTRADICTION/ERROR, count mismatch -> CONTRADICTION/WARNING, equality -> BALANCED/INFO; unqualified -> SCOPE_UNPROVEN / IDENTITY_UNPROVEN / FOOTAGE_SCOPE_UNKNOWN warnings. DECLARED_SUBSET with admitted below collected BALANCED, excess CONTRADICTION. No scope inference from counts/snapshot kind.
- `v_obs_find` match / `expected_seen` now require `record_valid==1`; rejected/ambiguous identities cannot satisfy expectations or count as unexpected evidence as reported. Verify full invalidation for *both* records in conflicting identity cases; simply guarding the original indexed record is insufficient if it remains valid after conflict. A prospective concern, not a demonstrated defect at this point.
- M3 state: `ctx->accounting_authority`, `ctx->footage_scope_authority`, `ctx->reconciliation_done`, `ctx->reconciliation_match`; finding families `FK_RECONCILIATION_*`, `FK_FOOTAGE_SCOPE_UNKNOWN`. Reconciliation match can be true for a subset, so the positive gate must require complete cumulative coverage separately. Do not accidentally treat a warning/contradiction in footage as proven recorder-equation corruption. Review precise overflow and subtraction semantics against actual code; the summary alone does not establish them.
- v133–149 cover full matching/fewer/excess footage, declared subset, unknown/malformed/missing scope provenance, unestablished authority, LIVE numeric matches, rejected records, declared emission loss separate, incomplete footage, complete/partial expectations, rejected-identity guard, weak provenance and contradictory empty declarations. v134/v136/v147 changed fixtures from `validity_flags=0` (which does not drive `record_valid`) to duplicate identities/invalid `task_state`; v139 expected IDENTITY_UNPROVEN due to unusable provenance ordering. Preserve original safety intent. M4 reconciled the retained v01-v186 assertions against the requested obligations and records the explicit coverage map in `docs/experiments/evidence/C30E_E2_2E_M4/fixture-obligation-map.txt`.

### 9.2 M3 assignment already delivered (resume/check, do not redispatch blindly)

**Engineer:** Hy / P1. **Type of work:** Development (with Validation). Implement independent CONSERVATION dimension and positive completeness only. Read `v_account_pass()`, `v_reconciliation_pass()`, `v_finalize()`, `v_unqualified_mask()`, `v_add()`, report init and all return paths. Document final predicate/truth table; retain 149 obligations (update obsolete unimplemented-dimension assumptions only with safety intent intact). Preserve no new dynamic allocations, 64 MiB ceiling, protected files, UNKNOWN eligibility and all original E2.2e restrictions.

Required review matrix: positive qualified nonempty and independently empty traces, optional timing absence, supported quiescent cutoff if any; negative each mandatory predicate disabled from a positive case; each prior dimension independently unqualified; equation contradiction/overflow; incoherent/unknown-wrap/missing or mismatched authority; LIVE/invalid FINAL/pending/outstanding; declared loss, count mismatch, subset, unknown/unbound scope; duplicate/conflicting identities, expectations absent/weak/contradictory; relationship/temporal gaps; disabled caller requirements / zero mask; diagnostic truncation and interrupted/API error. Combine subset+matching expectations, accounting+duplicate masking, complete footage+weak accounting, qualified accounting+unqualified temporal, otherwise-valid+truncation. Assert status, classification, completeness, all masks, implemented-dimension validity, actual finding kind/severity/basis, UNKNOWN eligibility. Reproduce baseline defect if discovered; narrow correction only.

M3-R2 closed with a strict normal 186-fixture development run and its scoped source/evidence commits. The independent architectural review accepted that corrective-development scope. This milestone did not perform integrated qualification; its report and evidence remain in §17 and the M3-R2 evidence directory.

### 9.3 M4 and E2.2f: both accepted within their tested scopes

M4's integrated **Qualification** campaign was accepted within the tested E2.2e implementation scope by independent review. Exact source, fixture, evidence, and acceptance boundaries are recorded in §§18–19 and the continuation ledger.

E2.2f is a separate independent standalone qualification gate, not a rename of M4 executor tests. Its pre-execution matrix, bounded independent harnesses, real accepted-recorder execution, allocation campaign, source/executable bindings, complete outputs, status files, M4 evidence amendment and limitations are under `docs/experiments/evidence/C30E_E2_2F/`. It was independently accepted within the bounded standalone scope: 235 checks passed in each normal and fail-fast ASan+UBSan campaign; real nonempty recorder-to-validator integration passed, the removed-evidence counterexample was rejected, and all 18 allocation failure sites failed closed in both campaigns. The aggregate scratch payload remains 62,980,096 bytes against the 64 MiB ceiling. The M4 header omission and manifest-path discrepancy received a supplemental header binding and fresh accepted-recorder compatibility execution. No substantive validator defect was reproduced in the tested matrix; leak detection is not qualified. `analysis_eligibility` remains UNKNOWN. Accepted validator and recorder implementations are unchanged; production observation remains unqualified.

## 10. Roadmap and dependency gates after standalone validation

Use the master surveillance specification and placement contract for full scope, particularly D1–D4 and approved E1 limitations. The E2 substeps below are the current collaboration's decomposition of the master E2 phase; E5/E6 below are the later *master* C30e phases, not the E2.5/E2.6 substeps.

```mermaid
flowchart TD
    E1[Accepted E1 ordinary pinned profile] --> R[Accepted E2.1 recorder]
    R --> A[Accepted E2.2a-d through R3]
    A --> M1[M1 accounting: reported complete]
    M1 --> M2[M2 reconciliation: reported complete]
    M2 --> M3[M3 decision engine: assigned]
    M3 --> M4[M4 integrated qualification and independent E2.2e review]
    M4 --> F[E2.2f standalone qualification]
    F --> A[E2.3a placement and architecture review]
    A --> B[E2.3b capture foundation, lifecycle and identity]
    B --> C[E2.3c Qwen logical and CPU cameras]
    B --> D[E2.3d synchronous Metal cameras]
    C --> E[E2.3e bounded resources and integrated offline closure]
    D --> E
    E --> G[E2.3f installation integrity review]
    G --> X[E2.4 trace export]
    X --> Q[E2.5-6 fixtures and independent acceptance]
    Q --> S[E3 isolated runtime smoke]
    S --> E4[E4 formal CPU/GPU footage]
    C --> K{GPU KV relevance established?}
    K -->|Yes, separately authorized| KR[E4.5 standalone repair and matched replay]
    K -->|No or unknown| D[E6 retain deferral record]
    KR --> W[E5 representative real-agent analysis]
    D --> W
    W --> Z[C31 smallest evidence-driven experiment after approval]
```

| Gate | Purpose and constraints |
|---|---|
| E2.3 | Source-bound production observer installation; now subdivided by the E2.3a review proposal in `C30E_E2_3_PRODUCTION_OBSERVER_INTEGRATION_PLAN.md`. No implementation is authorized by the plan. |
| E2.3a | Read-only placement and architecture audit, dependency-aware stages, bounded/offline qualification design. Complete as a proposal; stop for independent architecture review. |
| E2.3b–f | Proposed capture foundation/identity, Qwen logical+CPU cameras, synchronous Metal cameras, bounded resource/integrated offline closure, and independent installation integrity review. Each requires a separate assignment and preceding acceptance; runtime E3 authorization remains separate. |
| E2.4 | Trace export and human-readable task/worker ledger, qualified Perfetto/Chrome JSON or appropriate format; bind exported evidence to the admitted recorder snapshot/cutoff and privacy rules. No fake cross-clock timeline. |
| E2.5–6 | Deterministic fixtures and independent acceptance, CPU-only/barrier/dependency/ready pairs, actual supported GPU shape/fallback, init failure, ring overflow, clock/counter missing, no double count, privacy and disabled noninterference. Stop for independent approval before runtime. |
| E3 | Separate authorized isolated side binary/state only. CPU and Metal-requested minimal smokes demonstrate actual effective execution, dispatch/completion/publication/consumption, valid GPU time only where supported, output correctness and fallback reasons. Preserve original service/config/observer, no concurrent large model. Any new tolerance needs user approval. |
| E4 | Formal matched CPU/GPU footage, interleaved repeats; archive workload/config/model/context/state and observer identity; separate cold/reuse/ordinary/verify, pressure/thermal/clock/overhead/drop coverage. Routine contexts 2K/8K/16K/32K/45K; 32K primary and 45K practical upper validation ceiling in master; larger only for approved unresolved question. Do not imply all 66K+ runs are feasible. Determine actual GPU KV relevance from compatible CPU work/semantics/shape/dependency, not mere presence or absence of GPU calls. |
| E4.5 conditional | If actual/demonstrable potential KV relevance, preserve pre-repair footage; separately authorize and qualify isolated GPU KV repair (bounds, layout, bindings, visibility, fallback, lifetime, numerics/state/rollback), then matched replay. If not established, defer and record E6. Not a mandatory precondition to C31 in all cases. |
| E5 | Approved real Brewer agent workloads; compare uncontended vs concurrent Bionic/Gemma assistance with privacy-safe system-level observations (not modifying Bionic). Quantify latency, throughput, CPU/GPU availability, memory/bandwidth/thermal/pressure, unknowns, variability and observer overhead. Qualified critical-path and recoverable-time analysis only with the necessary evidence and separate approval. Rank smallest C31 candidate with benefit/risk bounds. |
| E6 | Maintain continuing GPU KV deferral if relevance remains unknown/unestablished; preserve row 22 and defect/evidence, reopen when new relevant data exists. Do not force speculative repair. |
| C31 | Evidence-driven optimization only. Do not jump to scheduler/worker/device alternation, fusion, distributed execution or automated strategy selection. Start with a separately approved minimal matched experiment after C30e evidence review. |

## 11. Parallel future directions (not authorized by CCTV progress)

### 11.1 Distributed inference / multi-host orchestration

Architect's concept (prior discussions, not implemented or qualified here): authenticated devices join a host/coordinator, heterogeneous Mac/Windows/Android CPU/GPU kernels and local memory/residency (resident portions plus paged/mmap-like weights), distribute appropriate MoE experts/work, dynamic connect/disconnect with safe fallback to host, broadcast pause/resume via proposed `/api/shift`, potentially local discovery/registry. `COLI_DISTR` coordinator is deferred. A Windows path existing or cross-building is not proof of native Windows execution; Android requires its own backend/portability work. Source-specific kernels, state ownership, model/quant identity, numeric parity, communication latency/bandwidth, device authentication, interruption/rejoin and resource scheduling must be researched and qualified separately. A device cannot be treated as one more identical CPU worker merely because it provides computing power. Earlier plan requested documentation under `docs/plan` (actual committed path not verified here). Do not infer distribution performance; resolve any CCTV/C31 dependencies and obtain separate architect approval before implementation. MLX import, other models/quants and additional GPU devices are future research candidates, not a current build task.

### 11.2 OpenAI protocol compatibility (separate proposed workstream)

Source: user Library `COLIBRI_OPENAI_COMPATIBILITY_PHASED_PLAN(2).md`, 2026-11-30, reviewed excerpt; exact repository location/revision not established in this consolidation. This is a research/planning proposal, not completed implementation. The target is a strict protocol adapter boundary in `c/openai_server.py`, with native inference owning tokenizer/rendering, logit transforms/sampling, budgets, stop, reasoning, KV state, backends. Reuse native capabilities from CLI/other adapters; no Python-side duplicate sampler. Prior Brewer findings: top-level `temperature`/`top_p` supported in examined interface, `max_completion_tokens` partially applied/clamped, `top_k` not native or OpenAI core, `chat_template_kwargs` not a generic parameter tunnel, penalties/logit bias nonzero/nonempty explicitly rejected in audited path, `seed` accepted but ignored, reasoning controls model dependent. These are historical findings, not latest runtime claims. Fix unsupported inference-affecting options by effective application with observable provenance or named rejection; no silent ignore or arbitrary client template execution. Capability-gated local aliases, conflict detection, strict/legacy policies, per-model rendering/budget and SSE tests. P0-04 minimal qualification, P3/P5 boundaries and dependency DAG were discussed; recover full latest plan before assigning. Do not mix API compatibility work into current E2.2e.

### 11.3 Engineering-method transfer to Brewer

The separate Brewer master handover (`BREWER_SESSION_HANDOVER.md`, 2026-12-13, user Library) captures how to institutionalize our Colibri orchestration: bounded tasks, dependency-aware scheduling, explicit acceptance predicates, persistent checkpoints, independent observer and observer observability, model allocation and controlled handover, negative evidence reuse. The two projects share methodology, not a codebase or authorization. The current document is the Colibri-side continuity mechanism. Repair/simplify/understand before expanding. Future agents should store explicit decisions and verifiable rationale, not assume raw hidden model reasoning is available or needed.

## 12. Discovered inconsistencies, rejected approaches and review traps (quick index)

| Trap / earlier finding | Established disposition or review instruction |
|---|---|
| Green fixture suite treated as proof | Temporal R1–R3 exposed semantic misses after green tests/sanitizers; reproduce actual counterexample, test authority and combinations. |
| CPU/METAL requested environment treated as effective execution | Positive source/binary/runtime provenance and dispatch/consumption required. Silent fallback is not Metal success. |
| Phase by S instead of production context | C30d and E1 phase-fix use `q36_prefill_active()`; diagnostic path must establish actual context; retain original failures. |
| Expected MoE hook count ignores genuine Metal bypass | Mixed-hook analysis proves exact bypass counts with positive telemetry; never simply weaken the gate. |
| Same-link or old binary proof reused across revisions | Only reuse after applicability analysis and exact artifact bindings. Recorded hashes are not fresh verification. |
| Cross-engine bit identity imposed globally | Named operation oracle and approved tolerances; observed differences retained; no broad numerical equivalence. |
| Aggregate worker residual interpreted as recoverable time | Noncausal unassigned capacity, no proof of scheduler loss, avoid parent/subset sum. |
| Capacity treated as cumulative limit; unaligned struct reads | E2.2b corrections: simultaneous storage vs cumulative, aligned copies and named field comparisons. |
| Weak expectation/epoch/wrap evidence accepted | E2.2b R1/R2 explicitly distinguishes absent/empty, nonwrap bound, drop epochs, interrupted and unqualified outcomes. |
| Inferred/unavailable tasks or edges promoted | E2.2c R2 direct authority and candidate distinction; no definitive graph conclusions on ambiguous endpoints. |
| Recorded timestamp treated as operation time; numeric order treated as grade | E2.2d schema-grounded rules, R1–R3 symmetric evidence qualification; zero/equal valid, no fabricated calibration. |
| Premature CONSERVATION mask in interrupted v7 work | Rolled back to fail-closed until real pass and gate; never publish incomplete API as accepted. |
| Arithmetic consistency implies snapshot integrity | Require coherent capture and absence of recorder-side wrap separately. |
| Counts match or balanced subset implies trace complete | Explicit full cumulative scope/cutoff + unique admitted identities + independent expectations; review M3. |
| Compacted context repeats research or loses negative evidence | Persistent ledger with exact IDs, next safe action and explicit status; use source-bound artifacts. |

## 13. Artifact register and known availability gaps

### 13.1 Committed authority index (reviewed or located at pinned branches)

- `README.md` at R3: upstream inference architecture; does not describe all local fork acceptance details.
- `docs/experiments/DEV_PHASED_PLAN_TTFT_AND_THROUGHPUT.md` at frozen IQ2; earlier detailed references in §4.
- `docs/experiments/C30D_BASELINE_AND_QUALIFICATION.md`, `C30E_CPU_METAL_EXECUTION_SURVEILLANCE.md`, `C30E_PREINSTALLATION_OBSERVER_CONTRACT.md`, `C30E_E1_FINAL_ACCEPTANCE_PROPOSAL.md`, `C30E_E1_HISTORICAL_LIFECYCLE_INVESTIGATION.md`, `C30E_E1_R2R3A_V3_RECOVERY_RESULTS_20261210.json` and linked E1 records in §6.
- `docs/experiments/C30E_E2_1_INFLIGHT_GUARD_QUALIFICATION.md`, E2.2b–d records/evidence in §7. At R3, compare recorder baseline→R3 identified validator and test sources plus scoped E2 documents/evidence, not E1 or recorder file changes. Review historical local evidence availability separately.
- Source and fixtures: `c/c30e_cctv_observer.[ch]`, `c/c30e_cctv_validator.[ch]`, `tests/test_c30e_cctv_validator.c`, `tests/test_c30e_cctv_validator_manifest.c`. R3 exact evidence log names: `baseline-counterexample-commands.txt`, `baseline-counterexample.stderr.log`, `baseline-counterexample.status`, `normal-run.stderr.log`, `asan-ubsan-run.stderr.log`, `manifest-run.stderr.log`, `scratch-measurement-run.stdout.log`, `qualification-commands.txt`, `resource-preflight.log`, `source-and-executables.sha256`, `source-and-executables-verify.log`, `SHA256SUMS`. Read full evidence for any acceptance claim; do not regenerate historical manifests.

### 13.2 Local-only or not found at R3 (explicit unresolved documentation dependency)

The following exact paths returned not found at the pinned R3 revision. Earlier conversation/qualification preflights list them as untracked or current local work, so their absence from the committed tree is not proof they do not exist. **Do not invent contents, rename or create replacements as part of this handover.** Recover from the architect's actual checkout and reconcile before relying on their details:

- `docs/experiments/C30E_E2_1_STANDALONE_ACCEPTANCE.md`
- `docs/experiments/C30E_E2_2A_SEMANTIC_CONTRACT.md`
- `docs/experiments/C30E_E2_2_STANDALONE_VALIDATION_PLAN.md` (includes reported VALIDATOR inspection amendment)
- `docs/experiments/C30E_INDEPENDENT_INVESTIGATION_REPORT.md` (historical local report; prior Library copy exists)
- `docs/experiments/C30E_E2_2E_CONTINUATION_LEDGER.md` (active M2/M3 ledger; highest-priority local read)
- Current E2.2e draft semantic contract (exact local filename not verified), uncommitted source/API/test changes, future M3 report and integrated M4 evidence. Do not infer their final revisions or results.

Historical local logs/evidence directories and scratch executables listed in §5–7 may not be in GitHub. Preserve them in place and request only appropriate privacy-safe evidence as needed. Prior transcript `Pasted text(20261213-062038).txt` establishes E2.2c acceptance and E2.2d/R1 discussion; this handover preserves the actionable outcomes. Prior Brewer and OpenAI Library documents are auxiliary source material, not required to execute the current M3 review. Early C1–C11 detailed history and any additional experimental documents not inspected individually remain delegated to original phased plans; this is not a claim that every historical experiment has been reverified.

## 14. Fresh-session start procedure

1. Read §0 and this section; establish whether the user's latest message is a report, a new authorization, or a request for independent review. Do not repeat a question already answered here.
2. Read only relevant source/ledger/evidence for the active phase. Confirm branch, remote and local HEAD, dirty/untracked state and protected baselines. Suggested **read-only** commands below; not an authorization to launch tests or change state.

```bash
git status --short --branch
git rev-parse HEAD
git branch --show-current
git diff --stat
git diff -- c/c30e_cctv_validator.c c/c30e_cctv_validator.h tests/test_c30e_cctv_validator.c
git diff e817e3c5fde0283fa7d975d6894486ae51fe31cd -- c/c30e_cctv_observer.c c/c30e_cctv_observer.h
git diff ca54aed12a9556d479917631c3cee006e0852ce8 -- c/Makefile c/colibri.c c/qwen36.c c/backend_metal.mm
```

   Verify local references against the fork as appropriate; `git status`/diff cannot establish remote identity by themselves. Do not checkout/switch/reset a dirty branch for convenience. If only remote access is available, explicitly label local-workspace verification unavailable.
3. If M3 report is received, verify its precise predicate, classification and fixture matrix against §8–9; reconcile omissions, contradictions or interruptions. Read the updated local ledger if available. A reported passing normal suite licenses at most the next internal checkpoint after review, never E2.2e acceptance.
4. If M3 complete, prepare M4 with engineer, tier and type outside the prompt. If incomplete, issue narrowly scoped continuation preserving exact local work. If new commit/evidence becomes available, inspect actual source diff and artifacts before independent acceptance. Do not invent findings from unavailable source. Independently verify actual execution only if authorized and resources permit; state exactly which checks were performed.
5. Update this handover with new accepted SHA, development/qualification status and evidence, preserving prior history. Never proceed to E2.2f or later phases without required independent acceptance and separate authorization. No app code change or experiment is part of this document's creation.

## 15. Historical M3-R1 reviewer-finding report (superseded by §17)

The following records R1's reported dispositions and 180-fixture result; it is
preserved as historical evidence, not the current finding state. M3-R2 found
residual defects and missing retained proof. Current dispositions and exact
evidence are in §17.

| Finding | Summary | Disposition |
|---|---|---|
| M3-F01 | Aggregate dimension validity: CONSERVATION in `C30E_V_IMPLEMENTED_DIMENSIONS` but excluded from `implemented_dimensions_valid` in `v_finalize()` | `implemented_dimensions_valid` now requires `(!conservation_applicable || conservation_qualified)` so an unqualified implemented dimension prevents aggregate validity. Sibling dimensions independently qualified are preserved. Fixtures v155–v157 assertions corrected to expect `implemented_dimensions_valid == 0` when conservation is unqualified. |
| M3-F02 | Vacuous conservation qualification: `conservation_qualified = !conservation_applicable` masqueraded skipped accounting as qualified evidence | Removed the vacuous assignment; `conservation_qualified` initialized to 0 and set only when all applicable equations BALANCED under authority. v26 fixture comment corrected: conservation is "not applicable" under ACCOUNTING_NONE, not vacuously qualified. All `dimensions_evaluated` blanket assignments reviewed against actual evaluation state. |
| M3-F03 | Terminal finding truncation: `completeness_established` set before `EVIDENCE_COMPLETE` emitted; buffer exhaustion could leave stale positive verdict with INDETERMINATE classification | Terminal `EVIDENCE_COMPLETE` finding is now emitted before `completeness_established = 1`, guarded by a `findings_truncated` check. Exact boundary counterexample reproduced (capacities below/at/above the terminal-finding threshold) against unchanged reviewed source. Classification, completeness, dimension masks and diagnostic findings now mutually consistent. v176 retained as an earlier-truncation case. |
| M3-F04 | Mandatory qualification gate missing: positive predicate did not require every mandatory implemented dimension evaluated and qualified | COMPLETE_FOR_PROFILE now requires `dimensions_evaluated == IMPLEMENTED_DIMENSIONS && !(unqualified_dimensions & IMPLEMENTED_DIMENSIONS)` in addition to all other safeguards. Caller flags, disabled accounting, and empty required-dimension masks cannot bypass. QUIESCENT snapshots with outstanding reservations or pending committed events resolved via FINAL-state conflict checks; cutoff bounded to declared scope. Analysis eligibility remains UNKNOWN on every result. |
| M3-F05 | Incorrect temporal regression: v173 tested `order_guaranteed` (sequence-order provenance) under a CLOCK description | v173 description corrected to "sequence-order provenance unqualified"; the `order_guaranteed = 0` test retained. Added v179: genuine CLOCK scope failure (`clock_scope == C30E_V_CLOCK_SCOPE_NONE` against a REQUIRED profile) blocks completeness from an otherwise qualified positive fixture. Added v180: legitimate optional timing absence with `CLOCK_SCOPE_NONE` and OPTIONAL timing permits completeness. Both added to the RUN list. |
| M3-F06 | Documentation/evidence inconsistency: commit message and continuation ledger claimed conservation unimplemented while the implementation qualified it | Commit message, continuation ledger, API comments and fixture descriptions corrected to reflect that CONSERVATION is qualified and positive COMPLETE_FOR_PROFILE results are supported. Historical reports and commits preserved unchanged as historical evidence. |

Change history section updated with M3-R1 entry. No prior commits rewritten.

## 16. Change history

| Date | Revision | Change |
|---|---|---|
| 2026-12-13 | 1.0 | Initial repository- and conversation-grounded continuity consolidation. Remote R3 and E1 branches confirmed, historical C-series/E1/E2 decisions indexed, local M1/M2 reported milestones distinguished from accepted source, M3 assignment pending, engineer/type routing convention and future gates preserved. No code changes, build/run, commit or push. |
| 2026-12-13 | 1.1 | M3-R1 corrective dispositions recorded for findings M3-F01 through M3-F06; revision pointers established (Development HEAD `bfe3261d`, Qualification candidate not established, Independently accepted HEAD `4266c15a`); M3 development complete, 180/180 fixtures pass; commit/push to `fork/feature-C30E-CCTV` pending; M4 not authorized. |
| 2026-12-13 | 1.2 | M3-R2 residual dispositions and exact evidence references recorded; development source/evidence commit `5c31f8f325f5fa820017c387e2400cd5eb467109`, strict bounded run 186/186; handover pointer amendment is in the immediately following docs-only commit, identified by file history. Qualification candidate remains unset; accepted baseline unchanged; M4 not authorized. |
| 2026-12-13 | 1.3 | Independent architectural review accepted M3-R2 within corrective-development scope; M3-F01 through M3-F06 technically closed; M4 authorized. E2.2e qualification candidate remains unset; independently accepted integrated baseline remains R3. M4 audit is in progress on `8ba5bbd7dcab883d5dd2b1055a5c422bc7d97a1f`. |
| 2026-12-13 | 1.4 | M4 source commit `b9a2d250a3f3afe553c8234be23ed2fa6191007a` passed the 188-case normal and fail-fast ASan+UBSan campaigns, manifest compatibility and scratch qualification. Evidence commit `651ee8f98ff194b4c03f23012a57838627b09c91` was pushed and verified. E2.2e candidate is proposed pending independent review; independent accepted baseline remains R3. |
| 2026-12-13 | 1.5 | Independent review accepted E2.2e within tested implementation scope; E2.2f authorized from reviewed remote HEAD `9b768d37eef776facc4e41cecd17589904f70471`. The pre-execution matrix and E2.2f checkpoint were recorded; M4 evidence-binding discrepancies were identified. |
| 2026-12-13 | 1.6 | E2.2e independent acceptance recorded; E2.2f bounded normal/sanitizer matrix, real-recorder integration, allocation campaign and scratch check completed. Proposed E2.2f PASS pending independent review; 63-entry evidence manifest verified. Evidence commit `30488ff28fc9d95d93f7663e3ac23bc5aa9a0e50` pushed and verified; no production sources changed. |
| 2026-12-13 | 1.7 | E2.2f independent acceptance recorded within bounded standalone scope. E2.3a current-source placement and integration architecture proposal completed; implementation remains unauthorized pending independent review. |
| 2026-12-13 | 1.8 | E2.3b1 generic capture adapter foundation implemented at `6ce24d116e4cf86cdb12a9ae211c354c54f556fc`; 11 offline fixtures pass normal and fail-fast ASan+UBSan; leak detection not qualified. E2.3b2 not authorized; stop for independent review. |

## 17. M3-R2 residual decision-integrity closure

**Status:** Corrective development complete; the 186-fixture strict normal run
passes. Independent architectural review accepted M3-R2 within its corrective
development scope. This does not constitute integrated E2.2e qualification or
acceptance. M4 was authorized after this checkpoint. Starting reviewed HEAD
was `767cc820a2dc8eddad6adb7df955249ec15bd0ec`; source/evidence commit
`5c31f8f325f5fa820017c387e2400cd5eb467109` and handover follow-up
`8ba5bbd7dcab883d5dd2b1055a5c422bc7d97a1f` were recorded and verified in the
M3-R2 section. Its qualification candidate remained **not established**.
Independently accepted HEAD remains `4266c15a8053ab32d1079c2f8f764534edd2cd5f`.

The immutable R1 commit message and its historical claims are not rewritten.
The current source and docs state that CONSERVATION is a mandatory member of
`C30E_V_IMPLEMENTED_DIMENSIONS`; skipped accounting is unevaluated and
unqualified.

| Finding | Current R2 disposition |
|---|---|
| M3-F01 | Closed in development. `v_refresh_dimension_state()` requires all implemented dimensions evaluated and qualified, with no dimension/loss/relationship/clock failure; skipped conservation fails aggregate validity. Sibling qualification is preserved. v26 and v155-v157 assert the reported masks and aggregate result. |
| M3-F02 | Closed in development. ACCOUNTING_NONE does not run the accounting pass, does not set the CONSERVATION evaluated bit, marks that mandatory dimension unqualified, and leaves `dimensions_interrupted` clear. v26 checks this distinct skipped state and prevents false qualification. |
| M3-F03 | Closed in development. v181 tests capacities 7/8/9 around the 8-finding successful report. Isolated source extracted from unchanged `bfe3261d011246f3e8d26325dba1d9dcf8668090` reproduces capacity 7 as truncated with `complete=1`, INDETERMINATE classification and no terminal finding; corrected source clears completeness at 7 and is consistent at 8/9. Logs and hashes: `docs/experiments/evidence/C30E_E2_2E_M3_R2/`. |
| M3-F04 | Closed in development. `v_finalize()` owns final completeness, terminal finding, masks, aggregate validity and classification consistency. Positive results require the evidence candidate and final dimension qualification. Both FINAL and QUIESCENT positive cutoffs require `outstanding == 0 && pending == 0`; v182/v183 show balanced arithmetic and footage do not qualify unsettled work. v152 preserves a settled QUIESCENT positive. v168 preserves conflicting-identity rejection. |
| M3-F05 | Closed in development. v179 is the genuine CLOCK-scope failure. v180 is no applicable timing rule, not absent timing. v184 tests a genuine admitted GPU observation with explicitly absent OPTIONAL timing and otherwise qualified evidence; v185 tests REQUIRED absence; v186 tests INFERRED evidence remaining non-authoritative and unable to qualify CLOCK. |
| M3-F06 | Current authoritative statements corrected in the source header, continuation ledger and this handover. R1 commit text remains historical and immutable; prior reports are retained and labelled historical. |

### Source and evidence bindings

Key source paths and current line ranges: `c/c30e_cctv_validator.c:1032-1048`
(`v_unqualified_mask()`); `:1401-1463` (`v_refresh_dimension_state()` and
`v_finalize()`); `:3609-3615` (QUIESCENT unsettled-work evidence);
`:3656-3759` (conservation evaluation, dimension mask, final candidate and
decision call). `c/c30e_cctv_validator.h:38-46,127-134` documents mandatory
conservation and the implemented mask. Fixture evidence:
`tests/test_c30e_cctv_validator.c:874-904` (v26),
`:5217-5242` (v152), `:5285-5351` (v155-v157), `:5534-5570` (v168),
`:5632-5680` (v179-v180), `:5666-5918` (v181-v186). The exact source hashes
and complete logs are bound in
`docs/experiments/evidence/C30E_E2_2E_M3_R2/`.

Strict build command (exit 0):

```sh
clang -std=c11 -Wall -Wextra -Werror -Wno-unused-parameter -Ic -o /tmp/c30e-m3-r2-final tests/test_c30e_cctv_validator.c c/c30e_cctv_validator.c
```

Bounded test command (exit 0):

```sh
perl -e 'alarm shift; exec @ARGV' 30 /tmp/c30e-m3-r2-final
```

Output: `Results: 186 passed, 0 failed`, `OVERALL: PASS`. The unchanged R1
baseline counterexample reproduction build and bounded run both exited 0;
complete output is retained. Fresh preflight: Darwin 27.2 arm64, 16 GiB RAM,
10 CPUs, 47 GiB available disk (`resource-preflight.txt`). No new dynamic
indexes or scratch allocations; 64 MiB ceiling unchanged; recorder and frozen
E1 production files untouched. Sanitizer, manifest-compatibility and
integrated qualification remain unperformed.

### Current boundary

The scoped M3-R2 source/evidence commit
`5c31f8f325f5fa820017c387e2400cd5eb467109` and handover follow-up
`8ba5bbd7dcab883d5dd2b1055a5c422bc7d97a1f` are pushed and verified on
`fork/feature-C30E-CCTV`. M3-R2's independent acceptance is limited to
corrective-development scope. The independently accepted integrated baseline
remains R3 at `4266c15a8053ab32d1079c2f8f764534edd2cd5f`.

**Historical M4 boundary:** M4 execution was complete; integrated E2.2e qualification
was pending independent review. The source commit
`b9a2d250a3f3afe553c8234be23ed2fa6191007a` is documented in §18 and the scoped
evidence package. The candidate is proposed for independent review, not
accepted. The evidence/documentation commit
`651ee8f98ff194b4c03f23012a57838627b09c91` is
pushed and verified; this handover pointer update is a docs-only follow-up.
This M4-era stop instruction was superseded by the independent E2.2e
acceptance and E2.2f authorization recorded in §19.

## 18. E2.2e-M4 integrated qualification checkpoint

M4 source commit `b9a2d250a3f3afe553c8234be23ed2fa6191007a` contains the
validator corrections and focused fixture additions. Qualification was rerun
after that source commit; subsequent evidence and handover edits do not change
the source candidate. The independently accepted integrated baseline remains
`4266c15a8053ab32d1079c2f8f764534edd2cd5f`. The candidate is proposed for
independent E2.2e review only; this handover does not assert independent
acceptance.

The audit corrected two demonstrated issues. First, the final-snapshot
authority path no longer evaluates a FINAL snapshot with pending committed
events or outstanding reservations as qualified conservation evidence; it
emits the final-state conflict while leaving equation results unqualified
rather than manufacturing equation corruption. QUIESCENT snapshots can still
evaluate balanced accounting, but v182 and v183 establish that unresolved
reservations or pending work prevent overall completeness. Second,
non-informational findings now map to their specific affected public dimension
mask. Revision-bound v171/v173 runs fail against the M3 source due to missing
IDENTITY/SEQUENCE mask bits; the corrected implementation passes those
assertions in the full suite. Conflicting and ambiguous duplicate records in
v188 invalidate the original indexed identity for expectations and admitted
reconciliation while preserving balanced conservation evidence.

The final strict normal campaign passed 188/188 retained-plus-extended
fixtures. Fail-fast ASan+UBSan passed 188/188 with
`-fno-sanitize-recover=all`, `halt_on_error=1` and `abort_on_error=1`; leak
detection was disabled and is not qualified. The dedicated v189 allocator
sweep failed each of 18 validator allocations independently, observed a
fail-closed interrupted result, then passed its subsequent no-failure run.
Accepted-recorder manifest compatibility passed against the unchanged
post-shutdown recorder manifest: schema v1, structure sizes 120/160, capacity
16 events, E1-E4 BALANCED, E5 NONE, `COMPLETE_FOR_PROFILE`, and
`analysis_eligibility=UNKNOWN`. Aggregate validator-controlled allocation
payload is 62,980,096 bytes (60.0625 MiB), below the 67,108,864-byte ceiling.
Protected recorder and frozen E1 identities match their accepted revisions.
Every exact command, compiler/environment detail, output, status, source/exe
hash and fixture mapping is under
`docs/experiments/evidence/C30E_E2_2E_M4/`; its verified `SHA256SUMS` is the
package integrity index (86 artifacts; SHA-256
`72b0627665fc970bef8e73922ee334e33e6b0d5504b0e1ee6dd238497d20b57e`).

**Disposition:** all scoped M4 obligations are recorded as passed and
`b9a2d250a3f3afe553c8234be23ed2fa6191007a` is the proposed E2.2e qualification
candidate pending independent review. `analysis_eligibility` remains UNKNOWN
for every result, including `COMPLETE_FOR_PROFILE`. At the M4 checkpoint no E2.2f or production
integration work was authorized; the later authorization and current
boundary are recorded in §19. Evidence commit
`651ee8f98ff194b4c03f23012a57838627b09c91` was pushed normally and verified as
the remote tip. This final handover follow-up contains no source changes.

## 19. E2.2f independent standalone qualification checkpoint

Independent review has accepted E2.2e within the tested implementation scope:
revision `b9a2d250a3f3afe553c8234be23ed2fa6191007a`, contract v7, profile v6,
provenance v6. The accepted M4 evidence is 188/188 strict normal fixtures,
188/188 fail-fast ASan+UBSan fixtures, the 18-site allocation-failure
campaign, accepted-recorder manifest compatibility, and 62,980,096 bytes of
aggregate validator scratch. Analysis/critical-path eligibility remains
UNKNOWN. This is not the E2.2f qualification decision.

E2.2f is authorized on `feature-C30E-CCTV` from reviewed remote HEAD
`9b768d37eef776facc4e41cecd17589904f70471`. The independent matrix was
written before its harness execution at
`docs/experiments/evidence/C30E_E2_2F/qualification-matrix.md`.
Validator and recorder implementation files are read-only; permitted changes
are limited to isolated harnesses, E2.2f evidence and documentation.

Initial evidence-integrity review verified all 86 entries in the M4
`SHA256SUMS`. The M4 `source-and-executables.sha256` omits
`c/c30e_cctv_validator.h`; the accepted source commit's header hash is
`73688a8ffbf4cc24a76272c8d770a3bca9372dac576ba7318ebfb38953b9e05c`, while
the validator source hash matches the recorded value. The original normal,
ASan+UBSan and manifest executables available on this host match their
recorded hashes. The manifest retry log binds
`/tmp/c30e-m4-final-manifest` (hash
`ca632390fa6b4bc7ec4332137a044eb20a1b3fcaccb85ff7de25c08053cfc1d4`),
whereas the final committed status binds
`/tmp/c30e-m4-final-manifest-committed` (hash
`a267ff86148d3887deaafb40d0d216ea9a40bfc3622a243969195870ef542675`).
The equal run-log bytes do not establish which exact historical build command
created the latter executable. The original M4 artifacts remain unchanged.
The supplemental amendment at
`docs/experiments/evidence/C30E_E2_2F/evidence-integrity-amendment.md`
binds the omitted accepted public header and records a fresh normal and
fail-fast ASan/UBSan accepted-recorder compatibility/integration run. It
reports the actual post-shutdown manifest structure and validates the copied
manifest, FINAL stats, and collected event.

The independent matrix at
`docs/experiments/evidence/C30E_E2_2F/qualification-matrix.md` preceded
execution. Strict normal and fail-fast ASan/UBSan semantic harnesses each
passed 235 checks. The real-recorder integration passed in both modes; after
the collected event was removed while retaining its expectation and counters,
the validator reported one missing expectation and one reconciliation
contradiction and did not complete. All 18 observed allocation failures were
fail-closed in normal and sanitizer campaigns. The recalculated aggregate
scratch payload is 62,980,096 bytes (60.0625 MiB), below the 64 MiB ceiling.
Accepted validator/header and recorder source identities and all executed
binary hashes are in `source-bindings.sha256`; protected E1/recorder
identities are in `protected-source-identity.txt`. The final evidence manifest
`SHA256SUMS` covers and verifies 63 retained artifacts; its SHA-256 is
`221c05a299baac4652922e8099a0849e0e41a8ecd534e145a200c2da14838aa2`.
Evidence checkpoint commit `30488ff28fc9d95d93f7663e3ac23bc5aa9a0e50` was
pushed normally to `fork/feature-C30E-CCTV` and verified as the remote tip
before this handover-pointer follow-up. Unrelated worktree artifacts remain
untouched.
ASan/UBSan leak detection is disabled and not qualified. No substantive
validator defect was reproduced; this bounded result is not an exhaustive
correctness proof.

**Current E2.2f disposition:** independently accepted within bounded
standalone scope. It does not qualify production observer integration.

## 20. E2.3a production observer architecture proposal

E2.2f is independently accepted within its bounded standalone scope. The
decision retains 235 independent checks in each normal and fail-fast ASan+UBSan
campaign; nonempty accepted-recorder integration and the removed-evidence
counterexample; 18 allocation failure sites in each campaign; 62,980,096-byte
aggregate scratch payload; supplemental M4 header binding and fresh recorder
compatibility execution. No substantive validator defect was reproduced in
the tested matrix. Leak detection is not qualified. E2.2f does not qualify
production observation, and analysis eligibility remains UNKNOWN. The
accepted recorder and validator implementations remain unchanged.

E2.3a reconciled the historical preinstallation proposal against the accepted
E1/E2.2f state and current source. Source identity checks at the starting
checkout confirmed `c/qwen36.c` (`3cdf53d0f288724bdb5977ccecfc08386d2b370b`)
and `c/backend_metal.mm` (`36a3a659417654ecd2a79a4bc07da9a6c471e842`) match
the frozen E1 revision; `c/backend_metal.h` is
`ae5b27e808a99642156b5a1412e722b10ed92505`. Recorder source/header hashes are
`db9d4ee61abd9f74ce48b3afc5902747261586ca` /
`a1923bfa1c16733ffbd70d5d01fd8aed3d22462b`, matching the accepted recorder
revision. Validator source/header hashes are
`8e31d4e9a60719ce33c1819a4908b37da5f73e93` /
`161ec0c52122ebcfe4d4794b55758cc701c42fbf`, matching the accepted validator
revision. The production Makefile has no observer integration.
Current Qwen Metal IQ2 calls are synchronous and already wait; C30d records
19-region worker-body aggregates but not OS scheduled time, physical core
residency or barrier wait. Current observer ownership is thread-bound, the
producer registration limit is lifetime-scoped, collector ownership is
exclusive, and successful shutdown requires retired producers and drained
rings.

The source-bound placement matrix and proposed architecture are in
`docs/experiments/C30E_E2_3_PRODUCTION_OBSERVER_INTEGRATION_PLAN.md`. Principal
recommendations are a disabled-by-default build and runtime gate, explicit
recorder configuration, one engine-thread producer/collector for one selected
request per recorder run, fixed bounded context and sink, source-level
Qwen/Metal correlation, no added thread/wait/barrier, and
fail-open-to-inference with explicit capture loss. Later requests remain
operational with capture OFF after shutdown; multiplexed execution is
unqualified until row/request identity is supportable. The existing sink's
linear duplicate scan creates O(N²)-class collection work, so its event cap
must be approved and bounded well below the 64 MiB aggregate hard ceiling.
Keep schema-v1 GPU intervals unavailable absent qualified clock-domain
representation. Preserve the C30d 19-region semantics and keep critical-path,
recoverable-time and analysis eligibility UNKNOWN.

The plan proposes E2.3b capture foundation/lifecycle/identity, then E2.3c Qwen
logical+CPU cameras and E2.3d synchronous Metal cameras (potentially parallel
only after E2.3b freezes the shared adapter API and source ownership), E2.3e
bounded resource/integrated offline closure, and E2.3f independent installation
integrity review. The proposed aggregate capture-memory ceiling is 64 MiB,
including ring, sink, metadata and staging; exact capacities remain an
independent-review decision. Each implementation stage needs its own
authorization. E3 runtime execution remains a separate authorization.

**Disposition:** E2.3a is a review proposal, not independent acceptance. No
production implementation, build, model, service, target execution, live
observation or optimization was performed. Stop for independent architecture
review.

**Exact next entry point:** review the architecture decisions in §7 of the
plan, then issue a separate E2.3b assignment only if approved. Do not proceed
directly to implementation from this handover.

## 21. E2.3b1 generic capture adapter foundation (implementation complete, pending independent review)

### 21.1 Committed artifacts (`6ce24d116e4cf86cdb12a9ae211c354c54f556fc`)
| Artifact | Content |
|---|---|
| `c/c30e_cctv_capture.h` | Public C/C++-compatible adapter interface: config, status type, capture handle, begin/finalize/evidence-release/query entry points |
| `c/c30e_cctv_capture.c` | Adapter implementation wrapping the unchanged accepted recorder `c/c30e_cctv_observer.[ch]` |
| `tests/test_c30e_cctv_capture_fixtures.c` | Fixtures t01–t11 against the real recorder and unchanged validator |
| `tests/test_c30e_cctv_capture_compile_off.c` | Compile-disabled path fixture |
| `tests/run_c30e_cctv_capture_fixtures.sh` | Fixture runner (normal build and fail-fast ASan+UBSan) |

Protected files unchanged: recorder, validator, `c/qwen36.c`, `c/backend_metal.mm`, `c/Makefile`, existing tests.

### 21.2 Adapter contract (excerpted; source is authoritative)
- Compile gate `C30E_CCTV_ENABLED` and runtime tier gate: OFF paths make zero recorder calls, no ID generation, no clock reads, no capture allocations, no observer side effects.
- One-shot eight-state lifecycle: DISABLED → ELIGIBLE → STARTING → ACTIVE → FINALIZING → FINALIZED; UNSUPPORTED and FAILED are terminal failure outcomes. One `begin` consumes the capture opportunity; later attempts do not silently restart the recorder.
- Wrapper-level capture status is not a validator completeness verdict; a drained recorder does not prove all expected camera events were emitted.
- Evidence bundle ownership transfers fully to the caller at finalize via `c30e_cctv_capture_evidence_release`; the context no longer aliases evidence.
- Identity via `c30e_cctv_new_run_id()` plus hash mixing, independent of request payload, wire ID, model name or path. Sequence space checked against `C30E_CCTV_CAPTURE_SEQUENCE_MAX`; exhaustion stops capture qualification, never wraps identifiers or inference.
- Every lifecycle op result checked: init, context/sink allocation, producer registration, collector binding, emission, collection, retirement, unbind, shutdown. The adapter retires only producers it registers; it never retires a foreign producer, unbinds a foreign collector, or adopts an existing recorder.
- Fail-open inference; fail-closed evidence qualification.

### 21.3 Resource contract (provisional, pending independent review)
- One producer; physical ring 1,024 slots → 1,023 usable (recorder full-ring guard slot).
- Sink sized for the entire usable ring; no per-event allocation; no dynamic indexes; no runtime resizing.
- 64 MiB aggregate capture-memory ceiling (ring, sink, metadata, staging), distinct from the 64 MiB validator scratch ceiling; combined peak/lifetime ordering documented where lifetimes overlap.
- Sink linear duplicate scan gives O(N²) collection work: for N unique events, N(N−1)/2 comparisons; event cap must stay bounded well below the ceiling.

### 21.4 Qualification results
- Normal build: 11/11 fixtures PASS (t01–t11 cover compile-off/OFF paths, one-shot lifecycle, partial-init and cleanup failures, wrong-owner/existing-recorder cases, refusal/cancellation/unsupported profile/later attempts, identity uniqueness and exhaustion, ring-full/sink-full with retained loss, discard ordering, unsuccessful finalization, status-vs-completeness independence, evidence ownership/release/privacy/bounds).
- Fail-fast ASan+UBSan (macOS arm64, clang 21.0.0): 11/11 PASS, no sanitizer reports. `UBSAN_OPTIONS=halt_on_error=1`; macOS ASan does not support `detect_leaks=1`.
- Compile-off fixture: PASS under normal and ASan+UBSan.
- Build commands recorded in the fixtures runner; all build with `-Wall -Wextra -Werror`.
- Leak detection is NOT qualified.

### 21.5 Unresolved obligations carried to E2.3b2
- Sink O(N²) collection cost versus event cap — cap approval is an independent-review decision.
- Aggregate capture-memory ceiling confirmation and lifetime ordering.
- E2.3b2 production wiring: smallest Qwen lifecycle boundary (`serve_one()` enclosing `serve_one_turn()`/`q36_serve_start()` early return), request type, ownership, early-return, cleanup, mux/Clef semantics — source-bound recommendation only, no implementation.
- Makefile option, configuration fingerprint and object-dependency changes to prevent stale-object reuse across observer gate switches — documentation only in E2.3b1.

### 21.6 Entry point for E2.3b2 (not authorized)
Review the source-bound integration boundaries in the E2.3a plan and §21.5; issue a separate E2.3b2 assignment only after independent E2.3b1 review. Do not proceed into E2.3b2, production observation, model launches, or E3 runtime execution from this handover.

## 22. E2.3b1-R1 corrective development (complete, independent review pending)

R1 source checkpoint: `ab9bbd80896c82ab5a14d1a6978e5dcf3c9c9cca`, pushed
normally to `fork/feature-C30E-CCTV` and verified as the remote branch tip.
R1 preserves §21 as the historical B0 implementation record and its original
qualification claims. The reviewed B0 source at
`6ce24d116e4cf86cdb12a9ae211c354c54f556fc` was used unchanged to reproduce
the ownership failures before correction. R1 is executor-reported development
and qualification evidence only; it is not independent acceptance and does not
authorize E2.3b2.

### 22.1 Scoped changes and preserved sources

Modified:

- `c/c30e_cctv_capture.c`
- `c/c30e_cctv_capture.h`
- `tests/test_c30e_cctv_capture_fixtures.c`
- `tests/test_c30e_cctv_capture_compile_off.c`
- `tests/run_c30e_cctv_capture_fixtures.sh`
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md`

Added:

- `tests/test_c30e_cctv_capture_r1_baseline_ownership.c`
- `tests/test_c30e_cctv_capture_resource.c`
- `tests/test_c30e_cctv_capture_cpp.cpp`
- `docs/experiments/evidence/C30E_E2_3B1_R1/run-20261213T195800Z/`

The accepted recorder and validator (`c/c30e_cctv_observer.[ch]`,
`c/c30e_cctv_validator.[ch]`), `c/qwen36.c`, `c/backend_metal.mm`,
`c/colibri.c`, `c/Makefile`, accepted fixtures, and frozen E1 branch were not
modified. Other pre-existing untracked artifacts remain untouched.

### 22.2 Finding dispositions

| Finding | R1 disposition and evidence |
|---|---|
| B1-F01 — recorder ownership | Corrected: context construction is recorder-free; `begin` is the only adapter initialization boundary and passes explicit tier, byte budget, normalized ring capacity, and `max_producers=1`. An active foreign recorder is rejected before adapter mutation. The exclusive, single-serving-thread recorder-lifecycle precondition is documented in the public header because the unchanged API supplies no ownership token; the OFF check is explicitly not claimed to be a race-free lock. Source-bound baseline against unmodified B0 reproduced idle foreign-recorder adoption/shutdown, occupied producer-registry mutation, and foreign-bound collector lifecycle-counter mutation (3/3); see `baseline-ownership-reproduction.log`. R1 fixture compares the complete foreign manifest and stats before/after for all three cases. |
| B1-F02 — aggregate memory/configuration | Corrected: configuration is normalized/validated before preflight; one physical registry slot is enforced; default foundation profile remains 1,024 physical ring slots and 1,023 usable events. Recorder uses a 1 MiB explicit sub-budget; preflight charges that upper bound plus 32,256 sink bytes, 352 context bytes and 456 evidence bytes, for 1,081,640 total, below the 64 MiB ceiling. The actual manifest reports 32,912 recorder bytes. Test controls cover normalization, too-small sink/budget rejection, real staging allocation failure and zero allocations on runtime-OFF/compile-OFF paths. The actual recorder-to-sink collection timing controls run at 64/256/1,023 records; they are model-free bounded development measurements, not production request-overhead qualification. The 32,912/32,256/1,081,640 figures above are retained historical evidence but are scoped to t01's 64-slot ring; the corrected default 1,024-slot profile is recorded in §23.5. |
| B1-F03 — lifecycle/cleanup | Corrected: only ELIGIBLE begins; the attempt is consumed on all outcomes; terminal/repeated begin cannot reacquire resources. Cleanup is owner-bound and dependency-ordered (retire, discard only after retirement and under the bound collector owner, unbind, shutdown), checks results, tracks successful flags, and permits at most two explicit attempts per operation. Wrong-thread calls leave recorder counters/state untouched. Failure injection covers recorder allocation, registration, bind, collection, retirement, discard, unbind and shutdown; simulated refusals are distinguished in fixture code from actual recorder allocation-hook failures. |
| B1-F04 — status/evidence | Corrected: capture-quality loss is independent of lifecycle finalization; emission/refusal, abandonment, collection failure, overflow and actual discard are retained. Exact sink fill is not overflow; pending records and final lost counters establish overflow/discard. Evidence staging is preallocated; successful evidence owns its event buffer, full copied manifest, run-bound FINAL stats and adapter identities, and remains usable after context destruction and a subsequent recorder run. Failed shutdown does not produce FINAL evidence. The unchanged validator positive test uses independent expected producer/sequence/task identifiers, then validates after context destruction; removing the expected observation produces `EXPECTED_MISSING`. A balanced bundle with unqualified accounting authority is separately asserted as unqualified. |
| B1-F05 — identity/privacy | Corrected: public raw reserve/commit and mutable recorder-slot escape paths are removed. Only typed allowlisted TASK state emission remains. Request, forward and task scopes use checked run-local counters with reserved zero sentinels and explicit exhaustion; event request/forward/task identity is adapter-bound while run, producer, sequence and clock fields remain recorder-owned. No request payload, wire/model identifier, label, address or environment value is accepted or copied. |
| B1-F06 — interface/qualification | Corrected: evidence/API declarations are inside the header guard and `extern "C"` scope; repeated C and C++ inclusion, C implementation/C++ caller linking, and compile-disabled linking/execution without recorder symbols are controlled. Retained t01–t11 and expanded assertions cover the required ownership/lifecycle/evidence cases. The evidence package contains exact build/run commands and statuses, preflight, baseline reproduction, source and executable hashes, normal/sanitizer outputs, compile-off symbol check, resource results and output checksum manifest. Leak detection is not claimed. |

### 22.3 Bounded qualification record

Fresh resource preflight and full bounded campaign command:
`sh tests/run_c30e_cctv_capture_fixtures.sh` — exit status 0. The runner
records every exact compiler/control command and exit status in the scoped
logs and `status.tsv`. Final run: `run-20261213T195800Z`; all 14 recorded
steps passed. Baseline ownership counterexamples: 3/3 reproduced. Normal strict
fixtures: 11/11 passed. Fail-fast ASan+UBSan fixtures: 11/11 passed with
`-fno-sanitize-recover=all`,
`ASAN_OPTIONS=halt_on_error=1:abort_on_error=1`, and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. Compile-disabled
link/execution, non-test resource controls, and C/C++ interface controls all
passed. The largest measured actual recorder-to-sink transfer was 2,422,000 ns
normal and 8,651,000 ns under sanitizers at 1,023 events; these are bounded
local controls only.

The evidence root retains earlier failed/interrupted attempts rather than
overwriting them. The final successful run is distinguished by its complete
`status.tsv`, `bindings.txt`, and `evidence-output-hashes.txt`; an earlier
compile assertion and a sanitizer debug-symbol cleanup issue were corrected
and followed by complete successful reruns. The runner is invoked through
`sh` because its checkout mode is not executable. No leak-detection result is
claimed.

### 22.4 Remaining constraints and next entry point

- The unchanged recorder has no ownership token. Safe adapter lifecycle use
  therefore still depends on the documented caller-level exclusive
  serialization precondition; R1 does not claim safety against arbitrary
  concurrent external initialization/shutdown. Independent review must verify
  this precondition is supportable in the approved single-serving-thread
  architecture before any integration work.
- The 64 MiB aggregate capture ceiling is a conservative preflight bound; the
  reported profile is within it. Combined capture/evidence and offline
  validator peak lifetimes are not a production workload qualification.
- The measured collector timings do not qualify production request overhead.
  Leak detection is unavailable/unqualified.
- No production wiring, `c/Makefile` changes, target/model launches, services,
  live inspection, GPU calibration, optimization, or E2.3b2 work was done or
  authorized.
- R1 disposition remains **proposed pending independent review** for
  B1-F01–B1-F06. Independent review must inspect the source diff and bound
  evidence, preserve the unmodified B0 counterexamples, and decide whether the
  lifecycle serialization prerequisite is acceptable. Stop before E2.3b2.

**Exact next entry point:** independent review of R1 source and
`docs/experiments/evidence/C30E_E2_3B1_R1/run-20261213T195800Z/`, with special
attention to the caller-level lifecycle serialization precondition. Only
after a separate acceptance and authorization may an E2.3b2 assignment be
issued.

## 23. E2.3b1-R2 residual cleanup dependency closure (historical executor report; independently accepted within standalone scope)

R2 is a focused executor-reported corrective development checkpoint at
`aa1a70f0b9b255d73bd638f48bf87fc148f75f6e`, on the unchanged R1 source at
`ab9bbd80896c82ab5a14d1a6978e5dcf3c9c9cca`. It does not redesign the adapter,
modify the accepted recorder/validator or authorize E2.3b2. Section 22 and the R1 evidence remain preserved as historical B0/R1
records.

### 23.1 Independent architectural disposition (recorded, not self-accepted)

- B1-F01 is corrected within the documented exclusive lifecycle serialization
  precondition. The restricted single-serving-thread ownership architecture is
  approved in principle. The unchanged recorder exposes no atomic
  ownership-acquisition token, so no safety claim is made against arbitrary
  concurrent external recorder lifecycle operations; the OFF check is a
  precondition observation, not a lock. E2.3b2 must establish the precondition
  through an exhaustive production recorder lifecycle call-site audit and
  explicit ownership boundaries before wiring. The accepted recorder must not
  be modified to eliminate this restricted precondition.
- B1-F05 is corrected within the current single-request/single-forward/
  single-task foundation scope; future camera identity allocation remains a
  later implementation obligation.
- B1-F06 is substantially corrected.
- These are architect-supplied dispositions recorded here; R2 does not mark
  its own work independently accepted.

### 23.2 B1-F03 source-derived hypothesis and reproduced baseline counterexamples

Source-derived hypothesis (from `cleanup_owned()` in the R1 adapter): the
UNBIND step is gated only on `collector_bound && !collector_unbound &&
collector_is_owner()`. It does not require a successful predecessor RETIRE or
DISCARD. Consequently, when retire or discard fails while committed records
remain pending, the collector is unbound anyway; shutdown then refuses
(`BUSY` on occupied/unretired ring or `INCOMPLETE` on head != tail), and the
bounded retry cannot recover because `collector_unbound` permanently excludes
the discard path. The t10 R1 cleanup-failure controls did not discharge this
interaction because they drain the sole committed event before injecting a
single cleanup fault.

Reproduced results (not hypothesis) against unchanged R1 source extracted from
`ab9bbd80` via `git show` and built with
`clang -std=c11 -Wall -Wextra -Werror -I<TMP> -Ic -DC30E_CCTV_ENABLED=1
-DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS`, one isolated process per case
(`tests/test_c30e_cctv_capture_r2_baseline_cleanup.c <A|B|C|D>`). Exact observed
state:

| Case | finalize status / evidence | pending / outstanding | collector owner / tier | cleanup mask | shutdown refusals | bounded destroy-with-reset |
|---|---|---|---|---|---|---|
| A: multi-commit + collect fail + retire fail | 10 / none | 3 / 0 | 0 / DETAILED | 9 (RETIRE\|SHUTDOWN) | 1 -> 2 | status 10, tier DETAILED, pending 3, refused-owned-retained |
| B: multi-commit + collect fail + discard fail | 10 / none | 3 / 0 | 0 / DETAILED | 10 (DISCARD\|SHUTDOWN) | 1 -> 2 | status 10, tier DETAILED, pending 3, refused-owned-retained |
| C: fixture undersized sink + discard fail | 10 / none | 4 / 0 (committed 6, collected 2) | 0 / DETAILED | 10 (DISCARD\|SHUTDOWN) | 1 -> 2 | status 10, tier DETAILED, pending 4, refused-owned-retained |
| D: open reservation + pending + retire fail | 10 / none | 3 / 1 | 0 / DETAILED | 9 (RETIRE\|SHUTDOWN) | 1 -> 2 | status 10, tier DETAILED, pending 3 (outstanding 0 after retire retry), refused-owned-retained |

Every case returns FINALIZE_FAILED with no FINAL bundle, relinquishes collector
ownership while a discard obligation is unresolved, and cannot release the
owned recorder through the bounded destroy/retry path. This reproduces the
source-derived hypothesis; the canonical source-bound logs, commands, flags,
statuses and executable hash are recorded by the R2 runner in the scoped
evidence directory.

### 23.3 Correction implemented (executor-reported, pending review)

`cleanup_owned()` is now dependency-ordered: retire first; discard only after
retire succeeded and while this thread is collector owner; unbind only after
retire and discard both succeeded and while still owner; shutdown only after
unbind succeeded (or was not applicable). A blocked step consumes no attempt
and records no downstream failure bit; the existing two-attempt-per-operation
policy is unchanged. A later successful retry never clears a historical
failure bit, so `FINALIZE_FAILED` and the root cleanup bit persist even when
the bounded caller retry releases the recorder. When cleanup remains impossible
the owned recorder state is left explicit (`recorder_owned`, no FINAL bundle,
no automatic reinitialization). No synchronization, ownership mechanism or
recorder change was added.

Against the corrected source the same four isolated cases give: finalize
FINALIZE_FAILED with no bundle; `collector_owner=1` retained; cleanup mask
containing only the root bit (A/D retire `1`, B/C discard `2`) and no SHUTDOWN
bit; `shutdown_refusals=0`; bounded destroy-with-reset then reaches tier OFF,
collector unbound, pending 0, outstanding 0 (refuses the recorder). Permanent
regressions are t12 (all four combinations) and t13; no FINAL evidence is ever
returned on a failed finalization and inference (fail-open public status) is
not conflated with evidence qualification (fail-closed).

### 23.4 B1-F04 failure-path evidence consistency

Out-of-enum emission values (0, 200) are rejected caller misuse: no recorder
call, no emission attempt/refusal/loss counter and no quality degradation.
Defined recorder TASK states outside the adapter allowlist
(`C30E_TASK_GPU_COMPLETED`, `C30E_TASK_GPU_DISCARDED`) are omitted expected
observations: public status and quality become UNSUPPORTED, with no invented
recorder loss counter for an event never attempted. Emission loss, abandonment,
collection failure, overflow and real discard remain distinct flags.

`final_snapshot()` no longer compares two local copies of the same manifest.
Authority is the documented exclusive-lifecycle contract plus an actually
successful shutdown: it reads the recorder's own post-shutdown manifest,
verifies schema and the exact run binding observed at begin, copies that
manifest into the evidence bundle and copies FINAL stats only after successful
shutdown. No fabricated independent expectation or provenance authority is
claimed; the two-copy comparison is not presented as independent confirmation.
t13 asserts public status/quality, failure flags, cleanup mask and FINAL
snapshot availability are mutually consistent and that the post-shutdown
manifest retains the exact run binding.

### 23.5 B1-F02 resource reporting scope amendment (historical evidence retained)

The figures previously associated with the default profile — recorder manifest
32,912 bytes, sink 32,256 bytes, aggregate bound 1,081,640 bytes — are retained
as historical evidence but correctly scoped to t01's **64-slot ring** (ring 64,
sink 63, one registry slot, 1 MiB recorder sub-budget). They are not the
default 1,024-slot profile. No historical report was deleted.

A dedicated default-profile control now runs with 1,024 physical ring slots,
1,023 usable events, one producer registry slot, 1,023 sink entries and an
explicit 1 MiB recorder sub-budget. Actual measured values: recorder manifest
allocation 524,432 bytes; sink 523,776 bytes; context 352 bytes; evidence 456
bytes; conservative aggregate allocation bound 1,573,160 bytes; 64 MiB
aggregate capture ceiling 67,108,864 bytes asserted. The 64/256/1,023
recorder-to-sink collection-cost controls in t04 were repeated in the R2
campaign; their fresh timings and the R1 timings are retained in their logs
and recorded in §24. The former assertion here that caller evidence is
released before offline validation was incorrect: evidence must remain live
through validation. Corrected overlapping lifetime accounting is in §24.
No production overhead qualification is made.

### 23.6 R2 bounded qualification record (executor-reported)

Fresh resource preflight and full campaign: `C30E_R2_EVIDENCE_DIR=
docs/experiments/evidence/C30E_E2_3B1_R2/run-20261214T000000Z sh
tests/run_c30e_cctv_capture_fixtures.sh`. All 19 recorded steps exited 0
(`status.tsv`): baseline ownership 3/3 reproduced; source-bound baseline
cleanup A/B/C/D reproduced with exact pending/outstanding, ownership flags,
cleanup masks, shutdown refusals and bounded destroy/recovery state; normal
strict fixtures 13/13 (retained t01–t11 plus t12/t13); fail-fast ASan+UBSan
13/13 with `-fno-sanitize-recover=all`,
`ASAN_OPTIONS=halt_on_error=1:abort_on_error=1`,
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`; compile-disabled link and
execution plus undefined-symbol exclusion; default-profile resource control;
and C implementation/C++ caller linking and execution. Exact commands, compiler
flags, full outputs, statuses, base/R1 revision bindings, source and
executable SHA-256 hashes and a verified evidence output hash manifest are in
the evidence directory. Leak detection remains unavailable/unqualified.
The accepted recorder/validator, production sources, build system and frozen E1
branch are unchanged; only the isolated adapter, its fixtures/runner/resource
control and this handover were modified.

### 23.7 B1-F01 through B1-F06 proposed dispositions

| Finding | R2 proposed disposition (pending independent review) |
|---|---|
| B1-F01 — recorder ownership | Corrected within the documented exclusive lifecycle serialization precondition. Restricted single-serving-thread ownership approved in principle; no atomic ownership token exists in the unchanged recorder, so no safety claim against arbitrary concurrent external lifecycle operations. Recorder unchanged. |
| B1-F02 — aggregate memory/configuration | Corrected; configuration normalized before preflight, one physical registry slot, default 1,024/1,023 profile measured (524,432 recorder / 523,776 sink / 352 context / 456 evidence / 1,573,160 bound) under the 64 MiB ceiling; 32,912/32,256/1,081,640 retained but scoped to t01's 64-slot ring. Collection costs retained; no production overhead claim. |
| B1-F03 — lifecycle/cleanup | Corrected and regression-covered (t12 + source-bound A–D counterexamples): dependency-ordered retire/discard/unbind/shutdown, precedence over attempted predecessors, ownership retained on unresolved obligation, bounded retry recovery without clearing historical failures, explicit unrecovered state. |
| B1-F04 — status/evidence | Corrected and regression-covered (t13): unsupported-emission consistency, caller misuse vs recorder loss distinction, actual post-shutdown manifest/run binding as snapshot authority, no failed-finalization FINAL bundle. |
| B1-F05 — identity/privacy | Corrected within the current single-request/single-forward/single-task foundation scope; future camera identity allocation is a later implementation obligation. |
| B1-F06 — interface/qualification | Substantially corrected: declarations inside header guard/`extern "C"`, repeated and cross-language inclusion, C/C++ link and compile-disabled controls retained; leak detection not claimed. |

These are executor-proposed dispositions only and are **not** marked
independently accepted.

### 23.8 Remaining E2.3b2 obligation and stop point

Before any production wiring, E2.3b2 must establish the exclusive
single-serving-thread recorder-lifecycle precondition through an exhaustive
production recorder lifecycle call-site audit (init/shutdown,
register/retire/transfer, collector bind/unbind/collect, reserve/commit and tag
emission) with explicit ownership boundaries, and obtain independent
acceptance of R2. The accepted recorder must not be modified to remove the
restricted precondition; no atomic ownership token is available. No production
wiring, Makefile option, model launch, service, live inspection, GPU
calibration, optimization or E2.3b2 implementation was done or authorized here.

**Stop point:** executor-reported R2 checkpoint pushed for independent review.
Do not issue an E2.3b2 assignment until R2 is independently accepted and a
separate authorization is given.

## 24. E2.3b2 initial continuity and ownership-gate checkpoint (partial)

The independent reviewer has accepted E2.3b1-R2 within its isolated
standalone scope at `cf7ee619cd95f538105968c8312da874d52ea0b9` and authorized
E2.3b2 subject to the two mandatory gates. This decision supersedes the
historical pending-review and authorization statements in §23, without
changing their historical meaning. The four R1 cleanup counterexamples were
reproduced; the retained-plus-extended fixtures passed 13/13 in each normal
and fail-fast ASan+UBSan campaign, with all 19 campaign steps passing.
Production integration and leak detection remain unqualified.

At assignment start, local HEAD and `fork/feature-C30E-CCTV` both equalled
`cf7ee619cd95f538105968c8312da874d52ea0b9`; unrelated untracked artifacts
were present and remain untouched. All 13 source, header, fixture and runner
SHA-256 entries in lines 6–18 of the retained R2 `bindings.txt` were checked
against the checkout with `shasum -a 256 -c` and matched. Recorder and
validator source/header comparisons to their respective accepted commits
were unchanged; remote frozen E1 `feature-IQ2_XXS` was
`ca54aed12a9556d479917631c3cee006e0852ce8`.

The default profile measured 524,432 recorder + 523,776 sink + 352 context
+ 456 evidence = **1,049,016 bytes** allocation payload; configured
conservative bound was 1,573,160 bytes. During offline validation the
caller-owned evidence and its sink allocation must remain live. Once recorder
and context are released, retained default evidence is 523,776 + 456 =
524,232 bytes. With the accepted maximum validator scratch payload of
62,980,096 bytes, their subtotal is **63,504,328 bytes**, before event-view
arrays, independent expectation storage, findings/report storage, other caller
inputs and allocator overhead. These must be added for a real combined peak;
their actual counts and sizes depend on the validation caller. This subtotal
is not a complete peak or a combined 64 MiB ceiling guarantee.

R1 final normal collection timings at 64/256/1,023 records were
16,000/241,000/2,422,000 ns; R2 normal timings were
14,000/225,000/3,035,000 ns. See the respective `normal-fixtures.log` files
for exact commands and results. Neither set qualifies production overhead.

### Gate A: ownership audit started, not established

Read-only `git grep` over tracked `c/`, excluding the observer, adapter and
validator source/header implementations, found no direct `c30e_cctv` symbol
references. This is a useful initial search, not an exhaustive audit of
macros, wrappers, indirect references, linked modules, alternate build
configurations or thread ownership. In `c/qwen36.c`, ordinary `serve_one()`
calls `serve_one_turn()`, which can return early when `q36_serve_start()`
fails; mux calls `q36_serve_start()` separately and Clef has separate entry
points. The Makefile's `qwen36$(EXE)` rule links tier, qpack and selected
backend objects, and `BUILD_CONFIG` currently has no explicit CCTV gate.
The pilot thread is created in `qwen36.c`; the existing service/worker,
Metal and alternate entry-point paths still require exhaustive analysis.
No exclusive recorder lifecycle owner is yet established and no supported
invocation mode is qualified. Do not infer safety from the current absence of
direct references or from an OFF check.

### Gate B: ownership transfer ambiguity confirmed, not resolved

In `c/c30e_cctv_capture.c`, `c30e_cctv_capture_context_destroy()` can return
the same failure status on the `ctx->recorder_owned` retained path and after
`free(ctx)`. A production caller cannot safely determine whether it still
owns the pointer from that status, and must not dereference it to find out.
An isolated minimal pointer-to-handle or equivalent explicit release/retain
interface, including transient and persistent failure and exhausted-retry
regressions, remains necessary. Preserve R2 dependency ordering; commit and
push that hardening separately before any production wiring.

### Stop and resume

This is a partial documentation and initial audit checkpoint only: no
production, adapter, fixture, build-system or evidence files were changed;
no new tests or production builds were run. Finish gate A and gate B, record
their evidence and checkpoints, and only then implement the authorized minimal
build gate and lifecycle wiring, followed by the full requested offline
qualification. All E2.3b2 work remains proposed pending independent review;
E2.3c, model launches, services and production binary execution are not
authorized by this checkpoint.

## 25. E2.3b2-G1 ownership gates (partial continuation)

Starting HEAD and remote tip were both
`e53da1c2f0b331cdf86781fd01bb395d193c5813`. The separately accepted R2
adapter, existing resource accounting and protected identities recorded in
§24 were not re-investigated. This assignment does not authorize Qwen or
Makefile modifications. Neither gate is closed at this checkpoint.

### Gate A — additional source-bound observations, audit incomplete

`c/qwen36.c:12747-12777` dispatches the single-slot ordinary request at
`serve_one` and Clef at `clef_serve_one`; `:12654-12745` uses a distinct mux
loop. `:11769-11813` shows that request admission is not synonymous with
function entry: tokenization, vision checks and budget refusal precede
`ACCEPT`. `:12026-12034` returns early from the ordinary path on failed
`q36_serve_start`. The source has a pilot `pthread_create` at `:2221` and
many OpenMP regions; their presence does not alone establish or disprove
exclusive recorder ownership. `c/Makefile:1420-1473` describes qwen36's
separate CUDA tier and Metal qpack object paths and its actual link rule.

| Entry point | Observed dispatch / proposed capture disposition | Remaining proof |
|---|---|---|
| Single-slot ordinary text | `serve_loop` calls `serve_one` synchronously; candidate serving-thread lifecycle boundary | Establish caller thread from full startup path, request type and every exit; audit all linked code and possible competing operations before proposing authority. |
| Mux | Separate `serve_mux`, including direct `q36_serve_start`; unsupported for first profile | Verify selected configuration and exclusion path. |
| Clef | Separate `clef_serve_one`; unsupported for first profile | Verify all alternate entry points and explicit disposition. |
| CLI, service, alternate model, image | Not qualified for the first profile | Trace exact dispatch and threads; do not assume ordinary request implies text-only. |

The preliminary search and these references are not an exhaustive closure
of function pointers, wrappers, dynamically selected backends, linked modules,
thread creation, teardown or alternative entry points. Neither the absence
of direct matches nor OFF-then-init is a recorder ownership token. Gate A
remains **not established**, not an independently established architectural
conflict; no production modification is permissible until it is established.

### Gate B — source-bound ambiguity reproduced; correction outstanding

`tests/test_c30e_cctv_capture_g1_baseline_destroy.c` was compiled against
the unchanged adapter extracted from `cf7ee619cd95f538105968c8312da874d52ea0b9`;
the source SHA-256 was
`f2bd0ec72153d267686e1215da9ffd9fefc694c6e11762736576e1903484e830`.
The simulated collector/retire faults are adapter fixture injections, not
actual recorder failures. Two separate processes yielded the same
`FINALIZE_FAILED` (`10`) from destroy, while the first released the recorder
and the second retained collector ownership and one pending event. No freed
pointer was dereferenced and the retained case exited in its own process:

```
case=released finalize=10 evidence=none destroy=10 tier=0 collector_owner=0 pending=0 outstanding=0
case=retained finalize=10 evidence=none destroy=10 tier=2 collector_owner=1 pending=1 outstanding=0
```

Both executions exited 0. Exact build command, executed from repository root:
`clang -std=c11 -Wall -Wextra -Werror -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS c/c30e_cctv_observer.c /private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/g1-baseline-capture.c tests/test_c30e_cctv_capture_g1_baseline_destroy.c -lpthread -o /private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/g1-baseline-destroy` (exit 0);
the source was extracted with `git show cf7ee619cd95f538105968c8312da874d52ea0b9:c/c30e_cctv_capture.c`.
The executable SHA-256 was
`991b7d37b882acf49271fdd40ea2cde9ae24ed28aed967f55c39ee31b89a03b7`;
fixture SHA-256 was
`fc6882eea96f6882bbde2132a0a02b13c04a2120935a285a173e3843e410c8e3`.
Each run used that executable with argument `released` or `retained`.

Gate B remains **open**: the pointer-to-handle interface and all requested
release/retention, wrong-thread, OFF, persistent failure and repeated-destroy
regressions have not been implemented or qualified. No claim is made that
these initial baseline runs constitute the requested full qualification.
No adapter implementation, production source, build system, recorder or
validator was changed. Finish the exhaustive Gate A audit and the isolated
Gate B correction and full evidence campaign, and stop for independent
review before production wiring.

## 26. E2.3b2-G1B explicit context ownership transfer (proposed pending independent review)

Starting local and verified remote HEAD were
`862aac734aef5e8c4b92653775361fe44f43ebb3`. The §25 R2-source baseline
counterexample and its old-interface harness remain unchanged. Gate A was
outside this assignment and remains unestablished.

The adapter destroy interface now takes `c30e_cctv_capture **handle`. A null
argument is INVALID_STATE; a pointer to a null handle is an idempotent OK.
The disabled singleton clears the caller handle and returns DISABLED without
recorder calls, allocation or free. When destruction frees the context it
clears the handle, including after a prior cleanup failure; the returned
status still conveys the historical capture failure or quality. If recorder
ownership remains unresolved or an owned context is accessed from the wrong
thread, the handle remains unchanged and valid. No pointer dereference after
free is needed to determine ownership. R2 cleanup ordering, historical mask
and bounded attempts are unchanged; there is no forced free or reinit.
Current standalone callers were migrated; historical R1/R2 baseline harnesses
still compile against their extracted historical headers and implementations.

Future production callers must distinguish status from handle ownership:
retain usable finalized evidence through offline validation, including degraded
evidence; report unavailable or failed capture separately from inference; on
failure with a cleared handle record the failure without retaining the context;
on an unchanged handle retain explicit ownership, disable any later capture
attempt and continue inference without observation. Do not forget, reuse or
automatically reinitialize an unresolved recorder. No production caller was
implemented here.

Fresh preflight and qualification used
`C30E_R2_EVIDENCE_DIR=docs/experiments/evidence/C30E_E2_3B2_G1B/run-20261214-g1b-final sh tests/run_c30e_cctv_capture_fixtures.sh`
(exit 0). All 19 recorded build/control steps passed, including strict normal
and fail-fast ASan+UBSan **14/14** groups (13 retained plus t14), compile-off
link/execution and undefined-symbol exclusion, C/C++ interface linkage and
resource controls. t14 verifies successful and degraded release, preserved
evidence, null/repeated destroy, transient recovery with failure status and
cleared handle, plus a process-isolated persistent failure with an unchanged
handle after the bounded retry is exhausted. The test-only pending-injection
check verifies a further destroy cannot invoke another retirement attempt.
Existing wrong-thread and runtime-OFF fixtures assert handle retention and
clearing respectively. Simulated adapter faults are not claimed to be real
recorder failures. Leak detection remains unqualified.

The initial successful `run-20261214-g1b` preceded the extra test-only
exhaustion assertion; the final run binds the final source and is the
qualification result. Both evidence directories are preserved. The final
`evidence-output-hashes.txt` was checked with `shasum -a 256 -c` and all
listed artifacts matched; commands, statuses, preflight, outputs and source
and executable hashes are retained there. The pre-existing runner also
re-executed its historical B0/R1 counterexamples; the G1B-specific ambiguity
was not redundantly re-investigated. No production executable/model was run.

This is executor-proposed Gate B closure, not independent acceptance. Gate A
and all production integration obligations remain open; stop for review.

## 27. E2.3b2-G1B independent acceptance (recorded)

The independent reviewer accepted G1B at
`9edb35ef1ca15818b902ad4a588b4f1a334cb923`. Accepted facts: strict normal and
fail-fast ASan+UBSan fixtures were 14/14 in each campaign; all 19 qualification
campaign steps passed; the pointer-to-handle ownership transfer is accepted;
bounded cleanup and historical failure preservation were maintained. Production
integration and leak detection remain unqualified. This decision supersedes
the executor-proposed disposition at the end of §26 without changing its
historical meaning. Gate B is closed; §25's Gate B "open" status is historical.

## 28. E2.3b2-G1A exclusive production recorder lifecycle audit (proposed pending independent architectural review)

Starting local and verified remote HEAD were both
`9edb35ef1ca15818b902ad4a588b4f1a334cb923`. This was a read-only source
investigation. No build, model launch, service, production execution or
implementation was performed; only this handover document was modified.

### 28.1 Precise ownership question

The accepted recorder has no atomic ownership-acquisition token.
`c30e_cctv_init` (`c/c30e_cctv_observer.c:190-300`) returns `C30E_CCTV_OK` when
`g_life != LIFE_OFF || g_initialized` (`:193-196`); two callers could each
believe they acquired the recorder. The adapter header states the precondition
(`c/c30e_cctv_capture.h:4-12`): the caller must exclusively serialize all
init/shutdown/register/retire/bind/unbind operations, and observing OFF before
initialization is the ownership boundary, not a lock or token. The adapter's
`c30e_cctv_capture_begin` (`c/c30e_cctv_capture.c:521-613`) sets the owner
thread (`:532-533`), checks OFF (`:537-542`), calls init (`:558`), marks
`recorder_owned` (`:564`), registers a producer (`:582-592`) and binds the
collector (`:594-604`). The recorder is a process-global singleton (`g_tier`,
`g_rings`, `g_manifest`, `g_final_stats` are file-static). Successful shutdown
resets tier OFF, `g_life = LIFE_OFF`, `g_initialized = false`
(`c30e_cctv_observer.c:370-376`), so the singleton can be re-initialized and a
prior final snapshot invalidated (`:34-39` of the header). Therefore the
requirement to prove is: exactly one caller performs the full lifecycle at one
synchronous point, with a process-level one-shot guard preventing a second
cycle, and no other compiled unit or thread has recorder authority.

### 28.2 Build dependency closure of `qwen36$(EXE)`

The actual rule is `c/Makefile:1472-1473`: one `$(CC)` command compiles
`qwen36.c` with `QWEN36_TIER_OBJ` (`qwen36_tier.o`, or empty),
`QWEN36_QPACK_OBJ` (`qwen36_qpack.o qpack.o` only when `METAL=1`,
`:1456-1469`), `CUDA_OBJ`, `METAL_OBJ` and `VK_OBJ`. A tracked-source scan for
`c30e_cctv` over `c/*.{c,h,mm,cpp,cu,cuh}` matched exactly six files: the
adapter, observer and validator implementations and headers. No production
unit (`qwen36.c`, `qwen36_tier.c`, `qwen36_qpack.c`, `qpack.c`,
`backend_metal.mm`, `colibri.c`, `vk_tier.c`, CUDA chain headers) contains any
`c30e_cctv` reference; no header included by `qwen36.c` pulls in the adapter or
observer headers; there is no `dlsym`/`GetProcAddress`/`dlopen` in `qwen36.c`;
and no recorder lifecycle symbol reference exists outside those six files. The
Makefile has no `C30E_CCTV` or `C30E_CCTV_ENABLED` reference and `BUILD_CONFIG`
(`:905-922`) has no CCTV field. The compile gate
`C30E_CCTV_COMPILE_ENABLED` is 1 only if `C30E_CCTV_ENABLED` is defined nonzero
(`c30e_cctv_observer.h:439-448`), so the adapter currently compiles out even if
linked. `qwen36.c`'s similarly named includes (`c30e_prefill_capture.h`,
`c30e_qual_capture.h`, `c30e_e1_iq2_*`) are E1 computational/qual cameras, not
the CCTV recorder. Conclusion: the current `qwen36$(EXE)` closure contains
zero recorder lifecycle callers; the absence is established by build-target
and symbol-reference inspection, not by direct grep alone. Alternate targets
that consume `qwen36.c` as an extra source (`qwen36_qpack_metal_test`,
`qwen36-canonical$(EXE)`) are test/diagnostic executables, excluded from the
production profile.

### 28.3 Execution and thread ownership of ordinary serving

`main()` (`c/qwen36.c:13123`) selects, after model and tier initialization,
`SERVE=1` → `serve_loop(&m)` (`:13702-13705`), which is a synchronous call on
the main thread and does not return in steady state. `CLEF_RECORDS`/
`CLEF_TOKENIZE` route to `q36_clef_test_modes` (`:13698-13701`) and the CLI
`is_ref` path is a separate argv branch (`:13266-13305`, `:13719+`).
`serve_loop` (`:12747-12778`) dispatches `g_q36_mux_slots > 1` to `serve_mux`
(`:12763`), and otherwise loops: `r == 2` → `serve_one` (`:12775`),
`r == 3` → `clef_serve_one` (`:12776`). `serve_one` calls `serve_one_turn`
synchronously (`:12189-12192`); `serve_one_turn` calls `q36_serve_start`
(`:12034`) and runs generation on the same thread. The only `pthread_create`
in `qwen36.c` is the pilot prefetch worker (`:2217-2226`), created during model
setup; it performs expert prefetching and has no recorder reference. The many
OpenMP regions are compute kernels; `vk_tier.c` has an uploader thread
(`:3063`), also with no recorder reference. `atexit` registrations in
`qwen36.c` (`:722`, `:13094`, `:13099`, `:13438`, `:13557`, `:13639`,
`:13684`) are IQ2/Vulkan/Metal/quant teardown, none CCTV. Thus, in the selected
single-slot serving path, every recorder operation would occur on the main
serving thread; pilot, OpenMP, uploader and Metal threads have no recorder
authority because no compiled unit they execute contains a recorder symbol
reference. This is a synchronous-invocation and static-reference finding, not
a runtime thread-identity qualification.

### 28.4 Admission versus entry; one-shot consumption

`serve_read_req` (`c/qwen36.c:11484-11580`) returns `2` for `SUBMIT`, `3` for
Clef `DECIDE`, `4`/`5` for `CANCEL`/`STOP`, `0` for an IMAGE frame or malformed
command, `-1` for fatal/EOF; `serve_loop` retries on `0/4/5` and returns on
`< 0`. A vision request is not a separate dispatch code: an `IMAGE` frame sets
`g_pending_image.present` (`:11504`), and the following `SUBMIT` returns `2`.
`q36_serve_start` (`:11773-12025`) tokenizes, then refuses before admission
when an image is present without a vision tower (`:11785-11788`), on `BAD_IMAGE`
(`:11791-11798`) or on `CONTEXT_EXCEEDED` (`:11804-11807`); it emits
`ACCEPT` only at `:11813` and returns 1 only at `:12023`. Cancellation during
prefill still returns 0 after `ACCEPT` (`:11987-11995`). Therefore request
entry (`serve_one` call) is not admission: `ACCEPT` at `:11813` is the existing
admission marker. If the future caller begins a capture at request entry, a
rejected request would consume the single process-level capture opportunity
without an admitted request; to avoid that, the lifecycle boundary should be
placed at/after `ACCEPT`. The future implementation must finalize on every
post-ACCEPT exit path, including the late-cancellation return at `:11995`.

### 28.5 Supported and excluded execution modes (source-bound predicates)

| Mode | Existing predicate | Disposition |
|---|---|---|
| Ordinary single-slot text serving | `SERVE=1` (`:13702`), `g_q36_mux_slots == 1` (`:12763`), `serve_read_req == 2` (`:12775`), `!g_pending_image.present` (`:11783`) | Supported profile |
| Mux serving | `g_q36_mux_slots > 1` (`:12750`, `:12763`) → `serve_mux` | Excluded |
| Clef `DECIDE` | `serve_read_req == 3` (`:11523`, `:12776`), `g_clef` guard (`:11507`); `CLEF_RECORDS`/`CLEF_TOKENIZE` (`:13698`) | Excluded |
| Vision/image request | `g_pending_image.present` (`:11504`, `:11783`) and `m->vis_ready` (`:11785`) | Excluded |
| CLI / reference inference | `is_ref` argv branch (`:13266`, `:13719`), no `SERVE=1` | Excluded |
| Alternate engines | Other `serve_loop` definitions in `olmoe.c`, `qwen38.c`, `kimi_k3.c`, `inkling.c`, `mimo.c`, `glm53.c`, `deepseek_v41.c`, `qwenimage.c` — separate executables | Excluded |
| CUDA / Metal / Vulkan / qpack tier variants | `CUDA_OBJ`/`METAL_OBJ`/`VK_OBJ`/`QWEN36_QPACK_OBJ` in `:1472-1473`; `g_cuda_chain`, `g_vk_chain`, `QWEN36_QPACK` | Excluded from first profile unless separately audited; none references the recorder today |

Distinguishing entry from admission (`:11813`) and the one-shot consumption of
a rejected-but-selected request are obligations for the future caller, not
implemented here.

### 28.6 Future caller contract (smallest safe lifecycle boundary)

The smallest safe boundary is one process-level capture on the main serving
thread, consuming a single one-shot opportunity. The future implementation
must: (1) establish the compile gate by adding a `C30E_CCTV_ENABLED` build
option and linking the accepted adapter and observer objects into
`qwen36$(EXE)` exactly once; (2) check the runtime gate (`SERVE=1`, mux == 1,
`r == 2`, no pending image) and consume the process-level one-shot flag;
(3) construct and `c30e_cctv_capture_begin` after `ACCEPT` (`:11813`), never
before the ownership boundary is confirmed; (4) observe task states only on the
owner thread; (5) `finalize` or `abandon` on every post-admission exit,
including late cancellation (`:11995`), keeping caller-owned evidence live for
offline validation; (6) release via pointer-to-handle
`c30e_cctv_capture_context_destroy(&handle)`; (7) when the handle is unchanged,
retain explicit ownership, disable all further observation and continue
inference without observation; (8) never forget, reuse or reinitialize an
unresolved context, and never reset production retry counters; (9) preserve
inference behaviour and the wire protocol (READY/CAPS/STAT/ACCEPT/DATA/DONE/
PROF/CANCELLED) unchanged — evidence flows offline, not to stdout. Necessary
lifecycle markers (compile/runtime gate, one-shot flag, admission marker) are
distinct from the E1 computational cameras, which remain outside E2.3b2.

### 28.7 Source-bound ownership matrix

| Path (file/function) | Calling thread | Recorder authority | Disposition | Evidence | Remaining uncertainty |
|---|---|---|---|---|---|
| `qwen36.c:13704` main → `serve_loop` | main | future single owner | Supported boundary | synchronous call, steady-state loop (`:12747-12778`) | runtime thread identity under real gateway not yet qualified |
| `qwen36.c:12775` `serve_one` → `:12189` → `serve_one_turn` → `q36_serve_start` | main | future single owner (after `ACCEPT`) | Supported | `:11813` admission; `:12034` synchronous start | finalize on all post-ACCEPT exits is an I1 obligation |
| `qwen36.c:12763` `serve_mux` → `q36_serve_start` | main | none | Excluded | `g_q36_mux_slots > 1` predicate | no runtime config audit in this read-only scope |
| `qwen36.c:12776` `clef_serve_one`; `:13700` clef modes | main | none | Excluded | `serve_read_req == 3`, `g_clef` (`:11507`, `:11523`) | alternate entry points remain unexercised |
| `qwen36.c:11783` pending image / `m->vis_ready` | main | none | Excluded | `g_pending_image.present` (`:11504`) | — |
| `qwen36.c:2217-2226` pilot `pthread_create`; OpenMP regions; `vk_tier.c:3063` uploader | worker threads | none | No recorder authority | zero `c30e_cctv` references in any linked unit | dynamic third-party code not part of this build closure |
| `c30e_cctv_capture.c` adapter lifecycle | owner thread only | init/register/bind/shutdown/unbind | Gated, not wired | `:521-613`; `c30e_cctv_capture.h:4-12` | one-shot guard and build gate are future I1 work |
| `atexit` handlers `qwen36.c:722,13094,13099,13438,13557,13639,13684` | process exit | none | No recorder authority | all are IQ2/VK/Metal/quant teardown | — |

### 28.8 Gate A disposition

**Proposed disposition A — ownership precondition established for an
explicitly bounded production profile.** The bounded profile is: the
`qwen36$(EXE)` target (`c/Makefile:1472-1473`) with a new
`C30E_CCTV_ENABLED` compile gate, `SERVE=1`, `g_q36_mux_slots == 1`, a single
`SUBMIT` text request with `!g_pending_image.present`, and no Clef/CLI/alternate
engine. The supporting facts are: zero recorder lifecycle callers in the
current build closure (§28.2); a single synchronous main-thread serving path
(§28.3); all other threads and units lacking recorder references (§28.7); and
an existing admission marker (§28.4). The precondition is realized only if the
future I1 wiring places all lifecycle operations at one point on the serving
thread with a process-level one-shot guard, exactly as §28.6 specifies. This is
a static, source-bound architectural finding, not a runtime proof; the
architectural conflict of disposition C is not demonstrated, and the missing
evidence of disposition B does not block the bounded profile. No implementation
was introduced to manufacture this result.

If this disposition is independently accepted, the subsequent **E2.3b2-I1**
assignment is scoped to: entry point `c/qwen36.c:12775-12776` single-slot
`serve_loop` branch, with `c30e_cctv_capture_begin` placed at/after the
`ACCEPT` marker (`c/qwen36.c:11813`) and pointer-to-handle destroy at turn
completion, plus the minimal `C30E_CCTV_ENABLED` gate and adapter/observer link
addition in `c/Makefile`. Authorized source scope: `c/qwen36.c` and
`c/Makefile` only, reusing the accepted adapter, recorder and validator
unchanged. No E2.3c, model launch, service or optimization is authorized by
this disposition. Stop for independent architectural review.

## 29. E2.3b2-I1 controlled production integration (in progress)

The independent architect accepted Gate A for the restricted single-serving-
thread profile and Gate B at `9edb35ef1ca15818b902ad4a588b4f1a334cb923`.
Recorder lifecycle serialization must be realized by the implementation;
OFF-then-init is not an atomic token. General concurrent ownership and
production runtime behaviour remain unqualified. The authorized profile is
the CPU-only `qwen36$(EXE)` ordinary `SERVE=1`, single-slot, text SUBMIT path,
no pending image, no Clef, one selected attempt per process. Mux, vision,
Clef, CLI, alternate engines, diagnostics and accelerated configurations are
excluded from observation only; inference behavior is unchanged.

### 29.1 I1 checkpoint 1 — build-gate integration

At start, local and remote HEAD were
`6673fd7d889c88c82a02720ad93cbc5fe65276a0`. The `C30E_CCTV_ENABLED` Makefile
gate is default-off, validates 0/1, and rejects enabled accelerated backend
configurations. It is included in `.build-config`; enabled builds define
`C30E_CCTV_ENABLED=1` and link the observer and adapter exactly once only into
`qwen36$(EXE)`. Separate object rules list implementation/header dependencies
and `.build-config`; validator remains unlinked. The other engine targets,
existing disabled CPU/Metal builds and protected files are unchanged.

This is a partial build-gate checkpoint only. Isolated build-artifact,
OFF→ON→OFF stale-object and actual symbol-closure controls are outstanding,
as are production wiring and integration qualification. No production
executable was run. The changes and evidence for this checkpoint are recorded
at the build-gate commit in git history; continue to §29.2 without staging
unrelated working-tree artifacts.

### 29.2 I1 checkpoint 2 — minimal production lifecycle wiring

`c/qwen36.c` now has a compile-gated, process-static selected-attempt
boundary. Runtime opt-in is exactly `C30E_CCTV=1`; selection occurs only when
the actual `SERVE` predicate (`SERVE[0] == '1'`) is active, neither Clef
diagnostic environment is present, `g_q36_mux_slots == 1`, `g_clef == 0`,
there is no pending image, and `serve_read_req` returned `r == 2` for ordinary
SUBMIT. The opportunity is consumed there before `serve_one`, but context
construction and adapter begin happen only after `q36_serve_start` emits and
flushes its existing `ACCEPT`. A pre-ACCEPT rejection records an internal
not-admitted disposition and performs no adapter or recorder operation. The
one-shot cannot migrate to a later request.

Lifecycle finalization is after the unchanged `serve_one` call, preserving its
`q36_unpark()` behavior. Prefill/decode cancellation uses adapter abandon and
is not labeled computational completion; STOP and ordinary terminal outcomes
use finalize. The only emitted TASK states are CREATED, BEGIN and END, which
the accepted adapter supports; unsupported CANCELLED/COMPLETED states are
not fabricated. Begin, finalization, quality and destroy statuses are held
independently. If destroy leaves the pointer non-NULL, it remains in a static
process-owned slot and all future observation is disabled. Finalized evidence
is bounded by adapter limits, remains static/process-owned through process
exit and is released explicitly on the main serving thread after `serve_loop`
returns. No `atexit` callback, evidence
export, validator, diagnostic output or prompt/request/token data was added.
No inference path, output protocol, kernel, scheduler or backend selection was
changed.

The supported `C30E_CCTV_ENABLED=1` CPU-only target compiled and linked in an
isolated temporary source tree using:
`make -C /private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/i1-enabled-build/c qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0`
(exit 0). Only existing deprecation/unused warnings were emitted. This was a
build, not execution. The production executable remains unrun. Runtime gate,
selection, all exit outcomes, persistent retention and isolated OFF→ON→OFF
build controls are qualified in §29.3.

### 29.3 I1 checkpoint 3 — integrated offline qualification (proposed pending review)

Fresh isolated campaign command:
`C30E_I1_EVIDENCE_DIR=docs/experiments/evidence/C30E_E2_3B2_I1/run-20261214-i1-final c/tests/run_qwen36_cctv_lifecycle.sh`
(exit 0). All **38/38** steps passed. This includes a default-off Qwen build
with no CCTV symbols; explicit OFF→ON→OFF rebuild and symbol controls;
invalid-value, accelerated-variable and accelerated-compile-flag rejection;
and a disabled `METAL=1` qwen36 build with no CCTV symbols. The enabled
CPU-only qwen36 target compiled and linked. No generated qwen36 executable
was run. The final `status.tsv` lists all commands' statuses; exact source,
header, test-executable and per-mode qwen executable SHA-256 bindings are in
`bindings.txt` and `gate-executable-hashes.txt`. The campaign's output
manifest passed `shasum -a 256 -c`.

The model-free lifecycle executable includes `qwen36.c` with its real
selection/admission/finalization helpers, test-only seam functions, and the
unchanged adapter/recorder compiled with test hooks only in this harness.
Twelve isolated cases each passed strict normal and fail-fast ASan+UBSan:
runtime OFF/no adapter allocation, unsupported CLI/Clef/mux/image exclusion,
selected pre-ACCEPT rejection, successful acceptance, cancellation, STOP,
degraded evidence, context allocation failure, recorder-init failure,
transient cleanup failure with historical status and cleared handle, persistent
cleanup failure with matching failure status and retained static handle, and
evidence release at the main-thread serving boundary. A subsequent eligible
SUBMIT cannot restart the consumed opportunity. Leak detection was explicitly
disabled for sanitizer execution because the persistent-retention case
intentionally exits with a bounded process-owned context; leak detection
remains unqualified. No inference/protocol execution was performed; unchanged
wire text and inference control paths were checked by source diff, not runtime.

The accepted 14-group adapter suite was freshly rerun separately:
`C30E_R2_EVIDENCE_DIR=docs/experiments/evidence/C30E_E2_3B2_I1/adapter-regression-run-20261214 sh tests/run_c30e_cctv_capture_fixtures.sh`
(exit 0). All 19 runner steps passed, including 14/14 normal and 14/14
fail-fast ASan+UBSan, compile-off/no-symbol control, resource controls and
C/C++ linkage controls. Both evidence manifests were verified with
`shasum -a 256 -c`; all listed files matched. The fresh preflight,
complete command/output logs, statuses and bindings are retained in the two
scoped evidence directories.

Qualification iteration failures and resolutions: the initial OFF→ON symbol
control caught a same-tick `.build-config` timestamp case where qwen36 could
remain stale. The gate now attaches a phony prerequisite only when the
fingerprinted configuration changes, forcing qwen36 relink and enabled CCTV
object rebuild; the final rapid OFF→ON→OFF checks pass with OFF executable
hashes identical and ON hash distinct. An initial strict harness build treated
existing recorder `ATOMIC_VAR_INIT` deprecation pragmas as errors; the harness
suppresses only existing deprecated/unused warning classes and keeps `-Werror`
for other diagnostics. Initial harness assertions incorrectly expected the
selected flag to clear at ACCEPT and assumed a persistent failure from a
one-shot test injector; both controls were corrected, with a test-only
re-injection between finalize and destroy to exercise the production retained-
handle branch. Production retry policy/counters were not reset. An `atexit`
release callback was removed to honor the no-callback constraint; evidence is
instead explicitly released when the main serving thread returns from
`serve_loop`. The failed exploratory attempts were not qualification results;
the final evidence set is the superseding campaign.

Final I1 disposition is executor-proposed complete, pending independent review.
Gate A/B acceptance is recorded above; production runtime behaviour, real
gateway protocol noninterference, leak detection and E2.4 evidence export
remain unqualified. No computational cameras, trace export, online validation,
model launch, service operation, optimization or accelerated observation was
performed. Stop for independent review.

### 29.4 I1-F01 through I1-F04 corrective qualification (E2.3b2-I1-R1)

E2.3b2-I1-R1 closes the demonstrated I1 residuals narrowly; disposition
remains executor-proposed complete pending independent review.

**I1-F01 — target-private build isolation.** `QWEN36_CFLAGS` no longer carries
the CCTV compile gate. Production CCTV objects use private
`qwen36_c30e_cctv_*` names and receive `C30E_CCTV_ENABLED` only in the
authorized `qwen36` link/build path and dedicated lifecycle harness.
Manual production test-hook definitions are rejected. A phase2 test, Qwen38,
and disabled ordinary targets were verified not to acquire CCTV symbols.

**I1-F02 — durable target-specific configuration.** The CCTV state is bound
to `.c30e-cctv-build-config` and a successful `qwen36` link updates the stamp.
Dry-run or unrelated invocations do not consume it. OFF→ON→OFF, existing/
missing private objects and excluded/disabled builds are covered by the scoped
isolated runner. Build failures do not update the successful-config stamp.

**I1-F03 — source-bound lifecycle qualification.** Real prefill and decode
control call paths share small outcome helpers with the ordinary terminal
return. The harness extends the twelve retained controls with prefill
cancel/STOP, decode cancel/STOP and ordinary-terminal focused regressions.
These are model-free source/compile-gated controls, not runtime proof at a
real model or gateway. Initialization/ACCEPT, cancellation, STOP, failure,
quality, finalization and ownership dispositions remain separate. Runtime
OFF, unsupported modes and selected-attempt consumption remain protected.
External evidence export and external capture status are not implemented.

**I1-F04 — runner evidence integrity.** Builds and model-free executions use
bounded Python timeouts, timeout/exit dispositions are retained, symbol
inspection requires successful `nm`, production presence/absence and fixture
hook absence are asserted, and the integration build includes
`-fno-sanitize-recover=all` with halt-on-error. Successful evidence asserts
the exact three TASK identities (`CREATED`, `BEGIN`, `END`), counts,
quality/accounting fields and final snapshot binding rather than pointer-only
availability. Evidence and bindings are manifest-verified.

Fresh R1 evidence:
`docs/experiments/evidence/C30E_E2_3B2_I1/run-20261214-i1-r1-final`
and adapter regression
`docs/experiments/evidence/C30E_E2_3B2_I1/adapter-regression-run-20261214-r1`.
The final runner reported all lifecycle/build controls pass in normal and
fail-fast ASan+UBSan campaigns; the adapter campaign retained 14/14 fixture
groups. Isolated disabled CPU and Metal builds passed. Runtime model/service
execution, real gateway noninterference, leak detection and production
ownership remain unqualified.

I1-R1 development/evidence commit: `0b11018243403c411453ca9f03691bf07037798c`.

### 29.5 I1-F01 through I1-F04 residual closure (E2.3b2-I1-R2)

E2.3b2-I1-R2 is executor-proposed complete pending independent review.

**I1-F01 residual — compile-flag safeguards.** The Makefile rejects external
`-DC30E_CCTV_ENABLED...` definitions and bare or valued CCTV test-hook
definitions. The dedicated lifecycle harness remains the only authorized
direct test-hook build; it does not enter production targets or excluded
engines. Qwen38 and the phase2 test retain their compatibility controls.

**I1-F02 residual — durable configuration.** Private CCTV objects now track
`.build-config` and the target-private CCTV stamp. `EXTRA_CFLAGS` and
`EXTRA_LDFLAGS` participate in the effective build fingerprint. Fresh isolated
controls cover unrelated-target and dry-run transitions, forced failed enabled
build/retry, missing private objects, existing reuse, and effective compile-
flag change. Every applicable rebuild checks executable symbols.

**I1-F03 residual — outcome preservation.** The ordinary terminal return is
now a no-override finalization boundary. STOP/CANCEL outcomes and
`START_FAILED` are preserved separately from capture quality, finalization and
ownership status. Focused controls cover decode/prefill outcomes and
allocation/init failure followed by normal, STOP or cancellation; subsequent
requests remain excluded. These remain model-free static call-site controls,
not real model-path runtime qualification (E3 remains deferred).

**I1-F04 residual — evidence integrity.** R1's final manifest is not retro-
fabricated: its original `.log` artifacts absent from the R1 committed tree
are not claimed as recovered R1 evidence. R2 creates a fresh scoped campaign
with complete `.log`, status, symbol, hash and manifest artifacts. The
successful lifecycle fixture asserts full manifest/snapshot run-ID binding,
request/forward/task identity, contiguous recorder producer sequence and
zero-loss final accounting. The manifest is verified by committed hashes.

Fresh R2 evidence:
`docs/experiments/evidence/C30E_E2_3B2_I1/run-20261214-i1-r2`
and
`docs/experiments/evidence/C30E_E2_3B2_I1/adapter-regression-run-20261214-r2`.
Normal and fail-fast ASan+UBSan lifecycle/build controls pass. The adapter
campaign retains 14/14 normal and fail-fast groups. Runtime model/service,
real gateway, leak detection and E3 production runtime remain unqualified.

I1-R2 development/evidence commit: `dcbc791522292b8836c37d6c452b387437ebc5ab`.

**E2.3b2-I1-R3 — final build qualification closure.** R3 addresses the
remaining I1-F02 build controls and makes the requested lifecycle assertions
explicit. The I1-F02 disposition is executor-proposed complete within this
offline scope, pending independent review; no work here is independently
accepted.

The successful-link stamp now fingerprints the CCTV gate, compiler, effective
Qwen36 compiler flags and effective Qwen36 linker flags. Enabled builds link to
a target-local temporary executable and replace `qwen36` only after a
successful link; this preserves an existing OFF executable and leaves the
successful-configuration stamp unchanged on a failed ON link. The initial R3
attempt exposed the original linker behavior that removed that executable.
That failed run is retained locally at
`docs/experiments/evidence/C30E_E2_3B2_I1/run-20261214-i1-r3`; its
`failed-enabled-retry` control is nonzero and it has no qualification manifest.
It is a local failure record, not part of the committed qualification run.

Two intermediate passing campaigns (`run-20261214-i1-r3-final` and
`run-20261214-i1-r3-verified`) were superseded after `git diff --check`
identified trailing whitespace in the recorded effective-configuration stamp
and raw build/link logs. The fingerprint and affected Make recipes now strip
only boundary whitespace; the failed-link probe uses a missing library to
retain a clean, complete diagnostic. These intermediate outputs remain
local-only diagnostics, not qualification evidence.

The final campaign is
`docs/experiments/evidence/C30E_E2_3B2_I1/run-20261214-i1-r3-verified-clean`.
Its 76 status entries all pass, including 24 normal and 24 fail-fast ASan+UBSan
lifecycle fixtures. The isolated build controls exercise OFF -> unrelated
target ON -> Qwen36 ON, ON -> unrelated target OFF -> Qwen36 OFF, OFF -> ON
dry-run -> actual ON, retained OFF executable -> failed ON link -> successful
retry, same-gate compiler-flag changes across unrelated/dry-run invocations,
missing private-object rebuild and unchanged-configuration reuse. Each
applicable build asserts executed compile/relink commands, target-private
object bindings and executable state rather than make status or CCTV symbols
alone.

Lifecycle fixtures assert before/after outcomes across the no-override
finalizer for STOPPED, CANCELLED, NORMAL and START_FAILED. Successful recorder
integration asserts final recorder totals (3 attempted/accepted/committed/
collected), zero lost/pending/outstanding events and zero relevant drop/loss
flags, in addition to wrapper/event identity and sequence. No production
lifecycle source changed. The final run has complete logs, statuses,
source/executable bindings, and a 103-entry manifest. The manifest replayed
against the committed tree verifies 103/103 listed artifacts. The first failed
attempt remains separate and unchanged. The
standalone adapter campaign was not rerun because no affected dependency
required it.

R3 remains limited to offline qualification. Production model/service runtime,
real-gateway noninterference, leak detection, E3 production runtime and E2.4
evidence export remain unqualified. No model launch, service operation,
computational camera, or optimization was performed. Stop for independent
review.

R3 source/evidence commit: `2009ced6877bbf936e0d897e1e925e9acbe6c9b0`.
Committed-tree manifest replay: 103/103 entries verified.

**E2.3b2 acceptance checkpoint.** Per the accepted checkpoint supplied for
E2.3c1, E2.3b2 is independently accepted within its restricted offline CPU
integration scope at `0872d004805b0fd730783bfa5a9d8788d81485bd`. The accepted
record is 76/76 campaign steps, 23/23 normal and sanitized execution
scenarios, 103/103 committed manifest entries, and unchanged protected
recorder, validator, adapter, inference-kernel, Metal and user-binary
components. This acceptance is scope-limited and does not qualify production
runtime, live Metal behavior, leak detection or E2.4 export.

**E2.3c1 — computational camera contract and event budget.** The new
docs-only contract is
`docs/experiments/C30E_E2_3C1_COMPUTATIONAL_CAMERA_CONTRACT.md`. It fixes the
smallest typed run/request/forward/task context, checked identity allocation,
parent relationships, direct/inferred/unavailable authority, terminal/abort
semantics and privacy-safe operation labels while preserving the lifecycle API.
It binds the source facts to 40 layers (10 attention, 30 DeltaNet), 19 C30d
regions, one serving-thread producer/collector and a 64 MiB aggregate ceiling.

The source-bound representative volumes are 145 events for one prefill, 709
for five decode forwards, 265 for one two-row verify, and 1,111 for the
combined one-prefill/five-decode/two-row-verify workload. The proposed initial
profile is one prefill, four decode forwards and one two-row verify: 970
planned events within 1,023 usable slots, with a 53-event diagnostic margin.
The profile intentionally treats MoE route/fetch/compute/settlement as a
typed adapter aggregate because schema-v1 has no dedicated operation-stage
field. Separate stage serialization, caller provenance authentication and
Mach-relative GPU timing are explicit review decisions; no schema/validator
change or camera installation is authorized.

Future work is split into shared adapter contract A, Qwen logical/CPU cameras
Q, and synchronous Metal camera M. Q and M may proceed independently only
after A freezes ABI, identity semantics, event budget and labels. Stop for
independent architecture review of E2.3c1.

### E2.3c1-R1 — Camera Semantics and Budget Refinement

E2.3c1-R1 is executor-proposed complete pending independent review. No
implementation, build, model launch, camera installation, recorder change,
schema change, Metal enablement or optimization was performed. All work is
documentation-only.

**Source baseline:** Checkout at `59d28be7a0c0ea4efc87d603bb0cb0b52da35231`.
Inspected `c/qwen36.c` (`step_ex_control`, `layers_forward_control`,
`q36_serve_start`, `q36_spec_step`, `q36_spec_rollback`, `q36_spec_settle`,
C30d regions at line 2259), `c/c30e_cctv_observer.h` (schema v1 frozen),
`docs/experiments/C30E_E2_3_PRODUCTION_OBSERVER_INTEGRATION_PLAN.md` (C2–C6
placement baseline).

**C1-F01 — Computational multiplicity corrected.** The initial formula
`4 + 21F + 120R` treated prefill as one row. Actual source facts:
- Prefill (`step_ex_control`): batched path, `P = np - reuse` rows in one `layers_forward_control` call
- Decode (`q36_step_rows`): per-row path, `D` forwards (S=1)
- Verify (`q36_spec_step`): per-row path, `k+1` rows per verify (`k ≤ 7`)
- Layer visits: batched prefill = 1 call (40 layers); per-row = 40 × (D + R_verify)
- DeltaNet/MoE per-row only for decode/verify; prefill batched
- 40-layer assumption (10 attn + 30 DN) bound to Qwen3.6-35B-A3B; other configs UNAVAILABLE

**C1-F02 — Timing semantics specified.** For all 11 cameras (C0–C10):
exact observation boundary, event family, timestamp meaning, duration source,
units, clock authority (host `CLOCK_MONOTONIC`; GPU UNAVAILABLE), required
identity, terminal state, record multiplicity. Terminal-only acceptable only
where duration directly measured. Layer BEGIN/END at actual source boundary;
no inference from neighbors. C30d `body_ms` is elapsed, not scheduled CPU time.

**C1-F03 — C30d reconciliation.** C30d is request-scoped (19 regions, up to 64
workers). Corrected from "19 per forward" to "1 summary + 19 region totals
per request" at `q36_exec_emit()`. Parent envelopes (`*_whole`, `*_hold`) and
child regions overlap; only envelopes sum to top-level wall ledger. DeltaNet
recurrence regions called per DeltaNet layer per row on per-row path.
`pre_attn_sgemm`: team=1, workers=0. Schema limitation: no request-scoped
C30d summary payload → per-worker detail UNAVAILABLE. No forced C30d
enablement or new instrumentation.

**C1-F04 — Useful MoE visibility.** Schema-v1 cannot distinguish MoE
routing/fetch/compute/settlement. Maximal honest representation: whole-MoE
envelope TASK + inner regions as separate TASK with `source_symbol` = region
name. Analytical limitations explicit: non-additive, string not enum, no
provenance, route weights/logits/residency UNAVAILABLE. No schema change
authorized.

**C1-F05 — Bounded observation window.** Window = one selected request
attempt (`q36_serve_start` to terminal). Requirements satisfied: inference
continues unchanged; intentional exclusions distinct (UNAVAILABLE with
reason); 163-event margin (16%) in conservative profile; no mid-operation
abandonment (abort closes children as cancelled); no adaptive resize/sampling
(truncation is fail-closed incomplete); no extra drains/collectors; whole-
request C30d not misrepresented as window-local. Validator limitation:
cannot distinguish intentional partial scope from complete capture; requires
explicit `observation_scope` label outside validator scope.

**Revised conservative profile.** 860 events within 1,023 usable slots (163
margin, 16%): P=32, D=2, R_verify=2 → 36 per-row visits. Layer terminal TASK
200, attention regions 50, DeltaNet regions 120, MoE whole envelope 200, C30d
summary 20, request/phase/terminal 20, Metal IQ2 aggregate 200. Aggregate
memory ~1.1 MiB (1.7% of 64 MiB ceiling). O(N²) sink scan ≤1M comparisons at
capacity; qualification must fail closed as incomplete.

**Shared adapter extension (Assignment A).** Frozen typed context, envelope,
reserve/commit helpers; invariants unchanged (identity monotonic, allowlisted
operations, DIRECT/INFERRED/UNAVAILABLE, terminal states, C30d serial copy).

**Contract artifact:**
`docs/experiments/C30E_E2_3C1_COMPUTATIONAL_CAMERA_CONTRACT_R1.md`

**Stop for independent review.**

## 30. E2.3c1-A / E2.3c1-A-R1 — Typed computational camera adapter (R1 closure)

### 30.1 Continuity and baseline verification (R1)

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
HEAD and `fork/feature-C30E-CCTV` both
`6da0928f4c7633452e7ed0f1723219fa38141f50`; adapter implementation commit
`56b9f34ea57efe2ac101ac0602f25490f4dd142e`; accepted lifecycle checkpoint
`0872d004805b0fd730783bfa5a9d8788d81485bd` remains an ancestor. The worktree
contained only unrelated pre-existing untracked artifacts; none were staged or
modified. The amended computational camera contract
(`C30E_E2_3C1_COMPUTATIONAL_CAMERA_CONTRACT_R1.md`, assignment amendment
2026-12-15) is the implementation authority; the R1 860-event profile and the
public reserve/commit sketch remain superseded supporting analysis.

### 30.2 E2.3c1-A implementation checkpoint (historical, preserved)

The original A checkpoint is preserved unchanged at `56b9f34e…` with evidence
`docs/experiments/evidence/C30E_E2_3C1_A/run-20261215-A/` (committed manifest
`SHA256SUMS`, SHA-256
`9909ed30e1c30768b4d0ed71752294f07981540b94b56a8cda6e54b824283f36`). That
directory is untouched by R1. The A checkpoint recorded 16 fixture groups, a
measured aggregate allocation bound of 1,573,688 bytes, and four unresolved
qualification obligations, reproduced below as closed by R1.

### 30.3 R1 re-audit findings and adapter-local corrections

Re-auditing the A implementation against the original assignment and the
amended contract found six defects/gaps. All corrections are adapter-local
(`c/c30e_cctv_capture.[ch]`); the recorder, validator, Qwen production source,
Metal backend, Makefile, inference kernels, frozen E1 and historical evidence
are byte-identical to the baseline (verified, §30.9).

- D1 per-forward guard: the `> 360` envelope backstop tested the cumulative
  `compute_events`, so a complete second forward (363 events) was refused after
  the first. Added a per-forward `forward_events` counter (layer/operation
  events only); the global `COMPUTE_TASK_LIMIT = 726` remains the hard
  two-forward bound. The maximum supported two-forward hierarchy now completes.
- D2 ancestor cancellation: `envelope_abort` on a non-innermost handle was
  rejected, leaving the contract §5.1 claim "forward abort closes children as
  cancelled" unimplemented mid-run. Cancellation now closes an abandoned
  subtree innermost-first with `CANCELLED` terminals and never fabricates a
  completion; completion remains strictly LIFO.
- D3 closed-window admission: `forward_begin` was admitted after the detailed
  window had closed (profile limit, unsupported forward, observation failure or
  cancellation), producing empty-shell forwards. A closed window now admits no
  further forward and the first closure disposition remains authoritative.
- D4 nested identity exhaustion: a genuine identity exhaustion inside a nested
  constructor now sets `scope.observation_failure`; the refusal emits nothing,
  fabricates no handle, and strands no open envelope.
- D5 runtime-OFF / ownership consistency: `envelope_begin/end/abort` returned
  `INVALID_STATE` on the shared disabled context and folded the owner check into
  `INVALID_STATE`. Every typed constructor now reports `DISABLED` on the
  disabled context and `WRONG_THREAD` for a wrong-owner call, consistent with
  `forward_begin`, `emit_task_state`, `finalize` and `context_destroy`.
- D6 test-injection symmetry: the `FAIL_COMMIT` injection did not reach the
  typed emission path. It now does (test-build only), so a commit refusal on a
  typed record is deterministically exercisable; production behaviour is
  unchanged.

Test-only qualification hooks were added (forced observation clock for invalid
elapsed arithmetic, context identity cursor for nested exhaustion, isolated
phase markers for the performance campaign). They are build-gated under
`C30E_CCTV_CAPTURE_TEST`, add no per-event work to the production path, and
never influence admission, emission or cleanup.

### 30.4 Event-capacity contract closure (obligation 1 / §2)

The approved maximum allocation is proven by fixture `t23`: physical ring
1,024; usable 1,023; two computational forwards 726 events (121 tasks × 3
events × 2); request lifecycle 3 events; reserved optional C30d scalar-metric
capacity 76 events; maximum planned allocation 805; remaining unallocated
margin 218 (1,023 − 805). Constructor-level guarantees demonstrated:

- Computational constructors are hard-bounded to 726 events and cannot consume
  the 3 lifecycle or 76 reserved C30d slots: after the full computational plan
  the lifecycle constructor remains independently emittable, and the 76
  reserved stand-ins are emitted only after computation is exhausted.
- Open tasks retain terminal-record capacity: the full two-forward hierarchy
  (`t17`) completes 729 events with zero overflow, zero loss and one terminal
  record per task.
- Cancellation, clock failure and identity exhaustion strand no open envelope
  and fabricate no completion (`t18`, `t20`, `t25`, `t26`).
- The detailed window closes before an unsupported or third forward (`t21`,
  `t22`, D3); inference execution is unaffected by observation failure or scope
  exhaustion (finalization remains possible and state-consistent, `t24`,
  `t27`).
- Intentional scope exclusions remain distinguishable from unexpected event
  loss (`t24`, `t27`): disposition plus `unexpected_loss`/`observation_failure`
  separate PROFILE_LIMIT / UNSUPPORTED_FORWARD / OBSERVATION_FAILURE / CLOSED.

The 76-event C30d allowance is reserved capacity only. The adapter emits no
C30d event and none is claimed; the `t23`/performance stand-ins are explicitly
fixture-only. Fixed allocation, one producer, one collector and one terminal
drain are retained.

### 30.5 Deterministic fixture coverage (obligation 2 / §3)

All sixteen original fixture groups are preserved with their assertions
unweakened. Thirteen focused groups were added (`t17`–`t29`), exercising the
real adapter and recorder (no mocks on the qualified paths): maximum two-forward
hierarchy; nested identity exhaustion; illegal nesting and mismatched handles;
repeated and post-cancellation completion; unsupported topology and execution
profile; third-forward exclusion; exact lifecycle and terminal-capacity
reservation; ring pressure and unexpected typed-event loss; clock failure and
invalid elapsed-duration arithmetic; cancellation at every supported depth; the
boundary between intentional scope closure and capture failure; runtime-OFF
typed noninterference plus privacy/ownership/cleanup invariants; and independent
validator qualification. Compile-OFF noninterference is covered by the extended
compile-off control (typed constructors report DISABLED with no recorder/malloc/
clock linkage). The suite is 29 groups, green under normal and fail-fast
ASan+UBSan builds.

### 30.6 Independent validator qualification (obligation 2 / §4)

Fixture `t29` exercises the accepted, unmodified validator against actual typed
camera footage. Expectations originate from the fixture scenario plan and the
API-returned identities/handles, never from emitted footage. The positive
control — one complete 121-task forward plus the three lifecycle records (366
events), with independently scoped containment expectations under the strictest
cross-scope policy — reaches `COMPLETE_FOR_PROFILE` with completeness positively
established and conservation balanced. Negative controls: a removed event and an
unexpected-loss run both keep recorder conservation balanced yet fail
completeness with an explicit `EXPECTED_MISSING` (conservation is not
computational coverage); an incorrect-parent mutation and a conflicting-lifecycle
mutation each fail completeness with explicit relationship/lifecycle findings.
An intentional partial observation (one forward, then an unsupported verify
closure) qualifies for the captured subset exactly as the clean run did: the
validator cannot distinguish intentional partial scope from complete capture, so
that distinction is carried only by the adapter's bounded scope metadata
(`disposition = UNSUPPORTED_FORWARD`, `unexpected_loss = 0`) outside the
validator schema. Critical-path and recoverable-time eligibility remain
`UNKNOWN` for every result. No provenance was manufactured and no mandatory
obligation was weakened.

Recorded limitation (honest classification, not a weakened claim): extending
independently scoped containment expectations to the second forward is bounded
by the validator's strict cross-scope model, which requires a caller-visible
forward identity per edge; the adapter's second-forward `forward_id` is internal
and not caller-visible, so it cannot be supplied without reconstructing
adapter-internal allocation. The two-forward maximum hierarchy is therefore
qualified for capacity and identity in `t17`/`t23`, while validator containment
qualification is demonstrated on the complete single-forward detailed scope.
Resolving this for two forwards would require a caller-visible forward identity
or a schema/validator change, neither authorized here.

### 30.7 Performance qualification (obligation 3 / §5)

A bounded campaign (10 warm-up + 100 measured iterations per profile) ran the
actual typed constructor and recorder paths, model-free, on Apple M4 (Darwin
27.2.0, arm64), Apple clang 21.0.0, `-O0` default qualification build. Costs are
reported separately for B1 constructor+emission (caller-side, post-begin to
post-workload), B2 terminal collection+drain (internal COLLECT_START..END), B3
sink verification (caller-side pass) and B4 finalize+shutdown (internal
CLEANUP_START..FINAL_DONE). Profiles: max-typed (729), budget-805 (805),
capacity-1023 (1,023). The 76/294 extra records beyond the computational plan
are explicitly fixture-only reserved-capacity stand-ins, not C30d observations.

At the approved 805-event qualification profile the provisional targets, fixed
before measurement and not changed afterwards, are met: B1 p95 = 66 µs and
B2 p95 = 566 µs, both ≤ 5 ms (PASS). Context (not targeted): B1/B2 p95 for
max-typed = 60/448 µs and for capacity-1,023 = 73/876 µs; B3 ≤ 3 µs and B4 ≤ 4 µs
throughout. These qualify isolated adapter costs only, not production inference
overhead. Sanitized performance runs are correctness smoke only; their numbers
are never used as targets.

### 30.8 Resource accounting (obligation 3 / §6)

Recalculated from the final implementation by the existing resource fixture:
aggregate reserved allocation bound **1,573,688 bytes** (recorder sub-budget
1,048,576 + sink 523,776 + context 840 + evidence 496), unchanged from the A
checkpoint — the per-forward counter was absorbed by existing struct padding, so
`sizeof(c30e_cctv_capture)` remains 840 bytes. The 64 MiB (67,108,864 byte)
aggregate ceiling holds with wide margin. Distinctions: reserved allocation
(the 1,573,688-byte bound, and the preallocated recorder ring 524,432 + sink
staging 523,776 bytes for the 1,024/1,023 profile); actual storage occupancy
(805 × 512 = 412,160 bytes of committed event payload at the qualification
profile); measured resident memory (campaign peak resident ≈ 2.9 MB
process-wide via `ru_maxrss`, including the runtime). No per-event allocation,
adaptive resizing, additional collector, additional synchronization or
additional drain was introduced.

### 30.9 Final qualification campaign and evidence (obligation 4 / §7)

Bounded final campaign against source revision `7e9e637cb8845c6db850ad7bf2e2817b95329e1d`
(branch `feature-C30E-CCTV`). Evidence
`docs/experiments/evidence/C30E_E2_3C1_A_R1/run-20261215-R1/`. All 25 runner
steps exited 0: baseline reproductions, strict normal build+fixtures (29/29),
fail-fast ASan+UBSan build+fixtures (29/29), compile-OFF control (typed
constructors, link-exclusion PASS), runtime-OFF (within fixtures), resource and
capacity controls, C++ interoperability controls, the performance qualification
campaign, sanitized performance smoke, and the protected-path check. Complete
commands, logs, exit statuses, platform preflight, source/executable hashes
(`bindings.txt`) and benchmark results are retained. The committed evidence
manifest `SHA256SUMS` (30 entries) was independently rechecked
(`shasum -a 256 -c` → ALL OK); its SHA-256 is
`aa48ab30bdd7ca85d33493bc59912d2d754b587e16c2520b4ccbce8f225ba10b`. The earlier
`C30E_E2_3C1_A` evidence directory is unchanged. Protected-path verification
confirms baseline `6da0928f…` is unchanged outside the authorized scope.

### 30.10 Status and next safe action

All original E2.3c1-A obligations and all remaining R1 qualification
obligations are satisfied with committed evidence. The adapter is prepared for
independent acceptance. **Status: COMPLETE for the assignment's obligations;
independent review/acceptance is NOT asserted by this executor and remains
required.** Critical-path and recoverable-time eligibility remain UNKNOWN. The
two-forward validator containment-scoping limitation (§30.6) is recorded, not
worked around.

Next safe action: stop for independent review. Do not proceed to E2.3c1-Q or
E2.3c1-M. Protected recorder, validator, Qwen, Metal, Makefile, inference
kernels, frozen E1, existing user binaries and historical evidence remain
unchanged.

## 31. E2.3c1-A-R2 — Independent review defect closure (R1-F01…R1-F04)

### 31.1 Continuity and baseline verification (R2)

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`25f4f682807e1bfde63fd99742cef04ef8d1c082` (the R1 closure commit). The R1
adapter implementation commit `7e9e637c…` and the accepted lifecycle
checkpoint remain ancestors. The worktree contained only unrelated
pre-existing untracked artifacts; none were staged or modified. The
amended computational camera contract
(`C30E_E2_3C1_COMPUTATIONAL_CAMERA_CONTRACT_R1.md`) remains the
implementation authority. All corrections are adapter-local
(`c/c30e_cctv_capture.[ch]`), fixture-local, runner-local and scoped to the
R2 evidence directory; the recorder, validator, Qwen production source,
Metal backend, Makefile, inference kernels, frozen E1 and historical
evidence are untouched (§31.8).

### 31.2 R1-F01 — Correct topology binding (CLOSED)

The adapter treated layers 0–9 as Attention and 10–39 as DeltaNet. The
supported Qwen36 topology inspected in `qwen36.c` (`is_attn[i] =
(i % 4 == 3)`, 40 layers) is interleaved: Attention layers are
3, 7, 11, 15, 19, 23, 27, 31, 35, 39 (10 layers); the other 30 are
DeltaNet. The adapter now binds the initial camera profile to that
topology through an explicit supported-binding constant set
(`C30E_CAPTURE_TOPOLOGY_*`) and refuses any operation kind that
contradicts the binding at BOTH Attention and DeltaNet layers with
`UNSUPPORTED`; it never substitutes an assumed topology. Qwen production
source is unmodified. Every affected fixture and the performance workload
were corrected to the interleaved binding (`scen_full_forward`, t15, t19,
t20, t21, t24, t25, t26, t28, t29 control 5, perf `perf_full_forward`);
event counts and all original regression obligations are preserved
(10 Attention + 30 DeltaNet per forward). t21 gained dedicated regression
controls proving the wrong kind is refused at an Attention layer (layer 3
refuses DeltaNet) and at a DeltaNet layer (layer 0 refuses Attention), and
that the correct kind is accepted at each.

### 31.3 R1-F02 — Complete two-forward hierarchy qualification (CLOSED)

The adapter exposes its forward identities through the smallest safe typed,
read-only interface: `c30e_cctv_capture_get_forward_identity(ctx,
forward_index, &out)` copies one bounded uint32 from the adapter's existing
bounded scope metadata. It exposes no mutable context and no recorder
storage; unadmitted indices are refused; the compile-OFF control asserts
DISABLED with no output write. New fixture t30 qualifies the COMPLETE
two-forward hierarchy (729 events) against the accepted, unmodified
validator under its existing `C30E_V_CROSS_SCOPE_PERMITTED` policy:
request-to-forward containment legitimately crosses forward contexts (the
request lifecycle task is observed in the first forward's context while it
contains the second forward's envelope). Expectations originate from the
scenario plan and the API-returned identities — never from emitted footage —
with exact per-edge parent, request and forward scope declarations. The
fixture's semantic audit proves no unintended cross-request or
cross-forward relationship exists in the footage (every record binds the
owned request identity and exactly its scenario forward identity), and
under COMPLETE relationship coverage the validator admits only the declared
scope-bound edges. Negative controls: removed event (explicit
`EXPECTED_MISSING`, conservation still balanced), incorrect parent
(explicit relationship finding), wrong forward context (the scope-bound
expected edge no longer matches). The strict single-forward positive
control in t29 is retained unchanged; t17 now cross-checks the
API-returned second-forward identity against the footage-derived one.
Validator and its mandatory requirements are unmodified; the §30.6
recorded limitation is resolved, not worked around.

### 31.4 R1-F03 — Reserved terminal capacity (CLOSED)

Admission and closure guarantees are now enforced and proven, not merely
the fit of the expected sequence. For the typed computational profile the
request lifecycle is hard-bounded to the three reserved lifecycle records
once a forward is admitted (`lifecycle_emissions` counter,
`LIFECYCLE_RESERVATION`): interleaved lifecycle misuse is refused
explicitly (`UNSUPPORTED`, no recorder call, no fabricated loss), so no
permitted constructor sequence can consume the reserved 76-event C30d
capacity or the 218-event unallocated margin. Computational constructors
remain hard-bounded to 726 events. Legacy adapter behaviour outside the
typed profile (no admitted forward: compile-OFF, runtime-OFF, t01–t14,
t27 profile D) is unchanged. The 76/294 reserved-capacity stand-ins in t23,
t31 and the performance campaign now use an explicitly test-only mechanism
(`c30e_cctv_capture_test_emit_reserved_stand_in`, build-gated under
`C30E_CCTV_CAPTURE_TEST`); no new production raw-event interface exists and
no C30d instrumentation is implemented. New fixture t31 proves: (A)
interleaved lifecycle misuse during computation is refused while the full
726+3+76 = 805-event plan completes with zero loss, zero refusals reaching
the recorder and clean closure; (B) maximum permitted occupancy with three
open envelopes (723 events, deepest partial second forward) closes through
terminal cancellation with exactly one CANCELLED per open envelope, no
fabricated completion, no ring pressure and the margin untouched. t23 keeps
its exact reservation obligations (726/3/76/218) with the corrected
stand-in mechanism and adds the reservation-enforcement assertions.

### 31.5 R1-F04 — Consistent failure semantics (CLOSED)

Audit of clock failure, nested identity exhaustion, second-forward
identity exhaustion, emission refusal and scope closure, with adapter-local
corrections and new fixture t32:

- Second-forward identity exhaustion and first-forward forward-envelope
  identity exhaustion are now failure-driven closures: the refusal emits
  nothing, fabricates no handle, sets `detailed_closed`, closes the scope
  with the authoritative `OBSERVATION_FAILURE` disposition (previously the
  second-forward case left `scope_closed=1` with an OPEN disposition and no
  detailed-window closure, so a later forward could still be admitted) and
  admits no further forward. No recorder record is lost, so capture quality
  is not degraded.
- Nested identity exhaustion keeps its accepted t18 semantics (window
  stays open, the expected forward remains operable, nothing stranded or
  fabricated); a refused forward envelope is distinguished from a nested
  refusal by the failure-driven closure above.
- Clock failure keeps its accepted t25/t16 semantics: observation timing
  degrades explicitly in the bounded metadata (`timing_unavailable`,
  `observation_failure`), no duration is fabricated, and quality is not
  degraded because no footage was lost. t32 proves a measured zero elapsed
  (frozen clock, `timing_unavailable=0`) is explicitly distinguishable from
  an unavailable elapsed (failed clock, `timing_unavailable=1`); both carry
  `elapsed_ns=0` in the record because the schema is unchanged — the
  distinction lives in the bounded adapter metadata, so unavailable timing
  is never presented as measured or successfully qualified.
- Emission refusal keeps its accepted t24/t27 semantics (explicit loss,
  `OBSERVATION_FAILURE` disposition, quality degradation); t32 proves the
  refusal-driven closure admits no further forward.
- Genuine computational completion is distinguished from observation
  completeness: t32 scenario D completes the full 366-event plan under
  clock failure (all records present, conservation balanced) while the
  bounded metadata marks the observation incomplete.
- Expected computation continues unchanged after observation failure
  (t16, t18, t31-A, t32-D); no additional forward is admitted after
  failure-driven closure (t24, t26, t32-A/B/E); scope disposition, capture
  quality and closure state are consistent across all closure paths
  (t27 boundaries retained, t32 extensions added). No schema changes.

### 31.6 Fixture coverage and qualification campaign (R2)

The 29 original fixture groups are preserved with their original
regression obligations; invalid topology assumptions were corrected rather
than retained. Three focused groups were added (t30 two-forward validator
qualification, t31 reserved terminal capacity, t32 failure semantics
consistency): 32 groups total. Local normal build: 32/32 PASS; local
fail-fast ASan+UBSan build: 32/32 PASS. Compile-OFF control (typed
constructors and the new getter report DISABLED, link-exclusion PASS),
resource controls and C++ interoperability control pass locally. The final
bounded campaign (one normal + one fail-fast sanitizer fixture run, OFF and
resource controls, the same 10-warm-up/100-measured performance campaign
with the 805-event p95 ≤ 5 ms constructor/emission and terminal-drain
targets retained) and the committed evidence are recorded in §31.7.

Allocation bounds recalculated from the final implementation by the
existing resource fixture: the context grew from 840 to 848 bytes (the
R2 `lifecycle_emissions` field), moving the default-profile aggregate
reserved allocation bound from 1,573,688 to 1,573,696 bytes (recorder
sub-budget 1,048,576 + sink 523,776 + context 848 + evidence 496). The
64 MiB (67,108,864 byte) aggregate ceiling holds with wide margin. Actual
storage occupancy at the 805-event qualification profile is unchanged
(805 × 512 = 412,160 bytes). No per-event allocation, adaptive resizing,
additional collector, additional synchronization or additional drain was
introduced.

### 31.7 R2 evidence

The bounded final campaign ran against source revision
`af9462960c84f9f262815308c59f52a3ea2f2444` (branch `feature-C30E-CCTV`,
parent baseline `25f4f682…`). Evidence
`docs/experiments/evidence/C30E_E2_3C1_A_R2/run-20261216-R2/` (31 files;
committed manifest `SHA256SUMS`, 30 entries, independently rechecked
`shasum -a 256 -c` → ALL OK; manifest SHA-256
`050b2e48bcfe195eb6a205c3f657507206b1bd8a1271e2d7b4c724422f70bb7a`). All
25 runner steps exited 0: baseline reproductions (historical revisions
`6ce24d11…`/`ab9bbd80…` rebuilt unchanged), strict normal build+fixtures
(32/32), fail-fast ASan+UBSan build+fixtures (32/32), compile-OFF control
(typed constructors and the new forward-identity getter report DISABLED,
link-exclusion PASS), runtime-OFF behaviour within fixtures, resource and
capacity controls, C++ interoperability controls, the performance
qualification campaign, sanitized performance smoke, and the protected-path
check against the R2 assignment baseline `25f4f682…` (PASS). Complete
commands, logs, exit statuses, platform preflight, source/executable hashes
(`bindings.txt`) and benchmark results are retained.

Performance qualification (10 warm-up + 100 measured iterations per
profile, model-free, Apple M4/Darwin arm64, Apple clang, `-O0`
qualification build; targets fixed before measurement and unchanged): at
the 805-event qualification profile B1 constructor+emission p95 = 63 µs
and B2 terminal collection+drain p95 = 534 µs, both ≤ 5 ms (PASS).
Context (not targeted): max-typed (729) B1/B2 p95 = 62/462 µs;
capacity-1,023 B1/B2 p95 = 73/854 µs; B3 ≤ 3 µs and B4 ≤ 2 µs throughout;
campaign peak resident ≈ 2.9 MB process-wide. Sanitized performance runs
remain correctness smoke only; their numbers are never used as targets.
The 76/294 extra records beyond the computational plan remain explicitly
fixture-only reserved-capacity stand-ins (test-only mechanism), not C30d
observations. The earlier `C30E_E2_3C1_A` and `C30E_E2_3C1_A_R1` evidence
directories are unchanged.

### 31.8 Status and next safe action (R2)

All four independent review findings (R1-F01…R1-F04) are closed
adapter-locally with corrected fixtures, focused regression controls
(t21 extensions, t30, t31, t32) and committed evidence. The 29 original
fixture groups and their obligations are preserved with invalid topology
assumptions corrected; the suite is 32 groups, green under normal and
fail-fast ASan+UBSan builds. Allocation bounds were recalculated
(§31.6); the 64 MiB aggregate ceiling holds. This executor does not
self-accept; independent review/acceptance remains required. Critical-path
and recoverable-time eligibility remain UNKNOWN. **Status: COMPLETE for
the assignment's obligations; stop for independent review.** Do not proceed
to E2.3c1-Q or E2.3c1-M. Protected recorder, validator, Qwen, Metal,
Makefile, inference kernels, frozen E1, existing user binaries and
historical evidence remain unchanged.

### 31.9 Verified push record (R2)

The R2 closure was pushed to `fork/feature-C30E-CCTV`; after the push,
local HEAD and `fork/feature-C30E-CCTV` were verified equal at
`a4fc5678d7d4f77848debc73932be5c9dd986e42` (code closure `af946296…` +
evidence/handover/contract closure `a4fc5678…`). The post-commit
protected-path check against the R2 assignment baseline
`25f4f682807e1bfde63fd99742cef04ef8d1c082` confirms every committed change
is within the authorized scope (capture adapter, standalone fixtures,
qualification runner, scoped R2 evidence, contract §1.4 clarification and
handover); the recorder, validator, Qwen production source, Metal backend,
Makefile, inference kernels, frozen E1, existing user binaries and all
historical evidence are unchanged. This record commit itself is pushed and
re-verified so the remote HEAD equals the final local SHA. Next safe
action: stop for independent review (see §31.8).

## 32. E2.3c1-A-R3 — Pre-admission lifecycle reservation closure (R2-F01)

### 32.1 Continuity and baseline verification (R3)

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`57ba04ecd5ddec7680c731400aeb1f673081d441` (the R2 verified-push record).
The worktree contained only unrelated pre-existing untracked artifacts.
Independent review disposition: R1-F01, R1-F02 and R1-F04 are accepted
within their existing qualification scopes and were not reopened; R1-F03
remains partially unresolved due to residual finding R2-F01, which this
section closes. The amended computational camera contract remains the
implementation authority.

### 32.2 Residual finding R2-F01 and reproduced baseline failures

The R2 lifecycle reservation guard in `c30e_cctv_capture_emit_task_state()`
activated only when `forward_count != 0`. Unbounded lifecycle emissions
remained possible before the first forward, and
`c30e_cctv_capture_forward_begin()` did not validate previously consumed
lifecycle capacity. Both independently reported counterexamples were
reproduced against the unchanged baseline with the new standalone program
`tests/test_c30e_cctv_capture_r3_baseline_reservation.c` (built from the
baseline adapter via `git show 57ba04ec…`, mode `baseline`, exit 0 only if
both reproduce; logs `r3-baseline-reproduction.log`):

- CE1: four lifecycle emissions accepted before the first forward; forward
  admission succeeded (`admission=0`=OK); the legitimate request terminal
  was subsequently refused (post-admission cap, `UNSUPPORTED`).
- CE2: 1,022 lifecycle emissions accepted before the first forward (near-full
  1,023-usable-event ring); forward admission succeeded; forward completion
  encountered explicit emission loss (`admission=0`, 1,023 records drained,
  `emission_loss=1`, `unexpected_loss=1`).

These disproved the claimed constructor-level terminal reservation
guarantee for pre-forward sequences.

### 32.3 Correction and justification

Smallest sufficient adapter-local correction: `forward_begin` now enforces a
typed-admission precondition — `lifecycle_emissions > LIFECYCLE_RESERVATION`
(3) refuses admission with `UNSUPPORTED`. Chosen approach: a sufficient
typed-admission guard rather than explicit profile separation, because:

1. It is the single point where the bounded profile becomes engaged; one
   precondition there enforces the guarantee without new config fields, API
   surface, enums, recorder changes or infrastructure.
2. It preserves accepted legacy lifecycle-only behavior exactly: with no
   admitted forward there is no typed profile and the guard never fires
   (t01–t14, t12-C six-emission and t27-D legacy sequences unchanged).
   Capping pre-forward emissions instead would have changed accepted legacy
   behavior.
3. Pre-forward ring consumption equals the lifecycle emission count (the
   only pre-forward emission source), so admitting at ≤ 3 emissions also
   guarantees the 1,023-slot plan fits with the 3/726/76/218 reservation
   intact; refusing at > 3 covers both counterexample classes (reservation
   overrun and ring pressure) and blocks continuation (the counter never
   decreases).
4. The refusal is honest API-misuse rejection: `UNSUPPORTED` status, no
   recorder call, no fabricated `emission_loss`/`unexpected_loss`/
   `observation_failure`, scope left unopened, context remains in legacy
   lifecycle-only mode where the legitimate request terminal stays
   emittable.

Post-admission, the existing R2 cap (lifecycle refused at ≥ 3 once a forward
is admitted) holds the total at the reservation, so every admitted typed run
preserves 3 lifecycle + 726 computational + 76 reserved C30d + 218 unallocated
under the approved 1,023-usable profile. The boundary admission at exactly
three prior emissions remains permitted (t31-A second forward); exceeding
it blocks admission permanently. Unsupported/smaller-capacity configurations
are not represented as qualified instances of the approved bounded profile:
profile qualification stays bound to the 1,024/1,023 profile (t23, t31, t33,
performance campaign), while smaller-ring typed runs (t24, t29 control 5)
remain explicit degraded-mode semantics. No schema change; recorder,
validator, Qwen production source, Metal backend, Makefile, inference
kernels and historical evidence untouched.

### 32.4 Focused regressions (t33)

New fixture `t33_pre_admission_lifecycle_reservation` (group 33 of 33; all
29 R1 groups, the three R2 groups and their obligations retained):
A. excess lifecycle emissions before first-forward admission are refused
explicitly (no handle, no loss, window never opened) while the legitimate
request terminal remains emittable in legacy mode; B. near-full ring
(1,022 emissions) before attempted typed admission is refused explicitly
without fabricated recorder loss; C. legitimate request-terminal capacity
preserved across a valid maximum two-forward execution (729 events, clean
closure, post-admission cap holds); D. valid cancellation under the
precondition (371 events, cancellation terminals exact, no fabricated
completion); E. accepted legacy lifecycle-only behavior unchanged (ten
emissions, no forward, clean). The campaign also re-runs both counterexample
reproductions against baseline and corrected adapters (`r3-baseline-reproduction`,
`r3-fixed-reproduction`, both exit 0; fixed mode: `admission=2`=UNSUPPORTED
in both cases, 0 check failures).

### 32.5 Final qualification campaign and evidence (R3)

Bounded final campaign against correction revision
`aff9fb339f719ca175c127710e07f2d3b56e29de` (branch `feature-C30E-CCTV`).
Evidence `docs/experiments/evidence/C30E_E2_3C1_A_R3/run-20261216-R3/`
(35 files; committed manifest `SHA256SUMS`, 34 entries, independently
rechecked `shasum -a 256 -c` → ALL OK; manifest SHA-256
`b088667edc2e1d82d7a6de2330eafe277decf9ab8d43bfe0fb5db2b7d88fbcc3`). All
28 runner steps exited 0: baseline reproductions (historical revisions),
R3 baseline+fixed counterexample reproductions, strict normal build+fixtures
(33/33), fail-fast ASan+UBSan build+fixtures (33/33), compile-OFF control
(link-exclusion PASS), runtime-OFF behaviour within fixtures, resource and
capacity controls, C++ interoperability controls, the performance
qualification campaign, sanitized performance smoke, and the protected-path
check against the R3 assignment baseline `57ba04ec…`.

Performance qualification (10 warm-up + 100 measured iterations per
profile, model-free, Apple M4/Darwin arm64, Apple clang, `-O0`
qualification build; thresholds retained unchanged): at the 805-event
qualification profile B1 constructor+emission p95 = 62 µs and B2 terminal
collection+drain p95 = 520 µs, both ≤ 5 ms (PASS). Context (not targeted):
max-typed (729) and capacity-1,023 profiles completed 100 iterations each;
peak resident ≈ 3.7 MB process-wide. Allocation bounds unchanged by this
correction (no struct growth): default-profile aggregate reserved bound
1,573,696 bytes (recorder 1,048,576 + sink 523,776 + context 848 + evidence
496), 64 MiB ceiling holds with wide margin.

### 32.6 Status, limitations and next safe action (R3)

Residual finding R2-F01 is closed adapter-locally with reproduced baseline
failures, the corrected admission precondition, focused regressions and
committed source-bound evidence. Remaining limitations are unchanged and
honest: critical-path and recoverable-time eligibility remain UNKNOWN; the
validator's two-forward containment qualification remains exercised under
its existing PERMITTED policy (R1-F02 scope); pre-forward lifecycle
emissions remain unbounded accepted legacy behavior by design (the typed
admission precondition, not a pre-forward cap, is the guarantee boundary).
This executor does not self-accept; independent review remains required.
Next safe action: stop for independent review. Do not proceed to E2.3c1-Q.

### 32.7 Verified push record (R3)

The R3 closure was pushed to `fork/feature-C30E-CCTV`; after the push,
local HEAD and `fork/feature-C30E-CCTV` were verified equal at
`f57423692890a601bcca0d229dc7ed6c45f57f37` (correction `aff9fb33…` +
evidence/handover closure `f5742369…`). The post-commit protected-path
check against the R3 assignment baseline
`57ba04ecd5ddec7680c731400aeb1f673081d441` confirms every committed change
is within the authorized scope (capture adapter, standalone fixtures
including the R3 reproduction program, qualification runner, scoped R3
evidence and handover); the recorder, validator, Qwen production source,
Metal backend, Makefile, inference kernels, frozen E1, existing user
binaries and all historical evidence are unchanged. This record commit
itself is pushed and re-verified so the remote HEAD equals the final local
SHA. Next safe action: stop for independent review (§32.6).

## 33. E2.3c1-A-R4 — Lifecycle terminal reservation invariant (R3-F01)

### 33.1 Continuity and baseline verification (R4)

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`813687de78e4d269ae93ce29e372b7e61a8e6b66` (the R3 verified-push record).
The worktree contained only unrelated pre-existing untracked artifacts.
Independent review disposition: R1-F01, R1-F02 and R1-F04 remain accepted
within their existing qualification scopes and were not reopened; R3 fixed
the count-based pre-admission guard but did not establish the general
terminal reservation invariant (residual finding R3-F01), which this
section closes. The amended computational camera contract remains the
implementation authority.

### 33.2 Residual finding R3-F01 and reproduced baseline failures

The R2/R3 lifecycle guard counted emissions but did not distinguish
nonterminal from terminal records. Both independently reported
counterexamples were reproduced against the unchanged baseline with the new
standalone program
`tests/test_c30e_cctv_capture_r4_baseline_terminal_reservation.c` (built
from the baseline adapter via `git show 813687de…`, mode `baseline`, exit 0
only if both reproduce; logs `r4-baseline-reproduction.log`):

- CE1: CREATED, BEGIN, duplicate BEGIN before the first forward all
  accepted (three nonterminal records consume the whole three-record
  reservation); forward admitted (`admission=0`=OK) and completed; the
  legitimate request COMPLETED refused.
- CE2: CREATED, BEGIN before the first forward; forward admitted; duplicate
  BEGIN accepted during computation; forward completed; the legitimate
  request COMPLETED refused.

Positive controls with two proper lifecycle records and the corrected
four-record admission refusal behaved as expected in the reproduction.

### 33.3 Correction: adapter-owned lifecycle state/accounting distinction

Smallest sufficient adapter-local correction: the adapter now distinguishes
nonterminal from terminal lifecycle records. COMPLETED and CANCELLED are
the request-terminal outcomes (contract §5.1 terminal dispositions); every
other allowlisted state is nonterminal. The typed lifecycle reservation is
two nonterminal slots plus one DEDICATED terminal slot
(`lifecycle_nonterminal` counter, `lifecycle_terminal` flag):

- `forward_begin` refuses admission when a request terminal was already
  emitted or earlier nonterminal records exceed the two reserved slots —
  this covers both counterexamples and the near-full-ring sequence, and
  after a genuine request terminal no further forward is admitted (the
  counter never decreases, so the block is permanent for the context).
- Once the typed profile is engaged, nonterminal emissions are capped at
  the two reserved slots and can never consume the terminal reservation;
  the terminal record is emittable exactly once; post-terminal records and
  repeated terminals are refused.
- Pre-forward emissions remain accepted legacy behavior (counted, not
  refused); legacy lifecycle-only behavior outside the typed profile is
  unchanged (no admitted forward → no typed rules).
- Every refusal is an explicit misuse rejection (`UNSUPPORTED`): no
  recorder call, no fabricated `emission_loss`/`unexpected_loss`/
  `observation_failure`, no window closure; the context stays in legacy
  mode where the legitimate request terminal remains emittable.
- The approved budget is preserved: every admitted typed run has at most
  2 nonterminal + 1 terminal lifecycle records plus ≤ 726 computational
  events; pre-forward ring consumption equals the accepted lifecycle
  record count, so admission at N ≤ 2, T = 0 keeps the 1,023-slot plan
  fitting with the 3/726/76/218 reservation intact.

No schema change; no new infrastructure; recorder, validator, Qwen
production source, Metal backend, Makefile, inference kernels and
historical evidence untouched.

### 33.4 Fixture corrections and the bounded lifecycle transition matrix

t31's capacity scenarios used an invalid lifecycle ordering under R3-F01
(the request terminal emitted between forwards, followed by a second
forward admission). Per the assignment, the capacity-test intent was
separated from the misuse control: t31-A now spends the two nonterminal
records before the first forward and the dedicated terminal after the
computational plan (805-event capacity plan unchanged, including the
interleaved nonterminal-misuse and post-terminal-misuse refusals); t31-B
spends the terminal after every forward admission and before the finalize
cancellation (723-event occupancy plan unchanged). The invalid ordering
and the no-forward-after-terminal control are covered by the new matrix.

New fixture `t34_lifecycle_transition_matrix` (group 34 of 34; all 33
existing groups and their substantive obligations retained) covers the
bounded transition space: pre-admission counts 0, 1, 2, 3, 4 and
near-capacity (1,022); valid and duplicate lifecycle states including
CANCELLED as a terminal outcome; post-admission interleavings with an open
forward; completion; cancellation (terminal retained through
cancellation); repeated terminal attempts; post-terminal nonterminal
records; attempts to admit forwards after terminal emission; legacy
lifecycle-only behavior; and the canonical maximum two-forward budget row
(726 + 3, terminal exactly once, clean closure). In every admitted row the
invariant holds: no accepted typed sequence can consume the legitimate
terminal reservation incorrectly.

### 33.5 Final qualification campaign and evidence (R4)

Bounded final campaign against correction revision
`1a800ddc179208acaaf234a71a85d569661840b9` (branch `feature-C30E-CCTV`).
Evidence `docs/experiments/evidence/C30E_E2_3C1_A_R4/run-20261216-R4/`
(39 files; committed manifest `SHA256SUMS`, 38 entries, independently
rechecked `shasum -a 256 -c` → ALL OK; manifest SHA-256
`2a92b66736ec11f26f5c88dbfd3e5b71e42e6b051c3dbbc5057569c479cc49fa`). All
32 runner steps exited 0: baseline reproductions (historical revisions),
R3 reproduction (unchanged), R4 baseline+fixed counterexample
reproductions (baseline: both counterexamples reproduce, exit 0; fixed:
CE1 admission refused, CE2 admitted at two proper records with the
duplicate refused and the terminal emittable, 0 check failures), strict
normal build+fixtures (34/34), fail-fast ASan+UBSan build+fixtures (34/34),
compile-OFF control (link-exclusion PASS), runtime-OFF behaviour within
fixtures, resource and capacity controls, C++ interoperability controls,
the performance qualification campaign, sanitized performance smoke, and
the protected-path check against the R4 assignment baseline `813687de…`.

Performance qualification (10 warm-up + 100 measured iterations per
profile, model-free, Apple M4/Darwin arm64, Apple clang, `-O0`
qualification build; thresholds retained unchanged): at the 805-event
qualification profile B1 constructor+emission p95 = 62 µs and B2 terminal
collection+drain p95 = 522 µs, both ≤ 5 ms (PASS). Context (not targeted):
max-typed (729) B1/B2 p95 = 114/847 µs; capacity-1,023 B1/B2 p95 =
74/836 µs; peak resident ≈ 3.6 MB process-wide. Allocation bounds
unchanged (no struct growth: context remains 848 bytes): default-profile
aggregate reserved bound 1,573,696 bytes, 64 MiB ceiling holds with wide
margin.

### 33.6 Status, limitations and next safe action (R4)

Residual finding R3-F01 is closed adapter-locally: the general terminal
reservation invariant is implemented (dedicated terminal slot, nonterminal
cap, admission precondition, no admission after terminal), reproduced
against the baseline, qualified by the bounded transition matrix, and
committed with source-bound evidence. Remaining limitations are unchanged
and honest: critical-path and recoverable-time eligibility remain UNKNOWN;
pre-forward lifecycle emissions remain unbounded accepted legacy behavior
by design (the typed-admission precondition is the guarantee boundary);
the validator's qualification scopes are unchanged (R1-F02 scope). This
executor does not self-accept; independent review remains required. Next
safe action: stop for independent review. Do not proceed to E2.3c1-Q.

### 33.7 Verified push record (R4)

The R4 closure was pushed to `fork/feature-C30E-CCTV`; after the push,
local HEAD and `fork/feature-C30E-CCTV` were verified equal at
`10e8a3762ef12b313c0270ac13dc7e0278b2193a` (correction `1a800ddc…` +
evidence/handover closure `10e8a376…`). The post-commit protected-path
check against the R4 assignment baseline
`813687de78e4d269ae93ce29e372b7e61a8e6b66` confirms every committed change
is within the authorized scope (capture adapter, standalone fixtures
including the R4 reproduction program, qualification runner, scoped R4
evidence and handover); the recorder, validator, Qwen production source,
Metal backend, Makefile, inference kernels, frozen E1, existing user
binaries and all historical evidence are unchanged. This record commit
itself is pushed and re-verified so the remote HEAD equals the final local
SHA. Next safe action: stop for independent review (§33.6).

## 34. E2.3c1-Q — Qwen logical and CPU computational camera installation

### 34.1 Continuity and baseline verification (Q)

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`797709687388308cfca3eb7017636be63078d7e6` (the R4 verified-push record).
E2.3c1-A-R4 is independently accepted within its bounded adapter scope; the
typed adapter API is frozen and was not modified. The worktree contained only
unrelated pre-existing untracked artifacts. The amended computational camera
contract and the production observer integration plan remain the authority.

### 34.2 Source-bound placement and exit-path matrix

The accepted typed camera constructors are wired to the actual computational
boundaries in `c/qwen36.c` (logical + CPU profile only). Placement is bound to
inspected source landmarks; no architectural investigation was repeated.

Forward envelope (contract C2):
- Begin: `step_ex_control()` entry calls `q36_cctv_forward_enter(&m->c, S)`,
  gated by the caller's explicit phase marker plus the actual source
  eligibility predicates. The phase is never inferred from row count.
- PREFILL marker: `q36_serve_start()`, set around the actual prefill
  `step_ex_control(m, ids + reuse, np - reuse, reuse, 1, ...)` inside the
  `!prefill_control && reuse < np` branch, carrying the actual processed rows
  (`np - reuse`). A full cache restore (`reuse == np`) never reaches this
  call, so it cannot fabricate a prefill; partial reuse records the actual
  tail rows.
- DECODE marker: `q36_spec_step()` ordinary single-row branch (`!k`), set
  around `step(m, &tok, 1, pos)`.
- VERIFY boundary: `q36_spec_step()` speculative branch (`k > 0`),
  `q36_cctv_verify_boundary(&m->c, S)` before `step_ex`; an actual
  speculative-verify forward closes the detailed window before its
  computation is recorded, through the frozen API's documented
  unsupported-phase closure (nothing is recorded for it).
- Complete terminal: `step_ex_control()` normal return →
  `q36_cctv_forward_leave()` (END+COMPLETED, strictly LIFO).
- Abort terminals: `step_ex_control()` `stopped` path (chain control) and the
  `layers_forward_control` failure path → `q36_prefill_abort(m)` followed by
  `q36_cctv_forward_cancel()` (open subtree cancelled innermost-first; no
  completion fabricated). The token-range `exit(1)` path is the pre-existing
  inference error path (process exit; no camera state survives, unchanged).

Layer / operation / whole-MoE envelopes (contract C2/C3/C4/C5): inside
`layers_forward_control()` per layer iteration — `q36_cctv_layer_enter(i)` at
the layer boundary; `q36_cctv_op_enter(i, c->is_attn[i])` around the actual
`attention()` / `deltanet()` call (the LFM3 `shortconv` branch carries no
operation envelope because the topology predicate excludes LFM3);
`q36_cctv_moe_enter(i)` around the actual `moe()` call; `q36_cctv_layer_leave`
at the layer end. Nesting is forward > layer > (operation | MoE), matching the
frozen adapter's allowed nesting.

Eligibility (actual source predicates; conservative exclusion when eligibility
cannot be established): selected + admitted + context present;
`!g_q36_rowwise` (not speculative verify rows); `g_q36_mux_slots == 1` (not
multiplexed); `!g_vk_chain && !g_cuda_chain` (no accelerated backend,
`#ifdef`-guarded); `!g_q36_mtp.on` (no MTP draft work); topology
`n_layers == 40 && !lfm3 && is_attn[i] == (i % 4 == 3)` (the actual supported
interleaved binding; Attention on layers 3,7,…,39, DeltaNet on the other 30).
At most the first two eligible main-trunk forwards are captured (one batched
prefill, then ordinary single-row decode); the frozen adapter enforces the
limit and the profile-limit disposition.

Lifecycle integration (contract C0/C1): `q36_cctv_begin_at_accept()` is
unchanged (ACCEPT boundary; CREATED + BEGIN; the accepted `BASELINE` recorder
tier is preserved so existing C30d accounting, kernel behaviour and numerical
policy are untouched — the typed camera envelopes are recorder-tier
independent and were qualified end-to-end under it). `q36_cctv_finish_selected`
resolves the terminal at the Qwen boundary: for the typed profile it closes or
cancels all open computational envelopes first, then emits the dedicated
`COMPLETED` (NORMAL/STOPPED) or `CANCELLED` (cancelled request) terminal the
accepted adapter requires, preserving the accepted abandon-on-cancel
structure; outside the typed scope the accepted lifecycle-only `END` terminal
is unchanged. Inference outcomes (NORMAL, CANCELLED, STOPPED, START_FAILED)
are never rewritten, and capture failures never alter inference execution.

### 34.3 Fixed budget and protected scope

The approved budget is preserved unchanged: 726 computational events maximum,
three lifecycle records, 76 reserved optional C30d scalar events (reserved
only — no C30d emission, worker-level camera, inner-MoE camera, GPU camera or
schema feature is implemented), 218 unallocated usable slots, 1,024 physical /
1,023 usable ring slots, one producer, one collector and one terminal drain,
and the 64 MiB aggregate ceiling. No per-event allocation, new synchronization,
worker-owned producer, barrier or additional drain was introduced. Authorized
source changes were limited to `c/qwen36.c`, the focused integration fixtures,
the scoped qualification scripts, evidence and this handover; the recorder,
validator, Metal backend, Makefile, inference kernels, frozen E1, existing
production binaries and historical evidence are unchanged (protected-path
check, §34.5). No model launch, service execution, GPU implementation, live
inference or optimization was performed; the production CPU configuration was
compiled only.

### 34.4 Qualification fixtures

New model-free integration fixtures (`c/tests/test_qwen36_cctv_typed.c`) drive
the exact production camera functions (the same functions the production call
sites invoke) without a model, supplying a Cfg for the supported or an
unsupported topology. Actual production-path execution (the camera functions at
the real boundaries) is distinguished from isolated adapter simulation (the
standalone adapter groups, which never link qwen36.c). Validator expectations
are source-derived (the driven emission/containment plan plus API-returned
identities), never from emitted footage. Coverage: runtime-OFF noninterference;
admission failure; batched and single-row prefill (phase preserved, not
inferred from rows); partial and full prompt-cache reuse (full restore cannot
fabricate a prefill); the complete 729-record two-forward hierarchy; an
independent validator qualification (COMPLETE_FOR_PROFILE); third-forward
exclusion; unsupported-topology and excluded-path (multiplexed, rowwise, MTP)
exclusion with the lifecycle-only terminal preserved; speculative-verify window
closure; abort before a layer and cancellation between layers (exactly-once
cancellation, no fabricated completion); mid-forward emission failure (explicit
loss, observation stops, computation continues); and privacy/ownership/cleanup/
subsequent-request noninterference. All 34 accepted standalone adapter fixture
groups and the accepted production lifecycle regressions are retained and pass
unchanged.

### 34.5 Final qualification campaign and evidence (Q)

Scoped runner `c/tests/run_qwen36_cctv_q.sh` against installation revision
`23bf28cabd384b98f8d6dd774f2257d13871a084` (branch `feature-C30E-CCTV`).
Evidence `docs/experiments/evidence/C30E_E2_3C1_Q/run-20261216-Q/` (88 files;
committed manifest `SHA256SUMS`, 86 entries, independently rechecked
`shasum -a 256 -c` → ALL OK; manifest SHA-256
`a2a6af3e3274dca806f60be2a56e032332f9727cedd6cdd649379d7d36de13b7`). All 80
runner steps exited 0:

- Production CPU build gate controls (compiled, never launched): gate-ON
  `make qwen36 C30E_CCTV_ENABLED=1` links the adapter objects with no
  test-hook symbols; gate-OFF `C30E_CCTV_ENABLED=0` links with zero
  `c30e_cctv_` symbols (compile-OFF noninterference); accelerated-backend and
  test-hook gate definitions are rejected.
- The 34 accepted standalone adapter fixture groups: 34/34 under a strict
  normal build and 34/34 under a fail-fast ASan+UBSan build.
- The accepted production lifecycle regressions: all scenarios pass under the
  normal and fail-fast sanitizer builds.
- The typed computational camera fixtures: 15/15 scenarios under the normal
  build and 15/15 under the fail-fast ASan+UBSan build.
- Protected-path check against the Q assignment baseline `79770968…`: PASS —
  every committed change is within the authorized scope.

Complete commands, logs, exit statuses, platform preflight, source/executable
bindings (`bindings.txt`, base_revision `23bf28ca…`) and the manifest are
retained. The earlier `C30E_E2_3C1_A`, `-R1`, `-R2`, `-R3` and `-R4` evidence
directories are unchanged.

### 34.6 Status, limitations and next safe action (Q)

The Qwen logical and CPU computational camera is installed at the actual
computational boundaries with the frozen typed adapter, the strict
observation scope, the dedicated request terminal and the fixed budget, and is
qualified by the bounded campaign above. Remaining limitations are honest and
unchanged: critical-path and recoverable-time eligibility remain UNKNOWN; the
detailed profile remains bound to ordinary single-slot CPU-only serving of the
supported 40-layer configuration (accelerated backends, multiplexed execution,
speculative verification, MTP draft work, rollback and unsupported topologies
are conservatively excluded); GPU/Metal cameras, C30d scalar emission,
worker-level and inner-MoE cameras are out of this installation's scope. This
executor does not self-accept; independent review remains required. Next safe
action: stop for independent review. Do not proceed to E2.3c1-M.

### 34.7 Verified push record (Q)

The E2.3c1-Q closure was pushed to `fork/feature-C30E-CCTV`; after the push,
local HEAD and `fork/feature-C30E-CCTV` were verified equal at
`88de3382f071d9f7c2c1fed6b3a60d9f9eeec558` (camera installation `23bf28ca…` +
evidence/handover closure `88de3382…`). The post-commit protected-path check
against the Q assignment baseline
`797709687388308cfca3eb7017636be63078d7e6` confirms every committed change is
within the authorized scope (c/qwen36.c camera installation, the focused
integration fixtures, the scoped qualification scripts, the scoped Q evidence
and the handover); the accepted adapter, recorder, validator, Metal backend,
Makefile, inference kernels, frozen E1, existing production binaries and all
historical evidence are unchanged. This record commit itself is pushed and
re-verified so the remote HEAD equals the final local SHA. Next safe action:
stop for independent review (§34.6). Do not proceed to E2.3c1-M.

## 35. E2.3c1-Q-R1 — Production camera eligibility and placement qualification

### 35.1 Continuity and baseline verification

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`cc8cf10b31643d755ae6217fe54d6c0de317f837` (the Q verified-push record).
§34 and the amended computational camera contract were read; the frozen
adapter, recorder and validator were not modified (SHA-256 bindings in the
Q-R1 evidence `bindings.txt` confirm the accepted components are
byte-identical to the Q revision). The worktree contained only unrelated
pre-existing untracked artifacts.

### 35.2 Q-F01 resolution — effective model eligibility

Root cause: `q36_cctv_topology_ok()` validated only the layer count, the
interleaved attention distribution and LFM3 exclusion. The actual
`moe_ex()` (c/qwen36.c:8090) takes the dense shared-expert path when
`E == 0 || (c->dense_layer && c->dense_layer[layer])` (c/qwen36.c:8094);
a dense checkpoint, `topk == 0` or a designated dense (mixed-dense / Flint)
layer is therefore a different computation than the routed MoE the
whole-MoE envelope observes. The positive fixture initialized Cfg with zero
experts, so the Q campaign observed a configuration the camera must not
claim.

Correction (smallest sufficient, source-derived): `q36_cctv_topology_ok()`
now also requires `c->n_experts > 0 && c->topk > 0` and refuses any
configuration with a designated dense layer (`c->dense_layer &&
c->dense_layer[i]` for any i). The predicate mirrors the actual `moe_ex()`
routed-path selection exactly; the supported configuration is the actual
Qwen3.6-35B-A3B binding (docs/qwen36.md: 256 experts, top-8 + 1 shared;
source default `load_cfg`: `n_experts = 256; topk = 8; dense_layer = NULL`
absent `mlp_only_layers`). Dense, mixed-dense and alternate configurations
are conservatively excluded — explicitly refused, never silently observed.
No adapter change; the cached per-process check is unchanged.

Fixture corrections: the positive topology fixture now initializes the
actual supported routed configuration (`n_experts = 256`, `topk = 8`,
`dense_layer = NULL`). Two focused negative controls were added:
`topology-dense` (`n_experts = 0`, `topk = 0`) and `topology-mixed-dense`
(one designated dense layer). Both must refuse detailed observation
(camera never engaged, zero admitted forwards) and preserve the accepted
lifecycle-only footage (3 records, legacy END terminal unchanged). Both
pass under the strict normal build and the fail-fast ASan+UBSan build.

### 35.3 Q-F02 resolution — actual call-site qualification

Evidence classification: the typed integration fixtures
(`c/tests/test_qwen36_cctv_typed.c`) are documented in their header as
HELPER-LEVEL INTEGRATION qualification. They drive the exact production
camera functions (the same `q36_cctv_*` functions the production call sites
invoke) with a supplied Cfg, reproducing the surrounding Qwen control flow
synthetically; the computational operations between boundaries are
synthetic, NOT actual inference execution. This classification is accurate
and was not upgraded beyond the evidence.

Negative placement controls (source-mutation, disposable copies only): four
mutation controls were added to the qualification runner. Each applies its
edit to `c/qwen36.c` in a throwaway temporary copy (the working tree is
never mutated; no build artifact is copied), rebuilds the typed fixture
against the mutated source and requires the corresponding scenario to FAIL:

1. `mutation-moe-eligibility` — removes the MoE binding from
   `q36_cctv_topology_ok()`: `topology-dense` must fail
   (detected: "dense configuration must not be observed").
2. `mutation-verify-close` — removes the speculative-verify boundary
   `forward_begin(VERIFY)` call: `verify-close` must fail
   (detected: "closed window admits no further forward").
3. `mutation-op-kind` — swaps ATTENTION/DELTANET operation kinds:
   `validator` must fail (detected: "first forward not observed"; the
   source-derived validator rejects the wrong kinds).
4. `mutation-layer-boundary` — skips the layer-7 envelope begin:
   `two-forward` must fail (detected: "first forward not observed"; the
   hierarchy/containment checks reject the missing boundary).

All four were detected; each mutation record exits 0 only when its scenario
fails as required. These controls demonstrate that omitted or incorrectly
positioned production hooks in the actual source are detected by the
qualification, within the helper-level scope above.

Eligibility-transition invariant (post-admission ineligible path): the
ineligible-return path in `q36_cctv_forward_enter()` was inspected for
leaving an open detailed window across unobserved computation. The
transition is proven unreachable within the supported production profile
(proof documented in the `q36_cctv_forward_enter()` source comment):

- The only call sites that carry a phase marker are the `q36_serve_start`
  prefill (PREFILL marker around the actual `step_ex_control` invocation)
  and the `q36_spec_step` ordinary single-row decode branch (DECODE marker
  around `step()`); both always run with `g_q36_rowwise == 0`.
- Every other eligibility predicate is static for the request: selection,
  admission and context are fixed at ACCEPT; `g_q36_mux_slots`, the
  Vulkan/CUDA chains and `g_q36_mtp.on` are fixed at engine initialization;
  the topology binding is cached and model-static.
- The only per-call predicate (`g_q36_rowwise`) is 1 solely on the
  speculative-verify branch, which never sets a phase marker and closes the
  window through `q36_cctv_verify_boundary()` before its forward. The
  `C30E_FIRST_DIVERGENCE` diagnostic probe also sets `g_q36_rowwise`, but
  it is outside the supported production profile (the define is absent from
  the qualified production build), never carries a phase marker, and its
  `step_ex` invocation reaches `forward_enter` with phase NONE, returning
  before the eligibility check.
- Forward windows open and close within a single `step_ex_control`
  invocation (enter → leave/cancel); consecutive marker-carrying forwards
  cannot overlap. Hence an admitted eligible forward implies every later
  marker-carrying forward is eligible, and the ineligible path cannot span
  unobserved computation.

No adapter modification and no fabricated phase were needed; the frozen
adapter expresses the verify boundary through its documented unsupported
closure.

Retained coverage (unchanged obligations): explicit prefill/decode phase
selection (phase never inferred from row count); actual processed rows
after prefix reuse (`np - reuse`); no fabricated prefill on full cache
restoration (`reuse == np` never reaches the prefill call); layer,
attention, DeltaNet and whole-MoE boundaries; poll/cancellation and forward
return paths (abort-before-layer, cancel-between-layers, partial-failure
scenarios); unsupported-invocation exclusion and permanent detailed-window
closure (topology-unsupported, excluded-paths, verify-close,
admission-fail scenarios).

### 35.4 Qualification campaign and evidence (Q-R1)

Command (from the repository root, baseline `cc8cf10b…`):

    C30E_Q_EVIDENCE_DIR="docs/experiments/evidence/C30E_E2_3C1_Q_R1/run-20261216-Q-R1" \
    Q_ASSIGNMENT_BASELINE="cc8cf10b31643d755ae6217fe54d6c0de317f837" \
    sh c/tests/run_qwen36_cctv_q.sh

Exit status 0. Evidence
`docs/experiments/evidence/C30E_E2_3C1_Q_R1/run-20261216-Q-R1/`: 88 runner
steps, all exit 0 (`status.tsv`); 94-file committed manifest `SHA256SUMS`
(SHA-256
`c3f506a8b6c2c5b1976b84fa6cb73af03fedceb06b7ef709d19732ad1d79ec62`),
independently rechecked `shasum -a 256 -c` → all 94 entries OK.

- Production CPU build gate controls (compiled, never launched): gate-ON
  `make qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0` links
  the adapter objects with no test-hook symbols; gate-OFF
  `C30E_CCTV_ENABLED=0` links with zero `c30e_cctv_` symbols
  (compile-OFF noninterference); accelerated-backend and test-hook gate
  definitions are rejected.
- The 34 accepted standalone adapter fixture groups: 34/34 under a strict
  normal build and 34/34 under the fail-fast ASan+UBSan build; the approved
  805-event planned allocation (t23 capacity reservation) is unchanged and
  passes.
- The accepted production lifecycle regressions: all scenarios pass under
  the normal and fail-fast sanitizer builds (fixture source unchanged).
- The typed computational camera fixtures: 17/17 scenarios under the normal
  build and 17/17 under the fail-fast ASan+UBSan build (the 15 accepted
  Q scenarios preserved unchanged plus the two Q-F01 negative controls).
- The four Q-F02 mutation controls: all detected (exit 0 as required).
- Protected-path check against the Q-R1 baseline `cc8cf10b…`: PASS (the
  pre-commit check reports no committed differences; the post-commit check
  is recorded in §35.6).

Source/executable bindings (`bindings.txt`, base_revision `cc8cf10b…`):
working-tree SHA-256 of the corrected sources — `c/qwen36.c`
`0685f5ace3916b44c02d720a94acc39b172846b13ac9c60a72fe43228cf93b6a`,
`c/tests/test_qwen36_cctv_typed.c`
`d459c4d0de189c4fc3e319ac15fcc93508decd4c74f3aef7138c4486128a6934`,
`c/tests/run_qwen36_cctv_q.sh`
`316eca173dfb1fa7f830b41e28b653cffbc54dc7555b75d888c5b520d49c7489`,
`tests/check_c30e_protected_paths.sh`
`1634118d6c071ca6bf15e3a1b92fdbb7816af75b4e3fcb6aed2e311b6dfa9bab` — were
re-verified equal to the committed content after the campaign; the accepted
adapter/recorder/validator sources and all campaign executables are hashed
in `bindings.txt`. The earlier `C30E_E2_3C1_A`, `-R1`, `-R2`, `-R3`, `-R4`
and `-Q` evidence directories are unchanged.

### 35.5 Status, limitations and next safe action (Q-R1)

Honest limitations (unchanged in kind, now explicit in the fixture header):
the typed fixtures are helper-level integration qualification — the
surrounding Qwen control flow is reproduced synthetically and the
computational operations between boundaries are synthetic, not actual
inference execution. The actual production hook placement inside
`step_ex_control`, `layers_forward_control`, `q36_serve_start` and
`q36_spec_step` is qualified by source inspection against the inspected
call-site matrix (§34.2), the production CPU build gate, and the mutation
controls that prove the qualification detects omitted or misplaced hooks in
the actual source; the production path itself is not executed model-free
(weights are required). No stronger claim is made. The approved fixed budget
(726 computational + 3 lifecycle + 76 reserved C30d + 218 unallocated;
1,024 physical / 1,023 usable ring slots; 64 MiB aggregate ceiling; one
producer, one collector, one terminal drain) is unchanged; no per-event
allocation, new synchronization or schema feature was introduced.
Critical-path and recoverable-time eligibility remain UNKNOWN.

This executor does not self-accept; independent review remains required.
Next safe action: stop for independent review. Do not proceed to E2.3c1-M.

### 35.6 Verified push record (Q-R1)

The E2.3c1-Q-R1 closure was pushed to `fork/feature-C30E-CCTV`. The
correction commit is `79704c6fb8eb9786335eb4a1e8cfab60ed6324f6` (camera
eligibility correction, helper-level evidence classification, mutation
controls, Q-R1 evidence and handover §35). The post-commit protected-path
check against the Q-R1 assignment baseline
`cc8cf10b31643d755ae6217fe54d6c0de317f837` passed (exit 0): every committed
change is within the authorized scope (`c/qwen36.c` eligibility correction,
the focused integration fixtures, the scoped qualification runner,
`tests/check_c30e_protected_paths.sh`, the scoped Q-R1 evidence directory and
the handover). The accepted adapter, recorder, validator, Metal backend,
Makefile, inference kernels, frozen E1, existing production binaries and all
historical evidence (including the `C30E_E2_3C1_Q` evidence directory) are
byte-identical to the baseline. This record commit itself is pushed and
re-verified so the remote HEAD equals the final local SHA. Next safe action:
stop for independent review (§35.5). Do not proceed to E2.3c1-M.

## 36. E2.3c1-Q-R2 — Final CPU camera qualification closure

### 36.1 Continuity and baseline verification (Q-R2)

Assignment baseline verified before changes: branch `feature-C30E-CCTV`; local
HEAD, the `fork/feature-C30E-CCTV` tracking ref and `git ls-remote fork
feature-C30E-CCTV` all equal
`89527892761d2a3e4d9f7abe1955b7bd2d6e273d` (the Q-R1 verified-push record).
§§34–35, the amended E2.3c1 computational camera contract (R1) and the contract
amendment were read; the Q-R1 eligibility-transition reasoning (§35.3) was
preserved — no concrete evidence contradicted it. The worktree held only
unrelated pre-existing untracked artifacts. Only the two residual obligations
were closed; no model was launched, accelerated CCTV was not enabled, Metal
integration was untouched and E2.3c1-M was not started.

### 36.2 Exact supported topology eligibility (obligation 1)

`q36_cctv_topology_ok()` was conservative at the `n_experts > 0 && topk > 0`
level, which admits unqualified routed-MoE configurations. It is now bound to
the documented supported Qwen3.6-35B-A3B computational profile (`docs/qwen36.md`):
exactly `n_experts == 256`, `topk == 8`, `n_layers == 40`, `!lfm3`, the
interleaved `is_attn[i] == (i % 4 == 3)` distribution (Attention on 3,7,…,39;
DeltaNet on the other 30) and no designated dense layer. Alternate expert counts
and routing widths are explicitly refused, never silently observed as the
supported MoE. The source comment records that a merely positive expert
count/topk does not establish the supported profile.

The two focused negative fixtures are `topology-expert-count` (`n_experts = 128`,
topk 8) and `topology-routing-width` (`n_experts = 256`, topk 4). Each must
refuse detailed observation (camera never engages, zero admitted forwards, zero
typed computational capture) and preserve lifecycle-only evidence (3 records,
legacy `END` terminal unchanged). Both pass under the strict normal build and
the fail-fast ASan+UBSan build. The prior positive and negative scenarios
(`topology-dense`, `topology-mixed-dense`, `topology-unsupported`,
`excluded-paths`, all prefill/decode/reuse/verify/abort/cancel scenarios) are
preserved unchanged; the positive fixture already binds the supported
256-expert/top-8 routed configuration.

### 36.3 Actual production call-site qualification (obligation 2)

Evidence classification is explicit and not upgraded beyond the evidence:

- **Adapter qualification** — the 34 accepted standalone adapter fixture
  groups (recorder/capture/validator, schema and event-budget invariants),
  unchanged.
- **Helper-level integration qualification** — `test_qwen36_cctv_typed.c`
  drives the exact production `q36_cctv_*` camera functions with a supplied
  Cfg; the surrounding Qwen control flow is reproduced synthetically and the
  operations between boundaries are synthetic. The four preserved Q-R1
  mutation controls (`moe-eligibility`, `verify-close`, `op-kind`,
  `layer-boundary`) mutate camera helper bodies on disposable copies and prove
  helper behaviour only. They are NOT evidence of production call-site
  placement.
- **Production source-placement qualification** — the new bounded,
  model-free verifier `c/tests/check_qwen36_cctv_call_sites.py` reads one source
  file, brace-extracts only `step_ex_control`, `layers_forward_control`,
  `q36_spec_step` and `q36_serve_start`, and checks 14 named hook placements
  relative to the actual computational boundaries. It is a focused structural
  checker, not a static-analysis framework, and does not duplicate the
  production control flow in a fixture. Coverage: prefill phase marker and
  processed rows `np - reuse` after prefix reuse; full-cache-restore exclusion
  (no fabricated prefill on `reuse == np`); ordinary decode phase selection;
  forward enter/leave, layer enter/leave, Attention, DeltaNet and whole-MoE
  envelopes; verify-boundary placement before the speculative forward; the
  stopped and failed-layer cancellation paths and the normal forward-return
  path. The positive record reports `CHECK …: PASS` for all 14 and
  `SOURCE PLACEMENT: PASS (14/14 checks passed)`.
- **Actual inference execution qualification** — remains DEFERRED (weights are
  required). No stronger claim is made.

Thirteen focused negative source-mutation controls operate on disposable copies
of `c/qwen36.c` (the working tree is never touched and no build artifact is
copied). Each removes or mispositions an actual production hook invocation —
prefill marker, prefill rows, full-restore prefill injection, decode marker,
forward enter, forward leave, stopped cancel, failed-layer cancel, layer enter,
Attention op-enter (moved after `attention()`), DeltaNet op-enter, MoE enter and
verify boundary — and requires a nonzero verifier exit, exactly one failed
check, the specific expected `CHECK <id>: FAIL [<token>]` line, and no
`verifier-error`/`Traceback`. All 13 were detected for their intended reason
(e.g. `CHECK op-attention: FAIL [op-attention-mispositioned]`,
`CHECK full-restore-exclusion: FAIL [full-restore-prefill-fabricated]`). A
compilation failure, unrelated crash or arbitrary nonzero exit cannot satisfy
these controls. Detection lines are retained in `callsite-mutation-*.log`.

### 36.4 Preservation and qualification campaign (Q-R2)

The accepted adapter, recorder, validator, schema, lifecycle semantics, the
805-event planned allocation (t23 capacity reservation), the 726 computational
+ 3 lifecycle + 76 reserved C30d + 218 unallocated budget, 1,024 physical /
1,023 usable ring slots, the 64 MiB aggregate ceiling and all protected paths
are preserved. SHA-256 bindings in `bindings.txt` confirm the six
adapter/recorder/validator sources are byte-identical to the Q-R1 revision;
`tests/check_c30e_protected_paths.sh` was extended only to authorize the new
verifier script, the Q-R2 evidence directory and this handover.

Command (repository root, baseline `8952789276…`):

    C30E_Q_EVIDENCE_DIR="docs/experiments/evidence/C30E_E2_3C1_Q_R2/run-20261216-Q-R2" \
    Q_ASSIGNMENT_BASELINE="89527892761d2a3e4d9f7abe1955b7bd2d6e273d" \
    sh c/tests/run_qwen36_cctv_q.sh

Exit status 0. Evidence
`docs/experiments/evidence/C30E_E2_3C1_Q_R2/run-20261216-Q-R2/`: 106 runner
steps, all exit 0 (`status.tsv`), 114 files, a committed 112-entry manifest
`SHA256SUMS` (SHA-256
`eda12b8fc52a357d481684b38b023d28cb36addf41af721f1def0b9090376bfa`),
independently rechecked `shasum -a 256 -c` → all entries OK
(`manifest-verification.txt`). Results:

- Production CPU build gates (compiled, never launched): gate-ON
  `make qwen36 C30E_CCTV_ENABLED=1 METAL=0 CUDA=0 HIP=0 VK=0 XDNA=0` links the
  adapter objects with no test-hook symbols; gate-OFF `C30E_CCTV_ENABLED=0`
  links with zero `c30e_cctv_` symbols; accelerated-backend and test-hook gate
  definitions rejected.
- 34/34 accepted adapter fixture groups under the strict normal build and
  34/34 under fail-fast ASan+UBSan (including t23 805-event capacity plan).
- Accepted production lifecycle regressions: 18 cases × normal and fail-fast
  ASan+UBSan, all pass (fixture source unchanged).
- Typed computational camera fixtures: 19 scenarios per build under the normal
  build and 19 under fail-fast ASan+UBSan, plus the separate `typed-normal-build`
  and `typed-san-build` steps (the 17 Q-R1 scenarios preserved unchanged plus
  the two Q-R2 topology negatives) — all pass.
- Four preserved Q-R1 helper-level mutation controls: all detected.
- Production source-placement: 14/14 checks PASS; all 13 call-site mutation
  controls detected for their intended reason.
- Protected-path check against baseline `8952789276…`: PASS (pre-commit check
  reported no committed differences; the post-commit check is recorded in
  §36.7).

Authoritative source/executable bindings (`bindings.txt`, base_revision
`8952789276…`): `c/qwen36.c`
`5e9017228dac9e8ba313781150c7d55daae75c3b8027f06c6fefbb111f3b6a45`,
`c/tests/test_qwen36_cctv_typed.c`
`504f86e4ffc7073346b1732cff2f78357a4b3762e8865e7366f040ed6ae63eb3`,
`c/tests/check_qwen36_cctv_call_sites.py`
`76a5e82fe9683d106abbb84dda11192d0f5195b4f53eff9c7f33b2a0b0662304`,
`c/tests/run_qwen36_cctv_q.sh`
`7606345a5d1e2b05de952a2a0974f6364f8feb4498f00c9ec07d4f4f9faf0b6f`,
`tests/check_c30e_protected_paths.sh`
`7f62669af78596bec2fe48f724c685f9fcf1e40c45ae6309cb9739ffb67c058d`. Each was
re-verified equal to the working-tree content after the campaign. Earlier
`C30E_E2_3C1_A/_R1/_R2/_R3/_R4/_Q/_Q_R1` evidence directories are unchanged.

### 36.5 Limitations (Q-R2)

Honest limitations are unchanged in kind: production source-placement
qualification is structural (actual hook invocations in the production source
relative to their boundaries), not model-free runtime execution of those call
sites; actual inference execution remains deferred. The typed fixtures remain
helper-level integration evidence. Critical-path and recoverable-time
eligibility remain UNKNOWN. The detailed profile stays bound to ordinary
single-slot CPU-only serving of the supported 40-layer 256-expert/top-8
configuration; accelerated backends, multiplexed execution, speculative
verification, MTP draft work, rollback, dense/mixed-dense topologies, alternate
expert counts and routing widths are conservatively excluded. GPU/Metal
cameras, C30d scalar emission and worker/inner-MoE cameras are out of scope.

### 36.6 Status and next safe action (Q-R2)

Both residual obligations are closed within their bounded scope: exact
supported-topology eligibility and production camera call-site placement
qualification. This executor does not self-accept; independent review remains
required. Next safe action: stop for independent review. Do not proceed to
E2.3c1-M.

### 36.7 Verified push record (Q-R2)

The E2.3c1-Q-R2 closure was pushed to `fork/feature-C30E-CCTV`. The correction
commit is `0428e0fefceece929a994120f5fd9130eb93103f` (exact supported-topology
binding, two negative topology fixtures, bounded production source-placement
verifier and 13 call-site mutation controls, Q-R2 evidence and handover §36).
After that push, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and
`git ls-remote fork feature-C30E-CCTV` were verified equal at
`0428e0fefceece929a994120f5fd9130eb93103f`. The post-commit protected-path
check against the Q-R2 assignment baseline
`89527892761d2a3e4d9f7abe1955b7bd2d6e273d` passed (exit 0): every committed
change is within the authorized scope (`c/qwen36.c` exact-topology binding, the
focused integration fixtures, the bounded call-site verifier, the scoped
qualification runner and protected-path script, the scoped Q-R2 evidence and
the handover). The accepted adapter, recorder, validator, schema, Metal backend,
Makefile, inference kernels, frozen E1, existing production binaries and all
historical evidence (including the `C30E_E2_3C1_Q` and `C30E_E2_3C1_Q_R1`
evidence directories) are byte-identical to the baseline. This record commit
itself is pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review (§36.5–§36.6). Do not proceed to
E2.3c1-M.

### 36.8 E2.3c1-Q-R2-E — Evidence packaging closure

Independent review accepted both engineering corrections within their bounded
source-level qualification scope. It found that the repository-wide `*.log`
ignore rule (`.gitignore:117`) had excluded 106 manifest-listed logs from the
committed Q-R2 evidence directory, so the committed tree did not contain the
evidence the 112-entry manifest describes. No evidence was regenerated and no
hash was changed to conceal a missing or mismatched file.

Baseline verified before changes: branch `feature-C30E-CCTV`; local HEAD, the
`fork/feature-C30E-CCTV` tracking ref and `git ls-remote fork feature-C30E-CCTV`
all equal `54a25616e98ad1a96478767efddc92e13e8e8ee4` (the Q-R2 verified-push
record). The original local evidence directory
`docs/experiments/evidence/C30E_E2_3C1_Q_R2/run-20261216-Q-R2/` was intact:
114 files on disk. From that directory, `shasum -a 256 -c SHA256SUMS` verified
all 112 manifest entries OK (exit 0; no FAILED lines). Comparing the
manifest-listed paths with the committed tree showed exactly 106 missing files,
all `*.log`; the two tracked files not in the manifest are `SHA256SUMS` itself
and `manifest-verification.txt`, as generated by the campaign.

The 106 original logs were scanned before staging: ASCII text only, small
(484 KiB total), with no credentials, tokens, API keys, passwords, private-key
material, home-directory paths, e-mail addresses, IP addresses or URLs. Only
those 106 files were force-staged (`git add -f`); the global gitignore rules
were not modified, and no source file, fixture, runner or hash file was changed.
The handover scenario count was corrected to 19 typed scenarios per build plus
the separate build step (17 preserved Q-R1 scenarios + the two Q-R2 topology
negatives). Verification of the complete manifest was then performed against an
isolated `git archive HEAD` extraction (not the working directory): all 112
entries exist and match their recorded hashes.

No model launch, compilation or test rerun was performed for this packaging
closure; the original evidence was intact and reused unchanged. No source was
modified, no Metal implementation was added and there is no self-acceptance.
Next safe action: stop for independent review.

### 36.9 Verified push record (Q-R2-E)

The E2.3c1-Q-R2-E evidence packaging closure was pushed to
`fork/feature-C30E-CCTV`. The correction commit is
`d036ec2aae7e0ff60616ec98cb3e8b6349cd15ee` (the 106 original manifest-listed
logs force-staged, the handover scenario-count correction and §36.8). After
that push, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and
`git ls-remote fork feature-C30E-CCTV` were verified equal at
`d036ec2aae7e0ff60616ec98cb3e8b6349cd15ee`. No source file, hash file,
gitignore rule, fixture, runner or evidence content was modified; no
compilation, test rerun or model launch was performed. This record commit
itself is pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review. Do not proceed to E2.3c1-M.

## 37. E2.3c1-M — Synchronous Metal camera architectural investigation (docs only)

### 37.1 Continuity and baseline verification

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`9101218af452e7653d12e8bbb0123ec7714ab2de` (the Q-R2-E verified-push
record). §§30–36, the amended E2.3c1 computational camera contract (initial +
R1 + the E2.3c1-A amendment), the CPU/Metal execution surveillance master and
the accepted E1 qualification records (final decision package row 5: D1–D4
ordinary pinned path, registration→submission→Completed→publication→consumer)
were read. No production source, adapter, recorder, validator, Makefile,
inference kernel or historical evidence was modified; no compilation, model
launch, service execution or Metal execution was performed.

### 37.2 E2.3c1-Q independent acceptance record

Per the independent review decision communicated with the E2.3c1-M assignment,
E2.3c1-Q is independently accepted within its bounded offline implementation,
source-placement and evidence qualification scope. The independent reviewer
verified all 112 committed evidence hashes of
`docs/experiments/evidence/C30E_E2_3C1_Q_R2/run-20261216-Q-R2/` (the
manifest whose packaging closure is recorded in §36.8–36.9). The acceptance
scope limits are unchanged: the typed fixtures remain helper-level
integration qualification; actual inference execution qualification remains
DEFERRED (weights required); the production camera remains qualified at the
source-placement, production-build-gate and mutation-control level. This
record documents an independently communicated reviewer decision; this
executor does not self-accept.

### 37.3 E2.3c1-M investigation outcome and contract document

The architectural investigation produced the dedicated installation contract
`docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md`
(baseline-bound, docs-only). Key verified findings:

- **Boundary inventory.** The three synchronous IQ2_XXS backend paths
  (`coli_iq2_gemv_outcome` backend_metal.mm:2686, `coli_iq2_gemm_outcome`
  :2821, `coli_iq2_multi_outcome` :2925) share one lifecycle skeleton:
  admission guard (`BackendCallGuard`, :1058) → argument/geometry validation →
  slab resolve with leases (`resolve`, :1723; `SlabLeaseScope`/
  `lease_bag_submit`, :1116–1151) → scratch serialization (`g_iq2_mtx`) →
  activation staging → encode → **commit is the real device-submission
  boundary** (`COLI_IQ2_SUBMITTED` set only after `[cb commit]`) → existing
  `waitUntilCompleted` → observed/effective terminal classification →
  publication (output copy). The private `ColiIq2Result` ABI
  (c30e_e1_iq2_result.h) is the existing typed observation channel.
- **GEMM caller absence.** `coli_iq2_gemm_outcome` / `coli_metal_iq2_xxs_gemm`
  have no production caller in `c/qwen36.c` or `c/colibri.c` at this revision;
  the Qwen S>1 expert path reaches the backend exclusively through MULTI
  (count=2 per 64-row chunk, qwen36.c:3407). The capacity plan binds to GEMV
  and MULTI; GEMM is declared unreachable in the supported profile.
- **Single-producer determination.** Every synchronous IQ2 Metal dispatch and
  every consumption/discard boundary in the supported single-slot profile runs
  on the engine-serving thread (`moe_gq_decode` is explicitly the engine
  thread, qwen36.c:7606–7607; the batched expert loop :7867/:7915 is serial;
  the OMP regions are non-Metal CPU paths). The recorder's single-producer
  invariant is preserved without new producers, staging or queues. The async
  `moe_submit_impl` MoE path, Vulkan/CUDA chains, qpack and non-IQ2 backend
  ops are excluded by design.
- **Consumption split.** Publication is backend-observed; consumption
  (`q36_e1_v2_accept` sites :3439/:7732–7733/:7993–7994) and discard
  (CPU-scratch overwrite :7669, fallback recompute :7672/:7686) are
  caller-observed — mirroring the accepted E1 v2 model.
- **Capacity insufficiency proof.** Source-backed command multiplicity
  (default decode: 640 GEMV commands; fuse-on: 40 MULTI; prefill batch-on:
  ≤256 MULTI; trunk projections parameterized by a checkpoint-format binding
  obligation 0≤T≤7/layer) yields worst-case full-coverage demand ≈4,704 GPU
  events per request — far beyond the 218 unallocated usable slots. Full
  coverage would require a separately reviewed ring amendment (not proposed
  as default).
- **Proposed bounded profile.** Per-forward declared command cap C_gpu=16
  (candidate; mechanism is the deliverable): worst case 2×16×4+2 = 130 events
  of the 218 unallocated slots, 88 left unallocated and unauthorized;
  reserved GPU sub-scope terminals (2 per request); existing loss counters
  authoritative; cap closure recorded as an explicit PROFILE_LIMIT scope
  disposition, never silent truncation; the accepted CPU 805-event plan,
  ring capacity, single-producer ownership and 64 MiB ceiling unchanged.
- **Smallest adapter extension (proposed, separately reviewed).** Two typed
  GPU constructors (`gpu_command_result` emitting the backend-observed
  chain REFUSED | COMMIT[→COMPLETED|ERROR][→PUBLISHED], and
  `gpu_command_disposition` emitting CONSUMED/DISCARDED at the actual caller
  boundary) plus bounded sub-scope metadata outside the recorder schema;
  adapter-assigned run-local command identity; additive only — the accepted
  CPU constructor set, scope semantics and R3-F01 terminal reservation are
  untouched. A new private plain-C `ColiIq2GpuTrace` ABI carries bounded
  typed facts across the C/ObjC++ boundary (backend supplies host timestamps
  only when the trace pointer is non-NULL; `ColiIq2Result` stays
  byte-identical; public backend symbols unchanged).
- **Timing/noninterference.** No new GPU waits, completion callbacks,
  allocations, locks or file writes; GPU elapsed time remains UNAVAILABLE
  (no Mach-relative conversion smuggled into host fields; device start/end
  never asserted; host submission-to-completion never relabeled GPU
  execution); lease ownership, command completion, publication, numerical
  behaviour and CPU fallback semantics preserved.
- **Frozen-schema limits declared, not worked around.** GPU device interval
  and clock error; SCHEDULED state; per-dispatch MULTI chains; parented
  per-command CPU-fallback TASK records; full-coverage footage; provenance
  authentication; async MoE observation — each UNAVAILABLE/excluded with
  reason (contract §2.6).
- **Build-gate fact.** The accepted gate hard-errors `C30E_CCTV_ENABLED=1`
  with `METAL=1`/`-DCOLI_METAL` (c/Makefile:52–58); a qualified Metal camera
  gate combination does not exist and its amendment is a protected-file
  change requiring separate authorization (contract M3 proposal only).

### 37.4 Proposed M implementation sequence (pending independent review)

Ordered stages with files, dependencies, rationale, verification obligations
and acceptance gates in contract §5: **M0** adapter GPU sub-scope amendment
(additive constructors + bounded metadata; standalone fixtures; 34 accepted
groups unchanged) → **M1** backend trace ABI (new private header; traced
variants; E1 byte-compatibility; compile-only at this stage) → **M2** Qwen
caller installation (folding at the §1.4 call sites, bounded pending-command
staging mirroring E1 v2 slice matching, consumption/disposition emission, cap
admission and closure; helper-level fixtures + placement verifier + mutation
controls) → **M3** build-gate amendment (protected Makefile; separate
authorization; gate ON/OFF symbol controls) → **M4** model-free qualification
fixtures and negative controls (scoped evidence, manifest, bindings) →
**M5** separately authorized live Metal qualification (real dispatch proof,
observer overhead bounds; no model launch or performance claim authorized
before it). No parallel source change; each stage keeps the accepted
recorder/validator, frozen E1 behaviour, C30d output semantics and inference
policy protected.

### 37.5 Status, limitations and next safe action

This is architectural investigation only: no production source modification,
no adapter/recorder/validator modification, no Makefile change, no
compilation, no model launch, no Metal execution, no optimization. The
proposed cap, adapter constructors, trace ABI and gate amendment are design
proposals pending independent architecture review; the trunk projection
format binding (T) and the engaged env-variant declaration are installation-
time source-verification obligations, not established facts of this
investigation. Critical-path and recoverable-time eligibility remain UNKNOWN.
This executor does not self-accept. Next safe action: stop for independent
architecture review of the contract document and this section. Do not begin
M0–M5 implementation, and do not treat this document as authorization for any
source change.

## 38. E2.3c1-M0 — Adapter GPU sub-scope implementation and standalone qualification

### 38.1 Continuity and baseline verification

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`2db7a6feb82b2ccf78d68f4598545cd2bfba4f33` (the M architectural-investigation
commit). §37, the Metal camera installation contract and the independent
review's seven binding corrections were read. The review accepted the
architectural direction subject to those corrections; they are recorded as
binding contract §0 and were applied before implementation. The worktree
held only unrelated pre-existing untracked artifacts.

### 38.2 Contract amendment

`docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md`
now carries §0 (the seven binding corrections, superseding): the authorized
budget (≤16 admitted commands per forward, two forwards, ENCODE retained as
a distinct event, maximum five events per command, 2×16×5 = 160 GPU events,
805-event CPU plan preserved, 965 of 1,023 usable slots planned, 58
unallocated); closure in bounded external metadata only; the cap as a
mathematical admission bound; the corrected full-coverage estimates (2,048
ring slots cannot accommodate ~4,704 events; 64 is the backend chunk limit,
not a forward-size limit; workload multiplicity binds at M2 caller
installation); explicit opt-in admission with full fact validation and
explicit E1↔CCTV enum translation; admission-versus-settlement separation;
MULTI reconciliation before any command-level disposition (CONSUMED and
DISCARDED never both emitted for one command); the checked-CLOCK_MONOTONIC
clock authority with the backend `mnow()` origin caveat for the future M1
trace contract; the standalone qualification matrix; and the authorized
scope. Inline superseded-flags were added at §2.2, §3.3 and §3.4.

### 38.3 Adapter implementation (additive GPU sub-scope)

`c/c30e_cctv_capture.h/.c` gained an additive synchronous GPU command
sub-scope; the accepted CPU API, statuses, lifecycle accounting (R3-F01
terminal reservation untouched — GPU constructors are not lifecycle
records), evidence semantics and schema are unchanged:

- `c30e_cctv_capture_gpu_profile_admit(ctx, cap, device_id, queue_id)`:
  explicit one-time opt-in on an ACTIVE context; cap 1..16; nonzero
  run-local logical device/queue identities; refusals make no recorder call
  and fabricate no loss. Contexts that never admit keep the accepted
  CPU-only behaviour (every GPU constructor reports UNSUPPORTED).
- `c30e_cctv_capture_gpu_command_result(ctx, parent, facts, out_token)`:
  validates every fact before emission (kind/submission/observed+effective
  terminal/publication/refusal domains, injected/encoded flags, layer,
  dispatch count, submission↔refusal consistency, publication requiring a
  completed submission with units, timestamp ordering, parent ownership as
  an open envelope frame of the current forward with layer agreement).
  Emits at most four events: `REFUSED` (with refusal reason), or
  `ENCODE?→COMMIT→COMPLETED|ERROR?→PUBLISHED?` — an unknown terminal is
  never translated into an error or a completion (explicit incomplete
  metadata instead). Fixed-size staging (32 command slots), no
  per-event allocation, no new synchronization.
- `c30e_cctv_capture_gpu_command_disposition(ctx, token, units, kind)`:
  command-level `CONSUMED`/`DISCARDED` emitted only after the complete
  published output is reconciled; partial reconciliations accumulate in
  bounded metadata without a command-level event; mixed-kind reconciliation
  marks the command-level disposition explicitly unavailable (the frozen
  validator's TERMINAL_EXCL prohibition is never violated); duplicate,
  stale, wrong-context, wrong-forward and overshooting settlements are
  refused without recorder calls and counted.
- Admission versus settlement closure: the per-forward cap closes
  ADMISSION only (`C30E_GPU_ADMISSION_CAP` metadata); already-admitted
  commands retain legitimate settlement afterwards; reserved terminal
  capacity is preserved (the request terminal remains emittable after GPU
  activity — proven by fixtures). Parent closure or request cancellation
  with pending commands records honest `UNRESOLVED`/`INCOMPLETE` metadata;
  nothing is fabricated. `finish_envelope` reconciles orphans (a no-op scan
  for contexts without GPU admissions).
- `c30e_cctv_capture_get_gpu_scope`: read-only bounded metadata copy
  (admission, caps, per-forward admitted counts, admission/settlement
  closures, event/command/settlement/unresolved/mixed/incomplete/refusal/
  timing counters). GPU scope closure lives only in this external metadata
  — no closure event is invented and no existing family is overloaded.
- Event semantics: schema-existing `C30E_EV_GPU` family; adapter-assigned
  run-local command/encoder identity; command-level dispatch identity;
  allowlisted pipeline labels (`iq2_xxs_gemv/gemm/multi`); each record
  carries its own observed host-stage timestamp (recorder reservation
  timestamps remain in headers); `DISCARDED` carries
  `host_consumed_ns = 0` (the schema has no discard-boundary field — the
  consumption field is not overloaded); `gpu_time_valid = 0`; device
  start/end, SCHEDULED, pipeline hash and clock error remain zero
  (explicitly unavailable). Runtime-OFF and compile-OFF report DISABLED
  without touching the recorder.

The GPU event bound is 160 = 2 forwards × 16 commands × 5 events; the ring
plan is 805 (preserved CPU allocation) + 160 = 965 of 1,023 usable slots,
leaving 58 unallocated and unauthorized beyond the declared plan. The
1,024/1,023 ring, single-producer ownership, terminal drain and the 64 MiB
aggregate ceiling are unchanged.

### 38.4 Standalone qualification (45 groups, model-free)

Eleven focused GPU fixture groups (t35–t45 of
`tests/test_c30e_cctv_capture_fixtures.c`) cover the review matrix:
admission/domain/one-time/CPU-isolation/runtime-OFF (t35); successful
lifecycle and exact footage semantics (t36); refused, failed, unknown and
malformed facts (t37); MULTI slice reconciliation, mixed dispositions and
settlement refusals (t38); the exact 16-command cap and two-forward
capacity (t39); admission versus settlement closure with reserved terminal
capacity (t40); parent and request cancellation with honest incomplete
metadata (t41); identity uniqueness/exhaustion, ownership and privacy
(t42); loss accounting without fabricated settlement (t43); frozen
validator compatibility with independent expectations (t44); and the
965-event capacity bound with actual allocation evidence (t45).

All 34 accepted CPU adapter fixture groups pass unchanged within the same
binary: 45/45 under the strict normal build and 45/45 under the fail-fast
ASan+UBSan build.

Validator qualification (t44) uses independent expectations from the
scenario plan and API identities (never from footage): the typed
qualification profile extended with the GPU family bit and the state rules
(COMPLETED_PUBLISHED, PUBLISHED_CONSUMED, TERMINAL_EXCL). The positive
control reaches `COMPLETE_FOR_PROFILE` with completeness established,
balanced conservation and `C30E_V_ELIG_UNKNOWN`. Negative controls: a
removed GPU event fails coverage (conservation alone does not qualify); a
wrong expected task identity is flagged `EXPECTED_CONFLICT`. Documented
frozen-validator behavior: a published command with an explicitly
unavailable command-level disposition (mixed reconciliation) is honestly
flagged `TEMPORAL_COVERAGE_MISSING` and such footage does not qualify as
complete — the mixed case is therefore qualified at adapter level (t38)
and intentionally excluded from validator-qualified footage; this is a
documented limitation, not a defect worked around.

Capacity evidence (t45): 965 events drained (805 TASK-family CPU plan
events — 726 computational + 3 lifecycle + 76 reserved stand-ins — plus
160 GPU events), with actual allocation evidence: adapter allocation
sites = 3 and `aggregate_allocation_bound` = 1,578,376 bytes against the
67,108,864-byte (64 MiB) ceiling; no loss, quality OK, clean closure,
conservation balanced.

Compile-OFF controls: the accepted compile-off fixture (rebuilt with the
adapter sources) and a focused GPU-stub probe both pass — every GPU
constructor reports DISABLED, the scope metadata stays zeroed, no recorder
linkage. Runtime-OFF is covered by t35.

### 38.5 Campaign and evidence

Command (repository root):

    sh c/tests/run_c30e_cctv_m0.sh

Exit status 0; 9/9 steps exit 0 (`status.tsv`). Evidence
`docs/experiments/evidence/C30E_E2_3C1_M0/run-20261216T072329Z/` (15
files): committed manifest `SHA256SUMS` (13 entries, SHA-256
`5aa5b2e610b8720d75e6a01fd9e68c399c72f30531593d2ee1686719c6e6e9b9`),
independently rechecked `shasum -a 256 -c` → all entries OK.
`bindings.txt` records base revision `2db7a6fe…`, the M0 baseline, the
SHA-256 of the changed adapter/fixture/runner/checker/contract sources,
the recorder/validator sources (hash-identical to the accepted baseline)
and every campaign executable. The pre-commit protected-path check reports
no committed differences; the post-commit check is recorded in §38.7.

### 38.6 Status, limitations and next safe action

This is standalone, model-free qualification: the GPU facts are synthetic
scenario inputs; no Metal device, backend call, model launch, service
execution or inference was involved or is claimed. GPU device execution
intervals, the SCHEDULED state and unqualified clock correlations remain
UNAVAILABLE. Command-level disposition for mixed reconciliation is
explicitly unavailable by design (bounded metadata only). The M1 backend
trace ABI, M2 Qwen caller installation, M3 build-gate amendment, M4
qualification and M5 live Metal qualification are NOT started; the M3
Makefile gate change remains a protected-file proposal requiring separate
authorization. Critical-path and recoverable-time eligibility remain
UNKNOWN. This executor does not self-accept. Next safe action: stop for
independent review. Do not begin M1.

### 38.7 Verified push record (M0)

The E2.3c1-M0 closure was pushed to `fork/feature-C30E-CCTV`. The
correction commit is
`d1d88606345995bc02c68ef4273cb05410e1d8ea` (22 files: the additive
adapter GPU sub-scope `c/c30e_cctv_capture.c/.h`, the 11 focused GPU
fixture groups in `tests/test_c30e_cctv_capture_fixtures.c` with the 34
accepted groups preserved, the scoped runner
`c/tests/run_c30e_cctv_m0.sh`, the scoped protected-path checker, the
Metal contract §0 corrections, the evidence directory
`docs/experiments/evidence/C30E_E2_3C1_M0/run-20261216T072329Z/` — all
13 manifest-listed entries, including the force-staged .log files ignored
by the repository-wide `*.log` rule — and handover §38).

The post-commit protected-path check against the M0 assignment baseline
`2db7a6feb82b2ccf78d68f4598545cd2bfba4f33` passed (exit 0): every
committed change is within the authorized scope. The recorder, validator,
schema, Metal backend, Makefile, Qwen production source, inference
kernels, frozen E1, existing production binaries and all historical
evidence are byte-identical to the baseline (the recorder/validator
source hashes are recorded in `bindings.txt`).

The evidence manifest was verified against an isolated extraction of the
committed Git tree (`git archive HEAD` into a temporary directory): all
13 manifest entries exist and match their recorded hashes, and the
extracted `SHA256SUMS` is itself
`5aa5b2e610b8720d75e6a01fd9e68c399c72f30531593d2ee1686719c6e6e9b9`.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV`
were verified equal at `d1d88606345995bc02c68ef4273cb05410e1d8ea`. This
record commit itself is pushed and re-verified so the remote HEAD equals
the final local SHA. Next safe action: stop for independent review
(§38.6). Do not begin M1.

## 39. E2.3c1-M0R — Five independent-review defect corrections (M0-F01..M0-F05)

### 39.1 Continuity and baseline verification

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`bb91f0d71af451bb462d2dd013b3e6ce4adad901` (the verified E2.3c1-M0 push
record). Handover §38 and the amended Metal camera installation contract
(§0 binding corrections) were read. The independent review verified all
13 committed M0 evidence hashes and independently reran all 45 standalone
fixture groups successfully, then exposed five model-free adversarial
failures: M0-F01 (contradictory observed/effective terminal facts accepted
with a GPU chain emitted), M0-F02 (premature mixed close of a three-slice
300-unit command; the third legitimate settlement refused), M0-F03 (a stale
token from a destroyed context numerically identical to a new command token
settled the new command), M0-F04 (unknown-terminal command classified
COMPLETE; settlement COMPLETE while admission remained open), M0-F05 (cap-16
GPU profile admitted against a 64-slot physical ring with 63 usable slots).
Only these five obligations were closed. The worktree held only unrelated
pre-existing untracked artifacts.

### 39.2 Contract amendment

`docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md`
now carries §0R (the six M0R binding corrections, superseding any
conflicting detail): 0R.1 the complete command-fact validation matrix
(E1 v2 `e1_iq2_op_v2_observe` mirror: refusal trichotomy, per-submission
fact domains, contradictory-terminal refusal, publication requires an
observed AND effective completion, GEMV/GEMM single-dispatch multiplicity,
nonzero submitted geometry axes, stage-timestamp existence and checked
monotonic order; terminal facts driven by the actual OBSERVED terminal;
production injection facts rejected with exactly one build-gated fixture
carrier that preserves the observed terminal and distinguishes the injected
outcome in bounded metadata); 0R.2 complete MULTI reconciliation (mixed
never terminates early; command-level CONSUMED/DISCARDED only for complete
homogeneous reconciliation; the additive bounded slice-identity interface
`c30e_cctv_capture_gpu_command_settle_slice` with a fixed per-slot bitmap —
a slice settles at most once); 0R.3 context-bound GPU settlement tokens
(adapter-owned run/request-identity mix, 58-bit tag + 6-bit command
identity, injective token equality); 0R.4 authoritative scope closure
(sticky OBSERVATION_FAILURE > INCOMPLETE > OPEN > MIXED (additive closure
state) > COMPLETE; COMPLETE requires closed admission and complete,
homogeneous accounting); 0R.5 actual capacity admission (the approved
1,024-physical/1,023-usable ring, sink ≥ 965, planned event bytes within
the recorder budget, 64 MiB aggregate ceiling — verified before any GPU
admission or emission); 0R.6 qualification and preservation.

### 39.3 Adapter implementation (additive; accepted CPU paths unchanged)

`c/c30e_cctv_capture.c/.h`:

- M0-F01: `gpu_validate_command_facts` — the complete matrix runs before any
  identity allocation, slot write or emission. Terminal facts now follow the
  OBSERVED terminal; a contradictory observed/effective pair is refused; an
  unknown observation stays explicitly incomplete (`observation_incomplete`,
  `commands_incomplete`) and is never translated. The production constructor
  rejects every `injected` fact; the build-gated
  `c30e_cctv_capture_test_gpu_command_result_injected` is the sole carrier
  of the injection domain (exact combination only; observed terminal
  preserved in footage; `commands_injected` metadata; scope version 2).
- M0-F02: aggregate settlement accumulates every legitimate disposition;
  mixed never closes early; completion (all published units reconciled)
  emits the command-level fact only for a homogeneous reconciliation, and
  marks a mixed reconciliation explicitly unavailable. New additive
  `c30e_cctv_capture_gpu_command_settle_slice(ctx, token, slice_id, units,
  disposition)`: slice_id 1..dispatch_count, fixed 512-bit per-slot bitmap,
  a slice settles at most once (duplicate and duplicate-partial accounting
  refused; overshoot refusal does not mark the slice); the aggregate
  interface is retained for unattributed partial accumulation; both share
  the completion rule and overshoot bound.
- M0-F03: at profile admission the adapter derives a bounded context tag
  (FNV-1a + avalanche over capture_id, request_id, request_sequence — the
  adapter-owned run/request identity; no raw pointer, no global state, no
  new synchronization). The settlement token embeds the tag's upper 58 bits
  and the run-local command identity's 6 bits (bounded by the 2×16 cap), so
  token equality implies context AND command identity; a stale token from a
  destroyed context can never settle a colliding command. Footage task
  identities, ownership/parent/forward checks and the refused-settlement
  guarantees (emit nothing; modify no other disposition) are preserved; the
  accepted CPU handle ABI is untouched.
- M0-F04: admission and settlement closure are separate authoritative
  transitions. Per-forward settlement closure priority: sticky
  OBSERVATION_FAILURE (loss path and identity-exhaustion path; never
  recomputed over) > INCOMPLETE (unresolved or incompletely observed
  command) > OPEN (admission open or pending settlements) > MIXED (additive
  `C30E_GPU_CLOSURE_MIXED`: fully reconciled with an explicitly unavailable
  command-level disposition) > COMPLETE (closed admission, complete
  homogeneous accounting). Recomputation is bounded by the forward's
  admitted command count and runs on every command/settlement state change;
  empty GPU scopes keep honest partial metadata (no fabricated closure, no
  invented recorder events).
- M0-F05: `c30e_cctv_capture_gpu_profile_admit` verifies the actual ring,
  sink and resource configuration against the authorized 805 + 160 =
  965-event allocation before any GPU admission or emission: approved
  1,024-physical/1,023-usable ring (965 planned, 58 unallocated, dedicated
  terminal reservations preserved), sink ≥ 965, planned event bytes within
  the recorder's authorized budget, and the preserved 64 MiB aggregate
  ceiling. Incompatible configurations are refused (INVALID_STATE) with no
  GPU admission state and no emission; the check exists only inside GPU
  profile admission, so accepted CPU-only behaviour and CPU fault-injection
  fixtures are unchanged.

The 965-event allocation (805 preserved CPU + 160 GPU of 1,023 usable
slots) and the 64 MiB aggregate ceiling are unchanged.

### 39.4 Regressions and baseline detection demonstration

Five deterministic regressions reproduce the five independently observed
failures: t46 (fact validation matrix incl. the reviewer's exact
contradictory-fact case, production-injection rejection and the
test-only injection carrier), t47 (three-slice 300-unit reconciliation,
slice-identity exactness, duplicate/duplicate-partial refusal, domain
misuse, overshoot without marking, per-command footage via the run-local
command identity), t48 (real stale token across a destroyed context with a
footage-demonstrated command-number/task-identity collision; refusal emits
nothing and modifies no disposition), t49 (empty scope, unknown terminal,
mixed-partial, new-after-settled, cap-with-pending, loss stickiness,
identity exhaustion), t50 (64-slot-ring rejection with CPU-only preservation,
insufficient-sink rejection, non-approved-ring rejection, approved
configuration control, runtime-OFF slice interface).

All 45 existing fixture obligations are preserved. Fixtures were adapted
only where the M0R API refinement legitimately requires it: scope version
1→2 (t35); closure expectations that encoded the M0-F04 defect (t36/t38
COMPLETE→OPEN while admission open); footage task-identity and per-command
census checks that assumed token == task identity (t36/t38/t44 — the token
is context-bound; command identity is carried by the footage command_id and
the chain's shared task identity); command-fact matrix adaptations
(t37: submission-unknown covered units, OTHER-terminal completion timestamp
unavailable; happy-fixture geometry axes nonzero).

Baseline detection is demonstrated by five baseline-API-only probes (one
per defect, embedded in the scoped runner): each is built against an
isolated `git archive` extraction of the assignment baseline and MUST fail
there — the recorded symptoms are exactly the reviewer's (F01: contradictory
facts accepted, status 0, token issued; F02: commands_mixed=1 after the
second settlement; F03: stale token=7, current token=7; F04: unknown-terminal
closure=COMPLETE and admission-open closure=COMPLETE; F05: cap-16 admitted
against the 64-slot ring, status 0) — while the same probes pass against
the corrected tree. The t46–t50 regressions pass after correction under
both strict normal and fail-fast ASan/UBSan builds.

### 39.5 Campaign and evidence

Command (repository root):

    sh c/tests/run_c30e_cctv_m0r.sh

Exit status 0; 29/29 steps exit 0 (`status.tsv`). Evidence
`docs/experiments/evidence/C30E_E2_3C1_M0R/run-20261216T080840Z/` (35
files): committed manifest `SHA256SUMS` (34 entries, SHA-256
`7d51f5cdafcb70d3956de3826d4d3b39e449d6edc582417fd65ce45c539cfd82`),
independently rechecked `shasum -a 256 -c` → all entries OK.
`bindings.txt` records base revision `bb91f0d7…`, the M0R assignment
baseline, the SHA-256 of the changed adapter/fixture/runner/checker/
contract sources, the recorder/validator sources (hash-identical to the
accepted baseline: observer `8b8cafdd…`, validator `124ab1ce…`) and every
campaign executable. `baseline-binding.txt` binds the isolated baseline
extraction. Qualification results: 50/50 fixture groups pass under the
strict normal build and under the fail-fast ASan+UBSan build; frozen
validator compatibility (t44) passes with independent expectations;
allocation-bound verification (t45) drains exactly 965 events (160 GPU +
805 CPU) with aggregate bound 1,580,440 bytes within the 67,108,864-byte
(64 MiB) ceiling; compile-OFF controls (accepted fixture + extended GPU
stub probe incl. the slice interface) and runtime-OFF noninterference pass.
The pre-commit protected-path check reports no committed differences; the
post-commit check is recorded in §39.7.

### 39.6 Status, limitations and next safe action

This is standalone, model-free qualification: the GPU facts are synthetic
scenario inputs; no Metal device, backend call, model launch, service
execution or inference was involved or is claimed. GPU device execution
intervals, the SCHEDULED state and unqualified clock correlations remain
UNAVAILABLE. Command-level disposition for mixed reconciliation remains
explicitly unavailable by design (bounded metadata only). The M1 backend
trace ABI, M2 Qwen caller installation, M3 build-gate amendment, M4
qualification and M5 live Metal qualification are NOT started; the M3
Makefile gate change remains a protected-file proposal requiring separate
authorization. Critical-path and recoverable-time eligibility remain
UNKNOWN. This executor does not self-accept. Next safe action: stop for
independent review. Do not begin M1.

### 39.7 Verified push record (M0R)

The E2.3c1-M0R correction was pushed to `fork/feature-C30E-CCTV`. The
correction commit is
`dfb3cc94e9351911fdec96212bcd2677912ffbe0` (43 files: the corrected
additive adapter GPU sub-scope `c/c30e_cctv_capture.c/.h`, the preserved
45 fixture obligations plus the five M0R regressions t46–t50 in
`tests/test_c30e_cctv_capture_fixtures.c`, the scoped M0R runner
`c/tests/run_c30e_cctv_m0r.sh` (with the five embedded baseline-API
detection probes), the scoped protected-path checker
`tests/check_c30e_protected_paths_m0r.sh`, the Metal contract §0R
corrections, the evidence directory
`docs/experiments/evidence/C30E_E2_3C1_M0R/run-20261216T080840Z/` — all
34 manifest-listed entries, including the force-staged .log files ignored
by the repository-wide `*.log` rule — and handover §39).

The post-commit protected-path check against the M0R assignment baseline
`bb91f0d71af451bb462d2dd013b3e6ce4adad901` passed (exit 0): every committed
change is within the authorized scope. The recorder, validator, schema,
Metal backend, Makefile, Qwen production source, inference kernels, frozen
E1, existing production binaries, the accepted M0 runner/checker and all
historical evidence (including the C30E_E2_3C1_M0 evidence directory) are
byte-identical to the baseline (the recorder/validator source hashes are
recorded in `bindings.txt`).

The evidence manifest was verified against an isolated extraction of the
committed Git tree (`git archive dfb3cc94…` into a temporary directory):
all 34 manifest entries exist and match their recorded hashes, and the
extracted `SHA256SUMS` is itself
`7d51f5cdafcb70d3956de3826d4d3b39e449d6edc582417fd65ce45c539cfd82`.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV`
were verified equal at
`dfb3cc94e9351911fdec96212bcd2677912ffbe0`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review (§39.6). Do not begin M1.

## 40. E2.3c1-M0R2 — Residual independent-review obligations (1–4)

### 40.1 Continuity and baseline verification

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`c2e67b5b7fb743298732aa62ef6095f5e50b357c` (the verified E2.3c1-M0R push
record). Handover §39 and the amended Metal camera installation contract
(§0R binding corrections) were read. The independent review verified all
34 committed M0R evidence hashes and independently reran all 50 existing
fixture groups successfully; the original five failure reproductions are
resolved. The review exposed four residual obligations: (1) exact slice
accounting (a three-slice 300-unit command with slice 1 settled at 300
units was accepted, emitting CONSUMED and reporting COMPLETE without
settling slices 2 and 3; the aggregate interface allowed bypass by mixing
identified and unidentified settlements), (2) authoritative final scope
closure (a finalized GPU scope below cap remained admission OPEN and
closure OPEN), (3) fixture-only outcome isolation (the production entry
accepted a NOT_SUBMITTED command carrying C30E_GPU_REFUSAL_TEST_INJECTED
and emitted REFUSED footage), and (4) exact context identity (the 58-bit
hashed settlement tag is a compressed hash with nonzero collision
possibility). Only these obligations were closed. The worktree held only
unrelated pre-existing untracked artifacts.

### 40.2 Contract amendment

`docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md`
now carries §0RR (the M0R2 residual corrections, superseding any
conflicting detail in §0/§0R or below): 0RR.1 exact slice accounting
(expected units bound to output slices from the actual synchronous command
geometry — submitted covered units must divide exactly by dispatch
multiplicity, per-slice units derived at publication; a slice settles at
most once with exactly its derived units; incorrect quantities refused
without bitmap/counter change; every declared slice must receive exactly
one complete disposition before command-level settlement; the aggregate
interface restricted to unambiguous complete single-output commands,
refused for multi-slice commands so identified/unidentified mixing cannot
bypass exact accounting; mixed-disposition semantics and the frozen
validator preserved); 0RR.2 authoritative final scope closure (admission
closed explicitly when the owning forward ends/is cancelled/is abandoned;
distinguishable CAP / FORWARD_CLOSED / OBSERVATION_FAILURE admission
reasons with first-authoritative-reason-wins; additive NO_COMMANDS closure
state for empty scopes without a completeness claim; finalized scopes
never OPEN; pending-unresolved stay INCOMPLETE; COMPLETE only within the
explicitly declared per-forward observation scope); 0RR.3 fixture-only
outcome isolation (all fixture-only outcome markers rejected through
production entry points including the test-injected refusal reason; any
unknown outcome dimension required for complete observation stays
explicitly incomplete even when another terminal dimension is known);
0RR.4 exact context identity (bounded typed token carrying the FULL
adapter-owned capture/request identity plus command identity, complete
identity compared exactly at settlement, no hashed aliasing, no collision-
freedom claim for generated UUIDs themselves, no raw pointers/global
synchronization/CPU handle ABI changes); 0RR.5 qualification and
preservation.

### 40.3 Adapter implementation (additive; accepted CPU paths unchanged)

`c/c30e_cctv_capture.c/.h`:

- Obligation 1: at the publication boundary a submitted command's covered
  units must divide exactly by its dispatch multiplicity (supported
  uniform output geometry) and the exact per-slice units are derived
  (non-uniform geometry refused before any allocation/emission).
  `c30e_cctv_capture_gpu_command_settle_slice` now requires exactly the
  derived per-slice units (incorrect quantity refused before any bitmap or
  counter change) and a slice settles at most once; with exact quantities
  and one settlement per slice the aggregate reaches the published total
  if and only if every declared slice has settled. The aggregate
  `c30e_cctv_capture_gpu_command_disposition` is refused for
  multi-slice commands (dispatch multiplicity > 1), closing the
  identified/unidentified mixing bypass; it remains for unambiguous
  complete single-output commands. Mixed-disposition accumulation, the
  complete-homogeneous command-level rule and TERMINAL_EXCL preservation
  are unchanged.
- Obligation 2: the owning forward's GPU admission closes explicitly when
  the forward frame is popped (end, cancellation or abandonment all funnel
  through it; forwards are admitted sequentially). Additive admission
  closure states FORWARD_CLOSED and OBSERVATION_FAILURE distinguish normal
  forward closure from cap closure and observation failure (loss and
  identity-exhaustion paths); the first authoritative reason wins and is
  never overwritten. Additive settlement-closure state NO_COMMANDS records
  an empty forward with closed admission explicitly — no observed
  commands, no completeness claim, no fabricated events. A finalized GPU
  scope never remains OPEN: pending-unresolved commands stay INCOMPLETE;
  fully reconciled admitted commands close COMPLETE only within the
  explicitly declared per-forward observation scope.
- Obligation 3: the validation matrix rejects the fixture-only
  C30E_GPU_REFUSAL_TEST_INJECTED refusal reason through every entry point
  (production and the build-gated injection carrier); the production
  refusal taxonomy is the remaining allowlisted domain. An unknown
  effective terminal with a known observed terminal now marks the command
  explicitly incompletely observed (counter + slot flag + INCOMPLETE
  closure), while the footage preserves the observed terminal.
- Obligation 4: the hashed 58-bit settlement tag is replaced by the
  bounded typed representation `c30e_cctv_gpu_token` (full capture_id +
  full request_id + run-local command_id; fixed 40 bytes; no allocation).
  The token is filled from the adapter-owned run/request identity at
  command creation; both settlement interfaces compare the COMPLETE
  identity exactly (field-wise comparison — no hashing, no aliasing).
  No raw pointers, no global state, no new synchronization, accepted CPU
  handle ABI untouched; footage task identities and the ownership/parent/
  forward checks are unchanged. No mathematical collision-freedom claim
  is made for generated UUIDs; distinct assigned identities match exactly.

The 965-event allocation plan (805 CPU + 160 GPU of 1,023 usable), the
64 MiB aggregate ceiling, all accepted CPU adapter semantics, the GPU
scope and terminal reservations and the frozen recorder/validator
contracts are preserved.

### 40.4 Regressions and baseline detection demonstration

Four focused deterministic regressions reproduce the residual obligations:
t51 (exact slice accounting: the reviewer's slice-1-at-300 reproduction,
settlement-mode bypass, incomplete slice coverage, incorrect quantities
refused without marking), t52 (final scope closure: below-cap forward end
→ FORWARD_CLOSED + COMPLETE; cap first-reason preservation; empty scope →
NO_COMMANDS; cancellation and abandonment closure; pending-unresolved
INCOMPLETE), t53 (fixture-only isolation: TEST_INJECTED refusal rejected
through production and the test carrier; the five production refusals
still accepted; unknown effective dimension explicitly incomplete with
INCOMPLETE closure), t54 (exact context identity: the token carries the
full adapter-owned capture/request identity — verified against
`get_identity`; a real stale token across a destroyed context with a
colliding command number is rejected by both settlement interfaces,
emitting nothing and modifying no disposition).

All 50 previously established qualification obligations are preserved.
Fixtures were adapted only where the M0R2 refinements legitimately
require it: typed settlement tokens throughout; multi-slice commands
settled through the exact slice interface (t38 cmd1: 10 uniform slices of
10 units preserving the partial-accumulation obligation; t44 cmd4/cmd5:
uniform slice settlements preserving the validator-qualified footage);
closure expectations that encoded the residual defect (t36: finalized
below-cap scope FORWARD_CLOSED + COMPLETE; t49 part 1: NO_COMMANDS); the
production refusal taxonomy (t37: TEST_INJECTED removed from the accepted
loop, explicit rejection check, counts 9→8 closed-unpublished and 11→10
footage); the effective-unknown incomplete dimension (t46:
commands_incomplete 1→2); and the Linux portability fix in t48 (PRIu64
receives its matching uint64_t argument type rather than an unsigned-
long-long cast; the collision fprintf now prints uint32 command numbers
and the exact capture-identity comparison).

Baseline detection is demonstrated by three baseline-API-only probes
(one per baseline-observable obligation) embedded in the scoped runner:
each is built against an isolated `git archive` extraction of the
assignment baseline and MUST fail there — the recorded symptoms are
exactly the reviewer's (R1: slice-1-at-300 accepted status 0 and aggregate
bypass accepted status 0; R2: finalized below-cap and empty scopes both
admission=0/closure=0 OPEN/OPEN; R3: TEST_INJECTED refusal accepted status
0 with one REFUSED event). Obligation 4 corrects a structural
hash-compression weakness with no baseline-observable failure; its
regression (t54) runs on the corrected tree. The M0R2 token ABI change
makes the old-API probes baseline-only; the corrected-tree regressions
for the same obligations are t51–t54, which pass under both strict normal
and fail-fast ASan/UBSan builds.

### 40.5 Campaign and evidence

Command (repository root):

    sh c/tests/run_c30e_cctv_m0r2.sh

Exit status 0; 15/15 steps exit 0 (`status.tsv`). Evidence
`docs/experiments/evidence/C30E_E2_3C1_M0R2/run-20261216T084717Z/` (22
files): committed manifest `SHA256SUMS` (20 entries, SHA-256
`3d66a326f2d27dcefd62d51dcd1b1a1cccdc5914e0189c3a831cd3102f011283`),
independently rechecked `shasum -a 256 -c` → all entries OK.
`bindings.txt` records base revision `c2e67b5b…`, the M0R2 assignment
baseline, the SHA-256 of the changed adapter/fixture/runner/checker/
contract sources, the recorder/validator sources (hash-identical to the
accepted baseline: observer `8b8cafdd…`, validator `124ab1ce…`) and every
campaign executable. `baseline-binding.txt` binds the isolated baseline
extraction. Qualification results: 54/54 fixture groups pass under the
strict normal build and under the fail-fast ASan+UBSan build; frozen
validator compatibility (t44) passes with independent expectations;
allocation-bound verification (t45) drains exactly 965 events (160 GPU +
805 CPU) with aggregate bound 1,581,712 bytes within the 67,108,864-byte
(64 MiB) ceiling; compile-OFF controls (accepted fixture + extended GPU
stub probe incl. the typed token interfaces) and runtime-OFF
noninterference pass. The pre-commit protected-path check reports no
committed differences; the post-commit check is recorded in §40.7.

### 40.6 Status, limitations and next safe action

This is standalone, model-free qualification: the GPU facts are synthetic
scenario inputs; no Metal device, backend call, model launch, service
execution or inference was involved or is claimed. GPU device execution
intervals, the SCHEDULED state and unqualified clock correlations remain
UNAVAILABLE. Command-level disposition for mixed reconciliation remains
explicitly unavailable by design (bounded metadata only). No mathematical
collision-freedom claim is made for the generated UUID identities
themselves; the settlement-token guarantee is exact matching of distinct
assigned identities without hash-induced aliasing. The M1 backend trace
ABI, M2 Qwen caller installation, M3 build-gate amendment, M4
qualification and M5 live Metal qualification are NOT started; the M3
Makefile gate change remains a protected-file proposal requiring separate
authorization. Critical-path and recoverable-time eligibility remain
UNKNOWN. This executor does not self-accept. Next safe action: stop for
independent review. Do not begin M1.

### 40.7 Verified push record (M0R2)

The E2.3c1-M0R2 correction was pushed to `fork/feature-C30E-CCTV`. The
correction commit is
`ab95fb679e232d9de159a6793b8787d73019b82c` (29 files: the corrected
additive adapter GPU sub-scope `c/c30e_cctv_capture.c/.h`, the preserved
50 qualification obligations plus the four M0R2 regressions t51–t54 in
`tests/test_c30e_cctv_capture_fixtures.c`, the scoped M0R2 runner
`c/tests/run_c30e_cctv_m0r2.sh` (with the three embedded baseline-API
detection probes), the scoped protected-path checker
`tests/check_c30e_protected_paths_m0r2.sh`, the Metal contract §0RR
corrections, the evidence directory
`docs/experiments/evidence/C30E_E2_3C1_M0R2/run-20261216T084717Z/` — all
20 manifest-listed entries, including the force-staged .log files ignored
by the repository-wide `*.log` rule — and handover §40).

The post-commit protected-path check against the M0R2 assignment baseline
`c2e67b5b7fb743298732aa62ef6095f5e50b357c` passed (exit 0): every
committed change is within the authorized scope. The recorder, validator,
schema, Metal backend, Makefile, Qwen production source, inference
kernels, frozen E1, existing production binaries, the accepted M0/M0R
runner/checkers and all historical evidence (including the
C30E_E2_3C1_M0 and C30E_E2_3C1_M0R evidence directories) are
byte-identical to the baseline (the recorder/validator source hashes are
recorded in `bindings.txt`).

The evidence manifest was verified against an isolated extraction of the
committed Git tree (`git archive ab95fb67…` into a temporary directory):
all 20 manifest entries exist and match their recorded hashes, and the
extracted `SHA256SUMS` is itself
`3d66a326f2d27dcefd62d51dcd1b1a1cccdc5914e0189c3a831cd3102f011283`.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV`
were verified equal at
`ab95fb679e232d9de159a6793b8787d73019b82c`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review (§40.6). Do not begin M1.

## 41. E2.3c1-M0R3 — Final exact settlement closure

### 41.1 Continuity and baseline verification

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`691e7844d08a13d899f6a22d1f478416e5922454` (the verified E2.3c1-M0R2 push
record). Handover §40 and the amended Metal camera installation contract
(§0RR binding corrections) were read. The independent review verified all
20 committed M0R2 evidence hashes and independently passed all 54 fixture
groups under normal and fail-fast ASan/UBSan builds. One residual
settlement loophole was independently reproduced on a GEMV command
publishing 100 units: (A) aggregate CONSUMED(50) followed by another
aggregate CONSUMED(50) incorrectly settled the command; (B) aggregate
CONSUMED(50) followed by identified slice 1 CONSUMED(100) incorrectly
settled the command despite reconciling 150 of 100 published units. Only
this settlement loophole was closed; the correction is minimal and does
not expand the architecture. The worktree held only unrelated
pre-existing untracked artifacts.

### 41.2 Contract amendment

`docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md`
now carries §0R3 (the M0R3 final exact settlement closure corrections,
superseding any conflicting detail in §0/§0R/§0RR or below): 0R3.1 atomic
complete aggregate settlement for single-output commands (quantity must
equal the complete published total exactly in one disposition; partial,
excessive and repeated quantities refused before any settlement state is
modified); 0R3.2 exact slice identities for MULTI settlement including the
multiplicity-one case (aggregate refused for MULTI; slice interface
refused for single-output commands; mixing prevented in both directions);
0R3.3 exact conservation at command-level settlement (the reconciled total
must equal the published total exactly, never merely reach or exceed it;
incremental reconciliation across distinct identified slices,
mixed-disposition semantics, unresolved closure and exact context identity
preserved); 0R3.4 reconciled fixtures and documentation; 0R3.5
qualification and preservation.

### 41.3 Adapter implementation (minimal; accepted CPU paths unchanged)

`c/c30e_cctv_capture.c/.h`:

- `gpu_command_disposition` (aggregate): restricted to single-output
  commands (refused for MULTI, including multiplicity one); settlement is
  atomic and complete — `resolved_units` must equal the published total
  exactly; partial, excessive and repeated quantities are refused before
  any settlement state is modified (only the refusal counter changes), so
  a rejected operation emits nothing, leaves the accounting intact, and a
  subsequent legitimate complete settlement succeeds. The defective
  partial-aggregate accumulation no longer exists.
- `gpu_command_settle_slice` (identified): restricted to MULTI commands
  (refused for single-output commands); exact per-slice identities,
  incremental reconciliation across distinct slices and mixed-disposition
  accumulation preserved.
- `gpu_settle_finalize`: command-level settlement now requires exact
  conservation — the reconciled total must equal the published total
  exactly; the equality guard refuses otherwise without emitting or
  changing state (unreachable under the exact per-interface rules; the
  guard makes the conservation requirement explicit).
- API documentation for both settlement interfaces reconciled.

The 805 CPU + 160 GPU = 965-event allocation, the 64 MiB aggregate
ceiling, all accepted CPU adapter semantics, the GPU scope and terminal
reservations, the frozen recorder/validator contracts and all historical
evidence are preserved.

### 41.4 Regressions and baseline detection demonstration

The focused regression t55 reproduces both independent findings against
the corrected tree: (A) two partial aggregate CONSUMED(50) calls are
refused, settle nothing, emit nothing, leave the accounting intact except
the refusal counters, and the subsequent legitimate complete settlement
succeeds; an excessive quantity is refused identically; (B) mixing is
prevented in both directions — slice settlement on a single-output command
is refused and the legitimate aggregate settlement succeeds, aggregate
settlement on a MULTI command (including multiplicity one) is refused and
the exact slice settlement succeeds; legitimate incremental reconciliation
across distinct identified slices and mixed-disposition unavailability are
preserved.

Earlier fixtures are reconciled with the corrected rules while preserving
their substantive obligations: t38's mixed reconciliation now runs across
distinct identified slices (2 × 50), its quantity/duplicate obligations
run through the exact slice interface, and its multiplicity-one command
settles through the exact slice case; t47's single-output part now
demonstrates the atomic complete aggregate (partial quantities refused,
accounting intact, subsequent complete settlement succeeds); no fixture
encodes the defective partial aggregate behavior as an expected success.
All other fixtures already used complete single-call aggregate settlements
or exact slice settlements and are unchanged.

Baseline detection uses one dual-tree probe (the typed-token settlement
API is present in both trees): built against an isolated `git archive`
extraction of the assignment baseline it MUST fail — the recorded symptoms
are exactly the reviewer's (A: partial aggregates accepted rc=0/0 with the
command settled; B: aggregate50 and slice100 both accepted with the
command settled at 150/100) — and built against the corrected tree it
MUST pass (both findings refused; legitimate settlements succeed).

### 41.5 Campaign and evidence

Command (repository root):

    sh c/tests/run_c30e_cctv_m0r3.sh

Exit status 0; 13/13 steps exit 0 (`status.tsv`). Evidence
`docs/experiments/evidence/C30E_E2_3C1_M0R3/run-20261216T092956Z/` (20
files): committed manifest `SHA256SUMS` (18 entries, SHA-256
`c6f4e640cc6690a76f96472817b717bcf929299f9c9ad1f297c74679559fdf46`),
independently rechecked `shasum -a 256 -c` → all entries OK.
`bindings.txt` records base revision `691e7844…`, the M0R3 assignment
baseline, the SHA-256 of the changed adapter/fixture/runner/checker/
contract sources, the recorder/validator sources (hash-identical to the
accepted baseline: observer `8b8cafdd…`, validator `124ab1ce…`) and every
campaign executable. `baseline-binding.txt` binds the isolated baseline
extraction. Qualification results: 55/55 fixture groups pass under the
strict normal build and under the fail-fast ASan+UBSan build; frozen
validator compatibility (t44) passes with independent expectations;
allocation-bound verification (t45) drains exactly 965 events (160 GPU +
805 CPU) with aggregate bound 1,581,712 bytes within the 67,108,864-byte
(64 MiB) ceiling; compile-OFF controls (accepted fixture + GPU stub probe)
and runtime-OFF noninterference pass. The pre-commit protected-path check
reports no committed differences; the post-commit check is recorded in
§41.7.

### 41.6 Status, limitations and next safe action

This is standalone, model-free qualification: the GPU facts are synthetic
scenario inputs; no Metal device, backend call, model launch, service
execution or inference was involved or is claimed. No M1 implementation
was started. GPU device execution intervals, the SCHEDULED state and
unqualified clock correlations remain UNAVAILABLE. Command-level
disposition for mixed reconciliation remains explicitly unavailable by
design (bounded metadata only). Critical-path and recoverable-time
eligibility remain UNKNOWN. This executor does not self-accept. Next safe
action: stop for independent review. Do not begin M1.

### 41.7 Verified push record (M0R3)

The E2.3c1-M0R3 correction was pushed to `fork/feature-C30E-CCTV`. The
correction commit is
`2f9f4ebcc2ee791b7e1cd536f02a2d8810aeba5c` (27 files: the minimally
corrected additive adapter GPU sub-scope `c/c30e_cctv_capture.c/.h`, the
reconciled fixture suite with the M0R3 regression t55 in
`tests/test_c30e_cctv_capture_fixtures.c`, the scoped M0R3 runner
`c/tests/run_c30e_cctv_m0r3.sh` (with the embedded dual-tree detection
probe), the scoped protected-path checker
`tests/check_c30e_protected_paths_m0r3.sh`, the Metal contract §0R3
corrections, the evidence directory
`docs/experiments/evidence/C30E_E2_3C1_M0R3/run-20261216T092956Z/` — all
18 manifest-listed entries, including the force-staged .log files ignored
by the repository-wide `*.log` rule — and handover §41).

The post-commit protected-path check against the M0R3 assignment baseline
`691e7844d08a13d899f6a22d1f478416e5922454` passed (exit 0): every
committed change is within the authorized scope. The recorder, validator,
schema, Metal backend, Makefile, Qwen production source, inference
kernels, frozen E1, existing production binaries, the accepted M0/M0R/
M0R2 runner/checkers and all historical evidence (including the
C30E_E2_3C1_M0, -M0R and -M0R2 evidence directories) are byte-identical
to the baseline (the recorder/validator source hashes are recorded in
`bindings.txt`).

The evidence manifest was verified against an isolated extraction of the
committed Git tree (`git archive 2f9f4ebc…` into a temporary directory):
all 18 manifest entries exist and match their recorded hashes, and the
extracted `SHA256SUMS` is itself
`c6f4e640cc6690a76f96472817b717bcf929299f9c9ad1f297c74679559fdf46`.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV`
were verified equal at
`2f9f4ebcc2ee791b7e1cd536f02a2d8810aeba5c`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review (§41.6). Do not begin M1.

## 42. E2.3c1-M1 — Metal backend observation ABI (compile-only)

### 42.1 Continuity and baseline verification

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`df50a963e0c5f2c75793ce013acc0c2bb5b681b8` (the verified E2.3c1-M0R3 push
record). Handover §§37–41 and the amended Metal camera installation
contract (especially the superseding decisions §0–§0R3 and the §5 M1
implementation boundary) were read. The worktree held only unrelated
pre-existing untracked artifacts.

### 42.2 Independent M0 acceptance record

Per the independent review decision communicated with the E2.3c1-M1
assignment, independent acceptance of M0 through M0R3 is granted within
the bounded standalone qualification scope: the reviewer verified all 34
(M0R) and 20 (M0R2) and 18 (M0R3) committed evidence hashes respectively,
independently reran all 50 (M0R2) and 55 (M0R3) fixture groups successfully,
and the M0–M0R3 defect corrections are accepted. The acceptance scope
limits are unchanged: standalone model-free qualification; GPU device
execution intervals, SCHEDULED state and unqualified clock correlations
remain UNAVAILABLE; live Metal qualification (M5) remains separately
authorized and not started. This record documents an independently
communicated reviewer decision; this executor does not self-accept.

### 42.3 Contract amendment

`docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md`
now carries §0M1 (the M1 backend observation ABI implementation record,
superseding any conflicting detail below — explicitly the §2.1/§4.1
proposal of the backend `mnow()` origin for trace timestamps, which the §0.5
binding clock decision supersedes): 0M1.1 the private plain-C
`ColiIq2GpuTrace` ABI (bounded typed facts only — no pointers, GPU
addresses, model data or raw Metal handles; E1 domain mirrors with the
explicit E1↔CCTV translation left to the caller; never references the CCTV
adapter); 0M1.2 traced variants with the existing symbols delegating at
`trace=NULL` and `ColiIq2Result` byte-identical; 0M1.3 boundary placement
at the actual §1.2 execution boundaries (fresh state per call; admission/
refusal; checked workload facts; successful encoding; actual commit; the
observed terminal after the existing wait; the effective terminal and
fixture-only injection flag; actual publication — requested work never
reported as successfully published work); 0M1.4 the checked
CLOCK_MONOTONIC host-nanosecond clock domain (§0.5 binding decision; never
the `mnow()` mach origin; missing observations explicitly unavailable);
0M1.5 noninterference (no new synchronization/waits/callbacks/allocations/
file writes/Metal commands; leases, fallback, publication ordering,
numerics and E1 behavior preserved); 0M1.6 compile-only qualification.

### 42.4 Implementation (authorized scope only)

- `c/c30e_e1_iq2_gpu_trace.h` (new): the private plain-C trace ABI —
  `ColiIq2GpuTrace` (version, kind, submission, observed/effective
  terminal, publication, refusal, injected, dispatch multiplicity, checked
  per-dispatch geometry, covered output units in E1 semantics, and the
  three checked host-stage timestamps) plus the three traced-variant
  declarations. Builds on the frozen E1 result header; never includes or
  references the CCTV adapter.
- `c/backend_metal.mm`: the three synchronous IQ2_XXS outcome paths gained
  optional traced variants (`coli_iq2_gemv_outcome_traced`,
  `coli_iq2_gemm_outcome_traced`, `coli_iq2_multi_outcome_traced`); the
  accepted symbols keep their exact signatures and delegate with
  `trace=NULL`. Trace facts are recorded only at the actual boundaries:
  fresh state on entry (before the first early return); every refusal
  assignment mirrored; the checked workload facts (actual dispatch
  multiplicity — GEMV/GEMM 1, MULTI count — checked per-dispatch geometry,
  uniform across MULTI dispatches, and covered output units: GEMV O, GEMM
  batch*O, MULTI count*batch*O); the encode stamp after `endEncoding`; the
  commit stamp with the SUBMITTED flag in both the production path and the
  lifetime-test submission helper (`iq2_terminal_test_submit` carries the
  trace and records the same facts); the terminal mirror after
  `iq2_result_terminal` (observed terminal from the actual command-buffer
  status, never from the effective result; the fixture-only injection flag
  preserved); and the publication mirror only after the successful output
  copy. Clock: one checked `CLOCK_MONOTONIC` host-nanosecond reader
  (`iq2_trace_now`, the same validated conversion as the adapter's
  `capture_now`), read only under a non-NULL trace; a failed/out-of-range
  read leaves the timestamp explicitly unavailable (0). The backend
  `mnow()` profiling path is untouched and is never used for trace
  timestamps.
- `c/backend_metal.h`: authorized but NOT modified (byte-identical to the
  baseline — no backend public surface change was necessary).

Noninterference: a NULL trace incurs zero additional clock reads and zero
observation overhead; no new synchronization, waits, callbacks, allocations,
file writes or Metal commands; leases, the completion wait, publication
ordering, numerical behavior, CPU fallback semantics, the lifetime-test
terminal gate/injection semantics and all existing E1 behavior are
preserved. The diff is additive observation only (185 insertions, 6
modified lines — the three signature lines, two copy-failure refusal lines
and three lifetime-helper call sites); zero new compiler warnings against
the baseline in both configurations.

### 42.5 Qualification (compile-only; no backend execution)

`sh c/tests/run_c30e_cctv_m1.sh` — exit status 0; 18/18 steps exit 0:

- compile-only production configuration (`clang++ -x objective-c++
  -std=gnu++17 -fobjc-arc -O3 -DCOLI_METAL`) + defined-symbol check (the
  3 accepted outcome symbols + 3 traced variants);
- compile-only lifetime-test configuration (`-DCOLI_METAL_LIFETIME_TEST`)
  + defined-symbol check;
- frozen-E1 structure: the E1 result header and `backend_metal.h` are
  byte-identical to the baseline;
- existing-symbol compatibility against an isolated `git archive` baseline
  extraction compiled in the same configuration: the baseline object
  defines exactly the 3 accepted symbols; the corrected object defines
  them plus the 3 traced variants (purely additive);
- plain-C and Objective-C++ ABI compatibility checks (compile-only
  translation units pinning the frozen E1 layout — `ColiIq2Result` 24
  bytes with the accepted field offsets and domain values including
  `COLI_IQ2_REFUSAL_TEST_INJECTED == 6` — and the bounded 96-byte trace
  layout with every field offset, plus consistent declarations of all six
  symbols across the C/ObjC++ boundary);
- source-placement verification (`c/tools/verify_c30e_m1_trace_placement.py`):
  fresh init before the first early return; every refusal mirrored; the
  workload stamp between the ARGUMENT mirror and the first resolve; the
  encode stamp after `endEncoding`; the commit stamp after the SUBMITTED
  flag (production and lifetime helper); the terminal mirror after the E1
  classification; the publication mirror after the PUBLISHED flag; the
  NULL-trace delegation wrappers; the lifetime helper's trace parameter and
  commit stamp; clock discipline (one `clock_gettime`, inside the guarded
  helper only); and backend/trace-header adapter isolation — with three
  negative controls (missing commit marker, misplaced encode stamp, missing
  fresh-state init), each mutation REQUIRED to fail the verifier (all
  detected);
- the 55 accepted adapter fixture groups: 55/55 pass (the adapter,
  recorder, validator and schema are untouched by this stage);
- protected-path check against the assignment baseline (pre-commit: no
  committed differences; post-commit: recorded in §42.8).

### 42.6 Evidence

`docs/experiments/evidence/C30E_E2_3C1_M1/run-20261216T100005Z/` (25
files): committed manifest `SHA256SUMS` (23 entries, SHA-256
`0907f1a46e765f265859190eb7e3b4b9459fab65efcd089f92da8667beb0f053`),
verified `shasum -a 256 -c` → all entries OK. `bindings.txt` records the
base revision `df50a963…`, the M1 assignment baseline, the SHA-256 of the
changed/authorized sources (backend `.mm`/`.h`, trace header, frozen E1
result header, adapter/recorder/validator sources, ABI test, placement
verifier, fixtures, runner, checker, contract) and every campaign object/
executable. `baseline-binding.txt` binds the isolated baseline extraction.
The recorder/validator/adapter hashes are identical to the accepted
baseline (`8b8cafdd…`, `124ab1ce…`, `81519ffc…`).

### 42.7 Status, limitations and next safe action

This is a compile-only backend observation stage: no backend executable
was linked or run, no Metal device, dispatch, model launch, inference
execution or optimization was performed, and the 965-event allocation and
64 MiB ceiling are preserved (untouched adapter). GPU device execution
intervals, the SCHEDULED state and unqualified clock correlations remain
UNAVAILABLE. The trace ABI is qualified at the compile/declaration/
placement level; live Metal qualification (M5) and the Qwen caller
installation (M2) remain separate, not-started stages; the M3 build-gate
amendment remains a protected-file proposal requiring separate
authorization. Critical-path and recoverable-time eligibility remain
UNKNOWN. This executor does not self-accept. Next safe action: stop for
independent review. Do not begin M2 or M3.

### 42.8 Verified push record (M1)

The E2.3c1-M1 backend observation ABI was pushed to
`fork/feature-C30E-CCTV`. The correction commit is
`ba79bc9399851717b4e83cc8056de4e056244d42` (33 files: the authorized
backend observation ABI `c/backend_metal.mm` and the new private trace
header `c/c30e_e1_iq2_gpu_trace.h` (`c/backend_metal.h` authorized but
unchanged), the focused compile-only ABI qualification test
`c/tests/test_c30e_e1_iq2_gpu_trace_abi.c`, the source-placement verifier
`c/tools/verify_c30e_m1_trace_placement.py`, the scoped M1 runner
`c/tests/run_c30e_cctv_m1.sh`, the scoped protected-path checker
`tests/check_c30e_protected_paths_m1.sh`, the Metal contract §0M1 record,
the evidence directory
`docs/experiments/evidence/C30E_E2_3C1_M1/run-20261216T100005Z/` — all
23 manifest-listed entries, including the force-staged .log files ignored
by the repository-wide `*.log` rule — and handover §42).

The post-commit protected-path check against the M1 assignment baseline
`df50a963e0c5f2c75793ce013acc0c2bb5b681b8` passed (exit 0): every
committed change is within the authorized scope. The accepted capture
adapter, recorder, validator, schema, frozen E1 result header, Qwen
production source, Makefile, inference kernels, existing production
binaries, the accepted M0/M0R/M0R2/M0R3 runner/checkers and all historical
evidence (including the C30E_E2_3C1_M0, -M0R, -M0R2 and -M0R3 evidence
directories) are byte-identical to the baseline (the recorder/validator/
adapter source hashes are recorded in `bindings.txt`).

The evidence manifest was verified against an isolated extraction of the
committed Git tree (`git archive ba79bc93…` into a temporary directory):
all 23 manifest entries exist and match their recorded hashes, and the
extracted `SHA256SUMS` is itself
`0907f1a46e765f265859190eb7e3b4b9459fab65efcd089f92da8667beb0f053`.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV`
were verified equal at
`ba79bc9399851717b4e83cc8056de4e056244d42`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review (§42.7). Do not begin M2
or M3.

## 43. E2.3c1-M2 — Qwen caller installation (M2 implementation + model-free qualification)

### 43.1 Continuity and baseline verification

Assignment baseline verified before changes: branch `feature-C30E-CCTV`;
local HEAD and `fork/feature-C30E-CCTV` both
`9c331671643dec732bce421d4d92955abbc9c73e` (the verified E2.3c1-M1 push
record). Handover §§37–42, the amended Metal camera installation contract
(including all binding superseding decisions §0–§0M1) and the M2 assignment
were read. Independent acceptance of M0–M0R3 and M1 is granted within their
respective bounded qualification scopes. The worktree held only unrelated
pre-existing untracked artifacts at start.

### 43.2 M2.1 source inventory revalidation

The contract §1.4 inventory was revalidated against the baseline. Direct
synchronous backend invocation sites (all engine-serving-thread):
`q36_iq2_xxs_metal_try` (GEMV/trunk), `q36_iq2_xxs_metal_try_act` (GEMV,
down — structurally ineligible, `FB_DOWN` recorded),
`q36_iq2_xxs_metal_try2_act` (two sequential GEMV commands, gate+up),
`q36_iq2_xxs_metal_multi_w_raw` (MULTI). Indirect wrappers: `multi_w`,
`try2_batch`, `matmul_d`, `moe_gq_decode`, `moe_gq_run`; the `moe_vk_gq_cpu`
rows are the excluded Vulkan tier. GEMM remains caller-absent (no
`coli_iq2_gemm*` reference in `c/qwen36.c`/`c/colibri.c`); the GEMM kind is
covered synthetically only — no artificial production caller was created.
The single-producer/serial-execution determination and the accepted topology
binding (Qwen3.6-35B-A3B, 40 layers, interleaved Attention/DeltaNet, 256
experts, top-8, no dense/LFM3, single-slot ordinary serving, accepted
prefill/ordinary-decode boundaries, maximum two admitted forwards) are
reconfirmed unchanged. Async MoE, Vulkan/CUDA/HIP/XDNA, active qpack, MTP
and speculative verification remain excluded.

Corrected workload assumptions (contract §0M2.2): 64 is the backend MULTI
per-call batch chunk limit (Qwen chunks S>1 forwards at ⌈S/64⌉), not an
admitted-forward size limit. Supported-profile multiplicity bounds: default
decode 640 GEMV; fuse-on decode 40 MULTI (count=2K=16); batched prefill
Σ_e⌈n_e/64⌉ MULTI (count=2, ≤ K·P/64+256). The approved 16-command
per-forward cap is the mathematical admission bound.

Trunk projection format binding (contract §0M2.3): NOT established from
source-verified facts in this environment (no checkpoint; the documented
dense trunk formats are the int8/int4 group-scale family, not IQ2_XXS). The
capacity plan declares T=0 with explicit refusal; trunk IQ2 projection
coverage is excluded and documented. Runtime trunk GEMVs (if a checkpoint
engaged them) would be observed through the same call sites against the same
cap.

### 43.3 M2 implementation (c/qwen36.c — the only authorized production file)

- Compile-time profile `C30E_CCTV_METAL_ENABLED` (macro
  `Q36_CCTV_METAL_CAMERA` = CCTV enabled && profile enabled && COLI_METAL);
  wired into the production Makefile only in M3 (protected in M2; scoped
  direct compile commands qualify M2). Runtime opt-in `C30E_CCTV_METAL`
  accepts exactly `1`; every other value is excluded. The opt-in never
  independently activates recording.
- GPU profile admission once per eligible context at request ACCEPT
  (`c30e_cctv_capture_gpu_profile_admit`, cap 16, run-local logical device=1/
  queue=1, never hardware identifiers). An accelerated request never
  silently qualifies under the accepted CPU-only profile: Metal IQ2
  requested without GPU admission → typed-profile exclusion
  (`ACCELERATED_UNOBSERVED`, lifecycle-only evidence). Admission failure
  changes only observation eligibility.
- Trace acquisition at the four direct backend invocation boundaries: fresh
  per-call `ColiIq2GpuTrace`; the accepted untraced symbols run unchanged
  when no trace is requested. The existing `ColiIq2Result` channel and all
  E1 accounting calls/values are preserved. CCTV observation is independent
  of `Q36_E1_ACCOUNTING`, the E1 active-entry state and the E1
  early-return guards (boundary hooks run before every E1 guard; additive
  hooks only — E1 behavior and authoritative data unchanged).
- Explicit E1→CCTV translation (never numeric-equality assumptions): kind/
  submission/terminal/publication/refusal tables; `encoded` from the audited
  backend path (SUBMITTED ⟹ encoded); refused-command workload geometry
  normalized without fabricating executed work; OTHER/UNKNOWN observation
  timestamps never transferred into the COMPLETED/ERROR-reserved field; E1
  REFUSAL_UNKNOWN → schema NONE only for SUBMITTED/SUBMISSION-UNKNOWN;
  trace/result inconsistency, malformed versions/domains/geometry/timestamp
  orders → caller-side translation failures with explicit metadata;
  production fixture-only injection/TEST_INJECTED markers rejected.
- Folding under the innermost open envelope (MoE > op > layer;
  forward-level-only parents skipped honestly); per-forward cap 16 counts
  trace requests, closure recorded when the cap is REACHED; after the cap
  computation proceeds normally and legitimate pending settlements remain
  permitted.
- Caller-side settlement: bounded fixed-size pending state (16 commands ×
  ≤16 slices derived from the cap and the supported-profile maximum dispatch
  multiplicity 2·topk); full context-bound `c30e_cctv_gpu_token`; private
  address intervals never exposed. M0R3 rules: GEMV/GEMM atomic complete
  aggregate settlement; MULTI (incl. multiplicity one) exact 1-based slice
  settlement; mixed disposition explicitly unavailable; exact conservation.
  Consumption at the actual caller output read (E1 v2 accept sites);
  discard at the CPU scratch overwrite / abandoned-output-reuse sites
  (overlap matching). Ambiguous/duplicate/stale/cross-scope matches never
  settle and are recorded as caller-side matching failures.
- Closure: per-forward GPU window closes with the forward lifecycle
  (end/cancel/abandon); the adapter closes admission on the forward frame
  pop; pending-unresolved obligations retained honestly; caller-side
  matching state cleared at its correct lifetime; final GPU scope captured
  (`c30e_cctv_capture_get_gpu_scope`) before context destruction; caller-side
  admission/translation/matching failure metadata retained until process
  exit. Final qualification considers BOTH adapter scope metadata and
  caller-side observation metadata. No finalized GPU scope remains OPEN.
- Resources: bounded static storage only (pending table ≈4.6 KB; counters,
  exclusion bitmask, captured final scope bounded); caller-stack trace
  structs; no per-event allocation, new synchronization, producer, GPU
  command, device wait, callback or hot-path file write. The 805+160=965
  event allocation, 1,024/1,023 ring, 58 unallocated slots and 64 MiB
  ceiling are preserved. Observation success/failure never rewrites
  inference results or return values.

### 43.4 M2.7 model-free qualification

Synthetic caller/backend integration: build-gated TEST-ONLY synthetic
backend stub (`c/tests/test_qwen36_cctv_metal_backend_stub.c/.h`) — never
touches a Metal device. Fixture suite `c/tests/test_qwen36_cctv_metal.c`
(36 scenarios + 6 invalid opt-in value variants, one process per scenario)
drives the exact production caller-side helpers and the accepted adapter:
valid GEMV lifecycle/consumption; synthetic GEMM translation; MULTI one/
multiple slices; all five production refusal categories; caller-side gates
that never invoke the backend; ERROR/OTHER/UNKNOWN terminals; unknown
effective terminal/publication; missing/inconsistent timestamps; malformed
versions/domains/geometry; trace/result inconsistency; fixture-only marker
isolation; exact aggregate/slice settlement; incremental MULTI
reconciliation; mixed disposition; incorrect quantities/duplicate
settlements; first-GEMV-succeeds-second-fails; partial batch success + CPU
fallback; scratch reuse; ambiguous/stale/duplicate matches; cross-forward
stale-token rejection; parent cancellation + pending-unresolved closure;
explicit opt-in + invalid-value exclusion; unsupported-profile and
accelerated-request exclusion; independent two-forward caps; 16-command cap
with computation continuation and post-cap settlement; caller failure
metadata; final scope cleanup; compile-OFF/runtime-OFF and E1-off
independence; synthetic inference result/fallback preservation; privacy
(logical identities, allowlisted labels, no GPU device interval). ALL PASS
under strict normal and fail-fast ASan/UBSan.

Production source placement: `c/tools/verify_c30e_m2_caller_placement.py`
(17 bounded structural checks of the actual hook placement) PASSES on the
installed tree and fails 0/17 on the pre-M2 baseline. Seven negative
mutation controls on disposable copies (accept hook removed; scratch hook
mispositioned after the E1 guard; multi trace request removed; admission
removed; request-finish removed; accelerated exclusion removed; profile gate
removed) are each detected with the exact expected CHECK id + token and no
verifier error; the committed tree is never mutated.

Preservation (rerun, all passing): the 55 accepted adapter fixture groups
(normal + fail-fast ASan/UBSan); the 19 accepted typed CPU integration
scenarios (normal + fail-fast ASan/UBSan); the 17 accepted lifecycle
regressions (normal + fail-fast ASan/UBSan, temp-tree Makefile build); the
M1 plain-C/ObjC++ ABI controls and the M1 backend trace placement verifier;
compile-OFF and Metal-profile-without-CCTV symbol controls (zero
`c30e_cctv_` symbols).

Campaign: `sh c/tests/run_c30e_cctv_m2.sh` — 181/181 steps exit 0
(`status.tsv`). The first clean campaign
`docs/experiments/evidence/C30E_E2_3C1_M2/run-20261216T121139Z/` (187
files; manifest `SHA256SUMS` 185 entries, SHA-256
`2d59c8169a23664e30319190f34d7d49e921f844a4e828afff156ebf4512aab6`) is
committed as an intermediate checkpoint. A post-commit verification found
that the scoped protected-path checker split evidence step names on
whitespace (the invalid opt-in values `1 ` and ` 1` produce step/log names
containing a space and a bracket); the checker was hardened (newline-only
splitting, globbing disabled — an M2-authorized supporting file) and the
complete campaign rerun: the final campaign
`docs/experiments/evidence/C30E_E2_3C1_M2/run-20261216T121649Z/` (187
files): committed manifest `SHA256SUMS` (185 entries, SHA-256
`d960e9e481ef5b59b00f21bfc240baf444c604eb57e4e3f020f3da603d46de80`),
verified `shasum -a 256 -c` → all entries OK; its protected-path step
passes against the M2 assignment baseline with the committed implementation;
manifest-listed `.log` files are force-staged against the repository-wide
`*.log` rule (the general ignore policy is unchanged). `bindings.txt`
records base revision `9bceae03…` (the implementation commit), the M2
assignment baseline `9c331671…`, the SHA-256 of the changed/authorized
sources (qwen36.c, fixtures, stub, verifier, runner, checker, contract,
adapter/recorder/validator/M1 sources, Makefile, preserved fixtures) and
every campaign object/executable. The recorder/validator/adapter source
hashes are identical to the accepted baseline.

Qualification classification (honest): standalone adapter (preserved 55
groups); synthetic caller/backend integration (the M2 fixtures —
helper-level integration with synthetic backend traces, NOT actual
inference execution); production-source placement (verifier + negative
controls); compile-only (production gate controls); actual
inference/device execution: DEFERRED (M4/M5, separately assigned).
Frozen-validator compatibility for GPU command chains is inherited from the
accepted adapter fixture groups (independent expectations, t44); the M2
caller footage passes the identical accepted constructors and is
structurally chain-verified at the caller level; the validator is not
modified.

### 43.5 Status, limitations and next safe action

The production Makefile is protected and unchanged in M2 (the
`C30E_CCTV_METAL_ENABLED` build gate is an M3 proposal). No backend
executable was linked or run against a device; no Metal dispatch, model
launch, inference execution, service execution or optimization was
performed. The 965-event allocation and 64 MiB ceiling are preserved. GPU
device execution intervals, the SCHEDULED state and unqualified clock
correlations remain UNAVAILABLE. Trunk IQ2 projection coverage is excluded
(T=0 declared). Actual inference/device execution qualification remains
DEFERRED. Critical-path and recoverable-time eligibility remain UNKNOWN.
This executor does not self-accept. Next safe action: stop for independent
review. Do not begin M3, M4 or M5.

### 43.6 Verified push record (M2)

The E2.3c1-M2 Qwen caller installation was pushed to
`fork/feature-C30E-CCTV`. The implementation commit is
`9bceae032904836a8d0307c37b7c5ebcda378c71` (the production installation in
`c/qwen36.c`, the model-free fixtures, the build-gated synthetic backend
stub, the source-placement verifier, the scoped runner/checker, the Metal
contract §0M2 amendment, the scoped M2 evidence including the first clean
campaign `run-20261216T121139Z`, and handover §43); the final campaign
commit is `f11657994fbd51f8068e00413bb9598b312b7ddf` (the hardened scoped
protected-path checker and the final campaign
`docs/experiments/evidence/C30E_E2_3C1_M2/run-20261216T121649Z/` — all
187 files, including the force-staged manifest-listed `.log` files ignored
by the repository-wide `*.log` rule — and the §43.4–§43.5 records).

The post-commit protected-path check against the M2 assignment baseline
`9c331671643dec732bce421d4d92955abbc9c73e` passed (exit 0): every committed
change is within the authorized scope. The accepted capture adapter,
recorder, validator, schema, frozen E1 result header, E1 headers/
accounting, M1 backend, the production Makefile, inference kernels, other
engines, the accepted M0/M0R/M0R2/M0R3/M1 runner/checkers and all
historical evidence (including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3 and
-M1 evidence directories) are byte-identical to the baseline (the
recorder/validator/adapter source hashes are recorded in the campaign
`bindings.txt`).

The final campaign evidence manifest was verified against an isolated
extraction of the committed Git tree (`git archive f1165799…` into a
temporary directory): all 185 manifest entries exist and match their
recorded hashes, and the extracted `SHA256SUMS` is itself
`d960e9e481ef5b59b00f21bfc240baf444c604eb57e4e3f020f3da603d46de80`.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV`
were verified equal at
`f11657994fbd51f8068e00413bb9598b312b7ddf`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review (§43.5). Do not begin M3,
M4 or M5.

## 44. E2.3c1-M2R1 — Caller Observation Integrity Closure (M2 residual obligations M2-F01/M2-F02/M2-F03)

### 44.1 Continuity and baseline verification

Assignment E2.3c1-M2R1 baseline verified before changes: branch
`feature-C30E-CCTV`; local HEAD, the `fork/feature-C30E-CCTV` tracking
reference and the actual remote branch HEAD (`git ls-remote fork
refs/heads/feature-C30E-CCTV`) were ALL equal to the expected baseline
`41c7b22b7b60ed52f19cd3def82e82b6beb3210f` ("E2.3c1-M2: working
checkpoint final state"). Handover §§37–43, the amended Metal camera
installation contract (including all binding superseding decisions §0–§0M2)
and the M2R1 assignment were read. The M2 committed evidence manifest had
been independently verified (185/185 entries match) and the recorded
181-step qualification campaign was intact; independent acceptance of M2
was withheld SOLELY for the three residual obligations below. The
architecture was not reopened and the accepted adapter/backend observation
ABI was not redesigned. The worktree held only unrelated pre-existing
untracked artifacts at start.

### 44.2 M2R1 implementation (c/qwen36.c — the only authorized production file)

- M2-F01 (exact execution-profile eligibility): `q36_cctv_backend_ok()` is
  reconciled with the actual execution-path selection predicates through
  the pure production helper `q36_cctv_accel_profile_active` (any active
  fact excludes): the Vulkan dense chain (`g_vk_chain`) and dense device
  copy (`g_vk_dense`) under COLI_VULKAN, the CUDA dense chain
  (`g_cuda_chain`) under COLI_CUDA, the INDEPENDENTLY ENGAGED Vulkan
  routed-expert tier (`vkt_ready()`) and CUDA expert tier (`qt_ready()`),
  an active qpack container (`qq_active()`) and MTP (`g_q36_mtp.on`). The
  tier/qpack predicates exist in every build and are compile-time zero
  stubs where the feature is not compiled (documented source proof); full
  chain enablement and the COLI_METAL_IQ2_XXS env are never treated as
  proof that unsupported acceleration is absent. Documented source proofs
  replace unnecessary logic: HIP/XDNA have no code path in c/qwen36.c;
  asynchronous MoE exists only inside the CUDA expert tier (excluded by the
  cuda_tier fact); speculative verification stays excluded via
  `g_q36_rowwise` + the verify boundary. Profile admission records the new
  explicit `Q36_CCTV_GPU_EXCL_ACCELERATED_PROFILE` exclusion (bit 11) and
  performs no GPU admission for an unsupported accelerated profile: honest
  lifecycle-only evidence, never a CPU-only or qualified Metal coverage
  claim. Inference behavior, backend selection, initialization and fallback
  decisions are unchanged.
- M2-F02 (early backend refusal translation): the fold recognizes the
  EXACT authentic pre-workload M1 refusal fact pattern (fresh trace
  dispatch_count=0, refusal ADMISSION/ARGUMENT, NOT_SUBMITTED, UNKNOWN
  terminals/publication, no checked geometry/timestamps) and uses the
  caller-established attempted multiplicity (single-output: 1; MULTI:
  output_count within the backend's admitted 1..512 domain). No checked or
  executed workload geometry is fabricated; zero executed units, absent
  stage timestamps and the actual refusal classification are preserved;
  trace/result consistency and fixture-only isolation still run first; the
  strict obligations for SUBMITTED/SUBMISSION-UNKNOWN traces are unchanged;
  any other zero-dispatch trace remains a translation failure. M1 is
  unchanged (no dispatch_count prepopulation).
- M2-F03 (exact caller output disposition): the caller-side ownership and
  interval matching was corrected while M0R3's exact settlement rules are
  preserved. DISCARDED is settled only at the authoritative CPU-overwrite
  boundary with FULL overwrite coverage (exact union coverage of the slice
  interval by the validated region set, through the unchanged M0R3
  aggregate/slice interfaces). Partial overlap is not proof of complete
  abandonment (no production call site proves it from partial overlap —
  documented); the affected slice is invalidated: honest unresolved
  obligation to closure with explicit failure metadata (dedicated
  `g_q36_cctv_gpu_reclaims` counter + EXCL_MATCHING). The begin hook reclaims
  (invalidates) overlapping live slices and NEVER settles — starting an
  operation, requesting fallback or a backend refusal never establishes
  complete discard. Invalidated slices can never settle as consumed on an
  address+quantity match (the exact consumer match skips them). Validation
  (destination array, count, quantity multiplication, byte-size conversion,
  interval-end arithmetic) precedes any dereference or settlement-state
  modification. The silent region-count truncation to the pending-slice
  bound is REMOVED: the bounded representation is `Q36_CCTV_GPU_REGION_MAX`
  (512 — the largest production region count, the MULTI command domain);
  an over-bound count is refused with explicit failure metadata, never
  silently truncated. All matching state stays bounded and private (one
  `uint16_t` per pending command + one counter; stack-local sorted region
  array); no address information appears in footage or evidence. Preserved:
  legitimate scratch reuse, actual CPU overwrite, ordinary consumption,
  noncontiguous MULTI destinations, mixed settlement and multiple commands
  per logical operation.

### 44.3 M2R1 model-free qualification (corrected campaign)

The corrected campaign is `sh c/tests/run_c30e_cctv_m2r1.sh` (the accepted
M2 runner/verifier/fixtures/stub are preserved byte-identical; the M2R1
campaign adds new scoped equivalents). Final campaign evidence:
`docs/experiments/evidence/C30E_E2_3C1_M2R1/run-20261216T131941Z/` (248
files): committed manifest `SHA256SUMS` (246 entries, SHA-256
`e0a99a590d8cac5f748dec5b81344e18d838f34b9b79cea5477650a9dda3230c`),
verified `shasum -a 256 -c` → all entries OK (246/246, 0 failed); its
protected-path step passes against the M2R1 assignment baseline with the
working-tree implementation; `bindings.txt` records base revision
`41c7b22b…` (the M2R1 assignment baseline), the SHA-256 of every
changed/authorized source (qwen36.c, fixtures, probe, both verifiers, both
runners, the scoped checker, the amended contract) and every preserved
source (adapter/recorder/validator, M1 backend/ABI, Makefile, preserved
fixtures) — identical to the accepted baseline — plus every campaign
object/executable. Manifest-listed `.log` files are force-staged against
the repository-wide `*.log` rule at commit (the general ignore policy is
unchanged).

Campaign coverage (all steps exit 0; 242 recorded steps):
- the 36 accepted M2 integration scenarios PLUS the 18 M2R1 correction
  fixtures (3 eligibility: supported-profile positive, MTP negative,
  exhaustive seven-fact profile matrix; 4 early-refusal translation: GEMV
  ADMISSION+ARGUMENT, MULTI caller multiplicity, synthetic GEMM, eight
  contradictions; 11 disposition regressions: one-unit overlap of a
  100-unit GEMV publication, partial MULTI slice overlap, complete
  overwrite, selected MULTI slices, begin-then-refuse, proven abandonment
  via union coverage, partial-then-consume, identical-address reuse,
  invalid/null arrays, quantity/address overflow, over-bound region counts
  incl. the 18-region case beyond the old truncation bound) — normal AND
  fail-fast ASan/UBSan;
- THE QUALIFICATION CORRECTION: all six invalid opt-in variants
  (`0`, `2`, `true`, `1 `, ` 1`, `01`) under BOTH the normal and the
  sanitizer configurations (the M2 campaign exercised only three under
  sanitizers);
- strict normal builds; compile-OFF/runtime-OFF and profile-gate controls;
  compile-only accelerated-configuration controls (COLI_CUDA and
  QWEN36_QPACK compile; the COLI_VULKAN configuration has a PRE-EXISTING
  baseline compile failure — the `wpl` Vulkan tier warm-start defect,
  identical single error on baseline and corrected, documented and out of
  the authorized scope);
- preservation: the 55 accepted adapter fixture groups (normal +
  fail-fast ASan/UBSan), the 19 typed CPU scenarios (normal + sanitizer),
  the 17 lifecycle regressions (normal + sanitizer), the M1 ABI controls
  and the M1 placement verification;
- baseline detection: the isolated baseline extraction (git archive of
  `41c7b22b…`) reproduces all three residual defects EXACTLY through the
  probe (`baseline-probe-f02/f03a/f03b` — authentic early GEMV/MULTI
  refusals become translation failures; 1-unit overlap discards all 100
  units; a bare begin settles complete discard), and the probe is a
  negative control on the corrected tree (no defect reproduces);
- production source-placement verification: the accepted M2 verifier
  (17/17 on the corrected source; fails on the pre-M2 baseline) with its
  seven negative mutation controls, and the new M2R1 verifier (9/9 on the
  corrected source; 0/9 on the baseline) with its eight negative mutation
  controls — each mutation on a DISPOSABLE copy fails with the exact
  expected CHECK id + reason token (the exact failed obligation); a
  compilation failure, crash or generic nonzero exit is never detection;
- protected-path verification against the M2R1 assignment baseline.

Qualification classification (honest): standalone adapter (preserved 55
groups); synthetic caller/backend integration (the M2/M2R1 fixtures —
helper-level integration with synthetic backend traces, NOT actual
inference execution); production-source placement (the verifiers + negative
controls); compile-only (the production gate and accelerated-configuration
controls); actual inference/device execution: DEFERRED (M4/M5, separately
assigned). Caller-side observation failure metadata and adapter scope
closure are inspected together; complete observation is NOT claimed while
either channel records unresolved or failed obligations.

### 44.4 Status, limitations and next safe action

Production changes are confined to c/qwen36.c. No adapter, recorder,
validator, schema, E1 result header, E1 headers/accounting, M1 backend
observation ABI, backend_metal.mm, Makefile, kernel, other-engine or
historical-evidence change. No model launch, no actual Metal execution, no
optimization; M3 is not begun (the production Makefile gate remains
protected). The 805 CPU + 160 GPU = 965-event allocation, the 64 MiB
ceiling, the 16-command cap, single-producer ownership and the exact
context-bound settlement identity are preserved; no new synchronization,
waits, callbacks or per-event allocations. Actual inference/device
execution qualification remains DEFERRED; trunk IQ2 projection coverage
remains excluded (T=0 declared). GPU device execution intervals, the
SCHEDULED state and unqualified clock correlations remain UNAVAILABLE.
Critical-path and recoverable-time eligibility remain UNKNOWN. This
executor does not self-accept. Next safe action: stop for independent
review. Do not begin M3, M4 or M5.

### 44.5 Verified push record (M2R1)

The E2.3c1-M2R1 caller observation integrity closure was pushed to
`fork/feature-C30E-CCTV`. The commit is
`b37018399b750084fd495afe524051f657f7f66a` (257 files): the production
corrections in `c/qwen36.c` (M2-F01 eligibility reconciliation, M2-F02
early refusal translation, M2-F03 exact output disposition), the 18 new
model-free correction fixtures, the isolated baseline detection probe, the
new M2R1 source-placement verifier, the scoped M2R1 runner and protected-
path checker, the Metal contract §0M2R1 amendment (binding corrections),
the scoped M2R1 evidence `run-20261216T131941Z` (248 files, including the
force-staged manifest-listed `.log` files ignored by the repository-wide
`*.log` rule — the general ignore policy is unchanged), the working
checkpoint and handover §44.

The protected-path verification passed BOTH before the commit (working
tree against baseline `41c7b22b…`, exit 0) and after it (committed range +
working tree, exit 0): every committed change is within the authorized
scope. The accepted capture adapter, recorder, validator, schema, frozen E1
result header, E1 headers/accounting, M1 backend observation ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the production Makefile,
the inference kernels, the other engines, the accepted M2 runner/verifier/
fixtures/stub, the accepted M0/M0R/M0R2/M0R3/M1/M2 runner/checkers and ALL
historical evidence (including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1
and -M2 evidence directories) are byte-identical to the baseline (the
preserved source hashes are recorded in the campaign `bindings.txt`).

The final campaign evidence manifest was verified against an isolated
extraction of the committed Git tree (`git archive b3701839…` into a
temporary directory): all 246 manifest entries exist and match their
recorded hashes (0 failed, 0 unreadable), and the extracted `SHA256SUMS`
is itself
`e0a99a590d8cac5f748dec5b81344e18d838f34b9b79cea5477650a9dda3230c`.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV`
were verified equal at
`b37018399b750084fd495afe524051f657f7f66a`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review (§44.4). Do not begin M3,
M4 or M5. M3/M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.

## 45. E2.3c1-M2R2 — Publication Registration Safety Closure (M2 residual)

### 45.1 Continuity and baseline verification

Assignment E2.3c1-M2R2 baseline verified before changes: branch
`feature-C30E-CCTV`; local HEAD, the `fork/feature-C30E-CCTV` tracking
reference and the actual remote branch HEAD (`git ls-remote fork
refs/heads/feature-C30E-CCTV`) were ALL equal to the expected baseline
`9f639d9f696c15db3215af9f1f894eae199461ee` ("Record verified E2.3c1-M2R1
push"). Handover §44 and contract §0M2R1 were read. The M2R1 evidence was
independently verified (246/246 hashes), the recorded campaign is intact
(242/242 successful steps) and the protected-path verification was
independently confirmed. M2-F01 and M2-F02 are ACCEPTED; the original
M2-F03 premature-discard and ownership defects are corrected. The single
residual closed by this assignment: publication-registration input
validation in `q36_cctv_gpu_fold()`. The previously accepted architecture
was not reopened. The worktree held only unrelated pre-existing untracked
artifacts at start.

### 45.2 M2R2 residual correction (c/qwen36.c — the only production change)

The independent review had reproduced three malformed-input negative
controls (NOT claims of observed production inference failures):
(A) valid publication facts with `outputs=NULL` → null-pointer dereference
at the pending-obligation registration; (B) GEMV publication with
`covered_units`/`slice_units` = 2^62 → the unit-to-byte multiplication
wraps to zero and a zero-length pending interval is registered; (C) MULTI
with `dispatch_count=2`, `covered_units=2`, `slice_units=2^63+1` →
`output_count * slice_units` wraps to 2 and the inconsistent caller
geometry is accepted. The smallest sufficient caller-side correction
(contract §0M2R2, binding):

- The SUBMITTED publication geometry cross-check validates `output_count`
  and `slice_units` BEFORE multiplying them: zero publication geometry is
  rejected; `slice_units` is bounded to the float byte domain; the quantity
  multiplication is checked against the uint64 domain — a wrapped product
  is inconsistent geometry, never an accepted match. Malformed geometry is
  a translation failure (the established treatment for internally
  inconsistent observations): nothing folded, no obligation created.
- The pending-obligation registration validates the destination array and
  count BEFORE any dereference, and validates the unit-to-byte conversion
  against the actual representable `uintptr_t` domain BEFORE the
  multiplication/conversion, rejecting zero-length intervals. A
  publication that cannot be associated with a valid output interval
  records explicit caller-side observation failure metadata (matching-
  failure counter + EXCL_MATCHING + pending-overflow) and registers NO
  obligation — never a false address association, never a false settlement
  obligation, never fabricated work. The independently established backend
  command facts are preserved where legitimately possible (the command
  result folds before the registration, exactly as in the accepted M2
  invalid-interval path).
- Authentic early backend refusals remain valid with no publication
  destination available (refused commands never reach the publication
  registration; the adapter itself refuses NOT_SUBMITTED+PUBLISHED); no
  publication-only requirement is imposed on refused commands. Submitted
  NOT-published commands likewise register no obligation.
- All M2R1 exact overwrite-union, invalidation, reclaim and settlement
  rules are preserved unchanged; valid GEMV/GEMM/MULTI publications
  including noncontiguous MULTI destinations are preserved; the
  965-event allocation, 16-command cap, 64 MiB ceiling, single-producer
  ownership, exact context identity and inference semantics are preserved.
  No additional allocations or synchronization.

### 45.3 M2R2 model-free qualification (corrected campaign)

The corrected campaign is `sh c/tests/run_c30e_cctv_m2r2.sh`. It PRESERVES
AND RERUNS the complete accepted M2R1 qualification obligations (all 242
previous campaign steps: the 36 M2 + 18 M2R1 fixtures normal and
fail-fast ASan/UBSan, all six invalid opt-in variants under both
configurations, the compile-OFF/profile-gate and accelerated-configuration
controls, the 55 adapter fixture groups, the 19 typed CPU scenarios, the
17 lifecycle regressions, the M1 ABI/placement controls, the M2/M2R1
verifiers with their negative mutation controls, the M2R1 baseline probe
detection and negative control, and the protected-path verification) and
adds the M2R2 steps. Final campaign evidence:
`docs/experiments/evidence/C30E_E2_3C1_M2R2/run-20261216T134702Z/` (279
files): committed manifest `SHA256SUMS` (277 entries, SHA-256
`d95cd6be461fb132bb6acca3b9bdb2fc5ff731e9f787e6b9ed71c7787f8d5a99`),
verified `shasum -a 256 -c` → all entries OK (277/277, 0 failed); its
protected-path step passes against the M2R2 assignment baseline with the
working-tree implementation; `bindings.txt` records base revision
`9f639d9f…` (the M2R2 assignment baseline), the SHA-256 of every
changed/authorized source (qwen36.c, fixtures, both probes, all three
verifiers, all three runners, the scoped checkers, the amended contract —
the bindings contract hash matches the final amended contract) and every
preserved source (adapter/recorder/validator, M1 backend/ABI, Makefile,
preserved fixtures) — identical to the accepted baseline — plus every
campaign object/executable. Manifest-listed `.log` files are force-staged
against the repository-wide `*.log` rule at commit (the general ignore
policy is unchanged).

Campaign coverage (273 recorded steps, all exit 0):
- the 62 model-free fixtures (36 M2 + 18 M2R1 + 8 M2R2 publication-
  registration) normal AND fail-fast ASan/UBSan, plus all six invalid
  opt-in variants under BOTH configurations;
- the 8 M2R2 fixtures exercise the actual `q36_cctv_gpu_fold()` production
  helper: null destination array (backend facts preserved + explicit
  association failure + no obligation), null individual destination,
  quantity multiplication overflow (the exact reproduced case + a
  product-wrap case), unit-to-byte conversion overflow (the exact
  reproduced case), address-end overflow, zero publication geometry, valid
  publication with subsequent exact settlement (GEMV + noncontiguous
  MULTI), authentic non-publication and early refusal with NO destination
  array. Malformed cases are never classified as successful observations;
- baseline detection with the ISOLATED baseline source (`git archive` of
  `9f639d9f…`): the M2R2 probe reproduces defect A exactly (forked child
  dies with SIGSEGV; the probe survives and reports it), defect B exactly
  (zero-length pending interval inspected in the pending table) and defect
  C exactly (false obligation from the wrapped product), and is a negative
  control on the corrected tree (no defect reproduces); the M2R1 probe
  detection and negative control are preserved and rerun;
- the new M2R2 source-placement verifier (4/4 on the corrected source;
  0/4 on the M2R2 baseline) with five negative mutation controls — each
  mutation on a DISPOSABLE copy fails with the exact expected CHECK id +
  reason token; the accepted M2 (17/17) and M2R1 (9/9) verifiers are
  preserved byte-identical and still pass with their mutation controls;
- strict normal builds; compile-OFF/runtime-OFF and profile-gate controls;
  compile-only accelerated-configuration controls (COLI_CUDA/QWEN36_QPACK
  compile; the COLI_VULKAN pre-existing baseline compile failure remains
  identical — documented, out of scope);
- preservation: the 55 accepted adapter fixture groups (normal +
  fail-fast ASan/UBSan), the 19 typed CPU scenarios (normal + sanitizer),
  the 17 lifecycle regressions (normal + sanitizer), the M1 ABI controls
  and the M1 placement verification;
- protected-path verification against the M2R2 assignment baseline.

Qualification classification (honest, unchanged): standalone adapter
(preserved groups); synthetic caller/backend integration (the M2/M2R1/M2R2
fixtures — helper-level integration with synthetic backend traces, NOT
actual inference execution); production-source placement (the verifiers +
negative controls); compile-only (the production gate and
accelerated-configuration controls); actual inference/device execution:
DEFERRED (M4/M5, separately assigned). Caller-side observation failure
metadata and adapter scope closure are inspected together; complete
observation is NOT claimed while either channel records unresolved or
failed obligations.

### 45.4 Status, limitations and next safe action

Production changes are confined to c/qwen36.c. No adapter, recorder,
validator, schema, E1 result header, E1 headers/accounting, M1 backend
observation ABI, backend_metal.mm, Makefile, kernel, other-engine or
historical-evidence change. No additional allocations or synchronization;
no optimization; no model launch; no actual Metal execution; M3 is not
begun (the production Makefile gate remains protected). The reproduced
defects are malformed-input negative controls, not observed production
inference failures: the production call sites always pass valid
destination arrays and supported profile geometries; the correction closes
the caller-side trust boundary. Actual inference/device execution
qualification remains DEFERRED; trunk IQ2 projection coverage remains
excluded (T=0 declared). GPU device execution intervals, the SCHEDULED
state and unqualified clock correlations remain UNAVAILABLE.
Critical-path and recoverable-time eligibility remain UNKNOWN. This
executor does not self-accept. Next safe action: stop for independent
review. Do not begin M3, M4 or M5. M3/M4/M5: NOT STARTED.

### 45.5 Verified push record (M2R2)

The E2.3c1-M2R2 publication registration safety closure was pushed to
`fork/feature-C30E-CCTV`. The commit is
`82c81bbc5bfae17fedbb3545621d1c0efdd5716a` (288 files): the production
correction in `c/qwen36.c` (publication-registration input validation),
the 8 new model-free fixtures, the isolated M2R2 baseline detection probe,
the new M2R2 source-placement verifier, the scoped M2R2 runner and
protected-path checker, the Metal contract §0M2R2 amendment (binding), the
scoped M2R2 evidence `run-20261216T134702Z` (279 files, including the
force-staged manifest-listed `.log` files ignored by the repository-wide
`*.log` rule — the general ignore policy is unchanged), the working
checkpoint and handover §45.

The protected-path verification passed BOTH before the commit (working
tree against baseline `9f639d9f…`, exit 0) and after it (committed range +
working tree, exit 0): every committed change is within the authorized
scope. The accepted capture adapter, recorder, validator, schema, frozen E1
result header, E1 headers/accounting, M1 backend observation ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the production Makefile,
the inference kernels, the other engines, the accepted M2/M2R1 runner/
verifier/fixture/stub/probe/checker files and ALL historical evidence
(including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1, -M2 and -M2R1
evidence directories) are byte-identical to the baseline (the preserved
source hashes are recorded in the campaign `bindings.txt`).

The final campaign evidence manifest was verified against an isolated
extraction of the committed Git tree (`git archive 82c81bbc…` into a
temporary directory): all 277 manifest entries exist and match their
recorded hashes (0 failed), and the extracted `SHA256SUMS` is itself
`d95cd6be461fb132bb6acca3b9bdb2fc5ff731e9f787e6b9ed71c7787f8d5a99`.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV`
were verified equal at
`82c81bbc5bfae17fedbb3545621d1c0efdd5716a`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review (§45.4). Do not begin M3,
M4 or M5. M3/M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.

## 46. E2.3c1-M3 — Metal Camera Production Build Gate

### 46.1 Continuity, baseline verification and the independent M2 acceptance record

Assignment E2.3c1-M3 baseline verified before changes: branch
`feature-C30E-CCTV`; local HEAD, the `fork/feature-C30E-CCTV` tracking
reference and the actual remote branch HEAD (`git ls-remote fork
refs/heads/feature-C30E-CCTV`) were ALL equal to the expected baseline
`85681d0f5e18a60ff7011ef5b0cb7ebfe3e5cf38` ("Record verified E2.3c1-M2R2
push"). Handover §§37–45, the amended Metal camera installation contract
(including all binding superseding decisions §0–§0M2R2) and the accepted
M0–M0R3, M1 and M2–M2R2 implementation/qualification records were read.

Per the independent review decision communicated with the E2.3c1-M3
assignment, M2–M2R2 is independently ACCEPTED within the model-free
implementation, caller integration, production-source placement and offline
evidence qualification scope: the remote revision was independently
verified; all 277 committed evidence hashes were verified; the recorded
273-step campaign is intact; all three publication-registration residuals
are closed; and the protected-path preservation was verified. This record
documents an independently communicated reviewer decision; this executor
does not self-accept. Actual inference/device execution remains DEFERRED.

The worktree held only unrelated pre-existing untracked artifacts at start.

### 46.2 M3 implementation (c/Makefile — the only production change)

The previously protected `c/Makefile` was amended under the M3 assignment's
explicit authorization. `c/qwen36.c` (with its accepted compile-time camera
predicate `C30E_CCTV_ENABLED && C30E_CCTV_METAL_ENABLED && COLI_METAL`), the
capture adapter, recorder, validator, schema, frozen E1 result header, E1
headers/accounting, the M1 backend observation ABI (`backend_metal.mm`,
`c30e_e1_iq2_gpu_trace.h`), the qpack sources, the inference kernels, the
other engines and all historical evidence are byte-identical to the
baseline. No new runtime behavior, no new synchronization, no model launch,
no actual Metal execution, no optimization.

- **Explicit Metal camera profile gate (M3.1/M3.2).** New Make-controlled
  `C30E_CCTV_METAL_ENABLED ?= 0` (exactly 0 or 1, the existing validation
  pattern). The authorized Metal camera build requires all three explicit
  settings: `make qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1`;
  no option is implicitly enabled. Configuration matrix enforced with
  explicit pre-compile/pre-link errors: ordinary CPU (0/0/0), accepted CPU
  camera (0/1/0), ordinary Metal (1/0/0) and the new Metal camera (1/1/1)
  are the only valid combinations; Metal camera without CCTV, Metal camera
  without METAL, and CCTV+METAL without the explicit opt-in all fail
  explicitly. CUDA/CUDA_DLL/HIP/HIP_DLL/Vulkan/XDNA remain excluded from
  every qualified camera profile; the existing macOS restriction for
  METAL=1 is preserved; the existing default build is unchanged.
- **Compile-definition authority (M3.3).** `-DC30E_CCTV_METAL_ENABLED=1` is
  carried ONLY by the Qwen-target-private `QWEN36_CCTV_CFLAGS`. The existing
  injection protections are preserved and extended with a final-expansion
  check over every externally suppliable channel the production qwen36
  recipe expands (CFLAGS, EXTRA_CFLAGS, LDFLAGS, EXTRA_LDFLAGS, CC, METALXX,
  QWEN36_CFLAGS, QWEN36_CCTV_CFLAGS, QWEN36_LDFLAGS, QWEN36_CCTV_LDFLAGS):
  fixture-only definitions (C30E_CCTV_CAPTURE_TEST, C30E_CCTV_TEST_HOOKS,
  C30E_CCTV_INTEGRATION_TEST, COLI_METAL_LIFETIME_TEST) are refused on every
  channel, and the Make-controlled definitions (C30E_CCTV_ENABLED,
  C30E_CCTV_METAL_ENABLED) are refused outside their single legitimate
  internal carrier. Legitimate isolated test targets and direct fixture
  compilation are untouched (the lifecycle test target's recipe-internal
  fixture definitions are unaffected).
- **Qpack compatibility (M3.4).** The ordinary METAL=1 qpack compilation
  (qwen36_qpack.o + qpack.o, -DQWEN36_QPACK) is preserved; qpack was NOT
  removed. Compiled qpack support is not evidence of active qpack: activation
  is the runtime QWEN36_QPACK container (`qq_active()`), and the accepted
  M2R1 caller eligibility logic (which excludes an ACTIVE qpack container via
  `q36_cctv_accel_profile_active`) is unchanged, so an active qpack request
  can never qualify as the supported synchronous IQ2 Metal camera profile.
  No build-semantics conflict was found; no inference change was necessary.
- **Object and link integrity (M3.5).** The qualified Metal build wires the
  accepted target-private adapter/recorder objects and links the real M1
  `backend_metal.o`; no stubs, fixture adapters, validator or test-hook
  objects enter production. The M1 private trace and frozen E1 result headers
  are now real prerequisites of `backend_metal.o`, and the `qwen36` link
  depends on the headers `qwen36.c` includes (E1 accounting, CCTV adapter,
  frozen E1 result, M1 trace), so no stale object can silently satisfy a
  production link after a relevant configuration/header change. The accepted
  temporary-executable/atomic-replacement behavior is preserved: a
  deliberately failed enabled link does not overwrite the prior valid
  executable or advance the successful configuration record.
- **Configuration fingerprint (M3.6).** `.c30e-cctv-build-config` now binds
  `C30E_CCTV_ENABLED`, `C30E_CCTV_METAL_ENABLED`, `METAL`, the actual
  compilers (CC, METALXX), the effective compile definitions, the link flags
  and the target-private/backend object lists. A latent parse-time ordering
  defect in the accepted fingerprint comparison was found and fixed: the
  `NOCUDA_CFLAGS`/`NOCUDA_LDFLAGS` definitions now precede the Qwen section
  so the fingerprint expands correctly at parse time (recursive assignments;
  every recipe reference expands at execution time exactly as before — no
  build behavior change beyond the corrected comparison; the accepted
  macOS GNU Make handling is preserved).
- **Build-gate placement verifier.** New
  `c/tools/verify_c30e_m3_build_gate.py` (22 bounded checks: gate presence,
  prerequisite/opt-in/accelerator gates, preserved CPU gate/macOS
  restriction/atomic link/wiring, private-definition placement, injection
  authority channels, fingerprint bindings, M1/E1 header dependencies), with
  11 negative mutation controls on disposable copies (each detected with the
  exact CHECK id + reason token).

### 46.3 M3 build and symbol qualification (compile/link-only; never launched)

Campaign `sh c/tests/run_c30e_cctv_m3.sh`, evidence
`docs/experiments/evidence/C30E_E2_3C1_M3/run-20261216T145632Z/` (384
manifest entries; committed manifest `SHA256SUMS` SHA-256
`4cf0974d662613e24ebf3392d23eca13064203eb5ff07dae3b2b62367d84b04e`;
verified `shasum -a 256 -c` → 384/384 OK, 0 failed). All builds ran in a
DISPOSABLE tree (baseline `git archive` + the amended Makefile overlay); the
real source tree holds no build artifacts; no built inference executable was
launched. 87 campaign steps recorded: every M3 qualification step exited 0;
the M2R2 re-run campaign's raw exit (1) is the expected scoped-checker
outcome analyzed below.

- **Four valid configurations, real compile/link (M3.7).** Ordinary CPU
  (zero CCTV/caller/traced/qpack symbols); CPU camera (50 adapter/recorder
  symbols, NO Metal camera caller, no backend/qpack); ordinary Metal (real
  backend linked — its 3 additive traced definitions legitimately exist and
  are NOT camera evidence; 13 qq symbols — compiled qpack preserved; no
  CCTV/caller symbols); Metal camera (50 adapter/recorder symbols, 6
  production caller symbols, 3 traced ABI symbols all resolved — 0
  undefined traced references, 13 qq symbols, no validator/test-hook
  symbols). The standalone caller compile with the exact recipe flags shows
  the traced ABI referenced (gemv+multi; GEMM unreachable per the accepted
  M investigation) and resolved by `backend_metal.o` (3 defined traced
  variants). Executable/object symbol tables, effective compile definitions
  and the real link inputs are recorded in the evidence.
- **Configuration transitions (M3.6), same disposable tree, no make clean.**
  Ordinary CPU → CPU camera → ordinary CPU; ordinary Metal → Metal camera →
  ordinary Metal; CPU camera → Metal camera → CPU camera; Metal camera →
  identical Metal camera (no-op: `make` reports "up to date", executable and
  configuration stamp unchanged). M1 private trace header touch → backend
  object recompile + qwen36 relink. No silent reuse of incompatible
  production objects/executables/stamps.
- **Failed-enabled-link preservation.** A deliberately missing link library
  fails the actual enabled Metal camera link; the prior valid executable and
  the successful configuration record are preserved and no temporary
  executable is left behind; recovery rebuild succeeds.
- **Negative build-gate controls (20).** Invalid Metal camera variable values
  (2/true/01/trailing-space), missing CCTV prerequisite, missing Metal
  prerequisite, missing explicit opt-in, unsupported accelerator combinations
  (VK/CUDA), unauthorized compile-definition injection (CFLAGS channel,
  CC channel, QWEN36_CFLAGS/QWEN36_CCTV_CFLAGS command-line overrides,
  METALXX channel) and fixture-only definition injection (C30E_CCTV_CAPTURE_TEST,
  COLI_METAL_LIFETIME_TEST) — each rejected BEFORE compilation/linking with
  the intended rejection reason recorded. GNU Make's documented
  command-line-value whitespace normalization (leading spaces are stripped
  by make itself before comparison) applies identically to the existing
  C30E_CCTV_ENABLED gate; trailing-space/01/invalid values are rejected.
- **M2R2 campaign re-run (M3.8).** The accepted M2R2 offline qualification
  campaign was preserved UNMODIFIED and re-run on the M3 tree (evidence
  redirected into the M3 bundle under `m2r2-rerun/`): all 272 qualification
  steps passed (the 62 model-free fixtures normal + fail-fast ASan/UBSan,
  the six invalid opt-in variants under both configurations, the
  compile-OFF/profile-gate and accelerated-configuration controls including
  the qpack compile control and the preserved Vulkan baseline compile
  limitation, the 55 adapter fixture groups, the 19 typed CPU scenarios, the
  17 lifecycle regressions under the amended Makefile, the M1 ABI/placement
  controls, the M2/M2R1/M2R2 verifiers with their negative mutation controls,
  both baseline probes with their negative controls). Its
  assignment-scoped protected-path checker predates the M3 authorization for
  `c/Makefile` and therefore reported exactly the authorized change
  (`PROTECTED PATH CHANGED: c/Makefile`) and failed; the analysis step
  asserts precisely that outcome (any other failed step fails the analysis).
  The M3 protected-path checker covers the M3 scope and passed.
- **Classification.** Build configuration qualification; real compile/link
  qualification (compiled and symbol-inspected, never launched); model-free
  synthetic integration qualification (the re-run M2R2 fixtures — helper-level
  integration with synthetic backend traces, NOT actual inference execution);
  actual device execution: DEFERRED (M4/M5, separately assigned). The
  runtime camera opt-in remains separate (`C30E_CCTV_METAL=1`): a production
  binary containing the camera does not by itself prove that the runtime
  camera is enabled, that Metal submitted work, or that any actual inference
  was observed.

### 46.4 Status, limitations and next safe action

Production changes are confined to `c/Makefile` (explicitly authorized). No
adapter, recorder, validator, schema, E1 result header, E1
headers/accounting, M1 backend observation ABI, `backend_metal.mm`, kernel,
qwen36.c, other-engine or historical-evidence change. No new allocations or
synchronization; no optimization; no model launch; no service launch; no
actual Metal execution. The 805 CPU + 160 GPU = 965-event allocation, the
16-command per-forward GPU cap, the 64 MiB ceiling, the exact
context-bound settlement identity and the single-producer invariant are
preserved. The documented Vulkan baseline compile limitation is preserved
(not fixed in M3). Actual inference/device execution qualification remains
DEFERRED; trunk IQ2 projection coverage remains excluded (T=0 declared).
GPU device execution intervals, the SCHEDULED state and unqualified clock
correlations remain UNAVAILABLE. Critical-path and recoverable-time
eligibility remain UNKNOWN. This executor does not self-accept. Next safe
action: stop for independent review. Do not begin M4 or M5.
M4/M5: NOT STARTED.

### 46.5 Verified push record (M3)

The E2.3c1-M3 Metal camera production build gate was pushed to
`fork/feature-C30E-CCTV`. The commit is
`292ba6666760df4d747b991752b0cc0a6dcc86ec` (393 files): the build-gate
amendment in `c/Makefile` (the only authorized production file), the new
scoped M3 campaign runner, the build-gate placement verifier and the scoped
protected-path checker, the Metal contract §0M3 amendment (binding), the
scoped M3 evidence `run-20261216T145632Z` (386 files, including the
force-staged manifest-listed `.log` files ignored by the repository-wide
`*.log` rule — the general ignore policy is unchanged), the working
checkpoint and handover §46.

The protected-path verification passed BOTH before the commit (working tree
against baseline `85681d0f…`, exit 0) and after it (committed range +
working tree, exit 0): every committed change is within the authorized
scope. `c/qwen36.c`, the accepted capture adapter, recorder, validator,
schema, frozen E1 result header, E1 headers/accounting, M1 backend
observation ABI (`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the qpack
sources, the inference kernels, the other engines, the accepted M0–M2R2
runner/verifier/fixture/stub/probe/checker files and ALL historical evidence
(including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1, -M2, -M2R1 and
-M2R2 evidence directories) are byte-identical to the baseline (the
preserved source hashes are recorded in the campaign `bindings.txt`).

The final campaign evidence manifest was verified against an isolated
extraction of the committed Git tree (`git archive 292ba666…` into a
temporary directory): all 384 manifest entries exist and match their
recorded hashes (0 failed, 0 unreadable), and the extracted `SHA256SUMS`
is itself
`4cf0974d662613e24ebf3392d23eca13064203eb5ff07dae3b2b62367d84b04e`.

The campaign `bindings.txt` records the qualification-critical bindings at
campaign time: the amended contract hash matches the final committed
contract; the `c/Makefile` and `c/qwen36.c` hashes match the committed
files (`c/qwen36.c` byte-identical to the baseline). The working checkpoint
document is a coordination aid: its recorded binding is the campaign-time
checkpoint; the final working document (final status and this push record)
is committed with the record commits below.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV`
were verified equal at
`292ba6666760df4d747b991752b0cc0a6dcc86ec`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA.
Next safe action: stop for independent review (§46.4). Do not begin M4 or
M5. M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.

## 47. E2.3c1-M3R1 — Build Authority and Artifact Integrity Closure

### 47.1 Continuity, baseline verification and the independent M3 review

Assignment E2.3c1-M3R1 baseline verified before changes: branch
`feature-C30E-CCTV`; local HEAD, the `fork/feature-C30E-CCTV` tracking
reference and the actual remote branch HEAD (`git ls-remote fork
refs/heads/feature-C30E-CCTV`) were ALL equal to the expected baseline
`456439cb41ccdd5d04c5f24d31ccf34c3ae66f66` ("Record verified E2.3c1-M3
push"). Handover §§37–46, the amended Metal camera installation contract
(including all binding superseding decisions §0–§0M3) and the committed M3
implementation/qualification evidence were read. M0–M0R3, M1 and M2–M2R2
independent acceptance is unchanged.

The independent M3 review verified the remote revision, the evidence manifest
SHA-256 and 384-entry inventory, the committed Makefile source binding, the
selected committed evidence files, the recorded qualification campaign and
the actual production Makefile recipe expansion through independent dry-run
probes. M3 acceptance is WITHHELD for two residual findings within the
original M3 requirements (M3-F01 compile-definition authority, M3-F02 object
configuration integrity). This assignment closes those findings only and did
not reopen the accepted camera architecture. The worktree held only unrelated
pre-existing untracked artifacts at start.

### 47.2 Baseline reproduction of the two findings (c/Makefile only)

All four controls were reproduced against the committed baseline Makefile in
an isolated disposable tree (dry-run recipe inspection + one real backend
build for the F02 probe). These are build-authority/integrity negative
controls, NOT claims of successful unauthorized production linking or
observed runtime failure:

- M3-F01(A) injection: `make -n qwen36 METAL=1
  QWEN36_CCTV_CFLAGS="-DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1"`
  permitted the production compiler recipe to carry BOTH camera definitions
  while `C30E_CCTV_ENABLED`/`C30E_CCTV_METAL_ENABLED` remained 0; the
  fingerprint recorded the disabled profile.
- M3-F01(B) removal: with the camera variables enabled,
  `QWEN36_CCTV_CFLAGS=` permitted the recipe to omit BOTH mandatory camera
  definitions while the fingerprint still recorded
  `C30E_CCTV_ENABLED=1|C30E_CCTV_METAL_ENABLED=1`.
- M3-F01(C) separated `-D`: `METALXX="… -D COLI_METAL_LIFETIME_TEST"` was
  accepted by the token filter (the separated `-D <def>` form), placing a
  fixture-only definition into the backend compile.
- M3-F02: after a successful Metal camera build (`-O3`), a same-tree dry run
  with `METALXX` changed to `-O2` scheduled the qwen36 relink (1) WITHOUT
  scheduling `backend_metal.o` recompilation (0) — a successful configuration
  record could describe compiler inputs different from those that produced
  the linked backend object.

### 47.3 Corrections (c/Makefile — the only authorized production file)

`c/qwen36.c`, the capture adapter, recorder, validator, schema, frozen E1
interfaces, the M1 backend ABI (`backend_metal.mm`,
`c30e_e1_iq2_gpu_trace.h`), the qpack sources, the computational kernels,
the other engines and all historical evidence are byte-identical to the
baseline. No new runtime behavior, no new synchronization, no model launch,
no actual Metal execution, no optimization. Built inference executables were
compiled and inspected but NEVER launched.

- **M3-F01 compile-definition authority.** The two accepted M3 final-expansion
  checks are preserved byte-identical (they fire first for the accepted M3
  negative-control tokens). Added: (3) carrier authority — `QWEN36_CCTV_CFLAGS`
  and `QWEN36_CFLAGS` are Make-controlled; a command-line or
  environment-overridden assignment to either is rejected before any recipe
  runs (origin-based detection; an in-makefile `override` directive would mask
  the signal because origin then reports "override"), so external assignments
  cannot inject, remove, contradict or undefine the mandatory camera
  definitions; (4) profile consistency — a `METAL=1` build must carry
  `-DCOLI_METAL` in the effective qwen36 flags (a command-line `CFLAGS=`
  override silently drops the internal `+=` addition, which would compile out
  the camera predicate while the fingerprint records the profile); (5)
  equivalent forms — literal quotes are stripped from every external channel
  (the internal carrier excluded), the bare `-D`/`-U` tokens catch every
  separated form, the `-U` patterns catch undefinition of the mandatory
  definitions, and the joined/quoted fixture-only patterns catch those on the
  external channels. Legitimate non-camera flags, isolated fixture compilation,
  accepted test infrastructure, the Qwen-target-private scope, ordinary Metal
  qpack support and the accepted active-qpack runtime exclusion are preserved.
- **M3-F02 object configuration integrity.** The backend object's effective
  compiler configuration is `METALXX`. A dedicated `.metal-backend-build-config`
  stamp (written ONLY when `backend_metal.o` is successfully rebuilt — the same
  success semantics as the CCTV fingerprint), a parse-time comparison and a
  `.PHONY` force target make `backend_metal.o` depend on
  `$(METAL_BACKEND_CONFIG_FORCE)`. A changed `METALXX` invalidates and rebuilds
  the backend object; an identical configuration remains an incremental no-op;
  shared Metal backend reuse is preserved when the effective configuration is
  genuinely identical. The M1 trace / frozen E1 header dependencies are
  preserved; the qpack/CCTV objects remain covered by `.build-config` (CC/CFLAGS)
  and the CCTV force (inspected, unchanged). Engines relink when the backend
  object rebuilds (it is their prerequisite). `backend_metal.mm`, its ABI and
  every kernel are untouched; no global forced recompilation, no build-system
  redesign.

### 47.4 M3R1 qualification (compile/link-only; nothing launched)

Campaign `sh c/tests/run_c30e_cctv_m3r1.sh`, evidence
`docs/experiments/evidence/C30E_E2_3C1_M3R1/run-20261216T163146Z/` (378
files; committed manifest `SHA256SUMS` SHA-256
`d40443c27fdf01ea62835fbb8d318249c4c78152a3e2cf015db2d37e49a9fec5`;
verified `shasum -a 256 -c` → 376/376 OK, 0 failed). 80 campaign steps
recorded; every M3R1 qualification step exited 0; the M2R2 re-run campaign's
raw exit (1) is the expected scoped-checker outcome analyzed below.

- **Baseline reproduction:** controls A/B/C and the F02 dry-run probe
  reproduced against the committed baseline Makefile (F02 asymmetry: backend
  recompiles scheduled 0, qwen36 relinks scheduled 1).
- **Corrected negative controls (regressions 1–6):** 12 controls — carrier
  injection, carrier removal, contradictory definition, separated `-D` via
  METALXX/CC, quoted `-D`, `-U` camera/`COLI_METAL`/separated `-U`, fixture-only
  joined, `QWEN36_CFLAGS` carrier override, `CFLAGS=` COLI_METAL removal — each
  rejected BEFORE compilation/linking with the intended reason recorded.
- **M3-F02 controls (regressions 7–9), OBJECT hashes before/after:** METALXX
  `-O3→-O2` rebuilds the backend object (hash e4c77e…→ea7cdd…) and relinks;
  reverting to `-O3` rebuilds it back (deterministic); `EXTRA_CFLAGS=-O1`
  rebuilds the qpack + CCTV objects (hashes change) while the backend object
  (METALXX unchanged) is untouched; an identical configuration is a no-op
  ("up to date", hashes unchanged).
- **Failed-enabled-link preservation (regression 10):** a deliberately missing
  link library fails the enabled Metal camera link; the prior valid executable
  and the successful configuration record are preserved; recovery rebuild
  succeeds.
- **Four profiles** compiled and symbol-inspected (never launched): ordinary
  CPU, CPU camera, ordinary Metal, Metal camera — per-configuration symbol
  counts and the actual expanded production recipe recorded.
- **Preservation re-runs:** the M3 configuration transition matrix (the four
  camera-configuration sequences), M3 symbol/link-input verification, the M1
  header dependency control (trace-header touch → backend recompile + relink)
  and the failed-link preservation control, in a dedicated disposable tree;
  and the accepted M2R2 offline regression campaign re-run UNMODIFIED
  (evidence redirected into this bundle): 272/272 qualification steps pass;
  its M2R2-scoped protected-path checker predates the M3/M3R1 authorizations
  and reports exactly the authorized scope changes (c/Makefile + the committed
  M3 files); the analysis asserts precisely that. The M3R1 protected-path
  checker covers the M3R1 scope and passed.
- **Placement verifier:** new `c/tools/verify_c30e_m3r1_build_gate.py`
  (17 checks) + the preserved M3 verifier, with 9 negative mutation controls
  on disposable copies (each detected with the exact CHECK id + token).
- **Classification:** dry-run recipe qualification; actual compile/link
  qualification (compiled, never launched); model-free synthetic integration
  qualification (the re-run M2R2 fixtures — synthetic backend traces, NOT
  actual inference); actual device execution: DEFERRED (M4/M5, separately
  assigned). The runtime camera opt-in remains separate (`C30E_CCTV_METAL=1`).

### 47.5 Status, limitations and next safe action

Production changes are confined to `c/Makefile`. No adapter, recorder,
validator, schema, E1 result header, E1 headers/accounting, M1 backend
observation ABI, `backend_metal.mm`, kernel, qwen36.c, other-engine or
historical-evidence change. No new allocations or synchronization; no
optimization; no model launch; no service launch; no actual Metal execution.
The 805 CPU + 160 GPU = 965-event allocation, the 16-command per-forward GPU
cap, the 64 MiB ceiling, the exact context-bound settlement identity and the
single-producer invariant are preserved. The documented Vulkan baseline compile
limitation is preserved (not fixed). The reproduced findings are
build-authority/integrity negative controls, not observed production inference
failures. Actual inference/device execution qualification remains DEFERRED;
trunk IQ2 projection coverage remains excluded (T=0 declared). GPU device
execution intervals, the SCHEDULED state and unqualified clock correlations
remain UNAVAILABLE. Critical-path and recoverable-time eligibility remain
UNKNOWN. This executor does not self-accept. Next safe action: stop for
independent review. Do not begin M4 or M5. M4/M5: NOT STARTED.

### 47.6 Verified push record (M3R1)

The E2.3c1-M3R1 build authority and artifact integrity closure was pushed to
`fork/feature-C30E-CCTV`. The commit is
`fdab7cd20e0d308519672ee657ff9ab5b987ee18` (385 files): the build-authority
and object-configuration-integrity corrections in `c/Makefile` (the only
authorized production file), the new scoped M3R1 campaign runner, the 17-check
build-gate placement verifier and the scoped protected-path checker, the Metal
contract §0M3R1 amendment (binding), the scoped M3R1 evidence
`run-20261216T163146Z` (378 files, including the force-staged manifest-listed
`.log` files ignored by the repository-wide `*.log` rule — the general ignore
policy is unchanged), the working checkpoint and handover §47.

The protected-path verification passed BOTH before the commit (working tree
against baseline `456439cb…`, exit 0) and after it (committed range + working
tree, exit 0): every committed change is within the authorized scope.
`c/qwen36.c`, the accepted capture adapter, recorder, validator, schema,
frozen E1 result header, E1 headers/accounting, M1 backend observation ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the qpack sources, the
inference kernels, the other engines, the accepted M3 runner/verifier/checker
and working document (unmodified in M3R1), the accepted M0–M2R2
runner/verifier/fixture/stub/probe/checker files and ALL historical evidence
(including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1, -M2, -M2R1, -M2R2 and
-M3 evidence directories) are byte-identical to the baseline (the preserved
source hashes are recorded in the campaign `bindings.txt`).

The final campaign evidence manifest was verified against an isolated
extraction of the committed Git tree (`git archive fdab7cd2…` into a temporary
directory): all 376 manifest entries exist and match their recorded hashes
(0 failed, 0 unreadable), and the extracted `SHA256SUMS` is itself
`d40443c27fdf01ea62835fbb8d318249c4c78152a3e2cf015db2d37e49a9fec5`.

The campaign `bindings.txt` records the qualification-critical bindings at
campaign time: the `c/Makefile` and `c/qwen36.c` hashes match the committed
files (`c/qwen36.c` byte-identical to the baseline). The installation contract
was amended with the binding §0M3R1 record AFTER the campaign (the campaign
qualifies the Makefile correction; the amendment records it), so the
recorded contract binding is the pre-§0M3R1 contract and the final committed
contract carries §0M3R1. The working checkpoint document is a coordination
aid: its recorded binding is the campaign-time checkpoint; the final working
document (final status and this push record) is committed with the record
commits below.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV` were
verified equal at
`fdab7cd20e0d308519672ee657ff9ab5b987ee18`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA. Next
safe action: stop for independent review (§47.5). Do not begin M4 or M5.
M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN. Recoverable-time
eligibility: UNKNOWN.

## 48. E2.3c1-M3R2 — Compiler Profile Definition Closure

### 48.1 Continuity, baseline verification and the independent M3 review

Assignment E2.3c1-M3R2 baseline verified before changes: branch
`feature-C30E-CCTV`; local HEAD, the `fork/feature-C30E-CCTV` tracking
reference and the actual remote branch HEAD (`git ls-remote fork
refs/heads/feature-C30E-CCTV`) were ALL equal to the expected baseline
`f72b3a146f560cbbb2a7d59b8ae7bd16fc206c2e` ("Record verified E2.3c1-M3R1
push"). Handover §§37–47, the amended Metal camera installation contract
(including all binding superseding decisions §0–§0M3R1) and the committed M3R1
implementation/qualification evidence were read. The independent review
ACCEPTS M3-F02 within its build and object configuration qualification scope,
and the original three M3-F01 controls now correctly reject the reviewed
injection/removal attempts. A narrow residual remains in the M3-R1 compiler
flag validation logic; this assignment closes it only and did NOT reopen
M3-F02 or the camera architecture. The worktree held only unrelated
pre-existing untracked artifacts at start.

### 48.2 The residual finding, reproduced (c/Makefile only)

All three residual findings were reproduced against the exact committed
Makefile in an isolated dry-run environment (recipe-level findings, NOT
claims of observed runtime failures):
- A (over-broad rejection): the legitimate separated non-camera definition
  `EXTRA_CFLAGS='-D REVIEW_FLAG=1'` was WRONGLY rejected by the M3R1
  unconditional bare `-D` token filter (it validated the presence of a bare
  option, not the operand).
- B (quoted accelerator definition): `EXTRA_CFLAGS='-D"COLI_METAL"'` on a
  CPU-camera profile (`METAL=0 C30E_CCTV_ENABLED=1`) was WRONGLY permitted
  into the production compiler recipe despite selecting the CPU camera
  profile.
- C (qpack definition removal): `EXTRA_LDFLAGS=-UQWEN36_QPACK` was WRONGLY
  permitted after the internally generated `-DQWEN36_QPACK` (a separate
  preprocessor probe confirms the `-D`/`-U` sequence removes the qpack
  definition).

### 48.3 Correction (c/Makefile — the only authorized production file)

`c/qwen36.c`, the capture adapter, recorder, validator, schema, frozen E1
interfaces, the M1 backend ABI (`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`),
the qpack sources, the computational kernels, the other engines, the accepted
M3/M3R1 runners, verifiers, checkers and working documents, and all historical
evidence are byte-identical to the baseline. No new runtime behavior, no new
synchronization, no model launch, no actual Metal execution, no optimization.
No general-purpose shell parser or unbounded command security framework was
introduced (GNU-Make `filter`/`subst` token validation only). The accepted
M3-F02 backend fingerprint mechanism is unchanged. Built inference executables
were compiled and inspected but NEVER launched.
- **Operand-validated equivalent forms.** The definition/undefinition OPERAND
  is validated, not the mere presence of a bare `-D`/`-U` option. The
  over-broad bare `-D`/`-U` token rejection was REMOVED, so a legitimate
  joined or separated non-camera compiler definition (`-DREVIEW=1`,
  `-D REVIEW=1`, `-UNDEBUG`, `-U REVIEW`, and their quoted forms) stays
  permitted. Protected definitions are rejected in joined (`-DNAME`/`-UNAME`),
  separated (`-D NAME`/`-U NAME`, via the bare operand token) and ordinary
  quoted (`-D"NAME"`, via quote normalization) forms.
- **Consistent equivalent-form validation** across the protected set: the
  camera definitions (C30E_CCTV_ENABLED, C30E_CCTV_METAL_ENABLED), the
  fixture-only definitions (C30E_CCTV_CAPTURE_TEST, C30E_CCTV_TEST_HOOKS,
  C30E_CCTV_INTEGRATION_TEST, COLI_METAL_LIFETIME_TEST), the accelerator
  definitions (COLI_METAL, COLI_CUDA, COLI_VULKAN, COLI_XDNA) and the qpack
  definition (QWEN36_QPACK). Every `-U` undefinition of a protected definition
  is rejected on every external channel.
- **Accelerator/qpack definition authority.** `-DCOLI_METAL`/`-DQWEN36_QPACK`
  are internally profile-driven (added by `METAL=1` in CFLAGS/QWEN36_CFLAGS);
  `-DCOLI_CUDA`/`-DCOLI_VULKAN`/`-DCOLI_XDNA` are internally profile-driven by
  their backend switches. A new check rejects these JOINED forms on every
  purely external channel — every externally suppliable channel EXCEPT the
  channels that carry the internal profile definitions (CFLAGS, QWEN36_CFLAGS)
  and the internal camera carrier — so the internally generated authorized
  COLI_METAL/QWEN36_QPACK definitions are preserved while an externally
  injected accelerator/qpack definition is rejected. Effective compiler
  definitions agree with the declared production build profile.
- **Preserved unchanged:** the accepted carrier-origin checks, the METAL=1
  COLI_METAL profile-consistency check, the two accepted M3 final-expansion
  checks (byte-identical; they fire first for the accepted M3/M3R1
  negative-control tokens), the Qwen-target-private definition scope,
  legitimate ordinary CPU and Metal build capabilities, isolated fixture
  compilation, ordinary Metal qpack support and the accepted active-qpack
  runtime exclusion. The supported flag syntax is documented in the Makefile.

### 48.4 Historical verifier supersession (documented)

The historical M3R1 placement verifier
(`c/tools/verify_c30e_m3r1_build_gate.py`) is preserved byte-identical. Its
`equivalent-forms-patterns` and `equivalent-forms-check` needles encode the
M3R1 exact spelling (the bare `-D`/`-U` token rejection) that this correction
necessarily supersedes; against the corrected Makefile EXACTLY those two
checks fail and every other M3R1 check still passes (the M3R2 campaign
documents this confinement). The equivalent obligation is carried —
strengthened — by the new scoped M3R2 verifier
(`c/tools/verify_c30e_m3r2_build_gate.py`, 12 checks) with negative mutation
controls. No historical qualification obligation is weakened.

### 48.5 M3R2 qualification (compile/link-only; nothing launched)

Campaign `sh c/tests/run_c30e_cctv_m3r2.sh`, evidence
`docs/experiments/evidence/C30E_E2_3C1_M3R2/run-20261216T172721Z/` (402
files; committed manifest `SHA256SUMS` SHA-256
`0c2f8c62cf3ecd79610105d96f089985eb6845eefad701a2f325ab5583c978c1`; verified
`shasum -a 256 -c` → 400/400 OK, 0 failed). 105 campaign steps recorded;
every M3R2 qualification step exited 0; the M2R2 re-run campaign's raw exit
(1) is the expected scoped-checker outcome analyzed below.
- **Baseline reproduction:** findings A, B and C reproduced against the
  committed baseline Makefile.
- **Corrected behavior:** A permitted with the correct compiler argument;
  B and C rejected before compilation/linking. Five positive controls
  (legitimate joined, separated, quoted non-camera definitions and
  undefinitions) permitted.
- **Negative-control obligations:** all original M3 (20) and M3R1 (12)
  negative controls (32 total) re-run against the corrected Makefile with
  their intended rejection reasons (carrier injection/removal, contradictory
  definitions, joined/separated/quoted `-D` forms, `-U` undefinitions,
  fixture-only rejection, gate matrix, accelerator exclusion).
- **Four profiles** compiled and symbol-inspected (never launched); the
  Metal camera recipe carries all four profile definitions (the internal
  COLI_METAL/QWEN36_QPACK preserved).
- **M3-F02 regression qualification** (preserved, NOT reopened): object
  hashes before/after a relevant backend compiler change (backend object
  rebuilt), relevant qpack/CCTV object compiler changes (those objects
  rebuilt, backend untouched), and an identical-configuration no-op.
- **Preservation re-runs:** the M3 configuration transition matrix (the four
  camera-configuration sequences), the M1 header dependency control and the
  failed-link preservation control; and the accepted M2R2 offline regression
  campaign re-run UNMODIFIED (evidence redirected into this bundle):
  272/272 qualification steps pass; its M2R2-scoped protected-path checker
  predates the M3/M3R1/M3R2 authorizations and reports exactly the authorized
  scope changes (c/Makefile + the committed M3/M3R1 files); the analysis
  asserts precisely that. The M3R2 protected-path checker covers the M3R2
  scope and passed.
- **Verifiers:** the preserved M3 verifier passes; the new M3R2 verifier
  (12 checks) passes with 6 negative mutation controls; the M3R1 verifier
  supersession is documented (exactly the two equivalent-forms checks).
- **Classification:** dry-run recipe qualification; actual compile/link
  qualification (compiled, never launched); model-free synthetic integration
  qualification (the re-run M2R2 fixtures — synthetic backend traces, NOT
  actual inference); actual device execution: DEFERRED (M4/M5, separately
  assigned). The runtime camera opt-in remains separate (`C30E_CCTV_METAL=1`).

### 48.6 Status, limitations and next safe action

Production changes are confined to `c/Makefile`. No adapter, recorder,
validator, schema, E1 result header, E1 headers/accounting, M1 backend
observation ABI, `backend_metal.mm`, kernel, qwen36.c, other-engine, accepted
M3/M3R1 tooling or historical-evidence change. No new allocations or
synchronization; no optimization; no model launch; no service launch; no
actual Metal execution. The 805 CPU + 160 GPU = 965-event allocation, the
16-command per-forward GPU cap, the 64 MiB ceiling, the exact
context-bound settlement identity and the single-producer invariant are
preserved. The documented Vulkan baseline compile limitation is preserved.
The reproduced findings are recipe-level build-validation negative controls,
not observed production inference failures. Actual inference/device execution
qualification remains DEFERRED; trunk IQ2 projection coverage remains excluded
(T=0 declared). GPU device execution intervals, the SCHEDULED state and
unqualified clock correlations remain UNAVAILABLE. Critical-path and
recoverable-time eligibility remain UNKNOWN. This executor does not
self-accept. Next safe action: stop for independent review. Do not begin M4
or M5. M4/M5: NOT STARTED.

### 48.7 Verified push record (M3R2)

The E2.3c1-M3R2 compiler profile definition closure was pushed to
`fork/feature-C30E-CCTV`. The commit is
`9ebb07a2864fc5f1ca6721391250f57cecfb5e6e` (409 files): the operand-validated
definition correction in `c/Makefile` (the only authorized production file),
the new scoped M3R2 campaign runner, the 12-check build-gate placement
verifier and the scoped protected-path checker, the Metal contract §0M3R2
amendment (binding), the scoped M3R2 evidence `run-20261216T172721Z` (402
files, including the force-staged manifest-listed `.log` files ignored by the
repository-wide `*.log` rule — the general ignore policy is unchanged), the
working checkpoint and handover §48.

The protected-path verification passed BOTH before the commit (working tree
against baseline `f72b3a14…`, exit 0) and after it (committed range + working
tree, exit 0): every committed change is within the authorized scope.
`c/qwen36.c`, the accepted capture adapter, recorder, validator, schema,
frozen E1 result header, E1 headers/accounting, M1 backend observation ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the qpack sources, the
inference kernels, the other engines, the accepted M3/M3R1 runners, verifiers,
checkers and working documents (unmodified in M3R2) and ALL historical evidence
(including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1, -M2, -M2R1, -M2R2,
-M3 and -M3R1 evidence directories) are byte-identical to the baseline (the
preserved source hashes are recorded in the campaign `bindings.txt`).

The final campaign evidence manifest was verified against an isolated
extraction of the committed Git tree (`git archive 9ebb07a2…` into a temporary
directory): all 400 manifest entries exist and match their recorded hashes
(0 failed, 0 unreadable), and the extracted `SHA256SUMS` is itself
`0c2f8c62cf3ecd79610105d96f089985eb6845eefad701a2f325ab5583c978c1`.

The campaign `bindings.txt` records the qualification-critical bindings at
campaign time: the `c/Makefile` and `c/qwen36.c` hashes match the committed
files (`c/qwen36.c` byte-identical to the baseline). The installation contract
was amended with the binding §0M3R2 record AFTER the campaign (the campaign
qualifies the Makefile correction; the amendment records it), so the recorded
contract binding is the pre-§0M3R2 contract and the final committed contract
carries §0M3R2. The working checkpoint document is a coordination aid: its
recorded binding is the campaign-time checkpoint; the final working document
(final status and this push record) is committed with the record commits
below.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV` were
verified equal at
`9ebb07a2864fc5f1ca6721391250f57cecfb5e6e`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA. Next
safe action: stop for independent review (§48.6). Do not begin M4 or M5.
M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN. Recoverable-time
eligibility: UNKNOWN.

## 49. E2.3c1-M3R3 — External Definition Authority Closure

### 49.1 Continuity, baseline verification and the independent M3R2 record

Assignment E2.3c1-M3R3 baseline verified before changes: branch
`feature-C30E-CCTV`; local HEAD, the `fork/feature-C30E-CCTV` tracking
reference and the actual remote branch HEAD (`git ls-remote fork
refs/heads/feature-C30E-CCTV`) were ALL equal to the expected baseline
`aadb34b23794f135ad8345738cac2489d961298b` ("Record verified E2.3c1-M3R2
push"). Handover §§37–48, the amended Metal camera installation contract
(including all binding superseding decisions §0–§0M3R2) and the committed M3R2
implementation/qualification evidence were read. Independent review ACCEPTS
M3R2 within the compiler-profile definition closure scope (the three original
M3R1 residual controls closed; M3R2 placement verifier 12/12; evidence manifest
SHA-256 matched; selected evidence 23/23; selected protected source blobs
20/20; M3-F02 object integrity retained). M3-F01 acceptance remains WITHHELD
for one narrow root-cause issue in external definition authority and exact
macro-name validation. This record closes that residual only; the accepted
camera architecture and the backend compiler fingerprint (M3-F02) are NOT
reopened. The worktree held only unrelated pre-existing untracked artifacts at
start.

### 49.2 Baseline reproduction of the two residual findings (c/Makefile only)

Both independent residual findings were reproduced against the committed
baseline Makefile in an isolated disposable tree (dry-run recipe inspection).
These are build-authority negative controls, NOT claims of observed runtime
failure:
- A (external definition authority): `make -n qwen36 METAL=0 C30E_CCTV_ENABLED=1
  CFLAGS='-D"COLI_METAL"'` exited 0 and the quoted `-D"COLI_METAL"` appeared in
  the CPU-camera production compiler recipe (observer/capture compile and the
  qwen36 link); the equivalent quoted `-D"QWEN36_QPACK"` injection through
  CFLAGS also passed. The final accelerator/qpack authority check excluded
  CFLAGS / QWEN36_CFLAGS because they carry the internal -DCOLI_METAL /
  -DQWEN36_QPACK, but an externally assigned CFLAGS carries no internal
  definition (the makefile `+=` is suppressed), so its whole value is external
  and was unchecked.
- B (exact protected macro name): `make -n qwen36 METAL=1 C30E_CCTV_ENABLED=1
  C30E_CCTV_METAL_ENABLED=1 EXTRA_CFLAGS='-D COLI_METAL_REVIEW=1'` was WRONGLY
  rejected (exit 2): COLI_METAL_REVIEW is distinct from COLI_METAL, but the
  prefix-based protected-name patterns matched it. The prefix behavior is
  systemic across the early gates, the M3 final-expansion checks and the
  equivalent-forms/accelerator checks.

### 49.3 Root-cause correction (c/Makefile — the only authorized production file)

`c/qwen36.c`, the capture adapter, recorder, validator, schema, frozen E1
interfaces, the M1 backend ABI (`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`),
the qpack sources, the computational kernels, the other engines, the accepted
M3/M3R1/M3R2 runners, verifiers, checkers and working documents, and all
historical evidence are byte-identical to the baseline. No new runtime behavior,
no new synchronization, no model launch, no actual Metal execution, no
optimization. Built inference executables were compiled and inspected but NEVER
launched.
- External definition authority (origin-aware). The dual-carrier channels CFLAGS
  and QWEN36_CFLAGS are validated ONLY when externally assigned (command line /
  environment origin); a file-built channel keeps the authorized internal
  -DCOLI_METAL / -DQWEN36_QPACK and receives external flags through the
  separately validated EXTRA_CFLAGS / EXTRA_LDFLAGS. Parse order was confirmed:
  the early gates run before the internal `CFLAGS += -DCOLI_METAL` and never see
  it; the authority checks after it use the origin-aware external contribution.
  Externally supplied definitions are never exempted merely because their channel
  also carries authorized internal definitions.
- Exact protected macro-name validation. Every externally suppliable channel
  value is quote/whitespace normalized and the ordinary separated `-D/-U ` form
  is collapsed to the joined form; the ACTUAL macro name of every `-D`/`-U`
  operand (up to the first `=`) is extracted and compared EXACTLY against the
  protected set (camera/fixture/accelerator/qpack). Distinct legitimate names
  sharing a protected prefix are permitted; non-operand tokens are never treated
  as operands; no ad hoc prefix filters remain; no shell parser.
- Profile consistency. The internally generated authorized COLI_METAL and
  QWEN36_QPACK definitions, all four authorized profiles, the private camera
  definition carrier, the active-qpack exclusion, isolated fixture compilation
  and ordinary engine build capability are preserved. The accepted
  carrier-origin checks, the METAL=1 COLI_METAL profile-consistency check and
  the two accepted M3 final-expansion checks (error messages byte-identical) are
  preserved. No inference behavior change.

### 49.4 Historical verifier supersession (documented)

The historical M3, M3R1 and M3R2 placement verifiers are preserved
byte-identical. Their implementation-specific prefix-pattern needles encode the
spellings this root-cause correction necessarily supersedes; against the
M3R3-corrected Makefile the confined failures are EXACTLY: M3 verifier
`injection-metal-camera-def`, `injection-lifetime-test`,
`final-expansion-channels` (3); M3R1 verifier `equivalent-forms-check`,
`equivalent-forms-patterns`, `equivalent-forms-quote-normalization` (3); M3R2
verifier `equivalent-forms-operand-patterns`,
`accelerator-qpack-external-channels` (2). Every other check of each historical
verifier still passes (the M3R3 campaign documents each confinement). The
equivalent — strengthened — obligation is carried by the new scoped M3R3
verifier (`c/tools/verify_c30e_m3r3_build_gate.py`, 23 checks) with negative
mutation controls. No historical qualification obligation is weakened.

### 49.5 M3R3 qualification (compile/link-only; nothing launched)

Campaign `sh c/tests/run_c30e_cctv_m3r3.sh`, evidence
`docs/experiments/evidence/C30E_E2_3C1_M3R3/run-20261216T192950Z/` (459 files;
committed manifest `SHA256SUMS` SHA-256
`207af58848b9322ad6242aa0cc688d7b95641581ec648ae82040f9162e4e35a6`; verified
`shasum -a 256 -c` → 457/457 OK, 0 failed). 162 campaign steps recorded; every
M3R3 qualification step exited 0; the M2R2 re-run campaign's raw exit (1) is the
expected scoped-checker outcome analyzed below.
- Baseline reproduction: findings A (and the equivalent QWEN36_QPACK injection)
  and B reproduced against the committed baseline Makefile.
- Corrected behavior: quoted COLI_METAL and quoted QWEN36_QPACK through an
  external CFLAGS rejected before compilation/linking (internally-profile-driven
  authority); the legitimate COLI_METAL_REVIEW definition permitted with the
  correct effective compiler flag.
- Bounded table-driven control matrix (60 cases): the protected definition names
  in joined/separated/quoted definition and undefinition forms on the relevant
  externally configurable flag channels (rejected); legitimate distinct names
  sharing protected prefixes (permitted); the authorized internal definitions
  and all four production profiles (preserved).
- Negative-control obligations: all original M3 (20), M3R1 (12) and M3R2 (2)
  negative controls (34 total) re-run against the corrected Makefile with their
  intended rejection reasons.
- Four profiles compiled and symbol-inspected (never launched); the Metal camera
  recipe carries all four profile definitions (internal COLI_METAL/QWEN36_QPACK
  preserved).
- M3-F02 regression qualification (preserved, NOT reopened): object hashes
  before/after a relevant backend compiler change, relevant qpack/CCTV object
  compiler changes, and an identical-configuration no-op.
- Preservation re-runs: the M3 configuration transition matrix, the M1 header
  dependency control and the failed-link preservation control; and the accepted
  M2R2 offline regression campaign re-run UNMODIFIED (evidence redirected into
  this bundle): 272/272 qualification steps pass; its M2R2-scoped protected-path
  checker predates the M3/M3R1/M3R2/M3R3 authorizations and reports exactly the
  authorized scope changes; the analysis asserts precisely that. The M3R3
  protected-path checker covers the M3R3 scope and passed.
- Classification: dry-run recipe qualification; actual compile/link qualification
  (compiled, never launched); model-free synthetic integration qualification (the
  re-run M2R2 fixtures — synthetic backend traces, NOT actual inference); actual
  device execution: DEFERRED (M4/M5, separately assigned). The runtime camera
  opt-in remains separate (`C30E_CCTV_METAL=1`).

### 49.6 Status, limitations and next safe action

Production changes are confined to `c/Makefile`. No adapter, recorder,
validator, schema, E1 result header, E1 headers/accounting, M1 backend
observation ABI, `backend_metal.mm`, kernel, qwen36.c, other-engine, accepted
M3/M3R1/M3R2 tooling or historical-evidence change. No new allocations or
synchronization; no optimization; no model launch; no service launch; no actual
Metal execution. The 805 CPU + 160 GPU = 965-event allocation, the 16-command
per-forward GPU cap, the 64 MiB ceiling, the exact context-bound settlement
identity and the single-producer invariant are preserved. The documented Vulkan
baseline compile limitation is preserved (not fixed). The reproduced findings
are recipe-level build-validation negative controls, not observed production
inference failures. Actual inference/device execution qualification remains
DEFERRED; trunk IQ2 projection coverage remains excluded (T=0 declared). GPU
device execution intervals, the SCHEDULED state and unqualified clock
correlations remain UNAVAILABLE. Critical-path and recoverable-time eligibility
remain UNKNOWN. This executor does not self-accept. Next safe action: stop for
independent review. Do not begin M4 or M5. M4/M5: NOT STARTED.

### 49.7 Verified push record (M3R3)

The E2.3c1-M3R3 external definition authority closure was pushed to
`fork/feature-C30E-CCTV`. The commit is
`4f833a46700796999e4051d8a7b59a26508ea835` (466 files): the external definition
authority and exact macro-name validation correction in `c/Makefile` (the only
authorized production file), the new scoped M3R3 campaign runner, the 23-check
build-gate placement verifier and the scoped protected-path checker, the Metal
contract §0M3R3 amendment (binding), the scoped M3R3 evidence
`run-20261216T192950Z` (459 files, including the force-staged manifest-listed
`.log` files ignored by the repository-wide `*.log` rule — the general ignore
policy is unchanged), the working checkpoint and handover §49.

The protected-path verification passed BOTH before the commit (working tree
against baseline `aadb34b2…`, exit 0) and after it (committed range + working
tree, exit 0): every committed change is within the authorized scope.
`c/qwen36.c`, the accepted capture adapter, recorder, validator, schema, frozen
E1 result header, E1 headers/accounting, M1 backend observation ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the qpack sources, the
inference kernels, the other engines, the accepted M3/M3R1/M3R2 runners,
verifiers, checkers and working documents (unmodified in M3R3) and ALL
historical evidence (including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1,
-M2, -M2R1, -M2R2, -M3, -M3R1 and -M3R2 evidence directories) are
byte-identical to the baseline (the preserved source hashes are recorded in the
campaign `bindings.txt`).

The final campaign evidence manifest was verified against an isolated
extraction of the committed Git tree (`git archive 4f833a46…` into a temporary
directory): all 457 manifest entries exist and match their recorded hashes
(0 failed, 0 unreadable), and the extracted `SHA256SUMS` is itself
`207af58848b9322ad6242aa0cc688d7b95641581ec648ae82040f9162e4e35a6`.

The campaign `bindings.txt` records the qualification-critical bindings at
campaign time: the `c/Makefile` and `c/qwen36.c` hashes match the committed
files (`c/qwen36.c` byte-identical to the baseline). The installation contract
was amended with the binding §0M3R3 record AFTER the campaign (the campaign
qualifies the Makefile correction; the amendment records it), so the recorded
contract binding is the pre-§0M3R3 contract and the final committed contract
carries §0M3R3. The working checkpoint document is a coordination aid: its
recorded binding is the campaign-time checkpoint; the final working document
(final status and this push record) is committed with the record commits below.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV` were
verified equal at
`4f833a46700796999e4051d8a7b59a26508ea835`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA. Next
safe action: stop for independent review (§49.6). Do not begin M4 or M5.
M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN. Recoverable-time
eligibility: UNKNOWN.

## 50. E2.3c1-M3R4 — Indirect Flag Carrier Authority Closure

### 50.1 Continuity, baseline verification and the independent M3R3 record

Assignment E2.3c1-M3R4 baseline verified before changes: branch
`feature-C30E-CCTV`; local HEAD, the `fork/feature-C30E-CCTV` tracking
reference and the actual remote branch HEAD (`git ls-remote fork
refs/heads/feature-C30E-CCTV`) were ALL equal to the expected baseline
`f1447dccdbc43fe3114bb9db964101dd35aabd95` ("Record verified E2.3c1-M3R3
push"). Handover §§37–49, the amended Metal camera installation contract
(including all binding superseding decisions §0–§0M3R3) and the committed M3R3
implementation/qualification evidence were read. Independent review ACCEPTS M3R3
within the external definition authority closure scope (all three previous
residuals closed; M3R3 placement verifier 23/23; evidence manifest SHA-256
matched; selected evidence 28/28; selected protected source blobs 22/22; M3-F02
object integrity retained). ONE narrow residual remains in the M3-F01 compiler
flag validation: an indirect Make-controlled flag carrier. This record closes
that residual only; the accepted camera architecture, the backend compiler
fingerprint (M3-F02) and the accepted M3R3 exact-name validator are NOT
reopened/redesigned. The worktree held only unrelated pre-existing untracked
artifacts at start.

### 50.2 Baseline reproduction of the residual finding (c/Makefile only)

The residual finding was reproduced against the committed baseline Makefile in an
isolated disposable tree (dry-run recipe inspection). It is a build-authority
negative control, NOT a claim of observed runtime failure or unauthorized
executable creation:
- In the supported (non-CUDA) camera profiles QWEN36_CFLAGS / QWEN36_LDFLAGS
  derive from NOCUDA_CFLAGS / NOCUDA_LDFLAGS (finite chain QWEN36_CFLAGS ->
  NOCUDA_CFLAGS -> CFLAGS; QWEN36_LDFLAGS -> NOCUDA_LDFLAGS -> LDFLAGS).
  NOCUDA_CFLAGS remained externally overridable but was not included in the
  normalized external definition-authority checks. `make -n qwen36 METAL=0
  C30E_CCTV_ENABLED=1 NOCUDA_CFLAGS='-D"COLI_METAL"'` exited 0 and placed the
  quoted unauthorized -D"COLI_METAL" in the CPU-camera production compiler
  recipe; the equivalent separated `NOCUDA_CFLAGS='-D
  C30E_CCTV_INTEGRATION_TEST'` also exited 0 and placed the unauthorized fixture
  definition in the recipe.

### 50.3 Root-cause correction (c/Makefile — the only authorized production file)

`c/qwen36.c`, the capture adapter, recorder, validator, schema, frozen E1
interfaces, the M1 backend ABI (`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`),
the qpack sources, the computational kernels, the other engines, the accepted
M3/M3R1/M3R2/M3R3 runners, verifiers, checkers and working documents, and all
historical evidence are byte-identical to the baseline. No new runtime behavior,
no new synchronization, no model launch, no actual Metal execution, no
optimization. Built inference executables were compiled and inspected but NEVER
launched.
- Indirect flag-carrier authority (origin-aware). Each indirect carrier
  NOCUDA_CFLAGS / NOCUDA_LDFLAGS contributes its value to the definition-
  authority channels ONLY when it is itself externally assigned (command line /
  environment origin); a file-built carrier keeps deriving from CFLAGS /
  LDFLAGS, whose external content already arrives through the separately
  validated EXTRA_CFLAGS / EXTRA_LDFLAGS channels and whose internal profile
  definitions are authorized. An externally supplied contribution is NEVER
  treated as internal merely because the downstream QWEN36_CFLAGS /
  QWEN36_LDFLAGS variable has file origin.
- Accepted M3R3 exact-name validator reused UNCHANGED. The quote/whitespace
  normalization, separated-form collapse, operand macro-name extraction and
  exact protected-set membership are reused without redesign; only the
  carrier-channel list is extended. No general-purpose security framework; no
  investigation of arbitrary malicious Makefile replacement, compiler
  substitution or unsupported shell syntax.
- Profile consistency preserved. The internally generated authorized COLI_METAL
  and QWEN36_QPACK definitions, all four authorized profiles, the private camera
  definition carrier, the active-qpack exclusion, isolated fixture compilation
  and ordinary engine build capability are preserved. The accepted
  carrier-origin checks, the METAL=1 COLI_METAL profile-consistency check and
  the two accepted M3 final-expansion checks are preserved. No inference
  behavior change.

### 50.4 Historical verifier supersession (documented)

The historical M3, M3R1 and M3R2 placement verifiers are preserved
byte-identical with the SAME supersession as M3R3 (against the M3R4-corrected
Makefile the confined failures are EXACTLY: M3 verifier injection-metal-camera-
def, injection-lifetime-test, final-expansion-channels (3); M3R1 verifier
equivalent-forms-check, equivalent-forms-patterns,
equivalent-forms-quote-normalization (3); M3R2 verifier
equivalent-forms-operand-patterns, accelerator-qpack-external-channels (2)). The
M3R3 verifier is preserved byte-identical and PASSES UNCHANGED (23/23) against
the M3R4 Makefile — the M3R4 correction only extends the carrier-channel list,
so every M3R3 needle is still present. The equivalent obligation is carried by
the new scoped M3R4 verifier (`c/tools/verify_c30e_m3r4_build_gate.py`, 19
checks) with negative mutation controls. No historical qualification obligation
is weakened.

### 50.5 M3R4 qualification (compile/link-only; nothing launched)

Campaign `sh c/tests/run_c30e_cctv_m3r4.sh`, evidence
`docs/experiments/evidence/C30E_E2_3C1_M3R4/run-20261216T200526Z/` (477 files;
committed manifest `SHA256SUMS` SHA-256
`08c3683abde004b9fe2d87ee458623d3154334fcea249425b145bbc674f0da22`; verified
`shasum -a 256 -c` -> 475/475 OK, 0 failed). 180 campaign steps recorded; every
M3R4 qualification step exited 0; the M2R2 re-run campaign's raw exit (1) is the
expected scoped-checker outcome analyzed below.
- Baseline reproduction: both residual findings (quoted accelerator and
  separated fixture via NOCUDA_CFLAGS) reproduced against the committed baseline
  Makefile.
- Corrected behavior: both indirect-carrier injections rejected before
  compilation/linking; a legitimate distinct NOCUDA_CFLAGS definition permitted
  with the correct effective compiler flag.
- Bounded table-driven control matrix: the M3R3 protected-definition matrix
  re-run (60 cases) PLUS an 18-case M3R4 indirect flag-carrier chain
  (NOCUDA_CFLAGS / NOCUDA_LDFLAGS injection rejected in joined/separated/quoted
  definition and undefinition forms; legitimate indirect-carrier flags
  permitted; file-built indirect carriers preserve the internal profile
  definitions).
- Negative-control obligations: all original M3 (20), M3R1 (12) and M3R2 (2)
  negative controls (34 total) re-run against the corrected Makefile with their
  intended rejection reasons.
- Four profiles compiled and symbol-inspected (never launched); the Metal camera
  recipe carries all four profile definitions (internal COLI_METAL/QWEN36_QPACK
  preserved).
- M3-F02 regression qualification (preserved, NOT reopened): object hashes
  before/after a relevant backend compiler change, relevant qpack/CCTV object
  compiler changes, and an identical-configuration no-op.
- Preservation re-runs: the M3 configuration transition matrix, the M1 header
  dependency control and the failed-link preservation control; and the accepted
  M2R2 offline regression campaign re-run UNMODIFIED (evidence redirected into
  this bundle): 272/272 qualification steps pass; its M2R2-scoped protected-path
  checker predates the M3/M3R1/M3R2/M3R3/M3R4 authorizations and reports exactly
  the authorized scope changes; the analysis asserts precisely that. The M3R4
  protected-path checker covers the M3R4 scope and passed.
- Classification: dry-run recipe qualification; actual compile/link qualification
  (compiled, never launched); model-free synthetic integration qualification (the
  re-run M2R2 fixtures — synthetic backend traces, NOT actual inference); actual
  device execution: DEFERRED (M4/M5, separately assigned). The runtime camera
  opt-in remains separate (`C30E_CCTV_METAL=1`).

### 50.6 Status, limitations and next safe action

Production changes are confined to `c/Makefile`. No adapter, recorder,
validator, schema, E1 result header, E1 headers/accounting, M1 backend
observation ABI, `backend_metal.mm`, kernel, qwen36.c, other-engine, accepted
M3/M3R1/M3R2/M3R3 tooling or historical-evidence change. No new allocations or
synchronization; no optimization; no model launch; no service launch; no actual
Metal execution. The 805 CPU + 160 GPU = 965-event allocation, the 16-command
per-forward GPU cap, the 64 MiB ceiling, the exact context-bound settlement
identity and the single-producer invariant are preserved. The documented Vulkan
baseline compile limitation is preserved (not fixed). The reproduced finding is
a recipe-level build-validation negative control, not an observed production
inference failure or unauthorized executable creation. This correction does NOT
investigate arbitrary malicious Makefile replacement, compiler substitution or
unsupported shell syntax (out of scope). Actual inference/device execution
qualification remains DEFERRED; trunk IQ2 projection coverage remains excluded
(T=0 declared). GPU device execution intervals, the SCHEDULED state and
unqualified clock correlations remain UNAVAILABLE. Critical-path and
recoverable-time eligibility remain UNKNOWN. This executor does not self-accept.
Next safe action: stop for independent review. Do not begin M4 or M5. M4/M5:
NOT STARTED.

### 50.7 Verified push record (M3R4)

The E2.3c1-M3R4 indirect flag carrier authority closure was pushed to
`fork/feature-C30E-CCTV`. The commit is
`8fa193b2b0da3fc31d6f6b1c688d3eb4ea87d414` (484 files): the indirect flag-
carrier authority correction in `c/Makefile` (the only authorized production
file), the new scoped M3R4 campaign runner, the 19-check build-gate placement
verifier and the scoped protected-path checker, the Metal contract §0M3R4
amendment (binding), the scoped M3R4 evidence `run-20261216T200526Z` (477
files, including the force-staged manifest-listed `.log` files ignored by the
repository-wide `*.log` rule — the general ignore policy is unchanged), the
working checkpoint and handover §50.

The protected-path verification passed BOTH before the commit (working tree
against baseline `f1447dcc…`, exit 0) and after it (committed range + working
tree, exit 0): every committed change is within the authorized scope.
`c/qwen36.c`, the accepted capture adapter, recorder, validator, schema, frozen
E1 result header, E1 headers/accounting, M1 backend observation ABI
(`backend_metal.mm`, `c30e_e1_iq2_gpu_trace.h`), the qpack sources, the
inference kernels, the other engines, the accepted M3/M3R1/M3R2/M3R3 runners,
verifiers, checkers and working documents (unmodified in M3R4) and ALL
historical evidence (including the C30E_E2_3C1_M0, -M0R, -M0R2, -M0R3, -M1,
-M2, -M2R1, -M2R2, -M3, -M3R1, -M3R2 and -M3R3 evidence directories) are
byte-identical to the baseline (the preserved source hashes are recorded in the
campaign `bindings.txt`).

The final campaign evidence manifest was verified against an isolated
extraction of the committed Git tree (`git archive 8fa193b2…` into a temporary
directory): all 475 manifest entries exist and match their recorded hashes
(0 failed, 0 unreadable), and the extracted `SHA256SUMS` is itself
`08c3683abde004b9fe2d87ee458623d3154334fcea249425b145bbc674f0da22`.

The campaign `bindings.txt` records the qualification-critical bindings at
campaign time: the `c/Makefile` and `c/qwen36.c` hashes match the committed
files (`c/qwen36.c` byte-identical to the baseline). The installation contract
was amended with the binding §0M3R4 record AFTER the campaign (the campaign
qualifies the Makefile correction; the amendment records it), so the recorded
contract binding is the pre-§0M3R4 contract and the final committed contract
carries §0M3R4. The working checkpoint document is a coordination aid: its
recorded binding is the campaign-time checkpoint; the final working document
(final status and this push record) is committed with the record commits below.

After that push, local HEAD and `git ls-remote fork feature-C30E-CCTV` were
verified equal at
`8fa193b2b0da3fc31d6f6b1c688d3eb4ea87d414`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA. Next
safe action: stop for independent review (§50.6). Do not begin M4 or M5.
M4/M5: NOT STARTED. Critical-path eligibility: UNKNOWN. Recoverable-time
eligibility: UNKNOWN.

## 51. E2.3c1-M4 — Integrated Metal Camera Qualification

### 51.1 Continuity, baseline verification and the independent M3/M3R4 record

Assignment E2.3c1-M4 baseline verified before changes: branch
`feature-C30E-CCTV`; local HEAD, the `fork/feature-C30E-CCTV` tracking
reference and the actual remote branch HEAD (`git ls-remote fork
refs/heads/feature-C30E-CCTV`) were ALL equal to the expected baseline
`248c39015601ed6c4d0e86adcb61495c964bcd89` ("Record verified E2.3c1-M3R4
push"). Handover §§37–50, the amended Metal camera installation contract
(including all binding superseding decisions §0–§0M3R3) and the committed
M3R4 implementation/qualification evidence were read. Independent review
GRANTS acceptance for M3–M3R4 within the documented production build-profile,
definition-authority and object-integrity scope (both indirect-carrier
residuals closed; M3R4 placement verifier 19/19; preserved M3R3 verifier
23/23; evidence manifest SHA-256 matched; selected evidence 36/36; selected
protected source blobs 24/24; four valid build recipe expansions;
identical-configuration no-op; changed METALXX schedules backend
recompilation). M4 does NOT reopen the accepted camera architecture, the
backend compiler fingerprint (M3-F02) or the accepted M3/M3R1–M3R4 build-gate
validators. The production implementation remains frozen at M3; the worktree
held only unrelated pre-existing untracked artifacts at start.

### 51.2 Integrated evidence-level qualification fixtures (additive only)

Five new validator-qualified scenarios were added to
`c/tests/test_qwen36_cctv_metal.c` (the 62 accepted caller scenarios and
their assertions are unchanged), each mirroring the accepted typed-suite
source-derived-plan pattern through the shared `m4_qualify()` helper: the
independent emission plan is recorded AT DRIVE TIME (never reconstructed
from footage), evidence is copied immutably, the frozen validator is used
unmodified, API success is asserted separately from classification, and
ACCOUNTING REQUIRED makes the COMPLETE_FOR_PROFILE classification itself the
reconciliation proof:

- `m4-integrated-gemv`: published+consumed GEMV chain
  ENCODE->COMMIT->COMPLETED->PUBLISHED->CONSUMED; COMPLETE_FOR_PROFILE.
- `m4-integrated-multi`: two MULTI commands (count=2) sharing one batched
  activation, noncontiguous destination pairs, per-command
  ENCODE/COMMIT/COMPLETED/PUBLISHED, settlement via q36_e1_v2_accept plus one
  command-level CONSUMED; per-dispatch chains inside MULTI deliberately NOT
  fabricated (binding limitation preserved); COMPLETE_FOR_PROFILE.
- `m4-integrated-refused`: all five production refusal categories
  (ADMISSION/ARGUMENT/RESOLVE/RESOURCE/ENCODE) driven through the actual
  `q36_iq2_xxs_metal_try` wrapper. The first version aborted in the E1 guard
  ("E1 CPU fallback not completed before next operation"): a failed GPU
  attempt leaves the caller's CPU-fallback record pending and the next
  operation aborts without the witness. Honest fix (fixture-side only, no
  production change): after each refused wrapper call the accepted
  CPU-fallback completion contract is attested with `q36_e1_iq2_cpu_done()`
  (precedent: the accepted `inference-preservation` scenario). The witness
  clears the pending slot and emits no CCTV event; the independent plan is
  unchanged (17 emissions: 12 TASK + 5 GPU REFUSED). COMPLETE_FOR_PROFILE.
- `m4-integrated-error`: observed ERROR terminal without publication:
  ENCODE->COMMIT->ERROR, no fabricated stage, no settlement obligation, the
  command closes unpublished and the wrapper return is unchanged;
  COMPLETE_FOR_PROFILE.
- `m4-negative-mutations`: baseline control + evidence-mutation controls M0–M8
  against the frozen validator, run EXCLUSIVELY on disposable in-process
  copies; all detected with the intended findings. M3 (fabricated
  gpu_time_valid with zero device interval) is recorded as an in-process
  contract-audit rejection — the frozen validator's honest OPTIONAL scoping
  does not re-derive payload availability consistency; observed and recorded,
  NOT a validator defect claim.

All five scenarios: exit 0, zero FAIL lines, validator
`class=COMPLETE_FOR_PROFILE`, `dims_eval=63 unqual=0 impl_valid=1
completeness=1`, accounting obs=calc balanced (disc=0, excess=0) — under BOTH
the normal and the strict fail-fast ASan/UBSan builds. Validator NOT
modified; no weakened policy; no fabricated expectations; no Metal
dispatch/device/model launch/inference.

### 51.3 Requirement-to-fixture matrix (M4.1)

The M4.1 matrix was finalized in
`docs/experiments/C30E_E2_3C1_M4_WORKING.md`: the full fixture universe
(62 caller scenarios = 61 named + optin-invalid ×6 env values; 19 typed CPU
scenarios; 55 adapter fixture groups; lifecycle gates; the 5 new M4
integrated scenarios) mapped to every binding obligation with a
work-item-to-assignment-obligation cross-reference. Settlement/capacity/
noninterference/privacy coverage is carried by the existing caller fixtures
(disposition-*, pubreg-*, cap-16, two-forward-caps, optin-*,
privacy-identities, inference/e1-preservation) with their in-process
independent cross-checks; the capacity-number verification (1024/1023/805/
160/965/58 allocation, 16/fwd cap, 64 MiB ceiling) and the
committed-evidence privacy check are executed by the M4.10 campaign.

### 51.4 M4 campaign runner, M4.8 profile bindings and protected paths (M4.10)

`c/tests/run_c30e_cctv_m4.sh` (13 sections) reruns the complete preservation
set into one new independent evidence bundle: the 62 caller fixtures + the 5
M4 integrated scenarios (normal + fail-fast ASan/UBSan; optin-invalid ×6
under both configs); the M1 production/lifetime-test compile-only controls +
defined-symbol checks; compile-OFF/profile-gate/accel-CUDA/accel-QPACK/
VULKAN identical-failure controls; the 55 adapter groups; the 19 typed; the
17 lifecycle cases; M1 ABI plain-C + ObjC++ + trace-placement verify; the
M2/M2R1/M2R2 placement verifiers + baseline detections + 20 callsite
mutation controls on DISPOSABLE copies only; the M3 (20)/M3R1 (12)/M3R2 (2)
rejected-configuration gate matrix + the M3R4 corrected indirect-carrier
configuration controls (make -n dry runs in an isolated FIX_TREE from the M4
baseline archive); the four authorized production profile bindings (M4.8:
ordinary-cpu / cpu-camera / ordinary-metal / metal-camera, real compile/link
+ symbol spot checks + metal-camera recipe, never launched); the protected-
path check; bindings + SHA256 manifest + manifest verification + cleanup.
`tests/check_c30e_protected_paths_m4.sh` scopes the authorized M4 files
(integrated fixture extension, runner, checker, contract §0M4 amendment, M4
evidence, handover §51, working document). The M2R1/M2R2 isolated baseline
defect probes and the M3R4 bounded permit-flag matrix are NOT re-executed by
the M4 runner; they remain byte-identical in their committed M2R2/M3R4
runners and evidence (protected paths). Where noninterference cannot be
established without real execution, that part is explicitly DEFERRED to M5.

### 51.5 Qualification results (validation + final evidence runs)

`sh c/tests/run_c30e_cctv_m4.sh` — validation run
`docs/experiments/evidence/C30E_E2_3C1_M4/run-20261217T063908Z/` (pre-
contract-amendment) COMPLETE, exit 0: 317 status records, 0 failures;
manifest verification 322 OK / 0 FAILED. Final run
`docs/experiments/evidence/C30E_E2_3C1_M4/run-20261217T064820Z/` (post-
amendment; its bindings.txt hashes the amended contract — SHA-256
bfaa242b…5ef verified against the working-tree contract) COMPLETE, exit 0:
317 status records, 0 failures; manifest verification 322 OK / 0 FAILED;
protected-path check PASSED against baseline 248c3901. All five M4 scenarios
green under normal AND sanitizer configurations in both runs; every
preservation section green (fixtures ×2 + optin ×12, adapters ×2, typed
19×2, lifecycle 17×2, ABI + backend controls, compile controls, placement
verifies + 20 mutations, gate matrix 34 + corrected 3, profiles 4 + symbols
+ recipe). The validation run is preserved unmodified as an honest record.

### 51.6 Contract amendment (§0M4)

The Metal camera installation contract carries the new binding superseding
section §0M4 ("Integrated Metal Camera Qualification") with subsections
0M4.1–0M4.8 mirroring the assignment obligations: evidence tiers and
integration matrix; integrated command lifecycle and failure matrix;
settlement and ownership coverage; capacity and validator qualification;
negative controls; preservation and noninterference campaign; privacy,
resource and evidence closure; authorized scope and checkpoint. The contract
binding is the pre-§0M4 contract at validation-run time; the final committed
contract carries §0M4 (hashed in the final run's bindings).

### 51.7 Status, limitations and next safe action

Status: the M4 executable obligations are complete. Qualification discovered
NO production defect (the only production-contract interaction is the
fixture-side CPU-fallback completion witness — an accepted caller obligation,
not a correction). Binding limitations are preserved verbatim in the working
document: GPU device execution intervals + clock error UNAVAILABLE; SCHEDULED
UNAVAILABLE; per-dispatch chains inside MULTI UNAVAILABLE; parented
per-command CPU-fallback TASK records UNAVAILABLE; full-coverage footage
UNAVAILABLE; caller-provenance authentication UNAVAILABLE; async MoE
observation UNAVAILABLE; trunk IQ2 projection coverage T=0 (excluded); no
host interval relabelled as GPU execution time; no completeness claim
conceals unavailable/unqualified mandatory dimensions; critical-path
eligibility UNKNOWN; recoverable-time eligibility UNKNOWN; actual Metal
execution DEFERRED (M5). This executor does NOT self-accept. Next safe
action: stop for independent review. Do not begin M5. M5: NOT STARTED.

### 51.8 Verified push record (M4)

The M4 phase commit
`62a5451511f0d1aae095f774d291094afbb6a61f` ("E2.3c1-M4: integrated Metal
camera qualification (additive fixtures + campaign runner + contract §0M4)")
contains the additive fixture extension, the campaign runner, the scoped
protected-path checker, the contract §0M4 amendment, the finalized working
checkpoint document, this handover §51 (51.1–51.7) and both M4 evidence runs
(validation run-20261217T063908Z preserved unmodified; final evidence
run-20261217T064820Z whose bindings hash the amended contract). After that
push, local HEAD, the `fork/feature-C30E-CCTV` tracking reference and
`git ls-remote fork refs/heads/feature-C30E-CCTV` were verified equal at
`62a5451511f0d1aae095f774d291094afbb6a61f`. This record commit itself is
pushed and re-verified so the remote HEAD equals the final local SHA. Next
safe action: stop for independent review (§51.7). Do not begin M5.
M5: NOT STARTED. Critical-path eligibility: UNKNOWN. Recoverable-time
eligibility: UNKNOWN.

## 52. E2.3c1-M4R1 — Qualification Record Closure

### 52.1 Continuity, baseline verification and independent review input

Assignment E2.3c1-M4R1 (narrowly bounded qualification-record closure)
baseline verified before changes: branch `feature-C30E-CCTV`; local HEAD,
the `fork/feature-C30E-CCTV` tracking reference and the actual remote branch
HEAD (`git ls-remote fork refs/heads/feature-C30E-CCTV`) were ALL equal to
the expected baseline `361f56687f3021b63e36941890823c6f960e56f2` ("Record
verified E2.3c1-M4 push"). Read with targeted inspection: handover §§46–51,
the contract §0M4 (especially §0M4.5), the M4 working document, the original
local M4 assignment document, the committed final M4 evidence
(run-20261217T064820Z) and the relevant integrated test source
(`c/tests/test_qwen36_cctv_metal.c`). Independent review verified the remote
revision, the selected protected source blobs, the integrated scenario
implementations, the 317 successful campaign status records, the selected
evidence hashes and the production refusal translation taxonomy, and
selected interpretation 2 for the refusal taxonomy. M0–M3R4 were NOT
reopened; M4 was NOT redesigned. The worktree held only unrelated
pre-existing untracked artifacts at start; no tracked file was modified at
start. No actual Metal execution, model launch, inference or service
execution was performed; no performance claim is made.

### 52.2 Production refusal taxonomy closure (contract §0M4R1.1)

Interpretation 2 (reviewer-selected) is documented as binding. The qualified
production refusal taxonomy is EXACTLY the five caller-producible categories
ADMISSION, ARGUMENT, RESOLVE, RESOURCE, ENCODE (driven through the actual
production wrapper by `m4-integrated-refused`). `C30E_GPU_REFUSAL_UNSUPPORTED`
(schema value 6 in the frozen enum `c30e_gpu_refusal`,
`c/c30e_cctv_observer.h`) exists in the schema but has NO production mapping
through the qualified Qwen caller: the production translation
`q36_cctv_gpu_translate_refusal` (`c/qwen36.c`) maps only the five categories
and fails closed for every other value; the symbol appears nowhere else in
production or test sources. No artificial producer was added and no sixth
production refusal may be fabricated. UNKNOWN is not a demonstrated refusal
category (E1 `REFUSAL_UNKNOWN` translates to schema NONE — the absence of a
refusal — only where submission facts support it; the translation fails
otherwise). TEST_INJECTED remains fixture-only (the production fold rejects
injected markers outright; the schema value is reachable only through the
build-gated test hooks). The E1 backend domain `ColiIq2Refusal`
(`c/c30e_e1_iq2_result.h`) contains no unsupported category. Support is the
frozen enum + translation function + E1 domain, all unmodified.

### 52.3 M4-F01 — negative-control record accuracy (contract §0M4R1.2)

The §0M4.5 description of the M0 drop-PUBLISHED mutation was inaccurate and
is corrected IN PLACE (the working document's M4.7 entry likewise). The
committed test asserts EXPECTED_MISSING against the independent
source-derived plan (non-complete classification, at least one non-INFO
finding, required finding kind EXPECTED_MISSING). The committed normal AND
sanitizer evidence (run-20261217T064820Z) both record
`neg-m0-drop-published class=DESCRIPTIVE_INCOMPLETE` with WARNING-severity
TEMPORAL_COVERAGE_MISSING, SEQUENCE_GAP, EXPECTED_MISSING and
RECONCILIATION_CONTRADICTION findings. GPU_LIFECYCLE_CONFLICT is NOT
recorded by the committed evidence in either configuration and is NOT
claimed. The frozen validator and the mutation fixture were NOT modified to
match documentation; the documentation was reconciled to the committed
assertions and recorded findings.

### 52.4 M4-F02 — resource qualification accuracy (contract §0M4R1.3)

Two measurements are explicitly separated. A. Aggregate camera allocation
ceiling: the accepted adapter capacity-fixture allocation evidence, recorded
identically in the committed normal and sanitizer logs (line 101 of
`adapter-normal-fixtures.log` / `adapter-san-fixtures.log`):
`allocation_sites=3 aggregate_bound=1581712 bytes (ceiling 67108864)` — the
aggregate bound 1,581,712 bytes is far below the 67,108,864-byte (64 MiB)
ceiling; the cap scenarios cap-16 / two-forward-caps / final-scope-cleanup /
observation-failure-stop exit 0 under both configurations. B. Evidence
directory storage size: a separate on-disk storage measurement (M4 evidence
tree ≈2.8 MiB / 648 files at the M4 commit; each run ≈1.4 MiB); it is NOT
proof of compliance with the camera allocation ceiling and is never offered
as such. Preserved unchanged: the accepted 965-event allocation plan
(805 CPU + 160 GPU), the 16-command per-forward GPU cap and the single
64 MiB resource ceiling. The M4R1 closure run re-verifies A from its own
fresh evidence.

### 52.5 M4-F03 — MULTI evidence tier accuracy (contract §0M4R1.4)

The contract §0M4.2 and the requirement matrix are reconciled with the
ACTUAL qualification tiers: the integrated validator-qualified tier is
`m4-integrated-multi` — TWO MULTI commands, EACH driven with TWO
slices/dispatches (count=2 per command), one batched activation,
noncontiguous destination pairs, per-slice exact identified-slice
reconciliation and one command-level CONSUMED per command,
COMPLETE_FOR_PROFILE under normal and sanitizer builds; MULTI multiplicity
one (single-slice) is covered at the CALLER tier by the preserved
`multi-one-slice` scenario (with `multi-many-slices` and `multi-mixed`),
re-run unchanged with in-process independent cross-checks, NOT
frozen-validator-qualified. Assignment determination (original M4 assignment
read for this closure): one-slice integrated validator coverage was NOT
expressly mandatory — M4.1 requires "a representative model-free integrated
fixture ... [with] valid footage and independent expectations"; the M4.2
bullet "MULTI with multiplicity one and multiple slices" does not specify a
per-configuration frozen-validator-qualified scenario; the assignment's
frozen-validator obligation (M4.4) is scoped to capacity/conservation/
identity qualification. The residual was the documentation overclaim, now
reconciled; no implementation work was added. If independent review later
disagrees with this determination, the precise residual obligation would be
an integrated validator-qualified scenario driving a single-slice MULTI
command — new implementation work requiring separate authorization; it is
NOT silently absorbed here.

### 52.6 Closure evidence run and verification (contract §0M4R1.5)

The existing M4 campaign runner (`c/tests/run_c30e_cctv_m4.sh`) was
re-executed UNMODIFIED — no file change; only its documented environment
interface was used (`M4_ASSIGNMENT_BASELINE=361f56687f3021b63e36941890823c6f960e56f2`;
default `run-<UTC stamp>` evidence directory). ONE new evidence run:
`docs/experiments/evidence/C30E_E2_3C1_M4/run-20261217T090353Z` (324 files,
≈1.4 MiB — a separate storage measurement, not allocation evidence). Run
exit 0; no repeated campaign (no failure occurred). Verified before
publication:

- Every campaign status: 317/317 status records exit 0 (0 failures).
- Normal and sanitizer qualification: all five M4 integrated scenarios exit
  0 under normal AND fail-fast ASan/UBSan; four scenarios
  COMPLETE_FOR_PROFILE; `m4-negative-mutations` baseline control
  COMPLETE_FOR_PROFILE (19 findings, all INFO) + in-process audit-clean in
  BOTH configurations; the M0 detection is exactly as recorded in §52.3 in
  both configurations.
- Resource allocation evidence: `allocation_sites=3 aggregate_bound=1581712
  bytes (ceiling 67108864)` in BOTH new-run adapter logs (line 101 each).
- SHA256 manifest completeness and integrity: runner manifest verification
  322 OK / 0 FAILED AND an independent `shasum -a 256 -c SHA256SUMS`
  re-verification: 322 OK / 0 FAILED.
- Binding of the amended contract: `bindings.txt` records
  `base_revision=361f5668...`, `m4_assignment_baseline=361f5668...` and
  contract SHA-256 `b446bb333bb1d5148149dfca888665cde5228b05eaed03c07f29c81a136adea5`,
  equal to the amended working-tree contract at run time.
- Protected paths: the in-run check PASSED against
  `361f56687f3021b63e36941890823c6f960e56f2`; an independent post-commit
  re-run of the unmodified checker against the same baseline is recorded in
  the M4 working document. `c/` and `tests/` are byte-identical to the
  baseline (git diff empty); ALL historical evidence (including
  run-20261217T063908Z and run-20261217T064820Z) is byte-identical.
- Isolated committed-tree extraction consistency is recorded in the M4
  working document after the publication commit.

### 52.7 Status, limitations and next safe action

Status: the E2.3c1-M4R1 qualification-record closure is complete for the
authorized scope — the installation contract (§0M4.2/§0M4.5 accuracy
corrections + superseding §0M4R1), the M4 working document, this handover
section and the new evidence directory. No executable modification was
necessary; none was made. All production sources, test sources, scripts,
accepted tools, the schema, the frozen validator and ALL historical evidence
remain byte-identical. Binding limitations of §0M4 remain in force
verbatim (GPU device execution intervals + clock error UNAVAILABLE;
SCHEDULED UNAVAILABLE; per-dispatch chains inside MULTI UNAVAILABLE;
parented per-command CPU-fallback TASK records UNAVAILABLE; full-coverage
footage UNAVAILABLE; caller-provenance authentication UNAVAILABLE; async MoE
observation UNAVAILABLE; trunk IQ2 projection coverage T=0 excluded). No
self-acceptance. Next safe action: STOP for independent review. Do not
begin M5. M5: NOT STARTED. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.

### 52.8 Verified push record (M4R1)

The M4R1 closure commit
`7a9a0ae73ab0271053d9117e2d64cb068a7e26ed` ("E2.3c1-M4R1:
qualification-record closure (contract §0M4R1 + §0M4 accuracy corrections +
unmodified-campaign evidence run)") contains the amended installation
contract (§0M4.2/§0M4.5 accuracy corrections + superseding §0M4R1), the
updated M4 working checkpoint document, this handover §52 (52.1–52.7) and
the new evidence run `run-20261217T090353Z` (324 files; ignored *.log
files force-staged per the existing convention — no ignore rule modified).
After that push, local HEAD, the `fork/feature-C30E-CCTV` tracking reference
and `git ls-remote fork refs/heads/feature-C30E-CCTV` were verified equal at
`7a9a0ae73ab0271053d9117e2d64cb068a7e26ed`. Post-commit verification: the
unmodified protected-path checker re-run against the M4R1 baseline
`361f56687f3021b63e36941890823c6f960e56f2` PASSED (committed range +
worktree); an isolated committed-tree extraction (`git archive` of the
closure commit) matched every bound source/tool/document hash in
bindings.txt and re-verified the evidence manifest (322 OK / 0 FAILED) from
the extraction. This record commit itself is pushed and re-verified so the
remote HEAD equals the final local SHA. Next safe action: stop for
independent review (§52.7). Do not begin M5.
M5: NOT STARTED. Critical-path eligibility: UNKNOWN. Recoverable-time
eligibility: UNKNOWN.

## 53. E2.3c1-M5A — Real Metal Command Observation

### 53.1 Authorization, baseline and preserved acceptance

Assignment E2.3c1-M5A explicitly authorized bounded model-free real Metal
execution and supplied the independent M0–M4R1 acceptance record. Before any
M5A change, branch `feature-C30E-CCTV`, local HEAD, the tracking reference and
actual `fork` remote HEAD were all
`f4ba560ec1432332784aeb029f891318a07c8227`. M0–M4R1 were not reopened. The
worktree held only unrelated pre-existing untracked artifacts. No model was
loaded, no inference or service ran, and no protected production source was
modified. Environment: Apple M4 (10-core built-in GPU, Metal 4), arm64, macOS
27.2.1 (26B131), SDK 27.2, Apple clang/clang++ 21.0.0.

### 53.2 Genuine execution route and linkage

The additive `c/tests/test_qwen36_cctv_m5a_live.c` follows the accepted M4
model-free boundary route through the unmodified `qwen36.c`, typed adapter,
recorder and frozen validator, but links the genuine unmodified
`backend_metal.mm` instead of a stub. Registered page-aligned IQ2_XXS weights
are released before host free. GEMV uses `q36_iq2_xxs_metal_try`; two-slice
MULTI uses `q36_iq2_xxs_metal_multi_w`; genuine caller settlement uses
`q36_e1_v2_accept`. The real backend object and executable each define exactly
one `_coli_iq2_gemv_outcome_traced` and one
`_coli_iq2_multi_outcome_traced`; no stub satisfies either. Executable SHA256
`f9a140295c7b8321262ed87fe253092f21bd4c7fb70433a1b39c4d9657c53b13`;
backend object SHA256
`e4c77e3e2421d9736ead5a329d488bed7e8ffc19674361eb16482a9ccb9a65d1`.
Contract §0M5A records the binding design and scope.

### 53.3 Real GEMV and MULTI qualification

Evidence directory:
`docs/experiments/evidence/C30E_E2_3C1_M5A/run-20261217T125154Z`.
The real GEMV and real two-slice MULTI each emitted ENCODE -> COMMIT ->
COMPLETED -> PUBLISHED -> CONSUMED from genuine backend facts, settled exactly
at the caller read boundary and finalized with clean recorder scope. Both are
frozen-validator COMPLETE_FOR_PROFILE: 63 dimensions evaluated, 0 unqualified,
implemented dimensions valid and completeness established. A second fresh-
process GEMV is independently qualified and its output is byte-identical.

Independent CPU integer IQ2 references were derived before Metal execution.
GEMV normalized maximum absolute error is 9.60968626e-08; MULTI slices are
9.60968626e-08 and 7.87063571e-08 (tolerance 1e-5, all finite). Runtime OFF/ON
used the same executable and input: outputs and references are byte-identical,
return statuses match, and E1 submitted/completed/published/consumed accounting
is 8/8/8/8 for GEMV and 16/16/16/16 for two-slice MULTI. Discarded and
completed-unpublished are zero; no stale E1 operation remains. This is real
model-free Metal command execution, NOT Qwen model inference.

### 53.4 Bounded overhead observation

Six equivalent OFF/ON process pairs each ran two warmups plus eight measured
GEMV operations (48 measured samples per mode; ten commands per ON forward).
OFF min/median/mean/stdev/max ns =
189000/209000/229895.833/56014.147/419000; ON =
186000/209000/227916.667/59381.147/407000. Observed mean ON/OFF ratio is
0.991391029; paired-delta stdev is 56,638.642 ns. ON collection/validation mean
is 3,556,666.667 ns with stdev 2,046,022.939 ns. Initialization and all raw
paired samples are in `overhead-summary.txt` and `overhead/`. These are bounded
host-visible model-free observations, not GPU-kernel or production inference
durations. Production overhead, throughput, critical-path eligibility and
recoverable-time eligibility remain UNKNOWN.

### 53.5 Resources, regression and integrity

Actual positive-run allocation evidence: aggregate_bound=1,581,712 bytes against
the 67,108,864-byte aggregate ceiling; recorder=524,432, sink=523,776,
context=8,864, evidence=496 bytes, recorder_limit=1,048,576. Capacity remains
805 CPU + 160 GPU = 965 planned events, 16 commands per eligible forward, two
eligible forwards, 1024 physical / 1023 usable ring slots, single-producer
ownership and reserved terminal capacity. The overhead runs use ten commands in
one forward. Allocation fields are not evidence-directory storage sizes.

The unmodified M4R1 campaign ran ONCE nested inside this bundle: 317/317 status
records exit 0, preserving accepted compile-OFF/profile, caller, adapter,
validator, placement and sanitizer controls. M5A has 31/31 status records exit
0. Protected paths, explicit protected production diffs and historical evidence
diffs passed. The scoped verifier reports 400 OK / 0 FAILED across bound sources
and the 383-entry evidence manifest. Manifest SHA256:
`78f3bb81837d1a80043508b80ea5cc6b033228ad516bdd3967091f35248d456b`.
Isolated committed-tree verification and the push record are appended only
after their actual execution.

### 53.6 Limitations and next safe action

GPU device-side intervals and qualified GPU/host clock error: UNAVAILABLE.
SCHEDULED: UNAVAILABLE. Per-dispatch lifecycle chains inside MULTI: UNAVAILABLE.
Parented per-command CPU-fallback TASK records: UNAVAILABLE. Whole-request/
full-profile coverage: UNAVAILABLE. Caller-provenance authentication:
UNAVAILABLE. Async MoE observation: UNAVAILABLE. Trunk IQ2 projection coverage:
T=0. Live coverage applies only to the operations genuinely executed and
witnessed. No M5B, C31, optimization or self-acceptance. Next safe action after
publication: STOP for independent review. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.

### 53.7 Isolated-tree and verified push record

Publication commit `260b1b9f73fe91179c592a1b08168442a3b2b9ed`
("E2.3c1-M5A: qualify real Metal command observation") was pushed to
`fork/feature-C30E-CCTV`; actual remote HEAD was verified equal to local HEAD.
A fresh `git archive` extraction of that commit verified all bound source hashes
and the complete evidence manifest: 400 OK / 0 FAILED (383 manifest entries plus
17 bound source files). Manifest SHA256 remains
`78f3bb81837d1a80043508b80ea5cc6b033228ad516bdd3967091f35248d456b`.
This documentation-only record commit preserves the verified result without
changing any qualification artifact. Next safe action: STOP for independent
review. No self-acceptance. No M5B or C31. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.

## 54. E2.3c1-M5B — Live Qwen Computational Camera Qualification (blocked)

Assignment baseline `5eae4837c78179f91738c5aecbe7f4258d7982dd` was verified at
local HEAD, tracking reference and actual remote HEAD. Assignment-supplied
M0–M5A acceptance was preserved. The existing canonical Qwen3.6-35B-A3B
UD-IQ2_XXS model and camera-enabled production binary were used; no model or
protected production source changed.

Exactly four full model-launch attempts were used. Initial OFF and timed ON
attempts reached load timeouts before READY. The bounded-cache OFF request and
final debugger-assisted ON request completed real two-token inference with
identical bytes `0a0a3c7468696e6b3e`, but this is not model-state equivalence
and no comparable ON timing arm exists. The successful ON E1 report was CPU-only
with zero GPU submitted/completed/published/consumed units in prefill and decode;
real-inference GEMV and MULTI are unobserved.

The additive read-only LLDB extraction route reached the genuine finalized-
evidence release boundary, but its first callback omitted `import lldb`, so no
immutable evidence was obtained. The import was then corrected and a no-model
import check passed; the corrected callback has NOT been exercised in a model
run. With the launch budget exhausted, no further inference was attempted.
Frozen-validator, command lifecycle, capacity/allocation, closure and coverage
claims are UNAVAILABLE. M5B is BLOCKED, not accepted. The scoped blocked-record
bundle is `docs/experiments/evidence/C30E_E2_3C1_M5B/run-20261217T164906Z` and
working record `docs/experiments/C30E_E2_3C1_M5B_WORKING.md`; contract §0M5B
records the same limits. Any new launch, Metal registration experiment or
corrected-callback validation needs separate authorization. STOP for independent
review. No optimization, C31 or self-acceptance. Critical-path eligibility:
UNKNOWN. Recoverable-time eligibility: UNKNOWN.

## 55. E2.3c1-M5BR1 — Metal Runtime and Evidence Extraction Closure (partial)

Baseline `1f38f5b036b0a792d85cd5d326db5d0dba6c8516` was verified locally, at the
tracking ref and actual remote. The production runtime root cause was confirmed:
IQ2 Metal enablement without zero-copy registration leaves target inference on
CPU. The corrected profile binds mapping/registration, batching, fuse-off and
accepted exclusions. Previous pre-READY timeout causes remain unresolved beyond
logged resource correlation.

Safe LLDB extraction now exports only pointer-free logical evidence and scalar
metadata. The model-free gate extracted 17 events byte-identically to finalized
M5A evidence, reconciled lifecycle/order/allocation, passed the unchanged frozen
validator COMPLETE_FOR_PROFILE and rejected missing/truncated/malformed inputs.
The mandatory prelaunch gate passed before any model launch.

Exactly two model launches were consumed. ON completed real Qwen inference with
78 zero-copy ranges (5,399,347,200 bytes), positive prefill/decode GPU accounting
and no fallback. Final extraction yielded 889 events and 32 admitted commands
(16 per forward), all ENCODE/COMMIT/COMPLETED/PUBLISHED/CONSUMED: 29 GEMV and 3
MULTI. Aggregate allocation bound was 1,581,712 bytes with clean closure. The
frozen validator reports COMPLETE_FOR_PROFILE (63 dimensions, zero unqualified);
expectation/provenance independence remains for independent review.

OFF registered identically and produced byte-identical E1 accounting lines, but
the buffered-stdout/select watchdog failed to preserve DONE/output bytes. The
driver was corrected to unbuffered reads without a third launch. OFF/ON output,
token and timing comparison and full-state equivalence are UNAVAILABLE. Status
is PARTIAL, not complete noninterference qualification. Evidence:
`docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-20261217T180122Z`; working record
`docs/experiments/C30E_E2_3C1_M5BR1_WORKING.md`; contract §0M5BR1. STOP for
independent review. No self-acceptance, optimization or C31. Critical-path and
recoverable-time eligibility: UNKNOWN.

## 56. E2.3c1-M5BR2 — Qualification Closure

Baseline `b18eab13a9e3806385de21281d911424ba759000` was verified locally, at the
tracking ref and actual remote. Accepted production, Metal and bounded-camera
implementations and all historical evidence remained unchanged. The assignment
authorized focused qualification tooling, documentation/evidence and at most two
additional model launches.

F01 is closed with an explicit provenance limit. The independent 17-event
model-free fixture passes the frozen validator COMPLETE_FOR_PROFILE (63
dimensions, zero unqualified); extracted/fixture blobs remain identical. The
889-event plan binds 729 TASK + 160 GPU events and 242 parents to source and the
request profile, but exact route-dependent GEMV/MULTI ordering is not
independently predicted. With independence assertions cleared, the frozen
validator reports INDETERMINATE with unqualified mask 9
(IDENTITY|RELATIONSHIP), not COMPLETE_FOR_PROFILE. Missing-event, wrong-task,
wrong-parent, wrong-order and incomplete-settlement controls are detected.
All six preserved validator iterations remain untouched.

F02 passed 12 deterministic synthetic protocol controls. The driver now uses
unbuffered deadline-aware framed reads, exact payload lengths, identity/length
validation, bounded watchdog termination and incremental raw/parsed evidence
preservation on success and failure. Coalesced records, fragmented lines and
payloads, delay, EOF/truncation, malformed lengths/identities and missing DONE
are covered.

The mandatory gate passed before launch. Exactly two direct-driver model
launches completed: OFF then ON, each two generated tokens with bytes
`0a0a3c7468696e6b3e`, DONE and exit 0. Only C30E_CCTV differs in their recorded
environments. Both registered 78 ranges / 5,399,347,200 bytes and have identical
positive E1 GPU accounting with zero fallback/discard/pending work. Output bytes
also match M5BR1 ON. Token identities and full numerical/KV/recurrent-state
equivalence remain UNAVAILABLE. Timing from one pair is descriptive only, not a
statistically reliable overhead claim. Accepted M5BR1 footage supplies genuine
camera extraction qualification; no debugger launch was added.

Evidence: `docs/experiments/evidence/C30E_E2_3C1_M5BR2/run-20261217T215734Z`;
working record `docs/experiments/C30E_E2_3C1_M5BR2_WORKING.md`; contract
§0M5BR2. All prior unavailable dimensions, the 965-event plan, cap, two-forward
limit, single producer and 64 MiB ceiling remain. STOP for independent review.
No self-acceptance, optimization or C31. Critical-path and recoverable-time
eligibility: UNKNOWN.

## 57. E2.4A — Footage Export and Interpretation Architecture Contract

Baseline `0d916df1fdf9912cd6bdfd71dcae90344d0b7164` was verified locally, at the
tracking ref and actual remote `fork/feature-C30E-CCTV` before work. Only this
append-only entry and the new proposed contract
`docs/experiments/C30E_E2_4A_FOOTAGE_EXPORT_CONTRACT.md` changed; no production
source, recorder, schema, validator, capture adapter, existing qualification
tooling or historical evidence was modified.

The contract defines the standalone deterministic offline export architecture
for accepted Computational CCTV footage: explicit role/digest-bound inputs and
fail-closed authority binding, a typed schema/layout descriptor with no native
C ABI assumptions, a single immutable interpretation model and four traceable
outputs (A canonical JSON, B Markdown review, C default no-time ordinal SVG
with gated future Chrome Trace only, D canonical JSONL ledger). It fixes
observed/source-derived/inferred/unknown evidence classes, temporal and
relationship non-fabrication rules, six coverage layers, allowlisted output
fields, resource/privacy/hostile-evidence policies, atomic four-file
publication, a requirement-to-fixture qualification matrix using the committed
17-event fixture, 889-event M5BR1 footage, M5BR2 corrected canonical result and
historical/negative evidence, retained-evidence examples, and the proposed
E2.4B/C/D decomposition with protected paths and stop conditions.

Preserved limitations: 889-event plan remains canonical INDETERMINATE with
unqualified mask 9 (IDENTITY|RELATIONSHIP) from M5BR2 F01; M5BR1 r1–r6 remain
historical and r6 cannot supersede it; the independent 17-event fixture remains
COMPLETE_FOR_PROFILE; 3,902 E1 GPU commands vs 32 camera-admitted commands
(with 16/forward, 2 forwards, 965 plan, single producer, 64 MiB capture ceiling)
are kept distinct; whole-request coverage, GPU device intervals, clock error,
SCHEDULED state, per-dispatch MULTI chains, parented CPU-fallback tasks,
caller-provenance authentication, critical-path eligibility and recoverable-time
eligibility remain UNAVAILABLE/UNKNOWN. No model launch, Metal execution,
LLDB, network, validation rerun, optimization or C31 work occurred. This is a
proposed contract only, not implemented or self-accepted. STOP for independent
architectural review, including open decisions D1–D12 (attestation authoring,
SVG alternative vs trace, qualified-time gate, scope context, layout descriptor
approval, resource budgets).

## 58. E2.4B — Canonical Footage Decoder and Structured Export

Baseline `dbaa447133778f57ef551766f0105dfe98fde3e2` was verified locally, at
the tracking ref and actual remote `fork/feature-C30E-CCTV`. The binding
independent-review amendment (F01–F06, D1–D12) was appended to
`docs/experiments/C30E_E2_4A_FOOTAGE_EXPORT_CONTRACT.md` before implementation.
It corrects findings to `findings_written` with total/truncated unavailable,
the positive.log length to 26,445 bytes, distinct identity counts to
729/160/243/32/275, the reservation-vs-completed numerical comparison,
metadata field compatibility and pinned descriptor/attestation authority.

Implemented standalone Python 3 stdlib tooling under `c/tests/c30e_cctv_export/`
and `c/tests/c30e_cctv_export_descriptors/`, plus
`c/tests/test_c30e_cctv_export.py`. No production source, Makefile, recorder,
schema, validator, capture adapter, existing qualification tool, historical
evidence, model, prompt or credential was changed. No model launch, Metal
execution, LLDB, network, service, optimization or C31 work occurred.

The exporter consumes explicit pinned roles, verifies detached descriptor and
bindings digests, decodes bounded fixed-width records with an approved layout
descriptor, binds reviewed canonical/historical attestations by subject digest,
and renders exactly `footage.json` and `ledger.jsonl` from one immutable model
through staged, fsynced, atomic two-file publication. Failures leave no target.
No Markdown/SVG, trace, second validator or semantic reclassification exists.

Evidence `docs/experiments/evidence/C30E_E2_4B/run-20261218T005619Z` records
44/44 passing focused controls, retained 889 and 17 exports, descriptors,
attestations, resource observations and an evidence manifest. The 889 subject
exports canonical INDETERMINATE mask 9 with six non-overriding historical
attestations; the independent 17 subject exports COMPLETE_FOR_PROFILE. Peak
child RSS 41,680,896 bytes and managed workspace estimate 1,952,896 bytes are
within the approved offline targets; 64 MiB capture ceiling remains unchanged.

All binding limitations are preserved: 965 plan, 16-command cap, two-forward
limit, single producer, 64 MiB capture ceiling, GPU device intervals/qualified
clock error/SCHEDULED/per-dispatch MULTI chains/whole-request coverage
UNAVAILABLE, critical-path and recoverable-time eligibility UNKNOWN. Parent
containment is not dependency, logical envelopes are not occupancy, and caller
attestations are unauthenticated integrity-bound assertions. Working record:
`docs/experiments/C30E_E2_4B_WORKING.md`. STOP for independent review. No
self-acceptance, E2.4C/D, E2.5, E3, C31 or optimization.

## 59. E2.4BR1 — Export Integrity Closure

Baseline `c614e31a9c00295e29ec07ac947dd471e58cbc71` was verified locally, at
the tracking ref and actual remote `fork/feature-C30E-CCTV`. Four findings
were reproduced and corrected:

- **F01:** scope-context input entry preserved exact 468-byte / `e8ea3489…`
  bytes (previously length 0 / `4fecc74c…`). CLI preparation now reads each
  role once and carries verified bytes/metadata through the pipeline;
  historical/canonical byte lengths and digests are propagated consistently.
- **F02:** all diagnostic paths (duplicate JSON keys, float/constant tokens,
  unknown metadata/extraction fields/keys, label policy, unknown subject
  identifiers, invalid numeric values, non-ASCII/detached-digest mismatch)
  now emit fixed error codes with trusted identifiers only; sentinel controls
  prove no rejected content is disclosed.
- **F03:** `MAX_EVENTS=965`, `MAX_EVENT_FILE_BYTES=965*512`,
  count×record-size checked pre-allocation, `MAX_HISTORICAL_ATTESTATIONS=8`,
  aggregate input checks before reads, 64 MiB capture ceiling unchanged. Real
  boundary controls: 965-record acceptance and 966-record rejection.
- **F04:** ledger meta record is explicitly `record_kind=ledger_meta`,
  preserves canonical classification/code, evaluated/interrupted/unqualified
  dimension masks and names, findings availability, source/binding info,
  coverage authority consistent with footage.json, conservation authority,
  limitations and evidence classes. Extended cross-output checks and one
  observation line per source event in exact order are enforced.

Evidence: `docs/experiments/evidence/C30E_E2_4BR1/run-20261218T014754Z`
(58/58 controls passing). 889 export_id changed
`1b0f275c…` → `6c42e916…` because the previous input binding was incorrect
(documented in the working record); the 17 subject export_id is unchanged.
No historical artifacts, production sources, Makefile, recorder, schema,
validator or E2.4B artifacts were modified. No model launch, Metal execution
or C31 work. STOP for independent review.

## 60. E2.4BR2 — Ledger Binding and Cross-Output Integrity Closure

Baseline `302c22619688599fff2d885da9c558fe76517de0` was verified locally, at
the tracking ref and actual remote `fork/feature-C30E-CCTV`. Five independently
reproduced contradictions were newly rejected by cross_check: (A) dimensions_interrupted_mask=32,
(B) observed_records.events=1, (C) source_binding.descriptor_sha256=zeros,
(D) first event record_kind=other_observation, (E) final historical attestation
does_not_override_canonical=false.

Ledger meta now carries standalone verified input bindings (`inputs`: role,
instance, media_type, byte_length, sha256) derived from the shared model; the
same roles/instances/lengths/digests appear in footage.json. footage.json
outputs are byte-identical to retained E2.4BR1 outputs; ledger.jsonl hashes
changed only due to the authorized binding correction (new top-level `inputs`
field). Test 57 ineffective self-comparison replaced; mutation controls 59–64
and a standalone input-digest control prove the five rejections; publication
failure blocks the output. Resource-description precision corrected in the
E2.4BR1 record (aggregate checks run after bounded reads, worst-case bound
5,749,248 bytes). Controls 67/67 passing; 889 export_id unchanged
6c42e916…; 17 export_id unchanged 88837f45…. Evidence:
`docs/experiments/evidence/C30E_E2_4BR2/run-20261218T032225Z`. E2.4C/D, E2.5,
E3, C31 and self-acceptance not authorized.

## 61. E2.4BR3 — Structural Publication Integrity Closure

Baseline `7945055a39da5c6f0a8d2ca2b3cf54f890aa42d9` was verified locally, at
the tracking ref and actual remote `fork/feature-C30E-CCTV`. Seven independently
reproduced mutations — (A) ledger unqualified_names=[], (B) ledger
completeness_established=True, (C) ledger findings_total=332, (D) GPU
duration_claim=42, (E) historical export_id=zeros, (F) historical record_kind
=gpu_observation, (G) footage inputs[0].sha256=zeros — were all rejected by a
complete structural cross_check (full-object equality against the single shared
model; canonical serialization; per-layer failure codes). 14 new focused controls
(tests 68–81) cover all seven plus nested-field removal, unexpected-field
addition, envelope-metadata, unavailable-timing-semantics and contradictory
historical-content mutations, and publication failure for fabricated duration
and incorrect footage digest. Controls 81/81 passing. Both retained exports
byte-identical to E2.4BR2 (889 footage
1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af; 889 ledger
026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0; 17 footage
707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc; 17 ledger
30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e). Both export
identities unchanged. Evidence:
`docs/experiments/evidence/C30E_E2_4BR3/run-20261218T034801Z`. E2.4C/D, E2.5,
E3, C31 and self-acceptance not authorized.

## 62. E2.4BR3R1 — Exact Serialization Closure

Baseline `cd99dfe50d4da5ead1e5171b893622f2a13f7945` verified locally, at the
tracking ref and actual remote `fork/feature-C30E-CCTV`. Five independently
reproduced serialization-gap findings (completeness_established: false→0;
does_not_override_canonical: true→1; classification code: 0→false; LF→CRLF;
final LF removed) were all rejected by a byte-exact serialization gate comparing
actual ledger bytes against canonical serialization of independently constructed
expected objects, including exact LF delimiters and exact final-newline
enforcement. Five new controls (tests 82–86) cover each finding. Controls 86/86
passing; exports regenerated in disposable storage; hashes verified
byte-identical against the committed E2.4BR3 manifest (889 footage
1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af; 889 ledger
026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0; 17 footage
707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc; 17 ledger
30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e). Both export
identities unchanged. No large output files retained. Evidence:
`docs/experiments/evidence/C30E_E2_4BR3R1/run-20261218T041512Z`. E2.4C/D, E2.5,
E3, C31 and self-acceptance not authorized.

## 63. E2.4C — Human-Readable Footage and Sequence Visualization

Baseline `136a47b47a926cae9db104d3964148ecc051b108` verified locally, at the
tracking ref and actual remote `fork/feature-C30E-CCTV`. Atomic publication
extended from two files to exactly four (footage.json, review.md,
sequence.svg, ledger.jsonl) from the single canonical model, with per-output
caps (134,217,728 / 67,108,864 / 67,108,864 / 134,217,728) and combined cap
268,435,456, preserving staging, fsync, read-back, atomic rename,
existing-target refusal and failure cleanup. Output B implements the
deterministic eight-section Markdown template with full Markdown-context
escaping; output C implements the deterministic no-time-axis ordinal SVG
with prominent `NO TIME AXIS — ORDER/LIFECYCLE VIEW ONLY` heading, exact
record_ref marks for every supplied event, observed GPU states only,
deterministic XML metadata and a strict element/attribute policy. Contract-aware
B/C verification (`formats.py`) is grounded in the shared model, never
re-decodes evidence and is not a second validator; cross-format checks run
inside the publication unit. Trace requests are refused with
`CLOCK_QUALIFICATION_REQUIRED`; trace.json not implemented. Controls 117/117
passing (86 preserved baseline + 31 new focused format controls). Both
retained A/D outputs regenerated byte-identically (889 footage
1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af; 889 ledger
026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0; 17 footage
707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc; 17 ledger
30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e); both export
identities unchanged. Retained B/C examples and compact qualification records
at `docs/experiments/evidence/C30E_E2_4C/run-20261218T050421Z`; working record
`docs/experiments/C30E_E2_4C_WORKING.md`. E2.4D, E2.5, E3, C31 and
self-acceptance not authorized.

## 64. E2.4CR1 — Human-Readable and Visual Output Integrity Closure

Baseline `ec5890ea11a8362a81a3a7c411815364ab23c7fa` verified locally, at the
tracking ref and actual remote `fork/feature-C30E-CCTV`. All five independent
review mutations (F01 contradictory coverage status, F02 appended raw HTML,
F03 per-mark state substitution, F04 per-mark record-reference corruption,
F05 out-of-canvas mark placement) were reproduced as incorrectly accepted on
the committed baseline. Root-cause correction rewritten in
`c/tests/c30e_cctv_export/formats.py`: output B is now verified by
line-by-line comparison against a contract template projection reconstructed
independently from the canonical model (values bound to their semantic
context; added/omitted/contradictory content rejected; any raw `<` rejected);
output C verifies every mark against its own source event (record index, byte
offset/length, family, own observed state, containment relation), the
deterministic lane/ordinal mark sequence, in-canvas visibility, and
model-grounded text/metadata/title content. Renderers unchanged; B/C outputs
byte-identical to committed E2.4C evidence. Controls 128/128 passing (86
baseline + 31 E2.4C + 11 new E2.4CR1, including F01–F05 regressions with
intended diagnostic reasons and B/C publication failure controls leaving no
target or staging). A/D remain byte-identically pinned for both subjects;
export identities unchanged. Post-correction repro rejects all five findings;
baseline-worktree repro records the pre-correction acceptance. Evidence:
`docs/experiments/evidence/C30E_E2_4CR1/run-20261218T053554Z`; working record
`docs/experiments/C30E_E2_4CR1_WORKING.md`. E2.4D, E2.5, E3, C31 and
self-acceptance not authorized.

## 65. E2.4CR2 — Complete SVG Document Integrity Closure

Baseline `8fb06f7d00997b54e05c6bd474799b2eaa12386e` verified locally, at the
tracking ref and actual remote `fork/feature-C30E-CCTV`. All eight independent
residual mutations (A stylesheet-hidden marks, Apub through the real
publication mechanism, B namespace removed, C namespace replaced, D extra
shape in a mark group, E tail text injection, F containment polygon moved
outside the viewBox, G heading moved outside the viewBox, H XML comment with
privacy sentinel) were reproduced as incorrectly accepted on the committed
baseline. Root-cause correction adds a comprehensive closed-document
verification layer in `c/tests/c30e_cctv_export/formats.py`: an independent
expected document projection is constructed from the canonical model plus the
fixed E2.4C presentation contract (renderer never used as oracle; projection
verified byte-identical to frozen legitimate artifacts for both subjects) and
compared node-by-node — namespace, hierarchy, ordering, multiplicity, complete
attribute sets, text/metadata/titles/descs, tail text, fixed stylesheet,
canvas and absolute lane geometry, mark geometry, record references,
containment polygons, legend/annotations, plus finite/bounded coordinate
policy and recording-TreeBuilder accounting for parser-discarded comments and
processing instructions. Renderers unchanged; all eight A/B/C/D hashes and
both export identities preserved. Controls 132/132 passing (128 preserved +
41-mutation bounded matrix across both subjects + hidden-marks and comment
publication controls leaving no target/staging). Post-correction repro rejects
all residual findings with precise structural diagnostics. Evidence:
`docs/experiments/evidence/C30E_E2_4CR2/run-20261218T055311Z`; working record
`docs/experiments/C30E_E2_4CR2_WORKING.md`. E2.4D, E2.5, E3, C31 and
self-acceptance not authorized.

## 66. E2.4CR2R1 — Canonical SVG Serialization Closure

Baseline `1edd5934e520ebfd3374909121fc72b0d32e711a` verified locally, at the
tracking ref and actual remote `fork/feature-C30E-CCTV`. Three independent
serialization-gap mutations were reproduced as incorrectly accepted on the
committed baseline: A additional unused namespace declaration
`xmlns:unused="urn:PRIVATE_SENTINEL"` (also accepted through the real
`CLI.publish` mechanism, publishing a mutated SVG), B additional trailing LF
after the canonical SVG, C first `NO TIME AXIS` replaced with the numeric
character entity `&#78;O TIME AXIS`. Root cause: the closed-document verifier
compares parsed XML structures, and XML parsing discards or normalizes these
serialization content (parser consumes unused namespace declarations; bytes
after the root element are not retained; equivalent character entities decode
to the same parsed value). Root-cause correction in
`c/tests/c30e_cctv_export/formats.py`: `check_svg` computes the existing
independent projection `_expected_svg_bytes(model)` once, reuses it for the
structural comparison, and adds a final canonical serialization gate requiring
byte-exact agreement between the artifact and the projection
(`svg_serialization_mismatch`), applied only after every structural and
semantic check so their precise diagnostics are preserved. No
mutation-specific rules, no new parser/decoder/validator, renderer unchanged.
Controls 134/134 passing (132 preserved + tests 47–48: serialization
mutations A/B/C rejected for both subjects; mutation A refused through actual
publication leaving no target and no staging residue). Structural diagnostics
for the E2.4CR2 mutations unchanged (not shadowed by the gate). Positive
acceptance preserved for both subjects; all eight A/B/C/D hashes and both
export identities unchanged and deterministic across repeated renders
(889 footage
1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af; 889 ledger
026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0; 889 review
28d4f42dc789b671a460dbd0c11f15eadad6b953295f2e64d465d557b013f01d; 889 svg
f60378cc101533819ec3ce278bf0425d67692c7215d3603640504631d471b426; 17 footage
707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc; 17 ledger
30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e; 17 review
0316ca01a7d91ebda7d5345eb689a3492a8b4327a8eda542d25db949c453988b; 17 svg
05bc205e88d8a5ecd3be9a78a55711a3f678a535ca4ee7c4d91877ef56bd8615). Evidence:
`docs/experiments/evidence/C30E_E2_4CR2R1/run-20261218T075406Z`; working
record `docs/experiments/C30E_E2_4CR2R1_WORKING.md`. Trace export remains
CLOCK_QUALIFICATION_REQUIRED; critical-path and recoverable-time eligibility
UNKNOWN. E2.4D, E2.5, E3, C31 and self-acceptance not authorized.

## 67. E2.4D — Footage Export Hardening and Full Qualification

Baseline `3bc9fec07391c58637f33881118baade0e2d38d3` verified locally, at the
tracking ref and actual remote `fork/feature-C30E-CCTV`. Qualification-only,
additive campaign; no production change, model launch, Metal execution, LLDB,
network, live recorder/service, optimization, clock calibration, Perfetto,
E2.5, E3 or C31. Accepted findings were not reopened: the 134 accepted
controls are reused unchanged and are not duplicated to raise the count.

New authorized tooling and controls: `c/tests/e24d_independent_check.py`
(read-only independent cross-format qualification checker — does not import
the exporter package, does not invoke `cross_check`/`cross_check_all`, is not
a second production validator or publication authority; 14 obligations per
subject including every record reference resolving to the exact source record
bytes with matching identity and lifecycle-state fields);
`c/tests/e24d_campaign.py` (campaign runner producing the matrix, coverage
matrix, mutation corpus, privacy/execution audits, resource report, atomic
publication results, independent reconciliation and evidence manifest);
`c/tests/test_c30e_cctv_export_e24d.py` (55 new bounded controls).
Controls 189/189 passing, 0 failures/errors/skips (134 preserved + 55 new).
Complete Q01–Q17 matrix PASS (17/17) and all twelve contract §10.3 focused
control groups PASS. Deterministic enumerated hostile/malformed corpus: 18
mutations, all with expected outcomes, no crash/partial output/leak; unknown
lifecycle codes stay `UNKNOWN_CODE_n`. Synthetic lifecycle corpus qualified
TASK states 1–11, GPU states 1–9 and refusal reasons 0–7 with CPU_DIRECT /
CPU_RECOMPUTED / GPU_COMPLETED / GPU_DISCARDED, ERROR / DISCARDED / REFUSED
distinct and no settlement, interval, duration or scheduling claim asserted;
zero vs non-zero host fields, `gpu_time_valid=1`, non-zero
`host_scheduled_ns`, logical task envelope, reservation-timestamp role and
zero/non-zero parent identity all qualified without temporal fabrication.
Privacy audit instrumented `builtins.open` during a genuine export: five
forbidden neighbouring files were never opened, the evidence directory was
never enumerated, and the sentinel reached no artifact, stream or diagnostic.
Execution-boundary audit: static token audit of the exporter implementation
modules clean, no production linkage, runtime control shows no subprocess and
no socket during a real export, trace export still refused with
CLOCK_QUALIFICATION_REQUIRED. Resource qualification used the accepted
binding profile (965 events, 512-byte records, 494,080-byte event file, 16
GPU commands per forward, two forwards, single producer, unchanged
67,108,864-byte capture ceiling; the superseded 65,536-event proposal was not
restored): fresh bounded child processes report their own
`getrusage(RUSAGE_SELF).ru_maxrss` and wall time with correct per-platform
unit handling — 889 peak RSS 57,098,240 bytes, managed workspace estimate
1,952,896 bytes, 0.133 s; 17 peak RSS 32,014,336 bytes, managed workspace
estimate 36,736 bytes, 0.004 s; both within the 16 MiB managed-workspace and
128 MiB RSS targets; the capture ceiling is kept separate from the offline
exporter budgets. Atomic publication campaign: ten deterministic scenarios
(success, existing target, invalid destination, write failure for each of the
four outputs, fsync failure, rename failure, cross-format verification
failure) — every refusal left no published target and no staging residue, the
existing target was untouched, protected inputs unchanged. Retained evidence
campaign across different temp dirs, cwd, input paths and TZ/LC_ALL/HOME: all
eight A/B/C/D hashes and both export identities unchanged (889 footage
1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af; 889 ledger
026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0; 889 review
28d4f42dc789b671a460dbd0c11f15eadad6b953295f2e64d465d557b013f01d; 889 svg
f60378cc101533819ec3ce278bf0425d67692c7215d3603640504631d471b426; 17 footage
707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc; 17 ledger
30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e; 17 review
0316ca01a7d91ebda7d5345eb689a3492a8b4327a8eda542d25db949c453988b; 17 svg
05bc205e88d8a5ecd3be9a78a55711a3f678a535ca4ee7c4d91877ef56bd8615; identities
6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98 and
88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200); all six
889 historical attestations preserved and non-overriding; inputs verified
immutable. Evidence:
`docs/experiments/evidence/C30E_E2_4D/run-20261218T091556Z`; working record
`docs/experiments/C30E_E2_4D_WORKING.md`. Component-tier synthetic
qualification was used only where pinned admission legitimately blocks
end-to-end synthetic admission; no canonical authority pin was created. Every
previously accepted limitation is preserved, including 3,902 E1 commands being
a different population from the 32 admitted commands, unavailable whole-request
coverage, GPU device intervals, GPU clock error, per-dispatch MULTI chains,
authenticated caller provenance, findings_total/findings_truncated and full
numerical/KV/recurrent-state equivalence; critical-path and recoverable-time
eligibility UNKNOWN. No performance, optimization or production eligibility
claim is derived from this offline campaign. Qualification is COMPLETE on the
recorded evidence; no self-acceptance. E2.5, E3, C31 not authorized.

## 68. E2.4DR1 — Independent Reconciliation and Qualification Authority Closure

Baseline `0ea598b50e2ccd3702f3932f82e2ccbdfa0716af` verified locally, at the
tracking ref and actual remote `fork/feature-C30E-CCTV`. Qualification-tool
correction campaign only: no exporter implementation file, accepted control,
descriptor, binding, authority pin, historical evidence, contract or
production source was modified; no model launch, Metal execution, LLDB, live
service, clock calibration, optimization, E2.5, E3 or C31.

F01 — all eight independent-review findings were reproduced against the
committed baseline: ledger `subject_classification.unqualified_mask` 9→0 with
contradictory names, ledger event header `task_id`, ledger TASK lifecycle
code/name, SVG `data-state` CREATED→BEGIN, SVG record-reference title offset
0→512, Markdown coverage status UNAVAILABLE→COMPLETE, historical ledger
`export_id`→64 zeroes, and corresponding A/D `record_ref.role` events→stats
were each incorrectly ACCEPTED with 14/14 checks passing. Root cause: the
committed checker compared the artifacts with each other and matched loose
substrings, so two corrupted artifacts that agreed satisfied the obligation.
Structural correction in `c/tests/e24d_independent_check.py`: every
expectation is now derived from the source bytes and the reviewed authority
inputs — the export identity is recomputed from the actual input file digests
through the documented identity derivation; canonical classification, all
dimension masks and mask-name lists, names, eligibility, completeness,
findings semantics and the fixed plus attestation-derived limitation set come
from the reviewed attestations; per-record identity, lifecycle state and
record references come from the source event bytes through a minimal
descriptor-driven reader; Markdown facts are checked inside their own section
and SVG facts inside their own mark. The checker still does not import the
exporter package, does not invoke `cross_check`/`cross_check_all`, does not
invoke the decoder, model builder or any renderer, and is not a second
production validator, interpretation pipeline or publication authority. It now
reports 25 obligations per subject, all passing on both retained subjects, and
rejects all eight findings by their own obligation (A dimension_masks; B/C
a_d_event_agreement; D/E svg_marks_source_grounded; F
markdown_coverage_context; G export_identity_shared + historical_identities;
H record_ref_role_index_offset_size). A 23-case explicitly enumerated bounded
mutation corpus across the obligation classes is rejected case by case.

F02 — the matrix defect was reproduced: supplying `build_matrix()` with SKIP
for every individually referenced control returned PASS for all 17 rows, and
control ranges were recorded as `SEE_RANGE`. Correction in
`c/tests/e24d_campaign.py`: only an actual PASS qualifies a control (SKIP,
FAIL, ERROR, missing, unresolved and ambiguous never qualify); every range is
expanded into exact test identities and an empty expansion is MISSING; the
twelve focused groups use the same discipline; the expected baseline is
enforced before any campaign work and a wrong baseline aborts with no control
run; the control child process exit status and the actual control results are
both checked; resource-target compliance is an explicit verdict outcome; the
protected-path scope is enforced rather than merely recorded; the evidence is
bound to the actual committed range; and the manifest and final verdict are
computed from one authority function so they cannot disagree. Twelve negative
controls exercise the qualification mechanism itself in disposable storage
(deliberately skipped/failed/errored/missing controls, ambiguous identity,
range expansion, focused-group discipline, wrong baseline, non-zero control
process, exceeded resource target, unauthorized changed path, and abort
before work on a wrong baseline). The SKIP-for-everything reproduction now
yields 0/17 rows PASS.

F03 — remaining focused gaps closed: Q08 relationships exercised through the
real decoder and the real model/ledger projection on a synthetic bundle
(self-link preserved verbatim without repair, two-node cycle yielding
exactly one containment fact per parent-bearing record with no transitive
closure or synthesised edge, missing endpoint staying missing with no
invented parent and no derived dependency, zero versus non-zero parent
identities distinct); Q10 conservation facts (non-zero lost/pending/
abandoned and the six dropped_* counters decoded verbatim, saturated
drop_epoch=255 preserved, raw counters carried with
`verbatim_no_exporter_conservation_verdict`, qualified conclusion
NOT_ESTABLISHED_BY_EXPORTER and findings_total/findings_truncated still
unavailable — no conservation success inferred, no attestation manufactured);
Q13 resource boundaries (the aggregate input cap and each per-role limit
enforced by the real preparation path at the accepted boundary and refused one
byte over it with bounded lowered-cap injection, input accounting separating
copied source-role bytes from the complete authority/descriptor/context input
set, and the fixed-per-record managed-workspace estimate documented as an
estimate with its coverage and exclusions rather than as a measurement);
Q11 file-access audit strengthened across preparation, rendering and
publication with builtins.open/io.open/os.open/os.stat/os.lstat/os.listdir/
os.scandir/os.walk instrumented and a deliberate calibration control proving
the audit observes a forbidden access, six forbidden neighbouring files never
opened, evidence directory never enumerated, sentinel absent from artifacts,
stdout, stderr and diagnostics.

Controls 221/221 passing, 0 failures/errors/skips (134 accepted unchanged + 55
E2.4D obligations preserved + 32 new E2.4DR1), command `python3 -m unittest
test_c30e_cctv_export test_c30e_cctv_export_formats test_c30e_cctv_export_e24d
test_c30e_cctv_export_e24dr1`. Campaign verdict 16/16 outcomes true
(baseline_match, control_process_exit_ok, controls_ok, q01_q17_complete,
focused_groups_complete, mutation_corpus_clean, privacy_audit_passed,
execution_boundary_passed, atomic_publication_passed,
independent_cross_check_passed, output_hashes_match,
export_identities_match, resource_targets_within_budget,
protected_path_scope_respected, committed_range_bound). Measurements in fresh
bounded child processes (Darwin bytes): 889 source-role input 456,779 bytes,
complete input set 481,415, managed workspace estimate 1,952,896, peak RSS
57,311,232, 0.137 s; 17 source-role input 10,409 bytes, complete input set
26,264, managed workspace estimate 36,736, peak RSS 32,047,104, 0.005 s — both
within the 16 MiB and 128 MiB targets, with the 67,108,864-byte capture
ceiling unchanged and separate. All eight A/B/C/D hashes and both export
identities unchanged; 889 INDETERMINATE mask 9 and 17 COMPLETE_FOR_PROFILE
preserved; all six 889 historical attestations preserved and non-overriding.
Stated residual: under the accepted descriptor the `source_rule` label policy
admits no value, so the real decoder refuses an unlabeled EDGE relationship
observation; the observed/unobserved EDGE distinction is qualified only
through a locally scoped synthetic descriptor variant, explicitly labelled,
with the pinned descriptor asserted unchanged, and no accepted subject carries
an EDGE observation — making it reachable under the accepted descriptor would
require changing a protected descriptor and is not authorized. Evidence:
`docs/experiments/evidence/C30E_E2_4DR1/run-20261218T101015Z`; working record
`docs/experiments/C30E_E2_4DR1_WORKING.md`. Every previously accepted
limitation remains unchanged; critical-path and recoverable-time eligibility
UNKNOWN; trace export CLOCK_QUALIFICATION_REQUIRED. No performance,
optimization or production eligibility claim is derived from this offline
campaign. No self-acceptance. E2.5, E3, C31 not authorized.

## 69. E2.4DR1R1 — Campaign Fail-Closed Authority Closure

Baseline `173a8110087493d321e34a4912bb550539ff26cd` verified locally, at the
tracking ref and actual remote `fork/feature-C30E-CCTV`. Qualification-tool
correction only: the independent reconciliation checker, the exporter
implementation, the accepted descriptors and authority pins, the production
sources, the historical evidence and the previously accepted control
obligations are not modified; no model launch, Metal execution, LLDB,
optimization, E2.5, E3 or C31. Accepted continuity is not reopened: the 221
accepted controls, the 25/25 independent reconciliation of both subjects, the
eight F01 mutations, the accepted F01 and F03 findings, the eight output
hashes, the two export identities, the 14 committed manifest entries, the
authorized committed scope and the accepted EDGE refusal under the pinned
descriptor are carried forward unchanged.

F02 residual A — reproduced against the committed baseline:
`resolve_control("formats.test_01..test_02", …)` incorrectly qualified in all
three scenarios — A1 (test 01 PASS, test 02 SKIP) returned PASS, A2 (test 01
PASS, test 02 missing) returned PASS, and A3 (test 01 ambiguous, test 02
missing) returned PASS. Two root causes confirmed: range expansion derived
the required identities from the executed results, so a required control that
never ran disappeared from the requirement; and the outcome aggregation used
`sorted(outcomes)[0]`, which selects PASS when a non-passing outcome is also
present, while ambiguity inside a range was not detected (a related form
raised an unhandled KeyError instead of failing closed). Structural
correction in `c/tests/e24d_campaign.py`: the complete 231-control required
inventory is now derived statically from the declared test methods of the
four control suites, independently of any execution result; every required
control must resolve to exactly one expected test identity whose executed
outcome is an actual PASS, with MISSING, SKIP, FAIL, ERROR, UNKNOWN and
AMBIGUOUS never qualifying and the most severe non-passing outcome reported;
ranges expand against the required inventory; the two range references are
replaced by the complete explicit 32-identity inventory; and a new
`required_controls_complete` verdict outcome requires every one of the 231
required controls to have been executed exactly once and to have passed. The
corrected mechanism returns SKIP, MISSING and AMBIGUOUS for A1, A2 and A3.

F02 residual B — reproduced against the committed baseline:
`protected_path_scope()` incorrectly permitted `c/tests/e24d_campaign.py.bak`
and modifications inside the already accepted E2.4D and E2.4DR1 historical
evidence directories, because unrestricted prefix matching was applied
uniformly to file and directory authorizations and the directory
authorizations recursively covered earlier evidence trees. Structural
correction: file authorizations are matched exactly (lookalike names, extra
path components and similar siblings are all outside the scope); only the new
`docs/experiments/evidence/C30E_E2_4DR1R1/` tree is authorized and only at its
`run-<timestamp>/<file>` level, so sibling directories, nested trees and
earlier evidence trees are rejected; no dirty tracked path may lie outside the
authorized scope or in the code tree (`protected_dirty_content_absent`); the
tested implementation must be exactly the recorded revision
(`implementation_commit_bound`, derived inside the authority function so it
cannot be asserted independently of its inputs); and the committed handover
content must remain an exact prefix of the current content
(`handover_append_only_respected`). The pre-commit trial run failed closed on
exactly the implementation-binding and dirty-content outcomes, as intended.

Focused qualification — ten new bounded controls (tests 13–22) cover A1, A2,
A3, inventory-derived range expansion, required-inventory completeness,
lookalike filenames, historical evidence directories, unauthorized sibling
directories, exact file authorization with the append-only handover rule and
dirty protected content. The twelve previously accepted campaign-verdict
controls are preserved with their obligations unchanged. Controls 231/231
passing, 0 failures/errors/skips (134 accepted + 55 E2.4D + 42 E2.4DR1),
command `python3 -m unittest test_c30e_cctv_export
test_c30e_cctv_export_formats test_c30e_cctv_export_e24d
test_c30e_cctv_export_e24dr1`.

Campaign verdict — the authoritative function has **19 outcomes** (the
pre-correction function had 15). Correction of an earlier miscount: the
E2.4DR1 handover entry and working record stated "16/16", which did not match
the authoritative function and was wrong; the actual count is taken from
`campaign-verdict.json#/outcome_count`. Outcomes: baseline_match,
control_process_exit_ok, controls_ok, required_controls_complete,
q01_q17_complete, focused_groups_complete, mutation_corpus_clean,
privacy_audit_passed, execution_boundary_passed, atomic_publication_passed,
independent_cross_check_passed, output_hashes_match,
export_identities_match, resource_targets_within_budget,
protected_path_scope_respected, protected_dirty_content_absent,
handover_append_only_respected, implementation_commit_bound,
committed_range_bound. The campaign is bound to the actual tested
implementation commit: the implementation is committed first, the campaign is
then executed from an isolated checkout of that commit with a clean code
tree, and the subsequent evidence-only publication commit is identified
separately; no circular self-hashing of the final commit is attempted.

Both genuine independent reconciliations were re-run on both retained
subjects: 25/25 obligations each, 0 failures. All eight A/B/C/D hashes and
both export identities unchanged; 889 INDETERMINATE mask 9 and 17
COMPLETE_FOR_PROFILE preserved; all six 889 historical attestations preserved
and non-overriding; resource, privacy, execution-boundary and atomic
publication qualifications unchanged and passing. Evidence:
`docs/experiments/evidence/C30E_E2_4DR1R1/run-20261218T111520Z`; working record
`docs/experiments/C30E_E2_4DR1R1_WORKING.md`. Every previously accepted
limitation remains unchanged; critical-path and recoverable-time eligibility
UNKNOWN; trace export CLOCK_QUALIFICATION_REQUIRED; the EDGE refusal under
the pinned descriptor remains the accepted supported-profile boundary. No
performance, optimization or production eligibility claim is derived from
this offline campaign. No architectural redesign, no duplicate qualification
infrastructure and no new exporter functionality. No self-acceptance. E2.5,
E3, C31 not authorized.

## 70. E2.5 — Integrated Deterministic Observer Qualification

Authorized baseline `23c7c02e016de9b2dc133486b46dab5952c4bf75` verified locally,
at the tracking ref and actual remote `fork/feature-C30E-CCTV` before work.
Additive qualification only: no new observer, recorder, validator, exporter,
descriptor, authority pin or production behavior; no model launch, Metal
dispatch, device-loss test, LLDB, network, live service, clock calibration,
optimization, E3, C31 or runtime KV observation. Accepted E2.1–E2.4 findings
were not reopened; no material integration defect was found.

New additive tooling and record: `c/tests/e25_integrated_qualification.py`
(E2.5 campaign / requirement-matrix tool composing accepted interfaces) and
`docs/experiments/C30E_E2_5_WORKING.md`. The tool drives the accepted 17-event
frozen-validator C fixture with its source-pinned, independent drive-time
expectation plan (not derived from footage) under both normal and fail-fast
ASan+UBSan, exports both reviewed subjects through the pinned exporter, and
runs the accepted read-only independent reconciliation checker (25/25 each).
The pinned exporter accepted only its two reviewed subjects; no new pin was
created and admission was not weakened to force a synthetic end-to-end export.
Component-tier qualification is combined with retained-subject E2E evidence;
no offline fixture was promoted into a production or model-state guarantee.

Tested implementation commit `f11fa4bd930ada89975cc237774ee6834d9adcba` was
committed and pushed first; the campaign was then executed from an isolated
checkout of that commit with a clean code tree, where HEAD, tracking ref and
actual remote all equalled the implementation commit and the authorized
baseline was an ancestor. Results: 231/231 controls passing, 0 failures/errors/
skips; independent reconciliation 25/25 per subject, 0 failures; eight A/B/C/D
hashes and both export identities reproduced; 889 INDETERMINATE mask 9 with six
non-overriding historical attestations and 17 COMPLETE_FOR_PROFILE preserved;
frozen-validator fixture `class=COMPLETE_FOR_PROFILE dims=63 unqualified=0
implemented_valid=1 complete=1 findings=19` under both normal and fail-fast
ASan+UBSan; all protected sources byte-identical to the baseline and changed
tracked paths limited to the authorized new E2.5 files. Resource, privacy and
OFF/ON noninterference conclusions are reused from accepted E2.4D/M5BR2
evidence, not re-derived. Capture ceiling 67,108,864 bytes unchanged.

Source-grounded Phase-E2 + D1–D4 requirement-to-evidence matrix final
disposition (48 obligations): 35 QUALIFIED_BY_ACCEPTED_EVIDENCE,
5 QUALIFIED_BY_NEW_INTEGRATED_FIXTURE, 5 EXPLICIT_SUPPORTED_PROFILE_LIMITATION,
3 DEFERRED_TO_AUTHORIZED_RUNTIME_GATE, 0 BLOCKED. Deferred: actual production
execution, GPU device intervals/qualified clock error/SCHEDULED/overlap, and
whole-request/numerical/KV/recurrent-state/token equivalence require E3;
barrier/OS-scheduled/physical-core/per-dispatch-MULTI dimensions, critical-path
and recoverable-time eligibility UNKNOWN, and real Metal device loss remain
accepted limitations. Trace export remains CLOCK_QUALIFICATION_REQUIRED and the
EDGE refusal under the pinned descriptor remains the supported-profile
boundary. No performance, optimization or production claim is derived.

Compact evidence: `docs/experiments/evidence/C30E_E2_5/run-20261218T120000Z/`
(checks.json all true, evidence-manifest.json qualified=true, SHA256SUMS
verified). Working record: `docs/experiments/C30E_E2_5_WORKING.md`. This is an
evidence-only publication commit; the tested implementation commit is recorded
separately above. No self-acceptance. STOP for independent E2.6 review; no E3,
E4, E5, C31 or optimization.

### 70.1 E2.5-F01 — E2.5 tooling evidence-checksum correction

The first E2.5 implementation (`f11fa4bd`) wrote `manifest_verification` into
`checks.json` and recomputed `qualified` into `evidence-manifest.json` after
computing `SHA256SUMS`, so two published evidence digests did not validate
(`checks.json: FAILED`, `evidence-manifest.json: FAILED`). This was a defect in
the new, additive E2.5 campaign tooling only; no accepted or protected
implementation was involved and the substantive results (231/231 controls,
25/25 reconciliations, eight hashes, two identities, normal and fail-fast
ASan/UBSan frozen-validator fixture) were unaffected and are not reopened.
Minimum correction: compute the checksum manifest only after all hashed
artifacts are final and record verification only in the excluded
`manifest-verification.txt` plus the process verdict; widen the authorized-path
predicate to the handover and E2.5 evidence tree. Corrected implementation
`64a1d0b3ab8c5c43dc1211b274774a2e2e452b4e` was committed, pushed and
re-qualified from an isolated checkout into
`docs/experiments/evidence/C30E_E2_5/run-20261218T121000Z/`, where SHA256SUMS
validates with zero mismatches and every check is true. The failed run
`run-20261218T120000Z` is retained as compact negative evidence. This
publication commit supersedes the earlier tested-implementation pointer in §70;
no protected path changed. Still no self-acceptance; STOP for independent E2.6.

## E2.5R1 — Qualification Authority and Evidence Binding Closure (2026-07-18)

- Authorized baseline: `b9539dc9d32086046fa47c68aaf5d4fdf43686c3`; local HEAD, tracking ref and actual remote HEAD agreed before modification.
- Tested implementation: `e47a82c5`; F01 now reuses the accepted E2.4DR1R1 control execution, static 231-control inventory and fail-closed completeness verdict. Focused negative controls prove skipped, missing, failed, errored and ambiguous controls never qualify.
- F02: existing evidence destinations are refused byte-identically; baseline and committed implementation are verified before any evidence write; publication is restricted to a new evidence run. Accepted checksum finalization is retained.
- F03: A02 (known dependency chain), A03 (independent ready pair / ready versus eligible versus assigned), and A04 (resource-ineligible independent work) remain BLOCKED because no accepted deterministic control establishes the required facts. C01 distinguishes outside-admission operations from missing/lost admitted evidence; a capture cap alone does not prove admitted loss.
- Verification: accepted authority 231/231 PASS; focused E2.5R1 controls 4/4 PASS; subjects 17 and 889 each reconciled 25/25; all eight hashes and both export identities matched; frozen-validator classification matched; protected paths unchanged; compact evidence checksums pass.
- Evidence: `docs/experiments/evidence/C30E_E2_5R1/run-20260718T000000Z/`. STOP for independent E2.6 review; no self-acceptance, E3 runtime work, model launch, Metal dispatch, clock calibration, optimization or C31.

## E2.5R2 — Deterministic Task Dependency, Readiness and Resource Eligibility Qualification (2026-07-18)

- Authorized baseline: `049fbde2758d461121de14ecc01742870be83c92`; local HEAD, tracking ref and actual remote HEAD agreed before modification. Unrelated untracked artifacts preserved.
- Tested implementation: `d2802cbb`. Component-level fixture uses the actual recorder and frozen validator. A02 known dependency is qualified at component tier (producer 10 computes 41; consumer 20 genuinely consumes it to compute 42; observed DATA EDGE 10->20; missing EDGE fails closed). A03 independent ready pair is qualified at component tier for explicit READY/ASSIGNED/BEGIN preservation only. A04 remains BLOCKED: no accepted task-level resource-eligibility decision binds an independently READY task to resource refusal; no resource or scheduling conclusion is fabricated.
- Campaign versus phase verdict is now separate: campaign execution succeeded; overall E2 is NOT QUALIFIED because A04 is a mandatory blocker; independent E2.6 review is eligible.
- Controls reported separately: accepted E2.4 231/231 PASS; accepted E2.5R1 4/4 PASS; new E2.5R2 6/6 PASS; compiled fixture PASS normal and fail-fast ASan/UBSan. Subjects 17 and 889 each reconciled 25/25; all hashes, export identities and frozen classifications preserved.
- Evidence: `docs/experiments/evidence/C30E_E2_5R2/run-20260718T010000Z/`. STOP for independent E2.6 review; no self-acceptance, E3, model launch, Metal dispatch, clock calibration, scheduling, optimization or C31.

## E2.5R2R1 — Deterministic Observation Integrity and Resource Eligibility Architecture Decision (2026-07-18)

- Authorized baseline: `fdbf5206c64b031f29de238f3e5fa1f84a9c6cad`; local HEAD, `fork/feature-C30E-CCTV` tracking ref, and actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` agreed before modification. Unrelated untracked artifacts were preserved.
- Tested implementation: `3e1f9d36ba266380beabe1bdfee97483ebb32160` (preceded by implementation commit `fedeedaf`). Qualification ran from an isolated clean checkout of the tested commit. Publication evidence is a later separate commit and is not part of the tested implementation.
- F01: fixture expectations now come from independently declared controlled plans plus the recorder contract. Runtime producer identity comes from its legitimate allocation authority before observation; recorded identity/sequence/task/state/EDGE payload facts are reconciled, and a copied sequence corruption cannot redefine expectations. Dependency facts bind to the actual EDGE payload and actual frozen-validator results.
- F02: eight actual deterministic scenarios cover the genuine missing EDGE, shared parent without dependency, temporal order without dependency, two tasks READY before assignment, one assigned/begun while the other remains READY, CREATED without READY, and ASSIGNMENT without READY. Missing readiness remains unavailable and is not inferred. Recorder preservation is distinct from validator/lifecycle classification; no production READY/ASSIGNED observation or scheduler intelligence is claimed.
- F03: campaign execution, evidence integrity, mandatory-requirement disposition, technical phase qualification, independent-review eligibility, and independent acceptance are now separate. Technical qualification fails closed on any required-control, reconciliation, integrity, or mandatory-obligation failure. The excluded final verdict binds the verified manifest digest and tested revision; circular hashing is avoided. Negative controls cover failed qualification with zero blockers and failed evidence integrity.
- Verification: accepted E2.4 controls 231/231 PASS; accepted E2.5R1 4/4 PASS; E2.5R2R1 focused controls 12/12 PASS; all eight fixture scenarios PASS under normal and fail-fast ASan/UBSan with zero compile/exit failures; subjects 17 and 889 each 25/25; eight hashes, two export identities, frozen classifications, and six non-overriding historical attestations preserved; protected paths unchanged; 48-row matrix retained (32 accepted, 5 new-integrated, 2 component-level deterministic, 5 profile-limited, 3 deferred-runtime, 1 BLOCKED A04).
- Verdict authority: campaign execution SUCCESS; evidence integrity SUCCESS; mandatory disposition BLOCKED (A04); technical phase qualification NOT QUALIFIED; eligible for independent review YES; independent acceptance NOT ASSESSED and never self-asserted.
- A04 architectural recommendation: Option C. Actual Metal caller decisions are operation-bound (`c/qwen36.c:3236-3285`, `3287-3328`); backend outcomes distinguish capability/resource/encode/execution/publication (`c/backend_metal.mm:2790-2919`); OpenMP dispatch has no named-task decision; capture admission is observation policy (`c/c30e_cctv_capture.h:415-432`). No real task-level resource-eligibility authority exists, so A and B are inapplicable. A future computational orchestration gate must own the task-bound decision. A04 remains BLOCKED pending independent architectural acceptance; it is not qualified or formally deferred.
- Evidence: `docs/experiments/evidence/C30E_E2_5R2R1/run-20260718T030000Z/`; 12 checksum-covered compact artifacts verified; excluded verdict manifest SHA-256 `8084eae3bdfe5beed9d30b8261845a5ff877c978b8320a58edf8ea30eeb6c0c3`. Architecture record: `docs/experiments/C30E_RESOURCE_ELIGIBILITY_ARCHITECTURE_DECISION.md`. STOP for independent E2.6 review; no self-acceptance, E3, model launch, Metal dispatch, scheduling, optimization, E4, E5 or C31.

## E2.6A — Final Deterministic Qualification and Architectural Scope Closure (2026-07-18)

- Authorized baseline: `2248bf1e07e4eb9618698d00a2f3109698cb2f54`; local HEAD, `fork/feature-C30E-CCTV` tracking ref, and actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` agreed before modification. Unrelated untracked artifacts were preserved.
- Tested implementation: `08632c99424a40b7802c82c5aad67a45b0aaaf05`, committed and pushed before qualification. Qualification ran from an isolated clean checkout of that commit. Evidence publication is a later separate revision and is not part of the tested implementation.
- A02 residual correction: the C fixture again performs the controlled producer/consumer computation (producer result 41; consumer genuinely consumes it and computes 42). Producer task 10 and consumer task 20 carry the corresponding recorded work-unit facts and the observed DATA EDGE 10->20. Expectations remain independently declared. The missing-EDGE counterexample preserves the same controlled producer/consumer task facts without inventing a replacement dependency. Actual frozen-validator status, dimensions, and findings are retained. The corrupted producer-sequence control now requires a specific duplicate/conflicting identity or sequence finding at the corrupted sequence, not merely any finding.
- A03 residual correction: the corrected order is 410 CREATED, 410 READY, 420 CREATED, 420 READY, 410 ASSIGNED, 410 BEGIN in both C and independent Python expectations. C and Python explicitly require both READY observations before the first assignment. A negative mutation reproducing the original ordering is rejected. CREATED-without-READY and ASSIGNMENT-without-READY remain preserved; missing readiness remains unavailable. No production readiness detection, scheduling intelligence, or resource availability is claimed.
- A04 authorized scope amendment: independent architectural review accepted Option C. A04 is formally deferred from the current supported E2 qualification scope as `DEFERRED_TO_FUTURE_ORCHESTRATION_GATE`. This is not qualification, removal, or waiver. Its identity and original obligation remain, and it remains a mandatory deferred obligation. The future gate must establish named independently READY tasks; resource-specific eligibility; authoritative eligibility/refusal reasons; distinction from current availability; task-bound identity and policy authority; decision before assignment/dispatch; missing decisions UNAVAILABLE; independent recorder/validator/exporter qualification; bounded event/resource accounting; and authorized runtime verification. A04 must be discharged before any dependent resource-aware scheduling or optimization claim. No authority implementation occurred.
- Verdict authority: only the specifically authorized A04 future-orchestration deferral is recognized. An arbitrary future deferral fails closed. Campaign execution, evidence integrity, mandatory disposition, technical phase qualification, independent-review eligibility, and independent acceptance remain separate. Independent acceptance is `NOT_ASSESSED_BY_CAMPAIGN`.
- Verification: accepted E2.4 controls 231/231 PASS; accepted E2.5R1 4/4 PASS; prior E2.5R2R1 12/12 retained; five focused E2.6A additions; focused total 17/17 PASS. Eight fixture scenarios pass normal and fail-fast ASan/UBSan with zero compile/exit failures and actual validator results retained. Subjects 17 and 889 each 25/25; eight hashes, two export identities, frozen classifications, and six non-overriding historical attestations preserved; protected paths unchanged; historical evidence unchanged.
- Complete 48-obligation matrix: 32 accepted-qualified; 5 new-integrated-qualified; 2 component-level deterministic; 5 explicit supported-profile limitations; 3 deferred-runtime; 1 deferred-future-orchestration (A04 only).
- Verdict: campaign execution SUCCESS; evidence integrity SUCCESS; technical verdict `CURRENT_SUPPORTED_E2_SCOPE_QUALIFIED`; full project readiness UNESTABLISHED; future orchestration eligibility UNESTABLISHED; independent acceptance NOT ASSESSED.
- Scope acceptance record: `docs/experiments/C30E_E2_6A_SCOPE_ACCEPTANCE_RECORD.md`. Compact evidence: `docs/experiments/evidence/C30E_E2_6A/run-20260718T040000Z/`; 12 checksum-covered compact artifacts verified; excluded verdict manifest SHA-256 `f97a1ed990dd7d18006cecc7febbd8bc552235098dd93125960a04bff91d65ae`. STOP for final independent E2.6 acceptance; no self-acceptance, E3, model launch, Metal dispatch, service execution, clock calibration, scheduler development, optimization, E4, E5 or C31.

## Independent E2 Acceptance and E3A Runtime Observer Readiness (2026-07-18)

- **Binding independent E2 acceptance:** `ACCEPTED_WITHIN_CURRENT_SUPPORTED_E2_SCOPE` at `8ae15ccef6859be7a98a6b065b916fd5382d49f0`. The complete 48-obligation matrix is unchanged: 32 accepted-evidence, 5 integrated deterministic, 2 component-level deterministic, 5 supported-profile limitations, 3 runtime-deferred and A04 future-orchestration-deferred mandatory. A02/A03 remain component-level fixture qualifications, not production dataflow or scheduling intelligence. A04 remains deferred mandatory. E2 was not reopened.
- Baseline continuity: local HEAD, tracking ref and actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` were all `8ae15ccef6859be7a98a6b065b916fd5382d49f0` before E3A modification. Unrelated untracked artifacts were preserved.
- E3A is campaign-readiness only. No model launch, service initialization, Metal dispatch, clock calibration, optimization, E4, E5 or C31 occurred. Production implementation, recorder, validator, schema, adapter, backend, kernel, Makefile, exporter, descriptors, authority pins and historical evidence are unchanged.
- Delivered `C30E_E3_RUNTIME_QUALIFICATION_CONTRACT.md` and `C30E_E3A_READINESS_RECORD.md`. Proposed arms: CPU-only OFF/ON and Metal-requested OFF/ON. Maximum launch budget: **4 total, one per arm, zero retries**. No light/detailed arm because production reaches BASELINE only. Effective profile matches the narrow M5BR2 direct-driver settings, with fresh isolated source/executable/model identity required before any future launch.
- Correctness: within-path OFF/ON protocol/generated-byte/count and E1 accounting comparisons, with genuine registration/commit/completion/publication/consumer evidence for positive Metal. CPU-versus-Metal equivalence is distinct; output-byte equality is not token, numerical or model-state equivalence. Existing correctness contracts govern broader claims.
- Thresholds: existing load/request/shutdown watchdogs 300/180/30 s; full-target overall stop 120 s where applicable (interaction requires review); admission free memory ≥40%, absolute swap ≤2600 MiB, disk ≥2 GiB; stop at free memory <20%, swap >2900 MiB, device error, correctness/restore instability, safety-reading loss or agreed capture-loss breach. Proposed diagnostic thresholds subject to review: load/TTFT/request ON/OFF ratio ≤1.25, decode loss ≤20%, peak-RSS overhead ≤10%, admitted loss zero, closed settlement. Smoke is not statistically reliable comparative research; E4 owns formal comparison.
- Timing: existing backend profile interfaces can support separately bounded model-free command-host-time qualification without production modification, but no qualified cross-clock claim exists now. CLOCK_QUALIFICATION_REQUIRED remains binding; critical-path and recoverable-time eligibility remain UNKNOWN; no GPU occupancy, resource readiness or complete dependency graph is claimed.
- Privacy/evidence: only derived counts, classifications, allowlists and integrity bindings. No prompt/completion text, token IDs, credentials, absolute model paths, raw environment/process dumps, unrestricted memory or new canonical exporter pin. New runtime evidence requires local privacy review, frozen-validator interpretation and explicit independent admission review.
- Focused read-only preflight: `c/tests/e3a_runtime_readiness.py` reused the accepted 12 M5BR2 protocol controls and exercised 15 fail-closed negative controls. Final current gate: baseline/identity/configuration/protocol/extraction/budget/thresholds/isolation/cleanup PASS; free memory 65%, free disk 18.56 GiB, no concurrent large-model executable detected; absolute swap **2671.75 MiB > 2600 MiB**, so resource admission FAIL; runtime authorization NOT GRANTED. **Gate BLOCKED; no launch permitted and no service stopped.** Evidence: `docs/experiments/evidence/C30E_E3A/run-20260718T050200Z/`. STOP for independent E3A review; no self-acceptance, runtime execution or E3B.

### E3A isolated-tree readiness result

The E3A preflight implementation was committed as `ad2f6e239bb84658819424205f0b8bcaabf7f94d` and evaluated from an isolated committed checkout with an unmodified isolated copy of the reference executable. The final gate reports `READY_FOR_INDEPENDENT_REVIEW_NOT_AUTHORIZED`: all model-free checks passed, with 62% free memory, 2559.75 MiB swap (≤2600), 18.37 GiB free disk, no concurrent large-model executable detected, 12/12 protocol controls and 15/15 fail-closed negative controls. An earlier run failed closed at 2671.75 MiB swap; a separate argument-matching false positive was corrected to executable-name-only checking. These negative diagnostics remain preserved. Runtime execution remains unauthorized and was not performed. Final evidence: `docs/experiments/evidence/C30E_E3A/run-20260718T050300Z/`. STOP for independent E3A review; no E3B.

## E3B0 Runtime Execution Gate and Bounded Campaign Readiness Closure (2026-07-18)

- Authorized baseline `2c283ab36ed67821ec74130ce9fb2e3613e46516`; tested campaign implementation revision `8795c1b5f322c66a2184092cc78e38eacd4c9258`, committed and pushed to `fork/feature-C30E-CCTV` before qualification. Actual remote HEAD was verified with `git ls-remote`. Evidence publication is a separate later revision.
- **F01:** the E3A readiness evaluator granted launch-shaped authority from incomplete/contradictory facts. It is corrected to separate accepted source baseline, tested implementation revision, evidence-only publication revision, fresh runtime admission revision and explicit launch authorization; invalid/missing/`None`/negative thresholds, unauthorized or malformed revisions, and forged authorization all fail closed. `launch_eligible` is now always false; `readiness_eligible` reports independent-review readiness only. The 15 accepted E3A negative controls are preserved and 6 focused authority controls were added: 21/21 PASS.
- **F02:** a fresh-admission path now hashes the isolated executable, actual GGUF and actual tokenizer (no historical hash strings or directory-existence substitutes), rebuilds each arm's effective environment from an allowlist, and blocks inherited compute/observer/cache/speculative profiles. Freshly observed: executable `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`, GGUF `627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203`, tokenizer `aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10`. CPU-vs-Metal runtime distinction remains UNSUPPORTED as a claim: CPU arms set all Metal IQ2/ZC controls to 0 and positive CPU-path/absence-of-Metal evidence is recorded as unavailable; no arm is admitted on configuration alone.
- **F03:** minimal test-only campaign wrapper added with explicit arm identity, immutable campaign identity, explicit independent launch authority, atomic persistent attempt reservation before process creation, one attempt per arm, campaign maximum four, no reset on session/process restart, failed and timed-out attempts consuming budget, and rejection of stale/unrelated gates. No real-engine launcher exists in the wrapper; actual Colibri model launches consumed: ZERO.
- **F04:** fresh admission is required immediately before every future launch; safety-critical reading loss blocks; unresolved model-serving competition blocks; external processes/services are never terminated. The current host has an `ollama`/`llama-server` pair running, so fresh admission is BLOCKED (memory free 84%, swap 1242.44 MiB, free disk ~20.46 GiB are otherwise within thresholds). An exclusive campaign lock prevents simultaneous arms; contention was exercised synthetically.
- Watchdog authority: strict outer 120 s deadline from process creation overrides the 300/180/30 s watchdogs; bounded graceful stop (30 s) then bounded forced group cleanup (10 s); cleanup never extends the execution budget. Synthetic children covering outer-deadline expiry, refusal of graceful shutdown and an orphaned owned child all pass with no surviving owned child.
- Privacy/publication: separate allowlisted preparation path; OFF arms never invent recorder evidence; ON arms require accepted extraction/settlement/frozen-validator interpretation. Sentinel controls confirmed rejection of prompt/completion bytes, token IDs, credentials, absolute model paths, raw environment/process dumps and unrestricted memory. No canonical exporter pin or descriptor admission created.
- Verification: 21/21 readiness negative controls PASS; accepted 12/12 M5BR2 protocol controls PASS; 8/8 focused synthetic execution/safety controls PASS; protected paths unchanged against the authorized baseline; historical evidence unchanged. Compact evidence: `docs/experiments/evidence/C30E_E3B0/run-20261218T185906Z/` with SHA-256 manifest; record `docs/experiments/C30E_E3B0_EXECUTION_READINESS_RECORD.md`.
- Disposition: campaign contract accepted; execution tooling qualified within model-free scope; fresh admission required; **actual launch authority NOT GRANTED**. No model launch, Metal dispatch, service execution or termination, clock calibration, optimization, E4, E5 or C31. STOP for independent E3B0 review; no self-acceptance and the four-arm runtime campaign must not start.

## E3B0R1 Integrated Execution Authority and Supervisor Closure (2026-07-18)

- Continuity: authorized baseline `306bf63568233331b8ea8a1f47866fb10a8e30b3`; local HEAD, tracking ref and actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched that revision before modification. The E3 campaign contract is unchanged; E2 was not reopened; the four-arm contract (four attempts maximum, one per arm, zero retries, one large-model instance) is preserved.
- **Residual reproduction:** `c/tests/e3b0r1_repro.py`, executed against an isolated checkout of the baseline, reproduced 6/6 residuals (A executable identity not bound; B contradictory arm accepted; C unapproved positive threshold accepted; D public constant and alternate ledger accepted; E nested private fields published; F missing competition status accepted). The same harness against the fixed tree observes 0/6.
- **Closures:** (A) the executable hash is compared with the independently approved `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`, with model and tokenizer still independently bound; (B) configuration is derived from the canonical arm ID and contradictory caller classifications raise; (C) only exact approved threshold values are admissible in both the E3A gate and the monitor; (D) authorization is an external HMAC-SHA256-bound record (campaign id, implementation revision, approved engine identity, synthetic engine/child identities, canonical arm set, threshold digest, single designated ledger/lock paths) and the public constant grants nothing; (E) publication is an explicit typed projection with nested private content refused; (F) missing/unresolved competition status blocks.
- **Integrated workflow:** `execute_synthetic_arm()` enforces authorization, revision, canonical arm, exact thresholds, exclusive lock (taken before identity/admission work), identity binding, authorized synthetic child identity, single designated ledger, fresh admission, durable atomic reservation before process creation, effective environment, runtime monitoring, strict outer deadline, owned-group cleanup with survivor verification, persistent finalization and allowlisted publication. Any prerequisite failure prevents process creation. No real-engine launch path exists in the module.
- **Integrated outcomes (11/11 PASS, isolated committed tree `cc314990af064edfa25c676ba00397518f9b568b`):** positive synthetic control COMPLETED with finalized attempt and allowed publication; refusals without process creation for tampered authorization, revision mismatch, unapproved thresholds, missing ledger, malformed ledger, contradictory ledger campaign, unresolved competition, reading loss, duplicate arm and lock contention; supervisor outcomes TIMEOUT on outer deadline, TIMEOUT on graceful-termination refusal, FAILED with group cleanup when a parent exits leaving a same-group child, STOPPED on runtime free-memory breach and STOPPED on runtime monitor failure — every stop ends with an empty survivor set before the lock is released.
- **CPU/Metal continuity:** source inspection of `c/qwen36.c` shows `Q36_GQ_ZC` selects the host zero-copy GGUF expert mmap (copying `expert_fetch` when 0), while `COLI_METAL_IQ2_XXS`/`COLI_METAL_IQ2_ZC_REG` select the Metal IQ2 request and Metal zero-copy registration. E3B0 had zeroed `Q36_GQ_ZC` for CPU arms, which would have changed the host memory profile merely to label an arm CPU_ONLY; the corrected CPU configuration keeps the accepted common host profile (`Q36_GQ_ZC=1`, batch 1, fuse-GU 0) and disables only the Metal IQ2 request/registration. Compute participation is still not inferred from flags: positive CPU-path evidence and absence of unintended Metal execution remain unavailable.
- **Verification from an isolated committed implementation tree:** readiness 21/21, accepted M5BR2 protocol 12/12, retained E3B0 synthetic safety 8/8, E3B0R1 integrated synthetic 11/11; baseline residual reproduction 6/6 (preserved negative evidence), fixed-tree residual reproduction 0/6; protected paths unchanged; outer manifest 11/11 verified. In the isolated checkout the untracked accepted artifact `c/qwen36` is absent, so the full readiness gate blocks on the unavailable engine artifact while its 21 controls still pass; published readiness evidence was produced where the accepted artifact is present and hash-verified.
- **Host state:** competing `ollama`/`llama-server` activity remains running and untouched; free memory 83%, absolute swap 1213.75 MiB, free disk ~20.12 GiB; a real fresh admission would be refused for unresolved competition. Actual Colibri model launches consumed: ZERO.
- **Scope:** no production source, schema, recorder, validator, adapter, Metal backend, kernel, Makefile, exporter, descriptor, authority pin or historical evidence changed; capture bounds/classifications, A04 deferred mandatory status, `CLOCK_QUALIFICATION_REQUIRED` and UNKNOWN critical-path/recoverable-time eligibility preserved. Record `docs/experiments/C30E_E3B0R1_WORKING.md`; evidence `docs/experiments/evidence/C30E_E3B0R1/run-20261218T194637Z/`.
- **Disposition:** campaign contract unchanged; execution tooling qualified within model-free synthetic scope; fresh admission required; **actual launch authority NOT GRANTED**; only `SYNTHETIC_ONLY` authority exists. STOP for independent review; no self-acceptance and the four-arm runtime campaign must not start.

## E3B0R2 Final Execution Safety Closure (2026-12-19)

- Continuity: authorized baseline `460571e4271b2475d204ed730766f79c37020e63`; local HEAD, `fork/feature-C30E-CCTV` tracking ref and actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched that revision before modification. E3 contract unchanged; E2 not reopened; four-arm contract (four attempts, one per arm, zero retries, one large model) preserved.
- Tested implementation revision `12b0d8616b0c0f423ed04583f218cde54b357571`, committed and qualified from an isolated committed checkout. Evidence publication is a later separate revision. Actual Colibri model launches consumed: ZERO.
- Baseline reproduction: `c/tests/e3b0r2_repro.py` observed 7/7 residuals (F01 executed-command substitution, F02-A failed `ps` reported no competition, F02-B NaN accepted, F04 runtime breach waited out the remaining deadline, F05 finalization failure suppressed, F06 sentinel config published, F07 OFF-arm recorder counts with observer omitted accepted) with 3 synthetic child processes created. Fixed tree: 0/7 with no F01 process creation.
- F01: the executed executable, exact argv and invocation fingerprint (including interpreter script/file arguments) are bound by the authorization record; a separate identity path cannot authorize a different command; the implementation revision is verified against actual checked-out HEAD, not two caller strings; `SYNTHETIC_ONLY` preserved and no real-engine launch path.
- F02/F03: probe exit status, output validity and parseability are mandatory and time-bounded; failed discovery remains unknown and blocks; non-finite/Boolean/negative/out-of-domain readings rejected; owned processes excluded by process-group/ownership authority (owned child does not self-block, equivalent external process remains competing); thresholds unchanged; external processes never terminated.
- F04: runtime breach or loss of safety readings initiates immediate owned-group termination (measured ~14 µs initiation, ~25 ms cleanup against a 2 s synthetic deadline); outer deadline 120 s, graceful 30 s and forced 10 s budgets apply to the complete cleanup operation; parent exit is not cleanup; owned-group disappearance independently verified; unverified cleanup or survivors set recovery-required, deny publication and block further admission.
- F05: durable reservation before process creation; `process_created` set only after successful `Popen`; failed creation consumes the attempt as FAILED; persistent finalization failure yields BLOCKED with RESERVED attempt and no qualified publication; budget never replenished.
- F06/F07: canonical config values only; compute/observer derived from canonical arm ID; contradictory facts, omitted redundant fields bypassing OFF-arm restrictions, unbounded counts and unbound recorder counts rejected; fixed diagnostics never echo rejected private content.
- Verification from isolated committed tree: readiness 21/21, M5BR2 protocol 12/12, E3B0 synthetic 8/8, E3B0R1 integrated 11/11, E3B0R2 focused 17/17; protected paths unchanged; outer evidence manifest 11/11 and nested readiness manifest 5/5 verified. Record `docs/experiments/C30E_E3B0R2_WORKING.md`; evidence `docs/experiments/evidence/C30E_E3B0R2/run-20261219T020000Z/`.
- Disposition: campaign contract unchanged; execution tooling qualified within model-free synthetic scope; fresh admission required and currently refused by competing Ollama/llama-server activity; **actual launch authority NOT GRANTED**; only `SYNTHETIC_ONLY` authority exists; no compute participation claim. STOP for independent review; no self-acceptance and the four-arm runtime campaign must not start.

## E3B1A Production Observation Adapter (2026-12-19)

- Continuity: authorized baseline `ade75b821cda4342bf281361e3dffd591bcf48a8`; local HEAD, `fork/feature-C30E-CCTV` tracking ref and actual `git ls-remote fork` matched it before modification (an earlier E3B1A commit `8f41acd312a68b72ae2d2e9cc12c019404912643` was already present and was treated as unverified prior work). E3 contract unchanged; E2 not reopened; four-arm, four-launch, one-per-arm, zero-retry, single-model budget preserved. No production process was created; actual Colibri model launches consumed: ZERO.
- Tested implementation revision `73190cb78b7fb8bea8bfe253848140e8a7e8f857`, qualified from an isolated committed checkout; evidence publication is a later separate revision. Implementation was pushed and local/tracking/remote alignment verified before qualification.
- `c/tests/e3b1a_repro.py` reproduced 5/5 remaining prerequisites against the committed R2 source (A: `OSError` in finalization → COMPLETED/publication/RESERVED; B: later arm admitted after unresolved RESERVED; C: empty discovery reported no competition; D: runtime breach did not persist a campaign stop; E: blocking probe extended a 2 s deadline to 8.28 s). Fixed tree: 0/5; bounded probe wall 2.08 s. Closures are at existing boundaries: any persistence exception blocks success/publication; unresolved reservations and campaign stops persist across restarts; explicit HMAC-bound recovery never replenishes budget; empty discovery stays unknown; bounded probes cannot extend deadlines; cleanup verification uses bounded discovery.
- Production adapter reuses the accepted M5BR2 driver (only optional stand-in parameters added), M5BR1 extraction, frozen validator and E1 accounting report. Four canonical arms prepared with the accepted workload/model identity and exact supported configuration; absent vs zero semantics verified against `c/qwen36.c` (`COLI_PROMPT_CACHE`, `COLI_LOOKUP`, `C30E_CCTV`). Executable, invocation fingerprint, model, tokenizer, backend object, source revision and isolated state bindings prepared; backend object and per-arm isolated state are honestly recorded as launch-time binding gaps. No installed binary, model, service configuration or persistent user state modified.
- Authority separation: `SYNTHETIC_ONLY` fixture authority, adapter `PREPARED`, fresh host admission `REFUSED`, explicit production launch authority `NOT GRANTED`. Externally issued HMAC-bound `PRODUCTION` record verified only for missing/stale/synthetic-only/mismatched/unsigned refusals; the gate always reports `may_launch=false`, no process created, zero launches.
- Protocol/accounting rehearsal with deterministic stand-ins covered READY/STAT, ACCEPT, DATA, DONE, fragmented/coalesced, partial, EOF, malformed, timeout and bounded output; raw bytes stayed local. E1 accounting derives CPU/Metal participation from the accepted report only, never flags; completion/publication/consumption handled by settlement plan.
- Observer adapter reuses finalized extraction/verification/validator; ON binds manifest/stats/allocation/loss/settlement with stated provenance limits (digest alone is not evidence); OFF publishes no recorder evidence, counts or completeness claim. 965-event plan, 16 commands per eligible forward, two forwards, single producer and 64 MiB ceiling retained; no new pin or admission rule.
- Within-path comparison produces load/TTFT/request ratios, decode loss, peak RSS, output-byte/generated-count/E1 equality, capture allocation/loss and cleanup; only reviewed thresholds applied, unavailable never PASS, one pair is not statistical performance, byte equality is not token/KV/state equivalence.
- Verification from isolated committed tree: readiness 21/21, M5BR2 protocol 12/12, E3B0 synthetic 8/8, E3B0R1 integrated 11/11, E3B0R2 focused 17/17, E3B1A focused 15/15; baseline prerequisites 5/5 reproduced, fixed tree 0/5; 10 synthetic child processes in focused controls. Complete four-arm model-free rehearsal: all four arms COMPLETED with verified cleanup and allowed publication, plus refusal, persistent campaign stop (STOPPED then BLOCKED, no second process) and incomplete-evidence outcomes. E3A gate `READY_FOR_INDEPENDENT_REVIEW_NOT_AUTHORIZED` (only `runtime_execution_authorized` failing); campaign fresh admission refused by competing Ollama activity, left untouched. Protected paths/historical evidence unchanged; handover append-only. Record `docs/experiments/C30E_E3B1A_WORKING.md`; evidence `docs/experiments/evidence/C30E_E3B1A/run-20261219T030916Z/` with outer manifest 23/23 and nested manifest 6/6 verified.
- Disposition: adapter qualified in model-free scope; fresh admission not granted and currently refused; **explicit production launch authority NOT GRANTED**; positive CPU/Metal participation, timing/RSS, capture and clock facts remain unavailable. STOP for independent E3B1A review; no self-acceptance; do not launch Colibri, start the four-arm campaign, dispatch Metal, operate services, calibrate clocks, optimize, or begin E4/E5/C31.

## E3B1AR1 continuation — integrated observation completion (2026-12-19)

- Continued the original assignment, not a new phase. Independent review has not accepted E3B1AR1. Before modification, local/tracking/actual remote HEAD all matched continuation baseline `4fd64b16b9c37eb1415faf71b0b1ccdb3fd3b6fa`. Read the original assignment from the prior session log, handover, E3 contract, E3B0R2/E3B1A and current working records.
- The earlier record overstated integration: syntax-only digests and the sleep-child four-arm rehearsal were not end-to-end observation verification. The updated `docs/experiments/C30E_E3B1AR1_WORKING.md` supersedes those claims; earlier evidence, including its invalid three-entry checksum manifest, is retained unchanged as historical material, not acceptance authority.
- Tested implementation `052f80770f2ea7e1a4c51c9cba7fac7948ccb5f5` (commits `1bbad36c`, `052f8077`) qualified from an isolated committed tree with clean tracked source. Seven changed implementation paths, all authorized test/tooling. Production, backend, schema, recorder, frozen validator, exporter, Makefiles, authority pins, binding contracts and historical evidence unchanged.
- Accounting parses exact matrix/row/lifecycle reports with phase and process-cumulative scope; rejects invalid domains/decreasing cumulative counters; missing counters are not zeros. Confirmed GPU work does not imply CPU work. Whole-request Metal absence remains UNAVAILABLE; IQ2-specific counters cannot establish it.
- Recorder binding now reads/reconciles actual extraction files, complete manifest/hash coverage, statistics/allocation/loss, run/request/attempt identity and command settlement, then executes the existing frozen-validator reader and inspects its findings. Caller PASS strings grant no authority. The accepted 889-event replay remains INDETERMINATE mask 9, implemented_dimensions_valid=false, complete=false. The 17-event accepted extraction verifier is retained. No new footage admission or descriptor.
- The four-arm function now uses protocol-speaking stand-ins under the existing supervisor and accepted attached-process protocol parser: admission/authority/reservation/process/protocol/accounting/extraction/validation/cleanup/finalization/publication/comparison. Four synthetic arms complete; nine malformed/nonzero/timeout/resource/incomplete/storage-overflow scenarios use the same path, deny publication, verify cleanup, persist campaign stop and block another arm. ON evidence is explicitly FIXTURE_REPLAY, not computational footage. Per-attempt manifests, validator outputs and ledgers are retained in the new evidence.
- Timeout now persistently stops remaining campaign arms. Failed stop persistence leaves unresolved reservation authority blocking further launches. Failed/empty/malformed cleanup discovery stays unknown and all discovery respects remaining cleanup budget. Existing 120/30/10-second ceilings, four total attempts, one per arm and zero retries preserved.
- Comparisons validate finite/domain-valid values and bounded counts, require matched canonical OFF/ON compute/workload/model/config/revision, recompute byte/accounting digests locally and distinguish MISMATCH from UNAVAILABLE. OFF recorder facts, matched RSS and decode throughput are unavailable without actual authority. Synthetic host timing diagnostic failures are preserved, not waived or called performance qualification.
- Qualification: E3A 21/21, M5BR2 12/12, E3B0 8/8, E3B0R1 11/11, E3B0R2 17/17, E3B1A 15/15, new focused groups 10/10 (94 total). Reproduction: 8/8 continuation-baseline defects, 0/8 at tested implementation. Evidence `docs/experiments/evidence/C30E_E3B1AR1/run-20261219T043118Z/`; complete SHA256 manifest, per-arm replay manifests and 14 verified historical artifact references. Publication follows implementation qualification.
- Future production verification binds actual isolated executable/backend, source/revision, model/tokenizer, environment/workload/invocation, fresh state and designated ledger/budget to externally supplied authority. It still exposes no production process creation. Fresh admission REFUSED by competing Ollama activity (untouched); actual production launch authority NOT GRANTED. No real CPU/Metal/capture/performance/clock qualification claimed; A04 deferred mandatory and clock/critical-path limitations preserved.
- **Actual Colibri launches: ZERO. STOP for independent review. No self-acceptance, services, model launches, actual four-arm campaign, Metal dispatch, optimization, calibration or E4/E5/C31.**

## E3B1B — controlled runtime observation, preflight and launch preparation (2026-12-19)

- Authorized baseline `f6344c57a1ec894481f68c5b52665ca1ba42a4f8`. Before modification local HEAD, `fork/feature-C30E-CCTV` tracking ref and actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched. Read the session handover, E3 runtime qualification contract and accepted E3B1AR1 working record. E3B1AR1 remains accepted only within its synthetic/replay qualification scope; E2/CCTV infrastructure was not reopened or redesigned.
- Production execution: connected the accepted integrated supervisor and production adapter through their existing interfaces only. `arm_plan()` binds isolated executable, invocation, model, tokenizer, backend object, source revision, environment and fresh state. `verify_production_launch_boundary()` and `production_launch_gate()` remain fail-closed (`may_launch=false`, `process_created=false`, zero launches) for missing, unsigned, stale, wrong-identity, substituted-backend and nonfresh-state stand-ins and even for a correctly signed `PRODUCTION` stand-in. Single process-creation authority, monitored execution, durable reservations, owned cleanup and persistent campaign-stop preserved. No production invocation and no launch authority.
- Fresh recorder extraction is BLOCKED. The accepted M5BR1 mechanism was inspected, not rerun as footage; replay stays FIXTURE_REPLAY. `e3b1a_production_adapter.py:805/833/852/885` hard-require 889 events and exactly 32 five-stage GPU chains, so CPU observer-ON footage (no GPU command family) cannot be admitted. `validate_c30e_cctv_m5br2.c:14/125` hard-code `EVENT_COUNT 889` and `889*512` bytes and `build_plan()` (`:55-103`, with `:75` declaring the GEMV/MULTI order to be execution facts, not independent expectations) is the only accepted plan; a fresh Metal arm's route-dependent command count cannot be source-grounded, and reusing the historical route would manufacture expectations from historical Metal footage. `verify_c30e_cctv_m5br1.py:44/81/84` and the Metal-only fixture `run_c30e_cctv_m5br1_extraction.py:34-46` confirm the same bound. Frozen validator `c/c30e_cctv_validator.c` untouched. STOP before launching per the assignment contingency; independent authorization required to change reader/adapter expectations with source-grounded values for either profile.
- Interactive read-only resource preflight `c/tests/e3b1b_resource_preflight.py` (select/refresh/cancel; never terminates; closure requires explicit confirmation and fresh admission). Snapshot: 16 GiB host, free memory 28% (below 40% launch minimum), swap ~1635 MiB (within 2600 MiB ceiling), free disk ~107.8 GiB; competing `llama-server` (Gemma-4-E2B, ~3.4 GiB RSS), `ollama serve` and `bionic` detected and left untouched; launch admission REFUSED. No application or service stopped.
- Four arms prepared, not executed: CPU OFF, CPU ON, Metal OFF, Metal ON; workload `SUBMIT 1 0 56 2 0 1`, two tokens, temperature 0/top-p 1, `KV_SLOTS=1`, `Q36_MAXT=64`, `OMP_NUM_THREADS=6`, BASELINE tier, one instance, four launches, one per arm, zero retries, 120-second outer ceiling, 30/10-second owned cleanup, 64 MiB capture ceiling and all memory/swap/disk thresholds unchanged. Effective configuration is not runtime evidence.
- Qualification with harmless stand-ins (zero launch budget consumed): production-entry cases all refuse process creation; regression re-run all exit 0 - E3A 21/21, M5BR2 12/12, E3B0 8/8, E3B0R1 11/11, E3B0R2 17/17, E3B1A 15/15, E3B1AR1 10/10, 0/8 defects reproduced, new E3B1B focused controls PASS.
- Scope: three additive E3 test-tooling paths, this record, append-only handover and new evidence. `protected-path-verification.json` confirms all protected paths byte-identical to HEAD and all seven accepted E3B1AR1 implementation hashes still match. A04 deferred mandatory; `CLOCK_QUALIFICATION_REQUIRED` and UNKNOWN critical-path/recoverable-time eligibility preserved. Evidence `docs/experiments/evidence/C30E_E3B1B/run-20261219T091154Z/` with record, resource snapshot, protected-path verification, regression logs and SHA256SUMS.
- Disposition: production adapter PREPARED/fail-closed (independent acceptance pending); fresh CPU/Metal extraction BLOCKED; host admission REFUSED with competing applications untouched; **explicit production launch authority NOT GRANTED**.
- **Actual Colibri launches: ZERO. STOP before actual execution. Await explicit independent launch approval. No self-acceptance.**

## E3B1BR1 — fresh evidence qualification (2026-12-19)

- Authorized baseline `28d7859866a40f12880af3bf0e1547d4a6ae038a`. Before modification local HEAD, the `fork/feature-C30E-CCTV` tracking ref and actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched. Read the session handover, E3 runtime qualification contract, E3B1AR1 and E3B1B working records and accepted evidence. E3B1B's stop-before-execution was correct: the existing reader supported only the historical 889-event/32-GPU-chain recording.
- Authorized test-side extension added (no parallel framework, no protected component touched): `c30e_cctv_fresh_reader.py` (reusable bounded fresh reader for CPU and Metal profiles with cited source expectations, observed-fact recording, conservation/settlement reconciliation, role separation from the historical reader), `validate_c30e_cctv_fresh.c` (test-side wrapper executing the frozen validator with zero independent expectations; the frozen validator, recorder, capture schema, engine, backend and kernels are hash-verified unmodified) and `e3b1br1_fresh_integration.py` (fresh observation session inside the accepted supervisor lifecycle, extended production entry binding, prepared never-executed debugger-bound launch plan).
- Expectation authority kept separate: source/profile expectations applied and cited; runtime-observed facts (event counts, GPU command counts, routes, task identities) recorded, never prescribed; unknowns preserved — route-dependent expectations UNAVAILABLE, completeness NOT_ESTABLISHED, fresh evidence classifies INDETERMINATE, Metal-requested footage does not establish GPU participation (E1 accounting remains the participation authority). CPU footage is not required to contain GPU commands (source gating: C30E_CCTV_METAL != 1 excludes GPU camera observation).
- Fresh-extraction qualification 11/11 model-free controls (`test_e3b1br1_fresh_reader.py`): CPU footage without GPU chains binds; Metal footage binds at different observed command counts within the accepted capacity bounds (16/forward, two forwards, 160 GPU events, 965-event extraction bound, 64 MiB ceiling); missing/malformed/substituted artifacts, incomplete settlement, admitted loss, allocation violations, identity mismatches, observer-OFF arms and profile violations refused; the committed accepted 17-event fixture qualifies with honest INDETERMINATE (the historical COMPLETE_FOR_PROFILE plan is not inherited); supervised-lifecycle stand-ins COMPLETED with fresh binding for CPU-ON/Metal-ON and FAILED with persistent campaign stop for absent extraction, profile violations and nonzero exit; the historical 889-event FIXTURE_REPLAY path is unchanged and rejects fresh manifests in both directions.
- Production entry: the future authorization must bind the extended digest including the fresh-extraction toolchain; a base-digest-only record is refused; even a correctly signed stand-in PRODUCTION record yields may_launch=false, process_created=false, zero launches. Production launch authorization NOT GRANTED.
- Publication corrections (forward commits; no history rewrite): the nine regression logs referenced by the E3B1B SHA256SUMS were absent from the committed repository because the global `*.log` ignore rule swallowed them — a narrowly scoped evidence negation was added to `.gitignore` and the logs committed unchanged; the E3B1B SHA256SUMS was regenerated and 16/16 entries verify from the committed tree; `preflight-record.json` and `resource-snapshot.json` were redacted of newly exposed absolute local paths/raw configuration values (redaction markers/basenames; self-digest recomputed; pre-existing historical references untouched); the handover header modifications made by the E3B1B session were reverted to the last accepted header state, restoring append-only discipline (this entry is append-only). See `publication-corrections.json` in the evidence.
- Qualification from the isolated committed worktree at tested revision `7293a4e4b902e15d49a1d885537befd87a565608`: E3A 21/21, M5BR2 protocol 12/12, E3B0 8/8, E3B0R1 11/11, E3B0R2 17/17, E3B1A 15/15, E3B1AR1 10/10, E3B1BR1 fresh 11/11, E3B1B preflight PASS, E3B1AR1 repro 0/8 defects at the tested revision; corrected E3B1B manifest 16/16 from the committed tree; protected paths byte-identical to the baseline and all seven accepted E3B1AR1 implementation hashes match.
- Fresh host admission: REFUSED (fail-closed) — competing `ollama` service detected under read-only inspection and left untouched (~75% free memory, ~1435 MiB swap, ~127 GiB free disk at the probe). No application or service was terminated; any closure requires explicit user confirmation followed by fresh admission.
- Record `docs/experiments/C30E_E3B1BR1_WORKING.md`; evidence `docs/experiments/evidence/C30E_E3B1BR1/run-20261219T105444Z/` with an 18-entry SHA256SUMS in which every entry is committed and independently verifiable.
- **Actual Colibri launches: ZERO. STOP for independent review. No self-acceptance, services, model launches, actual four-arm campaign, Metal dispatch, optimization, calibration or E4/E5/C31/HY.**

## E3B1BR2 — production observation connection (2026-12-19)

- Authorized baseline `e66ef687d590163d872691969e1155e09d28fe1d`. Before modification local HEAD, the `fork/feature-C30E-CCTV` tracking ref and actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched. Read the session handover, E3 runtime qualification contract, E3B1BR1 working record and accepted evidence. The accepted E3B1BR1 reader architecture, variable event-count support, CPU/Metal profile separation, frozen validator preservation and honest qualification limits were not reopened; no parallel qualification framework was created.
- F01 closed: `c/tests/e3b1br2_observation_connection.py` completes one coherent executable workflow on the accepted interfaces — the accepted supervisor (`e3b0_campaign.execute_synthetic_arm`, additive optional `extra_environment` parameter; publication allowlist stays canonical), the accepted protocol driver (`run_c30e_cctv_m5b.run_direct`) and the accepted LLDB extraction mechanism (`m5b_lldb.py` at `c30e_cctv_capture_evidence_release`). The debugger-bound inferior stdio are live FIFO pipe endpoints (model-free probes established: inherited stdio corrupts the protocol via ONLCR and lldb drops stdin relay; `/dev/fd` is refused; a FIFO read EOFs while no writer has opened it yet — the first empty stderr read once released the only read endpoint and stalled the inferior's file-action open inside `posix_spawn`, now fixed by gating completion on the nonce-checked debugger exit record). Preparation is complete and pre-spawn: request (accepted frame via the driver), `layout.json` (the accepted dump's mandatory input the old plan never generated), environment and attempt-isolated extraction storage. Complete READY/STAT/ACCEPT/DATA/DONE handling with accepted deadlines; genuine release-boundary extraction; inferior exit status interpreted from the debugger-recorded report (`lldb --batch` RC is always 0 and never the inferior status); supervisor-owned cleanup of debugger and inferior (one process group); persistent reservation and campaign-stop enforcement; no separate or unmonitored production launcher. The production entry is executable — it verifies an externally issued production authorization against the extended binding plus fresh host admission and then runs the same workflow; without them it refuses with the specific reason. It is not an unconditional `may_launch=false` gate, and this work grants no production authority. The corrected `fresh_supervised_plan` describes the executable live-pipe connection.
- F02 closed: fresh production extraction provenance is bound to the actual supervised attempt — preparation writes an attempt-bound provenance record (campaign/arm/request identity, extraction-dir device/inode, HMAC nonce under the campaign key) and binds the nonce into the release-boundary string that the accepted dump copies into `metadata.json["boundary"]`; sealing is single-use per attempt (sealed digest + attempt identity recorded). The F02 reproduction (same directory sealed under two distinct attempt identities) is refused at both seal and bind; stale, historical, synthetic and cross-attempt footage cannot qualify; legitimate fixture qualification is preserved only under the explicit `FIXTURE_CONTROL` authority, labelled `production_eligible=false`. The accepted E3B1BR1 controls were updated only for this interface and keep their semantics (11/11).
- F03 closed: the fresh reader enforces source-defined allocation reconciliation — `recorder_allocated_bytes <= recorder_allocation_limit` (the `limit + 1` reproduction refused), positive limit, sink allocation a whole multiple of the 512-byte event record, evidence allocation reconciled with the extraction layout `evidence_size`, aggregate sum and the single 64 MiB ceiling; positive/boundary/negative controls included.
- Qualification from the isolated committed worktree at tested revision `40a87d05b324fb9dea8b883926bfdc59d1ad5b8a`: E3A 21/21, M5BR2 protocol 12/12, E3B0 8/8, E3B0R1 11/11, E3B0R2 17/17, E3B1A 15/15, E3B1AR1 10/10, E3B1BR1 fresh 11/11, E3B1B preflight PASS, new E3B1BR2 connection controls 12/12 — the new controls exercise the ACTUAL model-free observation workflow (real LLDB extraction at the genuine release boundary of a fixture linking the genuine recorder/capture sources with production gating only): success CPU-ON/Metal-ON/observer-OFF, extraction failure with persistent campaign stop and refused second arm, protocol failure, inferior nonzero exit (debugger-recorded status 7 while the debugger RC stayed 0), owned cleanup of the hung case, provenance refusal controls, F03 allocation controls, authority refusal (missing/mismatched/admission), the structural engine-identity guard, and the authorized stand-in execution proving the entry is executable (model-free stand-in under patched identities — never a model). Timing honesty: within-path protocol counts/byte facts, event/allocation/settlement facts and accounting presence remain valid under debugger observation; ON-vs-OFF wall-clock differences while the debugger is unmatched are NOT camera overhead; every debugger-observed result carries `debugger_observed=true` and the explicit note.
- Protected paths byte-identical to the baseline; six of seven accepted E3B1AR1 implementation hashes match; `c/tests/e3b0_campaign.py` carries the documented additive extension (default `None` → accepted behavior preserved; all accepted suites pass unchanged). Preserved: four-arm campaign and launch budget, 965-event capture plan, 16-command cap per eligible forward, two-forward limit, single producer, single 64 MiB ceiling, INDETERMINATE where expectations are unavailable, UNKNOWN critical-path/recoverable-time eligibility, deferred mandatory A04, frozen validator, schema, recorder, capture adapters, backend, kernels, production sources and historical evidence.
- Fresh host admission: REFUSED (fail-closed) at the publication probe — competing `ollama`/`bionic` activity detected under read-only inspection and left untouched (~57% free memory, ~1339 MiB swap, ~127.7 GiB free disk). No application or service was terminated; any closure requires explicit user confirmation followed by fresh admission. **Production launch authority NOT GRANTED. Actual Colibri launches: ZERO.**
- Record `docs/experiments/C30E_E3B1BR2_WORKING.md`; evidence `docs/experiments/evidence/C30E_E3B1BR2/run-20261219T140937Z/` with SHA256SUMS; every entry committed and independently verifiable.
- **STOP for independent review. No self-acceptance. No model launches, service termination, clock calibration, optimization, E4/E5/C31.**

## E3B1BR2R1 — final launch binding closure (2026-12-19)

- Authorized baseline `741e08abc03cfa417c24a628755ea353d35f6b23`. Before modification local HEAD, the `fork/feature-C30E-CCTV` tracking ref and actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched. Read the session handover, E3 runtime qualification contract, E3B1BR2 working record and accepted evidence. The independent review accepted the debugger transport, release-boundary extraction connection and allocation reconciliation correction within their model-free scope; the committed evidence manifest independently passed 15/15. No accepted infrastructure was redesigned or reopened.
- F01 closed: the production launch binding is verified at the ACTUAL supervised launch boundary, not in the prepared plan. The accepted supervisor (`execute_synthetic_arm`, additive optional `launch_boundary_check`; default `None` preserves accepted behavior) invokes the boundary checker before reservation and process creation with the actual command vector, actual child environment, actual reservation ledger and actual working directory; the actual child environment is re-compared to the approved production environment including SNAP derived from the verified model directory, the supervisor ledger is proven to BE the production-authorized ledger with one persistent campaign budget, and the debugger command file (re-hashed from disk), target, layout and transport are bound to production authority via `production_extended_binding()` (the single digest an external authorization must bind; base-digest-only records refused). `extra_environment` is additive transport/plumbing only — collisions with canonical compute/observer/workload settings are refused before reservation; a refused boundary check returns BLOCKED without consuming budget.
- F02 closed: provenance nonces are HMAC-SHA256 values derived under the trusted campaign authority key by the single schema owner (`c30e_cctv_fresh_reader.derive_provenance_nonce`, shared by preparation and verification), bound to the actual reserved attempt with single-use sealing; the independent review's fabricated-provenance reproduction (arbitrary 64-hex nonce + matching metadata) is refused, as are foreign-key nonces, malformed markers and missing keys. Genuine model-free fixture extraction is distinguished from production computational evidence — a synthetic workflow never becomes production-eligible merely because its debugger extraction is genuine.
- Qualification from the isolated committed worktree at tested revision `21aabc4e925d187ad24b6c6379581c4fb9667e6a` (every suite exited 0): E3B1BR2 connection 17/17 (12 accepted + 5 new R1 controls: missing-model-environment, substituted-ledger, substituted-target-configuration refusals, persistent campaign budget, fabricated-provenance refusal — all model-free stand-ins; the authorized stand-in additionally asserts all ten launch-boundary facts at the actual boundary), E3B1BR1 fresh 11/11, E3B0 8/8, E3B0R1 11/11, E3B0R2 17/17, E3B1A 15/15, E3B1AR1 10/10, M5BR2 protocol 12/12, E3A readiness 21/21, E3B1B preflight PASS.
- Protected paths: all thirteen byte-identical to the authorized baseline; six of seven accepted E3B1AR1 implementation hashes match — `c/tests/e3b0_campaign.py` carries the documented additive extensions (absent parameters preserve accepted behavior; accepted suites pass unchanged). Frozen validator, recorder, capture schema, engine, backend, kernels and historical evidence untouched.
- Fresh host admission: REFUSED (fail-closed) at the publication probe — concurrent model/serving activity under read-only inspection and left untouched (~20% free memory below the 40% launch minimum, ~1134 MiB swap within ceiling, ~127.8 GiB free disk). No application or service was terminated; any closure requires explicit user confirmation followed by fresh admission.
- Record `docs/experiments/C30E_E3B1BR2R1_WORKING.md`; evidence `docs/experiments/evidence/C30E_E3B1BR2R1/run-20261219T164022Z/` with SHA256SUMS; every entry committed and independently verifiable.
- **Actual Colibri launches: ZERO. STOP for independent review. No self-acceptance. No model launches, service termination, clock calibration, optimization, E4/E5/C31.**

## E3B1C — controlled four-arm runtime observation, prelaunch STOP (2026-12-20)

- Authorized baseline `a4e627c74a2ded327a346b7f6410cefd4b12ffc1`. Before modification local HEAD, `fork/feature-C30E-CCTV` tracking ref and actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched; baseline resolves to that full SHA. Read the handover, E3 runtime qualification contract and accepted E3B1BR2R1 working record. Independent review accepted E3B1BR2R1 within its model-free qualification scope; committed evidence manifest reported 14/14. No accepted interface, protected source, frozen validator, recorder, schema, capture adapter, backend, kernel or historical evidence was modified or reopened.
- Identity checks via the accepted `e3b1a_production_adapter.readiness_bindings`: source revision valid; engine `4945ff48…`, GGUF `627e2b05…` (11,819,399,456 bytes), tokenizer `aef33b83…` all match approved identities; backend object present; workload request digest `0c5fc309…`; threshold digest `e59fc455…`. SNAP was unset in the operator shell; the accepted environment derives it from the verified model directory. `config.json` `colibri_gguf.source` and `gguf.json` `gguf` both resolve to the exact approved GGUF basename, and `.coli_analysis.json` binds its name and byte size — not an independently hashed model elsewhere. All four arm environment digests recorded.
- Preparation (no model process): accepted `prepare_campaign_observation` and `fresh_supervised_plan` produced the never-executed debugger invocation (FIFO live-pipe transport, one-shot release breakpoint, debugger-recorded inferior exit), layout facts SHA `e36c383b…`, per-arm isolated engine/backend copies with empty fresh state, and one persistent four-attempt `SYNTHETIC_ONLY` campaign ledger (zero attempts, no stop). No `PRODUCTION` authority minted or simulated. `production_extended_binding()` computed the four arm digests; the accepted entry with no external authority returned `may_launch=false`, `process_created=false`, zero launches.
- Resource report (read-only, interactive; never terminates automatically): initial free memory 79%, swap 467.81 MiB, disk ~128.4 GiB; admission REFUSED (`unresolved concurrent model/serving activity`). Explicitly inspected: Magnitude (`magnitude-inference` pid 44872 ~374 MB, `magnitude-service` pid 44865 ~295 MB, `magnitude serve` pid 65433 ~117 MB; `magnitude hardware`: current model None, 8.9/16 GB used, Metal in use), Ollama `ollama serve` pid 98856; Bionic/llama-server/MLX not detected; Apple on-device inference helpers present. The operator explicitly identified Ollama and directed a full uninstall: `ollama serve` was stopped, Homebrew formula `ollama` 0.40.2 uninstalled, `/Applications/Ollama.app`, `~/.ollama` (262 MB) and app-support removed; Homebrew autoremoved unneeded `mlx`/`mlx-c`. No other application/service touched. Refreshed admission OK: free memory 80%, swap 467.81 MiB, disk ~129.5 GiB, no competing large-model risk (`launch thresholds satisfied`). Magnitude remains active with current model None and was left untouched; an OK admission is a resource fact, not launch authority.
- Proposed campaign (NOT executed), one attempt per arm, four launches max, zero retries, one instance: A cpu-off, B cpu-on, C metal-off, D metal-on in that order; workload Qwen3.6-35B-A3B UD-IQ2_XXS, `SUBMIT 1 0 56 2 0 1`, two tokens, context 64, one KV slot, six OpenMP workers, temp 0/top-p 1, zero-copy host profile, no speculation/prompt cache, BASELINE tier; 120 s outer ceiling, 30/10 s owned cleanup, 64 MiB capture, 965-event/16-command/two-forward/single-producer bounds and unchanged thresholds. On any failure preserve negative evidence and STOP.
- Budget remaining 4/4, attempts 0. Unresolved: explicit independent four-arm launch authorization NOT GRANTED; external PRODUCTION record binding the extended digest not supplied; Magnitude service remains active (current model None) but is not gating; per-arm fresh state re-verified at the launch boundary. Separate readiness facts: identity/preparation READY, authority NOT GRANTED, fresh host admission OK after the user-directed Ollama uninstall, actual model launches ZERO. `CLOCK_QUALIFICATION_REQUIRED`, UNKNOWN critical-path/recoverable-time eligibility, deferred mandatory A04 and CPU-vs-Metal descriptive-only comparison remain binding.
- Record `docs/experiments/C30E_E3B1C_WORKING.md`; evidence `docs/experiments/evidence/C30E_E3B1C/` (`resource-report.json`, `prelaunch-manifest.json`, `stop-record.json`), privacy-scanned for absolute paths/raw environments. Additive tool `c/tests/e3b1c_prelaunch.py`; protected paths byte-identical to HEAD.
- **Actual Colibri launches: ZERO. STOP at the prelaunch authorization boundary. No self-acceptance, optimization, calibration, E4/E5/C31/HY or service termination.**

## E3B1C-R2 — corrected campaign preparation and binding reconciliation (2026-12-20)

- Baseline `150e93f656e24efeb5bdcc605a4efa02cb765b33`. E3B1C-R1 findings preserved: the original campaign `e3b1c-b14b9c9c61ca` bound its plan/debugger command to the original `c/qwen36` path while the accepted production entry supplied the isolated copy, so Arm A was refused before reservation (`engine executable differs from the prepared campaign plan`); root cause incorrect preparation plus ordering dependency, not an implementation defect. Root-cause investigation findings remain in the E3B1C evidence.
- Original campaign preserved, not deleted/reset/rewritten: ledger digest `e219d0c48a7bde…`, zero attempts, no stop/recovery, refusal history and negative evidence intact. It is explicitly SUPERSEDED and ineligible for further execution; its distinct ledger is rejected in the new context and its external authority carries a different campaign id. The combined E3B1C budget remains FOUR actual model launches across both campaigns.
- Corrected campaign `e3b1c-r2-1a4edac8` prepared with the additive tool `c/tests/e3b1c_r2_correction.py` on accepted interfaces only, isolate first then prepare second: ONE shared isolated executable `4945ff48…dcbf1` and backend `e4c77e3e…a65d1` with four independent empty sibling state dirs; `prepare_campaign_observation` bound the plan to the shared executable, regenerating the debugger command file, FIFO transport, layout and invocation fingerprint; `provision_campaign` created one persistent `SYNTHETIC_ONLY` ledger (zero attempts, four remaining, no stop). No generated binding patched manually; no production execution entry invoked.
- Four-arm verification at revision `150e93f6…`: `four-arm-verification.json` 66/66 checks pass (`VERIFIED_READY_FOR_EXTERNAL_AUTHORITY`). Per arm cpu-off/cpu-on/metal-off/metal-on: plan executable path equals isolated context executable, debugger target resolves to it, state fresh/distinct/sibling, base and extended bindings pass, budget 4. Identities, shared-artifact immutability, command-file/fingerprint reconciliation, ledger facts, original-campaign nonsumability and guard integrity all verified.
- Model-free negative controls on disposable artifacts: original-path vs isolated-path mismatch reproduced for all four arms; original ledger rejected in new context; non-fresh state refused; substituted executable refused; substituted backend changes digest; missing authority refused; preparation-only gates report `may_launch=false`, `process_created=false`, zero launches. No model process exists.
- Publication: record `docs/experiments/C30E_E3B1C_R2_WORKING.md`, handover checkpoint, additive tool and sanitized evidence in `docs/experiments/evidence/C30E_E3B1C_R2/`; prior R1 negative evidence preserved and committed; no credentials, raw environments, private model paths or authority files committed. Protected source and accepted implementations unchanged. Final Arm A binding computed only after publication and reported in the STOP response; no HEAD advance thereafter. Authority NOT GRANTED; refreshes admission reported separately.
- **Actual Colibri launches: ZERO. STOP for independent review and external PRODUCTION authority. No Arm A execution, no subsequent arms, no self-acceptance, no E4/E5/C31.**

## E3B1C-F01 — supervised process ownership closure (2026-12-20)

- Dedicated isolated worktree and review branch `review/C30E-F01-ownership` created from frozen baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`; `feature-C30E-CCTV` and the original campaign checkout untouched. Tested implementation revision `3be15bd4f11e4a7a6434364c8e816962c87f9459` (code commit; all controls and regressions re-run at that checked-out revision). STOP for independent review; no self-acceptance.
- Independent F01 confirmed by a model-free LLDB diagnostic: supervisor -> lldb (registered PGID) -> debugserver (different PGID) -> qwen-prefixed inferior (different PGID). The accepted classifier excluded only registered groups, so the campaign's own inferior was classified as competing and cleanup covered only the debugger group. The original historical stop trigger cannot be identified conclusively because runtime classifier inputs/decisions were not retained.
- Smallest sufficient additive correction in `c/tests/e3b0_campaign.py`: `OwnedProcessTopology` verifies ownership from successful creation plus ancestry in one bounded `ps` observation, carries identity (start marker) through reparenting/intermediate debugger exit, drops reused/stale identities and refuses ambiguous observations; `classify_processes` gains an additive `owned_pids` authority (default preserves accepted behaviour) and only fully verified groups are exempt; `resource_facts_with_ownership` reconciles ownership and competition from the same observation; `stop_child_group(..., owned_topology=...)` cleans all separately grouped verified processes under one aggregate 30/10 s budget and verifies all of them disappear. No name-based exemptions, no unrelated signalling, fail-closed on uncertainty. Thresholds, deadline, budget, recorder, validator, schema, camera adapter, backend, kernels and production engine unchanged.
- Qualification at tested revision: F01 ownership controls 9/9 PASS (3 real-host topology controls with the recorder-linked model-free LLDB fixture and actual live resource probe; 6 deterministic synthetic-observation controls). E3A 21/21, M5BR2 12 controls PASS, E3B0 8/8, E3B0R1 11/11, E3B0R2 17/17, E3B1A 15/15, E3B1AR1 10/10, E3B1BR1 11/11, E3B1BR2 17/17, E3B1B preflight PASS, residual reproductions 0/6, 0/7, 0/5, 0/8 — every suite exit 0. All 11 protected paths byte-identical to baseline.
- Sanitized evidence `docs/experiments/evidence/C30E_E3B1C_F01/` (ownership controls, regression summary, live topology diagnostic, host admission, protected-path verification, SHA256SUMS). Live admission OK; four pre-existing orphaned `observation_fixture` processes (68441, 69251, 76001, 78068) left untouched; no new fixture survivor from the F01 controls; no external application or service terminated.
- Stopped campaign `e3b1c-r3-7a773c2a` (one attempt consumed, three remaining) and both superseded campaigns preserved: not recovered, reset, regenerated, reauthorised or executed. No ledger, ledger digest, final binding, authority record or HEAD on the protected branch was modified. Any future use of the corrected supervisor requires fresh external authority because the implementation revision change alters the extended binding.
- **Actual Colibri launches: ZERO. No model launch, approved engine execution, authority issuance, campaign recovery, optimisation or performance claim. No termination of the four pre-existing orphaned fixtures. STOP for independent review.**

## E3B1C-F01R1 — ownership authority and cleanup closure (2026-12-20)

- Same isolated worktree and review branch `review/C30E-F01-ownership`; review baseline `347ad72a237f2e1d6cd9be3cec25129c9ddd9184`, protected `feature-C30E-CCTV` unchanged at `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Tested implementation revision `b356eced935d5040d4de4c9fd556bd83be8bc6f8`; all controls and regressions re-run at that checked-out revision. STOP for independent review; no self-acceptance.
- All five independent residuals were reproduced against committed F01 source with mocked signal operations and simulated observations/clock: F01 unconditional `killpg` on a mixed group; F02 late descendant false-success; F03 ambiguous zero-identity cleanup `ok=true`; F04 root re-enrolment on start-marker change; F05 10.0 s cleanup under a 0.4 s budget with `bounded=true`.
- Corrections within the accepted architecture: termination and classification share one authority (individual verified PIDs only, never a group); cleanup reconciles a frozen private clone on every bounded observation so late descendants are adopted and intermediate exits/zombies are reflected; unknown ownership fails closed with no signals; root ownership is bound to creation identity and never re-inferred; one absolute deadline bounds every probe/wait with measured `bounded`; no duplicate live resource probe; explicit `runtime_probe` stand-ins preserved; abandoned timed-out workers cannot mutate ownership; the stopping observation is retained separately; diagnostic evidence is capped, redacted and size-checked. Seconds-resolution `ps lstart` is explicitly NOT claimed race-free; mismatches fail closed.
- Qualification: F01R1 12/12 controls PASS (real-host topology with the model-free LLDB fixture + actual live probe and mocked-signal synthetic controls), retained F01 9/9, E3A 21/21, M5BR2 12, E3B0 8/8, E3B0R1 11/11, E3B0R2 17/17, E3B1A 15/15, E3B1AR1 10/10, E3B1BR1 11/11, E3B1BR2 17/17, E3B1B PASS, residual reproductions 0/6, 0/7, 0/5, 0/8; every suite exit 0. All 11 protected paths byte-identical. Live admission OK; four pre-existing orphaned fixtures untouched; no new fixture survivor.
- Compact sanitized evidence `docs/experiments/evidence/C30E_E3B1C_F01R1/` (baseline counterexamples, ownership controls, regression summary, host admission, protected-path verification, SHA256SUMS). Stopped campaign `e3b1c-r3-7a773c2a` (one attempt consumed, three remaining) and both superseded campaigns preserved: no recovery, reset, regeneration, reauthorisation, migration or ledger/binding change. No external authority issued.
- **Actual Colibri launches: ZERO. No model launch, approved engine execution, authority issuance, campaign recovery, optimisation or performance claim. No termination of the four pre-existing orphaned fixtures. STOP for independent review.**

## E3B1C-F01R2 — recovered invariant corrections; ARCHITECTURALLY BLOCKED (2026-12-20)

- **PARTIAL / ARCHITECTURALLY BLOCKED, not COMPLETE or self-accepted.** Existing review branch/worktree retained. Review baseline `e471b11905942d2e4f3ad485af7944a900fb939d`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Tested implementation `be57b352764c26780ad01a3107aa23cec32cd72e`; records/evidence publication is a subsequent review-only commit, whose exact remote HEAD is verified at handoff.
- Mandatory recovery completed before implementation: no concurrent worktree writer found; git worktree/branch/local/remote-tracking/actual remote verified; no upstream configured. Snapshot `~/colibri-recovery/F01R2-recovery-20261220-164308/` mode 0700 preserves status, binary HEAD diff (22,252 B), empty staged diff, refs/log, full modified campaign source, new F01R2 controls/evidence and `/tmp/f01r2_repro.py`/`f01r2_working.md`; all five SHA-256 copy comparisons verified. Nothing reset, stashed, relocated, discarded or cleaned.
- Reconstructed interrupted progress, retaining valid authority/stale-ancestry/deadline/finalization corrections. Fixed fixture defects rather than weakening guards: ownership established before reparenting; fingerprint/identity view consistent; complete fake process interface; no fake clock leaked into later controls. Existing F01R2 module completed with shared accepted SYNTHETIC_ONLY provisioning and real disposable reservation/finalization functions.
- A–D independently rerun against disposable committed F01R1 source (`eced047e…b9ee1c2` SHA-256); outputs exactly match preserved baseline evidence. Current working source never reverted. Deterministic corrections make observation gaps/authority loss sticky, prevent re-adoption, require a living verified same-observation parent, gate classification and targets consistently, reconcile immediately before every signal request, prohibit post-deadline probes, and use one cleanup attempt marked before entry. Cleanup/snapshot/evidence/finalization failures cannot fabricate cleanup success or skip deregistration; finalization failures leave persistent unresolved reservation/recovery state.
- At the exact tested revision, F01R2 **15/15**, retained F01R1 **12/12** and F01 **9/9** (real model-free LLDB and actual live resource probe retained). All **17 suites exit 0**: E3A 21/21; M5BR2 12; E3B0 8/8; B0R1 11/11; B0R2 17/17; B1A 15/15; B1AR1 10/10; B1B preflight PASS; B1BR1 11/11; B1BR2 17/17; residuals 0/6, 0/7, 0/5, 0/8. Every live suite individually admitted with unchanged thresholds; final mechanism-probe admission 81% free memory, 792.44 MiB swap, 129.75 GiB disk, no competing activity. Earlier concurrent research Python caused conservative admission refusals; no fixture launched under them.
- Architecture remains blocked: `ps lstart` + `os.kill(pid)` has a check-to-signal race and sampling can miss ancestry. Host macOS 27.2.1/arm64 exposes `proc_signal_with_audittoken`; source and bounded model-free C evidence show wrong pidversion returns ESRCH, exact child token terminates that own direct child, kqueue observes exit and waitpid reaps it. Initial probe oracle expected -1 incorrectly; corrected to documented source errno-value convention and rerun exit 0. No tokens published. LLDB stopped-own-inferior `SBProcess.Kill()` smoke succeeds, but upstream debugserver uses PT_KILL with a numeric kill fallback; this is not a race proof or exact installed-source parity. NOTE_TRACK/NOTE_CHILD unsupported since 10.5, so kqueue is not a complete descendant-control replacement.
- Recommendation requires separately approved lifecycle-adapter work: kernel identity captured at controlled creation/debugger launch, retained direct-child reaping plus audit-token/appropriate task-right control for every supported helper/inferior; validated exec/version transitions, fork coverage, debugger failure/disconnect, observation loss and escalation under one aggregate deadline. Neither a timestamp upgrade nor an isolated syscall swap establishes this. No unapproved redesign integrated; deterministic PASS does not qualify OS authority.
- **Legacy safety deviation:** retained F01 aggregate-deadline test had used real `os.kill` for invented PIDs 6000/990001/990002, assuming absence. Some precommit runs issued those requests; absence of every unintended delivery cannot be established retrospectively. No damage observed and protected fixtures unchanged. Corrected both signal operations to mocks before final qualification. This earlier deviation is not erased by final mocked PASS results.
- Evidence and full disposition: `docs/experiments/C30E_E3B1C_F01R2_WORKING.md`, `docs/experiments/evidence/C30E_E3B1C_F01R2/` (recovery inventory, A–D baseline, 15 controls, retained controls, regression summary, source-grounded mechanism investigation, admission, fixture/campaign/protected-path facts, commands and SHA256SUMS). All 11 protected source paths identical. Test-owned leftover fixture PIDs 99960 (precommit) and 3233 (final, captured ancestry/current identity) torn down; no new captured live survivor. Four pre-existing fixtures 68441/69251/76001/78068 retain identical live identity rows.
- R3 ledger remains `affe6b9917bb7b1387cdf434c295eaf1180dfb7394690c44f40743873e9ee004`; one attempt consumed / three remaining. Original and superseded campaigns preserved without recovery/reset/migration/ledger writes. **ZERO actual Colibri launches, no approved engine execution or production authority issuance, no feature merge/advance, optimization, E4/E5/C31. STOP for independent review; no self-acceptance.**

## E3B1C-F02A — birth-bound process lifecycle architecture; CANDIDATE PENDING FEASIBILITY (2026-12-20)

- **ARCHITECTURE ONLY. Not COMPLETE, not qualified, not self-accepted.** Assignment `E3B1C-F02A`. Authorized review baseline `67a02a43a124bad246eccf762aff927809faf407`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Before modification, `git worktree list` located the registered review worktree; local HEAD, the actual `fork` remote review ref and the protected local/remote feature ref all matched the respective baselines; no upstream configured; worktree clean; recovery directory `~/colibri-recovery/F01R2-recovery-20261220-164308` (0700) and all F01R2 qualification evidence preserved unchanged.
- Read for continuity (not the whole codebase): relevant handover entries (E3B1C/F01/F01R1/F01R2), `C30E_E3B1C_F01R2_WORKING.md`, `identity-mechanism-investigation.json`, `e3b1c_f01r2_lifecycle_probe.c`, the ownership/supervisor boundary of `e3b0_campaign.py` (`OwnedProcessTopology`, `execute_synthetic_arm`, `launch_boundary_check`, `stop_child_group`, `_kill_process_group`) and the debugger-integration boundary of `e3b1br2_observation_connection.py` (`DebuggerBoundInferior`, `debugger_observation_session_factory`, lldb command file, `m5b_lldb.py` extraction). Installed SDK confirmed to declare `proc_signal_with_audittoken`/`proc_terminate_with_audittoken`, `task_for_pid`, `task_terminate`; no standalone `debugserver` binary was discoverable under CLT/Xcode within searched depth (recorded as an unresolved fact, not an assumption; no debugger session was started to resolve it).
- Defined the required lifecycle contract: separated the eight distinct facts (discovery, identity, ownership, classification exemption, permission to terminate, exit observation, reaping, cleanup qualification) and fixed the governing principle that a name/PID/PGID/ancestor/timestamp alone never grants termination authority and identity must be bound at creation or via an authoritative controlled launch — never reconstructed retrospectively from `ps`.
- Evaluated candidate mechanisms A–E across the ten required dimensions against F01R2 evidence and installed SDK: A direct-child reaping (necessary, insufficient — does not reach debugger-created descendants); B birth-bound audit-token + `proc_signal_with_audittoken` (strongest identity/termination primitive; positive **bounded** evidence for direct children only — explicitly not proof of complete debugger-descendant ownership); C retained Mach task rights (entitlement-gated, realistically blocked for the full tree within the no-privilege-change boundary); D debugger-mediated `SBProcess.Kill` (useful while healthy; numeric-fallback not proven identity-safe; fails on debugger death); E constrained lifecycle adapter (only candidate that can satisfy the full contract; feasibility unproven).
- Proposed the smallest sufficient architecture as candidate E — a birth-bound lifecycle adapter layered on the existing supervisor/debugger boundaries (not a second launcher, not a new campaign framework): ownership-acquisition sequence, per-entity lifecycle state machine, authority boundaries, additive supervisor/debugger/adapter interfaces, exec/identity-replacement handling, unobserved-descendant fail-closed refusal, observer-loss/debugger-failure handling, reverse-order termination + exit verification under one absolute creation-anchored cleanup budget, and persistent-refusal/recovery conditions. Recorded the central tension (making the supervisor the birth-bound creator of the inferior would break the accepted `process launch` FIFO extraction interface) and a strictly weaker §3.10 fallback (debugger-only birth-bound + inferior-while-healthy, persistent refusal for unbindable orphans).
- Defined safe qualification infrastructure as a mechanism, not a convention: a single signal/creation gateway chokepoint with a deny-by-default birth-bound registry so invented identities (e.g. the F01R2 legacy 6000/990001/990002 class) are structurally refused before any real OS signal; deterministic tests deny real signal/creation by default; live fixtures require independently established creation authority; cleanup iterates only registry entries; unknown outcomes remain unqualified; token/authority material never published.
- Defined a bounded F02B feasibility experiment matrix (F02B-1…5) for separate authorization — entitlement-free direct-child identity acquisition; birth-bound coverage of debugger-created descendants (the crux); installed-Apple-debugger `SBProcess.Kill` identity-safety; orphan/reparenting behavior on debugger death; gateway structural refusal of invented identities. Each specifies hypothesis, fixture/mechanism, expected observations, negative controls, max fixture executions, resource/deadline, failure/cleanup and acceptance/refusal criteria. **No experiment was executed.**
- **Verdict: `CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`.** A coherent candidate is identified and grounded in real installed interfaces and F01R2's positive bounded evidence, but the lifecycle is NOT claimed qualified: whether birth-bound identity covers the actual debugger-created descendants on the installed Apple host without privilege/entitlement changes and without breaking accepted interfaces is unresolved (F02B-1…5 required). Upstream LLDB source is not assumed identical to the installed Apple debugger.
- **Only the two authorized documentation files were modified:** `docs/experiments/C30E_E3B1C_F02A_LIFECYCLE_ARCHITECTURE.md` (new) and this handover (append). No implementation, test, historical contract or accepted evidence changed. No actual model launch, approved engine execution, fixture execution, process termination, new debugger session, privilege/entitlement change, production authority issuance, R3 recovery/migration/ledger modification, campaign regeneration, launch-budget change, feature merge/advance, optimization, E4/E5 or C31. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` and review baseline `67a02a43…` preserved. **STOP for independent architectural review; no self-acceptance.**

## E3B1C-F02AR1 — lifecycle architecture verification; F01–F05 closed, pending feasibility (2026-12-20)

- **DOCUMENTATION-ONLY VERIFICATION. Not COMPLETE, not qualified, not self-accepted.** Assignment `E3B1C-F02AR1`. Authorized baseline `35b3554d5f02881233416b3eb337355c8a8ebce7`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Before modification, `git worktree list` located the registered review worktree; local HEAD, the actual `fork` remote review ref and the protected local/remote feature ref all matched their baselines; no upstream configured; worktree clean; recovery directory `~/colibri-recovery/F01R2-recovery-20261220-164308` (0700) and all F01/F01R2 qualification evidence preserved unchanged.
- Read the focused records (`C30E_E3B1C_F02A_LIFECYCLE_ARCHITECTURE.md`, `C30E_E3B1C_F01R2_WORKING.md`, `evidence/C30E_E3B1C_F01/live-topology-diagnostic.json`, `evidence/C30E_E3B1C_F01R2/identity-mechanism-investigation.json`) and bounded source sections (`e3b0_campaign.py` budget constants / `OwnedProcessTopology` / `stop_child_group` / `stop_owned_topology`; F01R2 ownership + lifecycle probe); the whole repository and handover history were not loaded.
- **F01 (historical topology authority) — RESOLVED (observations reconciled); authoritative birth ownership PENDING FEASIBILITY.** The committed F01 evidence observes a `debugserver` process (pid 43470, ppid 43466, own PGID 43470); F02A's "not established" is correctly read as birth-ownership/executable-location not established — not "no such process" — and the observation is NOT discarded because a filesystem search could not locate the binary. Recorded PPIDs (debugserver and inferior both `ppid=43466`=lldb) disagree with the narrative creator chain (lldb→debugserver→inferior); a `ps` snapshot PPID is not authoritative birth ownership, so the creator chain remains the F02B-2 empirical question. Observed topology is distinguished from authoritative birth ownership.
- **F02 (identity across exec) — PENDING FEASIBILITY; the §3.4 affirmative statement is UNSUPPORTED AS STATED.** Only PID stability is established (POSIX: exec does not change PID). pidversion / audit-token-field / task-port exec-stability on the installed host are unverified hypotheses — the F01R2 probe tested no `exec` (no exec/second-image result in `identity-mechanism-investigation.json`, none in the probe sources). F02A §3.4/§2.C state exec-survival affirmatively but must be hedged to match §2.B's own "Exec-stability must be confirmed on the installed host (F02B-1)."
- **F03 (termination gateway coverage) — RESOLVED (enforceable boundary defined; residual limitation stated honestly).** The §4 gateway mechanically enforces only signals our own supervisor/adapter code initiates (deny-by-default birth-bound registry, per-request authority reconciliation, registry-only cleanup). It cannot intercept or gate LLDB/debugserver-internal terminations (e.g. `SBProcess.Kill`→`PT_KILL` numeric-fallback, debugserver detach/exit kills). Any end-to-end termination-safety claim is over-broad; debugger-mediated control is bounded observation, not gateway enforcement.
- **F04 (safe feasibility experiments) — RESOLVED (unsafe control removed; safety preconditions defined); mechanism implementation pending.** F02B-3's negative control requiring real debugger `Kill` against a non-target/fabricated process is REMOVED (with the documented numeric fallback it could deliver a real signal to an unrelated identity — the F01R2 legacy-deviation class); invented identities are tested exclusively through recording/denying stand-ins. A mechanism-enforced safety precondition (gateway-only signal path with no bypass, controlled-path independently-established birth-bound registration, unchanged admission, armed absolute deadline + independent watchdog, Phase A passed) and autonomous bounded fixture exit (fixture exits on its own even if ownership acquisition fails; never a numeric-kill fallback) are required before any live lifecycle experiment.
- **F05 (cleanup contract) — RESOLVED (reconciled; budgets preserved; missing evidence never becomes success).** The supervisor is parent only of the debugger; reaping (`waitpid`) applies to direct children, while debugger-created descendants require authoritative exit observation (kqueue `NOTE_EXIT` / nonce-checked debugger report) — an unobserved/reparented/unbindable descendant is `ORPHANED_UNOBSERVED` → fail-closed UNKNOWN, never PASS and never a numeric kill. The 120 s execution ceiling (`OUTER_SECONDS`) and the 30 s graceful + 10 s forced single aggregate cleanup budget are preserved and kept distinct (cleanup budget anchored at cleanup initiation, no per-process resets, `bounded` measured not asserted); missing exit/reaping evidence is never converted into cleanup success.
- Proposed a SMALLER feasibility sequence (the F02B-1…5 matrix is NOT repeated): **Phase A** deterministic qualification-gateway controls (model-free, zero real processes/signals; invented identities via recording/denying stand-ins) as the mechanism-enforced safety precondition; then **Phase B** the minimum model-free experiment for the crux — a bounded model-free `lldb` topology + descendant birth-bound acquisition probe (harmless stand-in inferior, no termination/race matrix, ≤2 sequential runs, autonomous bounded fixture exit) to authoritatively establish the creator chain and a definite descendant-acquisition feasibility result. F02B-1/-3/-4 deferred. **No experiment is authorized to execute now.**
- **Only the two authorized documentation files were modified:** `docs/experiments/C30E_E3B1C_F02AR1_WORKING.md` (new) and this handover (append). No implementation, test, historical contract or accepted evidence changed. No test execution, fixture launch, debugger session, process signalling, privilege/entitlement change, actual Colibri model launch, approved engine execution, production authority issuance, R3 recovery/migration/ledger modification, campaign regeneration, launch/campaign-budget change, feature merge/advance, optimization, E4/E5 or C31. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` and review baseline `35b3554d…` preserved. **STOP for independent review; no self-acceptance.**

## E3B1C-F02B-AR1 — Deterministic Qualification Gateway Recovery (2026-12-21)

- **Assignment:** E3B1C-F02B-AR1 — Deterministic Qualification Gateway Recovery. Authorized baseline `ff4e5b23f573f3e5767f8e5b5e88a0cbc9586480`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual remote review ref and protected local/remote feature ref all matched their baselines. Worktree clean before modification.
- **Unpublished previous gateway preserved.** The unpublished `deterministic_gateway/__init__.py` (4014 bytes, untracked) was preserved in private recovery directory `/tmp/colibri_f02b_ar1_recovery_20261221/` with SHA-256 checksum before replacement. No `git clean` or destructive reset was used.
- **Minimal deterministic qualification gateway implemented.** No import-time monkey-patching; explicit gateway invocation; in-memory synthetic identity handles; creation receipts issued through controlled simulated creation path; no caller-controlled mutable authority allowlist; stale, replaced, ambiguous and unknown identities refused by default; recording/denying backend only.
- **Eight NEW isolated controls (A–H) implemented and passed.** Controls: A (unknown identity refused), B (fabricated creation receipt rejected), C (discovery-only identity refused), D (stale/replaced identity refused), E (ambiguous ownership refused), F (valid simulated ownership reaching recording backend only), G (backend denial), H (attempted gateway bypass rejected by independent test guard). All 8 passed. Case H genuinely exercises independent guard enforcement without delivering an actual OS signal.
- **Independent deterministic safety guard established.** `e3b1c_f02b_ar1_safety_guard.py` patches forbidden process-creation and signalling primitives to raise `ForbiddenOperationError`. This is test-safety enforcement, not a security sandbox.
- **Historical qualification controls and accepted production execution code not modified.** Only new files added.
- **Compact evidence:** `docs/experiments/evidence/C30E_E3B1C_F02B_AR1/qualification_controls.json`. **Working record:** `docs/experiments/C30E_E3B1C_F02B_AR1_WORKING.md`. **Checksums:** `docs/experiments/evidence/C30E_E3B1C_F02B_AR1/SHA256SUMS` (generated after commit).
- **Tested implementation revision:** the commit including the new gateway, safety guard, controls, evidence, working record and handover append (exact hash reported after commit). **Publication revision:** same commit. **Actual verified remote HEAD:** to be verified after push.
- **Boundaries observed:** no historical live-suite reruns, no live fixtures or debugger sessions, no real process signals or fixture process creation, no model launches or privilege changes, no production authority issuance, no campaign recovery/regeneration/ledger changes, no feature merge. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` and review baseline `ff4e5b23…` preserved.
- **Disposition:** deterministic qualification mechanism for Phase A; does NOT qualify production lifecycle; NOT self-accepted. Architecture remains `CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for independent review.**

## E3B1C-F02B-AR2 — Deterministic Authority Invariant Closure (2026-12-22)

- **Assignment:** E3B1C-F02B-AR2 — Deterministic Authority Invariant Closure. Authorized baseline `48a40f728362514e793354e59b3f23ca3c88deb8`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification; all six AR1 evidence checksums re-verified and AR1 evidence preserved unmodified. The existing Case H (containing `os.kill(1, 9)`) was **not executed** at any point.
- **F01 closed — creation authority binding.** `IdentityRegistry.register()` now requires exact correspondence between the issued receipt, the authoritative creation record and the supplied identity handle (`receipt.identity_token == identity.token` and `receipt.sequence == identity.generation`); a genuine receipt presented for another identity or generation is rejected.
- **F02 closed — one consistent authority invariant.** `IdentityRegistry.authority_decision()` implements the single invariant (record exists; handle matches exactly including generation; state BOUND; receipt present; receipt valid in issuance log; receipt bound to the exact handle) and is consumed by every gateway request. Write paths enforce it: receipt replay cannot restore revoked authority; `replace()` structurally invalidates the previous identity; `get()` returns defensive copies (public lookup cannot mutate internal authority); duplicate registration cannot erase revocation; ambiguity/observation loss remain fail-closed.
- **F03 closed — safe test enforcement.** Case H `os.kill(1, 9)` removed; no real signal is attempted against any PID. The independent guard is installed and verified (identity check) **before** the qualification code is loaded (fail-closed precondition; `SystemExit` if unmet). Bypass attempts are exercised exclusively against inert recording/denying substitutes that record and raise without ever calling the original primitive; guard installation, coverage (12 forbidden symbols) and refusal verified; guard removed only after all guarded code executed and restoration verified. The guard states honestly that Python monkey-patching is not a general security sandbox.
- **F04 closed — verification completeness.** The eight control families strengthened **in place** (no redundant suite): B adds wrong-identity/wrong-generation genuine receipts; C adds discovered-token-guessed-generation refusal; D adds receipt replay after revocation and actual simulated replacement; E adds mutation attempts against returned records; G adds backend exception (unqualified, no propagation) and backend override attempt (cannot override a negative gateway decision); H rewritten to inert-substitute guard-refusal verification. Valid synthetic operation control F preserved. 8/8 PASS, exit 0, executed **only from the committed implementation tree** `d1c507c859d59a2c82774bb4e3b2bf7651a4e9bc`.
- **Mutation discrimination evidence (scratch copies, not published controls):** removing the F01 binding check → control B fails; allowing replay to restore revoked authority → control D fails; allowing backend override of a negative decision → refusal-asserting controls A/B/C/D/E/G fail; non-refusing guard substitute → control H fails.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F02B_AR2/qualification_controls.json` and `SHA256SUMS`. **Working record:** `docs/experiments/C30E_E3B1C_F02B_AR2_WORKING.md`. **Evidence publication:** separate commit after the implementation commit, establishing post-commit qualification.
- **Boundaries observed:** no live fixtures; no real process creation or signals by qualification controls; no debugger sessions; no model launches; no production lifecycle modification; no campaign recovery/regeneration/ledger changes; no feature merge; AR1 evidence and all historical controls preserved; only the existing review branch committed and pushed. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` preserved.
- **Disposition:** F01–F04 closed at mechanism level within deterministic qualification scope; production lifecycle NOT qualified; NOT self-accepted. Architecture remains `CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for independent review.**

## E3B1C-F02B-B — Debugger Descendant Identity Feasibility (2026-12-21)

- **Assignment:** E3B1C-F02B-B — Debugger Descendant Identity Feasibility. Authorized baseline `aa3c7b5838d28811b913488dc971bc7465ee5255`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Before modification, `git worktree list` located the registered review worktree; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines (protected branch unchanged); worktree clean. Only the three authorized records were read (F02AR1, F02B-AR2 working records and `identity-mechanism-investigation.json`); bounded installed-interface inspection only (`command -v`, `xcrun --show-sdk-path`, SDK header greps, bounded `debugserver` binary search), with no debugger session and no process created or signalled.
- **DECISION: B — REQUIRED_AUTHORITY_UNAVAILABLE.** The installed macOS debugger workflow does not provide a usable, independently verifiable birth-bound authority mechanism over the full debugger-created topology within the no-privilege-change boundary.
- **Authority vs. observations.** Birth authority = identity captured at creation binding the specific instance (`audit_token_t`: pid + pidversion + asid, or equivalently bound task right), usable via `proc_*_with_audittoken` and robust to PID reuse. Discovery, PPID, PID, PGID, timestamp and kqueue `NOTE_EXIT` are observations, not authority (racy, reparentable, reusable, or non-causal); F01's PPID snapshot even contradicts its recorded `lldb → debugserver → inferior` narrative, and F01 shows three distinct PGIDs.
- **Per-target verdict.** Directly created debugger (controlled path): **available, bounded, independently verified** — F01R2 child self-reports `TASK_AUDIT_TOKEN` via `task_info(mach_task_self(), …)` over a creation-time pipe; exact token terminated own child, wrong pidversion rejected `ESRCH` (`errno=3`), kqueue exit seen, child reaped, `external_process_signals=0`. Debugger-created `debugserver`, inferior and other descendants: **unavailable** — we do not create them and they do not cooperate; no `proc_pidaudittoken` SPI exists in the installed SDK to derive a birth token from a discovered PID; `task_for_pid` is privilege-gated; Endpoint Security is absent from the installed SDK; audit-pipe/kernel-trace routes need root/entitlements.
- **Interface classes kept distinct.** Installed availability: `proc_signal_with_audittoken`/`proc_terminate_with_audittoken`/delegates, `audit_token_t` and `audit_token_to_pidversion` present; `proc_pidaudittoken` absent; `task_for_pid` obsolete/privileged; `debugserver` binary located under CommandLineTools LLDB.framework (correcting the historical "not found on disk" wording without changing the conclusion). Documented semantics: token binds PID instance via pidversion; `NOTE_TRACK` unsupported since 10.5; upstream LLDB source not assumed to match the installed Apple debugger (`source_parity_limit`). Empirically verified: only the direct-child case; no descendant acquisition, no exec/pidversion/task-port stability, no installed `SBProcess.Kill` identity-safety proof.
- **Safety precondition.** The minimum model-free probe (bounded `lldb` + harmless stand-in, topology/acquisition observation, no termination, ≤2 sequential runs) cannot be safely proposed: the complete disposable topology is not bounded under failure of acquisition, inferior suspension (an in-inferior watchdog does not run while suspended), unexpected debugger exit (reparent to `launchd`; supervisor not parent; three PGIDs; no unprivileged subreaper/PID namespace/cgroup on macOS), an unreconciled descendant (`ORPHANED_UNOBSERVED` fail-closed leaves a survivor), or deadline expiry (no token, numeric kill forbidden). The accepted synthetic qualification gateway is not a production process-containment mechanism (Phase A 8/8 + four AR2 regressions + six checksums establish only in-process deny/record behaviour; AR2 guard is not a security sandbox; F03 cannot gate debugger-internal terminations).
- **AR2 restoration limitation recorded.** Original callable identities must be retained and substitutes left installed until restoration is *actually verified in the same run*; a restoration check is a controlled-test fact, not proof of general operating-system isolation.
- **Smallest alternative worth considering (not executed/authorized).** Restrict the ownership domain to the directly created debugger (the one positive bounded channel) and treat `debugserver`/inferior/helpers as observation-only and outside our signalling authority; enforce cleanup solely via token-based signalling with unbound descendants recorded `UNKNOWN`/fail-closed, never a numeric kill. Residual: still cannot force-terminate reparented descendants after a deadline without an OS birth-notification/capability channel, which needs separately authorized privilege-reviewed scope.
- **Only two authorized publication files modified:** `docs/experiments/C30E_E3B1C_F02B_B_WORKING.md` (new) and this handover (append). No implementation, test, evidence, ledger or contract change. No debugger session, fixture launch, process signal, model launch, privilege/entitlement change, production lifecycle modification, campaign recovery/regeneration, launch-budget change or feature merge. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` and review baseline `aa3c7b58…` preserved. **STOP for independent review; no self-acceptance.**

## E3B1C-F03A — Debugger-Free Cooperative Evidence Export Prototype (2026-12-22)

- **Assignment:** E3B1C-F03A — Debugger-Free Cooperative Evidence Export Prototype. Authorized review baseline `997a6608d28aef3529bb9c1a240665cdc4f6dccc`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification. Per the independent F02B-B decision (`REQUIRED_AUTHORITY_UNAVAILABLE`), LLDB process-ownership investigation was NOT continued; this assignment investigated cooperative export of the existing finalized CCTV evidence WITHOUT a debugger.
- **Read for continuity (authorized scope):** F02B-B feasibility record; `c/c30e_cctv_capture.[ch]` (evidence assembly, finalize/release boundary); `c/tests/m5b_lldb.py` (blocked debugger extraction); `c/tests/c30e_cctv_fresh_reader.py` (historical reader / frozen-validator wrapper); `c/tests/test_e3b1br2_observation_fixture.c` (accepted genuine-capture fixture + release-boundary order); validator boundary (`c30e_cctv_validator.h`, `validate_c30e_cctv_fresh.c`).
- **Result — established at prototype level.** A minimal TEST-SIDE prototype (`c/tests/c30e_cctv_cooperative_export.[ch]`) consumes GENUINE finalized evidence from the unmodified recorder/capture implementation and copies the approved pointer-free logical records (manifest, final stats, scope, event records, explicit scalar metadata) into CALLER-PROVIDED BOUNDED STORAGE at the existing release boundary (immediately before `c30e_cctv_capture_evidence_release`). The pointer-containing evidence struct is NEVER serialized; no process addresses, dumps, prompt/completion data or private paths. Genuine capture facts (quality failures, loss, abandonment, cleanup) preserved verbatim; completeness/success never fabricated. Distinct cooperative-prototype role/version (`c30e-f03a-cooperative-prototype-v1`); NO debugger-extraction / zero-inferior-write / debugger-host-timing claim. No new recorder; accepted capture implementation, schema, production engine, frozen validator, historical reader and debugger extraction path UNMODIFIED (verified: `git diff` over those paths empty).
- **Resource/execution boundaries.** Accepted limits preserved and accounted: 965-event bound (805+160), 512-byte records (compile-time asserted), 16 commands/forward + two-forward limit (capture-enforced, unchanged), single producer, 64 MiB aggregate ceiling (transfer storage exposed via `c30e_coop_export_required_bytes`; observed 3-event capture = 2064 bytes, aggregate 1,583,776 ≤ 64 MiB). Checked arithmetic, bounded writes, all-or-nothing (any failure → `written=0`, no partial publication). No background workers, subprocesses, debugger sessions or unbounded I/O.
- **Qualification.** Eight bounded deterministic controls (`c/tests/test_e3b1c_f03a_cooperative_export.c`) run from the committed implementation tree `0438d144f62212dee6e82dadf641915107bad68d`: genuine capture+finalize+export; exact logical-record preservation; observer-OFF fail-closed; capacity boundary + overflow/malformed refusal; missing/invalid evidence; no partial success; ownership/release; frozen-validator structural compatibility. **8/8 PASS, exit 0.** Frozen validator (unmodified) public API with conservative profile: API `OK`, classification `INDETERMINATE`, completeness `0`, 11 non-structural findings, ZERO structural findings — demonstrates SHARED LOGICAL RECORD COMPATIBILITY, explicitly DISTINCT from complete extraction qualification. No subprocesses/signals/debugger/hang-injection/forced-termination/model launches/Metal dispatch.
- **Production integration recommendation (NOT implemented).** Smallest future integration point: supervisor-provisioned bounded shared buffer (or inherited fixed-capacity descriptor) at the existing release boundary, engine given no arbitrary output path. New qualification identified (none implemented): direct-child birth-bound authority (F02B-B's one positive bounded result); transfer integrity + attempt provenance; crash/incomplete-transfer refusal; added memory + timing interference; new executable identity + authorization binding.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03A/cooperative_export_controls.log`, `cooperative_export_verdict.json`, `SHA256SUMS`. **Working record:** `docs/experiments/C30E_E3B1C_F03A_WORKING.md`. **Evidence publication:** separate commit after the implementation commit (post-commit qualification).
- **Boundaries observed:** no model launches, no Metal dispatch, no debugger sessions, no privilege changes, no production source changes, no production authority issuance, no R3 recovery/migration/ledger changes, no campaign regeneration/budget changes, no feature merge/optimization/E4/E5/C31. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` preserved.
- **Disposition:** cooperative export established at prototype level with shared logical-record compatibility; NOT production integration, NOT complete extraction qualification, NOT self-accepted. Architecture remains `CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for independent review.**

## E3B1C-F03AR1 — Cooperative Export Boundary Closure (2026-12-22)

- **Assignment:** E3B1C-F03AR1 — Cooperative Export Boundary Closure. Authorized review baseline `daa9a947fc31d9bfb8099065635359300900764e`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification. Independent review had verified the F03A publication (seven checksums, protected-branch preservation) and accepted the cooperative export concept at prototype feasibility level; this assignment closes the component boundary defects before any cross-process transport implementation. **Only the cooperative prototype and its focused controls were modified**; accepted capture, observer, schema, production engine, frozen validator, historical reader, debugger path and previous evidence preserved unmodified (verified: `git diff` over those paths empty).
- **F01 closed — aggregate allocation enforcement.** The exporter now enforces the single 64 MiB aggregate ceiling with checked arithmetic BEFORE any destination write: `aggregate_allocation_bound + total_size <= 64 MiB`, using the FULL provisioned transfer storage (complete blob = `layout.total_size`, not merely bytes eventually written). Breach or arithmetic overflow refused (`C30E_COOP_EXPORT_AGGREGATE_EXCEEDED`), publishes nothing. Controls: exact ceiling (allowed), ceiling breach (independent repro: bound=64 MiB + transfer>0 refused), arithmetic overflow (bound near UINT64_MAX refused, no wraparound).
- **F02 closed — source extent and evidence consistency.** Before copying any event record the exporter reconciles `event_count` against `events_drained` and the recorded sink extent (`sink_allocation_bytes`), deriving the relationships from the accepted capture implementation (finalize sets `event_count = events_drained = sink.count`; sink array is `calloc(sink_capacity, sizeof(c30e_cctv_event))` with `sink_allocation_bytes = sink_capacity * sizeof(c30e_cctv_event)`); relationships hold under loss conditions. Asserts the ACTUAL `sizeof(c30e_cctv_event)` (compile-time), not only the max-size constant. Header documents trusted-C-caller valid-memory / lifetime / non-overlap preconditions and states honestly that metadata reconciliation is a consistency guard, NOT a proof that an arbitrary C pointer is valid. Negative controls use safely allocated synthetic inputs; no deliberately invalid pointer access. Refusal: `C30E_COOP_EXPORT_EVIDENCE_INCONSISTENT`. Controls: count-mismatch (event_count=2, events_drained=1) and extent-insufficient (count==drained==2, recorded extent=512) both refused.
- **F03 closed — alignment-safe validator qualification.** The control no longer casts the exported manifest (offset 212) / statistics (offset 332) locations to typed pointers (unaligned; required alignment 8; UB flagged by UBSan). It decodes into properly aligned local structures with bounded memcpy; the frozen validator is unchanged and the cooperative wire format preserved. The validator receives the ACTUAL exported snapshot identity (decoded manifest run id, cross-checked against the exported `snapshot_run_id`), not a substituted identity. Exact-preservation verification strengthened to cover ALL exported scalar metadata including non-zero quality and loss facts.
- **Qualification.** Eight original control families preserved; focused negative subcases added for F01–F03. Normal build 8/8 PASS exit 0 (no warnings); ASan+UBSan fail-fast build (`-fsanitize=address,undefined -fno-sanitize-recover=all`) 8/8 PASS exit 0 with ZERO sanitizer reports. UBSan alignment sanitizer independently probed (misaligned typed access flagged), confirming the configuration is active and the F03 defect class detectable; the fixed memcpy-decode path is clean. Export success distinguished from capture completeness (frozen-validator classification stays INDETERMINATE, completeness 0). NO claim of cross-process atomic publication, provenance qualification or production integration. No debugger sessions, model launches, Metal dispatch, forced-termination tests or numeric-PID signals.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03AR1/cooperative_export_controls.log` (normal + sanitizer runs from the committed tree), `cooperative_export_verdict.json`, `SHA256SUMS`. **Working record:** `docs/experiments/C30E_E3B1C_F03AR1_WORKING.md`. **Implementation revision (tested):** `fc764c8082ddaa83f11c75c4702711dff03ea492`; controls executed only from that committed tree. **Evidence publication:** separate commit after the implementation commit (post-commit qualification).
- **Boundaries observed:** no cross-process transfer implementation yet; no production authority issuance; no campaign recovery/ledger modifications; no feature merge. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` preserved.
- **Disposition:** F01–F03 closed at prototype level with normal and fail-fast ASan/UBSan qualification; NOT cross-process transport, NOT provenance qualification, NOT production integration, NOT self-accepted. Architecture remains `CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for independent review.**

## E3B1C-F03B — Bounded Cooperative Evidence Transfer (2026-12-22)

- **Assignment:** E3B1C-F03B — Bounded Cooperative Evidence Transfer. Authorized review baseline `058aec144d91fe69a973131b00cb7288a42ac4aa`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification. Independent review had verified the F03AR1 committed scope, seven checksums, branch isolation and F02/F03 corrections; those accepted corrections are preserved. **Only the cooperative prototype/exporter and its focused controls were modified**; production capture, recorder, schema, engine, frozen validator, historical extraction and debugger interfaces unmodified (verified: `git diff` over those paths empty). No general-purpose transport framework introduced.
- **F01 allocation residual closed.** The exporter's aggregate ceiling check now accounts for the ACTUAL PROVISIONED TRANSFER STORAGE (`storage->capacity`), not merely the serialized bytes (`layout.total_size`), with checked arithmetic BEFORE any destination write. Independent repro closed: required 528, capacity 529, bound = 64 MiB − 528 → true aggregate 64 MiB + 1 now REFUSED (`aggregate_exceeded`). Single 64 MiB ceiling preserved. Exporter controls: exact ceiling ok, breach refused, overflow refused, capacity-slack breach refused.
- **Bounded cooperative transfer prototype established** (`c/tests/c30e_cctv_cooperative_transfer.[ch]`), building on the accepted exporter: supervisor-provisioned bounded storage channel with a MODELED inherited descriptor (`descriptor_id` token + supervisor buffer); the producer never chooses a filesystem destination. Producer reconciles the aggregate BEFORE any write, exports the genuine finalized blob after a fixed 72-byte transport header, computes a bounded non-cryptographic FNV-1a-64 integrity checksum. Receiver INDEPENDENTLY verifies role/version, attempt identity, declared lengths vs actual storage bounds, aggregate (again, before accepting), final publication state, producer completion outcome, section/event consistency (incl. header-vs-blob aggregate-bound cross-check), logical-record ABI and transfer integrity. A producer completion marker alone NEVER establishes success. The verdict distinguishes transfer integrity, provenance and capture completeness; completeness is never established by transfer (always 0). No historical debugger metadata fabricated; historical reader not weakened; conservative frozen-validator interpretation preserved.
- **Resource accounting.** Aggregate reconciled before allocation (producer) and again before acceptance (receiver): capture bound + provisioned transfer storage (shared, counted ONCE — no double-count) + modeled mapping overhead (4096 B) + owned copies ≤ 64 MiB, all checked. 965-event bound, 512-byte records, single producer and capture limits preserved.
- **Focused qualification — nine deterministic controls** (valid transfer; observer-OFF refusal; insufficient/excessive capacity + exact ceiling + overflow; incomplete transfer; corrupted/malformed transfer; stale attempt identity; producer completion failure + marker-alone-insufficient; exact preservation + frozen-validator compatibility; resource accounting). Run from the committed implementation tree `c7c1d91edb3bef3850e15a0d2a270841882f6d82`: transfer 9/9 and exporter 8/8 PASS under normal AND fail-fast ASan+UBSan (`-fno-sanitize-recover=all`), zero sanitizer reports, exit 0. Export success distinguished from capture completeness (validator classification INDETERMINATE, completeness 0).
- **Cross-process qualification — NOT claimed; precise blocker reported.** A bounded direct-child model-free fixture was investigated but not used. Safe cross-process qualification cannot be established within this boundary because: (1) supervisor-provisioned bounded storage with inherited-descriptor semantics (memfd/mmap provisioning + inheritance to a direct child) is NOT demonstrated by existing evidence — F02B-B demonstrated cooperative TASK_AUDIT_TOKEN self-report over a creation-time pipe and direct-child reaping, not evidence-transfer descriptor provisioning; (2) the producer would be a new executable requiring identity/authorization binding not qualified here; (3) verified bounded cleanup safety for a complete transfer fixture (inherited-descriptor lifecycle + deterministic child exit + parent reaping + shared-storage unmapping, under no-signals/no-forced-termination/no-deliberate-hang) is new qualification. Deterministic in-process results are preserved; NO cross-process qualification is claimed from in-process simulation.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03B/cooperative_transfer_controls.log` (normal + sanitizer runs from the committed tree), `cooperative_transfer_verdict.json`, `SHA256SUMS`. **Working record:** `docs/experiments/C30E_E3B1C_F03B_WORKING.md`. **Tested implementation revision:** `c7c1d91edb3bef3850e15a0d2a270841882f6d82`. **Evidence publication revision:** separate commit after the implementation commit (reported in the final session report).
- **Boundaries observed:** no model launches, no approved engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no cross-process transfer implementation, no R3 recovery/migration/ledger modification, no campaign regeneration/budget changes, no feature merge, no optimization/performance claims. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` preserved.
- **Disposition:** F01 residual closed; bounded cooperative transfer prototype established and deterministically qualified in-process (normal + fail-fast ASan/UBSan); NOT cross-process transport qualification, NOT provenance qualification, NOT production integration, NOT self-accepted. Architecture remains `CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. **STOP for independent review.**

## E3B1C-F03BR1 — Transfer Acceptance Authority Closure (2026-12-22)

- **Assignment:** E3B1C-F03BR1 — Transfer Acceptance Authority Closure. Authorized review baseline `662251f999483f24af4bf111f402abc5e2016213`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification.
- **Counterexamples reproduced against the committed baseline** (built and run before modification): A `declared_total_size=0` accepted; B relabelled attempt ID with unchanged checksum accepted; C changed `descriptor_id` accepted; D successful production then failed production into the same channel → old evidence accepted; E blob `header_size=0` with recomputed checksum accepted; F blob `final_snapshot_available=0` with recomputed checksum accepted. Evidence: `docs/experiments/evidence/C30E_E3B1C_F03BR1/counterexample_reproduction.log`.
- **Receiver-owned acceptance contract established** (`c/tests/c30e_cctv_cooperative_transfer.[ch]`): declared total size reconciled exactly against header+blob; complete required blob format validated (magic/version/role/header size/total/evidence version/section boundaries/finalized-evidence conditions); fresh single-use supervisor-owned attempt and channel identity with explicit publication lifecycle (`FRESH`/`PUBLISHED`/`INVALIDATED`); transport metadata bound into the FNV-1a-64 integrity checksum; failed/incomplete production invalidates prior evidence via the existing interface; exporter success separated from supervisor-observed producer completion evidence; aggregate reconciled against receiver-owned provisioning facts including modeled overhead (4096 B) and additional owned copies; verdict terminology distinguishes format/integrity/attempt/provenance/completion/completeness. The single 64 MiB ceiling is preserved.
- **Focused qualification.** Nine pre-existing transfer controls preserved plus eight new discriminating controls (A–F, receiver-owned completion, accept-path resource accounting). Transfer 17/17 and exporter 8/8 PASS under normal AND fail-fast ASan+UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`), zero sanitizer reports, exit 0. Evidence: `docs/experiments/evidence/C30E_E3B1C_F03BR1/` (logs, `cooperative_transfer_verdict.json`, `SHA256SUMS`).
- **Working record:** `docs/experiments/C30E_E3B1C_F03BR1_WORKING.md`.
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no cross-process transfer implementation, no R3 recovery/migration/ledger modification, no campaign regeneration/budget changes, no feature merge, no optimization/performance claims. Production capture, recorder, schema, engine, frozen validator, historical extraction and debugger interfaces unmodified. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` preserved.
- **Disposition:** six counterexamples closed by one receiver-owned acceptance contract; existing control families preserved with discriminating controls added; NOT cross-process transport qualification, NOT provenance qualification, NOT production integration, NOT self-accepted. **STOP for independent review.**

## E3B1C-F03BR2 — Transfer Safety Invariant Closure (2026-12-22)

- **Assignment:** E3B1C-F03BR2 — Transfer Safety Invariant Closure. Authorized review baseline `bf6642f177c21a9ec0d667237b91b267a1a3ec2f`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification.
- **Residuals reproduced against the committed baseline** (built and run before modification): F01 `produce(NULL)` returned `INVALID_ARGS` before invalidating the channel → stale evidence accepted; F02 accept path computed `OVERHEAD + owned_copy_bytes` before checked arithmetic → `UINT64_MAX` owned copies accepted (wrap); F03 receiver read `final_snapshot_available` before establishing scalar-section extent; F04 verdict fields defaulted to positive values before checks were evaluated → unevaluated checks reported as verified. Evidence: `docs/experiments/evidence/C30E_E3B1C_F03BR2/residual_reproduction.log`.
- **Three invariants established and enforced:** (1) no failed operation leaves acceptable stale evidence — every failed production involving an existing channel invalidates its publication authority, including the NULL-evidence early return; (2) no unchecked arithmetic participates in resource accounting — all intermediate additions checked, accept path passes overhead and owned copies separately; (3) no field is accessed before its extent is validated — minimum structural extent established before any section-specific field is read.
- **Focused qualification.** All 17 transfer and 8 exporter controls preserved, plus 4 new discriminating controls (F01 null-evidence invalidation; F02 UINT64_MAX and boundary values; F03 truncated blobs at section boundaries; F04 verdict consistency). Transfer 21/21 and exporter 8/8 PASS under normal AND fail-fast ASan+UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`), zero sanitizer reports, exit 0. Evidence: `docs/experiments/evidence/C30E_E3B1C_F03BR2/` (logs, `cooperative_transfer_verdict.json`, `SHA256SUMS`).
- **Working record:** `docs/experiments/C30E_E3B1C_F03BR2_WORKING.md`.
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no cross-process transfer implementation, no R3 recovery/migration/ledger modification, no campaign regeneration/budget changes, no feature merge, no optimization/performance claims. Production capture, recorder, schema, engine, frozen validator, historical extraction and debugger interfaces unmodified. R3 remains STOPPED (one attempt consumed, three remaining). Protected feature HEAD `0c6f18b4…` preserved.
- **Disposition:** four residuals closed under three simple invariants; all F03BR1 improvements and qualification obligations preserved; NOT cross-process transport qualification, NOT provenance qualification, NOT production integration, NOT self-accepted. **STOP for independent review.**

## E3B1C-F03BR2-Q1 — Qualification Record Closure (2026-12-22)

- **Assignment:** E3B1C-F03BR2-Q1 — Qualification Record Closure. Authorized review baseline `626b5a22b467ff14b593e1cb3a9bb9c2c3762eed`; implementation under qualification `755839448804d309e58567373aee69c453b171bd`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification.
- **Exact tested source revision:** `755839448804d309e58567373aee69c453b171bd` (extracted via `git archive` into a clean temporary directory; no working-tree modifications).
- **Build and execution commands** recorded in `docs/experiments/evidence/C30E_E3B1C_F03BR2_Q1/qualification_record.json`: Apple clang 21.0.0 (clang-2100.4.1.1), target `arm64-apple-darwin27.2.0`; normal (`-O1`) and fail-fast ASan/UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`) builds; all four commands exit 0.
- **Qualification obligations accounted for:** all 17 F03BR1 transfer controls preserved; all 4 F03BR2 discriminating controls (F01–F04); all 8 exporter controls preserved; normal and fail-fast ASan/UBSan builds from the committed implementation tree; evidence bound to the implementation SHA.
- **Results:** transfer 21/21 and exporter 8/8 PASS under normal AND fail-fast ASan/UBSan, zero sanitizer reports, exit 0. Verdict: **QUALIFIED**.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03BR2_Q1/` (logs, `qualification_record.json`, `SHA256SUMS`). **Working record:** `docs/experiments/C30E_E3B1C_F03BR2_Q1_WORKING.md`.
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no cross-process transfer implementation, no R3 recovery/migration/ledger modification, no campaign regeneration/budget changes, no feature merge, no optimization or performance claims. Production capture, recorder, schema, engine, frozen validator, historical extraction and debugger interfaces unmodified. R3 remains STOPPED. Protected feature HEAD `0c6f18b4…` preserved.
- **Disposition:** explicit, reproducible qualification provenance established and bound to the implementation SHA. **STOP for independent review.**

## E3B1C-F03C1 — Cross-Process Qualification Contract (2026-12-22)

- **Assignment:** E3B1C-F03C1 — Cross-Process Qualification Contract. Authorized review baseline `0a032bfc1aadaf5075220a16e919cf4c833f2b73`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification.
- **Existing capability inventory:** cooperative export and in-process transfer prototype established (F03A/F03AR1/F03B/F03BR1/F03BR2/F03BR2-Q1); cross-process exchange, inherited-descriptor transport, independent cross-process receiver acceptance, cross-process completion observation, cross-process resource release and cross-process provenance are all UNQUALIFIED.
- **Cross-process contract:** bounded evidence exchange via supervisor-provisioned bounded storage (memfd/mmap or inherited descriptor; producer never chooses a filesystem destination); independent receiver acceptance (role/version, ABI, attempt identity, declared lengths vs bounds, section/event consistency, FNV-1a-64 integrity, publication state, producer completion outcome — never a producer-written completion marker alone); explicit cooperating producer provenance as a separate verdict dimension; normal completion observation (supervisor-observed flag AND producer export success, reported separately); resource release/ownership with the single 64 MiB ceiling preserved and aggregate reconciled before any storage write; refusal when required facts are unavailable; verdict separation (transfer integrity, provenance, ABI, capture completeness always 0).
- **Qualification matrix:** normal operation, incomplete evidence, unavailable provenance, resource-bound refusal, normal resource release — each with existing evidence, remaining requirement, expected observable result, acceptance criterion and limitations. Synthetic data only; explicitly cooperating test components.
- **Feasibility:** no architectural blocker identified; smallest next scope is a supervisor-provisioned bounded shared-memory channel with inherited descriptor, exercised by a synthetic two-process fixture reusing the accepted exporter/transfer code paths. NOT implemented in this assignment.
- **Boundaries observed:** no implementation source changes, no live test-process launches, no debugger sessions, no production authority issuance, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** contract established; NOT cross-process qualification; NOT production integration; NOT self-accepted. **STOP for independent review.**

## E3B1C-F03C2 — Cooperative Cross-Process Fixture Qualification (2026-12-22)

- **Assignment:** E3B1C-F03C2 — Cooperative Cross-Process Fixture Qualification. Authorized review baseline `cb47d072091e3c029bfc3459cd076d49cf46bede`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification.
- **Implementation:** `c/tests/test_e3b1c_f03c2_cross_process.c` — synthetic two-process fixture (producer + receiver, supervisor-provisioned bounded temp file). Reuses the accepted exporter and receiver-acceptance contract unchanged. No general-purpose transport framework.
- **Qualification contract refinements:** attempt binding distinguished from authenticated producer provenance (never claimed); header and resource accounting derived from actual implementation representation (actual transfer header, actual `c30e_coop_layout`); producer export success distinguished from independently observed normal completion.
- **Focused qualification:** 7/7 controls PASS under normal AND fail-fast ASan+UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`), exit 0, zero sanitizer reports. Regression controls preserved: transfer 21/21 and exporter 8/8 PASS.
- **Resource accounting:** single 64 MiB aggregate ceiling preserved; checked arithmetic; modeled overhead (4096 B) documented separately from measured quantities; no double-counting of shared storage.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2/` (logs, `SHA256SUMS`). **Working record:** `docs/experiments/C30E_E3B1C_F03C2_WORKING.md`.
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** prototype feasibility established; NOT production qualification; NOT self-accepted. **STOP for independent review.**

## E3B1C-F03C2-R1 — Fixture Qualification Closure (2026-12-22)

- **Assignment:** E3B1C-F03C2-R1 — Fixture Qualification Closure. Authorized review baseline `719cfe65345cab6cd29639402bda0bdcfb0cee84`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification.
- **Build and execution identity:** tested implementation revision `719cfe65345cab6cd29639402bda0bdcfb0cee84`; executable SHA-256 recorded (normal `55c4207a…`, ASan+UBSan `d4659402…`); supervisor invokes producer/receiver via `execl` with explicit executable path; normal and sanitizer configurations distinguished throughout.
- **Completion and verdict consistency:** completion-observation outcomes validated before reporting successful normal completion; attempt binding, transfer integrity, producer provenance, export success and observed completion kept as distinct facts; authenticated provenance NOT claimed.
- **Resource accounting:** receiver reads temp file into independently owned memory (not shared storage); `owned_copy_bytes` = file size passed to accept path; producer accounts for its own provisioned storage; single 64 MiB aggregate ceiling preserved; aggregate-ceiling qualification distinguished from insufficient-capacity qualification.
- **Discriminating controls:** 7/7 controls PASS; each negative control verifies its intended refusal outcome (exit codes 10/11/12/13), not merely an unsuccessful exit; test infrastructure failures (exit 1) distinguished from expected validation refusals; logical-record preservation strengthened beyond event-count equality (actual event records compared via `memcmp`); normal resource release verified explicitly.
- **Qualification evidence:** regression controls preserved (transfer 21/21 and exporter 8/8 PASS); fixture 7/7 PASS under normal AND fail-fast ASan+UBSan, exit 0, zero sanitizer reports; evidence bound to tested implementation revision; build commands, execution results and exit statuses recorded.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2_R1/` (logs, `SHA256SUMS`). **Working record:** `docs/experiments/C30E_E3B1C_F03C2_R1_WORKING.md`.
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** prototype feasibility established; NOT production qualification; NOT self-accepted. **STOP for independent review.**

## E3B1C-F03C2-R2 — Qualification Reconciliation (2026-12-22)

- **Assignment:** E3B1C-F03C2-R2 — Qualification Reconciliation. Authorized review baseline `703fc9e4bf9d0165ca007d907c1f2a1898f3becd`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification.
- **Requirement reconciliation:** every R1 requirement identified with exact implementation location, actual behavior, corresponding control, expected observable result and remaining discrepancy. Confirmed residuals closed: verified normal completion observation (supervisor waits for producer exit 0, receiver validates accepted + integrity + attempt_binding + abi + export_success + completion_observed); aggregate resource-ceiling accounting distinguished from insufficient capacity (control 5: receiver-owned copies breach ceiling → aggregate_exceeded; control 6: producer tiny capacity → capacity_insufficient); receiver provisioning bounds validated before resource allocation (size ≤ 64 MiB ceiling before malloc); logical-record preservation verified at receiving boundary (blob size matches file size after acceptance); normal cleanup outcomes verified (temp file and directory removed after each control); misleading control names and verdict descriptions corrected (attempt_binding not provenance); attempt binding distinguished from authenticated provenance (authenticated provenance NOT claimed).
- **Qualification provenance:** implementation SHA `45da0f1a7b3f3e7b44ad86608cccb8aa866c39ee`; build configuration Apple clang 21.0.0, `arm64-apple-darwin27.2.0`; normal (`-O1`) and fail-fast ASan/UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`); executable checksums recorded (normal `b5a4b263…`, ASan+UBSan `f11bcf83…`); actual execution commands recorded; individual control outcomes 8/8 PASS; execution exit statuses recorded.
- **Acceptance matrix:** all obligations ESTABLISHED except authenticated provenance (NOT established — attempt binding only). Prototype feasibility NOT classified as production qualification.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2_R2/` (logs, `SHA256SUMS`). **Working record:** `docs/experiments/C30E_E3B1C_F03C2_R2_WORKING.md`.
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** prototype feasibility established; NOT production qualification; NOT self-accepted. **STOP for independent review.**

## E3B1C-F03C2-R3 — Scoped Prototype Closure (2026-12-21)

- **Assignment:** E3B1C-F03C2-R3 — Scoped Prototype Closure. Authorized review baseline `e31bb34009b7f3983e923eeb026074f4788ab18e`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean; no upstream configured. The current implementation revision `45da0f1a…` (R2) is the parent of the authorized baseline. No baseline discrepancy.
- **Implementation:** commit `4bfa79f55f2fb3e475a435f17e318448fd073e97` (committed before qualification); only `c/tests/test_e3b1c_f03c2_cross_process.c` changed. A: supervisor validates producer completion outcome before completion is reported; producer no longer asserts supervisor observation; new `completion_validation_gating` control. B: normal controls declare ACTUAL receiver-owned allocation (`owned_copy_bytes=2144`) instead of `0`; synthetic accounting-only ceiling control retained (`67108865`); 64 MiB ceiling preserved. C: receiver verifies logical-record CONTENT against known synthetic reference records (`{CREATED, BEGIN, END}`), not length alone; new `record_content_mismatch_refusal` control (code 15). D: control renamed `attempt_mismatch_refusal`; attempt binding distinguished from authenticated provenance, which is NOT introduced and remains NOT QUALIFIED.
- **Qualification:** sources from `git archive 4bfa79f55f2fb3e475a435f17e318448fd073e97` in a clean temp directory (test source SHA-256 `bd1675a7…`); Apple clang 21.0.0, `arm64-apple-darwin27.2.0`, `-std=c11 -O1 -DC30E_CCTV_ENABLED=1 -Ic`, fail-fast `-fsanitize=address,undefined -fno-sanitize-recover=all`, `-lpthread`; six builds exit 0, six executions exit 0, executable SHA-256 recorded. Fixture 10/10 PASS (eight retained + two new discriminating controls), transfer 21/21 PASS, exporter 8/8 PASS, in BOTH normal and fail-fast configurations; zero sanitizer reports. Actual measurements, modeled quantities and unverified claims separated in the qualification record.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2_R3/` (logs, exit statuses, `qualification_record.md`, `SHA256SUMS`). **Working record:** `docs/experiments/C30E_E3B1C_F03C2_R3_WORKING.md`. **Reconciliation:** `docs/experiments/C30E_E3B1C_F03C2_R3_RECONCILIATION.md`. **Evidence publication:** separate commit after the implementation commit.
- **Boundaries observed:** no production component changes, no unrelated process interaction, no debugger sessions or external process inspection, no native signals or forced termination, no deliberately hanging fixtures, no privilege changes, no model launches or Metal dispatch, no production authority issuance, no feature merge, no campaign/ledger modification, no research archive/workspace cleanup. Protected feature HEAD `0c6f18b4…` preserved. R3 campaign remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** bounded cooperative synthetic cross-process prototype feasibility established; NOT authenticated provenance (NOT QUALIFIED), NOT production lifecycle qualification, NOT production integration, NOT campaign recovery, NOT general-purpose transport; NOT self-accepted. **STOP for independent review.**

## E3B1C-F03C2-R3A — Final Completion Gate (2026-12-22)

- **Assignment:** E3B1C-F03C2-R3A — Final Completion Gate. Authorized review baseline `629445689c026d5c9de1296f709d40f721150b7f`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification.
- **Authorized correction (requirement A residual):** `validate_completion_outcome` now returns a tri-state: 1 = observation succeeded AND outcome successful; 0 = observation succeeded AND outcome unsuccessful (observed unsuccessful producer outcome); -1 = observation FAILED (artifact unavailable / short header / read error). An observation failure is NOT evidence of successful normal completion and is distinguished from an observed unsuccessful producer outcome. The completion-observation operation must succeed before its resulting status is interpreted. All callers updated to `validated == 1 ? "1" : "0"`. New discriminating control `observation_failure_distinction` (control 11) demonstrates the distinction.
- **Qualification provenance:** implementation SHA `a10730d452d505c4f802884092feb40d19ba468a`; tested source SHA-256 `883abdac…`; build configuration Apple clang 21.0.0, `arm64-apple-darwin27.2.0`; normal (`-O1`) and fail-fast ASan/UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`); executable checksums recorded (normal `d31d5181…`, ASan+UBSan `d2077a6a…`); actual execution commands recorded; individual control outcomes 11/11 PASS; execution exit statuses recorded.
- **Acceptance matrix:** all obligations ESTABLISHED except authenticated provenance (NOT established — attempt binding only). Prototype feasibility NOT classified as production qualification.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2_R3A/` (logs, `SHA256SUMS`). **Working record:** `docs/experiments/C30E_E3B1C_F03C2_R3A_WORKING.md`.
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 campaign remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** prototype feasibility established; NOT production qualification; NOT self-accepted. **STOP for independent review.**

## E3B1C-F03C2-R3B — Supervisor Observation Result Verification (2026-12-22)

- **Assignment:** E3B1C-F03C2-R3B — Supervisor Observation Result Verification. Authorized review baseline `48ba2b4760f3e1ffca1a34c66cbd3ec937a3a066`; protected feature baseline `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch `review/C30E-F01-ownership`. Worktree located via `git worktree list`; local HEAD, actual `fork` remote review ref and protected local/remote feature ref all matched their baselines; worktree clean before modification.
- **Targeted correction:** `spawn_role()` now checks the return value of `waitpid()`. If `waitpid()` fails (returns -1), the function returns 1 (infrastructure failure), not 0 (success). The `fork()` return value is also checked. Observation failure is distinguished from successful completion. R3A artifact-observation improvements preserved.
- **New discriminating control:** `spawn_observation_boundary` (control 12). Verifies that `spawn_role()` returns the actual observed exit code of the cooperating fixture component, not a default success value.
- **Qualification provenance:** implementation SHA `9b6d0aae8d8d1bde1b911051eeb06a83833c4576`; tested source SHA-256 `98c00577…`; build configuration Apple clang 21.0.0, `arm64-apple-darwin27.2.0`; normal (`-O1`) and fail-fast ASan/UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`); executable checksums recorded (normal `94384105…`, ASan+UBSan `299487d3…`); actual execution commands recorded; individual control outcomes 12/12 PASS; execution exit statuses recorded.
- **Acceptance matrix:** all obligations ESTABLISHED except authenticated provenance (NOT established — attempt binding only). Prototype feasibility NOT classified as production qualification.
- **Evidence:** `docs/experiments/evidence/C30E_E3B1C_F03C2_R3B/` (logs, `SHA256SUMS`). **Working record:** `docs/experiments/C30E_E3B1C_F03C2_R3B_WORKING.md`.
- **Boundaries observed:** no model launches, no engine execution, no Metal dispatch, no production authority issuance, no debugger/suspension/descendant-topology/numeric-PID-signalling/forced-termination/deliberate-hang fixtures, no producer filesystem destination, no feature merge, no R3 recovery/ledger changes. Protected feature HEAD `0c6f18b4…` preserved. R3 campaign remains STOPPED (one attempt consumed, three remaining).
- **Disposition:** prototype feasibility established; NOT production qualification; NOT self-accepted. **STOP for independent review.**
