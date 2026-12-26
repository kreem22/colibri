#!/usr/bin/env python3
"""Reproduce the baseline overall-verdict policy-consistency defect."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import types

ROOT = Path(__file__).resolve().parents[4]
CAMPAIGN_DIR = ROOT / "c/campaigns/c32_01b"
sys.path.insert(0, str(CAMPAIGN_DIR))
import runner as current_runner
from test_runner import RunnerTests

BASELINE = "20f8d27f205898ea3f264fb925f52cbc3f1af645"
SOURCE = "c/campaigns/c32_01b/runner.py"


def main():
    source = subprocess.check_output(
        ["git", "show", BASELINE + ":" + SOURCE], cwd=ROOT, text=True)
    baseline = types.ModuleType("c32_r5a_baseline")
    baseline.__file__ = str((ROOT / SOURCE).resolve())
    exec(compile(source, baseline.__file__, "exec"), baseline.__dict__)

    case = RunnerTests("test_four_launch_matrix_and_analysis")
    case.setUp()
    try:
        for arm in current_runner.ORDER:
            case.run_arm(arm)
        for arm, total in (("A0", 100.0), ("A1", 100.8),
                           ("B0", 100.2), ("B1", 99.7)):
            case._set_native_total(arm, total)
        path = case.campaign / "B1" / "outcome.json"
        outcome = json.loads(path.read_text())
        for prefill in outcome["observer"]["prefills"]:
            start = prefill["prefill_wall_ns"][0]
            prefill["prefill_wall_ns"] = [start, start + 9000]
        path.write_text(json.dumps(outcome))
        (case.campaign / "analysis.json").unlink()
        (case.campaign / "analysis.sha256.json").unlink()
        analysis = baseline.analyze(case.campaign)
        print(json.dumps({
            "baseline_commit": BASELINE,
            "baseline_runner_sha256": hashlib.sha256(source.encode()).hexdigest(),
            "observer_off_policy_contrast":
                analysis["contrasts"]["b0_vs_a0_observer_off_policy_contrast"],
            "observer_on_policy_contrast":
                analysis["contrasts"]["b1_vs_a1_observer_on_policy_contrast"],
            "observer_interference":
                analysis["verdicts"]["observer_interference_verdict"],
            "observer_policy_consistency":
                analysis["verdicts"]["observer_on_off_consistency_verdict"],
            "whole_prefill_reduction":
                analysis["whole_prefill_level"]["reduction_fraction"],
            "baseline_overall_verdict":
                analysis["verdicts"]["overall_bounded_screening_outcome"],
        }, indent=2, sort_keys=True))
    finally:
        case.doCleanups()


if __name__ == "__main__":
    main()
