#!/usr/bin/env python3
"""F01R2 deterministic invariant controls; NOT OS lifecycle qualification.

Continues the recovered qualification module. Signals and Popen are mocked for
invented identities. Workflow controls reuse SYNTHETIC_ONLY provisioning and
model/tokenizer hash stand-ins from accepted F01R1 controls; admission, command
binding, reservation, persistence and finalization are the production functions.
No real process is launched. No existing campaign is opened.
"""
from __future__ import annotations

import contextlib
import json
import os
from pathlib import Path
import signal
import sys
import tempfile
import time
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp

S1 = "Sun Dec 20 10:00:00 2026"
S2 = "Sun Dec 20 10:00:01 2026"
HEALTHY = {"readings_valid": True, "memory_free_percent": 90, "swap_used_mib": 1,
           "disk_free_gib": 50, "concurrent_large_model_risk": False,
           "process_discovery_status": "ok", "risk_class_names": []}
RESULTS = {}


def row(pid, ppid=900, pgid=None, comm="lldb", start=S1, stat="S"):
    return dict(pid=pid, ppid=ppid, pgid=pid if pgid is None else pgid,
                comm=comm, start=start, stat=stat)


def obs(rows, status="ok"):
    return dict(rows=rows, status=status)


class Clock:
    time_ns = staticmethod(time.time_ns)

    def __init__(self):
        self.t = 100.0

    def monotonic(self):
        return self.t

    def sleep(self, seconds):
        self.t += max(0, seconds)


class Proc:
    def __init__(self, pid, clock=None):
        self.pid, self.returncode, self.clock = pid, None, clock

    def poll(self):
        return self.returncode

    def wait(self, timeout=None):
        if self.clock:
            self.clock.sleep(timeout or 0)
        return self.returncode


def adopt(pid=8000):
    tracker = camp.OwnedProcessTopology(pid, supervisor_pid=900)
    assert tracker.adopt_creation_root(obs([row(pid)]))
    return tracker


def run_cleanup(tracker, sequence, budget=0.4, probe=None):
    clock, kills, groups, timeouts = Clock(), [], [], []
    index = 0

    def topology(*, timeout):
        nonlocal index
        assert 0 < timeout <= budget + 1e-9, timeout
        timeouts.append(timeout)
        if probe:
            return probe(clock, timeout)
        value = sequence[min(index, len(sequence) - 1)]
        index += 1
        return value

    with (patch.object(camp, "time", clock),
          patch.object(camp, "observe_process_topology", topology),
          patch.object(os, "kill", lambda pid, sig: kills.append((pid, int(sig)))),
          patch.object(os, "killpg", lambda pid, sig: groups.append((pid, int(sig))))):
        result = camp.stop_owned_topology(
            Proc(tracker.root_pid, clock), tracker, immediate=True,
            graceful_seconds=budget / 2, forced_cleanup_seconds=budget / 2)
    assert not groups, groups
    return result, kills, timeouts


def a_root_identity_change_refuses_cleanup():
    tracker = adopt()
    tracker.observe(obs([row(8000), row(8001, 8000, comm="qwen36_inferior")]))
    result, kills, _ = run_cleanup(tracker, [obs([row(8000, start=S2)])])
    assert not result["ok"] and result["surviving_owned"] is None, result
    assert result["authority_lost"] and not kills, result
    return {"ok": result["ok"], "surviving_owned": None, "signals": kills}


def b_contradictory_observations_never_signaled():
    tracker = adopt()
    result, kills, _ = run_cleanup(tracker, [obs([row(8000), row(8000, start=S2)])])
    assert not result["ok"] and result["surviving_owned"] is None, result
    assert result["authority_lost"] and not kills, result
    return {"ok": False, "signals": kills}


def c_discovery_gap_blocks_qualification():
    tracker = adopt()
    result, kills, _ = run_cleanup(
        tracker, [obs([], "failed"), obs([row(8000)]), obs([])])
    assert not result["ok"] and result["unresolved_observation_gap"], result
    assert result["surviving_owned"] is None and not kills, result
    # The same gap must also prohibit classification exemptions and re-adoption.
    tracker = adopt()
    tracker.observe(obs([], "failed"))
    snap = tracker.observe(obs([row(8000)]))
    assert not snap["authority_ok"] and tracker.verified_targets([row(8000)]) is None
    assert not tracker.adopt_creation_root(obs([row(8000)]))
    return {"ok": False, "gap_sticky": True, "signals_after_gap": kills}


