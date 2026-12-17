#!/usr/bin/env python3
"""Bounded M5B single-slot stdin/stdout Qwen serving campaign driver."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import shutil
import signal
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
ENGINE = ROOT / "c" / "qwen36"
MODEL = Path.home() / ".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri"
PROMPT = b"M5B synthetic qualification: answer with the word ready."


def env_for(camera):
    env = os.environ.copy()
    for key in list(env):
        if key.startswith(("QWEN36_QPACK", "CLEF_", "Q36_MTP", "Q36_SPEC")):
            env.pop(key, None)
    for key in ("COLI_CUDA", "COLI_VULKAN", "COLI_XDNA", "COLI_PROMPT_CACHE_DIR",
                "COLI_METAL_LIFETIME_TEST", "C30E_CCTV_CAPTURE_TEST",
                "COLI_METAL_RESSET", "COLI_METAL_UNTRACKED", "COLI_METAL_SPINNER",
                "Q36_MTP_FORCE", "Q36_SPEC_FORCE"):
        env.pop(key, None)
    env.update({
        "SNAP": str(MODEL), "SERVE": "1", "KV_SLOTS": "1", "Q36_MAXT": "64",
        "OMP_NUM_THREADS": "6", "COLI_PROMPT_CACHE": "0", "Q36_MTP": "0",
        "COLI_METAL_IQ2_XXS": "1", "COLI_METAL_IQ2_ZC_REG": "1",
        "Q36_GQ_ZC": "1", "Q36_ZC_VERBOSE": "1",
        "COLI_METAL_IQ2_XXS_BATCH": "1", "COLI_METAL_IQ2_FUSE_GU": "0",
        "COLI_LOOKUP": "0", "Q36_EXP_I8": "0", "C30E_CCTV_METAL": "1",
        "Q36_E1_ACCOUNTING": "1", "COLI_TIMERS": "1", "PILOT": "0", "WIDE": "1",
    })
    if camera:
        env["C30E_CCTV"] = "1"
    else:
        env.pop("C30E_CCTV", None)
    return env


def request_bytes():
    return (b"SUBMIT 1 0 " + str(len(PROMPT)).encode() +
            b" 2 0 1\n" + PROMPT + b"\n")


def read_line(stream, deadline):
    # select avoids a silently unbounded protocol read; only the owned child is managed.
    import select
    while True:
        left = deadline - time.monotonic()
        if left <= 0:
            raise TimeoutError("protocol deadline exceeded")
        ready, _, _ = select.select([stream], [], [], left)
        if not ready:
            raise TimeoutError("protocol deadline exceeded")
        line = stream.readline()
        if not line:
            raise RuntimeError("engine stdout EOF before request completion")
        return line


def run_direct(out, camera):
    out.mkdir(parents=True, exist_ok=False)
    (out / "request.bin").write_bytes(request_bytes())
    (out / "prompt.txt").write_bytes(PROMPT + b"\n")
    env = env_for(camera)
    (out / "environment.json").write_text(json.dumps(
        {k: env[k] for k in sorted(env) if k in {
            "SNAP", "SERVE", "KV_SLOTS", "Q36_MAXT", "OMP_NUM_THREADS",
            "COLI_PROMPT_CACHE", "Q36_MTP", "COLI_METAL_IQ2_XXS",
            "COLI_METAL_IQ2_ZC_REG", "Q36_GQ_ZC", "Q36_ZC_VERBOSE",
            "COLI_METAL_IQ2_XXS_BATCH", "COLI_METAL_IQ2_FUSE_GU", "COLI_LOOKUP", "Q36_EXP_I8",
            "C30E_CCTV_METAL", "Q36_E1_ACCOUNTING", "COLI_TIMERS", "PILOT", "WIDE",
            "C30E_CCTV"}}, indent=2) + "\n")
    t0 = time.monotonic()
    proc = subprocess.Popen([str(ENGINE), "1", "4"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            bufsize=0,
                            stderr=(out / "stderr.log").open("wb"), env=env,
                            cwd=ROOT / "c", start_new_session=True)
    records = []
    generated = bytearray()
    result = {"camera": "ON" if camera else "OFF", "pid": proc.pid,
              "start_monotonic_ns": time.monotonic_ns(), "prompt_bytes": len(PROMPT),
              "max_tokens": 2, "temperature": 0, "top_p": 1, "context": 64}
    try:
        deadline = t0 + 300
        while True:
            line = read_line(proc.stdout, deadline)
            records.append([time.monotonic_ns(), line.decode("utf-8", "replace").rstrip("\n")])
            if line.startswith(b"STAT "):
                result["load_seconds"] = time.monotonic() - t0
                break
            if line.startswith(b"LOAD_FAIL"):
                raise RuntimeError(line.decode("utf-8", "replace").strip())
        proc.stdin.write(request_bytes())
        proc.stdin.flush()
        request_sent = time.monotonic()
        result["request_sent_monotonic_ns"] = time.monotonic_ns()
        deadline = request_sent + 180
        while True:
            line = read_line(proc.stdout, deadline)
            records.append([time.monotonic_ns(), line.decode("utf-8", "replace").rstrip("\n")])
            if line.startswith(b"ACCEPT 1 "):
                result["prompt_tokens"] = int(line.split()[2])
            if line.startswith(b"DATA 1 "):
                n = int(line.split()[2])
                payload = proc.stdout.read(n)
                if len(payload) != n or proc.stdout.read(1) != b"\n":
                    raise RuntimeError("short/malformed DATA payload")
                if not generated:
                    result["ttft_seconds"] = time.monotonic() - request_sent
                generated.extend(payload)
                records.append([time.monotonic_ns(), "DATA_PAYLOAD_HEX " + payload.hex()])
            if line.startswith(b"DONE 1 "):
                result["request_seconds"] = time.monotonic() - request_sent
                result["done_line"] = line.decode().strip()
                break
            if line.startswith((b"ERROR 1 ", b"LOAD_FAIL")):
                raise RuntimeError(line.decode("utf-8", "replace").strip())
        proc.stdin.close()
        rc = proc.wait(timeout=30)
        result.update({"exit_code": rc, "total_seconds": time.monotonic() - t0,
                       "generated_hex": generated.hex(),
                       "generated_utf8": generated.decode("utf-8", "replace"),
                       "max_rss_bytes_children": resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss})
        with (out / "protocol.jsonl").open("w") as fp:
            for ns, text in records:
                fp.write(json.dumps([ns, text]) + "\n")
        (out / "result.json").write_text(json.dumps(result, indent=2) + "\n")
        (out / "status.txt").write_text("PASS\n" if rc == 0 else "FAIL\n")
        print(json.dumps(result))
        return rc
    except BaseException as exc:
        with (out / "protocol.jsonl").open("w") as fp:
            for ns, text in records:
                fp.write(json.dumps([ns, text]) + "\n")
        (out / "status.txt").write_text("FAIL " + type(exc).__name__ + ": " + str(exc) + "\n")
        try:
            os.killpg(proc.pid, signal.SIGTERM)
            proc.wait(timeout=10)
        except Exception:
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
        raise


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=("off", "on"))
    ap.add_argument("out", type=Path)
    args = ap.parse_args()
    gate = os.environ.get("M5BR1_PRELAUNCH_GATE")
    gate_ok = gate and Path(gate).is_file() and (
        Path(gate).read_text().strip() == "PASS" or
        (Path(gate).suffix == ".json" and json.loads(Path(gate).read_text()).get("status") == "PASS"))
    if not gate_ok:
        raise SystemExit("STOP: M5BR1_PRELAUNCH_GATE does not name a passing model-free gate")
    if not ENGINE.is_file() or not MODEL.is_dir():
        raise SystemExit("production engine or canonical model is missing")
    if shutil.disk_usage(ROOT).free < 2 * 1024**3:
        raise SystemExit("STOP: less than 2 GiB free disk")
    raise SystemExit(run_direct(args.out.resolve(), args.mode == "on"))

if __name__ == "__main__":
    main()
