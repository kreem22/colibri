# C31-01B-R1 — Continuity and Preservation

## 1. Registered Experimental Worktree

**Path:** `/Users/creemac/colibri/worktrees/c31-01a`

### Local Experimental HEAD
```
42a91328bd9a364397d111ac2a56d9b2f918457e
```

### Remote Experimental HEAD
```
42a91328bd9a364397d111ac2a56d9b2f918457e
```

### Qualified Implementation Ancestry
```
b8cf6c2a C31-01A-R2: enforce six-worker workforce budget authority at admission
```

### Protected Branch Identities

| Branch | Local | Remote | Status |
|--------|-------|--------|--------|
| feature-C30E-CCTV | 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5 | 0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5 | ✓ |
| review/C30E-F01-ownership | 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3 | 9b8a4ad8a7c8f289f21fece444238a43fee6e1d3 | ✓ |
| exp/pre-c31-05-phase-workers | 2b468176c9ac0368370fbbc700b426a593185887 | 2b468176c9ac0368370fbbc700b426a593185887 | ✓ |

### Existing Worktree Status
- Clean (only pre-existing untracked `c/.c30e-cctv-build-config`)
- No uncommitted changes

## 2. Evidence Preservation

### Original C31-01B Archive
- **Path:** `~/colibri/Colibri-Research-Archive/C31-01B/`
- **Status:** Preserved read-only
- **Contents:**
  - `raw/L1_A6_patnat/` — Arm A launch results
  - `raw/L2_B64_patnat/` — Arm B launch results
  - `logs/` — server and client logs
  - `run_arm.sh` — execution harness
  - `preflight.sh` — preflight verification
  - `SHA256SUMS` — checksum manifest (self-referential defect noted)

### Preserved Artifacts
- All raw request records (`.json` files)
- Server logs (`serve.log`)
- Client output (`client.out`, `client.err`)
- Launch status records (`launch_status.json`)
- Benchmark manifests (`manifest.json`)
- Resource snapshots (`pre-resources.txt`, `post-resources.txt`)
- Phase workers diagnostics (`phase_workers_diag.txt`)
- Runner and preflight scripts

### Not Modified
- Original completion report
- Historical research archives
- Unpublished workspace material
- `config.yaml`, `.meta-store/`, `brewer-src.zip`