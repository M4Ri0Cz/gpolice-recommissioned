"""Plan direct manipulation. A gesture owns temporary poses, never the document."""
from copy import deepcopy
import math
import re
from queue import SimpleQueue
from threading import Event

from PySide6.QtCore import Qt, QMimeData, QEvent, QTimer
from PySide6.QtGui import QDrag
from PySide6.QtWidgets import QApplication, QTreeWidget, QMessageBox, QToolButton

from block_library import STEP
from block_checks import stroke
from construction import (position, grid_key, turn_group, visible_recipe, recipe,
                          fresh, snapshot, write)
from city_workshop import frame
from qt_results import digest, dependencies
from street_fit import snap
from road_routes import (entire, elbow, network, solve, checker_stamp,
                         profile, adjacent, fits, MAX_CELLS)

MIME = "application/x-gped-local-block"


def block_stamp(ui):
    h = ui.h
    return (h.current, id(h.documents[h.current]), id(h.p), h.region_id, h.scope, ui.mode, ui.tabs.currentIndex(),
            ui.pending, id(ui.design), id(ui.link), ui.turn.currentIndex(), ui.height.value(),
            ui.key, tuple(ui.keys), id(ui.index) if not ui.street.routes.active else None, ui.scale.currentIndex(),
            ui.street.routes.active, ui.street.routes.mode.currentText(), tuple(ui.street.routes.pins),
            ui.independent.isChecked(), h.visible["Terrain"], h.locked["Terrain"])


def safe(ui):
    h=ui.h
    return (h.construction is ui and h.scope=="Cells" and not h.running and not h.process
            and h.visible["Terrain"] and not h.locked["Terrain"] and not h.script.document().isModified()
            and h.p.get("environment")=="City" and not ui.path and not ui.street.active)


def seams(p, keys):
    """Report only touching road edges around edited cells, including vacated ones."""
    warnings={}
    for key in keys:
        for side in range(4):
            other=adjacent(p,key,side)
            if not other or not entire(p,other):
                continue
            far=profile(p,other)[(side+2)%4]
            if not entire(p,key):
                if far[1]:
                    warnings[tuple(sorted((key,other)))]="open"
                continue
            near=profile(p,key)[side]
            if (near[1] or far[1]) and not fits(near,far):
                warnings[tuple(sorted((key,other)))]="mismatch"
    return warnings


def walls(view,cr,p,region):
    """The native dome has solid wall volumes in the outermost row and column."""
    from canvas import colour
    district=p["districts"][region]
    x,y=view.screen(district["x"],district["z"]+131072*district["rows"])
    w=view.zoom*131072
    width,height=w*district["columns"],w*district["rows"]
    if min(width,height)<=2*w:
        return
    cr.save()
    colour(cr,"#9b702a" if view.colours.light else "#f2b452",.13)
    for rect in ((x,y,width,w),(x,y+height-w,width,w),
                 (x,y+w,w,height-2*w),(x+width-w,y+w,w,height-2*w)):
        cr.rectangle(*rect)
    cr.fill()
    colour(cr,"#ac6d13" if view.colours.light else "#ecb358",.82)
    cr.set_dash([5,4])
    cr.rectangle(x+w,y+w,width-2*w,height-2*w)
    cr.stroke()
    cr.restore()


def draw_stripes(view,cr,p,lines,ink):
    from canvas import colour
    w=view.zoom*131072
    cr.save()
    colour(cr,ink)
    cr.set_line_width(max(2,w/13))
    for cell,(sides,cx,cy) in lines.items():
        x,_,z,_=frame(p,cell)
        a,b=view.screen(x,z)
        u,v=(cx-3.5)*w/8,(cy-3.5)*w/8
        for side in sides:
            dx,dy=STEP[side]
            cr.move_to(a+u,b+v)
            cr.line_to(a+dx*w/2+abs(dy)*u,b+dy*w/2+abs(dx)*v)
    cr.stroke()
    cr.restore()


