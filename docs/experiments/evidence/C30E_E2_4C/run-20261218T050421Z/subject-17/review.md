# Human-Readable Footage Review

Offline evidence rendering — not a new validation or performance verdict.

| Field | Value |
| --- | --- |
| Export identity | `88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200` |
| Profile | `c30e.cctv.export-profile/1` |
| Camera profile | `c30e.cctv.camera-profile/965-v1` |
| Subject | m5a-17-fixture |
| Canonical classification | COMPLETE_FOR_PROFILE (code 2) |
| Unqualified mask | 0 = _none_ |
| Evaluated mask | 63 = IDENTITY\|SEQUENCE\|LOSS\|RELATIONSHIP\|CLOCK\|CONSERVATION |
| Interrupted mask | 0 = _none_ |
| Critical path: UNKNOWN
| Recoverable time: UNKNOWN
| Historical attestations | 0 (none override canonical) |

## 2. Evidence Bindings

| Role | Instance | Media type | Bytes | SHA-256 |
| --- | --- | --- | --- | --- |
| events | primary | application/octet-stream | 8704 | `6c71324895c83c0447f3d3b6bc7baa45686bd0c21d8f787dd5a32f6e15fba51e` |
| manifest | primary | application/octet-stream | 120 | `958087cfa9c3325de46702e24423531d0424b74efac4880ff0bdc4b4f75443c0` |
| stats | primary | application/octet-stream | 160 | `1323882e7cdcf8a2258b08ff11f3f76146ced8ffe5d620e4e8f7cad8333a5d30` |
| scope | primary | application/octet-stream | 36 | `cc22b120de915c55e60f7690feff77ad9832563733451ede6194f6bc993f092d` |
| metadata | primary | application/json | 1007 | `d12da5bc09f74dcc1dbe6536f7724d73c47aa706e9f734108e0de0ff987ef453` |
| extraction | primary | application/json | 382 | `ff5d532843dd283a2589a5b0bccc41d0c2b3efdfa8fdc23b7febb0e4e1eeba56` |
| descriptor | primary | application/json | 11387 | `1be2f7d300eabc75c7e81813958cdc4d1ecd0cc8190dadd7b455aa5fa8527316` |
| bindings | primary | application/json | 3162 | `5624c55912a4b9207fd4f5224e834531a724dc9c36043037f6948f3692b064b5` |
| canonical_attestation | primary | application/json | 1306 | `cf9c5702d21a94c31d75e3b44d134e8965d70f7db53a776ebc84081ee8a978f8` |

Layout descriptor ID: `arm64-darwin-c30e-cctv-v1-logical/1`

## 3. Interpretation and Provenance

Canonical attestation instance: `m5br2-f01-fixture-canonical-v1`
Canonical authority: `caller_supplied_unauthenticated`
Canonical classification: COMPLETE_FOR_PROFILE (code 2)
Findings written: 19
Findings total: UNKNOWN (not printed by driver)
Findings truncated: UNKNOWN (not printed by driver)
Findings detail available: no
Implemented dimensions valid: yes
Completeness established: yes
Analysis eligibility: UNKNOWN
Source artifact: model-free-fixture.log (sha256 `7ed415adac9d487e779a7c52182728c2e14329966945d19b0b406da971462117`)

Historical attestations (must not override canonical):

No historical attestation overrides the canonical result; every historical item carries does_not_override_canonical: true.


## 4. Scope, Coverage, and Boundedness

### 4.1 Entire model request
Status: UNAVAILABLE
Reason: complete_camera_coverage_not_established

### 4.2 Eligible forward scope
Status: DECLARED_SUBSET
Declared forward limit: 2
Selected forward count: 1
Selected forward IDs: 2, 0
Intentional exclusions: 31

### 4.3 Camera-admitted command scope
Status: DECLARED_BOUNDED_SUBSET
Cap per forward: 16
Commands admitted: 1

### 4.4 Observed records
Supplied/rendered/events: 17 / 17 / 17
TASK records: 12 | GPU records: 5
Distinct task-family IDs: 4 | Distinct GPU command task IDs: 1 | Union task IDs: 5
GPU commands: 1 (GEMV 1 / MULTI 0)
Task records with parent: 9

### 4.5 Successfully settled commands
Observed consumed: 1 | discarded: 0 | error: 0 | refused: 0

### 4.6 Outside-admission and missing/lost evidence
Operations outside admission: UNOBSERVED — outside_admitted_camera_scope_not_recorded
Missing/lost admitted evidence: NOT_ESTABLISHED_BY_EXPORTER

## 5. Task/Envelope and Relationship Summary

Tasks (presentation groupings, source-derived): 4
Observed task state counts (per task grouping, source-derived):
- BEGIN: 4
- COMPLETED: 4
- CREATED: 1
- END: 3

Parent containment records: 9 — containment is not dependency; no transitive closure is implied.
Logical envelopes are not CPU occupancy.
Dependency edges (observed): 0

## 6. GPU Lifecycle (observed stages only — no time axis, no durations)

| Command key | Task ID | Forward | Device | Queue | Command | Encoder | Dispatch | Labels | Observed states | Refs |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `f2-t7-d1-q1-c1` | 7 | 2 | 1 | 1 | 1 | 1 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 5, 6, 7, 8, 9 |

Note: coverage rows summarize what was observed within the bounded admission. Covered units represent command geometry, not time or useful work.

## 7. Limitations and Privacy

- async_moe_observation:UNAVAILABLE
- caller_provenance_authentication:UNAVAILABLE
- caller_supplied_unauthenticated
- critical_path_eligibility:UNKNOWN
- findings_total:UNAVAILABLE
- findings_total_unavailable
- findings_truncated:UNAVAILABLE
- findings_truncated_unavailable
- full_numerical_kv_recurrent_state_equivalence:UNAVAILABLE
- gpu_clock_error:UNAVAILABLE
- gpu_device_intervals:UNAVAILABLE
- parented_per_command_cpu_fallback_tasks:UNAVAILABLE
- per_dispatch_multi_chains:UNAVAILABLE
- pipeline_hash:UNAVAILABLE
- recoverable_time_eligibility:UNKNOWN
- scheduled_state:UNAVAILABLE
- statistically_reliable_overhead:UNAVAILABLE
- token_identity_equivalence:UNAVAILABLE
- whole_request_coverage:UNAVAILABLE

Privacy notice: this export renders only allowlisted, digest-bound evidence. It contains no raw prompts, request bytes, environment values, credentials, addresses or arbitrary logs. Historical attestations are caller-supplied unauthenticated integrity-bound assertions and are never promoted to fact. No live model, recorder, network or debugging service is accessed; no raw HTML, scripts or links are emitted.

## 8. Traceability Legend

- `record_ref` = explicit mapping of rendered rows/marks back to exact `events` input bytes: `role`, `record_index`, `byte_offset`, `byte_length`.
- Grouped rows (tasks, GPU commands) list all constituent refs in input order.
- Historical attestations are separate lines and do not override canonical classification; 889 canonical remains INDETERMINATE mask 9.
- No time axis, no durations, no SCHEDULED, no occupancy claims.
