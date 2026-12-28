"""Exercise theme changes through the real settings form on an isolated display."""
import importlib.util
from pathlib import Path
from hashlib import sha256
import sys

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from PySide6.QtCore import Qt, QTimer
from PySide6.QtGui import QColor, QFont, QPalette, QContextMenuEvent
from PySide6.QtWidgets import QComboBox, QWidget
from custom_maps import new_map
from qt_commands import PLAY
from qt_theme import CHOICES, DARK, LIGHT, RECOMMISSIONED, UNREALED, theme_name
from qt_workspace import workspace_settings

a.app.setFont(QFont("Ubuntu Sans", 11))
initial = a.app.palette()
prefs = workspace_settings()
assert CHOICES == ("Recommissioned", "Corsair (Light)", "Corsair (Dark)", "UnrealED", "System")
assert theme_name("Graphite") == RECOMMISSIONED.name
assert all(theme_name(key) == DARK.name for key in (None, "", "unknown"))
assert all(theme_name(key) == key for key in CHOICES)
assert not prefs.contains("appearance")
first = a.Studio(new_map())
assert first.theme is DARK and not prefs.contains("appearance")
assert first.faces["Waypoint"].theme is DARK and first.toolbar.faces[PLAY].theme is DARK
assert a.app.palette().color(QPalette.Base).name() == DARK.field
first.close()
print("Fresh profile selected Corsair (Dark) without writing a preference")
prefs.setValue("appearance", "Graphite")
prefs.setValue("scale", "Auto")
w = a.Studio(new_map())
w.resize(1541, 930)
w.show()
w.default_layout()
w.panel("Properties")
w.resizeDocks([w.docks["Properties"]], [270], Qt.Horizontal)
w.rows[0].setSizes([690, 310])
w.split.setSizes([560, 440])
w.set_tool("Paint")
w.commands["Within one block (8 × 8)"].trigger()
w.construction.hide()
w.activate("3d")
a.pump(12)
out = dict(platform=a.app.platformName(), ratio=w.devicePixelRatioF(), controls={}, checks=[], contrast={})
short = {RECOMMISSIONED.name: "recommissioned", LIGHT.name: "light", DARK.name: "dark", UNREALED.name: "unrealed", "System": "system"}


def contrast(fg, bg):
    def luminance(rgb):
        channels = QColor(rgb).getRgbF()[:3]
        return sum(weight*(n/12.92 if n <= .04045 else ((n+.055)/1.055)**2.4)
                   for weight, n in zip((.2126, .7152, .0722), channels))
    dim, bright = sorted([luminance(c) for c in (fg, bg)])
    return (bright+.05)/(dim+.05)


for t in (RECOMMISSIONED, LIGHT, DARK, UNREALED):
    pairs = ((t.text,t.surface), (t.text,t.field), (t.text,t.button), (t.text,t.alternate),
             (t.command,t.tile), (t.command,t.toolbar), (t.category,t.rail),
             (t.active_text,t.checked), (t.selection_text,t.selection), (t.text,t.button_hover),
             (t.warning,t.field), (t.warning,t.alternate), (t.primary_text,t.primary),
             (t.readout,t.pane), (t.pane_label,t.pane), (t.workshop_title,t.surface),
             (t.play.text,t.play.background), (t.stop.text,t.stop.background))
    pairs += ((t.plan.lettering,t.plan.legend), (t.elevation.lettering,t.elevation.background),
              (t.checked_text,t.checked))
    pairs += tuple((ink,t.pane) for ink in (t.axes or ()))
    ratios = [contrast(*pair) for pair in pairs]
    assert min(ratios) >= 4.5, (t.name, pairs[ratios.index(min(ratios))], min(ratios))
    out["contrast"][t.name] = [round(x, 2) for x in ratios]


