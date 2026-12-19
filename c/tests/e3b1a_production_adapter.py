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
import math
import os
import re
import subprocess
import sys
import tempfile
import time
import struct
import threading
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
                                    implementation_revision=None, launch_binding=None) -> dict:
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
    if (not isinstance(launch_binding, dict) or launch_binding.get("ok") is not True
            or record.get("launch_binding_sha256") != launch_binding.get("sha256")
            or remaining != launch_binding["bindings"]["remaining_budget"]):
        return {"authorized": False, "reason": "actual isolated launch boundary is not bound"}
    return {"authorized": True, "reason": None, "record": record}


def production_boundary_bindings(*, campaign_id, arm_id, executable, backend_object,
                                 model_gguf, tokenizer, runtime_state, ledger_path):
    """Revalidate future isolated launch inputs; never reserve or create a process.

    The externally issued record must bind this *current* complete digest,
    including backend identity and the one persistent ledger. No backend pin,
    launch authority or exemption is minted by this function.
    """
    try:
        arm = camp.canonical_arm(arm_id)
        executable, backend_object, state = map(Path, (executable, backend_object, runtime_state))
        ledger_path = Path(ledger_path)
        if (not state.is_dir() or any(state.iterdir()) or state.is_symlink()
                or executable.resolve() == ENGINE.resolve()
                or executable.parent.resolve() != state.parent.resolve()
                or backend_object.parent.resolve() != state.parent.resolve()):
            raise ValueError("fresh isolated executable/backend/state required")
        identity = camp.isolated_identity_binding(executable, model_gguf, tokenizer)
        if not identity["ok"] or not backend_object.is_file():
            raise ValueError("actual identity")
        ledger = camp.load_ledger(ledger_path)
        if (ledger["campaign_id"] != campaign_id or ledger.get("max_attempts") != 4
                or ledger.get("campaign_stop") or ledger.get("recovery_required")
                or any(a["status"] == "RESERVED" or a["arm"] == arm_id for a in ledger["attempts"])):
            raise ValueError("ledger authority")
        remaining = 4 - len(ledger["attempts"])
        if remaining <= 0:
            raise ValueError("budget")
        stat = state.stat()
        bindings = {
            "campaign_id": campaign_id, "arm_id": arm["id"],
            "implementation_revision": camp.actual_implementation_revision(),
            "source_interfaces": interface_inventory(),
            "executable_sha256": sha256_file(executable),
            "backend_object_sha256": sha256_file(backend_object),
            "model_sha256": sha256_file(model_gguf), "tokenizer_sha256": sha256_file(tokenizer),
            "environment_sha256": hashlib.sha256(canonical_json(
                effective_production_environment(arm_id, model_dir=Path(tokenizer).parent))).hexdigest(),
            "workload_sha256": hashlib.sha256(m5b.request_bytes()).hexdigest(),
            "invocation_sha256": camp.invocation_fingerprint([str(executable), "1", "4"]),
            "runtime_state_identity": hashlib.sha256(canonical_json(
                [stat.st_dev, stat.st_ino, str(state.resolve())])).hexdigest(),
            "ledger_identity": hashlib.sha256(str(ledger_path.resolve()).encode()).hexdigest(),
            "ledger_sha256": sha256_file(ledger_path), "remaining_budget": remaining,
        }
        return {"ok": True, "bindings": bindings,
                "sha256": hashlib.sha256(canonical_json(bindings)).hexdigest()}
    except (OSError, ValueError, RuntimeError, KeyError, TypeError):
        return {"ok": False, "reason": "isolated launch boundary unavailable or invalid"}


def verify_production_launch_boundary(*, context, authorization_path, key_path):
    """Prepared future entry boundary. It cannot launch, even if verification passes."""
    binding = production_boundary_bindings(**context)
    authority = verify_production_authorization(
        authorization_path, key_path, campaign_id=context["campaign_id"], arm_id=context["arm_id"],
        launch_binding=binding)
    return {"binding": binding, "authority_verified": authority["authorized"],
            "may_launch": False, "process_created": False, "actual_colibri_model_launches": 0}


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


