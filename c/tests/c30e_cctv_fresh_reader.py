#!/usr/bin/env python3
"""E3B1BR1 bounded fresh-evidence reader (test-side tooling).

Reuses the accepted CCTV architecture and the FROZEN validator
(`c/c30e_cctv_validator.c`, unmodified). Reads fresh observer-ON
finalized-evidence extraction directories for both CPU and Metal profiles.

Expectation authority (E3B1BR1 §3), kept strictly separate:

  * Source/profile expectations - independently established and cited in
    `SOURCE_EXPECTATIONS`; applied to every fresh binding.
  * Runtime-dependent observed execution facts (event counts, GPU command
    counts, routes, task identities) - recorded under `observations`,
    never prescribed and never used as expectations.
  * Unknown facts - remain unavailable/INDETERMINATE; nothing is inferred
    from the footage being validated.

Historical obligations are preserved on their accepted path:
`e3b1a_production_adapter.bind_observer_evidence` keeps validating the
889-event/32-chain FIXTURE_REPLAY profile and rejects fresh manifests;
this module validates fresh evidence only and rejects replay manifests.
Expected event counts, GPU command counts, expert-route ordering and task
identities are NOT prescribed here: they are not independently predictable
for a fresh run. CPU footage is not required to contain GPU commands, and
Metal-requested footage does not automatically establish GPU participation
(that authority remains the accepted E1 accounting interpretation).

This module never launches a model, never creates a production process and
never modifies protected components.
"""
from __future__ import annotations

import hashlib
import hmac
import json
import re
import struct
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]

FRESH_READER_SCHEMA = "c30e.e3b1br1.fresh-evidence/1"
FRESH_MANIFEST_ROLE = "FRESH_LOCAL_EXTRACTION"

# E3B1BR2 F02 — production-extraction provenance.
#
# A fresh production observation binds ONLY to the actual supervised attempt
# that produced it. Preparation (before process creation) writes a provenance
# record binding the attempt identity to the attempt-isolated extraction
# directory (device/inode) and to an HMAC nonce under the campaign key, and
# binds the nonce into the release-boundary string via M5B_BOUNDARY, which the
# accepted extraction mechanism (c/tests/m5b_lldb.py) copies verbatim into
# metadata.json["boundary"]. Sealing is single-use per attempt: the sealed
# manifest digest and attempt identity are recorded in the provenance record,
# so the same extraction directory can never be sealed under a second,
# different attempt identity, and stale/historical/synthetic footage (missing,
# mismatched or unsealed provenance) never qualifies as a fresh production
# observation. Legitimate bounded synthetic controls remain qualifyable only
# under the explicit FIXTURE_CONTROL authority, and are labelled as such.
EXTRACTION_PROVENANCE_SCHEMA = "c30e.e3b1br2.extraction-provenance/1"
FIXTURE_AUTHORITY = "FIXTURE_CONTROL"
PROVENANCE_BOUNDARY_PREFIX = "c30e_cctv_capture_evidence_release entry attempt="
NONCE_RE = re.compile(r"^[0-9a-f]{64}$")

# E3B1BR2R1 F02: the nonce derivation is owned here - the provenance schema
# owner - so preparation (e3b1br2_observation_connection.make_provenance_nonce)
# and verification share ONE single source. A nonce is authentic ONLY when it
# re-derives under the trusted campaign authority key; format and self-consistent
# metadata confer no authenticity (the independent review's fabricated-provenance
# reproduction is refused by this authentication).
PROVENANCE_PURPOSE = "c30e.e3b1br2.extraction-provenance/1"


def derive_provenance_nonce(key, *, campaign_id, arm_id, request_id,
                            extraction_dir) -> str:
    """HMAC-SHA256 nonce binding the attempt identity to the extraction
    directory under the campaign authority key."""
    payload = {"purpose": PROVENANCE_PURPOSE, "campaign_id": campaign_id,
               "arm_id": arm_id, "request_id": request_id,
               "extraction_dir": str(Path(extraction_dir).resolve())}
    return hmac.new(bytes(key), canonical_json(payload),
                    hashlib.sha256).hexdigest()


def expected_release_boundary(identity, nonce):
    """The exact release-boundary string a genuine attempt extraction carries."""
    return (f"{PROVENANCE_BOUNDARY_PREFIX}"
            f"{identity['campaign_id']}/{identity['arm_id']}/"
            f"{identity['request_id']} nonce={nonce}")


