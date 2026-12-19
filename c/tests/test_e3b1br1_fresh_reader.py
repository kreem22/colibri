#!/usr/bin/env python3
"""E3B1BR1 focused controls: fresh CPU/Metal evidence qualification.

Everything here is model-free. Synthetic fixtures are bounded controls,
never production footage; historical replay obligations are re-checked as
negative controls. The Colibri engine is never launched.
"""
from __future__ import annotations

import contextlib
import hashlib
import json
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp
import e3b1a_production_adapter as adapter
import e3b1br1_fresh_integration as freshint
import c30e_cctv_fresh_reader as fresh

RESULTS = {}
FIXTURE_17 = (adapter.REPLAY_SOURCE.parent / "model-free-extraction-r5" / "extracted")
HEALTHY = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 100,
           "disk_free_gib": 20, "concurrent_large_model_risk": False,
           "process_discovery_status": "ok"}

# Pre-compile the fresh validator wrapper once so lifecycle deadlines measure
# the workflow, not a cold compiler.
fresh.compile_fresh_validator()


@contextlib.contextmanager
def approved_hashes():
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
    except Exception as exc:  # noqa: BLE001 - the control reports failure
        import traceback
        RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}",
                         "traceback": traceback.format_exc()}


def seal(directory, identity, role=fresh.FRESH_MANIFEST_ROLE):
    return adapter.extraction_manifest(directory, identity, role=role)


def bind(directory, identity, digest=None):
    # E3B1BR2: every bounded synthetic control binds under the explicit
    # fixture-control authority; fresh PRODUCTION bindings require attempt
    # provenance (qualified in test_e3b1br2_connection.py).
    return fresh.bind_fresh_evidence(directory, identity,
                                     extraction_manifest_sha256=digest
                                     or seal(directory, identity),
                                     fixture_authority=fresh.FIXTURE_AUTHORITY)


IDENTITY = {"campaign_id": "e3b1br1", "arm_id": "cpu-on", "attempt_id": "a1",
            "request_id": 1}
METAL_IDENTITY = {"campaign_id": "e3b1br1", "arm_id": "metal-on", "attempt_id": "a2",
                  "request_id": 1}


# ---------------------------------------------------------------------------
# §4 fresh extraction qualification controls
# ---------------------------------------------------------------------------

def cpu_footage_without_gpu_chains():
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        info = fresh.write_bounded_test_fixture(root / "cpu", compute=fresh.CPU_PROFILE,
                                                scenario="cpu-control")
        result = bind(root / "cpu", IDENTITY)
        assert result["bound"] is True, result
        assert result["validator_verdict"] == "INDETERMINATE", result
        assert result["complete"] is False
        assert result["completeness_claim"] == "NOT_ESTABLISHED"
        assert result["observations"]["gpu_command_count"] == 0
        assert result["observations"]["gpu_event_count"] == 0
        assert result["gpu_participation"] == "NOT_ESTABLISHED_BY_FOOTAGE"
        assert result["expectation_authority"]["route_dependent_expectations"] == "UNAVAILABLE"
        assert result["expectation_authority"]["historical_counts"] == "NOT_PRESCRIBED"
        assert result["bounded_counts"]["lost_events"] == 0
        assert 0 < result["bounded_counts"]["admitted_events"] <= fresh.MAX_EVENTS
    return {"cpu_footage_bound_without_gpu_chains": True,
            "classification": "INDETERMINATE", "complete": False}


