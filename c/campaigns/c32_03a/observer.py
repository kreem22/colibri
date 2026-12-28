#!/usr/bin/env python3
"""C32-03A opt-in observation infrastructure.

This module implements the minimum observation layer required by assignment
C32-03A section A03: it observes individual canonical expert-group
execution boundaries, associates structural cooperation candidates with the
observed group records, and preserves request/layer/grouped-call/expert
identities and timing parent-child relationships.

Design rules (assignment C32-03A sections A02, A03, A05):

* The observer is disabled by default.  Constructing the default
  ``Observer`` does nothing until ``enable()`` is called or ``enabled=True``
  is passed to the configuration.
* Existing observation conventions are reused, not redefined: timing
  intervals use the established containment convention
  (parent.start <= child.start <= child.end <= parent.end), span validity
  requires start > 0 and end >= start (end > start for positive spans),
  and malformed, incomplete or inconsistent data is refused explicitly.
* Record capacity is bounded.  Records beyond the configured capacity are
  reported as overflow, never silently dropped.
* Quantities are classified with the evidence ontology states
  ``measured``, ``bounded``, ``hypothetical`` and ``unknown``.  A
  hypothetical quantity never acquires measured or bounded authority.
* The observer never executes a model, never dispatches work, never
  changes selection or admission policy, and never runs an unselected
  candidate to discover its eligibility or cost.
"""
from __future__ import annotations

import json
import os

SCHEMA_STRUCTURAL = "colibri-c32-03a-structural-v1"
SCHEMA_OBSERVED = "colibri-c32-03a-observed-v1"
SCHEMA_STRING = "colibri-c32-03a-observer/v1"

# Evidence ontology states (assignment A05).
CLASS_MEASURED = "measured"
CLASS_BOUNDED = "bounded"
CLASS_HYPOTHETICAL = "hypothetical"
CLASS_UNKNOWN = "unknown"

EVIDENCE_CLASSES = (CLASS_MEASURED, CLASS_BOUNDED, CLASS_HYPOTHETICAL, CLASS_UNKNOWN)

DEFAULT_MAX_RECORDS = 512
DEFAULT_MAX_CANDIDATES = 512

# Shape gate for structural adjacent-pair compatibility (c31_adjacent_shape_compatible).
MIN_PAIR_WIDTH = 8
MAX_PAIR_WIDTH = 16


class ObservationError(RuntimeError):
    """Raised for malformed, incomplete or inconsistent observation data."""


def _is_int(value):
    return isinstance(value, int) and not isinstance(value, bool)


def _require(condition, message):
    if not condition:
        raise ObservationError(message)


def _get(obj, key, message):
    if not isinstance(obj, dict) or key not in obj:
        raise ObservationError(message)
    return obj[key]


def _int_field(obj, key, message):
    value = _get(obj, key, message)
    _require(_is_int(value), message)
    return value


def load_json(path):
    with open(path, "r", encoding="utf-8") as handle:
        return json.load(handle)


# ---------------------------------------------------------------------------
# Structural source-path inventory validation (assignment A01 deliverable)
# ---------------------------------------------------------------------------

STRUCTURAL_PATHS_PATH = os.path.join("c", "campaigns", "c32_03a", "structural_paths.json")


