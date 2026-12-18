# C30E E3B0R2 — Final Execution Safety Closure

**Status: CAMPAIGN CONTRACT UNCHANGED · EXECUTION TOOLING QUALIFIED IN MODEL-FREE SYNTHETIC SCOPE · FRESH ADMISSION REQUIRED · ACTUAL LAUNCH AUTHORITY NOT GRANTED.**

**Authorized baseline:** `460571e4271b2475d204ed730766f79c37020e63`.
**Tested implementation revision:** `12b0d8616b0c0f423ed04583f218cde54b357571`
(qualified from an isolated committed checkout of that revision).
**Evidence-only publication revision:** the commit that adds this record and
`docs/experiments/evidence/C30E_E3B0R2/run-20261219T020000Z/`, separate from the
tested implementation revision.

Actual Colibri model launches consumed: **ZERO**. No Metal dispatch, no service
start or termination, no clock calibration, no optimization, no E4/E5/C31. The
competing Ollama/llama-server activity on this host was observed and left
untouched.

---

## 1. Continuity

Before modification, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and
the actual remote (`git ls-remote fork refs/heads/feature-C30E-CCTV`) were all
`460571e4271b2475d204ed730766f79c37020e63`. The handover, the binding E3
campaign contract, the E3B0 execution readiness record and the E3B0R1 working
record were read; the committed E3B0R1 implementation, controls and evidence
were inspected. The four-arm contract (four attempts maximum, one per arm,
zero retries, one large-model instance) is unchanged. E2 was not reopened and
E3 was not redesigned.

## 2. Baseline reproduction and corrected outcomes

`c/tests/e3b0r2_repro.py` was executed against an isolated checkout of the
authorized baseline and against the fixed tree. Baseline: **7/7** residuals
reproduced with **3** synthetic child processes created. Fixed tree: **0/7**
residuals with **0** process creations in F01 and 1 each in the F04/F05
controls (synthetic only).

