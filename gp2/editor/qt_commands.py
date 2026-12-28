"""Shared Qt actions, compact command strip and map shortcut ownership."""

from PySide6.QtCore import Qt, QEvent, QSize, QTimer
from PySide6.QtGui import QColor, QAction, QIcon, QKeySequence, QPixmap
from PySide6.QtWidgets import (QApplication, QAbstractSpinBox, QComboBox, QLineEdit,
    QPlainTextEdit, QToolBar, QToolButton, QMenu, QStyle, QWidget, QSizePolicy)

import map_library
from authoring import TOOLS
from precision import EDIT
from placement import COPY, RAPID
import city_actions
from qt_precision import access
from qt_views import ModelPreview, raster
from tool_icons import draw_tool
from qt_chrome import CommandFace
from qt_theme import RECOMMISSIONED, UNREALED

# Paths from the approved offline study. The Qt SVG image plugin is optional.
SYMBOLS = {
    "Road":"M3 21V14Q3 7 10 7H15Q17 7 17 5V2M11 21V16Q11 15 13 15H16Q22 15 22 8V2M7 21V18M7 15L8 12M11 11H14M17 11L19 9",
    "Prefab":"M2 6L8 3L14 6L8 9ZM2 6V13L8 16V9M14 6V10M10 14L16 11L22 14L16 17ZM10 14V19L16 22L22 19V14M16 17V22",
    "Interactive Duplicate": "M5 15H3V3H15V6M8 9H21V22H8Z M11 15H18M14.5 11.5V18.5",
    "Align": "M3 2V22M6 4H16V7H6ZM6 10H21V13H6ZM6 16H13V19H6Z",
    "Measure": "M3 15L15 3L21 9L9 21ZM6 12L10 16M9 9L11 11M12 6L16 10",
    "Move": "M12 2V22M2 12H22M8 6L12 2L16 6M8 18L12 22L16 18M6 8L2 12L6 16M18 8L22 12L18 16",
    "Rotate": "M20 10A8 8 0 1 0 19 16M20 4V10H14",
    "Resize": "M3 3H9V9H3ZM15 15H21V21H15ZM9 9L15 15M12 3H21V12M3 12V21H12",
    "Contents": "M3 4H21V20H3ZM8 4V20M11 8H18M11 12H16M11 16H18",
    "Stop": "M5 5H19V19H5Z",
    "Panels": "M2 4H22V20H2ZM16 4V20M16 12H22",
    "More": "M3 12H5M11 12H13M19 12H21",
    "Command": "M3 5H21V19H3ZM6 9L9 12L6 15M12 15H17",
    "Block": "M2 7L12 2L22 7L12 12ZM2 7V16L12 22L22 16V7M12 12V22M7 4.5L17 9.5V19M17 4.5L7 9.5V19",
    "Duplicate": "M5 15H3V3H15V6M8 9H21V22H8Z M11 15H18M14.5 11.5V18.5",
    "New": "M5 2H14L19 7V22H5ZM14 2V7H19M8 14H16M12 10V18",
    "Open": "M2 19V5H10L12 8H21V12M2 19L6 11H23L19 20H2Z",
    "Save": "M3 3H17L21 7V21H3ZM8 3V9H16V3M7 21V14H17V21",
    "Undo": "M9 5L3 11L9 17M3 11H14Q21 11 21 19",
    "Redo": "M15 5L21 11L15 17M21 11H10Q3 11 3 19",
    "Single": "M2 4H22V20H2Z",
    "Pair": "M2 4H22V20H2ZM12 4V20",
    "Four": "M2 4H22V20H2ZM12 4V20M2 12H22",
    "Fit": "M3 9V3H9M15 3H21V9M21 15V21H15M9 21H3V15M3 3L9 9M15 15L21 21M3 21L9 15M15 9L21 3",
    "Frame": "M3 9V3H9M15 3H21V9M21 15V21H15M9 21H3V15M15 12A3 3 0 1 1 9 12A3 3 0 1 1 15 12",
    "Browse": "M3 3H10V10H3ZM14 3H21V10H14ZM3 14H10V21H3ZM14 14H21V21H14Z",
    "Scene": "M3 3H9V9H3ZM6 9V19H14M6 12H14M14 10H21V14H14ZM14 17H21V21H14Z",
    "Layers": "M2 8L12 3L22 8L12 13ZM2 12L12 17L22 12M2 16L12 21L22 16",
    "Properties": "M3 6H8M12 6H21M3 12H14M18 12H21M3 18H6M10 18H21M8 4H12V8H8ZM14 10H18V14H14ZM6 16H10V20H6Z",
    "Script": "M8 7L3 12L8 17M16 7L21 12L16 17M14 4L10 20",
    "Check": "M3 13L9 19L21 5",
    "Play": "M6 3L21 12L6 21Z",
}

