#!/usr/bin/env python3
"""E2.3c1-M2 — bounded PRODUCTION SOURCE-PLACEMENT verification of the Metal
camera caller installation in qwen36.c.

This is deliberately a small structural checker, not a static-analysis
framework (the E2.3c1-Q-R2 pattern). It reads one source file, extracts the
relevant production functions by brace matching, and asserts that each M2
GPU observation hook is present at the correct position relative to the
computational boundary it must observe:

  - trace acquisition + folding at the actual backend invocation boundaries;
  - the explicit E1→CCTV translation tables;
  - the consumption / discard / abandon hooks at the E1 v2 boundary sites,
    ahead of every E1 opt-in guard (CCTV independence);
  - profile admission, the accelerated-request exclusion, the per-forward
    window open/close and the request-finish GPU scope capture.

It never compiles or executes inference and never reproduces the production
control flow in a synthetic fixture.

It emits one stable line per check:
    CHECK <id>: PASS
    CHECK <id>: FAIL [<token>] <detail>
and exits 0 only when every check passes. A negative source-mutation control
requires a specific CHECK id + token failure (and no verifier error), so a
compilation failure, crash or arbitrary nonzero exit cannot count as
detection.

Usage: verify_c30e_m2_caller_placement.py [path/to/qwen36.c]
Default path: c/qwen36.c (relative to the repository root).
"""
import sys

TRY_SIG = "static int q36_iq2_xxs_metal_try("
TRY_ACT_SIG = "static int q36_iq2_xxs_metal_try_act("
TRY2_ACT_SIG = "static int q36_iq2_xxs_metal_try2_act("
MULTI_RAW_SIG = "static int q36_iq2_xxs_metal_multi_w_raw("
ACCEPT_SIG = "static void q36_e1_v2_accept("
SCRATCH_SIG = "static void q36_e1_v2_cpu_scratch_write("
BEGIN_SIG = "static void q36_e1_v2_begin_slices("
FWD_ENTER_SIG = "static void q36_cctv_forward_enter("
FWD_LEAVE_SIG = "static void q36_cctv_forward_leave(void)"
FWD_CANCEL_SIG = "static void q36_cctv_forward_cancel(void)"
ELIGIBLE_SIG = "static int q36_cctv_forward_eligible("
BEGIN_AT_ACCEPT_SIG = "static void q36_cctv_begin_at_accept("
FINISH_SIG = "static void q36_cctv_finish_selected(void)"
LAYER_ENTER_SIG = "static void q36_cctv_layer_enter("
FOLD_SIG = "static void q36_cctv_gpu_fold("
TRACE_REQ_SIG = "static ColiIq2GpuTrace *q36_cctv_gpu_trace_request("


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


# --- per-function checks ---------------------------------------------------

def c_trace_fold(body, sig, traced_call, fold_kind):
    """A backend invocation boundary: fresh trace request, the traced variant,
    the untraced accepted path, and the fold after the call."""
    tr = body.find("q36_cctv_gpu_trace_request(")
    tc = body.find(traced_call)
    un = body.find(sig_untraced(traced_call))
    fd = body.find("q36_cctv_gpu_fold(")
    if tr < 0:
        return fail("trace-request-missing",
                    "q36_cctv_gpu_trace_request absent at the backend boundary")
    if tc < 0:
        return fail("traced-variant-missing",
                    "the traced outcome variant is not invoked at the boundary")
    if un < 0:
        return fail("untraced-path-missing",
                    "the accepted untraced outcome symbol is not retained")
    if not (tr < tc and tc < fd):
        return fail("trace-fold-mispositioned",
                    "trace request / backend call / fold are not ordered "
                    "request < call < fold")
    if fold_kind not in body:
        return fail("fold-kind-missing",
                    "the fold does not carry the actual backend-path kind")
    return None


def sig_untraced(traced_call):
    return traced_call.replace("_traced", "") + "("


