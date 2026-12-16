#!/usr/bin/env python3
"""E2.3c1-M3R1 — bounded PRODUCTION BUILD-GATE source-placement verification
of the build-authority (M3-F01) and object-configuration-integrity (M3-F02)
corrections in c/Makefile.

Complements (and never replaces) the accepted M3 build-gate placement
verifier: this checker verifies the M3R1 corrections are placed in the
actual production Makefile:

  - M3-F01: the carrier-authority origin checks for QWEN36_CCTV_CFLAGS and
    QWEN36_CFLAGS; the METAL=1 COLI_METAL profile-consistency check; the
    equivalent-forms check (bare -D/-U, quote-normalized camera/fixture
    definitions and -U undefinition forms) on every external channel; and
    the preservation of the two accepted M3 final-expansion checks (their
    tokens must keep firing first for the accepted M3 negative controls);
  - M3-F02: the METALXX backend-configuration stamp mechanism (parse-time
    comparison + .PHONY force target), the backend_metal.o rule's
    configuration-force dependency, and the success-conditional stamp write
    in the backend object recipe.

It never compiles, links or executes anything.

It emits one stable line per check:
    CHECK <id>: PASS
    CHECK <id>: FAIL [<token>] <detail>
and exits 0 only when every check passes. A negative source-mutation control
requires a specific CHECK id + token failure (and no verifier error), so a
crash or arbitrary nonzero exit cannot count as detection.

Usage: verify_c30e_m3r1_build_gate.py [path/to/Makefile]
Default path: c/Makefile (relative to the repository root).
"""
import sys

# (check id, failure token, needle that MUST be present, detail)
PRESENCE_CHECKS = [
    ("origin-carrier-cctv-cflags", "check-missing",
     '$(filter command line environment%,$(origin QWEN36_CCTV_CFLAGS))',
     "the carrier-authority origin check for QWEN36_CCTV_CFLAGS is missing"),
    ("origin-carrier-cctv-cflags-msg", "check-missing",
     "QWEN36_CCTV_CFLAGS is Make-controlled and may not be supplied externally",
     "the carrier-authority rejection reason for QWEN36_CCTV_CFLAGS is missing"),
    ("origin-carrier-qw6-cflags", "check-missing",
     '$(filter command line environment%,$(origin QWEN36_CFLAGS))',
     "the carrier-authority origin check for QWEN36_CFLAGS is missing"),
    ("origin-carrier-qw6-cflags-msg", "check-missing",
     "QWEN36_CFLAGS is Make-controlled and may not be supplied externally",
     "the carrier-authority rejection reason for QWEN36_CFLAGS is missing"),
    ("coli-metal-consistency", "check-missing",
     "METAL=1 requires the COLI_METAL compile definition in the effective qwen36 flags",
     "the METAL=1 COLI_METAL profile-consistency check is missing"),
    ("coli-metal-consistency-guard", "check-missing",
     "ifeq (,$(filter -DCOLI_METAL,$(QWEN36_CFLAGS)))",
     "the COLI_METAL consistency filter on QWEN36_CFLAGS is missing"),
    ("equivalent-forms-check", "check-missing",
     "unauthorized compiler definition forms (separated -D/-U, quoted, or undefinition",
     "the equivalent-forms (separated/quoted/-U) rejection check is missing"),
    ("equivalent-forms-patterns", "check-missing",
     "-D -U -DC30E_CCTV_ENABLED% -DC30E_CCTV_METAL_ENABLED% -UC30E_CCTV_ENABLED% -UC30E_CCTV_METAL_ENABLED% -UCOLI_METAL%",
     "the equivalent-forms filter patterns are missing"),
    ("equivalent-forms-quote-normalization", "check-missing",
     "$(subst \",,$(subst ',,$(CC) $(CFLAGS) $(EXTRA_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) $(METALXX) $(QWEN36_CFLAGS) $(QWEN36_LDFLAGS) $(QWEN36_CCTV_LDFLAGS)))",
     "the quote-normalized external channel expansion is missing"),
    ("m3-final-check-1-preserved", "check-missing",
     "fixture-only compile definitions (C30E_CCTV_CAPTURE_TEST/C30E_CCTV_TEST_HOOKS/C30E_CCTV_INTEGRATION_TEST/COLI_METAL_LIFETIME_TEST) may not be supplied through any flag channel",
     "the accepted M3 fixture-only final check was not preserved"),
    ("m3-final-check-2-preserved", "check-missing",
     "must be controlled by the Make variables, not an externally supplied flag channel (QWEN36_CCTV_CFLAGS override included)",
     "the accepted M3 Make-controlled final check was not preserved"),
    ("backend-config-stamp", "check-missing",
     "METAL_BACKEND_CONFIG_OLD := $(shell cat .metal-backend-build-config 2>/dev/null)",
     "the backend METALXX configuration stamp comparison is missing"),
    ("backend-config-force-target", "check-missing",
     "METAL_BACKEND_CONFIG_FORCE = backend-metal-config-changed",
     "the backend configuration force target is missing"),
    ("backend-object-force-dep", "check-missing",
     "backend_metal.o: backend_metal.mm backend_metal.h affine_quant.h c30e_e1_iq2_gpu_trace.h c30e_e1_iq2_result.h $(METAL_BACKEND_CONFIG_FORCE)",
     "backend_metal.o does not depend on the backend configuration force"),
    ("backend-stamp-success-write", "check-missing",
     "$(METALXX) -c backend_metal.mm -o $@ && printf '%s\\n' '$(subst ','\\'',$(METAL_BACKEND_CONFIG))' > .metal-backend-build-config",
     "the backend object recipe does not write the configuration stamp on success"),
]

# (check id, failure token, needle that MUST NOT be present, detail)
ABSENCE_CHECKS = [
    ("no-override-on-carriers", "detection-masked",
     "override QWEN36_CCTV_CFLAGS",
     "an `override` directive on the carrier would mask the origin detection"),
    ("no-override-qw6-cflags", "detection-masked",
     "override QWEN36_CFLAGS",
     "an `override` directive on QWEN36_CFLAGS would mask the origin detection"),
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
        print("M3R1 BUILD-GATE PLACEMENT: FAIL (%d checks failed)" % failures)
        return 1
    print("M3R1 BUILD-GATE PLACEMENT: PASS (all %d checks)"
          % (len(PRESENCE_CHECKS) + len(ABSENCE_CHECKS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())