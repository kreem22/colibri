# C31-04A working record

**Assignment:** Acquisition Live Participation Readiness
**Authorized branch:** `exp/c31-01-cooperative-prefill`
**Authorized baseline:** `d06a5f968f1e6d8510a375c0cdc589e798020a59`
**Final implementation revision:** `777ca8c2c04fc6d01d967ac71f26883795f0b4f0`
**Status:** Qualification, real preflight, and campaign preparation complete;
stopped for independent review.

## Delivered

- Corrected the test-only allocation fault counter to select the requested
  1-based allocation attempt. A value of 2 permits the first actual allocation
  and fails the second. Zero-copy slots do not count as allocations.
- Added second slot-allocation rollback and second scratch-allocation
  qualifications, including allocation/free accounting, cache and hold
  conservation, and byte-identical canonical continuation.
- Added conservative refusal for non-GGUF inputs, PILOT producers, hybrid
  expert-copy promotion, and interleaved GGUF rows.
- Preserved and reran the original `qual_c31.c` controls and the C31-03C-R1
  acquisition suites in normal and fail-fast ASan/UBSan builds.
- Added a separate C31-04A runner, harmless subprocess fixtures, actual
  non-mutating preflight, and historical manifest-location clarification.
- Preserved all previous evidence. The R3 campaign remains STOPPED; no CCTV or
  historical campaign files were changed.

## Final pins and accounting

- Implementation commits: `a0fcc3c365af8a4bfde3e1686ec0306e16549463`,
  `777ca8c2c04fc6d01d967ac71f26883795f0b4f0`.
- Experimental executable:
  `~/colibri/Colibri-Research-Archive/C31-04A/build/qwen36-experimental`
- Executable SHA-256:
  `00a2e07cb862bc4f4622dcff624e544e21cd20c9c6107411f0740caaefc1436e`.
- Real non-mutating preflight passed; protected refs, source/executable,
  workload/client/model/GGUF identities, port/service-file state, and
  canonical output identities verified.
- Future live campaign budget: two launches. Consumed: zero. Campaign remains
  uninitialized; no model launched.
- Harmless runner fixture suite: 25/25 passed.
- Sanitizer leak detection is disabled on this macOS run; explicit rollback
  counters and cache/hold checks cover the targeted fault paths. No general
  race-freedom or performance qualification is claimed.

See `SUPPORTED_RUNTIME.md`, `BUILD_AND_RUN.md`, and
`SUPPLEMENTAL_EVIDENCE.md` for the scoped justification, commands, results,
and historical manifest paths.
