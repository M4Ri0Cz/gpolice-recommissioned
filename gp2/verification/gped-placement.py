"""M4 exercises. Use gped-tools-private.sh placement or placement-wayland."""
import importlib.util
from copy import deepcopy
from hashlib import sha256
import json
from pathlib import Path
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from PySide6.QtCore import Qt, QEvent, QPointF, QTimer
from PySide6.QtWidgets import QMenu, QMessageBox
from asset_browser import read_lists
from placement import COPY, PLACE, align, destination, measure, propose, check_source, reason, startup, xyz
from project import save, load, create
from recovery import directory
from qt_placement import Split
from build import compile_project

out = dict(platform=a.app.platformName(), checks=[], digests={})
press, move, release = QEvent.MouseButtonPress, QEvent.MouseMove, QEvent.MouseButtonRelease


def passed(text):
    print(text)
    out["checks"].append(text)


def digest(data):
    return sha256(json.dumps(data,sort_keys=True).encode()).hexdigest()


def state(name=None):
    data = [w.p,w.history,w.future,w.dirty(),w.saved,w.script.toPlainText(),
            [sha256(p.read_bytes()).hexdigest() for p in sorted(directory().glob("*/unsaved.gped"))]]
    if name:
        out["digests"][name] = [digest(w.p), digest(data), len(w.history), len(w.future)]
    return digest(data)


def put(**values):
    for key,value in values.items():
        w.rapid.fields[key].setText(str(value))
    w.rapid.typed()


def again(name):
    file = a.home/(name+".gped")
    save(file,w.p)
    p = load(file)
    assert p == w.p
    state(name)
    return p


def refused(fn):
    old = state()
    try:
        fn()
    except (ValueError, OSError, KeyError):
        assert state() == old
        return
    raise AssertionError("Expected refusal")


def close():
    w.set_script()
    w.set_tool("Select")
    while w.history:
        w.undo(False)
    assert not w.dirty()
    w.close()
    a.pump()


def answer(button):
    def choose():
        dialog = a.app.activeModalWidget()
        assert isinstance(dialog, QMessageBox)
        assert "Appear actor1" in dialog.informativeText()
        dialog.button(button).click()
    QTimer.singleShot(50, choose)


def timing(v):
    swaps = []
    def swap():
        swaps.append(a.clock())
    w.perspective.frameSwapped.connect(swap)
    target = v.indicator
    target.view_key = "preview"
    old = state()
    x,y = a.centre(v)
    samples, handlers = [], []
    for i in range(31):
        t = a.clock()
        a.mouse(v,move,(x+i*2,y+5))
        handlers.append(a.elapsed(t))
        a.wait(lambda: a.paints.get(target,0) >= t and swaps and swaps[-1] >= a.paints[target],5)
        samples.append(round(1000*(next(s for s in swaps if s>=a.paints[target])-t),3))
        assert w.rapid.preview and state() == old, w.statusBar().currentMessage()
    w.perspective.frameSwapped.disconnect(swap)
    out.setdefault("timing",{})[w.tool] = dict(first=samples[0], warm=samples[1:],
        summary=a.distribution(samples[1:]), handlers=a.distribution(handlers[1:]))


w = a.open_map("relay-shift")
w.show_views("Four","plan")
w.select("relay")
w.focus()
r = w.rapid
v = w.map
v.setFocus()
a.pump()
old = state("initial")
for name in PLACE:
    assert isinstance(w.faces[name], Split)
    menu = w.faces[name].menu()
    r.variants(name, menu)
    assert w.commands["Repeat"] in menu.actions()
w.commands["Scenery"].trigger()
assert w.tool == "Select" and w.browsers["SHP"]
w.close_browsers()
assert state() == old and w.tool == "Select"
for i,ref in enumerate(("gp1/story/1/7936","gp1/story/6/7936")):
    b = w.browse("SHP")
    b.query.setText(ref)
    a.pump(5)
    assert b.current.ref == ref and b.use.isEnabled()
    a.click(b.star)
    a.click(b.use)
    w.close_browsers()
    w.activateWindow()
    v.setFocus()
    a.pump(6)
    assert w.asset == ref and w.tool == "Scenery"
    if not i:
        timing(v)
    put(x=4070000+i*30000,y=0,z=4140000)
    assert r.preview, w.statusBar().currentMessage()
    r.apply()
    assert w.selected == f"prop{i+1}" and w.p["props"][w.selected]["asset"] == ref, w.statusBar().currentMessage()
    before = state()
    w.commands["Sample existing"].trigger()
    assert w.asset == ref and state() == before
    for scope in ("Recent","Favourites"):
        assert ref in read_lists()["SHP/"+scope]
