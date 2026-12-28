"""Private Qt and exact route checks. Run via gped-tools-private.sh roads*."""
from copy import deepcopy
from pathlib import Path
from threading import Event
from unittest.mock import patch
from PySide6.QtCore import Qt
import json
import os
import runpy
import sys
import time

old=runpy.run_path(str(Path(__file__).with_name("gped-street.py")))
a=old["a"]
from city_workshop import frame
from construction import erase, fresh, recipe, snapshot, write
from custom_maps import new_map
from project import load,save
from road_routes import prove,MODES


def ready(r):
    a.wait(lambda:r.street.accept.isEnabled() or not (r.job or r.delay.isActive()) and not r.current,60)
    assert r.street.accept.isEnabled(), (r.pins,r.street.status.text(),r.failures)


def point(w,key):
    x,y,z,_=frame(w.p,key)
    return w.map.screen(x,z)


def workflow():
    report={}
    for name,mode,pins,count in (("blank",2,[25,29],7),("workshop",1,[27,30],3),
                                 ("gate",1,[26,14],2),("branch",0,[25,29,27,43,11],9)):
        if name=="workshop":
            p=old["fixture"]()
        elif name=="gate":
            p=load(a.maps/"blackout-run.gped")
            for lamp in p["lamps"].values():
                lamp["z"]-=lamp["z"]%128
            write(p,"0/26",fresh("W-M1/36"),3,0)
        else:
            p=new_map(width=8,depth=8)
        w,ui,s=old["open_city"](p)
        r=s.routes
        w.map.zoom=.00039
        w.map.cx,w.map.cz=frame(p,"0/"+str(pins[0]))[0]+(131072 if name!="gate" else 0),4128768
        w.map.pending_fit=False
        w.redraw()
        a.pump()
        if name=="gate":
            w.commands["Plan route"].trigger()
        else:
            a.click(s.multi)
        a.pump()
        assert r.active,(s.heading.text(),w.statusBar().currentMessage())
        r.mode.setCurrentIndex(mode)
        def click(n):
            key="0/"+str(n)
            pos=point(w,key)
            a.click(w.map,pos)
            assert r.pins and r.pins[-1]==key,(pos,key,r.pins,s.status.text(),w.statusBar().currentMessage())
        if name=="gate":
            click(26)
            a.click(r.gate)
            assert r.pins==["0/26","0/14"],r.pins
        else:
            for n in pins:click(n)
        ready(r)
        a.wait(lambda:r.job is None)
        print(name,r.pins,s.status.text(),r.choice.count())
        assert r.current and len(ui.ghosts)==count and not w.history
        a.screenshot(ui,"route-"+name)
        a.screenshot(w,"roadmap-"+name)
        if name=="blank":
            assert len(r.options)>=2
            a.key(w.map,Qt.Key_BracketRight)
            ready(r)
            assert r.choice.currentIndex()==1
            a.key(w.map,Qt.Key_Backspace)
            assert len(r.pins)==1 and not ui.ghosts and not w.history
            click(pins[-1])
            ready(r)
            a.key(w.map,Qt.Key_Escape)
            assert not r.active and w.p==p and not ui.ghosts
            assert ui.tabs.currentIndex()==s.tab and w.commands["Check"].isEnabled()
            s.multi.click()
            for n in pins:click(n)
            ready(r)
            with patch.object(w.recovery,"write",side_effect=OSError("full")):
                s.accept.click()
            assert not w.history and w.p==p
            s.multi.click()
            for n in pins:click(n)
            ready(r)
        approved=r.current
        if name=="blank":a.key(w.map,Qt.Key_Return)
        else:a.click(s.accept)
        assert len(w.history)==1 and not ui.ghosts and not r.active,(s.status.text(),w.statusBar().currentMessage())
        saved=deepcopy(w.p)
        assert len(saved["cells"])==len(p["cells"])+count
        assert all(saved[k]==p[k] for k in ("props","objects","script","gates","districts","lamps") if k in p)
        for key,(_,turn,y,token) in approved["poses"].items():
            assert snapshot(recipe(saved,key))==token and saved["cells"][key]==[0,turn,y]
        assert load(w.recovery.folder/"unsaved.gped")==saved
        w.undo(False)
        assert w.p==p
        w.undo(True)
        assert w.p==saved
        path=a.home/(name+".gped")
        save(path,saved)
        assert load(path)==saved
        w.saved=deepcopy(w.p)
        w.commands["Check"].trigger()
        assert "Check passed" in w.statusBar().currentMessage(),w.statusBar().currentMessage()
        camera=w.camera.snapshot()
        w.play_action.trigger()
        a.wait(lambda:not w.process or (w.run_dir/"mission-state.json").exists(),120)
        assert w.process and load(w.run_dir/"snapshot.gped")==saved,w.statusBar().currentMessage()
        w.registry["mission.stop"].trigger()
        a.wait(lambda:not w.process,25)
        assert w.p==saved and w.camera.snapshot()==camera
        report[name]=dict(pins=pins,mode=MODES[mode],drives=approved["drives"],segments=approved["samples"],
                          profiles=approved["levels"],play=True)
        a.dump("roads",report)
        print("History, recovery, F7, F5 and return passed",name)
        w.close()
        a.pump()

