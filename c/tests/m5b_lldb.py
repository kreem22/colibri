"""Safely export finalized evidence immediately before production release.

No inferior calls/writes occur. Pointer-containing evidence is never serialized:
only the established pointer-free manifest/stats/scope/event schema records and
explicit scalar metadata are exported. No addresses or unrestricted dumps.
"""
import json
import lldb
import os
import struct
import time


def _read(process, address, size):
    error = lldb.SBError()
    data = process.ReadMemory(address, size, error)
    if not error.Success() or len(data) != size:
        raise RuntimeError("bounded evidence ReadMemory failed (%d bytes): %s" %
                           (size, error.GetCString()))
    return data


def _u8(raw, layout, name):
    return raw[layout[name + "_offset"]]


def _u32(raw, layout, name):
    return struct.unpack_from("=I", raw, layout[name + "_offset"])[0]


def _u64(raw, layout, name):
    return struct.unpack_from("=Q", raw, layout[name + "_offset"])[0]


def dump(frame, bp_loc, extra_args, internal_dict):
    out = os.environ["M5B_OUT"]
    with open(os.path.join(out, "layout.json"), "r", encoding="utf-8") as fp:
        layout = json.load(fp)
    process = frame.GetThread().GetProcess()
    evidence = frame.FindRegister("x0").GetValueAsUnsigned()
    if not evidence:
        raise RuntimeError("release called with null evidence")
    raw = _read(process, evidence, layout["evidence_size"])
    count = struct.unpack_from("=Q", raw, layout["event_count_offset"])[0]
    events = struct.unpack_from("=Q", raw, layout["events_offset"])[0]
    if count > 965 or (count and not events):
        raise RuntimeError("implausible bounded event count or null event storage")
    event_raw = _read(process, events, count * layout["event_size"]) if count else b""
    scope_raw = raw[layout["scope_offset"]:layout["scope_offset"] + layout["scope_size"]]
    blobs = {
        "manifest.bin": raw[layout["manifest_offset"]:
                            layout["manifest_offset"] + layout["manifest_size"]],
        "stats.bin": raw[layout["stats_offset"]:
                         layout["stats_offset"] + layout["stats_size"]],
        "scope.bin": scope_raw,
        "events.bin": event_raw,
    }
    for name, data in blobs.items():
        with open(os.path.join(out, name), "wb") as fp:
            fp.write(data)
    metadata = {
        "format": "c30e-m5br1-logical-evidence-v1",
        "boundary": os.environ.get("M5B_BOUNDARY", "c30e_cctv_capture_evidence_release entry"),
        "event_count": count,
        "events_size": len(event_raw),
        "host_monotonic_ns": time.monotonic_ns(),
        "inferior_calls": 0,
        "inferior_writes": 0,
        "quality_status": _u32(raw, layout, "quality_status"),
        "events_drained": _u64(raw, layout, "events_drained"),
        "emission_attempts": _u64(raw, layout, "emission_attempts"),
        "emission_refusals": _u64(raw, layout, "emission_refusals"),
        "aggregate_allocation_bound": _u64(raw, layout, "aggregate_allocation_bound"),
        "recorder_allocation_limit": _u64(raw, layout, "recorder_allocation_limit"),
        "recorder_allocated_bytes": _u64(raw, layout, "recorder_allocated_bytes"),
        "sink_allocation_bytes": _u64(raw, layout, "sink_allocation_bytes"),
        "context_allocation_bytes": _u64(raw, layout, "context_allocation_bytes"),
        "evidence_allocation_bytes": _u64(raw, layout, "evidence_allocation_bytes"),
        "collect_calls": _u32(raw, layout, "collect_calls"),
        "cleanup_error_mask": _u32(raw, layout, "cleanup_error_mask"),
        "request_sequence": _u64(raw, layout, "request_sequence"),
        "forward_id": _u32(raw, layout, "forward_id"),
        "task_id": _u64(raw, layout, "task_id"),
    }
    for name in ("final_snapshot_available", "abandoned", "emission_loss",
                 "collection_failure", "sink_overflow", "discarded_events",
                 "cleanup_failed"):
        metadata[name] = _u8(raw, layout, name)
    rid = layout["run_id_bytes"]
    metadata["capture_id_hex"] = raw[layout["capture_id_offset"]:
                                     layout["capture_id_offset"] + rid].hex()
    metadata["snapshot_run_id_hex"] = raw[layout["snapshot_run_id_offset"]:
                                          layout["snapshot_run_id_offset"] + rid].hex()
    with open(os.path.join(out, "metadata.json"), "w", encoding="utf-8") as fp:
        json.dump(metadata, fp, indent=2)
        fp.write("\n")
    with open(os.path.join(out, "extraction.json"), "w", encoding="utf-8") as fp:
        json.dump({"boundary": metadata["boundary"], "event_count": count,
                   "events_size": len(event_raw), "serialization": metadata["format"],
                   "pointer_containing_structures_exported": False,
                   "process_addresses_exported": False,
                   "host_monotonic_ns": metadata["host_monotonic_ns"],
                   "inferior_calls": 0, "inferior_writes": 0}, fp, indent=2)
        fp.write("\n")
    with open(os.path.join(out, "extraction.status"), "w", encoding="ascii") as fp:
        fp.write("OK\n")
    print("M5B_EXTRACT events=%d events_bytes=%d serialization=logical" %
          (count, len(event_raw)))
    return False
