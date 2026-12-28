"""The City construction dock's checked, single-cell extension workflow."""
from collections import OrderedDict
from functools import partial
import gc
import json
import os
from pathlib import Path

from PySide6.QtCore import Qt, QTimer, QSignalBlocker, QSize, QObject, QEvent, QSaveFile, QIODevice
from PySide6.QtGui import QIcon, QPixmap, QPainter, QPen, QColor, QKeySequence
from PySide6.QtWidgets import (QApplication, QInputDialog, QMessageBox, QListWidget,
                               QListWidgetItem, QListView, QSplitter, QHBoxLayout, QAbstractButton)

from block_library import STEP, SIDES
from block_link import preview
from city_fits import Search, VERSION
from construction import fresh, neighbour, occupied, position, recipe, snapshot, write
from qt_common import combo, column, label, row, scroll
from qt_results import digest, dependencies
from qt_views import ModelPreview
from qt_routes import Routes

DIRECTIONS = ("North", "East", "South", "West")
ALL = "All themes"


def preview_split(choices, viewer):
    """Keep the library and extension previews beside their source choices."""
    split = QSplitter(Qt.Horizontal)
    split.setChildrenCollapsible(False)
    split.addWidget(choices)
    split.addWidget(viewer)
    split.setMinimumHeight(265)
    split.setSizes([510, 350])
    return split


class Themes:
    """Private annotations, independent of the regenerable catalogue and map."""
    def __init__(self, ui, layout):
        self.ui = ui
        self.path = Path(os.environ.get("XDG_CONFIG_HOME", Path.home()/".config"))/"gped/block-themes.json"
        self.filter = combo([ALL])
        self.filter.setAccessibleName("Filter library by confirmed theme")
        self.tags = {}
        self.raw = None
        self.failure = ""
        try:
            if self.path.exists():
                self.raw = self.path.read_bytes()
                data = json.loads(self.raw)
                if not isinstance(data,dict) or not all(isinstance(v,list) and
                        all(isinstance(s,str) and s.strip() for s in v) for v in data.values()):
                    raise ValueError("Invalid block tags")
                self.tags = data
        except (ValueError,OSError):
            self.failure = "Cannot read block-themes.json · restore the .bak copy before tagging"
        self.edit = ui.cmd("Themes…", self.confirm)
        self.edit.setToolTip(self.failure or "Confirm or remove theme tags for this exact block source")
        layout.addWidget(row(self.filter, self.edit))
        self.refresh()
        self.filter.currentIndexChanged.connect(ui.refresh)

    def refresh(self):
        previous = self.filter.currentText()
        with QSignalBlocker(self.filter):
            self.filter.clear()
            self.filter.addItems([ALL, *sorted({t for v in self.tags.values() for t in v}, key=str.casefold)])
            self.filter.setCurrentText(previous)

    def confirm(self):
        ui = self.ui
        if self.failure:
            raise ValueError(self.failure)
        item = ui.tree.currentItem()
        ref = item.data(0, Qt.UserRole)[0] if item else None
        if not ui.index or ui.scale.currentIndex() or ref not in ui.index.rows:
            raise ValueError("Choose an individual library block first")
        value, ok = QInputDialog.getText(ui, "Block themes · " + ref,
            "Confirmed themes, separated by commas. Blank clears all.\n"
            "Examples only · Motorways, Foundry, Freight", text=", ".join(self.tags.get(ref, [])))
        if ok:
            self.save(ref, value)

    def save(self, ref, value):
        names = list(dict.fromkeys(s.strip() for s in value.split(",") if s.strip()))
        if len(names) > 20 or any(len(s)>48 or s==ALL for s in names):
            raise ValueError("Use up to 20 names of 48 characters each. All themes is reserved.")
        new = dict(self.tags)
        if names:
            new[ref] = names
        else:
            new.pop(ref, None)
        raw = (json.dumps(new, ensure_ascii=False, sort_keys=True, indent=2)+"\n").encode()
        if self.failure or (self.path.read_bytes() if self.path.exists() else None) != self.raw:
            raise ValueError("Theme file changed · reopen GPed before editing tags")
        self.path.parent.mkdir(parents=True, exist_ok=True)
        def replace(path, data):
            file = QSaveFile(str(path))
            if not file.open(QIODevice.WriteOnly) or file.write(data)!=len(data) or not file.commit():
                raise OSError(file.errorString())
        if self.raw is not None:
            replace(str(self.path)+".bak", self.raw)
        replace(self.path, raw)
        self.tags, self.raw = new, raw
        self.refresh()
        self.ui._last_search = None
        self.ui.refresh()
        self.ui.info.setText(ref+" · "+(", ".join(names) or "Themes cleared"))


