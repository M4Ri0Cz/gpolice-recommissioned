#!/usr/bin/python3
"""Private Qt camera acceptance traces. Run via gped-tools-private.sh camera."""

from hashlib import sha256
import faulthandler
import importlib.util
import json
import math
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)

from PySide6.QtCore import QEvent, Qt, QTimer, QPointF
from PySide6.QtGui import QKeyEvent
from PySide6.QtWidgets import QDialog, QMenu
import numpy as np

import camera_bounds as bounds
from navigation import Controls, Navigation, PROFILES, UNIT
from recovery import directory

press, move, release = QEvent.MouseButtonPress, QEvent.MouseMove, QEvent.MouseButtonRelease
mouse, L, R, M = a.mouse, a.L, a.R, a.M
out = {"frames": [], "routes": [], "safety": [], "profiles": {}, "travel": {}}


def digest(obj):
    return sha256(json.dumps(obj, sort_keys=True, default=lambda x:x.item()).encode()).hexdigest()


def document(w):
    return digest([w.p, w.history, w.future, w.script.toPlainText(), w.dirty(),
                   w.recovery.folder is None, len(list(directory().glob("*/unsaved.gped")))])


def play_return(w):
    c = w.perspective
    w.set_tool("Waypoint")
    w.show_views("Four", "3d")
    focus(c)
    before = document(w)
    pose = w.camera.snapshot()
    send_key(c, Qt.Key_W)
    assert c.keys
    a.key(c, Qt.Key_F5)
    try:
        a.wait(lambda: not w.process or (w.surface.window_id and w.debug.data))
        assert w.process and not c.keys and not w.camera.selector.isEnabled()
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
        a.wait(lambda: not w.process, 12)
    finally:
        w.stop()
    a.pump()
    send_key(c, Qt.Key_W, repeat=True)
    c.tick()
    assert w.camera.snapshot() == pose and not c.keys and w.tool == "Waypoint"
    assert document(w) == before
    out["playReturn"] = True


def focus(c):
    c.setFocus()
    a.pump(6)
    if not c.hasFocus() and a.app.platformName() == "wayland":
        # A virtual compositor may deny client activation without a physical seat.
        # Explicit simulated focus tests dispatch inside Qt, not compositor policy.
        a.app.setActiveWindow(c.window())
        c.setFocus()
        a.pump(4)
        out["syntheticActivation"] = True
    assert c.hasFocus(), (a.app.focusWidget(), c.window().isActiveWindow())


