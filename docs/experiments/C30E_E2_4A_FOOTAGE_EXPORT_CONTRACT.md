# C30e E2.4A — Deterministic, Evidence-Preserving Footage Export and Interpretation Contract

**Status: PROPOSED ARCHITECTURE ONLY — STOP FOR INDEPENDENT REVIEW.**
This document defines the E2.4 offline export and interpretation architecture.
It implements nothing: no exporter, decoder, schema, validator, recorder,
capture adapter, qualification tool, production source, or historical evidence
is modified or added by E2.4A. No model launch, Metal execution, optimization,
C31 work, or self-acceptance is authorized or performed.

**Branch / baseline:** `feature-C30E-CCTV` at
`0d916df1fdf9912cd6bdfd71dcae90344d0b7164`; local HEAD, tracking reference and
actual remote `fork/feature-C30E-CCTV` were verified equal before this change.

**Normative words:** MUST, MUST NOT, REQUIRED, SHOULD and MAY are requirements
on the future E2.4B/C/D implementation and its independent qualification.

**Assignment mapping:** this is the E2.4A deliverable required before any E2.4
implementation: source-grounded findings, capability inventory, architecture,
evidence semantics, output field contracts, resource and privacy policies,
retained-evidence examples, qualification matrix, E2.4B/C/D decomposition, and
open decisions/blockers.

---

## 1. Purpose, authority and non-goals

The exporter is an **offline, deterministic, read-only interpretation and
rendering tool**. It consumes an explicitly supplied, immutable bundle of
accepted CCTV evidence plus explicit interpretation inputs and produces four
complementary outputs derived from one common in-memory model:

- **A** — canonical machine-readable structured data (canonical JSON);
- **B** — human-readable Markdown review document;
- **C** — deterministic order/lifecycle visualization with explicit no-fake-time
  semantics, using a justified non-timeline alternative when qualified time is
  absent (and a strictly gated Chrome Trace Event Format mode if a future
  qualified-time profile is authorized);
- **D** — computational task / relationship / execution ledger (canonical
  JSON Lines);

All four outputs MUST be byte-reproducible from the same immutable inputs and
MUST trace every rendered record back to an exact input role, byte offset and
source record index through the common `record_ref` contract defined in §7.

### 1.1 Authority boundary

The accepted recorder defines what was recorded. The frozen offline validator
defines what the supplied evidence does or does not establish for a declared
profile. The exporter **is not a second validator**, does not recompute
classification, does not override findings, and does not depend on the live
recorder, a running model, LLDB, a debugger, process memory, a network, a
credential, or a cloud service. It reads only the explicit, allowlisted files
named by the caller.

Authority order for every exported assertion is:

1. **Immutable source bytes and explicit schema/layout descriptor** — only
   structurally decoded values, never native C layout assumptions.
2. **Explicitly supplied, digest-bound validator attestation with a named
   role** — the sole source of classification, unqualified dimensions,
   completeness, accounting outcomes and validator findings/limitations.
3. **Explicitly supplied scoped caller inputs** (scope context, clock
   qualification policy, etc.) — marked as caller assertion, never
   authenticated observation and never silently promoted to fact.
4. **Exporter presentation derivations** — deterministic grouping, counting of
   rendered records, labels and ordering; explicitly marked `source_derived`
   and never a completeness, validity, temporal or performance claim.

The exporter MUST fail closed when authority is absent or contradictory. A
missing canonical validator attestation MUST NOT default to
`COMPLETE_FOR_PROFILE`; in strict export profile v1 it is a hard refusal with
no published outputs. A missing or unknown field is exported as `null` with an
explicit availability reason, never guessed and never represented as zero.

### 1.2 Explicit non-goals

E2.4A, and this architecture, do not authorize or implement: production
instrumentation; recorder/validator/schema/capture adapter changes; new event
families; validation or re-validation; clock calibration or GPU/host time
conversion; Perfetto/Chrome trace protobuf output as a new evidence format;
live inspection or authenticated services; model launches; Metal execution;
optimization; critical-path or recoverable-time analysis; C31 work; or
self-acceptance of any stage. E2.4B/C/D are separately authorized follow-ups.

---

## 2. Source-grounded architectural findings

These findings are grounded in the accepted headers, implementation, local
layout probe, extraction driver, retained evidence and accepted records read
during reconnaissance. They constrain the design rather than describe new work.

| ID | Finding and source basis | Consequence for E2.4 |
|---|---|---|
| F1 | `c/c30e_cctv_observer.h` defines `c30e-cctv/v1` (schema version 1), nine event families, fixed payload structs, enum domains, saturating 8-bit header `drop_epoch`, exact 20-counter `c30e_cctv_stats`, and `c30e_cctv_run_manifest`. The header explicitly lists Perfetto/protobuf conversion, clock calibration/Metal time conversion, privacy filtering and trace validation as deferred. | E2.4 must be an additive offline layer. There is no existing structured export contract, public privacy filter, trace validator or E2.4 implementation to reuse. |
| F2 | Retained M5BR1 evidence is **raw host-ABI logical copies** (`events.bin`, `manifest.bin`, `stats.bin`, `scope.bin`) plus scalar `metadata.json` and LLDB-produced `layout.json` (`m5b_lldb.py`, `m5b_layout.c`). Local arm64 facts are: event 512, manifest 120, stats 160, evidence 496, scope 36 bytes; family record sizes observed 216 (TASK) and 328 (GPU). C struct offsets/padding are not a portable wire format, and `layout.json` gives offsets/sizes only, not a typed portable descriptor. | The exporter MUST require an explicit versioned schema/layout descriptor with endianness, offsets, widths, signedness and sizes, reject mismatches, and MUST NOT call host `sizeof`/native struct casts or assume local ABI portability. Raw extraction blobs are not self-describing standards. |
| F3 | `c/c30e_cctv_capture.c` emits GPU records only at explicit host-observed lifecycle boundaries. Only the current stage's host field is populated; every other stage field is zero. `pipeline_hash`, `host_scheduled_ns`, `gpu_start_ns`, `gpu_end_ns`, `gpu_time_valid` and `clock_error_ns` are explicitly set to unavailable values; no `SCHEDULED` state is emitted. `covered_units` is command geometry, not utilization. | Zero GPU timing/clock-error fields MUST be rendered as unavailable, never as zero durations or calibrated clock error. No SCHEDULED, device interval, device-clock timestamp, pipeline hash, utilization or useful-work claim may be synthesized. |
| F4 | The event header `timestamp_ns` is the recorder reservation timestamp, not the operation's start/time. The validator emits `RESERVATION_TIME_NOT_OPERATION`; M5BR1 event 8 illustrates a reservation timestamp (`686161173101000`) falling after its `host_encode_ns` (`686161122237000`) and before its `host_completed_ns` (`686161173098000`). TASK `elapsed_ns` is an envelope field (e.g. M5BR1 event 6, task 6, `7784000` ns), and `scheduled_cpu_ns` is absent/zero in this footage. | No timestamp ordering may be substituted for operation ordering; no logical envelope may be called exclusive occupancy; no additive overlapping durations; no GPU submission-to-completion span may be called GPU execution time. |
| F5 | `c/c30e_cctv_validator.h` contract v7 / profile v6 / provenance v6 defines classifications `INDETERMINATE=0`, `DESCRIPTIVE_INCOMPLETE=1`, `COMPLETE_FOR_PROFILE=2`, `INVALID=3` with precedence `INVALID > DESCRIPTIVE_INCOMPLETE > INDETERMINATE > COMPLETE_FOR_PROFILE`; six dimensions (bits 1,2,4,8,16,32), `analysis_eligibility=UNKNOWN` always, maxima 65,536 events/expectations/tasks/relationships, 8,192 retained findings, 64 MiB scratch and 256-byte text. | Exporter reads classification and dimensions from the supplied attestation verbatim, never derives them. Eligibility stays `UNKNOWN`. Limits inform exporter input bounds, not a new validation rule. |
| F6 | `c30e_cctv_capture.h` binds the accepted profile: 805 CPU + 160 GPU = 965 planned events, 1,024 physical/1,023 usable ring slots, 16 GPU commands per eligible forward, at most 2 eligible forwards, single producer, reserved terminal capacity and 64 MiB aggregate capture ceiling. Capture `scope.bin` is bounded external metadata; closure is not an event family. | Exporter MUST NOT weaken or silently reinterpret these limits, must not require a new schema field to express closure, and must preserve `scope.bin` facts as metadata. Exporter limits do not replace or raise them. |
| F7 | M5BR1 retained footage has 889 events (729 TASK + 160 GPU), 243 unique task IDs, 40 layers, forwards 2 and 141, 32 admitted commands (29 GEMV, 3 MULTI), every command showing host stages `(1,2,4,5,6)` = ENCODE, COMMIT, COMPLETED, PUBLISHED, CONSUMED. E1 whole-request accounting for the same ON request records 3,902 actual GPU commands (3,278 prefill + 624 decode). The camera admitted 32, bounded by 16 per forward. | Export must show bounded observation clearly: 889 camera records and 32 admitted commands are not whole-request coverage, not all 3,902 operations, and not proof about unadmitted operations. |
| F8 | The independent 17-event model-free fixture (12 TASK + 5 GPU; tasks 3,4,5,6 plus GPU task 7; one forward 2; one five-stage command; parents 4→3, 5→4, 6→5) is byte-identical across extracted/fixture blobs and validates `COMPLETE_FOR_PROFILE`, 63 dimensions, zero unqualified, 19 findings. | This qualifies the fixture/profile path only. Export must keep its `COMPLETE_FOR_PROFILE` distinct from the 889-event production footage and must never use it to upgrade 889 classification. |
| F9 | M5BR1's historical immutable validator iterations are preserved: r1/r2 INVALID unqualified 63 findings 2,048; r3 INVALID unqualified 9 findings 815; r4/r5 INDETERMINATE unqualified 1 findings 811/349; r6 COMPLETE_FOR_PROFILE unqualified 0 findings 329 (`validator-r1..r6.log`; `validator-final.log` is byte-identical to r6). M5BR2 F01 then established that exact route-dependent GEMV/MULTI order/facts are not independently predicted; with independence assertions cleared, the canonical corrected 889 result is `f01/positive.log`: `VALIDATOR mode=positive api=OK class=INDETERMINATE dims=63 unqualified=9 implemented_valid=0 complete=0 findings=332`. Mask 9 is `IDENTITY|RELATIONSHIP`; r6 MUST NOT supersede this. | Attestation inputs MUST carry explicit roles. Exactly one canonical role supplies displayed classification. All M5BR1 r1–r6 are historical/superseded for the 889 plan; r6 cannot upgrade the corrected INDETERMINATE result. Historical logs remain preserved and visible, never deleted or rewritten. |
| F10 | M5BR2 F01 negative controls detect missing event, wrong task, wrong parent, wrong order and incomplete settlement; F02 passed 12 protocol controls; matched OFF/ON launches produced identical output bytes `0a0a3c7468696e6b3e` and identical E1 accounting (78 ranges / 5,399,347,200 bytes), but token identities, full numerical/KV/recurrent-state equivalence and statistically reliable overhead remain unavailable. | Export examples must not claim equivalence, overhead, speedup or recoverable time. Optional supplied scope context is display-only context and cannot change camera classification. |
| F11 | The retained evidence directory contains many non-CCTV artifacts (`prompt.txt`, `request.bin`, environment files, protocol logs, raw stderr, binaries, model outputs). `m5b_lldb.py` verified pointer-free logical extraction (`pointer_containing_structures_exported=false`, `process_addresses_exported=false`, zero inferior calls/writes), while the broader directory is not an export allowlist. | Input must be an explicit role allowlist with no recursive directory ingestion. Prompts, generated content, request bytes, environment/credentials, model weights/activations, logs and arbitrary labels must never be read or exported. |
| F12 | `c/tests/verify_c30e_cctv_m5br1.py` is a historical 17-event reconciliation/campaign check using host little-endian `=I`/`=Q` and fixed local layout assumptions; it has missing/truncated/malformed controls but is not a general exporter, renderer, privacy filter or trace tool. | E2.4 may reference its audited facts but MUST NOT extend or overload that historical verifier as the exporter; new bounded tooling belongs in a separately authorized E2.4 location with additive tests. |

---

## 3. Existing capability inventory and gaps

| Capability | Exists today | Reusable for E2.4 | Missing / to be added in E2.4B–D |
|---|---|---|---|
| Recorder schema/events | `c30e_cctv_observer.[ch]`, schema `c30e-cctv/v1` | Yes, immutable authority | No new schema; explicit layout descriptors and typed decoder |
| Capture scope / GPU metadata | `c30e_cctv_capture.h` (`scope.bin`, GPU scope fields) | Yes, as allowlisted metadata | Scope context/coverage model and badge rendering |
| Offline validator | `c30e_cctv_validator.[ch]` v7/v6/v6 | Yes, sole classification authority | Structured attestation contract; no validator duplication |
| Extraction output | Safe pointer-free logical blobs + `metadata.json`/`layout.json` from M5BR1 | Yes, as input bytes | Explicit portable descriptor, digest binding, strict decoder |
| Historical verifier | `c/tests/verify_c30e_cctv_m5br1.py` | Facts and regression control reference only | General exporter CLI, A/B/C/D renderers, atomic publisher |
| Privacy filter | Explicitly deferred in observer header | No | Allowlist, role binding, strict text policy, escaping |
| Perfetto/Chrome trace | Explicitly deferred; no implementation | No | Qualified-time mode gate and default no-time SVG visualization |
| Trace validation | Explicitly deferred | No | Structural/determinism/negative-control qualification, not semantic validation |
| Deterministic retained fixtures | M5A 17-event fixture, M5BR1 889-event footage, M5BR2 controls | Yes, committed evidence bases | E2.4 fixtures/controls and acceptance gates in §10 |
| Ledger/task-report renderer | None dedicated | No | Canonical A/D model and Markdown/SVG renderers |
| Implementation language/test harness | Python 3 stdlib already used by `verify_c30e_cctv_m5br1.py`, LLDB/M5BR drivers; C fixtures exist | Tooling convention and test models | Python 3 stdlib-only exporter (justified in §8.1), no new dependencies |

No dedicated E2.4 exporter, privacy filter, Perfetto conversion, trace validator,
canonical JSON schema, Markdown review renderer, task/command ledger, or
atomic output publisher exists at baseline. E2.4A adds only this contract.

---

## 4. Proposed architecture and invariants

### 4.1 Processing pipeline (offline only)

```
explicit CLI role=path inputs + explicit profile/options
        │
        ▼
[1] Input resolver & allowlist gate
    - explicit roles only; no directory walk; regular files; size caps
    - hash/byte-length every accepted input; reject duplicates/unknown roles
        │
        ▼
[2] Authority binding gate
    - exactly one canonical validator attestation; verify subject digests/run
    - historical attestations separately bound, never override canonical
    - optional caller inputs validated against strict schemas
    - missing/conflicting authority => fail closed, no output
        │
        ▼
[3] Structural decoder (schema/layout descriptor)
    - bounds-checked fixed-width scalar decode; explicit endianness/offsets
    - verify schema/version/family/size, record count × record length
    - no semantic re-validation; decode enums as raw code + known name/UNKNOWN
    - reject malformed/hostile/privacy-forbidden content
        │
        ▼
[4] Single common interpretation model (immutable)
    - normalized headers/payloads with record_ref and evidence classes
    - manifest/stats/scope/metadata projections
    - canonical attestation + historical attestation projection
    - coverage layers and fixed limitation statements
    - renderer-independent derived views (counts/groupings marked source_derived)
        │
        ├──────────────┬──────────────┬──────────────┐
        ▼              ▼              ▼              ▼
   A canonical JSON   B Markdown     C SVG (default)  D JSONL ledger
   renderer           renderer       / gated trace    renderer
        └──────────────┴──────────────┴──────────────┘
        │
        ▼
[5] Staging writer + deterministic checks + atomic publication
    - fixed output filenames, UTF-8/LF, no generated timestamps
    - enforce per-file/total byte caps; fail-closed removes staging
    - publish complete directory only by atomic rename
```

No stage may access the network, environment secrets, process memory, a live
recorder, model state, LLDB, or files outside the explicit role arguments.

### 4.2 Binding invariants

