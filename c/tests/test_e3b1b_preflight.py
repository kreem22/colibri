#!/usr/bin/env python3
"""E3B1B focused regression controls for the read-only preparation tool."""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b1b_preflight as prep


def main() -> int:
    checks = {}

    plan = prep.four_arm_plan()
    checks["four_arm_settings_unchanged"] = plan["all_invariants_hold"]
    checks["arms"] = {a["arm_id"]: (a["compute"], a["observer"]) for a in plan["arms"]}

    entry = prep.production_entry_qualification()
    checks["all_standin_authority_cases_refuse"] = entry["all_standin_cases_pass"]
    checks["gate_never_launches"] = entry["gate_always_refuses_launch"]
    checks["no_production_process_path"] = entry["no_production_process_creation_path"]
    checks["authority_not_granted"] = entry["production_launch_authority"] == "NOT_GRANTED"

    fresh = prep.fresh_extraction_readiness()
    checks["cpu_on_blocked"] = not fresh["cpu_on_supported"]
    checks["metal_on_fresh_blocked"] = not fresh["metal_on_fresh_supported"]
    checks["stop_before_launch"] = fresh["stop_before_launch"]
    checks["cpu_gpu_chain_citation"] = fresh["precise_citations"]["adapter_exact_gpu_chains"] == [852]
    checks["reader_event_count_citation"] = fresh["precise_citations"]["reader_event_count_macro"] == [14]

    resource = prep.resource_assessment()
    checks["resource_read_only"] = resource["read_only"] and resource["no_process_terminated"]

    ok = all(v for k, v in checks.items() if k not in ("arms",))
    print(json.dumps({"controls": checks, "passed": ok,
                      "actual_colibri_model_launches": 0}, indent=2))
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
