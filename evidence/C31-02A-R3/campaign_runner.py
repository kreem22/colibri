#!/usr/bin/env python3
"""Single canonical observer-enabled launch. No automatic retries or model launches on import.

Adapted from the proven evidence/C31-01B-R2B runner (which passed 22 model-free
tests and a real-model A/B execution) into a minimal single-launch campaign:
exactly one authorized launch reservation, persistent budget across session
interruptions, exclusive campaign directory, pinned observer executable,
pinned workload/client/model identities, COLI_C31_DRY=0,
COLI_C31_OPPORTUNITY_OBS=1, actual gateway/client/engine execution,
observation summary validation, verified evidence manifests, prompt-cache
preservation, service restoration, and no retries.

The historical R2B implementation and its completed campaign are untouched.
"""
import argparse
import contextlib
import fcntl
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import secrets
import socket
import subprocess
import tempfile
import time
import urllib.request

BASE = "4481e62a0e4004a92f9ca9473ecc5871b4ce2a96"
OBSERVER_SHA256 = "18c0b65721c388d51bdbf2028357866044cc4c1a947cf71fd9bc3e921407c154"
CLIENT_HASH = "6a972b60ea7de9e2055e9866673201b1de34d3f9c1577b803fb20eebdd5154c0"
WORKLOAD_HASH = "b63140312e1f1e611400550bf3dfc1b932c0660d9e47a628dd1fac30905e156f"
GGUF_HASH = "627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203"
ACCEPTED_ARM_A_SHA256 = "92d75c893251a2d79712b38f0439f52c10fd3ef0c55a637a192305b72bc41b83"
ARCHIVE = Path.home() / "colibri/Colibri-Research-Archive"
CAMPAIGN = ARCHIVE / "C31-02A-R3/live"
ROOT = Path(__file__).resolve().parents[2]
OBSERVER = ROOT / "c" / "qwen36"
CLIENT = ARCHIVE / "PRE-C31-06/benchmark_client.py"
WORKLOAD = Path.home() / "colibri/colibri/researchLogs/logs/colibri-c12-workloads/c30d_workload.py"
MODEL = Path.home() / ".lmstudio/models/unsloth/Qwen3.6-35B-A3B-MTP-GGUF/Qwen3.6-35B-A3B-UD-IQ2_XXS.colibri"
ACCEPTED_ARM_A = ROOT / "evidence" / "C31-01B-R3" / "A" / "manifest.json"
ANALYZER = ROOT / "c" / "tests" / "analyze_c31_opportunity.py"
PYTHON = "/opt/homebrew/bin/python3"
EXPECTED = ["req-01-pattern", "req-02-pattern", "req-03-pattern", "req-04-natural", "req-05-natural"]


class Refusal(Exception):
    pass


def require(condition, message):
    if not condition:
        raise Refusal(message)


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def write_new(path, data):
    with path.open("x") as f:
        json.dump(data, f, indent=2, sort_keys=True)
        f.write("\n")
        f.flush()
        os.fsync(f.fileno())


def append(campaign, event):
    with (campaign / "ledger.jsonl").open("a") as f:
        f.write(json.dumps(event, sort_keys=True) + "\n")
        f.flush()
        os.fsync(f.fileno())


def init(campaign, mode):
    campaign.mkdir(mode=0o700)
    (campaign / "lock").touch(exist_ok=False)
    (campaign / "ledger.jsonl").touch(exist_ok=False)
    append(campaign, {"event": "init", "mode": mode, "budget": 1, "schema": 1})


