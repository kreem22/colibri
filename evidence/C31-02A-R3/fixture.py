#!/usr/bin/env python3
"""Harmless subprocess fixture for C31-02A-R3 campaign qualification. No model, no network, synthetic records."""
import argparse
import json
import os
import signal
import subprocess
import sys
import time
from pathlib import Path

from gateway_entry import install
from campaign_runner import ACCEPTED_ARM_A, EXPECTED, WORKLOAD_HASH

p = argparse.ArgumentParser()
p.add_argument("role", choices=["gateway", "client"])
p.add_argument("mode")
p.add_argument("--out-dir")
a = p.parse_args()

SNAPSHOT = {
    "kind": "c31_opportunity", "layer": 0, "forward_width": 12,
    "total_groups": 2, "captured_groups": 2, "truncated": False,
    "gate_type": "IQ2_XXS", "up_type": "IQ2_XXS", "down_type": "IQ3_XXS",
    "d_dim": 2048, "i_dim": 512, "integer_kernel_ok": True,
    "incomplete_snapshot": False, "snapshot_residency_only": True,
    "group": {"expert": [0, 1], "width": [8, 8], "resident": [True, True],
              "busy": [False, False], "queued": [False, False],
              "distinct_slot": [True, True], "weight_representation": [True, True]},
    "first_prefix_pair_widths": [8, 8], "adjacent_candidate_pairs_available": 1,
    "first_failing_reason": "none",
}
SUMMARY = {"kind": "c31_opportunity_summary", "observations": 1, "emitted": 1,
           "dropped": 0, "truncated": 0, "incomplete": 0}

if a.role == "gateway":
    if a.mode == "early_exit":
        sys.exit(7)

    class Engine:
        def __init__(self):
            self.process = subprocess.Popen(
                [sys.executable, "-c", "import sys; sys.stdin.read(); sys.exit(" + ("3" if a.mode == "engine_fail" else "0") + ")"],
                stdin=subprocess.PIPE)

        def close(self):
            self.process.stdin.close()
            self.process.wait(timeout=2)

    lifecycle = Path(os.environ["C31_BENCH_LIFECYCLE"])
    lifecycle.touch(exist_ok=False)
    install(Engine, lifecycle)
    engine = Engine()

    def emit_observer():
        if a.mode == "observer_missing":
            return
        snap = dict(SNAPSHOT)
        if a.mode == "observer_bad_snapshot":
            snap.pop("group")
        summary = dict(SUMMARY)
        if a.mode == "observer_invalid":
            summary["observations"] = 5
        print(json.dumps(snap), file=sys.stderr, flush=True)
        print(json.dumps(summary), file=sys.stderr, flush=True)
        if a.mode == "observer_duplicate":
            print(json.dumps(summary), file=sys.stderr, flush=True)

    def end(*_):
        engine.close()
        emit_observer()
        sys.exit(8 if a.mode == "shutdown_fail" else 0)

    signal.signal(signal.SIGTERM, end)
    if a.mode != "never_ready":
        print("READY", flush=True)
    while True:
        time.sleep(.05)
else:
    if a.mode == "client_fail":
        sys.exit(9)
    raw = Path(a.out_dir)
    accepted = json.loads(Path(ACCEPTED_ARM_A).read_text())
    rows = []
    for e in accepted["entries"]:
        rec = {
            "artifact_id": e["artifact_id"],
            "kind": e["kind"],
            "prompt_sha256": e["prompt_sha256"],
            "content_sha256": "0" * 64 if a.mode == "mismatch" else e["content_sha256"],
            "finish_reason": e["finish_reason"],
            "usage": dict(e["usage"]),
            "derived": {"prefix_reuse_source": "disk" if a.mode == "warm" else "none"},
        }
        rows.append(rec)
        (raw / (e["artifact_id"] + ".json")).write_text(json.dumps(rec))
    (raw / "manifest.json").write_text(json.dumps({
        "workload_sha256": WORKLOAD_HASH, "model": "qwen3.6-colibri",
        "order": "pattern,natural", "entries": rows}))