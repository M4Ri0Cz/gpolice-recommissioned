"""Independent asset windows. Only the Dock button creates a dock widget."""

from PySide6.QtCore import Qt, QSignalBlocker, QSize, QTimer
from PySide6.QtGui import QIcon, QImage, QPixmap
from PySide6.QtWidgets import (
    QDialog, QDockWidget, QHeaderView, QLabel, QLineEdit,
    QListWidget, QListWidgetItem, QSplitter, QStackedWidget, QTreeWidget,
    QTreeWidgetItem, QVBoxLayout,
)

from asset_browser import BrowserIndex, GAMES, PAGE, SORTS, TITLES, check
from asset_thumbnails import WIDTH, HEIGHT, thumbnail
from model_view import HELP
from qt_common import button, column, combo, label, row, scroll
from qt_views import ModelPreview


class AssetBrowser(QDialog):
    def __init__(self, host, mode):
        super().__init__(host)
        self.host = host
        self.dock = None
        self.current = None
        self.index = None
        self.setModal(False)
        self.setWindowFlags(Qt.Window | Qt.WindowCloseButtonHint | Qt.WindowMaximizeButtonHint)
        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        self.panel, box = column()
        layout.addWidget(self.panel)
        self.query = QLineEdit()
        self.query.setClearButtonEnabled(True)
        self.query.setAccessibleName("Search assets by name, ID or source")
        self.query.setPlaceholderText("Search name, ID or full source")
        self.grid_button = button("Thumbnails", self.toggle_grid)
        self.grid_button.setCheckable(True)
        self.pin = button("Dock", self.toggle_dock)
        self.pin.setToolTip("Attach to the editor or return to a separate window")
        box.addWidget(row(self.query, self.grid_button, self.pin))

        self.game = combo(GAMES)
        self.mission = combo([])
        self.scope = combo([])
        self.order = combo(SORTS)
        self.order.setMaximumWidth(145)
        self.direction = button("↑", self.flip_sort)
        self.direction.setFixedWidth(34)
        self.direction.setAccessibleName("Reverse sort order")
        self.direction.setToolTip("Reverse sort order")
        self.reverse = False
        for field, title in ((self.game, "Game"), (self.mission, "Mission"),
                             (self.scope, "Collection"), (self.order, "Sort by")):
            field.setAccessibleName(title)
        self.sources = row(self.game, self.mission, self.scope)
        box.addWidget(self.sources)

        self.split = QSplitter()
        self.split.setChildrenCollapsible(False)
        box.addWidget(self.split, 1)
        left, listing = column()
        self.split.addWidget(left)
        self.count = label("")
        listing.addWidget(row(self.count, self.order, self.direction))
        self.tree = QTreeWidget()
        self.tree.setObjectName("asset-list")
        self.tree.setUniformRowHeights(True)
        self.tree.setHeaderLabels(["Name", "Game", "ID", "Sources"])
        self.tree.setAccessibleName("Assets and sources")
        self.tree.setIndentation(16)
        self.tree.setAlternatingRowColors(True)
        header = self.tree.header()
        header.setSectionsClickable(True)
        header.setStretchLastSection(False)
        header.setSectionResizeMode(0, QHeaderView.Stretch)
        for column_id in (1, 2, 3):
            header.setSectionResizeMode(column_id, QHeaderView.ResizeToContents)
        header.sectionClicked.connect(self.sort_by)
        self.tree.currentItemChanged.connect(self.tree_selected)
        self.tree.itemExpanded.connect(self.expand)
        self.tree.itemActivated.connect(self.activate_item)
        self.grid = QListWidget()
        self.grid.setViewMode(QListWidget.IconMode)
        self.grid.setMovement(QListWidget.Static)
        self.grid.setResizeMode(QListWidget.Adjust)
        self.grid.setUniformItemSizes(True)
        self.grid.setIconSize(QSize(WIDTH, HEIGHT))
        self.grid.setGridSize(QSize(WIDTH + 22, HEIGHT + 48))
        self.grid.setAccessibleName("Asset thumbnails")
        self.grid.currentRowChanged.connect(self.select_group)
        self.grid.itemActivated.connect(lambda *_: self.apply())
        self.timer = QTimer(self)
        self.timer.setSingleShot(True)
        self.timer.timeout.connect(self.load_icons)
        self.grid.verticalScrollBar().valueChanged.connect(self.queue_icons)
        self.grid.viewport().installEventFilter(self)
        self.pages = QStackedWidget()
        self.pages.addWidget(self.tree)
        self.pages.addWidget(self.grid)
        listing.addWidget(self.pages, 1)
        self.prev = button("Previous", lambda: self.page(self.index.offset - PAGE))
        self.next = button("Next", lambda: self.page(self.index.offset + PAGE))
        listing.addWidget(row(self.prev, self.next))

        right, details = column()
        available = host.screen().availableGeometry()
        if available.height() < 510:
            # Retain the full model viewport and a stationary action button.
            # Tab into the preview controls to scroll them into view.
            column_panel, side = column()
            side.setContentsMargins(0, 0, 0, 0)
            pane = scroll(right)
            pane.setAccessibleName("Source and preview controls")
            side.addWidget(pane, 1)
            self.split.addWidget(column_panel)
        else:
            self.split.addWidget(right)
            side = details
        self.source = combo([])
        self.source.setAccessibleName("Exact source")
        self.source.currentIndexChanged.connect(self.source_changed)
        self.star = button("☆", self.favourite)
        self.star.setAccessibleName("Toggle favourite")
        self.star.setFixedWidth(40)
        self.star.setStyleSheet("font-size:17px; padding:1px")
        details.addWidget(row(self.source, self.star))
        self.hint = label("")
        self.hint.setToolTip(HELP)
        self.model = ModelPreview(host, self.hint.setText)
        self.image = QLabel()
        self.image.setAlignment(Qt.AlignCenter)
        details.addWidget(self.model, 3)
        details.addWidget(self.image, 3)
        self.enlarge = button("View in 3D…", self.enlarge_model)
        self.reset = button("Reset", self.model.reset_view)
        self.controls = row(self.reset, self.enlarge)
        details.addWidget(self.hint)
        details.addWidget(self.controls)
        self.info = label("")
        self.info.setTextInteractionFlags(Qt.TextSelectableByMouse)
        self.info.setAlignment(Qt.AlignTop | Qt.AlignLeft)
        details.addWidget(scroll(self.info), 2)
        self.use = button("Use selection", self.apply)
        self.use.setDefault(False)
        self.use.setObjectName("use-asset")
        side.addWidget(self.use)
        self.split.setSizes([510, 350])
        self.resize(min(930, available.width() - 36), min(620, available.height() - 54))
        self.start(mode)
        self.query.textChanged.connect(lambda *_: self.refresh())
        for field in (self.game, self.mission, self.scope, self.order):
            field.currentIndexChanged.connect(lambda *_: self.refresh())

    def start(self, mode, slot=None):
        self.mode = mode
        self.pending_hit = None
        self.target = self.host.selected if mode == "Replace" else slot
        title = TITLES[mode]
        if self.target is not None:
            title += " · " + self.target
        self.setWindowTitle(title)
        if self.dock:
            self.dock.setWindowTitle(title)
        if not self.index or self.index.kind != ("SHP" if mode == "Replace" else mode):
            self.index = BrowserIndex(mode, self.host.k)
            for field, items in ((self.mission, self.index.missions), (self.scope, self.index.scopes)):
                with QSignalBlocker(field):
                    field.clear()
                    field.addItems(items)
                    field.setCurrentIndex(0)
            with QSignalBlocker(self.query), QSignalBlocker(self.game):
                self.game.setCurrentIndex(0)
                self.query.clear()
            self.sources.setVisible(self.index.personal)
            self.star.setVisible(self.index.personal)
            if mode == "actor":
                self.tree.headerItem().setText(3, "Template")
                self.order.setItemText(4, "Template")
        self.refresh()

    def present(self):
        if self.dock is not None and self.dock.isHidden():
            return self.toggle_dock()
        self._raise_window()

    def _raise_window(self):
        window = self.dock or self
        window.show()
        window.raise_()
        window.activateWindow()
        self.query.setFocus()
        self.query.selectAll()

    def toggle_dock(self):
        if self.dock is None:
            self.hide()
            dock = self.dock = QDockWidget(self.windowTitle(), self.host)
            dock.setObjectName("asset-browser-" + self.index.kind)
            dock.setFeatures(QDockWidget.DockWidgetClosable)
            dock.setAllowedAreas(Qt.NoDockWidgetArea)
            dock.setWidget(self.panel)
            self.split.setOrientation(Qt.Vertical)
            self.pin.setText("Pop out")
            self.host.addDockWidget(Qt.RightDockWidgetArea, dock)
            peers = [w.dock for w in self.host.browsers.values()
                     if w is not self and w.dock and not w.dock.isHidden()]
            props = self.host.docks["Properties"]
            if peers or not props.isHidden() and not props.isFloating():
                self.host.tabifyDockWidget(peers[0] if peers else props, dock)
            self.host.resizeDocks([dock], [min(420, self.host.width() // 2)], Qt.Horizontal)
        else:
            dock, self.dock = self.dock, None
            self.layout().addWidget(self.panel)
            self.host.removeDockWidget(dock)
            dock.deleteLater()
            self.split.setOrientation(Qt.Horizontal)
            self.pin.setText("Dock")
        self.panel.show()
        self.split.setSizes([240, 320] if self.dock else [510, 350])
        self._raise_window()

    def hideEvent(self, event):
        self.pending_hit = None
        super().hideEvent(event)

    def dispose(self):
        self.timer.stop()
        self.model.cleanup()
        if self.dock:
            self.host.removeDockWidget(self.dock)
            self.dock.deleteLater()
        self.hide()
        self.deleteLater()

    def sort_by(self, column):
        if self.order.currentIndex() == column + 1:
            self.flip_sort()
        else:
            self.reverse = False
            self.direction.setText("↑")
            self.order.setCurrentIndex(column + 1)

    def flip_sort(self):
        self.reverse = not self.reverse
        self.direction.setText("↓" if self.reverse else "↑")
        self.refresh()

    def refresh(self):
        keep = self.current.ref if self.current else None
        self.index.filter(self.host.p, self.query.text(), self.game.currentText(),
                          self.mission.currentText(), self.scope.currentText(),
                          self.order.currentIndex(), self.reverse)
        self.page(0, keep)

    def toggle_grid(self):
        self.pages.setCurrentIndex(int(self.grid_button.isChecked()))
        self.page(self.index.offset, self.current.ref if self.current else None)

    def eventFilter(self, widget, event):
        if event.type() in (event.Type.Resize, event.Type.Show):
            self.queue_icons()
        return super().eventFilter(widget, event)

    def queue_icons(self, *_):
        if self.grid.isVisible():
            self.timer.start(15)

    def load_icons(self):
        if not self.grid.isVisible():
            return
        rect = self.grid.viewport().rect()
        from time import perf_counter
        deadline = perf_counter() + .004
        for i, group in enumerate(self.index.visible):
            item = self.grid.item(i)
            if item.icon().isNull() and rect.intersects(self.grid.visualItemRect(item)):
                r = group[0]
                data = thumbnail(self.index.kind, r.lib, r.rid)
                image = QImage(data, WIDTH, HEIGHT, WIDTH * 3, QImage.Format_RGB888)
                item.setIcon(QIcon(QPixmap.fromImage(image)))
                # Amortise timer and layout overhead for cached thumbnails.
                # Yield between costly items so scrolling can change the page.
                if perf_counter() >= deadline:
                    self.timer.start(1)
                    break

    def page(self, offset, keep=None):
        self.timer.stop()
        data = self.index
        data.page(offset, keep)
        self.count.setText(data.status)
        self.count.setToolTip("Unavailable in this kit or library:\n" + "\n".join(data.missing)
                              if data.missing else "")
        self.prev.setEnabled(data.offset > 0)
        self.next.setEnabled(data.offset + PAGE < len(data.groups))
        grid = self.grid_button.isChecked()
        selected = variant = 0
        with QSignalBlocker(self.tree), QSignalBlocker(self.grid):
            self.tree.clear()
            self.grid.clear()
            for i, group in enumerate(data.visible):
                r = group[0]
                for j, choice in enumerate(group):
                    if choice.ref == keep:
                        selected, variant = i, j
                if grid:
                    caption = f"{r.game} · {r.rid}"
                    if self.mode == "actor":
                        caption += " · " + r.ref.rsplit("/", 1)[1]
                    item = QListWidgetItem(f"{r.name}\n{caption}", self.grid)
                    item.setSizeHint(self.grid.gridSize())
                    item.setToolTip(r.name + " · " + r.source)
                else:
                    last = (r.mission + " · " + r.ref.rsplit("/", 1)[-1]
                            if self.mode == "actor" else str(len(group)))
                    item = QTreeWidgetItem(self.tree, [r.name, r.game, str(r.rid), last])
                    item.setToolTip(0, r.ref if len(group) == 1 else "Expand to choose the exact source")
                    if len(group) > 1:
                        item.setChildIndicatorPolicy(QTreeWidgetItem.ShowIndicator)
            if data.visible:
                if grid:
                    self.grid.setCurrentRow(selected)
                    self.grid.scrollToItem(self.grid.currentItem())
                else:
                    item = self.tree.topLevelItem(selected)
                    if variant:
                        self.expand(item)
                        item.setExpanded(True)
                        item = item.child(variant)
                    self.tree.setCurrentItem(item)
                    self.tree.scrollToItem(item)
        self.select_group(selected if data.visible else -1, variant)
        self.queue_icons()

    def expand(self, item):
        if not item.childCount() and not item.parent():
            for r in self.index.visible[self.tree.indexOfTopLevelItem(item)]:
                child = QTreeWidgetItem(item, [r.mission, r.game, str(r.rid), ""])
                child.setToolTip(0, r.ref)

    def tree_selected(self, item, _old):
        if item:
            parent = item.parent()
            self.select_group(self.tree.indexOfTopLevelItem(parent or item),
                              parent.indexOfChild(item) if parent else 0)

    def activate_item(self, item, column):
        if item.parent() or len(self.group) == 1:
            self.apply()

    def select_group(self, i, variant=0):
        self.group = self.index.visible[i] if i >= 0 else []
        with QSignalBlocker(self.source):
            self.source.clear()
            for r in self.group:
                self.source.addItem(r.source + (" · Current kit" if r.lib == self.host.k else ""))
            self.source.setCurrentIndex(variant if self.group else -1)
        self.inspect(variant if self.group else -1)

    def source_changed(self, i):
        if i < 0:
            return
        if not self.grid_button.isChecked() and len(self.group) > 1:
            item = self.tree.currentItem()
            root = item.parent() or item
            root.setExpanded(True)
            with QSignalBlocker(self.tree):
                self.tree.setCurrentItem(root.child(i))
        self.inspect(i)

    def inspect(self, index):
        self.current = r = self.group[index] if index >= 0 else None
        self.use.setEnabled(False)
        self.star.setEnabled(bool(r))
        self.source.setToolTip(r.ref if r else "")
        self.star.setText("☆")
        self.image.clear()
        is_model = bool(r) and self.index.kind in ("SHP", "actor")
        self.model.setVisible(is_model)
        self.controls.setVisible(is_model)
        self.hint.setVisible(is_model)
        self.image.setVisible(bool(r) and not is_model)
        if not r:
            self.model.set_model()
            self.info.setText("No matching sources. Clear the search or change the filters.")
            return
        starred = r.ref in self.index.saved("Favourites")
        self.star.setText("★" if starred else "☆")
        self.star.setToolTip("Remove favourite" if starred else "Add this source to favourites")
        if is_model:
            self.model.set_model(r.lib, r.rid)
            self.enlarge.setEnabled(self.model.subject is not None)
        try:
            info = check(self.index.kind, r, self.host.k)
            if self.mode == "Block":
                self.image.setPixmap(self.host.tile(r.rid, 160))
            elif not is_model:
                w, h, data = r.lib.texture(r.rid)
                img = QImage(bytes(data), w, h, w * 4, QImage.Format_RGBA8888)
                self.image.setPixmap(QPixmap.fromImage(img).scaled(200, 145, Qt.KeepAspectRatio))
            elif self.mode == "actor":
                info = r.ref + "\n" + info
            self.info.setText(info)
            self.use.setEnabled(True)
        except Exception as exc:
            self.info.setText(f"{r.ref}\n{exc}")

    def enlarge_model(self):
        if self.current:
            self.host.view_model(self.current.lib, self.current.rid)

    def remember(self, row, name):
        try:
            self.index.remember(row, name)
        except OSError as exc:
            self.info.setText(f"Cannot save the browser list · {exc}")
        if self.scope.currentText() == name:
            self.refresh()

    def favourite(self):
        if self.current:
            self.remember(self.current, "Favourites")
            if self.current:
                self.inspect(self.source.currentIndex())

    def apply(self):
        if self.current and self.use.isEnabled() and not self.host.process:
            self.host.invoke(self.use_source)

    def use_source(self):
        host, r = self.host, self.current
        if host.k != self.index.target:
            raise ValueError("Reopen the browser for this map.")
        if self.mode == "Target":
            self.start("TEX", str(r.rid))
            return
        if self.mode == "TEX":
            if not host.change(lambda p: p["textures"].update({self.target: r.key})):
                return
        elif self.mode == "Replace":
            if host.locked["Scenery"] or self.target not in host.p["props"] or host.selected != self.target:
                raise ValueError("Select the original prop and unlock Scenery before replacing its model.")
            if host.p["props"][self.target].get("paint"):
                raise ValueError("Restore original mapping on this object before replacing its model")
            if not host.change(lambda p: p["props"][self.target].update(asset=r.key)):
                return
        elif self.mode == "Block":
            host.brush = r.rid
            host.paint_scale = 0
            host.set_tool("Paint")
        else:
            hit, self.pending_hit = self.pending_hit, None
            if host.rapid.use(r, self.mode, hit) is False:
                return
        self.remember(r, "Recent")
        host.notice("Selected " + r.ref)
        if self.mode in ("Replace", "TEX"):
            (self.dock or self).hide()
