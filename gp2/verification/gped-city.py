"""Exercise the City rail, native probes and reversible construction on private data."""
from copy import deepcopy
from hashlib import sha256
import importlib.util
import os
from pathlib import Path
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)

from PySide6.QtCore import Qt, QTimer
from PySide6.QtWidgets import QApplication, QDialogButtonBox, QSpinBox, QMessageBox
from PySide6.QtCore import QEvent
import build
from block_checks import draw, structure
from city_workshop import frame, world, matching_owners, seam, revision
from city_actions import FACES
from qt_blocks import guard_children
from construction import fresh, write, classic, recipe, prefab
from custom_maps import new_map
from project import load, save, validate


def reject(fn, reason):
    try:
        fn()
    except ValueError as exc:
        assert reason.lower() in str(exc).lower(), exc
        return
    raise AssertionError(reason)


def run(name):
    command = w.commands[name]
    assert command.isEnabled(), (name, command.property("reason"))
    command.trigger()
    a.pump(2)


def dialog(action, values, accept):
    seen = []
    def inspect():
        form = QApplication.activeModalWidget()
        try:
            for field, value in zip(form.findChildren(QSpinBox), values, strict=True):
                field.setValue(value)
            a.pump(2)
            seen.append((deepcopy(ui.motion), list(ui.outlines)))
            assert form.buttons.button(QDialogButtonBox.Ok).isEnabled()
        except Exception as exc:
            seen.append(exc)
            form.reject()
            return
        form.accept() if accept else form.reject()
    QTimer.singleShot(100, inspect)
    action()
    assert len(seen)==1 and type(seen[0])==tuple, seen
    return seen[0]


w = a.open_map("motorway-workshop")
w.show_views("Four","plan")
source = deepcopy(w.p)
out = {"revision":revision(w.p)}
scan_start=a.clock()
run("Block")
ui = w.construction
a.wait(lambda:ui.index is not None, 150)
out["open_catalogue_ms"]=a.elapsed(scan_start)
assert all(name in w.commands for variants in FACES.values() for name in variants)
ui.pick("0/27")
assert ui.design["source"]=="W-M1/36" and ui.height.value()==0
for k,n,base in (("0/19",28,16),("0/27",36,0),("0/35",44,0),("0/43",52,16)):
    assert recipe(w.p,k)["source"]==f"W-M1/{n}" and w.p["cells"][k][1:]==[0,base]
assert any("Floor step" in flags for _,_,_,flags in seam(w.p,"0/27",0)[2])
ui.brush()
assert ui.pending and ui.ghost and w.p==source
ui.keyboard("Esc")
assert w.p==source and not w.history
run("Inspect seams")
probes = []
for side in range(4):
    ui.edge.setCurrentIndex(side)
    rows = [ui.samples.topLevelItem(i) for i in range(ui.samples.topLevelItemCount())]
    assert len(rows)==6 and ui.section.topLevelItemCount()==8, ui.summary.text()
    if side==0:
        rows[0].setSelected(True)
        run("Probe chosen lanes")
        assert [it.text(3) for it in rows]==["clear"]+["Untested"]*5
    ui.probe_selected(True)
    assert all(it.text(3)=="clear" for it in rows)
    assert {int(it.text(2)) for it in rows}==({0} if side%2 else {32768})
    assert {it.text(0).split()[-1] for it in rows}=={"in","out"}
    probes.extend([[side,*[it.text(i) for i in range(4)]] for it in rows])
    print("Edge",side,ui.summary.text(),flush=True)
