# C31-05A Qualification

## Result

The committed implementation was qualified at the actual `moe_gq_run` boundary using the existing file-backed synthetic GGUF fixture. Four acquisition suites (`qual_c31_acquire`, `_b`, `_c`, and `_r1`) passed in normal and fail-fast ASan/UBSan builds, each with `Q36_GQ_ZC=0` and `Q36_GQ_ZC=1`. All summary records report zero failures; no sanitizer error markers were found. The R1 run reported the pre-existing expected skips described below.

The R1 independent-process controls report byte-identical output against canonical execution, exact canonical accumulation order, cache-index and ownership conservation, and completed cooperative participation. The acquired-expert positive control verifies two absent experts were loaded, the pair completed, and both owned holds were released.

## Adjacent-policy boundary cases

- Compatible prefix pair; first of multiple structural candidates selected; exactly one attempt.
- Incompatible prefix with a compatible later pair; preceding and following groups remain in canonical order.
- Supported asymmetric pair widths; no width expansion.
- Nonconsecutive experts with compatible widths are not paired.
- No compatible pair, either opt-in missing, and invalid policy value all leave canonical execution in force.
- Initially absent selected experts; completed-acquisition participation is observed only after successful dispatch.
- Later-position slot-allocation, scratch-allocation, and helper-creation refusals; no later candidate retry.
- Post-dispatch failure terminates without canonical replay.
- Actual output bytes match the canonical reference, and accumulation-order traces remain exact.
- Cache index, slot ownership, and hold counts are conserved.

All positive participation controls assert actual completed work; a structural candidate by itself is not counted as participation.

## Counts and skips

For `qual_c31_acquire_r1`, the normal and sanitizer runs each recorded 144 checks passed with `Q36_GQ_ZC=0`; with `Q36_GQ_ZC=1`, each recorded 137 checks passed. There were zero failed checks. One established rollback control is skipped when both experts are already resident; zero-copy mode also skips per-slot-allocation and per-slot-pointer tampering controls because those allocation/pointer states do not exist on the mmap path. These are fixture-specific skips, not adjacent-policy failures. The other three preserved suites report zero failures and no skips.

## Commands and raw records

The run driver used was `c/tests/run_c31_05a_qualification.sh`, invoked after implementation commit `62dfc385e9d6690ca3936b955478874c4a9e38c4`. The raw directory includes the `commands.txt` result ledger, all normal and sanitizer JSONL outputs, stderr/build logs, executable hashes, and the opportunity-regression output. The driver sets:

```text
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
```

The explicit leak-detector opt-out is retained from the existing native test harness environment. No real-model launch or Metal dispatch was performed or consumed.
