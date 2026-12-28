"""Run only via gped-tools-private.sh. Keep snapshots and authored copies private."""
from copy import deepcopy
import importlib.util
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)

from build import compile_project, launch_spec
from project import entities, load, save, source, validate
from media import u32
from PySide6.QtCore import Qt, QEvent
from PySide6.QtWidgets import QFileDialog


def fly(p, stage, name, sequence):
    pad = a.home / (name + ".pad")
    pad.write_text(sequence)
    captures = a.home / (name + "-captures")
    captures.mkdir()
    cmd, env = launch_spec(p, stage, pad, captures)
    cmd[3:3] = ["--blur-mode","false"]
    env.update(SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy")
    for key in ("DISPLAY","WAYLAND_DISPLAY"):
        env.pop(key,None)
    result = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=180)
    (a.home / (name + ".log")).write_text(result.stdout + result.stderr)
    result.check_returncode()
    return {s.split()[0]:s for s in result.stdout.splitlines() if " field " in s and " screen " in s}


def boundary():
    from script_tools import occurrences
    p = load(a.maps/"relay-shift.gped")
    old = p["script"]
    use = next(r for r in occurrences(old,"gp2",entities(p)) if r.event=="land" and r.edit=="extent")
    p["script"] = use.replace(old,"14000")
    assert p["script"] == old.replace("12000 18000","14000 18000")
    with tempfile.TemporaryDirectory() as t:
        folder = compile_project(p, Path(t)/"edit")
        mob = (folder / (folder.joinpath("mission.txt").read_text().splitlines()[1].split()[0]+".bin")).read_bytes()
        event = u32(mob, u32(mob,16)+12)
        assert mob[event+2]==4
        assert struct.unpack_from("<iii",mob,u32(mob,event+4)+8)==(14000,18000,12000)
        # One flight, two stationary points. Exercise both signs with asymmetric amounts.
        p["objects"].pop("fighter")
        p["objects"]["player"]["y"]=40000
        p["objects"]["origin"]=dict(p["objects"]["player"],kind="point",name="Origin")
        tests, expected = [], []
        for i,extent in enumerate((14000,18000,12000)):
            for sign in (-1,1):
                for extra in (-1,0,1):
                    key="probe"+str(len(tests))
                    o=p["objects"][key]=dict(p["objects"]["player"],kind="point",name=key)
                    o["xyz"[i]]+=sign*(extent+extra)
                    tests.append(key)
                    if extra<=0:expected.append(len(tests)+2)
        p["script"] = ('objective 1 "Hold position"\nStartup\n  ObjectiveAvailable 1\n' +
                       "".join(f"  ActivateEvent {key}\n" for key in tests) +
                       "".join(f"when {key} Proximity origin {key} 14000 18000 12000\n  SetFlag {i}\n"
                               for i,key in enumerate(tests)) +
                       "when delayed TimeRelative 200 0\n  Objective Done 1\n")
        stage=Path(t)/"range"
        compile_project(p,stage)
        snap=fly(p,stage,"boundary","run 25 0\nsnap compare\n")["compare"]
        fired = list(map(int,snap.split(" events",1)[1].split(" messages",1)[0].split()))
        print("Expected",expected,"observed",fired,flush=True)
        assert sorted(i for i in fired if i>=3)==expected
        a.dump("boundary",dict(amounts=[14000,18000,12000],offsets=[-1,0,1],fired=fired))


if sys.argv[1]=="boundary":
    boundary()


def refused(fn):
    try:
        fn()
    except ValueError:
        return
    raise AssertionError("Invalid operation accepted")


def round_trip(w, name):
    path=a.home/(name+".gped")
    with patch.object(QFileDialog,"getSaveFileName",return_value=(str(path),"")):
        assert w.save_map(True)
    assert load(path)==w.p


