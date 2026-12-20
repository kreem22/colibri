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
import math
import os
import re
import shutil
import signal
import subprocess
import sys
import threading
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
RECOVERY_SCHEMA = "c30e.e3b1a.recovery/1"
AUTHORITY_KIND = "SYNTHETIC_ONLY"

# Retained only as a compatibility marker for the E3B0 public-constant
# residual control. It grants nothing.
DEPRECATED_PUBLIC_TOKEN = "E3B0_INDEPENDENT_EXACT_LAUNCH_AUTHORITY"

# Bounded upper values for publishable numeric counts. These are the accepted
# campaign bounds (two generated tokens, small protocol record, 965-event
# capture plan, single 64 MiB capture ceiling).
COUNT_BOUNDS = {
    "generated_tokens": 2,
    "protocol_bytes": 65536,
    "admitted_events": 965,
    "lost_events": 965,
    "capture_bytes": 64 * 1024 * 1024,
}

# Safety probes are bounded in time; a stalled or missing probe must fail closed.
PROCESS_DISCOVERY_TIMEOUT_SECONDS = 5.0
PROBE_TIMEOUT_SECONDS = 5.0

# Process groups owned by this campaign. Only these groups may be excluded from
# competition scanning or signalled during cleanup.
OWNED_PROCESS_GROUPS = set()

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


def actual_implementation_revision() -> str:
    """The revision actually checked out, not a caller-supplied string."""
    try:
        run = subprocess.run(["git", "-C", str(REPO), "rev-parse", "HEAD"],
                             capture_output=True, text=True, check=False,
                             timeout=PROBE_TIMEOUT_SECONDS)
    except (OSError, subprocess.TimeoutExpired):
        return ""
    rev = run.stdout.strip() if run.returncode == 0 else ""
    return rev if parse_revision(rev) else ""


def invocation_fingerprint(command) -> str:
    """Bind the exact executed invocation: executable, arguments and the
    content of any script/file argument (interpreter-based fixtures)."""
    if not isinstance(command, (list, tuple)) or not command or not all(
            isinstance(arg, str) for arg in command):
        return ""
    pieces = []
    for arg in command:
        candidate = Path(arg)
        if len(arg) <= 4096:
            try:
                if candidate.is_file():
                    pieces.append({"arg": arg, "file_sha256": sha256_file(candidate)})
                    continue
            except OSError:
                pass
        pieces.append({"arg": arg})
    return hashlib.sha256(canonical_json(pieces)).hexdigest()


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

def _bounded_probe(command):
    """Run a safety probe with a hard time bound and exit-status checking."""
    try:
        run = subprocess.run(command, capture_output=True, text=True, check=False,
                             timeout=PROBE_TIMEOUT_SECONDS)
    except (OSError, subprocess.TimeoutExpired):
        return None
    if run.returncode != 0:
        return None
    return run.stdout


def classify_processes(lines, *, own_pid=None, own_pgid=None,
                       owned_pgids=None, parent_pid=None,
                       owned_pids=None) -> dict:
    """Classify competing processes using process-group/ownership authority.

    Only processes outside the campaign's own process group and outside the
    explicitly registered owned groups are candidates. Engine names are never
    used to exempt a process; ownership is.

    E3B1C-F01: `owned_pids` (default None preserves accepted behaviour) is an
    additional ownership authority for processes verified by creation and
    ancestry even when they live in a *different* process group (LLDB's
    debugserver and inferior). Group exemption is granted only for groups
    explicitly supplied as owned; a group is never registered from a name.
    """
    own_pid = own_pid if own_pid is not None else os.getpid()
    parent_pid = parent_pid if parent_pid is not None else os.getppid()
    try:
        own_pgid = own_pgid if own_pgid is not None else os.getpgrp()
    except OSError:
        own_pgid = -1
    owned = set(int(p) for p in (owned_pgids or ())) | {int(own_pgid)}
    verified_pids = set(int(p) for p in (owned_pids or ()))
    exact = {"ollama", "llama-server", "llama-server.exe", "lms", "lmstudio", "lm-studio",
             "bionic", "mlx", "python", "python3", "python3.11", "python3.12", "python3.13",
             "ollama_llama_server"}
    prefixes = ("qwen", "glm", "olmoe", "kimi", "inkling", "llama-server", "mlx")
    if not isinstance(lines, (list, tuple)) or len(lines) == 0:
        # A successful probe that returns no process rows is incomplete
        # discovery, not proof that no competing process exists.
        return {"concurrent_large_model_risk": None, "risk_class_names": [],
                "process_discovery_status": "empty"}
    risky = []
    for line in lines:
        parts = line.split()
        if not parts:
            continue
        if len(parts) < 2:
            return {"concurrent_large_model_risk": None, "risk_class_names": [],
                    "process_discovery_status": "malformed"}
        try:
            pid, pgid = int(parts[0]), int(parts[1])
        except ValueError:
            return {"concurrent_large_model_risk": None, "risk_class_names": [],
                    "process_discovery_status": "malformed"}
        comm = parts[2] if len(parts) >= 3 else parts[1]
        if pid in (own_pid, parent_pid) or pid in verified_pids or pgid in owned:
            continue
        base = comm.rsplit("/", 1)[-1].lower()
        if base in exact or base.startswith(prefixes):
            risky.append(base)
    return {"concurrent_large_model_risk": bool(risky),
            "risk_class_names": sorted(set(risky)),
            "process_discovery_status": "ok"}


def _resource_numeric_facts() -> dict:
    """Memory, swap and disk readings only; shared by both resource paths."""
    free = _bounded_probe(["memory_pressure", "-Q"])
    m = re.search(r"System-wide memory free percentage:\s*(\d+)%", free) if free else None
    swap = _bounded_probe(["sysctl", "-n", "vm.swapusage"])
    s = re.search(r"used = ([0-9.]+)M", swap) if swap else None
    mem = int(m.group(1)) if m else None
    swap_mib = float(s.group(1)) if s else None
    if mem is not None and not (0 <= mem <= 100):
        mem = None
    if swap_mib is not None and (not math.isfinite(swap_mib) or swap_mib < 0 or swap_mib > 1_000_000_000):
        swap_mib = None
    try:
        disk = shutil.disk_usage(REPO).free / (1024 ** 3)
        if not math.isfinite(disk) or disk < 0:
            disk = None
    except OSError:
        disk = None
    return {"memory_free_percent": mem, "swap_used_mib": swap_mib,
            "disk_free_gib": disk,
            "readings_valid": mem is not None and swap_mib is not None and disk is not None}


def resource_facts() -> dict:
    """Fresh, fail-closed resource observation.

    A failed, missing, malformed or unparseable probe yields no usable reading;
    failed process discovery yields an *unknown* competition status, never an
    assertion that no competing process exists.
    """
    facts = _resource_numeric_facts()
    procs = _bounded_probe(["ps", "-axo", "pid=,pgid=,comm="])
    if procs is None:
        process_state = {"concurrent_large_model_risk": None, "risk_class_names": [],
                         "process_discovery_status": "failed"}
    else:
        process_state = classify_processes(procs.splitlines(),
                                           owned_pgids=OWNED_PROCESS_GROUPS)
    return {**facts,
            "concurrent_large_model_risk": process_state["concurrent_large_model_risk"],
            "risk_class_names": process_state["risk_class_names"],
            "process_discovery_status": process_state["process_discovery_status"]}


# --------------------------------------------------------------------------
# E3B1C-F01: verified supervised process ownership
# --------------------------------------------------------------------------
# The historical classifier excluded only registered process groups. LLDB
# launches debugserver and the inferior in their OWN process groups, so the
# campaign's own qwen-prefixed inferior was classified as competing activity
# and only the debugger group was cleaned up. Ownership is now established by
# verified process creation plus ancestry from the created child, and is
# carried as identity (pid, ppid, pgid, start marker) through reparenting and
# intermediate debugger exit. Names never grant ownership or exemption.

TOPOLOGY_OBSERVATION_SCHEMA = "c30e.e3b1c-f01.process-topology/1"
MAX_OBSERVED_OWNED = 64


def _alive_process_row(row) -> bool:
    """A zombie/defunct entry is an exited process, not a live owned target."""
    if not isinstance(row, dict):
        return False
    state = str(row.get("stat", ""))
    comm = str(row.get("comm", ""))
    return "Z" not in state and comm != "<defunct>"
