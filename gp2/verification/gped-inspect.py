"""M7.1 checks. Use gped-tools-private.sh with a disposable profile."""
import importlib.util
from pathlib import Path
import sys
import numpy as np
from PySide6.QtCore import QPointF, Qt, QEvent

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from perspective import UNIT, block_centre, placed_part, block_contents

import ctypes as C
from dataclasses import replace
from hashlib import sha256
import json
import math
import os
from unittest.mock import patch
import shutil
from project import save, load
from terrain import view_cell, display_cell


def digest(value):
    return sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()


def context(w):
    v = w.perspective
    v.make_current()
    get = C.CFUNCTYPE(C.c_char_p, C.c_uint)(int(v.lookup(b"glGetString")))
    return dict(platform=a.app.platformName(), renderer=get(0x1F01).decode(),
                gl=get(0x1F02).decode(), qt=a.qVersion(), scale=v.devicePixelRatioF(),
                profile=digest(w.graphics), map=digest(w.p), graphics=w.graphics.copy())


def pose(w, eye=(5900,85000,-9600), look=(5900,0,-9600)):
    v = w.perspective
    x,z = block_centre(w.region(), 27)
    v.eye[:] = (np.array(eye)+[x,0,z])/UNIT
    dx,dy,dz = np.subtract(look,eye)
    v.pitch = math.atan2(dy, math.hypot(dx,dz))
    v.yaw = math.atan2(dx,dz)
    w.camera.changed()
    a.pump(6)


def open_workshop():
    w = a.open_map("motorway-workshop")
    w.show_views("Four", "3d")
    v = w.perspective
    v.timer.stop()
    v.clock_at = lambda now: 11200
    pose(w)
    return w


def start(w):
    s = w.perspective.inspection
    if not s.active:
        w.commands["Inspect surface"].trigger()
        a.pump(8)
    assert s.active and s.text.accessibleName(), (s.reason,w.statusBar().currentMessage())
    return s


def profile(w, **changes):
    w.graphics = dict(w.graphics, **changes)
    w.perspective.apply_graphics()
    a.pump(6)


def snapshot(w):
    return dict(map=digest(w.p), saved=digest(w.saved), selection=w.selection, dirty=w.dirty(),
                history=digest((w.history, w.future)), recovery=len(list(a.available())),
                file=sha256(w.path.read_bytes()).hexdigest(), script=w.script.document().revision(),
                sources=digest([w.p.get(key) for key in ("props","blocks","objects","textures")]),
                pending=bool(w.precision.owner or w.rapid.owner or w.rapid.preview or
                             w.construction and w.construction.pending))


def triangles(w):
    # Assemble positions stamp by stamp, independently of GL draw culling,
    # batching and fragment output. Preserve where each source triangle began.
    tile,turn,level,detail = view_cell(w,27)
    k,tile,detail = display_cell(w.k,tile,detail)
    stamps,_,_ = block_contents(k,tile,detail)
    assert turn == level == 0
    counts, labels, points = {}, [], []
    for idx,(rid,position) in enumerate(stamps):
        for mat,buf in placed_part(k,rid,position,()).items():
            first = counts.get(mat,0)
            faces = buf[:,:3].reshape(-1,3,3).astype(float)*UNIT
            labels.extend((mat,first+j,idx,rid,j) for j in range(len(faces)))
            counts[mat] = first+len(faces)
            points.extend(faces)
    return np.array(points), labels


def intersect(points, eye, ray):
    # Two-sided Möller-Trumbore with eye in cell-local native units.
    a0,b,c = points.transpose(1,0,2)
    e, f = b-a0, c-a0
    h = np.cross(ray, f)
    det = np.sum(e*h,axis=1)
    det[abs(det)<1.e-8] = np.nan
    t = eye-a0
    q = np.cross(t,e)
    u = np.sum(t*h,axis=1)/det
    v = np.sum(ray*q,axis=1)/det
    d = np.sum(f*q,axis=1)/det
    ids = np.flatnonzero((u>=0)&(v>=0)&(u+v<=1)&(d>=.025*UNIT)&(d<56*UNIT))
    return [(d[i],i) for i in ids[np.argsort(d[ids])]]