def write_workflow_standin(root, scenario="normal"):
    """Deterministic protocol executable, not a model or backend substitute.

    ON artifacts replay accepted pointer-free extraction bytes; they are marked
    FIXTURE_REPLAY and never represented as footage of the stand-in computation.
    """
    root = Path(root)
    engine = root / "protocol-standin.py"
    source = r'''
import os, sys, time, shutil
from pathlib import Path
scenario, source, output = sys.argv[1:]
out = sys.stdout.buffer
def emit(data):
    out.write(data); out.flush()
if scenario in ("timeout", "resource_stop"):
    time.sleep(30)
if scenario == "line_overflow":
    emit(b"z" * 10000); time.sleep(30)
emit(b"\x01\x01READY\x01\x01\nSTAT 0 0.00 0.0 1.45\n")
header = sys.stdin.buffer.readline().split()
sys.stdin.buffer.read(int(header[3])); sys.stdin.buffer.read(1)
if scenario == "malformed":
    emit(b"ACCEPT 2 12\n"); time.sleep(30)
if scenario == "payload_overflow":
    emit(b"ACCEPT 1 12\nDATA 1 999999999\n"); time.sleep(30)
if scenario == "storage_overflow":
    emit(b"ACCEPT 1 12\nDATA 1 2\nok\nDONE 1 STAT 2\n")
    for _ in range(100): emit(b"z" * 65536)
    time.sleep(30)
if scenario == "stderr_overflow":
    for _ in range(100):
        sys.stderr.buffer.write(b"z" * 65536); sys.stderr.buffer.flush()
    time.sleep(30)
metal = os.environ["COLI_METAL_IQ2_XXS"] == "1"
print("[qwen36 iq2] requested=%d backend_initialized=%d registration_state=%d "
      "confirmed_dispatched_completed_host_matrices=%d eligible_cpu_fallback_completed_matrices=%d "
      "pending_cpu=0 failed_attempt_submission=unknown snapshot=process_cumulative" %
      (metal, metal, metal, 4 if metal else 0, 0 if metal else 4), file=sys.stderr, flush=True)
print("[qwen36 c30e-e1-iq2] operations=2 invalid=0 "
      "prefill=GPU:%d/CPU:%d/DISCARDED_GPU:0 decode=GPU:%d/CPU:%d/DISCARDED_GPU:0 "
      "units=output_row_dot_products" % ((4,0,4,0) if metal else (0,4,0,4)),
      file=sys.stderr, flush=True)
if os.environ["C30E_CCTV"] == "1":
    dst = Path(output) / "extracted"
    dst.mkdir()
    for name in FILES:
        if scenario == "incomplete_evidence" and name == "stats.bin": continue
        shutil.copyfile(Path(source) / name, dst / name)
emit(b"ACCEPT 1 12\nDATA 1 1\no\nDATA 1 1\nk\nDONE 1 STAT 2\n")
sys.exit(7 if scenario == "nonzero_exit" else 0)
'''
    engine.write_text("#!" + sys.executable + "\nFILES = " + repr(EXTRACTION_FILES) + "\n" + source)
    engine.chmod(0o755)
    return [str(engine), scenario, str(REPLAY_SOURCE), str(root / "observation")]


def observation_session(*, proc, root, deadline, identity, effective_environment):
    """The single observation path attached to the supervisor-owned process."""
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
                            env=effective_environment,
                            prompt=m5b.PROMPT)
    finally:
        collector.join(timeout=max(0, min(1, deadline - time.monotonic())))
    if not stderr_state["ok"]:
        return {"ok": False, "reason": "stderr incomplete or storage bound exceeded"}
    if rc != 0:
        return {"ok": False, "reason": "nonzero process exit"}
    accounting = parse_e1_accounting((root / "stderr.log").read_text())
    participated = (accounting["positive_cpu_execution"] if arm["compute"] == "CPU_ONLY"
                    else accounting["genuine_metal_registration_and_submission"])
    if not accounting["available"] or not participated:
        return {"ok": False, "reason": "accounting participation unavailable"}
    recorder = {"bound": False, "role": "NONE"}
    if arm["observer"] == "ON":
        extracted = root / "extracted"
        checksum = extraction_manifest(extracted, identity, role="FIXTURE_REPLAY")
        recorder = bind_observer_evidence({"directory": extracted},
                                         {"expected_identity": identity,
                                          "extraction_manifest_sha256": checksum})
        if not recorder["bound"]:
            return {"ok": False, "reason": "recorder evidence refused", "recorder": recorder}
    return {"ok": True, "protocol": "ACCEPTED", "accounting": accounting,
            "recorder": recorder, "synthetic_only": True}