def links():
    from qt_links import open_links
    from script_tools import occurrences
    from project import create
    from stock_events import records, encode, Row, apply
    sample = 'Startup\r\n  navigate player "survey"  # survey\r\n  ActivateEvent fire\r\nwhen fire Proximity survey survey 1 2 3\r\n'
    rows=occurrences(sample,"gp2",{"player":{},"survey":{"kind":"point"}})
    same=[r for r in rows if r.line==4 and r.value=="survey"]
    assert len(same)==2 and same[0].span!=same[1].span
    assert next(r for r in rows if r.edit=="target").replace(sample,"next")==sample.replace('"survey"','"next"')
    assert [r.role for r in rows if r.value=="fire"]==["event","declaration"]
    for game in ("gp1","gp2"):
        p=create(game,original=True)
        k=source(p)
        rs,names=records(k)
        r=next(r for r in rs.values() if r.command=="navigate" and r.signature=="ee")
        values=list(r.value)
        values[1]="obj1" if values[1]!="obj1" else "obj2"
        buf=bytearray(k.script)
        apply(k,{r.key:values},buf)
        assert buf[:r.address+4]==k.script[:r.address+4] and buf[r.address+8:]==k.script[r.address+8:] and buf!=k.script
        refused(lambda:encode(k,Row("test","unknown","?",(),0,"script"),[],names))
        refused(lambda:encode(k,r,[r.value[0],"@null"],names))
        # Exercise the exact stock filter and replace only operand two.
        from PySide6.QtWidgets import QComboBox, QPushButton
        studio=a.Studio(p)
        studio.show()
        a.pump()
        def choose_stock():
            form=a.app.activeModalWidget()
            boxes={b.accessibleName():b for b in form.findChildren(QComboBox)}
            pick=boxes["Record"]
            for i in range(pick.count()):
                other=rs[pick.itemData(i)]
                assert any(c in names and v==r.value[0] for c,v in zip(other.signature,other.value))
            pick.setCurrentIndex(pick.findData(r.key))
            boxes["Reference operand"].setCurrentIndex(boxes["Reference operand"].findData(1))
            boxes["Reference destination"].setCurrentText(values[1])
            next(b for b in form.findChildren(QPushButton) if b.text()=="Preview").click()
            form.accept()
        a.QTimer.singleShot(0,choose_stock)
        studio.stock_events("uses:"+r.value[0])
        assert studio.p["event_edits"]=={r.key:values}
        studio.undo(False)
        assert studio.p==p
        studio.close()
        print(game,r.key,"one stock pointer and unknown/null refusals")
    w=a.open_map("relay-shift")
    base=deepcopy(w.p)
    def select(edit):
        w.uses("approach")
        d=w.link
        d.listing.setCurrentRow(next(i for i,r in enumerate(d.filtered) if r.edit==edit))
        a.pump()
        return d
    d=select("target")
    d.value.setCurrentText("finish")
    assert d.apply.isEnabled() and "Move player finish" in d.diff.toPlainText()
    a.key(d.value.lineEdit(),Qt.Key_Return)
    assert w.p==base and w.link is d
    d.reject()
    assert w.p==base and not w.history
    d=select("target")
    d.arm("target")
    v=w.map
    pos=w.scene["finish"]
    a.click(v,v.screen(pos["x"],pos["z"]))
    assert d.value.currentText()=="finish",d.hint.text()
    with patch.object(w.recovery,"write",side_effect=OSError("refuse")):
        d.accept()
        assert w.p==base and not w.history and not w.recovery.folder
    d.accept()
    changed=deepcopy(base)
    changed["script"]=base["script"].replace("Move player approach","Move player finish")
    assert w.p==changed and len(w.history)==1 and load(w.recovery.folder/"unsaved.gped")==changed
    w.undo(False)
    assert w.p==base
    w.undo(True)
    assert w.p==changed
    round_trip(w,"retarget")
    w.undo(False)
    assert w.p==base
    d=select("extent")
    assert d.use.event=="land" and d.use.operand==3
    v=w.map
    assert v in d.targets and v.rect().contains(d.targets[v].toPoint())
    start=d.targets[v].toTuple()
    end=(start[0]+18,start[1])
    a.mouse(v,QEvent.MouseButtonPress,start,a.L,a.L)
    a.mouse(v,QEvent.MouseMove,end,held=a.L)
    a.app.sendEvent(v,QEvent(QEvent.WindowDeactivate))
    a.mouse(v,QEvent.MouseButtonRelease,end,a.L)
    assert not d.candidate and w.p==base
    a.mouse(v,QEvent.MouseButtonPress,start,a.L,a.L)
    a.mouse(v,QEvent.MouseMove,end,held=a.L)
    a.mouse(v,QEvent.MouseButtonRelease,end,a.L)
    assert d.candidate and int(d.value.currentText())==round(12000+18/v.zoom)
    a.key(v,Qt.Key_Escape)
    assert w.link is None and w.p==base
    d=select("extent")
    d.value.setCurrentText("8000001")
    assert not d.apply.isEnabled()
    d.value.setCurrentText("14000")
    d.accept()
    assert w.p["objects"]==base["objects"] and w.p["script"]==base["script"].replace("12000 18000","14000 18000")
    w.undo(False)
    d=select("target")
    d.value.setCurrentText("finish")
    w.script.appendPlainText("# newer draft")
    d.accept()
    assert w.p==base and w.script.toPlainText().endswith("newer draft")
    d.reject()
    w.set_script()
    d=select("target")
    d.value.setCurrentText("finish")
    w.layer_toggle("Waypoints",True,True)
    d.accept()
    assert w.p==base
    d.reject()
    w.layer_toggle("Waypoints",False,True)
    w.navigation("fighter")
    assert w.link.use.edit=="insert"
    w.link.value.setCurrentText("finish")
    w.link.accept()
    assert w.p["script"]==base["script"].replace("Startup","Startup\n  Move fighter finish")
    w.undo(False)
    assert w.p==base and w.check()
    round_trip(w,"restored")
    from PySide6.QtWidgets import QMessageBox
    w.script.appendPlainText("# preserve me")
    def respond(action):
        def choose_button():
            m=a.app.activeModalWidget()
            if action=="Cancel":
                m.button(QMessageBox.Cancel).click()
            else:
                next(b for b in m.buttons() if b.text()==action).click()
        a.QTimer.singleShot(0,choose_button)
        w.uses("approach")
    for action in ("Cancel","Return to draft"):
        respond(action)
        assert w.p==base and w.link is None and w.script.toPlainText().endswith("# preserve me")
    respond("Apply draft")
    assert w.p["script"].endswith("# preserve me") and w.link.guard.current()
    w.link.jump()
    assert w.script.textCursor().selectedText()
    w.undo(False)
    assert w.p==base
    w.close()
    print("Relay shift occurrence, preview, map pick, recovery, undo, redo, reopen, amounts, draft, locks and insertion passed")


