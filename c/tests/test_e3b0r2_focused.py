#!/usr/bin/env python3
"""E3B0R2 focused regression controls on the corrected execution workflow.

The actual `e3b0_campaign.execute_synthetic_arm` workflow and its resource,
supervisor, persistence and publication boundaries are exercised with harmless
synthetic children only. No real Colibri engine is launched; no external
process is ever signalled or terminated.
"""
from __future__ import annotations

import contextlib
import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp

REPO = HERE.parents[1]
MODEL = Path.home() / (".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/"
                       "Qwen3.6-35B-A3B-UD-IQ2_XXS.gguf")
TOKENIZER = (Path.home() / ".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/"
             "Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri/tokenizer.json")
SLEEP = "/bin/sleep"
TRUE = "/usr/bin/true"  # POSIX true on macOS (finding F01's /bin/true)
PYTHON = sys.executable
HEALTHY = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 1200,
           "disk_free_gib": 20.0, "concurrent_large_model_risk": False,
           "process_discovery_status": "ok"}

RESULTS = {}
PROCESS_CREATIONS = {}


def check(name, fn):
    real_popen = camp.subprocess.Popen
    created = []

    def counted(*args, **kwargs):
        if kwargs.get("start_new_session"):
            created.append(list(args[0]) if args and isinstance(args[0], (list, tuple)) else args)
        return real_popen(*args, **kwargs)

    camp.subprocess.Popen = counted
    PROCESS_CREATIONS[name] = created
    try:
        RESULTS[name] = {"passed": True, "detail": fn(), "process_creations": len(created)}
    except Exception as exc:
        import traceback
        RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}",
                         "traceback": traceback.format_exc(), "process_creations": len(created)}
    finally:
        camp.subprocess.Popen = real_popen


class Campaign:
    def __init__(self, root: Path, command=(SLEEP, "0.2"), campaign_id="camp-r2-focused"):
        self.root = root
        self.root.mkdir(parents=True, exist_ok=True)
        self.campaign_id = campaign_id
        self.command = list(command)
        self.revision = subprocess.run(["git", "-C", str(REPO), "rev-parse", "HEAD"],
                                       capture_output=True, text=True, check=True).stdout.strip()
        self.key = root / "authority.key"
        self.key.write_bytes(b"e3b0r2-focused-authority-key")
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

    def run(self, arm="cpu-off", command=None, **kwargs):
        cmd = list(command) if command is not None else self.command
        params = dict(authorization_path=self.auth, key_path=self.key, arm_id=arm,
                      command=cmd, campaign_id=self.campaign_id,
                      implementation_revision=self.revision,
                      engine_executable=self.engine, model_gguf=MODEL, tokenizer=TOKENIZER,
                      synthetic_child_path=cmd[0],
                      resource_probe=lambda: dict(HEALTHY), runtime_probe=lambda: dict(HEALTHY),
                      deadline_seconds=2, graceful_seconds=1, forced_cleanup_seconds=1)
        params.update(kwargs)
        return camp.execute_synthetic_arm(**params)

    def state(self):
        return json.loads(self.ledger.read_text())


class Done:
    def __init__(self, code, out):
        self.returncode = code
        self.stdout = out
        self.stderr = ""


# --------------------------------------------------------------------------
# F01 — executed command authority
# --------------------------------------------------------------------------

def f01_command_binding():
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        marker = d / "executed"
        authorized = Campaign(d / "a", [TRUE], "camp-f01-identity")
        injected = [PYTHON, "-c", f"open({str(marker)!r},'w').write('x')"]
        result = authorized.run(command=injected, synthetic_child_path=TRUE)
        assert result["process_created"] is False and result["status"] == "BLOCKED", result
        assert not marker.exists()
        assert authorized.state()["attempts"] == []
        # Argument mutation of an otherwise authorized executable is refused.
        args_campaign = Campaign(d / "b", [SLEEP, "1"], "camp-f01-args")
        result = args_campaign.run(command=[SLEEP, "2"])
        assert result["process_created"] is False, result
        assert args_campaign.state()["attempts"] == []
        # Interpreter fixture: a different -c body changes the bound invocation.
        script_a = [PYTHON, "-c", "import time;time.sleep(1)"]
        script_b = [PYTHON, "-c", "import time;time.sleep(5)"]
        interp = Campaign(d / "c", script_a, "camp-f01-interp")
        result = interp.run(command=script_b)
        assert result["process_created"] is False, result
        assert interp.state()["attempts"] == []
    return {"identity_substitution_refused": True, "argument_substitution_refused": True,
            "interpreter_invocation_bound": True, "reservation_never_reached": True}