def metal_footage_different_command_counts():
    observed = {}
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        for count in (1, 3):
            fresh.write_bounded_test_fixture(root / f"metal{count}",
                                             compute=fresh.METAL_PROFILE,
                                             gpu_command_count=count,
                                             scenario=f"metal-{count}")
            result = bind(root / f"metal{count}", METAL_IDENTITY)
            assert result["bound"] is True, (count, result)
            assert result["observations"]["gpu_command_count"] == count
            observed[f"commands_{count}"] = result["validator_verdict"]
        # Capacity bounds remain enforced (source-cited, not historical).
        fresh.write_bounded_test_fixture(root / "cap", compute=fresh.METAL_PROFILE,
                                         gpu_command_count=0,
                                         corrupt="command_cap_exceeded",
                                         scenario="cap")
        result = bind(root / "cap", METAL_IDENTITY)
        assert result["bound"] is False and "capacity bound" in result["reason"], result
        fresh.write_bounded_test_fixture(root / "fwd", compute=fresh.METAL_PROFILE,
                                         gpu_command_count=0,
                                         corrupt="forward_cap_exceeded",
                                         scenario="fwd")
        result = bind(root / "fwd", METAL_IDENTITY)
        assert result["bound"] is False and "two-forward" in result["reason"], result
        # GPU footage under the CPU profile is a source-gating violation.
        fresh.write_bounded_test_fixture(root / "gpuincpu", compute=fresh.CPU_PROFILE,
                                         corrupt="gpu_in_cpu", scenario="gpuincpu")
        result = bind(root / "gpuincpu", IDENTITY)
        assert result["bound"] is False and "cpu-profile" in result["reason"], result
    observed["capacity_and_profile_bounds_enforced"] = True
    return observed


def missing_malformed_substituted():
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        fresh.write_bounded_test_fixture(root / "base", compute=fresh.CPU_PROFILE,
                                         scenario="base")
        digest = seal(root / "base", IDENTITY)
        # Missing artifact.
        (root / "base" / "stats.bin").unlink()
        result = fresh.bind_fresh_evidence(root / "base", IDENTITY,
                                           extraction_manifest_sha256=digest,
                                           fixture_authority=fresh.FIXTURE_AUTHORITY)
        assert result["bound"] is False and "missing" in result["reason"], result
        # Malformed record.
        shutil.rmtree(root / "base")
        fresh.write_bounded_test_fixture(root / "base", compute=fresh.CPU_PROFILE,
                                         corrupt="event_size_break", scenario="bad")
        result = bind(root / "base", IDENTITY)
        assert result["bound"] is False and "record size" in result["reason"], result
        # Substituted bytes after sealing.
        shutil.rmtree(root / "base")
        fresh.write_bounded_test_fixture(root / "base", compute=fresh.CPU_PROFILE,
                                         scenario="sub")
        digest = seal(root / "base", IDENTITY)
        events = bytearray((root / "base" / "events.bin").read_bytes())
        events[100] ^= 0xFF
        (root / "base" / "events.bin").write_bytes(bytes(events))
        result = fresh.bind_fresh_evidence(root / "base", IDENTITY,
                                           extraction_manifest_sha256=digest,
                                           fixture_authority=fresh.FIXTURE_AUTHORITY)
        assert result["bound"] is False and "checksum" in result["reason"], result
        # Role separation: a fresh manifest cannot ride the historical path
        # and a replay manifest cannot ride the fresh path.
        shutil.rmtree(root / "base")
        fresh.write_bounded_test_fixture(root / "base", compute=fresh.CPU_PROFILE,
                                         scenario="roles")
        fresh_digest = seal(root / "base", IDENTITY)
        historical = adapter.bind_observer_evidence(
            {"directory": root / "base"},
            {"expected_identity": IDENTITY, "extraction_manifest_sha256": fresh_digest})
        assert historical["bound"] is False, historical
        replay_digest = adapter.extraction_manifest(
            root / "base", IDENTITY, role="FIXTURE_REPLAY")
        fresh_result = fresh.bind_fresh_evidence(
            root / "base", IDENTITY, extraction_manifest_sha256=replay_digest,
            fixture_authority=fresh.FIXTURE_AUTHORITY)
        assert fresh_result["bound"] is False and "role" in fresh_result["reason"], fresh_result
    return {"missing_malformed_substituted_refused": True,
            "role_separation_preserved": True}


