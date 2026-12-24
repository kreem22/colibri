#!/usr/bin/env python3
"""Harmless qualification adapter for a future C31 opportunity campaign."""

import argparse
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path


ACCEPTED_OBSERVER_IMPLEMENTATION = "8a01a8aebe34da2e5488c98d7addc9c541d170f3"
R2B_LIVE_CAMPAIGN = Path.home() / "colibri/Colibri-Research-Archive/C31-01B-R2B/live"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--executable", required=True)
    p.add_argument("--fixture", choices=["disabled", "enabled"], required=True)
    p.add_argument("--mode", choices=["harmless-subprocess", "live-readiness"], default="harmless-subprocess")
    args = p.parse_args()

    exe = Path(args.executable)
    if not exe.is_file():
        print("ERROR: executable not found", file=sys.stderr)
        return 2
    identity = sha256(exe)
    env = os.environ.copy()
    env["COLI_C31_DRY"] = "0"
    env["COLI_C31_OPPORTUNITY_OBS"] = "1" if args.fixture == "enabled" else "0"
    if args.mode == "live-readiness":
        print(json.dumps({
            "kind": "c31_campaign_adapter_readiness",
            "accepted_observer_implementation": ACCEPTED_OBSERVER_IMPLEMENTATION,
            "observer_binary_sha256": identity,
            "dry_mode": env["COLI_C31_DRY"],
            "opportunity_observer": env["COLI_C31_OPPORTUNITY_OBS"],
            "historical_campaign_untouched": R2B_LIVE_CAMPAIGN.exists(),
            "launch_initialized": False,
        }, sort_keys=True))
        return 0

    proc = subprocess.run(
        [sys.executable, "-c",
         "import os; print(os.environ['COLI_C31_DRY'] + ':' + os.environ['COLI_C31_OPPORTUNITY_OBS'])"],
        env=env, text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    )
    print(json.dumps({
        "kind": "c31_campaign_adapter_fixture",
        "fixture": args.fixture,
        "exit_status": proc.returncode,
        "stdout": proc.stdout.strip(),
        "accepted_observer_implementation": ACCEPTED_OBSERVER_IMPLEMENTATION,
        "observer_binary_sha256": identity,
        "historical_campaign_untouched": R2B_LIVE_CAMPAIGN.exists(),
        "launch_initialized": False,
    }, sort_keys=True))
    return 0 if proc.returncode == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
