# C30e E2.2b-R1 — targeted validator hardening and qualification

**Status: corrections implemented, bounded normal and ASan+UBSan qualification
passed; pending independent source review before E2.2c.** The accepted E2.2b
architecture was preserved; no redesign, dependency-graph, clock, authentication
or production work was added. Earlier qualification
(`54b310bf`, evidence `e22b_54b310bf_normal`) is retained and is not replaced
by this round.

## 1. Source bindings

Tested source commit: `3ebf3a1a542c63b517291359b9d4fba61da8de55`
(`feature-C30E-CCTV`, previous tip `9bb6a6123f74c70b1f2291def5fc30d3cf56dd87`).

| File | SHA-256 |
|---|---|
| `c/c30e_cctv_validator.h` | `aff1213e9f81689b4f3c12efe34b42170e75ba0f44e8d7d43f37b19dbc72f8d2` |
| `c/c30e_cctv_validator.c` | `1c5e2a128a7fbc00eb5470544412e78bf96b916b800ef764ba19f837afbec40e` |
| `tests/test_c30e_cctv_validator.c` | `7a5c953925c53d2ddc7a9d8d4fe8cd822e411fe3cc757367710ff7d52bbe6869` |

`feature-IQ2_XXS` remains `ca54aed12a9556d479917631c3cee006e0852ce8`;
`c/Makefile`, `c/colibri.c`, `c/qwen36.c` and `c/backend_metal.mm` are
byte-identical to that E1 baseline. Accepted recorder sources
(`c/c30e_cctv_observer.[ch]`, `e817e3c5`) are unchanged. Previously uncommitted
documentation was preserved and not modified.

## 2. Finding dispositions

**F01 — Safe duplicate comparison (corrected).** Raw event bytes are no longer
typed-dereferenced. `v_copy_event` uses a bounded `memcpy` into an aligned
`c30e_cctv_event` local; duplicate comparisons use that aligned copy. v08 now
places a genuinely valid, family-complete record into unaligned caller-owned
storage. New v27–v29 cover identical and conflicting duplicates with the first,
second and both records unaligned.

**F02 — Family-aware structural and payload validation (corrected).** Record
sizes are defined by `c30e_v_family_record_size()` from the accepted event
structures; families outside the schema enumeration (1–9) are rejected
regardless of the caller mask, and mandatory family payloads that are shorter
than their structure are rejected as `FAMILY_PAYLOAD_TRUNCATED`. Duplicate
conflicts compare named semantic fields per family (task, edge, cpu, sync, gpu,
resource, observer, phase, request) plus fixed text arrays; C padding and
unused tail bytes are never compared. v30–v35 cover an enumerated-family
violation, a truncated payload, identical headers with differing task,
dependency and GPU payloads, and a positive edge/GPU fixture. v01 and all other
positive fixtures now use structurally valid family payloads. No graph or
timestamp semantics were introduced.

**F03 — Recorder capacity vs cumulative evidence (corrected).** The two checks
that compared cumulative event count/bytes against recorder ring capacity were
removed. The validator still enforces its own event, expected, payload and
scratch bounds, and validates manifest schema/bounds (ring capacity power of
two and within recorder limits, registry slots, nonzero capacities) plus
producer identity against the declared registry bound. Registration is reported
as unobserved (`REGISTRATION_EVIDENCE_ABSENT`), never fabricated. v36 passes 20
cumulative records with a declared capacity of 8; v37–v38 cover manifest and
producer-bound violations.

**F04 — Evidence-based wrap handling (corrected).** The profile's wrap policy is
now only a requirement. `no_wrap_evidence` comes from either an explicitly
scoped nonwrapping assertion in well-formed, run-bound provenance or a properly
bound, trusted aggregate accepted count within the 32-bit range (a conservative
per-producer upper bound). An aggregate above that range does not prove any
individual producer wrapped; it leaves wrap uncertain, and a conflicting
nonwrapping assertion yields `WRAP_DECLARATION_CONFLICT`. Repeated sequence
identities under unresolved wrap produce the uncertain
`DUPLICATE_WRAP_AMBIGUOUS` finding, never a conclusive duplicate-publication or
order-violation verdict. v39–v43 cover the boundary, multi-producer aggregate
(v36), above-range aggregate, contradictory declaration, missing evidence and
ambiguous repeated identity.

