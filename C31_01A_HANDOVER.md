# C31-01A — Handover

**Branch:** `exp/c31-01-cooperative-prefill` (from authorized baseline `0c6f18b4`)
**Implementation commit:** the parent of this commit (`7d724164` changes `c/qwen36.c` only, +228 lines)
**Switch:** `COLI_C31_DRY` — unset/`0` canonical (byte-for-byte); `1` experimental
cooperative execution when eligible; any other value conservatively canonical
(reported once when `COLI_C31_DIAG=1`).
**Boundary:** `moe_gq_run` grouped loop only; prompt prefill only; first two
nonempty expert groups; widths 8–16; IQ2_XXS gate/up + IQ3_XXS down; both
experts resident and holdable; no instrumentation/backend/tier activity.
**Mechanism:** one transient helper (3+3 requested teams incl. callers); both
bodies complete before canonical-order accumulation; helper never touches
cache/routing/`out`.
**Qualification:** 11 model-free scenarios × {ASan/UBSan, normal}, all pass
(archive `C31-01A/attempt-*/`). Executable `c/qwen36` sha256
`9ab27d47d811be545a24cf91bd236ef9c80e02a1f92afa3d4fe64cba2fc7c7c5`
(experimental build; installed canonical binary untouched).
**Not done here:** real-model measurement (C31-01B), performance claims,
switch retirement, Metal/CPU overlap, persistent workers.
**Known limitations:** fixture cannot exercise the GGUF load path, so the
canonical continuation after a not-resident cache refusal is qualified
structurally (refusal precedes dispatch) and empirically via the other
refusal scenarios; sanitizer success does not prove race-freedom.
