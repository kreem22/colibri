#!/usr/bin/env python3
"""R5 read-only entry/publication checks, including original untracked byte hashes."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[3]
ORIGINAL = Path("/Users/creemac/colibri/colibri")
TEMP = Path("/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode")
BASELINE = "9c2c6644b1a9512e4fcaa5b6f16b80fa96882427"
# R4 publication revision: the authorized remote HEAD at R5 entry.
R4_REMOTE = "48098cfeb7aea743373374b50f66c5f71d7f0496"
MAIN = "0a5504a1dc64f86fcd0fe7db298b0448c730e7e6"


def git(*args, cwd=ROOT):
    return subprocess.check_output(["git", *args], cwd=cwd)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--expected-remote", default=R4_REMOTE)
    parser.add_argument("--output", type=Path,
                        default=ROOT / "docs/experiments/evidence/C32-02A-R5/environment.json")
    args = parser.parse_args()
    before_status = (TEMP / "c32-r5-original-status-before.txt").read_bytes()
    after_status = git("status", "--porcelain=v1", "--untracked-files=all", cwd=ORIGINAL)
    if before_status != after_status:
        raise ValueError("original working-tree status changed")
    before = json.loads((TEMP / "c32-r5-original-untracked-before.json").read_text())
    after = {}
    for name in filter(None, git("ls-files", "--others", "--exclude-standard", "-z",
                                cwd=ORIGINAL).decode().split("\0")):
        path = ORIGINAL / name
        if path.is_symlink():
            after[name] = {"symlink": os.readlink(path)}
        elif path.is_file():
            h = hashlib.sha256()
            with path.open("rb") as fh:
                for chunk in iter(lambda: fh.read(1024 * 1024), b""):
                    h.update(chunk)
            after[name] = {"size": path.stat().st_size, "sha256": h.hexdigest()}
        else:
            after[name] = {"kind": "non-file"}
    if before != after:
        raise ValueError("original untracked paths or bytes changed")
    actual = git("ls-remote", "--heads", "fork",
                 "exp/c31-01-cooperative-prefill", "main").decode()
    refs = {line.split()[1]: line.split()[0] for line in actual.splitlines()}
    if refs["refs/heads/exp/c31-01-cooperative-prefill"] != args.expected_remote:
        raise ValueError("remote experimental branch changed unexpectedly")
    if refs["refs/heads/main"] != MAIN or git("rev-parse", "main").decode().strip() != MAIN:
        raise ValueError("protected main changed")
    if git("rev-parse", "HEAD", cwd=ORIGINAL).decode().strip() != BASELINE:
        raise ValueError("original branch HEAD changed")
    subprocess.run(["git", "merge-base", "--is-ancestor", BASELINE, "HEAD"],
                   cwd=ROOT, check=True)
    changed = git("diff", "--name-only", BASELINE).decode().splitlines()
    untracked = git("ls-files", "--others", "--exclude-standard").decode().splitlines()
    allowed = ("c/campaigns/c32_02a/", "docs/experiments/evidence/C32-02A-R3/",
               "docs/experiments/evidence/C32-02A-R4/",
               "docs/experiments/evidence/C32-02A-R5/",
               "docs/sessions/COLIBRI_SESSION_HANDOVER.md")
    if any(not name.startswith(allowed) for name in changed + untracked):
        raise ValueError("out-of-scope tracked source change")
    summary = {
        "baseline": BASELINE, "isolated_worktree": str(ROOT),
        "detached_head": git("rev-parse", "HEAD").decode().strip(),
        "original_branch_head": BASELINE,
        "original_normal_status_entries": len(git("status", "--porcelain", cwd=ORIGINAL).splitlines()),
        "original_untracked_leaf_entries": len(after),
        "original_untracked_file_bytes": sum(v.get("size", 0) for v in after.values()),
        "original_status_before_after_identical": True,
        "original_status_sha256": hashlib.sha256(after_status).hexdigest(),
        "original_untracked_contents_before_after_identical": True,
        "original_untracked_inventory_sha256": hashlib.sha256(
            json.dumps(after, sort_keys=True).encode()).hexdigest(),
        "fork_remote_refs": refs, "protected_local_main": MAIN,
        "tracked_changes_within_scope": changed,
        "untracked_changes_within_scope": untracked,
        "native_and_kernel_changes_outside_scope": [],
        "scope_note": "Zero inference launches and Metal dispatches by this assignment; "
                      "read-only git, byte hashing and offline Python analysis/tests only. "
                      "No claim about unrelated system-wide activity.",
    }
    text = json.dumps(summary, indent=2, sort_keys=True) + "\n"
    if str(args.output) == "-":
        print(text, end="")
    else:
        args.output.write_text(text)
    print(f"PASS: original status and {len(after)} untracked leaf entries byte-identical; "
          "remote authority, protected main, baseline ancestry and change scope verified")


if __name__ == "__main__":
    main()
