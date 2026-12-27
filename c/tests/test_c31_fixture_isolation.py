#!/usr/bin/env python3
"""R2 qualification controls; requires completed C31-05A and C32 raw runs.

Usage: python3 c/tests/test_c31_fixture_isolation.py <R2-archive-directory>
Never overwrites a previous control attempt. No model or GPU is launched.
"""
import concurrent.futures
import copy
import json
import os
from pathlib import Path
import re
import resource
import signal
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
ARCHIVE = Path(sys.argv[1]).resolve()
OUT = ARCHIVE / "isolation-controls"
OUT.mkdir(exist_ok=False)
(OUT / "tmp").mkdir()
(OUT / "bin").mkdir()
BASE_ENV = dict(os.environ, TMPDIR=str(OUT / "tmp"),
                PYTHONDONTWRITEBYTECODE="1",
                ASAN_OPTIONS="detect_leaks=0:halt_on_error=1:abort_on_error=1",
                UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1")
BASE_ENV.pop("COLI_C31_FIXTURE_INVALID", None)
RESULTS = []


def short_write():
    # Ignore SIGXFSZ so stdio returns EFBIG instead of killing the process.
    signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
    resource.setrlimit(resource.RLIMIT_FSIZE, (1024, 1024))


def run(name, cmd, expected=0, env=None, preexec=None, marker=None):
    actual_env = dict(BASE_ENV, **(env or {}))
    with (OUT / (name + ".stdout")).open("wb") as stdout, \
            (OUT / (name + ".stderr")).open("wb") as stderr:
        try:
            proc = subprocess.run(cmd, cwd=ROOT, env=actual_env,
                                  stdout=stdout, stderr=stderr, timeout=120,
                                  preexec_fn=preexec)
            rc = proc.returncode
        except subprocess.TimeoutExpired:
            rc = "TIMEOUT"
    text = (OUT / (name + ".stderr")).read_text(errors="replace")
    paths = re.findall(r"fixture_owned pid=\d+ path=(.+)", text)
    cleaned = all(not Path(path).exists() and not Path(path).parent.exists()
                  for path in paths)
    passed = rc == expected and cleaned
    if marker:
        passed = passed and marker in text
    passed = passed and "ERROR: AddressSanitizer" not in text and \
        "runtime error:" not in text
    record = dict(name=name, command=[str(x) for x in cmd], exit=rc,
                  expected_exit=expected, env=env or {}, passed=passed,
                  expected_marker=marker, fixture_paths=paths,
                  owned_files_and_directories_removed=cleaned,
                  file_size_limit=1024 if preexec else None)
    (OUT / (name + ".exit.json")).write_text(json.dumps(record, indent=2) + "\n")
    return record


COMMON = ["clang", "-O1", "-g", "-fno-omit-frame-pointer", "-Xclang",
          "-fopenmp", "-I/opt/homebrew/opt/libomp/include"]
LIBS = ["-lm", "-L/opt/homebrew/opt/libomp/lib", "-lomp",
        "-framework", "Accelerate", "-ldl"]
SAN = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
for mode in ("normal", "asan"):
    flags = SAN if mode == "asan" else []
    RESULTS.append(run("build-repro-" + mode, COMMON + flags +
                       ["c/tests/repro_f01_f02.c", "-o",
                        str(OUT / "bin" / ("repro-" + mode))] + LIBS + flags))

executables = {}
for name in ("b", "c", "r1"):
    base = ARCHIVE / "c31-05a/bin" / ("qual-c31-acquire-" + name)
    executables[name] = (base, Path(str(base) + "-asan"))
executables["c32"] = (ROOT / "c/build/c32-01a/qual-c32-econ",
                      ROOT / "c/build/c32-01a/qual-c32-econ-asan")
executables["repro"] = (OUT / "bin/repro-normal", OUT / "bin/repro-asan")

for name, binaries in executables.items():
    for mode, binary in zip(("normal", "asan"), binaries):
        for zc in ("0", "1"):
            prefix = f"{name}-{mode}-zc{zc}"
            env = {"Q36_GQ_ZC": zc}
            for invalid in ("truncated", "invalid"):
                RESULTS.append(run(prefix + "-" + invalid, [str(binary)], 2,
                                   dict(env, COLI_C31_FIXTURE_INVALID=invalid),
                                   marker="fixture_setup_failed_before_model_cache"))
            RESULTS.append(run(prefix + "-short-write", [str(binary)], 2,
                               env, short_write,
                               marker="failed to write synthetic container"))
            RESULTS.append(run(prefix + "-bad-tmpdir", [str(binary)], 2,
                               dict(env, TMPDIR=str(OUT / "absent")),
                               marker="failed to create synthetic container location"))
            if name == "repro":
                RESULTS.append(run(prefix + "-valid", [str(binary)], env=env))

# One planned fixed-size concurrency batch, not retries until success.
jobs = []
for i in range(8):
    mode = i % 2
    binary = executables["r1"][mode]
    jobs.append((f"concurrent-{i}", [str(binary)], 0,
                 {"Q36_GQ_ZC": str((i // 2) % 2)}))
with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
    concurrent_results = list(pool.map(lambda args: run(*args), jobs))
RESULTS.extend(concurrent_results)
all_paths = [path for result in concurrent_results for path in result["fixture_paths"]]
unique = len(all_paths) == len(set(all_paths)) and len(all_paths) >= 8
RESULTS.append(dict(name="concurrent-path-uniqueness", passed=unique,
                    paths=len(all_paths), unique_paths=len(set(all_paths))))

# Exercise fork cleanup ownership directly, including private-directory mode.
source = OUT / "owner.c"
source.write_text(r'''
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "c31_fixture_file.h"
int main(void) {
    if (fixture_container_init()) return 2;
    struct stat st;
    if (stat(g_fixture_dir, &st) || (st.st_mode & 0777) != 0700) return 3;
    FILE *f = fopen(g_container_path, "wb");
    if (!f || fixture_writer_close(f)) return 4;
    pid_t child = fork();
    if (child < 0) return 5;
    if (!child) { fixture_container_cleanup(); exit(0); }
    int status;
    if (waitpid(child, &status, 0) != child || status) return 6;
    if (access(g_container_path, F_OK)) return 7;
    fixture_container_cleanup();
    fixture_container_cleanup(); /* idempotent */
    return 0;
}
''')
RESULTS.append(run("build-owner", ["clang", "-I", str(ROOT / "c/tests"),
                                  str(source), "-o", str(OUT / "bin/owner")]))
RESULTS.append(run("fork-owner-and-private-mode", [str(OUT / "bin/owner")]))

# Real parser conformance for all complete native records, not hand-built calls.
sys.path.insert(0, str(ROOT / "c/campaigns/c32_01b"))
import runner  # noqa: E402

conformance = []
for mode in ("normal", "asan"):
    for zc in (0, 1):
        path = ARCHIVE / "native-qualification" / f"c32-{mode}-zc{zc}.stderr.txt"
        calls, prefills = runner._json_events(path)
        complete = {p["request_id"]: p for p in prefills
                    if p.get("complete") and p.get("grouped_calls", 0) > 0}
        for original in calls:
            rid = original["request_id"]
            if rid not in complete or original.get("incomplete"):
                continue
            arm = "A1" if original["outcome"] == "canonical" else "B1"
            # The campaign parser requires 12 request identities. Preserve all
            # native fields except the three request-identity fields and clone
            # the native request/summary into that envelope.
            lines = []
            for new_id in range(1, 13):
                call, prefill = copy.deepcopy(original), copy.deepcopy(complete[rid])
                call["request_id"] = call["parent_request_id"] = new_id
                prefill["request_id"] = new_id
                lines.extend((json.dumps(call), json.dumps(prefill)))
            log = OUT / f"parser-{mode}-zc{zc}-rid{rid}.jsonl"
            log.write_text("\n".join(lines) + "\n")
            accepted, error, classification = False, None, None
            try:
                parsed = runner.observer_records(log, True, arm)
                accepted = parsed["call_count"] == 12
                classification = runner._observation_classification(parsed["calls"][0])
            except Exception as exc:
                error = str(exc)
            conformance.append(dict(source=str(path), mode=mode, zc=zc,
                                    original_request_id=rid, arm=arm,
                                    outcome=original["outcome"], accepted=accepted,
                                    classification=classification, error=error))
(OUT / "native-parser-conformance.json").write_text(
    json.dumps(conformance, indent=2) + "\n")
refusals = [r for r in conformance if r["outcome"] == "refused"]
RESULTS.append(dict(name="native-parser-conformance",
                    records=len(conformance),
                    passed=len(conformance) == 56 and all(r["accepted"] for r in conformance)
                    and len(refusals) == 8 and all(
                        r["classification"] == "refusal_with_acquisition" for r in refusals)))
summary = dict(results=RESULTS, failures=sum(not r["passed"] for r in RESULTS),
               base_env={k: BASE_ENV[k] for k in ("TMPDIR", "ASAN_OPTIONS", "UBSAN_OPTIONS")})
(OUT / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
print(json.dumps({k: summary[k] for k in ("failures",)}))
sys.exit(bool(summary["failures"]))
