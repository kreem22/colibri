# E2.2e continuation ledger — historical milestones, M4 and E2.2f

Baseline `4266c15a8053ab32d1079c2f8f764534edd2cd5f`, branch
`feature-C30E-CCTV`. This is not an acceptance or qualification record. M1,
M2, M3 and M3-R1 sections preserve checkpoint-era reports; M3-R2 is accepted
only within its corrective-development scope. E2.2e was subsequently
independently accepted within its tested implementation scope at
`b9a2d250a3f3afe553c8234be23ed2fa6191007a` (contract v7 / profile v6 /
provenance v6). The 188 normal and 188 fail-fast ASan+UBSan fixtures, dedicated
18-site allocation campaign, accepted-recorder manifest compatibility and
62,980,096-byte scratch payload are accepted evidence for that bounded scope.
Critical-path eligibility remains UNKNOWN. E2.2f independent standalone
qualification is now authorized and is tracked in the master handover; its
disposition remains separate and unresolved. Preserve unrelated modified and
untracked files; do not reset, stash or clean.

At the historical M1 checkpoint, 132 development fixtures passed. Its
"stop here" instructions applied only to that checkpoint and are superseded by
the later milestone records below.

## Files modified (this milestone segment)

* `c/c30e_cctv_validator.h` — `#define C30E_V_ACCOUNT_EQUATIONS 5u` (was 4u);
  finding kinds `FK_DECLARED_LOSS`, `FK_DROP_EPOCH_UNCERTAIN`,
  `FK_DROP_EPOCH_EVIDENCE`, `FK_DROP_EPOCH_BALANCED`,
  `FK_DROP_EPOCH_CONTRADICTION`, `FK_DROP_EPOCH_OVERFLOW`,
  `FK_DROP_EPOCH_SCOPE_UNPROVEN`, `FK_FINAL_SNAPSHOT_STATE_CONFLICT`
  (last entry of `c30e_v_finding_kind`, index 125);
  `c30e_v_account_equation accounting[C30E_V_ACCOUNT_EQUATIONS]`;
  `uint8_t drop_epoch_policy` (`C30E_V_DROP_EPOCH_NONE` / `_CONSISTENCY`).
* `tests/test_c30e_cctv_validator.c` — added table-driven regressions v117–v132
  plus their `RUN()` entries (~700 lines); fixed test-side bugs found during
  development (C++ lambdas → static file-scope functions,
  `c30e_v_account_result` nonexistent — `.result` is `uint8_t`,
  `attempted` must include dropped terms in v117, v129 `outstanding`/attempted
  values, v131 full-width overflow redesign, v132 `DECLARED_LOSS` detail = 2
  because the loss aggregate covers all eight drop/loss categories).
* `c/c30e_cctv_validator.c` — no changes in this segment; the M1 evaluator
  (checked E1–E4, gated E5, snapshot/category finding blocks, v_finalize,
  `v_account_pass`, `v_account_equation`) was implemented in a prior segment
  and is exercised unchanged here.

No recorder or E1 production files were changed by this work in progress.

## Completed accounting obligations (M1)

* Four independent checked conservation equations:
  E1 `attempted = accepted + dropped_capacity + dropped_retired +
  dropped_shutdown + dropped_conflict + dropped_invalid`;
  E2 `accepted = committed + abandoned + outstanding`;
  E3 `committed = collected + lost + pending`;
  E4 `registrations_attempted = registrations + dropped_admission`.
  Checked arithmetic via `v_add_u64`; results BALANCED / CONTRADICTION /
  OVERFLOW / UNQUALIFIED; discrepancy reported without unsigned underflow.
* Gated E5 `drop_epoch = dropped_capacity + dropped_retired +
  dropped_shutdown + dropped_conflict + lost`, evaluated only under
  drop-epoch policy + scope qualification + authority; E5 terms overlap E1/E3
  so a full-width E5 term-sum overflow disturbs sibling equations — each
  equation reports its own checked result, nothing wraps.
* Snapshot authority distinctions: FINAL requires `outstanding == 0 &&
  pending == 0` else `FK_FINAL_SNAPSHOT_STATE_CONFLICT` (ERROR); QUIESCENT
  permits nonzero outstanding/pending; LIVE yields `FK_SNAPSHOT_LIVE`
  (WARNING), never definitive contradiction.
* Authority gate: all equations UNQUALIFIED and no contradiction findings
  without `stats_present && stats_run_ok && snapshot_final &&
  provenance_usable && accounting_counters_trusted &&
  accounting_scope_established && accounting_capture_coherent &&
  accounting_no_counter_wrap`. Unqualified snapshot evidence establishes
  neither authoritative accounting success nor definitive recorder corruption.
* Counter categories: emission drops, abandoned reservations, explicitly
  discarded committed events, registration admission failures, initialization
  allocation failures (`dropped_allocation`), ownership violations
  (`owner_violations`), shutdown refusals (`shutdown_refusals`) — distinct,
  no double counting. Control counters are out-of-band, never in conservation
  equations; `dropped_admission` is E4-only.
* `FK_DECLARED_LOSS` (WARNING) aggregates all eight drop/loss categories
  with checked overflow (`FK_LOSS_AGGREGATE_OVERFLOW` ERROR on overflow);
  sets `ctx->incomplete`; detail is the exact aggregate count.
* `v_finalize` classification priority:
  decisive → INVALID, incomplete → DESCRIPTIVE_INCOMPLETE,
  uncertain → INDETERMINATE, completeness → COMPLETE_FOR_PROFILE, else
  INDETERMINATE.

## Semantic decisions and source references

