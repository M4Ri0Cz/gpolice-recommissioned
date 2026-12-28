"""Isolated City catalogue, preview, recovery and placement checks."""
from collections import Counter
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import json
import os
import runpy
import sys
import time
import types
from unittest.mock import patch
from PySide6.QtCore import Qt
from PySide6.QtWidgets import QMessageBox
from construction import recipe
from project import save, load
from block_library import Index, digest, library
from city_catalogue import Catalogue, UNKNOWN
from city_sets_v1 import DESIGNS
from city_fits import match

a=types.SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("gped-tools.py")),run_name="audit"))
(a.home/"shots").mkdir(exist_ok=True)
w=a.open_map("motorway-workshop")
w.show_views("Four","plan")
p=deepcopy(w.p)
w.commands["Block"].trigger()
u=w.construction
assert u.isFloating()
u.resize(1110,780)
a.wait(lambda:u.index,180)
idx=u.index
c=idx.city
assert len(idx.rows)==14193 and not (idx.errors or c.failure)
assert len(u.rows)==6956
all_refs={ref for ref,row in idx.rows.items() if row[2]}
assert {pose[0] for group in u.rows for pose,_ in group}==all_refs|{"Flat/0"}
assert set(DESIGNS)=={idx.rows[r][0] for r in all_refs}
assert all(r in idx.groups[v[0]] for r,v in idx.rows.items())
assert all(c.maps[where][2][j]==(int(r.split("/")[1]),4*y+t)
           for r,l in c.regions.items() for where,j,t,y in l)
assert sum(map(len,c.regions.values()))==sum(len(row[2]) for row in c.maps.values())
counts=dict(sources=len(idx.fingerprints),districts=len(c.maps),uses=sum(map(len,c.regions.values())),
            media=sha256(json.dumps(idx.fingerprints,sort_keys=True).encode()).hexdigest(),
            sets=Counter(r[1][0] for r in DESIGNS.values()),status=Counter(r[-1] for r in DESIGNS.values()),
            unresolved=[r for r in sorted(all_refs) if c.cards[r][-1]=="unclassified"])
for game in ("P","W"):
    game_refs=[r for r in all_refs if r.startswith(game)]
    counts[game]=[len(game_refs),len({idx.rows[r][0] for r in game_refs})]
print(counts)
a.dump("coverage",counts)
assert len(c.groups["covered-m2"])>=3
assert c.cards["P-M17/127"][0]=="Twin domes and silos"
assert len(c.around("P-M17/127",0))>=4
u.pick("0/49")
def refresh(q):
    u.query.setText(q)
    u.delay.stop()
    u.refresh()
def choose(r):
    for n in range(u.grid.count()):
        it=u.grid.item(n)
        if it.data(Qt.UserRole)[0]==r:
            u.grid.setCurrentItem(it)
            assert u.current_ref==r and u.design["source"]==r,u.info.text()
            return it
    raise AssertionError(r)
def shot(name):
    a.pump(5)
    a.screenshot(u,"shots/"+name)
def wait_image(it):
    request=u.grid.request(u.grid.indexFromItem(it))
    a.wait(lambda:request in u.grid.memory or request in u.grid.failures,30)
    assert request in u.grid.memory,request
    return u.grid.memory[request].toImage()
