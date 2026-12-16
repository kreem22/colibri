#!/usr/bin/env python3
"""E2.3c1-Q-R2 — bounded PRODUCTION SOURCE-PLACEMENT verification of the typed
computational camera call sites in qwen36.c.

This is deliberately a small structural checker, not a static-analysis
framework. It reads one source file, extracts only the four relevant production
functions (step_ex_control, layers_forward_control, q36_spec_step,
q36_serve_start) by brace matching, and asserts that each camera hook invocation
is present at the correct position relative to the computational boundary it
must observe. It never compiles or executes inference and never reproduces the
production control flow in a synthetic fixture.

It emits one stable line per check:
    CHECK <id>: PASS
    CHECK <id>: FAIL [<token>] <detail>
and exits 0 only when every check passes. A negative source-mutation control
requires a specific CHECK id + token failure (and no verifier error), so a
compilation failure, crash or arbitrary nonzero exit cannot count as detection.

Usage: check_qwen36_cctv_call_sites.py [path/to/qwen36.c]
Default path: c/qwen36.c (relative to the repository root).
"""
import sys

FWD_SIG = "static float *step_ex_control("
LAYERS_SIG = "static int layers_forward_control("
SPEC_SIG = "static float *q36_spec_step("
SERVE_SIG = "static int q36_serve_start("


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
    d = src.find(signature)
    if d < 0:
        raise ValueError("function signature not found: " + signature)
    o = src.find("{", d)
    if o < 0:
        raise ValueError("function body not found: " + signature)
    c = match_brace(src, o)
    if c < 0:
        raise ValueError("unbalanced function body: " + signature)
    return src[o:c + 1]


def block(body, marker):
    """The brace block beginning at the first '{' at/after marker, or None."""
    i = body.find(marker)
    if i < 0:
        return None
    o = body.find("{", i)
    if o < 0:
        return None
    c = match_brace(body, o)
    if c < 0:
        return None
    return body[o:c + 1]


def fail(token, detail):
    return "[%s] %s" % (token, detail)


# --- production checks ------------------------------------------------------

def c_forward_enter(body):
    fe = body.find("q36_cctv_forward_enter(c, S)")
    lf = body.find("layers_forward_control(")
    if fe < 0:
        return fail("forward-enter-missing",
                    "q36_cctv_forward_enter(c, S) absent at step_ex_control entry")
    if lf >= 0 and fe > lf:
        return fail("forward-enter-mispositioned",
                    "forward-enter hook after the layers boundary")
    return None


def c_forward_leave(body):
    fl = body.find("q36_cctv_forward_leave()")
    pr = body.find("q36_prefill_chunk_record(now_s() - chunk_started);")
    ret = body.rfind("return logit;")
    if fl < 0:
        return fail("forward-leave-missing",
                    "q36_cctv_forward_leave() absent on the normal return path")
    if pr < 0 or fl < pr or ret < 0 or fl > ret:
        return fail("forward-leave-mispositioned",
                    "forward-leave not between completed layers and normal return")
    return None


def c_cancel_stopped(body):
    b = block(body, "if (stopped) {")
    if b is None:
        return fail("cancel-stopped-block-missing", "stopped path not found")
    ab = b.find("q36_prefill_abort(m);")
    cc = b.find("q36_cctv_forward_cancel();")
    rn = b.find("return NULL;")
    if cc < 0:
        return fail("cancel-stopped-missing",
                    "q36_cctv_forward_cancel() absent on the stopped path")
    if ab < 0 or cc < ab or rn < 0 or cc > rn:
        return fail("cancel-stopped-mispositioned",
                    "stopped cancel not after prefill_abort and before return NULL")
    return None


def c_cancel_failed(body):
    b = block(body, "if (layers_forward_control(")
    if b is None:
        return fail("cancel-failed-block-missing", "failed-layer path not found")
    ab = b.find("q36_prefill_abort(m);")
    cc = b.find("q36_cctv_forward_cancel();")
    if cc < 0:
        return fail("cancel-failed-missing",
                    "q36_cctv_forward_cancel() absent on the failed-layer path")
    if ab < 0 or cc < ab:
        return fail("cancel-failed-mispositioned",
                    "failed-layer cancel not after prefill_abort")
    return None


def c_layer_enter(body):
    b = block(body, "for (int i = layer_begin; i < layer_end; i++) {")
    if b is None:
        return fail("layer-enter-block-missing", "layer loop not found")
    le = b.find("q36_cctv_layer_enter(i)")
    a = b.find("attention(m, l, i,")
    mo = b.find("moe(m, l, i,")
    if le < 0:
        return fail("layer-enter-missing",
                    "q36_cctv_layer_enter(i) absent at the layer boundary")
    if a < 0 or mo < 0 or le > a or le > mo:
        return fail("layer-enter-mispositioned",
                    "layer-enter not before attention/deltanet/MoE")
    return None


def c_op_attention(body):
    e1 = body.find("q36_cctv_op_enter(i, 1)")
    a = body.find("attention(m, l, i,")
    leave = body.find("q36_cctv_op_leave()", a) if a >= 0 else -1
    if e1 < 0:
        return fail("op-attention-missing",
                    "q36_cctv_op_enter(i, 1) absent at the attention boundary")
    if a < 0 or leave < 0 or not (e1 < a < leave):
        return fail("op-attention-mispositioned",
                    "attention op-enter not before attention / op-leave after")
    return None


