#!/usr/bin/env python3
"""Model-free E3B0 execution-safety controls.

Uses harmless synthetic children only. The real Colibri engine is never
launched. The script prints a compact JSON verdict.
"""
from __future__ import annotations
import json, os, signal, subprocess, sys, tempfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp

RESULTS = {}

def check(name, fn):
    try:
        detail = fn()
        RESULTS[name] = {"passed": True, "detail": detail}
    except Exception as exc:  # fail closed: control failure is evidence failure
        RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}"}

def hostile_env_control():
    inherited = {
        "COLI_METAL_IQ2_XXS": "1", "COLI_METAL_IQ2_ZC_REG": "1",
        "COLI_METAL_IQ2_XXS_BATCH": "1", "Q36_GQ_ZC": "1",
        "Q36_SPEC_FORCE": "1", "QWEN36_QPACK": "1", "CLEF_X": "1",
        "COLI_CUDA": "1", "C30E_CCTV": "1", "COLI_PROMPT_CACHE": "1",
    }
    env = camp.sanitized_env(next(a for a in camp.ARMS if a["id"] == "cpu-off"), inherited)
    assert env["COLI_METAL_IQ2_XXS"] == "0"
    assert env["COLI_METAL_IQ2_ZC_REG"] == "0"
    assert env["COLI_METAL_IQ2_XXS_BATCH"] == "0"
    assert env["Q36_GQ_ZC"] == "0"
    assert env["C30E_CCTV"] == "0"
    assert "Q36_SPEC_FORCE" not in env and "QWEN36_QPACK" not in env
    assert "COLI_CUDA" not in env and env["COLI_PROMPT_CACHE"] == "0"
    # Effective environment actually delivered to a harmless child.
    probe = ("import os,json;print(json.dumps({k:os.environ.get(k) for k in "
             "['COLI_METAL_IQ2_XXS','COLI_METAL_IQ2_ZC_REG','COLI_METAL_IQ2_XXS_BATCH',"
             "'Q36_GQ_ZC','C30E_CCTV','Q36_SPEC_FORCE','QWEN36_QPACK','COLI_CUDA']}))")
    out = subprocess.run([sys.executable, "-c", probe], env=env, capture_output=True, text=True, check=True)
    seen = json.loads(out.stdout)
    assert seen["COLI_METAL_IQ2_XXS"] == "0" and seen["C30E_CCTV"] == "0"
    assert seen["Q36_SPEC_FORCE"] is None and seen["QWEN36_QPACK"] is None and seen["COLI_CUDA"] is None
    metal = camp.sanitized_env(next(a for a in camp.ARMS if a["id"] == "metal-on"), inherited)
    assert metal["COLI_METAL_IQ2_XXS"] == "1" and metal["C30E_CCTV"] == "1"
    return {"cpu_arm_explicit": True, "metal_arm_explicit": True, "hostile_inheritance_removed": True}

def threshold_control():
    t = camp.valid_thresholds
    base = {
        "model_load_watchdog_seconds":300,"request_watchdog_seconds":180,"shutdown_watchdog_seconds":30,
        "outer_arm_runtime_seconds_proposed":120,"launch_free_memory_percent_min":40,
        "runtime_free_memory_percent_stop":20,"launch_swap_mib_max":2600,"runtime_swap_mib_stop":2900,
        "disk_free_gib_min":2,"load_overhead_ratio_proposed":1.25,"ttft_overhead_ratio_proposed":1.25,
        "request_overhead_ratio_proposed":1.25,"decode_throughput_loss_fraction_proposed":0.20,
        "peak_rss_overhead_fraction_proposed":0.10,"capture_allocation_bytes_max":64*1024*1024,
        "capture_loss_events_max":0}
    assert t(base)
    assert not t({**base, "launch_swap_mib_max": None})
    assert not t({**base, "launch_swap_mib_max": -1})
    assert not t({k: v for k, v in base.items() if k != "capture_loss_events_max"})
    return {"none_negative_missing_rejected": True}

def identity_control():
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        exe = d / "qwen36"; exe.write_text("synthetic"); exe.chmod(0o755)
        model = d / "model.gguf"; model.write_text("m")
        tok = d / "tok.json"; tok.write_text("t")
        res = camp.isolated_identity_binding(exe, model, tok)
        assert res["ok"] is False
        assert "executable_path_unpublished" not in res or res.get("executable_path_unpublished") is True
        missing = camp.isolated_identity_binding(d / "missing", model, tok)
        assert missing["ok"] is False
    return {"fresh_hash_mismatch_rejected": True, "directory_presence_is_not_identity": True}

