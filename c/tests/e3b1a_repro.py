#!/usr/bin/env python3
"""E3B1A independent-residual reproduction harness.

Usage: e3b1a_repro.py [--module-dir DIR] [--json OUT]

Exercises the five independently reproduced E3B1A residuals (A-E) against a
given implementation of `e3b0_campaign`. It reports observed behaviour only
and never launches a real Colibri model; only harmless synthetic children are
used.
"""
from __future__ import annotations

import argparse
import contextlib
import importlib.util
import json
import subprocess
import sys
import tempfile
import time
from pathlib import Path

SLEEP = "/bin/sleep"
PYTHON = sys.executable
HEALTHY = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 1200,
           "disk_free_gib": 20.0, "concurrent_large_model_risk": False,
           "process_discovery_status": "ok"}


def load_module(module_dir: Path):
    path = module_dir / "e3b0_campaign.py"
    spec = importlib.util.spec_from_file_location("e3b0_campaign_under_test", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


@contextlib.contextmanager
def approved_hashes(camp):
    real = camp.sha256_file

    def patched(path):
        value = str(path)
        if value.endswith(".gguf"):
            return camp.APPROVED_MODEL_SHA256
        if value.endswith("tokenizer.json"):
            return camp.APPROVED_TOKENIZER_SHA256
        if value.endswith("/c/qwen36"):
            return camp.APPROVED_EXECUTABLE_SHA256
        return real(path)

    camp.sha256_file = patched
    try:
        yield
    finally:
        camp.sha256_file = real


@contextlib.contextmanager
def counted_popen(camp):
    real = camp.subprocess.Popen
    calls = []

    def wrapped(*args, **kwargs):
        if kwargs.get("start_new_session"):
            calls.append(list(args[0]) if args and isinstance(args[0], (list, tuple)) else args)
        return real(*args, **kwargs)

    camp.subprocess.Popen = wrapped
    try:
        yield calls
    finally:
        camp.subprocess.Popen = real


class SyntheticCampaign:
    def __init__(self, camp, root: Path, command, campaign_id="camp-e3b1a-repro"):
        self.camp = camp
        self.root = root
        self.root.mkdir(parents=True, exist_ok=True)
        (self.root / "m.gguf").write_text("model")
        (self.root / "tokenizer.json").write_text("tok")
        self.campaign_id = campaign_id
        self.command = list(command)
        self.revision = subprocess.run(
            ["git", "-C", str(camp.REPO), "rev-parse", "HEAD"],
            capture_output=True, text=True, check=True).stdout.strip()
        self.key = root / "authority.key"
        self.key.write_bytes(b"e3b1a-reproduction-key")
        self.engine = root / "synthetic-engine"
        self.engine.write_text("#!/bin/sh\nexit 0\n")
        self.engine.chmod(0o755)
        self.ledger = root / f"{campaign_id}-ledger.json"
        self.lock = root / "campaign.lock"
        self.record = camp.provision_campaign(
            ledger_path=self.ledger, lock_path=self.lock, campaign_id=campaign_id,
            key_path=self.key, implementation_revision=self.revision,
            synthetic_child_path=self.command[0], synthetic_child_command=self.command,
            engine_executable_path=self.engine)
        self.auth = self.ledger.parent / (self.ledger.stem + ".authorization.json")

    def run(self, **kwargs):
        params = dict(authorization_path=self.auth, key_path=self.key, arm_id="cpu-off",
                      command=self.command, campaign_id=self.campaign_id,
                      implementation_revision=self.revision,
                      engine_executable=self.engine,
                      model_gguf=self.root / "m.gguf", tokenizer=self.root / "tokenizer.json",
                      synthetic_child_path=self.command[0],
                      resource_probe=lambda: dict(HEALTHY),
                      runtime_probe=lambda: dict(HEALTHY),
                      deadline_seconds=5, graceful_seconds=1, forced_cleanup_seconds=1)
        params.update(kwargs)
        return self.camp.execute_synthetic_arm(**params)


def reproduce(camp) -> dict:
    findings = {}
    process_creations = {}

    # A: finalization raising OSError (not RuntimeError).
    with tempfile.TemporaryDirectory() as td, approved_hashes(camp), counted_popen(camp) as pops:
        d = Path(td)
        c = SyntheticCampaign(camp, d / "root", [SLEEP, "0.2"], "camp-a")
        original = camp.finalize_attempt

        def fail_finalize(*args, **kwargs):
            raise OSError("injected persistent ledger write failure")

        camp.finalize_attempt = fail_finalize
        try:
            result = c.run()
        finally:
            camp.finalize_attempt = original
        ledger = json.loads(c.ledger.read_text())
        findings["A_persistence_failure"] = {
            "status": result["status"],
            "publication_allowed": (result.get("publication") or {}).get("allowed"),
            "persistent_attempt_status": ledger["attempts"][0]["status"],
            "residual_present": (result["status"] == "COMPLETED"
                                  and (result.get("publication") or {}).get("allowed") is True
                                  and ledger["attempts"][0]["status"] == "RESERVED"),
        }
        process_creations["A"] = len(pops)

    # B: a different arm after an unresolved RESERVED attempt.
    with tempfile.TemporaryDirectory() as td, approved_hashes(camp), counted_popen(camp) as pops:
        d = Path(td)
        c = SyntheticCampaign(camp, d / "root", [SLEEP, "0.2"], "camp-b")
        original = camp.finalize_attempt

        def fail_finalize(*args, **kwargs):
            raise OSError("injected persistent ledger write failure")

        camp.finalize_attempt = fail_finalize
        try:
            first = c.run(arm_id="cpu-off")
        finally:
            camp.finalize_attempt = original
        second = c.run(arm_id="cpu-on")
        ledger = json.loads(c.ledger.read_text())
        findings["B_unresolved_reservation_blocks"] = {
            "first_status": first["status"],
            "second_process_created": second["process_created"],
            "second_status": second["status"],
            "persistent_attempt_statuses": [a["status"] for a in ledger["attempts"]],
            "residual_present": second["process_created"] is True,
        }
        process_creations["B"] = len(pops)

    # C: successful process discovery with empty output.
    empty = camp.classify_processes([])
    findings["C_empty_process_discovery"] = {
        "classification": empty,
        "residual_present": empty.get("concurrent_large_model_risk") is False,
    }

    # D: a runtime breach must persist a campaign stop.
    with tempfile.TemporaryDirectory() as td, approved_hashes(camp), counted_popen(camp) as pops:
        d = Path(td)
        c = SyntheticCampaign(camp, d / "root", [SLEEP, "30"], "camp-d")
        first = c.run(arm_id="cpu-off", runtime_probe=lambda: {**HEALTHY, "memory_free_percent": 10},
                      deadline_seconds=3)
        second = c.run(arm_id="cpu-on", runtime_probe=lambda: {**HEALTHY, "memory_free_percent": 10},
                       deadline_seconds=3)
        ledger = json.loads(c.ledger.read_text())
        findings["D_persistent_campaign_stop"] = {
            "first_status": first["status"],
            "second_process_created": second["process_created"],
            "second_status": second["status"],
            "campaign_stop_present": ledger.get("campaign_stop") is not None,
            "residual_present": second["process_created"] is True,
        }
        process_creations["D"] = len(pops)

    # E: a blocking resource probe must not extend the outer deadline.
    with tempfile.TemporaryDirectory() as td, approved_hashes(camp), counted_popen(camp) as pops:
        d = Path(td)
        c = SyntheticCampaign(camp, d / "root", [SLEEP, "30"], "camp-e")

        def blocking_probe():
            time.sleep(8)
            return dict(HEALTHY)

        started = time.monotonic()
        result = c.run(arm_id="cpu-off", runtime_probe=blocking_probe, deadline_seconds=2)
        wall = time.monotonic() - started
        findings["E_blocking_probe_deadline"] = {
            "deadline_seconds": 2,
            "status": result["status"],
            "wall_seconds": wall,
            "residual_present": wall > 4.0,
        }
        process_creations["E"] = len(pops)

    return {
        "schema": "c30e.e3b1a.residual-reproduction/1",
        "findings": findings,
        "residuals_present": sum(1 for f in findings.values() if f.get("residual_present")),
        "finding_count": len(findings),
        "process_creations": process_creations,
        "actual_colibri_model_launches": 0,
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--module-dir", type=Path, default=Path(__file__).resolve().parent)
    ap.add_argument("--json", type=Path)
    args = ap.parse_args()
    result = reproduce(load_module(args.module_dir.resolve()))
    text = json.dumps(result, indent=2, sort_keys=True)
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(text + "\n")
    print(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