def compare(w, geometry, name, eye, look):
    pose(w, eye, look)
    v = w.perspective
    s = v.inspection
    s.aim(QPointF(v.width()/2,v.height()/2))
    hit, f = s.hit, s.presented
    assert hit, (name,s.reason)
    l,b,width,height = f.viewport
    x,y = hit.pixel
    # Symmetric frustum and camera basis, no inverse matrix or depth input.
    forward = np.subtract(look,eye).astype(float)
    forward /= np.linalg.norm(forward)
    right = np.array([math.cos(v.yaw),0,-math.sin(v.yaw)])
    up = np.cross(forward,right)
    cot = (4/3)/(160/250) if w.graphics["Camera.FOVDegrees"]=="original" else (
          (4/3)/math.tan(math.radians(int(w.graphics["Camera.FOVDegrees"]))/2))
    ray = forward + (right*((2*(x+.5-l)/width-1)*v.view_bounds[2]/v.view_bounds[3])
                     + up*(2*(y+.5-b)/height-1))/cot
    points,labels = geometry
    encounters = intersect(points,eye,ray)
    length, index = encounters[0]
    expected = labels[index]
    cx,cz = block_centre(w.region(),27)
    world = eye+ray*length+[cx,0,cz]
    err = float(np.linalg.norm(world-hit.xyz))
    clip = f.matrix @ [*(world/UNIT),1]
    proj = clip[:3]/clip[3]
    screen = np.array([l+(1+proj[0])*width/2,b+(1+proj[1])*height/2])
    pixels = float(np.linalg.norm(screen-[x+.5,y+.5]))
    actual = ("0/27",*expected[:2])
    got = (hit.batch.owner,hit.batch.material,hit.triangle)
    print(name,actual,got,expected[2:], "error",round(err,3),round(pixels,4), "Y",round(hit.xyz[1],2))
    assert got == actual and err < 96 and pixels < .15, (name,world,hit.xyz,err,pixels)
    return dict(expected=actual,observed=got,stamp=expected[2],source=expected[3],
                localTriangle=expected[4],draw=hit.draw,frame=f.serial,tick=f.tick,
                size=f.size,viewport=f.viewport,scale=f.scale,pixel=hit.pixel,depth=hit.depth,
                matrix=f.matrix.tolist(),eye=eye,look=look,xyz=hit.xyz,expectedXYZ=world.tolist(),
                distanceError=err,pixelError=pixels,behind=[labels[i][:2] for d,i in encounters[1:5]])


