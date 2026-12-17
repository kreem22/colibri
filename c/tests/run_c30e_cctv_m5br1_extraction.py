#!/usr/bin/env python3
"""M5BR1 model-free genuine-Metal LLDB extraction prelaunch gate."""
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
HERE = ROOT / "c/tests"


def run(command, log, **kwargs):
    with open(log, "wb") as fp:
        rc = subprocess.call(command, stdout=fp, stderr=subprocess.STDOUT, **kwargs)
    if rc:
        raise RuntimeError("command failed (%d): %s; see %s" % (rc, command, log))


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: run_c30e_cctv_m5br1_extraction.py NEW_EVIDENCE_DIR")
    out = Path(sys.argv[1]).resolve()
    out.mkdir(parents=True, exist_ok=False)
    build = out / "build"
    expected = out / "fixture"
    extracted = out / "extracted"
    build.mkdir(); expected.mkdir(); extracted.mkdir()
    omp_inc = "/opt/homebrew/opt/libomp/include"
    omp_lib = "/opt/homebrew/opt/libomp/lib"
    backend = build / "backend_metal.o"
    fixture = build / "m5a_live"
    layout_tool = build / "m5b_layout"
    run(["clang++", "-x", "objective-c++", "-std=gnu++17", "-fobjc-arc", "-O3",
         "-Wno-deprecated-declarations", "-DCOLI_METAL", "-c", "c/backend_metal.mm",
         "-o", str(backend)], out / "backend-build.log", cwd=ROOT)
    cflags = ["-O1", "-Xclang", "-fopenmp", "-I" + omp_inc, "-Ic", "-DCOLI_METAL",
              "-DC30E_CCTV_ENABLED=1", "-DC30E_CCTV_METAL_ENABLED=1",
              "-DC30E_CCTV_CAPTURE_TEST", "-DC30E_CCTV_TEST_HOOKS",
              "-DC30E_CCTV_INTEGRATION_TEST", "-Wno-deprecated-declarations",
              "-Wno-deprecated-pragma"]
    run(["clang"] + cflags + ["c/tests/test_qwen36_cctv_m5a_live.c",
         "c/c30e_cctv_observer.c", "c/c30e_cctv_capture.c", "c/c30e_cctv_validator.c",
         str(backend), "-lpthread", "-lm", "-lc++", "-L" + omp_lib, "-lomp",
         "-framework", "Accelerate", "-framework", "Metal", "-framework", "Foundation",
         "-o", str(fixture)], out / "fixture-build.log", cwd=ROOT)
    run(["clang", "-O2", "-Ic", "c/tests/m5b_layout.c", "-o", str(layout_tool)],
        out / "layout-build.log", cwd=ROOT)
    layout = {}
    for line in subprocess.check_output([str(layout_tool)], text=True).splitlines():
        key, value = line.split("=", 1); layout[key] = int(value)
    (extracted / "layout.json").write_text(json.dumps(layout, indent=2) + "\n")
    commands = "\n".join([
        "target create " + str(fixture),
        "command script import " + str(HERE / "m5b_lldb.py"),
        "settings set target.inherit-env true",
        "breakpoint set --name m5a_audit --one-shot true",
        "breakpoint command add -F m5b_lldb.dump 1",
        "process launch -o %s -e %s -- gemv" % (expected / "run.log", expected / "stderr.log"),
    ]) + "\n"
    (out / "lldb.commands").write_text(commands)
    env = os.environ.copy()
    env.update({"M5A_OUT": str(expected), "M5B_OUT": str(extracted),
                "M5B_BOUNDARY": "M5A m5a_audit entry: finalized evidence before audit, frozen validation and process teardown",
                "DYLD_LIBRARY_PATH": omp_lib})
    run(["lldb", "--batch", "--source", str(out / "lldb.commands")], out / "lldb.log",
        cwd=ROOT / "c", env=env, timeout=120)
    if not (extracted / "extraction.status").is_file():
        raise RuntimeError("corrected callback did not produce extraction.status")
    run(["python3", str(HERE / "verify_c30e_cctv_m5br1.py"), "extraction",
         str(extracted), str(expected)], out / "verification.log", cwd=ROOT)
    (out / "status.txt").write_text("PASS\n")
    print("M5BR1_MODEL_FREE_EXTRACTION_PASS", out)

if __name__ == "__main__":
    raise SystemExit(main())
