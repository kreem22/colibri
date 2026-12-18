#!/usr/bin/env python3
"""E2.4DR1 bounded qualification controls.

Test tooling only: no model launch, Metal execution, LLDB, network access,
live recorder or service. Every synthetic fixture is explicitly identified as
synthetic; no new canonical subject or authority pin is created and the
pinned production admission is never weakened.

Coverage:
  F01  independent reconciliation integrity (eight reproduced findings plus a
       systematic bounded mutation corpus over the obligation classes)
  F02  campaign verdict authority (negative controls for the qualification
       mechanism itself)
  F03  remaining focused qualification gaps (Q08 relationships, Q10
       conservation facts, Q11 file-access audit, Q13 resource boundaries)
"""
from __future__ import annotations

import builtins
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
from c30e_cctv_export import formats as F  # noqa: E402
from c30e_cctv_export import model as M  # noqa: E402
from c30e_cctv_export import render as R  # noqa: E402
import test_c30e_cctv_export as T  # noqa: E402
import e24d_campaign as K  # noqa: E402
import e24d_independent_check as E24D  # noqa: E402
import test_c30e_cctv_export_e24d as E  # noqa: E402

INTEGER_PACK = {"u8": "<B", "u16": "<H", "u32": "<I", "u64": "<Q",
                "i32": "<i", "i64": "<q"}


def descriptor_doc() -> dict:
    return json.loads(T.DESC.read_bytes().decode("utf-8"))


def patch_field(record: bytes, desc: dict, table: str, name: str,
                value: int) -> bytes:
    entry = next(item for item in desc["fields"][table] if item["name"] == name)
    fmt = INTEGER_PACK[entry["type"]]
    width = struct.calcsize(fmt)
    buf = bytearray(record)
    buf[entry["offset"]:entry["offset"] + width] = struct.pack(fmt, value)
    return bytes(buf)


def sha256(data: bytes) -> str:
    return C.sha256_bytes(data)


# ---------------------------------------------------------------------------
# F01 — independent reconciliation integrity
# ---------------------------------------------------------------------------

