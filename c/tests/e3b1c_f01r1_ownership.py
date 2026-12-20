#!/usr/bin/env python3
"""C30E E3B1C-F01R1 - ownership authority and cleanup closure controls.

Model-free. Real controls use the recorder-linked LLDB fixture with the actual
live resource probe. Simulated controls use mocked process observations, mocked
signal operations and a simulated clock: no real signal is ever sent to an
invented PID or PGID. No Colibri model is launched and no campaign is changed.
"""
from __future__ import annotations

import contextlib
import json
import os
import shutil
import signal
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
KIND = {}
HEALTHY = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 100,
           "disk_free_gib": 20, "concurrent_large_model_risk": False,
           "process_discovery_status": "ok"}
REAL = "real-host-topology-and-live-resource-probe"
SYN = "deterministic-synthetic-observation-mocked-signals"


def check(name, kind, fn):
    KIND[name] = kind
    try:
        RESULTS[name] = {"passed": True, "detail": fn()}
    except Exception as exc:  # noqa: BLE001 - the control reports failure
        import traceback
        RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}",
                         "traceback": traceback.format_exc()}


def row(pid, ppid, pgid, comm, start="Sun Dec 20 10:00:00 2026", stat="S"):
    return {"pid": pid, "ppid": ppid, "pgid": pgid, "start": start,
            "stat": stat, "comm": comm}


def obs(rows, status="ok"):
    return {"status": status, "rows": rows}


def three_columns(rows):
    return [f"{r['pid']} {r['pgid']} {r['comm']}" for r in rows]


def adopt(tracker, pid=7000, supervisor=900):
    assert tracker.adopt_creation_root(obs([row(pid, supervisor, pid, "lldb")])), "adoption failed"


class Proc:
    """Fake process: no real signal is sent to it."""
    def __init__(self, pid, returncode=None):
        self.pid = int(pid)
        self.returncode = returncode

    def poll(self):
        return self.returncode

    def wait(self, timeout=None):
        return self.returncode


@contextlib.contextmanager
def mocked(signal_ops=True, **patches):
    saved = {k: getattr(camp, k) for k in patches}
    for k, v in patches.items():
        setattr(camp, k, v)
    calls = {"kill": [], "killpg": []}
    if signal_ops:
        real_kill, real_killpg = os.kill, os.killpg

        def kill(pid, sig):
            calls["kill"].append((int(pid), int(sig)))

        def killpg(pgid, sig):
            calls["killpg"].append((int(pgid), int(sig)))

        os.kill, os.killpg = kill, killpg
    try:
        yield calls
    finally:
        for k, v in saved.items():
            setattr(camp, k, v)
        if signal_ops:
            os.kill, os.killpg = real_kill, real_killpg


@contextlib.contextmanager
def approved_hashes():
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


_BUILD = tempfile.mkdtemp(prefix="f01r1-fixture-")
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
    live = camp.observe_process_topology()
    identity = next((r for r in live["rows"] if r["pid"] == proc.pid), None)
    OWN_SPAWNS[proc.pid] = {**(identity or {}), "label": label}


def reap_own_spawns():
    live = camp.observe_process_topology()
    by_pid = {r["pid"]: r for r in live["rows"]}
    for pid, identity in list(OWN_SPAWNS.items()):
        current = by_pid.get(pid)
        if current is None:
            continue
        if identity.get("start") and current["start"] != identity["start"]:
            continue
        try:
            os.kill(pid, signal.SIGKILL)
        except (ProcessLookupError, PermissionError, OSError):
            pass
    OWN_SPAWNS.clear()


def setup_arm(base, campaign_id, engine):
    base.mkdir(parents=True, exist_ok=True)
    key = base / "campaign.key"
    key.write_text("f01r1-key")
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
    return {"base": base, "key": key, "campaign_id": campaign_id,
            "authorization": base / "ledger.authorization.json"}


