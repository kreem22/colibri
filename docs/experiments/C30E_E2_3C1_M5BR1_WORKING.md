# E2.3c1-M5BR1 — Metal Runtime and Evidence Extraction Closure

## Status

**PARTIAL — genuine ON Metal inference and evidence extraction are qualified;
matched OFF protocol noninterference remains UNAVAILABLE. STOP for independent
review. No self-acceptance.** Exactly two model launches were consumed. The ON
frozen-validator result is COMPLETE_FOR_PROFILE; its expectation-independence
assertions remain subject to independent review. Critical-path eligibility:
UNKNOWN. Recoverable-time eligibility: UNKNOWN.

## Baseline

Local HEAD, `fork/feature-C30E-CCTV` and actual remote HEAD verified as
`1f38f5b036b0a792d85cd5d326db5d0dba6c8516`. Only unrelated pre-existing
untracked artifacts were present; they are preserved. M0–M5A acceptance and the
M5B blocked record are not reopened.

## Authorized file list (declared before implementation)

- `c/tests/m5b_lldb.py` — bounded safe extraction correction.
- `c/tests/m5b_layout.c` — extraction layout facts.
- `c/tests/run_c30e_cctv_m5b.py` — focused runtime configuration correction.
- `c/tests/run_c30e_cctv_m5b_lldb.py` — focused debugger runner correction.
- `c/tests/run_c30e_cctv_m5br1_extraction.py` — additive model-free extraction gate.
- `c/tests/verify_c30e_cctv_m5br1.py` — additive offline reconciliation/verifier.
- `c/tests/validate_c30e_cctv_m5br1.c` — additive frozen-validator driver with source-derived Qwen plan.
- `docs/experiments/C30E_E2_3C1_M5BR1_WORKING.md` — this record.
- `docs/experiments/C30E_E2_3C1_M_METAL_CAMERA_INSTALLATION_CONTRACT.md` — append-only §0M5BR1.
- `docs/sessions/COLIBRI_SESSION_HANDOVER.md` — append-only next entry.
- `docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-*` — one scoped new evidence bundle.

No production source, Makefile, backend, adapter, recorder, schema, validator,
model, historical evidence or accepted historical qualification tooling will be
modified. No third model launch is authorized.

## Binding invariants and unavailable dimensions

Preserve 805 CPU + 160 GPU = 965 planned events, 16 admitted GPU commands per
forward, at most two eligible forwards, 1024 physical / 1023 usable ring slots,
single producer, reserved terminal capacity and one 64 MiB aggregate ceiling.
GPU device intervals, qualified GPU/host clock error, SCHEDULED, per-dispatch
MULTI lifecycle chains, parented per-command CPU-fallback TASK records,
whole-request/full-profile coverage, caller-provenance authentication and async
MoE observation remain UNAVAILABLE. Trunk IQ2 projection remains T=0.

## Runtime source findings

`COLI_METAL_IQ2_XXS=1` initializes Metal but is insufficient for the default
zero-copy GGUF expert route. `Q36_GQ_ZC=1` selects the mapped route and
`COLI_METAL_IQ2_ZC_REG=1` permits bounded gate/up registration. Accepted runtime
documentation additionally binds `COLI_METAL_IQ2_XXS_BATCH=1` and
`COLI_METAL_IQ2_FUSE_GU=0`, with lookup/MTP/prompt cache off and alternative
backends, qpack, residency/untracked variants and forced paths excluded.
Registration requires successful `coli_metal_init`, valid 16 KiB-aligned expert
ranges bounded by `maxBufferLength`, and state/interval/failure evidence; a
request or environment variable alone is not proof of engagement.

## Model-free extraction qualification and prelaunch gate

The callback now exports only pointer-free manifest/stats/scope/event schema
records and explicit scalar metadata. It never exports the pointer-containing
evidence structure, process addresses or unrestricted memory. Initial failed
controls are preserved: the accepted M5A fixture had no release call; wrapper
experiments were abandoned without production changes; an ambiguous `validate`
breakpoint was rejected. The successful gate used the unique `m5a_audit` entry,
where finalized evidence exists before audit, frozen validation and teardown.

