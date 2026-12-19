# C30E E3B1BR1 — Fresh Evidence Qualification

**Status: IMPLEMENTED AND MODEL-FREE QUALIFIED; PUBLICATION CORRECTIONS APPLIED; STOP FOR INDEPENDENT REVIEW. NO SELF-ACCEPTANCE.**

- Authorized baseline: `28d7859866a40f12880af3bf0e1547d4a6ae038a`.
- Implementation revision: `b23d7225963e042eda43757a7cc3bd5476b5ad7a`.
- Publication-corrections revision: `7293a4e4b902e15d49a1d885537befd87a565608`
  (**tested implementation revision**; qualified from an isolated committed
  worktree at that revision).
- Evidence publication: the commit adding this record, the new evidence
  directory and the append-only handover section.
- **Actual Colibri model launches: ZERO.** No production process was created,
  no Metal dispatch, no service start/stop, no clock calibration, no
  optimization, no E4/E5/C31/HY, no E2 reopening, no CCTV infrastructure
  redesign.

## 1. Continuity

Before modification, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and
the actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched the
authorized baseline `28d78598`. The session handover, the E3 runtime
qualification contract, the E3B1AR1 and E3B1B working records and the accepted
evidence were read. E3B1B correctly stopped before execution: the existing
reader supported only the historical 889-event/32-GPU-chain recording. The
four-arm contract (four launches, one per arm, zero retries, one model
instance), all accepted control obligations, protected source boundaries,
resource thresholds and campaign budgets are unchanged.

## 2. Authorized reader and adapter extension

Explicitly authorized test-side tooling was added; no parallel framework was
built and no protected component was touched:

- `c/tests/c30e_cctv_fresh_reader.py` — reusable bounded fresh-evidence
  reader for CPU and Metal profiles. Every bound is independently cited
  (event record 512 B, `c30e_cctv_observer.h`; extraction bound 965,
  `m5b_lldb.py` + the 805+160 allocation plan, `c30e_cctv_capture.h`; GPU
  capacity 16 commands/forward × 2 forwards × 5 events; 64 MiB allocation
  ceiling; the four conservation equations, `c30e_cctv_observer.h`; single
  accepted producer, `qwen36.c`). It reconciles sealed artifacts, identities,
  metadata, allocation components, stats conservation and clean settlement,
  applies the CPU-profile no-GPU-events rule (source gating:
  `C30E_CCTV_METAL != 1` → `Q36_CCTV_GPU_EXCL_NO_OPTIN`, `qwen36.c`;
  canonical CPU arms set `C30E_CCTV_METAL=0`), and executes the frozen
  validator instead of trusting any supplied label.
- `c/tests/validate_c30e_cctv_fresh.c` — test-side wrapper that calls the
  frozen validator's public API with **zero** independent expectations.
  `c/c30e_cctv_validator.c`, the recorder, the capture schema, the production
  engine, the Metal backend and the kernels are unmodified (verified by hash).
- `c/tests/e3b1br1_fresh_integration.py` — fresh observation session inside
  the accepted supervisor lifecycle, the extended production entry binding
  and the prepared (never executed) debugger-bound launch plan.
- The historical reader (`bind_observer_evidence`, `validate_c30e_cctv_m5br2.c`,
  `verify_c30e_cctv_m5br1.py`) is unchanged and keeps its obligations; role
  separation is enforced in both directions (a fresh manifest is refused by
  the historical path and a replay manifest by the fresh reader).

## 3. Expectation authority

Three tiers are kept strictly separate in every fresh binding result:

1. **Source/profile expectations** — independently established and cited;
   applied to every binding (bounds, conservation, identity, clean settlement,
   profile rules).
2. **Runtime-dependent observed facts** — event counts, GPU command counts,
   per-forward counts, families present, allocation: recorded under
   `observations`, never prescribed, never used as expectations.
