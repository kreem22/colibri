#!/usr/bin/env python3
"""Reproduce the R4 bootstrap defect from the authorized baseline commit."""
import hashlib
import itertools
import json
from pathlib import Path
import subprocess
import types

ROOT = Path(__file__).resolve().parents[4]
BASELINE = "20f8d27f205898ea3f264fb925f52cbc3f1af645"
SOURCE = "c/campaigns/c32_01b/runner.py"


def main():
    source = subprocess.check_output(
        ["git", "show", BASELINE + ":" + SOURCE], cwd=ROOT, text=True)
    runner = types.ModuleType("c32_r5a_bootstrap_baseline")
    runner.__file__ = str((ROOT / SOURCE).resolve())
    exec(compile(source, runner.__file__, "exec"), runner.__dict__)
    rows = [
        {"artifact_id": "same-prompt", "repetition": 1,
         "canonical_wall_ns": 100, "cooperative_wall_ns": 80},
        {"artifact_id": "same-prompt", "repetition": 2,
         "canonical_wall_ns": 100, "cooperative_wall_ns": 110},
    ]
    exhaustive = [
        1.0 - sum(row["cooperative_wall_ns"] for row in sample) /
        sum(row["canonical_wall_ns"] for row in sample)
        for sample in itertools.product(rows, repeat=2)
    ]
    print(json.dumps({
        "baseline_commit": BASELINE,
        "baseline_runner_sha256": hashlib.sha256(source.encode()).hexdigest(),
        "interval": runner._conditional_block_interval(rows),
        "exhaustive_two_draw_with_replacement": exhaustive,
        "unique_artifact_repetition_identities":
            len({(row["artifact_id"], row["repetition"]) for row in rows}),
    }, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
