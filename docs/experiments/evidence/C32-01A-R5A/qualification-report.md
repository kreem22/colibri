# C32-01A-R5A Qualification Evidence

**Status:** COMPLETE for this isolated correction; not self-accepted. Stop for independent review. This evidence does not qualify the campaign as runnable. R5D integration and executable identity binding remain deferred; do not initiate R5B or C32-01B.

## Reproduction and correction

Authorized baseline: `20f8d27f205898ea3f264fb925f52cbc3f1af645`. The committed baseline runner SHA256 was `0ceb43000f97da77f1b541113292c9d1af76e8895644fd48fc6ecfd051b657c0`. Its bootstrap strata were unique `(artifact_id, repetition)` identities, leaving singleton populations: after 10,000 resamples the two-block control returned `[+5%, +5%]`, despite exhaustive valid outcomes `[+20%, +5%, +5%, -10%]`. A second baseline replay used deterministic fixture records and showed `passed_screening` with opposite-direction observer-on/off policy contrasts.

The corrected estimator validates unique block identities separately, requires repetitions 1 and 2 within each artifact, and resamples paired repetition blocks within artifact strata. The two-block result is `[-10%, +20%]`, matching the independently enumerated exhaustive bounds; identical observations still yield a legitimately degenerate interval. The interval remains conditional within the two observed launches, not a launch-level interval.

Coverage now reports structural candidates, selections, attempts, refusals, completions, postdispatch failures, participation, and separate call/pair/prefill matching ratios. Request/call identities and counts are reconciled independently against prefill group counts and C31 diagnostics. Missing or unmatched records remain explicit; missing data is not removed from the population denominator. The 80% matching floor is retained.

Actual analyzer controls show:

| Control | Measured result | Decision |
|---|---|---|
| Matching coverage | 0%, 79%, 80%, 81%, 100% | Exact expected ratios; 80% is the inclusive floor |
| Zero eligible selections among 10 structural opportunities | Participation 0%; call/pair matching undefined | No affirmative matching decision |
| Asymmetric selected populations | 6 canonical vs. 4 cooperative; call match 66.67%, completed-pair match 100% | Preserves population asymmetry |
| Opposite policy contrasts | Observer-off +0.20%; observer-on −1.0913%; observer interference acceptable | Whole-prefill may be affirmative conditionally; overall remains `screening_inconclusive` |
| Material observer interference | 10% whole-prefill reduction with 2% observer shift | Whole-prefill and overall verdicts remain inconclusive |
| Point estimate clears 5%, conservative bound does not | Selected-call point 5.50%, lower bound 4.60% | Selected-call verdict inconclusive |

Conservative hurdles remain 5% for selected grouped calls and 1% for whole-prefill. Pair economics, selected-call economics, whole-prefill economics, observer interference, observer-on/off consistency, matching sufficiency, and overall screening are reported separately.

## Commands and results

| Command | Result |
|---|---|
| `PYTHONDONTWRITEBYTECODE=1 python3 docs/experiments/evidence/C32-01A-R5A/baseline-bootstrap-reproduction.py` | Exit 0; baseline interval reproduced at +5%/+5% |
| `PYTHONDONTWRITEBYTECODE=1 python3 docs/experiments/evidence/C32-01A-R5A/baseline-economic-reproduction.py` | Exit 0; baseline incorrectly passed despite contradictory policy contrasts |
| `(cd c/campaigns/c32_01b && python3 test_runner.py -v)` | Exit 0; 17 preserved baseline runner tests |
| `PYTHONDONTWRITEBYTECODE=1 python3 docs/experiments/evidence/C32-01A-R5A/qualification.py` | Exit 0; corrected statistical, coverage, and actual analyzer controls |
| `(cd c/campaigns/c32_01b && PYTHONDONTWRITEBYTECODE=1 python3 test_runner.py -v)` | Exit 0; 25 runner tests passed |
| `cd c/campaigns/c32_01b && python3 -m py_compile runner.py test_runner.py && python3 test_runner.py -v && cd ../../.. && git diff --check` | Exit 0 |

Raw command output is preserved in the adjacent `*.txt` files. The deterministic analyzer tests use only harmless local Python fixtures; no model or Metal work was started.

Comprehensive `SHA256SUMS` manifests are generated and verified for the repository evidence directory and external archive after all artifacts are finalized; each manifest omits only itself.

## Source and publication identities

| Source | SHA256 |
|---|---|
| `c/campaigns/c32_01b/runner.py` | `b8b5251857588e9ef626d9bacd5d93da755e3e2ade1987e908a203105973b9a2` |
| `c/campaigns/c32_01b/test_runner.py` | `83eda6445274ef72f4b31bbf28bd0c6acc6f45df9b5a1085ea5fab228d55ad88` |

Implementation commit: `40a5d595eb923e9554f3afe89ee5b1ac6332dcae`. Evidence is committed separately; its commit identity is recorded in the assignment completion report.

Before publication, `fork` feature branch was at baseline `20f8d27f205898ea3f264fb925f52cbc3f1af645`. Protected refs were verified as:

| Branch | Verified SHA |
|---|---|
| `feature-C30E-CCTV` | `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5` |
| `review/C30E-F01-ownership` | `9b8a4ad8a7c8f289f21fece444238a43fee6e1d3` |
| `exp/pre-c31-05-phase-workers` | `2b468176c9ac0368370fbbc700b426a593185887` |

## Scope and session

- Repository/branch: `JustVugg/colibri`, `exp/c31-01-cooperative-prefill`
- Session: `2a0aa92f-3888-41fa-9436-0f74c89a3bf6`
- Engineering agent: GitHub Copilot, Auto routing
- Actual model ID/provider/reasoning mode: not exposed by this Auto session
- Runtime/harness: GitHub Copilot app, local in-place session; Python 3.14.8 / unittest
- Model launches: 0
- Metal dispatches: 0
- No live campaign initialization, C changes, C31 policy changes, watchdog changes, executable replacement, cache-observation correction, or protected branch changes were made.
- Archive destination: `~/colibri/Colibri-Research-Archive/C32-01A-R5A/`