def c_gemv_boundary(body):
    return c_trace_fold(body, TRY_SIG, "coli_iq2_gemv_outcome_traced",
                        "C30E_E1_TRACE_KIND_GEMV")


def c_try_act_boundary(body):
    return c_trace_fold(body, TRY_ACT_SIG, "coli_iq2_gemv_outcome_traced",
                        "C30E_E1_TRACE_KIND_GEMV")


def c_try2_act_boundary(body):
    tr = body.count("q36_cctv_gpu_trace_request(")
    tc = body.count("coli_iq2_gemv_outcome_traced")
    fd = body.count("q36_cctv_gpu_fold(")
    if tr < 2:
        return fail("trace-request-missing",
                    "both GEMV boundaries of the gate+up pair must request a "
                    "trace (%d found)" % tr)
    if tc < 2:
        return fail("traced-variant-missing",
                    "both GEMV invocations must use the traced variant")
    if fd < 2:
        return fail("fold-missing",
                    "both GEMV observations must be folded independently")
    if body.find("C30E_E1_TRACE_KIND_GEMV") < 0:
        return fail("fold-kind-missing", "the fold kind is missing")
    return None


def c_multi_boundary(body):
    return c_trace_fold(body, MULTI_RAW_SIG, "coli_iq2_multi_outcome_traced",
                        "C30E_E1_TRACE_KIND_MULTI")


def c_e1_hook(body, hook, guard):
    h = body.find(hook)
    g = body.find(guard)
    if h < 0:
        return fail("hook-missing", "%s absent at the E1 v2 boundary" % hook)
    if g < 0:
        return fail("guard-missing", "the E1 opt-in guard is missing")
    if h > g:
        return fail("hook-mispositioned",
                    "%s must run BEFORE the E1 opt-in guard (CCTV must be "
                    "independent of Q36_E1_ACCOUNTING)" % hook)
    return None


def c_accept_hook(body):
    return c_e1_hook(body, "q36_cctv_gpu_accept_hook(",
                     "if (!q36_e1_v2_on()")


def c_scratch_hook(body):
    return c_e1_hook(body, "q36_cctv_gpu_scratch_hook(",
                     "if (!q36_e1_v2_on()) return;")


def c_begin_hook(body):
    return c_e1_hook(body, "q36_cctv_gpu_begin_hook(",
                     "if (!q36_e1_v2_on()) return;")


def c_forward_enter(body):
    fo = body.find("q36_cctv_gpu_forward_open()")
    inc = body.find("g_q36_cctv_forwards++")
    if fo < 0:
        return fail("window-open-missing",
                    "q36_cctv_gpu_forward_open absent when the forward "
                    "envelope opens")
    if inc >= 0 and fo < inc:
        return fail("window-open-mispositioned",
                    "the GPU window must arm after the forward is admitted")
    return None


def c_forward_close(body, name):
    fc = body.find("q36_cctv_gpu_forward_close()")
    if fc < 0:
        return fail("window-close-missing",
                    "q36_cctv_gpu_forward_close absent at %s" % name)
    obs = body.find("g_q36_cctv_observing = 0;")
    if obs >= 0 and fc < obs:
        return fail("window-close-mispositioned",
                    "the GPU window must close with the forward lifecycle")
    return None


def c_eligible(body):
    if "q36_cctv_metal_iq2_requested()" not in body or \
       "g_q36_cctv_gpu_admitted" not in body:
        return fail("accelerated-exclusion-missing",
                    "the accelerated-request CPU-only exclusion is absent")
    return None


def c_admission(body):
    ad = body.find("q36_cctv_gpu_profile_admit()")
    if ad < 0:
        return fail("admission-missing",
                    "q36_cctv_gpu_profile_admit absent at request ACCEPT")
    tb = body.find("C30E_TASK_BEGIN")
    if tb >= 0 and ad < tb:
        return fail("admission-mispositioned",
                    "GPU profile admission must follow the context begin "
                    "and the request admission records")
    return None


