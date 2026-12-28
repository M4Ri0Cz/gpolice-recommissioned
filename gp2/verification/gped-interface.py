"""Recreate the full desktop client area and check the command surfaces."""
import importlib.util
from pathlib import Path
import sys

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from PySide6.QtCore import Qt, QTimer, QPoint, QEvent
from PySide6.QtGui import QFont
from PySide6.QtWidgets import QToolButton
from custom_maps import new_map
from qt_commands import PLAY
from qt_theme import CHOICES

from qt_workspace import workspace_settings
a.app.setFont(QFont("Ubuntu Sans",11))
prefs = workspace_settings()
prefs.setValue("bindings/mission.stop", "Ctrl+Esc")
prefs.sync()
w = a.Studio(new_map())
assert w.registry["mission.stop"].shortcut().toString() == "Shift+F5"
assert w.prefs.value("bindings/mission.stop") == "Ctrl+Esc"
w.prefs.setValue("appearance", "Graphite")
w.prefs.setValue("scale", "Auto")
w.apply_style()
w.resize(1541,930)
w.show()
w.default_layout()
w.panel("Properties")
w.resizeDocks([w.docks["Properties"]],[270],Qt.Horizontal)
w.rows[0].setSizes([690,310])
w.split.setSizes([560,440])
w.set_tool("Paint")
w.commands["Within one block (8 × 8)"].trigger()
w.construction.hide()
w.activate("3d")
w.toolbar.faces[PLAY].setFocus(Qt.MouseFocusReason)
a.pump(12)
print("Reference", w.size().toTuple(), w.devicePixelRatioF(), w.fontInfo().family(), w.fontInfo().pixelSize(),w.fontMetrics().height(),w.toolbar.size().toTuple(),w.rail.width())
for b in [w.faces["Waypoint"], w.toolbar.faces["Check"], w.toolbar.faces[PLAY]]:
    print(b.text(), b.size().toTuple(), b.fontMetrics().horizontalAdvance(b.text()))
a.screenshot(w,"interface")
a.screenshot(w.rail,"rail")
a.screenshot(w.toolbar,"commands")
out = dict(scale=w.devicePixelRatioF(),font=w.fontInfo().family(),em=w.fontMetrics().height(),
           rail=w.rail.width(),sizes={},menus=[],layouts=[])
for name,b in {**w.faces,**w.toolbar.faces}.items():
    if not a.short(b):
        out["sizes"][name]=[b.width(),b.height(),b.fontMetrics().horizontalAdvance(b.text())]
if not hasattr(w.faces["Road"], "set_options"):
    a.dump("interface",out)
    w.close()
    sys.exit(0)

from PySide6.QtCore import QSignalBlocker
from PySide6.QtGui import QFontMetrics, QContextMenuEvent
from PySide6.QtWidgets import QAbstractButton
assert w.workshop_name.text()=="Road" and w.workshop_name.isVisible()
assert w.property_pages.currentIndex()==1 and not w.props.isVisible()
w.construction.pick("0/7")
a.pump()
assert "0/7" in w.workshop_target.text()
a.screenshot(w.property_pages,"target")

def invoke_menu(b, action):
    menu=b.menu()
    opened=[]
    pressed=[]
    def popped():
        opened.append(len(menu.actions()))
        QTimer.singleShot(15,menu.hide)
    def main():
        pressed.append(True)
    menu.aboutToShow.connect(popped)
    b.clicked.connect(main)
    action()
    a.pump(2)
    menu.aboutToShow.disconnect(popped)
    b.clicked.disconnect(main)
    assert len(opened)==1 and opened[0]>0 and not pressed,(b.text(),opened,pressed)
    assert not b.isDown() and not w.history and not w.process
    out["menus"].append([b.accessibleName(), opened[0]])

def fold(b):
    assert b.isEnabled() and not a.short(b), b.text()
    assert b.options is b.menu()
    seen=[]
    def primary():
        seen.append(1)
    b.clicked.connect(primary)
    was=b.isChecked()
    with QSignalBlocker(b.defaultAction()):
        for pos in [(b.width()-6,b.height()-6),(b.width()-5,5),b.rect().center().toTuple()]:
            a.click(b,pos)
            assert not b.menu().isVisible()
        b.defaultAction().setChecked(was)
        b.setChecked(was)
    b.clicked.disconnect(primary)
    assert len(seen)==3, (b.text(), seen)
    for pos in [b.rect().center(),QPoint(b.width()-6,b.height()-6)]:
        def context():
            a.app.sendEvent(b, QContextMenuEvent(QContextMenuEvent.Mouse, pos, b.mapToGlobal(pos)))
        invoke_menu(b,context)

