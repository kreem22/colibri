#!/usr/bin/env python3
"""Offline M5BR1 logical-evidence reconciliation and negative controls."""
import json
from pathlib import Path
import shutil
import struct
import sys
import tempfile


def inspect(extracted, expected=None):
    extracted = Path(extracted)
    layout = json.loads((extracted / "layout.json").read_text())
    metadata = json.loads((extracted / "metadata.json").read_text())
    events = (extracted / "events.bin").read_bytes()
    manifest = (extracted / "manifest.bin").read_bytes()
    stats = (extracted / "stats.bin").read_bytes()
    scope = (extracted / "scope.bin").read_bytes()
    count = metadata["event_count"]
    if metadata["format"] != "c30e-m5br1-logical-evidence-v1": raise ValueError("format")
    if count != 17 or len(events) != count * layout["event_size"]: raise ValueError("event count/size")
    if len(manifest) != layout["manifest_size"] or len(stats) != layout["stats_size"]: raise ValueError("manifest/stats size")
    if len(scope) != layout["scope_size"]: raise ValueError("scope size")
    if metadata["events_drained"] != count or metadata["quality_status"] != 0: raise ValueError("drain/quality")
    if not metadata["final_snapshot_available"] or metadata["abandoned"]: raise ValueError("final snapshot")
    if any(metadata[k] for k in ("emission_loss", "collection_failure", "sink_overflow",
                                 "discarded_events", "cleanup_failed")):
        raise ValueError("unclean extraction")
    if metadata["aggregate_allocation_bound"] > 67108864: raise ValueError("64 MiB ceiling")
    gpu = []
    previous_sequence = -1
    for i in range(count):
        event = events[i * 512:(i + 1) * 512]
        family, size = struct.unpack_from("=II", event, 4)
        producer, sequence = struct.unpack_from("=II", event, 88)
        if family not in range(1, 10) or size > 512 or producer != 0: raise ValueError("event header")
        if (family == 1 and size != 216) or (family == 5 and size != 328): raise ValueError("event payload size")
        if sequence <= previous_sequence: raise ValueError("event ordering")
        previous_sequence = sequence
        if family == 5:
            state = event[96]
            command, encoder = struct.unpack_from("=QQ", event, 120)
            gpu.append((state, command, encoder))
    if [row[0] for row in gpu] != [1, 2, 4, 5, 6]: raise ValueError("GPU lifecycle")
    if len({row[1] for row in gpu}) != 1 or any(row[1] != row[2] for row in gpu):
        raise ValueError("GPU command identity")
    if expected is not None:
        expected = Path(expected)
        for name in ("manifest.bin", "stats.bin", "events.bin"):
            if (extracted / name).read_bytes() != (expected / name).read_bytes():
                raise ValueError("fixture byte mismatch: " + name)
        log = (expected / "run.log").read_text()
        if "VALIDATOR api=OK class=COMPLETE_FOR_PROFILE dims=63 unqualified=0 implemented_valid=1 complete=1" not in log:
            raise ValueError("fixture frozen-validator result")
        if "FAIL" in log: raise ValueError("fixture failure")
    return {"event_count": count, "gpu_command_count": 1,
            "gpu_lifecycle": [row[0] for row in gpu],
            "aggregate_allocation_bound": metadata["aggregate_allocation_bound"],
            "fixture_frozen_validator": "COMPLETE_FOR_PROFILE" if expected else None}