out["samples"] = probes
ui.pick("0/27",extend=True)
assert not ui.samples.topLevelItemCount() and ui.report_revision is None and not ui.key
ui.pick("0/27")
ui.edge.setCurrentIndex(1)
start=a.clock()
ui.find_fits()
a.pump(2)
out["find_fits_ms"]=a.elapsed(start)
assert ui.key=="0/28" and ui.tabs.currentIndex()==0
choices = {pose for group in ui.rows for pose,desc in group}
print("Anchors", [(k,s,t,h) for k,s,t,h,_ in ui.anchors], "fits",len(choices))
assert ("W-M1/37",0,0) in choices and ("W-M1/40",0,0) not in choices
out["strict_fits"]=len(choices)
ui.fit_filter.setCurrentText("Lanes")
choices = {pose for group in ui.rows for pose,desc in group}
print("Lane matches",len(choices),ui.info.text())
assert ("W-M1/37",0,0) in choices and ("W-M1/40",0,0) not in choices, ui.info.text()
out["fits"] = len(choices)
ui.clear()
ui.scope.setCurrentText("All")
ui.design=fresh("W-M1/40")
ui.pending=True
ui.set_pose(0,0)
ui.show_design()
assert ui.conflicts and "Occupied" in ui.info.text(), ui.info.text()
reject(ui.apply,"Occupied")
ui.open_seams()
ui.edge.setCurrentIndex(3)
assert "Lane ends" in ui.summary.text() and "Preview" in ui.summary.text()
ui.keyboard("Esc")
assert w.p==source and not w.history and ui.design["source"]=="W-M1/37"
ui.brush()
ui.turn.setCurrentIndex(1)
run("Select")
assert not ui.pending and ui.turn.currentIndex()==0 and w.p==source
run("Block")
print("Candidate filter, occupied preview and cancel passed")
ui.pick("0/35",inside=True)
ui.filter.setText("5832")
left,right="m/8/part/0","m/9/part/0"
assert {ui.parts.topLevelItem(i).text(0) for i in range(ui.parts.topLevelItemCount())}=={left,right}
ui.mark([left])
w.map.setFocus()
a.key(w.map,Qt.Key_Period,Qt.AltModifier)
assert ui.selected()==[right], ui.selected()
a.key(w.map,Qt.Key_Comma,Qt.AltModifier)
assert ui.selected()==[left]
# Two different models at a common origin take precedence over a remote copy.
near={"p":dict(kind="part",pose=[0,0,0,0],source="A"),"q":dict(kind="part",pose=[0,0,0,1],source="B"),
      "r":dict(kind="part",pose=[1,0,0,0],source="A")}
assert matching_owners(near,"p")==matching_owners(near,"q")==["p","q"]
old=deepcopy(ui.records)
motion,_=dialog(ui.transform,[128,0,0,0],False)
assert w.p==source and not w.history
dialog(ui.transform,[128,0,0,0],True)
assert len(w.history)==1 and ui.records[right]==old[right]
assert ui.records[left]["x"]==old[left]["x"]+128
assert world(frame(w.p,ui.key),ui.records[left]["pose"])==motion[0][2]
w.undo(False)
assert w.p==source
w.undo(True)
assert ui.records[left]["x"]==old[left]["x"]+128
edited=deepcopy(w.p)
run("Block")
dialog(ui.move_cells,[0,0,1],True)
assert len(w.history)==2
assert recipe(w.p,"0/35")==recipe(edited,"0/35")
ui.pick("0/35",inside=True)
ui.mark([left])
origin=frame(w.p,ui.key)
before=world(origin,ui.records[left]["pose"])
ui.shift(128,0,0,axes="World")
after=world(origin,ui.records[left]["pose"])
assert after==(before[0]+128,*before[1:]) and ui.records[right]==old[right]
out["owner"] = [left,right,before,after]
print("Both 5832 owners, dialog, cancel, rotation and world inverse passed")
file=a.home/"modified.gped"
save(file,w.p)
assert load(file)==w.p and w.check()
reject(lambda:classic(w.p),"combined terrain linker")
for _ in range(3):w.undo(False)
assert w.p==source
run("Within one block (8 × 8)")
ui.pick("0/41")
w.show_views("Single","plan")
plan=w.map
w.activate("plan")
plan.setFocus()
a.pump(4)
plan.cx,_,plan.cz,_=frame(w.p,"0/41")
plan.pending_fit=False
plan.zoom=.002
plan.update()
a.pump(3)
# Pointer to indicator paint, measured separately from authored placement.
ui.x.setValue(0)
ui.y.setValue(4)
ui.pin()
out["road_ms"]=[]
for x in list(range(1,8))*10:
    xyz=world(frame(w.p,"0/41"),(x*16384-57344,0,57344-4*16384,0))
    pos=plan.screen(xyz[0],xyz[2])
    start=a.clock()
    a.mouse(plan,QEvent.MouseMove,pos)
    a.pump(2)
    out["road_ms"].append(a.elapsed(start))
    assert len(ui.road_guides)==x+1 and ui.hover_square==(x,4)
