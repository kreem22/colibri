#!/usr/bin/env python3
"""Model-free R2 qualification; no engine/service/model execution.

Usage: python3 c/campaigns/c32_03a/qualify_r2.py --out NEW_DIRECTORY
       --native-raw docs/experiments/evidence/C32-03A-R2/raw/native-final

Outputs are create-only. Historical replay uses a disposable source snapshot
inside this authorized worktree, not another user checkout. No remote writes.
"""
import argparse
import difflib
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[3]
BASELINE = "a04826b6be95f6351653247019d754f5b3160b67"
HISTORICAL = "e14a528d3136538e43b812ebb24c63da2fc8e470"
ENV = dict(os.environ, PYTHONDONTWRITEBYTECODE="1")


def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args],
                          capture_output=True, check=True).stdout


def write(path, value):
    with path.open("x", encoding="utf-8") as handle:
        json.dump(value, handle, indent=2, sort_keys=True)
        handle.write("\n")


def suite(root, package, output, env):
    command = [sys.executable, "-m", "unittest", "discover", "-s",
               "c/campaigns/" + package, "-p", "test_*.py", "-v"]
    with output.open("xb") as handle:
        result = subprocess.run(command, cwd=root, env=env, stdout=handle,
                                stderr=subprocess.STDOUT, timeout=180)
    return {"command": command, "exit": result.returncode}


def revalidate_historical_anchors():
    """Map unchanged lines or the explicitly reviewed R1 observation wrapper;
    never rewrite an accepted inventory or relax its symbol checks."""
    inventory = json.loads((ROOT / "c/campaigns/c32_02b/structural_paths.json").read_text())
    old = git("show", HISTORICAL + ":c/qwen36.c").decode().splitlines()
    new = (ROOT / "c/qwen36.c").read_text().splitlines()
    mapping = {}
    for block in difflib.SequenceMatcher(None, old, new, autojunk=False).get_matching_blocks():
        mapping.update((block.a + i, block.b + i) for i in range(block.size))
    checked = []
    for entry in inventory["entries"]:
        line, symbol = entry["line"], entry["symbol"]
        hits = [i for i in range(max(0, line - 4), min(len(old), line + 3))
                if symbol in old[i] and i in mapping and new[mapping[i]] == old[i]]
        if not hits:
            old_skip = "        if (c31_completed && (e == c31_e1 || e == c31_e2)) continue;"
            new_skip = ["        if (c31_completed && (e == c31_e1 || e == c31_e2)) {",
                        "            if (econ) c32_econ_group_cooperative(econ, e);",
                        "            continue;", "        }"]
            current_hits = [i for i in range(len(new)) if new[i:i + 4] == new_skip]
            if entry["id"] != "pair-skip" or old_skip not in old[line - 4:line + 3] or len(current_hits) != 1:
                raise RuntimeError("historical anchor requires source review: " + entry["id"])
            checked.append({"id": entry["id"], "origin_anchor": line, "symbol": symbol,
                            "current_symbol_line": current_hits[0] + 1,
                            "binding": "reviewed R1 observation-only wrapper; predicate/continue unchanged"})
            continue
        checked.append({"id": entry["id"], "origin_anchor": line,
                        "current_symbol_line": mapping[hits[0]] + 1, "symbol": symbol})
    return checked


def historical_suite(output):
    paths = ["c/campaigns/c32_02a", "c/campaigns/c32_02b", "c/qwen36.c",
             "docs/experiments/evidence/C32-01B",
             "docs/experiments/evidence/C32-02B",
             "docs/experiments/C32_02B_RESEARCH.md"]
    data = git("archive", HISTORICAL, *paths)
    with tempfile.TemporaryDirectory(prefix=".r2-history-", dir=ROOT) as tmp:
        root = Path(tmp)
        with tarfile.open(fileobj=io.BytesIO(data)) as archive:
            for member in archive.getmembers():
                path = root / member.name
                if not path.resolve().is_relative_to(root) or not (member.isdir() or member.isfile()):
                    raise RuntimeError("unsafe historical archive entry")
                if member.isdir():
                    path.mkdir(parents=True, exist_ok=True)
                else:
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_bytes(archive.extractfile(member).read())
        # Disposable local metadata lets unchanged historical git-status
        # controls run without weakening or editing a single accepted test.
        subprocess.run(["git", "init", "-q", tmp], check=True, env=ENV)
        objects = Path(git("rev-parse", "--path-format=absolute", "--git-path", "objects").decode().strip())
        (root / ".git/objects/info/alternates").write_text(str(objects) + "\n")
        subprocess.run(["git", "-C", tmp, "read-tree", HISTORICAL], check=True, env=ENV)
        subprocess.run(["git", "-C", tmp, "update-ref", "HEAD", HISTORICAL], check=True, env=ENV)
        return suite(root, "c32_02b", output, ENV)


