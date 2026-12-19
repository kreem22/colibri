#!/usr/bin/env python3
"""E3B1A production observation adapter (model-free preparation only).

The adapter prepares the four canonical E3 arms against the accepted Colibri
production interfaces and the qualified E3 campaign infrastructure. It never
launches the Colibri engine: the production launch authority is an
externally issued, HMAC-bound record that does not exist in this assignment,
and the adapter exposes no production process-creation path at all.

Accepted interfaces reused (read-only):
  * c/tests/run_c30e_cctv_m5b.py        - accepted M5BR2 protocol session
  * c/tests/m5b_lldb.py                - accepted finalized-evidence extraction
  * c/tests/verify_c30e_cctv_m5br1.py  - accepted extraction verification
  * c/c30e_cctv_validator.c            - frozen observer validator
  * c/qwen36.c E1 accounting report     - accepted accounting evidence
"""
from __future__ import annotations

import contextlib
import hashlib
import hmac
import io
import json
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp  # noqa: E402
import run_c30e_cctv_m5b as m5b  # noqa: E402  (accepted M5BR2 protocol)

PRODUCTION_AUTH_SCHEMA = "c30e.e3b1a.production-authorization/1"
PRODUCTION_AUTHORITY_KIND = "PRODUCTION"
CANONICAL_MODEL_DIR = (Path.home() / ".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/"
                       "Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri")
CANONICAL_GGUF = CANONICAL_MODEL_DIR.with_suffix(".gguf")
CANONICAL_TOKENIZER = CANONICAL_MODEL_DIR / "tokenizer.json"
ENGINE = REPO / "c/qwen36"

# Accepted E3 common workload (binding campaign contract).
CONTRACT = {
    "model_instances": 1,
    "kv_slots": 1,
    "context_tokens": 64,
    "max_generated_tokens": 2,
    "temperature": 0,
    "top_p": 1,
    "omp_workers": 6,
    "production_observer_tier": "BASELINE",
    "launch_budget": 4,
    "one_attempt_per_arm": True,
    "automatic_retries": 0,
}

# Diagnostic screening thresholds already reviewed in the E3 contract. They are
# applied as-is; no tolerance is invented here.
DIAGNOSTIC_THRESHOLDS = {
    "load_on_off_ratio_max": 1.25,
    "ttft_on_off_ratio_max": 1.25,
    "request_on_off_ratio_max": 1.25,
    "decode_throughput_loss_fraction_max": 0.20,
    "peak_rss_overhead_fraction_max": 0.10,
    "capture_allocation_bytes_max": 64 * 1024 * 1024,
    "capture_loss_events_max": 0,
}

ACCEPTED_INTERFACES = (
    "c/tests/run_c30e_cctv_m5b.py",
    "c/tests/m5b_lldb.py",
    "c/tests/verify_c30e_cctv_m5br1.py",
    "c/tests/validate_c30e_cctv_m5br2.c",
    "c/c30e_cctv_validator.c",
    "c/c30e_cctv_observer.c",
    "c/c30e_cctv_capture.c",
    "c/qwen36.c",
)


def sha256_file(path) -> str:
    return camp.sha256_file(path)


def canonical_json(obj) -> bytes:
    return camp.canonical_json(obj)


# --------------------------------------------------------------------------
# Arm preparation
# --------------------------------------------------------------------------

def effective_production_environment(arm_id, *, model_dir=CANONICAL_MODEL_DIR) -> dict:
    """Effective production environment for one canonical arm.

    The accepted source semantics are honoured explicitly: `COLI_PROMPT_CACHE`
    and `COLI_LOOKUP` default to *on* when serving, so they are set to "0"
    rather than left absent; `C30E_CCTV` is enabled only by the exact value
    "1"; `Q36_MTP` and `Q36_EXP_I8` are enabled only by the exact value "1".
    """
    env = camp.sanitized_env(arm_id)
    env["SNAP"] = str(model_dir)
    env["SERVE"] = "1"
    env["KV_SLOTS"] = str(CONTRACT["kv_slots"])
    env["Q36_MAXT"] = str(CONTRACT["context_tokens"])
    env["OMP_NUM_THREADS"] = str(CONTRACT["omp_workers"])
    env["COLI_PROMPT_CACHE"] = "0"
    env["Q36_MTP"] = "0"
    env["COLI_LOOKUP"] = "0"
    env["Q36_EXP_I8"] = "0"
    return env


