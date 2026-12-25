"""Profile the catalogue and compare complete indices using only isolated media."""
import cProfile
from hashlib import sha256
import importlib.util
import json
from pathlib import Path
import pstats
import sys

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from block_library import Index
from asset_thumbnails import thumbnail
from PySide6.QtCore import QEvent


def fingerprint(index):
    def digest(values):
        h = sha256()
        for k, v in values.items():
            h.update(repr((k, v)).encode())
        return h.hexdigest()
    return [digest(x) for x in (index.rows, index.groups, index.by_profile, index.original,
                                *index.parts, index.fingerprints, index.errors)]


def profile():
    pr = cProfile.Profile()
    index = pr.runcall(Index().build)
    pstats.Stats(pr).strip_dirs().sort_stats("cumulative").print_stats(38)
    print("Catalogue", len(index.rows), len(index.fingerprints), len(index.errors))
    expected = fingerprint(index)
    del index
    t = a.clock()
    rebuilt = Index().build()
    elapsed = a.elapsed(t)
    assert fingerprint(rebuilt) == expected
    print("Reload", elapsed, expected)
    a.dump("catalogue", dict(reload=elapsed, digests=expected))


if sys.argv[1] == "refine-profile":
    profile()


def pc_routes():
    """Real private PC player, keyboard controls, read-only observations."""
    import os
    import tempfile
    from time import sleep
    from Xlib import X, XK
    from Xlib.ext import xtest
    from media import PC_ROOT
    from project import create, source
    from districts import add_dome, connect
    sys.path.insert(0, str(PC_ROOT/"scripts"))
    from private_audio import PrivateAudio

    results = {}
    # The Pulse Unix socket must fit even in a long worktree path.
    tempfile.tempdir = "/tmp"
    with PrivateAudio(a.home/"silent") as audio:
        for key in ("PULSE_SERVER", "PULSE_SINK", "PULSE_SOURCE", "PULSE_CLIENTCONFIG",
                    "PIPEWIRE_REMOTE", "PIPEWIRE_RUNTIME_DIR", "SDL_AUDIODRIVER"):
            os.environ[key] = audio.env[key]
        tempfile.tempdir = str(a.home/"tmp")
        for altitude,owner in ((12288,0),(12288,1),(22528,0),(22528,1)):
            p = create("gp1",blank=True)
            k = source(p)
            add_dome(p,k,"East",6,6,0,196608)
            connect(p,k,0,1,1,altitude)
            gate = p["districts"][owner]["portals"][0][0]
            player = p["objects"]["player"]
            player.update(x=gate[0]+(1 if owner else -1)*30000, y=gate[1]+10000, z=gate[2], yaw=gate[5])
            p["objects"].pop("survey")
            p["objects"]["origin"] = dict(player,kind="point",name="Origin")
            amounts = (14000,18000,12000)
            events = []
            for axis,d in zip("xyz",amounts):
                for sign in (-1,1):
                    for delta in (-1,0,1):
                        key = "probe"+str(len(events))
                        point = p["objects"][key] = dict(player,kind="point",name=key)
                        point[axis] += sign*(d+delta)
                        events.append(key)
            p["script"] = ('objective 1 "Cross the boundary"\nStartup\n  OpenAll\n'
                           '  ObjectiveAvailable 1\n  ActivateEvent across\n' +
                           ''.join(f'  ActivateEvent {key}\n' for key in events) +
                           f'when across IsInDome player {1-owner} 0\n  Objective Done 1\n' +
                           ''.join(f'when {key} Proximity origin {key} 14000 18000 12000\n  SetFlag {i}\n'
                                   for i,key in enumerate(events)))
            w = a.Studio(p)
            w.show()
            a.pump(6)
            assert w.check(), w.statusBar().currentMessage()
            w.play()
            try:
                a.wait(lambda:not w.process or w.surface.window_id,60)
                assert w.process,w.statusBar().currentMessage()
                c = w.surface.connection
                w.surface.window_id.set_input_focus(X.RevertToParent,X.CurrentTime)
                def key_event(sym,down):
                    xtest.fake_input(c,X.KeyPress if down else X.KeyRelease,
                                     c.keysym_to_keycode(XK.string_to_keysym(sym)))
                    c.sync()
                start = a.clock()
                last = start - 2
                flying = None
                samples = []
                while w.process and a.clock()-start < 60:
                    a.pump()
                    sleep(.08)
                    if not w.process:
                        break
                    obs = w.debug.observer
                    sample = obs.read() if obs else {}
                    if not sample:
                        continue
                    if (int(sample.get("objectives_defined_531fcc","0"),16)&1
                            and sample.get("simulation_time_509e90",0)>1000):
                        if not flying:
                            flying = a.clock()
                            key_event("w",True)
                        if sample.get("player_pointer_stable") and sample.get("mission_root_stable"):
                            samples.append(dict(ms=sample["simulation_time_509e90"],
                                pos=sample["player_cached_position_i32"], dome=sample.get("player_dome_by_bounds"),
                                gates=[[g["source"],g["destination"],g["open"]] for g in sample["gates"]],
                                complete=int(sample["objectives_completed_5321b8"],16)&1,
                                flags=w.debug.data.get("flags"),
                                fired=[e["index"] for e in sample["mission_events"] if e["active"]==255]))
                        if samples and (samples[-1]["complete"] or a.clock()-flying > 24):
                            break
                    elif not flying and a.clock()-last>1.15:
                        name = "Escape" if a.clock()-start<4 else "Return"
                        key_event(name,True)
                        sleep(.12)
                        key_event(name,False)
                        last = a.clock()
                if w.process:
                    key_event("w",False)
                results[f"{altitude}/{owner}"] = dict(gate=gate,start=player,samples=samples)
                a.dump("pc-routes",results)
                print("PC",owner,"samples",len(samples),samples[:1],samples[-1:],w.debug.note)
            finally:
                w.stop()
                w.close()
            assert samples,"No stable PC mission observed"
            expect = sum(1<<i for i in range(18) if i%3!=2)
            assert any(s["flags"]==expect for s in samples)
            if samples[-1]["complete"]:
                assert samples[-1]["dome"]==1-owner


