#!/usr/bin/env python3
"""E3B1BR2 production observation connection (test-side tooling).

Closes finding F01: the accepted supervisor (`e3b0_campaign.execute_synthetic_arm`)
and the accepted protocol driver (`run_c30e_cctv_m5b.run_direct`) communicate
through live process pipes. This module connects them to the accepted LLDB
extraction mechanism (`c/tests/m5b_lldb.py` at the accepted release symbol) as
one coherent executable workflow:

  * campaign preparation (no process created): attempt-isolated observation
    layout, FIFO pipe endpoints, the campaign-fixed lldb command file, the
    layout tool build and `layout.json` generation, and the environment plan;
  * per-attempt preparation (before process creation): a fresh observation
    root, attempt-isolated extraction storage, the attempt-bound provenance
    record (F02) and the nonce-bound `M5B_OUT`/`M5B_BOUNDARY`/`M5B_RECORD_DIR`
    transport environment;
  * supervised execution: the accepted supervisor owns the debugger process
    (process-group authority covers debugger and inferior), the session drives
    the accepted protocol driver over live FIFO pipe endpoints
    (READY/STAT/ACCEPT/DATA/DONE with deadlines and bounded stderr collection),
    the release boundary is dumped by the accepted mechanism, and the inferior
    exit status is taken from the debugger-recorded report - never from the
    debugger's own exit code (lldb --batch always exits 0);
  * enforcement: persistent reservation, campaign stop, owned cleanup, typed
    publication and fresh host admission remain exactly the accepted
    supervisor's; there is no separate or unmonitored production launcher.

Authority (F01): this connection never grants production authority. The
production entry verifies an externally issued production authorization
against the extended binding (boundary + fresh extraction + debugger
connection interfaces) and fresh host admission before it executes the same
workflow; without them it refuses with the authority reason. A model-free
fixture child qualifies the real debugger/extraction route under the
SYNTHETIC_ONLY campaign authority; the approved production engine is
unreachable without verified production authorization.

Timing honesty: debugger observation perturbs wall-clock timing of the
observed arm. Every debugger-observed result carries `debugger_observed` and
an explicit timing-validity note: ON-vs-OFF wall-clock differences are NOT
camera overhead while the debugger is unmatched; only within-path protocol
counts, byte/event facts, allocation/settlement facts and accounting presence
remain valid.
"""
from __future__ import annotations

import hashlib
import hmac
import json
import os
import shutil
import subprocess
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]

import sys  # noqa: E402
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp                      # noqa: E402  (accepted supervisor)
import e3b1a_production_adapter as adapter        # noqa: E402  (accepted adapter)
import e3b1br1_fresh_integration as freshint      # noqa: E402  (accepted interface digests)
import run_c30e_cctv_m5b as m5b                   # noqa: E402  (accepted protocol driver)
import c30e_cctv_fresh_reader as fresh            # noqa: E402  (E3B1BR1/BR2 fresh reader)

CONNECTION_SCHEMA = "c30e.e3b1br2.observation-connection/1"
PLAN_SCHEMA = "c30e.e3b1br2.observation-plan/1"
# E3B1BR2R1 F02: single source - the fresh reader owns the provenance schema
# and the nonce derivation; this module only prepares the nonce under it.
PROVENANCE_PURPOSE = fresh.PROVENANCE_PURPOSE
# E3B1BR2R1 F01: the additive transport/plumbing environment keys. These are
# the ONLY non-canonical keys a production child environment may carry on top
# of the approved production environment; the launch boundary checker removes
# exactly these before reconciling the actual child environment against the
# approved production environment.
TRANSPORT_ENV_KEYS = ("M5B_OUT", "M5B_BOUNDARY", "M5B_NONCE", "M5B_RECORD_DIR")
RELEASE_SYMBOL = freshint.RELEASE_SYMBOL
FIFO_IN = "fifo_in"
FIFO_OUT = "fifo_out"
FIFO_ERR = "fifo_err"
SCENARIO_ENV = "C30E_E3B1BR2_SCENARIO"
FIXTURE_SCENARIOS = ("normal", "no_release", "protocol_break", "bad_exit", "hang")

TIMING_VALIDITY = {
    "debugger_observed": True,
    "on_vs_off_wall_clock": "NOT_VALID_AS_CAMERA_OVERHEAD",
    "valid_comparisons": [
        "within_path_protocol_counts_and_bytes",
        "event_and_allocation_and_settlement_facts",
        "accounting_presence",
    ],
    "note": ("Debugger observation perturbs wall-clock timing of the observed "
             "arm; unmatched debugger overhead must never be presented as "
             "camera overhead."),
}


def sha256_file(path) -> str:
    return fresh.sha256_file(path)


def canonical_json(obj) -> bytes:
    return fresh.canonical_json(obj)


# ---------------------------------------------------------------------------
# Campaign preparation (never creates a workload process)
# ---------------------------------------------------------------------------

def build_layout_facts(build_dir) -> dict:
    """Compile and run the accepted layout tool; return the layout facts.

    `layout.json` is REQUIRED by the accepted extraction mechanism
    (c/tests/m5b_lldb.py reads it at the release boundary). Generating it is
    part of preparation, before any launch.
    """
    build_dir = Path(build_dir)
    build_dir.mkdir(parents=True, exist_ok=True)
    tool = build_dir / "m5b_layout"
    subprocess.run(["clang", "-O2", "-Ic", str(HERE / "m5b_layout.c"),
                    "-o", str(tool)], cwd=REPO, capture_output=True,
                   check=True, timeout=120)
    layout = {}
    for line in subprocess.run([str(tool)], capture_output=True, text=True,
                               check=True, timeout=30).stdout.splitlines():
        key, value = line.split("=", 1)
        layout[key] = int(value)
    required = ("evidence_size", "event_size", "manifest_size", "stats_size",
                "scope_size", "run_id_bytes", "event_count_offset",
                "events_offset")
    if any(key not in layout for key in required):
        raise RuntimeError("layout facts incomplete for the accepted extraction ABI")
    if layout["event_size"] != fresh.EVENT_RECORD_BYTES:
        raise RuntimeError("layout event size does not match the accepted record size")
    return layout


