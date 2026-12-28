"""Retained 3D/plan/side/front panes, the editing rail and local Qt dock layouts."""

import json
from pathlib import Path

from PySide6.QtCore import Qt, QSettings, QSize, QPoint, QByteArray, QTimer
from PySide6.QtWidgets import (
    QApplication,
    QHBoxLayout,
    QInputDialog,
    QLabel,
    QLineEdit,
    QListWidget,
    QMainWindow, QMenu, QGridLayout,
    QSplitter,
    QStackedWidget,
    QTabBar,
    QToolBar,
    QToolButton,
    QVBoxLayout,
    QWidget,
    QKeySequenceEdit,
)

from authoring import VIEWS, TOOLS
from placement import COPY, PLACE, RAPID
from qt_placement import Split
from qt_panes import PaneDrag, grid_order
from qt_chrome import PanelDock, PaneTitle, CommandFace, ExpandButton, TitleGlyphs, workspace_style
from qt_theme import CHOICES, apply_palette, theme_name
from precision import EDIT
from libraries import xdg
from qt_common import combo, column, scroll, Form
from qt_views import Plan, Elevation, Perspective
from qt_camera import Camera
from qt_commands import CommandBar, SHORT, LAYOUTS, SYMBOLS, symbol
import view_units


class Status(QLabel):
    def set_text(self, value):
        self.setText(value)


class Mode(QToolButton):
    def set_active(self, active):
        self.setChecked(active)

    def get_active(self):
        return self.isChecked()


def workspace_settings():
    base = xdg("XDG_CONFIG_HOME", ".config") / "gped"
    return QSettings(str(base / "qt-workspace.ini"), QSettings.IniFormat)


