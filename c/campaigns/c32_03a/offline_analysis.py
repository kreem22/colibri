#!/usr/bin/env python3
"""C32-03A offline candidate-cost association and accounting utilities.

Strictly offline.  Reads the structural source-path inventory, the
structural description and the observed record fixture, builds the
observation through the opt-in observer, and derives:

* the relative cost distribution of canonical expert groups,
* the share of whole-prefill elapsed time attributable to
  candidate-associated groups (union over candidates; overlapping
  candidate membership is never double counted),
* the cost distribution of selected versus unselected structural
  candidates,
* conservative opportunity bounds under the existing one-attempt-per-call
  policy.

Every derived quantity is classified with the evidence ontology states
``measured``, ``bounded``, ``hypothetical`` and ``unknown``.  A
hypothetical quantity never acquires measured or bounded authority, and
no unselected candidate is executed or assumed admissible.
"""
from __future__ import annotations

import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import observer as O

SCHEMA_ANALYSIS = "colibri-c32-03a-analysis-v1"
ANALYTICS_VERSION = "c32-03a-r1.1"

# Accepted baseline and authorized branch (entry protocol).
BASELINE = "7815dbabac38378e6d79dada428891affa44c6a1"
BRANCH = "exp/c31-01-cooperative-prefill"

PACKAGE_DIR = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(PACKAGE_DIR, "..", "..", ".."))

STRUCTURAL_PATHS_PATH = O.STRUCTURAL_PATHS_PATH
FIXTURE_DIR = os.path.join(PACKAGE_DIR, "fixtures")
DEFAULT_STRUCTURAL = os.path.join(FIXTURE_DIR, "structural.json")
DEFAULT_OBSERVED = os.path.join(FIXTURE_DIR, "observed.json")


def group_cost_distribution(observation):
    """Relative cost distribution of canonical expert groups.

    For each request, each observed group's share is its wall divided by
    the sum of the walls of the observed groups in that request.
    """
    by_request = {}
    for group in observation.groups:
        by_request.setdefault(group.request_id, []).append(group)
    rows = []
    for rid in sorted(by_request):
        groups = by_request[rid]
        total = sum(g.wall_ns for g in groups)
        for group in groups:
            rows.append({
                "request_id": rid,
                "call_id": group.call_id,
                "expert": group.expert,
                "position": group.position,
                "width": group.width,
                "wall_ns": group.wall_ns,
                "share": (group.wall_ns / total) if total > 0 else O.CLASS_UNKNOWN,
                "class": O.CLASS_MEASURED,
            })
    return rows


def interval_union_ns(intervals):
    """Elapsed-time union length of (start, end) intervals."""
    total = 0
    cur_s = cur_e = None
    for start, end in sorted(intervals):
        if cur_e is None or start > cur_e:
            if cur_e is not None:
                total += cur_e - cur_s
            cur_s, cur_e = start, end
        elif end > cur_e:
            cur_e = end
    if cur_e is not None:
        total += cur_e - cur_s
    return total


def candidate_associated_coverage(observation):
    """Share of whole-prefill elapsed time attributable to candidate-associated groups.

    The candidate-associated group set is the union of the member experts of
    all structural candidates.  Each group is counted at most once, so
    overlapping candidate membership is not double counted.
    """
    member_keys = set()
    for assoc in observation.associations:
        for expert in assoc.member_ids:
            member_keys.add((assoc.request_id, assoc.call_id, expert))
    groups_by_request = {}
    for group in observation.groups:
        groups_by_request.setdefault(group.request_id, []).append(group)
    rows = {}
    for rid in sorted(observation.prefill_walls):
        prefill_start, prefill_end = observation.prefill_walls[rid]
        prefill_wall = prefill_end - prefill_start
        members = [g for g in groups_by_request.get(rid, [])
                   if (g.request_id, g.call_id, g.expert) in member_keys]
        # Summed work duration is reported separately from elapsed union
        # coverage; only the clipped union is a share of elapsed time.
        work_sum = sum(g.wall_ns for g in members)
        elapsed = interval_union_ns(
            [(max(g.start_ns, prefill_start), min(g.end_ns, prefill_end))
             for g in members if g.end_ns > prefill_start and g.start_ns < prefill_end])
        share = (elapsed / prefill_wall) if prefill_wall > 0 else O.CLASS_UNKNOWN
        if share != O.CLASS_UNKNOWN and share > 1.0:
            raise O.ObservationError("elapsed coverage exceeds 100%% for request %d" % rid)
        rows[rid] = {
            "prefill_wall_ns": prefill_wall,
            "candidate_associated_wall_ns": elapsed,
            "candidate_associated_work_sum_ns": work_sum,
            "share": share,
            "class": O.CLASS_MEASURED,
        }
    return rows


def _distribution(associations):
    count = len(associations)
    if count == 0:
        return {"count": 0, "total_cost_ns": 0, "mean_cost_ns": None,
                "min_cost_ns": None, "max_cost_ns": None, "class": O.CLASS_UNKNOWN}
    costs = [a.cost_ns for a in associations]
    total = sum(costs)
    return {
        "count": count,
        "total_cost_ns": total,
        "mean_cost_ns": total / count,
        "min_cost_ns": min(costs),
        "max_cost_ns": max(costs),
        "class": O.CLASS_MEASURED,
    }