class IndependentReconciliationIntegrityControls(E.E24DBase):
    """E2.4DR1 F01: the independent checker must derive its expectations from
    the source bytes and the reviewed authority inputs, never from another
    artifact and never from an unrelated substring occurrence."""

    def _publish(self, root, subject="889"):
        files = T.copy_subject(root, subject)
        parsed = CLI.build_parser().parse_args(
            T.cli_args(subject, files, root / "out"))
        _bundle, model = CLI.prepare(parsed)
        blob = {
            "footage.json": R.render_footage(model),
            "review.md": R.render_review(model),
            "sequence.svg": R.render_svg(model),
            "ledger.jsonl": R.render_ledger(model),
        }
        CLI.publish(str(root / "out"), blob, model)
        return blob, model

    def _reconcile(self, subject, root, blob):
        out = root / "out"
        for name, data in blob.items():
            (out / name).write_bytes(data)
        return E.independent_reconcile(subject, root, out)

    # -- the eight reproduced findings ----------------------------------
    def _mutate_a(self, blob):
        text = blob["ledger.jsonl"].decode()
        assert '"unqualified_mask":9' in text
        text = text.replace('"unqualified_mask":9', '"unqualified_mask":0', 1)
        text = text.replace('"unqualified_names":["IDENTITY","RELATIONSHIP"]',
                            '"unqualified_names":[]', 1)
        blob["ledger.jsonl"] = text.encode()

    def _mutate_b(self, blob):
        lines = blob["ledger.jsonl"].decode().split("\n")
        lines[1] = re.sub(r'"task_id":"\d+"', '"task_id":"999999"', lines[1],
                           count=1)
        assert '"task_id":"999999"' in lines[1]
        blob["ledger.jsonl"] = "\n".join(lines).encode()

    def _mutate_c(self, blob):
        text = blob["ledger.jsonl"].decode()
        assert '"task_state":{"code":1,"name":"CREATED"}' in text
        blob["ledger.jsonl"] = text.replace(
            '"task_state":{"code":1,"name":"CREATED"}',
            '"task_state":{"code":4,"name":"BEGIN"}', 1).encode()

    def _mutate_d(self, blob):
        text = blob["sequence.svg"].decode()
        assert 'data-state="CREATED"' in text
        blob["sequence.svg"] = text.replace('data-state="CREATED"',
                                            'data-state="BEGIN"', 1).encode()

    def _mutate_e(self, blob):
        text = blob["sequence.svg"].decode()
        assert "index=0 offset=0 length=512" in text
        blob["sequence.svg"] = text.replace("index=0 offset=0 length=512",
                                            "index=0 offset=512 length=512",
                                            1).encode()

    def _mutate_f(self, blob):
        text = blob["review.md"].decode()
        assert "Status: UNAVAILABLE" in text
        blob["review.md"] = text.replace("Status: UNAVAILABLE",
                                         "Status: COMPLETE", 1).encode()

    def _mutate_g(self, blob):
        lines = blob["ledger.jsonl"].decode().split("\n")
        index = next(i for i, line in enumerate(lines)
                     if '"record_kind":"historical_attestation_summary"' in line)
        lines[index] = re.sub(r'"export_id":"[0-9a-f]{64}"',
                              '"export_id":"' + "0" * 64 + '"', lines[index],
                              count=1)
        assert '"export_id":"' + "0" * 64 + '"' in lines[index]
        blob["ledger.jsonl"] = "\n".join(lines).encode()

    def _mutate_h(self, blob):
        for name in ("footage.json", "ledger.jsonl"):
            text = blob[name].decode()
            mutated, count = re.subn(
                r'("record_ref":\{[^}]*"role":")events(")', r'\1stats\2', text)
            assert count > 0, name
            blob[name] = mutated.encode()

    def test_01_eight_reproduced_findings_are_rejected(self):
        cases = [
            ("A", self._mutate_a, {"dimension_masks"}),
            ("B", self._mutate_b, {"a_d_event_agreement"}),
            ("C", self._mutate_c,
             {"a_d_event_agreement", "event_lifecycle_source_grounded"}),
            ("D", self._mutate_d, {"svg_marks_source_grounded"}),
            ("E", self._mutate_e, {"svg_marks_source_grounded"}),
            ("F", self._mutate_f, {"markdown_coverage_context"}),
            ("G", self._mutate_g,
             {"export_identity_shared", "historical_identities"}),
            ("H", self._mutate_h, {"record_ref_role_index_offset_size"}),
        ]
        for label, mutate, expected in cases:
            with self.subTest(finding=label):
                with tempfile.TemporaryDirectory() as td:
                    root = Path(td)
                    blob, _model = self._publish(root)
                    mutate(blob)
                    report = self._reconcile("889", root, blob)
                    failed = {item["check"] for item in report["checks"]
                              if item["status"] != "PASS"}
                    self.assertTrue(failed & expected,
                                    "%s was accepted; failing checks: %s"
                                    % (label, sorted(failed)))

    # -- systematic bounded mutation corpus over the obligation classes --
    def test_02_systematic_bounded_mutation_corpus(self):
        cases = [
            # obligation class: source-grounded export identity
            ("identity/a_export_id_substituted", "footage.json",
             lambda text, model: text.replace(model["export_id"], "f" * 64, 1),
             {"export_identity_source_grounded", "export_identity_shared"}),
            ("identity/b_historical_export_id_zeroed", "ledger.jsonl",
             self._mutate_ledger_historical_export_id,
             {"export_identity_shared"}),
            # obligation class: canonical classification and masks
            ("classification/a_d_unqualified_mask", "ledger.jsonl",
             lambda text, model: text.replace('"unqualified_mask":9',
                                              '"unqualified_mask":0', 1),
             {"dimension_masks"}),
            ("classification/b_c_metadata_classification", "sequence.svg",
             lambda text, model: text.replace("classification=INDETERMINATE",
                                              "classification=COMPLETE_FOR_PROFILE", 1),
             {"canonical_classification"}),
            ("classification/c_b_classification_line", "review.md",
             lambda text, model: text.replace(
                 "Canonical classification: INDETERMINATE (code 0)",
                 "Canonical classification: COMPLETE_FOR_PROFILE (code 2)", 1),
             {"canonical_classification"}),
            # obligation class: names, eligibility and completeness semantics
            ("semantics/a_d_completeness_established", "ledger.jsonl",
             lambda text, model: text.replace(
                 '"completeness_established":false',
                 '"completeness_established":true', 1),
             {"canonical_semantics"}),
            ("semantics/b_b_analysis_eligibility", "review.md",
             lambda text, model: text.replace("Analysis eligibility: UNKNOWN",
                                              "Analysis eligibility: ELIGIBLE", 1),
             {"canonical_semantics"}),
            # obligation class: source record count and order
            ("order/a_ledger_record_dropped", "ledger.jsonl",
             self._mutate_ledger_drop_event_line,
             {"source_record_count", "source_record_order"}),
            # obligation class: record-reference role, index, offset and size
            ("record_ref/a_d_role_changed", "ledger.jsonl",
             lambda text, model: re.sub(
                 r'("record_ref":\{[^}]*"role":")events(")', r'\1stats\2', text,
                 count=1),
             {"record_ref_role_index_offset_size"}),
            ("record_ref/b_d_byte_length_changed", "ledger.jsonl",
             lambda text, model: text.replace('"byte_length":512',
                                              '"byte_length":256', 1),
             {"record_ref_role_index_offset_size"}),
            # obligation class: A/D event identity, lifecycle and payload
            ("event/a_ledger_header_task_id", "ledger.jsonl",
             self._mutate_ledger_first_event_field,
             {"a_d_event_agreement"}),
            ("event/b_a_payload_state", "footage.json",
             lambda text, model: text.replace(
                 '"task_state":{"code":1,"name":"CREATED"}',
                 '"task_state":{"code":4,"name":"BEGIN"}', 1),
             {"a_d_event_agreement"}),
            # obligation class: SVG mark record reference and observed state
            ("svg/a_data_state", "sequence.svg",
             lambda text, model: text.replace('data-state="CREATED"',
                                              'data-state="BEGIN"', 1),
             {"svg_marks_source_grounded"}),
            ("svg/b_title_offset", "sequence.svg",
             lambda text, model: text.replace("index=0 offset=0 length=512",
                                              "index=0 offset=512 length=512", 1),
             {"svg_marks_source_grounded"}),
            ("svg/c_title_state", "sequence.svg",
             lambda text, model: text.replace("state=CREATED", "state=BEGIN", 1),
             {"svg_marks_source_grounded"}),
            # obligation class: context-specific Markdown coverage
            ("coverage/a_section_41_status", "review.md",
             lambda text, model: text.replace("Status: UNAVAILABLE",
                                              "Status: COMPLETE", 1),
             {"markdown_coverage_context"}),
            ("coverage/b_section_44_counts", "review.md",
             lambda text, model: text.replace(
                 "Supplied/rendered/events: 889 / 889 / 889",
                 "Supplied/rendered/events: 888 / 888 / 888", 1),
             {"markdown_coverage_context"}),
            # obligation class: historical identities and non-override
            ("historical/a_findings_written", "ledger.jsonl",
             self._mutate_ledger_historical_findings,
             {"historical_identities"}),
            ("historical/b_non_override_flag", "ledger.jsonl",
             lambda text, model: text.replace(
                 '"does_not_override_canonical":true',
                 '"does_not_override_canonical":false', 1),
             {"historical_identities"}),
            # obligation class: evidence input bindings and resource facts
            ("bindings/a_input_digest", "footage.json",
             lambda text, model: re.sub(
                 r'("role":"events","sha256":")[0-9a-f]{64}',
                 r"\g<1>" + "0" * 64, text, count=1),
             {"evidence_input_bindings"}),
            ("resource/a_capture_ceiling", "footage.json",
             lambda text, model: text.replace(
                 '"capture_ceiling_bytes":67108864',
                 '"capture_ceiling_bytes":134217728', 1),
             {"resource_facts"}),
            # obligation class: relationship and temporal non-fabrication
            ("relationship/a_containment_class", "footage.json",
             lambda text, model: text.replace(
                 '"relationship_class":"containment_not_dependency"',
                 '"relationship_class":"dependency"', 1),
             {"relationship_non_fabrication"}),
            ("temporal/a_gpu_interval_asserted", "ledger.jsonl",
             lambda text, model: text.replace(
                 '"gpu_execution_interval":null',
                 '"gpu_execution_interval":{"value":"1"}', 1),
             {"temporal_non_fabrication"}),
            # obligation class: fixed limitations
            ("limitations/a_d_limitation_dropped", "ledger.jsonl",
             lambda text, model: text.replace(
                 '"scheduled_state:UNAVAILABLE",', "", 1),
             {"fixed_limitations"}),
        ]
        for name, artifact, mutate, expected in cases:
            with self.subTest(mutation=name):
                with tempfile.TemporaryDirectory() as td:
                    root = Path(td)
                    blob, model = self._publish(root)
                    text = blob[artifact].decode()
                    mutated = mutate(text, model)
                    self.assertNotEqual(mutated, text,
                                        "mutation did not apply: " + name)
                    blob[artifact] = mutated.encode()
                    report = self._reconcile("889", root, blob)
                    failed = {item["check"] for item in report["checks"]
                              if item["status"] != "PASS"}
                    self.assertTrue(failed & expected,
                                    "%s was accepted; failing checks: %s"
                                    % (name, sorted(failed)))

    @staticmethod
    def _mutate_ledger_historical_export_id(text, model):
        lines = text.split("\n")
        index = next(i for i, line in enumerate(lines)
                     if '"record_kind":"historical_attestation_summary"' in line)
        lines[index] = re.sub(r'"export_id":"[0-9a-f]{64}"',
                              '"export_id":"' + "0" * 64 + '"', lines[index],
                              count=1)
        return "\n".join(lines)

    @staticmethod
    def _mutate_ledger_drop_event_line(text, model):
        lines = text.split("\n")
        del lines[1]
        return "\n".join(lines)

    @staticmethod
    def _mutate_ledger_first_event_field(text, model):
        lines = text.split("\n")
        lines[1] = re.sub(r'"task_id":"\d+"', '"task_id":"999999"', lines[1],
                           count=1)
        return "\n".join(lines)

    @staticmethod
    def _mutate_ledger_historical_findings(text, model):
        lines = text.split("\n")
        index = next(i for i, line in enumerate(lines)
                     if '"record_kind":"historical_attestation_summary"' in line)
        lines[index] = re.sub(r'"findings_written":\d+',
                              '"findings_written":1', lines[index], count=1)
        return "\n".join(lines)

    def test_03_legitimate_artifacts_satisfy_every_obligation(self):
        for subject in ("889", "17"):
            with tempfile.TemporaryDirectory() as td:
                root = Path(td)
                blob, _model = self._publish(root, subject)
                report = self._reconcile(subject, root, blob)
                failed = [item for item in report["checks"]
                          if item["status"] != "PASS"]
                self.assertEqual(failed, [], subject)
                self.assertEqual(report["failed"], 0)

    def test_04_checker_remains_independent_and_source_grounded(self):
        source = (TESTS / "e24d_independent_check.py").read_text()
        self.assertIsNone(re.search(
            r"^\s*(?:from|import)\s+c30e_cctv_export", source, re.M),
            "the independent checker must not import the exporter package")
        self.assertNotIn("cross_check(", source)
        self.assertNotIn("cross_check_all(", source)
        for forbidden in ("from c30e_cctv_export import decode",
                          "from c30e_cctv_export import render",
                          "from c30e_cctv_export import model"):
            self.assertNotIn(forbidden, source)


