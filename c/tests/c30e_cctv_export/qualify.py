#!/usr/bin/env python3
"""Run E2.4B controls, publish retained exports, record resource observations.

Test tooling only. No model launch, Metal execution, LLDB, network or service.
"""
from __future__ import annotations

import argparse
import contextlib
import io
import json
import os
import resource
import subprocess
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
TESTS = HERE.parent
REPO = TESTS.parent
sys.path.insert(0, str(TESTS))

from c30e_cctv_export import contract as C  # noqa: E402
import test_c30e_cctv_export as T  # noqa: E402


def flatten(suite):
    for item in suite:
        if isinstance(item, unittest.TestSuite):
            yield from flatten(item)
        else:
            yield item


def run_controls() -> dict:
    suite = unittest.defaultTestLoader.loadTestsFromName("test_c30e_cctv_export")
    tests = sorted(flatten(suite), key=lambda item: item.id())
    results = []
    for test in tests:
        result = unittest.TestResult()
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            test.run(result)
        passed = result.wasSuccessful()
        detail = ""
        if not passed:
            problems = result.failures + result.errors
            detail = (problems[0][1].strip().splitlines() or [""])[-1][:240]
        results.append({
            "id": test.id(),
            "outcome": "PASS" if passed else "FAIL",
            "detail": detail,
        })
    return {
        "schema": "c30e.cctv.control-results/1",
        "controls_executed": len(results),
        "passed": sum(1 for item in results if item["outcome"] == "PASS"),
        "failed": sum(1 for item in results if item["outcome"] == "FAIL"),
        "results": results,
    }


def write_json(path: Path, obj: dict) -> None:
    path.write_bytes(C.canonical_bytes(obj) + b"\n")


def digest_map(paths: dict[str, Path]) -> dict[str, dict]:
    out = {}
    for name, path in paths.items():
        data = path.read_bytes()
        out[name] = {"byte_length": len(data), "sha256": C.sha256_bytes(data)}
    return out


def run_cli(args: list[str]) -> tuple[str, str]:
    proc = subprocess.run([sys.executable, str(T.CLI.__file__ if hasattr(T.CLI, "__file__") else HERE / "cli.py")] + args,
                          cwd=str(REPO), capture_output=True, text=True, check=False)
    if proc.returncode != 0:
        raise RuntimeError("export failed: " + proc.stderr.strip())
    return proc.stdout.strip(), " ".join(args)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--evidence-dir", required=True)
    args = parser.parse_args()
    evidence = Path(args.evidence_dir).resolve()
    if evidence.exists():
        print("evidence directory already exists", file=sys.stderr)
        return 2
    evidence.mkdir(parents=True)

    controls = run_controls()
    write_json(evidence / "control-results.json", controls)

    rss_before = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    subjects = {}
    commands = {}
    for subject, key in (("889", "m5br1-889-on-metal"), ("17", "m5a-17-fixture")):
        files = T.copy_subject(evidence, subject)
        out = evidence / ("export-" + subject)
        cli_args = T.cli_args(subject, files, out)
        export_id, command = run_cli(cli_args)
        commands[key] = command
        payloads = {name: out / name for name in ("footage.json", "ledger.jsonl")}
        footage = json.loads(payloads["footage.json"].read_text())
        subjects[key] = {
            "export_id": export_id,
            "classification": footage["interpretation"]["canonical"]["classification"],
            "outputs": digest_map(payloads),
            "record_count": len(footage["records"]["events"]),
            "managed_workspace_estimate_bytes":
                footage["resource_accounting"]["managed_workspace_estimate_bytes"],
        }
    rss_after = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    peak_rss = max(rss_before, rss_after)

    managed_max = max(item["managed_workspace_estimate_bytes"] for item in subjects.values())
    output_max = max(item["outputs"][name]["byte_length"]
                     for item in subjects.values() for name in ("footage.json", "ledger.jsonl"))
    write_json(evidence / "resource-report.json", {
        "schema": "c30e.cctv.resource-report/1",
        "method": "resource.getrusage(RUSAGE_CHILDREN).ru_maxrss after two subprocess CLI exports; macOS reports bytes",
        "managed_workspace_estimate_bytes_max": managed_max,
        "managed_workspace_target_bytes": C.MANAGED_WORKSPACE_TARGET,
        "managed_workspace_within_target": managed_max <= C.MANAGED_WORKSPACE_TARGET,
        "observed_peak_child_rss_bytes": peak_rss,
        "rss_target_bytes": C.RSS_TARGET,
        "rss_within_target": peak_rss <= C.RSS_TARGET,
        "max_single_output_bytes": output_max,
        "single_output_cap_bytes": max(C.MAX_A_BYTES, C.MAX_D_BYTES),
        "output_within_cap": output_max <= max(C.MAX_A_BYTES, C.MAX_D_BYTES),
        "capture_ceiling_bytes_unchanged": C.CAPTURE_CEILING,
        "note": "process RSS includes interpreter/OS baseline; it is not capture-path accounting",
    })

    pins = {
        "descriptor": T.DESC,
        "descriptor_detached_digest": T.DESC_SHA,
        "bindings": T.BINDINGS,
        "bindings_detached_digest": T.BINDINGS.with_suffix(".json.sha256"),
        "canonical_889": T.CANON_889,
        "canonical_17": T.CANON_17,
        "scope_context_889": T.CONTEXT,
    }
    for i, path in enumerate(T.HIST, 1):
        pins["historical_r%d" % i] = path
    write_json(evidence / "evidence-manifest.json", {
        "schema": C.SCHEMA_MANIFEST,
        "baseline": "dbaa447133778f57ef551766f0105dfe98fde3e2",
        "profile": C.EXPORT_PROFILE,
        "controls": {
            "file": "control-results.json",
            "sha256": C.sha256_bytes((evidence / "control-results.json").read_bytes()),
            "executed": controls["controls_executed"],
            "passed": controls["passed"],
            "failed": controls["failed"],
        },
        "resource_report": digest_map({"resource-report.json": evidence / "resource-report.json"}),
        "pinned_artifacts": digest_map(pins),
        "subjects": subjects,
        "commands": commands,
        "publication_unit": ["footage.json", "ledger.jsonl"],
        "excluded_formats": ["review.md", "sequence.svg", "trace.json"],
    })
    print("controls=%d passed=%d failed=%d" %
          (controls["controls_executed"], controls["passed"], controls["failed"]))
    for key, item in subjects.items():
        print(key + "=" + item["export_id"])
    return 0 if controls["failed"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
