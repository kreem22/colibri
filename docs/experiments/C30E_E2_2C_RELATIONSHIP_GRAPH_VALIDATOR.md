# C30e E2.2c — Standalone Relationship Graph Validator

**Qualification documentation.** Implements E2.2c on branch `feature-C30E-CCTV`.
Extends E2.2b-R2 (accepted source `43847d0afeb16722ef33a68bbcf770c5249f4999`,
accepted branch tip `456c48c9b12df1c32ebbe2ab442f8fe0d9a7a759`) with parent/child
containment graph validation and execution-dependency DAG validation.

**Recorder baseline:** `e817e3c5fde0283fa7d975d6894486ae51fe31cd`

**Scope:** validator source and fixtures only. No recorder changes, no E1 changes,
no production integration, no service operations, no model launches, no
authentication, no live inspection.

**Stop point:** independent review before E2.2d.

---

## 1. Task identity and profile rules

### 1.1 Logical task identity

Task identity is `(run_id, task_id)` for nonzero task IDs. Request and forward
identities are contextual attributes, not additional key components.

### 1.2 Event families that establish task existence

Only `C30E_EV_TASK` events establish a task node. Other event families
(`C30E_EV_EDGE`, `C30E_EV_PROVENANCE`, etc.) do not create task nodes even when
they reference task IDs.

### 1.3 Zero task ID semantics

Zero `task_id` represents absence only where the profile explicitly permits it
(`parent_absence_mode`). Zero is not a universal sentinel; the profile must
declare whether zero means "external root," "absent parent," or "unresolved."

### 1.4 Root and parent-absence semantics

- Explicitly declared roots are valid via `in->root_task_ids`.
- Independent disconnected task hierarchies are supported.
- A task with no parent and no explicit root declaration is "parent-absent"
  (not automatically a root).

### 1.5 Permitted relationships

Contextual and cross-scope relationships are governed by a per-profile
cross-scope policy: `FORBIDDEN`, `SAME_CONTEXT`, or `PERMITTED`. Relations
violating the policy produce `C30E_V_FK_CROSS_SCOPE_FORBIDDEN` findings.

### 1.6 Required relationship coverage

Expected relationships (parents and dependencies) are declared independently
of observed events. Coverage modes are `UNKNOWN`, `EMPTY`, `COMPLETE`,
`PARTIAL`. Only `PARTIAL` emits coverage-missing findings; `UNKNOWN`,
`PARTIAL`, and `EMPTY` mark the relationship dimension unqualified when not
`COMPLETE`.

### 1.7 Repeated lifecycle records

Repeated lifecycle records for the same logical task are legitimate
observations. Conflicting definitions or context bindings are distinguished
from normal repeated observations via `C30E_V_FK_TASK_CONTEXT_CONFLICT`.

### 1.8 No invention from unresolved references

An unresolved reference does not establish task existence. Rejected or
malformed input records never become authoritative graph nodes.

---

## 2. Parent containment graph

### 2.1 Construction

Parent-child containment is constructed independently of execution dependencies.
Each `C30E_EV_TASK` event's header `parent_task_id` is the declared containment
edge from child to parent.

### 2.2 Detection

- Missing parents: `C30E_V_FK_PARENT_MISSING` — referenced parent task ID not in scope
- Ambiguous parents: `C30E_V_FK_AMBIGUOUS_PARENT` — parent resolves to multiple tasks
- Conflicting assignments: a task cannot be assigned more than one parent
- Self-parenting: `C30E_V_FK_SELF_PARENT` — task is its own parent
- Containment cycles: detected via iterative Kahn's algorithm
  `C30E_V_FK_CONTAINMENT_CYCLE`

### 2.3 What is NOT done

- Containment is not converted into execution edges
- Child durations are not subtracted from parent durations
- Parent absence is not silently interpreted as root

### 2.4 Root support

Explicitly declared roots are accepted. Independent disconnected task hierarchies
are valid; disconnected nodes are not inherently invalid.

---

## 3. Execution dependency graph

### 3.1 Edge resolution

`C30E_EV_EDGE` predecessor and successor task IDs are resolved against the
declared task scope. Edge semantics are preserved:

