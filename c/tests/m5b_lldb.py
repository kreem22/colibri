"""Read finalized M5B evidence in LLDB immediately before production release.

No inferior function calls, writes, allocation, or event construction are used.
The production engine has already completed its request and served stdin EOF.
"""
import json
import lldb
import os
import struct
import time


def _read(process, address, size):
    error = lldb.SBError()  # noqa: F821 - provided by LLDB
    data = process.ReadMemory(address, size, error)
    if not error.Success() or len(data) != size:
        raise RuntimeError("ReadMemory failed at %#x (%d): %s" %
                           (address, size, error.GetCString()))
    return data


def dump(frame, bp_loc, extra_args, internal_dict):
    out = os.environ["M5B_OUT"]
    layout = json.load(open(os.path.join(out, "layout.json"), "r", encoding="utf-8"))
    process = frame.GetThread().GetProcess()
    evidence = frame.FindRegister("x0").GetValueAsUnsigned()
    if not evidence:
        raise RuntimeError("release called with null evidence")
    raw = _read(process, evidence, layout["evidence_size"])
    count = struct.unpack_from("=Q", raw, layout["event_count_offset"])[0]
    events = struct.unpack_from("=Q", raw, layout["events_offset"])[0]
    if count > 965 or (count and not events):
        raise RuntimeError("implausible event count/pointer: %d/%#x" % (count, events))
    event_raw = _read(process, events, count * layout["event_size"]) if count else b""
    blobs = {
        "evidence.bin": raw,
        "manifest.bin": raw[layout["manifest_offset"]:
                            layout["manifest_offset"] + layout["manifest_size"]],
        "stats.bin": raw[layout["stats_offset"]:
                         layout["stats_offset"] + layout["stats_size"]],
        "events.bin": event_raw,
    }
    for name, data in blobs.items():
        with open(os.path.join(out, name), "wb") as fp:
            fp.write(data)
    with open(os.path.join(out, "extraction.json"), "w", encoding="utf-8") as fp:
        json.dump({"boundary": "c30e_cctv_capture_evidence_release entry",
                   "register": "x0", "event_count": count,
                   "evidence_size": len(raw), "events_size": len(event_raw),
                   "host_monotonic_ns": time.monotonic_ns(),
                   "inferior_calls": 0, "inferior_writes": 0}, fp, indent=2)
        fp.write("\n")
    with open(os.path.join(out, "extraction.status"), "w", encoding="ascii") as fp:
        fp.write("OK\n")
    print("M5B_EXTRACT events=%d evidence_bytes=%d events_bytes=%d" %
          (count, len(raw), len(event_raw)))
    return False
