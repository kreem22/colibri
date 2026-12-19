#!/usr/bin/env python3
"""Focused E3B1AR1 authority and integration controls. No model launches."""
import contextlib
import hashlib
import json
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import e3b0_campaign as camp
import e3b1a_production_adapter as adapter
import verify_c30e_cctv_m5br1 as accepted

HEALTHY = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 100,
           "disk_free_gib": 20, "concurrent_large_model_risk": False, "process_discovery_status": "ok"}


@contextlib.contextmanager
def campaign(root, scenario="timeout"):
    command = adapter.write_workflow_standin(root, scenario)
    key, engine, model, tok = (root/n for n in ("key", "engine", "m.gguf", "tokenizer.json"))
    for path in (key, engine, model, tok): path.write_text("fixture")
    engine.chmod(0o755)
    revision = camp.actual_implementation_revision()
    ledger = root/"ledger.json"
    camp.provision_campaign(ledger_path=ledger, lock_path=root/"lock", campaign_id="focused",
        key_path=key, implementation_revision=revision, synthetic_child_path=command[0],
        synthetic_child_command=command, engine_executable_path=engine)
    real = camp.sha256_file
    def hashes(path):
        if Path(path) == model: return camp.APPROVED_MODEL_SHA256
        if Path(path) == tok: return camp.APPROVED_TOKENIZER_SHA256
        return real(path)
    def run(arm="cpu-on", **kwargs):
        params = dict(authorization_path=root/"ledger.authorization.json", key_path=key,
            arm_id=arm, command=command, campaign_id="focused", implementation_revision=revision,
            engine_executable=engine, model_gguf=model, tokenizer=tok,
            observation_session=adapter.observation_session, observation_root=root/("observation" if arm=="cpu-on" else "next"),
            resource_probe=lambda: HEALTHY, runtime_probe=lambda: HEALTHY, deadline_seconds=0.3,
            graceful_seconds=0.2, forced_cleanup_seconds=0.3, monitor_interval=0.02)
        params.update(kwargs)
        return camp.execute_synthetic_arm(**params)
    with patch.object(camp, "sha256_file", hashes):
        yield run, ledger


def accounting_domains():
    base = {"requested":"0", "backend_initialized":"0", "registration_state":"0",
            "confirmed_dispatched_completed_host_matrices":"0",
            "eligible_cpu_fallback_completed_matrices":"0", "snapshot":"process_cumulative"}
    count = 0
    for field in base:
        if field == "snapshot": continue
        for invalid in ("-1", "NaN", "inf", "true", "false", "garbage", str(2**64)):
            fields = {**base, field:invalid}
            result = adapter.parse_e1_accounting("[qwen36 iq2] " + " ".join(f"{k}={v}" for k,v in fields.items()))
            assert not result["available"], (field, invalid)
            assert not result["positive_cpu_execution"]
            assert not result["absence_of_unintended_metal"]
            assert not result["genuine_metal_registration_and_submission"]
            count += 1
    for field in ("requested", "backend_initialized", "registration_state",
                  "confirmed_dispatched_completed_host_matrices"):
        fields = {k:v for k,v in base.items() if k != field}
        result = adapter.parse_e1_accounting("[qwen36 iq2] " + " ".join(f"{k}={v}" for k,v in fields.items()))
        assert not result["absence_of_iq2_metal"]
    return {"invalid_values_rejected": count, "missing_not_zero": True}


def accounting_scope():
    report = "[qwen36 c30e-e1-iq2] operations=1 invalid=0 prefill=GPU:0/CPU:4/DISCARDED_GPU:0 units=output_row_dot_products"
    result = adapter.parse_e1_accounting(report + "\n" + report.replace("operations=1", "operations=2"))
    assert result["positive_cpu_execution"] and len(result["observations"]) == 2
    assert result["scope"] == "process_cumulative" and not result["request_delta_available"]
    assert not result["absence_of_unintended_metal"]
    assert result["observations"][0]["phases"]["prefill"]["CPU"] == 4
    assert not adapter.parse_e1_accounting(report + "\n" + report.replace("CPU:4", "CPU:3"))["available"]
    assert not adapter.parse_e1_accounting(report.replace("CPU:4", "CPU:-1"))["available"]
    historical = adapter.REPLAY_SOURCE/"stderr.log"
    parsed = adapter.parse_e1_accounting(historical.read_text())
    assert parsed["available"] and len(parsed["observations"]) >= 2, parsed
    assert parsed["observations"][-1]["kind"] == "lifecycle_accounting"
    assert parsed["observations"][-1]["phases"]["decode"]["CONSUMED"] > 0
    return {"cumulative_not_summed_or_relabelled": True, "historical_M5BR2_phases_parsed": True,
            "whole_request_metal_absence": "UNAVAILABLE"}


