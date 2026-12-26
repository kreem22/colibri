#!/usr/bin/env python3
import json
import subprocess
import sys
import tempfile

script = "c/tests/analyze_c31_opportunity.py"
fixture = "c/tests/c31_opportunity_fixture.jsonl"

snapshots = []
with open(fixture, "r", encoding="utf-8") as f:
    for line in f:
        obj = json.loads(line)
        if obj.get("kind") == "c31_opportunity":
            snapshots.append(obj)

proc = subprocess.run([sys.executable, script, fixture], check=True,
                      stdout=subprocess.PIPE, text=True)
result = json.loads(proc.stdout)
assert result["coverage"]["emitted_observations"] == len(snapshots)

for s in snapshots:
    w = s["group"]["width"]
    adjacent = max(0, len(w) - 1)
    assert adjacent == len([
        (i, i + 1) for i in range(max(0, len(w) - 1))
    ])

coverage = result["coverage"]
assert coverage["total_observations"] == len(snapshots)
assert coverage["emitted_observations"] == len(snapshots)
assert coverage["dropped_observations"] == 0
assert coverage["incomplete_observations"] == 1

rows = result["snapshots"]
# Busy/queued candidate is never available.
first = rows[0]["pairs"][0]
assert first["observed_resident_available"] is True
assert rows[0]["pairs"][1]["observed_resident_available"] is False
assert result["aggregate_candidates"]["observed_resident_available"] >= 1
assert result["aggregate_candidates"]["hypothetical_complete_eligibility"] == 1
assert all(
    p["hypothetical_complete_eligibility"] == p["observed_resident_available"] and
    p["hypothetical_complete_eligibility"] == p["quantization_kernel_compatible"]
    for p in rows[0]["pairs"] if p["position"] == "current_first_prefix"
)
# Quantization, missing integer kernel, and incomplete evidence are never eligible.
assert rows[1]["pairs"][0]["quantization_kernel_compatible"] is False
assert rows[1]["pairs"][0]["observed_resident_available"] is True
assert rows[1]["pairs"][0]["hypothetical_complete_eligibility"] is False
assert rows[2]["pairs"][0]["quantization_kernel_compatible"] is False
assert rows[2]["pairs"][0]["observed_resident_available"] is True
assert rows[2]["pairs"][0]["hypothetical_complete_eligibility"] is False
assert rows[3]["pairs"][0]["unknown_or_incomplete"] is True
assert rows[3]["pairs"][0]["observed_resident_available"] is False

# F10: a first-prefix width refusal must not clear later adjacent pairs.
prefix_fixture = "c/tests/c31_opportunity_prefix_width_fixture.jsonl"
proc = subprocess.run([sys.executable, script, prefix_fixture], check=True,
                      stdout=subprocess.PIPE, text=True)
pw = json.loads(proc.stdout)
pw_pairs = pw["snapshots"][0]["pairs"]
assert [p["widths"] for p in pw_pairs] == [[7, 8], [8, 8], [8, 8]]
unverified = ["kernel_contract", "weight_representation",
              "nested_openmp", "worker_budget", "scratch_bound"]
first, later1, later2 = pw_pairs
assert first["position"] == "current_first_prefix"
assert first["width_compatible"] is False
assert first["observed_resident"] is True
assert first["observed_resident_available"] is True
assert first["evidenced_conditions_satisfied"] is False
assert first["unverified_conditions"] == unverified
assert first["unknown_or_incomplete"] is True
assert first["hypothetical_complete_eligibility"] is False
for p in (later1, later2):
    assert p["position"] == "later_adjacent"
    assert p["width_compatible"] is True
    assert p["observed_resident"] is True
    assert p["observed_resident_available"] is True
    # All evidenced conditions pass, but the conditions after the refused
    # prefix_width check were never evaluated and must not count as passed.
    assert p["evidenced_conditions_satisfied"] is True
    assert p["unverified_conditions"] == unverified
    assert p["unknown_or_incomplete"] is True
    assert p["hypothetical_complete_eligibility"] is False
assert pw["aggregate_candidates"]["hypothetical_complete_eligibility"] == 0
assert pw["aggregate_candidates"]["evidenced_conditions_satisfied"] == 2
assert pw["aggregate_candidates"]["pairs_with_unverified_conditions"] == 3
assert pw["aggregate_candidates"]["observed_resident_available"] == 3
assert pw["coverage"]["emitted_observations"] == 1
assert pw["coverage"]["total_observations"] == 1

malformed = '{"kind":"c31_opportunity_summary","observations":1,"emitted":1,"dropped":0,"truncated":0,"incomplete":0}\n'
with tempfile.NamedTemporaryFile("w", delete=False) as f:
    f.write(malformed)
    name = f.name
neg = subprocess.run([sys.executable, script, name],
                     stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
assert neg.returncode != 0

impossible = (
    '{"kind":"c31_opportunity_summary","observations":4,"emitted":4,'
    '"dropped":0,"truncated":10000,"incomplete":10000}\n'
)
for line in (
    impossible,
    "\n".join([
        json.dumps(s) for s in snapshots
        if s.get("kind") == "c31_opportunity"
    ] + [impossible]),
):
    with tempfile.NamedTemporaryFile("w", delete=False) as f:
        f.write(line)
        name = f.name
    neg = subprocess.run([sys.executable, script, name],
                         stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    assert neg.returncode != 0

print(json.dumps({"kind": "c31_opportunity_fixture_test", "pass": True,
                  "snapshots": len(snapshots)}, sort_keys=True))

reconcile_script = "c/tests/reconcile_c31_pair_opportunities.py"
original_log = "evidence/C31-02B/LAUNCH/gateway.log"
proc = subprocess.run([sys.executable, reconcile_script, original_log], check=True,
                      stdout=subprocess.PIPE, text=True)
reconciliation = json.loads(proc.stdout)
assert reconciliation["coverage"] == {
    "snapshots": 240, "dropped": 0, "truncated": 0, "incomplete": 0
}
assert reconciliation["counts"] == {
    "first_prefix_compatible_snapshots": 3,
    "first_prefix_compatible_instances": 3,
    "snapshots_with_any_compatible_adjacent_pair": 206,
    "additional_later_pair_snapshots": 203,
    "compatible_adjacent_pair_instances": 1223,
}