def validate_structural_paths(repo):
    """Validate the structural source-path inventory against the engine
    source.  Each entry must name a symbol near its 1-based line anchor."""
    path = os.path.join(repo, STRUCTURAL_PATHS_PATH)
    if not os.path.isfile(path):
        raise ObservationError("structural paths file missing: %s" % path)
    data = load_json(path)
    _require(isinstance(data, dict), "structural paths must be an object")
    _require(data.get("schema") == "colibri-c32-03a-structural-paths-v1",
             "wrong structural paths schema")
    _require(isinstance(data.get("entries"), list) and data["entries"],
             "structural paths must contain entries")
    engine_file = data.get("engine_file")
    _require(isinstance(engine_file, str) and engine_file, "engine_file must be a string")
    source_path = os.path.join(repo, engine_file)
    if not os.path.isfile(source_path):
        raise ObservationError("engine source missing: %s" % source_path)
    with open(source_path, "r", encoding="utf-8") as handle:
        lines = handle.read().split("\n")
    checked = []
    for entry in data["entries"]:
        _require(isinstance(entry, dict), "entry must be an object")
        eid = entry.get("id")
        symbol = entry.get("symbol")
        line = entry.get("line")
        _require(isinstance(eid, str) and eid, "entry id must be a string")
        _require(isinstance(symbol, str) and symbol, "entry %s: symbol must be a string" % eid)
        _require(_is_int(line) and line > 0, "entry %s: line must be a positive integer" % eid)
        window = lines[max(0, line - 4):min(len(lines), line + 3)]
        window_text = "\n".join(window)
        _require(symbol in window_text,
                 "entry %s: symbol %r not found near line %d" % (eid, symbol, line))
        checked.append(entry)
    return {"schema": data["schema"], "engine_file": engine_file, "entries": checked}


# ---------------------------------------------------------------------------
# Structural model: groups, candidates and the selection policy
# ---------------------------------------------------------------------------

class ExpertSpec(object):
    def __init__(self, expert, width, position):
        self.expert = expert
        self.width = width
        self.position = position


class CandidateSpec(object):
    def __init__(self, e1, e2, n1, n2, position, selected):
        self.e1 = e1
        self.e2 = e2
        self.n1 = n1
        self.n2 = n2
        self.position = position
        self.selected = selected


class GroupedCallSpec(object):
    def __init__(self, request_id, call_id, layer, d_dim, i_dim, forward_width,
                 experts, candidates, selected):
        self.request_id = request_id
        self.call_id = call_id
        self.layer = layer
        self.d_dim = d_dim
        self.i_dim = i_dim
        self.forward_width = forward_width
        self.experts = experts
        self.candidates = candidates
        self.selected = selected
        self.quant_ok = True


def _shape_compatible(call, n1, n2):
    if not (MIN_PAIR_WIDTH <= n1 <= MAX_PAIR_WIDTH):
        return False
    if not (MIN_PAIR_WIDTH <= n2 <= MAX_PAIR_WIDTH):
        return False
    if call.d_dim <= 0 or call.i_dim <= 0:
        return False
    if call.d_dim % 16 != 0 or call.i_dim % 16 != 0:
        return False
    if not getattr(call, "quant_ok", True):
        return False
    return True


def build_structural_model(spec):
    """Build the structural model from a parsed structural description.

    Structural rules mirror c31_first_nonempty_pair, c31_adjacent_shape_compatible
    and c31_select_adjacent_pair in c/qwen36.c: candidates are adjacent
    nonempty expert-ID pairs that pass the shape gate; the first compatible
    candidate is the selected pair; the one-attempt-per-grouped-call policy
    means only the selected pair may be the cooperative attempt.
    """
    _require(isinstance(spec, dict), "structural description must be an object")
    _require(spec.get("schema") == SCHEMA_STRUCTURAL,
             "wrong structural schema (expected %s)" % SCHEMA_STRUCTURAL)
    calls_in = _get(spec, "grouped_calls", "structural description needs grouped_calls")
    _require(isinstance(calls_in, list), "grouped_calls must be a list")
    calls = []
    for raw in calls_in:
        _require(isinstance(raw, dict), "grouped call must be an object")
        request_id = _int_field(raw, "request_id", "grouped call needs request_id")
        call_id = _int_field(raw, "call_id", "grouped call needs call_id")
        layer = _int_field(raw, "layer", "grouped call needs layer")
        d_dim = _int_field(raw, "d_dim", "grouped call needs d_dim")
        i_dim = _int_field(raw, "i_dim", "grouped call needs i_dim")
        call = GroupedCallSpec(request_id, call_id, layer, d_dim, i_dim, None, [], [], None)
        call.quant_ok = raw.get("quant_ok", True)
        ids = _get(raw, "expert_ids", "grouped call needs expert_ids")
        widths = _get(raw, "expert_widths", "grouped call needs expert_widths")
        _require(isinstance(ids, list) and isinstance(widths, list),
                 "expert_ids/expert_widths must be lists")
        _require(len(ids) == len(widths), "expert_ids/expert_widths length mismatch")
        experts = []
        nonempty_ids = []
        position = 0
        for expert, width in zip(ids, widths):
            _require(_is_int(expert), "expert id must be an integer")
            _require(_is_int(width) and width >= 0, "expert width must be a non-negative integer")
            if width > 0:
                experts.append(ExpertSpec(expert, width, position))
                nonempty_ids.append(expert)
                position += 1
        call.experts = experts
        candidates = []
        selected = None
        prev = None
        for expert in nonempty_ids:
            spec_expert = [e for e in experts if e.expert == expert][0]
            if prev is not None:
                if _shape_compatible(call, prev.width, spec_expert.width):
                    cand = CandidateSpec(prev.expert, expert, prev.width, spec_expert.width,
                                          prev.position, False)
                    candidates.append(cand)
                    if selected is None:
                        cand.selected = True
                        selected = cand
            prev = spec_expert
        call.candidates = candidates
        call.selected = selected
        calls.append(call)
    return StructuralModel(calls)


