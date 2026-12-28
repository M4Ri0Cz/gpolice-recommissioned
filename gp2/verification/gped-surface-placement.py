"""Private Qt M7.2 tests. Run via gped-tools-private.sh surface-place[-wayland]."""
from copy import deepcopy
from dataclasses import replace
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import runpy
import shutil
import struct
import sys
import tempfile
from unittest.mock import patch

import numpy as np
from PySide6.QtCore import QEvent, QPointF, QTimer, Qt
from PySide6.QtWidgets import QMessageBox

audit = runpy.run_path(str(Path(__file__).with_name("gped-inspect.py")))
a, pose, profile = (audit[k] for k in ("a", "pose", "profile"))
from build import compile_project
from perspective import UNIT, block_centre, block_contents, placed_part
from placement import xyz
from project import save, load
from terrain import view_cell, display_cell


def space():
    assert shutil.disk_usage(a.home).free > 27_000_000_000


def arm(w, tool, offset=0, snap=0, asset="gp1/story/1/7936"):
    w.snap = snap
    r, v = w.rapid, w.perspective
    if tool == "Scenery":
        r.pick(tool, asset)
    elif tool == "Actor":
        r.pick(tool, "gp2/story/1/obj27")
    else:
        w.set_tool(tool)
    r.target.setCurrentText("Visible surface")
    r.offset.setText(str(offset))
    r.offset_changed(str(offset))
    assert r.target.accessibleName() and r.offset.accessibleName()
    v.setFocus()
    a.pump(8)
    assert v.placement.active and v.placement.presented, (tool, r.info.text())


def point(w, at=None, valid=True):
    v = w.perspective
    pos = at or (v.width()/2,v.height()/2)
    a.mouse(v,QEvent.MouseMove,pos)
    a.pump(8)
    s = v.placement
    if valid:
        assert s.ready and s.ready is s.ticket and s.current(s.ready.frame), (pos,s.serial,s.reason,w.rapid.info.text())
    else:
        assert not s.ticket and not w.rapid.preview, (pos, w.rapid.info.text())
    return pos


def independent(w, token, j, eye, look):
    # Source stamps in native units. No inverse projection, GL depth, lit_block,
    # placement snap or placement height function contributes to this ray.
    f, h = token.frame, token.support.hit
    tile, turn, level, detail = view_cell(w,j)
    k,tile,detail = display_cell(w.k,tile,detail)
    counts, labels, pts = {}, [], []
    for idx,(rid,position) in enumerate(block_contents(k,tile,detail)[0]):
        for mat,buf in placed_part(k,rid,position,()).items():
            first = counts.get(mat,0)
            faces = buf[:,:3].reshape(-1,3,3).astype(float)*UNIT
            labels.extend((mat,first+n,idx,rid,n) for n in range(len(faces)))
            counts[mat] = first+len(faces)
            pts.extend(faces)
    cx,cz = block_centre(w.region(),j)
    rx,rz = block_centre(w.region(),27)
    pts = np.asarray(pts)
    for _ in range(turn):
        pts = np.stack((pts[:,:,2],pts[:,:,1],-pts[:,:,0]),axis=2)
    pts += [cx-rx,level*2048,cz-rz]
    forward = np.subtract(look,eye).astype(float)
    forward /= np.linalg.norm(forward)
    yaw = math.atan2(forward[0],forward[2])
    right = np.array([math.cos(yaw),0,-math.sin(yaw)])
    up = np.cross(forward,right)
    l,b,width,height = f.viewport
    x,y = h.pixel
    cot = (4/3)/math.tan(math.radians(int(w.graphics["Camera.FOVDegrees"]))/2)
    bounds = w.perspective.view_bounds
    ray = forward+(right*((2*(x+.5-l)/width-1)*bounds[2]/bounds[3])+up*(2*(y+.5-b)/height-1))/cot
    dist, idx = audit["intersect"](pts,eye,ray)[0]
    mat, tri, stamp, rid, local = labels[idx]
    assert (h.batch.owner,h.batch.material,h.triangle) == (f"{w.region_id}/{j}",mat,tri)
    expected = eye+ray*dist+[rx,0,rz]
    error = float(np.linalg.norm(expected-h.xyz))
    assert error < 96
    # Readback can move a sub-unit integer decision. Independently project a
    # vertical ray at the integer X/Z derived from the measured cursor.
    step = w.snap or 1
    X,Z = [round(h.xyz[i]/step)*step for i in (0,2)]
    vertical = audit["intersect"](pts[idx:idx+1],[X-rx,250000,Z-rz],np.array([0.,-1.,0.]))
    Y = 250000-vertical[0][0]
    final = (X,math.floor(Y+.5)+token.support.offset,Z)
    assert abs(Y-token.support.base[1]) < .001 and final == token.support.point
    return dict(eye=eye,look=look,expected=expected.tolist(),error=error,owner=h.batch.owner,
                source=rid,stamp=stamp,local=local,material=mat,triangle=tri,draw=h.draw,
                frame=f.serial,tick=f.tick,scale=f.scale,viewport=f.viewport,size=f.size,
                matrix=f.matrix.tolist(),pixel=h.pixel,depth=h.depth,hit=h.xyz,step=w.snap,
                supportPixel=token.support.pixel,meshY=Y,offset=token.support.offset,
                expectedOrigin=final,preview=token.support.point)


