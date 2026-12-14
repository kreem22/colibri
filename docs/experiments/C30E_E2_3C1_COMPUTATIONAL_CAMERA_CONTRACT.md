# E2.3c1 — Computational Camera Contract and Event Budget

**Disposition:** architecture and budgeting proposal for independent review.
This document authorizes no implementation, build, model launch, production
execution, camera installation, recorder change, Metal enablement or
optimization.

**Accepted predecessor:** E2.3b2 is independently accepted within its
restricted offline CPU integration scope at
`0872d004805b0fd730783bfa5a9d8788d81485bd`: 76/76 campaign steps passed,
23/23 normal and sanitized execution scenarios passed, 103/103 committed
manifest entries verified, and protected recorder, validator, adapter,
inference-kernel, Metal and user-binary components were unchanged.

**Architectural baseline:** reuse the accepted C2-C6 placement architecture
in `C30E_E2_3_PRODUCTION_OBSERVER_INTEGRATION_PLAN.md`. The checked Qwen
source has 40 layers: 10 full-attention layers and 30 DeltaNet layers. C30d
has 19 named regions, and its worker summaries are emitted by the serving
thread. The recorder remains one producer, one collector, one terminal drain,
fixed preallocation, a 1,024-slot physical ring with 1,023 usable events for
this profile, and a 64 MiB aggregate capture ceiling.

## 1. Smallest typed adapter extension

The generic adapter should add only fixed-size, run-local context and typed
translation helpers. It must preserve the existing recorder lifecycle API and
must not add a raw payload escape hatch, per-event allocation, worker-owned
recorder, callback queue, new synchronization, or production-owned thread.

```c
typedef enum {
    C30E_OP_REQUEST, C30E_OP_FORWARD, C30E_OP_LAYER,
    C30E_OP_ATTN_KV, C30E_OP_DN_STATE,
    C30E_OP_MOE_ROUTE, C30E_OP_MOE_FETCH,
    C30E_OP_MOE_COMPUTE, C30E_OP_MOE_SETTLE,
    C30E_OP_C30D_SUMMARY
} c30e_adapter_op;

typedef enum {
    C30E_AUTH_DIRECT, C30E_AUTH_INFERRED, C30E_AUTH_UNAVAILABLE
} c30e_adapter_authority;

typedef struct {
    uint8_t run_id[16];
    uint8_t request_id[16];
    uint32_t next_forward_id;
    uint64_t next_task_id;
    uint64_t request_task_id;
    uint32_t layer_count;
    uint8_t active;
} c30e_adapter_context;

typedef struct {
    uint64_t task_id;
    uint64_t parent_task_id;
    uint32_t forward_id;
    uint32_t layer;
    uint8_t phase;
    uint8_t operation;
    uint8_t authority;
    uint8_t terminal;
    uint8_t abort_reason;
} c30e_adapter_envelope;
```

The actual implementation may use equivalent repository-native types, but the
invariants are fixed:

- Allocate a random run ID and request ID only after compile/runtime capture
  gates are ON and at the selected request-attempt entry. Reject counter
  overflow and duplicate `(request, forward, task)` identities.
- Allocate forward IDs monotonically at actual forward entry. Allocate task
  IDs from a checked run-local namespace. Parent IDs describe the observed
  logical containment: request -> forward -> layer -> operation.
- Use only allowlisted operation labels such as `forward`, `attn_kv`,
  `deltanet_state`, `moe_route`, `moe_fetch`, `moe_compute`,
  `moe_settle`, and `c30d_summary`. Never include prompt, output, token ID,
  wire request ID, model path, environment, raw state, expert weights or
  addresses.
- Mark source transitions DIRECT only at the actual boundary. Mark catalogue
  edges or static readiness INFERRED with a named rule. Mark missing,
  unsupported or unrepresentable facts UNAVAILABLE with a reason; never use
  zero as a substitute.
- A terminal event is one of completed, cancelled, failed, refused,
  rolled-back, discarded or incomplete. A forward abort closes its child
  envelopes as aborted and cannot be promoted to completed by a later
  request terminal.
- `STOPPED`, `CANCELLED`, `NORMAL`, and `START_FAILED` remain lifecycle
  outcomes owned by the existing API. The adapter reports observation status
  beside them and never rewrites the inference outcome.
- Existing C30d worker summaries are copied serially after their region
  completes. They are summaries of the existing 19-region ledger, not claims
  of scheduled CPU time, barrier wait, physical-core residency or worker-owned
  recorder activity.

## 2. Camera semantics

The first contract covers these typed boundaries:

| Boundary | Direct records | Inferred or unavailable records |
|---|---|---|
| Forward/phase/layer | actual request attempt, phase, forward and layer entry/terminal | static dependency edges |
| Attention/KV | attention operation and actual K/V write boundary | per-element traversal, values, logits and KV contents |
| DeltaNet | row/layer state-generation transition, rollback and settlement | internal state values and GPU state execution |
| MoE | route result, fetch/hold result, compute attempt and settlement | residency, page-fault causality, route weights and logits |
| C30d summary | existing region calls, team bounds, worker IDs and body totals | OS scheduling, physical cores and barrier duration |

