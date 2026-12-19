#!/usr/bin/env python3
"""E3B1BR1 supervised-lifecycle fresh-extraction integration (test-side).

Completes the production execution connection using the ACCEPTED supervisor
(`e3b0_campaign.execute_synthetic_arm`) and the ACCEPTED protocol driver
(`run_c30e_cctv_m5b.run_direct`). Fresh extraction participates in the same
supervised execution lifecycle: the session runs inside the supervisor-owned
process lifetime and binds only artifacts produced at that run's extraction
boundary. The accepted historical replay path remains untouched and keeps
its FIXTURE_REPLAY obligations.

Production launch authorization stays disabled: every entry point here is
fail-closed, never creates a production process and never launches a model.
The prepared debugger-bound launch plan is a preparation artifact only; its
end-to-end qualification requires an authorized launch, which this assignment
does not consume.
"""
from __future__ import annotations

import hashlib
import json
import os
import sys
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp                     # noqa: E402  (accepted supervisor)
import e3b1a_production_adapter as adapter       # noqa: E402  (accepted adapter interfaces)
import run_c30e_cctv_m5b as m5b                  # noqa: E402  (accepted protocol driver)
import c30e_cctv_fresh_reader as fresh           # noqa: E402  (E3B1BR1 fresh reader)

FRESH_PLAN_SCHEMA = "c30e.e3b1br1.fresh-supervised-plan/1"
RELEASE_SYMBOL = "c30e_cctv_capture_evidence_release"


# ---------------------------------------------------------------------------
# Supervised-lifecycle fresh observation session
# ---------------------------------------------------------------------------

def fresh_observation_session(*, proc, root, deadline, identity,
                              effective_environment):
    """Fresh-extraction observation session inside the supervisor lifecycle.

    Mirrors the accepted observation session's protocol/accounting stage
    (same bounded stderr collection, same accepted protocol driver, same
    accounting interpretation) and replaces only the evidence stage: the
    extraction directory produced at this supervised run's release boundary
    is sealed as a fresh local extraction and bound by the E3B1BR1 reader.
    Historical replay is never substituted here.
    """
    arm = camp.canonical_arm(identity["arm_id"])
    stderr_state = {"ok": False}

    def collect_stderr():
        total = 0
        try:
            with (root / "stderr.log").open("wb") as fp:
                while True:
                    chunk = os.read(proc.stderr.fileno(), 65536)
                    if not chunk:
                        stderr_state["ok"] = True
                        return
                    if total + len(chunk) > m5b.MAX_PROTOCOL_BYTES:
                        return
                    total += len(chunk)
                    fp.write(chunk)
        finally:
            proc.stderr.close()

    collector = threading.Thread(target=collect_stderr, daemon=True)
    collector.start()
    try:
        rc = m5b.run_direct(root / "protocol", camera=arm["observer"] == "ON",
                            attached_proc=proc, absolute_deadline=deadline,
                            env=effective_environment, prompt=m5b.PROMPT)
    finally:
        collector.join(timeout=max(0, min(1, deadline - time.monotonic())))
    if not stderr_state["ok"]:
        return {"ok": False, "reason": "stderr incomplete or storage bound exceeded"}
    if rc != 0:
        return {"ok": False, "reason": "nonzero process exit"}
    accounting = adapter.parse_e1_accounting((root / "stderr.log").read_text())
    participated = (accounting["positive_cpu_execution"]
                    if arm["compute"] == "CPU_ONLY"
                    else accounting["genuine_metal_registration_and_submission"])
    if not accounting["available"] or not participated:
        return {"ok": False, "reason": "accounting participation unavailable"}
    recorder = {"bound": False, "role": "NONE"}
    if arm["observer"] == "ON":
        extracted = root / "extracted"
        try:
            checksum = adapter.extraction_manifest(extracted, identity,
                                                   role=fresh.FRESH_MANIFEST_ROLE)
        except OSError:
            return {"ok": False, "reason": "fresh extraction evidence absent",
                    "recorder": {"bound": False,
                                 "reason": "extraction directory absent at the release boundary"}}
        recorder = fresh.bind_fresh_evidence(extracted, identity,
                                             extraction_manifest_sha256=checksum,
                                             fixture_authority=fresh.FIXTURE_AUTHORITY)
        if not recorder["bound"]:
            return {"ok": False, "reason": "fresh recorder evidence refused",
                    "recorder": recorder}
    return {"ok": True, "protocol": "ACCEPTED", "accounting": accounting,
            "recorder": recorder, "synthetic_only": True}


