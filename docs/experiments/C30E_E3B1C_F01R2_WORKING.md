# E3B1C-F01R2 — recovery and ownership invariant checkpoint

**PARTIAL / ARCHITECTURALLY BLOCKED — deterministic corrections qualified
model-free; OS lifecycle termination authority is NOT qualified.
STOP for independent review. No self-acceptance.**

Review baseline: `e471b11905942d2e4f3ad485af7944a900fb939d`.
Protected baseline: `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`.
Existing branch/worktree retained: `review/C30E-F01-ownership`,
`/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-f01-review`.

## Recovery

Recovery snapshot: `~/colibri-recovery/F01R2-recovery-20261220-164308/`
(directory 0700, contents inaccessible to group/other). No implementation was
changed before preservation and verification. Registered worktree, branch,
HEAD, remote-tracking ref and actual remote review HEAD matched the review
baseline. No configured upstream. Protected local/remote branch matched the
protected baseline. No concurrent engineer activity was found.

Preserved status, binary diff against HEAD (22,252 bytes), empty staged diff,
revision/branch/remote metadata and log; complete copies of modified
`c/tests/e3b0_campaign.py`, new `c/tests/e3b1c_f01r2_ownership.py`, new
`docs/experiments/evidence/C30E_E3B1C_F01R2/baseline-counterexamples.json`,
`/tmp/f01r2_repro.py` and `/tmp/f01r2_working.md`.
All five file-copy SHA-256 comparisons matched (a hash-list formatting error
was corrected and verification repeated). No credentials, authority files,
models or unrelated runtime data copied.

## Reconstruction and continuation

Recovered authority verdicts, same-observation parent validation, exceptional
finalization changes and creation-anchored deadline changes were retained and
completed. Initial controls reported 7/9, but the deadline control's apparent
pass was vacuous. Fixture problems: descendant not established before
reparenting; fingerprint computed before a patched identity view; incomplete
fake subprocess/process interfaces; a leaked fake global clock. No production
identity/admission guard was weakened.

The existing F01R2 qualification module now uses one shared workflow fixture
following accepted SYNTHETIC_ONLY provisioning and model/tokenizer stand-in
patterns. Command/executable fingerprints, authorization loading, admission,
reservation and disposable-ledger persistence/finalization are production
functions; only process lifecycle, signals and resource inputs are controlled.
No actual process or model is launched by this suite.

Continuation corrections: sticky observation-gap authority, one-shot root
adoption, consistent classification/target verdict, same-observation living
parent enrollment, authority reconciliation before each individual signal,
no probe begun after absolute deadline, one cleanup attempt marked before
entry, explicit failed cleanup state, no pre-cleanup snapshot as cleanup
proof, evidence errors fail publication without skipping finalization, and
unconditional deregistration.

## Phase 3 checkpoint (before architectural investigation)

- Independently re-executed A–D against disposable material exported with
  `git show e471b119:...`; current working files were not reverted.
  Baseline source SHA-256:
  `eced047e83026fb02403771e9b5452bcd46dcaf034ccf29fb752dd8bfb9ee1c2`.
  All four outputs exactly matched preserved baseline counterexamples.
- F01R2 deterministic controls: **14/14 PASS** at the uncommitted checkpoint.
  Includes A–D, normal ownership, reparenting/late descendants, exhausted and
  zero budgets, exceptional execution and single cleanup failure, evidence and
  snapshot failures, finalization failure, creation deadline and initial
  adoption, between-signal authority loss and classification after discovery loss.
- Workflow controls reach process creation and actual disposable reservation;
  verify exactly one cleanup call/finalization attempt and registration removal.
  Finalization failure leaves RESERVED plus recovery-required, never success.
- Unresolved: OS identity-safe lifecycle authority; retained real-host LLDB and
  full regression results not yet claimed at this checkpoint.
- First host probe was refused for concurrent Python activity (the disposable
  baseline runner was running). No fixture launched under that refusal. A
  subsequent standalone unchanged admission probe passed: 80% free memory,
  792.44 MiB swap, 129.76 GiB disk, no competing activity.

No Colibri launch, approved engine execution, production authority issuance,
campaign recovery or historical ledger modification. Four pre-existing fixture
PIDs 68441, 69251, 76001, 78068 remain protected. STOP for independent review.

## Final deterministic and regression checkpoint

**Exact tested implementation revision:
`be57b352764c26780ad01a3107aa23cec32cd72e`.**
All source changes are in this code commit; the later publication commit
contains only records/evidence/handover. Its exact published revision is the
verified remote review HEAD reported with the handoff (a document cannot
contain the hash of its own containing commit).

