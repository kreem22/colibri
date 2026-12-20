#!/usr/bin/env python3
"""C30E E3B1C-F01 - supervised process ownership and cleanup controls.

Model-free. The REAL topology controls use the accepted recorder-linked LLDB
fixture and the actual live resource probe; the remaining controls use
deterministic synthetic process observations. No Colibri model is launched,
no production engine runs, no authority is issued and no campaign is
recovered, reset or executed.
"""
from __future__ import annotations

import contextlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path.insert(0, str(HERE))

import e3b0_campaign as camp                    # noqa: E402
import e3b1br2_observation_connection as conn   # noqa: E402

RESULTS = {}
CONTROL_KIND = {}
HEALTHY = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 100,
           "disk_free_gib": 20, "concurrent_large_model_risk": False,
           "process_discovery_status": "ok"}
REAL_KIND = "real-host-topology-and-live-resource-probe"
SYN_KIND = "deterministic-synthetic-observation"


def with_hashes(fn):
    def wrapped():
        with approved_hashes():
            return fn()
    return wrapped


def check(name, kind, fn):
    CONTROL_KIND[name] = kind
    try:
        RESULTS[name] = {"passed": True, "detail": fn()}
    except Exception as exc:  # noqa: BLE001 - the control reports failure
        import traceback
        RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}",
                         "traceback": traceback.format_exc()}


@contextlib.contextmanager
def approved_hashes():
    """Patch ONLY stand-in identity names; every other hash is real."""
    real = camp.sha256_file

    def patched(path):
        name = Path(str(path)).name
        if name == "m.gguf":
            return camp.APPROVED_MODEL_SHA256
        if name == "tokenizer.json":
            return camp.APPROVED_TOKENIZER_SHA256
        return real(path)

    camp.sha256_file = patched
    try:
        yield
    finally:
        camp.sha256_file = real


def row(pid, ppid, pgid, comm, start="Sun Dec 20 10:00:00 2026"):
    return {"pid": pid, "ppid": ppid, "pgid": pgid, "start": start,
            "stat": "S", "comm": comm}


def three_columns(rows):
    return [f"{r['pid']} {r['pgid']} {r['comm']}" for r in rows]


# Build the accepted model-free fixture (genuine recorder/capture sources).
_BUILD = tempfile.mkdtemp(prefix="f01-ownership-fixture-")
FIXTURE = Path(_BUILD) / "observation_fixture"
subprocess.run(
    ["clang", "-O1", "-DC30E_CCTV_ENABLED=1", "-Wno-deprecated-pragma", "-Ic",
     str(HERE / "test_e3b1br2_observation_fixture.c"),
     str(HERE.parent / "c30e_cctv_observer.c"),
     str(HERE.parent / "c30e_cctv_capture.c"), "-lpthread", "-o", str(FIXTURE)],
    cwd=REPO, capture_output=True, check=True, timeout=180)
FIXTURE.chmod(0o755)
OWN_SPAWNS = {}


def remember(proc, label):
    """Record a process this test created, with its identity, for owned cleanup."""
    observation = camp.observe_process_topology()
    for candidate in observation["rows"]:
        if candidate["pid"] == proc.pid:
            OWN_SPAWNS[proc.pid] = {**candidate, "label": label}
            return candidate
    OWN_SPAWNS[proc.pid] = {"pid": proc.pid, "label": label, "start": None}
    return None


def reap_own_spawns():
    """Signal ONLY processes this test created and identity-verified."""
    observation = camp.observe_process_topology()
    by_pid = {r["pid"]: r for r in observation["rows"]}
    for pid, identity in list(OWN_SPAWNS.items()):
        current = by_pid.get(pid)
        if current is None:
            continue
        if identity.get("start") is not None and current["start"] != identity["start"]:
            continue  # PID reuse: never signal a reused identity
        try:
            os.kill(pid, 9)
        except (ProcessLookupError, PermissionError, OSError):
            pass
    OWN_SPAWNS.clear()


