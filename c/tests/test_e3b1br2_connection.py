#!/usr/bin/env python3
"""E3B1BR2 focused controls: executable observation connection.

Everything here is model-free. The real debugger/extraction route is exercised
with the small model-free fixture (genuine recorder/capture sources, genuine
release boundary, accepted LLDB dump mechanism). Synthetic reader fixtures are
bounded controls labelled as such; the historical replay path is re-checked as
a negative control. The Colibri engine is NEVER launched: the approved engine
identity is only ever reached through stand-in copies of the fixture under
patched-hash controls, which execute the fixture binary, never a model.

Controls (assignment §4):
  * success: CPU-ON / Metal-ON / observer-OFF arms through the real workflow;
  * extraction failure, protocol failure, inferior nonzero exit, hang cleanup;
  * stale / cross-attempt / synthetic provenance refusal (F02);
  * allocation positive / boundary / negative controls (F03);
  * authority refusal (missing, mismatched, admission) and the structural
    production-engine guard;
  * the authorized stand-in path proving the entry is executable and not an
    unconditional may_launch=false preparation gate.
"""
from __future__ import annotations

import contextlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp                       # noqa: E402
import e3b1a_production_adapter as adapter         # noqa: E402
import e3b1br2_observation_connection as conn      # noqa: E402
import c30e_cctv_fresh_reader as fresh             # noqa: E402

RESULTS = {}
HEALTHY = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 100,
           "disk_free_gib": 20, "concurrent_large_model_risk": False,
           "process_discovery_status": "ok"}
ADMISSION_REFUSED = {"readings_valid": True, "memory_free_percent": 5,
                     "swap_used_mib": 100, "disk_free_gib": 20,
                     "concurrent_large_model_risk": False,
                     "process_discovery_status": "ok"}

# Build the model-free fixture once (genuine recorder/capture sources,
# production gating only) and pre-compile the frozen validator wrapper.
_FIXTURE_BUILD = tempfile.mkdtemp(prefix="e3b1br2-fixture-")
FIXTURE = Path(_FIXTURE_BUILD) / "observation_fixture"
subprocess.run(["clang", "-O1", "-DC30E_CCTV_ENABLED=1", "-Wno-deprecated-pragma",
                "-Ic", str(HERE / "test_e3b1br2_observation_fixture.c"),
                str(HERE.parent / "c30e_cctv_observer.c"),
                str(HERE.parent / "c30e_cctv_capture.c"), "-lpthread",
                "-o", str(FIXTURE)],
               cwd=HERE.parent.parent, capture_output=True, check=True, timeout=180)
FIXTURE.chmod(0o755)
fresh.compile_fresh_validator()


@contextlib.contextmanager
def approved_hashes():
    """Patch ONLY the stand-in identity names; every other hash is real."""
    real = camp.sha256_file

    def patched(path):
        name = Path(str(path)).name
        if name in ("engine", "qwen36_engine"):
            return camp.APPROVED_EXECUTABLE_SHA256
        if name == "m.gguf":
            return camp.APPROVED_MODEL_SHA256
        if name == "tokenizer.json":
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
    except Exception as exc:  # noqa: BLE001 - the control reports failure
        import traceback
        RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}",
                         "traceback": traceback.format_exc()}


def campaign_setup(base, *, campaign_id, fixture=None):
    """Prepare the campaign observation and provision its authorization."""
    base = Path(base)
    base.mkdir(parents=True, exist_ok=True)
    fixture = Path(fixture) if fixture else FIXTURE
    key = base / "campaign.key"
    key.write_text("e3b1br2-control-key")
    plan = conn.prepare_campaign_observation(campaign_root=base / "campaign",
                                             engine_path=fixture, arm_id="cpu-on")
    revision = camp.actual_implementation_revision()
    ledger = base / "ledger.json"
    camp.provision_campaign(ledger_path=ledger, lock_path=base / "lock",
                            campaign_id=campaign_id, key_path=key,
                            implementation_revision=revision,
                            synthetic_child_path=plan["command"][0],
                            synthetic_child_command=plan["command"],
                            engine_executable_path=fixture)
    for name in ("m.gguf", "tokenizer.json"):
        (base / name).write_text("stand-in")
    return {"base": base, "key": key, "plan": plan, "ledger": ledger,
            "campaign_id": campaign_id,
            "authorization": base / "ledger.authorization.json"}


