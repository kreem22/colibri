# C30e E2.2c-R2 — Evidence-Grade Boundary Closure

**Implementation source commit:** `97a4ef6e72fc73fbfec101b857b52c5f048e49f8`
**Branch:** `feature-C30E-CCTV`
**R2 baseline source:** `e3e41f2ecab4b64d2925b8e31d92bfdfd58dd1fd`
**R1 evidence HEAD:** `309b6a6f7c3e35d74f6bbdf28d4b6f613ce927e9`
**Accepted E2.2b source:** `43847d0afeb16722ef33a68bbcf770c5249f4999`
**Accepted E2.2b branch tip:** `456c48c9b12df1c32ebbe2ab442f8fe0d9a7a759`
**Recorder baseline:** `e817e3c5fde0283fa7d975d6894486ae51fe31cd`

R2 closes the remaining task-evidence admission, uncertain-endpoint cycle, and
qualification defects without redesigning the R1 graph algorithms. All 89
existing fixture obligations are retained; three new fixture groups bring the
suite to 92. The ambiguous-zero-endpoint assertion in v71 and partial-coverage
qualification assertion in v35 were corrected to match the clarified evidence
semantics. Recorder and E1 source files are unchanged.

## Evidence boundary and semantic decisions

The existing complete validation pass remains the authority boundary:
malformed, rejected, conflicting duplicate, and ambiguous wrapped event
identities do not enter graph construction. Event identity is
`(run_id, producer_id, producer_sequence)`; logical task identity is
`(run_id, task_id)`. Producer changes remain observer provenance, not task
identity.

Only a structurally valid TASK event with **direct** evidence establishes
authoritative task existence. The task index also retains inferred- or
unavailable-only IDs as candidates so relationship resolution can distinguish
an unresolved definition from a genuinely absent ID. Candidate-only tasks emit
`TASK_EXISTENCE_UNRESOLVED`; they cannot establish lifecycle coverage, roots,
parent assignments, endpoint validity, or decisive cycles.

Lifecycle coverage counts only direct task observations. Inferred lifecycle
states are retained separately and identify why a required state remains
uncovered; unavailable states do not satisfy the requirement. Direct task
observations alone populate authoritative context bindings. Inferred contexts
are reconciled after all direct bindings have been indexed, making the result
independent of input order; an inferred binding that disagrees with a direct
binding makes affected relationships ambiguous. Unavailable contexts do not
create conflicts.

Containment parent assignments are resolved separately from dependencies.
Conflicting direct parent assignments remain decisive. Conflicting inferred
assignments are warnings and are excluded from containment adjacency;
unavailable assignments are reported as unresolved and never establish roots
or parent links. A parent relationship can enter containment adjacency only
when its child and parent are direct-established tasks, scope is valid, and
the relationship is not context-ambiguous. Inferred parent links may support
only uncertain cycle findings; unavailable links never enter adjacency.

Dependency and containment cycles are definitive only when every participating
endpoint is direct-established and every participating relationship is
admitted, observed evidence. Inferred cycles remain warning-grade. Edges with
unavailable evidence, candidate-only endpoints, ambiguous direct contexts, or
conflicting edge contexts cannot contribute to definitive cycles. Raw
unresolved relationship records remain distinct from the admitted graph.

Missing nonzero endpoints are decisive only when their relationship coverage
is `COMPLETE` or `EMPTY` **and** task-definition coverage is `COMPLETE` or
`EMPTY` with usable, run-bound provenance declaring
`task_existence_independent`. Relationship coverage alone is insufficient.
Weak or absent task-coverage provenance makes a missing endpoint a warning;
an endpoint present only as an inferred/unavailable candidate is ambiguous,
not missing. Two zero dependency endpoints are ambiguous and warning-grade.
The task-coverage declaration is a scoped caller assertion that the TASK
definition set is exhaustive; the validator does not authenticate that
assertion or accept a separate expected-task-ID list.

`implemented_dimensions_valid` is now false whenever an implemented dimension
is unqualified, including relationship uncertainty. `dimensions_evaluated`
continues to mean that checks ran to completion; `dimensions_interrupted`
continues to identify checks cut short. Thus successful execution is distinct
from evidence qualification. Overall trace completeness remains unqualified,
and critical-path eligibility remains `UNKNOWN`.

## Public contract changes and downstream effects

The incompatible public structure and semantic changes are versioned:

| Structure | R1 | R2 | Change |
|---|---:|---:|---|
| Validator contract | v3 | v4 | Updated input/profile/provenance semantics |
| Analysis profile | v3 | v4 | Adds `task_coverage`; existence remains TASK-only |
| Provenance | v2 | v3 | Adds `task_existence_independent` |