def geometry_proof(w, out):
    from surface_pick import Unavailable
    v = w.perspective
    before = snapshot(w)
    geometry = triangles(w)
    profile(w, **{"Graphics.AntiAliasing":"off"})
    s = start(w)
    cases = {
        "above": ((4096,85000,4096),(4096,0,4097)),
        "below": ((6200,16384,9800),(6200,0,9800)),
        "upper hides lower": ((5900,85000,-9600),(5900,0,-9600)),
        "lower lane": ((5900,16384,-9600),(5900,0,-9600)),
        "underside": ((5900,11000,-9600),(5900,36000,-9600)),
        "west opening": ((-52000,13500,-10700),(12600,0,-10700)),
        "east opening": ((54000,12600,-10600),(17600,0,-10600)),
        "north deck": ((7600,48000,52400),(7700,32000,-10400)),
        "south deck": ((8200,47000,-57100),(6700,32000,-7000)),
        "oblique": ((-22600,68300,-20000),(9710,32000,6020)),
        "fascia": ((-28000,30000,-10100),(8200,30000,-9700)),
        "support": ((12300,10000,36800),(12400,10000,64600)),
        "building": ((-27200,14000,4000),(-27000,14000,34800)),
        "terrain": ((-53000,18500,33500),(-52900,0,33400)),
        "near-clipped deck": ((6700,32900,-9800),(6700,0,-9800))}
    out["rays"] = {name:compare(w,geometry,name,*pair) for name,pair in cases.items()}
    a.dump("inspect",out)
    pose(w)
    assert s.hit
    # Disturb the actual bytes returned by GL, one field per trial.
    errors = out["refusals"] = {}
    read = v.gl.ReadPixels
    for field in ("draw","primitive","depth","missing","frame"):
        def wrong(x,y,width,height,fmt,typ,p):
            read(x,y,width,height,fmt,typ,p)
            values = C.cast(p,C.POINTER(C.c_float))
            if fmt == 0x1902:
                if field in ("depth","missing"):
                    values[0] = .125 if field=="depth" else math.nan
            elif field in ("draw","primitive","frame"):
                values[{"draw":0,"primitive":1,"frame":3}[field]] += 1
        with patch.object(v.gl,"ReadPixels",wrong):
            s.sample()
            assert not s.hit and s.reason
            errors[field] = s.reason
        s.sample()
        assert s.hit
    old = s.presented
    for attr, value in (("pitch",.9),("material_clock",4199),("matrix",np.eye(4)),("view_bounds",(0,0,3,2))):
        with patch.object(v,attr,value):
            s.sample()
            assert not s.hit
            errors[attr] = s.reason
    oldhit = s.hit or (s.sample() or s.hit)
    with patch.object(s.target,"read",return_value=replace(oldhit,serial=0)):
        s.sample()
        assert s.hit is None
        errors["reply"] = s.reason
    v.clock_at = lambda now:11300
    v.update()
    a.pump(6)
    assert not s.current(old) and s.hit and s.hit.tick == 11300
    try:
        s.target.read(old,old.pixel(100,100))
        assert False
    except Unavailable as exc:
        errors["late"] = str(exc)
    w.locked["Terrain"] = True
    v.update()
    a.pump(6)
    assert s.hit and s.hit.batch.locked
    w.visible["Terrain"] = False
    s.sample()
    assert not s.hit
    v.update()
    a.pump(6)
    assert not s.hit
    errors["hidden"] = s.reason
    w.visible["Terrain"], w.locked["Terrain"] = True,False
    pose(w,(5000,40000,5000),(5000,60000,5000))
    assert not s.hit
    errors["sky"] = s.reason
    pose(w,(5000,1100000,5000),(5000,0,5000))
    assert not s.hit
    errors["far"] = s.reason
    pose(w)
    profile(w, **{"Display.AspectRatio":"4:3"})
    for pt in (QPointF(0,0),QPointF(-1,1)):
        s.aim(pt)
        assert not s.hit
    errors["letterbox"] = s.reason
    s.aim(QPointF(v.width()/2,v.height()/2))
    assert s.hit
    a.key(v,Qt.Key_Right)
    assert s.hit and s.point.x() == v.width()/2+1
    a.key(v,Qt.Key_Right,Qt.ShiftModifier)
    assert s.hit and s.point.x() == v.width()/2+11
    a.key(v,Qt.Key_Return)
    a.click(v,(v.width()/2,v.height()/2))
    a.mouse(v,QEvent.MouseButtonDblClick,a.centre(v),a.L,a.L)
    assert s.active and s.hit
    a.wheel(v,a.centre(v))
    assert not s.hit
    a.pump(8)
    assert s.presented and not s.current(old)
    for aa in ("msaa2","msaa4","smaa","off"):
        profile(w, **{"Graphics.AntiAliasing":aa})
        pose(w)
        print("AA",aa,s.reason)
        if aa.startswith("msaa"):
            assert not s.hit and "MSAA" in s.reason
            errors[aa] = s.reason
        else:
            assert s.hit, s.reason
            out[aa] = s.hit.lines()
            if aa == "smaa":
                # Change one neighbour, leaving the centre and its depth intact.
                with patch.object(v.gl, "ReadPixels", wrong):
                    field = "primitive"
                    s.sample()
                    assert not s.hit and "Mixed edge" in s.reason
                    errors["mixed"] = s.reason
                s.sample()
                assert s.hit
    with patch.object(v, "devicePixelRatioF", return_value=1.75):
        s.sample()
        assert not s.hit
        errors["scale"] = s.reason
    s.sample()
    assert s.hit
    import qt_surface
    s.stop()
    with patch.object(qt_surface, "Target", side_effect=RuntimeError("injected")):
        s = start(w)
        assert not s.hit and not s.target and "shader" in s.reason
        errors["shader"] = s.reason
    v.update()
    a.pump(6)
    assert s.hit and not v.failure
    pose(w)
    with patch.object(v.preview,"library",None),patch.object(v.preview,"target",None):
        v.update()
        a.pump(5)
        assert not s.hit
        errors["no preview"] = s.reason
    v.update()
    a.pump(5)
    assert s.hit and not v.failure
    a.key(v,Qt.Key_Escape)
    assert not s.active and not s.hit and s.target is None
    out["before"],out["after"] = before,snapshot(w)
    assert before==out["after"]
    file = a.home/"reopened.gped"
    save(file,w.p)
    assert load(file)==w.p
    print("Negative controls",errors)
    a.dump("inspect",out)

