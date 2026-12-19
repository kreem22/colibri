# C30E E3B1B — Controlled Runtime Observation

**Status: PREFLIGHT AND LAUNCH PREPARATION COMPLETE; FRESH-EXTRACTION INTERFACE BLOCKER REPORTED; STOP BEFORE ACTUAL EXECUTION. NO SELF-ACCEPTANCE.**

**Authorized baseline:** `f6344c57a1ec894481f68c5b52665ca1ba42a4f8`
**Branch:** `feature-C30E-CCTV`
**Actual Colibri launches consumed: ZERO.** No production process created, no
Metal dispatch, no service start/stop, no clock calibration, no optimization,
no E4/E5/C31, no E2 reopening, no CCTV infrastructure redesign.

Independent review accepted E3B1AR1 within its synthetic/replay qualification
scope. This assignment does not reopen or redesign that accepted scope.

## 1. Continuity

Before modification, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and
the actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched the
authorized baseline `f6344c57`. The session handover, E3 runtime qualification
contract and the accepted E3B1AR1 working record were read. All accepted
controls, protected source boundaries, resource thresholds and the four-arm
campaign budget are preserved. `continuity()` in `c/tests/e3b1b_preflight.py`
re-reports the three-way match (`CONTINUOUS`).

## 2. Production execution — adapter readiness, no launch

The accepted integrated supervisor (`c/tests/e3b0_campaign.py`) and production
adapter (`c/tests/e3b1a_production_adapter.py`) are connected and exercised
through their existing interfaces; they were not redesigned. `arm_plan()` for
each canonical arm binds the isolated executable, invocation fingerprint,
model GGUF, tokenizer, backend object, source revision, effective environment
and fresh runtime-state requirement. `verify_production_launch_boundary()` and
`production_launch_gate()` remain fail-closed: even a correctly signed
stand-in `PRODUCTION` record yields `may_launch: false`, `process_created: false`
and zero model launches. Single process-creation authority, monitored
execution, durable reservations, owned cleanup and persistent campaign-stop are
unchanged. No production invocation occurred and none is authorized.

## 3. Fresh recorder extraction — BLOCKED (precise interface blocker)

Historical replay remains `FIXTURE_REPLAY` and was never substituted for fresh
computational evidence. The accepted M5BR1 extraction mechanism was inspected,
not rerun as runtime footage. The existing evidence adapter cannot be connected
to a fresh observer-ON arm for either profile without redesigning accepted,
protected-facing tooling or manufacturing expectations from historical Metal
footage. Precise, source-grounded citations (see `fresh-extraction-readiness.json`):

- `c/tests/e3b1a_production_adapter.py:805` requires `event_count == 889`,
  `events_drained == 889`, `emission_attempts == 889` and
  `events_size == 889*512`; `:833` requires `stats[0:3] == (889, 889, 889)`;
  `:885` publishes `admitted_events == 889`.
- `c/tests/e3b1a_production_adapter.py:852` requires exactly 32 GPU command
  chains with states `[1, 2, 4, 5, 6]`. A CPU observer-ON process emits no GPU
  command family, so its footage can never satisfy this adapter. This is the
  **CPU-ON blocker**.
- `c/tests/validate_c30e_cctv_m5br2.c:14` hard-codes `#define EVENT_COUNT 889`
  and reads exactly `889*512` event bytes (`:125`); `build_plan()`
  (`:55-103`) encodes a route-dependent prefill/decode GEMV/MULTI order and
  declares at `:75` that "These kinds/order are execution facts, not
  independently predicted expectations." A fresh Metal-requested arm has
  route-dependent GPU command count/order (expert selection) that is not
  derivable from source. Reusing the historical 889/32 plan as a fresh
  expectation would manufacture expected event counts from historical Metal
  footage, which is forbidden. This is the **Metal-ON fresh blocker**.
- `c/tests/verify_c30e_cctv_m5br1.py:44,81,84` likewise hard-code the 5-stage
  GPU lifecycle, `len(commands) == 32` and `event_count == 889`.
- `c/tests/run_c30e_cctv_m5br1_extraction.py:34-46` builds a Metal-only
  model-free fixture (`-DCOLI_METAL`, Metal frameworks, `gemv`); it does not
  extract CPU observer footage from an actual Qwen process.

The frozen validator `c/c30e_cctv_validator.c` is a general engine and was not
modified. Per the assignment's contingency, **STOP before launching**; fresh
CPU-ON and Metal-ON extraction readiness is `BLOCKED` pending independent
authorization to change the bound reader/adapter expectations with
source-grounded values.

