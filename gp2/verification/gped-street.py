"""Row 5a regression and latency checks. Use gped-tools-private.sh street*."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
from threading import Event
from unittest.mock import patch
import hashlib
import json
import os
import runpy
import sys
import time

from PySide6.QtCore import Qt,QEvent,QPointF,QObject
from PySide6.QtWidgets import QMessageBox

audit = runpy.run_path(str(Path(__file__).with_name("gped-inspect.py")))
a, pose = audit["a"], audit["pose"]
from block_library import Index, SIDES
from build import linked_assets
from city_fits import touching, inventory, prove, Search
from city_workshop import frame
from construction import erase, fresh, write, snapshot, recipe
from custom_maps import CITY
from project import load, save, validate
from qt_theme import CHOICES
from terrain import view_cell
from urban_regions import read_regions

def fixture():
    p = load(a.maps/"motorway-workshop.gped")
    for k in list(p["cells"]):
        if k!="0/27":
            erase(p,k)
    return p

def open_city(p):
    path = a.home/"city.gped"
    save(path,p)
    w = a.Studio(load(path),path)
    w.resize(1366,768)
    w.show()
    w.activateWindow()
    w.show_views("Four","plan")
    a.pump(6)
    start = a.clock()
    w.commands["Block"].trigger()
    ui = w.construction
    a.wait(lambda:ui.index,180)
    print("Index",a.elapsed(start))
    return w,ui,ui.street

def assert_refused(fn):
    try:
        fn()
    except (ValueError,KeyError,RuntimeError,OSError):
        return
    raise AssertionError("Unexpected pass")

def proof():
    index = Index().build()
    out = dict(sources=index.fingerprints, groups=len(index.groups), errors=index.errors,
               count=len(index.rows), cases={}, variants={}, native={})
    for ref,row in index.rows.items():
        stats = out["variants"].setdefault(ref.split("/")[0],Counter())
        stats["slots"] += 1
        stats["empty" if not row[2] else row[4].split()[0]] += 1
        for name in ("unused","gate-code","two-level","ramp"):
            stats[name] += int(name in row[4])
    p = fixture()
    def review(name,m,target,check=None):
        anchors = touching(m,target)
        pool,counts = inventory(index,anchors)
        out["cases"][name] = dict(sides=counts,common=len(pool),
            digest=hashlib.sha256(json.dumps(sorted(pool)).encode()).hexdigest(),
            owners=Counter(r.split("/")[0] for r,t,h in pool))
        print(name, counts,len(pool))
        if check:
            assert check in pool
            rows = prove(m,index,target,anchors,check,Event())
            out["native"][name] = dict(pose=check,rows=rows)
        return pool
    east = ("P-M1/22",1,0)
    pool = review("east",p,"0/28",east)
    bad = ("W-M1/6",1,0)
    assert bad in pool
    anchors = touching(p,"0/28")
    try:
        prove(p,index,"0/28",anchors,bad,Event())
    except ValueError as exc:
        assert "lane change" in str(exc)
        out["withheld"] = str(exc)
    else:
        raise AssertionError("Corner passed")
    q = deepcopy(p)
    q["cells"]["0/27"][1]=1
    review("south",q,"0/35",("P-M1/22",2,0))
    q = deepcopy(p)
    write(q,"0/29",fresh("W-M1/36"),0,4)
    assert east not in review("conflict",q,"0/28")
    q["cells"]["0/29"][2]=0
    review("two",q,"0/28",east)
    q["blocks"]["0/29"]["recipe"]["patches"]["m/0"]={"height":1}
    assert east not in review("patch",q,"0/28")
    q["blocks"]["0/29"]["recipe"]["patches"]["m/0"]={"locked":True}
    assert_refused(lambda:touching(q,"0/28"))
    q["blocks"]["0/29"]["recipe"]=fresh("W-M999/1")
    assert_refused(lambda:touching(q,"0/28"))
    q=load(a.maps/"motorway-workshop.gped")
    assert_refused(lambda:touching(q,"0/28"))
    erase(q,"0/28")
    assert not review("workshop",q,"0/28")
    for replies in ([],[("other","clear")],[("other","corrupt")]):
        with patch("city_fits.native_probes",return_value=replies):
            assert_refused(lambda:prove(p,index,"0/28",anchors,east,Event()))
    for exc in (FileNotFoundError(),TimeoutError(),RuntimeError("incomplete")):
        with patch("city_fits.native_probes",side_effect=exc):
            assert_refused(lambda:prove(p,index,"0/28",anchors,east,Event()))
    a.dump("street-proof",out)


def pick_picture(s):
    a.wait(lambda:s.checked or s.job is None)
    assert s.list.count(), (s.heading.text(),s.status.text(),s.details)
    item=s.list.item(0)
    assert not item.icon().isNull()
    a.click(s.list.viewport(),s.list.visualItemRect(item).center().toTuple())
    a.wait(lambda:s.accept.isEnabled(),15)
    assert s.seen and s.pose in s.checked
    return s.pose


def verify(w,key,expected,name):
    path=a.home/(name+".gped")
    p=w.p
    ref,t,y=expected
    assert p["cells"][key]==[0,t,y] and recipe(p,key)==fresh(ref)
    assert load(w.recovery.folder/"unsaved.gped")==p
    save(path,p)
    assert load(path)==p
    old=path.read_bytes()
    with patch("project.os.replace",side_effect=OSError("interrupted save")):
        assert_refused(lambda:save(path,fixture()))
    assert path.read_bytes()==old
    bank=linked_assets(load(path))
    grid=bank.changed[CITY.grid_id][0]
    regions=read_regions(grid)
    reg,n=map(int,key.split("/"))
    tile,packed=regions[reg].cells[n*2:n*2+2]
    assert packed==(y*4+t)%256
    print(name,key,ref,t,y,"packed",tile,packed)
    return dict(key=key,source=ref,turn=t,base=y,packed=[tile,packed],
                grid=hashlib.sha256(grid).hexdigest(),script=audit["digest"](p["script"]),
                portals=audit["digest"](p["districts"]))


def workflow():
    p=fixture()
    w,ui,s=open_city(p)
    out=audit["context"](w)
    def plan(key):
        x,y,z,_=frame(w.p,key)
        return w.map.screen(x,z)
    w.map.zoom=.00073
    w.map.cx,w.map.cz=3997696+65536,4128768
    w.map.pending_fit=False
    w.redraw()
    a.pump()
    a.click(w.map,plan("0/27"))
    assert ui.key=="0/27",ui.key
    a.click(w.map,plan("0/28"))
    assert s.active==("0/27",1,"0/28"),(s.active,ui.key)
    a.key(w.map,Qt.Key_Return)
    assert w.p==p and not w.history
    a.wait(lambda:s.job is None)
    east=pick_picture(s)
    assert east==("P-M1/22",1,0) and view_cell(w,28)==(0,1,0,snapshot(fresh(east[0])))
    a.screenshot(ui,"checked")
    a.mouse(w.map,QEvent.MouseButtonPress,plan("0/28"),a.L,a.L)
    a.key(s.list,Qt.Key_R)
    a.mouse(w.map,QEvent.MouseButtonRelease,plan("0/28"),a.L)
    assert not s.accept.isEnabled() and not w.history
    a.wait(lambda:s.job is None)
    assert s.pose[1]==2 and not s.accept.isEnabled()
    a.key(s.list,Qt.Key_Return)
    assert not w.history
    a.key(s.list,Qt.Key_R,Qt.ShiftModifier)
    a.wait(lambda:s.accept.isEnabled(),30)
    assert s.pose==east
    with patch("qt_extend.QInputDialog.getText",return_value=("W-M1/6 90 0",True)):
        s.check_source()
    a.wait(lambda:s.job is None)
    assert "lane change" in s.status.text() and ("W-M1/6",1,0) not in s.checked,s.status.text()
    out["refusal"]=s.status.text()
    a.key(s.list,Qt.Key_Escape)
    assert w.p==p and not ui.ghosts and not w.history
    # Lower and upper approaches resolve the same owner in the alpha-tested ID pass.
    for eye,look in [((5900,85000,-9600),(5900,0,-9600)),
                     ((-40000,11500,-12288),(5900,0,-12288))]:
        pose(w,eye,look)
        v=w.perspective
        assert v.cell_hit(QPointF(*a.centre(v)))[0]=="0/27"
        a.click(v,a.centre(v))
        assert ui.key=="0/27" and not w.history
    s.buttons[1].click()
    pick_picture(s)
    with patch.object(w.recovery,"write",side_effect=OSError("simulated write failure")):
        s.commit()
    assert w.p==p and not w.history and not s.active
    s.start(1)
    pick_picture(s)
    a.click(w.map,plan("0/28"))
    assert len(w.history)==1 and ui.key=="0/28" and s.active==("0/28",1,"0/29")
    a.mouse(w.map,QEvent.MouseButtonDblClick,plan("0/28"),a.L,a.L)
    a.mouse(w.map,QEvent.MouseButtonRelease,plan("0/28"),a.L)
    assert len(w.history)==1
    out["east"]=verify(w,"0/28",east,"east")
    a.wait(lambda:s.checked or not s.job)
    assert s.checked
    a.key(s.list,Qt.Key_Z,Qt.ControlModifier)
    assert w.p==p and not s.active and ui.key=="0/27"
    w.commands["Redo"].trigger()
    assert load(a.home/"east.gped")==w.p
    assert w.save_map() and load(w.path)==w.p
    w.undo(False)
    ui.pick("0/27")
    a.key(w.map,Qt.Key_R)
    assert w.p["cells"]["0/27"]==[0,1,0]
    s.buttons[2].click()
    south=pick_picture(s)
    assert south==("P-M1/22",2,0)
    a.key(s.list,Qt.Key_Return)
    assert len(w.history)==2
    out["south"]=verify(w,"0/35",south,"south")
    s.exit()
    ui.pick("0/27")
    before=deepcopy(w.p)
    s.start(2)
    assert "occupied" in s.heading.text()
    s.exit()
    for side in (0,1,3,1,0,1):
        s.start(side)
    ui.tabs.setCurrentIndex(3)
    assert not s.active and not ui.ghosts
    ui.tabs.setCurrentIndex(0)
    s.start(1)
    w.locked["Terrain"]=True
    assert not s.review()
    w.locked["Terrain"]=False
    s.start(3)
    with patch("qt_extend.dependencies",return_value="changed"):
        assert not s.review()
    s.start(0)
    s.focus(Qt.ApplicationInactive)
    assert not s.active
    s.start(1)
    w.set_playing(True)
    assert not s.active
    w.set_playing(False)
    w.commands["Terrain blocks"].trigger()
    ui.themes.save("W-M1/6","Foundry, Motorways, Freight")
    ui.themes.filter.setCurrentText("Foundry")
    assert sum(map(len,ui.rows))==1 and ui.key=="0/27" and w.p==before
    ui.themes.save("W-M1/6","Freight, Motorways")
    assert json.loads(ui.themes.path.read_bytes())["W-M1/6"]==["Freight","Motorways"]
    ui.themes.save("W-M1/6","")
    assert not ui.themes.tags and ui.themes.path.with_suffix(".json.bak").exists()
    ui.tree.setCurrentItem(ui.tree.topLevelItem(1))
    viewed=ui.tree.currentItem().data(0,Qt.UserRole)[0]
    ui.star()
    assert viewed in ui.refs("stars")
    assert not ui.pending and not ui.ghosts and ui.key=="0/27" and w.p==before
    ui.pick("0/27")
    ui.brush()
    with patch.object(QMessageBox,"question",return_value=QMessageBox.No) as ask:
        ui.apply(True)
        assert ask.called and w.p==before
    def changed(*args):
        ui.set_pose((ui.turn.currentIndex()+1)%4,0)
        return QMessageBox.Yes
    with patch.object(QMessageBox,"question",side_effect=changed) as ask:
        assert_refused(lambda:ui.apply(True))
        assert ask.called and w.p==before
    ui.keyboard("Esc")
    w.saved=deepcopy(w.p)
    q=load(a.maps/"motorway-workshop.gped")
    erase(q,"0/28")
    write(q,"0/0",fresh("W-M1/36"),0,0)
    w.add_document(q)
    w.enter_scope("Cells")
    ui=w.construction
    s=ui.street
    a.wait(lambda:ui.index,150)
    ui.pick("0/0")
    s.start(0)
    assert "outside" in s.heading.text()
    ui.pick("0/27")
    s.start(1)
    a.wait(lambda:s.job is None)
    assert "No checked fit here" in s.status.text() and not s.checked,(s.heading.text(),s.status.text())
    out["empty"]=s.status.text()
    s.start(0)
    w.add_document(load(a.maps/"blackout-run.gped"))
    assert not s.active
    w.enter_scope("Cells")
    ui=w.construction
    s=ui.street
    initial=deepcopy(w.p)
    def prepare(q):
        for lamp in q["lamps"].values():
            lamp["z"]-=lamp["z"]%128
        write(q,"0/26",fresh("W-M1/36"),3,0)
    w.change(prepare)
    ui.pick("0/26")
    s.buttons[0].click()
    pick_picture(s)
    s.cancel.click()
    s.buttons[3].click()
    s.cancel.click()
    s.buttons[0].click()
    assert pick_picture(s)==("P-M1/22",0,0)
    s.accept.click()
    assert ui.key=="0/20"
    assert pick_picture(s)==("P-M1/22",0,0)
    a.key(s.list,Qt.Key_Return)
    assert ui.key=="0/14"
    w.undo(False)
    assert "0/14" not in w.p["cells"]
    w.undo(True)
    out["gate"]=verify(w,"0/14",("P-M1/22",0,0),"gate")
    assert all(initial[k]==w.p[k] for k in ("script","gates","districts","props","objects"))
    s.exit()
    saved, camera = deepcopy(w.p), w.camera.snapshot()
    w.commands["Check"].trigger()
    assert "Check passed" in w.statusBar().currentMessage(),w.statusBar().currentMessage()
    w.play_action.trigger()
    a.wait(lambda:not w.process or (w.run_dir/"mission-state.json").exists(),120)
    assert w.process and load(w.run_dir/"snapshot.gped")==saved,w.statusBar().currentMessage()
    w.registry["mission.stop"].trigger()
    a.wait(lambda:not w.process,25)
    assert w.p==saved and w.camera.snapshot()==camera
    out["gate"]["play"]="F7, F5 snapshot, Stop and camera"
    w.saved=deepcopy(w.p)
    ui.pick("0/26")
    s.start(3)
    job=s.job
    w.set_region(1)
    assert not s.active and (not job or job.stop.is_set())
    w.set_region(0)
    w.enter_scope("Cells")
    w.construction.pick("0/26")
    w.construction.street.start(3)
    task=w.construction.street.task
    w.close()
    a.wait(task.done,20)
    a.dump("street",out)
    print("Street workflow passed",out["platform"])


if sys.argv[1]=="street-proof":
    proof()
elif sys.argv[1]=="street":
    workflow()


def latency():
    from qt_results import digest
    import resource
    def space():
        return [int(Path("/proc/self/statm").read_text().split()[1])*os.sysconf("SC_PAGE_SIZE"),
                sum(p.stat().st_size for p in a.home.rglob("*") if not p.is_symlink() and p.is_file())]
    w,ui,s=open_city(fixture())
    w.show_views("Four","plan")
    v=w.perspective
    v.clock_at=lambda now:11200
    ui.pick("0/27")
    a.pump(6)
    out=dict(context=audit["context"](w),feedback={},space=[space()])
    swaps=[]
    v.frameSwapped.connect(lambda:swaps.append(a.clock()))
    class Watch(QObject):
        latest=0
        def eventFilter(self,obj,event):
            if event.type()==QEvent.Paint and s.list.count() and s.list.isVisible():
                self.latest=a.clock()
            return False
    listener=Watch()
    s.list.viewport().installEventFilter(listener)
    def once(name,fn,ready=lambda:True,visible=False):
        start=a.clock()
        fn()
        dispatch=a.elapsed(start)
        a.wait(lambda: ready() and (listener.latest>=start if visible else True),60)
        feedback=a.elapsed(start)
        if not visible:
            a.wait(lambda:swaps and swaps[-1]>=start,15)
        swap=next((round(1000*(t-start),3) for t in swaps if t>=start),None)
        out["feedback"].setdefault(name,[]).append([dispatch,feedback,swap])
    for i in range(8):
        once("side",lambda:s.buttons[1].click(),lambda:bool(s.checked),True)
        a.wait(lambda:s.job is None)
        once("preview",lambda:s.list.setCurrentRow(0),lambda:s.accept.isEnabled())
        assert s.pose==("P-M1/22",1,0)
        if not i:
            out["coldChecks"]=s.details
            out["space"].append(space())
        once("invalidTurn",lambda:s.rotate(1),lambda:not s.job and s.seen)
        assert not s.accept.isEnabled()
        once("returnTurn",lambda:s.rotate(-1),lambda:s.accept.isEnabled())
        once("cancel",s.exit)
        once("rapid",lambda:[s.start(side) for side in (3,0,2,1)],lambda:bool(s.checked),True)
        pick_picture(s)
        start=a.clock()
        once("place",s.commit)
        a.wait(lambda:s.checked and listener.latest>=start,45)
        out.setdefault("continuation",[]).append(a.elapsed(start))
        assert ui.key=="0/28"
        once("undo",lambda:w.undo(False))
        once("redo",lambda:w.undo(True))
        w.undo(False)
        ui.pick("0/27")
        a.pump()
        assert not w.history and w.p==fixture()
        print("Cycle",i,out["continuation"][-1])
    out["space"].append(space())
    out.update(cachePages=len(s.cache),icons=len(s.pictures),peakKiB=resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)
    w.close()
    a.dump("street-speed",out)


def layouts():
    w,ui,s=open_city(fixture())
    ui.pick("0/27")
    s.start(1)
    a.wait(lambda:not s.job)
    pick_picture(s)
    result=[]
    for theme in CHOICES:
        for scale in ("Auto","100","125","150","175","200"):
            w.prefs.setValue("appearance",theme)
            w.prefs.setValue("scale",scale)
            w.apply_style()
            for width,height,mode,active in [(520,375,"Four","plan"),(1024,700,"Pair","3d"),(1366,768,"Single","plan")]:
                w.resize(width,height)
                ui.resize(min(550,width-40),min(820,height-60))
                w.show_views(mode,active)
                a.pump(4)
                assert s.active and not w.history and s.accept.isEnabled()
                assert all(c.isVisible() and c.accessibleName() for c in s.buttons)
                assert w.play_action.isEnabled() and s.list.isVisible()
                result.append([theme,scale,mode,w.width(),w.height(),ui.width(),ui.size().height(),
                               s.list.viewport().width(),s.list.viewport().height(),s.view.width(),s.view.height()])
                if scale=="200" and mode=="Four":
                    a.screenshot(ui,"street-"+theme)
    print("Layout trials",len(result))
    a.dump("street-layout",result)
    w.close()


if sys.argv[1]=="street-speed":
    latency()
elif sys.argv[1]=="street-layout":
    layouts()
