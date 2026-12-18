# C30E E2.5 — Integrated Deterministic Observer Qualification (working record)

**Status: QUALIFIED ON THE RECORDED EVIDENCE — awaiting independent E2.6 review. No self-acceptance.**

**Authorized baseline:** `23c7c02e016de9b2dc133486b46dab5952c4bf75`.
Verified before modification: local HEAD, tracking ref `fork/feature-C30E-CCTV`
and actual remote `git ls-remote fork refs/heads/feature-C30E-CCTV` were all
`23c7c02e016de9b2dc133486b46dab5952c4bf75` on branch `feature-C30E-CCTV`.

**Tested implementation commit:** `64a1d0b3ab8c5c43dc1211b274774a2e2e452b4e`
(committed and pushed, then qualified from an isolated checkout; HEAD,
tracking ref and actual remote all matched this commit at qualification time).
This supersedes the earlier `f11fa4bd` implementation, which was qualified but
carried the E2.5-F01 evidence-checksum defect recorded in §9.
**Evidence-only publication commit:** the separate documentation/evidence commit
containing the finalized results below and the append-only handover §70/§71
entries; it is not part of the tested implementation.
**Qualified evidence directory:** `docs/experiments/evidence/C30E_E2_5/run-20261218T121000Z/`.
**Retained negative evidence:** `docs/experiments/evidence/C30E_E2_5/run-20261218T120000Z/`
(E2.5-F01 reproduction; not overwritten).

This is additive qualification work only. No new observer, recorder, validator,
exporter, descriptor, authority pin or production behavior is introduced. No
model launch, Metal dispatch, device-loss test, LLDB, network, live service,
clock calibration, optimization, E3, C31 or runtime KV observation occurred.
Accepted E2.1–E2.4 findings are not reopened without new, concrete evidence of
a material integration defect; none was found.

---

## 1. Continuity and accepted baseline

Local HEAD, the tracking ref and the actual remote HEAD were verified equal to
the authorized baseline before any change. The independent E2.4 acceptance is
taken as established (63 committed files, 231/231 passing controls, 25/25
reconciliation for both subjects, 14/14 manifest entries, closure of the
remaining campaign-authority findings, all eight accepted hashes, both export
identities and protected-path preservation). The tested E2.4 implementation
commit was `702cbbaf`; the final evidence publication commit is `23c7c02e`
(the authorized baseline here).

Read and reconciled: the session handover, the CPU/Metal execution surveillance
master, the preinstallation observer contract, the E2.3 production-observer
integration plan, the accepted recorder/validator/camera/export contracts and
the accepted E2.4DR1R1 working record. Latest accepted dispositions were used
to interpret historical proposals; no historical stop or superseded finding
was revived.

## 2. Source-grounded requirement-to-evidence matrix

Each obligation is bound to a source/contract location and to exact accepted
evidence, and classified into one tier:

- `QUALIFIED_BY_ACCEPTED_EVIDENCE` — exact obligation already qualified and reused.
- `QUALIFIED_BY_NEW_INTEGRATED_FIXTURE` — newly exercised by the E2.5 integrated campaign.
- `EXPLICIT_SUPPORTED_PROFILE_LIMITATION` — accepted profile declares the dimension unavailable.
- `DEFERRED_TO_AUTHORIZED_RUNTIME_GATE` — requires separately authorized E3 runtime qualification.
- `BLOCKED` — none here.

### A. CPU execution and logical task relationships