def boundaries(w):
    cam, c = w.camera, w.perspective
    w.set_tool("Select")
    w.show_views("Single", "3d")
    focus(c)
    w.select("relay")
    w.focus()
    a.pump(5)
    p = a.centre(c)
    key, point, _ = c.sample(*p)
    assert key == "relay" and point is not None, key
    before = document(w)
    def accept_pivot():
        menu = a.app.activePopupWidget()
        assert isinstance(menu, QMenu)
        menu.setActiveAction(next(act for act in menu.actions() if act.text() == "Set orbit point here"))
        a.key(menu, Qt.Key_Return)
    if a.app.platformName() == "wayland":
        # No compositor input serial exists for a synthetic press. Test dispatch
        # with the actual menu actions, leaving the popup grab for a real seat.
        class Menu(QMenu):
            def exec(self, pos):
                return next(act for act in self.actions() if act.text() == "Set orbit point here")
        with patch("qt_camera_input.QMenu", Menu):
            mouse(c, press, p, R, R)
            mouse(c, release, p, R)
        out["popup"] = "simulated action, no Wayland grab"
    else:
        QTimer.singleShot(250, accept_pivot)
        mouse(c, press, p, R, R)
        mouse(c, release, p, R)
        out["popup"] = "Qt popup accepted with Return"
    assert cam.nav.source == "Surface" and np.allclose(cam.nav.pivot, point)
    cam.back()
    # A foreground opaque triangle should hide a coincident projected waypoint.
    o = w.scene["yard"]
    old = o.copy()
    o.update(zip("xyz", (cam.nav.pivot+c.forward()*3)*UNIT))
    try:
        key, _, hits = c.sample(*p)
        assert key == "relay" and not any(k == "yard" for _, k in hits)
    finally:
        o.update(old)
    original = w.graphics["Display.AspectRatio"]
    w.graphics["Display.AspectRatio"] = "4:3"
    w.set_tool("Waypoint")
    c.update()
    a.pump(5)
    x, y, width, height = c.view_bounds
    bar = (0, p[1]) if x else (p[0], 0)
    assert not c.content(QPointF(*bar))
    a.click(c, bar)
    assert document(w) == before
    w.graphics["Display.AspectRatio"] = original
    w.set_tool("Select")
    w.select("relay")
    focus(c)
    w.focus()
    send_key(c, Qt.Key_W)
    assert c.keys
    cam.selector.menu().aboutToShow.emit()
    assert not c.keys
    old = cam.snapshot()
    cam.level()
    cam.back()
    assert old == cam.snapshot()
    cam.speed(3)
    cam.toggle("fine")
    assert cam.nav.rate == .5
    cam.toggle("fine")
    w.flight_fog.setChecked(True)
    w.fit()
    assert "Clipping" in w.statusBar().currentMessage() or w.active == "plan"
    cam.back()
    w.flight_fog.setChecked(False)
    w.show_views("Single", "plan")
    w.focus()
    assert "pending_frame" in cam.doc
    w.show_views("Four", "3d")
    a.pump(6)
    assert "pending_frame" not in cam.doc
    distance = bounds.fit(w, np.concatenate(bounds.selection(w)))[-1]
    assert abs(cam.nav.distance-distance) < 1e-7
    assert before == document(w)
    out["boundaries"] = ["surface", "occluded marker", "letterbox", "popup", "level", "fine", "fog"]


def conflict():
    w = a.open_map("relay-shift")
    assert w.commands["Next viewport"].shortcut().toString() == "Ctrl+1"
    assert w.commands["Store camera 1"].shortcut().isEmpty()
    assert w.camera.conflicts and w.camera.nav.profile == "Classic"
    assert w.camera.nav.controls.sensitivity == 175
    w.commands["Store camera 1"].trigger()
    assert 1 in w.camera.doc["bookmarks"]
    w.camera.configure("Balanced", Controls())
    assert w.camera.read("Classic").sensitivity == 175
    w.close()
    out["conflict"] = "Retained Next viewport on Ctrl+1 and used menu fallback"


def math_checks():
    v = SimpleNamespace(eye=np.zeros(3), yaw=.3, pitch=.4)
    n = Navigation(v)
    for rate in (30, 60, 144):
        for keys in ("w", "wd", "wde", "ae", "se"):
            v.eye[:] = 0
            for _ in range(rate*2):
                n.fly(set(keys), 1/rate)
            dist = float(np.linalg.norm(v.eye)*UNIT)
            assert abs(dist-131072) < 1
            out["travel"][f"{rate}-{keys}"] = round(dist, 6)
    prior = v.eye.copy()
    n.fly({"w"}, 1.)
    assert abs(np.linalg.norm(v.eye-prior)*UNIT - 5242.88) < .001
    prior = v.eye.copy()
    n.drag("drive", 0, -400)
    assert v.eye[1] == prior[1] and abs(np.linalg.norm(v.eye-prior)*UNIT - 65536) < .01
    n.frame([1, 4, 8], 12, "test")
    prior = v.eye.copy()
    for _ in range(360):
        n.drag("orbit", math.tau/(360*.006), 0)
    out["orbitErrorUnits"] = float(np.linalg.norm(v.eye-prior)*UNIT)
    assert out["orbitErrorUnits"] < .01
    for sign in (1, -1):
        n.drag("look", 0, sign*2000)
        assert v.pitch == -sign*1.45
    n.controls = Controls(200, True, True)
    v.pitch = 0
    n.drag("look", 0, 100)
    assert abs(v.pitch-.6) < 1e-10 and n.rate == 2
    n.mode = "Orbit"
    n.dolly(200, 56)
    assert .049 < n.distance < .051
    n.dolly(-200, 56)
    assert 55 < n.distance < 56