def production_invocation(arm_id) -> dict:
    """Invocation template bound to the accepted M5BR2 production driver."""
    env = effective_production_environment(arm_id)
    argv = [str(ENGINE), "1", "4"]
    return {
        "arm_id": arm_id,
        "argv": argv,
        "cwd": "c",
        "environment_digest": hashlib.sha256(canonical_json(env)).hexdigest(),
        "environment_keys": sorted(env),
        "absolute_paths_published": False,
        "invocation_fingerprint": camp.invocation_fingerprint(argv),
    }


def readiness_bindings(arm_id) -> dict:
    """Executable, model, tokenizer, backend object, source and runtime state."""
    revision = camp.actual_implementation_revision()
    engine_present = ENGINE.is_file()
    engine_hash = sha256_file(ENGINE) if engine_present else None
    model_present = CANONICAL_GGUF.is_file()
    tokenizer_present = CANONICAL_TOKENIZER.is_file()
    backend_object = REPO / "c/backend_metal.o"
    backend_present = backend_object.is_file()
    bindings = {
        "arm_id": arm_id,
        "source_revision": revision,
        "source_revision_valid": camp.parse_revision(revision),
        "engine": {"present": engine_present,
                   "sha256": engine_hash,
                   "matches_approved_identity": engine_hash == camp.APPROVED_EXECUTABLE_SHA256
                   if engine_hash else None,
                   "path_published": False},
        "model_gguf": {"present": model_present,
                       "sha256": sha256_file(CANONICAL_GGUF) if model_present else None,
                       "matches_approved_identity": (sha256_file(CANONICAL_GGUF)
                                                      == camp.APPROVED_MODEL_SHA256)
                       if model_present else None,
                       "path_published": False},
        "tokenizer": {"present": tokenizer_present,
                      "sha256": sha256_file(CANONICAL_TOKENIZER) if tokenizer_present else None,
                      "matches_approved_identity": (sha256_file(CANONICAL_TOKENIZER)
                                                     == camp.APPROVED_TOKENIZER_SHA256)
                      if tokenizer_present else None,
                      "path_published": False},
        "backend_object": {"present": backend_present,
                           "sha256": sha256_file(backend_object) if backend_present else None,
                           "gap": None if backend_present else
                           "accepted build object c/backend_metal.o is absent; it is produced by "
                           "the M5BR1 extraction build and must be bound at launch time"},
        "isolated_runtime_state": {"required": True,
                                   "prepared": False,
                                   "note": "per-arm isolated runtime state directory is "
                                           "allocated by the campaign wrapper at launch time; "
                                           "no persistent user state is modified"},
        "contract": CONTRACT,
    }
    return bindings


def arm_plan(arm_id) -> dict:
    canonical = camp.canonical_arm(arm_id)
    env = effective_production_environment(arm_id)
    return {
        "schema": "c30e.e3b1a.arm-plan/1",
        "arm_id": canonical["id"],
        "compute": canonical["compute"],
        "observer": canonical["observer"],
        "effective_environment": env,
        "invocation": production_invocation(arm_id),
        "bindings": readiness_bindings(arm_id),
        "compute_participation": "UNAVAILABLE_NO_RUNTIME_EVIDENCE",
        "observer_evidence_expectation": ("accepted extraction + settlement + frozen validator"
                                          if canonical["observer"] == "ON"
                                          else "no recorder evidence; no completeness claim"),
    }


# --------------------------------------------------------------------------
# Production authorization interface (prepared, never issued here)
# --------------------------------------------------------------------------

def sign_production_authorization(record: dict, key: bytes) -> str:
    payload = {k: v for k, v in record.items() if k != "signature"}
    return hmac.new(key, canonical_json(payload), hashlib.sha256).hexdigest()


