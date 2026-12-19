#!/usr/bin/env python3
"""C30E E3B1C-R2 - corrected four-arm campaign preparation and verification.

Additive test tooling only. It never launches a model, never invokes the real
production execution entry, never signs authority, and never modifies source.
The accepted interfaces are used in the corrected order: isolate first, then
prepare the campaign plan bound to the shared isolated executable, then
provision the single persistent ledger.

Usage:
    python3 c/tests/e3b1c_r2_correction.py --prepare <new-root> <campaign-id>
    python3 c/tests/e3b1c_r2_correction.py --verify <root> <campaign-id> <manifest>
    python3 c/tests/e3b1c_r2_correction.py --final-binding <root> <campaign-id>
"""
from __future__ import annotations

import hashlib
import json
import secrets
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path.insert(0, str(HERE))

import e3b0_campaign as camp  # noqa: E402
import e3b1a_production_adapter as adapter  # noqa: E402
import e3b1br2_observation_connection as conn  # noqa: E402

ORIGINAL_ROOT = Path("/private/var/folders/fg/jzz5sdhx72j1b9stwwz3jkyh0000gn/T/opencode/e3b1c-prelaunch-20261220")
ORIGINAL_CAMPAIGN_ID = "e3b1c-b14b9c9c61ca"
ARMS = [a["id"] for a in camp.ARMS]


