# C30E E3B1BR2 — Production Observation Connection

**Status: IMPLEMENTED AND MODEL-FREE QUALIFIED; STOP FOR INDEPENDENT REVIEW. NO SELF-ACCEPTANCE.**

- Authorized baseline: `e66ef687d590163d872691969e1155e09d28fe1d`.
- Implementation (tested) revision: `40a87d05b324fb9dea8b883926bfdc59d1ad5b8a`.
- Publication: the commit adding this record, the new evidence directory and
  the append-only handover section.
- **Actual Colibri model launches: ZERO.** No production process was created,
  no Metal dispatch, no service start/stop, no clock calibration, no
  optimization, no E4/E5/C31/HY, no E2 reopening, no CCTV infrastructure
  redesign, no self-acceptance.

## 1. Continuity

Before modification, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and
the actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched the
authorized baseline `e66ef687`. The session handover, the E3 runtime
qualification contract, the E3B1BR1 working record and the accepted evidence
were read. The accepted E3B1BR1 reader architecture, variable event-count
support, CPU/Metal profile separation, frozen validator preservation and
honest qualification limits were NOT reopened; no parallel qualification
framework was created.

## 2. F01 — actual production observation connection

New test-side module `c/tests/e3b1br2_observation_connection.py` completes one
coherent executable workflow on the accepted interfaces:

- **Transport (live pipes).** The accepted supervisor's child is the debugger
  invocation `lldb --batch --source <command-file>`; the command file binds the
  inferior stdio to three FIFO pipe endpoints (live kernel pipe buffers — no
  file content, real EOF/backpressure). The session opens the endpoints and
  drives the accepted protocol driver (`run_c30e_cctv_m5b.run_direct`,
  `attached_proc`) through a Popen-compatible pipe view: complete
  READY/STAT/ACCEPT/DATA/DONE handling with the accepted deadlines, bounded
  stderr collection and accounting interpretation. The prepared plan
  (`fresh_supervised_plan`, corrected in
  `e3b1br1_fresh_integration.py`) now describes this executable live-pipe
  connection instead of file redirection.