* `c/c30e_cctv_validator.c` `v_account_pass` loss aggregation (~line 3380),
  `DROP_EPOCH_EVIDENCE` (~line 3395), snapshot-kind blocks (~line 3400);
  `v_account_equation` (~line 1142); `v_account_pass` (~line 1174);
  `v_finalize` (~line 1209); E5 block (~line 1205–1240).
* `c/c30e_cctv_validator.h`: `C30E_V_ACCOUNT_EQUATIONS` (~line 100+),
  `c30e_v_finding_kind` enum (~line 313+).
* Do not infer exact sequence-gap causes or per-producer losses from
  aggregate accounting; balanced arithmetic ≠ qualified accounting evidence.
* Saturated 8-bit header epoch semantics preserved; recorder/E1 production
  files untouched.

## Regression results (M1)

Build:
  clang -std=c11 -Wall -Wextra -Wno-unused-parameter -Ic \
    -o /tmp/test_c30e_cctv_validator c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_validator.c
  → exit 0, clean compile
Run:
  perl -e 'alarm shift; exec @ARGV' 30 /tmp/test_c30e_cctv_validator
  → "Results: 132 passed, 0 failed", "OVERALL: PASS", exit 0
Retained v01–v116: 116/116 pass. New v117–v132 all pass, covering: all four
equations balanced, each independently violated, multiple simultaneous
violations, checked overflow in every equation, UINT64 boundaries, balanced
counters with unqualified provenance, incoherent snapshots, unknown
recorder-side counter wrap, LIVE snapshot discrepancies, QUIESCENT/FINAL
distinctions, control-counter exclusion, registration failure vs emission
loss, abandonment vs explicit discard, full-width epoch consistency and
mismatch, epoch arithmetic overflow, balanced accounting with genuine
evidence loss.

## Remaining defects (M1 scope)

None known — full suite green. No new dynamic indexes or scratch allocations
introduced; fail-closed state preserved (see below).

## Fail-closed state preserved

* `CONSERVATION` remains outside `C30E_V_IMPLEMENTED_DIMENSIONS`.
* Overall completeness remains unqualified; critical-path eligibility UNKNOWN.
* No positive completeness gate implemented in this milestone.

## Exact interfaces and accumulators available for M2

* `c30e_v_account_equation accounting[5]` in the validator report, indexed
  0=E1 … 4=E5; fields: lhs, rhs, discrepancy, result (uint8_t:
  BALANCED/CONTRADICTION/OVERFLOW/UNQUALIFIED).
* Finding kinds: `FK_DECLARED_LOSS`, `FK_DROP_EPOCH_*` (UNCERTAIN/EVIDENCE/
  BALANCED/CONTRADICTION/OVERFLOW/SCOPE_UNPROVEN),
  `FK_FINAL_SNAPSHOT_STATE_CONFLICT`, `FK_LOSS_AGGREGATE_OVERFLOW`,
  `FK_SNAPSHOT_LIVE`, `FK_SNAPSHOT_KIND_UNSPECIFIED`, `FK_SNAPSHOT_MISSING`.
* `v_account_pass(ctx, stats, policy, prov, authority)` drives all five
  equations plus category/epoch/snapshot finding blocks.
* `drop_epoch_policy` (`C30E_V_DROP_EPOCH_CONSISTENCY` enables E5).

## Outstanding reconciliation and completeness obligations (deferred to M2)

1. Review experimental API/evaluator integration: unavailable values, mismatch
   diagnostics, classification, finding-truncation effects; conservation-only
   qualification without unqualifying unrelated dimensions.
2. Authoritative FINAL-state constraints review; loss-aggregate overflow path
   for LIVE and weak snapshots (`c/c30e_cctv_validator.c` ~line 3380).
3. Footage-scope-aligned reconciliation using admitted identities and existing
   indexes; audit expected-event matching (observation index identities may
   have subsequently rejected `record_valid[]` entries); duplicate/conflicting
   identities and partial footage.
4. Implement positive completeness gate and deterministic classification with
   all mandatory safeguards; only then may `CONSERVATION` enter the implemented
   mask and critical-path eligibility change from UNKNOWN.
5. Full table-driven/adversarial fixture completion: all retained obligations,
   positive complete and empty traces, all counter/epoch/snapshot/scope
   combinations, limits, truncation, input immutability; update v26
   unimplemented-dimension assumption without weakening its safety intent.
6. Fresh preflight + bounded normal + fail-fast ASan+UBSan + manifest
   compatibility qualification; aggregate scratch under the single 64 MiB
   ceiling; preserve commands, outputs, statuses, hashes and evidence manifest.
7. Only once complete and qualified: commit scoped files and push to
   `fork/feature-C30E-CCTV`; stop for independent review before E2.2f.

## Precise next implementation entry point (M2)

Resume at `c/c30e_cctv_validator.c` `v_account_pass` / `v_finalize`:
evaluate the experimental API contract against the implemented evaluator,
then address outstanding items 1–6 above, beginning with the loss-aggregate
overflow path for LIVE/weak snapshots and the FINAL-state constraint review.


---

## Milestone M2 complete — recorder-to-evidence reconciliation

M2 is COMPLETE: all 149 development fixtures pass (132 retained M1 + v133–v149 new); exit 0; do not commit, do not push, do not proceed into M3.

### Files modified (M2 segment)

* `c/c30e_cctv_validator.h` — added `uint8_t footage_scope_qualified` to
  `c30e_v_provenance` (~line 516); finding kinds
  `FK_RECONCILIATION_BALANCED`, `FK_RECONCILIATION_CONTRADICTION`,
  `FK_RECONCILIATION_SCOPE_UNPROVEN`, `FK_RECONCILIATION_IDENTITY_UNPROVEN`,
  `FK_FOOTAGE_SCOPE_UNKNOWN` appended to `c30e_v_finding_kind` after index 125,
  plus `v_finding_name` switch entries (~line 175 area).
