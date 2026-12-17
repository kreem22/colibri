# E2.3c1-M5A — Real Metal Command Observation (working record)

## Status

EXECUTION AND PUBLICATION COMPLETE for the authorized scope — STOP for
independent review. No self-acceptance. M5B/C31 are not authorized.
Critical-path eligibility: UNKNOWN. Recoverable-time eligibility: UNKNOWN.

## Assignment baseline and accepted scope

- Branch: `feature-C30E-CCTV`.
- Expected and verified local HEAD, `fork/feature-C30E-CCTV` tracking ref and
  actual remote HEAD: `f4ba560ec1432332784aeb029f891318a07c8227`.
- The assignment records M0–M4R1 as independently ACCEPTED within their
  documented implementation, build and offline qualification scopes. M5A does
  not reopen them. In particular, handover §52 records M4R1 closure and its
  independent-review stop; this assignment is the subsequent explicit M5A
  authorization and supplies the M4/M4R1 acceptance record.
- Initial worktree contained only unrelated pre-existing untracked artifacts;
  no tracked files were modified at M5A start.

## Binding scope

Bounded, model-free, synchronous real Metal command execution only. No full
model loading, model inference, service launch, optimization, kernel change,
production timing redesign, synthetic positive execution evidence, or protected
source modification. The accepted M0–M4R1 tools and historical evidence remain
frozen. Stop for independent review after qualification and publication.

Preserved limitations: GPU device-side intervals UNAVAILABLE; qualified GPU/host
clock error UNAVAILABLE; SCHEDULED UNAVAILABLE; per-dispatch lifecycle chains
inside MULTI UNAVAILABLE; parented per-command CPU-fallback TASK records
UNAVAILABLE; whole-request/full-profile coverage UNAVAILABLE; caller-provenance
authentication UNAVAILABLE; async MoE observation UNAVAILABLE; trunk IQ2
projection coverage T=0. Live coverage applies only to operations actually
executed and witnessed. A model-free workload is not Qwen model inference.

## Live execution design and preflight

Smallest supported route, established by targeted inspection:

1. Additive qualification C file includes the unmodified `qwen36.c` exactly as
   the accepted M4 fixture does, with the same camera/test compile gates, but
   links the genuine `backend_metal.mm` object instead of the M4 backend stub.
2. A page-aligned deterministic IQ2_XXS weight allocation is registered with
   `coli_metal_register_checked`; two matrices occupy nonoverlapping registered
   ranges. Unregister precedes host free. No copied production path is added.
3. GEMV calls `q36_iq2_xxs_metal_try`; MULTI calls
   `q36_iq2_xxs_metal_multi_w` with two identified output slices. These are the
   actual production wrappers and invoke the genuine traced backend symbols.
   Settlement uses `q36_e1_v2_accept` at the caller read boundary.
4. Existing integration-test entry points drive the actual request, forward,
   layer and MoE boundaries, typed adapter and recorder. The unmodified frozen
   validator checks source-derived expectations recorded at drive time.
5. Synthetic numerical input is permitted; all backend submission, terminal,
   publication and trace facts come from `backend_metal.mm`. No backend stub is
   linked or used for positive evidence.

No protected production modification is required for this integration.

### Environment

- Hardware: Apple M4, arm64, built-in 10-core GPU, Metal 4 (system profiler).
- macOS 27.2.1 (26B131); SDK 27.2.
- Apple clang/clang++ 21.0.0 (clang-2100.4.1.1).
- Intended C compilation: `-O1 -Xclang -fopenmp`, Homebrew libomp include/lib,
  `-DCOLI_METAL -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_METAL_ENABLED=1
  -DC30E_CCTV_CAPTURE_TEST -DC30E_CCTV_TEST_HOOKS
  -DC30E_CCTV_INTEGRATION_TEST`.
- Intended backend compilation: `clang++ -x objective-c++ -std=gnu++17
  -fobjc-arc -O3 -DCOLI_METAL`, unmodified `c/backend_metal.mm`.
- Intended linkage: harness + real backend object + unmodified observer,
  capture adapter and frozen validator; Metal, Foundation and Accelerate
  frameworks, libomp, pthread and libm. No backend stub object.

### Bounds and numerical policy

- Workload: I=256, O=8; deterministic IQ2_XXS weights and activations.
- Positive commands: one GEMV command and one two-slice MULTI command, each in
  a fresh process and one eligible forward.
- Overhead protocol (planned): six equivalent OFF/ON process pairs, two
  warm-up plus eight measured GEMV operations per process; ten commands per ON
  forward (below the 16-command cap). Initialization, wrapper duration and
  collection/validation are reported separately. Raw host-monotonic samples
  are retained. No host interval is labelled GPU execution time.
- Per-process timeout: 60 seconds for positive/control runs and 120 seconds for
  overhead runs. No stress campaign.
- Reference: accepted independent CPU integer IQ2 activation reference
  (`gq_matmul_act` / `gq_matmul` as applicable), derived before Metal output;
  normalized maximum absolute error <=1e-5, with finite outputs required.
