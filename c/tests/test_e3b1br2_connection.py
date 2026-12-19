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

E3B1BR2R1 controls (final launch binding closure):
  * F01: the production launch binding is verified at the ACTUAL supervised
    launch boundary - the actual child environment (including SNAP derived
    from the verified model directory), the authorized debugger target, the
    working/runtime state and the production-authorized reservation ledger;
  * F01: refusal of a missing model environment, a substituted ledger, a
    substituted target/configuration/working state and canonical
    extra_environment overrides - each BEFORE any campaign budget is consumed;
  * F01: one persistent campaign budget across all arms;
  * F02: the independent review's fabricated-provenance reproduction (an
    arbitrary 64-hex nonce with fully matching metadata) is refused by HMAC
    authentication, and a synthetic workflow never becomes production-eligible
    merely because its debugger extraction is genuine.
"""
from __future__ import annotations

import contextlib
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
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
        # E3B1BR2R1 F02: this is a SYNTHETIC_ONLY model-free workflow. Its
        # genuine debugger extraction binds under attempt provenance but is
        # NOT production-eligible - only a verified production authority for
        # the supervised attempt makes evidence production-eligible.
        assert recorder["production_eligible"] is False, recorder
        assert "NOT production-eligible" in recorder["synthetic_fixture"], recorder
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
                                           provenance_path=bundle["provenance_path"],
                                           provenance_key_path=key)
        assert result["bound"] is True, result
        assert result["qualification_authority"] == "ATTEMPT_PROVENANCE"
        # E3B1BR2R1 F02: without a verified production authority marker this
        # model-free workflow is NOT production-eligible (the eligibility
        # distinction is fully qualified in fabricated_provenance_refused).
        assert result["production_eligible"] is False, result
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
                                            provenance_path=bundle["provenance_path"],
                                            provenance_key_path=key)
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
                                            provenance_path=bundle["provenance_path"],
                                            provenance_key_path=key)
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
        computed = conn.production_extended_binding(
            context=context, campaign_root=setup["base"] / "campaign")
        assert computed["ok"], computed
        extended = computed["extended"]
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
        computed = conn.production_extended_binding(
            context=context, campaign_root=setup["base"] / "campaign")
        assert computed["ok"], computed
        auth, key = sign_standin_production(setup, "cpu-on",
                                            binding=computed["extended"])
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
        # E3B1BR2R1 F01: the production launch binding was verified at the
        # ACTUAL supervised launch boundary - the actual child environment
        # (including SNAP derived from the verified model directory), the
        # authorized debugger target/command file/layout/transport, the
        # working/runtime state and the production-authorized reservation
        # ledger with its persistent campaign budget.
        boundary = execution["launch_boundary"]
        assert boundary["checked"] is True and boundary["ok"] is True, boundary
        assert boundary["verified_at"] == "actual-supervised-launch-boundary", boundary
        for fact in ("production_environment_match", "snap_from_verified_model_dir",
                     "reservation_ledger_equivalence", "persistent_campaign_budget_match",
                     "debugger_command_file_match", "debugger_target_match",
                     "layout_match", "transport_match", "working_state_match",
                     "runtime_state_fresh"):
            assert boundary["facts"][fact] is True, (fact, boundary)
        ledger = json.loads(setup["ledger"].read_text())
        assert len(ledger["attempts"]) == 1 and ledger["max_attempts"] == 4, ledger
        observed["authorized_stand_in"] = {
            "may_launch": True, "status": execution["status"],
            "stand_in_is_model_free": True,
            "launch_boundary_verified_at_actual_boundary": True,
            "launch_boundary_facts": sorted(boundary["facts"]),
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


# ---------------------------------------------------------------------------
# E3B1BR2R1 F01 controls: the actual supervised launch boundary
# ---------------------------------------------------------------------------

def _production_fixture_setup(base, campaign_id):
    """Common stand-in layout for the launch-boundary controls."""
    base = Path(base)
    (base).mkdir(parents=True, exist_ok=True)
    engine = base / "engine"
    shutil.copyfile(FIXTURE, engine)
    engine.chmod(0o755)
    setup = campaign_setup(base, campaign_id=campaign_id, fixture=engine)
    context = isolated_context(setup["base"], setup, engine=engine)
    return setup, context, engine


def _boundary_checker(setup, context, base, *, arm_id="cpu-on"):
    computed = conn.production_extended_binding(
        context=context, campaign_root=setup["base"] / "campaign")
    assert computed["ok"], computed
    plan = conn.load_campaign_plan(setup["base"] / "campaign")
    bundle = conn.prepare_attempt(
        attempt_root=Path(base) / "att", campaign_id=setup["campaign_id"],
        arm_id=arm_id, request_id=1, key_path=setup["key"],
        layout_facts=plan["layout_facts"])
    checker = conn.production_launch_boundary_checker(
        extended_binding=computed["extended"], context=context, bundle=bundle,
        campaign_root=setup["base"] / "campaign",
        expected_working_directory=str(Path(base) / "att" / "supervised"))
    return plan, bundle, checker


def missing_model_environment_refused():
    """F01: the real executed environment must carry SNAP derived from the
    verified model directory. A missing or substituted model environment is
    refused at the actual launch boundary BEFORE any budget is consumed."""
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        base = Path(td) / "nosnap"
        setup, context, engine = _production_fixture_setup(base, "e3b1br2-nosnap")
        plan, bundle, checker = _boundary_checker(setup, context, base)
        transport_only = dict(bundle["environment"])
        transport_only[conn.SCENARIO_ENV] = "normal"

        def run(extra, working=None):
            return camp.execute_synthetic_arm(
                authorization_path=setup["authorization"], key_path=setup["key"],
                arm_id="cpu-on", command=plan["command"],
                campaign_id=setup["campaign_id"],
                implementation_revision=camp.actual_implementation_revision(),
                engine_executable=context["executable"],
                model_gguf=context["model_gguf"], tokenizer=context["tokenizer"],
                resource_probe=lambda: dict(HEALTHY), deadline_seconds=20,
                observation_session=lambda **kwargs: {"ok": True},
                observation_root=working or (base / "att" / "supervised"),
                extra_environment=extra, launch_boundary_check=checker)

        # (a) The production environment delta (SNAP from the verified model
        # directory) is missing entirely: refused before reservation.
        result = run(transport_only)
        assert result["status"] == "BLOCKED" and result["process_created"] is False, result
        assert "SNAP missing" in (result.get("reason") or ""), result
        observed["missing_snap_refused"] = True
        # (b) SNAP substituted with a non-verified model directory: refused.
        wrong = dict(transport_only)
        wrong["SNAP"] = str(base / "wrong-model-dir")
        wrong["Q36_MTP"] = "0"
        result = run(wrong)
        assert result["status"] == "BLOCKED" and result["process_created"] is False, result
        assert ("not derived from the verified model directory"
                in (result.get("reason") or "")), result
        observed["substituted_snap_refused"] = True
        # (c) The full approved production environment (the actual production
        # delta) binds and reaches the boundary check; the working-directory
        # substitution is refused with the environment itself valid.
        production_delta = dict(transport_only)
        production_environment = adapter.effective_production_environment(
            "cpu-on", model_dir=Path(context["tokenizer"]).parent)
        for key, value in production_environment.items():
            if key not in camp.sanitized_env("cpu-on"):
                production_delta[key] = value
        result = run(production_delta, working=base / "wrong-working-dir")
        assert result["status"] == "BLOCKED" and result["process_created"] is False, result
        assert "working directory differs" in (result.get("reason") or ""), result
        observed["working_state_substitution_refused"] = True
        # No refusal consumed campaign budget.
        ledger = json.loads(setup["ledger"].read_text())
        assert ledger["attempts"] == [] and ledger["max_attempts"] == 4, ledger
        observed["budget_not_consumed"] = True
    return observed


def substituted_ledger_refused():
    """F01: the supervisor's actual reservation ledger must BE the
    production-authorized ledger. A substitute ledger authorization is refused
    at the launch boundary; neither ledger's budget is consumed."""
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        base = Path(td) / "ledgersub"
        setup, context, engine = _production_fixture_setup(base, "e3b1br2-ledgersub")
        computed = conn.production_extended_binding(
            context=context, campaign_root=setup["base"] / "campaign")
        assert computed["ok"], computed
        auth, key = sign_standin_production(setup, "cpu-on",
                                            binding=computed["extended"])
        plan = conn.load_campaign_plan(setup["base"] / "campaign")
        # A substitute campaign authorization pointing at a DIFFERENT ledger
        # than the one the production authorization binds.
        substitute_ledger = base / "substitute-ledger.json"
        camp.provision_campaign(ledger_path=substitute_ledger,
                                lock_path=base / "substitute-lock",
                                campaign_id=setup["campaign_id"],
                                key_path=setup["key"],
                                implementation_revision=camp.actual_implementation_revision(),
                                synthetic_child_path=plan["command"][0],
                                synthetic_child_command=plan["command"],
                                engine_executable_path=engine)
        result = conn.execute_debugger_bound_observation(
            authorization_path=base / "substitute-ledger.authorization.json",
            key_path=setup["key"], campaign_id=setup["campaign_id"], arm_id="cpu-on",
            campaign_root=setup["base"] / "campaign",
            attempt_root=base / "attempt-sub", engine_executable=context["executable"],
            model_gguf=context["model_gguf"], tokenizer=context["tokenizer"],
            resource_probe=lambda: dict(HEALTHY),
            production_authorization=(auth, key, context))
        assert result["status"] == "BLOCKED" and result["process_created"] is False, result
        assert "production-authorized ledger" in (result.get("reason") or ""), result
        observed["substituted_ledger_refused"] = True
        ledger = json.loads(setup["ledger"].read_text())
        substitute = json.loads(substitute_ledger.read_text())
        assert ledger["attempts"] == [] and substitute["attempts"] == [], (ledger, substitute)
        observed["no_budget_consumed_either_ledger"] = True
    return observed