def c_finish(body):
    rf = body.find("q36_cctv_gpu_request_finish()")
    if rf < 0:
        return fail("scope-capture-missing",
                    "q36_cctv_gpu_request_finish absent at request closure")
    ds = body.find("c30e_cctv_capture_context_destroy(")
    if ds >= 0 and rf > ds:
        return fail("scope-capture-mispositioned",
                    "the final GPU scope must be captured BEFORE context "
                    "destruction")
    return None


def c_layer_enter(body):
    if "g_q36_cctv_layer_current_valid = 1;" not in body:
        return fail("layer-binding-missing",
                    "the actual layer index is not bound for GPU facts")
    return None


def c_gate(src):
    if "#define Q36_CCTV_METAL_CAMERA 1" not in src:
        return fail("gate-missing", "the Metal-camera profile gate is absent")
    for needle in ("defined(C30E_CCTV_METAL_ENABLED)",
                   "defined(COLI_METAL)",
                   "defined(C30E_CCTV_ENABLED)"):
        if needle not in src:
            return fail("gate-incomplete",
                        "the gate does not require %s" % needle)
    if '#include "c30e_e1_iq2_gpu_trace.h"' not in src:
        return fail("trace-include-missing",
                    "the M1 trace ABI header is not included")
    return None


def c_translation(src):
    for needle in ("q36_cctv_gpu_translate_kind",
                   "q36_cctv_gpu_translate_submission",
                   "q36_cctv_gpu_translate_terminal",
                   "q36_cctv_gpu_translate_publication",
                   "q36_cctv_gpu_translate_refusal"):
        if needle not in src:
            return fail("translation-missing",
                        "the explicit E1→CCTV translation table %s is absent"
                        % needle)
    if "C30E_E1_IQ2_GPU_TRACE_VERSION" not in src:
        return fail("trace-version-missing",
                    "the trace ABI version is not validated")
    return None


def c_trace_request(body):
    if "Q36_CCTV_GPU_CAP" not in body:
        return fail("cap-missing",
                    "the per-forward cap is not enforced in trace request")
    if "g_q36_cctv_gpu_window" not in body:
        return fail("window-missing",
                    "the observation window is not checked in trace request")
    return None


CHECKS = [
    ("gate",                 None,                   c_gate),          # whole file
    ("translation",          None,                   c_translation),   # whole file
    ("trace-request",        TRACE_REQ_SIG,          c_trace_request),
    ("gemv-boundary",        TRY_SIG,                c_gemv_boundary),
    ("try-act-boundary",     TRY_ACT_SIG,            c_try_act_boundary),
    ("try2-act-boundary",    TRY2_ACT_SIG,           c_try2_act_boundary),
    ("multi-boundary",       MULTI_RAW_SIG,          c_multi_boundary),
    ("accept-hook",          ACCEPT_SIG,             c_accept_hook),
    ("scratch-hook",         SCRATCH_SIG,            c_scratch_hook),
    ("begin-hook",           BEGIN_SIG,              c_begin_hook),
    ("forward-enter",        FWD_ENTER_SIG,          c_forward_enter),
    ("forward-leave",        FWD_LEAVE_SIG,          lambda b: c_forward_close(b, "forward leave")),
    ("forward-cancel",       FWD_CANCEL_SIG,         lambda b: c_forward_close(b, "forward cancel")),
    ("eligibility",          ELIGIBLE_SIG,           c_eligible),
    ("admission",            BEGIN_AT_ACCEPT_SIG,    c_admission),
    ("request-finish",       FINISH_SIG,             c_finish),
    ("layer-binding",        LAYER_ENTER_SIG,        c_layer_enter),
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
    print("SOURCE PLACEMENT: %s (%d/%d checks passed)" %
          ("FAIL" if failed else "PASS", len(results) - len(failed), len(results)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())