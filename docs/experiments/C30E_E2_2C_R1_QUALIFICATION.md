# C30e E2.2c-R1 — Graph Correctness and Evidence Integrity

This report is the corrected E2.2c qualification addendum for review of
`244857d529b7ae45363a7b8858f3e08183ee265a`. It preserves the earlier
`C30E_E2_2C_RELATIONSHIP_GRAPH_VALIDATOR.md` as historical evidence; use this
report for the corrected fixture mapping, implementation bounds, and R1
qualification results.

**Implementation source revision:** `e3e41f2ecab4b64d2925b8e31d92bfdfd58dd1fd`
**Branch:** `feature-C30E-CCTV`
**Accepted E2.2b source:** `43847d0afeb16722ef33a68bbcf770c5249f4999`
**Accepted E2.2b branch tip:** `456c48c9b12df1c32ebbe2ab442f8fe0d9a7a759`
**Recorder baseline:** `e817e3c5fde0283fa7d975d6894486ae51fe31cd`

The original 83 fixture obligations are retained; reviewer corrections repaired
misleading assertions without dropping those obligations. Six focused R1
fixtures (v84–v89) bring the suite to 89. Recorder and E1 source files are
unchanged. No timestamp validation, temporal lifecycle ordering, clock
conversion, conservation equation, critical-path computation, production
integration, service operation, live inspection, authentication, or model
launch is included. Work stops for independent review before E2.2d.

## Semantic contract

Logical task identity is `(run_id, task_id)` for nonzero task IDs. Only
structurally validated `C30E_EV_TASK` events establish task nodes; edge
references, expected relationships, rejected records, malformed task states or
grades, conflicting duplicate event identities, and ambiguous wrapped
identities do not create authoritative nodes. Request and forward IDs are
context bindings, not identity components. Producer ID identifies an observer
and does not distinguish logical tasks.

Profile v3 requires a TASK-only existence-family mask. Task-state bounds are
checked before lifecycle-mask shifts. A lifecycle mask reports missing state
coverage; it does not filter out otherwise valid parent or context observations.
Parent absence is profile-defined: zero may be a root, unresolved absence, or a
root only when listed under `EXTERNAL_ROOTS`. A declared external root with a
nonzero parent is a distinct root/parent conflict. Independent disconnected
hierarchies and disconnected dependency nodes are valid.

Containment is separate from execution dependencies. The parent graph uses
validated task parent observations only; it is not translated into causal
edges, and no durations are adjusted. Dependency identity is the directed
`(predecessor, successor, edge_type)` tuple; multiple edge types between the
same endpoints are distinct relationships. Repeated same-grade observations
are retained as repeats. Conflicting context bindings are reported and prevent
relationship qualification rather than being collapsed into normal repetition.

Scope policy applies to both graph types:

| Policy | Rule |
|---|---|
| `FORBIDDEN` | Each endpoint must have one context binding and the relationship's request/forward tuple must match both. |
| `SAME_CONTEXT` | The explicit relationship tuple must bind to both endpoints; endpoints may have other bindings. |
| `PERMITTED` | Cross-context relationships are accepted; producer changes alone are not conflicts. |

Observed, inferred, and unavailable evidence are preserved separately. The
recorder grade and `observed` byte must form a valid pair; the byte alone is not
treated as a three-state encoding. Unavailable evidence is never inserted as a
causal edge. Inferred and unavailable observations, expectations, ambiguous
contexts, unresolved endpoints, partial/unknown coverage, or weak expectation
provenance leave the relationship dimension unqualified. An exact match to an
inferred or unavailable expectation does not turn it into observed evidence.
Unavailable-only links do not prove an unexpected causal relationship under
complete coverage.

`UNKNOWN` and `PARTIAL` coverage leave unseen relationships unresolved but do
not suppress checks of explicitly supplied expectations. `EMPTY` is a
declared-empty relationship set and conflicts with a nonempty expectation
array. `COMPLETE` and `EMPTY` detect unexpected observed/inferred relationships.
Coverage and independent expectation provenance are caller assertions; this
offline validator does not authenticate their source.

## R1 corrections

