#!/usr/bin/env python3
"""E2.4B focused controls: offline, deterministic, no model/debugger/network."""
from __future__ import annotations

import contextlib
import io
import json
import shutil
import struct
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
from c30e_cctv_export import inputs as I  # noqa: E402
from c30e_cctv_export import render as R  # noqa: E402

PINS = TESTS / "c30e_cctv_export_descriptors"
DESC = PINS / "c30e-cctv-v1-arm64-darwin-logical.json"
DESC_SHA = PINS / "c30e-cctv-v1-arm64-darwin-logical.json.sha256"
BINDINGS = PINS / "bindings.json"
E889 = REPO / "docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-20261217T180122Z/on-metal"
E17 = REPO / "docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-20261217T180122Z/model-free-extraction-r5/extracted"
F01 = REPO / "docs/experiments/evidence/C30E_E2_3C1_M5BR2/run-20261217T215734Z/f01"
HIST = [PINS / ("attest-m5br1-r%s-historical.json" % i) for i in range(1, 7)]
CANON_889 = PINS / "attest-m5br1-889-canonical.json"
CANON_17 = PINS / "attest-m5a-17-canonical.json"
CONTEXT = PINS / "scope-context-889.json"

ROLE_NAMES = {
    "events": "events.bin", "manifest": "manifest.bin", "stats": "stats.bin",
    "scope": "scope.bin", "metadata": "metadata.json", "extraction": "extraction.json",
}


def load_json(path: Path):
    return json.loads(path.read_bytes().decode("utf-8"))


def copy_subject(tmp: Path, subject: str, files=("events", "manifest", "stats", "scope", "metadata", "extraction")) -> dict:
    source = E889 if subject == "889" else E17
    target = tmp / ("subject-" + subject)
    target.mkdir(parents=True, exist_ok=True)
    paths = {}
    for role in files:
        name = ROLE_NAMES[role]
        if not (source / name).exists():
            continue
        path = target / name
        shutil.copyfile(source / name, path)
        paths[role] = path
    return paths


def cli_args(subject: str, files: dict, output: Path) -> list[str]:
    args = [
        "--subject", "m5br1-889-on-metal" if subject == "889" else "m5a-17-fixture",
        "--bindings", str(BINDINGS), "--descriptor", str(DESC),
        "--descriptor-digest", str(DESC_SHA),
        "--events", str(files["events"]), "--manifest", str(files["manifest"]),
        "--stats", str(files["stats"]), "--scope", str(files["scope"]),
        "--metadata", str(files["metadata"]),
    ]
    if "extraction" in files:
        args += ["--extraction", str(files["extraction"])]
    args += ["--canonical-attestation",
             str(CANON_889 if subject == "889" else CANON_17)]
    if subject == "889":
        for path in HIST:
            args += ["--historical", str(path)]
        args += ["--scope-context", str(CONTEXT)]
    args += ["--output", str(output)]
    return args


def run_export(subject: str, files: dict, output: Path) -> str:
    with contextlib.redirect_stdout(io.StringIO()) as captured:
        code = CLI.main(cli_args(subject, files, output))
    if code != 0:
        raise AssertionError("export failed with code " + str(code))
    return captured.getvalue().strip()


def descriptor():
    return D.load_descriptor(str(DESC), str(DESC_SHA),
                             C.sha256_bytes(DESC.read_bytes()))


def expect_error(code: str, fn):
    try:
        fn()
    except C.ExportError as exc:
        assert exc.code == code, "expected %s got %s" % (code, exc.code)
        return exc
    raise AssertionError("expected ExportError " + code)


class DescriptorControls(unittest.TestCase):
    def test_01_descriptor_independent_offsets(self):
        d = descriptor()
        expected_header = {
            "schema_version": (0, "u32"), "event_family": (4, "u8"),
            "event_size": (8, "u32"), "timestamp_ns": (16, "u64"),
            "clock_domain": (24, "u8"), "observation_grade": (25, "u8"),
            "validity_flags": (26, "u8"), "drop_epoch": (27, "u8"),
            "run_id": (28, "bytes"), "request_id": (44, "bytes"),
            "forward_id": (60, "u32"), "layer": (64, "u32"),
            "phase": (68, "u8"), "task_id": (72, "u64"),
            "parent_task_id": (80, "u64"), "producer_id": (88, "u32"),
            "producer_sequence": (92, "u32"),
        }
        table = {e["name"]: e for e in d["fields"]["header"]}
        for name, (offset, kind) in expected_header.items():
            self.assertEqual((table[name]["offset"], table[name]["type"]), (offset, kind))
        gpu = {e["name"]: e for e in d["fields"]["gpu"]}
        for name, offset in (("gpu_state", 96), ("device_id", 104), ("queue_id", 112),
                             ("command_id", 120), ("encoder_id", 128), ("dispatch_id", 136),
                             ("pipeline_label", 144), ("pipeline_hash", 208),
                             ("grid_x", 216), ("threadgroup_x", 228),
                             ("host_encode_ns", 240), ("host_commit_ns", 248),
                             ("host_scheduled_ns", 256), ("gpu_start_ns", 264),
                             ("gpu_end_ns", 272), ("host_completed_ns", 280),
                             ("host_consumed_ns", 288), ("gpu_time_valid", 296),
                             ("clock_error_ns", 304), ("refusal_reason", 312),
                             ("covered_units", 320)):
            self.assertEqual(gpu[name]["offset"], offset)
        self.assertEqual(d["record_sizes"]["event"], 512)
        self.assertEqual(d["record_sizes"]["gpu"], 328)
        self.assertEqual(d["record_sizes"]["task"], 216)
        self.assertEqual(d["record_sizes"]["manifest"], 120)
        self.assertEqual(d["record_sizes"]["stats"], 160)
        self.assertEqual(d["record_sizes"]["scope"], 36)
        layout = load_json(E889 / "layout.json")
        self.assertEqual(layout["event_size"], d["record_sizes"]["event"])
        self.assertEqual(layout["manifest_size"], d["record_sizes"]["manifest"])
        self.assertEqual(layout["stats_size"], d["record_sizes"]["stats"])
        self.assertEqual(layout["scope_size"], d["record_sizes"]["scope"])

    def test_02_descriptor_detached_digest_and_pin(self):
        raw = DESC.read_bytes()
        self.assertEqual(C.sha256_bytes(raw), DESC_SHA.read_text().split()[0])
        bindings = I.load_bindings(str(BINDINGS))
        self.assertEqual(bindings["descriptor"]["sha256"], C.sha256_bytes(raw))
        self.assertEqual(C.BINDINGS_SHA256, C.sha256_bytes(BINDINGS.read_bytes()))

    def test_03_altered_descriptor_recomputed_digest_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / "descriptor.json"
            doc = load_json(DESC)
            doc["fields"]["gpu"][0]["offset"] = 97
            path.write_bytes(C.canonical_bytes(doc) + b"\n")
            sha = C.sha256_bytes(path.read_bytes())
            (Path(td) / "descriptor.json.sha256").write_text(sha + "  descriptor.json\n")
            files = copy_subject(Path(td), "889")
            output = Path(td) / "out"
            args = cli_args("889", files, output)
            args[args.index(str(DESC))] = str(path)
            args[args.index(str(DESC_SHA))] = str(Path(td) / "descriptor.json.sha256")
            code = CLI.main(args)
            self.assertNotEqual(code, 0)
            self.assertFalse(output.exists())

    def test_04_unsupported_abi_and_field_range(self):
        doc = load_json(DESC)
        doc["abi"] = "x86_64-linux"
        expect_error("AUTHORITY", lambda: D.validate_descriptor(doc))
        doc = load_json(DESC)
        doc["fields"]["gpu"][0]["offset"] = 999
        expect_error("STRUCTURAL", lambda: D.validate_descriptor(doc))