def incomplete_settlement_and_loss():
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        for corrupt in ("stats_loss", "stats_unsettled", "stats_drop"):
            fresh.write_bounded_test_fixture(root / corrupt, compute=fresh.CPU_PROFILE,
                                             corrupt=corrupt, scenario=corrupt)
            result = bind(root / corrupt, IDENTITY)
            assert result["bound"] is False, (corrupt, result)
            assert ("settlement" in result["reason"] or "conservation" in result["reason"]
                    or "reconcile" in result["reason"]), (corrupt, result)
        # Unclean metadata flags are refused too.
        fresh.write_bounded_test_fixture(root / "unclean", compute=fresh.CPU_PROFILE,
                                         scenario="unclean")
        meta = json.loads((root / "unclean" / "metadata.json").read_text())
        meta["discarded_events"] = 1
        (root / "unclean" / "metadata.json").write_text(json.dumps(meta))
        result = bind(root / "unclean", IDENTITY)
        assert result["bound"] is False and "unclean" in result["reason"], result
    return {"incomplete_settlement_refused": True, "admitted_loss_refused": True,
            "unclean_metadata_refused": True}


def allocation_violations():
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        fresh.write_bounded_test_fixture(root / "over", compute=fresh.CPU_PROFILE,
                                         corrupt="allocation_overflow", scenario="over")
        result = bind(root / "over", IDENTITY)
        assert result["bound"] is False and "allocation bound" in result["reason"], result
        # Component aggregate mismatch (re-sealed so the seal itself verifies).
        fresh.write_bounded_test_fixture(root / "sum", compute=fresh.CPU_PROFILE,
                                         scenario="sum")
        meta = json.loads((root / "sum" / "metadata.json").read_text())
        meta["sink_allocation_bytes"] += 1
        (root / "sum" / "metadata.json").write_text(json.dumps(meta))
        result = bind(root / "sum", IDENTITY)
        assert result["bound"] is False and "aggregate" in result["reason"], result
    return {"ceiling_violation_refused": True, "component_mismatch_refused": True}


def wrong_identity():
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        fresh.write_bounded_test_fixture(root / "base", compute=fresh.CPU_PROFILE,
                                         scenario="base")
        digest = seal(root / "base", IDENTITY)
        for key, value in (("campaign_id", "other"), ("arm_id", "cpu-off"),
                           ("attempt_id", "two"), ("request_id", 2)):
            result = fresh.bind_fresh_evidence(
                root / "base", {**IDENTITY, key: value},
                extraction_manifest_sha256=digest,
                fixture_authority=fresh.FIXTURE_AUTHORITY)
            assert result["bound"] is False, (key, result)
        # Observer-OFF arms must not bind recorder evidence at all.
        off = {"campaign_id": "e3b1br1", "arm_id": "metal-off", "attempt_id": "a3",
               "request_id": 1}
        result = bind(root / "base", off)
        assert result["bound"] is False and "OFF" in result["reason"], result
        # Run/request identity breaks inside the artifacts.
        for corrupt in ("run_id_break", "metadata_request_break"):
            shutil.rmtree(root / "base")
            fresh.write_bounded_test_fixture(root / "base", compute=fresh.CPU_PROFILE,
                                             corrupt=corrupt, scenario=corrupt)
            result = bind(root / "base", IDENTITY)
            assert result["bound"] is False, (corrupt, result)
        # Producer identity must remain the single accepted producer.
        shutil.rmtree(root / "base")
        fresh.write_bounded_test_fixture(root / "base", compute=fresh.CPU_PROFILE,
                                         corrupt="producer_break", scenario="producer")
        result = bind(root / "base", IDENTITY)
        assert result["bound"] is False and "producer" in result["reason"], result
    return {"identity_mismatches_refused": True, "off_arm_refused": True,
            "single_producer_enforced": True}


def route_dependent_expectations_unavailable():
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        fresh.write_bounded_test_fixture(root / "metal", compute=fresh.METAL_PROFILE,
                                         gpu_command_count=2, scenario="route")
        result = bind(root / "metal", METAL_IDENTITY)
        assert result["bound"] is True, result
        authority = result["expectation_authority"]
        assert authority["route_dependent_expectations"] == "UNAVAILABLE"
        assert authority["task_identities"] == "UNAVAILABLE"
        assert authority["runtime_observed_facts"] == "recorded; never prescribed as expectations"
        assert result["gpu_participation"] == "NOT_ESTABLISHED_BY_FOOTAGE"
        assert result["completeness_claim"] == "NOT_ESTABLISHED"
        # No prescribed-count field exists anywhere in the binding result.
        serialized = json.dumps(result, sort_keys=True)
        for forbidden in ("expected_event_count", "expected_gpu_command_count",
                          "expected_route", "expected_task_id"):
            assert forbidden not in serialized
        # Observations report what happened, not what was planned.
        assert result["observations"]["gpu_command_count"] == 2
    return {"route_expectations_unavailable": True,
            "no_manufactured_counts": True,
            "participation_not_claimed_from_footage": True}


