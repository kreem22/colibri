# C30e E2.1 first isolated standalone execution

**Result: 31 fixture assertions reported PASS; independent evidence review pending.** This is not full E2.1 acceptance or a proof of universal concurrency correctness.

Tested source: `0086789dc9608d175fbfc5443c00e1cb3afc3546`. Reviewed starting point `38e78725` is preserved; fixture-only corrections are `106aa77a` and `0086789d`. No recorder implementation or production files were modified. `feature-IQ2_XXS` was `ca54aed12a9556d479917631c3cee006e0852ce8`; the four production files matched its Git blobs. Unrelated untracked files and the inference service were left untouched.

Host: arm64 macOS 27.2.1 build 26B131, Apple clang 21.0.0 (clang-2100.4.1.1). The exact commands, source SHA-256 hashes, compiler version, host details, exit statuses and executable hashes are in `binding.json` in the evidence directory below. All three build stdout/stderr files are empty. No production Makefile was invoked.

Evidence directory: `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/c30e_e2_1_bound.UuQuMP/`. Temporary storage may be subject to cleanup. Earlier builds against `106aa77a`, never executed, are retained at `/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/c30e_e2_1_runtime.J9JLgv/`.

Each executable ran once using Python `subprocess.run` with a 10-second timeout; stdout, stderr and monotonic elapsed time are separate artifacts. Exit code 0 for each; elapsed seconds: t01 0.471335, t02 0.511943, t03 0.336939. No retries.

## Fixture matrix

Observed PASS means the corresponding fixture emitted its PASS line and its assertions completed. Individual identity values and counters are generally asserted internally rather than printed in the log; the expected identities/counts below are the source assertions, not separately logged telemetry. The conservation helper asserts the documented event, reservation, publication and registration equations where called.

| # | Expected behavior and observed result |
|---|---|
| 1 | Compile-disabled macro does not evaluate arguments: PASS. |
| 2 | Runtime OFF macro does not evaluate arguments: PASS. |
| 3 | OFF no-op then enabled initialization: PASS. |
| 4 | One event, `(pid,0,0xABCD1234)`, conserved: PASS. |
| 5 | Three producers, six distinct tag/sequence identities and conservation: PASS. |
| 6 | Exact set `(a,0,11)`, `(b,0,22)`, `(a,1,33)` and conservation: PASS. |
| 7 | Ten events, repeated collection produces no duplicates: PASS. |
| 8 | Capacity eight: seven accepted, thirteen capacity drops, conserved: PASS. |
| 9 | Four registrations accepted, fifth refused: PASS. |
| 10 | 256 lifetime registrations, 257th refused; no turnover claim: PASS. |
| 11 | Five pending events survive retirement; shutdown initially incomplete: PASS. |
| 12 | Insufficient allocation budget refused: PASS. |
| 13 | Active producer and pending events cause shutdown refusals; discard: PASS. |
| 14 | Quiescent shutdown: PASS. |
| 15 | Three clean init/shutdown cycles: PASS. |
| 16 | Three synchronized six-event batches, 18 identities `(pid,0..17,2000..2017)`, wrap and conservation: PASS. |
| 17 | Six identities across ring wrap and conservation: PASS. |
| 18 | Open reservation abandoned at retirement, conserved: PASS. |
| 19 | Unauthorized collector operations refused; event remains collectable: PASS. |
| 20 | Shutdown refusal restores ACTIVE; lifecycle boundaries: PASS. |
| 21 | Sink-full retry collects exact 2+3 events: PASS. |
| 22 | Unexpected B, absent D, duplicate A independently detected: PASS. |
| 23 | Four explicit discards, lost=4, pending=0, conserved: PASS. |
| 24 | First and second injected allocations and tiny budget rejected: PASS. |
| 25 | Final snapshot preserves two attempted/committed/collected events: PASS. |
| 26 | Unauthorized reserve refused without modifying producer counters; owner emits: PASS. |
| 27 | Four bad commits refused; legitimate reservation commits, conserved: PASS. |
| 28 | Transfer refused while reserved, then succeeds; two identities verified: PASS. |
| 29 | Three shutdown refusals and explicit OFF accounting: PASS. |
| 30 | 300 capacity drops, 8-bit saturation, explicit loss increments epoch to 301: PASS. |
| 31 | Simulated SHUTTING_DOWN at commit: reservation abandoned; later `(pid,1,222)` collected: PASS. **This is injected state, not an actual concurrent shutdown test.** |

## SHA-256 evidence index

All six build output files and all three runtime stdout files are empty, SHA-256 `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.

| Relative file | SHA-256 |
|---|---|
| binding.json | 0124a15e31f0cb7cf3db418d303f34a89695a368a28a1abd0ac0cfde2e02ba5e |
| t01 | e6abebbe19190a6a3c59eb25bb098d3a28b87ca120d3b1f88ed8098f74fb72dc |
| t02 | 52eaf9d76f4952ba3259b356565e43e38257184f7ff49e10d044441cfed6c5ef |
| t03 | b93c013fe6f254c91e81921f8c9149a3aa4cb23893e21cbf80802663d0bbd19c |
| t01.stderr | df09e2f70373bcf9e89530bb727d180994f6a9967983fa3c8193361d42851bf5 |
| t02.stderr | ab0f6ea4945e5df787b041d1df16e4391e928d63d16ffb1120189326343c6474 |
| t03.stderr | eb4a6a9a188535bf324b822f22b0aed85d47c3c9e927e0e2e2611d9742ba8e88 |
| t01.result.json | 292d674e8c61dd6fef70f087100e002681e6b20924812c0a6314c36b585ec4d2 |
| t02.result.json | adc91853ed232f0b18e8dee9bfd9335c1deb1f351541e4309a2565b22ee8857a |
| t03.result.json | 8843b19f40945cd62cfbe6ac6154c1a3959c0cdce0831985a3f272c2b26b987f |

No model launch, production build, production instrumentation, service operation or integration was performed. Completion queue, clocks, Perfetto, additional cameras and production-compatible turnover remain deferred.
