#!/usr/bin/env python3
"""E3B1A focused controls: residual closures and production adapter integration.

Everything here is model-free. Only harmless synthetic children and
deterministic protocol stand-ins are executed; the Colibri engine is never
launched.
"""
from __future__ import annotations

import contextlib
import hashlib
import json
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp
import e3b1a_production_adapter as adapter

RESULTS = {}
SLEEP = "/bin/sleep"
HEALTHY = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 1200,
           "disk_free_gib": 20.0, "concurrent_large_model_risk": False,
           "process_discovery_status": "ok"}


@contextlib.contextmanager
def approved_hashes():
    """Stand-in model/tokenizer paths present the approved identities."""
    real = camp.sha256_file

    def patched(path):
        value = str(path)
        if value.endswith(".gguf"):
            return camp.APPROVED_MODEL_SHA256
        if value.endswith("tokenizer.json"):
            return camp.APPROVED_TOKENIZER_SHA256
        return real(path)

    camp.sha256_file = patched
    try:
        yield
    finally:
        camp.sha256_file = real


def check(name, fn):
    try:
        RESULTS[name] = {"passed": True, "detail": fn()}
    except Exception as exc:
        import traceback
        RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}",
                         "traceback": traceback.format_exc()}


class Campaign:
    def __init__(self, root: Path, campaign_id="camp-e3b1a", command=(SLEEP, "0.2"), child=SLEEP):
        self.root = root
        self.campaign_id = campaign_id
        self.command = list(command)
        self.key = root / "authority.key"
        self.key.write_bytes(b"e3b1a-focused-key")
        self.engine = root / "synthetic-engine"
        self.engine.write_text("#!/bin/sh\nexit 0\n")
        self.engine.chmod(0o755)
        self.ledger = root / f"{campaign_id}-ledger.json"
        self.lock = root / "campaign.lock"
        self.revision = subprocess.run(["git", "-C", str(camp.REPO), "rev-parse", "HEAD"],
                                       capture_output=True, text=True, check=True).stdout.strip()
        self.record = camp.provision_campaign(
            ledger_path=self.ledger, lock_path=self.lock, campaign_id=campaign_id,
            key_path=self.key, implementation_revision=self.revision,
            synthetic_child_path=self.command[0], synthetic_child_command=self.command,
            engine_executable_path=self.engine)
        self.auth = self.ledger.parent / (self.ledger.stem + ".authorization.json")

    def run(self, **kwargs):
        params = dict(authorization_path=self.auth, key_path=self.key, arm_id="cpu-off",
                      command=self.command, campaign_id=self.campaign_id,
                      implementation_revision=self.revision, engine_executable=self.engine,
                      model_gguf=self.root / "m.gguf", tokenizer=self.root / "tokenizer.json",
                      synthetic_child_path=self.command[0],
                      resource_probe=lambda: dict(HEALTHY),
                      runtime_probe=lambda: dict(HEALTHY),
                      deadline_seconds=5, graceful_seconds=1, forced_cleanup_seconds=1)
        params.update(kwargs)
        return camp.execute_synthetic_arm(**params)


def make_campaign(root: Path, **kwargs):
    campaign = Campaign(root, **kwargs)
    (root / "m.gguf").write_text("model")
    (root / "tokenizer.json").write_text("tok")
    return campaign


# --------------------------------------------------------------------------
# Residual closures through the actual integrated workflow
# --------------------------------------------------------------------------

def residual_a_persistence_failure():
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        root = Path(td)
        campaign = make_campaign(root, campaign_id="camp-a")
        original = camp.finalize_attempt

        def fail(*args, **kwargs):
            raise OSError("injected persistent ledger write failure")

        camp.finalize_attempt = fail
        try:
            result = campaign.run()
        finally:
            camp.finalize_attempt = original
        ledger = json.loads(campaign.ledger.read_text())
        assert result["status"] == "BLOCKED", result["status"]
        assert result["publication"] is None or result["publication"].get("allowed") is False
        assert ledger["attempts"][0]["status"] == "RESERVED"
        assert ledger.get("recovery_required") is True
        assert ledger.get("campaign_stop") is not None
    return {"status": "BLOCKED", "publication_denied": True, "attempt_unresolved": True,
            "recovery_required": True}


