#!/usr/bin/env python3
"""C32-03A-R2 F08 production-consumer regression and R1 negative-control suite.

The five independent R1 negative controls are first reproduced against the
exact unmodified baseline consumer (git blob of a04826b6, SHA-256 verified)
and then asserted rejected by the corrected production consumer.  All
mutations are derived from genuine native harness records produced by
c/tests/qual_c32_03a_native.c; no native eligibility is reconstructed from
Python approximations.

These are model-free record-integrity controls, not measured production
evidence, and involve zero inference launches and zero Metal dispatches.
"""
import copy
import hashlib
import json
import os
import subprocess
import sys
import types
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import observer as O
import native_records as N
import offline_analysis as A

PACKAGE_DIR = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(PACKAGE_DIR, "..", "..", ".."))
BASELINE = "a04826b6be95f6351653247019d754f5b3160b67"
BASELINE_CONSUMER_SHA256 = "548ac71e7b742e0d5423f3ff344f7fe4300be14cb1c0b5a110ed14842940d43d"
NATIVE_RAW = os.environ.get(
    "C32_03A_NATIVE_RAW",
    os.path.join(REPO, "docs", "experiments", "evidence", "C32-03A-R1", "raw"))
CANONICAL_RID = 17
OVERFLOW_RID = 20
COOPERATIVE_RID = 18

STATE = {}


def _baseline_consumer():
    src = subprocess.run(
        ["git", "-C", REPO, "show", "%s:c/campaigns/c32_03a/native_records.py" % BASELINE],
        capture_output=True, check=True).stdout
    if hashlib.sha256(src).hexdigest() != BASELINE_CONSUMER_SHA256:
        raise AssertionError("baseline native consumer identity changed")
    mod = types.ModuleType("c32_03a_baseline_native_records")
    mod.__dict__["__file__"] = os.path.join(PACKAGE_DIR, "native_records.py")
    exec(compile(src, "baseline_native_records.py", "exec"), mod.__dict__)
    observer_src = subprocess.run(
        ["git", "-C", REPO, "show", "%s:c/campaigns/c32_03a/observer.py" % BASELINE],
        capture_output=True, check=True).stdout
    baseline_observer = types.ModuleType("c32_03a_baseline_observer")
    baseline_observer.__dict__["__file__"] = os.path.join(PACKAGE_DIR, "observer.py")
    exec(compile(observer_src, "baseline_observer.py", "exec"), baseline_observer.__dict__)
    mod.O = baseline_observer
    return mod


def _native_slot(rid):
    return [copy.deepcopy(r) for r in STATE["records"] if r["request_id"] == rid]


def _multi_candidate_slot():
    """Constructed model-free fixture derived from the genuine canonical
    native harness request: widen three observed groups, then enumerate the
    four adjacent pairs using the recorded group identities and widths."""
    slot = _native_slot(CANONICAL_RID)
    groups = sorted([r for r in slot if r["kind"] == "group"],
                    key=lambda x: x["position"])
    for g, width in zip(groups[2:5], (10, 10, 10)):
        g["width"] = width
    call = next(r for r in slot if r["kind"] == "call")
    call.update({"candidate_count": 4, "candidates_expected": 4, "candidates_recorded": 4,
                 "routed_rows": sum(g["width"] for g in groups)})
    pre = next(r for r in slot if r["kind"] == "prefill")
    pre.update({"candidates_total": 4, "candidates_recorded": 4, "candidates_dropped": 0})
    slot = [r for r in slot if r["kind"] != "candidate"]
    for i, (left, right) in enumerate(zip(groups[:5], groups[1:5])):
        slot.append({
            "schema": N.SCHEMA_NATIVE, "kind": "candidate",
            "request_id": CANONICAL_RID, "call_id": 1,
            "e1": left["expert"], "e2": right["expert"],
            "n1": left["width"], "n2": right["width"],
            "position": i, "selected": i == 0,
        })
    return slot


def _mutate(slot, fn):
    result = copy.deepcopy(slot)
    fn(result)
    return result


