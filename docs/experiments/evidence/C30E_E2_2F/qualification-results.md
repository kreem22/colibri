# E2.2f independent standalone qualification results

## Scope and proposed disposition

This is an independent, bounded qualification of accepted E2.2e implementation
revision `b9a2d250a3f3afe553c8234be23ed2fa6191007a`, exercised from checkout
`adda8f165ea199f8f7a25169798f71514e5cd49d`. It is not a production observer
integration, E2.3 authorization, or claim of exhaustive correctness.

**Proposed E2.2f disposition: PASS within the tested standalone-validator
scope, pending independent review.** No substantive validator defect was
reproduced in the planned matrix or bounded campaigns. This proposal is not
an independent acceptance decision. `analysis_eligibility` remained UNKNOWN,
including on complete reports.

## Independent six-dimension challenge

The pre-execution expected-disposition matrix is `qualification-matrix.md`.
The standalone harness uses independent expected identities, scopes,
counterexamples, and report invariants; it does not simply reproduce
validator branch logic. The final normal run and the final fail-fast
ASan/UBSan run each report **235 checks, 0 failures** across these groups:

| Matrix IDs / retained obligation | Result |
|---|---|
| POS-1/2; report/finding/mask invariants; terminal diagnostic-capacity boundary | Pass; `positive-and-diagnostic-boundaries`, `empty-and-removed-observation` |
| ID-1/2/3; SQ-1/2: identical/conflicting/ambiguous identities, missing expectations, equal-count identity mismatch, producer order and sequence gaps | Pass; `identity-and-sequence`, `empty-and-removed-observation` |
| ACC-1/3: E1-E4 independent discrepancies, simultaneous violations, checked arithmetic and UINT64 boundaries; E5 full-width epoch, mismatch, overflow and applicability | Pass; `equations-provenance-and-epochs` |
| LS-1/2; ACC-2; SNAP-1: distinct loss categories, control-counter exclusion, balanced but incomplete evidence, provenance, capture coherence, wrap authority, FINAL/QUIESCENT/LIVE, complete/subset/unknown footage | Pass; `loss-category-separation`, `equations-provenance-and-epochs`, `snapshot-and-footage-scope` |
| REC-3; REL-1/2; CLK-1/2: cumulative evidence beyond ring capacity; relationship DAG, cycle, missing endpoint and inferred edge; direct/optional/required/inferred clock evidence | Pass; `snapshot-and-footage-scope`, `relationship-and-clock` |
| GATE-1/2; API-1; BOUND-1: disabled accounting and required-dimension resistance, malformed API inputs, bounded-probe exhaustion, allocation failure and terminal-finding truncation | Pass; `equations-provenance-and-epochs`, `malformed-api-input`, `bounded-probe-exhaustion`; allocation sweeps separately |
| REC-1/2; BIND-1: actual accepted-recorder event, post-shutdown manifest/stats, event removal, historical binding amendments | Pass; `recorder-integration-run.log`, `evidence-integrity-amendment.md` |

Both runs checked global consistency among API status, classification,
completeness flag, positive terminal finding, evaluated/interrupted/
unqualified masks, aggregate validity, and UNKNOWN analysis eligibility.
The exact output and exit statuses are retained in the corresponding
`independent-*-run.log` and `.status` files.

## Accepted-recorder integration

The unchanged recorder generated a controlled nonempty event. After producer
retirement, collector unbind, and shutdown, the harness copied the actual
manifest and FINAL stats and validated the collected event using an
independently declared expectation. Manifest output: structure size 120,
schema v1 (`c30e-cctv/v1`), 2 registry slots, ring capacity 8, aggregate
capacity 16 events / 8,480 bytes, and 134,217,728-byte budget. FINAL stats
reported attempted/accepted/committed/collected = 1/1/1/1 and registrations
1/1. The actual evidence was `COMPLETE_FOR_PROFILE`; all six implemented
dimensions were evaluated and qualified, with eligibility UNKNOWN.

The harness then removed the collected event while retaining the expectation
and final counters. The result was incomplete, with one missing expectation
and one reconciliation contradiction. Normal and fail-fast ASan/UBSan runs
both passed. This independently demonstrates that a balanced final snapshot
cannot manufacture missing footage.

## Allocation failure and scratch

The allocator campaign injected failure at each of the 18 validator
allocation calls, one at a time. Every injected run returned an interrupted,
unqualified, non-complete report; after injection ended, the positive case
completed. Both normal and fail-fast ASan/UBSan campaigns passed.

Recalculated aggregate validator-controlled scratch payload is 62,980,096
bytes (60.062500 MiB), below the 67,108,864-byte (64 MiB) limit. This is
aggregate allocated payload, not peak resident memory.

## Evidence, boundaries, and remaining obligations

- The original M4 evidence manifest verified all 86 retained entries. Its
  missing public-header binding and manifest executable-path discrepancy are
  documented, not edited. E2.2f adds a supplemental exact header/source/
  executable binding and a fresh recorder-to-validator compatibility run;
  details are in `evidence-integrity-amendment.md`. E2.2f `SHA256SUMS`
  covers and verifies all 63 retained artifacts, excluding only the manifest
  itself to avoid a self-referential digest; its exact digest is recorded in
  the authoritative handover.
- Accepted validator source and header hashes match the accepted revision.
  The recorder sources and frozen E1 production files are unchanged at their
  accepted revisions; see `source-bindings.sha256` and
  `protected-source-identity.txt`.
- ASan and UBSan were run with fail-fast settings. Leak detection was
  explicitly disabled (`detect_leaks=0`); no leak-detection qualification is
  claimed.
- Harness-development failures and corrected test-fixture assumptions are
  retained and indexed in `harness-development-failures.md`; they did not
  reproduce as validator defects.
- The result is bounded to the versioned standalone interfaces and tested
  evidence cases. It does not qualify production observer integration,
  live services/GPU behavior, unbounded fuzzing, or E2.3.

No validator or recorder production source was changed.