ui.keyboard("Esc")
assert w.p==source and not w.history
for x,y in [(0,4),(3,4),(3,7)]:
    xyz=world(frame(w.p,"0/41"),(x*16384-57344,0,57344-y*16384,0))
    point=plan.screen(xyz[0],xyz[2])
    a.mouse(plan,QEvent.MouseMove,point)
    a.pump(2)
    assert ui.hover_square==(x,y),ui.hover_square
    a.click(plan,point)
    a.pump(2)
    assert ui.path[-1]==(x,y)
assert len(ui.road_guides)==7 and any(row[2] for row in ui.road_guides.values())
a.key(plan, Qt.Key_Return)
a.key(plan, Qt.Key_Return)
assert ui.pending and ui.stroke_token and w.p==source
reject(lambda:ui.retarget("0/42"),"8 × 8")
ui.keyboard("Backspace")
reject(ui.accept_stroke,"Preview")
assert len(ui.path)==2 and w.p==source
ui.pin()
ui.stroke_preview()
ui.accept_stroke()
assert len(w.history)==1 and w.p!=source
w.undo(False)
assert w.p==source
reject(lambda:draw(fresh("Flat/0"),[(1,1),(1,3),(1,2)],"Road"),"revisit")
reject(lambda:structure(fresh("Flat/0"),[(0,1),(8,1)],"Deck"),"leaves")
locked=fresh("Flat/0")
locked["patches"]["m/0"]=dict(locked=True)
reject(lambda:draw(locked,[(0,0),(0,1)],"Road"),"locked")
changed=fresh("Flat/0")
changed["patches"]["f/0/0"]=dict(floor=128)
reject(lambda:guard_children(changed,"m/0"),"local child")
reject(lambda:structure(changed,[(0,0),(7,0)],"Deck"),"children")
run("Raise")
ui.path=[(1,1)]
ui.stroke_preview()
ui.amount.setValue(4096)
reject(ui.accept_stroke,"Preview")
ui.keyboard("Esc")
run("Prefab")
assert ui.scope.currentText()=="My Prefabs" and w.p==source
run("Block")
ui.pick("0/27")
assert w.change(lambda p:write(p,"0/28",fresh("W-M1/40"),replace=True))
ui.revise({"closure/E":dict(reason="Workshop")})
ui.joins()
problem=next(w.problems.item(i) for i in range(w.problems.count()) if "0/27 E" in w.problems.item(i).text())
w.goto_problem(problem)
assert ui.tabs.currentIndex()==3 and ui.key=="0/27" and ui.edge.currentIndex()==1
assert "Lane ends" in ui.summary.text() and "Workshop" in ui.summary.text(),ui.summary.text()
ui.probe_selected(True)
out["mismatch"]=[ui.samples.topLevelItem(i).text(3) for i in range(6)]
assert out["mismatch"].count("lane ends")==3
w.undo(False)
w.undo(False)
assert w.p==source
print("Road, Paint, Prefab, mismatch, note and Problems jump passed")
q=new_map()
assert q["version"]==2
p=deepcopy(q)
write(p,"0/7",fresh("W-M1/36"),1,8)
assert p["version"]==3 and classic(p)["cells"]["0/7"]==[36,1,8]
save(a.home/"classic.gped",classic(p))
assert load(a.home/"classic.gped")==classic(p)
pin=prefab(fresh("W-M1/36"),"Pinned")
write(p,"0/8",pin["recipe"],link=pin)
broken=deepcopy(p)
broken["blocks"]["0/8"]["link"]["recipe"]["source"]="W-M1/37"
reject(lambda:validate(broken),"checksum")
reject(lambda:classic(p),"Unlink")
old_player=Path(os.environ["GPED_OLDER_PLAYER"])
out["old_player_sha256"]=sha256(old_player.read_bytes()).hexdigest()
with patch("media.CUSTOM_BINARY",old_player):
    reject(lambda:build.compile_project(p,a.home/"refused"),"GPed Custom Player")