def build_command_file(*, campaign_root, engine_path) -> str:
    """The campaign-fixed lldb command file: live FIFO pipe endpoints.

    The inferior's stdin/stdout/stderr are named pipes (FIFOs) - live pipe
    endpoints whose content exists only in kernel pipe buffers, never in a
    file. The supervisor holds the protocol ends and drives the accepted
    protocol driver over them. The final `script` command records the
    debugger-reported inferior exit status (lldb --batch itself always exits
    0, so its own code is never a substitute).
    """
    campaign_root = Path(campaign_root)
    record_dir_env = "M5B_RECORD_DIR"
    return "\n".join([
        "target create " + str(engine_path),
        "command script import " + str(HERE / "m5b_lldb.py"),
        "settings set target.inherit-env true",
        f"breakpoint set --name {RELEASE_SYMBOL} --one-shot true",
        "breakpoint command add -F m5b_lldb.dump 1",
        "process launch -i %s -o %s -e %s -- 1 4" % (
            campaign_root / FIFO_IN, campaign_root / FIFO_OUT,
            campaign_root / FIFO_ERR),
        ("script import json, os, lldb; p = "
         "lldb.debugger.GetSelectedTarget().GetProcess(); rec = "
         '{"pid": p.GetProcessID(), "state": int(p.GetState()), '
         '"exit_status": p.GetExitStatus(), "nonce": '
         f"os.environ.get('M5B_NONCE', '')}}; fp = open(os.path.join("
         f"os.environ['{record_dir_env}'], 'inferior-exit.json'), 'w'); "
         "json.dump(rec, fp); fp.close()"),
    ]) + "\n"


def prepare_campaign_observation(*, campaign_root, engine_path, arm_id) -> dict:
    """Establish the campaign observation layout (no workload process).

    Creates the campaign root, the three FIFO pipe endpoints, the campaign
    command file and the layout facts. The command file content is bound by
    the campaign authorization's invocation fingerprint (file-content hash),
    so the executed debugger invocation is exactly the prepared one.
    """
    campaign_root = Path(campaign_root)
    campaign_root.mkdir(parents=True, exist_ok=False)
    for name in (FIFO_IN, FIFO_OUT, FIFO_ERR):
        os.mkfifo(campaign_root / name)
    engine_path = Path(engine_path)
    if not engine_path.is_file():
        raise RuntimeError("debugger-bound target executable missing")
    debugger = shutil.which("lldb")
    if not debugger:
        raise RuntimeError("lldb debugger is unavailable on this host")
    command_file = campaign_root / "lldb.commands"
    command_file.write_text(build_command_file(campaign_root=campaign_root,
                                               engine_path=engine_path))
    layout = build_layout_facts(campaign_root / "build")
    command = [debugger, "--batch", "--source", str(command_file)]
    plan = {
        "schema": PLAN_SCHEMA,
        "campaign_root": str(campaign_root),
        "arm_id": arm_id,
        "engine_path": str(engine_path),
        "command": command,
        "command_file_sha256": sha256_file(command_file),
        "fifo_endpoints": [FIFO_IN, FIFO_OUT, FIFO_ERR],
        "release_symbol": RELEASE_SYMBOL,
        "extraction_mechanism": {"path": "c/tests/m5b_lldb.py",
                                 "sha256": sha256_file(HERE / "m5b_lldb.py")},
        "layout_facts": layout,
        "timing_validity": TIMING_VALIDITY,
        "executed": False,
    }
    (campaign_root / "observation-plan.json").write_text(
        json.dumps(plan, indent=2, sort_keys=True) + "\n")
    return plan


def load_campaign_plan(campaign_root) -> dict:
    plan = json.loads((Path(campaign_root) / "observation-plan.json").read_text())
    if plan.get("schema") != PLAN_SCHEMA:
        raise RuntimeError("campaign observation plan schema invalid")
    return plan


# ---------------------------------------------------------------------------
# Attempt preparation and provenance (F02)
# ---------------------------------------------------------------------------

def make_provenance_nonce(key_path, *, campaign_id, arm_id, request_id,
                          extraction_dir) -> str:
    """HMAC nonce binding the attempt identity to the extraction directory.

    E3B1BR2R1 F02: the derivation is owned by the fresh reader (the provenance
    schema owner) so preparation and verification share one single source. The
    nonce is authentic ONLY under the campaign authority key; verification
    re-derives it and refuses fabricated or foreign-key nonces.
    """
    key = Path(key_path).read_bytes()
    return fresh.derive_provenance_nonce(key, campaign_id=campaign_id,
                                         arm_id=arm_id, request_id=request_id,
                                         extraction_dir=extraction_dir)


