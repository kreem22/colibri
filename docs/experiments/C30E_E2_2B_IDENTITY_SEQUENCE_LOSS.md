# C30e E2.2b — standalone validator: identity, sequence and loss

**Status: implemented and executed under bounded normal conditions; pending
independent architectural and source review before E2.2c.** This is the first
functional increment of the independent offline trace validator. It implements
the accepted E2.2a contract subset for identity, sequence, expected-event
comparison and loss uncertainty. It is not a proposed plan and does not claim
E2.2c–E2.2f coverage.

## 1. State on resumption

On resumption the branch was `feature-C30E-CCTV` at `df0b72a7`. No validator
header, source or fixture existed. The working tree carried preserved, still
uncommitted documentation from E2.1 acceptance, the E2.2 plan and the E2.2a
semantic contract; those files were left untouched by this work. The accepted
recorder (`e817e3c5`) and the four qualified E1 production files were intact.

## 2. Source bound and touched files

| File | Role | SHA-256 |
|---|---|---|
| `c/c30e_cctv_validator.h` | public offline contract | `7b134cf2be534995576783f1b2a80f8439a5961e1cfce266f2d581f504f97625` |
| `c/c30e_cctv_validator.c` | implementation | `7fc59822768acfea04fbdb6ffa0deb820d707189b190437c219b705cb1918dee` |
| `tests/test_c30e_cctv_validator.c` | fixtures v01–v26 | `7a00e24c688c840ac1fd1897ea36ccfb629c26ab415c3d78a4d5396383b49e81` |

Tested source commit: `54b310bfd132f2940e5f39ad29853de3613cc3a3`
(`feature-C30E-CCTV`). These authoritative hashes are recorded in the evidence
`binding.json`. The validator was added as new files; `c/Makefile`, `c/colibri.c`,
`c/qwen36.c`, `c/backend_metal.mm`, `c/c30e_cctv_observer.h` and
`c/c30e_cctv_observer.c` were not modified.

## 3. What was implemented

* **Bounded, immutable input.** `c30e_v_input` carries explicit versions and
  lengths for every component; required pointers and exact structure sizes are
  checked before use. The validator never writes a caller-owned input, never
  retains its pointers after return, and never reads an event beyond its
  independently supplied `length`, even when the header claims a larger
  `event_size`.
* **Manifest, schema, family and size validation.** Manifest schema string and
  version, required schema version, a versioned family bitmask and the 512-byte
  record bound are enforced. Unsupported schema/family/size produces an
  `UNSUPPORTED` API status while the evidence verdict remains separate.
* **Truncated and unaligned records.** Short accessible lengths and unaligned
  pointers are reported with their index and preserved for inspection; header
  reads use `memcpy` into a local structure, so unaligned input cannot cause an
  unaligned load. A header `event_size` larger than the supplied length is a
  truncation finding, never an out-of-bounds read.
* **Run-scoped identity and conflict detection.** Identity is
  `(run_id, producer_id, producer_sequence)`. A bounded open-addressing index
  (power-of-two, linear probing) detects duplicates without quadratic scans.
  Payload conflicts are compared field-by-field over the semantic header; C
  padding bytes are never compared or reported as differences.
* **Sequence and declared publication order.** Per-producer order is checked
  only in the caller-declared source order and only when provenance guarantees
  that order; array position is never treated as global execution order. A
  backward step is an order violation when wrap is excluded by the profile or
  certified by provenance, otherwise it is an ambiguous-wrap finding.
* **Independent expectations.** A bounded expected-identity set detects
  missing, unexpected and duplicate expectations, and optional expected
  `task_id` conflicts. Unexpected events are only reported against a complete,
  independently sourced expectation set; absent expectations never imply zero
  events.
* **Loss uncertainty.** Per-producer sequence gaps are aggregated and reported
  with an explicit unknown-cause basis. A saturated 8-bit `drop_epoch` is
  reported as uncertain, never as an exact loss count. Capacity loss without a
  gap is not fabricated into a gap; abandonment-associated gaps are not mapped
  to an exact drop count.
* **Accounting snapshot boundary.** Snapshot availability, provenance and
  run binding are explicit. A missing, live or unbound snapshot prevents a
  completeness claim; conservation-equation checking remains deferred (E2.2e).
* **Deterministic bounded diagnostics.** Findings are structured (kind,
  severity, basis, index, producer, sequence, task, detail), emitted in a fixed
  pass order, capped by caller capacity and an 8,192 retained bound, with total
  and truncation counters. Checked arithmetic and bounded indexing are used for
  allocation, byte totals, hash tables and gap counts; no recursion is used.

Architectural invariants are enforced in code: `C30E_V_INDETERMINATE` is the
zero/default classification, completeness is only set positively from
evidence, `analysis_eligibility` stays `UNKNOWN`, `dimensions_evaluated`
contains only the three implemented dimensions, and any profile requiring an
unimplemented dimension emits `DIMENSION_NOT_IMPLEMENTED` and can never be
`COMPLETE_FOR_PROFILE`. API status and evidence classification are separate
fields. No authentication, live inspection or production integration exists.