MAX_STOP_EVIDENCE_BYTES = 8192
EVIDENCE_FORBIDDEN_MARKERS = ("/Users/", "SNAP=", "M5B_NONCE=", "M5B_BOUNDARY=",
                              "authority.key", "BEGIN PRIVATE KEY")


def sanitize_evidence(obj):
    """Recursively cap and redact diagnostic material before it is retained."""
    if isinstance(obj, dict):
        return {str(k): sanitize_evidence(v) for k, v in obj.items()
                if str(k) not in ("signature", "key", "key_path", "authorization_path")}
    if isinstance(obj, (list, tuple)):
        return [sanitize_evidence(v) for v in list(obj)[:8]]
    if isinstance(obj, str) and any(m in obj for m in EVIDENCE_FORBIDDEN_MARKERS):
        return "[REDACTED]"
    return obj


def contains_forbidden_evidence(obj) -> bool:
    if isinstance(obj, dict):
        return any(contains_forbidden_evidence(v) for v in obj.values())
    if isinstance(obj, (list, tuple)):
        return any(contains_forbidden_evidence(v) for v in obj)
    return isinstance(obj, str) and any(m in obj for m in EVIDENCE_FORBIDDEN_MARKERS)


def observe_process_topology(timeout=PROCESS_DISCOVERY_TIMEOUT_SECONDS) -> dict:
    """One bounded process observation with identity tokens.

    ``lstart`` supplies a start marker so a reused PID is not mistaken for a
    previously verified process. The returned rows are the single consistent
    observation used for BOTH ownership verification and competition
    classification on the ownership-aware runtime path.
    """
    try:
        probe = subprocess.run(["ps", "-axo", "pid=,ppid=,pgid=,stat=,lstart=,comm="],
                               capture_output=True, text=True, check=False,
                               timeout=timeout)
        if probe.returncode != 0:
            return {"schema": TOPOLOGY_OBSERVATION_SCHEMA, "status": "failed", "rows": []}
        out = probe.stdout
    except (OSError, subprocess.TimeoutExpired):
        return {"schema": TOPOLOGY_OBSERVATION_SCHEMA, "status": "failed", "rows": []}
    if not out or not out.strip():
        return {"schema": TOPOLOGY_OBSERVATION_SCHEMA, "status": "empty", "rows": []}
    rows = []
    for line in out.splitlines():
        parts = line.split()
        if len(parts) < 10 or not (parts[0].isdigit() and parts[1].isdigit()
                                   and parts[2].isdigit()):
            return {"schema": TOPOLOGY_OBSERVATION_SCHEMA, "status": "malformed", "rows": []}
        if not (parts[8].isdigit() and len(parts[8]) == 4):
            return {"schema": TOPOLOGY_OBSERVATION_SCHEMA, "status": "malformed", "rows": []}
        rows.append({"pid": int(parts[0]), "ppid": int(parts[1]),
                     "pgid": int(parts[2]), "stat": parts[3],
                     "start": " ".join(parts[4:9]),
                     "comm": " ".join(parts[9:]).rsplit("/", 1)[-1]})
    return {"schema": TOPOLOGY_OBSERVATION_SCHEMA, "status": "ok", "rows": rows}


class OwnedProcessTopology:
    """Verified ownership of the process tree created by one supervised child.

    Root authority comes ONLY from explicit adoption at verified creation. It
    is never inferred later from a matching PPID, so a reused PID cannot be
    silently re-enrolled. Ownership grows to processes whose parent is already
    verified in one observation (ancestry), and identity is the start marker,
    so reparenting after an intermediate debugger exit is retained. The start
    marker from ``ps`` has only seconds resolution: it is NOT a race-free
    identity guarantee. Any mismatch, duplicate or incomplete observation is
    ambiguous and fails closed; cleanup works on a frozen private clone so an
    abandoned timed-out probe worker cannot change ownership state.
    """

    IDENTITY_PRECISION = ("seconds-resolution ps lstart; not a race-free "
                          "identity guarantee; fail closed on any mismatch")

    def __init__(self, root_pid, supervisor_pid=None):
        self.root_pid = int(root_pid)
        self.supervisor_pid = int(supervisor_pid if supervisor_pid is not None else os.getpid())
        self._identities = {}
        self._root_identity = None
        self._root_dropped = False
        self._adoption_attempted = False
        self.unresolved_observation_gap = False
        self._rows = []
        self._lock = threading.RLock()
        self._frozen = False
        self._ignored_while_frozen = 0
        self.status = "unobserved"
        self.discovery_status = "failed"
        self.ambiguous = True   # ownership unknown until creation is adopted

    def adopt_creation_root(self, observation):
        """Bind the root to the identity observed immediately after creation."""
        with self._lock:
            if self._adoption_attempted or self._frozen:
                return False
            self._adoption_attempted = True
            if not isinstance(observation, dict) or observation.get("status") != "ok":
                self.ambiguous = True
                self.unresolved_observation_gap = True
                self.discovery_status = "failed"
                return False
            rows = observation.get("rows")
            if not self._usable_rows(rows):
                self.ambiguous = True
                self.unresolved_observation_gap = True
                self.discovery_status = "malformed"
                return False
            rows = [r for r in observation.get("rows", [])
                    if isinstance(r.get("pid"), int) and r["pid"] == self.root_pid]
            if len(rows) != 1 or rows[0].get("ppid") != self.supervisor_pid:
                self.ambiguous = True
                self.discovery_status = "unverified-creation"
                return False
            self._identities[self.root_pid] = dict(rows[0])
            self._root_identity = dict(rows[0])
            self._root_dropped = False
            self._rows = observation.get("rows", [])
            self.discovery_status = "ok"
            self.status = "verified"
            self.ambiguous = False
            return True

    def clone(self):
        """Private working copy for cleanup reconciliation."""
        with self._lock:
            other = OwnedProcessTopology(self.root_pid, self.supervisor_pid)
            other._identities = {k: dict(v) for k, v in self._identities.items()}
            other._root_identity = (dict(self._root_identity)
                                    if self._root_identity is not None else None)
            other._root_dropped = self._root_dropped
            other._adoption_attempted = self._adoption_attempted
            other.unresolved_observation_gap = self.unresolved_observation_gap
            other._rows = list(self._rows)
            other._lock = threading.RLock()
            other.status = self.status
            other.discovery_status = self.discovery_status
            other.ambiguous = self.ambiguous
            return other

    def freeze(self):
        """Stop accepting observations (cleanup owns the only mutable clone)."""
        with self._lock:
            self._frozen = True

    @staticmethod
    def _usable_rows(rows):
        if not isinstance(rows, list):
            return False
        seen = set()
        for row in rows:
            if (not isinstance(row, dict)
                    or any(type(row.get(k)) is not int for k in ("pid", "ppid", "pgid"))
                    or any(not isinstance(row.get(k), str) or not row[k]
                           for k in ("start", "stat", "comm"))
                    or row["pid"] in seen):
                return False
            seen.add(row["pid"])
        return True

    def observe(self, observation):
        with self._lock:
            if self._frozen:
                self._ignored_while_frozen += 1
                return self.snapshot()
            if not isinstance(observation, dict):
                observation = {"status": "failed", "rows": []}
            status = observation.get("status")
            rows = observation.get("rows")
            self.discovery_status = status
            if status != "ok" or not self._usable_rows(rows):
                self.ambiguous = True
                self.unresolved_observation_gap = True
                if status == "ok":
                    self.discovery_status = "malformed"
                self._rows = []
                return self.snapshot()
            by_pid = {}
            for row in rows:
                pid = row.get("pid")
                if not isinstance(pid, int) or pid in by_pid:
                    self.ambiguous = True
                    self._rows = []
                    return self.snapshot()
                by_pid[pid] = row
            for pid, identity in list(self._identities.items()):
                current = by_pid.get(pid)
                if current is not None and current["start"] != identity["start"]:
                    del self._identities[pid]
                    self.ambiguous = True
                    if pid == self.root_pid:
                        # Never re-enrol a root whose creation identity changed.
                        self._root_dropped = True
                        self.ambiguous = True
            # No implicit root seeding: authority exists only via adoption.
            if self._root_identity is None or self._root_dropped:
                self.ambiguous = True
                self._rows = rows
                return self.snapshot(rows)
            if self.ambiguous or self.unresolved_observation_gap:
                self._rows = rows
                return self.snapshot(rows)
            # E3B1C-F01R2 invariant (4): new ancestry-derived ownership requires
            # a valid parent identity IN THIS usable observation - present,
            # alive and start-verified. A verified identity that is merely
            # absent from the current observation (exited or reparented)
            # survives as an established descendant identity, but it cannot
            # enrol new descendants while it is not observable: a stale parent
            # identity never grants ownership.
            verified_now = set()
            for pid, current in by_pid.items():
                identity = self._identities.get(pid)
                if (identity is not None and current["start"] == identity["start"]
                        and _alive_process_row(current)):
                    verified_now.add(pid)
            changed = True
            while changed:
                changed = False
                for pid, row in by_pid.items():
                    if pid in self._identities:
                        continue
                    if row["ppid"] in verified_now and _alive_process_row(row):
                        self._identities[pid] = dict(row)
                        verified_now.add(pid)
                        changed = True
            self._rows = rows
            self.status = "verified" if self._identities else "unverified"
            return self.snapshot(rows)

    def authoritative(self) -> bool:
        with self._lock:
            return bool(self._root_adopted() and not self.ambiguous
                        and not self.unresolved_observation_gap
                        and self.discovery_status == "ok"
                        and not self._root_dropped and self._root_identity is not None)

    def _root_adopted(self) -> bool:
        with self._lock:
            return self._root_identity is not None and self.root_pid in self._identities

    def snapshot(self, rows=None):
        """Sanitized, bounded ownership facts for evidence and classification."""
        with self._lock:
            owned = sorted(self._identities)
            observed = rows if rows is not None else self._rows
            groups = {}
            for row in observed:
                if _alive_process_row(row):
                    groups.setdefault(row["pgid"], []).append(row["pid"])
            full_groups = sorted(
                pgid for pgid, members in groups.items()
                if members and all(pid in self._identities for pid in members))
            return {
                "schema": TOPOLOGY_OBSERVATION_SCHEMA,
                "root_pid": self.root_pid,
                "verification_basis": "verified-creation-and-ancestry",
                "identity_precision": self.IDENTITY_PRECISION,
                "authority_ok": self.authoritative(),
                "creation_root_adopted": self._root_adopted(),
                "root_identity_dropped": bool(self._root_dropped),
                "frozen": bool(self._frozen),
                "ignored_observations_while_frozen": self._ignored_while_frozen,
                "status": self.status,
                "discovery_status": self.discovery_status,
                "ambiguous": bool(self.ambiguous),
                "unresolved_observation_gap": self.unresolved_observation_gap,
                "owned_pids": owned[:MAX_OBSERVED_OWNED],
                "fully_owned_pgids": full_groups[:MAX_OBSERVED_OWNED],
                "owned_processes": [
                    {"pid": self._identities[pid]["pid"],
                     "ppid": self._identities[pid]["ppid"],
                     "pgid": self._identities[pid]["pgid"],
                     "comm": self._identities[pid]["comm"]}
                    for pid in owned[:MAX_OBSERVED_OWNED]],
            }

    def verified_targets(self, rows):
        """Snapshot-verified candidates, NOT race-free OS signal authority.

        None denotes unknown authority; only an authoritative observation may
        return an empty verified set. Callers must reconcile these exact rows.
        """
        with self._lock:
            if (not self.authoritative() or not self._usable_rows(rows)
                    or rows != self._rows):
                return None
            by_pid = {}
            for row in rows:
                if isinstance(row.get("pid"), int):
                    by_pid[row["pid"]] = row
            return sorted(pid for pid, identity in self._identities.items()
                          if pid in by_pid and _alive_process_row(by_pid[pid])
                          and by_pid[pid]["start"] == identity["start"])

    def creation_target(self, proc):
        """No fallback signalling: creation identity must have been adopted."""
        return []