def switch(name, cancel=False):
    previous = w.theme.name
    saved = prefs.value("appearance")

    def choose():
        dialog = a.app.activeModalWidget()
        theme, scale = dialog.findChildren(QComboBox)
        assert tuple(theme.itemText(i) for i in range(theme.count())) == CHOICES
        assert theme.currentText() == previous and scale.currentText() == "Auto"
        theme.setCurrentText(name)
        if cancel:
            dialog.reject()
        else:
            dialog.accept()

    QTimer.singleShot(40, choose)
    w.appearance()
    a.pump(10)
    assert w.theme.name == (previous if cancel else name)
    assert prefs.value("appearance") == (saved if cancel else name)
    assert prefs.value("scale") == "Auto"
    if w.theme in (LIGHT, DARK, UNREALED):
        assert a.app.palette().color(QPalette.Base).name() == w.theme.field
    else:
        assert a.app.palette() == initial
    if w.theme is UNREALED:
        accent = "#303b9f"
        assert a.app.palette().color(QPalette.Highlight).name() == accent
        assert w.theme.checked == w.map.colours.selection == w.theme.pane_active == accent
        assert all(v.colours.selected == accent for v in w.elevations.values())
    assert not w.history and not w.dirty() and not w.perspective.failure


def positions(parent):
    return {b: b.geometry().getRect() for b in parent.findChildren(QWidget)
            if b.isVisible() and not b.isWindow() and b.window() is parent.window()}


def compare(name, ref, parent):
    actual = positions(parent)
    changed = [(type(b).__name__, b.objectName(), rect, actual.get(b))
               for b, rect in ref.items() if rect != actual.get(b)]
    assert not changed and len(actual) == len(ref), (name, len(actual), len(ref), changed[:6])
    out["checks"].append([name, w.theme.name, len(actual)])


def menu(b):
    popup = b.menu()
    opened = []

    def check():
        assert popup.isVisible()
        popup.setActiveAction(next(item for item in popup.actions() if item.isEnabled()))
        a.screenshot(popup, short[w.theme.name]+"-menu")
        popup.hide()

    def opening():
        opened.append(True)
        # An injected event has no Wayland input serial. Check dispatch and
        # colours there, and capture the mapped menu on the X11 test display.
        assert popup.actions() and popup.palette().color(QPalette.Window).name() == w.theme.surface
        if a.app.platformName() == "wayland":
            QTimer.singleShot(0, popup.hide)
        else:
            QTimer.singleShot(55, check)

    popup.aboutToShow.connect(opening)
    point = b.rect().bottomRight()
    a.app.sendEvent(b, QContextMenuEvent(QContextMenuEvent.Mouse, point, b.mapToGlobal(point)))
    popup.aboutToShow.disconnect(opening)
    assert opened == [True] and not popup.isVisible() and not w.process
    a.pump(5)


def form(name, launch):
    def inspect():
        dlg = a.app.activeModalWidget()
        a.screenshot(dlg, short[w.theme.name]+"-"+name)
        dlg.reject()
    QTimer.singleShot(90, inspect)
    launch()
    a.pump(4)


def drawings():
    # Check actual Cairo rasters including the area beyond the district.
    result = {}
    for key in ("plan", "side", "front"):
        v = w.views[key]
        assert v.isVisible() and not v.drawing_error
        assert v.colours == (w.theme.plan if key == "plan" else w.theme.elevation)
        frame = v.background
        assert frame and not frame.isNull()
        ink = QColor(v.colours.background).rgb()
        assert any(frame.pixel(x,y) == ink for y in range(12) for x in range(12)), key
        assert v.indicator.testAttribute(Qt.WA_TransparentForMouseEvents)
        result[key] = sha256(frame.constBits()).hexdigest()
    if w.theme is UNREALED:
        assert w.theme.plan.background == w.theme.elevation.background == "#a3a3a3"
    else:
        assert contrast(w.theme.plan.background, w.theme.elevation.background) >= 4.5
        assert QColor(w.theme.plan.background).lightness() < QColor(w.theme.elevation.background).lightness()
    return result


def check_grids():
    assert w.grid.isChecked()
    grid = drawings()
    snap = w.snap
    w.grid.setChecked(False)
    a.pump(6)
    plain = drawings()
    assert all(plain[key] != grid[key] for key in grid)
    w.grid.setChecked(True)
    a.pump(6)
    assert drawings() == grid and w.snap == snap
    return grid


