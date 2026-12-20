# E3B1C-F02AR1 — Lifecycle Architecture Verification

**DOCUMENTATION-ONLY VERIFICATION. No lifecycle adapter is implemented. No
feasibility experiment, fixture, debugger session, process signal, privilege
change or model launch is executed by this assignment. This document does NOT
qualify the production process lifecycle and is NOT self-accepted. The F02A
architecture remains a candidate pending feasibility. STOP for independent
review.**

Assignment: `E3B1C-F02AR1` — Lifecycle Architecture Verification (close F01–F05,
propose a smaller feasibility sequence).
Authorized baseline: `35b3554d5f02881233416b3eb337355c8a8ebce7`.
Protected feature baseline: `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
Branch: `review/C30E-F01-ownership`.
Date (UTC): 2026-12-20.

---

## 0. Continuity and baseline verification (read-only)

Verified before any analysis, using only read-only git inspection and targeted
file reads (the whole repository and the handover history were **not** loaded):

| Fact | Value | Status |
|---|---|---|
| Registered review worktree | `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review` | present in `git worktree list` |
| Local HEAD | `35b3554d5f02881233416b3eb337355c8a8ebce7` | == authorized baseline |
| Local branch | `review/C30E-F01-ownership` | == assigned branch |
| Local upstream | none configured | matches F01R2/F02A record |
| Actual remote review ref | `fork` → `refs/heads/review/C30E-F01-ownership` = `35b3554d…` | == local HEAD |
| Protected local branch | `feature-C30E-CCTV` = `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5` | == protected baseline |
| Actual remote protected ref | `fork` → `refs/heads/feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Worktree cleanliness | `git status --porcelain=v2 --untracked-files=all` → empty; `git diff --stat` → empty | clean before modification |
| Recovery directory | `~/colibri-recovery/F01R2-recovery-20261220-164308` (mode 0700) | preserved, untouched |
| F01R2 / F01 evidence | `docs/experiments/evidence/C30E_E3B1C_F01R2/`, `…/C30E_E3B1C_F01/` + `SHA256SUMS` | preserved, untouched |

Focused records read for this verification (not the whole codebase):

- `docs/experiments/C30E_E3B1C_F02A_LIFECYCLE_ARCHITECTURE.md` (the candidate
  architecture under verification; 672 lines).
- `docs/experiments/C30E_E3B1C_F01R2_WORKING.md` (recovery + architectural
  blocker record).
- `docs/experiments/evidence/C30E_E3B1C_F01/live-topology-diagnostic.json`
  (committed F01 live-topology evidence).
- `docs/experiments/evidence/C30E_E3B1C_F01R2/identity-mechanism-investigation.json`
  (audit-token probe results, installed SDK header hashes, upstream source
  digests).

Relevant source sections inspected where necessary (bounded reads only):

- `c/tests/e3b0_campaign.py` — budget constants (`OUTER_SECONDS=120`,
  `GRACEFUL_SECONDS=30`, `FORCED_CLEANUP_SECONDS=10`, `SHUTDOWN_SECONDS=30`),
  `OwnedProcessTopology` (line 486), `creation_target` (line 722),
  `_group_members`/`_signal_group`/`_kill_process_group`/`stop_child_group`
  (numeric `os.killpg` path), and `stop_owned_topology` (single absolute
  aggregate cleanup budget, per-signal authority reconciliation,
  `bounded`-measured-not-asserted).
- `c/tests/e3b1c_f01r2_ownership.py` and `c/tests/e3b1c_f01r2_lifecycle_probe.c`
  (F01R2 ownership invariants and the bounded direct-child audit-token probe).
- Installed SDK headers are cited from the F01R2 evidence, not re-probed here.

No file outside the two authorized publication targets was modified.

---

## 1. Closure of the architectural findings

Each finding is reported individually as **resolved**, **unsupported** or
**pending feasibility**, with the reconciliation and the residual limitation.

### F01 — Historical topology authority — **RESOLVED (observations reconciled); authoritative birth ownership remains PENDING FEASIBILITY**