u.navigate(u.panes["family","High-rise centre"])
refresh("P-S1/")
it=choose("P-S1/24")
before=wait_image(it)
a.wait(lambda:not u.grid.task and not u.grid.pulse.isActive(),35)
assert u.viewer.subject and not u.viewer.failure
shot("towers")
u.grid.setFocus()
previous_row=u.grid.currentRow()
a.key(u.grid,Qt.Key_Right)
assert u.grid.currentRow()==previous_row+1 and u.design["source"]==u.grid.currentItem().data(Qt.UserRole)[0]
a.key(u.grid,Qt.Key_Left)
assert u.grid.currentItem()==it and u.design["source"]=="P-S1/24"
old_yaw=u.viewer.yaw
u.viewer.drag=(1,0.,0.)
u.viewer.move_pointer(25.,10.)
u.viewer.drag=None
assert u.viewer.yaw!=old_yaw and not w.history
u.viewer.reset_view()
u.size_cards(18)
assert u.pref("size",0)==u.grid.side
u.size_cards(-18)
u.display.setCurrentIndex(1)
assert before!=wait_image(it)
u.display.setCurrentIndex(2)
assert u.grid.compact
u.display.setCurrentIndex(3)
assert u.tree.isVisible() and u.tree.currentItem().data(0,Qt.UserRole)[0]=="P-S1/24"
u.display.setCurrentIndex(0)
u.viewer.magnify(1)
u.focus_preview()
assert u.viewer.zoom==1.
u.rotate(1)
u.height.setValue(2)
assert it.data(Qt.UserRole)==("P-S1/24",1,2) and u.ghost[1:3]==(1,2)
assert w.p==p and not w.history
u.star_button.click()
assert "P-S1/24" in u.refs("stars")
u.reset_filters.click()
u.fav_filter.click()
assert len(u.rows)==1
u.reset_filters.click()
u.dismiss()
u.source.setCurrentText("W-M2")
assert u.region.count()>1
u.region.setCurrentIndex(1)
u.sort.setCurrentIndex(2)
assert sum(map(len,u.rows))==sum(bool(idx.rows[f"W-M2/{slot}"][2]) for slot,_ in c.maps["W-M2",1][2])
u.sort.setCurrentIndex(0)
u.reset_filters.click()
for i in (1,2,0,0):u.pad[i].click()
assert u.exits.text()=="E S -N",u.exits.text()
u.more.setChecked(True)
u.delay.stop()
u.refresh()
assert len(u.rows)>0
shot("compass")
u.chip_box.itemAt(0).widget().click()
assert not u.exits.text()
u.more.setChecked(False)
u.reset_filters.click()
u.empty.setChecked(True)
u.every.setChecked(True)
assert len(u.rows)==14194
u.reset_filters.click()
u.scope.setCurrentText("Unavailable")
assert not u.rows and "available" in u.no_results.text()
u.reset_filters.click()
assert counts["status"]=={"confirmed":6955} and not counts["unresolved"]
assert len({idx.rows[r][0] for r in c.featured})==37
assert "Unclassified" not in c.sets
reviewed=runpy.run_path(str(Path(__file__).with_name("gped-city-sets.py")))["visual_review"]()
assert set(reviewed)==set(DESIGNS)
for key,(sets,title,example) in reviewed.items():
    if example!="-":assert example in c.featured and idx.rows[example][0]==key
    card=DESIGNS[key]
    assert card[0].split(" · ")[0]==title and tuple(sets)==card[1][:len(sets)]
refresh("confirmed")
assert len(u.rows)==6955 and u.count.text().startswith("6,955 designs")
refresh("W-B4/89")
assert u.count.text()=="1 design · 1 choice"
assert c.cards["W-B4/89"][0]=="Perforated deck over orange floor"
refresh("zzzz-no-such-block")
assert not u.rows and u.no_results.isVisible()
shot("empty")
u.reset_filters.click()
assert len(u.rows)==6956 and not u.exits.text()
u.pick("0/27")
u.compatible.setChecked(True)
assert not u.rows  # Existing step at the northern edge, no single all-edge pose.
u.pick("0/36")
ok=match([(r,s,t,h,e or idx.rows[r][-1]) for r,s,t,h,e in u.anchors])
assert u.rows and all(ok(idx.rows[r][-1],t,h) for group in u.rows for (r,t,h),_ in group)
u.prefer.setChecked(True)
assert all(ok(idx.rows[r][-1],t,h) for group in u.rows for (r,t,h),_ in group)
u.reset_filters.click()
u.pick("0/27")
refresh("P-M17/127")
choose("P-M17/127")
assert u.replace.isVisible() and not u.use.isVisible()
with patch.object(QMessageBox,"question",return_value=QMessageBox.No) as ask:
    u.replace.click()
    assert ask.called and p==w.p