## 4. Interactive resource preflight (read-only)

`c/tests/e3b1b_resource_preflight.py` provides interactive assessment with
select / refresh / cancel options and a `--snapshot` mode. It never terminates
an application: closure requires explicit user confirmation followed by fresh
resource admission. Captured snapshot (`resource-snapshot.json`):

- Memory: 16 GiB total; system-wide free **28%** (below the 40% launch minimum).
- Swap used: **~1635 MiB** (within the 2600 MiB launch ceiling); not idle-only.
- Free disk: ~107.8 GiB (above the 2 GiB minimum).
- Competing model services detected and left **untouched**: `llama-server`
  (Gemma-4-E2B, ~3.4 GiB RSS in the live sample), `ollama serve`, `bionic`.
- Launch admission: **REFUSED** (`unresolved concurrent model/serving
  activity`, fail-closed). No application or service was stopped.

## 5. Four-arm plan (prepared, not executed)

CPU observer OFF / CPU observer ON / Metal observer OFF / Metal observer ON,
with the binding workload `SUBMIT 1 0 56 2 0 1`, two generated tokens,
temperature 0 / top-p 1, `KV_SLOTS=1`, `Q36_MAXT=64`, `OMP_NUM_THREADS=6`,
BASELINE observer tier, one model instance, four launches maximum, one attempt
per arm, zero retries. The 120-second outer ceiling, 30-second graceful and
10-second forced owned-group cleanup, 64 MiB capture ceiling and all
launch/runtime memory, swap and disk thresholds are unchanged. Identity settings
are bound; effective configuration is not runtime evidence. See
`preflight-record.json` → `four_arm_plan`.

## 6. Qualification (stand-ins, no launch budget consumed)

`c/tests/e3b1b_preflight.py` and `c/tests/test_e3b1b_preflight.py` were run at
the authorized baseline with harmless stand-ins. Production-entry controls:

| Case | Authority verified | Binding ok | may_launch | process_created |
|---|---|---|---|---|
| missing | false | true | false | false |
| unsigned | false | true | false | false |
| stale revision | false | true | false | false |
| wrong identity | false | true | false | false |
| valid signed stand-in | true | true | false | false |
| backend substitution | false | true | false | false |
| nonfresh state | false | false | false | false |

The prepared gate always reports `may_launch: false`, `process_created: false`,
zero launches. Missing, stale, unsigned, mismatched-identity and substituted
authority cannot create a production process.

Regression obligations preserved (all re-run, all exit 0, zero launches): E3A
readiness 21/21, M5BR2 protocol 12/12, E3B0 safety 8/8, E3B0R1 11/11,
E3B0R2 17/17, E3B1A 15/15, E3B1AR1 10/10, baseline defects 0/8 reproduced,
new E3B1B focused controls PASS.

## 7. Protected scope and evidence

Modified/added files are limited to three new E3 test-tooling paths
(`e3b1b_preflight.py`, `e3b1b_resource_preflight.py`,
`test_e3b1b_preflight.py`), this record, an append-only handover entry and the
new evidence directory. `protected-path-verification.json` confirms all
protected source paths are byte-identical to HEAD and all seven accepted
E3B1AR1 implementation hashes still match. No production source, recorder,
validator, schema, capture adapter, Metal backend, kernel, Makefile, exporter,
descriptor, authority pin, binding contract or historical evidence changed.
A04 remains deferred mandatory; `CLOCK_QUALIFICATION_REQUIRED` and UNKNOWN
critical-path/recoverable-time eligibility remain binding.

Evidence: `docs/experiments/evidence/C30E_E3B1B/run-20261219T091154Z/`, with
`preflight-record.json`, `resource-snapshot.json`,
`fresh-extraction-readiness` detail inside the record,
`protected-path-verification.json`, regression logs and `SHA256SUMS`.

## 8. Separate readiness and authority facts

- **Production adapter readiness:** PREPARED / fail-closed; qualified in
  stand-in scope; independent acceptance pending.
- **Fresh CPU/Metal extraction readiness:** BLOCKED (precise citations in §3).
- **Host admission and competing applications:** REFUSED; `llama-server`,
  `ollama`, `bionic` detected and left untouched.
- **Launch authorization:** NOT GRANTED.

**STOP before actual execution. Wait for explicit independent launch approval.
Actual Colibri launches: ZERO.**