def substituted_target_configuration_refused():
    """F01: a substituted debugger target (command file changed after the
    production authorization was issued against the actual content) and
    canonical compute/observer/workload overrides via extra_environment are
    refused before any budget is consumed."""
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        base = Path(td) / "subst"
        setup, context, engine = _production_fixture_setup(base, "e3b1br2-subst")
        computed = conn.production_extended_binding(
            context=context, campaign_root=setup["base"] / "campaign")
        assert computed["ok"], computed
        auth, key = sign_standin_production(setup, "cpu-on",
                                            binding=computed["extended"])
        # (a) Substituted debugger target: modify the command file AFTER the
        # production authorization was issued against the actual content. The
        # entry re-hashes the actual command file into the bound digest, so
        # the authority no longer matches and no process is created.
        command_file = setup["base"] / "campaign" / "lldb.commands"
        original = command_file.read_text()
        assert "target create " + str(engine) in original, original
        command_file.write_text(original.replace(
            "target create " + str(engine),
            "target create " + str(engine) + ".substituted"))
        result = entry_call(context, setup, authorization_path=auth, key_path=key,
                            attempt_root=base / "attempt-subst",
                            resource_probe=lambda: dict(HEALTHY))
        assert result["may_launch"] is False and result["process_created"] is False, result
        assert result["authority_verified"] is False, result
        observed["substituted_target_refused"] = True
        command_file.write_text(original)  # restore the actual configuration
        # (b) Canonical observer/workload overrides via extra_environment:
        # refused by the supervisor before any reservation.
        plan, bundle, checker = _boundary_checker(setup, context, base)
        override = dict(bundle["environment"])
        override[conn.SCENARIO_ENV] = "normal"
        override["C30E_CCTV"] = "0"
        result = camp.execute_synthetic_arm(
            authorization_path=setup["authorization"], key_path=setup["key"],
            arm_id="cpu-on", command=plan["command"],
            campaign_id=setup["campaign_id"],
            implementation_revision=camp.actual_implementation_revision(),
            engine_executable=context["executable"],
            model_gguf=context["model_gguf"], tokenizer=context["tokenizer"],
            resource_probe=lambda: dict(HEALTHY), deadline_seconds=20,
            observation_session=lambda **kwargs: {"ok": True},
            observation_root=base / "att" / "supervised",
            extra_environment=override, launch_boundary_check=checker)
        assert result["status"] == "BLOCKED" and result["process_created"] is False, result
        assert "cannot override canonical" in (result.get("reason") or ""), result
        assert "C30E_CCTV" in (result.get("reason") or ""), result
        observed["observer_override_refused"] = True
        override = dict(bundle["environment"])
        override[conn.SCENARIO_ENV] = "normal"
        override["KV_SLOTS"] = "8"
        result = camp.execute_synthetic_arm(
            authorization_path=setup["authorization"], key_path=setup["key"],
            arm_id="cpu-on", command=plan["command"],
            campaign_id=setup["campaign_id"],
            implementation_revision=camp.actual_implementation_revision(),
            engine_executable=context["executable"],
            model_gguf=context["model_gguf"], tokenizer=context["tokenizer"],
            resource_probe=lambda: dict(HEALTHY), deadline_seconds=20,
            observation_session=lambda **kwargs: {"ok": True},
            observation_root=base / "att" / "supervised",
            extra_environment=override, launch_boundary_check=checker)
        assert result["status"] == "BLOCKED" and result["process_created"] is False, result
        assert "KV_SLOTS" in (result.get("reason") or ""), result
        observed["workload_override_refused"] = True
        ledger = json.loads(setup["ledger"].read_text())
        assert ledger["attempts"] == [], ledger
        observed["budget_not_consumed"] = True
    return observed


