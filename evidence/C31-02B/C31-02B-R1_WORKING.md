# C31-02B-R1 — working record (authorized focused correction)

Authorization: C31-02B-R1 (owner). Scope: correct the preflight `HEAD`
reference, add real-preflight qualification, preserve the original failure
evidence, commit and push, confirm the unconsumed campaign state, and present
results. STOP before the remaining single permitted launch.

## Baseline and references
- Authorized C31-02B baseline: 6cd358bfbd5ae149fb1e312b7100f7166ce190bf
- Accepted campaign implementation (defective): 48b885e596b16424543c4ce44e88de66f03e50bb
- Observer implementation: 8a01a8aebe34da2e5488c98d7addc9c541d170f3
- Pinned observer executable SHA256: 18c0b65721c388d51bdbf2028357866044cc4c1a947cf71fd9bc3e921407c154

## Defect and correction
- Defect: `evidence/C31-02A-R3/campaign_runner.py` line 332 passed the bare name
  `HEAD` instead of the string `"HEAD"` in the preflight merge-base baseline
  check, raising `NameError: name 'HEAD' is not defined` before any reservation
  or launch. The R2B reference quotes `"HEAD"`.
- Correction: `HEAD` → `"HEAD"` (one character). No other source changes; no
  redesign. The historical R2B runner and its campaign are untouched.
- Correction commit: f7bcfb31 (includes test_real_preflight.py).

## Qualification (no model launched)
- `evidence/C31-02A-R3/test_real_preflight.py` exercises the ACTUAL
  `real_spec().preflight()` callback (not stubbed) and verifies every preflight
  dependency and pinned identity, plus a negative control for the observer pin.
- Result: 3/3 PASS from committed source f7bcfb31 on a clean worktree
  (qualification-real-preflight.log). The existing 22 fixture tests still pass
  (no regression).
- The real preflight reads the 11 GB GGUF and hashes model/prompt-cache files;
  it launches no model and touches no campaign state.

## Original failure evidence
- Preserved at evidence/C31-02B/ORIGINAL_FAILURE.log (traceback, defect, and
  campaign state at failure). Not overwritten.

## Campaign state (initialized but unconsumed)
- `~/colibri/Colibri-Research-Archive/C31-02A-R3/live/` contains exactly one
  `init` ledger record (`{"budget":1,"event":"init","mode":"real","schema":1}`),
  zero reservations, and no attempt directory.
- Per C31-02B-R1 this campaign is to be continued; it must not be deleted,
  reset, recreated, or reinitialized.

## Remaining (requires explicit owner authorization)
- The single permitted observer-enabled launch:
  `/opt/homebrew/bin/python3 evidence/C31-02A-R3/campaign_runner.py run --owner-approved`
- Maximum one launch; maximum 60-minute supervised window; no automatic retries.
- STOPPED here awaiting owner authorization.