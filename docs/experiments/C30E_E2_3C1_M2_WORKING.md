# E2.3c1-M2 — Qwen Caller Installation: Durable Working Checkpoint

**Purpose:** continuation checkpoint for the M2 assignment (context-pressure
resilience). Final records live in the contract amendment (§0M2), handover
(§43) and the M2 evidence directory. This file is a working aid, not evidence.

## Baseline (verified)

- Branch `feature-C30E-CCTV`; local HEAD == `fork/feature-C30E-CCTV` ==
  `9c331671643dec732bce421d4d92955abbc9c73e` (the verified E2.3c1-M1 push
  record). `git ls-remote fork feature-C30E-CCTV` equal at start.
- M0–M0R3 and M1 independently accepted within their bounded scopes
  (handover §38–§42; contract §0/§0R/§0RR/§0R3/§0M1).

## Authorized scope (M2 only)

- Production source: `c/qwen36.c` (+ minimal private caller-side helper
  header only if justified — current decision: NOT needed, all M2 code stays
  in qwen36.c; fixtures include qwen36.c single-TU like the Q typed fixtures).
- Supporting: M2 fixtures, test runners, source-placement verifier extensions,
  scoped M2 evidence, contract amendments, handover.
- PROTECTED in M2: `c/Makefile` (M3 wires C30E_CCTV_METAL_ENABLED), M0 adapter
  (`c/c30e_cctv_capture.c/.h`), M1 backend (`c/backend_metal.mm`,
  `c/c30e_e1_iq2_gpu_trace.h`), recorder, validator, schema, E1 headers and
  accounting implementation, inference kernels, other engines, historical
  evidence.
- Existing E1 boundary functions MAY receive additive CCTV boundary hooks
  (E1 behavior/data unchanged).
- No Metal dispatch, inference execution, model launch, service execution.
- M3/M4/M5 NOT started.

## Key design decisions (M2)

1. **Compile gate:** `C30E_CCTV_METAL_ENABLED` (compile definition; M3 wires
   the Makefile; M2 supplies it via scoped direct compile commands only).
   M2 code gated: `defined(C30E_CCTV_ENABLED) && C30E_CCTV_ENABLED &&
   defined(C30E_CCTV_METAL_ENABLED) && C30E_CCTV_METAL_ENABLED &&
   defined(COLI_METAL)` (macro `Q36_CCTV_METAL_CAMERA`).
2. **Runtime opt-in:** env `C30E_CCTV_METAL` accepted value exactly `1`;
   unset/`0`/other → excluded (no GPU events). Does NOT independently activate
   recording (requires C30E_CCTV selection + admission + window).
3. **Admission:** in `q36_cctv_begin_at_accept` after successful
   `c30e_cctv_capture_begin`, once per context:
   `c30e_cctv_capture_gpu_profile_admit(ctx, 16, DEVICE_ID=1, QUEUE_ID=1)`
   (run-local logical constants; never hardware ids). Failure → caller-side
   metadata, inference unchanged.
4. **Accelerated-request exclusion:** in the M2 build, if Metal IQ2 is
   *requested* (`COLI_METAL` compiled && `COLI_METAL_IQ2_XXS` env set —
   read-only env fact, never init) but the GPU profile is not admitted, the
   request does NOT qualify for the accepted CPU-only typed profile
   (forward eligibility 0; lifecycle-only evidence; caller-side metadata).
5. **Trace acquisition:** at the four direct backend call sites
   (`q36_iq2_xxs_metal_try` :3196, `q36_iq2_xxs_metal_try_act` :3224,
   `q36_iq2_xxs_metal_try2_act` :3253/:3262,
   `q36_iq2_xxs_metal_multi_w_raw` :3310): when the GPU window is open and the
   per-forward cap permits, call the `_traced` variant with a fresh
   per-call `ColiIq2GpuTrace`; otherwise the existing untraced symbol.
   GEMM has no production caller (verified: no `coli_iq2_gemm*` reference in
   qwen36.c/colibri.c); translation supports GEMM synthetically only.