The selected request is the only capture window. Later requests execute with
capture OFF. A multi-slot or multiplexed `q36_step_rows` call that cannot
preserve per-request row identity is operationally allowed but observation is
UNAVAILABLE/UNQUALIFIED, not merged under one request ID.

Rollback is a state transition, not a successful verify. A refused or failed
MoE fetch is distinct from compute. A CPU recomputation is a child of the
refused GPU/logical operation, not GPU success. Metal encode, commit, observed
terminal, publication, consumption and discard remain separate; GPU elapsed
time is UNAVAILABLE until a reviewed clock conversion exists.

## 3. Source-bound event budget

For budgeting, let `L=40`, `A=10`, `DNL=30`, `P` be prompt-prefill
forwards, `D` ordinary decode forwards, `V` verify forwards, and `R` the
number of row visits (`R=P+D+verify_rows`). The conservative terminal-only
profile counts:

```text
request/terminal                 4
phase + forward                  2F
layer terminal                   L*R
attention/KV boundary            A*R
DeltaNet state transition         DNL*R
MoE aggregate boundary            L*R
c30d summaries                   19*F
total                             4 + 21F + 120R
```

The MoE term is one aggregate parent event per layer-row. Routing, fetch,
compute and settlement remain typed adapter stages, but their separate
serialization is not claimed by this initial schema-v1 profile.

| Representative workload | `F` | `R` | Planned events | Result |
|---|---:|---:|---:|---|
| One prefill forward | 1 | 1 | 145 | Fits |
| Five decode forwards | 5 | 5 | 709 | Fits |
| One verify forward with two rows | 1 | 2 | 265 | Fits |
| One prefill + four decode + one two-row verify | 6 | 7 | 970 | **Initial bounded profile** |
| One prefill + five decode + one two-row verify | 7 | 8 | 1,111 | Does not fit |

The initial camera profile is therefore one selected request with one prefill,
at most four ordinary decode forwards and one two-row verify. It reserves
1,023 usable event slots, a 53-event diagnostic margin for lifecycle and
failure records, and a hard `1,023 * 512 = 523,776` byte maximum event-store
payload before recorder metadata, sink storage and staging. The aggregate
64 MiB ceiling still governs all allocations; this profile does not authorize
filling that ceiling.

The overhead qualification budget is the fixed 970-event worst case plus
failure/lifecycle margin, with no adaptive resize or sampling. Qualification
must measure collection and sink time at 145, 265, 709 and 970 events,
including the quadratic duplicate scan, and must fail closed as incomplete if
the cap is reached. The 1,111-event workload is intentionally outside the
profile; it must not be silently truncated or relabeled complete.

Intentional omissions are per-element attention data, raw state, route
weights, every cache access, OS scheduling, physical core, barrier wait,
validated GPU duration and multi-request identity. Missing records caused by
capacity, unsupported boundaries or recorder loss remain explicit loss or
UNAVAILABLE observations.

## 4. Schema and validator limitations

The accepted schema-v1 task/edge/resource payloads do not provide a dedicated
typed operation-stage field for four distinct MoE stages, and the validator
does not authenticate caller provenance or provide a Mach-relative GPU clock
domain. Do not overload unrelated fields or put GPU timestamps into the host
monotonic field. Before implementation, independent review must choose one:

1. retain the initial profile's aggregate MoE event and mark separate
   route/fetch/compute/settlement coverage unavailable; or
2. authorize the smallest schema/validator extension with an operation-stage
   enum and explicit provenance/clock representation.

No schema or validator change is authorized by E2.3c1. If meaningful footage
requires option 2, stop before camera installation and request that decision.

## 5. Development decomposition

These are compact future assignments, not current implementation work:

| Assignment | Ownership | Depends on | Boundary |
|---|---|---|---|
| E2.3c1-A — shared adapter contract | adapter-owned headers/fixtures only | this contract independently approved | freeze identity, authority, terminal states, privacy labels, 1,023-event profile and schema decision |
| E2.3c1-Q — Qwen logical/CPU cameras | `c/qwen36.c` and Qwen fixtures | A accepted; no schema change | forward/phase/layer, attention/KV, DeltaNet, MoE aggregate, rollback and C30d summaries |
| E2.3c1-M — synchronous Metal camera | `c/backend_metal.mm` and backend fixtures | A accepted; Q ABI frozen | encode/commit/terminal/publication/consume/discard only; no waits or callbacks |

Only Q and M are genuinely independent after A freezes the ABI, identity
semantics, event budget and operation labels. A owns no production source.
Resource cameras and integrated offline closure remain sequential follow-on
work; no parallel source change is authorized here.

## 6. Stop conditions

Stop and return for review if the fixed profile exceeds 1,023 usable events,
requires a new recorder index/thread/synchronization, needs per-event
allocation, cannot preserve request identity, needs GPU waits or clock
conversion, or requires schema-v1 field overloading. E2.3c1 ends with this
docs-only contract and the handover checkpoint; production execution remains
separately unauthorized.