def campaign_budget_persistence():
    """F01: one persistent campaign budget across all arms. Arm 1 consumes
    exactly one of the four; arm 2's production authorization must bind the
    CURRENT remaining budget, and a stale-budget authorization is refused."""
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        base = Path(td) / "budget"
        setup, context, engine = _production_fixture_setup(base, "e3b1br2-budget")
        # Arm 1: cpu-on under a production authorization binding remaining=4.
        computed = conn.production_extended_binding(
            context=context, campaign_root=setup["base"] / "campaign")
        assert computed["ok"], computed
        assert computed["extended"]["bindings"]["remaining_budget"] == 4
        auth, key = sign_standin_production(setup, "cpu-on",
                                            binding=computed["extended"])
        result = entry_call(context, setup, authorization_path=auth, key_path=key,
                            attempt_root=base / "attempt-arm1",
                            resource_probe=lambda: dict(HEALTHY))
        assert result["authority_verified"] is True and result["may_launch"] is True, result
        assert result["execution"]["status"] == "COMPLETED", result
        ledger = json.loads(setup["ledger"].read_text())
        assert len(ledger["attempts"]) == 1 and ledger["max_attempts"] == 4, ledger
        observed["arm1_consumed_exactly_one"] = True
        # Arm 2: metal-on. The new authorization must bind remaining=3.
        context2 = isolated_context(setup["base"], setup, arm_id="metal-on",
                                    engine=engine)
        computed2 = conn.production_extended_binding(
            context=context2, campaign_root=setup["base"] / "campaign")
        assert computed2["ok"], computed2
        assert computed2["extended"]["bindings"]["remaining_budget"] == 3
        # A stale authorization (remaining=4) bound to the current boundary is
        # refused: the persistent budget is never replenished.
        stale_auth, stale_key = sign_standin_production(
            setup, "metal-on", binding=computed2["extended"], budget=4)
        stale = entry_call(context2, setup, authorization_path=stale_auth,
                           key_path=stale_key, attempt_root=base / "attempt-stale",
                           resource_probe=lambda: dict(HEALTHY))
        assert stale["may_launch"] is False and stale["process_created"] is False, stale
        assert stale["authority_verified"] is False, stale
        observed["stale_budget_authorization_refused"] = True
        # The current authorization (remaining=3) verifies and executes arm 2.
        auth2, key2 = sign_standin_production(setup, "metal-on",
                                              binding=computed2["extended"])
        result2 = entry_call(context2, setup, authorization_path=auth2, key_path=key2,
                             attempt_root=base / "attempt-arm2",
                             resource_probe=lambda: dict(HEALTHY))
        assert result2["authority_verified"] is True and result2["may_launch"] is True, result2
        assert result2["execution"]["status"] == "COMPLETED", result2
        assert result2["execution"]["launch_boundary"]["facts"][
            "persistent_campaign_budget_match"] is True, result2
        ledger = json.loads(setup["ledger"].read_text())
        assert len(ledger["attempts"]) == 2 and ledger["max_attempts"] == 4, ledger
        observed["arm2_bound_current_budget"] = True
        observed["one_persistent_budget_across_arms"] = True
    return observed