def accepted_17_event_fixture():
    with tempfile.TemporaryDirectory() as td:
        dst = Path(td) / "extracted"
        shutil.copytree(FIXTURE_17, dst)
        result = bind(dst, METAL_IDENTITY)
        assert result["bound"] is True, result
        # Honest fresh classification: the historical COMPLETE_FOR_PROFILE
        # plan is NOT inherited; coverage stays unqualified without an
        # independently declared expectation set.
        assert result["validator_verdict"] == "INDETERMINATE", result
        assert result["complete"] is False
        assert result["observations"]["event_count"] == 17
        assert result["observations"]["gpu_command_count"] == 1
        assert "CONSERVATION_BALANCED" in result["findings"]
        assert "RECONCILIATION_BALANCED" in result["findings"]
    return {"accepted_fixture_qualified": True,
            "historical_completeness_not_inherited": True,
            "classification": "INDETERMINATE"}


# ---------------------------------------------------------------------------
# §5 supervised-lifecycle stand-in controls
# ---------------------------------------------------------------------------

@contextlib.contextmanager
def campaign(root, scenario, arm_id):
    root = Path(root)
    root.mkdir(parents=True, exist_ok=True)
    command = freshint.write_fresh_workflow_standin(root, scenario, arm_id)
    key, engine = root / "key", root / "engine"
    for path in (key, engine, root / "m.gguf", root / "tokenizer.json"):
        path.write_text("fixture")
    engine.chmod(0o755)
    revision = camp.actual_implementation_revision()
    ledger = root / "ledger.json"
    camp.provision_campaign(ledger_path=ledger, lock_path=root / "lock",
                            campaign_id="e3b1br1-lifecycle", key_path=key,
                            implementation_revision=revision,
                            synthetic_child_path=command[0],
                            synthetic_child_command=command,
                            engine_executable_path=engine)

    def run(**kwargs):
        params = dict(authorization_path=root / "ledger.authorization.json",
                      key_path=key, arm_id=arm_id, command=command,
                      campaign_id="e3b1br1-lifecycle", implementation_revision=revision,
                      engine_executable=engine, model_gguf=root / "m.gguf",
                      tokenizer=root / "tokenizer.json",
                      observation_session=freshint.fresh_observation_session,
                      observation_root=root / "observation",
                      resource_probe=lambda: dict(HEALTHY),
                      runtime_probe=lambda: dict(HEALTHY),
                      deadline_seconds=10, graceful_seconds=1, forced_cleanup_seconds=1)
        params.update(kwargs)
        return camp.execute_synthetic_arm(**params)

    with approved_hashes():
        yield run, ledger


