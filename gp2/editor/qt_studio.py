"""GPed desktop application. All map and player operations use the shared libraries."""

from copy import deepcopy
from pathlib import Path

from PySide6.QtCore import QEvent, QSignalBlocker, QTimer
from PySide6.QtGui import QIcon
from PySide6.QtWidgets import (
    QApplication,
    QFileDialog,
    QInputDialog,
    QMainWindow, QTabBar,
    QMessageBox,
    QLineEdit,
    QPlainTextEdit,
    QAbstractSpinBox,
)

import graphics, map_library, recovery, players
from authoring import Authoring, LAYERS, TOOLS, VIEWS
from precision import EDIT
from placement import PLACE
from qt_placement import Rapid, Settings
from qt_precision import Precision, Options, access
from build import linked_assets
from custom_maps import new_map, require_games, custom_folder
from media import ROOT
from project import load, save, source, validate, entities
from terrain import districts, location
from qt_workspace import Workspace, workspace_settings
from qt_chrome import workspace_style
from qt_theme import apply_palette
from qt_commands import Commands, BLOCK_IDS
from qt_panels import Panels
from qt_dialogs import Dialogs, configure
from qt_play import Player
from qt_projects import ProjectPanel, resolve
from project_storage import MANIFEST, PENDING
from portable import Folder


