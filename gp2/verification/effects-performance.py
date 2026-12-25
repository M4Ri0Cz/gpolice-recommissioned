#!/usr/bin/env python3
"""Time [Graphics] Effects = original against low on hardware OpenGL.

Flies one recorded campaign pad, cut at --until, with each mode in turn (the
order alternates from lap to lap), uncapped and without V-Sync, with the
frame log and per-part CPU timing on (WOJ_FRAME_PARTS=cpu). Reports the frame
time (mean, 95th and 99th percentile of the gaps between presented frames)
and the time spent issuing the `shots` and `effects` parts, over the whole
flight and over each --window of fields, as the median over the laps.

    python3 -B verification/effects-performance.py --output .local/effects-perf \\
        --mission 1 --campaign-pad verification/campaign/story-01.pad --until 9320 \\
        --window busy:7380-7460 --window close:9240-9320 --window quiet:3000-3400

--baseline PATH also flies each mode with another build of the game (for
example a copy of the build before a change, kept under .local), labelled
MODE-before, alternating with this build's, so the two can be compared under
the same conditions. The city part is reported too: it holds the bullet
holes' and burn marks' soot pass (docs/MARKS-DESIGN.md).

Every run has a private HOME, XDG folders, save folder and a copy of
config/GPoliceWOJ.ini passed with --config; the player's own configuration is
never read. It refuses software OpenGL (llvmpipe, softpipe): run it where the
graphics card is reachable. docs/WEAPON-EFFECTS.md#performance
"""
import argparse
import csv
import json
import math
import os
import signal
import time
from pathlib import Path
import statistics
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "native/mission")]


def cut_pad(source, until):
    out, field = [], 0
    for line in source.read_text().splitlines():
        words = line.split("#")[0].split()
        if words[:2] == ["start", "flight"]:
            out.append("start flight")
        if not words or words[0] != "run":
            continue
        step = min(int(words[1]), until - field)
        if step <= 0:
            break
        out.append(f"run {step} {words[2]}")
        field += step
    return "\n".join(out) + "\n"


def percentile(values, p):
    ordered = sorted(values)
    return ordered[max(0, math.ceil(p * len(ordered)) - 1)]


def summary(rows):
    times = [float(r["present_ms"]) for r in rows]
    gaps = [b - a for a, b in zip(times, times[1:]) if b > a]
    part = lambda name: statistics.fmean(float(r.get(f"part_{name}_ms") or 0) for r in rows)
    return {"frames": len(rows), "mean_ms": statistics.fmean(gaps), "p95_ms": percentile(gaps, .95),
            "p99_ms": percentile(gaps, .99), "draw_ms": statistics.fmean(float(r["draw_ms"]) for r in rows),
            "shots_ms": part("shots"), "effects_ms": part("effects"), "city_ms": part("city")}


