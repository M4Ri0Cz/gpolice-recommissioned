#!/usr/bin/env python3
"""Summarise GP_SURFACE_ALTERNATE logs, including the required off control.

See docs/SURFACE-SHADING.md#alternate. A GPU result is tagged at issue, so
its state and section can differ from those of the collecting frame. Older
logs without presentation numbers retain their original section grouping.
"""
import argparse
import csv
import json
import statistics
from pathlib import Path


def summary(samples):
    if not samples:
        return None
    values = sorted(samples)
    k = (len(values) - 1) * 0.95
    i = int(k)
    high = values[min(i + 1, len(values) - 1)]
    return dict(n=len(values), median=round(statistics.median(values), 4),
                p95=round(values[i] + (high - values[i]) * (k - i), 4))


def analyse(path):
    groups = {}
    with path.open(newline="") as source:
        reader = csv.DictReader(source)
        fields = reader.fieldnames or []
        if not {"section", "phase", "work_ms", "surface_state"}.issubset(fields):
            raise SystemExit(f"{path} requires a GP_SURFACE_ALTERNATE frame log")
        if "world_gpu_ms" in fields and "world_gpu_state" not in fields:
            raise SystemExit(f"{path} lacks the issuing GPU state")
        columns = [f for f in fields if f in ("work_ms", "interval_ms", "world_gpu_ms")
                   or (f.startswith("part_") and f.endswith("_ms"))]
        tagged = "world_gpu_frame" in fields
        if tagged and not {"world_gpu_ms", "surface_frame"}.issubset(fields):
            raise SystemExit(f"{path} lacks the GPU time or game presentation")
        pending = {}
        for row in reader:
            game = row["phase"] == "game"
            if game:
                section = groups.setdefault(row["section"], {})
                if tagged:
                    pending[row["surface_frame"]] = (section, row["surface_state"])
            for column in columns:
                gpu = column == "world_gpu_ms"
                key = "world_gpu_state" if gpu else "surface_state"
                if not row[column] or row[key] not in ("0", "1"):
                    continue
                if gpu and tagged:
                    # GPU results can arrive several sections later. Never
                    # assign them to the collecting frame, even on a menu.
                    frame = row["world_gpu_frame"]
                    issued = pending.pop(frame, None)
                    if not issued or issued[1] != row[key]:
                        raise SystemExit(f"{path} unmatched GPU result for presentation {frame}")
                    target = issued[0]
                elif game:
                    target = section
                else:
                    continue
                pair = target.setdefault(column, [[], []])
                pair[int(row[key])].append(float(row[column]))
    for section in groups.values():
        for key, (off, on) in section.items():
            a, b = summary(off), summary(on)
            diff = {k: round(b[k] - a[k], 4) for k in ("median", "p95")} if a and b else None
            section[key] = dict(off=a, on=b, on_minus_off=diff)
    return groups


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="+")
    args = parser.parse_args()
    print(json.dumps({str(path): analyse(path) for path in args.logs}, indent=2))


if __name__ == "__main__":
    main()