At that checked-out revision:

| Suite | Result |
|---|---|
| F01R2 deterministic invariant controls | **15/15** |
| F01R1 retained controls (including real LLDB) | **12/12** |
| F01 retained controls (including real LLDB) | **9/9** |
| E3A readiness | 21/21 |
| M5BR2 protocol | 12/12 |
| E3B0 / E3B0R1 / E3B0R2 | 8/8, 11/11, 17/17 |
| E3B1A / E3B1AR1 | 15/15, 10/10 |
| E3B1B preflight | PASS |
| E3B1BR1 / E3B1BR2 | 11/11, 17/17 |
| Residual reproductions R1 / R2 / A / AR1 | 0/6, 0/7, 0/5, 0/8 present |

All **17 suites exit 0**, each live suite admitted sequentially using unchanged
host thresholds. Final mechanism-probe admission: **81% free memory,
792.44 MiB swap, 129.75 GiB disk, no competing-model risk**. Concurrent
research Python activity caused conservative refusals earlier; no live fixture
was launched under those refusals. No external service was stopped to gain
admission.

The fifteenth control additionally injects `ok=true` with unknown survivors:
returned cleanup is normalized to failed, cleanup_verified remains false,
no pre-cleanup snapshot substitutes for cleanup evidence, publication is denied,
and the real disposable ledger finalizes FAILED/recovery-required. Exception
paths perform at most **one** aggregate cleanup attempt. Finalization failure
keeps the reservation unresolved and blocks publication/admission; evidence
construction errors are recorded without bypassing finalization/deregistration.

All **11 protected paths** match the protected baseline. Final regression
instrumentation captured ancestry/identity for test-created descendants before
teardown; one E3B1BR2 leftover fixture (PID 3233) was removed only after this
capture and a matching current identity. A precommit regression leftover
(PID 99960) was separately matched to its fixture path/start marker and removed.
The four protected fixtures retain identical live identity rows. No new
captured live survivor remained; zombies are not counted as live survivors.

### Legacy test safety deviation (not concealed)

While rerunning retained F01 controls, review found that the pre-existing
aggregate-deadline test called real `os.kill` for invented PIDs 6000, 990001 and
990002, based on an unsafe assumption that they did not exist. Some precommit
runs therefore issued real signal **requests** for synthetic identities.
This violated the requested mocked-signal qualification boundary; it is not
possible to retroactively prove absence of every unintended delivery.
No damage was observed; the four protected fixture identities remain unchanged.
The test now mocks **both** kill and killpg, and every final qualification run
uses that correction. Do not interpret final mocked results as erasing this
earlier deviation. No assertion of universally authorized signalling is made.

## Architectural decision — BLOCKED in the existing architecture

Actual host: macOS 27.2.1 (26B131), arm64;
LLDB `lldb-2103.0.34.407`.

1. **Snapshot identity is not signal authority.** The current source still
   obtains seconds-resolution `ps lstart`, then calls `os.kill(pid)`. Per-PID
   revalidation closes deterministic authority-state errors, not the final
   check-to-signal race. More precise `proc_bsdinfo` timestamps or unique IDs
   alone do not make a later numeric kill atomic. Sampling can also miss an
   intermediate parent and descendants between otherwise readable snapshots.
2. **Direct child/reaping is useful but insufficient.** An unreaped direct
   child's PID is reserved; controlled wait/reap ordering can protect that
   child. `Popen.poll()`/wait may reap it, and this relationship does not
   automatically cover debugger-created/reparented helper/inferior processes.
3. **Kqueue is observation, not termination authority.** The installed
   `sys/event.h` and upstream header explicitly say NOTE_TRACK/NOTE_CHILD
   are unsupported since 10.5. NOTE_FORK does not return a child's PID through
   the event; NOTE_EXIT watches an attached process but cannot perform an
   identity-bound signal or establish complete transitive ownership.
4. **A stronger OS mechanism exists on this host.** Installed `libproc.h`
   declares `proc_signal_with_audittoken`. XNU `proc_find_audit_token`
   compares token pidversion; `psignal_by_audit_token` resolves a validated
   process identity and holds its reference while signalling. Unlike kill,
   libproc returns the **errno value** on failure. A bounded model-free probe
   transfers a direct child's self-obtained task audit token over its creation
   pipe: a wrong version of that child's token returns ESRCH (3), the exact
   token terminates that child, kqueue observes exit, and waitpid reaps it.
   No token values or authority material are published. The first probe oracle
   mistakenly expected -1; corrected from libproc source and rerun successfully.
   This is not a forced PID-reuse or version-wrap proof.