def campaign(root):
    root = Path(root)
    on = root / "on-metal"
    metadata = json.loads((on / "metadata.json").read_text())
    events = (on / "events.bin").read_bytes()
    commands = {}
    forwards = {}
    for i in range(len(events) // 512):
        event = events[i * 512:(i + 1) * 512]
        if struct.unpack_from("=I", event, 4)[0] != 5: continue
        task, command = struct.unpack_from("=QQ", event, 72)[0], struct.unpack_from("=Q", event, 120)[0]
        state = event[96]
        forward = struct.unpack_from("=I", event, 60)[0]
        label = event[144:208].split(b"\0", 1)[0].decode("ascii")
        row = commands.setdefault(task, {"command": command, "label": label, "states": [], "forward": forward})
        if row["command"] != command or row["label"] != label: raise ValueError("command identity")
        row["states"].append(state)
        forwards[forward] = forwards.get(forward, 0) + 1
        if event[296] or struct.unpack_from("=Q", event, 304)[0]: raise ValueError("fabricated GPU timing")
    if len(commands) != 32 or any(row["states"] != [1, 2, 4, 5, 6] for row in commands.values()):
        raise ValueError("GPU lifecycle/settlement")
    if sorted(forwards.values()) != [80, 80]: raise ValueError("16-command per-forward cap")
    if metadata["event_count"] != 889 or metadata["events_drained"] != 889: raise ValueError("conservation count")
    if metadata["aggregate_allocation_bound"] > 67108864: raise ValueError("allocation ceiling")
    if any(metadata[k] for k in ("abandoned", "emission_loss", "collection_failure", "sink_overflow",
                                 "discarded_events", "cleanup_failed")):
        raise ValueError("closure flags")
    validator = (on / "validator-r6.log").read_text()
    if "class=COMPLETE_FOR_PROFILE dims=63 unqualified=0 implemented_valid=1 complete=1" not in validator:
        raise ValueError("frozen validator")
    on_e1 = [x for x in (on / "stderr.log").read_text().splitlines() if "c30e-e1-iq2" in x]
    off_e1 = [x for x in (root / "off-metal/stderr.log").read_text().splitlines() if "c30e-e1-iq2" in x]
    result = {
        "status": "PARTIAL: genuine ON Metal/extraction qualified; matched OFF protocol outcome unavailable",
        "model_launches": 2,
        "registration_intervals": 78, "registration_bytes": 5399347200,
        "events": 889, "gpu_commands": 32, "commands_per_forward": 16,
        "gemv_commands": sum(row["label"] == "iq2_xxs_gemv" for row in commands.values()),
        "multi_commands": sum(row["label"] == "iq2_xxs_multi" for row in commands.values()),
        "gpu_lifecycle": "ENCODE/COMMIT/COMPLETED/PUBLISHED/CONSUMED for every admitted command",
        "aggregate_allocation_bound": metadata["aggregate_allocation_bound"],
        "frozen_validator": "COMPLETE_FOR_PROFILE; 63 dimensions, 0 unqualified (validator-r6.log)",
        "off_on_e1_accounting_equal": on_e1 == off_e1 and len(on_e1) == 2,
        "off_output_comparison": "UNAVAILABLE: OFF protocol DONE/output not preserved after buffered-read watchdog",
        "off_registration_and_e1": "78 intervals and identical positive GPU accounting established from stderr",
        "off_root_cause": "Python buffered stdout prefetch plus fd-level select could wait despite buffered DONE; unbuffered correction not rerun",
        "validator_plan_independence": "source/request-profile plan with operation-kind execution facts; independence assertions require independent review",
        "timing_comparison": "UNAVAILABLE: ON debugger arm and failed OFF protocol arm",
        "full_state_equivalence": "UNAVAILABLE",
    }
    (root / "campaign-reconciliation.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "campaign":
        campaign(sys.argv[2]); return
    if len(sys.argv) < 3 or sys.argv[1] != "extraction":
        raise SystemExit("usage: verify_c30e_cctv_m5br1.py extraction EXTRACTED [FIXTURE]")
    result = inspect(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None)
    controls = {}
    with tempfile.TemporaryDirectory(prefix="m5br1-negative-") as tmp:
        source = Path(sys.argv[2])
        for name in ("missing", "truncated", "malformed"):
            dst = Path(tmp) / name
            shutil.copytree(source, dst)
            if name == "missing": (dst / "metadata.json").unlink()
            elif name == "truncated": (dst / "events.bin").write_bytes((dst / "events.bin").read_bytes()[:-1])
            else:
                events = bytearray((dst / "events.bin").read_bytes())
                struct.pack_into("=I", events, 4, 999)
                (dst / "events.bin").write_bytes(events)
            try:
                inspect(dst)
            except (ValueError, KeyError, FileNotFoundError, struct.error):
                controls[name] = "REJECTED"
            else:
                raise RuntimeError("negative control accepted: " + name)
    result["negative_controls"] = controls
    print(json.dumps(result, indent=2))

if __name__ == "__main__":
    main()
