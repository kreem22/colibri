#!/usr/bin/env python3
"""Offline regeneration/freshness gate. Run from any working directory.

Checksums authenticate bytes, not freshness: always execute the production CLI
and compare its entire structured result and deterministic report to BOTH copies.
Historical C32-02A/R2 archives are immutable; the R3 archive supersedes them.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
ARCHIVE = ROOT / "docs/experiments/evidence/C32-02A-R3/published"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def manifest(base, paths):
    return "".join(f"{digest(p)}  {p.relative_to(base)}\n" for p in sorted(paths))


def reconcile(fresh, committed, archived):
    """Exact recursive schema AND values; no field-count heuristic."""
    if type(fresh.get("schema")) is not int or fresh["schema"] != 2 or fresh.get("status") != "complete":
        raise ValueError("fresh analysis is not complete schema 2")
    canonical = lambda data: json.dumps(data, sort_keys=True, allow_nan=False)
    if canonical(committed) != canonical(fresh) or canonical(archived) != canonical(fresh):
        raise ValueError("stale or inconsistent derived evidence (schema/content)")


def qualify(evidence, archive, regenerate=False):
    # All generation happens in disposable staging. Nonzero CLI exits never
    # modify publication targets; no partial successful result can qualify.
    with tempfile.TemporaryDirectory(prefix=".regenerate-", dir=HERE) as tmp:
        stage = Path(tmp)
        command = [sys.executable, str(HERE / "offline_analysis.py"),
                   "--evidence", str(evidence), "--out", str(stage / "results.json"),
                   "--report", str(stage / "report.txt"), "--log", str(stage / "run.log")]
        run = subprocess.run(command, capture_output=True, text=True)
        if run.returncode:
            raise ValueError(f"analysis exit {run.returncode}; publication refused: "
                             f"{run.stderr.strip()}")
        fresh = json.loads((stage / "results.json").read_text())
        reconcile(fresh, fresh, fresh)
        targets = [(HERE / "offline_analysis_results.json", stage / "results.json"),
                   (HERE / "offline_analysis_report.txt", stage / "report.txt"),
                   (archive / "offline_analysis_results.json", stage / "results.json"),
                   (archive / "offline_analysis_report.txt", stage / "report.txt")]
        if regenerate:
            for destination, source in targets:
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(source.read_bytes())
        reconcile(fresh, json.loads(targets[0][0].read_text()),
                  json.loads(targets[2][0].read_text()))
        for destination, source in targets:
            if destination.read_bytes() != source.read_bytes():
                raise ValueError(f"stale derived representation: {destination}")
        for base, files, name in (
                (HERE, [*HERE.glob("*.py"), targets[0][0], targets[1][0]],
                 "SHA256SUMS.corrected"),
                (archive, [targets[2][0], targets[3][0]], "SHA256SUMS")):
            expected = manifest(base, files)
            checksum_path = base / name
            if regenerate:
                checksum_path.write_text(expected)
            if checksum_path.read_text() != expected:
                raise ValueError(f"manifest mismatch: {checksum_path}")
    return fresh


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--regenerate", action="store_true")
    parser.add_argument("--evidence", type=Path,
                        default=ROOT / "docs/experiments/evidence/C32-01B/live")
    parser.add_argument("--archive", type=Path, default=ARCHIVE)
    args = parser.parse_args()
    try:
        results = qualify(args.evidence, args.archive, args.regenerate)
    except (OSError, ValueError) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1
    print("PASS: fresh, committed and archived JSON schema/content, reports and manifests agree")
    print(f"status={results['status']}; inputs={len(results['input_sha256'])}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