**The finding.** F02A (§0, line 41) states that no standalone `debugserver`
binary was discoverable by filesystem search and treats "whether the installed
debugger spawns a separate `debugserver` process … as exactly what F02B-2 must
establish empirically." The committed F01 live-topology evidence, however,
contains an **observed** `debugserver` process:

```
rows (live-topology-diagnostic.json, schema c30e.e3b1c-f01.live-topology-diagnostic/1):
  lldb           pid=43466  ppid=43449  pgid=43466
  qwen36_fixture pid=43469  ppid=43466  pgid=43469   (the inferior)
  debugserver    pid=43470  ppid=43466  pgid=43470
topology field: "supervisor -> lldb (registered PGID) -> debugserver (different PGID)
                 -> qwen-prefixed inferior (different PGID)"
```

**Reconciliation.** Three distinct facts must not be conflated:

1. **Existence (observed).** A process whose `comm` is `debugserver` (pid 43470)
   was present in the F01 `ps` observation. This is an accepted observation. It
   is **not** discarded, and it is **not** negated by the separate fact that a
   filesystem search could not locate a `debugserver` executable. "Could not find
   the binary on disk" and "the process did not run" are different claims; the
   process-table observation is direct evidence that a `debugserver`-named
   process ran. F02A's wording risks reading the filesystem-search failure as
   evidence against the process's existence; that reading is **unsupported**.

2. **Observed topology vs. narrative creator chain.** The recorded **PPIDs**
   and the **narrative creator-chain** disagree about the inferior's parent:
   - Recorded PPIDs (single `ps` snapshot): both `debugserver` (43470) and the
     inferior (43469) show `ppid=43466`, i.e. both are recorded as direct
     children of `lldb`.
   - Narrative (`topology` field and the F01 handover entry):
     `lldb -> debugserver -> inferior`, i.e. the inferior is described as a child
     of `debugserver`.

   A `ps` snapshot PPID is a **point-in-time parent link**, not an authoritative
   birth record. It can differ from the birth creator (reparenting after the
   original parent exits, sampling between otherwise-readable snapshots), and a
   single snapshot does not establish who `fork`/`exec`'d whom. In this snapshot
   `debugserver` is alive, so the inferior's recorded parent (`lldb`) is not a
   reparenting artifact of a dead `debugserver`; the snapshot simply does **not**
   show `debugserver` as the inferior's parent. The narrative chain is therefore
   a **hypothesis about birth ownership that this observation does not confirm**.

3. **PGID grouping vs. PPID parentage.** The three processes are each their own
   process-group leader (pid == pgid: 43466, 43469, 43470). The F01 defect was
   that the accepted classifier exempted only the **registered** group (lldb's
   PGID 43466), so the separately-grouped inferior (PGID 43469) was classified as
   competing. That is a grouping/authority defect; it is orthogonal to the
   PPID/creator-chain question above.

**Distinguishing observed topology from authoritative birth ownership.** The
observed topology (one snapshot: `lldb` recorded as parent of both `debugserver`
and the inferior; three distinct PGIDs) is accepted as observation. Authoritative
birth ownership (who actually created `debugserver` and the inferior, and whether
`debugserver` is a separate process or an embedded helper) is **not** established
by that snapshot and remains the open empirical question for F02B-2.

**Verdict.** F01 is **resolved** as a reconciliation: the observed `debugserver`
process is accepted; F02A's "not established" is correctly read narrowly as
"birth ownership and executable location not established," not "no such process";
the PPID-vs-narrative discrepancy is recorded rather than silently resolved. The
authoritative creator chain / birth ownership remains **pending feasibility**
(F02B-2). Residual limitation: a single historical snapshot cannot settle the
creator chain; only authoritative birth observation can.

### F02 — Identity across exec — **PENDING FEASIBILITY (exec-stability of pidversion / audit-token fields / task port); the affirmative §3.4 statement is UNSUPPORTED AS STATED**

**The finding.** F02A makes affirmative statements that identity survives `exec`:
§3.4 ("exec: PID/task/audit token survive exec (pidversion unchanged)") and §2.C
("The Mach task persists across `exec`; the task port remains valid"). These must
be verified against source and documented interfaces, and the five sub-claims
distinguished.

**Verification against source and documented interfaces.**