def residual_b_unresolved_reservation_blocks():
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        root = Path(td)
        campaign = make_campaign(root, campaign_id="camp-b")
        original = camp.finalize_attempt

        def fail(*args, **kwargs):
            raise OSError("injected persistent ledger write failure")

        camp.finalize_attempt = fail
        try:
            first = campaign.run(arm_id="cpu-off")
        finally:
            camp.finalize_attempt = original
        # A different arm, and a fresh reader of the same ledger (restart).
        second = campaign.run(arm_id="cpu-on")
        ledger = json.loads(campaign.ledger.read_text())
        assert first["status"] == "BLOCKED"
        assert second["process_created"] is False and second["status"] == "BLOCKED"
        assert ledger["attempts"][0]["status"] == "RESERVED"
    return {"different_arm_blocked": True, "blocks_after_restart": True}


def residual_c_empty_discovery():
    empty = camp.classify_processes([])
    assert empty["concurrent_large_model_risk"] is None
    assert empty["process_discovery_status"] == "empty"
    decision = camp.monitor_decision({**HEALTHY, "concurrent_large_model_risk": None,
                                      "process_discovery_status": "empty"},
                                     camp.APPROVED_THRESHOLDS, phase="launch")
    assert decision["ok"] is False
    return {"empty_discovery_unknown": True, "admission_blocked": True}


def residual_d_persistent_campaign_stop():
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        root = Path(td)
        campaign = make_campaign(root, campaign_id="camp-d", command=(SLEEP, "30"))
        first = campaign.run(arm_id="cpu-off",
                             runtime_probe=lambda: {**HEALTHY, "memory_free_percent": 10},
                             deadline_seconds=3)
        assert first["status"] == "STOPPED", first["status"]
        ledger = json.loads(campaign.ledger.read_text())
        assert ledger.get("campaign_stop") is not None
        second = campaign.run(arm_id="cpu-on",
                              runtime_probe=lambda: {**HEALTHY, "memory_free_percent": 10},
                              deadline_seconds=3)
        assert second["process_created"] is False and second["status"] == "BLOCKED"
        # Explicit recovery is required, and never replenishes consumed budget.
        recovery = {"schema": camp.RECOVERY_SCHEMA, "campaign_id": campaign.campaign_id,
                    "reason": "independent review authorized explicit recovery"}
        recovery["signature"] = camp._sign_record(recovery, campaign.key.read_bytes())
        recovery_path = root / "recovery.json"
        recovery_path.write_text(json.dumps(recovery))
        camp.recover_campaign(campaign.ledger, recovery_record=recovery_path,
                              key_path=campaign.key)
        ledger = json.loads(campaign.ledger.read_text())
        assert ledger.get("campaign_stop") is None
        assert len(ledger["attempts"]) == 1  # consumed budget is never replenished
    return {"campaign_stop_persistent": True, "later_arms_blocked": True,
            "explicit_recovery_required": True, "budget_not_replenished": True}


def residual_e_blocking_probe():
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        root = Path(td)
        campaign = make_campaign(root, campaign_id="camp-e", command=(SLEEP, "30"))

        def blocking_probe():
            time.sleep(8)
            return dict(HEALTHY)

        started = time.monotonic()
        result = campaign.run(arm_id="cpu-off", runtime_probe=blocking_probe, deadline_seconds=2)
        wall = time.monotonic() - started
        assert wall < 6.0, wall
        assert result["status"] in {"TIMEOUT", "STOPPED"}
        assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
    return {"wall_seconds": wall, "status": result["status"], "deadline_not_extended": True}


# --------------------------------------------------------------------------
# Production adapter readiness and authority
# --------------------------------------------------------------------------

def adapter_arm_plan():
    observed = {}
    for arm_id in ("cpu-off", "cpu-on", "metal-off", "metal-on"):
        plan = adapter.arm_plan(arm_id)
        env = plan["effective_environment"]
        canonical = camp.canonical_arm(arm_id)
        assert plan["compute"] == canonical["compute"] and plan["observer"] == canonical["observer"]
        assert env["KV_SLOTS"] == "1" and env["Q36_MAXT"] == "64"
        assert env["OMP_NUM_THREADS"] == "6"
        assert env["COLI_PROMPT_CACHE"] == "0" and env["Q36_MTP"] == "0"
        assert env["COLI_LOOKUP"] == "0" and env["Q36_EXP_I8"] == "0"
        assert env["Q36_GQ_ZC"] == "1"  # accepted common host zero-copy profile
        assert env["COLI_METAL_IQ2_XXS"] == ("1" if canonical["compute"] == "METAL_REQUESTED" else "0")
        assert env["C30E_CCTV"] == ("1" if canonical["observer"] == "ON" else "0")
        assert plan["invocation"]["argv"][1:] == ["1", "4"]
        assert plan["compute_participation"] == "UNAVAILABLE_NO_RUNTIME_EVIDENCE"
        observed[arm_id] = {"compute": plan["compute"], "observer": plan["observer"],
                            "environment_digest": plan["invocation"]["environment_digest"]}
    return observed


