# E2.3c1-M5B — Live Qwen Computational Camera Qualification (working record)

## Status

**BLOCKED — qualification not established. STOP for independent review.**
Exactly four full model-launch attempts were used. One OFF request and the final
debugger-assisted ON request completed real Qwen inference with identical output
bytes, but actual Metal engagement was zero and the finalized recorder evidence
was not extracted. No frozen-validator classification, production OFF/ON timing
comparison, real GPU lifecycle or M5B acceptance is claimed. No self-acceptance,
optimization, M5B continuation, or C31. Critical-path eligibility: UNKNOWN.
Recoverable-time eligibility: UNKNOWN.

## Baseline and orientation

Local HEAD, `fork/feature-C30E-CCTV` and actual remote HEAD were all
`5eae4837c78179f91738c5aecbe7f4258d7982dd`. The assignment supplies independent
M0–M5A acceptance and closes M5A publication-scope verification; none was
reopened. Handover §§51–53, installation contract through §0M5A, the serving
protocol, M5A harness/working record/evidence and the actual Qwen serving/camera
lifecycle were inspected. The initial worktree had only unrelated pre-existing
untracked artifacts.

## Model, build and resource profile

The existing canonical Qwen3.6-35B-A3B UD-IQ2_XXS linked GGUF container was used
without download, conversion, duplication or modification. GGUF: 11,819,399,456
bytes, SHA256 `627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203`.
Config: 40 layers (30 DeltaNet/10 full attention), 256 routed experts, top-8,
MoE intermediate 512, hidden 2048, vocabulary 248320. Tokenizer SHA256 is
`aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10`.

Production build command:
`make qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1`.
Executable SHA256 `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`;
backend object SHA256 `e4c77e3e2421d9736ead5a329d488bed7e8ffc19674361eb16482a9ccb9a65d1`.
Effective definitions and real Metal/framework linkage are in `build-config.txt`
and `source-sha256.txt`.

Host: Apple M4, 16 GiB unified memory, 10 CPU cores. Initial memory-pressure
report was 56% free, with swap already in use and 22 GiB disk available. No
existing inference service was found or touched. The bounded profile used one
slot, `Q36_MAXT=64`, prompt cache off, MTP off, no qpack/image/other accelerator,
six OpenMP workers, one expert cache slot per layer and one request per fresh
process. Prompt: `M5B synthetic qualification: answer with the word ready.`
(56 bytes, 12 accepted prompt tokens); maximum two generated tokens;
temperature 0, top_p 1. Load/request timeouts were 300/180 seconds; the debugger
arm had a 600-second outer bound. Only owned process groups were cleaned.

## Four-launch record and raw observations

| Attempt | Result | Consequence |
|---|---|---|
| `off-timed` | 300 s load timeout before READY | Auto cache announced 3.4 GB; request never submitted; owned process cleaned. Subsequent arms bounded cache to one slot/layer. |
| `off-timed-2` | OFF inference exit 0 | Load 3.390904 s, TTFT 2.018190 s, request 2.502338 s, two tokens, output `0a0a3c7468696e6b3e`. |
| `on-timed` | 300 s load timeout before READY | Request never submitted; owned process cleaned. No comparable ON timing arm. |
| `on-evidence` | ON inference completed under LLDB | Output bytes equal OFF. Final extraction callback failed; E1 reports CPU-only IQ2 and zero GPU submission. Launch budget exhausted. |

The final ON protocol's own `DONE` reports prefill 2.011069 s and one decode
engine token; these debugger-arm measurements are diagnostic-only and excluded
from production OFF/ON overhead comparison. No throughput, statistically
established overhead or recoverable-time claim follows.

## Evidence extraction route and defect

A minimal qualification-only LLDB route was implemented without protected source
changes: breakpoint the genuine public
`c30e_cctv_capture_evidence_release` entry after stdin EOF, read `x0` and the
bounded evidence/event allocations, and write raw copies without inferior calls,
writes, allocation or event fabrication. This preserves model initialization,
serve selection/admission, inference, finalization and release. It runs after
request completion and is excluded from timed comparison.

During the only debugger-assisted model launch, the callback reached the correct
release boundary but failed with `NameError: lldb is not defined`; the process
then exited without an immutable copy. The tooling now includes the missing
`import lldb`, and a no-model LLDB import check passes. **The corrected callback
has not been exercised against model evidence and must not be represented as a
successful extraction.**

## Actual inference, Metal and noninterference findings

The successful OFF and debugger ON requests both generated two tokens with bytes
`0a0a3c7468696e6b3e`. This is only an output-byte observation, not full model/KV/
recurrent-state equivalence. No independently available full-state witness was
produced.

The ON stderr explicitly says the IQ2 expert path is off pending zero-copy gate/
up registration. E1 accounting reports 2,345 operations, prefill CPU units
3,833,856 and decode CPU units 319,488, with GPU submitted/completed/published/
consumed all zero in both phases. Therefore no real Metal GPU command was
submitted by this workload; GEMV and MULTI are both **unobserved** on the real
inference path. No workload change or extra launch was made to manufacture a
positive result. Request selection/admission and CPU lifecycle footage cannot be
reported from immutable evidence because extraction failed; only protocol-level
request acceptance/completion is established.

## Capacity, validator, exclusions and limits

The accepted bounds remain 805 CPU + 160 GPU = 965 planned events, 16 admitted
GPU commands per eligible forward, at most two eligible forwards, 1024 physical /
1023 usable ring slots, single producer, reserved terminal capacity and one
64 MiB aggregate allocation ceiling. No final allocation fields are available;
no capacity or clean-closure claim is made.

Frozen-validator status: **UNAVAILABLE — immutable finalized recorder evidence
was not obtained.** There is no API invocation, classification, qualified
dimension count or COMPLETE_FOR_PROFILE claim. Whole-request coverage, command
settlement and observation closure are likewise unqualified. GPU device-side
intervals, qualified clock error, SCHEDULED, per-dispatch MULTI chains, parented
per-command fallback TASK records, caller-provenance authentication and async
MoE observation remain UNAVAILABLE; trunk IQ2 projection remains T=0.

## Evidence and next safe action

Scoped evidence: `docs/experiments/evidence/C30E_E2_3C1_M5B/run-20261217T164906Z`.
It preserves all four attempts, exact requests/configurations, protocol/stderr/
LLDB logs, source/model/build bindings, offline reconciliation and SHA256 manifest.
No historical evidence or protected production file changed. No broad M4/M5A
campaign was repeated. Offline checks prove only that the recorded blocker and
matching output bytes are internally consistent.

Next safe action: independent review. Any further model launch, actual Metal
registration experiment, or validation of the corrected extraction callback
requires separate authorization. No M5B acceptance, optimization or C31.
