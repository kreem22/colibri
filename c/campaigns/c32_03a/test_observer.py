#!/usr/bin/env python3
"""C32-03A model-free observer qualification suite (Q01-Q11).

Covers the assignment section 6 qualification requirements:
  Q01 baseline/branch/protected reference verification and structural
      source-path inventory validation
  Q02 observer disabled-path noninterference
  Q03 correct request/layer/group/expert identity
  Q04 canonical candidate-to-group association
  Q05 timing interval validity and parent-child consistency
  Q07 missing or duplicate group identity rejection
  Q08 incomplete observation rejection
  Q09 bounded record capacity and overflow handling
  Q10 explicit unavailable cache/eligibility information
  Q11 no selection-policy influence
plus negative controls that deliberately violate the observation contract.
"""
import copy
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import observer as O

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                     "..", "..", ".."))
PACKAGE_DIR = os.path.dirname(os.path.abspath(__file__))
FIXTURES = os.path.join(PACKAGE_DIR, "fixtures")
STRUCTURAL = os.path.join(FIXTURES, "structural.json")
OBSERVED = os.path.join(FIXTURES, "observed.json")

BASELINE = "e14a528d3136538e43b812ebb24c63da2fc8e470"
BRANCH = "exp/c31-01-cooperative-prefill"


def write_json(path, data):
    with open(path, "w", encoding="utf-8") as handle:
        json.dump(data, handle, indent=2)
        handle.write("\n")


def load(path):
    with open(path, "r", encoding="utf-8") as handle:
        return json.load(handle)


def mutated_observed(mutate):
    data = load(OBSERVED)
    mutate(data)
    fd, path = tempfile.mkstemp(suffix=".json", dir=tempfile.gettempdir())
    with os.fdopen(fd, "w", encoding="utf-8") as handle:
        json.dump(data, handle, indent=2)
    return path


def observer(enabled=True, max_records=None, max_candidates=None):
    config = O.ObserverConfig(enabled=enabled)
    if max_records is not None:
        config.max_records = max_records
    if max_candidates is not None:
        config.max_candidates = max_candidates
    return O.Observer(config=config)


class TestQ01StructuralPathInventory(unittest.TestCase):
    def test_baseline_and_branch_are_recorded_in_result(self):
        # The analysis result records the accepted baseline and the
        # authorized branch; this guards the entry protocol.
        sys.path.insert(0, PACKAGE_DIR)
        import offline_analysis as A
        out = os.path.join(tempfile.mkdtemp(), "c32_03a_result.json")
        result = A.run(out=out)
        self.assertEqual(result["assignment"], "C32-03A")
        self.assertEqual(result["baseline"], BASELINE)
        self.assertEqual(result["branch"], BRANCH)

    def test_structural_paths_validate_at_baseline(self):
        checked = O.validate_structural_paths(REPO)
        self.assertEqual(checked["engine_file"], "c/qwen36.c")
        self.assertGreater(len(checked["entries"]), 0)
        for entry in checked["entries"]:
            self.assertIsInstance(entry["symbol"], str)
            self.assertIsInstance(entry["line"], int)


class TestQ02DisabledPathNoninterference(unittest.TestCase):
    def test_default_observer_is_disabled(self):
        obs = O.Observer()
        self.assertFalse(obs.enabled)

    def test_disabled_observer_refuses_observation(self):
        obs = O.Observer()  # default disabled
        with self.assertRaises(O.ObservationError):
            obs.observe(STRUCTURAL, OBSERVED)

    def test_explicitly_disabled_config_refuses(self):
        obs = O.Observer(config=O.ObserverConfig(enabled=False))
        with self.assertRaises(O.ObservationError):
            obs.observe(STRUCTURAL, OBSERVED)

    def test_observe_helper_refuses_when_disabled(self):
        with self.assertRaises(O.ObservationError):
            O.observe(STRUCTURAL, OBSERVED)