IDENTITY = {"campaign_id":"focused", "arm_id":"metal-on", "attempt_id":"one", "request_id":1}

def copy_artifacts(root):
    for name in adapter.EXTRACTION_FILES:
        shutil.copyfile(adapter.REPLAY_SOURCE/name, root/name)

def verify(root, *, identity=IDENTITY, role="FIXTURE_REPLAY"):
    digest = adapter.extraction_manifest(root, IDENTITY, role=role)
    return adapter.bind_observer_evidence({"directory":root},
        {"expected_identity":identity, "extraction_manifest_sha256":digest,
         "validator_verdict":"PASS", "settlement_status":"SETTLED"})


def recorder_authority():
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        copy_artifacts(root)
        good = verify(root)
        assert good["bound"] and good["validator_verdict"] == "INDETERMINATE", good
        assert good["unqualified_dimensions"] == 9 and not good["complete"]
        assert good["bounded_counts"]["admitted_events"] == 889
        for key, value in (("campaign_id","other"), ("arm_id","cpu-off"),
                           ("attempt_id","two"), ("request_id",2)):
            assert not verify(root, identity={**IDENTITY,key:value})["bound"]
        digest = adapter.extraction_manifest(root, IDENTITY, role="FIXTURE_REPLAY")
        (root/"events.bin").write_bytes(b"")
        assert not adapter.bind_observer_evidence({"directory":root},
            {"expected_identity":IDENTITY,"extraction_manifest_sha256":digest})["bound"]
        for name in adapter.EXTRACTION_FILES:
            copy_artifacts(root)
            (root/name).unlink()
            try:
                rejected = verify(root)
            except FileNotFoundError:
                rejected = {"bound":False}
            assert not rejected["bound"]
    return {"real_artifacts_verified": True, "caller_labels_ignored": True,
            "identities_and_missing_or_substituted_artifacts_refused": True,
            "classification":"INDETERMINATE", "unqualified_dimensions":9}


def recorder_reconciliation():
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        for field, value in (("event_count",888), ("events_drained",888), ("emission_attempts",888),
                             ("aggregate_allocation_bound",-1), ("cleanup_failed",1),
                             ("final_snapshot_available",0), ("request_sequence",2),
                             ("snapshot_run_id_hex","0"*32)):
            copy_artifacts(root)
            meta = json.loads((root/"metadata.json").read_text()); meta[field] = value
            (root/"metadata.json").write_text(json.dumps(meta))
            assert not verify(root, role="LOCAL_EXTRACTION")["bound"], field
        copy_artifacts(root)
        stats = bytearray((root/"stats.bin").read_bytes())
        struct.pack_into("=Q",stats,12*8,888)
        (root/"stats.bin").write_bytes(stats)
        assert not verify(root,role="LOCAL_EXTRACTION")["bound"]
        copy_artifacts(root)
        events = bytearray((root/"events.bin").read_bytes())
        # Break a source-plan task ID while preserving file size and statistics.
        struct.pack_into("=Q",events,7*512+72,999)
        (root/"events.bin").write_bytes(events)
        assert not verify(root,role="LOCAL_EXTRACTION")["bound"]
    return {"resealed_metadata_stats_and_task_substitution_rejected": True,
            "frozen_validator_executed_not_log_trusted": True}


def accepted_fixture_verification():
    fixture_root = adapter.REPLAY_SOURCE.parent/"model-free-extraction-r5"
    result = accepted.inspect(fixture_root/"extracted", fixture_root/"fixture")
    assert result["event_count"] == 17 and result["fixture_frozen_validator"] == "COMPLETE_FOR_PROFILE"
    return {"accepted_17_event_extraction_verified":True}


