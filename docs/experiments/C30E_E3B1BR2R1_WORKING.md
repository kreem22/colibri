# C30E E3B1BR2R1 — Final Launch Binding Closure

**Status: IMPLEMENTED AND MODEL-FREE QUALIFIED; STOP FOR INDEPENDENT REVIEW. NO SELF-ACCEPTANCE.**

- Authorized baseline: `741e08abc03cfa417c24a628755ea353d35f6b23`.
- Implementation (tested) revision: `21aabc4e925d187ad24b6c6379581c4fb9667e6a`.
- Publication: the commit adding this record, the new evidence directory and
  the append-only handover section.
- **Actual Colibri model launches: ZERO.** No production process was created,
  no Metal dispatch, no service start/stop, no clock calibration, no
  optimization, no E4/E5/C31/HY, no E2 reopening, no CCTV infrastructure
  redesign, no self-acceptance.

## 1. Continuity

Before modification, local HEAD, the `fork/feature-C30E-CCTV` tracking ref and
the actual `git ls-remote fork refs/heads/feature-C30E-CCTV` all matched the
authorized baseline `741e08ab`. The session handover, the E3 runtime
qualification contract, the E3B1BR2 working record and the accepted evidence
were read. The independent review accepted the debugger transport, the
release-boundary extraction connection and the allocation reconciliation
correction within their model-free scope, and the committed evidence manifest
independently passed 15/15. The accepted E3B1BR2 interfaces, the accepted
supervisor lifecycle, the protocol driver, the LLDB extraction mechanism and
the E3B1BR1 reader architecture were NOT reopened or redesigned; no parallel
qualification framework was created.

## 2. F01 — effective production launch binding

Independent review confirmed the supervisor's actual child environment did not
contain SNAP, and `qwen36.c` explicitly exits with status 1 when SNAP is
absent. Closure (test-side only, on the accepted interfaces):

- **Boundary verification at the actual launch, not in the prepared plan.**
  `e3b1br2_observation_connection.production_launch_boundary_checker()`
  returns a callable that the accepted supervisor
  (`e3b0_campaign.execute_synthetic_arm`, additive optional
  `launch_boundary_check` parameter; default `None` preserves the accepted
  behavior) invokes immediately before reservation and process creation, with
  the actual command vector, the actual child environment, the actual
  reservation ledger path and the actual working directory. Every fact is
  re-read at the boundary:
  - the actual child environment equals the approved production environment —
    including SNAP derived from the verified model directory — once the
    additive transport keys are removed;
  - the supervisor's reservation ledger IS the production-authorized ledger
    (path identity, file digest) with ONE persistent campaign budget across
    all arms;
  - the actual debugger command file (re-hashed from disk, never trusted from
    the prepared plan alone), target executable, extraction layout and
    transport configuration equal the production-authorized bindings
    (`campaign_observation_binding()`);
  - working/runtime state is fresh.
- **Additive environment discipline.** `extra_environment` entries are
  additive transport/plumbing ONLY; a collision with the canonical compute,
  observer or workload environment is refused before any reservation or
  process creation. Arbitrary extra entries cannot override canonical
  settings.
- **Budget safety.** A refused boundary check returns BLOCKED before the
  attempt is reserved: no campaign budget is consumed for a refused binding.
- **Single digest.** `production_extended_binding()` (base boundary + fresh
  extraction + debugger connection + the ACTUAL campaign observation
  configuration) is the single digest an externally issued production
  authorization must bind; the production entry and the workflow guard compute
  it identically. A base-digest-only record is refused.
- The boundary attestation carries boolean facts only — no raw environment
  values, paths or counts ride through the attestation.

## 3. F02 — provenance authentication

Independent review supplied fabricated provenance with an arbitrary
64-character hexadecimal nonce and matching metadata; `verify_extraction_provenance`
accepted it without any key verification. Closure:

- Nonce derivation is owned by the fresh reader (the provenance schema owner):
  `c30e_cctv_fresh_reader.derive_provenance_nonce()` computes an HMAC-SHA256
  nonce over the canonical payload (purpose, campaign id, arm id, request id,
  resolved extraction directory) under the trusted campaign authority key.
  Preparation (`e3b1br2_observation_connection.make_provenance_nonce`) and
  verification share this ONE source.
