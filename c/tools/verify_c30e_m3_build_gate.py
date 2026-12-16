#!/usr/bin/env python3
"""E2.3c1-M3 — bounded PRODUCTION BUILD-GATE source-placement verification of
the Metal camera build-gate amendment in c/Makefile.

Complements (and never replaces) the accepted M2/M2R1/M2R2 placement
verifiers and the M3 build qualification campaign: this checker verifies the
authorized build-gate amendment is placed in the actual production Makefile:

  - the explicit C30E_CCTV_METAL_ENABLED profile variable (default 0, exactly
    0 or 1) with the three explicit prerequisite/opt-in gates (requires
    C30E_CCTV_ENABLED=1, requires METAL=1, CCTV+METAL requires the explicit
    opt-in) and the accelerator exclusion;
  - the preserved existing CPU-only CCTV gate, the preserved macOS Metal
    restriction and the preserved target-private adapter/recorder wiring;
  - the compile-definition authority: the new camera definition is carried
    ONLY by the Qwen-target-private QWEN36_CCTV_CFLAGS, never by the shared
    CFLAGS, and every externally suppliable flag channel the production
    qwen36 recipe expands is checked for fixture-only and Make-controlled
    definitions (C30E_CCTV_CAPTURE_TEST / C30E_CCTV_TEST_HOOKS /
    C30E_CCTV_INTEGRATION_TEST / COLI_METAL_LIFETIME_TEST and
    C30E_CCTV_ENABLED / C30E_CCTV_METAL_ENABLED);
  - the configuration fingerprint binds the new profile (the opt-in variable,
    the METAL switch, the compilers, the target-private objects and the link
    inputs);
  - the object/link integrity: the M1 private trace and frozen E1 result
    headers are real prerequisites of backend_metal.o and of the qwen36
    link (no stale production object can silently satisfy a link), and the
    accepted temporary-executable/atomic-replacement behavior is preserved.

It never compiles, links or executes anything.

It emits one stable line per check:
    CHECK <id>: PASS
    CHECK <id>: FAIL [<token>] <detail>
and exits 0 only when every check passes. A negative source-mutation control
requires a specific CHECK id + token failure (and no verifier error), so a
crash or arbitrary nonzero exit cannot count as detection.

Usage: verify_c30e_m3_build_gate.py [path/to/Makefile]
Default path: c/Makefile (relative to the repository root).
"""
import sys

