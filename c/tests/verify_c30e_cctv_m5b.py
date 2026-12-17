#!/usr/bin/env python3
"""Offline M5B bundle reconciliation; never launches an engine or debugger."""
import hashlib
import json
from pathlib import Path
import sys


def generated_from_protocol(path):
    data = path.read_bytes()
    output = bytearray()
    done = None
    pos = 0
    while pos < len(data):
        end = data.find(b"\n", pos)
        if end < 0:
            raise ValueError("unterminated protocol line")
        line = data[pos:end]
        pos = end + 1
        if line.startswith(b"DATA 1 "):
            n = int(line.split()[2])
            if pos + n >= len(data) or data[pos + n:pos + n + 1] != b"\n":
                raise ValueError("unexpected DATA framing in retained protocol log")
            output.extend(data[pos:pos + n])
            pos += n + 1
        elif line.startswith(b"DONE 1 "):
            done = line.decode("ascii")
    return bytes(output), done


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    root = Path(sys.argv[1]).resolve()
    off = json.loads((root / "off-timed-2/result.json").read_text())
    on_bytes, on_done = generated_from_protocol(root / "on-evidence/protocol.log")
    off_bytes = bytes.fromhex(off["generated_hex"])
    stderr = (root / "on-evidence/stderr.log").read_text()
    findings = {
        "qualification_status": "BLOCKED",
        "model_launches_used": 4,
        "successful_off_inference": off["exit_code"] == 0 and "DONE 1 STAT 2 " in off["done_line"],
        "successful_on_inference": on_done is not None and on_done.startswith("DONE 1 STAT 2 "),
        "output_bytes_equal": off_bytes == on_bytes,
        "off_generated_hex": off_bytes.hex(),
        "on_generated_hex": on_bytes.hex(),
        "on_done_line": on_done,
        "metal_engaged": "prefill=GPU:0/" not in stderr or "decode=GPU:0/" not in stderr,
        "gpu_submitted_prefill": 0 if "prefill=SUBMITTED:0/" in stderr else None,
        "gpu_submitted_decode": 0 if "decode=SUBMITTED:0/" in stderr else None,
        "immutable_evidence_present": (root / "on-evidence/events.bin").is_file(),
        "frozen_validator_status": "UNAVAILABLE: no immutable finalized recorder evidence was extracted",
        "timed_on_off_comparison": "UNAVAILABLE: ON timed launch reached its loading timeout; debugger ON arm excluded",
        "blockers": [
            "four-launch budget exhausted before a valid finalized-evidence extraction",
            "the successful ON inference used CPU IQ2 execution; Metal reported zero submitted GPU units",
            "LLDB extraction callback omitted import lldb during the final authorized launch",
        ],
    }
    findings["blocker_is_recorded_truthfully"] = (
        findings["successful_on_inference"] and findings["output_bytes_equal"] and
        not findings["metal_engaged"] and not findings["immutable_evidence_present"])
    (root / "offline-findings.json").write_text(json.dumps(findings, indent=2) + "\n")
    files = []
    for path in sorted(root.rglob("*")):
        if path.is_file() and path.name not in {"SHA256SUMS", "manifest.json"}:
            files.append({"path": path.relative_to(root).as_posix(),
                          "bytes": path.stat().st_size, "sha256": sha(path)})
    (root / "manifest.json").write_text(json.dumps({"files": files}, indent=2) + "\n")
    (root / "SHA256SUMS").write_text("".join(
        f"{entry['sha256']}  {entry['path']}\n" for entry in files))
    print(json.dumps(findings, indent=2))
    print("MANIFEST_FILES", len(files))
    return 0 if findings["blocker_is_recorded_truthfully"] else 1

if __name__ == "__main__":
    raise SystemExit(main())
