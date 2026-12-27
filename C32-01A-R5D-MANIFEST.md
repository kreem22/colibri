# C32-01A-R5D Final Campaign Integration Manifest

Assignment: C32-01A-R5D
Status: qualified for independent execution-readiness review; not self-accepted
Authorized baseline: `a036cf89accdf82e32f6a2f403cd6aa349c41e31`
Branch: `exp/c31-01-cooperative-prefill`

## Closure

- F01: the actual `observer_records()` parser now validates acquisition
  direction, victim/final slot identity and incomplete canonical acquisition.
  Legitimate refusal observations remain refused; canonical eviction remains
  canonical and is never promoted to a completed cooperative pair.
- F02: the runner is bound to
  `c/build/c32-01a/qwen36-r5b-r5-experimental`, SHA-256
  `29c22a9d61d02f8eb4f3e61e574d4572c495fa77f164efe443f57d00092bc2e0`,
  and baseline `a036cf89accdf82e32f6a2f403cd6aa349c41e31`.
- F03: the model-free runner suite passed 43 tests. C32 normal/ASan/UBSan
  ZC=0/1 qualification passed. C31-03C-R1, C31-04A and C31-05A passed after
  rerunning legacy drivers from their required working directories.
- Real preflight passed and reported `live_campaign_initialized=false`,
  `launches_consumed=0`, and a future launch budget of four.

## Executable and campaign identities

- Experimental: `29c22a9d61d02f8eb4f3e61e574d4572c495fa77f164efe443f57d00092bc2e0`
- Production: `4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1`
- Launch order: `A0 -> B0 -> B1 -> A1`
- Repetitions: `2`
- Hurdles: selected call `5%`, whole prefill `1%`
- Matching gate: `80%`

## Qualification commands

```text
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest test_runner
sh c/tests/run_c32_01a_qualification.sh <raw-output-dir>
cd c && sh tests/run_c31_03c_r1_qualification.sh <raw-output-dir>
cd c && sh tests/run_c31_04a_qualification.sh <raw-output-dir>
sh c/tests/run_c31_05a_qualification.sh <raw-output-dir>
PYTHONDONTWRITEBYTECODE=1 python3 c/campaigns/c32_01b/runner.py preflight
```

Protected refs were unchanged at:

- `feature-C30E-CCTV`: `0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5`
- `review/C30E-F01-ownership`: `9b8a4ad8a7c8f289f21fece444238a43fee6e1d3`
- `exp/pre-c31-05-phase-workers`: `2b468176c9ac0368370fbbc700b426a593185887`

Archive: `~/colibri/Colibri-Research-Archive/C32-01A-R5D/`
STOP FOR INDEPENDENT REVIEW. C32-01B remains unauthorized and uninitialized.