class Gesture:
    def __init__(self, ui, kind, start, side=None):
        self.ui,self.h,self.kind,self.start=ui,ui.h,kind,start
        self.stamp=block_stamp(ui)
        self.revision=digest(self.h.p)
        self.before=ui.ghosts,ui.ghost
        self.preview=None
        self.side=side
        self.vertical=None if side is None else side%2==0
        self.end=None
        self.cells=[]
        self.error=""
        self.bad=None
        self.checked=None
        self.snapped=False
        self.note=""
        self.timer=self.task=self.stop=None
        self.dependencies=dependencies() if kind=="road" else None
        self.library_stamp=None
        self.pins=[]
        self.delta=0
        self.level=ui.height.value()
        self.turn=ui.turn.currentIndex()
        if kind=="move":
            _,self.turn,self.level=self.h.p["cells"].get(start,(0,0,0))
            self.design=recipe(self.h.p,start)
        elif kind!="road":
            self.design=deepcopy(ui.design)
            self.link=None if ui.independent.isChecked() else deepcopy(ui.link)
        ui.gesture=self

    @classmethod
    def begin(cls, view, seq):
        ui=view.host.construction
        if not ui or not seq.hit or seq.point.state or not safe(ui):
            return
        key=seq.hit[0]
        routes=ui.street.routes
        if routes.active:
            if len(routes.pins)==1:
                return cls(ui,"road",routes.pins[0])
            if routes.pins and (routes.job or routes.current or not routes.failures):
                ui.h.notice("Finish the pinned route or press Esc before starting a drag")
                return
            if not routes.pins and ui.key and entire(ui.h.p,ui.key):
                x,_,z,_=frame(ui.h.p,ui.key)
                a,b=view.screen(x,z)
                w=131072*view.zoom
                for i,(dx,dy) in enumerate(STEP):
                    if w>38 and math.hypot(seq.start.x()-a-dx*.46*w,seq.start.y()-b-dy*.46*w)<9:
                        return cls(ui,"road",ui.key,i)
            return cls(ui,"road",key)
        if ui.mode!="Block" or ui.tabs.currentIndex() not in (0,ui.street.tab):
            return
        if not ui.pending and ui.key and len(ui.keys)==1:
            for x,y,i in ui.handles:
                if math.hypot(seq.start.x()-x,seq.start.y()-y)<9:
                    if i<4 and entire(ui.h.p,ui.key):
                        return cls(ui,"road",ui.key,i)
                    return
        if ui.pending and ui.design and not ui.assembly and not ui.scale.currentIndex():
            return cls(ui,"paint",key)
        if not ui.pending and entire(ui.h.p,key):
            if len(ui.keys)>1 and key in ui.keys:
                ui.h.notice("Use Move cells for a group, or select one block first.")
                return
            return cls(ui,"move",key)
        ui.h.notice("Choose a Library block to paint, or use Road to draw a street.")

    def current(self):
        return self.ui.gesture is self and safe(self.ui) and block_stamp(self.ui)==self.stamp

    def cancel_check(self):
        if self.timer:
            self.timer.stop()
            self.timer.deleteLater()
            self.timer=None
        if self.task:
            self.stop.set()
            self.task.cancel()
            self.task=None

    def clear(self):
        self.cancel_check()
        ui=self.ui
        if ui.gesture is self:
            ui.gesture=None
            if ui.ghosts is self.preview:
                ui.ghosts,ui.ghost=self.before
            self.h.redraw()

    def rotate(self,delta):
        self.delta=(self.delta+delta)%4
        self.update(self.end,True)

    def path(self,end):
        p=self.h.p
        reg,x,y=position(p,self.start)
        _,a,b=position(p,end)
        if self.vertical is None and self.start!=end:
            self.vertical=abs(b-y)>abs(a-x)
        if self.kind=="road" and self.delta:
            for _ in range(self.delta):
                a,b=x-(b-y),y+(a-x)
            end=grid_key(p,reg,a,b)
        pins=elbow(p,[self.start,end],bool(self.vertical) ^ bool(self.delta%2 and self.kind=="road"))
        pts=stroke([position(p,k)[1:] for k in pins])
        if len(pts)>MAX_CELLS:
            raise ValueError(f"Split the drag into runs of at most {MAX_CELLS} cells")
        self.cells=[grid_key(p,reg,*pt) for pt in pts]
        if len(pts)<2 and self.kind=="road":
            raise ValueError("Drag to a second cell")
        if self.side is not None and not self.delta and (pts[1][0]-x,pts[1][1]-y)!=STEP[self.side]:
            raise ValueError("Drag outwards from this exit")
        return pins

    def road(self,key):
        p=self.h.p
        self.pins=self.path(key)
        mode=self.ui.street.routes.mode.currentText() if self.ui.street.routes.active else "Street"
        if mode!="Street" and len(self.pins)>2:
            raise ValueError("Keep this road straight or choose Street")
        if mode!="Street":
            graph,_=network(p,self.pins,mode)
            self.cells=list(dict.fromkeys([*self.cells,*graph]))
            return {}
        fitted=snap(p,self.pins)
        if fitted!=self.pins:
            self.snapped=True
            self.pins=fitted
            self.note="Snapped inside dome walls · "
            self.cells=[grid_key(p,self.h.region_id,*pt) for pt in
                        stroke([position(p,k)[1:] for k in fitted])]
        self.timer=QTimer(self.ui)
        self.timer.timeout.connect(self.check)
        self.timer.start(65)
        return {}

    def check(self):
        """One debounced job. An old result never owns a new pointer position."""
        if not self.current():
            self.clear()
            return
        if self.ui.index is None:
            return
        if not self.task:
            if self.ui.index.errors or self.dependencies!=self.h.results.initial_deps:
                self.cancel_check()
                self.error="Check the game libraries before drawing"
                self.h.notice(self.error)
                self.h.redraw()
                return
            try:
                self.library_stamp=self.tools()
            except OSError:
                self.cancel_check()
                self.error="Native route checker unavailable · check the installation"
                self.h.notice(self.error)
                self.h.redraw()
                return
            self.mail=SimpleQueue()
            self.stop=Event()
            self.task=self.ui.street.executor.submit(solve,deepcopy(self.h.p),tuple(self.pins),
                                                      "Street",self.stop,self.mail,fitted=True)
            self.timer.setInterval(16)
            return
        if not self.task.done():
            return
        self.task=None
        self.cancel_check()
        if self.revision!=digest(self.h.p) or not self.same_tools():
            self.clear()
            self.h.notice("Map or libraries changed · drag again")
            return
        while not self.mail.empty():
            kind,data=self.mail.get_nowait()
            if kind=="route":
                self.checked=data
            elif kind in ("error","refused"):
                self.error=data
        if not self.checked:
            self.error=self.error or "No checked street fits here"
            self.bad=next((k for k in self.cells if self.error.startswith(k+" ")),self.cells[-1])
            self.h.notice(self.note+self.error)
        else:
            self.preview=self.checked["poses"].copy()
            self.ui.ghosts=self.preview
            self.ui.ghost=next(iter(self.preview.values()))
            self.cells=list(dict.fromkeys([*self.cells,*self.checked["lines"]]))
            self.h.notice(self.note+"Street ready · "+self.summary()+" · release to place · Esc cancels")
        self.h.redraw()

    def tools(self):
        idx=self.ui.index
        if not idx or idx.errors:
            raise OSError("Block library unavailable")
        return id(idx),tuple(idx.fingerprints.items()),checker_stamp()

    def same_tools(self):
        try:
            return self.library_stamp==self.tools() and self.dependencies==dependencies()
        except OSError:
            return False

    def summary(self):
        count=len(self.checked["joined"])
        return f"{len(self.preview)-count} new · {count} joined · {self.checked['drives']} drives checked"

    def blocks(self,key):
        if self.kind=="paint":
            self.path(key)
        else:
            self.cells=[key]
        for dest in self.cells:
            if entire(self.h.p,dest) and not (self.kind=="move" and dest==self.start):
                self.bad=dest
                raise ValueError(dest+" occupied · no blocks replaced")
        pose=(0,(self.turn+self.delta)%4,self.level,snapshot(visible_recipe(self.design)))
        return dict.fromkeys(self.cells,pose)

    def update(self,key,force=False):
        if not self.current():
            self.clear()
            return
        if not force and key==self.end and self.preview is not None:
            return
        self.cancel_check()
        self.checked=None
        self.library_stamp=None
        self.snapped=False
        self.note=""
        self.end=key
        self.error=""
        self.bad=None
        self.cells=[]
        poses={}
        try:
            if not key:
                raise ValueError("Outside this dome · release to cancel")
            poses=self.road(key) if self.kind=="road" else self.blocks(key)
        except (ValueError,KeyError,IndexError) as exc:
            self.error=str(exc)
            if not self.bad:
                self.bad=next((k for k in self.cells if self.error.startswith(k+" ")),key)
        self.preview=poses
        self.ui.ghosts=poses
        self.ui.ghost=next(iter(poses.values()),None)
        label={"road":"Road","move":"Move","paint":"Paint","drop":"Place"}[self.kind]
        n=len(self.cells)
        count=f"{n} {'cell' if n==1 else 'cells'}"
        if self.timer:
            self.h.notice(self.note+f"Checking Street · {self.pins[0]} → {self.pins[-1]} · release to place when ready · Esc cancel")
            self.h.redraw()
            return
        self.h.notice(self.error or f"{label} · {self.start or self.design['source']} → {self.cells[-1]} · "
                      f"{count} · release to check · R turn · Esc cancel")
        self.h.redraw()

    def overlay(self,view,cr):
        from canvas import colour,text_at
        w=view.zoom*131072
        cr.save()
        if self.kind=="road":
            walls(view,cr,self.h.p,self.h.region_id)
        if self.kind=="move":
            x,_,z,_=frame(self.h.p,self.start)
            a,b=view.screen(x,z)
            cr.set_dash([4,4])
            colour(cr,"#df9730")
            cr.rectangle(a-w/2,b-w/2,w,w)
            cr.stroke()
            cr.set_dash([])
        for key in self.cells:
            x,_,z,_=frame(self.h.p,key)
            a,b=view.screen(x,z)
            ink="#ed5953" if key==self.bad else "#d49020" if self.error else "#1799bf" if view.colours.light else "#61dedb"
            if self.kind=="road":
                ink=("#137642" if view.colours.light else "#57e48c") if self.checked else (
                     "#e45144" if self.error else "#cc8100" if view.colours.light else "#ffbe48")
            colour(cr,ink,.18)
            cr.rectangle(a-w/2,b-w/2,w,w)
            cr.fill_preserve()
            colour(cr,ink)
            cr.set_line_width(3 if key==self.bad else 1.5)
            cr.stroke()
            if w>40:
                mark="× " if key==self.bad else "= " if entire(self.h.p,key) else "+ "
                if self.kind=="road" and not self.error:
                    mark=("✓ " if key in self.preview else "= ") if self.checked else "? "
                text_at(cr,a-w/2+4,b-w/2+15,mark+key.split("/")[1],11,ink)
        if self.checked:
            draw_stripes(view,cr,self.h.p,self.checked["lines"],ink)
        elif self.kind=="road" and self.cells and not self.error:
            colour(cr,ink)
            cr.set_dash([4,3])
            cr.set_line_width(3)
            for i,cell in enumerate(self.cells):
                x,_,z,_=frame(self.h.p,cell)
                (cr.line_to if i else cr.move_to)(*view.screen(x,z))
            cr.stroke()
            cr.set_dash([])
        if self.error:
            match=re.match(r"(\d+/\d+) ([NESW]) ↔",self.error)
            if match:
                x,_,z,_=frame(self.h.p,match[1])
                a,b=view.screen(x,z)
                dx,dy=STEP["NESW".index(match[2])]
                colour(cr,"#ed5953")
                cr.set_line_width(5)
                cr.move_to(a+(dx-dy)*w/2,b+(dy+dx)*w/2)
                cr.line_to(a+(dx+dy)*w/2,b+(dy-dx)*w/2)
                cr.stroke()
        cr.restore()

    def release(self,key):
        self.update(key)
        valid=self.current() and not self.error and key is not None
        self.clear()
        if not valid:
            self.h.notice(self.error or "Drag cancelled")
            return
        ui,h=self.ui,self.h
        if self.revision!=digest(h.p) or dependencies()!=h.results.initial_deps:
            raise ValueError("Map or libraries changed · check the project before placing")
        if self.kind=="road":
            if self.checked and (not self.same_tools() or self.checked["poses"]!=self.preview):
                raise ValueError("Preview changed · drag again")
            if not ui.isVisible():
                ui.show()
            ui.street.routes.drop(self.pins,self.checked,self.note)
            return
        if self.kind=="move" and self.start==key and not self.delta:
            return
        keys=set(self.cells)
        if self.kind=="move":
            keys.add(self.start)
            if any(v.get("locked") for v in self.design["patches"].values()):
                raise ValueError("This block has locked parts · inspect Contents first")
        def apply(draft):
            if self.kind=="move":
                _,x,y=position(draft,self.start)
                _,a,b=position(draft,key)
                turn_group(draft,[self.start],self.delta,offset=(a-x,b-y))
            else:
                for dest in self.cells:
                    write(draft,dest,self.design,(self.turn+self.delta)%4,self.level,link=self.link)
        draft=deepcopy(h.p)
        apply(draft)
        from project import validate
        validate(draft)
        previous=seams(h.p,keys)
        warnings=[pair for pair,change in seams(draft,keys).items() if previous.get(pair)!=change]
        if warnings:
            edges=", ".join(" ↔ ".join(pair) for pair in sorted(warnings))
            if QMessageBox.question(ui,"Review road connections",
                    "Roads may disconnect at "+edges+". Place anyway?",
                    QMessageBox.Yes|QMessageBox.No,QMessageBox.No)!=QMessageBox.Yes:
                h.notice("Cancelled · no blocks changed")
                return
        if (not safe(ui) or block_stamp(ui)!=self.stamp or self.revision!=digest(h.p)
                or dependencies()!=h.results.initial_deps):
            raise ValueError("Placement changed · drag again")
        if h.change(apply):
            ui.pick(key)
            if self.kind!="move":
                h.prefs.setValue("city/recent",list(dict.fromkeys([self.design["source"],*ui.refs("recent")]))[:80])
            h.notice(("Moved to "+key if self.kind=="move" else f"Placed {len(self.cells)} {'block' if len(self.cells)==1 else 'blocks'}")+" · Ctrl+Z undoes the drag")