def check_frame(w, label, boxes=None):
    c = w.perspective
    n = w.camera.nav
    old = c.yaw, c.pitch
    points = np.concatenate(boxes or bounds.selection(w))
    w.focus()
    a.pump(5)
    assert old == (c.yaw, c.pitch) and not c.failure
    centre = (points.max(axis=0)+points.min(axis=0))/2
    assert np.allclose(centre, n.pivot*UNIT, rtol=0, atol=.001), (label, centre, n.pivot*UNIT)
    clip = np.column_stack((points/UNIT, np.ones(len(points)))) @ c.matrix.T
    assert np.all(clip[:, 3] > 0)
    ratio = np.abs(clip[:, :3]/clip[:, 3, None])
    peak = float(ratio[:, :2].max())
    assert peak < 1, (label, peak)
    assert ratio[:, 2].max() <= 1 or "Clipping" in w.statusBar().currentMessage()
    row = dict(target=label, rect=c.view_bounds, peak=round(peak, 5),
               distance=round(n.distance*UNIT, 3), extent=np.ptp(points, axis=0).tolist(),
               warning=w.statusBar().currentMessage())
    print(row)
    out["frames"].append(row)


def drag(view, button, diff, mod=Qt.NoModifier, pos=None):
    x, y = pos or a.centre(view)
    end = x+diff[0], y+diff[1]
    mouse(view, press, (x, y), button, button, mod)
    mouse(view, move, end, held=button, mod=mod)
    mouse(view, release, end, button, mod=mod)


def send_key(view, key, down=True, repeat=False):
    a.app.sendEvent(view, QKeyEvent(QEvent.KeyPress if down else QEvent.KeyRelease,
                    key, Qt.NoModifier, "", repeat))


def chord(c, first, last, interrupt=False):
    p = a.centre(c)
    q = p[0]+14, p[1]+6
    before = c.host.perspective.eye.copy()
    mouse(c, press, p, first, first)
    mouse(c, press, q, R if first == L else L, L|R)
    assert np.array_equal(c.host.perspective.eye, before)
    mouse(c, move, (q[0]+20, q[1]-50), held=L|R)
    if interrupt:
        c.host.map.setFocus()
        a.pump()
    mouse(c, release, q, R if last == L else L, last)
    mouse(c, release, q, last)
    assert c.sequence is None


def safety(w, armed):
    c, camera = w.perspective, w.camera
    n = camera.nav
    w.set_tool("Waypoint" if armed else "Select")
    start = document(w)
    with patch.object(type(c), "context_menu", autospec=True) as menu:
        for first in (L, R):
            for last in (R, L):
                chord(c, first, last)
                chord(c, first, last, True)
        p = a.centre(c)
        for button in (L, R):
            mouse(c, press, p, button, button)
            mouse(c, move, (p[0]+50, p[1]), held=button)
            mouse(c, move, p, held=button)
            mouse(c, release, p, button)
        initial = n.speed
        mouse(c, press, p, R, R)
        a.wheel(c, p, 60, 60)
        a.wheel(c, p, 60, 60)
        mouse(c, release, p, R)
        assert n.speed == initial+1 and not menu.called
        camera.speed(initial)
        focus(c)
        send_key(c, Qt.Key_W)
        send_key(c, Qt.Key_Shift)
        assert c.keys == {"w", "shift_l"}
        w.map.setFocus()
        a.pump()
        assert not c.keys
        c.setFocus()
        send_key(c, Qt.Key_W, repeat=True)
        assert not c.keys
        for event in (QEvent.UngrabMouse, QEvent.WindowDeactivate, QEvent.TouchCancel):
            mouse(c, press, p, L, L)
            a.app.sendEvent(c, QEvent(event))
            mouse(c, release, p, L)
            assert not c.sequence
        mouse(c, press, p, L, L)
        d = QDialog(w)
        QTimer.singleShot(50, d.accept)
        d.exec()
        w.activateWindow()
        c.setFocus()
        a.pump()
        assert not c.sequence
        mouse(c, release, p, L)
        if not armed:
            mouse(c, press, p, L, L, Qt.AltModifier)
            mouse(c, move, (p[0], p[1]-41), held=L)
            assert c.movement
            mouse(c, press, p, R, R|L)
            mouse(c, release, p, L, R)
            mouse(c, release, p, R)
        assert not menu.called
    end = document(w)
    assert start == end and not w.dirty() and not c.keys and not c.sequence
    out["safety"].append(dict(armed=armed, before=start, after=end, menus=menu.call_count))


