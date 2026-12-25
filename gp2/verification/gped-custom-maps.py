#!/usr/bin/python3
"""Check combined maps against installed local media. Add --flight for native replays."""
import argparse
from copy import deepcopy
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT/"editor"), str(ROOT)]
EXAMPLES = ROOT/"examples/gped"


def rejects(callback, fragment):
    try:
        callback()
    except (ValueError, FileNotFoundError) as exc:
        assert fragment.lower() in str(exc).lower(), str(exc)
    else:
        raise AssertionError("Accepted invalid input related to "+fragment)


def checks(stage, flight):
    from build import linked_assets
    from catalogue import entries
    from custom_maps import (ENVIRONMENTS, check_objectives, hud_layout, new_map,
                              require_games, save_layout, vehicle_model)
    from project import entities, load, save, source, validate
    require_games()
    for variable in ("GPED_GP1_DATA","WOJ_CUE","WOJ_NATIVE_BINARY","GPED_GP1_ROOT"):
        result = subprocess.run([sys.executable,ROOT/"GPed","--check-install"],
            env={**os.environ,variable:str(stage/"missing")}, capture_output=True, text=True)
        assert result.returncode and "GPed:" in result.stderr, result
    city = new_map(width=3, depth=32)
    assert set(entities(city)) == {"player"} and not city["props"] and not city["cells"]
    assert not {"game","category","mission"} & city.keys()
    assert city["districts"][0]["columns"]==3 and city["districts"][0]["rows"]==32
    assert hud_layout()=="Auto"
    orbit = new_map("Orbital")
    assert set(entities(orbit))=={"player"} and orbit["sectors"][0]["source"] is None
    rejects(lambda:new_map(width=2), "columns")
    rejects(lambda:new_map("City",vehicle="Corsair"), "vehicle")
    rejects(lambda:new_map("Orbital",vehicle="Havoc"), "vehicle")
    rejects(lambda:validate(dict(city, loadout={"0":100})), "ammunition")
    rejects(lambda:validate(dict(orbit, script="Startup\nwhen jump Easy\n  Transfer Rhino player")), "city vehicle")
    rejects(lambda:validate(dict(city, script="Startup\nwhen jump Easy\n  Transfer Rhino player")), "waypoint")
    rejects(lambda:validate(dict(city, script="Startup\nwhen test Wrecked player 0")), "Wrecked")
    rejects(lambda:validate(dict(city, script="Startup\nwhen test QuickTimeRelative 50 0")), "seconds")
    draft = dict(city,script='objective 1 "Wait"\nStartup\n  MissionAcomplished')
    validate(draft)
    rejects(lambda:linked_assets(draft),"Objective Done")
    mixed = load(EXAMPLES/"relay-shift.gped")
    outer = load(EXAMPLES/"outer-beacon.gped")
    assert any(ref==mixed["props"]["relay"]["asset"] for ref,*_ in entries("SHP",source(mixed)))
    assert {k.game for _,_,k,_ in entries("actor",source(mixed))}=={"gp1","gp2"}
    for environment,names in ENVIRONMENTS.items():
        for name in names:
            p = new_map(environment,vehicle=name)
            save(stage/"copy.gped",p)
            assert load(stage/"copy.gped")==p
            linked_assets(p)
            assert source(p) is source(city if environment=="City" else orbit)
    # Exercise a PC articulated model as well as the scenery in the sample.
    fighter = deepcopy(mixed)
    fighter["objects"]["fighter"]["donor_actor"]="gp1/story/1/obj30"
    validate(fighter)
    linked_assets(fighter)
    for p in (mixed, outer):
        linked_assets(p)
    timer = new_map()
    timer["script"] = '''objective 1 "Wait."
objective 17 "Optional."
Startup
  ObjectiveAvailable 1
  Objective Fail 17
  SetFlag 1
  ActivateEvent watch
  MissionAcomplished
when watch TimeActivated 1 2
  Objective Done 1
'''
    assert check_objectives(timer,source(timer))[0][3].test==(2,[1,4])
    walker = deepcopy(mixed)
    walker["script"] = walker["script"].replace("Transfer Rhino","Transfer Raptor").replace(
        "  Attack fighter player","  ActivateEvent watch\n  MissionAcomplished")
    walker["script"] += '\nobjective 17 "Spot the patrol."\nwhen watch Seen player fighter\n  Objective Done 17\n'
    walker["loadout"] = {"0":95,"2":9}
    linked_assets(walker)
    print("Libraries, references, blank maps, vehicle families, goals and authoring checks passed.",flush=True)
    if not flight:
        return
    for name,p,layout in (("relay",mixed,"Auto"),("orbital",outer,"Auto"),("walker",walker,"Auto"),
                          ("timer",timer,"GP2"),("venom",new_map(vehicle="Venom"),"GP1")):
        save_layout(layout)
        # One package at a time. Imported audio and terrain can be large.
        with tempfile.TemporaryDirectory(prefix=name+"-",dir=stage) as run:
            report = replay(Path(run)/"build",p)
        start = report["start"]
        assert f'model {vehicle_model(p["vehicle"])} hud ' + ("GP2" if name in ("orbital","timer") else "GP1") in start,start
        if name in ("relay","walker"):
            assert "0=1" in start and "0=2 1=1" in report["middle"],report
            assert "result 0" in report["middle"]
            assert ("model 782 hud GP2" if name=="relay" else "model 3483 hud GP2") in report["middle"]
            assert "waypoint -1" not in report["middle"]
            assert "0=2 1=2" in report["last"]
        if name=="walker":
            assert "16=2" in start and "seekers 9" in start
        if name=="timer":
            assert "0=1 16=3" in report["before"] and "0=2 16=3" in report["middle"]
        assert ("result 0" if name=="venom" else "result 1") in report["field"],report
        print(name,"passed",flush=True)


def replay(stage,p):
    from build import compile_project,launch_spec
    compile_project(p,stage)
    pad = stage/"test.pad"
    pad.write_text("run 20 0\nsnap start\nrun 70 1\nsnap before\nrun 45 1\nsnap middle\nrun 100 1\nsnap last\n")
    caps = stage/"caps"
    caps.mkdir()
    cmd,env = launch_spec(p,stage,pad,caps)
    cmd[3:3] = ["--blur-mode","false","--resolution","640x480","--windowed"]
    result = subprocess.run(cmd,env=env,cwd=stage,timeout=180,stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT,text=True)
    if result.returncode:
        raise RuntimeError(result.stdout[-1000:])
    return {row.split()[0]:row for row in result.stdout.splitlines() if " screen " in row and " result " in row}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--flight",action="store_true")
    args = ap.parse_args()
    base = ROOT/".local/gped/verification"
    base.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=base) as folder:
        stage = Path(folder)
        for key in ("HOME","XDG_DATA_HOME","XDG_STATE_HOME","XDG_CONFIG_HOME","XDG_CACHE_HOME"):
            where = stage/key
            where.mkdir()
            os.environ[key]=str(where)
        for key in ("DISPLAY","WAYLAND_DISPLAY","GPED_PLAYTEST_STATE","WOJ_CONFIG"):
            os.environ.pop(key,None)
        os.environ.update(GPED_NO_SETTINGS="1",SDL_VIDEODRIVER="offscreen",SDL_AUDIODRIVER="dummy",
                          LIBGL_ALWAYS_SOFTWARE="1")
        checks(stage,args.flight)


if __name__=="__main__":
    main()
