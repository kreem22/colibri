# C32-02A-R3 — offline correction and qualification

Engineer: OpenAI GPT-6.1 Sol (`openai/gpt-6.1-sol`), OpenCode harness.
Assignment status: COMPLETE subject to successful publication and remote
verification reported in the final engineer response. Review: **PENDING**.
This is executor qualification, **not independent acceptance**.

## Authority and entry resolution

- Baseline: `9c2c6644b1a9512e4fcaa5b6f16b80fa96882427`.
- Authorized remote: `fork`, branch `exp/c31-01-cooperative-prefill`.
  Actual remote and local tracking reference matched baseline. The original
  branch's missing upstream configuration was left unchanged.
- Isolated detached worktree: `/Users/creemac/colibri/c32-02a-r3-isolated`,
  created at the exact baseline, initially clean; all seven analysis inputs
  and all 112 native campaign files are tracked. No untracked file was
  substituted or transferred from the original worktree.
- Canonical handover: `docs/sessions/COLIBRI_SESSION_HANDOVER.md`. Its header
  explicitly gives the plural path; tracked history includes `0c6f18b4`,
  `150e93f6`, `a4e627c7`. No singular-path file is tracked.
  The older C30E resume card is historical, not C32 branch authority.
  Current campaign authority is also established by `ed034734`, `502018c9`,
  `1d8c4db6`, `9c2c6644` and the owner's entry-resolution authorization.
  No substantive source/authorization contradiction was found.
- Instructions reviewed: canonical handover and `CONTRIBUTING.md`; no repository
  `AGENTS.md` was found. General build/model checks are outside this assignment.
- Protected local/fork remote `main`:
  `0a5504a1dc64f86fcd0fe7db298b0448c730e7e6`.
  Upstream origin main is a distinct reference,
  `3f367b9bd0b426db1856948c0df94219e1b1a0b7`, not the fork publication target.
- Original worktree: 118 normal status entries, all untracked; expanded to
  1,636 untracked leaf entries, 5,584,679,981 regular-file bytes.
  Original status and every untracked file's SHA-256/size (or symlink target)
  were captured, then compared unchanged. `environment.json` records digests
  and prepublication verification. Full before snapshots remain in the approved
  OpenCode temporary directory as `c32-r3-original-status-before.txt` and
  `c32-r3-original-untracked-before.json`; unrelated content is not published.

## F01 — derived artifact inventory and reconciliation

The committed and both external historical result JSON files were identical
stale first-implementation results (SHA-256
`9e1e14e38f77f6eea320801c477b55a4a68851754ab6d4d49c6011e47f2b7e68`).
They omitted R2 population-separated row/group coverage and direct-savings
fields. R2's archive manifest authenticated those stale bytes successfully.
The committed analysis manifest also still bound the original script, not the
R2 implementation. Neither check established semantic currency.

| Affected artifact | R3 disposition / authoritative replacement |
|---|---|
| `c/campaigns/c32_02a/offline_analysis_results.json` | Regenerated from native records, schema 2, all current structured fields |
| `c/campaigns/c32_02a/SHA256SUMS.corrected` | Regenerated, binds all analysis/qualification Python sources and current result/report; self-excluding |
| External `C32-02A/offline_analysis_results.json`, `offline_analysis.log` | Historical, stale interpretation; superseded by current result/report and `published/` |
| External `C32-02A/offline_analysis.py` | Original implementation snapshot; superseded by committed R3 source |
| External `C32-02A/FINDINGS.md`, `CORRECTION_C32-01B.md` | Historical erroneous semantics, mixed populations/hurdle interpretation; R2 corrections and this report supersede |
| External `C32-02A-R2/offline_analysis_results.json`, `offline_analysis.log` | Historical stale machine/readable publication; superseded by R3 result/report |
| External `C32-02A-R2/offline_analysis.py`, `test_offline_analysis.py`, `raw_test_output.txt` | Historical R2 source and limited 22-test qualification; replaced for current use by committed R3 source and 38-test logs |
| External `C32-02A-R2/CORRECTION_C32-02A-R2_F01.md` through `_F04.md` | Historical supplemental reports reviewed; numerical corrections reproduced, but blanket dynamic-metadata/qualification claims were insufficient; this report qualifies actual production execution |
| External `C32-02A-R2/SHA256SUMS` | Retained historical authentication, **not** freshness; superseded for current use by R3 manifests plus execution gate |
| Existing C32-01B native outputs, analyzer JSON, completion/preflight reports and manifests | Preserved unchanged; historical screen remains inconclusive, not reclassified |