def _legitimate_overflow_slot():
    """Constructed truncation of a genuine native canonical request. This
    does not repair archived R1 evidence or invent unretained groups."""
    slot = _native_slot(CANONICAL_RID)
    slot = [r for r in slot if r["kind"] != "group" or r["position"] < 4]
    next(r for r in slot if r["kind"] == "call")["groups_recorded"] = 4
    next(r for r in slot if r["kind"] == "prefill").update(
        {"groups_recorded": 4, "groups_dropped": 5, "complete": False})
    return slot


def _ncs():
    """Five independent R1 negative controls derived from genuine native records.

    Each entry is (id, description, baseline_expectation, mutation_fn).
    ``baseline_expectation`` is "complete" (baseline falsely accepted the
    malformed record as complete economic evidence) or "KeyError" (baseline
    failed to reject a malformed record with ObservationError).
    """
    def nc1(d):
        pre = next(r for r in d if r["kind"] == "prefill")
        pre["grouped_calls"] = 2

    def nc2(d):
        pre = next(r for r in d if r["kind"] == "prefill")
        pre["groups_total"] = 10

    def nc3(d):
        next(r for r in d if r["kind"] == "call").pop("groups_expected")

    def nc4(d):
        next(r for r in d if r["kind"] == "group" and r["position"] == 1)["position"] = 0

    def nc5(d):
        next(r for r in d if r["kind"] == "call")["attempt"] = "completed"

    return (
        ("NC1", "declared grouped_calls disagrees with received call records", "complete",
         lambda: _mutate(_native_slot(CANONICAL_RID), nc1)),
        ("NC2", "request-level groups_total disagrees with call-level declarations",
         "complete", lambda: _mutate(_native_slot(CANONICAL_RID), nc2)),
        ("NC3", "mandatory call field groups_expected missing", "KeyError",
         lambda: _mutate(_native_slot(CANONICAL_RID), nc3)),
        ("NC4", "duplicate group position in multi-candidate call",
         "complete", lambda: _mutate(_multi_candidate_slot(), nc4)),
        ("NC5", "attempt=completed without cooperative_completed group status", "complete",
         lambda: _mutate(_native_slot(CANONICAL_RID), nc5)),
    )


def setUpModule():
    STATE["baseline"] = _baseline_consumer()
    STATE["records"] = N.load_file(os.path.join(NATIVE_RAW, "native-normal-zc0.stderr.jsonl"))
    STATE["scenarios"] = {}
    with open(os.path.join(NATIVE_RAW, "native-normal-zc0.stdout.jsonl"),
              encoding="utf-8") as handle:
        for line in handle:
            if '"c32_03a_scenario"' in line:
                rec = json.loads(line)
                STATE["scenarios"][rec["name"]] = rec["request_id"]


class TestR1NegativeControlReproduction(unittest.TestCase):
    """Reproduce each baseline defect before asserting the corrected behavior."""

    def test_nc1_to_nc5_reproduced_on_baseline_and_rejected_after_correction(self):
        for nc_id, description, baseline_expectation, make_records in _ncs():
            with self.subTest(control=nc_id, description=description):
                baseline_records = make_records()
                if baseline_expectation == "complete":
                    obs = STATE["baseline"].observe_request(baseline_records, CANONICAL_RID)
                    self.assertTrue(obs.complete, "%s baseline should falsely accept" % nc_id)
                    self.assertEqual(A.analyze(obs)["status"], "complete")
                else:
                    with self.assertRaises(KeyError):
                        STATE["baseline"].observe_request(baseline_records, CANONICAL_RID)
                with self.assertRaises(O.ObservationError):
                    N.observe_request(make_records(), CANONICAL_RID)

    def test_baseline_negative_controls_log_is_reproducible(self):
        """Machine-readable reproduction of all five controls for evidence."""
        rows = []
        for nc_id, description, baseline_expectation, make_records in _ncs():
            row = {"id": nc_id, "description": description,
                   "baseline_expectation": baseline_expectation}
            try:
                obs = STATE["baseline"].observe_request(make_records(), CANONICAL_RID)
                row["baseline_result"] = "accepted_complete" if obs.complete else "partial_diagnostic"
            except Exception as error:
                row["baseline_result"] = type(error).__name__
            try:
                N.observe_request(make_records(), CANONICAL_RID)
                row["corrected_result"] = "accepted_complete"
            except O.ObservationError as error:
                row["corrected_result"] = "ObservationError: " + str(error)
            rows.append(row)
        STATE["reproduction"] = rows
        for row in rows:
            self.assertEqual(row["baseline_result"],
                             "accepted_complete" if row["baseline_expectation"] == "complete"
                             else "KeyError")
            self.assertIn("ObservationError", row["corrected_result"])


