#!/usr/bin/env python3
"""E3B0/E3B0R1 model-free campaign execution controls.

This module never launches the real Colibri engine. It provides the bounded
synthetic execution workflow, identity/arm/budget authority, resource
monitoring, owned-process-group supervision and typed publication projection
required by E3B0R1.

Authority model
---------------
Launch authority is an externally supplied, HMAC-bound authorization record.
No embedded string constant can authorize execution. The record binds:
campaign identity, implementation revision, approved engine executable hash,
the synthetic child executable hash, the canonical arm set, the approved
threshold profile digest, and the single designated ledger/lock paths.
"""
from __future__ import annotations

import errno
import hashlib
import hmac
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from contextlib import contextmanager
from datetime import datetime, timezone
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
BASELINE = "2c283ab36ed67821ec74130ce9fb2e3613e46516"

# Independently approved identities (E3A reference binding).
APPROVED_EXECUTABLE_SHA256 = "4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1"
APPROVED_MODEL_SHA256 = "627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203"
APPROVED_TOKENIZER_SHA256 = "aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10"

MAX_ATTEMPTS = 4
ONE_PER_ARM = 1
OUTER_SECONDS = 120
GRACEFUL_SECONDS = 30
FORCED_CLEANUP_SECONDS = 10
SHUTDOWN_SECONDS = 30
REV_RE = re.compile(r"^[0-9a-f]{40}$")
AUTH_SCHEMA = "c30e.e3b0r1.authorization/1"
AUTHORITY_KIND = "SYNTHETIC_ONLY"

# Retained only as a compatibility marker for the E3B0 public-constant
# residual control. It grants nothing.
DEPRECATED_PUBLIC_TOKEN = "E3B0_INDEPENDENT_EXACT_LAUNCH_AUTHORITY"

APPROVED_THRESHOLDS = {
    "model_load_watchdog_seconds": 300,
    "request_watchdog_seconds": 180,
    "shutdown_watchdog_seconds": 30,
    "outer_arm_runtime_seconds_proposed": 120,
    "launch_free_memory_percent_min": 40,
    "runtime_free_memory_percent_stop": 20,
    "launch_swap_mib_max": 2600,
    "runtime_swap_mib_stop": 2900,
    "disk_free_gib_min": 2,
    "load_overhead_ratio_proposed": 1.25,
    "ttft_overhead_ratio_proposed": 1.25,
    "request_overhead_ratio_proposed": 1.25,
    "decode_throughput_loss_fraction_proposed": 0.20,
    "peak_rss_overhead_fraction_proposed": 0.10,
    "capture_allocation_bytes_max": 64 * 1024 * 1024,
    "capture_loss_events_max": 0,
}

# Canonical arms. The effective configuration is derived from the arm ID only.
ARMS = (
    {"id": "cpu-off", "compute": "CPU_ONLY", "observer": "OFF"},
    {"id": "cpu-on", "compute": "CPU_ONLY", "observer": "ON"},
    {"id": "metal-off", "compute": "METAL_REQUESTED", "observer": "OFF"},
    {"id": "metal-on", "compute": "METAL_REQUESTED", "observer": "ON"},
)
ARM_BY_ID = {a["id"]: a for a in ARMS}

# Common accepted profile. CPU arms keep the accepted host memory-mapping
# profile (Q36_GQ_ZC=1 zero-copy GGUF experts) and disable only the Metal IQ2
# request/registration, so a CPU arm is not a materially different memory
# profile merely relabelled.
COMMON_ENV = {
    "SERVE": "1", "KV_SLOTS": "1", "Q36_MAXT": "64", "OMP_NUM_THREADS": "6",
    "COLI_PROMPT_CACHE": "0", "Q36_MTP": "0", "COLI_LOOKUP": "0",
    "COLI_METAL_IQ2_FUSE_GU": "0", "Q36_EXP_I8": "0", "Q36_E1_ACCOUNTING": "1",
    "COLI_TIMERS": "1", "PILOT": "0", "WIDE": "1", "Q36_GQ_ZC": "1",
    "COLI_METAL_IQ2_XXS_BATCH": "1", "Q36_ZC_VERBOSE": "1",
}
EXCLUDED_PREFIX = ("QWEN36_QPACK", "CLEF_", "Q36_MTP", "Q36_SPEC", "COLI_CUDA",
                   "COLI_VULKAN", "COLI_XDNA", "C30E_CCTV_CAPTURE_TEST",
                   "COLI_METAL_LIFETIME_TEST", "COLI_METAL_RESSET",
                   "COLI_METAL_UNTRACKED", "COLI_METAL_SPINNER")
EXCLUDED_EXACT = {"COLI_PROMPT_CACHE_DIR", "Q36_MTP_FORCE", "Q36_SPEC_FORCE",
                  "COLI_METAL_LIFETIME_TEST"}


_HASH_CACHE = {}


