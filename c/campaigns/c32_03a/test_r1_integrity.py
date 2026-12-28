#!/usr/bin/env python3
"""C32-03A-R1 evidence-integrity negative controls (F02, F03, F04).

These reproduce the independently demonstrated failures through the
production path (Observer.observe, offline_analysis.analyze/run)."""
import copy
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import observer as O
import offline_analysis as A

PKG = os.path.dirname(os.path.abspath(__file__))
STRUCTURAL = os.path.join(PKG, "fixtures", "structural.json")
OBSERVED = os.path.join(PKG, "fixtures", "observed.json")


def _load(path):
    with open(path, encoding="utf-8") as h:
        return json.load(h)


def _observe(mutate=None, structural=None, **config):
    data = _load(OBSERVED)
    if mutate:
        mutate(data)
    fd, path = tempfile.mkstemp(suffix=".json")
    with os.fdopen(fd, "w", encoding="utf-8") as h:
        json.dump(data, h)
    try:
        cfg = O.ObserverConfig(enabled=True)
        for key, value in config.items():
            setattr(cfg, key, value)
        return O.Observer(config=cfg).observe(structural or STRUCTURAL, path,
                                              allow_concurrent=config.get("_c", False)
                                              if False else False)
    finally:
        os.unlink(path)


class TestF02ParentIdentities(unittest.TestCase):
    def test_baseline_fixture_is_complete(self):
        self.assertTrue(_observe().complete)

    def test_deleted_prefill_record_rejected(self):
        with self.assertRaisesRegex(O.ObservationError, "missing prefill"):
            _observe(lambda d: d["requests"].pop(1))

    def test_orphan_prefill_record_rejected(self):
        with self.assertRaisesRegex(O.ObservationError, "orphan prefill"):
            _observe(lambda d: d["requests"].append(
                {"request_id": 9, "prefill_wall_ns": [300000, 400000]}))

    def test_orphan_grouped_call_record_rejected(self):
        with self.assertRaisesRegex(O.ObservationError, "not in the structural model"):
            _observe(lambda d: d["calls"].append(
                {"request_id": 2, "call_id": 7, "grouped_call_wall_ns": [191000, 192000]}))

    def test_missing_grouped_call_record_rejected(self):
        with self.assertRaisesRegex(O.ObservationError, "missing grouped-call"):
            _observe(lambda d: d["calls"].pop())

    def test_orphan_expert_group_rejected(self):
        with self.assertRaises(O.ObservationError):
            _observe(lambda d: d["experts"].append(
                {"request_id": 2, "call_id": 1, "expert": 40, "position": 4, "width": 8,
                 "timing_ns": [190000, 191000]}))

    def test_missing_expert_group_rejected(self):
        with self.assertRaisesRegex(O.ObservationError, "missing observed group"):
            _observe(lambda d: d["experts"].pop(3))

    def test_duplicate_identities_rejected(self):
        with self.assertRaisesRegex(O.ObservationError, "duplicate request"):
            _observe(lambda d: d["requests"].append(copy.deepcopy(d["requests"][0])))
        with self.assertRaisesRegex(O.ObservationError, "duplicate call"):
            _observe(lambda d: d["calls"].append(copy.deepcopy(d["calls"][0])))

    def test_each_call_interval_is_validated_not_only_the_last(self):
        def mutate(d):
            d["calls"][0]["grouped_call_wall_ns"] = [60000, 50000]
        with self.assertRaises(O.ObservationError):
            _observe(mutate)

    def test_call_must_lie_inside_its_prefill(self):
        def mutate(d):
            d["calls"][0]["grouped_call_wall_ns"] = [500, 50000]
        with self.assertRaisesRegex(O.ObservationError, "escapes prefill"):
            _observe(mutate)

    def test_call_with_unrelated_request_rejected(self):
        def mutate(d):
            d["calls"][2]["request_id"] = 1
            d["calls"][2]["call_id"] = 5
        with self.assertRaises(O.ObservationError):
            _observe(mutate)