def verify_extraction_provenance(root, identity, provenance_path,
                                 extraction_manifest_sha256, *,
                                 provenance_key=None):
    """Re-read and reconcile the attempt-bound provenance record (F02).

    Returns (None, None) on success or (None, reason) on refusal. Nothing
    here trusts caller-supplied labels: the record, the directory identity,
    the release-boundary string inside the sealed metadata and the single-use
    seal marker are all re-read from disk.

    E3B1BR2R1 F02: the nonce is authenticated against the trusted campaign
    authority - it must re-derive under the supplied campaign key. A
    fabricated record with an arbitrary 64-hex nonce and fully matching
    metadata is self-consistent by construction; only the HMAC distinguishes
    genuine preparation from fabrication, so a missing or foreign key refuses.
    """
    try:
        record = json.loads(Path(provenance_path).read_text())
    except (OSError, json.JSONDecodeError, UnicodeDecodeError):
        return None, "extraction provenance record unreadable"
    if not isinstance(record, dict) or record.get("schema") != EXTRACTION_PROVENANCE_SCHEMA:
        return None, "extraction provenance schema invalid"
    for key in ("campaign_id", "arm_id", "request_id"):
        if record.get(key) != identity.get(key):
            return None, f"extraction provenance {key} does not match the supervised attempt"
    nonce = record.get("nonce")
    if not isinstance(nonce, str) or not NONCE_RE.fullmatch(nonce):
        return None, "extraction provenance nonce malformed"
    # E3B1BR2R1 F02: authenticate the nonce under the campaign authority key
    # BEFORE any other reconciliation. A fabricated record can satisfy every
    # structural field below (directory identity, boundary, seal, mtimes), so
    # the HMAC is the only discriminator between genuine preparation and
    # fabrication; format and metadata consistency confer no authenticity.
    if provenance_key is None:
        return None, "extraction provenance authentication key required"
    expected_nonce = derive_provenance_nonce(
        provenance_key, campaign_id=identity.get("campaign_id"),
        arm_id=identity.get("arm_id"), request_id=identity.get("request_id"),
        extraction_dir=root)
    if not hmac.compare_digest(expected_nonce, nonce):
        return None, ("extraction provenance nonce is not authenticated under the "
                      "campaign authority (fabricated or foreign-key nonce refused)")
    declared_dir = record.get("extraction_dir")
    if not isinstance(declared_dir, str) or Path(declared_dir).resolve() != Path(root).resolve():
        return None, "extraction provenance directory mismatch"
    try:
        stat = Path(root).stat()
    except OSError:
        return None, "extraction provenance directory stat failed"
    if record.get("dir_dev") != stat.st_dev or record.get("dir_ino") != stat.st_ino:
        return None, "extraction provenance directory identity mismatch"
    prepared_at = record.get("prepared_at_wall_ns")
    if type(prepared_at) is not int or prepared_at <= 0:
        return None, "extraction provenance preparation time invalid"
    try:
        meta = json.loads((Path(root) / "metadata.json").read_text())
    except (OSError, json.JSONDecodeError, UnicodeDecodeError):
        return None, "extraction metadata unreadable for provenance"
    if meta.get("boundary") != expected_release_boundary(identity, nonce):
        return None, ("release boundary does not carry this attempt's provenance "
                      "nonce (stale, historical or cross-attempt extraction)")
    if record.get("sealed_manifest_sha256") != extraction_manifest_sha256:
        return None, "extraction provenance not sealed with this manifest digest"
    if record.get("sealed_attempt_id") != identity.get("attempt_id"):
        return None, ("extraction provenance sealed under a different attempt "
                      "identity (cross-attempt reuse refused)")
    for name in EXTRACTION_FILES:
        try:
            mtime = (Path(root) / name).stat().st_mtime_ns
        except OSError:
            return None, f"extraction artifact stat failed: {name}"
        if mtime < prepared_at:
            return None, f"extraction artifact predates attempt preparation: {name}"
    return None, None

# ---------------------------------------------------------------------------
# Source-cited bounds (independent expectations; NOT derived from footage)
# ---------------------------------------------------------------------------
# C30E_CCTV_MAX_EVENT_SIZE, c/c30e_cctv_observer.h:145
EVENT_RECORD_BYTES = 512
# Accepted extraction bound: c/tests/m5b_lldb.py refuses count > 965; the
# authorized allocation plan is 805 CPU + 160 GPU = 965
# (c/c30e_cctv_capture.h:424-426).
MAX_EVENTS = 965
# C30E_CCTV_DEFAULT_BYTE_BUDGET, c/c30e_cctv_observer.h:152; also the
# diagnostic capture ceiling retained by the E3 contract.
ALLOCATION_CEILING_BYTES = 64 * 1024 * 1024
# C30E_GPU_CAP_MAX and C30E_GPU_EVENTS_MAX, c/c30e_cctv_capture.h:338-339
# (16 commands per eligible forward, two forwards, 5 events per command).
GPU_COMMANDS_PER_FORWARD_MAX = 16
GPU_FORWARDS_MAX = 2
GPU_EVENTS_MAX = 160
GPU_COMMANDS_TOTAL_MAX = GPU_COMMANDS_PER_FORWARD_MAX * GPU_FORWARDS_MAX  # capacity bound
# c30e_event_family, c/c30e_cctv_observer.h:108-110
EVENT_FAMILY_MIN, EVENT_FAMILY_MAX = 1, 9
FAMILY_TASK, FAMILY_GPU = 1, 5
# c30e_gpu_state / c30e_task_state enumerations, c/c30e_cctv_observer.h
GPU_STATES_VALID = set(range(1, 10))
TASK_STATES_VALID = set(range(1, 12))
# Single accepted CCTV producer (qwen36.c registers one CCTV producer; the
# historical reader expects producer_id 0 and registry_slots == 1).
SINGLE_PRODUCER_ID = 0
# Host record sizes of the accepted extraction ABI (verified by the accepted
# extraction verifier c/tests/verify_c30e_cctv_m5br1.py:38 and the committed
# fixtures). The frozen validator re-checks record sizes per family.
TASK_EVENT_SIZE = 216
GPU_EVENT_SIZE = 328

# Event header byte offsets of the accepted extraction ABI (cross-checked
# against the committed M5BR1/M5BR2 fixtures).
OFF_EVENT_FAMILY = 4
OFF_EVENT_SIZE = 8
OFF_RUN_ID = 28
OFF_REQUEST_ID = 44
OFF_FORWARD_ID = 60
OFF_TASK_ID = 72
OFF_PARENT_TASK_ID = 80
OFF_PRODUCER_ID = 88
OFF_PRODUCER_SEQ = 92
OFF_STATE = 96
OFF_GPU_COMMAND_ID = 120
OFF_GPU_ENCODER_ID = 128
MANIFEST_RUN_ID_OFFSET = 68

