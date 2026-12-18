# C30E E3B0 — Runtime Execution Gate and Bounded Campaign Readiness Record

**Status: CAMPAIGN CONTRACT ACCEPTED · EXECUTION TOOLING QUALIFIED (MODEL-FREE) · FRESH ADMISSION REQUIRED · ACTUAL LAUNCH AUTHORITY NOT GRANTED.**

**Accepted source baseline:** `2c283ab36ed67821ec74130ce9fb2e3613e46516`.
**Tested campaign implementation revision:** `8795c1b5f322c66a2184092cc78e38eacd4c9258`.
**Evidence-only publication revision:** the commit that adds this record and
`docs/experiments/evidence/C30E_E3B0/run-20261218T185906Z/` (separate from the
tested implementation revision).
**Fresh runtime admission revision:** must be re-bound to the exact future
E3B implementation revision immediately before any arm.

No Colibri model was launched. No Metal work was dispatched. No service was
started or terminated. No clock was calibrated. Actual Colibri model launches
consumed: **ZERO**.

---

## 1. F01 — Verified readiness authority (finding)

**Finding: the E3A readiness evaluator granted launch authority from
incomplete or contradictory facts and is now corrected to fail closed.**

`c/tests/e3a_runtime_readiness.py` previously derived `launch_eligible` by
dropping only the runtime-authorization check from a flat fact set. Three
matching-but-unauthorized revision strings, `None` threshold values, negative
threshold values, and absent revision identities could therefore leave a
launch-shaped result. The evaluator now separates five authorities and never
grants launch authority:

| Authority | Binding in this record |
|---|---|
| Accepted source baseline | exact `2c283ab36ed67821ec74130ce9fb2e3613e46516` |
| Tested campaign implementation revision | `8795c1b5f322c66a2184092cc78e38eacd4c9258` |
| Evidence-only publication revision | this evidence commit (not the tested revision) |
| Fresh runtime admission revision | must be re-bound immediately before a future arm |
| Explicit launch authorization | **NOT GRANTED** |

The gate requires a valid 40-hex revision representation, exact baseline
identity and ancestry, local/tracking/actual-remote alignment, complete
threshold keys with valid values (including the zero admitted-loss bound), and
agreement between tested and fresh-admission revisions. Missing, contradictory,
stale or unauthorized bindings fail closed. `launch_eligible` is now always
`false`; `readiness_eligible` reports independent-review readiness only.

Controls: the 15 accepted E3A negative controls are preserved and 6 focused
authority controls were added (unauthorized baseline identity, unauthorized
source revision, malformed evidence revision, `None` thresholds, negative
thresholds, forged launch authorization). **21/21 pass.** Independently, the
accepted 12 M5BR2 protocol controls still pass.

## 2. F02 — Fresh identity and configuration (finding)

**Finding: the historical M5BR2 gate proves historical binding only; it cannot
serve as fresh admission, and the historical CPU/Metal profile could not
distinguish a CPU-only arm from a relabeled Metal arm.**

`c/tests/e3b0_campaign.py` now implements the future fresh-admission path:

- fresh SHA-256 of the isolated executable, the actual GGUF and the actual
  tokenizer file — never a historical hash string or a directory-existence
  check;
- the exact effective environment for each arm, rebuilt from an allowlist, so
  inherited variables cannot silently activate compute, observer, cache or
  speculative profiles;
- per-arm CPU-path controls (`COLI_METAL_IQ2_XXS=0`, `COLI_METAL_IQ2_ZC_REG=0`,
  `COLI_METAL_IQ2_XXS_BATCH=0`, `Q36_GQ_ZC=0`) versus explicit Metal-requested
  controls, and `C30E_CCTV=0/1` for observer OFF/ON;
- runtime-state isolation and current resource/process admission re-checked
  immediately before a future launch.

**CPU/Metal distinction status: UNSUPPORTED AS A RUNTIME CLAIM.**
Environment separation is qualified with a synthetic child, but positive
CPU-path evidence and absence of unintended Metal execution cannot be
established without a real arm. The published record therefore states
`cpu_path_evidence_status = UNAVAILABLE_NO_RUNTIME_EVIDENCE` and
`unintended_metal_execution_claim = NOT_PROVEN_NO_CONTROL` for CPU arms. No
arm is admitted on configuration alone.