def f01_actual_revision():
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        c = Campaign(d, command=(SLEEP, "0.1"))
        # A correctly signed record cannot bind a revision other than the one
        # actually checked out.
        forged = dict(c.record)
        forged["implementation_revision"] = "f" * 40
        forged.pop("signature")
        forged["signature"] = camp._sign_record(forged, c.key.read_bytes())
        c.auth.write_text(json.dumps(forged))
        result = c.run()
        assert result["process_created"] is False, result
        assert "actual checked-out revision" in result["reason"]
        # A caller-supplied mismatch is also refused even with a valid record.
        c.auth.write_text(json.dumps(c.record))
        result = c.run(implementation_revision="0" * 40)
        assert result["process_created"] is False, result
        assert c.state()["attempts"] == []
    return {"forged_revision_refused": True, "caller_revision_mismatch_refused": True,
            "actual_checkout_verified": True}


# --------------------------------------------------------------------------
# F02/F03 — resource reading authority
# --------------------------------------------------------------------------

def f02_probe_status():
    def bad_ps(cmd, **kwargs):
        if cmd[0] == "memory_pressure":
            return Done(0, "System-wide memory free percentage: 70%\n")
        if cmd[0] == "sysctl":
            return Done(0, "used = 1200M\n")
        if cmd[0] == "ps":
            return Done(1, "")
        raise AssertionError(cmd)

    real = camp.subprocess.run
    camp.subprocess.run = bad_ps
    try:
        facts = camp.resource_facts()
    finally:
        camp.subprocess.run = real
    assert facts["process_discovery_status"] == "failed"
    assert facts["concurrent_large_model_risk"] is None
    assert camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, "launch")["ok"] is False

    def bad_memory(cmd, **kwargs):
        if cmd[0] == "memory_pressure":
            return Done(1, "")
        if cmd[0] == "sysctl":
            return Done(0, "used = 1200M\n")
        if cmd[0] == "ps":
            return Done(0, " 100 200 python3\n")
        raise AssertionError(cmd)

    camp.subprocess.run = bad_memory
    try:
        facts = camp.resource_facts()
    finally:
        camp.subprocess.run = real
    assert facts["readings_valid"] is False and facts["memory_free_percent"] is None
    assert camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, "launch")["ok"] is False
    return {"process_probe_failure_is_unknown": True, "memory_probe_failure_blocks": True,
            "unknown_never_becomes_absence": True}


def f02_reading_domain():
    for value in (float("nan"), float("inf"), -1, 101, True, "70", None):
        facts = {**HEALTHY, "memory_free_percent": value}
        assert camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, "launch")["ok"] is False
        assert camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, "runtime")["ok"] is False
    for value in (float("nan"), float("inf"), -1, True, "1200", None):
        facts = {**HEALTHY, "swap_used_mib": value}
        assert camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, "launch")["ok"] is False
    assert camp.monitor_decision(HEALTHY, camp.APPROVED_THRESHOLDS, "launch")["ok"] is True
    return {"non_finite_rejected": True, "boolean_rejected": True, "negative_rejected": True,
            "out_of_domain_rejected": True, "valid_reading_accepted": True}


def f02_ownership_authority():
    own_pgid = os.getpgrp()
    owned_line = f" 50001 {own_pgid} python3\n"
    external_line = " 50002 60002 python3\n"
    owned = camp.classify_processes([owned_line], owned_pgids=set())
    assert owned["concurrent_large_model_risk"] is False
    external = camp.classify_processes([owned_line, external_line], owned_pgids=set())
    assert external["concurrent_large_model_risk"] is True
    assert "python3" in external["risk_class_names"]
    # A registered owned group is excluded by authority, not by name.
    registered = camp.classify_processes([owned_line, external_line], owned_pgids={60002})
    assert registered["concurrent_large_model_risk"] is False
    malformed = camp.classify_processes(["garbage"], owned_pgids=set())
    assert malformed["concurrent_large_model_risk"] is None
    assert malformed["process_discovery_status"] != "ok"
    return {"owned_child_does_not_block": True, "external_equivalent_competes": True,
            "engine_name_not_globally_excluded": True, "malformed_discovery_unknown": True}