def c_op_deltanet(body):
    e0 = body.find("q36_cctv_op_enter(i, 0)")
    d = body.find("deltanet(m, l, i,")
    leave = body.find("q36_cctv_op_leave()", d) if d >= 0 else -1
    if e0 < 0:
        return fail("op-deltanet-missing",
                    "q36_cctv_op_enter(i, 0) absent at the DeltaNet boundary")
    if d < 0 or leave < 0 or not (e0 < d < leave):
        return fail("op-deltanet-mispositioned",
                    "DeltaNet op-enter not before deltanet / op-leave after")
    return None


def c_moe(body):
    me = body.find("q36_cctv_moe_enter(i)")
    mo = body.find("moe(m, l, i,")
    ml = body.find("q36_cctv_moe_leave()", mo) if mo >= 0 else -1
    if me < 0:
        return fail("moe-boundary-missing",
                    "q36_cctv_moe_enter(i) absent at the MoE boundary")
    if mo < 0 or ml < 0 or not (me < mo < ml):
        return fail("moe-boundary-mispositioned",
                    "MoE enter not before moe() / leave after")
    return None


def c_layer_leave(body):
    b = block(body, "for (int i = layer_begin; i < layer_end; i++) {")
    if b is None:
        return fail("layer-leave-block-missing", "layer loop not found")
    ll = b.find("q36_cctv_layer_leave()")
    mo = b.find("moe(m, l, i,")
    if ll < 0:
        return fail("layer-leave-missing",
                    "q36_cctv_layer_leave() absent at the layer end")
    if mo < 0 or ll < mo:
        return fail("layer-leave-mispositioned",
                    "layer-leave not after the completed MoE boundary")
    return None


def c_prefill_marker(body):
    b = block(body, "if (!prefill_control && reuse < np) {")
    if b is None:
        return fail("prefill-marker-block-missing", "prefill call site not found")
    pm = b.find("q36_cctv_phase_set(Q36_CCTV_PHASE_PREFILL)")
    sc = b.find("step_ex_control(m, ids + reuse,")
    if pm < 0:
        return fail("prefill-marker-missing",
                    "PREFILL phase marker absent before the prefill forward")
    if sc < 0 or pm > sc:
        return fail("prefill-marker-mispositioned",
                    "PREFILL phase marker not before step_ex_control")
    return None


def c_prefill_rows(body):
    needle = "step_ex_control(m, ids + reuse, np - reuse, reuse, 1,"
    if body.find(needle) < 0:
        return fail("prefill-rows-mismatch",
                    "prefill forward does not pass processed rows np - reuse")
    return None


def c_full_restore(body):
    b = block(body, "if (reuse == np)")
    if b is None:
        return fail("full-restore-block-missing", "full-restore branch not found")
    if "q36_cctv_phase_set(Q36_CCTV_PHASE_PREFILL)" in b:
        return fail("full-restore-prefill-fabricated",
                    "full-restore branch sets a PREFILL marker")
    if "step_ex_control" in b:
        return fail("full-restore-forward-fabricated",
                    "full-restore branch invokes a prefill forward")
    return None


def c_decode_marker(body):
    b = block(body, "if (!k) {")
    if b is None:
        return fail("decode-marker-block-missing", "ordinary decode branch not found")
    dm = b.find("q36_cctv_phase_set(Q36_CCTV_PHASE_DECODE)")
    st = b.find("step(m, &tok, 1, pos)")
    if dm < 0:
        return fail("decode-marker-missing",
                    "DECODE phase marker absent on the ordinary single-row step")
    if st < 0 or dm > st:
        return fail("decode-marker-mispositioned",
                    "DECODE phase marker not before step(m, &tok, 1, pos)")
    return None


def c_verify_boundary(body):
    vb = body.find("q36_cctv_verify_boundary(&m->c, S)")
    sx = body.find("step_ex(m, sp->ids, S, pos, S)")
    if vb < 0:
        return fail("verify-boundary-missing",
                    "q36_cctv_verify_boundary absent on the speculative branch")
    if sx < 0 or vb > sx:
        return fail("verify-boundary-mispositioned",
                    "verify boundary not before the speculative forward")
    return None


CHECKS = [
    ("forward-enter",        FWD_SIG,    c_forward_enter),
    ("forward-leave",        FWD_SIG,    c_forward_leave),
    ("cancel-stopped",       FWD_SIG,    c_cancel_stopped),
    ("cancel-failed",        FWD_SIG,    c_cancel_failed),
    ("layer-enter",          LAYERS_SIG, c_layer_enter),
    ("op-attention",         LAYERS_SIG, c_op_attention),
    ("op-deltanet",          LAYERS_SIG, c_op_deltanet),
    ("moe-boundary",         LAYERS_SIG, c_moe),
    ("layer-leave",          LAYERS_SIG, c_layer_leave),
    ("prefill-marker",       SERVE_SIG,  c_prefill_marker),
    ("prefill-rows",         SERVE_SIG,  c_prefill_rows),
    ("full-restore-exclusion", SERVE_SIG, c_full_restore),
    ("decode-marker",        SPEC_SIG,   c_decode_marker),
    ("verify-boundary",      SPEC_SIG,   c_verify_boundary),
]


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "c/qwen36.c"
    with open(path, "r") as handle:
        src = handle.read()
    results = []
    bodies = {}
    for cid, sig, test in CHECKS:
        try:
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