out["grids"] = {}
switch(LIGHT.name, cancel=True)
assert w.theme is RECOMMISSIONED and prefs.value("appearance") == "Graphite"
workspace = positions(w)
for name in CHOICES:
    switch(name)
    compare("workspace", workspace, w)
    tag = short[name]
    out["grids"][name] = check_grids()
    a.screenshot(w, tag)
    a.screenshot(w.toolbar, tag+"-commands")
    a.screenshot(w.rail, tag+"-rail")
    out["controls"][name] = [w.width(), w.height(), w.rail.width(),
                             *a.size(w.faces["Waypoint"]), *a.size(w.toolbar.faces[PLAY])]
    print(name, out["controls"][name])
    menu(w.toolbar.faces[PLAY])
    form("display", w.appearance)
    w.set_playing(True)
    a.pump(5)
    a.screenshot(w.toolbar, tag+"-stop")
    assert w.toolbar.faces[PLAY].text()=="Stop"
    bar = w.camera.play_hints
    assert bar.isVisible() and bar.text() == "F8 Release mouse  ·  Shift+F5 Stop Play"
    assert bar.palette().windowText().color() == QColor(w.theme.pane_label)
    assert bar.fontMetrics().horizontalAdvance(bar.text()) <= bar.contentsRect().width()
    frame = w.frames["3d"]
    image = frame.grab(frame.rect().adjusted(0, 0, 0, w.game_stack.y()-frame.height()))
    assert image.save(str(a.home/(tag+"-play-bar.png")))
    ratio = contrast(w.theme.pane_label, w.theme.pane)
    out.setdefault("play_bar", {})[name] = [w.theme.pane_label, w.theme.pane, round(ratio, 2)]
    print("Play bar", name, out["play_bar"][name])
    if name != "System":
        assert ratio >= 4.5
    w.set_playing(False)
    a.pump(5)
assert len(set(map(tuple, out["controls"].values()))) == 1

for key in ("plan","side","front"):
    assert len({out["grids"][name][key] for name in short if name != "System"}) == 4