# c30e_cctv_stats field order, c/c30e_cctv_observer.h:294-322
STATS_FIELDS = (
    "attempted", "accepted", "committed", "abandoned", "outstanding",
    "dropped_capacity", "dropped_retired", "dropped_shutdown",
    "dropped_conflict", "dropped_invalid", "dropped_admission",
    "dropped_allocation", "collected", "lost", "pending",
    "registrations", "registrations_attempted", "drop_epoch",
    "owner_violations", "shutdown_refusals",
)
# Conservation equations, c/c30e_cctv_observer.h:324-327 (source-cited).
STATS_EQUATIONS = (
    ("E1_attempted", lambda s: s["attempted"],
     lambda s: s["accepted"] + s["dropped_capacity"] + s["dropped_retired"]
     + s["dropped_shutdown"] + s["dropped_conflict"] + s["dropped_invalid"]),
    ("E2_accepted", lambda s: s["accepted"],
     lambda s: s["committed"] + s["abandoned"] + s["outstanding"]),
    ("E3_committed", lambda s: s["committed"],
     lambda s: s["collected"] + s["lost"] + s["pending"]),
    ("E4_registrations", lambda s: s["registrations_attempted"],
     lambda s: s["registrations"] + s["dropped_admission"]),
)
UNCLEAN_METADATA_FIELDS = (
    "quality_status", "abandoned", "emission_loss", "collection_failure",
    "sink_overflow", "discarded_events", "cleanup_failed", "cleanup_error_mask",
    "emission_refusals", "inferior_calls", "inferior_writes",
)
EXTRACTION_FILES = ("layout.json", "metadata.json", "manifest.bin", "stats.bin",
                    "scope.bin", "events.bin", "extraction.status")
ARTIFACT_MAX_BYTES = 1024 * 1024
METADATA_FORMAT = "c30e-m5br1-logical-evidence-v1"

# CPU-profile rule citation: GPU camera observation requires the runtime
# opt-in C30E_CCTV_METAL == "1" (qwen36.c:9323-9330); without it the
# exclusion Q36_CCTV_GPU_EXCL_NO_OPTIN applies (qwen36.c:9298) and no GPU
# command family can be emitted. The canonical CPU arm environment sets
# C30E_CCTV_METAL=0 (c/tests/e3b0_campaign.py:243). Therefore CPU-profile
# footage must contain zero family-5 events; this is a source/profile
# expectation, not a historical constant.
CPU_PROFILE = "CPU_ONLY"
METAL_PROFILE = "METAL_REQUESTED"