def route(w, armed):
    c, cam = w.perspective, w.camera
    n = cam.nav
    w.show_views("Single", "3d")
    w.select("relay")
    w.set_tool("Waypoint" if armed else "Select")
    a.pump()
    before = document(w)
    check_frame(w, "relay")
    origin = cam.snapshot()
    radius = n.distance
    for _ in range(4):
        drag(c, M, (math.pi/.006/4, 0), Qt.ShiftModifier)
    assert abs(n.distance-radius) < 1e-8
    assert abs(math.cos(c.yaw-origin[0][1])+1) < 1e-6
    y = c.eye[1]
    drag(c, L, (15, -100), pos=(c.width()/2, c.height()*.2))
    assert c.eye[1] == y and abs(np.linalg.norm(c.eye-np.array(origin[0][3]))-radius) > .01
    chord(c, L, R)
    assert c.eye[1] > y
    prior = c.eye.copy()
    for _ in range(120):
        n.fly({"w"}, 1/60)
    assert abs(np.linalg.norm(c.eye-prior)*UNIT-131072) < 1
    cam.changed()
    focus(c)
    saved = cam.snapshot()
    for i in range(1, 5):
        a.key(c, Qt.Key_0+i, Qt.ControlModifier)
        assert cam.doc["bookmarks"][i] == saved
    cam.player(True)
    assert n.speed == 3 and n.mode == "Fly"
    a.key(c, Qt.Key_1, Qt.AltModifier)
    assert cam.snapshot() == saved
    send_key(c, Qt.Key_W)
    assert c.keys
    w.add_document(a.load(a.maps/"gate-watch.gped"), a.maps/"gate-watch.gped")
    assert not c.keys
    w.regions_box.setCurrentIndex(1)
    w.select("beacon")
    w.set_tool("Waypoint" if armed else "Select")
    gate = document(w)
    prior = cam.snapshot()
    check_frame(w, "gate beacon")
    cam.speed(1)
    a.wheel(c, a.centre(c), 0, 30)
    drag(c, M, (16, 21))
    cam.back()
    assert cam.snapshot() == prior and gate == document(w)
    w.add_document(a.load(a.maps/"outer-beacon.gped"), a.maps/"outer-beacon.gped")
    w.select("beacon")
    w.set_tool("Waypoint" if armed else "Select")
    orbital = document(w)
    assert not cam.doc.get("bookmarks")
    cam.speed(6)
    cam.level()
    check_frame(w, "outer beacon")
    assert not c.pitch
    cam.slot(1, True)
    assert orbital == document(w)
    w.tabs.setCurrentIndex(0)
    a.pump()
    assert cam.snapshot() == saved and cam.doc["bookmarks"][1] == saved and before == document(w)
    w.close_document(2)
    w.close_document(1)
    out["routes"].append(dict(armed=armed, before=before, after=document(w),
                              session=digest([*saved[:-1], sorted(saved[-1])])))
    assert before == document(w)


