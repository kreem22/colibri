# E3B1C-F03C2-R3 — actual qualification record

## Binding

| Item | Value |
|---|---|
| Tested implementation commit (SHA) | `4bfa79f55f2fb3e475a435f17e318448fd073e97` |
| Implementation commit subject | `E3B1C-F03C2-R3: scoped prototype closure implementation` |
| Authorized review baseline (parent) | `e31bb34009b7f3983e923eeb026074f4788ab18e` |
| Protected feature baseline | `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5` |
| Test source | `c/tests/test_e3b1c_f03c2_cross_process.c` |
| Test source SHA-256 (measured) | `bd1675a7d8edfcac7290b6cba7a8f8a259596c97761531599207d3afbecde57d` |
| Source used for qualification | `git archive 4bfa79f55f2fb3e475a435f17e318448fd073e97` extracted to a clean temp directory (no working-tree-only changes) |
| Qualification date (UTC) | 2026-12-21 |

## Actual build configuration (measured, not modeled)

- Compiler: Apple clang version 21.0.0 (clang-2100.4.1.1)
- Target: `arm64-apple-darwin27.2.0`; Thread model: posix
- Common flags: `-std=c11 -O1 -DC30E_CCTV_ENABLED=1 -Ic`
- Fail-fast flags: `-fsanitize=address,undefined -fno-sanitize-recover=all`
- Link: `-lpthread`
- Six builds (normal + fail-fast for cross-process, transfer, exporter): all `exit=0`; see `build_*.log`.

## Executable SHA-256 (measured from built binaries)

| Executable | SHA-256 |
|---|---|
| `test_cross_normal` | `d27a9313090aeb9e255648810d31758283447bbe451d0ff26b8cc7cd29fadab9` |
| `test_cross_asan` | `a1365fec5ad3b8c349d9def799fd7cf8ba689a745767e1a952814747d817df36` |
| `test_transfer_normal` | `10acb58b13aa77a2c171b3b401e1236b8d04aa54084615a34e17c51337a99839` |
| `test_transfer_asan` | `4d24816020a7b08c229086df97db2e68c9bdb71d7ade65c754d73dbe7480dbe9` |
| `test_export_normal` | `3fd0cf45d4380dfc7532959b35b8faa479e24d9259d5babf2e5080cdc9394aa9` |
| `test_export_asan` | `0fb724e1e3eb4f4ff0152a452319f5387d513987637eaf162e54a94f97db6a05` |

Raw command output: `executable_sha256.txt`. Absolute paths in logs are the actual clean build directory used for this run and are recorded verbatim as execution-commands evidence.

## Actual execution commands and exit statuses (measured)

| Log | Command | Exit status |
|---|---|---|
| `cross_process_normal.log` | `<exe>/test_cross_normal supervisor <exe>/test_cross_normal` | 0 (`cross_process_normal.exit`) |
| `cross_process_asan.log` | `<exe>/test_cross_asan supervisor <exe>/test_cross_asan` | 0 (`cross_process_asan.exit`) |
| `transfer_regression_normal.log` | `<exe>/test_transfer_normal` | 0 (`transfer_regression_normal.exit`) |
| `transfer_regression_asan.log` | `<exe>/test_transfer_asan` | 0 (`transfer_regression_asan.exit`) |
| `exporter_regression_normal.log` | `<exe>/test_export_normal` | 0 (`exporter_regression_normal.exit`) |
| `exporter_regression_asan.log` | `<exe>/test_export_asan` | 0 (`exporter_regression_asan.exit`) |

The exact commands, with the actual build-directory paths, are the first line of each `*.log` and are reproduced by `qualification_script.sh`.

## Actual control outcomes (measured from logs)

| Obligation / control | Normal | Fail-fast ASan+UBSan |
|---|---|---|
| normal_cooperative_exchange | PASS | PASS |
| incomplete_evidence_refusal | PASS | PASS |
| attempt_mismatch_refusal (R3-D renamed) | PASS | PASS |
| unavailable_completion_refusal | PASS | PASS |
| aggregate_ceiling_refusal | PASS | PASS |
| insufficient_capacity_refusal | PASS | PASS |
| normal_resource_release | PASS | PASS |
| logical_record_preservation | PASS | PASS |
| completion_validation_gating (R3-A, new) | PASS | PASS |
| record_content_mismatch_refusal (R3-C, new) | PASS | PASS |
| Fixture total | `TOTAL 10 FAILURES 0` | `TOTAL 10 FAILURES 0` |
| Transfer regression | `SUMMARY total=21 passed=21 failed=0` | `SUMMARY total=21 passed=21 failed=0` |
| Exporter regression | `SUMMARY total=8 passed=8 failed=0` | `SUMMARY total=8 passed=8 failed=0` |

Sanitizer reports over the three fail-fast logs: 0 (see `sanitizer_scan.txt`).

## Measured quantities vs modeled quantities vs unverified claims

**Measured** (observed in this run): compiler identity; all six executable SHA-256 values; all six execution exit statuses; 10/10 fixture controls, 21/21 transfer controls, 8/8 exporter controls in both configurations; zero sanitizer reports; the normal controls' declared `owned_copy_bytes=2144` and the aggregate control's declared `owned_copy_bytes=67108865` (printed in each receiver verdict line); `completion_outcome_validated=1` in validated normal controls and `=0` in `completion_validation_gating`; the receiver's `logical-record content mismatch at receiving boundary` line in `record_content_mismatch_refusal`.

**Modeled** (declared, not physically provisioned in this prototype): the 64 MiB aggregate ceiling (`C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX = 67108864`) and the 4096-byte mapping/overhead term; the inherited descriptor (`descriptor_id` token); the "synthetic failed outcome substitution" (`producer_rc=2`) in `completion_validation_gating`; the synthetic accounting-only `owned_copy_bytes=67108865` in `aggregate_ceiling_refusal`. The FNV-1a-64 integrity checksum is a bounded non-cryptographic corruption check, not provenance authentication.

**Not verified / not claimed** (unverified claims, retained as limitations): authenticated producer provenance (NOT QUALIFIED); capture completeness (conservative frozen-validator class stays INDETERMINATE, completeness=0); production lifecycle; production integration; general-purpose transport; cross-process qualification beyond this bounded cooperative two-process fixture; campaign recovery; any model launch or Metal dispatch (none occurred).