def prepare_attempt(*, attempt_root, campaign_id, arm_id, request_id,
                    key_path, layout_facts) -> dict:
    """Create attempt-isolated extraction storage and the provenance record.

    Everything here happens BEFORE process creation: a fresh attempt root, a
    fresh extraction directory (its device/inode bound into the provenance
    record and the HMAC nonce), `layout.json` for the accepted extraction
    mechanism, the records directory for the debugger exit report and the
    nonce-bound transport environment.
    """
    attempt_root = Path(attempt_root)
    if attempt_root.exists():
        raise RuntimeError("attempt root already exists; attempts are never reused")
    attempt_root.mkdir(parents=True)
    extracted = attempt_root / "extracted"
    extracted.mkdir()
    records = attempt_root / "records"
    records.mkdir()
    prepared_at = time.time_ns()
    (extracted / "layout.json").write_text(
        json.dumps(layout_facts, indent=2, sort_keys=True) + "\n")
    stat = extracted.stat()
    nonce = make_provenance_nonce(key_path, campaign_id=campaign_id,
                                  arm_id=arm_id, request_id=request_id,
                                  extraction_dir=extracted)
    identity_for_boundary = {"campaign_id": campaign_id, "arm_id": arm_id,
                             "request_id": request_id}
    provenance = {
        "schema": fresh.EXTRACTION_PROVENANCE_SCHEMA,
        "campaign_id": campaign_id,
        "arm_id": arm_id,
        "request_id": request_id,
        "extraction_dir": str(extracted),
        "dir_dev": stat.st_dev,
        "dir_ino": stat.st_ino,
        "nonce": nonce,
        "prepared_at_wall_ns": prepared_at,
        "sealed_attempt_id": None,
        "sealed_manifest_sha256": None,
    }
    provenance_path = attempt_root / "provenance.json"
    provenance_path.write_text(json.dumps(provenance, indent=2,
                                          sort_keys=True) + "\n")
    boundary = fresh.expected_release_boundary(identity_for_boundary, nonce)
    environment = {
        "M5B_OUT": str(extracted),
        "M5B_BOUNDARY": boundary,
        "M5B_NONCE": nonce,
        "M5B_RECORD_DIR": str(records),
    }
    return {"attempt_root": attempt_root, "extraction_dir": extracted,
            "records_dir": records, "provenance_path": provenance_path,
            # E3B1BR2R1 F02: the campaign authority key PATH (never the key
            # material) rides the in-process bundle so the supervised session
            # can authenticate the nonce at bind time.
            "key_path": str(key_path),
            "nonce": nonce, "boundary": boundary, "environment": environment}


def seal_provenance(provenance_path, *, identity, extraction_manifest_sha256):
    """Single-use seal of the provenance record for this supervised attempt.

    Returns (ok, reason). A record already sealed under a different attempt
    identity or a different manifest digest can never be resealed: the same
    extraction directory cannot qualify under two attempt identities.
    """
    path = Path(provenance_path)
    record = json.loads(path.read_text())
    sealed_digest = record.get("sealed_manifest_sha256")
    sealed_attempt = record.get("sealed_attempt_id")
    if sealed_digest is not None or sealed_attempt is not None:
        if (sealed_digest == extraction_manifest_sha256
                and sealed_attempt == identity["attempt_id"]):
            return True, None  # idempotent re-bind of the same sealed attempt
        return False, ("provenance already sealed under a different attempt "
                       "identity or manifest digest (cross-attempt reuse refused)")
    record["sealed_manifest_sha256"] = extraction_manifest_sha256
    record["sealed_attempt_id"] = identity["attempt_id"]
    camp.atomic_write_json(path, record)
    return True, None


# ---------------------------------------------------------------------------
# Live-pipe inferior view for the accepted protocol driver
# ---------------------------------------------------------------------------

class _PipeStream:
    """Minimal stream view over one FIFO endpoint (fileno/close semantics)."""

    def __init__(self, fd, mode):
        self._fd = fd
        self._mode = mode
        self._closed = False

    def fileno(self):
        return self._fd

    def write(self, data):
        return os.write(self._fd, data)

    def flush(self):
        pass

    def close(self):
        if not self._closed:
            os.close(self._fd)
            self._closed = True

    @property
    def closed(self):
        return self._closed


class DebuggerBoundInferior:
    """Popen-compatible view of the debugger-bound inferior over FIFO ends.

    `wait` returns the INFERIOR's exit status as reported by the debugger
    (the nonce-checked exit record written after the inferior exits); it is
    never the debugger's own exit code, which is always 0 in batch mode.
    """

    def __init__(self, in_fd, out_fd, err_fd, records_dir, nonce, deadline):
        self.stdin = _PipeStream(in_fd, "wb")
        self.stdout = _PipeStream(out_fd, "rb")
        self.stderr = _PipeStream(err_fd, "rb")
        self.pid = None
        self.returncode = None
        self._records_dir = Path(records_dir)
        self._nonce = nonce
        self._deadline = deadline

    def wait(self, timeout=None):
        deadline = self._deadline
        if timeout is not None:
            deadline = min(deadline, time.monotonic() + max(0.0, float(timeout)))
        path = self._records_dir / "inferior-exit.json"
        while time.monotonic() < deadline:
            if path.is_file():
                try:
                    record = json.loads(path.read_text())
                except (json.JSONDecodeError, UnicodeDecodeError):
                    record = None
                if record is not None:
                    self.returncode = record.get("exit_status")
                    self.pid = record.get("pid")
                    return self.returncode
            time.sleep(0.02)
        raise subprocess.TimeoutExpired("inferior exit record", 0)

    def poll(self):
        return self.returncode


# ---------------------------------------------------------------------------
# Supervised observation session (accepted supervisor lifecycle)
# ---------------------------------------------------------------------------