def supervised_lifecycle_standin():
    observed = {}
    with tempfile.TemporaryDirectory() as td, approved_hashes():
        base = Path(td)
        # Success: CPU-ON arm with bounded fresh extraction.
        with campaign(base / "cpu", "normal", "cpu-on") as (run, ledger):
            result = run()
            assert result["status"] == "COMPLETED", result
            observed["cpu_on"] = {"status": result["status"],
                                  "publication_allowed": result["publication"]["allowed"]}
            assert result["publication"]["allowed"] is True, result
            data = json.loads(ledger.read_text())
            attempt = data["attempts"][-1]
            recorder = attempt["evidence"]["observation"]["recorder"]
            assert recorder["bound"] is True, recorder
            bounded = recorder["bounded_counts"]
            assert bounded["lost_events"] == 0
            observed["cpu_on"]["admitted_events"] = bounded["admitted_events"]
            observed["cpu_on"]["gpu_command_count"] = \
                recorder["observations"]["gpu_command_count"]
        # Metal-ON arm with three valid command chains (observed, not prescribed).
        with campaign(base / "metal", "metal_multi", "metal-on") as (run, ledger):
            result = run()
            assert result["status"] == "COMPLETED", result
            assert result["publication"]["allowed"] is True, result
            data = json.loads(ledger.read_text())
            recorder = data["attempts"][-1]["evidence"]["observation"]["recorder"]
            assert recorder["observations"]["gpu_command_count"] == 3, recorder
            observed["metal_multi"] = {"status": result["status"],
                                       "observed_gpu_commands": 3}
        # Failure: observer ON without extraction artifacts -> persistent stop.
        with campaign(base / "noext", "no_extraction", "cpu-on") as (run, ledger):
            first = run()
            assert first["status"] == "FAILED", first
            assert first["publication"]["allowed"] is False
            second = run(arm_id="metal-on")
            assert second["status"] == "BLOCKED" and second["process_created"] is False, second
            data = json.loads(ledger.read_text())
            assert data.get("campaign_stop") and len(data["attempts"]) == 1
            observed["no_extraction"] = {"first": first["status"], "second": second["status"],
                                         "stop_persisted": True,
                                         "second_created": second["process_created"]}
        # Failure: profile-violating GPU events in CPU footage.
        with campaign(base / "gpucpu", "gpu_in_cpu", "cpu-on") as (run, ledger):
            result = run()
            assert result["status"] == "FAILED" and result["publication"]["allowed"] is False
            observed["gpu_in_cpu"] = {"status": result["status"]}
        # Failure: nonzero exit consumes no binding and stops the campaign.
        with campaign(base / "exit7", "nonzero_exit", "cpu-on") as (run, ledger):
            result = run()
            assert result["status"] == "FAILED", result
            observed["nonzero_exit"] = {"status": result["status"]}
    return observed


def production_entry_standin():
    observed = {}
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

    def fixture(root):
        state = root / "state"
        state.mkdir()
        exe, backend = root / "engine", root / "backend.o"
        model, tok = root / "m.gguf", root / "tokenizer.json"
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
        return context, key

    with patch.object(camp, "sha256_file", hashes):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            context, key = fixture(root)
            # Authority bound to the BASE digest (without the fresh interface)
            # must be refused: the completed connection requires the fresh
            # extraction toolchain in the bound digest.
            base_binding = adapter.production_boundary_bindings(**context)
            assert base_binding["ok"], base_binding
            record = {"schema": adapter.PRODUCTION_AUTH_SCHEMA, "authority": "PRODUCTION",
                      "launch_authorized": True, "campaign_id": "future", "arm": "cpu-on",
                      "implementation_revision": camp.actual_implementation_revision(),
                      "engine_sha256": camp.APPROVED_EXECUTABLE_SHA256,
                      "model_sha256": camp.APPROVED_MODEL_SHA256,
                      "tokenizer_sha256": camp.APPROVED_TOKENIZER_SHA256,
                      "model_launch_budget_remaining": 4,
                      "launch_binding_sha256": base_binding["sha256"]}
            record["signature"] = adapter.sign_production_authorization(record, key.read_bytes())
            auth = root / "auth-base.json"
            auth.write_text(json.dumps(record))
            result = freshint.fresh_production_entry(context=context, authorization_path=auth,
                                                     key_path=key)
            assert result["authority_verified"] is False, result
            assert result["may_launch"] is False and result["process_created"] is False
            observed["base_digest_authority_refused"] = result["authority_reason"]
            # Authority bound to the EXTENDED digest verifies, yet still
            # cannot launch.
            extended = result["binding"]
            record2 = {k: v for k, v in record.items() if k != "signature"}
            record2["launch_binding_sha256"] = extended["sha256"]
            record2["signature"] = adapter.sign_production_authorization(record2, key.read_bytes())
            auth2 = root / "auth-extended.json"
            auth2.write_text(json.dumps(record2))
            result2 = freshint.fresh_production_entry(context=context, authorization_path=auth2,
                                                      key_path=key)
            assert result2["authority_verified"] is True, result2
            assert result2["may_launch"] is False and result2["process_created"] is False
            assert result2["actual_colibri_model_launches"] == 0
            assert "fresh_extraction" in result2["binding"]["bindings"]
            observed["extended_digest_verified_but_no_launch"] = True
            # Backend substitution invalidates the bound digest: the
            # authorization no longer matches the actual boundary.
            backend = Path(context["backend_object"])
            backend.write_text("substituted backend")
            result3 = freshint.fresh_production_entry(context=context, authorization_path=auth2,
                                                      key_path=key)
            assert result3["authority_verified"] is False, result3
            assert result3["may_launch"] is False and result3["process_created"] is False
            backend.write_text("fixture")
            (Path(context["runtime_state"]) / "persistent_state").write_text("not fresh")
            result4 = freshint.fresh_production_entry(context=context, authorization_path=auth2,
                                                      key_path=key)
            assert result4["binding"]["ok"] is False
            observed["substitution_and_nonfresh_refused"] = True
    # The prepared debugger-bound plan is preparation only: never executed.
    with tempfile.TemporaryDirectory() as td:
        plan = freshint.fresh_supervised_plan(
            arm_id="metal-on", observation_root=Path(td) / "observation",
            engine_path=adapter.ENGINE)
        assert plan["executed"] is False
        assert freshint.RELEASE_SYMBOL in plan["command_file_content"]
        assert "m5b_lldb.py" in plan["command_file_content"]
        assert "extracted/" in plan["extraction_output"]
        assert plan["environment_keys"]  # keys only; no raw values published
        observed["prepared_plan_never_executed"] = True
    return observed


