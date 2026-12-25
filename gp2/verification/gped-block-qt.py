#!/usr/bin/python3
"""Private Qt City editor integration. Use a private display and temporary profile."""
from copy import deepcopy
import os
from pathlib import Path
import sys
import time
import traceback

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"editor"))
from PySide6.QtWidgets import QApplication
from PySide6.QtCore import Qt,QEvent
from PySide6.QtGui import QKeyEvent
from qt_studio import Studio
from project import load,save
from construction import fresh,write
from block_link import preview
from construction import snapshot
from custom_maps import new_map

def wait(fn,seconds=45):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        app.processEvents()
        if fn():return
        time.sleep(.02)
    raise AssertionError(w.statusBar().currentMessage())

def pump():
    end=time.monotonic()+.45
    wait(lambda:time.monotonic()>end)

def fail(*args):
    traceback.print_exception(*args)
    os._exit(1)

sys.excepthook=fail
app=QApplication(["gped-private"])
p=load(ROOT/"examples/gped/motorway-workshop.gped")
w=Studio(p)
w.resize(1050,700)
w.show()
pump()
ui=w.browse("Block")
ui.pick("0/35",inside=True)
wait(lambda:ui.index is not None)
assert len(ui.index.rows)==14193,ui.info.text()
assert not ui.viewer.failure and ui.viewer.subject,ui.viewer.model_error
ui.query.setText("unused")
ui.refresh()
assert sum(map(len,ui.rows))==75
ui.clear()
ui.scope.setCurrentText("Original review")
assert sum(map(len,ui.rows))>0
ui.scope.setCurrentText("All")
ui.filter.setText("5832")
assert ui.parts.topLevelItemCount()==2
ui.mark(["m/8/part/0"])
ui.copy_parts()
ui.paste_parts()
assert len(ui.selected())==1 and ui.selected()[0].startswith("add/")
w.undo(False)
ui.filter.setText("5832")
ui.mark(["m/8/part/0"])
ui.shift(128,0,0)
assert ui.records["m/8/part/0"]["x"]!=ui.records["m/9/part/0"]["x"]
ui.sets.setCurrentText("Matching")
ui.set_selection()
assert len(ui.selected())==2
ui.delete_parts()
assert not ui.parts.topLevelItemCount()
w.undo(False)
assert ui.parts.topLevelItemCount()==2
w.undo(True)
assert not ui.parts.topLevelItemCount()
ui.light()
ui.filter.clear()
p0=deepcopy(w.p)
def press(widget,key,mod=Qt.NoModifier):
    app.sendEvent(widget,QKeyEvent(QEvent.KeyPress,key,mod))
    app.sendEvent(widget,QKeyEvent(QEvent.KeyRelease,key,mod))
assert w.scope=="Contents"
press(w.map,Qt.Key_R)
assert w.p==p0  # A whole cell must not rotate in Contents.
w.enter_scope("Cells")
press(w.map,Qt.Key_R)
assert w.p["cells"]["0/35"][1]==1
press(w.perspective,Qt.Key_R,Qt.ShiftModifier)
assert w.p==p0
for i in range(4):ui.rotate(1)
assert w.p==p0 and p["blocks"]["0/35"]["recipe"]["patches"]=={}
ui.pick("0/27")
ui.pick("0/35",extend=True)
from construction import assembly,check_shelf
group=check_shelf(assembly(w.p,ui.keys,ui.key,"Motorway"))
ui.pick("0/9")
ui.set_pose(*ui.use_prefab(group))
ui.pending=True
ui.show_design()
assert len(ui.ghosts)==2
ui.rotate(1)
assert "0/10" in ui.ghosts
ui.apply()
assert w.p["blocks"]["0/10"]["link"] and w.p["cells"]["0/9"][1]==1
ui.frame()
pump()
ui.back()
ui.joins()
assert ui.issues.topLevelItemCount()
w.undo(False)
assert w.p==p0
ui.pick("0/43")
ui.extend(2)
pump()
assert ui.ghost and ui.key=="0/51" and ui.rows,ui.info.text()
assert w.p==p0
ui.cancel()
ui.pick("0/49")
ui.scope.setCurrentText("All")
ui.query.setText("P-M1/22")
ui.refresh()
ui.best()
pump()
assert ui.design["source"]=="P-M1/22" and ui.ghost,ui.info.text()
press(w.map,Qt.Key_R)
assert not ui.conflicts,ui.info.text()
press(w.map,Qt.Key_Return)
assert w.p["cells"]["0/49"][1]==1
ui.pick("0/41")
ui.tabs.setCurrentIndex(2)
ui.path=[(0,4),(3,4),(3,7)]
ui.stroke_preview()
ui.accept_stroke()
assert len(w.p["blocks"]["0/41"]["recipe"]["patches"])==7
pump()
assert not any(a.drawing_error for a in (w.map,*w.elevations.values())),w.statusBar().currentMessage()
assert not w.perspective.failure and not ui.viewer.failure,ui.viewer.failure
dest=Path.home()/"workshop-test.gped"
save(dest,w.p)
assert load(dest)==w.p
assert w.check(),w.statusBar().currentMessage()
print("4 views, 2 tower halves, light, 4 turns, undo/redo, paired ghost, PC placement, road draw and reopen passed",flush=True)
if "--play" in sys.argv:
    stored=deepcopy(w.p)
    w.play()
    wait(lambda:not w.process or w.surface.window_id and w.debug.data,90)
    assert w.process and w.debug.data,w.statusBar().currentMessage()
    folder=w.run_dir
    w.stop()
    pump()
    assert not folder.exists() and not w.process and w.p==stored and w.game_stack.currentWidget() is w.perspective
    print("Private native City Play and return passed",flush=True)
w.saved=deepcopy(w.p)
w.close()
pump()