def _digest(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()


def sha256_file(path) -> str:
    return _digest(Path(path).read_bytes())


def canonical_json(obj) -> bytes:
    return json.dumps(obj, sort_keys=True, separators=(",", ":")).encode()


# ---------------------------------------------------------------------------
# Bounded model-free test fixture writer (controls and stand-ins ONLY)
# ---------------------------------------------------------------------------
# The writer produces small, deterministic, structurally valid extraction
# directories for reader qualification. It is explicitly NOT production
# footage: every fixture it writes is labelled as a synthetic control in
# metadata.json and must never be published as computational evidence.

def write_bounded_test_fixture(directory, *, compute, gpu_command_count=0,
                               scenario="synthetic", seed=b"e3b1br1-control",
                               corrupt=None):
    """Write a bounded synthetic extraction directory. Returns observations.

    `corrupt` applies named control corruptions after sealing the artifact
    bytes (used only by reader negative controls): "gpu_in_cpu",
    "command_cap_exceeded", "forward_cap_exceeded", "sequence_break",
    "run_id_break", "stats_loss", "stats_unsettled", "stats_drop",
    "allocation_overflow", "metadata_request_break", "event_size_break",
    "producer_break".
    """
    if compute not in (CPU_PROFILE, METAL_PROFILE):
        raise ValueError("compute profile required")
    if gpu_command_count < 0 or gpu_command_count > GPU_COMMANDS_TOTAL_MAX + 1:
        raise ValueError("gpu_command_count outside control domain")
    if compute == CPU_PROFILE and gpu_command_count:
        gpu_command_count = 0  # CPU controls never carry GPU chains
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)

    run_id = _digest(seed + b"-run")[:32]
    request_id = _digest(seed + b"-request")[:32]
    capture_id = _digest(seed + b"-capture")[:32]

    events = bytearray()
    timestamps = []
    seq = 0

    def emit(family, task, parent, state, forward=2, size=None,
             command=0, encoder=0):
        nonlocal seq
        if size is None:
            size = TASK_EVENT_SIZE if family == FAMILY_TASK else GPU_EVENT_SIZE
        record = bytearray(EVENT_RECORD_BYTES)
        struct.pack_into("=I", record, 0, 1)                 # schema_version
        struct.pack_into("=I", record, OFF_EVENT_FAMILY, family)
        struct.pack_into("=I", record, OFF_EVENT_SIZE, size)
        ts = 10**15 + seq * 10**6
        struct.pack_into("=Q", record, 16, ts)               # timestamp_ns
        record[24] = 1                                       # clock_domain
        record[25] = 1                                       # observation_grade
        record[26] = 1                                       # validity_flags
        record[28:44] = bytes.fromhex(run_id)
        record[44:60] = bytes.fromhex(request_id)
        struct.pack_into("=I", record, OFF_FORWARD_ID, forward)
        struct.pack_into("=Q", record, OFF_TASK_ID, task)
        struct.pack_into("=Q", record, OFF_PARENT_TASK_ID, parent)
        struct.pack_into("=I", record, OFF_PRODUCER_ID, SINGLE_PRODUCER_ID)
        struct.pack_into("=I", record, OFF_PRODUCER_SEQ, seq)
        if family == FAMILY_TASK:
            record[OFF_STATE] = state
            struct.pack_into("=Q", record, 104, 1)           # work_units
            struct.pack_into("=Q", record, 112, 1)           # work_rows
            struct.pack_into("=Q", record, 120, 1000)        # elapsed_ns
            struct.pack_into("=Q", record, 128, 500)         # scheduled_cpu_ns
            symbol = b"c30e_synthetic_control"
            record[152:152 + len(symbol)] = symbol
        else:
            record[OFF_STATE] = state
            struct.pack_into("=Q", record, 104, 1)           # device_id
            struct.pack_into("=Q", record, 112, 1)           # queue_id
            struct.pack_into("=Q", record, OFF_GPU_COMMAND_ID, command)
            struct.pack_into("=Q", record, OFF_GPU_ENCODER_ID, encoder)
            struct.pack_into("=Q", record, 136, 1)           # dispatch_id
            label = b"synthetic_control"
            record[144:144 + len(label)] = label
            # Host/GPU stage timestamps stay zero: gpu_time_valid=0 and
            # clock_error_ns=0 (unavailable, never fabricated - the accepted
            # fixtures carry the same convention).
        events.extend(record)
        timestamps.append(ts)
        seq += 1
        return seq - 1

    # Request lifecycle (task 3), forward (4), layer (5), MoE (6): the
    # accepted nesting convention of the committed model-free fixture.
    emit(FAMILY_TASK, 3, 0, 1)    # CREATED
    emit(FAMILY_TASK, 3, 0, 4)    # BEGIN
    emit(FAMILY_TASK, 4, 3, 4)    # forward BEGIN
    emit(FAMILY_TASK, 5, 4, 4)    # layer BEGIN
    emit(FAMILY_TASK, 6, 5, 4)    # MoE BEGIN
    # GPU command chains under the MoE envelope (Metal controls only).
    gpu_tasks = []
    for i in range(gpu_command_count):
        task = 7 + i
        gpu_tasks.append(task)
        emit(FAMILY_GPU, task, 6, 1, command=1 + i, encoder=1 + i)
        emit(FAMILY_GPU, task, 6, 2, command=1 + i, encoder=1 + i)
        emit(FAMILY_GPU, task, 6, 4, command=1 + i, encoder=1 + i)
        emit(FAMILY_GPU, task, 6, 5, command=1 + i, encoder=1 + i)
        emit(FAMILY_GPU, task, 6, 6, command=1 + i, encoder=1 + i)
    # Unwind (innermost first): MoE, layer, forward, request.
    emit(FAMILY_TASK, 6, 5, 5)
    emit(FAMILY_TASK, 6, 5, 6)
    emit(FAMILY_TASK, 5, 4, 5)
    emit(FAMILY_TASK, 5, 4, 6)
    emit(FAMILY_TASK, 4, 3, 5)
    emit(FAMILY_TASK, 4, 3, 6)
    emit(FAMILY_TASK, 3, 0, 6)

    count = len(events) // EVENT_RECORD_BYTES
    stats = dict.fromkeys(STATS_FIELDS, 0)
    stats.update({"attempted": count, "accepted": count, "committed": count,
                  "collected": count, "registrations": 1,
                  "registrations_attempted": 1})

    # Control corruptions (negative controls only).
    if corrupt == "sequence_break":
        struct.pack_into("=I", events, 4 * EVENT_RECORD_BYTES + OFF_PRODUCER_SEQ, 99)
    elif corrupt == "run_id_break":
        events[OFF_RUN_ID] ^= 0xFF
    elif corrupt == "event_size_break":
        struct.pack_into("=I", events, OFF_EVENT_SIZE, 217)
    elif corrupt == "producer_break":
        struct.pack_into("=I", events, OFF_PRODUCER_ID, 1)
    elif corrupt == "gpu_in_cpu":
        # Inject one GPU-family event into CPU-profile footage.
        emit(FAMILY_GPU, 99, 6, 1, command=99, encoder=99)
        count = len(events) // EVENT_RECORD_BYTES
        stats.update({"attempted": count, "accepted": count,
                      "committed": count, "collected": count})
    elif corrupt == "command_cap_exceeded":
        # Exceed the 16-command per-forward capacity bound.
        for i in range(GPU_COMMANDS_PER_FORWARD_MAX + 1 - gpu_command_count):
            task = 7 + gpu_command_count + i
            for state in (1, 2, 4, 5, 6):
                emit(FAMILY_GPU, task, 6, state,
                     command=1 + gpu_command_count + i,
                     encoder=1 + gpu_command_count + i)
        count = len(events) // EVENT_RECORD_BYTES
        stats.update({"attempted": count, "accepted": count,
                      "committed": count, "collected": count})
    elif corrupt == "forward_cap_exceeded":
        # Exceed the accepted two-forward bound while staying within the
        # per-forward and total capacity bounds (so the forward bound is the
        # specific violation under test): three distinct forwards, one
        # command each.
        for i in range(3):
            task = 7 + gpu_command_count + i
            forward = 2 + i
            for state in (1, 2, 4, 5, 6):
                emit(FAMILY_GPU, task, 6, state, forward=forward,
                     command=1 + gpu_command_count + i,
                     encoder=1 + gpu_command_count + i)
        count = len(events) // EVENT_RECORD_BYTES
        stats.update({"attempted": count, "accepted": count,
                      "committed": count, "collected": count})
    elif corrupt == "stats_loss":
        stats["lost"] = 1
        stats["committed"] = count - 1
        stats["attempted"] = count - 1
        stats["accepted"] = count - 1
    elif corrupt == "stats_unsettled":
        stats["outstanding"] = 1
        stats["accepted"] = count + 1
        stats["attempted"] = count + 1
    elif corrupt == "stats_drop":
        stats["dropped_capacity"] = 1
        stats["attempted"] = count + 1
        stats["accepted"] = count + 1

    stats_blob = struct.pack("=20Q", *[stats[name] for name in STATS_FIELDS])
    allocation = 1581712  # same component scale as the committed fixture
    components = {"recorder_allocation_limit": 1048576, "recorder_allocated_bytes": 524432,
                  "sink_allocation_bytes": 523776,
                  "context_allocation_bytes": 8864, "evidence_allocation_bytes": 496}
    if corrupt == "allocation_overflow":
        allocation = ALLOCATION_CEILING_BYTES + 1
    metadata = {
        "format": METADATA_FORMAT,
        "boundary": "E3B1BR1 bounded synthetic test fixture (model-free control; never production footage)",
        "event_count": count,
        "events_size": len(events),
        "host_monotonic_ns": timestamps[0] if timestamps else 0,
        "inferior_calls": 0, "inferior_writes": 0, "quality_status": 0,
        "events_drained": count, "emission_attempts": count, "emission_refusals": 0,
        "aggregate_allocation_bound": allocation,
        **components,
        "collect_calls": 1, "cleanup_error_mask": 0, "request_sequence": 1,
        "forward_id": 2, "task_id": 3, "final_snapshot_available": 1,
        "abandoned": 0, "emission_loss": 0, "collection_failure": 0,
        "sink_overflow": 0, "discarded_events": 0, "cleanup_failed": 0,
        "capture_id_hex": capture_id, "snapshot_run_id_hex": run_id,
    }
    if corrupt == "metadata_request_break":
        metadata["request_sequence"] = 2
    manifest = bytearray(EVENT_RECORD_BYTES)
    struct.pack_into("=I", manifest, 0, 1)
    manifest[4:68] = b"c30e-cctv/v1".ljust(64, b"\0")
    manifest[MANIFEST_RUN_ID_OFFSET:MANIFEST_RUN_ID_OFFSET + 16] = bytes.fromhex(run_id)
    manifest[84] = 1                                          # active_tier
    struct.pack_into("=I", manifest, 88, 1024)                # ring_capacity
    struct.pack_into("=I", manifest, 92, 1)                   # registry_slots
    struct.pack_into("=Q", manifest, 96, 1024)                # buffer_capacity_events
    struct.pack_into("=Q", manifest, 104, 524432)             # buffer_capacity_bytes
    struct.pack_into("=Q", manifest, 112, 1048576)            # byte_budget
    layout = {
        "evidence_size": 496, "event_size": EVENT_RECORD_BYTES,
        "manifest_size": 120, "stats_size": 160, "scope_size": 36,
        "run_id_bytes": 16,
    }
    (directory / "events.bin").write_bytes(bytes(events))
    (directory / "manifest.bin").write_bytes(bytes(manifest[:120]))
    (directory / "stats.bin").write_bytes(stats_blob)
    (directory / "scope.bin").write_bytes(bytes(36))
    (directory / "metadata.json").write_text(json.dumps(metadata, indent=2) + "\n")
    (directory / "layout.json").write_text(json.dumps(layout, indent=2) + "\n")
    (directory / "extraction.status").write_text("OK\n")
    return {"scenario": scenario, "compute": compute, "event_count": count,
            "gpu_command_count": gpu_command_count, "synthetic": True}


