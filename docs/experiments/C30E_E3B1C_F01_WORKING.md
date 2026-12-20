# C30E E3B1C-F01 — Supervised process ownership closure

**Status: CORRECTION IMPLEMENTED AND QUALIFIED MODEL-FREE ON A DEDICATED REVIEW BRANCH. STOP FOR INDEPENDENT REVIEW. NO SELF-ACCEPTANCE. NO MODEL LAUNCH.**

- Frozen baseline: `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
- Isolated worktree: `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review`.
- Review branch: `review/C30E-F01-ownership`, created from the frozen baseline.
- **Tested implementation revision: `3be15bd4f11e4a7a6434364c8e816962c87f9459`** (code commit; every control and regression below was re-run at this checked-out revision).
- `feature-C30E-CCTV` and the original campaign checkout were not modified; evidence publication is a later commit on the review branch only.

## 1. Independent finding F01

A model-free LLDB diagnostic established the real process topology:

```
supervisor -> lldb (registered PGID)
                -> debugserver (different PGID)
                    -> qwen-prefixed inferior (different PGID)
```

The accepted classifier excluded only *registered owned process groups*. The debugger's helper and inferior are in their own groups, so the campaign's own qwen-prefixed inferior was classified as competing model activity, which is sufficient to produce the observed Arm A runtime stop. Cleanup covered only the debugger's group, leaving the inferior alive. The original historical stop cannot be attributed conclusively: runtime classifier inputs and decisions were not retained (`live-topology-diagnostic.json`).

## 2. Corrected ownership model (smallest sufficient change)

Additive to the accepted supervisor; all existing defaults preserved:

1. **Verified creation and ancestry.** `OwnedProcessTopology` starts from the successfully created child (`Popen` identity) and grows only to processes whose parent is already verified in one bounded `ps` observation (`pid, ppid, pgid, lstart, comm`). No executable name grants ownership or exemption.
2. **Separately grouped helpers/inferiors.** Ownership is keyed on identity, not PGID, so debugserver and the inferior are owned even though each has a different PGID. `classify_processes` gains an additive `owned_pids` authority (default `None` preserves accepted behaviour); a group is exempt only when *every* observed member of it is verified (`fully_owned_pgids`).
3. **Consistent observation.** `resource_facts_with_ownership` derives ownership verification and competition classification from the *same* `ps` snapshot; an owned inferior cannot be reported as competing while an unrelated process in that snapshot still is.
4. **Races, reparenting, exit, stale/reused identity.** A verified identity survives its parent's exit (start-marker identity, not current PPID). The created child is usable as a signal target only while alive and unverified. A PID that reappears with a different start marker loses ownership; a new child is adopted only from a currently verified parent. Duplicate PIDs, malformed/empty/failed observations set `ambiguous` and force `unknown` competition (`risk=None`) plus unqualified cleanup.
5. **No unrelated signalling.** Targets are individual verified PIDs with a matching start marker (the root group is signalled only by the accepted group-path). A group containing an unverified member is never registered. Signal failures on a stale identity are ignored; identity that cannot be established stays fail-closed.
6. **Retained through cleanup.** Verified identities persist when the intermediate debugger exits; cleanup uses those identities, not the current PPID chain.
7. **One aggregate deadline.** `stop_child_group(..., owned_topology=...)` (default unchanged) adds separately grouped verified processes to the *same* 30 s graceful / 10 s forced aggregate budget — never a per-process or per-group budget.
8. **Full verification.** Success requires group disappearance *and* disappearance of every verified owned PID from a fresh bounded observation; incomplete discovery cannot qualify cleanup.
9. **Sanitized stop evidence.** `runtime_stop_evidence` carries bounded resource facts, the classification decision and verified ownership facts (PID/PPID/PGID/basenamed `comm`, start marker, ambiguity flag); no raw environment, absolute path or authority material.

Unchanged: admission thresholds, resource limits, 120 s outer deadline, four-launch budget, recorder, frozen validator, capture schema/camera adapter, backend, kernels and production engine. No name-based exemptions or bypasses were added.

## 3. Qualification (all at tested revision `3be15bd…`)

- **F01 ownership controls: 9/9 PASS** (`ownership-controls.json`). Real-host-topology controls (3) use the recorder-linked model-free LLDB fixture and the **actual live resource probe**: baseline defect reproduction, corrected debugger/debugserver/inferior ownership, owned qwen-prefixed inferior does not falsely compete, genuine unrelated competing fixture detected and causes the required STOP, separately grouped owned processes cleaned up, sanitized evidence retained. Deterministic-synthetic-observation controls (6): ambiguity fails closed, stale/reused identity and reparenting, group with an unverified member not registered, incomplete discovery cannot qualify cleanup, aggregate deadline enforced (two stuck identities, 0.2 s + 0.2 s, elapsed 0.40 s, not multiplied).
- **Accepted regressions (all exit 0):** E3A readiness 21/21; M5BR2 protocol 12 controls PASS; E3B0 8/8; E3B0R1 11/11; E3B0R2 17/17; E3B1A 15/15; E3B1AR1 10/10; E3B1BR1 11/11; E3B1BR2 connection 17/17; E3B1B preflight PASS; residual reproductions 0/6, 0/7, 0/5 and 0/8. See `regression-summary.json`.
- **Protected paths:** all 11 verified byte-identical to the frozen baseline (`protected-path-verification.json`).
- **Host:** live admission OK (78% free memory, ~414 MiB swap, ~131 GiB free disk, no competing large-model risk) at the qualification probe. Four pre-existing orphaned `observation_fixture` processes (PIDs 68441, 69251, 76001, 78068) were **not** signalled; no new fixture survivor remained after the F01 controls. No external application or service was touched.

## 4. Changed paths (review branch only)

- `c/tests/e3b0_campaign.py` — additive classifier authority, verified ownership model, consistent observation, aggregate full-topology cleanup, sanitized stop evidence; accepted defaults unchanged.
- `c/tests/e3b1c_f01_ownership.py` — new model-free F01 control module.
- `docs/experiments/C30E_E3B1C_F01_WORKING.md` — this record.
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` — append-only checkpoint.
- `docs/experiments/evidence/C30E_E3B1C_F01/` — five sanitized evidence files plus `SHA256SUMS`.