def fly(binary, assets, run, pad_text, mode, resolution, until, mission):
    run.mkdir(parents=True)
    env = dict(os.environ)
    env["WOJ_NATIVE_BINARY"] = str(binary)
    for var, name in {"HOME": "home", "XDG_CONFIG_HOME": "config", "XDG_DATA_HOME": "data",
                      "XDG_STATE_HOME": "state", "XDG_CACHE_HOME": "cache", "XDG_RUNTIME_DIR": "runtime",
                      "WOJ_SAVE_DIR": "cards"}.items():
        (run / name).mkdir(mode=0o700)
        env[var] = str(run / name)
    config = run / "GPoliceWOJ.ini"
    config.write_text((ROOT / "config/GPoliceWOJ.ini").read_text())
    env.update(WOJ_CONFIG=str(config), WOJ_FRAME_PARTS="cpu", SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy",
               __GL_SYNC_TO_VBLANK="0", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0000/0x0000")
    for key in ("LIBGL_ALWAYS_SOFTWARE", "DISPLAY", "WAYLAND_DISPLAY", "WOJ_EFFECTS_TRACE"):
        env.pop(key, None)
    inputs = run / "inputs"
    inputs.mkdir()
    (inputs / f"story-{mission:02d}.pad").write_text(pad_text)
    frames = run / "frames.csv"
    # The recorded flight is deployed from the mission's briefing (a virtual
    # controller presses A there) and fed one field at a time by
    # --mission-inputs, which runs eight fields to each drawn frame; it is
    # stopped when the recording ends (SDL takes SIGTERM as quit and
    # flushes the frame log).
    script = run / "deploy.txt"
    script.write_text("".join(f"{f} button a 1\n{f + 4} button a 0\n" for f in range(150, 1350, 150)))
    command = [sys.executable, "-B", str(ROOT / "play"), "--native", "--briefing", "--mission", str(mission), "--config", str(config),
               "--windowed", "--resolution", resolution, "--effects", mode, "--frame-rate", "uncapped",
               "--vsync", "off", "--show-fps", "false", "--blur-mode", "off", "--frame-log", str(frames),
               "--mission-inputs", str(inputs), "--virtual-controller", str(script)]
    stderr = run / "stderr.txt"
    with stderr.open("w") as err, (run / "stdout.txt").open("w") as std:
        proc = subprocess.Popen(command, env=env, stdout=std, stderr=err)
        try:
            deadline = time.monotonic() + until / 50 * 2 + 240
            while time.monotonic() < deadline:
                if proc.poll() is not None:
                    raise RuntimeError(f"{run}: exit {proc.returncode}\n{stderr.read_text()[-1500:]}")
                if "[mission-input] live controls resume" in stderr.read_text():
                    break
                time.sleep(.5)
            else:
                raise RuntimeError(f"{run}: the route did not finish")
            proc.send_signal(signal.SIGTERM)
            proc.wait(timeout=60)
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
    result_err = stderr.read_text()
    driver = next((l for l in result_err.splitlines() if l.startswith("[graphics] OpenGL ")), "")
    if not frames.exists():
        raise RuntimeError(f"{run}: no frame log\n{result_err[-1500:]}")
    if not driver or any(s in driver.lower() for s in ("llvmpipe", "softpipe", "software rasterizer")):
        raise RuntimeError(f"{run}: hardware OpenGL required, got {driver!r}")
    if f"[graphics] Effects: {mode}" not in result_err:
        raise RuntimeError(f"{run}: the Effects setting was not confirmed")
    with frames.open() as stream:
        rows = [r for r in csv.DictReader(stream) if r.get("screen") == "flight" and int(r["field"]) <= until]
    return rows, driver, command


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--mission", type=int, default=1)
    parser.add_argument("--campaign-pad", type=Path, required=True)
    parser.add_argument("--until", type=int, required=True)
    parser.add_argument("--window", action="append", default=[], help="NAME:FIRST-LAST fields")
    parser.add_argument("--repeat", type=int, default=3)
    parser.add_argument("--resolution", default="1920x1080")
    parser.add_argument("--modes", default="original,low")
    parser.add_argument("--baseline", type=Path, help="another build to fly each mode with, as MODE-before")
    args = parser.parse_args()
    out = args.output.resolve()
    if ROOT / ".local" not in out.parents or out.exists() or args.repeat < 1:
        parser.error("Choose a new folder under .local and a positive --repeat.")
    windows = {}
    for item in args.window:
        name, span = item.split(":")
        first, last = (int(v) for v in span.split("-"))
        windows[name] = (first, last)

    from import_mission import prepare
    from pal_disc import DEFAULT_CUE
    binary = (ROOT / "build/woj-native-mission").resolve()
    assets = prepare(Path(os.environ.get("WOJ_CUE", DEFAULT_CUE)), ROOT / ".local/native-mission", "story", args.mission)
    pad_text = cut_pad(args.campaign_pad, args.until)
    # Each flight: its label, the build and the Effects mode.
    flights = [(m, binary, m) for m in args.modes.split(",")]
    if args.baseline:
        if not args.baseline.is_file():
            parser.error(f"No build at {args.baseline}.")
        flights = [f for m in args.modes.split(",") for f in ((f"{m}-before", args.baseline.resolve(), m), (m, binary, m))]
    modes = [label for label, _, _ in flights]
    import hashlib
    result = {"binary_sha256": hashlib.sha256(binary.read_bytes()).hexdigest(), "mission": args.mission,
              "pad": str(args.campaign_pad), "until": args.until, "resolution": args.resolution,
              "windows": windows, "runs": {m: [] for m in modes}}
    if args.baseline:
        result["baseline_sha256"] = hashlib.sha256(args.baseline.resolve().read_bytes()).hexdigest()
    out.mkdir(parents=True)
    for lap in range(args.repeat):
        for mode, build, effects in (flights if lap % 2 == 0 else list(reversed(flights))):
            rows, driver, command = fly(build, assets, out / f"{mode}-{lap}", pad_text, effects, args.resolution, args.until, args.mission)
            sample = {"all": summary(rows), "driver": driver, "command": command}
            for name, (first, last) in windows.items():
                sample[name] = summary([r for r in rows if first <= int(r["field"]) <= last])
            result["runs"][mode].append(sample)
            (out / "results.json").write_text(json.dumps(result, indent=2) + "\n")
            print(f"lap {lap + 1} {mode}: {sample['all']['mean_ms']:.3f} ms mean", flush=True)
    print(f"\n{'window':8} {'mode':14} {'mean':>8} {'p95':>8} {'p99':>8} {'shots':>8} {'effects':>8} {'city':>8}  (ms, median of {args.repeat})")
    for name in ["all", *windows]:
        for mode in modes:
            med = {k: statistics.median(s[name][k] for s in result["runs"][mode])
                   for k in ("mean_ms", "p95_ms", "p99_ms", "shots_ms", "effects_ms", "city_ms")}
            result.setdefault("median", {}).setdefault(name, {})[mode] = med
            print(f"{name:8} {mode:14} {med['mean_ms']:8.3f} {med['p95_ms']:8.3f} {med['p99_ms']:8.3f} "
                  f"{med['shots_ms']:8.3f} {med['effects_ms']:8.3f} {med['city_ms']:8.3f}")
    (out / "results.json").write_text(json.dumps(result, indent=2) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