def setup_arm(base, campaign_id, engine):
    base.mkdir(parents=True, exist_ok=True)
    key = base / "campaign.key"
    key.write_text("f01-ownership-key")
    plan = conn.prepare_campaign_observation(campaign_root=base / "campaign",
                                             engine_path=engine, arm_id="cpu-on")
    camp.provision_campaign(
        ledger_path=base / "ledger.json", lock_path=base / "lock",
        campaign_id=campaign_id, key_path=key,
        implementation_revision=camp.actual_implementation_revision(),
        synthetic_child_path=plan["command"][0],
        synthetic_child_command=plan["command"], engine_executable_path=engine)
    for name in ("m.gguf", "tokenizer.json"):
        (base / name).write_text("stand-in")
    return {"base": base, "key": key, "plan": plan, "campaign_id": campaign_id,
            "authorization": base / "ledger.authorization.json"}


def run_model_free_arm(setup, campaign_id, engine, *, scenario, probe,
                       deadline=8, attempt="attempt"):
    base = setup["base"]
    return conn.execute_debugger_bound_observation(
        authorization_path=setup["authorization"], key_path=setup["key"],
        campaign_id=campaign_id, arm_id="cpu-on",
        campaign_root=base / "campaign", attempt_root=base / attempt,
        engine_executable=engine, model_gguf=base / "m.gguf",
        tokenizer=base / "tokenizer.json", scenario=scenario,
        resource_probe=probe, deadline_seconds=deadline)


# ---------------------------------------------------------------------------
# Deterministic synthetic-observation controls
# ---------------------------------------------------------------------------

def baseline_defect_reproduced():
    rows = [row(1000, 900, 1000, "lldb"),
            row(1001, 1000, 1001, "qwen36_fixture"),
            row(1002, 1000, 1002, "debugserver")]
    baseline = camp.classify_processes(three_columns(rows), owned_pgids={1000})
    tracker = camp.OwnedProcessTopology(1000, supervisor_pid=900)
    tracker.adopt_creation_root({"status": "ok", "rows": [rows[0]]})
    snapshot = tracker.observe({"status": "ok", "rows": rows})
    corrected = camp.classify_processes(
        three_columns(rows), owned_pids=snapshot["owned_pids"],
        owned_pgids=set(snapshot["fully_owned_pgids"]))
    assert baseline["concurrent_large_model_risk"] is True, baseline
    assert "qwen36_fixture" in baseline["risk_class_names"], baseline
    assert corrected["concurrent_large_model_risk"] is False, corrected
    assert set(snapshot["owned_pids"]) == {1000, 1001, 1002}, snapshot
    assert set(snapshot["fully_owned_pgids"]) == {1000, 1001, 1002}, snapshot
    assert snapshot["ambiguous"] is False
    return {"baseline_false_competition": True,
            "baseline_risk_names": baseline["risk_class_names"],
            "corrected_owned_pids": snapshot["owned_pids"],
            "corrected_competing": corrected["concurrent_large_model_risk"],
            "separately_grouped_helper_and_inferior_owned": True}


def unrelated_same_group_not_registered():
    rows = [row(2000, 900, 2000, "lldb"),
            row(2001, 900, 2000, "qwen36_fixture")]   # same PGID, NOT descended from root
    tracker = camp.OwnedProcessTopology(2000, supervisor_pid=900)
    tracker.adopt_creation_root({"status": "ok", "rows": [rows[0]]})
    snapshot = tracker.observe({"status": "ok", "rows": rows})
    assert 2001 not in snapshot["owned_pids"], snapshot
    assert 2000 not in snapshot["fully_owned_pgids"], snapshot
    decision = camp.classify_processes(
        three_columns(rows), owned_pids=snapshot["owned_pids"],
        owned_pgids=set(snapshot["fully_owned_pgids"]))
    assert decision["concurrent_large_model_risk"] is True, decision
    return {"unverified_group_member_not_registered": True,
            "unrelated_process_competes": True,
            "fully_owned_pgids": snapshot["fully_owned_pgids"]}