def debugger_observation_session_factory(*, bundle, scenario,
                                          production_authority_sha256=None):
    """Build the observation session for one debugger-bound supervised arm.

    E3B1BR2R1 F02: `production_authority_sha256` is the digest of the
    verified production authorization record when - and only when - the
    supervised attempt ran under a verified externally issued production
    authority. Without it the workflow is a SYNTHETIC_ONLY model-free control:
    its genuine debugger extraction binds under attempt provenance but is
    labelled NOT production-eligible.
    """

    def session(*, proc, root, deadline, identity, effective_environment):
        arm = camp.canonical_arm(identity["arm_id"])
        extraction_dir = Path(bundle["extraction_dir"])
        # Preparation verification (created before process creation).
        if not (extraction_dir / "layout.json").is_file():
            return {"ok": False, "reason": "attempt extraction layout missing"}
        provenance = json.loads(Path(bundle["provenance_path"]).read_text())
        if (provenance.get("campaign_id") != identity["campaign_id"]
                or provenance.get("arm_id") != identity["arm_id"]
                or provenance.get("request_id") != identity["request_id"]):
            return {"ok": False,
                    "reason": "attempt provenance does not match the supervised attempt"}
        # Live pipe endpoints (FIFOs are pipes: no file content, live bytes,
        # real EOF/backpressure semantics). The read ends are opened with
        # O_NONBLOCK so the open itself cannot wait for a writer, and the
        # flag is cleared immediately afterwards: a non-blocking fd would
        # raise EAGAIN in the first empty read and the endpoint would be
        # released before the debugger's inferior file actions open their
        # ends (a blocked child open stalls posix_spawn itself).
        campaign_root = Path(bundle["campaign_root"])
        in_fd = out_fd = err_fd = None
        try:
            in_fd = os.open(campaign_root / FIFO_IN, os.O_RDWR)
            out_fd = os.open(campaign_root / FIFO_OUT,
                             os.O_RDONLY | os.O_NONBLOCK)
            err_fd = os.open(campaign_root / FIFO_ERR,
                             os.O_RDONLY | os.O_NONBLOCK)
            import fcntl
            for fd in (out_fd, err_fd):
                flags = fcntl.fcntl(fd, fcntl.F_GETFL)
                fcntl.fcntl(fd, fcntl.F_SETFL, flags & ~os.O_NONBLOCK)
        except OSError as exc:
            for fd in (in_fd, out_fd, err_fd):
                if fd is not None:
                    try:
                        os.close(fd)
                    except OSError:
                        pass
            return {"ok": False, "reason": f"pipe endpoint open failed: {exc}"}
        inferior = DebuggerBoundInferior(in_fd, out_fd, err_fd,
                                         bundle["records_dir"],
                                         bundle["nonce"], deadline)
        stderr_state = {"ok": False}
        exit_record_path = Path(bundle["records_dir"]) / "inferior-exit.json"

        def collect_stderr():
            total = 0
            try:
                with (root / "stderr.log").open("wb") as fp:
                    while True:
                        try:
                            chunk = os.read(err_fd, 65536)
                        except OSError:
                            # The endpoint was released by session teardown.
                            return
                        if not chunk:
                            # FIFO EOF semantics: a read on the endpoint EOFs
                            # while NO writer has opened it yet - which is the
                            # state before the debugger launches the inferior.
                            # The nonce-checked exit record is the
                            # authoritative signal that the inferior actually
                            # ended; only then is an empty read completion.
                            if exit_record_path.exists():
                                stderr_state["ok"] = True
                                return
                            if time.monotonic() >= deadline:
                                return
                            time.sleep(0.01)
                            continue
                        if total + len(chunk) > m5b.MAX_PROTOCOL_BYTES:
                            return
                        total += len(chunk)
                        fp.write(chunk)
            finally:
                inferior.stderr.close()

        collector = threading.Thread(target=collect_stderr, daemon=True)
        collector.start()
        try:
            rc = m5b.run_direct(root / "protocol", camera=arm["observer"] == "ON",
                                attached_proc=inferior, absolute_deadline=deadline,
                                env=effective_environment, prompt=m5b.PROMPT)
        except BaseException as exc:  # bounded protocol failure
            return {"ok": False,
                    "reason": f"protocol session failed: {type(exc).__name__}: {exc}"}
        finally:
            collector.join(timeout=max(0, min(1, deadline - time.monotonic())))
            # Idempotent: release every pipe endpoint this session opened.
            inferior.stdin.close()
            inferior.stdout.close()
            inferior.stderr.close()
        if not stderr_state["ok"]:
            return {"ok": False, "reason": "stderr incomplete or storage bound exceeded"}
        # Correct inferior exit-status interpretation: the debugger-recorded
        # report, nonce-checked against this attempt (never lldb's own 0).
        try:
            exit_record = json.loads(
                (Path(bundle["records_dir"]) / "inferior-exit.json").read_text())
        except (OSError, json.JSONDecodeError, UnicodeDecodeError):
            return {"ok": False, "reason": "debugger inferior-exit report absent"}
        if exit_record.get("nonce") != bundle["nonce"]:
            return {"ok": False,
                    "reason": "debugger inferior-exit report is not this attempt's"}
        if exit_record.get("state") != 10 or exit_record.get("exit_status") != 0:
            return {"ok": False,
                    "reason": ("inferior exit status "
                               f"{exit_record.get('exit_status')} (debugger report)")}
        if rc != 0:
            return {"ok": False, "reason": f"inferior exit status {rc}"}
        accounting = adapter.parse_e1_accounting((root / "stderr.log").read_text())
        participated = (accounting["positive_cpu_execution"]
                        if arm["compute"] == "CPU_ONLY"
                        else accounting["genuine_metal_registration_and_submission"])
        if not accounting["available"] or not participated:
            return {"ok": False, "reason": "accounting participation unavailable"}
        recorder = {"bound": False, "role": "NONE"}
        if arm["observer"] == "ON":
            missing = [name for name in fresh.EXTRACTION_FILES
                       if not (extraction_dir / name).is_file()]
            if missing:
                return {"ok": False,
                        "reason": "fresh extraction evidence absent at the release boundary",
                        "recorder": {"bound": False,
                                     "reason": f"extraction artifacts missing: {missing}"}}
            checksum = adapter.extraction_manifest(extraction_dir, identity,
                                                   role=fresh.FRESH_MANIFEST_ROLE)
            sealed, seal_reason = seal_provenance(
                bundle["provenance_path"], identity=identity,
                extraction_manifest_sha256=checksum)
            if not sealed:
                return {"ok": False, "reason": seal_reason}
            recorder = fresh.bind_fresh_evidence(
                extraction_dir, identity, extraction_manifest_sha256=checksum,
                provenance_path=bundle["provenance_path"],
                provenance_key_path=bundle.get("key_path"),
                production_authority_sha256=production_authority_sha256)
            if not recorder["bound"]:
                return {"ok": False, "reason": "fresh recorder evidence refused",
                        "recorder": recorder}
        return {"ok": True, "protocol": "ACCEPTED", "accounting": accounting,
                "recorder": recorder, "synthetic_only": True,
                "debugger_observed": True,
                "inferior_exit": {"pid": exit_record.get("pid"),
                                  "exit_status": exit_record.get("exit_status"),
                                  "state": exit_record.get("state")},
                "timing_comparison": TIMING_VALIDITY,
                "scenario": scenario}

    return session