if sys.argv[1]=="mission":
    links()


def world():
    from qt_world import World
    from project import create
    from districts import connect,add_dome
    from orbital import sector_at
    from space_assets import orbital_radius
    from media import CELL
    from custom_maps import new_map
    for game in ("gp1","gp2"):
        p=create(game,blank=True)
        k=source(p)
        add_dome(p,k,"North",3,3,0,8192,0,0)
        x,y=p["districts"]
        assert y["z"]-x["z"]-6*CELL==(CELL if game=="gp1" else 0)
        pristine=deepcopy(p)
        for wall,alt,code in ((1,0,1),(4,0,1),(0,8192,1),(0,0,128)):
            refused(lambda:connect(p,k,0,1,wall,alt,code))
            assert p==pristine
        connect(p,k,0,1,0,8191,127)
        validate(p)
        assert p["districts"][0]["portals"][0][0][4]==(0 if game=="gp1" else 1)
        p["districts"][0]["portals"].clear()
        before=deepcopy(p)
        refused(lambda:connect(p,k,0,1,0,10))
        assert p==before
        refused(lambda:add_dome(p,k,"overlap",3,3,0,8192,0,0))
    w=a.Studio(new_map("City"))
    w.show()
    a.pump(6)
    def show():
        d=w.world_preview=World(w,not w.regions)
        d.show()
        a.pump()
        return d
    def finish(d,cancel=False):
        if cancel:
            d.reject()
        else:
            assert d.ok.isEnabled(),d.status.text()
            d.accept()
            assert d.result(),d.status.text()
        w.world_preview=None
        a.pump()
    base=deepcopy(w.p)
    d=show()
    assert d.candidate and d.overview.grip
    grip=d.overview.grip.toTuple()
    a.mouse(d.overview,QEvent.MouseButtonPress,grip,a.L,a.L)
    a.mouse(d.overview,QEvent.MouseButtonRelease,(grip[0]-d.overview.scale*CELL,grip[1]),a.L)
    assert d.dimensions[0].value()==5 and d.candidate["districts"][-1]["columns"]==5
    finish(d,True)
    assert not w.history and w.p==base
    finish(show())
    assert w.region_id==1 and len(w.regions)==2
    d=show()
    d.mode.setCurrentIndex(1)
    assert not d.candidate
    d.wall.setCurrentIndex(3)
    d.alt.setValue(12288)
    assert len(d.pairs)==2
    finish(d)
    connected=deepcopy(w.p)
    assert len(w.history)==2 and connected["version"]==2
    refused(lambda:connect(w.p,w.k,1,0,3,12288))
    assert w.p==connected
    w.undo(False)
    assert all(not r["portals"] for r in w.p["districts"])
    w.undo(True)
    assert w.p==connected
    round_trip(w,"pair")
    w.close()
    report={}
    for owner in (0,1):
        p=deepcopy(connected)
        gate=p["districts"][owner]["portals"][0][0]
        border=p["districts"][1]["x"]
        p["objects"]["player"].update(x=border+(1 if owner else -1)*190000,
                                       y=22288,z=gate[2],yaw=gate[5])
        p["script"]=('objective 1 "Cross"\nStartup\n  OpenAll\n  ObjectiveAvailable 1\n  ActivateEvent crossed\n'
                     f'when crossed IsInDome player {1-owner} 0\n  Objective Done 1\n')
        name=f"from{owner}"
        with tempfile.TemporaryDirectory() as t:
            stage=Path(t)/"gates"
            compile_project(p,stage)
            snap=fly(p,stage,name,"run 550 1\nsnap across\nrun 1550 0\nsnap end\n")
            report[name]=snap
            print(name,snap["across"],snap["end"])
            assert (float(snap["across"].split(" pos ")[1].split()[0])-border)*(1 if not owner else -1)>0
            assert "result 1 " in snap["end"]
    w=a.open_map("outer-beacon")
    base=deepcopy(w.p)
    d=show()
    assert not d.candidate
    d.size.setValue(1)
    assert not d.candidate and "beacon" in d.status.text()
    d.coords["x"].setValue(10000)
    assert not d.candidate and "player" in d.status.text()
    finish(d,True)
    assert w.p==base and not w.history
    d=show()
    d.choice.setCurrentIndex(1)
    d.stars.setCurrentIndex(1)
    assert d.candidate and "S1 → S2" in d.details.toPlainText()
    finish(d)
    assert w.p["sectors"][1]["stars"]!=w.p["sectors"][1]["background"]
    w.undo(False)
    assert w.p==base
    w.undo(True)
    round_trip(w,"sectors")
    w.close()
    w=a.open_map("orbital")
    assert "sectors" not in w.p
    d=show()
    assert d.candidate,d.status.text()
    p=deepcopy(d.candidate)
    finish(d,True)
    assert "sectors" not in w.p
    p["sectors"].append(deepcopy(p["sectors"][0]))
    refused(lambda:validate(p))
    p["sectors"].pop()
    p["sectors"][0]["stars"]="gp2/story/1"
    refused(lambda:validate(p))
    w.close()
    r=16384
    q=orbital_radius(r)>>12
    p=dict(sectors=[dict(x=0,y=0,z=0,radius=r)]*2)
    for x,expected in ((-(q<<12)-1,None),(-(q<<12),1),(((q+1)<<12)-1,1),((q+1)<<12,None)):
        assert sector_at(None,dict(x=x,y=0,z=0),p)==expected
    print("World previews, rollback and signed lattice passed")
    a.dump("world",report)