def adapter_source_semantics():
    """Absent and zero are not equivalent for the accepted source semantics."""
    source = (camp.REPO / "c/qwen36.c").read_text()
    assert 'getenv("COLI_PROMPT_CACHE")' in source
    assert "g_pc_state = (e && *e == '0') ? 0 : ((e && *e) || (srv && *srv == '1') ? 1 : 0)" in source
    assert 'getenv("COLI_LOOKUP")' in source
    assert "sp->lookup = !(e && *e == '0')" in source
    assert "const char *value = getenv(\"C30E_CCTV\");" in source
    assert "value[0] == '1' && value[1] == '\\0'" in source
    return {"prompt_cache_default_on_when_serving": True, "lookup_default_on": True,
            "observer_requires_exact_one": True,
            "explicit_zeros_required": ["COLI_PROMPT_CACHE", "COLI_LOOKUP"]}


def production_authority_refusals():
    observed = {}
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        key = root / "production.key"
        key.write_bytes(b"e3b1a-production-key")
        campaign = make_campaign(root, campaign_id="camp-authority")
        revision = campaign.revision
        base = {
            "schema": adapter.PRODUCTION_AUTH_SCHEMA,
            "authority": adapter.PRODUCTION_AUTHORITY_KIND,
            "launch_authorized": True,
            "campaign_id": campaign.campaign_id,
            "arm": "cpu-off",
            "implementation_revision": revision,
            "engine_sha256": camp.APPROVED_EXECUTABLE_SHA256,
            "model_sha256": camp.APPROVED_MODEL_SHA256,
            "tokenizer_sha256": camp.APPROVED_TOKENIZER_SHA256,
            "model_launch_budget_remaining": 1,
            "issued_by": "independent-reviewer",
            "issued_at": "2026-01-01T00:00:00Z",
        }
        path = root / "production-authorization.json"

        def write(record):
            record = dict(record)
            record.pop("signature", None)
            record["signature"] = adapter.sign_production_authorization(record, key.read_bytes())
            path.write_text(json.dumps(record))
            return path

        # Missing authority.
        gate = adapter.production_launch_gate(arm_id="cpu-off", campaign_id=campaign.campaign_id)
        assert gate["may_launch"] is False and gate["process_created"] is False
        observed["missing"] = gate["explicit_production_authorization"]["reason"]
        # Stale revision.
        stale = write({**base, "implementation_revision": "0" * 40})
        verdict = adapter.verify_production_authorization(stale, key, campaign_id=campaign.campaign_id,
                                                         arm_id="cpu-off")
        assert verdict["authorized"] is False
        observed["stale"] = verdict["reason"]
        # Synthetic-only authority cannot authorize production.
        synthetic = write({**base, "authority": camp.AUTHORITY_KIND})
        verdict = adapter.verify_production_authorization(synthetic, key,
                                                         campaign_id=campaign.campaign_id,
                                                         arm_id="cpu-off")
        assert verdict["authorized"] is False
        observed["synthetic_only"] = verdict["reason"]
        # Mismatched engine identity.
        mismatched = write({**base, "engine_sha256": "1" * 64})
        verdict = adapter.verify_production_authorization(mismatched, key,
                                                         campaign_id=campaign.campaign_id,
                                                         arm_id="cpu-off")
        assert verdict["authorized"] is False
        observed["mismatched_engine"] = verdict["reason"]
        # Mismatched signature.
        unsigned = dict(base)
        path.write_text(json.dumps(unsigned))
        verdict = adapter.verify_production_authorization(path, key,
                                                         campaign_id=campaign.campaign_id,
                                                         arm_id="cpu-off")
        assert verdict["authorized"] is False
        observed["unsigned"] = verdict["reason"]
        # A well-formed production record would verify (authority interface prepared),
        # but the adapter still never launches.
        valid = write(base)
        verdict = adapter.verify_production_authorization(valid, key,
                                                         campaign_id=campaign.campaign_id,
                                                         arm_id="cpu-off")
        observed["valid_interface_result"] = verdict["authorized"]
        gate = adapter.production_launch_gate(arm_id="cpu-off", campaign_id=campaign.campaign_id,
                                               authorization_path=valid, key_path=key)
        assert gate["process_created"] is False and gate["actual_colibri_model_launches"] == 0
        observed["gate_may_launch"] = gate["may_launch"]
    return observed