def pair():
    stderr = "[qwen36 iq2] requested=0 snapshot=process_cumulative"
    base = {"load_seconds":1, "ttft_seconds":1, "request_seconds":1,
        "decode_tokens_per_second":2, "peak_rss_bytes":100, "generated_token_count":2,
        "generated_bytes":b"ok", "generated_bytes_sha256":hashlib.sha256(b"ok").hexdigest(),
        "accounting_stderr":stderr, "e1_accounting_digest":hashlib.sha256(
            adapter.canonical_json(adapter.parse_e1_accounting(stderr)["observations"])).hexdigest(),
        "workload_sha256":"c"*64, "model_sha256":"d"*64, "configuration_sha256":"e"*64,
        "source_revision":"f"*40, "capture_allocation_bytes":0, "lost_events":0,
        "capture_observation_source":"NON_RECORDER", "cleanup_status":"VERIFIED"}
    return {**base,"arm_id":"cpu-off"}, {**base,"arm_id":"cpu-on"}


def comparisons_domains():
    controls = 0
    fields = {"load_seconds":"load_seconds", "ttft_seconds":"ttft_seconds",
        "request_seconds":"request_seconds", "decode_tokens_per_second":"decode_throughput_loss",
        "peak_rss_bytes":"peak_rss_overhead", "generated_token_count":"generated_count_equality",
        "capture_allocation_bytes":"capture_allocation", "lost_events":"capture_loss"}
    for field, metric in fields.items():
        for value in (-1, float("nan"), float("inf"), -float("inf"), True, 10**400):
            off, on = pair(); on[field] = value
            status = adapter.compare_within_path(off,on)["comparisons"][metric]["status"]
            assert status not in ("PASS","OBSERVED"), (field,value,status)
            controls += 1
    off,on = pair(); off["load_seconds"]=0
    assert adapter.compare_within_path(off,on)["comparisons"]["load_seconds"]["status"]=="UNAVAILABLE"
    off,on = pair()
    for r in (off,on): r["generated_bytes_sha256"]="a"*64
    assert adapter.compare_within_path(off,on)["comparisons"]["output_byte_equality"]["status"]=="UNAVAILABLE"
    return {"invalid_measurements_or_counts_rejected":controls,"zero_denominator_unavailable":True}


def comparisons_identity():
    off,on = pair()
    on["generated_bytes"]=b"no"; on["generated_bytes_sha256"]=hashlib.sha256(b"no").hexdigest()
    assert adapter.compare_within_path(off,on)["comparisons"]["output_byte_equality"]["status"]=="MISMATCH"
    for field,value in (("arm_id","metal-on"), ("arm_id","cpu-off"), ("workload_sha256","0"*64),
                        ("model_sha256","0"*64), ("configuration_sha256","0"*64), ("source_revision","0"*40)):
        off,on = pair(); on[field]=value
        assert all(c["status"]=="MISMATCH" for c in adapter.compare_within_path(off,on)["comparisons"].values())
    off,on=pair(); off.pop("model_sha256")
    assert all(c["status"]=="UNAVAILABLE" for c in adapter.compare_within_path(off,on)["comparisons"].values())
    off,on=pair(); off.pop("capture_observation_source")
    assert adapter.compare_within_path(off,on)["comparisons"]["capture_loss"]["status"]=="UNAVAILABLE"
    return {"mismatch_distinct_from_unavailable":True,"OFF_recorder_facts_not_invented":True}


def timeout_and_failed_stop_persistence():
    outcomes = []
    for inject in (False,True):
        with tempfile.TemporaryDirectory() as td, campaign(Path(td)) as (run,ledger):
            if inject:
                with patch.object(camp,"stop_campaign",side_effect=OSError("injected")):
                    first=run()
            else:
                first=run()
            second=run("metal-off")
            data=json.loads(ledger.read_text())
            assert first["status"]==("BLOCKED" if inject else "TIMEOUT"), first
            assert not first["publication"]["allowed"] and first["cleanup_verified"]
            assert not second["process_created"] and second["status"]=="BLOCKED"
            assert data["campaign_stop"] and len(data["attempts"])==1
            if inject: assert data["attempts"][0]["status"]=="RESERVED"
            outcomes.append({"first":first["status"],"next":"BLOCKED","stop_persisted":True})
    return outcomes


