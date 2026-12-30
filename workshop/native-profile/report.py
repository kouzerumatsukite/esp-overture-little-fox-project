"""Summarize the probe's synthetic schedule, using nearest-rank percentiles."""
import csv
import math
import sys

with open(sys.argv[1], newline="") as source:
    rows = [{k: int(v) for k, v in r.items()} for r in csv.DictReader(source)]

last_snapshot = 0
last_flush = 0
previous_field = False
for row in rows:
    snapshot = row["snapshot_us"] * 1000
    audio = row["audio_us"] * 1000
    assert last_snapshot <= snapshot <= audio
    last_snapshot = snapshot
    flush = max(audio, last_flush) + row["model_elapsed_ns"]
    row["age_ns"] = flush - snapshot
    row["service_ns"] = row["host_cpu_ns"] - row["render_ns"]
    if row["stride"] == 2 and previous_field:
        row["parity_gap_ns"] = flush - last_flush
    last_flush = flush
    previous_field = row["stride"] == 2

for stride, name in [(1, "progressive"), (2, "field")]:
    group = [r for r in rows if r["stride"] == stride]
    if not group:
        continue
    print(f"{len(group)} synthetic {name} flushes, microseconds (p95/p99/max)")
    for key in group[-1]:
        if key.endswith("_ns"):
            values = sorted(r[key] / 1000 for r in group if key in r)
            print(key[:-3], *(round(values[math.ceil(q * len(values)) - 1], 2)
                              for q in (.95, .99, 1)))
    for budget in ([29952, 1e6 / 30] if stride == 1 else [20000, 1e6 / 60]):
        misses = sum(r["model_elapsed_ns"] > budget * 1000 for r in group)
        print(f"Model over {budget:.2f} us: {misses}/{len(group)}")
