# C30E E2.4B — Canonical Footage Decoder and Structured Export (working record)

**Status: IMPLEMENTED FOR INDEPENDENT REVIEW — no self-acceptance.** This is the
E2.4B deliverable only. E2.4C Markdown/SVG rendering, E2.4D hardening, E2.5,
E3, C31, optimization, model launch, Metal execution and LLDB are not
authorized here.

**Baseline verification:** before any change, local HEAD, tracking
`fork/feature-C30E-CCTV` and actual
`git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`dbaa447133778f57ef551766f0105dfe98fde3e2`.

## 1. Binding review amendment disposition (F01–F06, D1–D12)

The append-only Appendix B of
`docs/experiments/C30E_E2_4A_FOOTAGE_EXPORT_CONTRACT.md` was written before
implementation. Dispositions:

- **F01:** the driver prints `report.findings_written`; retained attestations
  use `findings_written` (889: 332; 17: 19; r1–r6: 2048/2048/815/811/349/329)
  with `findings_total=null` and `findings_truncated=null`, reason
  `UNAVAILABLE_NOT_PRINTED_BY_DRIVER`. No field is inferred from a display
  label.
- **F02:** `f01/positive.log` independently verified at 26,445 bytes, SHA-256
  `ea2598cb35719c163bfc7f814d1fb20a51d868b64961a742a6122ffdcfd80754`;
  illustrative 34,600 corrected.
- **F03:** 889 subject decoded as 729 TASK + 160 GPU records, 243 TASK-family
  task IDs, 32 GPU command task IDs, 275 distinct IDs across families,
  726 parent-bearing TASK records, 32 commands (29 GEMV / 3 MULTI). These are
  distinct populations; whole-request E1 context remains external assertion.
- **F04:** recorder reservation `686161173101000` ns is 3,000 ns **later**
  than the COMPLETED host field `686161173098000` ns; the header is a
  reservation stamp, never an operation interval endpoint.
- **F05:** `metadata.json` / `extraction.json` fields are classified as
  recognized+exported, recognized+discarded (`boundary`, `host_monotonic_ns`),
  optional-extraction-only pointer safety assertions (must be `false`), or
  unknown/forbidden. Nonzero finalization values remain valid recorded data.
- **F06:** descriptor and attestations are reviewed pinned artifacts with
  detached digests and a bindings artifact pinned by a code constant. Pins are
  integrity bindings, not cryptographic authentication. Historical r6 cannot
  be relabelled canonical; 17 retains independent COMPLETE_FOR_PROFILE.
- **D1–D12:** implemented as approved; in particular D12 stdlib-only Python
  test tooling, D8 bounded 965-event profile, D7 source-bound label policy,
  D4 optional caller-assertion scope context, D2/D3 deferred.

## 2. Authorized implementation files

All new code is standalone, offline, stdlib-only and test/tooling-only:

- `c/tests/c30e_cctv_export/` — `contract.py`, `descriptor.py`, `inputs.py`,
  `decode.py`, `model.py`, `render.py`, `cli.py`, `qualify.py`, package
  entrypoints.
- `c/tests/c30e_cctv_export_descriptors/` — frozen descriptor (no embedded
  self-digest) and detached `.sha256`, reviewed canonical/historical
  attestation artifacts, optional scope context, `bindings.json` + detached
  digest, and `build_pins.py` regeneration helper.
- `c/tests/test_c30e_cctv_export.py` — focused control suite (44 controls).
- `docs/experiments/evidence/C30E_E2_4B/run-20261218T005619Z/` — retained
  exports, control/resource reports and evidence manifest.
- This working record, the E2.4A appendix, and an append-only handover entry.

No production source, Makefile, recorder, schema, validator, capture adapter,
existing qualification tool, historical log/blob, model, prompt, request or
credential was modified. No external dependency or production linkage was
added.

## 3. Architecture actually implemented

Explicit roles → strict JSON/length/digest gates → pinned descriptor and
attestation bindings → bounded structural decode → one immutable model → two
renderers (`footage.json`, `ledger.jsonl`) → cross-output invariant check →
staged write with fsync → atomic directory rename. Failures remove staging and
leave no target. There is no B/C renderer, no second validator, no semantic
reclassification, no time-axis/trace output and no recursive directory input.

`footage.json` carries `schema=c30e.cctv.footage-export/1`, `export_id`,
verbatim attestation result with F01-corrected fields, historical roles,
stats/manifest/scope/metadata projections, six coverage layers, record-level
refs (`role`, `record_index`, `byte_offset`, `byte_length`), parent containment
separated from dependency edges, fixed limitations and resource accounting.
All u64/i64 values are decimal strings; there are no floats and no generated
timestamps/paths/host information. `ledger.jsonl` has a `ledger_meta` line, one
line per input event in input order, and non-overriding historical summary
lines.

## 4. Pinned bindings and digests

| Artifact | Byte length | SHA-256 |
|---|---:|---|
| descriptor `c30e-cctv-v1-arm64-darwin-logical.json` | 11,387 | `1be2f7d300eabc75c7e81813958cdc4d1ecd0cc8190dadd7b455aa5fa8527316` |
| `bindings.json` | 3,162 | `5624c55912a4b9207fd4f5224e834531a724dc9c36043037f6948f3692b064b5` |
| canonical 889 attestation | 1,379 | `1dfe67932897ce7417ddcdec003f604d276af76ad3c76a0fead6c91f61f4b76b` |
| canonical 17 attestation | 1,306 | `cf9c5702d21a94c31d75e3b44d134e8965d70f7db53a776ebc84081ee8a978f8` |
| scope context (optional, caller assertion) | 468 | `e8ea3489090d2610a7bae698859f71dd30a0bafa7ae729aec154f59eb88d30e5` |

The exporter requires `bindings.json` SHA-256
`5624c55912a4b9207fd4f5224e834531a724dc9c36043037f6948f3692b064b5` from the
reviewed code constant, the matching detached digest, a matching descriptor
pin/detached digest, exact subject blob digests, and one approved canonical
attestation digest per subject. Altering descriptor content and recomputing
its detached digest still fails at the bindings pin.

## 5. Qualification and publication results

Evidence directory:
`docs/experiments/evidence/C30E_E2_4B/run-20261218T005619Z`.

- **Controls executed: 44. Passed: 44. Failed: 0.** Results:
  `control-results.json` SHA-256
  `7e05791b1be8ee0916ae1e843cda8359796ea00f3f64de0de3de53efe54029c0`.
- 889 export: `export_id=1b0f275c8be4fa6f2cc78b9af1ae452ef0e04cad384d5ccc54d3237d8fadddc7`,
  `footage.json` 1,568,081 bytes SHA-256
  `9b117f4c73cb4e7512e5078c71e2dc3468e87bcb7af38ff7e2da56431db0db6f`,
  `ledger.jsonl` 1,586,644 bytes SHA-256
  `aa081f816d726a4c0c3dab4e299ac0a001c524052a8d1fc37e48e1e8a390e41f`.
  Canonical `INDETERMINATE`, mask 9, 6 non-overriding historical attestations,
  889 records and ledger line count 896 (meta + 889 events + 6 history).
- 17 export: `export_id=88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200`,
  `footage.json` 40,027 bytes SHA-256
  `707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc`,
  `ledger.jsonl` 33,015 bytes SHA-256
  `b11a07487b14415bf42f00554b6d8bfbd893243cd9158e103d08a33b219b783e`.
  Independent canonical `COMPLETE_FOR_PROFILE`, 17 records, no historical
  entries.
- Evidence manifest: `evidence-manifest.json`; resource report:
  `resource-report.json` SHA-256
  `f9df199efb0d417fe3ba921712bc19274b93d10521f73db5208ced597fc0d1d3`.

Coverage areas: exact record/byte-offset reconciliation; descriptor offset/ABI/
range and recomputed-self-digest refusal; truncated/missing/trailing/schema
failures; duplicate keys, NaN/float and hostile labels; u64 boundaries;
missing/conflicting/cross-subject attestations; r6 canonical substitution
refusal; metadata projection on both retained bundles; pointer-flag refusal
without rejecting finalization values; timing non-fabrication and forced
`gpu_time_valid` non-upgrade; parent-containment vs dependency; refusal/fallback/
discard/error/settlement; verbatim loss/conservation fields; privacy role
refusal; repeatability; count/output caps; atomic failure and existing-target
refusal; and static no-network/no-debugger/no-production-linkage audit.

## 6. Resource observations

Peak child-process RSS observed with `resource.getrusage(RUSAGE_CHILDREN)` after
the two subprocess CLI exports: **41,680,896 bytes**, below the 128 MiB target.
Managed workspace estimate maximum **1,952,896 bytes**, below the 16 MiB
target (fixed per-record estimate, not a process-RSS measurement). Largest
single output 1,586,644 bytes, below the 128 MiB per-file cap. The capture
64 MiB ceiling remains unchanged and is not treated as an exporter budget; RSS
includes interpreter/OS baseline.

## 7. Limitations and stop point

Preserved without change: 965-event allocation plan, 16 commands per eligible
forward, two-forward limit, single producer, 64 MiB capture ceiling,
INDETERMINATE production classification with mask 9 (`IDENTITY|RELATIONSHIP`),
GPU device intervals and qualified clock error UNAVAILABLE, SCHEDULED
UNAVAILABLE, per-dispatch MULTI chains UNAVAILABLE, complete request coverage
UNAVAILABLE, critical-path eligibility UNKNOWN and recoverable-time eligibility
UNKNOWN. Parent identity is not dependency or temporal order; logical task
envelopes are not occupancy; no idle/core/utilization/causal/optimization
claim is made. Attestations are unauthenticated caller assertions bound by
integrity digests only. No structured findings detail is exported because no
reviewed structured findings artifact exists.

Only two files are published per export; the four-format atomic obligation is
E2.4C. **STOP for independent review** of implementation, pinned artifacts,
controls and evidence. No self-acceptance, E2.4C/D, E2.5, E3, C31 or
optimization is authorized.