# ---------------------------------------------------------------------------
# Frozen validator wrapper (compiles the test-side wrapper; the frozen
# validator itself is never modified)
# ---------------------------------------------------------------------------
_WRAPPER_BUILD = None


def compile_fresh_validator():
    global _WRAPPER_BUILD
    if _WRAPPER_BUILD is None:
        _WRAPPER_BUILD = tempfile.TemporaryDirectory(prefix="e3b1br1-fresh-validator-")
        executable = Path(_WRAPPER_BUILD.name) / "validate_fresh"
        subprocess.run(["clang", "-std=c11", "-O1", "-Ic",
                        str(HERE / "validate_c30e_cctv_fresh.c"),
                        str(REPO / "c/c30e_cctv_validator.c"), "-o", str(executable)],
                       cwd=REPO, capture_output=True, check=True, timeout=60)
    return Path(_WRAPPER_BUILD.name) / "validate_fresh"


def run_frozen_validator(directory, timeout=15):
    """Execute the frozen implementation; never trust a supplied log."""
    result = subprocess.run([str(compile_fresh_validator()), str(directory)],
                            capture_output=True, text=True, timeout=timeout)
    return result


# ---------------------------------------------------------------------------
# Fresh binding
# ---------------------------------------------------------------------------
def _fail(reason, **extra):
    return {"bound": False, "reason": reason, **extra}


