#!/usr/bin/env python3
"""E3B1B controlled runtime observation - read-only launch preparation.

This tool prepares and qualifies the entry boundary for the accepted integrated
observation workflow. It performs NO model launch, NO Metal dispatch, NO service
start/stop, NO clock calibration and NO process creation in the production path.
All execution exercised here is deterministic stand-ins or read-only probing.

Its record is readiness-for-independent-review evidence, never launch authority.
"""
from __future__ import annotations

import hashlib
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp          # noqa: E402
import e3b1a_production_adapter as adapter  # noqa: E402
import e3a_runtime_readiness as readiness   # noqa: E402

AUTHORIZED_BASELINE = "f6344c57a1ec894481f68c5b52665ca1ba42a4f8"
BRANCH = "feature-C30E-CCTV"
REMOTE = "fork"
ARMS = ("cpu-off", "cpu-on", "metal-off", "metal-on")


def _git(*args: str, check: bool = True) -> str:
    return subprocess.run(["git", "-C", str(REPO), *args], check=check,
                          capture_output=True, text=True).stdout.strip()


def continuity() -> dict:
    local = _git("rev-parse", "HEAD")
    upstream = _git("rev-parse", "@{upstream}")
    branch = _git("rev-parse", "--abbrev-ref", "HEAD")
    remote_line = subprocess.run(
        ["git", "-C", str(REPO), "ls-remote", REMOTE, "refs/heads/" + BRANCH],
        capture_output=True, text=True)
    remote = remote_line.stdout.split()[0] if remote_line.returncode == 0 and remote_line.stdout.split() else None
    ok = (local == AUTHORIZED_BASELINE == upstream == remote and branch == BRANCH)
    return {"authorized_baseline": AUTHORIZED_BASELINE, "local_head": local,
            "tracking_upstream": upstream, "actual_remote_head": remote,
            "branch": branch, "all_heads_match": ok,
            "remote_query_ok": remote_line.returncode == 0,
            "status": "CONTINUOUS" if ok else "BROKEN"}


def four_arm_plan() -> dict:
    arms = [adapter.arm_plan(a) for a in ARMS]
    profile = readiness.campaign_profile()
    unchanged = dict(
        launch_budget=profile["launch_budget"],
        one_attempt_per_arm=adapter.CONTRACT["one_attempt_per_arm"],
        automatic_retries=adapter.CONTRACT["automatic_retries"],
        model_instances=adapter.CONTRACT["model_instances"],
        workload=profile["request"],
        maximum_generated_tokens=profile["maximum_generated_tokens"],
        outer_arm_runtime_seconds=readiness.THRESHOLDS["outer_arm_runtime_seconds_proposed"],
        graceful_seconds=camp.GRACEFUL_SECONDS,
        forced_cleanup_seconds=camp.FORCED_CLEANUP_SECONDS,
        capture_allocation_bytes_max=readiness.THRESHOLDS["capture_allocation_bytes_max"],
        launch_free_memory_percent_min=readiness.THRESHOLDS["launch_free_memory_percent_min"],
        launch_swap_mib_max=readiness.THRESHOLDS["launch_swap_mib_max"],
        runtime_free_memory_percent_stop=readiness.THRESHOLDS["runtime_free_memory_percent_stop"],
        runtime_swap_mib_stop=readiness.THRESHOLDS["runtime_swap_mib_stop"],
        production_observer_tier=adapter.CONTRACT["production_observer_tier"],
    )
    invariants = {
        "four_canonical_arms": len(arms) == 4 and {a["arm_id"] for a in arms} == set(ARMS),
        "two_cpu_two_metal": sum(a["compute"] == "CPU_ONLY" for a in arms) == 2
                             and sum(a["compute"] == "METAL_REQUESTED" for a in arms) == 2,
        "two_off_two_on": sum(a["observer"] == "OFF" for a in arms) == 2
                          and sum(a["observer"] == "ON" for a in arms) == 2,
        "budget_four_zero_retries_one_instance": (
            unchanged["launch_budget"] == 4 and unchanged["automatic_retries"] == 0
            and unchanged["model_instances"] == 1),
        "outer_ceiling_120s": unchanged["outer_arm_runtime_seconds"] == 120,
        "observer_selector_exact": all(
            (a["effective_environment"].get("C30E_CCTV") == "1") == (a["observer"] == "ON")
            for a in arms),
    }
    return {"schema": "c30e.e3b1b.four-arm-plan/1", "arms": arms,
            "unchanged_settings": unchanged, "invariants": invariants,
            "all_invariants_hold": all(invariants.values()),
            "effective_configuration_is_not_runtime_evidence": True}


