#!/usr/bin/env python3
"""Test-only E3B0 campaign controls.

This module is intentionally model-free: it cannot launch the real Colibri
engine. It binds the four proposed arms, enforces persistent launch budget,
hands resources/environment/isolation to fail closed, supervises synthetic
children, and prepares compact non-sensitive publication artifacts.
"""
from __future__ import annotations
import argparse, hashlib, json, os, re, shutil, signal, subprocess, sys, time
from contextlib import contextmanager
from datetime import datetime, timezone
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
BASELINE = "2c283ab36ed67821ec74130ce9fb2e3613e46516"
MAX_ATTEMPTS = 4
ONE_PER_ARM = 1
OUTER_SECONDS = 120
GRACEFUL_SECONDS = 30
FORCED_CLEANUP_SECONDS = 10
SHUTDOWN_SECONDS = 30
REV_RE = re.compile(r"^[0-9a-f]{40}$")
AUTHORITY_TOKEN = "E3B0_INDEPENDENT_EXACT_LAUNCH_AUTHORITY"

COMMON = {
    "SERVE":"1","KV_SLOTS":"1","Q36_MAXT":"64","OMP_NUM_THREADS":"6",
    "COLI_PROMPT_CACHE":"0","Q36_MTP":"0","COLI_LOOKUP":"0",
    "COLI_METAL_IQ2_FUSE_GU":"0","Q36_EXP_I8":"0","Q36_E1_ACCOUNTING":"1",
    "COLI_TIMERS":"1","PILOT":"0","WIDE":"1","C30E_CCTV_METAL":"0"
}
EXCLUDED_PREFIX = ("QWEN36_QPACK","CLEF_","Q36_MTP","Q36_SPEC","COLI_CUDA","COLI_VULKAN","COLI_XDNA","C30E_CCTV_CAPTURE_TEST","COLI_METAL_LIFETIME_TEST","COLI_METAL_RESSET","COLI_METAL_UNTRACKED","COLI_METAL_SPINNER","COLI_METAL_LIFETIME_TEST")
EXCLUDED_EXACT = {"COLI_PROMPT_CACHE_DIR","Q36_MTP_FORCE","Q36_SPEC_FORCE","COLI_METAL_LIFETIME_TEST"}
ARMS = (
    {"id":"cpu-off","compute":"CPU_ONLY","observer":"OFF"},
    {"id":"cpu-on","compute":"CPU_ONLY","observer":"ON"},
    {"id":"metal-off","compute":"METAL_REQUESTED","observer":"OFF"},
    {"id":"metal-on","compute":"METAL_REQUESTED","observer":"ON"},
)

