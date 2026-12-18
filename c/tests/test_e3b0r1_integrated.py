#!/usr/bin/env python3
"""E3B0R1 integrated synthetic execution controls.

One integrated workflow (`e3b0_campaign.execute_synthetic_arm`) is exercised
with harmless synthetic children only. Focused negative mutations run through
the same workflow and must refuse before any process creation. The real
Colibri engine is never launched.
"""
from __future__ import annotations
import json, os, subprocess, sys, tempfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import e3b0_campaign as camp

REPO = HERE.parents[1]
ENGINE = REPO / "c/qwen36"
MODEL = Path.home() / ".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.gguf"
TOKENIZER = (Path.home() / ".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/"
             "Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri/tokenizer.json")
SLEEP = "/bin/sleep"
PYTHON = sys.executable

RESULTS = {}
HEALTHY = {"readings_valid": True, "memory_free_percent": 70, "swap_used_mib": 1200,
           "disk_free_gib": 20.0, "concurrent_large_model_risk": False}


def check(name, fn):
    try:
        RESULTS[name] = {"passed": True, "detail": fn()}
    except Exception as exc:
        import traceback
        RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}",
                         "traceback": traceback.format_exc()}


class Campaign:
    """Provisions one synthetic campaign (single designated ledger and lock).

    The exact executed invocation is bound at provisioning time.
    """
    def __init__(self, root: Path, campaign_id="camp-e3b0r1", revision=None,
                 command=(SLEEP, "0.2")):
        self.root = root
        self.campaign_id = campaign_id
        self.command = list(command)
        self.key = root / "authority.key"
        self.key.write_bytes(b"e3b0r1-synthetic-authority-key")
        # Synthetic engine stand-in: the integrated workflow binds the identity
        # of the executable it is authorized to exercise. The real engine is
        # never launched by these controls.
        self.engine_stand_in = root / "synthetic-engine"
        self.engine_stand_in.write_text("#!/bin/sh\nexit 0\n")
        self.engine_stand_in.chmod(0o755)
        self.ledger = root / f"{campaign_id}-ledger.json"
        self.lock = root / "campaign.lock"
        self.revision = revision or subprocess.run(["git", "-C", str(REPO), "rev-parse", "HEAD"],
                                                   capture_output=True, text=True, check=True).stdout.strip()
        self.record = camp.provision_campaign(ledger_path=self.ledger, lock_path=self.lock,
                                              campaign_id=campaign_id, key_path=self.key,
                                              implementation_revision=self.revision,
                                              synthetic_child_path=self.command[0],
                                              synthetic_child_command=self.command,
                                              engine_executable_path=self.engine_stand_in)
        self.auth_path = self.ledger.parent / (self.ledger.stem + ".authorization.json")

    def run(self, arm="cpu-off", command=None, **kwargs):
        cmd = list(command) if command is not None else self.command
        params = dict(authorization_path=self.auth_path, key_path=self.key, arm_id=arm,
                      command=cmd, campaign_id=self.campaign_id,
                      implementation_revision=self.revision,
                      engine_executable=self.engine_stand_in,
                      model_gguf=MODEL, tokenizer=TOKENIZER, synthetic_child_path=cmd[0],
                      resource_probe=lambda: dict(HEALTHY), runtime_probe=lambda: dict(HEALTHY),
                      deadline_seconds=5, graceful_seconds=1, forced_cleanup_seconds=2)
        params.update(kwargs)
        return camp.execute_synthetic_arm(**params)


def residual_identity_control():
    """A: executable identity must be bound to the approved hash."""
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        exe = d / "qwen36"; exe.write_text("other-binary"); exe.chmod(0o755)
        model = d / "m.gguf"; model.write_text("m")
        tok = d / "t.json"; tok.write_text("t")
        res = camp.isolated_identity_binding(exe, model, tok,
                                              expected_executable_sha256=camp.APPROVED_EXECUTABLE_SHA256,
                                              expected_model=camp.sha256_file(model),
                                              expected_tokenizer=camp.sha256_file(tok))
        assert res["ok"] is False and "executable" in res["reason"]
    return {"executable_hash_mismatch_refused": True}


