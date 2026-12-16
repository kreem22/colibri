#!/usr/bin/env python3
"""E2.3c1-M2R2 — bounded PRODUCTION SOURCE-PLACEMENT verification of the
publication-registration safety correction in qwen36.c.

Complements (and never replaces) the accepted M2 and M2R1 placement
verifiers: this checker verifies the residual publication-registration
input-validation correction is placed in the actual production source:

  - the SUBMITTED publication geometry cross-check validates output_count
    and slice_units BEFORE multiplying them (zero geometry rejected, the
    slice-unit count bounded to the float byte domain, the quantity
    multiplication checked against the uint64 domain — a wrapped product is
    inconsistent geometry, never an accepted match);
  - the pending-obligation registration validates the destination array and
    count BEFORE any dereference, and validates the unit-to-byte conversion
    against the actual representable uintptr_t domain BEFORE the
    multiplication/conversion, rejecting zero-length intervals;
  - the old unvalidated in-loop unit-to-byte conversion is gone.

It never compiles or executes inference and never reproduces the production
control flow in a synthetic fixture.

It emits one stable line per check:
    CHECK <id>: PASS
    CHECK <id>: FAIL [<token>] <detail>
and exits 0 only when every check passes. A negative source-mutation control
requires a specific CHECK id + token failure (and no verifier error), so a
compilation failure, crash or arbitrary nonzero exit cannot count as
detection.

Usage: verify_c30e_m2r2_caller_placement.py [path/to/qwen36.c]
Default path: c/qwen36.c (relative to the repository root).
"""
import sys

FOLD_SIG = "static void q36_cctv_gpu_fold(const ColiIq2GpuTrace *trace,"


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

def c_geometry_validated(body):
    """M2R2 obligation 1/5: the SUBMITTED publication geometry cross-check
    validates output_count and slice_units BEFORE multiplying them."""
    if "!slice_units" not in body:
        return fail("geometry-validation-missing",
                    "the publication geometry cross-check does not reject "
                    "zero slice-unit geometry")
    if "slice_units > UINT64_MAX / sizeof(float)" not in body:
        return fail("geometry-validation-missing",
                    "the publication geometry cross-check does not bound "
                    "slice_units to the float byte domain")
    if "(uint64_t)output_count > UINT64_MAX / slice_units" not in body:
        return fail("geometry-validation-missing",
                    "the publication geometry cross-check does not validate "
                    "the quantity multiplication against the uint64 domain "
                    "before multiplying")
    return None


def c_destination_validated(body):
    """M2R2 obligation 2: the pending-obligation registration validates the
    destination array and count BEFORE any dereference."""
    if "!outputs || output_count < 1" not in body:
        return fail("destination-validation-missing",
                    "the publication registration does not validate the "
                    "destination array and count before dereference")
    return None


def c_conversion_validated(body):
    """M2R2 obligations 3/5: the unit-to-byte conversion is validated
    against the actual representable uintptr_t domain BEFORE the
    multiplication/conversion, and zero-length intervals are rejected."""
    if "!slice_u || slice_u > UINTPTR_MAX / sizeof(float)" not in body:
        return fail("conversion-validation-missing",
                    "the publication registration does not validate the "
                    "unit-to-byte conversion against the uintptr_t domain "
                    "before the multiplication/conversion")
    if "bytes = (uintptr_t)(slice_u * sizeof(float));" not in body:
        return fail("conversion-validation-missing",
                    "the publication registration does not compute the "
                    "validated byte size once, before registration")
    return None


def c_unvalidated_conversion_absent(src):
    """The old unvalidated in-loop unit-to-byte conversion (which wrapped
    to a zero-length interval) must be gone from the whole source."""
    if "uintptr_t bytes = (uintptr_t)(slice_u * sizeof(float))" in src:
        return fail("unvalidated-conversion-present",
                    "the old unvalidated in-loop unit-to-byte conversion is "
                    "still present")
    return None


CHECKS = [
    ("submitted-geometry-validated",    FOLD_SIG, c_geometry_validated),
    ("registration-destination-validated", FOLD_SIG, c_destination_validated),
    ("registration-conversion-validated",   FOLD_SIG, c_conversion_validated),
    ("unvalidated-conversion-absent",   None,       c_unvalidated_conversion_absent),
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
    print("M2R2 SOURCE PLACEMENT: %s (%d/%d checks passed)" %
          ("FAIL" if failed else "PASS", len(results) - len(failed), len(results)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())