def f03_probe_timeout():
    def stalled(cmd, **kwargs):
        raise subprocess.TimeoutExpired(cmd, 5)

    real = camp.subprocess.run
    camp.subprocess.run = stalled
    started = time.monotonic()
    try:
        facts = camp.resource_facts()
    finally:
        camp.subprocess.run = real
    elapsed = time.monotonic() - started
    assert elapsed < 1.0, elapsed
    assert facts["readings_valid"] is False
    assert facts["process_discovery_status"] == "failed"
    assert camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, "launch")["ok"] is False
    return {"probe_time_bounded_seconds": elapsed, "stalled_probe_blocks": True}


# --------------------------------------------------------------------------
# F04 — immediate runtime safety response
# --------------------------------------------------------------------------

def _assert_immediate_stop(result, c):
    assert result["status"] == "STOPPED", result
    assert result["process_created"] is True
    assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
    assert result["cleanup"]["termination_initiated"] is True
    assert result["cleanup"]["initiation_latency_seconds"] < 0.2
    assert result["elapsed_seconds"] < 1.5
    assert c.state()["attempts"][0]["status"] == "STOPPED"


def f04_immediate_breach():
    with tempfile.TemporaryDirectory() as td:
        c = Campaign(Path(td), (SLEEP, "30"), "camp-f04-breach")
        result = c.run(runtime_probe=lambda: {**HEALTHY, "memory_free_percent": 10},
                       deadline_seconds=2)
        _assert_immediate_stop(result, c)
        return {"status": result["status"], "elapsed_seconds": result["elapsed_seconds"],
                "cleanup_elapsed_seconds": result["cleanup"]["cleanup_elapsed_seconds"],
                "initiation_latency_seconds": result["cleanup"]["initiation_latency_seconds"],
                "surviving_owned": result["cleanup"]["surviving_owned"]}


def f04_monitor_failure():
    with tempfile.TemporaryDirectory() as td:
        c = Campaign(Path(td), (SLEEP, "30"), "camp-f04-monitor")
        result = c.run(runtime_probe=lambda: {**HEALTHY, "readings_valid": False},
                       deadline_seconds=2)
        _assert_immediate_stop(result, c)
        return {"status": result["status"], "elapsed_seconds": result["elapsed_seconds"],
                "surviving_owned": result["cleanup"]["surviving_owned"]}


def f04_cleanup_budget():
    refuse = (PYTHON, "-c",
              "import signal,time;signal.signal(signal.SIGTERM,signal.SIG_IGN);time.sleep(30)")
    with tempfile.TemporaryDirectory() as td:
        c = Campaign(Path(td), refuse, "camp-f04-budget")
        result = c.run(deadline_seconds=0.5, graceful_seconds=1, forced_cleanup_seconds=1)
        assert result["status"] in {"TIMEOUT", "STOPPED"}, result
        assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
        assert result["cleanup"]["cleanup_elapsed_seconds"] <= 2.5
        return {"status": result["status"],
                "cleanup_elapsed_seconds": result["cleanup"]["cleanup_elapsed_seconds"],
                "budget_seconds": 2, "surviving_owned": result["cleanup"]["surviving_owned"]}


def f04_parent_exit_survivor():
    orphan = (PYTHON, "-c",
              "import os,subprocess;subprocess.Popen(['/bin/sleep','30']);os._exit(0)")
    with tempfile.TemporaryDirectory() as td:
        c = Campaign(Path(td), orphan, "camp-f04-orphan")
        result = c.run(deadline_seconds=2)
        assert result["status"] == "FAILED", result
        assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
        assert c.state()["attempts"][0]["status"] == "FAILED"
        return {"status": result["status"], "reason": result["reason"],
                "surviving_owned": result["cleanup"]["surviving_owned"]}


def f04_unverified_cleanup_blocks():
    with tempfile.TemporaryDirectory() as td:
        c = Campaign(Path(td), (SLEEP, "0.1"), "camp-f04-unverified")
        real_members = camp._group_members
        camp._group_members = lambda pgid, **kwargs: [999999]
        try:
            result = c.run()
        finally:
            camp._group_members = real_members
        assert result["status"] == "FAILED", result
        assert result["cleanup_verified"] is False
        assert result["publication"]["allowed"] is False
        assert c.state()["recovery_required"] is True
        next_result = c.run(arm="cpu-on")
        assert next_result["process_created"] is False, next_result
        return {"status": result["status"], "publication_allowed": False,
                "recovery_required": True, "further_admission_refused": True}


# --------------------------------------------------------------------------
# F05 — persistent finalization authority
# --------------------------------------------------------------------------