class BlockTree(QTreeWidget):
    """Qt owns pointer capture between the Library and Plan, including floating docks."""
    def __init__(self,ui):
        super().__init__()
        self.ui=ui
        self.setDragEnabled(True)

    def startDrag(self,actions):
        self.ui.h.invoke(self.drag_block)

    def eventFilter(self,obj,event):
        ui=self.ui
        if ui.gesture and ui.gesture.kind=="drop" and event.type() in (QEvent.ShortcutOverride,QEvent.KeyPress):
            if event.key()==Qt.Key_R and event.modifiers() in (Qt.NoModifier,Qt.ShiftModifier):
                event.accept()
                if event.type()==QEvent.KeyPress and not event.isAutoRepeat():
                    ui.gesture.rotate(-1 if event.modifiers()==Qt.ShiftModifier else 1)
                return True
        return super().eventFilter(obj,event)

    def drag_block(self):
        ui=self.ui
        if ui.scale.currentIndex() or ui.scope.currentText()=="My Prefabs" or ui.assembly:
            ui.h.notice("Drag a whole block · use Place for parts and prefabs")
            return
        if not ui.pending and not self.currentItem() and (not ui.key or not ui.design):
            ui.h.notice("Choose a Library row first")
            return
        if not ui.pending and not ui.browsing and self.currentItem():
            ui.select(self.currentItem())
            if not ui.pending:
                return
        if ui.browsing or ui.h.scope!="Cells" or not ui.pending:
            ui.brush()
        if not ui.pending or not ui.design or not safe(ui):
            return
        ui.hover.stop()
        drag=QDrag(self)
        mime=QMimeData()
        mime.setData(MIME,b"block")
        drag.setMimeData(mime)
        from PySide6.QtGui import QPixmap
        image=ui.viewer.grabFramebuffer()
        drag.setPixmap(QPixmap.fromImage(image).scaled(96,80,Qt.KeepAspectRatio,Qt.SmoothTransformation))
        drag.setHotSpot(drag.pixmap().rect().center())
        self.source_stamp=block_stamp(ui)
        QApplication.instance().installEventFilter(self)
        try:
            drag.exec(Qt.CopyAction)
        finally:
            QApplication.instance().removeEventFilter(self)
            drag.deleteLater()
            self.source_stamp=None
            if ui.gesture and ui.gesture.kind=="drop":
                ui.gesture.clear()