* `c/c30e_cctv_validator.c` — `v_ctx` fields `accounting_authority`,
  `footage_scope_authority`, `reconciliation_done`, `reconciliation_match`
  (~lines 909–912), zeroed in `c30e_v_validate` init (~lines 2039–2042); new
  `v_reconciliation_pass()` (~line 1282): gated on accounting authority AND
  footage-scope authority; checked `admitted_unique` vs `stats.collected`
  via `v_sub_u64`; overflow → CONTRADICTION/SEV_ERROR, shortfall/excess →
  CONTRADICTION/SEV_WARNING, match → BALANCED/SEV_INFO; unqualified →
  SCOPE_UNPROVEN/IDENTITY_UNPROVEN/FOOTAGE_SCOPE_UNKNOWN at SEV_WARNING;
  DECLARED_SUBSET with admitted<collected → BALANCED, admitted>collected →
  CONTRADICTION; no count/snapshot-kind scope inference. Wired into
  `c30e_v_validate` after `v_account_pass` (~line 3580s); computes
  `admitted_unique` (occupied obs slots with `record_valid==1`) and
  `rejected_count` via checked `v_add_u64`. Expectation guard (~lines
  3451–3478): `v_obs_find` match and `expected_seen` require
  `record_valid[event_index]==1`; rejected/ambiguous identities cannot satisfy
  expectations or count as unexpected evidence; raw/rejected/duplicate counts
  retained as separate diagnostic facts.
* `tests/test_c30e_cctv_validator.c` — added table-driven regressions
  v133–v149 plus `RUN()` entries (~lines 4790–5130); header comment updated.
  Test-side fixes: v134/v136 use duplicate identities instead of
  `validity_flags=0` (which does not drive `record_valid`); v147 uses invalid
  `task_state` rejection instead of `validity_flags=0`; v134 expects WARNING
  not ERROR for non-overflow contradiction; v139 expects IDENTITY_UNPROVEN
  ordering when provenance is unusable.

### Semantic decisions and source references (M2)

* Recorder-reported `stats.collected` is compared only to authoritative
  admitted unique identities (occupied observation-index slots whose
  `record_valid` is true), never to raw record count; duplicates, rejected and
  malformed records never satisfy collected coverage.
* Comparison runs only when accounting authority AND footage-scope authority
  both established: `footage_scope` (UNKNOWN/COMPLETE_CUMULATIVE/
  DECLARED_SUBSET) != UNKNOWN, provenance usable, and
  `provenance.footage_scope_qualified == 1`. A shared run ID alone does not
  establish a common collection boundary; FINAL/QUIESCENT snapshot
  declarations do not imply complete footage.
* DECLARED_SUBSET with admitted_unique < collected is BALANCED (no recorder/
  accounting contradiction); admitted_unique > collected is always
  CONTRADICTION; equal → BALANCED.
* Checked arithmetic for discrepancies: overflow → CONTRADICTION at SEV_ERROR;
  any other mismatch → CONTRADICTION at SEV_WARNING; match → BALANCED at
  SEV_INFO; unqualified cases → SEV_WARNING.
* E1–E5 results preserved independent of reconciliation; balanced accounting
  can coexist with declared recorder loss or incomplete footage;
  `DECLARED_LOSS` aggregate covers all eight drop/loss categories, not
  exclusively lost collected records; registration admission failure ≠ event
  loss; no sequence-gap causes inferred from reconciliation.
* M3-visible state retained: `ctx->accounting_authority`,
  `ctx->footage_scope_authority`, `ctx->reconciliation_done`,
  `ctx->reconciliation_match`.
* Fail-closed preserved: `CONSERVATION` remains outside
  `C30E_V_IMPLEMENTED_DIMENSIONS`; completeness unqualified; critical-path
  eligibility UNKNOWN; no positive completeness gate; no new dynamic
  allocations; recorder/E1 production files untouched.

### Regression results (M2)

Build:
  clang -std=c11 -Wall -Wextra -Wno-unused-parameter -Ic \
    -o /tmp/test_c30e_cctv_validator c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_validator.c
  → exit 0, clean compile
Run:
  perl -e 'alarm shift; exec @ARGV' 30 /tmp/test_c30e_cctv_validator
  → "Results: 149 passed, 0 failed", "OVERALL: PASS", exit 0
Retained v01–v132: 132/132 pass. New v133–v149 all pass, covering: qualified
complete footage with matching/fewer/excess admitted identities; DECLARED_SUBSET
balance vs contradiction; unknown footage scope; malformed/missing footage
provenance; missing accounting authority; LIVE snapshot with numerically
matching counts; matching raw count with rejected/duplicate identities;
declared emission loss excluded from contradiction; balanced accounting with
incomplete footage; complete/partial independent expectations; rejected
identity cannot satisfy an expectation; weak expectation provenance;
contradictory empty declarations; control-counter exclusion.

### Remaining defects (M2 scope)

None known — full suite green.

### Outstanding obligations (deferred to M3)

1. Implement the positive completeness gate with all mandatory safeguards;
   only then may `CONSERVATION` enter `C30E_V_IMPLEMENTED_DIMENSIONS` and
   critical-path eligibility change from UNKNOWN.
2. Full table-driven/adversarial fixture completion: all retained obligations,
   positive complete and empty traces, all counter/epoch/snapshot/scope
   combinations, limits, truncation, input immutability; update v26
   unimplemented-dimension assumption without weakening its safety intent.