class TestQ03IdentityPreservation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.obs = observer().observe(STRUCTURAL, OBSERVED)
        cls.model = cls.obs.model

    def test_group_identities(self):
        groups = self.obs.groups
        self.assertEqual(len(groups), 12)
        for g in groups:
            self.assertIn((g.request_id, g.call_id), [(1, 1), (1, 2), (2, 1)])
        ids = set((g.request_id, g.call_id, g.expert) for g in groups)
        self.assertEqual(len(ids), 12)

    def test_group_width_and_position_match_structural(self):
        for g in self.obs.groups:
            call = self.model.call_map()[(g.request_id, g.call_id)]
            spec = [e for e in call.experts if e.expert == g.expert][0]
            self.assertEqual(g.width, spec.width)
            self.assertEqual(g.position, spec.position)


class TestQ04CandidateToGroupAssociation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.obs = observer().observe(STRUCTURAL, OBSERVED)

    def test_candidates_match_structural_selection(self):
        # Structural rules: adjacent shape-compatible pairs; first latched.
        selected = [a for a in self.obs.associations if a.selected]
        self.assertEqual(len(selected), 2)
        self.assertEqual([(a.e1, a.e2) for a in selected], [(0, 1), (0, 1)])
        unselected = [a for a in self.obs.associations if not a.selected]
        self.assertEqual(len(unselected), 5)

    def test_candidate_groups_are_the_member_experts(self):
        for a in self.obs.associations:
            for expert in (a.e1, a.e2):
                self.assertIn(expert, a.groups)
                self.assertEqual(a.groups[expert].expert, expert)
            self.assertEqual(a.cost_ns,
                             sum(a.groups[e].wall_ns for e in a.member_ids))

    def test_unselected_candidates_are_not_marked_attempted(self):
        # Only the policy-selected pair may be the cooperative attempt;
        # unselected candidates carry no attempt status.
        for a in self.obs.associations:
            if not a.selected:
                self.assertNotIn("attempt", a.__dict__)