def residual_arm_control():
    """B: contradictory caller classification must be refused."""
    try:
        camp.sanitized_env({"id": "cpu-off", "compute": "METAL_REQUESTED", "observer": "ON"})
        raise AssertionError("contradictory arm accepted")
    except ValueError:
        pass
    env = camp.sanitized_env("cpu-off")
    assert env["COLI_METAL_IQ2_XXS"] == "0" and env["Q36_GQ_ZC"] == "1"
    return {"contradictory_arm_refused": True, "canonical_arm_derived": True}


def residual_threshold_control():
    """C: only exact approved threshold values are admissible."""
    assert not camp.valid_thresholds({**camp.APPROVED_THRESHOLDS, "load_overhead_ratio_proposed": 99})
    decision = camp.monitor_decision(dict(HEALTHY), {**camp.APPROVED_THRESHOLDS,
                                                     "load_overhead_ratio_proposed": 99}, phase="launch")
    assert decision["ok"] is False
    return {"unapproved_threshold_refused": True}


def residual_authority_control():
    """D: public constant and alternate ledger paths must not authorize."""
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        camp_obj = Campaign(d)
        for bad_auth in (camp.DEPRECATED_PUBLIC_TOKEN, {}, {"schema": camp.AUTH_SCHEMA}):
            try:
                camp.reserve_attempt(camp_obj.ledger, arm="cpu-off",
                                     campaign_id=camp_obj.campaign_id, authorization=bad_auth)
                raise AssertionError("unauthorized reservation accepted")
            except RuntimeError:
                pass
        try:
            camp.reserve_attempt(d / "alternate-ledger.json", arm="cpu-off",
                                 campaign_id=camp_obj.campaign_id, authorization=camp_obj.record)
            raise AssertionError("alternate ledger accepted")
        except RuntimeError:
            pass
    return {"public_constant_refused": True, "alternate_ledger_refused": True}


def residual_publication_control():
    """E: nested private fields must be refused through the publication path."""
    sentinel = "PRIVATE_SENTINEL"
    for record in (
        {"arm_id": "cpu-on", "observer": "ON",
         "protocol_result": {"prompt": sentinel, "absolute_path": "/private/model"}},
        {"arm_id": "cpu-on", "observer": "ON", "bounded_counts": {"generated_tokens": {"token_ids": [1, 2]}}},
        {"arm_id": "cpu-on", "observer": "ON", "config_allowlist": {"COLI_PROMPT_CACHE": "/private/path"}},
        {"arm_id": "cpu-on", "observer": "ON", "integrity_bindings": ["not-a-digest"]},
    ):
        res = camp.prepare_publication(record)
        assert res["allowed"] is False, record
        assert sentinel not in json.dumps(res)
    off = camp.prepare_publication({"arm_id": "cpu-off", "observer": "OFF", "outcome": "OK",
                                    "bounded_counts": {"admitted_events": 12}})
    assert off["allowed"] is False  # OFF arms may not publish recorder counts
    return {"nested_private_fields_refused": True, "off_arm_recorder_counts_refused": True}


def residual_monitor_control():
    """F: missing competition status must block."""
    facts = {k: v for k, v in HEALTHY.items() if k != "concurrent_large_model_risk"}
    decision = camp.monitor_decision(facts, camp.APPROVED_THRESHOLDS, phase="launch")
    assert decision["ok"] is False
    return {"missing_competition_status_blocks": True}


def integrated_positive_control():
    """One integrated positive synthetic control through the full workflow."""
    with tempfile.TemporaryDirectory() as td:
        camp_obj = Campaign(Path(td))
        result = camp_obj.run(arm="cpu-off")
        assert result["process_created"] is True, result
        assert result["status"] == "COMPLETED", result
        assert result["actual_colibri_model_launches"] == 0
        assert result["publication"]["allowed"] is True
        ledger = json.loads(camp_obj.ledger.read_text())
        assert len(ledger["attempts"]) == 1
        assert ledger["attempts"][0]["status"] == "COMPLETED"
        assert ledger["attempts"][0]["implementation_revision"] == camp_obj.revision
        cleanup = result["cleanup"]
        assert cleanup["ok"] is True and not cleanup["surviving_owned"]
    return {"status": "COMPLETED", "attempt_finalized": True, "publication_allowed": True,
            "cleanup_verified": True, "actual_colibri_model_launches": 0}