def run_arm(setup, arm_id, *, attempt_name, scenario="normal",
            deadline_seconds=40, resource_probe=None):
    return conn.execute_debugger_bound_observation(
        authorization_path=setup["authorization"], key_path=setup["key"],
        campaign_id=setup["campaign_id"], arm_id=arm_id,
        campaign_root=setup["base"] / "campaign",
        attempt_root=setup["base"] / attempt_name,
        engine_executable=FIXTURE, model_gguf=setup["base"] / "m.gguf",
        tokenizer=setup["base"] / "tokenizer.json", scenario=scenario,
        resource_probe=resource_probe or (lambda: dict(HEALTHY)),
        deadline_seconds=deadline_seconds)


def isolated_context(base, setup, *, arm_id="cpu-on", engine=None):
    """Fresh isolated executable/backend/state layout for boundary bindings.

    production_boundary_bindings requires executable, backend object and
    runtime state to share one parent directory; the engine stand-in is a
    copy of the model-free fixture (never a model).
    """
    base = Path(base)
    engine = Path(engine) if engine else base / "engine"
    if not engine.exists():
        shutil.copyfile(FIXTURE, engine)
        engine.chmod(0o755)
    backend = base / "backend.o"
    backend.write_text("stand-in")
    state = base / "runtime-state"
    state.mkdir(exist_ok=True)
    return {"campaign_id": setup["campaign_id"], "arm_id": arm_id,
            "executable": engine, "backend_object": backend,
            "model_gguf": base / "m.gguf", "tokenizer": base / "tokenizer.json",
            "runtime_state": state, "ledger_path": setup["ledger"]}


def sign_standin_production(setup, arm_id, key_material=b"production-key",
                            budget=None, campaign_id=None, arm=None,
                            revision=None, engine=None, binding=None):
    if budget is None:
        budget = binding["bindings"]["remaining_budget"] if binding else 1
    record = {"schema": adapter.PRODUCTION_AUTH_SCHEMA,
              "authority": adapter.PRODUCTION_AUTHORITY_KIND,
              "launch_authorized": True,
              "campaign_id": campaign_id or setup["campaign_id"],
              "arm": arm or arm_id,
              "implementation_revision": revision
              or camp.actual_implementation_revision(),
              "engine_sha256": engine or camp.APPROVED_EXECUTABLE_SHA256,
              "model_sha256": camp.APPROVED_MODEL_SHA256,
              "tokenizer_sha256": camp.APPROVED_TOKENIZER_SHA256,
              "model_launch_budget_remaining": budget}
    if binding is not None:
        record["launch_binding_sha256"] = binding["sha256"]
    key_path = setup["base"] / "production.key"
    key_path.write_bytes(key_material)
    record["signature"] = adapter.sign_production_authorization(record,
                                                                key_material)
    path = setup["base"] / "production.authorization.json"
    path.write_text(json.dumps(record, indent=2, sort_keys=True) + "\n")
    return path, key_path


def entry_call(context, setup, *, authorization_path, key_path,
               attempt_root, resource_probe):
    return conn.production_observation_entry(
        context=context, authorization_path=authorization_path,
        key_path=key_path,
        campaign_authorization_path=setup["authorization"],
        campaign_key_path=setup["key"],
        campaign_root=setup["base"] / "campaign",
        attempt_root=attempt_root, arm_id=context["arm_id"],
        campaign_id=setup["campaign_id"], resource_probe=resource_probe)


# ---------------------------------------------------------------------------
# Real debugger/extraction workflow controls (model-free fixture)
# ---------------------------------------------------------------------------