def structural_checks(directory, identity, compute):
    """Run the bounded structural reconciliation. Returns (observations, error).

    Every check is either a source-cited invariant or an identity/consistency
    reconciliation between the sealed artifacts. No historical event count,
    GPU command count, route order or task identity is prescribed.
    """
    root = Path(directory)
    observations = {"compute_profile": compute}
    for name in EXTRACTION_FILES:
        blob = root / name
        if not blob.is_file():
            return observations, f"missing extraction artifact: {name}"
        if blob.is_symlink() or blob.stat().st_size > ARTIFACT_MAX_BYTES:
            return observations, f"artifact bound violated: {name}"
    if (root / "extraction.status").read_text().strip() != "OK":
        return observations, "extraction status not OK"
    try:
        meta = json.loads((root / "metadata.json").read_text())
        layout = json.loads((root / "layout.json").read_text())
    except (json.JSONDecodeError, UnicodeDecodeError) as exc:
        return observations, f"metadata/layout unreadable: {type(exc).__name__}"
    if meta.get("format") != METADATA_FORMAT:
        return observations, "metadata format unsupported"
    # Identity binding: the request identity of the supervised attempt.
    if type(meta.get("request_sequence")) is not int or meta["request_sequence"] != identity["request_id"]:
        return observations, "request identity mismatch"
    # Bounded clean-run reconciliation (counts are observed, never prescribed).
    count = meta.get("event_count")
    if type(count) is not int or not 0 < count <= MAX_EVENTS:
        return observations, "event count outside accepted bound"
    for name in ("events_drained", "emission_attempts"):
        if type(meta.get(name)) is not int or meta[name] != count:
            return observations, f"{name} does not reconcile with event_count"
    if type(meta.get("events_size")) is not int or meta["events_size"] != count * EVENT_RECORD_BYTES:
        return observations, "events_size does not reconcile"
    if type(meta.get("final_snapshot_available")) is not int or meta["final_snapshot_available"] != 1:
        return observations, "final snapshot unavailable"
    for name in UNCLEAN_METADATA_FIELDS:
        if type(meta.get(name)) is not int or meta[name] != 0:
            return observations, f"unclean extraction: {name}"
    if type(meta.get("collect_calls")) is not int or (count and meta["collect_calls"] < 1):
        return observations, "collect_calls inconsistent"
    # Allocation bounds (source ceiling; components must reconcile).
    # E3B1BR2 F03: source-defined component limits, cited to the capture
    # implementation (c/c30e_cctv_capture.c):
    #   :373-378  total = recorder_byte_budget + sink_bytes
    #             + sizeof(c30e_cctv_capture) + sizeof(c30e_cctv_evidence)
    #             and total <= cfg.byte_budget <= 64 MiB
    #             (C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX, c30e_cctv_capture.h:24)
    #   :344-347  cfg.recorder_byte_budget > 0 and <= cfg.byte_budget
    #   :354-356  sink_bytes = sink_capacity * sizeof(c30e_cctv_event),
    #             i.e. a whole multiple of the 512-byte event record
    #   :722      evidence.recorder_allocation_limit = cfg.recorder_byte_budget
    #   :723      evidence.recorder_allocated_bytes = manifest.buffer_capacity_bytes
    #             (the recorder-private buffer must fit its sub-budget; the
    #             accepted M5A live fixture asserts the same invariant,
    #             c/tests/test_qwen36_cctv_m5a_live.c:273)
    #   :726      evidence.evidence_allocation_bytes = sizeof(*evidence),
    #             the same value the extraction layout reports as evidence_size
    allocation = meta.get("aggregate_allocation_bound")
    if type(allocation) is not int or not 0 < allocation <= ALLOCATION_CEILING_BYTES:
        return observations, "allocation bound violated"
    for name in ("recorder_allocated_bytes", "sink_allocation_bytes",
                 "context_allocation_bytes", "evidence_allocation_bytes",
                 "recorder_allocation_limit"):
        if type(meta.get(name)) is not int or not 0 <= meta[name] <= allocation:
            return observations, f"allocation component out of domain: {name}"
    if sum(meta[n] for n in ("recorder_allocation_limit", "sink_allocation_bytes",
                             "context_allocation_bytes", "evidence_allocation_bytes")) != allocation:
        return observations, "allocation aggregate does not reconcile"
    limit = meta["recorder_allocation_limit"]
    if limit <= 0:
        return observations, "recorder allocation limit is zero (source requires > 0)"
    if meta["recorder_allocated_bytes"] > limit:
        return observations, ("recorder allocated bytes exceed the recorder-private "
                              "allocation limit")
    if meta["sink_allocation_bytes"] % EVENT_RECORD_BYTES != 0:
        return observations, "sink allocation is not a multiple of the event record size"
    if meta["evidence_allocation_bytes"] != layout.get("evidence_size"):
        return observations, ("evidence allocation does not reconcile with the "
                              "extraction layout evidence_size")
    # Blob layout against the accepted extraction sizes.
    blobs = {}
    for name in ("events", "manifest", "stats", "scope"):
        data = (root / f"{name}.bin").read_bytes()
        blobs[name] = data
    if len(blobs["manifest"]) != layout.get("manifest_size") or layout.get("manifest_size") != 120:
        return observations, "manifest blob layout violated"
    if len(blobs["stats"]) != layout.get("stats_size") or layout.get("stats_size") != 160:
        return observations, "stats blob layout violated"
    if len(blobs["scope"]) != layout.get("scope_size") or layout.get("scope_size") != 36:
        return observations, "scope blob layout violated"
    if layout.get("event_size") != EVENT_RECORD_BYTES:
        return observations, "event record size unsupported"
    if len(blobs["events"]) != count * EVENT_RECORD_BYTES:
        return observations, "events blob size does not reconcile"
    # Run identity binding across manifest, metadata and every event.
    run_id = blobs["manifest"][MANIFEST_RUN_ID_OFFSET:MANIFEST_RUN_ID_OFFSET + 16]
    if run_id.hex() != meta.get("snapshot_run_id_hex"):
        return observations, "snapshot run identity mismatch"
    capture_id = meta.get("capture_id_hex")
    if not isinstance(capture_id, str) or not re.fullmatch(r"[0-9a-f]{32}", capture_id or ""):
        return observations, "capture identity malformed"
    # Statistics conservation (source equations) and clean settlement.
    stats = dict(zip(STATS_FIELDS, struct.unpack("=20Q", blobs["stats"])))
    for name, observed, calculated in STATS_EQUATIONS:
        if observed(stats) != calculated(stats):
            return observations, f"stats conservation violated: {name}"
    for name in ("abandoned", "outstanding", "lost", "pending", "drop_epoch",
                 "owner_violations", "shutdown_refusals", "dropped_capacity",
                 "dropped_retired", "dropped_shutdown", "dropped_conflict",
                 "dropped_invalid", "dropped_admission", "dropped_allocation"):
        if stats[name] != 0:
            return observations, f"incomplete settlement or admitted-event loss: {name}"
    if stats["registrations"] < 1 or stats["registrations"] != stats["registrations_attempted"]:
        return observations, "producer registration not established"
    if not (stats["attempted"] == stats["accepted"] == stats["committed"]
            == stats["collected"] == count):
        return observations, "footage does not reconcile with settled accounting"
    # Event-level structure and profile rules.
    families = set()
    previous_seq = -1
    gpu_commands = {}
    gpu_forward_commands = {}
    gpu_event_count = 0
    request_id = None
    for offset in range(0, len(blobs["events"]), EVENT_RECORD_BYTES):
        event = blobs["events"][offset:offset + EVENT_RECORD_BYTES]
        family, size = struct.unpack_from("=II", event, OFF_EVENT_FAMILY)
        if family < EVENT_FAMILY_MIN or family > EVENT_FAMILY_MAX:
            return observations, f"unsupported event family: {family}"
        families.add(family)
        if size > EVENT_RECORD_BYTES:
            return observations, "event record size exceeds accepted bound"
        if family == FAMILY_TASK and size != TASK_EVENT_SIZE:
            return observations, "task record size unsupported"
        if family == FAMILY_GPU and size != GPU_EVENT_SIZE:
            return observations, "gpu record size unsupported"
        if struct.unpack_from("=I", event, OFF_PRODUCER_ID)[0] != SINGLE_PRODUCER_ID:
            return observations, "unexpected producer identity (single accepted producer)"
        seq = struct.unpack_from("=I", event, OFF_PRODUCER_SEQ)[0]
        if seq <= previous_seq:
            return observations, "producer sequence not strictly increasing"
        previous_seq = seq
        if event[OFF_RUN_ID:OFF_RUN_ID + 16] != run_id:
            return observations, "event run identity mismatch"
        event_request = event[OFF_REQUEST_ID:OFF_REQUEST_ID + 16]
        if request_id is None:
            request_id = event_request
        elif event_request != request_id:
            return observations, "event request identity mismatch"
        state = event[OFF_STATE]
        if family == FAMILY_TASK and state not in TASK_STATES_VALID:
            return observations, "task state outside accepted enumeration"
        if family == FAMILY_GPU:
            if state not in GPU_STATES_VALID:
                return observations, "gpu state outside accepted enumeration"
            gpu_event_count += 1
            task = struct.unpack_from("=Q", event, OFF_TASK_ID)[0]
            command = struct.unpack_from("=Q", event, OFF_GPU_COMMAND_ID)[0]
            encoder = struct.unpack_from("=Q", event, OFF_GPU_ENCODER_ID)[0]
            forward = struct.unpack_from("=I", event, OFF_FORWARD_ID)[0]
            if command == 0 or encoder != command:
                return observations, "gpu command identity inconsistent"
            row = gpu_commands.setdefault(task, {"command": command, "states": [],
                                                 "forward": forward})
            if row["command"] != command or row["forward"] != forward:
                return observations, "gpu command identity conflicts across its chain"
            row["states"].append(state)
            gpu_forward_commands.setdefault(forward, set()).add(command)
    if gpu_event_count > GPU_EVENTS_MAX:
        return observations, "gpu event count exceeds accepted capacity bound"
    if len(gpu_commands) > GPU_COMMANDS_TOTAL_MAX:
        return observations, "gpu command count exceeds accepted capacity bound"
    for forward, commands in gpu_forward_commands.items():
        if len(commands) > GPU_COMMANDS_PER_FORWARD_MAX:
            return observations, "gpu commands exceed the per-forward capacity bound"
    if len(gpu_forward_commands) > GPU_FORWARDS_MAX:
        return observations, "gpu forwards exceed the accepted two-forward bound"
    if compute == CPU_PROFILE and gpu_event_count:
        return observations, ("cpu-profile footage contains GPU command events; source gating "
                              "(C30E_CCTV_METAL != 1 excludes GPU camera observation) forbids them")
    observations.update({
        "event_count": count,
        "gpu_event_count": gpu_event_count,
        "gpu_command_count": len(gpu_commands),
        "gpu_commands_per_forward": {str(k): len(v) for k, v in sorted(gpu_forward_commands.items())},
        "families_present": sorted(families) or ([FAMILY_TASK] if count else []),
        "stats": {name: stats[name] for name in STATS_FIELDS},
        "allocation_bound": allocation,
    })
    return observations, None