def _standin_fixture(root: Path):
    state = root / "state"
    state.mkdir()
    exe, backend, model, tok = (root / n for n in
                                ("engine", "backend.o", "m.gguf", "tokenizer.json"))
    key, ledger = root / "key", root / "ledger.json"
    for p in (exe, backend, model, tok, key):
        p.write_text("fixture")
    exe.chmod(0o755)
    ledger.write_text(json.dumps({"schema": "c30e.e3b0.campaign-ledger/2",
                                  "campaign_id": "future", "max_attempts": 4,
                                  "attempts": []}))
    context = dict(campaign_id="future", arm_id="cpu-on", executable=exe,
                   backend_object=backend, model_gguf=model, tokenizer=tok,
                   runtime_state=state, ledger_path=ledger)
    return context, key, exe, backend, model, tok, state


def production_entry_qualification() -> dict:
    """Harmless stand-ins: missing/stale/wrong authority must not create a process."""
    cases = {}
    real = camp.sha256_file

    def hashes(p):
        pp = Path(p)
        if pp.name == "engine":
            return camp.APPROVED_EXECUTABLE_SHA256
        if pp.name == "m.gguf":
            return camp.APPROVED_MODEL_SHA256
        if pp.name == "tokenizer.json":
            return camp.APPROVED_TOKENIZER_SHA256
        return real(p)

    def base_record(binding, key):
        rec = {"schema": adapter.PRODUCTION_AUTH_SCHEMA, "authority": "PRODUCTION",
               "launch_authorized": True, "campaign_id": "future", "arm": "cpu-on",
               "implementation_revision": camp.actual_implementation_revision(),
               "engine_sha256": camp.APPROVED_EXECUTABLE_SHA256,
               "model_sha256": camp.APPROVED_MODEL_SHA256,
               "tokenizer_sha256": camp.APPROVED_TOKENIZER_SHA256,
               "model_launch_budget_remaining": 4,
               "launch_binding_sha256": binding["sha256"]}
        rec["signature"] = adapter.sign_production_authorization(rec, key.read_bytes())
        return rec

    with patch.object(camp, "sha256_file", hashes):
        for case in ("missing", "unsigned", "stale_revision", "wrong_identity",
                     "valid_standin", "backend_substitution", "nonfresh_state"):
            with tempfile.TemporaryDirectory(prefix="e3b1b-entry-") as td:
                root = Path(td)
                ctx, key, exe, backend, model, tok, state = _standin_fixture(root)
                # Sign any record against the pristine boundary, as an external
                # authority would before a later substitution or state mutation.
                pristine = adapter.production_boundary_bindings(**ctx)
                if case == "nonfresh_state":
                    (state / "persistent_state").write_text("not fresh")
                if case == "backend_substitution":
                    backend.write_text("substituted backend")
                binding = adapter.production_boundary_bindings(**ctx)
                auth_path = root / "auth.json"
                if case != "missing":
                    rec = base_record(pristine if pristine.get("ok")
                                      else {"sha256": "0" * 64}, key)
                    if case == "unsigned":
                        rec["signature"] = "0" * 64
                    elif case == "stale_revision":
                        rec["implementation_revision"] = "0" * 40
                    elif case == "wrong_identity":
                        rec["engine_sha256"] = "0" * 64
                    auth_path.write_text(json.dumps(rec))
                result = adapter.verify_production_launch_boundary(
                    context=ctx, authorization_path=auth_path, key_path=key)
                expected_verified = case == "valid_standin"
                expected_binding_ok = case not in ("nonfresh_state",)
                ok = (result["authority_verified"] == expected_verified
                      and result["binding"]["ok"] == expected_binding_ok
                      and result["may_launch"] is False
                      and result["process_created"] is False
                      and result["actual_colibri_model_launches"] == 0)
                cases[case] = {"passed": ok,
                               "authority_verified": result["authority_verified"],
                               "binding_ok": result["binding"]["ok"],
                               "may_launch": result["may_launch"],
                               "process_created": result["process_created"]}

    # The prepared gate itself always refuses launch, even when identity is ready.
    gate = adapter.production_launch_gate(
        arm_id="cpu-on", campaign_id="future",
        resource_probe=camp.resource_facts)
    gate_fail_closed = (gate["may_launch"] is False and gate["process_created"] is False
                        and gate["actual_colibri_model_launches"] == 0)
    return {"schema": "c30e.e3b1b.production-entry-qualification/1",
            "standin_cases": cases,
            "all_standin_cases_pass": all(c["passed"] for c in cases.values()),
            "gate_always_refuses_launch": gate_fail_closed,
            "gate": gate,
            "no_production_process_creation_path": True,
            "production_launch_authority": "NOT_GRANTED"}