SHORT = {"Open…":"Open", "Fit active view":"Fit", "Frame selection":"Frame",
         "Mission script":"Script", "Play map":"Play", "Stop test":"Stop"}
LAYOUTS = ("Single", "Pair", "Four")
PANELS = ("Scene", "Layers", "Properties")
PLAY = "Play map"
GROUPS = (("New", "Open…", "Save"), ("Undo", "Redo"), LAYOUTS,
          ("Fit active view", "Frame selection"), ("Browse", *PANELS),
          ("Mission script", "Check", PLAY))
HINTS = {
    COPY:"Drag-free copy or array · signed gaps and heading step in Properties",
    "Align":"Select the fixed reference last · align, space or match headings",
    "Measure":"Pick two plane points or enter exact endpoints",
    "Sample existing":"Use the selected source and editable defaults without copying links",
    "Scenery":"Last source or browser · Recent and Favourites available",
    "Actor":"Aim with a Plan drag or Shift-drag in 3D · review Startup",
    "Waypoint":"Add a named point on the Y plane",
    "Lamp":"Preview a City light · RGB555 and radius in Properties",
    "Move": "Drag an axis, plane or centre · type exact offsets in Properties",
    "Rotate": "Drag the heading ring about world Y · choose a group pivot in Properties",
    "Resize": "Drag the radius grip of a City map lamp",
    "Inspect surface":"Read visible 3D triangle, depth and XYZ · point or use arrows · Esc exits",
    "Fit active view":"Fit the active projection or reframe 3D",
    "Frame selection":"Centre the current object, cell or part in the retained views",
    "Terrain blocks":"Inspect City sources or browse kit terrain without changing tools",
    "Road":"Drag a street in Plan · click to pin a route · right-click for the 8 × 8 tool",
    "Prefab":"Place linked assemblies or choose an independent copy",
    "Block":"Drag a Library block into Plan · drag empty cells with a brush · drag placed blocks to move",
    "Contents":"Inspect and edit parts of the selected City cell",
    "Select":"Work on scene objects and leave construction",
    "Duplicate":"Copy cells for pasting, or duplicate the selected objects or parts",
    "Mission script":"Edit custom source or original mission records",
    "Play map":"Test the current draft in the native player",
    "Stop test":"Return to the editor",
}
BLOCK_IDS = {"R":"rotate", "Shift+R":"reverse", "Enter":"accept", "PgUp":"raise",
             "PgDown":"lower", "Esc":"cancel", "[":"previous", "]":"next",
             "Backspace":"remove", "Ctrl+C":"copy", "Ctrl+X":"cut", "Ctrl+V":"paste"}


def symbol(name, theme):
    icon = QIcon()
    variants = [
        (QIcon.Normal, QIcon.Off, theme.icon),
        (QIcon.Normal, QIcon.On, theme.active_accent),
        (QIcon.Disabled, QIcon.Off, theme.inactive_icon),
    ]
    if theme is UNREALED:
        # Menu highlights use the deep indigo selection background too.
        variants.extend((mode, QIcon.Off, theme.selection_text)
                        for mode in (QIcon.Active, QIcon.Selected))
    for mode, state, colour in variants:
        if name in TOOLS:
            fill = theme.inactive_icon if mode == QIcon.Disabled else theme.tool_fill
            if theme is UNREALED and (state == QIcon.On or mode in (QIcon.Active, QIcon.Selected)):
                fill = colour
            px = QPixmap.fromImage(raster(28, 24, 2, lambda cr:
                draw_tool(cr, name, 28, 24, QColor(fill).getRgbF(), theme.tool_outline)))
        else:
            px = line_symbol(name, colour)
            if px.isNull():
                return QApplication.style().standardIcon(QStyle.SP_FileIcon)
        icon.addPixmap(px, mode, state)
        if theme is RECOMMISSIONED:
            break  # Retain the original Qt-generated disabled artwork.
    return icon


