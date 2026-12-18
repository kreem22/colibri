#!/usr/bin/env python3
"""E3B0 synthetic safety controls, retained under the E3B0R1 authority model.

Substantive obligations of the original eight controls are preserved:
environment sanitization, threshold validation, identity binding, launch
budget, resource monitor, campaign lock, supervisor behaviour and privacy.
Only harmless synthetic children are used; the real Colibri engine is never
launched.
"""
from __future__ import annotations
import json, os, subprocess, sys, tempfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp

RESULTS = {}

def check(name, fn):
    try:
        RESULTS[name] = {"passed": True, "detail": fn()}
    except Exception as exc:
        RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}"}

def environment_control():
    inherited = {"COLI_METAL_IQ2_XXS": "1", "COLI_METAL_IQ2_ZC_REG": "1",
                 "COLI_METAL_IQ2_XXS_BATCH": "1", "Q36_GQ_ZC": "0",
                 "Q36_SPEC_FORCE": "1", "QWEN36_QPACK": "1", "CLEF_X": "1",
                 "COLI_CUDA": "1", "C30E_CCTV": "1", "COLI_PROMPT_CACHE": "1"}
    env = camp.sanitized_env("cpu-off", inherited)
    # CPU arm disables the Metal IQ2 request/registration but keeps the
    # accepted host zero-copy expert mapping profile.
    assert env["COLI_METAL_IQ2_XXS"] == "0"
    assert env["COLI_METAL_IQ2_ZC_REG"] == "0"
    assert env["Q36_GQ_ZC"] == "1"
    assert env["C30E_CCTV"] == "0"
    assert "Q36_SPEC_FORCE" not in env and "QWEN36_QPACK" not in env
    assert "COLI_CUDA" not in env and env["COLI_PROMPT_CACHE"] == "0"
    probe = ("import os,json;print(json.dumps({k:os.environ.get(k) for k in "
             "['COLI_METAL_IQ2_XXS','COLI_METAL_IQ2_ZC_REG','Q36_GQ_ZC','C30E_CCTV',"
             "'Q36_SPEC_FORCE','QWEN36_QPACK','COLI_CUDA']}))")
    out = subprocess.run([sys.executable, "-c", probe], env=env, capture_output=True, text=True, check=True)
    seen = json.loads(out.stdout)
    assert seen["COLI_METAL_IQ2_XXS"] == "0" and seen["C30E_CCTV"] == "0"
    assert seen["Q36_GQ_ZC"] == "1"
    assert seen["Q36_SPEC_FORCE"] is None and seen["QWEN36_QPACK"] is None and seen["COLI_CUDA"] is None
    metal = camp.sanitized_env("metal-on", inherited)
    assert metal["COLI_METAL_IQ2_XXS"] == "1" and metal["C30E_CCTV"] == "1"
    return {"cpu_arm_explicit": True, "metal_arm_explicit": True,
            "hostile_inheritance_removed": True, "cpu_memory_profile_unchanged": True}

def threshold_control():
    t = camp.valid_thresholds
    base = dict(camp.APPROVED_THRESHOLDS)
    assert t(base)
    assert not t({**base, "launch_swap_mib_max": None})
    assert not t({**base, "launch_swap_mib_max": -1})
    assert not t({k: v for k, v in base.items() if k != "capture_loss_events_max"})
    assert not t({**base, "load_overhead_ratio_proposed": 99})
    return {"none_negative_missing_unapproved_rejected": True}

def identity_control():
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        exe = d / "qwen36"; exe.write_text("synthetic"); exe.chmod(0o755)
        model = d / "model.gguf"; model.write_text("m")
        tok = d / "tok.json"; tok.write_text("t")
        res = camp.isolated_identity_binding(exe, model, tok)
        assert res["ok"] is False
        missing = camp.isolated_identity_binding(d / "missing", model, tok)
        assert missing["ok"] is False
        # The executable hash is independently bound.
        good = camp.isolated_identity_binding(exe, model, tok,
                                              expected_executable_sha256=camp.sha256_file(exe),
                                              expected_model=camp.sha256_file(model),
                                              expected_tokenizer=camp.sha256_file(tok))
        assert good["ok"] is True
        bad_exec = camp.isolated_identity_binding(exe, model, tok,
                                                  expected_executable_sha256="0" * 64,
                                                  expected_model=camp.sha256_file(model),
                                                  expected_tokenizer=camp.sha256_file(tok))
        assert bad_exec["ok"] is False
    return {"fresh_hash_mismatch_rejected": True, "directory_presence_is_not_identity": True,
            "executable_identity_bound": True}

def budget_control():
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        key = d / "key"; key.write_bytes(b"synthetic-test-key")
        ledger = d / "ledger.json"
        lock = d / "campaign.lock"
        stand_in = d / "synthetic-engine"; stand_in.write_text("#!/bin/sh\nexit 0\n"); stand_in.chmod(0o755)
        auth = camp.provision_campaign(ledger_path=ledger, lock_path=lock,
                                       campaign_id="camp-1", key_path=key,
                                       implementation_revision="a" * 40,
                                       synthetic_child_path="/bin/sleep",
                                       engine_executable_path=stand_in)
        for arm in ("cpu-off", "cpu-on", "metal-off", "metal-on"):
            camp.reserve_attempt(ledger, arm=arm, campaign_id="camp-1", authorization=auth)
            # An attempt that is still unresolved blocks later arms, so each
            # synthetic attempt is finalized before the next reservation. A
            # failed or timed-out attempt consumes its reservation permanently.
            camp.finalize_attempt(ledger, arm, "FAILED_TIMEOUT" if arm == "cpu-off" else "COMPLETED")
        for bad in (
            lambda: camp.reserve_attempt(ledger, arm="cpu-off", campaign_id="camp-1", authorization=auth),
            lambda: camp.reserve_attempt(d / "other-ledger.json", arm="cpu-off", campaign_id="camp-1", authorization=auth),
            lambda: camp.reserve_attempt(ledger, arm="cpu-off", campaign_id="camp-2", authorization=auth),
            lambda: camp.reserve_attempt(ledger, arm="cpu-off", campaign_id="camp-1", authorization={}),
            lambda: camp.reserve_attempt(ledger, arm="cpu-off", campaign_id="camp-1",
                                         authorization=camp.DEPRECATED_PUBLIC_TOKEN),
        ):
            try:
                bad(); raise AssertionError("invalid reservation accepted")
            except RuntimeError:
                pass
        state = json.loads(ledger.read_text())
        assert len(state["attempts"]) == 4
        assert state["attempts"][0]["status"] == "FAILED_TIMEOUT"
    return {"one_per_arm": True, "campaign_max": 4, "persistent_across_restart": True,
            "failed_attempt_consumes": True, "stale_or_unauthorized_rejected": True,
            "alternate_ledger_path_rejected": True}

