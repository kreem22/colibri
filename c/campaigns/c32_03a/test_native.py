#!/usr/bin/env python3
"""C32-03A-R1 native-to-offline integration qualification.

The records are produced by the real engine observer (c/qwen36.c) running
the model-free synthetic-container harness c/tests/qual_c32_03a_native.c.
Candidate eligibility, selection and attempt status come from the native
records; nothing here is a Python fixture of native behavior.
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import observer as O
import native_records as N
import offline_analysis as A

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
STATE = {}


def setUpModule():
    capture = os.environ.get("C32_03A_NATIVE_RAW")
    if capture:
        raw = capture
    else:
        tmp = tempfile.mkdtemp(prefix="c32-03a-native-")
        STATE["tmp"] = tmp
        raw = os.path.join(tmp, "raw")
        subprocess.run([os.path.join(REPO, "c", "tests", "run_c32_03a_native.sh"), raw],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    STATE["raw"] = raw
    with open(os.path.join(raw, "native-normal-zc0.stdout.jsonl"), encoding="utf-8") as h:
        scen = {}
        for line in h:
            if '"c32_03a_scenario"' in line:
                rec = json.loads(line)
                scen[rec["name"]] = rec["request_id"]
        STATE["scenarios"] = scen
    STATE["records"] = N.load_file(os.path.join(raw, "native-normal-zc0.stderr.jsonl"))


def tearDownModule():
    if "tmp" in STATE:
        shutil.rmtree(STATE["tmp"], ignore_errors=True)


def req(name):
    return STATE["scenarios"][name]


class TestNativeSchemaAndIdentity(unittest.TestCase):
    def test_schema_and_kinds(self):
        recs = STATE["records"]
        self.assertTrue(recs)
        self.assertEqual({r["schema"] for r in recs}, {N.SCHEMA_NATIVE})
        self.assertEqual({r["kind"] for r in recs}, set(N.KINDS))

    def test_native_identity_and_selection_agree_with_consumer(self):
        slot = N.split_requests(STATE["records"])[req("canonical")]
        call = slot["call"][0]
        self.assertEqual(call["nonempty_groups"], len(slot["group"]))
        self.assertEqual(call["candidate_count"], len(slot["candidate"]))
        obs = N.observe_request(STATE["records"], req("canonical"))
        spec = obs.model.calls[0]
        self.assertEqual((spec.request_id, spec.call_id), (call["request_id"], call["call_id"]))
        self.assertEqual((spec.selected.e1, spec.selected.e2),
                         (call["selected_e1"], call["selected_e2"]))
        self.assertTrue(obs.complete)
        self.assertEqual(len(obs.groups), call["nonempty_groups"])

    def test_candidates_come_from_native_not_python_reconstruction(self):
        slot = N.split_requests(STATE["records"])[req("canonical")]
        obs = N.observe_request(STATE["records"], req("canonical"))
        native = {(c["e1"], c["e2"]) for c in slot["candidate"]}
        consumed = {(a.e1, a.e2) for a in obs.associations}
        self.assertEqual(native, consumed)

    def test_canonical_analysis_is_complete_and_bounded(self):
        obs = N.observe_request(STATE["records"], req("canonical"))
        result = A.analyze(obs)
        self.assertEqual(result["status"], "complete")
        for row in result["candidate_associated_coverage"].values():
            self.assertLessEqual(row["share"], 1.0)

    def test_refused_attempt_is_distinct_from_structural_compatibility(self):
        slot = N.split_requests(STATE["records"])[req("refused")]
        self.assertEqual(slot["call"][0]["attempt"], "refused")
        self.assertTrue(slot["call"][0]["selected"])
        self.assertTrue(N.observe_request(STATE["records"], req("refused")).complete)
        canon = N.split_requests(STATE["records"])[req("canonical")]
        self.assertEqual(canon["call"][0]["attempt"], "not_attempted")

    def test_cooperative_pair_has_no_canonical_interval_and_is_not_complete(self):
        slot = N.split_requests(STATE["records"])[req("cooperative")]
        coop = [g for g in slot["group"] if g["status"] == "cooperative_completed"]
        self.assertEqual(len(coop), 2)
        self.assertTrue(all(g["timing_ns"] is None for g in coop))
        obs = N.observe_request(STATE["records"], req("cooperative"))
        self.assertFalse(obs.complete)
        self.assertEqual(A.analyze(obs)["status"], "partial_diagnostic")

    def test_native_overflow_is_partial_and_cannot_authorize_complete(self):
        pre = N.split_requests(STATE["records"])[req("group_overflow")]["prefill"][0]
        self.assertFalse(pre["complete"])
        self.assertGreater(pre["groups_dropped"], 0)
        obs = N.observe_request(STATE["records"], req("group_overflow"))
        self.assertFalse(obs.complete)
        self.assertTrue(obs.overflow)
        result = A.analyze(obs)
        self.assertEqual(result["status"], "partial_diagnostic")
        self.assertNotIn("candidate_associated_coverage", result)

    def test_both_zero_copy_modes_agree_on_structure(self):
        a = N.load_file(os.path.join(STATE["raw"], "native-normal-zc0.stderr.jsonl"))
        b = N.load_file(os.path.join(STATE["raw"], "native-normal-zc1.stderr.jsonl"))

        def shape(recs, name):
            slot = N.split_requests(recs)[req(name)]
            return ([(g["expert"], g["position"], g["width"], g["status"]) for g in slot["group"]],
                    [(c["e1"], c["e2"], c["selected"]) for c in slot["candidate"]])
        self.assertEqual(shape(a, "canonical"), shape(b, "canonical"))


class TestNativeRecordRejection(unittest.TestCase):
    def _slot_records(self, name):
        return [r for r in STATE["records"] if r["request_id"] == req(name)]

    def test_missing_prefill_record_is_rejected(self):
        recs = [r for r in self._slot_records("canonical") if r["kind"] != "prefill"]
        with self.assertRaises(O.ObservationError):
            N.observe_request(recs, req("canonical"))

    def test_orphan_call_record_is_rejected(self):
        recs = self._slot_records("canonical")
        orphan = dict([r for r in recs if r["kind"] == "group"][0])
        orphan["call_id"] = 999
        with self.assertRaises(O.ObservationError):
            N.observe_request(recs + [orphan], req("canonical"))

    def test_overlapping_native_group_intervals_are_rejected(self):
        recs = json.loads(json.dumps(self._slot_records("canonical")))
        groups = [r for r in recs if r["kind"] == "group"]
        groups[1]["timing_ns"][0] = groups[0]["timing_ns"][0]
        with self.assertRaises(O.ObservationError):
            N.observe_request(recs, req("canonical"))

    def test_unknown_schema_lines_are_ignored_but_bad_kind_rejected(self):
        self.assertEqual(N.parse_records(['{"kind":"c32_econ_call"}', "text"]), [])
        with self.assertRaises(O.ObservationError):
            N.parse_records(['{"schema":"%s","kind":"bogus","request_id":1}' % N.SCHEMA_NATIVE])


if __name__ == "__main__":
    unittest.main()
