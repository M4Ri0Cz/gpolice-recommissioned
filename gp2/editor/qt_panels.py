"""Linked scene, authoring, resource, script and mission-state panels."""

import re
from PySide6.QtCore import Qt, QSignalBlocker, QSize
from PySide6.QtGui import QFontDatabase, QPixmap, QTextCursor
from PySide6.QtWidgets import (
    QAbstractItemView,
    QCheckBox,
    QDialog,
    QVBoxLayout,
    QStackedWidget,
    QFormLayout,
    QLabel,
    QLineEdit,
    QListWidget,
    QListWidgetItem,
    QPlainTextEdit,
    QWidget,
    QInputDialog,
)

from authoring import Authoring, LAYERS
from project import entities
from precision import EDIT
from placement import PLACE, RAPID
from terrain import location
from orbital import compounds
from mission import command_menu
from script_tools import index
from qt_common import button, combo, column, row, scroll, spin, label
from qt_views import ModelPreview, raster
from model_view import HELP
from media import asset_ref, resolve


class Panels:
    def create_panels(self):
        panel, box = column()
        self.regions_box = combo([])
        self.regions_box.currentIndexChanged.connect(self.set_region)
        self.search = QLineEdit()
        self.search.setPlaceholderText("Object name or ID")
        self.search.textChanged.connect(self.refresh_list)
        self.scene_list = QListWidget()
        self.scene_list.setSelectionMode(QAbstractItemView.ExtendedSelection)
        self.scene_list.itemSelectionChanged.connect(self.list_selected)
        self.scene_list.itemClicked.connect(self.primary_item)
        self.scene_list.itemDoubleClicked.connect(lambda *_: self.focus())
        self.donors = QCheckBox("Show kit actors and points")
        self.donors.toggled.connect(self.toggle_donors)
        self.groups = combo([])
        for w in (
            self.regions_box,
            self.search,
            self.scene_list,
            self.donors,
            row(self.groups, button("Recall group", self.recall_group)),
        ):
            box.addWidget(w)
        self.dock("Scene", panel)
        panel, box = column()
        self.eyes = {}
        for name in LAYERS:
            eye = QCheckBox(name)
            eye.setChecked(True)
            eye.toggled.connect(lambda on, n=name: self.layer_toggle(n, on, False))
            self.eyes[name] = eye
            lock = QCheckBox("Lock")
            lock.setAccessibleName("Lock " + name)
            lock.toggled.connect(lambda on, n=name: self.layer_toggle(n, on, True))
            box.addWidget(row(eye, lock))
        box.addStretch()
        self.dock("Layers", scroll(panel))
        self.props = scroll(QWidget())
        self.props.setMinimumWidth(206)
        # Keep the editor form intact when switching to a construction tool.
        # It has a different owner, so never leave its disabled values on show.
        self.property_pages = QStackedWidget()
        self.property_pages.addWidget(self.props)
        body, layout = column()
        layout.setContentsMargins(10, 12, 10, 12)
        layout.setSpacing(10)
        self.workshop_icon = QLabel()
        self.workshop_name = label("")
        self.workshop_name.setObjectName("workshopTitle")
        layout.addWidget(row(self.workshop_icon, self.workshop_name))
        self.workshop_target = label("")
        self.workshop_target.setObjectName("workshopTarget")
        self.workshop_help = label("")
        layout.addWidget(self.workshop_target)
        layout.addWidget(self.workshop_help)
        layout.addWidget(button("Show City construction", lambda:self.browse("Block")))
        layout.addStretch()
        self.property_pages.addWidget(scroll(body))
        self.dock("Properties", self.property_pages)
        self.browsers = {}
        self.script_panel()
        self.problems = QListWidget()
        self.problems.setWordWrap(True)
        self.problems.itemActivated.connect(self.goto_problem)
        self.problems.itemClicked.connect(self.goto_problem)
        self.dock("Problems", self.problems, Qt.BottomDockWidgetArea)
        self.trace = QListWidget()
        self.trace.itemActivated.connect(self.jump_event)
        from qt_results import Results
        self.results = Results(self)
        panel, box = column()
        box.addWidget(self.results.summary)
        box.addWidget(self.trace)
        self.dock("Debugger", panel, Qt.BottomDockWidgetArea)

    def property_scope(self, active, target, ui):
        city = self.scope != "Objects" and ui is not None
        self.property_pages.setCurrentIndex(int(city))
        self.props.setEnabled(not city and not self.running)
        if not city:
            return
        title = active
        if active in ("Road", "Paint"):
            title = ui.stroke.currentText()
        self.workshop_name.setText(title)
        side = self.faces["Select"].unit(26)
        self.workshop_icon.setPixmap(self.icons[active].pixmap(QSize(side, side), self.devicePixelRatioF()))
        self.workshop_icon.setFixedWidth(side+6)
        if ui.key:
            cell = self.p["cells"].get(ui.key, (0,0,0))
            target += f"\nMap turn   {cell[1]*90}°\nBase Y   {cell[2]*2048:,}"
            if ui.pending:
                target += "\nPreview in progress"
        else:
            target = "Pick a cell in Plan or 3D."
        if ui.street.routes.active:
            r=ui.street.routes
            self.workshop_name.setText("Route · "+r.mode.currentText())
            self.workshop_target.setText(" → ".join(r.pins) or "Drag in Plan, or click a start and then drag.")
            hint = {"Street":"Amber checks the road. Green fits. Red blocks placement. Release to place. Drag onto a Street to join it.",
                    "Motorway":"Click a straight run. Use To gate to mark a flight approach.",
                    "Raised crossing":"Click the ends of an odd run of at least five. Leave both sides of the middle free.",
                    "Upper deck":"Click a straight run at +32,768. Allow space for approaches."}
            self.workshop_help.setText(hint[ui.street.routes.mode.currentText()] +
                " For manual pins, Backspace removes one and Enter applies. Esc cancels.")
            return
        self.workshop_target.setText(target)
        self.workshop_help.setText({
            "Road": "Pin the start, bends and end in Plan. Press Enter to preview, then Accept in Build. Esc cancels.",
            "Paint": "Pin a path on the selected block. Preview the height changes before accepting the stroke.",
            "Block": "Drag a Library row into Plan. With a brush, drag across empty cells. Without a brush, drag a block to move it.",
            "Contents": "Select a component to inspect its owner and local position. Use the Contents tab to edit it.",
            "Prefab": "Choose an assembly in My Prefabs. Check its pivot and footprint before placing it.",
        }.get(active, "Review the selected cell in City construction."))

    def layer_toggle(self, name, on, lock):
        self.cancel_inputs()
        (self.locked if lock else self.visible)[name] = on
        # A hidden group member must never silently drop out of a pending edit.
        members = self.selection
        self.refresh()
        if len(members) > 1 and self.scope == "Objects" and self.selection != members:
            self.select_many(members)

    def toggle_donors(self, on):
        self.include_donors = on
        self.refresh()

    def refresh_list(self):
        if not hasattr(self, "scene"):
            return
        query = self.search.text().strip().casefold()
        with QSignalBlocker(self.scene_list):
            self.scene_list.clear()
            for key, obj in self.scene.items():
                if self.shown(obj) and query in (obj["name"] + " " + key).casefold():
                    item = QListWidgetItem(obj["name"], self.scene_list)
                    item.setData(Qt.UserRole, key)
                    item.setToolTip(key)
                    item.setSelected(key in self.selection)
        name = self.groups.currentText()
        self.groups.clear()
        self.groups.addItems(list(self.p.get("placement_groups", {})))
        self.groups.setCurrentText(name)

    def primary_item(self, item):
        key = item.data(Qt.UserRole)
        if self.scope != "Objects":
            self.list_selected()
        elif key in self.selection and key != self.selected:
            self.select_many([k for k in self.selection if k != key] + [key])

    def list_selected(self):
        if self.scope != "Objects":
            self.set_tool("Select")
        chosen = [i.data(Qt.UserRole) for i in self.scene_list.selectedItems()]
        current = self.scene_list.currentItem()
        primary = current.data(Qt.UserRole) if current else None
        added = [key for key in chosen if key not in self.selection]
        order = [k for k in self.selection if k in chosen] + added
        if primary in added:
            order.remove(primary)
            order.append(primary)
        self.selection = tuple(order)
        self.selected = self.selection[-1] if self.selection else None
        self.inspector()
        self.update_commands()
        self.redraw()

    def recall_group(self):
        members = self.p.get("placement_groups", {}).get(self.groups.currentText(), [])
        if members:
            self.reveal(members[0])
            self.select_many(members)
            self.focus()

    def reveal(self, key):
        if key not in self.scene and key in entities(self.p):
            self.donors.setChecked(True)
        if key not in self.scene:
            return
        obj = self.scene[key]
        where = location(self.regions, obj["x"], obj["z"])
        if where:
            self.regions_box.setCurrentIndex(where[0])
        self.eyes[self.layer(obj)].setChecked(True)
        self.search.clear()
        self.select(key)
        self.focus()

    def set_tool(self, name):
        if self.link:
            self.link.reject()
        if name in PLACE[:2] and name not in self.rapid.settings.sources:
            self.rapid.arm(name)
            return
        if name in ("Paint", "Lamp") and not self.k.grid:
            name = "Select"
            self.notice("This tool requires city terrain.")
        self.cancel_inputs()
        if self.scope != "Objects" and self.construction:
            if self.construction.pending or self.construction.path:
                self.construction.dismiss()
            else:
                self.construction.cancel()
        if name in RAPID and self.tool not in RAPID:
            self.rapid.settings.previous = self.tool
        if name in PLACE:
            o = self.rapid.source(name)
            if name == "Scenery":
                self.asset = o["asset"]
            elif name == "Actor":
                self.actor, self.actor_ref = o["template"], o.get("donor_actor")
        self.tool = name
        if name in (*PLACE, "Interactive Duplicate") and self.active in ("front","side") and self.map.isVisible():
            self.activate("plan")
        self.set_scope("Objects")
        self.inspector()
        if name != "Select":
            self.panel("Properties")
        self.update_commands()
        self.rail.ensureWidgetVisible(self.faces[name], 0, 4)
        if name in RAPID and self.rapid.info is not None:
            self.notice(self.rapid.info.text().replace("\n"," · "))

    def inspector(self):
        self.rapid.clear()
        self.precision.refresh()
        panel, box = column()
        form = QFormLayout()
        form.setRowWrapPolicy(QFormLayout.WrapLongRows)
        box.addLayout(form)

        def add(name, w):
            form.addRow(name, w)
            w.setAccessibleName(name)
            return w

        def command(name, fn):
            b = button(name, lambda: self.invoke(fn))
            box.addWidget(b)
            return b

        key = self.selected
        if self.tool == "Paint":
            scales = add("Scale", combo(["Block", "Sub-block", "Pavement"], self.paint_scale))

            def level(i):
                self.paint_scale = i
                self.inspector()
                self.map.update()

            scales.activated.connect(level)
            field = ("brush", "medium", "fine")[self.paint_scale]
            high = (self.k.block_count, self.k.grid[17] or 256, self.k.grid[19] or 256)[
                self.paint_scale
            ] - 1
            fields = [("Tile", field, 0, high), ("Quarter turns", "turn", 0, 3)]
            fields += (
                [("Height steps", "rise", -32, 31)]
                if self.paint_scale < 2
                else [
                    ("Upper code", "over", 0, 63),
                    ("Upper turns", "over_turn", 0, 3),
                    ("Upper height", "over_height", 0, 63),
                ]
            )
            preview = QLabel()

            def changed(attr, v):
                setattr(self, attr, v)
                if not self.paint_scale:
                    preview.setPixmap(self.tile(self.brush, 128).transformed(self.rotation()))
                self.map.update()

            for title, attr, low, high in fields:
                ctrl = add(title, spin(getattr(self, attr), low, high))
                ctrl.valueChanged.connect(lambda v, a=attr: changed(a, v))
            if not self.paint_scale:
                changed("brush", self.brush)
                preview.setAlignment(Qt.AlignCenter)
                box.addWidget(preview)
                command("Browse blocks…", lambda: self.browse("Block"))
        elif self.tool in RAPID:
            self.rapid.panel(form, box, add, command)
        elif self.tool in EDIT[1:]:
            self.precision.panel(form, box, add, command)
        elif len(self.selection) > 1:
            form.addRow(label(f"{len(self.selection)} selected"))
            fields = [add("Move " + a, spin(0)) for a in "XYZ"]
            offsets = command("Apply offsets", lambda: self.translate(*(w.value() for w in fields)))
            reason = self.reason("Move")
            if reason:
                offsets.setEnabled(False)
                box.addWidget(label(reason))
            command("Duplicate selection", self.duplicate)

            def remember():
                name, ok = QInputDialog.getText(self, "Save placement group", "Group name")
                if ok and name.strip():
                    if name in self.p.get("placement_groups", {}):
                        raise ValueError("Group name already used")
                    self.change(
                        lambda p: p.setdefault("placement_groups", {}).update(
                            {name: list(self.selection)}
                        )
                    )

            command("Save placement group", remember)
        elif key in self.scene:
            o = self.scene[key]
            form.addRow(label(self.layer(o) + " · " + key))
            fields = {}
            if not key.startswith("@"):
                fields["name"] = add("Name", QLineEdit(o["name"]))
            for a, title in zip("xyz", ("X", "Altitude", "Z")):
                fields[a] = add(title, spin(o[a]))
            angles = {}
            for a in ("yaw", "pitch", "roll") if key in compounds(self.k) else ("yaw",):
                if o.get("kind") == "lamp":
                    continue
                fields[a] = add(a.title() + " °", spin(0, 0, 360, 0.01))
                fields[a].setDecimals(6)
                fields[a].setValue(o[a] * 360 / 65536)
                angles[a] = fields[a].value()
            if key.startswith("@"):
                fields["dest"] = add("Dome index", spin(o["dest"], 0, len(self.regions) - 1))
                fields["width"] = add("Width code", spin(o["width"], 0, 255))
            if key in self.p.get("lamps", {}):
                fields["radius"] = add("Radius", spin(o["radius"], 1, 65535))
                fields["colour"] = add("RGB555", spin(o["colour"], 0, 32767))

            def apply():
                values = {}
                for n, w in fields.items():
                    if n == "name":
                        value = w.text()
                    elif n in ("yaw", "pitch", "roll"):
                        if w.value() == angles[n]:
                            continue
                        value = round(w.value() * 65536 / 360) % 65536
                    else:
                        value = w.value()
                    if value != o[n]:
                        values[n] = value
                if values:
                    self.change(lambda p: self.edit_object(p, key, values))

            command("Apply properties", apply).setEnabled(not self.locked[self.layer(o)])
            if key in self.p["props"]:
                box.addWidget(label(o["asset"]))
                command("View in 3D…", lambda: self.view_model(*resolve(o["asset"], "SHP")))
                command("Replace model…", lambda: self.browse("Replace")).setEnabled(
                    not self.locked["Scenery"]
                )
            if o.get("kind") in ("player", "actor") and self.p["logic"] == "custom":
                command("Set navigation target…", lambda: self.navigation(key))
            command("Frame selection", self.focus)
            command("Find script uses", lambda: self.uses(key))
            if o.get("kind") not in ("gate", "player", "compound"):
                command("Duplicate", self.duplicate)
                if key not in self.k.entities:
                    command("Delete", self.delete)
        else:
            form.addRow(label("Select an object to inspect its properties."))
        box.addStretch()
        previous = self.props.takeWidget()
        if previous:
            previous.deleteLater()
        self.props.setWidget(panel)

    def navigation(self, key):
        from qt_links import open_links
        open_links(self,key,True)

    def view_model(self, lib, rid):
        dialog = QDialog(self)
        dialog.setWindowTitle(f"{lib.label(rid)}  ·  {asset_ref(lib, rid)}")
        layout = QVBoxLayout(dialog)
        hint = label("")
        hint.setToolTip(HELP)
        view = ModelPreview(self, hint.setText)
        view.set_model(lib, rid)
        layout.addWidget(view, 1)
        layout.addWidget(row(hint, button("Reset", view.reset_view), button("Close", dialog.accept)))
        screen = self.screen().availableGeometry()
        dialog.resize(min(760, screen.width() - 48), min(580, screen.height() - 72))
        dialog.exec()
        view.cleanup()
        dialog.deleteLater()

    def choose_actor(self):
        return self.browse("actor")

    def choose_asset(self):
        return self.browse("SHP")

    def material(self):
        return self.browse("Target")

    def rotation(self):
        from PySide6.QtGui import QTransform

        return QTransform().rotate(self.turn * 90)

    def tile(self, i, size):
        from canvas import tile_image

        def draw(cr):
            cr.scale(size / 256, size / 256)
            cr.set_source_surface(tile_image(self.k, i))
            cr.paint()

        return QPixmap.fromImage(raster(size, size, 1, draw))

    def browse(self, mode):
        from qt_assets import AssetBrowser

        if mode == "Block" and not self.k.grid:
            raise ValueError("Terrain blocks require a city.")
        if mode=="Block" and self.p.get("environment")=="City":
            from qt_blocks import open_browser
            return open_browser(self)
        family = "SHP" if mode == "Replace" else mode
        browser = self.browsers.get(family)
        if browser is None:
            browser = self.browsers[family] = AssetBrowser(self, mode)
        else:
            browser.start(mode)
        browser.present()
        return browser

    def block_hit(self,key,path=None,extend=False,enter=False):
        if self.scope == "Objects" and not enter:
            return
        ui = self.browse("Block") if enter else self.construction
        if ui.street.routes.active:
            self.notice("Pin the route in Plan · use 3D to inspect it")
            return
        if ui.path:
            self.notice("Finish or cancel the 8 × 8 stroke in Plan first")
            return
        if enter:
            ui.pick(key, inside=True)
        elif self.scope == "Contents":
            if key != ui.key:
                ui.pick(key, inside=True)
            elif path:
                ui.mark(set(ui.selected())^{path} if extend else {path})
            return
        elif not extend and ui.street.adjacent(key):return
        elif ui.pending and not extend:
            if ui.key == key:
                ui.apply()
            else:
                ui.retarget(key)
        else:
            ui.pick(key,extend)
        if path and ui.inside:
            ui.mark({path})

    def close_browsers(self):
        if self.construction:
            self.construction.dispose()
            self.construction = None
            self.scope = "Objects"
            self.update_commands()
        for browser in self.browsers.values():
            browser.dispose()
        self.browsers.clear()

    def script_panel(self):
        panel, box = column()
        self.script = QPlainTextEdit()
        self.script.setFont(QFontDatabase.systemFont(QFontDatabase.FixedFont))
        self.script.setLineWrapMode(QPlainTextEdit.NoWrap)
        self.script.modificationChanged.connect(self.title_changed)
        self.script.undoAvailable.connect(self.title_changed)
        self.script.redoAvailable.connect(self.title_changed)
        self.ops = combo([])
        self.ops.setAccessibleName("Mission command")
        self.references = combo([])
        self.references.setAccessibleName("Object, event, message or objective")
        self.references.setEditable(True)
        box.addWidget(self.script, 1)
        box.addWidget(
            row(
                self.ops,
                button("Insert", self.insert_op),
                self.references,
                button("Insert ID", lambda: self.script.insertPlainText(self.references.currentText())),
                button("Apply script", self.commit_script),
                button("Revert", self.set_script),
            )
        )
        self.dock("Mission script", scroll(panel), Qt.BottomDockWidgetArea)

    def insert_op(self):
        name, prefix, sig = self.op_rows[self.ops.currentIndex()]
        value = "Transfer Rhino " if name == "Transfer" else name + " "
        self.script.insertPlainText(prefix + value)
        self.script.setFocus()
        self.notice(f"{name} · {sig}")

    def set_script(self, draft=None):
        with QSignalBlocker(self.script):
            self.script.setPlainText(self.p["script"] if draft is None else draft)
            self.script.document().setModified(draft is not None)
        self.op_rows = command_menu(self.k.game)
        if self.p["version"] >= 2:
            self.op_rows = [r for r in self.op_rows if r[0] not in ("Wrecked", "QuickTimeRelative")]
            if self.regions:
                self.op_rows.append(("Transfer", "  ", "e"))
        self.ops.clear()
        self.ops.addItems([r[0] for r in self.op_rows])
        self.refresh_refs()
        self.script.setReadOnly(self.p["logic"] == "original")
        self.docks["Mission script"].widget().setEnabled(self.p["logic"] == "custom")
        self.title_changed()

    def refresh_refs(self):
        from operands import special_entities

        value = self.references.currentText()
        special = set(special_entities(self.k))
        if self.p["version"] >= 2:
            special.intersection_update(("@first", "@second", "@var1", "@var2"))
        self.references.clear()
        self.references.addItems(
            sorted(
                set(entities(self.p)) | special | {key for _, key in index(self.script.toPlainText())[0]}
            )
        )
        if self.references.findText(value) >= 0:
            self.references.setCurrentText(value)

    def show_script(self):
        if self.p["logic"] == "original":
            return self.stock_events()
        self.refresh_refs()
        self.panel("Mission script")
        self.script.setFocus()

    def commit_script(self):
        if not self.script.document().isModified():
            return True
        text = self.script.toPlainText()
        if not Authoring.change(self, lambda p: p.update(script=text)):
            return False
        self.script.document().setModified(False)
        self.refresh_refs()
        self.title_changed()
        return True

    def goto_line(self, number):
        self.show_script()
        cursor = self.script.textCursor()
        cursor.setPosition(0)
        if number > 1:
            cursor.movePosition(QTextCursor.Down, QTextCursor.MoveAnchor, number - 1)
        cursor.select(QTextCursor.LineUnderCursor)
        self.script.setTextCursor(cursor)
        self.script.centerCursor()

    def uses(self, key):
        from qt_links import open_links
        open_links(self,key)

    def error(self, exc):
        item=QListWidgetItem(str(exc),self.problems)
        item.setData(Qt.UserRole,self.results.location())
        self.panel("Problems")
        self.notice(str(exc).splitlines()[0] if str(exc) else "Check the Problems panel.")

    def goto_problem(self, item):
        data = item.data(Qt.UserRole)
        if isinstance(data,list):
            from city_workshop import revision
            key, side, stamp = data
            if revision(self.p)!=stamp:
                self.notice("Map changed · run Connection problems again")
                return
            self.regions_box.setCurrentIndex(int(key.split("/")[0]))
            self.enter_scope("Cells")
            ui = self.construction
            ui.pick(key)
            if side is not None:
                ui.edge.setCurrentIndex(side)
                ui.open_seams()
            ui.frame()
            return
        if data and data != self.results.location():
            return self.notice("Historical diagnostic · run Check again on this draft")
        text = item.text()
        cell = re.search(r"(?<![\w/])(\d+/\d+)(?![\w/])",text)
        if cell and cell[1] in self.p.get("blocks",{}):
            self.regions_box.setCurrentIndex(int(cell[1].split("/")[0]))
            self.enter_scope("Cells")
            self.construction.pick(cell[1])
            self.construction.frame()
            return
        for key, obj in self.p["props"].items():
            if obj["asset"] in text:
                self.reveal(key)
                return
        if self.p["logic"]=="original":
            record=re.search(r"event\d+/(?:when|do\d+)",text)
            if record:
                return self.stock_events(record[0])
        match = re.search(r"\bline\s+(\d+)", text, re.I)
        if match and self.p["logic"] == "custom":
            self.goto_line(int(match[1]))
        for token in re.findall(r"[\w@/-]+", text):
            if token in self.scene:
                self.reveal(token)
                break

    def update_debug(self):
        trace = self.debug
        if not trace:
            self.trace.setProperty("sample", "")
            self.trace.clear()
            self.trace.addItem("Launch Play to inspect the mission.")
            return
        data = trace.data
        sample = str((getattr(trace,"serial",0),data))
        if not data:
            sample += trace.note
        if self.trace.property("sample") == sample:
            return
        self.trace.setProperty("sample", sample)
        self.trace.clear()
        if not data:
            self.trace.addItem(trace.note)
            return
        for name, value in data.items():
            if name not in ("armed", "latched", "recent"):
                self.trace.addItem(f"{name} · {value}")
        armed = data.get("armed", [])
        fired = data.get("recent", data.get("latched", []))
        for event in sorted(set(trace.lines) | set(armed) | set(fired)):
            line, name = trace.lines.get(event, (0, "event" + str(event)))
            state = "fired" if event in fired else "armed" if event in armed else "waiting"
            item = QListWidgetItem(f"{event} · {name} · {state}", self.trace)
            item.setData(Qt.UserRole, (line, name, getattr(trace,"serial",0), event))

    def jump_event(self, item):
        target = item.data(Qt.UserRole)
        if not target:
            return
        line,name,serial,event = target
        if not self.results.can_jump(serial):
            return self.notice("Historical event · restore the tested revision or run Play again")
        if self.p["logic"]=="original":
            from stock_events import records
            key = f"event{event}/when"
            if key not in records(self.k)[0]:
                return self.notice("No original record for this event")
        elif not line:
            return self.notice("Generated or unknown event · no source line")
        self.stop()
        if self.results.can_jump(serial):
            if self.p["logic"]=="original":
                self.stock_events(key)
            else:
                self.goto_line(line)
