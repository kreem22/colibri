#!/usr/bin/env python3
"""Offline regeneration/freshness gate. Run from any working directory.

Checksums authenticate bytes, not freshness: always execute the production CLI
and compare its entire structured result and deterministic report to BOTH copies.
Historical C32-02A/R2/R3/R4 archives are immutable; the R5 archive supersedes them.

A complete schema-2 result is necessary but not sufficient: production
regeneration is additionally anchored to the authorized native evidence
(`anchor`). A disposable fixture that is internally self-consistent can pass
the completeness gate and the CLI; only the frozen native-evidence authority
(`NATIVE_EVIDENCE_AUTHORITY.json`) establishes that the consumed evidence is
the authorized native evidence. That authority is an independently derived,
committed digest inventory of exactly the seven required native inputs; it is
never derived from a mutable economic result, a regenerated archive or a
fixture, and regeneration never rewrites it (F05-B closure).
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
ARCHIVE = ROOT / "docs/experiments/evidence/C32-02A-R5/published"
AUTHORITY = HERE / "NATIVE_EVIDENCE_AUTHORITY.json"
# Exactly the native input identities production regeneration must consume.
REQUIRED_INPUTS = ("A0/request_map.json", "A1/observer.json", "A1/request_map.json",
                   "B0/request_map.json", "B1/identity.json", "B1/observer.json",
                   "B1/request_map.json")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def load_authority(path):
    """Load the frozen native-evidence authority, rejecting any malformed inventory."""
    try:
        doc = json.loads(Path(path).read_text())
    except (OSError, ValueError) as exc:
        raise ValueError(f"publication refused: native evidence authority "
                         f"unreadable: {exc}") from exc
    if not isinstance(doc, dict) or doc.get("schema") != 1:
        raise ValueError("publication refused: native evidence authority is malformed")
    inputs = doc.get("inputs")
    if not isinstance(inputs, dict):
        raise ValueError("publication refused: native evidence authority is malformed")
    missing = sorted(set(REQUIRED_INPUTS) - set(inputs))
    additional = sorted(set(inputs) - set(REQUIRED_INPUTS))
    if missing or additional:
        raise ValueError("publication refused: native evidence authority inventory "
                         f"missing={missing} additional={additional}")
    for name, expected in sorted(inputs.items()):
        if (not isinstance(expected, str) or len(expected) != 64
                or any(c not in "0123456789abcdef" for c in expected)):
            raise ValueError(f"publication refused: authority digest for {name} "
                             "is malformed")
    return inputs


def anchor(evidence, authority=AUTHORITY):
    """Refuse publication from evidence that is not the authorized native evidence.

    Authorization derives exclusively from the frozen, independently derived
    digest inventory (F05-B closure): it must contain exactly the seven
    required native input identities, and the actual consumed bytes must match
    it. A mutable economic result, regenerated archive or fixture can never
    authorize itself; fixture self-consistency or gate passage never
    substitutes for this anchor.
    """
    inputs = load_authority(authority)
    for name, expected in sorted(inputs.items()):
        arm, _, filename = name.partition("/")
        path = Path(evidence) / arm / filename
        actual = digest(path) if path.is_file() else None
        if actual != expected:
            raise ValueError(f"publication refused: evidence {name} is not the "
                             f"authorized native evidence")
    return inputs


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
        # Anchor to the frozen native-evidence authority before any
        # publication target is touched, including during --regenerate. The
        # fresh analysis must have consumed exactly the authorized inputs.
        authorized = anchor(evidence)
        if fresh.get("input_sha256") != authorized:
            raise ValueError("publication refused: fresh analysis consumed "
                             "inputs differing from the frozen native evidence "
                             "authority")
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
        # The authority file is manifest-bound but never a regeneration
        # target: regeneration cannot rewrite its own evidence authority.
        for base, files, name in (
                (HERE, [*HERE.glob("*.py"), targets[0][0], targets[1][0], AUTHORITY],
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
