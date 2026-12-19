# C30E E3B1C-R2 — Corrected campaign preparation and binding reconciliation

**Status: CORRECTED PREPARATION VERIFIED; PUBLISHED; AWAITING EXTERNAL AUTHORITY. NO MODEL LAUNCH. NO SELF-ACCEPTANCE.**

- Baseline: `150e93f656e24efeb5bdcc605a4efa02cb765b33`.
- Original campaign: `e3b1c-b14b9c9c61ca` — superseded, preserved, ineligible.
- Corrected campaign: `e3b1c-r2-1a4edac8` — prepared, four-arm verified.
- **Combined E3B1C budget: FOUR actual model launches (not four per campaign).**
- **Actual Colibri launches: ZERO.** No production execution entry was invoked;
  no source, authorization, ledger, debugger command or isolated artifact was
  modified after preparation.

## 1. Defect and root cause (E3B1C-R1 findings preserved)

The original preparation created isolated per-arm executable copies but called
`prepare_campaign_observation(engine_path=c/qwen36)`, binding the campaign plan
and debugger command file to the **original** executable path. The accepted
production entry necessarily supplies `context["executable"]`, the isolated
copy. `execute_debugger_bound_observation`'s guard compares those resolved
paths and refused Arm A before reservation or process creation:

`execution.status = BLOCKED`, `reason = engine executable differs from the
prepared campaign plan`; `may_launch=false`, `process_created=false`,
`actual_colibri_model_launches=0`.

Root cause was **(a) incorrect campaign preparation plus (c) an ordering
dependency** — not an implementation defect. Accepted interfaces support a
consistent campaign when isolation is established first and the plan is then
bound to that isolated path, as the stand-in controls demonstrate. Backend
identity is digest-bound (there is no approved-backend constant), so a
substituted backend changes the binding digest rather than being refused by
the boundary check alone.

Evidence preserved: `docs/experiments/evidence/C30E_E3B1C/launch-preflight.json`,
`arm-a-cpu-off-execution.json`, `arm-a-execution.err`,
`authorization-verification.json`, `authorization-field-check.json`.

## 2. Original campaign preserved and superseded

`supersession.json` records the original ledger digest `e219d0c48a7bde…`,
zero attempts, no campaign stop, no recovery flag, and its refusal history.
Nothing was deleted, reset or rewritten. The original campaign is explicitly
**superseded and ineligible for further execution**; its distinct ledger is
rejected in the new context, and its externally issued authority has a
different campaign id. The combined budget remains four launches.

## 3. Corrected preparation — isolate first, prepare second

Additive tool `c/tests/e3b1c_r2_correction.py` used only accepted interfaces:

1. **Isolation first:** one shared executable `…/isolated/qwen36` (SHA-256
   `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`) and
   one shared backend `…/isolated/backend_metal.o` (SHA-256
   `e4c77e3e2421d9736ead5a329d488bed7e8ffc19674361eb16482a9ccb9a65d1`),
   with four **independent, empty** sibling state directories `state-<arm>`.
   Shared parent satisfies the isolation rule for every arm.
2. **Preparation second:** `prepare_campaign_observation` bound the plan to that
   shared executable, regenerating the debugger command file (`target create`
   resolves to the shared executable), FIFO transport, layout facts and
   invocation fingerprint. No generated binding was manually patched.
3. **Ledger via accepted provisioning:** `provision_campaign` created one
   persistent `SYNTHETIC_ONLY` ledger for `e3b1c-r2-1a4edac8`, zero attempts,
   four remaining, no stop, bound to the regenerated command vector/fingerprint.

## 4. Four-arm verification (pre-publication revision `150e93f6…`)

`four-arm-verification.json`: **66/66 checks pass**, status
`VERIFIED_READY_FOR_EXTERNAL_AUTHORITY`. For each of cpu-off, cpu-on,
metal-off, metal-on: plan executable path equals the isolated context
executable; debugger target resolves to it; state is a distinct fresh sibling;
base and extended production bindings pass; remaining budget 4. Shared
executable/backend hashes remained immutable. Command-file hash and invocation
fingerprint reconciled with the ledger authorization. Ledger has zero attempts,
four remaining, no stop/recovery. Original campaign preserved, distinct, and
not resumable.

Pre-publication extended binding digests (recomputed after publication for the
final authorization — see §6):

| Arm | Extended binding SHA-256 at `150e93f6…` |
|---|---|
| cpu-off | `5e309dbe12c42b49e226b3e9724b0a7ff1164f768a08f0faeed63a2740eb3217` |
| cpu-on | `b3fd417bbb4f92ec7c3a5540cb22bc6841fe14b9772eb8803875eb67fa7da28f` |
| metal-off | `664e0109219b05a4b96f2f67b17a4af0d5e396c532b5fed771d541d0f293ee17` |
| metal-on | `97c9d93524b014f7585bebec7db7d733a8a57b3804c113e439d11012961ff3e1` |

## 5. Negative controls (disposable artifacts; model-free)

- Original-path vs isolated-path mismatch reproduced for **all four arms**
  (guard predicate), and the original ledger is rejected in the new context.
- Disposable positive boundary OK; non-fresh state refused; substituted
  executable refused; substituted backend changes the binding digest.
- Missing authority refused; preparation-only launch boundary and production
  launch gates both report `may_launch=false`, `process_created=false`, zero
  launches. The real production execution entry was **not** invoked.

## 6. Final authorization binding (computed after publication)

Per the assignment, the final Arm A extended binding is computed **only after
all commits and publication**, using the published HEAD. It is reported in the
STOP response and recorded as uncommitted evidence
(`docs/experiments/evidence/C30E_E3B1C_R2/final-arm-a-binding.json`); no HEAD
advance or bound-campaign modification follows it. The external authority must
issue the record itself; nothing here generates or signs it.

## 7. Publication scope

Authorized files only: this record, the append-only handover checkpoint, the
additive tool, R2 sanitized evidence, the preserved R1 negative evidence and
the refreshed E3B1C manifest. No credentials, raw environments, private model
paths or authority files are committed. Protected source, frozen validator,
recorder, schema, capture adapters, backend, kernels, production sources and
historical evidence are unchanged. `CLOCK_QUALIFICATION_REQUIRED`, UNKNOWN
critical-path/recoverable-time eligibility, deferred mandatory A04 and
CPU-vs-Metal descriptive-only comparison remain binding.

**STOP awaiting independent review and external PRODUCTION authority. Actual
launches: ZERO. No Arm A execution, no subsequent arms, no E4/E5/C31.**
