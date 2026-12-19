#!/usr/bin/env python3
"""Read-only baseline/fixed defect reproductions; synthetic children only."""
import json
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(sys.argv[1]).resolve() / "c/tests") if len(sys.argv) > 1
                else str(Path(__file__).resolve().parent))
import e3b0_campaign as camp
import e3b1a_production_adapter as adapter

findings = {}
def observe(name, value):
    findings[name] = bool(value)

prefix = "[qwen36 iq2] requested=0 backend_initialized=0 registration_state=0 "
observe("F01_missing_GPU_counter_claims_absence",
        adapter.parse_e1_accounting(prefix + "snapshot=process_cumulative")["absence_of_unintended_metal"])
observe("F02_negative_CPU_counter_claims_execution", adapter.parse_e1_accounting(
    prefix + "eligible_cpu_fallback_completed_matrices=-1")["positive_cpu_execution"])
observe("F03_invalid_Boolean_claims_GPU", adapter.parse_e1_accounting(
    "[qwen36 iq2] requested=garbage backend_initialized=garbage registration_state=1 "
    "confirmed_dispatched_completed_host_matrices=4")["genuine_metal_registration_and_submission"])
observe("F04_empty_evidence_PASS_labels", adapter.bind_observer_evidence(
    {}, {"extraction_manifest_sha256": "a"*64, "extraction_status": "PASS",
         "validator_verdict": "PASS", "settlement_status": "SETTLED"})["bound"])
off = {"load_seconds": 1, "peak_rss_bytes": 100, "capture_allocation_bytes": -1}
on = {"load_seconds": -1, "peak_rss_bytes": -100, "capture_allocation_bytes": -2}
comparisons = adapter.compare_within_path(off, on)["comparisons"]
for field in ("load_seconds", "peak_rss_overhead", "capture_allocation"):
    observe("F05_" + field + "_invalid_PASS", comparisons[field]["status"] == "PASS")

healthy = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 100,
           "disk_free_gib": 20, "concurrent_large_model_risk": False, "process_discovery_status": "ok"}
with tempfile.TemporaryDirectory() as td:
    root = Path(td)
    key, engine, model, tok = (root/n for n in ("key", "engine", "m.gguf", "tokenizer.json"))
    for p in (key, engine, model, tok): p.write_text("fixture")
    engine.chmod(0o755)
    revision = camp.actual_implementation_revision()
    ledger = root/"ledger.json"
    camp.provision_campaign(ledger_path=ledger, lock_path=root/"lock", campaign_id="repro",
        key_path=key, implementation_revision=revision, synthetic_child_path="/bin/sleep",
        synthetic_child_command=["/bin/sleep", "30"], engine_executable_path=engine)
    real = camp.sha256_file
    def hashes(p):
        if Path(p) == model: return camp.APPROVED_MODEL_SHA256
        if Path(p) == tok: return camp.APPROVED_TOKENIZER_SHA256
        return real(p)
    camp.sha256_file = hashes
    try:
        def run(arm):
            return camp.execute_synthetic_arm(authorization_path=root/"ledger.authorization.json",
                key_path=key, arm_id=arm, command=["/bin/sleep", "30"], campaign_id="repro",
                implementation_revision=revision, engine_executable=engine, model_gguf=model,
                tokenizer=tok, resource_probe=lambda: healthy, runtime_probe=lambda: healthy,
                deadline_seconds=0.2, graceful_seconds=0.1, forced_cleanup_seconds=0.2)
        first, second = run("cpu-off"), run("cpu-on")
        assert first["status"] == "TIMEOUT", first
        observe("F06_timeout_allows_next_arm", second["process_created"])
    finally:
        camp.sha256_file = real
print(json.dumps({"findings": findings, "reproduced": sum(findings.values()),
                  "count": len(findings), "actual_colibri_model_launches": 0}, indent=2))