def resource_facts_with_ownership(tracker, timeout=PROCESS_DISCOVERY_TIMEOUT_SECONDS) -> dict:
    """Fresh facts from ONE process observation reconciled with ownership.

    The same observation feeds ancestry verification and competition
    classification, so a separately grouped owned inferior cannot be reported
    as competing while an unrelated process in the same host snapshot still
    can. Ambiguous or incomplete ownership stays unknown (fail closed).
    """
    facts = _resource_numeric_facts()
    observation = observe_process_topology(timeout=timeout)
    snapshot = tracker.observe(observation)
    if not snapshot["authority_ok"]:
        process_state = {"concurrent_large_model_risk": None,
                         "risk_class_names": [],
                         "process_discovery_status": observation["status"]}
    else:
        lines = [f"{row['pid']} {row['pgid']} {row['comm']}"
                 for row in observation["rows"]]
        process_state = classify_processes(
            lines, owned_pids=tracker.verified_targets(observation["rows"]),
            owned_pgids=set())
    return {**facts,
            "concurrent_large_model_risk": process_state["concurrent_large_model_risk"],
            "risk_class_names": process_state["risk_class_names"],
            "process_discovery_status": process_state["process_discovery_status"],
            "process_topology": snapshot,
            "classification_basis": "consistent-process-observation"}


def call_with_timeout(fn, timeout):
    """Call `fn` with a hard time bound.

    A blocking probe can never extend the execution deadline: the call is made
    in a worker thread and abandoned (its result ignored) when the bound
    expires.
    """
    box = {}

    def target():
        try:
            box["value"] = fn()
        except BaseException as exc:  # noqa: BLE001 - propagated to the caller
            box["error"] = exc

    worker = threading.Thread(target=target, daemon=True)
    worker.start()
    worker.join(max(0.0, float(timeout)))
    if worker.is_alive():
        return False, None
    if "error" in box:
        raise box["error"]
    return True, box.get("value")


def _finite_in_domain(value, minimum, maximum) -> bool:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        return False
    try:
        number = float(value)
    except (TypeError, ValueError, OverflowError):
        return False
    if not math.isfinite(number):
        return False
    return minimum <= number <= maximum


def monitor_decision(facts, thresholds=APPROVED_THRESHOLDS, phase="launch") -> dict:
    """Fail-closed admission / runtime decision.

    `phase="launch"` applies the launch thresholds; `phase="runtime"` applies
    the runtime stop thresholds. Every required reading, including the
    competition status, must be present, finite and in domain.
    """
    if phase not in ("launch", "runtime"):
        raise ValueError("phase must be 'launch' or 'runtime'")
    def blocked(reason):
        return {"ok": False, "reason": reason, "fail_closed": True, "phase": phase}
    if not valid_thresholds(thresholds):
        return blocked("threshold profile is not the approved profile")
    if not isinstance(facts, dict):
        return blocked("resource facts missing")
    if facts.get("readings_valid") is not True:
        return blocked("loss of safety-critical readings")
    if facts.get("process_discovery_status", "ok") != "ok":
        return blocked("process discovery status is unavailable")
    if "concurrent_large_model_risk" not in facts or facts.get("concurrent_large_model_risk") is None:
        return blocked("unresolved concurrent model/serving status")
    if facts.get("concurrent_large_model_risk") is not False:
        return blocked("unresolved concurrent model/serving activity")
    mem = facts.get("memory_free_percent")
    swap = facts.get("swap_used_mib")
    disk = facts.get("disk_free_gib")
    if not (_finite_in_domain(mem, 0, 100) and _finite_in_domain(swap, 0, 1_000_000_000)
            and _finite_in_domain(disk, 0, 1_000_000)):
        return blocked("non-finite or out-of-domain resource reading")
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
                        synthetic_child_command=None,
                        engine_executable_path=None,
                        authority=AUTHORITY_KIND, arms=None) -> dict:
    """Establish a campaign: designate its single ledger/lock and authority.

    The executed synthetic command (executable and arguments) is bound here.
    `synthetic_child_path` alone is only a compatibility shorthand for a
    single-element command; it can no longer authorize a different invocation.
    """
    if authority != AUTHORITY_KIND:
        raise ValueError("only synthetic authority is available in E3B0R1")
    if not parse_revision(implementation_revision):
        raise ValueError("invalid implementation revision")
    command = [str(a) for a in (synthetic_child_command
                                if synthetic_child_command is not None
                                else [synthetic_child_path])]
    if not command or not command[0] or not Path(command[0]).is_file():
        raise ValueError("synthetic child command must name an existing executable")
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
        "synthetic_child_sha256": sha256_file(command[0]),
        "synthetic_child_invocation": command,
        "synthetic_child_fingerprint": invocation_fingerprint(command),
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
    invocation = record.get("synthetic_child_invocation")
    if (not isinstance(invocation, list) or not invocation
            or not all(isinstance(arg, str) for arg in invocation)):
        raise RuntimeError("authorization does not bind the synthetic child invocation")
    if not re.fullmatch(r"[0-9a-f]{64}", str(record.get("synthetic_child_fingerprint", ""))):
        raise RuntimeError("authorization does not bind the synthetic child fingerprint")
    if sha256_file(invocation[0]) != record["synthetic_child_sha256"]:
        raise RuntimeError("authorization child executable hash contradicts the bound invocation")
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
    if ledger.get("recovery_required") is True:
        raise RuntimeError("campaign blocked pending explicit recovery of an unresolved reservation or cleanup failure")
    if ledger.get("campaign_stop") is not None:
        raise RuntimeError("campaign stopped persistently; further arm admission is refused")
    unresolved = [a.get("arm") for a in ledger.get("attempts", [])
                  if a.get("status") == "RESERVED"]
    if unresolved:
        # An unresolved reservation blocks every later arm, including after a
        # process restart, until explicit recovery resolves it.
        raise RuntimeError("campaign blocked by an unresolved reservation")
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


