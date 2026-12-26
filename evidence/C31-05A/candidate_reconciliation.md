# C31-05A Candidate Reconciliation

The original C31-02B launch observations were re-read without modifying them. The strict reconciliation is saved as `reconciliation/candidate_reconciliation.json`; its input was `evidence/C31-02B/LAUNCH/gateway.log`.

| Measure | Count |
|---|---:|
| Complete snapshots | 240 |
| Dropped, truncated, or incomplete snapshots | 0 |
| Snapshots with a compatible first-prefix pair | 3 |
| Compatible first-prefix pair instances | 3 |
| Snapshots with any compatible adjacent pair | 206 |
| Additional later-pair snapshots | 203 |
| Compatible adjacent pair instances across all snapshots | 1,223 |

Groups are the nonempty expert groups in canonical expert order. A structural pair consists of consecutive nonempty groups, both widths 8–16 inclusive, with the observed IQ2_XXS/IQ2_XXS/IQ3_XXS quantization family and integer-kernel contract passing. The 1,223 value counts pair instances; 206 and 203 count snapshots.

These are hypothetical structural opportunities only. They do not establish cache residency, the runtime envelope, acquisition eligibility, dispatch completion, or performance.

The original gateway log SHA256 is recorded in `reconciliation/source_sha256.txt`; its C31-02B checksum set was verified before this reconciliation.
