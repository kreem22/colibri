# Human-Readable Footage Review

Offline evidence rendering — not a new validation or performance verdict.

| Field | Value |
| --- | --- |
| Export identity | `6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98` |
| Profile | `c30e.cctv.export-profile/1` |
| Camera profile | `c30e.cctv.camera-profile/965-v1` |
| Subject | m5br1-889-on-metal |
| Canonical classification | INDETERMINATE (code 0) |
| Unqualified mask | 9 = IDENTITY\|RELATIONSHIP |
| Evaluated mask | 63 = IDENTITY\|SEQUENCE\|LOSS\|RELATIONSHIP\|CLOCK\|CONSERVATION |
| Interrupted mask | 0 = _none_ |
| Critical path: UNKNOWN
| Recoverable time: UNKNOWN
| Historical attestations | 6 (none override canonical) |

## 2. Evidence Bindings

| Role | Instance | Media type | Bytes | SHA-256 |
| --- | --- | --- | --- | --- |
| events | primary | application/octet-stream | 455168 | `34905ef249996d6dc4f1a2bb51782781e819ae6320c2a0225059ce334e45856f` |
| manifest | primary | application/octet-stream | 120 | `d98abf19308f00a249618bab9bec88cda864b5864b9d9a5a366e7020b4266300` |
| stats | primary | application/octet-stream | 160 | `268327e5fdfae8f1912a6ee3105038be5fc0f57661557047445b9aae9841bc0f` |
| scope | primary | application/octet-stream | 36 | `01367350b6b6b8a75c6199dcd23c16ac8d186f6c4afb9c519b431ec74c6d5249` |
| metadata | primary | application/json | 961 | `11a527b4a3e2cacf21888313e4b9da1c97c7ef7508225cf6f7a073a044040a77` |
| extraction | primary | application/json | 334 | `5553acb91e91a4f018e903c2d8fe3d2035d6eabcaaab92459dca6320f53ca4b5` |
| descriptor | primary | application/json | 11387 | `1be2f7d300eabc75c7e81813958cdc4d1ecd0cc8190dadd7b455aa5fa8527316` |
| bindings | primary | application/json | 3162 | `5624c55912a4b9207fd4f5224e834531a724dc9c36043037f6948f3692b064b5` |
| canonical_attestation | primary | application/json | 1379 | `1dfe67932897ce7417ddcdec003f604d276af76ad3c76a0fead6c91f61f4b76b` |
| historical_attestation | m5br1-r1-historical-v1 | application/json | 1372 | `e19359ed70b997c48d88c29b8f4d643d4eca75e41af3841da94f133ffebe4c9b` |
| historical_attestation | m5br1-r2-historical-v1 | application/json | 1372 | `c139d39e089b3e9cb794e25a222d93792ccdffd7b15a3cf154382168f5d401c5` |
| historical_attestation | m5br1-r3-historical-v1 | application/json | 1369 | `5ba255b717542c7ab868edf040b7faad7849845739a7d340b3fb012916b3bf22` |
| historical_attestation | m5br1-r4-historical-v1 | application/json | 1375 | `bdd3a8dcb2ffdec18a30121cd68d025579c5313756aad011ac19eda9ee1b5032` |
| historical_attestation | m5br1-r5-historical-v1 | application/json | 1375 | `bd7e6d0da1cbb3a1ceb8457ef5777774dff9f245b8e048a921c54e4c818062a8` |
| historical_attestation | m5br1-r6-historical-v1 | application/json | 1377 | `311df833119e980a63dc3c9d1ce5dea3ffb0a98c09ba6b36aa465939cf617a1c` |
| scope_context | e1-3902-scope-context-v1 | application/json | 468 | `e8ea3489090d2610a7bae698859f71dd30a0bafa7ae729aec154f59eb88d30e5` |

Layout descriptor ID: `arm64-darwin-c30e-cctv-v1-logical/1`

## 3. Interpretation and Provenance