def verify_production_authorization(path, key_path, *, campaign_id, arm_id,
                                    implementation_revision=None) -> dict:
    """Verify an externally issued production launch authorization.

    Missing, stale, synthetic-only or mismatched authority is refused. This
    function never launches anything; it only decides whether an *externally
    issued* record would authorize a future launch.
    """
    try:
        record = json.loads(Path(path).read_text())
    except Exception as exc:
        return {"authorized": False, "reason": f"authorization record unreadable: {type(exc).__name__}"}
    if not isinstance(record, dict) or record.get("schema") != PRODUCTION_AUTH_SCHEMA:
        return {"authorized": False, "reason": "authorization schema invalid"}
    if record.get("authority") != PRODUCTION_AUTHORITY_KIND:
        return {"authorized": False, "reason": "authorization is not production authority"}
    if record.get("launch_authorized") is not True:
        return {"authorized": False, "reason": "authorization does not grant launch"}
    try:
        key = Path(key_path).read_bytes()
    except Exception:
        return {"authorized": False, "reason": "authorization key unavailable"}
    if not hmac.compare_digest(sign_production_authorization(record, key),
                               str(record.get("signature", ""))):
        return {"authorized": False, "reason": "authorization signature invalid"}
    if record.get("campaign_id") != campaign_id:
        return {"authorized": False, "reason": "authorization campaign identity mismatch"}
    if record.get("arm") != arm_id:
        return {"authorized": False, "reason": "authorization arm mismatch"}
    actual = camp.actual_implementation_revision()
    if implementation_revision and implementation_revision != actual:
        return {"authorized": False, "reason": "authorization is stale for the checked-out revision"}
    if record.get("implementation_revision") != actual:
        return {"authorized": False, "reason": "authorization implementation revision is stale"}
    if record.get("engine_sha256") != camp.APPROVED_EXECUTABLE_SHA256:
        return {"authorized": False, "reason": "authorization engine identity mismatch"}
    if record.get("model_sha256") != camp.APPROVED_MODEL_SHA256:
        return {"authorized": False, "reason": "authorization model identity mismatch"}
    if record.get("tokenizer_sha256") != camp.APPROVED_TOKENIZER_SHA256:
        return {"authorized": False, "reason": "authorization tokenizer identity mismatch"}
    remaining = record.get("model_launch_budget_remaining")
    if not isinstance(remaining, int) or isinstance(remaining, bool) or remaining <= 0:
        return {"authorized": False, "reason": "authorization carries no remaining launch budget"}
    return {"authorized": True, "reason": None, "record": record}


def production_launch_gate(*, arm_id, campaign_id, authorization_path=None, key_path=None,
                           resource_probe=None) -> dict:
    """Production readiness and authority summary. Never creates a process."""
    plan = arm_plan(arm_id)
    bindings = plan["bindings"]
    identity_ready = bool(bindings["engine"]["matches_approved_identity"]
                          and bindings["model_gguf"]["matches_approved_identity"]
                          and bindings["tokenizer"]["matches_approved_identity"]
                          and bindings["source_revision_valid"])
    probe = resource_probe or camp.resource_facts
    facts = probe()
    admission = camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, phase="launch")
    authority = {"authorized": False, "reason": "no production launch authorization supplied"}
    if authorization_path and key_path:
        authority = verify_production_authorization(
            authorization_path, key_path, campaign_id=campaign_id, arm_id=arm_id)
    return {
        "schema": "c30e.e3b1a.production-launch-gate/1",
        "arm_id": arm_id,
        "adapter_readiness": "READY" if identity_ready else "NOT_READY",
        "identity_ready": identity_ready,
        "fresh_host_admission": {"ok": admission.get("ok"), "reason": admission.get("reason")},
        "explicit_production_authorization": {"authorized": authority.get("authorized"),
                                              "reason": authority.get("reason")},
        "may_launch": False,
        "process_created": False,
        "actual_colibri_model_launches": 0,
        "note": "Production launch authority is NOT GRANTED. This gate never creates a process.",
    }


# --------------------------------------------------------------------------
# Protocol connection (accepted M5BR2 implementation, deterministic stand-ins)
# --------------------------------------------------------------------------

STANDIN_SCENARIOS = ("normal", "fragmented", "coalesced", "partial", "eof",
                     "malformed", "timeout", "bounded_output")