def stop_campaign(ledger_path, *, reason, evidence=None) -> dict:
    """Persistently stop the campaign so later arms are refused.

    The consumed attempt budget is never replenished and no attempt record is
    removed; recovery must be explicit and separately authorized.
    """
    ledger = load_ledger(ledger_path)
    ledger["campaign_stop"] = {"reason": reason,
                               "at": datetime.now(timezone.utc).isoformat(),
                               "evidence": evidence or {}}
    ledger["recovery_required"] = True
    atomic_write_json(ledger_path, ledger)
    return ledger["campaign_stop"]


def recover_campaign(ledger_path, *, recovery_record, key_path) -> dict:
    """Explicitly recover a stopped campaign.

    The recovery record is externally supplied and HMAC-bound, must name the
    same campaign and state a reason. Recovery never removes attempts and
    never replenishes the consumed launch budget.
    """
    try:
        record = json.loads(Path(recovery_record).read_text())
    except Exception as exc:
        raise RuntimeError(f"recovery record unreadable: {type(exc).__name__}") from exc
    if not isinstance(record, dict) or record.get("schema") != RECOVERY_SCHEMA:
        raise RuntimeError("recovery record schema invalid")
    key = Path(key_path).read_bytes()
    expected = _sign_record(record, key)
    if not hmac.compare_digest(expected, str(record.get("signature", ""))):
        raise RuntimeError("recovery record signature invalid")
    ledger = load_ledger(ledger_path)
    if record.get("campaign_id") != ledger.get("campaign_id"):
        raise RuntimeError("recovery record campaign identity mismatch")
    if not record.get("reason"):
        raise RuntimeError("recovery record must state a reason")
    unresolved = [a for a in ledger.get("attempts", []) if a.get("status") == "RESERVED"]
    if unresolved:
        raise RuntimeError("recovery refused while an attempt remains unresolved")
    ledger.pop("campaign_stop", None)
    ledger["recovery_required"] = False
    ledger["recovered_at"] = datetime.now(timezone.utc).isoformat()
    atomic_write_json(ledger_path, ledger)
    return ledger


def finalize_attempt(ledger_path, arm, status, evidence=None) -> dict:
    ledger = load_ledger(ledger_path)
    for attempt in ledger.get("attempts", []):
        if attempt.get("arm") == arm and attempt.get("status") == "RESERVED":
            attempt["status"] = status
            attempt["evidence"] = evidence
            attempt["finalized_at"] = datetime.now(timezone.utc).isoformat()
            recovery = bool((evidence or {}).get("recovery_required"))
            attempt["recovery_required"] = recovery
            ledger["recovery_required"] = bool(ledger.get("recovery_required")) or recovery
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


def _group_members(pgid, timeout=PROCESS_DISCOVERY_TIMEOUT_SECONDS):
    """Owned-group members, or None when discovery could not be completed.

    Process discovery is time-bounded: an unbounded or failing discovery can
    never be used to claim cleanup success.
    """
    try:
        probe = subprocess.run(["ps", "-axo", "pid=,pgid="], capture_output=True, text=True,
                               check=False, timeout=timeout)
        if probe.returncode != 0:
            return None
        out = probe.stdout
    except (OSError, subprocess.TimeoutExpired):
        return None
    if not out or not out.strip():
        return None
    members = []
    for line in out.splitlines():
        parts = line.split()
        if len(parts) != 2 or not all(p.isdigit() for p in parts):
            return None
        if int(parts[1]) == int(pgid):
            members.append(int(parts[0]))
    return members


def _signal_group(pgid, sig) -> bool:
    """Signal only an owned process group; never a global process match."""
    try:
        os.killpg(int(pgid), sig)
        return True
    except (ProcessLookupError, ValueError, OSError):
        return False


def _kill_process_group(pgid, timeout=FORCED_CLEANUP_SECONDS) -> dict:
    try:
        os.killpg(pgid, signal.SIGKILL)
    except ProcessLookupError:
        return {"ok": True, "reason": "group already gone"}
    except Exception as exc:
        return {"ok": False, "reason": f"forced cleanup failed: {exc}"}
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        members = _group_members(pgid, timeout=max(0.001, deadline - time.monotonic()))
        if members is not None and not _group_alive(pgid) and not members:
            return {"ok": True, "reason": "bounded forced cleanup performed"}
        time.sleep(min(0.05, max(0, deadline - time.monotonic())))
    return {"ok": False, "reason": "owned group members survived forced cleanup",
            "surviving_pids": None}


def stop_child_group(proc, deadline_seconds=None, graceful_seconds=GRACEFUL_SECONDS,
                     forced_cleanup_seconds=FORCED_CLEANUP_SECONDS, immediate=False,
                     owned_topology=None) -> dict:
    """Stop the owned child group and verify group disappearance.

    `immediate=True` is used for safety stops: termination is initiated at once
    instead of waiting out the remaining arm runtime. The graceful and forced
    budgets apply to the *complete* cleanup operation, not to repeated waits.

    E3B1C-F01 (additive; default `owned_topology=None` preserves the accepted
    behaviour exactly): a verified topology contributes separately grouped
    helpers and inferiors to the SAME budget and the SAME survivor check.
    Targets must match their verified start marker; no group is signalled on
    the basis of a name, and incomplete discovery cannot qualify cleanup.
    """
    if owned_topology is not None:
        return stop_owned_topology(proc, tracker=owned_topology,
                                   deadline_seconds=deadline_seconds,
                                   graceful_seconds=graceful_seconds,
                                   forced_cleanup_seconds=forced_cleanup_seconds,
                                   immediate=immediate)
    started = time.monotonic()
    pgid = proc.pid

    if not immediate and deadline_seconds:
        wait_until = started + max(0.0, deadline_seconds)
        while time.monotonic() < wait_until:
            members = _group_members(pgid, timeout=max(0.001, wait_until - time.monotonic()))
            if proc.poll() is not None and members == [] and not _group_alive(pgid):
                return {"ok": True, "reason": "child and owned group exited",
                        "elapsed_seconds": time.monotonic() - started,
                        "cleanup_elapsed_seconds": 0.0, "termination_initiated": False,
                        "initiation_latency_seconds": None, "cleanup_reason": None,
                        "bounded": True, "surviving_owned": []}
            time.sleep(0.05)
    cleanup_started = time.monotonic()
    cleanup_deadline = cleanup_started + max(0.0, graceful_seconds) + max(0.0, forced_cleanup_seconds)
    _signal_group(pgid, signal.SIGTERM)
    initiation_latency = time.monotonic() - cleanup_started
    grace_budget = max(0.0, min(graceful_seconds, cleanup_deadline - time.monotonic()))
    try:
        proc.wait(timeout=grace_budget)
    except Exception:
        pass
    # Liveness requires no discovery subprocess and does not spend the forced
    # budget before SIGKILL. Membership is independently verified below.
    if _group_alive(pgid):
        _signal_group(pgid, signal.SIGKILL)
    force_budget = max(0.0, min(forced_cleanup_seconds, cleanup_deadline - time.monotonic()))
    try:
        proc.wait(timeout=force_budget)
    except Exception:
        pass
    verify_deadline = time.monotonic() + max(0.0, cleanup_deadline - time.monotonic())
    discovery_ok = False
    survivors = None
    while time.monotonic() < verify_deadline:
        members = _group_members(pgid, timeout=max(0.001, verify_deadline - time.monotonic()))
        if members is None:
            break
        survivors = members
        discovery_ok = True
        if not _group_alive(pgid) and not members:
            break
        time.sleep(min(0.05, max(0, verify_deadline - time.monotonic())))
    ok = discovery_ok and not survivors and not _group_alive(pgid)
    return {
        "ok": ok,
        "reason": ("bounded owned-group cleanup verified" if ok else
                   ("owned group members survived cleanup" if discovery_ok else
                    "owned-group cleanup could not be verified: process discovery incomplete")),
        "elapsed_seconds": time.monotonic() - started,
        "cleanup_elapsed_seconds": time.monotonic() - cleanup_started,
        "termination_initiated": True,
        "initiation_latency_seconds": initiation_latency,
        "cleanup_reason": "bounded process-group cleanup" if ok else "unverified process-group cleanup",
        "bounded": True, "surviving_owned": survivors}


