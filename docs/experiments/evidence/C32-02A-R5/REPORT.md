# C32-02A-R5 — completeness and evidence-authority closure

Engineer: Qwen, model `b24f1655-12d1-441e-b6ae-e8ab5cfc46b7/qwen/qwen4-35b-a3b`
(model ID `b24f1655-12d1-441e-b6ae-e8ab5cfc46b7/qwen/qwen4-35b-a3b`),
GitHub Copilot App harness. Actual identities declared per assignment.
Assignment status: COMPLETE subject to successful publication and remote
verification reported in the final engineer response. Review: **PENDING**.
This is executor qualification, **not independent acceptance**.

## Authority and entry resolution

- Expected/actual baseline: `48098cfeb7aea743373374b50f66c5f71d7f0496`
  (the R4 publication revision). The isolated worktree
  `/Users/creemac/colibri/c32-02a-r3-isolated` was already detached at that
  exact revision and clean at entry.
- Authorized remote: `fork`, branch `exp/c31-01-cooperative-prefill`. Actual
  remote HEAD at entry matched the baseline; protected
  local/fork `main` remained
  `0a5504a1dc64f86fcd0fe7db298b0448c730e7e6`. Ancestry from the original
  baseline `9c2c6644b1a9512e4fcaa5b6f16b80fa96882427` re-verified.
- Independent review had reproduced the complete R4 output byte-for-byte from
  all seven authentic native inputs and confirmed the symmetric-deletion and
  incomplete-prefill defects closed; acceptance was withheld solely pending
  closure of F05-A and F05-B.
- Original checkout `/Users/creemac/colibri/colibri`: HEAD unchanged at
  `9c2c6644`. Before snapshots were captured at R5 entry. During the session
  the live status diverged by exactly four entries, all owned by the external
  brewer daemon working directory (`logs/tool-calls.2026-12-27.0.log.zip`
  added; `config.yaml`, `.brewer/atlassian-mcp-oauth.json`,
  `logs/brewer.2026-12-28.0.json` changed) and none written by this
  assignment; see `original-checkout-note.txt`. No colibri tracked file
  changed. After documenting that unrelated external activity the snapshots
  were re-baselined (1,637 untracked leaf entries,
  5,585,876,295 regular-file bytes) and final verification confirmed the
  before/after comparison identical (`environment.json`); no untracked file
  was substituted or transferred.
- Canonical handover `docs/sessions/COLIBRI_SESSION_HANDOVER.md` read at entry;
  this R5 section is prepended and all R4/R3/C30E history is retained.

## F05-A — incomplete call counted without a violation (closed)

The R4 completeness gate counted call records whose `incomplete` indicator
was not `false` into the per-arm `incomplete_call_records` summary but never
emitted a violation for them. Independent execution against actual R4 source
showed a measured B1 call marked `incomplete=true` producing
`incomplete_call_records=1`, completeness status `verified`, empty violations,
overall status `complete`, exit **0**. Diagnostic counters and refusal
behaviour disagreed: the gate recorded the anomaly and then ignored it.

### Defect demonstration and closure (executed here)

`qualification.py` extracts the **exact R4 production script** from baseline
Git object `48098cfe` and the R5 script from the working tree, and runs both
on the same disposable evidence derived from committed native records with
`incomplete=true` set on strictly matched selected B1 call
`request_id=2 call_id=2`:

- R4 baseline: exit **0**, status `complete`, completeness `verified`, empty
  violations, `incomplete_call_records=1` — **defect reproduced**;
- R5: exit **2**, status `insufficient_evidence`,
  `completeness.status: violations`, violation
  `B1: 1 call record(s) with incomplete indicator != false (true or missing):
  [(2, 2)]` — **closure demonstrated**.

