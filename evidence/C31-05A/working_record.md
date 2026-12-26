# C31-05A Working Record

## Identity and implementation

- Repository: `kreem22/colibri`
- Branch: `exp/c31-01-cooperative-prefill`
- Authorized baseline: `eca59439635210c42d53e716e35d756515b4b96a`
- Implementation commit: `62dfc385e9d6690ca3936b955478874c4a9e38c4`
- Policy: unset retains prefix-only behavior; `COLI_C31_PAIR_POLICY=adjacent` requires both `COLI_C31_DRY=1` and `COLI_C31_ACQUIRE=1`. Invalid policy values conservatively keep canonical execution.
- Execution: first structurally compatible adjacent pair of nonempty groups in canonical expert order; preceding groups execute first, acquisition is deferred until the selected position, and subsequent groups execute canonically after completion. One attempt maximum; refusal does not try a later pair.
- Existing widths 8–16, quantization/integer-kernel contract, runtime restrictions, cache ownership, reservation, cleanup, and dispatch contracts remain in force.

## Qualification and participation

The committed implementation passed the normal and fail-fast ASan/UBSan matrix for the three preserved acquisition suites and expanded R1 suite. All R1 checks passed, including actual completed work with absent experts, byte-identical canonical output, exact accumulation order, single attempt, refusal and post-dispatch handling, and cache/ownership conservation. Details and raw records are in `qualification.md` and `qualification/raw/`.

The opportunity reconciliation reproduced 240 snapshots, 3 first-prefix-compatible snapshots, 206 with any structurally compatible adjacent pair, and 203 additional later-pair snapshots. These counts are hypothetical and not runtime eligibility.

The measurement supplement corrects two Arm A natural-decode transcription errors and reports all five Arm B decode observations. The original C31-04B materials were not edited. No performance qualification is established.

## Resource and review status

- Real-model launches consumed: 0.
- Metal dispatches consumed: 0.
- Protected refs were read and matched the supplied protected revisions before evidence publication.
- The task is not self-accepted. Stop for independent review; R3 remains STOPPED.
- Archive destination: `~/colibri/Colibri-Research-Archive/C31-05A/`.
- The evidence SHA256SUMS file is generated and verified after all evidence files are final; see the append-only handover for its verification result.