_STANDIN_SOURCE = r'''
#!/usr/bin/env python3
import os, sys, time
scenario = os.environ["STANDIN_SCENARIO"]
out = sys.stdout.buffer
def emit(data, delay=0.0):
    out.write(data); out.flush()
    if delay: time.sleep(delay)
if scenario == "eof":
    os._exit(0)
if scenario == "timeout":
    time.sleep(30)
if scenario == "partial":
    emit(b"\x01\x01READY\x01\x01\n")
    emit(b"STAT 0 0.00 0.0 1.45\n")
    sys.exit(0)
emit(b"\x01\x01READY\x01\x01\nSTAT 0 0.00 0.0 1.45\n")
header = sys.stdin.buffer.readline()
parts = header.split()
length = int(parts[3])
sys.stdin.buffer.read(length); sys.stdin.buffer.read(1)
if scenario == "malformed":
    emit(b"ACCEPT 2 12\n"); time.sleep(0.2); sys.exit(0)
if scenario == "fragmented":
    for chunk in (b"ACCEPT 1 12\n", b"DATA 1 2\n", b"ok", b"\n", b"DONE 1 STAT 2 0.632 0.0 1.45 12 1 decode_engine_tokens=1\n"):
        emit(chunk, 0.01)
elif scenario == "coalesced":
    emit(b"ACCEPT 1 12\nDATA 1 2\nok\nDONE 1 STAT 2 0.632 0.0 1.45 12 1 decode_engine_tokens=1\n")
elif scenario == "bounded_output":
    body = b"z" * 200000
    emit(b"ACCEPT 1 12\nDATA 1 " + str(len(body)).encode() + b"\n" + body + b"\n"
         b"DONE 1 STAT 2 0.632 0.0 1.45 12 1 decode_engine_tokens=1\n")
else:
    emit(b"ACCEPT 1 12\nDATA 1 2\nok\nDONE 1 STAT 2 0.632 0.0 1.45 12 1 decode_engine_tokens=1\n")
time.sleep(0.05)
'''


def protocol_rehearsal(scenario, out_root=None) -> dict:
    """Drive the accepted M5BR2 protocol implementation with a stand-in engine.

    The stand-in never loads a model. Raw protocol bytes stay inside the local
    temporary boundary; only derived results are returned.
    """
    if scenario not in STANDIN_SCENARIOS:
        raise ValueError(f"unknown protocol scenario: {scenario}")
    root = Path(out_root or tempfile.mkdtemp(prefix="e3b1a-protocol-"))
    root.mkdir(parents=True, exist_ok=True)
    engine = root / "standin-engine.py"
    engine.write_text(_STANDIN_SOURCE.lstrip("\n"))
    engine.chmod(0o755)
    env = effective_production_environment("cpu-off")
    env["STANDIN_SCENARIO"] = scenario
    out = root / f"session-{scenario}"
    started = time.monotonic()
    outcome = {"scenario": scenario, "accepted": False, "error": None,
               "generated_token_count": None, "ready": False,
               "load_seconds": None, "ttft_seconds": None, "request_seconds": None,
               "wall_seconds": None, "raw_artifacts_local_only": True}
    try:
        # The accepted driver prints its raw session result; keep that inside
        # the local boundary and publish only derived facts.
        with contextlib.redirect_stdout(io.StringIO()):
            m5b.run_direct(out, camera=False, load_timeout=3, request_timeout=3, exit_timeout=3,
                           engine=engine, env=env, prompt=b"e3b1a stand-in prompt")
        outcome["accepted"] = True
    except BaseException as exc:  # noqa: BLE001 - failure is the observation
        outcome["error"] = type(exc).__name__
    outcome["wall_seconds"] = time.monotonic() - started
    result_file = out / "result.json"
    if result_file.is_file():
        try:
            result = json.loads(result_file.read_text())
            outcome["ready"] = bool(result.get("ready"))
            outcome["generated_token_count"] = result.get("generated_token_count")
            outcome["load_seconds"] = result.get("load_seconds")
            outcome["ttft_seconds"] = result.get("ttft_seconds")
            outcome["request_seconds"] = result.get("request_seconds")
        except Exception:
            outcome["error"] = outcome["error"] or "result_unreadable"
    return outcome


# --------------------------------------------------------------------------
# Observer evidence adapter
# --------------------------------------------------------------------------