3. Fresh preflight + bounded normal + fail-fast ASan+UBSan + manifest
   compatibility qualification; aggregate scratch under the single 64 MiB
   ceiling; preserve commands, outputs, statuses, hashes and evidence manifest.
4. Only once complete and qualified: commit scoped files and push to
   `fork/feature-C30E-CCTV`; stop for independent review before E2.2f.

### Exact interfaces and accumulators available for M3

* `v_ctx->accounting_authority`, `v_ctx->footage_scope_authority`,
  `v_ctx->reconciliation_done`, `v_ctx->reconciliation_match` (set by
  `v_reconciliation_pass`).
* Report findings `FK_RECONCILIATION_BALANCED` (SEV_INFO),
  `FK_RECONCILIATION_CONTRADICTION` (SEV_WARNING / SEV_ERROR on overflow),
  `FK_RECONCILIATION_SCOPE_UNPROVEN`, `FK_RECONCILIATION_IDENTITY_UNPROVEN`,
  `FK_FOOTAGE_SCOPE_UNKNOWN` (SEV_WARNING).
* `c30e_v_provenance.footage_scope_qualified` (caller assertion only, not an
  authenticated fact); `footage_scope` enum values UNKNOWN/COMPLETE_CUMULATIVE/
  DECLARED_SUBSET.
* Observation index `v_obs_slot{producer_id, sequence, event_index,
  occupied, expected_seen}` with bounded probe `C30E_V_MAX_PROBE 64`;
  occupied ≠ authoritative admitted (`record_valid[]` governs admission).
* All M1 interfaces (`accounting[5]`, `FK_DECLARED_LOSS`, `FK_DROP_EPOCH_*`,
  `FK_SNAPSHOT_*`, `v_account_pass`, drop-epoch policy) unchanged.

### Precise next implementation entry point (M3)

Resume at `c/c30e_cctv_validator.c`: `v_reconciliation_pass()` result state
(`ctx->accounting_authority`, `ctx->footage_scope_authority`,
`ctx->reconciliation_done`, `ctx->reconciliation_match`) plus `v_finalize`
classification — implement the positive completeness gate distinguishing
accounting consistency, accounting authority, footage scope authority,
reconciliation consistency, independent expectation coverage, and relevant
declared loss.


---

## Historical M3 implementation checkpoint — superseded by M3-R2

M3 recorded 178 passing development fixtures. Later M3-R1 and M3-R2
corrections supersede its implementation and qualification claims; this
checkpoint is retained as historical evidence only.

### Files modified (M3 segment)

* `c/c30e_cctv_validator.c` — positive completeness gate extended with the mandatory "qualified task and relationship coverage" condition `!ctx.relationship_unqualified` (relationship findings set `ctx.relationship_unqualified` when task_coverage is PARTIAL/UNKNOWN or the relationship check fails; `relationship_bad` is already covered by `ctx.decisive`). Gate remains a single authoritative path in `c30e_v_validate` after `v_reconciliation_pass`, run after all findings are recorded so diagnostic truncation can never leave a stale positive verdict. No other source changes in this segment; header unchanged.
* `tests/test_c30e_cctv_validator.c` — added table-driven regressions v150–v178 plus `fx_gate_base()` helper (~line 5117: `fx_recon_base` + one `ev_add(1,1,100)` + all counters = 1); header comment updated to "(v01-v178)". Test-side fixes from development: v155–v157 `implemented_dimensions_valid` stays 1 when conservation is unqualified (conservation excluded from aggregate validity; gated separately in completeness predicate); v158 `FK_SNAPSHOT_RUN_MISMATCH` (SEV_ERROR, decisive) → `C30E_V_INVALID`; v163/v164 scale `attempted/accepted/committed/collected` all to 2 with one `ev_add` (admitted_unique=1 vs collected=2) so equations stay balanced while reconciliation yields a qualified contradiction; v168 equal counts with conflicting identities → `FK_EXPECTED_CONFLICT` + numerically `FK_RECONCILIATION_BALANCED` → DESCRIPTIVE_INCOMPLETE, no contradiction. Temporary debug fprintf removed.

### Completed accounting obligations (M3)

* Conservation requires all applicable equations balanced under accounting authority — E1–E4 BALANCED, E5 BALANCED or NONE (E5 applies only under drop-epoch policy with proven scope). R1's `!conservation_applicable` bypass and blanket evaluated-mask assignment were residual defects; M3-R2 leaves CONSERVATION unevaluated and unqualified under ACCOUNTING_NONE, and aggregate validity requires every implemented dimension evaluated and qualified.
* R1's positive gate checked accounting, footage, expectation and relationship evidence but did not make its dimension qualification checks part of the positive decision. M3-R2 moves the terminal decision into `v_finalize()`: it combines the evidence candidate with final masks and aggregate validity, emits either the terminal positive or unqualified finding, then recomputes dimension state after diagnostic emission.
* Classification precedence (`v_finalize`): decisive → INVALID; incomplete → DESCRIPTIVE_INCOMPLETE; uncertain or truncated → INDETERMINATE; `completeness_established && api_status==OK` → COMPLETE_FOR_PROFILE; else INDETERMINATE. Absence of error findings is not positive evidence.
* `analysis_eligibility` stays `C30E_V_ELIG_UNKNOWN` on every result; no new dynamic indexes/scratch allocations; single 64 MiB aggregate scratch ceiling (last accepted payload 60.0625 MiB); input immutability and initialized outputs on every return path; recorder/E1 production files untouched.
* CONSERVATION is in `C30E_V_IMPLEMENTED_DIMENSIONS`; it is unqualified when skipped or when its evidence is insufficient. Positive completeness is supported only when the final authoritative decision succeeds. `analysis_eligibility` remains UNKNOWN; no critical-path inference is implemented. Development results are not independent E2.2e qualification.

