#!/usr/bin/env python3
"""E2.3c1-M2R1 — bounded PRODUCTION SOURCE-PLACEMENT verification of the
residual independent-review corrections in qwen36.c.

Complements (and never replaces) the accepted M2 placement verifier: this
checker verifies the three M2R1 corrections are placed in the actual
production source:

  - M2-F01: the typed-camera eligibility predicate is reconciled with the
    actual execution-path selection facts (dense chains, independently
    engaged Vulkan/CUDA expert tiers, active qpack, MTP) through the pure
    production helper, and profile admission records the explicit
    unsupported-accelerated-profile exclusion;
  - M2-F02: the fold recognizes the exact authentic pre-workload M1 refusal
    fact pattern and uses the caller-established attempted multiplicity,
    without fabricating checked/executed workload geometry;
  - M2-F03: the caller-side ownership-interval matching splits the
    authoritative overwrite boundary (full-coverage DISCARDED through the
    unchanged M0R3 interfaces) from the bare operation begin (reclaim only,
    never settlement), invalidates partially reclaimed/overwritten slices
    (never settleable as consumed on an address/quantity match), and bounds
    the region representation honestly (no silent truncation).

It never compiles or executes inference and never reproduces the production
control flow in a synthetic fixture.

It emits one stable line per check:
    CHECK <id>: PASS
    CHECK <id>: FAIL [<token>] <detail>
and exits 0 only when every check passes. A negative source-mutation control
requires a specific CHECK id + token failure (and no verifier error), so a
compilation failure, crash or arbitrary nonzero exit cannot count as
detection.

Usage: verify_c30e_m2r1_caller_placement.py [path/to/qwen36.c]
Default path: c/qwen36.c (relative to the repository root).
"""
import sys

BACKEND_OK_SIG = "static int q36_cctv_backend_ok(void) {"
ADMIT_SIG = "static void q36_cctv_gpu_profile_admit(void) {"
FOLD_SIG = "static void q36_cctv_gpu_fold(const ColiIq2GpuTrace *trace,"
SCRATCH_HOOK_SIG = "static void q36_cctv_gpu_scratch_hook(const float *const *outputs, int count,"
BEGIN_HOOK_SIG = "static void q36_cctv_gpu_begin_hook(const float *const *outputs, int count,"
INTERVAL_SIG = "static void q36_cctv_gpu_interval_settlement(const float *const *outputs,"
MATCH_SIG = "q36_cctv_gpu_match_exact(const float *output, uint64_t units,"


def match_brace(s, i):
    """Index of the '}' matching s[i] == '{'; skip strings/chars/comments."""
    depth = 0
    state = "code"
    n = len(s)
    while i < n:
        ch = s[i]
        if state == "code":
            if ch == "/" and i + 1 < n and s[i + 1] == "/":
                state = "line"; i += 2; continue
            if ch == "/" and i + 1 < n and s[i + 1] == "*":
                state = "block"; i += 2; continue
            if ch == '"':
                state = "str"; i += 1; continue
            if ch == "'":
                state = "char"; i += 1; continue
            if ch == "{":
                depth += 1
            elif ch == "}":
                depth -= 1
                if depth == 0:
                    return i
        elif state == "line":
            if ch == "\n":
                state = "code"
        elif state == "block":
            if ch == "*" and i + 1 < n and s[i + 1] == "/":
                state = "code"; i += 2; continue
        elif state == "str":
            if ch == "\\":
                i += 2; continue
            if ch == '"':
                state = "code"
        elif state == "char":
            if ch == "\\":
                i += 2; continue
            if ch == "'":
                state = "code"
        i += 1
    return -1