# ---------------------------------------------------------------------------
# Deterministic protocol-speaking stand-ins (bounded, model-free)
# ---------------------------------------------------------------------------

_FRESH_STANDIN_SOURCE = r'''
import os, sys, time
from pathlib import Path
sys.path.insert(0, TESTS_DIR_PLACEHOLDER)
import c30e_cctv_fresh_reader as fresh
scenario, arm_id, output = sys.argv[1:]
out = sys.stdout.buffer
def emit(data):
    out.write(data); out.flush()
if scenario == "timeout":
    time.sleep(30)
emit(b"\x01\x01READY\x01\x01\nSTAT 0 0.00 0.0 1.45\n")
header = sys.stdin.buffer.readline().split()
sys.stdin.buffer.read(int(header[3])); sys.stdin.buffer.read(1)
metal = os.environ["COLI_METAL_IQ2_XXS"] == "1"
print("[qwen36 iq2] requested=%d backend_initialized=%d registration_state=%d "
      "confirmed_dispatched_completed_host_matrices=%d eligible_cpu_fallback_completed_matrices=%d "
      "pending_cpu=0 failed_attempt_submission=unknown snapshot=process_cumulative" %
      (metal, metal, metal, 4 if metal else 0, 0 if metal else 4),
      file=sys.stderr, flush=True)
print("[qwen36 c30e-e1-iq2] operations=2 invalid=0 "
      "prefill=GPU:%d/CPU:%d/DISCARDED_GPU:0 decode=GPU:%d/CPU:%d/DISCARDED_GPU:0 "
      "units=output_row_dot_products" % ((4, 0, 4, 0) if metal else (0, 4, 0, 4)),
      file=sys.stderr, flush=True)
if os.environ["C30E_CCTV"] == "1" and scenario != "no_extraction":
    dst = Path(output) / "extracted"
    compute = "METAL_REQUESTED" if metal else "CPU_ONLY"
    corrupt = {"malformed_extraction": "stats_loss",
               "gpu_in_cpu": "gpu_in_cpu"}.get(scenario)
    commands = 3 if scenario == "metal_multi" else (1 if metal else 0)
    fresh.write_bounded_test_fixture(
        dst, compute=compute, gpu_command_count=commands, scenario=scenario,
        seed=(scenario + arm_id).encode(), corrupt=corrupt)
emit(b"ACCEPT 1 12\nDATA 1 1\no\nDATA 1 1\nk\nDONE 1 STAT 2\n")
sys.exit(7 if scenario == "nonzero_exit" else 0)
'''

FRESH_STANDIN_SCENARIOS = ("normal", "metal_multi", "no_extraction",
                           "malformed_extraction", "gpu_in_cpu",
                           "nonzero_exit", "timeout")


def write_fresh_workflow_standin(root, scenario="normal", arm_id="cpu-on"):
    """Deterministic protocol executable with bounded fresh-extraction output.

    The stand-in is not a model or backend substitute. Its extraction output
    is a bounded synthetic model-free control fixture, explicitly labelled as
    such by the reader; it is never production footage.
    """
    if scenario not in FRESH_STANDIN_SCENARIOS:
        raise ValueError(f"unknown fresh stand-in scenario: {scenario}")
    root = Path(root)
    engine = root / "fresh-standin.py"
    source = _FRESH_STANDIN_SOURCE.replace("TESTS_DIR_PLACEHOLDER", repr(str(HERE)))
    engine.write_text("#!" + sys.executable + "\n" + source)
    engine.chmod(0o755)
    return [str(engine), scenario, arm_id, str(root / "observation")]


# ---------------------------------------------------------------------------
# Production entry connection (prepared, fail-closed, never launches)
# ---------------------------------------------------------------------------

def fresh_extraction_interface() -> dict:
    """Toolchain binding for the future authorized fresh-extraction launch."""
    return {
        "reader_module": {"path": "c/tests/c30e_cctv_fresh_reader.py",
                          "sha256": fresh.sha256_file(HERE / "c30e_cctv_fresh_reader.py")},
        "validator_wrapper": {"path": "c/tests/validate_c30e_cctv_fresh.c",
                              "sha256": fresh.sha256_file(HERE / "validate_c30e_cctv_fresh.c")},
        "frozen_validator": {"path": "c/c30e_cctv_validator.c",
                             "sha256": fresh.sha256_file(REPO / "c/c30e_cctv_validator.c")},
        "extraction_mechanism": {"path": "c/tests/m5b_lldb.py",
                                 "sha256": fresh.sha256_file(HERE / "m5b_lldb.py")},
        "release_symbol": RELEASE_SYMBOL,
        "output_contract": "extracted/ under the observation root of the supervised execution",
        "historical_replay_role": "FIXTURE_REPLAY",
        "fresh_role": fresh.FRESH_MANIFEST_ROLE,
        "never_substitutes_for": "fresh computational evidence",
    }