## 4. Fixture results

Bounded normal execution completed **26 passed, 0 failed; exit status 0**.

| Fixture | Coverage | Fixture | Coverage |
|---|---|---|---|
| v01 | valid multi-producer, complete-for-profile | v14 | missing + duplicate expectations |
| v02 | empty trace, no expectations | v15 | capacity loss without sequence gap |
| v03 | empty trace, with expectations | v16 | abandonment-associated gap |
| v04 | mixed-run records | v17 | ambiguous sequence wrap |
| v05 | identical duplicates | v18 | saturated drop epoch |
| v06 | conflicting duplicates (field-wise) | v19 | missing accounting snapshot |
| v07 | truncated record | v20 | mismatched snapshot run binding |
| v08 | unaligned record | v21 | missing provenance |
| v09 | unsupported schema | v22 | resource exhaustion |
| v10 | unsupported family | v23 | diagnostic truncation |
| v11 | unsupported size | v24 | input immutability |
| v12 | declared-order sequence violation | v25 | failure-result initialization |
| v13 | unknown publication order | v26 | false-completeness prevention |

The positive case (v01) establishes `COMPLETE_FOR_PROFILE` only for a profile
that requires exactly the implemented dimensions and supplies complete,
independent expectations plus a bound final snapshot. v26 confirms that an
unimplemented dimension, weak expectation provenance or a live snapshot blocks
that verdict. A non-durable ASan+UBSan smoke check of the same 26 fixtures also
completed 26/26 with no sanitizer finding; it was not treated as formal
source-bound sanitizer qualification (that belongs to E2.2f).

## 5. Execution evidence

* Evidence directory:
  `/Users/creemac/Documents/C30E_evidence/e22b_54b310bf_normal`
* Manifest SHA-256:
  `2e582cd0ba46956d723f95cc16ae072bbb8014cc201b8e1fd08bb3e38a43c742`
  (9 entries; all prior C30E manifest hashes re-verified as matching).
* Build: `clang -std=c11 -Wall -Wextra -Wno-unused-parameter -Ic` linking
  `c/c30e_cctv_validator.c` and `tests/test_c30e_cctv_validator.c`; build exit
  0, no compiler diagnostics on stdout or stderr.
* Executable SHA-256:
  `15c4b615d0b020c9f744da5d5988185465c367bed07e8db5a32285ea3c51f888`.
* Run: the single executable with no arguments, 20 s bound; exit 0, not
  timed out, 0.554 s elapsed; complete stderr captured in `normal.stderr`,
  empty stdout in `normal.stdout`.
* Compiler: Apple clang 21.0.0, target `arm64-apple-darwin27.2.0`; macOS
  27.2.1, arm64, 16 GiB, 10 CPUs.
* Resource preflight: a fresh before/after sample of date, memory pressure,
  swap, VM statistics and disk was recorded in `normal.preflight.json`. Swap
  was unchanged at 1,736 MiB used of 3,072 MiB (1,336 MiB free) across the run;
  this is existing allocation and was not treated as blocking. Free memory was
  about 35–36% and 51 GiB disk was available. No service, model or Brewer
  process was started, stopped or contacted.

## 6. Limitations and deferred obligations

* Parent/child and execution-dependency graphs (E2.2c), timestamp validity and
  clock-domain checks (E2.2d), and conservation-equation/completeness accounting
  (E2.2e) are not implemented and remain explicitly unqualified.
* No GPU/host clock conversion, calibration or Metal conversion is performed.
* `COMPLETE_FOR_PROFILE` is relative to the supplied bounded inputs and
  declarations; it is not a claim of complete real-world observation. Offline
  output always records that independent corroboration is absent; the future
  authenticated `VALIDATOR` interface remains an accepted architectural
  requirement and was not implemented or simulated.
* Provenance and expectation independence are caller assertions until an
  independently specified trust mechanism verifies them. No production
  integration, cameras, Perfetto conversion, privacy filtering, automatic
  collector or advanced analysis was added.

## 7. Confirmation and stop point

`feature-IQ2_XXS` remains at `ca54aed12a9556d479917631c3cee006e0852ce8`;
`c/Makefile`, `c/colibri.c`, `c/qwen36.c` and `c/backend_metal.mm` remain
byte-identical to that E1 baseline. The accepted recorder sources are
unchanged. E2.1 acceptance, the E2.2 plan and the E2.2a contract remain
preserved as uncommitted documentation; this document and the three new code
files are the only changes committed and pushed to `feature-C30E-CCTV`.

Work stops here for independent architectural and source review. E2.2c,
E2.2d, E2.2e, E2.2f and any active-inspection implementation require separate
authorization.
