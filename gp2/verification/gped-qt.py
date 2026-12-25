#!/usr/bin/env python3
"""Exercise the Qt workspace on a private display. Requires both native games."""

import argparse
from copy import deepcopy
import os
from pathlib import Path
import sys
import tempfile
import time
import traceback

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "editor"))


def exercise(play, output):
    from PySide6.QtCore import QTimer
    from PySide6.QtWidgets import QApplication, QDialog, QComboBox
    from qt_studio import Studio
    from project import load
    from custom_maps import require_games, new_map
    from recovery import available
    from media import ROOT
    from authoring import TOOLS

    require_games(editor=True)
    app = QApplication(["gped-test"])

    def pump(seconds=0.12):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            app.processEvents()
            time.sleep(0.01)

    def wait(test, seconds):
        until = time.monotonic() + seconds
        while not test() and time.monotonic() < until:
            pump(0.05)
        assert test(), w.statusBar().currentMessage()

    def fail(kind, err, tb):
        traceback.print_exception(kind, err, tb)
        os._exit(1)

    sys.excepthook = fail

    def dialog(fn):
        def action():
            d = app.activeModalWidget()
            assert isinstance(d, QDialog)
            fn(d)

        QTimer.singleShot(150, action)

    path = ROOT / "examples/gped/relay-shift.gped"
    w = Studio(load(path), path)
    assert "gi.repository.Gtk" not in sys.modules
    w.resize(1260, 740)
    w.show()
    pump(0.6)
    assert tuple(w.tools) == TOOLS and w.mode == "Four"
    assert all(v.isVisible() for v in w.views.values())
    assert all(v.drawing_error is None for v in (w.map, *w.elevations.values()))
    cam = w.perspective
    assert cam.isValid() and cam.preview and cam.preview.target and not cam.failure, cam.failure
    assert w.check(), w.statusBar().currentMessage()
    if output:
        w.grab().save(str(output / "workspace.png"))

    def pick():
        pump(0.3)
        x, y, *_ = next(row for row in cam.pick if row[2] == "player")
        assert cam.geometry_at(x, y) == "player", (x, y, cam.geometry_at(x, y))

    pick()
    w.show_views("Pair", "side")
    w.select("approach")
    w.focus()
    w.maximise("front")
    w.panel("Scene")
    w.docks["Scene"].setFloating(True)
    w.save_layout("layouts/Scene")
    w.default_layout()
    w.restore_layout("layouts/Scene")
    assert w.mode == "Single" and w.active == "front" and w.docks["Scene"].isFloating()
    w.maximise("front")
    assert w.mode == "Pair" and w.selected == "approach"
    w.default_layout()
    pump()
    w.resize(1024, 700)
    pump()
    assert w.width() <= 1024 and w.height() <= 700
    assert not cam.failure
    print("Four retained views, dock restore, compact layout and GL picking passed", flush=True)
    initial = deepcopy(w.p)
    w.add_document(new_map())
    w.set_tool("Paint")
    player = w.scene["player"]
    x, z = player["x"], player["z"]
    w.place(x, z)
    assert len(w.p["cells"]) == 1
    w.undo(False)
    assert not w.p["cells"]
    w.undo(True)
    assert w.p["cells"]
    for name in ("Waypoint", "Lamp"):
        w.set_tool(name)
        w.place(x + 2048, z)
        assert w.selected.startswith("point" if name == "Waypoint" else "lamp")
    w.set_tool("Select")
    w.select_many(["point1", "lamp1"])
    w.translate(0, 2048, 0)
    assert w.scene["point1"]["y"] == 4096
    w.duplicate()
    assert len(w.selection) == 2
    w.delete()
    assert not w.selection
    assert not available()
    blocks = w.browse("Block")
    assert w.scope=="Objects" and not blocks.use.isEnabled()
    w.enter_scope("Cells")
    blocks.pick(next(iter(w.p["cells"])))
    assert blocks.use.isEnabled()
    blocks.apply()
    w.set_tool("Select")
    for kind in ("SHP", "actor"):
        browser = w.browse(kind)
        for i in range(min(len(browser.index.visible), 50)):
            browser.tree.setCurrentItem(browser.tree.topLevelItem(i))
            if browser.use.isEnabled():
                break
        assert browser.use.isEnabled(), browser.info.text()
        browser.apply()
        w.place(x + 8192, z)
        assert w.selected and w.selected.startswith("prop" if kind == "SHP" else "actor"), (
            w.statusBar().currentMessage()
        )
    assert len(w.p["props"]) == 1
    w.set_tool("Select")
    w.script.appendPlainText("bogus_command")
    assert not w.commit_script() and w.problems.count()
    w.goto_problem(w.problems.item(0))
    assert "bogus_command" in w.script.textCursor().selectedText()
    w.set_script()
    dest = Path(os.environ["HOME"]) / "round-trip.gped"
    w.path = dest
    assert w.save_map() and load(dest) == w.p
    w.tabs.setCurrentIndex(0)
    assert not w.browsers
    assert w.p == initial and w.selected == "approach"
    w.close_document(1)
    assert w.p == initial
    print(
        "Paint, placement, asset previews, group movement, history, diagnostics, tabs and save passed",
        flush=True,
    )
    w.add_document(new_map("Orbital"))
    dialog(lambda d: d.reject())
    w.sectors()
    pump(0.4)
    assert not cam.failure
    w.close_document(1)
    dialog(lambda d: d.accept())
    w.library()
    assert w.path == path and len(w.documents) == 1
    import map_library

    issues = map_library.prepare()
    assert not issues, issues
    for game in ("gp1", "gp2"):
        item = next(map_library.stock_entries(game))
        file = map_library.maps_path(game) / (item[2] + ".gped")
        w.add_document(load(file), file)
        assert w.commands["Restore retail mission…"].isEnabled()
        dialog(lambda d: d.reject())
        w.show_script()
        assert w.p["logic"] == "original"
        w.close_document(1)
    assert w.p == initial
    print("Custom library and both campaign event editors passed", flush=True)
    for fn in (w.mission_settings, w.domes, w.new, w.appearance, w.shortcut_editor, w.palette):
        dialog(lambda d: d.reject())
        fn()

    def graphics(d):
        import graphics as profile
        effects = d.findChild(QComboBox, "Graphics.Effects")
        assert effects.isEnabled() == profile.pc_effects_available()
        gl = d.findChild(QComboBox, "Native.OpenGLVersion")
        initial_gl = gl.currentText()
        gl.setCurrentText("2.1")
        assert not effects.model().item(effects.findText("medium")).isEnabled()
        gl.setCurrentText(initial_gl)
        d.findChild(QComboBox, "Graphics.GammaCorrection").setCurrentText("+2")
        d.accept()

    dialog(graphics)
    w.graphics_settings()
    assert w.graphics["Graphics.GammaCorrection"] == "+2"
    w.default_layout()
    w.show_views("Four", "plan")
    pump()
    print("Orbital, authoring dialogs and graphics Apply passed", flush=True)
    if play:
        w.swap_panes("3d", "front")
        w.show_views("Pair", "side")
        pump()
        start = w.layout_spec()
        assert w.visible_keys() == ("front", "side")
        dialog(lambda d: d.done(2))
        w.library()
        try:
            wait(lambda: w.surface.window_id is not None or w.process is None, 65)
            assert w.process and w.game_stack.currentWidget() is w.surface, (
                w.statusBar().currentMessage()
            )
            wait(lambda: bool(w.debug.data) or not w.process, 50)
            assert w.process and w.debug.data, w.statusBar().currentMessage()
            assert w.mode == "Single" and w.active == "3d"
            assert w.pane_order == tuple(start["order"])
            run = w.run_dir
            ini = (run / "run/home/config/GPoliceWOJ.ini").read_text()
            assert "GammaCorrection = +2" in ini and w.trace.count()
            print("Embedded native player, private INI and live mission data passed", flush=True)
            w.restart()
            wait(lambda: w.process is not None and w.run_dir != run and bool(w.debug.data), 65)
            assert not run.exists() and w.surface.window_id
            run = w.run_dir
            print("Restart rebuilt a private draft and reattached the player", flush=True)
        finally:
            w.stop()
        pump(0.4)
        assert not run.exists() and not w.process and w.game_stack.currentWidget() is cam
        assert w.mode == start["mode"] and w.active == start["active"] and w.p == initial
        assert w.selected == "approach" and not cam.failure
        assert w.pane_order == tuple(start["order"]) and w.visible_keys() == ("front", "side")
        w.show_views("Four", "3d")
        pump()
        assert w.rows[1].widget(1) is w.frames["3d"] and cam.isValid()
        print("Custom grid, elevation pair, embedded Play, restart and restore passed", flush=True)
    w.close()
    pump()
    reopened = Studio(load(path), path)
    reopened.show()
    pump(0.4)
    assert reopened.mode == "Four" and reopened.graphics["Graphics.GammaCorrection"] == "+2"
    if play:
        assert reopened.pane_order == tuple(start["order"])
    reopened.close()
    pump()
    print("Qt workspace passed", flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--play", action="store_true")
    ap.add_argument("--output", type=Path)
    a = ap.parse_args()
    if a.output:
        if not a.output.resolve().is_relative_to((ROOT / ".local").resolve()):
            ap.error("Keep captures under gp2/.local")
        a.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="gped-qt-test-") as temp:
        os.environ.update(
            HOME=temp,
            SDL_AUDIODRIVER="dummy",
            GPED_MAP_LIBRARY=temp + "/library",
            GP1_CAMPAIGN_MAPS=temp + "/gp1",
            GP2_CAMPAIGN_MAPS=temp + "/gp2",
        )
        for var in ("CONFIG", "STATE", "CACHE", "DATA"):
            os.environ["XDG_" + var + "_HOME"] = str(Path(temp) / var.lower())
        exercise(a.play, a.output)
