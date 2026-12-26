#!/usr/bin/env python3
"""C31-05B isolated two-arm evidence collector. No launches on import."""
import argparse
import contextlib
import fcntl
import hashlib
import json
import math
import os
from pathlib import Path
import secrets
import socket
import subprocess
import tempfile
import time
import urllib.request

BASE = "edc7ce08a2885448c7dc279c3663b238cacbfb31"
ENGINE_SOURCE_BLOB = "2bdecb4662b079abd1745ddba6418e7bf3034a69"
ENGINE_HASH = "155d9d887baddc0148a9e46cfc2a74ab3599b87e5c9b2bca9c685a6884b0aec2"
CLIENT_HASH = "6a972b60ea7de9e2055e9866673201b1de34d3f9c1577b803fb20eebdd5154c0"
WORKLOAD_HASH = "b63140312e1f1e611400550bf3dfc1b932c0660d9e47a628dd1fac30905e156f"
GGUF_HASH = "627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203"
CANONICAL_MANIFEST_HASH = "92d75c893251a2d79712b38f0439f52c10fd3ef0c55a637a192305b72bc41b83"
R2B_RUNNER_HASH = "ba830782b742c3467c1924cdfbcc416f886ed89ce2e20663e1de194eb0b3b895"
ARCHIVE = Path.home() / "colibri/Colibri-Research-Archive"
CAMPAIGN = ARCHIVE / "C31-05B/live"
ROOT = Path(__file__).resolve().parents[3]
CANONICAL_MANIFEST = ROOT / "evidence/C31-01B-R3/A/manifest.json"
ENGINE = ROOT / "c/build/c31-05a-r1/qwen36-experimental"
CLIENT = ARCHIVE / "PRE-C31-06/benchmark_client.py"
WORKLOAD = Path.home() / "colibri/colibri/researchLogs/logs/colibri-c12-workloads/c30d_workload.py"
MODEL = Path.home() / ".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri"
PYTHON = "/opt/homebrew/bin/python3"
EXPECTED = ["req-01-pattern", "req-02-pattern", "req-03-pattern", "req-04-natural", "req-05-natural"]
REASONS = set("phase moe_profiler exec_profile iq2_verbose c30e_capture metal i8_path tier quant_family exact_mode kernel_contract groups prefix_width nested_openmp worker_budget cache_lock not_resident load_queued slot_busy weight_representation scratch_bound scratch_oom helper_create slot_alloc load_in_flight unsupported_runtime_envelope".split())
class Refusal(Exception):
    pass

def require(condition, message):
    if not condition:
        raise Refusal(message)

def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()

def write_new(path, data):
    with path.open("x") as f:
        json.dump(data, f, indent=2, sort_keys=True)
        f.write("\n")
        f.flush()
        os.fsync(f.fileno())

def append(campaign, event):
    with (campaign / "ledger.jsonl").open("a") as f:
        f.write(json.dumps(event, sort_keys=True) + "\n")
        f.flush()
        os.fsync(f.fileno())

def init(campaign, mode):
    campaign.mkdir(mode=0o700)
    (campaign / "lock").touch(exist_ok=False)
    (campaign / "ledger.jsonl").touch(exist_ok=False)
    append(campaign, {"event":"init", "mode":mode, "budget":2, "schema":1})

