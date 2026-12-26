# C31-05A-R1 working record

- Authorized baseline: `edc7ce08a2885448c7dc279c3663b238cacbfb31`.
- Implementation: `afeb22359118e10fcb4179b56dadbe51142cc550`.
- Scope: phase-gated adjacent selection, conserved bounded coverage diagnostics,
  isolated C31-05B campaign adapter, and focused qualification controls.
- Historical C31-04A runner and C31-05A evidence were not modified.
- All original and acquisition suite normal and fail-fast ASan/UBSan runs
  passed from committed implementation; existing fixture-specific skips and
  sanitizer leak-detection limitation are recorded in `qualification.md`.
- The isolated adapter's harmless subprocess controls passed, as did actual
  non-mutating preflight. The live C31-05B campaign remains uninitialized.
- Future budget is at most two model launches and a 60-minute service window;
  neither is authorized by C31-05A-R1. A single A/B pair is descriptive, not
  a profitability or performance qualification.
- Experimental executable SHA-256:
  `155d9d887baddc0148a9e46cfc2a74ab3599b87e5c9b2bca9c685a6884b0aec2`.
- Full raw and preliminary attempts are retained under
  `~/colibri/Colibri-Research-Archive/C31-05A-R1/`.
- Model launches: 0. Metal dispatches: 0. R3 remains STOPPED.

Stop for independent review. This work is not self-accepted.