| Finding | Implemented correction |
|---|---|
| C01 | Initialize all containment adjacency heads before inserting any child link. v84 compares parent-first, child-first, and shuffled producer order. |
| C02 | Complete structural and identity validation before graph admission. A separate admission flag preserves identity/sequence diagnostics while excluding rejected task evidence and invalid duplicate identities from graph construction. |
| C03 | Validate task state and grade before admission; lifecycle-state shifts occur only after the state range check. Lifecycle requirements report coverage and never discard contradictory parent/context evidence. |
| C04 | Producer is provenance, not task identity. Scope policies apply consistently to containment and dependencies. Dependency type is part of both hash and equality keys. Profile v3 fixes existence to TASK-only. |
| C05 | Grade and context survive endpoint resolution, deduplication, expected-edge matching, and causal adjacency. Only observed/inferred edges enter cycle analysis; inferred cycles are warnings and unresolved evidence prevents qualification. |
| C06 | Every graph hash operation has a bounded 64-probe budget. Expected relationship checks use indexed tables, not nested scans. v88 forces actual graph task-index probe exhaustion and verifies `LIMIT`/interruption. |
| C07 | Relationship evidence is independently qualified from identity, sequence, and loss. Empty/complete/partial/unknown coverage, expectation provenance/scope, missing expectations, and unresolved grades are checked without claiming overall completeness. |

Graph classification and qualification remain separate: a decisive observed
contradiction can classify the input invalid, while graph-only findings affect
the relationship dimension rather than silently unqualifying identity,
sequence, and loss. `dimensions_evaluated`, `dimensions_interrupted`, and
`unqualified_dimensions` remain distinct. Overall trace completeness is never
qualified, and critical-path eligibility remains `UNKNOWN`.

## Algorithms, complexity, and memory

Task, context, relationship, and expectation indexes use open addressing with
bounded linear probing. Probe exhaustion is an explicit `LIMIT` outcome, never
a missing-key answer. Expected dependency matching is indexed by the same
endpoint/type identity used for insertion and equality. Parent observations are
resolved against indexed task IDs. Containment and dependency cycles use
iterative Kahn processing; no recursion or stack allocation proportional to
graph depth is used.

Let `R` be input records, `V` task nodes, `L` observed relationship links, and
`X` supplied roots/relationship expectations. Graph indexing, endpoint
resolution, expectation matching, and cycle passes are bounded by
`O(64 * (R + V + L + X))` due to the fixed probe budget; each Kahn pass is
`O(V + L)`. The inherited sequence-gap ordering sorts at most `R` producer/
sequence pairs (`qsort`, `O(R log R)` on the qualified platform). There is no
quadratic expected-edge scan or unbounded hash probing.

At maximum configured capacities on the qualified 64-bit arm64 target, the
measured total of all validator-controlled scratch allocation payloads is
**50,397,184 bytes (48.0625 MiB)**, below the 64 MiB ceiling. This includes
event/expected identity tables, producer and context indexes, task and
relationship indexes, parent observations, validity flags, edge arrays,
in-degree arrays, and queues. Caller-owned input and findings buffers and
allocator bookkeeping are excluded. The code checks the aggregate requested
allocation arithmetic before allocation. Limits remain 65,536 tasks, 65,536
combined observed relationship links, and 8,192 retained findings; diagnostics
truncation is reported and prevents qualification.

No nonstandard stack setting was used. The preflight shell stack limit was
8,176 KiB, the graph algorithms are iterative, and the fail-fast sanitizer run
passed with that default limit. Exact type sizes and the allocation sum are in
`C30E_E2_2C_R1_EVIDENCE/scratch-measurement.stdout.log`; the reproducible
measurement source is alongside it.

## Fixture mapping and qualification

v01–v59 retain the E2.2b obligations. The corrected graph fixture mapping is:

| Fixture | Scenario |
|---|---|
| v60 | Valid nested containment, two independent roots, complete parent expectations |
| v61 | Valid typed dependency DAG, disconnected node, complete expectations |
| v62 | Repeated lifecycle observations for one logical task |
| v63 | Multiple producers observe one logical task; producer is not identity |
| v64 | Explicit external root, plus contradictory root/nonzero-parent declaration |
| v65 | Missing parent endpoint |
| v66 | Unresolved parent under partial coverage |
| v67 | Conflicting parent assignments |
| v68 | Self-parenting |
| v69 | Containment cycle |
| v70 | Missing dependency endpoint |
| v71 | Ambiguous dependency endpoint |
| v72 | Dependency self-link |
| v73 | Distinct edge types between the same endpoints |
| v74 | Genuine repeated same-grade edge observation |
| v75 | Observed dependency cycle |
| v76 | Observed, inferred, and unavailable evidence grades |
| v77 | Permitted cross-scope edge and valid `SAME_CONTEXT` edge |
| v78 | Forbidden cross-scope dependency and containment |
| v79 | Empty versus unknown relationship coverage |
| v80 | Independently expected but missing parent relationship |
| v81 | Rejected records do not establish graph endpoints |
| v82 | Deep graph, configured resource limit, and bounded failure |
| v83 | Diagnostic truncation and fail-closed qualification |
| v84 | Parent-first, child-first, and shuffled producer-order invariance |
| v85 | Rejected/conflicting identities and ambiguous wrapped identity |
| v86 | Zero/out-of-range states, malformed lifecycle mask/grade, TASK-only profile, and lifecycle coverage |
| v87 | Inferred cycle, unavailable-only cycle, and ambiguous context endpoint |
| v88 | Actual 64-probe graph task-table exhaustion returns `LIMIT` |
| v89 | Partial expectations, explicit-empty unexpected edge, and contradictory empty-set declaration |