if sys.argv[1]=="world":
    world()


def play_checks():
    from PySide6.QtWidgets import QMessageBox
    from libraries import config_path
    from qt_results import Result
    w=a.open_map("relay-shift")
    w.swap_panes("3d","front")
    w.script.setPlainText("# amended\n"+w.p["script"])
    w.script.document().setModified(True)
    assert w.check()
    w.play()
    first=w.test
    a.wait(lambda:not w.process or w.debug.data and w.surface.window_id)
    assert w.process and first.count==5,w.statusBar().currentMessage()
    from PySide6.QtWidgets import QListWidgetItem
    unmapped=QListWidgetItem("Unknown")
    unmapped.setData(Qt.UserRole,(0,"generated",first.serial,0))
    w.jump_event(unmapped)
    assert w.process and "no source line" in w.statusBar().currentMessage()
    assert w.debug.lines[3]==(11,"land"),w.debug.lines
    w.restart()
    a.wait(lambda:w.process and w.debug.data and w.surface.window_id and first is not w.test)
    assert not w.results.can_jump(first.serial)
    w.results.observe(first)
    assert w.test.count==5
    item=next(w.trace.item(i) for i in range(w.trace.count()) if "land ·" in w.trace.item(i).text())
    w.jump_event(item)
    assert not w.process and "when land" in w.script.textCursor().selectedText()
    print("Live edited source, Restart and Stop to line",w.test.ms)
    w.script.appendPlainText("# changed")
    w.jump_event(item)
    assert "Historical" in w.statusBar().currentMessage() and w.script.toPlainText().endswith("# changed")
    w.set_script()
    config_path().parent.mkdir(exist_ok=True,parents=True)
    config_path().write_text("{}")
    assert not w.results.can_jump(w.test.serial)
    assert not w.check() and "reopen GPed" in w.statusBar().currentMessage()
    config_path().unlink()
    run=w.test
    w.add_document(load(a.maps/"motorway-workshop.gped"))
    assert not w.results.can_jump(run.serial)
    w.results.observe(run)
    assert w.debug is None
    w.commands["Block"].trigger()
    ui=w.construction
    a.wait(lambda:ui.index is not None,150)
    ui.pick("0/27")
    snapshot=deepcopy(w.p)
    camera=w.camera.snapshot()
    with patch.object(QMessageBox,"question",return_value=QMessageBox.Yes):
        ui.play_here()
        assert w.process and w.test.temporary,w.statusBar().currentMessage()
        tested=load(w.run_dir/"snapshot.gped")
        assert tested==w.test.playing and tested["objects"]["player"]!=w.p["objects"]["player"]
        a.wait(lambda:not w.process or w.debug.data and w.surface.window_id)
        assert w.process and w.test.count==5
        w.commands["Stop and edit"].trigger()
    assert w.p==snapshot and not w.history and not w.recovery.folder
    assert w.camera.snapshot()==camera
    w.play()
    w.stop()
    assert not w.process and w.p==snapshot
    w.close_document(1)
    w.play()
    a.wait(lambda:w.process and w.process.processId())
    # Force compile_project to reject the nonempty private stage.
    (w.run_dir/"run").mkdir()
    (w.run_dir/"run"/"conflict").touch()
    a.wait(lambda:not w.process)
    assert w.test.values[2]=="failed preflight" and "empty" in w.statusBar().currentMessage(),(w.test.values,w.statusBar().currentMessage())
    w.undo(False)
    assert not w.dirty()
    w.close()
    print("Temporary snapshot, Stop, camera return, dependency, stale tab, interrupted and failed worker passed")


if sys.argv[1]=="mission-play":
    play_checks()


def outcomes():
    from script_tools import index
    from custom_maps import describe
    from hashlib import sha256
    path=a.maps/"blackout-run.gped"
    p=load(path)
    print(describe(p))
    events=index(p["script"])[2]
    report={"sha256":sha256(path.read_bytes()).hexdigest(),"events":events,"runs":{}}
    prefix="run 20 0\nsnap start\nrun 145 1\nsnap loaded\n"
    with tempfile.TemporaryDirectory() as t:
        stage=Path(t)/"run"
        out=compile_project(p,stage)
        assert (out/"custom-map.txt").read_text().strip()=="3"
        assert (out/"debrief.txt").read_text()==p["debrief"]
        for name,route in (("pending","run 100 0\n"),("success","run 500 1\nrun 1600 0\n"),("failure","run 2600 0\n")):
            inputs=prefix+route+"snap finish\n"
            snap=fly(p,stage,name,inputs)
            report["runs"][name]=dict(pad=inputs,snap=snap)
            print(name,snap["loaded"],snap["finish"])
            a.dump("outcomes",report)
            assert "0=2 1=1" in snap["loaded"] and "result 0 " in snap["loaded"]
            n={"pending":0,"success":1,"failure":2}[name]
            assert f"result {n} " in snap["finish"] and f"0=2 1={n+1}" in snap["finish"]
            if n:
                assert "screen 4 " in snap["finish"]
                fired=list(map(int,snap["finish"].split(" events ")[1].split(" messages")[0].split()))
                line,event=events[3+n]
                assert 3+n in fired and f"when {event} " in p["script"].splitlines()[line-1]