| Edge type | Meaning |
|---|---|
| DATA | Data dependency |
| STATE | State transition dependency |
| BARRIER | Synchronization barrier |
| RESOURCE | Resource contention/acquisition |
| POLICY | Policy-enforced ordering |

### 3.2 Evidence grades

Three states are distinguished:

- **Observed**: edge event explicitly present
- **Inferred**: edge derived from structural analysis (cycle detection result)
- **Unavailable**: no evidence either way

The existing `observed` byte alone does not establish all three states.
Unavailable coverage is not converted into an empty graph.

### 3.3 Detection

- Missing/ambiguous endpoints: `C30E_V_FK_DEPENDENCY_ENDPOINT_MISSING`
- Self-links: `C30E_V_FK_EDGE_SELF_LINK`
- Repeated observations: `C30E_V_FK_EDGE_REPEATED`
- Conflicting relationships: `C30E_V_FK_EDGE_CONFLICT`
- Cycles: `C30E_V_FK_EDGE_CYCLE` via iterative Kahn's algorithm

### 3.4 What is NOT done

- Dependencies are not manufactured from array order, timestamps, shared
  parents, resource association, or producer sequence
- Disconnected nodes are not invalid
- Absent dependency observations are not proof of independence

---

## 4. Algorithms and complexity

### 4.1 Bounded hash tables

Task indexing and edge deduplication use open-addressing hash tables with
linear probing:

- **Task table**: fixed capacity 65,536 entries; 64-probe budget per lookup
- **Edge table**: fixed capacity sized to relationship count; 64-probe budget
- All probe sequences are bounded; table exhaustion produces `LIMIT_EXCEEDED`

### 4.2 Iterative Kahn's algorithm

Both containment and dependency cycle detection use Kahn's topological sort
iteratively (no recursion):

- Initialize: compute in-degree for each node; enqueue zero-in-degree nodes
- Process: dequeue node, decrement successors' in-degree, enqueue newly zero
- If processed count != node count: cycle exists
- Complexity: O(V + E) time, O(V) auxiliary space

### 4.3 Complexity summary

| Operation | Time | Space | Bound |
|---|---|---|---|
| Task indexing | O(V) | O(V) | 65,536 nodes |
| Edge insertion/dedup | O(E) | O(E) | 65,536 links |
| Containment cycle detection | O(V + E) | O(V) | iterative |
| Dependency cycle detection | O(V + E) | O(V) | iterative |
| Expected relationship checking | O(E_expected) | O(1) | bounded probes |
| Total | O(V + E) | O(V + E) | within 64 MiB scratch |

### 4.4 Checked arithmetic

All size multiplications and allocations use checked arithmetic. Overflow
produces `LIMIT_EXCEEDED` rather than silent wraparound.

### 4.5 Resource limits

| Resource | Limit | Enforcement |
|---|---|---|
| Task nodes | 65,536 | `C30E_V_MAX_TASK_NODES` |
| Relationship links | 65,536 | `C30E_V_MAX_RELATIONSHIP_LINKS` |
| Aggregate scratch | 64 MiB | fixed stack/heap arrays |
| Retained findings | 8,192 | `C30E_V_MAX_FINDINGS`; truncation reported |

---

## 5. Contract versioning

Contract extended from v1 to v2. New public structures and enums:

- `C30E_V_FK_PARENT_MISSING`, `C30E_V_FK_AMBIGUOUS_PARENT`, `C30E_V_FK_SELF_PARENT`,
  `C30E_V_FK_CONTAINMENT_CYCLE`
- `C30E_V_FK_DEPENDENCY_ENDPOINT_MISSING`, `C30E_V_FK_EDGE_SELF_LINK`,
  `C30E_V_FK_EDGE_REPEATED`, `C30E_V_FK_EDGE_CONFLICT`, `C30E_V_FK_EDGE_CYCLE`,
  `C30E_V_FK_CROSS_SCOPE_FORBIDDEN`
- `C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING`, `C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED`
- `C30E_V_FK_PARENT_COVERAGE_MISSING`, `C30E_V_FK_DEPENDENCY_COVERAGE_MISSING`
- `c30e_v_expected_parent`, `c30e_v_expected_dependency` input structures
- `c30e_v_cross_scope_policy`, `c30e_v_rel_coverage` enums
- Profile fields: `parent_absence_mode`, `cross_scope_policy`,
  `parent_coverage`, `dependency_coverage`, `expected_parents`,
  `expected_parent_count`, `expected_dependencies`, `expected_dependency_count`