5. **Debugger-mediated control needs its own lifecycle contract.** A bounded
   stopped-own-inferior `SBProcess.Kill()` smoke test returns success and
   `eStateExited`. Source path: SBProcess::Kill -> Destroy(true) ->
   ProcessGDBRemote::DoDestroy -> remote kill. Upstream MachProcess::Kill uses
   ptrace PT_KILL and falls back to numeric kill on EBUSY. This does not prove
   all race/failure paths are identity-safe, nor cover helper/inferior escape
   after debugger failure. Upstream source is not claimed byte-identical to
   Apple's installed debugserver.
6. **Task-port control is another candidate**, subject to entitlement/access,
   launch binding, dead-name handling and exhaustive helper lifecycle coverage.
   No task_for_pid privilege escalation, entitlement changes, or task-port
   redesign was attempted.

### Concrete recommendation (requires separate approval)

Retain these deterministic corrections, but keep production use blocked.
Review a lifecycle adapter that binds a kernel identity **at creation/controlled
debugger launch**, retains direct-child reaping authority and audit tokens or
appropriate Mach rights for every supported helper/inferior, and performs
kernel-validated signalling rather than snapshot+numeric kill. Define validated
exec/version transitions, fork coverage, debugger disconnect/crash, observer
loss and escalation under one absolute budget. Unknown descendants/gaps must
remain a persistent refusal, never inferred absence. Prefer using the existing
debugger session's lifecycle control where its implementation/failure semantics
can be proved; do not assume an LLDB API name removes its numeric fallback.

The current ps-based architecture lacks that birth-bound identity and
complete-lifecycle acquisition. A timestamp upgrade or adding a syscall in
isolation would be an unapproved partial redesign, so neither was integrated.
**Deterministic PASS does not qualify the entire ownership architecture.**

### Source grounding

Exact downloaded source SHA-256 values and URLs, host SDK header hashes,
probe outcomes and versions are in `identity-mechanism-investigation.json`.
Relevant upstream locations:

- [XNU kern_sig.c](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/kern/kern_sig.c), kill lines 1380–1413: numeric proc_find and psignal.
- [XNU kern_proc.c](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/kern/kern_proc.c), proc_find_audit_token lines 445–465: pidversion check.
- [XNU proc_info.c](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/kern/proc_info.c), proc_terminate, psignal_by_audit_token, proc_signal_with_audittoken.
- [XNU libproc.c](https://github.com/apple-oss-distributions/xnu/blob/main/libsyscall/wrappers/libproc/libproc.c), lines 487–495: errno-value convention.
- [XNU event.h](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/sys/event.h), EVFILT_PROC / deprecated NOTE_TRACK.
- [LLVM SBProcess.cpp](https://github.com/llvm/llvm-project/blob/main/lldb/source/API/SBProcess.cpp), lines 638–650.
- [LLVM ProcessGDBRemote.cpp](https://github.com/llvm/llvm-project/blob/main/lldb/source/Plugins/Process/gdb-remote/ProcessGDBRemote.cpp), lines 2864–2917.
- [LLVM MachProcess.mm](https://github.com/llvm/llvm-project/blob/main/lldb/tools/debugserver/source/MacOSX/MachProcess.mm), lines 1780–1821.

## Publication and preserved campaigns

Evidence directory: `docs/experiments/evidence/C30E_E3B1C_F01R2/`.
Only compact projections, booleans, hashes and fixture identity facts are
published. Raw protocol logs (which include synthetic output text), raw host
process listings, temporary test keys and authority records are not copied
into evidence. `SHA256SUMS` covers every published evidence file.
All 12 manifest entries verify; manifest SHA-256:
`e0f95e89f9727f2689df2cd36d43c1dfc9c6a3bc973640edb7cc6f714f813dbd`.

R3 ledger SHA-256 remains
`affe6b9917bb7b1387cdf434c295eaf1180dfb7394690c44f40743873e9ee004`;
one attempt consumed / three remaining. Original and superseded campaigns
were not modified; their read-only ledger digests are recorded separately.
No recovery, reset, migration, new production authority, model launch, approved
engine execution, protected-branch advance, optimization, E4/E5 or C31.

**Disposition: publish PARTIAL / ARCHITECTURALLY BLOCKED on the existing review
branch only, then STOP for independent review.**