| ID | Obligation | Source / contract binding | Evidence binding | Tier |
|---|---|---|---|---|
| A01 | CPU-only execution; logical CPU adapter observation | master §§1,5; E2.3 plan §§2,6 | typed CPU camera fixtures (M1/M4), C30d r2 19-region ledger, M5BR2 OFF/ON matched outputs | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| A02 | Known dependency chain (observed + inferred source edges) | preinstallation §1; E2.3 C2/C3/C4 | E2.2f controls; E2.4DR1 F03 Q08 relation fixtures; M5BR2 parent plan | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| A03 | Independent ready pair (ready vs eligible vs assigned) | preinstallation §2; E2.3 §6.1 | M2/M2R1 eligibility fixtures (component tier); typed camera controls | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| A04 | Resource-ineligible work | preinstallation §2; master §5 | M2-F01 eligibility ×3, M2R1 early-refusal, M4 refusal taxonomy | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| A05 | OpenMP barrier and uneven worker completion | E2.3 C6; preinstallation §4 | C30d worker-body/team summaries; M4 19-region fixture | EXPLICIT_SUPPORTED_PROFILE_LIMITATION |
| A06 | Opaque Accelerate execution boundaries | preinstallation §4; C30d SGEMM; E2.4 F3/F4 | `pre_attn_sgemm` team=1/workers=0/body=0 opaque envelope | EXPLICIT_SUPPORTED_PROFILE_LIMITATION |
| A07 | Parent/child no-double-counting | master §4; preinstallation §1 conservation | E2.2e CONSERVATION; M5BR2 parents 4→3,5→4,6→5; E2.4 six-layer coverage | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| A08 | Stable task, request and forward identity | master §4; E2.3 §2.3 | M2 identity/sequence fixtures; E2.2b/E2.2f; E2.4 25/25 record_ref reconciliation | QUALIFIED_BY_ACCEPTED_EVIDENCE |

A05/A06 are profile limitations: only elapsed body summaries and opaque
envelopes are qualified; barrier wait, OS scheduled time and physical core
residency are unavailable and `capacity − body` is never treated as idle or
recoverable time.

### B. GPU execution and fallback

| ID | Obligation | Source / contract binding | Evidence binding | Tier |
|---|---|---|---|---|
| B01 | Eligible S=1 synchronous Metal shape | master §3; preinstallation §5.1 | M5A retained genuine model-free Metal GEMV; M4 stub GEMV | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B02 | Supported and unsupported S>1 shapes | master §3; E1 S=1/S=2 gathered | M2/M4 gathered multi and refusal; E1 gathered multi | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B03 | GEMV and MULTI lifecycle distinctions | E2.3 C7/C8; E2.4 F7 | M4 integrated GEMV/MULTI; 29 GEMV + 3 MULTI admitted commands | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B04 | Backend initialization refusal | E2.3 C0 gates; lifecycle init-fail | lifecycle init-fail/alloc-fail; M2 early-refusal | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B05 | Range, admission and resource refusal | preinstallation §1; D1/D3; E2.3 §6.5 | M2R1 early-refusal ×4; M2R2 publication-registration; E2.2 resource controls | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B06 | Explicit CPU fallback | preinstallation §5.1; D4 | M2 partial-batch-fallback; M4 caller fallback; E2.4 CPU_RECOMPUTED/GPU_DISCARDED | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B07 | Partial GPU work then CPU recomputation | E2.3 C7; preinstallation §1 | M2 proven-abandonment/partial-then-consume; M4 integrated refusal | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B08 | Completed but unpublished work | E2.3 C8; E2.4 §6.5 | M4 integrated-error/unpublished; PUBLISHED separate from COMPLETED | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B09 | Published but discarded work | E2.3 C8; E2.4 §6.5 | M4 discarded settlement; E2.4 GPU_DISCARDED settlement counts | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B10 | Terminal error and cleanup | preinstallation §5; E2.3 C10 | M4 typed/injected error-terminal; E2.4 ERROR state code | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B11 | Missing, duplicate, misattributed, out-of-order command identities | master §4 validator semantics; E2.2b/f | M2 duplicate-settle/wrong-quantity/stale-token-forward; E2.4DR1 F01 eight mutations | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| B12 | Per-command vs per-slice accounting | D3; preinstallation §1; E2.4 F7 | M2R2 publication-registration; E2.4 MULTI per-slice 25/25 | QUALIFIED_BY_ACCEPTED_EVIDENCE |