def export_check(w, obj, tool):
    with tempfile.TemporaryDirectory(dir=a.home) as tmp:
        space()
        mission = compile_project(w.p,Path(tmp)/"build")
        if tool == "Scenery":
            raw = (mission/"city-lights.bin").read_bytes()
            assert raw[:8] == b"WOJCLT2\0"
            count, = struct.unpack_from("<I",raw,12)
            poses = [struct.unpack_from("<3i",raw,16+i*41) for i in range(count)]
            assert xyz(obj) in poses
            return dict(file="city-lights.bin",origin=xyz(obj),spans=poses.count(xyz(obj)))
        if tool == "Lamp":
            from build import linked_assets
            from world_assets import placements, read_regions
            grid = linked_assets(w.p).changed[w.k.grid_id][0]
            lights = []
            list(placements(grid,region=read_regions(grid)[0],lamps=lights))
            assert any(tuple(row[2][:3]) == xyz(obj) for row in lights), lights[-1:]
            return dict(file="packed grid",origin=xyz(obj))
        raw = (mission/f"{w.k.script_id}.bin").read_bytes()
        record = struct.pack("<3i",*xyz(obj))
        if tool == "Actor":
            record += struct.pack("<H",obj["yaw"])
        assert record in raw
        return dict(file=f"{w.k.script_id}.bin",offset=raw.index(record),origin=xyz(obj))


def apply_actor(button, fn=None):
    def choose():
        d = a.app.activeModalWidget()
        assert isinstance(d, QMessageBox) and "Appear actor" in d.informativeText()
        if fn:
            fn()
        d.button(button).click()
    QTimer.singleShot(70,choose)


def exercise(w,out,name,tool,eye,look,offset=0,snap=0,j=27,asset="gp1/story/1/7936",heading=False):
    arm(w,tool,offset,snap,asset)
    v,r = w.perspective,w.rapid
    pose(w,eye,look)
    before, old = deepcopy(w.p),w.selection
    pos = point(w)
    if heading:
        a.mouse(v,QEvent.MouseButtonPress,pos,a.L,a.L,Qt.ShiftModifier)
        end = pos[0]+36,pos[1]+2
        a.mouse(v,QEvent.MouseMove,end,held=a.L,mod=Qt.ShiftModifier)
        a.pump(6)
    t = v.placement.ready
    row = independent(w,t,j,eye,look)
    key, obj = next(iter(t.plan.rows.items()))
    assert xyz(obj) == t.support.point
    if tool=="Scenery":
        assert obj["asset"] == asset
    if tool=="Actor":
        apply_actor(QMessageBox.Apply)
    if heading:
        a.mouse(v,QEvent.MouseButtonRelease,end,a.L,mod=Qt.ShiftModifier)
    elif tool=="Waypoint":
        a.key(v,Qt.Key_Return)
    else:
        a.click(v,pos)
    a.pump(8)
    assert len(w.history)==1 and w.selected==key, (name,w.statusBar().currentMessage(),r.info.text())
    after = deepcopy(w.p)
    assert w.scene[key].items() >= obj.items(),(w.scene[key],obj)
    assert load(w.recovery.folder/"unsaved.gped")==after
    if tool=="Actor":
        assert "  Appear "+key in after["script"] and obj["yaw"] != 0
    a.mouse(v,QEvent.MouseButtonDblClick,pos,a.L,a.L)
    a.mouse(v,QEvent.MouseButtonRelease,pos,a.L)
    assert w.p==after and len(w.history)==1
    w.history_action(False)
    assert w.p==before and w.selection==old and not w.history
    w.history_action(True)
    assert w.p==after and w.selection==(key,) and load(w.recovery.folder/"unsaved.gped")==after
    path = a.home/(name+".gped")
    save(path,w.p)
    assert load(path)==after
    row.update(tool=tool,item=obj,id=key,committed=xyz(w.scene[key]),map=audit["digest"](after),
               reopened=audit["digest"](load(path)),recovery=audit["digest"](load(w.recovery.folder/"unsaved.gped")),
               undo=audit["digest"](before),redo=audit["digest"](w.p))
    if sys.argv[1]=="surface-export":
        row["export"] = export_check(w,obj,tool)
    print(name,row["expectedOrigin"],row["error"],row.get("export",""))
    out["cases"][name]=row
    a.dump("placement-proof",out)
    w.history_action(False)
    a.pump(6)
    assert w.p==before and w.selection==old and not v.placement.ticket