def ambiguity_fails_closed():
    duplicate = camp.OwnedProcessTopology(3000, supervisor_pid=900)
    snap = duplicate.observe({"status": "ok", "rows": [
        row(3000, 900, 3000, "lldb"), row(3000, 900, 3000, "lldb")]})
    assert snap["ambiguous"] is True, snap
    malformed = camp.OwnedProcessTopology(3001, supervisor_pid=900)
    snap2 = malformed.observe({"status": "malformed", "rows": []})
    assert snap2["ambiguous"] is True and snap2["discovery_status"] == "malformed", snap2
    real = camp.observe_process_topology
    camp.observe_process_topology = lambda *a, **k: {"status": "ok", "rows": [
        row(3000, 900, 3000, "lldb"), row(3000, 900, 3000, "lldb")]}
    try:
        facts = camp.resource_facts_with_ownership(duplicate)
    finally:
        camp.observe_process_topology = real
    assert facts["concurrent_large_model_risk"] is None, facts
    assert camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, "runtime")["ok"] is False
    return {"duplicate_pid_ambiguous": True, "malformed_ambiguous": True,
            "unknown_competition_blocks": True}


def stale_reused_and_reparenting():
    tracker = camp.OwnedProcessTopology(4000, supervisor_pid=900)
    tracker.adopt_creation_root({"status": "ok", "rows": [row(4000, 900, 4000, "lldb")]})
    first = [row(4000, 900, 4000, "lldb"), row(4001, 4000, 4001, "qwen36_child")]
    tracker.observe({"status": "ok", "rows": first})
    # Reparenting: verified child survives its parent's exit (ppid becomes 1).
    reparented = [row(4000, 900, 4000, "lldb"), row(4001, 1, 4001, "qwen36_child")]
    snap = tracker.observe({"status": "ok", "rows": reparented})
    assert 4001 in snap["owned_pids"], snap
    decision = camp.classify_processes(
        three_columns(reparented), owned_pids=snap["owned_pids"],
        owned_pgids=set(snap["fully_owned_pgids"]))
    assert decision["concurrent_large_model_risk"] is False, decision
    # PID reuse: same PID, new start marker, unrelated parent -> not owned.
    reused = [row(4000, 900, 4000, "lldb"),
              row(4001, 777, 4001, "qwen36_child", start="Mon Dec 21 11:00:00 2026")]
    snap2 = tracker.observe({"status": "ok", "rows": reused})
    assert 4001 not in snap2["owned_pids"], snap2
    decision2 = camp.classify_processes(
        three_columns(reused), owned_pids=snap2["owned_pids"],
        owned_pgids=set(snap2["fully_owned_pgids"]))
    assert decision2["concurrent_large_model_risk"] is True, decision2
    return {"reparenting_retains_ownership": True, "stale_start_drops_ownership": True,
            "reused_identity_competes": True}