The stub-backed controls (B01–B12 component tier) are not genuine Metal
execution; M5A is genuine **model-free** Metal evidence and is not treated as
proof of a new execution at this baseline. Aggregate dot equality is never
substituted for per-command slice reconciliation.

### C. Recorder and evidence integrity

| ID | Obligation | Source / contract binding | Evidence binding | Tier |
|---|---|---|---|---|
| C01 | Ring overflow and bounded admission | E2.3 §2.2; E2.4 F6 | E2.1 in-flight guard; M4 cap-16/two-forward; E2.4 965-record boundary | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| C02 | Missing records and sequence gaps | E2.2 validator; E2.3 §6.2 | E2.2 sequence/loss; E2.4DR1 F03 Q08 missing-endpoint | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| C03 | Missing clock qualification | preinstallation §3; E2.4 §6.3 | E2.4 CLOCK_QUALIFICATION_REQUIRED refusal; GPU timing unavailable | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| C04 | Invalid or unavailable counters | master §3; E2.4 F3/F5 | E2.2f counter validation; E2.4DR1 F03 Q10 raw counters | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| C05 | Cancellation and rollback boundaries | E2.3 C10; q36_spec_rollback | lifecycle cancel/stop; typed abort/cancel; placement verifiers | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| C06 | Immutable finalized evidence | E2.4 §4 atomic publication | E2.4 atomic publication; E2.4DR1R1 immutable pinned inputs/hashes | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| C07 | Drop and conservation accounting | E2.2e CONSERVATION; preinstallation §1 | E2.2e; validator stats; E2.4 raw counters with no exporter verdict | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| C08 | Observer-disabled noninterference | E2.3 §6.1; M5BR2 F10 | M5BR2 matched OFF/ON identical bytes and E1 accounting; lifecycle off | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| C09 | Privacy and protected-source preservation | R3b egress; E2.4 §5 forbidden inputs | R3b; E2.4 privacy audit; protected-path verification | QUALIFIED_BY_ACCEPTED_EVIDENCE |

### D. Logical Qwen KV observation

| ID | Obligation | Source / contract binding | Evidence binding | Tier |
|---|---|---|---|---|
| D01 | Actual API invocation vs logical CPU operation | E2.3 C3; preinstallation §2 KV row | typed attention/KV fixtures; C30d ledger; E2.2f CPU qualification | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| D02 | Phase, shape and semantic eligibility | E2.3 C2/C3; M2-F01 | M2-F01 eligibility; typed phase; M5BR2 phase/task plan | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| D03 | Explicitly unsupported or unavailable observations | E2.3 C3/C8; master deferred GPU KV | standalone GPU KV write/clear refusal; E2.4 fixed limitation set | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| D04 | No manufactured GPU KV eligibility | E2.4 §6.3/§6.7 | E2.4 25/25 reconciliation; no fabricated timing/SCHEDULED/KV facts | QUALIFIED_BY_ACCEPTED_EVIDENCE |

No new runtime KV observations were introduced. CPU memcpy is not evidence of
GPU semantic compatibility; an absent GPU call is not evidence of irrelevance.

### D1–D4 capability obligations

| ID | Obligation | Evidence binding | Tier |
|---|---|---|---|
| D1 | Bounded page-aligned zero-copy views and lease lifetime | E1 accepted D1 registration/lease fixtures; placement verifiers | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| D2 | Supported gathered multi-row chunks | M2/M4 multi cases; E1 gathered multi | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| D3 | Gathered multi-dispatch, one-command complete output | M2/M4 one-command cases; E2.4 MULTI per-slice | QUALIFIED_BY_ACCEPTED_EVIDENCE |
| D4 | Per-matrix guard/refusal and full CPU fallback | M2R1 early-refusal; M4 refusal taxonomy; E2.4 refusal states | QUALIFIED_BY_ACCEPTED_EVIDENCE |