class EvidenceControls(unittest.TestCase):
    def test_05_889_positive_export(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "889")
            out = Path(td) / "out-889"
            export_id = run_export("889", files, out)
            a = load_json(out / "footage.json")
            self.assertEqual(a["export_id"], export_id)
            canonical = a["interpretation"]["canonical"]
            self.assertEqual(canonical["classification"]["name"], "INDETERMINATE")
            self.assertEqual(canonical["unqualified_dimensions"], 9)
            self.assertEqual(canonical["findings_written"], 332)
            self.assertEqual(canonical["findings_total"], None)
            self.assertEqual(canonical["findings_truncated"], None)
            self.assertEqual(len(a["interpretation"]["historical_attestations"]), 6)
            self.assertEqual(a["verification"]["actual_counts"], {
                "events": 889, "task_records": 729, "gpu_records": 160,
                "distinct_task_family_ids": 243, "distinct_gpu_command_task_ids": 32,
                "distinct_union_task_ids": 275, "task_records_with_parent": 726,
                "gpu_commands": 32, "gemv_commands": 29, "multi_commands": 3,
            })
            self.assertEqual(a["coverage"]["camera_admitted_command_scope"]["commands_admitted"], 32)
            self.assertEqual(sorted(out.iterdir()), sorted([
                out / "footage.json", out / "review.md", out / "sequence.svg",
                out / "ledger.jsonl"]))

    def test_06_17_positive_export(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "17")
            out = Path(td) / "out-17"
            run_export("17", files, out)
            a = load_json(out / "footage.json")
            canonical = a["interpretation"]["canonical"]
            self.assertEqual(canonical["classification"]["name"], "COMPLETE_FOR_PROFILE")
            self.assertEqual(canonical["dimensions_evaluated"], 63)
            self.assertEqual(canonical["unqualified_dimensions"], 0)
            self.assertEqual(canonical["findings_written"], 19)
            self.assertEqual(a["coverage"]["entire_model_request"]["status"], "UNAVAILABLE")
            self.assertEqual(len(a["records"]["events"]), 17)

    def test_07_all_records_byte_offsets(self):
        d = descriptor()
        events = DEC.decode_events((E889 / "events.bin").read_bytes(), d, 889)
        self.assertEqual(len(events), 889)
        for index, ev in enumerate(events):
            ref = ev["record_ref"]
            self.assertEqual(ref["record_index"], index)
            self.assertEqual(int(ref["byte_offset"]), index * 512)
            self.assertEqual(ref["byte_length"], 512)
            self.assertEqual(ev["record_id"], "evt-%06d-%d" % (index, index * 512))
        raw = (E889 / "events.bin").read_bytes()
        self.assertEqual(raw[8 * 512 + 72:8 * 512 + 80], struct.pack("<Q", 8))

    def test_08_integer_fidelity_and_canonical_encoding(self):
        self.assertEqual(C.u64(2 ** 64 - 1), "18446744073709551615")
        self.assertEqual(C.i64(-(2 ** 63)), "-9223372036854775808")
        expect_error("STRUCTURAL", lambda: C.u64(2 ** 64))
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "889")
            out = Path(td) / "out"
            run_export("889", files, out)
            a_bytes = (out / "footage.json").read_bytes()
            doc = C.strict_json(a_bytes, "a")
            self.assertEqual(C.canonical_bytes(doc) + b"\n", a_bytes)
            self.assertIsInstance(doc["records"]["events"][0]["header"]["task_id"], str)
            self.assertIsInstance(doc["source_summary"]["stats"]["attempted"], str)

    def test_09_findings_semantics(self):
        for path, written in ((CANON_889, 332), (CANON_17, 19)):
            doc = load_json(path)
            self.assertEqual(doc["result"]["findings_written"], written)
            self.assertIsNone(doc["result"]["findings_total"])
            self.assertIsNone(doc["result"]["findings_truncated"])
        for path, written in zip(HIST, (2048, 2048, 815, 811, 349, 329)):
            self.assertEqual(load_json(path)["result"]["findings_written"], written)

    def test_10_positive_log_length_and_digest(self):
        data = (F01 / "positive.log").read_bytes()
        self.assertEqual(len(data), 26445)
        self.assertEqual(C.sha256_bytes(data), load_json(CANON_889)["source_artifact"]["sha256"])
        fixture = (F01 / "model-free-fixture.log").read_bytes()
        self.assertEqual(len(fixture), 1732)
        self.assertEqual(C.sha256_bytes(fixture), load_json(CANON_17)["source_artifact"]["sha256"])

    def test_11_distinct_identity_counts(self):
        d = descriptor()
        events = DEC.decode_events((E889 / "events.bin").read_bytes(), d, 889)
        task_ids = {e["header"]["task_id"] for e in events if e["header"]["event_family"]["code"] == 1}
        gpu_ids = {e["header"]["task_id"] for e in events if e["header"]["event_family"]["code"] == 5}
        self.assertEqual((len(task_ids), len(gpu_ids), len(task_ids | gpu_ids)), (243, 32, 275))

    def test_12_temporal_numeric_correction(self):
        d = descriptor()
        events = DEC.decode_events((E889 / "events.bin").read_bytes(), d, 889)
        ev = events[8]
        header = ev["header"]
        reservation = int(header["recorder_reservation_timestamp"]["value_ns"])
        completed = int(events[10]["payload"]["host_completed_ns"]["value_ns"])
        self.assertEqual(reservation, 686161173101000)
        self.assertEqual(completed, 686161173098000)
        self.assertEqual(reservation - completed, 3000)
        self.assertEqual(header["recorder_reservation_timestamp"]["role"],
                         "recorder_reservation_not_operation")
        self.assertEqual(ev["payload"]["gpu_start_ns"]["availability"], "UNAVAILABLE")
        self.assertEqual(ev["payload"]["clock_error_ns"]["availability"], "UNAVAILABLE")

    def test_13_metadata_projection_889(self):
        raw = load_json(E889 / "metadata.json")
        projected = I.project_metadata(raw)
        self.assertEqual(projected["recognized_but_discarded"], ["boundary", "host_monotonic_ns"])
        self.assertEqual(projected["exported"]["event_count"], "889")
        self.assertNotIn("host_monotonic_ns", projected["exported"])
        self.assertNotIn("boundary", projected["exported"])
        extraction = I.project_extraction(load_json(E889 / "extraction.json"))
        self.assertFalse(extraction["exported"]["pointer_containing_structures_exported"])
        self.assertFalse(extraction["exported"]["process_addresses_exported"])

    def test_14_metadata_projection_17(self):
        raw = load_json(E17 / "metadata.json")
        projected = I.project_metadata(raw)
        self.assertEqual(projected["recognized_but_discarded"], ["boundary", "host_monotonic_ns"])
        self.assertEqual(projected["exported"]["snapshot_run_id_hex"],
                         "9320fd41db0a486f83a4ab138e1016b7")
        self.assertEqual(I.project_extraction(None), None)

    def test_15_pointer_flag_true_refused(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "17")
            raw = load_json(files["extraction"])
            raw["pointer_containing_structures_exported"] = True
            files["extraction"].write_bytes(C.canonical_bytes(raw) + b"\n")
            expect_error("PRIVACY", lambda: I.project_extraction(load_json(files["extraction"])))

    def test_16_finalization_values_not_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "17")
            raw = load_json(files["metadata"])
            raw["abandoned"] = 1
            raw["cleanup_failed"] = 1
            raw["emission_loss"] = 1
            files["metadata"].write_bytes(C.canonical_bytes(raw) + b"\n")
            projected = I.project_metadata(load_json(files["metadata"]))
            self.assertEqual(projected["exported"]["abandoned"], "1")
            self.assertEqual(projected["exported"]["cleanup_failed"], "1")

    def test_17_unknown_metadata_field_rejected(self):
        raw = load_json(E17 / "metadata.json")
        raw["unexpected_secret_field"] = 1
        expect_error("STRUCTURAL", lambda: I.project_metadata(raw))


