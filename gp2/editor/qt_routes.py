"""Route mode in Extend. A transient drawing never owns the project."""
from collections import OrderedDict
from copy import deepcopy
from queue import SimpleQueue
from threading import Event
import json
import re
from PySide6.QtCore import QEvent, QObject, QTimer, QSignalBlocker
from PySide6.QtWidgets import QApplication, QMessageBox
from road_routes import failure_priority
from block_link import preview
from city_workshop import frame
from construction import grid_key, position, recipe, snapshot
from street_fit import place
from qt_common import combo, label
from qt_results import dependencies, digest
from road_routes import CHECKER, MODES, checker_stamp, approach, elbow, entire, footprint, solve


class Routes(QObject):
    def __init__(self, street, choices, single_hint):
        super().__init__(street)
        self.street, self.ui, self.h = street, street.ui, street.h
        self.automatic=False
        self.fitted=False
        self.snap_note=""
        self.waiting=None
        self.placement=QTimer(self)
        self.placement.setSingleShot(True)
        self.placement.timeout.connect(self.finish_drop)
        self.active=False
        self.pins=[]
        self.cells={}
        self.hover=None
        self.cache=OrderedDict()
        self.options=[]
        self.failures=[]
        self.job=self.cancel=self.current=self.subject=self.stamp=None
        self.timer=QTimer(self)
        self.timer.timeout.connect(self.poll)
        self.delay=QTimer(self)
        self.delay.setSingleShot(True)
        self.delay.timeout.connect(self.submit)
        self.watch=QTimer(self)
        self.watch.timeout.connect(self.review)
        self.mode=combo(MODES)
        self.mode.setAccessibleName("Route type")
        self.mode.setToolTip("Street for bends and junctions · Motorway for broad roads · Raised crossing adds two ramps")
        self.mode.currentIndexChanged.connect(self.changed)
        self.choice=combo([])
        self.choice.setAccessibleName("Checked route alternatives")
        self.choice.setToolTip("Compare tested layouts for these pins")
        self.choice.currentIndexChanged.connect(self.choose)
        self.back=self.ui.cmd("Remove pin",self.pop)
        self.back.setToolTip("Backspace · remove the last pin")
        self.cell=self.ui.cmd("Pin by number…",self.numeric)
        self.cell.setToolTip("Type a block number in this dome")
        self.detail=self.ui.cmd("Details…",self.report)
        self.gate=self.ui.cmd("To gate",self.to_gate)
        self.gate.setToolTip("Pin the last block before a single aligned gate · fly the gap in Play")
        for widget in (self.gate,self.cell,self.detail,self.back):
            widget.setAccessibleName(widget.text())
        self.note=label("+ new   ·   = kept   ·   ? checking   ·   × blocked   ·   L lower   ·   U upper")
        self.route_controls = (self.mode, self.cell, self.back, self.choice, self.gate, self.detail, self.note)
        for widget in self.route_controls:
            choices.addWidget(widget)
        self.single=[street.list,street.more.parentWidget(),single_hint]
        self.display(False)
        self.street.view.frameSwapped.connect(self.presented)

    def display(self,on):
        self.active=on
        self.ui.breadcrumb.setVisible(not on)
        for control in self.single:
            control.setVisible(not on)
        for control in self.route_controls:
            control.setVisible(on)
        for button in self.street.buttons:
            button.setEnabled(not on)
        self.street.accept.setText("Build route" if on else "Place block")
        self.street.view.setMinimumHeight(190 if on else 118)

    def start(self):
        if self.active:
            return
        if self.ui.pending or self.ui.path:
            raise ValueError("Finish or cancel the current stroke or placement first")
        self.h.perspective.inspection.stop()
        self.h.set_scope("Cells")
        self.street.stop()
        self.ui.tabs.setCurrentIndex(self.street.tab)
        self.ui.browsing=False
        self.ui.mode="Road"
        self.ui.hover.stop()
        self.display(True)
        self.changed()
        self.h.notice("Drag in Plan or click a start, then drag · release to place · Esc cancels")
        self.h.update_commands()

    def drop(self,pins,checked,note):
        if not self.active:
            self.mode.setCurrentText("Street")
            self.start()
        self.pins=list(pins)
        self.fitted=self.mode.currentText()=="Street"
        self.snap_note=note
        self.changed(checked=checked)
        if self.fitted and not self.failures:
            self.arm(checked)

    def arm(self,checked=None):
        self.drag_preview=checked["poses"].copy() if checked else None
        self.automatic=True
        QApplication.instance().installEventFilter(self)
        if not self.stamp:
            self.waiting=self.drawing()
            self.h.notice("Reading libraries · Esc cancels placement")
        else:
            self.h.notice(self.snap_note+"Checking road · Esc cancels")
            self.schedule_drop()

    def drawing(self):
        h=self.h
        return (id(h.documents[h.current]),id(h.p),digest(h.p),h.region_id,h.scope,
                tuple(self.pins),self.mode.currentText(),self.fitted)

    def libraries_ready(self):
        resume=self.automatic and self.waiting==self.drawing()
        self.changed()
        if resume and self.stamp and not self.failures:
            self.arm()

    def disarm(self):
        if self.automatic:
            self.automatic=False
            self.waiting=None
            self.drag_preview=None
            self.placement.stop()
            QApplication.instance().removeEventFilter(self)

    def eventFilter(self,obj,event):
        if self.automatic and event.type() in (QEvent.MouseButtonPress,QEvent.KeyPress,QEvent.Wheel,
                QEvent.ApplicationDeactivate,QEvent.WindowDeactivate):
            self.disarm()
            self.h.notice("Automatic placement stopped · review before pressing Enter")
        return False

    def schedule_drop(self):
        if (self.automatic and self.current and not self.job and
                self.street.accept.isEnabled() and not self.placement.isActive()):
            # Show the checked pose before handing one transaction to history.
            self.placement.start(100)

    def finish_drop(self):
        if not self.automatic:
            return
        preview=self.drag_preview
        self.disarm()
        if not self.review() or not self.current:
            return
        if (self.mode.currentText()!="Street" or not self.h.map.isVisible()
                or (preview is not None and self.current["poses"]!=preview)):
            self.h.notice("Review the checked layout and press Enter to place")
            return
        self.h.invoke(lambda:self.commit(repeat=True))

    def reset(self):
        self.disarm()
        self.delay.stop()
        self.timer.stop()
        self.watch.stop()
        if self.cancel:
            self.cancel.set()
            self.job.cancel()
        self.job=self.cancel=self.stamp=self.current=self.subject=None
        self.options=[]
        self.failures=[]
        self.cells={}
        self.hover=None
        self.street.accept.setEnabled(False)
        self.choice.clear()
        self.street.view.set_model()
        if self.ui.ghosts:
            self.ui.ghosts={}
            self.ui.ghost=None
            self.h.redraw()
        else:
            self.street.guides()

    def stop(self):
        if self.active:
            self.reset()
            self.pins=[]
            self.manual()
            self.display(False)
            self.ui.mode="Block"

    def manual(self):
        self.fitted=False
        self.snap_note=""

    def pin(self,key):
        if self.fitted and self.failures and not self.current:
            self.pins=[]
        if len(self.pins)>=64:
            raise ValueError("Apply this route or remove a pin first")
        if self.pins and key==self.pins[-1]:
            return
        position(self.h.p,key)
        self.manual()
        self.pins.append(key)
        self.changed()
        if len(self.pins)==1 and self.mode.currentText()=="Street":
            self.h.notice("Start "+key+" · drag to connect or click another pin · Esc cancels")

    def numeric(self):
        from PySide6.QtWidgets import QInputDialog
        h=self.h
        d=h.p["districts"][h.region_id]
        value,ok=QInputDialog.getInt(self.ui,"Pin route","Block in dome "+str(h.region_id),0,
                                     0,d["columns"]*d["rows"]-1)
        if ok and self.active:
            self.pin(f"{h.region_id}/{value}")

    def to_gate(self):
        if not self.pins:
            return
        try:
            key,_=approach(self.h.p,self.pins[-1])
        except ValueError as exc:
            self.h.notice(str(exc))
            return
        if key==self.pins[-1]:
            self.h.notice("Already at the approach · fly the remaining gap in F5")
        else:
            self.pin(key)

    def pop(self):
        if self.pins:
            self.manual()
            self.pins.pop()
            self.changed()

    def rotate(self,delta):
        if len(self.pins)<2:
            return
        p=self.h.p
        region,x,y=position(p,self.pins[0])
        result=[]
        try:
            for k in self.pins:
                _,a,b=position(p,k)
                result.append(grid_key(p,region,x-delta*(b-y),y+delta*(a-x)))
        except ValueError:
            self.h.notice("Turn would leave the dome · move the first pin or turn the other way")
            return
        self.manual()
        self.pins=result
        self.changed()

    def context(self):
        h=self.h
        if (not self.active or self.ui.tabs.currentIndex()!=self.street.tab or h.scope!="Cells"
            or not self.ui.isVisible() or h.running or h.process or h.locked["Terrain"] or not h.visible["Terrain"]
            or h.script.document().isModified() or h.perspective.inspection.active or self.ui.pending
            or self.ui.path or self.ui.mode!="Road" or position(h.p,self.pins[0])[0]!=h.region_id):
            raise ValueError("Route changed · check Terrain, draft and editing scope")
        if not self.ui.index or self.ui.index.errors:
            raise ValueError("Check the block libraries before drawing")
        deps=dependencies()
        if deps!=h.results.initial_deps:
            raise ValueError("Game libraries changed · reopen GPed")
        if not CHECKER.is_file():
            raise ValueError("Install the native route checker or use Within one block (8 × 8)")
        return (self.drawing(),id(self.ui.index),tuple(self.ui.index.fingerprints.items()),
                deps,checker_stamp())

    def review(self):
        if not self.active or not self.stamp:
            return False
        try:
            if self.stamp==self.context():
                return True
        except (ValueError,KeyError,IndexError,OSError):
            pass
        self.street.stop("Map or tools changed · start Route again")
        return False

    def changed(self,*_,checked=None):
        if not self.active:
            return
        if _:
            self.manual()
        self.reset()
        self.back.setEnabled(bool(self.pins))
        self.gate.setEnabled(bool(self.pins and self.h.p["districts"][self.h.region_id]["portals"]))
        self.choice.setEnabled(False)
        self.street.heading.setText("Route   "+" → ".join(self.pins) if self.pins else
                                    "Route · drag in Plan or click pins")
        mode=self.mode.currentText()
        hint={"Street":"Drag from a road or open ground · amber checks, green fits · Esc cancels.",
              "Motorway":"Six lanes · pin a straight run. Use Street for turns.",
              "Raised crossing":"Pin 5, 7 or more odd blocks in line. The middle needs room on both sides.",
              "Upper deck":"Straight at +32,768 · continue an open deck or leave room for approaches."}
        self.street.status.setText(hint[mode])
        self.h.update_commands()
        self.street.guides()
        if not self.pins:
            self.street.pane.verticalScrollBar().setValue(0)
        if len(self.pins)<2:
            return
        try:
            self.cells=footprint(self.h.p,self.pins,mode)
            if not self.ui.index:
                self.street.status.setText("Reading block libraries…")
                return
            self.stamp=self.context()
        except (ValueError,OSError) as exc:
            self.fail(str(exc))
            return
        self.watch.start(300)
        if checked is not None and self.fitted:
            self.add(checked)
            return
        if self.stamp in self.cache:
            options,failures=self.cache[self.stamp]
            self.failures=failures.copy()
            for result in options:
                self.add(result)
            return
        self.street.status.setText(f"Checking {len(self.cells)} blocks and neighbouring roads…")
        self.delay.start(70)

    def submit(self):
        if self.review():
            self.mail=SimpleQueue()
            self.cancel=Event()
            self.job=self.street.executor.submit(solve,deepcopy(self.h.p),tuple(self.pins),
                                                self.mode.currentText(),self.cancel,self.mail,fitted=self.fitted)
            self.timer.start(15)

    def fail(self,why):
        self.disarm()
        self.h.notice("Road blocked · "+why)
        if why not in self.failures:self.failures.append(why)
        self.street.status.setText("× "+why+" · see Details or remove a pin")
        self.street.guides()

    def poll(self):
        if not self.job or self.mail.empty() or not self.review():
            return
        try:
            while not self.mail.empty():
                kind,data=self.mail.get_nowait()
                if kind=="route":
                    self.add(data)
                elif kind=="refused":
                    self.failures.append(data)
                elif kind=="error":
                    self.reset()
                    self.fail(data)
                    return
                elif kind=="done":
                    self.timer.stop()
                    self.job=self.cancel=None
                    if not self.options:
                        self.fail(max(self.failures,key=failure_priority) if self.failures else "No checked route")
                    else:
                        self.schedule_drop()
                        self.cache[self.stamp]=(tuple(self.options),self.failures.copy())
                        while len(self.cache)>6:
                            self.cache.popitem(last=False)
        except Exception as exc:
            self.reset()
            self.fail(str(exc))

    def add(self,result):
        self.options.append(result)
        n=result["variant"]
        title={"Street":("Lane 4","Lane 5"),"Motorway":("Open","Tunnel","Lights"),
               "Raised crossing":("Open","Tunnel","Lights"),"Upper deck":("Left offset","Right offset")}
        mode=self.mode.currentText()
        label=title[mode][n%(2 if mode=="Street" else 3)]
        if self.fitted:
            label="Fitted street"
        elif mode=="Street" and len(elbow(self.h.p,self.pins))>len(self.pins):
            label+=(" · vertical first" if n>=2 else " · horizontal first")
        elif n>=3:
            label+=" · opposite offset"
        with QSignalBlocker(self.choice):
            self.choice.addItem(f"{len(self.options)} · {label}")
        self.choice.setEnabled(len(self.options)>1)
        if len(self.options)==1:
            self.choose(0)

    def choose(self,index):
        if index<0 or not self.review():
            return
        self.street.accept.setEnabled(False)
        result=self.options[index]
        pieces=[]
        for key in (*result["poses"],*result["existing"]):
            _,x,y=position(self.h.p,key)
            if key in result["poses"]:
                _,turn,level,token=result["poses"][key]
            else:
                _,turn,level=self.h.p["cells"].get(key,(0,0,0))
                token=snapshot(recipe(self.h.p,key))
            pieces.append((preview(token),turn,(x*8,level/8,-y*8)))
        self.street.view.reset_view()
        self.street.view.set_blocks(pieces)
        self.subject=self.street.view.subject
        self.current=result
        self.cells=dict.fromkeys(result["poses"])
        self.ui.ghosts=result["poses"].copy()
        self.ui.ghost=next(iter(self.ui.ghosts.values()))
        self.street.status.setText("Drawing checked route…")
        self.street.pane.ensureWidgetVisible(self.street.view,4,4)
        self.ui.widget().ensureWidgetVisible(self.street.view,4,4)
        self.h.redraw()

    def presented(self):
        v=self.street.view
        if self.current and not self.street.accept.isEnabled() and self.active:
            if v.failure or v.model_error or not self.subject:
                self.street.stop("Route preview unavailable · check 3D support")
            elif (v.isVisible() and not v.visibleRegion().isEmpty() and v.gpu and
                  v.subject==self.subject==getattr(v,"rendered_subject",None) and self.review()):
                self.street.accept.setEnabled(True)
                r=self.current
                gap=""
                try:
                    key,gate=approach(self.h.p,self.pins[-1])
                    if key==self.pins[-1]:
                        gap=f" Gate Y {gate[1]:,} · fly the gap."
                except ValueError:
                    pass
                count=len(r.get("joined",()))
                edits=f"{count} joined" if count else "0 replacements"
                self.street.status.setText(self.snap_note+f"✓ {len(r['poses'])-count} new · {len(r['existing'])} kept · "
                    f"{r['drives']} car drives · {edits}."+ (gap or " Test in F5."))
                self.street.guides()
                self.schedule_drop()

    def report(self):
        lines=[]
        if self.current:
            r=self.current
            for key,level in r["levels"].items():
                if key in r["poses"]:
                    _,turn,_,token=r["poses"][key]
                    d=json.loads(token)
                    name=f"+ {d['source']} {turn*90}° · {len(d['patches'])} edits"
                else:
                    name="= existing"
                if key in r["poses"]:
                    sides="NESW"
                    local=" ".join(sides[(sides.index(word[0])-turn)%4]+word[1:] for word in level.split())
                    lines.append(f"{key} {name} · local {local} → world {level}")
                else:
                    lines.append(f"{key} {name} · world {level}")
            lines.append(f"{r['samples']} swept segments · car centre +1792 · F5 for other vehicles and gates")
        lines.extend(dict.fromkeys(self.failures))
        QMessageBox.information(self.ui,"Route · exits and heights","\n".join(lines) or self.street.status.text())

    def commit(self,repeat=False):
        r=self.current
        v=self.street.view
        if not r or not self.street.accept.isEnabled() or not self.review():
            self.h.notice("Wait for a checked route and its textured preview")
            return
        if (not v.isVisible() or v.failure or v.model_error or not v.gpu or
            v.subject!=self.subject or v.rendered_subject!=self.subject or self.ui.ghosts!=r["poses"]
            or self.ui.ghost!=next(iter(r["poses"].values())) or r is not self.options[self.choice.currentIndex()]):
            self.street.stop("Preview changed · start Route again")
            return
        def apply(draft):
            for key,pose in r["poses"].items():
                place(draft,key,pose,r.get("updated",()))
        endpoint=self.pins[-1]
        note=self.snap_note
        count=len(r.get("joined",()))
        self.street.stop()
        if self.h.change(apply):
            self.ui.key,self.ui.keys,self.ui.pivot=endpoint,[endpoint],None
            self.ui.load()
            self.street.heading.setText(f"Route placed · {endpoint} selected · choose a side or Route")
            if repeat:
                self.start()
                self.street.heading.setText(f"Placed {len(r['poses'])} · drag again from {endpoint}")
            edits=f"{count} joined" if count else "existing blocks kept"
            self.h.notice(note+f"Placed {len(r['poses'])-count} new road blocks · {edits} · Ctrl+Z undoes the run")

    def keyboard(self,key):
        if key=="Esc":
            self.street.exit()
        elif key=="Enter":
            self.commit()
        elif key=="Backspace":
            self.pop()
        elif key in ("R","Shift+R"):
            self.rotate(1 if key=="R" else -1)
        elif key in ("[","]") and self.options:
            self.choice.setCurrentIndex((self.choice.currentIndex()+(1 if key=="]" else -1))%len(self.options))

    def overlay(self,view,cr):
        from canvas import colour,text_at
        p=self.h.p
        w=131072*view.zoom
        from qt_city_drag import walls,draw_stripes
        green="#137642" if view.colours.light else "#57e48c"
        if self.mode.currentText()=="Street":
            walls(view,cr,p,self.h.region_id)
        shown=dict.fromkeys([*self.cells,*self.pins])
        if not self.pins and self.ui.key and entire(p,self.ui.key):
            x,_,z,_=frame(p,self.ui.key)
            a,b=view.screen(x,z)
            colour(cr,view.colours.selection or "#65d7ff")
            cr.rectangle(a-w/2,b-w/2,w,w)
            cr.set_line_width(2)
            cr.stroke()
            if w>38:
                for dx,dy,name in ((0,-1,"N"),(1,0,"E"),(0,1,"S"),(-1,0,"W")):
                    u,v=a+dx*.46*w,b+dy*.46*w
                    colour(cr,"#125075")
                    cr.arc(u,v,8,0,6.284)
                    cr.fill()
                    text_at(cr,u-4,v+4,name,11,"#ffffff")
        if self.failures and not self.current and not self.job:
            m=re.match(r"(\d+/\d+) ([NESW]) ↔",max(self.failures,key=failure_priority))
            if m:
                x,_,z,_=frame(p,m[1])
                a,b=view.screen(x,z)
                dx,dy=((0,-1),(1,0),(0,1),(-1,0))["NESW".index(m[2])]
                colour(cr,"#ff634f")
                cr.set_line_width(5)
                cr.move_to(a+(dx-dy)*w/2,b+(dy+dx)*w/2)
                cr.line_to(a+(dx+dy)*w/2,b+(dy-dx)*w/2)
                cr.stroke()
        if self.current:
            shown.update(dict.fromkeys(self.current["existing"]))
        if self.pins:
            x,_,z,_=frame(p,self.pins[-1])
            a,b=view.screen(x,z)
            try:
                key,gate=approach(p,self.pins[-1])
                if key==self.pins[-1]:
                    u,v=view.screen(gate[0],gate[2])
                    cr.save()
                    colour(cr,"#ed9e36")
                    cr.set_dash([5,4])
                    cr.set_line_width(2)
                    cr.move_to(a,b)
                    cr.line_to(u,v)
                    cr.stroke()
                    cr.restore()
                    text_at(cr,a+16,b-8,"Fly gap",11,"#ed9e36")
            except ValueError:
                pass
            if self.hover and self.hover!=self.pins[-1]:
                u,_,v,_=frame(p,self.hover)
                u,v=view.screen(u,v)
                colour(cr,"#df9730")
                cr.set_line_width(2)
                cr.move_to(a,b)
                if len(self.pins)==1 and self.mode.currentText()=="Street":
                    cr.line_to(u,b)
                cr.line_to(u,v)
                cr.stroke()
        if self.hover:
            shown[self.hover]=None
        for k in shown:
            x,_,z,_=frame(p,k)
            x,y=view.screen(x-65536,z+65536)
            if self.current and k in self.current["existing"]:
                ink,symbol="#8798a8","="
            elif self.current and k in self.current["poses"]:
                ink,symbol=green,"✓" if k in self.current.get("joined",()) else "+"
            elif not self.current and self.failures and not self.job:
                ink,symbol="#dc5148","×"
            elif entire(p,k):
                ink,symbol="#8798a8","="
            else:
                ink,symbol="#df9730","?"
            colour(cr,ink,.2)
            cr.rectangle(x,y,w,w)
            cr.fill_preserve()
            colour(cr,ink)
            cr.set_line_width(3 if k in self.pins else 1.5)
            cr.stroke()
            ink="#122632" if view.colours.light else "#f0f6ff"
            if w>35:
                text_at(cr,x+3,y+14,symbol+k.split("/")[1],11,ink)
            if self.current and w>45 and k in self.current["levels"]:
                dirs=self.current["levels"][k].split()
                for i,h in enumerate(("0","32768")):
                    exits="".join(d[0] for d in dirs if d[1:]==h)
                    if exits:
                        text_at(cr,x+3,y+30+i*13,("U " if i else "L ")+exits,10,ink)
        if self.current and "lines" in self.current:
            draw_stripes(view,cr,p,self.current["lines"],green)