Canonical attestation instance: `m5br2-f01-positive-canonical-v1`
Canonical authority: `caller_supplied_unauthenticated`
Canonical classification: INDETERMINATE (code 0)
Findings written: 332
Findings total: UNKNOWN (not printed by driver)
Findings truncated: UNKNOWN (not printed by driver)
Findings detail available: no
Implemented dimensions valid: no
Completeness established: no
Analysis eligibility: UNKNOWN
Source artifact: positive.log (sha256 `ea2598cb35719c163bfc7f814d1fb20a51d868b64961a742a6122ffdcfd80754`)

Historical attestations (must not override canonical):

No historical attestation overrides the canonical result; every historical item carries does_not_override_canonical: true.

- `m5br1-r1-historical-v1` — classification INDETERMINATE (code 0), findings_written 2048, authority `caller_supplied_unauthenticated`, does_not_override_canonical: true
- `m5br1-r2-historical-v1` — classification INDETERMINATE (code 0), findings_written 2048, authority `caller_supplied_unauthenticated`, does_not_override_canonical: true
- `m5br1-r3-historical-v1` — classification INDETERMINATE (code 0), findings_written 815, authority `caller_supplied_unauthenticated`, does_not_override_canonical: true
- `m5br1-r4-historical-v1` — classification INVALID (code 3), findings_written 811, authority `caller_supplied_unauthenticated`, does_not_override_canonical: true
- `m5br1-r5-historical-v1` — classification INVALID (code 3), findings_written 349, authority `caller_supplied_unauthenticated`, does_not_override_canonical: true
- `m5br1-r6-historical-v1` — classification COMPLETE_FOR_PROFILE (code 2), findings_written 329, authority `caller_supplied_unauthenticated`, does_not_override_canonical: true

## 4. Scope, Coverage, and Boundedness

### 4.1 Entire model request
Status: UNAVAILABLE
Reason: complete_camera_coverage_not_established
Supplied external caller context: whole_request_gpu_commands 3902, prefill_gpu_commands 3278, decode_gpu_commands 624, camera_admitted_gpu_commands 32 — separate supplied assertion, not camera-derived coverage

### 4.2 Eligible forward scope
Status: DECLARED_SUBSET
Declared forward limit: 2
Selected forward count: 2
Selected forward IDs: 2, 141
Intentional exclusions: 31

### 4.3 Camera-admitted command scope
Status: DECLARED_BOUNDED_SUBSET
Cap per forward: 16
Commands admitted: 32

### 4.4 Observed records
Supplied/rendered/events: 889 / 889 / 889
TASK records: 729 | GPU records: 160
Distinct task-family IDs: 243 | Distinct GPU command task IDs: 32 | Union task IDs: 275
GPU commands: 32 (GEMV 29 / MULTI 3)
Task records with parent: 726

### 4.5 Successfully settled commands
Observed consumed: 32 | discarded: 0 | error: 0 | refused: 0

### 4.6 Outside-admission and missing/lost evidence
Operations outside admission: UNOBSERVED — outside_admitted_camera_scope_not_recorded
Missing/lost admitted evidence: NOT_ESTABLISHED_BY_EXPORTER

## 5. Task/Envelope and Relationship Summary

Tasks (presentation groupings, source-derived): 243
Observed task state counts (per task grouping, source-derived):
- BEGIN: 243
- COMPLETED: 243
- CREATED: 1
- END: 242

Parent containment records: 726 — containment is not dependency; no transitive closure is implied.
Logical envelopes are not CPU occupancy.
Dependency edges (observed): 0

## 6. GPU Lifecycle (observed stages only — no time axis, no durations)

