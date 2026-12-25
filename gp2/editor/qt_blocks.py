"""Retained construction browser and block inspector for the Qt workspace."""
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
import gc
import json
from threading import Event
import math
from pathlib import Path
from uuid import uuid4

from PySide6.QtCore import Qt, QTimer, QSignalBlocker
from PySide6.QtGui import QKeySequence
from PySide6.QtWidgets import (QTabWidget,QLineEdit,QCheckBox,QTreeWidget,QTreeWidgetItem,
    QInputDialog,QFileDialog,QMessageBox,QMenu,QAbstractItemView,QSplitter,QPlainTextEdit)

from block_library import Index, STEP, SIDES, edges, library
from block_link import preview
from block_checks import structure, constraints, explain, clearance, draw, trace
from construction import (fresh,edit,write,erase,expand,recipe,occupied,snapshot,turn_group,roads,
    by_square,position,neighbour,grid_key,prefab,publish,check_shelf,update,
    assembly,footprint,visible_recipe)
from custom_maps import custom_folder
from qt_common import button,column,row,combo,label,spin,scroll,Form
from qt_views import ModelPreview
from qt_city import Workshop
from qt_chrome import PanelDock
from city_actions import STROKES
from city_workshop import edge_filter, frame, part_delta, revision
from terrain import location
from world_assets import rotate

worker=ThreadPoolExecutor(max_workers=1,thread_name_prefix="city-catalogue")
cached=None
PAGE=120
BINDINGS={"Rotate block clockwise":"R","Rotate block anticlockwise":"Shift+R",
          "Place or enter block":"Enter","Raise block":"PgUp","Lower block":"PgDown",
          "Cancel block preview":"Esc","Previous placement":"[","Next placement":"]","Remove last segment":"Backspace",
          "Copy blocks":"Ctrl+C","Paste blocks":"Ctrl+V","Cut blocks":"Ctrl+X"}


class CatalogueScan:
    """One cancellation token per scan. The worker must never retain a Qt widget."""
    def __init__(self):
        self.stop = Event()
        self.progress = ""

    def report(self, n, total, name):
        self.progress = f"{n}/{total} · {name}"

    def run(self):
        # A cyclic collection triggered by the catalogue can finalise PySide
        # objects on this thread in the middle of a paint. The single worker
        # serialises scans. Let the UI timer collect while this job allocates.
        enabled = gc.isenabled()
        if enabled:
            gc.disable()
        try:
            return Index().build(self.report, self.stop.is_set)
        finally:
            if enabled:
                gc.enable()