# ---------------------------------------------------------------------------
# Executable workflow (accepted supervisor lifecycle; no parallel launcher)
# ---------------------------------------------------------------------------

def connection_interface() -> dict:
    """Toolchain binding for the debugger-bound observation connection."""
    return {
        "schema": CONNECTION_SCHEMA,
        "module": {"path": "c/tests/e3b1br2_observation_connection.py",
                   "sha256": sha256_file(HERE / "e3b1br2_observation_connection.py")},
        "supervisor": {"path": "c/tests/e3b0_campaign.py",
                       "sha256": sha256_file(HERE / "e3b0_campaign.py")},
        "protocol_driver": {"path": "c/tests/run_c30e_cctv_m5b.py",
                            "sha256": sha256_file(HERE / "run_c30e_cctv_m5b.py")},
        "extraction_mechanism": {"path": "c/tests/m5b_lldb.py",
                                 "sha256": sha256_file(HERE / "m5b_lldb.py")},
        "release_symbol": RELEASE_SYMBOL,
        "pipe_transport": "FIFO pipe endpoints (live bytes; no file redirection)",
        "timing_validity": TIMING_VALIDITY,
    }


def production_authorization_refusal(binding, authority) -> dict:
    return {"schema": "c30e.e3b1br2.production-entry/1",
            "binding": binding, "authority_verified": False,
            "authority_reason": authority.get("reason"),
            "may_launch": False, "process_created": False,
            "actual_colibri_model_launches": 0}


def extended_production_binding(base, campaign_observation=None) -> dict:
    """Boundary bindings extended with the fresh-extraction and debugger-
    connection interfaces; an externally issued production authorization must
    bind THIS complete digest.

    E3B1BR2R1 F01: `campaign_observation` additionally binds the ACTUAL
    campaign observation configuration - the debugger command file content as
    it exists on disk, the debugger target executable identity, the extraction
    layout and the transport configuration - to production authority. The
    production path always supplies it; a binding without it is the accepted
    E3B1BR2 shape and is never sufficient for a production launch.
    """
    bindings = {**base["bindings"],
                "fresh_extraction": freshint.fresh_extraction_interface(),
                "debugger_connection": connection_interface()}
    if campaign_observation is not None:
        bindings["campaign_observation"] = campaign_observation
    return {"ok": True, "bindings": bindings,
            "sha256": hashlib.sha256(canonical_json(bindings)).hexdigest()}


def campaign_observation_binding(plan) -> dict:
    """E3B1BR2R1 F01: bind the ACTUAL campaign observation configuration.

    The debugger command file is re-hashed from disk (never trusted from the
    prepared plan alone), the debugger target executable identity is bound, and
    the extraction layout and transport configuration are digested. Raises when
    the command file is unavailable: a production launch without the bound
    actual configuration is refused before any process creation.
    """
    command = plan["command"]
    if (not isinstance(command, list) or len(command) != 4
            or command[2] != "--source"):
        raise RuntimeError("campaign plan does not describe the debugger invocation")
    command_file = Path(command[3])
    if not command_file.is_file():
        raise RuntimeError("debugger command file is unavailable for production binding")
    return {
        "schema": PLAN_SCHEMA,
        "command_file_sha256": camp.sha256_file(command_file),
        "target_executable_sha256": camp.sha256_file(plan["engine_path"]),
        "layout_facts_sha256": hashlib.sha256(
            canonical_json(plan["layout_facts"])).hexdigest(),
        "transport": {
            "fifo_endpoints": list(plan["fifo_endpoints"]),
            "release_symbol": plan["release_symbol"],
            "extraction_mechanism_sha256": plan["extraction_mechanism"]["sha256"],
            "debugger_invocation_fingerprint": camp.invocation_fingerprint(command),
        },
    }