3. **Unknowns** — route-dependent expectations `UNAVAILABLE`; task identities
   `UNAVAILABLE`; completeness `NOT_ESTABLISHED`; fresh evidence classifies
   `INDETERMINATE` because no independent expectation set exists for a fresh
   run. The frozen validator is never weakened to manufacture completeness;
   no empty-expectation set is declared.

No historical event count, GPU command count, expert-route ordering or task
identity is prescribed. CPU footage is not required to contain GPU commands,
and Metal-requested footage does not automatically establish GPU
participation (`gpu_participation: NOT_ESTABLISHED_BY_FOOTAGE`; participation
authority remains the accepted E1 accounting interpretation).

## 4. Fresh extraction qualification

`c/tests/test_e3b1br1_fresh_reader.py`: **11/11** model-free controls —

- CPU footage without GPU command chains binds (INDETERMINATE, complete=false);
  GPU events inside CPU-profile footage are refused (source gating).
- Metal footage binds at different valid command counts (1 and 3 observed);
  the 16-command/forward, two-forward and 160-GPU-event capacity bounds are
  enforced; counts are observations, not expectations.
- Missing, malformed and substituted artifacts are refused (seal checksums,
  record structure, run/request identity, single-producer rule).
- Incomplete settlement and admitted-event loss are refused (conservation
  equations plus the clean-settlement invariants); unclean metadata flags are
  refused.
- Allocation-ceiling violations and component-aggregate mismatches are refused.
- Wrong campaign/arm/attempt/request identities and observer-OFF arms are refused.
- The committed accepted 17-event fixture qualifies through the fresh reader
  with the honest INDETERMINATE classification — the historical
  COMPLETE_FOR_PROFILE plan is **not** inherited.
- Supervised-lifecycle stand-ins: CPU-ON and Metal-ON arms COMPLETED with
  fresh binding and allowed publication; absent extraction, profile-violating
  footage and nonzero exit FAILED with publication denied, a persistent
  campaign stop and no further process creation.
- The historical 889-event replay still binds through the unchanged historical
  path (admitted_events=889, INDETERMINATE), and rejects fresh manifests.

All accepted capture capacities and resource bounds are retained (965-event
plan, 16 commands per eligible forward, two forwards, single producer, 64 MiB
ceiling). Historical replay remains explicitly `FIXTURE_REPLAY` and is never
substituted for fresh evidence; synthetic fixture outputs are bounded
model-free controls labelled as such and are not published as footage.

## 5. Production entry

The production execution connection is completed on the accepted interfaces:

- `fresh_observation_session` runs inside the supervisor-owned process
  lifecycle (same accepted protocol driver, bounded stderr collection,
  accounting interpretation) and binds only artifacts produced at that run's
  extraction boundary.
- `fresh_production_entry` extends the accepted boundary binding with the
  fresh-extraction toolchain digest (reader, wrapper, frozen validator,
  extraction mechanism). An externally issued authorization must bind this
  complete digest; a base-digest-only record is refused. Even a correctly
  signed stand-in `PRODUCTION` record yields `may_launch: false`,
  `process_created: false` and zero launches. Backend substitution and
  non-fresh state are refused.
- `fresh_supervised_plan` prepares the debugger-bound launch command
  (accepted `m5b_lldb.py` at the accepted release symbol, extraction output
  inside the supervised observation root). It is preparation only: building
  a plan creates no process, and end-to-end qualification of the
  debugger-bound path requires an authorized launch (not consumed here).
- Production launch authorization remains **NOT GRANTED**.

## 6. Publication corrections

Independent-review findings were corrected by forward commits; Git history
was not rewritten (see `publication-corrections.json` in the evidence):

- The nine regression logs referenced by the E3B1B SHA256SUMS were absent
  from the committed repository because the global `*.log` ignore rule
  swallowed them. A narrowly scoped evidence-directory negation now makes
  them committable; the nine logs are committed unchanged.
