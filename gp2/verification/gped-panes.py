"""Exercise retained viewport moves in a private profile. Run via gped-tools-private.sh panes."""

import importlib.util
from itertools import permutations
import json
from pathlib import Path
import sys

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)

from PySide6.QtCore import Qt, QEvent
from authoring import VIEWS
from qt_workspace import workspace_settings

standard = tuple(VIEWS)
diagonal = ("front", "plan", "side", "3d")
saved = a.home / "panes.json"
reopen = "--reopen" in sys.argv
if not reopen:
    assert not workspace_settings().contains("last/panes")
w = a.open_map("motorway-workshop", 1420, 840)
drag = w.pane_drag
context = w.perspective.context()
dpr = w.devicePixelRatioF()


def check(order):
    a.pump(6)
    assert w.pane_order == order
    visible = w.visible_keys()
    assert set(visible) == {k for k, v in w.views.items() if v.isVisible()}
    assert all(r.count() == 2 for r in w.rows)
    widgets = [r.widget(i) for r in w.rows for i in range(2) if r.widget(i).isVisible()]
    assert widgets == [w.frames[k] for k in visible]
    if w.mode == "Four":
        assert visible == order
        for i, k in enumerate(order):
            frame = w.frames[k]
            assert frame.parentWidget() == w.rows[i//2]
            assert frame.width() > 0 and frame.height() > 0 and not a.short(w.view_titles[k])
    assert w.perspective.context() is context and context.isValid() and not w.perspective.failure
    assert not any(v.drawing_error for v in [w.map, *w.elevations.values()])
    assert not drag.hint.isVisible() and drag.handle is None


def positions():
    return [pane.sizes() for pane in (w.split, *w.rows)]


def same_sizes(expect):
    for actual, old in zip(positions(), expect):
        assert abs(actual[0] - old[0] * sum(actual)/sum(old)) <= 2, (positions(), expect)


def point(widget):
    return widget.mapToGlobal(widget.rect().center())


def start(handle, dest):
    a.mouse(handle, QEvent.MouseButtonPress, a.centre(handle), a.L, a.L)
    pos = handle.mapFromGlobal(point(dest)).toTuple()
    a.mouse(handle, QEvent.MouseMove, pos, held=a.L)
    a.pump()
    return pos


def drop(source, dest):
    a.pump(6)
    handle = w.view_titles[source]
    pos = start(handle, w.views[dest])
    assert drag.hint.isVisible() and drag.target == dest, (drag.handle, drag.target, pos, positions())
    a.mouse(handle, QEvent.MouseButtonRelease, pos, a.L)
    a.pump()


def pointer_swap(handle, dest):
    # XTest routes actual server events through Qt's implicit press grab on Xvfb.
    from Xlib import display, X
    from Xlib.ext import xtest
    con = display.Display()

    def move(widget):
        p = point(widget)
        xtest.fake_input(con, X.MotionNotify, x=round(dpr*p.x()), y=round(dpr*p.y()))
        con.sync()
        a.pump(5)

    try:
        move(handle)
        xtest.fake_input(con, X.ButtonPress, 1)
        con.sync()
        a.wait(lambda: drag.handle is handle, 3)
        move(w.views[dest])
        a.wait(lambda: drag.hint.isVisible(), 3)
        assert drag.target == dest and w.pane_order == standard
        a.screenshot(w, "pane-target")
    finally:
        xtest.fake_input(con, X.ButtonRelease, 1)
        con.sync()
        con.close()
    a.wait(lambda: drag.handle is None, 3)


if reopen:
    expected = json.loads(saved.read_text())
    check(diagonal)
    assert w.active == "3d" and w.mode == "Four"
    same_sizes(expected["splits"])
    a.screenshot(w, "pane-reopened")
    print("Second process restored order, active pane and divider ratios", w.layout_spec())
    w.default_layout()
    check(standard)
    w.restore_layout("layouts/Custom")
    check(diagonal)
    same_sizes(expected["splits"])
    print("Named workspace and Reset passed")
    for mode in ("Pair", "Single"):
        w.show_views("Pair", "side")
        if mode == "Single":
            w.maximise("side")
        a.pump()
        assert w.close()
        w = a.open_map("motorway-workshop", 1420, 840)
        assert w.mode == mode and w.active == "side" and w.pane_order == diagonal
        if mode == "Single":
            w.maximise("side")
        assert w.visible_keys() == ("front", "side")
        w.show_views("Four", "3d")
        a.pump(6)
        context = w.perspective.context()
        drag = w.pane_drag
        check(diagonal)
        same_sizes(expected["splits"])
    assert w.close()
    print("Pair and maximised workspace both restored the underlying custom grid")
    sys.exit()

check(standard)
w.select("player")
w.focus()
w.rapid.pick("Scenery", "gp1/story/1/7936")
w.depths["front"].setCurrentIndex(2)
w.depths["side"].setCurrentIndex(1)
w.map.zoom *= 1.125
a.pump(8)
for pane, sizes in zip((w.split, *w.rows), ([55, 45], [63, 37], [42, 58])):
    pane.setSizes([10*x for x in sizes])
a.pump(6)
sizes = positions()
initial = a.deepcopy((w.p, w.history, w.future, w.selection, w.tool, w.rapid.source("Scenery")))
pose = w.camera.snapshot()
print("Initial layout", dpr, w.layout_spec())
if a.app.platformName() == "xcb":
    pointer_swap(w.view_titles["3d"], "front")
else:
    drop("3d", "front")
check(diagonal)
assert w.active == "3d"
same_sizes(sizes)
assert pose == w.camera.snapshot(), (pose, w.camera.snapshot())
assert [w.views[k].slice_width for k in ("side", "front")] == [8192, 32768]
assert initial == (w.p, w.history, w.future, w.selection, w.tool, w.rapid.source("Scenery"))
a.screenshot(w, "pane-swap")
print("Diagonal drop retained live GL, source, tool, camera, zoom, selection, slices and history")
w.save_layout("layouts/Custom")

for cancel in ("escape", "outside", "same", "deactivate", "grab"):
    handle = w.view_titles["side"]
    pos = start(handle, w.views["plan"])
    assert drag.hint.isVisible()
    if cancel == "escape":
        a.key(w.perspective, Qt.Key_Escape)
    elif cancel == "deactivate":
        a.app.sendEvent(w, QEvent(QEvent.WindowDeactivate))
    elif cancel == "grab":
        a.app.sendEvent(handle, QEvent(QEvent.UngrabMouse))
    else:
        dest = w.views["side"] if cancel == "same" else w.tabs
        pos = handle.mapFromGlobal(point(dest)).toTuple()
        a.mouse(handle, QEvent.MouseMove, pos, held=a.L)
    assert not drag.hint.isVisible()
    a.mouse(handle, QEvent.MouseButtonRelease, pos, a.L)
    check(diagonal)
    assert w.active == "3d" and w.tool == "Scenery"

for key in ("front", "plan", "side", "3d"):
    a.click(w.view_titles[key])
    assert w.active == key
    check(diagonal)
handle = w.view_titles["side"]
a.mouse(handle, QEvent.MouseButtonPress, a.centre(handle), a.L, a.L)
offset = (handle.rect().center() + a.QPoint(1, 0)).toTuple()
a.mouse(handle, QEvent.MouseMove, offset, held=a.L)
assert not drag.dragging
a.mouse(handle, QEvent.MouseButtonRelease, offset, a.L)
assert w.active == "side"
a.click(w.view_titles["3d"])
w.next_view()
assert w.active == "front"
w.maximise("front")
w.next_view()
assert w.mode == "Single" and w.active == "plan"
w.maximise("plan")
check(diagonal)
same_sizes(sizes)
w.show_views("Pair", "plan")
check(diagonal)
assert w.visible_keys() == ("plan", "3d")
drop("3d", "plan")
check(("front", "3d", "side", "plan"))
w.show_views("Pair", "side")
assert w.visible_keys() == ("front", "side")
drop("side", "front")
check(("side", "3d", "front", "plan"))
w.show_views("Four", "3d")
check(("side", "3d", "front", "plan"))
same_sizes(sizes)
print("Cancel paths, click, Next, maximise and both pairs passed")
w.default_layout()
check(standard)
for handle, key in drag.handles.items():
    if handle is w.view_titles[key]:
        continue
    assert handle.width() > 0
    target = "side" if key != "side" else "3d"
    pos = start(handle, w.views[target])
    assert drag.target == target
    a.mouse(handle, QEvent.MouseButtonRelease, pos, a.L)
    assert w.active == key and w.pane_order != standard
    w.swap_panes(key, target)
    check(standard)
for order in permutations(standard):
    w.apply_spec(dict(order=list(order), active="3d", mode="Four"))
    check(order)
    w.show_views("Pair", "side")
    check(order)
    assert w.visible_keys() == tuple(k for k in order if k in ("side", "front"))
    w.show_views("Single", "plan")
    check(order)
    w.show_views("Four", "3d")
    check(order)
for bad in (None, "3d", ["plan"]*4, ["3d", "plan", "side"], ["3d", {}, "side", "front"],
            ["unknown", "3d", "side", "plan"]):
    w.apply_spec(dict(order=diagonal))
    w.apply_spec(dict(order=bad, active=[], splits=None) if bad is not None else {})
    check(standard)
print("All four header grips, 24 permutations, old and malformed orders passed")
w.restore_layout("layouts/Custom")
check(diagonal)
same_sizes(sizes)
assert initial == (w.p, w.history, w.future, w.selection, w.tool, w.rapid.source("Scenery"))
assert w.check() and not w.dirty()
a.dump("panes", w.layout_spec())
assert w.close()
print("Saved private workspace", dpr)