Evidence hashes (SHA-256, before manifest creation):

| File | SHA-256 |
|---|---|
| `host-admission.json` | `2fe861f358339d8dfcd293de5d9c5feb7a8a884cc20a5189ebaae3f40fa09df0` |
| `live-topology-diagnostic.json` | `f27ccb3f2cf84070d42f1b223215084568ee36f46a540b1a98b00d49d0b54dba` |
| `ownership-controls.json` | `8dbbea8e8bbc8e133c189621aa29df8888d79a9652edc2d20b6db26cda146b67` |
| `protected-path-verification.json` | `724f5f1e524d218842abc655f36f61dcfa2a3ff6791082a53200578ad573df16` |
| `regression-summary.json` | `ebd207bec349a6dab82fd7192b3b50e41e4470a778667329119ed71ee75086ae` |

## 5. Limitations and implications for the stopped campaign

- This closes the **model-free** ownership/cleanup defect. It does not identify the original historical stop trigger (classifier inputs were not retained) and does not establish CPU/Metal participation, capture, timing or clock facts.
- The stopped campaign `e3b1c-r3-7a773c2a` (one attempt consumed, three remaining) was **not** recovered, reset, regenerated, reauthorised or executed. Neither superseded campaign was touched. This branch does not change any campaign ledger, ledger digest, final binding or external authority.
- Any future use of the corrected supervisor would be a *new*, separately authorised action: it changes the implementation revision, therefore the extended binding and the final authority record. No such authorisation exists here.
- The accepted stand-in path still uses group-only cleanup when no verified topology exists (deterministic stand-ins provide no process rows); those controls continue to pass unchanged. The full topology path is exercised only with the real resource probe.

**STOP for independent review. No self-acceptance. No model launch, no approved engine execution, no authority issuance, no campaign recovery, no optimisation or performance claim, no termination of the four pre-existing orphaned fixtures.**