def sha256_file(path) -> str:
    """SHA-256 of a file, memoised on (path, size, mtime) to avoid rehashing
    multi-gigabyte model artifacts during repeated synthetic controls."""
    path = Path(path)
    try:
        stat = path.stat()
        key = (str(path.resolve()), stat.st_size, stat.st_mtime_ns)
        cached = _HASH_CACHE.get(key)
        if cached:
            return cached
    except OSError:
        key = None
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    digest = h.hexdigest()
    if key is not None:
        _HASH_CACHE[key] = digest
    return digest


def canonical_json(obj) -> bytes:
    return json.dumps(obj, sort_keys=True, separators=(",", ":")).encode()


def thresholds_digest(thresholds=None) -> str:
    t = APPROVED_THRESHOLDS if thresholds is None else thresholds
    return hashlib.sha256(canonical_json(t)).hexdigest()


def valid_thresholds(thresholds) -> bool:
    """Exact approved values only: not merely positive, not merely present."""
    if not isinstance(thresholds, dict):
        return False
    if set(thresholds) != set(APPROVED_THRESHOLDS):
        return False
    return all(thresholds.get(k) == v and not isinstance(thresholds.get(k), bool)
               for k, v in APPROVED_THRESHOLDS.items())


def parse_revision(rev) -> bool:
    return isinstance(rev, str) and REV_RE.fullmatch(rev) is not None


# --------------------------------------------------------------------------
# Arm identity and effective environment
# --------------------------------------------------------------------------

def canonical_arm(arm_id) -> dict:
    if not isinstance(arm_id, str) or arm_id not in ARM_BY_ID:
        raise ValueError(f"unknown canonical arm id: {arm_id!r}")
    return dict(ARM_BY_ID[arm_id])


def sanitized_env(arm, inherited=None) -> dict:
    """Effective child environment derived from the canonical arm ID.

    `arm` may be a canonical arm id or a mapping. A mapping's compute/observer
    fields are advisory only: a contradiction with the canonical arm is an
    error, never a silent relabelling.
    """
    if isinstance(arm, str):
        arm_id = arm
        claimed = None
    elif isinstance(arm, dict):
        arm_id = arm.get("id")
        claimed = (arm.get("compute"), arm.get("observer"))
    else:
        raise ValueError("arm must be an id or mapping")
    canonical = canonical_arm(arm_id)
    if claimed is not None and claimed != (canonical["compute"], canonical["observer"]):
        raise ValueError(
            f"contradictory arm classification for {arm_id!r}: claimed {claimed}, "
            f"canonical {(canonical['compute'], canonical['observer'])}")
    compute = canonical["compute"]
    observer = canonical["observer"]
    env = dict(COMMON_ENV)
    # Metal IQ2 request / registration is the compute selector; the host
    # zero-copy expert mapping profile is unchanged for CPU arms.
    env["COLI_METAL_IQ2_XXS"] = "1" if compute == "METAL_REQUESTED" else "0"
    env["COLI_METAL_IQ2_ZC_REG"] = "1" if compute == "METAL_REQUESTED" else "0"
    env["C30E_CCTV"] = "1" if observer == "ON" else "0"
    env["C30E_CCTV_METAL"] = "1" if compute == "METAL_REQUESTED" else "0"
    # Inherited values can never activate excluded profiles.
    for key in list(env):
        if any(key.startswith(prefix) for prefix in EXCLUDED_PREFIX) or key in EXCLUDED_EXACT:
            env.pop(key, None)
    return env


def arm_environment(arm_id) -> dict:
    return sanitized_env(arm_id)


# --------------------------------------------------------------------------
# Identity binding
# --------------------------------------------------------------------------

def isolated_identity_binding(executable, model, tokenizer,
                              expected_executable_sha256=APPROVED_EXECUTABLE_SHA256,
                              expected_model=APPROVED_MODEL_SHA256,
                              expected_tokenizer=APPROVED_TOKENIZER_SHA256) -> dict:
    """Bind executable, model and tokenizer to independently approved hashes."""
    executable, model, tokenizer = Path(executable), Path(model), Path(tokenizer)
    if not executable.is_file() or not executable.stat().st_mode & 0o111:
        return {"ok": False, "reason": "executable missing or not executable"}
    if not model.is_file() or not tokenizer.is_file():
        return {"ok": False, "reason": "model/tokenizer missing"}
    exec_hash = sha256_file(executable)
    model_hash = sha256_file(model)
    tokenizer_hash = sha256_file(tokenizer)
    failures = []
    if exec_hash != expected_executable_sha256:
        failures.append("executable identity mismatch")
    if model_hash != expected_model:
        failures.append("model identity mismatch")
    if tokenizer_hash != expected_tokenizer:
        failures.append("tokenizer identity mismatch")
    return {
        "ok": not failures,
        "reason": None if not failures else "; ".join(failures),
        "executable_sha256": exec_hash,
        "gguf_sha256": model_hash,
        "tokenizer_sha256": tokenizer_hash,
        "executable_path_unpublished": True,
    }


# --------------------------------------------------------------------------
# Resource observation and admission
# --------------------------------------------------------------------------

