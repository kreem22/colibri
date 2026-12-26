"""Harmless subprocess fixture; no model, no network, synthetic records."""
import argparse,json,signal,time,sys,os,subprocess
from gateway_entry import install
from pathlib import Path
from runner import EXPECTED,REASONS,WORKLOAD_HASH,canonical_identities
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
        if a.mode=="malformed":
            print('{"kind":"c31_summary",',flush=True)
            sys.exit(0)
        if a.mode not in ("canonical","missing","never_ready"):
            d={"kind":"c31_summary","attempts":3,"completed_pairs":1,"completed_acquisition_pairs":1,"cooperative_groups":2,
               "canonical_after_pair_groups":1,"refused":2,"postdispatch_failures":0,
               "phase":{"prefill":3,"other":0},"nonempty_groups":{"samples":3,"total":3},
               "prefix_widths":{"samples":3},"requested_team_sizes":[3,3],"requested_aggregate":6,
               "preparation":{"ehit_marks":2,"hits":0,"misses":2,"loads":2,
                              "refusals":2,"rollbacks":0,"owned_releases":2,"elapsed_ms":1.0,"timed_attempts":3},
               "pair_selection":{"structural_candidates":4,"selected_samples":3},
               "adjacent_coverage":{"grouped_calls":5,"prefill_calls":4,"unsupported_calls":1,
                                    "without_candidates":1,"with_candidates":3,
                                    "selected_prefix":2,"selected_later":1,
                                    "completed_prefix":1,"completed_later":0},
               "refusal_reasons":{k:0 for k in REASONS}}
            d["refusal_reasons"].update(prefix_width=2)
            if a.mode=="later":
                d["adjacent_coverage"].update(completed_prefix=0,completed_later=1)
            if a.mode=="zero":
                d.update(attempts=0,completed_pairs=0,completed_acquisition_pairs=0,cooperative_groups=0,
                         canonical_after_pair_groups=0,refused=0)
                d["phase"]={"prefill":0,"other":0}
                d["nonempty_groups"]={"samples":0,"total":0}
                d["prefix_widths"]={"samples":0}
                d["pair_selection"]={"structural_candidates":0,"selected_samples":0}
                d["adjacent_coverage"].update(without_candidates=4,with_candidates=0,
                                              selected_prefix=0,selected_later=0,completed_prefix=0)
                d["refusal_reasons"]["prefix_width"]=0
                d["preparation"]={"ehit_marks":0,"hits":0,"misses":0,"loads":0,
                                  "refusals":0,"rollbacks":0,"owned_releases":0,"elapsed_ms":0,"timed_attempts":0}
            if a.mode=="allocation_refusals":
                d.update(attempts=2,completed_pairs=0,completed_acquisition_pairs=0,cooperative_groups=0,
                         canonical_after_pair_groups=0,refused=2)
                d["phase"]={"prefill":2,"other":0}
                d["nonempty_groups"]={"samples":2,"total":2}
                d["prefix_widths"]={"samples":2}
                d["pair_selection"]={"structural_candidates":2,"selected_samples":2}
                d["adjacent_coverage"].update(without_candidates=2,with_candidates=2,
                                              selected_prefix=1,selected_later=1,completed_prefix=0)
                d["preparation"]={"ehit_marks":2,"hits":0,"misses":2,"loads":1,
                                  "refusals":2,"rollbacks":2,"owned_releases":0,"elapsed_ms":1,"timed_attempts":2}
                d["refusal_reasons"]={k:0 for k in REASONS}
                d["refusal_reasons"].update(slot_alloc=1,load_in_flight=1)
            if a.mode=="postfail":
                d.update(completed_pairs=0,completed_acquisition_pairs=0,cooperative_groups=0,
                         canonical_after_pair_groups=0,postdispatch_failures=1)
                d["adjacent_coverage"]["completed_prefix"]=0
            if a.mode=="nan": d["preparation"]["elapsed_ms"]=float("nan")
            if a.mode=="infinity": d["preparation"]["elapsed_ms"]=float("inf")
            if a.mode=="negative_time": d["preparation"]["elapsed_ms"]=-1
            if a.mode=="invalid_coverage": d["adjacent_coverage"]["grouped_calls"]=99
            if a.mode=="invalid_canonical":
                d["canonical_after_pair_groups"]=4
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
    canonical={e["artifact_id"]:e for e in canonical_identities()}
    for name in EXPECTED:
        base=canonical[name]
        e={"artifact_id":name,"kind":name.split("-")[-1],
           "prompt_sha256":base["prompt_sha256"],
           "content_sha256":("c" if a.mode=="mismatch" else base["content_sha256"]),
           "finish_reason":base["finish_reason"],"usage":base["usage"],
           "timings":{"prefill_s":1.25,"engine_ttft_s":1.3,
                      "prompt_tokens":base["usage"]["prompt_tokens"],
                      "reused_prompt_tokens":0},
           "client_wall_s":3.0,
           "derived":{"prefix_reuse_source":"disk" if a.mode=="warm" else "none",
                      "decode_ms_per_token":2.0,"decode_tokens_per_sec":500.0}}
        rows.append(e); (raw/(name+".json")).write_text(json.dumps(e))
    (raw/"manifest.json").write_text(json.dumps({"workload_sha256":WORKLOAD_HASH,"model":"qwen3.6-colibri","order":"pattern,natural","entries":rows}))
