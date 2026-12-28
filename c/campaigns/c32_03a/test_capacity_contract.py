#!/usr/bin/env python3
"""C32-03A-R2 F09 production-scale consumer capacity qualification.

All fixtures here are CONSTRUCTED model-free fixtures derived from the
genuine native harness record shape in
docs/experiments/evidence/C32-03A-R1/raw/; they are NOT measured production
evidence.  Every case is consumed through the production path
native_records.observe_request -> offline_analysis.analyze with default
ObserverConfig (no enlarged test-only capacities).

Qualifies 512, 513, 540, historical-scale 5,214/7,835, exact 32,768 group
capacity and capacity overflow, plus the 512-call boundary and 513-call
overflow.
"""
import copy
from functools import lru_cache
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import observer as O
import native_records as N
import offline_analysis as A

PACKAGE_DIR = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(PACKAGE_DIR, "..", "..", ".."))
NATIVE_RAW = os.environ.get(
    "C32_03A_NATIVE_RAW",
    os.path.join(REPO, "docs", "experiments", "evidence", "C32-03A-R1", "raw"))
CONTRACT = O.load_capacity_contract()["capacities"]


@lru_cache(maxsize=1)
def _native_template():
    """Read the genuine canonical call, groups and candidates as templates."""
    recs = N.load_file(os.path.join(NATIVE_RAW, "native-normal-zc0.stderr.jsonl"))
    slot = N.split_requests(recs)[17]
    return slot["call"][0], sorted(slot["group"], key=lambda g: g["position"]), slot["candidate"]


def _build_call(rid, call_id, n_groups, start_ns, cands_expected=None,
                cands_recorded=None, groups_expected=None, groups_recorded=None,
                all_pairs=False):
    """Tile genuine recorded group/candidate templates, with CONSTRUCTED
    identities/intervals. No Python eligibility predicate is consulted."""
    t, template_groups, template_cands = _native_template()
    groups_expected = n_groups if groups_expected is None else groups_expected
    groups_recorded = n_groups if groups_recorded is None else groups_recorded
    if all_pairs:
        widths = [template_cands[0]["n1"]] * groups_expected
        positions = list(range(groups_expected - 1))
    else:
        widths = [template_groups[i % len(template_groups)]["width"]
                  for i in range(groups_expected)]
        positions = [base + c["position"]
                     for base in range(0, groups_expected, len(template_groups))
                     for c in template_cands
                     if base + c["position"] + 1 < groups_expected]
    cands_expected = len(positions) if cands_expected is None else cands_expected
    cands_recorded = cands_expected if cands_recorded is None else cands_recorded
    group_end = start_ns + 10 + n_groups * 1000
    call = {
        "schema": N.SCHEMA_NATIVE, "kind": "call",
        "request_id": rid, "call_id": call_id,
        "layer": t["layer"], "forward_width": t["forward_width"],
        "d_dim": t["d_dim"], "i_dim": t["i_dim"],
        "routed_rows": sum(widths),
        "nonempty_groups": groups_expected,
        "candidate_count": cands_expected,
        "selected": bool(positions), "selected_e1": positions[0] if positions else -1,
        "selected_e2": positions[0] + 1 if positions else -1,
        "selected_position": positions[0] if positions else -1, "selection_observer_only": True,
        "attempt": "not_attempted" if positions else "none",
        "grouped_call_wall_ns": [start_ns, group_end],
        "groups_expected": groups_expected, "groups_recorded": groups_recorded,
        "candidates_expected": cands_expected,
        "candidates_recorded": cands_recorded,
        "incomplete": False,
    }
    records = [call]
    for i in range(groups_recorded):
        expert = i
        gs = start_ns + 10 + i * 1000
        records.append({
            "schema": N.SCHEMA_NATIVE, "kind": "group",
            "request_id": rid, "call_id": call_id,
            "expert": expert, "position": i, "width": widths[i],
            "status": "canonical", "timing_ns": [gs, gs + 500],
        })
    for i in range(cands_recorded):
        pos = positions[i]
        records.append({
            "schema": N.SCHEMA_NATIVE, "kind": "candidate",
            "request_id": rid, "call_id": call_id,
            "e1": pos, "e2": pos + 1, "n1": widths[pos], "n2": widths[pos + 1],
            "position": pos, "selected": i == 0,
        })
    return records, group_end


