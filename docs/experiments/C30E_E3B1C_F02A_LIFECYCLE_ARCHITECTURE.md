# E3B1C-F02A — Birth-Bound Process Lifecycle Architecture

**ARCHITECTURE ONLY. No lifecycle adapter is implemented. No fixture, model,
engine, debugger session or process termination is executed. This document does
NOT qualify the production process lifecycle and is NOT self-accepted.**

Assignment: `E3B1C-F02A` — Birth-Bound Process Lifecycle Architecture.
Authorized review baseline: `67a02a43a124bad246eccf762aff927809faf407`.
Protected feature baseline: `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
Branch: `review/C30E-F01-ownership`.
Date (UTC): 2026-12-20.

---

## 0. Continuity and baseline verification (read-only)

Verified before any analysis, using only read-only git inspection:

| Fact | Value | Status |
|---|---|---|
| Registered review worktree | `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review` | present in `git worktree list` |
| Local HEAD | `67a02a43a124bad246eccf762aff927809faf407` | == authorized review baseline |
| Local upstream | none configured | matches F01R2 record ("No configured upstream") |
| Actual remote review ref | `fork` → `refs/heads/review/C30E-F01-ownership` = `67a02a43…` | == local HEAD |
| Protected local branch | `feature-C30E-CCTV` = `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5` | == protected baseline |
| Actual remote protected ref | `fork` → `refs/heads/feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Worktree cleanliness | `git status --porcelain=v2 --untracked-files=all` → empty | clean before modification |
| Recovery directory | `~/colibri-recovery/F01R2-recovery-20261220-164308` (mode 0700) | preserved, untouched |
| F01R2 evidence | `docs/experiments/evidence/C30E_E3B1C_F01R2/` + `SHA256SUMS` | preserved, untouched |

Host facts (read from the F01R2 record and the installed SDK headers; no
debugger session was started for this document):

- OS macOS 27.2.1 (26B131), arm64. LLDB `lldb-2103.0.34.407`
  (`/Library/Developer/CommandLineTools/usr/bin/lldb`, Apple).
- Installed SDK declares `proc_signal_with_audittoken`,
  `proc_terminate_with_audittoken`, `proc_signal_delegate`,
  `proc_terminate_delegate`, `proc_pidpath_audittoken` (`libproc.h`);
  `task_for_pid` (`mach/mach_traps.h`), `task_terminate` (`mach/task.h`),
  `TASK_ACCESS_PORT` (`mach/task_special_ports.h`).
