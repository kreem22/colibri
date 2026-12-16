#!/usr/bin/env python3
"""E2.3c1-M3R2 — bounded PRODUCTION BUILD-GATE source-placement verification
of the compiler-profile definition closure (the M3-F01 residual correction)
in c/Makefile.

Complements (and never replaces) the accepted M3 and M3R1 placement
verifiers: this checker verifies the M3R2 correction is placed in the actual
production Makefile:

  - operand-validated equivalent-form detection (the definition/undefinition
    OPERAND is validated, not the mere presence of a bare -D/-U option), so a
    legitimate separated/quoted non-camera definition stays permitted while
    protected camera/fixture/accelerator/qpack definitions are rejected in
    joined, separated and quoted forms;
  - the accelerator/qpack definition authority check on the purely external
    channels (the channels that carry the internally generated profile
    definitions — CFLAGS, QWEN36_CFLAGS — are excluded, preserving them);
  - preservation of the accepted carrier-origin checks, the METAL=1 COLI_METAL
    profile-consistency check, the internally generated COLI_METAL/QWEN36_QPACK
    definitions, and the two accepted M3 final-expansion checks;
  - the absence of the over-broad bare -D/-U token rejection (the M3-F01
    residual: it rejected legitimate separated non-camera definitions).

The historical M3R1 verifier (verify_c30e_m3r1_build_gate.py) is preserved
byte-identical; its `equivalent-forms-patterns` and `equivalent-forms-check`
needles encode the M3R1 exact spelling (the bare -D/-U token rejection) that
this correction necessarily supersedes. The equivalent obligation is carried
— strengthened — by this scoped verifier (contract §0M3R2, handover §48).

It never compiles, links or executes anything.

It emits one stable line per check:
    CHECK <id>: PASS
    CHECK <id>: FAIL [<token>] <detail>
and exits 0 only when every check passes. A negative source-mutation control
requires a specific CHECK id + token failure (and no verifier error), so a
crash or arbitrary nonzero exit cannot count as detection.

Usage: verify_c30e_m3r2_build_gate.py [path/to/Makefile]
Default path: c/Makefile (relative to the repository root).
"""
import sys

# (check id, failure token, needle that MUST be present, detail)
PRESENCE_CHECKS = [
    ("equivalent-forms-operand-check", "check-missing",
     "unauthorized compiler definition forms (separated -D/-U operands, quoted, or undefinition of protected camera/fixture/accelerator/qpack definitions) may not be supplied through any flag channel",
     "the operand-validated equivalent-form rejection check is missing"),
    ("equivalent-forms-operand-patterns", "check-missing",
     "COLI_METAL_LIFETIME_TEST% COLI_METAL% COLI_CUDA% COLI_VULKAN% COLI_XDNA% QWEN36_QPACK%",
     "the separated/quoted bare-operand patterns for the protected definitions are missing"),
    ("accelerator-qpack-external-check", "check-missing",
     "accelerator/qpack compile definitions (COLI_METAL/COLI_CUDA/COLI_VULKAN/COLI_XDNA/QWEN36_QPACK) are internally profile-driven and may not be supplied externally through any flag channel",
     "the accelerator/qpack external-injection rejection check is missing"),
    ("accelerator-qpack-external-channels", "check-missing",
     '-DCOLI_METAL% -DCOLI_CUDA% -DCOLI_VULKAN% -DCOLI_XDNA% -DQWEN36_QPACK%,$(subst ",,$(subst \',,$(CC) $(EXTRA_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) $(METALXX) $(QWEN36_LDFLAGS) $(QWEN36_CCTV_LDFLAGS)))',
     "the accelerator/qpack check does not target the purely external channels (CFLAGS/QWEN36_CFLAGS excluded)"),
    ("origin-carrier-cctv-cflags", "check-missing",
     '$(filter command line environment%,$(origin QWEN36_CCTV_CFLAGS))',
     "the accepted carrier-origin check for QWEN36_CCTV_CFLAGS was not preserved"),
    ("origin-carrier-qw6-cflags", "check-missing",
     '$(filter command line environment%,$(origin QWEN36_CFLAGS))',
     "the accepted carrier-origin check for QWEN36_CFLAGS was not preserved"),
    ("coli-metal-consistency", "check-missing",
     "METAL=1 requires the COLI_METAL compile definition in the effective qwen36 flags",
     "the accepted METAL=1 COLI_METAL profile-consistency check was not preserved"),
    ("internal-qpack-def-preserved", "def-missing",
     "QWEN36_CFLAGS  += -DQWEN36_QPACK",
     "the internally generated -DQWEN36_QPACK profile definition was not preserved"),
    ("internal-coli-metal-def-preserved", "def-missing",
     "CFLAGS   += -DCOLI_METAL",
     "the internally generated -DCOLI_METAL profile definition was not preserved"),
    ("m3-final-check-1-preserved", "check-missing",
     "fixture-only compile definitions (C30E_CCTV_CAPTURE_TEST/C30E_CCTV_TEST_HOOKS/C30E_CCTV_INTEGRATION_TEST/COLI_METAL_LIFETIME_TEST) may not be supplied through any flag channel",
     "the accepted M3 fixture-only final check was not preserved"),
    ("m3-final-check-2-preserved", "check-missing",
     "must be controlled by the Make variables, not an externally supplied flag channel (QWEN36_CCTV_CFLAGS override included)",
     "the accepted M3 Make-controlled final check was not preserved"),
]

# (check id, failure token, needle that MUST NOT be present, detail)
ABSENCE_CHECKS = [
    ("no-bare-d-u-rejection", "overbroad-rejection",
     "-D -U -DC30E_CCTV_ENABLED%",
     "the over-broad bare -D/-U token rejection is still present (it rejects legitimate separated non-camera definitions)"),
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
        print("M3R2 BUILD-GATE PLACEMENT: FAIL (%d checks failed)" % failures)
        return 1
    print("M3R2 BUILD-GATE PLACEMENT: PASS (all %d checks)"
          % (len(PRESENCE_CHECKS) + len(ABSENCE_CHECKS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())