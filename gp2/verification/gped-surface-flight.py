"""Compare paired, size-limited native flights on disposable surface placement projects."""
from pathlib import Path
from copy import deepcopy
import runpy
import subprocess
import tempfile

import numpy as np

check = runpy.run_path(str(Path(__file__).with_name("gped-surface-placement.py")))
a, space = check["a"], check["space"]
from project import load
from build import compile_project, launch_spec

w = check["audit"]["open_workshop"]()
check["profile"](w, **{"Graphics.AntiAliasing":"off"})
out = dict(cases={}, routes={})
for name, x, height, z in (("roof",-27000,110000,34800),("upper-prop",5900,85000,-9600),
                           ("lower-prop",5900,16384,-9600),("ground-prop",-53000,18500,33500),
                           ("slope",-175793,110000,31835),("cue",-158372,95000,-38100)):
    check["exercise"](w,out,name,"Scenery",(x,height,z),(x,0,z),28569 if name=="cue" else 12994,
                      512 if name=="slope" else 0,26 if x < -65536 else 27,
                      "gp2/story/1/5832" if name=="cue" else "gp1/story/1/7936")
w.close()
stock = load(a.maps/"motorway-workshop.gped")
fields = (20,70,120,145,170,195,220,245,251,270,295,310,345,395,445,526,580,635)


def pair(name, file, player, points, controls):
    path = a.home/(name+".pad")
    route = []
    last = bits = 0
    for t in sorted(set(points)|set(controls)):
        if t>last:
            route.append(f"run {t-last} {bits:x}")
        if t in points:
            route.append(f"snap t{t}")
        last,bits = t,controls.get(t,bits)
    assert len(points)<=18 and last<=635
    path.write_text("\n".join(route)+"\n")
    variant = load(a.home/(file+".gped"))
    assert dict(variant,props={})==stock
    pair = out["routes"][name] = dict(start=player,pad=route,variation=file)
    with tempfile.TemporaryDirectory(dir=a.home) as tmp:
        paths = []
        for tag,src in (("stock", stock),("placed",variant)):
            project = deepcopy(src)
            project["objects"]["player"].update(zip(("x","y","z","yaw"),player))
            stage = Path(tmp)/tag
            space()
            mission = compile_project(project,stage)
            frames = stage/"frames"
            frames.mkdir()
            cmd,env = launch_spec(project, stage, path, frames)
            cmd[3:3] = ["--resolution","640x480","--windowed","--blur-mode","false"]
            env.update(SDL_VIDEODRIVER="offscreen",SDL_AUDIODRIVER="dummy")
            for key in ("DISPLAY","WAYLAND_DISPLAY"):
                env.pop(key,None)
            space()
            run = subprocess.run(cmd,env=env,capture_output=True,text=True,timeout=100,check=True)
            rows = [s.split(" waypoint ")[0] for s in run.stdout.splitlines() if " field " in s and " screen " in s]
            assert len(rows)==len(points)
            pair[tag]=rows
            paths.append([frames/(s.split()[0]+".ppm") for s in rows])
        def pixels(p):
            data = p.read_bytes()
            assert data.startswith(b"P6") and len(data)<930000
            return np.frombuffer(data[-640*480*3:],np.uint8).reshape(480,640,3)
        counts = []
        for left,right in zip(*paths):
            diff = np.max(np.abs(pixels(left).astype("i2")-pixels(right)),axis=2)
            counts.append([int((diff>1).sum()),int(diff.max())])
        pair.update(changed=counts,sameTrace=pair["stock"]==pair["placed"])
        print(name, pair["sameTrace"],counts)
        subprocess.run(["montage",*(p for step in zip(*paths) for p in step),
                        "-tile","4x","-geometry","256x192+1+1",a.home/(name+".jpg")],check=True)
        a.dump("paired-flight",out)


for name,dx,height,dz,yaw in (("west",-190000,11500,-12288,16384),("west-low",-190000,6000,-12288,16384),
                             ("east",190000,11500,-12288,49152),("east-turn",190000,11500,-12288,49152),
                             ("north-deck",12288,45500,190000,32768)):
    controls = {0:0,20:1,310:0x200}
    if name=="east-turn":
        controls.update({220:0x81,230:1,245:0x41,255:1})
    pair(name,"cue",(3997696+dx,height,4128768+dz,yaw),fields,controls)
for name in ("roof","upper-prop","lower-prop","ground-prop","slope"):
    x,y,z = out["cases"][name]["preview"]
    pair(name,name,(x-46000,y,z,16384),(20,50),{0:0})
