"""Native controls trace for embedded Play. Use gped-tools-private.sh."""
import csv
import json
import os
from pathlib import Path
import sys
from time import monotonic, sleep
from types import SimpleNamespace

home = Path.home()
root = home/"gp2"
if (home.parent.name != ".local" or not home.name.startswith("tools.") or
        Path(os.environ["XDG_CONFIG_HOME"]).parent != home or
        os.environ.get("SDL_AUDIODRIVER") != "dummy" or
        not (home/"tmp").samefile(os.environ["TMPDIR"])):
    sys.exit("Use the private test runner")
capture = sys.argv[1].startswith("play-capture")
gtk = sys.argv[1].endswith("-gtk")
wayland = gtk or sys.argv[1].endswith("-wayland")
if wayland and not capture:
    # Exercise the fallback on a compositor without relative input.
    import wayland_pointer
    wayland_pointer.qt_handles = wayland_pointer.gtk_handles = lambda widget: (None, None, None)
trace = home/"control.csv"
worker = root/"GPed"
assert worker.resolve() == worker and worker.stat().st_nlink == 1
source = worker.read_text()
marker = 'exec_player(record,cmd,env)'
assert source.count(marker) == 1
from Xlib import X, XK, display
from Xlib.ext import xtest
from project import load

if gtk:
    import gi
    gi.require_version("Gtk", "3.0")
    gi.require_version("Gdk", "3.0")
    from gi.repository import Gdk, GLib
    from window import Studio
    path = root/"examples/gped/relay-shift.gped"
    w = Studio(load(path), path)
    w.show_all()

    def pump():
        for _ in range(6):
            GLib.MainContext.default().iteration(False)
else:
    from PySide6.QtCore import QEvent, QPointF, Qt
    from PySide6.QtWidgets import QApplication
    from PySide6.QtGui import QMouseEvent, QCursor
    from qt_studio import Studio
    from qt_projects import resolve
    app = QApplication(["GPed"])
    assert app.platformName() == ("wayland" if wayland else "xcb")
    path = root/"examples/projects/Night Shift/project.gpedproject"
    if capture:
        from shutil import copytree
        moved = home/"Moved Night Shift"
        copytree(path.parent, moved)
        path = moved/path.name
    w = Studio(*resolve(None, path))
    w.resize(1366, 768)
    w.show()
    w.activateWindow()
    pump = app.processEvents


def wait(predicate, limit=12):
    until = monotonic()+limit
    while not predicate():
        assert monotonic() < until, "Timed out waiting for Play"
        pump()
        sleep(.005)


def drain(duration):
    until = monotonic()+duration
    wait(lambda: monotonic() >= until)


def sample():
    with trace.open() as file:
        rows = list(csv.DictReader(file))
    return next(r for r in reversed(rows) if r.get("entry"))


def ready():
    pane = w.playview if gtk else w.surface
    return (w.debug.data and (pane.window if gtk else pane.window_id) and
            (not wayland or (pane.bridge.frame if gtk else pane.frame)) and trace.exists())


def move(x, y):
    if gtk:
        event = SimpleNamespace(x=cx+x, y=cy+y, type=Gdk.EventType.MOTION_NOTIFY)
        bridge.pointer(bridge.area, event)
    elif wayland:
        point = QPointF(cx+x, cy+y)
        event = QMouseEvent(QEvent.MouseMove, point, pane.mapToGlobal(point),
                            Qt.NoButton, Qt.NoButton, Qt.NoModifier)
        QApplication.sendEvent(pane, event)
    else:
        xtest.fake_input(con, X.MotionNotify, detail=1, x=x, y=y)
        con.sync()


def pose(label, yaw, pitch):
    drain(.25)
    r = sample()
    assert r["screen"] == "flight" and r["captured"] == "1"
    actual = [float(r[k]) for k in ("yaw_degrees", "pitch_degrees")]
    print(label, actual)
    result[label] = actual
    assert abs(actual[0]-yaw) < .02 and abs(actual[1]-pitch) < .02, label


def escape():
    code = con.keysym_to_keycode(XK.string_to_keysym("Escape"))
    xtest.fake_input(con, X.KeyPress, code)
    con.sync()
    drain(.08)
    xtest.fake_input(con, X.KeyRelease, code)
    con.sync()