**F05 — Loss and provenance hardening (corrected).** Loss categories are summed
with checked `uint64` arithmetic; overflow yields `LOSS_AGGREGATE_OVERFLOW`
rather than a wrapped total. Nonsaturated nonzero header or stats epochs yield
`DROP_EPOCH_EVIDENCE` (loss-related evidence, no exact category/count); only a
saturated 8-bit header epoch yields `DROP_EPOCH_UNCERTAIN`. A missing binding is
`SNAPSHOT_BINDING_MISSING`; a non-NULL mismatched binding is
`SNAPSHOT_RUN_MISMATCH`. Provenance boolean flags must be 0/1 and snapshot kind
must be an enumerated value; assertions are honored only with well-formed,
run-bound, nonzero-source provenance and remain scoped caller assertions, not
authenticated facts. v44–v48 cover overflow, nonsaturated epoch, missing
binding and malformed provenance/snapshot kind.

**F06 — False-completeness prevention (corrected).** `require_expectations`
and `require_snapshot` can no longer remove mandatory evidence. Completeness
requires declared independent expectations (or an explicitly declared
independent empty set), a bound final/quiescent snapshot, established
nonwrapping, guaranteed order, run binding, well-formed provenance and no
disqualifying finding. `implemented_dimensions_valid` is separate from the
overall verdict; `unqualified_dimensions` records what was not established, and
`TRACE_COMPLETION_UNQUALIFIED` is emitted whenever completeness is not reached.
v49–v51 cover disabled requirements, an explicit independent empty set and
preserved unqualified dimensions. The full conservation engine remains
deferred; positive accounting fixtures were made internally coherent without
implementing E2.2e.

**Boundedness (corrected).** All four linear-probing tables use a fixed
`C30E_V_MAX_PROBE` (64) work budget; exhaustion is an explicit `LIMIT` result
with `PROBE_BUDGET_EXHAUSTED` and a non-complete classification. Input
alignment, accessibility and non-aliasing obligations are documented in the
header. v52 exercises 256 identities across 8 producers at high load without
probe exhaustion or false completeness. Input immutability (v24) and failure
initialization (v25) remain covered.

## 3. Fixture results

All 26 original obligations (v01–v26) were retained and all 26 focused
regressions (v27–v52) were added. **52 passed, 0 failed** in both bounded
qualification runs; exit status 0, neither run timed out.

## 4. Durable evidence

* Directory: `/Users/creemac/Documents/C30E_evidence/e22b_r1_3ebf3a1a_normal_san`
* Manifest SHA-256:
  `76935088a2fe29e1bddfdf80a472f37a3800c2c87a17803e8eaa2ae247891a74`
  (16 hashed files; complete stdout/stderr, build and result JSON, before/after
  preflight samples and binding are preserved).
* Normal build: `clang -std=c11 -Wall -Wextra -Wno-unused-parameter -Ic`;
  executable SHA-256
  `13e9b7be17310e5814fdb75fb8312e677de7f0c6352de5d491a67a3b12e9ef5d`;
  exit 0, 0.375 s, 30 s bound, no diagnostics.
* Sanitizer build: same flags plus `-fsanitize=address,undefined
  -fno-omit-frame-pointer -g`; with `ASAN_OPTIONS=detect_leaks=0` (macOS does
  not support leak detection) and `UBSAN_OPTIONS=print_stacktrace=1`;
  executable SHA-256
  `642ffdbba73d16f56d4d40428989e3d141eec7db80760b3bbc2c3931f8169ac3`;
  exit 0, 0.535 s, 30 s bound, no sanitizer finding. This is the formal
  sanitizer qualification of the corrected source; the earlier E2.2b smoke
  check is not counted here.
* Fresh preflight: swap unchanged at 1,672 MiB used of 3,072 MiB (1,400 MiB
  free) before and after both runs; free memory about 71%; about 50–51 GiB
  disk free. Existing inactive swap allocation was not treated as blocking. No
  service, model or Brewer process was started, stopped or contacted.

## 5. Stop point

This is scoped to validator corrections, fixtures and qualification evidence
documentation. Dependency graphs (E2.2c), timestamp/clock validity (E2.2d),
conservation/completeness accounting (E2.2e), standalone sanitizer/acceptance
closure (E2.2f) and any active-inspection implementation remain deferred and
require separate authorization. Stop for independent source review.
