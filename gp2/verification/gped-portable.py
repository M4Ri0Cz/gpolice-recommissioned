"""Run through gped-tools-private.sh in a disposable profile only."""
from copy import deepcopy
from pathlib import Path
import importlib.util
import os
import json
import sys
import resource
from time import perf_counter
from statistics import median
from math import ceil

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from project import load, save
from custom_maps import custom_folder, new_map

samples = {}


def time_call(key, fn, *args):
    before = perf_counter()
    result = fn(*args)
    samples.setdefault(key, []).append(round((perf_counter()-before)*1000, 4))
    return result


def report(name, folder):
    summary = {}
    for key, times in samples.items():
        warm = times[1:] or times
        summary[key] = [times[0], len(warm), median(warm), sorted(warm)[ceil(.95*len(warm))-1], max(warm)]
    result = dict(raw=samples, stats=summary, rss_kib=resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
                  bytes=sum(f.stat().st_size for f in folder.rglob("*") if f.is_file()))
    a.dump(name, result)
    print(summary, result["rss_kib"], result["bytes"])


def loose():
    folder = custom_folder()
    folder.mkdir(exist_ok=True, parents=True)
    for i in range(31):
        p = time_call("create", new_map)
        p = time_call("open", load, a.maps/"motorway-workshop.gped")
        time_call("save", save, folder/"Loose.gped", p)
        assert load(folder/"Loose.gped") == p
    report("loose", folder)


def dispatch():
    """Time the synchronous F5 path independently of player readiness."""
    w = a.open_map("relay-shift")
    def wrap(obj, method, field):
        fn = getattr(obj, method)
        setattr(obj, method, lambda *args: time_call(field, fn, *args))
    wrap(w.surface, "prepare", "display")
    set_playing = w.set_playing
    w.set_playing = lambda start: time_call("widgets", set_playing, start) if start else set_playing(start)
    if hasattr(w, "projects"):
        wrap(w.projects, "check", "project")
    w.check()
    a.pump(5)
    for i in range(16):
        time_call("dispatch", w.play)
        assert w.process and w.process.waitForStarted(3000)
        w.stop()
        a.wait(lambda: not w.process and not w.session)
        a.pump(5)
    report("dispatch", custom_folder())
    w.close()


if __name__ == "__main__" and sys.argv[1] == "portable-dispatch":
    dispatch()
    sys.exit(0)


if __name__ == "__main__" and sys.argv[1] == "portable-loose":
    loose()
    sys.exit(0)

from unittest.mock import patch
import shutil
import subprocess

from portable import Folder, files, uid
from project_storage import MANIFEST, META, encode, recover
import project_storage as storage

demo = a.maps.parent / "projects/Night Shift"


def reject(fn, *args, **kwargs):
    try:
        fn(*args, **kwargs)
    except (ValueError, OSError) as exc:
        return str(exc)
    raise AssertionError("Expected refusal · " + fn.__name__)


def snapshot(folder):
    return {str(p.relative_to(folder)): storage.digest(p.read_bytes())
            for p in folder.rglob("*") if p.is_file()}