def positive(w,out):
    profile(w,**{"Graphics.AntiAliasing":"off"})
    for case in [
        ("upper","Waypoint",(5900,85000,-9600),(5900,0,-9600)),
        ("upper-prop","Scenery",(5900,85000,-9600),(5900,0,-9600),12994),
        ("lower-prop","Scenery",(5900,16384,-9600),(5900,0,-9600),12994),
        ("ground-prop","Scenery",(-53000,18500,33500),(-53000,0,33500),12994),
        ("lower","Waypoint",(5900,16384,-9600),(5900,0,-9600),2048),
        ("roof","Scenery",(-27000,110000,34800),(-27000,0,34800),12994),
        ("ground","Waypoint",(-53000,18500,33500),(-53000,0,33500),-256),
        ("slope","Scenery",(-175793,110000,31835),(-175793,0,31835),12994,512,26),
        ("turned","Waypoint",(308593,68500,152281),(308593,0,152281),128,0,21),
        ("raised","Waypoint",(5900,135000,121472),(5900,0,121472),128,0,19),
        ("cue","Scenery",(-158372,95000,-38100),(-158372,0,-38100),28569,0,26,"gp2/story/1/5832"),
        ("oblique","Waypoint",(-22600,68300,-20000),(9710,32000,6020),1024),
        ("west","Waypoint",(-52000,13500,-10700),(12600,0,-10700),128),
        ("east","Waypoint",(54000,12600,-10600),(17600,0,-10600),128),
        ("lamp","Lamp",(5900,16384,-9600),(5900,0,-9600),4096,512),
        ("actor","Actor",(5900,85000,-9600),(5900,0,-9600),2048,0,27,"",True),
    ]:
        exercise(w,out,*case)
    profile(w,**{"Graphics.AntiAliasing":"smaa"})
    exercise(w,out,"smaa-lane","Waypoint",(6800,15000,-9450),(6800,0,-9450),2048)
    exercise(w,out,"smaa","Scenery",(-27000,100000,34800),(-27000,0,34800),12994)


