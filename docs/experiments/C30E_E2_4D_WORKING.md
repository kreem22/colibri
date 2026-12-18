# C30E E2.4D — Footage Export Hardening and Full Qualification (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.**

**Authorized baseline:** `3bc9fec07391c58637f33881118baade0e2d38d3`.
Verified before modification: local HEAD, tracking ref `fork/feature-C30E-CCTV`
and actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`3bc9fec07391c58637f33881118baade0e2d38d3` on branch `feature-C30E-CCTV`
(`baseline-verification.json`).

This is a qualification-only campaign. No production change, model launch,
Metal execution, LLDB, network access, live recorder/service access,
optimization, clock calibration, Perfetto, E2.4D-adjacent stage, E2.5, E3 or
C31 was performed or is authorized by this record.

## 1. Requirement-to-control matrix (Q01–Q17)

`q01-q17-matrix.json` carries the complete matrix: for each requirement the
exact obligation, the contract section, the accepted controls reused, the new
controls, the qualification tier (E2E end-to-end vs COMPONENT
component-level synthetic), the expected observable result, the actual result,
the evidence reference and the remaining limitations.

**All 17 requirements PASS; all twelve §10.3 focused control groups PASS**
(`focused-control-coverage.json`). Accepted findings were not reopened: the
134 accepted controls are reused unchanged and are not duplicated merely to
raise the control count.

Tier discipline: end-to-end qualification uses the two retained real-evidence
subjects through the genuine CLI publication mechanism. Component-level
synthetic qualification is used only where pinned admission (digest and
authority pins) legitimately prevents synthetic bytes from being admitted
end-to-end; no new canonical authority pin was created to admit synthetic
evidence, and every synthetic fixture is explicitly marked as synthetic.

## 2. New qualification tooling

- `c/tests/e24d_independent_check.py` — read-only independent cross-format
  qualification checker. It does **not** import the exporter package and does
  not invoke `cross_check`/`cross_check_all`; it parses the four published
  artifacts on their own terms and reconciles them against the source record
  bytes using its own minimal descriptor-driven header reader. It is not a
  second production validator, interpretation pipeline or publication
  authority. Fourteen obligations are checked per subject: shared export
  identity, canonical classification and dimension masks, record counts,
  ordering (A/D in source order; C ordinal marks in ascending-forward lane
  order), **every record reference resolving to the exact source record bytes
  with matching identity and lifecycle-state fields**, fixed limitations
  across A/B/C/D, the six-layer coverage block across A/D/B, historical
  non-override, absence of any unsupported temporal claim, and containment
  never presented as dependency.
- `c/tests/e24d_campaign.py` — campaign runner. Verifies baseline continuity,
  runs the accepted regression suite plus the new controls in a fresh child
  process, exports both subjects in fresh bounded child processes with honest
  measurement, runs the independent reconciliation, the deterministic mutation
  corpus, the privacy/file-access audit, the execution-boundary audit and the
  atomic publication campaign, then writes the matrix, the coverage matrix,
  the reports and the evidence manifest.
- `c/tests/test_c30e_cctv_export_e24d.py` — 55 new bounded controls.

## 3. Hostile and malformed input campaign

`mutation-corpus.json` records a deterministic, explicitly enumerated corpus of
18 mutations (no randomness, no unbounded fuzzing, no retained outputs), each
with its identity, tier, expected outcome and actual outcome. Truncated
records, trailing bytes, 966-event count, unsupported family, event-size
mismatch, duplicate JSON keys, NaN/Infinity/float constants, excessive
nesting, invalid UTF-8, altered descriptor id, wrong detached digest, missing
canonical, conflicting canonical and a symlinked role file were all rejected
with deterministic diagnostics; unknown lifecycle codes stayed
`UNKNOWN_CODE_n` rather than being promoted. No unhandled crash, traceback,
partial output or diagnostic leak of source content or path was observed.

## 4. Lifecycle, semantic, temporal and relationship coverage