def integrated_negative_control():
    """Focused mutations through the same workflow; no process may be created."""
    observed = {}
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        camp_obj = Campaign(d)
        # Tampered authorization signature.
        record = json.loads(camp_obj.auth_path.read_text())
        record["campaign_id"] = "other-campaign"
        camp_obj.auth_path.write_text(json.dumps(record))
        result = camp_obj.run()
        assert result["process_created"] is False and result["status"] == "BLOCKED"
        observed["tampered_authorization"] = result["reason"]
        # Restore and mutate the implementation revision binding.
        camp_obj.auth_path.write_text(json.dumps(camp_obj.record))
        result = camp_obj.run(implementation_revision="b" * 40)
        assert result["process_created"] is False
        observed["revision_mismatch"] = result["reason"]
        # Unauthorized threshold profile (re-signed, but not the approved profile).
        bad = dict(camp_obj.record)
        bad["thresholds_sha256"] = "0" * 64
        bad.pop("signature")
        bad["signature"] = camp._sign_record(bad, camp_obj.key.read_bytes())
        camp_obj.auth_path.write_text(json.dumps(bad))
        result = camp_obj.run()
        assert result["process_created"] is False
        observed["unapproved_thresholds"] = result["reason"]
        camp_obj.auth_path.write_text(json.dumps(camp_obj.record))
        # Missing ledger for an established campaign.
        camp_obj.ledger.unlink()
        result = camp_obj.run()
        assert result["process_created"] is False
        observed["missing_ledger"] = result["reason"]
        # Malformed ledger.
        camp_obj.ledger.write_text("{not json")
        result = camp_obj.run()
        assert result["process_created"] is False
        observed["malformed_ledger"] = result["reason"]
        # Contradictory campaign identity in the ledger.
        camp_obj.ledger.write_text(json.dumps({"schema": "c30e.e3b0.campaign-ledger/2",
                                                "campaign_id": "other", "attempts": [],
                                                "max_attempts": 4, "one_per_arm": 1}))
        result = camp_obj.run()
        assert result["process_created"] is False
        observed["ledger_campaign_mismatch"] = result["reason"]
    return observed


def integrated_admission_control():
    """Admission, budget and lock failures refuse before process creation."""
    observed = {}
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        camp_obj = Campaign(d)
        # Fresh admission refused: unresolved competition.
        result = camp_obj.run(resource_probe=lambda: {**HEALTHY, "concurrent_large_model_risk": True})
        assert result["process_created"] is False
        observed["competition"] = result["reason"]
        # Fresh admission refused: missing safety reading.
        result = camp_obj.run(resource_probe=lambda: {**HEALTHY, "readings_valid": False})
        assert result["process_created"] is False
        observed["reading_loss"] = result["reason"]
        # Successful run, then a second attempt on the same arm is refused.
        first = camp_obj.run()
        assert first["status"] == "COMPLETED"
        second = camp_obj.run()
        assert second["process_created"] is False
        observed["duplicate_arm"] = second["reason"]
        # Lock contention.
        holder = subprocess.Popen([PYTHON, "-c",
            "import fcntl,sys,time;f=open(sys.argv[1],'a');fcntl.flock(f,fcntl.LOCK_EX);time.sleep(60)",
            str(camp_obj.lock.resolve())])
        time.sleep(0.5)
        try:
            result = camp_obj.run(arm="cpu-on")
            assert result["process_created"] is False
            observed["lock_contention"] = result["reason"]
        finally:
            holder.terminate(); holder.wait(timeout=5)
    return observed


