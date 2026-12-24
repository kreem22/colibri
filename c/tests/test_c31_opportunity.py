#!/usr/bin/env python3
import json
import subprocess
import sys

script = "c/tests/analyze_c31_opportunity.py"
fixture = "c/tests/c31_opportunity_fixture.jsonl"

snapshots = []
with open(fixture, "r", encoding="utf-8") as f:
    for line in f:
        snapshots.append(json.loads(line))

proc = subprocess.run([sys.executable, script, fixture], check=True,
                      stdout=subprocess.PIPE, text=True)
result = json.loads(proc.stdout)
assert result["snapshot_count"] == len(snapshots)

for s in snapshots:
    w = s["group"]["width"]
    adjacent = max(0, len(w) - 1)
    assert adjacent == len([
        (i, i + 1) for i in range(max(0, len(w) - 1))
    ])

# A: first-prefix conservation
assert result["A_current_first_prefix"][0]["eligible_pairs"] == 1
# C: adjacent pair candidates are conserved separately from eligibility
assert len(result["C_all_adjacent"][0]["pairs"]) == 3
# Residency and quantization gates remain explicit
assert result["E_residency_constrained"][0]["pairs"][1]["eligible"] is False
assert result["A_current_first_prefix"][1]["eligible_pairs"] == 0
assert result["A_current_first_prefix"][2]["eligible_pairs"] == 0

print(json.dumps({"kind": "c31_opportunity_fixture_test", "pass": True,
                  "snapshots": len(snapshots)}, sort_keys=True))