Recorded in `f05a-defect-control.json`; the same pair plus the missing-
indicator case are permanent tests
(`test_incomplete_call_true_refused`,
`test_missing_incomplete_indicator_refused`). The R5 gate treats the
indicator exactly as the observer contract specifies: only `false` passes;
`true` and a missing key both violate, and the counter and the violation list
always agree.

## F05-B — circular publication authority (closed)

R4 `publication.py` anchored regeneration by reading the expected input
digests from the `input_sha256` block **of the derived result being
regenerated**. Any self-consistent derived result therefore authorized
whatever bytes it claimed. Independent execution demonstrated that an
incomplete digest inventory containing only `A0/request_map.json` allowed
regeneration against a mutation in `B1/observer.json`.

### Defect demonstration and closure (executed here)

The same qualification control builds a disposable evidence directory with a
genuine `A0/request_map.json` and a mutated `B1/observer.json`, plus a forged
single-entry inventory:

- R4 baseline `anchor(evidence, forged_results_path)`: **accepts** the forged
  inventory — **defect reproduced**;
- R5 `anchor(evidence)`: refuses with `publication refused: evidence
  B1/observer.json is not the authorized native evidence`; R5 `qualify()`
  also refuses; all existing publication targets and the authority file remain
  byte-identical — **closure demonstrated**.

Recorded in `f05b-defect-control.json`; permanent tests include
`test_r4_baseline_anchor_accepts_forged_inventory_r5_refuses`,
`test_authority_inventory_controls` and
`test_anchor_refusal_preserves_publication_targets`.

## The frozen native-evidence authority

`c/campaigns/c32_02a/NATIVE_EVIDENCE_AUTHORITY.json` (schema 1) lists the
**exact seven** required native input identities and their SHA-256 digests:

| Input | SHA-256 |
|---|---|
| `A0/request_map.json` | `f871035b9a06390ab98e9f73dbd74a20d282e3699eb92b450eee04b112f592fc` |
| `A1/observer.json` | `2662460083c728c955bf9ad589f286f175946c075a09bf1a629626df4f9faa84` |
| `A1/request_map.json` | `f871035b9a06390ab98e9f73dbd74a20d282e3699eb92b450eee04b112f592fc` |
| `B0/request_map.json` | `f871035b9a06390ab98e9f73dbd74a20d282e3699eb92b450eee04b112f592fc` |
| `B1/identity.json` | `006060fa5da0ecacafd485d33922634b8e539cf6270ad036bb7368fa4deda923` |
| `B1/observer.json` | `189610dd0066934e6c299d9ae90a846959cddd9612bbfe84c7acca166aa28889` |
| `B1/request_map.json` | `f871035b9a06390ab98e9f73dbd74a20d282e3699eb92b450eee04b112f592fc` |

Provenance: derived **once** by `shasum -a 256` directly over the committed
C32-01B live evidence files at commit `48098cfe`, independently of any C32-02A
derived result, then programmatically cross-checked to equal the `input_sha256`
recorded in both the published R4 result and the current results
(`authority-provenance.json`, `frozen_equals_r4_publication_record: true`,
`frozen_equals_committed_native_bytes: true`). The authority file itself is
covered by `SHA256SUMS.corrected` and by this evidence directory's manifest.

Enforcement in `publication.py`:

- `load_authority` refuses an unreadable, schema-invalid, or non-dict
  inventory; an inventory missing required entries
  (`inventory missing=[...]`) or carrying additional entries
  (`inventory additional=[...]`); and any digest that is not 64-character
  lowercase hex (`malformed`).
- `anchor(evidence)` re-hashes the **actual consumed** evidence bytes and
  requires every one of the seven authoritative digests to match; a missing
  or mutated file refuses with
  `publication refused: evidence ... is not the authorized native evidence`.
- `qualify()` additionally requires the fresh result's `input_sha256` to equal
  the frozen authority, so a modified derived result cannot authorize changed
  native evidence.
- Regeneration writes results, report and archives only; it **never rewrites
  the authority**. The authority is not derived from, and cannot be
  regenerated from, any economic result, archive, or fixture.