def interface_inventory() -> dict:
    inventory = {}
    for relative in ACCEPTED_INTERFACES:
        path = REPO / relative
        inventory[relative] = {
            "present": path.is_file(),
            "sha256": sha256_file(path) if path.is_file() else None,
        }
    return inventory


_E1_FIELD_RE = re.compile(r"([A-Za-z0-9_]+)=([^\s]+)")


def parse_e1_accounting(stderr_text) -> dict:
    """Parse the accepted E1 accounting report line from engine stderr.

    The accepted report is the source-supported interface for operation-level
    accounting and fallback/refusal evidence. Absence of the report leaves
    every fact unavailable; nothing is inferred.
    """
    if not isinstance(stderr_text, str) or "[qwen36 iq2]" not in stderr_text:
        return {"available": False, "reason": "accepted E1 accounting report absent"}
    line = next((l for l in stderr_text.splitlines() if "[qwen36 iq2]" in l), "")
    fields = dict(_E1_FIELD_RE.findall(line))

    def as_int(name):
        value = fields.get(name)
        try:
            return int(value)
        except (TypeError, ValueError):
            return None

    def as_bool(name):
        value = fields.get(name)
        if value is None:
            return None
        return value not in ("0", "false", "no")

    requested = as_bool("requested")
    backend_initialized = as_bool("backend_initialized")
    confirmed_gpu = as_int("confirmed_dispatched_completed_host_matrices")
    cpu_fallback = as_int("eligible_cpu_fallback_completed_matrices")
    registration_state = fields.get("registration_state")
    # Registration state values: 0 = not attempted/not needed, 1 = success, 2 = failure
    # Missing registration_state leaves metal participation unknown
    return {
        "available": True,
        "requested": requested,
        "backend_initialized": backend_initialized,
        "registration_state": registration_state,
        "confirmed_dispatched_completed_host_matrices": confirmed_gpu,
        "eligible_cpu_fallback_completed_matrices": cpu_fallback,
        "pending_cpu": fields.get("pending_cpu"),
        "failed_attempt_submission": fields.get("failed_attempt_submission"),
        # CPU execution is established only by actual CPU fallback completions,
        # not by GPU dispatch completions (confirmed_dispatched_completed_host_matrices)
        "positive_cpu_execution": bool(cpu_fallback),
        # Absence of unintended metal requires: no request, no backend init,
        # no GPU dispatch completions, and registration_state=0 (not just missing)
        "absence_of_unintended_metal": (requested is False
                                        and backend_initialized is False
                                        and (confirmed_gpu or 0) == 0
                                        and registration_state == "0"),
        # Genuine metal registration requires: backend initialized,
        # registration_state=1 (SUCCESS), and GPU dispatch completions
        "genuine_metal_registration_and_submission": (backend_initialized is True
                                                      and registration_state == "1"
                                                      and bool(confirmed_gpu)),
        "note": "Participation is derived from the accepted accounting report only; "
                "requested flags alone never establish participation. "
                "Missing counters are not zero counters; registration_state='0' is required "
                "to establish absence of metal registration.",
    }


def observer_evidence_plan(arm_id) -> dict:
    canonical = camp.canonical_arm(arm_id)
    if canonical["observer"] == "OFF":
        return {
            "schema": "c30e.e3b1a.observer-evidence-plan/1",
            "arm_id": canonical["id"],
            "observer": "OFF",
            "recorder_evidence": "NONE",
            "recorder_counts_allowed": False,
            "completeness_claim": "NONE",
            "publication_note": "Observer-OFF arms publish no recorder-derived counts and make "
                                "no completeness claim.",
        }
    return {
        "schema": "c30e.e3b1a.observer-evidence-plan/1",
        "arm_id": canonical["id"],
        "observer": "ON",
        "steps": [
            {"step": "finalized-evidence extraction",
             "interface": "c/tests/m5b_lldb.py (accepted LLDB dump callback)"},
            {"step": "extraction verification",
             "interface": "c/tests/verify_c30e_cctv_m5br1.py"},
            {"step": "frozen validator invocation",
             "interface": "c/tests/validate_c30e_cctv_m5br2.c + c/c30e_cctv_validator.c"},
            {"step": "settlement reconciliation",
             "interface": "campaign ledger attempt finalization + capture manifest"},
        ],
        "required_bindings": ["extraction_manifest_sha256", "capture_bytes", "admitted_events",
                              "lost_events", "validator_verdict", "settlement_status"],
        "bounds": {"capture_plan_events": 965, "commands_per_eligible_forward": 16,
                   "eligible_forwards": 2, "producers": 1,
                   "capture_allocation_bytes_max": 64 * 1024 * 1024},
        "expectation_limitations": [
            "Recorder facts require verified extraction and validator evidence; a digest alone "
            "is not evidence.",
            "Expectations describe the accepted plan; they do not assert runtime completeness "
            "before an authorized runtime arm.",
        ],
    }