### Semantic decisions and source references (M3)

* `c/c30e_cctv_validator.c`: gate ~line 3700s (after reconciliation pass, before `report->api_status = status; v_finalize(&ctx)`); conservation qualification ~line 3640 (`ctx.conservation_qualified` from `accounting[0..3]` BALANCED and `accounting[4]` BALANCED/NONE); `v_finalize` classification ~line 1400; `v_unqualified_mask()` ~line 1040.
* `c/c30e_cctv_validator.h`: dimension masks (~line 100–140), finding kinds (~line 314–452), severity enum (line 302–305), classification enum (~line 250).
* QUIESCENT snapshots can support completeness only within the declared collection cutoff; never imply completeness for the lifetime of a still-running recorder; LIVE snapshots never authoritative merely because arithmetic balances. Outstanding reservations and pending committed events remain visible via FINAL-state conflict checks (M1).
* A declared DECLARED_SUBSET reconciles (BALANCED) but cannot qualify completeness (§2/§4 M2 contract preserved); equal counts with conflicting/ambiguous identities do not establish reconciliation coverage (`FK_EXPECTED_CONFLICT` from expectation matching).
* Do not infer exact sequence-gap causes or per-producer losses from aggregate accounting; balanced arithmetic ≠ qualified accounting evidence.

### Regression results (M3)

Build:
  clang -std=c11 -Wall -Wextra -Wno-unused-parameter -Ic \
    -o /tmp/test_c30e_cctv_validator c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_validator.c
  → exit 0, clean compile, no warnings
Run:
  /tmp/test_c30e_cctv_validator
  → "Results: 178 passed, 0 failed", "OVERALL: PASS", exit 0
  (also run under: perl -e 'alarm shift; exec @ARGV' 30 /tmp/test_c30e_cctv_validator)
Retained v01–v149: 149/149 pass. New v150–v178 all pass: genuinely qualified nonempty COMPLETE_FOR_PROFILE (v150); qualified empty trace with zero accounting and complete coverage (v151); optional timing absence valid profile (v152–v154); conservation unqualified without invalidating `implemented_dimensions_valid` (v155–v157); snapshot run-binding mismatch → decisive INVALID (v158); declared subset + expectations not complete (v159–v162); qualified count mismatch under COMPLETE_CUMULATIVE → INDETERMINATE (v163); DECLARED_SUBSET shortfall not a contradiction (v164); equal counts conflicting identities → DESCRIPTIVE_INCOMPLETE (v168); missing/malformed footage provenance (v165–v167); contradictory empty declarations (v170); weak expectation provenance (v171); missing relationship coverage invalidates dimensions (v172); unqualified temporal evidence (v173); trace completion unqualified (v174); zero required-dimension mask with full evidence still qualifies (v175); findings truncation → INDETERMINATE, no stale verdict (v176); unsupported schema → INVALID (v177); complete footage cannot compensate for weak accounting authority (v178).

### Remaining defects (M3 scope)

None known — full suite green.

### Outstanding obligations (deferred to M4)

1. Full table-driven/adversarial fixture completion: all retained obligations,
   positive complete and empty traces, all counter/epoch/snapshot/scope
   combinations, limits, truncation, input immutability; update v26
   unimplemented-dimension assumption without weakening its safety intent.
2. Fresh preflight + bounded normal + fail-fast ASan+UBSan + manifest
   compatibility qualification; aggregate scratch under the single 64 MiB
   ceiling; preserve commands, outputs, statuses, hashes and evidence manifest.
3. Integrated qualification and evidence review before E2.2f.
4. Only once complete and qualified: commit scoped files and push to
   `fork/feature-C30E-CCTV`; stop for independent review before E2.2f.

### Historical next implementation entry point (M4)

The M3-era M4 entry point and claims that no source work remained are
superseded by M3-R2. Do not start M4: this checkpoint awaits independent review
and separate authorization.

---

## M3-R2 residual decision-integrity closure — accepted in corrective-development scope

Starting reviewed source: `767cc820a2dc8eddad6adb7df955249ec15bd0ec`.
Last independently accepted baseline remains
`4266c15a8053ab32d1079c2f8f764534edd2cd5f`. The exact code commit is recorded
in the change history after creation; the handover-only follow-up commit is
separately identified there. Independent architectural review accepted M3-R2
within corrective-development scope, closing M3-F01 through M3-F06. This is
not integrated E2.2e qualification or acceptance. M4 is authorized.

### Files changed

* `c/c30e_cctv_validator.c` — mandatory conservation and single final-decision
  handling; settled-work requirement for QUIESCENT snapshots; severity-aware
  handling of optional GPU timing absence.
* `c/c30e_cctv_validator.h` — current capability and dimension comments corrected.
* `tests/test_c30e_cctv_validator.c` — retained v01-v180; corrected only
  assumptions contradicted by mandatory conservation; added v181-v186.
* `docs/experiments/evidence/C30E_E2_2E_M3_R2/` — raw command output,
  resource preflight and source/executable hashes.
* This ledger and `docs/sessions/COLIBRI_SESSION_HANDOVER.md`.

### M3-F01 through M3-F06 dispositions

