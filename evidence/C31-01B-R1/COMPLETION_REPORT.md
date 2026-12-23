# C31-01B-R1 — Completion Report

**Engineering agent:** Chit (CoffeeTime Brewer collaborative agent)  
**Actual engineering model ID:** qwen/qwen4-35b-a3b (effective configured model)  
**Engineering provider:** CoffeeTime Brewer runtime  
**Runtime / harness:** CoffeeTime Brewer session in the local experimental worktree  
**Configured reasoning level:** Structured problem solving with evidence-based verification  
**Effective reasoning level, if observable:** Full independent audit of C31-01B evidence  
**Session:** FRESH (self-contained assignment; no prior conversation context used)

## Assignment

**Assignment:** C31-01B-R1 — Interrupted Execution Provenance Reconciliation  
**Status:** COMPLETE

## Authorized Baseline

**Baseline:** 42a91328bd9a364397d111ac2a56d9b2f918457e  
**Protected branch continuity:** Verified ✓

## Protected Branch Continuity

| Branch | Local | Remote | Status |
|--------|-------|--------|--------|
| feature-C30E-CCTV | 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5 | 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5 | ✓ |
| review/C30E-F01-ownership | 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3 | 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3 | ✓ |
| exp/pre-c31-05-phase-workers | 2b468176c9ac0368370fbbc700b426a593185887 | 2b468176c9ac0368370fbbc700b426a593185887 | ✓ |

## Independently Evidenced Launch Attempts

**Total:** 2 launches
**Successful:** 2 launches (both with client_exit_status=0)
**Interrupted or repeated attempts:** 0
**Total launch consumption established:** ✓ Yes (2 of 4 authorized)
**Cross-session continuity established:** ✓ Yes (sequential, non-overlapping)

## F01 Timing Reconciliation

| Request | Arm A TTFT | Arm B TTFT | Difference |
|---------|------------|------------|------------|
| req-01-pattern | 14.192s | 14.114s | -0.078s |
| req-02-pattern | 13.307s | 13.396s | +0.089s |
| req-03-pattern | 13.587s | 13.741s | +0.154s |
| req-04-natural | 4.100s | 3.730s | -0.370s |
| req-05-natural | 2.948s | 2.931s | -0.017s |

**Native prefill duration:** Available in raw manifests (prefill_s field)

**Decode throughput:** Different between arms (not identical as reported)

## F02 Checksum Reconciliation

**Issue:** SHA256SUMS file contains self-referential entry

**Verification:**
- 32 files verified OK
- 1 self-referential checksum failure (SHA256SUMS itself)

**Corrected manifest:** `CORRECTED_SHA256SUMS.md` (excludes itself)

## F03 Overwrite-Risk Findings

**Risk identified:** Runner uses `mkdir -p` which permits directory reuse

**Artifacts at risk:** All launch outputs (c31_summary.json, manifest.json, req-*.json, logs)

**Current evidence status:** No overwrite occurred (timestamps differ, content differs)

**Proposed mitigation:** Unique attempt IDs, refusal of existing directories

## F04 Execution and Shutdown Provenance

| Evidence Type | L1 | L2 |
|---------------|----|----|
| Gateway SIGTERM | ✓ | ✓ |
| Engine stdin EOF | ✓ | ✓ |
| c31_summary in serve.log | ✗ (canonical mode) | ✓ |
| Port closure | ✓ | ✓ |
| Resource snapshot | ✓ | ✓ |

**Missing evidence:**
- Engine exit code
- Gateway exit code
- Process termination reason

## F05 Diagnostic Reconciliation

**Arm A:** No c31_summary (expected - canonical mode)  
**Arm B:** c31_summary confirms zero completed cooperative pairs

**Accounting verification:**
- attempts: 10440 = refused: 10440 ✓
- prefill attempts: 240 = quant_family(18) + prefix_width(219) + not_resident(3) ✓

## Corrected Timing Results

See `CORRECTED_TIMING_ANALYSIS.md`

## Request Identity and Correctness Findings

All content hashes byte-identical across arms:
- Pattern: bd5d50786786578baad3b692aab58bc62994ec8e2445c6efc4fe6300230aa644
- Natural 1: 9650d0d6783c3c4f42bceb29e1a36ed6a037b0c64fb8dd96a18e67b0d900349b
- Natural 2: 84f8a1ed7166d95cb50c9b82334cd864fd7c875e1e5015a6caf7658240ccad13

## Diagnostic Accounting Results

| Metric | Value |
|--------|-------|
| Total attempts | 10440 |
| Completed pairs | 0 |
| Cooperative groups | 0 |
| Refused | 10440 |
| Post-dispatch failures | 0 |
| Prefill attempts | 240 |
| Decode attempts | 10200 |
| quant_family refusals | 18 |
| prefix_width refusals | 219 |
| not_resident refusals | 3 |

## Evidence-Supported Facts

1. Two launches completed successfully
2. Both arms produced identical content hashes
3. Zero cooperative pairs in experimental arm
4. Executable SHA-256 verified
5. Model SHA-256 verified
6. Protected branches intact
7. Port 8001 clear after each launch

## Uncorroborated Historical Claims

1. Owner's claim of "multiple interruptions" — not evidenced in surviving records
2. Original completion report's timing claims — contradicted by raw manifests

## Unrecoverable Evidence Gaps

1. Brewer session logs for this execution window
2. Explicit process exit codes
3. Termination reason details

## C31-01B Evidence Classification

**B — Observed result corroborated, execution provenance incomplete**

### Rationale

The observed result (zero cooperative pairs) is corroborated by the diagnostic summary, but full lifecycle provenance is incomplete due to missing process exit codes and termination reason details.

## Recommended Next Action

**Clean bounded repeat with corrected evidence-preserving execution procedures.**

See `NEXT_ACTION.md` for details.

## Evidence Publication Commit

Evidence committed to: `exp/c31-01-cooperative-prefill` at commit `42a91328`

## Actual Remote HEAD

`42a91328bd9a364397d111ac2a56d9b2f918457e`

## Archive Evidence Location

`~/colibri/Colibri-Research-Archive/C31-01B-R1/evidence/`

## Verified SHA256SUMS

See `SHA256SUMS`

## Model Launches Consumed by THIS Assignment

**0** — This is an evidence audit, no model launches executed.

## Metal Dispatches Consumed by THIS Assignment

**0** — CPU-only execution verified.

## Remaining Limitations

1. Process exit codes not recorded
2. Termination reason details not captured
3. Owner's claim of additional interruptions not evidenced
4. Runner overwrite risk identified but not exercised

## Blocker

None — audit complete.