### Integrated cross-component obligations (newly exercised by E2.5)

| ID | Obligation | Evidence binding | Tier |
|---|---|---|---|
| I01 | Independent drive-time expectation → frozen-validator interpretation | E2.5 frozen-validator fixture, normal + fail-fast ASan/UBSan | QUALIFIED_BY_NEW_INTEGRATED_FIXTURE |
| I02 | Recorder events + final stats + identity/lifecycle + conservation reconciled to frozen-validator classification | E2.5 fixture + retained stats/manifest + exported representation | QUALIFIED_BY_NEW_INTEGRATED_FIXTURE |
| I03 | A/B/C/D independently reconciled to source bytes on retained subjects | E2.5 integration reconciliation 25/25 each; eight hashes; two identities | QUALIFIED_BY_NEW_INTEGRATED_FIXTURE |
| I04 | Full chain from an isolated committed tree, protected paths unchanged | E2.5 baseline + protected-path verification | QUALIFIED_BY_NEW_INTEGRATED_FIXTURE |
| I05 | 231-control continuity | E2.5 control rerun: 231 tests, 0 failures/errors/skips | QUALIFIED_BY_NEW_INTEGRATED_FIXTURE |

### Explicit deferred / unavailable obligations

| ID | Obligation | Tier | Reason |
|---|---|---|---|
| E01 | Actual production CPU/Metal execution and effective path | DEFERRED_TO_AUTHORIZED_RUNTIME_GATE | Requires separately authorized E3 runtime qualification; offline fixtures are not production guarantees. |
| E02 | GPU device intervals, qualified clock error, SCHEDULED, CPU/GPU overlap | DEFERRED_TO_AUTHORIZED_RUNTIME_GATE | Clock-domain conversion unqualified; trace export remains CLOCK_QUALIFICATION_REQUIRED. |
| E03 | Whole-request coverage and full numerical/KV/recurrent-state/token equivalence | DEFERRED_TO_AUTHORIZED_RUNTIME_GATE | 3,902 E1 commands distinct from 32 camera-admitted commands; not established offline. |
| E04 | Barrier wait, OS scheduled time, physical core residency, per-dispatch MULTI chains | EXPLICIT_SUPPORTED_PROFILE_LIMITATION | UNAVAILABLE dimensions under the accepted schema/profile. |
| E05 | Critical-path eligibility and recoverable-time eligibility | EXPLICIT_SUPPORTED_PROFILE_LIMITATION | UNKNOWN unconditionally; never derived from a descriptive/truncated trace. |
| E06 | Real Metal driver Error / device loss | EXPLICIT_SUPPORTED_PROFILE_LIMITATION | Untested, fail closed; not provoked by an offline fixture. |

**Final matrix disposition:** `QUALIFIED_BY_ACCEPTED_EVIDENCE` 35,
`QUALIFIED_BY_NEW_INTEGRATED_FIXTURE` 5,
`EXPLICIT_SUPPORTED_PROFILE_LIMITATION` 5,
`DEFERRED_TO_AUTHORIZED_RUNTIME_GATE` 3, `BLOCKED` 0 (total 48 obligations).

## 3. Evidence reuse and qualification tiers

Accepted evidence was reused, not rerun as a larger campaign: recorder
lifecycle/resource fixtures (E2.1, M0); frozen validator v7/v6/v6 (E2.2e/f);
typed computational camera controls (E2.3c1-Q/M4/M4R1); Qwen logical/CPU adapter
qualification; accepted Metal stub integration controls (M2/M4); M4/M4R1;
retained M5A genuine model-free Metal evidence; retained M5BR1/M5BR2 bounded
observation evidence; and E2.4A–D. The machine-readable inventory with exact
justifications is in `evidence-reuse.json`. A stub is never treated as genuine
Metal, historical real execution is never treated as proof of a new execution
at this baseline, and no offline fixture is promoted into a production
performance or model-state guarantee.