6. **Translation:** explicit E1→CCTV tables (never assume numeric equality):
   kind 1/2/3→1/2/3; submission/terminal/publication domains mirrored via
   explicit tables; refusal E1 0..6 → CCTV NONE..TEST_INJECTED(7) with
   E1 UNKNOWN→NONE only when SUBMITTED (else translation failure metadata);
   `encoded` derived from the audited path (`submission==SUBMITTED` ⟹ encode
   completed before commit); injected=1 or E1 refusal TEST_INJECTED in
   production → reject with caller metadata (fixture-only markers).
   Caller-side pre-validation (version, domains, trace/result consistency,
   geometry, timestamp monotonicity) before folding; adapter re-validates.
7. **Folding:** `c30e_cctv_capture_gpu_command_result` under the innermost
   open envelope (MoE > op > layer; forward-level-only → NO_ENVELOPE metadata,
   no fold). Facts layer = current layer index (new bounded static, set at
   layer envelope entry). Per-forward cap 16 counts trace requests
   (fold attempts); cap reached → untraced path for the rest of the forward;
   settlements continue.
8. **Settlement (caller-side, E1-independent):** bounded pending table
   (16 commands/forward × ≤16 slices; supported-profile MULTI multiplicity
   bound 2·topk=16): token, forward, kind, dispatch_count, published units,
   per-slice units, slice intervals (caller-side matching ONLY — never
   exposed). Hooks (additive, before E1 guards):
   - CONSUMED at `q36_e1_v2_accept` sites (interval match; aggregate
     disposition for GEMV/GEMM, `settle_slice` for MULTI incl. multiplicity 1).
   - DISCARDED at `q36_e1_v2_cpu_scratch_write` sites (interval overlap) and a
     region-scoped sweep at `q36_e1_iq2_cpu_done` sites (defensive; no
     fabrication).
   - Exact matching only; ambiguous/duplicate/stale → caller matching-failure
     metadata, no settlement. Forward close clears the table; live entries →
     unresolved metadata (adapter reconciles orphans honestly).
9. **Closure:** adapter closes GPU admission on forward frame pop (already
   implemented, M0R2). Caller clears per-forward state at
   `q36_cctv_forward_leave/cancel`; at `q36_cctv_finish_selected` capture
   `c30e_cctv_capture_get_gpu_scope` before destroy; retain caller-side
   metadata (admission status, exclusions, failures, cap closures, observed
   counts) in bounded statics until process exit; test entries to read them.
10. **Trunk format binding (M2.1):** NOT established in this environment
    (no checkpoint; docs/qwen36.md documents the dense trunk as
    int8/int4 group-scale formats, not IQ2_XXS). Contract position: declare
    T=0 with explicit refusal; trunk IQ2 projection coverage excluded from the
    capacity plan; runtime trunk GEMVs (if any) still observed through the
    same call sites and count against the same cap. Documented limitation.
11. **64-row correction (M2.1):** 64 is the backend MULTI per-call batch chunk
    limit (`coli_iq2_multi_outcome` batch ≤ 64; Qwen chunks ⌈S/64⌉ at
    :3399), NOT an admitted-forward size limit. Workload multiplicity bound:
    decode fuse-off 2·L·K=640 GEMV; fuse-on L=40 MULTI(count=2K=16);
    prefill batch-on Σ_e⌈n_e/64⌉ MULTI(count=2) ≤ K·P/64 + 256. Cap 16
    limits observation regardless.

## Inventory (M2.1, revalidated against 9c331671)

Direct backend invocation sites (all synchronous, serving thread):
| site | line | backend entry | kind |
|---|---|---|---|
| q36_iq2_xxs_metal_try | 3175 (call 3196) | coli_iq2_gemv_outcome | GEMV (trunk, S==1) |
| q36_iq2_xxs_metal_try_act | 3209 (call 3224) | coli_iq2_gemv_outcome | GEMV (down; structurally ineligible) |
| q36_iq2_xxs_metal_try2_act | 3236 (calls 3253,3262) | coli_iq2_gemv_outcome ×2 | GEMV gate+up |
| q36_iq2_xxs_metal_multi_w_raw | 3303 (call 3310) | coli_iq2_multi_outcome | MULTI |
Indirect wrappers: multi_w :3346 (→raw), try2_batch :3371 (→try2_act /
multi_w / chunked raw), matmul_d :3425 (→try; accept :3439; scratch :3456),
moe_gq_decode :7573 (multi_w :7666, try2_batch :7681, try_act :7773; accepts
:7732-7733, :7822; scratch :7630,:7668,:7684,:7747,:7776,:7787),
moe_gq_run :7834 (try2_batch :7915; scratch :7900,:7925,:7959; accepts
:7993-7994). moe_vk_gq_cpu rows :7429/7440/7457: Vulkan tier, excluded.
GEMM: no production caller (backend/test surface only).
Single-producer: engine-serving thread (§1.5 determination revalidated; OMP
regions are non-Metal CPU paths).