def private_desktop():
    import dbus

    # The runner starts its own session bus and a headless GNOME compositor.
    # Refuse to inject anything unless its unique owner is that exact process.
    bus = dbus.SessionBus()
    name = "org.gnome.Mutter.RemoteDesktop"
    path = "/org/gnome/Mutter/RemoteDesktop"
    owner = bus.get_name_owner(name)
    daemon = bus.get_object("org.freedesktop.DBus", "/org/freedesktop/DBus")
    pid = int(daemon.GetConnectionUnixProcessID(owner, dbus_interface="org.freedesktop.DBus"))
    if (pid != int(os.environ["GPED_PRIVATE_SHELL"]) or
            b"--headless" not in Path(f"/proc/{pid}/cmdline").read_bytes().split(b"\0") or
            not os.environ["XDG_RUNTIME_DIR"].startswith("/tmp/gped-runtime.")):
        sys.exit("Need a private headless GNOME session")
    session = bus.get_object(owner, path).CreateSession(dbus_interface=name)
    desk = dbus.Interface(bus.get_object(owner, session), name+".Session")
    desk.Start()
    # Cover the private virtual monitor with the editor so the pointer
    # cannot land on a shell panel or the overview background. The native
    # player itself still uses the ordinary embedded 3D stack.
    if gtk:
        w.fullscreen()
    else:
        w.showFullScreen()
    drain(1.5)
    # Do not guess whether the private shell started in Activities or
    # send a blind Escape. Check the same verified headless process.
    shell = dbus.Interface(bus.get_object(owner, "/org/gnome/Shell"),
                           "org.freedesktop.DBus.Properties")
    def overview():
        return bool(shell.Get("org.gnome.Shell", "OverviewActive"))

    print("Private overview", overview())
    if overview():
        shell.Set("org.gnome.Shell", "OverviewActive", dbus.Boolean(False))
        wait(lambda: not overview(), 4)
        drain(.6)
    # Attach the virtual keyboard before testing F5. A focused window can
    # receive the keyboard capability event after the first virtual press.
    desk.NotifyKeyboardKeysym(XK.string_to_keysym("Shift_L"), True)
    drain(.2)
    desk.NotifyKeyboardKeysym(XK.string_to_keysym("Shift_L"), False)
    drain(.25)
    # Approach from the bottom left. The top left can reopen Activities.
    desk.NotifyPointerMotionRelative(-2400., 2400.)
    drain(.25)
    desk.NotifyPointerMotionRelative(720., -450.)
    drain(.4)
    if not gtk and not w.isActiveWindow():
        print("Private window", w.geometry(), w.underMouse(), "overview", overview())
        desk.NotifyPointerButton(0x110, True)
        desk.NotifyPointerButton(0x110, False)
        drain(.5)
    wait(lambda: w.is_active() if gtk else w.isActiveWindow(), 4)
    if not gtk:
        wait(lambda: app.nativeInterface().keyboard() and w.underMouse(), 4)
        assert w.isActiveWindow() and w.play_action.isEnabled()
    print("Compositor focus", w.is_active() if gtk else w.isActiveWindow())
    return desk


def check_header(phase):
    if gtk:
        assert pane.caption.get_visible()
        text = pane.caption.get_text()
    else:
        header = w.camera.play_hints
        assert header.isVisible() and header.parentWidget() == w.frames["3d"]
        assert not w.camera.selector.isVisible() and not w.camera.info.isVisible()
        assert header.geometry().bottom() < w.game_stack.geometry().top()
        assert w.registry["mission.stop"].shortcut().toString() == "Shift+F5"
        text = header.text()
        assert "F8 Release mouse" in header.accessibleName()
        assert "Shift+F5 Stop Play" in header.accessibleName()
        assert all(header.fontMetrics().horizontalAdvance(line) <= header.contentsRect().width()
                   for line in text.splitlines())
    print("Play header", phase, repr(text))
    assert "F8" in text and "Shift+F5" in text and "Ctrl+Esc" not in text
    result["header_"+phase] = text