def alpha_and_history(w, out):
    from qt_projects import resolve
    from project import create
    v = w.perspective
    profile(w, **{"Display.AspectRatio":"auto","Graphics.AntiAliasing":"off"})
    pose(w,(5900,85000,9600),(5900,0,9600))
    s = start(w)
    before = snapshot(w)
    assert s.hit
    cover = s.hit.batch.material
    samples = out["alpha"] = {}
    upload = v.preview.upload
    for alpha in (0,160,255):
        def tex(mat,width,height,rgba,indices):
            if mat in (cover,5967):
                rgba = bytearray(rgba)
                rgba[3::4] = bytes([alpha])*(width*height)
                rgba = bytes(rgba)
            return upload(mat,width,height,rgba,indices)
        with patch.object(v.preview,"upload",tex):
            v.make_current()
            v.release_meshes()
            v.update()
            a.pump(6)
            samples[str(alpha)] = s.hit.lines() if s.hit else s.reason
            print(alpha,samples[str(alpha)])
            if alpha==0:
                assert s.hit and s.hit.batch.material != cover and abs(s.hit.xyz[1]) < 15
            elif alpha==160:
                assert not s.hit and "alpha" in s.reason
            else:
                assert s.hit and s.hit.batch.material == cover
    v.make_current()
    v.release_meshes()
    v.update()
    a.pump(5)
    with patch.object(v.gl,"IsEnabled",return_value=True),patch.object(
            v.gl,"GetIntegerv",lambda name,p:C.cast(p,C.POINTER(C.c_int)).__setitem__(0,0)):
        # Only the optional attachment setup is exercised with a bad blend equation.
        s.begin(1)
        assert not s.hit and "Blended" in s.reason
        samples["blend"] = s.reason
    v.update()
    a.pump(6)
    assert s.hit and before==snapshot(w)
    s.stop()
    # The original map can still be edited and visited through history.
    assert w.change(lambda p:p.update(title="Inspection history"))
    edited = snapshot(w)
    s = start(w)
    a.key(v,Qt.Key_Escape)
    assert snapshot(w)==edited
    w.undo(False)
    assert w.p["title"] != "Inspection history"
    start(w)
    w.undo(True)
    assert not s.hit and w.p["title"]=="Inspection history"
    w.undo(False)
    w.open_path(a.home/"reopened.gped")
    a.pump(6)
    assert not s.active and not w.dirty()
    start(w)
    w.switch_document(0)
    assert not s.active
    root = a.home/"Night Shift"
    src = a.ROOT/"examples/projects/Night Shift"
    shutil.copytree(src,root)
    moved = a.home/"Moved"
    root.rename(moved)
    def inventory():
        return {str(p.relative_to(moved)):sha256(p.read_bytes()).hexdigest()
                for p in moved.rglob("*") if p.is_file()}
    files = inventory()
    w.open_path(moved/"project.gpedproject")
    a.pump(8)
    assert w.projects.folder and w.p["title"]=="Docks"
    before = snapshot(w)
    s = start(w)
    frame = s.presented
    assert frame
    w.resize(1050,700)
    a.pump(8)
    assert not s.current(frame)
    s.stop()
    assert snapshot(w)==before and inventory()==files
    out["movedFiles"] = len(files)
    out["transitions"] = ["history","undo","redo","tab","reopen","moved Docks","resize"]
    maps = out["maps"] = {}
    for game in ("gp1","gp2"):
        path = a.home/(game+".gped")
        save(path,create(game,original=True))
        w.open_path(path)
        a.pump(6)
        assert w.p["logic"] == "original"
        if len(w.regions)>1:
            start(w)
            w.set_region((w.region_id+1)%len(w.regions))
            assert not s.active and not s.hit
            out["transitions"].append("region "+game)
            w.camera.player(reset=True)
            a.pump(6)
        record(w,game,maps)
    for name in ("relay-shift","outer-beacon","orbital-formation","blackout-run"):
        w.open_path(a.maps/(name+".gped"))
        a.pump(6)
        record(w,name,maps)
    a.dump("inspect",out)