@contextlib.contextmanager
def locked(campaign):
    with (campaign / "lock").open("r+") as f:
        fcntl.flock(f.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        yield


def state(campaign, mode):
    # Missing, malformed, interrupted, or inconsistent ledger is never repaired here.
    rows = [json.loads(line) for line in (campaign / "ledger.jsonl").read_text().splitlines()]
    require(rows and rows[0] == {"event": "init", "mode": mode, "budget": 1, "schema": 1}, "invalid header")
    tail = rows[1:]
    require(len(tail) <= 2 and len(tail) % 2 == 0, "outstanding reservation or invalid ledger")
    names = set()
    if tail:
        r, t = tail
        require(r.get("event") == "reserve" and type(r.get("time")) in (int, float), "invalid reservation")
        require(t.get("event") == "finish" and t.get("ok") is True and type(t.get("time")) in (int, float), "prior launch failed; stop")
        require(t["time"] >= r["time"], "invalid clock")
        require((campaign / "attempt" / "outcome.json").is_file(), "missing terminal artifact")
        outcome = json.loads((campaign / "attempt" / "outcome.json").read_text())
        require(outcome.get("ok") is True and sha(campaign / "attempt" / "outcome.json") == t.get("outcome_sha"), "terminal artifact mismatch")
        verify_attempt(campaign / "attempt")
        names.add("attempt")
    require({p.name for p in campaign.iterdir()} == names | {"lock", "ledger.jsonl"}, "unexpected campaign artifact")
    require(len(tail) < 2, "budget exhausted")
    return len(tail) == 0


def check_identities(observer=OBSERVER, observer_sha=OBSERVER_SHA256,
                     client=CLIENT, client_sha=CLIENT_HASH,
                     workload=WORKLOAD, workload_sha=WORKLOAD_HASH):
    for path, digest in ((observer, observer_sha), (client, client_sha), (workload, workload_sha)):
        require(sha(path) == digest, "identity mismatch: " + str(path))


def manifest(raw, workload_hash):
    m = json.loads((raw / "manifest.json").read_text())
    require(m["workload_sha256"] == workload_hash and m["model"] == "qwen3.6-colibri" and m["order"] == "pattern,natural", "workload identity")
    entries = m["entries"]
    require([e["artifact_id"] for e in entries] == EXPECTED, "request membership/order")
    require({p.name for p in raw.iterdir()} == {"manifest.json"} | {x + ".json" for x in EXPECTED}, "unexpected raw artifacts")
    for e in entries:
        require(json.loads((raw / (e["artifact_id"] + ".json")).read_text()) == e, "request record discrepancy")
        require(e["derived"]["prefix_reuse_source"] == "none", "not cold")
        require(e["kind"] == e["artifact_id"].split("-")[-1] and e["finish_reason"] is not None, "request metadata")
        for key in ("prompt_sha256", "content_sha256"):
            require(isinstance(e[key], str) and len(e[key]) == 64 and all(x in "0123456789abcdef" for x in e[key]), "invalid digest")
        for key in ("prompt_tokens", "completion_tokens"):
            require(type(e["usage"][key]) is int and e["usage"][key] > 0, "invalid token count")
    return entries


def identities(entries):
    return [{k: e[k] for k in ("artifact_id", "prompt_sha256", "content_sha256", "usage", "finish_reason")} for e in entries]


def engine_outcome(path):
    rows = [json.loads(line) for line in path.read_text().splitlines()]
    require(len(rows) >= 2 and rows[0]["event"] == "started", "missing engine lifecycle")
    pid = rows[0]["pid"]
    require(type(pid) is int and pid > 0 and rows[0]["returncode"] is None, "invalid engine start")
    require(all(x["event"] == "closed" and x["pid"] == pid and type(x["returncode"]) is int and x["returncode"] == 0 for x in rows[1:]), "engine failure/restart or unresolved shutdown")
    return {"pid": pid, "exit": 0, "close_observations": len(rows) - 1}


def verify_attempt(path):
    listed = set()
    for line in (path / "SHA256SUMS").read_text().splitlines():
        digest, name = line.split("  ", 1)
        target = path / name
        require(Path(name).is_absolute() is False and ".." not in Path(name).parts and name != "SHA256SUMS" and name not in listed, "invalid manifest path")
        require(target.is_file() and sha(target) == digest, "attempt checksum mismatch")
        listed.add(name)
    require(listed == {str(p.relative_to(path)) for p in path.rglob("*") if p.is_file() and p.name != "SHA256SUMS"}, "attempt manifest coverage")


def load_analyzer():
    spec = importlib.util.spec_from_file_location("c31_analyzer", ANALYZER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def observation(gateway_log):
    """Validate the observer output: exactly one summary, consistent coverage,
    every snapshot schema-valid, and at least one emitted snapshot."""
    analyzer = load_analyzer()
    snapshots = []
    summaries = []
    for line in gateway_log.read_text(errors="replace").splitlines():
        for obj in analyzer.extract_json_objects(line):
            kind = obj.get("kind") if isinstance(obj, dict) else None
            if kind == "c31_opportunity":
                snapshots.append(obj)
            elif kind == "c31_opportunity_summary":
                summaries.append(obj)
    require(len(summaries) == 1, "expected exactly one c31_opportunity_summary, got {}".format(len(summaries)))
    require(len(snapshots) >= 1, "observer emitted no c31_opportunity snapshots")
    for s in snapshots:
        try:
            analyzer.validate_snapshot(s, 0)
        except ValueError as exc:
            raise Refusal("invalid observer snapshot: " + str(exc))
    try:
        analyzer.validate_summary(summaries[0], len(snapshots), snapshots)
    except ValueError as exc:
        raise Refusal("invalid observer summary: " + str(exc))
    return {"snapshots": len(snapshots), "summary": summaries[0]}


def stop_owned(proc, seconds):
    if proc is None:
        return None
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(timeout=seconds)
        except subprocess.TimeoutExpired:
            return None
    return proc.returncode


def execute(campaign, spec, mode):
    with locked(campaign):
        require(state(campaign, mode), "launch already reserved or completed")
        deadline = time.time() + spec["window"]
        identity = spec["preflight"]()
        require(deadline - time.time() > spec["shutdown"] + 1, "window expired in preflight")
        attempt = campaign / "attempt"
        attempt.mkdir(mode=0o700)
        raw = attempt / "raw"
        raw.mkdir()
        write_new(attempt / "identity.json", identity)
        if "resources" in spec:
            write_new(attempt / "resources_pre.json", spec["resources"]())
        write_new(attempt / "commands.json", {"gateway": spec["gateway"], "client": spec["client"] + ["--out-dir", str(raw)]})
        append(campaign, {"event": "reserve", "time": time.time()})
        gateway = client = None
        result = {"ok": False, "engine_exit": None}
        env = dict(spec["env"], C31_BENCH_LIFECYCLE=str(attempt / "engine_lifecycle.jsonl"))

        def remaining():
            return max(0, deadline - time.time() - spec["shutdown"])

        try:
            with (attempt / "gateway.log").open("xb") as out, (attempt / "client.log").open("xb") as cout:
                gateway = subprocess.Popen(spec["gateway"], cwd=spec["cwd"], env=env, stdout=out, stderr=subprocess.STDOUT)
                result["gateway_pid"] = gateway.pid
                write_new(attempt / "dispatch.json", {"gateway_pid": gateway.pid, "time": time.time()})
                ready_deadline = time.monotonic() + min(remaining(), spec["ready_timeout"])
                while True:
                    require(gateway.poll() is None, "gateway exited before ready")
                    if spec["ready"](gateway, attempt):
                        break
                    require(time.monotonic() < ready_deadline, "readiness timeout")
                    time.sleep(0.1)
                require(remaining() > 0, "window exhausted")
                client = subprocess.Popen(spec["client"] + ["--out-dir", str(raw)], cwd=spec["cwd"], env=env, stdout=cout, stderr=subprocess.STDOUT)
                result["client_pid"] = client.pid
                write_new(attempt / "client_dispatch.json", {"client_pid": client.pid, "time": time.time()})
                result["client_exit"] = client.wait(timeout=remaining())
                require(result["client_exit"] == 0, "client failed")
                require(gateway.poll() is None, "gateway exited unexpectedly")
                result["gateway_exit"] = stop_owned(gateway, spec["shutdown"])
                require(result["gateway_exit"] == 0, "gateway shutdown not verified")
            require(spec["restored"](), "service restoration not verified")
            engine = engine_outcome(attempt / "engine_lifecycle.jsonl")
            result["engine_exit"] = engine["exit"]
            result["engine_pid"] = engine["pid"]
            require(spec.get("postflight", lambda identity: True)(identity), "postflight identity/cache changed")
            entries = manifest(raw, spec["workload_hash"])
            obs = observation(attempt / "gateway.log")
            result["observer"] = obs
            accepted = json.loads(Path(spec["accepted_manifest"]).read_text())
            require(sha(Path(spec["accepted_manifest"])) == ACCEPTED_ARM_A_SHA256, "accepted Arm A manifest identity mismatch")
            require(identities(entries) == identities(accepted["entries"]), "correctness mismatch vs accepted canonical Arm A")
            result["classification"] = "canonical_observer_enabled"
            result["ok"] = True
        except (Exception, KeyboardInterrupt) as error:
            result["error"] = type(error).__name__ + ": " + str(error)
        finally:
            if client is not None:
                result["client_exit"] = stop_owned(client, min(5, spec["shutdown"]))
            if gateway is not None:
                # No repeated termination if the normal shutdown already timed out.
                if "gateway_exit" not in result:
                    result["gateway_exit"] = stop_owned(gateway, spec["shutdown"])
            result["restored"] = bool(spec["restored"]())
            if not result["restored"] or result.get("gateway_exit") != 0 or result.get("client_exit") != 0 or result.get("engine_exit") != 0:
                result["ok"] = False
            if "resources" in spec:
                write_new(attempt / "resources_post.json", spec["resources"]())
            write_new(attempt / "outcome.json", result)
            # Manifest excludes itself; immutable attempt separate from mutable campaign ledger.
            with (attempt / "SHA256SUMS").open("x") as f:
                for p in sorted(attempt.rglob("*")):
                    if p.is_file() and p.name != "SHA256SUMS":
                        f.write(sha(p) + "  " + str(p.relative_to(attempt)) + "\n")
                f.flush()
                os.fsync(f.fileno())
            verify_attempt(attempt)
            append(campaign, {"event": "finish", "time": time.time(), "ok": result["ok"], "outcome_sha": sha(attempt / "outcome.json")})
        return result


def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args], text=True).strip()