def preservation():
    frozen = ["c/campaigns/c32_02a", "c/campaigns/c32_02b", "c/qwen36.c",
              "c/campaigns/c32_01b/runner.py"]
    frozen += ["docs/experiments/evidence/" + name
               for name in ("C32-01B", "C32-02A-R3", "C32-02A-R4", "C32-02A-R5",
                            "C32-02B", "C32-02B-R1", "C32-03A-R1")]
    if git("diff", BASELINE, "--", *frozen):
        raise RuntimeError("accepted evidence or protected implementation changed")
    verified = []
    manifests = [ROOT / "c/campaigns/c32_02a/SHA256SUMS.corrected",
                 ROOT / "docs/experiments/evidence/C32-01B/SHA256SUMS.corrected"]
    for name in ("C32-01B/live", "C32-02A-R3", "C32-02A-R4", "C32-02A-R5", "C32-03A-R1"):
        manifests.extend((ROOT / "docs/experiments/evidence" / name).rglob("SHA256SUMS"))
    for manifest in sorted(manifests):
        count = 0
        for line in manifest.read_text().splitlines():
            if not line.strip() or line.startswith("#"):
                continue
            digest, name = line.split(None, 1)
            path = manifest.parent / name.strip().lstrip("*")
            if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
                raise RuntimeError("checksum mismatch: " + str(path))
            count += 1
        verified.append({"manifest": str(manifest.relative_to(ROOT)), "entries": count,
                         "scope": "current immutable bytes"})
    for name, revision in (("C32-02B", "166523e7dd0b88b21605505fd3327b79f0ae796a"),
                            ("C32-02B-R1", HISTORICAL)):
        manifest = "docs/experiments/evidence/" + name + "/SHA256SUMS"
        if git("show", revision + ":" + manifest) != (ROOT / manifest).read_bytes():
            raise RuntimeError("historical manifest rewritten")
        count = 0
        for line in (ROOT / manifest).read_text().splitlines():
            digest, rel = line.split(None, 1)
            if hashlib.sha256(git("show", revision + ":" + rel.strip())).hexdigest() != digest:
                raise RuntimeError("historical checksum mismatch: " + rel)
            count += 1
        verified.append({"manifest": manifest, "entries": count, "revision": revision,
                         "scope": "origin revision including historical handover"})
    return {"baseline": BASELINE, "unchanged_paths": frozen, "manifests": verified}