| Finding | Baseline reproduction | Corrected outcome |
|---|---|---|
| F01 executed-command authority | `/usr/bin/true` (POSIX `true`, the finding's `/bin/true`) bound as the synthetic child; a Python marker fixture was executed instead; `process_created = true`, status `COMPLETED`, marker written | The workflow hashes and binds `command[0]`, requires the exact argv and invocation fingerprint, and requires any supplied identity path to resolve to the executed executable; substitution refused **before reservation and process creation** (0 processes, marker absent) |
| F02-A resource probe | `ps` exits 1 with empty output while memory/swap read fine: `readings_valid = true`, `concurrent_large_model_risk = false` | Probe exit status and output are checked; failed discovery yields `process_discovery_status = failed` and risk `None` (unknown), which blocks; a failed memory/swap probe invalidates the readings |
| F02-B reading domain | NaN memory and swap produce a healthy launch decision | Non-finite, Boolean, negative and out-of-domain readings are rejected in both launch and runtime phases; probes are time-bounded (5 s) |
| F04 immediate safety response | Runtime breach: status `STOPPED` but `stop_child_group` waited out the remaining ~3 s arm deadline before signalling | Runtime breach and monitor failure call immediate bounded cleanup; measured termination latency ~14 µs, child-group cleanup ~25 ms against a 2 s deadline; no remaining runtime is waited out |
| F05 finalization authority | Injected `finalize_attempt` RuntimeError: status `COMPLETED`, publication allowed, persistent attempt `RESERVED` | Same injection yields status `BLOCKED`, `finalization_ok = false`, publication denied, persistent attempt still `RESERVED` with `recovery_required = true`; further admission refused |
| F06 configuration authority | A non-canonical sentinel value for `COLI_PROMPT_CACHE` accepted and published | Config values are checked against the canonical arm environment; sentinel refused and absent from published artifacts and diagnostics |
| F07 derived observer authority | `cpu-off` with `admitted_events` and observer omitted accepted | Observer/compute are derived from the canonical arm ID; omitted, contradictory or OFF-arm recorder counts are refused; bounds and evidence bindings enforced |

## 3. Corrected authority boundaries

- **Executed command (F01):** the authorization record binds the executable
  hash, the exact argv and an invocation fingerprint that also hashes script or
  file arguments, so interpreter-based fixtures bind their actual invocation.
  A separately supplied identity path can no longer authorize a different
  command. The implementation revision is verified against the **actual**
  checked-out HEAD, not by comparing two caller-supplied strings. A forged or
  mismatched revision is refused before process creation. `SYNTHETIC_ONLY`
  authority is preserved; the real engine has no launch path.
- **Resource observation (F02/F03):** probe exit status, output presence and
  parseability are mandatory. Unknown process discovery stays unknown. Owned
  processes are excluded by process-group/ownership authority (the campaign's
  own pgid plus explicitly registered owned groups), never by a global name
  exclusion: a registered owned child does not block itself, while an
  equivalent external process remains competing activity. All approved
  resource thresholds are unchanged; external processes are never signalled.
- **Supervisor (F04):** runtime threshold breach or loss of safety readings
  initiates owned-group termination immediately. The outer deadline remains
  120 s from process creation; graceful 30 s and forced 10 s budgets apply to
  the **complete** cleanup operation (measured 1.06 s against a shortened 2 s
  synthetic budget). Parent exit is not cleanup: owned-group disappearance is
  independently verified by group liveness and membership; a surviving
  same-group child yields `FAILED`. Unverified cleanup or survivors set
  `recovery_required`, deny publication and block further admission.
- **Persistence (F05):** reservation is durable before process creation;
  `process_created` is set only after a successful `Popen`; failed process
  creation consumes the reserved attempt as `FAILED`; finalization failure
  cannot produce a successful attempt or qualified publication. The four-arm
  lifetime budget and one-attempt-per-arm rule remain binding and are never
  silently replenished.
- **Publication (F06/F07):** configuration values must equal canonical
  authorized values; arm/compute/observer authority is derived from the
  canonical arm ID; contradictory arm facts are rejected; bounded numeric
  fields use actual bounds; recorder-derived counts require accepted evidence
  bindings; diagnostics use fixed strings and never echo rejected private
  content. The privacy contract is preserved.

## 4. Configuration continuity

The common accepted host profile is preserved: `Q36_GQ_ZC=1`, batch 1,
`COLI_METAL_IQ2_FUSE_GU=0`. CPU arms disable only the Metal IQ2 request and
Metal zero-copy registration (`COLI_METAL_IQ2_XXS=0`,
`COLI_METAL_IQ2_ZC_REG=0`); Metal-requested arms set them to 1.
`COLI_PROMPT_CACHE=0`, `Q36_MTP=0`, `COLI_LOOKUP=0` and excluded inherited
prefixes remain. The canonical four arm IDs are unchanged. Compute
participation is **not** inferred from flags; positive CPU-path evidence and
absence of unintended Metal execution remain unavailable.

## 5. Verification (isolated committed implementation tree)

| Suite | Result |
|---|---|
| E3A readiness negative controls | 21/21 PASS |
| Accepted M5BR2 protocol controls | 12/12 PASS |
| Retained E3B0 synthetic safety controls | 8/8 PASS |
| Retained E3B0R1 integrated synthetic controls | 11/11 PASS |
| E3B0R2 focused controls | 17/17 PASS |
| Baseline residual reproduction | 7/7 reproduced (negative evidence preserved) |
| Fixed-tree residual reproduction | 0/7 remaining |
| Protected paths vs authorized baseline | unchanged |
| Outer evidence manifest | 11/11 entries verified |
| Nested readiness manifest | 5/5 entries verified |

Synthetic process creations in the focused controls: **7** (breach, monitor
failure, cleanup budget, orphan, unverified cleanup, finalization failure and
integrated success). F01 substitution controls created **0** processes.
Persistent attempt states observed: `RESERVED` (finalization failure),
`FAILED` (process creation failure, parent-exit survivor), `STOPPED` (runtime
stops), `TIMEOUT` (deadline/cleanup budget), `COMPLETED` (integrated success).
Termination initiation and elapsed cleanup measurements are recorded in
`focused-controls.json` and `implementation.json`.

## 6. Evidence

`docs/experiments/evidence/C30E_E3B0R2/run-20261219T020000Z/`

| Artifact | SHA-256 |
|---|---|
| baseline-residual-reproduction.json | `0491700f6100b88c1e27c08e08252c6b66ac83e47ae8861e745fbe686c8a2ca8` |
| fixed-residual-reproduction.json | `e4ea11246d3409d1b9be7a2b0b3061e3504a0b0bc6652011d1e16a23f7f74281` |
| focused-controls.json | `a7857a3567e7d4af945162986f40d2758576e10d1d687c67a89d7a186df9242f` |
| implementation.json | `91bfa959c749c0160d8d0a09a6eb6bfbf33b1552eb63ca214caa400278564dc3` |
| integrated-controls.json | `1fcd24b5ad1b99989ab7a5bc9385e5a9e76eee94e4da17f5a0eff4bb0ccd18a3` |
| synthetic-controls.json | `963b4eb7477ea891a4a313af79547f303a8aad7aa769b302ccf4ead12e974558` |
| readiness/negative-controls.json | `54590a876088abe98a2cb16812feab11e7adec85d45071721cbdf018b72acd59` |
| readiness/protocol-controls.txt | `c602e13f5c37cdf6dbdfe54fc8fe4681fc88169f75b729b1ddbe625ad6e7ad33` |
| readiness/protected-paths.json | `5183f3a583f879de87aca2be975d262b7fb25238c13eafbb497b4a5143c3c27f` |
| readiness/profile.json | `d1e71466c78de5b051da599b7c484d00b55894d6bb8a6d96ddf0803d275b8adf` |
| readiness/readiness-summary.json | `77795038aefe65340b49c93cc066eb79631892bcf98cd3d25403d011a471c204` |
| readiness/SHA256SUMS | `7f5489ab4308554c3ff6c3ebcd0a1c2faf9b3475f1afa365a52730831477bcf4` |
| SHA256SUMS | `9ed223ac0f3986420a6817bfd1f613eae1d4ddaed587ae904fe699db0232aba9` |

## 7. Protected scope

No production source, schema, recorder, validator, camera adapter, Metal
backend, kernel, Makefile, exporter, descriptor, authority pin, binding campaign
contract, historical evidence or handover was changed by the implementation
revision. Modified files were limited to `c/tests/e3b0_campaign.py` and
`c/tests/test_e3b0r1_integrated.py` (command-bound provisioning only); additive
files were `c/tests/e3b0r2_repro.py`, `c/tests/test_e3b0r2_focused.py`, this
record, the compact evidence directory and an append-only handover entry.
Accepted capture bounds/classifications, A04 deferred mandatory status,
`CLOCK_QUALIFICATION_REQUIRED` and UNKNOWN critical-path/recoverable-time
eligibility are preserved.

## 8. Remaining unsupported facts

- Actual CPU-path participation and absence of unintended Metal execution:
  unestablished (configuration is not evidence).
- Fresh host admission: not granted; currently refused by competing
  Ollama/llama-server activity, which must remain untouched.
- Real-engine launch authority: **NOT GRANTED**; only `SYNTHETIC_ONLY`
  authority exists. No compute participation claim is authorized.
- Statistical performance qualification, clock qualification, E4/E5/C31:
  out of scope and untouched.

**STOP for independent review. No self-acceptance. The four-arm runtime
campaign must not start.**