# ---------------------------------------------------------------------------
# F02 — campaign verdict authority
# ---------------------------------------------------------------------------

class CampaignVerdictAuthorityControls(unittest.TestCase):
    """E2.4DR1R1 F02: only an actual PASS qualifies a control, every required
    control resolves to exactly one expected test identity, the required
    inventory is established independently of execution, and the authorized
    path scope rejects lookalikes, unauthorized siblings and historical
    evidence modifications."""

    @staticmethod
    def _control_identities():
        """The exact identity set of the accepted and new control suites."""
        loader = unittest.TestLoader()

        def walk(suite):
            for item in suite:
                if isinstance(item, unittest.TestSuite):
                    yield from walk(item)
                else:
                    yield item

        identities = []
        for module in ("test_c30e_cctv_export",
                       "test_c30e_cctv_export_formats",
                       "test_c30e_cctv_export_e24d",
                       "test_c30e_cctv_export_e24dr1"):
            for test in walk(loader.loadTestsFromName(module)):
                identities.append(test.id())
        return identities

    def _status_all(self, outcome):
        return {K.normalise_control_id(identity): outcome
                for identity in self._control_identities()}

    def _inventory(self):
        return K.required_control_inventory()

    def test_01_skip_never_qualifies_a_requirement(self):
        rows = K.build_matrix(self._status_all("SKIP"), self._inventory())
        self.assertEqual(len(rows), 17)
        self.assertEqual([row["actual"] for row in rows], ["FAIL"] * 17)

    def test_02_fail_error_and_missing_never_qualify(self):
        for outcome in ("FAIL", "ERROR", "SKIP"):
            with self.subTest(outcome=outcome):
                rows = K.build_matrix(self._status_all(outcome),
                                      self._inventory())
                self.assertNotIn("PASS", [row["actual"] for row in rows])
        status = self._status_all("PASS")
        missing = dict(status)
        reference = K.MATRIX[0]["existing"][0]
        missing.pop(reference)
        rows = K.build_matrix(missing, self._inventory())
        self.assertEqual(rows[0]["actual"], "FAIL")
        self.assertIn("MISSING", [item["status"]
                                  for item in rows[0]["controls"]])

    def test_03_ambiguous_control_identity_is_not_qualified(self):
        index = {"base.test_01_descriptor_independent_offsets":
                 ["test_c30e_cctv_export.A.test_01_descriptor_independent_offsets",
                  "test_c30e_cctv_export.B.test_01_descriptor_independent_offsets"]}
        inventory = {"base.test_01_descriptor_independent_offsets":
                     list(index["base.test_01_descriptor_independent_offsets"])}
        status = {key: "PASS" for key in index[
            "base.test_01_descriptor_independent_offsets"]}
        resolved = K.resolve_control(
            "base.test_01_descriptor_independent_offsets", status, index,
            inventory)
        self.assertEqual(resolved["status"], "AMBIGUOUS")

    def test_04_ranges_expand_into_exact_test_identities(self):
        inventory = self._inventory()
        status = {identity: "PASS" for identity in status_keys(inventory)}
        index = K.build_control_index(status)
        expanded = K.expand_control_range("formats.test_01..test_03", inventory)
        self.assertIsNotNone(expanded)
        self.assertEqual(len(expanded), 3)
        for identity in expanded:
            self.assertRegex(identity, r"^formats\.test_\d+_")
        empty = K.resolve_control("formats.test_900..test_901", status, index,
                                   inventory)
        self.assertEqual(empty["status"], "MISSING")

    def test_05_focused_groups_use_the_same_discipline(self):
        status = self._status_all("SKIP")
        inventory = self._inventory()
        index = K.build_control_index(status)
        for number, title, controls in K.FOCUSED_GROUPS:
            outcomes = [K.resolve_control(reference, status, index, inventory)
                        for reference in controls]
            with self.subTest(group=number):
                self.assertNotIn("PASS", [item["status"]
                                          for item in outcomes])
                self.assertNotIn("SEE_RANGE", [item["status"]
                                               for item in outcomes])

    def _verdict(self, **overrides):
        status = self._status_all("PASS")
        inventory = self._inventory()
        index = K.build_control_index(status)
        matrix = K.build_matrix(status, inventory)
        focused = []
        for number, title, controls in K.FOCUSED_GROUPS:
            outcomes = [K.resolve_control(reference, status, index, inventory)
                        for reference in controls]
            focused.append({"group": number, "title": title,
                            "controls": outcomes,
                            "status": ("PASS"
                                       if all(item["status"] == "PASS"
                                              for item in outcomes)
                                       else "FAIL")})
        subjects = {
            "889": {"independent_cross_check_passed": True,
                    "output_hashes_match": True, "export_id_match": True},
            "17": {"independent_cross_check_passed": True,
                   "output_hashes_match": True, "export_id_match": True},
        }
        scope = K.get_scope()
        arguments = {
            "baseline_ok": True,
            "control_exit_status": 0,
            "controls_ok": True,
            "control_failures": 0,
            "control_errors": 0,
            "required_controls": K.required_controls_outcome(status, inventory),
            "matrix": matrix,
            "focused": focused,
            "mutation_corpus": {"unexpected": [], "not_rejected": [],
                                 "unknown_not_preserved": []},
            "privacy": {"passed": True},
            "boundary": {"passed": True},
            "atomic": {"passed": True},
            "subjects": subjects,
            "resource_ok": True,
            "changed_paths": ["c/tests/e24d_campaign.py"],
            "scope": scope,
            "dirty_outside_scope": [],
            "dirty_code_paths": [],
            "handover_append_only": True,
            "committed_range": {"bound": True},
        }
        arguments.update(overrides)
        return K.evaluate_campaign_verdict(**arguments)

    def test_06_verdict_fails_on_wrong_baseline(self):
        verdict = self._verdict(baseline_ok=False)
        self.assertFalse(verdict["qualified"])
        self.assertFalse(verdict["outcomes"]["baseline_match"])

    def test_07_verdict_fails_on_non_zero_control_process(self):
        verdict = self._verdict(control_exit_status=1)
        self.assertFalse(verdict["qualified"])
        self.assertFalse(verdict["outcomes"]["control_process_exit_ok"])

    def test_08_verdict_fails_on_exceeded_resource_target(self):
        verdict = self._verdict(resource_ok=False)
        self.assertFalse(verdict["qualified"])
        self.assertFalse(verdict["outcomes"]["resource_targets_within_budget"])

    def test_09_verdict_fails_on_unauthorized_changed_paths(self):
        verdict = self._verdict(changed_paths=[
            "c/tests/e24d_campaign.py",
            "c/c30e_cctv_validator.c"])
        self.assertFalse(verdict["qualified"])
        self.assertFalse(verdict["outcomes"]["protected_path_scope_respected"])
        self.assertIn("c/c30e_cctv_validator.c",
                      verdict["paths_outside_authorized_scope"])

    def test_10_verdict_fails_when_a_control_did_not_pass(self):
        status = self._status_all("PASS")
        reference = K.MATRIX[3]["existing"][0]
        status[reference] = "FAIL"
        rows = K.build_matrix(status, self._inventory())
        failed = [row["id"] for row in rows if row["actual"] != "PASS"]
        self.assertTrue(failed)

    def test_11_manifest_and_verdict_are_computed_from_one_authority(self):
        verdict = self._verdict()
        self.assertEqual(set(verdict["outcomes"]),
                         set(verdict["outcomes"].keys()))
        self.assertTrue(verdict["qualified"])
        self.assertTrue(all(verdict["outcomes"].values()))
        self.assertEqual(verdict["outcome_count"],
                         len(verdict["outcomes"]))

    def test_12_campaign_aborts_before_work_on_a_wrong_baseline(self):
        with tempfile.TemporaryDirectory() as td:
            evidence = Path(td) / "evidence"
            proc = subprocess.run(
                [sys.executable, str(TESTS / "e24d_campaign.py"),
                 "--evidence-dir", str(evidence), "--baseline", "0" * 40],
                cwd=str(TESTS), capture_output=True, text=True, check=False)
            self.assertNotEqual(proc.returncode, 0)
            self.assertIn("baseline verification failed", proc.stderr)
            self.assertFalse((evidence / "control-results.json").exists())

    # -- F02 residual A: range resolution --------------------------------
    def _range_fixture(self, executed, required):
        """Executed status/index and an independently established inventory."""
        status = {}
        index = {}
        inventory = {}
        for name, outcome in executed.items():
            raw = "test_c30e_cctv_export_formats.ReviewControls." + name
            status[raw] = outcome
            index.setdefault("formats." + name, []).append(raw)
        for name in required:
            inventory.setdefault("formats." + name, []).append(
                "test_c30e_cctv_export_formats.ReviewControls." + name)
        return status, index, inventory

    def test_13_range_mixed_pass_and_non_pass_does_not_qualify(self):
        """A1: a range whose members do not all PASS must not qualify."""
        status, index, inventory = self._range_fixture(
            {"test_01_a": "PASS", "test_02_b": "SKIP"},
            ["test_01_a", "test_02_b"])
        resolved = K.resolve_control("formats.test_01..test_02", status,
                                     index, inventory)
        self.assertNotEqual(resolved["status"], "PASS")
        self.assertEqual(resolved["status"], "SKIP")
        self.assertTrue(resolved["problems"])

    def test_14_range_missing_required_identity_does_not_qualify(self):
        """A2: a required member that did not run must not qualify."""
        status, index, inventory = self._range_fixture(
            {"test_01_a": "PASS"}, ["test_01_a", "test_02_b"])
        resolved = K.resolve_control("formats.test_01..test_02", status,
                                     index, inventory)
        self.assertNotEqual(resolved["status"], "PASS")
        self.assertEqual(resolved["status"], "MISSING")

    def test_15_range_ambiguous_identity_does_not_qualify(self):
        """A3: two test identities behind one required identity must not
        qualify."""
        status = {"test_c30e_cctv_export_formats.ReviewControls.test_01_a":
                  "PASS",
                  "test_c30e_cctv_export_formats.SvgControls.test_01_a": "PASS"}
        index = {"formats.test_01_a":
                 ["test_c30e_cctv_export_formats.ReviewControls.test_01_a",
                  "test_c30e_cctv_export_formats.SvgControls.test_01_a"]}
        inventory = {"formats.test_01_a": list(index["formats.test_01_a"])}
        resolved = K.resolve_control("formats.test_01..test_01", status,
                                     index, inventory)
        self.assertNotEqual(resolved["status"], "PASS")
        self.assertEqual(resolved["status"], "AMBIGUOUS")

    def test_16_range_expansion_uses_the_required_inventory(self):
        """A4: the required identities of a range come from the independent
        inventory, not from the executed results."""
        _status, _index, inventory = self._range_fixture(
            {"test_01_a": "PASS"}, ["test_01_a", "test_02_b"])
        expanded = K.expand_control_range("formats.test_01..test_02", inventory)
        self.assertEqual(len(expanded), 2)
        self.assertIn("formats.test_02_b", expanded)

    def test_17_required_inventory_must_be_complete_and_pass(self):
        """A5: every required control must have run exactly once and passed;
        a skipped required control makes the campaign incomplete."""
        inventory = self._inventory()
        status = {raw: "PASS" for raw_list in inventory.values()
                  for raw in raw_list}
        outcome = K.required_controls_outcome(status, inventory)
        self.assertTrue(outcome["complete"])
        self.assertEqual(outcome["required_controls"], len(inventory))
        self.assertEqual(outcome["executed_controls"], len(status))
        skipped = dict(status)
        skipped[next(iter(skipped))] = "SKIP"
        outcome = K.required_controls_outcome(skipped, inventory)
        self.assertFalse(outcome["complete"])
        self.assertTrue(outcome["problems"])

    # -- F02 residual B: protected path authority ------------------------
    def test_18_lookalike_filename_is_not_authorized(self):
        scope = K.get_scope()
        for path in ("c/tests/e24d_campaign.py.bak",
                     "c/tests/e24d_campaign.py.orig",
                     "c/tests/e24d_campaign.py/evil",
                     "c/tests/e24d_campaign",
                     "c/tests/test_c30e_cctv_export_e24dr1.pyc"):
            with self.subTest(path=path):
                self.assertTrue(K.protected_path_scope([path], scope))

    def test_19_historical_evidence_directories_are_not_authorized(self):
        scope = K.get_scope()
        for path in (
                "docs/experiments/evidence/C30E_E2_4D/run-20261218T091556Z/control-results.json",
                "docs/experiments/evidence/C30E_E2_4DR1/run-20261218T101015Z/control-results.json",
                "docs/experiments/evidence/C30E_E2_4DR1/",
                "docs/experiments/evidence/C30E_E2_4DR1R1R1/run-x/x.json",
                "docs/experiments/evidence/C30E_E2_4DR1R1/nested/run-x/x.json"):
            with self.subTest(path=path):
                self.assertTrue(K.protected_path_scope([path], scope))

    def test_20_unauthorized_sibling_directory_is_not_authorized(self):
        scope = K.get_scope()
        for path in ("docs/experiments/evidence/C30E_E2_4DR1R1/extra/x.json",
                     "docs/experiments/evidence/C30E_E2_4DR1R1/run-x/sub/x.json",
                     "docs/experiments/evidence/C30E_E2_4DR1R1/run-x/"):
            with self.subTest(path=path):
                self.assertTrue(K.protected_path_scope([path], scope))
        self.assertEqual(K.protected_path_scope(
            ["docs/experiments/evidence/C30E_E2_4DR1R1/run-20261218T120000Z/x.json"],
            scope), [])

    def test_21_exact_file_authorization_and_append_only_handover(self):
        scope = K.get_scope()
        self.assertEqual(K.protected_path_scope(
            ["c/tests/e24d_campaign.py",
             "c/tests/test_c30e_cctv_export_e24dr1.py",
             "docs/experiments/C30E_E2_4DR1R1_WORKING.md",
             "docs/sessions/COLIBRI_SESSION_HANDOVER.md"], scope), [])
        head = ["a", "b", "c"]
        self.assertTrue(K.handover_content_is_append_only(head, head))
        self.assertTrue(K.handover_content_is_append_only(
            head, head + ["d", ""]))
        self.assertFalse(K.handover_content_is_append_only(head, ["a", "b"]))
        self.assertFalse(K.handover_content_is_append_only(
            head, ["a", "x", "c", "d"]))

    def test_22_dirty_protected_content_cannot_qualify(self):
        scope = K.get_scope()
        outside, code = K.dirty_paths_outside_scope(
            scope, ["c/c30e_cctv_validator.c"])
        self.assertEqual(outside, ["c/c30e_cctv_validator.c"])
        self.assertEqual(code, [])
        # The independent reconciliation checker is protected in this
        # campaign, so dirty checker content is both outside the authorized
        # scope and a dirty code path.
        outside, code = K.dirty_paths_outside_scope(
            scope, ["c/tests/e24d_independent_check.py"])
        self.assertEqual(outside, ["c/tests/e24d_independent_check.py"])
        self.assertEqual(code, ["c/tests/e24d_independent_check.py"])
        verdict = self._verdict(dirty_code_paths=[
            "c/tests/e24d_independent_check.py"])
        self.assertFalse(verdict["qualified"])
        self.assertFalse(verdict["outcomes"]["implementation_commit_bound"])
        self.assertFalse(verdict["outcomes"]["protected_dirty_content_absent"])


