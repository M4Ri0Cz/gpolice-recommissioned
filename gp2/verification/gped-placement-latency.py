"""Workshop click to first composite, plus an exact history and recovery round trip."""
from copy import deepcopy
import importlib.util
import gc
import os
import sys
from pathlib import Path

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)

from project import load, save
from build import linked_assets
from PySide6.QtCore import QEvent

w = a.open_map("motorway-workshop")
w.show_views("Four", "plan")
if "--fixed" in sys.argv:
    # Match the scene comparison dimensions across toolbar changes.
    for pane in (w.perspective, w.map):
        pane.setFixedSize(460, 260)
    a.pump(6)
w.select("player")
w.focus()
v = w.perspective
plan = w.map
plan.setFocus()
a.pump(6)
original = deepcopy(w.p)
swaps = []
frames = []
paint = v.paintGL


def painted():
    paint()
    frames.append(a.clock())


v.paintGL = painted
v.frameSwapped.connect(lambda: swaps.append(a.clock()))


# Optional diagnostic run. Time the original calls, including the real
# durable write. Never combine these samples with the normal latency series.
history_trace = sys.argv[1:] == ["--history"]
storage = history_trace or sys.argv[1:] == ["--storage"]
detail = {}


def watch(obj, key):
    call = getattr(obj, key)

    def measure(*args, **kw):
        start = a.clock()
        result = call(*args, **kw)
        if history_trace:
            if key=="refresh_markers":
                detail["reprojected"]=result
            detail[key+"_calls"] = detail.get(key+"_calls",0)+1
        detail[key] = round(detail.get(key, 0) + a.elapsed(start), 3)
        return result

    setattr(obj, key, measure)


if history_trace:
    started = {}
    def collect(phase, info):
        generation = info["generation"]
        if phase=="start":
            started[generation]=a.clock()
        elif generation in started:
            detail["gc_ms"]=round(detail.get("gc_ms",0)+a.elapsed(started.pop(generation)),3)
    gc.callbacks.append(collect)
    for obj,name in ((w,"sync_regions"),(w,"refresh_list"),(w,"inspector"),(w,"update_commands"),
                     (w,"rebuild_scene"),(w,"redraw"),(plan,"draw"),(v,"scene_pass"),
                     (v,"paintGL"),(v,"update"),(v,"refresh_markers"),(v,"cancel_input"),
                     (os,"replace")):
        watch(obj,name)
if storage:
    watch(os, "fsync")
    watch(w, "prepare_change")
    watch(w, "refresh")
    if hasattr(w, "rapid"):
        from placement import Proposal
        watch(Proposal, "candidate")


def timed(action):
    if storage:
        detail.clear()
    t = a.clock()
    action()
    handler = a.elapsed(t)
    a.wait(lambda: a.paints.get(plan, 0) >= t and swaps and swaps[-1] >= a.paints[plan], 5)
    end = next(s for s in swaps if s >= a.paints[plan])
    return dict(handler=handler, visible=round(1000*(end-t),3),
                frames=sum(t <= f <= end for f in frames), **detail)


def history(redo):
    plan.setFocus()
    return timed(lambda: w.history_action(redo))


def recovery():
    assert load(w.recovery.folder / "unsaved.gped") == w.p


out = {}
for tool, table, n in (("Waypoint", "objects", 12), ("Scenery", "props", 6), ("Lamp", "lamps", 6)):
    if tool == "Scenery":
        if hasattr(w, "rapid"):
            w.rapid.pick(tool, "gp1/story/1/7936")
        else:
            w.asset = "gp1/story/1/7936"
            w.set_tool(tool)
    else:
        w.set_tool(tool)
    plan.setFocus()
    a.pump(6)
    x,y = a.centre(plan)
    rows = []
    before = deepcopy(w.p)
    assert w.tool == tool and not w.history
    for i in range(n):
        pos = x+26+i*3, y-(i%3)*4
        a.mouse(plan,QEvent.MouseMove,pos)
        a.pump(3)
        row = timed(lambda: a.click(plan,pos))
        assert w.tool == tool and len(w.history) == i+1, w.statusBar().currentMessage()
        assert len(w.p[table]) == len(before.get(table,{}))+i+1
        obj = w.p[table][w.selected]
        if tool == "Scenery":
            assert obj["asset"] == "gp1/story/1/7936"
        if tool == "Lamp":
            assert obj["radius"] == 16384 and obj["colour"] == 32767
        row["pose"] = [obj[k] for k in "xyz"]
        recovery()
        rows.append(row)
    after = deepcopy(w.p)
    linked_assets(after)
    dest = a.home / (tool+".gped")
    save(dest, after)
    assert load(dest) == after and not v.failure
    undos, redos = [], []
    for i in range(n):
        undos.append(history(False))
        assert len(w.history) == n-i-1
        if w.history:
            recovery()
    assert w.p == original and not w.dirty() and not w.recovery.folder
    for i in range(n):
        redos.append(history(True))
        assert len(w.history) == i+1
        recovery()
    assert w.p == after and not w.future
    for i in range(n):
        w.undo(False)
    assert w.p == original and not w.history and not w.dirty() and not w.recovery.folder
    a.pump(4)
    out[tool] = dict(add=rows, undo=undos, redo=redos)
    print(tool, a.distribution([r["visible"] for r in rows]))
w.close()
if history_trace:
    gc.callbacks.remove(collect)
a.dump("history" if history_trace else "storage" if storage else "latency",out)