E2.2d/e consumers must rebuild for these structure sizes and explicitly
interpret task-coverage provenance, candidate-only task identities, and the
revised meaning of `implemented_dimensions_valid`. They must not treat a
run-bound caller assertion as independently authenticated, turn inferred or
unavailable task evidence into authoritative definitions, or treat a valid
graph as temporal validation, trace completeness, or critical-path eligibility.
The recorder manifest and E1 layouts are unchanged.

No timestamp validation, temporal lifecycle ordering, clock conversion,
conservation equations, critical-path computation, production integration,
service operations, live inspection, authentication, or model launches were
added.

## Algorithms, bounds, and limitations

Task resolution, inferred-context reconciliation, parent/dependency endpoint
resolution, deduplication, and expectation matching use bounded open-addressed
indexes with a 64-probe budget. Probe exhaustion returns `LIMIT`; it is never
reported as a missing or unexpected relationship. The new inferred-context
reconciliation adds one bounded pass over parent/task observations.
Containment and dependency cycle checks remain iterative Kahn passes, with no
recursion proportional to input depth.

For `R` validated records, `V` task IDs, `L` relationship links, and `X`
expectations/roots, graph work remains bounded by
`O(64 * (R + V + L + X))`; each cycle pass is `O(V + L)`. Existing sequence
ordering sorts at most `R` producer/sequence pairs, `O(R log R)`. The measured
maximum validator scratch payload is **51,445,760 bytes (49.062500 MiB)**,
below the 64 MiB ceiling. This includes all validator-controlled table and
array payloads at configured maxima; caller-owned input, findings buffers, and
allocator bookkeeping are excluded. Limits remain 65,536 tasks, 65,536
combined relationship links, 8,192 retained findings, and explicit
resource/probe-limit outcomes.

Preflight and sanitizer qualification used the default 8,176 KiB stack limit;
no nonstandard stack setting was needed. Task/relationship expectation
provenance and task-definition coverage remain caller assertions. Unresolved
evidence can therefore prevent qualification but cannot be independently
authenticated by this offline validator.

## Fixtures and qualification results

v01–v89 remain in the suite. New focused regressions are:

| Fixture group | Additional cases |
|---|---|
| v90 | Direct versus unavailable parent assignments; conflicting inferred parents; unavailable lifecycle completion; dependency endpoints supported only by unavailable task evidence |
| v91 | Observed dependency cycle with ambiguous task context; containment cycle with ambiguous context; missing endpoint under weak task-coverage provenance |
| v92 | Completed check execution with unqualified relationship evidence; direct task evidence contradicting a usable independently declared empty task set |

The inherited v75 observed dependency cycle remains a positive regression for
genuine direct-endpoint/direct-edge cycle detection. v71 now asserts that two
zero endpoints are ambiguous rather than treating ambiguity as proof of a
missing authoritative task.

Fresh resource preflight was recorded at `2026-12-13T05:18:14Z` on Apple clang
21.0.0 (`clang-2100.4.1.1`), target `arm64-apple-darwin27.2.0`, macOS
`27.2.0`, 16 GiB physical memory, and 47 GiB filesystem free. Exact commands,
timeouts, output streams, status files, preflight data, source hashes,
executable hashes, and the evidence manifest are in
`C30E_E2_2C_R2_EVIDENCE/`. The checkout HEAD at preflight was the R1 evidence
HEAD; the R2 implementation files were present in the worktree and are bound
to the subsequent implementation commit and source hashes below.

| Qualification | Build | Run | Result |
|---|---:|---:|---|
| Normal validator suite | 0 | 0 / 60 s | 92 passed, 0 failed |
| Fail-fast ASan + UBSan | 0 | 0 / 60 s | 92 passed, 0 failed; no sanitizer report |
| Accepted-recorder manifest compatibility | 0 | 0 / 60 s | PASS after recorder shutdown |
| Maximum scratch measurement | 0 | 0 / 60 s | 51,445,760 bytes |

The sanitizer build used `-fsanitize=address,undefined
-fno-sanitize-recover=all -fno-omit-frame-pointer` and runtime
`ASAN_OPTIONS=halt_on_error=1:abort_on_error=1`,
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. All bounded runs used the
60-second timeout and default stack. The first scratch-tool compile had an
incorrect include path (`-Ic`) and exited 1; the corrected `-I.` build and
measurement passed. Both attempts and statuses are retained in the evidence
folder.

The exact SHA-256 bindings for the committed source files and qualification
executables are in `source-and-executables.sha256`. `SHA256SUMS` binds every
R2 evidence artifact except itself; its SHA-256 is
`e1174c52b4bfea7d4e9a834049153a4ac4cdc1f14594e808311e22369c122618`.

**Stop point:** E2.2c-R2 is committed and pushed for independent review.
Do not proceed to E2.2d until that review is complete.
