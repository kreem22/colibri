#!/usr/bin/env python3
"""Bounded M5B single-slot stdin/stdout Qwen serving campaign driver."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import select
import shutil
import signal
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
ENGINE = ROOT / "c" / "qwen36"
MODEL = Path.home() / ".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri"
PROMPT = b"M5B synthetic qualification: answer with the word ready."
READY_LINE = b"\x01\x01READY\x01\x01\n"
MAX_PROTOCOL_BYTES = 1024 * 1024
MAX_GENERATED_BYTES = 256 * 1024
MAX_LINE_BYTES = 4096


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


def request_bytes(prompt=None):
    """Protocol request frame for `prompt` (the accepted M5BR2 prompt by default)."""
    payload = PROMPT if prompt is None else prompt
    return (b"SUBMIT 1 0 " + str(len(payload)).encode() +
            b" 2 0 1\n" + payload + b"\n")


class ProtocolReader:
    """Deadline-aware unbuffered reader which preserves every received byte."""

    def __init__(self, stream, raw):
        self.fd = stream.fileno()
        self.raw = raw
        self.buffer = bytearray()
        self.received = 0

    def preserve(self, chunk):
        if self.received + len(chunk) > MAX_PROTOCOL_BYTES:
            raise RuntimeError("protocol storage limit exceeded")
        self.received += len(chunk)
        self.raw.write(chunk)
        self.raw.flush()

    def _fill(self, deadline):
        left = deadline - time.monotonic()
        if left <= 0:
            raise TimeoutError("protocol deadline exceeded")
        ready, _, _ = select.select([self.fd], [], [], left)
        if not ready:
            raise TimeoutError("protocol deadline exceeded")
        chunk = os.read(self.fd, 65536)
        if not chunk:
            raise RuntimeError("engine stdout EOF before request completion")
        self.preserve(chunk)
        self.buffer.extend(chunk)

    def read_line(self, deadline):
        while True:
            end = self.buffer.find(b"\n")
            if end >= 0:
                if end + 1 > MAX_LINE_BYTES:
                    raise RuntimeError("protocol line limit exceeded")
                line = bytes(self.buffer[:end + 1])
                del self.buffer[:end + 1]
                return line
            if len(self.buffer) >= MAX_LINE_BYTES:
                raise RuntimeError("protocol line limit exceeded")
            self._fill(deadline)

    def read_exact(self, length, deadline):
        while len(self.buffer) < length:
            self._fill(deadline)
        payload = bytes(self.buffer[:length])
        del self.buffer[:length]
        return payload

    def drain_to_eof(self, deadline):
        while True:
            left = deadline - time.monotonic()
            if left <= 0:
                raise TimeoutError("engine shutdown deadline exceeded")
            ready, _, _ = select.select([self.fd], [], [], left)
            if not ready:
                raise TimeoutError("engine shutdown deadline exceeded")
            chunk = os.read(self.fd, 65536)
            if not chunk:
                return
            self.preserve(chunk)


def _request_id(parts, kind):
    if len(parts) < 2:
        raise RuntimeError("malformed " + kind + " record")
    try:
        return int(parts[1])
    except ValueError:
        raise RuntimeError("malformed " + kind + " request identity")


def _data_length(parts):
    if len(parts) != 3:
        raise RuntimeError("malformed DATA length")
    try:
        length = int(parts[2])
    except ValueError:
        raise RuntimeError("malformed DATA length")
    if length < 0:
        raise RuntimeError("negative DATA length")
    return length


def run_direct(out, camera, load_timeout=300, request_timeout=180, exit_timeout=30,
               *, engine=None, env=None, prompt=None, request=None, attached_proc=None,
               absolute_deadline=None):
    """Accepted M5BR2 protocol session.

    The optional `engine`, `env`, `prompt` and `request` parameters exist so
    that model-free qualification can drive *this* protocol implementation with
    deterministic stand-ins. The defaults reproduce the accepted production
    behaviour exactly.
    """
    out.mkdir(parents=True, exist_ok=False)
    engine_path = Path(engine) if engine is not None else ENGINE
    payload = request if request is not None else request_bytes(prompt)
    (out / "request.bin").write_bytes(payload)
    (out / "prompt.txt").write_bytes((PROMPT if prompt is None else prompt) + b"\n")
    env = env_for(camera) if env is None else env
    (out / "environment.json").write_text(json.dumps(
        {k: env[k] for k in sorted(env) if k in {
            "SNAP", "SERVE", "KV_SLOTS", "Q36_MAXT", "OMP_NUM_THREADS",
            "COLI_PROMPT_CACHE", "Q36_MTP", "COLI_METAL_IQ2_XXS",
            "COLI_METAL_IQ2_ZC_REG", "Q36_GQ_ZC", "Q36_ZC_VERBOSE",
            "COLI_METAL_IQ2_XXS_BATCH", "COLI_METAL_IQ2_FUSE_GU", "COLI_LOOKUP", "Q36_EXP_I8",
            "C30E_CCTV_METAL", "Q36_E1_ACCOUNTING", "COLI_TIMERS", "PILOT", "WIDE",
            "C30E_CCTV"}}, indent=2) + "\n")
    t0 = time.monotonic()
    raw_fp = (out / "protocol.raw").open("wb")
    parsed_fp = (out / "protocol.jsonl").open("w")
    stderr_fp = (out / "stderr.log").open("wb") if attached_proc is None else None
    proc = attached_proc or subprocess.Popen([str(engine_path), "1", "4"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            bufsize=0,
                            stderr=stderr_fp, env=env,
                            cwd=ROOT / "c", start_new_session=True)
    reader = ProtocolReader(proc.stdout, raw_fp)
    generated = bytearray()
    result = {"camera": "ON" if camera else "OFF", "pid": proc.pid,
              "start_monotonic_ns": time.monotonic_ns(), "prompt_bytes": len(PROMPT),
              "max_tokens": 2, "temperature": 0, "top_p": 1, "context": 64}

    def record(text):
        parsed_fp.write(json.dumps([time.monotonic_ns(), text]) + "\n")
        parsed_fp.flush()

    def finish_result():
        result["generated_hex"] = generated.hex()
        result["generated_utf8"] = generated.decode("utf-8", "replace")
        (out / "result.json").write_text(json.dumps(result, indent=2) + "\n")

    try:
        def bounded_deadline(seconds):
            return min(time.monotonic() + seconds, absolute_deadline or float("inf"))
        deadline = bounded_deadline(load_timeout)
        while True:
            line = reader.read_line(deadline)
            record(line.decode("utf-8", "replace").rstrip("\n"))
            if line == READY_LINE:
                result["ready"] = True
            if line.startswith(b"STAT "):
                if not result.get("ready"):
                    raise RuntimeError("STAT received before READY")
                result["load_seconds"] = time.monotonic() - t0
                break
            if line.startswith(b"LOAD_FAIL"):
                raise RuntimeError(line.decode("utf-8", "replace").strip())
        proc.stdin.write(payload)
        proc.stdin.flush()
        request_sent = time.monotonic()
        result["request_sent_monotonic_ns"] = time.monotonic_ns()
        deadline = bounded_deadline(request_timeout)
        while True:
            line = reader.read_line(deadline)
            record(line.decode("utf-8", "replace").rstrip("\n"))
            parts = line.split()
            if not parts:
                continue
            kind = parts[0]
            if kind in (b"ACCEPT", b"DATA", b"DONE", b"ERROR") and _request_id(parts, kind.decode()) != 1:
                raise RuntimeError("unexpected request identity in " + kind.decode() + " record")
            if kind == b"ACCEPT":
                if result.get("accepted"):
                    raise RuntimeError("duplicate ACCEPT")
                if len(parts) != 3:
                    raise RuntimeError("malformed ACCEPT record")
                result["prompt_tokens"] = int(parts[2])
                if result["prompt_tokens"] < 0:
                    raise RuntimeError("negative prompt token count")
                result["accepted"] = True
            elif kind == b"DATA":
                if not result.get("accepted"):
                    raise RuntimeError("DATA before ACCEPT")
                length = _data_length(parts)
                if length > MAX_GENERATED_BYTES - len(generated):
                    raise RuntimeError("generated output limit exceeded")
                payload = reader.read_exact(length, deadline)
                if reader.read_exact(1, deadline) != b"\n":
                    raise RuntimeError("missing DATA payload terminator")
                if not generated:
                    result["ttft_seconds"] = time.monotonic() - request_sent
                generated.extend(payload)
                record("DATA_PAYLOAD_HEX " + payload.hex())
            elif kind == b"DONE":
                if not result.get("accepted") or not generated:
                    raise RuntimeError("DONE before accepted output")
                if len(parts) < 4 or parts[2] != b"STAT":
                    raise RuntimeError("malformed DONE record")
                try:
                    result["generated_token_count"] = int(parts[3])
                except ValueError:
                    raise RuntimeError("malformed DONE token count")
                if not 0 <= result["generated_token_count"] <= 2:
                    raise RuntimeError("DONE token count outside workload")
                result["request_seconds"] = time.monotonic() - request_sent
                result["done_line"] = line.decode("utf-8", "replace").strip()
                break
            elif kind in (b"ERROR", b"LOAD_FAIL"):
                raise RuntimeError(line.decode("utf-8", "replace").strip())
            else:
                raise RuntimeError("unexpected protocol record")
        proc.stdin.close()
        reader.drain_to_eof(bounded_deadline(exit_timeout))
        rc = proc.wait(timeout=max(0, bounded_deadline(exit_timeout) - time.monotonic()))
        result.update({"exit_code": rc, "total_seconds": time.monotonic() - t0,
                       "max_rss_bytes_children": resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss})
        finish_result()
        (out / "status.txt").write_text("PASS\n" if rc == 0 else "FAIL\n")
        if attached_proc is None:
            print(json.dumps(result))
        return rc
    except BaseException as exc:
        result["error"] = type(exc).__name__ + ": " + str(exc)
        finish_result()
        (out / "status.txt").write_text("FAIL " + result["error"] + "\n")
        if attached_proc is None and proc.poll() is None:
            try:
                os.killpg(proc.pid, signal.SIGTERM)
            except (ProcessLookupError, PermissionError):
                pass
            try:
                proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(proc.pid, signal.SIGKILL)
                except (ProcessLookupError, PermissionError):
                    pass
                try:
                    proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    pass
        raise
    finally:
        raw_fp.close()
        parsed_fp.close()
        proc.stdout.close()
        if stderr_fp is not None:
            stderr_fp.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=("off", "on"))
    ap.add_argument("out", type=Path)
    args = ap.parse_args()
    gate = os.environ.get("M5BR1_PRELAUNCH_GATE")
    gate_ok = bool(gate and Path(gate).is_file())
    if gate_ok and Path(gate).read_text().strip() == "PASS":
        pass
    elif gate_ok and Path(gate).suffix == ".json":
        gate_data = json.loads(Path(gate).read_text())
        gate_ok = gate_data.get("status") == "PASS"
        if gate_ok and "launch_budget" in gate_data:
            gate_ok = (gate_data.get("model_launches_consumed", 0) <
                       gate_data["launch_budget"])
    else:
        gate_ok = False
    if not gate_ok:
        raise SystemExit("STOP: M5BR1_PRELAUNCH_GATE does not name a passing model-free gate with remaining launch budget")
    if not ENGINE.is_file() or not MODEL.is_dir():
        raise SystemExit("production engine or canonical model is missing")
    if shutil.disk_usage(ROOT).free < 2 * 1024**3:
        raise SystemExit("STOP: less than 2 GiB free disk")
    raise SystemExit(run_direct(args.out.resolve(), args.mode == "on"))


if __name__ == "__main__":
    main()