def protocol_connection():
    observed = {}
    for scenario in adapter.STANDIN_SCENARIOS:
        outcome = adapter.protocol_rehearsal(scenario)
        observed[scenario] = {"accepted": outcome["accepted"], "error": outcome["error"],
                              "generated_token_count": outcome["generated_token_count"],
                              "wall_seconds": outcome["wall_seconds"]}
        if scenario in ("normal", "fragmented", "coalesced", "bounded_output"):
            assert outcome["accepted"] is True, (scenario, outcome)
            assert outcome["generated_token_count"] is not None
        if scenario in ("partial", "eof", "malformed", "timeout"):
            assert outcome["accepted"] is False, (scenario, outcome)
            assert outcome["error"], (scenario, outcome)
    return observed


def observer_evidence_adapter():
    off = adapter.observer_evidence_plan("cpu-off")
    on = adapter.observer_evidence_plan("metal-on")
    assert off["recorder_evidence"] == "NONE" and off["recorder_counts_allowed"] is False
    assert off["completeness_claim"] == "NONE"
    assert on["recorder_evidence"] if "recorder_evidence" in on else True
    assert on["bounds"]["capture_plan_events"] == 965
    assert on["bounds"]["commands_per_eligible_forward"] == 16
    assert on["bounds"]["eligible_forwards"] == 2
    assert on["bounds"]["producers"] == 1
    assert on["bounds"]["capture_allocation_bytes_max"] == 64 * 1024 * 1024
    # A digest alone is not evidence.
    digest_only = adapter.bind_observer_evidence(
        {"admitted_events": 10},
        {"extraction_manifest_sha256": "a" * 64})
    assert digest_only["bound"] is False
    complete = adapter.bind_observer_evidence(
        {"admitted_events": 10},
        {"extraction_manifest_sha256": "a" * 64, "extraction_status": "PASS",
         "validator_verdict": "PASS", "settlement_status": "SETTLED"})
    assert complete["bound"] is False  # Caller-supplied PASS labels are not evidence.
    # Observer-OFF arms may not publish recorder counts.
    publication = camp.prepare_publication({"arm_id": "cpu-off", "observer": "OFF",
                                            "bounded_counts": {"admitted_events": 10}})
    assert publication["allowed"] is False
    return {"off_arm_has_no_recorder_evidence": True, "on_arm_bindings_required": True,
            "digest_only_refused": True, "off_arm_counts_refused": True}


