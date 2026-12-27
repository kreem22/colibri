#!/usr/bin/env python3
"""Re-executable, strictly offline R3 evidence qualification; never regenerates silently."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

import publication as P
from test_production import BASELINE, NATIVE, ProductionTest, oracle

ROOT = P.ROOT
OUTPUT = ROOT / "docs/experiments/evidence/C32-02A-R3"


def write_json(name, value):
    (OUTPUT / name).write_text(json.dumps(value, indent=2, sort_keys=True) + "\n")


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    fresh = P.qualify(NATIVE, P.ARCHIVE)
    command = [sys.executable, "-m", "unittest", "discover",
               "-s", "c/campaigns/c32_02a", "-v"]
    tests = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    (OUTPUT / "tests.log").write_text(tests.stdout + tests.stderr)
    if tests.returncode:
        print(tests.stdout + tests.stderr, file=sys.stderr)
        return tests.returncode
    expected = oracle(NATIVE)
    write_json("independent-oracle.json", expected)
    names = subprocess.check_output(
        ["git", "ls-files", "docs/experiments/evidence/C32-01B/live"], cwd=ROOT,
        text=True).splitlines()
    native = {}
    for name in names:
        original = subprocess.check_output(["git", "show", f"{BASELINE}:{name}"], cwd=ROOT)
        actual = (ROOT / name).read_bytes()
        if original != actual:
            raise ValueError(f"native evidence changed: {name}")
        native[name] = {"sha256": hashlib.sha256(actual).hexdigest(), "bytes": len(actual)}
    write_json("native-preservation.json", {
        "baseline": BASELINE, "files": native, "verified_byte_identical": len(native)})
    # Run actual historical production code on disposable native copies.
    case = ProductionTest()
    case.setUp()
    try:
        case.use_r2()
        case.all_slot_mismatch()
        old_run, old_data, report = case.run_cli()
        independently_expected = oracle(case.evidence)["unmatched"]
        old_stale = json.loads(subprocess.check_output(
            ["git", "show", f"{BASELINE}:c/campaigns/c32_02a/offline_analysis_results.json"],
            cwd=ROOT))
        rejected = False
        try:
            P.reconcile(fresh, old_stale, old_stale)
        except ValueError:
            rejected = True
        controls = {
            "historical_production_revision": BASELINE,
            "mutation": "all selected cooperative cache_slot values replaced with [991, 992]",
            "independent_unmatched_count": independently_expected,
            "r2_reported_unmatched_count": old_data["f01"]["unmatched_count"],
            "r2_exit": old_run.returncode,
            "r2_json_written_before_failure": old_data is not None,
            "r2_stderr": old_run.stderr,
            "stale_r2_publication_rejected": rejected,
            "same_oracle_and_lifecycle_assertions": "test_production.py",
        }
        if not (independently_expected != old_data["f01"]["unmatched_count"]
                and "TypeError" in old_run.stderr and rejected):
            raise ValueError("R2 negative controls failed to reproduce defects")
        write_json("negative-controls.json", controls)
    finally:
        case.doCleanups()
    # A second fresh production run must agree byte-for-byte with both copies.
    P.qualify(NATIVE, P.ARCHIVE)
    print(tests.stdout + tests.stderr, end="")
    print(f"PASS: native byte preservation {len(native)}/{len(native)}; "
          "independent oracle; R2 negative controls; deterministic reconciliation")
    return 0


if __name__ == "__main__":
    sys.exit(main())