def lifecycle():
    root = a.home / "MiXeD 夜 Shift"
    p = load(a.maps/"relay-shift.gped")
    for i in range(21):
        created = time_call("create", Folder.create, a.home/f"Case {i}", "私の Map", p)
        assert created.load()[0] == p
    shutil.copytree(demo, root)
    reject(Folder.create, root/"Nested", "Nested", p)
    path = root/MANIFEST
    for i in range(31):
        folder = time_call("open", Folder, path)
        one, two = [m["id"] for m in folder.doc["missions"]]
        sign, siren, track = [s["meta"]["id"] for s in folder.doc["sources"]]
        assert len(time_call("discovery", lambda: list(files(root)))) == 3
        index = time_call("index", folder.scan)
        assert time_call("search", index.search, "WaRNing") == [sign]
        assert len(time_call("dependencies", index.walk, [sign, siren], True)) == 2
        data, _ = time_call("load_start", folder.load)
        new = dict(data, title="Docks " + str(i))
        time_call("save", folder.save_map, one, new, data)
        assert Folder(path).load()[0] == new
    report("portable", root)
    folder.order(two, -1, True)
    assert Folder(path).load()[0]["title"] == "Escape"
    assert Folder(path).mission()["path"] == "Maps/02_escape.gped"
    for f in sorted(a.maps.glob("*.gped")):
        p = load(f)
        key = folder.add_map(f.name, p)
        assert folder.load(key)[0] == p
    assert len(folder.doc["missions"]) == 13
    folder.check()
    print("Creation, 11 examples, start, order, save, reopen passed")
    folder.resource("edit", track, deps=[siren], settings={"loop": True}, credits="Test")
    index = folder.scan()
    assert len(index.uses(folder.doc, siren)) == 2
    assert set(index.search("", folder.mission(two))) == {sign, siren, track}
    reject(folder.resource, "edit", siren, deps=[track])
    reject(folder.resource, "delete", siren)
    dup = folder.resource("duplicate", sign, name="Docks/Textures/Ünicode.PNG", only=one)
    assert dup != sign and folder.scan().uses(folder.doc, dup) == ["Maps/01_docks.gped"]
    folder.resource("move", dup, name="Docks/Lamps/Beacon.png")
    folder.assign(dup, [])
    folder.resource("delete", dup)
    assert not (root/"Docks/Lamps/Beacon.png").exists()
    folder.assign(sign, [one, two])
    folder.resource("move", sign, name="Textures/Shared/New.png")
    (root/"Textures").rename(root/"Signs")
    folder = Folder(path)
    folder.check()
    assert folder.index.entries[sign]["path"] == "Signs/Shared/New.png"
    print("Direct and transitive uses, cycle, mission copy, delete, folder rename passed")
    name = "Signs/Shared/New.png"
    source = root/name
    side = root/(name+META)
    pristine = snapshot(root)
    raw = side.read_bytes()
    original = source.read_bytes()
    other = a.home/"replacement.png"
    other.write_bytes(original)
    for action in ("missing", "damaged", "changed", "absent", "duplicate"):
        if action == "missing":
            side.unlink()
        elif action == "damaged":
            side.write_bytes(b"{")
        elif action == "changed":
            source.write_bytes(b"changed")
        elif action == "absent":
            source.unlink()
        else:
            (root/"Signs/Copy.png").write_bytes(original)
            (root/("Signs/Copy.png"+META)).write_bytes(raw)
        assert reject(folder.check)
        if action == "duplicate":
            copy = folder.resource("split", name="Signs/Copy.png")
            assert copy != sign
            folder.resource("delete", copy)
        else:
            folder.resource("relink", sign, source=other)
        folder.check()
        if action == "missing":
            # Refreshing an externally renamed folder updates the manifest hint.
            assert snapshot(root).keys() == pristine.keys()
            assert all(v == pristine[k] for k, v in snapshot(root).items() if k != MANIFEST)
            pristine = snapshot(root)
        assert snapshot(root) == pristine, action
    # An accidental paste overwrites a known sidecar. Recover its own ID.
    other_side = root/(folder.index.entries[siren]["path"]+META)
    other_side.write_bytes(raw)
    reject(folder.check)
    assert folder.resource("split", name=other_side.relative_to(root).as_posix()[:-len(META)]) == siren
    folder.check()
    assert snapshot(root) == pristine
    doc = deepcopy(folder.doc)
    broken = uid()
    doc["missions"][0]["resources"].append(broken)
    folder.update(doc)
    reject(folder.check)
    folder.resource("relink", broken, name="Other/Resolved.bin", source=other)
    folder.check()
    folder.assign(broken, [])
    folder.resource("delete", broken)
    assert snapshot(root) == pristine
    other.write_bytes(b"new source")
    folder.resource("relink", sign, source=other)
    assert source.read_bytes() == b"new source"
    folder.check()
    print("Missing, damaged, changed, duplicate, unresolved ID and replacement passed")
    for bad in ("../off", "/absolute", "X:/file", "dir/../path", "a\\b", "d/CON.txt", "a/.hidden",
                "Other/Bad.", "Maps/new.gped", "D/evil.gpedmeta", "D/file:stream", "signs/new.png"):
        reject(folder.resource, "move", sign, name=bad)
    for bad in (b"{", b"{}", b'{"format":1,"format":2}', encode(dict(folder.doc, version=42)),
                encode(dict(folder.doc, capabilities=["unknown"])), encode(dict(folder.doc, start=uid())),
                folder.raw.replace(b"Maps/02_escape.gped", b"Maps/../../outside.gped")):
        path.write_bytes(bad)
        reject(Folder, path)
    path.write_bytes(folder.raw)
    (root/"external").symlink_to(a.home)
    reject(folder.scan)
    reject(folder.resource, "move", sign, name="external/unsafe.png")
    (root/"external").unlink()
    assert not (a.home/"unsafe.png").exists()
    print("Unsafe paths, symlink, duplicate fields, unsupported versions, capabilities and start refused")
    before = snapshot(root)
    stale = Folder(path)
    folder.order(one, -1)
    reject(stale.order, two, 1)
    folder.order(two, -1)
    assert snapshot(root) == before
    disk, location = folder.load()
    disk_bytes = location.read_bytes()
    location.write_bytes(encode(dict(disk, title="Another writer")))
    reject(folder.save_map, two, dict(disk, title="Draft"), disk)
    assert folder.load()[0]["title"] == "Another writer"
    location.write_bytes(disk_bytes)
    location.chmod(0o444)
    try:
        reject(folder.save_map, two, disk, disk)
    finally:
        location.chmod(0o600)
    assert snapshot(root) == before
    root.chmod(0o555)
    try:
        folder.check()
        reject(folder.order, one, -1)
    finally:
        root.chmod(0o700)
    real = storage.replace
    for interrupt in (False, True):
        class PowerLoss(BaseException):
            pass
        def fail(target, data):
            if target == source and data is None:
                real(target, data)
                raise PowerLoss if interrupt else OSError("simulated disk error")
            real(target, data)
        try:
            with patch.object(storage, "replace", fail):
                folder.resource("move", sign, name="Other/Interrupt.png")
        except PowerLoss:
            reject(Folder, path)
            recover(root)
        except OSError:
            assert not interrupt
        else:
            raise AssertionError("Expected interrupted write")
        assert snapshot(root) == before
        Folder(path).check()
    print("Stale writer, read-only, failure and interrupted save recovery passed")
    target = a.home/"Other place"/"Moved folder"
    target.parent.mkdir()
    root.rename(target)
    assert not root.exists()
    Folder(target/MANIFEST).check()
    dest = a.home/"Clean profile"
    clean = dest/"Outside library"
    shutil.copytree(target, clean)
    target.rename(a.home/"Unavailable")
    assert snapshot(clean) == before
    assert all(str(a.home).encode() not in f.read_bytes() for f in clean.rglob("*") if f.is_file())
    env = dict(os.environ, HOME=str(dest), WOJ_CONFIG=str(dest/"private.ini"))
    for key in ("CONFIG", "DATA", "STATE", "CACHE"):
        env["XDG_"+key+"_HOME"] = str(dest/key)
    subprocess.run([a.home/"gp2/GPed", "--check", clean/MANIFEST], env=env, cwd=dest,
                   check=True, timeout=120)
    print("Moved, copied, clean profile, empty cache and outside-library validation passed")


