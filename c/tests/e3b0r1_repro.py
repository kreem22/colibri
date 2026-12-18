#!/usr/bin/env python3
"""E3B0R1 residual reproduction harness.

Usage: e3b0r1_repro.py [--module-dir DIR] [--json OUT]

Exercises the six E3B0R1 residual findings against a given implementation of
`e3b0_campaign` (defaults to this checkout). It reports observed behaviour,
not assertions about source structure, and never launches a model.
"""
from __future__ import annotations
import argparse, importlib.util, json, sys, tempfile
from pathlib import Path


def load_module(module_dir: Path):
    path = module_dir / "e3b0_campaign.py"
    spec = importlib.util.spec_from_file_location("e3b0_campaign_under_test", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def reproduce(camp) -> dict:
    findings = {}

    # A. executable identity not bound to the authorized executable hash.
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        exe = d / "qwen36"; exe.write_text("synthetic-different-binary"); exe.chmod(0o755)
        model = d / "m.gguf"; model.write_text("m")
        tok = d / "t.json"; tok.write_text("t")
        # Use hashes that match the historical model/tokenizer strings by patching
        # the module's expectations only if it exposes them; otherwise force the
        # model/tokenizer hashes to match by monkeypatching sha256_file.
        real_sha = camp.sha256_file
        model_bytes = b"m"; tok_bytes = b"t"
        import hashlib
        camp.sha256_file = lambda p: (hashlib.sha256(model_bytes).hexdigest()
                                      if str(p).endswith("m.gguf") else
                                      hashlib.sha256(tok_bytes).hexdigest()
                                      if str(p).endswith("t.json") else real_sha(p))
        try:
            import hashlib
            mh = hashlib.sha256(model_bytes).hexdigest()
            th = hashlib.sha256(tok_bytes).hexdigest()
            try:
                res = camp.isolated_identity_binding(exe, model, tok, expected_model=mh, expected_tokenizer=th)
            except TypeError:
                res = camp.isolated_identity_binding(exe, model, tok)
            findings["A_executable_hash_not_bound"] = {
                "observation": res,
                "residual_present": res.get("ok") is True,
            }
        finally:
            camp.sha256_file = real_sha

    # B. contradictory caller-provided arm classification.
    try:
        env = camp.sanitized_env({"id": "cpu-off", "compute": "METAL_REQUESTED", "observer": "ON"})
        findings["B_contradictory_arm_accepted"] = {
            "accepted": True,
            "effective_metal_flag": env.get("COLI_METAL_IQ2_XXS"),
            "effective_observer_flag": env.get("C30E_CCTV"),
            "residual_present": True,
        }
    except Exception as exc:
        findings["B_contradictory_arm_accepted"] = {"accepted": False, "error": str(exc), "residual_present": False}

    # C. unapproved positive threshold value accepted.
    try:
        import importlib
        ready = None
        ready_path = Path(camp.__file__).resolve().parents[0] / "e3a_runtime_readiness.py"
        spec = importlib.util.spec_from_file_location("ready_under_test", ready_path)
        ready = importlib.util.module_from_spec(spec); spec.loader.exec_module(ready)
        facts = ready.good_facts()
        facts["thresholds"] = {**ready.THRESHOLDS, "load_overhead_ratio_proposed": 99}
        verdict = ready.evaluate(facts)
        findings["C_unapproved_threshold_accepted"] = {
            "readiness_eligible": verdict.get("readiness_eligible"),
            "failed_checks": verdict.get("failed_checks"),
            "residual_present": verdict.get("readiness_eligible") is True,
        }
    except Exception as exc:
        findings["C_unapproved_threshold_accepted"] = {"error": str(exc), "residual_present": None}

    # D. public constant accepted as authorization; alternative ledger path accepted.
    d_results = {}
    try:
        with tempfile.TemporaryDirectory() as td:
            ledger = Path(td) / "ledger.json"
            camp.reserve_attempt(ledger, arm="cpu-off", campaign_id="c",
                                 authority_token=getattr(camp, "AUTHORITY_TOKEN", "E3B0_INDEPENDENT_EXACT_LAUNCH_AUTHORITY"))
            d_results["public_constant_accepted"] = True
            try:
                camp.reserve_attempt(Path(td) / "other-ledger.json", arm="cpu-on", campaign_id="c",
                                     authority_token=getattr(camp, "AUTHORITY_TOKEN", "E3B0_INDEPENDENT_EXACT_LAUNCH_AUTHORITY"))
                d_results["alternate_ledger_path_accepted"] = True
            except Exception:
                d_results["alternate_ledger_path_accepted"] = False
    except Exception as exc:
        d_results["public_constant_accepted"] = False
        d_results["error"] = str(exc)
    findings["D_public_authority_and_alternate_ledger"] = dict(d_results, residual_present=bool(d_results.get("public_constant_accepted")))

    # E. nested private fields inside an allowed top-level field.
    try:
        res = camp.prepare_publication({"arm": "cpu-on", "observer": "ON",
                                        "protocol_result": {"prompt": "PRIVATE_SENTINEL",
                                                            "absolute_path": "/private/model"}})
        findings["E_nested_private_fields_permitted"] = {
            "publication": res, "residual_present": res.get("allowed") is True,
        }
    except Exception as exc:
        findings["E_nested_private_fields_permitted"] = {"error": str(exc), "residual_present": False}

    # F. missing concurrent competition status accepted.
    try:
        thresholds = {"launch_free_memory_percent_min": 40, "launch_swap_mib_max": 2600,
                      "disk_free_gib_min": 2, "runtime_free_memory_percent_stop": 20,
                      "runtime_swap_mib_stop": 2900}
        facts = {"readings_valid": True, "memory_free_percent": 55, "swap_used_mib": 1000,
                 "disk_free_gib": 20}
        res = camp.monitor_decision(facts, thresholds)
        findings["F_missing_competition_status_accepted"] = {
            "decision": res, "residual_present": res.get("ok") is True,
        }
    except Exception as exc:
        findings["F_missing_competition_status_accepted"] = {"error": str(exc), "residual_present": False}

    return {"schema": "c30e.e3b0r1.residual-reproduction/1", "findings": findings,
            "residuals_present": sum(1 for f in findings.values() if f.get("residual_present")),
            "actual_colibri_model_launches": 0}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--module-dir", type=Path, default=Path(__file__).resolve().parent)
    ap.add_argument("--json", type=Path)
    args = ap.parse_args()
    result = reproduce(load_module(args.module_dir.resolve()))
    text = json.dumps(result, indent=2, sort_keys=True)
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(text + "\n")
    print(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
