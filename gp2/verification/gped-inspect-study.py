"""Bounded Motorway approach and reverse controls for gped-tools-private.sh inspect-study."""
import importlib.util
from pathlib import Path
import sys
import shutil
import subprocess
import tempfile

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from build import compile_project, launch_spec
from project import load

outcomes = {}
cases = (
        ("west", -190000, 11500, -12288, 16384),
        ("east", 190000, 11500, -12288, 49152),
        ("east-turn", 190000, 11500, -12288, 49152),
        ("west-shift", -190000, 11500, -22528, 16384),
        ("east-short", 140000, 11500, -12288, 49152),
        ("north", -12288, 45500, 190000, 32768),
        ("south", -12288, 45500, -190000, 0))
if sys.argv[1] == "inspect-deck":
    # The P1 high routes passed alongside the upper mesh. Fly over it too.
    cases = (("north-deck", 12288, 45500, 190000, 32768),
             ("south-deck", 12288, 45500, -190000, 0),
             ("west-low", -190000, 6000, -12288, 16384))
for name, dx, height, dz, yaw in cases:
    project = load(a.maps/"motorway-workshop.gped")
    project["objects"]["player"].update(x=3997696+dx, y=height, z=4128768+dz, yaw=yaw)
    # Each replay explicitly caps both fields and saved frames. The short
    # return repeats the early-brake P1 control.
    points = [20, 70, 120, 145, 170, 195, 220, 245, 251, 270, 295, 310, 345, 395, 445, 526, 580, 635]
    brake = 251 if name == "east-short" else 310
    inputs = {0:0, 20:1, brake:0x200}
    if name == "east-turn":
        inputs.update({220:0x81, 230:1, 245:0x41, 255:1})
    route = []
    last = bits = 0
    for field in sorted(set(points) | set(inputs)):
        if field > last:
            route.append(f"run {field-last} {bits:x}")
        if field in points:
            route.append(f"snap t{field}")
        last, bits = field, inputs.get(field, bits)
    pad = a.home/(name+".pad")
    pad.write_text("\n".join(route)+"\n")
    with tempfile.TemporaryDirectory(dir=a.home) as tmp:
        stage = Path(tmp)/"stage"
        assert shutil.disk_usage(a.home).free > 27_000_000_000
        compile_project(project, stage)
        frames = Path(tmp)/"frames"
        frames.mkdir()
        cmd, env = launch_spec(project, stage, pad, frames)
        cmd[3:3] = ["--resolution","640x480","--windowed","--blur-mode","false"]
        env.update(SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy")
        for key in ("DISPLAY","WAYLAND_DISPLAY"):
            env.pop(key, None)
        assert shutil.disk_usage(a.home).free > 27_000_000_000
        run = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=100, check=True)
        rows = [s.split(" waypoint ")[0] for s in run.stdout.splitlines() if " field " in s and " screen " in s]
        assert len(rows) == len(points)
        outcomes[name] = rows
        print(name, rows[11], rows[-1])
        subprocess.run(["montage", *(frames/(s.split()[0]+".ppm") for s in rows),
                        "-tile","3x6","-geometry","320x240+1+1",a.home/(name+".jpg")],check=True)
        a.dump("approach", outcomes)