if "--quick" not in sys.argv:
    w.set_tool("Select")
    a.pump(5)
    scenery, actor = w.browse("SHP"), w.browse("actor")
    for b in (scenery, actor):
        for i in range(min(len(b.index.visible), 50)):
            b.tree.setCurrentItem(b.tree.topLevelItem(i))
            if b.use.isEnabled():
                break
        assert b.use.isEnabled()
    a.pump(10)
    frozen = [(b, positions(b), b.tree.currentItem()) for b in (scenery, actor)]
    for name in CHOICES:
        switch(name)
        for b, pos, selected in frozen:
            assert b.tree.currentItem() is selected and b.use.isEnabled()
            compare(b.mode, pos, b)
            assert b.query.palette().color(QPalette.Base).name() == w.theme.field
            if w.theme in (LIGHT, DARK, UNREALED):
                placeholder = b.query.palette().color(QPalette.PlaceholderText)
                assert placeholder.name() == w.theme.disabled and placeholder.alpha() == 255, placeholder
            a.screenshot(b, short[name]+"-"+b.mode)
        form("new", w.new)
        form("graphics", w.graphics_settings)
    actor.hide()
    scenery.toggle_dock()
    a.pump(10)
    docked = positions(scenery.panel)
    for name in (DARK.name, LIGHT.name, UNREALED.name, RECOMMISSIONED.name):
        switch(name)
        compare("docked", docked, scenery.panel)
    scenery.toggle_dock()
    scenery.hide()
    path = a.maps / "motorway-workshop.gped"
    w.add_document(a.load(path), path)
    w.show_views("Four", "plan")
    w.select("player")
    w.focus()
    a.pump(10)
    # Busy terrain and cached tiles must switch back without a camera nudge.
    selected, region = w.selection, w.region_id
    pose = (w.map.cx, w.map.cz, w.map.zoom, w.snap)
    out["workshop"] = {}
    for name in (*CHOICES, RECOMMISSIONED.name):
        switch(name)
        assert selected == w.selection and region == w.region_id
        assert pose == (w.map.cx, w.map.cz, w.map.zoom, w.snap)
        assert not any(v.drawing_error for v in (w.map, *w.elevations.values()))
        tile = sha256(w.map.background.constBits()).hexdigest()
        assert out["workshop"].setdefault(name, tile) == tile
        a.screenshot(w, short[name]+"-workshop")
    assert len({out["workshop"][n] for n in short if n != "System"}) == 4
    w.commands["Block"].trigger()
    city = w.construction
    a.wait(lambda: city.index is not None, 150)
    city.pick("0/27")
    city.open_seams()
    a.pump(8)
    revision = city.report_revision
    flags = [city.section.topLevelItem(i) for i in range(city.section.topLevelItemCount())
             if city.section.topLevelItem(i).data(3, Qt.ForegroundRole) is not None]
    assert flags and revision
    city.samples.topLevelItem(0).setSelected(True)
    city.probe_selected()
    assert city.samples.topLevelItem(0).text(3) == "clear"
    a.pump(6)
    ref = positions(city)
    for name in CHOICES:
        switch(name)
        compare("city", ref, city)
        assert city.report_revision == revision and city.samples.topLevelItem(0).text(3) == "clear"
        assert all(item.foreground(3).color().name() == w.theme.warning for item in flags)
        assert city.section.palette().color(QPalette.Base).name() == w.theme.field
        a.screenshot(city, short[name]+"-city")
    city.hide()
    w.set_tool("Waypoint")
    a.pump(6)
    w.rapid.fields["name"].setText("Retain me")
    active = positions(w)
    for name in CHOICES:
        switch(name)
        compare("waypoint", active, w)
        assert w.rapid.fields["name"].text() == "Retain me"
        a.screenshot(w.props, short[name]+"-properties")

    # Change theme while two panes are hidden, then restore them on an orbital map.
    w.set_tool("Select")
    path = a.maps / "orbital-formation.gped"
    w.add_document(a.load(path), path)
    w.show_views("Pair", "side")
    switch(UNREALED.name)
    w.show_views("Single", "plan")
    a.pump(6)
    assert w.map.colours is UNREALED.plan and not w.map.drawing_error
    switch(DARK.name)
    w.show_views("Four", "plan")
    a.pump(8)
    assert all(v.colours is DARK.elevation and not v.drawing_error for v in w.elevations.values())
    assert not w.map.drawing_error and not w.region()
    a.screenshot(w, "orbital-restored")
    w.tabs.setCurrentIndex(1)
    a.pump(8)

    # Check short, wide and reference windows without reopening the map.
    for scale in ("Auto", "100", "125", "150", "175", "200"):
        prefs.setValue("scale", scale)
        for width, height in ((520,375), (1366,768), (1541,930)):
            prefs.setValue("appearance", RECOMMISSIONED.name)
            w.apply_style()
            w.resize(width, height)
            w.default_layout()
            a.pump(12)
            reference = positions(w)
            for name in (LIGHT.name, DARK.name, UNREALED.name, "System", RECOMMISSIONED.name):
                prefs.setValue("appearance", name)
                w.apply_style()
                a.pump(10)
                compare(f"{scale}/{width}", reference, w)
                assert not a.short(w.toolbar.faces[PLAY]) and not w.rail.horizontalScrollBar().maximum()
                if scale=="200" and width==1541:
                    form("large-display", w.appearance)
    prefs.setValue("scale", "Auto")
    w.apply_style()
    a.pump(6)

switch(DARK.name)
prefs.sync()
assert not w.history and not w.recovery.folder
w.close()
again = a.Studio(new_map())
assert again.theme is DARK
again.close()
prefs.setValue("appearance", LIGHT.name)
explicit = a.Studio(new_map())
assert explicit.theme is LIGHT
explicit.close()
prefs.setValue("appearance", UNREALED.name)
classic = a.Studio(new_map())
assert classic.theme is UNREALED and classic.map.colours.light
classic.close()
out["defaults"] = dict(fresh=first.theme.name, saved=explicit.theme.name, legacy=theme_name("Graphite"))
a.dump("themes", out)
print("Themes passed", len(out["checks"]), "geometry comparisons")
