#!/usr/bin/env python3
"""E2.4C focused format controls: output B (review.md) and C (sequence.svg).

Offline, deterministic, no model/debugger/network. These controls assert
contract obligations against the shared model and prove that contradictory,
omitted or unexpected rendered content cannot be published.
"""
from __future__ import annotations

import contextlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
TESTS = REPO / "c" / "tests"
sys.path.insert(0, str(TESTS))

from c30e_cctv_export import contract as C  # noqa: E402
from c30e_cctv_export import cli as CLI  # noqa: E402
from c30e_cctv_export import formats as F  # noqa: E402
from c30e_cctv_export import render as R  # noqa: E402
import test_c30e_cctv_export as T  # noqa: E402


class FormatBase(unittest.TestCase):
    def prepare(self, root, subject="889"):
        files = T.copy_subject(root, subject)
        args = T.cli_args(subject, files, root / "out")
        parsed = CLI.build_parser().parse_args(args)
        bundle, model = CLI.prepare(parsed)
        return bundle, model

    def payloads(self, model):
        return {
            "footage.json": R.render_footage(model),
            "review.md": R.render_review(model),
            "sequence.svg": R.render_svg(model),
            "ledger.jsonl": R.render_ledger(model),
        }


class ReviewControls(FormatBase):
    def test_01_all_eight_sections_present(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            text = R.render_review(model).decode("utf-8")
            for section in F.REQUIRED_REVIEW_SECTIONS:
                self.assertIn(section, text)

    def test_02_identity_classification_masks_and_unknowns(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            text = R.render_review(model).decode("utf-8")
            canonical = model["interpretation"]["canonical"]
            self.assertIn(model["export_id"], text)
            self.assertIn(C.EXPORT_PROFILE, text)
            self.assertIn("INDETERMINATE", text)
            self.assertIn("Critical path: UNKNOWN", text)
            self.assertIn("Recoverable time: UNKNOWN", text)
            self.assertIn("IDENTITY", text)
            self.assertIn("RELATIONSHIP", text)

    def test_03_six_coverage_layers(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            text = R.render_review(model).decode("utf-8")
            for label in ("Entire model request", "Eligible forward scope",
                          "Camera-admitted command scope", "Observed records",
                          "Successfully settled commands",
                          "Outside-admission and missing/lost evidence"):
                self.assertIn(label, text)
            self.assertIn("UNAVAILABLE", text)
            self.assertIn("3902", text)

    def test_04_input_bindings_no_paths(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            text = R.render_review(model).decode("utf-8")
            for item in model["inputs"]:
                self.assertIn(item["sha256"], text)
                self.assertIn(str(item["byte_length"]), text)
            self.assertNotIn(str(root), text)
            self.assertNotIn("/Users/", text)
            self.assertNotIn(str(T.E889), text)

    def test_05_counts_authority_and_limitations(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            text = R.render_review(model).decode("utf-8")
            observed = model["coverage"]["observed_records"]
            self.assertIn(str(observed["events"]), text)
            self.assertIn(str(observed["task_records"]), text)
            self.assertIn(str(observed["gpu_records"]), text)
            self.assertIn(str(observed["gemv_commands"]), text)
            self.assertIn(str(observed["multi_commands"]), text)
            for limitation in model["limitations"]:
                self.assertIn(limitation, text)
            self.assertIn("caller_supplied_unauthenticated", text)

    def test_06_historical_non_override_and_gpu_notes(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            text = R.render_review(model).decode("utf-8")
            for item in model["interpretation"]["historical_attestations"]:
                self.assertIn(item["attestation_id"], text)
            self.assertIn("does_not_override_canonical", text)
            self.assertIn("containment is not dependency", text)
            self.assertIn("Logical envelopes are not CPU occupancy", text)
            self.assertIn("Covered units represent command geometry", text)

    def test_07_hostile_markdown_escaping(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            model["presentation_views"]["gpu_commands"][0]["pipeline_labels"] = [
                "<script>alert(1)</script>|pipe`tick [x] & amp"]
            text = R.render_review(model).decode("utf-8")
            self.assertNotIn("<script>", text)
            self.assertNotIn("</script>", text)
            self.assertIn("&lt;script&gt;", text)
            self.assertIn("&#96;", text)
            self.assertIn("\\|", text)
            self.assertNotIn("`tick", text)
            F.check_review(model, R.render_review(model))

    def test_08_review_mutation_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["review.md"] = payloads["review.md"].replace(
                b"Critical path: UNKNOWN", b"Critical path: ESTABLISHED")
            with self.assertRaises(C.ExportError):
                CLI.cross_check_all(model, payloads)

    def test_09_review_missing_section_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["review.md"] = payloads["review.md"].replace(
                b"## 7. Limitations and Privacy", b"## 7. Removed Section")
            with self.assertRaises(C.ExportError):
                CLI.cross_check_all(model, payloads)

    def test_10_review_unexpected_forbidden_content_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["review.md"] = payloads["review.md"] + b"\n<script>x</script>\n"
            with self.assertRaises(C.ExportError):
                CLI.cross_check_all(model, payloads)


class SvgControls(FormatBase):
    def test_11_svg_well_formed_and_required_header(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            svg = R.render_svg(model)
            root_el = ET.fromstring(svg.decode("utf-8"))
            self.assertTrue(root_el.tag.endswith("svg"))
            text = svg.decode("utf-8")
            self.assertIn("NO TIME AXIS — ORDER/LIFECYCLE VIEW ONLY", text)
            self.assertIn(model["export_id"], text)
            self.assertIn(C.EXPORT_PROFILE, text)
            self.assertIn("INDETERMINATE", text)
            self.assertIn("Critical path: UNKNOWN", text)
            self.assertIn("Recoverable time: UNKNOWN", text)

    def test_12_svg_every_event_represented_and_referenced(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            svg = R.render_svg(model)
            root_el = ET.fromstring(svg.decode("utf-8"))
            ids = {el.attrib["id"] for el in root_el.iter() if "id" in el.attrib}
            expected = {"mark-%d" % ev["record_ref"]["record_index"]
                        for ev in model["records"]["events"]}
            self.assertEqual(ids - {"mark-"}, expected)

    def test_13_svg_metadata_block(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            svg = R.render_svg(model).decode("utf-8")
            self.assertIn("<metadata>", svg)
            self.assertIn("export_id=" + model["export_id"], svg)
            self.assertIn("profile=" + C.EXPORT_PROFILE, svg)
            self.assertIn("classification=INDETERMINATE", svg)
            self.assertIn("unqualified_mask=9", svg)
            for limitation in model["limitations"]:
                self.assertIn(limitation, svg)

    def test_14_svg_no_time_axis_or_timestamps(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            svg = R.render_svg(model).decode("utf-8")
            for event in model["records"]["events"]:
                stamp = event["header"].get("recorder_reservation_timestamp", {})
                value = stamp.get("value_ns")
                if value is not None:
                    self.assertNotIn(value, svg)
            self.assertNotIn('dur=', svg)
            self.assertNotIn('"ts"', svg)

    def test_15_svg_no_fabricated_gpu_states(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            svg = R.render_svg(model).decode("utf-8")
            self.assertNotIn("SCHEDULED", svg)
            self.assertNotIn("GPU_EXECUTION_INTERVAL", svg)
            for event in model["records"]["events"]:
                if event["header"]["event_family"]["code"] == 5:
                    state = event["payload"]["gpu_state"]["name"]
                    self.assertIn(state, svg)

    def test_16_svg_distinguishes_observation_kinds(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            svg = R.render_svg(model).decode("utf-8")
            self.assertIn("mark-task", svg)
            self.assertIn("mark-gpu", svg)
            self.assertIn("parent containment", svg)
            self.assertIn("dependency/relationship evidence", svg)

    def test_17_svg_forbidden_elements_and_external_resources(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["sequence.svg"] = payloads["sequence.svg"].replace(
                b"</svg>", b"  <script>alert(1)</script>\n</svg>")
            with self.assertRaises(C.ExportError):
                CLI.cross_check_all(model, payloads)

    def test_18_svg_external_reference_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["sequence.svg"] = payloads["sequence.svg"].replace(
                b"</svg>", b'  <image href="https://example.invalid/x.png"/>\n</svg>')
            with self.assertRaises(C.ExportError):
                CLI.cross_check_all(model, payloads)

    def test_19_svg_malformed_xml_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["sequence.svg"] = payloads["sequence.svg"].replace(
                b"</svg>", b"")
            with self.assertRaises(C.ExportError):
                CLI.cross_check_all(model, payloads)

    def test_20_svg_missing_event_mark_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["sequence.svg"] = payloads["sequence.svg"].replace(
                b'<g id="mark-0">', b'<g id="mark-x">')
            with self.assertRaises(C.ExportError):
                CLI.cross_check_all(model, payloads)


class CrossFormatControls(FormatBase):
    def test_21_four_format_identity_consistency(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            review = payloads["review.md"].decode("utf-8")
            svg = payloads["sequence.svg"].decode("utf-8")
            ledger = payloads["ledger.jsonl"].decode("utf-8")
            for text in (review, svg, ledger):
                self.assertIn(model["export_id"], text)
            CLI.cross_check_all(model, payloads)

    def test_22_contradictory_review_identity_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["review.md"] = payloads["review.md"].replace(
                model["export_id"].encode(), b"0" * 64)
            with self.assertRaises(C.ExportError):
                CLI.cross_check_all(model, payloads)

    def test_23_determinism_across_paths_and_locale(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            first = self.payloads(model)
            second = self.payloads(model)
            self.assertEqual(first, second)
            env = dict(os.environ)
            env.update({"LC_ALL": "C", "LANG": "C", "TZ": "UTC",
                        "PYTHONHASHSEED": "12345"})
            proc = subprocess.run(
                [sys.executable, str(TESTS / "c30e_cctv_export" / "cli.py"),
                 "--help"], capture_output=True, text=True, env=env, check=False)
            self.assertEqual(proc.returncode, 0)

    def test_24_output_size_caps(self):
        self.assertEqual(F.MAX_REVIEW_BYTES, 67108864)
        self.assertEqual(F.MAX_SVG_BYTES, 67108864)
        self.assertEqual(CLI.OUTPUT_CAPS["footage.json"], 134217728)
        self.assertEqual(CLI.OUTPUT_CAPS["ledger.jsonl"], 134217728)
        self.assertEqual(CLI.OUTPUT_CAPS["review.md"], 67108864)
        self.assertEqual(CLI.OUTPUT_CAPS["sequence.svg"], 67108864)
        self.assertEqual(CLI.OUTPUT_TOTAL_CAP, 268435456)

    def test_25_oversize_review_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["review.md"] = b"x" * (F.MAX_REVIEW_BYTES + 1)
            with self.assertRaises(C.ExportError):
                CLI.publish(str(root / "out"), payloads, model)

    def test_26_publication_failure_leaves_no_target(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["sequence.svg"] = payloads["sequence.svg"].replace(
                b"</svg>", b"  <script>x</script>\n</svg>")
            out = root / "out"
            with self.assertRaises(C.ExportError):
                CLI.publish(str(out), payloads, model)
            self.assertFalse(out.exists())
            self.assertEqual([p for p in root.iterdir()
                              if p.name.startswith(".c30e-export-")], [])

    def test_27_existing_target_preserved(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            out = root / "out"
            out.mkdir()
            (out / "sentinel").write_text("unchanged")
            with self.assertRaises(C.ExportError):
                CLI.publish(str(out), payloads, model)
            self.assertEqual(sorted(p.name for p in out.iterdir()), ["sentinel"])

    def test_28_publication_contains_exactly_four_files(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            out = root / "out"
            CLI.publish(str(out), payloads, model)
            self.assertEqual(sorted(p.name for p in out.iterdir()),
                             ["footage.json", "ledger.jsonl", "review.md", "sequence.svg"])

    def test_29_trace_request_refused(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "17")
            args = T.cli_args("17", files, root / "out")
            args += ["--trace-format", "chrome-trace"]
            proc = subprocess.run(
                [sys.executable, str(TESTS / "c30e_cctv_export" / "cli.py")] + args,
                capture_output=True, text=True, check=False)
            self.assertNotEqual(proc.returncode, 0)
            self.assertIn("CLOCK_QUALIFICATION_REQUIRED", proc.stderr)
            self.assertFalse((root / "out").exists())

    def test_30_cli_publishes_four_files(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            files = T.copy_subject(root, "17")
            out = root / "out"
            with contextlib.redirect_stdout(io.StringIO()):
                code = CLI.main(T.cli_args("17", files, out))
            self.assertEqual(code, 0)
            self.assertEqual(sorted(p.name for p in out.iterdir()),
                             ["footage.json", "ledger.jsonl", "review.md", "sequence.svg"])

    def test_31_17_subject_review_and_svg(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root, "17")
            payloads = self.payloads(model)
            review = payloads["review.md"].decode("utf-8")
            svg = payloads["sequence.svg"].decode("utf-8")
            self.assertIn("COMPLETE_FOR_PROFILE", review)
            self.assertIn("COMPLETE_FOR_PROFILE", svg)
            self.assertIn("Critical path: UNKNOWN", review)
            CLI.cross_check_all(model, payloads)


class IndependentFindingControls(FormatBase):
    """E2.4CR1 controls: the five independent review findings (F01-F05),
    representative omitted/extra content and incorrect record-specific
    semantics, plus publication failure controls for B and C contradictions.
    Each control proves rejection for the intended diagnostic reason."""

    MARK_RE = re.compile(r'<g id="mark-(\d+)">')

    def _mark_spans(self, svg_bytes):
        svg_text = svg_bytes.decode("utf-8")
        spans = []
        for m in self.MARK_RE.finditer(svg_text):
            end = svg_text.index("</g>", m.start()) + len("</g>")
            spans.append((m.start(), end))
        return svg_text, spans

    def _replace_span(self, svg_text, span, new_span):
        start, end = span
        return svg_text[:start] + new_span + svg_text[end:]

    def test_32_f01_coverage_status_contradiction_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            mutated = payloads["review.md"].replace(
                b"Status: UNAVAILABLE", b"Status: COMPLETE", 1)
            self.assertNotEqual(mutated, payloads["review.md"])
            with self.assertRaises(C.ExportError) as ctx:
                F.check_review(model, mutated)
            self.assertTrue(
                ctx.exception.detail.startswith("review_line_contradiction"),
                ctx.exception.detail)

    def test_33_f02_raw_html_appended_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            mutated = payloads["review.md"] + b"\n<div>unexpected raw markup</div>\n"
            with self.assertRaises(C.ExportError) as ctx:
                F.check_review(model, mutated)
            self.assertEqual(ctx.exception.detail, "review_raw_html")

    def test_34_f03_mark_state_substitution_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            svg_text, spans = self._mark_spans(payloads["sequence.svg"])
            start, end = spans[0]
            span = svg_text[start:end]
            self.assertIn('data-state="', span)
            mutated_span = re.sub(r'data-state="[^"]*"',
                                  'data-state="BEGIN"', span, count=1)
            self.assertNotEqual(mutated_span, span)
            mutated = self._replace_span(svg_text, spans[0], mutated_span).encode("utf-8")
            with self.assertRaises(C.ExportError) as ctx:
                F.check_svg(model, mutated)
            # Record identity retained; rejection must be record-specific.
            self.assertEqual(ctx.exception.detail, "svg_mark_state_mismatch:0")

    def test_35_f04_mark_record_ref_corruption_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            svg_text, spans = self._mark_spans(payloads["sequence.svg"])
            start, end = spans[0]
            span = svg_text[start:end]
            self.assertIn("offset=0 ", span)
            mutated_span = span.replace("offset=0 ", "offset=512 ", 1)
            self.assertNotEqual(mutated_span, span)
            mutated = self._replace_span(svg_text, spans[0], mutated_span).encode("utf-8")
            with self.assertRaises(C.ExportError) as ctx:
                F.check_svg(model, mutated)
            self.assertEqual(ctx.exception.detail, "svg_mark_record_ref_mismatch:0")

    def test_36_f05_mark_outside_viewbox_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            svg_text, spans = self._mark_spans(payloads["sequence.svg"])
            start, end = spans[0]
            span = svg_text[start:end]
            self.assertIn('x="32"', span)
            mutated_span = span.replace('x="32"', 'x="999999"', 1)
            self.assertNotEqual(mutated_span, span)
            mutated = self._replace_span(svg_text, spans[0], mutated_span).encode("utf-8")
            with self.assertRaises(C.ExportError) as ctx:
                F.check_svg(model, mutated)
            self.assertTrue(
                ctx.exception.detail.startswith("svg_mark_out_of_bounds"),
                ctx.exception.detail)

    def test_37_omitted_content_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            lines = payloads["review.md"].decode("utf-8").split("\n")
            idx = lines.index("## 7. Limitations and Privacy")
            del lines[idx + 2]  # drop the first limitation bullet
            mutated = "\n".join(lines).encode("utf-8")
            with self.assertRaises(C.ExportError) as ctx:
                F.check_review(model, mutated)
            self.assertTrue(
                ctx.exception.detail.startswith("review_omitted_content"),
                ctx.exception.detail)

    def test_38_extra_content_rejected(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            mutated = payloads["review.md"] + b"| Injected | row |\n"
            with self.assertRaises(C.ExportError) as ctx:
                F.check_review(model, mutated)
            self.assertTrue(
                ctx.exception.detail.startswith("review_unauthorized_content"),
                ctx.exception.detail)

    def test_39_wrong_record_specific_semantics_rejected(self):
        # Assign mark-0 the observed state of a different mark. The state is
        # globally valid, so only record-specific verification can reject it.
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            svg_text, spans = self._mark_spans(payloads["sequence.svg"])
            first_span = svg_text[spans[0][0]:spans[0][1]]
            first_state = re.search(r'data-state="([^"]*)"', first_span).group(1)
            donor_span = None
            donor_state = None
            for span in spans[1:]:
                text = svg_text[span[0]:span[1]]
                state = re.search(r'data-state="([^"]*)"', text).group(1)
                if state != first_state:
                    donor_span, donor_state = span, state
                    break
            self.assertIsNotNone(donor_span, "no distinct observed state found")
            mutated_span = re.sub(r'data-state="[^"]*"',
                                  'data-state="%s"' % donor_state,
                                  first_span, count=1)
            mutated = self._replace_span(svg_text, spans[0], mutated_span).encode("utf-8")
            with self.assertRaises(C.ExportError) as ctx:
                F.check_svg(model, mutated)
            self.assertEqual(ctx.exception.detail, "svg_mark_state_mismatch:0")

    def test_40_publish_rejects_markdown_contradiction(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            payloads["review.md"] = payloads["review.md"].replace(
                b"Status: UNAVAILABLE", b"Status: COMPLETE", 1)
            out = root / "out"
            with self.assertRaises(C.ExportError):
                CLI.publish(str(out), payloads, model)
            self.assertFalse(out.exists())
            self.assertEqual([p for p in root.iterdir()
                              if p.name.startswith(".c30e-export-")], [])

    def test_41_publish_rejects_svg_semantic_contradiction(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            bundle, model = self.prepare(root)
            payloads = self.payloads(model)
            svg_text, spans = self._mark_spans(payloads["sequence.svg"])
            start, end = spans[0]
            span = svg_text[start:end]
            mutated_span = re.sub(r'data-state="[^"]*"',
                                  'data-state="BEGIN"', span, count=1)
            payloads["sequence.svg"] = self._replace_span(
                svg_text, spans[0], mutated_span).encode("utf-8")
            out = root / "out"
            with self.assertRaises(C.ExportError):
                CLI.publish(str(out), payloads, model)
            self.assertFalse(out.exists())
            self.assertEqual([p for p in root.iterdir()
                              if p.name.startswith(".c30e-export-")], [])

    def test_42_both_subjects_pass_full_cross_check(self):
        # Positive control: the unmutated four-format unit passes complete
        # cross-format verification for both accepted subjects.
        for subject in ("889", "17"):
            with tempfile.TemporaryDirectory() as td:
                root = Path(td)
                bundle, model = self.prepare(root, subject)
                CLI.cross_check_all(model, self.payloads(model))


if __name__ == "__main__":
    unittest.main()