def real_debugger_workflow_success():
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        setup = campaign_setup(Path(td) / "cpu", campaign_id="e3b1br2-cpu")
        result = run_arm(setup, "cpu-on", attempt_name="attempt-1")
        assert result["status"] == "COMPLETED", result
        assert result["process_created"] is True
        assert result["cleanup_verified"] is True, result
        assert result["publication"]["allowed"] is True, result
        observation = result["observation"]
        assert observation["ok"] is True, observation
        recorder = observation["recorder"]
        assert recorder["bound"] is True, recorder
        assert recorder["qualification_authority"] == "ATTEMPT_PROVENANCE"
        assert recorder["production_eligible"] is True
        assert observation["debugger_observed"] is True
        assert observation["timing_comparison"]["debugger_observed"] is True
        assert (observation["timing_comparison"]["on_vs_off_wall_clock"]
                == "NOT_VALID_AS_CAMERA_OVERHEAD")
        assert observation["inferior_exit"]["exit_status"] == 0
        assert recorder["validator_verdict"] == "INDETERMINATE"
        assert recorder["complete"] is False  # honest: no completeness claim
        assert 0 < recorder["bounded_counts"]["admitted_events"] <= fresh.MAX_EVENTS
        assert recorder["observations"]["gpu_command_count"] == 0
        # The extraction really came from the release boundary: metadata
        # carries this attempt's provenance boundary string.
        extracted = setup["base"] / "attempt-1" / "attempt" / "extracted"
        meta = json.loads((extracted / "metadata.json").read_text())
        assert meta["event_count"] == recorder["bounded_counts"]["admitted_events"]
        assert "nonce=" in meta["boundary"]
        provenance = json.loads(
            (setup["base"] / "attempt-1" / "attempt" / "provenance.json").read_text())
        ledger = json.loads(setup["ledger"].read_text())
        attempt = ledger["attempts"][-1]
        assert attempt["status"] == "COMPLETED"
        assert provenance["sealed_attempt_id"] == attempt["reserved_at"]
        assert len(provenance["sealed_manifest_sha256"]) == 64
        assert attempt["evidence"]["observation"]["recorder"]["bound"] is True
        observed["cpu_on"] = {"status": result["status"],
                              "admitted_events": recorder["bounded_counts"]["admitted_events"],
                              "verdict": recorder["validator_verdict"],
                              "cleanup_verified": result["cleanup_verified"],
                              "publication_allowed": True}
    return observed


def metal_on_workflow():
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        setup = campaign_setup(Path(td) / "metal", campaign_id="e3b1br2-metal")
        result = run_arm(setup, "metal-on", attempt_name="attempt-1")
        assert result["status"] == "COMPLETED", result
        recorder = result["observation"]["recorder"]
        assert recorder["bound"] is True, recorder
        # GPU command counts are observations, never prescriptions: the
        # model-free fixture carries no GPU chains and that is recorded, not
        # treated as a violation and not presented as Metal participation.
        assert recorder["observations"]["gpu_command_count"] == 0
        assert recorder["gpu_participation"] == "NOT_ESTABLISHED_BY_FOOTAGE"
        assert result["observation"]["accounting"]["available"] is True
        observed["metal_on"] = {"status": result["status"],
                                "observed_gpu_commands": 0,
                                "participation": "accounting report only"}
    return observed


def observer_off_arm_no_recorder_evidence():
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        setup = campaign_setup(Path(td) / "off", campaign_id="e3b1br2-off")
        result = run_arm(setup, "cpu-off", attempt_name="attempt-1")
        assert result["status"] == "COMPLETED", result
        observation = result["observation"]
        assert observation["ok"] is True, observation
        assert observation["recorder"] == {"bound": False, "role": "NONE"}
        assert result["publication"]["allowed"] is True
        observed["cpu_off"] = {"status": result["status"],
                               "recorder": observation["recorder"]}
    return observed


def extraction_failure_and_campaign_stop():
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        setup = campaign_setup(Path(td) / "noext", campaign_id="e3b1br2-noext")
        first = run_arm(setup, "cpu-on", attempt_name="attempt-1",
                        scenario="no_release")
        assert first["status"] == "FAILED", first
        assert first["publication"]["allowed"] is False
        assert "extraction" in (first["observation"].get("reason") or "")
        second = run_arm(setup, "metal-on", attempt_name="attempt-2")
        assert second["status"] == "BLOCKED" and second["process_created"] is False
        ledger = json.loads(setup["ledger"].read_text())
        assert ledger.get("campaign_stop")
        assert len(ledger["attempts"]) == 1
        observed["no_release"] = {"first": first["status"],
                                  "second": second["status"],
                                  "stop_persisted": True,
                                  "second_created": second["process_created"]}
    return observed


def protocol_failure_control():
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        setup = campaign_setup(Path(td) / "proto", campaign_id="e3b1br2-proto")
        result = run_arm(setup, "cpu-on", attempt_name="attempt-1",
                         scenario="protocol_break", deadline_seconds=20)
        assert result["status"] == "FAILED", result
        assert result["publication"]["allowed"] is False
        reason = result["observation"].get("reason") or ""
        assert "protocol session failed" in reason, result
        observed["protocol_break"] = {"status": result["status"],
                                      "reason_class": "protocol failure"}
    return observed