## Implementation status

- [x] M2.2 gating + runtime opt-in + admission + accelerated exclusion
      (qwen36.c: Q36_CCTV_METAL_CAMERA gate; q36_cctv_gpu_profile_admit;
      forward_eligible accelerated exclusion; C30E_CCTV_METAL=1 exact)
- [x] M2.3 trace acquisition + translation + folding (5 call sites:
      try/try_act/try2_act×2/multi_w_raw; explicit E1→CCTV tables;
      encoded from audited path; OTHER-timestamp non-transfer; refusal
      UNKNOWN→NONE for SUBMITTED and SUBMISSION-UNKNOWN only)
- [x] M2.4 pending settlement state + consume/discard hooks (begin/accept/
      scratch hooks inside E1 v2 functions BEFORE E1 guards; exact-match
      consume; overlap discard; aggregate vs slice settlement by kind)
- [x] M2.5 cap + closure + final GPU scope capture (cap recorded when
      REACHED; forward open/close; request_finish captures get_gpu_scope
      before destroy)
- [x] M2.6 resource accounting: bounded statics — 16 pending × (token 40B +
      16×2 uintptr + scalars) ≈ 4.6 KB static; no per-event allocation;
      no new synchronization/producer/dispatch/wait/callback/file-write.
- [x] M2.7 fixtures: c/tests/test_qwen36_cctv_metal.c (36 scenarios +
      6 optin-invalid value variants), synthetic backend stub
      c/tests/test_qwen36_cctv_metal_backend_stub.c/.h. ALL PASS normal +
      fail-fast ASan/UBSan (41 normal runs, 38 sanitizer runs).
- [x] M2.1 contract amendment §0M2 WRITTEN (inventory, opt-in values, T=0
      exclusion, 64-row correction, multiplicity bound, refusal-translation
      decision) — campaign results to be appended to handover
- [x] M2.7 campaign runner c/tests/run_c30e_cctv_m2.sh: first clean run
      run-20261216T121139Z (181/181, manifest 2d59c816…aab6) committed as
      an intermediate checkpoint; post-commit verification exposed a
      whitespace-splitting defect in the scoped protected-path checker
      (step names contain spaces/brackets for opt-in values "1 "/" 1");
      checker hardened; FINAL campaign run-20261216T121649Z (181/181,
      manifest d960e9e4…de80, protected-path step passes vs the M2
      baseline with the committed implementation).
- [x] Handover §43 written + final-run record.
- [x] FINAL: commits 9bceae03 (installation) + f1165799 (final evidence +
      hardened checker) + 23a52627 (verified-push record) pushed;
      local HEAD == fork/feature-C30E-CCTV == ls-remote == 23a52627…;
      protected-path check passes vs the M2 baseline on the final HEAD;
      isolated-extraction verification of run-20261216T121649Z: 185/185
      OK, SHA256SUMS d960e9e4…de80. Worktree clean (tracked files).
      STOP for independent review. M3/M4/M5 NOT STARTED.

## Fixture invocation (worked example)

Build (scoped direct compile; Makefile protected):
    clang -O1 -Xclang -fopenmp -I$OMP_INC -Ic -DCOLI_METAL \
      -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1 \
      -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS \
      -DC30E_CCTV_INTEGRATION_TEST \
      c/tests/test_qwen36_cctv_metal.c c/c30e_cctv_observer.c \
      c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
      c/tests/test_qwen36_cctv_metal_backend_stub.c \
      -lpthread -lm -L$OMP_LIB -lomp -framework Accelerate