if sys.argv[1] == "refine-pc":
    pc_routes()



def footprint():
    import os
    def size(root):
        return sum(p.stat().st_size for p in root.rglob("*") if p.is_file() and not p.is_symlink())
    return dict(resident_kib=int(Path("/proc/self/statm").read_text().split()[1])*os.sysconf("SC_PAGE_SIZE")//1024,
                thumbnails=thumbnail.cache_info().currsize, cache_bytes=size(a.home/"cache"),
                temp_bytes=size(a.home/"tmp"), imports_bytes=size(a.ROOT/".local"),
                children=len(Path("/proc/thread-self/children").read_text().split()))


def exercises():
    from copy import deepcopy
    from unittest.mock import patch
    from PySide6.QtCore import Qt
    from PySide6.QtWidgets import QInputDialog
    from project import load, save
    from recovery import Recovery, available

    out = dict(icons={}, edits=[], cycles=[])
    w = a.open_map("motorway-workshop")
    base = deepcopy(w.p)
    # A separate symmetric memory control omits the injected errors. Keeping
    # the two comparison indices alive changes the heap during the edit loop.
    memory = sys.argv[1] == "refine-memory"
    modern = hasattr(w, "play_cache") and not memory
    for kind in ("SHP", "actor"):
        t = a.clock()
        b = w.browse(kind)
        a.pump(5)
        times = out["icons"][kind] = dict(open=a.elapsed(t), passes=[])
        for i in range(4):
            def visible():
                rect = b.grid.viewport().rect()
                return [b.grid.item(j) for j in range(b.grid.count())
                        if rect.intersects(b.grid.visualItemRect(b.grid.item(j)))]
            t = a.clock()
            b.grid_button.click()
            dispatch = a.elapsed(t)
            a.wait(lambda: visible() and all(not item.icon().isNull() for item in visible()),20)
            a.pump(3)
            items = visible()
            times["passes"].append([dispatch,a.elapsed(t),len(items)])
            assert not w.history and w.p==base
            b.grid_button.click()
            a.pump(3)
        print(kind,times)
    w.close_browsers()
    ui = w.browse("Block")
    ui.hide()
    ui.show()
    a.wait(lambda: ui.index is not None,120)
    assert not ui.index.errors and len(ui.index.rows)==14193
    if modern:
        assert all(item.accessibleName() for item in (ui.tree,ui.query,ui.exits,ui.scope,ui.count))
        # A valid JSON file with a wrong checksum must be replaced.
        folder = a.home/"cache/gped/blocks-5"
        file = next(folder.glob("*.json"))
        good = file.read_bytes()
        file.write_text('{"rows":[]}')
        index = Index().build()
        assert not index.errors and file.read_bytes()==good
        assert fingerprint(index)==fingerprint(ui.index)
        file.write_text("truncated")
        with patch("block_library.os.replace",side_effect=OSError("cache full")):
            fallback = Index().build()
        assert fallback.cache_errors and fingerprint(fallback)==fingerprint(ui.index)
        assert file.read_text()=="truncated"
        file.write_bytes(good)
        print("Hide/reopen, cache corruption, failed cache write and exact rescan passed")
    w.close()
    w = a.open_map("relay-shift")
    w.show_views("Four","plan")
    base = deepcopy(w.p)
    w.select("approach")
    w.perspective.timer.stop()
    w.perspective.clock_at = lambda now: 11100
    w.perspective.update()
    a.pump(6)
    w.uses("approach")
    d = w.link
    d.listing.setCurrentRow(next(i for i,r in enumerate(d.filtered) if r.edit=="target"))
    d.arm("target")
    scene = w.docks["Scene"]
    scene.setFloating(True)
    a.pump(6)
    title = scene.titleBarWidget()
    old = scene.pos()
    a.mouse(title,QEvent.MouseButtonPress,(20,10),a.L,a.L)
    a.mouse(title,QEvent.MouseMove,(64,32),held=a.L)
    a.mouse(title,QEvent.MouseButtonRelease,(64,32),a.L)
    assert scene.isFloating() and scene.pos()!=old and w.link is d and d.picking=="target"
    title.attach.click()
    a.pump(6)
    before = w.pane_order
    handle = w.view_titles["3d"]
    target = w.views["front"]
    end = handle.mapFromGlobal(target.mapToGlobal(target.rect().center())).toTuple()
    a.mouse(handle,QEvent.MouseButtonPress,a.centre(handle),a.L,a.L)
    a.mouse(handle,QEvent.MouseMove,end,held=a.L)
    a.pump()
    a.mouse(handle,QEvent.MouseButtonRelease,end,a.L)
    a.pump()
    assert w.pane_order!=before and d.picking=="target" and not w.history and w.p==base
    d.reject()
    w.swap_panes("front","3d")
    print("Armed Link, floating title, Dock and swap isolated")
    w.close()
    w = a.open_map("relay-shift")
    w.show_views("Four","plan")
    w.select("approach")
    w.perspective.timer.stop()
    w.perspective.clock_at = lambda now: 11100
    w.perspective.update()
    a.pump(6)
    w.uses("approach")
    d=w.link
    d.listing.setCurrentRow(next(i for i,r in enumerate(d.filtered) if r.edit=="target"))
    d.value.setCurrentText("finish")
    a.pump(5)
    d.accept()
    a.pump(8)
    assert "Move player finish" in w.p["script"]
    v = w.perspective
    def composite():
        pt = v.mapToGlobal(v.rect().topLeft())
        im = w.screen().grabWindow(0,pt.x(),pt.y(),v.width(),v.height()).toImage()
        assert not im.isNull()
        return sha256(bytes(im.constBits())).hexdigest()
    out["link"] = [composite()]
    v.update()
    a.pump(6)
    out["link"].append(composite())
    assert out["link"][0]==out["link"][1]
    if modern:
        state = deepcopy((w.p,w.selection,w.history,w.future))
        w.script.appendPlainText("# keep this draft")
        w.activateWindow()
        w.map.setFocus()
        a.pump()
        w.history_action(False)
        assert w.script.toPlainText().endswith("# keep this draft")
        assert state == (w.p,w.selection,w.history,w.future)
        w.set_script()
        path = a.home/"stable.gped"
        save(path,base)
        w.path = path
        with patch("project.os.replace",side_effect=OSError("injected interruption")):
            assert not w.save_map()
        assert load(path)==base and not list(a.home.glob(".gped-*"))
        snapshot = w.recovery.folder/"unsaved.gped"
        assert load(snapshot)==w.p and not available()
        orphan = Recovery()
        orphan.write(w.p)
        incoming = orphan.folder/"unsaved.gped"
        orphan.lock.close()
        assert available()==[incoming]
        with patch.object(QInputDialog,"getItem",side_effect=lambda *args:(args[3][0],True)), \
             patch.object(Recovery,"write",side_effect=OSError("disk full")):
            w.recover()
        assert w.saved is None and w.recovery.folder==incoming.parent
        assert w.p==state[0] and w.dirty() and not available()
        w.path = a.home/"recovered.gped"
        assert w.save_map() and load(w.path)==state[0] and not incoming.exists()
        w.close_document(w.current)
        assert w.p==state[0] and snapshot.is_file()
        leftover = Recovery()
        leftover.write(w.p)
        retained = leftover.folder/"unsaved.gped"
        with patch.object(leftover,"clear",side_effect=OSError("read-only")), patch.object(w,"error") as warning:
            w.release_recovery(leftover)
            warning.assert_called_once()
        assert available()==[retained] and load(retained)==w.p
        Recovery.claim(retained).clear()
        print("Protected draft, interrupted Save, full-disk recovery and Save As passed")
    w.undo(False)
    assert w.p==base and not w.dirty()
    w.close()
    w = a.open_map("gate-watch")
    w.show_views("Four","plan")
    w.set_tool("Waypoint")
    w.select("player")
    w.focus()
    w.map.setFocus()
    a.pump(6)
    base=deepcopy(w.p)
    out["start"] = footprint()
    for cycle in range(5):
        t = a.clock()
        x,y = a.centre(w.map)
        for i in range(8):
            a.click(w.map,(x+24+3*i,y))
            a.pump(3)
            assert len(w.history)==i+1 and load(w.recovery.folder/"unsaved.gped")==w.p
        changed = deepcopy(w.p)
        for redo in (False,True,False):
            for _ in range(8):
                w.undo(redo)
                a.pump(3)
            assert w.p==(changed if redo else base)
        assert not w.history and not w.dirty() and not w.recovery.folder
        out["edits"].append(dict(ms=a.elapsed(t),**footprint()))
    w.close()
    if memory:
        a.dump("memory",out)
        print("Comparable heap and 160 transitions",out["start"],out["edits"][-1])
        return
    a.dump("refine",out)
    w = a.open_map("relay-shift")
    w.show_views("Four","plan")
    a.pump(6)
    w.play()
    a.wait(lambda:not w.process or (w.run_dir/"linked").is_file())
    assert w.process and not (w.run_dir/"built").exists()
    folder = w.run_dir
    w.stop()
    assert not w.process and not folder.exists() and not w.dirty()
    print("Stopped after linking during build")
    for i in range(4):
        t = a.clock()
        w.play()
        a.wait(lambda:not w.process or w.surface.window_id and w.debug.data)
        assert w.process and w.debug.data
        first = a.elapsed(t)
        prior, folder = w.test, w.run_dir
        t = a.clock()
        w.restart()
        dispatch = a.elapsed(t)
        a.wait(lambda:w.process and prior is not w.test and w.debug.data and w.surface.window_id)
        restarted = a.elapsed(t)
        assert not folder.exists() and not w.results.can_jump(prior.serial)
        current = w.run_dir
        pid = w.process.processId()
        t = a.clock()
        w.stop()
        stop = a.elapsed(t)
        a.wait(lambda:not w.process and not w.running and not w.session and
               w.views[w.active].isEnabled() and w.focusWidget() is w.views[w.active]
               and a.paints.get(w.map,0)>=t,5)
        ready = a.elapsed(t)
        assert not current.exists() and not Path(f"/proc/{pid}").exists()
        out["cycles"].append(dict(first=first,restart_dispatch=dispatch,restart=restarted,
                                  stop=stop,ready=ready,**footprint()))
        print("Cycle",i,out["cycles"][-1])
        a.dump("refine",out)
    w.close()


