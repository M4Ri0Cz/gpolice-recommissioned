"""Reproducible Workshop search, row identity, retained browser and history costs."""
from copy import deepcopy
from hashlib import sha256
import importlib.util
import json
from pathlib import Path
import sys

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from PySide6.QtCore import Qt
from project import load
from city_workshop import revision

w=a.open_map("motorway-workshop")
w.show_views("Four","plan")
before=deepcopy(w.p)
out=dict(revision=revision(w.p), cases={}, cold=[], warm=[])
profiling = "--profile" in sys.argv
start=a.clock()
w.commands["Block"].trigger()
ui=w.construction
a.wait(lambda:ui.index is not None,150)
out["index_ms"]=a.elapsed(start)
ui.pick("0/27")
print("Catalogue",out["index_ms"],len(ui.index.rows))
def digest(value):
    return sha256(json.dumps(value,ensure_ascii=False,separators=(",",":")).encode()).hexdigest()

def search():
    ui.open_seams()
    ui.edge.setCurrentIndex(1)
    a.pump(3)
    start=a.clock()
    ui.find_fits()
    dispatch=a.elapsed(start)
    a.pump(4)
    return [dispatch,a.elapsed(start)]

if profiling:
    import cProfile,pstats
    pr=cProfile.Profile()
    pr.enable()
out["cold"]=search()
if profiling:
    pr.disable()
    pstats.Stats(pr).strip_dirs().sort_stats("cumulative").print_stats(32)
assert ui.key=="0/28" and ui.fit_side.currentText()=="West only"
def capture():
    image = ui.viewer.grabFramebuffer()
    assert not image.isNull() and not ui.viewer.failure and ui.viewer.gpu
    return [image.width(),image.height(),sha256(bytes(image.constBits())).hexdigest()]

expected=digest(ui.rows)
out["preview"]=capture()
# Count exact, same-material upload inputs after the timed search. Never
# infer interchangeability from a reused numeric material ID alone.
from assets import first_frame
inputs = set()
viewer = ui.viewer
for kit, material in viewer.tex:
    wtex,htex,rgba = (1,1,b"\xff"*4) if material is None else kit.texture(first_frame(kit,material))
    inputs.add((material,wtex,htex,bytes(rgba)))
out["texture_counts"] = [len(viewer.tex),len(inputs),len({tuple(v) for v in viewer.tex.values()})]
print("Preview texture keys, distinct inputs, uploaded pairs",out["texture_counts"])
assert len(viewer.texture_names()) == 2*out["texture_counts"][2]
assert out["texture_counts"][2] >= len(inputs)
if hasattr(viewer,"block_uploads"):
    assert viewer.block_uploads is None
    assert out["texture_counts"][2] < len(viewer.tex)
del inputs
print("Find fits",out["cold"],len(ui.rows),sum(map(len,ui.rows)))
for i in range(6):
    ui.scope.setCurrentText("All")
    ui.pick("0/27")
    if i == 0:
        a.pump(4)
        out["other_preview"]=capture()
        assert out["preview"] != out["other_preview"]
    out["warm"].append(search())
    assert capture()==out["preview"]
    assert digest(ui.rows)==expected and not w.history
for side in (4,0,1):
    ui.fit_side.setCurrentIndex(side)
    for mode in ("Both","Lanes","Floors","Any evidence"):
        ui.fit_filter.setCurrentText(mode)
        a.pump(3)
        rows=ui.rows
        out["cases"][str(side)+mode]=[len(rows),sum(map(len,rows)),digest(rows),ui.count.text()]
        assert ui.tree.topLevelItemCount()==min(120,len(rows))
        for i,group in enumerate(rows[:120]):
            item=ui.tree.topLevelItem(i)
            assert tuple(item.data(0,Qt.UserRole))==group[0][0]
            if len(group)>1:
                item.setExpanded(True)
                assert item.childCount()==len(group)-1
                for j,(pose,desc) in enumerate(group[1:]):
                    child=item.child(j)
                    assert tuple(child.data(0,Qt.UserRole))==pose and child.text(1)==desc
                item.setExpanded(False)
                break
