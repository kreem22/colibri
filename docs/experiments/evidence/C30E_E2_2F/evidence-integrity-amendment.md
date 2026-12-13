# E2.2f amendment to M4 evidence integrity review

The M4 evidence directory is preserved byte-for-byte. Its `SHA256SUMS`
contains 86 entries and verifies successfully; the manifest itself hashes to
`72b0627665fc970bef8e73922ee334e33e6b0d5504b0e1ee6dd238497d20b57e`.

## Public-header binding omission

M4 `source-and-executables.sha256` binds the validator implementation but
omits `c/c30e_cctv_validator.h`. The accepted implementation revision
`b9a2d250a3f3afe553c8234be23ed2fa6191007a` has public-header SHA-256
`73688a8ffbf4cc24a76272c8d770a3bca9372dac576ba7318ebfb38953b9e05c`.
The E2.2f `source-bindings.sha256` binds that exact accepted header together
with validator/recorder sources, the independent harnesses, and all final
executables. This is a supplemental binding; it does not rewrite the M4
record.

## M4 manifest-command path discrepancy

The M4 `qualification-commands.txt` names `/tmp/c30e-m4-final-manifest` for
the compatibility build and run, while `final-manifest-committed.status` and
the source/executable binding identify
`/tmp/c30e-m4-final-manifest-committed`. The retained retry and committed
executables have different SHA-256 values
(`ca632390fa6b4bc7ec4332137a044eb20a1b3fcaccb85ff7de25c08053cfc1d4` and
`a267ff86148d3887deaafb40d0d216ea9a40bfc3622a243969195870ef542675`,
respectively). The logs preserve both runs, but the mismatch means the
narrative alone is not treated as an exact historical command-to-executable
binding.

The E2.2f `recorder_integration.c` is a fresh, independently bound
compatibility execution against the accepted recorder and validator sources.
It copies the actual manifest and FINAL stats after recorder shutdown,
asserts schema/run/counter coherence, reports manifest structure size,
schema/version, registry and ring capacities, aggregate capacities and byte
budget, and successfully validates the actual collected event. Normal and
fail-fast ASan/UBSan command, output, status, source hash, and executable hash
are recorded in this directory. The old M4 evidence remains unchanged.
