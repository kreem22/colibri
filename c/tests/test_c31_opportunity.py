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