def connected():
    import hashlib
    from districts import add_dome, connect
    from custom_maps import CITY
    p=new_map(width=9,depth=9)
    add_dome(p,CITY,"North",9,6,0,196608,wall=0)
    connect(p,CITY,0,1,0,12288)
    p["script"]="Startup\n  OpenAll\n"
    p["title"]="Crossing study"
    p["objects"]["player"].update(x=4116480,y=6000,z=3830000,yaw=0)
    w,ui,s=old["open_city"](p)
    r=s.routes
    w.map.zoom=.00037
    w.map.cx,w.map.cz=4128768,4140000
    w.map.pending_fit=False
    v=w.perspective
    v.timer.stop()
    v.clock_at=lambda now:11200
    x,_,z,_=frame(p,"0/27")
    report=dict(context=old["audit"]["context"](w),views=[])
    for i,(mode,start,end,eye,look) in enumerate((
            (2,47,51,(4116480,6000,3830000),(4116480,6000,4160000)),
            (1,40,22,(4128768,45500,3980000),(4128768,12000,4554752)))):
        old["pose"](w,(eye[0]-x,eye[1],eye[2]-z),(look[0]-x,look[1],look[2]-z))
        w.redraw()
        a.pump(5)
        a.click(s.multi)
        r.mode.setCurrentIndex(mode)
        a.click(w.map,point(w,"0/"+str(start)))
        if i:a.click(r.gate)
        else:a.click(w.map,point(w,"0/"+str(end)))
        ready(r)
        assert r.pins==["0/"+str(start),"0/"+str(end)] and r.current["variant"]==3*i
        a.wait(lambda:r.job is None)
        a.screenshot(w,"network-"+str(i))
        def view():
            a.pump(5)
            img=v.grabFramebuffer()
            assert not img.isNull()
            return hashlib.sha256(bytes(img.constBits())).hexdigest()
        before=view()
        a.click(s.accept)
        assert len(w.history)==i+1
        after=view()
        report["views"].append(dict(eye=eye,look=look,ghost=before,placed=after))
    assert len(w.p["cells"])==9
    assert w.p["districts"]==p["districts"] and w.p["script"]==p["script"]
    path=a.home/"crossing-study.gped"
    save(path,w.p)
    assert load(path)==w.p
    w.saved=deepcopy(w.p)
    w.commands["Check"].trigger()
    assert "Check passed" in w.statusBar().currentMessage(),w.statusBar().currentMessage()
    w.play_action.trigger()
    a.wait(lambda:not w.process or (w.run_dir/"mission-state.json").exists(),120)
    assert w.process and load(w.run_dir/"snapshot.gped")==w.p
    w.registry["mission.stop"].trigger()
    a.wait(lambda:not w.process,25)
    a.dump("roads-connected",report)
    print("Two-dome connected network saved and played",report["views"])
    w.close()
    a.pump()


if sys.argv[1]=="roads":
    workflow()
    connected()


def warehouse_city():
    from road_routes import street
    p=new_map(width=6,depth=6)
    write(p,"0/27",fresh("P-M8/33"),1)
    write(p,"0/28",fresh("P-M8/33"),3)
    for n in (16,22):
        write(p,f"0/{n}",street((0,2),3))
    return p


