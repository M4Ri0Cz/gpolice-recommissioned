#!/usr/bin/python3
"""Check installed editor files, clean media lookup and the private Applications entry."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time
from zipfile import ZipFile

ROOT=Path(__file__).resolve().parents[1]
MAPS=("urban-clearance","gate-watch","orbital-formation","relay-shift","outer-beacon")


def run(*args,**kwargs):
    return subprocess.run(args,check=True,text=True,capture_output=True,**kwargs).stdout.strip()


def desktop(dest):
    import gi
    gi.require_version("Gio","2.0")
    from gi.repository import Gio
    entry=Gio.DesktopAppInfo.new("gped.desktop")
    assert entry and Path(entry.get_filename())==dest/"home/share/applications/gped.desktop"
    icon=dest/"home/share/icons/hicolor/256x256/apps/gped.png"
    assert entry.get_string("Icon")==str(icon)
    assert icon.read_bytes()==(dest/"Installed GPed/assets/icons/gped.png").read_bytes()
    project=dest/"Installed GPed/examples/gped/gate-watch.gped"
    assert entry.launch([Gio.File.new_for_path(str(project))],None)
    limit=time.monotonic()+40
    while time.monotonic()<limit:
        found=subprocess.run(["xdotool","search","--onlyvisible","--name","^Gate Watch — GPed$"],
                             text=True,capture_output=True)
        if found.returncode==0:break
        time.sleep(.15)
    else:raise RuntimeError("The installed desktop launcher did not open Gate Watch")
    win=found.stdout.splitlines()[-1];time.sleep(.5)
    run("import","-window",win,str(dest/"applications-launch.png"))
    print(run("xprop","-id",win,"WM_CLASS","WM_NAME"))


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("archive",type=Path);ap.add_argument("--output",type=Path,required=True)
    ap.add_argument("--desktop",action="store_true",help=argparse.SUPPRESS)
    a=ap.parse_args();dest=a.output.resolve();archive=a.archive.resolve()
    if a.desktop:
        desktop(dest);return
    dest.mkdir(parents=True,exist_ok=False);installed=dest/"Installed GPed"
    with ZipFile(archive) as z:
        assert z.testzip() is None
        names = z.namelist()
        members = len(names)
        expected_ui = {f".local/ui/menu-scenes-v1/{n}.bin" for n in (18, 272, 273, 274, 1273)}
        expected_ui.update(f".local/ui/loading-v1-e725877a0cfd46a7/{n}.bin" for n in range(12, 17))
        expected_ui.update((".local/ui/loading-emblem-v1/7.bin", ".local/ui/dispatch-room-v1/motion.bin"))
        assert members == len(set(names)), "Duplicate archive member"
        assert {name for name in names if name.startswith(".local/")} == expected_ui, "Unexpected private file list"
        manifest = z.read("tools/release-ui.sha256").decode().splitlines()
        assert {line.split(maxsplit=1)[1] for line in manifest} == expected_ui, "Incomplete artwork checksums"
    run("unzip","-q",str(archive),"-d",str(installed))
    artwork = run("sha256sum", "-c", "tools/release-ui.sha256", cwd=installed)
    home=dest/"home";config=home/"config";runtime=home/"runtime"
    (config/"gped").mkdir(parents=True);runtime.mkdir(mode=0o700)
    sys.path[:0]=[str(ROOT/"editor"),str(ROOT)]
    from media import PC_ROOT,PC_DATA,CUE
    (config/"gped/libraries.json").write_text(json.dumps(dict(gp1_root=str(PC_ROOT),
           gp1_data=str(PC_DATA),gp2_cue=str(CUE),gp2_binary=str(installed/"build/woj-native-mission"))))
    env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(config),XDG_STATE_HOME=str(home/"state"),
             XDG_CACHE_HOME=str(home/"cache"),XDG_DATA_HOME=str(home/"share"),XDG_RUNTIME_DIR=str(runtime),
             SDL_AUDIODRIVER="dummy",GDK_BACKEND="x11",WOJ_CONFIG=str(config/"game.ini"),
             LIBGL_ALWAYS_SOFTWARE="1",NO_AT_BRIDGE="1")
    for key in ("DISPLAY","WAYLAND_DISPLAY","DBUS_SESSION_BUS_ADDRESS","SESSION_MANAGER","GPED_NO_SETTINGS",
                "GPED_GP1_ROOT","GPED_GP1_DATA","WOJ_CUE","WOJ_NATIVE_BINARY"):env.pop(key,None)
    with archive.open("rb") as f:digest=hashlib.file_digest(f,"sha256").hexdigest()
    result=dict(members=members,crc="all passed",archive_sha256=digest,artwork=artwork.splitlines(),checks=[])
    for name in MAPS:
        result["checks"].append(run("./GPed","--check",f"examples/gped/{name}.gped",cwd=installed,env=env))
    result["build"]=run("./GPed","examples/gped/gate-watch.gped","--build",str(dest/"native-build"),cwd=installed,env=env)
    result["installer"]=run(sys.executable,"tools/install-app-shortcut.py",cwd=installed,env=env)
    assert not (home/"share/applications/gpolice-maps.desktop").exists()
    for name in ("gped","gpolice-woj"):
        run("desktop-file-validate",str(home/f"share/applications/{name}.desktop"),env=env)
    result["desktop"]=run("xvfb-run","-a","-s","-screen 0 1600x1000x24 -nolisten tcp","dbus-run-session","--",
             sys.executable,str(Path(__file__).resolve()),str(archive),"--output",str(dest),"--desktop",env=env,timeout=120)
    (dest/"report.json").write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result,indent=2))


if __name__=="__main__":main()