def historical_replay_obligations_preserved():
    """The accepted historical reader still enforces its own obligations."""
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        for name in adapter.EXTRACTION_FILES:
            shutil.copyfile(adapter.REPLAY_SOURCE / name, root / name)
        identity = {"campaign_id": "hist", "arm_id": "metal-on", "attempt_id": "h1",
                    "request_id": 1}
        digest = adapter.extraction_manifest(root, identity, role="FIXTURE_REPLAY")
        result = adapter.bind_observer_evidence({"directory": root},
                                                {"expected_identity": identity,
                                                 "extraction_manifest_sha256": digest})
        assert result["bound"] is True, result
        assert result["validator_verdict"] == "INDETERMINATE", result
        assert result["bounded_counts"]["admitted_events"] == 889
        # The historical path still refuses a fresh manifest (role separation).
        fresh_manifest = adapter.extraction_manifest(root, identity,
                                                     role=fresh.FRESH_MANIFEST_ROLE)
        refused = adapter.bind_observer_evidence(
            {"directory": root},
            {"expected_identity": identity, "extraction_manifest_sha256": fresh_manifest})
        assert refused["bound"] is False, refused
    return {"historical_889_profile_unchanged": True,
            "fresh_manifest_rejected_by_historical_path": True}


for name, fn in (
        ("cpu_footage_without_gpu_chains", cpu_footage_without_gpu_chains),
        ("metal_footage_different_command_counts", metal_footage_different_command_counts),
        ("missing_malformed_substituted", missing_malformed_substituted),
        ("incomplete_settlement_and_loss", incomplete_settlement_and_loss),
        ("allocation_violations", allocation_violations),
        ("wrong_identity", wrong_identity),
        ("route_dependent_expectations_unavailable", route_dependent_expectations_unavailable),
        ("accepted_17_event_fixture", accepted_17_event_fixture),
        ("supervised_lifecycle_standin", supervised_lifecycle_standin),
        ("production_entry_standin", production_entry_standin),
        ("historical_replay_obligations_preserved", historical_replay_obligations_preserved)):
    check(name, fn)

verdict = {"schema": "c30e.e3b1br1.fresh-controls/1", "controls": RESULTS,
           "count": len(RESULTS),
           "passed": sum(1 for r in RESULTS.values() if r["passed"]),
           "ok": all(r["passed"] for r in RESULTS.values()),
           "actual_colibri_model_launches": 0}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)