def incomplete_discovery_cannot_qualify_cleanup():
    tracker = camp.OwnedProcessTopology(5000, supervisor_pid=os.getpid())
    tracker.adopt_creation_root({"status": "ok", "rows": [row(5000, os.getpid(), 5000, "lldb")]})
    tracker.observe({"status": "ok", "rows": [row(5000, os.getpid(), 5000, "lldb")]})
    proc = subprocess.Popen(["/bin/sleep", "0.2"], start_new_session=True,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    remember(proc, "incomplete-discovery-child")
    real = camp.observe_process_topology
    camp.observe_process_topology = lambda *a, **k: {"status": "failed", "rows": []}
    try:
        result = camp.stop_owned_topology(proc, tracker, immediate=True,
                                          graceful_seconds=0.1,
                                          forced_cleanup_seconds=0.1)
    finally:
        camp.observe_process_topology = real
    assert result["ok"] is False, result
    assert result["surviving_owned"] is None, result
    assert "discovery incomplete" in result["reason"], result
    return {"ok": False, "surviving_owned": None, "reason": result["reason"]}


def aggregate_cleanup_deadline():
    """Two stuck verified identities must not multiply the 0.2 s + 0.2 s budget."""
    tracker = camp.OwnedProcessTopology(6000, supervisor_pid=os.getpid())
    tracker.adopt_creation_root({"status": "ok", "rows": [row(6000, os.getpid(), 6000, "lldb")]})
    tracker.observe({"status": "ok", "rows": [
        row(6000, os.getpid(), 6000, "lldb"),
        row(990001, 6000, 990001, "debugserver"),
        row(990002, 990001, 990002, "qwen36_child")]})
    proc = subprocess.Popen(["/bin/sleep", "0.1"], start_new_session=True,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    remember(proc, "aggregate-deadline-child")
    # Invented identities MUST use mocked signal operations, even when their
    # PIDs are expected to be absent on the host.
    stuck = [row(6000, os.getpid(), 6000, "lldb"),
             row(990001, 6000, 990001, "debugserver"),
             row(990002, 990001, 990002, "qwen36_child")]
    real_obs = camp.observe_process_topology
    real_members = camp._group_members
    real_kill, real_killpg = os.kill, os.killpg
    signal_requests = []
    os.kill = lambda pid, sig: signal_requests.append((pid, int(sig)))
    os.killpg = lambda pid, sig: signal_requests.append((pid, int(sig)))
    camp.observe_process_topology = lambda *a, **k: {"status": "ok", "rows": stuck}
    camp._group_members = lambda pgid, **kwargs: []
    started = time.monotonic()
    try:
        result = camp.stop_owned_topology(proc, tracker, immediate=True,
                                          graceful_seconds=0.2,
                                          forced_cleanup_seconds=0.2)
    finally:
        camp.observe_process_topology = real_obs
        camp._group_members = real_members
        os.kill, os.killpg = real_kill, real_killpg
    elapsed = time.monotonic() - started
    assert elapsed < 0.9, elapsed
    assert result["ok"] is False, result
    assert {990001, 990002} <= set(result["surviving_owned"] or []), result
    return {"elapsed_seconds": round(elapsed, 3), "budget_seconds": 0.4,
            "survivors": result["surviving_owned"], "not_multiplied": True}


# ---------------------------------------------------------------------------
# Real host topology controls (model-free LLDB + actual live resource probe)
# ---------------------------------------------------------------------------

def real_topology_corrected_ownership_and_cleanup():
    with tempfile.TemporaryDirectory(prefix="f01-owned-arm-") as td:
        base = Path(td)
        engine = base / "qwen36_fixture"
        shutil.copyfile(FIXTURE, engine)
        engine.chmod(0o755)
        with approved_hashes():
            setup = setup_arm(base / "camp", "f01-owned-arm", engine)
            result = run_model_free_arm(setup, "f01-owned-arm", engine, scenario="hang",
                                        probe=camp.resource_facts, deadline=7)
        ownership = result.get("process_ownership") or {}
        owned = {p["pid"]: p for p in ownership.get("owned_processes", [])}
        assert result["process_created"] is True, result
        assert "compet" not in str(result.get("reason", "")).lower(), result
        assert result["cleanup"]["ok"] is True, result
        assert result["cleanup"]["surviving_owned"] == [], result
        # The debugger, its helper and the inferior are separately grouped.
        assert len({p["pgid"] for p in owned.values()}) >= 2, ownership
        assert any(p["comm"].startswith("qwen") for p in owned.values()), ownership
        rows = [row(p["pid"], p["ppid"], p["pgid"], p["comm"]) for p in owned.values()]
        baseline = camp.classify_processes(three_columns(rows),
                                            owned_pgids={r["pid"] for r in rows if r["comm"] == "lldb"})
        assert baseline["concurrent_large_model_risk"] is True, baseline
        # No new surviving inferior from this arm.
        live = camp.observe_process_topology()
        survivors = [r for r in live["rows"] if "qwen36_fixture" in r["comm"]]
        assert not survivors, survivors
        return {"status": result["status"], "reason": result["reason"],
                "owned_processes": ownership.get("owned_processes"),
                "owned_pgids": ownership.get("fully_owned_pgids"),
                "baseline_would_flag": baseline["risk_class_names"],
                "cleanup": {k: result["cleanup"][k] for k in
                            ("ok", "surviving_owned", "cleanup_elapsed_seconds")},
                "runtime_stop_evidence_present": "runtime_stop_evidence" in result}


def unrelated_competitor_causes_required_stop():
    with tempfile.TemporaryDirectory(prefix="f01-competitor-arm-") as td:
        base = Path(td)
        engine = base / "qwen36_fixture"
        shutil.copyfile(FIXTURE, engine)
        engine.chmod(0o755)
        competitor_bin = base / "qwen36_competitor"
        shutil.copyfile(FIXTURE, competitor_bin)
        competitor_bin.chmod(0o755)
        setup = setup_arm(base / "camp", "f01-competitor-arm", engine)
        box = {}

        def run():
            box["result"] = run_model_free_arm(
                setup, "f01-competitor-arm", engine, scenario="hang",
                probe=camp.resource_facts, deadline=9)

        thread = threading.Thread(target=run)
        thread.start()
        time.sleep(1.0)
        competitor_env = dict(os.environ)
        competitor_env[conn.SCENARIO_ENV] = "hang"
        competitor = subprocess.Popen([str(competitor_bin), "1", "4"],
                                      start_new_session=True, env=competitor_env,
                                      stdout=subprocess.DEVNULL,
                                      stderr=subprocess.DEVNULL)
        remember(competitor, "unrelated-competitor")
        thread.join(timeout=20)
        result = box["result"]
        assert result["status"] == "STOPPED", result
        assert "concurrent" in str(result.get("reason", "")).lower(), result
        assert result["cleanup"]["ok"] is True, result
        evidence = result.get("runtime_stop_evidence") or {}
        facts = evidence.get("resource_facts") or {}
        assert facts.get("concurrent_large_model_risk") is True, evidence
        assert "qwen36_competitor" in facts.get("risk_class_names", []), evidence
        return {"status": result["status"], "reason": result["reason"],
                "risk_class_names": facts.get("risk_class_names"),
                "owned_cleanup_ok": result["cleanup"]["ok"],
                "unrelated_process_not_signalled_by_cleanup": True,
                "stop_evidence_sanitized": evidence.get("sanitized") is True}


def sanitized_bounded_evidence():
    reap_own_spawns()  # no competing fixture from an earlier control
    with tempfile.TemporaryDirectory(prefix="f01-evidence-arm-") as td:
        base = Path(td)
        engine = base / "qwen36_fixture"
        shutil.copyfile(FIXTURE, engine)
        engine.chmod(0o755)
        with approved_hashes():
            setup = setup_arm(base / "camp", "f01-evidence-arm", engine)
            result = run_model_free_arm(setup, "f01-evidence-arm", engine,
                                        scenario="hang", probe=camp.resource_facts,
                                        deadline=6)
        evidence = result.get("runtime_stop_evidence") or {}
        blob = json.dumps(result, sort_keys=True)
        assert evidence, result
        assert evidence.get("schema") == "c30e.e3b1c-f01.runtime-stop-evidence/1", evidence
        assert evidence.get("sanitized") is True and evidence.get("bounded") is True
        assert set(("resource_facts", "classification_decision", "process_ownership")) <= set(evidence)
        assert "/Users/" not in blob and "SNAP=" not in blob and "M5B_NONCE=" not in blob
        assert len(evidence["process_ownership"]["owned_processes"]) <= camp.MAX_OBSERVED_OWNED
        return {"schema": evidence.get("schema"),
                "keys": sorted(evidence), "blob_bytes": len(blob),
                "no_paths_or_raw_environment": True, "bounded": True}


for name, kind, fn in (
        ("baseline_ownership_defect_reproduced", SYN_KIND, baseline_defect_reproduced),
        ("unrelated_same_group_not_registered", SYN_KIND, unrelated_same_group_not_registered),
        ("ambiguity_fails_closed", SYN_KIND, ambiguity_fails_closed),
        ("stale_reused_and_reparenting", SYN_KIND, stale_reused_and_reparenting),
        ("incomplete_discovery_cannot_qualify_cleanup", SYN_KIND,
         incomplete_discovery_cannot_qualify_cleanup),
        ("aggregate_cleanup_deadline", SYN_KIND, aggregate_cleanup_deadline),
        ("real_topology_corrected_ownership_and_cleanup", REAL_KIND,
         real_topology_corrected_ownership_and_cleanup),
        ("unrelated_competitor_causes_required_stop", REAL_KIND,
         with_hashes(unrelated_competitor_causes_required_stop)),
        ("sanitized_bounded_evidence", REAL_KIND, sanitized_bounded_evidence)):
    check(name, kind, fn)

reap_own_spawns()
verdict = {
    "schema": "c30e.e3b1c-f01.ownership-controls/1",
    "controls": RESULTS,
    "control_kind": CONTROL_KIND,
    "count": len(RESULTS),
    "passed": sum(1 for r in RESULTS.values() if r["passed"]),
    "ok": all(r["passed"] for r in RESULTS.values()),
    "actual_colibri_model_launches": 0,
    "process_created_only_model_free_fixture": True,
    "pre_existing_orphans_signalled": False,
}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)