def candidate_cost_distribution(observation):
    """Cost distribution of selected versus unselected structural candidates."""
    selected = [a for a in observation.associations if a.selected]
    unselected = [a for a in observation.associations if not a.selected]
    # Overlap-safe total: each distinct (request, call, expert) group is
    # counted at most once, even when several candidates overlap on it.
    member_keys = set()
    for assoc in observation.associations:
        for expert in assoc.member_ids:
            member_keys.add((assoc.request_id, assoc.call_id, expert))
    distinct_wall = sum(g.wall_ns for g in observation.groups
                        if (g.request_id, g.call_id, g.expert) in member_keys)
    return {
        "selected": _distribution(selected),
        "unselected": _distribution(unselected),
        "distinct_group_total_wall_ns": distinct_wall,
        "class": O.CLASS_MEASURED,
    }


def opportunity_bounds(observation):
    """Conservative opportunity bounds under the one-attempt-per-call policy.

    Within one grouped call at most one candidate may be the cooperative
    attempt, so the per-call opportunity is the maximum candidate cost
    (overlapping candidate membership is handled by the maximum, never by
    the sum).  Calls are distinct, so per-call maxima are summed.
    """
    per_call = {}
    for call in observation.model.calls:
        costs = [a.cost_ns for a in observation.associations
                 if a.request_id == call.request_id and a.call_id == call.call_id]
        best = max(costs) if costs else 0
        per_call[(call.request_id, call.call_id)] = {
            "request_id": call.request_id,
            "call_id": call.call_id,
            "candidate_count": len(costs),
            "selected_candidate": bool(call.selected),
            "best_candidate_cost_ns": best,
            "class": O.CLASS_MEASURED if costs else O.CLASS_UNKNOWN,
        }
    total = sum(v["best_candidate_cost_ns"] for v in per_call.values())
    # Structural distinct-group bound: never sum overlapping candidates.
    group_keys = set()
    for assoc in observation.associations:
        for expert in assoc.member_ids:
            group_keys.add((assoc.request_id, assoc.call_id, expert))
    distinct_group_count = sum(
        1 for g in observation.groups
        if (g.request_id, g.call_id, g.expert) in group_keys)
    return {
        "per_call": [per_call[key] for key in sorted(per_call)],
        "total_potential_ns": total,
        "distinct_candidate_group_bound": min(distinct_group_count, len(observation.groups)),
        "class": O.CLASS_MEASURED,
    }


def analyze(observation):
    if not observation.complete:
        return {
            "schema": SCHEMA_ANALYSIS,
            "analytics_version": ANALYTICS_VERSION,
            "assignment": "C32-03A", "revision": "R1",
            "offline": True,
            "status": "partial_diagnostic",
            "complete_economic_results": False,
            "incomplete_reasons": list(observation.incomplete_reasons),
            "overflow": list(observation.overflow),
            "baseline": BASELINE,
            "branch": BRANCH,
            "retained_group_count": len(observation.groups),
            "retained_association_count": len(observation.associations),
            "class": O.CLASS_UNKNOWN,
        }
    result = {
        "schema": SCHEMA_ANALYSIS,
        "analytics_version": ANALYTICS_VERSION,
        "assignment": "C32-03A", "revision": "R1",
        "offline": True,
        "status": "complete",
        "complete_economic_results": True,
        "baseline": BASELINE,
        "branch": BRANCH,
        "groups": group_cost_distribution(observation),
        "candidate_associated_coverage": candidate_associated_coverage(observation),
        "candidate_cost_distribution": candidate_cost_distribution(observation),
        "opportunity_bounds": opportunity_bounds(observation),
    }
    return result


def canonical_json(obj):
    return json.dumps(obj, indent=2, sort_keys=True, ensure_ascii=False) + "\n"


def run(repo=REPO, structural=None, observed=None, out=None, log=None):
    struct_path = structural or DEFAULT_STRUCTURAL
    obs_path = observed or DEFAULT_OBSERVED
    O.validate_structural_paths(repo)
    spec = O.load_json(struct_path)
    model = O.build_structural_model(spec)
    observed_data = O.load_observed(obs_path)
    config = O.ObserverConfig(enabled=True)
    observation = O.Observer(config=config).observe(struct_path, obs_path)
    result = analyze(observation)
    text = canonical_json(result)
    if out is None:
        sys.stdout.write(text)
    else:
        with open(out, "w", encoding="utf-8") as handle:
            handle.write(text)
    if log is not None:
        with open(log, "a", encoding="utf-8") as handle:
            handle.write("status: %s\n" % result["status"])
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description="C32-03A offline candidate-cost association")
    parser.add_argument("--repo", default=REPO)
    parser.add_argument("--structural", default=DEFAULT_STRUCTURAL)
    parser.add_argument("--observed", default=DEFAULT_OBSERVED)
    parser.add_argument("--out", default=None)
    parser.add_argument("--log", default=None)
    args = parser.parse_args(argv)
    run(repo=args.repo, structural=args.structural, observed=args.observed,
        out=args.out, log=args.log)
    return 0


if __name__ == "__main__":
    sys.exit(main())
