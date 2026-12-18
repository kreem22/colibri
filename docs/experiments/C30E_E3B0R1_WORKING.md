# C30E E3B0R1 — Integrated Execution Authority and Supervisor Closure

**Status: CAMPAIGN CONTRACT UNCHANGED · EXECUTION TOOLING QUALIFIED IN MODEL-FREE SYNTHETIC SCOPE · FRESH ADMISSION REQUIRED · ACTUAL LAUNCH AUTHORITY NOT GRANTED.**

**Accepted source baseline:** `306bf63568233331b8ea8a1f47866fb10a8e30b3`.
**Tested implementation revision:** `cc314990af064edfa25c676ba00397518f9b568b`
(verified from an isolated committed checkout of that revision).
**Evidence-only publication revision:** the commit that adds this working
record and `docs/experiments/evidence/C30E_E3B0R1/run-20261218T194637Z/`.

Actual Colibri model launches consumed: **ZERO**. No Metal dispatch, no service
execution or termination, no clock calibration, no optimization, no E4/E5/C31.
The competing Ollama/llama-server activity on this host was observed and left
untouched.

---

## 1. Continuity

Local HEAD, the `fork/feature-C30E-CCTV` tracking ref and the actual remote
(`git ls-remote fork refs/heads/feature-C30E-CCTV`) were all
`306bf63568233331b8ea8a1f47866fb10a8e30b3` before modification. The E3
runtime qualification contract, the E3A readiness record, the E3B0 execution
readiness record and the append-only session handover were read; the campaign
contract (four arms, four launches maximum, one per arm, zero retries, one
large-model instance at a time) is unchanged and was not redesigned. E2 was not
reopened.

## 2. Reproduced residuals and their closures

Baseline reproduction against the committed baseline (`c/tests/e3b0r1_repro.py`
executed in an isolated checkout of `306bf63`) observed **6 of 6** residuals.
The same harness against the fixed tree observes **0 of 6**.

| # | Residual (reproduced at baseline) | Closure in the fixed tree |
|---|---|---|
| A | `isolated_identity_binding()` reported `ok` when the executable hash did not match the approved executable identity | The executable hash is now compared against an independently approved expected hash (`APPROVED_EXECUTABLE_SHA256` = `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`); model and tokenizer remain separately bound. A mismatched executable now fails with `executable identity mismatch`. |
| B | `sanitized_env()` accepted `{id: cpu-off, compute: METAL_REQUESTED, observer: ON}` | Configuration is derived from the canonical arm ID. A mapping whose `compute`/`observer` contradict the canonical arm raises `ValueError`; no contradictory classification can be applied. |
| C | E3A `evaluate()` accepted an unapproved positive threshold (e.g. load ratio 99) | The gate now requires **exact** approved threshold values (`set` equality plus value equality), and the monitor refuses any non-approved profile. `None`, negative, missing and unapproved-positive values all fail closed. |
| D | `reserve_attempt()` accepted the public constant `AUTHORITY_TOKEN`, and a second ledger path could be used | Authorization is now an externally supplied, HMAC-SHA256-bound record (schema `c30e.e3b0r1.authorization/1`) carrying campaign id, implementation revision, approved engine identity, synthetic engine/child identities, canonical arm set, threshold-profile digest and the single designated ledger/lock paths. The public constant grants nothing; reservations against any other ledger path, with a mismatched campaign identity, or without a verified signature are refused. |
| E | `prepare_publication()` permitted private fields nested inside allowed top-level fields | Publication is now an explicit typed projection: enumerated fields only (`arm_id`, `compute`, `observer`, `outcome`, `protocol_result`), non-negative integer `bounded_counts` from a fixed field set, a fixed-key `config_allowlist` of bounded strings, and SHA-256 `integrity_bindings`. Nested dictionaries and arbitrary raw strings are refused, and private/absolute-path content is rejected anywhere in the record. |
| F | `monitor_decision()` accepted a missing `concurrent_large_model_risk` value | The competition status must be present and `False`. Absence, `None`, or `True` blocks; `readings_valid` must be `True`; missing memory/swap/disk readings block. Launch thresholds and runtime stop thresholds are evaluated in distinct phases. |

## 3. Integrated execution path

`c/tests/e3b0_campaign.execute_synthetic_arm()` is the single bounded
workflow. It is exercised only with harmless synthetic children; the real
Colibri engine has no launch path in this module. The workflow enforces, in
order, and refuses before process creation if any prerequisite fails:

1. externally supplied authorization record (signature, campaign id, revision,
   arm set, threshold digest, ledger/lock paths);
2. exact implementation revision match;
3. canonical arm selection;
4. exact approved threshold profile;
5. exclusive campaign execution lock (taken before identity and admission work,
   so reservation and execution are serialized);