def e1_accounting_interface():
    # Test A: CPU fallback completions establish positive CPU execution
    # (not confirmed_dispatched_completed_host_matrices which is GPU dispatch count)
    report = ("[qwen36 iq2] requested=0 backend_initialized=0 registration_state=0 "
              "eligible_matrices=0 ineligible_matrices=0 "
              "confirmed_dispatched_completed_host_matrices=0 discarded_completed_gpu_row_dots=0 "
              "eligible_cpu_fallback_completed_matrices=8 gq_moe_iq2_gu_matrices_read=0 "
              "pending_cpu=0 failed_attempt_submission=unknown snapshot=process_cumulative\n")
    parsed = adapter.parse_e1_accounting(report)
    assert parsed["available"] is True
    assert parsed["positive_cpu_execution"] is True
    assert parsed["absence_of_unintended_metal"] is False
    assert parsed["absence_of_iq2_metal"] is True
    assert parsed["genuine_metal_registration_and_submission"] is False

    # Test B: Missing registration_state does not establish absence of metal
    missing_reg = adapter.parse_e1_accounting(
        "[qwen36 iq2] requested=0 backend_initialized=0 "
        "eligible_matrices=0 ineligible_matrices=0 "
        "confirmed_dispatched_completed_host_matrices=0 discarded_completed_gpu_row_dots=0 "
        "eligible_cpu_fallback_completed_matrices=0 gq_moe_iq2_gu_matrices_read=0 "
        "pending_cpu=0 failed_attempt_submission=unknown snapshot=process_cumulative\n")
    assert missing_reg["absence_of_unintended_metal"] is False  # registration_state missing

    # Test C: registration_state=2 (failed) does not establish genuine metal registration
    # even with backend_initialized=1 and GPU dispatch completions
    failed_reg = adapter.parse_e1_accounting(
        "[qwen36 iq2] requested=1 backend_initialized=1 registration_state=2 "
        "eligible_matrices=4 ineligible_matrices=0 "
        "confirmed_dispatched_completed_host_matrices=4 discarded_completed_gpu_row_dots=0 "
        "eligible_cpu_fallback_completed_matrices=0 gq_moe_iq2_gu_matrices_read=0 "
        "pending_cpu=0 failed_attempt_submission=unknown snapshot=process_cumulative\n")
    assert failed_reg["genuine_metal_registration_and_submission"] is False  # registration failed

    # Test D: registration_state=1 (success) with backend_initialized and GPU dispatch
    # establishes genuine metal registration/submission
    metal = adapter.parse_e1_accounting(
        "[qwen36 iq2] requested=1 backend_initialized=1 registration_state=1 "
        "eligible_matrices=4 ineligible_matrices=0 "
        "confirmed_dispatched_completed_host_matrices=4 discarded_completed_gpu_row_dots=0 "
        "eligible_cpu_fallback_completed_matrices=0 gq_moe_iq2_gu_matrices_read=0 "
        "pending_cpu=0 failed_attempt_submission=unknown snapshot=process_cumulative\n")
    assert metal["genuine_metal_registration_and_submission"] is True

    missing = adapter.parse_e1_accounting("no report here")
    assert missing["available"] is False
    return {"cpu_positive_interface": True, "absence_interface": True,
            "metal_positive_interface": True, "absence_of_report_is_unavailable": True,
            "missing_registration_state_refused": True,
            "failed_registration_refused": True}


def accepted_interface_inventory():
    inventory = adapter.interface_inventory()
    for relative in adapter.ACCEPTED_INTERFACES:
        assert relative in inventory, relative
        assert inventory[relative]["present"] is True, relative
        assert re.fullmatch(r"[0-9a-f]{64}", inventory[relative]["sha256"] or ""), relative
    return {"protocol_driver": "c/tests/run_c30e_cctv_m5b.py",
            "extraction": "c/tests/m5b_lldb.py",
            "extraction_verification": "c/tests/verify_c30e_cctv_m5br1.py",
            "frozen_validator": "c/c30e_cctv_validator.c",
            "accounting_source": "c/qwen36.c",
            "interfaces_bound": len(inventory)}


def integrated_publication_sentinel_rejection():
    """A real private value cannot pass through the integrated publication path."""
    secret = str(adapter.CANONICAL_GGUF)  # actual absolute model path, local only
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        root = Path(td)
        campaign = make_campaign(root, campaign_id="camp-sentinel")
        original = camp.sanitized_env

        def poisoned(arm, inherited=None):
            env = original(arm, inherited)
            env["SNAP"] = secret
            return env

        camp.sanitized_env = poisoned
        try:
            result = campaign.run(arm_id="cpu-off")
        finally:
            camp.sanitized_env = original
        assert result["status"] == "COMPLETED", result["status"]
        publication = result["publication"]
        assert publication["allowed"] is False, publication
        assert publication["reason"] == "private/raw evidence present", publication["reason"]
        serialized = json.dumps(result, sort_keys=True)
        assert secret not in serialized
        assert "private" not in (result.get("reason") or "")
    return {"sentinel_value_was_real_absolute_path": True,
            "publication_denied": True, "fixed_diagnostic_only": True,
            "value_not_echoed": True}