`model-free-extraction-r5` extracted 17 events. Manifest, stats and events are
byte-identical to the independently written M5A fixture records. Producer order,
one command identity and ENCODE/COMMIT/COMPLETED/PUBLISHED/CONSUMED matched;
quality/finalization/allocation checks passed. The unchanged fixture's frozen
validator reported COMPLETE_FOR_PROFILE (63 dimensions, zero unqualified).
Missing metadata, truncated events and malformed-family negative controls were
all rejected. Aggregate allocation bound: 1,581,712 bytes.

`prelaunch-gate.json` records PASS for exact production build/linkage, runtime
prerequisites, resource profile, model-free extraction, matched configurations,
watchdogs and model identity. A missing-gate negative control refused launch.
Both prior timeout logs end after resident-weight loading and before READY; the
first announced a 3.4 GB auto-cache, while the bounded second also timed out
under memory pressure. The exact blocking call remains UNRESOLVED; resource
correlation is not claimed as a proven sole cause.

## Actual model campaign (two launches, no third)

### Launch 1 — ON

The production single-slot stdin/stdout request completed two tokens with output
hex `0a0a3c7468696e6b3e`. Actual mapping/registration succeeded: 78 intervals,
5,399,347,200 bytes (5149.22 MiB), zero failures, `maxBufferLength` 9093.12 MiB.
E1 prefill GPU units were 3,833,856 and decode 319,488, with matching submitted/
completed/published/consumed accounting, zero CPU fallback/discards/pending work.
Prefill actual command count was 3,278 and decode 624; observation remained
bounded to 16 commands per eligible forward.

Corrected LLDB extraction succeeded at the genuine release entry: 889 drained
events, 889 attempts, zero refusals/loss/overflow/discard/cleanup failure, final
snapshot available. Aggregate allocation bound 1,581,712 bytes against 64 MiB;
recorder 524,432, sink 523,776, context 8,864, evidence 496 bytes. There were 32
admitted commands total (16 per forward), each with the full five-stage host-
observed lifecycle and consumed settlement. Actual labels: 29 GEMV and 3 MULTI;
GPU execution intervals, clock error and SCHEDULED were not fabricated.

The additive offline driver supplied an independent source/request-profile plan
for root, two forwards, 40 layers, sibling MoE/op envelopes, task/command IDs and
operation-kind settlement. After correcting plan mistakes while preserving all
failed validator logs, `validator-r6.log` reports API OK,
COMPLETE_FOR_PROFILE, 63 dimensions evaluated, zero unqualified, implemented
dimensions valid and completeness established. Operation-kind execution facts
are part of the plan; the declared expectation/provenance independence requires
independent review and is not self-accepted.

### Launch 2 — OFF

The matched OFF arm registered the same 78 ranges and its two E1 report lines are
byte-identical to ON: the same positive prefill/decode GPU units, commands,
settlement and zero fallback/pending work. However the Python driver used a
buffered stdout reader plus fd-level `select`; buffered data can make `select`
sleep even when a buffered DONE is available. The request watchdog fired and the
owned process was cleaned. DONE/output bytes were not preserved. The driver now
uses unbuffered stdout and preserves failure records, but **no third launch was
made**. OFF/ON generated-output/token comparison and timing comparison are
UNAVAILABLE. Identical E1 lines are computational accounting evidence, not full
numerical, KV-state or recurrent-state equivalence.

## Final scope and limitations

Evidence: `docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-20261217T180122Z`.
All success and failure controls, prelaunch records, exact configurations,
source/executable hashes, real evidence, validator iterations, negative controls,
reconciliation and SHA256 manifest are retained. No model weights, credentials,
raw addresses, pointer-containing structures or unrestricted memory dumps are
published. Historical evidence and protected production files are unchanged.

All prior unavailable dimensions remain unavailable. Observation is bounded,
not whole-request computational coverage; actual execution exceeded the 16-
command observation cap while already admitted commands settled. No optimization,
C31, statistically established overhead or recoverable-time claim is made.
Remaining blocker: matched OFF protocol output/timing was not captured and no
further launch is authorized. STOP for independent review.
