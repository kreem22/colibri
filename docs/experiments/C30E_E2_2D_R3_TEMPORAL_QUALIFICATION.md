# C30e E2.2d-R3 — Singleton Timing Evidence Qualification

R3 closes F03 without changing the accepted temporal architecture, recorder,
or E1 sources. On an applicable GPU host-stage observation, an `INFERRED`
observation grade now emits `TEMPORAL_COVERAGE_MISSING` with warning severity
and inference basis, independently of adjacent interval comparisons. This
unqualifies CLOCK for both OPTIONAL and REQUIRED timing policies. OPTIONAL
continues to make genuinely absent fields informational; it does not promote
inferred evidence. `UNAVAILABLE` grade remains a timing-availability finding,
and states with no applicable host timing fields gain no artificial
obligation. Singleton timestamps are not compared, and zero remains a valid
available timestamp.

The R3 table-driven fixture retains the 114 prior obligations and adds coverage
for direct zero/nonzero singleton timestamps, direct unavailable timing under
both policies, inferred singleton timestamps under both policies, unavailable
grade with a populated mask, inferred multi-stage uncertainty, and an outcome
with no applicable timing fields. Each case checks finding kind, severity,
basis and CLOCK qualification where applicable.

## Baseline counterexample

Before changing the validator, the R3 fixture was built and run against
unchanged R2 production source at
`22f35e194331c2cf2d8d6790ecc6d0b3db775d4d`. The first 114 fixtures passed;
v115 failed on `INFERRED singleton zero REQUIRED` as expected. The complete
baseline output, command, status and executable binding are retained in
`C30E_E2_2D_R3_EVIDENCE/`.

## Qualification

Fresh resource preflight preceded bounded normal and fail-fast ASan+UBSan
qualification. Results:

| Check | Result |
|---|---|
| Normal validator fixtures | 115 passed, 0 failed |
| Fail-fast ASan+UBSan fixtures (`-fno-sanitize-recover=all`) | 115 passed, 0 failed |
| Accepted-recorder manifest compatibility | PASS |
| Maximum aggregate scratch | 62,980,096 bytes (60.062500 MiB), below 67,108,864 bytes (64 MiB) |
| Durable source/executable hashes and evidence manifest | Verified |

Exact commands, complete command outputs, status records, preflight data,
source/executable hashes and checksums are retained in
`C30E_E2_2D_R3_EVIDENCE/`. No new index or scratch allocation was introduced.

Overall completeness remains unqualified. Critical-path eligibility remains
UNKNOWN. No conservation equations, critical-path computation, calibration,
production integration, service operations or model launches were performed.
Stop for independent review before E2.2e.