class Studio(Commands, Workspace, Panels, Dialogs, Player, Authoring, QMainWindow):
    def __init__(self, p, path=None, folder=None, mission=None):
        super().__init__()
        self.graphics = graphics.read()
        self.snap = 2048
        self.visible = dict.fromkeys(LAYERS, True)
        self.locked = dict.fromkeys(LAYERS, False)
        self.include_donors = False
        self.documents = []
        self.world_preview = None
        self.link = None
        self.current = -1
        self.construction = None
        self.scope = "Objects"
        self.running = False
        self.switching = False
        self.registry = {}
        self.precision = Precision(self)
        self.rapid = Rapid(self)
        self.diagnostic = players.Diagnostic()
        self.build_shell()
        self.script.textChanged.connect(self.diagnostic.clear)
        QApplication.instance().focusChanged.connect(self.watch_input)
        self.add_document(p, path, folder, mission)
        self.restore_layout("last")
        if folder:
            self.panel('Project')
        self.set_playing(False)
        self.setAcceptDrops(True)
        if self.camera.conflicts:
            self.notice("Map key conflict · kept existing shortcuts · " + ", ".join(self.camera.conflicts))
        elif self.camera.nav.profile == "GPed Legacy":
            self.notice("GPed Legacy retained · Try Balanced in Settings → Viewport controls…")

    def event(self, event):
        # A modal can block the window without the compositor moving keyboard focus.
        if event.type() in (QEvent.WindowBlocked, QEvent.WindowDeactivate) and hasattr(self, "views"):
            if not self.perspective.placement.reviewing:
                self.cancel_inputs()
        if (event.type() in (QEvent.DevicePixelRatioChange, QEvent.FontChange, QEvent.ScreenChangeInternal)
                and hasattr(self, "rail_spec")):
            self.relayout.start()
        return super().event(event)

    def dragEnterEvent(self, event):
        if (
            not self.process
            and event.mimeData().hasUrls()
            and all(
                u.isLocalFile() and u.toLocalFile().lower().endswith((".gped", ".gpedproject",".png",".jpg",".jpeg",".bmp",".tga"))
                for u in event.mimeData().urls()
            )
        ):
            event.acceptProposedAction()

    def dropEvent(self, event):
        if self.process:
            return
        for url in event.mimeData().urls():
            path = Path(url.toLocalFile())
            if url.isLocalFile() and path.suffix.lower() in (".gped", ".gpedproject"):
                self.invoke(lambda: self.open_path(path))
            elif url.isLocalFile() and path.suffix.lower() in (".png",".bmp",".tga",".jpg",".jpeg"):
                self.invoke(lambda: self.projects.import_image(path))
        event.acceptProposedAction()

    def create_menus(self):
        self.projects = ProjectPanel(self)
        menus = {
            n: self.menuBar().addMenu("&" + n)
            for n in ("File", "Edit", "View", "Map", "Mission", "Tools", "Window", "Settings", "Help")
        }

        def action(menu, uid, name, fn, key=""):
            return self.register(menus[menu], uid, name, fn, key)

        action("File", "file.new", "New", self.new, "Ctrl+N")
        action("File", "file.project-new", "New project…", self.projects.create)
        action("File", "file.open", "Open…", self.open_file, "Ctrl+O")
        action("File", "file.library", "Custom maps…", self.library)
        action("File", "file.recover", "Recover…", self.recover)
        action("File", "file.save", "Save", self.save_map, "Ctrl+S")
        action("File", "file.save-as", "Save as…", lambda: self.save_map(True), "Ctrl+Shift+S")
        action("File", "file.project-copy", "Save a copy as project…", lambda: self.projects.create(True))
        action("File", "file.project-source", "Add project source…", self.projects.add_source)
        action("File", "file.restore", "Restore retail mission…", self.restore_retail)
        action("File", "file.close", "Close map", lambda: self.close_document(self.current), "Ctrl+W")
        action("File", "file.exit", "Exit", self.close, "Ctrl+Q")
        self.undo_action = action("Edit", "edit.undo", "Undo", lambda: self.history_action(False), "Ctrl+Z")
        self.redo_action = action(
            "Edit", "edit.redo", "Redo", lambda: self.history_action(True), "Ctrl+Shift+Z"
        )
        action("Edit", "edit.duplicate", "Duplicate", self.duplicate_current, "Ctrl+D")
        action("Edit", "edit.delete", "Delete", self.delete_selection, "Delete")
        action("Edit", "edit.palette", "Command palette…", self.palette, "Ctrl+Shift+P")
        for k, title in VIEWS.items():
            action("View", "view." + k, title, lambda key=k: self.show_views(self.mode, key))
        for mode in ("Single", "Pair", "Four"):
            action("View", "layout." + mode.lower(), mode, lambda m=mode: self.show_views(m, self.active))
        action("View", "view.maximise", "Maximise or restore", lambda: self.maximise(self.active), "Space")
        action("View", "view.fit", "Fit active view", self.fit, "Home")
        action("View", "view.next", "Next viewport", self.next_view, "Ctrl+Tab")
        action("View", "view.frame", "Frame selection", self.focus, "F")
        action("Map", "map.domes", "Domes and gates…", self.domes)
        action("Map", "map.sectors", "Orbital sectors…", self.sectors)
        action("Map", "map.import", "Import placement group…", self.import_group)
        action("Map", "map.material", "Transfer material…", self.material)
        action("Mission", "mission.settings", "Mission settings…", self.mission_settings)
        from qt_links import open_links
        action("Mission","mission.link","Link…",lambda:open_links(self,self.selected))
        action("Mission","mission.uses","Find script uses",lambda:self.uses(self.selected or ""))
        for i, tool in enumerate(EDIT, 1):
            self.register(menus["Tools"], "tool." + tool.lower(), tool,
                          lambda n=tool: self.set_tool(n), str(i), local=True)
        action("Tools", "tool.numeric", "Numeric transform", self.numeric_transform)
        for tool in EDIT[1:]:
            action("Tools", "eligible." + tool.lower(), "Select eligible only · " + tool,
                   lambda n=tool: self.select_many(access(self, n)[0]))
        self.rapid.register(action)
        for tool in TOOLS[1:]:
            action("Tools", "tool." + tool.lower(), tool, lambda n=tool: self.rapid.arm(n) if n in PLACE else self.set_tool(n))
        action("Tools", "tool.block", "Block", lambda: self.enter_scope("Cells"))
        action("Tools", "tool.contents", "Contents", lambda: self.enter_scope("Contents"))
        from qt_blocks import BINDINGS
        self.block_keys = BINDINGS
        block_menu = menus["Tools"].addMenu("Construction")
        from city_actions import register
        register(self, block_menu)
        for name, key in BINDINGS.items():
            self.register(block_menu, "block." + BLOCK_IDS[key], name,
                          lambda k=key: self.construction.keyboard(k), key, local=True)
        self.panel_actions = {}
        for n, dock in self.docks.items():
            name = n if n != "Mission script" else "Script panel"
            self.panel_actions[name] = self.register(
                menus["Window"], "panel." + n.lower().replace(" ", "-"), name, None, dock=dock)
        menus["Assets"] = menus["Window"].addMenu("Assets")
        action("Assets","browse.project","Project textures",self.projects.project_assets)
        for name, mode in (("Scenery browser", "SHP"), ("Actor browser", "actor"),
                           ("Terrain blocks", "Block"), ("Materials", "Target")):
            action("Assets", "browse." + mode.lower(), name, lambda m=mode: self.browse_library(m))
        action("Window", "window.toggle", "Hide or restore panels", self.toggle_panels, "F6")
        action("Window", "window.save", "Save workspace…", lambda: self.preset(True))
        action("Window", "window.restore", "Restore workspace…", lambda: self.preset(False))
        action("Window", "window.reset", "Reset workspace", self.default_layout)
        renderer = menus["Settings"].addMenu("3D renderer")
        renderer.setToolTipsVisible(True)
        def refresh_renderer():
            renderer.clear()
            live = self.perspective.live
            for name, enabled in (("Editor", False), ("Native · Custom Player", True)):
                item = renderer.addAction(name)
                item.setCheckable(True)
                item.setChecked(live.enabled == enabled)
                item.setEnabled(not self.running and (not enabled or self.p["version"] >= 2))
                item.triggered.connect(lambda checked=False, choice=enabled: live.choose(choice))
            retry = renderer.addAction("Retry native")
            retry.setEnabled(live.enabled and not self.running and self.p["version"] >= 2)
            retry.triggered.connect(live.retry)
            review = renderer.addAction(live.review_action())
            review.setEnabled(live.can_review())
            review.triggered.connect(live.toggle_review)
            renderer.addSeparator()
            status = renderer.addAction(live.status)
            status.setToolTip(live.info or "Custom City and Orbital maps only")
            status.setEnabled(False)
            if live.info:
                renderer.addAction("Renderer details…",lambda: QMessageBox.information(self,"3D renderer",live.status+"\n"+live.info))
        renderer.aboutToShow.connect(refresh_renderer)
        self.renderer_menu = renderer
        action("Settings", "settings.native", "Toggle native renderer",
               lambda: self.perspective.live.choose(not self.perspective.live.enabled))
        action("Settings", "settings.graphics", "Graphics…", self.graphics_settings)
        action("Settings", "settings.display", "Editor display…", self.appearance)
        action("Settings", "settings.keys", "Keyboard shortcuts…", self.shortcut_editor)
        action("Settings", "settings.libraries", "Game libraries…", lambda: configure(self))
        self.player_menu = menus["Settings"].addMenu("Debug").addMenu("Test player")
        self.player_menu.setToolTipsVisible(True)
        self.player_menu.aboutToShow.connect(self.player_choices)
        action("Help", "help.controls", "Viewport controls", self.camera.settings)
        action("Mission", "mission.script", "Mission script", self.show_script, "")
        action("Mission", "mission.check", "Check", self.check, "F7")
        self.play_action = action("Mission", "mission.play", "Play map", self.play, "F5")
        action("Mission", "mission.restart", "Restart test", self.restart)
        action("Mission", "mission.stop", "Stop and edit", self.stop, "Shift+F5")
        action("Mission", "mission.debugger", "Mission debugger", lambda: self.panel("Debugger"))

        action("Mission", "mission.here", "Play from here", lambda: self.construction.play_here())
        # A pre-existing mapping (including a chord prefix) wins over a new tool key.
        for tool in EDIT:
            a = self.commands[tool]
            seq = a.shortcut()
            if seq.count() and (seq.toString() in ("W","A","S","D","E","Q","Up","Down","Left","Right","+","-","=")
                    or any(other != a and other.shortcut().count() and other.shortcut()[0] == seq[0]
                           for other in self.commands.values())
                    or any(self.prefs.value("bindings/camera."+verb+str(i), "") == seq.toString()
                           for i in range(1, 5) for verb in ("store", "recall"))):
                self.camera.conflicts.append(seq.toString()+" · "+tool)
                a.setShortcut("")
        self.camera.menus(menus)
        inspect = action("View", "view.surface", "Inspect surface", self.perspective.inspection.toggle,
                         "Ctrl+Shift+I")
        inspect.setCheckable(True)
        key = inspect.shortcut()
        if key.count() and any(a != inspect and a.shortcut().count() and a.shortcut()[0] == key[0]
                               for a in self.commands.values()):
            self.camera.conflicts.append(key.toString()+" · Inspect surface")
            inspect.setShortcut("")
        for menu in (*menus.values(), self.camera.selector.menu()):
            menu.aboutToShow.connect(self.cancel_inputs)
        self.toolbar.populate()

    def numeric_transform(self):
        self.panel("Properties")
        if self.precision.fields:
            control = next(iter(self.precision.fields.values()))
            control.setFocus()
            self.props.ensureWidgetVisible(control, 0, 4)

    def next_view(self):
        keys = self.visible_keys()
        if len(keys) == 1:
            keys = self.pane_order
        self.show_views(self.mode, keys[(keys.index(self.active) + 1) % len(keys)])

    def invoke(self, fn):
        try:
            fn()
        except Exception as exc:
            self.error(exc)

    def player_choices(self):
        menu = self.player_menu
        menu.clear()
        choices = self.diagnostic.choices(self.p, self.opened, self.running or self.script.document().isModified())
        menu.addAction(players.NAMES[players.target(self.p)] + " · " + self.p["title"]).setEnabled(False)
        chosen = self.diagnostic.pin[0] if self.diagnostic.pin else None
        for role, name, enabled, tip in choices:
            action = menu.addAction(name)
            action.setToolTip(tip)
            action.setEnabled(enabled)
            action.setCheckable(True)
            action.setChecked(chosen == role)
            action.triggered.connect(lambda checked=False, key=role: self.choose_player(key))
        menu.addSeparator()
        menu.addAction("Next attempt only" if any(row[2] for row in choices[1:]) else choices[1][3]).setEnabled(False)

    def browse_library(self, mode):
        ui = self.browse(mode)
        if mode=="Block" and ui and ui is self.construction:
            ui.tabs.setCurrentIndex(0)
            if ui.pending:ui.dismiss()
            ui.browsing = True
            ui.scope.setCurrentText("All")
            ui.scale.setCurrentIndex(0)

    def set_playing(self, running):
        if self.link and running:
            self.link.reject()
        self.running = running
        if running:
            self.perspective.live.pause()
        else:
            self.perspective.update()
        self.cancel_inputs()
        self.play_action.setText("Stop test" if running else "Play map")
        self.play_action.setIconText("Stop" if running else "Play")
        self.play_action.setIcon(self.icons["Stop" if running else "Play"])
        self.toolbar.timer.start()
        self.update_commands()
        ui=getattr(self,"construction",None)
        if ui and running:ui.street.stop()
        if ui:ui.setEnabled(not running)
        if running:
            for browser in self.browsers.values():browser.dispose()
            self.browsers.clear()
        self.camera.selector.setEnabled(not running)
        self.camera.show_play_hints(running and not self.external)
        self.tabs.setEnabled(not running)
        for widget in self.full_buttons:
            widget.setEnabled(not running)
        self.rail.setEnabled(not running)
        self.lower.setEnabled(not running)
        for depth in self.depths.values():
            depth.setEnabled(not running)
        for name, dock in self.docks.items():
            dock.widget().setEnabled(not running or name == "Debugger")
        for view in self.views.values():
            view.setEnabled(not running)
        if not running:
            self.docks["Mission script"].widget().setEnabled(self.p["logic"] == "custom")
        self.update_commands()
        for title in self.view_titles.values():
            title.setEnabled(not running)
        self.pane_drag.refresh()

    def cancel_inputs(self, *, markers_only=False):
        self.perspective.inspection.stop()
        self.pane_drag.cancel()
        self.rapid.cancel()
        self.precision.cancel()
        for view in self.views.values():
            if (markers_only and view is self.perspective and not
                    (view.sequence or view.drag or view.movement or view.keys or self.camera.nav.look)):
                continue
            view.cancel_input()
        self.perspective.unfocus()

    def enter_scope(self, scope):
        if self.p.get("environment") != "City":
            self.browse("Block")
            return
        ui = self.browse("Block")
        ui.browsing = False
        ui.mode = "Block"
        ui.tabs.setCurrentIndex(1 if scope == "Contents" else 0)
        self.set_scope(scope)
        if scope=="Cells" and not ui.pending:
            QTimer.singleShot(0,ui,lambda:ui.widget().ensureWidgetVisible(ui.tree,2,2)
                              if ui.tree.isVisible() else None)
        self.notice("Drag Library blocks to Plan · drag a placed block to move · drag an exit to draw a street"
                    if scope=="Cells" else "Pick a part in Plan or 3D. Select returns to objects.")

    def set_scope(self, scope):
        if self.construction and scope!="Cells" and (self.construction.street.active or self.construction.street.routes.active):self.construction.street.stop()
        if self.scope != scope:
            if self.link:
                self.link.reject()
            self.cancel_inputs()
        self.scope = scope
        if scope != "Objects":
            self.rapid.clear()
            self.tool = "Select"
            self.precision.refresh()
        self.update_commands()
        self.redraw()

    def history_action(self, redo):
        editor = QApplication.focusWidget()
        if isinstance(editor, (QLineEdit, QPlainTextEdit)):
            (editor.redo if redo else editor.undo)()
        elif self.script.document().isModified():
            # A named map entry must never bypass a newer draft.
            self.show_script()
            self.notice("Apply or revert the mission draft before map Undo or Redo")
        else:
            self.undo(redo)

    def prepare_change(self, candidate):
        # Recovery.write uses project.save's fsync and same-directory replacement.
        try:
            if candidate != self.saved:
                self.recovery.write(candidate)
            else:
                self.recovery.clear()
        except (OSError, ValueError) as exc:
            self.notice(f"Recovery failed · edit refused · {exc}")
            return False
        return True

    def backup(self):
        # Qt has already staged the snapshot before the history transition.
        pass

    def history_context(self, redo):
        stack = self.future if redo else self.history
        if stack:
            return self.precision.options.history.get(id(stack[-1] if redo else self.p))

    def waypoint_step(self, redo, keys, region):
        # Check the actual transition. Never infer unchanged geometry from a
        # command label, a selection, or an old revision identifier.
        if region != self.region_id or not keys:
            return False
        target = (self.future if redo else self.history)[-1]
        after, before = (target, self.p) if redo else (self.p, target)
        if after.keys() != before.keys() or any(
                after[k] != before[k] for k in before if k != "objects"):
            return False
        a, b = after["objects"], before["objects"]
        return (tuple(a) == (*b, *keys) and all(a[k] == v for k,v in b.items())
                and all(a[k].get("kind") == "point" and "asset" not in a[k] for k in keys))

    def undo(self, redo):
        if self.construction and self.construction.street.routes.active:self.construction.street.stop()
        previous = self.p
        context = self.history_context(redo)
        direct = context and self.scope == "Objects"
        markers = bool(direct and self.waypoint_step(redo, context[1], context[2]))
        self.cancel_inputs(markers_only=markers)
        if direct:
            if not self.step_history(redo):
                return
            name, keys, region, *prior = context
            self.sync_regions(region)
            self.refresh(previous=previous, markers_only=markers,
                         repeat_panel=self.rapid.can_reanchor(),
                         history_selection=prior[0] if prior and not redo else keys)
            self.backup()
        else:
            super().undo(redo)
        # A history transition already requests a scene paint. Recreate the
        # preview targets and textures only for a changed material mapping.
        if self.p.get("textures") != previous.get("textures"):
            self.perspective.apply_graphics()
        ui = self.construction
        if ui:ui.street.restore_selection(previous)
        if self.p is not previous and context:
            name, keys, region, *prior = context
            if not direct:
                self.sync_regions(region)
                self.select_many(prior[0] if prior and not redo else keys)
            self.notice(("Redo " if redo else "Undo ") + name)

    def duplicate_current(self):
        ui=getattr(self,"construction",None)
        if self.scope != "Objects":
            if not ui or not ui.key:return
            if ui.inside:ui.duplicate()
            else:
                ui.copy()
                self.notice("Select a destination and paste the copied cells.")
        else:self.duplicate()

    def delete_selection(self):
        if not isinstance(QApplication.focusWidget(), (QLineEdit, QPlainTextEdit, QAbstractSpinBox)):
            ui=getattr(self,"construction",None)
            if self.scope != "Objects":
                if not ui or not ui.key:return
                if ui.inside:ui.delete_parts()
                else:
                    from construction import erase
                    ui.mutate(lambda p:[erase(p,k) for k in ui.keys])
            else:self.delete()

    def dirty(self):
        return self.p != self.saved or self.script.document().isModified()

    def title_changed(self):
        if self.current < 0:
            return
        title = self.p["title"] + (" •" if self.dirty() else "")
        self.tabs.setTabText(self.current, title)
        self.tabs.setTabToolTip(self.current, str(self.path or title))
        self.setWindowTitle(title + " — GPed")
        if not self.process:
            self.update_commands()

    def remember(self):
        if self.current < 0:
            return
        doc = self.documents[self.current]
        for key in (
            "p",
            "saved",
            "path",
            "history",
            "future",
            "recovery",
            "selection",
            "region_id",
            "debug",
        ):
            doc[key] = getattr(self, key)
        doc["draft"] = self.script.toPlainText() if self.script.document().isModified() else None
        doc["depths"] = {k:v.currentIndex() for k,v in self.depths.items()}
        doc["tool"] = self.tool
        doc["snap_index"] = self.snaps.currentIndex()
        doc["placement"] = {k:getattr(self,k) for k in (
            "asset","actor","actor_ref","place_y","brush","turn","rise","medium","fine",
            "over","over_turn","over_height","paint_scale")}
        ui = self.construction
        doc["scope"] = ((self.scope,tuple(ui.keys),tuple(ui.selected()),ui.isVisible())
                        if ui and self.scope != "Objects" else None)
        doc["camera"] = self.camera.snapshot()

    def open_path(self, path):
        resolved = resolve(self, path)
        if resolved:
            self.add_document(*resolved)
            return True
        return False

    def add_document(self, p, path=None, folder=None, mission=None):
        if self.process:
            return
        if path:
            path = Path(path).absolute()
            map_library.slot(path)
            if folder:
                for doc in self.documents:
                    existing = doc.get("folder")
                    if existing and existing.root.resolve() == folder.root.resolve():
                        if existing.raw != folder.raw:
                            raise ValueError("Project changed · refresh its open tab before continuing")
                        folder = existing
                        if hasattr(p,"folder"):p.folder = existing
                        break
            for i, doc in enumerate(self.documents):
                if doc["path"] and doc["path"].resolve() == path.resolve():
                    self.tabs.setCurrentIndex(i)
                    if folder:
                        doc.update(folder=folder, mission=mission)
                        self.projects.attach()
                        self.panel("Project")
                    return
        validate(p)
        obj = entities(p)["player"]
        where = location(districts(source(p), p), obj["x"], obj["z"])
        self.documents.append(
            dict(
                p=p,
                saved=deepcopy(p), folder=folder, mission=mission, opened=players.origin(path),
                path=path,
                history=[],
                precision=Options(),
                rapid=Settings(),
                snap_index=2,
                future=[],
                recovery=recovery.Recovery(),
                selection=("player",),
                region_id=where[0] if where else 0,
                debug=None,
            )
        )
        with QSignalBlocker(self.tabs):
            i = self.tabs.addTab(p["title"])
            for side in (QTabBar.ButtonPosition.LeftSide, QTabBar.ButtonPosition.RightSide):
                self.title_glyphs.watch(self.tabs.tabButton(i, side), "close")
            self.tabs.setCurrentIndex(i)
        self.switch_document(i)
        if folder:
            self.panel("Project")

    def switch_document(self, index):
        if index < 0 or index == self.current or self.process:
            return
        if self.link:
            self.link.reject()
        self.cancel_inputs()
        self.remember()
        self.switching = True
        self.current = index
        self.diagnostic.clear()
        doc = self.documents[index]
        self.opened = doc["opened"]
        for key in (
            "p",
            "saved",
            "path",
            "history",
            "future",
            "recovery",
            "selection",
            "region_id",
            "debug",
        ):
            setattr(self, key, doc[key])
        self.k = source(self.p)
        self.asset = self.actor = self.actor_ref = None
        self.tool = "Select"
        self.snaps.setCurrentIndex(doc["snap_index"])
        self.place_y = 2048
        self.brush = self.turn = self.rise = self.medium = self.fine = self.over = self.over_turn = (
            self.over_height
        ) = self.paint_scale = 0
        self.problems.clear()
        self.close_browsers()
        self.donors.setVisible(self.p["version"] == 1)
        self.sync_regions(self.region_id)
        self.set_script(doc.get("draft"))
        self.switching = False
        self.refresh()
        for key,depth in self.depths.items():
            depth.setCurrentIndex(doc.get("depths",{}).get(key,0))
        for key,value in doc.get("placement",{}).items():
            setattr(self,key,value)
        self.set_tool(doc.get("tool","Select"))
        if doc.get("scope") and self.p.get("environment")=="City":
            scope,keys,parts,shown = doc["scope"]
            self.enter_scope(scope)
            ui = self.construction
            for i,key in enumerate(keys):
                ui.pick(key,extend=i>0,inside=scope=="Contents")
            if scope=="Contents":
                ui.mark(parts)
            if not shown:
                ui.hide()
        self.perspective.apply_graphics()
        self.perspective.unfocus()
        self.perspective.pick = []
        self.perspective.markers.update()
        self.map.drag = self.map.hover = None
        self.camera.open(doc)
        self.projects.attach()
        self.results.refresh()
        self.update_debug()
        self.redraw()
        self.notice("Ready · F5 plays the current draft in 3D")

    def discard(self):
        if not self.dirty():
            return True
        result = QMessageBox.question(
            self,
            "Unsaved map",
            f"Save changes to {self.p['title']}?",
            QMessageBox.Save | QMessageBox.Discard | QMessageBox.Cancel,
            QMessageBox.Cancel,
        )
        return result == QMessageBox.Discard or (result == QMessageBox.Save and self.save_map())

    def close_document(self, index):
        if self.process:
            return
        self.tabs.setCurrentIndex(index)
        if len(self.documents) == 1:
            self.close()
            return
        if not self.discard():
            return
        self.release_recovery(self.recovery)
        self.documents.pop(index)
        with QSignalBlocker(self.tabs):
            self.tabs.removeTab(index)
        self.current = -1
        self.switch_document(self.tabs.currentIndex())

    def release_recovery(self, snapshot):
        # Called only after Save, confirmed discard or a published restore.
        # Keep a stranded snapshot available, never leave a live lock behind.
        try:
            snapshot.clear()
        except OSError as exc:
            if snapshot.lock:
                snapshot.lock.close()
            snapshot.folder = snapshot.lock = None
            self.error(f"Recovery copy left on disk · check File → Recover before reopening · {exc}")

    def closeEvent(self, event):
        self.retry = False
        self.closing = True
        self.stop()
        if self.process:
            self.closing = False
            event.ignore()
            return
        for index in range(len(self.documents)):
            self.tabs.setCurrentIndex(index)
            if not self.discard():
                self.closing = False
                event.ignore()
                return
        for doc in self.documents:
            self.release_recovery(doc["recovery"])
        if self.play_cache:
            try:
                self.play_cache.cleanup()
            except OSError as exc:
                self.error(f"Could not remove temporary graphics cache · {exc}")
            self.play_cache = None
        self.save_layout("last")
        self.close_browsers()
        self.perspective.cleanup()
        QApplication.instance().focusChanged.disconnect(self.watch_input)
        event.accept()

    def open_file(self):
        from PySide6.QtCore import QUrl

        issues = map_library.prepare()
        if issues:
            self.error(" ".join(issues))
        root = map_library.library_root()
        custom = custom_folder()
        custom.mkdir(parents=True, exist_ok=True)
        directory = custom if self.p["version"] >= 2 else root
        dialog = QFileDialog(self, "Open map or project", str(directory), "GPed (*.gped *.gpedproject)")
        dialog.setOption(QFileDialog.DontResolveSymlinks)
        dialog.setFileMode(QFileDialog.ExistingFile)
        dialog.setSidebarUrls(
            dialog.sidebarUrls() + [QUrl.fromLocalFile(str(p)) for p in (root, custom) if p.is_dir()]
        )
        if dialog.exec():
            path = Path(dialog.selectedFiles()[0])
            self.open_path(path)

    def library(self):
        from PySide6.QtWidgets import QDialogButtonBox
        from qt_common import Form, combo, button, label
        from custom_maps import describe

        folder = custom_folder()
        folder.mkdir(parents=True, exist_ok=True)
        examples = ROOT / "examples/gped"
        d = Form(self, "Custom maps", 610, 480)
        maps = d.add("Map", combo([]))
        details = label("")
        paths = []
        d.buttons.button(QDialogButtonBox.Ok).setText("Open")
        play = d.buttons.addButton("Open and play", QDialogButtonBox.ActionRole)
        play.clicked.connect(lambda: d.done(2))

        def inspect(i):
            valid = False
            try:
                if i < 0:
                    return
                if paths[i].name == MANIFEST:
                    path = paths[i]
                    if (path.parent / PENDING).exists():
                        details.setText("Interrupted save · choose Open to recover the previous revision")
                    else:
                        doc = Folder(path).doc
                        details.setText(doc["title"] + " · " + doc["release"] + "\n" + "\n".join(
                            ("★ " if m["id"] == doc["start"] else "") + m["path"] for m in doc["missions"]))
                        valid = True
                    return
                p = load(paths[i])
                details.setText(p["title"] + "\n\n" + describe(p))
                valid = True
            except (ValueError, OSError, KeyError, TypeError, IndexError, RuntimeError) as exc:
                details.setText(str(exc))
            finally:
                play.setEnabled(valid)
                d.buttons.button(QDialogButtonBox.Ok).setEnabled(valid or (i >= 0 and paths[i].name == MANIFEST))

        def refresh():
            paths[:] = sorted(p for p in folder.glob("*/" + MANIFEST)
                              if not p.parent.is_symlink() and not p.is_symlink()) + sorted(folder.glob("*.gped")) + [
                examples / n for n in ("relay-shift.gped", "outer-beacon.gped", "motorway-workshop.gped", "blackout-run.gped")
            ]
            maps.clear()
            maps.addItems(["Project · " + p.parent.name if p.name == MANIFEST else
                           ("Example · " if p.parent == examples else "Map · ") + p.stem for p in paths])

        maps.currentIndexChanged.connect(inspect)
        d.add("", button("Refresh", refresh))
        d.add("", details)
        refresh()
        answer = d.exec()
        if answer:
            path = paths[maps.currentIndex()]
            if self.open_path(path) and answer == 2:
                self.play()

    def save_map(self, as_new=False):
        if not self.commit_script():
            return False
        path = self.path
        folder_doc = self.projects.folder
        upgrade = self.p["version"]==3 and self.saved and self.saved["version"]<3
        choose = upgrade or as_new or not path or path.parent == ROOT / "examples/gped"
        try:
            if choose:
                folder = (
                    custom_folder() if self.p["version"] >= 2 else map_library.library_root() / "Custom"
                )
                if path and not folder_doc and not map_library.slot(path) and path.parent != ROOT / "examples/gped":
                    folder = path.parent
                folder.mkdir(parents=True, exist_ok=True)
                filename, _ = QFileDialog.getSaveFileName(
                    self, "Save map", str(folder / "untitled.gped"), "GPed maps (*.gped)"
                )
                if not filename:
                    return False
                path = Path(filename)
                if not path.suffix:
                    path = path.with_suffix(".gped")
                    if (
                        path.exists()
                        and QMessageBox.question(self, "Replace map?", path.name) != QMessageBox.Yes
                    ):
                        return False
                if any(
                    d["path"] and d["path"].resolve() == path.resolve()
                    for i, d in enumerate(self.documents)
                    if i != self.current
                ):
                    raise ValueError("That map is open in another tab.")
                if upgrade and self.path and path.resolve()==self.path.resolve():
                    raise ValueError("Save this v3 City under a new name to keep the original.")
                if map_library.slot(path):
                    raise ValueError("Open the campaign mission and use Save to publish it.")
                target = path.resolve()
                if target.parent.name == "Maps" and (target.parent.parent / MANIFEST).exists():
                    raise ValueError("Use Add map in the Project panel, or save a loose map outside Maps.")
            if folder_doc and not choose:
                folder_doc.save_map(self.projects.active, self.p, self.saved)
            elif map_library.slot(path):
                map_library.publish(path, self.p, self.saved)
            else:
                save(path, self.p)
        except Exception as exc:
            self.error(exc)
            return False
        self.path = path
        self.documents[self.current]["path"] = path
        self.diagnostic.clear()
        self.opened = self.documents[self.current]["opened"] = players.origin(path)
        if choose and folder_doc:
            self.documents[self.current].update(folder=None, mission=None)
            self.projects.attach()
        self.saved = deepcopy(self.p)
        self.title_changed()
        try:
            self.recovery.clear()
        except OSError as exc:
            self.error(f"Saved {path.name} · could not remove the recovery copy · {exc}")
        else:
            self.notice("Saved " + path.name)
        return True

    def restore_retail(self):
        if (
            map_library.slot(self.path)
            and QMessageBox.question(
                self,
                "Restore retail mission",
                "Replace this installed mission and discard edits?",
                QMessageBox.Yes | QMessageBox.No,
                QMessageBox.No,
            )
            == QMessageBox.Yes
        ):
            p = map_library.publish(self.path, self.p, self.saved, restore=True)
            self.p = p
            self.opened = self.documents[self.current]["opened"] = players.origin(self.path)
            self.saved = deepcopy(p)
            self.history.clear()
            self.future.clear()
            self.release_recovery(self.recovery)
            self.sync_regions(0)
            self.set_script()
            self.refresh()

    def recover(self):
        choices = recovery.available()
        if not choices:
            return self.notice("No interrupted edits to recover.")
        from datetime import datetime
        labels = []
        for snapshot in choices:
            try:
                modified = datetime.fromtimestamp(snapshot.stat().st_mtime)
                labels.append(f"{modified:%Y-%m-%d %H:%M:%S} · {snapshot.parent.name}")
            except OSError:
                labels.append(snapshot.parent.name)
        name, ok = QInputDialog.getItem(self, "Recover", "Interrupted edits", labels, 0, False)
        if not ok:
            return
        path = choices[labels.index(name)]
        try:
            claim = recovery.Recovery.claim(path)
        except (FileNotFoundError, BlockingIOError):
            return self.notice("Recovery is already open or removed · choose Recover again")
        try:
            p = load(path)
            if self.process:
                return self.notice("Stop the playtest before recovering a map")
            self.add_document(p)
            # Adopt the validated snapshot and its exclusive lock. A second
            # write could fail on a full disk, leaving an unprotected tab.
            doc = self.documents[self.current]
            self.saved = doc["saved"] = None
            self.recovery = doc["recovery"] = claim
            self.title_changed()
            self.notice("Recovered " + p["title"] + (" · Save a copy as project to keep textures" if
                        any(o.get("paint") for o in p["props"].values()) else " · Save As to keep this map"))
        finally:
            if self.recovery is not claim:
                claim.lock.close()

    def sync_regions(self, index):
        self.regions = districts(self.k, self.p)
        self.region_id = min(index, max(0, len(self.regions) - 1))
        with QSignalBlocker(self.regions_box):
            self.regions_box.clear()
            for i, r in enumerate(self.regions):
                name = self.p["districts"][i]["name"] if "districts" in self.p else f"Dome {i + 1}"
                self.regions_box.addItem(f"{name} · {r.columns} × {r.rows}")
            if not self.regions:
                self.regions_box.addItem("Orbital space")
            self.regions_box.setCurrentIndex(self.region_id)

    def set_region(self, index):
        if self.construction:self.construction.street.stop()
        if index < 0:
            return
        self.region_id = index
        self.close_browsers()
        self.refresh()
        self.map.fit()
        for view in self.elevations.values():
            view.pending_fit = True

    def refresh(self, *, markers_only=False, repeat_panel=False, previous=None, history_selection=None, script_edit=False):
        self.diagnostic.clear()
        self.perspective.inspection.stop()
        self.rapid.cancel()
        self.precision.cancel()
        revisions = {id(p) for p in [self.p, *self.history, *self.future]}
        meta = self.precision.options.history
        for key in set(meta) - revisions:
            del meta[key]
        for view in self.elevations.values():
            if view.drag:
                view.cancel()
        old_scene = getattr(self, "scene", None)
        self.rebuild_scene()
        # Link can add/remove stock donors. Only reuse GL when every
        # non-script field and the ordered, resolved scene still match.
        if (script_edit and previous is not None and old_scene is not None
                and self.p.keys() == previous.keys()
                and all(self.p[k] is previous[k] for k in self.p if k != "script")
                and tuple(old_scene) == tuple(self.scene) and old_scene == self.scene):
            markers_only = True
        self.results.refresh()
        ui=getattr(self,"construction",None)
        if ui and ui.key and not ui.retain_catalogue(previous):
            ui.load()
        for browser in self.browsers.values():
            if browser.scope.currentText() == "Used in map":
                browser.refresh()
        if history_selection is not None:
            self.selection = tuple(dict.fromkeys(k for k in history_selection if k in self.scene))
        else:
            self.selection = tuple(
                k for k in self.selection if k in self.scene and (
                    self.shown(self.scene[k]) or self.tool in EDIT[1:])
            )
        self.selected = self.selection[-1] if self.selection else None
        if not self.script.document().isModified() and (
            self.script.toPlainText() != self.p["script"]
            or self.script.isReadOnly() != (self.p["logic"] == "original")
        ):
            self.set_script()
        self.refresh_list()
        if repeat_panel:
            self.precision.refresh()
            self.rapid.repeat_panel()
        else:
            self.inspector()
        self.title_changed()
        self.redraw(markers_only=markers_only)

    def select(self, key):
        self.select_many([key] if key else [])

    def select_many(self, keys):
        if self.scope != "Objects":
            self.set_tool("Select")
        self.selection = tuple(dict.fromkeys(k for k in keys if k in self.scene))
        self.selected = self.selection[-1] if self.selection else None
        self.refresh_list()
        self.inspector()
        self.update_commands()
        self.redraw()

    def place(self, x, z):
        if self.tool == "Paint" and self.visible["Terrain"] and not self.locked["Terrain"]:
            from terrain import detail_index
            hit = location(self.regions,x,z)
            if hit and hit[0] == self.region_id and self.paint_scale < 2:
                key = "%d/%d" % hit
                old = self.p
                children = list(old.get("details",{}).get(key,{}))
                if children and self.paint_scale:
                    m,_ = detail_index(self.k,old,*hit,x,z,self.regions)
                    children = [k for k in children if k.startswith(f"f/{m}/")]
                if children:
                    from qt_city import confirm_kit
                    target = self.map.target()
                    if not confirm_kit(self,hit,children):
                        return
                    if self.p is not old or self.map.target()!=target:
                        self.notice("Target changed · pick the cell again")
                        return
        return super().place(x,z)

    def change(self, fn):
        if self.process:
            return False
        if self.script.document().isModified() and not self.commit_script():
            return False
        old = self.p
        result = super().change(fn)
        if old.get("textures") != self.p.get("textures"):
            self.perspective.apply_graphics()
        return result

    def check(self):
        self.problems.clear()
        if not self.commit_script():
            self.results.failed_draft()
            return False
        result=self.results.start()
        try:
            validate(self.p)
            self.projects.check()
            result.advance(1)
            self.results.require_current_libraries()
            require_games(editor=True, project=self.p)
            selected = players.select(self.p, self.opened)
            result.player_id = selected.build.digest[:12]
            result.player = selected
            bank = linked_assets(self.p)
            result.advance(2)
            self.results.checked(result)
            detail=""
            if hasattr(bank,"capacity"):
                detail=f" · blocks, sub-blocks, pavement {bank.capacity} · "+("extended" if bank.extended else "byte indices")
            self.notice(f"Check passed · {len(bank.changed)} linked resources"+detail)
            return True
        except Exception as exc:
            result.end("failed")
            self.results.checked(result)
            self.error(exc)
            return False