assert not (a.home/"refused").exists()
print("Classic copy, pin integrity, older player refusal passed")
assert not any(v.drawing_error for k,v in w.views.items() if k!="3d")
# Use a second tab so the supplied example stays entirely untouched.
v2=a.home/"before.gped"
save(v2,q)
w.add_document(q,v2)
run("Block")
ui=w.construction
ui.pick("0/7")
ui.design=fresh("W-M1/36")
ui.pending=True
ui.set_pose(0,0)
ui.show_design()
assert ui.reviewed_map()["version"]==3 and w.p["version"]==2
ui.keyboard("Esc")
assert w.p==q and not w.history
ui.design=fresh("W-M1/36")
ui.pending=True
ui.show_design()
ui.apply()
assert w.p["version"]==3 and len(w.history)==1
v3=a.home/"after.gped"
with patch("qt_studio.QFileDialog.getSaveFileName",return_value=(str(v3),"")) as ask:
    assert w.save_map() and ask.called
assert load(v2)==q and load(v3)==w.p
v2_copy=a.home/"compatible.gped"
with patch("qt_blocks.QFileDialog.getSaveFileName",return_value=(str(v2_copy),"")):
    ui.save_classic()
assert load(v2_copy)==classic(w.p) and load(v3)==w.p
edited=deepcopy(w.p)
def fail_build(k,p,changes,stage,*_):
    (stage/"partial").write_bytes(b"unfinished")
    raise InterruptedError()
with patch("build.compile_gp2",side_effect=fail_build):
    try:build.compile_project(w.p,a.home/"interrupted")
    except InterruptedError:pass
    else:raise AssertionError("Expected interrupted build")
assert not (a.home/"interrupted").exists() and load(v3)==w.p==edited
w.undo(False)
assert w.p==q
w.undo(True)
assert w.p==edited
w.undo(False)
ui.pick("0/7")
ui.revise({"add/light":dict(kind="light",x=0,y=0,z=0,colour=31744,radius=16384)})
ui.pick("0/7",inside=True)
ui.mark(["add/light"])
reject(lambda:ui.shift(1,0,0,axes="Parent"),"128")
assert len(w.history)==1
ui.shift(128,0,0,axes="Parent")
assert ui.records["add/light"]["x"]==128
w.undo(False)
w.undo(False)
assert w.p==q
run("Kit pavement")
cx,_,cz,_=frame(w.p,"0/7")
w.fine=2
w.place(cx,cz)
assert w.p["version"]==2 and w.p["details"]["0/7"]
run("Kit block")
previous=deepcopy(w.p)
with patch("qt_city.QMessageBox.exec",return_value=QMessageBox.No) as ask:
    w.place(cx,cz)
    assert ask.called and w.p==previous
with patch("qt_city.QMessageBox.exec",return_value=QMessageBox.Yes):
    w.place(cx,cz)
assert "0/7" not in w.p["details"] and w.p["version"]==2
w.undo(False)
assert w.p==previous
w.undo(False)
assert w.p==q
w.saved=deepcopy(q)
print("v2 draft, Save As, classic copy, interrupted build, undo, lights and kit protection passed")
out["v2_and_undo"]=True
# Exercise the rail and flyouts independently of physical display acceptance.
w.show_views("Single","plan")
rows=[]
for theme in ("Graphite","System"):
    for scale in ("Auto","100","125","150","175","200"):
        w.prefs.setValue("appearance",theme)
        w.prefs.setValue("scale",scale)
        w.apply_style()
        for width,height in ((520,375),(1024,700),(1366,768),(1920,1080)):
            w.resize(width,height)
            w.default_layout()
            ui.resize(min(550,width-40),min(820,height-60))
            for name,variants in FACES.items():
                run(name)
                face=w.faces[name]
                assert not a.short(face) and face.accessibleName()==name, (theme,scale,width,name)
                assert face.defaultAction().isChecked(),(name,w.scope,ui.mode)
                menu=face.menu()
                menu.aboutToShow.emit()
                assert [a.text() for a in menu.actions() if not a.isSeparator()]==list(variants)
                rows.append([theme,scale,width,name,w.width(),w.height(),ui.width(),ui.size().height()])
            if width==520 and scale=="200":
                ui.open_seams()
                a.pump(3)
                a.screenshot(ui,"city-"+theme)
assert len(rows)==240 and not w.history and w.p==q
out["layouts"]=rows
print("240 City rail and flyout cases passed")
a.dump("city",out)
w.close()
a.pump()