def bindings(w):
    c, cam = w.perspective, w.camera
    n = cam.nav
    w.show_views("Four", "3d")
    w.set_tool("Select")
    w.select("relay")
    a.pump()
    for profile in PROFILES:
        cam.configure(profile, Controls())
        w.focus()
        a.pump()
        p = a.centre(c)
        key, point, markers = c.sample(*p)
        assert point is not None or profile == "GPed Legacy", (profile, p, key)
        prior = c.eye.copy()
        d = n.distance
        a.wheel(c, p, 120, 30)
        distance = np.linalg.norm(prior-c.eye)
        assert abs(distance-(1 if profile == "GPed Legacy" else d/6)) < 1e-6
        old = c.yaw
        drag(c, R, (40, 30))
        assert abs(c.yaw-old-.24) < 1e-6
        focus(c)
        send_key(c, Qt.Key_W)
        assert ("w" in c.keys) == (profile != "Modern")
        send_key(c, Qt.Key_W, False)
        if profile == "Modern":
            mouse(c, press, p, R, R)
            send_key(c, Qt.Key_W)
            assert "w" in c.keys
            mouse(c, move, (p[0]+20, p[1]), held=R)
            mouse(c, release, p, R)
            assert not c.keys
            w.focus()
            a.pump()
            drag(c, L, (160, 140), pos=(p[0]-80, p[1]-70))
            assert "relay" in w.selection
        if profile == "Classic":
            v = w.map
            start = (v.cx, v.cz)
            drag(v, L, (30, 0), pos=(20, 20))
            slow = start[0]-v.cx
            drag(v, R, (30, 0), pos=(20, 20))
            assert slow and abs((start[0]-v.cx)/slow-5) < .001
            zoom = v.zoom
            chord(v, L, R)
            assert v.zoom > zoom
        out["profiles"][profile] = dict(wheel=round(float(distance*UNIT), 4), centre=key)
    cam.configure("Balanced", Controls(no_chord=True))
    cam.mode("Orbit")
    w.set_tool("Waypoint")
    d = n.distance
    yaw = c.yaw
    drag(c, L, (35, 10))
    assert abs(d-n.distance) < .00001 and yaw != c.yaw
    cam.mode("Pan")
    before = n.pivot-c.eye
    drag(c, L, (35, 10))
    assert np.allclose(n.pivot-c.eye, before)
    cam.configure("Balanced", Controls())
    cam.keyboard_look()
    yaw = c.yaw
    a.key(c, Qt.Key_Left)
    assert c.yaw < yaw
    a.key(c, Qt.Key_Escape)
    assert not n.look and w.tool == "Waypoint"
    w.set_tool("Select")
    for name, hidden in (("plan", 1), ("front", 2), ("side", 0)):
        pane = w.views[name]
        pos = QPointF(45, 53)
        eye = c.eye.copy()
        cam.move_eye(pane, pos)
        assert c.eye[hidden] == eye[hidden] and not np.array_equal(c.eye, eye)
        cam.back()
        assert np.array_equal(c.eye, eye)
        cam.link(name)
        drag(pane, R, (18, 14))
        assert name not in cam.follow
    assert not w.history and not w.dirty()


def workshop():
    w = a.open_map("motorway-workshop")
    cam = w.camera
    w.enter_scope("Cells")
    ui = w.construction
    a.wait(lambda:ui.index is not None, 150)
    ui.hide()
    before = document(w)
    for key in ("0/27", "0/35"):
        ui.pick(key)
        prior = cam.snapshot()
        check_frame(w, key)
        ui.back()
        assert cam.snapshot() == prior
    ui.pick("0/27", extend=True)
    check_frame(w, "two cells")
    ui.pick("0/35", inside=True)
    ui.mark({"m/8/part/0"})
    check_frame(w, "5832 half")
    assert before == document(w)
    w.close()


faulthandler.dump_traceback_later(150, exit=True)
math_checks()
w = a.open_map("relay-shift", 1500, 900)
assert w.camera.nav.profile == "Balanced"
out["scale"] = w.devicePixelRatioF()
w.perspective.timer.stop()
for armed in (False, True):
    w.camera.player(True)
    route(w, armed)
    safety(w, armed)
w.set_tool("Select")
w.show_views("Four", "3d")
w.select_many(["relay", "fighter", "yard"])
for size in ((220, 980), (1120, 220)):
    w.rows[0].setSizes(size)
    a.pump(5)
    check_frame(w, "mixed")
w.rows[0].setSizes([600, 600])
print("Testing all profiles")
bindings(w)
print("Checking picking and context")
boundaries(w)
print("Checking Play with placement and W")
play_return(w)
print("Returned from Play")
w.close()
workshop()
w = a.open_map("relay-shift")
w.camera.configure("Classic", Controls(175))
w.prefs.setValue("bindings/view.next", "Ctrl+1")
w.close()
conflict()
faulthandler.cancel_dump_traceback_later()
a.dump("camera", out)
print("Camera acceptance traces passed")
