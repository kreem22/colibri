#!/usr/bin/env python3
"""E2.3c1-M3R4 — bounded PRODUCTION BUILD-GATE source-placement verification
of the indirect flag-carrier authority closure in c/Makefile.

Complements (and never replaces) the accepted M3, M3R1, M3R2 and M3R3 placement
verifiers: this checker verifies the M3R4 correction is placed in the actual
production Makefile:

  - the INDIRECT flag-carrier authority: in the supported non-CUDA camera
    profiles QWEN36_CFLAGS / QWEN36_LDFLAGS derive from NOCUDA_CFLAGS /
    NOCUDA_LDFLAGS. Those downstream QWEN36_* variables have file origin, but
    the indirect carriers NOCUDA_CFLAGS / NOCUDA_LDFLAGS remain externally
    overridable. Each indirect carrier now contributes its value to the
    definition-authority channels ONLY when it is itself externally assigned
    (command line / environment), so an externally supplied contribution is
    never treated as internal merely because the downstream variable has file
    origin.
  - reuse of the accepted M3R3 exact-name validator UNCHANGED (the M3R4
    correction extends only the carrier-channel list; it does not redesign the
    validator): the quote/whitespace/separated-form normalization, the operand
    macro-name extraction, the -D/-U name extraction helpers and the
    origin-aware CFLAGS / QWEN36_CFLAGS contributions are all preserved.
  - preservation of the accepted carrier-origin checks, the METAL=1 COLI_METAL
    profile-consistency check and the internally generated COLI_METAL /
    QWEN36_QPACK definitions.

The historical M3, M3R1 and M3R2 verifiers are preserved byte-identical; their
implementation-specific prefix-pattern needles are superseded (documented in
contract §0M3R4 / handover §50 with an exact confinement). The M3R3 verifier is
preserved byte-identical and PASSES unchanged against the M3R4 Makefile (the
M3R4 correction only extends the carrier-channel list, so every M3R3 needle is
still present).

It never compiles, links or executes anything.

It emits one stable line per check:
    CHECK <id>: PASS
    CHECK <id>: FAIL [<token>] <detail>
and exits 0 only when every check passes. A negative source-mutation control
requires a specific CHECK id + token failure (and no verifier error), so a
crash or arbitrary nonzero exit cannot count as detection.

Usage: verify_c30e_m3r4_build_gate.py [path/to/Makefile]
Default path: c/Makefile (relative to the repository root).
"""
import sys