def resource_facts() -> dict:
    free = subprocess.run(["memory_pressure", "-Q"], capture_output=True, text=True, check=False).stdout
    m = re.search(r"System-wide memory free percentage:\s*(\d+)%", free)
    swap = subprocess.run(["sysctl", "-n", "vm.swapusage"], capture_output=True, text=True, check=False).stdout
    s = re.search(r"used = ([0-9.]+)M", swap)
    procs = subprocess.run(["ps", "-axo", "pid=,comm="], capture_output=True, text=True, check=False).stdout
    risky = []
    exact = {"ollama", "llama-server", "llama-server.exe", "lms", "lmstudio", "lm-studio",
             "bionic", "mlx", "python", "python3", "python3.11", "python3.12", "python3.13",
             "ollama_llama_server"}
    prefixes = ("qwen", "glm", "olmoe", "kimi", "inkling", "llama-server", "mlx")
    own = {str(os.getpid()), str(os.getppid())}
    for line in procs.splitlines():
        parts = line.split()
        pid = parts[0] if parts else ""
        low = line.lower()
        if pid in own:
            continue
        if "e3b0_campaign" in low or "e3a_runtime_readiness" in low or "python3 -c" in low:
            continue
        base = (parts[1] if len(parts) >= 2 else line.strip()).rsplit("/", 1)[-1].lower()
        if base in exact or base.startswith(prefixes):
            risky.append(base)
    return {
        "memory_free_percent": int(m.group(1)) if m else None,
        "swap_used_mib": float(s.group(1)) if s else None,
        "disk_free_gib": shutil.disk_usage(REPO).free / (1024 ** 3),
        "concurrent_large_model_risk": bool(risky),
        "risk_class_names": sorted(set(risky)),
        "readings_valid": bool(m and s),
    }


def monitor_decision(facts, thresholds=APPROVED_THRESHOLDS, phase="launch") -> dict:
    """Fail-closed admission / runtime decision.

    `phase="launch"` applies the launch thresholds; `phase="runtime"` applies
    the runtime stop thresholds. Every required reading, including the
    competition status, must be present.
    """
    if phase not in ("launch", "runtime"):
        raise ValueError("phase must be 'launch' or 'runtime'")
    if not valid_thresholds(thresholds):
        return {"ok": False, "reason": "threshold profile is not the approved profile",
                "fail_closed": True, "phase": phase}
    if not isinstance(facts, dict):
        return {"ok": False, "reason": "resource facts missing", "fail_closed": True, "phase": phase}
    if facts.get("readings_valid") is not True:
        return {"ok": False, "reason": "loss of safety-critical readings", "fail_closed": True, "phase": phase}
    if "concurrent_large_model_risk" not in facts or facts.get("concurrent_large_model_risk") is None:
        return {"ok": False, "reason": "unresolved concurrent model/serving status",
                "fail_closed": True, "phase": phase}
    if facts.get("concurrent_large_model_risk") is not False:
        return {"ok": False, "reason": "unresolved concurrent model/serving activity",
                "fail_closed": True, "phase": phase}
    mem = facts.get("memory_free_percent")
    swap = facts.get("swap_used_mib")
    disk = facts.get("disk_free_gib")
    if mem is None or swap is None or disk is None:
        return {"ok": False, "reason": "missing resource reading", "fail_closed": True, "phase": phase}
    if phase == "launch":
        if mem < thresholds["launch_free_memory_percent_min"]:
            return {"ok": False, "reason": "free memory below launch threshold",
                    "fail_closed": True, "phase": phase}
        if swap > thresholds["launch_swap_mib_max"]:
            return {"ok": False, "reason": "swap above launch threshold",
                    "fail_closed": True, "phase": phase}
        if disk < thresholds["disk_free_gib_min"]:
            return {"ok": False, "reason": "disk below launch threshold",
                    "fail_closed": True, "phase": phase}
    else:
        if mem < thresholds["runtime_free_memory_percent_stop"]:
            return {"ok": False, "reason": "runtime free-memory stop condition",
                    "fail_closed": True, "phase": phase}
        if swap > thresholds["runtime_swap_mib_stop"]:
            return {"ok": False, "reason": "runtime swap stop condition",
                    "fail_closed": True, "phase": phase}
    return {"ok": True, "reason": f"{phase} thresholds satisfied", "fail_closed": False, "phase": phase}


def fresh_admission_facts(executable, model_gguf, tokenizer, arm, thresholds=APPROVED_THRESHOLDS) -> dict:
    identity = isolated_identity_binding(executable, model_gguf, tokenizer)
    facts = resource_facts()
    arm_data = canonical_arm(arm)
    return {
        "identity": identity,
        "resources": facts,
        "arm": arm_data["id"],
        "thresholds_valid": valid_thresholds(thresholds),
        "environment": sanitized_env(arm_data["id"]),
        "monitor_decision": monitor_decision(facts, thresholds, phase="launch"),
        "cpu_path_evidence_status": "UNAVAILABLE_NO_RUNTIME_EVIDENCE",
        "unintended_metal_claim": ("NOT_PROVEN_NO_CONTROL"
                                   if arm_data["compute"] == "CPU_ONLY" else "NOT_EVALUATED"),
    }


