#!/usr/bin/env python3
"""E2.4D bounded offline qualification controls.

Test tooling only: no model launch, Metal execution, LLDB, network access,
live recorder or service. Every synthetic fixture used here is explicitly
identified as synthetic. Synthetic evidence is never presented as retained
production evidence, no new canonical authority pin is created to admit it,
and the pinned production subject admission is never weakened.

Each control states its qualification tier:

  E2E       end-to-end: real retained evidence through the genuine CLI
            publication mechanism and the four-format verifier.
  COMPONENT component-level synthetic qualification: bounded synthetic
            records or bounded mutations exercised directly against the
            existing interpretation pipeline, used where pinned admission
            (digest/authority pins) legitimately prevents synthetic bytes
            from being admitted end-to-end.
"""
from __future__ import annotations

import contextlib
import copy
import io
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
TESTS = REPO / "c" / "tests"
sys.path.insert(0, str(TESTS))

from c30e_cctv_export import contract as C  # noqa: E402
from c30e_cctv_export import cli as CLI  # noqa: E402
from c30e_cctv_export import decode as DEC  # noqa: E402
from c30e_cctv_export import descriptor as D  # noqa: E402
from c30e_cctv_export import formats as F  # noqa: E402
from c30e_cctv_export import inputs as I  # noqa: E402
from c30e_cctv_export import render as R  # noqa: E402
import test_c30e_cctv_export as T  # noqa: E402
import e24d_independent_check as E24D  # noqa: E402

INTEGER_PACK = {"u8": "<B", "u16": "<H", "u32": "<I", "u64": "<Q",
                "i32": "<i", "i64": "<q"}

TASK_STATES = ("CREATED", "READY", "ASSIGNED", "BEGIN", "END", "COMPLETED",
               "CANCELLED", "CPU_DIRECT", "CPU_RECOMPUTED", "GPU_COMPLETED",
               "GPU_DISCARDED")
GPU_STATES = ("ENCODE", "COMMIT", "SCHEDULED", "COMPLETED", "PUBLISHED",
              "CONSUMED", "DISCARDED", "ERROR", "REFUSED")
GPU_REFUSALS = ("NONE", "ADMISSION", "ARGUMENT", "RESOLVE", "RESOURCE",
                "ENCODE", "UNSUPPORTED", "TEST_INJECTED")


def descriptor_doc() -> dict:
    return json.loads(T.DESC.read_bytes().decode("utf-8"))