def comparison_input(result, root):
    """Load comparison authority inside the private local boundary only."""
    root = Path(root)
    local = json.loads((root / "protocol/result.json").read_text())
    raw = bytes.fromhex(local["generated_hex"])
    stderr = (root / "stderr.log").read_text()
    parsed = parse_e1_accounting(stderr)
    canonical = camp.canonical_arm(result["arm_id"])
    record = {k: local.get(k) for k in ("load_seconds", "ttft_seconds", "request_seconds",
                                       "generated_token_count")}
    record.update(arm_id=result["arm_id"], source_revision=camp.actual_implementation_revision(),
                  workload_sha256=hashlib.sha256(m5b.request_bytes()).hexdigest(),
                  model_sha256=camp.APPROVED_MODEL_SHA256,
                  configuration_sha256=hashlib.sha256(canonical_json(CONTRACT)).hexdigest(),
                  generated_bytes=raw, generated_bytes_sha256=hashlib.sha256(raw).hexdigest(),
                  accounting_stderr=stderr,
                  e1_accounting_digest=hashlib.sha256(canonical_json(parsed["observations"])).hexdigest(),
                  cleanup_status="VERIFIED" if result["cleanup_verified"] else "UNAVAILABLE")
    # getrusage(RUSAGE_CHILDREN) is cumulative across children: it is not matched
    # arm RSS. Decode throughput similarly requires an actual decode interval.
    recorder = result.get("observation", {}).get("recorder", {})
    if canonical["observer"] == "ON" and recorder.get("bound"):
        record["capture_allocation_bytes"] = recorder["bounded_counts"]["capture_bytes"]
        record["lost_events"] = recorder["bounded_counts"]["lost_events"]
    return record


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
    """Parse every exact source report, retaining process scope and phase.

    The source emits cumulative reports, not request deltas. Repeated snapshots
    are retained, never added together or relabelled as request observations.
    """
    reports, errors = [], []
    prefixes = {"iq2": "matrix_diagnostics", "c30e-e1-iq2": "row_accounting",
                "c30e-e1-iq2-v2": "lifecycle_accounting"}
    if not isinstance(stderr_text, str):
        stderr_text = ""
    for line in stderr_text.splitlines():
        match = re.fullmatch(r"\[qwen36 (iq2|c30e-e1-iq2|c30e-e1-iq2-v2)\] (.*)", line)
        if not match:
            continue
        pairs = _E1_FIELD_RE.findall(match[2])
        fields = dict(pairs)
        row = {"kind": prefixes[match[1]], "scope": "process_cumulative",
               "phases": {}, "fields": {}}
        if len(fields) != len(pairs):
            errors.append("duplicate accounting field")
        for name, raw in pairs:
            if name in ("prefill", "decode", "verify", "unattributed"):
                phase = {}
                for item in raw.split("/"):
                    parts = item.split(":")
                    if len(parts) != 2 or not re.fullmatch(r"[0-9]+", parts[-1]):
                        errors.append("invalid phase counter")
                        continue
                    key, number = parts
                    phase_keys = ({"GPU", "CPU", "DISCARDED_GPU"} if match[1] == "c30e-e1-iq2"
                                  else {"SUBMITTED", "COMPLETED", "PUBLISHED", "CONSUMED",
                                        "DISCARDED_PUBLISHED", "COMPLETED_UNPUBLISHED", "ERROR",
                                        "UNKNOWN", "SUBMISSION_UNKNOWN", "PUBLICATION_UNKNOWN",
                                        "PUBLISHED_SLICE_UNKNOWN", "CPU_DONE", "CPU_RECOMPUTED",
                                        "CPU_DIRECT", "COMMANDS", "INJECTED"})
                    if match[1] == "iq2" or key not in phase_keys:
                        errors.append("invalid phase counter name")
                    if key in phase or int(number) > 2**64 - 1:
                        errors.append("invalid phase counter")
                    phase[key] = int(number)
                row["phases"][name] = phase
            elif name in ("snapshot", "units", "coverage", "failed_attempt_submission"):
                allowed = {"snapshot": {"process_cumulative"},
                           "units": {"output_row_dot_products"},
                           "coverage": {"bound_qwen_iq2_operations"},
                           "failed_attempt_submission": {"unknown"}}
                if raw not in allowed[name]:
                    errors.append("invalid accounting scope or units")
                row["fields"][name] = raw
            else:
                if not re.fullmatch(r"[0-9]+", raw) or int(raw) > 2**64 - 1:
                    errors.append("invalid accounting counter")
                    continue
                number = int(raw)
                if name in ("requested", "backend_initialized", "pending_cpu") and raw not in ("0", "1"):
                    errors.append("invalid accounting Boolean")
                if name == "registration_state" and raw not in ("0", "1", "2"):
                    errors.append("invalid registration state")
                row["fields"][name] = number
        previous = next((r for r in reversed(reports) if r["kind"] == row["kind"]), None)
        if previous:
            for phase, counters in row["phases"].items():
                for key, number in counters.items():
                    if number < previous["phases"].get(phase, {}).get(key, 0):
                        errors.append("cumulative phase counter decreased")
            for key, number in row["fields"].items():
                if (type(number) is int and key not in ("registration_state", "requested",
                                                       "backend_initialized", "pending_cpu")
                        and type(previous["fields"].get(key)) is int
                        and number < previous["fields"][key]):
                    errors.append("cumulative counter decreased")
        reports.append(row)
    diagnostics = [r for r in reports if r["kind"] == "matrix_diagnostics"]
    fields = diagnostics[-1]["fields"] if diagnostics else {}
    valid = bool(reports) and not errors
    gpu = fields.get("confirmed_dispatched_completed_host_matrices")
    cpu = fields.get("eligible_cpu_fallback_completed_matrices")
    phase_cpu = any(p.get("CPU", p.get("CPU_DONE", 0)) > 0
                    for r in reports for p in r["phases"].values())
    iq2_absent = (valid and fields.get("snapshot") == "process_cumulative"
                  and fields.get("requested") == 0 and fields.get("backend_initialized") == 0
                  and fields.get("registration_state") == 0 and gpu == 0)
    # No IQ2-specific counter proves the absence of all other Metal paths.
    return {"available": valid, "errors": sorted(set(errors)), "observations": reports,
            "scope": "process_cumulative", "request_delta_available": False,
            "requested": {0: False, 1: True}.get(fields.get("requested")),
            "backend_initialized": {0: False, 1: True}.get(fields.get("backend_initialized")),
            "registration_state": str(fields["registration_state"]) if "registration_state" in fields else None,
            "confirmed_dispatched_completed_host_matrices": gpu,
            "eligible_cpu_fallback_completed_matrices": cpu,
            "positive_cpu_execution": valid and ((cpu is not None and cpu > 0) or phase_cpu),
            "absence_of_unintended_metal": False,
            "absence_of_iq2_metal": iq2_absent,
            "whole_request_metal_absence": "UNAVAILABLE",
            "genuine_metal_registration_and_submission": (
                valid and fields.get("requested") == 1 and fields.get("backend_initialized") == 1
                and fields.get("registration_state") == 1 and gpu is not None and gpu > 0),
            "note": "IQ2 process-cumulative evidence only; whole-request Metal absence unavailable."}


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


