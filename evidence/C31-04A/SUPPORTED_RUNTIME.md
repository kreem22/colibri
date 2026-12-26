# C31-04A supported acquisition runtime envelope

## Historical live configuration

The inspected reference launch is the published C31-02B launch:
`evidence/C31-02B/LAUNCH/identity.json`, `commands.json`, and `gateway.log`.
It used the Qwen3.6 Colibri GGUF model, one local gateway, `COLI_KV_SLOTS=1`,
`OMP_NUM_THREADS=6`, `Q36_MTP=0`, `COLI_PROMPT_CACHE=0`, and
`COLI_C31_OPPORTUNITY_OBS=1`. The measured client issues its five requests in
serial loops (`PRE-C31-06/benchmark_client.py`). The server's
`GenerationScheduler` receives `kv_slots` as capacity and admits a request
only while a free slot exists; with capacity 1, a second request can wait but
cannot concurrently execute in the engine.

The reference launch did not set `PILOT`, `Q36_HYBRID_GB`, or
`Q36_GQ_ZC`. In `c/qwen36.c`, `g_pilot` defaults to 0, `hybrid_hot_n` starts
at 0 and only becomes positive for a positive `Q36_HYBRID_GB`, and
`Q36_GQ_ZC` defaults to 1. The historical log reports layer-0 gate/up
`IQ2_XXS` and down `IQ3_XXS`, with no interleaved-row suffix. Thus the
observed launch used the file-row GGUF representation and the default
zero-copy mapping path; it did not exercise hybrid expert copies. The same
startup log resolves `pilot=0`, `hot=0`, and reports the source GGUF as one
file with 753 native tensors and no conversion. The historical campaign runner
constructs the child environment from only `HOME`, `PATH`, `TMPDIR`, `LANG`,
and `LC_ALL` plus its listed fixed values, so these experiment variables were
not inherited invisibly from the invoking shell.

## Why reservations are scoped to this envelope

`c31_acquire_pair_attempt` and the observer's first-failure classifier now
refuse non-GGUF inputs, nonzero `g_pilot`, configured hybrid expert copies,
and GGUF experts whose held rows differ from their file rows. The path retains
the existing exact quantization, row-byte, kernel, width, phase, worker-budget,
and scratch checks. The final acquired slots are still checked for the exact
expert identity, cache index, busy hold, and all three weight pointers before
dispatch. Unsupported configurations fall back to canonical execution with
the `unsupported_runtime_envelope` refusal reason.

The expert-fetch PILOT producer queues only when `g_pilot > 0`; prefill queue
production is likewise gated by `g_pilot`. The reference configuration leaves
`PILOT` unset and startup resolves it to 0, so those producers do not enqueue
expert identities during this run. Under the one-slot scheduler and serial benchmark client, another
inference request cannot execute concurrently with the request holding the
acquisition reservation. The admission predicate independently refuses either
pair expert if it is already queued and refuses any in-flight loading slot.
Cache index changes and reservation rollback occur under `g_pilot_mx`; busy
holds keep acquired slots out of victim selection.

This is a bounded single-holder argument, not general race-freedom. Multiple
engine processes, routes that bypass the one-slot scheduler, concurrent
holders, enabled PILOT, hybrid promotion, GPU/tier activity, and transformed
interleaved GGUF rows are not qualified here. The runtime guards and existing
admission checks intentionally refuse known unsupported settings rather than
extending the acquisition mechanism.

## Packed and allocation representations

The historical model is a Colibri-container GGUF. Its expert gate/up/down
tensors remain separate logical matrices, and the reported types match the
acquisition kernel contract. `gguf_expert_ilv` detects a held representation
that was transformed from the tensor rows; such a representation is refused.
The GGUF zero-copy path maps read-only file bytes and does not allocate per-slot
expert weights. The copy path allocates slot storage and is separately
qualified with `Q36_GQ_ZC=0`; the historical default zero-copy path is
qualified with `Q36_GQ_ZC=1`. The allocation-failure control is explicitly
skipped for zero-copy because it performs no per-slot allocation.

The hybrid `Q36_HYBRID_GB` path makes expert copies and is outside this
envelope. A nonzero `hybrid_hot_n` is refused before reservation. Interleaved
GGUF slot allocation is likewise outside the envelope and refused before any
cache preparation.