def main(options, path):
    # XWayland permits restoring the pointer after camera navigation.
    # Keep an explicit backend choice and leave child processes alone.
    import os
    argv = ["GPed"]
    if os.environ.get("DISPLAY") and os.environ.get("WAYLAND_DISPLAY") and not os.environ.get("QT_QPA_PLATFORM"):
        argv += ["-platform", "xcb;wayland"]
    app = QApplication.instance() or QApplication(argv)
    from qt_cursor import scaled_unlock_required
    app.gped_scaled_unlock = scaled_unlock_required(app)
    app.setApplicationName("GPed")
    app.setDesktopFileName("gpolice-editor")
    icon = ROOT / "assets/icons/gped.png"
    if icon.is_file():
        app.setWindowIcon(QIcon(str(icon)))
    # Startup dialogs have no Studio parent to inherit the workspace colours.
    def startup_style():
        theme = apply_palette(workspace_settings().value("appearance"))
        app.setStyleSheet(workspace_style(theme))

    if options.libraries:
        startup_style()
        configure(None)
        return
    try:
        require_games(editor=True, editing=True)
        resolved = resolve(None, path) if path else (new_map(), None)
        if not resolved:
            return
        window = Studio(*resolved)
    except (ValueError, OSError, KeyError) as exc:
        startup_style()
        if not path and isinstance(exc, FileNotFoundError):
            configure(None, exc)
        else:
            QMessageBox.critical(None, "GPed", str(exc))
        return
    window.show()
    app.exec()