if sys.argv[1]=="outcomes":
    outcomes()


def benchmark():
    from hashlib import sha256
    from PySide6.QtCore import QObject
    from PySide6.QtWidgets import QStatusBar
    from statistics import median
    import math
    # Mark receipts for operations without an OpenGL frame. Do not count
    # the time to manufacture a screenshot as display latency.
    class Observer(QObject):
        def eventFilter(self,widget,e):
            if e.type()==QEvent.Paint:
                paints[widget]=a.clock()
            return False
    observer=Observer()
    paints={}
    raw={}
    swaps=[]
    def record(name,fn,widget=None):
        a.pump(3)
        t=a.clock()
        fn()
        handler=a.elapsed(t)
        if widget:
            obj=widget()
            a.wait(lambda:paints.get(obj,0)>=t,8)
            # Record the end of the processing pass containing the paint.
            visible=a.elapsed(t)
            paint=round((paints[obj]-t)*1000,3)
        else:
            a.wait(lambda:a.paints.get(w.map,0)>=t and swaps and swaps[-1]>=a.paints[w.map],8)
            paint=round((a.paints[w.map]-t)*1000,3)
            visible=round((next(s for s in swaps if s>=a.paints[w.map])-t)*1000,3)
        info.setdefault("processed_ms",{}).setdefault(name,[]).append(a.elapsed(t))
        raw.setdefault(name,[]).append([handler,paint,visible])
    w=a.open_map("motorway-workshop")
    w.show_views("Four","plan")
    v=w.perspective
    v.frameSwapped.connect(lambda:swaps.append(a.clock()))
    info={"theme":w.theme.name,"profile":w.camera.nav.profile,"settings":sha256(json.dumps(w.graphics,sort_keys=True).encode()).hexdigest(),
          "load":[os.getloadavg()[0]],"power":{},"poses":{}}
    for key in ("firmware/acpi/platform_profile","devices/system/cpu/cpu0/cpufreq/scaling_governor","class/power_supply/AC/online"):
        p=Path("/sys")/key
        if p.is_file():
            info["power"][key]=p.read_text().strip()
    plan=w.map
    original=deepcopy(w.p)
    for case in ("closed","open"):
        if case=="open":
            t=a.clock()
            w.commands["Block"].trigger()
            ui=w.construction
            tree=ui.tree.viewport()
            tree.installEventFilter(observer)
            a.wait(lambda:ui.index is not None,150)
            info["catalogue"]=a.elapsed(t)
            a.wait(lambda:ui.rows and ui.tree.topLevelItemCount() and paints.get(tree,0)>=t,8)
            info["catalogue_ready"]=a.elapsed(t)
            for i in range(5):
                if i:
                    ui.scope.setCurrentText("All")
                ui.pick("0/27")
                ui.open_seams()
                ui.edge.setCurrentIndex(1)
                ui.tree.viewport().installEventFilter(observer)
                record("fits",ui.find_fits,lambda:ui.tree.viewport())
                assert ui.key=="0/28" and ui.rows
            retain=deepcopy(ui.rows)
        for tool,table in (("Scenery","props"),("Lamp","lamps"),("Waypoint","objects")):
            if tool=="Scenery":
                w.rapid.pick(tool,"gp1/story/1/7936")
            else:
                w.set_tool(tool)
            w.select("player")
            w.focus()
            plan.setFocus()
            a.pump(6)
            x,y=a.centre(plan)
            poses=info["poses"][case+tool]=[]
            for i in range(6):
                pos=(x+26+3*i,y-(i%3)*4)
                a.mouse(plan,QEvent.MouseMove,pos)
                record(case+tool,lambda:a.click(plan,pos))
                assert len(w.history)==i+1 and w.selected in w.p[table]
                poses.append([w.scene[w.selected][axis] for axis in "xyz"])
                assert load(w.recovery.folder/"unsaved.gped")==w.p
            after=deepcopy(w.p)
            for redo in (False,True):
                for i in range(6):
                    plan.setFocus()
                    record(case+("Redo" if redo else "Undo"),lambda:w.history_action(redo))
                assert w.p==(after if redo else original)
            for i in range(6):
                w.undo(False)
            assert w.p==original and not w.dirty() and not w.recovery.folder
            if case=="open":
                assert ui.rows==retain
        w.set_tool("Select")
        w.show_views("Four","3d")
        w.camera.show=True
        a.pump(5)
        pt=a.centre(v)
        a.mouse(v,QEvent.MouseButtonPress,pt,a.R,a.R)
        for i in range(31):
            pos=(pt[0]+12+i,pt[1]+i//2)
            record(case+"Camera",lambda:a.mouse(v,QEvent.MouseMove,pos,held=a.R))
        a.mouse(v,QEvent.MouseButtonRelease,pos,a.R)
        assert w.p==original and not w.history and not v.failure
        a.dump("mission-speed",dict(info=info,raw=raw))
        print(case,"placement, recovery, undo, redo, camera passed")
    w.close()
    if sys.argv[1]=="mission-edits":
        info["load"].append(os.getloadavg()[0])
        a.dump("mission-edits",dict(info=info,raw=raw))
        return
    w=a.open_map("relay-shift")
    w.show_views("Four","plan")
    w.perspective.frameSwapped.connect(lambda:swaps.append(a.clock()))
    w.select("approach")
    new=hasattr(w,"results")
    bar=w.statusBar()
    bar.installEventFilter(observer)
    w.problems.viewport().installEventFilter(observer)
    for i in range(7):
        def find():
            w.uses("approach")
            if new:
                w.link.listing.viewport().installEventFilter(observer)
        record("find",find,lambda:w.link.listing.viewport() if new else w.problems.viewport())
        if new:
            d=w.link
            d.listing.setCurrentRow(next(j for j,r in enumerate(d.filtered) if r.edit=="target"))
            d.diff.viewport().installEventFilter(observer)
            record("preview+diff",lambda:d.value.setCurrentText("finish"),lambda:d.diff.viewport())
            assert "Move player finish" in d.diff.toPlainText()
            record("apply",d.accept)
            assert len(w.history)==1
            w.undo(False)
        else:
            w.docks["Problems"].hide()
        w.notice("Next check")
        record("check",w.check,lambda:bar)
        assert not w.dirty() and "passed" in bar.currentMessage()
    for i in range(3):
        t=a.clock()
        w.play()
        dispatch=a.elapsed(t)
        a.wait(lambda:not w.process or w.surface.window_id)
        embed=a.elapsed(t)
        a.wait(lambda:not w.process or w.debug.data)
        live=a.elapsed(t)
        assert w.process and w.debug.data
        raw.setdefault("play",[]).append([dispatch,embed,live])
        if new:
            info.setdefault("progress",[]).append(w.test.ms)
        record("return",w.stop)
        assert not w.process and not w.session and w.focusWidget() is w.views[w.active]
    w.close()
    info["load"].append(os.getloadavg()[0])
    a.dump("mission-speed",dict(info=info,raw=raw))
    for name,rows in raw.items():
        samples=sorted(row[2] for row in rows[1:])
        print(name,rows[0],len(samples),median(samples),samples[math.ceil(.95*len(samples))-1],samples[-1])


if sys.argv[1] in ("mission-speed","mission-edits"):
    benchmark()


def installed(portable=False):
    """Normal launchers in a private profile, plus F5 and a live failure jump."""
    from Xlib import X,XK,display
    from Xlib.ext import xtest
    from PySide6.QtCore import QTimer
    from PySide6.QtWidgets import QComboBox
    from shutil import copyfile
    from time import sleep
    data=a.home/"data/gpolice-recommissioned"
    root=(data/"current").resolve()
    player = root/"gp2/build/gped-player"
    native = portable and player.is_file()
    def worker(preview=True):
        for pid in Path(f"/proc/{proc.pid}/task/{proc.pid}/children").read_text().split():
            ps = Path("/proc")/pid
            try:
                if (ps/"exe").readlink() == player and (b"--gped-preview" in (ps/"cmdline").read_bytes().split(b"\0")) == preview:
                    if preview:
                        # Night Shift starts in City. Inspect only this
                        # worker's own redirected stderr, after its first draw.
                        log=(ps/"fd/2").readlink()
                        if (log.name!="preview.log" or not log.parent.name.startswith("view-")
                                or log.parent.parent!=root/"gp2/.local/gped/sessions"
                                or b"[graphics] City visibility:" not in log.read_bytes()):
                            continue
                    return pid
            except (OSError, PermissionError):
                continue
    path=root/"gp2/examples/gped/blackout-run.gped"
    assert path.read_bytes()==(a.maps/path.name).read_bytes()
    entry = path
    title_text = b"Blackout Run"
    if portable:
        from shutil import copytree
        from qt_workspace import workspace_settings
        from portable import Folder, MANIFEST
        example = root/"gp2/examples/projects/Night Shift"
        if os.environ.get("GPED_VERIFY_DEMO") == "1":
            from hashlib import sha256
            def contents(folder):
                files = {}
                for file in folder.rglob("*"):
                    assert not file.is_symlink()
                    if file.is_file():
                        files[file.relative_to(folder)] = sha256(file.read_bytes()).digest()
                return files
            installed_demo = root.parent/"Custom Maps/Night Shift"
            assert (root.parent/"current").resolve() == root
            assert not installed_demo.is_symlink() and contents(installed_demo) == contents(example)
            example = installed_demo
            print("Verified and copied the installed editable Night Shift folder")
        target = data/"Custom Maps/Night Shift"
        copytree(example, target)
        entry = target/MANIFEST
        project = Folder(entry)
        path = project.load()[1]
        title_text = b"Docks"
        settings = workspace_settings()
        settings.setValue("bindings/mission.script", "Ctrl+Alt+J")
        if native:
            settings.setValue("bindings/settings.native", "Ctrl+Alt+N")
            settings.setValue("bindings/mission.restart", "F9")
        settings.sync()
    env=dict(os.environ)
    for k in ("WOJ_NATIVE_BINARY","GPED_GP1_ROOT","GPED_GP1_DATA","WOJ_CUE","PYTHONPATH"):
        env.pop(k,None)
    copyfile(root/"gp1/config/GPoliceNative.ini", data/"GPoliceNative.ini")
    copyfile(root/"gp2/config/GPoliceWOJ.ini",env["WOJ_CONFIG"])
    def command(*args):
        r=subprocess.run(args,env=env,capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr[-500:]
    for bits in ([],["--32"]):
        command("gpolice-play","--check",*bits)
        command("gpolice-woj","--check-config","--config",env["WOJ_CONFIG"],*bits)
    command("gpolice-editor","--check-install")
    command("gpolice-editor","--check",entry)
    print("Native configs, both architectures, launcher Check passed",root.name)
    con=display.Display()
    def windows():
        for win in con.screen().root.query_tree().children:
            try:
                title=win.get_full_property(con.intern_atom("_NET_WM_NAME"),X.AnyPropertyType)
                if title and title_text in title.value and win.get_attributes().map_state==X.IsViewable:
                    yield win
            except Exception:
                continue
    def keys(sequence):
        for event,sym in sequence:
            xtest.fake_input(con,event,con.keysym_to_keycode(XK.string_to_keysym(sym)))
        con.sync()
    def tap(sym):
        keys([(X.KeyPress,sym),(X.KeyRelease,sym)])
    if portable:
        with (a.home/"edit.log").open("w") as f:
            proc=subprocess.Popen(["gpolice-editor","--ui","qt",entry],env=env,stdout=f,stderr=f)
            try:
                a.wait(lambda:proc.poll() is not None or list(windows()),45)
                assert proc.poll() is None
                win=next(windows())
                win.set_input_focus(X.RevertToParent,X.CurrentTime)
                con.sync()
                sleep(1)
                def chord(*sequence):
                    keys([(X.KeyPress,s) for s in sequence]+[(X.KeyRelease,s) for s in reversed(sequence)])
                    sleep(.25)
                if native:
                    chord("Control_L","Alt_L","n")
                    a.wait(worker,45)
                    sleep(1)
                    assert worker()
                    print("Installed preview before editing",player.name)
                chord("Control_L","Alt_L","j")
                chord("Control_L","End")
                tap("Return")
                chord("Shift_L","3")
                tap("p")
                tap("1")
                chord("Control_L","s")
                a.wait(lambda:"#p1" in load(path)["script"],8)
                chord("Control_L","q")
                assert proc.wait(timeout=15)==0
                assert "#p1" in Folder(entry).load()[0]["script"]
                print("Installed manifest launch, script edit, Save and close passed")
            finally:
                if proc.poll() is None:
                    proc.terminate()
                    proc.wait(10)
    log=a.home/"installed.log"
    with log.open("w") as f:
        proc=subprocess.Popen(["gpolice-editor","--ui","qt",entry],env=env,stdout=f,stderr=f)
        try:
            a.wait(lambda:proc.poll() is not None or list(windows()))
            assert proc.poll() is None
            win=next(windows())
            win.set_input_focus(X.RevertToParent,X.CurrentTime)
            con.sync()
            sleep(1)
            if native:
                assert not worker()
                chord("Control_L","Alt_L","n")
                a.wait(worker,45)
                sleep(1)
                assert worker()
                print("Reopened in Editor and selected native preview")
            tap("F7")
            sleep(1)
            tap("F5")
            def live():
                for file in (a.home/"tmp").glob("gped-play-*/mission-state.json"):
                    if load(file.parent/"snapshot.gped")==load(path):
                        return json.loads(file.read_text())
            a.wait(live,120)
            assert live()["objectives"].get("1")==1
            # State can appear before SDL is parented and ready for input.
            # Never force focus onto the child or retry the stop key.
            from Xlib import error
            pid_atom=con.intern_atom("_NET_WM_PID")
            start=a.clock()
            observed=[]
            def ready_for_input():
                focus=con.get_input_focus().focus
                if not hasattr(focus,"id"):
                    status="no focused client"
                else:
                    try:
                        prop=focus.get_full_property(pid_atom,X.AnyPropertyType)
                        owner=int(prop.value[0]) if prop is not None and len(prop.value)==1 else None
                        parent=focus
                        while parent.id not in (win.id,con.screen().root.id):
                            parent=parent.query_tree().parent
                        children=Path(f"/proc/{proc.pid}/task/{proc.pid}/children").read_text().split()
                        if str(owner) in children:
                            status="attached player" if parent.id==win.id else "external player"
                        elif parent.id==win.id:
                            status="editor"
                        else:
                            status="other"
                    except error.XError:
                        status="changing"
                if not observed or observed[-1]!=status:
                    print("Native state to X input focus",a.elapsed(start),status)
                    observed.append(status)
                return status=="attached player"
            a.wait(ready_for_input,12)
            assert live()["objectives"].get("1")==1
            if portable:
                tap("F8")
                a.wait(lambda: con.get_input_focus().focus == win, 8)
                assert live()["objectives"].get("1")==1
                print("F8 returned focus to the editor with the mission still running")
                if native:
                    first = worker(False)
                    assert first and not worker()
                    # X sends a key to the descendant under the pointer
                    # when focus is its parent. Move back to the menu bar.
                    pos=con.screen().root.translate_coords(win,22,9)
                    def over_menu():
                        xtest.fake_input(con,X.MotionNotify,x=pos.x,y=pos.y)
                        con.sync()
                        sleep(.15)
                        cursor=con.screen().root.query_pointer()
                        return (cursor.root_x,cursor.root_y)==(pos.x,pos.y)
                    a.wait(over_menu,20)
                    assert con.get_input_focus().focus==win
                    print("SDL released confinement, pointer back over the menu")
                    tap("F9")
                    a.wait(lambda:worker(False)!=first,15)
                    a.wait(lambda:worker(False) and live(),70)
                    a.wait(ready_for_input,15)
                    assert live()["objectives"].get("1")==1
                    tap("F8")
                    a.wait(lambda:con.get_input_focus().focus==win,8)
                    print("Observed F5 and Restart in distinct",player.name,"processes")
            keys([(X.KeyPress,"Shift_L"),(X.KeyPress,"F5"),(X.KeyRelease,"F5"),(X.KeyRelease,"Shift_L")])
            a.wait(lambda:not list((a.home/"tmp").glob("gped-play-*")),12)
            if native:
                a.wait(worker,45)
                sleep(1)
                assert worker() and not worker(False)
                print("Preview restored on return")
            print("Installed Qt title, F7, real-start F5, objective 1 and Shift+F5 passed")
            win.set_input_focus(X.RevertToParent,X.CurrentTime)
            keys([(X.KeyPress,"Control_L"),(X.KeyPress,"q"),(X.KeyRelease,"q"),(X.KeyRelease,"Control_L")])
            assert proc.wait(timeout=10)==0
        finally:
            if proc.poll() is None:
                proc.terminate()
                proc.wait(10)
            con.close()
    if portable:
        print("Installed project reopened with the saved script in the live native snapshot")
        return
    w=a.open_map("relay-shift")
    def select():
        dialog=a.app.activeModalWidget()
        maps=dialog.findChild(QComboBox)
        maps.setCurrentIndex(maps.findText("Example · blackout-run"))
        assert maps.currentIndex()>=0
        dialog.accept()
    QTimer.singleShot(150,select)
    w.library()
    assert w.p==load(path)
    round_trip(w,"station")
    assert w.check()
    w.play()
    try:
        a.wait(lambda:not w.process or w.surface.window_id and w.debug.data,120)
        assert w.process,w.statusBar().currentMessage()
        con=w.surface.connection
        w.surface.window_id.set_input_focus(X.RevertToParent,X.CurrentTime)
        keys([(X.KeyPress,"w")])
        try:
            a.wait(lambda:w.debug.data["objectives"].get("1")==2,30)
        finally:
            keys([(X.KeyRelease,"w")])
        assert w.debug.data["objectives"]["2"]==1
        a.wait(lambda:w.debug.data.get("objectives",{}).get("2")==3,90)
        assert 5 in w.debug.data["recent"]
        item=next(w.trace.item(i) for i in range(w.trace.count()) if "blackout · fired" in w.trace.item(i).text())
        w.jump_event(item)
        assert "when blackout TimeRelative 15" in w.script.textCursor().selectedText()
        assert not w.process and w.p==load(path) and not w.history
        print("Custom maps, Save As, reopen, Check, W release at pickup and live failure diagnosis passed")
    finally:
        w.stop()
    w.close()


if sys.argv[1] in ("mission-install","portable-install"):
    installed(sys.argv[1]=="portable-install")


def frames():
    """Sample actual embedded X11 content after an observed mission state."""
    from Xlib import X
    w=a.open_map("relay-shift")
    w.show_views("Four","plan")
    trials=[]
    for i in range(3):
        a.pump(5)
        t=a.clock()
        w.play()
        times={"dispatch":a.elapsed(t)}
        a.wait(lambda:not w.process or w.surface.window_id)
        times["embedded"]=a.elapsed(t)
        assert w.process and w.surface.window_id
        target=w.surface.window_id
        g=target.get_geometry()
        def visible():
            # Read pixels only from this private, PID-checked game child.
            values=target.get_image(0,0,g.width,g.height,X.ZPixmap,0xffffffff).data
            colours=a.np.frombuffer(values,dtype=a.np.uint32)[::43]
            return len(a.np.unique(colours))>64
        # Timestamp the first non-trivial content even if it is a loading
        # picture. Continue to require fresh pixels after mission state.
        def ready():
            assert w.process and w.surface.window_id is target
            if w.debug.data:
                times.setdefault("live",a.elapsed(t))
            if "first_content" not in times and visible():
                times["first_content"]=a.elapsed(t)
            return "live" in times and "first_content" in times
        a.wait(ready)
        a.wait(visible,10)
        times["live_pixels"]=a.elapsed(t)
        times["size"]=[g.width,g.height]
        trials.append(times)
        print("Embedded mission",i,times)
        w.stop()
        assert not w.process
    w.close()
    a.dump("frames",trials)


if sys.argv[1]=="mission-frames":
    frames()
