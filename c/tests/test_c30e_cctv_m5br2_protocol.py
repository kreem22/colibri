#!/usr/bin/env python3
"""Model-free deterministic qualification of the M5BR2 protocol driver."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import textwrap
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import run_c30e_cctv_m5b as driver

SYNTHETIC = r'''#!/usr/bin/env python3
import os
import sys
import time

scenario = os.environ["SYNTH_SCENARIO"]
out = sys.stdout.buffer
READY = b"\x01\x01READY\x01\x01\n"
HANDSHAKE = READY + b"CAPS vision=0\nSTAT 0 0.00 0.0 1.45\n"
DONE = b"DONE 1 STAT 2 0.632 0.0 1.45 12 1 decode_engine_tokens=1\n"
RESPONSE = (b"ACCEPT 1 12\nDATA 1 2\n\n\n\nDATA 1 7\n<think>\n" + DONE +
            b"EMAP 0 0 \n")

def emit(data, delay=0):
    out.write(data)
    out.flush()
    if delay:
        time.sleep(delay)

def read_request():
    header = sys.stdin.buffer.readline()
    parts = header.split()
    assert parts[:3] == [b"SUBMIT", b"1", b"0"], header
    length = int(parts[3])
    payload = sys.stdin.buffer.read(length)
    assert len(payload) == length
    assert sys.stdin.buffer.read(1) == b"\n"

if scenario == "early_eof":
    sys.exit(0)
if scenario == "delayed":
    emit(READY, 0.08)
    emit(b"CAPS vision=0\n", 0.08)
    emit(b"STAT 0 0.00 0.0 1.45\n", 0.08)
else:
    emit(HANDSHAKE)
read_request()
if scenario == "fragmented":
    for byte in RESPONSE:
        emit(bytes([byte]), 0.0005)
elif scenario == "delayed":
    for line in RESPONSE.splitlines(keepends=True):
        emit(line, 0.06)
elif scenario == "eof":
    emit(b"ACCEPT 1 12\n")
elif scenario == "truncated":
    emit(b"ACCEPT 1 12\nDATA 1 7\n<thi")
elif scenario == "malformed_length":
    emit(b"ACCEPT 1 12\nDATA 1 nope\n")
elif scenario == "negative_length":
    emit(b"ACCEPT 1 12\nDATA 1 -1\n")
elif scenario == "wrong_accept":
    emit(b"ACCEPT 2 12\n")
elif scenario == "wrong_data":
    emit(b"ACCEPT 1 12\nDATA 2 1\nx\n")
elif scenario == "wrong_done":
    emit(b"ACCEPT 1 12\nDONE 2 STAT 2 0.0 0.0 1.45 12 1\n")
elif scenario == "missing_done":
    emit(b"ACCEPT 1 12\nDATA 1 2\n\n\n\n")
    time.sleep(10)
else:
    emit(RESPONSE)
'''


def invoke(root, scenario, timeout=3):
    engine = root / "synthetic_engine.py"
    engine.write_text(SYNTHETIC)
    engine.chmod(0o755)
    driver.ENGINE = engine
    os.environ["SYNTH_SCENARIO"] = scenario
    out = root / scenario
    start = time.monotonic()
    try:
        rc = driver.run_direct(out, False, load_timeout=timeout,
                               request_timeout=timeout, exit_timeout=timeout)
        error = None
    except (RuntimeError, TimeoutError) as exc:
        rc = None
        error = exc
    elapsed = time.monotonic() - start
    return out, rc, error, elapsed


def success(root, scenario):
    out, rc, error, _ = invoke(root, scenario)
    assert error is None, (scenario, error)
    assert rc == 0, (scenario, rc)
    result = json.loads((out / "result.json").read_text())
    assert result["ready"] is True
    assert result["prompt_tokens"] == 12
    assert result["generated_token_count"] == 2
    assert result["generated_hex"] == "0a0a3c7468696e6b3e"
    assert result["done_line"].startswith("DONE 1 STAT 2 ")
    raw = (out / "protocol.raw").read_bytes()
    assert raw.startswith(b"\x01\x01READY\x01\x01\nCAPS vision=0\nSTAT ")
    assert b"ACCEPT 1 12\nDATA 1 2\n\n\n\nDATA 1 7\n<think>\nDONE 1 STAT 2 " in raw
    assert raw.endswith(b"EMAP 0 0 \n")
    parsed = (out / "protocol.jsonl").read_text()
    assert "READY" in parsed and "STAT " in parsed and "ACCEPT 1 12" in parsed
    assert parsed.count("DATA_PAYLOAD_HEX") == 2
    assert (out / "status.txt").read_text() == "PASS\n"


def failure(root, scenario, expected):
    out, rc, error, elapsed = invoke(root, scenario, timeout=0.6)
    assert rc is None and error is not None, (scenario, rc, error)
    assert expected in str(error), (scenario, str(error))
    assert (out / "protocol.raw").is_file()
    assert (out / "protocol.jsonl").is_file()
    if scenario != "early_eof":
        assert (out / "protocol.raw").stat().st_size > 0
        assert (out / "protocol.jsonl").stat().st_size > 0
    result = json.loads((out / "result.json").read_text())
    assert expected in result["error"]
    assert (out / "status.txt").read_text().startswith("FAIL ")
    if scenario == "missing_done":
        assert elapsed < 5, elapsed


def campaign(root):
    for scenario in ("coalesced", "fragmented", "delayed"):
        success(root, scenario)
        print("PASS", scenario)
    cases = {
        "early_eof": "EOF",
        "eof": "EOF",
        "truncated": "EOF",
        "malformed_length": "malformed DATA length",
        "negative_length": "negative DATA length",
        "wrong_accept": "unexpected request identity",
        "wrong_data": "unexpected request identity",
        "wrong_done": "unexpected request identity",
        "missing_done": "protocol deadline exceeded",
    }
    for scenario, expected in cases.items():
        failure(root, scenario, expected)
        print("PASS", scenario, "rejected:", expected)


def main():
    started = time.monotonic()
    evidence = os.environ.get("M5BR2_PROTOCOL_EVIDENCE")
    if evidence:
        root = Path(evidence).resolve()
        root.mkdir(parents=True, exist_ok=False)
        campaign(root)
    else:
        with tempfile.TemporaryDirectory(prefix="m5br2-protocol-") as tmp:
            campaign(Path(tmp))
    print("M5BR2_PROTOCOL_CONTROLS_PASS cases=12 elapsed_seconds=%.3f" %
          (time.monotonic() - started))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