- `C30E_V_IMPLEMENTED_DIMENSIONS`, `C30E_V_UNIMPLEMENTED_DIMENSIONS`,
  `C30E_V_ALL_DEFINED_DIMENSIONS`

Version bumped because public struct layouts and enum values changed
incompatibly with v1.

---

## 6. Fixture results

### 6.1 Retained fixtures (v01-v59)

All 59 existing E2.2b fixtures pass unchanged. Recorder-manifest compatibility
test passes.

### 6.2 New E2.2c fixtures (v60-v83)

| Fixture | Scenario | Result |
|---|---|---|
| v60 | Valid nested containment and independent roots | PASS |
| v61 | Valid dependency DAG and disconnected nodes | PASS |
| v62 | Repeated task lifecycle observations | PASS |
| v63 | Conflicting context bindings | PASS |
| v64 | Explicit root declaration | PASS |
| v65 | Absent parent (zero task_id) | PASS |
| v66 | Unresolved parent reference | PASS |
| v67 | Conflicting parent assignments | PASS |
| v68 | Self-parenting | PASS |
| v69 | Containment cycle | PASS |
| v70 | Missing dependency endpoint | PASS |
| v71 | Ambiguous dependency endpoint | PASS |
| v72 | Dependency cycle | PASS |
| v73 | Repeated edge observations | PASS |
| v74 | Observed vs inferred vs unavailable evidence | PASS |
| v75 | Valid cross-scope relationships (PERMITTED) | PASS |
| v76 | Forbidden cross-scope relationships (FORBIDDEN) | PASS |
| v77 | Empty vs unknown coverage | PASS |
| v78 | Missing independently expected relationships | PASS |
| v79 | Rejected input records not establishing task nodes | PASS |
| v80 | Deep graph within resource limits | PASS |
| v81 | Diagnostic truncation under high findings | PASS |
| v82 | Deep graphs, resource limits, bounded failure | PASS |
| v83 | Diagnostic truncation under high findings | PASS |

**Results: 83 passed, 0 failed** (normal build and ASan+UBSan build)

---

## 7. Memory bounds

All allocations are fixed-size or stack-allocated:

| Buffer | Size | Location |
|---|---|---|
| task_table | 65,536 × 16 bytes | ~1 MiB stack |
| edge_table | variable × 24 bytes | heap, bounded by link count |
| dep_edges | 65,536 × 40 bytes | ~2.6 MiB stack |
| containment_queue | 65,536 × 8 bytes | ~0.5 MiB stack |
| edge_queue | 65,536 × 8 bytes | ~0.5 MiB stack |
| node_in / edge_in | 65,536 × 8 bytes each | ~1 MiB stack |
| findings | 8,192 × 48 bytes | ~0.4 MiB stack |
| task_nodes | 65,536 × 32 bytes | ~2.1 MiB stack |
| **Total worst-case** | **~11 MiB** | **within 64 MiB scratch** |

ASan qualification run required `stack_size_mb=256` due to large stack frames
from fixed-size arrays. This is a build/linker consideration, not a runtime
memory violation.

---

## 8. Semantic decisions

### 8.1 Classification flow

1. If any decisive (severity ERROR) finding → INVALID
2. Else if incomplete or uncertain findings → DESCRIPTIVE_INCOMPLETE
3. Else if relationship_unqualified → DESCRIPTIVE_INCOMPLETE
4. Else if completeness_established → COMPLETE_FOR_PROFILE
5. Else → INDETERMINATE

### 8.2 Overall trace completeness

**Overall trace completeness remains unqualified.** The `completeness_established`
flag is never set in E2.2c because the `v_unqualified_mask` always includes
unimplemented dimensions (CLOCK, CONSERVATION). This is intentional per the
requirement: "Overall trace completeness must remain unqualified."

COMPLETE_FOR_PROFILE classification is structurally possible but not achieved
in E2.2c due to unimplemented dimensions.

### 8.3 Critical-path eligibility

**Critical-path eligibility remains UNKNOWN** (`C30E_V_ELIG_UNKNOWN`). No
timestamp validation, temporal lifecycle ordering, clock conversion,
conservation equations, or critical-path computation is implemented.