| Finding | R2 disposition and evidence |
|---|---|
| M3-F01 | Closed in development: `v_refresh_dimension_state()` requires every implemented dimension evaluated, no mandatory unqualified bits, and no generic dimension failure for `implemented_dimensions_valid`. The R1 `!conservation_applicable` bypass is gone. v26 and v155-v157 cover skipped/unqualified conservation while preserving independently qualified siblings. |
| M3-F02 | Closed in development: ACCOUNTING_NONE skips `v_account_pass`; it no longer sets the CONSERVATION evaluated bit, the CONSERVATION unqualified bit is set, and aggregate validity is false. `dimensions_interrupted` remains zero to distinguish skipped from interrupted. v26 asserts masks, aggregate validity, no false completeness and sibling state. |
| M3-F03 | Closed in development: v181 permanently tests capacity 7/8/9 for a positive report requiring 8 findings. Against unchanged source extracted from `bfe3261d011246f3e8d26325dba1d9dcf8668090`, capacity 7 reproduced `truncated=1, complete=1, classification=INDETERMINATE, terminal=0`; corrected source reports `complete=0` at capacity 7 and consistent positive results at 8 and 9. Complete outputs and hashes: `evidence/C30E_E2_2E_M3_R2/`. |
| M3-F04 | Closed in development: `v_finalize()` owns the single terminal positive decision and classification-consistency path. It combines the evidence candidate with final masks and aggregate validity, emits the positive finding only for qualified results, and refreshes masks after terminal diagnostic emission. COMPLETE requires zero outstanding reservations and pending committed events for both FINAL and QUIESCENT snapshots. v182/v183 use balanced counters and matching footage but unsettled QUIESCENT state; v152 retains the settled cutoff positive. v168 preserves conflicting-identity rejection. |
| M3-F05 | Closed in development: v179 remains the genuine CLOCK-scope regression. v180 is accurately described as no applicable timing rule, not absent timing. v184 adds an admitted GPU observation with explicitly absent OPTIONAL timing and qualified completeness; v185 proves REQUIRED absence blocks; v186 proves INFERRED timing remains uncertain and cannot qualify CLOCK. |
| M3-F06 | Current header, ledger and handover now state CONSERVATION is implemented and mandatory. The R1 commit message is immutable historical evidence and was not rewritten. Prior contradictory checkpoint text is labelled historical or corrected in place. |

### Regression and resource results

Strict build, exit 0:

```sh
clang -std=c11 -Wall -Wextra -Werror -Wno-unused-parameter -Ic -o /tmp/c30e-m3-r2-final tests/test_c30e_cctv_validator.c c/c30e_cctv_validator.c
```

Bounded execution, exit 0: `perl -e 'alarm shift; exec @ARGV' 30 /tmp/c30e-m3-r2-final`.
Output: `Results: 186 passed, 0 failed`, `OVERALL: PASS`. This retains all 180
prior obligations and adds v181-v186. Complete outputs and source/executable
SHA-256 values are in
`docs/experiments/evidence/C30E_E2_2E_M3_R2/`.

Fresh preflight: Darwin 27.2 arm64, 16 GiB RAM, 10 CPUs, 47 GiB available disk;
full limits and exact output are retained in `resource-preflight.txt`. No new
dynamic indexes or scratch allocations; 64 MiB ceiling unchanged. Protected
observer/E1 production files are untouched.

### Remaining limitations and next step

The normal strict development suite is not independent E2.2e qualification.
At the M3-R2 checkpoint, sanitizer, manifest-compatibility and integrated
qualification remained unperformed. Qualification candidate is not established;
independently accepted HEAD remains
`4266c15a8053ab32d1079c2f8f764534edd2cd5f`. M4 authorization and execution
state are recorded below.


---

## Historical M3-R1 checkpoint report — residual review supersedes dispositions

M3-R1 recorded 180 passing development fixtures and a clean compile. M3-R2
subsequently found that several R1 closure claims were incomplete or lacked
retained execution evidence. Use the M3-R2 section below for current
dispositions; preserve this section as the historical R1 report.

### Files modified (M3-R1 segment)

* `c/c30e_cctv_validator.c` — six findings addressed:
  - M3-F01: `implemented_dimensions_valid` now requires `(!conservation_applicable || conservation_qualified)` so an unqualified implemented dimension prevents aggregate validity.
  - M3-F02: removed vacuous `conservation_qualified = !conservation_applicable`; `conservation_qualified` initialized to 0, set only when all applicable equations BALANCED under authority.
  - M3-F03: terminal `EVIDENCE_COMPLETE` finding emitted before `completeness_established = 1`, guarded by `findings_truncated` check; no stale positive verdict on diagnostic truncation.
  - M3-F04: COMPLETE_FOR_PROFILE now requires `dimensions_evaluated == IMPLEMENTED_DIMENSIONS && !(unqualified_dimensions & IMPLEMENTED_DIMENSIONS)` plus all other mandatory safeguards.
* `tests/test_c30e_cctv_validator.c` — M3-R1 fixture corrections and additions:
  - v155–v157: `implemented_dimensions_valid == 0` when conservation unqualified (F01).
  - v26: comment corrected — conservation "not applicable" under ACCOUNTING_NONE, not vacuously qualified (F02).
  - v173: description corrected to sequence-order provenance, not CLOCK; `order_guaranteed = 0` test retained (F05).
  - v179: genuine CLOCK scope failure blocks completeness from qualified positive fixture (F05).
  - v180: legitimate optional timing absence with CLOCK_SCOPE_NONE permits completeness (F05).
  - Added RUN(v179); RUN(v180) to main() RUN list.

### Semantic decisions and source references (M3-R1)

* R1 made qualified positive results reachable, but its commit message was not rewritten; the earlier ledger still had contrary current-tense statements. M3-R2 corrects the current documentation while preserving the immutable commit message and historical text.
* CONSERVATION is in `C30E_V_IMPLEMENTED_DIMENSIONS`. R1 left a skip/non-applicability bypass in aggregate validity and its public masks; M3-R2 closes it. `analysis_eligibility` remains UNKNOWN; no dynamic indexes or scratch allocations were added; the 64 MiB ceiling and protected recorder/E1 production files are unchanged.

