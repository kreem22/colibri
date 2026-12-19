# C30E E3B1A — Production Observation Adapter

**Status: CAMPAIGN CONTRACT UNCHANGED · ADAPTER QUALIFIED IN MODEL-FREE SCOPE · FRESH ADMISSION REFUSED · EXPLICIT PRODUCTION LAUNCH AUTHORITY NOT GRANTED.**

**Authorized baseline:** `ade75b821cda4342bf281361e3dffd591bcf48a8`.
**Implementation revisions:** `8f41acd312a68b72ae2d2e9cc12c019404912643`
(initial E3B1A implementation, independently reviewed source) and
`73190cb78b7fb8bea8bfe253848140e8a7e8f857` (completed comparisons, interface
inventory and integrated sentinel controls). The latter is the **tested
implementation revision**, qualified from an isolated committed checkout.
**Evidence publication revision:** the later commit that adds this record and
`docs/experiments/evidence/C30E_E3B1A/run-20261219T030916Z/`.

Actual Colibri model launches consumed: **ZERO**. No production process was
created. No Metal dispatch, service start/stop, clock calibration, optimization,
E4/E5 or C31 work. The competing Ollama activity on this host was observed and
left untouched.

---

## 1. Continuity and accepted interfaces

Before modification, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and
the actual remote (`git ls-remote fork refs/heads/feature-C30E-CCTV`) all
matched the authorized baseline (the earlier E3B1A implementation commit was
already present on the branch and remote and was treated as unverified prior
work). The E3 runtime qualification contract, E3A readiness record, E3B0R1 and
E3B0R2 working records and the append-only handover were read. The four-arm,
four-launch, one-per-arm, zero-retry, single-model contract is unchanged; E2 was
not reopened and E3 was not redesigned.

Accepted production interfaces were inspected and reused, not reimplemented:
`c/tests/run_c30e_cctv_m5b.py` (M5BR2 protocol session), `c/tests/m5b_lldb.py`
(finalized-evidence extraction), `c/tests/verify_c30e_cctv_m5br1.py`
(extraction verification), `c/c30e_cctv_validator.c` plus
`c/tests/validate_c30e_cctv_m5br2.c` (frozen validator), `c/qwen36.c` (E1
accounting), observer/capture sources and `c/backend_metal.mm` (profile API).

The accepted driver was extended only with optional `engine`, `env`, `prompt`
and `request` parameters so deterministic stand-ins can drive the *same*
protocol implementation; defaults reproduce production behaviour exactly.

## 2. Remaining prerequisite residuals (A–E)

`c/tests/e3b1a_repro.py` was run against an isolated checkout of the committed
R2 source and against the tested implementation revision.

| | Reproduced at R2 baseline | Corrected outcome |
|---|---|---|
| A | `finalize_attempt` raising `OSError` → `COMPLETED`, publication allowed, attempt `RESERVED` | Any persistence exception → `BLOCKED`, publication denied, attempt still `RESERVED`, `recovery_required`, persistent campaign stop |
| B | A different arm after an unresolved `RESERVED` attempt created a process and completed | `reserve_attempt` refuses while any attempt is unresolved; refusal persists across a fresh ledger reader (process restart) |
| C | Empty process-discovery output classified as `concurrent_large_model_risk = false`, status `ok` | Empty/incomplete discovery classified `None` / `empty`; launch admission blocks |
| D | Runtime breach stopped the current arm but a later arm was admitted and ran | Binding stop persists as `campaign_stop`; later arms return `BLOCKED` with no process creation until explicit recovery |
| E | Blocking runtime probe (8 s sleep) extended a 2 s deadline to 8.28 s | Probes are bounded by the remaining deadline; wall 2.08 s, `TIMEOUT`, owned group cleaned |

Baseline: **5/5** residuals, 6 synthetic child processes. Fixed tree: **0/5**
residuals, 4 synthetic child processes (none from authority or budget bypasses).

All closures are at existing authority boundaries: exception handling in
finalization, reservation checks in `reserve_attempt`, process classification in
`classify_processes`, persistent stop/recovery in the ledger, and bounded probe
calls in `execute_synthetic_arm`. No new execution framework was introduced.

## 3. Production adapter

`c/tests/e3b1a_production_adapter.py` prepares the four canonical arms
(`cpu-off`, `cpu-on`, `metal-off`, `metal-on`) from the canonical arm ID. The
effective environment keeps the accepted host profile (`Q36_GQ_ZC=1`, batch 1,
`COLI_METAL_IQ2_FUSE_GU=0`, E1 accounting/timers, `WIDE=1`, `PILOT=0`,
`Q36_EXP_I8=0`), one slot, context 64, at most two generated tokens,
temperature 0/top-p 1 and six workers. CPU arms set only the Metal IQ2 request
and Metal zero-copy registration to 0; Metal-requested arms set them to 1.
`C30E_CCTV` is the exact observer selector; `C30E_CCTV_METAL` follows compute.

