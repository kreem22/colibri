#!/usr/bin/env python3
"""E2.3c1-M1 source-placement verifier for the IQ2 GPU observation trace.

Verifies that the trace markers in c/backend_metal.mm sit at the actual
execution boundaries of contract §1.2, inside the three traced outcome
functions, the lifetime-test submission helper, the delegation wrappers
and the trace helpers:

  R1  fresh trace init once per traced function, before the first early
      return (no stale facts across early returns or successive calls);
  R2  every result->refusal assignment has its trace mirror (same refusal
      constant) on the same or the next line;
  R3  the checked-workload stamp sits once per function, after the
      ARGUMENT refusal mirror and before the first resolve();
  R4  the encode timestamp stamp follows [e endEncoding]; (successful
      encoding boundary);
  R5  the commit stamp follows the actual COLI_IQ2_SUBMITTED flag in the
      production branch, and the lifetime helper is called with the trace;
  R6  the terminal mirror follows iq2_result_terminal() (observed/effective
      facts mirror the E1 classification exactly);
  R7  the publication mirror follows the actual COLI_IQ2_PUBLISHED flag;
  R8  the delegation wrappers call the traced variants with NULL;
  R9  the lifetime-test submission helper carries the trace parameter and
      stamps the actual commit boundary;
  R10 clock discipline: clock_gettime appears only inside the iq2_trace_now
      helper; iq2_trace_now is called only from iq2_trace_stamp; the traced
      outcome functions contain no direct clock reads;
  R11 the backend never imports or invokes the CCTV adapter (no c30e_cctv
      reference in backend_metal.mm/.h or the trace header).

Usage: verify_c30e_m1_trace_placement.py <backend_metal.mm path>
Exit 0 when every rule holds, 1 otherwise (each violation is printed).
"""
import re
import sys

BACKEND = sys.argv[1] if len(sys.argv) > 1 else "c/backend_metal.mm"

with open(BACKEND, encoding="utf-8") as f:
    text = f.read()
lines = text.split("\n")

errors = []


def err(rule, msg):
    errors.append(f"[{rule}] {msg}")


def find_functions(name):
    """Yield (start_line, end_line, body_lines) for each C++ function whose
    definition opens with `name(` at a line beginning (extern "C" or
    static). End is the first line that is exactly '}'."""
    out = []
    pat = re.compile(r"^(?:extern \"C\" |static )?[A-Za-z_][\w:* <>]*\b" +
                     re.escape(name) + r"\(")
    for i, line in enumerate(lines):
        if pat.match(line):
            # definition opening line (must have '{' on this or a following
            # line before any ';')
            j = i
            while j < len(lines) and "{" not in lines[j]:
                j += 1
                if j - i > 12 or ";" in lines[j - 1]:
                    break
            if j >= len(lines) or "{" not in lines[j]:
                continue
            k = j
            while k < len(lines) and lines[k] != "}":
                k += 1
            if k >= len(lines):
                continue
            out.append((i, k, lines[i:k + 1]))
    return out


def rule(fn_name, kind, expect_test_injected):
    fns = find_functions(fn_name + "_traced")
    if len(fns) != 1:
        err("R1", f"{fn_name}_traced: expected 1 definition, found {len(fns)}")
        return
    start, end, body = fns[0]
    # R1: init once, before the first early return.
    inits = [i for i, l in enumerate(body)
             if f"iq2_trace_init(trace, C30E_E1_TRACE_KIND_{kind})" in l]
    if len(inits) != 1:
        err("R1", f"{fn_name}: expected exactly one trace init, found {len(inits)}")
    else:
        first_ret = next((i for i, l in enumerate(body)
                          if re.search(r"return 0;", l)), None)
        if first_ret is None or inits[0] >= first_ret:
            err("R1", f"{fn_name}: trace init is not before the first early return")
    # R2: every refusal assignment mirrored.
    for i, l in enumerate(body):
        m = re.search(r"result->refusal\s*=\s*COLI_IQ2_REFUSAL_([A-Z_]+)", l)
        if not m:
            continue
        const = m.group(1)
        window = l + (body[i + 1] if i + 1 < len(body) else "")
        if f"iq2_trace_refusal(trace, COLI_IQ2_REFUSAL_{const})" not in window:
            err("R2", f"{fn_name}: refusal {const} at body line {i} has no mirror")
    if expect_test_injected:
        hits = sum(1 for l in body
                   if "iq2_trace_refusal(trace, COLI_IQ2_REFUSAL_TEST_INJECTED)" in l)
        if hits != 1:
            err("R2", f"{fn_name}: expected one TEST_INJECTED mirror, found {hits}")
    # R3: workload stamp between the ARGUMENT mirror and the first resolve.
    wl = [i for i, l in enumerate(body) if "iq2_trace_workload(trace," in l]
    if len(wl) != 1:
        err("R3", f"{fn_name}: expected exactly one workload stamp, found {len(wl)}")
    else:
        arg = next((i for i, l in enumerate(body)
                    if "iq2_trace_refusal(trace, COLI_IQ2_REFUSAL_ARGUMENT)" in l),
                   None)
        res = next((i for i, l in enumerate(body) if "resolve(" in l), None)
        if arg is None or res is None or not (arg < wl[0] < res):
            err("R3", f"{fn_name}: workload stamp not between ARGUMENT mirror and first resolve")
    # R4: encode stamp after endEncoding.
    for i, l in enumerate(body):
        if "[e endEncoding];" in l:
            nxt = body[i + 1] if i + 1 < len(body) else ""
            if "iq2_trace_stamp(trace, &trace->host_encode_ns)" not in nxt:
                err("R4", f"{fn_name}: encode stamp does not follow endEncoding")
    # R5: commit stamp after the production SUBMITTED flag; lifetime call
    # carries the trace.
    for i, l in enumerate(body):
        if "result->submission = COLI_IQ2_SUBMITTED;" in l:
            nxt = body[i + 1] if i + 1 < len(body) else ""
            if "iq2_trace_submitted(trace);" not in nxt:
                err("R5", f"{fn_name}: commit stamp does not follow SUBMITTED flag")
    lc = [l for l in body
          if "iq2_terminal_test_submit(cb, &lease_scope.bag, gate, result, trace)" in l]
    if len(lc) != 1:
        err("R5", f"{fn_name}: lifetime submit call with trace not found exactly once")
    # R6: terminal mirror after iq2_result_terminal (an explanatory comment
    # may intervene).
    for i, l in enumerate(body):
        if "iq2_result_terminal(result, cb.status, status);" in l:
            window = "\n".join(body[i + 1:i + 5])
            if "iq2_trace_terminal(trace, result);" not in window:
                err("R6", f"{fn_name}: terminal mirror does not follow classification")
    # R7: publication mirror after the PUBLISHED flag.
    pub = 0
    for i, l in enumerate(body):
        if "result->publication = COLI_IQ2_PUBLISHED;" in l:
            pub += 1
            nxt = body[i + 1] if i + 1 < len(body) else ""
            if "iq2_trace_published(trace);" not in nxt:
                err("R7", f"{fn_name}: publication mirror does not follow PUBLISHED flag")
    if pub != 1:
        err("R7", f"{fn_name}: expected one PUBLISHED flag site, found {pub}")
    # R10: no direct clock reads inside the traced function.
    for i, l in enumerate(body):
        if "clock_gettime" in l or "iq2_trace_now" in l:
            err("R10", f"{fn_name}: direct clock read at body line {i}")


