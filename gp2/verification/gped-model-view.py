#!/usr/bin/env python3
"""Inspect the combined catalogue or check either browser on a private display."""
from collections import Counter, defaultdict
from copy import deepcopy
from hashlib import sha256
import os
from pathlib import Path
import sys
import tempfile
import time
import traceback

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "editor"), str(ROOT)]
EXAMPLE = ROOT / "examples/gped/relay-shift.gped"
TOWER = "gp1/story/1/7936"
PAVEMENT = "gp2/story/1/5804"


def survey(target):
    from catalogue import entries
    from media import u16
    from world_assets import COMPACT_GROUND, COMPACT_LOD

    for kind in ("SHP", "actor", "TEX"):
        rows = entries(kind, target)
        print(kind, len(rows), "current kit", sum(lib == target for _, _, lib, _ in rows))
        if kind == "SHP":
            first, second = ({rid for _, _, lib, rid in rows if lib.game == game}
                             for game in ("gp1", "gp2"))
            print("IDs in both games", len(first & second),
                  "PC tower rows", sum(lib.game == "gp1" and rid == 7936 for _, _, lib, rid in rows))
        for game in ("gp1", "gp2"):
            items = [(lib, rid) for _, _, lib, rid in rows if lib.game == game]
            ids = Counter(rid for _, rid in items)
            print(game, len(items), "IDs", len(ids), "repeated IDs", sum(n > 1 for n in ids.values()))
            if kind == "SHP":
                digests = defaultdict(set)
                compact = 0
                for lib, rid in items:
                    raw = lib.get(rid)
                    digests[rid].add(sha256(raw).digest())
                    if game == "gp2" and u16(raw, 0) in (COMPACT_GROUND, COMPACT_LOD):
                        compact += 1
                print("IDs with different raw shapes", sum(len(v) > 1 for v in digests.values()),
                      "compact records", compact)


def catalogue_check(project):
    from asset_browser import BrowserIndex, PAGE, read_lists
    from catalogue import entries
    from project import source

    target = source(project)
    for mode, expected in (("SHP", 1966), ("actor", 634), ("TEX", 4609)):
        index = BrowserIndex(mode, target)
        index.filter(project)
        assert len(index.groups) == expected
        found = []
        for offset in range(0, expected, PAGE):
            index.page(offset)
            found.extend(row.key for group in index.visible for row in group)
        assert Counter(found) == Counter(r[0] for r in entries(mode, target))
        if mode == "SHP":
            assert {g[0].game for g in index.groups if g[0].rid == 7936} == {"GP1", "GP2"}
            index.filter(project, "GpCtClTower")
            assert len(index.groups) == 1 and index.matches == 22
            ref = index.groups[0][6]
            index.remember(ref, "Favourites")
            index.remember(ref, "Recent")
            assert read_lists()["SHP/Favourites"] == [ref.ref]
            index.filter(project, game="GP1", mission=ref.mission, scope="Favourites")
            assert index.groups == [[ref]]
            index.filter(project, scope="Terrain parts")
            assert index.matches == 916
            index.filter(project, scope="Used in map")
            assert index.groups[0][0].ref == TOWER
            index.filter(project, scope="Current kit")
            assert index.matches == 376
        if mode == "actor":
            index.filter(project, scope="Used in map")
            assert index.groups[0][0].key == "27"
        index.filter(project, sort=3, reverse=True)
        ids = [g[0].rid for g in index.groups]
        assert ids == sorted(ids, reverse=True)
    print("Source recovery, collisions, favourites, filters and full-catalogue sorting passed")


