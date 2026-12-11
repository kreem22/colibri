# E2.1 in-flight guard: source preparation for independent review

Base `1e77cb89be87d83e32098f989bb8c061916d51dc`. This revision is source
preparation only: no executable build, fixture run, or sanitizer execution.
Previous qualification evidence remains separate and applies to its original
source commits, not this revision.

## Isolation and schedules

Fixture 32's isolation preamble now runs two fresh recorder lifecycles. In
each, the worker registers and retires its only producer, then pauses inside
an admitted reserve before looking up the retired ring. No collector is ever
bound, no event was emitted or reserved, and no other producer exists.
The fixture checks registration/retirement and zero attempted, accepted,
outstanding and pending before shutdown; the absence of a bound collector
is established by construction.

* A: actual shutdown closes admission and enters its real drain loop. The
  new compile-gated pause is reached only inside the loop body after the
  actual condition loaded a nonzero in-flight count. While shutdown is paused
  there, main releases the reserve and waits for its completion; shutdown
  resumes and destroys successfully. Its final snapshot must include exactly
  one attempted and one retired drop, with no accepted or pending events.
* B: shutdown reaches the same observed-nonzero pause. Main releases that
  pause but keeps reserve paused until shutdown exhausts its bounded drain
  and returns BUSY. A compile-gated observation inside the actual first
  refusal branch records a nonzero in-flight load; the fixture checks BUSY,
  that observation, ACTIVE restoration and that reserve is still paused.
  With all other refusal preconditions absent by construction, in-flight is
  the reason for refusal. Main then releases the reserve, checks exact live
  accounting and conservation, and completes quiescent destruction.

The loop pause uses the existing atomic pause machinery. The refusal
observation is an additional atomic load while in the actual refusal branch;
it does not modify lifecycle or in-flight state. In this schedule the worker
remains paused throughout both the branch's condition and the observation.
All added recorder behavior is compiled only with `C30E_CCTV_TEST_HOOKS`;
the non-test drain condition and refusal semantics are unchanged.

Waits for stages and hooks are bounded. On failed setup or observation, both
pause bits are released before joining created workers. Case B intentionally
joins shutdown while reserve remains paused only after observing the real
drain pause; shutdown's existing drain loop is bounded. External execution
timeouts remain necessary for any unexpected deadlock. No worker uses
stack-owned data after its join.

## Prepared targeted commands (not executed)

After independent source review and resource checks, use a unique **durable**
directory as `OUT`, record the reviewed source commit and SHA-256 hashes of
the observer/header and hardening fixture, compiler version, host, commands,
sanitizer settings, logs, status, elapsed time and executable hashes. The
following build commands are illustrative and were not run:

```sh
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_TEST_HOOKS=1 \
  -o "$OUT/normal" c/c30e_cctv_observer.c tests/test_c30e_cctv_hardening.c -lpthread
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_TEST_HOOKS=1 \
  -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all \
  -o "$OUT/asan_ubsan" c/c30e_cctv_observer.c tests/test_c30e_cctv_hardening.c -lpthread
clang -std=c11 -Ic -DC30E_CCTV_ENABLED=1 -DC30E_CCTV_TEST_HOOKS=1 \
  -O1 -g -fno-omit-frame-pointer -fsanitize=thread \
  -o "$OUT/tsan" c/c30e_cctv_observer.c tests/test_c30e_cctv_hardening.c -lpthread
```

The hardening executable now accepts `--fixture-32` to run only fixture 32.
For each authorized configuration, run `"$OUT/<name>" --fixture-32` once
using a harness enforcing a 60-second timeout and recording complete
stdout, stderr, exit status and elapsed time. Stop on an unexpected build or
run result; do not silently retry. ASan+UBSan and TSan are separate builds.
These commands are preparation, not authorization or results.

Syntax-only checks: `clang -fsyntax-only -Wall -Wextra -std=c11 -Ic` with
enabled observer and hardening hooks, enabled observer and base fixtures,
and compile-disabled fixture; `sh -n tests/run_c30e_cctv_fixtures.sh`;
`git diff --check`. No runtime qualification or E2.1 acceptance is claimed.
