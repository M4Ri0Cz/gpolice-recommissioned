"""The Project dock owns browsing. Document history still belongs to each map tab."""
from copy import deepcopy
import json
import os
from pathlib import Path

from PySide6.QtCore import QObject, Qt, QThreadPool, Signal
from PySide6.QtWidgets import (QCheckBox, QFileDialog, QInputDialog, QLineEdit,
                               QListWidget, QMessageBox, QMenu, QTabWidget)
from custom_maps import custom_folder, new_map
from portable import Folder, Index, TYPES
from project import load
from project_storage import MANIFEST, PENDING, recover, require
from qt_common import Form, button, column, combo, label, row, scroll


def open_folder(host, path):
    if os.path.lexists(path.parent / PENDING):
        if QMessageBox.question(host, "Interrupted project save",
                "Restore the previous complete revision? Only do this for a project you trust.",
                QMessageBox.Yes | QMessageBox.Cancel, QMessageBox.Cancel) != QMessageBox.Yes:
            return None
        recover(path.parent)
    return Folder(path)


def resolve(host, path):
    """Recognise a project by its manifest or a listed map opened directly."""
    path = Path(path).absolute()
    manifest = path if path.suffix.lower() == ".gpedproject" else None
    if not manifest and path.parent.name == "Maps" and (path.parent.parent / MANIFEST).is_file():
        manifest = path.parent.parent / MANIFEST
    if manifest:
        folder = open_folder(host, manifest)
        if not folder:
            return None
        if path == manifest:
            key = folder.doc["start"]
        else:
            key = next((m["id"] for m in folder.doc["missions"] if folder.root/m["path"] == path), None)
        if key:
            return (*folder.load(key), folder, key)
    return load(path), path, None, None