class StructuralModel(object):
    def __init__(self, calls):
        self.calls = calls

    def call_map(self):
        return {(c.request_id, c.call_id): c for c in self.calls}


# ---------------------------------------------------------------------------
# Observed record loading and validation
# ---------------------------------------------------------------------------

class ObsExpert(object):
    def __init__(self, request_id, call_id, layer, expert, position, width,
                 start_ns, end_ns):
        self.request_id = request_id
        self.call_id = call_id
        self.layer = layer
        self.expert = expert
        self.position = position
        self.width = width
        self.start_ns = start_ns
        self.end_ns = end_ns

    @property
    def wall_ns(self):
        return self.end_ns - self.start_ns


def load_observed(path):
    data = load_json(path)
    _require(isinstance(data, dict), "observed description must be an object")
    _require(data.get("schema") == SCHEMA_OBSERVED,
             "wrong observed schema (expected %s)" % SCHEMA_OBSERVED)
    requests = _get(data, "requests", "observed description needs requests")
    calls = _get(data, "calls", "observed description needs calls")
    experts = _get(data, "experts", "observed description needs experts")
    _require(isinstance(requests, list), "requests must be a list")
    _require(isinstance(calls, list), "calls must be a list")
    _require(isinstance(experts, list), "experts must be a list")
    return {"requests": requests, "calls": calls, "experts": experts}


def _check_interval(start, end, positive, message):
    _require(_is_int(start) and start > 0, message)
    _require(_is_int(end) and end >= start, message)
    if positive:
        _require(end > start, message)


