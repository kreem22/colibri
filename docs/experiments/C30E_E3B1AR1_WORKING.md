# C30E E3B1AR1 — End-to-End Observation Integration

**Status: IMPLEMENTED AND MODEL-FREE TESTED; INDEPENDENT REVIEW PENDING.**
No self-acceptance. The original E3B1AR1 assignment continues; no new phase.

- Continuation baseline: `4fd64b16b9c37eb1415faf71b0b1ccdb3fd3b6fa`.
- Original assignment baseline: `e81164a9774812e7006df64c1953de94f25022dc`.
- Tested implementation: `052f80770f2ea7e1a4c51c9cba7fac7948ccb5f5`,
  isolated committed worktree, clean tracked implementation.
- Implementation commits: `1bbad36c`, `052f8077`. This record and evidence are
  published separately after qualification.
- **Actual Colibri launches: ZERO.** No production source changes, backend
  dispatch, service termination, model launches, optimization, clock calibration,
  E4/E5/C31 or E2 reopening.

## Continuity and correction of prior claims

Before modification, local HEAD, the tracking ref and actual
`git ls-remote fork refs/heads/feature-C30E-CCTV` all matched `4fd64b16`.
Read the original assignment in the prior session log, the session handover,
binding E3 contract, E3B0R2/E3B1A records and the previous working record.

The previous working record overstated integration and evidence authority.
Digest syntax was not artifact verification; the old four-arm function exercised
sleep children. Those claims are superseded by the implementation and tests
described here. The previous evidence directory and its invalid three-entry
manifest remain unchanged historical material, not qualification authority.

## Accounting — F01/F02/F03

`parse_e1_accounting` now reads every exact source report of these three kinds:
`[qwen36 iq2]`, `[qwen36 c30e-e1-iq2]` and
`[qwen36 c30e-e1-iq2-v2]`. Matrix diagnostics and phase-specific row/lifecycle
accounting stay distinct. Source-defined scope is process-cumulative; snapshots
are retained, not summed or promoted to request deltas. Decreasing cumulative
counters, duplicate fields, invalid Boolean/state/counter domains and unsupported
scope/unit labels are refused.

Positive CPU evidence can come from confirmed fallback matrices or phase CPU
completion rows, including direct CPU work. GPU matrices never imply CPU work.
Missing GPU counters do not establish zero. Registration success requires state
1, not an arbitrary nonempty state.

An explicit diagnostic zero can establish **IQ2-specific** absence only.
`absence_of_unintended_metal` remains false and whole-request Metal absence is
`UNAVAILABLE`: the existing IQ2 reports do not enumerate every Metal path.
Process-cumulative evidence also does not establish a request-local delta.
Historical M5BR2 phase/lifecycle reports are included in the focused controls.

## Recorder evidence — F04

`bind_observer_evidence` now reads actual pointer-free extraction artifacts,
checks the complete extraction manifest and hashes, and matches campaign, arm,
request and durable reservation identity. It reconciles sizes, metadata,
manifest/snapshot/event run IDs, request IDs, statistics, admitted/drained
counts, allocation components, loss and five-stage command settlement.
Observer-OFF evidence is refused.

The existing M5BR2 reader and frozen validator are compiled and executed on the
artifacts. Supplied PASS labels and supplied logs are not authority. Validator
findings are inspected as well as exit status: the historical reader's zero
exit alone does not reject every new structural defect hidden behind its
already-INDETERMINATE result.

Supported reader profile is currently the accepted 889-event profile; other
profiles fail closed. The replayed historical extraction is verified against
its existing manifest. It remains **INDETERMINATE, unqualified mask 9,
implemented_dimensions_valid=false, complete=false**. Neither extraction binding
nor publication upgrades this classification.

The ON stand-ins copy accepted extraction output bytes, explicitly labelled
`FIXTURE_REPLAY`; they do not run LLDB, create new production footage or dispatch
Metal. The accepted 17-event extraction verifier is also exercised unchanged.
There is no new descriptor, authority pin or canonical evidence admission.

## Comparisons — F05

Comparisons require canonical same-compute OFF/ON identities and matching
workload, model, configuration and revision bindings. Measurements must be finite
and domain-valid; byte/count quantities are bounded nonnegative integers and
denominators must be positive. Nonfinite derived ratios/loss are unavailable.

Byte and accounting digests are recomputed from local bytes/parsed observations,
not accepted merely because two digest strings match. Verified unequal values
produce `MISMATCH`; missing/invalid authority produces `UNAVAILABLE`.
OFF recorder facts stay unavailable without a separate non-recorder observation.
Only existing diagnostic thresholds are used.

The rehearsal observes within-path byte, generated-count and accounting
equality. Its measured host timing ratios are preserved, including diagnostic
FAIL results; no performance qualification is claimed. Matched arm RSS and decode
throughput remain unavailable: cumulative child `getrusage` is not arm RSS, and
no qualified decode interval was observed.