u.dismiss()
u.pick("0/49")
u.reset_filters.click()
n=next(i for i in range(u.grid.count()) if u.tree.topLevelItem(i).childCount())
u.grid.setCurrentRow(n)
u.pick_variant(1)
ref=u.tree.topLevelItem(n).child(0).data(0,Qt.UserRole)[0]
assert u.grid.currentItem().data(Qt.UserRole)[0]==u.design["source"]==ref
u.rotate(1)
u.height.setValue(1)
u.refresh()
assert u.grid.currentItem().data(Qt.UserRole)==(ref,1,1)
with patch.object(QMessageBox,"question",return_value=QMessageBox.Yes):
    u.use.click()
assert w.p!=p and recipe(w.p,"0/49")["source"]==ref,w.statusBar().currentMessage()
assert w.p["cells"]["0/49"][1:]==[1,1]
path=a.home/"exact-variant.gped"
save(path,w.p)
saved=deepcopy(w.p)
w.undo(False)
assert w.p==p
w.undo(True)
assert saved==w.p
w.undo(False)
assert w.p==p and not w.history
with patch.dict(os.environ,XDG_CACHE_HOME=str(a.home/"clean-recipient")):
    assert load(path)==saved
print("Views, compass, styles, placement, exact origins, cancellation, reload and history passed",ref)
u.reset_filters.click()
u.activate_task(1)
shot("contents")
u.activate_task(2)
shot("build")
u.activate_task(3)
shot("roads")
u.activate_task(0)
u.showMaximized()
shot("maximised")
u.showNormal()
u.setFloating(False)
w.resize(1366,768)
w.resizeDocks([u],[360],Qt.Horizontal)
w.resizeDocks([u],[465],Qt.Vertical)
shot("laptop")
w.commands["Terrain blocks"].trigger()
u.grid.setCurrentRow(1)
u.rotate(1)
assert w.p==p and not u.pending and not u.ghost and u.current_ref in idx.rows
u.hide()
a.pump()
assert not u.grid.task
print("Browser-only turn, dock, maximised and task switches passed")
live=w.perspective.live
assert not live.enabled
w.show_views("Single","3d")
live.choose(True)
a.wait(lambda:live.error or live.valid(),100)
assert live.valid(),live.error
a.screenshot(w,"shots/native")
live.choose(False)
assert not live.enabled and w.p==p
print("Editor → Native → Editor passed")
w.close()
a.pump()
assert Index().build(cancel=lambda:True) is None
name="W-M2"
with patch("block_library.sources",return_value=[name]),patch.dict(os.environ,XDG_CACHE_HOME=str(a.home/"faults")):
    expected=Index().build(cache=False)
    file=a.home/"faults/gped/blocks-5"/(digest(library(name))+".json")
    file.parent.mkdir(parents=True,exist_ok=True)
    file.write_text("{broken")
    assert Index().build().rows==expected.rows
    raw=file.read_bytes()
    file.write_bytes(raw.replace(expected.fingerprints[name].encode(),b"stale"))
    assert Index().build().rows==expected.rows and file.read_bytes()==raw
    with patch("block_library.library",side_effect=FileNotFoundError("missing")):
        assert name in Index().build().errors
    with patch.dict(sys.modules,city_sets_v1=None):
        fallback=Catalogue(expected)
        assert fallback.failure and fallback.cards["W-M2/79"]==UNKNOWN
    with patch.dict(DESIGNS,{expected.rows["W-M2/79"][0]:["bad"]}):
        assert Catalogue(expected).cards["W-M2/79"]==UNKNOWN
print("Missing, corrupt, stale and cancelled catalogue checks passed")