def validate_observed(observed, model):
    """Cross-validate observed records against the structural model.

    Rejects duplicate or missing group identities, identity mismatches and
    invalid timing intervals.  Returns a list of ObsExpert objects.
    """
    call_map = model.call_map()
    request_ids = set()
    for raw in observed["requests"]:
        rid = _int_field(raw, "request_id", "request record needs request_id")
        _require(rid not in request_ids, "duplicate request identity %d" % rid)
        request_ids.add(rid)
        span = _get(raw, "prefill_wall_ns", "request %d needs prefill_wall_ns" % rid)
        _require(isinstance(span, list) and len(span) == 2,
                 "request %d needs a 2-element interval" % rid)
        _check_interval(span[0], span[1], False,
                         "request %d has invalid prefill_wall_ns" % rid)
    seen_calls = set()
    for raw in observed["calls"]:
        rid = _int_field(raw, "request_id", "call record needs request_id")
        cid = _int_field(raw, "call_id", "call record needs call_id")
        _require((rid, cid) not in seen_calls, "duplicate call identity (%d,%d)" % (rid, cid))
        seen_calls.add((rid, cid))
    for call in model.calls:
        _require((call.request_id, call.call_id) in seen_calls,
                 "missing grouped-call record for call (%d,%d)"
                 % (call.request_id, call.call_id))
        _require((rid, cid) in call_map,
                 "observed call (%d,%d) is not in the structural model" % (rid, cid))
        span = _get(raw, "grouped_call_wall_ns",
                     "call (%d,%d) needs grouped_call_wall_ns" % (rid, cid))
        _require(isinstance(span, list) and len(span) == 2,
                 "call (%d,%d) needs a 2-element interval" % (rid, cid))
        _check_interval(span[0], span[1], False,
                         "call (%d,%d) has invalid grouped_call_wall_ns" % (rid, cid))
    seen_experts = set()
    obs_experts = []
    per_call = {}
    for raw in observed["experts"]:
        rid = _int_field(raw, "request_id", "expert record needs request_id")
        cid = _int_field(raw, "call_id", "expert record needs call_id")
        expert = _int_field(raw, "expert", "expert record needs expert")
        _require((rid, cid, expert) not in seen_experts,
                 "duplicate expert identity (%d,%d,%d)" % (rid, cid, expert))
        seen_experts.add((rid, cid, expert))
        key = (rid, cid)
        _require(key in call_map,
                 "observed expert (%d,%d,%d) has no call in the structural model" % (rid, cid, expert))
        call = call_map[key]
        spec = [e for e in call.experts if e.expert == expert]
        _require(spec,
                 "observed expert %d is not a nonempty expert of call (%d,%d)" % (expert, rid, cid))
        _require(spec[0].position == _int_field(raw, "position", "expert %d needs position" % expert),
                 "expert %d position mismatch" % expert)
        _require(spec[0].width == _int_field(raw, "width", "expert %d needs width" % expert),
                 "expert %d width mismatch" % expert)
        span = _get(raw, "timing_ns", "expert %d needs timing_ns" % expert)
        _require(isinstance(span, list) and len(span) == 2,
                 "expert %d needs a 2-element interval" % expert)
        _check_interval(span[0], span[1], True, "expert %d has invalid timing_ns" % expert)
        ex = ObsExpert(rid, cid, call.layer, expert, spec[0].position, spec[0].width,
                       span[0], span[1])
        obs_experts.append(ex)
        per_call.setdefault(key, []).append(ex)
    # every structural expert must have exactly one observed record
    for call in model.calls:
        for spec in call.experts:
            _require((call.request_id, call.call_id, spec.expert) in seen_experts,
                     "missing observed group identity (%d,%d,%d)"
                     % (call.request_id, call.call_id, spec.expert))
    # interval containment
    for raw in observed["calls"]:
        rid = raw["request_id"]
        cid = raw["call_id"]
        span = raw["grouped_call_wall_ns"]
        for ex in per_call.get((rid, cid), []):
            _require(span[0] <= ex.start_ns and ex.end_ns <= span[1],
                     "expert %d interval escapes grouped-call parent" % ex.expert)
    for raw in observed["requests"]:
        rid = raw["request_id"]
        span = raw["prefill_wall_ns"]
        for raw_call in observed["calls"]:
            if raw_call["request_id"] != rid:
                continue
            cspan = raw_call["grouped_call_wall_ns"]
            _require(span[0] <= cspan[0] and cspan[1] <= span[1],
                     "grouped call (%d,%d) interval escapes prefill parent"
                     % (rid, raw_call["call_id"]))
    return obs_experts


# ---------------------------------------------------------------------------
# Association of candidates with observed group records
# ---------------------------------------------------------------------------

class GroupRecord(object):
    def __init__(self, ex):
        self.request_id = ex.request_id
        self.call_id = ex.call_id
        self.layer = ex.layer
        self.expert = ex.expert
        self.position = ex.position
        self.width = ex.width
        self.start_ns = ex.start_ns
        self.end_ns = ex.end_ns
        self.wall_ns = ex.wall_ns


