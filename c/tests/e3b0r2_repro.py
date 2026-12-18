#!/usr/bin/env python3
"""E3B0R2 independent-residual reproduction harness.

Usage: e3b0r2_repro.py [--module-dir DIR] [--json OUT]

Exercises the seven independently reproduced residuals (F01, F02-A, F02-B,
F04, F05, F06, F07) against a given implementation of `e3b0_campaign`. It
reports observed behaviour only, never assertions about source structure, and
never launches a real Colibri model. Only harmless synthetic children are used.
"""
from __future__ import annotations

import argparse
import contextlib
import hashlib
import importlib.util
import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

SLEEP = "/bin/sleep"
# macOS installs POSIX true at /usr/bin/true (the finding's /bin/true).
TRUE = "/usr/bin/true"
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
    """Make stand-in model/tokenizer/engine paths present the approved identities."""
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
def patched_run(camp, handler):
    real = camp.subprocess.run
    camp.subprocess.run = handler
    try:
        yield
    finally:
        camp.subprocess.run = real


@contextlib.contextmanager
def counted_popen(camp):
    real = camp.subprocess.Popen
    calls = []

    def wrapped(*args, **kwargs):
        # Only the supervised child is created with a new session; helper
        # probes use subprocess.run and are not counted as arm processes.
        if kwargs.get("start_new_session"):
            calls.append(list(args[0]) if args and isinstance(args[0], (list, tuple)) else args)
        return real(*args, **kwargs)

    camp.subprocess.Popen = wrapped
    try:
        yield calls
    finally:
        camp.subprocess.Popen = real