def qt_check(project):
    from PySide6.QtCore import QEvent, QPoint, QPointF, Qt, QTimer
    from PySide6.QtGui import QMouseEvent, QWheelEvent
    from PySide6.QtWidgets import QApplication, QPushButton
    from qt_studio import Studio
    from qt_views import ModelPreview

    app = QApplication(["gped-model-test"])

    def pump():
        end = time.monotonic() + .2
        while time.monotonic() < end:
            app.processEvents()
            time.sleep(.005)

    w = Studio(project, EXAMPLE)
    w.resize(1024, 700)
    w.show()
    pump()
    w.set_tool("Scenery")
    browser = w.choose_asset()
    pump()
    v = browser.model
    assert browser.isWindow() and not browser.isModal() and not browser.dock
    assert "Assets" not in w.docks
    browser.move(w.pos())
    pump()
    assert not browser.dock and browser.isWindow()
    browser.next.click()
    assert browser.index.offset == 300
    browser.prev.click()

    def frame(view):
        image = view.grabFramebuffer()
        assert view.isValid() and not image.isNull() and not view.failure, view.failure
        assert view.subject and len(view.gpu) == 1 and view.tex, view.model_error
        assert len({image.pixel(x, y) for x in range(0, image.width(), 8)
                    for y in range(0, image.height(), 8)}) > 10
        return image

    assert v.isVisible() and not v.visibleRegion().isEmpty()
    assert v.subject[0].game == "gp2"
    frame(v)
    browser.query.setText(TOWER)
    pump()
    initial = frame(v)
    assert v.subject[0].game == "gp1" and v.subject[1] == 7936
    assert browser.use.isEnabled() and browser.current.ref == TOWER
    camera = w.perspective
    eye = camera.eye.copy()
    state = (camera.yaw, camera.pitch, w.selected, len(w.history))
    original = deepcopy(w.p)

    def drag(button):
        for kind, point in ((QEvent.MouseButtonPress, QPointF(35, 42)),
                            (QEvent.MouseMove, QPointF(78, 63)),
                            (QEvent.MouseButtonRelease, QPointF(78, 63))):
            app.sendEvent(v, QMouseEvent(kind, point, point,
                                         Qt.NoButton if kind == QEvent.MouseMove else button,
                                         Qt.NoButton if kind == QEvent.MouseButtonRelease else button,
                                         Qt.NoModifier))

    drag(Qt.LeftButton)
    rotated = frame(v)
    assert rotated != initial
    app.sendEvent(v, QWheelEvent(QPointF(60, 60), QPointF(60, 60), QPoint(), QPoint(0, 120),
                                 Qt.NoButton, Qt.NoModifier, Qt.NoScrollPhase, False))
    assert v.zoom > 1 and frame(v) != rotated
    drag(Qt.RightButton)
    assert tuple(v.pan) == (43, 21)
    browser.reset.click()
    assert frame(v) == initial

    def enlarged():
        dialog = app.activeModalWidget()
        view = dialog.findChild(ModelPreview)
        assert view.subject == v.subject and view.width() > v.width()
        frame(view)
        dialog.accept()

    QTimer.singleShot(260, enlarged)
    browser.enlarge.click()
    browser.query.setText(PAVEMENT)
    pump()
    assert v.subject is None and v.model_error and not v.gpu and not v.tex
    assert not browser.use.isEnabled()
    browser.query.setText("no such entry")
    assert not v.isVisible() and not browser.use.isEnabled()
    browser.query.setText("gpctcltower")
    browser.source.setCurrentIndex(5)
    chosen = browser.current.ref
    assert chosen != TOWER and browser.source.count() == 22
    browser.star.click()
    browser.scope.setCurrentText("Favourites")
    assert browser.current.ref == chosen and browser.index.matches == 1
    browser.grid_button.click()
    pump()
    assert not browser.grid.item(0).icon().isNull()
    browser.grid_button.click()
    browser.scope.setCurrentIndex(0)
    assert browser.current.ref == chosen
    browser.order.setCurrentIndex(3)
    assert browser.current.ref == chosen
    actor = w.choose_actor()
    pump()
    assert actor.isWindow() and not actor.isModal() and browser.isVisible()
    frame(actor.model)
    actor.game.setCurrentIndex(1)
    pump()
    assert "joint tree" in actor.info.text() and not actor.use.isEnabled()
    frame(actor.model)
    for win in (actor, browser):
        win.pin.click()
        pump()
        assert win.dock and win.dock.isVisible() and not win.dock.isFloating()
        assert win.dock.allowedAreas() == Qt.NoDockWidgetArea
        frame(win.model)
    for win in (browser, actor):
        win.pin.click()
        pump()
        assert win.dock is None and win.isVisible() and win.isWindow()
        frame(win.model)
    assert browser.current.ref == chosen
    # A combined City has the independent textured construction viewer.
    blocks = w.browse("Block")
    deadline = time.monotonic() + 70
    while blocks.index is None and time.monotonic() < deadline:
        pump()
    assert blocks.index is not None, blocks.info.text()
    blocks.query.setText("W-M1/36")
    blocks.refresh()
    blocks.best()
    pump()
    assert blocks.isFloating() and blocks.viewer.isVisible()
    frame(blocks.viewer)
    blocks.close()
    other = w.browse("Target")
    assert not other.model.isVisible() and not other.image.pixmap().isNull()
    other.apply()
    assert other.mode == "TEX" and other.index.matches == 61938
    assert original == w.p and (eye == camera.eye).all()
    assert state == (camera.yaw, camera.pitch, w.selected, len(w.history))
    w.set_tool("Select")
    w.select("relay")
    w.browse("Replace")
    browser.query.setText(TOWER)
    pump()
    frame(v)
    w.panel("Properties")
    QTimer.singleShot(260, enlarged)
    next(b for b in w.props.widget().findChildren(QPushButton) if b.text() == "View in 3D…").click()
    assert w.p == original
    browser.query.setText(chosen)
    browser.apply()
    assert w.p["props"]["relay"]["asset"] == chosen
    from project import save
    dest = Path(os.environ["HOME"]) / "variant.gped"
    save(dest, w.p)
    assert load(dest)["props"]["relay"]["asset"] == chosen
    w.undo(False)
    assert w.p == original
    w.close()
    print("Qt model frames, controls, isolation, selection and compatibility passed")