## 4. Focused integrated fixture campaign

The one new deterministic fixture is
`c/tests/e25_integrated_qualification.py`, additive E2.5 campaign/requirement-
matrix tooling that composes accepted interfaces and drives the accepted
17-event frozen-validator C fixture boundary
(`c/tests/validate_c30e_cctv_m5br2_fixture.c`) with its **source-pinned,
independent drive-time expectation plan** (task and parent constants in the
accepted fixture, not derived from footage). Boundaries reconciled in one
bounded run:

1. Fixture drive-time expectations (source-pinned plan, fixture SHA-256 bound to baseline).
2. Recorder events and final statistics (retained `events.bin`, `stats.bin`, `manifest.bin`) through the frozen validator.
3. Identity and lifecycle facts (task/parent/forward/phase plan).
4. Conservation/settlement accounting (`CONSERVATION_BALANCED`, `RECONCILIATION_BALANCED` findings; drop counters).
5. Frozen validator classification (`COMPLETE_FOR_PROFILE`, dims 63, unqualified 0, implemented_valid 1, complete 1, findings 19).
6. Exported representation (A/B/C/D) of both retained subjects.
7. Independent source/artifact reconciliation via the accepted read-only checker (25/25 each).

The pinned exporter accepts only its two reviewed subjects (889 footage and
17-event fixture); no new pin was created and subject admission was not
weakened to force a synthetic end-to-end export. Component-tier qualification
is used honestly and combined with accepted retained-subject E2E evidence.

### Normal and fail-fast sanitizer results

The frozen-validator C fixture was rebuilt and run in two configurations:

| Configuration | Build | Run | Result |
|---|---|---|---|
| normal (`-O1`) | exit 0 | exit 0, empty stderr | `VALIDATOR api=OK class=COMPLETE_FOR_PROFILE dims=63 unqualified=0 implemented_valid=1 complete=1 findings=19` |
| fail-fast (`-fsanitize=address,undefined -fno-sanitize-recover=all`, `ASAN_OPTIONS=halt_on_error=1:abort_on_error=1:detect_leaks=0`, `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`) | exit 0 | exit 0, empty stderr | identical validator line |

No new production C fixture obligation was created, so no protected C source
was materially affected. Existing normal/sanitizer campaign coverage (M4/M5)
is reused unchanged; leak detection remains unqualified on this sanitizer
runtime.

## 5. Integrated cross-component reconciliation and continuity

From the isolated committed tree at the tested implementation commit:

- **231/231 controls** pass, 0 failures, 0 errors, 0 skipped (134 accepted +
  55 E2.4D + 42 E2.4DR1), command
  `python3 -m unittest test_c30e_cctv_export test_c30e_cctv_export_formats test_c30e_cctv_export_e24d test_c30e_cctv_export_e24dr1`.
- **Independent reconciliation:** 25/25 per subject, 0 failures for both the
  889-event footage and the 17-event fixture; expectations derived from source
  bytes and reviewed authority inputs, never from the published artifacts.
- **Eight accepted hashes** reproduced: 889 footage `1a3a8cabbf8e…`, ledger
  `026d4f56fc21…`, review `28d4f42dc789…`, svg `f60378cc1015…`; 17 footage
  `707628098ac3…`, ledger `30ceb95ad066…`, review `0316ca01a7d9…`, svg
  `05bc205e88d8…`.
- **Both export identities** reproduced: `6c42e9166d98ede8…` and
  `88837f45994ea83f…`.
- **Classification preserved:** 889 `INDETERMINATE` mask 9 (IDENTITY|RELATIONSHIP)
  with six non-overriding historical attestations; 17 `COMPLETE_FOR_PROFILE`.
