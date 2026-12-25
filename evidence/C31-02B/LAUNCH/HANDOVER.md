# C31-02B — Handover (append-only)

Assignment: Canonical observer-enabled real-model launch (C31-02A-R3 campaign,
single permitted launch). Result: **ok=true,
classification=canonical_observer_enabled** — valid, complete, correct launch;
the offline shadow analysis observed no hypothetically complete-eligible
cooperative pair (0/41394).

- Accepted publication revision / authorized baseline:
  8372176683183fdeb33a329e63c74db618f8009c (exp/c31-01-cooperative-prefill).
  Observer c/qwen36 sha256 18c0b657…; workload b6314031…; client 6a972b60…;
  GGUF 627e2b05…; accepted Arm A manifest 92d75c89….
- Single launch, no retries. Ledger: init -> reserve 1798169578.89 -> finish
  ok=true 1798169685.45. Budget 1 consumed exactly once.
- All exits 0 (client/gateway/engine); restored=true; port 8001 free after the
  run; prompt cache byte-identical before/after.
- 5/5 cold requests, finish_reason=length; all request identities match the
  accepted canonical Arm A (pattern byte-identical bd5d50786786…).
- Observer: 240/240 complete snapshots, 0 dropped/truncated/incomplete.
- Shadow analysis: 41394 adjacent pairs, 0 hypothetical_complete_eligibility;
  53 resident-available pairs (51 prefix_width refusals, 2 quant_family); only 1
  width-compatible. Hypothetical candidate count, not a performance result.
- Live campaign preserved at ~/colibri/Colibri-Research-Archive/C31-02A-R3/live/
  (untouched). Published copy at evidence/C31-02B/LAUNCH/ (SHA256SUMS verified).
- Not a performance result; single launch; no speedup claim. CCTV R3 remains
  STOPPED. No eligibility/runner/engine changes; no source modifications.
- Next: independent review. Any change to eligibility, runner, or engine
  requires a new assignment.

STOP FOR INDEPENDENT REVIEW.