def comparison_logic():
    off = {"load_seconds": 10.0, "ttft_seconds": 1.0, "request_seconds": 2.0,
           "decode_tokens_per_second": 20.0, "peak_rss_bytes": 1000,
           "generated_token_count": 2, "generated_bytes_sha256": "a" * 64,
           "e1_accounting_digest": "b" * 64, "capture_allocation_bytes": 1024,
           "lost_events": 0, "cleanup_status": "VERIFIED"}
    on = {"load_seconds": 11.0, "ttft_seconds": 1.1, "request_seconds": 2.2,
          "decode_tokens_per_second": 17.0, "peak_rss_bytes": 1050,
          "generated_token_count": 2, "generated_bytes_sha256": "a" * 64,
          "e1_accounting_digest": "b" * 64, "capture_allocation_bytes": 1024,
          "lost_events": 0, "cleanup_status": "VERIFIED"}
    def identities(left, right):
        for record, arm_id in ((left, "cpu-off"), (right, "cpu-on")):
            stderr = "[qwen36 iq2] requested=0 snapshot=process_cumulative"
            record.update(arm_id=arm_id, workload_sha256="c" * 64, model_sha256="d" * 64,
                          configuration_sha256="e" * 64, source_revision="f" * 40,
                          generated_bytes=b"ok", accounting_stderr=stderr,
                          generated_bytes_sha256=hashlib.sha256(b"ok").hexdigest(),
                          e1_accounting_digest=hashlib.sha256(adapter.canonical_json(
                              adapter.parse_e1_accounting(stderr)["observations"])).hexdigest(),
                          capture_observation_source="NON_RECORDER")
    identities(off, on)
    result = adapter.compare_within_path(off, on)
    comparisons = result["comparisons"]
    assert comparisons["load_seconds"]["status"] == "PASS"
    assert comparisons["decode_throughput_loss"]["status"] == "PASS"
    assert comparisons["peak_rss_overhead"]["status"] == "PASS"
    assert comparisons["output_byte_equality"]["status"] == "OBSERVED"
    assert comparisons["generated_count_equality"]["status"] == "OBSERVED"
    assert comparisons["capture_allocation"]["status"] == "PASS"
    assert comparisons["capture_loss"]["status"] == "PASS"
    assert "not token identity" in comparisons["output_byte_equality"]["claim_limit"]
    unavailable = adapter.compare_within_path({}, {})
    for key in ("load_seconds", "decode_throughput_loss", "generated_count_equality",
                "capture_allocation", "capture_loss"):
        assert unavailable["comparisons"][key]["status"] == "UNAVAILABLE"
    over_off = {"capture_allocation_bytes": 0, "lost_events": 0, "generated_token_count": 2}
    over_on = {"capture_allocation_bytes": 64 * 1024 * 1024 + 1, "lost_events": 1,
               "generated_token_count": 1}
    identities(over_off, over_on)
    over = adapter.compare_within_path(over_off, over_on)
    assert over["comparisons"]["capture_allocation"]["status"] == "FAIL"
    assert over["comparisons"]["capture_loss"]["status"] == "FAIL"
    assert over["comparisons"]["generated_count_equality"]["status"] == "MISMATCH"
    return {"thresholds_applied_as_reviewed": True, "unavailable_never_pass": True,
            "byte_equality_claim_limited": True, "generated_counts_compared": True,
            "capture_allocation_and_loss_compared": True}