def f05_finalization_failure():
    with tempfile.TemporaryDirectory() as td:
        c = Campaign(Path(td), (SLEEP, "0.1"), "camp-f05-finalize")
        original = camp.finalize_attempt

        def fail(*args, **kwargs):
            raise RuntimeError("injected persistent write failure")

        camp.finalize_attempt = fail
        try:
            result = c.run()
        finally:
            camp.finalize_attempt = original
        assert result["status"] == "BLOCKED", result
        assert result["finalization_ok"] is False
        assert result["publication"]["allowed"] is False
        assert c.state()["attempts"][0]["status"] == "RESERVED"
        assert c.state()["recovery_required"] is True
        assert c.run()["process_created"] is False
        return {"status": result["status"], "publication_allowed": False,
                "persistent_attempt_status": "RESERVED", "further_admission_refused": True}


def f05_process_creation_failure():
    with tempfile.TemporaryDirectory() as td:
        c = Campaign(Path(td), (SLEEP, "0.1"), "camp-f05-popen")
        real_popen = camp.subprocess.Popen

        def fail(command, **kwargs):
            if kwargs.get("start_new_session"):
                raise OSError("injected process creation failure")
            return real_popen(command, **kwargs)

        camp.subprocess.Popen = fail
        try:
            result = c.run()
        finally:
            camp.subprocess.Popen = real_popen
        assert result["process_created"] is False, result
        assert result["status"] == "FAILED", result
        assert c.state()["attempts"][0]["status"] == "FAILED"
        assert c.run()["process_created"] is False
        return {"process_created": False, "status": result["status"],
                "attempt_consumed": "FAILED", "actual_colibri_model_launches": 0}


# --------------------------------------------------------------------------
# F06/F07 — publication authority
# --------------------------------------------------------------------------

def f06_configuration_authority():
    sentinel = "PRIVATE_SENTINEL"
    rejected = camp.prepare_publication({"arm_id": "cpu-on", "observer": "ON",
                                         "config_allowlist": {"COLI_PROMPT_CACHE": sentinel}})
    assert rejected["allowed"] is False
    assert sentinel not in json.dumps(rejected)
    accepted = camp.prepare_publication({
        "arm_id": "cpu-off", "observer": "OFF", "outcome": "OK",
        "config_allowlist": {"COLI_PROMPT_CACHE": "0", "Q36_GQ_ZC": "1"}})
    assert accepted["allowed"] is True
    assert accepted["compact_evidence"]["config_allowlist"]["COLI_PROMPT_CACHE"] == "0"
    # Bounded numeric fields enforce actual bounds.
    for counts in ({"admitted_events": 966}, {"generated_tokens": 3},
                   {"capture_bytes": 64 * 1024 * 1024 + 1}, {"lost_events": -1},
                   {"generated_tokens": True}):
        assert camp.prepare_publication({"arm_id": "metal-on", "observer": "ON",
                                         "bounded_counts": counts})["allowed"] is False
    return {"sentinel_rejected": True, "sentinel_absent_from_diagnostics": True,
            "canonical_values_accepted": True, "numeric_bounds_enforced": True}


def f06_recorder_evidence_bindings():
    digests = ["a" * 64]
    good = camp.prepare_publication({"arm_id": "metal-on", "observer": "ON",
                                     "outcome": "OK",
                                     "bounded_counts": {"admitted_events": 12},
                                     "integrity_bindings": digests})
    assert good["allowed"] is True
    missing = camp.prepare_publication({"arm_id": "metal-on", "observer": "ON",
                                        "bounded_counts": {"admitted_events": 12}})
    assert missing["allowed"] is False
    sentinel = "LEAK-SENTINEL"
    bad_binding = camp.prepare_publication({"arm_id": "metal-on", "observer": "ON",
                                            "bounded_counts": {"admitted_events": 12},
                                            "integrity_bindings": [sentinel]})
    assert bad_binding["allowed"] is False and sentinel not in json.dumps(bad_binding)
    return {"on_arm_with_bindings_allowed": True, "bindings_required": True,
            "binding_content_not_leaked": True}