def check_capture():
    mouse = (bridge.mouse if gtk else pane.mouse) if wayland else pane.xinput
    if wayland:
        print("Wayland entry", mouse.released, mouse.captured, bool(mouse.lock),
              bridge.area.has_focus() if gtk else pane.hasFocus())
        wait(lambda: mouse.captured, 3)

    def travel(x, y=0):
        if wayland:
            desktop.NotifyPointerMotionRelative(float(x), float(y))
        else:
            move(x, y)
        drain(.04)

    def key(name, down):
        sym = XK.string_to_keysym(name)
        if wayland:
            desktop.NotifyKeyboardKeysym(sym, down)
        else:
            xtest.fake_input(con, X.KeyPress if down else X.KeyRelease, con.keysym_to_keycode(sym))
            con.sync()
        drain(.08)

    def button(down):
        if wayland:
            desktop.NotifyPointerButton(0x110, down)
        else:
            xtest.fake_input(con, X.ButtonPress if down else X.ButtonRelease, 1)
            con.sync()
        drain(.09)

    def centre():
        if wayland:
            if gtk:
                device = bridge.area.get_display().get_default_seat().get_pointer()
                _, x, y, _ = bridge.area.get_window().get_device_position(device)
            else:
                x, y = pane.mapFromGlobal(QCursor.pos()).toTuple()
            print("Centre from", x, y, "to", cx, cy)
            travel(cx-x, cy-y)
            if not gtk:
                print("Inside", pane.underMouse(), pane.mapFromGlobal(QCursor.pos()), pane.target())
        else:
            size = win.get_geometry()
            win.warp_pointer(size.width//2, size.height//2)
            con.sync()
        drain(.2)

    check_header("playing")
    pose("start", yaw, pitch)
    for _ in range(20):
        travel(40)
    pose("beyond_edge", yaw+120, pitch)
    for _ in range(20):
        travel(-40)
    pose("reverse", yaw, pitch)
    travel(0, 20)
    pose("down", yaw, pitch-3)
    travel(0, -20)
    pose("up", yaw, pitch)
    key("F8", True)
    key("F8", False)
    wait(lambda: mouse.released)
    drain(.35)
    check_header("released")
    print("F8", sample()["captured"], sample()["screen"])
    if wayland:
        assert not mouse.captured and not mouse.lock
        if not gtk:
            assert app.overrideCursor() is None
    else:
        assert con.get_input_focus().focus.id == mouse.parent.id
        assert sample()["captured"] == "0"
    centre()
    travel(15, 9)
    before = sample()
    assert abs(float(before["yaw_degrees"])-yaw) < .02
    assert abs(float(before["pitch_degrees"])-pitch) < .02
    result["released"] = [float(before[k]) for k in ("yaw_degrees","pitch_degrees")]
    button(True)
    button(False)
    if wayland:
        print("Click", mouse.released, mouse.captured, bool(mouse.lock))
    wait(lambda: mouse.captured if wayland else not mouse.released, 4)
    drain(.4)
    assert sample()["cannon"] == before["cannon"], "Recapture fired a weapon"
    result["recapture_ammo"] = [int(before["cannon"]), int(sample()["cannon"])]
    pose("recapture", yaw, pitch)
    travel(40)
    pose("after_click", yaw+6, pitch)
    travel(-40)
    pose("return", yaw, pitch)
    key("Escape", True)
    key("Escape", False)
    wait(lambda: sample()["screen"] == "pause")
    if wayland:
        cursor = win.query_pointer()
        travel(30)
        drain(.2)
        assert win.query_pointer().win_x != cursor.win_x
    key("Escape", True)
    key("Escape", False)
    wait(lambda: sample()["screen"] == "flight")
    pose("resume", yaw, pitch)
    if wayland and not gtk:
        previous = w.process
        w.restart()
        wait(lambda: w.process and w.process is not previous and ready(), 90)
        assert not mouse.lock and not mouse.buttons
        wait(lambda: pane.mouse.captured, 4)
        check_header("restart")
        pose("restart", yaw, pitch)
        mouse = pane.mouse
        button(True)
        assert mouse.buttons == {1}
        key("F8", True)
        key("F8", False)
        button(False)
        assert mouse.released and not mouse.buttons
        result["held_release"] = "cleared"
        centre()
        button(True)
        button(False)
        wait(lambda: mouse.captured)
        from PySide6.QtWidgets import QWidget
        other = QWidget()
        other.show()
        wait(lambda: mouse.released)
        assert not mouse.lock and app.overrideCursor() is None
        result["focus_loss"] = "released"
        other.close()
        wait(w.isActiveWindow)
        assert mouse.released
        centre()
        button(True)
        button(False)
        wait(lambda: mouse.captured)
    key("Control_L", True)
    key("Escape", True)
    key("Escape", False)
    key("Control_L", False)
    drain(.3)
    assert (w.child if gtk else w.process), "Old shortcut stopped the test"
    result["old_stop_ignored"] = True
    key("Shift_L", True)
    key("F5", True)
    key("F5", False)
    key("Shift_L", False)
    wait(lambda: w.child is None if gtk else not w.process)
    if not gtk:
        assert not w.camera.play_hints.isVisible()
        assert w.camera.selector.isVisible() and w.camera.info.isVisible()
        result["restored_header"] = True
        if "Inspect surface" in w.commands:
            assert not w.perspective.inspection.active and w.camera.nav.snapshot()==pose_before
            # Xvfb has no window manager to reactivate the editor after
            # the embedded native child closes. Re-enter as a user would.
            drain(.35)
            if not wayland and not w.isActiveWindow():
                con.create_resource_object("window",int(w.winId())).set_input_focus(
                    X.RevertToParent,X.CurrentTime)
                con.sync()
                result["reactivatedX11"] = True
            wait(w.isActiveWindow)
            w.commands["Inspect surface"].trigger()
            wait(lambda:w.perspective.inspection.presented)
            w.perspective.inspection.stop()
            assert not w.dirty() and not w.history
            result["inspectAfterPlay"] = True
    if wayland:
        assert not mouse.lock
        if not gtk:
            assert app.overrideCursor() is None
    result["stopped"] = True

result = {}
drain(.6)
desktop = None
if wayland and capture:
    desktop = private_desktop()
if not wayland:
    con = display.Display()
    con.create_resource_object("window", int(w.winId())).set_input_focus(X.RevertToParent, X.CurrentTime)
    con.sync()
    drain(.2)
# Only the disposable worker copy requests a trace. Never patch installed code.
worker.write_text(source.replace(marker, f'cmd[1:1]=["--controls-log",{str(trace)!r}];'+marker))
try:
    if not gtk and capture and "Inspect surface" in w.commands:
        w.show_views("Four","3d")
        drain(.3)
        pose_before = w.camera.nav.snapshot()
        if desktop:
            chord = ["Control_L","Shift_L","i"]
            for down, names in ((True,chord),(False,reversed(chord))):
                for keyname in names:
                    desktop.NotifyKeyboardKeysym(XK.string_to_keysym(keyname),down)
                    drain(.06)
            result["inspectKeys"] = True
        else:
            w.commands["Inspect surface"].trigger()
        wait(lambda:w.perspective.inspection.presented)
        assert w.check()
        result["inspectBeforePlay"] = True
    if desktop and not gtk:
        for state in (True, False):
            desktop.NotifyKeyboardKeysym(XK.string_to_keysym("F5"), state)
            drain(.08)
        wait(lambda: w.process, 4)
    else:
        w.play()
    wait(ready, 90)
    pane = w.playview if gtk else w.surface
    bridge = pane.bridge
    win = pane.window if gtk else pane.window_id
    if wayland:
        con = bridge.display
        if gtk:
            cx = bridge.area.get_allocated_width()//2
            cy = bridge.area.get_allocated_height()//2
        else:
            cx, cy = pane.target().center().toTuple()
    # On X11 the injector and the editor use distinct Display connections.
    wait(lambda: getattr(con.get_input_focus().focus, "id", None) == win.id)
    drain(.4)
    initial = sample()
    yaw, pitch = (float(initial[k]) for k in ("yaw_degrees","pitch_degrees"))
    if capture:
        check_capture()
    else:
        if wayland:
            mouse = bridge.mouse if gtk else pane.mouse
            mouse.start()
            assert not mouse.lock and not mouse.released
        move(0, 0)
        pose("entry", yaw, pitch)
        for i in range(1, 11):
            move(4*i if wayland else 4, 0)
            drain(.035)
        pose("right", yaw+6, pitch)
        for i in range(1, 11):
            move(40 if wayland else 0, 2*i if wayland else 2)
            drain(.035)
        pose("down", yaw+6, pitch-3)
        for i in range(1, 11):
            move(40-4*i if wayland else -4, 20 if wayland else 0)
            drain(.035)
        pose("left", yaw, pitch-3)
        move(0, 0 if wayland else -20)
        pose("up", yaw, pitch)
        if wayland:
            if gtk:
                bridge.reset_pointer()
            else:
                QApplication.sendEvent(pane, QEvent(QEvent.Leave))
            move(-55, -25)
            move(-55, -25)
            pose("reentry", yaw, pitch)
            escape()
            wait(lambda: sample()["screen"] == "pause")
            move(0, 0)
            drain(.2)
            cursor = win.query_pointer()
            assert abs(cursor.win_x-512) < 8 and abs(cursor.win_y-384) < 8
            result["pause_cursor"] = [cursor.win_x,cursor.win_y]
            escape()
            wait(lambda: sample()["screen"] == "flight")
            pose("resume", yaw, pitch)
            if not gtk:
                assert w.process
                previous = w.process
                w.restart()
                wait(lambda: w.process and w.process is not previous and ready(), 90)
                drain(.5)
                cx, cy = pane.target().center().toTuple()
                pane.mouse.start()
                move(40, 30)
                check_header("restart")
        pose("restart", yaw, pitch)
finally:
    worker.write_text(source)
    w.stop()
    if gtk:
        wait(lambda: w.child is None)
    else:
        assert not w.process and not w.session
    if desktop:
        desktop.Stop()
    w.close()
(home/"play-camera.json").write_text(json.dumps(result, indent=2)+"\n")
print("Native embedded camera passed", sys.argv[1])
