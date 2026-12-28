import argparse
import ctypes as C
from ctypes import wintypes as W
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import time

parser=argparse.ArgumentParser()
parser.add_argument("qt",type=Path)
parser.add_argument("deps",type=Path)
parser.add_argument("scratch",type=Path)
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(args.qt.resolve()),str(args.deps.resolve()),str(root/"editor")]
from PySide6.QtCore import Qt
from PySide6.QtWidgets import QApplication
from PIL import Image
from shiboken6 import delete
import players
from portable import Folder
from project import load
from qt_studio import Studio,resolve
from qt_stills import Review
from project_storage import digest
from custom_maps import new_map
from road_routes import CHECKER, drive, prove
from threading import Event

app=QApplication(["GPed E3 verification"])
app.setApplicationName("GPed")
folder=args.scratch.resolve()
sample=root/"examples/gped"
roles={}
for role,name in (("gp1","relay-gp1.gped"),("gp2","relay-gp2.gped"),("custom","relay-shift.gped")):
    p=load(sample/name)
    route=players.select(p)
    assert route.role==role
    roles[role]={"binary":str(route.build.path),"sha256":route.build.digest,"preview":route.build.preview,"stills":route.build.stills}
assert roles["custom"]["stills"]==1 and roles["custom"]["preview"]==0
assert players.select(new_map(environment="Orbital")).role=="custom"
def reject(action):
    try:
        action()
    except ValueError:
        return
    raise AssertionError("Invalid routing input was accepted")
reject(lambda: players.check_machine(io.BytesIO(b"MZ"+b"\0"*62),"x86_64"))
wrong=Path(roles["gp2"]["binary"])
reject(lambda: players._probe("custom",wrong,players.stamp(wrong),"x86_64"))
(folder/"wrong.ini").write_bytes((root/"config/GPoliceWOJ.ini").read_bytes())
cmd=[roles["custom"]["binary"],"--config",str(folder/"wrong.ini"),
     str(folder/"mission"),"flight","",""]
invalid=subprocess.run(cmd,capture_output=True,timeout=10)
assert invalid.returncode==1 and b"private GPed mission" in invalid.stderr, (invalid.returncode, invalid.stderr)

print("Real capability routing:",json.dumps(roles),flush=True)
city=new_map(width=8,depth=8)
route_errors=[]
for variant in range(6):
    try:
        road=prove(city,["0/25","0/29"],"Motorway",variant,Event())
        break
    except ValueError as exc:
        route_errors.append(str(exc))
else:
    raise AssertionError(route_errors)
assert road["drives"]>0 and road["samples"]>0
# Reuse the valid journey on the empty city: the native road driver must refuse it.
reject(lambda: drive(city,road["requests"],Event()))
print("Production route checker drives/samples:",road["drives"],road["samples"],flush=True)


p=load(sample/"relay-shift.gped")
project=Folder.create(folder/"Projekt-\u97f3","Windows E3",p,"Mise-\u017e.gped")
manifest=project.root/"project.gpedproject"
studio=Studio(*resolve(None,manifest))
studio.setAttribute(Qt.WidgetAttribute.WA_DontShowOnScreen)
studio.resize(1152,768)
studio.show()
issues=[]
studio.error=lambda message:issues.append(str(message))

def until(done, seconds=100):
    end=time.monotonic()+seconds
    while not done() and time.monotonic()<end:
        app.processEvents()
        if issues:
            raise RuntimeError(issues[-1])
        time.sleep(.025)
    assert done(), "Timed out waiting for the owned editor operation"

# Real PNG -> asynchronous Qt Review -> normal publish -> persisted sidecar.
source=folder/"Still-\u97f3.png"
img=Image.new("RGBA",(24,16),(50,110,220,255))
img.putpixel((0,0),(255,0,0,255))
img.save(source)
before=source.read_bytes()
review=Review(studio.projects,source)
review.setAttribute(Qt.WidgetAttribute.WA_DontShowOnScreen)
review.show()
until(lambda: review.result is not None,25)
assert review.commit.isEnabled()
review.publish()
saved=Folder(manifest)
assert len(saved.doc["sources"])==1
entry=saved.doc["sources"][0]
assert entry["meta"]["sha256"]==digest(before)==digest(source.read_bytes())
assert entry["meta"]["settings"]["stills"]==1
assert (saved.root/entry["path"]).read_bytes()==before
assert (saved.root/(entry["path"]+".gpedmeta")).is_file()
review.close()
delete(review)
app.processEvents()
print("Stills Qt Review and actual portable import PASS",flush=True)