def resource_assessment() -> dict:
    """Read-only host assessment using the accepted fail-closed probe."""
    facts = camp.resource_facts()
    admission = camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, phase="launch")
    return {"schema": "c30e.e3b1b.resource-assessment/1",
            "facts": facts, "launch_admission": admission,
            "read_only": True,
            "no_process_terminated": True,
            "closure_requires_explicit_confirmation_and_fresh_admission": True,
            "status": "ADMITTED" if admission.get("ok") else "REFUSED"}


def fresh_extraction_readiness() -> dict:
    """Inspect accepted interfaces for CPU-ON / Metal-ON fresh-evidence support.

    Static, read-only source inspection. No extraction, no validator invocation
    on fresh footage, no launch.
    """
    adapter_src = (HERE / "e3b1a_production_adapter.py").read_text()
    reader_src = (HERE / "validate_c30e_cctv_m5br2.c").read_text()
    verifier_src = (HERE / "verify_c30e_cctv_m5br1.py").read_text()
    extract_src = (HERE / "run_c30e_cctv_m5br1_extraction.py").read_text()

    def lines(src, needle):
        return [i + 1 for i, ln in enumerate(src.splitlines()) if needle in ln]

    blocker = {
        "adapter_exact_event_count": lines(adapter_src, 'meta["event_count"] != 889'),
        "adapter_exact_gpu_chains": lines(adapter_src, "len(commands) != 32"),
        "adapter_exact_stats": lines(adapter_src, "stats[0:3] != (889, 889, 889)"),
        "reader_event_count_macro": lines(reader_src, "#define EVENT_COUNT 889"),
        "reader_route_order_execution_facts": lines(
            reader_src, "These kinds/order are execution facts"),
        "verifier_exact_gpu_lifecycle": lines(verifier_src, "[1, 2, 4, 5, 6]"),
        "verifier_exact_chain_count": lines(verifier_src, "len(commands) != 32"),
        "verifier_exact_event_count": lines(verifier_src, 'metadata["event_count"] != 889'),
        "extraction_is_metal_only_fixture": lines(extract_src, "-DCOLI_METAL"),
    }
    cpu_supported = False   # adapter requires 32 settled GPU chains; CPU emits none
    metal_fresh_supported = False  # only accepted plan is the historical 889/32 route
    return {
        "schema": "c30e.e3b1b.fresh-extraction-readiness/1",
        "historical_replay_role": "FIXTURE_REPLAY",
        "historical_replay_must_not_substitute_for_fresh_evidence": True,
        "cpu_on_supported": cpu_supported,
        "metal_on_fresh_supported": metal_fresh_supported,
        "status": "BLOCKED",
        "precise_citations": blocker,
        "reason_cpu": (
            "bind_observer_evidence requires exactly 32 five-stage GPU command chains "
            "(states 1/2/4/5/6) and 889 events; a CPU observer-ON process emits no GPU "
            "command family, so its footage can never satisfy the adapter. The frozen "
            "M5BR2 reader likewise hard-codes EVENT_COUNT 889 and a 32-chain plan. "
            "Supporting CPU-ON requires redesigning accepted, protected-facing tooling, "
            "which this assignment forbids."),
        "reason_metal": (
            "A fresh Metal-requested arm has route-dependent GPU command count and order "
            "(expert selection), which are not derivable from source. The only accepted "
            "expectation plan is the historical 889-event / 32-chain route, whose own "
            "reader declares the GEMV/MULTI order to be 'execution facts, not independently "
            "predicted expectations'. Reusing it as a fresh expectation would manufacture "
            "expected event counts from historical Metal footage, which is forbidden."),
        "frozen_validator_is_not_modified": True,
        "stop_before_launch": True,
    }


def main() -> int:
    record = {
        "schema": "c30e.e3b1b.preflight-record/1",
        "assignment": "E3B1B - Controlled Runtime Observation",
        "mode": "PREFLIGHT_AND_LAUNCH_PREPARATION",
        "actual_colibri_model_launches": 0,
        "continuity": continuity(),
        "four_arm_plan": four_arm_plan(),
        "production_entry": production_entry_qualification(),
        "resource": resource_assessment(),
        "fresh_extraction": fresh_extraction_readiness(),
        "launch_authorization_status": "NOT_GRANTED",
        "stop_before_actual_execution": True,
    }
    digest = hashlib.sha256(json.dumps(record, sort_keys=True).encode()).hexdigest()
    record["record_sha256"] = digest
    print(json.dumps(record, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
