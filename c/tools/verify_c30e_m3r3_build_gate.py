#!/usr/bin/env python3
"""E2.3c1-M3R3 — bounded PRODUCTION BUILD-GATE source-placement verification
of the external definition authority closure (the M3-F01 root-cause correction)
in c/Makefile.

Complements (and never replaces) the accepted M3, M3R1 and M3R2 placement
verifiers: this checker verifies the M3R3 correction is placed in the actual
production Makefile:

  - the protected definition set and the EXACT macro-name validation
    (quote/whitespace normalization, separated-form collapse, operand name
    extraction up to the first '=', exact set membership), so a distinct
    legitimate macro name sharing a protected prefix is NOT rejected and a
    token that is not a -D/-U operand is never treated as one;
  - the ORIGIN-AWARE external definition authority: the dual-carrier channels
    CFLAGS / QWEN36_CFLAGS contribute their value ONLY when externally assigned
    (command line / environment), closing the M3R3 external-authority finding
    (a quoted/joined accelerator definition injected through an external CFLAGS)
    while preserving the internally generated -DCOLI_METAL / -DQWEN36_QPACK on a
    file-built channel;
  - preservation of the accepted carrier-origin checks, the METAL=1 COLI_METAL
    profile-consistency check, the internally generated COLI_METAL/QWEN36_QPACK
    definitions, the two accepted M3 final-expansion checks and their error
    messages, and the Qwen-target-private carrier scope.

Historical verifier supersession (documented, contract §0M3R3 / handover §49):
the historical M3R2 verifier (verify_c30e_m3r2_build_gate.py) is preserved
byte-identical. Its `equivalent-forms-operand-patterns` and
`accelerator-qpack-external-channels` needles encode the M3R2 PREFIX-pattern
spellings (the bare-operand prefix list and the CFLAGS/QWEN36_CFLAGS channel
exclusion) that this root-cause correction necessarily supersedes; against the
M3R3-corrected Makefile EXACTLY those two checks fail and every other M3R2 check
still passes (the M3R3 campaign documents this confinement). The equivalent —
strengthened — obligation is carried by this scoped verifier.

It never compiles, links or executes anything.

It emits one stable line per check:
    CHECK <id>: PASS
    CHECK <id>: FAIL [<token>] <detail>
and exits 0 only when every check passes. A negative source-mutation control
requires a specific CHECK id + token failure (and no verifier error), so a
crash or arbitrary nonzero exit cannot count as detection.

Usage: verify_c30e_m3r3_build_gate.py [path/to/Makefile]
Default path: c/Makefile (relative to the repository root).
"""
import sys