def production_extended_binding(*, context, campaign_root) -> dict:
    """The complete production binding: base boundary + fresh extraction +
    debugger connection + the ACTUAL campaign observation configuration.

    Returns {"ok": False, "reason": ...} when the isolated launch boundary or
    the campaign observation configuration is unavailable. This is the single
    digest an externally issued production authorization must bind; the
    production entry and the workflow guard compute it identically.
    """
    base = adapter.production_boundary_bindings(**context)
    if not base.get("ok"):
        return {"ok": False, "reason": "isolated launch boundary unavailable"}
    try:
        plan = load_campaign_plan(campaign_root)
        observation = campaign_observation_binding(plan)
    except (OSError, RuntimeError, KeyError, json.JSONDecodeError, TypeError) as exc:
        return {"ok": False,
                "reason": f"campaign observation configuration unavailable: {exc}"}
    return {"ok": True,
            "extended": extended_production_binding(base,
                                                    campaign_observation=observation)}


def production_launch_boundary_checker(*, extended_binding, context, bundle,
                                       campaign_root,
                                       expected_working_directory):
    """E3B1BR2R1 F01: verify the production launch binding at the ACTUAL
    supervised launch boundary - not in the prepared plan.

    The returned callable is invoked by the accepted supervisor immediately
    before reservation and process creation, with the actual command vector,
    the actual child environment, the actual reservation ledger path and the
    actual working directory. Every fact is re-read at the boundary:

      * the actual child environment equals the approved production
        environment - including SNAP derived from the verified model
        directory - once the additive transport keys are removed;
      * the supervisor's reservation ledger IS the production-authorized
        ledger (path identity, file digest, one persistent campaign budget);
      * the actual debugger command file, target executable, extraction layout
        and transport configuration equal the production-bound campaign
        observation configuration;
      * the bound isolated runtime state is still fresh and the working
        directory is the authorized attempt working directory.

    A refusal here happens BEFORE the attempt is reserved: no campaign budget
    can be consumed by a launch whose binding does not match production
    authority. Refusal reasons name key/config identities only, never raw
    environment values or absolute model paths.
    """
    bindings = extended_binding["bindings"]
    observation = bindings.get("campaign_observation")
    if observation is None:
        # The production path always binds the actual campaign observation
        # configuration; its absence means this is not a production binding.
        return lambda facts: {"ok": False, "reason": (
            "production authorization does not bind the campaign observation "
            "configuration")}
    expected_environment = adapter.effective_production_environment(
        context["arm_id"], model_dir=Path(context["tokenizer"]).parent)
    transport_keys = set(TRANSPORT_ENV_KEYS) | {SCENARIO_ENV}
    allowed_transport = set(bundle["environment"]) | {SCENARIO_ENV}

    def check(facts):
        if not isinstance(facts, dict):
            return {"ok": False, "reason": "launch boundary facts malformed"}
        # 1. Actual child environment == approved production environment
        #    (including SNAP from the verified model directory).
        environment = facts.get("environment")
        if not isinstance(environment, dict):
            return {"ok": False, "reason": "launch boundary environment malformed"}
        unexpected_transport = sorted((set(environment) & transport_keys)
                                      - allowed_transport)
        if unexpected_transport:
            return {"ok": False, "reason": ("child environment carries unexpected "
                                            "transport keys: "
                                            + ",".join(unexpected_transport))}
        actual = {k: v for k, v in environment.items()
                  if k not in transport_keys}
        if actual != expected_environment:
            missing = sorted(set(expected_environment) - set(actual))
            unexpected = sorted(set(actual) - set(expected_environment))
            differing = sorted(k for k in set(actual) & set(expected_environment)
                               if actual[k] != expected_environment[k])
            details = []
            if "SNAP" in missing:
                details.append("SNAP missing: the verified model directory "
                               "environment binding is absent")
            elif "SNAP" in differing:
                details.append("SNAP is not derived from the verified model directory")
            if missing:
                details.append("missing: " + ",".join(k for k in missing if k != "SNAP"))
            if unexpected:
                details.append("unexpected: " + ",".join(unexpected))
            if differing:
                details.append("differs: " + ",".join(differing))
            return {"ok": False, "reason": ("production launch environment does not "
                                            "match the approved production environment ("
                                            + "; ".join(details) + ")")}
        # 2. The supervisor's reservation ledger IS the production-authorized
        #    ledger, with one persistent campaign budget.
        ledger_path = Path(str(facts.get("ledger_path") or ""))
        if (hashlib.sha256(str(ledger_path.resolve()).encode()).hexdigest()
                != bindings["ledger_identity"]):
            return {"ok": False, "reason": ("supervisor reservation ledger is not "
                                            "the production-authorized ledger")}
        try:
            ledger = camp.load_ledger(ledger_path)
        except (RuntimeError, OSError, json.JSONDecodeError, UnicodeDecodeError):
            return {"ok": False, "reason": ("production-authorized ledger unreadable "
                                            "at the launch boundary")}
        if ledger.get("campaign_id") != facts.get("campaign_id"):
            return {"ok": False, "reason": ("ledger campaign identity contradicts the "
                                            "launch boundary")}
        if camp.sha256_file(ledger_path) != bindings["ledger_sha256"]:
            return {"ok": False, "reason": ("production-authorized ledger changed "
                                            "before the launch boundary")}
        remaining = camp.MAX_ATTEMPTS - len(ledger.get("attempts", []))
        if remaining != bindings["remaining_budget"]:
            return {"ok": False, "reason": ("campaign launch budget does not match "
                                            "the production authorization")}
        # 3. Actual debugger command file, target, layout and transport equal
        #    the production-bound campaign observation configuration (re-read
        #    from disk at the boundary, never trusted from the prepared plan).
        try:
            disk_plan = load_campaign_plan(campaign_root)
        except (OSError, json.JSONDecodeError, KeyError) as exc:
            return {"ok": False,
                    "reason": f"campaign observation plan unavailable: {exc}"}
        if list(facts.get("command") or []) != list(disk_plan["command"]):
            return {"ok": False, "reason": ("executed debugger invocation differs "
                                            "from the production-bound campaign plan")}
        try:
            actual_observation = campaign_observation_binding(disk_plan)
        except (OSError, RuntimeError, KeyError, json.JSONDecodeError, TypeError) as exc:
            return {"ok": False,
                    "reason": f"campaign observation configuration unavailable: {exc}"}
        if actual_observation != observation:
            return {"ok": False, "reason": ("campaign observation configuration "
                                            "differs from the production-authorized "
                                            "configuration (command file, target, "
                                            "layout or transport)")}
        # 4. Working/runtime state: the bound isolated state is still fresh and
        #    the working directory is the authorized attempt working directory.
        working = facts.get("working_directory")
        if working is None or Path(str(working)).resolve() != Path(
                expected_working_directory).resolve():
            return {"ok": False, "reason": ("working directory differs from the "
                                            "authorized attempt working directory")}
        state = Path(context["runtime_state"])
        try:
            stat = state.stat()
        except OSError:
            return {"ok": False, "reason": ("bound isolated runtime state "
                                            "unavailable at the launch boundary")}
        identity = hashlib.sha256(camp.canonical_json(
            [stat.st_dev, stat.st_ino, str(state.resolve())])).hexdigest()
        if identity != bindings["runtime_state_identity"]:
            return {"ok": False, "reason": ("bound isolated runtime state identity "
                                            "differs at the launch boundary")}
        try:
            fresh_state = not any(state.iterdir())
        except OSError:
            fresh_state = False
        if not fresh_state:
            return {"ok": False, "reason": ("bound isolated runtime state is no "
                                            "longer fresh at the launch boundary")}
        return {"ok": True, "facts": {
            "verified_at": "actual-supervised-launch-boundary",
            "production_environment_match": True,
            "snap_from_verified_model_dir": True,
            "reservation_ledger_equivalence": True,
            "persistent_campaign_budget_match": True,
            "debugger_command_file_match": True,
            "debugger_target_match": True,
            "layout_match": True,
            "transport_match": True,
            "working_state_match": True,
            "runtime_state_fresh": True,
        }}

    return check


