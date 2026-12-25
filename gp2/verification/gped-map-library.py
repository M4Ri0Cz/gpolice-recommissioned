#!/usr/bin/python3
"""Exercise native campaign Open, Save, Save As and Restore on private GTK."""
import os
from pathlib import Path
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "editor"), str(ROOT)]


def check():
    from gi import require_version
    require_version("Gtk", "3.0")
    from gi.repository import GLib, Gtk
    from map_library import library_root, maps_path, prepare
    from media import PcArchive, routes
    from build import linked_assets
    from copy import deepcopy
    from unittest.mock import patch
    import map_library
    from project import load, source
    from window import Studio

    root = library_root()
    assert root.is_relative_to(Path.home())
    example = ROOT / "examples/gped/relay-gp2.gped"
    host = Studio(load(example), example)
    host.show_all()

    def choose(action, folder, filename=None, cancel=False):
        # Wait for GTK's asynchronous directory listing before accepting a file.
        errors = []
        stage = "inspect"
        deadline = time.monotonic() + 10
        def respond():
            nonlocal stage
            chooser = next((w for w in Gtk.Window.list_toplevels()
                            if isinstance(w, Gtk.FileChooserDialog) and w.get_visible()), None)
            if chooser is None:
                return True
            try:
                assert time.monotonic() < deadline, (stage, chooser.get_filename(), filename)
                if stage == "inspect":
                    if chooser.get_current_folder() is None:
                        return True
                    assert chooser.get_current_folder() == str(folder), chooser.get_current_folder()
                    if cancel:
                        chooser.response(Gtk.ResponseType.CANCEL)
                        return False
                    if chooser.get_action() == Gtk.FileChooserAction.OPEN:
                        chooser.set_current_folder(str(filename.parent))
                        stage = "select"
                    else:
                        assert chooser.get_current_name() == (host.path.name if host.path else "Untitled.gped")
                        chooser.set_current_name(filename.name)
                        stage = "accept"
                elif stage == "select" and chooser.get_current_folder() == str(filename.parent):
                    chooser.select_filename(str(filename))
                    stage = "accept"
                elif stage == "accept":
                    if chooser.get_filename() == str(filename):
                        chooser.response(Gtk.ResponseType.OK)
                    elif chooser.get_action() == Gtk.FileChooserAction.OPEN:
                        chooser.select_filename(str(filename))
            except Exception as exc:
                errors.append(exc)
                chooser.response(Gtk.ResponseType.CANCEL)
                return False
            return True
        timer = GLib.timeout_add(200, respond)
        result = action()
        if GLib.MainContext.default().find_source_by_id(timer):
            GLib.source_remove(timer)
        if errors:
            raise errors[0]
        return result

    from custom_maps import custom_folder, new_map
    from custom_browser import Library
    host.install(new_map(), None)
    assert len(host.workspace.views) == 4 and not host.donors.get_visible()
    combined = custom_folder() / "Blank city.gped"
    assert choose(host.save, combined.parent, combined)
    assert load(combined) == host.p and host.campaign_slot is None
    browser = Library(host)
    assert combined in browser.paths and browser.project == host.p
    browser.d.destroy()
    stock = root / "gp2/Story 01 - Back on Patrol.gped"
    choose(host.open, combined.parent, stock)
    assert host.donors.get_visible() and host.campaign_slot is not None
    assert host.path == maps_path('gp2') / stock.name and host.p["title"] == "Back on Patrol"
    assert {p.name for p in root.iterdir()} == {"gp1", "gp2", "Custom"}
    pal_names = {(r.category, r.number): r.database_name if r.category == "bonus" else r.title
                 for r in routes()}
    for game, expected in (("gp1", 35), ("gp2", 45)):
        ids = set()
        for path in (root / game).glob("*.gped"):
            project = load(path)
            kit = source(project)
            assert kit.game == game.lower() and project["logic"] == "original" and kit.script
            ids.add((kit.category, kit.number))
            if game == "gp2":
                assert pal_names[kit.category, kit.number] == project["title"]
            else:
                assert path.stem == project["title"] == f"Mission {kit.number}"
        assert len(ids) == expected

    # GP1 has one native archive for all 35 routes. Compare the actual MOB
    # records after two saves, a failed publication, and a one-route restore.
    pc_paths = [maps_path("gp1") / f"Mission {n}.gped" for n in (1, 2)]
    originals = [load(path) for path in pc_paths]
    edits = []
    scripts = []
    for path, original in zip(pc_paths, originals):
        p = deepcopy(original)
        k = source(p)
        p["objects"]["player"] = {"x": k.entities["player"]["x"] + 8192}
        p.update(title="Test " + p["title"])
        map_library.publish(path, p, original)
        edits.append(p)
        scripts.append(linked_assets(p).changed[k.script_id][0])
    current = maps_path("gp1") / ".current"
    def check_scripts(expected):
        archive = PcArchive(current / ".native/data")
        try:
            for p, script in zip(edits, expected):
                k = source(p)
                assert archive.record(archive.group(k.group)[k.script_id])[0] == script
        finally:
            for stream in archive.files:
                stream.close()
    check_scripts(scripts)
    revision = current.resolve()
    with patch.object(map_library, "build_pc", side_effect=ValueError("test failure")):
        try:map_library.publish(pc_paths[0], edits[0], edits[0], restore=True)
        except ValueError as exc:assert str(exc) == "test failure"
        else:raise AssertionError("Failed build was published")
    assert current.resolve() == revision
    try:map_library.publish(pc_paths[0], originals[0], originals[0])
    except ValueError as exc:assert "changed on disk" in str(exc)
    else:raise AssertionError("Stale save was accepted")
    map_library.publish(pc_paths[0], edits[0], edits[0], restore=True)
    check_scripts([source(originals[0]).script, scripts[1]])

    initial = stock.read_bytes()
    host.change(lambda p: p.update(title="My patrol"))
    assert host.save() and load(stock)["title"] == "My patrol"
    assert not choose(lambda: host.save(True), root / "Custom", cancel=True)
    assert host.path == maps_path("gp2") / stock.name
    custom = root / "Custom/My patrol.gped"
    assert choose(lambda: host.save(True), custom.parent, custom) and host.path == custom
    host.change(lambda p: p.update(title="Second edit"))
    def unexpected(*args):
        raise AssertionError("Second Save requested a new path")
    chooser = host.choose_file
    host.choose_file = unexpected
    assert host.save() and load(custom)["title"] == "Second edit"
    host.choose_file = chooser
    choose(host.open, root, custom)
    assert host.path == custom and host.p["title"] == "Second edit"
    choose(host.open, root, stock)
    def confirm():
        for widget in Gtk.Window.list_toplevels():
            if isinstance(widget, Gtk.MessageDialog) and widget.get_visible():
                widget.response(Gtk.ResponseType.OK)
                return False
        return True
    GLib.timeout_add(50, confirm)
    from campaign_storage import pin_campaign, prepare_world, revision
    from media import CUE
    pin_campaign()
    pinned = revision()
    host.restore_retail()
    assert pinned.is_dir() and (pinned / ".native/story-1/mission.txt").read_text().startswith("My patrol")
    os.environ.pop("WOJ_CAMPAIGN_REVISION")
    retail = prepare_world(CUE, ROOT / ".local/native-mission", "story", 1)
    kit = source(host.p)
    assert (retail / f"{kit.script_id}.bin").read_bytes() == kit.script
    assert not prepare() and stock.read_bytes() == initial
    assert load(custom)["title"] == "Second edit"
    assert custom.exists()
    print("Opened all 80 campaign entries. Verified in-place Save, cancelled Save As, custom repeat Save and single-mission Restore.")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="gped-library-test-") as home:
        os.environ["HOME"] = home
        for key in ("CONFIG", "DATA", "STATE", "CACHE"):
            os.environ["XDG_" + key + "_HOME"] = str(Path(home) / key.lower())
        for game in ("gp1", "gp2"):
            os.environ[game.upper() + "_CAMPAIGN_MAPS"] = str(Path(home) / game / "maps")
        os.environ["GPED_MAP_LIBRARY"] = str(Path(home) / "Campaign Maps")
        check()
