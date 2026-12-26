# C32-01A working record

## Final bounded state

- Assignment: C32-01A, bounded observer implemented and four-launch screen
  prepared; live profitability remains unmeasured.
- Branch: `exp/c31-01-cooperative-prefill`.
- Authorized baseline: `c1c73153bf64c25b860a05b8180b33e9394ba46e`.
- Accepted C31 implementation: `afeb22359118e10fcb4179b56dadbe51142cc550`.
- Implementation commits: `6603944e59f65a1b34e4e71a2ebf7fc416f8ce06`
  (observer and runner) and `86b6315613742fe3ed99b9100f1be62a4e3393c6`
  (interval containment validation).
- The actual non-mutating runner preflight passed. The future live campaign
  directory is absent; no launch reservation or campaign initialization
  occurred.
- Model launches consumed: 0. Metal dispatches consumed: 0. R3 remains
  STOPPED.

## Observer and economics

`COLI_C32_ECON_OBS=1` enables the fixed 512-record-per-prefill observer.
Canonical observation performs only the existing structural pair scan; it
does not acquire or dispatch cooperatively. Pair, grouped-call, and whole
prefill walls are separate direct measurements. Caller/helper execution spans
overlap and are never summed. Cache slot/residency/transition differences are
preserved as mismatches.

C31-05B still establishes 206 completed calls of 240 prefill calls and 412
selected cooperative groups of 35,747 nonempty groups. Selected row
occurrences total 4,553, but the historical all-group routed-row denominator
and computational-cost denominator remain unavailable. The 13.002 ms
preparation figure remains partial, not total cooperation cost. The
107–230 historical range is nonempty-group counts, not rows.

## Future screen, not executed

Order: A0 canonical/observer-off, B0 cooperative/observer-off, B1
cooperative/observer-on, A1 canonical/observer-on. This yields two
launch-pair contrasts, each with one server launch per condition. There are
ten measured request blocks per launch (five identities × two repetitions),
plus two unmeasured probes. Request-level intervals are conditional within
those launches; they are not independent server replications.

The original 50-measured-request-per-launch proposal is estimated at about
65.2 minutes over four launches from C31-05B client timings, before
overheads. The runner reduces the fixed workload to ten measured requests per
launch, reserves at most 720 seconds per launch, 60 seconds between launches,
and 45 seconds for shutdown within a 3,600-second window. This is a feasibility
projection, not live timing. No extra run is authorized if the screen is
inconclusive.

Provisional criteria remain at least 5% selected-call and 1% whole-prefill
reduction with conditional 95% block intervals meeting those thresholds.
A local pair win is reported independently and is not an end-to-end win.
Observer on/off shifts are compared, not subtracted; a shift at or above the
1% prefill hurdle blocks an end-to-end profitability claim.

## Qualification and archival

C32 normal and fail-fast ASan/UBSan model-free qualification passed with
`Q36_GQ_ZC=0/1` in `qualification-final-v5`; all seven runner fixtures passed.
The final runner's actual non-mutating preflight passed and recorded runner
SHA-256 `d4f54b66163328905285318874284b70c3b68ed9a088fd13e23d47f78f768a40`.
The accepted C31-05A
normal and ASan/UBSan suites passed with `Q36_GQ_ZC=0/1`. LeakSanitizer was
not run. The actual CPU-only experimental binary is pinned by SHA-256 in
`implementation_identity.json`.

All qualification attempts, including failed attempts and retries, remain
under `evidence/C32-01A/`. The preserved C31-05B archive was not modified.
The final remote-head and archive checksum results are recorded in the
archive-root publication verification envelope and in the completion report.
