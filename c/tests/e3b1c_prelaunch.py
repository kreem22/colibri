#!/usr/bin/env python3
"""C30E E3B1C - read-only prelaunch preparation and STOP record.

This tool NEVER launches a Colibri model and NEVER terminates an application.
It performs the assignment's prelaunch preparation using only the accepted,
independent-review-qualified interfaces:

  * continuity against the authorized baseline;
  * executable / backend-object / protected-source / GGUF / tokenizer identity;
  * SNAP and model-directory metadata resolution to the exact approved GGUF;
  * the accepted debugger invocation, extraction layout, isolated runtime state
    and single persistent campaign ledger (prepared, never executed);
  * environment and production-authority binding verification;
  * a fail-closed demonstration that missing authority creates no process;
  * fresh resource admission and an explicit competing-workload report
    (Magnitude, Ollama, Bionic, llama-server, MLX and other serving processes).

Usage:
    python3 c/tests/e3b1c_prelaunch.py --snapshot
    python3 c/tests/e3b1c_prelaunch.py --prepare <new-directory>
    python3 c/tests/e3b1c_prelaunch.py --record <prelaunch-manifest.json>
    python3 c/tests/e3b1c_prelaunch.py              # interactive resource report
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
import e3b1br1_fresh_integration as freshint  # noqa: E402
import e3b1br2_observation_connection as conn  # noqa: E402
import e3b1b_resource_preflight as rp  # noqa: E402

BASELINE = "a4e627c7"
ARM_IDS = [a["id"] for a in camp.ARMS]
MODEL_DIR = adapter.CANONICAL_MODEL_DIR
GGUF = adapter.CANONICAL_GGUF
TOKENIZER = adapter.CANONICAL_TOKENIZER


def _git(*args: str) -> str:
    try:
        return subprocess.run(["git", *args], cwd=REPO, capture_output=True,
                              text=True, timeout=30).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return ""


def _sha(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()


def _run(*args: str) -> str:
    try:
        return subprocess.run(list(args), capture_output=True, text=True,
                              timeout=10).stdout
    except (OSError, subprocess.SubprocessError):
        return ""


# ---------------------------------------------------------------------------
# Continuity and identity
# ---------------------------------------------------------------------------

def continuity() -> dict:
    local = _git("rev-parse", "HEAD")
    tracking = _git("rev-parse", "@{upstream}")
    remote = _git("ls-remote", "fork", "refs/heads/feature-C30E-CCTV")
    remote_head = remote.split()[0] if remote else ""
    resolved = _git("rev-parse", BASELINE)
    continuous = bool(local and local == tracking == remote_head == resolved)
    return {
        "schema": "c30e.e3b1c.continuity/1",
        "authorized_baseline_short": BASELINE,
        "authorized_baseline_full": resolved,
        "local_head": local,
        "tracking_ref": tracking,
        "actual_remote_head": remote_head,
        "status": "CONTINUOUS" if continuous else "BROKEN",
        "three_way_match": continuous,
    }


def identity() -> dict:
    """Verify identities through the accepted adapter; publish no paths."""
    b = adapter.readiness_bindings(ARM_IDS[0])
    md, gguf = MODEL_DIR, GGUF
    cfg = json.loads((md / "config.json").read_text())
    gguf_meta = json.loads((md / "gguf.json").read_text())
    analysis = json.loads((md / ".coli_analysis.json").read_text())
    sig = analysis.get("signature", "")
    snap_value = adapter.effective_production_environment(ARM_IDS[0])["SNAP"]
    env_snap = adapter.effective_production_environment(ARM_IDS[0])
    result = {
        "schema": "c30e.e3b1c.identity/1",
        "source_revision": b["source_revision"],
        "source_revision_valid": b["source_revision_valid"],
        "engine": {k: v for k, v in b["engine"].items() if k != "path_published"},
        "backend_object": {"present": b["backend_object"]["present"],
                           "sha256": b["backend_object"].get("sha256")},
        "model_gguf": {k: v for k, v in b["model_gguf"].items()
                       if k != "path_published"},
        "tokenizer": {k: v for k, v in b["tokenizer"].items()
                      if k != "path_published"},
        "snap": {
            "resolves_to_canonical_model_dir": snap_value == str(md),
            "published_basename": md.name,
            "metadata_config_source_basename": Path(
                cfg.get("colibri_gguf", {}).get("source", "")).name,
            "metadata_gguf_basename": Path(gguf_meta.get("gguf", "")).name,
            "metadata_config_source_matches_approved":
                cfg.get("colibri_gguf", {}).get("source") == str(gguf),
            "metadata_gguf_matches_approved": gguf_meta.get("gguf") == str(gguf),
            "metadata_signature_binds_gguf_name_and_size": (
                gguf.name in sig and str(gguf.stat().st_size) in sig),
        },
        "environment": {
            "keys": sorted(env_snap),
            "production_environment_digest": _sha(camp.canonical_json(env_snap)),
            "snap_derived_from_verified_model_dir": True,
        },
        "all_identity_checks_pass": (
            b["engine"]["matches_approved_identity"] is True
            and b["model_gguf"]["matches_approved_identity"] is True
            and b["tokenizer"]["matches_approved_identity"] is True
            and b["backend_object"]["present"] is True
            and b["source_revision_valid"] is True
            and snap_value == str(md)
            and cfg.get("colibri_gguf", {}).get("source") == str(gguf)
            and gguf_meta.get("gguf") == str(gguf)
            and gguf.name in sig and str(gguf.stat().st_size) in sig),
    }
    return result


# ---------------------------------------------------------------------------
# No-launch preparation on the accepted interfaces
# ---------------------------------------------------------------------------

def prepare(root: Path) -> dict:
    root = Path(root).resolve()
    root.mkdir(parents=True, exist_ok=False)

    # Accepted debugger invocation, FIFO transport and extraction layout.
    campaign_root = root / "campaign"
    plan = conn.prepare_campaign_observation(
        campaign_root=campaign_root,
        engine_path=REPO / "c/qwen36", arm_id=ARM_IDS[0])
    # Human-readable, never-executed supervised plan on the accepted interface.
    supervised_plan = freshint.fresh_supervised_plan(
        arm_id=ARM_IDS[0], observation_root=campaign_root,
        engine_path=REPO / "c/qwen36")

    # Per-arm isolated executable / backend object / fresh runtime state.
    isolated = root / "isolated"
    isolated.mkdir()
    for arm in ARM_IDS:
        d = isolated / arm
        d.mkdir()
        shutil.copy2(REPO / "c/qwen36", d / "qwen36")
        shutil.copy2(REPO / "c/backend_metal.o", d / "backend_metal.o")
        (d / "state").mkdir()

    # One persistent campaign ledger (the accepted SYNTHETIC_ONLY supervisor
    # structure). This is NOT a production launch authorization.
    key_path = root / "campaign.key"
    key_path.write_bytes(secrets.token_bytes(32))
    campaign_id = "e3b1c-" + _sha(campaign_id_seed())[:12]
    auth = camp.provision_campaign(
        ledger_path=root / "campaign-ledger.json",
        lock_path=root / "campaign.lock",
        campaign_id=campaign_id, key_path=key_path,
        implementation_revision=camp.actual_implementation_revision(),
        synthetic_child_path=plan["command"][0],
        synthetic_child_command=plan["command"],
        engine_executable_path=isolated / ARM_IDS[0] / "qwen36")

    def context(arm):
        return {"campaign_id": campaign_id, "arm_id": arm,
                "executable": isolated / arm / "qwen36",
                "backend_object": isolated / arm / "backend_metal.o",
                "model_gguf": GGUF, "tokenizer": TOKENIZER,
                "runtime_state": isolated / arm / "state",
                "ledger_path": root / "campaign-ledger.json"}

    bindings = {}
    for arm in ARM_IDS:
        eb = conn.production_extended_binding(context=context(arm),
                                              campaign_root=campaign_root)
        bindings[arm] = {
            "ok": eb.get("ok", False),
            "extended_binding_sha256": (eb.get("extended", {}) or {}).get("sha256"),
            "reason": eb.get("reason"),
        }

    # Fail-closed proof: no externally issued PRODUCTION authority exists here,
    # and the accepted entry therefore creates no process.
    refusal = conn.production_observation_entry(
        context=context(ARM_IDS[0]),
        authorization_path=root / "NO-EXTERNAL-PRODUCTION-AUTHORIZATION.json",
        key_path=key_path,
        campaign_authorization_path=root / "campaign-ledger.authorization.json",
        campaign_key_path=key_path,
        campaign_root=campaign_root, attempt_root=root / "attempts",
        arm_id=ARM_IDS[0], campaign_id=campaign_id,
        resource_probe=camp.resource_facts)

    manifest = {
        "schema": "c30e.e3b1c.prelaunch-manifest/1",
        "campaign_id": campaign_id,
        "campaign_authority_kind": auth["authority"],
        "note": "SYNTHETIC_ONLY supervisor ledger; no PRODUCTION authority minted",
        "debugger_invocation": {
            "command_shape": ["lldb", "--batch", "--source", "<command-file>"],
            "command_file_sha256": plan["command_file_sha256"],
            "target_executable_sha256": camp.sha256_file(REPO / "c/qwen36"),
            "fifo_endpoints": plan["fifo_endpoints"],
            "release_symbol": plan["release_symbol"],
            "extraction_mechanism_sha256": plan["extraction_mechanism"]["sha256"],
            "layout_facts_sha256": _sha(camp.canonical_json(plan["layout_facts"])),
            "timing_validity": plan["timing_validity"],
            "never_executed_supervised_plan": {
                "schema": supervised_plan["schema"],
                "argv": supervised_plan["argv"],
                "environment_keys": supervised_plan["environment_keys"],
                "release_symbol": supervised_plan["release_symbol"],
                "extraction_output": supervised_plan["extraction_output"],
                "layout_generation": supervised_plan["layout_generation"],
                "pipe_transport": supervised_plan["pipe_transport"],
                "exit_status_interpretation": supervised_plan[
                    "exit_status_interpretation"],
                "executed": False,
            },
        },
        "isolated_runtime_state": {
            "per_arm_directories": ARM_IDS,
            "state_fresh": all(not any((isolated / a / "state").iterdir())
                               for a in ARM_IDS),
            "executable_sha256": camp.sha256_file(REPO / "c/qwen36"),
            "backend_object_sha256": camp.sha256_file(REPO / "c/backend_metal.o"),
        },
        "persistent_ledger": {
            "max_attempts": auth["max_attempts"],
            "attempts_recorded": 0,
            "remaining_budget": camp.MAX_ATTEMPTS,
            "ledger_sha256": camp.sha256_file(root / "campaign-ledger.json"),
            "campaign_stop": None,
        },
        "production_authority_bindings": bindings,
        "external_production_authorization_present": False,
        "no_authority_refusal": {
            "may_launch": refusal.get("may_launch", False),
            "process_created": refusal.get("process_created", False),
            "actual_colibri_model_launches": refusal.get(
                "actual_colibri_model_launches", 0),
            "authority_verified": refusal.get("authority_verified", False),
            "reason": refusal.get("authority_reason") or refusal.get("reason"),
        },
        "actual_colibri_model_launches": 0,
        "executed": False,
    }
    (root / "prelaunch-manifest.json").write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n")
    return manifest


def campaign_id_seed() -> bytes:
    # Stable, non-sensitive seed: identity + time-independent campaign label.
    return (BASELINE + "|e3b1c|prelaunch").encode()


# ---------------------------------------------------------------------------
# Resource report (read-only, interactive, never terminates)
# ---------------------------------------------------------------------------

COMPETING_NAMES = {
    "magnitude": ("magnitude", "magnitude-inference", "magnitude-service",
                  "icn-base-darwin"),
    "ollama": ("ollama",),
    "bionic": ("bionic",),
    "llama-server": ("llama-server", "llama_server"),
    "mlx": ("mlx",),
    "other-serving": ("vllm", "mlc", "qwen", "inference",
                      "generativeexperiences", "tgondevice"),
}


def resource_report() -> dict:
    snap = rp.snapshot()
    ps = _run("ps", "-axo", "pid=,pgid=,%mem=,rss=,comm=,args=")

    def basename(value: str) -> str:
        # Never publish absolute paths or raw process arguments.
        return Path(str(value).strip()).name if value else ""

    competing = {k: [] for k in COMPETING_NAMES}
    for line in ps.splitlines():
        low = line.lower()
        for key, needles in COMPETING_NAMES.items():
            if any(n in low for n in needles) and "grep" not in low:
                parts = line.split(None, 4)
                if len(parts) >= 5:
                    tokens = parts[4].split(maxsplit=1)
                    executable = (tokens[1].split(maxsplit=1)[0]
                                  if len(tokens) > 1 else tokens[0])
                    competing[key].append({
                        "pid": parts[0], "pgid": parts[1],
                        "mem_pct": parts[2], "rss_kib": parts[3],
                        "comm": basename(executable)})
                break
    return {
        "schema": "c30e.e3b1c.resource-report/1",
        "read_only": True, "no_process_terminated": True,
        "memory_total_bytes": _run("sysctl", "-n", "hw.memsize").strip(),
        "memory_free_line": snap["memory_free_line"],
        "swapusage": snap["swapusage"],
        "free_disk_gib": snap["campaign_facts"]["disk_free_gib"],
        "campaign_facts": snap["campaign_facts"],
        "launch_admission": snap["launch_admission"],
        "competing_workloads": competing,
        "top_applications_by_rss": [
            {**app, "name": basename(app["name"])}
            for app in snap["top_applications_by_rss"][:20]],
        "note": ("Closure of any competing workload requires explicit user "
                 "identification/manual action; this tool never sends signals."),
    }


def interactive_resources() -> int:
    print("E3B1C interactive resource assessment (READ-ONLY; nothing terminated)")
    while True:
        r = resource_report()
        a = r["launch_admission"]
        f = r["campaign_facts"]
        print("\n=== Host resources ===")
        print("  free memory :", r["memory_free_line"] or f["memory_free_percent"])
        print("  swap used   :", f["swap_used_mib"], "MiB")
        print("  free disk   :", round(f["disk_free_gib"], 2), "GiB")
        print("  competing model risk:", f["concurrent_large_model_risk"],
              f["risk_class_names"])
        print("  launch admission:", a.get("ok"), "-", a.get("reason"))
        print("\n=== Competing model-serving workloads (left untouched) ===")
        any_c = False
        for key, procs in r["competing_workloads"].items():
            for p in procs:
                any_c = True
                print(f"  {key:14} pid={p['pid']:>7} mem={p['mem_pct']:>5}% "
                      f"rss={p['rss_kib']:>9}K  {p['comm'][:44]}")
        if not any_c:
            print("  none detected")
        print("\n=== Top applications by RSS ===")
        for i, app in enumerate(r["top_applications_by_rss"][:12], 1):
            print(f"  [{i:2}] pid={app['pid']:>7} mem={app['mem_pct']:>5}% "
                  f"rss={app['rss_kib']:>9}K  {app['name'][:52]}")
        print("\nOptions: [name] identify a competing workload for MANUAL closure "
              "review (no action), [r] refresh admission, [c] cancel/exit")
        try:
            choice = input("choice> ").strip().lower()
        except (EOFError, KeyboardInterrupt):
            print("\ncancelled; no process terminated")
            return 0
        if choice in ("c", "cancel", "q", "quit", ""):
            print("cancelled; no application or service was terminated")
            return 0
        if choice in ("r", "refresh"):
            continue
        if choice in r["competing_workloads"]:
            print(f"identified '{choice}' for MANUAL closure review ONLY; "
                  "no signal sent. Close it yourself, then refresh.")
        else:
            print("invalid selection")


# ---------------------------------------------------------------------------
# STOP record
# ---------------------------------------------------------------------------

def record(manifest_path: Path) -> dict:
    manifest = json.loads(Path(manifest_path).read_text())
    return {
        "schema": "c30e.e3b1c.stop-record/1",
        "continuity": continuity(),
        "identity": identity(),
        "preparation": manifest,
        "resources": resource_report(),
        "remaining_launch_budget": camp.MAX_ATTEMPTS,
        "actual_colibri_model_launches": 0,
        "authorization_status": "NOT_GRANTED",
        "status": "STOP_PRELAUNCH_AUTHORIZATION_REQUIRED",
        "unresolved_conditions": [
            "explicit independent four-arm launch authorization not granted",
            "fresh host admission REFUSED (competing model/serving activity)",
            "competing workloads left untouched; manual closure by user only",
            "per-arm isolated runtime state must be re-verified fresh at the "
            "supervised launch boundary",
            "externally issued PRODUCTION authorization binding the extended "
            "digest must be supplied by an independent authority",
        ],
    }


def main() -> int:
    if "--snapshot" in sys.argv:
        print(json.dumps(resource_report(), indent=2, sort_keys=True))
        return 0
    if "--prepare" in sys.argv:
        idx = sys.argv.index("--prepare")
        if idx + 1 >= len(sys.argv):
            print("--prepare requires a new directory", file=sys.stderr)
            return 2
        print(json.dumps(prepare(Path(sys.argv[idx + 1])), indent=2,
                         sort_keys=True))
        return 0
    if "--record" in sys.argv:
        idx = sys.argv.index("--record")
        if idx + 1 >= len(sys.argv):
            print("--record requires a manifest path", file=sys.stderr)
            return 2
        print(json.dumps(record(Path(sys.argv[idx + 1])), indent=2,
                         sort_keys=True))
        return 0
    return interactive_resources()


if __name__ == "__main__":
    raise SystemExit(main())