def proof():
    import road_routes as rr
    from districts import add_dome,connect
    from custom_maps import CITY
    tests=dict(passed={},blocked={})
    p=new_map(width=8,depth=8)
    def trial(name,mode,nums,count,variants=1,source=p):
        before=deepcopy(source)
        results=[]
        for v in range(variants):
            r=prove(source,["0/"+str(i) for i in nums],mode,v,Event())
            assert r["drives"]==count and source==before
            results.append(dict(variant=v,levels=r["levels"],samples=r["samples"],drives=count))
        tests["passed"][name]=dict(pins=nums,results=results)
        print(name,nums,count,variants)
        return r
    def reject(name,nums,mode="Street",source=p,variant=0):
        before=deepcopy(source)
        try:
            prove(source,["0/"+str(i) for i in nums],mode,variant,Event())
        except (ValueError,RuntimeError) as e:
            tests["blocked"][name]=str(e)
            print("Blocked",name,e)
        else:
            raise AssertionError(name)
        assert before==source
    for i,nums in enumerate(([25,29],[11,43],[29,25],[43,11])):
        trial("straight-"+str(i),"Street",nums,2,2)
        trial("crossing-"+str(i),"Raised crossing",nums,12,3)
        trial("upper-"+str(i),"Upper deck",nums,6,2)
    for turn in range(4):
        warehouse=deepcopy(p)
        write(warehouse,"0/27",fresh("P-M8/33"),turn)
        step=8 if turn%2 else 1
        for direction in (-1,1):
            pins=["0/27",f"0/{27+direction*step*2}"]
            results=[]
            before=deepcopy(warehouse)
            for variant in range(2):
                try:
                    placement=prove(warehouse,pins,"Street",variant,Event())
                except ValueError:
                    continue
                assert len(placement["poses"])==2 and placement["drives"]==2
                assert "0/27" not in placement["poses"]
                results.append(dict(variant=variant,drives=2,samples=placement["samples"]))
            assert results and before==warehouse,(pins,turn)
            tests["passed"][f"warehouse-{turn}-{direction}"]=dict(pins=pins,results=results)
    city=warehouse_city()
    for pins in ([27,21,15],[21,15]):
        outcome=prove(city,["0/"+str(n) for n in pins],"Street",1,Event())
        assert outcome["drives"]==2 and outcome["samples"]==138
        assert set(outcome["poses"])=={"0/21","0/15"}
        assert all(pose[1]==2 for pose in outcome["poses"].values())
        tests["passed"]["parallel-"+str(pins[0])]=dict(pins=pins,results=[dict(variant=1,drives=2,samples=138)])
    print("Warehouse orientations, parallel road and both pin sequences passed")
    for reason,cell in (("warehouse height",1),("warehouse facing",0),("warehouse occupied",2)):
        bad=deepcopy(city)
        if cell==1:bad["cells"]["0/27"][2]=1
        elif cell==0:bad["cells"]["0/27"][1]=0
        else:write(bad,"0/21",fresh("P-M8/33"))
        for variant in range(2):
            reject(reason+" "+str(variant),[27,15],source=bad,variant=variant)
    trial("long crossing","Raised crossing",[37,43],12,3,new_map(width=9,depth=9))
    reject("edge collision",[24,30],"Raised crossing")
    trial("motorway","Motorway",[25,29],6,6)
    trial("bend","Street",[25,27,43],2,2)
    trial("elbow","Street",[25,43],2,4)
    trial("T","Street",[25,29,27,43],6,2)
    trial("cross","Street",[25,29,27,43,11],12,2)
    trial("workshop","Motorway",[27,30],6,3,old["fixture"]())
    trial("upper join north","Upper deck",[27,11],6,1,old["fixture"]())
    trial("upper join south","Upper deck",[27,51],6,1,old["fixture"]())
    q=deepcopy(p)
    for k,(_,turn,y,token) in prove(p,["0/25","0/26"],"Street",0,Event())["poses"].items():
        write(q,k,json.loads(token),turn,y)
    trial("continue","Street",[26,29],2,1,q)
    reject("overlap",[25,29],source=q)
    reject("all occupied",[25,26],source=q)
    for flag in ("hidden","locked"):
        odd=deepcopy(q)
        next(iter(recipe(odd,"0/26")["patches"].values()))[flag]=True
        reject(flag,[26,29],source=odd)
    q["cells"]["0/26"][2]=1
    reject("wrong height",[26,29],source=q)
    q=deepcopy(p)
    write(q,"0/27",fresh("W-M1/36"),3)
    reject("wrong lanes",[27,29],source=q)
    reject("side conflict",[18,20],source=q)
    reject("motorway bend",[25,27,43],"Motorway")
    reject("unsupported deck bend",[25,27,43],"Upper deck")
    reject("short grade",[25,27],"Raised crossing")
    reject("even grade",[25,28],"Raised crossing")
    reject("loop",[25,27,43,41,25])
    reject("diagonal chain",[25,43,45])
    reject("outside",[25,65])
    gate=load(a.maps/"blackout-run.gped")
    reject("off grid",[26,14],"Motorway",gate)
    for lamp in gate["lamps"].values():
        lamp["z"]-=lamp["z"]%128
    write(gate,"0/26",fresh("W-M1/36"),3)
    reject("portal",[26,2],"Motorway",gate)
    trial("approach","Motorway",[26,14],6,3,gate)
    with patch.object(rr,"CHECKER",a.home/"missing"):
        reject("missing checker",[25,29])
    with patch.object(rr,"geometry",return_value=()):
        reject("no surface",[25,29])
    with patch.object(rr,"geometry",side_effect=lambda *args:iter([("obstruction",__import__("numpy").array(
            [[[3500000,2000,3900000],[4400000,2000,3900000],[4000000,2000,4300000]]]))])):
        reject("overhang",[25,29])
    # A lower-only obstruction must leave an independent upper route usable.
    real=rr.geometry
    def blocked_lower(*args):
        import numpy as np
        yield from real(*args)
        yield "low gantry",np.array([[[3900000,2000,3980000],[4100000,2000,3980000],[4000000,2000,4190000]]])
    with patch.object(rr,"geometry",side_effect=blocked_lower):
        reject("lower arm obstruction",[25,29],"Raised crossing")
        trial("upper over gantry","Upper deck",[25,29],6)
    helper=rr.CHECKER.with_name("gped-routes32")
    if helper.exists():
        from players import architecture
        with patch.object(rr,"CHECKER",helper):
            if architecture() == "i686":
                trial("i686 crossing","Raised crossing",[25,29],12)
                trial("i686 junction","Street",[25,29,27,43,11],12)
            else:
                reject("mixed target crossing",[25,29],"Raised crossing")
                reject("mixed target junction",[25,29,27,43,11])
                assert "native " + architecture() in tests["blocked"]["mixed target junction"]
    w,ui,s=old["open_city"](p)
    r=s.routes
    for flaw in ("lock","ghost","revision","stop"):
        s.multi.click()
        r.pin("0/25")
        r.pin("0/28" if flaw=="stop" else "0/29")
        print("Test",flaw)
        if flaw=="stop":
            a.wait(lambda:r.job is not None)
            s.exit()
            a.pump(8)
        else:
            ready(r)
            assert not w.commands["Inspect surface"].isEnabled()
            if flaw=="lock":w.locked["Terrain"]=True
            if flaw=="ghost":ui.ghosts.clear()
            if flaw=="revision":w.p["title"]+=" "
            r.commit()
        assert not w.history and not r.active and not ui.ghosts,flaw
        w.locked["Terrain"]=False
        w.p["title"]=p["title"]
        tests["blocked"][flaw]="no history"
    w.close()
    a.dump("roads-proof",tests)