| Sub-claim | Status | Basis |
|---|---|---|
| **PID stability** across exec | **Resolved / solid** | Documented POSIX semantics: `exec` does not change the PID. No installed-host dependency. This is the only sub-claim that is established without a host experiment. |
| **PID-version stability** across exec | **Pending feasibility (hypothesis)** | `pidversion` is bumped on PID reuse after reap, not on `exec`, so it is *expected* to be exec-stable; but this is **not** verified on the installed host. The F01R2 probe did not test `exec` (see below). |
| **Audit-token field stability** (`pid+pidversion+asid`) across exec | **Pending feasibility (hypothesis)** | Token fields are *expected* to persist across `exec` (the process, and thus its audit session, is unchanged); **not** verified on the installed host. |
| **Task-port validity** across exec | **Pending feasibility (hypothesis)** | The Mach task and its send right are *expected* to persist, but `exec` reinitializes the task's address space/threads and dead-name (`MACH_PORT_DEAD`) handling is required; validity across `exec` is host/kernel-specific and **not** verified here. |
| **Installed-host behavior** (macOS 27.2.1 / arm64 / Apple `lldb-2103`) | **Unverified** | None of the four above is confirmed on the installed host. |

**Source check.** The F01R2 bounded probe
(`identity-mechanism-investigation.json → audit_token_probe.results`) records
only: `exact_token_terminated_own_child`, `wrong_pidversion_rejected`,
`wrong_token_errno=3`, `kqueue_exit_seen`, `direct_child_reaped`,
`external_process_signals=0`. There is **no** `exec`-stability result. A targeted
search of `c/tests/e3b1c_f01r2_ownership.py`,
`c/tests/e3b1c_f01r2_lifecycle_probe.c` and the F01R2 evidence found **no**
`exec`/`execve`/second-image stability test (the only "exec" hits are
`execute_synthetic_arm` / an "execution" failure-injection mode). F02A itself
concedes the gap in §2.B ("Exec-stability must be confirmed on the installed host
(F02B-1)") and proposes it as the F02B-1 hypothesis ("verify exec-stability by
having the stand-in `exec` a second image").

**Reconciliation.** F02A §2.B is appropriately hedged, but §3.4 and the §2.C
task-port row state exec-survival **affirmatively**. As written, §3.4 overstates
the evidence: it asserts as fact what F02A elsewhere (and this verification)
correctly classify as an unverified installed-host assumption. The affirmative
statements are therefore **unsupported as stated** and must be re-labelled as
feasibility hypotheses pending F02B-1. Only PID stability is established.

**Verdict.** F02 is **pending feasibility**: pidversion / audit-token-field /
task-port exec-stability on the installed host are hypotheses for F02B-1, and the
§3.4/§2.C affirmative phrasing is **unsupported as stated** and should be hedged
to match §2.B. This document does not convert any hypothesis into a qualified
fact.

### F03 — Termination gateway coverage — **RESOLVED (enforceable boundary defined; residual limitation stated honestly)**

**The finding.** F02A proposes one qualification gateway (§4.1). Explain how it
controls **our own** signal requests while accounting for termination operations
performed **internally by LLDB or debugserver**, given that a gateway in Python
cannot automatically enforce the internal behavior of an external executable.
Define the enforceable boundary and residual limitations honestly.

**The enforceable boundary.** The §4.1 gateway is a single chokepoint over every
real signal/creation call **in the supervisor/adapter code path** —
`os.kill`, `os.killpg`, `proc_signal_with_audittoken`, `task_terminate` and
process-creation. Because it is the only path in **our** code, it can
mechanically enforce, for **signals we initiate**:
- deny-by-default: a target absent from the birth-bound registry, or lacking a
  valid `BIRTH_BOUND` authority record, is refused before reaching the OS;
- one authority check per request, reconciled immediately before each signal
  (matching the committed `stop_owned_topology` per-signal reconciliation);
- cleanup iterating only registry entries, never a `ps` snapshot or numeric range.

**What the gateway cannot enforce.** `lldb` and `debugserver` are **external
executables**. They perform their own internal terminations outside our address
space — e.g. `SBProcess.Kill → Destroy → ProcessGDBRemote::DoDestroy →` remote
kill, with upstream `MachProcess::Kill` using `PT_KILL` and a **numeric kill
fallback on `EBUSY`** (F01R2 record, item 5), and `debugserver` killing or
releasing the inferior on detach/exit. A Python-side gateway has **no visibility
into, and no ability to intercept or gate,** those internal operations. It cannot
prevent the debugger from signalling a process we did not nominate, nor prevent a
numeric fallback inside the debugger from misdirecting.

**Residual limitations (stated honestly).**
- The gateway qualifies **our** signal requests only. It does **not** provide
  end-to-end termination safety for debugger-internal operations.
- Debugger-mediated control (mechanism D) is **bounded observation**, not gateway
  enforcement. F02B-3 may *observe* whether the installed Apple `SBProcess.Kill`
  is identity-safe on an owned inferior, but observation is not enforcement, and
  the numeric-fallback path is not removed by an LLDB API name (F01R2: "do not
  assume an LLDB API name removes its numeric fallback").
- Any claim that "the gateway makes termination identity-safe" is therefore
  **over-broad**; the correct claim is "the gateway makes *our* signalling
  identity-safe and structurally refuses invented identities; debugger-internal
  termination remains a separately-qualified, residual-risk component."

**Verdict.** F03 is **resolved** as an honest boundary definition: the
enforceable boundary is our-own-initiated signals; the residual limitation is
debugger/debugserver-internal termination, which the gateway cannot gate. The
architecture must not claim more than this boundary. No residual is hidden.

### F04 — Safe feasibility experiments — **RESOLVED (unsafe control removed; safety preconditions and autonomous bounded exit defined); mechanism implementation still pending**

**The finding.** Remove any proposed negative control requiring **real debugger
termination against a fabricated or unrelated process identity**; invented
identities must be tested exclusively through recording or denying stand-ins;
define a mechanism-enforced safety precondition before any live lifecycle
experiment is authorized; and provide autonomous bounded fixture exit behavior
even if ownership acquisition fails.

**Removal required — the one unsafe control.** F02B-3's negative control reads:
"a `Kill` against a non-target/fabricated process must not signal it; verify the
numeric-fallback path is not reachable for the owned inferior." The first clause
requires invoking the **real debugger's** termination against a
**non-target/fabricated** process and observing that no signal lands. Given the
documented numeric-kill fallback, that control could itself deliver a real signal
to an unrelated identity — exactly the F01R2 legacy-deviation class
(real `os.kill` for invented PIDs 6000/990001/990002 on an unsafe absence
assumption). **This control must be removed.** Invented identities are tested
**exclusively** through recording/denying stand-ins (the deterministic gateway
controls below), never through a real debugger termination against a fabricated
or unrelated target. The remaining F02B-3 question — whether the installed
`SBProcess.Kill` is identity-safe — is addressed by observation of the **owned**
inferior only, not by killing a fabricated process.

The other F02B negative controls are safe as framed and are retained: F02B-1
("a fabricated PID … is refused by the gateway"), F02B-2 ("a fabricated descendant
PID refused by the gateway"), F02B-4 ("cleanup must not target a reparented orphan
by numeric PID") and F02B-5 ("fabricated-PID attempt refused at the gateway") all
test **gateway refusal**, i.e. a denial is recorded and **no real signal reaches
the OS**. They are recording/denying stand-in tests, not real terminations.

**Mechanism-enforced safety precondition (before any live lifecycle experiment).**
A live experiment (F02B-1…4) is authorized only when **all** of the following are
mechanism-enforced, not conventional:
1. The §4.1 qualification gateway is installed and is the **only** signal/creation
   path, with a structural check that no direct `os.kill`/`killpg`/
   `proc_signal`/`task_terminate` remains in the supervisor/adapter path.
2. The deny-by-default birth-bound registry is the sole source of signalable
   targets; the fixture is created **through the controlled path** so its
   birth-bound identity is registered by the creation path, not asserted by the
   test ("independently established," §4.4).
3. Host-admission thresholds are unchanged and satisfied; an absolute deadline and
   an **independent** watchdog are armed before launch.
4. The deterministic gateway controls (Phase A below) have **passed**, retiring
   the invented-identity deviation class by mechanism.

**Autonomous bounded fixture exit (even if ownership acquisition fails).** The
fixture's safety must not depend on successful birth-bound acquisition. The
controlled-launch fixture therefore carries an **independent, self-contained
bounded exit** — a fixed in-fixture timeout / self-watchdog (and, where the
launcher holds it, a bounded launcher-side wait) that terminates the fixture on
its own within a bounded interval. If `acquire_birth_identity` returns `None`
(§3.1), the supervisor records the refusal and **never** falls back to a numeric
kill; the fixture still exits autonomously within its bound, so a failed
acquisition cannot leave a hung or unbounded survivor. This is a precondition,
verified before any live run.

**Verdict.** F04 is **resolved** as a correction to the proposed sequence: the
unsafe F02B-3 control is removed, invented identities are confined to
recording/denying stand-ins, the mechanism-enforced safety precondition is
defined, and autonomous bounded fixture exit is required. Implementation of the
gateway mechanism and execution of any live experiment remain **pending separate
authorization**; nothing here authorizes execution.

### F05 — Cleanup contract — **RESOLVED (reconciled; budgets preserved; missing evidence never becomes success)**

**The finding.** Reconcile F02A's cleanup and reaping requirements with the fact
that the supervisor is **not necessarily the parent** of every debugger-created
descendant, while preserving the existing 120-second execution ceiling,
30-second graceful cleanup allowance, 10-second forced cleanup allowance and the
single aggregate cleanup budget; do not conflate the execution deadline with the
cleanup deadline; and never silently convert missing exit or reaping evidence into
successful cleanup.

**Reconciliation — reaping vs. exit observation.** The supervisor is the parent
only of the **debugger** (its direct child). It is **not** the parent of
`debugserver` or the inferior (created by `lldb`/`debugserver`), and loses the
parent link entirely if the debugger exits (descendants reparent to launchd).
Therefore F02A's per-entity obligation "exited **+ reaped**" must be read per
entity class:
- **Direct child (debugger):** the supervisor can both observe exit
  (`waitpid`/kqueue) and **reap** it (`waitpid` collects status, releases the PID).
- **Descendants (`debugserver`, inferior, helpers):** the supervisor **cannot**
  `waitpid` them (not its children). "Reaped" is not available; the contract
  reduces to **authoritative exit observation** — kqueue `NOTE_EXIT` on an attached
  process, or the nonce-checked debugger exit report (§1.2 facts 6–7). A missing
  exit observation for a descendant is **not** reaping success; it is an
  observation gap.
- **Unbindable / reparented / unobserved descendant:** `ORPHANED_UNOBSERVED` →
  fail-closed refusal (§3.5/§3.6); qualification is **UNKNOWN**, never PASS, and
  never a numeric kill.

This matches the committed behavior: `stop_owned_topology` sets `ok=False` and
`survivors=None` (UNKNOWN, never empty) on authority loss or a discovery gap
(`e3b0_campaign.py` lines 1312–1323), and `stop_child_group` requires
`discovery_ok and not survivors and not _group_alive` for `ok=True`
(lines 1265–1269). **Missing exit/reaping evidence is therefore never converted
into cleanup success** — the invariant is preserved and must be preserved by the
adapter.

**Budgets — execution vs. cleanup, kept distinct.** The committed source already
separates the two deadlines, and the adapter must too:
- **Execution ceiling:** `OUTER_SECONDS = 120` bounds arm runtime;
  `stop_child_group` waits out the remaining arm runtime unless `immediate=True`.
- **Cleanup budget:** a **single aggregate** of `GRACEFUL_SECONDS (30) +
  FORCED_CLEANUP_SECONDS (10)` bounding the *complete* cleanup operation, with no
  per-process resets; `bounded` is **measured**, not asserted
  (`stop_owned_topology`: `budget = graceful + forced`, `deadline =
  cleanup_started + budget`, `bounded = cleanup_elapsed <= budget + 0.05`).

F02A §3.8 describes "one absolute **creation-anchored** deadline … covers the
entire termination + verification + reaping sequence." To avoid conflating the
execution deadline with the cleanup deadline, this is read as preserving the
**single-aggregate, no-per-process-reset** cleanup invariant, **distinct from the
120 s execution ceiling**. The working document notes that the committed source
anchors the aggregate cleanup budget at **cleanup initiation**
(`deadline = cleanup_started + budget`); the adapter must keep execution and
cleanup deadlines separate and must not let a cleanup reset extend the execution
ceiling, nor let the execution ceiling be mistaken for the cleanup budget.

**Verdict.** F05 is **resolved**: reaping is confined to direct children,
descendants require authoritative exit observation (an unobserved descendant is
UNKNOWN/fail-closed, never success), the 120/30/10 budgets and the single
aggregate cleanup budget are preserved, and the execution vs. cleanup deadline
distinction is explicit. No budget is changed by this assignment.

---

## 2. Proposed smaller feasibility sequence (NOT authorized to execute now)

The F02A matrix (F02B-1…5) is **not** repeated. The smaller sequence below starts
with deterministic, zero-real-process controls and then names the **minimum**
model-free experiment for the highest-priority unresolved lifecycle question. No
experiment is authorized to execute by this document.

**Highest-priority unresolved lifecycle question.** The crux already identified by
F02A (§6): *whether birth-bound identity can cover the actual debugger-created
descendants (`debugserver`/inferior) on the installed Apple host without
privilege/entitlement changes and without breaking accepted interfaces* — now
sharpened by F01 to its prerequisite: *authoritatively establish the creator chain
/ birth topology of the debugger-created descendants* (observed topology vs. birth
ownership, per F01 above).

### Phase A — Deterministic qualification-gateway controls (FIRST proposed experiment)

Model-free, deterministic, **zero real processes and zero real signals**. This is
the mechanism-enforced safety precondition required by F04 and the retirement of
the invented-identity deviation class by mechanism.

- **Hypothesis.** The §4 qualification gateway structurally refuses every
  invented / fabricated / unregistered / stale identity **before** any OS signal,
  admits only birth-bound registry entries, and no code path bypasses the gateway.
- **Required mechanism.** A deny-by-default birth-bound registry plus the single
  chokepoint gateway, exercised against **recording/denying stand-ins**: a fake
  signal sink that records every attempted request and denies it. No real
  `os.kill`/`killpg`/`proc_signal_with_audittoken`/`task_terminate` and no process
  spawn is permitted in this phase.
- **Exact safety prerequisites.** (a) Structural confirmation that the gateway is
  the only signal/creation path in the supervisor/adapter code; (b) every test
  target is a fabricated PID or a stand-in identity — never a live process; (c)
  the signal sink is a recording stub bound to **deny**; (d) no fixture/process is
  launched; (e) the suite runs model-free with no host-admission dependence.
- **Maximum executions.** A bounded set of deterministic control cases
  (proposed ≤ 8 refusal/admission cases). **Zero** fixture launches, **zero** real
  signals.
- **Expected observations.** Every fabricated/unregistered/stale target is refused
  at the gateway and recorded; **zero** real signals reach the OS; the only
  admissible target class is a controlled-path birth-bound registry entry.
- **Failure behavior.** Any bypass path, any real signal reaching the OS, or any
  admitted unregistered target ⇒ the qualification boundary is **not**
  mechanism-enforced ⇒ halt, record, and do **not** proceed to any live experiment.
- **Cleanup strategy.** None required (no real processes are created or signalled).
  If a stand-in were used it would be gateway-bound only; in Phase A no stand-in
  process is spawned.
- **Acceptance criteria.** The gateway denies all unregistered targets by default;
  no code path bypasses it; invented identities are tested exclusively through
  recording/denying stand-ins. Passing Phase A is the precondition for authorizing
  any live lifecycle experiment.

### Phase B — Minimum model-free experiment for the crux (SUBSEQUENT; gated on Phase A)

A single bounded, model-free experiment that addresses the crux's prerequisite
without repeating the F02B matrix.

- **Hypothesis.** On the installed host, a bounded model-free `lldb` session
  yields an **authoritative** record of the debugger-created topology (does a
  separate `debugserver` process appear; is the inferior a direct child of `lldb`
  or of `debugserver`; are there helpers; what `exec` transitions occur), and
  birth-bound identity acquisition for the observed descendants is either
  achievable through a candidate channel or demonstrably not — within the
  no-privilege-change and interface-preserving boundaries.
- **Required mechanism.** A bounded real `lldb` session launching a **harmless
  model-free stand-in inferior** (never the Colibri model); authoritative
  topology/birth observation; an attempt at birth-bound identity acquisition for
  each observed descendant through the candidate channels (§3.1 `B`/`C`). **No
  termination and no race matrix** in this experiment.
- **Exact safety prerequisites.** Phase A passed; §4 gateway installed as the only
  signal path; fixture created through the controlled path with independently
  established birth-bound registration; unchanged host-admission thresholds;
  absolute deadline + independent watchdog armed; **autonomous bounded fixture
  exit** installed so the stand-in exits on its own even if acquisition fails.
- **Maximum executions.** Proposed ≤ 2 bounded runs (one topology-discovery run,
  one acquisition-attempt run). Sequential, never concurrent.
- **Expected observations.** The authoritative creator chain (resolving the F01
  PPID-vs-narrative question with fresh, controlled evidence); whether descendant
  births can be authoritatively captured; whether birth-bound acquisition is
  achievable for `debugserver`/inferior without entitlements or interface changes.
- **Failure behavior.** If acquisition is not achievable within the boundaries,
  record the explicit architectural limitation and escalate to the §3.10 fallback
  decision — **decided by evidence, not by assertion**. Any unobserved/unbound
  descendant ⇒ fail-closed refusal, never a numeric kill.
- **Cleanup strategy.** Only gate-bound children are signalable; cleanup via the
  gateway under the single aggregate budget; the stand-in's autonomous bounded exit
  guarantees no unbounded survivor; unknown outcome ⇒ unqualified (never PASS).
- **Acceptance criteria.** An authoritative descendant topology is recorded, and a
  definite (positive or negative) feasibility result for descendant birth-bound
  acquisition is produced — or the experiment is refused and the limitation is
  documented. This is the minimum that addresses the crux; it is **not** the full
  F02B-2 race/termination matrix.

### Deferred (explicitly not part of the minimum sequence)

- **F02B-1** (direct-child birth-bound acquisition + `exec`-stability): partially
  covered by the F01R2 probe (acquisition + exact-token termination + wrong-pidversion
  `ESRCH` for a direct child); the residual `exec`-stability question (F02) is
  deferred and should be scoped separately if Phase B or the architecture requires
  it.
- **F02B-3** (installed-Apple `SBProcess.Kill` identity-safety): deferred; its
  unsafe fabricated-target negative control is removed (F04); any future scoping
  observes the **owned** inferior only.
- **F02B-4** (orphan/reparenting on debugger death): deferred; not required to
  establish the crux prerequisite.
- **F02B-5** (gateway structural refusal): subsumed by **Phase A** above.

---

## 3. Disposition and boundaries

**Disposition.** This is a **documentation-only verification**. It closes F01–F05
as reconciliations and corrections, proposes a smaller feasibility sequence, and
**does not** qualify the production lifecycle and **does not** self-accept the
F02A architecture. The architecture remains
`CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY`. Findings are reported
individually above as resolved / unsupported / pending feasibility. **STOP for
independent review.**

**Boundaries observed in this assignment.**

- Documentation only: no lifecycle adapter implemented; no implementation, test,
  historical contract or accepted evidence modified.
- No test execution; no fixture launch; no debugger session; no process
  signalling; no privilege/entitlement change; no actual Colibri model launch; no
  approved engine execution; no production authority issuance.
- No R3 recovery, migration or ledger modification — **R3 remains STOPPED (one
  attempt consumed, three remaining)**; no campaign regeneration; no
  launch-budget/campaign-budget change.
- No merge into `feature-C30E-CCTV`; no optimization, E4, E5 or C31.
- Protected feature HEAD `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5` and review
  baseline `35b3554d5f02881233416b3eb337355c8a8ebce7` preserved.
- Recovery directory and all F01/F01R2 qualification evidence preserved unchanged.
- Only the two authorized documentation files are modified by this assignment:
  `docs/experiments/C30E_E3B1C_F02AR1_WORKING.md` (new) and
  `docs/sessions/COLIBRI_SESSION_HANDOVER.md` (append).