class AuthorityControls(unittest.TestCase):
    def setUp(self):
        self.bindings = I.load_bindings(str(BINDINGS))

    def test_18_missing_canonical_attestation(self):
        expect_error("AUTHORITY", lambda: I.bind_attestations(
            self.bindings, "m5br1-889-on-metal", [], [str(p) for p in HIST], None))

    def test_19_conflicting_canonical_attestation(self):
        expect_error("AUTHORITY", lambda: I.bind_attestations(
            self.bindings, "m5br1-889-on-metal",
            [str(CANON_889), str(CANON_889)], [str(p) for p in HIST], None))

    def test_20_cross_subject_attestation(self):
        expect_error("AUTHORITY", lambda: I.bind_attestations(
            self.bindings, "m5br1-889-on-metal", [str(CANON_17)], [str(p) for p in HIST], None))

    def test_21_r6_canonical_substitution_rejected(self):
        expect_error("AUTHORITY", lambda: I.bind_attestations(
            self.bindings, "m5br1-889-on-metal", [str(HIST[5])],
            [str(p) for p in HIST], None))
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / "relabelled.json"
            doc = load_json(HIST[5])
            doc["role"] = "canonical"
            path.write_bytes(C.canonical_bytes(doc) + b"\n")
            expect_error("AUTHORITY", lambda: I.bind_attestations(
                self.bindings, "m5br1-889-on-metal", [str(path)],
                [str(p) for p in HIST], None))

    def test_22_historical_do_not_override(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "889")
            out = Path(td) / "out"
            run_export("889", files, out)
            a = load_json(out / "footage.json")
            self.assertEqual(a["interpretation"]["canonical"]["classification"]["name"], "INDETERMINATE")
            for item in a["interpretation"]["historical_attestations"]:
                self.assertTrue(item["does_not_override_canonical"])
            r6 = [i for i in a["interpretation"]["historical_attestations"]
                  if i["attestation_id"] == "m5br1-r6-historical-v1"]
            self.assertEqual(len(r6), 1)
            self.assertEqual(r6[0]["classification"]["name"], "COMPLETE_FOR_PROFILE")
            self.assertEqual(len(a["records"]["events"]), 889)

    def test_23_unauthenticated_assertion_label(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "17")
            out = Path(td) / "out"
            run_export("17", files, out)
            a = load_json(out / "footage.json")
            self.assertEqual(a["interpretation"]["authority"], "caller_supplied_unauthenticated")
            self.assertIn("caller_provenance_authentication:UNAVAILABLE", a["limitations"])


