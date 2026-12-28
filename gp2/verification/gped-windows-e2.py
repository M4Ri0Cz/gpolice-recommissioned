import argparse
from pathlib import Path
import sys
import runpy
parser=argparse.ArgumentParser()
parser.add_argument("qt",type=Path)
parser.add_argument("deps",type=Path)
parser.add_argument("scratch",type=Path)
parser.add_argument("--launch",type=Path,help="Open this project through the normal GPed entry")
a=parser.parse_args()
root=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(a.qt.resolve()),str(a.deps.resolve()),str(root/"editor")]
if a.launch:
    sys.argv=[str(root/"GPed"),"--ui","qt",str(a.launch.resolve())]
    runpy.run_path(str(root/"GPed"),run_name="__main__")
    sys.exit(0)

from PySide6.QtCore import Qt, QTimer
from PySide6.QtWidgets import QApplication
from project import load
from portable import Folder
from qt_studio import Studio, resolve
from custom_maps import require_games
from shiboken6 import delete
import json

app=QApplication(["GPed"])
app.setApplicationName("GPed")
require_games(editor=True,editing=True)
a.scratch.mkdir(parents=True,exist_ok=True)
model=load(root/"examples/gped/relay-gp2.gped")
folder=Folder.create(a.scratch/"Projekt-\u97f3","Windows E2",model, "Mise-\u017e.gped")
path=folder.root/"project.gpedproject"
failures=[]
def exercise():
    try:
        verify_workspace()
    except BaseException as exc:
        failures.append(exc)
    finally:
        app.closeAllWindows() if not failures else None
        app.quit()

def verify_workspace():
    windows=[w for w in app.topLevelWidgets() if isinstance(w,Studio)]
    assert len(windows)==1
    window=windows[0]
    assert window.p==model
    title="E2 verified edit"
    key=next(iter(model["objects"]))
    def edit(p):
        p["title"]=title
        p["objects"][key]["x"]+=2048
    window.change(edit)
    assert window.p["title"]==title
    window.undo(False)
    assert window.p==model
    window.undo(True)
    assert window.p["title"]==title
    assert window.p["objects"][key]["x"]==model["objects"][key]["x"]+2048
    assert window.save_map()
    assert resolve(None,path)[0]["title"]==title
    print("Open, edit, undo, redo, save and persisted reload PASS",flush=True)
    view=window.perspective
    frame=view.grabFramebuffer()
    assert view.isValid() and not view.failure, view.failure
    assert view.preview.library is not None, "Native preview effects DLL was not loaded"
    assert not frame.isNull() and frame.width()>0 and frame.height()>0
    pixels=bytes(frame.constBits())
    assert len(set(pixels))>16, "Map viewport only returned a flat background"
    assert frame.save(str(a.scratch/"preview.png"))
    record={"platform":app.platformName(),"preview":[frame.width(),frame.height()],
            "pixel_byte_values":len(set(pixels)), "graphics":view.context().format().version(),
            "native_preview_target":bool(view.preview.target)}
    assert window.close()
    delete(window)
    app.processEvents()
    reopened=Studio(*resolve(None,path))
    reopened.setAttribute(Qt.WidgetAttribute.WA_DontShowOnScreen)
    reopened.show()
    app.processEvents()
    assert reopened.p["title"]==title
    assert reopened.p["objects"][key]["x"]==model["objects"][key]["x"]+2048
    assert reopened.close()
    delete(reopened)
    app.processEvents()
    record["reopened_title"]=title
    (a.scratch/"result.json").write_text(json.dumps(record,indent=2),encoding="utf-8")
    print(json.dumps(record))

init_studio = Studio.__init__
def init_hidden(self, *args, **kwargs):
    init_studio(self, *args, **kwargs)
    self.setAttribute(Qt.WidgetAttribute.WA_DontShowOnScreen)
    self.resize(1152,768)
Studio.__init__=init_hidden
sys.argv=[str(root/"GPed"),"--ui","qt",str(path)]
QTimer.singleShot(0, exercise)
runpy.run_path(str(root/"GPed"),run_name="__main__")
if failures:
    raise failures[0]
assert (a.scratch/"result.json").is_file(), "Qt did not complete the workspace probe"