ui.fit_side.setCurrentIndex(4)
ui.fit_filter.setCurrentText("Both")
ui.every.setChecked(True)
ui.exits.setText("W")
ui.query.setText("W-M1")
ui.delay.stop()
ui.refresh()
assert any(pose==("W-M1/37",0,0) for g in ui.rows for pose,_ in g)
out["cases"]["query"]=digest(ui.rows)
ui.clear()
ui.delay.stop()
ui.fit_side.setCurrentIndex(4)
ui.fit_filter.setCurrentText("Both")
ui.refresh()
assert expected==digest(ui.rows)
assert w.p==before and not w.history
print("Search variants and expanded owner identities passed")
# Keep Recommended open. A normal object stamp must never dismiss or replace the browser.
out["retained"] = {}
for tool in ("Waypoint", "Scenery", "Lamp"):
    if tool=="Scenery":
        w.rapid.pick(tool, "gp1/story/1/7936")
    else:
        w.set_tool(tool)
    series = out["retained"][tool] = dict(stamps=[], history=[], poses=[])
    plan=w.map
    w.select("player")
    w.focus()
    plan.setFocus()
    a.pump(5)
    x,y=a.centre(plan)
    states=[deepcopy(w.p)]
    selections=[w.selection]
    for i in range(3):
        t=a.clock()
        a.click(plan,(x+26+3*i,y))
        a.pump(2)
        series["stamps"].append(a.elapsed(t))
        selections.append(w.selection)
        states.append(deepcopy(w.p))
        series["poses"].append([w.scene[w.selected][axis] for axis in "xyz"])
        assert digest(ui.rows)==expected
        assert len(w.history)==i+1 and ui.key=="0/28" and not ui.pending
        assert load(w.recovery.folder/"unsaved.gped")==w.p
    last=deepcopy(w.p)
    # Recovery must be durable before *either* stack can move.
    def refuse(redo):
        from unittest.mock import patch
        def state():
            return w.p, tuple(w.history), tuple(w.future), w.selection
        initial=deepcopy(state())
        with patch.object(w.recovery, "write", side_effect=OSError("test write blocked")) as blocked:
            w.history_action(redo)
            assert blocked.called and state()==initial
            assert "Recovery failed" in w.statusBar().currentMessage()
        if w.history:
            assert load(w.recovery.folder/"unsaved.gped")==w.p
        else:
            assert not w.recovery.folder

    refuse(False)
    for redo in (False,True,False):
        for i in range(3):
            t=a.clock()
            w.history_action(redo)
            a.pump(2)
            series["history"].append(a.elapsed(t))
            j=len(w.history)
            assert w.p==states[j] and w.selection==selections[j]
            if j:
                assert load(w.recovery.folder/"unsaved.gped")==w.p
            assert digest(ui.rows)==expected and ui.key=="0/28" and not ui.pending
        assert w.p==(last if redo else before)
        if not redo:
            refuse(True)
    assert not w.dirty() and not w.history and not w.recovery.folder
    assert digest(ui.rows)==expected and not w.perspective.failure
    print(tool,"retained results",series["stamps"],series["history"])
# Same extra workload for both builds, after the historical comparisons.
from block_library import Index
out["reload_ms"]=[]
out["recommended"]=[]
for _ in range(4):
    t=a.clock()
    again=Index().build()
    out["reload_ms"].append(a.elapsed(t))
    assert again.fingerprints==ui.index.fingerprints
    del again
w.commands["Block"].trigger()
ui.tabs.setCurrentIndex(0)
ui.pick("0/28")
for _ in range(7):
    ui.scope.setCurrentText("All")
    a.pump(3)
    t=a.clock()
    ui.scope.setCurrentText("Recommended")
    dispatch=a.elapsed(t)
    a.pump(4)
    out["recommended"].append([dispatch,a.elapsed(t)])
    assert ui.rows and not w.history
a.dump("city-speed",out)
w.close()