class StructuralControls(unittest.TestCase):
    def test_24_truncated_events_rejected(self):
        d = descriptor()
        blob = (E889 / "events.bin").read_bytes()
        expect_error("STRUCTURAL", lambda: DEC.decode_events(blob[:-512], d, 889))

    def test_25_missing_record_rejected(self):
        d = descriptor()
        blob = (E17 / "events.bin").read_bytes()
        mutated = blob[:512 * 3] + blob[512 * 4:]
        expect_error("STRUCTURAL", lambda: DEC.decode_events(mutated, d, 17))

    def test_26_trailing_bytes_rejected(self):
        d = descriptor()
        blob = (E17 / "events.bin").read_bytes() + b"\x00" * 17
        expect_error("STRUCTURAL", lambda: DEC.decode_events(blob, d, 17))

    def test_27_schema_and_size_fields_rejected(self):
        d = descriptor()
        blob = bytearray((E17 / "events.bin").read_bytes())
        struct.pack_into("<I", blob, 0, 2)
        expect_error("STRUCTURAL", lambda: DEC.decode_events(bytes(blob), d, 17))
        blob = bytearray((E17 / "events.bin").read_bytes())
        struct.pack_into("<I", blob, 8, 999)
        expect_error("STRUCTURAL", lambda: DEC.decode_events(bytes(blob), d, 17))

    def test_28_duplicate_json_keys_rejected(self):
        expect_error("STRUCTURAL", lambda: C.strict_json(
            b'{"a": 1, "a": 2}', "duplicate"))

    def test_29_hostile_json_rejected(self):
        expect_error("STRUCTURAL", lambda: C.strict_json(b'{"a": NaN}', "nan"))
        expect_error("STRUCTURAL", lambda: C.strict_json(b'{"a": 1.5}', "float"))

    def test_30_unknown_and_unavailable_values(self):
        self.assertEqual(
            C.availability(None, "unknown", "unavailable")["value"], None)
        raw = load_json(E17 / "metadata.json")
        raw.pop("abandoned")
        projected = I.project_metadata(raw)
        self.assertNotIn("abandoned", projected["exported"])
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "17")
            out = Path(td) / "out"
            run_export("17", files, out)
            a = load_json(out / "footage.json")
            self.assertIsNone(a["interpretation"]["canonical"]["findings_total"])

    def test_31_label_hostile_rejected(self):
        d = descriptor()
        blob = bytearray((E17 / "events.bin").read_bytes())
        blob[5 * 512 + 144:5 * 512 + 152] = b"<script>"
        expect_error("PRIVACY", lambda: DEC.decode_events(bytes(blob), d, 17))

    def test_32_privacy_forbidden_role_not_ingested(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "17")
            secret = Path(td) / "prompt.txt"
            secret.write_text("TOP-SECRET-SENTINEL\n")
            args = cli_args("17", files, Path(td) / "out")
            args[args.index(str(files["metadata"]))] = str(secret)
            buf = io.StringIO()
            with contextlib.redirect_stderr(buf):
                code = CLI.main(args)
            self.assertNotEqual(code, 0)
            self.assertNotIn("TOP-SECRET-SENTINEL", buf.getvalue())


class SemanticsControls(unittest.TestCase):
    def setUp(self):
        self.desc = descriptor()

    def test_33_gpu_timing_non_fabrication(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "889")
            out = Path(td) / "out"
            run_export("889", files, out)
            a = load_json(out / "footage.json")
            ledger = (out / "ledger.jsonl").read_text().splitlines()
            self.assertNotIn('"dur"', "\n".join(ledger[:100]))
            self.assertNotIn('"ts":', "\n".join(ledger[:100]))
            for ev in a["records"]["events"]:
                if ev["header"]["event_family"]["code"] == 5:
                    p = ev["payload"]
                    self.assertIsNone(p["gpu_execution_interval"]["value"])
                    self.assertIsNone(p["scheduled_state"]["value"])
                    self.assertEqual(p["gpu_start_ns"]["availability"], "UNAVAILABLE")
                    self.assertEqual(p["gpu_end_ns"]["availability"], "UNAVAILABLE")

    def test_34_no_scheduled_state_or_duration(self):
        events = DEC.decode_events((E889 / "events.bin").read_bytes(), self.desc, 889)
        states = {e["payload"]["gpu_state"]["name"] for e in events
                  if e["header"]["event_family"]["code"] == 5}
        self.assertNotIn("SCHEDULED", states)
        self.assertEqual(states, {"ENCODE", "COMMIT", "COMPLETED", "PUBLISHED", "CONSUMED"})

    def test_35_forced_gpu_time_valid_still_no_interval(self):
        blob = bytearray((E17 / "events.bin").read_bytes())
        blob[5 * 512 + 296] = 1
        events = DEC.decode_events(bytes(blob), self.desc, 17)
        gpu = events[5]["payload"]
        self.assertTrue(gpu["gpu_time_valid"])
        self.assertIsNone(gpu["gpu_execution_interval"]["value"])
        self.assertIsNone(gpu["scheduled_state"]["value"])

    def test_36_parent_containment_not_dependency(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "17")
            out = Path(td) / "out"
            run_export("17", files, out)
            a = load_json(out / "footage.json")
            self.assertEqual(len(a["relations"]["parent_containment"]), 9)
            self.assertEqual(a["relations"]["dependency_edges"], [])
            for item in a["relations"]["parent_containment"]:
                self.assertEqual(item["relationship_class"], "containment_not_dependency")
            self.assertIn("critical_path_eligibility:UNKNOWN", a["limitations"])

    def test_37_refusal_fallback_discard_error(self):
        blob = bytearray((E17 / "events.bin").read_bytes())
        blob[1 * 512 + 96] = 11  # TASK GPU_DISCARDED
        for offset, state in zip(range(5, 10), (9, 8, 7, 4, 6)):
            base = offset * 512
            blob[base + 96] = state
            if state == 9:
                blob[base + 312] = 7
        events = DEC.decode_events(bytes(blob), self.desc, 17)
        gpu_states = [e["payload"]["gpu_state"]["name"] for e in events
                      if e["header"]["event_family"]["code"] == 5]
        self.assertEqual(gpu_states, ["REFUSED", "ERROR", "DISCARDED", "COMPLETED", "CONSUMED"])
        self.assertEqual(events[1]["payload"]["task_state"]["name"], "GPU_DISCARDED")
        self.assertEqual(events[5]["payload"]["refusal_reason"]["name"], "TEST_INJECTED")
        self.assertTrue(all(e["payload"]["gpu_execution_interval"]["value"] is None
                            for e in events if e["header"]["event_family"]["code"] == 5))

    def test_38_loss_and_conservation_verbatim(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "889")
            out = Path(td) / "out"
            run_export("889", files, out)
            a = load_json(out / "footage.json")
            stats = a["source_summary"]["stats"]
            raw = (E889 / "stats.bin").read_bytes()
            self.assertEqual(stats["attempted"], str(struct.unpack_from("<Q", raw, 0)[0]))
            self.assertEqual(stats["shutdown_refusals"], str(struct.unpack_from("<Q", raw, 152)[0]))
            self.assertEqual(a["source_summary"]["stats_interpretation"],
                             "verbatim_no_exporter_conservation_verdict")
            self.assertNotIn("balanced", json.dumps(a["source_summary"]).lower())

    def test_39_scope_context_caller_assertion(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "889")
            out = Path(td) / "out"
            run_export("889", files, out)
            a = load_json(out / "footage.json")
            layer = a["coverage"]["entire_model_request"]
            self.assertEqual(layer["status"], "UNAVAILABLE")
            ctx = layer["caller_context"]
            self.assertEqual(ctx["whole_request_gpu_commands"], 3902)
            self.assertEqual(ctx["camera_admitted_gpu_commands"], 32)
            self.assertEqual(ctx["evidence_class"], "caller_assertion")