Final bounded runs, following the recorded resource preflight:

| Qualification | Build | Run / timeout | Result |
|---|---:|---:|---|
| Normal 89-fixture suite | 0 | 0 / 60 s | 89 passed, 0 failed |
| Fail-fast ASan + UBSan, same 89 fixtures | 0 | 0 / 60 s | 89 passed, 0 failed |
| Accepted-recorder manifest compatibility | 0 | 0 / 60 s | PASS after recorder shutdown |
| Scratch bound measurement | 0 | 0 | 50,397,184 bytes |

Compiler: Apple clang 21.0.0 (`clang-2100.4.1.1`), target
`arm64-apple-darwin27.2.0`. Sanitizer runtime used
`ASAN_OPTIONS=halt_on_error=1:abort_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. LeakSanitizer was not
enabled; this platform aborts when `detect_leaks=1` is requested. No ASan or
UBSan finding occurred in the supported fail-fast run.

The evidence directory records exact commands, status files, build and run
stdout/stderr separately, resource preflight, scratch measurement, SHA-256
sums, and executable hashes. Its `SHA256SUMS` manifest is
`7b37488f1ccc612ceab874aa804898836494b1395fcfe1ffd02169a9964f402a`.
The implementation source revision is
`e3e41f2ecab4b64d2925b8e31d92bfdfd58dd1fd`; the qualified source hashes are:

| File | SHA-256 |
|---|---|
| `c/c30e_cctv_validator.c` | `afaea2bfe1f62619f3faa09203cbfd9553389bc30ada74926afea99cd99cefcb` |
| `c/c30e_cctv_validator.h` | `3ba351f80b3f8fd3866d014949f9e2adbe0df286284d5da484a48c3147284ea5` |
| `tests/test_c30e_cctv_validator.c` | `0e359afce06c9d353feaccdb4edea943d7e659216a98d1087869e1ae32c200ba` |
| `tests/test_c30e_cctv_validator_manifest.c` | `944cf7ad180a9c9d862a6285d56a7b195045098052f460069441f7141f10d27d` |

Executable SHA-256 bindings (binaries are not committed):

| Executable | SHA-256 |
|---|---|
| `/tmp/test_c30e_r1` | `3ee75b105bc9b8ccb281ef33756925202b30615d0ed01c62f899afb4e4685215` |
| `/tmp/test_c30e_r1_san` | `b0f084780b528e76e82a9656c4aea3efe5afbf4b8d380aa40da158356ecf05b2` |
| `/tmp/test_c30e_manifest_r1` | `b9131aba987404dbdcb402b5bb9926c536bf89fe7a321856f8daa3861012df80` |
| `/tmp/c30e_r1_sizes` | `12ee4cad4bd6240ccee62206e3914ed3439d7954695390d19ae343e5e56fd61b` |

## Downstream contract and stop point

E2.2d/e consumers must use contract v3, profile v3, and provenance v2. Public
input structures changed: expected parent/dependency records now carry explicit
scope and evidence grade, provenance carries independent relationship
expectation status, and profile v3 fixes task existence to TASK events. Any
compiled consumer using the old structure sizes or relationship semantics must
be rebuilt and updated; recorder and E1 layouts are unchanged.

E2.2d must not treat a valid relationship graph as timestamp/clock validation.
E2.2e must not interpret disconnected nodes, absent dependency records, or
partial/unknown coverage as proof of independence or trace completeness.
Neither downstream phase may create nodes from unresolved references or
convert containment into execution dependencies. This work does not authorize
temporal lifecycle ordering, timestamp/clock conversion, conservation
equations, critical-path computation, or production integration. Independent
review is required before E2.2d.