- The E3B1B SHA256SUMS was regenerated over the corrected tree; **16/16
  entries verify from the committed repository** (verified in the isolated
  qualification tree).
- Privacy redaction of newly exposed fields: `preflight-record.json` (model
  directory and repository absolute paths replaced with redaction markers;
  self-digest recomputed) and `resource-snapshot.json` (home-relative process
  names replaced with basenames). Redaction is limited to fields newly exposed
  by the E3B1B publication; pre-existing historical references are untouched.
  `manifest-verification.json` is retained as the historical artifact of the
  original run.
- Append-only handover discipline restored: the E3B1B session's header
  modifications were reverted to the last accepted header state; the appended
  E3B1B section remains as history. This record's handover entry is
  append-only.

## 7. Qualification

All suites ran from the isolated committed worktree at the tested revision
(`commands.txt`); every suite exited 0:

| Suite | Result |
|---|---|
| E3A readiness | 21/21 |
| M5BR2 protocol | 12/12 |
| E3B0 safety | 8/8 |
| E3B0R1 integrated | 11/11 |
| E3B0R2 focused | 17/17 |
| E3B1A focused | 15/15 |
| E3B1AR1 integrated | 10/10 |
| E3B1BR1 fresh controls (new) | 11/11 |
| E3B1B preflight controls | PASS |
| E3B1AR1 repro at tested revision | 0/8 defects reproduced |
| Corrected E3B1B manifest (committed tree) | 16/16 verify |

Protected paths are byte-identical to the authorized baseline and all seven
accepted E3B1AR1 implementation hashes still match
(`protected-path-verification.json`). Changed scope: four additive test-side
tooling paths, the `.gitignore` evidence negation, the E3B1B evidence
corrections, this record, the new evidence directory and an append-only
handover section. A04 remains deferred mandatory;
`CLOCK_QUALIFICATION_REQUIRED` and UNKNOWN critical-path/recoverable-time
eligibility remain binding.

## 8. Separate readiness and authority facts

- **Fresh CPU extraction readiness:** the reader qualifies CPU-profile fresh
  evidence in model-free scope (no GPU chains required; honest
  INDETERMINATE). End-to-end production qualification requires an authorized
  launch.
- **Fresh Metal extraction readiness:** the reader qualifies Metal-profile
  fresh evidence at observed (not prescribed) command counts within the
  accepted capacity bounds, with the frozen validator executed and its
  classification carried through. End-to-end production qualification (the
  debugger-bound supervised path) requires an authorized launch.
- **Evidence interpretation limitations:** no completeness claim for fresh
  evidence; route-dependent expectations and task identities UNAVAILABLE;
  GPU participation not established by footage; the historical replay remains
  INDETERMINATE mask 9 and is never fresh evidence.
- **Production execution readiness:** adapter PREPARED / fail-closed with the
  fresh-extraction interface bound; single process-creation authority,
  monitored execution, durable reservations, owned cleanup and persistent
  campaign-stop unchanged; independent acceptance pending.
- **Fresh host admission:** REFUSED (fail-closed) — competing `ollama`
  service detected (read-only inspection; nothing terminated). Memory free
  ~75%, swap ~1435 MiB, free disk ~127 GiB at the probe. Any application or
  service closure requires explicit user confirmation followed by fresh
  resource admission.
- **Actual production launch authority:** NOT GRANTED.
- **Remaining blockers before any launch:** independent review/acceptance of
  this qualification; explicit external production launch authorization;
  fresh host admission after competing activity is resolved by the user;
  launch-time re-binding of the isolated executable/backend object and
  per-arm isolated runtime state.

Evidence: `docs/experiments/evidence/C30E_E3B1BR1/run-20261219T105444Z/`
(18-entry SHA256SUMS, every entry committed and independently verifiable).

**STOP for independent review. No self-acceptance. Do not launch Colibri or
start the four-arm campaign. Actual Colibri launches: ZERO.**