def inferior_exit_status_control():
    """lldb --batch exits 0 even for an inferior exiting 7: the workflow must
    interpret the debugger-recorded inferior status, never the debugger's."""
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        setup = campaign_setup(Path(td) / "exit7", campaign_id="e3b1br2-exit7")
        result = run_arm(setup, "cpu-on", attempt_name="attempt-1",
                         scenario="bad_exit", deadline_seconds=25)
        assert result["status"] == "FAILED", result
        assert result["publication"]["allowed"] is False
        reason = result["observation"].get("reason") or ""
        assert "inferior exit status 7" in reason, result
        observed["bad_exit"] = {"status": result["status"],
                                "inferior_exit_status": 7,
                                "lldb_rc_is_never_the_inferior_status": True}
    return observed


def owned_cleanup_hang_control():
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        setup = campaign_setup(Path(td) / "hang", campaign_id="e3b1br2-hang")
        result = run_arm(setup, "cpu-on", attempt_name="attempt-1",
                         scenario="hang", deadline_seconds=8)
        assert result["status"] in ("FAILED", "TIMEOUT", "STOPPED"), result
        assert result["cleanup_verified"] is True, result
        cleanup = result.get("cleanup") or {}
        assert not cleanup.get("surviving_owned"), cleanup
        ledger = json.loads(setup["ledger"].read_text())
        assert ledger.get("campaign_stop")
        observed["hang"] = {"status": result["status"],
                            "cleanup_verified": True,
                            "surviving_owned": cleanup.get("surviving_owned")}
    return observed


# ---------------------------------------------------------------------------
# F02 provenance controls (reader level)
# ---------------------------------------------------------------------------

def provenance_refusal_controls():
    observed = {}
    with tempfile.TemporaryDirectory() as td:
        base = Path(td)
        key = base / "campaign.key"
        key.write_text("control-key")
        identity = {"campaign_id": "e3b1br2-f02", "arm_id": "cpu-on",
                    "attempt_id": "attempt-A", "request_id": 1}
        # (a) No provenance and no fixture authority: refused.
        fresh.write_bounded_test_fixture(base / "noprov", compute=fresh.CPU_PROFILE,
                                         scenario="noprov")
        digest = adapter.extraction_manifest(base / "noprov", identity,
                                             role=fresh.FRESH_MANIFEST_ROLE)
        result = fresh.bind_fresh_evidence(base / "noprov", identity,
                                           extraction_manifest_sha256=digest)
        assert result["bound"] is False and "provenance" in result["reason"], result
        observed["no_authority_refused"] = True
        # (b) A genuine attempt-bound bundle seals and binds once...
        bundle = conn.prepare_attempt(attempt_root=base / "att",
                                      campaign_id=identity["campaign_id"],
                                      arm_id=identity["arm_id"],
                                      request_id=1, key_path=key,
                                      layout_facts={"evidence_size": 496})
        extracted = bundle["extraction_dir"]
        fresh.write_bounded_test_fixture(extracted, compute=fresh.CPU_PROFILE,
                                         scenario="real")
        # The genuine release-boundary metadata carries the attempt boundary.
        meta_path = extracted / "metadata.json"
        meta = json.loads(meta_path.read_text())
        meta["boundary"] = bundle["boundary"]
        meta_path.write_text(json.dumps(meta, indent=2) + "\n")
        manifest = adapter.extraction_manifest(extracted, identity,
                                               role=fresh.FRESH_MANIFEST_ROLE)
        sealed, reason = conn.seal_provenance(bundle["provenance_path"],
                                              identity=identity,
                                              extraction_manifest_sha256=manifest)
        assert sealed, reason
        result = fresh.bind_fresh_evidence(extracted, identity,
                                           extraction_manifest_sha256=manifest,
                                           provenance_path=bundle["provenance_path"])
        assert result["bound"] is True, result
        assert result["qualification_authority"] == "ATTEMPT_PROVENANCE"
        assert result["production_eligible"] is True
        observed["attempt_bound_binding"] = True
        # (c) ...and the same directory can never be sealed under a second,
        #     different attempt identity (the F02 reproduction).
        other = {**identity, "attempt_id": "attempt-B"}
        sealed2, reason2 = conn.seal_provenance(bundle["provenance_path"],
                                                identity=other,
                                                extraction_manifest_sha256=manifest)
        assert sealed2 is False and "cross-attempt" in reason2, (sealed2, reason2)
        other_digest = adapter.extraction_manifest(extracted, other,
                                                   role=fresh.FRESH_MANIFEST_ROLE)
        result2 = fresh.bind_fresh_evidence(extracted, other,
                                            extraction_manifest_sha256=other_digest,
                                            provenance_path=bundle["provenance_path"])
        assert result2["bound"] is False, result2
        observed["cross_attempt_reseal_refused"] = True
        # (d) Stale footage: an extraction whose boundary carries a foreign
        #     (stale/synthetic) nonce never qualifies under provenance.
        stale = base / "stale"
        fresh.write_bounded_test_fixture(stale, compute=fresh.CPU_PROFILE,
                                         scenario="stale")
        stale_meta = stale / "metadata.json"
        smeta = json.loads(stale_meta.read_text())
        smeta["boundary"] = ("c30e_cctv_capture_evidence_release entry "
                             "attempt/old/old/1 nonce=" + "0" * 64)
        stale_meta.write_text(json.dumps(smeta, indent=2) + "\n")
        stale_digest = adapter.extraction_manifest(stale, identity,
                                                   role=fresh.FRESH_MANIFEST_ROLE)
        result3 = fresh.bind_fresh_evidence(stale, identity,
                                            extraction_manifest_sha256=stale_digest,
                                            provenance_path=bundle["provenance_path"])
        assert result3["bound"] is False, result3
        observed["stale_boundary_refused"] = True
        # (e) Fixture authority remains available and explicitly labelled.
        fixture_dir = base / "fixturectl"
        fresh.write_bounded_test_fixture(fixture_dir, compute=fresh.CPU_PROFILE,
                                         scenario="fixture")
        fixture_digest = adapter.extraction_manifest(fixture_dir, identity,
                                                     role=fresh.FRESH_MANIFEST_ROLE)
        result4 = fresh.bind_fresh_evidence(fixture_dir, identity,
                                            extraction_manifest_sha256=fixture_digest,
                                            fixture_authority=fresh.FIXTURE_AUTHORITY)
        assert result4["bound"] is True, result4
        assert result4["qualification_authority"] == fresh.FIXTURE_AUTHORITY
        assert result4["production_eligible"] is False
        observed["fixture_authority_labelled"] = True
        # (f) Provenance and fixture authority are mutually exclusive.
        result5 = fresh.bind_fresh_evidence(fixture_dir, identity,
                                            extraction_manifest_sha256=fixture_digest,
                                            provenance_path=bundle["provenance_path"],
                                            fixture_authority=fresh.FIXTURE_AUTHORITY)
        assert result5["bound"] is False and "mutually exclusive" in result5["reason"]
        observed["authority_exclusivity"] = True
    return observed