Fresh identity actually observed in this model-free preflight:

- executable SHA-256 `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1` (matches the accepted reference identity);
- GGUF SHA-256 `627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203` (freshly hashed);
- tokenizer SHA-256 `aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10` (freshly hashed).

No absolute model path is published.

Effective arm configuration (common to all four arms): `SERVE=1`,
`KV_SLOTS=1`, `Q36_MAXT=64`, maximum two generated tokens, deterministic
sampling (temperature 0, top-p 1), `OMP_NUM_THREADS=6`,
`COLI_PROMPT_CACHE=0`, `Q36_MTP=0`, `COLI_LOOKUP=0`, `Q36_EXP_I8=0`,
`PILOT=0`, `WIDE=1`, `COLI_METAL_IQ2_FUSE_GU=0`, `Q36_E1_ACCOUNTING=1`,
`COLI_TIMERS=1`; observer tier `C30E_CCTV=0` (OFF) or `1` (ON); CPU arms set
all Metal IQ2/ZC controls to `0`, Metal-requested arms set them to `1`.
Excluded inherited prefixes/variables are removed, not inherited.

## 3. F03 — Campaign driver and launch budget (finding)

**Finding: the existing M5BR2 driver hardcodes Metal selection, treats a
historical PASS gate as sufficient authority, does not persistently consume a
launch budget, and its raw artifacts are not publishable.**

The minimum test-only wrapper `c/tests/e3b0_campaign.py` adds:

- explicit arm identity (`cpu-off`, `cpu-on`, `metal-off`, `metal-on`);
- immutable campaign identity in a persistent ledger;
- explicit independent launch-authority token; no historical readiness result
  can satisfy it;
- atomic, persistent reservation of the attempt **before** any process is
  created, using a temp-file + `os.replace` write;
- maximum one attempt per arm and four attempts per campaign, surviving
  session and process restart (the ledger is a file, and an unreadable or
  malformed ledger blocks rather than resets);
- failed and timed-out attempts consume their reservation permanently;
- rejection of stale campaign identities and unauthorized authority tokens;
- no alternate launch path: the module exposes no real-engine launcher.

Budget and authorization controls were exercised with injected synthetic
reservations: duplicate arm, fifth attempt, stale campaign identity, missing
authority and failed-attempt consumption all reject correctly.

Raw local protocol/result artifacts are never published by this wrapper.
Publications are produced only through the separate allowlisted preparation
path.

## 4. F04 — Resource monitor and isolation (finding)

**Finding: the E3A reading had only 40.25 MiB of swap headroom below the
launch ceiling, and its executable-name-only process check could not
establish the absence of competing large-model activity.**

- A fresh admission check is performed immediately before every future launch
  and fails closed on missing safety-critical readings (never zero/healthy).
- The process-risk scan now recognises LM Studio/Bionic, `lms`/`lm-studio`,
  llama/llama-server, ollama, MLX, Python and Colibri-family executables, plus
  model-serving activity. A short list cannot prove absence, so any remaining
  unresolved competition blocks admission.
- **Current host observation:** an `ollama`/`llama-server` pair is running, so
  `concurrent_large_model_risk = true` and the fresh admission decision is
  **BLOCKED (fail closed)**. Memory free 84%, absolute swap 1242.44 MiB and
  free disk ~20.46 GiB are within the admitted thresholds, but competition
  overrides them. No external process or service was terminated.
- An exclusive campaign execution lock (`flock`) prevents simultaneous arms;
  lock contention was exercised with a synthetic holder process and rejected.
- Monitor failure, threshold breach and lock contention were exercised with
  controlled synthetic conditions. External processes are never terminated.

## 5. Watchdog authority and supervisor behaviour

The strict outer deadline is **120 seconds starting at model process
creation**; the accepted 300-second load, 180-second request and 30-second
shutdown watchdogs never extend it. Any extraction or debugger interaction that
keeps the model alive is bounded by the same outer deadline.

The synthetic supervisor starts each child in its own process group, enforces
the outer deadline, then allows a bounded graceful stop (30 s) followed by an
explicitly bounded forced group cleanup (10 s). Cleanup is never used as an
execution-budget extension, and only the owned child group is signalled.