for kind, expect_ti in (("GEMV", True), ("GEMM", False), ("MULTI", True)):
    name = {"GEMV": "coli_iq2_gemv_outcome", "GEMM": "coli_iq2_gemm_outcome",
            "MULTI": "coli_iq2_multi_outcome"}[kind]
    rule(name, kind, expect_ti)
    # R8: delegation wrapper calls the traced variant with NULL.
    wrap = [f for f in find_functions(name)
            if "NULL);" in "\n".join(f[2])]
    if len(wrap) != 1:
        err("R8", f"{name}: delegation wrapper not found")
    else:
        wbody = "\n".join(wrap[0][2])
        if f"{name}_traced(" not in wbody or "NULL);" not in wbody:
            err("R8", f"{name}: wrapper does not delegate with NULL trace")

# R9: lifetime-test submission helper.
submits = find_functions("iq2_terminal_test_submit")
if len(submits) != 1:
    err("R9", "iq2_terminal_test_submit: expected 1 definition")
else:
    start, end, body = submits[0]
    if "ColiIq2GpuTrace *trace" not in "\n".join(body[0:6]):
        err("R9", "lifetime helper lacks the trace parameter")
    found = False
    for i, l in enumerate(body):
        if "result->submission = COLI_IQ2_SUBMITTED;" in l:
            # the mirror may sit after an intervening comment line
            window = "\n".join(body[i + 1:i + 5])
            if "iq2_trace_submitted(trace);" in window:
                found = True
    if not found:
        err("R9", "lifetime helper does not stamp the commit boundary")

# R10: clock discipline (whole file): clock_gettime exactly once (inside
# the helper); iq2_trace_now referenced exactly twice (definition + the
# single call inside iq2_trace_stamp); the helper checks the trace/field
# for NULL before reading the clock.
now_fns = find_functions("iq2_trace_now")
if len(now_fns) != 1:
    err("R10", "iq2_trace_now: expected 1 definition")
else:
    body = now_fns[0][2]
    if not any("clock_gettime(CLOCK_MONOTONIC" in l for l in body):
        err("R10", "iq2_trace_now does not read CLOCK_MONOTONIC")
stamp_fns = find_functions("iq2_trace_stamp")
if len(stamp_fns) != 1:
    err("R10", "iq2_trace_stamp: expected 1 definition")
else:
    sbody = "\n".join(stamp_fns[0][2])
    if "iq2_trace_now(&ns)" not in sbody:
        err("R10", "iq2_trace_stamp does not call iq2_trace_now")
    if not any("if (!trace || !field) return;" in l for l in stamp_fns[0][2]):
        err("R10", "iq2_trace_stamp lacks the NULL-trace guard")
n_now = sum(1 for l in lines if "iq2_trace_now(" in l)
if n_now != 2:
    err("R10", f"iq2_trace_now referenced {n_now} times (expected 2: "
               "definition + the single guarded call)")
cg = [i for i, l in enumerate(lines) if "clock_gettime" in l]
if len(cg) != 1:
    err("R10", f"clock_gettime appears {len(cg)} times (expected 1, in the helper)")

# R11: no CCTV adapter import anywhere in the backend or trace header.
for path, content in ((BACKEND, text),):
    if "c30e_cctv" in content:
        err("R11", f"{path}: backend references the CCTV adapter")
with open("c/c30e_e1_iq2_gpu_trace.h", encoding="utf-8") as f:
    hdr = f.read()
if "c30e_cctv" in hdr:
    err("R11", "trace header references the CCTV adapter")
if "#include \"c30e_e1_iq2_result.h\"" not in hdr:
    err("R11", "trace header does not build on the frozen E1 result ABI")

if errors:
    print(f"PLACEMENT FAIL ({len(errors)} violations):")
    for e in errors:
        print("  " + e)
    sys.exit(1)
print("PLACEMENT OK: trace markers at the §1.2 boundaries; "
      "clock discipline and adapter isolation hold")
sys.exit(0)