# Match only a native window whose process descends from the exact QProcess.
system=Path(os.environ["SystemRoot"])/"System32"
powershell=system/"WindowsPowerShell/v1.0/powershell.exe"
user=C.WinDLL("user32",use_last_error=True)
enum=C.WINFUNCTYPE(W.BOOL,W.HWND,W.LPARAM)
user.EnumWindows.argtypes=(enum,W.LPARAM)
user.GetWindowThreadProcessId.argtypes=(W.HWND,C.POINTER(W.DWORD))
user.PostMessageW.argtypes=(W.HWND,W.UINT,W.WPARAM,W.LPARAM)
user.IsWindowVisible.argtypes=(W.HWND,)
user.GetWindow.argtypes=(W.HWND,W.UINT)
user.GetWindow.restype=W.HWND

def processes():
    command="[Console]::OutputEncoding=[Text.Encoding]::UTF8; Get-CimInstance Win32_Process | Select-Object ProcessId,ParentProcessId,Name | ConvertTo-Json -Compress"
    return json.loads(subprocess.check_output([powershell,"-NoProfile","-Command",command],encoding="utf-8",timeout=12))

def descendants(owner):
    rows=processes()
    todo={owner}
    found=[]
    while todo:
        children=[row for row in rows if row["ParentProcessId"] in todo and row not in found]
        found.extend(children)
        todo={row["ProcessId"] for row in children}
    return found

def player_window(owner,name):
    matches={row["ProcessId"] for row in descendants(owner) if row["Name"].lower()==name}
    found=[]
    @enum
    def visit(hwnd,_):
        pid=W.DWORD()
        user.GetWindowThreadProcessId(hwnd,C.byref(pid))
        if pid.value in matches and not user.GetWindow(hwnd,4):
            found.append((hwnd,pid.value))
        return True
    user.EnumWindows(visit,0)
    return found[0] if found else None

runs=[]
for role,stop in (("custom",False),("custom",True),("gp2",False),("gp1",False)):
    if role!="custom":
        assert studio.open_path(sample/f"relay-{role}.gped")
    app.processEvents()
    assert studio.play_action.shortcut().toString()=="F5"
    studio.play_action.trigger()
    until(lambda: studio.process is not None and studio.process.processId()!=0,12)
    owner=studio.process.processId()
    run=studio.run_dir
    try:
        until(lambda: (run/"built").exists() or studio.process is None)
        assert studio.process is not None,issues
        result=[]
        def ready():
            if studio.process is None:return True
            if (found:=player_window(owner,Path(roles[role]["binary"]).name.lower())):
                result.append(found)
                return True
            return False
        until(ready,60)
        assert result,issues
        hwnd,pid=result[0]
        assert studio.external
        if role!="gp1":
            assert not user.IsWindowVisible(hwnd)
        if role=="custom" and not stop:
            malformed=subprocess.run([CHECKER,run/"run/mission"],input=b"0 -1 1\n",
                                     capture_output=True,timeout=8)
            assert malformed.returncode==3
        owned=descendants(owner)
        (folder/f"play-{role}-{stop}.log").write_bytes(studio.logfile.read_bytes())
        if stop:
            studio.stop()
        else:
            assert user.PostMessageW(hwnd,0x0010,0,0)
        until(lambda: studio.process is None,15)
        assert not run.exists() and not studio.running
        active={row["ProcessId"] for row in processes()}
        assert owner not in active and not active.intersection(row["ProcessId"] for row in owned)
        runs.append({"role":role,"stop":stop,"owner":owner,"player":pid,"closed":True,"standalone":True})
        print("F5 native window and return PASS",runs[-1],flush=True)
    finally:
        if studio.process:studio.stop()
assert studio.close()
delete(studio)
app.processEvents()
(folder/"result.json").write_text(json.dumps({"routing":roles,"stills":entry,"route":{"drives":road["drives"],"samples":road["samples"]},"f5":runs},indent=2),encoding="utf-8")