# --------------------------------------------------------------------------
# Authorization record and campaign ledger
# --------------------------------------------------------------------------

def _sign_record(record: dict, key: bytes) -> str:
    payload = {k: v for k, v in record.items() if k != "signature"}
    return hmac.new(key, canonical_json(payload), hashlib.sha256).hexdigest()


def provision_campaign(*, ledger_path, lock_path, campaign_id, key_path,
                        implementation_revision, synthetic_child_path,
                        engine_executable_path=None,
                        authority=AUTHORITY_KIND, arms=None) -> dict:
    """Establish a campaign: designate its single ledger/lock and authority."""
    if authority != AUTHORITY_KIND:
        raise ValueError("only synthetic authority is available in E3B0R1")
    if not parse_revision(implementation_revision):
        raise ValueError("invalid implementation revision")
    ledger_path, lock_path = Path(ledger_path), Path(lock_path)
    if ledger_path.exists():
        raise RuntimeError("campaign ledger already exists; refusing to reset")
    ledger_path.parent.mkdir(parents=True, exist_ok=True)
    lock_path.parent.mkdir(parents=True, exist_ok=True)
    lock_path.touch(exist_ok=True)
    ledger = {"schema": "c30e.e3b0.campaign-ledger/2", "campaign_id": campaign_id,
              "attempts": [], "max_attempts": MAX_ATTEMPTS, "one_per_arm": ONE_PER_ARM}
    atomic_write_json(ledger_path, ledger)
    record = {
        "schema": AUTH_SCHEMA,
        "campaign_id": campaign_id,
        "authority": authority,
        "implementation_revision": implementation_revision,
        "approved_engine_executable_sha256": APPROVED_EXECUTABLE_SHA256,
        "synthetic_child_sha256": sha256_file(synthetic_child_path),
        "synthetic_engine_sha256": (sha256_file(engine_executable_path)
                                    if engine_executable_path else None),
        "arms": list(arms or [a["id"] for a in ARMS]),
        "max_attempts": MAX_ATTEMPTS,
        "thresholds_sha256": thresholds_digest(),
        "ledger_path": str(ledger_path.resolve()),
        "lock_path": str(lock_path.resolve()),
        "established": True,
    }
    key = Path(key_path).read_bytes()
    record["signature"] = _sign_record(record, key)
    auth_path = ledger_path.parent / (ledger_path.stem + ".authorization.json")
    atomic_write_json(auth_path, record)
    return record


def load_authorization(auth_path, key_path) -> dict:
    """Load and verify an externally supplied authorization record."""
    try:
        record = json.loads(Path(auth_path).read_text())
    except Exception as exc:
        raise RuntimeError(f"authorization record unreadable: {exc}") from exc
    if not isinstance(record, dict) or record.get("schema") != AUTH_SCHEMA:
        raise RuntimeError("authorization record schema invalid")
    key = Path(key_path).read_bytes()
    expected = _sign_record(record, key)
    if not hmac.compare_digest(expected, str(record.get("signature", ""))):
        raise RuntimeError("authorization record signature invalid")
    if record.get("authority") != AUTHORITY_KIND:
        raise RuntimeError("authorization authority kind is not available")
    if not parse_revision(record.get("implementation_revision")):
        raise RuntimeError("authorization implementation revision invalid")
    if record.get("approved_engine_executable_sha256") != APPROVED_EXECUTABLE_SHA256:
        raise RuntimeError("authorization executable identity is not the approved identity")
    if record.get("authority") == AUTHORITY_KIND:
        synthetic_engine = record.get("synthetic_engine_sha256")
        if not (isinstance(synthetic_engine, str) and re.fullmatch(r"[0-9a-f]{64}", synthetic_engine)):
            raise RuntimeError("authorization does not bind a synthetic engine identity")
    elif record.get("engine_executable_sha256") != APPROVED_EXECUTABLE_SHA256:
        raise RuntimeError("authorization executable identity is not the approved identity")
    if record.get("thresholds_sha256") != thresholds_digest():
        raise RuntimeError("authorization threshold profile is not the approved profile")
    if record.get("max_attempts") != MAX_ATTEMPTS:
        raise RuntimeError("authorization attempt budget is not the approved budget")
    arms = record.get("arms")
    if not isinstance(arms, list) or set(arms) != set(ARM_BY_ID):
        raise RuntimeError("authorization arm set is not the canonical arm set")
    for field in ("campaign_id", "ledger_path", "lock_path", "synthetic_child_sha256"):
        if not record.get(field):
            raise RuntimeError(f"authorization record missing {field}")
    return record


def load_ledger(path):
    path = Path(path)
    if not path.exists():
        raise RuntimeError("campaign ledger missing; refusing to reset budget")
    try:
        ledger = json.loads(path.read_text())
    except Exception as exc:
        raise RuntimeError(f"campaign ledger unreadable; refusing to reset budget: {exc}") from exc
    if not isinstance(ledger, dict) or not isinstance(ledger.get("attempts"), list):
        raise RuntimeError("campaign ledger malformed; refusing to reset budget")
    return ledger


