"""Summarise serial GPed trials. Usage: python3 -B gped-refinement-report.py raw.json"""
from collections import defaultdict
import json
from math import ceil
from pathlib import Path
from statistics import median
import sys


def collect(job, data, put):
    if job in ("mission-speed","mission-edits"):
        info = data["info"]
        for metric in ("catalogue", "catalogue_ready"):
            put(metric, [info[metric]])
        for action, rows in data["raw"].items():
            fields = ("dispatch", "embedded", "state") if action == "play" else ("handler", "paint", "feedback")
            for i, field in enumerate(fields):
                put(action + "." + field, [r[i] for r in rows])
            if action != "play":
                put(action + ".processed", info["processed_ms"][action])
            if action.endswith(("Undo", "Redo")):
                for i, tool in enumerate(("Scenery", "Lamp", "Waypoint")):
                    put(action+"."+tool, [r[2] for r in rows[6*i:6*i+6]])
        if job == "mission-edits":
            return
        previous = [0] * len(info["progress"])
        for stage in ("Project", "Dependencies", "Build", "Launch", "Play"):
            times = [row[stage] for row in info["progress"]]
            put("through." + stage, times)
            put("increment." + stage, [round(t-p, 3) for t,p in zip(times, previous, strict=True)])
            previous = times
    elif job == "refine-camera":
        for run in data:
            for i, name in enumerate(("handler", "paint", "swap", "processed")):
                put("guided." + name, [move[i] for move in run["moves"]])
            put("guided.paint_to_swap", [round(m[2]-m[1],3) for m in run["moves"]])
    elif job == "precision":
        for name, row in data["handles"].items():
            if "handler_samples" in row:
                put("handle."+name+".handler", row["handler_samples"])
                put("handle."+name+".paint", row["paint_samples"])
            for label in (name, "combined"):
                put("handle." + label, [row["first"], *row["warm"]])
    elif job == "storage":
        for tool, entries in data.items():
            for action, rows in entries.items():
                for field in ("visible","handler","fsync","refresh","candidate","prepare_change"):
                    if any(field in r for r in rows):
                        put("storage."+tool+"."+action+"."+field, [r.get(field,0) for r in rows])
    elif job == "mission-frames":
        for name in ("dispatch", "embedded", "first_content", "live", "live_pixels"):
            put("frame." + name, [r[name] for r in data])
    elif job == "refine-memory":
        put("matched.edits32", [r["ms"] for r in data["edits"]])
    elif job == "refine":
        for name, series in data["icons"].items():
            put("grid."+name, [r[1] for r in series["passes"]])
            put("grid."+name+".handler", [r[0] for r in series["passes"]])
        for key in ("first","restart_dispatch","restart","stop","ready"):
            put("cycle." + key, [r[key] for r in data["cycles"]])
        put("edits32", [r["ms"] for r in data["edits"]])


def stats(samples):
    s = sorted(samples)
    return dict(n=len(s), median=round(median(s),4), p95=s[ceil(.95*len(s))-1], worst=s[-1])


def compare(a, b):
    left, right = stats(a), stats(b)
    assert left["n"] == right["n"]
    delta = {k:round(right[k]-left[k],4) for k in ("median","p95","worst")}
    pct = {k:round(100*v/left[k],2) if left[k] else None for k,v in delta.items()}
    return dict(installed=left, candidate=right, delta_ms=delta, percent=pct)


def report(trials):
    groups = defaultdict(lambda: [[], []])
    for trial in trials:
        def put(name, series):
            groups[name][int(trial["candidate"])].append(series)
        collect(trial["job"], trial["values"], put)
    result = {}
    for name, batches in sorted(groups.items()):
        first = [[row[0] for row in series] for series in batches]
        warm = [[v for row in series for v in row[1:]] for series in batches]
        entry = dict(first_ms=first, first=compare(*first))
        if warm[0]:
            entry["warm"] = compare(*warm)
        result[name] = entry
    return result


if __name__ == "__main__":
    print(json.dumps(report(json.loads(Path(sys.argv[1]).read_bytes())),indent=2))