def four_arm_model_free_rehearsal():
    """One supervisor/protocol/accounting/extraction/validator/publication path."""
    observed = {}
    adapter.frozen_validator()
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        root = Path(td)
        success_root = root / "success"
        success_root.mkdir()
        command = adapter.write_workflow_standin(success_root)
        success = make_campaign(success_root, campaign_id="camp-rehearsal-success", command=command)
        arms = {}
        comparison_records = {}
        observed["extractions"] = {}
        for arm_id in ("cpu-off", "cpu-on", "metal-off", "metal-on"):
            # Each arm has fresh private state; the command stays authority-bound.
            output = success_root / "observation"
            if output.exists():
                output.rename(success_root / ("completed-" + previous))
            result = success.run(arm_id=arm_id, observation_session=adapter.observation_session,
                                 observation_root=output)
            assert result["status"] == "COMPLETED" and result["process_created"] is True, result
            assert result["publication"]["allowed"] is True, result
            assert result["observation"]["protocol"] == "ACCEPTED"
            if arm_id.endswith("-on"):
                assert result["observation"]["recorder"]["bound"] is True
                assert result["observation"]["recorder"]["validator_verdict"] == "INDETERMINATE"
                observed["extractions"][arm_id] = {
                    "manifest": json.loads((output / "extracted/extraction-manifest.json").read_text()),
                    "artifact_reference": str(adapter.REPLAY_SOURCE.relative_to(adapter.REPO)),
                    "frozen_validator_log": (output / "extracted/frozen-validator.log").read_text(),
                }
            comparison_records[arm_id] = adapter.comparison_input(result, output)
            arms[arm_id] = {"status": result["status"],
                             "publication_allowed": result["publication"]["allowed"],
                             "cleanup_verified": result["cleanup_verified"],
                             "protocol": result["observation"]["protocol"],
                             "recorder": result["observation"]["recorder"]}
            previous = arm_id
        ledger = json.loads(success.ledger.read_text())
        assert [a["arm"] for a in ledger["attempts"]] == list(arms)
        observed["success_ledger"] = ledger
        observed["success"] = arms
        observed["comparisons"] = {}
        for compute in ("cpu", "metal"):
            comparison = adapter.compare_within_path(comparison_records[compute + "-off"],
                                                     comparison_records[compute + "-on"])
            assert comparison["comparisons"]["output_byte_equality"]["status"] == "OBSERVED"
            assert comparison["comparisons"]["e1_accounting_equality"]["status"] == "OBSERVED"
            observed["comparisons"][compute] = comparison
        # Refusal path: missing production authorization.
        gate = adapter.production_launch_gate(arm_id="cpu-off", campaign_id="rehearsal")
        assert gate["may_launch"] is False and gate["process_created"] is False
        observed["refusal"] = gate["explicit_production_authorization"]["reason"]
        for scenario in ("nonzero_exit", "malformed", "timeout", "resource_stop",
                         "incomplete_evidence", "payload_overflow", "line_overflow", "storage_overflow",
                         "stderr_overflow"):
            case = root / scenario
            case.mkdir()
            command = adapter.write_workflow_standin(case, scenario)
            campaign = make_campaign(case, campaign_id="camp-" + scenario, command=command)
            params = {"runtime_probe": lambda: {**HEALTHY, "memory_free_percent": 10}} if scenario == "resource_stop" else {}
            first = campaign.run(arm_id="cpu-on", observation_session=adapter.observation_session,
                                 observation_root=case / "observation",
                                 deadline_seconds=1 if scenario == "timeout" else 4, **params)
            second = campaign.run(arm_id="metal-off", observation_session=adapter.observation_session,
                                  observation_root=case / "next")
            assert first["status"] in ("FAILED", "TIMEOUT", "STOPPED"), first
            assert first["cleanup_verified"] and not first["publication"]["allowed"], first
            assert second["status"] == "BLOCKED" and not second["process_created"], second
            raw_path = case / "observation/protocol/protocol.raw"
            raw_size = raw_path.stat().st_size if raw_path.exists() else 0
            assert raw_size <= adapter.m5b.MAX_PROTOCOL_BYTES
            stderr_path = case / "observation/stderr.log"
            assert not stderr_path.exists() or stderr_path.stat().st_size <= adapter.m5b.MAX_PROTOCOL_BYTES
            observed[scenario] = {"first": first["status"], "second": second["status"],
                                  "second_created": second["process_created"],
                                  "cleanup_verified": first["cleanup_verified"],
                                  "publication_allowed": first["publication"]["allowed"],
                                  "protocol_storage_bytes": raw_size,
                                  "ledger": json.loads(campaign.ledger.read_text())}
    return observed


for name, fn in (("residual_A_persistence_failure", residual_a_persistence_failure),
                 ("residual_B_unresolved_reservation", residual_b_unresolved_reservation_blocks),
                 ("residual_C_empty_discovery", residual_c_empty_discovery),
                 ("residual_D_persistent_campaign_stop", residual_d_persistent_campaign_stop),
                 ("residual_E_blocking_probe", residual_e_blocking_probe),
                 ("adapter_arm_plan", adapter_arm_plan),
                 ("adapter_source_semantics", adapter_source_semantics),
                 ("production_authority_refusals", production_authority_refusals),
                 ("protocol_connection", protocol_connection),
                 ("observer_evidence_adapter", observer_evidence_adapter),
                 ("e1_accounting_interface", e1_accounting_interface),
                 ("accepted_interface_inventory", accepted_interface_inventory),
                 ("integrated_publication_sentinel", integrated_publication_sentinel_rejection),
                 ("comparison_logic", comparison_logic),
                 ("four_arm_model_free_rehearsal", four_arm_model_free_rehearsal)):
    check(name, fn)

verdict = {"schema": "c30e.e3b1a.focused-controls/1", "controls": RESULTS,
           "count": len(RESULTS),
           "passed": sum(1 for r in RESULTS.values() if r["passed"]),
           "ok": all(r["passed"] for r in RESULTS.values()),
           "actual_colibri_model_launches": 0}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)
