"""City inspection, explicit numeric transforms and map overlays."""
from contextlib import ExitStack
from copy import deepcopy

from PySide6.QtCore import Qt, QPointF, QEvent, QSignalBlocker, QTimer
from PySide6.QtGui import QColor, QPainter, QPen, QPixmap
from PySide6.QtWidgets import (QBoxLayout, QHeaderView, QHBoxLayout, QAbstractItemView, QDialogButtonBox, QListWidgetItem, QMessageBox,
                               QTreeWidget, QTreeWidgetItem)
from block_checks import draw, native_probes, probe_requests, stroke, structure
from block_library import SIDES, STEP, manoeuvres
from city_workshop import frame, world, matching_owners, part_delta, revision, seam
from construction import (turn_group, write, footprint, recipe, position,
                          roads, expand, neighbour)
from qt_common import Form, combo, column, label, row, scroll, spin
from world_assets import rotate


def confirm_kit(host, hit, children):
    """Use the stamping resolver to show the affected squares after both rotations."""
    from terrain import detail_index
    reg, cell = hit
    r = host.regions[reg]
    left = r.x+(cell%r.columns)*131072
    north = r.z+(r.rows-cell//r.columns)*131072
    diagram = QPixmap(128,128)
    diagram.fill(QColor("#172a35"))
    with QPainter(diagram) as painter:
        for row in range(8):
            for col in range(8):
                x,z = left+8192+16384*col, north-8192-16384*row
                m,f = detail_index(host.k,host.p,reg,cell,x,z,host.regions)
                loss = f"m/{m}" in children or f"f/{m}/{f}" in children
                painter.fillRect(16*col,16*row,15,15,QColor("#f9a34f" if loss else "#476775"))
    question = QMessageBox(host)
    question.setWindowTitle("Replace kit details")
    question.setIconPixmap(diagram)
    question.setText(f"Replace terrain in {reg}/{cell} and discard {len(children)} overrides?")
    question.setInformativeText("Orange squares contain affected edits. North is up. Show Details lists the owners.")
    question.setDetailedText("\n".join(children))
    question.setStandardButtons(QMessageBox.Yes | QMessageBox.No)
    question.setDefaultButton(QMessageBox.No)
    try:
        return question.exec()==QMessageBox.Yes
    finally:
        question.deleteLater()


def table(titles, name):
    widget = QTreeWidget()
    widget.setAccessibleName(name)
    widget.setHeaderLabels(titles)
    widget.setRootIsDecorated(False)
    widget.setAlternatingRowColors(True)
    widget.setMinimumHeight(136)
    return widget


def cell_text(levels):
    if levels is None:
        return "—"
    floor, deck = levels
    return f"{floor} / "+("—" if deck is None else str(deck))


class Workshop:
    def init_workshop(self):
        self.mode = "Block"
        self.motion = []
        self.outlines = []
        self.hover_square = None
        self.road_guides = {}
        self.stroke_token = None
        self.seam_rows = []
        self.report_revision = None
        panel, box = column()
        self.tabs.addTab(scroll(panel), "Seams")
        self.edge = combo(["North", "East", "South", "West"])
        self.edge.setAccessibleName("World edge")
        box.addWidget(row(self.edge, self.cmd("Find fits", self.find_fits),
                          self.cmd("Problems", self.joins), self.cmd("Frame", self.frame)))
        self.summary = label("Pick a City cell")
        self.summary.setTextInteractionFlags(Qt.TextSelectableByMouse)
        box.addWidget(self.summary)
        self.section = table(["Strip", "Here Y", "Across Y", "Review"], "Clockwise edge strips")
        self.section.setColumnWidth(0, 55)
        self.section.setMinimumHeight(185)
        box.addWidget(self.section)
        box.addWidget(label("Y = floor / upper road in native units · clockwise strips 1–8"))
        self.samples = table(["Trip", "Lane", "World Y", "Straight test"], "Native lane samples")
        self.samples.setSelectionMode(QAbstractItemView.ExtendedSelection)
        self.samples.setColumnWidth(1, 55)
        for widget in (self.samples,self.section):
            widget.header().setStretchLastSection(False)
            widget.header().setSectionResizeMode(QHeaderView.ResizeToContents)
        box.addWidget(self.samples)
        box.addWidget(row(self.cmd("Probe selected", self.probe_selected),
                          self.cmd("Probe edge", lambda:self.probe_selected(True))))
        self.evidence = label("No current samples")
        self.evidence.setTextInteractionFlags(Qt.TextSelectableByMouse)
        box.addWidget(self.evidence)
        box.addWidget(label("24 straight advances per sample. Inspect turns, gates, grades and other vehicles separately. Closure notes do not change traffic."))
        self.edge.currentIndexChanged.connect(self.read_seam)
        self.samples.itemSelectionChanged.connect(self.h.update_commands)
        self.tabs.setMinimumHeight(320)
        self.reflow_rows = QTimer(self)
        self.reflow_rows.setSingleShot(True)
        self.reflow_rows.timeout.connect(self.arrange_rows)
        self.control_rows = [layout for layout in self.widget().findChildren(QHBoxLayout)
                             if layout.count() and all(layout.itemAt(i).widget() is not None
                                                       for i in range(layout.count()))]

    def resizeEvent(self, event):
        super().resizeEvent(event)
        if hasattr(self,"reflow_rows"):
            self.reflow_rows.start(0)

    def changeEvent(self, event):
        super().changeEvent(event)
        if event.type() in (QEvent.FontChange, QEvent.StyleChange) and hasattr(self,"reflow_rows"):
            self.reflow_rows.start(0)

    def arrange_rows(self):
        # Scroll individual pages so a wide Contents row cannot hide the Seams controls.
        for layout in self.control_rows:
            width = sum(max(w.minimumWidth(),w.minimumSizeHint().width())+4
                        for w in (layout.itemAt(i).widget() for i in range(layout.count())))
            layout.setDirection(QBoxLayout.TopToBottom if width>self.width()-76 else QBoxLayout.LeftToRight)

        if hasattr(self,"fit_timer"):self.fit_layout()

    def open_seams(self):
        self.tabs.setCurrentIndex(3)
        self.read_seam()

    def find_fits(self):
        if not self.key or not self.index:
            raise ValueError("Select a cell and wait for the catalogue")
        if self.pending or self.path:
            raise ValueError("Finish or cancel the preview before searching from this map edge")
        dest = neighbour(self.h.p, self.key, self.edge.currentIndex())
        # pick() sets the final Cells scope. Avoid an intermediate change
        # with the previous destination and stale filter controls.
        with QSignalBlocker(self.tabs):
            self.tabs.setCurrentIndex(0)
        if self.mode != "Prefab":
            self.mode = "Block"
        # A single pick refreshes the index with the final target and filters.
        self.delay.stop()
        with ExitStack() as stack:
            for widget in (self.query,self.exits,self.level,self.empty,self.every,self.scope,
                           self.scale,self.fit_side,self.fit_filter):
                stack.enter_context(QSignalBlocker(widget))
            self.clear()
            self.scale.setCurrentIndex(0)
            self.scope.setCurrentText("Recommended")
            self.fit_side.setCurrentIndex(1+(self.edge.currentIndex()+2)%4)
            self.fit_filter.setCurrentText("Both")
        self.pick(dest)
        self.h.notice("Destination "+dest+" · "+self.fit_side.currentText()+" · preview checks all neighbours")

    def reviewed_map(self):
        if not self.key or self.h.scope == "Objects":
            raise ValueError("Pick a block first")
        if not self.pending:
            return self.h.p
        if not self.ghost:
            raise ValueError("Resolve the invalid preview first")
        p = deepcopy(self.h.p)
        t, h = self.turn.currentIndex(), self.height.value()
        if self.stroke_token is not None:
            from construction import edit
            edit(p,self.key)
            p["blocks"][self.key]["recipe"] = deepcopy(self.design)
        elif self.assembly:
            for cell, (item, r, level) in footprint(p,self.key,self.assembly,t,h).items():
                write(p, cell, item["recipe"], r, level, replace=True, identity="preview/"+cell,
                      link=None if self.independent.isChecked() else item)
        else:
            write(p, self.key, self.design, t, h, replace=True, identity="preview/"+self.key,
                  link=None if self.independent.isChecked() else self.link)
        return p

    def recolour_warnings(self):
        # Keep the existing reviewed rows and any probes intact.
        if hasattr(self,"fit_state"):
            tone=self.h.theme.warning if self.fit_state.text().startswith(("×","△")) else self.h.theme.category
            self.fit_state.setStyleSheet("color:"+tone)
        for i in range(self.section.topLevelItemCount()):
            item = self.section.topLevelItem(i)
            if item.data(3, Qt.ForegroundRole) is not None:
                item.setForeground(3, QColor(self.h.theme.warning))

    def read_seam(self, *_):
        self.section.clear()
        self.samples.clear()
        self.seam_rows = []
        self.report_revision = None
        self.evidence.setText("Untested · select lane rows or probe this edge")
        if self.tabs.currentIndex() != 3 or not self.key:
            self.summary.setText("Choose Block and select a cell")
            return
        try:
            p = self.reviewed_map()
            side = self.edge.currentIndex()
            other, message, self.seam_rows, note = seam(p, self.key, side)
            self.report_revision = revision(p)
            who = ("Preview" if self.pending else "Map")+" "+self.report_revision
            desc = f"{self.key} {SIDES[side]} → {other or 'boundary'} · {message}"
            self.summary.setText(who+"\n"+desc+("\nClosure note · "+note if note else ""))
            for i, left, right, flags in self.seam_rows:
                text = " · ".join(flags) or ("Match" if right else "Open")
                item = QTreeWidgetItem([str(i), cell_text(left), cell_text(right), text])
                if flags:
                    item.setForeground(3, QColor(self.h.theme.warning))
                item.setToolTip(3, text)
                self.section.addTopLevelItem(item)
            for request in probe_requests(p, [self.key], side):
                _, x, y, z, direction, _ = request
                centre = frame(p, self.key)
                dx, dz = rotate(x-centre[0], z-centre[2], -side*16384)
                lane = (dx+65536)//4096+1
                trip = f"{SIDES[direction]} · "+("out" if direction == side else "in")
                item = QTreeWidgetItem([trip, str(lane), str(y), "Untested"])
                item.setData(0, Qt.UserRole, list(request))
                self.samples.addTopLevelItem(item)
            if not self.samples.topLevelItemCount():
                self.evidence.setText("No straight samples for this edge")
        except (ValueError, KeyError, IndexError, OSError) as exc:
            self.summary.setText("Unavailable · "+str(exc))
        self.h.precision.repaint()
        self.h.update_commands()

    def probe_selected(self, whole=False):
        if self.tabs.currentIndex()!=3 or self.h.script.document().isModified():
            raise ValueError("Open Seams and resolve the script draft first")
        p = self.reviewed_map()
        stamp = revision(p)
        if stamp != self.report_revision:
            self.read_seam()
            raise ValueError("Revision changed · choose samples again")
        side = self.edge.currentIndex()
        rows = [self.samples.topLevelItem(i) for i in range(self.samples.topLevelItemCount())]
        picked = {tuple(it.data(0, Qt.UserRole)):it for it in rows if whole or it.isSelected()}
        if not picked:
            raise ValueError("Choose one or more available straight lanes")
        for it in rows:
            it.setText(3, "Untested")
        self.evidence.setText("Checking "+stamp)
        try:
            results = native_probes(p, [self.key], side=side, selected=picked)
        except Exception:
            self.evidence.setText("Probe failed · no result for "+stamp)
            raise
        for item, (_, outcome) in zip(picked.values(), results):
            item.setText(3, outcome)
            item.setToolTip(3, outcome)
        self.evidence.setText(f"{stamp} · {len(results)}/{len(rows)} straight samples · see each result")

    def problem(self, key, side, message, stamp):
        item = QListWidgetItem(f"City · {key} {SIDES[side] if side is not None else ''} · {message} · {stamp}")
        item.setData(Qt.UserRole, [key, side, stamp])
        self.h.problems.addItem(item)

    def cycle(self, step=1):
        if not self.inside or len(self.selected()) != 1:
            raise ValueError("Select one visible part or light")
        path, = self.selected()
        owners = matching_owners(self.records, path)
        if len(owners) < 2:
            raise ValueError("No coincident or matching model owner")
        target = owners[(owners.index(path)+step) % len(owners)]
        self.filter.clear()
        self.mark([target])
        for i in range(self.parts.topLevelItemCount()):
            item = self.parts.topLevelItem(i)
            if item.text(0) == target:
                self.parts.scrollToItem(item)
                break
        self.h.notice(f"{target} · owner {owners.index(target)+1}/{len(owners)}")

    def cycle_back(self):
        self.cycle(-1)

    def component_info(self):
        keys = self.selected()
        if not keys or not self.key:
            self.pose_label.setText("Select a model or light · parent coordinates")
        elif keys[-1] in self.records:
            key = keys[-1]
            v = self.records[key]
            pose = world(frame(self.h.p, self.key), v["pose"])
            info = f"{key} · world {pose[:3]} · heading {pose[3]}"
            if v["kind"] in ("part","light"):
                info += "\nParent XYZ "+str(tuple(v[c] for c in "xyz"))
            if v["kind"]=="light":
                info += " · packed in 128s · radius "+str(v["radius"])
            self.pose_label.setText(info)
        self.h.precision.repaint()

    def transform(self, cells=False):
        if not self.key or self.pending or self.path:
            raise ValueError("Pick a cell and finish or cancel pending construction first")
        h = self.h
        stamp = h.p, self.key, tuple(self.keys), self.selected(), h.scope, self.pivot
        form = Form(self, "Move and turn cells" if cells else "Component movement")
        axes = None
        if cells:
            specs = [("Columns east",31,1), ("Rows south",31,1), ("Quarter turns clockwise",3,1)]
        else:
            axes = form.add("Axes", combo(["Parent","Block","World"]))
            specs = [("Δ"+k,8388607,128) for k in "XYZ"]+[("Δ heading",65535,16384)]
        fields = [form.add(title, spin(0,-limit,limit,step)) for title,limit,step in specs]
        info = form.add("",label(""))
        info.setTextInteractionFlags(Qt.TextSelectableByMouse)
        apply = form.buttons.button(QDialogButtonBox.Ok)
        apply.setText("Apply")
        def calculate():
            self.motion = []
            self.outlines = []
            values = [field.value() for field in fields]
            if cells:
                dx, dy, turn = values
                targets = turn_group(deepcopy(h.p), self.keys, turn, self.pivot, (dx,dy))
                self.outlines = targets
                return f"{len(targets)} cells · "+", ".join(targets[:16])
            changes, self.motion = part_delta(self.records, self.selected(), frame(h.p,self.key),
                                               values, axes.currentText())
            return "\n".join(f"{k} · world {old[:3]} → {new[:3]} · heading {new[3]}"
                             for k,old,new,_ in self.motion[:8])+"\nLocal lights require exact 128-unit steps."
        def update(*_):
            try:
                info.setText(calculate())
                apply.setEnabled(any(field.value() for field in fields))
            except (KeyError, ValueError, IndexError) as exc:
                info.setText("Stop · "+str(exc))
                apply.setEnabled(False)
            h.precision.repaint()
        if axes:
            axes.currentIndexChanged.connect(update)
        for field in fields:
            field.setKeyboardTracking(True)
            field.valueChanged.connect(update)
        update()
        try:
            if form.exec() and apply.isEnabled():
                if (h.p is not stamp[0] or stamp[1:] != (self.key,tuple(self.keys),self.selected(),h.scope,self.pivot)):
                    raise ValueError("Selection changed · preview again")
                values = [field.value() for field in fields]
                if cells:
                    self.move_group(values[0], values[1], values[2])
                else:
                    self.shift(*values, axes=axes.currentText())
        finally:
            self.motion = []
            self.outlines = []
            form.deleteLater()
            h.precision.repaint()

    def move_group(self, dx, dy, turn=0):
        if self.pending or self.path or not self.keys:
            raise ValueError("Finish the preview and select cells first")
        if not dx and not dy and not turn%4:
            return
        targets = []
        if self.mutate(lambda p:targets.extend(turn_group(p,self.keys,turn,self.pivot,(dx,dy)))):
            self.keys, self.key = targets, targets[-1]
            self.load()

    def square_at(self, view, pos):
        from terrain import location
        x,z = view.world(pos.x(), pos.y())
        hit = location(self.h.regions,x,z)
        if not hit or "%d/%d"%hit != self.key:
            return None
        cx,_,cz,angle = frame(self.h.p,self.key)
        a,b = rotate(x-cx,z-cz,-angle)
        square = int((a+65536)//16384), int((65535-b)//16384)
        return square if all(0<=v<8 for v in square) else None

    def pointer(self, view, pos):
        pt = self.square_at(view,pos) if pos is not None and self.key and not self.pending else None
        if pt != self.hover_square:
            self.hover_square = pt
            self.guide_stroke()

    def stroke_points(self):
        pts = list(self.path)
        if self.hover_square is not None and self.hover_square not in pts[-1:]:
            pts.append(self.hover_square)
        return pts

    def guide_stroke(self, *_):
        # Recompute only on crossing a pavement square or changing the recipe.
        # This pass never links the map or prepares a renderer resource.
        self.road_guides = {}
        pts = self.stroke_points()
        mode = self.stroke.currentText()
        if self.key and pts and mode!="Wall row":
            try:
                changed = self.design if self.stroke_token else recipe(self.h.p,self.key)
                if not self.stroke_token:
                    if mode in ("Supported bridge","Deck","Overpass","Ramp"):
                        changed = structure(changed,pts,mode)
                    else:
                        changed = draw(changed,pts,mode,self.amount.value())
                grid = roads(expand(changed))
                for x,y in stroke(pts):
                    square = grid[x,7-y]
                    code,t,height = square[3:] if self.upper.isChecked() else square[:3]
                    arrows = [(i,j,d>>4&3) for i in range(4) for j in range(4)
                              for d in manoeuvres(code,t,i,j)] if code else []
                    self.road_guides[x,y] = (code,height,arrows)
            except (KeyError, ValueError, IndexError, OSError):
                self.road_guides = {}
        self.h.precision.repaint()

    def overlay_guides(self, view, painter):
        if (not self.key or self.h.scope == "Objects" or not self.h.visible["Terrain"]
                or position(self.h.p,self.key)[0] != self.h.region_id):
            return
        from qt_handles import project
        painter.save()
        def line(start, end, ink, text="", dash=False):
            a,b = project(view,start), project(view,end)
            if a is None or b is None:
                return
            painter.setPen(QPen(QColor(ink),2,Qt.DashLine if dash else Qt.SolidLine))
            painter.drawLine(a,b)
            if text:
                painter.drawEllipse(b,3,3)
                offset = QPointF(5,-5)
                rect = painter.fontMetrics().boundingRect(text).adjusted(-3,-2,3,2)
                painter.fillRect(rect.translated((b+offset).toPoint()),QColor("#142435"))
                painter.drawText(b+offset,text)
        origin = frame(self.h.p,self.key)
        if self.street.active and view.view_key!="plan":
            key,side,target = self.street.active
            x,y,z,_ = frame(self.h.p,target)
            if self.street.pose:
                y = self.street.pose[2]*2048
            ready = self.street.accept.isEnabled()
            line(origin[:3],(x,y,z),"#68d8ff" if ready else "#ffbb60",
                 SIDES[side]+" → "+target+(" ✓" if ready else ""),not ready)
        for key in self.outlines:
            dest = frame(self.h.p,key)
            for side in range(4):
                a,b = STEP[side],STEP[(side+1)%4]
                start = dest[0]+(a[0]+b[0])*65536,dest[1],dest[2]-(a[1]+b[1])*65536
                end = dest[0]+(a[0]-b[0])*65536,dest[1],dest[2]-(a[1]-b[1])*65536
                line(start,end,"#64dbff",key if not side else "",True)
        points = list(self.motion)
        if self.inside and not points:
            for key in self.selected()[:8]:
                v = self.records.get(key)
                if v and v["kind"] in ("part","light"):
                    p = world(origin,v["pose"])
                    points.append((key,p,p,p[3]-v.get("yaw",0)))
        for key,old,new,basis in points[:32]:
            line(old[:3],new[:3],"#ffcf73",key,True)
            for axis,vector,ink in (("X",(8192,0,0),"#ff9080"),("Z",(0,0,8192),"#81caff"),("Y",(0,8192,0),"#a6ee84")):
                tip = world((*new[:3],basis),(*vector,0))
                line(new[:3],tip[:3],ink,axis)
        if self.tabs.currentIndex()==3:
            side = self.edge.currentIndex()
            for strip,left,right,flags in self.seam_rows:
                for n,y in enumerate(left):
                    if y is None:
                        continue
                    def endpoint(i):
                        dx,dz = rotate(i*16384-65536,65536,side*16384)
                        return origin[0]+dx,y,origin[2]+dz
                    name = ("Deck " if n else "Floor ")+str(y)
                    line(endpoint(strip-1),endpoint(strip),"#ff984c" if flags else ("#8de0fc" if n else "#98e89b"),
                         name if strip==4 and view.view_key!="plan" else "")
        if self.tabs.currentIndex()==2 and (self.path or self.hover_square is not None):
            pts = self.stroke_points()
            def centre(pt):
                code,height,_ = self.road_guides.get(pt,(0,0,[]))
                return world(origin,(pt[0]*16384-57344,height,57344-pt[1]*16384,0))[:3]
            try:
                line_points = stroke(pts)
                ok = len(set(line_points)) == len(line_points)
            except ValueError:
                line_points, ok = pts, False
            prev = None
            for pt in line_points:
                pos = centre(pt)
                code,_,arrows = self.road_guides.get(pt,(0,0,[]))
                deck = self.upper.isChecked()
                caption = str(pt)
                if pt in self.road_guides:
                    caption += " · no deck" if deck and not code else f" · {code} Y {pos[1]}"
                ink = "#73dcff" if ok and (self.road_guides or len(pts)==1 or self.stroke.currentText()=="Wall row") else "#ff9376"
                line(prev or pos,pos,ink,caption if pt in pts else "",pt==self.hover_square)
                if view.view_key=="plan" and view.zoom*4096>=7:
                    painter.setPen(QPen(QColor("#ffda70" if deck else "#a9f2be"),1))
                    for i,j,heading in arrows:
                        dx,dy = STEP[heading]
                        def lane(scale):
                            x = (pt[0]*4+i)*4096-63488+dx*scale
                            z = ((7-pt[1])*4+j)*4096-63488-dy*scale
                            return project(view,world(origin,(x,0,z,0))[:3])
                        a,b = lane(-1300),lane(1300)
                        v = (b-a)*.4
                        painter.drawLine(a,b)
                        for s in (-1,1):
                            painter.drawLine(b,b-v+QPointF(-v.y(),v.x())*(.6*s))
                prev = pos
        painter.restore()