1. **One immutable model, four views.** A/B/C/D MUST be rendered from the same
   decoded model and same canonical attestation binding; no renderer may
   re-read unapproved files or compute an independent classification.
2. **No semantic authority addition.** The exporter never emits
   `COMPLETE_FOR_PROFILE` unless the canonical attestation explicitly supplies
   it; never flips a dimension/classification; never suppresses an INVALID or
   INDETERMINATE result; never infers `findings_truncated=0` from absent fields.
3. **No fabricated timing or state.** No `SCHEDULED` GPU state, device clock,
   GPU interval, clock error, idle period, critical path, recoverable time,
   exclusive occupancy, additive concurrency or causal order is generated.
4. **No silent omission of limits.** All unavailable dimensions, provenance
   limitations, historical supersession and bounded-coverage notices from §6
   MUST appear in A/B/C/D (in machine fields and human text where applicable).
5. **Lossless identity and integers.** All 64-bit signed/unsigned values are
   decimal strings in JSON/JSONL; all rendered records carry exact `record_ref`s;
   no hash is used as a substitute for identity and no JS-safe-range assumption
   is made.
6. **Fail closed and publish atomically.** Any structural, authority, privacy,
   limit, render or I/O error leaves no published output directory and no
   partial files at the target path.
7. **Profile preservation.** The 965-event plan, 16-command/forward cap,
   2-forward limit, single-producer invariant and 64 MiB capture ceiling remain
   untouched and are displayed as declared input-profile facts, not widened by
   export options.

---

## 5. Input contract

### 5.1 Input role allowlist

All inputs are explicit regular files named by role. Recursive directory
ingestion, globbing, symlink-following into unexpected targets and hidden
auto-discovery are forbidden. Duplicate roles, unknown roles, files exceeding
caps, or files whose digest/binding disagrees with the canonical attestation
fail closed.

| Role | Required in profile `c30e.cctv.export-profile/1` | Exact content allowed | Notes |
|---|---|---|---|
| `events` | Yes | `events.bin`: sequence of fixed-size schema records from safe logical extraction | Max 65,536 records and 33,554,432 bytes; exact multiple of descriptor `event_record_size`; must be non-empty only if attestation accounts for empty trace |
| `manifest` | Yes | `manifest.bin` decoded by descriptor (`c30e_cctv_run_manifest`) | Exact 120-byte accepted schema-v1 layout or descriptor-declared equivalent; schema/version/run binding checked |
| `stats` | Yes | `stats.bin` decoded by descriptor (`c30e_cctv_stats`) | All 20 counters preserved verbatim; no exporter equation pass/fail |
| `scope` | Yes for profile v1 | `scope.bin` decoded by descriptor (`c30e_cctv_capture_scope`) | Bounded capture scope metadata; closure facts preserved; no invented closure event |
| `extraction_metadata` | Yes for profile v1 | Strict allowlist projection of extracted `metadata.json` fields: format literal, event_count, events_size, quality_status, events_drained, emission_attempts, emission_refusals, aggregate_allocation_bound, recorder_allocation_limit, recorder_allocated_bytes, sink_allocation_bytes, context_allocation_bytes, evidence_allocation_bytes, collect_calls, cleanup_error_mask, request_sequence, forward_id, task_id, final_snapshot_available, abandoned, emission_loss, collection_failure, sink_overflow, discarded_events, cleanup_failed, capture_id_hex, snapshot_run_id_hex, inferior_calls, inferior_writes, pointer_containing_structures_exported, process_addresses_exported | Unknown/extra keys rejected in strict v1; free-text `boundary`/paths not copied; booleans must be literal `false`; counts must agree with decoded bytes/count where defined (structural cross-check only) |
| `layout_descriptor` | Yes | Versioned JSON descriptor: schema id/version, endianness, fixed widths, record sizes, field offsets/types/signedness, enum domains, padding markers, supported profile constraints | Must be one of the reviewed frozen descriptors (§5.5); native struct introspection is forbidden |
| `canonical_attestation` | Yes | Strict JSON `c30e.cctv.validator-attestation/1` with `role="canonical"` | Sole source of classification; digest/run-bound to subject files |
| `historical_attestation` | No (zero or more) | Same schema with `role="historical"` (including preserved superseded iterations) | Listed separately; MUST NOT affect canonical classification |
| `scope_context` | No | Strict JSON `c30e.cctv.scope-context/1`: numeric whole-request/E1 counts, request arm labels, source artifact digest, explicit caller assertion marker | Optional display-only context; cannot alter classification or create temporal/coverage claims |
| `clock_qualification` | No | Strict JSON `c30e.cctv.clock-qualification/1`: explicit clock scope/domain/policy assertion and source digest | Required only to enable a future qualified-time C trace mode; absent => default SVG ordinal mode; never authenticated by exporter |

**Explicitly forbidden inputs (MUST NOT be opened or read):** `prompt.txt`,
generated output bytes, `request.bin`, `environment.json`, credentials,
tokens, keys, protocol `.raw`/`.jsonl`, `protocol.log`, stdout/stderr logs,
executable/binary files, model weights/GGUF/tokenizer files, activations, KV
or recurrent state, raw process memory dumps, pointer-containing evidence
structs, LLDB logs/commands, arbitrary Markdown/HTML, and unknown roles.
`validator-r*.log`/`positive.log` are referenced inside an attestation JSON via
logical source-artifact digest/length; the exporter does not ingest them as
free-text roles in strict v1.

### 5.2 Input binding and output identity

The input resolver computes SHA-256 and exact byte length for each supplied
file. Outputs include an ordered `inputs` list of
`{role, media_type, byte_length, sha256}` (for repeated historical roles, a
bounded stable `instance` label such as `iter-sec-r1-v1`; no host paths).
`export_id` is deterministic:
`sha256` over canonical UTF-8 JSON of `{schema, profile, ordered_inputs,
exporter_contract_version}` with sorted keys and separators `(",",":")`.
It is an integrity identifier, not an authentication signature or source
authorship proof. Output MUST NOT contain current time, hostname, username,
absolute source path, temporary path, process ID, locale data or random IDs.

### 5.3 Validator attestation contract

The canonical attestation is a caller-supplied assertion bound to exact
subject bytes. It does not authenticate the validator run or caller, and
outputs MUST preserve `unauthenticated_caller_assertion` as a limit.

```json
{
  "schema": "c30e.cctv.validator-attestation/1",
  "role": "canonical",
  "instance": "m5br2-f01-positive",
  "validator": {
    "implementation": "c30e-cctv-validator",
    "contract_version": 7,
    "profile_version": 6,
    "provenance_version": 6
  },
  "subject": {
    "run_id_hex": "e85399eacdd840f6b0545c81f7274c25",
    "events_sha256": "34905ef249996d6dc4f1a2bb51782781e819ae6320c2a0225059ce334e45856f",
    "manifest_sha256": "d98abf19308f00a249618bab9bec88cda864b5864b9d9a5a366e7020b4266300",
    "stats_sha256": "268327e5fdfae8f1912a6ee3105038be5fc0f57661557047445b9aae9841bc0f",
    "scope_sha256": "01367350b6b6b8a75c6199dcd23c16ac8d186f6c4afb9c519b431ec74c6d5249"
  },
  "source_artifact": {
    "logical_name": "f01/positive.log",
    "byte_length": 34600,
    "sha256": "ea2598cb35719c163bfc7f814d1fb20a51d868b64961a742a6122ffdcfd80754"
  },
  "result": {
    "api_status": "OK",
    "classification": "INDETERMINATE",
    "classification_code": 0,
    "dimensions_evaluated": 63,
    "dimensions_interrupted": 0,
    "unqualified_dimensions": 9,
    "implemented_dimensions_valid": false,
    "analysis_eligibility": "UNKNOWN",
    "completeness_established": false,
    "independent_corroboration": false,
    "findings_total": 332,
    "findings_written": null,
    "findings_truncated": null
  },
  "provenance_assertions": {
    "expectations_independent": false,
    "relationship_expectations_independent": false,
    "task_existence_independent": false
  },
  "limitations": ["unauthenticated_caller_assertion", "provenance_weak_expectations"]
}
```

Rules:

- `result.classification` and all numeric/boolean fields are copied verbatim,
  typed and range-checked only for schema validity. `null` means not supplied/
  unknown and MUST NOT be converted to zero/false or inferred from log text.
- `findings_written`/`findings_truncated` are `null` for retained logs that do
  not record them; output explicitly marks truncation unknown. The exporter
  does not infer either from `findings_total` or line counts.
- Attestation must declare `contract_version=7/profile_version=6/
  provenance_version=6` for the accepted validator v7/v6/v6; other versions
  are rejected unless a future explicit profile supports them.
- `subject` digests/run_id MUST equal supplied decoded bytes/manifest run_id.
  Mismatch is `ATTESTATION_SUBJECT_MISMATCH`; all outputs fail. This prevents
  attaching the 17-event COMPLETE attestation to 889-event evidence or vice
  versa.
- Exactly one canonical attestation is allowed. Zero =>
  `CANONICAL_ATTESTATION_MISSING`; more than one => `CONFLICTING_CANONICAL_
  ATTESTATION`. Both fail closed. Historical attestations are keyed by unique
  `instance`, listed in A/B/D as `historical_superseded` with explicit
  `does_not_override_canonical: true`; duplicate instances or malformed
  historical entries fail.
- `classification` must be one of the four accepted names/codes with matching
  code; unknown code/value is rejected. `analysis_eligibility` must be
  `UNKNOWN` for this contract; anything else is rejected (no exporter-created
  eligibility).
- `result` is bound to one declared run only. Multi-run evidence is split
  outside the exporter; mixed run IDs fail structural binding.

### 5.4 Historical binding example (mandatory preservation)

For the retained 889-event M5BR1 evidence, canonical attestation MUST be the
M5BR2 corrected F01 result (source artifact digest
`ea2598cb35719c163bfc7f814d1fb20a51d868b64961a742a6122ffdcfd80754`):
`INDETERMINATE`, `dims=63`, `unqualified=9` (IDENTITY|RELATIONSHIP),
`implemented_valid=false`, `complete=false`, `findings_total=332`.

All six M5BR1 iterations (`validator-r1.log` to `validator-r6.log`, with
`validator-final.log` identical to r6) are supplied as historical attestations
with roles `historical_superseded` (or `historical_observation` for earlier
valid iterations, never canonical). Their preserved digests/classifications
are listed in Appendix A and outputs. Specifically, r6's historical
`COMPLETE_FOR_PROFILE` MUST appear only as a superseded historical entry with a
visible note that the corrected M5BR2 provenance analysis supersedes it for the
same 889-event plan. No renderer may select r6 as canonical by recency,
"final" filename, or more favorable class.

For the independent 17-event model-free fixture, a **separate** export bundle
may use canonical attestation bound to that fixture bytes/run
`9320fd41db0a486f83a4ab138e1016b7` with source
`f01/model-free-fixture.log` (`COMPLETE_FOR_PROFILE`, dims 63, unqualified 0,
findings 19). That result applies only to the declared fixture profile and
remains independent; it must never be merged into the 889 bundle.

### 5.5 Layout descriptor and ABI/portability contract

The exporter has no built-in native C struct layout. A reviewed JSON
`c30e.cctv.schema-layout/1` descriptor declares at least:

- `descriptor_id` and `descriptor_sha256` (self-digest over canonical JSON);
- `schema_version=1`, `schema_string="c30e-cctv/v1"`, `endianness="little"`
  (explicit; big-endian descriptors require a separate reviewed descriptor);
- `manifest`, `stats`, `scope`, `header` and per-family payload sizes;
- ordered field table `{name, offset, type, width_bytes, signed, enum_domain,
  availability_rule}` for every exported field;
- padding ranges (opaque, never decoded or exported) and exact record sizes
  for enumerated families 1–9; unsupported family in input may be decoded as
  opaque header-only only if descriptor permits raw preservation, otherwise
  strict v1 fails on unknown family because no payload meaning can be asserted;
- declared input-profile constraints for the accepted bounded-camera profile
  (at most 2 forwards, 16 commands/forward, 1 producer, planned bound 965)
  used only as display facts/structural checks, never as a widened limit.

Accepted descriptor v1 for the retained M5BR1 extraction is explicitly named
`arm64-darwin-c30e-cctv-v1-logical/1` and binds:
event record size 512 with TASK size 216/GPU size 328; manifest 120; stats 160;
scope 36; extraction format `c30e-m5br1-logical-evidence-v1`; header fields
`schema_version@0`, `event_family@4`, `event_size@8`, `timestamp_ns@16`,
`clock_domain@24`, `observation_grade@25`, `validity_flags@26`, `drop_epoch@27`,
`run_id@28[16]`, `request_id@44[16]`, `forward_id@60`, `layer@64`, `phase@68`,
`task_id@72`, `parent_task_id@80`, `producer_id@88`,
`producer_sequence@92`; TASK payload fields per source header at offsets
96/104/112/120/128/136/140/144/152[64]; GPU payload offsets
96/104/112/120/128/136/144[64]/208/216/228/240/248/256/264/272/280/288/296/
304/312/320; and validated guard fields at offsets 0/4/8 of every record.

If a supplied `layout.json` evidence file is present as optional metadata, its
declared sizes/offsets are compared to the descriptor and rejected on
mismatch; it is not trusted as the descriptor itself because it lacks typed
field semantics, endianness and padding rules. Decoding uses bounded slicing
by declared offset/width and explicit byte order, never `struct.unpack` with
native `@`/`=` layout, C casts, pointer arithmetic or uninitialized padding.
Any descriptor/version/endianness/record-size/field-range mismatch fails closed
(`LAYOUT_DESCRIPTOR_UNSUPPORTED`, `RECORD_SIZE_MISMATCH`,
`STRUCTURAL_MALFORMED`). Pointer-typed or address-like descriptor fields are
inherently forbidden; no input role supplies raw addresses.

### 5.6 Structural decoding rules

Every event record is checked for: exact remaining bytes, fixed `event_size`
matching descriptor family size, declared `schema_version=1`, enumerated
`event_family`, bounded header fields, decode within descriptor ranges, NUL
termination/bounded printable ASCII for `source_symbol` and `pipeline_label`
(max 64 bytes), and consistent record count (`event_count × record_size =
events length`). Enum codes outside the known domain are decoded as raw code
plus `name: "UNKNOWN_CODE_<n>"` only if the descriptor specifies presentation
tolerance; semantic validity remains owned by the validator/attestation and
is never converted to valid by the exporter. Bytes that are structurally
mis-sized or privacy-forbidden cause hard refusal with no output.

Structural checks never add semantic findings to the validator result and
never change classification. They are reported separately as `structural_status`
with deterministic error codes.

---

## 6. Evidence, temporal, relationship and coverage semantics

### 6.1 Evidence classes

Every non-boilerplate exported field/value is classified with exactly one
`evidence_class`:

| Class | Meaning in export |
|---|---|
| `observed` | Value read directly from a supplied source field whose record grade is `DIRECT` and whose validity/domain is present as required. Does not imply causal/operation meaning beyond field definition. |
| `source_derived` | Deterministic presentation arithmetic/grouping/count from observed values (e.g. count of rendered TASK records, list of raw states in input order). Never a validator verdict, completeness claim, duration, causal inference or hardware measurement. |
| `inferred` | Only a value supplied as inferred by a source record/validator (`GRADE_INFERRED` or validator basis `INFERENCE`); always accompanied by `uncertain: true`. The exporter MUST NOT create new semantic inferences (no critical path, no dependency from parent, no time conversion). |
| `unknown` | Missing, unavailable, unqualified, not supplied, or not established; value is `null` with an explicit reason code. Never rendered as 0, false, or omitted silently. |

Caller assertions (validator attestations, scope context, clock qualification)
are displayed under `attestation`/`assertion` provenance and are **not**
promoted to observed facts. A validator finding basis maps exactly:
`OBSERVED→observed`, `ASSERTION→caller_assertion`, `INFERENCE→inferred`.
Absence of a finding is not proof of a fact unless the canonical attestation's
classification/dimension fields say so; exporter itself never upgrades absence
to success.

### 6.2 Identity, order and stable references

- **Record identity for export**: every input event has
  `record_ref = {"role":"events","record_index":<0-based integer>,
  "byte_offset":<decimal string>,"byte_length":<integer>}`. Byte offsets are
  exact and permit byte-level traceability to immutable source. `record_id`
  is deterministic `evt-<record_index padded 6>-<byte_offset>`; it is stable
  under re-export and never claims semantic uniqueness.