6. identity binding of the authorized executable, plus the approved GGUF and
   tokenizer hashes; the accepted engine artifact's identity is recorded when
   present and never launched;
7. authorized synthetic child identity;
8. single designated ledger present, readable, and campaign-consistent;
9. fresh resource admission (readings, thresholds, competition);
10. durable, atomic attempt reservation (file and directory fsynced) before
    process creation;
11. effective child environment derived from the canonical arm;
12. runtime monitoring while the child runs;
13. strict outer deadline (120 s from process creation by default) with 30 s
    graceful and 10 s forced cleanup bounds;
14. owned-process-group cleanup with explicit survivor verification;
15. persistent attempt finalization;
16. allowlisted publication.

Observed integrated results (11/11 controls pass, isolated committed tree):

- **Positive control:** `cpu-off` synthetic child → `COMPLETED`, attempt
  finalized `COMPLETED`, publication allowed, cleanup verified, zero model
  launches.
- **Negative mutations (no process created):** tampered authorization
  (signature invalid), implementation-revision mismatch, unapproved threshold
  profile, missing ledger, malformed ledger, contradictory ledger campaign
  identity.
- **Admission and budget (no process created):** unresolved competition,
  loss of safety readings, duplicate arm attempt, lock contention.
- **Supervisor:** outer deadline expiry → `TIMEOUT` with no surviving owned
  process; graceful-termination refusal → `TIMEOUT` with no surviving owned
  process; parent exit with a surviving same-group child → `FAILED`
  ("owned child survived parent exit") with the group cleaned and no survivor;
  runtime free-memory breach → `STOPPED`; runtime monitor failure → `STOPPED`.
  Each stop ends with a verified empty survivor set before the lock is
  released. No unbounded stdout read is performed (child output is discarded,
  never buffered).
- **Publication:** the integrated workflow publishes only through the typed
  projection; observer-OFF arms publish no recorder-derived counts.

## 4. Identity, arm and budget authority

- Engine identity is bound to the independently approved executable hash
  `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`.
  Model (`627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203`)
  and tokenizer (`aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10`)
  remain independently bound.
- Arm configuration is derived from the canonical arm ID only; contradictory
  caller classifications are refused.
- The authorization record is revision-bound and campaign-bound, signed with an
  HMAC key held outside the repository. An embedded string constant is not
  authorization. Only `SYNTHETIC_ONLY` authority exists in this assignment.
- One designated ledger and lock per campaign, named by the authorization
  record. A missing ledger for an established campaign, a different ledger
  path, malformed data, or a contradictory campaign identity all fail closed.
- Failed and timed-out attempts are never reset; the campaign maximum remains
  four attempts and one per arm.

## 5. Supervisor and monitor integration

The outer deadline is 120 seconds measured from process creation, with bounded
30-second graceful cleanup and 10-second forced cleanup. Runtime monitoring
runs while the synthetic child executes (not only before it) and applies the
runtime stop thresholds (free memory <20%, absolute swap >2900 MiB) plus
competition and reading-validity checks; launch thresholds (free memory ≥40%,
swap ≤2600 MiB, disk ≥2 GiB) are evaluated separately at admission. Parent
exit alone is not accepted as cleanup: the workflow inspects the owned process
group for survivors and cleans it if needed. Only the owned child group is
signalled; external services are never touched.

Current host observation (unchanged, not acted upon): `ollama` and
`llama-server` are running, so `concurrent_large_model_risk = true`; free
memory 83%, absolute swap 1213.75 MiB, free disk ~20.12 GiB. A real fresh
admission would therefore be refused.

## 6. Publication authority

Publication uses explicit typed, bounded projections. Prompt/completion
content, token IDs, credentials, absolute private paths, raw environment or
process data and unrestricted memory content are rejected, including when
nested inside a recognized field. Observer-OFF arms cannot publish recorder
counts or recorder-derived conclusions; observer-ON recorder counts require
integrity bindings. Sentinel mutations through the actual publication
preparation path are rejected. No new exporter authority pins, descriptors or
canonical pins were created.

## 7. CPU/Metal profile continuity

Source inspection (`c/qwen36.c`) establishes the following semantics:

- `Q36_GQ_ZC` selects the **host** GGUF expert memory path: `1` keeps the
  zero-copy read-only mmap of expert shards, `0` falls back to the copying
  `expert_fetch` path. It is a memory-mapping profile, independent of Metal
  compute.
- `COLI_METAL_IQ2_XXS` is the Metal IQ2 request selector; `1` requests native
  IQ2 Metal expert execution (with CPU fallback if Metal init fails),
  `0` disables the Metal IQ2 path. `COLI_METAL_IQ2_ZC_REG` selects Metal
  zero-copy registration.

