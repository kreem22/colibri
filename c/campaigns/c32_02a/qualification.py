#!/usr/bin/env python3
"""Re-executable, strictly offline R5 evidence qualification; never regenerates
silently. Demonstrates the independently confirmed F05-A (incomplete-call
enforcement) and F05-B (evidence authority) defects against the exact R4
baseline and their closure against the R5 gate and frozen native-evidence
authority; verifies published economics unchanged."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

import publication as P
import test_production as T
from test_production import (BASELINE, NATIVE, R3_BASELINE, R4_BASELINE,
                             ProductionTest, oracle)

ROOT = P.ROOT
OUTPUT = ROOT / "docs/experiments/evidence/C32-02A-R5"
R3_PUBLISHED = (ROOT / "docs/experiments/evidence/C32-02A-R3/published"
                / "offline_analysis_results.json")
R4_PUBLISHED = (ROOT / "docs/experiments/evidence/C32-02A-R4/published"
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
    # a symmetric record omission, then the current gate refusing the same
    # disposable evidence.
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
        r5_run, r5_data, _ = case.run_cli()
        closure_refused = (r5_run.returncode == 2
                           and r5_data["status"] == "insufficient_evidence"
                           and r5_data["completeness"]["status"] == "violations")
        write_json("r3-defect-control.json", {
            "defect": "F05 symmetric record omissions invisible to union-based matching",
            "baseline": R3_BASELINE,
            "mutation": (f"deleted strictly matched call identity "
                         f"request_id={rid} call_id={cid} from both arms, "
                         f"retaining declared 40-call metadata"),
            "r3_exit": old_run.returncode,
            "r3_status": old_data["status"],
            "r3_defect_reproduced": defect_accepted,
            "r5_exit": r5_run.returncode,
            "r5_status": r5_data["status"],
            "r5_completeness": r5_data["completeness"]["status"],
            "r5_closure_demonstrated": closure_refused,
        })
        if not (defect_accepted and closure_refused):
            raise ValueError("F05 defect demonstration/closure control failed")
    finally:
        case.doCleanups()
    # Independently confirmed defect F05-A: the exact R4 gate counted an
    # incomplete call without emitting a violation; the R5 gate refuses.
    case = ProductionTest()
    case.setUp()
    try:
        selected = set(case.selected_identities())
        rid, cid = next(key for key in case.matched_identities() if key in selected)
        case.set_incomplete(rid, cid, True)
        case.script = case.base / "r4.py"
        case.script.write_bytes(subprocess.check_output(
            ["git", "show", f"{R4_BASELINE}:c/campaigns/c32_02a/offline_analysis.py"],
            cwd=ROOT))
        old_run, old_data, _ = case.run_cli()
        old_arms = old_data["completeness"]["arms"]
        defect_accepted = (old_run.returncode == 0
                           and old_data["status"] == "complete"
                           and old_data["completeness"]["status"] == "verified"
                           and old_data["completeness"]["violations"] == []
                           and old_arms["B1"]["incomplete_call_records"] == 1
                           and old_arms["A1"]["incomplete_call_records"] == 0)
        case.script = T.HERE / "offline_analysis.py"
        r5_run, r5_data, _ = case.run_cli()
        r5_arms = r5_data["completeness"]["arms"]
        closure_refused = (r5_run.returncode == 2
                           and r5_data["status"] == "insufficient_evidence"
                           and r5_data["completeness"]["status"] == "violations"
                           and any("incomplete indicator != false" in v
                                   for v in r5_data["completeness"]["violations"])
                           and r5_arms["B1"]["incomplete_call_records"] == 1
                           and r5_arms["A1"]["incomplete_call_records"] == 0)
        write_json("f05a-defect-control.json", {
            "defect": ("F05-A incomplete call counted (incomplete_call_records) "
                       "without a completeness violation"),
            "baseline": R4_BASELINE,
            "mutation": (f"set incomplete=true on strictly matched selected B1 "
                         f"call request_id={rid} call_id={cid}"),
            "r4_exit": old_run.returncode,
            "r4_status": old_data["status"],
            "r4_completeness": old_data["completeness"]["status"],
            "r4_violations": old_data["completeness"]["violations"],
            "r4_incomplete_call_records": old_arms["B1"]["incomplete_call_records"],
            "r4_defect_reproduced": defect_accepted,
            "r5_exit": r5_run.returncode,
            "r5_status": r5_data["status"],
            "r5_completeness": r5_data["completeness"]["status"],
            "r5_violations": r5_data["completeness"]["violations"],
            "r5_incomplete_call_records": r5_arms["B1"]["incomplete_call_records"],
            "r5_closure_demonstrated": closure_refused,
        })
        if not (defect_accepted and closure_refused):
            raise ValueError("F05-A defect demonstration/closure control failed")
    finally:
        case.doCleanups()
    # Independently confirmed defect F05-B: the exact R4 publication derived
    # expected digests from the mutable derived result being regenerated; the
    # R5 frozen native-evidence authority refuses.
    case = ProductionTest()
    case.setUp()
    try:
        # Mutate B1/observer.json; A0/request_map.json stays genuine.
        case.mutate(lambda obs: obs["calls"][0].update(cache_slot=[991, 992]))
        r4_module = case.r4_publication()
        forged = {"input_sha256": {"A0/request_map.json":
                                   r4_module.digest(NATIVE / "A0/request_map.json")}}
        forged_path = case.base / "forged-results.json"
        forged_path.write_text(json.dumps(forged))
        r4_accepted = r4_module.anchor(case.evidence, forged_path) is None
        r5_refused = False
        try:
            P.anchor(case.evidence)
        except ValueError:
            r5_refused = True
        archive = case.base / "f05b-archive"
        archive.mkdir()
        sentinel = archive / "offline_analysis_results.json"
        sentinel.write_text("preserved")
        results_before = (T.HERE / "offline_analysis_results.json").read_bytes()
        authority_before = P.AUTHORITY.read_bytes()
        qualify_refused = False
        try:
            P.qualify(case.evidence, archive, regenerate=True)
        except ValueError as exc:
            qualify_refused = "not the authorized native evidence" in str(exc)
        targets_preserved = (sentinel.read_text() == "preserved"
                             and list(archive.iterdir()) == [sentinel]
                             and (T.HERE / "offline_analysis_results.json").read_bytes()
                             == results_before
                             and P.AUTHORITY.read_bytes() == authority_before)
        write_json("f05b-defect-control.json", {
            "defect": ("F05-B publication anchoring read expected digests from "
                       "the derived result being regenerated"),
            "baseline": R4_BASELINE,
            "mutation": ("mutated B1/observer.json while A0/request_map.json "
                         "stayed genuine"),
            "forged_inventory": forged,
            "r4_anchor_accepts_forged_inventory": r4_accepted,
            "r4_defect_reproduced": r4_accepted,
            "r5_anchor_refuses": r5_refused,
            "r5_qualify_refuses": qualify_refused,
            "r5_targets_preserved": targets_preserved,
            "r5_closure_demonstrated": (r4_accepted and r5_refused
                                        and qualify_refused and targets_preserved),
        })
        if not (r4_accepted and r5_refused and qualify_refused
                and targets_preserved):
            raise ValueError("F05-B defect demonstration/closure control failed")
    finally:
        case.doCleanups()
    # The frozen authority must agree, independently, with the committed
    # native evidence bytes and the immutable R4 publication record.
    authority = json.loads(P.AUTHORITY.read_text())
    frozen_inputs = authority["inputs"]
    disk_inputs = {name: hashlib.sha256(
        (ROOT / "docs/experiments/evidence/C32-01B/live" / name).read_bytes()
    ).hexdigest() for name in P.REQUIRED_INPUTS}
    r4_inputs = json.loads(R4_PUBLISHED.read_text())["input_sha256"]
    authority_agrees = frozen_inputs == disk_inputs == r4_inputs
    write_json("authority-provenance.json", {
        "authority": str(P.AUTHORITY.relative_to(ROOT)),
        "schema": authority.get("schema"),
        "derivation": authority.get("derivation"),
        "frozen_equals_committed_native_bytes": frozen_inputs == disk_inputs,
        "frozen_equals_r4_publication_record": frozen_inputs == r4_inputs,
        "inputs": frozen_inputs,
        "authority_agrees": authority_agrees,
    })
    if not authority_agrees:
        raise ValueError("frozen native-evidence authority disagrees with native "
                         "evidence bytes or the R4 publication record")
    # All original economic results must remain unchanged versus the R4
    # publication (and transitively the R3 publication).
    r4_published = json.loads(R4_PUBLISHED.read_text())
    r3_published = json.loads(R3_PUBLISHED.read_text())
    sections = ("input_sha256", "source_records", "counts", "f01", "f02", "f03")
    unchanged = {section: fresh[section] == r4_published[section] for section in sections}
    r3_unchanged = all(r3_published[section] == r4_published[section]
                       for section in sections)
    write_json("economics-unchanged.json", {
        "compared_against": str(R4_PUBLISHED.relative_to(ROOT)),
        "sections": unchanged,
        "all_identical": all(unchanged.values()),
        "r3_to_r4_economic_sections_identical": r3_unchanged,
        "note": "The R5 gate and authority change only refusal behaviour and "
                "publication anchoring; every published economic section is "
                "byte-identical in value.",
    })
    if not (all(unchanged.values()) and r3_unchanged):
        raise ValueError("R5 changed published economic results")
    # A second fresh production run must agree byte-for-byte with both copies.
    P.qualify(NATIVE, P.ARCHIVE)
    print(tests.stdout + tests.stderr, end="")
    print(f"PASS: native byte preservation {len(native)}/{len(native)}; "
          "independent oracle; R2 negative controls; F05 demonstrated "
          "against R3 and closed; F05-A demonstrated against R4 and closed; "
          "F05-B demonstrated against R4 and closed by the frozen authority; "
          "authority provenance agrees; economics unchanged; "
          "deterministic reconciliation")
    return 0


if __name__ == "__main__":
    sys.exit(main())