class ProjectPanel(QObject):
    ready = Signal(int, object)

    def __init__(self, host):
        super().__init__(host)
        self.h = host
        self.folder = self.active = None
        self.serial = 0
        self.keys = []
        self.ready.connect(self.indexed)
        panel, box = column()
        self.title = label("Standalone map")
        box.addWidget(self.title)

        def command(title, fn, hint):
            b = button(title, lambda: host.invoke(fn))
            b.setToolTip(hint)
            b.setAccessibleName(title)
            return b

        self.intro = command("Save a copy as project…", lambda: self.create(True),
                             "Keep this map open and create a new folder for a copy")
        box.addWidget(self.intro)
        self.body = QTabWidget()
        self.body.setAccessibleName("Project browser")
        missions, body = column()
        self.body.addTab(missions, "Missions")
        box.addWidget(self.body)
        body.addWidget(row(command("Details…", self.details, "Change project title and release"),
                           command("Refresh", self.refresh, "Rebuild the resource index from disk")))
        body.addWidget(label("Mission order · ★ start"))
        self.maps = QListWidget()
        self.maps.setAccessibleName("Ordered missions")
        self.maps.setMinimumHeight(76)
        self.maps.itemActivated.connect(lambda *_: host.invoke(self.open_selected))
        body.addWidget(self.maps)
        body.addWidget(row(command("Open", self.open_selected, "Edit selected mission in a tab"),
                           command("Set start", lambda: self.order(start=True), "Open this mission first")))
        body.addWidget(row(command("Move up", lambda: self.order(-1), "Earlier in the mission list"),
                           command("Move down", lambda: self.order(1), "Later in the mission list")))
        body.addWidget(row(command("New map…", lambda: self.add(False), "New City or Orbital mission"),
                           command("Add map…", lambda: self.add(True), "Copy a saved map into this folder")))
        self.maps.setMaximumHeight(112)
        body.addStretch()
        sources, body = column()
        self.body.addTab(sources, "Sources")
        body.addWidget(command("Refresh sources", self.refresh, "Check files, metadata and references again"))
        body.addWidget(row(command("Import image…", self.import_image, "Preview PNG, JPEG, BMP or TGA"),
                           command("Convert…", self.convert, "Preview the selected source or change its conversion")))
        body.addWidget(row(command("Reimport…", self.reimport, "Replace the selected shared texture"),
                           command("Assign…", self.inspect, "Inspect a placed scenery face, then press T")))
        body.addWidget(row(command("Undo import",lambda:self.history(False),"Undo the last conversion"),
                           command("Redo import",lambda:self.history(True),"Redo the last conversion")))
        self.filter = QLineEdit()
        self.filter.setAccessibleName("Search project sources")
        self.filter.setPlaceholderText("Search by name, type, ID or credit")
        self.filter.textChanged.connect(self.show_sources)
        self.limit = QCheckBox("Used by selected mission")
        self.limit.toggled.connect(self.show_sources)
        self.maps.currentRowChanged.connect(self.show_sources)
        body.addWidget(self.filter)
        body.addWidget(self.limit)
        self.sources = QListWidget()
        self.sources.setMinimumHeight(86)
        self.sources.setMaximumHeight(140)
        self.sources.setAccessibleName("Project sources")
        self.sources.currentRowChanged.connect(self.describe)
        self.sources.itemActivated.connect(lambda *_: host.invoke(self.edit))
        body.addWidget(self.sources)
        body.addWidget(row(command("Add source…", self.add_source, "Copy an external file into this project"),
                           command("Find uses", self.uses, "Show direct and inherited mission uses")))
        more = command("Manage", lambda: None, "Change assignments, details or files")
        menu = QMenu(more)
        for title, fn in (("Assign missions…", self.assign), ("Edit metadata…", self.edit),
                          ("Rename or move…", self.move), ("Duplicate…", lambda: self.move(True)),
                          ("Replace source…", self.relink), ("Resolve duplicate ID…", self.split),
                          ("Delete unused…", self.delete)):
            menu.addAction(title, lambda checked=False, f=fn: host.invoke(f))
        more.setMenu(menu)
        body.addWidget(row(command("Relink…", self.relink, "Restore metadata or replace a missing or changed file"),
                           more))
        self.info = label("")
        self.info.setTextInteractionFlags(Qt.TextSelectableByMouse | Qt.TextSelectableByKeyboard)
        body.addWidget(self.info)
        box.addStretch()
        self.sources.setHorizontalScrollMode(QListWidget.ScrollPerPixel)
        self.maps.setHorizontalScrollMode(QListWidget.ScrollPerPixel)
        host.dock("Project", scroll(panel))

    def attach(self):
        doc = self.h.documents[self.h.current]
        self.folder, self.active = doc.get("folder"), doc.get("mission")
        self.render()

    def render(self, key=None):
        self.serial += 1
        folder = self.folder
        self.body.setVisible(bool(folder))
        self.intro.setVisible(not folder)
        if not folder:
            self.title.setText("Standalone map · project sources need a folder.")
            return
        doc = folder.doc
        self.title.setText(f"{doc['title']} · {doc['release']}")
        self.title.setToolTip(str(folder.root))
        self.body.setTabText(1, "Sources")
        self.maps.blockSignals(True)
        self.maps.clear()
        for i, m in enumerate(doc["missions"]):
            self.maps.addItem(("★ " if m["id"] == doc["start"] else "") + m["path"][5:])
            if m["id"] == (key or self.active):
                self.maps.setCurrentRow(i)
        self.maps.blockSignals(False)
        self.sources.clear()
        self.keys = []
        if folder.index:
            self.show_sources()
            return
        self.info.setText("Checking project sources…")
        token = self.serial
        def scan():
            try:
                result = Index(folder.root, doc)
            except Exception as exc:
                result = exc
            try:
                self.ready.emit(token, result)
            except RuntimeError:
                pass  # The window closed during the scan.
        QThreadPool.globalInstance().start(scan)

    def indexed(self, token, result):
        if token != self.serial:
            return
        if isinstance(result, Exception):
            self.info.setText(str(result))
            return
        self.folder.index = result
        self.show_sources()

    def refresh(self):
        current = Folder(self.folder.root / MANIFEST)
        require(current.doc["id"] == self.folder.doc["id"], "Different project · reopen in a new tab")
        for doc in self.h.documents:
            if doc.get("folder") is self.folder:
                m = current.mission(doc["mission"])
                require(current.root/m["path"] == doc["path"], "Mission moved · save a copy and reopen")
        self.folder.raw, self.folder.doc, self.folder.index = current.raw, current.doc, None
        self.h.perspective.artwork=None
        self.h.perspective.live.close()
        self.h.perspective.update()
        self.render()
        self.h.results.refresh()

    def show_sources(self, *_):
        self.sources.clear()
        self.keys = []
        if not self.folder or not self.folder.index:
            return
        idx = self.folder.index
        try:
            m = self.folder.mission(self.selected()) if self.limit.isChecked() else None
            self.keys = idx.search(self.filter.text(), m)
        except ValueError as exc:
            self.info.setText(str(exc))
            return
        for k in self.keys:
            self.sources.addItem(("⚠ " if k in idx.errors else "") + idx.entries.get(k, {}).get("path", k))
        self.sources.setCurrentRow(0)
        self.describe()

    def describe(self, *_):
        if not self.folder or not self.folder.index:
            return
        idx = self.folder.index
        lines = [f"{name} · {issue}" for name, issue in idx.extra.items()]
        if self.sources.currentRow() >= 0:
            key = self.selected_source()
            meta = idx.entries.get(key, {}).get("meta", {})
            lines.extend([idx.errors.get(key, "Source verified"), key, meta.get("credits", "")])
        self.info.setText("\n".join(lines) or "No matching sources.")
        count = len(idx.errors) + len(idx.extra)
        self.body.setTabText(1, f"Sources ({count} issues)" if count else "Sources")

    def selected(self):
        i = self.maps.currentRow()
        require(self.folder and i >= 0, "Select a mission first")
        return self.folder.doc["missions"][i]["id"]

    def selected_source(self):
        i = self.sources.currentRow()
        require(i >= 0, "Select a project source first")
        return self.keys[i]

    def open_selected(self):
        key = self.selected()
        self.h.add_document(*self.folder.load(key), self.folder, key)

    def order(self, delta=0, start=False):
        key = self.selected()
        self.folder.order(key, delta, start)
        self.render(key)

    def details(self):
        doc = deepcopy(self.folder.doc)
        d = Form(self.h, "Project details")
        title = d.add("Title", QLineEdit(doc["title"]))
        release = d.add("Release", QLineEdit(doc["release"]))
        d.add("", label("Libraries · " + ", ".join(doc["libraries"]) + "\nPlayer · " +
                        ", ".join(doc["capabilities"]) + "\nID · " + doc["id"]))
        if d.exec():
            doc.update(title=title.text(), release=release.text())
            self.folder.update(doc)
            self.render()

    def create(self, copy=False):
        root = custom_folder()
        root.mkdir(parents=True, exist_ok=True)
        d = Form(self.h, "Save a copy as project" if copy else "New project")
        title = d.add("Project title", QLineEdit(self.h.p["title"] if copy else "New project"))
        parent = QLineEdit(str(root))
        def browse():
            path = QFileDialog.getExistingDirectory(d, "Containing folder", parent.text())
            if path:
                parent.setText(path)
        d.add("Create inside", row(parent, button("Browse…", browse)))
        d.add("", label("Creates a new folder named after the project. Existing folders are protected."))
        if copy:
            from paint import required,original
            names=[original(self.h.p,k)[0]["path"] for k in required(self.h.p)]
            d.add("", label("Copies this map, script draft and bound textures only. Other sources stay here.\n"+"\n".join(names)))
        else:
            env = d.add("First map", combo(("City", "Orbital")))
        if not d.exec():
            return False
        if copy:
            p = deepcopy(self.h.p)
            if self.h.script.document().isModified():
                p["script"] = self.h.script.toPlainText()
        else:
            p = new_map(env.currentText())
        from project_storage import relative
        name = relative(title.text())
        require("/" not in name and Path(parent.text()).is_absolute(), "Choose a folder and a simple project title")
        folder = Folder.create(Path(parent.text())/name, name, p)
        self.h.add_document(*folder.load(), folder, folder.doc["start"])
        return True

    def add(self, existing):
        if existing:
            path, _ = QFileDialog.getOpenFileName(self.h, "Copy a saved map", str(custom_folder()), "GPed maps (*.gped)")
            if not path:
                return
            p = load(path)
        else:
            env, ok = QInputDialog.getItem(self.h, "New map", "Environment", ["City", "Orbital"], 0, False)
            if not ok:
                return
            p = new_map(env)
        name, ok = QInputDialog.getText(self.h, "Add mission", "File name in Maps",
                                        text=Path(path).name if existing else "Patrol.gped")
        if ok:
            key = self.folder.add_map(name if name.lower().endswith(".gped") else name+".gped", p)
            self.h.add_document(*self.folder.load(key), self.folder, key)

    def project_assets(self):
        self.h.panel("Project")
        self.body.setCurrentIndex(1)

    def inspect(self):
        view=self.h.perspective.inspection
        if not view.active:view.toggle()
        self.h.notice("Point at a textured scenery face and press T to choose the texture")

    def convert(self):
        from project_storage import local
        key=self.selected_source()
        item=self.folder.index.entries[key]
        self.import_image(local(self.folder.root,item["path"]),key)

    def reimport(self):
        self.import_image(key=self.selected_source())

    def import_image(self,path=None,key=None):
        from qt_stills import Review,FILTER
        require(not self.h.process, "Stop Play before importing")
        if not self.folder and not self.create(True):return
        if key:
            require((self.folder.index or self.folder.scan()).entries[key]["meta"]["type"]=="Textures","Select a texture source")
        if not path:
            path,_=QFileDialog.getOpenFileName(self.h,"Choose original artwork","",FILTER)
        if not path:return
        dlg=Review(self,Path(path),key)
        if dlg.exec():dlg.publish()

    def art_changed(self,key):
        self.folder.scan()
        self.render()
        self.project_assets()
        if key in self.keys:self.sources.setCurrentRow(self.keys.index(key))
        self.h.perspective.artwork=None
        v=self.h.perspective
        v.inspection.stop()
        v.placement.invalidate("")
        v.live.retire()
        v.update()
        self.h.results.refresh()

    def revisions(self):
        for i,doc in enumerate(self.h.documents):
            if doc.get("folder") is self.folder:
                yield doc["mission"],self.h.p if i==self.h.current else doc["p"]

    def history(self,redo):
        import paint
        edit=getattr(self.folder,"texture_edit",None)
        require(edit and redo==edit[3] and not self.h.process,"No matching import to restore")
        key,before,after,_=edit
        desired,expected=(after,before) if redo else (before,after)
        from project_storage import decode
        prior=next((s for s in decode(desired[0])["sources"] if s["meta"]["id"]==key),None)
        if not prior or "stills" not in prior["meta"]["settings"]:
            require(not paint.use_lines(self.folder,key) and all(key not in paint.required(p) for _,p in self.revisions()),
                    "Reset all assignments before undoing this import")
        paint.restore_asset(self.folder,expected,desired)
        self.folder.texture_edit=(key,before,after,not redo)
        self.art_changed(key)

    def uses_text(self, key):
        index = self.folder.index
        uses = index.uses(self.folder.doc, key)
        parents = [v["path"] for v in index.entries.values() if key in v["meta"]["dependencies"]]
        from paint import use_lines
        saved=use_lines(self.folder,key)
        visible=use_lines(self.folder,key,dict(self.revisions()))
        return "\n".join(uses + ["Dependency of " + s for s in parents]+saved+
                         ["Unsaved · "+s for s in visible if s not in saved]) or "Unused"

    def uses(self):
        key = self.selected_source()
        QMessageBox.information(self.h, "Find uses", self.uses_text(key))

    def assign(self):
        key = self.selected_source()
        d = Form(self.h, "Direct uses")
        boxes = {}
        d.add("", label("Tick each mission that needs this source. Dependencies follow automatically."))
        for m in self.folder.doc["missions"]:
            box = boxes[m["id"]] = d.add("", QCheckBox(m["path"]))
            box.setChecked(key in m["resources"])
        if d.exec():
            self.folder.assign(key, [k for k, box in boxes.items() if box.isChecked()])
            self.render()

    def edit(self):
        key = self.selected_source()
        index = self.folder.index
        require(key in index.entries, "Restore the missing resource with Relink first")
        meta = index.entries[key]["meta"]
        d = Form(self.h, "Source metadata")
        d.add("", label(meta["type"] + " · SHA-256\n" + meta["sha256"]))
        credits = d.add("Credit and licence", QLineEdit(meta["credits"]))
        settings = d.add("Settings (JSON)", QLineEdit(json.dumps(meta["settings"], ensure_ascii=False)))
        d.add("", label("Dependencies · pending conversion"))
        boxes = {}
        for k, item in index.entries.items():
            if k != key:
                boxes[k] = d.add("", QCheckBox(item["path"]))
                boxes[k].setChecked(k in meta["dependencies"])
        if d.exec():
            self.folder.resource("edit", key, settings=json.loads(settings.text()), credits=credits.text(),
                                 deps=[k for k, box in boxes.items() if box.isChecked()])
            self.render()

    def add_source(self):
        source, _ = QFileDialog.getOpenFileName(self.h, "Copy a source file · pending conversion")
        if not source:
            return
        d = Form(self.h, "Add project source")
        types = {".png": 0, ".wav": 1, ".ogg": 2, ".glb": 3}
        kind = d.add("Type", combo(TYPES, types.get(Path(source).suffix.lower(), 4)))
        name = d.add("Project path", QLineEdit())
        def suggest():
            name.setText(kind.currentText()+"/Shared/"+Path(source).name)
        kind.currentIndexChanged.connect(suggest)
        suggest()
        credit = d.add("Credit and licence", QLineEdit())
        usage = d.add("Use in", combo(["Active mission", "All missions", "Leave unassigned"]))
        d.add("", label("Copies the original bytes. This source will not be shown or heard in flight."))
        if not self.folder:
            d.add("", label("Next, choose a new project folder for a copy of this loose map."))
        if not d.exec() or (not self.folder and not self.create(True)):
            return
        ids = [[self.active], [m["id"] for m in self.folder.doc["missions"]], []][usage.currentIndex()]
        self.folder.resource("add", name=name.text(), source=source, kind=kind.currentText(),
                             credits=credit.text(), missions=ids)
        self.body.setCurrentIndex(1)
        self.render()

    def move(self, duplicate=False):
        key = self.selected_source()
        item = self.folder.index.entries.get(key)
        require(item, "Relink this missing source first")
        d = Form(self.h, "Duplicate" if duplicate else "Rename or move")
        name = d.add("Project path", QLineEdit(item["path"]))
        d.add("", label(self.uses_text(key)))
        if duplicate:
            use = d.add("", QCheckBox("Replace direct use in the selected mission only"))
        if d.exec():
            only = self.selected() if duplicate and use.isChecked() else None
            self.folder.resource("duplicate" if duplicate else "move", key, name=name.text(), only=only)
            self.render()

    def split(self):
        require(self.folder.index, "Wait for the source check, or refresh")
        names = [n for n, issue in self.folder.index.extra.items() if issue.startswith("Duplicate ")]
        require(names, "Refresh first · no duplicated IDs found")
        name, ok = QInputDialog.getItem(self.h, "Resolve duplicate ID", "Repair the selected ID or give an extra copy a new one", names, 0, False)
        if ok:
            self.folder.resource("split", name=name)
            self.render()

    def relink(self):
        key = self.selected_source()
        name = self.folder.index.entries.get(key, {}).get("path")
        source, _ = QFileDialog.getOpenFileName(self.h, "Relink · choose the original or replacement",
                                                str(self.folder.root/(name or "")))
        if not source:
            return
        name = name or "Other/Recovered/"+key+"-"+Path(source).name
        if QMessageBox.question(self.h, "Restore or replace project copy?",
                f"Copy {Path(source).name} to {name} and update its checksum?\n{self.uses_text(key)}",
                QMessageBox.Yes | QMessageBox.Cancel, QMessageBox.Cancel) == QMessageBox.Yes:
            self.folder.resource("relink", key, name=name, source=source)
            self.art_changed(key)

    def delete(self):
        key = self.selected_source()
        item = self.folder.index.entries.get(key)
        require(item, "Unassign or Relink the missing reference")
        from paint import required
        require(all(key not in required(p) for _,p in self.revisions()),"Reset the bound faces first")
        if QMessageBox.question(self.h, "Delete project source?",
                f"Delete {item['path']} and its metadata permanently?\n{self.uses_text(key)}",
                QMessageBox.Yes | QMessageBox.Cancel, QMessageBox.Cancel) == QMessageBox.Yes:
            self.folder.resource("delete", key)
            self.render()

    def check(self):
        if self.folder:
            try:
                self.folder.check(self.active)
            finally:
                self.render()
