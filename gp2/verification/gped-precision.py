#!/usr/bin/python3
"""Milestone 3. Run via gped-tools-private.sh precision or precision-wayland."""
from copy import deepcopy
from hashlib import sha256
import importlib.util
import json
from pathlib import Path
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)

from PySide6.QtCore import Qt, QEvent, QPointF
from PySide6.QtWidgets import QLineEdit, QDialog, QFileDialog
from build import compile_project
from precision import Transform, displacement, solve_screen, rotate, EDIT
from project import load
from recovery import directory
from qt_precision import access
from qt_handles import Handles

press, move, release = QEvent.MouseButtonPress, QEvent.MouseMove, QEvent.MouseButtonRelease
out = {"platform": a.app.platformName(), "digests": {}, "handles": {}, "checks": []}


def digest(obj):
    return sha256(json.dumps(obj, sort_keys=True).encode()).hexdigest()


def state(w, name=None):
    data = [w.p, w.history, w.future, w.script.toPlainText(), w.dirty(), w.saved,
            [sha256(f.read_bytes()).hexdigest() for f in sorted(directory().glob("*/unsaved.gped"))]]
    if name:
        out["digests"][name] = [digest(w.p), digest(data), len(w.history), len(w.future)]
    return digest(data)


def focus(v):
    v.setFocus()
    a.pump(4)
    if not v.hasFocus():
        v.window().activateWindow()
        a.pump(4)
    if not v.hasFocus():
        a.app.setActiveWindow(v.window())
        v.setFocus()
        a.pump(4)
        out["syntheticActivation"] = True
    assert v.hasFocus(), a.app.focusWidget()


