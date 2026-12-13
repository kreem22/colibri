# C30E E2.2d-R1 — Temporal Correctness and Evidence Closure

## Scope and disposition

This R1 corrects the demonstrated temporal-evidence defects against baseline
`ad3f392d12c24280bfd94d85c939cd0d43932d33`, with evidence HEAD
`4cbf8b50365efaffc1589a60fcb5c34b9e865457`. It changes only the validator
contract/implementation, its fixture driver, and this new R1 evidence set.
The accepted recorder and E1 files are unchanged. Existing evidence and
uncommitted documentation were preserved.

The original v01–v108 fixture obligations remain; four focused fixtures,
v109–v112, bring the suite to 112. The original v102 reversal-detection
obligation remains and now checks the actual finding detail, severity, basis,
and CLOCK qualification.

## Corrections

- **D01 — reversal magnitude:** compare a checked absolute timestamp difference
  for either ordering. `clock_error_ns` is defined as an aggregate bound on the
  absolute difference of a compared pair, not a per-endpoint bound to double.
  Comparability, bound qualification, and direct observation grade are checked
  before either numeric ordering can qualify.
- **D02 — evidence admission:** record-local CPU/GPU interval checks are
  explicitly limited to fields on that record. Task lifecycle conclusions
  require a resolved observed task with unambiguous context; unresolved
  bindings report coverage limitations. GPU lifecycle facts are an explicitly
  command-scoped contract and do not imply TASK existence.
- **D03 — field availability:** `c30e_v_input.timing_availability` declares
  populated timing fields per record. A set bit makes timestamp zero valid;
  an absent map declares no timing fields available. `gpu_time_valid` does not
  establish host-stage availability. Host stages are checked only when
  applicable to the recorded GPU state; missing applicable evidence follows
  the OPTIONAL/REQUIRED policy.
- **D04 — uncertainty and policy:** unavailable, malformed, incomparable,
  uncertain, and qualified evidence remain distinct. Insufficient
  comparability, error qualification, or observation grade blocks
  qualification for ordered and reversed values alike. GPU timing policy now
  controls missing-field coverage. Producer identity uses explicit presence
  state, including producer ID zero; unavailable task evidence cannot establish
  that scope.
- **D05 — GPU identity and outcomes:** state aggregation requires nonzero
  device and command IDs, with stable queue, encoder, dispatch, task, and
  context identity. Conflicts prevent aggregation and coverage qualification.
  Inferred states cannot fulfill authoritative coverage. Command-scoped
  discard/consumption exclusivity does not prohibit completion followed by
  discard; task-level GPU complete/discard remains coverage-only because TASK
  records do not bind outcomes to commands.

No timestamp conversion, actual operation ordering, conservation equations,
critical-path computation, calibration, production integration, live/service
operations, model launches, or authentication was introduced. Overall
completeness remains unqualified and critical-path eligibility remains
`UNKNOWN`.

## Qualification

Fresh resource preflight and exact bounded commands are preserved in
`C30E_E2_2D_R1_EVIDENCE/`. Normal and fail-fast ASan+UBSan runs each report
**112 passed, 0 failed**. The first sanitizer launch requested leak detection,
which this Apple sanitizer runtime does not support; its exit status 134 and
full output are preserved. After a second fresh preflight, the same
ASan+UBSan binary passed with `-fno-sanitize-recover=all`, ASan halt-on-error,
and UBSan halt-on-error enabled; leak detection was not part of the successful
qualification.

The accepted-recorder manifest compatibility driver passed after shutdown.
Maximum validator scratch payload measured **62,980,096 bytes
(60.062500 MiB)** against the unchanged single **67,108,864-byte (64 MiB)**
aggregate ceiling. The durable source and executable hashes are in
`C30E_E2_2D_R1_EVIDENCE/source-and-executables.sha256`; all evidence files are
covered by `C30E_E2_2D_R1_EVIDENCE/SHA256SUMS`.

This closes only the scoped R1 corrections and bounded qualification. It does
not qualify overall completeness or critical-path eligibility. Stop for
independent review before E2.2e.