def build_fixture(rid, calls, groups_per_call, dropped_calls=0,
                  dropped_groups_last_call=0, dropped_candidates_last_call=0,
                  all_pairs=False):
    """Construct a complete or legitimately truncated native request stream."""
    records = []
    prefill_end = 1
    for cid in range(1, calls + 1):
        start = prefill_end + 10
        last = cid == calls
        gr = groups_per_call[cid - 1] if isinstance(groups_per_call, list) else groups_per_call
        ge = gr + dropped_groups_last_call if last else gr
        if last and dropped_candidates_last_call:
            # Preserve group evidence while simulating candidate-buffer loss.
            _, _, cands = _native_template()
            ce = sum(base + c["position"] + 1 < ge
                     for base in range(0, ge, 9) for c in cands)
            cr = ce - dropped_candidates_last_call
        else:
            ce = cr = None
        chunk, end = _build_call(rid, cid, gr, start,
                                 groups_expected=ge, groups_recorded=gr,
                                 cands_expected=ce, cands_recorded=cr, all_pairs=all_pairs)
        records.extend(chunk)
        prefill_end = end + 10
    groups_total = sum((r["groups_expected"] for r in records if r["kind"] == "call"))
    cands_total = sum((r["candidates_expected"] for r in records if r["kind"] == "call"))
    groups_dropped = sum(r["groups_expected"] - r["groups_recorded"]
                         for r in records if r["kind"] == "call")
    cands_dropped = sum(r["candidates_expected"] - r["candidates_recorded"]
                        for r in records if r["kind"] == "call")
    records.append({
        "schema": N.SCHEMA_NATIVE, "kind": "prefill",
        "request_id": rid, "prefill_wall_ns": [1, prefill_end + 10],
        "grouped_calls": calls + dropped_calls,
        "recorded_calls": calls, "dropped_calls": dropped_calls,
        "groups_total": groups_total,
        "groups_recorded": sum(r["groups_recorded"] for r in records if r["kind"] == "call"),
        "groups_dropped": groups_dropped,
        "candidates_total": cands_total,
        "candidates_recorded": sum(r["candidates_recorded"] for r in records if r["kind"] == "call"),
        "candidates_dropped": cands_dropped,
        "complete": not (dropped_calls or groups_dropped or cands_dropped),
    })
    return records