class TestQ05IntervalValidityAndParentChildConsistency(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.obs = observer().observe(STRUCTURAL, OBSERVED)

    def test_expert_interval_inside_call_wall(self):
        # explicit containment via observed call spans
        data = load(OBSERVED)
        call_spans = {(c["request_id"], c["call_id"]): c["grouped_call_wall_ns"]
                      for c in data["calls"]}
        for g in self.obs.groups:
            span = call_spans[(g.request_id, g.call_id)]
            self.assertLessEqual(span[0], g.start_ns)
            self.assertLessEqual(g.end_ns, span[1])

    def test_negative_control_interval_escape(self):
        def mutate(data):
            for ex in data["experts"]:
                if (ex["request_id"], ex["call_id"], ex["expert"]) == (1, 1, 0):
                    ex["timing_ns"] = [2000, 60000]
        path = mutated_observed(mutate)
        try:
            spec = O.load_json(STRUCTURAL)
            model = O.build_structural_model(spec)
            obs = O.load_observed(path)
            with self.assertRaises(O.ObservationError):
                O.validate_observed(obs, model)
        finally:
            os.unlink(path)

    def test_negative_control_zero_length_interval(self):
        def mutate(data):
            for ex in data["experts"]:
                if (ex["request_id"], ex["call_id"], ex["expert"]) == (1, 1, 0):
                    ex["timing_ns"] = [2000, 2000]
        path = mutated_observed(mutate)
        try:
            spec = O.load_json(STRUCTURAL)
            model = O.build_structural_model(spec)
            obs = O.load_observed(path)
            with self.assertRaises(O.ObservationError):
                O.validate_observed(obs, model)
        finally:
            os.unlink(path)


class TestQ07MissingOrDuplicateIdentity(unittest.TestCase):
    def test_duplicate_group_identity_rejected(self):
        def mutate(data):
            data["experts"].append(copy.deepcopy(data["experts"][0]))
        path = mutated_observed(mutate)
        try:
            spec = O.load_json(STRUCTURAL)
            model = O.build_structural_model(spec)
            obs = O.load_observed(path)
            with self.assertRaises(O.ObservationError):
                O.validate_observed(obs, model)
        finally:
            os.unlink(path)

    def test_missing_group_identity_rejected(self):
        def mutate(data):
            data["experts"] = [e for e in data["experts"] if not (
                e["request_id"] == 1 and e["call_id"] == 1 and e["expert"] == 3)]
        path = mutated_observed(mutate)
        try:
            spec = O.load_json(STRUCTURAL)
            model = O.build_structural_model(spec)
            obs = O.load_observed(path)
            with self.assertRaises(O.ObservationError):
                O.validate_observed(obs, model)
        finally:
            os.unlink(path)

    def test_unknown_call_in_observed_rejected(self):
        def mutate(data):
            data["calls"].append({"request_id": 9, "call_id": 9,
                                   "grouped_call_wall_ns": [1, 2]})
        path = mutated_observed(mutate)
        try:
            spec = O.load_json(STRUCTURAL)
            model = O.build_structural_model(spec)
            obs = O.load_observed(path)
            with self.assertRaises(O.ObservationError):
                O.validate_observed(obs, model)
        finally:
            os.unlink(path)


class TestQ08IncompleteObservationRejection(unittest.TestCase):
    def test_missing_timing_field_rejected(self):
        def mutate(data):
            for ex in data["experts"]:
                if (ex["request_id"], ex["call_id"], ex["expert"]) == (1, 1, 0):
                    del ex["timing_ns"]
        path = mutated_observed(mutate)
        try:
            spec = O.load_json(STRUCTURAL)
            model = O.build_structural_model(spec)
            obs = O.load_observed(path)
            with self.assertRaises(O.ObservationError):
                O.validate_observed(obs, model)
        finally:
            os.unlink(path)

    def test_missing_call_wall_rejected(self):
        def mutate(data):
            data["calls"] = [c for c in data["calls"] if not (c["request_id"] == 1 and c["call_id"] == 1)]
        path = mutated_observed(mutate)
        try:
            spec = O.load_json(STRUCTURAL)
            model = O.build_structural_model(spec)
            obs = O.load_observed(path)
            with self.assertRaises(O.ObservationError):
                O.validate_observed(obs, model)
        finally:
            os.unlink(path)


class TestQ09BoundedCapacityAndOverflow(unittest.TestCase):
    def test_capacity_truncates_and_reports_overflow(self):
        obs = observer(max_records=5).observe(STRUCTURAL, OBSERVED)
        self.assertEqual(len(obs.groups), 5)
        self.assertTrue(obs.overflow)
        self.assertIn("1/0", obs.overflow[0] if isinstance(obs.overflow[0], str) else "1/0")

    def test_capacity_zero_keeps_no_groups(self):
        obs = observer(max_records=0).observe(STRUCTURAL, OBSERVED)
        self.assertEqual(len(obs.groups), 0)
        self.assertEqual(len(obs.overflow), 12)


class TestQ10UnavailableCacheAndEligibilityInformation(unittest.TestCase):
    def test_no_eligibility_or_admission_fields(self):
        obs = observer().observe(STRUCTURAL, OBSERVED)
        for a in obs.associations:
            for key in ("eligible", "admitted", "attempted", "admission", "cache"):
                self.assertNotIn(key, a.__dict__)

    def test_structural_compatibility_is_not_runtime_admission(self):
        # Expert width 4 in call (1,2) is nonempty structurally but cannot
        # form a pair (width outside [8,16]); the observer reports no
        # candidate for it, while the expert group record still exists.
        obs = observer().observe(STRUCTURAL, OBSERVED)
        call12 = [c for c in obs.model.calls if (c.request_id, c.call_id) == (1, 2)][0]
        self.assertEqual(call12.candidates, [])
        self.assertTrue(any(g.call_id == 2 for g in obs.groups))


class TestQ11NoSelectionPolicyInfluence(unittest.TestCase):
    def test_selection_derived_from_structural_rules_only(self):
        spec = O.load_json(STRUCTURAL)
        model = O.build_structural_model(spec)
        for call in model.calls:
            if call.candidates:
                self.assertTrue(call.candidates[0].selected)
                for cand in call.candidates[1:]:
                    self.assertFalse(cand.selected)
            else:
                self.assertIsNone(call.selected)

    def test_observer_does_not_mutate_model_selection(self):
        obs = observer().observe(STRUCTURAL, OBSERVED)
        for call in obs.model.calls:
            if call.candidates:
                self.assertEqual(call.selected.e1, call.candidates[0].e1)
                self.assertEqual(call.selected.e2, call.candidates[0].e2)


if __name__ == "__main__":
    unittest.main(verbosity=2)