# (check id, failure token, needle that MUST be present, detail)
PRESENCE_CHECKS = [
    ("protected-set-defined", "check-missing",
     "C30E_PROTECTED_DEFS = C30E_CCTV_ENABLED C30E_CCTV_METAL_ENABLED C30E_CCTV_CAPTURE_TEST C30E_CCTV_TEST_HOOKS C30E_CCTV_INTEGRATION_TEST COLI_METAL_LIFETIME_TEST COLI_METAL COLI_CUDA COLI_VULKAN COLI_XDNA QWEN36_QPACK",
     "the exact protected definition set is missing"),
    ("protected-subsets-defined", "check-missing",
     "C30E_ACCEL_QPACK_DEFS = COLI_METAL COLI_CUDA COLI_VULKAN COLI_XDNA QWEN36_QPACK",
     "the accelerator/qpack protected subset is missing"),
    ("exact-name-normalization", "check-missing",
     'c30e_norm = $(subst -U ,-U,$(subst -D ,-D,$(strip $(foreach w,$(subst ",,$(subst \',,$(1))),$(w) ))))',
     "the quote/whitespace/separated-form normalization is missing"),
    ("exact-name-extraction", "check-missing",
     "c30e_tokname = $(word 1,$(subst =, ,$(if $(filter -D%,$(1)),$(patsubst -D%,%,$(1)),$(patsubst -U%,%,$(1)))))",
     "the operand macro-name extraction is missing"),
    ("def-names-helper", "check-missing",
     "c30e_def_names = $(filter $(2),$(foreach T,$(1),$(if $(filter -D%,$(T)),$(call c30e_tokname,$(T)),)))",
     "the -D macro-name extraction helper is missing"),
    ("undef-names-helper", "check-missing",
     "c30e_undef_names = $(filter $(2),$(foreach T,$(1),$(if $(filter -U%,$(T)),$(call c30e_tokname,$(T)),)))",
     "the -U macro-name extraction helper is missing"),
    ("origin-aware-cflags", "check-missing",
     "c30e_ext_cflags = $(if $(filter command line environment%,$(origin CFLAGS)),$(CFLAGS),)",
     "the origin-aware external CFLAGS contribution is missing"),
    ("origin-aware-qw6-cflags", "check-missing",
     "c30e_ext_qw6_cflags = $(if $(filter command line environment%,$(origin QWEN36_CFLAGS)),$(QWEN36_CFLAGS),)",
     "the origin-aware external QWEN36_CFLAGS contribution is missing"),
    ("authority-channels-origin-aware", "check-missing",
     "c30e_authority_channels = $(CC) $(EXTRA_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) $(METALXX) $(QWEN36_LDFLAGS) $(QWEN36_CCTV_LDFLAGS) $(call c30e_ext_cflags) $(call c30e_ext_qw6_cflags)",
     "the definition-authority channels do not include the origin-aware external contributions"),
    ("check5-exact-name-validation", "check-missing",
     "c30e_def_names,$(c30e_norm_authority),$(C30E_CAMERA_DEFS) $(C30E_FIXTURE_DEFS))$(call c30e_undef_names,$(c30e_norm_authority),$(C30E_PROTECTED_DEFS))",
     "check (5) does not use exact-macro-name validation over the authority channels"),
    ("check6-origin-aware-authority", "check-missing",
     "c30e_def_names,$(c30e_norm_authority),$(C30E_ACCEL_QPACK_DEFS)",
     "check (6) does not use the origin-aware authority channels for the accelerator/qpack set"),
    ("check5-message-preserved", "check-missing",
     "unauthorized compiler definition forms (separated -D/-U operands, quoted, or undefinition of protected camera/fixture/accelerator/qpack definitions) may not be supplied through any flag channel",
     "the check (5) rejection message was not preserved"),
    ("check6-message-preserved", "check-missing",
     "accelerator/qpack compile definitions (COLI_METAL/COLI_CUDA/COLI_VULKAN/COLI_XDNA/QWEN36_QPACK) are internally profile-driven and may not be supplied externally through any flag channel",
     "the check (6) rejection message was not preserved"),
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
    ("m3-final-check-1-preserved", "check-missing",
     "fixture-only compile definitions (C30E_CCTV_CAPTURE_TEST/C30E_CCTV_TEST_HOOKS/C30E_CCTV_INTEGRATION_TEST/COLI_METAL_LIFETIME_TEST) may not be supplied through any flag channel",
     "the accepted M3 fixture-only final check was not preserved"),
    ("m3-final-check-2-preserved", "check-missing",
     "must be controlled by the Make variables, not an externally supplied flag channel (QWEN36_CCTV_CFLAGS override included)",
     "the accepted M3 Make-controlled final check was not preserved"),
]

# (check id, failure token, needle that MUST NOT be present, detail)
ABSENCE_CHECKS = [
    ("no-bare-operand-prefix-list", "root-cause-present",
     "COLI_METAL_LIFETIME_TEST% COLI_METAL% COLI_CUDA% COLI_VULKAN% COLI_XDNA% QWEN36_QPACK%",
     "the M3R2 prefix-based bare-operand pattern list is still present (it rejects distinct names sharing a protected prefix)"),
    ("no-accel-prefix-channel-exclusion", "root-cause-present",
     '-DCOLI_METAL% -DCOLI_CUDA% -DCOLI_VULKAN% -DCOLI_XDNA% -DQWEN36_QPACK%,$(subst ",,$(subst \',,$(CC) $(EXTRA_CFLAGS)',
     "the M3R2 prefix accelerator pattern with the CFLAGS/QWEN36_CFLAGS channel exclusion is still present (the external-authority finding)"),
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
        print("M3R3 BUILD-GATE PLACEMENT: FAIL (%d checks failed)" % failures)
        return 1
    print("M3R3 BUILD-GATE PLACEMENT: PASS (all %d checks)"
          % (len(PRESENCE_CHECKS) + len(ABSENCE_CHECKS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())