if sys.argv[1] in ("refine","refine-memory"):
    exercises()


def workshop():
    """Run one continuous Objects → Contents → Objects route on each copy."""
    from copy import deepcopy
    from unittest.mock import patch
    from project import load

    results = {}
    for shown in (False, True):
        w = a.open_map("motorway-workshop")
        w.show_views("Four", "plan")
        w.browse("SHP")
        w.browse("actor")
        w.close_browsers()
        ui = w.browse("Block")
        a.wait(lambda:ui.index is not None,120)
        ui.pick("0/27")
        ui.open_seams()
        ui.edge.setCurrentIndex(1)
        ui.find_fits()
        assert ui.key == "0/28" and ui.rows
        w.set_scope("Objects")
        if not shown:
            ui.hide()
        a.pump(4)
        assert ui.isVisible() == shown and w.scope == "Objects"
        marks = results[str(shown)] = {}
        t = a.clock()
        def step(name):
            nonlocal t
            a.pump(4)
            marks[name] = a.elapsed(t)
            t = a.clock()
        w.place_y = 12288
        w.rapid.pick("Scenery", "gp1/story/1/7936")
        w.select("player")
        w.focus()
        w.map.setFocus()
        step("choose")
        x,y = a.centre(w.map)
        pos = (x+26,y)
        a.mouse(w.map,QEvent.MouseMove,pos)
        a.click(w.map,pos)
        step("place")
        first = w.selected
        assert w.p["props"][first]["y"] == 12288 and len(w.history)==1
        assert w.scope == "Objects" and ui.isVisible()==shown
        w.set_tool("Select")
        w.duplicate_current()
        step("duplicate")
        second = w.selected
        assert first!=second and len(w.history)==2
        w.select_many([first,second])
        w.set_tool("Align")
        with patch.object(w.rapid,"confirm",return_value=True):
            w.rapid.apply()
        step("align")
        assert w.scene[first]["x"] == w.scene[second]["x"] and len(w.history)==3
        w.set_tool("Measure")
        w.map.setFocus()
        a.pump()
        a.click(w.map,(x,y))
        a.click(w.map,(x+40,y+20))
        step("measure")
        assert w.rapid.measurement and len(w.history)==3
        w.set_tool("Select")
        before = deepcopy(w.p)
        ui.show()
        ui.pick("0/35", inside=True)
        ui.filter.setText("5832")
        left,right = "m/8/part/0","m/9/part/0"
        ui.mark([left])
        old = deepcopy(ui.records)
        ui.shift(128,0,0,axes="Parent")
        step("local")
        assert ui.records[left]["x"]==old[left]["x"]+128 and ui.records[right]==old[right]
        assert len(w.history)==4 and w.scope=="Contents"
        after = deepcopy(w.p)
        w.set_scope("Objects")
        w.map.setFocus()
        w.history_action(False)
        step("undo")
        assert w.p==before
        w.history_action(True)
        step("redo")
        assert w.p==after and w.check()
        w.path = a.home/f"workshop-{shown}.gped"
        assert w.save_map()
        path = w.path
        w.close()
        step("saveClose")
        w = a.Studio(load(path),path)
        w.show()
        step("reopen")
        assert w.p == after and w.check() and not w.dirty()
        w.close()
        a.dump("workshop-route",results)
        print("Combined Motorway route",shown,marks)


