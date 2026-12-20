# C30E E3B1C-F01R1 — Ownership authority and cleanup closure

**Status: CORRECTION IMPLEMENTED AND QUALIFIED MODEL-FREE ON THE EXISTING REVIEW BRANCH. STOP FOR INDEPENDENT REVIEW. NO SELF-ACCEPTANCE. NO MODEL LAUNCH.**

- Protected `feature-C30E-CCTV` baseline: `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
- Review branch: `review/C30E-F01-ownership`; prior review baseline `347ad72a237f2e1d6cd9be3cec25129c9ddd9184`.
- **Tested implementation revision: `b356eced935d5040d4de4c9fd556bd83be8bc6f8`** (code commit; all controls and regressions below re-run at that checked-out revision).
- Evidence publication is a later commit on the same review branch. No commit or push touched `feature-C30E-CCTV` or the original campaign checkout.

## 1. Independent residuals reproduced before fixing

All five counterexamples were reproduced against committed F01 source with **mocked signal operations and simulated observations/clocks** — no real signal to an invented PID/PGID (`baseline-counterexamples.json`):

| Residual | Reproduction |
|---|---|
| F01 | `killpg(7000, SIGTERM)` issued unconditionally although the group contained an unverified member. |
| F02 | Late descendant appeared in the final observation; `verified_targets` was called on fresh rows without reconciling the tracker → `ok=true`, no survivors. |
| F03 | Ambiguous tracker with zero identities → `ok=true`, `surviving_owned=[]`, zero topology probes. |
| F04 | Root reappeared with a different start marker → re-enrolled, `ambiguous=false`. |
| F05 | Two 5 s topology probes under a 0.2 s + 0.2 s budget → `cleanup_elapsed_seconds=10.0`, `bounded=true`. |

## 2. Corrections (within the accepted supervisor/ownership architecture)

1. **Authority agreement (F01).** Termination uses only individual, current, start-marker-verified PIDs from the same ownership authority used by classification. `killpg` is never used in the topology path; a mixed or unverified group is never signalled.
2. **Late descendants and exits (F02).** Cleanup reconciles a private frozen clone of the tracker on every bounded observation, so descendants created after the last runtime observation are adopted and signalled, and intermediate exits are reflected. Final verification is always attempted and names survivors. Zombie/`<defunct>` rows are recognised as exited, not live survivors.
3. **Unknown ownership (F03).** Missing adoption, ambiguity or failed discovery fails closed immediately: `ok=false`, `surviving_owned=None`, no signals. Root exit no longer implies descendant disappearance; the exception path attempts cleanup whenever a process was created and cleanup had not already run.
4. **Root identity (F04).** The root is bound to its creation identity by explicit `adopt_creation_root`. It is never inferred later from PPID; a changed start marker drops and permanently bars re-enrolment. Identity precision is documented: `ps lstart` is **seconds-resolution and not a race-free guarantee** — any mismatch is ambiguous and fails closed.
5. **Absolute deadline (F05).** One aggregate deadline bounds every probe, wait and rediscovery; `bounded` is measured from elapsed time, not asserted. Exceeded bounds set `bounded=false` and `ok=false`.
6. **Integrity.** No duplicate live resource probe (the ownership-aware runtime path does one observation and one numeric probe). Explicit `runtime_probe` stand-ins retain their accepted semantics and bypass the topology path. `tracker.freeze()` prevents abandoned timed-out probe workers from mutating state; cleanup reconciles a clone. The actual stopping observation is retained separately from earlier successful observations. Evidence is recursively capped/redacted and its `bounded`/`sanitized` flags are computed from the final serialized size and a forbidden-marker scan.

No threshold, deadline, launch budget, production engine, recorder, validator or camera was altered. No parallel launcher exists.

## 3. Qualification at tested revision `b356ece…`

- **F01R1 controls: 12/12 PASS** (`ownership-controls.json`): the five residual corrections, abandoned-worker freeze, early-root-exit descendants, zombie non-survivor, retained F01 controls, plus two real-host controls.
- **Real controls** use the recorder-linked model-free LLDB fixture and the actual live resource probe: corrected full-topology ownership/cleanup and a genuine unrelated `qwen36_competitor` that remains detectable, causes the required STOP, survives cleanup, and is torn down only afterwards by test-owned teardown.
- **Simulated controls** use deterministic observations and mocked `os.kill`/`os.killpg`; the review states `real_signals_to_simulated_identities=false`.
- **All accepted suites exit 0:** F01 9/9, E3A readiness 21/21, M5BR2 12 controls PASS, E3B0 8/8, E3B0R1 11/11, E3B0R2 17/17, E3B1A 15/15, E3B1AR1 10/10, E3B1BR1 11/11, E3B1BR2 17/17, E3B1B preflight PASS, residual reproductions 0/6, 0/7, 0/5, 0/8 (`regression-summary.json`).
- All 11 protected paths byte-identical to the frozen baseline (`protected-path-verification.json`).
- Live read-only admission OK at the qualification probe; four pre-existing orphaned `observation_fixture` processes (68441, 69251, 76001, 78068) untouched; no new fixture survivor from the R1 controls.

## 4. Changed paths (review branch only)

- `c/tests/e3b0_campaign.py` — authority agreement, root creation binding, clone/freeze reconciliation, state-aware targets, absolute deadline, measured evidence bounds.
- `c/tests/e3b1c_f01_ownership.py` — retained F01 controls updated to the stricter authority API.
- `c/tests/e3b1c_f01r1_ownership.py` — new F01R1 controls.
- `docs/experiments/C30E_E3B1C_F01R1_WORKING.md`, append-only `docs/sessions/COLIBRI_SESSION_HANDOVER.md`.
- `docs/experiments/evidence/C30E_E3B1C_F01R1/` — five JSON records plus `commands.txt` and `SHA256SUMS`.

Evidence hashes (SHA-256, before manifest creation):

| File | SHA-256 |
|---|---|
| `baseline-counterexamples.json` | `6dbdd680107939ffe6aea4f83c659e9b2cf1c0e15769d5ba95f6efbcec23a5d4` |
| `host-admission.json` | `8ef3fe0cb634193dc683fa09201fd7533abb8724ae17ae36aba2e88dc40ccfd7` |
| `ownership-controls.json` | `eb2c3da5730d5394420033e0c6d1755b01a17016f98e9951812dc42a209be69a` |
| `protected-path-verification.json` | `cf3e900be45f8ea980594f9cdf8fc9366a13089d07ec34499475ce3356e3d5f1` |
| `regression-summary.json` | `ce688edfbb9004b848af6b53b9628c2aca66d9c0187b9ab079cb27a7d9eda6f7` |

## 5. Limitations and campaign implications

- Seconds-resolution `ps` start markers cannot eliminate a same-second PID/PGID reuse race; the system fails closed on detected mismatch, and this architectural limitation is recorded explicitly rather than claimed race-free.
- This is model-free qualification of ownership and cleanup only. It does not identify the original historical stop trigger or establish compute participation, timing, capture or clock facts.
- Stopped campaign `e3b1c-r3-7a773c2a` (**one attempt consumed, three remaining**) and both superseded campaigns were not recovered, reset, regenerated, reauthorised, migrated or executed; no ledger, ledger digest, binding, external authority or protected-branch HEAD changed.
- Any future launch with the corrected supervisor would change the implementation revision and therefore the extended binding; it requires a newly issued external authority and is not granted here.

**STOP for independent review. No self-acceptance, model launch, authority issuance, campaign recovery, optimisation or performance claim. Do not terminate the four pre-existing orphaned fixtures.**