def historical_scale_and_lifecycle():
    live = ROOT / "docs/experiments/evidence/C32-01B/live/A1"
    data = json.loads((live / "observer.json").read_text())
    inventory = json.loads((live / "request_map.json").read_text())
    rows = []
    for pre in data["prefills"]:
        calls = [c for c in data["calls"] if c["request_id"] == pre["request_id"]]
        rows.append({"request_id": pre["request_id"], "calls": len(calls),
                     "groups": sum(c["nonempty_groups"] for c in calls),
                     "candidates": sum(c["candidate_count"] for c in calls)})
    lifecycle = [json.loads(line) for line in (live / "engine_lifecycle.jsonl").read_text().splitlines()]
    return {"evidence_class": "historical measured C32-01B A1; NOT constructed fixtures",
            "requests": rows, "external_inventory_requests": len(inventory),
            "lifecycle_event_counts": {name: sum(row.get("event") == name for row in lifecycle)
                                     for name in sorted({row["event"] for row in lifecycle})},
            "runner_sha256": hashlib.sha256((ROOT / "c/campaigns/c32_01b/runner.py").read_bytes()).hexdigest()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--native-raw", type=Path, required=True)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    raw = args.native_raw.resolve()
    env = dict(ENV, C32_03A_NATIVE_RAW=str(raw))
    results = {}
    # These suites must be sequential: C32-02A owns temporary fixtures under
    # a path the C32-02B preservation controls inspect.
    results["current_c32_03a"] = suite(ROOT, "c32_03a", out / "c32-03a.log", env)
    results["current_c32_02a"] = suite(ROOT, "c32_02a", out / "c32-02a.log", env)
    results["historical_c32_02b"] = historical_suite(out / "c32-02b-origin.log")
    anchors = revalidate_historical_anchors()
    write(out / "historical-anchors-current-source.json", anchors)
    write(out / "preservation.json", preservation())
    write(out / "historical-scale-and-lifecycle.json", historical_scale_and_lifecycle())

    sys.path.insert(0, str(ROOT / "c/campaigns/c32_03a"))
    import observer as O
    import native_records as N
    import offline_analysis as A
    import test_capacity_contract as C
    import test_r2_integrity as T
    summaries = {}
    for path in sorted(raw.glob("*.stdout.jsonl")):
        summary = [json.loads(line) for line in path.read_text().splitlines()
                   if '"c32_03a_summary"' in line]
        if len(summary) != 1 or summary[0]["failures"] != 0:
            raise RuntimeError("native harness summary missing or failed: " + str(path))
        summaries[path.name] = summary[0]
    if len(summaries) != 4:
        raise RuntimeError("expected all four native harness configurations")
    write(out / "native-summaries.json", summaries)
    T.setUpModule()
    controls = []
    for name, description, expected, make in T._ncs():
        try:
            old = T.STATE["baseline"].observe_request(make(), T.CANONICAL_RID)
            before = A.analyze(old)["status"]
        except KeyError:
            before = "KeyError"
        try:
            N.observe_request(make(), T.CANONICAL_RID)
            raise RuntimeError("negative control accepted: " + name)
        except O.ObservationError as error:
            after = str(error)
        controls.append({"id": name, "description": description, "baseline": before,
                         "corrected": "ObservationError: " + after})
    write(out / "negative-controls.json", controls)
    cases = []
    fixtures = [(str(n), C.population_fixture(n)) for n in (512, 513, 5214, 7835, 32768)]
    fixtures += [("540", C.build_fixture(101, 60, 9)),
                 ("512_calls", C.build_fixture(101, 512, 16)),
                 ("513_calls_overflow", C.build_fixture(101, 512, 16, dropped_calls=1)),
                 ("32768_candidates_boundary", C.candidate_pressure_fixture()),
                 ("32769_candidates_consumer_overflow", C.candidate_pressure_fixture(1))]
    overflow = C.population_fixture(32768)
    call = [r for r in overflow if r["kind"] == "call"][-1]
    call.update(groups_expected=call["groups_expected"] + 1,
                nonempty_groups=call["nonempty_groups"] + 1, routed_rows=call["routed_rows"] + 1)
    overflow[-1].update(groups_total=32769, groups_dropped=1, complete=False)
    fixtures.append(("32769_group_overflow", overflow))
    for name, records in fixtures:
        obs = N.observe_request(records, 101)
        analysis = A.analyze(obs)
        cases.append({"case": name, "fixture_class": "constructed_model_free",
                      "status": analysis["status"], "groups": len(obs.groups),
                      "candidates": len(obs.associations),
                      "complete_economic_results": analysis["complete_economic_results"]})
    write(out / "capacity.json", {"contract": O.load_capacity_contract(), "cases": cases})
    write(out / "source-binding.json", {
        "baseline": BASELINE, "historical_replay": HISTORICAL,
        "development_head": git("rev-parse", "HEAD").decode().strip(),
        "source_sha256": {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                          for p in sorted((ROOT / "c/campaigns/c32_03a").glob("*"))
                          if p.is_file()},
        "engine_sha256": hashlib.sha256((ROOT / "c/qwen36.c").read_bytes()).hexdigest(),
        "harness_sha256": hashlib.sha256((ROOT / "c/tests/qual_c32_03a_native.c").read_bytes()).hexdigest(),
        "documentation_sha256": {
            name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
            for name in ("docs/sessions/COLIBRI_SESSION_HANDOVER.md",
                         "docs/experiments/C32_03A_CAMPAIGN.md",
                         "docs/experiments/evidence/C32-03A-R2/REPORT.md")},
        "inference_launches": 0, "metal_dispatches": 0,
        "current_anchor_entries": len(O.validate_structural_paths(str(ROOT))["entries"]),
        "historical_anchors_revalidated_current": len(anchors),
        "suites": results})
    if any(value["exit"] != 0 for value in results.values()):
        raise SystemExit("qualification failure; preserve all output")
    print("R2 current suites and immutable-origin replay PASS; C32-03B not executed")


if __name__ == "__main__":
    main()
