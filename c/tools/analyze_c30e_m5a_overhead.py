#!/usr/bin/env python3
"""Summarize bounded M5A host-visible overhead samples; no GPU-time claims."""
import pathlib
import re
import statistics
import sys

root = pathlib.Path(sys.argv[1])
pattern = re.compile(
    r"SAMPLE camera=(ON|OFF) index=(\d+) warmup=(\d+) host_operation_ns=(\d+)")
init_pattern = re.compile(r"METAL_INIT host_ns=(\d+)")
collect_pattern = re.compile(r"COLLECTION_VALIDATION camera=(ON|OFF) host_ns=(\d+)")
samples = {"ON": {}, "OFF": {}}
inits = {"ON": {}, "OFF": {}}
collects = {"ON": {}, "OFF": {}}
for mode in samples:
    for path in sorted((root / mode.lower()).glob("*.log")):
        text = path.read_text()
        for match in pattern.finditer(text):
            found_mode, index, warmup, value = match.groups()
            if found_mode == mode and warmup == "0":
                samples[mode].setdefault(int(index), {})[path.stem] = int(value)
        init = init_pattern.search(text)
        if init:
            inits[mode][path.stem] = int(init.group(1))
        for match in collect_pattern.finditer(text):
            if match.group(1) == mode:
                collects[mode][path.stem] = int(match.group(2))

expected_pairs = [f"pair-{i:02d}" for i in range(1, 7)]
if sorted(samples["ON"]) != list(range(2, 10)) or sorted(samples["OFF"]) != list(range(2, 10)):
    raise SystemExit("missing measured sample indices")
for mode in samples:
    for index in range(2, 10):
        if sorted(samples[mode][index]) != expected_pairs:
            raise SystemExit(f"missing {mode} sample index={index}")
    if sorted(inits[mode]) != expected_pairs or sorted(collects[mode]) != expected_pairs:
        raise SystemExit(f"missing {mode} init/collection samples")

def flat(mode):
    return [samples[mode][i][p] for i in range(2, 10) for p in expected_pairs]

def describe(label, values):
    values = list(values)
    ordered = sorted(values)
    print(f"{label} n={len(values)} min_ns={ordered[0]} median_ns={statistics.median(ordered):.1f} "
          f"mean_ns={statistics.mean(ordered):.3f} stdev_ns={statistics.stdev(ordered):.3f} "
          f"max_ns={ordered[-1]}")

print("PROTOCOL pairs=6 warmup_per_process=2 measured_per_process=8 workload=GEMV_I256_O8")
print("CLOCK host_monotonic; operation samples bracket the synchronous production wrapper only")
for mode in ("OFF", "ON"):
    describe(f"OPERATION {mode}", flat(mode))
    describe(f"INITIALIZATION {mode}", inits[mode].values())
    describe(f"COLLECTION_VALIDATION {mode}", collects[mode].values())
for index in range(2, 10):
    for pair in expected_pairs:
        print(f"RAW_PAIR pair={pair} measured_index={index} off_ns={samples['OFF'][index][pair]} "
              f"on_ns={samples['ON'][index][pair]} delta_ns={samples['ON'][index][pair]-samples['OFF'][index][pair]}")
paired_off = [samples["OFF"][i][p] for i in range(2, 10) for p in expected_pairs]
paired_on = [samples["ON"][i][p] for i in range(2, 10) for p in expected_pairs]
describe("PAIRED_DELTA ON_minus_OFF", [on-off for on, off in zip(paired_on, paired_off)])
print(f"OBSERVED_MEAN_RATIO ON_over_OFF={statistics.mean(paired_on)/statistics.mean(paired_off):.9g}")
print("CLASSIFICATION bounded model-free host-visible observations only; no GPU-kernel duration, "
      "production inference overhead, throughput, critical-path or recoverable-time claim")
print("CONCLUSION UNKNOWN for production overhead and eligibility; raw variability is retained above")