def d_stale_parent_never_enrols_impostor():
    tracker = adopt()
    tracker.observe(obs([row(8000), row(8001, 8000, comm="qwen36_inferior")]))
    stale = [row(8001, 1, comm="qwen36_inferior"), row(8099, 8000)]
    result, kills, _ = run_cleanup(tracker, [obs(stale)])
    assert 8099 not in result["owned_topology"]["owned_pids"], result
    assert 8099 not in {pid for pid, sig in kills}, kills
    assert 8001 in result["owned_topology"]["owned_pids"]
    return {"impostor_enrolled": False, "impostor_signalled": False}


def e_normal_ownership_qualifies():
    result, kills, _ = run_cleanup(adopt(), [obs([row(8000)]), obs([])])
    assert result["ok"] and result["surviving_owned"] == [], result
    return {"ok": True, "surviving_owned": [], "signals": kills}


def f_reparenting_and_late_descendant_retained():
    tracker = adopt()
    # Establish the descendant BEFORE simulating its reparenting.
    tracker.observe(obs([row(8000), row(8001, 8000)]))
    late = [row(8000), row(8001, 1), row(8002, 8001)]
    result, kills, _ = run_cleanup(tracker, [obs(late)])
    assert {8001, 8002} <= set(result["owned_topology"]["owned_pids"]), result
    assert {8001, 8002} <= {pid for pid, sig in kills}, kills
    assert not result["ok"], result  # mocked survivors do not disappear
    return {"reparented_retained": True, "late_descendant_enrolled": True,
            "signalled": sorted({pid for pid, sig in kills})}


def g_exhausted_deadline_measured():
    def slow(clock, timeout):
        clock.sleep(5)
        return obs([row(8000)])
    result, kills, timeouts = run_cleanup(adopt(), [], probe=slow)
    assert not result["bounded"] and not result["ok"], result
    assert len(timeouts) == 1 and not kills, (timeouts, kills)
    result0, kills0, probes0 = run_cleanup(adopt(), [], budget=0)
    assert not result0["ok"] and not probes0 and not kills0, result0
    return {"overrun_measured": True, "probes_after_expiry": 0,
            "zero_budget_probes": len(probes0)}


