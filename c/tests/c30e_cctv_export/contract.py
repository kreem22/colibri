"""E2.4B fixed contract constants and strict helpers (stdlib only).

No file in this package reads the network, process memory, a model, a
debugger, or any role that is not explicitly supplied by the caller.
"""
from __future__ import annotations

import hashlib
import json
import os
import stat
from typing import Any

PROGRAM = "c30e-cctv-offline-export"
IMPLEMENTATION_VERSION = "1.0.0"
CONTRACT_VERSION = "1"
SCHEMA_A = "c30e.cctv.footage-export/1"
SCHEMA_D = "c30e.cctv.ledger/1"
SCHEMA_MANIFEST = "c30e.cctv.evidence-manifest/1"
EXPORT_PROFILE = "c30e.cctv.export-profile/1"
CAMERA_PROFILE = "c30e.cctv.camera-profile/965-v1"

# Reviewed pin for c/tests/c30e_cctv_export_descriptors/bindings.json.
BINDINGS_SHA256 = "5624c55912a4b9207fd4f5224e834531a724dc9c36043037f6948f3692b064b5"

MAX_EVENTS = 965
MAX_EVENT_SIZE = 512
MAX_EVENT_FILE_BYTES = 965 * 512
MAX_HISTORICAL_ATTESTATIONS = 8
MAX_MANIFEST_BYTES = 4096
MAX_STATS_BYTES = 4096
MAX_SCOPE_BYTES = 4096
MAX_METADATA_BYTES = 65536
MAX_DESCRIPTOR_BYTES = 262144
MAX_ATTESTATION_BYTES = 524288
MAX_INPUT_TOTAL_BYTES = 50331648
MAX_A_BYTES = 134217728
MAX_D_BYTES = 134217728
MAX_OUTPUT_TOTAL_BYTES = 268435456
MAX_JSON_DEPTH = 8
MANAGED_WORKSPACE_TARGET = 16777216
RSS_TARGET = 134217728
CAPTURE_CEILING = 67108864

TASK_STATES = {
    1: "CREATED", 2: "READY", 3: "ASSIGNED", 4: "BEGIN", 5: "END",
    6: "COMPLETED", 7: "CANCELLED", 8: "CPU_DIRECT", 9: "CPU_RECOMPUTED",
    10: "GPU_COMPLETED", 11: "GPU_DISCARDED",
}
GPU_STATES = {
    1: "ENCODE", 2: "COMMIT", 3: "SCHEDULED", 4: "COMPLETED", 5: "PUBLISHED",
    6: "CONSUMED", 7: "DISCARDED", 8: "ERROR", 9: "REFUSED",
}
GPU_REFUSALS = {
    0: "NONE", 1: "ADMISSION", 2: "ARGUMENT", 3: "RESOLVE", 4: "RESOURCE",
    5: "ENCODE", 6: "UNSUPPORTED", 7: "TEST_INJECTED",
}
FAMILIES = {
    1: "TASK", 2: "EDGE", 3: "CPU", 4: "SYNC", 5: "GPU", 6: "RESOURCE",
    7: "OBSERVER", 8: "PHASE", 9: "REQUEST",
}

LIMITATIONS = [
    "critical_path_eligibility:UNKNOWN",
    "recoverable_time_eligibility:UNKNOWN",
    "whole_request_coverage:UNAVAILABLE",
    "gpu_device_intervals:UNAVAILABLE",
    "gpu_clock_error:UNAVAILABLE",
    "scheduled_state:UNAVAILABLE",
    "pipeline_hash:UNAVAILABLE",
    "per_dispatch_multi_chains:UNAVAILABLE",
    "parented_per_command_cpu_fallback_tasks:UNAVAILABLE",
    "caller_provenance_authentication:UNAVAILABLE",
    "async_moe_observation:UNAVAILABLE",
    "token_identity_equivalence:UNAVAILABLE",
    "full_numerical_kv_recurrent_state_equivalence:UNAVAILABLE",
    "statistically_reliable_overhead:UNAVAILABLE",
    "findings_total:UNAVAILABLE",
    "findings_truncated:UNAVAILABLE",
]

