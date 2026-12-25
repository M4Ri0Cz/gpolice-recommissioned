#!/usr/bin/python3
"""Run one GPed verifier with isolated settings and record shared-input hashes and mtimes."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("output",type=Path,help="private evidence directory")
parser.add_argument("command",nargs=argparse.REMAINDER)
args=parser.parse_args()
if not args.command:parser.error("a verification command is required")
dest=args.output.resolve();dest.mkdir(parents=True,exist_ok=True)
home=dest/"guard-home";cfg=home/"config";cfg.mkdir(parents=True,exist_ok=True)
pc=Path(os.environ.get("GPED_GP1_ROOT",Path(__file__).resolve().parents[2] / "gp1")).resolve()
refs=json.loads((root/"verification/evidence/2026-12-02-gped-authoring.json").read_text())
def snapshot():
    paths={*map(Path,refs["sources"]), *map(Path,refs["native_sources"]), *Path("editor").glob("*.py"),
           *Path("verification").glob("gped-*.py"),*Path("verification").glob("gped-*.cpp"),
           Path("build/woj-native-mission"),Path("build32/woj-native-mission"),Path("build/libwoj-mission.a"),
           Path("config/GPoliceWOJ.ini"),pc/"build/gpolice-native",pc/"local/original-v2.gpn",
           Path("build/libgped-preview.so"),pc/"config/GPoliceNative.ini",pc/"local/oem-disc/RES.RDI"}
    paths.update(Path("native/mission")/name for name in ("session.cpp","session.hpp","scenario.cpp","scenario.hpp","flight.hpp",
                 "gped_preview.cpp","graphics.cpp","graphics.hpp","render.hpp","world.hpp","world.cpp","render.cpp","hud.cpp","world_assets.py","space_assets.py","collision_assets.py",
                 "collision_debris.cpp","steering_assets.py","hierarchy_assets.py"))
    result={}
    for path in sorted(paths):
        with (root/path).open("rb") as f:
            result[str(path)]=[os.fstat(f.fileno()).st_mtime_ns,hashlib.file_digest(f,"sha256").hexdigest()]
    return result
os.chdir(root)
env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(cfg),XDG_DATA_HOME=str(home/"data"),XDG_CACHE_HOME=str(home/"cache"),
         XDG_STATE_HOME=str(home/"state"),WOJ_CONFIG=str(cfg/"private.ini"),GPED_GP1_ROOT=str(pc),GPED_NO_SETTINGS="1",
         PYTHONDONTWRITEBYTECODE="1",SDL_AUDIODRIVER="dummy",LIBGL_ALWAYS_SOFTWARE="1")
for key in ("DISPLAY","WAYLAND_DISPLAY","DBUS_SESSION_BUS_ADDRESS","SESSION_MANAGER"):env.pop(key,None)
before=snapshot();start=time.time_ns()
with (dest/"stdout.log").open("w") as log:
    code=subprocess.run(args.command,env=env,stdout=log,stderr=subprocess.STDOUT).returncode
after=snapshot()
changes=[key for key in sorted(before.keys()|after.keys()) if before.get(key)!=after.get(key)]
(dest/"guard.json").write_text(json.dumps(dict(argv=args.command,start_ns=start,end_ns=time.time_ns(),before=before,after=after,changes=changes,code=code),indent=2))
print(dest.name,"exit",code,"changed",changes,flush=True)
raise SystemExit(code or (3 if changes else 0))