assert w.p["version"] == 2 and len(w.history)==2
out["sources"] = {key:o["asset"] for key,o in again("sources")["props"].items()}
refused(lambda:r.pick("Scenery","gp1/story/1/999999"))
refused(lambda:check_source(w,dict(asset="gp1/story/1/999999")))
passed("Both 7936 donors, split menus, browser cancellation, samples, lists, missing source and reopen")
w.set_tool("Select")
w.select("fighter")
r.sample()
assert w.actor == 27 and w.tool == "Actor"
before = state("actor-start")
put(x=4080000,y=21000,z=4120000)
assert r.preview.deployments == ("actor1",) and state("actor-preview")==before
answer(QMessageBox.Cancel)
r.apply()
assert state("actor-cancel")==before and not r.preview
put(x=4080000)
with patch.object(r,"confirm",side_effect=lambda p: (w.script.insertPlainText("# draft\n") or True)):
    r.apply()
assert w.script.document().isModified() and len(w.history)==2 and "actor1" not in w.p["objects"]
draft = state()
w.set_tool("Actor")
put(x=4080000)
r.apply()
assert state()==draft and not r.preview
w.set_script()
w.set_tool("Actor")
refused(lambda:check_source(w,dict(kind="actor",template=-1)))
refused(lambda:check_source(w,dict(kind="actor",template=27,donor_actor="gp1/story/1/player")))
script = w.p["script"]
assert startup("# keep\r\nStartup\r\n  # end",["a"])=="# keep\r\nStartup\r\n  Appear a\r\n  # end"
v.setFocus()
a.pump()
timing(v)
pt = a.centre(v)
end = pt[0]+40,pt[1]
a.mouse(v,press,pt,a.L,a.L)
a.mouse(v,move,end,held=a.L)
assert r.preview and r.preview.rows["actor1"]["yaw"] == 16384
a.app.sendEvent(v,QEvent(QEvent.UngrabMouse))
a.mouse(v,release,end,a.L)
assert len(w.history)==2 and not r.preview
a.mouse(v,press,pt,a.L,a.L)
a.mouse(v,move,end,held=a.L)
answer(QMessageBox.Apply)
a.mouse(v,release,end,a.L)
assert w.p["script"]==script.replace("Startup\n","Startup\n  Appear actor1\n"), w.statusBar().currentMessage()
assert len(w.history)==3 and w.scene["actor1"]["yaw"] == 16384
actor = again("actor-commit")
w.undo(False)
assert w.selected=="fighter" and w.p["script"]==script and "actor1" not in w.scene
state("actor-undo")
w.undo(True)
assert w.selected=="actor1" and w.p==actor
state("actor-redo")
passed("Actor cancellation, preserved draft, stale review, heading drag, capture loss, single Startup insertion and history")
w.set_tool("Select")
w.select_many(["relay","approach"])
w.set_tool(COPY)
gap = (-2048,256,4096)
put(x=gap[0],y=gap[1],z=gap[2],count=3,turn=-90)
assert len(r.preview.rows)==6
before = state("array-preview")
with patch.object(r,"confirm",return_value=True):
    r.apply()
assert len(w.history)==4 and w.selection==("copy5","copy6"), w.statusBar().currentMessage()
for i in range(1,4):
    for j,k in enumerate(("relay","approach")):
        copy = w.scene["copy"+str(2*i-1+j)]
        assert xyz(copy)==tuple(v+i*d for v,d in zip(xyz(w.scene[k]),gap))
        assert copy["yaw"]==(-16384*i)%65536
assert tuple(r.number(k) for k in "xyz")==gap
batch = again("array")
w.undo(False)
assert w.selection==("relay","approach") and w.p==actor
w.undo(True)
assert w.p==batch
before=state()
for values in (dict(count=0),dict(count=4097),dict(count=3,x=145000),dict(count=2,x=0,y=0,z=0)):
    put(**values)
    assert not r.preview and state()==before
for layer in ("Scenery","Waypoints"):
    w.locked[layer]=True
    assert reason(w,COPY)
    w.locked[layer]=False
    w.visible[layer]=False
    assert reason(w,COPY)
    w.visible[layer]=True
original=w.selection
w.selection=("copy5","copy5")
assert "duplicate" in reason(w,COPY)
w.selection=original
w.set_tool("Select")
w.select_many(["relay","copy3","copy5"])
w.set_tool("Align")
assert r.preview
with patch.object(r,"confirm",return_value=True):
    r.apply()