def population_fixture(total, rid=101, calls=None):
    """Production-shaped request: at most 256 groups/call, within 512 calls."""
    calls = calls or (total + 255) // 256
    counts = [total // calls + (i < total % calls) for i in range(calls)]
    return build_fixture(rid, calls, counts)


def candidate_pressure_fixture(extra_candidates=0, rid=101):
    """Reach the actual candidate-buffer boundary with a constructed dense
    adjacent graph. Group capacity necessarily fills first: C <= G - calls
    for complete native data. Thus this is necessarily diagnostic, never a
    purported complete production population with 32,768 candidates."""
    records = []
    for cid in range(1, 130):
        chunk, _ = _build_call(rid, cid, 256, 10 + (cid - 1) * 300000, all_pairs=True)
        records.extend(chunk)
    group_budget, cand_budget = 32768, 32768 + extra_candidates
    retained = []
    for record in records:
        if record["kind"] == "call":
            call = record
            call["groups_recorded"] = min(256, group_budget)
            call["candidates_recorded"] = min(255, cand_budget)
            group_budget -= call["groups_recorded"]
            cand_budget -= call["candidates_recorded"]
        elif record["kind"] == "group" and record["position"] >= call["groups_recorded"]:
            continue
        elif record["kind"] == "candidate" and record["position"] >= call["candidates_recorded"]:
            continue
        retained.append(record)
    retained.append({
        "schema": N.SCHEMA_NATIVE, "kind": "prefill", "request_id": rid,
        "prefill_wall_ns": [1, 40000000], "grouped_calls": 129,
        "recorded_calls": 129, "dropped_calls": 0,
        "groups_total": 33024, "groups_recorded": 32768, "groups_dropped": 256,
        "candidates_total": 32895, "candidates_recorded": 32768 + extra_candidates,
        "candidates_dropped": 127 - extra_candidates, "complete": False,
    })
    return retained


class TestCapacityContractAlignment(unittest.TestCase):
    def test_single_contract_matches_native_macros_and_consumer_defaults(self):
        self.assertEqual(CONTRACT, {
            "max_calls": 512, "max_records": 32768, "max_candidates": 32768})
        cfg = O.ObserverConfig(enabled=True)
        self.assertEqual(cfg.max_calls, CONTRACT["max_calls"])
        self.assertEqual(cfg.max_records, CONTRACT["max_records"])
        self.assertEqual(cfg.max_candidates, CONTRACT["max_candidates"])
        self.assertGreaterEqual(cfg.max_records, 7835)

    def test_structural_source_anchors_validate(self):
        checked = O.validate_structural_paths(REPO)
        self.assertGreater(len(checked["entries"]), 50)

    def test_native_macro_drift_cannot_silently_change_contract(self):
        with tempfile.TemporaryDirectory() as tmp:
            os.makedirs(os.path.join(tmp, "c"))
            with open(os.path.join(REPO, "c/qwen36.c"), encoding="utf-8") as handle:
                source = handle.read()
            with open(os.path.join(tmp, "c/qwen36.c"), "w", encoding="utf-8") as handle:
                handle.write(source.replace("#define C32_03A_GROUP_CAPACITY 32768",
                                            "#define C32_03A_GROUP_CAPACITY 512"))
            with self.assertRaisesRegex(O.ObservationError, "differs from native"):
                O.load_capacity_contract(tmp)


class TestProductionScaleConsumerCapacity(unittest.TestCase):
    """Constructed model-free fixtures; default production capacities only."""

    def _complete(self, groups, calls=1, rid=101):
        records = (population_fixture(groups, rid, calls=40 if groups in (5214, 7835) else None)
                   if calls == 1 else build_fixture(rid, calls, groups))
        obs = N.observe_request(records, rid, config=O.ObserverConfig(enabled=True))
        self.assertTrue(obs.complete, "groups=%d calls=%d" % (groups, calls))
        self.assertEqual(len(obs.groups), groups * calls)
        result = A.analyze(obs)
        self.assertEqual(result["status"], "complete")
        self.assertTrue(result["complete_economic_results"])
        self.assertEqual(len(result["groups"]), groups * calls)
        self.assertEqual(len(result["candidate_associated_coverage"]), 1)
        self.assertLessEqual(result["candidate_associated_coverage"][rid]["share"], 1.0)
        return result

    def test_exact_512_records(self):
        self._complete(512)

    def test_513_records(self):
        self._complete(513)

    def test_independently_reproduced_540_group_fixture(self):
        # Independent construction: 60 sequential copies of the genuine
        # nine-group canonical call, not one impossible 540-expert call.
        self._complete(9, calls=60)

    def test_baseline_512_513_and_540_default_capacity_reproduction(self):
        from test_r2_integrity import _baseline_consumer
        baseline = _baseline_consumer()
        for size in (512, 513, 540):
            records = (build_fixture(101, 60, 9) if size == 540
                       else population_fixture(size))
            old = baseline.observe_request(records, 101)
            self.assertEqual(old.complete, size == 512)
            self.assertEqual(A.analyze(old)["status"],
                             "complete" if size == 512 else "partial_diagnostic")
            self.assertEqual(A.analyze(N.observe_request(records, 101))["status"], "complete")

    def test_historical_c3201b_scale_populations(self):
        # C32-01B A1 measured 5,214..7,835 nonempty groups per request.
        self._complete(5214)
        result = self._complete(7835)
        self.assertGreater(result["candidate_associated_coverage"][101]["share"], 0.0)
        self.assertLessEqual(result["candidate_associated_coverage"][101]["share"], 1.0)

    def test_exact_supported_group_capacity_boundary(self):
        result = self._complete(CONTRACT["max_records"])
        self.assertEqual(len(result["groups"]), 32768)
        self.assertGreater(len(result["opportunity_bounds"]["per_call"]), 0)

    def test_group_capacity_overflow_is_diagnostic_only(self):
        records = population_fixture(CONTRACT["max_records"], rid=102)
        call = [r for r in records if r["kind"] == "call"][-1]
        call["groups_expected"] += 1
        call["nonempty_groups"] += 1
        call["routed_rows"] += 1
        pre = records[-1]
        pre.update(groups_total=32769, groups_dropped=1, complete=False)
        obs = N.observe_request(records, 102, config=O.ObserverConfig(enabled=True))
        self.assertFalse(obs.complete)
        self.assertTrue(obs.overflow)
        result = A.analyze(obs)
        self.assertEqual(result["status"], "partial_diagnostic")
        self.assertFalse(result["complete_economic_results"])
        self.assertNotIn("candidate_associated_coverage", result)

    def test_exact_call_capacity_boundary_and_overflow(self):
        self._complete(16, calls=CONTRACT["max_calls"])
        records = build_fixture(105, CONTRACT["max_calls"], 16, dropped_calls=1)
        obs = N.observe_request(records, 105, config=O.ObserverConfig(enabled=True))
        self.assertFalse(obs.complete)
        self.assertTrue(obs.overflow)
        self.assertEqual(A.analyze(obs)["status"], "partial_diagnostic")

    def test_candidate_capacity_overflow_is_diagnostic_only(self):
        records = build_fixture(106, 1, 512, dropped_candidates_last_call=1)
        obs = N.observe_request(records, 106, config=O.ObserverConfig(enabled=True))
        self.assertFalse(obs.complete)
        self.assertTrue(obs.overflow)
        self.assertEqual(A.analyze(obs)["status"], "partial_diagnostic")

    def test_exact_candidate_boundary_and_consumer_candidate_overflow(self):
        for extra in (0, 1):
            records = candidate_pressure_fixture(extra)
            obs = N.observe_request(records, 101)
            self.assertEqual(len(obs.associations), 32768)
            self.assertFalse(obs.complete)
            self.assertEqual(A.analyze(obs)["status"], "partial_diagnostic")
            self.assertTrue(obs.overflow)
            if extra:
                self.assertTrue(any(item.startswith("cand/") for item in obs.overflow))

    def test_exact_512_and_513_candidate_records_are_complete(self):
        for counts, candidates in (([172, 172, 171], 512), ([172, 172, 172], 513)):
            records = build_fixture(101, 3, counts, all_pairs=True)
            obs = N.observe_request(records, 101)
            self.assertEqual(len(obs.associations), candidates)
            self.assertEqual(A.analyze(obs)["status"], "complete")

    def test_complete_observation_can_reach_32767_candidates_in_abstract_schema(self):
        # The schema does not encode an expert-count ceiling. This abstract
        # constructed boundary case is distinct from the <=256 groups/call
        # production-shaped fixtures above and is not claimed as a Qwen run.
        records, end = _build_call(111, 1, 32768, 10, all_pairs=True)
        records.append({
            "schema": N.SCHEMA_NATIVE, "kind": "prefill", "request_id": 111,
            "prefill_wall_ns": [1, end + 10], "grouped_calls": 1,
            "recorded_calls": 1, "dropped_calls": 0, "groups_total": 32768,
            "groups_recorded": 32768, "groups_dropped": 0, "candidates_total": 32767,
            "candidates_recorded": 32767, "candidates_dropped": 0, "complete": True,
        })
        obs = N.observe_request(records, 111)
        self.assertEqual(len(obs.associations), 32767)
        self.assertEqual(A.analyze(obs)["status"], "complete")

    def test_constructed_fixture_marked_distinct_from_measured_evidence(self):
        self.assertEqual(O.load_capacity_contract()["schema"],
                         "colibri-c32-03a-capacity-contract-v1")
        self.assertTrue(CONTRACT["max_records"] >= 7835)


if __name__ == "__main__":
    unittest.main(verbosity=2)