E3B0 had zeroed `Q36_GQ_ZC` (and the batch flag) for CPU arms, which would
have changed the host memory profile merely to label an arm `CPU_ONLY`. The
corrected CPU control configuration therefore keeps the accepted common host
profile (`Q36_GQ_ZC=1`, `COLI_METAL_IQ2_XXS_BATCH=1`,
`COLI_METAL_IQ2_FUSE_GU=0`) and disables only the Metal IQ2 request and Metal
zero-copy registration (`COLI_METAL_IQ2_XXS=0`, `COLI_METAL_IQ2_ZC_REG=0`),
with `C30E_CCTV=0/1` for observer OFF/ON and `C30E_CCTV_METAL` following the
compute request.

Unresolved, source-supported limitation: configuration alone does not
establish compute participation. Positive CPU-path evidence and evidence of
the absence of unintended Metal execution remain **unavailable** and are not
inferred from flags. Actual CPU/Metal participation stays unestablished until
separately authorized runtime execution.

## 8. Verification

All suites were executed from an isolated committed checkout of the tested
implementation revision `cc314990af064edfa25c676ba00397518f9b568b`:

| Suite | Result |
|---|---|
| E3B0/E3B0R1 readiness controls (21) | 21/21 PASS |
| Accepted M5BR2 protocol controls | 12/12 PASS |
| E3B0 synthetic safety controls (8) | 8/8 PASS |
| E3B0R1 integrated synthetic controls (11) | 11/11 PASS |
| Baseline residual reproduction | 6/6 residuals reproduced (negative evidence preserved) |
| Fixed-tree residual reproduction | 0/6 residuals remain |
| Protected paths vs authorized baseline | unchanged |
| Outer evidence manifest | 11/11 entries verified |

Note: in the isolated checkout the untracked accepted build artifact
`c/qwen36` is absent, so the full readiness gate reports the engine artifact
as unavailable and blocks; the 21 readiness controls themselves pass. The
readiness evidence published here was produced in the working tree where the
accepted artifact is present and hash-verified.

## 9. Protected scope

No production source, schema, recorder, validator, camera adapter, Metal
backend, kernel, Makefile, exporter, descriptor, authority pin or historical
evidence was changed. All accepted capture bounds and classifications (965
events, 16-command cap, two-forward limit, single producer, single 64 MiB
ceiling, 889-event INDETERMINATE mask 9, 17-event COMPLETE_FOR_PROFILE), the
A04 deferred mandatory obligation, `CLOCK_QUALIFICATION_REQUIRED` and UNKNOWN
critical-path/recoverable-time eligibility are preserved.

## 10. Evidence

`docs/experiments/evidence/C30E_E3B0R1/run-20261218T194637Z/`

| Artifact | SHA-256 |
|---|---|
| baseline-residual-reproduction.json | `fada548513db3a2279138c74b972e447e6737d5943a65fae40fea3a271881a93` |
| fixed-residual-reproduction.json | `6741e2917338b8c5ef1ba849dd5ecfb8ec71de2cf12be339b87bf6de97c5cade` |
| integrated-controls.json | `4f4b124b52bf0dac31799d6467f260e5ff1267a0de7243ea11fef068deba2ffb` |
| readiness-console.json | `37e4280e06fdb5ac2953c52c74884b796a5cea634d46d7d76a3931d2271eed16` |
| readiness/negative-controls.json | `54590a876088abe98a2cb16812feab11e7adec85d45071721cbdf018b72acd59` |
| readiness/profile.json | `d1e71466c78de5b051da599b7c484d00b55894d6bb8a6d96ddf0803d275b8adf` |
| readiness/protected-paths.json | `778291f7997587b920d6f4fa366fcbd9b9e4042ac7b121c50afd6c1db7ecbf73` |
| readiness/protocol-controls.txt | `3651076b0484b30eeb36a275478ecfe913dcc42f46ffa09773af580028151dc8` |
| readiness/readiness-gate.json | `72fa23330bf53f4387b410a49496a5b8139b43b8214478bdf9a63651fe0cef02` |
| synthetic-controls.json | `963b4eb7477ea891a4a313af79547f303a8aad7aa769b302ccf4ead12e974558` |

## 11. Remaining unsupported facts

- Actual CPU-path participation and absence of unintended Metal execution:
  unestablished (configuration is not evidence).
- Fresh runtime admission: not granted; currently refused by competing
  Ollama/llama-server activity, which must remain untouched.
- Real-engine launch authority: **NOT GRANTED**; only `SYNTHETIC_ONLY`
  authority exists.
- Statistical performance qualification, clock qualification, E4/E5/C31:
  out of scope and untouched.

**STOP for independent review. No self-acceptance. The four-arm runtime
campaign must not start.**