# (check id, failure token, needle that MUST be present, detail)
PRESENCE_CHECKS = [
    ("gate-declared", "def-missing",
     "C30E_CCTV_METAL_ENABLED ?= 0",
     "the explicit Metal camera profile variable is not declared with default 0"),
    ("gate-exact-value", "def-missing",
     "C30E_CCTV_METAL_ENABLED must be exactly 0 or 1",
     "the C30E_CCTV_METAL_ENABLED exactly-0-or-1 validation is missing"),
    ("requires-cctv", "def-missing",
     "C30E_CCTV_METAL_ENABLED=1 requires C30E_CCTV_ENABLED=1",
     "the Metal camera profile does not explicitly require the CCTV build"),
    ("requires-metal", "def-missing",
     "C30E_CCTV_METAL_ENABLED=1 requires METAL=1",
     "the Metal camera profile does not explicitly require METAL=1"),
    ("explicit-optin", "def-missing",
     "requires the explicit C30E_CCTV_METAL_ENABLED=1 Metal camera profile",
     "CCTV=1 with METAL=1 does not require the explicit Metal camera opt-in"),
    ("accel-exclusion", "def-missing",
     "qualified only for the synchronous IQ2 Metal camera profile; disable CUDA/HIP/Vulkan/XDNA",
     "the Metal camera profile does not exclude CUDA/HIP/Vulkan/XDNA"),
    ("cctv-cpu-gate-preserved", "def-missing",
     "qualified only for the CPU-only or explicit Metal-camera qwen36 target",
     "the existing CCTV accelerator-exclusion gate was not preserved"),
    ("macos-restriction-preserved", "def-missing",
     "METAL=1 is supported only on macOS",
     "the existing macOS restriction for METAL=1 was not preserved"),
    ("metal-camera-def-private", "def-missing",
     "QWEN36_CCTV_CFLAGS += -DC30E_CCTV_METAL_ENABLED=1",
     "the camera definition is not carried by the Qwen-target-private CCTV flags"),
    ("injection-metal-camera-def", "def-missing",
     "-DC30E_CCTV_METAL_ENABLED%,$(CFLAGS) $(EXTRA_CFLAGS)",
     "external injection of the Metal camera definition is not rejected on the CFLAGS/EXTRA_CFLAGS channel"),
    ("injection-lifetime-test", "def-missing",
     "-DCOLI_METAL_LIFETIME_TEST%,$(CFLAGS) $(EXTRA_CFLAGS)",
     "external injection of the fixture-only COLI_METAL_LIFETIME_TEST definition is not rejected"),
    ("final-expansion-fixture-authority", "def-missing",
     "fixture-only compile definitions (C30E_CCTV_CAPTURE_TEST",
     "the final-expansion fixture-only definition authority check is missing"),
    ("final-expansion-controlled-authority", "def-missing",
     "must be controlled by the Make variables, not an externally supplied flag channel",
     "the final-expansion Make-controlled definition authority check is missing"),
    ("final-expansion-channels", "def-missing",
     "-DCOLI_METAL_LIFETIME_TEST%,$(CC) $(CFLAGS) $(EXTRA_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) $(METALXX) $(QWEN36_CFLAGS) $(QWEN36_CCTV_CFLAGS) $(QWEN36_LDFLAGS) $(QWEN36_CCTV_LDFLAGS)",
     "the final-expansion check does not cover every externally suppliable recipe flag channel"),
    ("fingerprint-binds-profile", "def-missing",
     "C30E_CCTV_METAL_ENABLED=$(C30E_CCTV_METAL_ENABLED)|METAL=$(METAL)|CC=$(CC)|METALXX=$(METALXX)",
     "the configuration fingerprint does not bind the Metal camera profile and compilers"),
    ("fingerprint-binds-objects", "def-missing",
     "OBJ=$(strip $(QWEN36_CCTV_OBJ) $(QWEN36_QPACK_OBJ) $(QWEN36_TIER_OBJ) $(METAL_OBJ))",
     "the configuration fingerprint does not bind the target-private objects and backend"),
    ("backend-m1-header-deps", "def-missing",
     "backend_metal.o: backend_metal.mm backend_metal.h affine_quant.h c30e_e1_iq2_gpu_trace.h c30e_e1_iq2_result.h",
     "backend_metal.o does not depend on the M1 private trace / frozen E1 result headers"),
    ("qwen36-link-header-deps", "def-missing",
     "qwen36$(EXE): qwen36.c c30e_e1_iq2_accounting.h c30e_cctv_capture.h c30e_e1_iq2_result.h c30e_e1_iq2_gpu_trace.h",
     "the qwen36 link does not depend on the headers qwen36.c includes (stale-link risk)"),
    ("atomic-link-preserved", "def-missing",
     "QWEN36_CCTV_LINK_OUTPUT = qwen36$(EXE).c30e-cctv-tmp",
     "the accepted temporary-executable/atomic-replacement behavior was not preserved"),
    ("cctv-obj-wiring-preserved", "def-missing",
     "QWEN36_CCTV_OBJ = qwen36_c30e_cctv_observer.o qwen36_c30e_cctv_capture.o",
     "the target-private adapter/recorder wiring was not preserved"),
]

# (check id, failure token, needle that MUST NOT be present, detail)
ABSENCE_CHECKS = [
    ("no-shared-cflags-camera-def", "def-misplaced",
     "CFLAGS   += -DC30E_CCTV_METAL_ENABLED",
     "the camera definition was added to the shared CFLAGS (not Qwen-target-private)"),
    ("no-shared-cflags-cctv-def", "def-misplaced",
     "CFLAGS   += -DC30E_CCTV_ENABLED",
     "the CCTV definition was added to the shared CFLAGS (not Qwen-target-private)"),
]


def main():
    if len(sys.argv) > 2:
        print("CHECK verifier-error: FAIL [usage] expected at most one path argument")
        return 2
    path = sys.argv[1] if len(sys.argv) == 2 else "c/Makefile"
    try:
        with open(path, "r", encoding="utf-8") as handle:
            source = handle.read()
    except OSError as error:
        print("CHECK verifier-error: FAIL [unreadable] %s" % error)
        return 2

    failures = 0
    for check_id, token, needle, detail in PRESENCE_CHECKS:
        if needle in source:
            print("CHECK %s: PASS" % check_id)
        else:
            print("CHECK %s: FAIL [%s] %s" % (check_id, token, detail))
            failures += 1
    for check_id, token, needle, detail in ABSENCE_CHECKS:
        if needle not in source:
            print("CHECK %s: PASS" % check_id)
        else:
            print("CHECK %s: FAIL [%s] %s" % (check_id, token, detail))
            failures += 1

    if failures:
        print("BUILD-GATE PLACEMENT: FAIL (%d checks failed)" % failures)
        return 1
    print("BUILD-GATE PLACEMENT: PASS (all %d checks)" % (len(PRESENCE_CHECKS) + len(ABSENCE_CHECKS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())