def execute_debugger_bound_observation(*, authorization_path, key_path,
                                       campaign_id, arm_id, campaign_root,
                                       attempt_root, engine_executable,
                                       model_gguf, tokenizer,
                                       scenario="normal",
                                       resource_probe=None,
                                       deadline_seconds=camp.OUTER_SECONDS,
                                       production_authorization=None) -> dict:
    """One executable debugger-bound observation attempt.

    Composes the accepted supervisor, protocol driver and LLDB extraction
    mechanism. The approved production engine is unreachable without a
    verified externally issued production authorization; model-free fixture
    children run under the SYNTHETIC_ONLY campaign authority exactly as the
    accepted synthetic workflow does.
    """
    blocked = {"schema": "c30e.e3b1br2.execution-result/1", "status": "BLOCKED",
               "process_created": False, "actual_colibri_model_launches": 0}
    if scenario not in FIXTURE_SCENARIOS:
        return {**blocked, "reason": "unknown observation scenario"}
    campaign_root = Path(campaign_root)
    try:
        plan = load_campaign_plan(campaign_root)
    except (OSError, json.JSONDecodeError, KeyError) as exc:
        return {**blocked, "reason": f"campaign observation plan unavailable: {exc}"}
    engine_executable = Path(engine_executable)
    if Path(plan["engine_path"]).resolve() != engine_executable.resolve():
        return {**blocked,
                "reason": "engine executable differs from the prepared campaign plan"}
    # Structural production guard: the approved engine identity is never
    # reachable without verified production authorization.
    engine_hash = camp.sha256_file(engine_executable)
    production_context = None
    production_authority_marker = None
    launch_binding = None
    if engine_hash == camp.APPROVED_EXECUTABLE_SHA256:
        if not production_authorization:
            return {**blocked,
                    "reason": ("approved engine identity requires an externally "
                               "issued production authorization")}
        auth_path, key_file, context = production_authorization
        base = adapter.production_boundary_bindings(**context)
        if not base.get("ok"):
            return {**production_authorization_refusal(
                base, {"reason": "isolated launch boundary unavailable"}),
                "status": "BLOCKED"}
        # E3B1BR2R1 F01: the production authorization must bind the ACTUAL
        # campaign observation configuration - the debugger command file
        # content re-hashed from disk, the debugger target executable
        # identity, the extraction layout and the transport configuration -
        # not merely the prepared plan.
        try:
            observation = campaign_observation_binding(plan)
        except (OSError, RuntimeError, KeyError, json.JSONDecodeError, TypeError) as exc:
            return {**blocked,
                    "reason": f"campaign observation configuration unavailable: {exc}"}
        launch_binding = extended_production_binding(base,
                                                     campaign_observation=observation)
        authority = adapter.verify_production_authorization(
            auth_path, key_file, campaign_id=campaign_id, arm_id=arm_id,
            launch_binding=launch_binding)
        if not authority["authorized"]:
            return {**production_authorization_refusal(launch_binding, authority),
                    "status": "BLOCKED"}
        production_context = context
        production_authority_marker = camp.sha256_file(auth_path)
    # Attempt-isolated preparation BEFORE process creation.
    attempt_root = Path(attempt_root)
    try:
        attempt_root.mkdir(parents=True, exist_ok=True)
        bundle = prepare_attempt(
            attempt_root=attempt_root / "attempt", campaign_id=campaign_id,
            arm_id=arm_id, request_id=1, key_path=key_path,
            layout_facts=plan["layout_facts"])
    except (OSError, RuntimeError) as exc:
        return {**blocked, "reason": f"attempt preparation refused: {exc}"}
    bundle["campaign_root"] = str(campaign_root)
    extra_environment = dict(bundle["environment"])
    extra_environment[SCENARIO_ENV] = scenario
    launch_boundary_check = None
    if production_context is not None:
        # E3B1BR2R1 F01: the approved production environment - including SNAP
        # derived from the verified model directory - rides the ACTUAL child
        # environment. The production delta over the sanitized canonical
        # environment is derived from the approved production environment
        # itself (never hardcoded), and the launch boundary checker
        # re-verifies the actual child environment, the production-authorized
        # reservation ledger, the debugger command file/target/layout/transport
        # and the working state at the supervised launch boundary itself -
        # before any reservation, so a refused binding never consumes campaign
        # budget.
        production_environment = adapter.effective_production_environment(
            arm_id, model_dir=Path(production_context["tokenizer"]).parent)
        canonical_environment = camp.sanitized_env(arm_id)
        for key, value in production_environment.items():
            if key not in canonical_environment:
                extra_environment[key] = value
        launch_boundary_check = production_launch_boundary_checker(
            extended_binding=launch_binding, context=production_context,
            bundle=bundle, campaign_root=campaign_root,
            expected_working_directory=str(attempt_root / "supervised"))
    session = debugger_observation_session_factory(
        bundle=bundle, scenario=scenario,
        production_authority_sha256=production_authority_marker)
    result = camp.execute_synthetic_arm(
        authorization_path=authorization_path, key_path=key_path, arm_id=arm_id,
        command=plan["command"], campaign_id=campaign_id,
        implementation_revision=camp.actual_implementation_revision(),
        engine_executable=engine_executable, model_gguf=model_gguf,
        tokenizer=tokenizer, resource_probe=resource_probe,
        deadline_seconds=deadline_seconds, observation_session=session,
        observation_root=attempt_root / "supervised",
        extra_environment=extra_environment,
        launch_boundary_check=launch_boundary_check)
    result["observation_connection"] = {
        "schema": CONNECTION_SCHEMA,
        "scenario": scenario,
        "timing_comparison": TIMING_VALIDITY,
        "production_engine_requires_authorization": True,
    }
    return result


