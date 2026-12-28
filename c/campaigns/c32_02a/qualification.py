#!/usr/bin/env python3
"""Re-executable, strictly offline R4 evidence qualification; never regenerates
silently. Demonstrates the R3 F05 defect against the exact R3 baseline and its
closure against the R4 completeness gate; verifies published economics unchanged."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

import publication as P
import test_production as T
from test_production import BASELINE, NATIVE, R3_BASELINE, ProductionTest, oracle

ROOT = P.ROOT
OUTPUT = ROOT / "docs/experiments/evidence/C32-02A-R4"
R3_PUBLISHED = (ROOT / "docs/experiments/evidence/C32-02A-R3/published"
                / "offline_analysis_results.json")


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
    # Independently confirmed defect F05: demonstrate the R3 baseline accepting
    # a symmetric record omission, then R4 refusing the same disposable evidence.
    case = ProductionTest()
    case.setUp()
    try:
        selected = set(case.selected_identities())
        rid, cid = next(key for key in case.matched_identities() if key in selected)
        case.delete_call_identity(rid, cid)
        case.script = case.base / "r3.py"
        case.script.write_bytes(subprocess.check_output(
            ["git", "show", f"{R3_BASELINE}:c/campaigns/c32_02a/offline_analysis.py"],
            cwd=ROOT))
        old_run, old_data, _ = case.run_cli()
        defect_accepted = (old_run.returncode == 0
                           and old_data["status"] == "complete"
                           and "completeness" not in old_data)
        case.script = T.HERE / "offline_analysis.py"
        r4_run, r4_data, _ = case.run_cli()
        closure_refused = (r4_run.returncode == 2
                           and r4_data["status"] == "insufficient_evidence"
                           and r4_data["completeness"]["status"] == "violations")
        write_json("r3-defect-control.json", {
            "defect": "F05 symmetric record omissions invisible to union-based matching",
            "baseline": R3_BASELINE,
            "mutation": (f"deleted strictly matched call identity "
                         f"request_id={rid} call_id={cid} from both arms, "
                         f"retaining declared 40-call metadata"),
            "r3_exit": old_run.returncode,
            "r3_status": old_data["status"],
            "r3_defect_reproduced": defect_accepted,
            "r4_exit": r4_run.returncode,
            "r4_status": r4_data["status"],
            "r4_completeness": r4_data["completeness"]["status"],
            "r4_closure_demonstrated": closure_refused,
        })
        if not (defect_accepted and closure_refused):
            raise ValueError("F05 defect demonstration/closure control failed")
    finally:
        case.doCleanups()
    # All original economic results must remain unchanged versus the R3 publication.
    r3_published = json.loads(R3_PUBLISHED.read_text())
    sections = ("input_sha256", "source_records", "counts", "f01", "f02", "f03")
    unchanged = {section: fresh[section] == r3_published[section] for section in sections}
    write_json("economics-unchanged.json", {
        "compared_against": str(R3_PUBLISHED.relative_to(ROOT)),
        "sections": unchanged,
        "all_identical": all(unchanged.values()),
        "note": "The R4 result adds only the top-level completeness block; "
                "every published economic section is byte-identical in value.",
    })
    if not all(unchanged.values()):
        raise ValueError("R4 changed published economic results")
    # A second fresh production run must agree byte-for-byte with both copies.
    P.qualify(NATIVE, P.ARCHIVE)
    print(tests.stdout + tests.stderr, end="")
    print(f"PASS: native byte preservation {len(native)}/{len(native)}; "
          "independent oracle; R2 negative controls; F05 defect demonstrated "
          "against R3 and closed by R4; economics unchanged; "
          "deterministic reconciliation")
    return 0


if __name__ == "__main__":
    sys.exit(main())