class PublicationControls(unittest.TestCase):
    def test_40_repeatability(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "889")
            out1, out2 = root / "out1", root / "out2"
            id1 = run_export("889", files, out1)
            id2 = run_export("889", files, out2)
            self.assertEqual(id1, id2)
            for name in ("footage.json", "ledger.jsonl"):
                self.assertEqual((out1 / name).read_bytes(), (out2 / name).read_bytes())

    def test_41_existing_target_refusal(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "17")
            out = root / "out"
            out.mkdir()
            sentinel = out / "sentinel.txt"
            sentinel.write_text("unchanged")
            with contextlib.redirect_stderr(io.StringIO()):
                code = CLI.main(cli_args("17", files, out))
            self.assertEqual(code, C.EXIT_CODES["PUBLICATION"])
            self.assertEqual(sentinel.read_text(), "unchanged")

    def test_42_atomic_render_failure(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "17")
            bundle, model = CLI.prepare(CLI.build_parser().parse_args(cli_args("17", files, root / "out")))
            a = R.render_footage(model)
            with mock.patch.object(R, "render_ledger", side_effect=RuntimeError("renderer failure")):
                with self.assertRaises(RuntimeError):
                    R.render_ledger(model)
            with mock.patch.object(CLI, "cross_check", side_effect=C.ExportError("RENDER", "injected")):
                with contextlib.redirect_stderr(io.StringIO()):
                    code = CLI.main(cli_args("17", files, root / "out"))
            self.assertEqual(code, C.EXIT_CODES["RENDER"])
            self.assertFalse((root / "out").exists())
            self.assertEqual(list(root.glob(".c30e-export-*")), [])

    def test_43_output_and_count_limits(self):
        with tempfile.TemporaryDirectory() as td:
            files = copy_subject(Path(td), "17")
            _bundle, model = CLI.prepare(CLI.build_parser().parse_args(cli_args("17", files, Path(td) / "out")))
            with mock.patch.object(C, "MAX_A_BYTES", 10):
                expect_error("LIMIT", lambda: R.render_footage(model))
            with mock.patch.object(C, "MAX_EVENTS", 1):
                expect_error("LIMIT", lambda: DEC.decode_events((E17 / "events.bin").read_bytes(), descriptor(), 17))

    def test_44_static_boundary_audit(self):
        package = TESTS / "c30e_cctv_export"
        sources = [package / name for name in (
            "__init__.py", "__main__.py", "contract.py", "descriptor.py",
            "decode.py", "inputs.py", "model.py", "render.py", "cli.py")]
        forbidden = ("import socket", "import subprocess", "import ctypes", "import lldb",
                     "eval(", "exec(", "requests")
        for path in sources:
            text = path.read_text()
            for token in forbidden:
                self.assertNotIn(token, text, path.name + ":" + token)
        makefile = (REPO / "c" / "Makefile").read_text()
        self.assertNotIn("c30e_cctv_export", makefile)


class F01InputIntegrityControls(unittest.TestCase):
    def test_45_scope_context_exact_length_hash_preserved(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "889")
            args = CLI.build_parser().parse_args(cli_args("889", files, root / "out"))
            bundle, model = CLI.prepare(args)
            ctx = load_json(CONTEXT)
            self.assertEqual(bundle["authority"]["scope_context_meta"]["byte_length"],
                             CONTEXT.stat().st_size)
            self.assertEqual(bundle["authority"]["scope_context_meta"]["sha256"],
                             C.sha256_bytes(CONTEXT.read_bytes()))
            self.assertEqual(CONTEXT.stat().st_size, 468)
            self.assertEqual(C.sha256_bytes(CONTEXT.read_bytes()),
                             "e8ea3489090d2610a7bae698859f71dd30a0bafa7ae729aec154f59eb88d30e5")
            inputs = {i["role"]: i for i in model["inputs"]}
            self.assertEqual(inputs["scope_context"]["byte_length"], 468)
            self.assertEqual(inputs["scope_context"]["sha256"],
                             "e8ea3489090d2610a7bae698859f71dd30a0bafa7ae729aec154f59eb88d30e5")

    def test_46_scope_context_snapshot_consistency_after_tamper(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "889")
            tmp_ctx = root / "scope-context.json"
            shutil.copyfile(CONTEXT, tmp_ctx)
            custom = [
                "--subject", "m5br1-889-on-metal",
                "--bindings", str(BINDINGS), "--descriptor", str(DESC),
                "--descriptor-digest", str(DESC_SHA),
                "--events", str(files["events"]), "--manifest", str(files["manifest"]),
                "--stats", str(files["stats"]), "--scope", str(files["scope"]),
                "--metadata", str(files["metadata"]),
                "--extraction", str(files["extraction"]),
                "--canonical-attestation", str(CANON_889),
                "--canonical-attestation"]  # placeholder; corrected below
            # build args explicitly so we control the tampered context path
            custom = [
                "--subject", "m5br1-889-on-metal",
                "--bindings", str(BINDINGS), "--descriptor", str(DESC),
                "--descriptor-digest", str(DESC_SHA),
                "--events", str(files["events"]), "--manifest", str(files["manifest"]),
                "--stats", str(files["stats"]), "--scope", str(files["scope"]),
                "--metadata", str(files["metadata"]),
                "--extraction", str(files["extraction"]),
                "--canonical-attestation", str(CANON_889),
            ]
            for path in HIST:
                custom += ["--historical", str(path)]
            custom += ["--scope-context", str(tmp_ctx), "--output", str(root / "out")]
            args = CLI.build_parser().parse_args(custom)
            bundle, model = CLI.prepare(args)
            before_footage = R.render_footage(model)
            before_ledger = R.render_ledger(model)
            raw = json.loads(tmp_ctx.read_bytes().decode("utf-8"))
            raw["whole_request_gpu_commands"] = 1
            # tamper with the file between verification and interpretation
            tmp_ctx.write_bytes(C.canonical_bytes(raw) + b"\n")
            # the already-built model must not re-read the file; outputs stable
            self.assertEqual(R.render_footage(model), before_footage)
            self.assertEqual(R.render_ledger(model), before_ledger)
            # and a fresh prepare against the tampered file must fail
            with self.assertRaises(C.ExportError):
                CLI.prepare(CLI.build_parser().parse_args(custom))

    def test_47_repeated_read_consistency_with_pre_read_snapshot(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "17")
            args = CLI.build_parser().parse_args(cli_args("17", files, root / "out"))
            bundle, model = CLI.prepare(args)
            self.assertEqual(len(bundle["historical_bytes"]), 0)
            self.assertEqual(bundle["authority"]["canonical_byte_length"],
                             len((PINS / "attest-m5a-17-canonical.json").read_bytes()))
            self.assertEqual(bundle["canonical_bytes"], (PINS / "attest-m5a-17-canonical.json").read_bytes())


