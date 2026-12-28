# C32-02A-R4 — native evidence completeness gate

Engineer: Qwen, model `b24f1655-12d1-441e-b6ae-e8ab5cfc46b7/qwen/qwen4-35b-a3b`
(model ID `b24f1655-12d1-441e-b6ae-e8ab5cfc46b7/qwen/qwen4-35b-a3b`),
GitHub Copilot App harness. Actual identities declared per assignment.
Assignment status: COMPLETE subject to successful publication and remote
verification reported in the final engineer response. Review: **PENDING**.
This is executor qualification, **not independent acceptance**.

## Authority and entry resolution

- Expected/actual baseline: `0f0c23546628733f41cfed71b413372202960940`
  (the R3 publication revision). The isolated worktree
  `/Users/creemac/colibri/c32-02a-r3-isolated` was already detached at that
  exact revision and clean at entry.
- Authorized remote: `fork`, branch `exp/c31-01-cooperative-prefill`. Actual
  remote HEAD at entry matched the baseline; protected
  local/fork `main` remained
  `0a5504a1dc64f86fcd0fe7db298b0448c730e7e6`. Ancestry from the original
  baseline `9c2c6644b1a9512e4fcaa5b6f16b80fa96882427` re-verified.
- Independent review had confirmed the R3 numerical findings, publication
  revision, protected remote main and unchanged native evidence Git tree;
  acceptance was withheld solely pending closure of completeness defect F05.
- Original checkout `/Users/creemac/colibri/colibri`: HEAD unchanged at
  `9c2c6644`, 1,636 untracked leaf entries / 5,584,679,981 regular-file bytes.
  Before snapshots `c32-r4-original-status-before.txt` and
  `c32-r4-original-untracked-before.json` were captured in the approved
  temporary directory and compared unchanged after all work
  (`environment.json`); no untracked file was substituted or transferred.
- Canonical handover `docs/sessions/COLIBRI_SESSION_HANDOVER.md` read at entry;
  this R4 section is prepended and all R3/C30E history is retained.

## F05 — the independently confirmed completeness defect

R3 derived expected call identities from the **union of the observed A1/B1
identities**. Symmetric record omissions shrink both sides equally and are
therefore invisible to its matching logic. The independent reviewer executed
the published R3 production code on a disposable single-request fixture derived
from committed native records and observed:

1. complete 40-call control: exit 0, complete;
2. the same strictly matched selected call deleted from both arms, retaining
   declared 40-call metadata: exit 0, complete;
3. B1 prefill `complete=false`, `dropped_calls=1`: exit 0, complete;
4. publication regenerated from symmetrically truncated records: accepted;
5. publication freshness verification against the regenerated incomplete
   result: accepted (the incomplete result was internally consistent, so the
   freshness gate could not detect it).

These were independently executed findings, not hypothetical concerns.

### Defect demonstration and closure (executed here)

`qualification.py` extracts the **exact R3 production script** from baseline Git
object `0f0c2354` and the R4 script from the working tree, and runs both on the
same disposable truncated evidence (strictly matched selected call
`request_id=2 call_id=2` deleted from both arms, declared metadata retained):

- R3 baseline: exit **0**, status `complete`, no completeness block —
  **defect reproduced**;
- R4: exit **2**, status `insufficient_evidence`,
  `completeness.status: violations` — **closure demonstrated**.

Recorded in `r3-defect-control.json`; the same pair is a permanent test
(`test_r3_baseline_accepts_symmetric_deletion_r4_refuses`).

## The completeness gate

Requirements are derived from the **actual C32-01B runner observer contract**
(`c/campaigns/c32_01b/runner.py`, `observer_records` / `_coverage_accounting`
semantics), never from equality between two observation populations. For each
arm the gate reconciles:

- observer declared `call_count` against actual call records;
- per-request prefill `grouped_calls` and `recorded_calls` counters against
  actual recorded call identities, including the contiguous `1..grouped_calls`
  identity contract;
- prefill completion (`complete is True`), `dropped_calls == 0`, and unique
  integer prefill request identities covering all 12 declared prefill
  requests (missing identities listed explicitly);
- presence of every required measured request (missing measured-request
  evidence refuses publication);
- call-level `incomplete` indicators and duplicate `(request_id, call_id)`
  identities;
- attachment of every call to its request's prefill summary.

