# C31-02A-R3 — Mandatory completion report

Engineering agent: Chit (CoffeeTime Brewer collaborative agent)
Actual engineering model ID: qwen/qwen4-35b-a3b (runtime-configured effective model)
Provider: not independently verifiable from the runtime configuration
Runtime: CoffeeTime Brewer (Café) agent runtime
Session: current Café session continuing C31-02A-R3 (session ID not exposed by the available session tools)

Assignment: C31-02A-R3 — Executable One-Launch Campaign Closure
Status: COMPLETE — STOPPED for independent review

F09-F11 closure:
- F09 Executable campaign: new single canonical observer-enabled launch runner
  at evidence/C31-02A-R3/campaign_runner.py, a minimal separate adaptation of
  the proven C31-01B-R2B infrastructure. Enforces exactly one authorized launch
  reservation (ledger budget 1), persistent budget across interruptions,
  exclusive campaign directory, pinned observer executable (c/qwen36,
  sha256 18c0b657…), pinned workload/client/model identities, COLI_C31_DRY=0,
  COLI_C31_OPPORTUNITY_OBS=1, canonical benchmark configuration, actual
  gateway/client/engine execution, observation summary validation, verified
  evidence manifests, prompt-cache preservation, service restoration, and no
  automatic retries. Deterministic request identities and output hashes are
  compared against the accepted canonical Arm A
  (evidence/C31-01B-R3/A/manifest.json, pinned sha256 92d75c89…). The
  historical R2B implementation and its completed campaign are untouched.
- F10 Analyzer interpretation: c/tests/analyze_c31_opportunity.py no longer
  classifies unevaluated conditions as passed. For a first-prefix width
  refusal, later adjacent pairs now report evidenced_conditions_satisfied and
  an explicit unverified_conditions list (kernel_contract,
  weight_representation, nested_openmp, worker_budget, scratch_bound), and
  hypothetical_complete_eligibility is false whenever any condition is
  unverified. Reproduced with ordered widths [7,8,8,8]
  (c31_opportunity_prefix_width_fixture.jsonl; before/after outputs in
  analyzer-prefix-width-before.json / analyzer-prefix-width-after.json).
  Corrected aggregate-count and coverage-conservation logic preserved
  (verified against the existing fixture and the real R1 observer log).
- F11 Working document restoration: C31-02A_WORKING.md restored
  byte-identically from ae822753 (sha256
  960ae34a81a8657aab279eadc05ab26d3b1d7a2ae6961a07f580774cb5dbaa88;
  `git diff ae822753 -- C31-02A_WORKING.md` empty). The shortened summary is
  preserved separately at
  evidence/C31-02A-R3/C31-02A_WORKING.shortened-summary.md.

Actual runner qualification: 22/22 model-free tests pass from committed
source 48b885e5 (QUALIFICATION.log). Real harmless gateway, engine and client
subprocesses exercise: successful single launch; second-launch refusal;
interrupted reservation; corrupt ledger; existing campaign refusal; executable
identity mismatch; gateway failure; readiness timeout; engine failure; client
failure; missing/invalid/duplicate observer summary; invalid observer
snapshot; correctness mismatch vs accepted Arm A; warm (non-cold) request;
service-restoration failure; shutdown failure; artifact preservation; manifest
self-reference exclusion; and campaign locking. No configuration-propagation-only
test; the real execute() path runs.

Observer executable identity:
18c0b65721c388d51bdbf2028357866044cc4c1a947cf71fd9bc3e921407c154 (c/qwen36)

Future execution commands (only after separate owner authorization):
```sh
# From the experimental worktree root:
python3 evidence/C31-02A-R3/campaign_runner.py init --owner-approved
python3 evidence/C31-02A-R3/campaign_runner.py run --owner-approved
```
Fixed archive destination: ~/colibri/Colibri-Research-Archive/C31-02A-R3/live/.
Do not reset or remove it. A failure requires orchestration review, not a new
campaign or retry.

Implementation commit: 48b885e596b16424543c4ce44e88de66f03e50bb
Evidence commit: 76ddfb2a
Actual remote HEAD: 76ddfb2a00d49e347fb47fbbc46d915fa0254639
(verified via `git ls-remote fork exp/c31-01-cooperative-prefill` after the
evidence push; this bind commit records those values and is pushed afterward)
Protected branch continuity:
- feature-C30E-CCTV: 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5 (unchanged)
- review/C30E-F01-ownership: 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3 (unchanged)
- exp/pre-c31-05-phase-workers: 2b468176c9ac0368370fbbc700b426a593185887 (unchanged)

Archive location: evidence/C31-02A-R3/ (committed); live campaign archive
~/colibri/Colibri-Research-Archive/C31-02A-R3/live/ is reserved for the future
authorized campaign and was NOT initialized.

Remaining limitations:
- No real-model launch was performed; the live campaign remains unauthorized.
- Qualification uses synthetic harmless subprocess fixtures, not real inference.
- The observer binary identity is pinned by SHA256; source-to-binary
  reproducibility is not independently re-verified here.
- hypothetical_complete_eligibility remains a hypothetical candidate count,
  not a completed cooperative pair or a performance result.

Blocker: Independent review before any real-model one-launch campaign.

STOP FOR INDEPENDENT REVIEW.