Synthetic controls exercised and passed:

- a child outliving the outer deadline is stopped and its group cleaned;
- a child that refuses graceful shutdown is force-cleaned within the bound;
- a parent that exits while an owned child survives is cleaned up, leaving no
  surviving owned child.

No real inference launch was used.

## 6. Privacy, extraction and publication scope

The four proposed arms have an explicit evidence path: observer-OFF arms
publish only protocol outcome, derived counts, configuration allowlist and
integrity bindings, and never invent recorder evidence; observer-ON arms must
use the accepted extraction, settlement and frozen-validator interpretation
(no observer evidence exists yet, so it remains unavailable).

The publication preparation path is a separate allowlist. Sentinel controls
confirmed that prompt/completion bytes, generated token IDs, credentials,
absolute model paths, raw inherited environment/process dumps and unrestricted
memory contents are rejected rather than published, and that no OFF-arm
recorder evidence is fabricated. No canonical exporter pin or descriptor
admission was created. Permitted compact negative evidence is retained.

## 7. Protected boundaries

Unchanged against the authorized baseline: production source, schema, recorder,
validator, camera adapter, Metal backend, kernel, Makefile, exporter,
descriptors, authority pins, and all historical evidence. The protected-path
check is published in `readiness/protected-paths.json`.

Preserved unchanged: 965-event capture plan; 16-command cap per eligible
forward; two-forward limit; single producer; single 64 MiB capture ceiling;
889-event INDETERMINATE mask 9; 17-event COMPLETE_FOR_PROFILE; A04 deferred
mandatory orchestration obligation; `CLOCK_QUALIFICATION_REQUIRED`;
critical-path and recoverable-time eligibility UNKNOWN.

No actual model launch, Metal dispatch, service execution or termination,
clock calibration, optimization, E4, E5 or C31 occurred.

## 8. Evidence

Compact model-free evidence:
`docs/experiments/evidence/C30E_E3B0/run-20261218T185906Z/`.

| Artifact | SHA-256 |
|---|---|
| campaign-ledger.json | `e15a5614f6c3a77e67eb9ba6e7112b39877826f79ef7bd40ed0ae91569f5435e` |
| fresh-admission.json | `165db44c145ae0f13b50ee3ca98d0ea1ae3ca99fbbdb774fb8e663fc33b24fc9` |
| readiness-console.json | `d66a425da289150bd779a445035b6d00ef12dbb128c3249aa145b6977a7a802a` |
| readiness/negative-controls.json | `54590a876088abe98a2cb16812feab11e7adec85d45071721cbdf018b72acd59` |
| readiness/profile.json | `d1e71466c78de5b051da599b7c484d00b55894d6bb8a6d96ddf0803d275b8adf` |
| readiness/protected-paths.json | `778291f7997587b920d6f4fa366fcbd9b9e4042ac7b121c50afd6c1db7ecbf73` |
| readiness/protocol-controls.txt | `9f3acebce1be38b25a7a31fe13739689e5a58d2e7e81ecbd1b2474f5c19ad13b` |
| readiness/readiness-gate.json | `bf5336e7a0b78e75145a260c240c8ccefdca955241037a14d818dad17c2a1444` |
| synthetic-controls.json | `8f7acef61005f2ae9407f40b665b575b7cfc86d3ccc263a252c7d58b2d5394e4` |

Verified control totals: readiness negative controls 21/21 PASS; accepted
M5BR2 protocol controls 12/12 PASS; focused synthetic execution/safety
controls 8/8 PASS.

## 9. Final readiness disposition

- **Campaign contract accepted** — the four arms, four-launch maximum, one
  attempt per arm, zero retries, one large-model instance at a time.
- **Execution tooling qualified within model-free scope** — readiness,
  budget, supervisor, isolation, monitor, privacy and publication controls
  pass against synthetic children.
- **Fresh admission required** — identity, configuration, resource and
  competition admission must be re-bound immediately before any future arm;
  the current host observation is BLOCKED by competing model-serving activity.
- **Actual launch authority NOT GRANTED.** The four-arm runtime campaign must
  not start.

**STOP for independent E3B0 review. No self-acceptance.**