def f07_derived_observer_authority():
    sentinel = "RECORDER-SENTINEL"
    # OFF arm derived from the canonical ID, with the redundant field omitted.
    omitted = camp.prepare_publication({"arm_id": "cpu-off",
                                        "bounded_counts": {"admitted_events": 12}})
    assert omitted["allowed"] is False
    contradictory = camp.prepare_publication({"arm_id": "cpu-off", "observer": "ON",
                                              "bounded_counts": {"admitted_events": 12}})
    assert contradictory["allowed"] is False
    compute_contradiction = camp.prepare_publication({"arm_id": "cpu-off",
                                                      "compute": "METAL_REQUESTED"})
    assert compute_contradiction["allowed"] is False
    # A valid OFF-arm publication with no recorder counts is allowed.
    valid = camp.prepare_publication({"arm_id": "cpu-off", "outcome": "OK",
                                      "bounded_counts": {"generated_tokens": 2},
                                      "config_allowlist": {"C30E_CCTV": "0"}})
    assert valid["allowed"] is True
    assert valid["compact_evidence"]["observer"] == "OFF"
    assert camp.prepare_publication({"bounded_counts": {"generated_tokens": 1}})["allowed"] is False
    assert sentinel not in json.dumps(valid)
    return {"omitted_observer_cannot_bypass": True, "contradictory_facts_rejected": True,
            "off_arm_no_recorder_counts": True, "derived_observer_enforced": True}


def integrated_authority_boundary():
    with tempfile.TemporaryDirectory() as td:
        c = Campaign(Path(td), (SLEEP, "0.1"), "camp-r2-integrated")
        result = c.run()
        assert result["process_created"] is True and result["status"] == "COMPLETED", result
        assert result["publication"]["allowed"] is True
        assert result["actual_colibri_model_launches"] == 0
        evidence = result["publication"]["compact_evidence"]
        assert set(evidence) <= {"arm_id", "compute", "observer", "outcome", "protocol_result",
                                 "bounded_counts", "config_allowlist", "integrity_bindings"}
        assert evidence["compute"] == "CPU_ONLY" and evidence["observer"] == "OFF"
        assert "admitted_events" not in evidence.get("bounded_counts", {})
        state = c.state()
        assert len(state["attempts"]) == 1 and state["attempts"][0]["status"] == "COMPLETED"
        assert state["attempts"][0]["recovery_required"] is False
        assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
        # Canonical CPU profile keeps the accepted host zero-copy mapping.
        env = camp.sanitized_env("cpu-off")
        assert env["Q36_GQ_ZC"] == "1" and env["COLI_METAL_IQ2_XXS"] == "0"
        assert env["COLI_METAL_IQ2_ZC_REG"] == "0" and env["C30E_CCTV"] == "0"
        metal = camp.sanitized_env("metal-on")
        assert metal["COLI_METAL_IQ2_XXS"] == "1" and metal["C30E_CCTV"] == "1"
        return {"status": result["status"], "publication_allowed": True,
                "persistent_attempt_status": "COMPLETED", "cleanup_verified": True,
                "actual_colibri_model_launches": 0, "config_continuity": True}


for name, fn in (
    ("f01_command_binding", f01_command_binding),
    ("f01_actual_revision", f01_actual_revision),
    ("f02_probe_status", f02_probe_status),
    ("f02_reading_domain", f02_reading_domain),
    ("f02_ownership_authority", f02_ownership_authority),
    ("f03_probe_timeout", f03_probe_timeout),
    ("f04_immediate_breach", f04_immediate_breach),
    ("f04_monitor_failure", f04_monitor_failure),
    ("f04_cleanup_budget", f04_cleanup_budget),
    ("f04_parent_exit_survivor", f04_parent_exit_survivor),
    ("f04_unverified_cleanup_blocks", f04_unverified_cleanup_blocks),
    ("f05_finalization_failure", f05_finalization_failure),
    ("f05_process_creation_failure", f05_process_creation_failure),
    ("f06_configuration_authority", f06_configuration_authority),
    ("f06_recorder_evidence_bindings", f06_recorder_evidence_bindings),
    ("f07_derived_observer_authority", f07_derived_observer_authority),
    ("integrated_authority_boundary", integrated_authority_boundary),
):
    check(name, fn)

verdict = {
    "schema": "c30e.e3b0r2.focused-controls/1",
    "controls": RESULTS,
    "count": len(RESULTS),
    "passed": sum(1 for r in RESULTS.values() if r["passed"]),
    "ok": all(r["passed"] for r in RESULTS.values()),
    "process_creation_counts": {k: len(v) for k, v in PROCESS_CREATIONS.items()},
    "process_creations_total": sum(len(v) for v in PROCESS_CREATIONS.values()),
    "actual_colibri_model_launches": 0,
}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)