def refusals(w,out):
    from PySide6.QtGui import QFocusEvent
    v,r = w.perspective,w.rapid
    s = v.placement
    profile(w,**{"Graphics.AntiAliasing":"off"})
    arm(w,"Waypoint")
    reasons = out["refused"] = {}
    def state():
        data = audit["snapshot"](w)
        data.pop("pending")
        return data
    original = state()
    def unchanged(name):
        assert state()==original, name
        assert not r.preview and not s.ticket, name
        reasons[name] = w.statusBar().currentMessage()
    pose(w)
    centre = point(w)
    old = s.ready
    a.mouse(v,QEvent.MouseMove,(centre[0]+4,centre[1]))
    assert not r.commit(old.plan,old.args)
    unchanged("rapid motion")
    for name,change in (
        ("stale tick",patch.object(v,"material_clock",0)),
        ("late depth",patch.object(s.target,"read",return_value=replace(old.support.hit,serial=0))),
        ("scale",patch.object(v,"devicePixelRatioF",return_value=1.75)),
        ("projection",patch.object(v,"matrix",np.eye(4))),
        ("pose",patch.object(v,"pitch",.8)),
        ("snap",patch.object(w,"snap",2048)),
        ("view order",patch.object(w,"pane_order",tuple(reversed(w.pane_order)))),
        ("region",patch.object(w,"region_id",4)),
        ("selection",patch.object(w,"selection",("absent",))),
        ("repeat",patch.object(r.settings,"repeat",False)),
        ("scope",patch.object(w,"scope","Cells")),
        ("Play",patch.object(w,"running",True)),
        ("Terrain locked",patch.dict(w.locked,Terrain=True)),
        ("Terrain hidden",patch.dict(w.visible,Terrain=False)),
        ("source",patch.dict(r.input,yaw=21,name="new")),
        ("recovery",patch.object(w.recovery,"write",side_effect=OSError("injected")))):
        point(w)
        t = s.ready
        with change:
            assert not r.commit(t.plan,t.args), name
        unchanged(name)
    for name,fn in (("zoom",lambda:a.wheel(v,centre)),("resize",lambda:w.resize(1100,702)),
                    ("focus",lambda:a.app.sendEvent(v,QFocusEvent(QEvent.FocusOut))),
                    ("swap",lambda:w.swap_panes("3d","front")),
                    ("device",lambda:a.app.sendEvent(v,QEvent(QEvent.DevicePixelRatioChange)))):
        pose(w)
        point(w)
        t = s.ready
        fn()
        a.pump(6)
        assert not r.commit(t.plan,t.args)
        unchanged(name)
    w.resize(1366,768)
    w.swap_panes("3d","front")
    a.pump(6)
    for name,eye,look in (
        ("underside",(5900,11000,-9600),(5900,36000,-9600)),
        ("wall",(-28000,30000,-10100),(8200,30000,-9700)),
        ("sky",(5000,40000,5000),(5000,60000,5000)),
        ("far",(5000,1100000,5000),(5000,0,5000)),
        ("near",(6700,32900,-9800),(6700,0,-9800))):
        pose(w,eye,look)
        point(w,valid=False)
        unchanged(name)
    pose(w)
    for bad in ("8388608","8388607","1.5","inf",""):
        r.offset.setText(bad)
        point(w,valid=False)
        unchanged("offset "+bad)
    r.offset.setText("0")
    arm(w,"Waypoint",0,8192)
    point(w,valid=False)
    unchanged("snap across edge")
    arm(w,"Waypoint")
    profile(w,**{"Display.AspectRatio":"4:3"})
    point(w,(0,0),False)
    unchanged("bar")
    profile(w,**{"Display.AspectRatio":"auto"})
    for aa in ("msaa2","msaa4"):
        profile(w,**{"Graphics.AntiAliasing":aa})
        point(w,valid=False)
        unchanged(aa)
    profile(w,**{"Graphics.AntiAliasing":"off"})
    pose(w)
    point(w)
    first = s.ready
    v.clock_at = lambda now: 11300
    v.update()
    a.pump(10)
    assert s.ready and s.ready.frame.tick==11300 and first is not s.ready
    assert not r.commit(first.plan,first.args)
    unchanged("retired frame")
    point(w)
    w.commands["Inspect surface"].trigger()
    a.pump(6)
    assert v.inspection.active and not s.ticket
    a.click(v,centre)
    a.key(v,Qt.Key_Return)
    a.key(v,Qt.Key_Escape)
    a.pump(8)
    unchanged("read only")
    pose(w)
    a.key(v,Qt.Key_Right,Qt.AltModifier)
    a.pump(6)
    assert s.ready and s.point.x()==v.width()/2+1
    a.key(v,Qt.Key_Escape)
    unchanged("Escape")
    arm(w,"Actor")
    pose(w)
    for name,btn,fn in (("Cancel",QMessageBox.Cancel,None),
                        ("changed review",QMessageBox.Apply,lambda:r.offset.setText("77"))):
        point(w)
        apply_actor(btn,fn)
        a.key(v,Qt.Key_Return)
        a.pump(8)
        unchanged(name)
    arm(w,"Waypoint")
    pose(w)
    # Normal ticking must not starve input, even if the visible texture changes.
    del v.clock_at
    v.clock_idle = True
    v.update()
    a.pump(8)
    pos = point(w)
    first = s.ready.frame
    for i in range(5):
        v.update()
        a.wait(lambda:s.ready is not None and s.ready.frame is not first,5)
        first = s.ready.frame
    a.click(v,pos)
    a.pump(8)
    assert len(w.history)==1 and w.p["objects"][w.selected]["y"]==32782
    w.history_action(False)
    v.clock_at = lambda now: 11200
    v.timer.stop()
    pose(w,(5900,85000,9600),(5900,0,9600))
    original = state()
    point(w)
    cover = s.ready.support.hit.batch.material
    upload = v.preview.upload
    for alpha in (0,160,255):
        def tex(mat,width,height,rgba,indices):
            if mat in (cover,5967):
                rgba = bytearray(rgba)
                rgba[3::4] = bytes([alpha])*(width*height)
                rgba = bytes(rgba)
            return upload(mat,width,height,rgba,indices)
        r.cancel()
        with patch.object(v.preview,"upload",tex):
            v.make_current()
            v.release_meshes()
            v.update()
            a.pump(6)
            point(w,valid=alpha!=160)
            if alpha==160:
                unchanged("partial alpha")
            else:
                out["alpha"+str(alpha)]=s.ready.support.point
                assert (s.ready.support.point[1]==0)==(alpha==0)
    point(w)
    w.open_path(a.home/"upper.gped")
    a.pump(8)
    assert not s.ticket
    w.switch_document(0)
    a.pump(8)
    assert not s.ticket and w.p==load(a.maps/"motorway-workshop.gped")
    out["transitions"]=["reload","tab","history","animation","double click","Alt+Right"]
    a.dump("placement-proof",out)
    print("Refusals",len(reasons))