class Extend(QObject):
    def __init__(self, ui, executor, layout):
        super().__init__(ui)
        self.ui, self.h, self.executor = ui, ui.h, executor
        self.cache = OrderedDict()
        self.history = {}
        self.active = self.job = self.task = self.pose = self.stamp = None
        self.checked = {}
        self.pictures = OrderedDict()
        self.details = []
        self.seen = False
        self.offset = None
        self.timer = QTimer(self)
        self.timer.timeout.connect(self.poll)
        self.after_frame = QTimer(self)
        self.after_frame.setSingleShot(True)
        self.after_frame.timeout.connect(self.submit)
        self.h.perspective.frameSwapped.connect(self.frame_ready)
        self.watch = QTimer(self)
        self.watch.setInterval(350)
        self.watch.timeout.connect(self.review)
        self.buttons = []
        for i, name in enumerate(DIRECTIONS):
            btn = ui.cmd(("↑ N","→ E","↓ S","← W")[i], partial(self.start, i))
            btn.setAccessibleName("Extend " + name)
            btn.setToolTip("Check adjoining cell · "+name)
            self.buttons.append(btn)
        self.multi = ui.cmd("Route",lambda:self.routes.start())
        self.multi.setAccessibleName("Plan a multi-block road")
        self.multi.setToolTip("Click start, bends and end in Plan · review the complete route")
        self.bar = row(label("Extend"), *self.buttons, self.multi)
        layout.insertWidget(2, self.bar)
        panel, box = column()
        self.pane = scroll(panel)
        self.tab = ui.tabs.addTab(self.pane, "Extend")
        self.heading = label("Select a placed block, then choose a direction above.")
        self.heading.setAccessibleName("Street extension")
        box.addWidget(self.heading)
        self.status = label("Only checked straight joins can be placed here.")
        self.status.setAccessibleName("Checked fit status")
        box.addWidget(self.status)
        self.list = QListWidget()
        self.list.setAccessibleName("Checked blocks · arrows to preview, Enter to place")
        self.list.setViewMode(QListView.IconMode)
        self.list.setMovement(QListView.Static)
        self.list.setResizeMode(QListView.Adjust)
        self.list.setIconSize(QSize(144,112))
        self.list.setMinimumHeight(188)
        self.list.setWordWrap(True)
        self.list.setSpacing(4)
        self.list.currentItemChanged.connect(self.choose)
        self.list.itemClicked.connect(self.clicked)
        left, choices = column()
        choices.setContentsMargins(0, 0, 0, 0)
        choices.addWidget(self.list, 1)
        self.view = ModelPreview(self.h, lambda message:None)
        self.view.setAccessibleName("Join preview · drag to orbit")
        self.view.frameSwapped.connect(self.presented)
        box.addWidget(preview_split(left, self.view), 1)
        self.more = ui.cmd("More", self.next_page)
        self.more.setEnabled(False)
        box.addWidget(row(self.more, ui.cmd("Check source…",self.check_source),
                           ui.cmd("Details…", self.report)))
        self.thumb = ModelPreview(self.h, lambda message:None)
        self.thumb.setParent(panel)
        self.thumb.setFixedSize(180, 140)
        self.thumb.hide()
        self.turns = [ui.cmd("↶ Shift+R",partial(self.rotate,-1)), ui.cmd("↷ R",partial(self.rotate,1))]
        self.accept = ui.cmd("Place · Enter", self.commit)
        self.accept.setEnabled(False)
        self.cancel = ui.cmd("Cancel · Esc", self.exit)
        box.addWidget(row(*self.turns, self.accept, self.cancel))
        single_hint = label("Straight lane samples only · fly the approach in F5")
        box.addWidget(single_hint)
        self.routes = Routes(self, choices, single_hint)
        self.controls = [self.routes.mode,self.routes.choice,self.list, self.view, *self.buttons, *panel.findChildren(QAbstractButton)]
        for control in self.controls:
            control.installEventFilter(self)
        ui.control_rows.extend(panel.findChildren(QHBoxLayout))
        QApplication.instance().applicationStateChanged.connect(self.focus)

    def reveal(self, widget):
        # Both the tab and a narrow floating construction dock may scroll.
        if self.active and widget.isVisible():
            self.pane.ensureWidgetVisible(widget, 4, 4)
            self.ui.widget().ensureWidgetVisible(widget, 4, 4)

    def eventFilter(self, obj, event):
        if event.type() in (QEvent.ShortcutOverride,QEvent.KeyPress) and self.ui.tabs.currentIndex()==self.tab:
            seq = QKeySequence(event.keyCombination()).toString()
            if seq == "Return":
                seq = "Enter"
            if (self.routes.active and seq in ("Backspace","[","]")) or seq in ("Esc","R","Shift+R","Enter","Ctrl+Z","Ctrl+Shift+Z"):
                event.accept()
                if seq=="Enter" and isinstance(obj,QAbstractButton):
                    if event.type()==QEvent.KeyPress and not event.isAutoRepeat():
                        obj.click()
                    return True
                if event.type()==QEvent.KeyPress and not event.isAutoRepeat():
                    if seq.startswith("Ctrl+"):
                        self.h.history_action("Shift" in seq)
                    else:
                        self.h.invoke(lambda:self.ui.keyboard(seq))
                return True
        return super().eventFilter(obj,event)

    def focus(self, state):
        if (self.active or self.routes.active) and state != Qt.ApplicationActive:
            self.stop("Focus changed · choose a direction again")

    def halt(self):
        self.timer.stop()
        self.after_frame.stop()
        if self.job:
            self.job.stop.set()
            if self.task:
                self.task.cancel()
        self.job = self.task = None

    def clear_preview(self):
        self.accept.setEnabled(False)
        self.seen = False
        self.pose = self.subject = None
        self.view.set_model()
        if self.active:
            if self.ui.ghosts:
                self.ui.ghost = None
                self.ui.ghosts = {}
                self.h.redraw()
            else:
                self.guides()

    def stop(self, message="Select a placed block, then choose a direction above."):
        self.routes.stop()
        self.halt()
        self.watch.stop()
        if self.active:
            self.clear_preview()
        self.active = self.stamp = self.offset = None
        self.checked.clear()
        self.list.clear()
        self.more.setEnabled(False)
        self.heading.setText(message)
        self.status.setText("Only checked straight joins can be placed here.")
        self.details = []
        self.heading.setToolTip("")

    def dispose(self):
        for control in self.controls:
            control.removeEventFilter(self)
        self.stop()
        self.h.perspective.frameSwapped.disconnect(self.frame_ready)
        QApplication.instance().applicationStateChanged.disconnect(self.focus)
        self.thumb.cleanup()
        self.view.cleanup()

    def exit(self):
        if self.routes.active:
            # Keep the side selectors and Route to hand. Reopening Library
            # synchronously here also rebuilds the hidden catalogue widgets.
            self.stop("Route cancelled · choose a side or click Route to start again")
            self.h.update_commands()
            self.h.notice("Route cancelled · Esc again for Library")
            return
        self.stop()
        self.ui.tabs.setCurrentIndex(0)
        self.h.notice("Extension cancelled · select another side or use Library")

    def context(self):
        ui, h = self.ui, self.h
        key, side, target = self.active
        if (ui.key != key or ui.keys != [key] or h.scope != "Cells" or ui.mode != "Block"
                or ui.tabs.currentIndex()!=self.tab or not ui.isVisible() or h.running
                or ui.pending or ui.path or h.script.document().isModified()
                or h.locked["Terrain"] or not h.visible["Terrain"] or h.perspective.inspection.active
                or h.region_id != position(h.p,key)[0] or not occupied(h.p,key)
                or neighbour(h.p,key,side) != target or occupied(h.p,target)):
            raise ValueError("Target changed · select one unlocked block and a free side")
        deps = dependencies()
        if deps != h.results.initial_deps:
            raise ValueError("Game libraries changed · reopen GPed")
        if not ui.index or ui.index.errors:
            raise ValueError("Catalogue incomplete · check Unavailable in Library")
        return (VERSION, id(h.documents[h.current]), id(h.p), digest(h.p), h.region_id,
                self.active, id(ui.index), tuple(ui.index.fingerprints.items()), deps)

    def review(self):
        if not self.active:
            return False
        try:
            if self.context()!=self.stamp:
                raise ValueError("Map or libraries changed · choose a side again")
        except (ValueError,KeyError,IndexError,OSError) as exc:
            self.stop(str(exc))
            return False
        return True

    def guides(self):
        self.h.map.update()
        self.h.perspective.markers.update()

    def restore_selection(self, previous):
        ui, current = self.ui, self.h.p
        if ui.tabs.currentIndex()!=self.tab or self.h.scope!="Cells" or current is previous:
            return
        for before, after in reversed(ui.chain):
            entry = self.history.get(id(after))
            if entry and ((current is after and previous is before) or (current is before and previous is after)):
                key = entry[int(current is after)]
                if position(current,key)[0]==self.h.region_id:
                    ui.key,ui.keys,ui.pivot = key,[key],None
                    ui.load()
                    self.heading.setText("Selected "+key+" · choose another direction or Esc for Library")
                break

    def start(self, side, *, continuation=False):
        ui, h = self.ui, self.h
        if ui.pending or ui.path or ui.inside or h.scope != "Cells" or len(ui.keys)!=1:
            raise ValueError("Choose Block and select one placed cell. Cancel other previews first.")
        if not occupied(h.p, ui.key):
            raise ValueError("Select a placed starting block")
        self.stop()
        ui.tabs.setCurrentIndex(self.tab)
        ui.mode = "Block"
        ui.hover.stop()
        try:
            target = neighbour(h.p, ui.key, side)
            if occupied(h.p, target):
                raise ValueError(target+" is occupied · select it or use Library → Replace…")
        except ValueError as exc:
            self.heading.setText(str(exc))
            return
        self.active = ui.key, side, target
        self.guides()
        ref = recipe(h.p,ui.key)["source"]
        self.heading.setText(f"{ref} · {ui.key} → {DIRECTIONS[side]} → {target}  /  joins from {SIDES[(side+2)%4]}")
        if ui.index is None:
            self.status.setText("Reading block libraries…")
            return
        try:
            self.stamp = self.context()
        except ValueError as exc:
            self.stop("Checks unavailable · "+str(exc))
            return
        self.watch.start()
        self.search(continuation=continuation)

    def adjacent(self, key):
        ui = self.ui
        if (ui.pending or ui.path or ui.inside or ui.mode!="Block" or len(ui.keys)!=1
                or ui.tabs.currentIndex() not in (0,self.tab)):
            return False
        if self.routes.active:return False
        if self.active and self.active[2]==key:
            if self.pose:
                self.commit()
            return True
        if not occupied(self.h.p,ui.key) or occupied(self.h.p,key):
            return False
        reg,x,y = position(self.h.p,ui.key)
        other,a,b = position(self.h.p,key)
        if reg!=other or (a-x,b-y) not in STEP:
            return False
        self.start(STEP.index((a-x,b-y)))
        return True

    def search(self, offset=0, exact=None, *, continuation=False):
        if not self.review():
            return
        self.halt()
        self.more.setEnabled(False)
        self.status.setText("Checking this turn…" if exact else "Checking all neighbours and driving each lane…")
        cache_key = self.stamp, offset
        if not exact and cache_key in self.cache:
            items, self.offset, self.details = self.cache[cache_key]
            self.details = self.details.copy()
            for pose, rows in items:
                self.add(pose,rows)
            self.finish()
            return
        if exact:
            # Reuse only a positive, complete proof from this exact revision
            # and dependency stamp. A changed turn or map is a new drive.
            for (stamp,_),(items,_,_) in reversed(self.cache.items()):
                if stamp==self.stamp and exact in dict(items):
                    self.add(exact,dict(items)[exact])
                    self.finish()
                    return
        self.job = Search(self.h.p,self.ui.index,self.active[2],offset,exact)
        if continuation:
            # Let Qt present the edit before the next catalogue sweep competes
            # with map drawing. A hidden or suspended 3D pane may never swap.
            self.after_frame.start(85)
        else:
            self.submit()

    def frame_ready(self):
        if self.after_frame.isActive():
            self.after_frame.stop()
            self.submit()

    def submit(self):
        if not self.job or self.task is not None:
            return
        self.task = self.executor.submit(self.job.run)
        self.timer.start(12)

    def poll(self):
        if not self.job:
            return
        if gc.get_count()[0] > gc.get_threshold()[0]:
            gc.collect(0)
        if self.job.mail.empty() or not self.review():
            return
        kind, data = self.job.mail.get_nowait()
        try:
            if kind in ("error","refused") and self.job.exact:
                for key,(items,_,_) in list(self.cache.items()):
                    if key[0]==self.stamp and self.job.exact in dict(items):
                        del self.cache[key]
            if kind == "error":
                self.halt()
                self.status.setText("Checks unavailable · "+data)
            elif kind == "counts":
                sides, total = data
                self.details.extend(f"{key} · {n:,} matching road poses" for key,n in sides.items())
                self.details.append(f"All sides together · {total:,} before travel checks")
                self.heading.setToolTip("\n".join(self.details))
            elif kind == "refused":
                pose, reason = data
                self.details.append(self.describe(pose)+" · "+reason)
                if self.job.exact:
                    self.status.setText("Cannot place · "+reason)
            elif kind == "checked":
                pose, rows, ms = data
                self.details.append(self.describe(pose)+f" · {len(rows)} clear · {ms:g} ms")
                self.add(pose,rows)
                if self.job.exact and self.pose==pose:
                    self.ready()
            elif kind == "done":
                exact = self.job.exact
                if not exact:
                    self.offset = data
                    self.cache[self.stamp,self.job.offset] = (tuple(self.checked.items()),data,self.details.copy())
                    while len(self.cache)>12:
                        self.cache.popitem(last=False)
                self.halt()
                if not exact or self.pose in self.checked:
                    self.finish()
                self.more.setEnabled(self.offset is not None)
        except Exception as exc:
            self.stop("Preview unavailable · "+str(exc))

    def finish(self):
        self.more.setEnabled(self.offset is not None)
        if self.pose:
            self.ready()
        elif self.checked:
            self.status.setText("Choose a picture to preview · blue edge marks the join")
        elif self.offset is not None:
            self.status.setText("No pass in this batch · choose More or another side")
        else:
            cause = next((s.split(" · 0 matching")[0]+" has no matching straight road"
                          for s in self.details if " · 0 matching" in s),
                         "No shared straight route")
            self.status.setText("No checked fit here · "+cause+". Try another side or see Details.")

    def next_page(self):
        if self.offset is not None and self.review():
            self.clear_preview()
            self.list.clear()
            self.checked.clear()
            self.details = []
            self.search(self.offset)

    def describe(self, pose):
        ref, t, level = pose
        return f"{ref} · {t*90}° · Y {level*2048}"

    def picture(self, pose):
        side = (self.active[1]+2)%4
        key = pose, side, self.stamp[-1]
        if key not in self.pictures:
            ref, t, level = pose
            v = self.thumb
            v.yaw, v.pitch = 0., -1.03
            v.set_blocks([(preview(snapshot(fresh(ref))),t,(0,level/8,0))])
            image = v.grabFramebuffer()
            if image.isNull() or v.failure or not v.subject or not v.gpu:
                raise ValueError("Cannot draw the textured block · check 3D support")
            pix = QPixmap.fromImage(image)
            with QPainter(pix) as painter:
                painter.setPen(QPen(QColor("#55cfff"),5))
                painter.drawLine(*[(42,4,138,4),(176,28,176,112),
                                   (42,136,138,136),(4,28,4,112)][side])
            self.pictures[key] = QIcon(pix)
            if len(self.pictures)>72:
                self.pictures.popitem(last=False)
        return self.pictures[key]

    def add(self, pose, rows):
        if pose in self.checked:
            return
        ref, t, level = pose
        tags = self.ui.themes.tags.get(ref, [])
        item = QListWidgetItem(self.picture(pose), f"{ref}\n{90*t}° · Y {2048*level}")
        item.setData(Qt.UserRole, pose)
        hint = self.describe(pose)+f" · joins {DIRECTIONS[(self.active[1]+2)%4]} · {len(rows)} straight samples"
        item.setToolTip(hint+"\n"+", ".join(tags))
        item.setData(Qt.AccessibleTextRole,hint)
        first = not self.checked
        self.checked[pose] = rows
        self.list.insertItem(0 if self.ui.themes.filter.currentText() in tags else self.list.count(),item)
        if first and not self.pose:
            self.reveal(self.list)
        if not self.pose:
            self.status.setText("Choose a picture to preview · blue edge marks the join")

    def clicked(self, item):
        if self.pose != tuple(item.data(Qt.UserRole)):
            self.choose(item)

    def choose(self, item, *_):
        if item and self.review():
            pose = tuple(item.data(Qt.UserRole))
            if pose in self.checked:
                if self.job and self.job.exact:
                    self.halt()
                self.h.invoke(lambda:self.show(pose))

    def show(self, pose):
        self.clear_preview()
        key, side, target = self.active
        ref, turn, level = pose
        token = snapshot(fresh(ref))
        pieces = [(preview(token),turn,(0,level/8,0))]
        for direction,(dx,dy) in enumerate(STEP):
            try:
                other = neighbour(self.h.p,target,direction)
            except ValueError:
                continue
            if occupied(self.h.p, other):
                _, r, y = self.h.p["cells"].get(other,(0,0,0))
                pieces.append((preview(snapshot(recipe(self.h.p,other))),r,(dx*8,y/8,-dy*8)))
        self.view.set_blocks(pieces)
        self.subject = self.view.subject
        self.pose = pose
        if not self.view.subject:
            self.stop("Cannot draw this join · choose another side")
            return
        self.ui.ghost = (0,turn,level,token)
        self.ui.ghosts = {target:self.ui.ghost}
        self.list.setToolTip(self.describe(pose))
        self.status.setText(self.describe(pose)+" · rendering…")
        self.reveal(self.view)
        self.h.redraw()

    def presented(self):
        if (self.active and self.pose and not self.seen and self.view.isVisible()
                and not self.view.visibleRegion().isEmpty() and self.view.subject and getattr(self.view,"rendered_subject",None)==self.view.subject
                and self.view.gpu and not self.view.failure and not self.view.model_error):
            self.seen = True
            self.ready()

    def ready(self):
        if self.pose and self.pose in self.checked and self.seen:
            self.accept.setEnabled(True)
            self.guides()
            self.status.setText(self.describe(self.pose)+f" · ✓ {len(self.checked[self.pose])} samples · Enter to place")

    def rotate(self, delta):
        if self.routes.active:return self.routes.rotate(delta)
        if not self.pose or not self.review():
            return
        ref,t,y = self.pose
        pose = (ref,(t+delta)%4,y)
        self.checked.pop(pose,None)
        with QSignalBlocker(self.list):
            self.list.setCurrentRow(-1)
            for i in range(self.list.count()-1,-1,-1):
                if tuple(self.list.item(i).data(Qt.UserRole))==pose:
                    self.list.takeItem(i)
        yaw, pitch = self.view.yaw, self.view.pitch
        self.show(pose)
        self.view.yaw, self.view.pitch = yaw, pitch
        self.search(exact=pose)

    def check_source(self):
        if not self.review():
            self.h.notice("Select a free side first")
            return
        stamp = self.stamp
        value, ok = QInputDialog.getText(self.ui,"Check a library pose",
            "Source, clockwise degrees and base steps (−32…31)\nFor example  W-M1/6 90 0")
        if not ok or self.stamp!=stamp or not self.review():
            return
        parts = value.upper().split()
        if len(parts)!=3:
            raise ValueError("Enter a source, turn in degrees and base steps, e.g. P-M1/22 90 0")
        ref, angle, level = parts
        if (ref not in self.ui.index.rows or angle not in ("0","90","180","270")
                or not level.removeprefix("-").isdecimal() or not -32<=int(level)<=31):
            raise ValueError("Use an available source, quarter turn and base steps")
        self.clear_preview()
        self.search(exact=(ref,int(angle)//90,int(level)))

    def report(self):
        QMessageBox.information(self.ui,"Checked road joins",
            "\n".join(self.details) or self.status.text())

    def commit(self):
        if self.routes.active:return self.routes.commit()
        if not (self.review() and self.seen and self.pose in self.checked and self.accept.isEnabled()):
            self.h.notice("Choose a checked picture and wait for the join preview")
            return
        key, side, target = self.active
        ref, turn, level = self.pose
        design = fresh(ref)
        if (not self.view.isVisible() or self.view.failure or self.view.model_error
                or self.view.subject!=self.subject or self.view.rendered_subject!=self.subject
                or self.ui.ghosts!={target:(0,turn,level,snapshot(design))}
                or self.ui.ghost!=self.ui.ghosts[target]):
            self.stop("Preview changed · choose the side again")
            return
        self.halt()
        self.accept.setEnabled(False)
        old = self.h.p
        if self.ui.mutate(lambda draft:write(draft,target,design,turn,level)):
            self.ui.chain = (self.ui.chain+[(old,self.h.p)])[-80:]
            self.history[id(self.h.p)] = key,target
            self.history = {id(p):self.history[id(p)] for _,p in self.ui.chain if id(p) in self.history}
            self.ui.key, self.ui.keys, self.ui.pivot = target, [target], None
            self.ui.load()
            self.start(side, continuation=True)
        else:
            self.stop("Placement refused · check the status bar and choose a side again")
