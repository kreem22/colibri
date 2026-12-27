#!/usr/bin/env python3
"""Harmless process fixtures for the isolated C32-01B runner qualification."""
import json
import os
from pathlib import Path
import signal
import sys
import time


def c31_summary():
    reasons = {name: 0 for name in
               "phase moe_profiler exec_profile iq2_verbose c30e_capture metal i8_path tier quant_family exact_mode kernel_contract groups prefix_width nested_openmp worker_budget cache_lock not_resident load_queued slot_busy weight_representation scratch_bound scratch_oom helper_create slot_alloc load_in_flight unsupported_runtime_envelope".split()}
    return {
        "kind": "c31_summary", "attempts": 12, "completed_pairs": 12,
        "cooperative_groups": 24, "refused": 0, "postdispatch_failures": 0,
        "canonical_after_pair_groups": 0, "completed_acquisition_pairs": 12,
        "adjacent_coverage": {
            "grouped_calls": 12, "prefill_calls": 12, "unsupported_calls": 0,
            "without_candidates": 0, "with_candidates": 12, "selected_prefix": 0,
            "selected_later": 12, "completed_prefix": 0, "completed_later": 12,
        },
        "pair_selection": {"selected_samples": 12, "structural_candidates": 12,
                           "selected_prefix": 0, "selected_later": 12},
        "refusal_reasons": reasons,
        "phase": {"prefill": 12, "other": 0},
        "requested_team_sizes": [3, 3], "requested_aggregate": 6,
        "preparation": {"ehit_marks": 24, "hits": 0, "misses": 24, "loads": 24,
                        "refusals": 0, "rollbacks": 0, "owned_releases": 24,
                        "elapsed_ms": 1.0, "timed_attempts": 12},
        "nonempty_groups": {"total": 36, "samples": 12, "min": 3, "max": 3},
        "prefix_widths": {"total": 0, "samples": 0, "min": 0, "max": 0},
    }


def c32_records(arm):
    cooperative = arm.startswith("B")
    cache_mismatch = os.environ.get("C32_FIXTURE_CACHE_MISMATCH") == "1"
    for rid in range(1, 13):
        base = rid * 1_000_000
        outcome = "completed" if cooperative else "canonical"
        spans = {
            "selection": [base + 1, base + 2],
            "pair_wall": [base + 10, base + (90 if cooperative else 110)],
            "admission": [base + 20, base + 21],
            "acquisition": [base + 22, base + 23],
            "scratch_allocation": [base + 24, base + 25],
            "worker_configuration": [base + 26, base + 27],
            "helper_worker_configuration": [base + 28, base + 29],
            "helper_creation": [base + 30, base + 31],
            "caller_body": [base + 32, base + 50],
            "helper_body": [base + 33, base + 55],
            "completion_join": [base + 56, base + 57],
            "worker_restore": [base + 58, base + 59],
            "ordered_accumulation": [base + 60, base + 70],
            "scratch_release": [base + 71, base + 72],
            "ownership_release": [base + 73, base + 74],
            "canonical_continuation": [base + (91 if cooperative else 111),
                                       base + (130 if cooperative else 150)],
            "grouped_call_wall": [base, base + (900 if cooperative else 1000)],
            "canonical_owner_release": [[base + 80, base + 81],
                                        [base + 82, base + 83]],
        }
        # Current observation schema (2): joint pre-pair snapshot distinct from
        # actual acquisition-time access observation and transitions.
        cache = [False, False]
        pre_slot = [-1, -1]
        hit = [False, False]
        miss = [True, True]
        load = [True, True]
        final_slot = [0, 1]
        if cache_mismatch and cooperative and rid == 2:
            cache[0] = True
            pre_slot[0] = 0
            hit[0] = True
            miss[0] = False
            load[0] = False
        print(json.dumps({
            "kind": "c32_econ_call", "request_id": rid, "call_id": 1,
            "parent_request_id": rid, "pair_parent_call_id": 1, "layer": 2,
            "forward_width": 8, "d_dim": 16, "i_dim": 32, "routed_rows": 8,
            "nonempty_groups": 3, "candidate_count": 1, "selected_experts": [4, 9],
            "selected_widths": [2, 3], "pair_rows": 5, "selected_position": 1,
            "preceding_groups": 1, "following_groups": 1,
            "selection_observer_only": not cooperative,
            "observer_schema": 2,
            "cache_observed": [True, True], "cache_pre_resident": cache,
            "cache_pre_slot": pre_slot,
            "cache_joint_observed": True,
            "cache_pre_pair_resident": all(cache),
            "cache_access_observed": [True, True],
            "cache_hit": hit,
            "cache_miss": miss, "cache_load": load,
            "cache_slot": final_slot, "outcome": outcome, "incomplete": False,
            "timing_ns": spans,
        }), flush=True)
        print(json.dumps({
            "kind": "c32_econ_prefill", "request_id": rid,
            "prefill_wall_ns": [base, base + 10_000], "grouped_calls": 1,
            "recorded_calls": 1, "dropped_calls": 0, "routed_rows": 8,
            "complete": True,
        }), flush=True)


def gateway():
    lifecycle = Path(os.environ["C31_BENCH_LIFECYCLE"])
    lifecycle.write_text(json.dumps({"event": "started", "pid": os.getpid(),
                                     "returncode": None, "time": time.time()}) + "\n")
    arm = os.environ.get("C32_FIXTURE_ARM", "A0")
    if arm.startswith("B"):
        print(json.dumps(c31_summary()), flush=True)
    if os.environ.get("COLI_C32_ECON_OBS") == "1":
        c32_records(arm)
    print("READY", flush=True)

    def stop(_signal, _frame):
        with lifecycle.open("a") as f:
            f.write(json.dumps({"event": "closed", "pid": os.getpid(),
                                "returncode": 0, "time": time.time()}) + "\n")
        raise SystemExit(0)

    signal.signal(signal.SIGTERM, stop)
    while True:
        time.sleep(0.1)


def client():
    if os.environ.get("C32_FIXTURE_FAIL") == "1":
        return 7
    raw = Path(sys.argv[sys.argv.index("--out-dir") + 1])
    raw.mkdir(parents=True, exist_ok=True)
    ids = ["req-01-pattern", "req-02-pattern", "req-03-pattern",
           "req-04-natural", "req-05-natural"]
    entries = []
    for index, artifact_id in enumerate(ids):
        entry = {
            "artifact_id": artifact_id, "kind": artifact_id.split("-")[-1],
            "prompt_sha256": "a" * 64, "content_sha256": "b" * 64,
            "finish_reason": "stop", "usage": {"prompt_tokens": 10,
                                                "completion_tokens": 1},
            "timings": {"prefill_s": 0.1 + index / 100,
                        "prefill_moe_s": 0.05 + index / 200,
                        "engine_ttft_s": 0.2, "prompt_tokens": 10,
                        "reused_prompt_tokens": 0},
            "derived": {"prefix_reuse_source": "none",
                        "decode_ms_per_token": 1.0,
                        "decode_tokens_per_sec": 100.0},
            "client_wall_s": 0.3,
        }
        entries.append(entry)
        (raw / (artifact_id + ".json")).write_text(json.dumps(entry))
    (raw / "manifest.json").write_text(json.dumps({
        "workload_sha256": "fixture", "model": "qwen3.6-colibri",
        "order": "pattern,natural", "entries": entries,
    }))
    return 0


if __name__ == "__main__":
    raise SystemExit(gateway() if sys.argv[1] == "gateway" else client())
