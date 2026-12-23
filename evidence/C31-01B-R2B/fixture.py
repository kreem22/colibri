"""Harmless subprocess fixture; no model, no network, synthetic records."""
import argparse,json,signal,time,sys,os,subprocess
from gateway_entry import install
from pathlib import Path
from runner import EXPECTED,REASONS,WORKLOAD_HASH
p=argparse.ArgumentParser()
p.add_argument("role",choices=["gateway","client"])
p.add_argument("mode")
p.add_argument("--out-dir")
a=p.parse_args()
if a.role=="gateway":
    if a.mode=="early_exit": sys.exit(7)
    class Engine:
        def __init__(self):
            self.process=subprocess.Popen([sys.executable,"-c","import sys; sys.stdin.read(); sys.exit("+("3" if a.mode=="engine_fail" else "0")+")"],stdin=subprocess.PIPE)
        def close(self):
            self.process.stdin.close()
            self.process.wait(timeout=2)
    lifecycle=Path(os.environ["C31_BENCH_LIFECYCLE"])
    lifecycle.touch(exist_ok=False)
    install(Engine,lifecycle)
    engine=Engine()
    def end(*_):
        engine.close()
        if a.mode not in ("canonical","missing","never_ready"):
            d={"kind":"c31_summary","attempts":3,"completed_pairs":1,"cooperative_groups":2,
               "canonical_after_pair_groups":1,"refused":2,"postdispatch_failures":0,
               "phase":{"prefill":2,"other":1},"nonempty_groups":{"samples":3},
               "prefix_widths":{"samples":3},"requested_team_sizes":[3,3],"requested_aggregate":6,
               "refusal_reasons":{k:0 for k in REASONS}}
            d["refusal_reasons"].update(phase=1,prefix_width=1)
            if a.mode=="zero":
                d.update(completed_pairs=0,cooperative_groups=0,refused=3)
                d["refusal_reasons"]["prefix_width"]=2
            if a.mode=="invalid": d["cooperative_groups"]=9
            print(json.dumps(d),flush=True)
            if a.mode=="duplicate": print(json.dumps(d),flush=True)
        sys.exit(8 if a.mode=="shutdown_fail" else 0)
    signal.signal(signal.SIGTERM,end)
    if a.mode!="never_ready": print("READY",flush=True)
    while True: time.sleep(.05)
else:
    if a.mode=="client_fail": sys.exit(9)
    raw=Path(a.out_dir)
    rows=[]
    for name in EXPECTED:
        e={"artifact_id":name,"kind":name.split("-")[-1],"prompt_sha256":"a"*64,
           "content_sha256":("c" if a.mode=="mismatch" else "b")*64,
           "finish_reason":"length","usage":{"prompt_tokens":5,"completion_tokens":3},
           "derived":{"prefix_reuse_source":"disk" if a.mode=="warm" else "none"}}
        rows.append(e); (raw/(name+".json")).write_text(json.dumps(e))
    (raw/"manifest.json").write_text(json.dumps({"workload_sha256":WORKLOAD_HASH,"model":"qwen3.6-colibri","order":"pattern,natural","entries":rows}))