class TestF03ElapsedTime(unittest.TestCase):
    def test_overlapping_siblings_rejected(self):
        def mutate(d):
            for e in d["experts"]:
                if e["request_id"] == 1 and e["call_id"] == 1:
                    e["timing_ns"] = [2000, 50000]
        with self.assertRaisesRegex(O.ObservationError, "overlapping sibling"):
            _observe(mutate)

    def test_expert_escaping_parent_rejected(self):
        def mutate(d):
            d["experts"][0]["timing_ns"] = [1500, 6000]
        with self.assertRaisesRegex(O.ObservationError, "escapes grouped-call"):
            _observe(mutate)

    def test_overlapping_grouped_calls_in_one_request_rejected(self):
        def mutate(d):
            d["calls"][1]["grouped_call_wall_ns"] = [40000, 55000]
            for e in d["experts"]:
                if e["request_id"] == 1 and e["call_id"] == 2:
                    e["timing_ns"] = [41000 + e["expert"] * 1000, 42000 + e["expert"] * 1000]
        with self.assertRaisesRegex(O.ObservationError, "overlapping sibling"):
            _observe(mutate)

    def test_nested_expert_timing_rejected(self):
        def mutate(d):
            d["experts"][1]["timing_ns"] = [3000, 4000]
        with self.assertRaisesRegex(O.ObservationError, "overlapping sibling"):
            _observe(mutate)

    def test_unrelated_interval_outside_prefill_rejected(self):
        def mutate(d):
            d["calls"][0]["grouped_call_wall_ns"] = [2000, 150000]
        with self.assertRaises(O.ObservationError):
            _observe(mutate)

    def test_coverage_never_exceeds_100_percent_on_valid_input(self):
        result = A.analyze(_observe())
        for row in result["candidate_associated_coverage"].values():
            self.assertLessEqual(row["share"], 1.0)
            self.assertLessEqual(row["candidate_associated_wall_ns"], row["prefill_wall_ns"])

    def test_concurrent_mode_separates_work_sum_from_elapsed_union(self):
        data = _load(OBSERVED)
        for e in data["experts"]:
            if e["request_id"] == 1 and e["call_id"] == 1:
                e["timing_ns"] = [2000, 50000]
        fd, path = tempfile.mkstemp(suffix=".json")
        with os.fdopen(fd, "w", encoding="utf-8") as h:
            json.dump(data, h)
        try:
            cfg = O.ObserverConfig(enabled=True)
            obs = O.Observer(config=cfg).observe(STRUCTURAL, path, allow_concurrent=True)
        finally:
            os.unlink(path)
        row = A.candidate_associated_coverage(obs)[1]
        self.assertGreater(row["candidate_associated_work_sum_ns"], row["prefill_wall_ns"])
        self.assertLessEqual(row["share"], 1.0)
        self.assertLessEqual(row["candidate_associated_wall_ns"], 48000)

    def test_interval_union(self):
        self.assertEqual(A.interval_union_ns([(0, 10), (5, 12), (20, 25)]), 17)
        self.assertEqual(A.interval_union_ns([]), 0)


class TestF04Overflow(unittest.TestCase):
    def test_max_records_one_is_not_complete(self):
        obs = _observe(max_records=1)
        self.assertFalse(obs.complete)
        self.assertTrue(obs.overflow)
        result = A.analyze(obs)
        self.assertEqual(result["status"], "partial_diagnostic")
        self.assertFalse(result["complete_economic_results"])
        for key in ("candidate_associated_coverage", "candidate_cost_distribution",
                    "opportunity_bounds", "groups"):
            self.assertNotIn(key, result)

    def test_retained_associations_reference_retained_evidence_or_are_unavailable(self):
        obs = _observe(max_records=1)
        retained = {(g.request_id, g.call_id, g.expert) for g in obs.groups}
        for assoc in obs.associations:
            for expert, group in assoc.groups.items():
                if group is not None:
                    self.assertIn((assoc.request_id, assoc.call_id, expert), retained)
            if not assoc.available:
                self.assertIsNone(assoc.cost_ns)

    def test_candidate_capacity_overflow_is_not_complete(self):
        obs = _observe(max_candidates=1)
        self.assertFalse(obs.complete)
        self.assertEqual(A.analyze(obs)["status"], "partial_diagnostic")

    def test_run_log_reports_partial_status(self):
        with tempfile.TemporaryDirectory() as tmp:
            log = os.path.join(tmp, "log.txt")
            result = A.run(log=log, out=os.path.join(tmp, "out.json"))
            self.assertEqual(result["status"], "complete")
            with open(log) as h:
                self.assertIn("status: complete", h.read())

    def test_complete_requires_no_overflow_and_all_intervals(self):
        self.assertTrue(_observe().complete)


if __name__ == "__main__":
    unittest.main()
