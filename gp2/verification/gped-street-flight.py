"""Bounded cockpit pairs for checked City extensions. Run via gped-tools-private.sh."""
from pathlib import Path
from copy import deepcopy
import runpy
import sys
import subprocess
import tempfile
from threading import Event
import numpy as np

check = runpy.run_path(str(Path(__file__).with_name("gped-surface-placement.py")))
a, space = check["a"], check["space"]
from project import load, save
from build import compile_project, launch_spec
from city_fits import prove, touching
from construction import fresh, write
from block_library import Index

out = dict(routes={}, samples={})
index = Index().build()

def add(p, key, pose):
    rows = prove(p,index,key,touching(p,key),pose,Event())
    out["samples"][key] = [pose,rows]
    write(p,key,fresh(pose[0]),*pose[1:])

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
    assert variant["script"]==stock["script"] and variant["districts"]==stock["districts"]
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
        a.dump("street-flight",out)



stock = load(a.maps/"motorway-workshop.gped")
changed = deepcopy(stock)
add(changed,"0/25",("P-M1/22",1,0))
save(a.home/"west.gped",changed)
if sys.argv[1]=="street-inner":
    for name,height,dz,yaw in (("inside-high",11500,-12288,16384),
            ("inside-low",6000,-12288,16384),("inside-turn",6000,-22000,15800)):
        controls={0:0,20:1,310:0x200}
        if name=="inside-turn":
            controls.update({145:0x81,155:1,170:0x41,180:1})
        pair(name,"west",(3644696,height,4128768+dz,yaw),fields,controls)
    sys.exit(0)

for name,dx,height,dz,yaw in (("west-high",-410000,11500,-12288,16384),
        ("west-low",-410000,6000,-12288,16384), ("return-low",-60000,6000,-12288,49152),
        ("return-high",-60000,11500,-12288,49152), ("oblique",-410000,6000,-22000,15800),
        ("upper-north",12288,45500,190000,32768), ("upper-south",12288,45500,-190000,0)):
    controls = {0:0,20:1,310:0x200}
    if name=="oblique":
        controls.update({145:0x81,155:1,170:0x41,180:1})
    pair(name,"west",(3997696+dx,height,4128768+dz,yaw),fields,controls)

# Two receiving lamps in this v2 example are half a grid step off packed v3.
stock = load(a.maps/"blackout-run.gped")
for light in stock["lamps"].values():
    light["z"] -= light["z"]%128
write(stock,"0/26",fresh("W-M1/36"),3,0)
add(stock,"0/20",("P-M1/22",0,0))
changed = deepcopy(stock)
add(changed,"0/14",("P-M1/22",0,0))
save(a.home/"gate.gped",changed)
for name,start in (("gate-low",(4009984,6000,3932160,0)),
                   ("gate-high",(4009984,22288,3932160,0)),
                   ("gate-reverse",(4009984,6000,4260000,32768))):
    pair(name,"gate",start,fields,{0:0,20:1,310:0x200})