def budget_control():
    with tempfile.TemporaryDirectory() as td:
        ledger = Path(td) / "ledger.json"
        for arm in ("cpu-off","cpu-on","metal-off","metal-on"):
            camp.reserve_attempt(ledger, arm=arm, campaign_id="camp-1",
                                 authority_token=camp.AUTHORITY_TOKEN)
        try:
            camp.reserve_attempt(ledger, arm="cpu-off", campaign_id="camp-1",
                                 authority_token=camp.AUTHORITY_TOKEN)
            raise AssertionError("duplicate arm attempt accepted")
        except RuntimeError:
            pass
        try:
            camp.reserve_attempt(ledger, arm="cpu-off", campaign_id="camp-2",
                                 authority_token=camp.AUTHORITY_TOKEN)
            raise AssertionError("stale campaign accepted")
        except RuntimeError:
            pass
        try:
            camp.reserve_attempt(ledger, arm="cpu-off", campaign_id="camp-1",
                                 authority_token="STALE_GATE")
            raise AssertionError("unauthorized attempt accepted")
        except RuntimeError:
            pass
        state = json.loads(ledger.read_text())
        assert len(state["attempts"]) == 4
        assert all(a["status"] == "RESERVED" for a in state["attempts"])
        # A failed/timed-out attempt consumes budget: finalization keeps the record.
        camp.finalize_attempt(ledger, "cpu-off", "FAILED_TIMEOUT")
        state = json.loads(ledger.read_text())
        assert len(state["attempts"]) == 4 and state["attempts"][0]["status"] == "FAILED_TIMEOUT"
    return {"one_per_arm": True, "campaign_max": 4, "persistent_across_restart": True,
            "failed_attempt_consumes": True, "stale_or_unauthorized_rejected": True}

def monitor_control():
    t = {"launch_free_memory_percent_min":40,"launch_swap_mib_max":2600,"disk_free_gib_min":2,
         "runtime_free_memory_percent_stop":20,"runtime_swap_mib_stop":2900}
    ok = {"readings_valid":True,"memory_free_percent":55,"swap_used_mib":2000,"disk_free_gib":20,
          "concurrent_large_model_risk":False}
    assert camp.monitor_decision(ok, t)["ok"]
    for broken in ({"readings_valid":False,"memory_free_percent":None,"swap_used_mib":None,"disk_free_gib":None,"concurrent_large_model_risk":False},
                   {**ok,"memory_free_percent":19},
                   {**ok,"swap_used_mib":2901},
                   {**ok,"disk_free_gib":1},
                   {**ok,"concurrent_large_model_risk":True}):
        decision = camp.monitor_decision(broken, t)
        assert decision["ok"] is False and decision["fail_closed"] is True
    return {"missing_reading_blocks": True, "threshold_breach_blocks": True, "competition_blocks": True}

def lock_control():
    with tempfile.TemporaryDirectory() as td:
        lock = Path(td) / "campaign.lock"
        holder = subprocess.Popen([sys.executable, "-c",
            "import fcntl,sys,time;f=open(sys.argv[1],'a');fcntl.flock(f,fcntl.LOCK_EX);time.sleep(4)",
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
    # 1. Outer deadline shorter than child lifetime; owned group is stopped.
    result = camp.synth_run(["/bin/sleep", "20"], timeout=1)
    assert result["stopped"] is True and result["cleanup_reason"] == "bounded process-group cleanup"
    # 2. Child ignores graceful SIGTERM; forced cleanup is bounded.
    refuse = [sys.executable, "-c",
              "import signal,time;signal.signal(signal.SIGTERM,signal.SIG_IGN);time.sleep(60)"]
    result = camp.synth_run(refuse, timeout=1)
    assert result["stopped"] is True
    # 3. Parent exits while an owned child survives; the tracked owned group is killed.
    with tempfile.TemporaryDirectory() as td:
        pidfile = Path(td) / "child.pid"
        helper = (f"import os,subprocess,time;p=subprocess.Popen(['/bin/sleep','60'],start_new_session=True);"
                  f"open({str(pidfile)!r},'w').write(str(p.pid));os._exit(0)")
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
    dirty = camp.prepare_publication({"arm":"cpu-on","observer":"ON","prompt":sentinel,
                                      "completion":sentinel,"outcome":"OK"})
    assert dirty["allowed"] is False
    off = camp.prepare_publication({"arm":"cpu-off","observer":"OFF","outcome":"OK",
                                    "bounded_counts":{"events":0},"config_allowlist":{"C30E_CCTV":"0"}})
    assert off["allowed"] is True
    assert "recorder" not in off["compact_evidence"]
    text = json.dumps(off)
    assert sentinel not in text
    return {"private_fields_blocked": True, "off_arm_no_invented_recorder_evidence": True,
            "publication_allowlist_enforced": True}

for name, fn in (("environment", hostile_env_control), ("thresholds", threshold_control),
                 ("identity", identity_control), ("launch_budget", budget_control),
                 ("resource_monitor", monitor_control), ("campaign_lock", lock_control),
                 ("supervisor", supervisor_control), ("privacy", privacy_control)):
    check(name, fn)

verdict = {"schema":"c30e.e3b0.synthetic-safety-controls/1",
           "controls":RESULTS, "count":len(RESULTS),
           "passed":sum(1 for r in RESULTS.values() if r["passed"]),
           "ok":all(r["passed"] for r in RESULTS.values()),
           "actual_colibri_model_launches":0}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)