def speed():
    import resource
    from road_routes import mesh
    p=new_map(width=8,depth=8)
    w,ui,s=old["open_city"](p)
    r=s.routes
    w.perspective.clock_at=lambda now:11200
    out=dict(context=old["audit"]["context"](w),feedback={},memory=[])
    def space():
        return [int(Path("/proc/self/statm").read_text().split()[1])*os.sysconf("SC_PAGE_SIZE"),
                len(r.cache),mesh.cache_info().currsize,
                sum(f.stat().st_size for f in a.home.rglob("*") if not f.is_symlink() and f.is_file())]
    out["memory"].append(space())
    swaps=[]
    w.perspective.frameSwapped.connect(lambda:swaps.append(a.clock()))
    def once(name,fn,preview=False):
        a.pump()
        start=a.clock()
        fn()
        dispatch=a.elapsed(start)
        a.wait(lambda:a.paints.get(w.map,0)>=start,8)
        feedback=round((a.paints[w.map]-start)*1000,3)
        if preview:ready(r)
        seen=a.elapsed(start)
        a.wait(lambda:swaps and swaps[-1]>=start,10)
        swap=next(round((t-start)*1000,3) for t in swaps if t>=start)
        if preview:a.wait(lambda:r.job is None,60)
        complete=a.elapsed(start)
        row=[dispatch,feedback,swap,seen if preview else None,complete,
             r.current["native"] if preview and name.startswith("first") else None]
        out["feedback"].setdefault(name,[]).append(row)
    for i in range(8):
        r.cache.clear()
        s.multi.click()
        r.pin("0/17")
        once("first",lambda:r.pin("0/21"),True)
        once("alternative",lambda:r.keyboard("]"),True)
        once("rotate",lambda:r.rotate(1),True)
        once("rotateBack",lambda:r.rotate(-1),True)
        once("cancel",s.exit)
        s.multi.click()
        r.pin("0/17")
        once("cached",lambda:r.pin("0/21"),True)
        once("place",s.commit)
        once("undo",lambda:w.undo(False))
        once("redo",lambda:w.undo(True))
        w.undo(False)
        assert w.p==p and not w.history
        out["memory"].append(space())
        print("Cycle",i,out["feedback"]["first"][-1])
        a.dump("roads-speed",out)
    out["peakKiB"]=resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    w.close()
    a.dump("roads-speed",out)