# (check id, failure token, needle that MUST be present, detail)
PRESENCE_CHECKS = [
    # --- M3R4 indirect flag-carrier authority (the correction) ---
    ("indirect-carrier-cflags-helper", "check-missing",
     "c30e_ext_nocuda_cflags = $(if $(filter command line environment%,$(origin NOCUDA_CFLAGS)),$(NOCUDA_CFLAGS),)",
     "the origin-aware external NOCUDA_CFLAGS contribution helper is missing"),
    ("indirect-carrier-ldflags-helper", "check-missing",
     "c30e_ext_nocuda_ldflags = $(if $(filter command line environment%,$(origin NOCUDA_LDFLAGS)),$(NOCUDA_LDFLAGS),)",
     "the origin-aware external NOCUDA_LDFLAGS contribution helper is missing"),
    ("authority-channels-indirect-carriers", "check-missing",
     "c30e_authority_channels = $(CC) $(EXTRA_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) $(METALXX) $(QWEN36_LDFLAGS) $(QWEN36_CCTV_LDFLAGS) $(call c30e_ext_cflags) $(call c30e_ext_qw6_cflags) $(call c30e_ext_nocuda_cflags) $(call c30e_ext_nocuda_ldflags)",
     "the definition-authority channels do not include the indirect-carrier contributions"),
    # --- accepted M3R3 exact-name validator reused UNCHANGED ---
    ("m3r3-def-names-reused", "check-missing",
     "c30e_def_names = $(filter $(2),$(foreach T,$(1),$(if $(filter -D%,$(T)),$(call c30e_tokname,$(T)),)))",
     "the accepted M3R3 -D macro-name extraction helper was not preserved"),
    ("m3r3-undef-names-reused", "check-missing",
     "c30e_undef_names = $(filter $(2),$(foreach T,$(1),$(if $(filter -U%,$(T)),$(call c30e_tokname,$(T)),)))",
     "the accepted M3R3 -U macro-name extraction helper was not preserved"),
    ("m3r3-norm-authority-reused", "check-missing",
     "c30e_norm_authority = $(call c30e_norm,$(c30e_authority_channels))",
     "the accepted M3R3 normalized-authority value was not preserved"),
    ("m3r3-origin-cflags-reused", "check-missing",
     "c30e_ext_cflags = $(if $(filter command line environment%,$(origin CFLAGS)),$(CFLAGS),)",
     "the accepted M3R3 origin-aware CFLAGS contribution was not preserved"),
    ("m3r3-origin-qw6-reused", "check-missing",
     "c30e_ext_qw6_cflags = $(if $(filter command line environment%,$(origin QWEN36_CFLAGS)),$(QWEN36_CFLAGS),)",
     "the accepted M3R3 origin-aware QWEN36_CFLAGS contribution was not preserved"),
    ("check5-exact-reused", "check-missing",
     "c30e_def_names,$(c30e_norm_authority),$(C30E_CAMERA_DEFS) $(C30E_FIXTURE_DEFS))$(call c30e_undef_names,$(c30e_norm_authority),$(C30E_PROTECTED_DEFS))",
     "the accepted M3R3 check (5) exact-name validation was not preserved"),
    ("check6-origin-reused", "check-missing",
     "c30e_def_names,$(c30e_norm_authority),$(C30E_ACCEL_QPACK_DEFS)",
     "the accepted M3R3 check (6) origin-aware authority was not preserved"),
    ("check5-message-preserved", "check-missing",
     "unauthorized compiler definition forms (separated -D/-U operands, quoted, or undefinition of protected camera/fixture/accelerator/qpack definitions) may not be supplied through any flag channel",
     "the check (5) rejection message was not preserved"),
    ("check6-message-preserved", "check-missing",
     "accelerator/qpack compile definitions (COLI_METAL/COLI_CUDA/COLI_VULKAN/COLI_XDNA/QWEN36_QPACK) are internally profile-driven and may not be supplied externally through any flag channel",
     "the check (6) rejection message was not preserved"),
    # --- further accepted preservation ---
    ("origin-carrier-cctv-cflags", "check-missing",
     "$(filter command line environment%,$(origin QWEN36_CCTV_CFLAGS))",
     "the accepted carrier-origin check for QWEN36_CCTV_CFLAGS was not preserved"),
    ("origin-carrier-qw6-cflags", "check-missing",
     "$(filter command line environment%,$(origin QWEN36_CFLAGS))",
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
]

# (check id, failure token, needle that MUST NOT be present, detail)
ABSENCE_CHECKS = [
    ("no-bare-operand-prefix-list", "root-cause-present",
     "COLI_METAL_LIFETIME_TEST% COLI_METAL% COLI_CUDA% COLI_VULKAN% COLI_XDNA% QWEN36_QPACK%",
     "the M3R2 prefix-based bare-operand pattern list is still present (it rejects distinct names sharing a protected prefix)"),
    ("no-accel-prefix-channel-exclusion", "root-cause-present",
     '-DCOLI_METAL% -DCOLI_CUDA% -DCOLI_VULKAN% -DCOLI_XDNA% -DQWEN36_QPACK%,$(subst ",,$(subst \',,$(CC) $(EXTRA_CFLAGS)',
     "the M3R2 prefix accelerator pattern with the CFLAGS/QWEN36_CFLAGS channel exclusion is still present"),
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
        print("M3R4 BUILD-GATE PLACEMENT: FAIL (%d checks failed)" % failures)
        return 1
    print("M3R4 BUILD-GATE PLACEMENT: PASS (all %d checks)"
          % (len(PRESENCE_CHECKS) + len(ABSENCE_CHECKS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())