### Regression results (M3-R1)

Build:
  clang -std=c11 -Wall -Wextra -Wno-unused-parameter -Ic \
    -o /tmp/test_c30e_cctv_validator c/c30e_cctv_validator.c \
    tests/test_c30e_cctv_validator.c
  → exit 0, clean compile
Run:
  perl -e 'alarm shift; exec @ARGV' 30 /tmp/test_c30e_cctv_validator
  → "Results: 180 passed, 0 failed", "OVERALL: PASS", exit 0
Retained v01–v178: 178/178 pass. New v179 and v180 pass.

### Historical next implementation entry point (M4)

Superseded by the M3-R2 record below. M4 is not authorized and must not begin
before independent review of the corrective checkpoint.

## E2.2e-M4 integrated qualification — completed, pending independent review

**Disposition:** M4 scoped implementation, regression and qualification
obligations are complete. Source-bearing revision
`b9a2d250a3f3afe553c8234be23ed2fa6191007a` is proposed as the integrated
E2.2e qualification candidate pending independent review. This does not
establish independent E2.2e acceptance. The last independently accepted
integrated engineering baseline remains R3,
`4266c15a8053ab32d1079c2f8f764534edd2cd5f`.

### Changes and semantic decisions

* `c/c30e_cctv_validator.c:1032-1065,1109` maps non-informational findings to
  their affected implemented public dimension masks. Generic identity,
  sequence, loss, relationship, CLOCK and CONSERVATION evidence now has
  explicit mask dispositions; an unqualified dimension cannot disappear from
  the report because a generic finding kind was not one of the explicit
  dimensional findings.
* `c/c30e_cctv_validator.c:3669-3674,3711` treats FINAL evidence as accounting
  usable only when both `pending` and `outstanding` are zero. A contradictory
  FINAL lifecycle state remains a final-state finding and leaves E1-E4
  UNQUALIFIED instead of turning arithmetic discrepancies into fabricated
  recorder corruption. QUIESCENT evidence may evaluate balanced equations,
  but unresolved work independently blocks overall completeness (v182-v183).
* `tests/test_c30e_cctv_validator.c:5162-5190` applies a M4 test wrapper to
  M3 decision-gate fixtures: all results retain UNKNOWN analysis eligibility;
  classification, `completeness_established`, and terminal
  `EVIDENCE_COMPLETE` agree; positive results require all implemented
  dimensions evaluated and qualified, no interruption and no diagnostic
  truncation.
* v160-v161 now use internally balanced counter sets but assert FINAL
  finality conflict, all equations UNQUALIFIED, CONSERVATION unqualified and
  no fabricated equation contradiction. v142/v163-v164 assert the distinction
  between balanced accounting and identity/footage reconciliation.
* v188 collides conflicting and ambiguous duplicate identities against an
  existing indexed identity. Neither duplicate can satisfy the independent
  expectation or admitted reconciliation; the reported raw count can still
  equal collected count while authoritative unique identities are absent.
  Confirmed payload conflict is decisive; ambiguous wrap leaves the missing
  evidence incomplete and sequence unqualified without claiming confirmed
  recorder corruption.
* v187 admits cumulative footage exceeding one producer ring while remaining
  within aggregate recorder capacity. v189 is a dedicated allocator-failure
  build; it injects failure at all 18 validator allocations and then confirms
  normal success. It introduces no production allocation/index.

The original v01-v186 regression obligations remain in the full suite. Focused
M4 coverage also includes v181 terminal diagnostic-capacity boundaries,
v182-v183 unsettled QUIESCENT cuts, v184 optional absent timing on a genuine
admitted GPU observation, v185 required absence, and v186 inferred timing.
The complete obligation-to-fixture map is
`docs/experiments/evidence/C30E_E2_2E_M4/fixture-obligation-map.txt`.

### Revision-bound evidence and qualification results

The scoped evidence package is
`docs/experiments/evidence/C30E_E2_2E_M4/`; its `SHA256SUMS` covers every
retained package artifact except the manifest itself. Source and executable
hashes are in `source-and-executables.sha256`. The tested source commit is
`b9a2d250a3f3afe553c8234be23ed2fa6191007a`; subsequent evidence/handover
commits contain no source changes. The compiler, host, resources, exact
commands, flags, timeouts, outputs, statuses, intermediate failures and
limitations are in `post-audit-resource-preflight.txt`,
`qualification-commands.txt`, `harness-failures.txt` and per-run artifacts.
The verified 86-entry `SHA256SUMS` has SHA-256
`72b0627665fc970bef8e73922ee334e33e6b0d5504b0e1ee6dd238497d20b57e`.

* Fresh strict normal build and full retained-plus-extended run: build exit 0,
  188/188 fixtures, run exit 0, `OVERALL: PASS`.
* Fail-fast ASan+UBSan build and the same full suite: build exit 0, 188/188,
  run exit 0, `OVERALL: PASS`, `-fno-sanitize-recover=all`,
  `halt_on_error=1`, `abort_on_error=1`. `detect_leaks=0`; leak-detection
  qualification is not claimed.
* Dedicated allocation sweep: all 18 allocation failure sites interrupted
  evaluation fail-closed; subsequent non-failing execution passed, exit 0.
* Accepted unchanged recorder manifest fetched after shutdown and validated:
  schema `c30e-cctv/v1`, manifest structure size 120, snapshot size 160,
  registry 2, ring capacity 8, aggregate capacity 16 events / 8,480 bytes,
  configured budget 134,217,728 bytes. E1-E4 BALANCED, E5 NONE,
  `COMPLETE_FOR_PROFILE`, all dimensions evaluated and qualified, and analysis
  eligibility UNKNOWN.