def recording_city():
    from road_routes import street
    p=warehouse_city()
    write(p,"0/7",fresh("W-M1/36"))
    p["cells"]["0/15"]=[0,2,0]
    write(p,"0/10",street((2,3),3))
    write(p,"0/9",street((1,3),3))
    return p


def fit_proof():
    from street_fit import fit,editable,snap
    from road_routes import street
    p=recording_city()
    before=deepcopy(p)
    def check(city,nums,count):
        pins=snap(city,["0/"+str(n) for n in nums])
        r=fit(city,pins,Event())
        assert r["drives"]==count,(nums,r["drives"])
        print("Fit",nums,pins,r["updated"],count,r["samples"])
        return r
    r=check(p,[27,9],6)
    assert set(r["updated"])=={"0/9","0/15"} and r["joined"]==("0/9",)
    for nums in ([9,27],[27,15],[21,15],[9,21]):
        assert r["poses"]==check(p,nums,6)["poses"]
    assert set(check(p,[31,19,18],2)["poses"])=={"0/26","0/20","0/19"}
    assert p==before
    city=new_map(width=8,depth=8)
    for n in range(25,30):
        write(city,"0/"+str(n),street((1,3),3))
    assert check(city,[27,11],6)["updated"]==("0/27",)
    assert check(city,[11,43],12)["updated"]==("0/27",)
    old["assert_refused"](lambda:check(city,[25,29],2))
    old["assert_refused"](lambda:check(p,[31,7],2))
    for kind in ("hidden","locked","height","link","custom","detail","raised"):
        other=deepcopy(city)
        block=other["blocks"]["0/27"]
        patch=next(iter(block["recipe"]["patches"].values()))
        if kind in ("hidden","locked"):patch[kind]=True
        if kind=="height":patch[kind]=1
        if kind=="link":block["link"]={"name":"protected"}
        if kind=="custom":block["recipe"]=fresh("W-M1/36")
        if kind=="detail":other.setdefault("details",{})["0/27"]={}
        if kind=="raised":other["cells"]["0/27"][2]=1
        before=deepcopy(other)
        assert editable(other,"0/27") is None,kind
        old["assert_refused"](lambda:fit(other,["0/11","0/43"],Event()))
        assert before==other
    print("Street fitting and protected cells passed")