assert len({w.scene[k]["x"] for k in w.selection})==1
w.undo(False)
r.choose("Space Z")
with patch.object(r,"confirm",return_value=True):
    r.apply()
assert w.scene["copy3"]["z"]==w.scene["relay"]["z"]+6144
w.undo(False)
r.choose("Match heading")
with patch.object(r,"confirm",return_value=True):
    r.apply()
assert len({w.scene[k]["yaw"] for k in w.selection})==1
w.undo(False)
assert w.p==batch
passed("Signed two-member array, heading wrap, displacement reuse, last-member rejection, locks, IDs, align, space, heading")
w.set_tool("Select")
w.select("relay")
w.duplicate_current()
assert len(w.history)==5 and w.selected=="copy7"
w.undo(False)
v.setFocus()
a.pump(4)
w.set_tool("Waypoint")
a.pump(5)
timing(v)
before=state("pre-failures")
put(x=4080000,z=4110000,name="Survey")
for target in ("placement.validate","placement.linked_assets","recovery.save"):
    with patch(target,side_effect=ValueError("injected failure")):
        r.apply()
        assert state()==before
bad = deepcopy(w.p)
bad["script"]+="\n  MissingCommand\n"
refused(lambda:compile_project(bad,a.home/"bad-build"))
assert state()==before
w.set_tool("Select")
v.setFocus()
a.pump(5)
def recorded():
    menu = QMenu()
    actions = {}
    r.context(v,QPointF(*a.centre(v)),menu,actions)
    return menu, next(f for action,f in actions.items() if action.text()=="Waypoint")
menu, add = recorded()
w.snap=8192
refused(add)
w.snap=2048
menu, add = recorded()
add()
assert len(w.history)==5 and w.tool=="Select" and w.selected=="point1"
w.undo(False)
w.set_tool("Waypoint")
w.commands["Repeat"].trigger()
assert not r.settings.repeat
put(x=4080000,z=4110000,name="Typed")
a.key(r.fields["x"],Qt.Key_Return)
assert w.tool=="Select" and w.scene["point1"]["name"]=="Typed"
w.undo(False)
w.commands["Repeat"].trigger()
w.set_tool("Waypoint")
before=state()
refused(lambda:r.point(w.views["front"],QPointF(12,12),2048))
refused(lambda:r.point(w.views["side"],QPointF(12,12),2048))
v3=w.perspective
a.pump(6)
refused(lambda:r.point(v3,QPointF(-1,0),2048))
v3.yaw+=.01
refused(lambda:r.point(v3,QPointF(*a.centre(v3)),2048))
v3.yaw-=.01
w.show_views("Four","3d")
v3.setFocus()
w.focus()
a.pump(8)
point = QPointF(*a.centre(v3))
w.place_y = r.number("y")
r.motion(v3,point)
assert r.preview, w.statusBar().currentMessage()
assert state()==before
r.motion(v3,point,release=True)
assert len(w.history)==5 and w.tool=="Waypoint",w.statusBar().currentMessage()
w.undo(False)
passed("Direct duplicate, failure injection, context revalidation, one shot, Repeat, typed Return, 3D plane and stale frame")
# Actual stationary release and cancellation. Wayland lacks an injected seat serial.
w.set_tool("Select")
w.show_views("Four","plan")
w.select("relay")
w.focus()
v.setFocus()
a.pump(6)
before=state()
def right(which):
    def choose(menu):
        if which:
            return next(item for item in menu.actions() if item.text()==which)
    def accept():
        menu=a.app.activePopupWidget()
        if which:
            menu.setActiveAction(choose(menu))
        a.key(menu,Qt.Key_Return if which else Qt.Key_Escape)
    def send():
        pt=a.centre(v)
        a.mouse(v,press,pt,a.R,a.R)
        a.mouse(v,release,pt,a.R)
    if a.app.platformName()=="wayland":
        class Menu(QMenu):
            def exec(self,pos):
                return choose(self)
        with patch("qt_camera_input.QMenu",Menu):
            send()
    else:
        QTimer.singleShot(150,accept)
        send()
right(None)
assert before==state()
right("Waypoint")
assert len(w.history)==5 and w.selected=="point1" and w.tool=="Select",w.statusBar().currentMessage()
w.undo(False)
w.select_many(["relay","approach"])
w.commands[COPY].trigger()
a.pump(5)
pt=a.centre(v)
a.mouse(v,move,pt)
assert r.preview
with patch.object(r,"confirm",return_value=True):
    a.click(v,pt)