def gtk_check(project):
    import gi
    gi.require_version("Gtk", "3.0")
    gi.require_version("Gdk", "3.0")
    from gi.repository import Gdk, GLib, Gtk
    from window import Studio
    from widgets import view_model

    def pump():
        end = time.monotonic() + .45
        while time.monotonic() < end:
            GLib.MainContext.default().iteration(False)
            time.sleep(.002)

    w = Studio(project, EXAMPLE)
    w.show_all()
    original = deepcopy(w.p)
    for kind in ("SHP", "actor", "TEX"):
        if kind == "TEX":
            def choose_slot():
                dialog = next(d for d in Gtk.Window.list_toplevels()
                              if isinstance(d, Gtk.Dialog) and d.get_visible())
                dialog.response(Gtk.ResponseType.OK)
                return False
            GLib.timeout_add(250, choose_slot)
            browser = w.material()
            assert browser.target.isdigit()
        else:
            browser = w.browse(kind)
        assert browser.window.get_visible() and not browser.window.get_modal()
        pump()
        assert browser.use.get_sensitive(), browser.desc.get_text()
        if kind == "SHP":
            browser.query.set_text(TOWER)
            pump()
            view = browser.preview
            assert view.subject[1] == 7936 and view.gpu and not view.failure
            window = browser.window.get_window()

            def pixels():
                return Gdk.pixbuf_get_from_window(window, 0, 0, window.get_width(),
                                                  window.get_height()).get_pixels()

            before = pixels()
            assert view.control("right") and view.control("+")
            pump()
            assert before != pixels()
            view.control("r")
            assert view.zoom == 1
            browser.query.set_text(PAVEMENT)
            pump()
            assert not view.subject and not view.gpu and not browser.use.get_sensitive()
        elif kind == "actor":
            assert browser.preview.gpu and browser.preview.subject
        if kind in ("SHP", "actor"):
            browser.query.set_text(TOWER if kind == "SHP" else "")
            pump()
            browser.grid_button.clicked()
            pump()
            assert browser.grid.get_model()[0][0] is not None
            browser.grid_button.clicked()
            browser.pin.clicked()
            pump()
            assert browser.docked and browser.preview.gpu
            browser.pin.clicked()
            pump()
            assert not browser.docked and browser.window.get_visible() and browser.preview.gpu
        browser.hide()
        pump()
    w.close_browsers()
    def close_view():
        dialog = next(d for d in Gtk.Window.list_toplevels()
                      if isinstance(d, Gtk.Dialog) and TOWER in d.get_title())
        assert dialog.get_visible()
        dialog.response(Gtk.ResponseType.CLOSE)
        return False

    GLib.timeout_add(350, close_view)
    view_model(w, TOWER)
    assert w.p == original
    print("GTK model frames, compatibility and material browser passed")


def fail(kind, error, tb):
    traceback.print_exception(kind, error, tb)
    os._exit(1)


if __name__ == "__main__":
    if sys.argv[1:] not in (["catalogue"], ["qt"], ["gtk"]):
        sys.exit("Choose catalogue, qt or gtk")
    with tempfile.TemporaryDirectory(prefix="gped-model-") as home:
        os.environ.update(HOME=home, SDL_AUDIODRIVER="dummy", GPED_MAP_LIBRARY=home + "/library",
                          GP1_CAMPAIGN_MAPS=home + "/gp1", GP2_CAMPAIGN_MAPS=home + "/gp2")
        for name in ("CONFIG", "STATE", "CACHE", "DATA"):
            os.environ["XDG_" + name + "_HOME"] = str(Path(home) / name.lower())
        from project import load, source

        example = load(EXAMPLE)
        if sys.argv[1] == "catalogue":
            survey(source(example))
            catalogue_check(example)
        else:
            sys.excepthook = fail
            (qt_check if sys.argv[1] == "qt" else gtk_check)(example)