# ---------------------------------------------------------------------------
# F03 allocation controls (positive / boundary / negative)
# ---------------------------------------------------------------------------

def edit_metadata(directory, **changes):
    path = Path(directory) / "metadata.json"
    meta = json.loads(path.read_text())
    meta.update(changes)
    path.write_text(json.dumps(meta, indent=2) + "\n")
    return meta


def bind_fixture(base, name, identity, **changes):
    directory = Path(base) / name
    fresh.write_bounded_test_fixture(directory, compute=fresh.CPU_PROFILE,
                                     scenario=name)
    if changes:
        edit_metadata(directory, **changes)
    digest = adapter.extraction_manifest(directory, identity,
                                         role=fresh.FRESH_MANIFEST_ROLE)
    return fresh.bind_fresh_evidence(directory, identity,
                                     extraction_manifest_sha256=digest,
                                     fixture_authority=fresh.FIXTURE_AUTHORITY)


def allocation_controls_f03():
    observed = {}
    identity = {"campaign_id": "e3b1br2-f03", "arm_id": "cpu-on",
                "attempt_id": "alloc-1", "request_id": 1}
    with tempfile.TemporaryDirectory() as td:
        base = Path(td)
        # Positive: the accepted component scale binds.
        result = bind_fixture(base, "positive", identity)
        assert result["bound"] is True, result
        observed["positive_bound"] = True
        # Boundary: recorder_allocated_bytes == recorder_allocation_limit.
        result = bind_fixture(base, "boundary_eq", identity,
                              recorder_allocated_bytes=1048576)
        assert result["bound"] is True, result
        observed["boundary_allocated_eq_limit_bound"] = True
        # Boundary: aggregate exactly at the single 64 MiB ceiling.
        limit = 64 * 1024 * 1024 - 523776 - 8864 - 496
        result = bind_fixture(base, "boundary_ceiling", identity,
                              recorder_allocation_limit=limit,
                              aggregate_allocation_bound=64 * 1024 * 1024)
        assert result["bound"] is True, result
        observed["boundary_64mib_inclusive"] = True
        # Negative (F03 reproduction): allocated = limit + 1.
        result = bind_fixture(base, "f03_repro", identity,
                              recorder_allocated_bytes=1048577)
        assert result["bound"] is False, result
        assert "recorder allocated bytes exceed" in result["reason"], result
        observed["allocated_over_limit_refused"] = True
        # Negative: zero recorder allocation limit.
        result = bind_fixture(base, "zero_limit", identity,
                              recorder_allocation_limit=0,
                              aggregate_allocation_bound=523776 + 8864 + 496,
                              recorder_allocated_bytes=0)
        assert result["bound"] is False and "limit is zero" in result["reason"], result
        observed["zero_limit_refused"] = True
        # Negative: sink allocation not a multiple of the event record size
        # (aggregate compensated so the sum check alone cannot catch it).
        result = bind_fixture(base, "sink_multiple", identity,
                              sink_allocation_bytes=523777,
                              context_allocation_bytes=8863)
        assert result["bound"] is False and "multiple" in result["reason"], result
        observed["sink_multiple_refused"] = True
        # Negative: evidence allocation inconsistent with the extraction layout.
        result = bind_fixture(base, "evidence_size", identity,
                              evidence_allocation_bytes=497,
                              context_allocation_bytes=8863)
        assert result["bound"] is False and "evidence allocation" in result["reason"], result
        observed["evidence_layout_refused"] = True
        # Negative: above the single 64 MiB ceiling (preserved control).
        result = bind_fixture(base, "over_ceiling", identity,
                              aggregate_allocation_bound=64 * 1024 * 1024 + 1)
        assert result["bound"] is False and "allocation bound" in result["reason"], result
        observed["ceiling_refused"] = True
    return observed