def compatibility(w,out):
    from project import create
    for name in ("relay-shift","outer-beacon","gp1","gp2"):
        if name.startswith("gp"):
            path = a.home/(name+".gped")
            save(path,create(name,original=True))
        else:
            path = a.maps/(name+".gped")
        w.open_path(path)
        w.show_views("Four","3d")
        w.set_tool("Waypoint")
        a.pump(8)
        if name!="relay-shift":
            assert not w.rapid.target.model().item(1).isEnabled()
            continue
        profile(w,**{"Graphics.AntiAliasing":"off"})
        arm(w,"Waypoint")
        v = w.perspective
        region = w.region()
        j = region.columns*(region.rows//2)+region.columns//2
        cx,cz = block_centre(region,j)
        rx,rz = block_centre(region,27)
        for dx in (5800,12300,19300,29800,-24800):
            eye = (cx-rx+dx,152000,cz-rz+7200)
            look = (eye[0],0,eye[2])
            pose(w,eye,look)
            v.placement.motion(QPointF(v.width()/2,v.height()/2))
            if v.placement.ticket:
                break
        else:
            raise AssertionError(v.placement.reason)
        for family in ("Waypoint","Scenery","Actor"):
            exercise(w,out,"v2-"+family,family,eye,look,2048,0,j,heading=family=="Actor")
        w.set_tool("Lamp")
        assert not w.rapid.target.model().item(1).isEnabled()
    out["planeOnly"]=["Orbital","GP1 original","GP2 original","v2 Lamp"]
    a.dump("placement-proof",out)


def speed(w,out):
    from statistics import median
    from time import perf_counter
    def usage():
        return [int(Path("/proc/self/statm").read_text().split()[1])*os.sysconf("SC_PAGE_SIZE"),
                sum(p.stat().st_size for p in a.home.rglob("*") if p.is_file() and not p.is_symlink())]
    v,r = w.perspective,w.rapid
    v.setFixedSize(461,261)
    w.snap=0
    w.set_tool("Waypoint")
    v.setFocus()
    pose(w,(-24800,90000,36000),(-24800,0,36000))
    out["load"] = os.getloadavg()
    raw = out["raw"] = {}
    swaps,reads = [],[]
    v.frameSwapped.connect(lambda:swaps.append(a.clock()))
    read = v.gl.ReadPixels
    def meter(*args):
        start = perf_counter()
        read(*args)
        reads.append(1000*(perf_counter()-start))
    v.gl.ReadPixels = meter
    v.markers.view_key = "marker"
    def record(name,value):
        raw.setdefault(name,[]).append(round(value,4))
    def visible(name,t):
        a.wait(lambda:swaps and swaps[-1]>=t,5)
        record(name,1000*(next(x for x in swaps if x>=t)-t))
    centre = (v.width()/2,v.height()/2)
    out["off"] = usage()
    for mode in ("plane","surface"):
        if mode=="surface":
            if not hasattr(v,"placement"):
                break
            t = a.clock()
            r.target.setCurrentIndex(1)
            s = v.placement
            a.wait(lambda:s.presented,8)
            a.mouse(v,QEvent.MouseMove,centre)
            a.wait(lambda:s.ready,8)
            out["first"] = a.elapsed(t)
            out["on"] = usage()
        for i in range(81):
            a.pump(4)
            reads.clear()
            serial = v.placement.serial if mode=="surface" else None
            t = a.clock()
            a.mouse(v,QEvent.MouseMove,(centre[0]+i%9-4,centre[1]+i%5-2))
            record(mode+"Dispatch",a.elapsed(t))
            record(mode+"Read",sum(reads))
            assert r.preview, r.info.text()
            a.wait(lambda:a.paints.get(v.markers,0)>=t and swaps[-1]>=a.paints[v.markers],5)
            record(mode+"Visible",1000*(next(x for x in swaps if x>=a.paints[v.markers])-t))
            if mode=="surface":
                assert s.ready and s.serial==serial
        for i in range(12):
            a.pump(6)
            a.mouse(v,QEvent.MouseMove,centre)
            a.pump(8)
            assert r.preview, r.info.text()
            t = a.clock()
            a.click(v,centre)
            assert len(w.history)==i+1,w.statusBar().currentMessage()
            visible(mode+"Commit",t)
        for redo in (False,True,False):
            for i in range(12):
                a.pump(5)
                t = a.clock()
                w.history_action(redo)
                visible(mode+("Redo" if redo else "Undo"),t)
        assert not w.dirty() and not w.history
        a.dump("surface-speed",out)
    w.set_tool("Select")
    a.pump(8)
    out["after"] = usage()
    out["summary"] = {}
    for key,values in raw.items():
        warm = values[1:]
        out["summary"][key] = [values[0],len(warm),median(warm),sorted(warm)[math.ceil(.95*len(warm))-1],max(warm)]
    print("Time",out["summary"])
    a.dump("surface-speed",out)


def layouts(w,out):
    from qt_theme import CHOICES
    v = w.perspective
    profile(w,**{"Graphics.AntiAliasing":"off"})
    arm(w,"Waypoint")
    rows = out["layouts"] = []
    for theme in CHOICES:
        for factor in ("Auto","100","125","150","175","200"):
            w.prefs.setValue("appearance",theme)
            w.prefs.setValue("scale",factor)
            w.apply_style()
            for mode,x,y in (("Four",520,375),("Pair",1024,700),("Single",1366,768)):
                w.resize(x,y)
                w.show_views(mode,"3d")
                a.pump(6)
                pose(w,(-25000,89000,36000),(-25000,0,36000))
                pos = point(w)
                s = v.placement
                assert s.panel.isVisible() and w.rect().contains(s.panel.geometry()),(theme,factor,mode,w.size(),s.panel.geometry())
                assert s.text.height() >= s.text.fontMetrics().lineSpacing()*3-6
                assert not s.panel.geometry().contains(v.mapTo(w,QPointF(*pos).toPoint())),(theme,factor,mode,s.panel.geometry(),pos)
                assert w.play_action.isEnabled() and w.rapid.target.currentText()=="Visible surface"
                rows.append([theme,factor,mode,a.size(w),a.size(v),a.size(s.panel),s.ready.support.point])
                if mode=="Four" and factor in ("Auto","200") and theme==CHOICES[0]:
                    space()
                    w.screen().grabWindow(w.winId()).save(str(a.home/("tiny"+factor+".png")))
                w.rapid.cancel()
        a.dump("surface-layout",out)
    assert not w.history and not w.dirty()
    print("Layouts",len(rows))

if __name__ == "__main__":
    w = audit["open_workshop"]()
    out = dict(context=audit["context"](w),cases={})
    if sys.argv[1]=="surface-speed":
        speed(w,out)
    elif sys.argv[1]=="surface-layout":
        layouts(w,out)
    else:
        positive(w,out)
        refusals(w,out)
        compatibility(w,out)
    w.close()