def bind_observer_evidence(evidence, verification) -> dict:
    """Bind recorder-derived facts to verified extraction and validator evidence."""
    if not isinstance(evidence, dict) or not isinstance(verification, dict):
        return {"bound": False, "reason": "evidence and verification must be mappings"}
    required = ("extraction_manifest_sha256", "validator_verdict", "settlement_status")
    missing = [name for name in required if not verification.get(name)]
    if missing:
        return {"bound": False, "reason": "verification is incomplete", "missing": missing}
    # Validate SHA256 digest format: exactly 64 hex characters
    manifest_sha = verification.get("extraction_manifest_sha256")
    if not isinstance(manifest_sha, str) or not re.fullmatch(r"[0-9a-fA-F]{64}", manifest_sha):
        return {"bound": False, "reason": "extraction_manifest_sha256 is not a valid SHA256 digest"}
    if verification.get("extraction_status") != "PASS":
        return {"bound": False, "reason": "extraction verification did not pass"}
    if verification.get("validator_verdict") not in ("PASS", "COMPLETE_FOR_PROFILE"):
        return {"bound": False, "reason": "frozen validator did not accept the evidence"}
    if verification.get("settlement_status") != "SETTLED":
        return {"bound": False, "reason": "capture/command settlement is not complete"}
    return {"bound": True, "reason": None,
            "integrity_bindings": [verification["extraction_manifest_sha256"]]}


# --------------------------------------------------------------------------
# Comparison and measurement
# --------------------------------------------------------------------------

def _ratio(off_value, on_value):
    if not isinstance(off_value, (int, float)) or not isinstance(on_value, (int, float)):
        return None
    if isinstance(off_value, bool) or isinstance(on_value, bool):
        return None
    if off_value <= 0:
        return None
    return on_value / off_value