class SyntheticCampaign:
    def __init__(self, camp, root: Path, command, campaign_id="camp-r2-repro"):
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
        self.key.write_bytes(b"e3b0r2-reproduction-key")
        self.engine = root / "synthetic-engine"
        self.engine.write_text("#!/bin/sh\nexit 0\n")
        self.engine.chmod(0o755)
        self.ledger = root / f"{campaign_id}-ledger.json"
        self.lock = root / "campaign.lock"
        kwargs = dict(ledger_path=self.ledger, lock_path=self.lock,
                      campaign_id=campaign_id, key_path=self.key,
                      implementation_revision=self.revision,
                      synthetic_child_path=self.command[0],
                      engine_executable_path=self.engine)
        try:
            self.record = camp.provision_campaign(synthetic_child_command=self.command, **kwargs)
        except TypeError:
            self.record = camp.provision_campaign(**kwargs)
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
    attempt_states = {}

    # F01: a separately supplied identity path authorizes a different command.
    with tempfile.TemporaryDirectory() as td, approved_hashes(camp), counted_popen(camp) as pops:
        d = Path(td)
        marker = d / "executed"
        authorized = SyntheticCampaign(camp, d / "authorized", [TRUE], "camp-f01")
        evidence_command = [PYTHON, "-c", f"open({str(marker)!r},'w').write('executed')"]
        result = authorized.run(command=evidence_command, synthetic_child_path=TRUE)
        findings["F01_executed_command_authority"] = {
            "authorized_child": TRUE,
            "executed_command": "python-marker-fixture",
            "marker_written": marker.exists(),
            "process_created": result["process_created"],
            "status": result["status"],
            "residual_present": bool(marker.exists()) and result["process_created"] is True,
        }
        process_creations["F01"] = len(pops)

    # F02-A: memory and swap read fine but ps fails with empty output.
    class Done:
        def __init__(self, code, out):
            self.returncode = code
            self.stdout = out
            self.stderr = ""

    def ps_failure(cmd, **kwargs):
        if cmd[0] == "memory_pressure":
            return Done(0, "System-wide memory free percentage: 70%\n")
        if cmd[0] == "sysctl":
            return Done(0, "used = 1200M\n")
        if cmd[0] == "ps":
            return Done(1, "")
        raise AssertionError(cmd)

    with patched_run(camp, ps_failure):
        facts = camp.resource_facts()
    findings["F02A_process_probe_failure"] = {
        "memory_free_percent": facts.get("memory_free_percent"),
        "swap_used_mib": facts.get("swap_used_mib"),
        "readings_valid": facts.get("readings_valid"),
        "concurrent_large_model_risk": facts.get("concurrent_large_model_risk"),
        "process_discovery_status": facts.get("process_discovery_status"),
        "residual_present": facts.get("readings_valid") is True
        and facts.get("concurrent_large_model_risk") is False,
    }

    # F02-B: NaN memory and swap accepted as healthy.
    nan_facts = {**HEALTHY, "memory_free_percent": float("nan"),
                 "swap_used_mib": float("nan")}
    decision = camp.monitor_decision(nan_facts, camp.APPROVED_THRESHOLDS, phase="launch")
    findings["F02B_non_finite_readings"] = {
        "decision": decision,
        "residual_present": decision.get("ok") is True,
    }

    # F04: a runtime breach waits out the remaining outer deadline.
    with tempfile.TemporaryDirectory() as td, approved_hashes(camp), counted_popen(camp) as pops:
        d = Path(td)
        c = SyntheticCampaign(camp, d / "root", [SLEEP, "30"], "camp-f04")
        started = time.monotonic()
        result = c.run(command=[SLEEP, "30"],
                       runtime_probe=lambda: {**HEALTHY, "memory_free_percent": 10},
                       deadline_seconds=3)
        wall = time.monotonic() - started
        findings["F04_immediate_runtime_response"] = {
            "deadline_seconds": 3,
            "status": result["status"],
            "elapsed_seconds": result.get("elapsed_seconds"),
            "wall_seconds": wall,
            "residual_present": result["status"] == "STOPPED" and wall >= 2.0,
        }
        process_creations["F04"] = len(pops)
        attempt_states["F04"] = json.loads(c.ledger.read_text())["attempts"][0]["status"]

    # F05: a persistent finalization failure is suppressed.
    with tempfile.TemporaryDirectory() as td, approved_hashes(camp), counted_popen(camp) as pops:
        d = Path(td)
        c = SyntheticCampaign(camp, d / "root", [SLEEP, "0.2"], "camp-f05")
        original = camp.finalize_attempt

        def fail_finalize(*args, **kwargs):
            raise RuntimeError("injected persistent ledger write failure")

        camp.finalize_attempt = fail_finalize
        try:
            result = c.run()
        finally:
            camp.finalize_attempt = original
        ledger = json.loads(c.ledger.read_text())
        findings["F05_persistent_finalization"] = {
            "status": result["status"],
            "publication_allowed": (result.get("publication") or {}).get("allowed"),
            "persistent_attempt_status": ledger["attempts"][0]["status"],
            "residual_present": result["status"] == "COMPLETED"
            and (result.get("publication") or {}).get("allowed") is True
            and ledger["attempts"][0]["status"] == "RESERVED",
        }
        process_creations["F05"] = len(pops)
        attempt_states["F05"] = ledger["attempts"][0]["status"]

    sentinel = "PRIVATE_SENTINEL"
    pub = camp.prepare_publication({"arm_id": "cpu-on", "observer": "ON",
                                    "config_allowlist": {"COLI_PROMPT_CACHE": sentinel}})
    findings["F06_configuration_authority"] = {
        "publication": pub,
        "residual_present": pub.get("allowed") is True and sentinel in json.dumps(pub),
    }

    pub = camp.prepare_publication({"arm_id": "cpu-off",
                                    "bounded_counts": {"admitted_events": 12}})
    findings["F07_derived_observer_authority"] = {
        "publication": pub,
        "residual_present": pub.get("allowed") is True,
    }

    return {
        "schema": "c30e.e3b0r2.residual-reproduction/1",
        "findings": findings,
        "residuals_present": sum(1 for f in findings.values() if f.get("residual_present")),
        "finding_count": len(findings),
        "process_creations": process_creations,
        "persistent_attempt_states": attempt_states,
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