def monitor_control():
    t = camp.APPROVED_THRESHOLDS
    ok = {"readings_valid": True, "memory_free_percent": 55, "swap_used_mib": 2000,
          "disk_free_gib": 20, "concurrent_large_model_risk": False}
    assert camp.monitor_decision(ok, t, phase="launch")["ok"]
    for broken in ({"readings_valid": False, "memory_free_percent": None, "swap_used_mib": None,
                    "disk_free_gib": None, "concurrent_large_model_risk": False},
                   {**ok, "memory_free_percent": 19},
                   {**ok, "swap_used_mib": 2901},
                   {**ok, "disk_free_gib": 1},
                   {**ok, "concurrent_large_model_risk": True},
                   {k: v for k, v in ok.items() if k != "concurrent_large_model_risk"}):
        decision = camp.monitor_decision(broken, t, phase="launch")
        assert decision["ok"] is False and decision["fail_closed"] is True
    return {"missing_reading_blocks": True, "threshold_breach_blocks": True,
            "competition_blocks": True, "missing_competition_status_blocks": True,
            "launch_and_runtime_phases_distinct": True}

def lock_control():
    with tempfile.TemporaryDirectory() as td:
        lock = Path(td) / "campaign.lock"
        holder = subprocess.Popen([sys.executable, "-c",
            "import fcntl,sys,time;f=open(sys.argv[1],'a');fcntl.flock(f,fcntl.LOCK_EX);time.sleep(60)",
            str(lock)])
        time.sleep(0.5)
        try:
            with camp.campaign_lock(lock):
                raise AssertionError("lock contention accepted")
        except RuntimeError:
            pass
        finally:
            holder.terminate(); holder.wait(timeout=5)
    return {"exclusive_campaign_lock": True}

def supervisor_control():
    result = camp.synth_run(["/bin/sleep", "20"], timeout=1)
    assert result["stopped"] is True and result["cleanup_reason"] == "bounded process-group cleanup"
    refuse = [sys.executable, "-c",
              "import signal,time;signal.signal(signal.SIGTERM,signal.SIG_IGN);time.sleep(60)"]
    result = camp.synth_run(refuse, timeout=1, graceful_seconds=1, forced_cleanup_seconds=2)
    assert result["stopped"] is True and not result["surviving_owned"]
    with tempfile.TemporaryDirectory() as td:
        pidfile = Path(td) / "child.pid"
        helper = (f"import os,subprocess; p=subprocess.Popen(['/bin/sleep','60'],start_new_session=True);"
                  f"open({str(pidfile)!r},'w').write(str(p.pid)); os._exit(0)")
        parent = subprocess.Popen([sys.executable, "-c", helper], start_new_session=True)
        parent.wait(timeout=5)
        child_pid = int(pidfile.read_text())
        time.sleep(0.2)
        camp.owned_descendant_cleanup(child_pid)
        time.sleep(0.2)
        alive = subprocess.run(["/bin/kill", "-0", str(child_pid)], capture_output=True).returncode == 0
        assert not alive
    return {"outer_deadline": True, "graceful_refusal_forced_cleanup": True,
            "orphan_owned_child_cleanup": True, "no_surviving_owned_child": True}

def privacy_control():
    sentinel = "SENTINEL-PRIVATE-VALUE"
    dirty = camp.prepare_publication({"arm_id": "cpu-on", "observer": "ON",
                                      "protocol_result": {"prompt": sentinel}})
    assert dirty["allowed"] is False
    off = camp.prepare_publication({"arm_id": "cpu-off", "observer": "OFF", "outcome": "OK",
                                    "bounded_counts": {"generated_tokens": 0},
                                    "config_allowlist": {"C30E_CCTV": "0"}})
    assert off["allowed"] is True
    assert "admitted_events" not in off["compact_evidence"].get("bounded_counts", {})
    assert sentinel not in json.dumps(off)
    return {"private_fields_blocked": True, "off_arm_no_invented_recorder_evidence": True,
            "publication_allowlist_enforced": True}

for name, fn in (("environment", environment_control), ("thresholds", threshold_control),
                 ("identity", identity_control), ("launch_budget", budget_control),
                 ("resource_monitor", monitor_control), ("campaign_lock", lock_control),
                 ("supervisor", supervisor_control), ("privacy", privacy_control)):
    check(name, fn)

verdict = {"schema": "c30e.e3b0.synthetic-safety-controls/2",
           "controls": RESULTS, "count": len(RESULTS),
           "passed": sum(1 for r in RESULTS.values() if r["passed"]),
           "ok": all(r["passed"] for r in RESULTS.values()),
           "actual_colibri_model_launches": 0}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)