def recording_checks():
    from PySide6.QtCore import QEvent
    from street_fit import editable
    p=recording_city()
    save(a.home/"recorded-before.gped",p)
    w,ui,s=old["open_city"](p)
    r=s.routes
    v=w.map
    def reset():
        w.commands["Road"].trigger()
        a.pump(6)
        d=w.p["districts"][0]
        v.zoom=min(v.width(),v.height())/(131072*6.6)
        v.cx,v.cz=d["x"]+3*131072,d["z"]+3*131072
        v.pending_fit=False
        v.setFocus()
        w.redraw()
        a.pump(5)
        assert r.active and not r.pins
    def pt(n):
        return point(w,"0/"+str(n))
    def status():
        return s.status.text(),w.statusBar().currentMessage(),r.pins,r.automatic,r.failures,v.size()
    def held(i,*path):
        a.mouse(v,QEvent.MouseButtonPress,pt(i),a.L,a.L)
        for j in path:
            a.mouse(v,QEvent.MouseMove,pt(j),held=a.L)
        assert ui.gesture and ui.gesture.timer and not ui.ghosts,status()
        a.wait(lambda:ui.gesture and (ui.gesture.checked or ui.gesture.error),20)
        assert w.p==p and not w.history
        return ui.gesture
    def release(j):
        a.mouse(v,QEvent.MouseButtonRelease,pt(j),a.L)
        a.wait(lambda:len(w.history) or not r.automatic,20)
        assert len(w.history)==1,status()
    reset()
    index=ui.index
    ui.index=None
    a.mouse(v,QEvent.MouseButtonPress,pt(27),a.L,a.L)
    a.mouse(v,QEvent.MouseMove,pt(15),held=a.L)
    a.mouse(v,QEvent.MouseButtonRelease,pt(15),a.L)
    assert r.waiting and r.automatic and not w.history,status()
    ui.index=index
    r.libraries_ready()
    a.wait(lambda:len(w.history) or not r.automatic,20)
    assert len(w.history)==1 and editable(w.p,"0/9")=={1,2,3} and "0/21" in w.p["cells"],status()
    w.undo(False)
    assert w.p==p
    print("Early release while reading libraries passed")
    reset()
    g=held(31,19,18)
    assert g.checked and g.snapped and g.pins==["0/26","0/20","0/19"],status()
    a.screenshot(w,"wall-bend")
    release(18)
    assert set(w.p["cells"])-set(p["cells"])==set(g.checked["poses"])
    w.undo(False)
    assert w.p==p
    reset()
    g=held(9,6)
    assert g.error and not g.checked and not ui.ghosts,status()
    a.mouse(v,QEvent.MouseButtonRelease,pt(6),a.L)
    assert w.p==p and not w.history and not r.automatic
    a.click(v,pt(27))
    assert r.pins==["0/27"] and w.p==p and not w.history,status()
    g=held(21,15,9)
    assert g.checked and g.pins==["0/27","0/9"] and g.checked["drives"]==6,status()
    assert g.summary().startswith("2 new · 1 joined")
    a.screenshot(w,"checked-join")
    release(9)
    assert w.p["cells"]["0/15"]==[0,2,0]
    assert w.p["blocks"]["0/9"]["id"]==p["blocks"]["0/9"]["id"]
    assert editable(w.p,"0/9")=={1,2,3}
    for k,b in p["blocks"].items():
        if k!="0/9":
            assert w.p["blocks"][k]==b
    assert load(w.recovery.folder/"unsaved.gped")==w.p
    save(a.home/"recorded-after.gped",w.p)
    result=load(a.home/"recorded-after.gped")
    assert result==w.p
    a.screenshot(w,"placed-join")
    w.commands["Check"].trigger()
    assert "Check passed" in w.statusBar().currentMessage(),status()
    w.play_action.trigger()
    a.wait(lambda:not w.process or (w.run_dir/"mission-state.json").exists(),120)
    assert w.process and load(w.run_dir/"snapshot.gped")==result,status()
    w.registry["mission.stop"].trigger()
    a.wait(lambda:not w.process,25)
    assert w.p==result
    w.undo(False)
    assert w.p==p
    w.undo(True)
    assert w.p==result
    w.undo(False)
    assert w.p==p and not w.history
    print("Recorded bend, refusal, click-anchor drag, T, undo/redo, recovery, reopen, Check and Play passed")
    w.close()


if sys.argv[1]=="roads-proof":
    proof()
    fit_proof()
if sys.argv[1]=="roads-speed":speed()