def line_symbol(name, colour):
    path = SYMBOLS.get(name, SYMBOLS["Command"])
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 24 24">'
           f'<path d="{path}" stroke="{colour}" stroke-width="1.8" '
           'stroke-linejoin="round" stroke-linecap="round" fill="none"/></svg>')
    px = QPixmap()
    px.loadFromData(svg.encode(), "SVG")
    return px


class CommandBar(QToolBar):
    """Wrap actions in independent presentations. Folding never hides a menu action."""
    def __init__(self, host):
        super().__init__("Commands", host)
        self.host = host
        self.setObjectName("commands")
        self.setMovable(False)
        self.setFloatable(False)
        self.faces = {}
        self.wrapper = {}
        self.spaces = []
        self.timer = QTimer(self, singleShot=True, interval=0)
        self.timer.timeout.connect(self.reflow)
        self.toggleViewAction().setEnabled(False)
        self.setFocusPolicy(Qt.NoFocus)

    def add_face(self, name, menu=None):
        b = CommandFace("play" if name == PLAY else "command", self)
        if name in self.host.commands:
            b.setDefaultAction(self.host.commands[name])
        else:
            b.setText(name)
        b.setFocusPolicy(Qt.StrongFocus)
        b.setIconSize(QSize(16, 16))
        if name in ("Check", PLAY):
            b.set_options(menu)
        elif menu:
            b.setMenu(menu)
            b.setPopupMode(QToolButton.InstantPopup)
        self.faces[name] = b
        self.wrapper[name] = self.addWidget(b)

    def populate(self):
        h = self.host
        def menu(names):
            m = QMenu(self)
            for name in names:
                m.addAction(h.commands[name])
            return m
        self.more = QMenu(self)
        self.menubar = QMenu("Menus",self)
        self.menubar.addActions(h.menuBar().actions())
        menus = {"Browse":menu(("Scenery browser","Actor browser","Terrain blocks","Materials")),
                 "Panels":menu(PANELS), "Layout":menu(LAYOUTS), "More":self.more,
                 "Check":menu(("Check","Problems")),
                 PLAY:menu(("Restart test","Stop and edit","Mission debugger","Play from here"))}
        for i, group in enumerate(GROUPS):
            if i:
                if i == len(GROUPS)-1:
                    space = QWidget()
                    space.setObjectName("commandSpace")
                    space.setSizePolicy(QSizePolicy.Expanding,QSizePolicy.Preferred)
                    self.addWidget(space)
                self.spaces.append(self.addSeparator())
            for name in group:
                self.add_face(name,menus.get(name))
            if i in (2,4):
                name = "Layout" if i == 2 else "Panels"
                self.add_face(name,menus[name])
            if i == 4:
                self.add_face("More",self.more)
        self.timer.start()

    def widgetForAction(self, action):
        for b in self.faces.values():
            if b.defaultAction() is action:
                return b
        return super().widgetForAction(action)

    def resizeEvent(self, event):
        super().resizeEvent(event)
        if hasattr(self,"timer"):
            self.timer.start()

    def reflow(self):
        h = self.host
        if not self.faces:
            return
        # Use the same logical dimensions for drawing and choosing overflow.
        sizes = {}
        for name,b in self.faces.items():
            label = h.mode if name == "Layout" else SHORT.get(name,name)
            if name == PLAY and h.running:
                label = "Stop"
            if name in ("Layout","Panels","Browse","More"):
                b.setIcon(h.icons[label])
                b.setToolTip(label if name != "Layout" else "Layout · " + h.mode)
            b.setText(label)
            b.setAccessibleName(label)
            self.wrapper[name].setText(label)
            side = b.unit(18)
            b.setIconSize(QSize(side, side))
            sizes[name] = (b.dimensions(Qt.ToolButtonTextBesideIcon).width(),
                           b.dimensions(Qt.ToolButtonIconOnly).width())
        normal = [n for group in GROUPS for n in group]
        hidden, small, extra = set(), set(), set()
        folded = h.menuBar().isHidden() and h.isVisible()
        if folded:
            extra.add("More")
        def fits():
            visible = (set(normal)-hidden) | extra
            return (sum(sizes[n][int(n in small)] for n in visible)
                    + 3*len(visible) + 64 <= self.width())
        if not fits():
            hidden.update(PANELS)
            extra.add("Panels")
        if not fits():
            hidden.update(LAYOUTS)
            extra.add("Layout")
        if not fits():
            hidden.update(("Browse","Fit active view","Frame selection","Mission script"))
            extra.add("More")
        if not fits():
            small.update(GROUPS[0]+GROUPS[1])
        if not fits():
            extra.difference_update(("Panels","Layout"))
            hidden.update(PANELS + LAYOUTS)
        for n in ("New","Open…","Save","Undo","Redo","Check"):
            if fits():
                break
            hidden.add(n)
        if not fits():
            small.add("Check")
        more = [self.menubar.menuAction()] if folded else []
        for n in normal:
            if n not in hidden or (n in PANELS and "Panels" in extra) or (n in LAYOUTS and "Layout" in extra):
                continue
            if n == "Browse":
                more.extend(self.faces[n].menu().actions())
            else:
                more.append(h.commands[n])
        if self.more.actions() != more:
            for previous in self.more.actions():
                self.more.removeAction(previous)
            self.more.addActions(more)
        for name,b in self.faces.items():
            self.wrapper[name].setVisible(name in extra or (name in normal and name not in hidden))
            b.setToolButtonStyle(Qt.ToolButtonIconOnly if name in small else Qt.ToolButtonTextBesideIcon)
            b.setFixedSize(b.sizeHint())
        for sep,group in zip(self.spaces,GROUPS[1:]):
            sep.setVisible(self.width() >= 720 and (any(n not in hidden for n in group)
                           or (group == LAYOUTS and "Layout" in extra)))
        self.faces["Browse"].setEnabled(not h.running)
        self.faces["Layout"].setEnabled(not h.running)


