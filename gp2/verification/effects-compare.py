#!/usr/bin/env python3
"""Fly one input sequence with [Graphics] Effects = original, low and medium and
keep PPM stills of each, for docs/WEAPON-EFFECTS.md#checking.

Run from gp2 after ./build.sh --native:

  python3 -B verification/effects-compare.py --output .local/effects-check \\
      --mission 1 --campaign-pad verification/campaign/story-01.pad \\
      --until 9300 --snap 9256,9262,9281

--campaign-pad cuts a recorded campaign pad at --until fields and adds a still
at each --snap field; --pad takes a pad as it is (with its own snap lines).
--binary flies another build of the game, for example a copy of an earlier
build kept under .local, so its stills can be compared byte for byte.
Every run has a private HOME, XDG folders, save folder and configuration (a
copy of config/GPoliceWOJ.ini), offscreen video and dummy audio, so the
player's own settings and cards are never read or changed.
"""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "native/mission")]


def cut_pad(source, until, snaps):
    """The run lines of a recorded pad up to field `until`, with a snap at each field in `snaps`."""
    out, field = [], 0
    for line in Path(source).read_text().splitlines():
        words = line.split("#")[0].split()
        if not words or words[0] != "run":
            continue
        count, mask = int(words[1]), words[2]
        while count > 0 and field < until:
            later = [s for s in snaps if s > field]
            step = min(count, (later[0] - field) if later else count, until - field)
            out.append(f"run {step} {mask}")
            field += step
            count -= step
            if field in snaps:
                out.append(f"snap f{field}")
        if field >= until:
            break
    return "\n".join(out) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--mission", type=int, default=1)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--pad", type=Path)
    source.add_argument("--campaign-pad", type=Path)
    parser.add_argument("--until", type=int, help="with --campaign-pad: the last field flown")
    parser.add_argument("--snap", default="", help="with --campaign-pad: comma-separated fields to keep stills of")
    parser.add_argument("--modes", default="original,low,medium")
    parser.add_argument("--resolution", default="960x720")
    parser.add_argument("--frame-rate", default="original")
    parser.add_argument("--blur-mode", default="off")
    parser.add_argument("--gamma", default="normal")
    parser.add_argument("--anti-aliasing", help="for example msaa4, to check Medium's multisampled depth copy")
    parser.add_argument("--binary", type=Path, default=ROOT / "build/woj-native-mission",
                        help="the game to fly, for example a copy of an earlier build to compare stills with")
    args = parser.parse_args()

    from import_mission import prepare
    from pal_disc import DEFAULT_CUE

    if args.pad:
        pad_text = args.pad.read_text()
    else:
        if args.until is None:
            parser.error("--campaign-pad needs --until")
        snaps = sorted(int(s) for s in args.snap.split(",") if s)
        pad_text = cut_pad(args.campaign_pad, args.until, snaps)
    out = args.output.resolve()
    assets = prepare(Path(os.environ.get("WOJ_CUE", DEFAULT_CUE)), ROOT / ".local/native-mission", "story", args.mission)
    template = (ROOT / "config/GPoliceWOJ.ini").read_text()
    failed = False
    for mode in args.modes.split(","):
        run = out / mode
        if run.exists():
            shutil.rmtree(run)
        run.mkdir(parents=True)
        env = dict(os.environ)
        for var, name in {"HOME": "home", "XDG_CONFIG_HOME": "config", "XDG_DATA_HOME": "data",
                          "XDG_STATE_HOME": "state", "XDG_CACHE_HOME": "cache", "XDG_RUNTIME_DIR": "runtime",
                          "WOJ_SAVE_DIR": "cards"}.items():
            (run / name).mkdir(mode=0o700)
            env[var] = str(run / name)
        config = run / "GPoliceWOJ.ini"
        config.write_text(template)
        env.update(WOJ_CONFIG=str(config), SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy",
                   SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0000/0x0000")
        for key in ("DISPLAY", "WAYLAND_DISPLAY"):
            env.pop(key, None)
        pad = run / "flight.pad"
        pad.write_text(pad_text)
        caps = run / "caps"
        caps.mkdir()
        command = [str(args.binary.resolve()), "--config", str(config), "--windowed",
                   "--resolution", args.resolution, "--effects", mode, "--frame-rate", args.frame_rate,
                   "--gamma", args.gamma, "--show-fps", "false", "--blur-mode", args.blur_mode,
                   *(["--anti-aliasing", args.anti_aliasing] if args.anti_aliasing else []),
                   str(assets), "flight", str(pad), str(caps)]
        result = subprocess.run(command, env=env, capture_output=True, text=True, timeout=2400)
        (run / "stdout.txt").write_text(result.stdout)
        (run / "stderr.txt").write_text(result.stderr)
        notes = [line for line in result.stderr.splitlines() if line.startswith("[graphics] Effects")]
        print(mode, "exit", result.returncode, notes)
        failed |= result.returncode != 0
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