- No standalone `debugserver` binary was discoverable under the Command Line
  Tools or Xcode trees within the searched depth. **This is an unresolved
  fact, not an assumption:** whether the installed debugger spawns a separate
  `debugserver` process, an embedded helper, or launches the inferior directly
  is exactly what F02B-2 must establish empirically. No debugger session was
  started here to resolve it (prohibited by this assignment's boundaries).

Documents read for continuity (not the whole codebase): the relevant
`COLIBRI_SESSION_HANDOVER.md` entries (E3B1C, F01, F01R1, F01R2),
`C30E_E3B1C_F01R2_WORKING.md`, `identity-mechanism-investigation.json`,
`e3b1c_f01r2_lifecycle_probe.c`, the ownership/supervisor boundary of
`e3b0_campaign.py` (`OwnedProcessTopology`, `execute_synthetic_arm`,
`launch_boundary_check`, `stop_child_group`, `_kill_process_group`), and the
debugger-integration boundary of `e3b1br2_observation_connection.py`
(`DebuggerBoundInferior`, `debugger_observation_session_factory`, the lldb
command file and `m5b_lldb.py` extraction). The recovery directory and all
qualification evidence are preserved unchanged.

---

## 1. The required authority (lifecycle contract)

### 1.1 The process tree under one supervised launch

The accepted production path is a chain the supervisor does **not** directly
create beyond its first link:

```
supervisor (execute_synthetic_arm)
   │  subprocess.Popen(lldb --batch, start_new_session=True)
   ▼
debugger / lldb  ──────────────── direct child; own session+PGID
   │  process launch  (command file)
   ▼
debugserver (IF the installed debugger spawns one — UNRESOLVED, F02B-2)
   │
   ▼
inferior (the target executable)  ── extraction runs here via m5b_lldb.py
   │
   ▼
(any additional helper/descendant the inferior or debugserver spawns)
```

Every entity in this tree that the campaign is responsible for must be covered
by one lifecycle contract. "Any additional supported descendants" means: any
process whose birth is observed to descend, transitively, from a supported
entity. Descendants whose birth cannot be authoritatively observed are **not**
silently dropped — they trigger the fail-closed path of §4.6.

### 1.2 Eight distinct facts (these are NOT one another)

The central defect of the current architecture is that these eight facts are
conflated into a single `ps`-derived "ownership" judgment. They must be
separated, and each must have an independent authoritative source:

| # | Fact | Authoritative source | What it is NOT |
|---|---|---|---|
| 1 | **Discovery** | an observation that a process exists | proof of identity or ownership |
| 2 | **Identity** | a kernel-verified, race-free instance identity bound at creation (audit token `pid+pidversion+asid`, or a retained Mach task-port right) | a name, PID, PGID, ancestor link or timestamp |
| 3 | **Ownership** | an authoritative creation-time record that this supervisor/adapter created or is responsible for the entity | a later-inferred PPID match |
| 4 | **Classification exemption** | a bookkeeping decision that the entity is campaign-scoped for accounting/CCTV | any termination right |
| 5 | **Permission to terminate** | a bound identity object + a signal-time authority check, exercised through the qualification gateway (§5) | a numeric `kill(pid)`/`killpg(pgid)` |
| 6 | **Exit observation** | an authoritative exit signal (kqueue `NOTE_EXIT`, `waitpid` status, or the nonce-checked debugger exit report) | a missing `ps` row |
| 7 | **Reaping** | parent `waitpid` collecting the status (avoids zombie; releases PID) | exit observation |
| 8 | **Cleanup qualification** | evidence-backed determination that every owned entity exited + was reaped + the budget was respected | "no survivors seen in one snapshot" |

**Governing principle (non-negotiable):** a process name, PID, PGID, ancestral
relationship or timestamp **alone** must never grant termination authority.
Identity must be established **at creation** or through an authoritative
controlled-launch mechanism — never reconstructed retrospectively from `ps`.
The current `OwnedProcessTopology` correctly refuses to re-enrol a reused PID
and refuses fallback signalling (`creation_target` returns `[]`), but its
identity is a seconds-resolution `ps lstart` marker and its termination path is
a numeric `os.killpg`. Those two properties are precisely what blocks it.

### 1.3 Per-entity contract obligations

For each supported entity the architecture must be able to answer, with
independent evidence: *who created it* (ownership), *what its race-free
identity is* (identity), *may I signal exactly that identity* (permission),
*did it exit* (exit observation), *has it been reaped* (reaping), and *is
cleanup complete and safe* (qualification). Discovery and classification
exemption feed accounting only; they never substitute for the others.

---

## 2. Candidate mechanism evaluation (A–E)

Evaluated against the installed SDK/interfaces and the F01R2 evidence. Each
row answers the ten required dimensions. "Probe" = the F01R2 bounded
model-free direct-child audit-token probe.

### A. Direct-child lifecycle and controlled reaping

| Dimension | Assessment |
|---|---|
| Identity obtained | PID from `fork`/`posix_spawn`; kernel reserves the PID until reaped, so an **unreaped** direct child's PID is stable. PID alone is not race-free identity (reuse after reap). |
| Who establishes ownership | The supervisor, by the `fork`/`posix_spawn` parent relationship — authoritative by construction for the debugger only. |
| Valid across exec | PID survives `exec` (exec does not change PID). |
| Helper/inferior creation observed | **No.** The debugger creates them, not the supervisor; `NOTE_TRACK`/`NOTE_CHILD` unsupported since 10.5, so no authoritative birth observation. |
| Reparenting | When the debugger exits, its children reparent to launchd; the supervisor loses the parent link and direct-child reaping cannot reach them. |
| Termination authority / race | `kill(pid)` on an unreaped direct child is relatively safe (PID reserved) but still a numeric kill with a check-to-signal window; covers only the debugger. |
| Debugger disconnect/crash | Inferior orphaned; A provides **no** authority over it. |
| Privileges / dependencies | None beyond normal (signal own children); portable POSIX. |
| CCTV extraction boundary | Extraction runs inside the debugger; A neither interferes nor covers the inferior. |
| Resources / portability | Minimal; portable. |

**Verdict:** necessary foundation (controlled reaping of the debugger),
**insufficient** — it does not reach the debugger-created descendants that are
the actual lifecycle-authority problem.

### B. Birth-bound audit-token acquisition and `proc_signal_with_audittoken`

| Dimension | Assessment |
|---|---|
| Identity obtained | `audit_token_t` (`pid+pidversion+asid`) bound at creation. F01R2 probe: a child self-obtains its task audit token (`task_info(TASK_AUDIT_TOKEN)`) and transfers it over a creation pipe to the parent. |
| Who establishes ownership | The creator that receives the token over an authenticated channel (the creation pipe) holds birth-bound proof. **Requires the created process to cooperate or a creator-controlled acquisition path.** |
| Valid across exec | **Yes** — `pid`/`pidversion` survive `exec`; the token is exec-stable (unlike name/timestamp). Exec-stability must be confirmed on the installed host (F02B-1). |
| Helper/inferior creation observed | **The gap.** The debugserver/inferior are created by lldb/debugserver, not the supervisor; there is no existing channel for an inferior to hand its audit token to the supervisor. Closing it needs a controlled launch topology (E) or debugger-side cooperation. |
| Reparenting | **Immune** — the token is independent of parentage; even after reparenting to launchd the token holder can still signal. Major advantage over parent-based ownership. |
| Termination authority / race | `proc_signal_with_audittoken` resolves token → pidversion check → holds a reference while signalling → race-free at kernel level; returns the **errno value** (not −1). Probe proved exact-token termination + wrong-pidversion `ESRCH` for a direct child. |
| Debugger disconnect/crash | If the supervisor holds the token, it can terminate an orphaned inferior after the debugger dies — **but only if the token was acquired at birth.** |
| Privileges / dependencies | macOS-only (libproc/Mach). Same-uid signalling proven for own child; cross-uid/system targets and descendant-token acquisition are unproven (F02B). |
| CCTV extraction boundary | Audit tokens are sensitive material; F01R2 publishes **no** token values. The token channel must never leak into extraction or published evidence. |
| Resources / portability | macOS/arm64-specific; needs a token acquisition channel. |

**Verdict:** the strongest identity+termination primitive, **positive bounded
evidence for direct children only**. The assignment is explicit that this probe
is *not* proof of complete debugger-descendant ownership. The open problem is
birth-bound token acquisition for the descendants.

### C. Retained Mach task/process control rights (`task_for_pid`, task ports)

| Dimension | Assessment |
|---|---|
| Identity obtained | `task_for_pid` returns a send right to the target task port — a Mach capability bound to the task instance; retaining it = retaining control. |
| Who establishes ownership | Whoever successfully calls `task_for_pid` and retains the send right. |
| Valid across exec | The Mach task persists across `exec`; the task port remains valid (dead-name handling still required). |
| Helper/inferior creation observed | `task_for_pid` can target any pid, but **only with permission**. For an inferior created by debugserver, the supervisor calling `task_for_pid(inferior)` needs the debugger entitlement or root. |
| Reparenting | Immune — holding the task port survives reparenting. |
| Termination authority / race | `task_terminate(port)` / holding the port gives race-free control via the Mach capability; dead-name (`MACH_PORT_DEAD`) handling required. |
| Debugger disconnect/crash | A retained task port survives the debugger's death. |
| Privileges / dependencies | **Critical constraint:** `task_for_pid` on non-children/protected processes requires the `com.apple.security.cs.debugger` entitlement or root. The assignment forbids privilege/entitlement changes, and F01R2 records that no task-port escalation was attempted. |
| CCTV extraction boundary | Task ports are Mach capabilities; they do not directly disturb extraction, but retaining many ports has resource cost. |
| Resources / portability | macOS/Mach-only; entitlement-gated for the full tree; dead-name complexity. |

**Verdict:** powerful in principle but **entitlement-gated**. Within the
"no privilege/entitlement change" boundary, C is realistically viable only for
processes the supervisor may legitimately `task_for_pid` (likely its own direct
children, if at all). Viability for the full tree is unproven and probably
blocked by the entitlement boundary; F02B-1 establishes what is achievable
without entitlements.

### D. Debugger-mediated lifecycle control through the existing LLDB connection

| Dimension | Assessment |
|---|---|
| Identity obtained | The debugger knows the inferior pid (`SBProcess.GetProcessID()`); the debug session mediates the inferior's lifecycle. |
| Who establishes ownership | The debugger "owns" the inferior through the session; the supervisor owns the debugger. |
| Valid across exec | lldb tracks inferior `exec`. |
| Helper/inferior creation observed | The debugger observes the inferior it launched; the debugserver (if separate) and helper **escapes** are not necessarily covered (F01R2: "helper/inferior escape after debugger failure" uncovered). |
| Reparenting | If the debugger crashes the inferior may be orphaned (or killed on detach, configuration-dependent); the debugger's authority ends with the debugger. |
| Termination authority / race | `SBProcess.Kill()` → `Destroy` → remote kill. F01R2 smoke passed (stopped own inferior, `eStateExited`). **But** upstream `MachProcess::Kill` uses `PT_KILL` with a **numeric kill fallback** on `EBUSY` — not a race proof, and the installed Apple debugserver is not claimed byte-identical to upstream. The assignment warns: do not assume an LLDB API name removes its numeric fallback. |
| Debugger disconnect/crash | If lldb crashes, D's authority vanishes — the inferior is orphaned. **D cannot clean up after its own failure.** |
| Privileges / dependencies | Reuses the debugger's existing access; no new privileges. |
| CCTV extraction boundary | Reuses the existing LLDB connection (command file, `m5b_lldb.py`); low interference. The nonce-checked exit report is separate from termination. |
| Resources / portability | Reuses the existing debugger; macOS/lldb-specific. |

**Verdict:** useful for the inferior **while the debugger is healthy**, but
**insufficient alone**: it does not prove identity-safe termination, does not
cover the debugserver or escapes, and fails exactly when the debugger crashes
(the failure mode that needs cleanup). D is a component, not a solution.

### E. Constrained launch topology / dedicated lifecycle adapter (synthesis)

A dedicated **lifecycle adapter** that combines the appropriate mechanisms
under one authority model:

- **Birth-bound identity at creation** for every supported entity (audit token
  or task-port right), acquired through a creator-controlled channel (B, or C
  where entitlement-free).
- **Retained direct-child reaping** authority for the debugger (A).
- **Audit-token / task-right signalling** as the race-free termination
  primitive (B/C), exercised only through the qualification gateway (§5).
- **Debugger-mediated control** for the inferior while healthy (D), reused as a
  component, never trusted to remove its numeric fallback.
- **Fail-closed refusal** for unobserved/unbound descendants (§4.6).

The adapter is **not** a second launcher and **not** a new campaign framework:
it is a lifecycle-authority layer invoked at the *existing* supervisor and
debugger boundaries, preserving the accepted recorder, validator, extractor,
protocol and production interfaces.

**The central architectural tension (must be surfaced, not glossed):** making
the supervisor the birth-bound creator of the *inferior* would require
spawn+attach instead of the accepted `process launch`, which breaks the FIFO
stdio/extraction interface the production path depends on. Within the
boundaries (no second launcher, preserve production interfaces, no privilege
changes), the inferior's birth-bound identity therefore **cannot be assumed**;
it is the core feasibility question F02B-2 must resolve.

**Verdict:** the only candidate that can satisfy the full contract, but its
feasibility for the debugger-created descendants is **unproven**. This is the
preferred architecture *candidate*, pending F02B.

### 2.1 Coverage summary

| Mechanism | Debugger | Debugserver (if any) | Inferior | Orphans after debugger death | Race-free termination | Entitlement-free |
|---|---|---|---|---|---|---|
| A direct-child | ✅ | ❌ | ❌ | ❌ | partial | ✅ |
| B audit-token | ✅ (probe) | ❓ birth-bound gap | ❓ birth-bound gap | ✅ if token held | ✅ (probe, direct child) | ✅ same-uid (probe) |
| C task rights | ❓ | ❓ | ❌ (entitlement) | ✅ if port held | ✅ | ❌ for tree |
| D debugger-mediated | n/a | ❌ | ✅ while healthy | ❌ | ❓ numeric fallback | ✅ |
| E adapter (A+B+D) | ✅ | ❓ **F02B-2** | ❓ **F02B-2** | ✅ if bound | ✅ if bound | ❓ **F02B-1/2** |

---

## 3. Proposed smallest sufficient architecture

### 3.1 Preferred: a birth-bound lifecycle adapter (candidate E)

One constrained adapter, layered on the existing boundaries, that owns identity
binding, the authority registry, the qualification gateway and the lifecycle
state machine. It introduces no new launcher, no new campaign framework, and no
new production interface.

**Ownership acquisition sequence (pseudocode):**

```text
launch_supervised(command):
    proc = posix_spawn(command, start_new_session=True)   # direct child; PID reserved until reaped
    registry.record_birth(proc.pid, creator=supervisor, at=monotonic())
    identity = acquire_birth_identity(proc)               # B (audit-token channel) or C (task port, entitlement-free only)
    if identity is None:
        gateway.refuse("birth-bound identity acquisition failed")   # NEVER fall back to ps reconstruction
        return REFUSED
    registry.bind(proc.pid, identity, authority=BIRTH_BOUND)
    arm_exit_observation(proc.pid)                        # kqueue NOTE_EXIT | waitpid (direct children)
    return proc, identity

acquire_birth_identity(proc):
    # Preferred order; each step is entitlement-free by requirement.
    tok = obtain_audit_token_via_creation_channel(proc)   # B; requires a creator-controlled channel
    if tok valid: return AUDIT_TOKEN(tok)
    task = task_for_pid(proc.pid)                         # C; only where permitted without entitlements (F02B-1)
    if task valid: return TASK_PORT(task)
    return None

terminate(entity):                                        # the ONLY path to a real signal
    rec = registry.lookup(entity)
    if rec is None or rec.authority != BIRTH_BOUND:
        gateway.refuse("no birth-bound termination authority")   # chokepoint; invented PIDs die here
    gateway.signal(rec.identity, SIGTERM)                 # proc_signal_with_audittoken / task_terminate
    await EXIT_OBSERVED within the remaining absolute budget
    reap(entity)                                          # waitpid for direct children; debugger report for descendants
    qualify_cleanup(entity)                               # CLEANED only if exited+reaped+within budget; else UNKNOWN/FAILED
```

**Lifecycle state machine (per entity):**

```text
 UNBORN ─spawn─▶ BORN_UNBOUND ─birth-bound acquire─▶ BOUND ─classify─▶ CLASSIFIED/RUNNING
                     │                                     │
              acquire fails within               gateway.signal(bound identity)
              birth window → REFUSED              ▼
                                        TERMINATION_REQUESTED
                                                 │
                              EXIT_OBSERVED ─reap─▶ REAPED ─budget ok─▶ CLEANED
                                                 │
                                          budget/verify fail → UNKNOWN/FAILED

 debugger death ─▶ descendants:
     bound at birth      → supervisor retains termination authority (token/port independent of parentage) → TERMINATION_REQUESTED
     NOT bound at birth  → ORPHANED_UNOBSERVED → fail-closed REFUSED (never numeric kill); qualification UNKNOWN
 any observation gap/ambiguity → sticky (F01R2 invariant): never clears; cleanup refused
```

### 3.2 Authority boundaries

- **Supervisor** owns the debugger (direct child): birth-bound identity +
  retained reaping.
- **Debugger** owns the inferior while healthy: mediated control (D) reused as a
  component; the supervisor's authority over the inferior derives from (a) the
  inferior's birth-bound identity **if** acquired, else (b) debugger-mediated
  Kill **while the debugger is healthy**.
- **Debugserver** (if a separate process exists): the hardest entity. If it
  cannot be birth-bound within the boundaries, its termination authority is
  limited and must be **refused**, not guessed.
- **Classification exemption** (CCTV/resource accounting) never grants
  termination authority.
- A name/PID/PGID/ancestor/timestamp never grants termination authority.

### 3.3 Supervisor / debugger / adapter interfaces

- **Supervisor** (`execute_synthetic_arm`): spawns the debugger, retains
  direct-child reaping, hosts the registry + gateway. The existing additive
  `launch_boundary_check` boundary remains the single verification point; the
  adapter hooks at the same boundary, additively.
- **Debugger** (lldb command file + `m5b_lldb.py`): runs the accepted protocol,
  performs release-boundary extraction, records the nonce-checked
  `inferior-exit.json`. The adapter may add an identity-transfer hook **only if
  it does not alter the accepted extraction/protocol semantics** (F02B-3/4);
  inferior exit status continues to come from the nonce-checked debugger report,
  never from `lldb --batch`'s always-0 RC.
- **Adapter**: the new constrained component — birth-bound identity acquisition
  + registry + gateway + state machine. It is **not** a second launcher; it does
  not replace the supervisor's spawn or the campaign framework.

### 3.4 Identity replacement and exec

- **exec:** PID/task/audit token survive exec (pidversion unchanged). The
  adapter records the exec event and re-validates the identity still matches.
- **Identity replacement (PID reuse):** the pidversion/audit token detects it —
  a stale token returns `ESRCH`. The adapter never re-registers a reused PID as
  the same entity (preserves F01R2's F04 invariant: a reused PID cannot silently
  re-enrol).

### 3.5 Unobserved descendants

A descendant whose birth was not authoritatively observed →
`ORPHANED_UNOBSERVED` → fail-closed refusal. Cleanup never targets it by
numeric PID; qualification is marked UNKNOWN (never a silent pass). This
preserves and strengthens the F01R2 "discovery gap blocks qualification"
control.

### 3.6 Observer loss and debugger failure

- Adapter/supervisor loses the observation channel → sticky gap → refusal.
- Debugger crashes: **bound** descendants (birth-bound token/port, independent
  of parentage) can still be terminated by the supervisor; **unbound**
  descendants → refusal (no numeric kill). The attempt finalizes
  FAILED/recovery-required (existing F01R2 behaviour: finalization failure keeps
  the reservation unresolved and blocks publication/admission).

### 3.7 Termination and exit-verification sequence

1. For each bound entity, in reverse creation order (inferior → debugserver →
   debugger): `gateway.signal(bound identity, SIGTERM)`.
2. Await `EXIT_OBSERVED` (kqueue / waitpid / nonce-checked debugger report)
   within the remaining absolute budget.
3. Reap direct children (`waitpid`); record debugger-reported exits for
   descendants.
4. If SIGTERM does not terminate within the graceful sub-budget → escalate to
   SIGKILL **via the same bound identity** (still gateway-gated).
5. Mark `CLEANED` only if every owned entity exited + was reaped + the budget
   was respected; otherwise UNKNOWN/FAILED. A pre-cleanup snapshot is never
   substituted for cleanup evidence (F01R2 invariant).

### 3.8 One absolute cleanup budget

A single creation-anchored absolute deadline (F01R2 invariant 6) covers the
**entire** termination + verification + reaping sequence — no per-process
resets. The existing graceful/forced ceilings are subsumed as sub-budgets
inside the one absolute budget. No launch-budget change is made by this
assignment.

### 3.9 Persistent refusal and recovery conditions

- **Persistent refusal:** an unresolved observation gap, a birth-bound identity
  acquisition failure, an unbound descendant, or a cleanup-verification failure
  → the campaign stops persistently (existing `stop_campaign`), the reservation
  is left unresolved/recovery-required (never success), and no further arm
  launches.
- **Recovery:** only via explicit, separately authorized recovery (existing
  `recover_campaign` with a recovery record + key). **R3 remains STOPPED** (one
  attempt consumed, three remaining); this assignment performs no R3
  recovery, migration or ledger modification.

### 3.10 Fallback (if E's descendant binding is infeasible)

If F02B-2 establishes that the debugger-created descendants **cannot** be
birth-bound within the boundaries (no entitlement-free acquisition, no
interface-preserving controlled launch), the fallback is a **narrower,
explicitly-degraded authority**: birth-bound control of the **debugger only**
(A+B), debugger-mediated control of the **inferior while healthy** (D), and a
**persistent refusal** for any debugserver/orphan that cannot be bound — rather
than a numeric best-effort kill. This fallback is strictly weaker (it cannot
clean up after debugger death) and must be labelled as not qualifying the full
lifecycle. It is offered only so the review has a bounded, honest option; it is
**not** recommended as sufficient.

---

## 4. Safe qualification infrastructure (mechanism, not convention)

The F01R2 legacy deviation — a retained test calling real `os.kill` for invented
PIDs 6000/990001/990002 on an unsafe absence assumption — is a recorded safety
finding. The fix must be a **mechanism**, so an engineer cannot accidentally
signal an invented identity even by forgetting to mock.

### 4.1 The signal/creation gateway (single chokepoint)

Every real `os.kill`, `os.killpg`, `proc_signal_with_audittoken`,
`task_terminate` and process-creation call in the supervisor/adapter path goes
through one **qualification gateway**. The gateway is the only path to a real OS
signal/creation operation; there is no bypass.

### 4.2 Deny-by-default birth-bound registry

The gateway holds a registry of birth-bound identities (audit tokens / task
ports) populated **only** through the controlled creation path (§3.1). Any
signal/termination request whose target identity is absent from the registry, or
whose registry entry lacks a valid `BIRTH_BOUND` authority record, is **refused
before reaching the OS**. An invented PID (e.g. 6000) has no registry entry →
structurally refused. This retires the F01R2 deviation *class*: the deviation
was possible only because the test called `os.kill` directly; with the gateway
there is no direct path.

### 4.3 Deterministic tests deny real operations by default

In deterministic (model-free) tests the gateway is bound to a recording stub
that **denies** every real signal/creation operation (returns a refusal and
records the attempt). Deterministic suites therefore never issue a real OS
signal or spawn, even if a control erroneously targets a fabricated identity.
The single patch point is the gateway, not each call site — removing the
"remember to mock" dependency.

### 4.4 Live fixtures require independently established creation authority

A live fixture may be signalled only if it was created **through the controlled
path**, which registers a birth-bound identity. The registration is performed by
the creation path, not asserted by the test — "independently established." A
test cannot manufacture authority for an arbitrary PID.

### 4.5 Cleanup cannot target unrelated processes

Cleanup iterates **only** over registry entries (owned identities), never over a
`ps` snapshot or a numeric range. Unrelated processes are invisible to cleanup
by construction.

### 4.6 Unknown outcomes remain unqualified

Gateway errors, missing registry entries, ambiguous identity, or an unbound
descendant → the qualification is marked UNKNOWN/FAILED, never PASS. This
preserves the F01R2 invariants: a pre-cleanup snapshot is not cleanup proof;
evidence errors fail publication without skipping finalization; `ok=true` with
unknown survivors normalizes to failed cleanup.

### 4.7 Sensitive-material hygiene

Audit-token values, task-port rights and any authority material never enter
published evidence, extraction artifacts or logs (F01R2 publishes no token
values). The registry holds opaque handles; evidence holds booleans/hashes only.

---

## 5. F02B feasibility experiments (proposed; NOT executed; separate authorization required)

Each experiment must establish whether **birth-bound identity can cover the
actual debugger lifecycle**, not merely demonstrate another direct-child kill.
All share: unchanged host-admission thresholds; absolute deadlines with
independent watchdogs; the §4 gateway as the only signal path; only
gate-bound children signalable; no token/authority material published; bounded
maximum fixture executions; sequential (never concurrent) execution.

### F02B-1 — Birth-bound identity acquisition for the direct-child debugger (entitlement-free)

- **Hypothesis:** on the installed host the supervisor can acquire a
  kernel-verified, race-free identity (audit token via a creation channel, or a
  task port) for its own direct-child debugger **at birth**, without
  privilege/entitlement changes.
- **Fixture & mechanism:** a harmless model-free stand-in direct child (a
  binary that sleeps) spawned through the controlled path; acquire identity;
  verify exec-stability by having the stand-in `exec` a second image.
- **Expected observations:** identity acquired at birth; wrong-pidversion
  rejected (`ESRCH`); identity still valid after `exec`.
- **Negative controls:** a fabricated PID (not born from the controlled path) is
  refused by the gateway; a stale token after reap returns `ESRCH`.
- **Max fixture executions:** ≤ 5.
- **Resources/deadlines:** unchanged admission; per-fixture watchdog; absolute
  deadline.
- **Failure/cleanup:** only gate-bound children signalable; cleanup via gateway;
  unknown → unqualified.
- **Acceptance:** birth-bound identity acquired + race-free termination proven
  for the direct child, exec-stable.
- **Refusal:** acquisition requires entitlements → C unavailable for the direct
  child; record and fall back to B-only.

### F02B-2 — Birth-bound identity coverage of the debugger-created descendants (THE CRUX)

- **Hypothesis:** the identities of the processes created **by the debugger**
  (debugserver, if separate; the inferior; any helper) can be bound at birth to
  the supervisor **without** privilege changes and **without** debugger-side
  cooperation that alters the accepted interfaces.
- **Fixture & mechanism:** a bounded, real model-free lldb session launching a
  harmless inferior; empirically establish the **actual** process topology
  (does a separate `debugserver` process appear? is the inferior a direct child
  of lldb or of the debugserver? are there helpers?), then attempt birth-bound
  identity acquisition for each descendant through every candidate channel.
- **Expected observations:** the true creator chain; whether kqueue/proc
  observation can authoritatively capture descendant births; whether the
  supervisor can acquire descendant identities without entitlements/interface
  changes.
- **Negative controls:** a `ps`-only reconstruction must be **refused** (not
  birth-bound); a fabricated descendant PID refused by the gateway.
- **Max fixture executions:** ≤ 6 (bounded; includes topology discovery runs).
- **Resources/deadlines:** unchanged admission; absolute deadline; watchdogs.
- **Failure/cleanup:** only gate-bound children signalable; orphaned/unbound
  descendants → refusal, never numeric kill.
- **Acceptance:** birth-bound identity acquired for **every** supported
  descendant, or a documented channel proven sufficient.
- **Refusal:** descendants cannot be bound at birth within the boundaries →
  the preferred architecture is infeasible; escalate to the §3.10 fallback and
  record the explicit architectural limitation.

### F02B-3 — Debugger-mediated termination identity-safety on the installed Apple debugger

- **Hypothesis:** the **installed** Apple lldb's `SBProcess.Kill` terminates the
  intended inferior identity-safely (no misdirected numeric kill) across the
  states the campaign reaches — without assuming upstream LLDB == installed
  debugserver.
- **Fixture & mechanism:** a bounded real lldb session with a harmless inferior;
  `Kill` in stopped and running states; observe the actual termination target.
- **Expected observations:** `Kill` targets only the inferior; exit recorded via
  the nonce-checked report; no external process signalled.
- **Negative controls:** a `Kill` against a non-target/fabricated process must
  not signal it; verify the numeric-fallback path is not reachable for the owned
  inferior.
- **Max fixture executions:** ≤ 6.
- **Resources/deadlines:** unchanged admission; absolute deadline; watchdog.
- **Failure/cleanup:** gateway-gated; unknown → unqualified.
- **Acceptance:** identity-safe `Kill` proven for the owned inferior on the
  installed build.
- **Refusal:** a numeric fallback can misdirect → D is insufficient alone; the
  architecture must not rely on D for identity-safe termination.

### F02B-4 — Reparenting / orphan behavior on debugger crash or disconnect

- **Hypothesis:** when the debugger crashes or disconnects, the fate of the
  inferior/debugserver is deterministically observable, and the adapter's
  fail-closed refusal triggers correctly.
- **Fixture & mechanism:** a bounded real lldb session; terminate the debugger
  through a gate-bound authority; observe descendant reparenting and exit.
- **Expected observations:** deterministic descendant fate; bound descendants
  remain terminable by the supervisor; unbound descendants → refusal.
- **Negative controls:** cleanup must not target a reparented orphan by numeric
  PID; an ambiguous orphan state must yield UNKNOWN, not PASS.
- **Max fixture executions:** ≤ 5.
- **Resources/deadlines:** unchanged admission; absolute deadline; watchdog.
- **Failure/cleanup:** gateway-gated; unknown → unqualified.
- **Acceptance:** deterministic observation + correct refusal/cleanup.
- **Refusal:** orphan state ambiguous/unqualifiable → the failure-handling
  contract is unproven.

### F02B-5 — Qualification gateway structurally refuses invented identities

- **Hypothesis:** the §4 gateway enforces that only birth-bound,
  registry-registered identities can be terminated, and that invented identities
  are structurally refused before reaching the OS — retiring the F01R2 legacy
  deviation class by mechanism.
- **Fixture & mechanism:** deterministic (model-free) controls that attempt to
  signal fabricated PIDs (6000/990001-style) through the gateway; one bounded
  live fixture with a real birth-bound child terminated via the gateway.
- **Expected observations:** every fabricated-PID attempt refused at the
  gateway with no real `os.kill`/`killpg`/`proc_signal` reaching the OS; the
  live birth-bound child terminated correctly.
- **Negative controls:** confirm no code path bypasses the gateway; confirm a
  stale/unregistered identity is refused.
- **Max fixture executions:** ≤ 4 (deterministic controls + one live fixture).
- **Resources/deadlines:** unchanged admission for the single live fixture;
  deterministic controls run model-free.
- **Failure/cleanup:** gateway-gated; unknown → unqualified.
- **Acceptance:** the gateway denies all unregistered targets by default and the
  live birth-bound child is terminated via the gateway.
- **Refusal:** any path bypasses the gateway → the qualification boundary is
  not mechanism-enforced.

**Experiment budget note:** the caps above are proposal maxima for separate
authorization; they are **not** launch-budget changes and no experiment is
executed by this assignment.

---

## 6. Architectural verdict

**CANDIDATE_ARCHITECTURE_IDENTIFIED_PENDING_FEASIBILITY**

### Justification

A coherent candidate architecture **is** identified: a birth-bound lifecycle
adapter (§3.1) combining direct-child controlled reaping (A), birth-bound
audit-token/task-right identity and race-free termination (B/C), and
debugger-mediated inferior control while healthy (D), unified by one authority
registry, one qualification gateway (§4), one absolute cleanup budget and
fail-closed refusal. It is grounded in real installed SDK interfaces
(`proc_signal_with_audittoken`, `task_for_pid`, `task_terminate` are declared)
and in F01R2's **positive bounded** evidence (the direct-child audit-token
probe).