| Command key | Task ID | Forward | Device | Queue | Command | Encoder | Dispatch | Labels | Observed states | Refs |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `f2-t10-d1-q1-c3` | 10 | 2 | 1 | 1 | 3 | 3 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 18, 19, 20, 21, 26 |
| `f2-t11-d1-q1-c4` | 11 | 2 | 1 | 1 | 4 | 4 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 22, 23, 24, 25, 27 |
| `f2-t12-d1-q1-c5` | 12 | 2 | 1 | 1 | 5 | 5 | 1 | iq2_xxs_multi | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 28, 29, 30, 31, 32 |
| `f2-t13-d1-q1-c6` | 13 | 2 | 1 | 1 | 6 | 6 | 1 | iq2_xxs_multi | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 33, 34, 35, 36, 37 |
| `f2-t14-d1-q1-c7` | 14 | 2 | 1 | 1 | 7 | 7 | 1 | iq2_xxs_multi | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 38, 39, 40, 41, 42 |
| `f2-t15-d1-q1-c8` | 15 | 2 | 1 | 1 | 8 | 8 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 43, 44, 45, 46, 51 |
| `f2-t16-d1-q1-c9` | 16 | 2 | 1 | 1 | 9 | 9 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 47, 48, 49, 50, 52 |
| `f2-t17-d1-q1-c10` | 17 | 2 | 1 | 1 | 10 | 10 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 53, 54, 55, 56, 61 |
| `f2-t18-d1-q1-c11` | 18 | 2 | 1 | 1 | 11 | 11 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 57, 58, 59, 60, 62 |
| `f2-t19-d1-q1-c12` | 19 | 2 | 1 | 1 | 12 | 12 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 63, 64, 65, 66, 71 |
| `f2-t20-d1-q1-c13` | 20 | 2 | 1 | 1 | 13 | 13 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 67, 68, 69, 70, 72 |
| `f2-t21-d1-q1-c14` | 21 | 2 | 1 | 1 | 14 | 14 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 73, 74, 75, 76, 81 |
| `f2-t22-d1-q1-c15` | 22 | 2 | 1 | 1 | 15 | 15 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 77, 78, 79, 80, 82 |
| `f2-t23-d1-q1-c16` | 23 | 2 | 1 | 1 | 16 | 16 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 83, 84, 85, 86, 87 |
| `f2-t8-d1-q1-c1` | 8 | 2 | 1 | 1 | 1 | 1 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 8, 9, 10, 11, 16 |
| `f2-t9-d1-q1-c2` | 9 | 2 | 1 | 1 | 2 | 2 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 12, 13, 14, 15, 17 |
| `f141-t146-d1-q1-c17` | 146 | 141 | 1 | 1 | 17 | 17 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 451, 452, 453, 454, 459 |
| `f141-t147-d1-q1-c18` | 147 | 141 | 1 | 1 | 18 | 18 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 455, 456, 457, 458, 460 |
| `f141-t148-d1-q1-c19` | 148 | 141 | 1 | 1 | 19 | 19 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 461, 462, 463, 464, 469 |
| `f141-t149-d1-q1-c20` | 149 | 141 | 1 | 1 | 20 | 20 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 465, 466, 467, 468, 470 |
| `f141-t150-d1-q1-c21` | 150 | 141 | 1 | 1 | 21 | 21 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 471, 472, 473, 474, 479 |
| `f141-t151-d1-q1-c22` | 151 | 141 | 1 | 1 | 22 | 22 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 475, 476, 477, 478, 480 |
| `f141-t152-d1-q1-c23` | 152 | 141 | 1 | 1 | 23 | 23 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 481, 482, 483, 484, 489 |
| `f141-t153-d1-q1-c24` | 153 | 141 | 1 | 1 | 24 | 24 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 485, 486, 487, 488, 490 |
| `f141-t154-d1-q1-c25` | 154 | 141 | 1 | 1 | 25 | 25 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 491, 492, 493, 494, 499 |
| `f141-t155-d1-q1-c26` | 155 | 141 | 1 | 1 | 26 | 26 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 495, 496, 497, 498, 500 |
| `f141-t156-d1-q1-c27` | 156 | 141 | 1 | 1 | 27 | 27 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 501, 502, 503, 504, 509 |
| `f141-t157-d1-q1-c28` | 157 | 141 | 1 | 1 | 28 | 28 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 505, 506, 507, 508, 510 |
| `f141-t158-d1-q1-c29` | 158 | 141 | 1 | 1 | 29 | 29 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 511, 512, 513, 514, 519 |
| `f141-t159-d1-q1-c30` | 159 | 141 | 1 | 1 | 30 | 30 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 515, 516, 517, 518, 520 |
| `f141-t160-d1-q1-c31` | 160 | 141 | 1 | 1 | 31 | 31 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 521, 522, 523, 524, 529 |
| `f141-t161-d1-q1-c32` | 161 | 141 | 1 | 1 | 32 | 32 | 1 | iq2_xxs_gemv | ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED | 525, 526, 527, 528, 530 |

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