class Workspace:
    def build_shell(self):
        self.prefs = workspace_settings()
        self.system_font = QApplication.font()
        self.setMinimumSize(520, 375)
        self.setDockOptions(
            QMainWindow.AllowTabbedDocks | QMainWindow.AllowNestedDocks
        )
        self.docks = {}
        self.commands = {}
        self.hidden_panels = []
        self.active = "plan"
        self.mode = self.previous = "Four"
        self.last_splits = [[500, 500] for _ in range(3)]
        self.axis_modes = dict.fromkeys(VIEWS, 0)
        self.coords = Status()
        self.statusBar().addPermanentWidget(self.coords)
        self.central = QWidget()
        self.setCentralWidget(self.central)
        main = QHBoxLayout(self.central)
        main.setContentsMargins(2, 2, 2, 2)
        main.setSpacing(3)
        rail, buttons = column()
        buttons.setContentsMargins(1, 1, 1, 1)
        self.tool_grid = QGridLayout()
        self.tool_grid.setSpacing(3)
        buttons.addLayout(self.tool_grid)
        buttons.addStretch()
        self.rail = scroll(rail)
        self.rail.setObjectName("paletteRail")
        rail.setObjectName("toolRail")
        self.relayout = QTimer(self, singleShot=True, interval=0)
        self.relayout.timeout.connect(self.update_metrics)
        self.rail.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        main.addWidget(self.rail)
        center = QVBoxLayout()
        main.addLayout(center, 1)
        self.title_glyphs = TitleGlyphs(self)
        self.tabs = QTabBar()
        self.tabs.setTabsClosable(True)
        self.tabs.setExpanding(False)
        self.tabs.setDrawBase(False)
        self.tabs.setElideMode(Qt.ElideMiddle)
        tabrow = QHBoxLayout()
        tabrow.addWidget(self.tabs,1)
        self.scope_button = CommandFace("selector")
        self.scope_button.setObjectName("scope")
        self.scope_button.setFocusPolicy(Qt.StrongFocus)
        self.scope_button.setPopupMode(QToolButton.InstantPopup)
        tabrow.addWidget(self.scope_button)
        center.addLayout(tabrow)
        self.split = QSplitter(Qt.Vertical)
        self.rows = [QSplitter(Qt.Horizontal) for _ in range(2)]
        for r in self.rows:
            r.setChildrenCollapsible(False)
            self.split.addWidget(r)
        self.split.setChildrenCollapsible(False)
        for pane in [self.split, *self.rows]:
            pane.splitterMoved.connect(self.remember_splits)
        center.addWidget(self.split, 1)
        self.map = Plan(self)
        self.elevations = {"side": Elevation(self, "side"), "front": Elevation(self, "front")}
        self.perspective = Perspective(self)
        self.views = {"3d": self.perspective, "plan": self.map, **self.elevations}
        self.game_stack = QStackedWidget()
        self.game_stack.addWidget(self.perspective)
        self.pane_order = tuple(VIEWS)
        self.pane_drag = PaneDrag(self)
        self.frames = {}
        self.view_titles = {}
        self.depths = {}
        self.full_buttons = []
        for i, (key, name) in enumerate(VIEWS.items()):
            frame, body = column()
            frame.setObjectName("viewport")
            body.setContentsMargins(2, 2, 2, 2)
            body.setSpacing(1)
            title = PaneTitle(name)
            title.setAutoDefault(False)
            title.clicked.connect(lambda checked=False, k=key: self.show_views(self.mode, k))
            title.setFlat(True)
            self.view_titles[key] = title
            title.setObjectName("paneTitle")
            self.pane_drag.watch(title, key)
            full = ExpandButton()
            full.clicked.connect(lambda checked=False,k=key: self.maximise(k))
            full.setToolTip("Maximise or restore " + name)
            full.setAccessibleName(full.toolTip())
            self.full_buttons.append(full)
            head = QHBoxLayout()
            head.setSpacing(5)
            head.addWidget(title)
            if key=="plan":
                from qt_city_drag import plan_menu
                self.plan_tools=QToolButton()
                self.plan_tools.setAccessibleName("Draw roads and place recent blocks")
                self.plan_tools.setToolTip("Draw roads · switch to 8 × 8 editing · use recent blocks")
                self.plan_tools.setPopupMode(QToolButton.InstantPopup)
                menu=QMenu(self.plan_tools)
                menu.aboutToShow.connect(lambda:plan_menu(self,menu))
                self.plan_tools.setMenu(menu)
                self.plan_tools.hide()
                head.addWidget(self.plan_tools)
            if key in self.elevations:
                depth = combo(["All depths", "± 8,192", "± 32,768", "± 131,072"])
                depth.setAccessibleName(name + " depth")
                depth.currentIndexChanged.connect(lambda idx, k=key: self.slice(k, idx))
                head.addWidget(depth)
                self.depths[key] = depth
            if key == "3d":
                self.camera = Camera(self, head)
                self.pane_drag.watch(self.camera.info, key)
            else:
                grip = QWidget()
                grip.setObjectName("commandSpace")
                grip.setToolTip(self.pane_drag.help)
                self.pane_drag.watch(grip, key)
                head.addWidget(grip, 1)
            head.addWidget(full)
            body.addLayout(head)
            body.addWidget(self.game_stack if key == "3d" else self.views[key], 1)
            self.frames[key] = frame
            self.rows[i // 2].addWidget(frame)
        self.axis = combo(["Move XZ", "Move X", "Move Z"])
        self.axis.setAccessibleName("Movement axes")
        self.snaps = combo(["Free", "512", "2048", "8192", "16384", "131072"], 2)
        self.snaps.currentIndexChanged.connect(self.snap_changed)
        self.snaps.setAccessibleName("Grid snapping")
        self.snaps.setMaximumWidth(125)
        self.axis.setMaximumWidth(140)
        self.grid = Mode()
        self.ground_grid = Mode()
        self.labels = Mode()
        self.flight_fog = Mode()
        for control, name, initial in (
            (self.grid, "Grid", True),
            (self.ground_grid, "3D Grid", False),
            (self.labels, "Labels", True),
            (self.flight_fog, "Flight fog", self.graphics["Editor.FlightFog"] == "true"),
        ):
            control.setText(name)
            control.setCheckable(True)
            control.setChecked(initial)
            control.toggled.connect(self.redraw)
        self.flight_fog.toggled.connect(self.perspective.live.fog_changed)
        self.grid.setToolTip("Show the Plan, Front and Side grids · choose Delta or Grid snap in Move properties")
        self.ground_grid.setToolTip("Show the ground grid in 3D only")
        bar = self.lower = QToolBar()
        bar.setObjectName("viewSettings")
        bar.setMovable(False)
        for control in (
            QLabel(" Snap "),
            self.snaps,
            self.axis,
            self.grid,
            self.ground_grid,
            self.labels,
            self.flight_fog,
        ):
            bar.addWidget(control)
        center.addWidget(bar)
        self.toolbar = CommandBar(self)
        self.addToolBar(self.toolbar)
        self.init_player()
        self.create_panels()
        self.create_menus()
        scope = QMenu(self.scope_button)
        for name in ("Select","Block","Contents"):
            scope.addAction(self.commands[name])
        self.scope_button.setMenu(scope)
        self.mode_buttons = {n:self.toolbar.faces[n] for n in LAYOUTS}
        self.faces = {}
        self.group_titles = []
        for title,names in (("EDIT", (*EDIT,COPY,"Align")),
                            ("PLACE", ("Scenery","Actor","Waypoint","Lamp")),
                            ("BUILD / INSPECT", ("Block","Paint","Road","Prefab","Contents","Measure"))):
            section = QLabel(title)
            section.setObjectName("category")
            self.group_titles.append((section,names))
            for name in names:
                from city_actions import FACES
                item = Split(self, name) if name in PLACE or name in FACES else CommandFace("rail")
                item.setDefaultAction(self.commands[name])
                item.setFocusPolicy(Qt.StrongFocus)
                item.setAccessibleName(name)
                item.setIconSize(QSize(28,24))
                self.faces[name] = item
        self.tools = {n:self.faces[n] for n in TOOLS}
        self.city_button = self.faces["Block"]
        self.rail_spec = None
        self.tabs.currentChanged.connect(self.switch_document)
        self.tabs.tabCloseRequested.connect(self.close_document)
        self.apply_style()
        bounds = self.screen().availableGeometry()
        self.resize(min(1370, bounds.width() - 28), min(840, bounds.height() - 70))

    @property
    def axis_mode(self):
        return self.axis.currentIndex()

    def slice(self, key, index):
        view = self.views[key]
        view.slice_width = (0, 8192, 32768, 131072)[index]
        view.update()

    def snap_changed(self, index):
        self.snap = (0, 512, 2048, 8192, 16384, 131072)[index]
        if self.current >= 0 and self.tool in (*EDIT[1:], *RAPID):
            self.cancel_inputs()
            self.inspector()
        self.redraw()

    def dock(self, name, panel, area=Qt.RightDockWidgetArea, opened=False):
        dock = PanelDock(name, self)
        dock.setObjectName("panel-" + name)
        dock.setWidget(panel)
        self.addDockWidget(area, dock)
        self.docks[name] = dock
        dock.hide()
        dock.pop_out()
        dock.setVisible(opened)
        return dock

    def panel(self, name):
        dock = self.docks[name]
        dock.show()
        dock.raise_()
        if name == "Scene":
            self.search.setFocus()

    def toggle_panels(self):
        visible = [n for n, d in self.docks.items() if d.isVisible()]
        if visible:
            self.hidden_panels = visible
            for name in visible:
                self.docks[name].hide()
            self.views[self.active].setFocus()
        else:
            for name in self.hidden_panels or ["Scene", "Properties"]:
                self.panel(name)

    def notice(self, message):
        self.statusBar().setToolTip(str(message))
        self.statusBar().showMessage(str(message))

    def redraw(self, *_, markers_only=False):
        self.grid_on = self.grid.isChecked()
        self.labels_on = self.labels.isChecked()
        for view in self.views.values():
            if markers_only and view is self.perspective and view.refresh_markers():
                continue
            view.update()

    def activate(self, key):
        if key != self.active:
            self.rapid.cancel()
            self.axis_modes[self.active] = self.axis_mode
            self.axis.clear()
            self.axis.addItems(
                {"side": ["Move ZY", "Move Z", "Move Y"], "front": ["Move XY", "Move X", "Move Y"]}.get(
                    key, ["Move XZ", "Move X", "Move Z"]
                )
            )
            self.axis.setCurrentIndex(self.axis_modes[key])
        self.active = key
        for n, frame in self.frames.items():
            if frame.property("active") == (key == n):
                continue
            frame.setProperty("active", key == n)
            frame.style().unpolish(frame)
            frame.style().polish(frame)
            frame.update()

    def visible_keys(self):
        if self.mode == "Four":
            return self.pane_order
        if self.mode == "Single":
            return (self.active,)
        pairs = grid_order(self.pane_order, "Pair")
        return pairs[:2] if self.active in pairs[:2] else pairs[2:]

    def swap_panes(self, source, target):
        keys = self.visible_keys()
        if self.running or source == target or source not in keys or target not in keys:
            return
        order = list(self.pane_order)
        i, j = order.index(source), order.index(target)
        order[i], order[j] = order[j], order[i]
        self.show_views(self.mode, source, order=tuple(order))

    def show_views(self, mode, key, focus=True, *, order=None):
        self.pane_drag.cancel()
        changed = mode != self.mode or (order is not None and order != self.pane_order)
        if changed:
            self.remember_splits()
        if order is not None:
            self.pane_order = order
        if mode != "Single":
            self.previous = mode
        self.mode = mode
        self.activate(key)
        keys = self.visible_keys()
        slots = grid_order(self.pane_order, mode)
        # Keep live canvases and the GL stack inside the same top-level window.
        for i, k in enumerate(slots):
            row = self.rows[i // 2]
            if row.indexOf(self.frames[k]) != i % 2:
                row.insertWidget(i % 2, self.frames[k])
            self.frames[k].setVisible(k in keys)
        for i, row in enumerate(self.rows):
            row.setVisible(any(k in keys for k in slots[2*i:2*i+2]))
        if changed:
            for pane, sizes in zip([self.split, *self.rows], self.last_splits):
                pane.setSizes(sizes)
        self.pane_drag.refresh()
        for n in LAYOUTS:
            self.commands[n].setChecked(n == mode)
        for button in self.full_buttons:
            button.restore = mode == "Single"
            button.update()
        self.toolbar.timer.start()
        if focus:
            self.views[key].setFocus()

    def maximise(self, key):
        self.show_views(self.previous if self.mode == "Single" else "Single", key)

    def fit(self):
        self.camera.fit()

    def focus(self):
        self.camera.focus()

    def legacy_focus(self):
        ui=getattr(self,"construction",None)
        if self.scope != "Objects":
            if ui and ui.key:
                ui.legacy_frame()
            return
        obj = self.scene.get(self.selected)
        self.perspective.frame(self.selected)
        if obj:
            self.map.pending_fit = False
            self.map.cx, self.map.cz = obj["x"], obj["z"]
            self.map.zoom = max(0.003, self.map.zoom)
            for view in self.elevations.values():
                view.frame(obj)
            self.redraw()

    def remember_splits(self, *_):
        for i, pane in enumerate([self.split, *self.rows]):
            sizes = pane.sizes()
            if pane.isVisible() and len(sizes) == 2 and min(sizes) > 0:
                self.last_splits[i] = sizes

    def layout_spec(self):
        self.remember_splits()
        return dict(
            mode=self.mode,
            previous=self.previous,
            active=self.active,
            order=list(self.pane_order),
            splits=[sizes[:] for sizes in self.last_splits],
        )

    def apply_spec(self, spec):
        self.previous = (
            spec.get("previous", "Four") if spec.get("previous") in ("Pair", "Four") else "Four"
        )
        key = spec.get("active")
        mode = spec.get("mode")
        order = spec.get("order")
        if not (isinstance(order, (tuple, list)) and len(order) == len(VIEWS)
                and all(isinstance(k, str) for k in order) and set(order) == set(VIEWS)):
            order = tuple(VIEWS)
        self.show_views(
            mode if mode in ("Four", "Single", "Pair") else "Four",
            key if isinstance(key, str) and key in VIEWS else "plan",
            False, order=tuple(order),
        )
        splits = spec.get("splits")
        if not isinstance(splits, list):
            return
        for i, (pane, sizes) in enumerate(zip([self.split, *self.rows], splits)):
            if (
                isinstance(sizes, list)
                and len(sizes) == 2
                and all(type(v) is int and 0 < v < 100000 for v in sizes)
            ):
                self.last_splits[i] = sizes[:]
                pane.setSizes(sizes)

    def save_layout(self, name):
        self.prefs.setValue(name + "/docks", self.saveState(1))
        if name == "last":
            self.prefs.setValue("geometry", self.saveGeometry())
        self.prefs.setValue(name + "/panes", json.dumps(self.layout_spec()))
        self.prefs.sync()

    def restore_layout(self, name):
        geometry = self.prefs.value("geometry")
        if name == "last" and isinstance(geometry, QByteArray):
            self.restoreGeometry(geometry)
        state = self.prefs.value(name + "/docks")
        if isinstance(state, QByteArray) and self.restoreState(state, 1):
            self.toolbar.show()
            for dock in self.findChildren(PanelDock):
                # Preserve pane layout, visibility and existing floating geometry.
                # A named workspace is an explicit request for its saved docks.
                if (name == "last" or dock.isHidden()) and not dock.isFloating():
                    dock.pop_out()
                dock.sync_title()
                if dock.isFloating() and not any(
                    s.availableGeometry().intersects(dock.frameGeometry())
                    for s in QApplication.screens()
                ):
                    # A missing monitor should not insert a floating window into the grid.
                    dock.move(self.screen().availableGeometry().topLeft() + QPoint(24, 24))
            try:
                spec = json.loads(self.prefs.value(name + "/panes", "{}"))
                if isinstance(spec, dict):
                    self.apply_spec(spec)
            except (ValueError, TypeError, OverflowError):
                self.show_views("Four", "plan")
        else:
            self.default_layout()
            if name == "last":
                try:
                    prior = json.loads(
                        (Path(self.prefs.fileName()).parent / "workspace.json").read_text()
                    )
                    if isinstance(prior, dict):
                        splits = []
                        dividers = prior.get("dividers", {})
                        for key in ("rows", "top", "bottom"):
                            ratio = dividers.get(key) if isinstance(dividers, dict) else None
                            pct = (
                                round(1000 * ratio)
                                if type(ratio) in (int, float) and 0.05 <= ratio <= 0.95
                                else 500
                            )
                            splits.append([pct, 1000 - pct])
                        self.apply_spec(dict(prior, mode=prior.get("layout"), splits=splits))
                        if prior.get("pin_properties") is True:
                            self.panel("Properties")
                except (OSError, ValueError, TypeError, OverflowError):
                    self.default_layout()

    def default_layout(self):
        self.close_browsers()
        self.toolbar.show()
        for dock in self.docks.values():
            dock.hide()
            dock.pop_out()
        self.show_views("Four", "plan", order=tuple(VIEWS))
        self.last_splits = [[500, 500] for _ in range(3)]
        for splitter in (self.split, *self.rows):
            splitter.setSizes([500, 500])
        self.hidden_panels = []

    def preset(self, save):
        if save:
            name, ok = QInputDialog.getText(self, "Save workspace", "Name")
            if not ok:
                return
            name = name.strip()
            if not name or any(c in name for c in "/\\"):
                self.notice("Choose a name without slashes.")
                return
            self.save_layout("layouts/" + name)
        else:
            self.prefs.beginGroup("layouts")
            names = self.prefs.childGroups()
            self.prefs.endGroup()
            if not names:
                self.notice("Save a workspace first.")
                return
            name, ok = QInputDialog.getItem(self, "Restore workspace", "Layout", names, 0, False)
            if ok:
                self.restore_layout("layouts/" + name)

    def apply_style(self):
        self.theme = apply_palette(self.prefs.value("appearance"))
        for title in self.view_titles.values():
            title.axes = self.theme.axes
        self.map.colours = self.theme.plan
        for view in self.elevations.values():
            view.colours = self.theme.elevation
        scale = self.prefs.value("scale", "Auto")
        font = type(self.system_font)(self.system_font)
        if scale != "Auto" and scale in ("100", "125", "150", "175", "200"):
            font.setPixelSize(round(14 * int(scale) / 100))
        QApplication.setFont(font)
        view_units.factor = max(0.8, self.fontMetrics().height() / 16)
        self.title_glyphs.theme = self.theme
        for b in (*self.toolbar.faces.values(), *self.faces.values(), *self.full_buttons,
                  self.scope_button, self.camera.selector):
            b.theme = self.theme
            b.update()
        self.setStyleSheet(workspace_style(self.theme))
        if self.construction:
            self.construction.recolour_warnings()
        self.icons = {name:symbol(name, self.theme) for name in (*SYMBOLS, *TOOLS)}
        for name,cmd in self.commands.items():
            label = name if name in ("Undo","Redo") else SHORT.get(cmd.text(),cmd.text())
            cmd.setIcon(self.icons.get(label,self.icons["Command"]))
        self.update_metrics()
        self.perspective.markers.setStyleSheet("background: transparent")
        self.redraw()

    def update_metrics(self):
        # Qt already scales logical pixels per screen. A font change is
        # independent of DPR, so recompute all text budgets in one pass.
        view_units.factor = max(0.8, self.fontMetrics().height() / 16)
        self.rail_spec = None
        self.arrange_rail()
        self.toolbar.timer.start()
        self.camera.info.describe(self.camera.info.detail)
        if self.current >= 0 and self.scope != "Objects":
            self.update_commands()
        for b in self.full_buttons:
            side = b.unit(26)
            b.setFixedWidth(side)
            b.setMaximumHeight(side)
            b.setMinimumHeight(0)
        for b in (self.scope_button, self.camera.selector):
            b.updateGeometry()
        self.redraw()

    def resizeEvent(self, event):
        super().resizeEvent(event)
        if hasattr(self, "rail_spec"):
            self.arrange_rail()

    def arrange_rail(self):
        fm = self.fontMetrics()
        button = self.faces["Select"]
        if self.rail_spec is None:
            for b in self.faces.values():
                b.setIconSize(QSize(b.unit(28), b.unit(24)))
            hints = [b.dimensions(Qt.ToolButtonTextUnderIcon) for b in self.faces.values()]
            self.tile_width = max(hint.width() for hint in hints)
            self.tile_height = max(hint.height() for hint in hints)
        width, height = self.tile_width, self.tile_height
        compact = (self.width() < 2*width + 660 or
                   self.height() < 8*height + 3*fm.height() + 192)
        columns = 1 if compact and self.width() < 640 else 2
        spec = compact, columns, width, fm.height()
        self.scope_button.setMaximumWidth(max(fm.horizontalAdvance("Contents")+42, self.width()//3))
        # On short, large-type desktops move the complete menu hierarchy into More.
        bar = self.menuBar()
        folded = self.height() < 465 and fm.height() >= 21
        if folded != bar.isHidden():
            bar.setVisible(not folded)
            self.toolbar.timer.start()
        for key,title in self.view_titles.items():
            # At the 520 × 375 minimum, large type can otherwise push a
            # header outside the pane. Let the canvas yield space first.
            self.views[key].setMinimumHeight(20 if folded else 44)
            text = VIEWS[key]
            tight = self.width() < 450 + 29*fm.height()
            caption = text.split(" · ")[0] if tight else text
            if key in self.depths and self.width() < 300 + 10*fm.height():
                caption = text.split(" · ")[-1]
            title.setText(caption)
            title.setToolTip(text + " · " + self.pane_drag.help)
            title.setAccessibleName(text)
            if key in self.depths:
                depth = self.depths[key]
                choices = (("All","±8k","±32k","±128k") if tight else
                           ("All depths","± 8,192","± 32,768","± 131,072"))
                if depth.itemText(0) != choices[0]:
                    for i,choice in enumerate(choices):
                        depth.setItemText(i,choice)
                depth.setToolTip(text+" · all depths or ±8,192 / 32,768 / 131,072")
        if self.rail_spec == spec:
            return
        self.rail_spec = spec
        layout = self.tool_grid
        while layout.count():
            layout.takeAt(0)
        row = 0
        for title,names in self.group_titles:
            title.setVisible(not compact)
            if not compact:
                layout.addWidget(title,row,0,1,columns)
                row += 1
            for i,name in enumerate(names):
                b = self.faces[name]
                b.setToolButtonStyle(Qt.ToolButtonIconOnly if compact else Qt.ToolButtonTextUnderIcon)
                b.setFixedSize(b.sizeHint() if compact else QSize(width, height))
                layout.addWidget(b,row+i//columns,i%columns)
            row += (len(names)+columns-1)//columns
        tile = button.width() if compact else width
        self.rail.setFixedWidth(columns*tile + (columns-1)*layout.spacing() + 18)

    def appearance(self):
        d = Form(self, "Editor display", 400, 200)
        sizes = ["Auto", "100", "125", "150", "175", "200"]
        theme = d.add("Theme", combo(CHOICES))
        theme.setCurrentText(theme_name(self.prefs.value("appearance")))
        size = d.add("Interface scale (%)", combo(sizes))
        size.setCurrentText(self.prefs.value("scale", "Auto"))
        if d.exec():
            self.prefs.setValue("appearance", theme.currentText())
            self.prefs.setValue("scale", size.currentText())
            self.apply_style()

    def shortcut_editor(self):
        d = Form(self, "Keyboard shortcuts", 560, 580)
        entries = {
            name: d.add(name, QKeySequenceEdit(cmd.shortcut())) for name, cmd in self.commands.items()
        }
        if not d.exec():
            return
        seen = {}
        for name, edit in entries.items():
            key = edit.keySequence().toString()
            if self.commands[name].objectName().startswith("camera.") and edit.keySequence().count() > 1:
                self.error("Camera shortcuts require a single key combination.")
                return
            if (name in EDIT or name in self.block_keys) and edit.keySequence().count() > 1:
                self.error("Map tools and construction require a single key combination.")
                return
            if key == "Return" and name in self.block_keys:
                key = "Enter"
            if key and key in ("W","A","S","D","E","Q","Up","Down","Left","Right","+","-","=") and (
                    key != self.commands[name].shortcut().toString()):
                self.error(f"{key} is used by 3D navigation.")
                return
            if key and key in seen:
                self.error(f"{key} is already assigned to {seen[key]}")
                return
            for other, owner in seen.items():
                if key and other and (key.startswith(other+", ") or other.startswith(key+", ")):
                    self.error(f"{key} overlaps {other} on {owner}")
                    return
            seen[key] = name
        for name, edit in entries.items():
            action = self.commands[name]
            if name in self.block_keys and edit.keySequence().toString()=="Return":
                from PySide6.QtGui import QKeySequence
                edit.setKeySequence(QKeySequence("Enter"))
            action.setShortcut(edit.keySequence())
            self.prefs.setValue("bindings/" + action.objectName(), edit.keySequence().toString())
        self.camera.conflicts.clear()
        self.update_commands()

    def palette(self):
        self.update_commands()
        available = {}
        for name, cmd in self.commands.items():
            label = cmd.text()
            if label != name:
                label += f" ({name})"
            key = cmd.shortcut().toString()
            reason = cmd.property("reason")
            if key:
                label += "    " + key
            if reason:
                label += "  ·  " + reason
            available[label] = cmd
        d = Form(self, "Command palette", 510, 480)
        query = d.add("", QLineEdit())
        listing = d.add("", QListWidget())

        def populate():
            listing.clear()
            listing.addItems([name for name in available if query.text().casefold() in name.casefold()])
            for i in range(listing.count()):
                item = listing.item(i)
                a = available[item.text()]
                item.setIcon(a.icon())
                if not a.isEnabled():
                    item.setFlags(item.flags() & ~Qt.ItemIsEnabled)
            listing.setCurrentRow(next((i for i in range(listing.count())
                                         if available[listing.item(i).text()].isEnabled()), -1))

        query.textChanged.connect(populate)
        listing.itemActivated.connect(d.accept)
        populate()
        if d.exec() and listing.currentItem():
            action = available[listing.currentItem().text()]
            if action.isEnabled():
                action.trigger()
