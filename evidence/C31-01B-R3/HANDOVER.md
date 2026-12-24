# C31-01B-R3 — Handover (append-only)

Assignment: Controlled Real-Model Participation Qualification. Result: **Classification B** — no cooperative participation demonstrated, with valid and complete execution evidence.

- Authorized baseline 0b2e718a80b258eee9b86cf4381061cd1e43e921; engine b8cf6c2a59fbeab9742ed7739654a2749e527fa5 (sha256 03fd4b15…); runner/gateway byte-identical to 7e48e020.
- 22/22 model-free tests pass (test-transcript.log).
- Arm A (canonical): ok, restored, all exits 0, 5/5 cold requests, SHA256SUMS verified.
- Arm B (cooperative): ok, restored, all exits 0, outputs byte-identical to Arm A.
- C31 diagnostic (Arm B): attempts=1880, completed_pairs=0, cooperative_groups=0, canonical_after_pair_groups=0, refused=1880, postdispatch_failures=0. Refusals: phase=1640, prefix_width=219, quant_family=18, not_resident=3.
- Prompt caches byte-identical before/after both arms. Service state restored; port 8001 free.
- Live campaign preserved at ~/colibri/Colibri-Research-Archive/C31-01B-R2B/live/ (untouched). Archive copy + manifest at ~/colibri/Colibri-Research-Archive/C31-01B-R3/ (SHA256SUMS verified).
- Not a performance result; single A/B pair; no speedup claim. CCTV R3 remains STOPPED. No eligibility/runner/engine changes.
- Next: independent review. Any change to eligibility, runner, or engine requires a new assignment.