EXTRACTION_FILES = ("layout.json", "metadata.json", "manifest.bin", "stats.bin",
                    "scope.bin", "events.bin", "extraction.status")
REPLAY_SOURCE = (REPO / "docs/experiments/evidence/C30E_E2_3C1_M5BR1/"
                 "run-20261217T180122Z/on-metal")
_VALIDATOR_BUILD = None


def frozen_validator():
    """Compile the existing M5BR2 reader and frozen validator, no engine/backend."""
    global _VALIDATOR_BUILD
    if _VALIDATOR_BUILD is None:
        _VALIDATOR_BUILD = tempfile.TemporaryDirectory(prefix="e3b1ar1-validator-")
        executable = Path(_VALIDATOR_BUILD.name) / "validate"
        subprocess.run(["clang", "-std=c11", "-O1", "-Ic",
                        str(HERE / "validate_c30e_cctv_m5br2.c"),
                        str(REPO / "c/c30e_cctv_validator.c"), "-o", str(executable)],
                       cwd=REPO, capture_output=True, check=True, timeout=30)
    return Path(_VALIDATOR_BUILD.name) / "validate"


def extraction_manifest(directory, identity, *, role):
    """Seal actual pointer-free extraction files at the local extraction boundary."""
    root = Path(directory)
    manifest = {"identity": identity, "role": role,
                "files": {n: sha256_file(root / n) for n in EXTRACTION_FILES}}
    path = root / "extraction-manifest.json"
    path.write_bytes(canonical_json(manifest))
    return sha256_file(path)


