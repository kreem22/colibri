# C30E E3B1C — Controlled Four-Arm Runtime Observation

**Status: PRELAUNCH PREPARATION COMPLETE; STOP AT THE PRELAUNCH AUTHORIZATION BOUNDARY. NO MODEL LAUNCH. NO SELF-ACCEPTANCE.**

- Authorized baseline: `a4e627c74a2ded327a346b7f6410cefd4b12ffc1` (short `a4e627c7`).
- Independent review accepts E3B1BR2R1 within its model-free qualification
  scope; the committed evidence manifest is reported as verified 14/14.
- **Actual Colibri launches: ZERO.** No production process was created, no
  Metal work dispatched, no service started/stopped, no clock calibration, no
  optimization, no E4/E5/C31/HY, no E2 reopening, no CCTV redesign. The only
  new processes were the accepted `m5b_layout` build helper during layout
  preparation; they are not model processes.

## 1. Continuity (§ assignment)

Before modification, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and
the actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all resolved to the
authorized baseline `a4e627c7`. The handover, E3 runtime qualification
contract and the accepted E3B1BR2R1 working record were read. `continuity()`
in `c/tests/e3b1c_prelaunch.py` re-reports `CONTINUOUS`. No accepted
implementation, protected source, frozen validator, recorder, schema, capture
adapter, backend, kernel, exporter, descriptor, authority pin or historical
evidence was modified.

## 2. Identity checks (§ prelaunch 1)

Verified through the accepted `e3b1a_production_adapter.readiness_bindings`
(no independent expectations invented):

| Artifact | Result |
|---|---|
| Source revision | `a4e627c74a2ded327a346b7f6410cefd4b12ffc1`, valid |
| Isolated engine (accepted `c/qwen36`) | SHA-256 `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`, matches approved |
| Backend object (`c/backend_metal.o`) | present, SHA-256 bound at the launch boundary |
| GGUF | SHA-256 `627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203`, matches approved; size 11,819,399,456 bytes |
| Tokenizer | SHA-256 `aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10`, matches approved |
| Workload request digest | `0c5fc309ef4ed8f0af66ba882e81c234152b0d187b5fd86870a1fab208c14d8a` (`SUBMIT 1 0 56 2 0 1`) |
| Threshold profile digest | `e59fc4554f937522af5d33436ab692d6f888b653a4c0782168a50de05bbfa71e` |

All identity checks pass. `isolated_identity_binding` remains the definitive
GGUF/tokenizer identity authority; no independent hash substitution is accepted.

## 3. SNAP and model-directory metadata resolution (§ prelaunch 1)

The accepted environment derives `SNAP` from the verified model directory
(`Path(tokenizer).parent`), not from the shell environment (SNAP was unset in
the operator shell). Resolution was confirmed for all four arms:

- `SNAP` equals the canonical model directory
  `…/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri` (basename only published).
- `config.json` → `colibri_gguf.source` and `gguf.json` → `gguf` both resolve
  to `…/Qwen3.6-35B-A3B-UD-IQ2_XXS.gguf` — the exact approved GGUF, not a
  merely independently hashed model located elsewhere.
- `.coli_analysis.json` signature binds that GGUF basename and its exact byte
  size; the on-disk GGUF SHA-256 matches the approved constant.
- Per-arm environment digests (prefix): cpu-off `e9c2dde8070f5a47`,
  cpu-on `704d08e715d67113`, metal-off `90df889c5fea6daf`,
  metal-on `e1369871c7688a07`.

## 4. Prepared debugger invocation, layout, state and ledger (§ prelaunch 1)

Using only accepted interfaces (`prepare_campaign_observation`,
`fresh_supervised_plan`) into an isolated, uncommitted runtime directory:

- Debugger command file (live FIFO pipe endpoints, one-shot release-boundary
  breakpoint, debugger-recorded inferior exit status), SHA-bound; command shape
  `lldb --batch --source <command-file>`; never executed.
- Extraction layout facts from the accepted `m5b_layout` tool,
  SHA-256 `e36c383bd77aba278b1585de9a6488a4fd97f7f76c107269ac2aaa8506020f13`.
- Per-arm isolated runtime state directories, each containing a copy of the
  approved engine and the backend object, with an empty fresh `state/`;
  verified fresh at preparation.
- One persistent campaign ledger (`SYNTHETIC_ONLY` supervisor structure, four
  attempts, zero recorded, no campaign stop). **This is not a production
  launch authorization.** No `PRODUCTION` record was minted; no external
  authority was simulated.

## 5. Execution environment and production authority binding (§ prelaunch 1)

`production_extended_binding()` (base boundary + fresh extraction interface +
debugger connection + the actual bound campaign observation configuration)
computed successfully for each arm:

| Arm | Extended binding SHA-256 |
|---|---|
| cpu-off | `e83945af2f8703d66c963b0792c01564d5f134b643477eb78dd6b57f6de88bf9` |
| cpu-on | `5bce4dcc0a6664425797aee0266f0bd9d374753f4e09406f80671dd521541034` |
| metal-off | `5b628ff158e0c3731e5134df1b9a9ea6ceffb12f6a94a81455bf916c2bc9d6ab` |
| metal-on | `1b2c459408d7bfc079118aa60dcc52fc0af24ec2ac0215dba055e5f2f1961f6d` |

