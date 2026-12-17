#!/usr/bin/env python3
"""One bounded production ON launch with read-only finalized-evidence extraction."""
import json
import os
from pathlib import Path
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
from run_c30e_cctv_m5b import ENGINE, env_for, request_bytes  # noqa: E402


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: run_c30e_cctv_m5b_lldb.py NEW_EVIDENCE_DIR")
    out = Path(sys.argv[1]).resolve()
    gate = os.environ.get("M5BR1_PRELAUNCH_GATE")
    gate_ok = gate and Path(gate).is_file() and (
        Path(gate).read_text().strip() == "PASS" or
        (Path(gate).suffix == ".json" and json.loads(Path(gate).read_text()).get("status") == "PASS"))
    if not gate_ok:
        raise SystemExit("STOP: M5BR1_PRELAUNCH_GATE does not name a passing model-free gate")
    out.mkdir(parents=True, exist_ok=False)
    (out / "request.bin").write_bytes(request_bytes())
    layout_tool = out / "m5b_layout"
    subprocess.check_call(["clang", "-O2", "-Ic", "c/tests/m5b_layout.c", "-o", str(layout_tool)], cwd=ROOT)
    layout = {}
    for line in subprocess.check_output([str(layout_tool)], text=True).splitlines():
        key, value = line.split("=", 1)
        layout[key] = int(value)
    (out / "layout.json").write_text(json.dumps(layout, indent=2) + "\n")
    env = env_for(True)
    env["M5B_OUT"] = str(out)
    commands = "\n".join([
        "target create " + str(ENGINE),
        "command script import " + str(HERE / "m5b_lldb.py"),
        "settings set target.inherit-env true",
        "breakpoint set --name c30e_cctv_capture_evidence_release --one-shot true",
        "breakpoint command add -F m5b_lldb.dump 1",
        "process launch -i %s -o %s -e %s -- 1 4" %
            (out / "request.bin", out / "protocol.log", out / "stderr.log"),
    ]) + "\n"
    (out / "lldb.commands").write_text(commands)
    (out / "environment.json").write_text(json.dumps(
        {k: env[k] for k in sorted(env) if k in {
            "SNAP", "SERVE", "KV_SLOTS", "Q36_MAXT", "OMP_NUM_THREADS",
            "COLI_PROMPT_CACHE", "Q36_MTP", "COLI_METAL_IQ2_XXS",
            "COLI_METAL_IQ2_ZC_REG", "Q36_GQ_ZC", "Q36_ZC_VERBOSE",
            "COLI_METAL_IQ2_XXS_BATCH", "COLI_METAL_IQ2_FUSE_GU", "COLI_LOOKUP", "Q36_EXP_I8",
            "C30E_CCTV_METAL", "Q36_E1_ACCOUNTING", "COLI_TIMERS", "PILOT", "WIDE",
            "C30E_CCTV"}}, indent=2) + "\n")
    start = time.monotonic_ns()
    with (out / "lldb.log").open("wb") as log:
        proc = subprocess.Popen(["lldb", "--batch", "--source", str(out / "lldb.commands")],
                                cwd=ROOT / "c", env=env, stdout=log,
                                stderr=subprocess.STDOUT, start_new_session=True)
        try:
            rc = proc.wait(timeout=600)
        except subprocess.TimeoutExpired:
            os.killpg(proc.pid, 15)
            try:
                proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(proc.pid, 9)
                proc.wait()
            (out / "status.txt").write_text("FAIL timeout; owned launch budget exhausted\n")
            return 1
    (out / "extraction-result.json").write_text(json.dumps({
        "lldb_exit_code": rc, "wall_seconds": (time.monotonic_ns() - start) / 1e9,
        "timing_comparable": False,
        "reason": "debugger boundary and launch are diagnostic-only"
    }, indent=2) + "\n")
    ok = rc == 0 and (out / "extraction.status").is_file()
    (out / "status.txt").write_text("PASS\n" if ok else "FAIL\n")
    print("M5B evidence extraction:", "PASS" if ok else "FAIL", out)
    return 0 if ok else 1

if __name__ == "__main__":
    raise SystemExit(main())