Source semantics were checked, not assumed: `COLI_PROMPT_CACHE` and `COLI_LOOKUP`
default on when serving, so they are explicitly `"0"`; `C30E_CCTV` is enabled
only by exactly `"1"`; `Q36_MTP` and `Q36_EXP_I8` are enabled only by `"1"`.
The effective configuration is asserted against source text in the focused
controls.

Bindings are prepared for executable, invocation fingerprint, model GGUF,
tokenizer, backend object, source revision and isolated runtime state. In the
working tree the executable, model, tokenizer and backend object all match the
approved identities and the checked-out revision is verified. Two honest gaps
remain and are recorded in `remaining-facts.json`: the backend object is an
untracked build artifact that must be re-bound at launch time in an isolated
tree, and the per-arm isolated runtime state is allocated by the campaign
wrapper at launch time. No installed binary, model file, external service
configuration or persistent user state was modified.

## 4. Execution authority separation

Four distinct states are reported separately: synthetic fixture authority
(`SYNTHETIC_ONLY`), production adapter readiness (`PREPARED`), fresh host
admission (`REFUSED`) and explicit production launch authority (`NOT GRANTED`).
`verify_production_authorization()` requires an externally issued, HMAC-bound
`PRODUCTION` record with a live revision, matching campaign/arm, approved engine,
model and tokenizer identities and a positive remaining budget. Missing, stale,
synthetic-only, mismatched-identity and unsigned records are all refused.
`production_launch_gate()` always reports `may_launch: false`,
`process_created: false` and zero model launches, even for a well-formed
production record. No embedded constant or synthetic credential can authorize
production execution; no production process-creation path exists.

## 5. Protocol and accounting

The accepted M5BR2 driver was driven with deterministic stand-ins for READY/STAT,
ACCEPT, DATA, DONE, fragmented and coalesced records, partial payloads, EOF,
malformed streams, timeout and bounded output. Normal, fragmented, coalesced
and bounded-output scenarios are accepted; partial, EOF, malformed and timeout
scenarios fail closed. Raw protocol bytes stay in a local temporary boundary;
only derived results are published.

`parse_e1_accounting()` reads the accepted `[qwen36 iq2]` report and derives
positive CPU execution, absence of unintended Metal, and genuine Metal
registration/submission from reported counters only. Absence of the report
leaves every fact unavailable. Completion/publication/consumption are handled
by the observer settlement plan, not inferred from flags. All such runtime facts
remain unestablished until an authorized campaign.

## 6. Observer evidence adapter

Observer-ON preparation reuses finalized-event extraction, extraction
verification and the frozen validator, binds manifest/statistics, checks
allocation and admitted loss, reconciles lifecycle/settlement, and states
provenance limitations: a syntactically valid digest alone is not evidence.
Observer-OFF preparation publishes no recorder evidence, no recorder counts and
no completeness claim. The 965-event capture plan, 16 commands per eligible
forward, two-forward limit, single producer and single 64 MiB ceiling are
retained. No new canonical evidence pin or exporter admission rule was created.

## 7. Comparison and measurement

`compare_within_path()` produces load, TTFT and request ratios, decode-throughput
loss, peak-RSS overhead, output-byte equality, generated-count equality, E1
accounting equality, capture allocation, capture loss and cleanup/restoration.
Only the reviewed thresholds are applied; unavailable or invalid comparisons
stay `UNAVAILABLE` and never PASS. One OFF/ON pair is a diagnostic screen, not
statistical performance qualification. Output-byte equality is explicitly not
token identity, numerical equivalence, KV/recurrent-state equivalence or
ordered-routing equivalence. Comparison logic was exercised with synthetic
outcomes in `comparison-controls.json`.

## 8. Privacy and publication

Raw environments, argv/absolute model paths, workload payloads, completions,
token IDs and credentials stay inside the local boundary. The published adapter
readiness file contains only digests, key names, derived classifications and
verified hashes. An actual absolute model path injected through the integrated
publication path was rejected with the fixed diagnostic `private/raw evidence
present` and was not echoed into any artifact. Observer-OFF recorder counts are
rejected. A post-assembly privacy scan found no absolute paths, sentinels or
launch-authorization values in the evidence package.

## 9. Qualification (isolated committed tree `73190cb7`)