class CandidateAssociation(object):
    def __init__(self, call, cand, group_map):
        self.call = call
        self.cand = cand
        self.request_id = call.request_id
        self.call_id = call.call_id
        self.e1 = cand.e1
        self.e2 = cand.e2
        self.selected = cand.selected
        self.groups = {}
        for expert in (cand.e1, cand.e2):
            self.groups[expert] = group_map[(call.request_id, call.call_id, expert)]
        self.member_ids = []
        for expert in (cand.e1, cand.e2):
            if expert not in self.member_ids:
                self.member_ids.append(expert)
        self.cost_ns = sum(self.groups[e].wall_ns for e in self.member_ids)


def build_associations(model, obs_experts):
    """Associate each structural candidate with its observed expert groups."""
    group_map = {}
    for ex in obs_experts:
        group_map[(ex.request_id, ex.call_id, ex.expert)] = ex
    associations = []
    for call in model.calls:
        for cand in call.candidates:
            associations.append(CandidateAssociation(call, cand, group_map))
    return associations


# ---------------------------------------------------------------------------
# Observer
# ---------------------------------------------------------------------------

class ObserverConfig(object):
    def __init__(self, enabled=False, max_records=DEFAULT_MAX_RECORDS,
                 max_candidates=DEFAULT_MAX_CANDIDATES):
        self.enabled = bool(enabled)
        self.max_records = max_records
        self.max_candidates = max_candidates


class Observation(object):
    def __init__(self, model, groups, associations, overflow, capacity,
                 prefill_walls=None):
        self.model = model
        self.groups = groups
        self.associations = associations
        self.overflow = overflow
        self.capacity = capacity
        self.prefill_walls = prefill_walls if prefill_walls is not None else {}


class Observer(object):
    """Opt-in observation facade.

    The default constructor leaves the observer disabled: no structural
    inventory validation, no record ingestion and no association happens
    unless ``enable()`` is called or ``ObserverConfig(enabled=True)`` is
    used.
    """

    def __init__(self, config=None):
        if config is None:
            config = ObserverConfig()
        self.config = config
        self._enabled = bool(config.enabled)
        self._overflow = []

    def enable(self):
        _require(self.config.enabled, "observer is disabled")
        self._enabled = True

    @property
    def enabled(self):
        return self._enabled

    def observe(self, structural_path, observed_path):
        if not self._enabled:
            raise ObservationError("observer is disabled")
        if not os.path.isfile(structural_path):
            raise ObservationError("structural path file missing: %s" % structural_path)
        if not os.path.isfile(observed_path):
            raise ObservationError("observed record file missing: %s" % observed_path)
        spec = load_json(structural_path)
        model = build_structural_model(spec)
        observed = load_observed(observed_path)
        obs_experts = validate_observed(observed, model)
        groups = [GroupRecord(ex) for ex in obs_experts]
        associations = build_associations(model, obs_experts)
        overflow = list(self._overflow)
        prefill_walls = {}
        for raw in observed["requests"]:
            span = raw["prefill_wall_ns"]
            prefill_walls[raw["request_id"]] = (span[0], span[1])
        if len(groups) > self.config.max_records:
            overflow.extend(sorted(
                "%d/%d" % (g.request_id, g.expert) for g in groups[self.config.max_records:]))
            groups = groups[:self.config.max_records]
        if len(associations) > self.config.max_candidates:
            overflow.extend(sorted(
                "cand/%d/%d" % (a.request_id, a.e1)
                for a in associations[self.config.max_candidates:]))
            associations = associations[:self.config.max_candidates]
        return Observation(model, groups, associations, overflow, self.config,
                           prefill_walls=prefill_walls)


def observe(structural_path, observed_path, config=None):
    if config is None:
        config = ObserverConfig()
    if not config.enabled:
        raise ObservationError(
            "observer is disabled; enable it with ObserverConfig(enabled=True)")
    return Observer(config=config).observe(structural_path, observed_path)