Authentic native evidence remains accepted:
`test_authentic_native_evidence_authority_accepted` verifies
`anchor(NATIVE) == frozen inputs == REQUIRED_INPUTS` and that every frozen
digest equals the current on-disk `shasum` of the native file.

## Qualification

**54/54 tests pass, zero failures**: 48 unchanged R4 tests + 6 new R5
production-path controls:

| New control | Demonstrated behaviour |
|---|---|
| `test_incomplete_call_true_refused` | `incomplete=true` measured call: exit 2, violation cites `(2, 2)`, counters agree |
| `test_missing_incomplete_indicator_refused` | `incomplete` key deleted: same refusal path |
| `test_authority_inventory_controls` | incomplete/extra/malformed/absent authority and mutated/absent evidence all refused with distinct reasons |
| `test_r4_baseline_anchor_accepts_forged_inventory_r5_refuses` | exact F05-B defect vs closure, same evidence |
| `test_authentic_native_evidence_authority_accepted` | frozen authority matches all seven live native files |
| `test_anchor_refusal_preserves_publication_targets` | refusal leaves archive, committed result/report and authority byte-identical |

Every refusal assertion checks exit 2, no traceback, `insufficient_evidence`,
violation fragments, nulled economic conclusions, surviving diagnostic counts,
report/JSON agreement, and preservation of all publication targets.

Retained R2 controls re-executed: exact R2 script from `9c2c6644` reports 297
unmatched vs independent 340, writes JSON then exits 1 with `TypeError`, and
stale/checksum-valid publications are rejected (`negative-controls.json`).

**Economics unchanged**: `economics-unchanged.json` compares the fresh R5
result against the R4 published result section by section — `input_sha256`,
`source_records`, `counts`, `f01`, `f02`, `f03` all identical
(`all_identical: true`); the R3→R4 economic-section identity also
re-verified. The R5 changes alter refusal behaviour and publication anchoring
only. The independent oracle, native byte preservation (112/112 live native
files vs baseline Git blobs), native manifest verification (114/114,
`native-checksums.log`), and deterministic fresh/committed/archived
reconciliation all re-passed. The screen remains `screening_inconclusive`;
no hurdle or matching semantics changed.

## Executed qualification commands

Working directory unless noted:
`/Users/creemac/colibri/c32-02a-r3-isolated`.

```sh
git rev-parse HEAD                      # 48098cfe... (exact baseline)
git status --porcelain                  # clean at entry
git ls-remote --heads fork exp/c31-01-cooperative-prefill main
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s c/campaigns/c32_02a -v
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/publication.py --regenerate
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/qualification.py > docs/experiments/evidence/C32-02A-R5/qualification.log
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/verify_environment.py
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/publication.py
git diff --check
```

Additional checksum commands, with the working directory changed as shown:

```sh
(cd docs/experiments/evidence/C32-01B && shasum -a 256 -c SHA256SUMS.corrected)
(cd c/campaigns/c32_02a && shasum -a 256 -c SHA256SUMS.corrected)
(cd docs/experiments/evidence/C32-02A-R5/published && shasum -a 256 -c SHA256SUMS)
(cd docs/experiments/evidence/C32-02A-R5 && shasum -a 256 -c SHA256SUMS)
```

All exited 0. Native manifest: **114/114** entries verify;
`native-checksums.log`. Final full-suite run: **54/54**, `tests.log` and
`qualification.log`.

## Qualification matrix