def maths():
    for start, direction, expected in [(13000, 1, 14336), (13000, -1, 12288),
                                       (-13000, -1, -14336), (-13000, 1, -12288)]:
        assert start+displacement(start, direction*2048, 2048, True) == expected
        assert displacement(start, direction*2048, 2048, False) == direction*2048
        assert displacement(start, 0, 2048, True) == 0
    assert rotate(4, 9, 16384) == (9, -4)
    for vectors in [[(0, 0)], [(1, 0), (1, .01)]]:
        try:
            solve_screen(vectors, 1, 2)
        except ValueError as exc:
            assert "Front" in str(exc)
        else:
            raise AssertionError("End-on handle accepted")
    assert solve_screen([(2, 0), (1, 3)], 7, 3) == (3, 1)
    pose = dict(x=-19, y=45, z=89, yaw=16384)
    t = Transform("Move", {"a":pose}, "a", (-19,45,89), local=True)
    assert t.solve({"x":2048}, drag=True)[0]["a"] == {"z":89-2048}
    for yaw in (0, 1, 65535, 23456):
        pose["yaw"] = yaw
        t = Transform("Rotate", {"a":pose}, "a", (-19,45,89))
        for d in (-90, 90, -450, 450):
            assert t.solve({"yaw": d})[0]["a"]["yaw"] == (yaw + d//90*16384) % 65536
        assert not t.solve({"yaw": 360})[0]["a"]
    out["checks"].append("signed Grid and Delta, local axes, wrap, singular and oblique bases")


def start(v, handle):
    focus(v)
    handles = Handles(v)
    assert handle in handles.points, (v.view_key, handle, handles.points)
    pos = handles.points[handle].toTuple()
    assert handles.hit(QPointF(*pos)) == handle, (pos, handle, handles.points)
    a.mouse(v, press, pos, a.L, a.L)
    assert v.sequence and v.sequence.mode == "handle", v.sequence
    return pos


def drag(v, handle="y", dx=0, dy=-16):
    x, y = start(v, handle)
    end = (x+dx, y+dy)
    a.mouse(v, move, end, held=a.L)
    a.pump()
    return end


def enter(w, axis, value, commit=True):
    p = w.precision
    field = p.fields[axis]
    field.setText(str(value))
    field.textEdited.emit(str(value))
    if commit:
        p.apply()


def measure(w, v, handle, x_step, y_step):
    swaps = []
    def swap():
        swaps.append(a.clock())
    w.perspective.frameSwapped.connect(swap)
    try:
        initial = state(w)
        target = v.markers if v.view_key == "3d" else v.indicator
        target.view_key = "feedback"  # Audit.notify timestamps the actual overlay paint.
        x, y = start(v, handle)
        samples, handling, paint = [], [], []
        for i in range(31):
            point = x+x_step*(i+12), y+y_step*(i+12)
            t = a.clock()
            a.mouse(v, move, point, held=a.L)
            handling.append(a.elapsed(t))
            assert w.precision.operation and not w.precision.failure, w.precision.message
            a.wait(lambda: a.paints.get(target, 0) >= t and swaps and swaps[-1] >= a.paints[target], 5)
            paint.append(round((a.paints[target]-t)*1000, 3))
            samples.append(round((next(s for s in swaps if s >= a.paints[target])-t)*1000, 3))
        a.key(v, Qt.Key_Escape)
        a.mouse(v, release, point, a.L)
        assert state(w) == initial and not w.precision.operation
        name = v.view_key + "-" + handle
        out["handles"][name] = dict(first=samples[0], warm=samples[1:], handler_samples=handling,
                                    paint_samples=paint, handler=a.distribution(handling[1:]),
                                    paint=a.distribution(paint[1:]), summary=a.distribution(samples[1:]))
        print(name, out["handles"][name]["summary"])
    finally:
        w.perspective.frameSwapped.disconnect(swap)
        del target.view_key


def play(w):
    v = w.perspective
    w.show_views("Four", "3d")
    focus(v)
    before = state(w)
    pose = w.camera.snapshot()
    t = a.clock()
    a.key(v, Qt.Key_F5)
    try:
        assert w.process
        a.wait(lambda: not w.process or w.surface.window_id)
        out["embedMs"] = a.elapsed(t)
        a.wait(lambda: not w.process or w.debug.data)
        assert w.process and w.debug.data
        out["liveMs"] = a.elapsed(t)
        t = a.clock()
        if w.surface.bridge:
            a.key(w.surface, Qt.Key_Escape, Qt.ControlModifier)
        else:
            from Xlib import X, XK
            from Xlib.ext import xtest
            con = w.surface.connection
            w.surface.window_id.set_input_focus(X.RevertToParent, X.CurrentTime)
            for ev, sym in ((X.KeyPress, "Control_L"), (X.KeyPress, "Escape"),
                            (X.KeyRelease, "Escape"), (X.KeyRelease, "Control_L")):
                xtest.fake_input(con, ev, con.keysym_to_keycode(XK.string_to_keysym(sym)))
            con.sync()
        a.wait(lambda: not w.process, 15)
        out["returnMs"] = a.elapsed(t)
    finally:
        w.stop()
    a.pump()
    assert state(w) == before and pose == w.camera.snapshot()
    out["checks"].append("edited Gate Watch F5, live state and Ctrl+Esc")


def lamp():
    w = a.open_map("gate-watch")
    w.regions_box.setCurrentIndex(1)
    w.select("beacon")
    w.show_views("Four", "front")
    w.focus()
    v = w.views["front"]
    focus(v)
    a.key(v, Qt.Key_2)
    a.pump(6)
    assert w.tool == "Move" and w.commands["Move"].isChecked()
    p = w.precision
    assert p.base.primary == "beacon"
    assert not w.commands["Rotate"].isEnabled()
    # Verify one detent even when the fitted view has <10 px per grid step.
    v.zoom = .003
    end = drag(v, dy=-max(4, a.QApplication.startDragDistance()))
    assert p.changes == {"beacon":{"y":15048}}, p.message
    a.key(v, Qt.Key_Escape)
    a.mouse(v, release, end, a.L)
    v.zoom = 16/2048
    v.update()
    a.pump()
    pose = w.camera.snapshot()
    original = deepcopy(w.p)
    clean = state(w, "start")
    end = drag(v)
    assert p.changes == {"beacon":{"y":15048}}, p.message
    a.screenshot(w, "precision-front")
    assert state(w, "preview") == clean
    a.key(v, Qt.Key_Escape)
    a.mouse(v, release, end, a.L)
    assert not p.operation and state(w, "cancel") == clean
    p.options.grid = True
    w.inspector()
    end = drag(v)
    assert p.changes == {"beacon":{"y":14336}}, p.message
    a.mouse(v, press, end, a.R, a.R | a.L)
    a.mouse(v, release, end, a.R, a.L)
    a.mouse(v, release, end, a.L)
    assert state(w) == clean and not p.operation
    p.options.grid = False
    w.inspector()
    for cause in ("focus", "capture", "hidden", "lock", "modal", "revision", "tab", "play"):
        end = drag(v)
        if cause == "focus":
            focus(w.map)
        elif cause == "capture":
            a.app.sendEvent(v, QEvent(QEvent.UngrabMouse))
        elif cause == "hidden":
            w.show_views("Single", "plan")
            w.show_views("Four", "front")
        elif cause == "lock":
            w.layer_toggle("Lamps", True, True)
            w.layer_toggle("Lamps", False, True)
        elif cause == "modal":
            dialog = QDialog(w)
            dialog.setModal(True)
            dialog.show()
            a.pump()
            dialog.close()
            w.activateWindow()
        elif cause == "revision":
            w.p = deepcopy(w.p)
        elif cause == "tab":
            w.add_document(load(a.maps/"relay-shift.gped"))
            w.tabs.setCurrentIndex(0)
            assert w.tool == "Move"
        else:
            w.set_playing(True)
            w.set_playing(False)
        a.mouse(v, release, end, a.L)
        assert state(w) == clean and not p.operation, cause
        w.inspector()
        a.pump()
    print("Interruption traces passed")
    w.focus()
    v.zoom = 16/2048
    a.pump()
    pose = w.camera.snapshot()
    end = drag(v)
    a.mouse(v, release, end, a.L)
    expected = deepcopy(original)
    expected["lamps"]["beacon"]["y"] = 15048
    assert w.p == expected and len(w.history) == 1 and w.camera.snapshot() == pose, p.message
    assert "Move" in w.undo_action.text()
    moved = state(w, "moved")
    a.key(v, Qt.Key_4)
    a.pump()
    assert w.tool == "Resize"
    for value in (0, 65536, "bad"):
        enter(w, "radius", value)
        assert state(w) == moved, value
    for value in (1, 65535):
        enter(w, "radius", value, False)
        assert not p.failure and p.changes["beacon"]["radius"] == value
        p.discard()
    with patch("qt_precision.validate", side_effect=ValueError("fixture invalid")):
        enter(w, "radius", 32768)
    assert state(w) == moved
    with patch("project.os.replace", side_effect=OSError("simulated full disk")):
        enter(w, "radius", 32768)
    assert state(w) == moved and "Recovery failed" in w.statusBar().currentMessage()
    p.discard()
    a.pump()
    end = drag(v, "radius", dx=34, dy=0)
    assert p.changes == {"beacon":{"radius":32768}}, p.message
    a.mouse(v, release, end, a.L)
    final = deepcopy(expected)
    final["lamps"]["beacon"]["radius"] = 32768
    assert w.p == final and len(w.history) == 2
    resized = state(w, "resized")
    with patch.object(w.recovery, "write", side_effect=OSError("simulated full disk")):
        w.undo(False)
    assert state(w) == resized
    w.select("relay")
    w.undo(False)
    assert w.p == expected and w.selection == ("beacon",)
    state(w, "undoResize")
    w.undo(False)
    assert w.p == original and w.camera.snapshot() == pose
    state(w, "undoMove")
    w.undo(True)
    w.undo(True)
    assert w.p == final and state(w, "redo") == resized
    print("Handle, recovery and history checks passed")
    w.undo(False)
    w.undo(False)
    w.set_tool("Move")
    enter(w, "y", "+2048")
    assert w.p == expected
    w.undo(False)
    p.options.absolute["Move"] = True
    w.inspector()
    enter(w, "y", 15048)
    assert w.p == expected
    enter(w, "y", 15048)
    assert len(w.history) == 1
    w.set_tool("Resize")
    enter(w, "radius", 32768)
    assert w.p == final and len(w.history) == 2
    state(w, "numeric")
    bad = dict(w.p, script="InvalidCommand")
    try:
        compile_project(bad, a.home/"broken")
    except (ValueError, FileNotFoundError) as exc:
        out["failedBuild"] = str(exc).replace(str(a.home), "~")[:140]
    else:
        raise AssertionError("Invalid script built")
    assert state(w) == resized
    w.undo(False)
    assert w.p == expected
    w.undo(True)
    assert w.p == final
    file = a.home/"lamp.gped"
    with patch.object(QFileDialog, "getSaveFileName", return_value=(str(file), "")):
        assert w.save_map(True)
    assert load(file) == final
    out["checks"].append("Gate Watch Delta/Grid cancel, movement, radius, undo, redo, recovery, numeric and Save As")
    w.close()
    w = a.Studio(load(file), file)
    w.show()
    w.activateWindow()
    a.pump(8)
    assert w.p == final and w.check()
    state(w, "reopened")
    play(w)
    w.regions_box.setCurrentIndex(1)
    w.select("beacon")
    w.set_tool("Move")
    w.show_views("Four", "front")
    w.focus()
    a.pump(6)
    w.snaps.setCurrentIndex(0)
    w.views["front"].zoom = .005
    for key, handle in (("front","y"), ("side","y"), ("plan","x"), ("3d","y")):
        v = w.views[key]
        assert not Handles(v).hit(QPointF(-1, -1))
        measure(w, v, handle, int(handle == "x"), -int(handle == "y"))
    w.set_tool("Resize")
    measure(w, w.views["front"], "radius", 1, 0)
    w.close()


def groups():
    w = a.open_map("relay-shift")
    w.default_layout()
    w.select("relay")
    w.focus()
    v = w.map
    focus(v)
    original = deepcopy(w.p)
    # A private one-unit yaw must survive untouched Apply and unrelated changes.
    w.change(lambda doc: doc["props"]["relay"].update(yaw=1))
    a.click(a.btn(w.props, "Apply properties"))
    assert w.scene["relay"]["yaw"] == 1 and len(w.history) == 1
    field = next(f for f in w.props.widget().findChildren(QLineEdit) if f.accessibleName() == "Name")
    field.setText("Private yaw test")
    a.click(a.btn(w.props, "Apply properties"))
    assert w.scene["relay"]["yaw"] == 1 and len(w.history) == 2
    w.undo(False)
    w.undo(False)
    assert w.p == original
    a.key(v, Qt.Key_3)
    assert w.tool == "Rotate"
    p = w.precision
    with patch("project.os.replace", side_effect=OSError("first write failed")):
        enter(w, "yaw", 90)
    assert w.p == original and w.recovery.folder is None
    for i in range(4):
        enter(w, "yaw", 90)
        assert w.scene["relay"]["yaw"] == (i+1)*16384 % 65536 and len(w.history) == i+1
    assert w.p == original
    v.zoom = .003
    v.cx, v.cz = (w.scene["relay"][k] for k in "xz")
    a.pump()
    handles = Handles(v)
    r = handles.radius
    end = drag(v, "turn", -r, r)
    a.screenshot(w, "precision-rotate")
    assert p.angle == 90 and p.changes == {"relay":{"yaw":16384}}, p.message
    a.mouse(v, release, end, a.L)
    assert w.scene["relay"]["yaw"] == 16384
    w.undo(False)
    w.select_many(["relay", "approach"])
    assert w.selected == "approach"
    w.set_tool("Move")
    assert "Mixed" in p.fields["x"].placeholderText()
    early = deepcopy(w.scene)
    enter(w, "x", -2048)
    assert w.selection == ("relay","approach") and len(w.history) == 5
    for k in w.selection:
        assert w.scene[k] == dict(early[k], x=early[k]["x"]-2048)
    translated = deepcopy(w.p)
    w.undo(False)
    assert w.p == original
    w.undo(True)
    assert w.p == translated
    w.undo(False)
    w.set_tool("Rotate")
    for kind in ("Bounds centre","Primary","Individual","Picked"):
        if kind == "Picked":
            p.pick(4070000, 4100000)
        else:
            p.options.pivot = kind
            w.inspector()
        pivot = p.base.pivot
        enter(w, "yaw", -90)
        for k in w.selection:
            o, before = w.scene[k], early[k]
            assert o["yaw"] == 49152 and o["y"] == before["y"]
            if kind == "Individual":
                assert (o["x"],o["z"]) == (before["x"],before["z"])
            else:
                assert abs(o["x"]-(pivot[0]-before["z"]+pivot[2])) <= .5
                assert abs(o["z"]-(pivot[2]+before["x"]-pivot[0])) <= .5
        assert w.p["version"] == 2 and w.p["script"] == original["script"]
        rotated = deepcopy(w.p)
        w.undo(False)
        assert w.p == original
        w.undo(True)
        assert w.p == rotated
        w.undo(False)
    assert p.options.picked
    w.select("relay")
    assert not p.options.picked
    w.select_many(["relay","approach"])
    w.layer_toggle("Scenery", True, True)
    before = state(w)
    assert "relay" in w.reason("Move") and not w.commands["Move"].isEnabled()
    w.commands["Select eligible only · Move"].trigger()
    assert w.selection == ("approach",) and state(w) == before
    w.layer_toggle("Scenery", False, True)
    w.select_many(["relay","approach"])
    w.layer_toggle("Scenery", False, False)
    assert "hidden" in w.reason("Rotate") and state(w) == before
    w.layer_toggle("Scenery", True, False)
    w.select_many([])
    assert not w.commands["Move"].isEnabled()
    w.selection = ("relay", "relay", "missing")
    assert "duplicate" in access(w, "Move")[1] and "missing" in access(w, "Move")[1]
    w.select("relay")
    w.set_tool("Move")
    w.script.appendPlainText("# unsaved text")
    text = w.script.toPlainText()
    enter(w, "y", 100)
    assert w.script.toPlainText() == text and w.script.document().isModified()
    assert w.p["script"] == original["script"]
    w.undo(False)
    assert w.p == original and w.script.toPlainText() == text
    w.set_script()
    focus(p.fields["x"])
    a.key(p.fields["x"], Qt.Key_3)
    assert w.tool == "Move"
    w.show_script()
    focus(w.script)
    a.key(w.script, Qt.Key_1)
    assert w.tool == "Move"
    w.set_script()
    w.prefs.setValue("bindings/view.next", "2")
    w.close()
    w = a.open_map("relay-shift")
    assert not w.commands["Move"].shortcut().count() and w.commands["Next viewport"].shortcut().toString()=="2"
    w.prefs.remove("bindings/view.next")
    w.close()
    out["checks"].append("yaw 1, four turns, ring, group offsets, four pivots, mixed, blocked and filtered selection, focus, saved conflict")


def limits():
    w = a.open_map("outer-beacon")
    w.select("beacon")
    assert "map lamp" in w.reason("Resize") and not w.commands["Lamp"].isEnabled()
    w.set_tool("Move")
    before = state(w)
    for value in (8388608, 8000000):
        enter(w, "x", value)
        assert state(w) == before
    w.close()
    for name in ("motorway-workshop","relay-gp1","relay-gp2"):
        w = a.open_map(name)
        w.select("player")
        w.set_tool("Move")
        before = deepcopy(w.p)
        enter(w, "y", 128)
        assert len(w.history) == 1, (name, w.statusBar().currentMessage())
        after = deepcopy(w.p)
        after["objects"] = before["objects"]
        assert after == before
        w.undo(False)
        assert w.p == before
        w.close()
    out["checks"].append("orbital limits, v1 players, v3 overrides and source preservation")

maths()
lamp()
groups()
limits()
a.dump("precision", out)
print(out["checks"])