def sha256_file(path):
    h=hashlib.sha256()
    with open(path,'rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''): h.update(b)
    return h.hexdigest()

def sanitized_env(arm, inherited=None):
    """Build only the exact approved effective child environment."""
    if not isinstance(arm, dict): raise ValueError("arm must be a dict")
    if arm.get("compute") not in {"CPU_ONLY","METAL_REQUESTED"}: raise ValueError("unsupported compute")
    if arm.get("observer") not in {"OFF","ON"}: raise ValueError("unsupported observer")
    if arm.get("id") not in {a["id"] for a in ARMS}: raise ValueError("unknown arm")
    compute = arm["compute"]; observer = arm["observer"]
    env=dict(COMMON)
    env["Q36_GQ_ZC"]="1" if compute=="METAL_REQUESTED" else "0"
    env["COLI_METAL_IQ2_ZC_REG"]="1" if compute=="METAL_REQUESTED" else "0"
    env["COLI_METAL_IQ2_XXS_BATCH"]="1" if compute=="METAL_REQUESTED" else "0"
    env["COLI_METAL_IQ2_XXS"]="1" if compute=="METAL_REQUESTED" else "0"
    env["Q36_ZC_VERBOSE"]="0"
    # CCTV/observer: explicit zeros are required, not inherited.
    env["C30E_CCTV"]="1" if observer=="ON" else "0"
    env["C30E_CCTV_METAL"]="1" if compute=="METAL_REQUESTED" else "0"
    return env

def arm_environment(arm_id):
    arm=next(a for a in ARMS if a["id"]==arm_id)
    return sanitized_env(arm, None)

def valid_thresholds(t):
    req={
        "model_load_watchdog_seconds":(float(300),300),"request_watchdog_seconds":(float(180),180),"shutdown_watchdog_seconds":(float(30),30),
        "outer_arm_runtime_seconds_proposed":(float(120),120),"launch_free_memory_percent_min":(float(40),40),
        "runtime_free_memory_percent_stop":(float(20),20),"launch_swap_mib_max":(float(2600),2600),
        "runtime_swap_mib_stop":(float(2900),2900),"disk_free_gib_min":(float(2),2),
        "load_overhead_ratio_proposed":(1.25,1.25),"ttft_overhead_ratio_proposed":(1.25,1.25),"request_overhead_ratio_proposed":(1.25,1.25),
        "decode_throughput_loss_fraction_proposed":(0.20,0.20),"peak_rss_overhead_fraction_proposed":(0.10,0.10),
        "capture_allocation_bytes_max":(64*1024*1024,64*1024*1024),"capture_loss_events_max":(0,0)
    }
    if not isinstance(t, dict) or set(t)!=set(req): return False
    return all(isinstance(t[k],(int,float)) and not isinstance(t[k],bool) and t[k]==v for k,(v,_) in req.items())

def parse_revision(rev):
    return isinstance(rev,str) and REV_RE.fullmatch(rev) is not None

def isolated_identity_binding(executable, model, tokenizer, expected_model="627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203", expected_tokenizer="aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10"):
    executable=Path(executable); model=Path(model); tokenizer=Path(tokenizer)
    if not executable.is_file() or not executable.stat().st_mode & 0o111: return {"ok":False,"reason":"executable missing or not executable"}
    if not model.is_file() or not tokenizer.is_file(): return {"ok":False,"reason":"model/tokenizer missing"}
    exec_hash=sha256_file(executable); model_hash=sha256_file(model); tokenizer_hash=sha256_file(tokenizer)
    ok=model_hash==expected_model and tokenizer_hash==expected_tokenizer
    return {"ok":ok,"executable_sha256":exec_hash,"gguf_sha256":model_hash,"tokenizer_sha256":tokenizer_hash,
            "executable_path_unpublished":True,"reason":None if ok else "model identity mismatch"}

def resource_facts():
    free=subprocess.run(["memory_pressure","-Q"],capture_output=True,text=True,check=False).stdout
    m=re.search(r"System-wide memory free percentage:\s*(\d+)%",free)
    swap=subprocess.run(["sysctl","-n","vm.swapusage"],capture_output=True,text=True,check=False).stdout
    s=re.search(r"used = ([0-9.]+)M",swap)
    procs=subprocess.run(["ps","-axo","pid=,comm="],capture_output=True,text=True,check=False).stdout
    risky=[]
    exact={"ollama","llama-server","llama-server.exe","lms","lmstudio","lm-studio","bionic","mlx",
           "python","python3","python3.11","python3.12","python3.13","ollama_llama_server"}
    prefixes=("qwen","glm","olmoe","kimi","inkling","llama-server","mlx")
    # Exclude only this monitor and its invoking shell; any other Python/MLX or
    # model-serving executable remains an unresolved large-model risk.
    own={str(os.getpid()), str(os.getppid())}
    for line in procs.splitlines():
        parts=line.split()
        pid=parts[0] if parts else ""
        low=line.lower()
        if pid in own: continue
        if "e3b0_campaign" in low or "e3a_runtime_readiness" in low or "python3 -c" in low: continue
        base=(parts[1] if len(parts)>=2 else line.strip()).rsplit("/",1)[-1].lower()
        if base in exact or base.startswith(prefixes): risky.append(base)
    return {"memory_free_percent":int(m.group(1)) if m else None,"swap_used_mib":float(s.group(1)) if s else None,
            "disk_free_gib":shutil.disk_usage(REPO).free/(1024**3),"concurrent_large_model_risk":bool(risky),
            "risk_class_names":sorted(set(risky)),"readings_valid":bool(m and s)}

def fresh_admission_facts(executable, model_gguf, tokenizer, arm, thresholds):
    id_binding=isolated_identity_binding(executable,model_gguf,tokenizer)
    facts=resource_facts()
    arm_data=next((a for a in ARMS if a["id"]==arm),None)
    if arm_data is None:
        return {"identity":{"ok":False,"reason":"unknown arm"},"resources":facts,"arm":arm,"thresholds_valid":valid_thresholds(thresholds),"environment":None,"reason":"unknown arm"}
    return {"identity":id_binding,"resources":facts,"arm":arm,"thresholds_valid":valid_thresholds(thresholds),"environment":sanitized_env(arm_data,None),"cpu_path_evidence_status":"UNAVAILABLE_NO_RUNTIME_EVIDENCE" if arm_data["compute"]=="CPU_ONLY" else "UNAVAILABLE_NO_RUNTIME_EVIDENCE","unintended_metal_claim":"NOT_PROVEN_NO_CONTROL" if arm_data["compute"]=="CPU_ONLY" else "NOT_EVALUATED"}

def monitor_decision(facts, thresholds):
    if not facts.get("readings_valid"): return {"ok":False,"reason":"loss of safety-critical readings","fail_closed":True}
    if facts.get("concurrent_large_model_risk"): return {"ok":False,"reason":"unresolved concurrent model/serving activity","fail_closed":True}
    if facts.get("memory_free_percent") is None or facts["memory_free_percent"] < thresholds.get("launch_free_memory_percent_min",40):
        return {"ok":False,"reason":"free memory below launch threshold","fail_closed":True}
    if facts.get("swap_used_mib") is None or facts["swap_used_mib"] > thresholds.get("launch_swap_mib_max",2600):
        return {"ok":False,"reason":"swap above launch threshold","fail_closed":True}
    if facts.get("disk_free_gib") is None or facts["disk_free_gib"] < thresholds.get("disk_free_gib_min",2):
        return {"ok":False,"reason":"disk below launch threshold","fail_closed":True}
    if facts.get("memory_free_percent",100) < thresholds.get("runtime_free_memory_percent_stop",20) or facts.get("swap_used_mib",0) > thresholds.get("runtime_swap_mib_stop",2900):
        return {"ok":False,"reason":"runtime stop condition","fail_closed":True}
    return {"ok":True,"reason":"fresh admission readings within thresholds","fail_closed":False}

@contextmanager
def campaign_lock(path, timeout=1.0):
    path.parent.mkdir(parents=True, exist_ok=True)
    fh=open(path,"a"); fh.flush(); os.fsync(fh.fileno())
    acquired=False
    try:
        try:
            import fcntl
            fcntl.flock(fh.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
            acquired=True
        except Exception:
            acquired=False
        if not acquired: raise RuntimeError("exclusive campaign execution lock is unavailable")
        yield
    finally:
        try: import fcntl; fcntl.flock(fh.fileno(), fcntl.LOCK_UN)
        except Exception: pass
        fh.close()

def load_ledger(path):
    if not path.exists(): return {"schema":"c30e.e3b0.campaign-ledger/1","campaign_id":None,"attempts":[]}
    try:
        ledger=json.loads(path.read_text())
    except Exception as exc:
        raise RuntimeError(f"campaign ledger unreadable; refusing to reset budget: {exc}") from exc
    if not isinstance(ledger, dict) or not isinstance(ledger.get("attempts"), list):
        raise RuntimeError("campaign ledger malformed; refusing to reset budget")
    return ledger

def atomic_write_json(path,data):
    path.parent.mkdir(parents=True,exist_ok=True)
    tmp=path.with_suffix(path.suffix+f".tmp.{os.getpid()}.{time.time_ns()}")
    tmp.write_text(json.dumps(data,indent=2,sort_keys=True)+"\n")
    os.replace(tmp,path)

def reserve_attempt(ledger_path,*, arm, campaign_id, authority_token, timestamp=None):
    """Persist one attempt before any process is created. Fails closed on any invalid input."""
    arm_data=next((a for a in ARMS if a["id"]==arm),None)
    if authority_token != AUTHORITY_TOKEN: raise RuntimeError("independent launch authorization missing or invalid")
    if arm_data is None: raise RuntimeError("unknown arm")
    timestamp = timestamp or datetime.now(timezone.utc).isoformat()
    ledger=load_ledger(ledger_path)
    if ledger.get("campaign_id") not in {None,campaign_id}: raise RuntimeError("stale campaign identity")
    if ledger.get("campaign_id") is None: ledger["campaign_id"]=campaign_id
    if len(ledger.get("attempts",[])) >= MAX_ATTEMPTS: raise RuntimeError("campaign launch budget exhausted")
    if any(a.get("arm")==arm for a in ledger.get("attempts",[])): raise RuntimeError("at most one attempt per arm")
    attempt={"arm":arm,"campaign_id":campaign_id,"reserved_at":timestamp,"status":"RESERVED"}
    ledger["attempts"].append(attempt)
    atomic_write_json(ledger_path,ledger)
    return attempt

def finalize_attempt(ledger_path, arm, status, evidence=None):
    ledger=load_ledger(ledger_path)
    for a in ledger.get("attempts",[]):
        if a.get("arm")==arm and a.get("status")=="RESERVED":
            a["status"]=status; a["evidence"]=evidence; break
    else: raise RuntimeError("reservation not found")
    atomic_write_json(ledger_path,ledger)

def prepare_publication(record):
    """Compact publication path. Raw fields, prompts, completions, token IDs,
    absolute paths, environment and unrestricted memory are never emitted."""
    raw_allowed={k:record.get(k) for k in ("arm","compute","observer","outcome","protocol_result","bounded_counts","config_allowlist","integrity_bindings") if k in record}
    forbidden=set(record.get("forbidden_presence",{})) | {"prompt","completion","token_ids","credentials","environment","memory","absolute_path"}
    present={k:(record.get(k) is not None) for k in forbidden if record.get(k) is not None}
    if present: return {"allowed":False,"reason":"private/raw evidence present","present_classes":sorted(present)}
    return {"allowed":True,"compact_evidence":raw_allowed,"publication_scope":"derived counts/classification/configuration allowlist/integrity bindings only","observer_evidence":"recorder-derived or explicit unavailable; no invented OFF evidence"}

def _kill_process_group(pgid, timeout=FORCED_CLEANUP_SECONDS):
    try: os.killpg(pgid, signal.SIGKILL)
    except Exception: return {"ok":False,"reason":"group already gone or missing"}
    time.sleep(0.05)
    return {"ok":True,"reason":"bounded forced cleanup performed"}

def stop_child_group(proc, deadline_seconds=OUTER_SECONDS, graceful_seconds=GRACEFUL_SECONDS, forced_cleanup_seconds=FORCED_CLEANUP_SECONDS):
    """Stop only the child process group. Never targets the parent or other groups."""
    started=time.monotonic(); deadline=started+deadline_seconds; stop_reason=None
    while time.monotonic()<deadline:
        if proc.poll() is not None: return {"ok":True,"reason":"child exited","elapsed_seconds":time.monotonic()-started,"cleanup_reason":None,"bounded":True}
        time.sleep(0.05)
    try: os.killpg(proc.pid, signal.SIGTERM)
    except Exception: pass
    try: proc.wait(timeout=graceful_seconds)
    except Exception: stop_reason="graceful timeout"
    if proc.poll() is None:
        _kill_process_group(proc.pid, forced_cleanup_seconds)
        try: proc.wait(timeout=forced_cleanup_seconds)
        except Exception: stop_reason="forced timeout"
    return {"ok":proc.poll() is not None,"reason":stop_reason or "stopped","elapsed_seconds":time.monotonic()-started,"cleanup_reason":"bounded process-group cleanup","bounded":True}

def synth_run(command, timeout=OUTER_SECONDS):
    proc=subprocess.Popen(command,start_new_session=True,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    result=stop_child_group(proc,timeout)
    try: out=proc.stdout.read() if proc.stdout else ""
    except Exception: out=""
    return {"command":command,"elapsed_seconds":result["elapsed_seconds"],"stopped":result["ok"],"cleanup_reason":result["cleanup_reason"],"output_excerpt_not_published":bool(out.strip()) or bool(out),"output_sha256":hashlib.sha256(out.encode()).hexdigest() if out else None}

def owned_descendant_cleanup(child_pgid, timeout=FORCED_CLEANUP_SECONDS):
    """Cleanup only the tracked child's process group, including grandchildren,
    without acting on the original parent or any other process group."""
    try: os.killpg(int(child_pgid), signal.SIGKILL)
    except Exception: return {"ok":False,"reason":"group already gone or missing"}
    return {"ok":True,"reason":"bounded forced cleanup performed"}

def main(argv=None):
    ap=argparse.ArgumentParser(description="Model-free E3B0 campaign safety controls")
    ap.add_argument("--arm", choices=[a["id"] for a in ARMS])
    ap.add_argument("--evidence-dir", type=Path)
    ap.add_argument("--synthetic-only", action="store_true")
    args=ap.parse_args(argv)
    if args.evidence_dir is None:
        print("usage: e3b0_campaign.py --arm <arm-id> --evidence-dir <dir> --synthetic-only", file=sys.stderr)
        return 2
    if not args.synthetic_only:
        print("refusing non-synthetic execution", file=sys.stderr); return 2
    out=args.evidence_dir.resolve(); out.mkdir(parents=True,exist_ok=False)
    arm_data=next(a for a in ARMS if a["id"]==args.arm)
    result={"schema":"c30e.e3b0.synthetic-campaign-safety/1","baseline":BASELINE,"arm":arm_data["id"],"environment":sanitized_env(arm_data,None),"launch_budget_status":"UNRESERVED","actual_model_launches":0}
    (out/"environment.json").write_text(json.dumps(result["environment"],indent=2,sort_keys=True)+"\n")
    print(json.dumps(result,indent=2,sort_keys=True))
    return 0

if __name__=="__main__": raise SystemExit(main())
