# C32-01A-R5D-R2-INT — Integration Handover

Assignment: C32-01A-R5D-R2-INT — Accepted Checkpoint Integration

## Integration

Target branch `exp/c31-01-cooperative-prefill` fast-forwarded to the
independently accepted checkpoint:

- source branch: `exp/c31-01-coop-prefill-C32-01A-R5D-R2-partial`
- source/target HEAD: `16a77b621920a3be3889a40abda6365a8696a55a`
- target entry HEAD (before FF): `1367ce90309d254fb9a289427db78463c4f9f681`
- fast-forward ancestry: valid (entry HEAD is an ancestor of checkpoint HEAD)
- no squash, rebase, force-push, or checkpoint-branch deletion
- checkpoint branch preserved at `16a77b62...`

## Executable identity continuity (verified)

- Production `c/qwen36`:
  `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1` — MATCH
- Experimental `c/build/c32-01a/qwen36-r5b-r5-experimental`:
  `29c22a9d61d02f8eb4f3e61e574d4572c495fa77f164efe443f57d00092bc2e0` — MATCH

## Corrected evidence manifest (verified from repository root)

- `docs/experiments/evidence/C32-01A-R5D-R2/SHA256SUMS.corrected`
- 797/797 entries OK, `sha256sum -c` exit 0
- working directory: `/Users/creemac/colibri/colibri`
- original defective `SHA256SUMS` preserved byte-identical (self-referential entry excluded from corrected coverage)

## Non-mutating C32-01B preflight (executed on integrated target branch)

- result: PASSED (exit 0)
- `live_campaign_initialized`: false
- `launches_consumed`: 0
- `future_launch_budget`: 4
- engine_sha256: `29c22a9d61d02f8eb4f3e61e574d4572c495fa77f164efe443f57d00092bc2e0`
- baseline: `a036cf89accdf82e32f6a2f403cd6aa349c41e31`
- no campaign initialization, model launch, Metal dispatch, or native regression rerun

## Administrative commit provenance-trailer exception (documented, not rewritten)

The administrative commit `16a77b62` ("admin: commit R2 fixture isolation test
and corrected checksum manifest") carries only a `Co-authored-by` trailer. It
does NOT carry the mandatory trailers required for new commits in this
assignment (Assignment, Engineering-Agent, Engineering-Model,
Engineering-Provider, Reasoning-Effort, Session-Mode, Review-Status). Per the
assignment instruction, that commit was NOT rewritten; the exception is
documented here.

This handover commit carries all mandatory trailers.

## Remaining limitations / readiness

- CCTV R3 remains STOPPED.
- Preflight passes on the integrated target branch; C32-01B remains
  unauthorized and uninitialized pending owner authorization.
- No merge, model launch, Metal dispatch, or live campaign initialization performed.