def record(w, name, maps):
    v = w.perspective
    v.timer.stop()
    w.show_views("Four","3d")
    a.pump(5)
    if name in ("gp1","gp2"):
        r = w.region()
        x,z = block_centre(r,r.columns*(r.rows//2)+r.columns//2)
        v.eye[:] = np.array([x+3456,154000,z+7356])/UNIT
        v.yaw,v.pitch = 0,-1.56
        w.camera.changed()
        a.pump(6)
    if name in ("outer-beacon","orbital-formation","relay-shift"):
        w.select({"outer-beacon":"player","orbital-formation":"reserve","relay-shift":"relay"}[name])
        w.focus()
        a.pump(6)
    before = snapshot(w)
    s = start(w)
    assert s.presented, s.reason
    row = maps[name] = dict(version=w.p["version"],game=w.k.game,region=w.region_id,
                            map=digest(w.p),draws=len(s.presented.batches),kinds={})
    for y in range(5,v.height(),max(1,v.height()//10)):
        for x in range(5,v.width(),max(1,v.width()//14)):
            s.point = QPointF(x,y)
            s.sample()
            if s.hit:
                row["kinds"].setdefault(s.hit.batch.kind,s.hit.lines())
    print(name,row)
    assert row["kinds"],name
    s.stop()
    assert not v.failure and before==snapshot(w)


def layouts():
    from qt_theme import CHOICES
    w = open_workshop()
    v = w.perspective
    out = context(w)
    records = out["layouts"] = []
    before = snapshot(w)
    profile(w, **{"Graphics.AntiAliasing":"off"})
    for theme in CHOICES:
        for num,scale in enumerate(("Auto","100","125","150","175","200")):
            w.prefs.setValue("appearance",theme)
            w.prefs.setValue("scale",scale)
            w.apply_style()
            for mode,width,height in (("Four",520,375),("Pair",1024,700),("Single",1366,768)):
                w.resize(width,height)
                w.show_views(mode,"3d")
                a.pump(5)
                s = start(w)
                s.aim(QPointF(v.width()/2,v.height()/2))
                a.pump(4)
                assert s.hit, (theme,scale,mode,s.reason)
                assert s.panel.isVisible() and w.rect().contains(s.panel.geometry())
                assert s.text.height() >= s.text.fontMetrics().lineSpacing()*3-5
                assert w.play_action.isEnabled() and w.registry["view.surface"].isChecked()
                records.append([theme,scale,mode,a.size(w),a.size(v),a.size(s.panel),s.hit.batch.owner])
                if num in (0,5) and theme==CHOICES[0] and mode=="Four":
                    a.screenshot(w,"tiny"+scale)
                s.stop()
            print(theme,scale,records[-3][3:])
        a.dump("inspect-layout",out)
    w.show_views("Four","3d")
    w.save_layout("Surface")
    start(w)
    w.maximise("3d")
    a.pump(6)
    assert w.mode=="Single"
    w.maximise("3d")
    w.swap_panes("3d","side")
    w.restore_layout("Surface")
    a.pump(6)
    s = start(w)
    assert s.presented
    s.stop()
    assert before==snapshot(w)
    w.close()

def colour(w,out):
    s = w.perspective.inspection
    v = w.perspective
    rows = out["colours"] = {}
    for aa in ("off","smaa","direct"):
        profile(w, **{"Graphics.AntiAliasing":"smaa" if aa=="smaa" else "off",
                      "Graphics.Lensflare":"false" if aa=="direct" else "true",
                      "Bloom.Enabled":"false" if aa=="direct" else "true"})
        for num,(eye,look) in enumerate([((5900,85000,-9600),(5900,0,-9600)),
                                          ((5900,16200,-9600),(5900,0,-9600)),
                                          ((-28000,30000,-10100),(8200,30000,-9700))]):
            pose(w,eye,look)
            original = v.grabFramebuffer()
            before = bytes(original.constBits())
            start(w)
            assert s.presented, s.reason
            # Keep both QImages alive across access to their storage.
            frame = v.grabFramebuffer()
            after = bytes(frame.constBits())
            s.stop()
            a.pump(6)
            error = np.abs(np.frombuffer(before,np.uint8).astype(int)-np.frombuffer(after,np.uint8))
            rows[f"{aa}-{num}"] = [sha256(before).hexdigest(),int(error.max()),int(error.sum())]
            assert error.max()<=1, (aa,num,error.max())
    profile(w, **out["graphics"])
    pose(w)
    print("Colour pairs",len(rows))

def speed():
    from statistics import median
    def stats(row):
        warm = row[1:]
        return [row[0],len(warm),median(warm),sorted(warm)[math.ceil(.95*len(warm))-1],max(warm)]
    def space():
        return [int(Path("/proc/self/statm").read_text().split()[1])*os.sysconf("SC_PAGE_SIZE"),
                sum(p.stat().st_size for p in a.home.rglob("*") if not p.is_symlink() and p.is_file())]
    w = open_workshop()
    v = w.perspective
    v.setFixedSize(461,261)
    a.pump(8)
    out = context(w)
    out["load"] = os.getloadavg()
    rows,swaps,reads = {},[],[]
    out["raw"] = rows
    v.frameSwapped.connect(lambda:swaps.append(a.clock()))
    raw = v.gl.ReadPixels
    def read(*args):
        t = a.clock()
        raw(*args)
        reads.append(a.elapsed(t))
    v.gl.ReadPixels = read
    def add(name,x):
        rows.setdefault(name,[]).append(round(x,4))
    def moved(tag):
        # Same input trace, warm scene and held exposure on every build.
        pose(w)
        base = w.camera.snapshot()
        for i in range(41):
            a.pump(3)
            t = a.clock()
            a.wheel(v,a.centre(v),1 if i%2==0 else -1)
            add(tag+"Dispatch",a.elapsed(t))
            a.wait(lambda:swaps and swaps[-1]>=t,6)
            add(tag+"Swap",(next(p for p in swaps if p>=t)-t)*1000)
        w.camera.nav.restore(base[0])
        w.camera.changed(False)
        a.pump(6)
    moved("off")
    out["spaceOff"] = space()
    for i in range(41):
        a.pump(4)
        reads.clear()
        t = a.clock()
        v.sample(v.width()/2+i%5,v.height()/2)
        add("legacyCall",a.elapsed(t))
        add("legacyRead",sum(reads))
        a.wait(lambda:swaps[-1]>=t,6)
        add("legacySwap",(next(p for p in swaps if p>=t)-t)*1000)
    pose(w)
    if hasattr(v,"inspection"):
        t = a.clock()
        w.commands["Inspect surface"].trigger()
        s = v.inspection
        s.text.view_key = "surfaceLabel"
        a.wait(lambda:s.presented and a.paints.get(s.text,0)>t and swaps[-1]>=a.paints[s.text],6)
        out["firstLabelSwap"] = round((swaps[-1]-t)*1000,4)
        moved("on")
        pose(w)
        out["spaceOn"] = space()
        for i in range(81):
            a.pump(3)
            serial = s.serial
            reads.clear()
            t = a.clock()
            a.mouse(v,QEvent.MouseMove,(v.width()/2-40+i,v.height()/2))
            add("hoverDispatch",a.elapsed(t))
            assert len(reads)==2,(i,s.active,s.reason)
            add("hoverRead",sum(reads))
            # The panel may keep the same reason across an edge. Every
            # pointer samples the same frame and moves the outlined cross.
            a.wait(lambda:swaps[-1]>=t,6)
            add("hoverSwap",(next(p for p in swaps if p>=t)-t)*1000)
            assert serial == s.serial
            if s.hit and a.paints.get(s.text,0)>=t:
                add("labelPaint",(a.paints[s.text]-t)*1000)
        s.stop()
        a.pump(6)
        out["spaceReturn"] = space()
    out["summary"] = {k:stats(vs) for k,vs in rows.items()}
    print("Timing",out["summary"])
    assert not w.dirty() and not w.history
    a.dump("inspect-speed",out)
    w.close()


if sys.argv[1]=="inspect":
    w = open_workshop()
    out = context(w)
    print(out)
    v = w.perspective
    assert w.registry["view.surface"].shortcut().toString()=="Ctrl+Shift+I"
    if a.app.platformName()=="wayland":
        # This bare shell has no virtual keyboard. The focused Wayland Play
        # route sends the real key chord to the disposable compositor.
        w.commands["Inspect surface"].trigger()
    else:
        a.key(v,Qt.Key_I,Qt.ControlModifier|Qt.ShiftModifier)
    a.pump(6)
    assert v.inspection.active and v.inspection.presented
    a.key(v,Qt.Key_Escape)
    assert not v.inspection.active
    colour(w,out)
    geometry_proof(w,out)
    alpha_and_history(w,out)
    w.close()
elif sys.argv[1] == "inspect-layout":
    layouts()
elif sys.argv[1] == "inspect-speed":
    speed()
