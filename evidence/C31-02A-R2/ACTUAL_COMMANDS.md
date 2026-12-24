# C31-02A-R2 actual commands

```sh
python3 c/tests/test_c31_opportunity.py
python3 c/tests/analyze_c31_opportunity.py c/tests/c31_opportunity_fixture.jsonl
python3 c/tests/analyze_c31_opportunity.py \
  ~/colibri/Colibri-Research-Archive/C31-02A-R1/observer-enabled.log
python3 tools/test_c31_02a_r2_campaign_adapter.py
python3 tools/c31_02a_r2_campaign_adapter.py \
  --executable c/qwen36 --fixture enabled --mode harmless-subprocess
python3 tools/c31_02a_r2_campaign_adapter.py \
  --executable c/qwen36 --fixture disabled --mode harmless-subprocess
python3 tools/c31_02a_r2_campaign_adapter.py \
  --executable c/qwen36 --fixture enabled --mode live-readiness
```

New executable build:

```sh
cd c
make qwen36 CC=clang METAL=0 C30E_CCTV_ENABLED=0 C30E_CCTV_METAL_ENABLED=0
```

Observed executable SHA256:
`18c0b65721c388d51bdbf2028357866044cc4c1a947cf71fd9bc3e921407c154`