- **Source semantic identity** is displayed separately as raw
  `(run_id, producer_id, producer_sequence)` and `(request_id, forward_id,
  task_id, parent_task_id, layer, phase)` exactly as decoded. Export does not
  assert uniqueness, authenticated provenance, or key validity; those belong
  to the validator. Duplicate/reused identities remain visible rather than
  silently deduplicated. Grouping views use a deterministic key plus full
  list of `record_ref`s, labelled `presentation_projection_only`.
- **Order**: event lists preserve immutable input order and record indices.
  `producer_sequence` order is shown. The exporter MUST NOT sort records by
  timestamp, merge producers, or claim global chronological order. Cross-
  producer/global temporal ordering is `UNKNOWN` unless a later explicit
  validated qualification is supplied and strictly used as an assertion.
- **Stable entity keys** for ledger views: task view key includes
  `run_id/request_id/forward_id/task_id` and producer scope; command view key
  includes `run_id/request_id/forward_id/task_id/device_id/queue_id/
  command_id` (plus `encoder_id`/`dispatch_id` shown raw; not collapsed for
  MULTI). Parent relation key uses `(source task, parent_task_id)` observed
  record refs, never resolved via guessed sentinel. Empty/zero fields remain
  raw; `parent_task_id=0` is not universally interpreted as "root" without
  canonical attestation/profile; output shows raw value + `root_semantics:
  "UNPROVEN_BY_EXPORTER"` unless validator attestation explicitly establishes
  profile semantics (M5BR1/17 declared plans do declare roots; exporter lists
  the attestation as source of that qualification, not its own deduction).

### 6.3 Temporal semantics (MUST NOT violate)

| Field / concept | Exported interpretation | Forbidden interpretation |
|---|---|---|
| Header `timestamp_ns` | Recorder **reservation timestamp**; render exact value with role `recorder_reservation_not_operation`, raw clock domain/grade/validity, and note validator finding `RESERVATION_TIME_NOT_OPERATION` when present | Operation start/end time, GPU time, causal order, cross-clock ordering, elapsed duration, or timestamp sort as execution order |
| TASK `elapsed_ns` | Logical task envelope elapsed field; displayed with `semantic: logical_envelope_elapsed`, `temporal_claim: none`; zero may mean not supplied/zero-length envelope, never automatically "zero work" or missing unless schema rule says | Exclusive CPU/core occupancy, wall time of worker, additive duration across overlapping parents/children, child subtraction from parent |
| TASK `scheduled_cpu_ns` | Raw field; zero/unavailable in retained M5BR1 footage marked unavailable/zero-as-recorded with no CPU-occupancy claim | CPU scheduled duration when not qualified; idle time; utilization |
| GPU host stage fields (`host_encode_ns`, `host_commit_ns`, `host_scheduled_ns`, `host_completed_ns`, `host_consumed_ns`) | Direct host observation only when nonzero and valid for the specific state; each field carries stage role. Non-current-stage zeros are `null`/`UNAVAILABLE`, not time zero | Treating submission→completion span as GPU execution time; fabricating `host_scheduled_ns` or `SCHEDULED`; inferring device execution from host completion; adding overlapping spans as exclusive occupancy |
| GPU device fields (`gpu_start_ns`, `gpu_end_ns`) and `clock_error_ns` | Explicit `UNAVAILABLE` with reason `not_emitted_by_capture_contract`; raw zero retained separately as `raw_value: "0"` with `is_measurement: false` | Device-clock timestamps, GPU interval, duration, calibrated host/device error, endpoint uncertainty |
| `gpu_time_valid` | `false` (`0`) means unavailable/invalid for timing; output `timing_valid: false`, reason | Converting zero to a valid zero-length GPU execution |
| Missing/absent timing | `unknown` with null value and reason; no default zero | Zero duration, idle hardware, "did not execute", "fast", "free capacity" |
| Cross-record timing | Only same unnamed record field values are rendered; no derived interval unless explicitly listed as directly measured by validator/profile; critical path absent | Unqualified cross-clock ordering, fabricated calibration, inferred causality from numeric order |
| Critical path / recoverable time | `critical_path_eligibility: UNKNOWN`, `recoverable_time_eligibility: UNKNOWN` unconditionally in this contract | Any positive/negative causal or optimization claim, unassigned capacity inference, optimization advice |

C (default SVG) therefore has **no time axis, no timestamps-as-position and no
duration bars**. If a future `clock_qualification` profile is separately
authorized and supplied with a validator/qualified assertion, a Chrome Trace
mode may render only directly qualified host fields in host lanes, never GPU
device intervals, never SCHEDULED, never logical occupancy (exact gate in
§7.4). No such qualification exists for retained evidence, so current
M5BR1/M5BR2/17-fixture exports MUST use the no-time order/lifecycle mode.

### 6.4 Relationship semantics

- Parent/containment (`parent_task_id`) is **attribution/containment only**;
  it is never rendered as a dependency edge or temporal precedence rule.
  Output has separate `relations.parent_containment` and
  `relations.dependency_edges` collections.
- EDGE family events (`predecessor_task_id`, `successor_task_id`, `edge_type`,
  `observed`, `source_rule`) are dependency/relation records only with their
  raw `observed` flag and evidence grade preserved. If `observed`=0/inferred/
  unavailable, output marks evidence class accordingly; exporter never
  promotes them to observed dependencies. Missing/unresolved endpoints/cycles
  remain validator findings; exporter does not repair them or compute closure.
- Graphs are displayed as observed raw links with unresolved endpoints shown;
  no transitive closure, no critical-path graph, no parent-derived dependency
  inference, no cross-scope joining beyond identical displayed raw keys.
- `source_rule` is a schema-bounded printable label, escaped and allowlisted;
  it is not arbitrary free text or proof of causality.

### 6.5 Task, command, refusal and mutation semantics

- TASK states map exactly from source enum: `1 CREATED`, `2 READY`,
  `3 ASSIGNED`, `4 BEGIN`, `5 END`, `6 COMPLETED`, `7 CANCELLED`,
  `8 CPU_DIRECT`, `9 CPU_RECOMPUTED`, `10 GPU_COMPLETED`, `11 GPU_DISCARDED`.
  Every emitted state is shown in input order; exporter never synthesizes
  missing states, terminal records or SCHEDULED, and never reclassifies
  CPU-fallback/refusal/discard as success. Unknown code remains raw code
  `UNKNOWN_CODE_n` with unknown semantics.
- GPU states map exactly: `1 ENCODE`, `2 COMMIT`, `3 SCHEDULED`, `4 COMPLETED`,
  `5 PUBLISHED`, `6 CONSUMED`, `7 DISCARDED`, `8 ERROR`, `9 REFUSED`; refusal
  reasons `0 NONE`, `1 ADMISSION`, `2 ARGUMENT`, `3 RESOLVE`, `4 RESOURCE`,
  `5 ENCODE`, `6 UNSUPPORTED`, `7 TEST_INJECTED`. The exporter displays raw
  state/refusal code+name and **MUST NOT create state 3 without an input
  record** (retained footage has none). Refused/error/discarded/CPU-fallback
  paths remain distinct; `TEST_INJECTED` is labelled fixture-only if present.
- For each GPU command view, list only actual observed stage records with
  `record_ref` and per-stage host-field availability. Absence of a stage is
  `not_observed`, not proof of non-execution. Settlement dispositions
  (`CONSUMED`/`DISCARDED`) are separate facts; exporter does not infer
  settlement from completion or from counters. MULTI `dispatch_id` values are
  shown raw; per-dispatch lifecycle chains remain UNAVAILABLE, never invented.
- Covered units/grid/threadgroup/dispatch IDs are raw command facts; no
  utilization, hardware occupancy, useful completion or speed claim follows.

### 6.6 Coverage and conservation model

A always contains a six-layer coverage block; all other outputs show the same
facts (B in text, C/D via badge/fields):

1. **`entire_model_request`** — always `UNKNOWN`/`UNAVAILABLE` unless an explicit
   accepted request-wide expectation proves complete coverage. Retained M5BR1:
   `UNAVAILABLE`; optional `scope_context` may show E1 whole-request context
   `3,902` actual GPU commands (3,278 prefill + 624 decode) as supplied
   external context, not camera-derived.
2. **`eligible_forward_scope`** — from `scope.bin`/attestation:
   `declared_forward_limit`, `selected_forward_count`, `selected_forward_ids`
   (M5BR1: limit 2, count 2, IDs `[2,141]`; scope disposition `CLOSED`,
   intentional exclusions mask `0x1f`, no unexpected loss/timing unavailable/
   observation failure). This is scope selection, not complete coverage.
3. **`camera_admitted_command_scope`** — from supplied scope context/metadata
   and decoded records: admitted cap and per-forward admitted counts (M5BR1:
   16 per forward, 32 total; labels as observed 29 GEMV + 3 MULTI commands).
   Status `DECLARED_BOUNDED_SUBSET`, never whole-request.
4. **`observed_records`** — exact count of supplied/drained/rendered records and
   families (M5BR1: 889 supplied bytes records = 729 TASK + 160 GPU; 243 task
   IDs; 32 command keys observed across 5 states each). Counts are
   `source_derived` presentation facts; identity/order completeness is
   whichever the canonical attestation established (M5BR1: not complete;
   `unqualified=9`). Exporter does not mark this layer qualified.
5. **`successfully_settled_commands`** — commands observed as CONSUMED vs
   DISCARDED vs unsettled, derived only from literal observed records and
   labelled `observed_settlement_counts`, not proof of useful computation.
   M5BR1: 32 commands have observed CONSUMED records (29 GEMV + 3 MULTI) within
   admitted scope; E1/whole-request completion outside admission is unknown.
6. **`operations_outside_capture_admission`** and **`missing_or_lost_admitted_
   evidence`** — separate entries. Outside admission status is `UNOBSERVED` /
   `UNKNOWN` (optional supplied E1 count shows 3,902 total vs 32 admitted and
   MUST NOT yield a coverage percentage or infer unadmitted latency). Loss:
   raw `stats` counters and adapter flags are preserved; qualified loss
   conclusion comes only from canonical attestation (for M5BR1 all stated loss
   counters/flags are zero, but the 889 classification remains INDETERMINATE
   for identity/relationship provenance, not a loss claim). Missing/lost
   admitted evidence is `0` only where the supplied attestation/accounting
   qualifies it; otherwise `UNKNOWN`/unknown count, never fabricated.

Conservation: A/D expose every raw `stats` counter verbatim and the canonical
attestation's classification/dimension/accounting findings status; exporter
MUST NOT run E1–E5 as a second validator or emit "balanced" on its own. Raw
arithmetic copies/derived sums are permitted only as clearly labelled
`presentation_only_not_a_verdict`. The capture profile invariants (965 plan,
16 cap, 2 forwards, 1 producer, 64 MiB ceiling) are displayed from declared
input/scope context, never altered to fit observed counts. `scope_context` must
not silently recalculate or override scope/metadata bytes; conflict is flagged
and fails closed if bound to same field with contradictory value.

### 6.7 Fixed limitations and unavailable dimensions

Every export MUST include the applicable fixed limitation codes, sourced from
the canonical attestation/profile and not selectively omitted:

- `critical_path_eligibility: UNKNOWN`, `recoverable_time_eligibility: UNKNOWN`;
- `whole_request_coverage: UNAVAILABLE`;
- `gpu_device_intervals: UNAVAILABLE`, `gpu_clock_error: UNAVAILABLE`,
  `scheduled_state: UNAVAILABLE`, `pipeline_hash: UNAVAILABLE`;
- `per_dispatch_multi_chains: UNAVAILABLE`;
- `parented_per_command_cpu_fallback_tasks: UNAVAILABLE`;
- `caller_provenance_authentication: UNAVAILABLE`;
- `async_moe_observation: UNAVAILABLE`;
- `trunk_iq2_projection_t_equals_zero` preserved when relevant;
- `token_identity_equivalence: UNAVAILABLE`, `full_numerical_kv_recurrent_
  state_equivalence: UNAVAILABLE`, `statistically_reliable_overhead:
  UNAVAILABLE` where matched-pair context is displayed;
- provenance/independence limitation from canonical attestation (M5BR1 889:
  `IDENTITY|RELATIONSHIP` unqualified; independent expectations not
  established) and all canonical validator INFO limitations.

These remain limitations/fixed literals; they are not "unknown" fields that
renderers may drop or replace with optimistic text.

---

## 7. Output contracts A/B/C/D

### 7.1 Common envelope and encoding

- **Encoding:** UTF-8 without BOM, LF line ending, final newline. JSON and
  JSONL use canonical serialization: sorted object keys, separators `,` and
  `:`, no insignificant whitespace in A/D (B/C are deterministic text/XML with
  fixed templates), no NaN/Infinity, no floats anywhere. No generated
  timestamps, environment data, paths, random values or locale-dependent
  formatting.
- **Integer wire rule:** all `u8/u16/u32` values and safe counts/offsets are
  JSON numbers; all `uint64_t`/`int64_t` semantic values — including task IDs,
  timestamps, elapsed/scheduled times, counters, allocation bounds, device/
  queue/command IDs, `covered_units`, and finding detail uint64 — are decimal
  strings with no leading `+`/zeros except `"0"` and optional `-` for signed.
  Booleans are JSON booleans; enums are `{code, name}` objects (code number,
  name fixed string or `UNKNOWN_CODE_<n>`). `null` always accompanies an
  explicit `availability`/reason. This preserves integers beyond JavaScript's
  safe range and is uniform across A/D and human renderers.
- **Common binding:** A, B, C and D each include `export_id`, `profile`, the
  canonical classification name/code, canonical unqualified mask and names,
  and the fixed limitation set. A is the canonical machine source; B/C/D MUST
  agree with it on bound values, counts, record refs and limitations.
- **Availability object:** where a field can be unavailable, use
  `{"value": null, "evidence_class": "unknown", "reason":
  "<fixed_code>", "raw_value": "<exact source value when present>"}`.
  Never substitute zero/default.
- **Traceability:** every rendered record/table row/ledger line/SVG mark
  carries `record_ref` (or an explicit list of refs for grouped presentation).
  A record with aggregate view lists all contributing `record_ref`s in input
  order.

### 7.2 Output A — canonical machine-readable structured data (`footage.json`)

Schema id: `c30e.cctv.footage-export/1`, version 1. Required top-level fields:

| Field | Contract |
|---|---|
| `schema`, `schema_version`, `export_id`, `profile` | Exact fixed identifiers; `profile="c30e.cctv.export-profile/1"` in this stage |
| `exporter` | Fixed `{name:"c30e-cctv-offline-export", contract_version:"1", implementation_version:"<build literal>", implementation_sha256:"<self-contained literal or null>"}`; no host info |
| `inputs` | Ordered allowlisted role metadata `{role, instance, media_type, byte_length, sha256}` (no paths) |
| `encoding_rules` | Fixed declaration of integer/string/enum/null rules, sorted keys, canonical JSON, no floats |
| `interpretation` | `canonical_attestation` result verbatim plus normalized mask names; `classification`, `dimensions_evaluated`, `dimensions_interrupted`, `unqualified_dimensions` (number+names), `implemented_dimensions_valid`, `completeness_established`, `independent_corroboration`, `analysis_eligibility`, `findings_total/written/truncated` (null preserved), `findings_detail_available` bool, optional bounded `findings` list if supplied; `historical_attestations` list; `provenance_assertions`; `limitations`; explicit `attestation_authority:"caller_supplied_unauthenticated"` |
| `source_summary` | Decoded `manifest` (schema/version/string, run_id hex, tier, capacities/budgets), `stats` (all 20 counters exact strings + field availability), `scope` (all fields), `extraction_metadata` allowlisted fields; `stats_interpretation:"verbatim_no_exporter_verdict"` |
| `coverage` | Six layers from §6.6 with status/values/basis/record refs; fixed invariants `{planned_bound_events:"965", gpu_cap_per_forward:16, forward_limit:2, single_producer:true, capture_byte_ceiling:"67108864"}` as declared input-profile facts; optional supplied context clearly separated |
| `records` | `events`: ordered array of normalized records exactly matching input order; each has `record_ref`, `header`, family `payload`, `evidence_class`, and decoder `structural_status`. Includes all 9 families generically; TASK/GPU field contracts detailed below; unsupported/unrepresented fields remain raw bounded byte-safe values with explicit name/type |
| `presentation_views` | Deterministic derived `tasks`/`gpu_commands`/`relationships` groupings labelled `presentation_projection_only`, each with sorted key and list of source `record_ref`s; counts are `source_derived`; no completeness/score |
| `relations` | `parent_containment` and `dependency_edges` separate arrays; containment not marked dependency; unresolved/ambiguous raw endpoints retained; no computed closure |
| `limitations` | Fixed limitation objects/codes from §6.7 plus validation findings already in interpretation; never filtered by renderer |