- **Resource / privacy / noninterference (reused accepted evidence):** peak
  RSS and managed-workspace estimates within the accepted offline targets; the
  67,108,864-byte aggregate capture ceiling unchanged and separate; forbidden
  neighbouring files never opened and no sentinel disclosure; M5BR2 matched
  OFF/ON identical output bytes and E1 accounting. No new resource claim is
  derived from the 17-event fixture.
- **Protected paths:** every protected source byte-identical to the authorized
  baseline; changed tracked paths limited to the authorized new E2.5 files.

## 6. Commit binding

The implementation (new tool + this working record) was committed first and
the campaign executed from an isolated checkout of that commit with a clean
code tree, so baseline/HEAD/tracking/remote agreement and protected-path
binding hold by construction. The tested implementation commit is recorded
above; the subsequent evidence-only publication commit (evidence bundle,
finalized results and the append-only handover entry) is recorded separately
and is not part of the tested implementation. No circular self-hashing of the
final commit is attempted.

## 7. Compact evidence manifest

`docs/experiments/evidence/C30E_E2_5/run-20261218T121000Z/` contains only
compact JSON artifacts and checksums (no copied large historical evidence and
no regenerated export artifacts): `baseline.json`, `protected-paths.json`,
`requirement-matrix.json`, `evidence-reuse.json`, `controls.json`,
`integration-reconciliation.json`, `frozen-validator-fixture.json`,
`checks.json`, `evidence-manifest.json`, `SHA256SUMS`,
`manifest-verification.txt`. Final disposition: all checks true, qualified on
the recorded evidence.

## 8. Preserved limitations

All previously accepted limitations are unchanged: the 3,902 E1 GPU commands
are a different population from the 32 camera-admitted commands; whole-request
coverage, GPU device intervals, qualified GPU clock error, SCHEDULED state,
whole-request coverage, per-dispatch MULTI chains, authenticated caller
provenance, `findings_total`/`findings_truncated` and full numerical/KV/
recurrent-state equivalence remain unavailable; parent containment is not a
dependency and logical envelopes are not occupancy; trace export remains
`CLOCK_QUALIFICATION_REQUIRED`; EDGE refusal under the pinned descriptor remains
the accepted supported-profile boundary; critical-path eligibility UNKNOWN;
recoverable-time eligibility UNKNOWN. No performance, optimization or
production eligibility claim is derived from this offline campaign.

## 9. Defect found in E2.5 tooling and correction (E2.5-F01)

Reproduced against the first implementation (`f11fa4bd`): the campaign computed
`SHA256SUMS` and `manifest-verification.txt`, then wrote `manifest_verification`
into `checks.json` and recomputed `qualified` in `evidence-manifest.json`. Those
two files were therefore modified after their digest was recorded, and
`shasum -a 256 -c SHA256SUMS` reported `checks.json: FAILED` and
`evidence-manifest.json: FAILED` (2 mismatches). This is a qualification-evidence
integrity defect in the new, additive E2.5 campaign tooling, not in any accepted
or protected implementation; the substantive controls (231/231, 25/25, hashes,
identities, fixture) were unaffected and are not reopened.

Minimum corrective scope: compute the checksum manifest only after every hashed
artifact is final, record the verification result only in the excluded
`manifest-verification.txt` and the process verdict, and never write it back
into an already-hashed file. Also widen the tool's authorized-path predicate to
cover the append-only handover entry and the E2.5 evidence tree. Corrected
implementation `64a1d0b3` was committed, pushed and re-qualified from an
isolated checkout producing `run-20261218T121000Z`, where `SHA256SUMS` validates
with zero mismatches and all checks are true. The failed run
`run-20261218T120000Z` is retained as compact negative evidence and is not
overwritten. No protected path was changed by the correction.

**No blockers. STOP for independent E2.6 review. No self-acceptance. No E3
runtime work, model launch, Metal dispatch, clock calibration, optimization,
E4, E5 or C31.**