def workflow(mode):
    """One real disposable synthetic ledger and mocked process lifecycle."""
    clock, counts = Clock(), {"cleanup": 0, "finalize": 0, "registered": False}
    signals, topology_timeouts = [], []
    before = set(camp.OWNED_PROCESS_GROUPS)
    revision = camp.actual_implementation_revision()
    with tempfile.TemporaryDirectory(prefix="f01r2-workflow-") as td:
        root = Path(td)
        engine = root / "synthetic-engine"
        engine.write_text("#!/bin/sh\nexit 0\n")
        engine.chmod(0o755)
        key = root / "campaign.key"
        key.write_text("disposable-synthetic-only-fixture")
        model, tokenizer = root / "m.gguf", root / "tokenizer.json"
        model.write_text("stand-in")
        tokenizer.write_text("stand-in")
        ledger = root / "ledger.json"
        command = ["/bin/sleep", "1"]
        camp.provision_campaign(
            ledger_path=ledger, lock_path=root / "lock", campaign_id="f01r2-fixture",
            key_path=key, implementation_revision=revision,
            synthetic_child_path=command[0], synthetic_child_command=command,
            engine_executable_path=engine)
        real_sha, real_finalize = camp.sha256_file, camp.finalize_attempt
        real_stop = camp.stop_owned_topology

        def hashes(path):
            # Accepted F01R1 stand-in pattern; executable and invocation hashes
            # remain real. Production defaults and guards are not modified.
            if Path(path) == model:
                return camp.APPROVED_MODEL_SHA256
            if Path(path) == tokenizer:
                return camp.APPROVED_TOKENIZER_SHA256
            return real_sha(path)

        def popen(*args, **kwargs):
            assert list(args[0]) == command and kwargs["start_new_session"]
            clock.sleep(0.1)
            return Proc(42424, clock)

        def topology(*, timeout):
            topology_timeouts.append(timeout)
            if mode == "adoption":
                assert counts.get("adoption") is None, "post-expiry topology probe"
                counts["adoption"] = True
                assert 0 < timeout <= 0.15
                clock.sleep(timeout)
            return obs([row(42424, os.getpid())])

        def numeric():
            if mode in ("execution", "snapshot"):
                raise RuntimeError("controlled execution failure")
            return dict(HEALTHY)

        def stop(proc, tracker, **kwargs):
            counts["cleanup"] += 1
            counts["registered"] = proc.pid in camp.OWNED_PROCESS_GROUPS
            if mode == "cleanup":
                raise RuntimeError("controlled cleanup failure")
            if mode == "unknown-survivors":
                return {"ok": True, "bounded": True, "surviving_owned": None}
            if mode == "adoption":
                return real_stop(proc, tracker, **kwargs)
            tracker.freeze()
            snapshot = tracker.clone().observe(obs([]))
            return {"ok": True, "bounded": True, "surviving_owned": [],
                    "owned_topology": snapshot}

        def finalize(*args, **kwargs):
            counts["finalize"] += 1
            counts["evidence"] = args[3]
            if mode == "finalization":
                raise OSError("controlled finalization failure")
            return real_finalize(*args, **kwargs)

        def broken(*args, **kwargs):
            raise RuntimeError("controlled evidence failure")

        with contextlib.ExitStack() as stack:
            for obj, name, value in (
                    (camp, "sha256_file", hashes),
                    (camp, "actual_implementation_revision", lambda: revision),
                    (camp, "time", clock),
                    (camp, "_resource_numeric_facts", numeric),
                    (camp, "observe_process_topology", topology),
                    (camp.subprocess, "Popen", popen),
                    (camp, "stop_owned_topology", stop),
                    (camp, "finalize_attempt", finalize),
                    (os, "kill", lambda *a: signals.append(a)),
                    (os, "killpg", lambda *a: signals.append(a))):
                stack.enter_context(patch.object(obj, name, value))
            if mode == "evidence":
                stack.enter_context(patch.object(camp, "sanitize_evidence", broken))
            if mode == "snapshot":
                # Raise only on the final frozen tracker, not initial adoption.
                original = camp.OwnedProcessTopology.snapshot
                def snapshot(tracker, *a, **k):
                    if tracker._frozen:
                        return broken()
                    return original(tracker, *a, **k)
                stack.enter_context(patch.object(camp.OwnedProcessTopology, "snapshot", snapshot))
            result = camp.execute_synthetic_arm(
                authorization_path=root / "ledger.authorization.json", key_path=key,
                arm_id="cpu-on", command=command, campaign_id="f01r2-fixture",
                implementation_revision=revision, engine_executable=engine,
                model_gguf=model, tokenizer=tokenizer,
                resource_probe=lambda: dict(HEALTHY),
                runtime_probe=camp.resource_facts, deadline_seconds=0.15,
                graceful_seconds=0.1, forced_cleanup_seconds=0.1)
        state = camp.load_ledger(ledger)
    assert result["process_created"] is True, result
    assert counts["cleanup"] == 1 and counts["registered"], counts
    assert camp.OWNED_PROCESS_GROUPS == before, camp.OWNED_PROCESS_GROUPS
    assert counts["finalize"] == 1, counts
    assert len(state["attempts"]) == 1, state
    assert result["elapsed_seconds"] >= 0.1 - 1e-9, result
    return result, state, counts, topology_timeouts


def h_exceptional_execution_finalizes_and_deregisters():
    reports = {}
    for mode in ("execution", "cleanup"):
        result, state, counts, _ = workflow(mode)
        assert result["status"] == "FAILED", result
        assert state["attempts"][0]["status"] == "FAILED", state
        if mode == "cleanup":
            assert not result["cleanup_verified"] and result["cleanup"]["ok"] is False
            assert result["cleanup"]["surviving_owned"] is None
        reports[mode] = {"finalizations": counts["finalize"], "cleanup_calls": counts["cleanup"],
                         "cleanup_verified": result["cleanup_verified"],
                         "registration_removed": True}
    return reports


def i_deadline_anchors_at_creation():
    result, state, counts, _ = workflow("deadline")
    assert result["status"] == "TIMEOUT" and result["elapsed_seconds"] <= 0.151, result
    assert state["campaign_stop"] and state["attempts"][0]["status"] == "TIMEOUT"
    return {"status": result["status"], "elapsed": result["elapsed_seconds"],
            "process_created": True, "finalizations": counts["finalize"]}