EXIT_CODES = {
    "USAGE": 2,
    "INPUT": 2,
    "STRUCTURAL": 3,
    "AUTHORITY": 4,
    "PRIVACY": 5,
    "LIMIT": 6,
    "RENDER": 7,
    "PUBLICATION": 8,
}


class ExportError(Exception):
    def __init__(self, code: str, detail: str = "") -> None:
        super().__init__(code if not detail else code + ": " + detail)
        self.code = code
        self.detail = detail


def fail(code: str, detail: str = "") -> "NoReturn":  # type: ignore[valid-type]
    raise ExportError(code, detail)


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def read_role_file(path: str, role: str, limit: int) -> tuple[bytes, str, int]:
    """Read an explicit regular-file role with a pre-read size cap."""
    try:
        st = os.lstat(path)
    except OSError as exc:
        fail("INPUT", role + ":lstat:" + str(exc.errno or 1))
    if not stat.S_ISREG(st.st_mode):
        fail("INPUT", role + ":not_regular_file")
    if st.st_size > limit:
        fail("LIMIT", role + ":file_too_large")
    with open(path, "rb") as handle:
        data = handle.read(limit + 1)
    if len(data) > limit:
        fail("LIMIT", role + ":file_too_large")
    return data, sha256_bytes(data), len(data)


def _duplicate_reject(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in pairs:
        if key in result:
            fail("STRUCTURAL", "duplicate_json_key")
        result[key] = value
    return result


def _no_float(value: str) -> Any:
    fail("STRUCTURAL", "json_float_or_constant")


def strict_json(data: bytes, role: str) -> Any:
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError:
        fail("STRUCTURAL", role + ":invalid_utf8")
    try:
        obj = json.loads(text, object_pairs_hook=_duplicate_reject,
                         parse_float=_no_float, parse_constant=_no_float)
    except ExportError:
        raise
    except (ValueError, RecursionError):
        fail("STRUCTURAL", role + ":malformed_json")
    _check_depth(obj, 0, role)
    return obj


def _check_depth(obj: Any, depth: int, role: str) -> None:
    if depth > MAX_JSON_DEPTH:
        fail("LIMIT", role + ":json_depth")
    if isinstance(obj, dict):
        for key, value in obj.items():
            if not isinstance(key, str):
                fail("STRUCTURAL", role + ":non_string_key")
            _check_depth(value, depth + 1, role)
    elif isinstance(obj, list):
        for value in obj:
            _check_depth(value, depth + 1, role)


def canonical_bytes(obj: Any) -> bytes:
    return json.dumps(obj, sort_keys=True, separators=(",", ":"),
                      ensure_ascii=True, allow_nan=False).encode("utf-8")


def json_line(obj: Any) -> bytes:
    return canonical_bytes(obj) + b"\n"


def u64(value: Any, role: str = "value") -> str:
    if isinstance(value, bool) or not isinstance(value, int):
        fail("STRUCTURAL", role + ":not_integer")
    if value < 0 or value > 0xFFFFFFFFFFFFFFFF:
        fail("STRUCTURAL", role + ":u64_range")
    return str(value)


def i64(value: Any, role: str = "value") -> str:
    if isinstance(value, bool) or not isinstance(value, int):
        fail("STRUCTURAL", role + ":not_integer")
    if value < -(1 << 63) or value > (1 << 63) - 1:
        fail("STRUCTURAL", role + ":i64_range")
    return str(value)


def enum_obj(code: int, names: dict[int, str]) -> dict[str, Any]:
    name = names.get(code, "UNKNOWN_CODE_" + str(code))
    return {"code": code, "name": name}


def availability(value: Any = None, evidence_class: str = "unknown",
                 reason: str = "unavailable", raw: Any = None) -> dict[str, Any]:
    return {
        "value": value,
        "evidence_class": evidence_class,
        "reason": reason,
        "raw_value": raw,
    }


def checked_sum(*values: int) -> int:
    total = 0
    for value in values:
        if value < 0 or total > MAX_EVENT_FILE_BYTES:
            fail("LIMIT", "checked_arithmetic")
        total += value
        if total > MAX_EVENT_FILE_BYTES:
            fail("LIMIT", "checked_arithmetic")
    return total
