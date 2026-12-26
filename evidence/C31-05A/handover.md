# C31-05A Handover

## Append 1 — Implementation and qualification publication

Implementation commit: `62dfc385e9d6690ca3936b955478874c4a9e38c4`.

The adjacent experimental policy is opt-in only, requires both existing C31 gates, and preserves prefix-only behavior when unset. It selects the earliest structurally compatible consecutive nonempty groups, delays acquisition until their canonical execution position, executes every other group canonically, and allows no later retry after refusal. Completed acquisition participation is counted at successful completion.

The original C31-02B observation set reconciles to 240 complete snapshots, 3 prefix-compatible snapshots, 206 snapshots with any compatible adjacent pair, 203 later-only snapshots, and 1,223 pair instances. Structural opportunities do not establish runtime eligibility.

Normal and fail-fast ASan/UBSan qualification passed for the preserved and expanded file-backed suites. Adjacent positive controls exercised actual `moe_gq_run` cooperative completion, including acquired experts; canonical output was byte-identical and accumulation order and cache ownership were conserved. Existing fixture skips are documented in `qualification.md`.

The supplemental decode reconciliation corrects Arm A `req-04-natural` and `req-05-natural` transcriptions and reports all five Arm B decode observations. Original C31-04B evidence remains unchanged; performance qualification is not established.

The evidence SHA256SUMS was verified against every published file after archive copy. The C31-05A archive and in-repository evidence use the same file set. Implementation and evidence are separate commits.

**STOP FOR INDEPENDENT REVIEW. This work is not self-accepted. R3 remains STOPPED.**