The synthetic corpus exercises the existing interpretation pipeline over TASK
states 1–11, GPU states 1–9 and GPU refusal reasons 0–7: exact state names,
`UNKNOWN_CODE_n` for unknown codes, CPU_DIRECT / CPU_RECOMPUTED /
GPU_COMPLETED / GPU_DISCARDED remaining four distinct observations,
ERROR / DISCARDED / REFUSED remaining distinct, and no settlement, interval,
duration or scheduling claim asserted by any GPU observation. Zero versus
non-zero host fields differ correctly; `gpu_time_valid=1` with zero device
fields still yields no interval; a non-zero `host_scheduled_ns` never creates a
SCHEDULED observation; TASK elapsed remains a logical envelope; a non-zero
`scheduled_cpu_ns` is carried as a raw field with no occupancy claim; the
header timestamp keeps its `recorder_reservation_not_operation` role. Parent
identity zero is not containment; a non-zero parent identity is containment
labelled `containment_not_dependency`.

## 5. Privacy and execution-boundary audit

`privacy-audit.json`: five forbidden neighbouring files (`prompt.txt`,
`request.bin`, `environment.json`, `protocol.raw`, `model.gguf`) were placed
in the subject evidence directory. Absence from the output is not treated as
proof — `builtins.open` was instrumented during a genuine export: **no
forbidden file was opened**, the evidence directory was never enumerated, and
the sentinel reached no artifact, stream or diagnostic.

`execution-boundary.json`: static token audit of the exporter implementation
modules (socket, subprocess, ctypes, lldb, requests, urllib, eval/exec,
os.system, popen, Metal, objc, ctypes.CDLL) is clean; the exporter package is
not linked into the production Makefile; a runtime control asserts that a
real export launches no subprocess and opens no socket; trace export remains
refused with `CLOCK_QUALIFICATION_REQUIRED`. Harness behaviour is explicitly
distinguished: the campaign runner itself launches bounded offline exporter
child processes for measurement.

## 6. Resource boundary qualification

`resource-report.json`. The **accepted binding profile** was used, not the
superseded pre-amendment proposal: 965-event plan, 512-byte records,
494,080-byte event file, 16 GPU commands per eligible forward, two eligible
forwards, single producer, and the unchanged 67,108,864-byte capture ceiling.
The 65,536-event exporter proposal was not restored. The actual 965/966
boundary is exercised end-to-end at the decoder.

Each subject was exported in a **fresh bounded child process**; the child
reports its own `getrusage(RUSAGE_SELF).ru_maxrss` and wall time. `ru_maxrss`
units are handled per platform (Darwin bytes, Linux KiB → bytes); this run
reports bytes.

| Subject | Input bytes | Output bytes (A/B/C/D) | Managed workspace estimate | Peak child RSS | Wall |
|---|---|---|---|---|---|
| 889 | 456,779 | 1,568,083 / 12,947 / 295,572 / 1,591,894 | 1,952,896 | 57,098,240 | 0.133 s |
| 17 | 10,409 | 40,027 / 6,200 / 9,752 / 36,513 | 36,736 | 32,014,336 | 0.004 s |

Both subjects are within the 16 MiB managed-workspace target and the 128 MiB
process-RSS target. The managed-workspace figure is the exporter's own
fixed-per-record estimate and is **not** presented as an RSS measurement. The
camera's 67,108,864-byte aggregate capture ceiling is a separate camera-path
obligation and is not conflated with the offline exporter budgets.

Output boundaries were exercised at the exact cap and one byte over for A,
B, C and D and for the aggregate cap, using the real rendered sizes of the
retained subjects; no maximum-size buffer was allocated for a superficial cap
test.

## 7. Atomic publication failure campaign

`atomic-publication.json` — ten deterministic scenarios against the genuine
four-file publication mechanism, in disposable directories only, with retained
evidence never mutated: success (exactly four files), existing target (refused,
sentinel untouched), invalid destination, write failure for each of the four
outputs, fsync failure, rename failure, and cross-format verification failure.
Every refusal left **no published target and no staging residue**; the
existing target was untouched; protected inputs were byte-identical after a
failed publication.

## 8. Retained evidence campaign

Both retained subjects were regenerated repeatedly in different temporary
directories, working directories, input paths and irrelevant environment
settings (TZ, LC_ALL, HOME). All eight A/B/C/D hashes and both export
identities are unchanged:

| Subject | Output | SHA-256 (prefix) | Status |
|---|---|---|---|
| 889 | footage.json | `1a3a8cabbf8e…` | pinned match |
| 889 | ledger.jsonl | `026d4f56fc21…` | pinned match |
| 889 | review.md | `28d4f42dc789…` | unchanged |
| 889 | sequence.svg | `f60378cc1015…` | unchanged |
| 17 | footage.json | `707628098ac3…` | pinned match |
| 17 | ledger.jsonl | `30ceb95ad066…` | pinned match |
| 17 | review.md | `0316ca01a7d9…` | unchanged |
| 17 | sequence.svg | `05bc205e88d8…` | unchanged |

Export identities unchanged: 889
`6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98`, 17
`88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200`. The 889
subject retains all six non-overriding historical attestations. Input bytes
were verified immutable across a full publication. Hashes and results are
retained; no duplicate copies of unchanged export artifacts are stored.

## 9. Controls and regression

`control-results.json`: **189/189 passing, 0 failures, 0 errors, 0 skipped**
(134 accepted controls preserved unchanged + 55 new E2.4D controls), exit
status 0, command
`python3 -m unittest test_c30e_cctv_export test_c30e_cctv_export_formats test_c30e_cctv_export_e24d`.

## 10. Changed paths (authorized scope only)

- `c/tests/e24d_independent_check.py` — independent cross-format checker
- `c/tests/e24d_campaign.py` — campaign runner
- `c/tests/test_c30e_cctv_export_e24d.py` — 55 new bounded controls
- `docs/experiments/C30E_E2_4D_WORKING.md` — this record
- `docs/experiments/evidence/C30E_E2_4D/run-20261218T091556Z/` — compact
  evidence (baseline verification, control results, Q01–Q17 matrix, focused
  control coverage, mutation corpus, privacy audit, execution-boundary audit,
  resource report, atomic publication results, independent cross-format
  reconciliation for both subjects, protected-path verification, campaign
  results, evidence manifest) — 88 KiB total, no export artifacts retained
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` — append-only entry

All other tracked paths protected and unchanged (`protected-paths.json`): no
exporter implementation file, accepted control, descriptor, binding, authority
pin, historical evidence, contract or production source was modified. No new
dependency; Python standard library only.

## 11. Binding limitations preserved

Every previously accepted limitation is preserved unchanged: 3,902 E1 GPU
commands are a different population from the 32 camera-admitted commands;
whole-request computational coverage is unavailable; GPU device intervals are
unavailable; qualified GPU clock error is unavailable; per-dispatch MULTI
chains are unavailable; authenticated caller provenance is unavailable;
`findings_total` and `findings_truncated` are unavailable; full numerical/KV/
recurrent-state equivalence remains unavailable. Critical-path eligibility:
UNKNOWN. Recoverable-time eligibility: UNKNOWN. Trace export remains blocked
by `CLOCK_QUALIFICATION_REQUIRED`. The 889 canonical classification remains
INDETERMINATE with unqualified mask 9 (IDENTITY | RELATIONSHIP) and the 17
canonical remains COMPLETE_FOR_PROFILE.

**No performance, optimization or production eligibility claim is derived from
this offline campaign.** No self-acceptance.

## 12. Remaining limitations and blockers

No blockers. Two scope limits are stated rather than papered over:

- **Component-tier coverage where pinned admission blocks end-to-end
  synthetic qualification.** Lifecycle, refusal, unknown-code, parent-identity
  and synthetic time-field variations are qualified at component tier against
  the existing interpretation pipeline. The retained real evidence remains
  the positive end-to-end evidence. No canonical pin was created to admit
  synthetic bytes end-to-end.
- **Shapes absent from the retained evidence.** Non-zero loss/drop/pending/
  abandoned counters, saturated drop epochs, self-links, dependency cycles
  and missing relationship endpoints do not occur in the retained evidence.
  The exporter displays raw values and never repairs, closes or infers edges,
  so no end-to-end synthetic qualification of those shapes is claimed; the
  corresponding controls assert the non-fabrication properties instead.

Awaiting independent review. E2.4D qualification is **COMPLETE** on the
evidence recorded above; no self-acceptance is claimed.