def run_arm(setup, engine, *, scenario, deadline):
    return conn.execute_debugger_bound_observation(
        authorization_path=setup["authorization"], key_path=setup["key"],
        campaign_id=setup["campaign_id"], arm_id="cpu-on",
        campaign_root=setup["base"] / "campaign",
        attempt_root=setup["base"] / "attempt", engine_executable=engine,
        model_gguf=setup["base"] / "m.gguf",
        tokenizer=setup["base"] / "tokenizer.json", scenario=scenario,
        resource_probe=camp.resource_facts, deadline_seconds=deadline)


# ---------------------------------------------------------------------------
# Simulated counterexamples and their corrections
# ---------------------------------------------------------------------------

def baseline_ownership_defect_reproduced():
    rows = [row(1000, 900, 1000, "lldb"), row(1001, 1000, 1001, "qwen36_fixture"),
            row(1002, 1000, 1002, "debugserver")]
    baseline = camp.classify_processes(three_columns(rows), owned_pgids={1000})
    tracker = camp.OwnedProcessTopology(1000, supervisor_pid=900)
    adopt(tracker, 1000, 900)
    snap = tracker.observe(obs(rows))
    corrected = camp.classify_processes(three_columns(rows),
                                        owned_pids=snap["owned_pids"],
                                        owned_pgids=set(snap["fully_owned_pgids"]))
    assert baseline["concurrent_large_model_risk"] is True, baseline
    assert corrected["concurrent_large_model_risk"] is False, corrected
    assert set(snap["owned_pids"]) == {1000, 1001, 1002}, snap
    return {"baseline_false_competition": True, "corrected_owned": snap["owned_pids"]}


def f01_mixed_group_never_signalled():
    """F01 residual: no killpg, and an unrelated same-group PID is never a target."""
    tracker = camp.OwnedProcessTopology(8000, supervisor_pid=900)
    adopt(tracker, 8000, 900)
    rows = [row(8000, 900, 8000, "lldb"),
            row(8001, 8000, 8001, "debugserver"),
            row(8002, 900, 8000, "qwen36_unrelated")]  # same PGID, not a descendant
    tracker.observe(obs(rows))
    with mocked(observe_process_topology=lambda *a, **k: obs(rows)) as calls:
        result = camp.stop_owned_topology(
            Proc(8000), tracker, immediate=True,
            graceful_seconds=0.02, forced_cleanup_seconds=0.02)
    assert calls["killpg"] == [], calls
    targets = {pid for pid, _ in calls["kill"]}
    assert 8002 not in targets, calls
    assert 8000 in targets and 8001 in targets, calls
    return {"group_signals": calls["killpg"], "signalled_pids": sorted(targets),
            "cleanup_ok": result["ok"]}


def f02_late_descendant_accounted():
    """F02 residual: a descendant created after the last runtime observation."""
    tracker = camp.OwnedProcessTopology(8100, supervisor_pid=900)
    adopt(tracker, 8100, 900)
    early = [row(8100, 900, 8100, "lldb"), row(8101, 8100, 8101, "debugserver")]
    tracker.observe(obs(early))
    late = early + [row(8102, 8101, 8102, "qwen36_late_child")]
    seen = {"n": 0}

    def topology(*a, **k):
        seen["n"] += 1
        return obs(late)

    with mocked(observe_process_topology=topology) as calls:
        result = camp.stop_owned_topology(
            Proc(8100), tracker, immediate=True,
            graceful_seconds=0.2, forced_cleanup_seconds=0.2)
    signalled = {pid for pid, _ in calls["kill"]}
    assert 8102 in signalled, calls
    assert result["ok"] is False, result  # simulated process never died -> unqualified
    assert 8102 in (result["surviving_owned"] or []), result
    final = result["owned_topology"]
    assert 8102 in final["owned_pids"], final
    return {"late_child_signalled": True, "observations": seen["n"],
            "surviving_owned": result["surviving_owned"], "ok": result["ok"]}


