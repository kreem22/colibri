# C30e E2.2b-R2 — evidence integrity corrections

**Status: implemented and bounded qualification passed; pending independent
review.** This is a targeted correction, not E2.2c–f or an acceptance of
overall trace completeness. R1 and earlier evidence remains preserved.

## Scope and dispositions

* **R2-F01:** A complete, independent explicitly empty expectation set is
  checked for unexpected actual identities. Absent expectations remain
  `MISSING_COVERAGE`; contradictory empty and nonempty declarations produce
  `EMPTY_EXPECTATIONS_CONFLICT`. v02, v50, v53 and v54 cover the four cases.
* **R2-F02:** Either a nonzero event or snapshot epoch makes the loss dimension
  unqualified and prevents a successful implemented-dimensions result. v45
  asserts the verdict and v58 tests each source independently. The full-width
  snapshot epoch is an exact epoch value, not a category breakdown or proof of
  exact accounting. The saturated event epoch is separately uncertain. Known
  category loss still yields descriptive incompleteness. No conservation
  equations were implemented.
* **R2-F03:** Manifest event capacity is checked as `registry_slots *
  ring_capacity`, using checked arithmetic. The event-store minimum and
  configured budget relationship are checked without assuming the private
  descriptor size; neither the per-ring maximum nor default budget limits the
  aggregate. v36, v37, v52, v55 and v56 cover valid and invalid relationships.
  The separate `tests/test_c30e_cctv_validator_manifest.c` driver obtains a
  real manifest from a fresh local instance of the unchanged accepted recorder,
  shuts it down, and validates the copied manifest. This driver links the two
  components for compatibility testing; the validator has no recorder calls.
* **R2-F04:** Implemented checks can pass, but overall completeness remains
  unqualified because relationship, clock and conservation checks are not
  implemented. v01, v35, v36, v39, v50 and v52 reflect this distinction.
  A trusted aggregate at most 2^32 can support nonwrapping; a larger aggregate
  does not contradict a separately scoped assertion (v40–v42).
* **R2-F05:** v57 deterministically constructs 64 colliding observed identities
  and probes an absent 65th identity, exhausting the 64-step lookup budget.
  It verifies `LIMIT`, the probe finding, no false missing conclusion, no
  completeness, interrupted checks, defined masks, and repeatability after
  cleanup. Successful execution of a check is distinct from qualification of
  its result; limit paths do not claim successful evaluation. Diagnostic
  truncation fails closed, and unknown required dimension bits are rejected
  (v59). Masks are restricted to defined dimensions.

The aggregate dimension flags are intentionally conservative: a generic
warning can mark all implemented dimensions unqualified. An interrupted pass
does not claim partial dimension success. These results do not assert live
inspection, authentication, independent corroboration or complete accounting.

## Source and qualification bindings

Tested source commit: `43847d0afeb16722ef33a68bbcf770c5249f4999`.

| Source | SHA-256 |
|---|---|
| `c/c30e_cctv_validator.c` | `6c6f170f9034b10bc7d09f410ce77c4cf2364f40280d6731e55c122d9b279847` |
| `c/c30e_cctv_validator.h` | `9acc2bb84edf5340a33ce2920a9d5229a935d14f017eb42fa81b78893a495afd` |
| `tests/test_c30e_cctv_validator.c` | `7858a4d186b64e40859107c06b237b15c3e936e91bf09d6c9b01d4cb71c741a4` |
| `tests/test_c30e_cctv_validator_manifest.c` | `1cf676880ec2a4a7003cb1c8221d95d2c983f8fbb1abb60b3c705db4d66e5e51` |

The 52 existing fixtures were retained with corrected assertions; seven focused
fixtures were added. Normal and sanitizer standalone suites each report
**59 passed, 0 failed**. Both normal and sanitizer compatibility drivers pass.
Each run had a 30-second timeout, exited 0, and did not time out. Complete
stdout, stderr, build commands, result JSON, source/compiler bindings, runner,
and preflight outputs are retained in:

`/Users/creemac/Documents/C30E_evidence/e22b_r2_43847d0a_normal_san`

The 60-file manifest verifies with no mismatches. Its SHA-256 is
`bd7270c7a9605a192feee6397658d5d82083c9b1a2bf621f5e9b22e8d145119a`.
An earlier intermediate run at `e22b_r2_5f19d473_normal_san` is also preserved;
the final-source run above is the qualification binding.

Builds use Apple clang 21 with `-std=c11 -Wall -Wextra
-Wno-unused-parameter -Ic`. Sanitized builds add
`-fsanitize=address,undefined -fno-sanitize-recover=all
-fno-omit-frame-pointer -g`; run environment sets
`ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. No sanitizer finding was
reported. Leak detection is disabled because it is unsupported on macOS and
is **not qualified**. Exact argv and elapsed times are in the evidence JSON.

| Executable | SHA-256 |
|---|---|
| Normal fixtures | `e0d297b558198938a8c6284a8c8b96c7cc92927410f24a3df97228742279b53e` |
| Normal manifest driver | `4eec07c847d6cf392554f99a5ed1add0f0a7dfb32bdb3b7c5ba2da78031bacd9` |
| Sanitized fixtures | `cad534df6f16176c7d4577f0443aacb4b7e54b6b1453cc3ef561ecd1c950ba49` |
| Sanitized manifest driver | `f5a692e22914532c296f662a73a5c60733cb1e4f35f068f2b4cdd70ee49262d6` |

Fresh preflight before and after the final runs recorded 66% system memory
free and unchanged swap usage of 1,672.31 MiB. Existing swap allocation was
not considered a blocker for these bounded standalone workloads. No model,
production service, authentication, network inspection or production build was
used.

`feature-IQ2_XXS` remains at `ca54aed12a9556d479917631c3cee006e0852ce8`.
The four E1 production files match that baseline; recorder sources match
`e817e3c5fde0283fa7d975d6894486ae51fe31cd`. Previously uncommitted work
remains untouched. Stop for independent review; later stages require separate
authorization.