def cleanup_discovery_and_budget():
    for rc,stdout in ((1,""),(0,""),(0,"bad"),(0,"123 x")):
        with patch.object(camp.subprocess,"run",return_value=subprocess.CompletedProcess([],rc,stdout,"")):
            assert camp._group_members(123) is None
    proc=subprocess.Popen(["/bin/sleep","30"],start_new_session=True)
    real=camp._group_members
    seen=[]
    def delayed(pgid, timeout=5):
        seen.append(timeout)
        time.sleep(min(timeout,0.3))
        return None
    start=time.monotonic()
    with patch.object(camp,"_group_members",delayed):
        result=camp.stop_child_group(proc,immediate=True,graceful_seconds=0.1,forced_cleanup_seconds=0.1)
    elapsed=time.monotonic()-start
    assert not result["ok"] and result["surviving_owned"] is None
    assert elapsed<0.4 and all(t<=0.2 for t in seen), (elapsed,seen)
    assert real(proc.pid)==[]
    return {"discovery_failure_stays_unknown":True,"elapsed_seconds":elapsed,
            "remaining_cleanup_budget_passed_to_probes":True}


def production_boundary():
    with tempfile.TemporaryDirectory() as td:
        root=Path(td); state=root/"state"; state.mkdir()
        exe,backend,model,tok,key,ledger=(root/n for n in ("engine","backend.o","m.gguf","tokenizer.json","key","ledger.json"))
        for p in (exe,backend,model,tok,key): p.write_text("fixture")
        exe.chmod(0o755)
        ledger.write_text(json.dumps({"schema":"c30e.e3b0.campaign-ledger/2","campaign_id":"future","max_attempts":4,"attempts":[]}))
        real=camp.sha256_file
        def hashes(p):
            if Path(p)==exe: return camp.APPROVED_EXECUTABLE_SHA256
            if Path(p)==model: return camp.APPROVED_MODEL_SHA256
            if Path(p)==tok: return camp.APPROVED_TOKENIZER_SHA256
            return real(p)
        context=dict(campaign_id="future",arm_id="cpu-on",executable=exe,backend_object=backend,
                     model_gguf=model,tokenizer=tok,runtime_state=state,ledger_path=ledger)
        with patch.object(camp,"sha256_file",hashes):
            binding=adapter.production_boundary_bindings(**context)
            assert binding["ok"],binding
            record={"schema":adapter.PRODUCTION_AUTH_SCHEMA,"authority":"PRODUCTION","launch_authorized":True,
                "campaign_id":"future","arm":"cpu-on","implementation_revision":camp.actual_implementation_revision(),
                "engine_sha256":camp.APPROVED_EXECUTABLE_SHA256,"model_sha256":camp.APPROVED_MODEL_SHA256,
                "tokenizer_sha256":camp.APPROVED_TOKENIZER_SHA256,"model_launch_budget_remaining":4,
                "launch_binding_sha256":binding["sha256"]}
            record["signature"]=adapter.sign_production_authorization(record,key.read_bytes())
            auth=root/"auth.json";auth.write_text(json.dumps(record))
            good=adapter.verify_production_launch_boundary(context=context,authorization_path=auth,key_path=key)
            assert good["authority_verified"] and not good["may_launch"] and not good["process_created"]
            backend.write_text("substituted backend")
            bad=adapter.verify_production_launch_boundary(context=context,authorization_path=auth,key_path=key)
            assert not bad["authority_verified"]
            (state/"persistent_state").write_text("not fresh")
            assert not adapter.production_boundary_bindings(**context)["ok"]
    return {"standin_boundary_bound":True,"backend_substitution_and_nonfresh_state_refused":True,
            "production_process_creation_exposed":False}


def main():
    results={}
    for fn in (accounting_domains,accounting_scope,recorder_authority,recorder_reconciliation,
               accepted_fixture_verification,comparisons_domains,comparisons_identity,
               timeout_and_failed_stop_persistence,cleanup_discovery_and_budget,production_boundary):
        try: results[fn.__name__]={"passed":True,"detail":fn()}
        except Exception as exc:
            import traceback
            results[fn.__name__]={"passed":False,"error":str(exc),"traceback":traceback.format_exc()}
    result={"controls":results,"count":len(results),"passed":sum(v["passed"] for v in results.values()),
            "actual_colibri_model_launches":0}
    print(json.dumps(result,indent=2))
    return 0 if result["count"]==result["passed"] else 1

if __name__=="__main__": raise SystemExit(main())