All external archive bytes remain untouched; their complete inventory is in
`historical-archive-inventory.json`. This assignment establishes a new
**tracked authoritative R3 archive** at `published/`, rather than silently
rewriting historical R2 evidence. Fresh CLI output, committed current output
and R3 archived output must agree on the entire recursive schema, JSON types,
all semantic values and deterministic readable representation. Source/input
hashes and manifests are checked separately. There is no expected-field-count
shortcut. Both copies currently contain the regenerated F03 schema (49 fields,
reported here as an observation, not used as a qualification condition).

Authoritative procedure and status contract:
[`c/campaigns/c32_02a/README.md`](../../../../c/campaigns/c32_02a/README.md).

## F02 — dynamic metadata and independent reproduction

`unmatched_count` is computed from valid-selected intersecting identities minus
strict matches; field counts and reason are computed from actual differences.
Policy metadata is loaded from B1 identity and included in the input digests.
Expert-group participation is summed from processed selected-expert records,
not a hardcoded observed count. Related outputs were audited: timing, count,
row and group numerators/denominators are computed from processed records.
Source facts (schema contract, slot semantics and one-attempt enforcement) are
not observational constants.

`independent-oracle.json` is calculated by separate test code reading the native
records, without calling production matching/reduction helpers:

| Population | Matched | Pair reduction | Selected-call reduction | Direct pair savings / whole prefill |
|---|---:|---:|---:|---:|
| Frozen | 43/340 | 14.407437% | 0.239997% | 0.007948636% |
| Exploratory | 340/340 | 21.894835% | 4.334260% | 0.113138190% |

Whole canonical prefill: 121,467,384,000 ns. Total routed rows: 1,168,640;
nonempty expert groups: 67,640. Frozen/exploratory paired rows: 938 / 7,474.
Corresponding pair-row coverage: 0.080264% / 0.639547%;
expert-group coverage: 0.127144% / 1.005322%.
No pair/selected-call or strict/exploratory reduction is substituted.
These are descriptive arithmetic, not causal whole-prefill performance claims.
The existing screen remains `screening_inconclusive`; hurdles and runner unchanged.

## F03 — insufficient evidence and publication lifecycle

The CLI computes and serializes both representations before output writes.
Zero matched timing populations yield explicit population/global
`insufficient_evidence`, null conclusions, and exit 2. No matching denominator
yields null matching coverage. Missing/zero prefill timing nulls prefill-based
conclusions. Zero routed-row/group denominators null their coverage metrics.
Raw counts/ns stay diagnostic; JSON and readable report contain identical data.
Malformed input exits 1 without an unhandled traceback or new successful output.

`publication.py` stages the actual CLI execution. A nonzero analysis exit
cannot change current publication targets, even with `--regenerate`. Tests
verify existing sentinel archive bytes and the committed result remain
untouched. Existing snapshots are never proof that a new execution succeeded.
An interrupted multi-file regeneration is not transactional; the final full
freshness gate must pass before commit/push and rejects partial inconsistency.

## F04 — production qualification and original-defect controls

38 tests pass, zero failures: **22 unchanged retained + 16 new production-path
tests**. The new expectations are independently calculated from records.
Tests mutate timing, paired rows, routed rows, group totals, slot/layer identity
and policy; exercise zero matches, zero valid population, zero denominators,
missing prefill, malformed JSON, report lifecycle, publication isolation,
freshness and deterministic bytes.

Actual R2 code is extracted read-only from the baseline Git object and run on
disposable copies of native inputs. `negative-controls.json` records:

- independent mismatch count **340**, R2 reported **297**;
- R2 wrote JSON, then exited **1** with **TypeError**;
- the **same** metadata and lifecycle assertions reject R2 and pass R3;
- stale baseline results are rejected, while a separate production-gate test
  proves a same-schema modified archive with a successfully verified checksum
  is also rejected. Missing fields, type changes and semantic changes fail.

These are expected negative-control detections, not suite failures.

## Executed qualification commands

Working directory unless noted:
`/Users/creemac/colibri/c32-02a-r3-isolated`.

```sh
git worktree add --detach /Users/creemac/colibri/c32-02a-r3-isolated 9c2c6644b1a9512e4fcaa5b6f16b80fa96882427
git status --porcelain
git rev-parse HEAD
git ls-remote --heads fork exp/c31-01-cooperative-prefill main
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s c/campaigns/c32_02a -v
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/publication.py --regenerate
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/qualification.py > docs/experiments/evidence/C32-02A-R3/qualification.log
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/verify_environment.py
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_02a/publication.py
git diff --check
```

The initial worktree-add command ran in the original checkout, before any
implementation. The initial exploratory test run was 33/33; the final retained
campaign is **38/38**, logged in `tests.log` and `qualification.log`.
The authoritative regeneration/freshness commands exited 0.