def inspect_faces():
    for b in [*w.faces.values(),*w.toolbar.faces.values(),w.scope_button,w.camera.selector]:
        if a.short(b):
            continue
        assert b.height()>0 and b.width()>0
        if b in w.toolbar.faces.values():
            assert b.geometry().right() < w.toolbar.width(),(b.text(),b.geometry(),w.toolbar.width())
        if b.toolButtonStyle()!=Qt.ToolButtonIconOnly:
            width=QFontMetrics(b.face_font()).horizontalAdvance(b.text())
            if b in w.faces.values():
                assert width+10<=b.width(),(b.text(),width,b.width())
            elif b in w.toolbar.faces.values():
                assert width+b.iconSize().width()+b.unit(5)+int(bool(b.menu()))*b.unit(10)<=b.width(),b.text()
    play=w.toolbar.faces[PLAY]
    assert not a.short(play) and play.text() in ("Play","Stop")
    assert play.mapTo(w.toolbar,play.rect().topRight()).x() <= w.toolbar.width()-5
    assert not w.rail.horizontalScrollBar().maximum()
    assert not w.perspective.failure

inspect_faces()
for name in ("Block","Paint","Road","Prefab","Contents"):
    fold(w.faces[name])
w.set_tool("Select")
a.pump()
assert w.props.isVisible()
for name in ("Scenery","Actor","Waypoint","Lamp"):
    fold(w.faces[name])
for name in ("Check", PLAY):
    b=w.toolbar.faces[name]
    fold(b)
for b in (w.toolbar.faces["Browse"],w.camera.selector,w.scope_button):
    invoke_menu(b,lambda:a.click(b))
b=w.faces["Waypoint"]
invoke_menu(b,lambda:a.key(b,Qt.Key_F10,Qt.ShiftModifier))
invoke_menu(b,lambda:a.key(b,Qt.Key_Menu))
a.click(b,(b.width()-6,b.height()-6))
assert w.tool=="Waypoint" and w.rapid.fields and not w.history
a.screenshot(w.props,"object")
w.set_tool("Select")
w.set_playing(True)
a.pump(4)
assert w.toolbar.faces[PLAY].text()=="Stop"
assert w.toolbar.faces[PLAY].width()==out["sizes"][PLAY][0]
a.screenshot(w.toolbar,"stop")
assert w.camera.play_hints.isVisible()
assert not w.camera.info.isVisible() and not w.camera.selector.isVisible()
assert w.camera.play_hints.text() == "F8 Release mouse  ·  Shift+F5 Stop Play"
frame = w.frames["3d"]
assert frame.grab(frame.rect().adjusted(0, 0, 0, w.game_stack.y()-frame.height())).save(
    str(a.home/"play-bar.png"))
w.set_playing(False)
a.pump(4)
assert w.toolbar.faces[PLAY].text()=="Play"
for theme in ("Graphite","System"):
    w.prefs.setValue("appearance",theme)
    for scale in ("Auto","150","200"):
        w.prefs.setValue("scale",scale)
        w.apply_style()
        for width,height in ((520,375),(1024,700),(1366,768),(1541,930)):
            w.resize(width,height)
            w.default_layout()
            a.pump(6)
            inspect_faces()
            play=w.toolbar.faces[PLAY]
            out["layouts"].append([theme,scale,width,height,w.width(),w.height(),
                                   w.rail.width(),play.width(),play.height(),w.faces["Waypoint"].width()])
            if width==520 and scale=="200":
                with QSignalBlocker(play.defaultAction()):
                    fold(play)
                a.screenshot(w,"compact-"+theme)
            if width==1366 and scale=="Auto":
                a.screenshot(w,"desktop-"+theme)
assert not w.history and not w.dirty() and not w.recovery.folder
out["play_bars"] = []
for theme in CHOICES:
    w.prefs.setValue("appearance", theme)
    for scale in ("Auto", "150", "200"):
        w.prefs.setValue("scale", scale)
        w.apply_style()
        w.resize(1366, 768)
        w.default_layout()
        a.pump(5)
        w.set_playing(True)
        for size in (750, 340, 230, 165):
            w.rows[0].setSizes([size, max(1, w.rows[0].width()-size)])
            a.pump(6)
            header = w.camera.play_hints
            lines = header.text().splitlines()
            assert header.isVisible() and "F8" in header.text() and "Shift+F5" in header.text()
            assert header.geometry().bottom() < w.game_stack.geometry().top()
            bounds = header.contentsRect()
            fm = header.fontMetrics()
            print("Header",theme,scale,bounds.width(),bounds.height(),lines)
            assert max(fm.horizontalAdvance(line) for line in lines) <= bounds.width()
            assert len(lines)*fm.height() <= bounds.height()+1
            assert "Release" in header.text() and "Stop" in header.text()
            if size == 165 and theme == "System":
                assert frame.grab(frame.rect().adjusted(0, 0, 0, w.game_stack.y()-frame.height())).save(
                    str(a.home/f"play-bar-{scale}.png"))
            out["play_bars"].append([theme, scale, bounds.width(), bounds.height(), lines])
        w.set_playing(False)
        a.pump(4)
        assert not header.isVisible() and w.camera.selector.isVisible() and w.camera.info.isVisible()
w.external = True
w.set_playing(True)
a.pump(4)
assert not w.camera.play_hints.isVisible()
w.set_playing(False)
a.dump("interface",out)
print("Menu activations",len(out["menus"]),"layouts",len(out["layouts"]))
w.close()