| Suite | Result |
|---|---|
| E3A readiness negative controls | 21/21 PASS |
| Accepted M5BR2 protocol controls | 12/12 PASS |
| E3B0 synthetic safety controls | 8/8 PASS |
| E3B0R1 integrated synthetic controls | 11/11 PASS |
| E3B0R2 focused controls | 17/17 PASS |
| E3B1A focused controls | 15/15 PASS |
| Baseline prerequisite reproduction | 5/5 reproduced (negative evidence preserved) |
| Fixed-tree prerequisite reproduction | 0/5 remaining |

A complete model-free four-arm rehearsal ran all four prepared arms to
`COMPLETED` with verified cleanup and allowed publication (one synthetic child
each), then demonstrated refusal with no production authorization, a persistent
campaign stop (`STOPPED` then `BLOCKED`, no second process), and incomplete
observer evidence (`bound: false`). Synthetic results are never presented as
Colibri computational evidence.

Ten synthetic child processes were created across the focused controls
(A 1, B 1, C 0, D 1, E 1, integrated sentinel 1, four-arm success 4, persistent
stop 1). No authority or budget bypass created a process.

The E3A readiness gate, produced in the working tree where the accepted
executable artifact is present, reports
`READY_FOR_INDEPENDENT_REVIEW_NOT_AUTHORIZED` with only
`runtime_execution_authorized` failing. Campaign-level fresh admission is
**refused** by competing Ollama/llama-server activity (free memory 52%, swap
277 MiB, free disk ~21 GiB); the E3A gate uses a narrower executable-name check
and separately reports no competing executable.

## 10. Protected scope

Modified files were limited to the accepted E3 test tooling
(`c/tests/e3b0_campaign.py`, `c/tests/run_c30e_cctv_m5b.py`,
`c/tests/test_e3b0_campaign_safety.py`) and the additive E3B1A adapter,
reproduction harness and focused controls. Additive documentation is this record,
the compact evidence directory and an append-only handover entry. No production
source, schema, recorder, validator, capture adapter, Metal backend, kernel,
Makefile, exporter, descriptor, authority pin, binding contract or historical
evidence was changed. Accepted capture bounds/classifications, A04 deferred
mandatory status, `CLOCK_QUALIFICATION_REQUIRED` and UNKNOWN critical-path and
recoverable-time eligibility are preserved.

## 11. Evidence

`docs/experiments/evidence/C30E_E3B1A/run-20261219T030916Z/` — outer manifest
23/23 entries verified; nested readiness manifest 6/6 entries verified. Key
artifacts:

| Artifact | SHA-256 |
|---|---|
| baseline-residual-reproduction.json | `8a9b58a0e0f14ffbfe5e576724cd461e1bd1509d642d2c94af0480314fa43709` |
| fixed-residual-reproduction.json | `7112e8df1e1128504b8ff3c36c51f76b52844324bf071a22a4cb46731299f4cd` |
| focused-controls.json | `210a52813021a0295ec9c8a8d87fa2893f4915cf79d810fa79c2db91e96721cd` |
| implementation.json | `3b9b9d51d581a3a3fe27586fa3f3f549033826b6248c042bb61f784b19bf5b18` |
| adapter-readiness.json | `cd72a153adcefc43f4c241f3ad7d49286552c9f49440bef9e648ef46d1d4d366` |
| protocol-rehearsal.json | `79f4ad6b04b5ecd5d3c2971e928a72f0bc0b5f4135fd5cb4eef4e9c58899a809` |
| evidence-interface-inventory.json | `8691f0637437df9b276f8f52dd4014c28aa867fb025b7d5f7a310baee38b27a5` |
| model-free-rehearsal.json | `cd7357c4af92beb9f46c4a52bf634a057bee4e121416c6461178f950d2c6d139` |
| remaining-facts.json | `edb6f2725b4823450d576035a7d63c8cd4a368f961af5f8057c08499b8668923` |
| readiness/readiness-gate.json | `6906696220fac0008e20bf679e9fdcc8096673b51d40c5da01094d959f00c6b5` |
| readiness/SHA256SUMS | `a244ea6bad4c93c8df3c547e46cd1559853ec35f25e688c0f16f97e5f38213f4` |
| SHA256SUMS | `be78c71cab0e9e89c96df3340d2267d6254bc05f20f85bd4a0d26b2e37019690` |

## 12. Remaining unavailable runtime facts

Positive CPU execution, absence of unintended Metal execution, genuine Metal
registration/submission, completion/publication/consumption, all timing and RSS
measurements, capture allocation/loss, qualified cross-clock comparison and
critical-path/recoverable-time eligibility remain unestablished; configuration
is not evidence. Fresh host admission is refused by competing activity that
must remain untouched. Explicit production launch authority is **NOT GRANTED**.

**STOP for independent E3B1A review. No self-acceptance. The four-arm runtime
campaign must not start.**