if sys.argv[1] == "refine-route":
    workshop()


def power():
    """Compare actual Qt timer deliveries, swaps and process time on an idle event loop."""
    import time
    from PySide6.QtCore import Qt, QEventLoop, QTimer
    from PySide6.QtGui import QKeyEvent

    def supply():
        base = Path("/sys/class/power_supply")
        return {str(f.relative_to(base)): f.read_text().strip()
                for flag in ("online","status","capacity") for f in base.glob("*/"+flag)
                if f.parent.name.startswith(("AC","BAT")) and f.is_file()}

    def run(ms):
        loop = QEventLoop()
        QTimer.singleShot(ms,loop.quit)
        loop.exec()

    w = a.open_map("motorway-workshop")
    v = w.perspective
    rows = {}
    ticks, swaps = [], []
    v.timer.timeout.connect(lambda:ticks.append(a.clock()))
    v.frameSwapped.connect(lambda:swaps.append(a.clock()))

    def record(name):
        run(350)
        ticks.clear()
        swaps.clear()
        start = a.clock()
        cpu = time.process_time()
        run(2500)
        row = rows[name] = dict(cpu_ms=round((time.process_time()-cpu)*1000,3),
                                elapsed_ms=a.elapsed(start), ticks=len(ticks), swaps=len(swaps),
                                animation_due=v.next_material_change is not None, power=supply())
        print(name,row)
        a.dump("power",rows)
        assert not v.failure and not w.history
        if name in ("plan","minimised","static") and hasattr(v,"sync_clock"):
            assert not ticks and not v.timer.isActive()
        if name.startswith("visible") and v.next_material_change is not None:
            assert swaps and ticks

    w.show_views("Four","3d")
    w.select("player")
    w.focus()
    record("visible")
    w.show_views("Single","plan")
    record("plan")
    w.show_views("Four","3d")
    w.showMinimized()
    record("minimised")
    w.showNormal()
    w.activateWindow()
    record("visibleAgain")
    # Exercise the existing user setting on both builds as a controlled
    # static scene. Never change editor defaults or persist this choice.
    key = "Graphics.AnimatedTextures"
    original = w.graphics[key]
    w.graphics = dict(w.graphics, **{key:"low"})
    v.apply_graphics()
    v.update()
    a.pump(6)
    assert v.next_material_change is None
    record("static")
    v.setFocus()
    a.pump(3)
    start = v.eye.copy()
    a.app.sendEvent(v,QKeyEvent(QEvent.KeyPress,Qt.Key_W,Qt.NoModifier))
    run(280)
    a.app.sendEvent(v,QKeyEvent(QEvent.KeyRelease,Qt.Key_W,Qt.NoModifier))
    assert not v.keys and not a.np.array_equal(start,v.eye)
    w.graphics = dict(w.graphics, **{key:original})
    v.apply_graphics()
    v.update()
    record("visibleAfterKey")
    assert not w.dirty()
    w.close()
    print("Idle, restore, keyboard wake and animation checks passed")