class Browser(Workshop, PanelDock):
    def __init__(self,h):
        super().__init__("City construction",h)
        self.setObjectName("GPedConstruction")
        self.h=h
        self.key=None
        self.keys=[]
        self.pivot=None
        self.ghost=self.design=self.link=self.index=None
        self.pin_turn=self.pin_level=False
        self.rows=[]
        self.records={}
        self.memory=set()
        self.conflicts=[]
        self.handles=[]
        self.assembly=None
        self.ghosts={}
        self.return_view=None
        self.anchors=[]
        self.chain=[]
        self.shelf={}
        self.path=[]
        self.pending=False

        self.timer=QTimer(self)
        self.timer.timeout.connect(self.poll)
        self.delay=QTimer(self)
        self.delay.setSingleShot(True)
        self.delay.timeout.connect(self.refresh)
        panel,box=column()
        self.setWidget(scroll(panel))
        self.breadcrumb=label("Choose Block to pick a cell in Plan or 3D")
        box.addWidget(row(self.cmd("Block",lambda:h.enter_scope("Cells")),
                          self.cmd("Contents",lambda:h.enter_scope("Contents")),
                          self.cmd("Objects",lambda:h.set_tool("Select"))))
        pop_out = self.cmd("Pop out", lambda: self.setFloating(True))
        self.topLevelChanged.connect(pop_out.setHidden)
        box.addWidget(row(self.breadcrumb, pop_out))
        self.tabs=QTabWidget()
        box.addWidget(self.tabs,1)
        tab,tools=column()
        self.tabs.addTab(scroll(tab),"Library")
        self.scope=combo(["All","Recommended","My Prefabs","In Use","Recent","Favourites","Original review","Unavailable"])
        self.scope.setAccessibleName("Block collection")
        self.scale=combo(["Blocks","Sub-blocks","Pavement"])
        self.scale.setAccessibleName("Construction scale")
        tools.addWidget(row(self.scope,self.scale,self.cmd("★",self.star)))
        self.query=QLineEdit()
        self.query.setAccessibleName("Search block sources")
        self.query.setPlaceholderText("Source, number, bridge, unused…")
        self.query.setClearButtonEnabled(True)
        self.every=QCheckBox("Every source")
        self.empty=QCheckBox("Empty")
        tools.addWidget(row(self.query,self.every,self.empty))
        self.exits=QLineEdit()
        self.exits.setAccessibleName("Required and excluded exits")
        self.exits.setPlaceholderText("Exits E S, close -N")
        self.level=QCheckBox("Keep base")
        tools.addWidget(row(self.exits,self.level,self.cmd("Clear",self.clear)))
        self.fit_filter=combo(["Any evidence","Lanes","Floors","Both"])
        self.fit_filter.setMinimumContentsLength(12)
        self.fit_filter.setAccessibleName("Recommended edge match")
        self.fit_filter.currentIndexChanged.connect(self.refresh)
        self.fit_side=combo(["All neighbours","North only","East only","South only","West only"])
        self.fit_side.setMinimumContentsLength(14)
        self.fit_side.setAccessibleName("Recommended · edge at destination")
        self.fit_side.currentIndexChanged.connect(self.refresh)
        tools.addWidget(row(self.fit_side,self.fit_filter))
        self.count=label("Reading installed libraries…")
        self.count.setAccessibleName("Catalogue status")
        tools.addWidget(row(self.count,self.cmd("‹",lambda:self.page(-1)),self.cmd("›",lambda:self.page(1))))
        split=QSplitter(Qt.Vertical)
        tools.addWidget(split,1)
        self.tree=QTreeWidget()
        self.tree.setAccessibleName("Block sources and poses")
        self.tree.setObjectName("asset-list")
        self.tree.setHeaderLabels(["Source / pose","Features and evidence"])
        self.tree.setUniformRowHeights(True)
        self.tree.setColumnWidth(0,170)
        self.tree.setAlternatingRowColors(True)
        self.tree.setMouseTracking(True)
        self.tree.setToolTip("Select to preview · expand for other origins · double-click to place")
        self.hover=QTimer(self)
        self.hover.setSingleShot(True)
        self.hover.timeout.connect(self.hover_item)
        self.tree.itemEntered.connect(lambda *_:self.hover.start(280))
        split.addWidget(self.tree)
        self.viewer=ModelPreview(h,lambda msg:None)
        self.viewer.setMinimumHeight(100)
        split.addWidget(self.viewer)
        split.setMinimumHeight(265)
        split.setSizes([240,180])
        self.info=label("Drag to orbit · Wheel to zoom")
        self.info.setMaximumHeight(116)
        self.info.setTextInteractionFlags(Qt.TextSelectableByMouse)
        tools.addWidget(self.info)
        tools.addWidget(row(*[self.cmd(s,lambda side=i:self.extend(side)) for i,s in enumerate(SIDES)],
                            self.cmd("Best fit",self.best)))
        self.turn=combo(["0°","90°","180°","270°"])
        self.height=spin(0,-32,31)
        self.turn.setAccessibleName("Clockwise turn")
        self.height.setAccessibleName("Height steps")
        tools.addWidget(row(self.cmd("↶",lambda:self.rotate(-1)),self.turn,self.cmd("↷",lambda:self.rotate(1)),
                            label("Steps"),self.height,self.cmd("Cancel",self.dismiss)))
        self.independent=QCheckBox("Independent copy")
        self.use=self.cmd("Place",self.apply)
        self.repeat=QCheckBox("Repeat")
        self.continue_=QCheckBox("Continue")
        self.replace=self.cmd("Replace…",lambda:self.apply(True))
        tools.addWidget(row(self.use,self.replace,self.repeat,self.continue_,self.independent))
        tools.addWidget(row(self.cmd("Probe seams",self.probe),self.cmd("Pick as brush",self.brush),
                            self.cmd("Frame",self.frame),self.cmd("Reset view",self.viewer.reset_view)))
        self.build_inspector()
        self.build_tools()
        self.init_workshop()
        self.tabs.currentChanged.connect(self.scope_changed)
        self.tree.currentItemChanged.connect(lambda item,*_:self.select(item))
        self.tree.itemActivated.connect(lambda *_:h.invoke(self.apply))
        for w in (self.scope,self.scale):w.currentIndexChanged.connect(self.refresh)
        for w in (self.every,self.empty,self.level):w.toggled.connect(self.refresh)
        for w in (self.query,self.exits):w.textChanged.connect(lambda *_:self.delay.start(140))
        self.turn.activated.connect(lambda *_:self.manual(True))
        self.height.valueChanged.connect(lambda *_:self.manual(False))
        self.visibilityChanged.connect(self.visibility)
        h.addDockWidget(Qt.RightDockWidgetArea,self)
        self.setFloating(True)
        area=self.screen().availableGeometry()
        self.resize(min(550,area.width()-40),min(820,area.height()-60))
        self.start()

    def cmd(self,name,fn):
        control = button(name,lambda:self.h.invoke(fn))
        names = {"‹":"Previous block page", "›":"Next block page", "★":"Toggle block favourite",
                 "↶":"Rotate block anticlockwise", "↷":"Rotate block clockwise"}
        if name in names:
            control.setAccessibleName(names[name])
            control.setToolTip(names[name])
        return control

    def hover_item(self):
        if self.tree.underMouse():
            from PySide6.QtGui import QCursor
            item=self.tree.itemAt(self.tree.viewport().mapFromGlobal(QCursor.pos()))
            if item:self.tree.setCurrentItem(item)

    def start(self):
        global cached
        if cached is not None:
            self.index=cached
            self.refresh()
            return
        self.scan = CatalogueScan()
        self.task = worker.submit(self.scan.run)
        self.timer.start(75)

    def poll(self):
        global cached
        if not self.task.done():
            self.count.setText("Indexing "+self.scan.progress)
            if gc.get_count()[0] > gc.get_threshold()[0]:
                gc.collect(0)
            return
        self.timer.stop()
        try:
            self.index=self.task.result()
            if self.index:
                cached=self.index
                self.refresh()
        except Exception as exc:
            self.count.setText("Catalogue failed · reopen the browser to retry")
            self.info.setText(str(exc))

    def visibility(self,shown):
        # Hiding, docking and raising a library never arm or clear a map tool.
        if self.index is None and hasattr(self, "scan"):
            if not shown:
                self.scan.stop.set()
                self.task.cancel()
                self.timer.stop()
            elif self.scan.stop.is_set() or not self.timer.isActive():
                self.start()

    def dispose(self):
        if hasattr(self, "scan"):
            self.scan.stop.set()
            self.task.cancel()
        self.timer.stop()
        self.delay.stop()
        self.hover.stop()
        self.viewer.cleanup()
        self.h.removeDockWidget(self)
        self.deleteLater()

    def clear(self):
        self.query.clear()
        self.exits.clear()
        self.level.setChecked(False)
        self.empty.setChecked(False)
        self.every.setChecked(False)
        self.fit_filter.setCurrentIndex(0)
        self.fit_side.setCurrentIndex(0)

    def set_pose(self,t,h):
        with QSignalBlocker(self.height),QSignalBlocker(self.turn):
            self.turn.setCurrentIndex(t)
            self.height.setValue(h)

    def manual(self,turn):
        self.pin_turn|=turn
        self.pin_level|=not turn
        self.h.invoke(self.show_design)

    def brush(self):
        if self.path:raise ValueError("Finish or cancel this stroke first")
        if not self.design:raise ValueError("Select a source")
        self.h.enter_scope("Cells")
        self.pending=True
        self.show_design()

    def frame(self):
        self.h.focus()

    def legacy_frame(self):
        from perspective import block_centre, UNIT
        if not self.key:return
        x,z=block_centre(self.h.region(),int(self.key.split("/")[1]))
        v=self.h.perspective
        m=self.h.map
        m.pending_fit=False
        if self.inside and self.selected():
            dx,dy,dz,yaw=self.records[self.selected()[-1]]["pose"]
            turn=self.turn.currentIndex()*16384
            dx,dz=rotate(dx,dz,turn)
            obj=dict(x=x+dx,y=dy+self.height.value()*2048,z=z+dz,yaw=yaw+turn)
            v.frame_object(obj)
            m.cx,m.cz=obj["x"],obj["z"]
            m.zoom=max(.003,m.zoom)
            for pane in self.h.elevations.values():
                pane.frame(obj)
            self.h.redraw()
            return
        self.h.map.cx,self.h.map.cz=x,z
        self.h.map.zoom=min(self.h.map.width(),self.h.map.height())/(3*131072)
        view=self.h.perspective
        view.eye[:]=[x/UNIT-4,self.height.value()/8+9,z/UNIT-8]
        view.pitch=-.74
        view.yaw=.46
        for pane in self.h.elevations.values():
            pane.centre=(x if pane.axis=="x" else z,self.height.value()*2048+32768)
            pane.zoom=self.h.map.zoom
        self.h.redraw()

    def back(self):
        if not self.return_view:raise ValueError("Frame a cell first")
        self.h.camera.restore(self.return_view)
        self.return_view=None

    def probe(self):
        from block_checks import native_probes
        from collections import Counter
        if not self.key:raise ValueError("Select the destination cell")
        if self.h.script.document().isModified():raise ValueError("Resolve the script draft first")
        p=self.reviewed_map()
        keys=list(self.ghosts) if self.assembly else [self.key]
        result=native_probes(p,keys)
        details=[f"{k} · {r}" for k,r in result]
        counts=Counter(r for _,r in result)
        details.insert(0, ("Preview " if self.pending else "Map ")+revision(p)+" · 24 straight advances per row")
        self.info.setText(details[0]+" · "+(" · ".join(f"{n} {r}" for r,n in counts.items()) or "No shared lanes"))
        self.info.setToolTip("\n".join(details))
        self.output.setPlainText("\n".join(details))
        if result:
            report=QMessageBox(self)
            report.setWindowTitle("Native road samples")
            report.setText(self.info.text())
            report.setInformativeText("24 straight advances per sample. Inspect junctions and slopes separately.")
            report.setDetailedText("\n".join(details))
            report.show()
            self.report=report

    def best(self):
        self.pin_turn=self.pin_level=False
        if self.rows:self.tree.setCurrentItem(self.tree.topLevelItem(0));self.select(self.tree.currentItem())

    def refs(self,name):
        return self.h.prefs.value("city/"+name,[],type=list)

    def star(self):
        if self.design:
            ref=self.design["source"]
            values=self.refs("stars")
            self.h.prefs.setValue("city/stars",[x for x in values if x!=ref] if ref in values else values+[ref])
            self.refresh()

    def refresh(self,*_):
        if self.index is None:return
        try:self.populate()
        except Exception as exc:self.info.setText(str(exc))

    def populate(self):
        index=self.index
        scope=self.scope.currentText()
        self.hover.stop()  # Never apply an old hover to the replacement first page.
        self.count.setToolTip("\n".join(f"{name} · {error}" for name,error in index.cache_errors.items()))
        search = None
        depth=self.scale.currentIndex()
        self.fit_filter.setEnabled(scope=="Recommended" and not depth)
        self.fit_side.setEnabled(scope=="Recommended" and not depth)
        p=self.h.p
        self.anchors=constraints(p,self.key,index) if self.key else getattr(self,"anchors",[])
        matches={}
        profiles={}
        self.locals={}
        if not depth and scope in ("Recommended","In Use"):
            for key,record in p.get("blocks",{}).items():
                design=record["recipe"]
                if design["patches"]:self.locals["Cell "+key]=design
            if scope=="Recommended":
                for path in sorted((custom_folder().parent/"Prefabs").glob("*.gpedprefab")):
                    try:
                        item=read_file(path)
                        if "recipe" in item:
                            self.shelf[path.stem]=item
                            self.locals["Prefab "+path.stem]=item["recipe"]
                    except (OSError,ValueError,TypeError,KeyError,IndexError):continue
        if scope=="Unavailable":
            self.count.setText(f"{len(index.errors)} sources unavailable")
            self.rows=[]
            self.page(0)
            self.info.setText("All indexed libraries available" if not index.errors else
                "\n".join(f"{k} · {v}" for k,v in index.errors.items() if self.query.text().lower() in (k+str(v)).lower()))
            self.info.setToolTip(self.info.text())
            return
        if scope=="My Prefabs":
            self.shelf={}
            for path in sorted((custom_folder().parent/"Prefabs").glob("*.gpedprefab")):
                try:self.shelf[path.stem]=read_file(path)
                except Exception as exc:self.info.setText(f"{path.name} · {exc}")
            source=[(s,0,0) for s in self.shelf]
        elif depth:source=[(r,0,0) for r in index.parts[depth-1]]
        elif scope=="Recommended":
            if getattr(self,"browse_anchor",None):self.anchors=[self.browse_anchor]
            side=self.fit_side.currentIndex()-1
            targets=[a for a in self.anchors if side<0 or (a[1]+2)%4==side]
            lock = self.height.value() if self.level.isChecked() else None
            # A single stock result page-set. Always rescan the prefab shelf
            # and neighbouring recipes first. Never cache local designs.
            if not self.locals:
                search = (index, tuple(targets), lock, self.fit_filter.currentIndex(),
                          self.query.text(), self.exits.text(), self.empty.isChecked(),
                          self.every.isChecked())
                if search == getattr(self, "_last_search", None):
                    self.rows, text = self._last_results
                    self.present_rows(text)
                    return
            matches=index.candidates(targets,lock)
            if self.locals:
                extra=Index()
                for name,d in self.locals.items():
                    try:side_data=edges(roads(expand(d)))
                    except (KeyError,ValueError,IndexError,OSError):continue
                    profiles[name]=side_data
                    extra.add(name,dict(rows=[(name,0,1,0,"",side_data)],parts=[[],[]],original=[],fingerprint=""))
                anchors=[(ref,side,r,h,e or index.rows[ref][-1]) for ref,side,r,h,e in targets]
                local=extra.candidates(anchors,self.height.value() if self.level.isChecked() else None)
                matches.update({(k[:-2],r,h):v for (k,r,h),v in local.items()})
            if self.fit_filter.currentIndex():
                fits=edge_filter(targets,index,self.fit_filter.currentText())
                def eligible(pose):
                    ref,t,h = pose
                    sides = profiles[ref] if ref in profiles else index.rows[ref][-1]
                    return fits(sides,t,h)
                matches = {pose:tags for pose,tags in matches.items() if eligible(pose)}
            source=sorted(matches,key=lambda pose:("original" not in matches[pose],"lanes" not in matches[pose],
                           "floor" not in matches[pose],abs(pose[2]),pose))
        elif scope=="Original review":
            source=[]
            for (ref,side),hits in index.original.items():
                a=index.rows[ref][-1][side]
                from block_checks import compare
                for (dest,t,h),n in hits.items():
                    msg,rows=compare(a,index.rows[dest][-1][(side+2-t)%4],h)
                    if rows:
                        pose=(dest,t,h)
                        source.append((dest,t,h,ref,side,n,msg))
        else:
            refs={"In Use":sorted({recipe(p,k)["source"] for k in p["cells"]}),
                  "Favourites":self.refs("stars"),"Recent":self.refs("recent")}.get(scope)
            if scope=="In Use":refs+=list(self.locals)
            source=[(r,0,0) for r in (refs if refs is not None else ["Flat/0",*index.rows])]
        query=self.query.text().lower().split()
        filters=self.exits.text().upper().split()
        rows={}
        total=hidden=0
        for pose in source:
            ref,t,h=pose[:3]
            group=ref
            description="Flat starter"
            if scope=="My Prefabs":
                entry=self.shelf[ref]
                description=(f"{len(entry['members'])} blocks" if "members" in entry else entry["recipe"]["source"])
            elif depth:
                group=index.parts[depth-1][ref]
                description=self.scale.currentText()
                if depth==2:
                    code=int(ref.split("/")[1])
                    description+=f" · road {(code-1)%50+1 if code else 0}"
            elif ref in self.locals:
                d=self.locals[ref]
                if filters:
                    if ref not in profiles:profiles[ref]=edges(roads(expand(d)))
                    sides=profiles[ref]
                if filters and any((f[-1] in SIDES and bool(sides[(SIDES.index(f[-1])-t)%4][1])==f.startswith("-")) for f in filters):continue
                description=d["source"]+" · "+" ".join(sorted(matches.get(pose,())))+" · local design"
            elif ref in index.rows:
                group,uses,num,lamps,tags,sides=index.rows[ref]
                if not num and not self.empty.isChecked() and scope!="Original review":hidden+=1;continue
                if filters and any((f[-1] in SIDES and bool(sides[(SIDES.index(f[-1])-t)%4][1])==f.startswith("-")) for f in filters):continue
                desc=" ".join(sorted(matches.get(pose,())))
                description=f"{desc} {tags} · {uses} uses · {num} parts · {lamps} lights"
                if scope=="Original review":
                    _,_,_,origin,side,n,msg=pose
                    description=f"{origin} {SIDES[side]} ×{n} · {msg}"
                    group=pose
            elif ref!="Flat/0":continue
            if not all(q in (ref+" "+description).lower() for q in query):continue
            total+=1
            rows.setdefault((ref if self.every.isChecked() else group,t,h),[]).append((pose[:3],description))
        self.rows=list(rows.values())
        text = (f"{len(rows):,} groups · {total:,} poses · {hidden} hidden" +
                (f" · {len(index.errors)} sources unavailable" if index.errors else "") +
                (" · cache write failed" if index.cache_errors else ""))
        if search is not None:
            self._last_search = search
            self._last_results = self.rows, text
        self.present_rows(text)

    def present_rows(self, text):
        self.offset=0
        self.count.setText(text)
        self.page(0)
        if not self.rows:self.info.setText("No common pose. Clear exit or height locks, or use All to inspect a transition.")
        elif self.info.text().startswith("No common pose."):self.info.setText("Choose a source to inspect the preview.")

    def page(self,delta):
        self.offset=max(0,min(max(0,(len(self.rows)-1)//PAGE*PAGE),getattr(self,"offset",0)+PAGE*delta))
        with QSignalBlocker(self.tree):
            self.tree.clear()
            for group in self.rows[self.offset:self.offset+PAGE]:
                head=None
                for (ref,t,h),desc in group:
                    item=QTreeWidgetItem([f"{ref}  {t*90}°  {h:+d}"+(f"  ×{len(group)}" if not head and len(group)>1 else ""),desc])
                    item.setData(0,Qt.UserRole,(ref,t,h))
                    item.setToolTip(1,desc)
                    if head is None:
                        self.tree.addTopLevelItem(item)
                        head=item
                    else:head.addChild(item)
        self.tree.setHeaderLabels([f"Source · page {self.offset//PAGE+1}/{max(1,math.ceil(len(self.rows)/PAGE))}","Features and evidence"])

    def select(self,item):
        if item is None:return
        def choose():
            ref,t,h=item.data(0,Qt.UserRole)
            self.link=self.assembly=None
            if self.scope.currentText()=="My Prefabs":
                t,h=self.use_prefab(self.shelf[ref])
            elif ref in self.locals:
                self.design=deepcopy(self.locals[ref])
                if ref.startswith("Prefab "):self.link=self.shelf[ref[7:]]
            elif self.scale.currentIndex():
                d=deepcopy(recipe(self.h.p,self.key)) if self.key else fresh("Flat/0")
                if self.key:self.link=self.h.p.get("blocks",{}).get(self.key,{}).get("link")
                path=self.part_path(d)
                owner=expand(d)[path]
                if owner.get("locked"):raise ValueError(f"{path} is locked")
                if ref!=owner["source"]:guard_children(d,path)
                d["patches"].setdefault(path,{})["source"]=ref
                self.design=d
                if self.key:_,t,h=self.h.p["cells"].get(self.key,[0,0,0])
            else:self.design=fresh(ref)
            self.pending=True
            self.set_pose(self.turn.currentIndex() if self.pin_turn else t,self.height.value() if self.pin_level else h)
            self.show_design()
        def preview_choice():
            try:
                choose()
            except Exception:
                # A refused replacement must not attach an old ghost to another pin.
                self.dismiss()
                raise
        self.h.invoke(preview_choice)

    def part_path(self,d):
        path=by_square(expand(d))[self.x.value(),self.y.value()]
        return "m/"+path.split("/")[1] if self.scale.currentIndex()==1 else path

    def show_design(self):
        if not self.design:return
        t,h=self.turn.currentIndex(),self.height.value()
        self.ghost=None
        self.ghosts={}
        token=snapshot(visible_recipe(self.design))
        dest=preview(token)
        pieces=[(dest,t,(0,h/8,0))]
        notes=[]
        self.conflicts=[]
        if self.assembly and self.key:
            reg,x,y=position(self.h.p,self.key)
            places=footprint(self.h.p,self.key,self.assembly,t,h)
            draft=deepcopy(self.h.p)
            for cell,(item,r,level) in places.items():
                write(draft,cell,item["recipe"],r,level,replace=True)
                _,a,b=position(draft,cell)
                local=snapshot(visible_recipe(item["recipe"]))
                if cell!=self.key:pieces.append((preview(local),r,((a-x)*8,level/8,(y-b)*8)))
                self.ghosts[cell]=(0,r,level,local)
                if occupied(self.h.p,cell):notes.append(f"{cell} occupied")
            if self.index:
                for cell,(item,r,level) in places.items():
                    for side,msg,rows in explain(self.index,constraints(draft,cell,self.index),item["recipe"],r,level):
                        if rows:
                            notes.append(cell+" · "+msg)
                            self.conflicts.append((side,rows))
            notes.insert(0,f"{len(places)} cells · {len(self.conflicts)} lane warnings")
        elif self.index:
            for side,msg,rows in explain(self.index,self.anchors,self.design,t,h):
                notes.append(msg)
                if rows:self.conflicts.append((side,rows))
            for ref,side,r,level,_ in self.anchors:
                dx,dy=STEP[side]
                d=recipe(self.h.p,neighbour(self.h.p,self.key,(side+2)%4)) if self.key else self.detached_anchor
                pieces.append((preview(snapshot(d)),r,(-dx*8,level/8,dy*8)))
        self.viewer.set_blocks(pieces)
        if self.pending and self.key:
            self.ghost=(0,t,h,token)
            self.ghosts[self.key]=self.ghost
        for path,v in self.design["patches"].items():
            if path.startswith("closure/"):notes.append(f"{path[-1]} closed · {v['reason']}")
        self.info.setToolTip("\n".join(notes))
        if self.pending and self.key and occupied(self.h.p,self.key):
            notes.insert(0,"Occupied · Replace requires confirmation")
        if self.tabs.currentIndex()==3:self.read_seam()
        self.info.setText("\n".join([f"{self.design['source']} · {t*90}° · Y {h*2048} · clearance unverified",*notes]))
        self.h.update_commands()
        self.h.redraw()

    def dismiss(self):
        if self.key:self.load()
        else:
            self.cancel()
            self.design=self.link=None
            self.info.setText("Choose a source")
            self.h.update_commands()

    def cancel(self):
        self.stroke_token=None
        self.hover_square=None
        self.road_guides={}
        self.report_revision=None
        self.seam_rows=[]
        self.pending=False
        self.assembly=None
        self.ghosts={}
        self.ghost=None
        self.pin_turn=self.pin_level=False
        self.conflicts=[]
        self.path=[]
        self.route.setText("Pick endpoints and bends in Plan, or enter them here.")
        self.h.precision.repaint()
        self.h.redraw()

    def pick(self,key,extend=False,inside=False):
        self.cancel()
        self.browse_anchor=None
        if not extend:self.keys=[]
        if key in self.keys:self.keys.remove(key)
        else:self.keys.append(key)
        self.key=self.keys[-1] if self.keys else None
        if not extend:self.pivot=None
        if not self.key:
            self.breadcrumb.setText("No cell selected")
            self.design=None
            with QSignalBlocker(self.parts):
                self.parts.clear()
            self.records={}
            self.anchors=[]
            self.link=None
            self.component_info()
            self.read_seam()
            self.h.update_commands()
            self.refresh()
            self.h.redraw()
            return
        with QSignalBlocker(self.tabs):
            tab = self.tabs.currentIndex()
            keep = tab==3 or tab==2 and self.mode in ("Road","Paint")
            self.tabs.setCurrentIndex(1 if inside else tab if keep else 0)
        self.h.set_scope("Contents" if inside else "Cells")
        self.load()

    def retain_catalogue(self, previous):
        """An Objects edit leaves the selected City source and its neighbours alone."""
        p = self.h.p
        if (previous is None or self.h.scope != "Objects" or self.pending or self.path
                or self.ghost or self.tabs.currentIndex() != 0 or not self.design
                or position(p, self.key)[0] != self.h.region_id):
            return False
        for key in ("version", "environment", "districts", "cells", "details", "blocks", "fill"):
            if previous.get(key) != p.get(key):
                return False
        design = recipe(p, self.key)
        if self.design != design:
            return False
        self.design = design
        self.link = p.get("blocks", {}).get(self.key, {}).get("link")
        self.report_revision = None
        return True

    def load(self):
        if not self.key:return
        if position(self.h.p,self.key)[0]!=self.h.region_id:return
        p=self.h.p
        self.cancel()
        self.design=recipe(p,self.key)
        self.link=p.get("blocks",{}).get(self.key,{}).get("link")
        self.breadcrumb.setText(f"{p['districts'][position(p,self.key)[0]]['name']} › {self.key} › {self.design['source']}"+
             (" · linked" if self.link else "")+f" · {len(self.keys)} selected")
        self.set_pose(*p["cells"].get(self.key,[0,0,0])[1:])
        self.refresh()
        with QSignalBlocker(self.parts):
            self.parts.clear()
        self.records={}
        try:
            self.records=expand(self.design)
            self.list_parts()
            self.show_design()
        except Exception as exc:
            self.info.setText("Unresolved block · "+str(exc))
            if self.tabs.currentIndex()==3:self.read_seam()
        self.component_info()
        self.h.update_commands()

    def extend(self,side):
        if not self.design or not self.index:return
        if self.key:
            dest=neighbour(self.h.p,self.key,side)
            self.pick(dest)
        else:
            self.detached_anchor=deepcopy(self.design)
            self.browse_anchor=(self.design["source"],side,self.turn.currentIndex(),self.height.value(),
                                edges(roads(expand(self.design))) if self.design["patches"] or self.design["source"] not in self.index.rows else None)
        self.scale.setCurrentIndex(0)
        self.scope.setCurrentText("Recommended")
        self.refresh()
        self.best()

    def mutate(self,fn):
        if self.h.scope=="Objects":raise ValueError("Choose Block or Contents first")
        if not self.key:raise ValueError("Select a cell first")
        if self.h.script.document().isModified():
            raise ValueError("Apply or discard the script draft before construction")
        if position(self.h.p,self.key)[0]!=self.h.region_id or self.h.running:
            raise ValueError("Construction target changed")
        if self.h.locked["Terrain"] or not self.h.visible["Terrain"]:raise ValueError("Show and unlock Terrain first")
        return self.h.change(fn)

    def retarget(self,key):
        if self.path:raise ValueError("Finish or cancel this 8 × 8 stroke first")
        self.key=key
        self.keys=[key]
        self.browse_anchor=None
        self.refresh()
        self.show_design()
        self.breadcrumb.setText(f"Preview at {key} · Enter to place")
        self.h.update_commands()

    def apply(self,replace=False):
        if self.h.scope!="Cells":
            self.h.notice("Choose Block to target a cell before placing.")
            return
        if not self.design or not self.key:
            self.h.notice("Select a design and a destination in Plan or 3D.")
            return
        p=self.h.p
        key=self.key
        if self.path and self.stroke_token is None:raise ValueError("Preview the stroke first")
        if self.stroke_token is not None:
            self.accept_stroke()
            return
        if self.pending and not self.ghost:self.show_design()
        def target():
            return (id(self.h.p),self.key,id(self.design),id(self.assembly),id(self.link),
                    self.turn.currentIndex(),self.height.value(),self.independent.isChecked(),self.pending)
        stamp=target()
        if self.assembly:
            places=footprint(p,key,self.assembly,self.turn.currentIndex(),self.height.value())
            taken=[cell for cell in places if occupied(p,cell)]
            if taken and not replace:raise ValueError("Occupied footprint · "+", ".join(taken)+" · use Replace")
            if taken and QMessageBox.question(self,"Replace occupied cells","Replace all local edits in "+", ".join(taken)+"?")!=QMessageBox.Yes:return
            if self.conflicts and QMessageBox.question(self,"Lane mismatch",self.info.toolTip()+"\nPlace anyway?")!=QMessageBox.Yes:return
            if stamp!=target():raise ValueError("Placement changed · review the footprint again")
            def place_all(q):
                for cell,(item,r,h) in places.items():
                    write(q,cell,item["recipe"],r,h,replace=replace,link=None if self.independent.isChecked() else item)
            if self.mutate(place_all):
                self.keys=list(places)
                self.load()
            return
        if self.pending and occupied(p,key):
            if not replace:raise ValueError("Occupied cell. Inspect the preview and use Replace to confirm.")
            old=recipe(p,key)
            if QMessageBox.question(self,"Replace block",f"Replace {old['source']} and its {len(old['patches'])} local edits at {key}?")!=QMessageBox.Yes:return
        if self.conflicts and QMessageBox.question(self,"Lane mismatch",self.info.text()+"\nPlace anyway?")!=QMessageBox.Yes:return
        if stamp!=target():raise ValueError("Placement changed · preview again")
        d,t,h,link=self.design,self.turn.currentIndex(),self.height.value(),self.link
        def commit(q):
            if not self.pending and occupied(q,key):
                q["cells"].setdefault(key,[0,0,0])[1:]=[t,h]
            else:write(q,key,d,t,h,replace=replace,link=None if self.independent.isChecked() else link)
        if self.mutate(commit):
            self.h.prefs.setValue("city/recent",list(dict.fromkeys([d["source"],*self.refs("recent")]))[:80])
            if p is not self.h.p:self.chain=(self.chain+[(p,self.h.p)])[-80:]
            self.load()
            if self.continue_.isChecked():
                exits=[]
                for i,(_,lanes) in enumerate(edges(roads(expand(d)))):
                    try:
                        if lanes and not occupied(self.h.p,neighbour(self.h.p,key,(i+t)%4)):exits.append((i+t)%4)
                    except ValueError:pass
                if len(exits)==1:self.extend(exits[0])
                else:self.info.setText("Pick the next edge · "+" ".join(SIDES[i] for i in exits))
            elif self.repeat.isChecked():self.pending=True

    def rotate(self,delta):
        if self.path:raise ValueError("Finish or cancel the stroke before turning")
        if not self.pending and not self.keys:raise ValueError("Pick a cell first")
        if self.pending:
            self.turn.setCurrentIndex((self.turn.currentIndex()+delta)%4)
            self.manual(True)
        else:
            targets=[]
            if self.mutate(lambda p:targets.extend(turn_group(p,self.keys,delta,self.pivot))):
                self.keys=targets
                self.key=targets[-1]
                self.load()

    def keyboard(self,name):
        if name=="Esc":
            if self.pending or self.path:self.cancel();self.load()
            elif self.inside:self.h.enter_scope("Cells")
            else:self.h.set_tool("Select")
        elif name in ("R","Shift+R"):self.rotate(1 if name=="R" else -1)
        elif name=="Enter":
            if self.path and not self.pending:self.stroke_preview()
            elif self.stroke_token is not None:self.h.notice("Review the preview, then click Accept")
            elif self.pending:self.apply()
            else:self.h.enter_scope("Contents")
        elif name in ("PgUp","PgDown"):
            if self.path:raise ValueError("Finish or cancel the stroke before lifting")
            self.height.setValue(self.height.value()+(1 if name=="PgUp" else -1))
            if not self.pending:self.apply()
        elif name in ("[","]"):
            if self.path:raise ValueError("Finish or cancel this stroke first")
            index=self.tree.indexOfTopLevelItem(self.tree.currentItem())+(1 if name=="]" else -1)
            if index>=self.tree.topLevelItemCount():self.page(1);index=0
            if index<0:self.page(-1);index=self.tree.topLevelItemCount()-1
            self.tree.setCurrentItem(self.tree.topLevelItem(index))
        elif name in ("Ctrl+C","Ctrl+X","Ctrl+V") and self.inside:
            if name=="Ctrl+V":self.paste_parts()
            else:self.copy_parts(name=="Ctrl+X")
        elif name=="Ctrl+C":self.copy()
        elif name=="Ctrl+X":self.cut()
        elif name=="Ctrl+V":self.paste()
        elif name=="Backspace" and self.path:
            self.reset_stroke()
            self.path.pop()
            self.path_label()
        elif name=="Backspace" and self.chain and self.chain[-1][1] is self.h.p:
            self.h.undo(False)
            self.chain.pop()

    def overlay(self,view,cr):
        from canvas import colour,text_at
        self.handles=[]
        if self.h.scope=="Objects":return
        r=self.h.region()
        accent = view.colours.selection
        w=131072*view.zoom
        for key in self.keys:
            reg,col,rownum=position(self.h.p,key)
            if reg!=self.h.region_id:continue
            x,y=view.screen(r.x+131072*col,r.z+131072*(r.rows-rownum))
            colour(cr,accent or "#45ceff",.18 if self.ghost else .08)
            cr.rectangle(x,y,w,w);cr.fill_preserve()
            colour(cr,accent or "#65d7ff");cr.set_line_width(2);cr.stroke()
            if key!=self.key:continue
            if w>38 and not self.inside and self.tabs.currentIndex()!=2:
                for i,(dx,dy) in enumerate((*STEP,(.72,-.72))):
                    px=x+w*(.5+.49*dx);py=y+w*(.5+.49*dy)
                    self.handles.append((px,py,i))
                    colour(cr,"#125075");cr.arc(px,py,8,0,math.tau);cr.fill()
                    text_at(cr,px-4,py+4,"NESW↻"[i],11,"#ffffff")
            for side,rows in self.conflicts:
                dx,dy=STEP[side]
                colour(cr,"#a30000" if view.colours.light else "#ff804b")
                for i in rows:
                    a=(i-.5)/8-.5
                    cr.arc(x+w*(.5-.5*dx-a*dy),y+w*(.5-.5*dy+a*dx),4,0,math.tau);cr.fill()
            if self.inside:
                selected=set(self.selected())
                normal = view.colours.link if view.colours.light else "#6bd5dc"
                for path,v in self.records.items():
                    if v.get("hidden") or v["kind"] not in ("part","light"):continue
                    a,_,b,_=v["pose"]
                    a,b=rotate(a,b,self.turn.currentIndex()*16384)
                    colour(cr,(accent or "#fecd54") if path in selected else normal,.9)
                    cr.arc(x+w/2+a*view.zoom,y+w/2-b*view.zoom,4 if path in selected else 2,0,math.tau)
                    cr.fill()

    def build_inspector(self):
        panel,box=column()
        self.tabs.addTab(scroll(panel),"Contents")
        self.filter=QLineEdit()
        self.filter.setPlaceholderText("Find 5832, m/8, light, part, group…")
        self.filter.setClearButtonEnabled(True)
        self.filter.textChanged.connect(self.list_parts)
        box.addWidget(self.filter)
        self.parts=QTreeWidget()
        self.parts.setObjectName("asset-list")
        self.parts.setMinimumHeight(165)
        self.parts.setColumnWidth(0,145)
        self.parts.setHeaderLabels(["Owner / part","Source · local pose"])
        self.parts.setSelectionMode(QAbstractItemView.ExtendedSelection)
        self.parts.setAlternatingRowColors(True)
        self.pose_label=label("Select a model or light")
        self.parts.itemSelectionChanged.connect(self.component_info)
        self.parts.itemSelectionChanged.connect(self.h.redraw)
        self.parts.itemSelectionChanged.connect(self.h.update_commands)
        self.parts.itemDoubleClicked.connect(lambda *_:self.h.invoke(self.properties))
        box.addWidget(self.parts,1)
        box.addWidget(self.pose_label)
        box.addWidget(row(self.cmd("Previous owner",self.cycle_back), self.cmd("Next owner",self.cycle),
                          self.cmd("Frame",self.frame)))
        self.sets=combo(["All","Invert","Matching","Group","Memorise","Recall","Union","Intersect","Subtract","Owner"])
        box.addWidget(row(self.sets,self.cmd("Select",self.set_selection),self.cmd("Properties…",self.properties)))
        box.addWidget(row(self.cmd("Move…",self.transform),self.cmd("Duplicate",self.duplicate),self.cmd("Delete",self.delete_parts),
                          self.cmd("Add light",self.light)))
        box.addWidget(row(self.cmd("Group…",self.group),self.cmd("Lock",lambda:self.flag("locked")),
                          self.cmd("Hide",lambda:self.flag("hidden")),self.cmd("Show all",self.show_all)))
        box.addWidget(row(self.cmd("Copy parts",self.copy_parts),self.cmd("Paste parts",self.paste_parts),
                          self.cmd("Save parts…",self.save_parts)))
        box.addWidget(row(self.cmd("Mesh and surfaces…",self.mesh),self.cmd("Revert selection",self.revert_parts)))
        box.addWidget(label("Shift or Ctrl to extend · Double-click for exact values · Hidden items remain in the build"))

    def build_tools(self):
        panel,box=column()
        self.tabs.addTab(scroll(panel),"Build")
        box.addWidget(label("Pavement · local column and row from north-west"))
        self.x=spin(0,0,7)
        self.y=spin(0,0,7)
        self.x.setPrefix("X ")
        self.y.setPrefix("Row ")
        self.upper=QCheckBox("Deck")
        self.upper.toggled.connect(self.guide_stroke)
        box.addWidget(row(self.x,self.y,self.upper,self.cmd("Trace lanes",self.lanes)))
        self.stroke=combo(STROKES)
        self.stroke.setMinimumContentsLength(max(map(len,STROKES)))
        for w,desc in ((self.x,"Local column"),(self.y,"Local row"),(self.stroke,"Construction stroke")):
            w.setAccessibleName(desc)
        self.amount=spin(2048,-65536,65536,128)
        self.amount.setAccessibleName("Floor units")
        self.amount.valueChanged.connect(self.reset_stroke)
        self.stroke.currentIndexChanged.connect(self.reset_stroke)
        box.addWidget(row(self.stroke,self.amount,self.cmd("Pin point",self.pin)))
        self.route=label("Pick endpoints and bends in Plan, or enter them here.")
        box.addWidget(self.route)
        box.addWidget(row(self.cmd("Preview stroke",self.stroke_preview),self.cmd("Accept",self.accept_stroke),self.cmd("Cancel",self.load)))
        box.addWidget(label("City selection · Shift-click blocks in Plan"))
        box.addWidget(row(self.cmd("Pivot…",self.choose_pivot),self.cmd("Rotate ↻",lambda:self.rotate(1)),
                          self.cmd("Cut",self.cut),self.cmd("Copy",self.copy),self.cmd("Paste here",self.paste)))
        box.addWidget(row(self.cmd("Save prefab…",self.export),self.cmd("Import…",self.import_),
                          self.cmd("Update linked…",self.relink)))
        box.addWidget(row(self.cmd("Unlink",self.unlink),self.cmd("Explode",self.explode),
                          self.cmd("Revert to prefab",self.revert_link)))
        box.addWidget(row(self.cmd("Check selection",self.check),self.cmd("Connections",self.joins),
                          self.cmd("Build all",self.build_all)))
        box.addWidget(row(self.cmd("Play from here",self.play_here),self.cmd("Classic copy…",self.save_classic),
                          self.cmd("Mark closure…",self.closure)))
        box.addWidget(row(self.cmd("Move cells…",self.move_cells),self.cmd("Return to view",self.back),
                          self.cmd("Build changed",self.build_changed)))
        self.issues=QTreeWidget()
        self.issues.setHeaderLabels(["Cell","Connection report · activate to frame"])
        self.issues.setColumnWidth(0,65)
        self.issues.setMinimumHeight(105)
        self.issues.itemActivated.connect(lambda item,*_:self.h.invoke(lambda:self.visit(item.text(0))))
        box.addWidget(self.issues)
        self.output=QPlainTextEdit()
        self.output.setReadOnly(True)
        self.output.setMinimumHeight(150)
        box.addWidget(self.output)

    @property
    def inside(self):
        return self.h.scope == "Contents"

    def scope_changed(self,index):
        if index not in (0,3) and self.pending:
            self.dismiss()
        if index!=2 and self.path and index!=3:
            self.dismiss()
        if index==0 and self.mode!="Prefab":self.mode="Block"
        if index==2:self.mode="Paint" if self.stroke.currentIndex()>=8 else "Road"
        if index == 1:
            self.h.set_scope("Contents")
        elif index in (2,3) or self.h.scope != "Objects":
            self.h.set_scope("Cells")
        if index==3:
            self.mode="Block"
            self.read_seam()
        self.h.update_commands()
        self.h.precision.repaint()
        self.h.redraw()

    def selected(self):
        return [v.text(0) for v in self.parts.selectedItems()]

    def list_parts(self,*_):
        keep=set(self.selected())
        with QSignalBlocker(self.parts):
            self.parts.clear()
            for key,v in self.records.items():
                if key=="block" or v.get("hidden"):continue
                title=f"{v['kind']} {v.get('source','')} · {v.get('group','')} · {v['pose']}"
                if self.filter.text().lower() not in (key+" "+title).lower():continue
                item=QTreeWidgetItem([key,("🔒 " if v.get("locked") else "")+title])
                item.setToolTip(1,title)
                self.parts.addTopLevelItem(item)
                item.setSelected(key in keep)
        self.component_info()
        self.h.update_commands()

    def mark(self,keys):
        for i in range(self.parts.topLevelItemCount()):
            v=self.parts.topLevelItem(i)
            v.setSelected(v.text(0) in keys)

    def set_selection(self):
        old=set(self.selected())
        values={self.parts.topLevelItem(i).text(0) for i in range(self.parts.topLevelItemCount())}
        op=self.sets.currentText()
        if op=="Memorise":self.memory=old;return
        if op in ("Matching","Group"):
            attr="source" if op=="Matching" else "group"
            ids={self.records[k].get(attr) for k in old}-{None,""}
            keys={k for k in values if self.records[k].get(attr) in ids}
        elif op=="Owner":keys={k.rsplit("/",2)[0] for k in old}
        else:keys={"All":values,"Invert":values-old,"Recall":self.memory,"Union":old|self.memory,
                   "Intersect":old&self.memory,"Subtract":old-self.memory}[op]
        self.mark(keys)

    def revise(self,patches):
        if not patches:raise ValueError("Select an editable component first")
        patches={k:v for k,v in patches.items() if v is None or v}
        if not patches:return
        def change(p):
            design=edit(p,self.key)
            for key,v in patches.items():
                if v is None:design["patches"].pop(key,None)
                else:design["patches"].setdefault(key,{}).update(v)
            preview(snapshot(design))
        keep=self.selected()
        if self.mutate(change):
            self.load()
            self.mark(keep)

    def editable(self):
        return {k:self.records[k] for k in self.selected() if not self.records[k].get("locked")}

    def one(self):
        items=self.editable()
        if len(items)!=1:raise ValueError("Select one unlocked item")
        return next(iter(items.items()))

    def properties(self):
        key,v=self.one()
        form=Form(self,f"Block {self.key} › {key}")
        fields={}
        if "source" in v:fields["source"]=form.add("Library / slot",QLineEdit(v["source"]))
        for attr,lo,hi in [("x",-8388607,8388607),("y",-8388607,8388607),("z",-8388607,8388607),
                          ("yaw",0,65535),("colour",0,32767),("radius",1,65535),("turn",0,3),
                          ("height",0 if v["kind"]=="fine" else -32,63 if v["kind"]=="fine" else 31),
                          ("floor",-65536,65536),("upper",0,8),("direction",0,3)]:
            if attr in v:fields[attr]=form.add(attr.title(),spin(v[attr],lo,hi,128 if attr in "xyz" and v["kind"]=="light" else 1))
        form.add("",label("Parent coordinates · yaw 16,384 per quarter · RGB555 colour · upper template minus 50 · floor in units"))
        if v["kind"]=="light":form.add("",label("Exact 128-unit XYZ · X/Z −65,536…65,408 · Y −262,144…262,016"))
        if form.exec():
            out={k:(w.text() if k=="source" else w.value()) for k,w in fields.items()}
            if out.get("source")!=v.get("source"):
                guard_children(self.design,key)
                if "mesh" in v:raise ValueError("Reset mesh edits before replacing the model")
            self.revise({key:{k:a for k,a in out.items() if a!=v[k]}})

    def shift(self,x,y,z,t=0,*,axes="Block"):
        if not any((x,y,z,t)):return
        changes,_ = part_delta(self.records,self.selected(),frame(self.h.p,self.key),(x,y,z,t),axes)
        self.revise(changes)

    def selected_parts(self,dx=0):
        out={}
        for key,v in self.editable().items():
            if v["kind"] not in ("part","light"):continue
            x,y,z,t=v["pose"]
            new={k:deepcopy(a) for k,a in v.items() if k not in ("pose","alt","distance")}
            new.update(x=x+dx,y=y,z=z)
            if "yaw" in new:new["yaw"]=t
            out["add/"+uuid4().hex]=new
        if not out:raise ValueError("Select unlocked model parts or lights first")
        return out

    def duplicate(self):
        edits=self.selected_parts(2048)
        self.revise(edits)
        self.mark(edits)

    def copy_parts(self,cut=False):
        self.h.component_clip=self.selected_parts()
        if cut:self.delete_parts()

    def paste_parts(self):
        edits={"add/"+uuid4().hex:deepcopy(v) for v in getattr(self.h,"component_clip",{}).values()}
        if not edits:raise ValueError("Copy parts from Contents first")
        self.revise(edits)
        self.filter.clear()
        self.mark(edits)

    def save_parts(self):
        design=fresh("Flat/0")
        design["patches"]=self.selected_parts()
        preview(snapshot(design))
        self.export(design)

    def light(self):
        self.revise({"add/"+uuid4().hex:dict(kind="light",x=self.x.value()*16384-57344,
                          y=16384,z=57344-self.y.value()*16384,colour=32767,radius=24576)})

    def delete_parts(self):
        self.revise({k:None if k.startswith("add/") else dict(deleted=True)
                     for k,v in self.editable().items() if v["kind"] in ("light","part")})

    def group(self):
        name,ok=QInputDialog.getText(self,"Group","Name · blank removes membership")
        if ok:self.revise({k:dict(group=name) for k in self.editable()})

    def flag(self,field):
        self.revise({k:{field:not self.records[k].get(field)} for k in self.selected()
                     if field=="locked" or not self.records[k].get("locked")})

    def show_all(self):
        self.revise({k:dict(hidden=False) for k,v in self.records.items() if v.get("hidden")})

    def revert_parts(self):
        self.revise({k:None for k in self.editable()})

    def mesh(self):
        from block_mesh import bake
        key,v=self.one()
        if v["kind"]!="part":raise ValueError("Pick a model or pavement mesh")
        name,n=v["source"].split("/")
        k=library(name)
        mesh=deepcopy(v.get("mesh",{"ops":[]}))
        vertices,scale,faces=bake(k,int(n),mesh)
        form=Form(self,"Editable mesh · "+key,570,630)
        action=form.add("Action",combo(["Surface","Vertex","Flip","Split","Triangulate","Delete","Inset","Extrude","Weld","New vertex","New face","Reset"]))
        face=form.add("Face",spin(0,0,len(faces)-1))
        vertex=form.add("Vertex",spin(0,0,len(vertices)-1))
        corners=form.add("New face vertex indices",QLineEdit())
        summary=form.add("",label(""))
        axes=[spin(0,-32768,32767) for _ in range(3)]
        form.add("XYZ or extrusion delta",row(*axes))
        mat=form.add("Material · −1 keeps",spin(-1,-1,65535))
        pan=[spin(0,-20.,20.,.01) for i in range(2)]
        size=[spin(1.,-20.,20.,.01) for i in range(2)]
        form.add("Pan U / V",row(*pan))
        form.add("Scale U / V",row(*size))
        angle=form.add("Texture degrees",spin(0,-360,360))
        fit=form.add("",QCheckBox("Fit once"))
        collider=form.add("Collision",combo(["Original planes","Box","Visual only"]))
        if "solid" in mesh:collider.setCurrentIndex(1 if mesh["solid"] else 2)
        def inspect(*_):
            ids,m,uv,_=faces[face.value()]
            summary.setText(f"Face {face.value()} · corners {ids} · material {m} · UV {uv} · scale {scale}/256")
            for box,x in zip(axes,vertices[vertex.value()]):box.setValue(x)
        vertex.valueChanged.connect(inspect)
        face.valueChanged.connect(inspect)
        inspect()
        if not form.exec():return
        tag=action.currentText().lower()
        xyz=[w.value() for w in axes]
        i=face.value()
        if tag=="new vertex":mesh["ops"].append(["vertex",*xyz])
        elif tag=="new face":
            ids=[int(n) for n in corners.text().replace(","," ").split()]
            mesh["ops"].append(["face",ids,None if mat.value()<0 else mat.value()])
        elif tag=="reset":
            patch=deepcopy(self.design["patches"].get(key,{}))
            patch.pop("mesh",None)
            def reset(p):edit(p,self.key)["patches"][key]=patch
            self.mutate(reset)
            return
        elif tag=="surface":mesh["ops"].append([tag,i,mat.value(),*[w.value() for w in pan+size],angle.value(),fit.isChecked()])
        elif tag=="vertex":mesh["ops"].append(["move",vertex.value(),*xyz])
        elif tag=="weld":mesh["ops"].append([tag,vertex.value(),xyz[0]])
        elif tag=="extrude":mesh["ops"].append([tag,i,*xyz])
        elif tag=="inset":mesh["ops"].append([tag,i,size[0].value()])
        else:mesh["ops"].append([tag,i])
        if collider.currentIndex():mesh["solid"]=collider.currentIndex()==1
        else:mesh.pop("solid",None)
        bake(k,int(n),mesh)
        self.revise({key:dict(mesh=mesh)})

    def lanes(self):
        if not self.key or not self.design:raise ValueError("Choose a block first")
        self.output.setPlainText(trace(self.design,self.x.value(),self.y.value(),self.upper.isChecked()))

    def reset_stroke(self,*_):
        if self.stroke_token is not None:
            self.pending=False
            self.ghost=None
            self.ghosts={}
            self.design=recipe(self.h.p,self.key)
            self.stroke_token=None
            self.output.clear()
            self.h.redraw()
        self.hover_square=None
        self.mode="Paint" if self.stroke.currentIndex()>=8 else "Road"
        self.path_label()

    def path_label(self):
        self.route.setText(self.stroke.currentText()+" · "+(" → ".join(map(str,self.path)) or "Pin endpoints and bends within one block"))
        self.h.update_commands()
        self.guide_stroke()

    def pin(self):
        if not self.key:raise ValueError("Choose a cell first")
        pt=(self.x.value(),self.y.value())
        if self.path[-1:]==[pt]:return
        if pt in self.path:raise ValueError("A stroke cannot revisit a pin")
        self.reset_stroke()
        self.path.append(pt)
        self.path_label()

    def current_stroke(self):
        return (id(self.h.p),self.key,tuple(self.path),self.stroke.currentText(),self.amount.value(),snapshot(self.design))

    def stroke_preview(self):
        if not self.key or not self.path:raise ValueError("Choose a cell and pin a path first")
        self.reset_stroke()
        mode=self.stroke.currentText()
        d=recipe(self.h.p,self.key)
        if mode in ("Supported bridge","Deck","Overpass","Ramp"):
            self.design=structure(d,self.path,mode)
        elif mode=="Wall row":
            from block_checks import stroke
            key,part=self.one()
            if part["kind"]!="part":raise ValueError("Select an embedded wall model in Contents")
            self.design=deepcopy(d)
            for x,y in stroke(self.path):
                self.design["patches"]["add/"+uuid4().hex]=dict(kind="part",source=part["source"],
                    x=x*16384-57344,z=57344-y*16384,y=part["pose"][1],yaw=part["pose"][3])
        else:self.design=draw(d,self.path,mode,self.amount.value())
        if self.design==d:raise ValueError("Stroke makes no changes")
        self.pending=True
        self.stroke_token=self.current_stroke()
        self.guide_stroke()
        try:
            self.show_design()
        except Exception:
            self.reset_stroke()
            raise
        changed=[key for key,v in self.design["patches"].items() if v!=d["patches"].get(key)]
        self.output.setPlainText("Preview · changes "+", ".join(changed)+"\nCheck both levels. Use Accept to commit.")

    def accept_stroke(self):
        if not self.pending or not self.path or not self.ghost or self.stroke_token!=self.current_stroke():
            raise ValueError("Preview the current stroke first")
        design=self.design
        prior=recipe(self.h.p,self.key)["patches"]
        overlap=[k for k,v in design["patches"].items() if k in prior and v!=prior[k]]
        if overlap and QMessageBox.question(self,"Override manual changes","Update "+", ".join(overlap)+"?")!=QMessageBox.Yes:return
        if self.stroke_token!=self.current_stroke():raise ValueError("Preview changed")
        def accept(p):
            edit(p,self.key)
            p["blocks"][self.key]["recipe"]=design
        if self.mutate(accept):self.load()

    def choose_pivot(self):
        form=Form(self,"Pivot in dome cells · zero at first centre")
        fields=[form.add(k,spin(0.,-32.,32.,.5)) for k in ("Column","Row")]
        if form.exec():self.pivot=tuple(round(w.value()*2) for w in fields)

    def move_cells(self):
        self.transform(cells=True)

    def cut(self):
        self.copy()
        self.mutate(lambda p:[erase(p,k) for k in self.keys])

    def copy(self):
        if not self.key:raise ValueError("Select cells to copy")
        a,x,y=position(self.h.p,self.key)
        self.h.city_clip=[]
        for key in self.keys:
            r,u,v=position(self.h.p,key)
            _,turn,h=self.h.p["cells"].get(key,[0,0,0])
            self.h.city_clip.append((u-x,v-y,deepcopy(recipe(self.h.p,key)),turn,h))

    def paste(self):
        reg,x,y=position(self.h.p,self.key)
        def place(p):
            for u,v,d,t,h in getattr(self.h,"city_clip",[]):
                write(p,grid_key(p,reg,x+u,y+v),d,t,h)
        if self.mutate(place):self.load()

    def export(self,selection=None):
        folder=custom_folder().parent/"Prefabs"
        folder.mkdir(parents=True,exist_ok=True)
        path,_=QFileDialog.getSaveFileName(self,"Save prefab",str(folder/"Block.gpedprefab"),"GPed prefab (*.gpedprefab)")
        if path:
            path=Path(path).with_suffix(".gpedprefab")
            if selection:data=prefab(selection,path.stem)
            elif len(self.keys)>1:data=assembly(self.h.p,self.keys,self.key,path.stem)
            else:data=prefab(self.design,path.stem)
            publish(path,data)
            self.refresh()

    def choose_file(self):
        path,_=QFileDialog.getOpenFileName(self,"Open prefab",str(custom_folder().parent/"Prefabs"),"GPed prefab (*.gpedprefab)")
        if path:return read_file(Path(path))

    def use_prefab(self,link):
        self.assembly=link if "members" in link else None
        if self.assembly:
            _,_,t,_,self.link=link["members"][0]
            h=link["base"]
        else:self.link,t,h=link,0,0
        self.design=deepcopy(self.link["recipe"])
        return t,h

    def import_(self):
        link=self.choose_file()
        if link:
            self.tabs.setCurrentIndex(0)
            self.set_pose(*self.use_prefab(link))
            self.pending=True
            self.show_design()

    def relink(self):
        link=self.choose_file()
        if not link:return
        def change(p):
            members={v[-1]["name"]:v[-1] for v in link.get("members",())}
            for key in self.keys:
                record=p.get("blocks",{}).get(key)
                if not record or not record["link"]:raise ValueError(f"{key} is unlinked")
                name=record["link"]["name"]
                if members and name not in members:raise ValueError(f"{name} absent in this revision")
                update(record,members[name] if members else link)
        if self.mutate(change):self.load()

    def unlink(self):
        def change(p):
            for key in self.keys:
                edit(p,key)
                p["blocks"][key]["link"]=None
        if self.mutate(change):self.load()

    def explode(self):
        self.unlink()
        self.filter.clear()
        self.tabs.setCurrentIndex(1)

    def revert_link(self):
        def change(p):
            record=p["blocks"][self.key]
            if not record["link"]:raise ValueError("Unlinked instance")
            record["recipe"]=deepcopy(record["link"]["recipe"])
        if self.mutate(change):self.load()

    def check(self):
        issues=clearance(self.design,self.h.region().ceiling-self.height.value()*2048)
        self.output.setPlainText("Triangle probes · 3,072 high · radius 900 · inspect collision separately\n"+
                                 ("\n".join(issues) or "No sample conflicts"))

    def visit(self,key):
        if position(self.h.p,key)[0]!=self.h.region_id:raise ValueError("Switch to the indicated dome first")
        self.pick(key)
        self.tabs.setCurrentIndex(2)
        self.frame()

    def build_changed(self):
        # Incremental preparation resolves changed blocks only. Global allocation stays a full build.
        from build import linked_assets
        old=getattr(self,"checked",{})
        current={k:snapshot((recipe(self.h.p,k),v)) for k,v in self.h.p["cells"].items()}
        changed=[k for k,v in current.items() if old.get(k)!=v]
        for key in changed:preview(snapshot(recipe(self.h.p,key)))
        bank=linked_assets(self.h.p)
        self.checked=current
        self.output.setPlainText(f"Prepared {len(changed)} changed cells · {len(bank.changed)} linked assets. Build all exports native sidecars.")

    def joins(self):
        self.issues.clear()
        rows=[]
        p=self.h.p
        stamp=revision(p)
        for i in reversed(range(self.h.problems.count())):
            if isinstance(self.h.problems.item(i).data(Qt.UserRole),list):
                self.h.problems.takeItem(i)
        def add(key,text,side=None,warn=True):
            if warn:self.problem(key,side,text,stamp)
            item=QTreeWidgetItem([key,text])
            item.setToolTip(1,text)
            self.issues.addTopLevelItem(item)
            rows.append(f"{key} · {text}")
        for key in p["cells"]:
            d=recipe(p,key)
            _,turn,level=p["cells"][key]
            reg,x,y=position(p,key)
            district=p["districts"][reg]
            try:
                values=roads(expand(d))
                if any(v[0] in (33,34) for v in values.values()):
                    edge=x in (0,district["columns"]-1) or y in (0,district["rows"]-1)
                    add(key,"Gate code · "+("verify portal position and height" if edge and district["portals"] else "no linked boundary gate here"))
                for k,v in d["patches"].items():
                    if k.startswith("closure/"):add(key,f"Note {k[-1]} · {v['reason']}",warn=False)
                from city_workshop import seam
                for side in (1,2):
                    dest,msg,strips,_=seam(p,key,side)
                    if dest and occupied(p,dest):
                        warn=any(flags for _,_,_,flags in strips)
                        add(key,("Review · " if warn else "")+SIDES[side]+" → "+dest+" · "+msg,side,warn)
            except (KeyError,ValueError,IndexError,OSError) as exc:add(key,"Unavailable · "+str(exc))
        self.output.setPlainText("Map "+stamp+"\n"+("\n".join(rows) or "No adjacent authored cells"))
        if self.h.problems.count():self.h.panel("Problems")

    def play_here(self):
        if self.h.script.document().isModified():
            return self.h.notice("Apply or revert the script draft before a temporary start")
        if not self.key or self.pending or self.path:
            return self.h.notice("Choose a committed cell before a temporary start")
        from perspective import block_centre
        x,z=block_centre(self.h.region(),int(self.key.split("/")[1]))
        height=self.height.value()*2048+max(q[5] for q in roads(expand(self.design)).values())+16384
        draft=deepcopy(self.h.p)
        draft["objects"]["player"].update(x=x,z=z,y=min(self.h.region().ceiling-4096,height))
        self.h.play(draft)

    def save_classic(self):
        from construction import classic
        from project import save
        p=classic(self.h.p)
        dest,_=QFileDialog.getSaveFileName(self,"Export v2 City",str(custom_folder()/"Classic.gped"),"GPed maps (*.gped)")
        if dest:
            dest=Path(dest).with_suffix(".gped")
            if dest.exists():raise ValueError("Choose a new file for the classic copy")
            save(dest,p)

    def closure(self):
        side,ok=QInputDialog.getItem(self,"Deliberate closure","Local edge",list(SIDES),0,False)
        if not ok:return
        reason,ok=QInputDialog.getText(self,"Deliberate closure","Reason · blank clears")
        if ok:
            self.revise({"closure/"+side:dict(reason=reason) if reason.strip() else None})

    def build_all(self):
        import tempfile
        from build import compile_project
        if not self.h.commit_script():return
        with tempfile.TemporaryDirectory() as folder:
            path=compile_project(self.h.p,Path(folder)/"check")
            self.output.setPlainText(f"Native build complete · {len(list(path.iterdir()))} files · F5 to play")


def guard_children(design,key):
    for path in design["patches"]:
        if path.startswith(key+"/") or key.startswith("m/") and path.startswith("f/"+key[2:]+"/"):
            raise ValueError(f"Revert local child {path} before replacing {key}")


def read_file(path):
    if path.stat().st_size>8*1024*1024:raise ValueError("Prefab exceeds 8 MiB")
    return check_shelf(json.loads(path.read_text()))


def open_browser(host):
    if not getattr(host,"construction",None):
        host.construction=Browser(host)
    ui=host.construction
    if host.scope=="Objects" and ui.tabs.currentIndex()!=0:
        with QSignalBlocker(ui.tabs):
            ui.tabs.setCurrentIndex(0)
    host.update_commands()
    ui.show()
    ui.raise_()
    return ui


def point(ui,view,event,extend):
    a,b=event.position().x(),event.position().y()
    x,z=view.world(a,b)
    hit=location(ui.h.regions,x,z)
    if not hit or hit[0]!=ui.h.region_id:return
    key="%d/%d"%hit
    if ui.tabs.currentIndex()==2:
        if key!=ui.key:
            if ui.path:raise ValueError("Stroke ends at the 8 × 8 boundary · finish or cancel first")
            ui.pick(key)
            return
        square=ui.square_at(view,event.position())
        if square is None:return
        ui.x.setValue(square[0])
        ui.y.setValue(square[1])
        ui.pin()
        return
    for px,py,i in ([] if ui.inside or ui.path else ui.handles):
        if math.hypot(px-a,py-b)<9 and not extend:
            if i==4:ui.rotate(1)
            else:ui.extend(i)
            return
    if ui.inside and key==ui.key:
        cx,_,cz,_=frame(ui.h.p,key)
        hits=[]
        for k,v in ui.records.items():
            if v["kind"] not in ("part","light") or v.get("hidden"):continue
            dx,_,dz,_=v["pose"]
            u,w=rotate(dx,dz,ui.turn.currentIndex()*16384)
            hits.append((math.hypot(x-cx-u,z-cz-w),k))
        if hits:
            path=min(hits)[1]
            ui.mark(set(ui.selected())^{path} if extend else {path})
    elif ui.inside:ui.pick(key,inside=True)
    elif ui.pending and key==ui.key:ui.apply()
    elif ui.pending and not extend:
        ui.retarget(key)
    else:ui.pick(key,extend)


def context(ui,view,event,key):
    if key != ui.key:
        if ui.pending:
            ui.retarget(key)
        else:
            ui.pick(key)
    menu=QMenu(view)
    menu.setToolTipsVisible(True)
    menu.addSection(f"Cells · {key} · {len(ui.keys)} selected")
    target=view.target()
    handlers={}
    for name,fn in [("Inspect",ui.load),("Edit contents",lambda:ui.tabs.setCurrentIndex(1)),
                    ("Rotate clockwise",lambda:ui.rotate(1)),("Rotate anticlockwise",lambda:ui.rotate(-1)),
                    ("Pick as brush",ui.brush),("Replace…",lambda:ui.apply(True)),
                    ("Copy",ui.copy),("Paste here",ui.paste),("Clear selected cells",lambda:ui.mutate(
                      lambda p:[erase(p,k) for k in ui.keys]))]:
        item=menu.addAction(name)
        handlers[item]=fn
        if name=="Paste here":
            reason=ui.h.reason("Paste blocks")
        elif name=="Replace…" and not ui.pending:
            reason="Choose a replacement in the library first."
        else:
            reason=""
        if reason:
            item.setEnabled(False)
            item.setToolTip(reason)
    menu.addSeparator()
    handlers[menu.addAction("Move camera here")] = lambda: ui.h.camera.move_eye(view, event.position())
    chosen=menu.exec(event.globalPosition().toPoint())
    if chosen in handlers and chosen.isEnabled() and target==view.target():
        ui.h.invoke(handlers[chosen])
    menu.deleteLater()


def key_event(view,event):
    ui=getattr(view.host,"construction",None)
    if not ui or ui.h.scope=="Objects" or event.isAutoRepeat():
        return False
    text=QKeySequence(event.keyCombination()).toString()
    if text=="Return":text="Enter"
    for name in (*BINDINGS,'Next owner','Previous owner'):
        action=ui.h.commands[name]
        if text and text==action.shortcut().toString():
            if action.isEnabled():
                action.trigger()
            else:
                ui.h.notice(action.property("reason"))
            return True
    return False