- Camera capacities remain 805 CPU + 160 GPU = 965 planned events, 16 GPU
  commands per eligible forward, at most two eligible forwards, 1024 physical /
  1023 usable ring slots, single-producer ownership, reserved terminal capacity
  and the single 64 MiB aggregate allocation ceiling. Actual evidence struct
  allocation counters, not evidence-directory size, are authoritative.

## Qualification evidence and results

Evidence: `docs/experiments/evidence/C30E_E2_3C1_M5A/run-20261217T125154Z`.
The campaign completed with 31/31 M5A status records exit 0 and the nested,
unmodified M4R1 campaign completed 317/317 status records exit 0. The scoped
verifier reports 400 OK / 0 FAILED across the bound source files and 383-entry
manifest. Manifest SHA256:
`78f3bb81837d1a80043508b80ea5cc6b033228ad516bdd3967091f35248d456b`.

- Genuine backend object and final executable each define exactly one
  `_coli_iq2_gemv_outcome_traced` and one `_coli_iq2_multi_outcome_traced`;
  linkage inspection found no stub satisfaction. Harness executable SHA256:
  `f9a140295c7b8321262ed87fe253092f21bd4c7fb70433a1b39c4d9657c53b13`;
  real backend object SHA256:
  `e4c77e3e2421d9736ead5a329d488bed7e8ffc19674361eb16482a9ccb9a65d1`.
- GEMV and two-slice MULTI returned real backend success and emitted
  ENCODE -> COMMIT -> COMPLETED -> PUBLISHED -> CONSUMED. Both are
  COMPLETE_FOR_PROFILE (63 dimensions evaluated, 0 unqualified, implemented
  dimensions valid, completeness established). The repeated GEMV is equally
  qualified and byte-identical at the numerical output.
- GEMV normalized maximum absolute error: 9.60968626e-08. MULTI slices:
  9.60968626e-08 and 7.87063571e-08 (all <=1e-5, all finite). OFF/ON output and
  independently derived reference bytes are identical for both operation kinds;
  return status and E1 submitted/completed/published/consumed accounting match.
  E1 consumed units are 8 (GEMV) and 16 (two-slice MULTI), with zero discarded,
  zero completed-unpublished and no stale active operation.
- Every positive/repeat run has clean capture closure, one admitted/settled
  command and no unresolved/mixed/incomplete command or observation failure.
  Actual allocation evidence is aggregate_bound=1,581,712 bytes against the
  67,108,864-byte aggregate ceiling; recorder=524,432, sink=523,776,
  context=8,864, evidence=496 bytes, with recorder_limit=1,048,576. This is
  allocation evidence, not evidence-directory storage size.
- Overhead: six OFF/ON process pairs, 48 measured wrapper samples per mode after
  two warmups per process. OFF min/median/mean/stdev/max ns =
  189000/209000/229895.833/56014.147/419000; ON =
  186000/209000/227916.667/59381.147/407000. Observed mean ON/OFF ratio =
  0.991391029; paired delta stdev = 56,638.642 ns. Collection/validation ON mean
  = 3,556,666.667 ns with stdev 2,046,022.939 ns. Initialization and every raw
  paired sample are retained. These are host-visible model-free measurements,
  not GPU kernel or production inference durations. Production overhead and
  eligibility conclusions remain UNKNOWN.
- Protected-path, protected-production-diff and historical-evidence-diff checks
  all passed. No protected production source, accepted tool or historical
  evidence was modified. M5B/C31 were not started.

## Isolated committed-tree and publication record

Publication commit `260b1b9f73fe91179c592a1b08168442a3b2b9ed`
("E2.3c1-M5A: qualify real Metal command observation") was pushed to
`fork/feature-C30E-CCTV`; actual remote HEAD was verified equal to that local
SHA. A fresh `git archive` extraction of the same commit passed the scoped
verifier with 400 OK / 0 FAILED: every bound source hash and all 383 manifest
entries matched from the isolated tree. The subsequent documentation-only
record commit contains this verification record and handover §53.7; no
qualification artifact changes after the verified evidence commit.

## Verification checklist

- [x] Genuine device/linkage preflight and symbol provenance.
- [x] Real GEMV submission/completion/publication/consumption and numerics.
- [x] Real MULTI submission/completion/publication/slice consumption/numerics.
- [x] Immutable recorder copies and frozen-validator COMPLETE_FOR_PROFILE.
- [x] Runtime OFF/ON numerical/status/E1/ownership/cleanup comparisons.
- [x] Bounded raw overhead samples and honest variability conclusion.
- [x] Allocation, capacity, closure and subsequent-process isolation evidence.
- [x] Relevant accepted regressions once, with explicit reuse justification.
- [x] Protected-path verification and historical-evidence preservation.
- [x] One scoped evidence directory and verified SHA256 manifest.
- [x] Isolated committed-tree extraction verification.
- [x] Contract §0M5A and handover append; authorized commit/push/remote check.
- [x] STOP for independent review; no self-acceptance.