### 8.4 Evidence grade separation

Observed, inferred, and unavailable evidence are tracked separately. The
`observed` byte on edge events is treated as observed-evidence only; it does
not establish inferred or unavailable states.

### 8.5 Rejected input records

Rejected or malformed input records do not establish authoritative task nodes.
They produce findings but are excluded from graph construction.

---

## 9. Limitations

1. **No timestamp validation**: timestamps are not checked for validity,
   ordering, or clock domain compatibility.
2. **No temporal lifecycle ordering**: lifecycle state transitions are not
   validated against temporal constraints.
3. **No clock conversion**: no GPU/host or cross-clock conversion is performed.
4. **No conservation equations**: snapshot accounting is not checked.
5. **No critical-path computation**: critical-path eligibility is UNKNOWN.
6. **No recursion**: all graph algorithms are iterative; recursion depth is
   bounded to zero.
7. **64-probe hash table budget**: worst-case lookup is bounded but may
   produce LIMIT_EXCEEDED under adversarial input.
8. **Unimplemented dimensions**: CLOCK and CONSERVATION dimensions are not
   validated; overall completeness cannot be established.
9. **ASan stack size**: large fixed arrays require `ASAN_OPTIONS=stack_size_mb=256`
   for sanitizer builds.

---

## 10. Findings affecting E2.2d or E2.2e

### 10.1 Downstream contract changes discovered

1. **Profile contract version**: v2 introduces new struct fields and enums;
   downstream consumers must be updated to v2 layout.
2. **Coverage modes**: E2.2d/E2.2e should consider whether `UNKNOWN` vs
   `EMPTY` vs `COMPLETE` coverage needs downstream interpretation.
3. **Evidence grades**: downstream critical-path computation needs to
   distinguish observed vs inferred vs unavailable edges before computing
   paths.
4. **Cross-scope policy**: downstream components must enforce the same
   FORBIDDEN/SAME_CONTEXT/PERMITTED policy for cross-scope relationships.
5. **Finding kinds**: new finding kinds (42-66 range) must be recognized by
   downstream consumers.

### 10.2 What E2.2d/E2.2e must not assume

- E2.2c does not validate timestamps; E2.2d must not assume timestamp validity
- E2.2c does not compute critical paths; eligibility is UNKNOWN
- E2.2c does not check conservation equations
- E2.2c does not treat `observed` byte as establishing all three evidence states

---

## 11. Build and qualification commands

### Normal build

```bash
gcc -O0 -g -o test_debug -Ic tests/test_c30e_cctv_validator.c c/c30e_cctv_validator.c c/c30e_cctv_observer.c -lm
./test_debug
```

### ASan+UBSan build

```bash
ASAN_OPTIONS=stack_size_mb=256 gcc -O0 -g -fsanitize=address,undefined -o test_asan -Ic tests/test_c30e_cctv_validator.c c/c30e_cctv_validator.c c/c30e_cctv_observer.c -lm
ASAN_OPTIONS=stack_size_mb=256 ./test_asan
```

### Manifest compatibility

```bash
gcc -O0 -g -o test_manifest -Ic tests/test_c30e_cctv_validator_manifest.c c/c30e_cctv_validator.c c/c30e_cctv_observer.c -lm
./test_manifest
```

### Results

- Normal build: 83 passed, 0 failed
- ASan+UBSan build: 83 passed, 0 failed
- Manifest compatibility: PASS

---

## 12. Source, compiler, executable and evidence-manifest bindings

**Source files modified:**
- `c/c30e_cctv_validator.h` — contract v2 types and constants
- `c/c30e_cctv_validator.c` — graph validation implementation
- `tests/test_c30e_cctv_validator.c` — 83 fixtures (v01-v59 retained, v60-v83 new)
- `tests/test_c30e_cctv_validator_manifest.c` — recorder manifest compatibility

**Compiler:** GCC (Apple clang 21) with `-O0 -g`; ASan+UBSan with
`-fsanitize=address,undefined`

**Executable bindings:** `test_debug`, `test_asan`, `test_manifest`

**Evidence manifest:** recorder manifest compatibility preserved; no recorder
changes.

---

*End of E2.2c qualification documentation. Stop for independent review before E2.2d.*