Additional checksum commands, with the working directory changed as shown:

```sh
(cd docs/experiments/evidence/C32-01B && shasum -a 256 -c SHA256SUMS.corrected)
(cd c/campaigns/c32_02a && shasum -a 256 -c SHA256SUMS.corrected)
(cd docs/experiments/evidence/C32-02A-R3/published && shasum -a 256 -c SHA256SUMS)
(cd docs/experiments/evidence/C32-02A-R3 && shasum -a 256 -c SHA256SUMS)
```

Native manifest: **114/114** entries verify; `native-checksums.log`.
Byte-for-byte comparison to baseline Git blobs: **112/112** live native files;
`native-preservation.json`. The external historical R2 archive checksum
verification also exits 0; `historical-r2-checksums.log` deliberately records
that authentication does not imply freshness.

## Qualification matrix

| ID | Result | Executed evidence |
|---|---|---|
| Q01 | PASS | Exact baseline, detached clean worktree entry, local tracking/actual fork HEAD; `environment.json` and entry verification |
| Q02 | PASS | 112/112 byte comparisons, baseline SHA-256 inventory; native manifest 114/114 |
| Q03 | PASS | Independent raw-record oracle and production comparisons; numerical table above |
| Q04 | PASS | Production freshness gate compares both full current JSON/report copies and manifests |
| Q05 | PASS | Slot/layer/policy/timing/row/group mutation tests against independent expectations |
| Q06 | PASS | Strict-zero, both-zero and zero-valid-population CLI lifecycle tests, exit 2 without traceback |
| Q07 | PASS | Failed generation preserves archive sentinel/current result; invalid input publishes no new successful outputs |
| Q08 | PASS | Actual R2 340-vs-297, TypeError-after-JSON and stale-checksum-valid controls |
| Q09 | PASS | 38/38 tests, zero failures; original 22 unchanged |
| Q10 | PASS | Repeated CLI JSON/report byte comparison and repeated fresh-to-publication reconciliation |
| Q11 | PASS | Protected main unchanged; scoped changes only; native/kernel/runner sources unchanged |
| Q12 | PASS | This assignment executed only read-only Git/hash checks and offline Python; zero inference launches, zero Metal dispatches |

Q12 concerns actions by this engineer/session, not unrelated host activity.

## Files changed and reasons

- `c/campaigns/c32_02a/offline_analysis.py`: dynamic metadata, safe insufficient
  evidence contract, input identities, deterministic representations.
- `offline_analysis_results.json`, new `offline_analysis_report.txt` in that
  directory: fully regenerated current derived evidence.
- `SHA256SUMS.corrected` there: current self-excluding source/result manifest.
- New `publication.py`: actual-entry-point regeneration, fail-closed publication
  and full-schema/type/content freshness reconciliation.
- New `test_production.py`: 16 independent production-path controls.
- New `qualification.py`: repeatable tests, native byte preservation, independent
  oracle, actual R2 negative-control evidence and repeated freshness gate.
- New `verify_environment.py`: original checkout status/byte preservation,
  remote/main/ancestry/scope verification without modifying tracking.
- New `README.md`: authoritative commands, statuses/nullability/exit lifecycle,
  supersession and nontransactional-write limits.
- New `docs/experiments/evidence/C32-02A-R3/`: this report, current archived
  JSON/report and manifest, execution logs, independent oracle,
  negative-control, native preservation, historical inventory and environment
  evidence; top-level self-excluding checksum manifest.
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md`: scoped C32 continuation only;
  original C30E history preserved.

No native evidence, engine/kernel, cooperative implementation, original
qualification file, native runner, protected branch or C32-02B source changed.

## Publication and remaining limitations

Only descendant commits may be pushed, without force, using
`git push fork HEAD:refs/heads/exp/c31-01-cooperative-prefill`, after actual
remote re-verification at the original baseline. Actual published SHA and final
post-push preservation/clean-tree checks are reported in the final engineer
response, not fabricated as self-referential commit identities here.

The original checkout remains on baseline and is **not** synchronized/reset.
The owner must decide when/how to synchronize it while preserving its 118
untracked status entries. The isolated worktree remains for independent review.
Historical external archives intentionally remain superseded, not silently
rewritten. A separate R1 report is not tracked; available R2 supplemental
corrections and current production history were reviewed, without asserting
independent R1 acceptance.

No outstanding implementation blocker is known. No inference, runtime or
profitability acceptance is claimed. Stop after R3 publication. Next:
**C32-02A-Q, independent review**. Do not start C32-02B or self-accept.