def f03_unknown_ownership_fails_closed():
    """F03 residual: unknown ownership must never report success."""
    tracker = camp.OwnedProcessTopology(8200, supervisor_pid=900)  # never adopted
    tracker.observe(obs([], status="failed"))
    probes = {"n": 0}

    def topology(*a, **k):
        probes["n"] += 1
        return obs([], status="ok")

    with mocked(observe_process_topology=topology) as calls:
        result = camp.stop_owned_topology(
            Proc(8200), tracker, immediate=True,
            graceful_seconds=0.02, forced_cleanup_seconds=0.02)
    assert result["ok"] is False and result["surviving_owned"] is None, result
    assert "cannot qualify" in result["reason"], result
    assert calls["kill"] == [] and calls["killpg"] == [], calls
    return {"ok": result["ok"], "reason": result["reason"], "signals": calls}


def f04_root_identity_reuse_rejected():
    """F04 residual: a changed start marker must never re-enrol the root."""
    tracker = camp.OwnedProcessTopology(8300, supervisor_pid=900)
    adopt(tracker, 8300, 900)
    changed = [row(8300, 900, 8300, "lldb", start="Sun Dec 20 10:00:01 2026")]
    first = tracker.observe(obs(changed))
    assert first["root_identity_dropped"] is True and first["ambiguous"] is True, first
    assert 8300 not in first["owned_pids"], first
    # Even the original start marker cannot restore authority.
    restore = tracker.observe(obs([row(8300, 900, 8300, "lldb")]))
    assert restore["creation_root_adopted"] is False, restore
    assert not tracker.authoritative()
    return {"root_dropped": True, "ambiguous": True,
            "identity_precision": first["identity_precision"]}


def f05_slow_probe_bound_enforced():
    """F05 residual: every probe must respect the aggregate absolute deadline."""
    tracker = camp.OwnedProcessTopology(8400, supervisor_pid=900)
    adopt(tracker, 8400, 900)
    rows = [row(8400, 900, 8400, "lldb")]
    tracker.observe(obs(rows))
    extra = {"v": 0.0}
    real_clock = camp.time.monotonic
    camp.time.monotonic = lambda: real_clock() + extra["v"]

    def slow(*a, **k):
        extra["v"] += 5.0
        return obs(rows)

    with mocked(observe_process_topology=slow):
        result = camp.stop_owned_topology(
            Proc(8400), tracker, immediate=True,
            graceful_seconds=0.2, forced_cleanup_seconds=0.2)
    camp.time.monotonic = real_clock
    assert result["cleanup_elapsed_seconds"] > 0.4, result
    assert result["bounded"] is False and result["ok"] is False, result
    assert "bound exceeded" in result["reason"], result
    return {"cleanup_elapsed_seconds": round(result["cleanup_elapsed_seconds"], 3),
            "budget_seconds": 0.4, "bounded": result["bounded"], "ok": result["ok"]}


def abandoned_probe_worker_cannot_mutate():
    tracker = camp.OwnedProcessTopology(8500, supervisor_pid=900)
    adopt(tracker, 8500, 900)
    before = tracker.snapshot()["owned_pids"]
    tracker.freeze()
    tracker.observe(obs([row(8500, 900, 8500, "lldb"),
                         row(8501, 8500, 8501, "qwen36_late")]))
    after = tracker.snapshot()
    assert before == after["owned_pids"], after
    assert after["ignored_observations_while_frozen"] >= 1, after
    return {"before": before, "after": after["owned_pids"],
            "ignored": after["ignored_observations_while_frozen"]}


def early_root_exit_descendants_accounted():
    tracker = camp.OwnedProcessTopology(8600, supervisor_pid=900)
    adopt(tracker, 8600, 900)
    rows = [row(8600, 900, 8600, "lldb"), row(8601, 8600, 8601, "qwen36_inferior")]
    tracker.observe(obs(rows))
    with mocked(observe_process_topology=lambda *a, **k: obs(rows)) as calls:
        result = camp.stop_owned_topology(
            Proc(8600, returncode=0), tracker, immediate=True,
            graceful_seconds=0.02, forced_cleanup_seconds=0.02)
    assert 8601 in {pid for pid, _ in calls["kill"]}, calls
    return {"root_already_exited": True,
            "descendant_signalled": True, "ok": result["ok"]}