def fresh_production_entry(*, context, authorization_path, key_path) -> dict:
    """Future production entry bound to the fresh-extraction interface.

    Extends the accepted boundary binding with the fresh extraction toolchain
    digest: an externally issued authorization must bind THIS complete digest.
    Even a fully verified authorization never launches here.
    """
    base = adapter.production_boundary_bindings(**context)
    if not base.get("ok"):
        return {"binding": base, "authority_verified": False,
                "authority_reason": None, "may_launch": False,
                "process_created": False, "actual_colibri_model_launches": 0}
    bindings = {**base["bindings"], "fresh_extraction": fresh_extraction_interface()}
    extended = {"ok": True, "bindings": bindings,
                "sha256": hashlib.sha256(adapter.canonical_json(bindings)).hexdigest()}
    authority = adapter.verify_production_authorization(
        authorization_path, key_path, campaign_id=context["campaign_id"],
        arm_id=context["arm_id"], launch_binding=extended)
    return {"binding": extended, "authority_verified": authority["authorized"],
            "authority_reason": authority.get("reason"),
            "may_launch": False, "process_created": False,
            "actual_colibri_model_launches": 0,
            "note": "Prepared future entry. Even verified authority does not launch here."}


def fresh_supervised_plan(*, arm_id, observation_root, engine_path) -> dict:
    """Prepared (never executed) debugger-bound supervised launch plan.

    E3B1BR2 F01 correction: the plan now describes the EXECUTABLE live-pipe
    connection - FIFO pipe endpoints for the inferior stdio (never file
    redirection), mandatory `layout.json` generation for the accepted
    extraction mechanism, attempt-isolated extraction storage, the
    nonce-bound transport environment and the debugger-recorded inferior exit
    status. Building a plan creates no process; execution happens only through
    `e3b1br2_observation_connection.execute_debugger_bound_observation` under
    the accepted supervisor lifecycle and its authority gates.
    """
    import e3b1br2_observation_connection as conn  # lazy: avoids import cycle
    observation_root = Path(observation_root)
    commands = conn.build_command_file(campaign_root=observation_root,
                                       engine_path=engine_path)
    env = adapter.effective_production_environment(arm_id)
    env["M5B_OUT"] = str(observation_root / "extracted")
    env["M5B_BOUNDARY"] = "<attempt-bound release boundary with provenance nonce>"
    env["M5B_NONCE"] = "<attempt provenance nonce>"
    env["M5B_RECORD_DIR"] = "<attempt records directory>"
    env[conn.SCENARIO_ENV] = "normal"
    return {
        "schema": conn.CONNECTION_SCHEMA,
        "arm_id": arm_id,
        "argv": ["lldb", "--batch", "--source", "<command-file>"],
        "command_file_content": commands,
        "environment_keys": sorted(env),
        "release_symbol": conn.RELEASE_SYMBOL,
        "extraction_output": "extracted/ under the attempt-isolated observation root",
        "layout_generation": ("c/tests/m5b_layout.c is compiled and executed during "
                              "campaign preparation; layout.json is written into the "
                              "attempt extraction directory before launch, as the "
                              "accepted extraction mechanism requires"),
        "pipe_transport": ("FIFO live pipe endpoints: the inferior stdio are named "
                           "pipes driven by the accepted protocol driver over live "
                           "bytes (no file redirection)"),
        "exit_status_interpretation": ("the debugger-recorded inferior exit status "
                                       "(lldb --batch itself always exits 0 and is "
                                       "never a substitute)"),
        "executed": False,
        "timing_validity": conn.TIMING_VALIDITY,
        "protocol_note": ("The accepted M5BR2 protocol remains the protocol authority; "
                          "the session drives READY/STAT/ACCEPT/DATA/DONE through the "
                          "accepted run_direct driver on live pipe endpoints."),
        "qualification_note": ("End-to-end qualification of this plan requires an "
                               "authorized execution; the connection itself is "
                               "executable and never grants production authority."),
    }