class Commands:
    def register(self, menu, uid, name, handler, default="", dock=None, local=False):
        # Name remains the lookup alias used by old scripts and QSettings.
        a = dock.toggleViewAction() if dock else QAction(name, self)
        assert uid not in self.registry and name not in self.commands
        self.registry[uid] = self.commands[name] = a
        a.setObjectName(uid)
        if name in SHORT:
            a.setIconText(SHORT[name])
        a.setProperty("alias",name)
        if dock:
            a.setText(name)
        elif name in ("Terrain blocks", "Mission script"):
            a.setText("Blocks" if name == "Terrain blocks" else "Mission script")
        if name in (*EDIT, *TOOLS, *LAYOUTS, "Block", "Contents", "Road", "Prefab"):
            a.setCheckable(True)
        if not dock:
            a.triggered.connect(lambda checked=False: self.dispatch(name, handler))
        if local:
            a.setShortcutContext(Qt.WidgetShortcut)
            for view in self.views.values():
                view.addAction(a)
        else:
            a.setShortcutContext(Qt.WindowShortcut)
            self.addAction(a)
        a.setAutoRepeat(False)
        old = self.prefs.value("shortcuts/" + name, default)
        raw = self.prefs.value("bindings/" + uid, old)
        key = QKeySequence(raw) if isinstance(raw,str) else QKeySequence(default)
        # Saving the shortcut dialog also saved unchanged defaults. Migrate
        # the old Stop default in memory, without rewriting the user's file.
        if uid == "mission.stop" and key == QKeySequence("Ctrl+Esc"):
            key = QKeySequence(default)
        if local and key.toString()=="Return":
            key = QKeySequence("Enter")
        if (raw and not key.toString()) or (local and key.count()>1):
            key = QKeySequence(default)
        a.setShortcut(key)
        menu.addAction(a)
        return a

    def dispatch(self, name, handler):
        if name != "Inspect surface":
            self.perspective.inspection.stop()
        if self.reason(name):
            self.notice(self.reason(name))
        else:
            self.invoke(handler)
        self.update_commands()

    def reason(self, name):
        if self.running:
            if name in ("Exit", PLAY, "Stop and edit", "Restart test", "Mission debugger",
                        "Hide or restore panels", "Command palette…", *self.panel_actions):
                return ""
            return "Stop the test before editing."
        if name == "Toggle native renderer" and self.p["version"] < 2 and not self.perspective.live.enabled:
            return "Open a custom City or Orbital map."
        why = city_actions.reason(self, name) or self.rapid.disabled(name)
        if why:
            return why
        if name in EDIT[1:] or name == "Numeric transform" or name.startswith("Select eligible only"):
            if self.scope != "Objects":
                return "Choose Select to return to Objects."
            if name == "Numeric transform":
                return "" if self.precision.base else "Choose Move, Rotate or Resize first."
            is_filter = name.startswith("Select eligible only")
            good, why = access(self, name.split()[-1])
            if is_filter:
                return "" if good and why else (why or "Already eligible.")
            return why
        if name in ("Stop and edit", "Restart test"):
            return "Start a test first."
        if name == "Restore retail mission…" and not self.slot_available:
            return "Open a campaign slot first."
        if name in ("Domes and gates…","Block","Terrain blocks","Paint","Lamp") and not self.regions:
            return "Requires city terrain."
        if name == "Orbital sectors…" and (self.regions or self.k.game != "gp2"):
            return "Requires an orbital map."
        if name == "Undo" and not (self.history or self.script.document().isUndoAvailable()):
            return "No earlier revision."
        if name == "Redo" and not (self.future or self.script.document().isRedoAvailable()):
            return "No later revision."
        ui = self.construction
        if name == "Contents" and self.p.get("environment") != "City":
            return "Requires a combined City."
        if name in ("Block","Contents") and self.p.get("environment")=="City" and (
                not self.visible["Terrain"] or self.locked["Terrain"]):
            return "Show and unlock Terrain first."
        if ui and ui.street.routes.active:
            if name in self.block_keys:
                return "" if self.block_keys[name] in ("Esc","Enter","R","Shift+R","Backspace","[","]") else "Finish the route first."
            if name in ("Check",PLAY) and not ui.street.routes.pins:
                return ""
            if name in ("Duplicate","Delete","Play from here","Inspect surface","Check",PLAY) or name in city_actions.OPERATIONS:
                return "Finish the route first."
        if name in self.block_keys or name == "Play from here":
            if self.scope == "Objects" or ui is None:
                return "Choose Block or Contents first."
            key = self.block_keys.get(name)
            if key not in ("Esc","Ctrl+C",None) and (self.locked["Terrain"] or not self.visible["Terrain"]):
                return "Show and unlock Terrain first."
            if key in ("R","Shift+R","PgUp","PgDown","[","]","Backspace") and self.scope=="Contents":
                return "Return to Cells before editing a block."
            if key not in ("Esc","[","]") and not ui.key:
                return "Select a cell first."
            if key=="Ctrl+V" and not getattr(self, "component_clip" if ui.inside else "city_clip",None):
                return "Copy a compatible selection first."
            if key in ("Ctrl+C","Ctrl+X") and ui.inside and not ui.selected():
                return "Select a component first."
            if key=="Backspace" and not ui.path and not (ui.chain and ui.chain[-1][1] is self.p):
                return "No recent placement to remove."
        if name == "Frame selection" and self.scope == "Objects" and not self.selection:
            return ""
        if name in ("Duplicate","Delete","Frame selection"):
            if self.scope != "Objects":
                if not ui or not ui.key:
                    return "Select a cell first."
                if self.scope == "Contents":
                    if not ui.selected() or any(k not in ui.records for k in ui.selected()):
                        return "Select a component first."
                    if name != "Frame selection" and any(
                        ui.records[k].get("locked") or ui.records[k]["kind"] not in ("part","light")
                        for k in ui.selected()):
                        return "Choose unlocked parts or lights."
                if name != "Frame selection" and (self.locked["Terrain"] or not self.visible["Terrain"]):
                    return "Show and unlock Terrain first."
            elif not self.selection or any(k not in self.scene for k in self.selection):
                return "Select a scene object first."
            elif name != "Frame selection":
                if any(self.locked[self.layer(self.scene[k])] for k in self.selection):
                    return "Unlock the selected layers first."
                if any(self.scene[k].get("kind") in ("player","gate","compound") for k in self.selection):
                    return "The selection contains a protected object."
        return ""

    def update_commands(self):
        if self.current < 0 or not hasattr(self,"scene") or self.switching:
            return
        self.slot_available = bool(map_library.slot(self.path))
        for redo, title in enumerate(("Undo", "Redo")):
            context = self.history_context(redo)
            self.commands[title].setText(title + (" " + context[0] if context else ""))
            self.commands[title].setIconText(title)
        ui = self.construction
        active = {"Cells":getattr(ui, "mode", "Block"), "Contents":"Contents"}.get(self.scope,self.tool)
        for name,a in self.commands.items():
            if name in LAYOUTS:
                a.setChecked(name == self.mode)
            elif name == "Repeat":
                a.setChecked(self.rapid.settings.repeat)
            elif name in (*EDIT, *TOOLS,*RAPID,"Block","Contents","Road","Prefab"):
                a.setChecked(name == active)
            reason = self.reason(name)
            a.setEnabled(not reason)
            a.setProperty("reason",reason)
            label = a.text()
            key = a.shortcut().toString(QKeySequence.NativeText)
            hint = " · ".join(x for x in (label, key, reason or HINTS.get(label)) if x)
            if name == PLAY and not self.running:
                from players import NAMES, target
                from custom_maps import project_title
                hint += " · " + NAMES[target(self.p)] + " · " + project_title(self.p)
            if name in ("Check", PLAY) or name in self.faces and self.faces[name].options is not None:
                hint += "\nRight-click for options · Menu or Shift+F10"
            if a.toolTip() != hint:
                a.setToolTip(hint)
        self.plan_tools.setVisible(self.scope=="Cells" and ui is not None)
        self.plan_tools.setEnabled(not self.running and not self.locked["Terrain"] and self.visible["Terrain"])
        if ui:
            self.plan_tools.setText(ui.street.routes.mode.currentText() if ui.street.routes.active
                                    else "8 × 8" if ui.tabs.currentIndex()==2 else "Brush" if ui.pending else "Draw")
            ui.update_footer()
        label = self.scope
        if self.scope != "Objects" and ui and ui.key:
            label += " › " + (ui.key if len(ui.keys)<=1 else f"{len(ui.keys)} cells · {ui.key}")
            if self.scope == "Contents" and ui.selected():
                label += " › " + (ui.selected()[-1] if len(ui.selected())==1 else f"{len(ui.selected())} parts")
        self.scope_button.setText(label)
        active_face = self.faces.get(active)
        if active_face and active != getattr(self, "_last_face", None):
            self.rail.ensureWidgetVisible(active_face,0,4)
            self._last_face = active
        self.scope_button.setAccessibleName("Editing scope · "+label)
        self.scope_button.setToolTip(label+" · Choose editing scope")
        self.scope_button.setEnabled(not self.running)
        if hasattr(self,"props"):
            self.property_scope(active, label, ui)

    def watch_input(self, old, new):
        # Only the focused control needs the shortcut guard. In particular,
        # do not intercept events from the renderer or a separate window.
        if old is not None:
            old.removeEventFilter(self)
        if isinstance(new,(QLineEdit,QPlainTextEdit,QAbstractSpinBox,QComboBox,ModelPreview)) and self.isAncestorOf(new):
            new.installEventFilter(self)

    def eventFilter(self, obj, event):
        if event.type()==QEvent.ShortcutOverride and isinstance(obj,QWidget) and self.isAncestorOf(obj):
            if isinstance(obj,(QLineEdit,QPlainTextEdit,QAbstractSpinBox,QComboBox,ModelPreview)):
                # Protect edits and model-view keys from map-scoped shortcuts.
                seq = QKeySequence(event.keyCombination())
                for name,a in self.commands.items():
                    if a.shortcut()==seq and name not in ("Save","Save as…","Check",PLAY,
                            "Stop and edit","Command palette…","Exit","Hide or restore panels"):
                        event.accept()
                        return True
        return super().eventFilter(obj,event)