def stale_zombie_not_a_survivor():
    tracker = camp.OwnedProcessTopology(8700, supervisor_pid=900)
    adopt(tracker, 8700, 900)
    live = [row(8700, 900, 8700, "lldb"), row(8701, 8700, 8701, "qwen36_inferior")]
    zombie = [row(8700, 900, 8700, "lldb", stat="Z"),
              row(8701, 8700, 8701, "<defunct>", stat="Z")]
    tracker.observe(obs(live))
    with mocked(observe_process_topology=lambda *a, **k: obs(zombie)):
        result = camp.stop_owned_topology(
            Proc(8700), tracker, immediate=True,
            graceful_seconds=0.02, forced_cleanup_seconds=0.02)
    assert result["surviving_owned"] == [], result
    return {"zombie_survivors": result["surviving_owned"], "ok": result["ok"]}


def previous_controls():
    """Retained F01 model-free controls (updated for the tighter authority API)."""
    rows = [row(2000, 900, 2000, "lldb"),
            row(2001, 900, 2000, "qwen36_fixture")]
    tracker = camp.OwnedProcessTopology(2000, supervisor_pid=900)
    adopt(tracker, 2000, 900)
    snap = tracker.observe(obs(rows))
    assert 2001 not in snap["owned_pids"]
    assert 2000 not in snap["fully_owned_pgids"]
    decision = camp.classify_processes(three_columns(rows),
                                       owned_pids=snap["owned_pids"],
                                       owned_pgids=set(snap["fully_owned_pgids"]))
    assert decision["concurrent_large_model_risk"] is True, decision

    duplicate = camp.OwnedProcessTopology(3000, supervisor_pid=900)
    dup_snap = duplicate.observe(obs([row(3000, 900, 3000, "lldb"),
                                      row(3000, 900, 3000, "lldb")]))
    assert dup_snap["ambiguous"] is True
    malformed = camp.OwnedProcessTopology(3001, supervisor_pid=900)
    assert malformed.observe(obs([], "malformed"))["ambiguous"] is True
    real = camp.observe_process_topology
    camp.observe_process_topology = lambda *a, **k: obs(
        [row(3000, 900, 3000, "lldb"), row(3000, 900, 3000, "lldb")])
    try:
        facts = camp.resource_facts_with_ownership(duplicate)
    finally:
        camp.observe_process_topology = real
    assert facts["concurrent_large_model_risk"] is None, facts
    assert camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, "runtime")["ok"] is False

    reparent = camp.OwnedProcessTopology(4000, supervisor_pid=900)
    adopt(reparent, 4000, 900)
    reparent.observe(obs([row(4000, 900, 4000, "lldb"),
                          row(4001, 4000, 4001, "qwen36_child")]))
    snap2 = reparent.observe(obs([row(4000, 900, 4000, "lldb"),
                                  row(4001, 1, 4001, "qwen36_child")]))
    assert 4001 in snap2["owned_pids"], snap2
    return {"unverified_group_not_registered": True, "ambiguity_blocks": True,
            "reparenting_retained": True}


# ---------------------------------------------------------------------------
# Real host topology controls
# ---------------------------------------------------------------------------

def real_topology_corrected_ownership_and_cleanup():
    reap_own_spawns()
    with tempfile.TemporaryDirectory(prefix="f01r1-owned-") as td:
        base = Path(td)
        engine = base / "qwen36_fixture"
        shutil.copyfile(FIXTURE, engine)
        engine.chmod(0o755)
        with approved_hashes():
            setup = setup_arm(base / "camp", "f01r1-owned", engine)
            result = run_arm(setup, engine, scenario="hang", deadline=7)
        ownership = result.get("process_ownership") or {}
        owned = ownership.get("owned_processes", [])
        assert result["process_created"] is True, result
        assert "concurrent" not in str(result.get("reason", "")).lower(), result
        assert result["cleanup"]["ok"] is True, result
        assert result["cleanup"]["surviving_owned"] == [], result
        assert len({p["pgid"] for p in owned}) >= 2, ownership
        assert any(p["comm"].startswith("qwen") for p in owned), ownership
        live = camp.observe_process_topology()
        survivors = [r for r in live["rows"] if "qwen36_fixture" in r["comm"]
                     and camp._alive_process_row(r)]
        assert not survivors, survivors
        evidence = result.get("runtime_stop_evidence") or {}
        assert evidence.get("bounded") is True and evidence.get("sanitized") is True, evidence
        assert evidence.get("byte_length", 1) <= evidence.get("byte_limit", 0), evidence
        return {"status": result["status"], "owned_processes": owned,
                "cleanup": {k: result["cleanup"][k] for k in
                            ("ok", "surviving_owned", "cleanup_elapsed_seconds")},
                "evidence_bytes": evidence.get("byte_length")}


