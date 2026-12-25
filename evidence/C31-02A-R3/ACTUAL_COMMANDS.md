# C31-02A-R3 actual commands

Run from the experimental worktree root
(/Users/creemac/colibri/worktrees/c31-01a) at implementation commit 48b885e5.

## F11 — working document restoration

```sh
git show ae822753:C31-02A_WORKING.md > C31-02A_WORKING.md
git diff ae822753 -- C31-02A_WORKING.md   # empty: byte-identical
shasum -a 256 C31-02A_WORKING.md
# 960ae34a81a8657aab279eadc05ab26d3b1d7a2ae6961a07f580774cb5dbaa88
```

Shortened summary preserved separately at
evidence/C31-02A-R3/C31-02A_WORKING.shortened-summary.md
(sha256 23e89f4d8aee0528760cec41211276bb9ff6edd20f49e81d06bd3d1308ed2098).

## F10 — analyzer interpretation

```sh
# Reproduce the defect with the baseline (38936517) analyzer:
git show 38936517:c/tests/analyze_c31_opportunity.py > /tmp/old_analyzer.py
python3 /tmp/old_analyzer.py c/tests/c31_opportunity_prefix_width_fixture.jsonl
# -> later adjacent (8,8) pairs marked hypothetical_complete_eligibility=true
#    (see analyzer-prefix-width-before.json)

# Fixed analyzer (committed 48b885e5):
python3 c/tests/analyze_c31_opportunity.py c/tests/c31_opportunity_prefix_width_fixture.jsonl
# -> later pairs: evidenced_conditions_satisfied=true,
#    unverified_conditions=[kernel_contract, weight_representation,
#    nested_openmp, worker_budget, scratch_bound],
#    hypothetical_complete_eligibility=false
#    (see analyzer-prefix-width-after.json)

# Regression / conservation check on the existing fixture and real observer log:
python3 c/tests/test_c31_opportunity.py
python3 c/tests/analyze_c31_opportunity.py c/tests/c31_opportunity_fixture.jsonl
python3 c/tests/analyze_c31_opportunity.py \
  ~/colibri/Colibri-Research-Archive/C31-02A-R1/observer-enabled.log
```

## F09 — executable campaign qualification (no inference)

```sh
cd evidence/C31-02A-R3
PYTHONDONTWRITEBYTECODE=1 /opt/homebrew/bin/python3 -m unittest -v test_campaign_runner
# 22/22 PASS (see QUALIFICATION.log)
```

## Future live campaign execution (only after separate owner authorization)

```sh
# From the experimental worktree root, only following separate approval:
# python3 evidence/C31-02A-R3/campaign_runner.py init --owner-approved
# python3 evidence/C31-02A-R3/campaign_runner.py run --owner-approved
```

Observer executable identity:
`18c0b65721c388d51bdbf2028357866044cc4c1a947cf71fd9bc3e921407c154` (c/qwen36).
Accepted canonical Arm A manifest:
evidence/C31-01B-R3/A/manifest.json
sha256 `92d75c893251a2d79712b38f0439f52c10fd3ef0c55a637a192305b72bc41b83`.