def bind_observer_evidence(evidence, verification) -> dict:
    """Re-read artifacts and rerun frozen validation. Labels confer no authority.

    This adapter currently supports the accepted 889-event M5BR2 reader profile.
    Other profiles fail closed rather than manufacturing expectations.
    """
    try:
        if not isinstance(evidence, dict) or not isinstance(verification, dict):
            raise ValueError("mapping")
        root = Path(evidence["directory"])
        expected = verification["expected_identity"]
        if (set(expected) != {"campaign_id", "arm_id", "attempt_id", "request_id"}
                or not all(expected.get(k) for k in expected)
                or type(expected["request_id"]) is not int or expected["request_id"] != 1
                or camp.canonical_arm(expected["arm_id"])["observer"] != "ON"):
            raise ValueError("attempt identity")
        path = root / "extraction-manifest.json"
        if sha256_file(path) != verification["extraction_manifest_sha256"]:
            raise ValueError("manifest checksum")
        manifest = json.loads(path.read_text())
        if manifest["identity"] != expected or set(manifest["files"]) != set(EXTRACTION_FILES):
            raise ValueError("manifest identity or file coverage")
        if manifest["role"] not in ("FIXTURE_REPLAY", "LOCAL_EXTRACTION"):
            raise ValueError("evidence role")
        historical = dict(line.split(maxsplit=1)[::-1] for line in
                          (REPLAY_SOURCE.parent / "SHA256SUMS").read_text().splitlines())
        for name in EXTRACTION_FILES:
            blob = root / name
            if blob.is_symlink() or blob.stat().st_size > 1024 * 1024:
                raise ValueError("artifact bound")
            if sha256_file(blob) != manifest["files"][name]:
                raise ValueError("artifact checksum")
            if manifest["role"] == "FIXTURE_REPLAY":
                historical_hash = historical["./on-metal/" + name]
                if sha256_file(blob) != historical_hash:
                    raise ValueError("accepted replay manifest")
        if (root / "extraction.status").read_text().strip() != "OK":
            raise ValueError("extraction status")
        meta = json.loads((root / "metadata.json").read_text())
        layout = json.loads((root / "layout.json").read_text())
        if (meta["format"] != "c30e-m5br1-logical-evidence-v1"
                or meta["event_count"] != 889 or meta["events_drained"] != 889
                or meta["emission_attempts"] != 889 or meta["request_sequence"] != expected["request_id"]
                or meta["events_size"] != 889 * 512 or meta["final_snapshot_available"] != 1):
            raise ValueError("extraction reconciliation")
        for name in ("event_count", "events_drained", "emission_attempts", "request_sequence",
                     "events_size", "final_snapshot_available", "recorder_allocation_limit"):
            if type(meta[name]) is not int or meta[name] < 0:
                raise ValueError("metadata domain")
        for name in ("quality_status", "abandoned", "emission_loss", "collection_failure",
                     "sink_overflow", "discarded_events", "cleanup_failed", "cleanup_error_mask",
                     "emission_refusals", "inferior_calls", "inferior_writes"):
            if type(meta[name]) is not int or meta[name] != 0:
                raise ValueError("unclean extraction")
        allocation = meta["aggregate_allocation_bound"]
        if type(allocation) is not int or not 0 < allocation <= 64 * 1024 * 1024:
            raise ValueError("allocation")
        for name in ("recorder_allocated_bytes", "sink_allocation_bytes",
                     "context_allocation_bytes", "evidence_allocation_bytes"):
            if type(meta[name]) is not int or not 0 <= meta[name] <= allocation:
                raise ValueError("allocation components")
        if sum(meta[n] for n in ("recorder_allocation_limit", "sink_allocation_bytes",
                                 "context_allocation_bytes", "evidence_allocation_bytes")) != allocation:
            raise ValueError("allocation aggregate")
        for name, size in (("events", 889 * 512), ("manifest", 120), ("stats", 160), ("scope", 36)):
            data = (root / (name + ".bin")).read_bytes()
            if len(data) != size or (name != "events" and layout[name + "_size"] != size):
                raise ValueError("blob layout")
        stats = struct.unpack("=20Q", (root / "stats.bin").read_bytes())
        if (stats[0:3] != (889, 889, 889) or stats[12] != 889
                or any(stats[i] for i in (*range(3, 12), 13, 14, 17, 18, 19))
                or stats[15:17] != (1, 1)):
            raise ValueError("statistics conservation/settlement")
        run_id = (root / "manifest.bin").read_bytes()[68:84].hex()
        if run_id != meta["snapshot_run_id_hex"]:
            raise ValueError("snapshot run identity")
        events = (root / "events.bin").read_bytes()
        request_id = events[44:60]
        commands = {}
        for offset in range(0, len(events), 512):
            event = events[offset:offset + 512]
            if event[28:44].hex() != run_id:
                raise ValueError("event run identity")
            if event[44:60] != request_id:
                raise ValueError("event request identity")
            if struct.unpack_from("=I", event, 4)[0] == 5:
                task = struct.unpack_from("=Q", event, 72)[0]
                commands.setdefault(task, []).append(event[96])
        if len(commands) != 32 or any(states != [1, 2, 4, 5, 6] for states in commands.values()):
            raise ValueError("command settlement")
        # No supplied verdict/log is trusted; execute the frozen implementation.
        result = subprocess.run([str(frozen_validator()), str(root), "positive"],
                                capture_output=True, text=True, timeout=10)
        (root / "frozen-validator.log").write_text(result.stdout)
        found = re.search(r"api=OK class=(\w+) dims=(\d+) unqualified=(\d+) "
                          r"implemented_valid=(\d+) complete=(\d+)", result.stdout)
        if (result.returncode or not found
                or "F01_POSITIVE supported_structure=PASS independence_limit=DECLARED" not in result.stdout):
            raise ValueError("frozen validator")
        permitted_limitations = {
            "TASK_COVERAGE_UNQUALIFIED", "REGISTRATION_EVIDENCE_ABSENT",
            "INDEPENDENT_CORROBORATION_ABSENT", "EXPECTED_PROVENANCE_WEAK",
            "RESERVATION_TIME_NOT_OPERATION", "TEMPORAL_TASK_UNRESOLVED",
            "GPU_TIMING_UNAVAILABLE", "CONSERVATION_BALANCED", "RECONCILIATION_BALANCED",
            "TRACE_COMPLETION_UNQUALIFIED",
        }
        # The historical reader's positive return code only checks its declared
        # independence limit. Inspect findings too: a new structural defect must
        # not hide behind the already-INDETERMINATE classification.
        for finding, severity in re.findall(r"FINDING (\w+) severity=(\d+)", result.stdout):
            if finding not in permitted_limitations or int(severity) > 1:
                raise ValueError("unresolved frozen-validator defect")
        verdict = found[1]
        if verdict not in ("INDETERMINATE", "COMPLETE_FOR_PROFILE"):
            raise ValueError("validator classification")
        return {"bound": True, "reason": None, "validator_verdict": verdict,
                "unqualified_dimensions": int(found[3]), "complete": found[5] == "1",
                "implemented_dimensions_valid": found[4] == "1",
                "validator_result_sha256": hashlib.sha256(result.stdout.encode()).hexdigest(),
                "validator_source_sha256": sha256_file(REPO / "c/c30e_cctv_validator.c"),
                "role": manifest["role"], "settlement_status": "SETTLED",
                "bounded_counts": {"admitted_events": 889, "lost_events": 0,
                                   "capture_bytes": allocation},
                "integrity_bindings": [verification["extraction_manifest_sha256"]]}
    except (OSError, ValueError, KeyError, TypeError, struct.error, subprocess.SubprocessError):
        return {"bound": False, "reason": "extraction artifacts, identity or frozen validation not verified"}


