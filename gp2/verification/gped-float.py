"""Drag floating panels across live editor targets. Run via gped-tools-private.sh float."""
import importlib.util
from pathlib import Path
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from PySide6.QtCore import Qt, QPoint, QEvent
from PySide6.QtWidgets import QDockWidget, QMainWindow, QAbstractButton
from qt_chrome import FloatingTitle

xcb = a.app.platformName() == "xcb"
if xcb:
    from Xlib import display, X
    from Xlib.ext import xtest
    server = display.Display()

w = a.open_map("motorway-workshop", 1320, 790)
scale = w.devicePixelRatioF()
assert not w.dockOptions() & QMainWindow.GroupedDragging
assert w.pane_order == ("3d", "plan", "side", "front")
w.swap_panes("3d", "front")
w.select("player")
a.pump(6)
checked = []


def pause():
    end = a.clock() + .055
    a.wait(lambda: a.clock() >= end)
    a.pump(4)


def layout():
    return (w.pane_order, w.active, w.mode, w.central.geometry(), w.layout_spec()["splits"],
            [view.geometry() for view in w.frames.values()],
            [(name, dock.isFloating(), dock.isVisible(), w.dockWidgetArea(dock),
              dock.geometry() if not dock.isFloating() else None,
              [v.objectName() for v in w.tabifiedDockWidgets(dock)]) for name, dock in w.docks.items()])


def floating(panel):
    assert panel.isFloating() and panel.isWindow() and panel.isVisible()
    assert panel.allowedAreas() == Qt.NoDockWidgetArea
    assert not panel.features() & QDockWidget.DockWidgetMovable
    title = panel.titleBarWidget()
    assert isinstance(title, FloatingTitle) and title.isVisible() and title.attach.isVisible()
    return title


def pointer(pt):
    xtest.fake_input(server, X.MotionNotify, x=round(pt.x()*scale), y=round(pt.y()*scale))
    server.sync()
    pause()


def move(panel):
    title = floating(panel)
    grip = QPoint(24, title.height()//2)
    if xcb:
        panel.resize(340, 400)
        panel.move(100, 120)
        pause()
    start = title.mapToGlobal(grip)
    before = layout()
    if xcb:
        pointer(start)
        assert a.app.widgetAt(start) == title, (panel.windowTitle(), a.app.widgetAt(start), start)
        xtest.fake_input(server, X.ButtonPress, 1)
        server.sync()
        pause()
        origin = panel.pos()
        points = [w.mapToGlobal(pt) for pt in (
            QPoint(22, 330), QPoint(660, 25), QPoint(670, 742), QPoint(1180, 345))]
        try:
            for pt in points:
                pointer(pt)
                assert (panel.pos()-origin-(pt-start)).manhattanLength() <= 2, (panel.pos(), origin, pt, start)
                assert layout() == before, (panel.windowTitle(), before, layout())
                floating(panel)
        finally:
            xtest.fake_input(server, X.ButtonRelease, 1)
            server.sync()
            pause()
        assert (panel.pos()-origin-(points[-1]-start)).manhattanLength() <= 2
        panel.move(240, 170)
        pause()
    else:
        # A synthetic Qt press has no compositor input serial. Check the request.
        with patch.object(type(panel.windowHandle()), "startSystemMove", return_value=True) as move_request:
            a.click(title, grip.toTuple())
            move_request.assert_called_once()
    a.mouse(title, QEvent.MouseButtonDblClick, grip.toTuple(), a.L, a.L)
    a.mouse(title, QEvent.MouseButtonRelease, grip.toTuple(), a.L)
    pause()
    assert floating(panel) is title and layout() == before
    assert not w.history and not w.dirty()
    checked.append(panel.windowTitle())
    print("Window still floating with unchanged layout", panel.windowTitle())


def attach(panel):
    title = floating(panel)
    a.click(title.attach)
    pause()
    assert not panel.isFloating() and panel.titleBarWidget() is None
    assert panel.allowedAreas() == Qt.AllDockWidgetAreas
    assert panel.features() & QDockWidget.DockWidgetMovable
    assert panel.isVisible()


for name, panel in w.docks.items():
    w.panel(name)
    pause()
    floating(panel)
    attach(panel)
    button = panel.findChild(QAbstractButton, "qt_dockwidget_floatbutton")
    assert button.isVisible()
    a.click(button)
    pause()
    move(panel)
    attach(panel)
    panel.close()
    pause()

w.panel("Properties")
w.panel("Scene")
scene = w.docks["Scene"]
scene.setFloating(True)
pause()
w.save_layout("layouts/Floating")
attach(scene)
w.restore_layout("layouts/Floating")
pause()
move(scene)
if xcb:
    scene.move(6000, 6000)
    w.save_layout("layouts/MissingMonitor")
    attach(scene)
    w.restore_layout("layouts/MissingMonitor")
    pause()
    floating(scene)
    assert w.screen().availableGeometry().intersects(scene.frameGeometry())
    print("Off-screen layout recovered without docking")
scene.close()
w.panel("Scene")
pause()
floating(scene)
attach(scene)
scene.hide()
w.docks["Layers"].show()
attach(w.docks["Properties"])
attach(w.docks["Layers"])
w.tabifyDockWidget(w.docks["Properties"], w.docks["Layers"])
w.docks["Layers"].raise_()
pause()
assert w.docks["Properties"] in w.tabifiedDockWidgets(w.docks["Layers"])
ui = w.browse("Block")
pause()
a.screenshot(ui, "floating-city")
move(ui)
attach(ui)
a.click(ui.pop if ui.pop.isVisible() else ui.findChild(QAbstractButton, "qt_dockwidget_floatbutton"))
pause()
move(ui)
ui.hide()
w.close_browsers()
pause()
for kind in ("SHP", "actor"):
    browser = w.browse(kind)
    pause()
    assert browser.isWindow() and browser.dock is None
    a.click(browser.pin)
    pause()
    assert browser.dock and browser.dock.allowedAreas() == Qt.NoDockWidgetArea
    a.click(browser.pin)
    pause()
    assert browser.isWindow() and browser.dock is None
    browser.hide()
w.close_browsers()
assert w.pane_order == ("front", "plan", "side", "3d") and w.selected == "player"
assert not w.dirty() and not w.history and not w.perspective.failure
w.default_layout()
w.panel("Scene")
scene.setFloating(True)
pause()
assert w.close()
w = a.open_map("motorway-workshop", 1320, 790)
scene = w.docks["Scene"]
pause()
move(scene)
attach(scene)
assert w.close()
if xcb:
    server.close()
a.dump("float", dict(platform=a.app.platformName(), ratio=scale, checked=checked))
print("Saved workspace, restart, tab group, City and independent browser docking passed")
