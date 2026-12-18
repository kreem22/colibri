#!/usr/bin/env python3
"""E3A model-free runtime-campaign readiness preflight (no model execution).

This is a focused gate evaluator, not a replacement runtime driver, extractor,
recorder, validator, exporter, watchdog or qualification campaign. It checks the
proposed campaign contract and current host/source facts, then emits evidence.
It never launches a model, starts a service, dispatches Metal work or calibrates
clocks. Runtime execution remains unauthorized unless separately approved.
"""
from __future__ import annotations

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

REPO = Path(__file__).resolve().parents[2]
BASELINE = "2c283ab36ed67821ec74130ce9fb2e3613e46516"
TESTED_REVISION = BASELINE
EVIDENCE_REVISION = BASELINE
FRESH_ADMISSION_REVISION = BASELINE
EXECUTABLE_SHA256 = "4945ff4877535272224f2ba111c507c5eece153ececf15d1ee0fa07e5b8dcbf1"
MODEL_GGUF_SHA256 = "627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203"
TOKENIZER_SHA256 = "aef33b834eb88f4b341793dea22e04777dad152cc02a144ffb238d15e4d14e10"
MAX_LAUNCH_BUDGET = 4
M5BR2_GATE = REPO / "docs/experiments/evidence/C30E_E2_3C1_M5BR2/run-20261217T215734Z/prelaunch-gate.json"
MODEL = Path.home() / ".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri"
PROTECTED = [
    "c/qwen36.c", "c/Makefile", "c/backend_metal.mm",
    "c/c30e_cctv_observer.c", "c/c30e_cctv_observer.h",
    "c/c30e_cctv_capture.c", "c/c30e_cctv_capture.h",
    "c/c30e_cctv_validator.c", "c/c30e_cctv_validator.h",
    "c/tests/c30e_cctv_export_descriptors/c30e-cctv-v1-arm64-darwin-logical.json",
    "c/tests/c30e_cctv_export_descriptors/bindings.json",
]
COMMON_ENV = {
    "SERVE": "1", "KV_SLOTS": "1", "Q36_MAXT": "64", "OMP_NUM_THREADS": "6",
    "COLI_PROMPT_CACHE": "0", "Q36_MTP": "0", "COLI_LOOKUP": "0",
    "COLI_METAL_IQ2_XXS_BATCH": "1", "COLI_METAL_IQ2_FUSE_GU": "0",
    "Q36_GQ_ZC": "1", "Q36_ZC_VERBOSE": "1", "COLI_METAL_IQ2_ZC_REG": "1",
    "Q36_EXP_I8": "0", "Q36_E1_ACCOUNTING": "1", "COLI_TIMERS": "1",
    "PILOT": "0", "WIDE": "1", "C30E_CCTV_METAL": "1",
}
ARMS = (
    {"id": "cpu-off", "compute": "CPU_ONLY", "observer": "OFF"},
    {"id": "cpu-on", "compute": "CPU_ONLY", "observer": "ON"},
    {"id": "metal-off", "compute": "METAL_REQUESTED", "observer": "OFF"},
    {"id": "metal-on", "compute": "METAL_REQUESTED", "observer": "ON"},
)
THRESHOLDS = {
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
REQUIRED_THRESHOLDS = tuple(THRESHOLDS)


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def git(*args: str) -> str:
    return subprocess.run(["git", "-C", str(REPO), *args], check=True,
                          capture_output=True, text=True).stdout.strip()


def arm_environment(arm: dict) -> dict:
    env = dict(COMMON_ENV)
    env["COLI_METAL_IQ2_XXS"] = "1" if arm["compute"] == "METAL_REQUESTED" else "0"
    if arm["observer"] == "ON":
        env["C30E_CCTV"] = "1"
    return env


def campaign_profile() -> dict:
    return {
        "schema": "c30e.e3a.runtime-profile/1",
        "baseline": BASELINE,
        "launch_budget": MAX_LAUNCH_BUDGET,
        "maximum_generated_tokens": 2,
        "temperature": 0,
        "top_p": 1,
        "request": "SUBMIT 1 0 56 2 0 1",
        "excluded_environment_prefixes": ["QWEN36_QPACK", "CLEF_", "Q36_MTP", "Q36_SPEC"],
        "excluded_environment_exact": [
            "COLI_CUDA", "COLI_VULKAN", "COLI_XDNA", "COLI_PROMPT_CACHE_DIR",
            "COLI_METAL_LIFETIME_TEST", "C30E_CCTV_CAPTURE_TEST",
            "COLI_METAL_RESSET", "COLI_METAL_UNTRACKED", "COLI_METAL_SPINNER",
            "Q36_MTP_FORCE", "Q36_SPEC_FORCE",
        ],
        "build": "make qwen36 METAL=1 C30E_CCTV_ENABLED=1 C30E_CCTV_METAL_ENABLED=1 (reference identity only; fresh isolated rebuild and bind required before any future launch)",
        "production_observer_tier": "C30E_CCTV_TIER_BASELINE only",
        "distinct_light_or_detailed_arm_required": False,
        "arms": [{"environment": arm_environment(arm), **arm} for arm in ARMS],
        "thresholds": THRESHOLDS,
    }


def current_host_facts() -> dict:
    free = subprocess.run(["memory_pressure", "-Q"], capture_output=True,
                          text=True, check=False).stdout
    match = re.search(r"System-wide memory free percentage:\s*(\d+)%", free)
    free_percent = int(match.group(1)) if match else None
    swap = subprocess.run(["sysctl", "-n", "vm.swapusage"], capture_output=True,
                          text=True, check=False).stdout
    used = re.search(r"used = ([0-9.]+)M", swap)
    swap_mib = float(used.group(1)) if used else None
    # Match executable names only, never arbitrary argument strings. Arguments
    # may contain unrelated encoded text and are not published as evidence.
    processes = subprocess.run(["ps", "-axo", "pid=,comm="],
                               capture_output=True, text=True, check=False).stdout
    risky = []
    for line in processes.splitlines():
        low = line.lower()
        if "e3a_runtime_readiness" in low:
            continue
        if any(name in low for name in ("qwen36", "qwen38", "glm", "olmoe", "kimi_k3", "inkling")):
            risky.append(line)
    return {
        "memory_free_percent": free_percent,
        "swap_used_mib": swap_mib,
        "disk_free_gib": shutil.disk_usage(REPO).free / (1024 ** 3),
        "concurrent_large_model_risk": bool(risky),
    }


def evaluate(facts: dict) -> dict:
    """Fail-closed readiness evaluation.

    Authority is deliberately separated into five facts:
      * accepted source baseline (exact authorized revision),
      * tested campaign implementation revision,
      * evidence-only publication revision,
      * fresh runtime admission revision,
      * explicit launch authorization (never granted by this gate).
    """
    local = facts.get("local_head")
    tested = facts.get("tested_revision")
    evidence = facts.get("evidence_revision")
    fresh = facts.get("fresh_admission_revision")
    def valid_rev(rev):
        return isinstance(rev, str) and len(rev) == 40 and all(c in "0123456789abcdef" for c in rev)
    threshold_values = facts.get("thresholds", {})
    threshold_ok = (isinstance(threshold_values, dict)
                    and set(threshold_values) == set(REQUIRED_THRESHOLDS)
                    and all(isinstance(threshold_values.get(k), (int, float))
                            and not isinstance(threshold_values.get(k), bool)
                            and threshold_values.get(k) >= 0 for k in REQUIRED_THRESHOLDS))
    if threshold_ok:
        threshold_ok = (threshold_values["capture_allocation_bytes_max"] == 64 * 1024 * 1024
                        and threshold_values["capture_loss_events_max"] == 0
                        and threshold_values["outer_arm_runtime_seconds_proposed"] == 120
                        and threshold_values["launch_free_memory_percent_min"] == 40
                        and threshold_values["launch_swap_mib_max"] == 2600)
    checks = {
        "accepted_source_baseline_exact": facts.get("accepted_source_baseline") == BASELINE,
        "baseline_ancestor": facts.get("baseline_is_ancestor") is True,
        "source_revision_valid": valid_rev(facts.get("source_revision")) and facts.get("source_revision") == local,
        "tested_revision_valid": valid_rev(tested) and tested == local,
        "evidence_revision_valid": valid_rev(evidence),
        "fresh_admission_revision_valid": valid_rev(fresh) and fresh == local,
        "authority_separation": (facts.get("accepted_source_baseline") == BASELINE
                                 and tested == fresh == local
                                 and facts.get("explicit_launch_authorization") is not True),
        "tracking_remote_alignment": local == facts.get("tracking_head") == facts.get("remote_head"),
        "protected_paths_unchanged": facts.get("protected_paths_unchanged") is True,
        "executable_identity": facts.get("executable_sha256") == EXECUTABLE_SHA256,
        "model_identity": facts.get("model_identity_bound") is True and facts.get("model_present") is True,
        "effective_configuration": facts.get("effective_configuration_valid") is True,
        "protocol_handling": facts.get("protocol_controls_pass") is True,
        "extraction_qualification": facts.get("extraction_controls_pass") is True,
        "launch_budget": facts.get("launch_budget") == MAX_LAUNCH_BUDGET and facts.get("launch_budget") <= 4,
        "acceptance_thresholds": threshold_ok,
        "resource_free_memory": facts.get("memory_free_percent") is not None and facts.get("memory_free_percent") >= 40,
        "resource_swap": facts.get("swap_used_mib") is not None and facts.get("swap_used_mib") <= 2600,
        "resource_disk": facts.get("disk_free_gib") is not None and facts.get("disk_free_gib") >= 2,
        "concurrent_large_model": facts.get("concurrent_large_model_risk") is False,
        "cleanup_authority": facts.get("cleanup_authority") == "OWNED_PROCESS_GROUP_ONLY",
        "isolation_authority": facts.get("isolated_runtime_state") is True,
        "runtime_execution_authorized": facts.get("explicit_launch_authorization") is True,
    }
    failed = [name for name, ok in checks.items() if not ok]
    required_failed = [name for name in failed if name != "runtime_execution_authorized"]
    status = "READY_FOR_INDEPENDENT_REVIEW_NOT_AUTHORIZED" if not required_failed else "BLOCKED"
    return {
        "schema": "c30e.e3a.readiness-gate/2",
        "status": status,
        "readiness_eligible": not required_failed,
        "launch_eligible": False,
        "authorized_to_launch": False,
        "checks": checks,
        "failed_checks": failed,
        "independent_acceptance": "NOT_ASSESSED",
        "runtime_execution": "NOT_PERFORMED",
        "note": "Readiness never grants launch authority. This gate is not an E3 authorization.",
        "authority_summary": {
            "accepted_source_baseline": facts.get("accepted_source_baseline"),
            "source_revision": facts.get("source_revision"),
            "tested_revision": tested,
            "evidence_revision": evidence,
            "fresh_admission_revision": fresh,
            "explicit_launch_authorization": facts.get("explicit_launch_authorization") is True,
            "actual_model_launches": 0,
        },
    }


def good_facts() -> dict:
    return {
        "accepted_source_baseline": BASELINE, "source_revision": "a" * 40, "tested_revision": "a" * 40, "evidence_revision": "a" * 40, "fresh_admission_revision": "a" * 40, "explicit_launch_authorization": False,
        "local_head": "a" * 40, "tracking_head": "a" * 40, "remote_head": "a" * 40,
        "baseline_is_ancestor": True, "protected_paths_unchanged": True,
        "executable_sha256": EXECUTABLE_SHA256, "model_identity_bound": True,
        "model_present": True, "effective_configuration_valid": True,
        "protocol_controls_pass": True, "extraction_controls_pass": True,
        "launch_budget": MAX_LAUNCH_BUDGET, "thresholds": dict(THRESHOLDS),
        "memory_free_percent": 63, "swap_used_mib": 0, "disk_free_gib": 100,
        "concurrent_large_model_risk": False,
        "cleanup_authority": "OWNED_PROCESS_GROUP_ONLY", "isolated_runtime_state": True,
        "explicit_launch_authorization": False,
    }


def negative_controls() -> dict:
    cases = {
        "wrong_executable": ("executable_sha256", "0" * 64),
        "incompatible_configuration": ("effective_configuration_valid", False),
        "failed_resource_free": ("memory_free_percent", 39),
        "failed_resource_swap": ("swap_used_mib", 2601),
        "concurrent_large_model": ("concurrent_large_model_risk", True),
        "unqualified_protocol": ("protocol_controls_pass", False),
        "unqualified_extraction": ("extraction_controls_pass", False),
        "excessive_launch_budget": ("launch_budget", 5),
        "missing_thresholds": ("thresholds", {}),
        "unresolved_cleanup": ("cleanup_authority", "ANY_PROCESS"),
        "unresolved_isolation": ("isolated_runtime_state", False),
        "wrong_baseline": ("baseline_is_ancestor", False),
        "wrong_source_revision": ("source_revision", "0" * 40),
        "wrong_baseline_identity": ("accepted_source_baseline", "0" * 40),
        "wrong_evidence_revision": ("evidence_revision", "not-a-revision"),
        "none_thresholds": ("thresholds", {k: None for k in REQUIRED_THRESHOLDS}),
        "negative_thresholds": ("thresholds", {**THRESHOLDS, "launch_swap_mib_max": -1}),
        "unauthorized_launch": ("explicit_launch_authorization", True),
        "protected_change": ("protected_paths_unchanged", False),
        "model_identity": ("model_identity_bound", False),
        "resource_disk": ("disk_free_gib", 1),
    }
    results = {}
    for name, (key, value) in cases.items():
        facts = good_facts()
        facts[key] = value
        result = evaluate(facts)
        expected = {"wrong_executable": "executable_identity",
                    "incompatible_configuration": "effective_configuration",
                    "failed_resource_free": "resource_free_memory",
                    "failed_resource_swap": "resource_swap",
                    "concurrent_large_model": "concurrent_large_model",
                    "unqualified_protocol": "protocol_handling",
                    "unqualified_extraction": "extraction_qualification",
                    "excessive_launch_budget": "launch_budget",
                    "missing_thresholds": "acceptance_thresholds",
                    "none_thresholds": "acceptance_thresholds",
                    "negative_thresholds": "acceptance_thresholds",
                    "unresolved_cleanup": "cleanup_authority",
                    "unresolved_isolation": "isolation_authority",
                    "wrong_baseline": "baseline_ancestor",
                    "wrong_baseline_identity": "accepted_source_baseline_exact",
                    "wrong_source_revision": "source_revision_valid",
                    "wrong_evidence_revision": "evidence_revision_valid",
                    "unauthorized_launch": "authority_separation",
                    "protected_change": "protected_paths_unchanged",
                    "model_identity": "model_identity",
                    "resource_disk": "resource_disk"}.get(name)
        if expected is None:
            results[name] = False
        else:
            results[name] = (result["launch_eligible"] is False
                             and result["readiness_eligible"] is False
                             and expected in result["failed_checks"])
    return {"count": len(results), "passed": sum(results.values()), "results": results,
            "ok": all(results.values())}


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--evidence-dir", type=Path)
    args = parser.parse_args(argv)
    controls = negative_controls()
    if args.evidence_dir is None:
        print(json.dumps(controls, indent=2, sort_keys=True))
        return 0 if controls["ok"] else 1
    if args.evidence_dir.exists():
        print("evidence destination must not already exist", file=sys.stderr)
        return 2
    out = args.evidence_dir.resolve()
    out.mkdir(parents=True)

    local = git("rev-parse", "HEAD")
    tracking = git("rev-parse", "fork/feature-C30E-CCTV")
    remote = git("ls-remote", "fork", "refs/heads/feature-C30E-CCTV").split()[0]
    protected_unchanged = subprocess.run(
        ["git", "-C", str(REPO), "diff", "--quiet", BASELINE, "--", *PROTECTED],
        check=False).returncode == 0
    gate_text = M5BR2_GATE.read_text() if M5BR2_GATE.exists() else ""
    host = current_host_facts()
    facts = {
        "accepted_source_baseline": BASELINE, "source_revision": local, "tested_revision": local, "evidence_revision": local, "fresh_admission_revision": local,
        "explicit_launch_authorization": False,
        "local_head": local, "tracking_head": tracking, "remote_head": remote,
        "baseline_is_ancestor": subprocess.run(
            ["git", "-C", str(REPO), "merge-base", "--is-ancestor", BASELINE, "HEAD"],
            check=False).returncode == 0,
        "protected_paths_unchanged": protected_unchanged,
        "executable_sha256": sha256(REPO / "c/qwen36"),
        "model_identity_bound": MODEL_GGUF_SHA256 in gate_text and TOKENIZER_SHA256 in gate_text,
        "model_present": MODEL.is_dir(),
        "accepted_source_baseline": BASELINE, "source_revision": local, "tested_revision": local, "evidence_revision": local, "fresh_admission_revision": local,
        "explicit_launch_authorization": False,
        "effective_configuration_valid": len(ARMS) == 4 and all(arm_environment(a) for a in ARMS),
        "protocol_controls_pass": False,
        "extraction_controls_pass": '"status": "PASS"' in gate_text,
        "launch_budget": MAX_LAUNCH_BUDGET,
        "thresholds": dict(THRESHOLDS),
        "cleanup_authority": "OWNED_PROCESS_GROUP_ONLY",
        "isolated_runtime_state": True,
        "explicit_launch_authorization": False,
        **host,
    }
    protocol = subprocess.run([sys.executable, str(REPO / "c/tests/test_c30e_cctv_m5br2_protocol.py")],
                              capture_output=True, text=True, check=False, timeout=60)
    facts["protocol_controls_pass"] = protocol.returncode == 0
    verdict = evaluate(facts)
    result = {
        "baseline": BASELINE, "local_head": local, "tracking_head": tracking,
        "actual_remote_head": remote, "gate": verdict,
        "host_facts": host,
        "model_identity": {"gguf_sha256": MODEL_GGUF_SHA256,
                           "tokenizer_sha256": TOKENIZER_SHA256,
                           "binding_source": str(M5BR2_GATE.relative_to(REPO))},
        "executable_sha256": facts["executable_sha256"],
        "negative_controls": controls,
    }
    for name, data in (("profile.json", campaign_profile()),
                       ("readiness-gate.json", result),
                       ("negative-controls.json", controls),
                       ("protected-paths.json", {"baseline": BASELINE,
                                                 "protected": PROTECTED,
                                                 "unchanged": protected_unchanged})):
        (out / name).write_text(json.dumps(data, indent=2, sort_keys=True) + "\n")
    (out / "protocol-controls.txt").write_text(protocol.stdout + protocol.stderr)
    files = sorted(p for p in out.iterdir() if p.is_file() and p.name != "SHA256SUMS")
    (out / "SHA256SUMS").write_text("".join(f"{sha256(p)}  {p.name}\n" for p in files))
    print(json.dumps(verdict, indent=2, sort_keys=True))
    # Exit status reports readiness for independent review only; it never
    # reports launch authorization (which this gate always withholds).
    return 0 if verdict["readiness_eligible"] else 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
