#!/usr/bin/env python3
"""Split a frame log of an alternating surface flight by state and section
(docs/SURFACE-SHADING.md#alternate).

The flight runs with WOJ_SURFACE_ALTERNATE=N and WOJ_SURFACE_TIMERS=1, so the
frame log (--frame-log) has surface_state (1 or 0, the state of the frame drawn),
world_gpu_ms and world_gpu_state (the state of the frame that issued that GPU
result, which arrives a few frames later). For each section of the route and
for all of them together this prints, per state, the count, median and 95th
percentile of the world's GPU time and of draw_ms (the game thread's drawing
time), and the on-minus-off difference of each. A null run (WOJ_SURFACE=off
with the alternation set) draws the same program in both states; its
differences show the method's resolution.

  surface-timing.py FRAMES.csv [...] [--sections bench|NAME:FROM:TO,...] [--skip N] [--json]

Sections are PAL field ranges. `bench` (the default) is the Back on Patrol
benchmark flight, verification/t43/bench-patrol.pad: city-turn 300-900,
city-ahead 900-1300, sky 1325-1825, ground 1875-2275, forward 2300-2800.
--skip drops the first N rows after each change of state, in case a switch
costs a frame (default 0)."""
import argparse
import csv
import json
import statistics
import sys

BENCH = [("city-turn", 300, 900), ("city-ahead", 900, 1300), ("sky", 1325, 1825),
         ("ground", 1875, 2275), ("forward", 2300, 2800)]


def percentile(values, p):
    v = sorted(values)
    if not v:
        return None
    k = (len(v) - 1) * p / 100
    lo = int(k)
    hi = min(lo + 1, len(v) - 1)
    return v[lo] + (v[hi] - v[lo]) * (k - lo)


def summary(values):
    if not values:
        return None
    return {"n": len(values), "median": round(statistics.median(values), 4), "p95": round(percentile(values, 95), 4)}


def sections(spec):
    if spec == "bench":
        return BENCH
    out = []
    for part in spec.split(","):
        name, a, b = part.split(":")
        out.append((name, int(a), int(b)))
    return out


def analyse(path, parts, skip):
    rows = list(csv.DictReader(open(path, newline="")))
    if not rows or "surface_state" not in rows[0]:
        raise SystemExit(f"{path}: no surface_state column; fly with WOJ_SURFACE_ALTERNATE set")
    timed = "world_gpu_ms" in rows[0]
    previous, since = None, 0
    kept = []
    for r in rows:
        if r.get("screen") != "flight":
            continue
        state = r["surface_state"]
        since = since + 1 if state == previous else 0
        previous = state
        if since >= skip:
            kept.append(r)
    out = {}
    for name, a, b in parts + [("all", None, None)]:
        sel = [r for r in kept if (a is None and any(x <= int(r["field"]) + 1 < y for _, x, y in parts)) or
               (a is not None and a <= int(r["field"]) + 1 < b)]
        res = {}
        for key, state_col, value_col in (("gpu", "world_gpu_state", "world_gpu_ms"), ("draw", "surface_state", "draw_ms")):
            if key == "gpu" and not timed:
                continue
            per = {}
            for s in ("1", "0"):
                per[s] = [float(r[value_col]) for r in sel if r.get(state_col) == s and r.get(value_col)]
            on, off = summary(per["1"]), summary(per["0"])
            res[key] = {"on": on, "off": off}
            if on and off:
                res[key]["difference"] = {"median": round(on["median"] - off["median"], 4), "p95": round(on["p95"] - off["p95"], 4)}
        out[name] = res
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("logs", nargs="+")
    ap.add_argument("--sections", default="bench")
    ap.add_argument("--skip", type=int, default=0)
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    parts = sections(a.sections)
    results = {path: analyse(path, parts, a.skip) for path in a.logs}
    if a.json:
        json.dump(results, sys.stdout, indent=1)
        print()
        return
    for path, res in results.items():
        print(path)
        print(f"  {'section':<11} {'measure':<5} {'on median':>10} {'off median':>10} {'diff':>8} {'on p95':>8} {'off p95':>8} {'diff':>8}  frames on/off")
        for name, r in res.items():
            for key, v in r.items():
                on, off, d = v["on"], v["off"], v.get("difference")
                if not on or not off:
                    continue
                print(f"  {name:<11} {key:<5} {on['median']:>10.4f} {off['median']:>10.4f} {d['median']:>+8.4f} "
                      f"{on['p95']:>8.4f} {off['p95']:>8.4f} {d['p95']:>+8.4f}  {on['n']}/{off['n']}")


if __name__ == "__main__":
    main()