def bind_fresh_evidence(directory, identity, *, extraction_manifest_sha256,
                        provenance_path=None, fixture_authority=None,
                        provenance_key_path=None,
                        production_authority_sha256=None):
    """Bind fresh observer-ON evidence; return the honest qualification dict.

    The caller supplies the sealed extraction-manifest digest produced at the
    extraction boundary. Labels, supplied PASS strings and supplied logs
    confer no authority: artifacts are re-read and re-hashed, the frozen
    validator is executed (not trusted) and its classification is carried
    through unchanged. Route-dependent expectations remain unavailable.

    E3B1BR2 F02: a fresh *production* binding additionally requires the
    attempt-bound provenance record (`provenance_path`): the extraction must
    carry this attempt's release-boundary nonce, directory identity and
    single-use seal. Bounded synthetic controls remain qualifyable only under
    the explicit `fixture_authority=FIXTURE_AUTHORITY` and are labelled
    fixture-qualified, never production-eligible. Supplying neither refuses.

    E3B1BR2R1 F02: provenance binding additionally requires
    `provenance_key_path` - the trusted campaign authority key under which
    the nonce re-derives. A fabricated provenance record (arbitrary 64-hex
    nonce with matching metadata) is refused: authenticity comes only from
    the HMAC, never from format or self-consistency. And production
    eligibility is a workflow-authority fact, not an extraction fact: a
    synthetic workflow (no `production_authority_sha256` marker from a
    verified production authorization for the supervised attempt) never
    becomes production-eligible merely because its debugger extraction is
    genuine. It binds under ATTEMPT_PROVENANCE with production_eligible=false
    and an explicit label.
    """
    try:
        if not isinstance(identity, dict) or set(identity) != {
                "campaign_id", "arm_id", "attempt_id", "request_id"}:
            return _fail("attempt identity incomplete")
        if not all(identity.get(k) for k in identity) or type(identity["request_id"]) is not int:
            return _fail("attempt identity malformed")
        import e3b0_campaign as camp
        arm = camp.canonical_arm(identity["arm_id"])
        if arm["observer"] != "ON":
            return _fail("observer-OFF arms must not bind recorder evidence")
        compute = arm["compute"]
        root = Path(directory)
        # E3B1BR2 F02 authority gate: production provenance XOR fixture control.
        if provenance_path is not None and fixture_authority is not None:
            return _fail("production provenance and fixture authority are mutually exclusive")
        eligibility_note = None
        if fixture_authority is not None:
            if fixture_authority != FIXTURE_AUTHORITY:
                return _fail("fixture authority is not the explicit fixture-control value")
            qualification_authority = FIXTURE_AUTHORITY
            production_eligible = False
            eligibility_note = ("bounded model-free control; never production footage")
        elif provenance_path is not None:
            # E3B1BR2R1 F02: provenance authentication requires the campaign
            # authority key; without it no nonce can be authenticated.
            if provenance_key_path is None:
                return _fail("provenance binding requires the campaign authority "
                             "key (provenance_key_path)")
            qualification_authority = "ATTEMPT_PROVENANCE"
            # E3B1BR2R1 F02: production eligibility is a workflow-authority
            # fact. A synthetic workflow under SYNTHETIC_ONLY campaign
            # authority (no verified production authority marker) binds its
            # genuine debugger extraction but is NOT production-eligible.
            if production_authority_sha256 is None:
                production_eligible = False
                eligibility_note = ("attempt-bound fresh extraction under SYNTHETIC_ONLY "
                                    "campaign authority; the debugger extraction is "
                                    "genuine but the workflow is model-free: NOT "
                                    "production-eligible")
            else:
                if (not isinstance(production_authority_sha256, str)
                        or not re.fullmatch(r"[0-9a-f]{64}", production_authority_sha256)):
                    return _fail("production authority marker is malformed")
                production_eligible = True
                eligibility_note = ("attempt-bound fresh extraction under a verified "
                                    "production authority for the supervised attempt")
        else:
            return _fail("fresh production binding requires attempt provenance; "
                         "synthetic controls require explicit fixture authority")
        path = root / "extraction-manifest.json"
        if not path.is_file():
            return _fail("extraction manifest absent")
        if sha256_file(path) != extraction_manifest_sha256:
            return _fail("extraction manifest checksum mismatch")
        try:
            manifest = json.loads(path.read_text())
        except json.JSONDecodeError:
            return _fail("extraction manifest unreadable")
        if manifest.get("identity") != identity:
            return _fail("manifest identity mismatch")
        if manifest.get("role") != FRESH_MANIFEST_ROLE:
            return _fail("manifest role is not a fresh local extraction")
        if set(manifest.get("files", {})) != set(EXTRACTION_FILES):
            return _fail("manifest file coverage incomplete")
        for name in EXTRACTION_FILES:
            if name == "extraction-manifest.json":
                continue
            blob = root / name
            if blob.is_symlink() or not blob.is_file():
                return _fail(f"artifact missing or substituted: {name}")
            if sha256_file(blob) != manifest["files"][name]:
                return _fail(f"artifact checksum mismatch: {name}")
        observations, error = structural_checks(root, identity, compute)
        if error:
            return _fail(error, observations=observations)
        if provenance_path is not None:
            try:
                provenance_key = Path(provenance_key_path).read_bytes()
            except (OSError, ValueError):
                return _fail("provenance authentication key unreadable",
                             observations=observations)
            _unused, provenance_error = verify_extraction_provenance(
                root, identity, provenance_path, extraction_manifest_sha256,
                provenance_key=provenance_key)
            if provenance_error:
                return _fail(provenance_error, observations=observations)
        result = run_frozen_validator(root)
        (root / "frozen-validator.log").write_text(result.stdout)
        if result.returncode != 0:
            return _fail("frozen validator could not evaluate the extraction",
                         observations=observations,
                         validator_exit=result.returncode)
        found = re.search(r"api=(\w+) class=(\w+) dims=(\d+) unqualified=(\d+) "
                          r"implemented_valid=(\d+) complete=(\d+) findings=(\d+)",
                          result.stdout)
        if not found:
            return _fail("frozen validator output unreadable", observations=observations)
        api, verdict = found.group(1), found.group(2)
        if api != "OK":
            return _fail(f"frozen validator api status {api}", observations=observations)
        if verdict not in ("INDETERMINATE", "DESCRIPTIVE_INCOMPLETE", "COMPLETE_FOR_PROFILE"):
            return _fail(f"frozen validator classification {verdict} refuses the evidence",
                         observations=observations)
        findings = re.findall(r"FINDING (\w+) severity=(\d+)", result.stdout)
        error_findings = [name for name, severity in findings if int(severity) >= 2]
        if error_findings:
            return _fail("frozen validator reported decisive findings: "
                         + ",".join(sorted(set(error_findings))), observations=observations)
        return {
            "bound": True, "reason": None,
            "schema": FRESH_READER_SCHEMA,
            "role": FRESH_MANIFEST_ROLE,
            "arm_id": identity["arm_id"], "compute": compute,
            "validator_verdict": verdict,
            "unqualified_dimensions": int(found.group(4)),
            "complete": found.group(6) == "1",
            "implemented_dimensions_valid": found.group(5) == "1",
            "findings": [name for name, _ in findings],
            "validator_result_sha256": _digest(result.stdout.encode()),
            "validator_source_sha256": sha256_file(REPO / "c/c30e_cctv_validator.c"),
            "wrapper_source_sha256": sha256_file(HERE / "validate_c30e_cctv_fresh.c"),
            "reader_source_sha256": sha256_file(HERE / "c30e_cctv_fresh_reader.py"),
            "observations": observations,
            "expectation_authority": {
                "source_profile_expectations": "independently applied (cited bounds and invariants)",
                "runtime_observed_facts": "recorded; never prescribed as expectations",
                "route_dependent_expectations": "UNAVAILABLE",
                "task_identities": "UNAVAILABLE",
                "historical_counts": "NOT_PRESCRIBED",
            },
            "completeness_claim": ("NOT_ESTABLISHED" if verdict != "COMPLETE_FOR_PROFILE"
                                   else "VALIDATOR_POSITIVE"),
            "gpu_participation": "NOT_ESTABLISHED_BY_FOOTAGE",
            "participation_authority": "accepted E1 accounting interpretation only",
            "settlement_status": "SETTLED",
            "bounded_counts": {"admitted_events": observations["event_count"],
                               "lost_events": 0,
                               "capture_bytes": observations["allocation_bound"]},
            "integrity_bindings": [extraction_manifest_sha256],
            "qualification_authority": qualification_authority,
            "production_eligible": production_eligible,
            "eligibility_note": eligibility_note,
            **({"production_authority_sha256": production_authority_sha256}
               if production_authority_sha256 else {}),
            "synthetic_fixture": (
                "bounded model-free control; never production footage"
                if qualification_authority == FIXTURE_AUTHORITY
                else ("attempt-bound fresh extraction under SYNTHETIC_ONLY campaign "
                      "authority; genuine debugger extraction, NOT production-eligible"
                      if not production_eligible
                      else "attempt-bound fresh extraction under a verified production "
                           "authority for the supervised attempt")),
        }
    except (OSError, ValueError, KeyError, TypeError, struct.error,
            subprocess.SubprocessError, ImportError) as exc:
        return _fail(f"fresh binding refused: {type(exc).__name__}: {exc}")