if sys.argv[1] == "refine-power":
    power()


def guided_camera():
    """Repeat the closed-browser move alone, including actual Plan paint and GL swap."""
    import os
    from copy import deepcopy

    w = a.open_map("motorway-workshop")
    original = deepcopy(w.p)
    w.show_views("Four", "plan")
    w.select("player")
    w.focus()
    w.show_views("Four", "3d")
    w.camera.show = True
    a.pump(6)
    view = w.perspective
    swaps = []
    view.frameSwapped.connect(lambda: swaps.append(a.clock()))
    start = w.camera.snapshot()
    pt = a.centre(view)
    rows = []
    for _ in range(3):
        w.camera.restore(start)
        a.pump(5)
        row = dict(load=os.getloadavg()[0], pose=list(view.eye) + [view.yaw,view.pitch],
                   geometry=[view.width(),view.height()], moves=[])
        a.mouse(view,QEvent.MouseButtonPress,pt,a.R,a.R)
        for i in range(31):
            pos = (pt[0]+12+i,pt[1]+i//2)
            a.pump(3)
            t = a.clock()
            a.mouse(view,QEvent.MouseMove,pos,held=a.R)
            handler = a.elapsed(t)
            a.wait(lambda: a.paints.get(w.map,0) >= t and swaps and swaps[-1] >= a.paints[w.map],8)
            paint = a.paints[w.map]
            swap = next(s for s in swaps if s >= paint)
            row["moves"].append([handler,round((paint-t)*1000,3),round((swap-t)*1000,3),a.elapsed(t)])
        a.mouse(view,QEvent.MouseButtonRelease,pos,a.R)
        row["end"] = list(view.eye) + [view.yaw,view.pitch]
        assert row["end"] != row["pose"] and not view.failure and not w.history and w.p == original
        rows.append(row)
        a.dump("guided",rows)
        print("Guided camera",a.distribution([m[2] for m in row["moves"][1:]]))
    w.close()


if sys.argv[1] == "refine-camera":
    guided_camera()