class TestF08CompletenessAuthority(unittest.TestCase):
    def _reject(self, records, rid=CANONICAL_RID):
        with self.assertRaises(O.ObservationError):
            N.observe_request(records, rid)

    def test_canonical_native_request_is_complete(self):
        obs = N.observe_request(_native_slot(CANONICAL_RID), CANONICAL_RID)
        self.assertTrue(obs.complete)
        self.assertEqual(A.analyze(obs)["status"], "complete")

    def test_declared_call_totals_and_identity_coverage(self):
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "prefill")
                             .update({"recorded_calls": 2, "grouped_calls": 2})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "prefill")
                             .update({"grouped_calls": 2, "recorded_calls": 1,
                                      "dropped_calls": 0})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"call_id": 2})))
        self._reject([r for r in _native_slot(CANONICAL_RID) if r["kind"] != "call"])

    def test_request_and_call_group_candidate_counters(self):
        for key, value in (("groups_total", 10), ("groups_recorded", 8),
                           ("groups_dropped", 1), ("candidates_total", 2),
                           ("candidates_recorded", 0), ("candidates_dropped", 1),
                           ("dropped_calls", 1)):
            with self.subTest(field=key, value=value):
                self._reject(_mutate(_native_slot(CANONICAL_RID),
                                     lambda d, k=key, v=value:
                                     next(r for r in d if r["kind"] == "prefill").update({k: v})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"groups_expected": 10, "groups_recorded": 9})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"candidates_expected": 2, "candidates_recorded": 1})))

    def test_mandatory_fields_strict_types_and_completeness_flags(self):
        call = next(r for r in _native_slot(CANONICAL_RID) if r["kind"] == "call")
        for field in ("attempt", "grouped_call_wall_ns", "incomplete",
                      "selection_observer_only", "groups_expected", "candidates_recorded"):
            with self.subTest(missing=field):
                recs = _native_slot(CANONICAL_RID)
                next(r for r in recs if r["kind"] == "call").pop(field)
                self._reject(recs)
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"routed_rows": True})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"incomplete": 0})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"attempt": "unknown"})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"grouped_call_wall_ns": [100, 0]})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "group")
                             .update({"timing_ns": [1, 2, 3]})))
        self.assertEqual(call["attempt"], "not_attempted")

    def test_unique_group_identities_positions_and_canonical_intervals(self):
        base = _multi_candidate_slot()
        self.assertEqual(N.observe_request(base, CANONICAL_RID).complete, True)
        self._reject(_mutate(base, lambda d:
                             next(r for r in d if r["kind"] == "group" and r["position"] == 1)
                             .update({"position": 0})))
        self._reject(_mutate(base, lambda d:
                             next(r for r in d if r["kind"] == "group" and r["position"] == 1)
                             .update({"expert": 4})))
        self._reject(_mutate(base, lambda d:
                             next(r for r in d if r["kind"] == "group" and r["position"] == 2)
                             .update({"position": 4})))
        self._reject(_mutate(base, lambda d:
                             next(r for r in d if r["kind"] == "group" and r["position"] == 2)
                             .update({"timing_ns": [1, 2]})))
        def not_observed_group(d):
            next(r for r in d if r["kind"] == "group" and r["position"] == 2).update(
                {"status": "not_observed", "timing_ns": None})
        obs = N.observe_request(_mutate(base, not_observed_group), CANONICAL_RID)
        self.assertFalse(obs.complete)
        self.assertEqual(A.analyze(obs)["status"], "partial_diagnostic")

    def test_candidate_membership_widths_adjacency_position_and_selection(self):
        base = _multi_candidate_slot()
        for key, value in (("n1", 99), ("n2", 1), ("position", 5), ("e2", 30),
                           ("selected", True), ("call_id", 9)):
            with self.subTest(candidate_field=key):
                self._reject(_mutate(base, lambda d, k=key, v=value:
                                     next(r for r in d if r["kind"] == "candidate"
                                          and r["position"] == 2).update({k: v})))
        self._reject(_mutate(base, lambda d:
                             d.append(dict(next(r for r in d if r["kind"] == "candidate"
                                                and r["position"] == 1)))))
        self._reject(_mutate(base, lambda d:
                             next(r for r in d if r["kind"] == "call")
                             .update({"selected_position": 1})))

    def test_attempt_status_and_associated_group_execution_status(self):
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"attempt": "completed"})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"selected": False, "selected_e1": -1,
                                      "selected_e2": -1, "selection_observer_only": False,
                                      "attempt": "failed"})))
        self._reject(_mutate(_native_slot(COOPERATIVE_RID),
                             lambda d: next(r for r in d if r["kind"] == "call")
                             .update({"attempt": "not_attempted"})))
        self._reject(_mutate(_native_slot(CANONICAL_RID),
                             lambda d: next(r for r in d if r["kind"] == "group")
                             .update({"status": "cooperative_completed", "timing_ns": None})))
        coop = N.observe_request(_native_slot(COOPERATIVE_RID), COOPERATIVE_RID)
        self.assertFalse(coop.complete)
        self.assertEqual(A.analyze(coop)["status"], "partial_diagnostic")

    def test_legitimate_native_overflow_is_diagnostic_only_not_rejected(self):
        slot = _legitimate_overflow_slot()
        obs = N.observe_request(slot, CANONICAL_RID)
        self.assertFalse(obs.complete)
        self.assertTrue(obs.overflow)
        result = A.analyze(obs)
        self.assertEqual(result["status"], "partial_diagnostic")
        self.assertFalse(result["complete_economic_results"])
        for key in ("groups", "candidate_associated_coverage",
                    "candidate_cost_distribution", "opportunity_bounds"):
            self.assertNotIn(key, result)

    def test_contradictory_complete_flag_on_overflow_counts_is_rejected(self):
        self._reject(_mutate(_legitimate_overflow_slot(),
                             lambda d: next(r for r in d if r["kind"] == "prefill")
                             .update({"complete": True})))

    def test_archived_r1_impossible_buffer_occupancy_is_rejected_not_repaired(self):
        archive = os.path.join(REPO, "docs/experiments/evidence/C32-03A-R1/raw",
                               "native-normal-zc0.stderr.jsonl")
        self._reject([r for r in N.load_file(archive) if r["request_id"] == OVERFLOW_RID],
                     OVERFLOW_RID)

    def test_source_incomplete_flag_without_record_loss_is_diagnostic(self):
        records = _native_slot(CANONICAL_RID)
        next(r for r in records if r["kind"] == "prefill")["complete"] = False
        self.assertEqual(A.analyze(N.observe_request(records, CANONICAL_RID))["status"],
                         "partial_diagnostic")

    def test_every_mandatory_field_and_strict_type_at_both_entry_paths(self):
        base = _native_slot(CANONICAL_RID)
        for kind, fields in N.RECORD_FIELDS.items():
            for field, field_type in fields.items():
                for bad in ("missing", "wrong_type"):
                    with self.subTest(kind=kind, field=field, mutation=bad):
                        records = copy.deepcopy(base)
                        record = next(r for r in records if r["kind"] == kind)
                        if bad == "missing":
                            record.pop(field)
                        else:
                            record[field] = (True if field_type == "int" else
                                             1 if field_type == "bool" else {})
                        self._reject(records)
                        with self.assertRaises(O.ObservationError):
                            N.parse_records(json.dumps(r) for r in records)

    def test_external_inventory_rejects_whole_request_loss_extras_and_reordering(self):
        one, two = _native_slot(CANONICAL_RID), _native_slot(COOPERATIVE_RID)
        self.assertEqual(list(N.observe_requests(one + two, [17, 18])), [17, 18])
        for records, inventory in ((one, [17, 18]), (one + two, [17]),
                                   (two + one, [17, 18]), (one, [17, 17]),
                                   (one, [True]), (one, [])):
            with self.subTest(inventory=inventory):
                with self.assertRaises(O.ObservationError):
                    N.observe_requests(records, inventory)

    def test_sparse_candidate_positions_and_later_selected_pair_are_valid(self):
        records = _multi_candidate_slot()
        records = [r for r in records if r["kind"] != "candidate" or r["position"] >= 2]
        call = next(r for r in records if r["kind"] == "call")
        call.update(candidate_count=2, candidates_expected=2, candidates_recorded=2,
                    selected_e1=13, selected_e2=14, selected_position=2)
        next(r for r in records if r["kind"] == "candidate" and r["position"] == 2)["selected"] = True
        next(r for r in records if r["kind"] == "prefill").update(
            candidates_total=2, candidates_recorded=2)
        self.assertTrue(N.observe_request(records, CANONICAL_RID).complete)

    def test_partial_path_still_checks_containment_and_disabled_config(self):
        records = _legitimate_overflow_slot()
        next(r for r in records if r["kind"] == "prefill")["prefill_wall_ns"][1] -= 1000000
        self._reject(records)
        with self.assertRaises(O.ObservationError):
            N.observe_request(_legitimate_overflow_slot(), CANONICAL_RID,
                              config=O.ObserverConfig(enabled=False))

    def test_candidate_only_loss_and_group_loss_keep_unavailable_members_diagnostic(self):
        records = _native_slot(CANONICAL_RID)
        records = [r for r in records if r["kind"] != "candidate"]
        next(r for r in records if r["kind"] == "call")["candidates_recorded"] = 0
        next(r for r in records if r["kind"] == "prefill").update(
            candidates_recorded=0, candidates_dropped=1, complete=False)
        self.assertEqual(A.analyze(N.observe_request(records, CANONICAL_RID))["status"],
                         "partial_diagnostic")
        records = _legitimate_overflow_slot()
        records = [r for r in records if r["kind"] != "group"]
        next(r for r in records if r["kind"] == "call")["groups_recorded"] = 0
        next(r for r in records if r["kind"] == "prefill").update(
            groups_recorded=0, groups_dropped=9)
        obs = N.observe_request(records, CANONICAL_RID)
        self.assertFalse(obs.complete)
        self.assertTrue(all(not a.available for a in obs.associations))
        self.assertEqual(len(obs.groups), 0)  # No reconstructed members.

    def test_no_candidate_canonical_call_and_duplicate_json_fields(self):
        records = _native_slot(CANONICAL_RID)
        records = [r for r in records if r["kind"] != "candidate"]
        next(r for r in records if r["kind"] == "call").update(
            candidate_count=0, candidates_expected=0, candidates_recorded=0,
            selected=False, selected_e1=-1, selected_e2=-1, selected_position=-1, attempt="none")
        next(r for r in records if r["kind"] == "prefill").update(
            candidates_total=0, candidates_recorded=0)
        self.assertTrue(N.observe_request(records, CANONICAL_RID).complete)
        with self.assertRaises(O.ObservationError):
            N.parse_records(['{"schema":"%s","kind":"call","kind":"prefill"}' % N.SCHEMA_NATIVE])


if __name__ == "__main__":
    unittest.main(verbosity=2)