def production_observation_entry(*, context, authorization_path, key_path,
                                 campaign_authorization_path,
                                 campaign_key_path,
                                 campaign_root, attempt_root, arm_id,
                                 campaign_id, resource_probe=None,
                                 deadline_seconds=camp.OUTER_SECONDS) -> dict:
    """Executable production entry: gate, then the same supervised workflow.

    This is NOT an unconditional `may_launch=false` preparation gate: when an
    externally issued production authorization verifies against the extended
    binding and fresh host admission passes, the identical supervised
    debugger-bound workflow executes. Without authority or admission it
    refuses with the specific reason and creates no process.
    """
    base = adapter.production_boundary_bindings(**context)
    if not base.get("ok"):
        return production_authorization_refusal(
            base, {"reason": "isolated launch boundary unavailable"})
    # E3B1BR2R1 F01: the production authorization must bind the ACTUAL
    # campaign observation configuration (command file content re-hashed from
    # disk, debugger target identity, layout and transport), computed exactly
    # as the workflow guard computes it.
    try:
        plan = load_campaign_plan(campaign_root)
        observation = campaign_observation_binding(plan)
    except (OSError, RuntimeError, KeyError, json.JSONDecodeError, TypeError) as exc:
        return production_authorization_refusal(
            base, {"reason": f"campaign observation configuration unavailable: {exc}"})
    extended = extended_production_binding(base, campaign_observation=observation)
    authority = adapter.verify_production_authorization(
        authorization_path, key_path, campaign_id=campaign_id, arm_id=arm_id,
        launch_binding=extended)
    if not authority["authorized"]:
        return production_authorization_refusal(extended, authority)
    facts = (resource_probe or camp.resource_facts)()
    admission = camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS,
                                      phase="launch")
    if not admission["ok"]:
        return {"schema": "c30e.e3b1br2.production-entry/1",
                "binding": extended, "authority_verified": True,
                "authority_reason": None,
                "fresh_host_admission": admission,
                "may_launch": False, "process_created": False,
                "actual_colibri_model_launches": 0,
                "reason": f"fresh host admission refused: {admission['reason']}"}
    result = execute_debugger_bound_observation(
        authorization_path=campaign_authorization_path,
        key_path=campaign_key_path,
        campaign_id=campaign_id, arm_id=arm_id,
        campaign_root=campaign_root, attempt_root=attempt_root,
        engine_executable=context["executable"], model_gguf=context["model_gguf"],
        tokenizer=context["tokenizer"], resource_probe=resource_probe,
        deadline_seconds=deadline_seconds,
        production_authorization=(authorization_path, key_path, context))
    created = bool(result.get("process_created"))
    return {"schema": "c30e.e3b1br2.production-entry/1",
            "binding": extended, "authority_verified": True,
            "authority_reason": None, "fresh_host_admission": admission,
            "execution": result,
            "may_launch": created, "process_created": created,
            "actual_colibri_model_launches": 1 if created else 0}