def ui(flight=False):
    from qt_common import Form
    from PySide6.QtWidgets import QFileDialog, QComboBox, QInputDialog
    from authoring import Authoring
    root = custom_folder()/"Night Shift"
    shutil.copytree(demo, root)
    w = a.open_map("relay-shift")
    proj = w.projects
    original = w.path.read_bytes()
    with patch.object(Form, "exec", return_value=0):
        assert not proj.create(True)
    assert w.path.read_bytes() == original and len(w.documents) == 1
    def library(d):
        box = d.findChild(QComboBox)
        assert [box.itemText(i) for i in range(box.count())].count("Project · Night Shift") == 1
        box.setCurrentText("Project · Night Shift")
        return 1
    with patch.object(Form, "exec", library):
        w.library()
    a.wait(lambda: proj.folder and proj.folder.index)
    assert w.p["title"] == "Docks" and proj.maps.count() == 2
    assert len(proj.keys) == 3 and w.docks["Project"].isVisible()
    proj.limit.setChecked(True)
    assert len(proj.keys) == 2
    proj.filter.setText("siren")
    assert len(proj.keys) == 1 and "02_escape" in proj.uses_text(proj.keys[0])
    proj.filter.clear()
    proj.limit.setChecked(False)
    w.resize(1366,768)
    a.pump(5)
    a.screenshot(w,"project")
    if flight:
        for i in range(3):
            proj.maps.setCurrentRow(i%2)
            proj.open_selected()
            a.pump()
            assert time_call("check", w.check)
            def play():
                w.play()
                a.wait(lambda:not w.process or w.debug.data and w.surface.window_id, 120)
                assert w.process and w.test.count == 5, w.statusBar().currentMessage()
            time_call("play", play)
            before = w.test
            def restart():
                w.restart()
                a.wait(lambda:w.process and w.test is not before and w.debug.data and w.surface.window_id, 120)
                assert w.test.count == 5
            time_call("restart", restart)
            time_call("stop", w.stop)
            assert not w.process and not w.session and w.p == load(w.path)
        report("portable-flight", root)
        w.close()
        return
    dock=w.docks["Project"]
    dock.setFloating(True)
    a.pump(5)
    assert dock.isFloating() and dock.isVisible()
    dock.setFloating(False)
    w.panel("Project")
    a.pump(5)
    assert not dock.isFloating() and dock.isVisible()
    for width,height in ((520,375),(1024,700),(1366,768)):
        w.resize(width,height)
        a.pump(4)
        assert dock.isVisible() and dock.widget().isVisible()
        assert proj.filter.accessibleName() and proj.sources.accessibleName()
        assert proj.maps.accessibleName()
        print("Project panel",w.width(),w.height(),dock.width(),dock.height())
    w.script.appendPlainText("# keep this draft")
    proj.maps.setCurrentRow(1)
    proj.order(-1)
    proj.order(start=True)
    proj.open_selected()
    assert w.p["title"] == "Escape" and len(w.documents)==3
    assert Authoring.change(w, lambda p:p.update(title="Escape revised"))
    w.undo(False)
    assert w.p["title"] == "Escape"
    w.undo(True)
    assert w.save_map() and load(w.path)["title"] == "Escape revised"
    w.tabs.setCurrentIndex(1)
    assert w.script.document().isModified() and "keep this draft" in w.script.toPlainText()
    assert w.save_map()
    with patch.object(Form, "exec", return_value=1):
        assert proj.create(True)
    assert w.path.parent.parent != root and w.p == load(root/"Maps/01_docks.gped")
    other = w.path.parent.parent
    with patch.object(QInputDialog, "getText", return_value=("Test map",True)), \
         patch.object(QInputDialog, "getItem", return_value=("Orbital",True)):
        proj.add(False)
    with patch.object(QInputDialog, "getText", return_value=("Workshop",True)), \
         patch.object(QFileDialog, "getOpenFileName", return_value=(str(a.maps/"motorway-workshop.gped"),"")):
        proj.add(True)
    assert len(proj.folder.doc["missions"])==3
    w.open_path(root/MANIFEST)
    assert proj.folder.root == root and w.p["title"] == "Escape revised"
    w.tabs.setCurrentIndex(0)
    assert proj.folder is None and w.path.read_bytes() == original
    with patch.object(Form, "exec", return_value=1):
        assert proj.create()
    assert proj.folder.root != other
    w.tabs.setCurrentIndex(0)
    source = demo/"Textures/Shared/warning.png"
    direct = (str(source), "")
    unchanged = snapshot(demo)
    with patch.object(QFileDialog, "getOpenFileName", return_value=direct), \
         patch.object(Form, "exec", side_effect=[1, 0]):
        proj.add_source()
    assert proj.folder is None and snapshot(demo)==unchanged and w.path.read_bytes()==original
    with patch.object(QFileDialog, "getOpenFileName", return_value=direct), \
         patch.object(Form, "exec", return_value=1):
        proj.add_source()
    a.wait(lambda:proj.folder and proj.folder.index)
    assert proj.folder.load()[0] == load(a.maps/"relay-shift.gped")
    assert proj.folder.mission()["resources"] == proj.keys and len(proj.keys)==1
    assert (proj.folder.root/"Textures/Shared/warning.png").read_bytes()==source.read_bytes()
    with patch.object(Form, "exec", return_value=1):
        proj.edit()
    a.wait(lambda:proj.folder.index)
    proj.folder.check()
    assert snapshot(demo)==unchanged and (a.maps/"relay-shift.gped").read_bytes()==original
    print("First project source, cancel, copy and metadata dialog passed")
    w.close()
    print("Library, search, map tabs, multiple projects, draft, copy, create, add, Undo/Redo, save and reopen passed")