# ---------------------------------------------------------------------------
# E3B1BR2R1 F02 control: provenance authentication
# ---------------------------------------------------------------------------

def fabricated_provenance_refused():
    """F02: the independent review's reproduction - a fabricated provenance
    record with an arbitrary 64-hex nonce and fully matching metadata - is
    refused by HMAC authentication under the campaign authority. And a
    synthetic workflow never becomes production-eligible merely because its
    debugger extraction is genuine."""
    observed = {}
    with tempfile.TemporaryDirectory() as td:
        base = Path(td)
        key = base / "campaign.key"
        key.write_text("control-key")
        foreign = base / "foreign.key"
        foreign.write_text("foreign-key-material")
        identity = {"campaign_id": "e3b1br2-fab", "arm_id": "cpu-on",
                    "attempt_id": "attempt-F", "request_id": 1}
        # The fabricated provenance: an arbitrary 64-hex nonce with every
        # other field self-consistent (directory identity, release boundary,
        # seal, preparation time) - the exact reproduction from the review.
        fabricated = base / "fabricated"
        fresh.write_bounded_test_fixture(fabricated, compute=fresh.CPU_PROFILE,
                                         scenario="fabricated")
        fake_nonce = hashlib.sha256(b"fabricated-nonce").hexdigest()
        meta_path = fabricated / "metadata.json"
        meta = json.loads(meta_path.read_text())
        meta["boundary"] = fresh.expected_release_boundary(identity, fake_nonce)
        meta_path.write_text(json.dumps(meta, indent=2) + "\n")
        digest = adapter.extraction_manifest(fabricated, identity,
                                             role=fresh.FRESH_MANIFEST_ROLE)
        stat = fabricated.stat()
        record = {"schema": fresh.EXTRACTION_PROVENANCE_SCHEMA,
                  "campaign_id": identity["campaign_id"],
                  "arm_id": identity["arm_id"],
                  "request_id": identity["request_id"],
                  "extraction_dir": str(fabricated),
                  "dir_dev": stat.st_dev, "dir_ino": stat.st_ino,
                  "nonce": fake_nonce,
                  "prepared_at_wall_ns": time.time_ns() - 10 ** 9,
                  "sealed_manifest_sha256": digest,
                  "sealed_attempt_id": identity["attempt_id"]}
        prov_path = base / "fabricated-provenance.json"
        prov_path.write_text(json.dumps(record, indent=2, sort_keys=True) + "\n")
        # (a) With the campaign key: the fabricated nonce does not re-derive.
        result = fresh.bind_fresh_evidence(fabricated, identity,
                                           extraction_manifest_sha256=digest,
                                           provenance_path=prov_path,
                                           provenance_key_path=key)
        assert result["bound"] is False and "not authenticated" in result["reason"], result
        observed["fabricated_nonce_refused"] = True
        # (b) Without any authentication key: refused (fail-closed).
        result = fresh.bind_fresh_evidence(fabricated, identity,
                                           extraction_manifest_sha256=digest,
                                           provenance_path=prov_path)
        assert result["bound"] is False and "authority key" in result["reason"], result
        observed["missing_key_refused"] = True
        # (c) With a foreign key: the nonce is not authentic under THIS campaign.
        result = fresh.bind_fresh_evidence(fabricated, identity,
                                           extraction_manifest_sha256=digest,
                                           provenance_path=prov_path,
                                           provenance_key_path=foreign)
        assert result["bound"] is False and "not authenticated" in result["reason"], result
        observed["foreign_key_refused"] = True
        # (d) Genuine preparation under the campaign key binds; the eligibility
        # distinction: no production authority marker -> NOT production-eligible.
        bundle = conn.prepare_attempt(attempt_root=base / "genuine",
                                      campaign_id=identity["campaign_id"],
                                      arm_id=identity["arm_id"],
                                      request_id=1, key_path=key,
                                      layout_facts={"evidence_size": 496})
        extracted = bundle["extraction_dir"]
        fresh.write_bounded_test_fixture(extracted, compute=fresh.CPU_PROFILE,
                                         scenario="genuine")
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
                                           provenance_path=bundle["provenance_path"],
                                           provenance_key_path=key)
        assert result["bound"] is True, result
        assert result["qualification_authority"] == "ATTEMPT_PROVENANCE", result
        assert result["production_eligible"] is False, result
        assert "NOT production-eligible" in result["synthetic_fixture"], result
        observed["synthetic_workflow_not_production_eligible"] = True
        # (e) The same genuine extraction under a verified production authority
        # marker IS production-eligible: the marker distinguishes the workflow
        # authority; the HMAC still anchors the extraction itself.
        result = fresh.bind_fresh_evidence(extracted, identity,
                                           extraction_manifest_sha256=manifest,
                                           provenance_path=bundle["provenance_path"],
                                           provenance_key_path=key,
                                           production_authority_sha256="b" * 64)
        assert result["bound"] is True and result["production_eligible"] is True, result
        assert result["production_authority_sha256"] == "b" * 64, result
        observed["production_marker_eligible"] = True
        # (f) A malformed production authority marker is refused (fail-closed).
        result = fresh.bind_fresh_evidence(extracted, identity,
                                           extraction_manifest_sha256=manifest,
                                           provenance_path=bundle["provenance_path"],
                                           provenance_key_path=key,
                                           production_authority_sha256="not-a-digest")
        assert result["bound"] is False and "malformed" in result["reason"], result
        observed["malformed_marker_refused"] = True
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
         prepared_plan_describes_executable_connection),
        ("missing_model_environment_refused", missing_model_environment_refused),
        ("substituted_ledger_refused", substituted_ledger_refused),
        ("substituted_target_configuration_refused",
         substituted_target_configuration_refused),
        ("campaign_budget_persistence", campaign_budget_persistence),
        ("fabricated_provenance_refused", fabricated_provenance_refused)):
    check(name, fn)

verdict = {"schema": "c30e.e3b1br2.connection-controls/1", "controls": RESULTS,
           "count": len(RESULTS),
           "passed": sum(1 for r in RESULTS.values() if r["passed"]),
           "ok": all(r["passed"] for r in RESULTS.values()),
           "actual_colibri_model_launches": 0}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)