def j_evidence_failure_still_finalizes():
    reports = {}
    for mode in ("evidence", "snapshot"):
        result, state, counts, _ = workflow(mode)
        assert counts["evidence"].get("evidence_error"), counts
        assert result["status"] == "FAILED" and not result["publication"]["allowed"], result
        assert state["attempts"][0]["status"] == "FAILED", state
        reports[mode] = {"finalized": True, "registration_removed": True,
                         "publication_allowed": False}
    return reports


def k_finalization_failure_blocks_success():
    result, state, counts, _ = workflow("finalization")
    assert result["status"] == "BLOCKED" and not result["finalization_ok"], result
    assert not result["publication"]["allowed"] and state["recovery_required"], (result, state)
    assert state["attempts"][0]["status"] == "RESERVED", state
    return {"status": "BLOCKED", "finalization_ok": False, "recovery_required": True,
            "registration_removed": True, "finalize_calls": counts["finalize"]}


def l_initial_adoption_respects_creation_deadline():
    result, state, counts, timeouts = workflow("adoption")
    assert result["elapsed_seconds"] <= 0.151 and len(timeouts) == 1, (result, timeouts)
    assert not result["cleanup_verified"] and result["cleanup"]["surviving_owned"] is None
    return {"adoption_timeouts": timeouts, "no_post_expiry_probe": True,
            "cleanup_verified": False, "finalizations": counts["finalize"]}


def m_authority_checked_between_signals():
    # The first PID request succeeds. The next per-PID reconciliation sees a
    # changed root; neither the second PID nor a later readable row may signal.
    tracker = adopt()
    live = [row(8000), row(8001, 8000)]
    tracker.observe(obs(live))
    result, kills, _ = run_cleanup(
        tracker, [obs(live), obs(live), obs([row(8000, start=S2)]), obs(live)])
    assert kills == [(8000, int(signal.SIGTERM))], kills
    assert not result["ok"] and result["surviving_owned"] is None, result
    return {"signals": kills, "authority_loss_blocked_second_signal": True}


def n_classification_uses_current_authority():
    tracker = adopt()
    tracker.observe(obs([row(8000), row(8001, 8000, comm="qwen36_owned")]))
    tracker.observe(obs([], "failed"))
    with (patch.object(camp, "_resource_numeric_facts", lambda: dict(HEALTHY)),
          patch.object(camp, "observe_process_topology", lambda **k: obs(
              [row(8000), row(8001, 8000, comm="qwen36_owned")]))):
        facts = camp.resource_facts_with_ownership(tracker)
    assert facts["concurrent_large_model_risk"] is None, facts
    assert not camp.monitor_decision(facts, phase="runtime")["ok"], facts
    return {"classification_risk": None, "runtime_admitted": False}


def o_unknown_cleanup_cannot_fabricate_success():
    result, state, counts, _ = workflow("unknown-survivors")
    assert not result["cleanup_verified"], result
    assert result["cleanup"]["ok"] is False, result
    assert result["status"] == "FAILED" and not result["publication"]["allowed"], result
    assert state["attempts"][0]["status"] == "FAILED" and state["recovery_required"]
    assert result.get("process_ownership") is None, result
    return {"cleanup_verified": False, "cleanup_snapshot_fallback": False,
            "finalizations": counts["finalize"], "cleanup_calls": counts["cleanup"]}


CONTROLS = [(name, value) for name, value in list(globals().items())
            if len(name) > 2 and name[1] == "_" and callable(value)]
if __name__ == "__main__":
    for name, fn in CONTROLS:
        if sys.argv[1:] and not any(token in name for token in sys.argv[1:]):
            continue
        try:
            RESULTS[name] = {"passed": True, "detail": fn()}
        except Exception as exc:
            RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}"}
    verdict = {"schema": "c30e.e3b1c-f01r2.ownership-invariant-controls/1",
               "controls": RESULTS, "count": len(RESULTS),
               "passed": sum(r["passed"] for r in RESULTS.values()),
               "ok": bool(RESULTS) and all(r["passed"] for r in RESULTS.values()),
               "scope": "deterministic only; OS lifecycle authority NOT qualified",
               "actual_colibri_model_launches": 0, "mocked_signal_operations": True,
               "real_signals_to_simulated_identities": False}
    print(json.dumps(verdict, indent=2, sort_keys=True))
    raise SystemExit(0 if verdict["ok"] else 1)