def unrelated_competitor_survives_then_teardown():
    reap_own_spawns()
    with tempfile.TemporaryDirectory(prefix="f01r1-competitor-") as td:
        base = Path(td)
        engine = base / "qwen36_fixture"
        competitor_bin = base / "qwen36_competitor"
        for target in (engine, competitor_bin):
            shutil.copyfile(FIXTURE, target)
            target.chmod(0o755)
        with approved_hashes():
            setup = setup_arm(base / "camp", "f01r1-competitor", engine)
        box = {}

        def run():
            with approved_hashes():
                box["result"] = run_arm(setup, engine, scenario="hang", deadline=9)

        thread = threading.Thread(target=run)
        thread.start()
        time.sleep(1.0)
        env = dict(os.environ)
        env[conn.SCENARIO_ENV] = "hang"
        competitor = subprocess.Popen([str(competitor_bin), "1", "4"],
                                      start_new_session=True, env=env,
                                      stdout=subprocess.DEVNULL,
                                      stderr=subprocess.DEVNULL)
        remember(competitor, "unrelated-competitor")
        thread.join(timeout=40)
        assert "result" in box, "arm did not finish"
        result = box["result"]
        assert result["status"] == "STOPPED", result
        assert "concurrent" in str(result.get("reason", "")).lower(), result
        facts = (result.get("runtime_stop_evidence") or {}).get("resource_facts") or {}
        assert facts.get("concurrent_large_model_risk") is True, facts
        assert "qwen36_competitor" in facts.get("risk_class_names", []), facts
        live = camp.observe_process_topology()
        alive = next((r for r in live["rows"] if r["pid"] == competitor.pid
                      and camp._alive_process_row(r)), None)
        assert alive is not None, "unrelated competitor was killed by cleanup"
        return {"status": result["status"], "reason": result["reason"],
                "risk_names": facts["risk_class_names"],
                "competitor_alive_before_teardown": True,
                "owned_cleanup_ok": result["cleanup"]["ok"]}


for name, kind, fn in (
        ("baseline_ownership_defect_reproduced", SYN, baseline_ownership_defect_reproduced),
        ("f01_mixed_group_never_signalled", SYN, f01_mixed_group_never_signalled),
        ("f02_late_descendant_accounted", SYN, f02_late_descendant_accounted),
        ("f03_unknown_ownership_fails_closed", SYN, f03_unknown_ownership_fails_closed),
        ("f04_root_identity_reuse_rejected", SYN, f04_root_identity_reuse_rejected),
        ("f05_slow_probe_bound_enforced", SYN, f05_slow_probe_bound_enforced),
        ("abandoned_probe_worker_cannot_mutate", SYN, abandoned_probe_worker_cannot_mutate),
        ("early_root_exit_descendants_accounted", SYN, early_root_exit_descendants_accounted),
        ("stale_zombie_not_a_survivor", SYN, stale_zombie_not_a_survivor),
        ("retained_f01_controls", SYN, previous_controls),
        ("real_topology_corrected_ownership_and_cleanup", REAL,
         real_topology_corrected_ownership_and_cleanup),
        ("unrelated_competitor_survives_then_teardown", REAL,
         unrelated_competitor_survives_then_teardown)):
    check(name, kind, fn)

reap_own_spawns()
verdict = {"schema": "c30e.e3b1c-f01r1.ownership-controls/1",
           "controls": RESULTS, "control_kind": KIND, "count": len(RESULTS),
           "passed": sum(1 for r in RESULTS.values() if r["passed"]),
           "ok": all(r["passed"] for r in RESULTS.values()),
           "actual_colibri_model_launches": 0,
           "real_signals_to_simulated_identities": False}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)