def compare_within_path(off, on) -> dict:
    """Within-path OFF/ON comparison using only the reviewed thresholds.

    Unavailable or mathematically invalid comparisons stay unavailable; they are
    never PASS. No numerical, KV, recurrent-state or token-identity equivalence
    is claimed from output-byte equality.
    """
    def value(record, name):
        item = record.get(name)
        return item if isinstance(item, (int, float)) and not isinstance(item, bool) else None

    comparisons = {}
    for name, limit in (("load_seconds", DIAGNOSTIC_THRESHOLDS["load_on_off_ratio_max"]),
                        ("ttft_seconds", DIAGNOSTIC_THRESHOLDS["ttft_on_off_ratio_max"]),
                        ("request_seconds", DIAGNOSTIC_THRESHOLDS["request_on_off_ratio_max"])):
        ratio = _ratio(value(off, name), value(on, name))
        comparisons[name] = ({"status": "PASS", "ratio": ratio} if ratio is not None and ratio <= limit
                             else {"status": "FAIL", "ratio": ratio} if ratio is not None
                             else {"status": "UNAVAILABLE", "ratio": None,
                                   "reason": "metric unavailable or mathematically invalid"})
    off_decode = value(off, "decode_tokens_per_second")
    on_decode = value(on, "decode_tokens_per_second")
    if off_decode and on_decode and off_decode > 0:
        loss = (off_decode - on_decode) / off_decode
        comparisons["decode_throughput_loss"] = (
            {"status": "PASS", "loss_fraction": loss}
            if loss <= DIAGNOSTIC_THRESHOLDS["decode_throughput_loss_fraction_max"]
            else {"status": "FAIL", "loss_fraction": loss})
    else:
        comparisons["decode_throughput_loss"] = {"status": "UNAVAILABLE", "loss_fraction": None}
    off_rss = value(off, "peak_rss_bytes")
    on_rss = value(on, "peak_rss_bytes")
    overhead = ((on_rss - off_rss) / off_rss) if off_rss and on_rss and off_rss > 0 else None
    comparisons["peak_rss_overhead"] = (
        {"status": "PASS", "overhead_fraction": overhead}
        if overhead is not None
        and overhead <= DIAGNOSTIC_THRESHOLDS["peak_rss_overhead_fraction_max"]
        else {"status": "FAIL", "overhead_fraction": overhead} if overhead is not None
        else {"status": "UNAVAILABLE", "overhead_fraction": None})

    # Helper to validate SHA256 digest format
    def is_valid_digest(value):
        return isinstance(value, str) and bool(re.fullmatch(r"[0-9a-fA-F]{64}", value))

    byte_equal = (off.get("generated_bytes_sha256") is not None
                  and is_valid_digest(off.get("generated_bytes_sha256"))
                  and off.get("generated_bytes_sha256") == on.get("generated_bytes_sha256")
                  and is_valid_digest(on.get("generated_bytes_sha256")))
    comparisons["output_byte_equality"] = {
        "status": "OBSERVED" if byte_equal else "UNAVAILABLE",
        "claim_limit": "Byte equality is not token identity, numerical equivalence, KV state "
                       "equivalence or recurrent-state equivalence.",
    }

    def int_value(record, name):
        item = record.get(name)
        return item if isinstance(item, int) and not isinstance(item, bool) else None

    gen_off = int_value(off, "generated_token_count")
    gen_on = int_value(on, "generated_token_count")
    if gen_off is not None and gen_on is not None:
        comparisons["generated_count_equality"] = {
            "status": "OBSERVED" if gen_off == gen_on else "MISMATCH",
            "count": gen_off if gen_off == gen_on else None}
    else:
        comparisons["generated_count_equality"] = {"status": "UNAVAILABLE", "count": None}

    # Validate e1_accounting_digest format before comparison
    off_digest = off.get("e1_accounting_digest")
    on_digest = on.get("e1_accounting_digest")
    accounting_equal = (off_digest is not None and on_digest is not None
                        and is_valid_digest(off_digest) and is_valid_digest(on_digest)
                        and off_digest == on_digest)
    comparisons["e1_accounting_equality"] = {
        "status": "OBSERVED" if accounting_equal else "UNAVAILABLE"}
    alloc_off = int_value(off, "capture_allocation_bytes")
    alloc_on = int_value(on, "capture_allocation_bytes")
    if alloc_off is not None and alloc_on is not None:
        ceiling = DIAGNOSTIC_THRESHOLDS["capture_allocation_bytes_max"]
        comparisons["capture_allocation"] = {
            "status": "PASS" if max(alloc_off, alloc_on) <= ceiling else "FAIL",
            "within_ceiling": max(alloc_off, alloc_on) <= ceiling}
    else:
        comparisons["capture_allocation"] = {"status": "UNAVAILABLE"}
    loss_off = int_value(off, "lost_events")
    loss_on = int_value(on, "lost_events")
    if loss_off is not None and loss_on is not None:
        comparisons["capture_loss"] = {
            "status": "PASS" if loss_off == 0 and loss_on == 0 else "FAIL",
            "lost_events": loss_off if loss_off == loss_on else None}
    else:
        comparisons["capture_loss"] = {"status": "UNAVAILABLE", "lost_events": None}
    comparisons["cleanup_and_restoration"] = {
        "status": "OBSERVED" if off.get("cleanup_status") == on.get("cleanup_status") == "VERIFIED"
        else "UNAVAILABLE"}
    return {
        "schema": "c30e.e3b1a.within-path-comparison/1",
        "thresholds": DIAGNOSTIC_THRESHOLDS,
        "comparisons": comparisons,
        "claim_limits": [
            "One OFF/ON pair is a diagnostic screen, not statistical performance qualification.",
            "Unavailable comparisons remain unavailable and are never PASS.",
        ],
    }
