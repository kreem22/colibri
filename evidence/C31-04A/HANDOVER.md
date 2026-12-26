# C31-04A handover (append-only)

## Entry 1 — 2026-12-26

Completed the assigned readiness obligations on
`exp/c31-01-cooperative-prefill`, based on
`d06a5f968f1e6d8510a375c0cdc589e798020a59`.

- Final engine revision: `777ca8c2c04fc6d01d967ac71f26883795f0b4f0`.
- Final experimental executable SHA-256:
  `00a2e07cb862bc4f4622dcff624e544e21cd20c9c6107411f0740caaefc1436e`.
- Final normal and fail-fast ASan/UBSan qualification:
  `raw/qualification-20261226-r3/`; all original controls and preserved
  acquisition suites passed, with expected negative-control exits and recorded
  ZC-specific skips.
- C31-04A fixture suite: 24/24 passed.
- Real runner preflight: pending final evidence publication at time of this
  entry. It must remain non-mutating; do not run `init` or `run`.
- Real-model launches: 0. Metal dispatches: 0. Future launch budget: 2.
- Historical manifest location is clarified in
  `SUPPLEMENTAL_EVIDENCE.md`; historical manifests remain unchanged.
- Supported runtime envelope and its single-holder limits are recorded in
  `SUPPORTED_RUNTIME.md`. No general race-freedom claim.
- No historical budgets, ledgers, runners, protected refs, Brewer state, or
  R3/CCTV campaign artifacts were intentionally changed.

**STOP FOR INDEPENDENT REVIEW.** This work is not self-accepted. R3 remains
STOPPED. Any subsequent change or real-model launch requires independent
review and the applicable authorization.

## Entry 2 — final pinned qualification and preflight

The final qualification on implementation revision
`777ca8c2c04fc6d01d967ac71f26883795f0b4f0` is
`raw/qualification-20261226-r4/`; it passed after the production-build
warning-only follow-up commit. All original controls, preserved acquisition
suites, four independent-process participation arms, and targeted
second-allocation cleanup checks passed with the documented expected exits and
skips. The campaign runner fixture suite passed 25/25, including invalid
canonical-continuation diagnostics.

The real runner `preflight` passed without model startup or campaign
initialization. Its captured output is
`~/colibri/Colibri-Research-Archive/C31-04A/preflight.json`. It records the
exact implementation revision and executable SHA-256, canonical output
identities, model/client/workload identities, protected refs, and explicit
future switch matrix. `live_campaign_initialized=false`,
`launches_consumed=0`, and `future_launch_budget=2`.

The acquisition argument remains limited to the supported single-holder
runtime in `SUPPORTED_RUNTIME.md`; it is not general race-freedom. No real
launch, Metal dispatch, campaign initialization, retry, or R3/CCTV modification
occurred. Continue to stop for independent review; R3 remains STOPPED.

The preliminary `r1`, `r2`, and `r3` output directories referenced by Entry 1
are preserved verbatim under
`~/colibri/Colibri-Research-Archive/C31-04A/preliminary/`; they are superseded
by the committed final `r4` qualification and are kept outside the repository
to avoid publishing redundant 129 MiB of interim logs.

## Entry 3 — first publication push verification

On 2026-12-26, evidence commit
`a6918799b727b3d92bfc567421f44c3d5422b88a` was pushed to
`fork` (`https://github.com/kreem22/colibri.git`) on the authorized branch
`exp/c31-01-cooperative-prefill`. Immediately afterward, `git ls-remote`
reported that exact remote HEAD. The protected refs still matched the
authorized revisions: `feature-C30E-CCTV` at
`0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`,
`review/C30E-F01-ownership` at
`9b8a4ad8a7c8f289f21fece444238a43fee6e1d3`, and
`exp/pre-c31-05-phase-workers` at
`2b468176c9ac0368370fbbc700b426a593185887`.

This append is a separate evidence-only update; verify the branch again after
publishing it. No model launches or Metal dispatches were made. Stop for
independent review; R3 remains STOPPED.
