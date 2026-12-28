# C32-03A — Cost Observation Ontology and Versioned Schema

Assignment: C32-03A (architectural research / observer engineering)
Baseline: `e14a528d3136538e43b812ebb24c63da2fc8e470`
Branch: `exp/c31-01-cooperative-prefill`
Mode: strictly offline; zero inference launches, zero Metal dispatches
Review-Status: PENDING

This document is the ontology and schema contract for the C32-03A opt-in
observation infrastructure. It defines the versioned schemas, the record
hierarchy and identity relationships, the timing interval semantics,
counter and completeness requirements, capacity and overflow handling,
the refusal and unavailable-data taxonomy, and the relation to the
existing CCTV and C32 evidence contracts. It does not modify any
existing contract.

## 1. Versioned schemas

| Artifact | Schema string | Version |
|---|---|---|
| Structural source-path inventory | `colibri-c32-03a-structural-paths-v1` | fixed |
| Structural description (groups, candidates, selection policy) | `colibri-c32-03a-structural-v1` | fixed |
| Observed records (group execution boundaries) | `colibri-c32-03a-observed-v1` | fixed |
| Observer schema identifier | `colibri-c32-03a-observer/v1` | fixed |
| Offline analysis result | `colibri-c32-03a-analysis-v1` | fixed |

The observer schema identifier is reported alongside the existing integer
observer schema (`2` for current C32-01B records, `1` for historical
records) without changing either integer contract.

## 2. Record hierarchy and identity relationships

```
prefill (request)
  └── grouped call (request_id, call_id, layer)
        └── expert group (request_id, call_id, expert)
              └── candidate (structural adjacent pair; request_id, call_id,
                 e1, e2; selected flag from the structural policy)
```

Identity fields, all required:

* `request_id` — request identity, unique per observed file.
* `call_id` — grouped-call identity within a request, unique per request.
* `layer` — layer of the grouped call.
* `expert` — expert identity within a grouped call.
* `position` — canonical position of the expert among the nonempty
  experts of the grouped call.
* `width` — routed row count (width) of the expert.

Candidate identity: `(request_id, call_id, e1, e2)` with `e1 != e2`,
structural widths `n1`, `n2`, structural position of `e1`, and a
`selected` flag derived only from the structural selection policy (first
shape-compatible adjacent pair latched). The one-attempt-per-grouped-call
policy means only the selected candidate may be the cooperative attempt.

## 3. Timing interval semantics

All intervals are `[start_ns, end_ns]` integer pairs on the
`CLOCK_MONOTONIC` ns timeline.

* Span validity: `start_ns > 0`, `end_ns >= start_ns`; for spans that
  must contain positive work, `end_ns > start_ns`.
* Containership (established C32-01A convention, reused):
  `parent.start <= child.start <= child.end <= parent.end`.
* Grouped-call wall encloses every expert-group interval of that call.
* Prefill wall encloses every grouped-call wall of that request.
* Structural rules additionally require `selection[1] <= pair_wall[0]`
  and, when `following_groups > 0`, `canonical_continuation[0] >=
  pair_wall[1]`.

Violations are refused (ObservationError); they are never repaired.

## 4. Counter and completeness requirements

* Every nonempty structural expert of every grouped call must have
  exactly one observed expert record. Duplicate or missing group
  identities are refused.
* Every grouped call of the structural model must have exactly one
  observed call record with a valid `grouped_call_wall_ns`.
* Every request must have exactly one observed request record with a
  valid `prefill_wall_ns`.
* Observed expert records must match the structural model: same expert,
  position and width.
* Capacity defaults: 512 expert records and 512 candidate associations.
  Records beyond the capacity are reported in `Observation.overflow`
  and are excluded from the observation results.

## 5. Refusal and unavailable-data taxonomy

Refusals (malformed schema, duplicate identity, missing identity,
identity mismatch, invalid interval, interval escape) raise
`ObservationError`. Unavailable information is never fabricated:

* Dynamic admission/eligibility of a candidate is unknown unless an
  observed record demonstrates it. Structural compatibility is not
  runtime admission.
* Cache observations, workload, FLOP estimates and per-group row
  distributions are not part of the C32-03A observed records; they are
  recorded as unavailable, never reconstructed.
* Evidence classes for derived quantities: `measured`, `bounded`,
  `hypothetical`, `unknown`. A `hypothetical` quantity never acquires
  `measured` or `bounded` authority.

## 6. Relation to existing contracts

* Timing containership and span validity rules are identical to the
  C32-01B runner parser (`_span`, `_encloses`) and the C32-01A
  observation boundary contract.
* Capacity semantics (512 records, overflow marks the prefill/call
  incomplete) follow the existing C32 economic observer capacity.
* The refusal classification labels of the C32 runner and the
  C31Refusal names are reused, not redefined.
* The standalone CCTV schema (`c30e-cctv/v1`) is untouched; this
  contract is a separate, additive offline observation layer.
* Existing native evidence (C32-01B observer.json records, accepted
  C32-02A-R5 / C32-02B-R1 evidence) is read-only input and is
  preserved unchanged.

## R1 addendum — native record interface and completeness lifecycle

Schema `colibri-c32-03a-native-v1` (JSONL on stderr, only when
`COLI_C32_ECON_OBS=1`). Kinds: `call` (request_id, call_id, layer,
routed rows, nonempty_groups, candidate_count, groups/candidates
recorded and expected, wall interval), `group` (identity, canonical
position, width, status 0 not observed / 1 canonical / 2 cooperative
completed, canonical interval), `candidate` (adjacent expert pair,
member groups, selected flag, attempt status), `prefill` (request wall,
totals, drop counters). Consumer: `native_records.py`.

Completeness: an observation is `complete` only if reconciliation is
exact (requests, calls, groups, no orphans, unique identities), no
capacity overflow occurred, every group has a canonical interval and the
source reports completeness. Otherwise `analyze()` yields
`status: partial_diagnostic`, `complete_economic_results: false`, and no
economic keys. Elapsed coverage is an interval union clipped to the
prefill and never exceeds 100%; summed work is reported separately.