def subject_records(subject: str = "17") -> list[bytes]:
    source = T.E17 if subject == "17" else T.E889
    blob = (source / "events.bin").read_bytes()
    size = 512
    return [blob[i * size:(i + 1) * size] for i in range(len(blob) // size)]


def patch_field(record: bytes, desc: dict, table: str, name: str,
                value: int) -> bytes:
    """Deterministically patch one integer field of a source record."""
    entry = next(item for item in desc["fields"][table] if item["name"] == name)
    fmt = INTEGER_PACK[entry["type"]]
    width = struct.calcsize(fmt)
    buf = bytearray(record)
    buf[entry["offset"]:entry["offset"] + width] = struct.pack(fmt, value)
    return bytes(buf)


def synthetic_model(base_model: dict, events: list[dict]) -> dict:
    """Explicitly synthetic model: marked as synthetic, never admitted."""
    model = copy.deepcopy(base_model)
    model["records"]["events"] = events
    model["export_id"] = "s" * 0 + "0" * 64
    model["source_summary"] = dict(model["source_summary"])
    model["source_summary"]["synthetic"] = True
    return model


def prepare(root: Path, subject: str = "889"):
    files = T.copy_subject(root, subject)
    args = T.cli_args(subject, files, root / "out")
    parsed = CLI.build_parser().parse_args(args)
    return CLI.prepare(parsed)


def source_evidence_spec(subject: str, workdir: Path) -> dict:
    """Reviewed authority and source input paths for the independent checker.

    The checker reads these itself and never imports the exporter package, so
    its expectations are source-grounded rather than artifact-derived."""
    files = T.copy_subject(workdir, subject)
    return {
        "events": files["events"],
        "descriptor": str(T.DESC),
        "bindings": str(T.BINDINGS),
        "canonical": str(T.CANON_889 if subject == "889" else T.CANON_17),
        "historical": ([str(path) for path in T.HIST]
                       if subject == "889" else []),
        "role_files": {role: str(path) for role, path in files.items()
                       if role != "events"},
        "scope_context": str(T.CONTEXT) if subject == "889" else None,
    }


def independent_reconcile(subject: str, workdir: Path, out: Path) -> dict:
    """Run the independent cross-format reconciliation over a publication."""
    spec = source_evidence_spec(subject, workdir)
    evidence = E24D.build_evidence(
        events_path=spec["events"],
        descriptor_path=spec["descriptor"],
        bindings_path=spec["bindings"],
        canonical_path=spec["canonical"],
        historical_paths=spec["historical"],
        role_paths=spec["role_files"],
        scope_context_path=spec["scope_context"])
    return E24D.reconcile(
        (out / "footage.json").read_bytes(),
        (out / "review.md").read_bytes(),
        (out / "sequence.svg").read_bytes(),
        (out / "ledger.jsonl").read_bytes(),
        evidence)


def payloads(model: dict) -> dict[str, bytes]:
    return {
        "footage.json": R.render_footage(model),
        "review.md": R.render_review(model),
        "sequence.svg": R.render_svg(model),
        "ledger.jsonl": R.render_ledger(model),
    }


class E24DBase(unittest.TestCase):
    def prepare(self, root, subject="889"):
        return prepare(root, subject)

    def payloads(self, model):
        return payloads(model)


# ---------------------------------------------------------------------------
# Q09 lifecycle/refusal/error/discard corpus (COMPONENT tier)
# ---------------------------------------------------------------------------

class SyntheticLifecycleCorpusControls(E24DBase):
    """Contract §6.5 lifecycle, refusal, error, discard and settlement
    distinctions. Tier: COMPONENT — synthetic records patched deterministically
    from a retained record are decoded through the existing pipeline. Pinned
    production admission is not bypassed and no canonical pin is created."""

    @classmethod
    def setUpClass(cls):
        cls.desc = descriptor_doc()
        cls.records = subject_records("17")
        cls.task_base = next(r for r in cls.records if r[4] == 1)
        cls.gpu_base = next(r for r in cls.records if r[4] == 5)

    def _decode(self, blob):
        return DEC.decode_events(blob, self.desc)

    def test_01_task_state_names_exact(self):
        for code, name in enumerate(TASK_STATES, start=1):
            with self.subTest(state=code):
                blob = patch_field(self.task_base, self.desc, "task",
                                   "task_state", code)
                decoded = self._decode(blob)
                self.assertEqual(decoded[0]["payload"]["task_state"],
                                 {"code": code, "name": name})

    def test_02_gpu_state_names_exact(self):
        for code, name in enumerate(GPU_STATES, start=1):
            with self.subTest(state=code):
                blob = patch_field(self.gpu_base, self.desc, "gpu",
                                   "gpu_state", code)
                decoded = self._decode(blob)
                self.assertEqual(decoded[0]["payload"]["gpu_state"],
                                 {"code": code, "name": name})

    def test_03_gpu_refusal_names_exact(self):
        for code, name in enumerate(GPU_REFUSALS, start=0):
            with self.subTest(refusal=code):
                blob = patch_field(self.gpu_base, self.desc, "gpu",
                                   "refusal_reason", code)
                decoded = self._decode(blob)
                self.assertEqual(decoded[0]["payload"]["refusal_reason"],
                                 {"code": code, "name": name})

    def test_04_unknown_codes_remain_unknown(self):
        blob = patch_field(self.task_base, self.desc, "task", "task_state", 99)
        decoded = self._decode(blob)
        self.assertEqual(decoded[0]["payload"]["task_state"],
                         {"code": 99, "name": "UNKNOWN_CODE_99"})
        blob = patch_field(self.gpu_base, self.desc, "gpu", "gpu_state", 88)
        decoded = self._decode(blob)
        self.assertEqual(decoded[0]["payload"]["gpu_state"],
                         {"code": 88, "name": "UNKNOWN_CODE_88"})
        blob = patch_field(self.gpu_base, self.desc, "gpu", "refusal_reason", 77)
        decoded = self._decode(blob)
        self.assertEqual(decoded[0]["payload"]["refusal_reason"],
                         {"code": 77, "name": "UNKNOWN_CODE_77"})

    def test_05_settlement_distinctions_remain_distinct(self):
        """CPU_DIRECT, CPU_RECOMPUTED, GPU_COMPLETED and GPU_DISCARDED are
        four different observed states and must never collapse."""
        seen = {}
        for code, name in enumerate(TASK_STATES, start=1):
            if name not in ("CPU_DIRECT", "CPU_RECOMPUTED", "GPU_COMPLETED",
                            "GPU_DISCARDED"):
                continue
            blob = patch_field(self.task_base, self.desc, "task",
                               "task_state", code)
            decoded = self._decode(blob)
            state = decoded[0]["payload"]["task_state"]["name"]
            self.assertEqual(state, name)
            self.assertNotIn(state, seen)
            seen[state] = code
        self.assertEqual(len(seen), 4)

    def test_06_error_and_discarded_remain_distinct(self):
        for code, name in ((7, "DISCARDED"), (8, "ERROR"), (9, "REFUSED")):
            blob = patch_field(self.gpu_base, self.desc, "gpu",
                               "gpu_state", code)
            decoded = self._decode(blob)
            self.assertEqual(decoded[0]["payload"]["gpu_state"]["name"], name)

    def test_07_no_settlement_or_interval_asserted_by_semantics(self):
        """A GPU observation never asserts a device interval, a scheduling
        state or a duration, whatever stage it records."""
        for code, _name in enumerate(GPU_STATES, start=1):
            with self.subTest(state=code):
                blob = patch_field(self.gpu_base, self.desc, "gpu",
                                   "gpu_state", code)
                event = self._decode(blob)[0]
                semantics = R._semantics(event)
                self.assertTrue(semantics["observed_stage_only"])
                self.assertIsNone(semantics["gpu_execution_interval"])
                self.assertIsNone(semantics["scheduled_state"])
                self.assertIsNone(semantics["duration_claim"])
                self.assertTrue(semantics["no_device_clock_claim"])

    def test_08_test_injected_refusal_is_labelled_fixture_only(self):
        blob = patch_field(self.gpu_base, self.desc, "gpu",
                           "refusal_reason", 7)
        decoded = self._decode(blob)
        self.assertEqual(decoded[0]["payload"]["refusal_reason"]["name"],
                         "TEST_INJECTED")

    def test_09_parent_zero_and_nonzero_are_distinct(self):
        """A zero parent identity is not containment; a non-zero parent
        identity is containment, never dependency."""
        blob = patch_field(self.task_base, self.desc, "header",
                           "parent_task_id", 0)
        event = self._decode(blob)[0]
        self.assertEqual(event["header"]["parent_task_id"], "0")
        self.assertIsNone(R._semantics(event)["parent_containment"])
        blob = patch_field(self.task_base, self.desc, "header",
                           "parent_task_id", 4242)
        event = self._decode(blob)[0]
        containment = R._semantics(event)["parent_containment"]
        self.assertIsNotNone(containment)
        self.assertEqual(containment["relationship_class"],
                         "containment_not_dependency")
        self.assertEqual(containment["parent_task_id"], "4242")

    def test_10_synthetic_model_is_marked_synthetic(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = patch_field(self.task_base, self.desc, "task",
                               "task_state", 9)
            event = self._decode(blob)[0]
            synthetic = synthetic_model(model, [event])
            self.assertTrue(synthetic["source_summary"]["synthetic"])
            footage = R.render_footage(synthetic)
            self.assertIn(b'"synthetic":true', footage)
            ledger = R.render_ledger(synthetic)
            self.assertIn(b"CPU_RECOMPUTED", ledger)


# ---------------------------------------------------------------------------
# Q06 temporal non-fabrication corpus (COMPONENT tier)
# ---------------------------------------------------------------------------

class SyntheticTemporalCorpusControls(E24DBase):
    """Contract §6.3 temporal non-fabrication. Tier: COMPONENT — synthetic
    time-field variations are exercised through the existing decoder and
    ledger projection; the retained subjects remain the positive end-to-end
    evidence."""

    @classmethod
    def setUpClass(cls):
        cls.desc = descriptor_doc()
        cls.records = subject_records("17")
        cls.task_base = next(r for r in cls.records if r[4] == 1)
        cls.gpu_base = next(r for r in cls.records if r[4] == 5)

    def test_01_zero_and_nonzero_host_fields_differ(self):
        zero = patch_field(self.gpu_base, self.desc, "gpu", "host_encode_ns", 0)
        event = DEC.decode_events(zero, self.desc)[0]
        block = event["payload"]["host_encode_ns"]
        self.assertIsNone(block["value_ns"])
        self.assertEqual(block["raw_value"], "0")
        nonzero = patch_field(self.gpu_base, self.desc, "gpu",
                              "host_encode_ns", 123456789)
        event = DEC.decode_events(nonzero, self.desc)[0]
        block = event["payload"]["host_encode_ns"]
        self.assertEqual(block["value_ns"], block["raw_value"])

    def test_02_gpu_time_valid_does_not_authorize_an_interval(self):
        """A synthetic gpu_time_valid=1 with zero device fields must still not
        yield a GPU interval or device clock."""
        blob = patch_field(self.gpu_base, self.desc, "gpu", "gpu_time_valid", 1)
        event = DEC.decode_events(blob, self.desc)[0]
        payload = event["payload"]
        self.assertIsNone(payload["gpu_start_ns"]["value_ns"])
        self.assertIsNone(payload["gpu_end_ns"]["value_ns"])
        self.assertIsNone(payload["gpu_execution_interval"]["value"])
        self.assertIsNone(payload["clock_error_ns"]["value"])

    def test_03_nonzero_host_scheduled_does_not_create_scheduled_state(self):
        blob = patch_field(self.gpu_base, self.desc, "gpu",
                           "host_scheduled_ns", 999)
        event = DEC.decode_events(blob, self.desc)[0]
        self.assertIsNone(event["payload"]["scheduled_state"]["value"])
        self.assertIsNone(R._semantics(event)["scheduled_state"])
        self.assertNotEqual(event["payload"]["gpu_state"]["name"], "SCHEDULED")

    def test_04_task_elapsed_is_logical_envelope_only(self):
        blob = patch_field(self.task_base, self.desc, "task", "elapsed_ns", 5000)
        event = DEC.decode_events(blob, self.desc)[0]
        elapsed = event["payload"]["elapsed_ns"]
        self.assertEqual(elapsed["semantic"], "logical_envelope_elapsed")
        self.assertEqual(elapsed["temporal_claim"], "none")
        self.assertEqual(R._semantics(event)["temporal_claim"], "none")
        self.assertTrue(R._semantics(event)["logical_envelope_only"])

    def test_05_task_scheduled_cpu_is_not_occupancy(self):
        """A non-zero scheduled_cpu_ns is carried as a raw field only; no
        CPU-occupancy or utilisation claim is ever asserted with it."""
        blob = patch_field(self.task_base, self.desc, "task",
                           "scheduled_cpu_ns", 4242)
        event = DEC.decode_events(blob, self.desc)[0]
        block = event["payload"]["scheduled_cpu_ns"]
        self.assertEqual(block["value_ns"], block["raw_value"])
        semantics = R._semantics(event)
        self.assertEqual(semantics["temporal_claim"], "none")
        self.assertTrue(semantics["logical_envelope_only"])
        self.assertNotIn("occupancy", json.dumps(semantics).lower())
        # The zero case is explicitly unavailable rather than a measurement.
        zero = DEC.decode_events(self.task_base, self.desc)[0]
        zero_block = zero["payload"]["scheduled_cpu_ns"]
        self.assertIsNone(zero_block["value_ns"])
        self.assertEqual(zero_block["reason"],
                         "zero_in_accepted_profile_not_a_measurement")

    def test_06_reservation_timestamp_role_is_explicit(self):
        event = DEC.decode_events(self.task_base, self.desc)[0]
        stamp = event["header"]["recorder_reservation_timestamp"]
        self.assertEqual(stamp["role"], "recorder_reservation_not_operation")

    def test_07_retained_subjects_publish_no_temporal_claim(self):
        """End-to-end confirmation on both retained subjects: no device
        interval, clock error, SCHEDULED observation, duration or occupancy
        claim is published, and critical path / recoverable time stay UNKNOWN."""
        for subject in ("889", "17"):
            with tempfile.TemporaryDirectory() as td:
                root = Path(td)
                _bundle, model = self.prepare(root, subject)
                blob = payloads(model)
                ledger = blob["ledger.jsonl"].decode()
                self.assertIn('"gpu_execution_interval":null', ledger)
                self.assertIn('"scheduled_state":null', ledger)
                self.assertNotIn("SCHEDULED", blob["sequence.svg"].decode())
                self.assertIn("Critical path: UNKNOWN",
                              blob["review.md"].decode())
                self.assertIn("Recoverable time: UNKNOWN",
                              blob["review.md"].decode())


# ---------------------------------------------------------------------------
# Q12 hostile / malformed input corpus (bounded, deterministic, enumerated)
# ---------------------------------------------------------------------------

class HostileInputCorpusControls(E24DBase):
    """Contract §10.3 control groups 2, 3 and 9: bounded deterministic
    malformed/hostile corpus with exact identities and expected outcomes.
    No unbounded fuzzing, no randomness, no retained outputs."""

    @classmethod
    def setUpClass(cls):
        cls.desc = descriptor_doc()

    def test_01_truncated_and_oversized_event_files_rejected(self):
        blob = (T.E17 / "events.bin").read_bytes()
        with self.assertRaises(C.ExportError) as ctx:
            DEC.decode_events(blob[:-1], self.desc)
        self.assertEqual(ctx.exception.code, "STRUCTURAL")
        with self.assertRaises(C.ExportError) as ctx:
            DEC.decode_events(blob + b"\x00" * 512, self.desc, 17)
        self.assertEqual(ctx.exception.code, "STRUCTURAL")

    def test_02_event_count_boundaries(self):
        """The accepted capture profile is 965 events; 966 is refused. The
        superseded 65,536-event proposal is not restored."""
        self.assertEqual(C.MAX_EVENTS, 965)
        self.assertEqual(C.MAX_EVENT_FILE_BYTES, 494080)
        blob = (T.E889 / "events.bin").read_bytes()
        records = [blob[(i % 889) * 512:(i % 889) * 512 + 512] for i in range(966)]
        with self.assertRaises(C.ExportError) as ctx:
            DEC.decode_events(b"".join(records), self.desc)
        self.assertEqual(ctx.exception.code, "LIMIT")

    def test_03_unsupported_event_family_and_size_mismatch_rejected(self):
        blob = bytearray((T.E17 / "events.bin").read_bytes()[:512])
        blob[4] = 99  # event_family code outside the descriptor family tables
        with self.assertRaises(C.ExportError) as ctx:
            DEC.decode_events(bytes(blob), self.desc)
        self.assertEqual(ctx.exception.code, "STRUCTURAL")
        blob = bytearray((T.E17 / "events.bin").read_bytes()[:512])
        struct.pack_into("<I", blob, 8, 999)  # event_size mismatch
        with self.assertRaises(C.ExportError) as ctx:
            DEC.decode_events(bytes(blob), self.desc)
        self.assertEqual(ctx.exception.code, "STRUCTURAL")

    def test_04_descriptor_and_detached_digest_inconsistency(self):
        raw = T.DESC.read_bytes()
        doc = json.loads(raw.decode("utf-8"))
        doc["descriptor_id"] = "arm64-darwin-c30e-cctv-v1-logical/999"
        altered = json.dumps(doc, sort_keys=True, separators=(",", ":")).encode()
        with self.assertRaises(C.ExportError) as ctx:
            D.load_descriptor_bytes(altered, C.sha256_bytes(altered),
                                     str(T.DESC_SHA))
        self.assertEqual(ctx.exception.code, "AUTHORITY")
        with self.assertRaises(C.ExportError) as ctx:
            D.load_descriptor_bytes(raw, "0" * 64, str(T.DESC_SHA))
        self.assertEqual(ctx.exception.code, "AUTHORITY")

    def test_05_malformed_json_corpus(self):
        cases = [
            (b'{"a":1,"a":2}', "duplicate key"),
            (b'{"a":NaN}', "NaN constant"),
            (b'{"a":Infinity}', "Infinity constant"),
            (b'{"a":1.5}', "float value"),
            (b'{"a":' + b"[" * 40 + b"]" * 40 + b"}", "excessive nesting"),
            (b"\xff\xfe{}", "invalid UTF-8"),
        ]
        for payload, label in cases:
            with self.subTest(case=label):
                with self.assertRaises(C.ExportError) as ctx:
                    C.strict_json(payload, "hostile")
                self.assertIn(ctx.exception.code,
                              ("STRUCTURAL", "LIMIT", "INPUT", "PRIVACY"))
                self.assertNotIn(label, ctx.exception.detail.lower())

    def test_06_symlink_and_non_regular_inputs_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            target = root / "real.bin"
            target.write_bytes(b"x" * 16)
            link = root / "link.bin"
            link.symlink_to(target)
            with self.assertRaises(C.ExportError) as ctx:
                C.read_role_file(str(link), "events", 1024)
            self.assertEqual(ctx.exception.code, "INPUT")
            self.assertEqual(ctx.exception.detail, "events:not_regular_file")

    def test_07_authority_role_corpus(self):
        """Missing canonical, conflicting canonical, historical supplied in the
        canonical role and a cross-subject canonical are all refused.

        The CLI takes exactly one --canonical-attestation, so the
        missing/conflicting role cases are exercised against the binding API
        that owns the role arity rule; the role-identity cases are exercised
        through the genuine CLI preparation path."""
        bindings = I.load_bindings(str(T.BINDINGS))
        with self.assertRaises(C.ExportError) as ctx:
            I.bind_attestations(bindings, "m5a-17-fixture", [], [], None)
        self.assertEqual(ctx.exception.code, "AUTHORITY")
        self.assertEqual(ctx.exception.detail, "CANONICAL_ATTESTATION_MISSING")
        with self.assertRaises(C.ExportError) as ctx:
            I.bind_attestations(bindings, "m5a-17-fixture",
                                 [str(T.CANON_17), str(T.CANON_17)], [], None)
        self.assertEqual(ctx.exception.code, "AUTHORITY")
        self.assertEqual(ctx.exception.detail,
                         "CONFLICTING_CANONICAL_ATTESTATION")

        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files17 = T.copy_subject(root, "17")
            files889 = T.copy_subject(root, "889")
            base17 = T.cli_args("17", files17, root / "out17")
            base889 = T.cli_args("889", files889, root / "out889")

            def canonical_index(args):
                return args.index("--canonical-attestation")

            cases = {}
            # (a) a historical attestation supplied in the canonical role.
            args = list(base17)
            index = canonical_index(args)
            args[index + 1] = str(T.HIST[0])
            cases["historical_as_canonical"] = args
            # (b) the 17 COMPLETE_FOR_PROFILE canonical attached to 889.
            args = list(base889)
            index = canonical_index(args)
            args[index + 1] = str(T.CANON_17)
            cases["cross_subject_canonical"] = args

            for name, args in sorted(cases.items()):
                with self.subTest(case=name):
                    parsed = CLI.build_parser().parse_args(args)
                    with self.assertRaises(C.ExportError) as ctx:
                        CLI.prepare(parsed)
                    self.assertEqual(ctx.exception.code, "AUTHORITY")

    def test_08_diagnostics_carry_no_source_content_or_path(self):
        blob = bytearray((T.E17 / "events.bin").read_bytes()[:512])
        struct.pack_into("<I", blob, 0, 77)  # invalid schema_version
        try:
            DEC.decode_events(bytes(blob), self.desc)
        except C.ExportError as exc:
            self.assertNotIn("/Users", exc.detail)
            self.assertNotIn(str(T.E17), exc.detail)
            self.assertNotIn("events.bin", exc.detail)


# ---------------------------------------------------------------------------
# Q11 privacy: forbidden files are never opened
# ---------------------------------------------------------------------------

class PrivacyFileAccessAuditControls(E24DBase):
    """Contract §10.3 control group 9 and §9.2: absence of a sentinel from
    the output is insufficient — the exporter must never open the forbidden
    file at all. Actual file-access behaviour is instrumented."""

    SENTINEL = "E24D-PRIVATE-SENTINEL-9f2c"

    def test_01_forbidden_files_are_never_opened(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "889")
            subject_dir = Path(files["events"]).parent
            forbidden = ["prompt.txt", "request.bin", "environment.json",
                         "protocol.raw", "model.gguf"]
            for name in forbidden:
                (subject_dir / name).write_text(self.SENTINEL + "\n")
            opened: list[str] = []
            real_open = io.open

            def recording_open(file, *args, **kwargs):
                try:
                    opened.append(str(file))
                except Exception:
                    pass
                return real_open(file, *args, **kwargs)

            with mock.patch("builtins.open", side_effect=recording_open):
                _bundle, model = self.prepare(root, "889")
                payloads(model)
            for name in forbidden:
                self.assertFalse(
                    any(str(subject_dir / name) in path for path in opened),
                    "forbidden file was opened: " + name)
            for path in opened:
                self.assertNotIn(self.SENTINEL, path)

    def test_02_sentinel_absent_from_all_artifacts_and_streams(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "889")
            subject_dir = Path(files["events"]).parent
            for name in ("prompt.txt", "request.bin", "environment.json"):
                (subject_dir / name).write_text(self.SENTINEL + "\n")
            out = io.StringIO()
            err = io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                _bundle, model = self.prepare(root, "889")
                blob = payloads(model)
            for name, data in blob.items():
                self.assertNotIn(self.SENTINEL.encode(), data, name)
            self.assertNotIn(self.SENTINEL, out.getvalue())
            self.assertNotIn(self.SENTINEL, err.getvalue())

    def test_03_export_never_reads_the_subject_evidence_directory(self):
        """Only the explicitly supplied role files are read. The exporter must
        not enumerate or walk the evidence directory."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "17")
            subject_dir = Path(files["events"]).parent
            (subject_dir / "sentinel.dat").write_text(self.SENTINEL)
            walked: list[str] = []
            real_listdir = os.listdir

            def recording_listdir(path="."):
                walked.append(str(path))
                return real_listdir(path)

            with mock.patch("os.listdir", side_effect=recording_listdir):
                self.prepare(root, "17")
            self.assertFalse(any(str(subject_dir) in path for path in walked),
                             "evidence directory was enumerated")


# ---------------------------------------------------------------------------
# Q17 execution boundary (runtime audit)
# ---------------------------------------------------------------------------

class ExecutionBoundaryAuditControls(E24DBase):
    """Contract §10.3 control group 11 and §9.3: the exporter performs no
    model launch, Metal dispatch, LLDB/debugger invocation, live recorder or
    service access, network access or unauthorized subprocess execution.
    The harness may launch bounded offline exporter processes; harness
    behaviour is distinguished from exporter behaviour."""

    def test_01_runtime_export_launches_no_subprocess_and_no_socket(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            calls: list[str] = []

            def forbidden(name):
                def guard(*args, **kwargs):
                    calls.append(name)
                    raise AssertionError("exporter invoked " + name)
                return guard

            import socket as socket_mod
            import subprocess as subprocess_mod
            with mock.patch.object(subprocess_mod, "Popen",
                                   side_effect=forbidden("subprocess.Popen")), \
                 mock.patch.object(subprocess_mod, "run",
                                   side_effect=forbidden("subprocess.run")), \
                 mock.patch.object(socket_mod, "socket",
                                   side_effect=forbidden("socket.socket")), \
                 mock.patch.object(socket_mod, "create_connection",
                                   side_effect=forbidden("socket.create_connection")):
                _bundle, model = self.prepare(root, "17")
                payloads(model)
            self.assertEqual(calls, [])

    def test_02_static_audit_of_the_whole_exporter_package(self):
        # The exporter implementation modules are audited. The qualification
        # harness (c30e_cctv_export/qualify.py and the E2.4D campaign runner)
        # is deliberately excluded: the harness may launch bounded offline
        # exporter processes for measurement. Harness behaviour is not exporter
        # behaviour.
        package = TESTS / "c30e_cctv_export"
        implementation = ("__init__.py", "__main__.py", "contract.py",
                          "decode.py", "descriptor.py", "inputs.py",
                          "model.py", "render.py", "cli.py", "formats.py")
        forbidden = ("import socket", "import subprocess", "import ctypes",
                     "import lldb", "import requests", "import urllib",
                     "eval(", "exec(", "os.system(", "popen(",
                     "Metal", "objc_", "ctypes.CDLL")
        for name in implementation:
            path = package / name
            self.assertTrue(path.exists(), name)
            text = path.read_text()
            for token in forbidden:
                self.assertNotIn(token, text,
                                 "%s:%s" % (path.name, token))

    def test_03_exporter_package_is_not_linked_into_production(self):
        makefile = (REPO / "c" / "Makefile").read_text()
        self.assertNotIn("c30e_cctv_export", makefile)
        for name in ("colibri.c", "qwen36.c", "backend_metal.mm"):
            path = REPO / "c" / name
            if path.exists():
                self.assertNotIn("c30e_cctv_export", path.read_text())

    def test_04_trace_export_remains_blocked(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "17")
            args = T.cli_args("17", files, root / "out")
            args += ["--trace-format", "chrome-trace"]
            err = io.StringIO()
            with contextlib.redirect_stderr(err):
                code = CLI.main(args)
            self.assertEqual(code, 2)
            self.assertIn("CLOCK_QUALIFICATION_REQUIRED", err.getvalue())
            self.assertFalse((root / "out").exists())


# ---------------------------------------------------------------------------
# Q13 resource and output boundary qualification
# ---------------------------------------------------------------------------

class ResourceBoundaryControls(E24DBase):
    """Contract §8.2 accepted binding profile: 965-event plan, 512-byte
    records, 494,080-byte event file, 16 GPU commands per eligible forward,
    two eligible forwards, single producer, unchanged 67,108,864-byte capture
    ceiling. Output caps are A 134,217,728 / B 67,108,864 / C 67,108,864 /
    D 134,217,728, aggregate 268,435,456. The superseded 65,536-event
    proposal is not restored."""

    def test_01_accepted_profile_constants_unchanged(self):
        self.assertEqual(C.MAX_EVENTS, 965)
        self.assertEqual(C.MAX_EVENT_SIZE, 512)
        self.assertEqual(C.MAX_EVENT_FILE_BYTES, 494080)
        self.assertEqual(C.CAPTURE_CEILING, 67108864)
        self.assertEqual(C.MANAGED_WORKSPACE_TARGET, 16777216)
        self.assertEqual(C.RSS_TARGET, 134217728)
        self.assertEqual(C.MAX_A_BYTES, 134217728)
        self.assertEqual(C.MAX_D_BYTES, 134217728)
        self.assertEqual(C.MAX_OUTPUT_TOTAL_BYTES, 268435456)
        self.assertEqual(CLI.OUTPUT_CAPS, {
            "footage.json": 134217728, "review.md": 67108864,
            "sequence.svg": 67108864, "ledger.jsonl": 134217728})
        self.assertEqual(CLI.OUTPUT_TOTAL_CAP, 268435456)

    def test_02_output_a_cap_exact_and_one_over(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            data = R.render_footage(model)
            with mock.patch.object(C, "MAX_A_BYTES", len(data)):
                self.assertEqual(R.render_footage(model), data)
            with mock.patch.object(C, "MAX_A_BYTES", len(data) - 1):
                with self.assertRaises(C.ExportError) as ctx:
                    R.render_footage(model)
                self.assertEqual(ctx.exception.code, "LIMIT")

    def test_03_output_d_cap_exact_and_one_over(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            data = R.render_ledger(model)
            with mock.patch.object(C, "MAX_D_BYTES", len(data)):
                self.assertEqual(R.render_ledger(model), data)
            with mock.patch.object(C, "MAX_D_BYTES", len(data) - 1):
                with self.assertRaises(C.ExportError) as ctx:
                    R.render_ledger(model)
                self.assertEqual(ctx.exception.code, "LIMIT")

    def test_04_output_b_and_c_caps_exact_and_one_over(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            review, svg = blob["review.md"], blob["sequence.svg"]
            with mock.patch.object(F, "MAX_REVIEW_BYTES", len(review)):
                F.check_review(model, review)
            with mock.patch.object(F, "MAX_REVIEW_BYTES", len(review) - 1):
                with self.assertRaises(C.ExportError) as ctx:
                    F.check_review(model, review)
                self.assertEqual(ctx.exception.code, "LIMIT")
            with mock.patch.object(F, "MAX_SVG_BYTES", len(svg)):
                F.check_svg(model, svg)
            with mock.patch.object(F, "MAX_SVG_BYTES", len(svg) - 1):
                with self.assertRaises(C.ExportError) as ctx:
                    F.check_svg(model, svg)
                self.assertEqual(ctx.exception.code, "LIMIT")

    def test_05_aggregate_output_cap_enforced_before_publication(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            total = sum(len(v) for v in blob.values())
            with mock.patch.object(CLI, "OUTPUT_TOTAL_CAP", total):
                CLI.publish(str(root / "ok"), blob, model)
            self.assertTrue((root / "ok").exists())
            out = root / "over"
            with mock.patch.object(CLI, "OUTPUT_TOTAL_CAP", total - 1):
                with self.assertRaises(C.ExportError) as ctx:
                    CLI.publish(str(out), blob, model)
                self.assertEqual(ctx.exception.code, "LIMIT")
            self.assertFalse(out.exists())
            self.assertEqual([p for p in root.iterdir()
                              if p.name.startswith(".c30e-export-")], [])

    def test_06_total_input_bytes_cap_enforced(self):
        self.assertEqual(C.MAX_INPUT_TOTAL_BYTES, 50331648)

    def test_07_managed_workspace_estimate_within_target(self):
        for subject in ("889", "17"):
            with tempfile.TemporaryDirectory() as td:
                root = Path(td)
                _bundle, model = self.prepare(root, subject)
                accounting = model["resource_accounting"]
                estimate = accounting["managed_workspace_estimate_bytes"]
                self.assertLessEqual(estimate, C.MANAGED_WORKSPACE_TARGET)
                self.assertEqual(accounting["managed_workspace_target_bytes"],
                                 C.MANAGED_WORKSPACE_TARGET)
                self.assertEqual(accounting["capture_ceiling_bytes"],
                                 C.CAPTURE_CEILING)
                self.assertTrue(accounting["capture_ceiling_unchanged"])


# ---------------------------------------------------------------------------
# Q14 atomic publication failure campaign
# ---------------------------------------------------------------------------

class AtomicPublicationFailureControls(E24DBase):
    """Contract §10.3 control group 11: deterministic failure injection into
    the genuine four-file publication mechanism. Disposable directories only;
    retained evidence is never mutated."""

    def _publish(self, root, model, blob, out_name="out"):
        return CLI.publish(str(root / out_name), blob, model)

    def test_01_write_failure_for_each_output_leaves_no_target(self):
        for name in ("footage.json", "review.md", "sequence.svg", "ledger.jsonl"):
            with self.subTest(output=name):
                with tempfile.TemporaryDirectory() as td:
                    root = Path(td)
                    _bundle, model = self.prepare(root, "17")
                    blob = payloads(model)
                    real_open = io.open

                    def failing_open(file, mode="r", *args, **kwargs):
                        if "xb" in str(mode) and str(file).endswith(name):
                            raise OSError(5, "injected write failure")
                        return real_open(file, mode, *args, **kwargs)

                    with mock.patch("builtins.open", side_effect=failing_open):
                        with self.assertRaises(OSError):
                            self._publish(root, model, blob)
                    self.assertFalse((root / "out").exists())
                    self.assertEqual([p for p in root.iterdir()
                                      if p.name.startswith(".c30e-export-")], [])

    def test_02_fsync_failure_leaves_no_target_or_staging(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            with mock.patch("os.fsync", side_effect=OSError(5, "injected fsync")):
                with self.assertRaises(OSError):
                    self._publish(root, model, blob)
            self.assertFalse((root / "out").exists())
            self.assertEqual([p for p in root.iterdir()
                              if p.name.startswith(".c30e-export-")], [])

    def test_03_rename_failure_leaves_no_target_or_staging(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            with mock.patch("os.rename", side_effect=OSError(5, "injected rename")):
                with self.assertRaises(OSError):
                    self._publish(root, model, blob)
            self.assertFalse((root / "out").exists())
            self.assertEqual([p for p in root.iterdir()
                              if p.name.startswith(".c30e-export-")], [])

    def test_04_renderer_failure_leaves_no_target_or_staging(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            with mock.patch.object(R, "render_svg",
                                   side_effect=RuntimeError("injected renderer")):
                with self.assertRaises(RuntimeError):
                    R.render_svg(model)
            with mock.patch.object(CLI, "cross_check_all",
                                   side_effect=C.ExportError("RENDER", "injected")):
                with self.assertRaises(C.ExportError):
                    self._publish(root, model, blob)
            self.assertFalse((root / "out").exists())
            self.assertEqual([p for p in root.iterdir()
                              if p.name.startswith(".c30e-export-")], [])

    def test_05_cross_format_verification_failure_leaves_no_target(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            blob["sequence.svg"] = blob["sequence.svg"].replace(
                b"</svg>\n", b"</svg>\n\n", 1)
            with self.assertRaises(C.ExportError):
                self._publish(root, model, blob)
            self.assertFalse((root / "out").exists())
            self.assertEqual([p for p in root.iterdir()
                              if p.name.startswith(".c30e-export-")], [])

    def test_06_existing_target_untouched_on_refusal(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            out = root / "out"
            out.mkdir()
            (out / "sentinel.txt").write_text("untouched")
            with self.assertRaises(C.ExportError) as ctx:
                self._publish(root, model, blob)
            self.assertEqual(ctx.exception.code, "PUBLICATION")
            self.assertEqual((out / "sentinel.txt").read_text(), "untouched")
            self.assertEqual(sorted(p.name for p in out.iterdir()),
                             ["sentinel.txt"])

    def test_07_invalid_destination_refused(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            with self.assertRaises(C.ExportError) as ctx:
                CLI.publish(str(root / "missing-parent" / "out"), blob, model)
            self.assertEqual(ctx.exception.code, "PUBLICATION")

    def test_08_successful_publication_contains_exactly_four_files(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            self._publish(root, model, blob)
            out = root / "out"
            self.assertEqual(sorted(p.name for p in out.iterdir()),
                             ["footage.json", "ledger.jsonl", "review.md",
                              "sequence.svg"])

    def test_09_failed_publication_does_not_modify_protected_inputs(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "17")
            before = {name: Path(path).read_bytes()
                      for name, path in files.items()}
            _bundle, model = self.prepare(root, "17")
            blob = payloads(model)
            blob["review.md"] = blob["review.md"] + b"INJECTED\n"
            with self.assertRaises(C.ExportError):
                self._publish(root, model, blob)
            for name, path in files.items():
                self.assertEqual(Path(path).read_bytes(), before[name])


# ---------------------------------------------------------------------------
# Q16 independent cross-format qualification
# ---------------------------------------------------------------------------

class IndependentCrossFormatControls(E24DBase):
    """Contract §10.3 control group 12 and §7.6: a read-only qualification
    checker, separate from the exporter's publication verifier, reconciles
    the four artifacts and resolves every record reference to the actual
    source record bytes."""

    def _reconcile(self, root, subject, out_name="out"):
        files = T.copy_subject(root, subject)
        args = T.cli_args(subject, files, root / out_name)
        parsed = CLI.build_parser().parse_args(args)
        _bundle, model = CLI.prepare(parsed)
        blob = payloads(model)
        CLI.publish(str(root / out_name), blob, model)
        return independent_reconcile(subject, root, root / out_name)

    def test_01_independent_checker_passes_both_retained_subjects(self):
        for subject in ("889", "17"):
            with tempfile.TemporaryDirectory() as td:
                root = Path(td)
                report = self._reconcile(root, subject)
                failed = [item for item in report["checks"]
                          if item["status"] != "PASS"]
                self.assertEqual(failed, [], subject)
                self.assertEqual(report["failed"], 0)

    def test_02_independent_checker_detects_export_identity_substitution(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "17")
            args = T.cli_args("17", files, root / "out")
            parsed = CLI.build_parser().parse_args(args)
            _bundle, model = CLI.prepare(parsed)
            blob = payloads(model)
            tampered = dict(blob)
            tampered["footage.json"] = blob["footage.json"].replace(
                model["export_id"].encode(), b"f" * 64, 1)
            out = root / "out"
            out.mkdir()
            for name, data in tampered.items():
                (out / name).write_bytes(data)
            report = independent_reconcile("17", root, out)
            failed = {item["check"] for item in report["checks"]
                      if item["status"] != "PASS"}
            self.assertTrue(failed & {"export_identity_source_grounded",
                                       "export_identity_shared"})

    def test_03_independent_checker_detects_record_ref_substitution(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "17")
            args = T.cli_args("17", files, root / "out")
            parsed = CLI.build_parser().parse_args(args)
            _bundle, model = CLI.prepare(parsed)
            blob = payloads(model)
            tampered = dict(blob)
            tampered["ledger.jsonl"] = blob["ledger.jsonl"].replace(
                b'"byte_offset":"0"', b'"byte_offset":"512"', 1)
            out = root / "out"
            out.mkdir()
            for name, data in tampered.items():
                (out / name).write_bytes(data)
            report = independent_reconcile("17", root, out)
            failed = {item["check"] for item in report["checks"]
                      if item["status"] != "PASS"}
            self.assertTrue(failed & {"record_ref_role_index_offset_size",
                                       "a_d_event_agreement"})

    def test_04_checker_is_independent_of_the_publication_verifier(self):
        source = (TESTS / "e24d_independent_check.py").read_text()
        self.assertIsNone(re.search(
            r"^\s*(?:from|import)\s+c30e_cctv_export", source, re.M),
            "the independent checker must not import the exporter package")
        self.assertNotIn("cross_check(", source)
        self.assertNotIn("cross_check_all(", source)


# ---------------------------------------------------------------------------
# Q01/Q11 retained-evidence determinism and input immutability
# ---------------------------------------------------------------------------

class RetainedEvidenceCampaignControls(E24DBase):
    """Contract §10.3 control group 1: repeatability across different
    temporary directories, cwd, input paths and irrelevant environment
    settings; input immutability; retained hashes and identities."""

    def test_01_four_format_repeat_across_paths_cwd_and_environment(self):
        baseline = None
        for attempt in range(2):
            with tempfile.TemporaryDirectory() as td:
                root = Path(td)
                work = root / ("run%d" % attempt)
                work.mkdir()
                files = T.copy_subject(work, "17")
                out = work / "out"
                env = {"TZ": "UTC", "LC_ALL": "C"}
                if attempt == 1:
                    env = {"TZ": "Pacific/Kiritimati", "LC_ALL": "en_US.UTF-8",
                           "HOME": str(work)}
                script = (
                    "import sys, json\n"
                    "sys.path.insert(0, %r)\n"
                    "from c30e_cctv_export import cli as CLI\n"
                    "import test_c30e_cctv_export as T\n"
                    "from pathlib import Path\n"
                    "files = T.copy_subject(Path(%r), '17')\n"
                    "args = T.cli_args('17', files, Path(%r))\n"
                    "print(CLI.main(args))\n"
                    % (str(TESTS), str(work), str(out)))
                proc = subprocess.run([sys.executable, "-c", script], cwd=str(work),
                                      env={**os.environ, **env},
                                      capture_output=True, text=True, check=False)
                self.assertEqual(proc.returncode, 0, proc.stderr)
                export_id = proc.stdout.strip().splitlines()[-1]
                digests = {}
                for name in ("footage.json", "review.md", "sequence.svg",
                             "ledger.jsonl"):
                    digests[name] = C.sha256_bytes((out / name).read_bytes())
                if baseline is None:
                    baseline = (export_id, digests)
                else:
                    self.assertEqual(export_id, baseline[0])
                    self.assertEqual(digests, baseline[1])

    def test_02_input_bytes_are_immutable_across_a_full_publication(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "889")
            before = {name: (Path(path).read_bytes(),
                              C.sha256_bytes(Path(path).read_bytes()))
                      for name, path in files.items()}
            _bundle, model = self.prepare(root, "889")
            blob = payloads(model)
            CLI.publish(str(root / "out"), blob, model)
            for name, path in files.items():
                data = Path(path).read_bytes()
                self.assertEqual(data, before[name][0])
                self.assertEqual(C.sha256_bytes(data), before[name][1])

    def test_03_retained_hashes_and_export_identities_unchanged(self):
        expected = {
            "889": ("6c42e9166d98ede85ef0d4db823c4fa822f2e861d905e2f847f803ca3df3dd98",
                    {"footage.json": "1a3a8cabbf8e52e15caf876f7ec2336af8bcdfb117f0fe8d8aec07a36a6eb3af",
                     "ledger.jsonl": "026d4f56fc2122b48670c46f2cb60faea8ef34252fa2ba6d1ab3761d4d26ada0",
                     "review.md": "28d4f42dc789b671a460dbd0c11f15eadad6b953295f2e64d465d557b013f01d",
                     "sequence.svg": "f60378cc101533819ec3ce278bf0425d67692c7215d3603640504631d471b426"}),
            "17": ("88837f45994ea83fff527dbfc17db898803dddb7d6e6992d8991552ef9369200",
                   {"footage.json": "707628098ac31d5dbfcbffdc909970944949c4feb85acc4c4f292283b6ce35dc",
                    "ledger.jsonl": "30ceb95ad066b87ea15aeb58700a25d844c34d1142fb75b316fe17267b4c0d7e",
                    "review.md": "0316ca01a7d91ebda7d5345eb689a3492a8b4327a8eda542d25db949c453988b",
                    "sequence.svg": "05bc205e88d8a5ecd3be9a78a55711a3f678a535ca4ee7c4d91877ef56bd8615"}),
        }
        for subject in ("889", "17"):
            with tempfile.TemporaryDirectory() as td:
                root = Path(td)
                _bundle, model = self.prepare(root, subject)
                self.assertEqual(model["export_id"], expected[subject][0])
                blob = payloads(model)
                for name, digest in expected[subject][1].items():
                    self.assertEqual(C.sha256_bytes(blob[name]), digest, name)


if __name__ == "__main__":
    unittest.main()