- A nonce is authentic ONLY when it re-derives under the campaign authority
  key and is bound to the actual reserved attempt; format and
  self-consistent metadata confer no authenticity. The independent review's
  fabricated-provenance reproduction is refused, along with foreign-key
  nonces, malformed markers and missing keys.
- Genuine model-free fixture extraction is distinguished from production
  computational evidence: a synthetic workflow is never production-eligible
  merely because its debugger extraction is genuine
  (`production_marker_eligible` vs `synthetic_workflow_not_production_eligible`
  controls).

## 4. Qualification

From the isolated committed worktree at tested revision `21aabc4e` (every
suite exited 0; logs in the evidence directory):

| Suite | Result |
|---|---|
| E3B1BR2 connection controls (incl. 5 new R1 controls) | 17/17 |
| E3B1BR1 fresh reader | 11/11 |
| E3B0 campaign safety | 8/8 |
| E3B0R1 integrated | 11/11 |
| E3B0R2 focused | 17/17 |
| E3B1A adapter | 15/15 |
| E3B1AR1 integrated | 10/10 |
| M5BR2 protocol | 12/12 |
| E3A runtime readiness | 21/21 |
| E3B1B preflight | PASS |

The five new R1 controls (model-free stand-ins; zero launch budget consumed
beyond the authorized stand-in arms):

- `missing_model_environment_refused` — missing/substituted SNAP or working
  state refused; budget not consumed.
- `substituted_ledger_refused` — substituted reservation ledger refused; no
  budget consumed on either ledger.
- `substituted_target_configuration_refused` — substituted debugger target,
  workload or observer overrides refused; budget not consumed.
- `campaign_budget_persistence` — one persistent budget across arms; arm 1
  consumes exactly one attempt; stale-budget authorization refused.
- `fabricated_provenance_refused` — the independent review's fabricated
  provenance reproduction, foreign keys, malformed markers and missing keys
  all refused; genuine production markers eligible; synthetic workflows not
  production-eligible.

The authorized stand-in execution now additionally asserts the launch boundary
was verified at the ACTUAL supervised launch boundary, with all ten boundary
facts true (production environment match, SNAP from verified model directory,
reservation ledger equivalence, persistent campaign budget match, debugger
command file match, debugger target match, layout match, transport match,
working state match, runtime state fresh). The stand-in child is the
model-free fixture; approved-identity hashes are patched control values; no
Colibri model was launched.

## 5. Protected paths and accepted implementations

`protected-path-verification.json` (computed from the isolated committed tree
at the tested revision): all thirteen protected paths are byte-identical to
the authorized baseline. Six of seven accepted E3B1AR1 implementation hashes
match; `c/tests/e3b0_campaign.py` carries the documented additive extensions
(optional `extra_environment` since E3B1BR2; optional `launch_boundary_check`
and the extra-environment collision guard since E3B1BR2R1 — with the
parameters absent the accepted supervisor behavior is preserved, and the
accepted E3B0R1/E3B0R2/E3B1AR1/E3B1BR1 suites pass unchanged). No protected
production source, frozen validator, schema, recorder, capture adapter,
backend, kernel or historical evidence was modified.

## 6. Separate readiness and authority facts

Fresh host admission probe (read-only): REFUSED (fail-closed) — concurrent
model/serving activity detected; free memory ~20% (below the 40% launch
minimum), swap ~1134 MiB (within ceiling), free disk ~127.8 GiB. No
application or service was stopped; any closure requires explicit user
confirmation followed by fresh admission.

**Production launch authority NOT GRANTED. Actual Colibri launches: ZERO.
STOP for independent review. No self-acceptance. No model launches, service
termination, clock calibration, optimization, E4/E5/C31.**

Evidence: `docs/experiments/evidence/C30E_E3B1BR2R1/run-20261219T164022Z/`
with commands, all suite logs, suite summary, protected-path verification,
host admission probe and SHA256SUMS; every entry committed and independently
verifiable.