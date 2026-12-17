# E2.3c1-M4 Continuation Checkpoint (working document)

Assignment: E2.3c1-M4 Integrated Metal Camera Qualification.
Branch: feature-C30E-CCTV. Baseline (verified local HEAD == tracking ref ==
actual remote HEAD `git ls-remote fork refs/heads/feature-C30E-CCTV`):
248c39015601ed6c4d0e86adcb61495c964bcd89 ("Record verified E2.3c1-M3R4
push"). Worktree held only unrelated pre-existing untracked artifacts at
start (build_err.txt, c/qwen36.c30d, c/qwen36.c30e, c/qwen36.c30e-base,
c/.c30e-build/, c/.c30e-validator-build/, .meta-store/, brewer-src.zip,
several untracked docs/experiments/*.md incl. the M4 assignment itself,
untracked C30E_E2_3B2_I1 evidence runs). No tracked file modified at start.

## Independent review disposition (input)
- Independent acceptance GRANTED for M3–M3R4 within the documented production
  build-profile, definition-authority and object-integrity scope. M3R4 review:
  both indirect-carrier residuals closed; new M3R4 placement verifier 19/19;
  preserved M3R3 verifier 23/23; evidence manifest SHA-256 matched; selected
  evidence 36/36; selected protected source blobs 24/24; four valid build
  recipe expansions; identical-configuration no-op; changed METALXX schedules
  backend recompilation.
- Do NOT reopen M3 / accepted corrective stages. Do NOT reopen accepted
  camera architecture, backend compiler fingerprint (M3-F02), or the M3R3/R4
  build-gate validators.
- All actual device execution remains DEFERRED (M5, separately assigned).

## M4 objective
Qualify the assembled synchronous Metal computational camera as an INTEGRATED
observation system using bounded model-free fixtures + independent offline
validation. Chain: synthetic backend result/trace -> actual production caller
observation helpers -> accepted typed capture adapter -> actual recorder ->
immutable copied evidence -> frozen offline validator -> independently
expected outcome. Use the existing build-gated test-only synthetic backend.
No production execution path manufactured. No inference / weights / service /
actual Metal work. M4 qualifies the OBSERVATION SYSTEM, not device execution.

## Key infrastructure facts established (this session, read-only)
- Fixture suite: `c/tests/test_qwen36_cctv_metal.c` (2682 lines). `#define
  main qwen36_main_unused` then `#include "../qwen36.c"`; includes
  `../c30e_cctv_validator.h` + `test_qwen36_cctv_metal_backend_stub.h`. 57
  scenario cases dispatched by name in `main(argc,argv)`; each scenario runs in
  its own process. Helpers: `setup_common(metal_optin,metal_requested)`,
  `begin_request`, `open_forward`, `drive_forward_open_moe(rows,phase,layer)`,
  `drive_forward_close_moe`, `footage()`=`q36_cctv_test_evidence()`,
  `gpu_events(ev,cmd_id,state)`, `first_gpu_command_id`, `check_chain`,
  `manual_trace`, `manual_result`. Build-gated hooks: `C30E_CCTV_CAPTURE_TEST`,
  `C30E_CCTV_TEST_HOOKS`, `C30E_CCTV_INTEGRATION_TEST`.
- Synthetic backend: `c/tests/test_qwen36_cctv_metal_backend_stub.{c,h}` —
  `stub_reset`, `stub_set_init_ready`, `stub_script_call(&outcome)`,
  `stub_script_gemv_published(O)`, `stub_script_gemv_refused`,
  `stub_gemv_calls`, `stub_multi_calls`. `stub_call_outcome{ret,result,trace,
  trace_valid}`. NEVER touches a Metal device.
- Capture adapter `c/c30e_cctv_capture.{c,h}`: emits GPU-family events via
  `gpu_emit_event` -> `c30e_cctv_reserve_event(producer_id, C30E_EV_GPU)`.
  Chain emitted per command (capture.c ~1620-1670): NOT_SUBMITTED->REFUSED;
  UNKNOWN submission->no event (metadata only); else if facts->encoded->ENCODE,
  COMMIT, then observed_terminal COMPLETED->COMPLETED / ERROR->ERROR, then
  publication PUBLISHED->PUBLISHED. Settlement (~1454): consumed->CONSUMED,
  else DISCARDED; consumed+discarded mixed->GPU_CMD_SETTLED_UNAVAILABLE (no
  event, gpu_mixed++). GPU scope closure lives ONLY in bounded external
  metadata `c30e_cctv_capture_get_gpu_scope` (no closure event invented).
  gpu_emit_event fills: hdr(request_id,forward_id,task_id,parent_task_id,layer,
  phase), gpu_state, device_id, queue_id, command_id, encoder_id=command_id,
  dispatch_id=1, pipeline_label("" / iq2_xxs_gemv / iq2_xxs_gemm /
  iq2_xxs_multi by kind 1..3), pipeline_hash=0, grid/threadgroup dims,
  host_encode_ns(ENCODE only), host_commit_ns(COMMIT only), host_completed_ns
  (COMPLETED/ERROR only), host_consumed_ns(CONSUMED only=boundary_ns),
  host_scheduled_ns=0, gpu_start_ns=0, gpu_end_ns=0, gpu_time_valid=0,
  clock_error_ns=0, refusal_reason(REFUSED only), covered_units.
- GPU state enum (observer.h:127): ENCODE=1 COMMIT=2 SCHEDULED=3 COMPLETED=4
  PUBLISHED=5 CONSUMED=6 DISCARDED=7 ERROR=8 REFUSED=9.
- Event families (observer.h:108): TASK=1 EDGE=2 CPU=3 SYNC=4 GPU=5 RESOURCE=6
  OBSERVER=7 PHASE=8 REQUEST=9.
- Frozen validator `c/c30e_cctv_validator.{c,h}`: `c30e_v_validate(const
  c30e_v_input*, c30e_v_report*)`. C30E_V_CONTRACT_VERSION=7, PROFILE_VERSION=6,
  PROVENANCE_VERSION=6. supported_family_mask bit = `1u<<(family-1)` (TASK->bit0
  =1, GPU->bit4 =16; both =17). Dimensions: IDENTITY(1<<0) SEQUENCE(1<<1)
  LOSS(1<<2) RELATIONSHIP(1<<3) CLOCK(1<<4) CONSERVATION(1<<5); ALL_DEFINED ==
  IMPLEMENTED (nothing unimplemented). Classification COMPLETE_FOR_PROFILE(=2)
  requires completeness_established && api_status==OK &&
  implemented_dimensions_valid && no decisive/incomplete/uncertain/truncated.
  CONSERVATION is mandatory even under ACCOUNTING_NONE but the evaluator is
  SKIPPED under ACCOUNTING_NONE -> remains unevaluated/unqualified.
  GPU rules (gpu_rule_mask): CPU_SCHEDULE_INTERVAL(1<<0) HOST_STAGE_ORDER(1<<1)
  EXEC_INTERVAL(1<<2) COMPLETED_PUBLISHED(1<<3) PUBLISHED_CONSUMED(1<<4)
  TERMINAL_EXCL(1<<5). gpu_timing_policy OPTIONAL(0)/REQUIRED(1): under
  OPTIONAL a missing GPU timing emits GPU_TIMING_UNAVAILABLE at SEV_INFO (v_add
  only marks dimensions unqualified for sev != INFO). GPU findings:
  GPU_TIMING_UNAVAILABLE, GPU_CLOCK_ERROR_UNQUALIFIED/BOUND_EXCEEDED,
  GPU_LIFECYCLE_CONFLICT, GPU_TIMING_MALFORMED, GPU_STATE_INVALID/UNAVAILABLE,
  GPU_COMMAND_IDENTITY_UNAVAILABLE/CONFLICT.
  c30e_v_input: contract_version, manifest(+length), events views(raw bytes+
  length), event_count, stats(+length,+run_id), expected(+count), profile(+
  length), provenance(+length), root_task_ids, expected_parents(+count),
  expected_dependencies, timing_availability. c30e_v_report: classification,
  api_status, dimensions_evaluated/interrupted/unqualified,
  implemented_dimensions_valid, completeness_established, findings(+written/
  truncated/capacity), accounting[5].
- APPROVED validator-qualification pattern (typed CPU suite):
  `c/tests/test_qwen36_cctv_typed.c` `validator_qualify()` (lines ~244-352).
  Records a SOURCE-DERIVED emission plan (`g_emis`: task_id+state, in driven
  order) and containment plan (`g_ptasks`: task,parent,layer,kind,fwd) via
  `record_emit`/`record_task` at each driven boundary — NEVER reconstructed
  from footage. Builds c30e_v_expected_event (producer_id=0,
  producer_sequence=i, task_id, check_task_id=1) + c30e_v_expected_parent
  (task,parent,evidence=OBSERVED,scope_set=1,request_id,forward_id). Profile:
  version=6, schema_version=manifest's, run_id=manifest's, supported_family_
  mask=1(TASK only for CPU), required_dimensions=ALL_DEFINED, wrap_policy=
  NONWRAPPING_SCOPE, require_expectations=1, require_snapshot=1,
  expectations_complete=1, task_existence_family_mask=1, task_required_
  lifecycle_mask=BEGIN|COMPLETED, parent_absence_mode=ZERO_ROOT,
  task/parent_coverage=COMPLETE, dependency_coverage=EMPTY, cross_scope_policy
  =PERMITTED(two fwd)/FORBIDDEN(one fwd), life_rule=CANCEL_COMPLETED_EXCL,
  supported_clock_domains=HOST_MONOTONIC, validity=BASELINE, accounting_policy=
  REQUIRED, footage_scope=COMPLETE_CUMULATIVE. Provenance: version=6,
  source_id=capture_id, run_id, snapshot_kind=FINAL, expectations_independent=
  1, order_guaranteed=1, no_wrap_certified=1, aggregate_count_trusted=1,
  task_existence_independent=1, relationship_expectations_independent=1,
  accounting_counters_trusted=1, accounting_scope_established=1,
  accounting_capture_coherent=1, accounting_no_counter_wrap=1,
  footage_scope_qualified=1. Requires classification==COMPLETE_FOR_PROFILE &&
  completeness_established. CPU evidence is TASK-family only (audit_footage
  asserts "TASK family only").
- M2R2 runner `c/tests/run_c30e_cctv_m2r2.sh` (766 lines) is the template:
  `record()`/`record_expect_fail()`/`bounded()` helpers, status.tsv, evidence
  bundle. `M2_FIXTURE_CFLAGS="-O1 -Xclang -fopenmp -I$OMP_INC -Ic -DCOLI_METAL
  -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 -DC30E_CCTV_CAPTURE_TEST
  -DC30E_CCTV_TEST_HOOKS -DC30E_CCTV_INTEGRATION_TEST ..."`. Fixture build
  links test_qwen36_cctv_metal.c + observer.c + capture.c + validator.c +
  backend_stub.c (-lpthread -lm -lomp -framework Accelerate). ALL_CASES =
  M2_CASES(36) + M2R1_CASES(18) + M2R2_CASES(8) = 62 scenarios, each run normal
  + ASan/UBSan. Bindings: shasum of qwen36.c, test sources, stub, verifiers,
  runners, protected-path checkers, capture/observer/validator, backend_metal,
  trace/result headers, Makefile, capture fixtures, typed, lifecycle, abi,
  m1 verifier, contract. Manifest: SHA256SUMS + evidence-output-hashes +
  manifest-verification (`shasum -a 256 -c`).
- Placement verifiers (c/tools/): verify_c30e_m1_trace_placement.py,
  verify_c30e_m2_caller_placement.py, verify_c30e_m2r1/m2r2_caller_placement.py,
  verify_c30e_m3_build_gate.py ... m3r4. check_qwen36_cctv_call_sites.py.
- Protected-path checkers: tests/check_c30e_protected_paths_m2r1/m2r2/.../
  m3r4.sh.
- Evidence dirs: docs/experiments/evidence/C30E_E2_3C1_{M0,M0R,M0R2,M0R3,M1,
  M2,M2R1,M2R2,M3,M3R1..M3R4,Q,Q_R1,Q_R2,A,A_R1..R4}. M3R4 run layout:
  run-<stamp>/{bindings.txt, status.tsv, resource-preflight.txt, *.log,
  SHA256SUMS, evidence-output-hashes.txt, manifest-verification.txt, ...}.
- Working-doc convention: docs/experiments/C30E_E2_3C1_M{n}_WORKING.md.

## M4.1 requirement-to-fixture matrix (finalized)
Binding M4 obligations vs existing fixtures. Fixture universe (the M4.10
campaign re-runs all of it; each scenario in its own process, normal +
ASan/UBSan):
- 62 caller scenarios (metal suite): M2 core 36 (gemv-lifecycle,
  gemm-synthetic, multi-one-slice, multi-many-slices, multi-mixed,
  refusals-all, caller-gates, error-terminal, other-terminal,
  unknown-terminal, missing-timestamps, inconsistent-timestamps,
  malformed-version, malformed-domains, trace-result-mismatch,
  fixture-only-isolation, first-second-gemv, partial-batch-fallback,
  scratch-reuse, ambiguous-match, duplicate-settle, wrong-quantity,
  stale-token-forward, parent-cancel-pending, cap-16, two-forward-caps,
  optin-off, optin-invalid[6 env values], metal-not-requested,
  observation-failure-stop, final-scope-cleanup, e1-off-independence,
  e1-on-preservation, inference-preservation, no-stale-after-finish,
  privacy-identities); M2R1 18 (eligibility-supported/mtp/profile-matrix,
  early-refusal-gemv/multi/gemm/contradictions, disposition-one-unit-overlap/
  multi-partial-slice/full-overwrite/multi-selected-slices/begin-then-refuse/
  proven-abandonment/partial-then-consume/address-reuse/invalid-arrays/
  overflow-arithmetic/region-bound); M2R2 8 (pubreg-null-array/null-
  destination/quantity-overflow/conversion-overflow/address-overflow/
  zero-geometry/valid-settlement/refusal-no-destination).
- 19 typed CPU scenarios (test_qwen36_cctv_typed.c, TASK-family-only
  validator qualification): off, admission-fail, prefill-batched,
  prefill-single-row, reuse, two-forward, validator, third-forward,
  topology-unsupported, topology-dense, topology-mixed-dense,
  topology-expert-count, topology-routing-width, excluded-paths, verify-close,
  abort-before-layer, cancel-between-layers, partial-failure,
  privacy-ownership.
- 55 accepted adapter fixture groups (tests/test_c30e_cctv_capture_fixtures.c;
  single adapter_fixtures binary; M1 preservation baseline).
- Lifecycle regression obligations (run_qwen36_cctv_lifecycle.sh: default/on/
  off build gates + symbol controls, invalid-gate, accelerated-gate/flag,
  test-hook gate + valued-gate, conflicting-gate-definition rejections,
  excluded-qwen38 symbol control, dry-run gates).
- 5 new M4 integrated scenarios (this phase; GPU+TASK validator-qualified):
  m4-integrated-gemv, m4-integrated-multi, m4-integrated-refused,
  m4-integrated-error, m4-negative-mutations.
Working-doc work-item labels map to assignment obligations: M4.2+M4.3 entries
-> assignment M4.2 (command lifecycle/failure); M4.4 -> M4.3 (settlement);
M4.5 -> M4.4 (capacity); M4.6 -> M4.6+M4.7 (preservation/noninterference +
privacy); M4.7 -> M4.5 (source-placement negative controls); M4.8+M4.10 ->
M4.6+M4.8 (preservation campaign + authorized scope/checkpoint).
Obligation entries:
- M4.2 integrated evidence qualification: **DONE** — m4-integrated-gemv
  (GPU+TASK integrated validator qualification, COMPLETE_FOR_PROFILE) plus
  m4-integrated-multi/refused/error close the GAP; the metal suite now feeds
  collected evidence to the frozen validator with independent source-derived
  expectations (was a GAP).
- M4.3 command/outcome coverage: EXISTING in metal suite (gemv-lifecycle,
  gemm-synthetic, multi-one-slice, multi-many-slices, multi-mixed,
  refusals-all, error-terminal, other-terminal, unknown-terminal,
  missing-timestamps, inconsistent-timestamps, malformed-version,
  malformed-domains, trace-result-mismatch, fixture-only-isolation,
  early-refusal-{gemv,multi,gemm,contradictions}). Integrated (validator-
  qualified) dimension now covered by m4-integrated-{gemv,multi,refused,
  error}; independent contract-backed cross-checks asserted in each.
  M4R1 tier reconciliation: m4-integrated-multi drives TWO MULTI commands,
  EACH with TWO slices/dispatches (integrated validator-qualified tier);
  MULTI multiplicity one (single-slice) is covered at the CALLER tier by
  multi-one-slice (with multi-many-slices/multi-mixed) — in-process
  assertions, NOT frozen-validator-qualified.
- M4.4 settlement/ownership: EXISTING (disposition-* x11, pubreg-* x8,
  stale-token-forward, parent-cancel-pending, scratch-reuse, ambiguous-match,
  duplicate-settle, wrong-quantity, first-second-gemv, partial-batch-fallback,
  no-stale-after-finish). Need caller-pending vs adapter-settlement
  reconciliation made explicit; private address intervals remain private.
- M4.5 capacity/final closure: EXISTING (cap-16, two-forward-caps,
  final-scope-cleanup, observation-failure-stop). Verify 1024/1023/805/160/
  965/58 allocation, 16/fwd cap, 2 fwd, 5 events/cmd, 64 MiB ceiling.
  M4R1 distinction: (A) aggregate camera allocation ceiling — evidenced by
  the adapter capacity fixture's allocation evidence (allocation_sites=3,
  aggregate_bound=1581712 bytes, ceiling=67108864 bytes, normal AND
  sanitizer); (B) evidence directory storage size — a separate on-disk
  storage measurement, NOT proof of allocation-ceiling compliance.
- M4.6 noninterference/privacy: EXISTING (optin-off, optin-invalid x6,
  metal-not-requested, e1-off-independence, e1-on-preservation,
  inference-preservation, privacy-identities, eligibility-{supported,mtp,
  profile-matrix}). Need emitted/committed-evidence privacy verification
  (only permitted logical identities/labels; no pointers/handles/model/prompt).
- M4.7 negative controls: **DONE** — m4-negative-mutations (baseline control
  + M0-M8 evidence-mutation controls against the frozen validator, all
  detected with intended findings); placement-verifier mutation controls
  preserved (M2/M3 runners).
- M4.8 production profile bindings: EXISTING (M3R4 runner: four profiles,
  isolated trees, symbol controls, compile-only). M4 runner re-runs/references.
- M4.10 campaign: NEW M4 runner (run_c30e_cctv_m4.sh) reruns the full
  preservation set (62 callers + 19 typed + 55 adapter groups + lifecycle
  gates + M1/M2/M3 placement verifiers) plus the 5 new integrated fixtures
  and M3R4 four-profile bindings, normal + ASan/UBSan, into new evidence dir
  + SHA256 manifest + protected-path checker.

## Design decisions (M4.2)
- Mirror the typed suite's `validator_qualify()` source-derived-plan pattern,
  extended to record the GPU command chain plan (states per command) and TASK
  envelope plan as the fixture drives, NEVER from footage.
- Profile for GPU+TASK integrated scenarios: supported_family_mask = TASK|GPU
  (1|16=17). gpu_rule_mask = state rules the evidence honestly supports
  (COMPLETED_PUBLISHED | PUBLISHED_CONSUMED | TERMINAL_EXCL) + HOST_STAGE_ORDER
  where host timestamps exist; do NOT enable EXEC_INTERVAL (no device interval:
  gpu_start_ns=gpu_end_ns=0, gpu_time_valid=0) or CPU_SCHEDULE_INTERVAL (no CPU
  events). gpu_timing_policy=OPTIONAL so missing GPU device timing emits
  GPU_TIMING_UNAVAILABLE at SEV_INFO (honest "unavailable, not asserted", does
  not disqualify CLOCK). ACCOUNTING: use REQUIRED only if the GPU scenario's
  final_stats honestly reconcile; otherwise ACCOUNTING_NONE and record
  CONSERVATION as unqualified (mandatory dimension stays unqualified — honest).
- Treat validator API success (C30E_V_OK) SEPARATELY from evidence
  qualification (classification). Record actual classification + findings.
- Independent caller/adapter expectation checks (in-process) cover obligations
  outside validator authority: GPU device interval/clock error (UNAVAILABLE),
  SCHEDULED (UNAVAILABLE), per-dispatch MULTI chains (UNAVAILABLE), parented
  per-command CPU-fallback TASK records (UNAVAILABLE), full-coverage footage
  (UNAVAILABLE within 218 slots), caller-provenance authentication
  (UNAVAILABLE), async MoE observation (UNAVAILABLE), trunk IQ2 T=0.
- Immutable copied evidence: deep-copy the c30e_cctv_evidence events into a
  caller-owned buffer before validation (the validator takes raw byte views).

## M4.2 integrated GEMV qualification — VERIFIED (session log)
- New additive scenario `m4-integrated-gemv` (case_m4_integrated_gemv) in
  c/tests/test_qwen36_cctv_metal.c. Normal build: BUILD_EXIT=0, RUN_EXIT=0.
- Chain: stub_script_gemv_published -> q36_iq2_xxs_metal_try (fold) ->
  q36_e1_v2_accept (consume) -> finish -> footage() -> immutable views ->
  frozen c30e_v_validate. No production path manufactured; no device/Metal.
- Independent plan recorded AT DRIVE TIME (never from footage): 17 emissions
  (12 TASK with API-returned identities; 5 GPU position-only check_task_id=0
  because GPU command task identities are adapter-assigned and not
  independently enumerable pre-emission) + 3 containment parents (fwd->req,
  layer->fwd, moe->layer) with request_id + forward identity. Footage size ==
  plan size asserted before validation.
- Result: api=OK(0) class=COMPLETE_FOR_PROFILE(2); dims_eval=63 (all six),
  unqual=0, impl_valid=1, completeness=1, indep_corr=0 (offline), 19 findings
  ALL INFO: GPU_TIMING_UNAVAILABLE x5 (honest device-timing unavailability,
  OPTIONAL policy), TEMPORAL_TASK_UNRESOLVED x5, RESERVATION_TIME_NOT_OPERATION
  (consume boundary), CONSERVATION_BALANCED x4, RECONCILIATION_BALANCED
  (detail=17), EVIDENCE_COMPLETE, REGISTRATION_EVIDENCE_ABSENT,
  INDEPENDENT_CORROBORATION_ABSENT. Accounting: E1-E3 obs=calc=17 BALANCED,
  E4 1=1 BALANCED, E5 NONE (drop-epoch not evaluated — remains unqualified).
  No ERROR/WARNING findings; no decisive finding.
- In-process cross-checks (all pass): chain ENCODE->COMMIT->COMPLETED->
  PUBLISHED->CONSUMED; exactly 5 records for the command; single recorder
  producer; run binding; host-monotonic domain; validity=1; grade=DIRECT;
  allowlisted label iq2_xxs_gemv; GPU parent==moe task; device interval never
  asserted (start/end=0, time_valid=0, clock_err=0); encoder==command;
  dispatch==1; caller folded=1, pending_live=0, unresolved=0, all failure
  counters 0; gpu_scope admitted=1 settled=1 closure=COMPLETE forwards=1
  logical device/queue; ev.scope disposition=CLOSED opened/closed no loss
  decl_fwd_limit=2 sel_fwd_count=1; quality OK, final snapshot, clean recorder
  facts, drained=17, emission refusals=0.
- Validator NOT modified; no weakened policy; provenance assertions true for
  the fixture (single producer, ordered, non-wrapping, trusted counters,
  comparable host-monotonic scope, stub GPU host-stage origin). API success
  treated separately from qualification (classification + completeness +
  dimensions + no-ERROR asserted independently).
- Log prefix renamed [diag]->[m4]; dispatch comment updated.

## M4.7 evidence-mutation negative controls — VERIFIED (session log)
- New additive scenario `m4-negative-mutations` (case_m4_negative_mutations) in
  c/tests/test_qwen36_cctv_metal.c, registered in main dispatch. Same driven
  GEMV chain and source-derived independent plan as m4-integrated-gemv
  (17 events, 3 containment parents); mutations run EXCLUSIVELY on
  disposable in-process copies (g_m4_neg); committed source tree and
  recorder-owned evidence never mutated.
- Control on the control: unmutated copy qualifies COMPLETE_FOR_PROFILE
  (19 findings, all INFO) and passes the in-process audit (m4_neg_audit).
- Mutation results (expected detection observed; scenario exit 0):
  - M0 drop GPU PUBLISHED -> committed fixture asserts EXPECTED_MISSING
    against the independent plan (non-complete classification + >=1 non-INFO
    finding + required kind EXPECTED_MISSING); committed normal AND
    sanitizer evidence both record class=DESCRIPTIVE_INCOMPLETE with
    WARNING-severity TEMPORAL_COVERAGE_MISSING, SEQUENCE_GAP,
    EXPECTED_MISSING and RECONCILIATION_CONTRADICTION; GPU_LIFECYCLE_CONFLICT
    is NOT recorded by the committed evidence and is NOT claimed
    (M4R1 accuracy correction — the earlier wording of this entry was
    inaccurate; contract §0M4.5 corrected in place).
  - M1 duplicate GPU COMMIT -> INVALID, DUPLICATE_KEY.
  - M2 reparent layer to nonexistent task -> INVALID, PARENT_MISSING.
  - M3 fabricate gpu_time_valid=1 with zero device interval -> in-process
    contract audit rejects ("fabricated device-interval availability claim");
    frozen validator's honest OPTIONAL scoping does not re-derive payload
    availability consistency (observed, recorded, NOT a validator defect
    claim; mechanism mapping per M4.7).
  - M4 MoE COMPLETED -> CANCELLED -> INDETERMINATE,
    TASK_LIFECYCLE_COVERAGE_MISSING.
  - M5 CONSUMED moved to foreign command id -> in-process audit rejects
    ("consumption without publication under the same command identity").
  - M6 drop request COMPLETED -> DESCRIPTIVE_INCOMPLETE,
    TASK_LIFECYCLE_COVERAGE_MISSING.
  - M7 drop GPU COMMIT with stats still claiming 17 -> DESCRIPTIVE_INCOMPLETE,
    RECONCILIATION_CONTRADICTION.
  - M8 drop CONSUMED + decrement every recorder counter consistently
    (accounting balanced) -> DESCRIPTIVE_INCOMPLETE, EXPECTED_MISSING
    against the independent plan.
- Validator NOT modified; no weakened policy; API success (C30E_V_OK) treated
  separately from classification. Placement-verifier mutation controls are
  preserved in the existing M2/M3 runners and will be re-run by the M4.10
  campaign.
- Builds/runs: normal build BUILD_EXIT=0 RUN_EXIT=0; ASan/UBSan strict build
  BUILD_EXIT=0, both m4 scenarios RUN_EXIT=0, no sanitizer reports.

## M4.3–M4.6 integrated MULTI/refusal/ERROR qualification — VERIFIED (session log)
- Three new additive scenarios in c/tests/test_qwen36_cctv_metal.c, each
  registered in main dispatch and run in its own process: `m4-integrated-multi`
  (case_m4_integrated_multi), `m4-integrated-refused`
  (case_m4_integrated_refused), `m4-integrated-error`
  (case_m4_integrated_error). All mirror the case_m4_integrated_gemv pattern:
  source-derived emission plan recorded AT DRIVE TIME (never reconstructed from
  footage), immutable copied evidence, frozen c30e_v_validate, API success
  asserted separately from classification, ACCOUNTING REQUIRED so the
  COMPLETE_FOR_PROFILE classification is itself the reconciliation proof.
- m4-integrated-multi: two MULTI commands (count=2) sharing one batched
  activation, noncontiguous destination pairs, per-command ENCODE/COMMIT/
  COMPLETED/PUBLISHED, settlement via q36_e1_v2_accept + one command-level
  CONSUMED. Only command-level CONSUMED facts emitted; per-dispatch chains
  inside MULTI deliberately NOT fabricated (binding limitation preserved).
  Result: api=OK(0) class=COMPLETE_FOR_PROFILE(2); dims_eval=63, unqual=0,
  impl_valid=1, completeness=1, 29 findings ALL INFO; accounting obs=calc
  BALANCED. folded=2, pending_live=2 at settle.
- m4-integrated-refused: five refused commands covering the complete
  production refusal taxonomy (ADMISSION/ARGUMENT/RESOLVE/RESOURCE/ENCODE)
  driven through the actual q36_iq2_xxs_metal_try wrapper. Initially aborted
  via the E1 guard (c/qwen36.c "E1 CPU fallback not completed before next
  operation"): a failed GPU attempt leaves the caller's CPU-fallback record
  pending, and the next operation aborts without the witness. Fix: insert the
  honest CPU-fallback completion witness q36_e1_iq2_cpu_done() after each
  refused wrapper call (precedent case_inference_preservation). The witness
  clears the pending-CPU slot and emits no CCTV event, so the independent plan
  is unchanged (17 emissions: 12 TASK + 5 GPU REFUSED). Result: api=OK(0)
  class=COMPLETE_FOR_PROFILE(2); dims_eval=63, unqual=0, impl_valid=1,
  completeness=1, 14 findings ALL INFO; accounting obs=17 calc=17 disc=0
  excess=0 BALANCED. folded=5; zero ENCODE/COMMIT/COMPLETED/PUBLISHED/
  CONSUMED/ERROR/DISCARDED; five distinct nonzero command ids; per-event
  refusal_reason matches expected drive order; refused stage timestamps 0.
- m4-integrated-error: one submitted command whose OBSERVED terminal is ERROR;
  exact translation emits ENCODE->COMMIT->ERROR, no publication fabricated, no
  settlement obligation, command closes unpublished, wrapper returns backend
  result unchanged. Result: api=OK(0) class=COMPLETE_FOR_PROFILE(2);
  dims_eval=63, unqual=0, impl_valid=1, completeness=1, 14 findings ALL INFO;
  accounting BALANCED.
- Validator NOT modified; no weakened policy; no fabricated expectations.
  Production implementation untouched (frozen at M3); the only production-
  contract interaction is the honest CPU-fallback witness in the refused
  scenario. No Metal dispatch/device/model launch/inference.
- Builds/runs: normal build BUILD_EXIT=0; all five M4 scenarios RUN_EXIT=0,
  FAILs=0, class=COMPLETE_FOR_PROFILE. ASan/UBSan strict build BUILD_EXIT=0;
  m4-integrated-multi/refused/error/gemv RUN_EXIT=0, no sanitizer reports.

## M4.10 campaign runner — progress log (IN PROGRESS)
- Template survey (this session): M2R2 runner (766 lines) supplies the
  harness pattern — record()/record_expect_fail()/bounded() helpers,
  status.tsv, resource-preflight, evidence bundle + bindings + SHA256
  manifest + manifest-verification; ALL_CASES (62 scenarios) run normal +
  fail-fast ASan/UBSan; TYPED_CASES (19) normal + sanitizer; optin-invalid
  driven across all six env values under both configs. M3R4 runner (857
  lines) section 8 supplies the four-profile compile-only binding pattern
  (ordinary-cpu / cpu-camera / ordinary-metal / metal-camera + symbol spot
  checks in an isolated FIX_TREE) for M4.8.
- Runner AUTHORED: c/tests/run_c30e_cctv_m4.sh (POSIX sh, set -eu,
  syntax-checked, executable). 13 sections: (1-2) the 61 named caller
  scenarios + 5 M4 integrated scenarios normal + fail-fast ASan/UBSan +
  optin-invalid x6 under both configs; (3) M1 production/lifetime-test
  compile-only controls + defined-symbol checks; (4) compile-OFF /
  profile-gate / accel-CUDA / accel-QPACK / VULKAN identical-failure
  controls; (5) 55 adapter groups; (6) 19 typed (fresh HEAD archive +
  working-tree overlay); (7) 17 lifecycle cases; (8) M1 ABI plain-C +
  ObjC++ + trace-placement verify; (9) M2/M2R1/M2R2 placement verifies +
  baseline detections + 20 callsite mutation controls on DISPOSABLE copies
  only; (10) M3/M3R1/M3R2 rejected-configuration gate matrix (34
  rejections) + M3R4 corrected indirect-carrier controls (3) via make -n
  in an isolated FIX_TREE from the M4 baseline archive; (11) M4.8 four
  production profile bindings + symbol spot checks + metal-camera recipe;
  (12) protected-path check; (13) bindings + SHA256 manifest + manifest
  verification + cleanup.
- Checker AUTHORED: tests/check_c30e_protected_paths_m4.sh (syntax-checked;
  smoke-passed against baseline 248c3901: the only worktree tracked
  difference is the M4 test fixture file, inside the authorized scope).
- VALIDATION CAMPAIGN run-20261217T063908Z: COMPLETE, exit 0. 317 status
  records, 0 failures. Manifest verification: 322 OK / 0 FAILED. All 5 M4
  scenarios green under normal AND sanitizer configs. All preservation
  sections green: 62 caller fixtures x2 + optin x12, adapter x2, typed
  19x2, lifecycle 17x2, M1 ABI + backend controls, compile controls,
  placement verifies + 20 mutations, gate matrix 34 + corrected 3,
  profiles 4 + symbols + recipe, protected paths.
- Counting note: "62 caller scenarios" = 61 named ALL_CASES entries +
  optin-invalid (driven separately x6 env values), matching the M2R2
  convention; the runner's RUN_CASES is 66 named entries (61 + 5 M4).
- Contract §0M4 amendment INSERTED (0M4.1–0M4.8 subsections mirroring the
  assignment obligations; superseding section between §0M3R4 and §1).
- Handover §51 entry WRITTEN (51.1–51.7; push record 51.8 to be appended
  with the record commit after the push).
- FINAL evidence run-20261217T064820Z (post-amendment): COMPLETE, exit 0.
  317 status records, 0 failures; manifest verification 322 OK / 0 FAILED;
  bindings.txt hashes the amended contract (SHA-256 bfaa242b…5ef verified
  against the working-tree contract); protected-path check PASSED against
  baseline 248c3901. M4.10 CLOSED. The validation run is preserved
  unmodified as an honest record.

## Status / next actions
- [x] Baseline verified (local==tracking==remote==248c3901...).
- [x] Orientation: test suite, stub, adapter GPU emission, validator GPU
      support + classification, typed validator_qualify pattern, M2R2 runner,
      verifiers, evidence layout, working-doc convention.
- [x] M4.2: integrated GEMV published+consumed validator qualification
      VERIFIED (above): COMPLETE_FOR_PROFILE, honest unavailable dimensions.
- [x] M4.7: evidence-mutation negative controls VERIFIED (above): baseline +
      M0-M8 all detected with intended findings; normal + ASan/UBSan clean.
      Placement-verifier mutation controls preserved (M2/M3 runners; re-run
      in M4.10 campaign).
- [x] M4.3-M4.6 integrated scenarios VERIFIED (above): m4-integrated-multi
      (MULTI multi-slice + command-level settlement), m4-integrated-refused
      (full refusal taxonomy through the production wrapper; E1 CPU-fallback
      witness fix), m4-integrated-error (observed ERROR, no publication). All
      COMPLETE_FOR_PROFILE; normal + ASan/UBSan clean; per-dispatch chains
      inside MULTI not fabricated (binding limitation preserved).
- [x] M4.1: requirement-to-fixture matrix FINALIZED (above): full fixture
      universe (62 callers, 19 typed, 55 adapter groups, lifecycle gates,
      5 M4 integrated scenarios) mapped to obligations with work-item->
      assignment-obligation cross-reference; capacity-number verification and
      committed-evidence privacy check deferred to the M4.10 campaign run.
- [x] M4.3-M4.6: mapping delivered by the M4.1 matrix; integrated scenarios
      (multi/refused/error) VERIFIED above; settlement/capacity/noninterference/
      privacy coverage carried by the existing caller fixtures (disposition-*,
      pubreg-*, cap-16, two-forward-caps, optin-*, privacy-identities,
      inference/e1-preservation) with their in-process independent
      cross-checks, re-executed in the M4.10 campaign.
- [x] M4.8: production profile bindings IN the M4 runner (section 11:
      m4-profile-01..04 compile/link + symbol spot checks + metal-camera
      recipe, isolated FIX_TREE from the M4 baseline archive); validation
      run green.
- [x] M4.10: run_c30e_cctv_m4.sh (13 sections) + protected-path checker
      authored; validation run-20261217T063908Z GREEN and FINAL evidence
      run-20261217T064820Z GREEN (post-amendment; 317 records / 0 failures
      / manifest 322 OK / bindings hash the amended contract).
- [x] Contract §0M4 amendment DONE; handover §51 (51.1–51.8) DONE; phase
      commit 62a54515 pushed; local HEAD == tracking == remote verified;
      §51.8 push record + final status committed with the record commit.
- STOP for independent review. Do NOT self-accept. Do NOT begin M5/C31.

## Final status and push record (M4)
- M4 executable obligations: COMPLETE. Both campaign runs green (validation
  run-20261217T063908Z; final evidence run-20261217T064820Z — 317/317 steps,
  0 failures, manifest 322 OK / 0 FAILED, bindings hash the amended contract,
  protected paths PASSED against baseline 248c3901).
- Phase commit 62a5451511f0d1aae095f774d291094afbb6a61f pushed; local HEAD,
  the fork/feature-C30E-CCTV tracking reference and git ls-remote verified
  equal.
- The record commit (this final status + handover §51.8) is pushed and
  re-verified so the remote HEAD equals the final local SHA.
- This executor does not self-accept. STOP for independent review. Do not
  begin M5. M5: NOT STARTED. Critical-path eligibility: UNKNOWN.
  Recoverable-time eligibility: UNKNOWN.

## Limitations preserved (binding)
GPU device execution intervals + clock error UNAVAILABLE; SCHEDULED state
UNAVAILABLE; per-dispatch chains inside MULTI UNAVAILABLE; parented per-command
CPU-fallback TASK records UNAVAILABLE; full-coverage footage UNAVAILABLE;
caller-provenance authentication UNAVAILABLE; async MoE observation UNAVAILABLE;
trunk IQ2 projection coverage T=0 (excluded). No host interval relabelled as GPU
execution time. No completeness claim conceals unavailable/unqualified mandatory
dimensions. Critical-path eligibility UNKNOWN. Recoverable-time eligibility
UNKNOWN. Actual Metal execution DEFERRED. This executor does not self-accept.

## M4R1 Qualification-record closure (E2.3c1-M4R1) — THIS SESSION

- Baseline verified before any change: local HEAD == tracking ref ==
  actual remote HEAD (`git ls-remote fork refs/heads/feature-C30E-CCTV`) ==
  `361f56687f3021b63e36941890823c6f960e56f2` ("Record verified E2.3c1-M4
  push"). Worktree held only unrelated pre-existing untracked artifacts at
  start; no tracked file modified at start.
- Independent review input: verified the remote revision, selected protected
  source blobs, integrated scenario implementations, 317 successful campaign
  status records, selected evidence hashes and the production refusal
  translation taxonomy; reviewer selects interpretation 2 for the refusal
  taxonomy. M0–M3R4 NOT reopened; M4 NOT redesigned.

### Refusal taxonomy closure (contract §0M4R1.1)
- Five production caller-producible refusal categories qualified: ADMISSION,
  ARGUMENT, RESOLVE, RESOURCE, ENCODE (driven through the actual production
  wrapper by m4-integrated-refused; COMPLETE_FOR_PROFILE).
- C30E_GPU_REFUSAL_UNSUPPORTED (schema value 6, frozen enum c30e_gpu_refusal,
  c/c30e_cctv_observer.h) exists in the schema but has NO production mapping
  through the qualified Qwen caller: the production translation
  q36_cctv_gpu_translate_refusal (c/qwen36.c) maps only the five categories
  and fails closed (GPU exclusion) for every other value; the symbol appears
  nowhere else in production or test sources. No artificial producer added;
  no sixth production refusal fabricated.
- UNKNOWN is not a demonstrated refusal category: E1 REFUSAL_UNKNOWN
  translates to schema NONE (absence of a refusal) only where submission
  facts support it (SUBMITTED/SUBMISSION_UNKNOWN); translation fails
  otherwise. TEST_INJECTED remains fixture-only: the production fold rejects
  injected markers outright; the schema value is reachable only via
  build-gated test hooks.
- Support (all unmodified): frozen enum + production translation function +
  E1 domain ColiIq2Refusal (c/c30e_e1_iq2_result.h; documented in
  c/c30e_e1_iq2_gpu_trace.h — no unsupported category).

### M4-F01 negative-control record accuracy (contract §0M4R1.2)
- Committed test (case_m4_negative_mutations) asserts EXPECTED_MISSING
  against the independent source-derived plan (m4_neg_check: non-complete
  classification + >=1 non-INFO finding + required kind EXPECTED_MISSING).
- Committed normal AND sanitizer evidence (run-20261217T064820Z) both record
  neg-m0-drop-published class=DESCRIPTIVE_INCOMPLETE with WARNING-severity
  TEMPORAL_COVERAGE_MISSING, SEQUENCE_GAP, EXPECTED_MISSING and
  RECONCILIATION_CONTRADICTION.
- GPU_LIFECYCLE_CONFLICT is NOT recorded by the committed evidence and is
  NOT claimed. The frozen validator and mutation fixture were NOT modified;
  documentation reconciled (contract §0M4.5 and this document's M4.7 entry
  corrected in place).

### M4-F02 resource qualification accuracy (contract §0M4R1.3)
- A. Aggregate camera allocation ceiling: accepted adapter capacity-fixture
  allocation evidence, identical in committed normal AND sanitizer logs
  (run-20261217T064820Z adapter-normal-fixtures.log /
  adapter-san-fixtures.log line 101): allocation_sites=3, aggregate_bound=
  1581712 bytes, ceiling=67108864 bytes (64 MiB) — bound far below ceiling.
  Cap scenarios cap-16 / two-forward-caps / final-scope-cleanup /
  observation-failure-stop exit 0 in both configurations.
- B. Evidence directory storage size: a separate on-disk storage measurement
  (M4 evidence tree ≈2.8 MiB / 648 files at the M4 commit; each run ≈1.4
  MiB). NOT proof of compliance with the camera allocation ceiling; never
  offered as such.
- Preserved unchanged: the accepted 965-event allocation plan (805 CPU +
  160 GPU), the 16-command per-forward GPU cap and the single 64 MiB
  resource ceiling. The M4R1 run re-verifies A from fresh evidence.

### M4-F03 MULTI evidence tier accuracy (contract §0M4R1.4)
- Integrated validator-qualified tier: m4-integrated-multi drives TWO MULTI
  commands, EACH with TWO slices/dispatches (count=2 per command), one
  batched activation, noncontiguous destination pairs, per-slice exact
  identified-slice reconciliation via q36_e1_v2_accept and one command-level
  CONSUMED per command; COMPLETE_FOR_PROFILE under normal + sanitizer.
- Caller tier: MULTI multiplicity one (single-slice) is covered by the
  preserved multi-one-slice scenario (with multi-many-slices, multi-mixed) —
  in-process independent cross-checks, NOT frozen-validator-qualified;
  re-run unchanged in the campaign.
- Assignment determination (original M4 assignment read for this closure):
  one-slice integrated validator coverage was NOT expressly mandatory. M4.1
  requires "a representative model-free integrated fixture ... [with] valid
  footage and independent expectations"; the M4.2 bullet "MULTI with
  multiplicity one and multiple slices" does not specify a per-configuration
  frozen-validator-qualified scenario; the assignment's frozen-validator
  obligation (M4.4) is scoped to capacity/conservation/identity. The
  residual was the documentation overclaim, now reconciled (contract §0M4.2
  corrected in place; M4.1 matrix entry above; contract §0M4R1.4). No
  implementation work added. If independent review disagrees, the precise
  residual obligation would be an integrated validator-qualified scenario
  driving a single-slice MULTI command — new implementation work requiring
  separate authorization; NOT silently absorbed.

### M4R1 closure evidence run
- Command (runner UNMODIFIED — documented environment interface only):
  `M4_ASSIGNMENT_BASELINE=361f56687f3021b63e36941890823c6f960e56f2 sh
  c/tests/run_c30e_cctv_m4.sh`
- Evidence: `docs/experiments/evidence/C30E_E2_3C1_M4/run-20261217T090353Z`
  (324 files, ≈1.4 MiB — a separate storage measurement, not allocation
  evidence). Run exit 0. ONE run; no repeated campaign (no failure occurred).
- Verified: 317/317 status records exit 0 (0 failures); all five M4
  scenarios green under normal AND fail-fast ASan/UBSan (four
  COMPLETE_FOR_PROFILE; negative-mutations baseline control
  COMPLETE_FOR_PROFILE + audit-clean in both configs); M0 detection exactly
  as recorded above in BOTH configurations; allocation evidence
  allocation_sites=3 aggregate_bound=1581712 ceiling=67108864 in BOTH
  adapter logs (line 101 each); SHA256 manifest 322 OK / 0 FAILED (runner
  verification AND independent re-verification); bindings.txt
  base_revision=361f5668..., m4_assignment_baseline=361f5668..., contract
  hash b446bb333bb1d5148149dfca888665cde5228b05eaed03c07f29c81a136adea5 ==
  the amended working-tree contract (the run binds the amendment);
  protected-paths PASSED against 361f5668 (runner check + independent
  post-commit re-run).
- c/ and tests/ byte-identical to baseline 361f5668 (git diff empty);
  historical M4 evidence byte-identical (run-20261217T063908Z and
  run-20261217T064820Z untouched).

### M4R1 status
- Authorized modifications ONLY: the installation contract (§0M4.2/§0M4.5
  accuracy corrections + superseding §0M4R1), this working document, the
  session handover (§52) and the new evidence directory run-20261217T090353Z.
  No executable modification was necessary; none was made.
- Push record: closure commit
  `7a9a0ae73ab0271053d9117e2d64cb068a7e26ed` pushed; local HEAD, tracking
  ref and `git ls-remote fork refs/heads/feature-C30E-CCTV` verified equal
  at that SHA; post-commit protected-path re-run PASSED against 361f5668;
  isolated committed-tree extraction matched all bound source/tool/document
  hashes and re-verified the manifest (322 OK / 0 FAILED) from the
  extraction. The record commit (handover §52.8 + this push record) is
  pushed and re-verified so the remote HEAD equals the final local SHA.
- This executor does not self-accept. STOP for independent review. Do NOT
  begin M5. M5: NOT STARTED. Critical-path eligibility: UNKNOWN.
  Recoverable-time eligibility: UNKNOWN.