def atomic_write_json(path, data):
    """Durable atomic write (file contents and directory entry fsynced)."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + f".tmp.{os.getpid()}.{time.time_ns()}")
    with open(tmp, "w") as fh:
        fh.write(json.dumps(data, indent=2, sort_keys=True) + "\n")
        fh.flush()
        os.fsync(fh.fileno())
    os.replace(tmp, path)
    try:
        dfd = os.open(str(path.parent), os.O_RDONLY)
        try:
            os.fsync(dfd)
        finally:
            os.close(dfd)
    except OSError:
        pass


@contextmanager
def campaign_lock(path, timeout=1.0):
    """Exclusive campaign execution lock; contention fails closed."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    fh = open(path, "a")
    fh.flush()
    os.fsync(fh.fileno())
    try:
        import fcntl
        try:
            fcntl.flock(fh.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            raise RuntimeError("exclusive campaign execution lock is unavailable")
        yield
    finally:
        try:
            import fcntl
            fcntl.flock(fh.fileno(), fcntl.LOCK_UN)
        except Exception:
            pass
        fh.close()


def reserve_attempt(ledger_path, *, arm, campaign_id, authorization) -> dict:
    """Durably reserve one attempt before any process creation.

    Authorization must be a verified authorization record; a public constant
    or an empty/unverified mapping is refused.
    """
    if not isinstance(authorization, dict) or authorization.get("schema") != AUTH_SCHEMA:
        raise RuntimeError("independent campaign authorization record required")
    if "signature" not in authorization:
        raise RuntimeError("independent campaign authorization record required")
    if authorization.get("campaign_id") != campaign_id:
        raise RuntimeError("authorization is not bound to this campaign identity")
    canonical = canonical_arm(arm)
    ledger_path = Path(ledger_path)
    if ledger_path.resolve() != Path(authorization["ledger_path"]).resolve():
        raise RuntimeError("ledger path is not the designated campaign ledger")
    ledger = load_ledger(ledger_path)
    if ledger.get("campaign_id") != campaign_id:
        raise RuntimeError("ledger campaign identity contradicts authorization")
    if ledger.get("max_attempts") != MAX_ATTEMPTS:
        raise RuntimeError("ledger attempt budget is not the approved budget")
    if len(ledger.get("attempts", [])) >= MAX_ATTEMPTS:
        raise RuntimeError("campaign launch budget exhausted")
    if any(a.get("arm") == canonical["id"] for a in ledger.get("attempts", [])):
        raise RuntimeError("at most one attempt per arm")
    attempt = {"arm": canonical["id"], "campaign_id": campaign_id,
               "reserved_at": datetime.now(timezone.utc).isoformat(),
               "implementation_revision": authorization.get("implementation_revision"),
               "status": "RESERVED"}
    ledger["attempts"].append(attempt)
    atomic_write_json(ledger_path, ledger)
    return attempt


def finalize_attempt(ledger_path, arm, status, evidence=None) -> dict:
    ledger = load_ledger(ledger_path)
    for attempt in ledger.get("attempts", []):
        if attempt.get("arm") == arm and attempt.get("status") == "RESERVED":
            attempt["status"] = status
            attempt["evidence"] = evidence
            attempt["finalized_at"] = datetime.now(timezone.utc).isoformat()
            atomic_write_json(ledger_path, ledger)
            return attempt
    raise RuntimeError("reservation not found")


# --------------------------------------------------------------------------
# Supervisor
# --------------------------------------------------------------------------

def _group_alive(pgid) -> bool:
    try:
        os.killpg(pgid, 0)
        return True
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    except OSError as exc:
        if exc.errno == errno.ESRCH:
            return False
        return True


def _group_members(pgid):
    out = subprocess.run(["ps", "-axo", "pid=,pgid="], capture_output=True, text=True, check=False).stdout
    members = []
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[1].isdigit() and int(parts[1]) == int(pgid):
            members.append(int(parts[0]))
    return members


def _kill_process_group(pgid, timeout=FORCED_CLEANUP_SECONDS) -> dict:
    try:
        os.killpg(pgid, signal.SIGKILL)
    except ProcessLookupError:
        return {"ok": True, "reason": "group already gone"}
    except Exception as exc:
        return {"ok": False, "reason": f"forced cleanup failed: {exc}"}
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if not _group_alive(pgid) and not _group_members(pgid):
            return {"ok": True, "reason": "bounded forced cleanup performed"}
        time.sleep(0.05)
    return {"ok": False, "reason": "owned group members survived forced cleanup",
            "surviving_pids": _group_members(pgid)}


def stop_child_group(proc, deadline_seconds=OUTER_SECONDS, graceful_seconds=GRACEFUL_SECONDS,
                     forced_cleanup_seconds=FORCED_CLEANUP_SECONDS) -> dict:
    """Stop only the owned child group; verify no owned survivor remains."""
    started = time.monotonic()
    deadline = started + deadline_seconds
    while time.monotonic() < deadline:
        if proc.poll() is not None:
            return {"ok": True, "reason": "child exited", "elapsed_seconds": time.monotonic() - started,
                    "cleanup_reason": None, "bounded": True, "surviving_owned": []}
        time.sleep(0.05)
    try:
        os.killpg(proc.pid, signal.SIGTERM)
    except ProcessLookupError:
        pass
    try:
        proc.wait(timeout=graceful_seconds)
    except Exception:
        pass
    try:
        os.killpg(proc.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    try:
        proc.wait(timeout=forced_cleanup_seconds)
    except Exception:
        pass
    cleanup = _kill_process_group(proc.pid, forced_cleanup_seconds)
    survivors = _group_members(proc.pid)
    return {"ok": cleanup["ok"] and not survivors,
            "reason": cleanup["reason"],
            "elapsed_seconds": time.monotonic() - started,
            "cleanup_reason": "bounded process-group cleanup",
            "bounded": True, "surviving_owned": survivors}


def owned_descendant_cleanup(child_pgid, timeout=FORCED_CLEANUP_SECONDS) -> dict:
    """Cleanup only the tracked child's process group."""
    return _kill_process_group(child_pgid, timeout)


def synth_run(command, timeout=OUTER_SECONDS, env=None,
              graceful_seconds=GRACEFUL_SECONDS,
              forced_cleanup_seconds=FORCED_CLEANUP_SECONDS) -> dict:
    """Run a harmless synthetic child under the bounded supervisor."""
    proc = subprocess.Popen(command, start_new_session=True, stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL, env=env)
    result = stop_child_group(proc, timeout, graceful_seconds, forced_cleanup_seconds)
    return {"command": command, "elapsed_seconds": result["elapsed_seconds"],
            "stopped": result["ok"], "cleanup_reason": result["cleanup_reason"],
            "returncode": proc.returncode, "surviving_owned": result["surviving_owned"]}


# --------------------------------------------------------------------------
# Typed publication projection
# --------------------------------------------------------------------------

PUBLICATION_ENUMS = {
    "arm_id": set(ARM_BY_ID),
    "compute": {"CPU_ONLY", "METAL_REQUESTED"},
    "observer": {"ON", "OFF"},
    "outcome": {"OK", "FAILED", "TIMEOUT", "STOPPED"},
    "protocol_result": {"ACCEPTED", "REJECTED", "UNAVAILABLE"},
}
COUNT_FIELDS = {"generated_tokens", "protocol_bytes", "admitted_events", "lost_events",
                "capture_bytes"}
RECORDER_COUNT_FIELDS = {"admitted_events", "lost_events", "capture_bytes"}
FORBIDDEN_KEYS = {"prompt", "completion", "completions", "token_ids", "tokens",
                   "credentials", "credential", "secret", "absolute_path", "path",
                   "environment", "env", "process", "process_dump", "memory",
                   "raw", "stdout", "stderr"}


def _scan_private(value, trail="") -> list:
    hits = []
    if isinstance(value, dict):
        for key, item in value.items():
            if str(key).lower() in FORBIDDEN_KEYS:
                hits.append(f"{trail}{key}")
            hits.extend(_scan_private(item, f"{trail}{key}."))
    elif isinstance(value, (list, tuple)):
        for index, item in enumerate(value):
            hits.extend(_scan_private(item, f"{trail}{index}."))
    elif isinstance(value, str):
        if value.startswith("/") or value.startswith("~"):
            hits.append(f"{trail}absolute_path")
    return hits


def prepare_publication(record) -> dict:
    """Explicit typed, bounded publication projection.

    Only recognized fields with fixed types/enumerations are emitted. Nested
    dictionaries, arbitrary raw strings, private keys and absolute paths are
    rejected. Observer-OFF arms may not publish recorder-derived counts.
    """
    if not isinstance(record, dict):
        return {"allowed": False, "reason": "publication record must be a mapping"}
    private = _scan_private(record)
    if private:
        return {"allowed": False, "reason": "private/raw evidence present", "present_classes": sorted(set(private))}
    projection = {}
    for field, allowed in PUBLICATION_ENUMS.items():
        if field in record:
            value = record[field]
            if not isinstance(value, str) or value not in allowed:
                return {"allowed": False, "reason": f"field {field} is not an approved value"}
            projection[field] = value
    counts = record.get("bounded_counts")
    if counts is not None:
        if not isinstance(counts, dict):
            return {"allowed": False, "reason": "bounded_counts must be a mapping"}
        if set(counts) - COUNT_FIELDS:
            return {"allowed": False, "reason": "bounded_counts contains an unapproved field"}
        for key, value in counts.items():
            if not isinstance(value, int) or isinstance(value, bool) or value < 0:
                return {"allowed": False, "reason": f"bounded_counts[{key}] must be a non-negative integer"}
        projection["bounded_counts"] = dict(counts)
    allowlist = record.get("config_allowlist")
    if allowlist is not None:
        if not isinstance(allowlist, dict):
            return {"allowed": False, "reason": "config_allowlist must be a mapping"}
        for key, value in allowlist.items():
            if key not in COMMON_ENV and key not in {"COLI_METAL_IQ2_XXS", "COLI_METAL_IQ2_ZC_REG",
                                                      "C30E_CCTV", "C30E_CCTV_METAL"}:
                return {"allowed": False, "reason": f"config_allowlist key {key} is not allowlisted"}
            if not isinstance(value, str) or len(value) > 32:
                return {"allowed": False, "reason": f"config_allowlist[{key}] is not a bounded string"}
        projection["config_allowlist"] = dict(allowlist)
    bindings = record.get("integrity_bindings")
    if bindings is not None:
        if not isinstance(bindings, list) or len(bindings) > 16:
            return {"allowed": False, "reason": "integrity_bindings must be a bounded list"}
        for value in bindings:
            if not isinstance(value, str) or not re.fullmatch(r"[0-9a-f]{64}", value):
                return {"allowed": False, "reason": "integrity binding must be a sha256 digest"}
        projection["integrity_bindings"] = list(bindings)
    arm_id = projection.get("arm_id")
    observer = projection.get("observer")
    if observer == "OFF" and COUNT_FIELDS and set(projection.get("bounded_counts", {})) & RECORDER_COUNT_FIELDS:
        return {"allowed": False, "reason": "observer-OFF arm may not publish recorder-derived counts"}
    if observer == "ON" and (set(projection.get("bounded_counts", {})) & RECORDER_COUNT_FIELDS) \
            and not projection.get("integrity_bindings"):
        return {"allowed": False, "reason": "recorder-derived counts require integrity bindings"}
    if arm_id is not None:
        canonical = canonical_arm(arm_id)
        if "compute" in projection and projection["compute"] != canonical["compute"]:
            return {"allowed": False, "reason": "publication compute contradicts canonical arm"}
        if observer is not None and observer != canonical["observer"]:
            return {"allowed": False, "reason": "publication observer contradicts canonical arm"}
    return {"allowed": True,
            "compact_evidence": projection,
            "publication_scope": "derived counts/classification/configuration allowlist/integrity bindings only",
            "observer_evidence": "recorder-derived counts require accepted extraction and integrity binding; "
                                  "OFF arms publish no recorder evidence"}


# --------------------------------------------------------------------------
# Integrated synthetic execution workflow
# --------------------------------------------------------------------------

def _identity_probe(path):
    return sha256_file(path)


def execute_synthetic_arm(*, authorization_path, key_path, arm_id, command,
                           campaign_id, implementation_revision,
                           engine_executable, model_gguf, tokenizer,
                           synthetic_child_path=None,
                           resource_probe=None, runtime_probe=None,
                           deadline_seconds=OUTER_SECONDS,
                           graceful_seconds=GRACEFUL_SECONDS,
                           forced_cleanup_seconds=FORCED_CLEANUP_SECONDS,
                           monitor_interval=0.2) -> dict:
    """One bounded execution workflow exercised through synthetic children only.

    Every prerequisite is checked before process creation. The real Colibri
    engine is never launched by this function: `command` must be a synthetic
    child whose hash is bound by the authorization record. The campaign lock is
    taken before identity/admission work so that reservation and execution are
    serialized under one lock.
    """
    result = {"schema": "c30e.e3b0r1.execution-result/1", "arm_id": arm_id,
              "campaign_id": campaign_id, "process_created": False,
              "actual_colibri_model_launches": 0, "status": "BLOCKED",
              "reason": None, "cleanup": None, "publication": None}
    try:
        authorization = load_authorization(authorization_path, key_path)
    except (RuntimeError, OSError) as exc:
        result["reason"] = f"authorization refused: {exc}"
        return result
    if authorization["campaign_id"] != campaign_id:
        result["reason"] = "authorization campaign identity mismatch"
        return result
    if authorization["implementation_revision"] != implementation_revision:
        result["reason"] = "authorization implementation revision mismatch"
        return result
    canonical = canonical_arm(arm_id)
    if arm_id not in authorization["arms"]:
        result["reason"] = "arm not authorized"
        return result
    thresholds = dict(APPROVED_THRESHOLDS)
    if not valid_thresholds(thresholds) or thresholds_digest(thresholds) != authorization["thresholds_sha256"]:
        result["reason"] = "threshold profile not approved"
        return result
    ledger_path = Path(authorization["ledger_path"])
    lock_path = Path(authorization["lock_path"])
    probe = resource_probe or resource_facts
    runtime = runtime_probe or probe
    try:
        lock_ctx = campaign_lock(lock_path)
        lock_ctx.__enter__()
    except RuntimeError as exc:
        result["reason"] = f"execution lock unavailable: {exc}"
        return result
    try:
        expected_engine_hash = (authorization.get("synthetic_engine_sha256")
                                if authorization.get("authority") == AUTHORITY_KIND
                                else APPROVED_EXECUTABLE_SHA256)
        identity = isolated_identity_binding(engine_executable, model_gguf, tokenizer,
                                             expected_executable_sha256=expected_engine_hash)
        if not identity["ok"]:
            result["reason"] = f"identity binding failed: {identity['reason']}"
            return result
        # The real engine identity is recorded when the accepted build artifact
        # is present; it is never launched here.
        real_engine = REPO / "c/qwen36"
        if real_engine.is_file():
            real_hash = sha256_file(real_engine)
            result["real_engine_identity"] = {"present": True,
                                              "matches_approved_identity": real_hash == APPROVED_EXECUTABLE_SHA256,
                                              "sha256": real_hash}
            if real_hash != APPROVED_EXECUTABLE_SHA256:
                result["reason"] = "accepted engine artifact does not match the approved identity"
                return result
        else:
            result["real_engine_identity"] = {"present": False,
                                              "matches_approved_identity": None,
                                              "sha256": None}
        child_path = Path(synthetic_child_path or command[0])
        if not child_path.is_file():
            result["reason"] = "synthetic child executable missing"
            return result
        if sha256_file(child_path) != authorization["synthetic_child_sha256"]:
            result["reason"] = "synthetic child identity is not the authorized identity"
            return result
        try:
            ledger = load_ledger(ledger_path)
        except RuntimeError as exc:
            result["reason"] = str(exc)
            return result
        if ledger.get("campaign_id") != campaign_id:
            result["reason"] = "ledger campaign identity contradicts authorization"
            return result
        facts = probe()
        decision = monitor_decision(facts, thresholds, phase="launch")
        if not decision["ok"]:
            result["reason"] = f"fresh admission refused: {decision['reason']}"
            return result
        try:
            reserve_attempt(ledger_path, arm=canonical["id"], campaign_id=campaign_id,
                            authorization=authorization)
        except RuntimeError as exc:
            result["reason"] = f"attempt reservation refused: {exc}"
            return result
        env = sanitized_env(canonical["id"])
        result["process_created"] = True
        started = time.monotonic()
        deadline = started + deadline_seconds
        status = "COMPLETED"
        reason = None
        proc = None
        try:
            proc = subprocess.Popen(list(command), env=env, start_new_session=True,
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            while proc.poll() is None and time.monotonic() < deadline:
                runtime_facts = runtime()
                runtime_decision = monitor_decision(runtime_facts, thresholds, phase="runtime")
                if not runtime_decision["ok"]:
                    status = "STOPPED"
                    reason = f"runtime monitor stop: {runtime_decision['reason']}"
                    break
                time.sleep(monitor_interval)
            if proc.poll() is None and time.monotonic() >= deadline:
                status = "TIMEOUT"
                reason = "outer execution deadline expired"
            elif proc.poll() is not None:
                # Parent exit alone does not establish group cleanup.
                survivors = [pid for pid in _group_members(proc.pid) if pid != proc.pid]
                if survivors:
                    status = "FAILED"
                    reason = "owned child survived parent exit"
                    try:
                        os.killpg(proc.pid, signal.SIGTERM)
                    except ProcessLookupError:
                        pass
                    time.sleep(0.1)
                    _kill_process_group(proc.pid, forced_cleanup_seconds)
                    try:
                        proc.wait(timeout=forced_cleanup_seconds)
                    except Exception:
                        pass
            cleanup = stop_child_group(proc, deadline_seconds=max(0.0, deadline - time.monotonic()),
                                       graceful_seconds=graceful_seconds,
                                       forced_cleanup_seconds=forced_cleanup_seconds)
            result["cleanup"] = cleanup
            if cleanup.get("surviving_owned"):
                status = "FAILED"
                reason = "owned process group members survived cleanup"
            elif status == "COMPLETED" and proc.returncode != 0:
                status = "FAILED"
                reason = f"child exited with status {proc.returncode}"
        except Exception as exc:
            status = "FAILED"
            reason = f"execution error: {type(exc).__name__}: {exc}"
            if proc is not None and proc.poll() is None:
                result["cleanup"] = stop_child_group(proc, deadline_seconds=0,
                                                    graceful_seconds=graceful_seconds,
                                                    forced_cleanup_seconds=forced_cleanup_seconds)
        finally:
            try:
                finalize_attempt(ledger_path, canonical["id"], status,
                                 {"reason": reason,
                                  "cleanup_ok": bool((result.get("cleanup") or {}).get("ok"))})
            except RuntimeError:
                pass
        result["status"] = status
        result["reason"] = reason
        result["elapsed_seconds"] = time.monotonic() - started
        result["publication"] = prepare_publication({
            "arm_id": canonical["id"],
            "compute": canonical["compute"],
            "observer": canonical["observer"],
            "outcome": {"COMPLETED": "OK", "FAILED": "FAILED", "TIMEOUT": "TIMEOUT",
                        "STOPPED": "STOPPED"}.get(status, "FAILED"),
            "protocol_result": "UNAVAILABLE",
            "config_allowlist": {k: env[k] for k in sorted(env)},
        })
    except Exception as exc:
        result["status"] = "BLOCKED"
        result["reason"] = f"execution refused: {type(exc).__name__}: {exc}"
    finally:
        try:
            lock_ctx.__exit__(None, None, None)
        except Exception:
            pass
    return result