A clean gate records `completeness.status: verified` with per-arm summaries
(declared vs actual counts, prefill totals, dropped totals, duplicate/missing
lists, declared vs observed measured identities). On the frozen native
evidence: A1 and B1 each declare 480 calls with 480 actual records, 12/12
complete prefill summaries, 0 total dropped calls, no duplicate or missing
prefill identities, and 400 declared measured call identities equal to 400
observed.

Any violation sets `status: violations`, adds the `completeness gate` refusal
reason, forces `status: insufficient_evidence` with exit **2**, and nulls all
ratio/reduction/coverage/share/savings/ceiling conclusions in both populations
while preserving diagnostic counts and accumulated ns. The established status
and exit contracts are unchanged: **0** complete, **1** invalid input/IO,
**2** insufficient evidence. The gate only ever withholds publication
eligibility; it never fabricates completeness. Equality between arms
establishes nothing: declarations are reconciled against records and records
against the runner contract.

### Fixture integrity versus native authenticity

The gate verifies self-consistency; authenticity is a separate question.
`publication.py` now **anchors** production regeneration to the authorized
native evidence: before any publication target is written, it re-hashes the
actual evidence files and compares them against the `input_sha256` digests
recorded in the committed result. A disposable fixture rewritten to be fully
self-consistent (counter decrements, contiguous identities) passes the gate
and the CLI with exit 0, yet publication refuses it with
`publication refused: evidence ... is not the authorized native evidence` and
leaves every existing target byte-identical
(`test_selfconsistent_fixture_passes_gate_but_publication_refused`). Native
regeneration remains anchored to the frozen authorized evidence; the R3
archive is untouched.

## Qualification

**48/48 tests pass, zero failures**: 22 unchanged unit tests + 16 unchanged
R3 production-path tests + 10 new R4 production-path controls:

| New control | Demonstrated refusal |
|---|---|
| `test_symmetric_selected_call_deletion_refused` | strictly matched selected call deleted from both arms |
| `test_symmetric_nonselected_call_deletion_refused` | non-selected call deleted from both arms |
| `test_declared_vs_actual_call_count_refused` | declared 479 and 481 vs 480 actual records |
| `test_incomplete_prefill_refused` | `complete=false` |
| `test_nonzero_dropped_calls_refused` | `dropped_calls=1` |
| `test_duplicate_prefill_identity_refused` | duplicate prefill request identity in both arms |
| `test_missing_measured_request_refused` | measured request 12 prefill evidence removed |
| `test_gate_refusal_preserves_publication_targets` | committed result and unrelated sentinel preserved |
| `test_r3_baseline_accepts_symmetric_deletion_r4_refuses` | F05 defect vs closure, same evidence |
| `test_selfconsistent_fixture_passes_gate_but_publication_refused` | anchor refuses synthetic fixture |

Every refusal assertion checks exit 2, no traceback, `insufficient_evidence`,
violation fragments, nulled economic conclusions, surviving diagnostic counts,
report/JSON agreement, and preservation of all publication targets.

Retained R2 controls re-executed: exact R2 script from `9c2c6644` reports 297
unmatched vs independent 340, writes JSON then exits 1 with `TypeError`, and
stale/checksum-valid publications are rejected (`negative-controls.json`).

**Economics unchanged**: `economics-unchanged.json` compares the fresh R4
result against the R3 published result section by section — `input_sha256`,
`source_records`, `counts`, `f01`, `f02`, `f03` all identical. The R4 result
adds only the top-level `completeness` block. The independent oracle, native
byte preservation (112/112 live native files vs baseline Git blobs), native
manifest verification (114/114), and deterministic fresh/committed/archived
reconciliation all re-passed. The screen remains `screening_inconclusive`;
no hurdle or matching semantics changed.

## Executed qualification commands

Working directory unless noted:
`/Users/creemac/colibri/c32-02a-r3-isolated`.

```sh
git rev-parse HEAD                      # 0f0c2354... (exact baseline)
git status --porcelain                  # clean at entry
git ls-remote --heads fork exp/c31-01-cooperative-prefill main
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s c/campaigns/c32_02a -v
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/publication.py --regenerate
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/qualification.py > docs/experiments/evidence/C32-02A-R4/qualification.log
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/verify_environment.py
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/publication.py
git diff --check
```