class F02PrivacyControls(unittest.TestCase):
    def test_48_duplicate_json_key_diagnostic_hides_sentinel(self):
        sentinel = b'{"HARmless-SENTINEL":1,"HARmless-SENTINEL":2}'
        exc = expect_error("STRUCTURAL", lambda: C.strict_json(sentinel, "attestation"))
        self.assertNotIn(b"HARmless-SENTINEL".decode("utf-8"), exc.detail)

    def test_49_float_constant_diagnostic_hides_sentinel(self):
        exc = expect_error("STRUCTURAL", lambda: C.strict_json(b'{"a": NaN}', "x"))
        self.assertNotIn("NaN", exc.detail)

    def test_50_unknown_metadata_field_diagnostic_hides_sentinel(self):
        raw = {"format": "c30e-m5br1-logical-evidence-v1",
               "event_count": 1, "events_size": "1", "HARmless-SENTINEL": 1}
        exc = expect_error("STRUCTURAL", lambda: I.project_metadata(raw))
        self.assertNotIn("HARmless-SENTINEL", exc.detail)

    def test_51_hostile_label_diagnostic_hides_sentinel(self):
        blob = (E17 / "events.bin").read_bytes()
        d = descriptor()
        good = DEC.decode_events(blob, d, 17)
        gpu_idx = next(i for i, ev in enumerate(good)
                       if ev["header"]["event_family"]["code"] == 5)
        entry = next(e for e in d["fields"]["gpu"] if e["name"] == "pipeline_label")
        mutated = bytearray(blob)
        off = gpu_idx * 512 + entry["offset"]
        mutated[off:off + 8] = b"SENTINEL"
        exc = expect_error("PRIVACY", lambda: DEC.decode_events(bytes(mutated), d, 17))
        self.assertNotIn("SENTINEL", exc.detail)

    def test_52_unknown_subject_diagnostic_hides_sentinel(self):
        try:
            I.verify_subject_files(I.load_bindings(str(BINDINGS)), "HARmless-SENTINEL-subject",
                                   {})
        except C.ExportError as exc:
            self.assertNotIn("HARmless-SENTINEL-subject", exc.detail)
            self.assertEqual(exc.code, "AUTHORITY")
        else:
            raise AssertionError("expected ExportError")


class F03ProfileEnforcementControls(unittest.TestCase):
    def test_53_965_records_accepted(self):
        blob = (E889 / "events.bin").read_bytes()
        size = 512
        records = []
        for i in range(965):
            off = (i % 889) * size
            records.append(blob[off:off + size])
        full = b"".join(records)
        recs = DEC.decode_events(full, descriptor(), 965)
        self.assertEqual(len(recs), 965)

    def test_54_966_records_rejected(self):
        blob = (E889 / "events.bin").read_bytes()
        size = 512
        full = b"".join(blob[(i % 889) * size:(i % 889) * size + size] for i in range(966))
        expect_error("LIMIT", lambda: DEC.decode_events(full, descriptor(), 966))

    def test_55_profile_constant_is_965(self):
        self.assertEqual(C.MAX_EVENTS, 965)
        self.assertEqual(C.MAX_EVENT_FILE_BYTES, 965 * 512)


class F04LedgerContractControls(unittest.TestCase):
    def test_56_ledger_meta_record_kind(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "17")
            out = root / "out"
            run_export("17", files, out)
            first = json.loads((out / "ledger.jsonl").read_text().splitlines()[0])
            self.assertEqual(first["record_kind"], "ledger_meta")
            self.assertEqual(first["profile"], C.EXPORT_PROFILE)
            self.assertEqual(first["camera_profile"], C.CAMERA_PROFILE)
            self.assertEqual(first["subject_classification"]["code"], 2)
            self.assertEqual(first["subject_classification"]["name"], "COMPLETE_FOR_PROFILE")
            self.assertEqual(first["subject_classification"]["unqualified_mask"], 0)
            self.assertIn("IDENTITY", first["subject_classification"]["dimensions_evaluated_names"])
            self.assertIn("source_binding", first)
            self.assertIn("limitations", first)
            self.assertIn("coverage", first)
            self.assertIn("findings_availability", first)
            self.assertEqual(first["coverage"]["conservation_authority"],
                             "verbatim_no_exporter_conservation_verdict")

    def test_57_ledger_one_line_per_source_event_in_order(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "889")
            out = root / "out"
            run_export("889", files, out)
            lines = (out / "ledger.jsonl").read_text().splitlines()
            self.assertEqual(len(lines), 1 + 889 + 6)
            refs = []
            for line in lines[1:1 + 889]:
                obj = json.loads(line)
                family = obj["header"]["event_family"]["code"]
                expected_kind = {
                    1: "task_observation", 2: "relationship_observation", 3: "cpu_observation",
                    4: "sync_observation", 5: "gpu_observation", 6: "resource_observation",
                    7: "observer_observation", 8: "phase_observation", 9: "request_observation",
                }.get(family, "other_observation")
                self.assertEqual(obj["record_kind"], expected_kind)
                refs.append((obj["record_ref"]["record_index"], obj["record_ref"]["byte_offset"],
                             obj["record_ref"]["byte_length"]))
            self.assertEqual([r[0] for r in refs], list(range(889)))
            self.assertEqual([int(r[1]) for r in refs], [r[0] * 512 for r in refs])
            self.assertTrue(all(r[2] == 512 for r in refs))

    def test_58_cross_output_consistency_verified(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "889")
            out = root / "out"
            run_export("889", files, out)
            footage = json.loads((out / "footage.json").read_text())
            first = json.loads((out / "ledger.jsonl").read_text().splitlines()[0])
            self.assertEqual(footage["export_id"], first["export_id"])
            self.assertEqual(footage["limitations"], first["limitations"])
            self.assertEqual(
                footage["coverage"]["entire_model_request"]["status"],
                first["coverage"]["entire_model_request"]["status"])
            self.assertEqual(
                footage["coverage"]["entire_model_request"]["reason"],
                first["coverage"]["entire_model_request"]["reason"])
            self.assertEqual(footage["source_summary"]["stats_interpretation"],
                             first["coverage"]["conservation_authority"])