- **Preparation (before process creation).** Campaign preparation creates the
  attempt-isolated layout, the FIFO endpoints, the command file (bound by the
  campaign authorization's invocation fingerprint over file content) and
  compiles/records the layout tool facts. Per-attempt preparation (before
  spawn) creates the fresh observation root, the attempt-isolated extraction
  directory, `layout.json` (which the accepted `m5b_lldb.dump` requires and
  the old plan never generated), the records directory and the provenance
  record; the nonce-bound transport environment
  (`M5B_OUT`/`M5B_BOUNDARY`/`M5B_NONCE`/`M5B_RECORD_DIR`) rides an additive
  optional `extra_environment` parameter on `execute_synthetic_arm`
  (default `None` → accepted behavior byte-equivalent; the publication
  configuration allowlist remains the canonical arm environment).
- **Release-boundary extraction.** The accepted `m5b_lldb.py` dump at
  `c30e_cctv_capture_evidence_release` (one-shot, auto-continue) writes the
  sealed artifacts into the attempt extraction directory; the session verifies
  the artifacts, seals and binds them under attempt provenance.
- **Exit-status interpretation.** `lldb --batch` always exits 0; the
  inferior's true status comes from the debugger-recorded report
  (`SBProcess.GetExitStatus()`, nonce-checked; verified 7 for an inferior
  exiting 7). The supervisor's own returncode check covers debugger failure;
  the session's covers the inferior — the two are never conflated.
- **Cleanup.** The debugger is spawned `start_new_session`; the inferior joins
  its process group, so the accepted `stop_child_group` cleans up debugger and
  inferior together with verified group disappearance.
- **Enforcement.** Persistent reservation, campaign stop, unresolved-reservation
  blocking, fresh host admission, typed publication and the ledger budget are
  exactly the accepted supervisor's. There is no separate or unmonitored
  production launcher: the only spawn path is the accepted supervisor.
- **Authority.** The production entry
  (`production_observation_entry`) verifies an externally issued production
  authorization against the extended binding (boundary + fresh extraction +
  debugger connection interfaces) and fresh host admission, then executes the
  same supervised workflow — it is NOT an unconditional `may_launch=false`
  gate. Without authority/admission it refuses with the specific reason and
  creates no process. A structural guard additionally makes the approved
  engine identity unreachable without verified production authorization;
  model-free fixture children run under the SYNTHETIC_ONLY campaign authority.
  **Production launch authority is NOT GRANTED by this work.**

### Empirical debugger facts (model-free probes; full record in evidence)

1. Inherited stdio under `lldb --batch` corrupts the protocol (terminal-like
   ONLCR `\n`→`\r\n`, no stdin relay) — unusable with the strict driver.
2. `/dev/fd/N` redirection is refused by lldb (Permission denied).
3. FIFO redirection delivers exact bytes and live pipe semantics; macOS
   `O_RDWR` FIFO opens succeed immediately.
4. **A FIFO read EOFs while no writer has opened it yet.** The first empty
   stderr read therefore looked like completion and released the only read
   endpoint before the debugger launched the inferior; the inferior's
   file-action open then blocked inside `posix_spawn`, stalling the spawn and
   process enumeration. Completion is now gated on the nonce-checked debugger
   exit record, and endpoints persist until then. (A stuck-spawn group can
   also block `killpg`; unverified cleanup remains recovery-required.)
5. `lldb --batch` exit code is always 0; `GetExitStatus()` after batch launch
   returns the true inferior status.
6. The accepted one-shot dump callback auto-continues the inferior.

### Timing comparisons under debugger observation

Debugger observation perturbs wall-clock timing of the observed arm. Valid
under the debugger-bound connection: within-path protocol counts/byte facts,
event/allocation/settlement facts, accounting presence. **Not** valid:
ON-vs-OFF wall-clock latency differences while the debugger is unmatched —
that is debugger overhead, never camera overhead. Every debugger-observed
result carries `debugger_observed=true` and the explicit timing-validity note.

## 3. F02 — fresh evidence provenance

The fresh reader now refuses any production binding without attempt
provenance:

- Preparation writes a provenance record binding the attempt identity to the
  attempt-isolated extraction directory (device/inode) and to an HMAC nonce
  under the campaign key, and binds the nonce into the release-boundary
  string via `M5B_BOUNDARY`, which the accepted dump copies verbatim into
  `metadata.json["boundary"]`.
- Sealing is single-use per attempt: the sealed manifest digest and attempt
  identity are recorded in the provenance record. The F02 reproduction (the
  same directory sealed under two distinct attempt identities) is refused:
  the second seal and the second binding both fail closed.
- Stale, historical, synthetic and cross-attempt footage is refused (foreign
  or missing nonce, directory identity mismatch, role separation, unsealed
  provenance).
- Legitimate bounded synthetic controls remain qualifyable only under the
  explicit `FIXTURE_CONTROL` authority and are labelled
  `production_eligible=false`; the accepted E3B1BR1 controls were updated only
  for this interface and keep their semantics (11/11).

## 4. F03 — allocation reconciliation

The fresh reader now enforces the source-defined component limits
(`c30e_cctv_capture.c` citations in-code):

- `recorder_allocated_bytes <= recorder_allocation_limit` (the F03
  reproduction `limit + 1` is refused), limit positive, limit within the
  aggregate;
- `sink_allocation_bytes` a whole multiple of the 512-byte event record
  (aggregate-compensated controls prove the check itself fires);
- `evidence_allocation_bytes == layout.evidence_size`;
- aggregate sum reconciliation and the single 64 MiB ceiling preserved.

Positive (accepted scale), boundary (allocated == limit; aggregate exactly at
64 MiB) and negative (limit+1, zero limit, sink multiple, evidence/layout,
ceiling) controls are included.

## 5. Qualification

All suites ran from the isolated committed worktree at the tested revision
(`commands.txt`); every suite exited 0:

| Suite | Result |
|---|---|
| E3A readiness | 21/21 |
| M5BR2 protocol | 12/12 |
| E3B0 safety | 8/8 |
| E3B0R1 integrated | 11/11 |
| E3B0R2 focused | 17/17 |
| E3B1A focused | 15/15 |
| E3B1AR1 integrated | 10/10 |
| E3B1BR1 fresh controls | 11/11 |
| E3B1B preflight controls | PASS |
| E3B1BR2 connection controls (new) | 12/12 |

The 12 new controls exercise the ACTUAL model-free observation workflow: real
LLDB extraction at the genuine release boundary of a fixture linking the
genuine recorder/capture sources (production gating only); success
(CPU-ON, Metal-ON with observed-not-prescribed GPU counts, observer-OFF),
extraction failure with persistent campaign stop and refused second arm,
protocol failure, inferior nonzero exit (debugger-recorded status 7 while the
debugger RC stayed 0), owned cleanup of the hung case, provenance refusal
controls, F03 allocation controls, authority refusal (missing/mismatched/
admission), the structural engine-identity guard, and the authorized
stand-in execution proving the entry is executable (model-free stand-in under
patched identities — never a model).

Protected paths are byte-identical to the authorized baseline and the six
untouched accepted E3B1AR1 implementation files match their recorded hashes;
`c/tests/e3b0_campaign.py` carries the documented additive extension
(`protected-path-verification.json`). Changed scope: four additive/updated
test-side tooling paths, three new test-side paths, this record, the new
evidence directory and an append-only handover section.

Preserved: four-arm campaign and launch budget, 965-event capture plan,
16-command cap per eligible forward, two-forward limit, single producer,
single 64 MiB ceiling, INDETERMINATE where expectations are unavailable,
UNKNOWN critical-path/recoverable-time eligibility, deferred mandatory A04,
frozen validator, schema, recorder, capture adapters, backend, kernels,
production sources and historical evidence.

## 6. Separate readiness and authority facts

- **Executable observation connection readiness:** READY for independent
  review (12/12 model-free controls from the isolated tree; real
  debugger/extraction route qualified).
- **Fresh extraction qualification:** QUALIFIED model-free — genuine
  LLDB extraction at the genuine release boundary bound under attempt
  provenance with honest INDETERMINATE classification; end-to-end production
  qualification still requires an authorized launch.
- **Fresh host admission:** REFUSED (fail-closed) at the publication probe —
  competing `ollama`/`bionic` activity detected (read-only inspection;
  nothing terminated). Memory free ~57%, swap ~1339 MiB, free disk ~127.7 GiB.
- **Production authority:** NOT GRANTED.
- **Actual model launches consumed:** ZERO.
- **Remaining blockers:** independent review/acceptance; explicit external
  production launch authorization; fresh host admission after competing
  activity is resolved by the user; launch-time re-binding of the isolated
  executable/backend object and per-arm isolated runtime state.

Evidence: `docs/experiments/evidence/C30E_E3B1BR2/run-20261219T140937Z/`
(SHA256SUMS; every entry committed and independently verifiable).

**STOP for independent review. No self-acceptance. Do not launch Colibri or
start the four-arm campaign. Actual Colibri launches: ZERO.**