def port_free():
    try:
        with socket.socket() as s:
            s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            s.bind(("127.0.0.1", 8001))
        return True
    except OSError:
        return False


def cache_snapshot():
    cache = MODEL / ".promptcache"
    return {str(p.relative_to(cache)): sha(p) for p in cache.rglob("*") if p.is_file()}


def real_spec():
    # Only known, fixed configuration; no inherited experiment switches.
    env = {k: os.environ[k] for k in ("HOME", "PATH", "TMPDIR", "LANG", "LC_ALL") if k in os.environ}
    values = {"COLI_C31_DRY": "0", "COLI_C31_DIAG": "1", "COLI_C31_OPPORTUNITY_OBS": "1",
              "COLI_ENGINE": str(OBSERVER), "OMP_NUM_THREADS": "6", "Q36_MTP": "0",
              "COLI_LOOKUP": "1", "COLI_LOOKUP_DRAFTS": "5", "COLI_SPEC_GATE": "1",
              "COLI_PROMPT_CACHE": "0", "COLI_KV_SLOTS": "1", "COLI_TIMERS": "0",
              "PYTHONPATH": str(ROOT)}
    key = secrets.token_urlsafe(32)
    env.update(values)
    env.update(COLI_API_KEY=key, COLIBRI_API_KEY=key)

    def preflight():
        for ref, digest in {
            "feature-C30E-CCTV": "0c6f18b4a2b3286a69a0f51d4952a1166cecf7b5",
            "review/C30E-F01-ownership": "9b8a4ad8a7c8f289f21fece444238a43fee6e1d3",
            "exp/pre-c31-05-phase-workers": "2b468176c9ac0368370fbbc700b426a593185887",
        }.items():
            require(git("rev-parse", ref) == digest, "protected ref changed: " + ref)
        require(git("merge-base", "--is-ancestor", BASE, "HEAD") == "", "baseline missing")
        require(git("branch", "--show-current") == "exp/c31-01-cooperative-prefill", "wrong branch")
        require(not git("status", "--porcelain", "--untracked-files=no"), "tracked worktree changes")
        require(port_free(), "port occupied")
        require(not (Path(tempfile.gettempdir()) / "coli-serve-8001.pid").exists(), "existing gateway pidfile")
        require(not (Path(tempfile.gettempdir()) / "coli-serve-8001.stop").exists(), "existing stop file")
        check_identities()
        require(sha(ACCEPTED_ARM_A) == ACCEPTED_ARM_A_SHA256, "accepted Arm A manifest identity mismatch")
        gguf = Path(json.loads((MODEL / "gguf.json").read_text())["gguf"])
        require(sha(gguf) == GGUF_HASH, "GGUF identity mismatch")
        model_files = {str(p.relative_to(MODEL)): sha(p) for p in MODEL.iterdir() if p.is_file()}
        return {"head": git("rev-parse", "HEAD"),
                "observer_sha256": OBSERVER_SHA256,
                "client_sha256": CLIENT_HASH,
                "workload_sha256": WORKLOAD_HASH,
                "gguf_sha256": GGUF_HASH,
                "accepted_arm_a_sha256": ACCEPTED_ARM_A_SHA256,
                "model_files": model_files,
                "cache_files": cache_snapshot(),
                "configuration": {k: v for k, v in values.items() if k != "COLI_C31_DRY"},
                "runner_sha256": sha(Path(__file__)),
                "gateway_entry_sha256": sha(Path(__file__).with_name("gateway_entry.py"))}

    def ready(proc, attempt):
        try:
            # Direct owned gateway must hold the listening socket; don't accept another server.
            p = subprocess.run(["/usr/sbin/lsof", "-a", "-p", str(proc.pid), "-iTCP:8001", "-sTCP:LISTEN", "-t"], capture_output=True, text=True, timeout=3)
            if p.returncode != 0 or p.stdout.strip() != str(proc.pid):
                return False
            with urllib.request.urlopen(urllib.request.Request("http://127.0.0.1:8001/health", headers={"Authorization": "Bearer " + key}), timeout=2) as r:
                return r.status == 200
        except (OSError, subprocess.TimeoutExpired):
            return False

    def resources():
        result = {}
        for argv in (["/usr/bin/uptime"], ["/usr/bin/vm_stat"], ["/usr/sbin/sysctl", "vm.swapusage"]):
            try:
                p = subprocess.run(argv, capture_output=True, text=True, timeout=5)
                result[argv[0]] = {"exit": p.returncode, "stdout": p.stdout, "stderr": p.stderr}
            except (OSError, subprocess.TimeoutExpired) as e:
                result[argv[0]] = {"error": type(e).__name__}
        return result

    return {"gateway": [PYTHON, str(Path(__file__).with_name("gateway_entry.py")), "serve", "--model", str(MODEL), "--host", "127.0.0.1", "--port", "8001", "--ctx", "80000"],
            "client": [PYTHON, str(CLIENT), "--base-url", "http://127.0.0.1:8001", "--model", "qwen3.6-colibri", "--order", "pattern,natural"],
            "env": env, "cwd": ROOT, "preflight": preflight, "ready": ready, "restored": port_free,
            "postflight": lambda identity: cache_snapshot() == identity["cache_files"],
            "resources": resources, "window": 3600, "shutdown": 45, "ready_timeout": 240,
            "workload_hash": WORKLOAD_HASH, "accepted_manifest": str(ACCEPTED_ARM_A)}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("action", choices=["init", "run"])
    p.add_argument("--owner-approved", action="store_true")
    args = p.parse_args()
    require(args.owner_approved, "explicit owner confirmation required")
    if args.action == "init":
        CAMPAIGN.parent.mkdir(parents=True, exist_ok=True)
        init(CAMPAIGN, "real")
    else:
        result = execute(CAMPAIGN, real_spec(), "real")
        print(json.dumps(result, indent=2))
        return 0 if result["ok"] else 1
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (Refusal, OSError, ValueError, subprocess.SubprocessError) as e:
        print("REFUSED:", e)
        raise SystemExit(1)