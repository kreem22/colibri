# PRE-C31-12A: opt-in real expert demand observation

This is observation only, not a workforce policy. Default behavior and the
phase-worker prototype are unchanged. No model run is authorized by this change.

## Usage and supported scope

Set `COLI_EXPERT_DEMAND_OBS=1` before starting the experimental CPU-only Qwen3.6
engine. Unset, `0`, and other values disable it. The setting is read once at
startup; disabled request/expert hooks do not mutate aggregate storage, allocate,
format, print, synchronize or change workers.

The supported profile is serial single-slot chat (`serve_one`) or CLI
`generate`, MTP off, CPU GGUF/GQ experts. Multiplexing, MTP, DECIDE, and
accelerated/qpack builds report an unsupported/incomplete scope instead of
combining requests or inferring CPU execution from quantization eligibility.
Other entrypoints (e.g. segment adapters, teacher-forced diagnostic drivers)
are not observation scopes. Dense layers are not routed expert tasks.

One aggregate JSON line prefixed `[expert-demand-obs]` is written to stderr at
the request boundary, never inside expert loops. Lines correspond to serial
request order; no prompt, token, request ID, routing ID, gate value, weight or
address is logged. The offline reader must require a complete line for each
expected request. A process crash/termination can leave a missing/partial line,
which is not a complete observation.

## Units and source boundaries

* `S` is the actual main-trunk forward width at `step_ex_control`. Its histogram
  is updated **once per invocation**, not once per layer.
* `calls` and `layer_calls` count completed routed expert stages by layer.
* `n` is one nonempty counting-sort expert group's row count,
  `cnt[e+1]-cnt[e]`, inside `moe_gq_run`; it is **not** `S`.
* Specialized `moe_gq_decode` success is a distinct path: it performs one
  one-row expert task per nonnegative selection, not a grouped batch. Its
  tasks are separate from grouped histograms through the shape's `path`.
* `valid_pairs` is independently counted from the actual `idx` array:
  `0 <= idx[r] < E`. Negative selections are excluded; out-of-range IDs flag
  invalid observation. This does not repair invalid engine inputs.
* Zero gate weights with valid IDs still incur computation and are counted.
  Router degradation can replace an invalid selection with a valid zero-weight
  ID, and can duplicate IDs. Do not infer unique routes or `n <= S` universally.

Phase is set at explicit prefill, ordinary decode and speculative-verification
boundaries, independently of optional performance instrumentation and row
width. A one-row prefill remains prefill even when it takes specialized
execution. Unknown phases, decode width other than 1, or verification width
outside 2..8 are incomplete, not silently relabelled.

The committed limits are `Q36_SPEC_ROWS=8`, `Q36_SPEC_SNAPS=7`;
lookup drafts are 1..7, MTP depth 0 (auto) or 1..7, and verify `S=k+1<=8`.
The generic gate's `SPEC_MAX_DRAFTS=8` is not this engine's verify width.

## Schema 2

`phase_names`, `path_names`, and `cpu_branch_names` define array indexing.
`phases` contains prefill/decode/verify:

* Forward count, sum/min/max `S`, and exact width buckets 1..64 plus `>64`.
* Completed layer calls, per-layer calls, route slots/valid/excluded pairs.
* General-grouped calls, available expert slots, empty groups and path counts.
* Demand groups/tasks, exact total rows, min/max `n`, row histogram, and
  independent exact `overflow_rows` for groups wider than 64.

`shapes` joins **the same row histogram** to the actual caller path, CPU
branch, exact held quantization type triple, `D`, `I`, layer-index bitset and
extra-transform flags. Paths are specialized, grouped (`S>1`), declined decode
fallback (`S=1`), and forced general path (`GQ_NODECODE=1`).
CPU branches distinguish `gq_matmul2_act` gate/up + `gq_matmul` down calls,
generic gate/up calls, int8 idot, and specialized decode loops.

Flags: 1 gate scaling; 2 up scaling; 4 down scaling; 8 post-normalization;
16 interleaved held weights; 32 down integer eligibility. Types are the numeric
`GQ_*` enum values from `ggml_quants.h`. Neither CPU eligibility nor a caller
function name proves an unobserved inner execution path.

**Synthetic correspondence:** prior n=6/64 benchmarks correspond to the general
CPU expert body calling IQ2_XXS gate/up (`D=2048, I=512`) and IQ3_XXS down, not
specialized decode. Matching type/dimension/branch/transform records identify
body-call-compatible candidate work. The observer does not time tasks or
instrument `gq_matmul`'s internal allocation-failure fallback; it must not
certify exact inner-kernel execution or predict end-to-end gains.

## Bounds and conservation

Storage is static: 63,072 bytes on the qualified arm64 build, at most 128 layer
indices and 32 joint shape/path keys per request. No observer allocation per
call/group. All aggregate additions saturate on overflow and set sticky error
bits. Storage exhaustion is incomplete; there is no silent eviction.
Enabled work adds a route scan and at most 32 shape comparisons per expert
group. No thread pools, locks, atomics, barriers or worker-ICV changes are added.
Report formatting is bounded (conservative maximum below 256 KiB per line),
but uses stdio only outside computational loops.

For complete supported observations:

* Sum of recorded task rows equals independent valid routed pairs.
* Valid + excluded pairs equals actual route slots.
* For each completed general call, sum of `n` equals `cnt[E]` and valid pairs.
  General-group count + empty groups equals general expert slots.
* Exact histogram weighted rows + exact overflow rows equals total rows;
  histogram group counts equal group/task counts.
* Each expected routed layer is observed once per main-trunk forward.
* Joint shape/phase rows and groups sum to phase demand totals.

The engine checks per-call rows and expected layer visits. Model-free
qualification independently checks exported histogram/shape conservation.
`complete=false` if any error is present. Bit mask: 1 counter overflow,
2 bad phase/width, 4 invalid shape, 8 capacity, 16 conservation, 32 unsupported
profile/path, 64 lifecycle, 128 aborted forward, 256 invalid route.
No output or a missing request report is not evidence of zero demand.

## Model-free tests

`c/tests/test_expert_demand_obs.c` covers disabled storage identity, exact
buckets 1..64 and overflow, two-layer versus forward units, empty/excluded
routes, phase/reset isolation, missing groups/layers, bad phase/route,
abort, bounded-capacity refusal, saturation and deterministic reports.

`c/tests/test_expert_demand_engine.c` includes the real CPU engine without
invoking its main. Its in-memory fixture provisions valid 256-block dimensions,
quantized bytes and **float** route weights. Separate fresh processes exercise
grouped, specialized, actual declined fallback, idot, and generic paths.
Off/on outputs must be byte-equal, finite and nonzero. Additional checks cover
65-row overflow, negative selections, width-8 verification, one-row prefill,
request reset and unsupported mux/MTP scopes.

The qualification archive contains exact build commands, deterministic output
comparisons, address/undefined sanitizer runs and resource observations. This is
not real-model validation; PRE-C31-12B requires separate authorization.