def drag_checks():
    from PySide6.QtCore import QEvent
    p=warehouse_city()
    w,ui,s=old["open_city"](p)
    r=s.routes
    w.plan_tools.menu().aboutToShow.emit()
    w.plan_tools.menu().actions()[0].trigger()
    a.pump(8)
    assert r.active and r.mode.currentText()=="Street"
    v=w.map
    v.zoom=min(v.width(),v.height())/(131072*5)
    v.cx,_,v.cz,_=frame(w.p,"0/21")
    v.pending_fit=False
    w.redraw()
    v.setFocus()
    a.pump(4)
    def pt(n):
        return point(w,f"0/{n}")
    def begin(i,j):
        a.mouse(v,QEvent.MouseButtonPress,pt(i),a.L,a.L)
        a.mouse(v,QEvent.MouseMove,pt(j),held=a.L)
        a.pump(2)
    def release(j):
        a.mouse(v,QEvent.MouseButtonRelease,pt(j),a.L)
        a.pump(2)
    def status():
        return (s.status.text(),w.statusBar().currentMessage(),r.pins,r.automatic,r.failures,v.size(),v.zoom)
    print("Start",status(),pt(27),pt(15))
    begin(13,14)
    a.mouse(v,QEvent.MouseMove,pt(20),held=a.L)
    assert ui.gesture.cells==["0/13","0/14","0/20"]
    a.mouse(v,QEvent.MouseMove,pt(14),held=a.L)
    assert ui.gesture.cells==["0/13","0/14"]
    a.mouse(v,QEvent.MouseButtonRelease,(-1,40),a.L)
    assert w.p==p and not ui.gesture and not w.history
    begin(27,15)
    w.perspective.setFocus()
    a.pump(3)
    release(15)
    assert w.p==p and not ui.gesture and not w.history
    v.setFocus()
    a.pump(3)
    begin(27,15)
    a.wait(lambda:ui.gesture and (ui.gesture.checked or ui.gesture.error),20)
    assert ui.gesture and set(ui.ghosts)=={"0/21","0/15"} and w.p==p,status()
    a.key(v,Qt.Key_Escape)
    release(15)
    assert w.p==p and not ui.ghosts and not ui.gesture and not w.history
    begin(27,15)
    release(15)
    print("Released",status())
    a.wait(lambda:len(w.history) or not r.automatic,20)
    print("Result",status())
    assert len(w.history)==1 and w.p["blocks"]["0/27"]==p["blocks"]["0/27"],status()
    assert all(w.p["cells"][k][1]==2 for k in ("0/21","0/15"))
    assert load(w.recovery.folder/"unsaved.gped")==w.p
    a.screenshot(w,"drag-road")
    saved=deepcopy(w.p)
    save(a.home/"drag-reopen.gped",saved)
    assert load(a.home/"drag-reopen.gped")==saved
    w.commands["Check"].trigger()
    assert "Check passed" in w.statusBar().currentMessage(),status()
    w.play_action.trigger()
    a.wait(lambda:not w.process or (w.run_dir/"mission-state.json").exists(),120)
    assert w.process and load(w.run_dir/"snapshot.gped")==saved,status()
    w.registry["mission.stop"].trigger()
    a.wait(lambda:not w.process,25)
    assert w.p==saved
    print("Dragged join saved, opened, checked and played")
    w.undo(False)
    assert w.p==p
    w.undo(True)
    assert len(w.history)==1
    w.undo(False)
    w.commands["Block"].trigger()
    ui.pick("0/27")
    a.pump(4)
    assert len(ui.handles)==5,status()
    w.activateWindow()
    v.setFocus()
    a.pump(10)
    north=ui.handles[0][:2]
    a.mouse(v,QEvent.MouseButtonPress,north,a.L,a.L)
    a.mouse(v,QEvent.MouseMove,pt(15),held=a.L)
    a.pump(2)
    assert ui.gesture and ui.gesture.kind=="road" and ui.gesture.side==0,status()
    release(15)
    a.wait(lambda:len(w.history) or not r.automatic,20)
    assert w.p["cells"]==saved["cells"],status()
    w.undo(False)
    w.commands["Block"].trigger()
    ui.pick("0/27")
    a.pump(4)
    before=w.p["blocks"]["0/27"]
    begin(27,26)
    print("Move",status())
    release(26)
    print("Moved",status())
    assert "0/27" not in w.p["cells"] and w.p["blocks"]["0/26"]==before,status()
    w.undo(False)
    ui.pick("0/27")
    ui.brush()
    a.pump(4)
    begin(18,20)
    assert ui.gesture and len(ui.ghosts)==3,status()
    a.key(v,Qt.Key_R)
    from PySide6.QtWidgets import QMessageBox
    with patch.object(QMessageBox,"question",return_value=QMessageBox.Yes):
        release(20)
    assert len(w.history)==1 and all(w.p["cells"]["0/"+str(i)][1]==2 for i in (18,19,20)),status()
    a.screenshot(w,"drag-blocks")
    w.undo(False)
    ui.pick("0/27")
    ui.brush()
    begin(24,27)
    release(27)
    assert not w.history and w.p==p,status()
    ui.dismiss()
    w.commands["Road"].trigger()
    begin(27,15)
    a.mouse(v,QEvent.MouseButtonRelease,pt(15),a.L)
    assert r.automatic,status()
    a.key(v,Qt.Key_Escape)
    a.pump(30)
    assert not w.history and not ui.ghosts,status()
    w.commands["Within one block (8 × 8)"].trigger()
    assert ui.tabs.currentIndex()==2 and ui.mode=="Road"
    w.commands["Block"].trigger()
    ui.pick("0/27")
    ui.setFloating(False)
    w.resize(1600,960)
    a.pump(6)
    a.screenshot(w,"library-start")
    # Only on the runner's private X server. Exercise real cross-widget Qt capture.
    from PySide6.QtCore import QPoint
    import ctypes as C
    assert os.environ["HOME"]==str(a.home) and a.home.name.startswith("tools.")
    assert os.environ["XAUTHORITY"].startswith("/tmp/xvfb-run.") or "xvfb-run." in os.environ["XAUTHORITY"]
    x=C.CDLL("libX11.so.6")
    xt=C.CDLL("libXtst.so.6")
    x.XOpenDisplay.restype=C.c_void_p
    d=C.c_void_p(x.XOpenDisplay(None))
    assert d
    def pointer(src,xy,dest):
        begin=src.mapToGlobal(xy)
        end=v.mapToGlobal(QPoint(*map(round,pt(dest))))
        scale=v.devicePixelRatioF()
        def motion(px,py,delay):
            xt.XTestFakeMotionEvent(d,0,round(px*scale),round(py*scale),delay)
        print("Pointer",begin,end,scale,flush=True)
        motion(begin.x(),begin.y(),0)
        xt.XTestFakeButtonEvent(d,1,1,60)
        motion(begin.x()+18,begin.y(),250)
        motion(end.x()+6,end.y(),400)
        motion(end.x(),end.y(),130)
        xt.XTestFakeButtonEvent(d,1,0,200)
        x.XFlush(d)
        t=time.monotonic()
        a.wait(lambda:time.monotonic()-t>1.6,10)
        print("Drop",status(),ui.tree.currentItem(),ui.pending,len(w.history))
    w.docks["Properties"].hide()
    ui.display.setCurrentIndex(0)
    ui.widget().ensureWidgetVisible(ui.grid,2,2)
    ui.grid.scrollToTop()
    a.pump(10)
    ui.widget().ensureWidgetVisible(ui.grid,2,2)
    a.pump(4)
    target=ui.grid.item(1)
    source=target.data(Qt.UserRole)[0]
    row=ui.grid.visualItemRect(target)
    pointer(ui.grid.viewport(),row.center(),18)
    assert len(w.history)==1 and recipe(w.p,"0/18")["source"]==source,status()
    w.undo(False)
    ui.tree.setCurrentItem(ui.tree.topLevelItem(1))
    a.pump(4)
    ui.widget().ensureWidgetVisible(ui.drag_grip,2,2)
    a.pump(3)
    pointer(ui.drag_grip,ui.drag_grip.rect().center(),19)
    assert len(w.history)==1 and recipe(w.p,"0/19")["source"]==source,status()
    w.undo(False)
    x.XCloseDisplay(d)
    w.plan_tools.menu().aboutToShow.emit()
    next(act for act in w.plan_tools.menu().actions() if act.text()==source).trigger()
    assert ui.pending and ui.direct_brush
    a.click(v,pt(18))
    assert len(w.history)==1 and recipe(w.p,"0/18")["source"]==source
    w.undo(False)
    assert w.p==p
    print("Both Library drops and undo passed")
    print("Drag checks passed")
    w.close()


if sys.argv[1]=="roads-drag":
    recording_checks()
    drag_checks()