* Aggregate validator-controlled scratch payload was measured/recalculated at
  62,980,096 bytes = 60.0625 MiB, below the hard 67,108,864-byte ceiling.
  This is allocated payload, not process RSS.
* Current accepted recorder and frozen E1 production files matched their
  accepted revisions; no protected production source changed.
* Historical v171/v173 public-mask defects were reproduced against isolated
  M3 source bound to `8ba5bbd7dcab883d5dd2b1055a5c422bc7d97a1f`, then the
  corrected full suite passed. Baseline manifest failure and all harness
  compile/setup failures are retained; they are not represented as passes.
  The earlier v181 stale-positive terminal-finding counterexample against
  `bfe3261d011246f3e8d26325dba1d9dcf8668090` remains intact in
  `docs/experiments/evidence/C30E_E2_2E_M3_R2/`; its original source/binary
  hashes and exact capacity-7 failure are referenced from the M4 commands
  record, while the corrected M4 run confirms capacities 7/8/9.

### M4 completion pointers (historical checkpoint)

* **Development/source HEAD:** `b9a2d250a3f3afe553c8234be23ed2fa6191007a`.
  Later evidence/documentation-only commit(s) do not change the tested source.
* **Qualification candidate:** `b9a2d250a3f3afe553c8234be23ed2fa6191007a`,
  proposed E2.2e integrated disposition pending independent review.
* **Independently accepted integrated HEAD:** unchanged R3
  `4266c15a8053ab32d1079c2f8f764534edd2cd5f`.
* **Evidence/documentation commit:** `651ee8f98ff194b4c03f23012a57838627b09c91`;
  it contains the complete evidence package and was pushed and verified as
  `fork/feature-C30E-CCTV` remote HEAD before this final handover-only update.
  The current handover follow-up is documentation-only and does not change the
  source candidate. Preserve all unrelated files.
* `analysis_eligibility` remains UNKNOWN for every result, including
  `COMPLETE_FOR_PROFILE`. At the M4 checkpoint E2.2f and production
  integration were not yet authorized; E2.2f authorization and its result are
  recorded below. Production integration, live inspection, optimization,
  calibration, model launch and service operations remain out of scope.

## E2.2e acceptance recorded for E2.2f

Independent review accepted the E2.2e implementation within its tested scope:
source revision `b9a2d250a3f3afe553c8234be23ed2fa6191007a`, contract v7,
profile v6, provenance v6. The bounded evidence accepted for that scope is
188/188 strict normal fixtures, 188/188 fail-fast ASan+UBSan fixtures, the
dedicated 18-site allocation-failure campaign, accepted-recorder manifest
compatibility, and aggregate validator scratch payload 62,980,096 bytes.
`analysis_eligibility` remains UNKNOWN, including for COMPLETE_FOR_PROFILE.
This acceptance does not decide the separate E2.2f independent qualification.

At E2.2f start the reviewed remote HEAD is
`9b768d37eef776facc4e41cecd17589904f70471` on
`feature-C30E-CCTV` (`fork`). The E2.2f matrix is recorded before its
execution in `docs/experiments/evidence/C30E_E2_2F/qualification-matrix.md`.
No validator or recorder implementation file is authorized to change.

## E2.2f independent standalone qualification — proposed disposition

**Status:** bounded standalone examination complete; proposed PASS within the
tested scope, pending independent review. This is not self-acceptance and does
not qualify production observer integration or E2.3.

The accepted implementation remained
`b9a2d250a3f3afe553c8234be23ed2fa6191007a` (contract v7 / profile v6 /
provenance v6). The separate E2.2f harnesses and evidence were built from
checkout `adda8f165ea199f8f7a25169798f71514e5cd49d`. The pre-execution
independent matrix, commands, exact source/executable hashes, complete
outputs, statuses, results, limitations, and artifact manifest are under
`docs/experiments/evidence/C30E_E2_2F/`.

Strict normal and fail-fast ASan+UBSan independent semantic runs each passed
235 checks. Accepted-recorder integration passed in both modes using a real
nonempty collected event and copied post-shutdown manifest/FINAL stats;
removing the collected record while retaining expectation and counters
produced missing-identity and reconciliation findings rather than
completeness. All 18 observed validator allocation failures were fail-closed
in normal and sanitizer campaigns. Aggregate scratch was recalculated at
62,980,096 bytes (60.0625 MiB), below the 67,108,864-byte ceiling.
`analysis_eligibility` remained UNKNOWN.

The M4 evidence's 86-entry `SHA256SUMS` verifies and the original package was
not altered. Its validator public-header binding omission and manifest
executable-path discrepancy are recorded in a separate E2.2f amendment. A
fresh source/executable-bound recorder compatibility run supplies the missing
independent verification; the mismatch is not retroactively repaired.
ASan/UBSan leak detection was disabled and is not qualified. No substantive
validator defect was reproduced in this bounded campaign; this is not an
exhaustive correctness claim.

Harness construction failures and corrected test fixture assumptions remain
preserved and indexed. No validator or recorder production file changed.
The E2.2f `SHA256SUMS` covers and verifies 63 retained artifacts; its SHA-256
is `221c05a299baac4652922e8099a0849e0e41a8ecd534e145a200c2da14838aa2`.
Production observer integration remains unauthorized; stop before E2.3.
Evidence checkpoint commit `30488ff28fc9d95d93f7663e3ac23bc5aa9a0e50` was
pushed normally to `fork/feature-C30E-CCTV` and verified as the remote tip
before this handover-pointer follow-up. Unrelated worktree artifacts remain
untouched.