def integrated_supervisor_control():
    """Deadline, refusal, runtime stop and parent-exit scenarios."""
    observed = {}
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        # Outer deadline expiry.
        camp_obj = Campaign(d, command=(SLEEP, "30"))
        result = camp_obj.run(deadline_seconds=1)
        assert result["status"] == "TIMEOUT", result
        assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
        observed["deadline_expiry"] = {"status": result["status"],
                                       "surviving_owned": result["cleanup"]["surviving_owned"]}
        # Graceful termination refusal (child ignores SIGTERM).
        refuse = (PYTHON, "-c", "import signal,time;signal.signal(signal.SIGTERM,signal.SIG_IGN);time.sleep(60)")
        camp_obj2 = Campaign(d, campaign_id="camp-refusal", command=refuse)
        result = camp_obj2.run(deadline_seconds=1)
        assert result["status"] in {"TIMEOUT", "STOPPED"}, result
        assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
        observed["graceful_refusal"] = {"status": result["status"],
                                        "surviving_owned": result["cleanup"]["surviving_owned"]}
        # Parent exit with a surviving same-group child.
        orphan = (PYTHON, "-c",
                  "import os,subprocess;subprocess.Popen(['/bin/sleep','60']);os._exit(0)")
        camp_obj3 = Campaign(d, campaign_id="camp-orphan", command=orphan)
        result = camp_obj3.run(deadline_seconds=5)
        assert result["status"] == "FAILED", result
        assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
        observed["parent_exit_orphan"] = {"status": result["status"],
                                          "reason": result["reason"],
                                          "surviving_owned": result["cleanup"]["surviving_owned"]}
        # Runtime resource threshold breach stops the child.
        camp_obj4 = Campaign(d, campaign_id="camp-runtime-stop", command=(SLEEP, "30"))
        result = camp_obj4.run(runtime_probe=lambda: {**HEALTHY, "memory_free_percent": 10},
                               deadline_seconds=5)
        assert result["status"] == "STOPPED", result
        assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
        observed["runtime_threshold_breach"] = {"status": result["status"], "reason": result["reason"]}
        # Runtime monitor failure stops the child.
        camp_obj5 = Campaign(d, campaign_id="camp-monitor-failure", command=(SLEEP, "30"))
        result = camp_obj5.run(runtime_probe=lambda: {**HEALTHY, "readings_valid": False},
                               deadline_seconds=5)
        assert result["status"] == "STOPPED", result
        assert result["cleanup"]["ok"] is True and not result["cleanup"]["surviving_owned"]
        observed["runtime_monitor_failure"] = {"status": result["status"], "reason": result["reason"]}
    return observed


def publication_path_control():
    """The integrated workflow publishes through the allowlisted path only."""
    with tempfile.TemporaryDirectory() as td:
        camp_obj = Campaign(Path(td))
        result = camp_obj.run()
        pub = result["publication"]
        assert pub["allowed"] is True
        evidence = pub["compact_evidence"]
        assert set(evidence) <= {"arm_id", "compute", "observer", "outcome", "protocol_result",
                                 "bounded_counts", "config_allowlist", "integrity_bindings"}
        assert "admitted_events" not in evidence.get("bounded_counts", {})
        assert not any(k in evidence for k in ("prompt", "completion", "token_ids"))
    return {"publication_allowlist_enforced": True, "no_recorder_evidence_for_off_arm": True}


for name, fn in (("residual_A_executable_identity", residual_identity_control),
                 ("residual_B_canonical_arm", residual_arm_control),
                 ("residual_C_exact_thresholds", residual_threshold_control),
                 ("residual_D_external_authority", residual_authority_control),
                 ("residual_E_typed_publication", residual_publication_control),
                 ("residual_F_competition_status", residual_monitor_control),
                 ("integrated_positive", integrated_positive_control),
                 ("integrated_negative_mutations", integrated_negative_control),
                 ("integrated_admission_and_budget", integrated_admission_control),
                 ("integrated_supervisor", integrated_supervisor_control),
                 ("integrated_publication", publication_path_control)):
    check(name, fn)

verdict = {"schema": "c30e.e3b0r1.integrated-controls/1", "controls": RESULTS,
           "count": len(RESULTS),
           "passed": sum(1 for r in RESULTS.values() if r["passed"]),
           "ok": all(r["passed"] for r in RESULTS.values()),
           "actual_colibri_model_launches": 0}
print(json.dumps(verdict, indent=2, sort_keys=True))
raise SystemExit(0 if verdict["ok"] else 1)