class F04BR2Controls(unittest.TestCase):
    def _prepare_889(self, root):
        files = copy_subject(root, "889")
        args = cli_args("889", files, root / "out")
        parsed = CLI.build_parser().parse_args(args)
        bundle, model = CLI.prepare(parsed)
        footage = R.render_footage(model)
        ledger = R.render_ledger(model)
        return bundle, model, footage, ledger

    def _mutate_first_meta(self, ledger, fn):
        lines = ledger.decode().splitlines()
        first = json.loads(lines[0])
        fn(first)
        lines[0] = C.canonical_bytes(first).decode().rstrip("\n")
        return ("\n".join(lines) + "\n").encode()

    def test_59_ledger_interrupted_mask_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            def fn(first): first["subject_classification"]["dimensions_interrupted_mask"] = 32
            ledger2 = self._mutate_first_meta(ledger, fn)
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_60_ledger_observed_events_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            def fn(first): first["coverage"]["observed_records"]["events"] = 1
            ledger2 = self._mutate_first_meta(ledger, fn)
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_61_ledger_descriptor_sha_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            def fn(first): first["source_binding"]["descriptor_sha256"] = "0" * 64
            ledger2 = self._mutate_first_meta(ledger, fn)
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_62_first_event_record_kind_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            obj = json.loads(lines[1])
            obj["record_kind"] = "other_observation"
            lines[1] = C.canonical_bytes(obj).decode().rstrip("\n")
            ledger2 = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_63_historical_override_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            obj = json.loads(lines[-1])
            obj["does_not_override_canonical"] = False
            lines[-1] = C.canonical_bytes(obj).decode().rstrip("\n")
            ledger2 = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_64_standalone_input_digest_bindings_present(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "17")
            out = root / "out"
            run_export("17", files, out)
            first = json.loads((out / "ledger.jsonl").read_text().splitlines()[0])
            self.assertIn("inputs", first)
            roles = {"role": None}
            self.assertTrue(len(first["inputs"]) >= 5)
            by_role = {}
            for item in first["inputs"]:
                self.assertIn("instance", item)
                self.assertIn("byte_length", item)
                self.assertIn("sha256", item)
                self.assertEqual(len(item["sha256"]), 64)
                self.assertIsInstance(item["byte_length"], int)
                self.assertGreater(item["byte_length"], 0)
                by_role[item["role"]] = item
            self.assertIn("events", by_role)
            self.assertEqual(by_role["events"]["byte_length"], 17 * 512)
            events_sha = by_role["events"]["sha256"]
            self.assertEqual(events_sha, C.sha256_bytes(files["events"].read_bytes()))

    def test_65_absent_input_digest_bindings_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            first = json.loads(lines[0])
            del first["inputs"]
            lines[0] = C.canonical_bytes(first).decode().rstrip("\n")
            ledger2 = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_66_incorrect_input_digest_bindings_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            def fn(first):
                first["inputs"][0]["sha256"] = "f" * 64
            ledger2 = self._mutate_first_meta(ledger, fn)
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_67_publication_failure_blocks_output(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "17")
            out = root / "out"
            args = cli_args("17", files, out)
            parsed = CLI.build_parser().parse_args(args)
            bundle, model = CLI.prepare(parsed)
            footage = R.render_footage(model)
            ledger = R.render_ledger(model)
            # inject contradiction: helper emits valid-looking ledger but with
            # mutation, then ensure publish fails and target does not exist.
            lines = ledger.decode().splitlines()
            first = json.loads(lines[0])
            first["coverage"]["observed_records"]["events"] = 999
            lines[0] = C.canonical_bytes(first).decode().rstrip("\n")
            bad_ledger = ("\n".join(lines) + "\n").encode()
            payloads = {
                "footage.json": footage,
                "review.md": R.render_review(model),
                "sequence.svg": R.render_svg(model),
                "ledger.jsonl": bad_ledger,
            }
            with self.assertRaises(C.ExportError):
                CLI.publish(str(out), payloads, model)
            self.assertFalse(out.exists())
            self.assertEqual([p for p in root.iterdir() if p.name.startswith(".c30e-export-")], [])


