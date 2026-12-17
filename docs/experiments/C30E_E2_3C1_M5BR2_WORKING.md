# E2.3c1-M5BR2 — Qualification Closure

## Status

**EXECUTOR-REPORTED QUALIFICATION CLOSURE WITH DECLARED PROVENANCE LIMITS.
STOP for independent review. No self-acceptance.** F01 is closed with a precise
remaining independence limitation; F02 passed all mandatory model-free controls.
Exactly two additional model launches produced a matched direct-driver OFF/ON
pair. Both completed two generated tokens with identical output bytes and
identical E1 accounting. Token identities and full numerical/KV/recurrent-state
equivalence remain UNAVAILABLE. One pair does not establish statistically
reliable production overhead. Critical-path and recoverable-time eligibility:
UNKNOWN.

## Baseline and authorized publication scope

Before changes, local HEAD and `fork/feature-C30E-CCTV` were both
`b18eab13a9e3806385de21281d911424ba759000`; `git ls-remote fork` independently
returned the same actual remote HEAD. Only unrelated pre-existing untracked
artifacts were present and were preserved.

Declared paths before implementation:

- `c/tests/run_c30e_cctv_m5b.py` — focused direct protocol driver correction.
- `c/tests/test_c30e_cctv_m5br2_protocol.py` — synthetic protocol controls.
- `c/tests/validate_c30e_cctv_m5br2.c` — 889-event provenance audit and negative controls.
- `c/tests/validate_c30e_cctv_m5br2_fixture.c` — independent 17-event model-free plan.
- `docs/experiments/C30E_E2_3C1_M5BR2_WORKING.md` — this record.
- `docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md` — append-only §0M5BR2.
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` — append-only next entry.
- `docs/experiments/evidence/C30E_E2_3C1_M5BR2/run-20261217T215734Z/` — scoped evidence.

Production sources, Makefile, Metal backend, adapter, recorder, frozen validator,
schema, model files and accepted historical evidence were not modified.

## Binding invariants

The 805 CPU + 160 GPU = 965 planned-event allocation is preserved: 726
computational TASK events, three request lifecycle records, 76 reserved C30d
slots and 160 GPU events. The command cap is 16 per eligible forward, at most
two eligible forwards. The ring remains 1,024 physical / 1,023 usable slots,
with one producer, reserved terminal capacity and one 64 MiB aggregate ceiling.
No whole-request coverage, critical-path or recoverable-time claim is made.

## F01 — validator expectation provenance

### Preserved iterations and final classification

All six historical iterations were inspected without rerunning a model:

| Iteration | Preserved result |
|---|---|
| r1 | INVALID; 63 unqualified; 2,048 retained findings |
| r2 | INVALID; 63 unqualified; 2,048 retained findings |
| r3 | INVALID; 9 unqualified; 815 findings |
| r4 | INDETERMINATE; 1 unqualified; 811 findings |
| r5 | INDETERMINATE; 1 unqualified; 349 findings |
| r6 | COMPLETE_FOR_PROFILE; 0 unqualified; 329 findings |

Those logs record plan corrections, not six independent production executions.
The accepted r6 observation was not rerun merely for confirmation.

### Independently source-predictable properties

The following expectation dimensions are derived from source and the fixed
request profile, not from observed footage:

- `c/qwen36.c:3923-3925,5194-5207` binds the supported 40-layer interleaved
  topology (Attention at 3,7,...,39; DeltaNet elsewhere). Camera placement at
  `qwen36.c:10210-10407` constructs layer, operation and MoE envelopes at actual
  call boundaries. `qwen36.c:10701` and `:10932` bind forward entry to the main
  prefill/decode path.
- `c/c30e_cctv_capture.c:594-608` allocates request sequence 1, forward scope 2
  and request TASK 3. `:1048-1083` allocates monotonically increasing envelope
  task identities. `:1916-2013` limits admission to two forwards and binds the
  second forward scope. `:2016-2048` enforces 40 layers, topology and the
  per-forward envelope budget.
- Each forward has 121 tasks (forward + 40 × layer/MoE/operation), each with
  three records, hence 363 events. Two forwards have 726 TASK events and 242
  parent relationships. Three request lifecycle records produce 729 TASK events.
  The first operation in each forward can admit at most 16 GPU commands
  (`qwen36.c:9232,9390-9417`; `c30e_cctv_capture.h:338-339`), each with at most
  five events, for a maximum 160 GPU events. The realized bounded plan is
  729 + 160 = 889 events.
- Request TASK 3; forward tasks 4 and 142; first-layer task bases 5 and 143.
  Each first operation consumes 16 command identities plus three envelope
  identities, so the next layer is +19; subsequent layers consume three IDs.
  Forward scopes are 2 and 141. Parent plans are forward→request, layer→forward,
  MoE/operation→layer, with 1 + 40 × 3 = 121 edges per forward.
- Backend synchronization and publication are source-bound at
  `c/backend_metal.mm:2896-2919` and `:3196-3214`; adapter command capacity and
  settlement are bounded at `c/c30e_cctv_capture.c:1122-1193,1434+`.
  Single-producer ordering and complete settlement are independently checkable
  properties, not timing claims.

The arithmetic is 3 request + 2 × (363 TASK + 80 GPU) = 889 events and
2 × 121 = 242 expected parents.

### Data-dependent execution facts and honest limit

The exact realized route (prefill four GEMV, three MULTI, nine GEMV; decode
sixteen GEMV), the fact that both forwards reach the cap, and the exact
GEMV-pair versus immediate-MULTI settlement order depend on the model/request
execution route. Static source bounds their possible admission and lifecycle,
but this assignment did not independently compute model routing. These facts
are therefore retained as request/model-route-bound execution facts and **not**
declared independently predicted. The 889-event plan uses those preserved facts
only to test the frozen validator; it does not convert them into independent
provenance.

Accordingly `f01/positive.log` intentionally clears expectation, task-existence
and relationship independence assertions. The unchanged validator reports:

```
api=OK class=INDETERMINATE dims=63 unqualified=9 implemented_valid=0 complete=0 findings=332
```

Mask 9 is IDENTITY | RELATIONSHIP. The structural plan is accepted far enough
to expose the provenance limitation; there is no COMPLETE_FOR_PROFILE claim for
this mixed-provenance 889-event plan. This supersedes no accepted historical
observation and modifies no frozen source.

### Independent model-free fixture and byte equivalence

The 17-event fixture plan is independently predictable from the scenario:
request records 3,3; forward 4; layer 5; MoE 6; one five-stage GPU chain;
terminal records 6,6,5,5,4,4,3; parents 4→3, 5→4, 6→5. The frozen validator
run directly on `model-free-extraction-r5/extracted` reports
`COMPLETE_FOR_PROFILE`, 63 dimensions, zero unqualified
(`f01/model-free-fixture.log`).

`manifest.bin`, `stats.bin` and `events.bin` remain byte-identical between
extracted and fixture directories. Their Git blob IDs are respectively
`a5171fd52892d88adf35139c9b122757a3a6dddf`,
`b0e443dd8bf169438d92f920e77541c900a0b741`, and
`1e147c3c941f4db2e8435f251012fc95b00e55d5` (`f01/blob-identities.txt`).

### Negative controls

Against the same independently constructed 889-event expectation plan:

- `missing.log`: removed event → EXPECTED_MISSING, DESCRIPTIVE_INCOMPLETE.
- `task.log`: incorrect task identity → expectation conflict/missing detection.
- `parent.log`: incorrect parent → relationship/parent detection, INVALID.
- `order.log`: exchanged records → order/expectation detection, INVALID.
- `settlement.log`: removed CONSUMED with counters reconciled → EXPECTED_MISSING,
  DESCRIPTIVE_INCOMPLETE.

All five controls returned their intended explicit detection and did not
complete. No validator, schema, production source or historical evidence file
was changed.

## F02 — protocol-driver qualification

The driver now uses an unbuffered fd reader with an internal byte queue,
`select` deadlines and exact-length payload reads. A pipe read is never assumed
to return a complete line or payload. Every `os.read` is appended immediately to
`protocol.raw`; parsed records are flushed to `protocol.jsonl`, including on
failure. READY is required before STAT; request identities and DATA lengths are
validated. DONE captures generated bytes, token count and status. Shutdown is
bounded and only the owned process group is cleaned.

Twelve deterministic synthetic controls passed (`protocol-controls.log` and
`f02/`):

1. READY/STAT plus coalesced ACCEPT/DATA/DONE records in one write.
2. Byte-fragmented protocol lines and DATA payloads.
3. Delayed handshake, records and payload.
4. EOF before READY.
5. EOF after ACCEPT without DONE.
6. Truncated DATA payload.
7. Non-numeric DATA length.
8. Negative DATA length.
9. Wrong ACCEPT identity.
10. Wrong DATA identity.
11. Wrong DONE identity.
12. Missing DONE with bounded watchdog termination.

The two DATA payloads total nine bytes (`0a0a3c7468696e6b3e`), matching the
real request shape. Raw and parsed artifacts are preserved for every positive
and negative synthetic case. The initial test fixture itself had a missing
DATA terminator and was corrected before the successful campaign; it was a
harness error, not a production result.

## Mandatory prelaunch gate and resource identity

`prelaunch-gate.json` recorded PASS before launch: F01 limitation declared,
F02 passed, protected build/runtime unchanged, evidence preservation and a
two-launch budget established. After both launches the same gate rejects a
third attempt before engine creation (`launch-budget-negative.log`). Executable SHA256 is
`4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`.
Canonical GGUF size/SHA256 is 11,819,399,456 bytes /
`627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203`;
tokenizer SHA256 is
`aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10`.

The host had 39% system memory free and 17 GiB disk available. No competing
Qwen process existed. A separate 262 MiB embedding service was left untouched.
The matched profile retained one slot, 64-token context, at most two generated
tokens, six OpenMP workers, one expert cache slot per layer, prompt cache/MTP
off and the accepted genuine-Metal registration configuration.

## Bounded matched execution — exactly two launches

### Launch 1 — OFF

Direct protocol execution completed READY/STAT, ACCEPT, two DATA records and
DONE, exit 0. Generated bytes: `0a0a3c7468696e6b3e`; generated token count 2.
Load/TTFT/request/total observations: 1.752553 / 5.988571 / 10.066590 /
11.974129 seconds. Raw protocol (44,762 bytes), parsed records, request,
environment, result and stderr are retained in `off-metal/`.

### Launch 2 — ON

The same qualified direct driver completed with identical generated bytes and
count, exit 0. Load/TTFT/request/total observations: 1.419812 / 5.708851 /
9.158786 / 10.687628 seconds. Raw protocol (44,762 bytes), parsed records,
request, environment, result and stderr are retained in `on-metal/`.

`matched-comparison.json` establishes that the only recorded environment
difference is `C30E_CCTV` absent versus `1`. Both arms registered 78 ranges /
5,399,347,200 bytes. Their two E1 lines are byte-identical: prefill GPU units
3,833,856 and decode GPU units 319,488, with matching submitted/completed/
published/consumed accounting, 3,278 prefill and 624 decode actual commands,
zero fallback/discard/pending work. Output bytes also match the preserved
successful M5BR1 ON observation.

These are descriptive observations from one matched pair, not a statistically
reliable overhead estimate. The ON arm happened to be faster in this pair; no
causal speedup or recoverable time is claimed. Token identities were not
captured, so token identity equivalence is UNAVAILABLE despite byte/count
equality. Full numerical, KV-state and recurrent-state equivalence remains
UNAVAILABLE. Genuine camera extraction qualification uses the accepted M5BR1
889-event footage; no additional debugger-assisted launch was made.

## Remaining unavailable dimensions

GPU device intervals and qualified GPU/host clock error; SCHEDULED;
per-dispatch MULTI lifecycle chains; parented per-command CPU-fallback TASK
records; whole-request/full-profile coverage; caller-provenance authentication;
async MoE observation; token identities; full numerical/KV/recurrent-state
equivalence; independently predicted route-dependent 889-event GEMV/MULTI
ordering. Trunk IQ2 projection remains T=0. Critical-path and recoverable-time
eligibility remain UNKNOWN. No optimization or C31.

## Evidence and publication

Scoped evidence: `docs/experiments/evidence/C30E_E2_3C1_M5BR2/run-20261217T215734Z`.
It contains F01/F02 controls, validator logs, negative-control artifacts,
prelaunch gate, exact launch records, complete raw and parsed OFF/ON protocol,
E1 stderr, matched comparison, protected-path comparison and SHA256SUMS.
The manifest is intended for replay from an isolated committed-tree extraction.
No model weights, credentials, raw addresses or pointer-containing structures
are published. Historical evidence remains unchanged. STOP for independent
review.