class DragGrip(QToolButton):
    """Leave the rest of the textured thumbnail free for camera orbit."""
    def __init__(self,ui):
        super().__init__(ui.viewer)
        self.ui=ui
        self.setText("Drag to Plan")
        self.setToolTip("Drag this preview to Plan · click to use as a brush")
        self.setCursor(Qt.OpenHandCursor)
        self.move(4,4)
        self.adjustSize()
        self.clicked.connect(lambda:ui.h.invoke(ui.brush))
        self.origin=None

    def mousePressEvent(self,event):
        self.origin=event.position() if event.button()==Qt.LeftButton else None
        super().mousePressEvent(event)

    def mouseMoveEvent(self,event):
        if (event.buttons()==Qt.LeftButton and self.origin is not None and
                (event.position()-self.origin).manhattanLength()>=QApplication.startDragDistance()):
            self.origin=None
            self.setDown(False)
            self.ui.h.invoke(self.ui.tree.drag_block)
            return
        super().mouseMoveEvent(event)


class PlanDrop:
    def dragEnterEvent(self,event):
        ui=self.host.construction
        if (ui and event.source() is ui.tree and event.mimeData().hasFormat(MIME)
                and safe(ui) and getattr(ui.tree,"source_stamp",None)==block_stamp(ui)):
            event.acceptProposedAction()

    def dragMoveEvent(self,event):
        ui=self.host.construction
        if not ui or event.source() is not ui.tree or getattr(ui.tree,"source_stamp",None)!=block_stamp(ui):
            return
        hit=self.cell_hit(event.position())
        if not ui.gesture:
            Gesture(ui,"drop",None)
        if ui.gesture.kind=="drop":
            ui.gesture.update(hit[0] if hit else None)
            event.acceptProposedAction()

    def dragLeaveEvent(self,event):
        ui=self.host.construction
        if ui and ui.gesture and ui.gesture.kind=="drop":
            ui.gesture.clear()

    def dropEvent(self,event):
        ui=self.host.construction
        if ui and event.source() is ui.tree and ui.gesture and ui.gesture.kind=="drop":
            hit=self.cell_hit(event.position())
            gesture=ui.gesture
            self.host.invoke(lambda:gesture.release(hit[0] if hit else None))
            event.acceptProposedAction()