| ID | Result | Executed evidence |
|---|---|---|
| Q01 | PASS | Exact baseline, clean isolated worktree, actual remote HEAD, protected main, ancestry; `environment.json` |
| Q02 | PASS | 112/112 native byte preservation; native manifest 114/114; original checkout untouched by this assignment (`original-checkout-note.txt`) |
| Q03 | PASS | Frozen authority derived from committed native evidence, cross-checked against R4 and current results; `authority-provenance.json` |
| Q04 | PASS | F05-A defect reproduced against exact R4 baseline; closure demonstrated against R5 on identical evidence |
| Q05 | PASS | F05-B defect reproduced against exact R4 baseline; closure demonstrated by the frozen authority; targets preserved |
| Q06 | PASS | Six production-path negative controls plus inventory/anchor/target-preservation controls, all refused correctly |
| Q07 | PASS | Authentic native evidence accepted; status/exit contracts preserved: 0/1/2 semantics unchanged |
| Q08 | PASS | Economics identical to R4 publication in all six compared sections; independent oracle re-passed |
| Q09 | PASS | R2 negative controls re-executed with identical detections |
| Q10 | PASS | 54/54 tests; all 48 R4 tests retained unchanged |
| Q11 | PASS | Deterministic fresh/committed/archived reconciliation; manifests verified; R3/R4 archives untouched |
| Q12 | PASS | Read-only Git/hash checks and offline Python only; zero inference launches, zero Metal dispatches |

Q12 concerns actions by this engineer/session, not unrelated host activity.

## Files changed and reasons

- `c/campaigns/c32_02a/offline_analysis.py`: F05-A closure — incomplete call
  records (true or missing indicator) now emit explicit violations citing the
  offending identities; counters and refusals agree; no economic computation
  changed.
- `c/campaigns/c32_02a/publication.py`: F05-B closure — frozen authority
  loading/validation, independent anchoring of actually consumed bytes,
  fresh-result authority equality requirement; R5 archive target.
- `c/campaigns/c32_02a/NATIVE_EVIDENCE_AUTHORITY.json`: new frozen
  seven-input native-evidence digest authority with derivation provenance.
- `c/campaigns/c32_02a/test_production.py`: 6 R5 controls and helpers; all 48
  R4 tests retained.
- `c/campaigns/c32_02a/qualification.py`: R5 outputs, F05-A/F05-B defect
  demonstrations against exact R4 source, authority-provenance check,
  economics-unchanged verification; R2/R3 controls retained.
- `c/campaigns/c32_02a/verify_environment.py`: R5 snapshots, scope and
  expected-remote updates.
- `c/campaigns/c32_02a/README.md`: F05-A violation contract, frozen authority
  and anchoring, 54-test qualification, R5 archive paths.
- `c/campaigns/c32_02a/offline_analysis_results.json`,
  `offline_analysis_report.txt`, `SHA256SUMS.corrected`: regenerated;
  economic sections identical to R4; manifest now covers the authority file.
- New `docs/experiments/evidence/C32-02A-R5/`: this report, published
  JSON/report and manifest, execution logs, defect controls, authority
  provenance, economics comparison, oracle, negative controls, native
  preservation, original-checkout note and environment evidence; top-level
  self-excluding checksum manifest.
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md`: scoped R5 section prepended;
  R4, R3 and C30E history preserved.

No native evidence, engine/kernel, cooperative implementation, native runner,
protected branch, R3/R4 archive or C32-02B source changed.

## Publication and remaining limitations

Only descendant commits may be pushed, without force, using
`git push fork HEAD:refs/heads/exp/c31-01-cooperative-prefill`, after actual
remote re-verification at `48098cfe`. Actual published SHA and final
post-push preservation/clean-tree checks are reported in the final engineer
response, not fabricated as self-referential commit identities here.

The original checkout remains untouched by this assignment and is **not**
synchronized; the recorded external brewer-daemon activity is documented in
`original-checkout-note.txt`. The isolated worktree is retained for
independent review. The R3/R4 archives remain as history. No inference,
runtime or profitability acceptance is claimed; the completeness gate withholds
eligibility and the authority withholds anchoring, but neither creates a new
economic result. Stop after R5 publication. Next: **independent review**. Do
not start C32-02B.