## Campaign stop and cleanup — F06

The existing supervisor now persists TIMEOUT as a campaign stop as well as
resource stops, failed integrated observations and unverified cleanup.
If stop persistence fails, finalization cannot resolve away the reservation:
success/publication is blocked, and unresolved state prevents later admission.
Explicit recovery and consumed lifetime budget semantics are retained.

Failed, empty or malformed cleanup discovery stays unknown (`None`), not an
empty survivor set. Cleanup discovery receives the remaining absolute budget;
there is no extra unbounded final probe. The 120-second outer ceiling,
30-second graceful and 10-second forced limits, four total attempts, one per
arm and zero retries are unchanged. Shorter deterministic test limits do not
relax these ceilings.

## Single integrated workflow — primary deliverable

The modified `four_arm_model_free_rehearsal` exercises:

1. Fresh admission and invocation/authority/identity checks.
2. Durable reservation in the existing single ledger.
3. Supervisor-owned protocol child, fresh private working directory.
4. The accepted protocol parser attached to that process, with no second spawn.
5. Concurrent deadline/resource monitoring and bounded stderr collection.
6. Accounting interpretation and ON extraction-artifact verification.
7. Frozen validation and settlement reconciliation.
8. Owned cleanup, durable finalization and permitted publication.
9. Within-path comparison inside the private local boundary.

All four canonical synthetic arms complete this path. The SAME path rejects
nonzero exit, malformed protocol, timeout, resource stop and incomplete evidence.
Additional controls exceed DATA declaration, line, total stdout storage and
stderr storage limits. All nine negative scenarios deny publication, verify
cleanup, persist a stop and block a different subsequent arm without creating
another child.

Protocol storage is bounded to 1 MiB, generated bytes to 256 KiB and lines to
4096 bytes. Stderr storage is separately capped at 1 MiB. These are tooling
storage bounds, not additional model workloads. Successful large payloads are
not the sole bound control.

The future production verification interface binds actual isolated executable
and backend hashes, source/interfaces/revision, model/tokenizer, effective
environment/workload/invocation, fresh runtime state and the designated ledger
with remaining budget. Its digest must match externally supplied authority.
Stand-in controls reject backend substitution and nonfresh state. This
interface **cannot create a production process**, even if verification succeeds.
No actual production authority was issued.

## Qualification

All commands in `commands.txt` ran from the isolated committed implementation.

| Control suite | Result |
|---|---|
| E3A readiness | 21/21 |
| M5BR2 protocol | 12/12 |
| E3B0 safety | 8/8 |
| E3B0R1 integrated | 11/11 |
| E3B0R2 focused | 17/17 |
| E3B1A focused, now integrated | 15/15 |
| New E3B1AR1 focused groups | 10/10 |
| Defect reproduction at committed continuation baseline | 8/8 reproduced |
| Same reproduction at tested implementation | 0/8 remain |

Total retained/new groups: **94/94**. Focused groups include 35 invalid
accounting values, 48 invalid measurement/count inputs, missing evidence,
resealed corruption, identity substitutions, frozen-validator task corruption,
deadline-stop persistence failure and bounded unknown cleanup.

Evidence: `docs/experiments/evidence/C30E_E3B1AR1/run-20261219T043118Z/`.
The evidence includes actual per-attempt replay manifests, frozen-validator
outputs, persistent ledgers, comparisons and historical artifact references.
Their 14 referenced extraction-file hashes were checked against committed
historical files; historical bytes are not duplicated or relabelled as new
runtime evidence. `SHA256SUMS` covers every new evidence file except itself.

Implementation scope is exactly seven test/tooling paths in `implementation.json`;
publication scope is this record, new evidence and append-only handover.
Production/protected paths, binding contracts and historical evidence are unchanged.

## Separate readiness and authority facts

- **Integrated adapter:** implemented and tested in synthetic/replay scope;
  independent acceptance pending.
- **Fresh host admission:** REFUSED, competing Ollama activity observed and left
  untouched (80% free memory, 339.69 MiB swap, approximately 25.7 GiB free disk).
- **Actual production launch authority:** NOT GRANTED.
- **Unsupported runtime facts:** actual CPU/Metal participation, whole-request
  Metal absence, fresh production capture/closure/completeness, matched timing/RSS,
  full token/numerical/KV/recurrent-state equivalence and cross-clock qualification
  remain unestablished. A04 remains deferred mandatory;
  `CLOCK_QUALIFICATION_REQUIRED` and UNKNOWN critical-path/recoverable-time
  eligibility remain binding.

**STOP for independent review. No self-acceptance. Do not launch the actual
four-arm campaign. Actual Colibri launches: ZERO.**