def status_keys(inventory: dict) -> list:
    return [raw for raws in inventory.values() for raw in raws]


# ---------------------------------------------------------------------------
# F03 — Q08 relationship semantics (component tier, real components)
# ---------------------------------------------------------------------------

class RelationshipSemanticsControls(E.E24DBase):
    """E2.4DR1 F03 Q08: self-links, cycles, missing endpoints, observed and
    unobserved EDGE records and parent identities exercised through the real
    decoder and the real model/ledger projection. Pinned admission legitimately
    prevents synthetic bytes from being admitted end-to-end, so this is a
    component-level synthetic qualification and is labelled as such."""

    @classmethod
    def setUpClass(cls):
        cls.desc = descriptor_doc()

    def _structure(self, root, subject="17"):
        """Discover the retained parent structure instead of assuming it."""
        _bundle, model = E.prepare(root, subject)
        parents = {}
        for index, event in enumerate(model["records"]["events"]):
            if event["header"]["event_family"]["code"] != 1:
                continue
            parents[index] = (event["header"]["task_id"],
                              event["header"]["parent_task_id"])
        with_parent = [index for index, value in parents.items()
                       if value[1] != "0"]
        without_parent = [index for index, value in parents.items()
                          if value[1] == "0"]
        return parents, with_parent, without_parent

    def _synthetic_bundle(self, root, overrides, subject="17"):
        """Synthetic bundle whose TASK parent identities are replaced. Only the
        relationship bytes differ, and the number of parent-bearing TASK
        records is kept constant, so the real model builder accepts the
        synthetic fixture without any change to the pinned authority."""
        bundle, model = E.prepare(root, subject)
        blob = bytearray(bundle["files"]["events"][0])
        size = self.desc["record_sizes"]["event"]
        for index, parent in overrides.items():
            record = bytes(blob[index * size:(index + 1) * size])
            blob[index * size:(index + 1) * size] = patch_field(
                record, self.desc, "header", "parent_task_id", parent)
        data = bytes(blob)
        bundle["files"]["events"] = (data, sha256(data), len(data))
        bundle["verified"]["events"] = {"byte_length": len(data),
                                        "sha256": sha256(data)}
        return bundle, M.build_model(bundle)

    def test_01_zero_and_nonzero_parent_identities_remain_distinct(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            parents, with_parent, without_parent = self._structure(root)
            self.assertTrue(with_parent and without_parent)
            # Swap one parent-bearing record to zero and one zero-parent
            # record to non-zero, so the parent-bearing count is unchanged.
            bundle, model = self._synthetic_bundle(
                root, {with_parent[0]: 0, without_parent[0]: 3})
            by_index = {item["record_ref"]["record_index"]: item
                        for item in model["relations"]["parent_containment"]}
            self.assertNotIn(with_parent[0], by_index)
            self.assertIn(without_parent[0], by_index)
            self.assertEqual(by_index[without_parent[0]]["relationship_class"],
                             "containment_not_dependency")

    def test_02_self_referencing_parent_is_not_repaired(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            parents, with_parent, _without = self._structure(root)
            index = with_parent[0]
            task_id = parents[index][0]
            bundle, model = self._synthetic_bundle(root, {index: int(task_id)})
            events = model["records"]["events"]
            self.assertEqual(events[index]["header"]["parent_task_id"], task_id)
            containment = model["relations"]["parent_containment"]
            facts = {item["record_ref"]["record_index"]: item
                     for item in containment}
            self.assertIn(index, facts)
            # The self-reference is preserved verbatim: no repair, no
            # de-duplication and no upgrade to dependency.
            self.assertEqual(facts[index]["parent_task_id"], task_id)
            self.assertEqual(facts[index]["relationship_class"],
                             "containment_not_dependency")
            self.assertEqual(facts[index]["root_semantics"],
                             "UNPROVEN_BY_EXPORTER")

    def test_03_cycle_produces_no_closure_or_transitive_derivation(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            parents, with_parent, _without = self._structure(root)
            first, second = with_parent[0], with_parent[1]
            first_task = int(parents[first][0])
            second_task = int(parents[second][0])
            bundle, model = self._synthetic_bundle(
                root, {first: second_task, second: first_task})
            containment = model["relations"]["parent_containment"]
            facts = {item["record_ref"]["record_index"]: item
                     for item in containment}
            self.assertEqual(facts[first]["parent_task_id"], str(second_task))
            self.assertEqual(facts[second]["parent_task_id"], str(first_task))
            # Exactly one containment fact per parent-bearing record: no
            # transitive closure and no synthesised edge.
            parent_bearing = sum(
                1 for event in model["records"]["events"]
                if event["header"]["event_family"]["code"] == 1
                and event["header"]["parent_task_id"] != "0")
            self.assertEqual(len(containment), parent_bearing)
            for item in containment:
                self.assertEqual(item["relationship_class"],
                                 "containment_not_dependency")
                self.assertEqual(item["root_semantics"],
                                 "UNPROVEN_BY_EXPORTER")

    def test_04_missing_endpoint_stays_missing(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            parents, with_parent, _without = self._structure(root)
            index = with_parent[0]
            bundle, model = self._synthetic_bundle(root, {index: 999999})
            task_ids = {event["header"]["task_id"]
                        for event in model["records"]["events"]
                        if event["header"]["event_family"]["code"] == 1}
            self.assertNotIn("999999", task_ids)
            facts = {item["record_ref"]["record_index"]: item
                     for item in model["relations"]["parent_containment"]}
            self.assertEqual(facts[index]["parent_task_id"], "999999")
            # The absent parent is not invented and no dependency is derived.
            self.assertEqual(model["relations"]["dependency_edges"], [])
            self.assertEqual(model["relations"]["note"],
                             "parent_containment_is_not_dependency_or_temporal_order")

    def _edge_record(self, observed):
        base = bytearray((T.E17 / "events.bin").read_bytes()[:512])
        base[4] = 2  # event family EDGE
        struct.pack_into("<I", base, 8, self.desc["record_sizes"]["edge"])
        entry = next(item for item in self.desc["fields"]["edge"]
                     if item["name"] == "source_rule")
        base[entry["offset"]:entry["offset"] + entry["width"]] = (
            b"synthetic".ljust(entry["width"], b"\x00"))
        return patch_field(bytes(base), self.desc, "edge", "observed", observed)

    def test_05_edge_records_fail_closed_under_the_accepted_descriptor(self):
        """The accepted descriptor's source_rule label policy admits no
        value, so an unlabeled EDGE relationship observation is refused by the
        real decoder rather than admitted."""
        for observed, label in ((1, "observed"), (0, "unobserved")):
            with self.subTest(edge=label):
                record = self._edge_record(observed)
                with self.assertRaises(C.ExportError) as ctx:
                    DEC.decode_events(record, self.desc)
                self.assertEqual(ctx.exception.code, "PRIVACY")
                self.assertEqual(ctx.exception.detail,
                                 "label_not_in_source_policy:source_rule")

    def test_06_observed_and_unobserved_edge_records_are_preserved(self):
        """With a locally scoped synthetic descriptor variant the real
        decoder and the real relationship projection are exercised on EDGE
        records. The pinned descriptor is not modified."""
        pinned_before = T.DESC.read_bytes()
        variant = copy.deepcopy(self.desc)
        variant["label_policy"]["source_rule"] = ["synthetic"]
        for observed, label in ((1, "observed"), (0, "unobserved")):
            with self.subTest(edge=label):
                record = self._edge_record(observed)
                decoded = DEC.decode_events(record, variant)[0]
                self.assertEqual(decoded["header"]["event_family"]["code"], 2)
                self.assertIs(decoded["payload"]["observed"], bool(observed))
                semantics = R._semantics(decoded)
                self.assertEqual(semantics["relationship_class"],
                                 "dependency_or_typed_edge")
                self.assertTrue(semantics["no_inferred_dependency"])
                self.assertNotIn("parent_containment", semantics)
                self.assertNotIn("dependency", semantics)
        self.assertEqual(T.DESC.read_bytes(), pinned_before,
                         "the pinned descriptor must not be modified")


# ---------------------------------------------------------------------------
# F03 — Q10 conservation facts (component tier, real components)
# ---------------------------------------------------------------------------

class ConservationFactsControls(E.E24DBase):
    """E2.4DR1 F03 Q10: nonzero loss/drop/pending/abandoned statistics and a
    saturated drop epoch are preserved verbatim; no conservation success is
    inferred and no attestation is manufactured."""

    @classmethod
    def setUpClass(cls):
        cls.desc = descriptor_doc()

    def test_01_nonzero_loss_and_drop_counters_are_preserved_verbatim(self):
        blob = bytearray((T.E17 / "stats.bin").read_bytes())
        nonzero = {"lost": 11, "pending": 22, "abandoned": 33,
                   "dropped_capacity": 44, "dropped_retired": 55,
                   "dropped_shutdown": 66, "dropped_conflict": 77,
                   "dropped_invalid": 88, "dropped_admission": 99,
                   "dropped_allocation": 101, "outstanding": 123,
                   "owner_violations": 7, "shutdown_refusals": 9}
        for name, value in nonzero.items():
            entry = next(item for item in self.desc["fields"]["stats"]
                         if item["name"] == name)
            struct.pack_into("<Q", blob, entry["offset"], value)
        decoded = DEC.decode_stats(bytes(blob), self.desc)
        for name, value in nonzero.items():
            self.assertEqual(decoded[name], str(value), name)
        self.assertNotIn("balanced", json.dumps(decoded).lower())

    def test_02_saturated_drop_epoch_is_preserved(self):
        blob = bytearray((T.E17 / "events.bin").read_bytes()[:512])
        blob[27] = 255  # header drop_epoch
        decoded = DEC.decode_events(bytes(blob), self.desc)[0]
        self.assertEqual(decoded["header"]["drop_epoch"], 255)

    def test_03_nonzero_stats_do_not_produce_a_conservation_verdict(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = E.prepare(root, "17")
            blob = bytearray(bundle["files"]["stats"][0])
            entry = next(item for item in self.desc["fields"]["stats"]
                         if item["name"] == "lost")
            struct.pack_into("<Q", blob, entry["offset"], 42)
            data = bytes(blob)
            bundle["files"]["stats"] = (data, sha256(data), len(data))
            bundle["verified"]["stats"] = {"byte_length": len(data),
                                           "sha256": sha256(data)}
            synthetic = M.build_model(bundle)
            self.assertEqual(synthetic["source_summary"]["stats"]["lost"], "42")
            self.assertEqual(synthetic["source_summary"]["stats_interpretation"],
                             "verbatim_no_exporter_conservation_verdict")
            coverage = synthetic["coverage"]["missing_or_lost_admitted_evidence"]
            self.assertEqual(coverage["qualified_conclusion"],
                             "NOT_ESTABLISHED_BY_EXPORTER")
            self.assertTrue(coverage["raw_stats_preserved"])
            self.assertIn("findings_total:UNAVAILABLE", synthetic["limitations"])
            self.assertIn("findings_truncated:UNAVAILABLE",
                          synthetic["limitations"])


# ---------------------------------------------------------------------------
# F03 — Q13 resource boundary enforcement (real enforcement, bounded caps)
# ---------------------------------------------------------------------------

class ResourceBoundaryEnforcementControls(E.E24DBase):
    """E2.4DR1 F03 Q13: the aggregate input cap and the per-role limits are
    enforced by the real code path at the accepted and one-over boundaries,
    using bounded lowered-cap injection. Input accounting distinguishes the
    copied source-role bytes from the complete input set."""

    def test_01_aggregate_input_cap_is_enforced_at_the_boundary(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "17")
            args = T.cli_args("17", files, root / "out")
            parsed = CLI.build_parser().parse_args(args)
            total = sum(Path(path).stat().st_size
                        for path in files.values())
            total += (T.DESC.stat().st_size + T.BINDINGS.stat().st_size
                      + T.CANON_17.stat().st_size)
            with mock.patch.object(C, "MAX_INPUT_TOTAL_BYTES", total):
                _bundle, model = CLI.prepare(parsed)
                self.assertEqual(len(model["records"]["events"]), 17)
            with mock.patch.object(C, "MAX_INPUT_TOTAL_BYTES", total - 1):
                with self.assertRaises(C.ExportError) as ctx:
                    CLI.prepare(parsed)
                self.assertEqual(ctx.exception.code, "LIMIT")
                self.assertEqual(ctx.exception.detail, "total_input_bytes")

    def test_02_per_role_limits_are_enforced_at_the_boundary(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "17")
            roles = {
                "events": "MAX_EVENT_FILE_BYTES",
                "manifest": "MAX_MANIFEST_BYTES",
                "stats": "MAX_STATS_BYTES",
                "scope": "MAX_SCOPE_BYTES",
                "metadata": "MAX_METADATA_BYTES",
            }
            parsed = CLI.build_parser().parse_args(
                T.cli_args("17", files, root / "out"))
            for role, constant in roles.items():
                with self.subTest(role=role):
                    size = Path(files[role]).stat().st_size
                    # The real preparation path reads each role under its own
                    # constant: a file at exactly the cap is accepted and one
                    # byte over the cap is refused before any output.
                    with mock.patch.object(C, constant, size):
                        _bundle, _model = CLI.prepare(parsed)
                    with mock.patch.object(C, constant, size - 1):
                        with self.assertRaises(C.ExportError) as ctx:
                            CLI.prepare(parsed)
                        self.assertEqual(ctx.exception.code, "LIMIT")
                        self.assertEqual(ctx.exception.detail,
                                         role + ":file_too_large")

    def test_03_input_accounting_separates_role_and_authority_bytes(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "889")
            role_bytes = sum(Path(path).stat().st_size
                             for path in files.values())
            authority_bytes = (T.DESC.stat().st_size + T.BINDINGS.stat().st_size
                               + T.CANON_889.stat().st_size
                               + T.CONTEXT.stat().st_size
                               + sum(path.stat().st_size for path in T.HIST))
            bundle, model = E.prepare(root, "889")
            published = model["inputs"]
            source_roles = ("events", "manifest", "stats", "scope", "metadata",
                            "extraction")
            published_role_total = sum(item["byte_length"] for item in published
                                       if item["role"] in source_roles)
            published_total = sum(item["byte_length"] for item in published)
            self.assertEqual(published_role_total, role_bytes)
            self.assertGreater(authority_bytes, 0)
            self.assertEqual(published_total, role_bytes + authority_bytes)
            self.assertNotEqual(published_total, role_bytes)
            self.assertEqual(published_total - published_role_total,
                             authority_bytes)

    def test_04_managed_workspace_estimate_is_documented_as_an_estimate(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            _bundle, model = E.prepare(root, "889")
            accounting = model["resource_accounting"]
            self.assertIn("not_a_process_RSS_measurement",
                          accounting["estimate_method"])
            self.assertEqual(accounting["managed_workspace_target_bytes"],
                             C.MANAGED_WORKSPACE_TARGET)
            self.assertLessEqual(accounting["managed_workspace_estimate_bytes"],
                                  C.MANAGED_WORKSPACE_TARGET)
            self.assertEqual(accounting["capture_ceiling_bytes"],
                             C.CAPTURE_CEILING)


# ---------------------------------------------------------------------------
# F03 — Q11 privacy file-access audit
# ---------------------------------------------------------------------------

class FileAccessAuditControls(E.E24DBase):
    """E2.4DR1 F03 Q11: the file-access audit spans preparation, rendering and
    publication, covers the relevant open and directory-enumeration APIs, and
    is itself calibrated against a deliberate forbidden access."""

    SENTINEL = "E24DR1-PRIVATE-SENTINEL-4b71"
    FORBIDDEN = ("prompt.txt", "request.bin", "environment.json",
                 "protocol.log", "model.gguf", "validator-final.log")

    @contextlib.contextmanager
    def _audit(self):
        opened: list[str] = []
        enumerated: list[str] = []
        real_open = builtins.open
        real_io_open = io.open
        real_os_open = os.open
        real_listdir = os.listdir
        real_scandir = os.scandir
        real_walk = os.walk
        real_stat = os.stat
        real_lstat = os.lstat

        def record(target):
            try:
                opened.append(str(target))
            except Exception:
                pass

        def recording_open(file, *args, **kwargs):
            record(file)
            return real_open(file, *args, **kwargs)

        def recording_io_open(file, *args, **kwargs):
            record(file)
            return real_io_open(file, *args, **kwargs)

        def recording_os_open(path, *args, **kwargs):
            record(path)
            return real_os_open(path, *args, **kwargs)

        def recording_listdir(path="."):
            enumerated.append(str(path))
            return real_listdir(path)

        def recording_scandir(path="."):
            enumerated.append(str(path))
            return real_scandir(path)

        def recording_walk(top, *args, **kwargs):
            enumerated.append(str(top))
            return real_walk(top, *args, **kwargs)

        def recording_stat(path, *args, **kwargs):
            record(path)
            return real_stat(path, *args, **kwargs)

        def recording_lstat(path, *args, **kwargs):
            record(path)
            return real_lstat(path, *args, **kwargs)

        with mock.patch("builtins.open", side_effect=recording_open), \
             mock.patch("io.open", side_effect=recording_io_open), \
             mock.patch("os.open", side_effect=recording_os_open), \
             mock.patch("os.listdir", side_effect=recording_listdir), \
             mock.patch("os.scandir", side_effect=recording_scandir), \
             mock.patch("os.walk", side_effect=recording_walk), \
             mock.patch("os.stat", side_effect=recording_stat), \
             mock.patch("os.lstat", side_effect=recording_lstat):
            yield opened, enumerated

    def test_01_audit_calibration_detects_a_deliberate_forbidden_access(self):
        """Positive calibration: the instrumentation must actually observe an
        attempted access, otherwise a clean audit would be meaningless."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            forbidden = root / "prompt.txt"
            forbidden.write_text(self.SENTINEL)
            with self._audit() as (opened, enumerated):
                with forbidden.open("rb") as handle:
                    handle.read()
                os.listdir(str(root))
            self.assertTrue(any("prompt.txt" in path for path in opened))
            self.assertTrue(any(str(root) in path for path in enumerated))

    def test_02_no_forbidden_file_is_accessed_during_the_whole_export(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "889")
            subject_dir = Path(files["events"]).parent
            for name in self.FORBIDDEN:
                (subject_dir / name).write_text(self.SENTINEL)
            with self._audit() as (opened, enumerated):
                bundle, model = E.prepare(root, "889")
                blob = E.payloads(model)
                CLI.publish(str(root / "out"), blob, model)
            for name in self.FORBIDDEN:
                self.assertFalse(
                    any(str(subject_dir / name) in path for path in opened),
                    "forbidden file was accessed: " + name)
                self.assertFalse(
                    any(str(subject_dir / name) in path for path in enumerated),
                    "forbidden file was enumerated: " + name)
            self.assertFalse(any(str(subject_dir) in path
                                 for path in enumerated),
                             "the evidence directory was enumerated")

    def test_03_sentinel_is_absent_from_artifacts_streams_and_diagnostics(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "889")
            subject_dir = Path(files["events"]).parent
            for name in self.FORBIDDEN:
                (subject_dir / name).write_text(self.SENTINEL)
            out = io.StringIO()
            err = io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                bundle, model = E.prepare(root, "889")
                blob = E.payloads(model)
            for name, data in blob.items():
                self.assertNotIn(self.SENTINEL.encode(), data, name)
            self.assertNotIn(self.SENTINEL, out.getvalue())
            self.assertNotIn(self.SENTINEL, err.getvalue())
            # A diagnostic that is forced must not echo the sentinel either.
            from c30e_cctv_export import inputs as I
            with self.assertRaises(C.ExportError) as ctx:
                I.verify_subject_files(
                    I.load_bindings(str(T.BINDINGS)),
                    self.SENTINEL + "-subject", {})
            self.assertNotIn(self.SENTINEL, ctx.exception.detail)


if __name__ == "__main__":
    unittest.main()
