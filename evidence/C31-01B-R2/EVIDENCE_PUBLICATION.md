# C31-01B-R2 Evidence Publication

## Historical Restoration Verification

### Original vs Restored File Reconciliation

| File | Original (42a91328) | Restored | Match |
|------|---------------------|----------|-------|
| analyze_c31.py | 100755, blob:da00b306... | 100755, blob:da00b306... | ✓ |
| COMPLETION_REPORT.md | 100644, blob:a7654017... | 100644, blob:a7654017... | ✓ |
| EVIDENCE.md | 100644, blob:6250c547... | 100644, blob:6250c547... | ✓ |
| SHA256SUMS | 100644, blob:8329f65f... | 100644, blob:8329f65f... | ✓ |
| preflight.sh | 100755, blob:d715718b... | 100755, blob:d715718b... | ✓ |
| run_arm.sh | 100755, blob:15bad9c0... | 100755, blob:15bad9c0... | ✓ |
| logs/L1_A6_patnat/* | 5 files | 5 files | ✓ |
| logs/L2_B64_patnat/* | 5 files | 5 files | ✓ |
| raw/L1_A6_patnat/* | 9 files | 9 files | ✓ |
| raw/L2_B64_patnat/* | 9 files | 9 files | ✓ |

**Total: 32 files restored, all byte-identical to original commit 42a91328**

### Verification Command
```bash
cd /Users/creemac/colibri/worktrees/c31-01a
git ls-tree -r --name-only 42a91328 evidence/C31-01B/ | while read f; do
  git diff --quiet 42a91328 -- "evidence/C31-01B/$f" || echo "DIFF: $f"
done
```
**Result: No differences found**

---

## Supplemental Checksum Manifests

### C31-01B Corrected Manifest
- Location: evidence/C31-01B/SHA256SUMS.corrected
- Files: 31 (excludes self-referential entry)
- Verification: All files verified OK

### C31-01B-R1 Corrected Manifest
- Location: evidence/C31-01B-R1/SHA256SUMS.corrected
- Files: 25 (excludes self-referential entry)
- Verification: All files verified OK

### C31-01B-R2 Manifest
- Location: evidence/C31-01B-R2/SHA256SUMS
- Files: 3
- Verification: All files verified OK

---

## Historical Provenance Correction

### Surviving Recorded Launch Count: 2

| Tag | Arm | C31_DRY | Exit Status | Outcome |
|-----|-----|---------|-------------|---------|
| L1_A6_patnat | A | 0 | 0 | Completed (no participation) |
| L2_B64_patnat | B | 1 | 0 | Completed (no participation) |

### Unknown Historical Launch Consumption
- 10200 non-prefill attempts from previous sessions
- Cannot classify as ordinary decode without phase-specific evidence
- Evidence classification remains B

### Append-Only Correction
- Document: evidence/C31-01B-R1/CONTINUITY.md
- No historical reconstruction performed

---

## New Runner Source

### Evidence-Preserving Runner
- Location: evidence/C31-01B-R2/run_arm.sh
- Features:
  - Unique attempt identifiers with timestamps
  - Exclusive attempt-directory creation
  - Refusal of existing attempt directories
  - No overwriting prior raw records
  - Preservation of interrupted and failed attempts
  - Append-only launch ledger
  - Budget reservation before dispatch
  - Explicit attempt state transitions
  - Persistent budget state across session interruption

### Model-Free Qualification Tests
- Location: evidence/C31-01B-R2/qualification_tests.py
- Tests: 13 test cases, all passed
- Coverage:
  - Successful attempt
  - Existing attempt-directory refusal
  - Failure before dispatch
  - Failure after dispatch
  - Interrupted attempt preservation
  - Budget exhaustion
  - Attempt to reuse consumed launch
  - Valid diagnostic with cooperation
  - Valid diagnostic with zero cooperation
  - Missing diagnostic
  - Inconsistent diagnostic
  - Nonzero process outcome
  - Preservation of earlier artifacts

---

## Repeat Benchmark Configuration

### Preserved Configuration
- Implementation: b8cf6c2a59fbeab9742ed7739654a2749e527fa5
- Executable SHA-256: 03fd4b15e4f6b505474c36b1662fe4b4a0deb5b2a87da194a629ccac1f14278f
- Model: Qwen3.6-35B-A3B-UD-IQ2_XXS
- Workload: PRE-C31-06/benchmark_client.py
- Workers: 6 (OMP_NUM_THREADS=6)
- CPU-only execution

### Launch Parameters
- Port: 8001
- Context: 80000
- Greedy deterministic sampling
- Cold-request controls (COLI_PROMPT_CACHE=0)

### Execution Budget: 2 launches
- Launch 1: Arm A (COLI_C31_DRY=0)
- Launch 2: Arm B (COLI_C31_DRY=1)

---

## Known Lifecycle Limitations

1. **No real-model launches performed** (per assignment restriction)
2. **Production engine/gateway lifecycle not qualified** (synthetic fixtures used)
3. **Real cooperative participation not demonstrated** (zero pairs completed)
4. **10200 non-prefill attempts unclassified** (no phase-specific evidence)

---

## Completion Report
- Location: evidence/C31-01B-R2/COMPLETION_REPORT.md
- Status: COMPLETE
- All mandatory requirements satisfied

---

## Verified SHA256SUMS

### C31-01B
```
ba68e2b97438afc9b07f6f3dc55f68e3a2ede0730075cc5b4f9e7dc3e5afdff3  ./analyze_c31.py
a765401788d3bdfeb88c81356f1467c147af4c16d10ca6f08de627c9c9631d7f  ./COMPLETION_REPORT.md
72172ac0ea72753a22700ea7db001e6919e647a89765c40b955a98ad0caad23c  ./EVIDENCE.md
... (31 entries total)
```

### C31-01B-R1
```
a3cc5f84f2ae33dcdfe6f3bb65342c5fd83de4ae21a39a60ebd02a6da777510d  ./COMPLETION_REPORT.md
... (25 entries total)
```

### C31-01B-R2
```
2a2dcecf3f07a2f543ffabb958fd4be4b19ef98ef84059dee89fb1fa75d856f1  ./COMPLETION_REPORT.md
53d4766146b7aef937dcc7c6d10fbe07dc5626c3b3a2e35e4d8fe4ad02d587b7  ./qualification_tests.py
9c8f479df51303cbefdca77de1c85b9f7cf93ff9b2340244ee42b0057922a973  ./run_arm.sh
```

---

## Publication Status

### Commits Created
1. `69829bbc` - F06: Restore original C31-01B evidence from commit 42a91328
2. `61f97107` - F09: Implement evidence-preserving runner and qualification for C31-01B-R2

### Remote Publication
- Pending: Push to fork/exp/c31-01-cooperative-prefill
- No force-push required
- No history rewriting performed

### Protected Branch Verification
- Local HEAD: 61f97107
- Authorized baseline continuity: a63210f9 → 69829bbc → 61f97107
- Protected branch identities: verified