# ---------------------------------------------------------------------------
# Authority controls (F01: executable connection, never granted authority)
# ---------------------------------------------------------------------------

def authority_refusal_controls():
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        base = Path(td)
        (base / "auth").mkdir(parents=True)
        engine = base / "auth" / "engine"
        shutil.copyfile(FIXTURE, engine)
        engine.chmod(0o755)
        setup = campaign_setup(base / "auth", campaign_id="e3b1br2-auth",
                               fixture=engine)
        context = isolated_context(setup["base"], setup, engine=engine)
        # (a) Missing authorization record: refused with the authority reason.
        result = entry_call(context, setup,
                            authorization_path=base / "missing.json",
                            key_path=base / "missing.key",
                            attempt_root=base / "attempt-x",
                            resource_probe=lambda: dict(HEALTHY))
        assert result["may_launch"] is False and result["process_created"] is False
        assert result["authority_verified"] is False, result
        observed["missing_authorization_refused"] = True
        # (b) Signed stand-in record but binding mismatch: refused.
        auth, key = sign_standin_production(setup, "cpu-on", binding=None)
        result = entry_call(context, setup, authorization_path=auth,
                            key_path=key, attempt_root=base / "attempt-y",
                            resource_probe=lambda: dict(HEALTHY))
        assert result["may_launch"] is False
        assert result["authority_verified"] is False
        assert "bound" in (result.get("authority_reason") or ""), result
        observed["binding_mismatch_refused"] = True
        # (c) Correct binding but admission refused: no process.
        extended = conn.extended_production_binding(
            adapter.production_boundary_bindings(**context))
        auth, key = sign_standin_production(setup, "cpu-on", binding=extended)
        result = entry_call(context, setup, authorization_path=auth,
                            key_path=key, attempt_root=base / "attempt-z",
                            resource_probe=lambda: dict(ADMISSION_REFUSED))
        assert result["may_launch"] is False and result["process_created"] is False
        assert result["authority_verified"] is True
        assert "admission refused" in (result.get("reason") or ""), result
        observed["admission_refusal_no_process"] = True
        # (d) Structural guard: the approved engine identity is unreachable
        #     without verified production authorization (workflow level).
        result = conn.execute_debugger_bound_observation(
            authorization_path=setup["authorization"], key_path=setup["key"],
            campaign_id=setup["campaign_id"], arm_id="cpu-on",
            campaign_root=setup["base"] / "campaign",
            attempt_root=base / "attempt-guard",
            engine_executable=context["executable"],
            model_gguf=context["model_gguf"],
            tokenizer=context["tokenizer"],
            resource_probe=lambda: dict(HEALTHY))
        assert result["status"] == "BLOCKED" and result["process_created"] is False
        assert "production authorization" in (result.get("reason") or ""), result
        observed["engine_identity_guard"] = True
    return observed