Additional checksum commands, with the working directory changed as shown:

```sh
(cd docs/experiments/evidence/C32-01B && shasum -a 256 -c SHA256SUMS.corrected)
(cd c/campaigns/c32_02a && shasum -a 256 -c SHA256SUMS.corrected)
(cd docs/experiments/evidence/C32-02A-R4/published && shasum -a 256 -c SHA256SUMS)
(cd docs/experiments/evidence/C32-02A-R4 && shasum -a 256 -c SHA256SUMS)
```

All exited 0. Native manifest: **114/114** entries verify;
`native-checksums.log`. Final full-suite run: **48/48**, `tests.log` and
`qualification.log`.

## Qualification matrix

| ID | Result | Executed evidence |
|---|---|---|
| Q01 | PASS | Exact baseline, clean isolated worktree, actual remote HEAD, protected main, ancestry; `environment.json` |
| Q02 | PASS | 112/112 native byte preservation; native manifest 114/114; original checkout untouched |
| Q03 | PASS | Gate derived from C32-01B runner contract; native evidence `verified` with per-arm summaries |
| Q04 | PASS | F05 defect reproduced against exact R3 baseline; closure demonstrated against R4 on identical evidence |
| Q05 | PASS | Eight production-path negative controls plus target-preservation and anchor controls, all refused correctly |
| Q06 | PASS | Self-consistent synthetic fixture passes gate/CLI yet publication refuses via native anchor |
| Q07 | PASS | Status/exit contracts preserved: 0/1/2 semantics unchanged; refusals null conclusions, preserve diagnostics |
| Q08 | PASS | Economics identical to R3 publication in all six compared sections; independent oracle re-passed |
| Q09 | PASS | R2 negative controls re-executed with identical detections |
| Q10 | PASS | 48/48 tests; all 38 R3 tests retained unchanged |
| Q11 | PASS | Deterministic fresh/committed/archived reconciliation; manifests verified; R3 archive untouched |
| Q12 | PASS | Read-only Git/hash checks and offline Python only; zero inference launches, zero Metal dispatches |

Q12 concerns actions by this engineer/session, not unrelated host activity.

## Files changed and reasons

- `c/campaigns/c32_02a/offline_analysis.py`: completeness gate, `completeness`
  results block, refusal reason and conclusion-zeroing pass; no economic
  computation changed.
- `c/campaigns/c32_02a/publication.py`: R4 archive target and native-evidence
  anchor executed before any publication write.
- `c/campaigns/c32_02a/test_production.py`: 10 R4 controls and fixture helpers;
  all 16 R3 production tests retained.
- `c/campaigns/c32_02a/qualification.py`: R4 outputs, F05 defect/closure
  control, economics-unchanged verification; R2 controls retained.
- `c/campaigns/c32_02a/verify_environment.py`: R4 snapshots, scope and
  expected-remote updates.
- `c/campaigns/c32_02a/README.md`: gate contract, anchoring, 48-test
  qualification, R4 archive paths.
- `c/campaigns/c32_02a/offline_analysis_results.json`,
  `offline_analysis_report.txt`, `SHA256SUMS.corrected`: regenerated; economic
  sections identical to R3, `completeness` block added.
- New `docs/experiments/evidence/C32-02A-R4/`: this report, published
  JSON/report and manifest, execution logs, defect control, economics
  comparison, oracle, negative controls, native preservation and environment
  evidence; top-level self-excluding checksum manifest.
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md`: scoped R4 section prepended;
  R3 and C30E history preserved.

No native evidence, engine/kernel, cooperative implementation, native runner,
protected branch, R3 archive or C32-02B source changed.

## Publication and remaining limitations

Only descendant commits may be pushed, without force, using
`git push fork HEAD:refs/heads/exp/c31-01-cooperative-prefill`, after actual
remote re-verification at `0f0c2354`. Actual published SHA and final
post-push preservation/clean-tree checks are reported in the final engineer
response, not fabricated as self-referential commit identities here.

The original checkout remains untouched and is **not** synchronized. The
isolated worktree is retained for independent review. The R3 archive remains
as history. No inference, runtime or profitability acceptance is claimed; the
completeness gate withholds eligibility but creates no new economic result.
Stop after R4 publication. Next: **independent review**. Do not start C32-02B
or self-accept.