def function_body(src, signature):
    """Extract a function DEFINITION body (a forward declaration with the
    same signature is skipped: the definition is the occurrence whose
    parameter list is followed by '{')."""
    d = -1
    while True:
        d = src.find(signature, d + 1)
        if d < 0:
            raise ValueError("function signature not found: " + signature)
        # scan past the parameter list to its closing ')'
        depth = 0
        if signature.endswith("("):
            i = d + len(signature) - 1   # at the '(' of the signature
        else:
            i = src.find("(", d)
            if i < 0:
                raise ValueError("parameter list not found: " + signature)
        while i < len(src):
            if src[i] == "(":
                depth += 1
            elif src[i] == ")":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        # skip whitespace/attributes to the body opener
        j = i + 1
        while j < len(src) and src[j] in " \t\r\n":
            j += 1
        if j < len(src) and src[j] == "{":
            o = j
            c = match_brace(src, o)
            if c < 0:
                raise ValueError("unbalanced function body: " + signature)
            return src[o:c + 1]
    # unreachable


def fail(token, detail):
    return "[%s] %s" % (token, detail)


# --- per-check functions --------------------------------------------------

def c_backend_ok(body):
    """M2-F01: the eligibility predicate must consult the ACTUAL
    execution-path selection facts through the pure reconciliation helper."""
    if "q36_cctv_accel_profile_active(" not in body:
        return fail("reconciled-helper-missing",
                    "q36_cctv_backend_ok does not consult the pure "
                    "reconciliation helper q36_cctv_accel_profile_active")
    for needle in ("vkt_ready()", "qt_ready()", "qq_active()",
                   "g_q36_mtp.on"):
        if needle not in body:
            return fail("reconciled-facts-missing",
                        "the eligibility predicate does not consult the "
                        "actual execution-profile fact %s (independently "
                        "engaged tiers / active qpack / MTP must be "
                        "excluded explicitly)" % needle)
    if "g_vk_chain" not in body or "g_vk_dense" not in body or \
       "g_cuda_chain" not in body:
        return fail("reconciled-chain-facts-missing",
                    "the dense-chain facts (g_vk_chain/g_vk_dense/"
                    "g_cuda_chain) are not read by the eligibility predicate")
    return None


def c_admit_exclusion(body):
    """M2-F01: profile admission must record the explicit
    unsupported-accelerated-profile exclusion before any GPU admission."""
    if "Q36_CCTV_GPU_EXCL_ACCELERATED_PROFILE" not in body:
        return fail("accelerated-profile-exclusion-missing",
                    "profile admission does not record the "
                    "ACCELERATED_PROFILE exclusion")
    if "q36_cctv_backend_ok()" not in body:
        return fail("accelerated-profile-gate-missing",
                    "profile admission does not gate on the reconciled "
                    "execution-profile eligibility predicate")
    return None


def c_early_refusal(body):
    """M2-F02: the fold must recognize the exact authentic pre-workload M1
    refusal pattern and use the caller-established attempted multiplicity."""
    if "dispatch = (uint32_t)output_count;" not in body:
        return fail("caller-multiplicity-missing",
                    "the fold does not establish the attempted MULTI "
                    "multiplicity from the actual caller's output count")
    if "refusal_v != C30E_GPU_REFUSAL_ADMISSION" not in body or \
       "refusal_v != C30E_GPU_REFUSAL_ARGUMENT" not in body:
        return fail("early-refusal-pattern-missing",
                    "the fold does not recognize the exact authentic "
                    "pre-workload refusal fact pattern (ADMISSION/ARGUMENT)")
    if "if (!dispatch)" not in body:
        return fail("early-refusal-gate-missing",
                    "the fold does not gate the early-refusal recognition "
                    "on the fresh-trace dispatch_count=0 state")
    return None


def c_scratch_authoritative(body):
    """M2-F03: the scratch hook (the authoritative CPU-overwrite boundary)
    must run the interval settlement in authoritative mode."""
    if "q36_cctv_gpu_interval_settlement(outputs, count, slice_units, 1)" \
            not in body:
        return fail("authoritative-missing",
                    "the scratch hook does not invoke the interval "
                    "settlement as the authoritative overwrite boundary")
    return None