if sys.argv[1] == "portable":
    lifecycle()
elif sys.argv[1] in ("portable-ui", "portable-flight"):
    ui(sys.argv[1] == "portable-flight")


def study():
    from build import compile_project, launch_spec
    from construction import edit
    import tempfile
    results = {}
    route = ("run 20 0\nsnap start\nrun 105 1\nsnap far\nrun 56 1\nsnap near\n"
             "run 45 1\nsnap crossing\nrun 75 1\nsnap missed\nrun 75 200\nsnap brake\n"
             "run 200 200\nsnap back\n")
    # A bounded set of seven frames per trial, using the ordinary native player.
    x, z = 3997696, 4128768
    rows = [("west", -140000, 11500, -12288, 16384),
            ("high", -140000, 30000, -12288, 16384),
            ("east", 140000, 11500, -12288, -16384),
            ("south", -12288, 45500, -140000, 0),
            ("north", -12288, 45500, 140000, 32768),
            ("barrier", -140000, 11500, -12288, 16384),
            ("short", -95000, 11500, -12288, 16384),
            ("east-wall", 140000, 11500, -12288, -16384),
            ("early", 140000, 11500, -12288, -16384)]
    for name, dx, y, dz, yaw in rows:
        assert shutil.disk_usage(a.home).free > 27_000_000_000
        p = load(a.maps/"motorway-workshop.gped")
        p["objects"]["player"].update(x=x+dx, y=y, z=z+dz, yaw=yaw%65536)
        if name in ("barrier", "east-wall"):
            for i in range(4):
                edit(p,"0/27")["patches"][f"add/wall{i}"] = dict(
                    kind="part",source="W-M1/5832",x=-24576,z=-4096-8192*i,y=8192,yaw=0)
        pad = a.home/(name+".pad")
        pad.write_text(route.replace("run 75 1", "run 25 1") if name == "early" else route)
        with tempfile.TemporaryDirectory(dir=a.home) as t:
            stage = Path(t)/"stage"
            compile_project(p, stage)
            out = Path(t)/"frames"
            out.mkdir()
            cmd,env = launch_spec(p,stage,pad,out)
            cmd[3:3] = ["--resolution","640x480","--windowed","--blur-mode","false"]
            env.update(SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy")
            for key in ("DISPLAY","WAYLAND_DISPLAY"):
                env.pop(key,None)
            res = subprocess.run(cmd,env=env,capture_output=True,text=True,timeout=90)
            if res.returncode:
                print(res.stderr[-500:])
            res.check_returncode()
            states = [s for s in res.stdout.splitlines() if " field " in s and " screen " in s]
            assert len(states) == 7
            results[name] = states
            for s in states:
                print(name,s.split(" waypoint ")[0])
            subprocess.run(["montage",*(out/(s.split()[0]+".ppm") for s in states),
                            "-tile","4x2","-geometry","320x240+1+1",a.home/(name+".jpg")],check=True)
            a.dump("study",results)


if sys.argv[1] == "portable-study":
    study()



def focus():
    """Reparenting can unmap the focused SDL window. Preserve unrelated input."""
    from Xlib import display, X, Xatom
    from types import SimpleNamespace
    from PySide6.QtCore import QProcessEnvironment
    con = display.Display()
    root = con.screen().root
    for own in (True, False):
        host = a.open_map("relay-shift")
        host.test = SimpleNamespace(prefix="")
        surface = host.surface
        surface.prepare(QProcessEnvironment.systemEnvironment())
        player, other = [root.create_window(0,0,320,240,0,X.CopyFromParent) for i in range(2)]
        # In this isolated display only the synthetic SDL window has this PID tag.
        tag = 0x7FFFFFFF
        player.change_property(con.intern_atom("_NET_WM_PID"), Xatom.CARDINAL, 32, [tag])
        for win in (player,other):
            win.map()
        target = player if own else other
        target.set_input_focus(X.RevertToNone, X.CurrentTime)
        con.sync()
        a.pump(3)
        assert con.get_input_focus().focus == target
        # Exercise both directions of delayed Qt activation events.
        with patch.object(host, "isActiveWindow", return_value=not own):
            surface.attach(tag)
        surface.connection.sync()
        actual = con.get_input_focus().focus
        print("Focus after embedding", "owned" if own else "unrelated", actual == target)
        assert surface.window_id and actual == target
        player.destroy()
        other.destroy()
        con.sync()
        surface.detach()
        host.test = None
        host.close()
    con.close()


if sys.argv[1] == "portable-focus":
    focus()