def plan_menu(host,menu):
    """The Plan toolbar also works when the construction dock is closed."""
    from city_actions import LOCAL_ROAD
    from road_routes import MODES
    menu.clear()
    ui=host.construction
    if not ui:
        return
    def choose(mode):
        if not ui.street.routes.active:
            host.commands["Road"].trigger()
        if ui.street.routes.active:
            ui.street.routes.mode.setCurrentText(mode)
            host.map.setFocus()
    def brush(ref):
        ui.dismiss()
        ui.tabs.setCurrentIndex(0)
        ui.scale.setCurrentIndex(0)
        ui.mode="Block"
        ui.browsing=False
        ui.link=ui.assembly=None
        ui.design=fresh(ref)
        ui.set_pose(0,0)
        ui.pending=True
        ui.direct_brush=True
        ui.show_design()
        host.map.setFocus()
        host.notice(ref+" · drag across empty cells · R turns · Esc cancels")
    for name in MODES:
        menu.addAction(name,lambda checked=False,n=name:host.invoke(lambda:choose(n)))
    menu.addAction(host.commands[LOCAL_ROAD])
    menu.addSeparator()
    menu.addAction(host.commands["Block"])
    if ui.index:
        menu.addSection("Recent blocks")
        for ref in ui.refs("recent")[:8]:
            if ref in ui.index.rows or ref=="Flat/0":
                menu.addAction(ref,lambda checked=False,r=ref:host.invoke(lambda:brush(r)))
    if ui.pending or ui.path or ui.street.active or ui.street.routes.active:
        menu.addSeparator()
        menu.addAction("Cancel preview",lambda:host.invoke(lambda:ui.keyboard("Esc")))
