# E3B1C-F02B-B — Debugger Descendant Identity Feasibility

**DECISION: B — REQUIRED_AUTHORITY_UNAVAILABLE.**

**Documentation-only feasibility determination. No live experiment is authorized
or executed by this assignment: no debugger session, no fixture launch, no
process signals, no model launches, no privilege/entitlement changes, no
production lifecycle modification, no campaign recovery/ledger changes, no
feature merge. STOP for independent review.**

Assignment: `E3B1C-F02B-B`. Authorized baseline:
`aa3c7b5838d28811b913488dc971bc7465ee5255`. Protected feature baseline:
`0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`. Branch:
`review/C30E-F01-ownership`. Date (UTC): 2026-12-21.

---

## 0. Continuity and scope

Verified read-only before analysis:

| Fact | Value | Status |
|---|---|---|
| Registered review worktree | `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review` | present in `git worktree list` |
| Local HEAD | `aa3c7b5838d28811b913488dc971bc7465ee5255` | == authorized baseline |
| Local branch | `review/C30E-F01-ownership` | == assigned branch |
| Actual remote review ref | `fork` → `refs/heads/review/C30E-F01-ownership` = `aa3c7b58…` | == local HEAD |
| Protected local branch | `feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline |
| Actual remote protected ref | `fork` → `refs/heads/feature-C30E-CCTV` = `0c6f18b4…` | == protected baseline (unchanged) |
| Worktree | clean before modification | no foreign state touched |

The `fork` remote is the review push remote; `origin` points at a different
upstream and was read only for cross-check. Only the three authorized records
were read for continuity: `C30E_E3B1C_F02AR1_WORKING.md`,
`C30E_E3B1C_F02B_AR2_WORKING.md`, and
`evidence/C30E_E3B1C_F01R2/identity-mechanism-investigation.json`.

Bounded installed-host inspection (no process was created or signalled): tool
paths and installed SDK declarations were examined via `command -v`, `xcrun
--show-sdk-path` and header greps; a bounded search located the installed
`debugserver` binary. No debugger session, attachment, `ps`-snapshot-as-authority
step, or source-wide research was performed.

## 1. Primary feasibility question

**Question.** Does the installed macOS debugger workflow provide a usable,
independently verifiable mechanism for acquiring *birth-bound authority* over
the directly created debugger, debugger-created `debugserver` processes, the
inferior, and other relevant descendants?

**Birth authority vs. observations.** Birth-bound authority means an identity
handle captured *at creation* that binds the specific process instance (on this
host: `audit_token_t` = pid + pidversion + asid, or an equivalently bound Mach
task right), so a later signal can reach exactly that birth instance and no
PID-reused successor. It is **not** any of the following, each of which is an
observation the prior phases correctly refused to treat as authority:

- **Discovery** (`proc_listpids`/`ps` name or PID scan) — finds a process; does
  not bind its birth, and is check-to-use racy (F01R2 blocker 1).
- **Parentage** (PPID snapshot) — a point-in-time link, reparentable on parent
  exit; the F01 snapshot even contradicts the recorded `lldb → debugserver →
  inferior` narrative (both children recorded `ppid=43466` = `lldb`).
- **PID** — reusable after reap; the wrong-pidversion `ESRCH` result is exactly
  the evidence that PID alone is insufficient.
- **PGID** — grouping only; F01 shows three separate group leaders
  (`lldb`/`debugserver`/inferior each `pgid == pid`).
- **Timestamp** (`lstart`) — an observation with no capability to signal; a
  timestamp upgrade does not create authority.
- **Exit observation** (kqueue `NOTE_EXIT`) — an observation of death, not
  permission to cause it; `NOTE_TRACK` unsupported since 10.5 (F01R2 blocker 4).

**Per-target verdict.**

| Target | Birth-bound authority on installed host | Basis |
|---|---|---|
| Directly created debugger (created through controlled path) | **AVAILABLE — bounded, independently verified** | F01R2 probe: the child self-reports `TASK_AUDIT_TOKEN` via `task_info(mach_task_self(), …)` over a creation-time pipe; parent uses `proc_signal_with_audittoken`. Exact token terminated own child; wrong pidversion rejected with `errno=3` (`ESRCH`); kqueue `NOTE_EXIT` seen; child reaped; `external_process_signals=0`. |
| Debugger-created `debugserver` | **UNAVAILABLE** | We do not create it and it does not cooperate; no installed SPI converts an arbitrary PID/`ps` row into the birth token. |
| Inferior | **UNAVAILABLE** | Same acquisition gap; may additionally be suspended (defeats in-process watchdog). Installed `SBProcess.Kill` passed only a stopped-own-inferior smoke check, not a race/identity proof; upstream debugserver numeric fallback is not assumed away. |
| Additional descendants / helpers | **UNAVAILABLE** | Same acquisition gap; short-lived ancestry can be missed (F01R2 blocker 2); no birth-bound control for the whole tree (blocker 3). |

The workflow's capability therefore stops exactly at the entity we create and
that cooperates in the token handoff. It does **not** extend to the
debugger-created descendants, which are the crux of the ownership question.

## 2. Installed interfaces: availability, semantics, verification

Three distinct classes were kept separate, per the assignment.

**(a) Installed interface availability (observed on this host).**
Installed SDK = `/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk`.
`libproc.h` declares `proc_signal_with_audittoken`,
`proc_terminate_with_audittoken`, `proc_signal_delegate`,
`proc_terminate_delegate`, `proc_pidpath_audittoken`, and `proc_pidinfo`;
`mach/message.h` supplies `audit_token_t`; `bsm/libbsm.h` supplies the
`audit_token_to_*` accessors including `audit_token_to_pidversion`.
`task_for_pid` is present in `mach_traps.h` under "Obsolete interfaces" with a
`check_task_access` gate (`mach/task_access.defs`) — i.e. privilege/entitlement
controlled. **`proc_pidaudittoken` is not declared anywhere in the installed
SDK headers.** `getaudit_addr` (bsm) reports the *caller's* audit info, not an
arbitrary process's token. No `EndpointSecurity.framework` is present at the
standard system path or in this SDK. `/usr/bin/lldb` and CommandLineTools
`lldb` are installed; the `debugserver` binary exists at
`.../LLDB.framework/Versions/A/Resources/debugserver` (this corrects the
historical "not found on disk" wording to "found on disk; birth ownership still
unestablished," and does not change the conclusion).

**(b) Documented semantics.** The `proc_*_with_audittoken` family signals the
process matching the supplied token; `pidversion` changes on PID reuse, which
is what makes the token a birth instance rather than a PID. `task_for_pid`
requires a task-access check (taskgated/privileged), so it is not available
inside the no-privilege-change boundary. kqueue exit notification is
observation only; `NOTE_TRACK` is documented unsupported since 10.5. Upstream
LLDB/debugserver source is source-grounding only — `source_parity_limit` in
the evidence explicitly denies exact parity with the installed Apple debugger,
so upstream source was **not** used to establish installed behaviour.

**(c) Empirically verified on the installed host (F01R2, bounded).**
Only the direct-child case was verified: exact-token termination, wrong-version
rejection (`ESRCH`, `errno=3`), kqueue exit, `waitpid` reaping, zero external
signals. There is **no** installed-host result for descendant birth-token
acquisition, for exec/pidversion/audit-token-field/task-port stability, or for
identity-safety of the installed `SBProcess.Kill`. F02AR1 §F02 already records
that the F01R2 probe tested no `exec`.

The distinction is decisive: the *primitive* (token-based signalling) is
available and works; the *acquisition channel* for descendant birth tokens is
not available in the installed, unprivileged workflow.

## 3. Live-experiment safety precondition

**Minimum model-free probe considered (NOT authorized, NOT proposed for
execution).** The smallest candidate that addresses the crux is the F02AR1
Phase-B shape: one bounded, model-free `lldb` session with a harmless stand-in
inferior; authoritative topology/birth observation; an *attempt* at birth-bound
acquisition for each observed descendant through the candidate channels; no
termination and no race matrix; at most two sequential runs. This is the
minimum observation architecture worth naming.

**Why it cannot be safely proposed: the disposable topology is not bounded.
** Before execution, the complete topology must remain bounded under every
listed failure. It does not, for independent reasons:

1. **Identity acquisition fails.** With no descendant token, fail-closed means
   we never signal numerically, so `debugserver`/inferior/helpers can survive
   past the deadline with no authority-bearing way to stop them.
2. **Debugger suspends the inferior.** The F04 "autonomous bounded fixture
   exit" is an in-fixture self-watchdog. A watchdog *inside a suspended
   inferior does not run*, so it does not establish autonomous bounded exit —
   exactly the failure the assignment flags.
3. **Debugger exits unexpectedly.** Descendants reparent to `launchd`; the
   supervisor is parent only of the debugger, so `waitpid` is unavailable and
   group signals are insufficient across three distinct PGIDs. macOS exposes
   no unprivileged subreaper, PID namespace, or cgroup-like containment to
   reclaim reparented descendants.
4. **A descendant cannot be reconciled.** `ORPHANED_UNOBSERVED` → fail-closed
   `UNKNOWN`, never a numeric kill — correct for authority hygiene, but it
   leaves a live survivor with no containment fallback.
5. **Execution deadline expires.** Token signalling needs a token we do not
   have; numeric signalling is forbidden; there is no external, unprivileged
   kill authority over the arbitrary descendant tree. The deadline therefore
   cannot enforce termination of the topology.

**The accepted synthetic qualification gateway is not a containment
mechanism.** Phase A (8/8 controls), the four AR2 authority regressions, and
the six verified checksums establish only in-process, Python-level
deny/record behaviour against inert substitutes. AR2's own guard docstring
states that Python monkey-patching is not a general security sandbox, and F03
records that the gateway cannot intercept debugger/debugserver-internal
terminations. None of this bounds a real process tree or provides OS
containment; it must not be relied on as such.

**AR2 restoration-check limitation (recorded and addressed).** AR2 verified
`guard_restored` only within the controlled test process. For any future live
run, the original callable identities must be **retained** (set aside, not
discarded or assumed restored) until restoration has *actually been verified in
that same run*; substitutes must stay installed until then. Restoration
verification is a controlled-test fact about callables in one process — it is
**not** proof of general operating-system isolation, and no such claim is made.

## 4. Decision

**B — REQUIRED_AUTHORITY_UNAVAILABLE.**

Evidence establishing the specific mechanism/platform limitation:

- The only birth-bound acquisition channel demonstrated on the installed host
  is cooperative self-report by a process we create (`TASK_AUDIT_TOKEN` over a
  creation-time pipe). That channel cannot reach `debugserver`, the inferior,
  or helpers, which are created by the debugger and do not cooperate.
- The installed SDK provides token-based *signalling* but no `proc_pidaudittoken`
  (or equivalent) SPI to derive a birth token from a discovered PID; the
  remaining acquisition routes (`task_for_pid`, Endpoint Security fork/exec,
  audit-pipe events, kernel tracing) are entitlement/root/SIP gated and outside
  the no-privilege-change boundary, and the relevant framework is not installed
  in this SDK.
- Discovery, PPID, PID, PGID, timestamp and exit observation are all
  non-authoritative and racy or reparentable, as documented above and in
  F01/F02/F05.
- Independently, no unprivileged mechanism exists to keep the complete
  multi-PGID, reparentable topology bounded under the five enumerated failure
  modes; an inferior-internal watchdog and the Python qualification gateway are
  both insufficient for that purpose.

Consequently the experiment **cannot safely proceed**, and the production
lifecycle ownership question cannot be answered affirmatively within this
assignment's boundary. This is a platform/authority limitation established by
evidence, not an untested hypothesis.

**Smallest alternative observation architecture worth considering (not
executed, not authorized here).** Reduce the ownership domain rather than
expand it: treat only the directly created debugger as birth-bound (cooperative
token self-report; the one positive bounded result), and treat `debugserver`,
inferior and helpers as **observation-only and outside our signalling
authority** — never signalled by us, never relied on for containment. Enforce
all cleanup through `proc_*_with_audittoken` against tokens captured at
creation only, with every unbound/reparented/unreconciled descendant recorded
`UNKNOWN`/fail-closed and never numerically killed. This is the weakest
architecture that preserves the accepted authority invariants. Its residual,
stating honestly, is that it still cannot force termination of reparented
descendants after a deadline without an OS-provided birth-notification/capability
channel; that capability would require a separately authorized, privilege-
reviewed scope and is out of bounds here.

## 5. Boundaries and disposition

- Documentation-only determination: no implementation, test, historical
  contract, accepted evidence or ledger changed; no debugger session, fixture
  launch, process signal, model launch, privilege/entitlement change, production
  lifecycle modification, campaign recovery/regeneration, launch-budget change
  or feature merge.
- Only the two authorized publication files are touched by this assignment:
  this new working record and an append-only entry in the session handover.
- R3 remains **STOPPED** (one attempt consumed, three remaining).
- Protected feature HEAD `0c6f18b4…` preserved; review baseline `aa3c7b58…`
  preserved.
- Disposition: `REQUIRED_AUTHORITY_UNAVAILABLE`. The architecture remains a
  candidate, not qualified and not self-accepted. **STOP for independent
  review.**