Run: DYLD_LIBRARY_PATH=$OMP_LIB <bin> <scenario>  (one process per scenario;
optin-invalid takes the value as argv[2]).

## Fixes applied during qualification (recorded for the amendment)

1. gq_act fixtures must be zero-initialized (gq_act_set frees prior buffers).
2. Cap closure recorded when the cap is REACHED (not on a later refused
   request) so a forward ending exactly at the cap records it honestly.
3. Accelerated-unobserved exclusion recorded on ALL admission paths
   (no-optin included), not only on admission failure.
4. Refusal translation: E1 UNKNOWN→NONE permitted for SUBMITTED and
   SUBMISSION-UNKNOWN (the adapter requires NONE for both); NOT_SUBMITTED
   requires an established category (translation fails otherwise).
5. Command-level DISCARDED/CONSUMED is one fact per complete homogeneous
   reconciliation (not per slice) — fixture assertions corrected.
6. Legacy unconditional E1 ledger requires the cpu_done witness after a
   failed GPU attempt before the next logical operation (fixtures simulate
   the production fallback boundary).

## Qualification command pattern (M2, scoped direct compile; Makefile
## protected)

Fixture TU: `c/tests/test_qwen36_cctv_metal.c` (#include "../qwen36.c",
main renamed) compiled with
`-DCOLI_METAL -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1
-DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS -DC30E_CCTV_INTEGRATION_TEST`
linked with adapter objects + synthetic backend stub
(`c/tests/test_qwen36_cctv_metal_backend_stub.c`, build-gated, test-only;
provides traced/untraced IQ2 outcomes with programmable synthetic results and
the other COLI_METAL symbols referenced by qwen36.c: coli_metal_init,
coli_metal_mem_info, coli_metal_register_checked, coli_metal_unregister,
coli_metal_tensor_free, coli_metal_owner_hold/release,
coli_metal_max_buffer_length, coli_metal_register_ranges).
No Metal dispatch: the stub never touches a device.

## Notes / open items

- Adapter GPU facts struct: `c30e_cctv_gpu_command_facts` (kind, submission,
  observed/effective terminal, publication, refusal, injected, encoded, layer
  0..39, dispatch_count 1..512, grid/threadgroup, covered_units,
  host_encode/commit/completed_ns). Token: `c30e_cctv_gpu_token` (full
  capture/request identity + command_id). GPU scope: `c30e_cctv_gpu_scope`
  (version 2).
- Adapter enforcement recap: profile admit once (ACTIVE, owner thread, cap
  1..16, nonzero device/queue, ring 1024/sink≥965/965-event budget/64MiB);
  command_result validates the full matrix + covered%dispatch + parent frame
  (layer cross-check unless FORWARD) + per-forward cap (first closure reason
  wins); published commands → PENDING settlement obligation; orphan
  reconciliation on parent close; forward pop closes admission FORWARD_CLOSED.
- E1 refusal enum: UNKNOWN 0, ADMISSION 1, ARGUMENT 2, RESOLVE 3, RESOURCE 4,
  ENCODE 5, TEST_INJECTED 6. CCTV: NONE 0, ADMISSION 1, ARGUMENT 2, RESOLVE 3,
  RESOURCE 4, ENCODE 5, UNSUPPORTED 6, TEST_INJECTED 7.
- Trace ABI: version 1; kinds 1/2/3; CLOCK_MONOTONIC host ns timestamps,
  0 = unavailable; fresh per call; NULL trace = zero overhead.
- `q36_e1_iq2_cpu_done` (:538) calls `q36_e1_v2_cpu_done` when active;
  CCTV hook must be independent of that guard.
- `intentional_exclusions` is adapter-set at context init (all five bits);
  caller cannot toggle — accelerated-exclusion recorded caller-side.
- Test entries exist under `C30E_CCTV_INTEGRATION_TEST` (:11944+): select,
  accept, finish, phase_set, forward_enter/leave/cancel, layer_enter/leave,
  op_enter/leave, moe_enter/leave, verify_boundary, identity, evidence...
  M2 adds GPU-specific test entries under the same gate + METAL profile.