# --------------------------------------------------------------------------
# Comparison and measurement
# --------------------------------------------------------------------------

def _ratio(off_value, on_value):
    if not isinstance(off_value, (int, float)) or not isinstance(on_value, (int, float)):
        return None
    if isinstance(off_value, bool) or isinstance(on_value, bool):
        return None
    if (abs(off_value) > sys.float_info.max or abs(on_value) > sys.float_info.max
            or not math.isfinite(off_value) or not math.isfinite(on_value) or off_value <= 0 or on_value < 0):
        return None
    ratio = on_value / off_value
    return ratio if math.isfinite(ratio) else None


def compare_within_path(off, on) -> dict:
    """Within-path OFF/ON comparison using only the reviewed thresholds.

    Unavailable or mathematically invalid comparisons stay unavailable; they are
    never PASS. No numerical, KV, recurrent-state or token-identity equivalence
    is claimed from output-byte equality.
    """
    def value(record, name):
        item = record.get(name)
        if name == "peak_rss_bytes" and (type(item) is not int or not 0 < item < 2**63):
            return None
        return (item if isinstance(item, (int, float)) and not isinstance(item, bool)
                and 0 <= item <= sys.float_info.max and math.isfinite(item) else None)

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
    if off_decode and on_decode is not None and off_decode > 0:
        loss = (off_decode - on_decode) / off_decode
        comparisons["decode_throughput_loss"] = (
            {"status": "PASS", "loss_fraction": loss}
            if math.isfinite(loss) and loss <= DIAGNOSTIC_THRESHOLDS["decode_throughput_loss_fraction_max"]
            else {"status": "FAIL", "loss_fraction": loss} if math.isfinite(loss)
            else {"status": "UNAVAILABLE", "loss_fraction": None})
    else:
        comparisons["decode_throughput_loss"] = {"status": "UNAVAILABLE", "loss_fraction": None}
    off_rss = value(off, "peak_rss_bytes")
    on_rss = value(on, "peak_rss_bytes")
    overhead = ((on_rss - off_rss) / off_rss) if off_rss and on_rss is not None and on_rss > 0 else None
    comparisons["peak_rss_overhead"] = (
        {"status": "PASS", "overhead_fraction": overhead}
        if overhead is not None
        and overhead <= DIAGNOSTIC_THRESHOLDS["peak_rss_overhead_fraction_max"]
        else {"status": "FAIL", "overhead_fraction": overhead} if overhead is not None
        else {"status": "UNAVAILABLE", "overhead_fraction": None})

    # Helper to validate SHA256 digest format
    def is_valid_digest(value):
        return isinstance(value, str) and bool(re.fullmatch(r"[0-9a-fA-F]{64}", value))

    def digest(record, name):
        asserted = record.get(name)
        if not is_valid_digest(asserted):
            return None
        if name == "generated_bytes_sha256":
            raw = record.get("generated_bytes")
            if not isinstance(raw, bytes) or len(raw) > m5b.MAX_GENERATED_BYTES:
                return None
        else:
            parsed = parse_e1_accounting(record.get("accounting_stderr"))
            if not parsed["available"]:
                return None
            raw = canonical_json(parsed["observations"])
        actual = hashlib.sha256(raw).hexdigest()
        return actual if actual == asserted.lower() else None

    bytes_off, bytes_on = (digest(r, "generated_bytes_sha256") for r in (off, on))
    byte_equal = bytes_off is not None and bytes_off == bytes_on
    comparisons["output_byte_equality"] = {
        "status": ("OBSERVED" if byte_equal else "MISMATCH"
                   if bytes_off is not None and bytes_on is not None else "UNAVAILABLE"),
        "claim_limit": "Byte equality is not token identity, numerical equivalence, KV state "
                       "equivalence or recurrent-state equivalence.",
    }

    def int_value(record, name):
        item = record.get(name)
        bound = {"generated_token_count": 2, "lost_events": 965,
                 "capture_allocation_bytes": 2**63 - 1}[name]
        return item if type(item) is int and 0 <= item <= bound else None

    gen_off = int_value(off, "generated_token_count")
    gen_on = int_value(on, "generated_token_count")
    if gen_off is not None and gen_on is not None:
        comparisons["generated_count_equality"] = {
            "status": "OBSERVED" if gen_off == gen_on else "MISMATCH",
            "count": gen_off if gen_off == gen_on else None}
    else:
        comparisons["generated_count_equality"] = {"status": "UNAVAILABLE", "count": None}

    # Validate e1_accounting_digest format before comparison
    off_digest = digest(off, "e1_accounting_digest")
    on_digest = digest(on, "e1_accounting_digest")
    accounting_equal = (off_digest is not None and on_digest is not None
                        and is_valid_digest(off_digest) and is_valid_digest(on_digest)
                        and off_digest == on_digest)
    comparisons["e1_accounting_equality"] = {
        "status": ("OBSERVED" if accounting_equal else "MISMATCH"
                   if off_digest is not None and on_digest is not None else "UNAVAILABLE")}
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
    # Canonical paired identity authority applies to *every* comparison.
    identity_status = None
    try:
        off_arm, on_arm = (camp.canonical_arm(r["arm_id"]) for r in (off, on))
        if (off_arm["observer"] != "OFF" or on_arm["observer"] != "ON"
                or off_arm["compute"] != on_arm["compute"]):
            identity_status = "MISMATCH"
        for field in ("workload_sha256", "model_sha256", "configuration_sha256"):
            if not all(is_valid_digest(r.get(field)) for r in (off, on)):
                identity_status = identity_status or "UNAVAILABLE"
            elif off[field] != on[field]:
                identity_status = "MISMATCH"
        if not all(camp.parse_revision(r.get("source_revision")) for r in (off, on)):
            identity_status = identity_status or "UNAVAILABLE"
        elif off["source_revision"] != on["source_revision"]:
            identity_status = "MISMATCH"
    except (KeyError, ValueError):
        identity_status = "UNAVAILABLE"
    if identity_status:
        comparisons = {name: {"status": identity_status, "reason": "matched pair identity not established"}
                       for name in comparisons}
    else:
        # OFF has no recorder authority. A raw number is not an OFF observation.
        for name in ("capture_allocation", "capture_loss"):
            if off.get("capture_observation_source") != "NON_RECORDER":
                comparisons[name] = {"status": "UNAVAILABLE", "reason": "OFF recorder facts unavailable"}
    return {
        "schema": "c30e.e3b1a.within-path-comparison/1",
        "thresholds": DIAGNOSTIC_THRESHOLDS,
        "comparisons": comparisons,
        "claim_limits": [
            "One OFF/ON pair is a diagnostic screen, not statistical performance qualification.",
            "Unavailable comparisons remain unavailable and are never PASS.",
        ],
    }