assert len(w.history)==5 and w.selection==("copy7","copy8"), w.statusBar().currentMessage()
w.undo(False)
w.set_tool("Select")
w.select("fighter")
w.commands[COPY].trigger()
put(count=2,x=-2048)
assert r.preview.deployments==("copy7","copy8")
with patch.object(r,"confirm",return_value=True):
    r.apply()
assert w.p["script"].count("Appear copy7")==1 and w.p["script"].count("Appear copy8")==1
w.undo(False)
assert w.p==batch
# The last member is in bounds but the deployment table cannot fit.
put(count=256,x=1,y=0,z=0)
assert r.preview, w.statusBar().currentMessage()
with patch.object(r,"confirm",side_effect=AssertionError("invalid array reached review")):
    r.apply()
assert w.p==batch and len(w.history)==4 and "limit" in w.statusBar().currentMessage(),w.statusBar().currentMessage()
w.set_tool("Select")
w.select("relay")
w.set_tool("Measure")
v.setFocus()
a.pump()
before=state()
a.click(v,a.centre(v))
assert r.awaiting_end
w.show_views("Four","3d")
v3.setFocus()
w.focus()
a.pump(7)
a.click(v3,a.centre(v3))
assert not r.awaiting_end and r.measurement and state()==before,w.statusBar().currentMessage()
out["crossPane"]=r.info.text()
passed("Right release, menu dismissal, interactive copy, batch script budget, atomic deployments and cross-pane measurement")
close()

w=a.open_map("gate-watch")
w.regions_box.setCurrentIndex(1)
w.select_many(["relay","beacon"])
w.set_tool("Measure")
r=w.rapid
assert "ΔY +13000" in r.info.text() and "vertical" in r.info.text(),r.info.text()
out["vertical"]=r.info.text()
w.select("beacon")
w.set_tool("Move")
w.precision.fields["y"].setText("2048")
w.precision.apply()
w.select_many(["relay","beacon"])
w.set_tool("Measure")
assert "ΔY +15048" in r.info.text()
out["moved"]=r.info.text()
w.undo(False)
before=state()
put(ax=0,ay=0,az=0,bx=3000,by=12000,bz=4000)
assert "5,000.000" in r.info.text() and "13,000.000" in r.info.text()
assert "ΔY -12000" in measure((3000,12000,4000),(0,0,0))
assert "coincident" in measure((0,0,0),(0,0,0)) and state()==before
w.set_tool("Lamp")
w.show_views("Four","plan")
w.focus()
v=w.map
v.setFocus()
a.pump(6)
timing(v)
put(x=7377120,z=2448832,y=13000)
r.apply()
assert w.selected=="lamp1" and len(w.history)==1,w.statusBar().currentMessage()
assert w.scene["lamp1"]["colour"]==32767 and w.scene["lamp1"]["radius"]==16384
w.set_tool("Resize")
w.precision.fields["radius"].setText("32768")
w.precision.apply()
assert len(w.history)==2 and again("resized")["lamps"]["lamp1"]["radius"]==32768
w.undo(False)
assert w.scene["lamp1"]["radius"]==16384
w.undo(False)
assert w.selected=="beacon"
w.set_tool("Lamp")
for radius,colour in ((0,1),(65536,1),(10,-1),(10,32768)):
    put(radius=radius,colour=colour)
    assert not r.preview and not w.history
passed("Gate Watch exact measurement, Move Y, reversed and coincident endpoints, white lamp defaults, Resize and separate Undo")
close()

w=a.open_map("outer-beacon")
assert not w.commands["Lamp"].isEnabled()
assert destination(w,(0,0,0))=="Sector 1"
refused(lambda:destination(w,(8388607,0,0)))
w.set_tool("Waypoint")
put(x=0,y=0,z=32768)
w.rapid.apply()
assert len(w.history)==1 and w.p["version"]==2
passed("Outer beacon sector membership, out-of-range refusal and Lamp disabled")
close()

for game in ("gp1","gp2"):
    w=a.Studio(create(game,1,original=True))
    w.show()
    w.select(next(k for k,o in w.scene.items() if o.get("kind")=="actor" and w.shown(o)
                  and w.k.script[w.k.records[o["template"]]+9] not in (0,14)))
    w.rapid.sample()
    script = w.p["script"]
    w.rapid.apply()
    assert len(w.history)==1 and w.p["script"]==script and w.p["version"]==1,w.statusBar().currentMessage()
    close()
passed("Original GP1 and GP2 local actor placement without script synthesis")
a.dump("placement",out)