class F04BR3Controls(unittest.TestCase):
    def _prepare_889(self, root):
        files = copy_subject(root, "889")
        args = cli_args("889", files, root / "out")
        parsed = CLI.build_parser().parse_args(args)
        bundle, model = CLI.prepare(parsed)
        footage = R.render_footage(model)
        ledger = R.render_ledger(model)
        return bundle, model, footage, ledger

    def _mutate_meta(self, ledger, fn):
        lines = ledger.decode().splitlines()
        first = json.loads(lines[0])
        fn(first)
        lines[0] = C.canonical_bytes(first).decode().rstrip("\n")
        return ("\n".join(lines) + "\n").encode()

    def _find_line(self, ledger, kind):
        lines = ledger.decode().splitlines()
        for i, line in enumerate(lines):
            if json.loads(line).get("record_kind") == kind:
                return lines, i
        raise AssertionError("no line of kind " + kind)

    def _mutate_line(self, ledger, kind, mutate):
        lines = ledger.decode().splitlines()
        for i, line in enumerate(lines):
            obj = json.loads(line)
            if obj.get("record_kind") == kind:
                mutate(obj)
                lines[i] = C.canonical_bytes(obj).decode().rstrip("\n")
                return ("\n".join(lines) + "\n").encode()
        raise AssertionError("no line of kind " + kind)

    def test_68_unqualified_names_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            ledger2 = self._mutate_meta(ledger, lambda first: first["subject_classification"].__setitem__("unqualified_names", []))
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_69_completeness_established_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            ledger2 = self._mutate_meta(ledger, lambda first: first["subject_classification"].__setitem__("completeness_established", True))
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_70_findings_total_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            ledger2 = self._mutate_meta(ledger, lambda first: first.__setitem__("findings_total", 332))
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_71_gpu_duration_claim_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            def fn(obj): obj["semantics"]["duration_claim"] = 42
            ledger2 = self._mutate_line(ledger, "gpu_observation", fn)
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_72_historical_export_id_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            obj = json.loads(lines[-1])
            obj["export_id"] = "0" * 64
            lines[-1] = C.canonical_bytes(obj).decode().rstrip("\n")
            ledger2 = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_73_historical_record_kind_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            obj = json.loads(lines[-1])
            obj["record_kind"] = "gpu_observation"
            lines[-1] = C.canonical_bytes(obj).decode().rstrip("\n")
            ledger2 = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_74_footage_input_digest_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            a = json.loads(footage)
            a["inputs"][0]["sha256"] = "0" * 64
            bad_footage = C.canonical_bytes(a) + b"\n"
            with self.assertRaises(C.ExportError):
                CLI.cross_check(bad_footage, ledger, model)

    def test_75_nested_field_removed_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            obj = json.loads(lines[1])
            del obj["payload"]["source_symbol"]
            lines[1] = C.canonical_bytes(obj).decode().rstrip("\n")
            ledger2 = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_76_unexpected_field_added_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            ledger2 = self._mutate_meta(ledger, lambda first: first.__setitem__("unexpected_field", "x"))
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_77_common_envelope_metadata_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            obj = json.loads(lines[1])
            obj["schema"] = "wrong.schema/1"
            lines[1] = C.canonical_bytes(obj).decode().rstrip("\n")
            ledger2 = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_78_incorrect_unavailable_timing_semantics_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            def fn(obj): obj["semantics"]["gpu_execution_interval"] = "UNAVAILABLE"
            ledger2 = self._mutate_line(ledger, "gpu_observation", fn)
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_79_contradictory_historical_content_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            obj = json.loads(lines[-1])
            obj["findings_written"] = 999
            lines[-1] = C.canonical_bytes(obj).decode().rstrip("\n")
            ledger2 = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, ledger2, model)

    def test_80_publication_failure_fabricated_gpu_duration(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "17")
            out = root / "out"
            args = cli_args("17", files, out)
            parsed = CLI.build_parser().parse_args(args)
            bundle, model = CLI.prepare(parsed)
            footage = R.render_footage(model)
            ledger = R.render_ledger(model)
            lines = ledger.decode().splitlines()
            mutated = False
            for i, line in enumerate(lines):
                obj = json.loads(line)
                if obj.get("record_kind") == "gpu_observation":
                    obj["semantics"]["duration_claim"] = 42
                    lines[i] = C.canonical_bytes(obj).decode().rstrip("\n")
                    mutated = True
                    break
            self.assertTrue(mutated)
            bad_ledger = ("\n".join(lines) + "\n").encode()
            payloads = {
                "footage.json": footage,
                "review.md": R.render_review(model),
                "sequence.svg": R.render_svg(model),
                "ledger.jsonl": bad_ledger,
            }
            with self.assertRaises(C.ExportError):
                CLI.publish(str(out), payloads, model)
            self.assertFalse(out.exists())
            self.assertEqual([p for p in root.iterdir() if p.name.startswith(".c30e-export-")], [])

    def test_81_publication_failure_incorrect_footage_digest(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = copy_subject(root, "17")
            out = root / "out"
            args = cli_args("17", files, out)
            parsed = CLI.build_parser().parse_args(args)
            bundle, model = CLI.prepare(parsed)
            footage = R.render_footage(model)
            ledger = R.render_ledger(model)
            a = json.loads(footage)
            a["inputs"][0]["sha256"] = "0" * 64
            bad_footage = C.canonical_bytes(a) + b"\n"
            payloads = {
                "footage.json": bad_footage,
                "review.md": R.render_review(model),
                "sequence.svg": R.render_svg(model),
                "ledger.jsonl": ledger,
            }
            with self.assertRaises(C.ExportError):
                CLI.publish(str(out), payloads, model)
            self.assertFalse(out.exists())
            self.assertEqual([p for p in root.iterdir() if p.name.startswith(".c30e-export-")], [])


class F04BR3R1Controls(unittest.TestCase):
    def _prepare_889(self, root):
        files = copy_subject(root, "889")
        args = cli_args("889", files, root / "out")
        parsed = CLI.build_parser().parse_args(args)
        bundle, model = CLI.prepare(parsed)
        return bundle, model, R.render_footage(model), R.render_ledger(model)

    def test_82_completeness_established_int_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            first = json.loads(lines[0])
            first["subject_classification"]["completeness_established"] = 0
            lines[0] = C.canonical_bytes(first).decode().rstrip("\n")
            bad = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, bad, model)

    def test_83_historical_override_int_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            obj = json.loads(lines[-1])
            obj["does_not_override_canonical"] = 1
            lines[-1] = C.canonical_bytes(obj).decode().rstrip("\n")
            bad = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, bad, model)

    def test_84_classification_code_false_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            lines = ledger.decode().splitlines()
            first = json.loads(lines[0])
            first["subject_classification"]["code"] = False
            lines[0] = C.canonical_bytes(first).decode().rstrip("\n")
            bad = ("\n".join(lines) + "\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, bad, model)

    def test_85_crlf_delimiters_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            bad = ledger.decode().replace("\n", "\r\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, bad, model)

    def test_86_missing_final_lf_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model, footage, ledger = self._prepare_889(root)
            bad = ledger.decode().rstrip("\n").encode()
            with self.assertRaises(C.ExportError):
                CLI.cross_check(footage, bad, model)