It is **not** claimed to be feasible or qualified, because the central question
— whether birth-bound identity can cover the **actual debugger-created
descendants** (debugserver/inferior) on the installed Apple host without
privilege/entitlement changes and without breaking the accepted extraction and
protocol interfaces — is **unresolved**. The F01R2 probe is explicitly positive
bounded evidence for direct children only, **not** proof of complete debugger
descendant ownership; upstream LLDB source is **not** assumed identical to the
installed Apple debugger; and whether a separate `debugserver` process even
exists on this host is unestablished. This document therefore does **not**
qualify the production lifecycle and is **not** self-accepted.

### Unresolved assumptions and the exact evidence required

| # | Unresolved assumption | Evidence required |
|---|---|---|
| 1 | Entitlement-free birth-bound identity acquisition for the direct-child debugger | F02B-1 |
| 2 | Birth-bound identity coverage of debugger-created descendants (the crux) | F02B-2 |
| 3 | Installed-Apple-debugger `SBProcess.Kill` identity-safety (no misdirected numeric fallback) | F02B-3 |
| 4 | Deterministic orphan/reparenting behavior and correct fail-closed refusal on debugger death | F02B-4 |
| 5 | Gateway structurally refuses invented identities (mechanism, not convention) | F02B-5 |

Until F02B-1…F02B-5 are executed under separate authorization and pass, the
lifecycle remains **not qualified**. If F02B-2 refuses, the disposition becomes
the §3.10 fallback with an explicit architectural limitation, or
`ARCHITECTURALLY_BLOCKED` for the full-tree authority — decided by evidence, not
by this document.

---

## 7. Boundaries observed in this assignment

- ARCHITECTURE ONLY: no lifecycle adapter implemented; no implementation, test,
  historical contract or accepted evidence modified.
- No actual model launch; no approved engine execution; no fixture execution; no
  process termination; no new debugger session; no privilege or entitlement
  change; no production authority issuance.
- No R3 recovery, migration or ledger modification (R3 remains STOPPED, one
  attempt consumed, three remaining); no campaign regeneration; no launch-budget
  change; no merge into `feature-C30E-CCTV`; no optimization, E4, E5 or C31.
- Protected feature HEAD `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5` preserved;
  review baseline `67a02a43a124bad246eccf762aff927809faf407` preserved.
- Recovery directory and all F01R2 qualification evidence preserved unchanged.
- Only the two authorized documentation files are modified by this assignment.
- **STOP for independent architectural review. No self-acceptance.**