These are the digests an independent external `PRODUCTION` authorization must
bind. Calling the accepted production entry with no external authority returns
`authority_verified=false`, `may_launch=false`, `process_created=false`,
`actual_colibri_model_launches=0` (fail-closed, reason: authorization record
unreadable). The approved engine identity is unreachable without such an
externally issued record. Effective configuration is not runtime evidence.

## 6. Fresh resource admission and competing workloads (§ prelaunch 1)

Read-only report `c/tests/e3b1c_prelaunch.py` (interactive: identify a
competing workload for manual review, refresh, cancel; never terminates
automatically). Initial snapshot:

- System-wide free memory **79%** (≥40% launch minimum).
- Swap used **467.81 MiB** (≤2600 MiB launch ceiling).
- Free disk **~128.4 GiB** (≥2 GiB minimum).
- Campaign admission: **REFUSED** — `unresolved concurrent model/serving
  activity`.
- Competing workloads explicitly inspected:
  - **Magnitude**: 4 processes — `magnitude-inference` (pid 44872, ~374 MB RSS),
    `magnitude-service` (pid 44865, ~295 MB), `magnitude serve` (pid 65433,
    ~117 MB), plus a launcher shell. `magnitude hardware` reports
    *Current model: None*, 8.9/16 GB used, Metal GPU acceleration in use.
  - **Ollama**: `ollama serve` (pid 98856, ~19 MB) — detected by the fail-closed
    admission probe.
  - **Bionic**, **llama-server**, **MLX**: none detected in this snapshot.
  - Other on-device inference helpers (Apple `TGOnDeviceInferenceProviderService`,
    `GenerativeExperiencesSafetyInferenceProvider`, `generativeexperiencesd`)
    present but not large-model serving.

### 6a. User-directed remediation and refreshed admission

The operator explicitly identified Ollama and directed a **full uninstall**.
With that explicit authorization (not an automatic termination), the running
`ollama serve` was stopped, the Homebrew formula `ollama` 0.40.2 was uninstalled,
`/Applications/Ollama.app`, `~/.ollama` (262 MB model data) and the Ollama
app-support directory were removed. Homebrew also autoremoved the then-unneeded
formulae `mlx` and `mlx-c` as a standard uninstall side effect. No other
application, service or repository file was touched.

**Refreshed read-only admission (required after any user action):**
free memory **80%**, swap **467.81 MiB**, free disk **~129.5 GiB**,
`concurrent_large_model_risk: false`, admission **OK** —
`launch thresholds satisfied`. Magnitude service processes remain active but
report *Current model: None* and are not classified as competing large-model
activity by the fail-closed gate; they were left untouched. An OK admission is
a resource fact only — it grants no launch authority.

## 7. Exact proposed campaign — NOT executed (§ objective)

Order, one attempt per arm, **four launches maximum, zero retries**, one large
model instance at a time:

| # | Arm | Compute | Observer | CCTV / CCTV_METAL |
|---|---|---|---|---|
| A | cpu-off | CPU_ONLY | OFF | absent / 0 |
| B | cpu-on | CPU_ONLY | ON | 1 / 0 |
| C | metal-off | METAL_REQUESTED | OFF | absent / 1 |
| D | metal-on | METAL_REQUESTED | ON | 1 / 1 |

Workload: Qwen3.6-35B-A3B UD-IQ2_XXS, one request, two generated tokens
maximum, context 64, one KV slot, six OpenMP workers, temperature 0, top-p 1,
accepted zero-copy host profile, no speculative decoding, no prompt cache,
BASELINE observer tier. Execution uses the accepted debugger-bound supervised
entry in order A→B→C→D with the accepted 120 s outer ceiling, 30 s graceful /
10 s forced owned-group cleanup, 64 MiB capture ceiling, 965-event bound,
16-command per-forward cap, two-forward limit, single producer, and unchanged
memory/swap/disk thresholds. Launch free memory ≥40%, swap ≤2600 MiB, disk
≥2 GiB; runtime stop <20% free memory and >2900 MiB swap. On any safety,
execution, correctness, evidence or cleanup failure: preserve negative evidence
and STOP; do not consume subsequent launches to retry or investigate.

## 8. Remaining budget and unresolved conditions

- Launch budget remaining: **4 of 4**; attempts recorded: 0; no campaign stop.
- Unresolved: explicit independent four-arm launch authorization NOT GRANTED;
  external `PRODUCTION` record binding the extended digest not supplied;
  Magnitude service processes remain active (current model None) but are not
  gating; per-arm isolated runtime state must be re-verified fresh at the
  supervised launch boundary.
- Separate readiness facts (no self-acceptance): identity and preparation READY;
  authority NOT GRANTED; fresh host admission OK after the user-directed Ollama
  uninstall (resource fact only); **actual model launches ZERO**.

**STOP before execution. Await explicit independent authorization of the
four-arm campaign. No optimization, calibration, E4, E5, C31 or HY integration.**

Evidence: `docs/experiments/evidence/C30E_E3B1C/` — `resource-report.json`,
`prelaunch-manifest.json`, `stop-record.json` (no raw prompts, generated text,
token IDs, credentials, absolute model paths or raw environments).
