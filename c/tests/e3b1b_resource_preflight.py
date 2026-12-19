#!/usr/bin/env python3
"""E3B1B interactive, read-only host resource assessment.

Displays available RAM, memory pressure and swap, running applications with
memory/CPU consumption, and competing model services. The operator may mark an
application for closure review, refresh the snapshot, or cancel. This tool
NEVER terminates an application or service. Any closure requires explicit user
confirmation followed by a fresh resource admission in a separately authorized
launch step; during preparation all inspection is read-only.

Usage:
    python3 c/tests/e3b1b_resource_preflight.py --snapshot   # JSON for evidence
    python3 c/tests/e3b1b_resource_preflight.py              # interactive menu
"""
from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp  # noqa: E402


def _run(*args: str) -> str:
    try:
        return subprocess.run(list(args), capture_output=True, text=True, timeout=8).stdout
    except (OSError, subprocess.SubprocessError):
        return ""


def snapshot() -> dict:
    """Read-only facts; reuses the accepted fail-closed campaign probe."""
    facts = camp.resource_facts()
    admission = camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, phase="launch")
    swap = _run("sysctl", "-n", "vm.swapusage").strip()
    vm = _run("vm_stat")
    pressure = _run("memory_pressure", "-Q")
    free_line = next((ln for ln in pressure.splitlines()
                      if "System-wide memory free percentage" in ln), "")
    apps = []
    ps = _run("ps", "-axo", "pid=,ppid=,%cpu=,%mem=,rss=,comm=")
    for line in ps.splitlines():
        parts = line.split(None, 5)
        if len(parts) == 6:
            apps.append({"pid": parts[0], "ppid": parts[1], "cpu_pct": parts[2],
                         "mem_pct": parts[3], "rss_kib": parts[4], "name": parts[5]})
    apps.sort(key=lambda a: int(a["rss_kib"]) if a["rss_kib"].isdigit() else 0, reverse=True)
    model_procs = []
    ps_cmd = _run("ps", "-axo", "pid=,pgid=,comm=")
    names = ("ollama", "llama-server", "llama_server", "mlx", "vllm", "qwen", "coli")
    for line in ps_cmd.splitlines():
        p = line.split(None, 2)
        if len(p) == 3 and any(n in p[2].lower() for n in names):
            model_procs.append({"pid": p[0], "pgid": p[1], "comm": p[2]})
    return {
        "schema": "c30e.e3b1b.resource-snapshot/1",
        "memory_bytes": _run("sysctl", "-n", "hw.memsize").strip(),
        "memory_free_line": free_line.strip(),
        "swapusage": swap,
        "vm_stat_pages": [ln.strip() for ln in vm.splitlines()
                          if ln.strip().startswith(("Pages free", "Pages active",
                                                     "Pages inactive", "Pages wired",
                                                     "Pages occupied by compressor"))],
        "top_applications_by_rss": apps[:20],
        "competing_model_processes": model_procs,
        "campaign_facts": facts,
        "launch_admission": admission,
        "read_only": True,
        "no_process_terminated": True,
    }


def interactive() -> int:
    print("E3B1B interactive resource assessment (READ-ONLY; nothing will be terminated)")
    marked = []
    while True:
        snap = snapshot()
        a = snap["launch_admission"]
        print("\n=== Host resources ===")
        print("  free memory:", snap["memory_free_line"] or snap["campaign_facts"].get("memory_free_percent"))
        print("  swap used :", snap["campaign_facts"].get("swap_used_mib"), "MiB")
        print("  free disk :", snap["campaign_facts"].get("disk_free_gib"), "GiB")
        print("  competing model risk:", snap["campaign_facts"].get("concurrent_large_model_risk"),
              snap["campaign_facts"].get("risk_class_names"))
        print("  launch admission:", a.get("status") or a.get("ok"),
              "-", a.get("reason"))
        print("\n=== Top applications by RSS ===")
        for i, app in enumerate(snap["top_applications_by_rss"][:12], 1):
            print(f"  [{i:2}] pid={app['pid']:>6} cpu={app['cpu_pct']:>5}% "
                  f"mem={app['mem_pct']:>5}% rss={app['rss_kib']:>9}K  {app['name'][:70]}")
        print("\n=== Competing model services (left untouched) ===")
        if snap["competing_model_processes"]:
            for p in snap["competing_model_processes"]:
                print(f"  pid={p['pid']} pgid={p['pgid']} {p['comm'][:80]}")
        else:
            print("  none detected")
        print("\nOptions: [number] mark application for closure REVIEW (no action), "
              "[r] refresh, [c] cancel/exit")
        try:
            choice = input("choice> ").strip().lower()
        except (EOFError, KeyboardInterrupt):
            print("\ncancelled")
            return 0
        if choice in ("c", "cancel", "q", "quit", ""):
            print("cancelled; no application or service was terminated")
            return 0
        if choice in ("r", "refresh"):
            continue
        if choice.isdigit():
            idx = int(choice) - 1
            apps = snap["top_applications_by_rss"][:12]
            if 0 <= idx < len(apps):
                marked.append(apps[idx])
                print(f"marked for review ONLY: {apps[idx]['pid']} {apps[idx]['name'][:60]}")
                print("closure requires explicit user confirmation + fresh admission; "
                      "no signal was sent")
        else:
            print("invalid choice")


def main() -> int:
    if "--snapshot" in sys.argv:
        print(json.dumps(snapshot(), indent=2))
        return 0
    return interactive()


if __name__ == "__main__":
    raise SystemExit(main())