@contextlib.contextmanager
def locked(campaign):
    with (campaign / "lock").open("r+") as f:
        fcntl.flock(f.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        yield

def state(campaign,mode):
    # Missing, malformed, interrupted, or inconsistent ledger is never repaired here.
    rows = [json.loads(line) for line in (campaign / "ledger.jsonl").read_text().splitlines()]
    require(rows and rows[0] == {"event":"init","mode":mode,"budget":2,"schema":1}, "invalid header")
    tail = rows[1:]
    require(len(tail) <= 4 and len(tail) % 2 == 0, "outstanding reservation or invalid ledger")
    names = set()
    for i in range(0,len(tail),2):
        arm = "AB"[i//2]
        r,t = tail[i:i+2]
        require(r.get("event")=="reserve" and r.get("arm")==arm and type(r.get("time")) in (int,float), "invalid reservation")
        require(t.get("event")=="finish" and t.get("arm")==arm and t.get("ok") is True and type(t.get("time")) in (int,float), "prior arm failed; stop")
        require(t["time"] >= r["time"], "invalid clock")
        require((campaign/arm/"outcome.json").is_file(), "missing terminal artifact")
        outcome=json.loads((campaign/arm/"outcome.json").read_text())
        require(outcome.get("ok") is True and outcome.get("arm")==arm and sha(campaign/arm/"outcome.json")==t.get("outcome_sha"), "terminal artifact mismatch")
        verify_attempt(campaign/arm)
        names.add(arm)
    require({p.name for p in campaign.iterdir()} == names|{"lock","ledger.jsonl"}, "unexpected campaign artifact")
    require(len(tail)<4,"budget exhausted")
    return ("AB"[len(tail)//2],tail)

def diagnostics(log, arm):
    found=[]
    for line in log.read_text(errors="replace").splitlines():
        if '"c31_summary"' in line:
            found.append(json.loads(line[line.index("{"):]))
    if arm=="A":
        require(not found, "canonical arm emitted C31 summary")
        return None
    require(len(found)==1, "expected exactly one C31 summary")
    d=found[0]
    def count(x):
        require(type(x) is int and x>=0,"invalid diagnostic counter")
        return x
    require(d["kind"]=="c31_summary","wrong diagnostic kind")
    a,c,g,r,f=[count(d[k]) for k in ("attempts","completed_pairs","cooperative_groups","refused","postdispatch_failures")]
    canonical=count(d["canonical_after_pair_groups"])
    coverage=d["adjacent_coverage"]
    keys={"grouped_calls","prefill_calls","unsupported_calls","without_candidates",
          "with_candidates","selected_prefix","selected_later","completed_prefix","completed_later"}
    require(set(coverage)==keys,"coverage diagnostic shape")
    q={key:count(value) for key,value in coverage.items()}
    selection=d["pair_selection"]
    for value in selection.values(): count(value)
    require(q["grouped_calls"]==q["prefill_calls"]+q["unsupported_calls"] and
            q["prefill_calls"]==q["without_candidates"]+q["with_candidates"] and
            q["with_candidates"]==q["selected_prefix"]+q["selected_later"] and
            q["with_candidates"]==selection["selected_samples"]==a and
            selection["structural_candidates"]>=q["with_candidates"] and
            q["completed_prefix"]+q["completed_later"]==c and
            q["completed_prefix"]<=q["selected_prefix"] and
            q["completed_later"]<=q["selected_later"] and
            count(d["completed_acquisition_pairs"])<=c and
            f==0 and a==c+r+f and g==2*c,"diagnostic conservation/failure")
    require(set(d["refusal_reasons"])==REASONS and sum(map(count,d["refusal_reasons"].values()))==r,"refusal accounting")
    phase=d["phase"]
    require(count(phase["prefill"])==a and count(phase["other"])==0 and
            d["refusal_reasons"]["phase"]==0,"phase accounting")
    require(d["requested_team_sizes"]==[3,3] and d["requested_aggregate"]==6,"worker contract")
    prep=d["preparation"]
    prep_keys={"ehit_marks","hits","misses","loads","refusals","rollbacks","owned_releases","elapsed_ms","timed_attempts"}
    require(set(prep)==prep_keys,"preparation diagnostic shape")
    elapsed=prep["elapsed_ms"]
    require(type(elapsed) in (int,float) and math.isfinite(elapsed) and elapsed>=0,"invalid preparation timing")
    prep={key:(elapsed if key=="elapsed_ms" else count(value)) for key,value in prep.items()}
    require(prep["loads"]<=prep["misses"] and prep["refusals"]<=r and
            prep["rollbacks"]<=prep["misses"] and
            prep["timed_attempts"]==a and
            all(prep[key]<=2*a for key in prep_keys-{"elapsed_ms","timed_attempts"}),"preparation accounting")
    group_total=count(d["nonempty_groups"]["total"])
    require(canonical<=group_total and (c>0 or canonical==0),
            "canonical continuation accounting")
    for key in ("nonempty_groups","prefix_widths"):
        for value in d[key].values(): count(value)
        require(d[key]["samples"]<=a,"sample accounting")
    return {"diagnostics":d,"preparation_cost":prep,
            "completed_work":{"completed_pairs":c,"cooperative_groups":g,
                              "completed_prefix":q["completed_prefix"],
                              "completed_later":q["completed_later"],
                              "completed_acquisition_pairs":d["completed_acquisition_pairs"],
                              "canonical_continuation_groups":canonical}}

def manifest(raw,workload_hash):
    m=json.loads((raw/"manifest.json").read_text())
    require(m["workload_sha256"]==workload_hash and m["model"]=="qwen3.6-colibri" and m["order"]=="pattern,natural","workload identity")
    entries=m["entries"]
    require([e["artifact_id"] for e in entries]==EXPECTED,"request membership/order")
    require({p.name for p in raw.iterdir()}=={"manifest.json"}|{x+".json" for x in EXPECTED},"unexpected raw artifacts")
    for e in entries:
        require(json.loads((raw/(e["artifact_id"]+".json")).read_text())==e,"request record discrepancy")
        require(e["derived"]["prefix_reuse_source"]=="none","not cold")
        require(e["kind"]==e["artifact_id"].split("-")[-1] and e["finish_reason"] is not None,"request metadata")
        for key in ("prompt_sha256","content_sha256"):
            require(isinstance(e[key],str) and len(e[key])==64 and all(x in "0123456789abcdef" for x in e[key]),"invalid digest")
        for key in ("prompt_tokens","completion_tokens"):
            require(type(e["usage"][key]) is int and e["usage"][key]>0,"invalid token count")
    require(identities(entries)==canonical_identities(),"canonical output identity")
    return entries

def canonical_identities():
    require(sha(CANONICAL_MANIFEST)==CANONICAL_MANIFEST_HASH,
            "historical canonical manifest identity changed")
    m=json.loads(CANONICAL_MANIFEST.read_text())
    return identities(m["entries"])

def native_prefill_timing(entries):
    observed=[]
    for e in entries:
        t=e.get("timings")
        require(isinstance(t,dict),"missing native timing record")
        prefill=t.get("prefill_s")
        ttft=t.get("engine_ttft_s")
        derived=e.get("derived",{})
        decode=derived.get("decode_ms_per_token")
        rate=derived.get("decode_tokens_per_sec")
        total=e.get("client_wall_s")
        require(all(type(v) in (int,float) and math.isfinite(v) and v>=0
                    for v in (prefill,ttft,decode,rate,total)) and
                prefill>0 and rate>0,"invalid native request timing")
        require(t.get("reused_prompt_tokens")==0 and
                t.get("prompt_tokens")==e["usage"]["prompt_tokens"],"timing/cold identity")
        observed.append({"artifact_id":e["artifact_id"],"prefill_s":prefill,
                         "engine_ttft_s":ttft,"prompt_tokens":t["prompt_tokens"],
                         "reused_prompt_tokens":t["reused_prompt_tokens"],
                         "decode_ms_per_token":decode,"decode_tokens_per_sec":rate,
                         "client_wall_s":total})
    return {"scope":"descriptive only; one A/B pair is not performance qualification",
            "requests":observed}

def engine_outcome(path):
    rows=[json.loads(line) for line in path.read_text().splitlines()]
    require(len(rows)>=2 and rows[0]["event"]=="started","missing engine lifecycle")
    pid=rows[0]["pid"]
    require(type(pid) is int and pid>0 and rows[0]["returncode"] is None,"invalid engine start")
    require(all(x["event"]=="closed" and x["pid"]==pid and type(x["returncode"]) is int and x["returncode"]==0 for x in rows[1:]),"engine failure/restart or unresolved shutdown")
    return {"pid":pid,"exit":0,"close_observations":len(rows)-1}

def verify_attempt(path):
    listed=set()
    for line in (path/"SHA256SUMS").read_text().splitlines():
        digest,name=line.split("  ",1)
        target=path/name
        require(Path(name).is_absolute() is False and ".." not in Path(name).parts and name!="SHA256SUMS" and name not in listed,"invalid manifest path")
        require(target.is_file() and sha(target)==digest,"attempt checksum mismatch")
        listed.add(name)
    require(listed=={str(p.relative_to(path)) for p in path.rglob("*") if p.is_file() and p.name!="SHA256SUMS"},"attempt manifest coverage")

def identities(entries):
    return [{k:e[k] for k in ("artifact_id","prompt_sha256","content_sha256","usage","finish_reason")} for e in entries]

def stop_owned(proc,seconds):
    if proc is None: return None
    if proc.poll() is None:
        proc.terminate()
        try: proc.wait(timeout=seconds)
        except subprocess.TimeoutExpired: return None
    return proc.returncode

def execute(campaign, arm, spec, mode):
    with locked(campaign):
        expected,tail=state(campaign,mode)
        require(expected==arm,"wrong arm")
        if tail:
            require(time.time()-tail[-1]["time"]>=spec["cooldown"],"cooldown not met")
        deadline=time.time()+spec["window"] if not tail else tail[0]["time"]+spec["window"]
        require(deadline-time.time()>spec["shutdown"]+1,"insufficient time")
        identity=spec["preflight"]()
        require(deadline-time.time()>spec["shutdown"]+1,"window expired in preflight")
        if tail:
            require(identity==json.loads((campaign/"A"/"identity.json").read_text()),"identity changed between arms")
        attempt=campaign/arm
        attempt.mkdir(mode=0o700)
        raw=attempt/"raw"
        raw.mkdir()
        write_new(attempt/"identity.json",identity)
        if "resources" in spec: write_new(attempt/"resources_pre.json",spec["resources"]())
        write_new(attempt/"commands.json",{"gateway":spec["gateway"],
                  "client":spec["client"]+["--out-dir",str(raw)],
                  "experiment_switches":spec["switches"]})
        append(campaign,{"event":"reserve","arm":arm,"time":time.time()})
        gateway=client=None
        result={"arm":arm,"ok":False,"engine_exit":None}
        env=dict(spec["env"],C31_BENCH_LIFECYCLE=str(attempt/"engine_lifecycle.jsonl"))
        def remaining():
            return max(0,deadline-time.time()-spec["shutdown"])
        try:
            with (attempt/"gateway.log").open("xb") as out, (attempt/"client.log").open("xb") as cout:
                gateway=subprocess.Popen(spec["gateway"],cwd=spec["cwd"],env=env,stdout=out,stderr=subprocess.STDOUT)
                result["gateway_pid"]=gateway.pid
                write_new(attempt/"dispatch.json",{"gateway_pid":gateway.pid,"time":time.time()})
                ready_deadline=time.monotonic()+min(remaining(),spec["ready_timeout"])
                while True:
                    require(gateway.poll() is None,"gateway exited before ready")
                    if spec["ready"](gateway,attempt): break
                    require(time.monotonic()<ready_deadline,"readiness timeout")
                    time.sleep(0.1)
                require(remaining()>0,"window exhausted")
                client=subprocess.Popen(spec["client"]+["--out-dir",str(raw)],cwd=spec["cwd"],env=env,stdout=cout,stderr=subprocess.STDOUT)
                result["client_pid"]=client.pid
                write_new(attempt/"client_dispatch.json",{"client_pid":client.pid,"time":time.time()})
                result["client_exit"]=client.wait(timeout=remaining())
                require(result["client_exit"]==0,"client failed")
                require(gateway.poll() is None,"gateway exited unexpectedly")
                result["gateway_exit"]=stop_owned(gateway,spec["shutdown"])
                require(result["gateway_exit"]==0,"gateway shutdown not verified")
            require(spec["restored"](),"service restoration not verified")
            engine=engine_outcome(attempt/"engine_lifecycle.jsonl")
            result["engine_exit"]=engine["exit"]
            result["engine_pid"]=engine["pid"]
            require(spec.get("postflight",lambda identity:True)(identity),"postflight identity/cache changed")
            entries=manifest(raw,spec["workload_hash"])
            report=diagnostics(attempt/"gateway.log",arm)
            d=None if report is None else report["diagnostics"]
            if arm=="B":
                require(identities(entries)==identities(manifest(campaign/"A"/"raw",spec["workload_hash"])),"output mismatch")
            result["completed_pairs"]=None if d is None else d["completed_pairs"]
            result["classification"]="canonical" if arm=="A" else ("participation_observed" if d["completed_pairs"] else "no_participation")
            result["preparation_cost"]=None if report is None else report["preparation_cost"]
            result["completed_work"]=None if report is None else report["completed_work"]
            result["diagnostics"]=d
            result["native_prefill_timing"]=native_prefill_timing(entries)
            result["performance_qualification"]=False
            result["ok"]=True
        except (Exception,KeyboardInterrupt) as error:
            result["error"]=type(error).__name__+": "+str(error)
        finally:
            if client is not None:
                result["client_exit"]=stop_owned(client, min(5,spec["shutdown"]))
            if gateway is not None:
                # No repeated termination if the normal shutdown already timed out.
                if "gateway_exit" not in result:
                    result["gateway_exit"]=stop_owned(gateway,spec["shutdown"])
            result["restored"]=bool(spec["restored"]())
            if not result["restored"] or result.get("gateway_exit")!=0 or result.get("client_exit")!=0 or result.get("engine_exit")!=0:
                result["ok"]=False
            if "resources" in spec: write_new(attempt/"resources_post.json",spec["resources"]())
            write_new(attempt/"outcome.json",result)
            # Manifest excludes itself, immutable attempt separate from mutable campaign ledger.
            with (attempt/"SHA256SUMS").open("x") as f:
                for p in sorted(attempt.rglob("*")):
                    if p.is_file() and p.name!="SHA256SUMS":
                        f.write(sha(p)+"  "+str(p.relative_to(attempt))+"\n")
                f.flush(); os.fsync(f.fileno())
            append(campaign,{"event":"finish","arm":arm,"time":time.time(),"ok":result["ok"],"outcome_sha":sha(attempt/"outcome.json")})
        return result

def git(*args):
    return subprocess.check_output(["git","-C",str(ROOT),*args],text=True).strip()

def port_free():
    try:
        with socket.socket() as s:
            s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
            s.bind(("127.0.0.1",8001))
        return True
    except OSError: return False

def real_spec(arm,campaign_must_be_absent=False):
    # Only known, fixed configuration; no inherited experiment switches.
    env={k:os.environ[k] for k in ("HOME","PATH","TMPDIR","LANG","LC_ALL") if k in os.environ}
    switches={"COLI_C31_DRY":"1" if arm=="B" else "0",
              "COLI_C31_ACQUIRE":"1" if arm=="B" else "0",
              "COLI_C31_DIAG":"1" if arm=="B" else "0"}
    if arm=="B": switches["COLI_C31_PAIR_POLICY"]="adjacent"
    values={"COLI_ENGINE":str(ENGINE),
            "OMP_NUM_THREADS":"6","Q36_MTP":"0","COLI_LOOKUP":"1","COLI_LOOKUP_DRAFTS":"5",
            "COLI_SPEC_GATE":"1","COLI_PROMPT_CACHE":"0","COLI_KV_SLOTS":"1","COLI_TIMERS":"0","PYTHONPATH":str(ROOT)}
    key=secrets.token_urlsafe(32)
    env.update(values);env.update(switches);env.update(COLI_API_KEY=key,COLIBRI_API_KEY=key)
    def cache_snapshot():
        cache=MODEL/".promptcache"
        return {str(p.relative_to(cache)):sha(p) for p in cache.rglob("*") if p.is_file()}
    def preflight():
        require(len(ENGINE_HASH)==64 and all(c in "0123456789abcdef" for c in ENGINE_HASH),
                "experimental executable hash is not pinned")
        require(env.get("COLI_C31_DRY")==switches["COLI_C31_DRY"] and
                env.get("COLI_C31_ACQUIRE")==switches["COLI_C31_ACQUIRE"] and
                env.get("COLI_C31_PAIR_POLICY")==("adjacent" if arm=="B" else None) and
                env.get("COLI_C31_DIAG")==switches["COLI_C31_DIAG"] and
                "COLI_C31_OPPORTUNITY_OBS" not in env,
                "acquisition switches are not explicit")
        if campaign_must_be_absent:
            require(not CAMPAIGN.exists(),"live campaign already exists; preflight will not alter it")
        for ref,digest in {
            "feature-C30E-CCTV":"0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5",
            "review/C30E-F01-ownership":"9b8a4ad8a7c8f289f21fece444238a43fee6e1d3",
            "exp/pre-c31-05-phase-workers":"2b468176c9ac0368370fbbc700b426a593185887",
        }.items():
            require(git("rev-parse",ref)==digest,"protected ref changed: "+ref)
        require(git("merge-base","--is-ancestor",BASE,"HEAD")=="" ,"authorized baseline missing")
        require(git("branch","--show-current")=="exp/c31-01-cooperative-prefill","wrong branch")
        require(git("rev-parse","HEAD:c/qwen36.c")==ENGINE_SOURCE_BLOB and
                git("hash-object","c/qwen36.c")==ENGINE_SOURCE_BLOB,
                "engine source differs from pinned implementation")
        require(not git("status","--porcelain","--untracked-files=no"),"tracked worktree changes")
        require(ENGINE.is_file() and os.access(ENGINE,os.X_OK),"experimental executable unavailable")
        require(port_free(),"port occupied")
        require(not (Path(tempfile.gettempdir())/"coli-serve-8001.pid").exists(),"existing gateway pidfile")
        require(not (Path(tempfile.gettempdir())/"coli-serve-8001.stop").exists(),"existing stop file")
        for path,digest in ((ENGINE,ENGINE_HASH),(CLIENT,CLIENT_HASH),(WORKLOAD,WORKLOAD_HASH)):
            require(sha(path)==digest,"identity mismatch: "+str(path))
        metadata=MODEL/"gguf.json"
        require(metadata.is_file(),"model identity metadata missing")
        gguf=Path(json.loads(metadata.read_text())["gguf"])
        require(sha(gguf)==GGUF_HASH,"GGUF identity mismatch")
        reference_runner=ROOT/"evidence/C31-01B-R2B/runner.py"
        require(sha(reference_runner)==R2B_RUNNER_HASH,
                "qualified R2B reference runner changed")
        model_files={str(p.relative_to(MODEL)):sha(p) for p in MODEL.iterdir() if p.is_file()}
        cache=MODEL/".promptcache"
        cache_files=cache_snapshot()
        return {"head":git("rev-parse","HEAD"),"engine_source_blob":ENGINE_SOURCE_BLOB,"engine_sha256":ENGINE_HASH,
                "client_sha256":CLIENT_HASH,"workload_sha256":WORKLOAD_HASH,"gguf_sha256":GGUF_HASH,
                "gguf_metadata_sha256":sha(metadata),
                "canonical_manifest_sha256":sha(CANONICAL_MANIFEST),
                "canonical_output_identity":canonical_identities(),
                "model_files":model_files,"cache_files":cache_files,
                "configuration":values,"experiment_switch_matrix":{
                    "A":{"COLI_C31_DRY":"0","COLI_C31_ACQUIRE":"0","COLI_C31_DIAG":"0","COLI_C31_PAIR_POLICY":None},
                    "B":{"COLI_C31_DRY":"1","COLI_C31_ACQUIRE":"1","COLI_C31_DIAG":"1","COLI_C31_PAIR_POLICY":"adjacent"}},
                "future_launch_budget":2,
                "reference_runner_sha256":R2B_RUNNER_HASH,
                "runner_sha256":sha(Path(__file__)),
                "gateway_entry_sha256":sha(Path(__file__).with_name("gateway_entry.py"))}
    def ready(proc,attempt):
        try:
            # Direct owned gateway must hold the listening socket; don't accept another server.
            p=subprocess.run(["/usr/sbin/lsof","-a","-p",str(proc.pid),"-iTCP:8001","-sTCP:LISTEN","-t"],capture_output=True,text=True,timeout=3)
            if p.returncode!=0 or p.stdout.strip()!=str(proc.pid): return False
            with urllib.request.urlopen(urllib.request.Request("http://127.0.0.1:8001/health",headers={"Authorization":"Bearer "+key}),timeout=2) as r:
                return r.status==200
        except (OSError,subprocess.TimeoutExpired): return False
    def resources():
        result={}
        for argv in (["/usr/bin/uptime"],["/usr/bin/vm_stat"],["/usr/sbin/sysctl","vm.swapusage"]):
            try:
                p=subprocess.run(argv,capture_output=True,text=True,timeout=5)
                result[argv[0]]={"exit":p.returncode,"stdout":p.stdout,"stderr":p.stderr}
            except (OSError,subprocess.TimeoutExpired) as e:
                result[argv[0]]={"error":type(e).__name__}
        return result
    return {"gateway":[PYTHON,str(Path(__file__).with_name("gateway_entry.py")),"serve","--model",str(MODEL),"--host","127.0.0.1","--port","8001","--ctx","80000"],
            "client":[PYTHON,str(CLIENT),"--base-url","http://127.0.0.1:8001","--model","qwen3.6-colibri","--order","pattern,natural"],
            "env":env,"switches":switches,"cwd":ROOT,"preflight":preflight,"ready":ready,"restored":port_free,
            "postflight":lambda identity:cache_snapshot()==identity["cache_files"],
            "resources":resources,"window":3600,"shutdown":45,"cooldown":60,"ready_timeout":240,"workload_hash":WORKLOAD_HASH}

def main():
    p=argparse.ArgumentParser()
    p.add_argument("action",choices=["preflight","init","run"])
    p.add_argument("--arm",choices=["A","B"])
    p.add_argument("--owner-approved",action="store_true")
    args=p.parse_args()
    if args.action=="preflight":
        identity=real_spec("A",campaign_must_be_absent=True)["preflight"]()
        print(json.dumps({"preflight":"passed","live_campaign_initialized":False,
                          "launches_consumed":0,"future_launch_budget":2,
                          "identity":identity},indent=2))
        return 0
    require(args.owner_approved,"explicit owner confirmation required")
    if args.action=="init":
        identity=real_spec("A",campaign_must_be_absent=True)["preflight"]()
        CAMPAIGN.parent.mkdir(parents=True,exist_ok=True)
        init(CAMPAIGN,"real")
        print(json.dumps({"initialized":True,"future_launch_budget":2,
                          "launches_consumed":0,"identity":identity},indent=2))
    else:
        require(args.arm is not None,"arm required")
        result=execute(CAMPAIGN,args.arm,real_spec(args.arm),"real")
        print(json.dumps(result,indent=2))
        return 0 if result["ok"] else 1
    return 0
if __name__=="__main__":
    try:
        raise SystemExit(main())
    except (Refusal,OSError,ValueError,subprocess.SubprocessError) as e:
        print("REFUSED:",e)
        raise SystemExit(1)