TASK normalized payload fields: `task_state {code,name}`; `work_units`,
`work_rows`, `elapsed_ns` (string + semantic `logical_envelope_elapsed` +
`temporal_claim:"none"`), `scheduled_cpu_ns` (string + availability),
`block_reason`, `omp_worker_id` (int32 number), `os_tid` (int64 string),
`source_symbol` (bounded escaped string). Zero timing fields marked with
source field availability rules; no duration/occupancy inference.

GPU normalized payload fields: `gpu_state {code,name}`; `device_id`,
`queue_id`, `command_id`, `encoder_id`, `dispatch_id` (strings); bounded
`pipeline_label`; `pipeline_hash` explicit unavailable (raw `"0"` preserved);
`grid_*`/`threadgroup_*` u32 numbers; seven host fields each with
`{availability, value_ns_or_null, raw_value, stage_role, evidence_class}`;
`gpu_time_valid:false` and reason; `clock_error_ns` unavailable with raw
preserved; `refusal_reason {code,name}`; `covered_units` string +
`meaning:"command_geometry_only"`. Every host stage value is tied to its
record's `gpu_state`; zero is never a measurement. No interval/duration field
is generated from two stages.

No output A field may contain unallowlisted columns, prompts, generated bytes,
environment values, addresses, model state or arbitrary logs.

### 7.3 Output B — human-readable Markdown review (`review.md`)

Fixed generated template (not independently authored per run), sections in
deterministic order:

1. Title, explicit status ("Offline evidence rendering — not a new validation
   or performance verdict"), export/profile IDs, canonical classification and
   unqualified mask names as prominent badges/table.
2. Evidence bindings table: roles, lengths, SHA-256, layout descriptor id,
   extraction format; no paths.
3. Interpretation and provenance: canonical result verbatim, findings counts
   with `UNKNOWN` for absent written/truncated fields, historical attestations
   clearly marked superseded/does-not-override (specifically M5BR1 r6 cannot
   override corrected M5BR2 canonical for 889), fixed unavailable dimensions.
4. Scope, coverage and boundedness: six layers, E1 3,902 vs camera-admitted 32
   where supplied, 17-fixture distinction if applicable, zero/unknown loss
   handling without claiming unstipulated completeness.
5. Task/envelope and relationship summary: state counts derived from records,
   explicit "parent ≠ dependency", no dependency closure/critical path, logical
   envelope warning, source refs.
6. GPU lifecycle table per command (bounded rows/columns): label, device/
   queue/command/encoder/dispatch, observed stage list with observed host
   fields or `UNAVAILABLE`, refusal/error/discarded facts, `covered_units`
   caveat, no durations/GPU intervals/SCHEDULED/occupancy; note 32 admitted of
   3,902 E1 context when supplied.
7. Limitations and privacy notice: fixed limitations, privacy allowlist,
   no live model/recorder/network, escalation forbidden.
8. Traceability legend explaining `record_ref` and historical attestation
   separateness.

B MUST NOT contain raw HTML blocks, HTML comments, scripts, links/autolinks,
images, iframes, raw event JSON dumped without escaping, arbitrary labels or
raw file path text. Dynamic strings are constrained to schema-bounded printable
ASCII; nevertheless renderer MUST context-escape every interpolated value:
Markdown table cell escapes `\` and `|`, converts newlines/CR to a fixed
`&#10;`/`&#13;` sequence or rejects (they are rejected at decode), and encodes
`<`, `>`, `&`, backticks and brackets as HTML numeric/entity references so a
hostile value cannot open HTML or code fences. Only fixed renderer-generated
syntax surrounds escaped values. Output is deterministic across locales/paths
and MUST include every required limitation even if no valid records.

### 7.4 Output C — visualization with no fabricated time (`sequence.svg`; gated `trace.json`)

**Default and only mode for retained evidence: `sequence.svg`.** Rationale
for the justified alternative: Chrome Trace Event Format requires numeric
`ts` (and typically `dur`) coordinates; using zero, record index, sequence as
`ts`, or converting unqualified host reservation values would fabricate time/
order semantics that the evidence does not support, violating the temporal
contract and inviting false performance reading. The exporter therefore emits
a deterministic static SVG lifecycle/order plate with **no time axis and no
time-derived positions**.

`sequence.svg` contract:

- self-contained deterministic XML/SVG with XML declaration, fixed viewBox and
  fonts, no scripts, no CSS imports, no external images/fonts/hrefs/links, no
  `<foreignObject>`, no animation; all text XML-escaped; all dynamic labels
  constrained/escaped; metadata element contains `export_id`, profile,
  canonical class/mask, limitation IDs.
- Header prominently displays `NO TIME AXIS — ORDER/LIFECYCLE VIEW ONLY`,
  canonical classification (e.g. `INDETERMINATE`, mask `9 =
  IDENTITY|RELATIONSHIP`), and `Critical path: UNKNOWN / Recoverable time:
  UNKNOWN`.
- Rows are deterministic presentation lanes derived from input order/fixed
  grouping keys (e.g. forward/task envelope or GPU command key) with stable
  tie-break by first `record_index`; marks are ordinal cells in input record
  order, showing state code/name and family icon/shape, never a timestamp
  coordinate, bar width or elapsed length. Parent containment and dependency
  marks are visually distinct and not conflated. Every event is represented at
  least once or export fails closed if cap exceeded; no silent sampling.
- GPU lanes show ENCODE/COMMIT/COMPLETED/PUBLISHED/CONSUMED and any
  ERROR/REFUSED/DISCARDED as observed; they MUST NOT add SCHEDULED, GPU start/
  end whitespace, duration bar, occupancy/criticality color scale, or "idle"
  boxes. Host timestamps are not plotted.
- Legend/notes include bounded observation (32 admitted not 3,902 whole
  request), no unobserved-idle inference, no exclusive occupancy, and
  traceability mapping record refs/mark IDs.

**Future gated mode `trace.json` (NOT authorized/qualified by E2.4A; blocked
decision D3):** only if a separately accepted `c30e.cctv.clock-qualification/1`
artifact proves a named clock scope/origin/field semantics via independent
evidence (not merely a caller flag), the exporter MAY emit Chrome Trace Event
Format JSON. Even then it MUST restrict to directly qualified host lanes/
fields, carry exact nanosecond values in `args` alongside any integer-
microsecond trace coordinate with checked precision/range (no JS-unsafe
unchecked number), reject cross-clock/device lanes, never emit GPU intervals or
SCHEDULED, never use logical envelope as occupancy, and show a fixed warning.
Current retained M5BR1/M5BR2 and 17-fixture bundles have no such qualification
and MUST fail if `trace.json` requested (`CLOCK_QUALIFICATION_REQUIRED`).

### 7.5 Output D — task/relationship/execution ledger (`ledger.jsonl`)

Schema id `c30e.cctv.ledger/1`. Every line is one canonical JSON object plus
LF; no trailing spaces. First line is `ledger_meta`:

```json
{"canonicalization":"sorted-keys;u64-as-decimal-strings;no-floats","export_id":"sha256:...","limitations":["critical_path_eligibility:UNKNOWN","recoverable_time_eligibility:UNKNOWN","whole_request_coverage:UNAVAILABLE","gpu_device_intervals:UNAVAILABLE","scheduled_state:UNAVAILABLE"],"line_order":"record_index_then_subrole","profile":"c30e.cctv.export-profile/1","schema":"c30e.cctv.ledger/1","schema_version":1,"subject_classification":{"code":0,"name":"INDETERMINATE","unqualified_mask":9}}
```

Following lines are in exact input event order (tie-break none needed; one line
per event) with `record_ref` and shared common fields:

- `task_observation`: header + TASK payload; `task_state {code,name}`, work/
  rows, `elapsed` availability+semantic `logical_envelope_elapsed`,
  `scheduled_cpu` availability, symbol; embedded
  `parent_containment` object with raw `parent_task_id`, contained child task
  id, provenance `observed` and `relationship_class:"containment_not_dependency"`.
- `gpu_observation`: header + GPU payload; `gpu_state`, command identity,
  label/geometry, `covered_units` geometry-only, refusal, and each timing
  field with availability/semantic; `observed_stage_only:true`;
  `gpu_execution_interval:null`, `scheduled_state:null` with unavailable
  reasons; no duration.
- `relationship_observation`: EDGE payload with predecessor/successor/type/
  observed flag/source_rule; `relationship_class:"dependency_or_typed_edge"`,
  evidence class preserving observed/inferred/unavailable; no inferred
  dependency and no repair of missing endpoints.
- `other_observation`: any allowed non-TASK/GPU/EDGE family record (future
  schema/families) with descriptor-decoded fields and availability; strict v1
  for accepted camera profile may emit these only if present in bundle.
- Optional final `historical_attestation_summary` lines (one per historical
  item, deterministic instance order) marked `does_not_override_canonical:
  true`. No validator verdicts are recomputed in ledger.

Every line repeats `schema`, `schema_version`, `export_id`, `record_kind`,
`record_ref`, `evidence_class`, `header`, payload/relations. D MUST NOT emit
derived intervals, critical paths, scores, guessed roots/dependencies,
unobserved operations or "idle" rows. Grouping is presentational in A/B/C;
D preserves exact source granularity for downstream deterministic consumption.

### 7.6 Cross-output invariants and traceability

- All four outputs MUST contain the same `export_id`, canonical attestation
  classification/mask, historical-role separation, input digest bindings and
  limitation IDs. A renderer disagreement or missing required limitation is a
  fatal internal check before publication.
- Every `record_ref` in A/B/C/D MUST resolve to exact bytes offset within the
  `events` input; grouped rows/marks list all constituent refs. Output record
  counts (`rendered_event_count`, family counts, command/stage counts) are
  deterministic source-derived counts and MUST match across A/B/D and any
  C completeness metadata.
- A is canonical for machine consumption. B, C and D MUST derive from the same
  model object and MUST NOT parse A's rendered JSON as a second source or
  independently reformat raw sonar/host fields with different semantics.
- No output may include fields from the forbidden set in §9, and no renderer
  may copy raw validator log lines as arbitrary free text; only structured
  attestation fields are rendered, escaped, and fixed-literal limitations are
  used.

### 7.7 Retained-evidence examples (abridged, derived from committed evidence)

The following excerpts are **abridged examples**, not complete exports. They
are derived from retained M5BR1 evidence
`docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-20261217T180122Z/on-metal/`
with canonical interpretation bound to M5BR2 corrected F01 result
`.../C30E_E2_3C1_M5BR2/run-20261217T215734Z/f01/positive.log`. In a real export
the `export_id` is computed per §5.2; it is not fabricated here.

**A — excerpt for M5BR1 event 8 (byte offset 4096, record index 8):**

```json
{
  "schema": "c30e.cctv.footage-export/1",
  "schema_version": 1,
  "profile": "c30e.cctv.export-profile/1",
  "interpretation": {
    "canonical_attestation": {
      "instance": "m5br2-f01-positive",
      "result": {
        "api_status": "OK",
        "classification": {"code": 0, "name": "INDETERMINATE"},
        "dimensions_evaluated": 63,
        "unqualified_dimensions": 9,
        "unqualified_dimension_names": ["IDENTITY", "RELATIONSHIP"],
        "implemented_dimensions_valid": false,
        "completeness_established": false,
        "findings_total": 332,
        "findings_written": null,
        "findings_truncated": null
      }
    },
    "historical_attestations": [
      {
        "instance": "m5br1-r6-historical",
        "classification": {"code": 2, "name": "COMPLETE_FOR_PROFILE"},
        "does_not_override_canonical": true,
        "note": "superseded for 889-event plan by corrected M5BR2 F01 provenance analysis"
      }
    ],
    "limitations": [
      "critical_path_eligibility:UNKNOWN",
      "recoverable_time_eligibility:UNKNOWN",
      "whole_request_coverage:UNAVAILABLE",
      "gpu_device_intervals:UNAVAILABLE",
      "scheduled_state:UNAVAILABLE",
      "caller_provenance_authentication:UNAVAILABLE"
    ]
  },
  "coverage": {
    "entire_model_request": {"status": "UNAVAILABLE"},
    "eligible_forward_scope": {
      "declared_forward_limit": 2,
      "selected_forward_count": 2,
      "selected_forward_ids": [2, 141],
      "status": "DECLARED_SUBSET"
    },
    "camera_admitted_command_scope": {
      "cap_per_forward": 16,
      "commands_admitted": [16, 16],
      "status": "DECLARED_BOUNDED_SUBSET"
    },
    "observed_records": {
      "supplied_event_count": 889,
      "rendered_event_count": 889,
      "task_events": 729,
      "gpu_events": 160,
      "status": "OBSERVED_RECORDS_ONLY"
    },
    "successfully_settled_commands": {
      "observed_consumed_commands": 32,
      "observed_discarded_commands": 0,
      "status": "OBSERVED_SETTLEMENT_COUNTS"
    },
    "operations_outside_capture_admission": {"status": "UNOBSERVED"},
    "missing_or_lost_admitted_evidence": {
      "qualified_conclusion": "NOT_ESTABLISHED_BY_EXPORTER"
    }
  },
  "records": {
    "events": [
      {
        "record_ref": {"role": "events", "record_index": 8,
                       "byte_offset": "4096", "byte_length": 512},
        "evidence_class": "observed",
        "header": {
          "schema_version": 1,
          "event_family": {"code": 5, "name": "GPU"},
          "event_size": 328,
          "recorder_reservation_timestamp": {
            "value_ns": "686161173101000",
            "role": "recorder_reservation_not_operation"
          },
          "clock_domain": {"code": 1, "name": "HOST_MONOTONIC"},
          "observation_grade": {"code": 1, "name": "DIRECT"},
          "validity_flags": 1,
          "drop_epoch": 0,
          "run_id_hex": "e85399eacdd840f6b0545c81f7274c25",
          "request_id_hex": "3b4eb439437341eba8303a1de4b554de",
          "forward_id": 2,
          "layer": 0,
          "phase": 1,
          "task_id": "8",
          "parent_task_id": "7",
          "producer_id": 0,
          "producer_sequence": 8
        },
        "payload": {
          "gpu_state": {"code": 1, "name": "ENCODE"},
          "device_id": "1",
          "queue_id": "1",
          "command_id": "1",
          "encoder_id": "1",
          "dispatch_id": "1",
          "pipeline_label": "iq2_xxs_gemv",
          "pipeline_hash": {"availability": "UNAVAILABLE", "raw_value": "0"},
          "grid": [128, 1, 1],
          "threadgroup": [128, 1, 1],
          "host_encode": {
            "availability": "OBSERVED", "value_ns": "686161122237000",
            "stage_role": "encode"
          },
          "host_commit": {"availability": "UNAVAILABLE", "value_ns": null, "raw_value": "0"},
          "host_scheduled": {"availability": "UNAVAILABLE", "value_ns": null, "raw_value": "0"},
          "gpu_start": {"availability": "UNAVAILABLE", "value_ns": null, "raw_value": "0"},
          "gpu_end": {"availability": "UNAVAILABLE", "value_ns": null, "raw_value": "0"},
          "host_completed": {"availability": "UNAVAILABLE", "value_ns": null, "raw_value": "0"},
          "host_consumed": {"availability": "UNAVAILABLE", "value_ns": null, "raw_value": "0"},
          "gpu_time_valid": false,
          "clock_error_ns": {"availability": "UNAVAILABLE", "raw_value": "0"},
          "refusal_reason": {"code": 0, "name": "NONE"},
          "covered_units": {"value": "512", "meaning": "command_geometry_only"}
        }
      }
    ]
  }
}
```

**B — corresponding Markdown excerpts:**

```markdown
# C30e CCTV Offline Footage Review

**Canonical classification:** INDETERMINATE
**Unqualified dimensions:** 9 (IDENTITY, RELATIONSHIP)
**Critical path eligibility:** UNKNOWN
**Recoverable time eligibility:** UNKNOWN

> Offline evidence rendering only. This is not a new validation or performance verdict.

| Scope layer | Exported status |
|---|---|
| Entire model request | UNAVAILABLE (supplied E1 context: 3,902 GPU commands; camera admitted 32) |
| Eligible forward scope | 2 selected forwards: 2, 141 (limit 2) |
| Camera admitted commands | 16 per forward, 32 total (29 GEMV, 3 MULTI observed) |
| Observed records | 889 total: 729 TASK, 160 GPU |
| Successfully settled (observed) | 32 commands observed CONSUMED; not proof of useful computation |
| Operations outside admission | UNOBSERVED / UNKNOWN |

### GPU lifecycle (ordinal, not time)

| Record | Command | Observed stage | Stage field shown verbatim | Note |
|---|---|---|---|---|
| events[8] | forward 2 / task 8 / cmd 1 | ENCODE | host_encode_ns=686161122237000 | Host stage value; not a time-axis coordinate |
| events[9] | forward 2 / task 8 / cmd 1 | COMMIT | host_commit_ns=686161122293000 | GPU execution time unavailable |
| events[10] | forward 2 / task 8 / cmd 1 | COMPLETED | host_completed_ns=686161173098000 | Not GPU device interval |
| events[11] | forward 2 / task 8 / cmd 1 | PUBLISHED | unavailable | No fabricated timestamp |
| events[16] | forward 2 / task 8 / cmd 1 | CONSUMED | host_consumed_ns=686161220558000 | Settlement observation only |

**Historical attestations (do not override canonical):** M5BR1 r6
`COMPLETE_FOR_PROFILE` is preserved as superseded history for this 889-event
plan; M5BR2 corrected canonical result is INDETERMINATE (mask 9).
```

**C — illustrative `sequence.svg` structure (no time axis):**

```xml
<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1200 420"
     data-export-id="computed-per-contract" data-time-mode="ordinal-no-time-axis">
  <metadata>c30e.cctv.sequence-visualization/1; INDETERMINATE; mask=9</metadata>
  <text x="20" y="30">NO TIME AXIS — ORDER/LIFECYCLE VIEW ONLY</text>
  <text x="20" y="52">Canonical: INDETERMINATE (IDENTITY|RELATIONSHIP unqualified); critical path: UNKNOWN</text>
  <g id="gpu-forward-2-task-8-command-1" data-order="record-index">
    <rect x="20" y="80" width="22" height="18" data-record-ref="events:8" data-state="ENCODE"/>
    <rect x="46" y="80" width="22" height="18" data-record-ref="events:9" data-state="COMMIT"/>
    <rect x="72" y="80" width="22" height="18" data-record-ref="events:10" data-state="COMPLETED"/>
    <rect x="98" y="80" width="22" height="18" data-record-ref="events:11" data-state="PUBLISHED"/>
    <rect x="124" y="80" width="22" height="18" data-record-ref="events:16" data-state="CONSUMED"/>
  </g>
  <text x="20" y="130">32 camera-admitted commands of 3,902 supplied E1 context; no SCHEDULED or GPU intervals observed</text>
</svg>
```

**D — corresponding ledger line (abridged; `export_id` omitted in this
example only):**

```json
{"schema":"c30e.cctv.ledger/1","schema_version":1,"export_id":"<omitted-in-abridged-example>","record_kind":"gpu_observation","record_ref":{"role":"events","record_index":8,"byte_offset":"4096","byte_length":512},"evidence_class":"observed","header":{"schema_version":1,"event_family":{"code":5,"name":"GPU"},"event_size":328,"recorder_reservation_timestamp":{"value_ns":"686161173101000","role":"recorder_reservation_not_operation"},"clock_domain":{"code":1,"name":"HOST_MONOTONIC"},"observation_grade":{"code":1,"name":"DIRECT"},"validity_flags":1,"drop_epoch":0,"run_id_hex":"e85399eacdd840f6b0545c81f7274c25","request_id_hex":"3b4eb439437341eba8303a1de4b554de","forward_id":2,"layer":0,"phase":1,"task_id":"8","parent_task_id":"7","producer_id":0,"producer_sequence":8},"payload":{"gpu_state":{"code":1,"name":"ENCODE"},"device_id":"1","queue_id":"1","command_id":"1","encoder_id":"1","dispatch_id":"1","pipeline_label":"iq2_xxs_gemv","pipeline_hash":{"availability":"UNAVAILABLE","raw_value":"0"},"grid":[128,1,1],"threadgroup":[128,1,1],"host_encode":{"availability":"OBSERVED","value_ns":"686161122237000","stage_role":"encode"},"host_commit":{"availability":"UNAVAILABLE","value_ns":null,"raw_value":"0"},"host_scheduled":{"availability":"UNAVAILABLE","value_ns":null,"raw_value":"0"},"gpu_start":{"availability":"UNAVAILABLE","value_ns":null,"raw_value":"0"},"gpu_end":{"availability":"UNAVAILABLE","value_ns":null,"raw_value":"0"},"host_completed":{"availability":"UNAVAILABLE","value_ns":null,"raw_value":"0"},"host_consumed":{"availability":"UNAVAILABLE","value_ns":null,"raw_value":"0"},"gpu_time_valid":false,"clock_error_ns":{"availability":"UNAVAILABLE","raw_value":"0"},"refusal_reason":{"code":0,"name":"NONE"},"covered_units":{"value":"512","meaning":"command_geometry_only"}},"semantics":{"observed_stage_only":true,"gpu_execution_interval":null,"scheduled_state":null,"duration_claim":null}}
```

**Companion 17-event fixture example (separate bundle, never merged):**
canonical attestation `COMPLETE_FOR_PROFILE` (dims 63, unqualified 0,
implemented_valid true, complete true, findings 19), 17 records = 12 TASK + 5
GPU, one forward 2, one five-stage command, tasks 3/4/5/6 with 4→3, 5→4, 6→5
parent containment observed, `gpu_time_valid:false`, no GPU interval/SCHEDULED.
This does not appear as a canonical result on the 889 bundle and cannot upgrade
it.

---

## 8. Resource, portability, deterministic serialization and failure policy

### 8.1 Implementation language recommendation

The recommended implementation language for E2.4B–D is **Python 3
stdlib-only** (no pip/third-party packages, no compiler or native extension).
Justification:

- Existing qualification tooling in this workstream is Python 3 (e.g.
  `c/tests/verify_c30e_cctv_m5br1.py`, `m5b_lldb.py`, M5BR2 protocol tests), so
  the toolchain/review convention already exists and adds no dependency or
  protected build change.
- Python integer arithmetic is arbitrary precision and exact, avoiding silent
  u64/JS safe-range/overflow mistakes when decoding and rendering; explicit
  checked bounds/caps still enforce protocol limits. `struct`, `json`,
  `hashlib`, `os`, `tempfile`, `xml.sax.saxutils`/custom escaping are stdlib.
- A pure offline decoder/renderer in a memory-safe language avoids native C
  struct-layout assumptions and pointer/ABI risks; no C ABI is needed because
  the layout descriptor supplies byte offsets/widths explicitly.
- Bounded inputs (≤65,536 fixed records) permit linear streaming passes; Python
  performance is adequate for offline bounded export. The interpreter baseline
  memory is accounted separately from managed workspace (§8.2) rather than
  misrepresented as zero.
- If a future authorized requirement needs performance beyond bounds, adding a
  native implementation requires a separate architectural decision; it MUST NOT
  weaken descriptor portability, deterministic byte output, or fail-closed
  rules.

### 8.2 Hard limits and memory/disk accounting

Limits are fixed constants for export profile v1 and MUST be enforced **before**
allocation/reads where possible and incrementally while writing. Changing a
limit is a new profile/version, not a runtime option that silently widens the
accepted capture profile.

| Resource | Hard limit / accounting rule |
|---|---|
| Event count | 65,536 records maximum (validator bound); event file length must exactly equal count × descriptor record size; ≤ 33,554,432 bytes |
| Single record | ≤ 512 bytes (`C30E_CCTV_MAX_EVENT_SIZE`); family payload/size must match descriptor exactly |
| Manifest/stats/scope | Exact descriptor sizes (accepted v1: 120/160/36 bytes; future descriptor may define bounded sizes ≤ 4 KiB); trailing/truncated bytes rejected |
| Extraction metadata JSON | ≤ 65,536 bytes; strict allowed keys/types; no nested arbitrary objects |
| Layout descriptor | ≤ 262,144 bytes; strict schema; field/offset count bounded (≤ 256 fields/record family); no duplicate keys; depth ≤ 4 |
| Validator attestations | 1 canonical + ≤ 15 historical; ≤ 524,288 bytes each; findings list ≤ 8,192 entries; no arbitrary strings except strict enum/logical-name/lowercase-hex/digest fields |
| Scope context / clock qualification | ≤ 65,536 bytes each; strict schema; numeric/enum/digest fields only |
| Total input bytes | ≤ 50,331,648 bytes (48 MiB) combined explicit files; reject before reading beyond caps using `fstat`/bounded reads |
| JSON parsing | depth ≤ 8, keys/strings bounded, duplicate keys rejected, `NaN`/`Infinity`/floats rejected (`parse_constant`/`parse_float` error), strict UTF-8; no Python default unlimited int for typed fields beyond declared ranges |
| Exporter managed workspace | ≤ 16,777,216 bytes (16 MiB) for owned decoded structures, indexes, render buffers and caches (excluding interpreter/OS baseline). Use streaming/multi-pass reads of immutable input; no full Python-object expansion of 65,536 records. |
| Process RSS measurement | Qualification records actual peak RSS; gate SHOULD remain ≤ 134,217,728 bytes (128 MiB) on reference environment. This is a separate offline tool bound, **not** a claim of fitting the capture 64 MiB ceiling. |
| Capture 64 MiB ceiling | Remains `67,108,864` bytes for capture path and is displayed unchanged. Exporter MUST NOT consume, raise or reinterpret it; its staging disk/output does not enter capture accounting. |
| Output bytes | A (`footage.json`) ≤ 134,217,728 bytes; B (`review.md`) ≤ 67,108,864; C (`sequence.svg`/gated `trace.json`) ≤ 67,108,864; D (`ledger.jsonl`) ≤ 134,217,728; total ≤ 268,435,456 bytes (256 MiB). Fixed caps apply per profile. |
| Output files/records | Exactly the required four filenames; max 65,536 event records plus bounded derived summaries/views; no extra ad-hoc files. |

All size/count/offset arithmetic MUST use checked integer operations with
explicit comparison to these limits (e.g. `count > MAX_EVENTS` or
`count * record_size > MAX_EVENT_FILE_BYTES`); no unchecked product may drive
allocation, slicing or loop bounds. Python big integers avoid native overflow
but do not excuse skipping explicit protocol limit checks. On exceeding any
limit, stop immediately with a deterministic limit error; do not truncate,
sample, write partial output, or silently omit records.

### 8.3 Deterministic serialization, stable ordering and integer rules

- A/D JSON use one canonical encoder: sorted object keys by Unicode code point
  (all keys fixed ASCII), separators `,`/`:`, `ensure_ascii=true`,
  `allow_nan=false`, no pretty indentation for D; A may use fixed canonical
  single-line or deterministic indentation only if byte-exact tests define it
  (recommend no insignificant whitespace for A too, or one documented fixed
  template; one choice frozen in E2.4B). No dictionary insertion-order reliance.
- B/C use fixed templates, fixed ASCII/UTF-8 literals and binary LF writes.
  No locale number formatting, no float formatting, no date/time functions, no
  random/temp identifiers inside output bytes. Fixed rounding none.
- Stable order: input events retain `record_index`/byte-offset order; grouped
  presentation views sort by explicit semantic tuple (e.g. forward id,
  task id, command id, first record index) and stable record index tie-break;
  historical attestations sort by explicit `instance` fixed literal. Input
  order is never replaced by timestamp sort. Duplicate IDs remain distinct via
  record refs.
- Stable identity: record IDs and `export_id` derive only from immutable bytes/
  role metadata/contract version. File names fixed; no generated UUID/time.
- All 64-bit/integer handling follows §7.1; no float in input/output, no
  decimal-to-float round trip, no JS safe-range truncation, no scientific
  notation for counters/IDs.
- Repeated invocation with identical bytes, roles/options and implementation
  version MUST produce byte-identical A/B/C/D and identical `export_id`,
  independent of cwd, locale, timezone, umask (mode aside), filesystem order,
  process ID, temp directory or machine name.

### 8.4 Failure, staging and atomic publication

- The target output directory MUST NOT already exist and MUST be specified as
  a new path (parent existing); refuse `TARGET_EXISTS` without modifying it.
- Create a staging directory in the target parent on the same filesystem with
  a temporary unique name that never enters output bytes. Reject symlink
  targets/non-regular inputs and ensure files are created with restrictive
  permissions where practical (no secret data exists in allowed inputs).
- Render all four outputs into staging through a capped writer that counts
  bytes before writing and aborts on per-file/total cap. Re-render or
  independently verify cross-output invariants (export_id/class/limits/record
  counts/refs) before publication.
- Flush/fsync each file, verify final byte lengths/caps and deterministic
  serialization checks, fsync staging directory, then atomically rename staging
  directory to the target path. On any earlier failure, remove staging and leave
  no verified target. If publication fails, report error; a complete target may
  exist only from a successful rename and must never be a partial subset.
- Exit codes/diagnostics are deterministic and fixed-code (e.g. 0 success;
  2 input/usage; 3 structural/layout; 4 authority/attestation; 5 privacy;
  6 limit; 7 render/invariant; 8 publication). Diagnostics go to stderr and
  identify logical role/error code, not arbitrary source content or host paths.
  No success summary may imply validation/completeness beyond the canonical
  attestation.
- Partial-output policy: no partial file at target; failed staging is removed
  (unless a debug-only explicit mode, not in profile v1). Never publish A/B/D
  without C or any subset; all four or none.

---

## 9. Privacy, trust and hostile-evidence policy

### 9.1 Explicit field allowlist

Only schema-defined scalar fields listed here may be decoded and rendered.
Any new field, family payload field, free-text metadata value or extra JSON
key requires an explicit contract revision and privacy review; unknown keys/
fields are rejected, not copied through as opaque text.

- **Event header:** `schema_version`, `event_family`, `event_size`,
  `timestamp_ns`, `clock_domain`, `observation_grade`, `validity_flags`,
  `drop_epoch`, `run_id`, `request_id`, `forward_id`, `layer`, `phase`,
  `task_id`, `parent_task_id`, `producer_id`, `producer_sequence`.
- **TASK:** `task_state`, `work_units`, `work_rows`, `elapsed_ns`,
  `scheduled_cpu_ns`, `block_reason`, `omp_worker_id`, `os_tid`,
  `source_symbol`.
- **EDGE:** `predecessor_task_id`, `successor_task_id`, `edge_type`, `observed`,
  `source_rule`.
- **CPU:** `omp_team_size`, `omp_worker_id`, `os_tid`, `scheduled_in_ns`,
  `scheduled_out_ns`, `block_reason`, `source_symbol`.
- **SYNC:** `sync_type`, `transition`, `owner_task_id`, `wait_ns`.
- **GPU:** `gpu_state`, `device_id`, `queue_id`, `command_id`, `encoder_id`,
  `dispatch_id`, `pipeline_label`, `pipeline_hash`, `grid_x/y/z`,
  `threadgroup_x/y/z`, `host_encode_ns`, `host_commit_ns`,
  `host_scheduled_ns`, `gpu_start_ns`, `gpu_end_ns`, `host_completed_ns`,
  `host_consumed_ns`, `gpu_time_valid`, `clock_error_ns`, `refusal_reason`,
  `covered_units`.
- **RESOURCE/PHASE/REQUEST/OBSERVER:** only the fixed fields declared in
  `c/c30e_cctv_observer.h` for those structs (including `counter_name`, `value`,
  `unit`, `source`, `validity`, `sample_gap_ns`; request counters; observer
  counters; phase fields). No arbitrary labels/units are accepted beyond the
  bounded printable ASCII rule below.
- **Manifest:** `schema_version`, `schema_string`, `run_id`, `active_tier`,
  `ring_capacity`, `registry_slots`, `buffer_capacity_events`,
  `buffer_capacity_bytes`, `byte_budget`.
- **Stats:** all 20 documented counters in `c30e_cctv_stats`, exact names and
  decimal-string values (including out-of-band `owner_violations` and
  `shutdown_refusals` separately labelled).
- **Scope:** `version`, `declared_profile`, `intentional_exclusions`,
  `declared_forward_limit`, `selected_forward_count`, `selected_forward_ids`,
  `scope_opened`, `scope_closed`, `disposition`, `unexpected_loss`,
  `timing_unavailable`, `observation_failure`; reserved padding is never read/
  exported.
- **Extraction metadata:** only the strict allowlist in §5.1 (numeric/fixed
  literals/hex IDs and explicitly named allocation/finalization fields); no
  `boundary`, path, environment or free text.
- **Attestation/context/clock qualification:** only fields in §5.3/§5.1;
  fixed enum/digest/logical-name/numeric/boolean values. Optional structured
  findings are allowlisted fixed fields (kind, severity, basis, event index,
  producer id/sequence, task id, detail) and never raw log lines.

### 9.2 Forbidden data and handling rules

- **Raw addresses/pointers:** never accept pointer-containing structures,
  `c30e_cctv_evidence` raw memory, process addresses, LLDB memory reads,
  pointer-sized opaque words or `address`/`pointer` fields. Layout descriptor
  offsets are file-relative integers only. Extraction safety attestation
  (`pointer_containing_structures_exported=false`,
  `process_addresses_exported=false`, `inferior_calls=0`, `inferior_writes=0`)
  is preserved as metadata assertion, not re-performed.
- **Model weights/activations/state:** never read GGUF/model files, tokenizer,
  weights, activations, KV cache, recurrent state, embeddings or memory dumps.
- **Prompts/generated content:** never read `prompt.txt`, `request.bin`,
  protocol payloads, generated output bytes/tokens, `protocol.raw/jsonl` or
  model response text. E1/scope context contains only counts/metadata, never
  text/token identities; token identity equivalence remains `UNAVAILABLE`.
- **Credentials/environment:** never read environment files, credentials,
  tokens, keys, proxy settings, process environment values or host config into
  output; exporter behavior must not depend on locale/timezone/HOME/proxy env.
  Diagnostics never echo arbitrary source content.
- **Arbitrary labels/text:** dynamic strings are limited to schema fields
  `schema_string`, `source_symbol`, `pipeline_label`, `source_rule`,
  `counter_name`, `unit`, `source`, `logical_name`/`instance` labels. Strict
  v1 requires printable ASCII matching a conservative allowlist
  `[A-Za-z0-9_.:+-]` within schema length (64 bytes, or 32 for unit/source;
  logical name ≤64 no `/`, `..` or leading dot; `schema_string` must equal the
  exact literal `c30e-cctv/v1`); control characters, non-ASCII, quotes,
  angle brackets, backticks and markup are rejected at decode. Even after
  allowlisting, all renderers MUST escape every dynamic value per context.
- **Malformed/hostile evidence:** every bytes/JSON input is untrusted. Enforce
  exact lengths, descriptor ranges/field order/uniqueness, alignment of
  offsets against declared constraints, integer range/sign checks, duplicate-
  key rejection in JSON, depth/string/key/count caps, strict UTF-8, no NaN/
  Infinity/floats, no shell/command interpolation, no `eval`/`exec`, no
  external entity parsing, no network or subprocess. Bound parsing loops and
  error-message size; report fixed error codes only. Reject, never repair/
  truncate/guess malformed or disallowed data.
- **Escaping per format:** JSON/JSONL via strict serializer with
  `allow_nan=false`, proper escaping of quotes/backslashes/control chars;
  Markdown as §7.3 with HTML/code/table escaping and no raw HTML; SVG/XML via
  full XML text/attribute escaping of `& < > " '`, no scripts/external refs;
  never construct markup by unescaped concatenation. B/C do not accept user-
  supplied templates.

### 9.3 Trust model and service boundary

- Validator classifications and attestations are **caller-supplied,
  unauthenticated assertions**; SHA-256 binding proves byte integrity relative
  to the supplied subject, not truth/authorship/authentication. Every output
  preserves `attestation_authority:"caller_supplied_unauthenticated"` and
  `caller_provenance_authentication: UNAVAILABLE`.
- No authenticated live inspection, no service/daemon/server, no listening
  socket, no HTTP/gRPC/Perfetto upload, no network module use and no new
  credential/authorization mechanism is added or assumed. The exporter is a
  local read-only CLI over explicit files; trust decisions remain with the
  caller/reviewer and the accepted recorder/validator.
- No output contains a "shareable" claim that drops privacy/provenance
  caveats; B/C/A/D all retain the privacy notice and limitations. There is no
  option to suppress limitations, strip historical roles, omit canonical
  unqualified masks, or recursively include a directory.

---

## 10. Qualification strategy, requirement-to-fixture matrix and controls

### 10.1 Committed evidence and fixture bases

E2.4 qualification MUST use retained committed evidence where appropriate and
may add bounded synthetic negative/edge fixtures in the separately authorized
E2.4 implementation path. Synthetic fixtures supplement — never replace or
stand in for — real retained evidence.

| Base | Committed location (repo-relative) | Relevant properties |
|---|---|---|
| 889-event genuine M5BR1 footage | `docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-20261217T180122Z/on-metal/` (`events.bin`, `manifest.bin`, `stats.bin`, `scope.bin`, `layout.json`, `metadata.json`) | 889 records = 729 TASK + 160 GPU; 32 commands (29 GEMV/3 MULTI), all five host stages observed, 16/forward, forwards 2/141; stats loss/flags zero; 64 MiB bound; does not provide GPU intervals/SCHEDULED/whole-request coverage |
| M5BR2 corrected canonical + historical/negative evidence | `docs/experiments/evidence/C30E_E2_3C1_M5BR2/run-20261217T215734Z/f01/` (`positive.log`, `model-free-fixture.log`, `historical-r6-regression.log`, `missing.log`, `task.log`, `parent.log`, `order.log`, `settlement.log`, `blob-identities.txt`) | 889 canonical `INDETERMINATE` mask 9 findings 332; 17 fixture `COMPLETE_FOR_PROFILE` findings 19; historical r6 regression; negative controls |
| 17-event model-free fixture | `docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-20261217T180122Z/model-free-extraction-r5/extracted/` and `fixture/` | 17 records = 12 TASK + 5 GPU; one forward 2; tasks 3/4/5/6 + GPU 7; parents 4→3, 5→4, 6→5; one five-stage command; byte-identical extracted/fixture records; no GPU time |
| M5BR1 historical validator iterations | `.../C30E_E2_3C1_M5BR1/run-20261217T180122Z/on-metal/validator-r1.log` … `r6.log` (`validator-final.log` = r6 bytes) | Preserved failures/iterations: r1/r2 INVALID (63 unqualified, 2,048 findings); r3 INVALID (9, 815); r4 INDETERMINATE (1, 811); r5 INDETERMINATE (1, 349); r6 COMPLETE_FOR_PROFILE (0, 329) |
| M5BR2 F02/matched execution records | `.../C30E_E2_3C1_M5BR2/run-20261217T215734Z/f02/`, `matched-comparison.json`, `on-metal/`, `off-metal/` | 12 protocol controls; matched output bytes/E1 accounting; no equivalence/overhead claim; context only, never camera validation replacement |
| Accepted capture/validator fixture sources | `tests/test_c30e_cctv_capture_fixtures.c` (t01–t55), `tests/test_c30e_cctv_validator.c` (v01+ including F01+ controls), `c/tests/validate_c30e_cctv_m5br2*.c`, historical verifier `c/tests/verify_c30e_cctv_m5br1.py` | Source-bound lifecycle/refusal/error/discard/MULTI/scope/identity/settlement/mutation coverage; immutable historical tools not modified |
| Retained evidence directory non-CCTV files | Same M5BR1/M5BR2 run trees (`prompt.txt`, `request.bin`, `environment.json`, protocol/logs/binaries) | Privacy negative-control discovery target: exporter must never open/copy these |

### 10.2 Requirement-to-fixture matrix

Each row is an acceptance obligation for E2.4B–D; the test harness must record
exact commands, hashes, exit statuses and outputs in a separately scoped new
evidence bundle, never modifying historical evidence.

| Req | Requirement | Primary fixture/evidence | Expected observable obligation |
|---|---|---|---|
| Q01 | Deterministic byte-identical A/B/C/D and `export_id` | 17 fixture + 889 raw + synthetic repeat | Same inputs under different cwd/temp/locale/env/time produce identical bytes/hashes; no generated timestamps/paths |
| Q02 | Authority binding and fail-closed classification | M5BR2 `f01/positive.log`, `model-free-fixture.log`; synthetic missing/duplicate/mismatch | Missing canonical => refusal; 889 canonical `INDETERMINATE` mask 9; 17 canonical `COMPLETE_FOR_PROFILE`; cross-subject attach fails; missing fields stay null/unknown |
| Q03 | Historical preservation/no r6 override | M5BR1 `validator-r1..r6.log`, M5BR2 `positive.log`, `historical-r6-regression.log` | All historical roles visible; r6 marked superseded/does-not-override; canonical remains INDETERMINATE mask 9; no output upgrades 889 |
| Q04 | Structural decode/portability/layout descriptor | 17 + 889 raw blobs; synthetic wrong endian/offset/size/count/truncated/padding | Exact counts/values match accepted facts; mismatches fail closed before output; no native struct layout assumption |
| Q05 | Integer fidelity and canonical encoding | 889 stats/large IDs + synthetic max-u64 task/timestamp/counter | 64-bit values exact decimal strings; no floats/rounding/scientific notation/JS truncation; JSON parses; sorted keys/LF |
| Q06 | Temporal non-fabrication | M5BR1 event 8 GPU and event 6 TASK; 17 fixture; synthetic absent/mutated time | Header timestamp labeled reservation; zero GPU fields unavailable; TASK elapsed labeled envelope; no duration/occupancy/GPU interval/SCHEDULED/critical path; C has no time axis |
| Q07 | Coverage/layer separation | 889 evidence + supplied scope context (3,902 E1 commands vs 32 admitted), 17 fixture, scope.bin | Six layers explicit; 16/forward/2 forwards/32 admitted/29 GEMV/3 MULTI counts correct; no coverage percentage; whole request unavailable; outside admission unobserved; loss not guessed |
| Q08 | Relationship semantics | 17 parent chain 4→3, 5→4, 6→5; 889 726 nonzero-parent TASK records of 729 (3 request-level); synthetic EDGE/inferred/missing/cycle | Parent containment separate from dependency; 726 parent-containing TASK records shown as containment only (counts are source-derived, not a validator verdict); no transitive closure/repair; inferred/unavailable stays so |
| Q09 | CPU/GPU lifecycle/refusal/error/discard/mutation | 17 + 889 five-stage chains; reuse fixture facts from capture tests t01/t13/t17/t30/t35–t55 and synthetic validated schema records | All TASK/GPU states distinct; ENCODE/COMMIT/COMPLETED/PUBLISHED/CONSUMED exact; no SCHEDULED invented; ERROR/REFUSED/DISCARDED/unknown/test-injected remain distinct; mutation/test fixtures never repair or promote success |
| Q10 | Conservation/stats verbatim, no second validator | 889/17 stats; synthetic nonzero loss/drop/saturated epoch and contradictory attestation | All 20 counters exact and all loss fields visible; exporter does not emit its own balanced/complete verdict; attestation contradiction preserved; 64 MiB/965/16/2/1 invariants displayed unchanged |
| Q11 | Privacy allowlist and no forbidden ingestion | Retained M5BR1/M5BR2 trees containing prompt/request/env/protocol/logs; synthetic hostile roles/labels | Exporter never opens forbidden files/unknown roles; outputs contain no prompt/generated bytes/weights/activations/addresses/env/credentials/log lines; allowlist enforced |
| Q12 | Hostile/malformed input | Synthetic malformed bytes/JSON (duplicate keys, depth, NaN/float, huge int, invalid UTF-8, control chars, traversal name, symlink) | Deterministic fail-closed errors, no crash/leak/partial target; no unsafe HTML/JSON/Markdown/XML output |
| Q13 | Bounded resources and output limits | Synthetic 65,536-record max/65,537 reject; near/over per-file and total caps; resource measurement | Caps enforced before/incrementally; memory/disk/RSS measured and reported honestly vs capture 64 MiB; over-limit fails with no output; runtime bounded |
| Q14 | Atomic publication and failure handling | Synthetic write/render/fsync failure injection, existing target, success path | Success publishes exactly four complete files atomically; any failure leaves no partial target/staging; target-existing refused without mutation |
| Q15 | Format contracts A/B/C/D | All positive/negative bundles above | A canonical schema complete; B required sections/escaping; C valid deterministic SVG no-time warnings/marks; D meta+one line per event order/refs; cross-format IDs/class/mask/limits/counts agree |
| Q16 | Traceability and immutable inputs | 17 + 889 + mutated copies | Every record_ref resolves to exact byte offset; grouped refs complete; inputs unchanged byte-for-byte; no output before successful validation/binding |
| Q17 | Boundary/noninterference | Static/runtime harness controls | No model launch, Metal execution, LLDB, network, live recorder access, subprocess debugger or protected-file modification; new tooling only in authorized paths |

### 10.3 Focused controls (minimum set)

E2.4B/C/D MUST implement and pass at least these focused controls, each with
explicit expected failure/success and deterministic diagnostics:

1. **Repeatability:** run twice/three times with changed cwd, temp output parent,
   cleared/set irrelevant locale/TZ/home/proxy env, different input file paths
   but same bytes; hashes of all four outputs and `export_id` identical.
2. **Attestation role controls:** (a) no canonical; (b) two canonical same;
   (c) two canonical conflicting; (d) historical attached as canonical; (e)
   subject `events`/`manifest`/`stats`/`scope` digest mismatch; (f) wrong run id;
   (g) unsupported validator contract/profile version; (h) unknown class/code;
   (i) missing findings_written/truncated kept null; (j) 17 COMPLETE attestation
   attached to 889 fails; (k) M5BR1 r6 supplied canonical is rejected or requires
   explicit external role correction—it must never silently override M5BR2.
3. **Layout/byte controls:** descriptor unknown/altered self-digest; wrong
   endian; offset/length outside record; overlapping/unknown fields; event_size
   header mismatch; payload family size mismatch; truncated record; trailing
   bytes; count not matching file length; count arithmetic at/over 65,536;
   pointer field in descriptor. All fail without output.
4. **Identity/order controls:** duplicate `(producer,sequence)` in bytes;
   non-monotonic order; timestamp sorted order differing from input order;
   missing/zero `task_id`/parent raw values. Exporter preserves raw records and
   input order, never dedups/sorts by timestamp; validator-attestation
   classification remains untouched (it is not re-validated).
5. **Temporal emission controls:** zero vs nonzero GPU host fields; all GPU
   fields zero except stage; `gpu_time_valid=1` artificially in synthetic valid
   descriptor data—exporter still does not compute GPU interval unless a future
   explicit output contract authorizes; `host_scheduled` zero/nonzero never
   creates SCHEDULED state; TASK elapsed zero/large remains logical envelope;
   missing clock domain/grade remains unknown/explicit. Verify no `dur`, `ts`,
   GPU start/end, occupancy or idle fields in SVG/A/B/D.
6. **Lifecycle/refusal mutation controls:** synthetic TASK states 1–11 and GPU
   states 1–9 including REFUSED reasons 0–7, ERROR/DISCARDED, CPU_DIRECT/
   CPU_RECOMPUTED/GPU_DISCARDED/GPU_COMPLETED and unknown code; verify labels
   exact, invalid/unobserved state not promoted, unknown stays unknown,
   test-injected flagged fixture-only, no settlement inferred from completion.
7. **Relationship graph controls:** parent nonzero/zero, EDGE observed=1/0,
   inferred/unavailable grade, self-link/cycle, missing endpoints; verify
   separate sections, no repair/closure/dependency derivation/critical path.
8. **Coverage/loss controls:** nonzero stats loss/drop/pending/abandoned and
   saturated header drop_epoch=255; missing scope file; contradiction between
   metadata/scope/scope_context; verify all raw values shown, unknown qualified
   loss not replaced by zero, no coverage percent, 3,902 vs 32 context stays
   separate.
9. **Privacy/escaping controls:** put sentinel secrets in forbidden files in
   same directory and confirm never read/absent from outputs/errors; try
   unknown role path to prompt/env; strings with `<script>`, `|`, backticks,
   `&`, quotes, newline/NUL/non-UTF8/oversize; malformed JSON duplicate key/
   depth/NaN/float; verify reject or safe encoding, no injection in Markdown/
   SVG/JSON; diagnostics contain no secret/path.
10. **Output limit/streaming controls:** synthetic max event count; near output
    cap per file/total; sparse/large legitimate content; verify incremental cap,
    fail-closed, no memory blowup; measure peak RSS/managed workspace and record
    method honestly.
11. **Atomicity controls:** pre-existing target; read-only parent/permission
    failure; injected failure in each renderer writer, fsync, rename; verify
    no target/partial files and staging cleanup; success contains exactly four
    files.
12. **Cross-format invariant checker:** independent test script parses A/D JSON/
    JSONL, checks B key sections/text/counts, parses SVG XML, checks export_id/
    class/mask/limitations/counts/record_refs all agree and every record ref
    offset resolves to exact source bytes; repeat across 889, 17, synthetic
    minimal/empty and failure cases.

### 10.4 Exact per-format acceptance obligations

**A (`footage.json`):** parse with strict JSON (no duplicate keys/floats unless
rejected by schema); canonical bytes satisfy sorted keys/separators/ASCII/LF;
every required top-level/record field present; all u64 fields decimal strings;
`export_id` matches deterministic computation; inputs match supplied digest/
length; canonical classification/mask exactly match attestation; historical
roles preserved; all fixed limitations present; every `record_ref` resolves;
no forbidden fields/strings. If any fail, A is not accepted.

**B (`review.md`):** contains all eight required sections and prominent
canonical classification/mask, unqualified dimension names, eligibility
UNKNOWN, six coverage layers, historical no-override warning, GPU no-time
warnings, fixed limitations; counts/values match A; safe escaping tests pass;
no raw HTML/links/scripts/unallowlisted content; deterministic hash across
repeat/locale/path. Abridged/label-only review is not acceptable for 889/17
qualification.

**C (`sequence.svg` default):** well-formed XML/SVG parse; contains export_id,
profile, canonical class/mask, required limitations and explicit "no time
axis/order lifecycle only" warning; no scripts/foreignObject/external href/
images/fonts/animation; no time-axis coordinates/durations/timestamps used as
position or fake `ts`; every event represented as an ordinal mark with
record_ref and observed state; GPU no SCHEDULED/idle/execution bars; all counts
and scope badges match A. Qualified `trace.json` mode MUST be refused absent
accepted clock qualification; if ever future-authorized, its own stricter
acceptance applies and is not claimed now.

**D (`ledger.jsonl`):** every line is a valid canonical JSON object; first
line `ledger_meta`; one observation line per input event in exact input order
with exact `record_ref`/byte offset/header/payload; task/relationship/GPU
semantics and unavailable fields match A; no derived intervals/critical path/
idle/wrong dependency; historical summary lines marked non-overriding;
limitations in meta; all records/values trace to source bytes. All four outputs
must pass simultaneously; partial acceptance of any format is not stage
acceptance.

### 10.5 No synthetic substitution / evidence discipline

Synthetic fixtures are permitted for negative, boundary, hostile and
lifecycle/refusal coverage, but real committed M5BR1 889-event footage, the
committed 17-event model-free fixture, M5BR2 corrected canonical/historical
logs and F01/F02 controls are mandatory evidence for positive qualification.
Do not synthesize a successful validator log, alter a historical log, rerun
M5BR2 negative controls into existing evidence, create model output, claim
new runtime execution, or replace missing real evidence with synthetic data.
Any new evidence bundle is additive in a newly authorized E2.4 path with exact
commands/digests/statuses and independent review. No self-acceptance.

---

## 11. Implementation decomposition E2.4B / E2.4C / E2.4D

These are proposed stages only; none is authorized or implemented by E2.4A.
Each stage requires a separate assignment and independent acceptance of its
predecessor. All proposed new code is standalone tooling under `c/tests/`
(no production linkage or `c/Makefile` change); exact filenames require that
stage's authorization. Existing files/evidence listed as protected below MUST
remain byte-for-byte unchanged.

### 11.1 E2.4B — Offline core, strict binding, structured A and ledger D

**Depends on:** independent acceptance of E2.4A, baseline/remote verification,
separate authorization. **Proposed additive paths (subject to assignment):**
`c/tests/c30e_cctv_export/` (Python package/CLI, stdlib only, no install),
`c/tests/c30e_cctv_export_descriptors/` (reviewed JSON layout descriptors),
`c/tests/test_c30e_cctv_export.py`, optional new reviewed attestation JSON
artifacts for retained logs/context, and `docs/experiments/C30E_E2_4B_WORKING.md`
plus a new scoped E2.4B evidence directory. Do not modify E2.4A contract text
except a separately authorized reviewed amendment; do not touch historical
evidence.

**Scope/deliverables:** CLI role allowlist/input resolver; digest/export_id
computation; canonical attestation/historical-role binding and fail-closed
gates; strict layout descriptor model and frozen descriptor(s) for accepted
M5BR1 logical extraction; structural decoder with checked arithmetic/caps;
common immutable interpretation model; evidence classes, temporal/relationship/
coverage/limitation model per §6; canonical A (`footage.json`) and D
(`ledger.jsonl`) renderers; streaming/capped staging writer (possibly atomic
publisher foundation); deterministic diagnostics; baseline unit tests for core
controls. No B/C UI renderers required yet; no network/model/LLDB/recorder.

**Acceptance gate (pending independent review):** baseline checks; only
authorized paths; static dependency audit (stdlib only, no production import/
link/network/subprocess forbidden); descriptor/decoder exact match on 17 and
889 committed blobs and structural failures; authority controls (missing/
duplicate/mismatch/17-vs-889/historical-r6 behavior); A/D deterministic
byte-identical repeats; integer/canonical/traceability checks; Q02–Q10 and
Q12/Q16 core subset passing; memory/limit measurements within proposed budgets
or explicit reported exception; historical evidence/protected files unchanged;
no claims beyond canonical attestation. Stop: baseline mismatch, protected-
change need, missing approved descriptor/attestation, resource budget failure,
any schema/validator/recorder change, or requirement for live/model/network.

### 11.2 E2.4C — Human review B, no-time visualization C and atomic four-file publication

**Depends on:** independent acceptance of E2.4B and separate authorization.
**Proposed additive paths:** extend `c/tests/c30e_cctv_export/` renderers/tests,
`c/tests/test_c30e_cctv_export_formats.py` (as authorized), optional C
fixtures; `docs/experiments/C30E_E2_4C_WORKING.md` and new scoped evidence.
Protected paths unchanged.

**Scope/deliverables:** Markdown B renderer with fixed template/context
escaping/no raw HTML/required notices; default deterministic no-time
`sequence.svg` C renderer with frozen layout/no scripts/XML escaping/events
represented; explicit refusal of `trace.json` without qualified clock
authorization; cross-format invariant checks (export_id/class/mask/limits/
counts/refs); atomic four-output staging/publication and failure cleanup;
format tests and full retained 889/17 output examples; privacy escaping tests.
No qualified Chrome/Perfetto implementation unless a separate future
assignment/decision D3 adopts it; no changes to A/D semantics without B review.

**Acceptance gate (pending independent review):** only authorized paths;
byte-identical deterministic A/B/C/D outputs on 17 and 889; all Q01–Q17
applicable controls especially privacy/escaping/atomicity/output caps; A/B/C/D
per-format obligations §10.4 pass simultaneously; M5BR1 889 canonical
INDETERMINATE mask 9 and historical r6 preserved; 17 separate COMPLETE; C
valid XML/no time axis/no SCHEDULED/GPU duration; B no unescaped content;
atomic failure leaves no target; inputs/historical evidence unchanged; no
self-acceptance. Stop on any format mismatch, escaping failure, partial publish,
need for clock/trace decision, dependency, or protected change.

### 11.3 E2.4D — Hardening, full qualification campaign and review bundle

**Depends on:** independent acceptance of E2.4C and separate authorization.
**Proposed additive paths:** new bounded tests/fixtures under authorized
`c/tests/`, a new scoped E2.4D evidence directory
`docs/experiments/evidence/C30E_E2_4D/run-<timestamp>` (new run only; never
alter prior evidence), and `docs/experiments/C30E_E2_4D_WORKING.md` plus
append-only handover entry if authorized. Protected paths unchanged.

**Scope/deliverables:** implement remaining §10 focused controls including
hostile/malformed corpus, max-count/output-cap tests, resource/RSS measurement
(with method), failure-injection atomicity, lifecycle/refusal/mutation and
relationship/coverage controls, deterministic fuzz-like bounded corpus (fixed
seed/corpus, no randomness in outputs), full Q01–Q17 matrix, cross-format
invariant checker, retained-evidence campaign, audit of no network/LLDB/model/
subprocess and protected paths, publish hashes/commands/results. No feature
expansion, no calibration/Perfetto, no optimization/C31/E2.5/runtime gate.

**Acceptance gate (pending independent review):** complete §10 matrix results
with exact commands/status/hashes; all positive real-evidence and negative
controls pass; resource budgets measured/reported honestly; output directories
atomic; privacy negative controls prove forbidden files unread; static/runtime
boundary audit proves no model/Metal/LLDB/network/service; protected files and
historical evidence unchanged; independent reviewer accepts/records residual
limits. Stop on any unresolved failure, need to weaken temporal/coverage/
privacy rule, budget exceedance without approved change, or protected change.
No self-acceptance; stop after E2.4D review before E2.5/E3/C31.

### 11.4 Protected paths and boundaries (all E2.4B–D)

Unless a later assignment explicitly authorizes a separate protected change
(not assumed here), no E2.4 stage may modify: `c/c30e_cctv_observer.[ch]`,
`c/c30e_cctv_validator.[ch]`, `c/c30e_cctv_capture.[ch]`, `c/c30e_cctv_capture.c`,
`c/qwen36.c`, `c/backend_metal.mm`, `c/colibri.c`, `c/Makefile`; existing
capture/validator/offline-qualification sources and scripts in `tests/` and
`c/tests/` (including `m5b_lldb.py`, `m5b_layout.c`, `verify_c30e_cctv_m5br1.py`,
`validate_c30e_cctv_m5br2*.c`, `test_c30e_cctv_capture_fixtures.c`,
`test_c30e_cctv_validator.c`, run scripts); all files under existing
`docs/experiments/evidence/C30E_E2_3*` and other historical evidence; existing
accepted docs/contracts except additive new E2.4 working records and an
authorized append-only handover entry. E2.4 code is test/tooling-only, not
linked into Colibri production or model binaries. No model weights, prompts,
request bytes, credentials or historical logs may be altered or regenerated.

---

## 12. Open architectural decisions and blockers

These require independent architectural disposition before or during the
named stage; E2.4A does not decide them silently.

| ID | Decision/blocker | Proposed disposition / impact |
|---|---|---|
| D1 | **How canonical/historical validator attestation JSON is authored from immutable validator executions/logs.** Retained `.log` files are human-display logs and do not record `findings_written`/`findings_truncated`; exporter must not parse arbitrary logs or invent fields. | Recommend approved explicitly reviewed attestation JSON artifacts bound by subject and source-artifact SHA-256, with absent fields `null`/unknown. E2.4B cannot claim complete structured findings/truncation from logs alone. Reviewer approval needed before qualifying retained 889/17 bundles; no validator rerun required/authorized. |
| D2 | **Acceptance of no-time SVG as justified C alternative vs requiring Perfetto/Chrome trace for E2.4.** Current evidence has no qualified clock/device semantics; forcing `ts` would fabricate time. | Recommend accepting deterministic `sequence.svg` as C for all current evidence and leaving `trace.json` blocked behind a future qualified-clock schema (D3). If reviewer requires a trace now, that is an unresolved blocker because no honest trace timestamp qualification exists. |
| D3 | **Qualified-time / Perfetto extension boundary.** No accepted clock calibration, device time conversion or field-level trace qualification policy exists; observer header explicitly defers them. | Keep out of E2.4B–D; default refusal of `trace.json` must be qualified. Any future extension needs separate evidence/contract/assignment and must still forbid SCHEDULED/GPU intervals/occupancy/fake conversion. |
| D4 | **Optional whole-request scope context (e.g. E1 3,902 commands vs camera-admitted 32).** E1 counts are not in camera `scope.bin`/events and raw logs are forbidden free text. | Recommend optional strict JSON `scope-context/1` supplied by reviewed artifact/digest, display-only, marked caller assertion; no raw E1 log ingestion. If rejected, outside-admission remains `UNOBSERVED` and 3,902 is explanatory context only, not an exported field. |
| D5 | **Frozen layout descriptor(s) authoring/review.** Existing `layout.json` has offsets/sizes but no typed portable descriptor; E2.4B must not derive from host structs at runtime. | Require committed reviewed descriptor(s) for accepted `arm64-darwin-c30e-cctv-v1-logical/1` (and separate review for any other ABI). This is an E2.4B authorization prerequisite; mismatch/unknown rejected. |
| D6 | **Historical attestation subject binding without embedded digests.** M5BR1 r1–r6 logs bind by caller role/artifact digest, not self-authenticating evidence digests. | Recommend explicit historical attestations with subject digest asserted by caller, preserved separately and never canonical/overriding; document unauthenticated status. No retroactive edits to historical logs. |
| D7 | **Further redaction of schema identifiers (`os_tid`, `omp_worker_id`, request/capture/run IDs).** These are fixed schema values, not addresses/secrets, and may support worker/identity traceability. | Recommend default preserve allowlisted scalar values (no raw pointers/addresses); redaction would alter evidence and require a documented deterministic policy. Privacy reviewer should confirm whether TID/IDs need optional redaction profile. |
| D8 | **Exact offline resource budgets and Python baseline accounting.** Proposed 16 MiB managed workspace, 128 MiB RSS observation gate, 256 MiB total output cap vs unchanged 64 MiB capture ceiling. | Approve or adjust explicit offline budgets; never claim exporter runs within capture 64 MiB or use capture budget; report actual measurements in E2.4D. |
| D9 | **Structured findings detail in A/D.** Retained logs contain finding lines, but raw-line parsing is not allowed and schema v1 by default carries counts/status only. | Recommend A/D include findings detail only when a reviewed structured attestation supplies bounded allowlisted findings; otherwise `findings_detail_available=false` and counts/null truncation preserved. |
| D10 | **Root-parent and validator profile environment display.** Raw `parent_task_id=0` has no universal sentinel meaning; accepted 17/889 profiles declare roots via validator setup not currently carried in attestation JSON. | Recommend exporter displays raw value caveat and lists supplied provenance/profile assertions only if extended attestation schema explicitly includes reviewed sanitized profile flags (e.g. parent absence mode/coverage). Do not infer roots. Extension needs contract review. |
| D11 | **Multi-run/evidence directory handling.** Retained run directories contain several subjects (889 on-metal, 17 extraction, historical logs, non-evidence). | Recommend one declared run/bundle per export with explicit role files; no directory ingestion. Separate exports for 889 and 17; historical artifacts referenced via attestations only. |
| D12 | **Proposed tooling location and file naming.** No existing `tools/` or `scripts/` directory; Python qualification scripts live under `c/tests/`. | Each stage assignment should authorize exact additive paths under `c/tests/` (or another reviewer-chosen test-only location) and test invocation; no production Makefile/build changes. |

**Hard blockers before implementation:** independent acceptance/authorization
of E2.4A; approved D1/D5/D2/D11 dispositions for the retained bundles;
resource/privacy budgets confirmed; no authorized modification of protected
paths/schema/validator/recorder. No model launch, Metal execution, LLDB, new
service, optimization, C31 or self-acceptance is authorized at any E2.4 stage.

---

## 13. E2.4A completion record and stop point

- Baseline verified before work: local HEAD, tracking
  `fork/feature-C30E-CCTV` and actual `git ls-remote fork
  refs/heads/feature-C30E-CCTV` all
  `0d916df1fdf9912cd6bdfd71dcae90344d0b7164`.
- Only authorized tracked changes: this new contract document and an
  append-only handover entry in `docs/sessions/COLIBRI_SESSION_HANDOVER.md`.
- No production source, recorder, schema, validator, capture adapter, existing
  qualification tooling, build file, model, or historical evidence was changed.
  No model/Metal/LLDB/network execution or validation rerun was performed.
- This is a **PROPOSED ARCHITECTURE ONLY** record. It is not independently
  accepted and does not authorize E2.4B/C/D, E2.5, E3, E4 or C31.
- **STOP for independent architectural review.** Required disposition includes
  §12 decisions/blockers (especially canonical attestation authoring, SVG
  alternative vs trace, qualified-time gate, optional scope context, layout
  descriptor approval and offline resource budgets) before any implementation
  assignment.

---

## Appendix A — Retained digest and historical binding facts used in this contract

**M5BR1 889-evidence blobs (canonical subject):**

| File | Bytes | SHA-256 |
|---|---:|---|
| `on-metal/events.bin` | 455,168 | `34905ef249996d6dc4f1a2bb51782781e819ae6320c2a0225059ce334e45856f` |
| `on-metal/manifest.bin` | 120 | `d98abf19308f00a249618bab9bec88cda864b5864b9d9a5a366e7020b4266300` |
| `on-metal/stats.bin` | 160 | `268327e5fdfae8f1912a6ee3105038be5fc0f57661557047445b9aae9841bc0f` |
| `on-metal/scope.bin` | 36 | `01367350b6b6b8a75c6199dcd23c16ac8d186f6c4afb9c519b431ec74c6d5249` |
| `on-metal/metadata.json` | 961 | `11a527b4a3e2cacf21888313e4b9da1c97c7ef7508225cf6f7a073a044040a77` |

**Canonical/historical attestation source artifacts:**

| Artifact | Bytes/status | SHA-256 / result |
|---|---|---|
| M5BR2 `f01/positive.log` (canonical for 889) | 26,445; `VALIDATOR mode=positive api=OK class=INDETERMINATE dims=63 unqualified=9 implemented_valid=0 complete=0 findings=332` | `ea2598cb35719c163bfc7f814d1fb20a51d868b64961a742a6122ffdcfd80754` |
| M5BR2 `f01/model-free-fixture.log` (canonical for 17 only) | 1,732; `VALIDATOR api=OK class=COMPLETE_FOR_PROFILE dims=63 unqualified=0 implemented_valid=1 complete=1 findings=19` | `7ed415adac9d487e779a7c52182728c2e14329966945d19b0b406da971462117` |
| M5BR1 `validator-r1.log` (historical) | INVALID; unqualified 63; findings 2048 | `bb41a2af725e5fc7ae3d93637ce1be08fd14b720603c30806b2b2d4993b23889` |
| M5BR1 `validator-r2.log` (historical) | INVALID; unqualified 63; findings 2048 | `1a906f2a0b2f2cf45a2f8de312e768ad8208e42f233330e104acdb903cb271e4` |
| M5BR1 `validator-r3.log` (historical) | INVALID; unqualified 9; findings 815 | `b40e1f16b0ec390faa3a82eb718b504301b054162c062bb9cde9745a40042693` |
| M5BR1 `validator-r4.log` (historical) | INDETERMINATE; unqualified 1; findings 811 | `2e89d3ec8f7b474b167ad1372b52e85ad2dc8820df86a17ea13f9b1081ba29a4` |
| M5BR1 `validator-r5.log` (historical) | INDETERMINATE; unqualified 1; findings 349 | `12ebd89fd499dccc789607ac848bbb139549f04f03f3a32658aa1ef952626def` |
| M5BR1 `validator-r6.log` (historical; `validator-final.log` identical bytes) | COMPLETE_FOR_PROFILE; unqualified 0; findings 329 | `8fdb78007b0d1ae6951e2f9f316dffb9dd3818a03dc248a5e332bcd43b811bf8` |

**17-event fixture extracted blobs:** `events.bin` 8,704 bytes SHA-256
`6c71324895c83c0447f3d3b6bc7baa45686bd0c21d8f787dd5a32f6e15fba51e`;
`manifest.bin` 120 bytes SHA-256
`958087cfa9c3325de46702e24423531d0424b74efac4880ff0bdc4b4f75443c0`;
`stats.bin` 160 bytes SHA-256
`1323882e7cdcf8a2258b08ff11f3f76146ced8ffe5d620e4e8f7cad8333a5d30`;
`scope.bin` 36 bytes SHA-256
`cc22b120de915c55e60f7690feff77ad9832563733451ede6194f6bc993f092d`.
Git blob IDs preserved from M5BR2 F01: manifest
`a5171fd52892d88adf35139c9b122757a3a6dddf`, stats
`b0e443dd8bf169438d92f920e77541c900a0b741`, events
`1e147c3c941f4db2e8435f251012fc95b00e55d5`.

**Key retained values used in examples/assertions:** M5BR1 run
`e85399eacdd840f6b0545c81f7274c25`, capture
`a6c13a5c32bc4e469b0dc3aee9542bf9`, request
`3b4eb439437341eba8303a1de4b554de`; stats
attempted=accepted=committed=collected=889, all loss/drop/abandoned/pending/
owner/shutdown-refusal counters 0, registrations=attempted=1; scope version 1,
profile 1, intentional_exclusions `0x1f`, forward limit 2, selected count 2,
IDs `[2,141]`, opened/closed 1/1, disposition 5 (CLOSED), unexpected_loss/
timing_unavailable/observation_failure 0; allocation bound 1,581,712 bytes
(recorder 524,432; sink 523,776; context 8,864; evidence 496).

---

# Appendix B — Binding independent review amendment (E2.4B)

**Status: BINDING CORRECTION TO THE E2.4A ARCHITECTURE.** This appendix is
append-only. It records the independently reviewed disposition of E2.4A and
overrides any contradictory example, field label or wording in §§1–13 and
Appendix A. Branch/baseline for the amendment and its E2.4B implementation:
`feature-C30E-CCTV` at `dbaa447133778f57ef551766f0105dfe98fde3e2`, verified
locally, at the tracking reference and at actual
`git ls-remote fork refs/heads/feature-C30E-CCTV` before work. The architecture
is accepted subject to F01–F06; D1–D12 are accepted with the dispositions in
§3 of the E2.4B assignment.

## B.1 F01 — Findings count semantics (corrected)

The validator driver `c/tests/validate_c30e_cctv_m5br2.c:206-212` prints
`findings=%zu` from `report.findings_written`, not `findings_total` and not
`findings_truncated`. `c/c30e_cctv_validator.c:1196-1212` shows that
`findings_total` is incremented for every finding and `findings_truncated` is
set when the retained-capacity copy is full; neither value is printed by the
driver. Consequently, for every retained log the only directly established
structured value is **`findings_written`**:

| Subject / artifact | `findings_written` | `findings_total` | `findings_truncated` |
|---|---:|---|---|
| M5BR2 `f01/positive.log` (889 canonical) | 332 | null / UNAVAILABLE | null / UNAVAILABLE |
| M5BR2 `f01/model-free-fixture.log` (17 canonical) | 19 | null / UNAVAILABLE | null / UNAVAILABLE |
| M5BR1 `validator-r1.log` (historical) | 2,048 | null / UNAVAILABLE | null / UNAVAILABLE |
| M5BR1 `validator-r2.log` (historical) | 2,048 | null / UNAVAILABLE | null / UNAVAILABLE |
| M5BR1 `validator-r3.log` (historical) | 815 | null / UNAVAILABLE | null / UNAVAILABLE |
| M5BR1 `validator-r4.log` (historical) | 811 | null / UNAVAILABLE | null / UNAVAILABLE |
| M5BR1 `validator-r5.log` (historical) | 349 | null / UNAVAILABLE | null / UNAVAILABLE |
| M5BR1 `validator-r6.log` (historical) | 329 | null / UNAVAILABLE | null / UNAVAILABLE |

All §5.3/§7.7/Appendix A phrases "findings=N" are re-read as
`findings_written=N`. Exported attestation `result` MUST use the field name
`findings_written` with that value; `findings_total` and `findings_truncated`
MUST remain `null` with reason `UNAVAILABLE_NOT_PRINTED_BY_DRIVER`. No field is
invented from the display label. Structured findings detail is included only
when a reviewed structured attestation supplies it (D9); none is claimed for
retained logs.

## B.2 F02 — Source artifact length (corrected)

`docs/experiments/evidence/C30E_E2_3C1_M5BR2/run-20261217T215734Z/f01/positive.log`
is **26,445 bytes**, independently verified both on disk and from the
committed tree, with SHA-256
`ea2598cb35719c163bfc7f814d1fb20a51d868b64961a742a6122ffdcfd80754`. The
34,600-byte value in the §5.3 illustrative attestation was wrong; every
illustrative attestation and example is corrected to 26,445. The 17-event
source log is 1,732 bytes, SHA-256
`7ed415adac9d487e779a7c52182728c2e14329966945d19b0b406da971462117`.

## B.3 F03 — Distinct identities (corrected)

Independently decoded from the retained 889-event `events.bin`:
729 TASK-family records, 160 GPU-family records, **243 distinct TASK-family
task IDs**, **32 GPU command task IDs**, and **275 distinct task IDs across
the two families** (no overlap). TASK-family identities, GPU command
identities and whole-request computational activity are different populations.
The exporter MUST NOT conflate them or present 275 as a count of request work:
the eligible camera scope declares 32 admitted commands (16 per forward),
while E1 whole-request context (3,902 actual commands) is external caller
assertion only. 726 of the 729 TASK records carry a nonzero parent value; this
is containment, not dependency.

## B.4 F04 — Temporal numerical correction

The §2/F4 and §7.7 wording that placed the event-8 recorder reservation
timestamp before the COMPLETED host value is wrong. Verified values:
recorder reservation `686161173101000` ns, `host_encode_ns`
`686161122237000` ns, `host_completed_ns` `686161173098000` ns. The
reservation value is **3,000 ns later than the host COMPLETED value**, not
between ENCODE and COMPLETED. This is direct evidence that the header
`timestamp_ns` is a recorder reservation stamp and must never be used as an
operation timestamp, stage timestamp, ordering key or interval endpoint. Host
lifecycle fields are host observations only; GPU device intervals and qualified
clock error remain UNAVAILABLE.

## B.5 F05 — Metadata compatibility (reconciled)

The retained bundles expose two distinct JSON structures. `metadata.json`
contains `format`, `boundary`, `host_monotonic_ns`, extraction/accounting
fields and finalization flags; `extraction.json` contains `serialization`,
`pointer_containing_structures_exported`, `process_addresses_exported`,
`host_monotonic_ns`, `inferior_calls`, `inferior_writes`, `event_count` and
`events_size`. Neither file is a schema dump, and no field is required from
one merely because it appears in the other.

| Category | Fields (accepted retained profile) | Exporter handling |
|---|---|---|
| Recognized input + exported | `format`; `event_count`, `events_size`, `quality_status`, `events_drained`, `emission_attempts`, `emission_refusals`, `aggregate_allocation_bound`, `recorder_allocation_limit`, `recorder_allocated_bytes`, `sink_allocation_bytes`, `context_allocation_bytes`, `evidence_allocation_bytes`, `collect_calls`, `cleanup_error_mask`, `request_sequence`, `forward_id`, `task_id`, `final_snapshot_available`, `abandoned`, `emission_loss`, `collection_failure`, `sink_overflow`, `discarded_events`, `cleanup_failed`, `capture_id_hex`, `snapshot_run_id_hex`; `inferior_calls`, `inferior_writes` | Strict type/range/hex validation; exported verbatim as caller-supplied extraction metadata, no semantic upgrade. `format` (or `serialization` in `extraction.json`) must equal `c30e-m5br1-logical-evidence-v1`. |
| Recognized but intentionally discarded | `boundary` (free-form prose), `host_monotonic_ns` (host clock sample, not an operation time) | Accepted as recognized input, never copied into any output; recorded in the compatibility report as discarded. |
| Recognized only in optional `extraction.json` | `pointer_containing_structures_exported`, `process_addresses_exported` | If supplied, must be boolean `false`; exported as a *caller assertion* about the extraction, never re-performed or treated as authentication. Never required from `metadata.json`. |
| Unknown / forbidden | any other key, nested object, list, float, NaN, string outside fixed allowlisted field | Fail closed with a deterministic error; never copied through as opaque text. |

`quality_status`, `abandoned`, `emission_loss`, `collection_failure`,
`sink_overflow`, `discarded_events`, `cleanup_failed`,
`final_snapshot_available`, `inferior_calls` and `inferior_writes` are
numeric/finalization values and MUST be preserved exactly as recorded,
including nonzero values. Only the two pointer/process-address booleans in the
optional `extraction.json` are constrained to `false`; an unexpected value is
a privacy refusal, not a reason to reject legitimate finalization evidence.
Both retained positive bundles (889 on-metal and 17 extracted) are compatible
with this projection; exact field sets are recorded in the E2.4B evidence
manifest.

## B.6 F06 — Authority and digest binding (corrected)

An explicit role name, a digest computed by the exporter at runtime, or a
caller label is **integrity evidence only, not approval or authentication**.
E2.4B therefore uses reviewed, pinned artifacts:

1. A frozen layout descriptor with **no embedded self-digest**, plus a detached
   SHA-256 file. Its byte digest is pinned in a reviewed bindings artifact.
   Field offsets, widths, signedness, enum domains, sizes, ABI, endianness,
   schema revision and approved subject/profile are declared in the descriptor
   and independently checked in tests against values derived from
   `c/c30e_cctv_observer.h`, `c/c30e_cctv_capture.h` and retained
   `layout.json`. Altering descriptor content and recomputing its detached
   digest MUST still fail because the bindings pin is unchanged.
2. Reviewed structured validator attestation artifacts for the 889 subject
   (canonical M5BR2 F01 result) and the independent 17 subject (canonical
   `COMPLETE_FOR_PROFILE` result), plus distinct historical artifacts for
   M5BR1 r1–r6. Each artifact pins `attestation_id`, `subject_id`, `role`,
   source-log logical name/byte length/SHA-256, subject blob digests and the
   corrected F01 result fields.
3. A reviewed bindings artifact, itself pinned by a detached digest and a
   constant in the exporter, that enumerates the approved descriptor digest,
   each subject's expected blob digests/counts, the single approved canonical
   attestation digest per subject, and the approved historical/context digests.
   The exporter accepts an attestation only if its content digest and role are
   pinned for the selected subject and its subject digests equal the supplied
   files. A self-computed digest cannot add a new subject or role.

For the 889 subject, an attempt to relabel historical M5BR1 r6 as canonical
MUST fail (`UNPINNED_ATTESTATION` / `PINNED_ROLE_MISMATCH`) even though its
displayed class is `COMPLETE_FOR_PROFILE`; r6 remains visible only as a
historical, non-overriding artifact. The 17 subject retains its independent
`COMPLETE_FOR_PROFILE` disposition and cannot be attached to 889 bytes. A
SHA-256 binding proves byte equality with a pinned subject, not cryptographic
authentication of the validator or caller; every output preserves
`caller_supplied_unauthenticated` and
`caller_provenance_authentication: UNAVAILABLE`.

## B.7 Approved decision dispositions incorporated

D1 reviewed structured attestations; D2 no-time ordinal SVG deferred to E2.4C;
D3 qualified-time/Perfetto deferred; D4 optional whole-request scope context
as explicit external caller assertion; D5 reviewed frozen descriptors with
independent offset/type/size verification; D6 non-overriding historical
attestations; D7 preservation of allowlisted scalar identifiers under a
source-bound label policy (arbitrary text and printable-character filtering
alone are not privacy proof); D8 bounded offline budgets scoped to the accepted
965-event profile, with managed workspace target 16 MiB, separately observed
process RSS against 128 MiB, bounded output sizes, and the unchanged 64 MiB
capture ceiling; D9 structured findings only when reviewed; D10 parent identity
is not dependency/temporal order; D11 one selected subject, no recursive
ingestion; D12 standalone Python 3 stdlib tooling under authorized test paths,
no production linkage.

E2.4B publication is exactly `footage.json` and `ledger.jsonl` in one atomic
publication unit; the four-format obligation remains E2.4C. No model launch,
Metal execution, LLDB, network, production modification, E2.4C/D, optimization,
C31 or self-acceptance is authorized by this amendment.