def stop_owned_topology(proc, tracker=None, deadline_seconds=None,
                        graceful_seconds=GRACEFUL_SECONDS,
                        forced_cleanup_seconds=FORCED_CLEANUP_SECONDS,
                        immediate=False) -> dict:
    """Stop the complete owned topology under one absolute aggregate deadline.

    E3B1C-F01R1: classification and termination authority are identical — only
    current, start-marker-verified individual PIDs are signalled. No process
    group is signalled, so a mixed or unverified group is never touched. Every
    probe, wait and rediscovery is bounded by the same absolute deadline, and
    ``bounded`` is measured, not asserted. Unknown ownership is never absence.
    """
    started = time.monotonic()
    budget = max(0.0, graceful_seconds) + max(0.0, forced_cleanup_seconds)
    # E3B1C-F01R2 ownership authority invariant: every reconciliation and every
    # termination decision is gated by the CURRENT authority verdict of the
    # working clone. Ambiguity, identity replacement or a discovery gap is
    # never healed by a later readable observation: once authority is lost or
    # a gap occurs, the cleanup can no longer qualify, and unknown ownership
    # is never absence. The verdict events are retained as bounded evidence.
    authority = {"gap": bool(tracker and tracker.unresolved_observation_gap),
                 "lost": False, "events": []}
    termination_initiated, initiation_latency = False, None

    def finish(ok, reason, cleanup_started, snapshot, survivors,
               initiated, latency, discovery_status):
        cleanup_elapsed = time.monotonic() - cleanup_started
        bounded = cleanup_elapsed <= budget + 0.05
        # E3B1C-F01R2 invariant: an unresolved observation gap or a lost or
        # ambiguous authority verdict during cleanup can never qualify - a
        # later readable observation is not proof that no owned process escaped
        # during the gap, and ambiguous ownership must never become an empty
        # verified survivor set merely because candidate targets were excluded.
        if authority["lost"]:
            ok = False
            # Ambiguous authority: the survivor set is UNKNOWN, never empty.
            survivors = None
            reason = ("ownership authority lost or ambiguous during cleanup; "
                      "cleanup cannot qualify")
        elif authority["gap"]:
            ok = False
            survivors = None
            reason = ("process discovery incomplete: gap during cleanup; a later readable "
                      "observation does not close the unresolved ownership gap; "
                      "cleanup cannot qualify")
        if not bounded:
            reason = reason + "; aggregate cleanup bound exceeded"
        return {"ok": bool(ok and bounded), "reason": reason,
                "elapsed_seconds": time.monotonic() - started,
                "cleanup_elapsed_seconds": cleanup_elapsed,
                "budget_seconds": budget,
                "termination_initiated": initiated,
                "initiation_latency_seconds": latency,
                "cleanup_reason": ("bounded owned-topology cleanup" if ok and bounded
                                   else "unverified owned-topology cleanup"),
                "bounded": bool(bounded), "surviving_owned": survivors,
                "unresolved_observation_gap": authority["gap"],
                "authority_lost": authority["lost"],
                "authority_events": list(authority["events"]),
                "discovery_status": discovery_status, "owned_topology": snapshot}

    if tracker is not None:
        tracker.freeze()
    if tracker is None or not tracker.authoritative():
        snapshot = tracker.snapshot() if tracker is not None else None
        return finish(False, "ownership unknown or unverified: cleanup cannot qualify",
                      started, snapshot, None, False, None, "unknown")
    # Freeze external observations first: an abandoned timed-out probe worker
    # can no longer mutate ownership state during cleanup. Reconciliation uses
    # a private clone so late descendants and intermediate exits are seen.
    tracker.freeze()
    work = tracker.clone()
    cleanup_started = time.monotonic()
    deadline = cleanup_started + budget
    verification_reserve = min(0.1, budget / 4)

    def record(verdict, observation):
        status = (observation or {}).get("status", "unknown") if isinstance(
            observation, dict) else "unknown"
        authority["events"].append({"verdict": verdict, "discovery_status": status,
                                    "authoritative": work.authoritative()})
        del authority["events"][:-8]

    def remaining():
        return max(0.0, deadline - time.monotonic())

    def observe():
        left = remaining()
        if left <= 0:
            return {"status": "deadline-exhausted", "rows": []}
        observation = observe_process_topology(timeout=left)
        if remaining() <= 0:
            return {"status": "deadline-exhausted", "rows": []}
        return observation

    def targets(observation):
        """Enforce the ownership authority verdict before any signal decision.

        Returns (authoritative, target_ids). ``target_ids`` is None whenever
        the observation is unusable or the current authority verdict is not
        verified; an authority failure NEVER yields an empty verified survivor
        set merely because candidate targets were excluded.
        """
        if not isinstance(observation, dict) or observation.get("status") != "ok":
            authority["gap"] = True
            work.observe(observation)
            record("unresolved-observation", observation)
            return False, None
        work.observe(observation)
        if authority["gap"] or authority["lost"] or not work.authoritative():
            authority["lost"] = True
            record("authority-lost", observation)
            return False, None
        record("verified", observation)
        return True, work.verified_targets(observation["rows"])

    def send(target_ids, sig):
        nonlocal termination_initiated, initiation_latency
        for pid in target_ids:
            # Reconcile immediately before EACH request, including between two
            # PIDs in one batch. This enforces our snapshot invariant but cannot
            # make ps + kill atomic; see the architectural blocker record.
            authorized, current = targets(observe())
            if not authorized or remaining() <= 0:
                return
            if pid not in current or not work.authoritative():
                continue
            try:
                if not termination_initiated:
                    initiation_latency = time.monotonic() - cleanup_started
                    termination_initiated = True
                os.kill(int(pid), sig)
            except (ProcessLookupError, PermissionError, OSError, ValueError):
                pass

    if not immediate and deadline_seconds:
        wait_until = min(started + max(0.0, deadline_seconds), deadline)
        while time.monotonic() < wait_until:
            observation = observe()
            authorized, target_ids = targets(observation)
            if (authorized and target_ids is not None and proc.poll() is not None
                    and not target_ids):
                return finish(True, "child and owned topology exited", cleanup_started,
                              work.snapshot(), [], False, None, observation["status"])
            time.sleep(min(0.05, remaining()))

    observation = observe()
    authorized, target_ids = targets(observation)
    if authorized and target_ids:
        send(target_ids, signal.SIGTERM)
    grace_deadline = cleanup_started + max(0.0, graceful_seconds)
    while time.monotonic() < min(grace_deadline, deadline):
        try:
            proc.wait(timeout=max(0.001, min(grace_deadline, deadline) - time.monotonic()))
        except Exception:
            pass
        observation = observe()
        authorized, target_ids = targets(observation)
        if authorized and target_ids == []:
            break
        time.sleep(min(0.05, remaining()))

    observation = observe()
    authorized, target_ids = targets(observation)
    if authorized and target_ids:
        send(target_ids, signal.SIGKILL)
    while remaining() > verification_reserve:
        try:
            proc.wait(timeout=max(0.0, remaining() - verification_reserve))
        except Exception:
            pass
        observation = observe()
        authorized, target_ids = targets(observation)
        if authorized and target_ids == []:
            break
        time.sleep(min(0.05, max(0.0, remaining() - verification_reserve)))

    # No fresh budget for a final probe: exhausted verification is unknown.
    observation = observe()
    authorized, target_ids = targets(observation)
    if not authorized or target_ids is None:
        survivors = None
        discovery_ok = False
        final_status = observation.get("status", "unknown") if isinstance(
            observation, dict) else "unknown"
    else:
        survivors = target_ids
        discovery_ok = True
        final_status = "ok"
    ok = discovery_ok and survivors == []
    reason = ("bounded owned-topology cleanup verified" if ok else
              ("owned processes survived cleanup" if discovery_ok else
               "owned-topology cleanup could not be verified: process discovery incomplete"))
    return finish(ok, reason, cleanup_started, work.snapshot(), survivors,
                  termination_initiated, initiation_latency, final_status)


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

    Arm, compute and observer authority are derived from the canonical arm ID
    only; omitted or contradictory redundant fields cannot relax an OFF-arm
    restriction. Configuration values are checked against the canonical
    effective environment, not merely bounded strings. Diagnostics are fixed
    and never echo rejected content.
    """
    def reject(reason):
        # Fixed reason strings only: no rejected value is ever reflected into
        # diagnostics, artifacts or streams.
        return {"allowed": False, "reason": reason}
    if not isinstance(record, dict):
        return reject("publication record must be a mapping")
    private = _scan_private(record)
    if private:
        return {"allowed": False, "reason": "private/raw evidence present",
                "present_classes": sorted(set(private))}
    arm_id = record.get("arm_id")
    if not isinstance(arm_id, str) or arm_id not in ARM_BY_ID:
        return reject("arm identity is required and must be canonical")
    canonical = canonical_arm(arm_id)
    canonical_env = sanitized_env(arm_id)
    projection = {"arm_id": arm_id, "compute": canonical["compute"],
                  "observer": canonical["observer"]}
    for field in ("compute", "observer"):
        if field in record:
            value = record[field]
            if not isinstance(value, str) or value not in PUBLICATION_ENUMS[field]:
                return reject(f"{field} is not an approved value")
            if value != canonical[field]:
                return reject(f"{field} contradicts the canonical arm")
    for field, allowed in PUBLICATION_ENUMS.items():
        if field in ("arm_id", "compute", "observer"):
            continue
        if field in record:
            value = record[field]
            if not isinstance(value, str) or value not in allowed:
                return reject(f"{field} is not an approved value")
            projection[field] = value
    counts = record.get("bounded_counts")
    if counts is not None:
        if not isinstance(counts, dict):
            return reject("bounded_counts must be a mapping")
        if set(counts) - COUNT_FIELDS:
            return reject("bounded_counts contains an unapproved field")
        for key, value in counts.items():
            if (not isinstance(value, int) or isinstance(value, bool)
                    or value < 0 or value > COUNT_BOUNDS[key]):
                return reject("bounded_counts value is outside its approved bound")
        projection["bounded_counts"] = dict(counts)
    allowlist = record.get("config_allowlist")
    if allowlist is not None:
        if not isinstance(allowlist, dict):
            return reject("config_allowlist must be a mapping")
        for key, value in allowlist.items():
            if key not in canonical_env:
                return reject("config_allowlist key is not canonical for this arm")
            if not isinstance(value, str) or len(value) > 32 or value != canonical_env[key]:
                return reject("config_allowlist value is not the canonical authorized value")
        projection["config_allowlist"] = dict(allowlist)
    bindings = record.get("integrity_bindings")
    if bindings is not None:
        if not isinstance(bindings, list) or len(bindings) > 16:
            return reject("integrity_bindings must be a bounded list")
        for value in bindings:
            if not isinstance(value, str) or not re.fullmatch(r"[0-9a-f]{64}", value):
                return reject("integrity binding must be a sha256 digest")
        projection["integrity_bindings"] = list(bindings)
    recorder_counts = set(projection.get("bounded_counts", {})) & RECORDER_COUNT_FIELDS
    if recorder_counts:
        if canonical["observer"] != "ON":
            return reject("observer-OFF arm may not publish recorder-derived counts")
        if not projection.get("integrity_bindings"):
            return reject("recorder-derived counts require accepted evidence bindings")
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
                            monitor_interval=0.2, observation_session=None,
                            observation_root=None, extra_environment=None,
                            launch_boundary_check=None) -> dict:
    """One bounded execution workflow exercised through synthetic children only.

    Every prerequisite is checked before process creation. The real Colibri
    engine is never launched by this function: the *actual* command executable,
    arguments and script content are bound by the authorization record. The
    campaign lock is taken before identity/admission work so reservation and
    execution are serialized under one lock.

    E3B1BR2R1 F01 (additive; default `None` preserves the accepted behavior):
    `extra_environment` entries are additive transport/plumbing only and can
    never override the canonical compute, observer or workload settings. When
    `launch_boundary_check` is supplied, it is invoked at the ACTUAL supervised
    launch boundary - after every prerequisite, before the attempt is reserved
    and before process creation - with the actual command vector, actual child
    environment, actual reservation ledger path and actual working directory.
    A refused boundary check returns BLOCKED without consuming campaign budget.
    """
    result = {"schema": "c30e.e3b0r1.execution-result/1", "arm_id": arm_id,
              "campaign_id": campaign_id, "process_created": False,
              "actual_colibri_model_launches": 0, "status": "BLOCKED",
              "reason": None, "cleanup": None, "publication": None,
              "finalization_ok": True, "cleanup_verified": True}
    finalization_ok = True
    cleanup_verified = True
    started = None
    proc = None
    tracker = None
    runtime_evidence = {"snapshot": None, "facts": None, "classification": None}
    canonical = None
    env = {}
    canonical_env_keys = set()
    session_thread = None
    session_result = {}
    cleanup = None
    cleanup_done = False
    topology_enabled = False
    evidence_ok = True
    status, reason = "BLOCKED", None

    def cleanup_once():
        nonlocal cleanup, cleanup_done, cleanup_verified
        if proc is None or cleanup_done:
            return
        # Mark ATTEMPTED before calling: an exception must not buy another
        # aggregate graceful/forced budget in a different exception handler.
        cleanup_done = True
        cleanup_verified = False
        try:
            stop = stop_owned_topology if topology_enabled else stop_child_group
            args = (proc, tracker) if topology_enabled else (proc,)
            cleanup = stop(*args, immediate=True, graceful_seconds=graceful_seconds,
                           forced_cleanup_seconds=forced_cleanup_seconds)
            if not isinstance(cleanup, dict):
                raise RuntimeError("invalid cleanup result")
            cleanup_verified = (cleanup.get("ok") is True
                                and cleanup.get("bounded") is True
                                and cleanup.get("surviving_owned") == [])
            if not cleanup_verified and cleanup.get("ok"):
                cleanup = {**cleanup, "ok": False,
                           "reason": "cleanup result did not establish verified absence"}
        except Exception:
            cleanup = {"ok": False, "bounded": False, "surviving_owned": None,
                       "reason": "cleanup attempt failed; verification unavailable"}
        result["cleanup"] = cleanup
    if (not _finite_in_domain(deadline_seconds, 0.001, OUTER_SECONDS)
            or not _finite_in_domain(graceful_seconds, 0, GRACEFUL_SECONDS)
            or not _finite_in_domain(forced_cleanup_seconds, 0, FORCED_CLEANUP_SECONDS)):
        result["reason"] = "supervisor budget outside approved bounds"
        return result
    try:
        authorization = load_authorization(authorization_path, key_path)
    except (RuntimeError, OSError) as exc:
        result["reason"] = f"authorization refused: {type(exc).__name__}"
        return result
    if authorization["campaign_id"] != campaign_id:
        result["reason"] = "authorization campaign identity mismatch"
        return result
    actual_revision = actual_implementation_revision()
    if (not actual_revision or authorization["implementation_revision"] != actual_revision
            or implementation_revision != actual_revision):
        result["reason"] = "implementation revision is not the actual checked-out revision"
        return result
    canonical = canonical_arm(arm_id)
    if arm_id not in authorization["arms"]:
        result["reason"] = "arm not authorized"
        return result
    thresholds = dict(APPROVED_THRESHOLDS)
    if not valid_thresholds(thresholds) or thresholds_digest(thresholds) != authorization["thresholds_sha256"]:
        result["reason"] = "threshold profile not approved"
        return result
    # F01: bind the executable and arguments that will actually be executed.
    if (not isinstance(command, (list, tuple)) or not command
            or not all(isinstance(arg, str) for arg in command)):
        result["reason"] = "executed command is not a valid argument vector"
        return result
    command = list(command)
    child_path = Path(command[0])
    if synthetic_child_path is not None and Path(synthetic_child_path).resolve() != child_path.resolve():
        result["reason"] = "synthetic child identity path differs from the executed command executable"
        return result
    if not child_path.is_file():
        result["reason"] = "synthetic child executable missing"
        return result
    if sha256_file(child_path) != authorization["synthetic_child_sha256"]:
        result["reason"] = "executed command executable is not the authorized executable"
        return result
    if command != authorization["synthetic_child_invocation"]:
        result["reason"] = "executed command arguments are not the authorized invocation"
        return result
    if invocation_fingerprint(command) != authorization["synthetic_child_fingerprint"]:
        result["reason"] = "executed command fingerprint is not the authorized invocation"
        return result
    # E3B1BR2: additive transport/extraction environment (debugger-bound
    # observation plumbing such as M5B_OUT/M5B_BOUNDARY). Entries must be
    # string pairs; the publication configuration allowlist remains the
    # canonical arm environment, so transport keys are never published.
    if extra_environment is not None:
        if (not isinstance(extra_environment, dict)
                or not all(isinstance(k, str) and isinstance(v, str)
                           for k, v in extra_environment.items())):
            result["reason"] = "extra environment is not a string-to-string mapping"
            return result
        # E3B1BR2R1 F01: extra entries are additive transport/plumbing ONLY.
        # They can never override the canonical compute, observer or workload
        # settings; a collision with the canonical arm environment is refused
        # before any reservation or process creation.
        canonical_keys = set(sanitized_env(canonical["id"]))
        collisions = sorted(set(extra_environment) & canonical_keys)
        if collisions:
            result["reason"] = ("extra environment cannot override canonical compute, "
                                "observer or workload settings: "
                                + ",".join(collisions))
            return result
    ledger_path = Path(authorization["ledger_path"])
    lock_path = Path(authorization["lock_path"])
    probe = resource_probe or resource_facts
    runtime = runtime_probe or probe
    try:
        lock_ctx = campaign_lock(lock_path)
        lock_ctx.__enter__()
    except RuntimeError as exc:
        result["reason"] = f"execution lock unavailable: {type(exc).__name__}"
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
        try:
            ledger = load_ledger(ledger_path)
        except RuntimeError as exc:
            result["reason"] = type(exc).__name__
            return result
        if ledger.get("campaign_id") != campaign_id:
            result["reason"] = "ledger campaign identity contradicts authorization"
            return result
        probe_ok, facts = call_with_timeout(probe, PROBE_TIMEOUT_SECONDS)
        if not probe_ok:
            result["reason"] = "fresh admission refused: resource probe did not complete within its bound"
            return result
        decision = monitor_decision(facts, thresholds, phase="launch")
        if not decision["ok"]:
            result["reason"] = f"fresh admission refused: {decision['reason']}"
            return result
        env = sanitized_env(canonical["id"])
        canonical_env_keys = set(env)
        if extra_environment:
            env.update(extra_environment)
        # E3B1BR2R1 F01: when a production launch boundary check is supplied,
        # the ACTUAL launch facts (command vector, child environment,
        # reservation ledger, working directory) are verified at the supervised
        # launch boundary - BEFORE the attempt is reserved, so a refused
        # binding can never consume campaign budget. The default (None)
        # preserves the accepted synthetic behavior exactly.
        if launch_boundary_check is not None:
            try:
                decision = launch_boundary_check({
                    "command": list(command),
                    "environment": dict(env),
                    "arm_id": canonical["id"],
                    "campaign_id": campaign_id,
                    "ledger_path": str(ledger_path),
                    "working_directory": (str(Path(observation_root).resolve())
                                          if observation_session is not None
                                          and observation_root is not None
                                          else None),
                })
            except Exception as exc:  # bounded: any check failure refuses
                decision = {"ok": False,
                            "reason": f"launch boundary check failed: {type(exc).__name__}"}
            if not (isinstance(decision, dict) and decision.get("ok") is True):
                result["reason"] = ("production launch boundary refused: "
                                    + str(decision.get("reason")
                                          if isinstance(decision, dict)
                                          else "invalid boundary decision"))
                return result
            boundary_facts = decision.get("facts")
            result["launch_boundary"] = {
                "checked": True, "ok": True,
                "verified_at": "actual-supervised-launch-boundary",
                # Boolean facts only: no raw environment values, paths or
                # counts can ride through the boundary attestation.
                "facts": ({k: v for k, v in boundary_facts.items()
                           if isinstance(v, bool)}
                          if isinstance(boundary_facts, dict) else {}),
            }
        try:
            attempt = reserve_attempt(ledger_path, arm=canonical["id"], campaign_id=campaign_id,
                                      authorization=authorization)
        except RuntimeError as exc:
            result["reason"] = f"attempt reservation refused: {type(exc).__name__}"
            return result
        status = "COMPLETED"
        reason = None
        try:
            if observation_session is not None:
                root = Path(observation_root)
                root.mkdir(parents=True, exist_ok=False)
            # E3B1C-F01R2 invariant (6): the outer execution deadline starts at
            # process creation, BEFORE initial topology adoption; every adoption
            # and cleanup probe respects its applicable absolute deadline.
            started = time.monotonic()
            proc = subprocess.Popen(command, env=env, start_new_session=True,
                                    stdin=subprocess.PIPE if observation_session else None,
                                    stdout=subprocess.PIPE if observation_session else subprocess.DEVNULL,
                                    stderr=subprocess.PIPE if observation_session else subprocess.DEVNULL,
                                    cwd=root if observation_session else None,
                                    bufsize=0)
            # Only a successfully created process marks this flag.
            result["process_created"] = True
            cleanup_verified = False
            deadline = started + deadline_seconds
            OWNED_PROCESS_GROUPS.add(proc.pid)
            # E3B1C-F01R1: the ownership path is active only for the real
            # resource probe. Explicit stand-in runtime_probe semantics are
            # preserved exactly (they provide no process rows).
            topology_enabled = runtime is resource_facts
            tracker = OwnedProcessTopology(proc.pid, os.getpid()) if topology_enabled else None
            monitor_runtime = runtime
            if topology_enabled:
                # Bind the root to its actual creation identity; never infer it
                # later from a matching PPID (F04). The adoption probe stays
                # within the outer creation-anchored deadline.
                adoption_left = deadline - time.monotonic()
                adoption = (observe_process_topology(timeout=min(
                    PROBE_TIMEOUT_SECONDS, adoption_left)) if adoption_left > 0
                    else {"status": "deadline-exhausted", "rows": []})
                if time.monotonic() >= deadline:
                    adoption = {"status": "deadline-exhausted", "rows": []}
                tracker.adopt_creation_root(adoption)

                def ownership_aware_runtime():
                    # ONE live process observation: no duplicate resource probe.
                    left = deadline - time.monotonic()
                    if left <= 0:
                        return {"readings_valid": False}
                    return resource_facts_with_ownership(
                        tracker, timeout=min(PROBE_TIMEOUT_SECONDS, left))
                monitor_runtime = ownership_aware_runtime
            if observation_session is not None:
                def observe():
                    try:
                        session_result.update(observation_session(
                            proc=proc, root=root, deadline=deadline,
                            effective_environment=dict(env),
                            identity={"campaign_id": campaign_id, "arm_id": arm_id,
                                      "attempt_id": attempt["reserved_at"], "request_id": 1}))
                    except BaseException:
                        session_result.update(ok=False, reason="observation workflow failed")
                session_thread = threading.Thread(target=observe, daemon=True)
                session_thread.start()
            while (proc.poll() is None or (session_thread and session_thread.is_alive())) and time.monotonic() < deadline:
                if session_thread and not session_thread.is_alive() and not session_result.get("ok"):
                    status, reason = "FAILED", "observation qualification failed"
                    break
                remaining = deadline - time.monotonic()
                probe_bound = max(0.0, min(PROBE_TIMEOUT_SECONDS, remaining))
                probe_ok, runtime_facts = call_with_timeout(monitor_runtime, probe_bound)
                if not probe_ok:
                    status = "STOPPED"
                    reason = "runtime monitor stop: resource probe exceeded its bounded deadline"
                    break
                runtime_decision = monitor_decision(runtime_facts, thresholds, phase="runtime")
                # Capture only completed probes; an abandoned timed-out worker
                # never writes evidence or mutates ownership after cleanup.
                if isinstance(runtime_facts, dict) and "process_topology" in runtime_facts:
                    observed = {
                        k: runtime_facts[k] for k in
                        ("memory_free_percent", "swap_used_mib", "disk_free_gib",
                         "concurrent_large_model_risk", "risk_class_names",
                         "process_discovery_status", "readings_valid",
                         "classification_basis") if k in runtime_facts}
                    runtime_evidence["facts"] = observed
                    runtime_evidence["snapshot"] = runtime_facts["process_topology"]
                    runtime_evidence["classification"] = {"ok": runtime_decision["ok"]}
                    if not runtime_decision["ok"]:
                        # The ACTUAL stopping observation, not an earlier one.
                        runtime_evidence["stopping_facts"] = observed
                        runtime_evidence["stopping_snapshot"] = runtime_facts["process_topology"]
                if not runtime_decision["ok"]:
                    status = "STOPPED"
                    reason = f"runtime monitor stop: {runtime_decision['reason']}"
                    break
                sleep_for = min(monitor_interval, max(0.0, deadline - time.monotonic()))
                if sleep_for > 0:
                    time.sleep(sleep_for)
            if time.monotonic() >= deadline:
                status = "TIMEOUT"
                reason = "outer execution deadline expired"
            elif proc.poll() is not None and not topology_enabled:
                # Root exit alone is not evidence that descendants disappeared;
                # in the topology path cleanup verifies the full owned set.
                members = _group_members(proc.pid, timeout=max(0.001, deadline - time.monotonic()))
                if members is None or any(pid != proc.pid for pid in members):
                    status = "FAILED"
                    reason = "owned child survived parent exit"
            if session_thread and status == "COMPLETED" and not session_result.get("ok"):
                status, reason = "FAILED", "observation qualification failed"
            if session_thread:
                result["observation"] = dict(session_result)
            # F04/F01: safety stops and deadline expiry terminate the complete
            # verified owned topology immediately, under the SAME aggregate
            # graceful/forced budget (not a budget per process or group).
            cleanup_once()
            if not cleanup_verified:
                status = "FAILED"
                reason = reason or "owned topology cleanup could not be verified"
            elif status == "COMPLETED" and proc.returncode != 0:
                status = "FAILED"
                reason = f"child exited with status {proc.returncode}"
        except Exception as exc:
            status = "FAILED"
            reason = f"execution error: {type(exc).__name__}"
            # Root exit does not establish descendant disappearance: always
            # attempt cleanup when a process was created, unless it already ran.
            # The local cleanup is kept in step with result["cleanup"] so the
            # finally block reads the same exception-path cleanup it just wrote.
            cleanup_once()
        finally:
            cleanup_once()
            if proc is not None and not cleanup_verified:
                status = "FAILED"
                reason = reason or "owned topology cleanup could not be verified"
            final_status = status
            evidence = {"reason": reason, "cleanup_ok": cleanup_verified,
                        "recovery_required": not cleanup_verified}
            if tracker is not None:
                try:
                    final_snapshot = tracker.snapshot()
                    cleanup_snapshot = (cleanup or {}).get("owned_topology")
                    # Never substitute pre-cleanup authority as cleanup proof.
                    result["process_ownership"] = cleanup_snapshot
                    evidence["process_ownership"] = cleanup_snapshot
                    evidence["pre_cleanup_ownership"] = final_snapshot
                    if runtime_evidence["facts"] is not None:
                        stopping = runtime_evidence.get("stopping_facts")
                        stop_evidence = {
                            "schema": "c30e.e3b1c-f01.runtime-stop-evidence/1",
                            "reason": reason,
                            "resource_facts": runtime_evidence["facts"],
                            "classification_decision": runtime_evidence["classification"],
                            "stopping_observation": {
                                "resource_facts": stopping,
                                "process_ownership": runtime_evidence.get("stopping_snapshot"),
                            },
                            "process_ownership": runtime_evidence["snapshot"],
                        }
                        stop_evidence = sanitize_evidence(stop_evidence)
                        encoded = json.dumps(stop_evidence, sort_keys=True).encode()
                        stop_evidence["byte_length"] = len(encoded)
                        stop_evidence["byte_limit"] = MAX_STOP_EVIDENCE_BYTES
                        stop_evidence["bounded"] = len(encoded) <= MAX_STOP_EVIDENCE_BYTES
                        stop_evidence["sanitized"] = not contains_forbidden_evidence(stop_evidence)
                        result["runtime_stop_evidence"] = stop_evidence
                        if final_status in ("STOPPED", "TIMEOUT", "FAILED"):
                            evidence["runtime_stop_evidence"] = stop_evidence
                except Exception:
                    # E3B1C-F01R2 invariant (7): evidence construction must never
                    # bypass ledger finalization or ownership deregistration.
                    evidence["evidence_error"] = "runtime-stop-evidence construction failed"
                    evidence_ok = False
                    status = final_status = "FAILED"
                    reason = reason or "runtime-stop-evidence construction failed"
                    evidence["reason"] = reason
            if observation_session is not None:
                evidence["observation"] = {
                    "protocol": session_result.get("protocol", "UNAVAILABLE"),
                    "recorder": session_result.get("recorder", {"bound": False}),
                }
            if final_status in ("STOPPED", "TIMEOUT") or not cleanup_verified or not evidence_ok or (
                    observation_session is not None and final_status != "COMPLETED"):
                # A binding campaign-stop condition persists and refuses any
                # further arm admission.
                try:
                    stop_campaign(ledger_path, reason=reason or "runtime stop condition",
                                  evidence={"arm": canonical["id"]})
                except Exception:
                    finalization_ok = False
            try:
                if not finalization_ok:
                    # Leave RESERVED unresolved if campaign-stop persistence
                    # failed. A finalized timeout must never reopen admission.
                    raise RuntimeError("campaign stop persistence failed")
                finalize_attempt(ledger_path, canonical["id"], final_status, evidence)
            except Exception as exc:
                # Any persistence failure prevents success and publication.
                finalization_ok = False
                finalization_error = type(exc).__name__
                # Best-effort persistent block; if storage itself failed this
                # also fails and cannot falsely restore authority.
                try:
                    blocked = load_ledger(ledger_path)
                    blocked["recovery_required"] = True
                    blocked["campaign_stop"] = {"reason": "unresolved attempt finalization",
                                                "at": datetime.now(timezone.utc).isoformat(),
                                                "evidence": {}}
                    atomic_write_json(ledger_path, blocked)
                except Exception:
                    pass
            finally:
                if proc is not None:
                    OWNED_PROCESS_GROUPS.discard(proc.pid)
    except Exception as exc:
        status = "BLOCKED"
        reason = f"execution refused: {type(exc).__name__}"
        # E3B1C-F01R2 invariant (7): exceptions must never bypass cleanup or
        # ownership deregistration. Finalization is attempted by the inner
        # finally before this handler runs; here we guarantee the remaining
        # cleanup and the registry discard.
        cleanup_once()
    finally:
        if proc is not None:
            OWNED_PROCESS_GROUPS.discard(proc.pid)
        try:
            lock_ctx.__exit__(None, None, None)
        except Exception:
            pass
    if not cleanup_verified and result["process_created"]:
        status = "FAILED"
        reason = reason or "cleanup verification failed"
    if not finalization_ok:
        status = "BLOCKED"
        reason = "persistent finalization failure"
    result["finalization_ok"] = finalization_ok
    result["cleanup_verified"] = cleanup_verified
    result["status"] = status
    result["reason"] = reason
    result["elapsed_seconds"] = time.monotonic() - started if started is not None else 0.0
    if (not finalization_ok or not cleanup_verified or not evidence_ok
            or not result["process_created"] or status == "BLOCKED" or canonical is None):
        result["publication"] = {"allowed": False, "reason": "finalization or cleanup verification failure"}
    elif observation_session is not None and status != "COMPLETED":
        result["publication"] = {"allowed": False, "reason": "observation qualification failed"}
    else:
        result["publication"] = prepare_publication({
            "arm_id": canonical["id"],
            "compute": canonical["compute"],
            "observer": canonical["observer"],
            "outcome": {"COMPLETED": "OK", "FAILED": "FAILED", "TIMEOUT": "TIMEOUT",
                        "STOPPED": "STOPPED"}.get(status, "FAILED"),
            "protocol_result": "ACCEPTED" if observation_session else "UNAVAILABLE",
            "config_allowlist": {k: env[k] for k in sorted(env)
                                 if k in canonical_env_keys},
            **({"bounded_counts": session_result["recorder"]["bounded_counts"],
                "integrity_bindings": session_result["recorder"]["integrity_bindings"]}
               if session_result.get("recorder", {}).get("bound") else {}),
        })
    return result