def c_begin_reclaim(body):
    """M2-F03: the begin hook must run the interval settlement in reclaim
    mode — a bare operation begin must never establish complete discard."""
    if "q36_cctv_gpu_interval_settlement(outputs, count, slice_units, 0)" \
            not in body:
        return fail("reclaim-only-missing",
                    "the begin hook does not invoke the interval settlement "
                    "in reclaim-only mode (a bare begin must never settle "
                    "complete discard)")
    return None


def c_disposition_core(body):
    """M2-F03: the interval settlement core must implement exact coverage
    semantics: full coverage at the authoritative boundary settles DISCARDED
    through the accepted M0R3 interfaces; partial overlap invalidates; the
    begin (non-authoritative) mode never settles."""
    for needle in ("q36_cctv_gpu_covered_bytes(",
                   "C30E_GPU_DISPOSITION_DISCARDED",
                   "slice_invalid",
                   "if (!authoritative)",
                   "g_q36_cctv_gpu_reclaims++"):
        if needle not in body:
            return fail("disposition-core-missing",
                        "the interval settlement core lacks %s" % needle)
    return None


def c_region_bound(body):
    """M2-F03 obligation 10: the region count must use the bounded honest
    representation — never the old silent truncation to the slice bound."""
    if "> Q36_CCTV_GPU_REGION_MAX" not in body:
        return fail("region-bound-missing",
                    "the interval settlement core does not bound the region "
                    "count with the honest bounded representation")
    return None


def c_region_bound_absent(src):
    """The old silent truncation must be gone from the whole source."""
    if "count = (int)Q36_CCTV_GPU_PENDING_SLICES" in src:
        return fail("silent-truncation-present",
                    "the old silent region-count truncation is still present")
    return None


def c_match_invalid(body):
    """M2-F03 obligation 6: the exact consumer match must skip reclaimed/
    partially overwritten slices — an address+quantity match can never
    settle an invalidated output."""
    if "slice_invalid" not in body:
        return fail("invalid-skip-missing",
                    "the exact consumer match does not skip invalidated "
                    "slices")
    return None


CHECKS = [
    ("backend-ok-reconciled",    BACKEND_OK_SIG,     c_backend_ok),
    ("accel-exclusion-admit",    ADMIT_SIG,          c_admit_exclusion),
    ("early-refusal-translation", FOLD_SIG,          c_early_refusal),
    ("scratch-authoritative",    SCRATCH_HOOK_SIG,   c_scratch_authoritative),
    ("begin-reclaim-only",       BEGIN_HOOK_SIG,     c_begin_reclaim),
    ("disposition-core",         INTERVAL_SIG,       c_disposition_core),
    ("region-bound-honest",      INTERVAL_SIG,       c_region_bound),
    ("silent-truncation-absent", None,               c_region_bound_absent),
    ("match-exact-invalid-skip", MATCH_SIG,          c_match_invalid),
]


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "c/qwen36.c"
    with open(path, "r") as handle:
        src = handle.read()
    results = []
    bodies = {}
    for cid, sig, test in CHECKS:
        try:
            if sig is None:
                reason = test(src)
            else:
                if sig not in bodies:
                    bodies[sig] = function_body(src, sig)
                reason = test(bodies[sig])
        except Exception as exc:  # a verifier error is never a detection
            reason = fail("verifier-error", "%s: %s" % (type(exc).__name__, exc))
        results.append((cid, reason))
    for cid, reason in results:
        print("CHECK %s: %s" % (cid, "PASS" if reason is None else "FAIL " + reason))
    failed = [(cid, reason) for cid, reason in results if reason is not None]
    print("M2R1 SOURCE PLACEMENT: %s (%d/%d checks passed)" %
          ("FAIL" if failed else "PASS", len(results) - len(failed), len(results)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())