def authorized_stand_in_execution():
    """The entry is executable: with verified authority and admission it runs
    the SAME supervised workflow. The child here is the model-free fixture
    under patched stand-in identities - never a model."""
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        base = Path(td)
        (base / "exec").mkdir(parents=True)
        engine = base / "exec" / "engine"
        shutil.copyfile(FIXTURE, engine)
        engine.chmod(0o755)
        setup = campaign_setup(base / "exec", campaign_id="e3b1br2-exec",
                               fixture=engine)
        context = isolated_context(setup["base"], setup, engine=engine)
        extended = conn.extended_production_binding(
            adapter.production_boundary_bindings(**context))
        auth, key = sign_standin_production(setup, "cpu-on", binding=extended)
        result = entry_call(context, setup, authorization_path=auth,
                            key_path=key, attempt_root=base / "attempt-run",
                            resource_probe=lambda: dict(HEALTHY))
        assert result["authority_verified"] is True, result
        assert result["may_launch"] is True, result
        assert result["process_created"] is True, result
        execution = result["execution"]
        assert execution["status"] == "COMPLETED", execution
        recorder = execution["observation"]["recorder"]
        assert recorder["bound"] is True and recorder["production_eligible"] is True
        assert execution["cleanup_verified"] is True
        observed["authorized_stand_in"] = {
            "may_launch": True, "status": execution["status"],
            "stand_in_is_model_free": True,
            "entry_reported_launch_count": result["actual_colibri_model_launches"],
            "note": ("The stand-in child is the model-free fixture; the "
                     "approved-identity hashes are patched control values. "
                     "No Colibri model was launched.")}
    return observed


def prepared_plan_describes_executable_connection():
    """The prepared plan (E3B1BR1 interface) now describes the executable
    live-pipe connection and is never executed by planning alone."""
    import e3b1br1_fresh_integration as freshint
    with tempfile.TemporaryDirectory() as td:
        plan = freshint.fresh_supervised_plan(
            arm_id="metal-on", observation_root=Path(td) / "observation",
            engine_path=adapter.ENGINE)
        assert plan["executed"] is False
        content = plan["command_file_content"]
        assert conn.RELEASE_SYMBOL in content
        assert "m5b_lldb.py" in content
        assert "-i " in content and "fifo_in" in content
        assert "request.bin" not in content and "protocol.log" not in content
        assert "inferior-exit.json" in content
        assert plan["timing_validity"]["debugger_observed"] is True
        assert "M5B_NONCE" in plan["environment_keys"]
        observed = {"plan_describes_live_pipes": True,
                    "plan_requires_layout_generation": True,
                    "plan_never_executed_by_planning": True}
    return observed


for name, fn in (
        ("real_debugger_workflow_success", real_debugger_workflow_success),
        ("metal_on_workflow", metal_on_workflow),
        ("observer_off_arm_no_recorder_evidence",
         observer_off_arm_no_recorder_evidence),
        ("extraction_failure_and_campaign_stop",
         extraction_failure_and_campaign_stop),
        ("protocol_failure_control", protocol_failure_control),
        ("inferior_exit_status_control", inferior_exit_status_control),
        ("owned_cleanup_hang_control", owned_cleanup_hang_control),
        ("provenance_refusal_controls", provenance_refusal_controls),
        ("allocation_controls_f03", allocation_controls_f03),
        ("authority_refusal_controls", authority_refusal_controls),
        ("authorized_stand_in_execution", authorized_stand_in_execution),
        ("prepared_plan_describes_executable_connection",
         prepared_plan_describes_executable_connection)):
    check(name, fn)

verdict = {"schema": "c30e.e3b1br2.connection-controls/1", "controls": RESULTS,
           "count": len(RESULTS),
           "passed": sum(1 for r in RESULTS.values() if r["passed"]),
           "ok": all(r["passed"] for r in RESULTS.values()),
           "actual_colibri_model_launches": 0}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)