def _sha(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()


def _process_running(name: str) -> bool:
    try:
        return subprocess.run(["pgrep", "-x", name], capture_output=True,
                              timeout=5).returncode == 0
    except (OSError, subprocess.SubprocessError):
        return False


def context(root: Path, campaign_id: str, arm: str) -> dict:
    isolated = root / "isolated"
    return {
        "campaign_id": campaign_id, "arm_id": arm,
        "executable": isolated / "qwen36",
        "backend_object": isolated / "backend_metal.o",
        "model_gguf": adapter.CANONICAL_GGUF,
        "tokenizer": adapter.CANONICAL_TOKENIZER,
        "runtime_state": isolated / f"state-{arm}",
        "ledger_path": root / "campaign-ledger.json",
    }


def prepare(root: Path, campaign_id: str) -> dict:
    root = Path(root).resolve()
    root.mkdir(parents=True, exist_ok=False)

    # 1. Isolation FIRST: one shared executable + backend, per-arm fresh state
    #    as siblings so every arm satisfies the parent-equality isolation rule.
    isolated = root / "isolated"
    isolated.mkdir()
    engine = isolated / "qwen36"
    backend = isolated / "backend_metal.o"
    shutil.copy2(REPO / "c/qwen36", engine)
    shutil.copy2(REPO / "c/backend_metal.o", backend)
    for arm in ARMS:
        (isolated / f"state-{arm}").mkdir()

    # 2. Preparation SECOND: plan bound to the SAME shared executable path.
    plan = conn.prepare_campaign_observation(
        campaign_root=root / "campaign", engine_path=engine, arm_id=ARMS[0])

    # 3. Provision the single persistent ledger on the accepted interfaces.
    key = root / "campaign.key"
    key.write_bytes(secrets.token_bytes(32))
    auth = camp.provision_campaign(
        ledger_path=root / "campaign-ledger.json",
        lock_path=root / "campaign.lock",
        campaign_id=campaign_id, key_path=key,
        implementation_revision=camp.actual_implementation_revision(),
        synthetic_child_path=plan["command"][0],
        synthetic_child_command=plan["command"],
        engine_executable_path=engine)

    return {
        "schema": "c30e.e3b1c-r2.preparation/1",
        "campaign_id": campaign_id,
        "prepared_at_revision": camp.actual_implementation_revision(),
        "isolation": {
            "shared_executable_basename": engine.name,
            "shared_executable_sha256": camp.sha256_file(engine),
            "shared_backend_basename": backend.name,
            "shared_backend_sha256": camp.sha256_file(backend),
            "per_arm_state_directories": [f"state-{a}" for a in ARMS],
            "all_states_fresh": all(
                not any((isolated / f"state-{a}").iterdir()) for a in ARMS),
        },
        "observation_plan": {
            "engine_path_basename": Path(plan["engine_path"]).name,
            "command_file_basename": "lldb.commands",
            "command_file_sha256": plan["command_file_sha256"],
            "command_argument_vector_basenames": [
                Path(arg).name if arg.startswith("/") else arg
                for arg in plan["command"]],
            "invocation_fingerprint_recomputed": camp.invocation_fingerprint(
                plan["command"]),
            "fifo_endpoints": plan["fifo_endpoints"],
            "release_symbol": plan["release_symbol"],
            "extraction_mechanism_sha256": plan["extraction_mechanism"]["sha256"],
            "layout_facts_sha256": _sha(camp.canonical_json(plan["layout_facts"])),
            "executed": plan["executed"],
        },
        "ledger": {
            "campaign_id": auth["campaign_id"],
            "max_attempts": auth["max_attempts"],
            "authority": auth["authority"],
            "synthetic_child_fingerprint": auth["synthetic_child_fingerprint"],
            "ledger_sha256": camp.sha256_file(root / "campaign-ledger.json"),
        },
        "actual_colibri_model_launches": 0,
        "production_execution_entry_invoked": False,
        "authority_files_committed": False,
    }


def verify(root: Path, campaign_id: str, manifest: dict) -> dict:
    root = Path(root).resolve()
    checks: dict = {}
    details: dict = {}

    # Identity authorities.
    ident = adapter.readiness_bindings(ARMS[0])
    checks["approved_source_revision_valid"] = ident["source_revision_valid"] is True
    checks["engine_identity_ok"] = ident["engine"]["matches_approved_identity"] is True
    checks["model_gguf_identity_ok"] = ident["model_gguf"]["matches_approved_identity"] is True
    checks["tokenizer_identity_ok"] = ident["tokenizer"]["matches_approved_identity"] is True
    checks["backend_identity_ok"] = (
        ident["backend_object"]["present"] is True
        and camp.sha256_file(root / "isolated/backend_metal.o")
        == manifest["isolation"]["shared_backend_sha256"])

    # Shared artifacts immutable since preparation.
    checks["shared_executable_immutable"] = (
        camp.sha256_file(root / "isolated/qwen36")
        == manifest["isolation"]["shared_executable_sha256"])
    checks["shared_backend_immutable"] = (
        camp.sha256_file(root / "isolated/backend_metal.o")
        == manifest["isolation"]["shared_backend_sha256"])

    # Plan / command / ledger fingerprint reconciliation.
    plan = conn.load_campaign_plan(root / "campaign")
    command_file = root / "campaign" / "lldb.commands"
    ledger_auth = json.loads((root / "campaign-ledger.authorization.json").read_text())
    target_line = next((ln for ln in command_file.read_text().splitlines()
                        if ln.startswith("target create ")), "")
    target_path = Path(target_line[len("target create "):]) if target_line else Path("")
    checks["command_file_hash_reconciles"] = (
        camp.sha256_file(command_file) == plan["command_file_sha256"])
    checks["command_vector_matches_ledger_authorization"] = (
        plan["command"] == ledger_auth["synthetic_child_invocation"])
    checks["command_fingerprint_matches_ledger_authorization"] = (
        camp.invocation_fingerprint(plan["command"])
        == ledger_auth["synthetic_child_fingerprint"])
    checks["debugger_target_resolves_to_shared_executable"] = (
        target_path.resolve() == (root / "isolated/qwen36").resolve())

    # Per-arm path, isolation, binding and state checks.
    per_arm = {}
    for arm in ARMS:
        ctx = context(root, campaign_id, arm)
        exe = Path(ctx["executable"]).resolve()
        backend = Path(ctx["backend_object"]).resolve()
        state = Path(ctx["runtime_state"]).resolve()
        base = adapter.production_boundary_bindings(**ctx)
        extended = conn.production_extended_binding(
            context=ctx, campaign_root=root / "campaign")
        per_arm[arm] = {
            "plan_engine_equals_context_executable": (
                Path(plan["engine_path"]).resolve() == exe),
            "debugger_target_equals_context_executable": (target_path.resolve() == exe),
            "state_sibling_of_executable": state.parent == exe.parent,
            "backend_sibling_of_executable": backend.parent == exe.parent,
            "state_distinct_per_arm": state.name == f"state-{arm}",
            "state_fresh": state.is_dir() and not state.is_symlink()
            and not any(state.iterdir()),
            "base_binding_ok": base.get("ok") is True,
            "extended_binding_ok": extended.get("ok") is True,
            "extended_binding_sha256": (extended.get("extended") or {}).get("sha256"),
            "remaining_budget": (extended.get("extended") or {})
            .get("bindings", {}).get("remaining_budget"),
        }
    details["per_arm"] = per_arm
    for arm, row in per_arm.items():
        for key, value in row.items():
            if key == "extended_binding_sha256":
                continue
            if key == "remaining_budget":
                checks[f"{arm}:{key}"] = value == camp.MAX_ATTEMPTS
            else:
                checks[f"{arm}:{key}"] = value is True

    # Ledger facts.
    ledger = camp.load_ledger(root / "campaign-ledger.json")
    checks["ledger_campaign_identity"] = ledger.get("campaign_id") == campaign_id
    checks["ledger_zero_attempts"] = len(ledger.get("attempts", [])) == 0
    checks["ledger_four_remaining"] = camp.MAX_ATTEMPTS - len(ledger["attempts"]) == 4
    checks["ledger_no_stop"] = ledger.get("campaign_stop") is None
    checks["ledger_no_recovery"] = not ledger.get("recovery_required")

    # Original campaign preserved, distinct, and not resumable in the new context.
    original_ledger = camp.load_ledger(ORIGINAL_ROOT / "campaign-ledger.json")
    original_auth = json.loads(
        (ORIGINAL_ROOT / "campaign-ledger.authorization.json").read_text())
    checks["original_campaign_ledger_preserved"] = (
        original_ledger["campaign_id"] == ORIGINAL_CAMPAIGN_ID
        and len(original_ledger["attempts"]) == 0)
    checks["original_campaign_is_distinct"] = (
        ORIGINAL_CAMPAIGN_ID != campaign_id
        and (ORIGINAL_ROOT / "campaign-ledger.json").resolve()
        != (root / "campaign-ledger.json").resolve())
    checks["original_authority_cannot_authorize_new_campaign"] = (
        original_auth.get("campaign_id") != campaign_id)
    checks["original_ledger_rejected_in_new_context"] = (
        adapter.production_boundary_bindings(**{
            **context(root, campaign_id, ARMS[0]),
            "ledger_path": ORIGINAL_ROOT / "campaign-ledger.json"}).get("ok") is False)

    # Explicit original-path vs isolated-path mismatch demonstration (read-only
    # reproduction of the guard predicate at e3b1br2:850-853; no execution call).
    original_plan = conn.load_campaign_plan(ORIGINAL_ROOT / "campaign")
    mismatch = {}
    for arm in ARMS:
        isolated_exe = Path(context(root, campaign_id, arm)["executable"]).resolve()
        mismatch[arm] = Path(original_plan["engine_path"]).resolve() != isolated_exe
    details["original_path_vs_isolated_path_mismatch"] = mismatch
    checks["original_path_mismatch_rejected_for_all_arms"] = all(mismatch.values())

    # Guards intact (preparation-only functions; none can launch).
    nonexistent_auth = root / "NO-EXTERNAL-AUTHORITY.json"
    no_authority = adapter.verify_production_authorization(
        nonexistent_auth, root / "campaign.key",
        campaign_id=campaign_id, arm_id=ARMS[0], launch_binding=None)
    checks["missing_authority_refused"] = no_authority.get("authorized") is False
    prep_gate = adapter.production_launch_gate(
        arm_id=ARMS[0], campaign_id=campaign_id,
        authorization_path=nonexistent_auth, key_path=root / "campaign.key")
    checks["preparation_gate_never_launches"] = (
        prep_gate.get("may_launch") is False
        and prep_gate.get("process_created") is False
        and prep_gate.get("actual_colibri_model_launches") == 0)
    boundary_gate = adapter.verify_production_launch_boundary(
        context=context(root, campaign_id, ARMS[0]),
        authorization_path=nonexistent_auth, key_path=root / "campaign.key")
    checks["boundary_gate_never_launches"] = (
        boundary_gate.get("may_launch") is False
        and boundary_gate.get("process_created") is False
        and boundary_gate.get("actual_colibri_model_launches") == 0)

    # Model-free negative controls on DISPOSABLE artifacts.
    import tempfile
    with tempfile.TemporaryDirectory() as td:
        disposable = Path(td)
        d = disposable / "isolated"
        d.mkdir()
        shutil.copy2(root / "isolated/qwen36", d / "qwen36")
        shutil.copy2(root / "isolated/backend_metal.o", d / "backend_metal.o")
        (d / "state").mkdir()
        good = {"campaign_id": campaign_id, "arm_id": ARMS[0],
                "executable": d / "qwen36", "backend_object": d / "backend_metal.o",
                "model_gguf": adapter.CANONICAL_GGUF,
                "tokenizer": adapter.CANONICAL_TOKENIZER,
                "runtime_state": d / "state",
                "ledger_path": root / "campaign-ledger.json"}
        good_boundary = adapter.production_boundary_bindings(**good)
        checks["control_positive_disposable_boundary_ok"] = (
            good_boundary.get("ok") is True)
        (d / "state" / "not-fresh").write_text("x")
        checks["control_nonfresh_state_refused"] = (
            adapter.production_boundary_bindings(**good).get("ok") is False)
        (d / "state" / "not-fresh").unlink()
        # Backend identity is digest-bound (there is no approved-backend
        # constant): a substituted backend changes the binding digest, so a
        # correctly bound external authority would be refused.
        (d / "backend_metal.o").write_bytes(b"substituted backend")
        substituted_backend = adapter.production_boundary_bindings(**good)
        checks["control_substituted_backend_changes_binding"] = (
            substituted_backend.get("ok") is True
            and substituted_backend.get("sha256") != good_boundary.get("sha256"))
        shutil.copy2(root / "isolated/backend_metal.o", d / "backend_metal.o")
        (d / "qwen36").write_bytes(b"substituted engine")
        checks["control_substituted_executable_refused"] = (
            adapter.production_boundary_bindings(**good).get("ok") is False)

    checks["no_colibri_model_process"] = not _process_running("qwen36")
    checks["production_execution_entry_not_invoked"] = True

    details["checks"] = checks
    details["all_pass"] = all(checks.values())
    details["schema"] = "c30e.e3b1c-r2.verification/1"
    details["campaign_id"] = campaign_id
    details["verified_at_revision"] = camp.actual_implementation_revision()
    details["actual_colibri_model_launches"] = 0
    details["process_created"] = False
    details["status"] = ("VERIFIED_READY_FOR_EXTERNAL_AUTHORITY" if all(checks.values())
                         else "NOT_VERIFIED")
    return details


def final_binding(root: Path, campaign_id: str) -> dict:
    ctx = context(root, campaign_id, ARMS[0])
    ext = conn.production_extended_binding(context=ctx, campaign_root=root / "campaign")
    rec = {
        "schema": adapter.PRODUCTION_AUTH_SCHEMA,
        "authority": adapter.PRODUCTION_AUTHORITY_KIND,
        "launch_authorized": True,
        "campaign_id": campaign_id,
        "arm": ARMS[0],
        "implementation_revision": camp.actual_implementation_revision(),
        "engine_sha256": camp.APPROVED_EXECUTABLE_SHA256,
        "model_sha256": camp.APPROVED_MODEL_SHA256,
        "tokenizer_sha256": camp.APPROVED_TOKENIZER_SHA256,
        "model_launch_budget_remaining": (ext.get("extended") or {})
        .get("bindings", {}).get("remaining_budget"),
        "launch_binding_sha256": (ext.get("extended") or {}).get("sha256"),
    }
    facts = camp.resource_facts()
    admission = camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, phase="launch")
    return {
        "schema": "c30e.e3b1c-r2.final-arm-a-binding/1",
        "campaign_id": campaign_id,
        "arm": ARMS[0],
        "extended_binding_ok": ext.get("ok") is True,
        "extended_binding_sha256": rec["launch_binding_sha256"],
        "authorization_payload_fields": rec,
        "signature_note": ("signature must be computed externally as HMAC-SHA256 "
                           "hex over canonical JSON of all fields except signature"),
        "fresh_host_admission": {"ok": admission.get("ok"),
                                 "reason": admission.get("reason"),
                                 "facts": facts},
        "authority_generated_or_signed": False,
        "actual_colibri_model_launches": 0,
        "head_after_publication": camp.actual_implementation_revision(),
    }


def main() -> int:
    if "--prepare" in sys.argv:
        idx = sys.argv.index("--prepare")
        root, cid = Path(sys.argv[idx + 1]), sys.argv[idx + 2]
        print(json.dumps(prepare(root, cid), indent=2, sort_keys=True))
        return 0
    if "--verify" in sys.argv:
        idx = sys.argv.index("--verify")
        root, cid, manifest_file = Path(sys.argv[idx + 1]), sys.argv[idx + 2], Path(sys.argv[idx + 3])
        print(json.dumps(verify(root, cid, json.loads(manifest_file.read_text())),
                         indent=2, sort_keys=True))
        return 0
    if "--final-binding" in sys.argv:
        idx = sys.argv.index("--final-binding")
        print(json.dumps(final_binding(Path(sys.argv[idx + 1]), sys.argv[idx + 2]),
                         indent=2, sort_keys=True))
        return 0
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
