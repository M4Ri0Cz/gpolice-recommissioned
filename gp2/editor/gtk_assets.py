"""Combined-library windows for GTK 3. Docking is always an explicit action."""

from gi.repository import Gtk, GdkPixbuf, GLib

from asset_browser import BrowserIndex, GAMES, TITLES, PAGE, check, controller
from asset_thumbnails import WIDTH, HEIGHT, thumbnail
from gtk_views import ModelPreview
from model_view import HELP
from widgets import box, button, combo, label, pack, pad, scrolled, strip, ui


class Browser:
    def __init__(self, host, mode, target=None):
        self.host, self.mode, self.target = host, mode, target
        self.index = index = BrowserIndex(mode, host.k)
        self.current = self.task = None
        self.updating = self.docked = False
        title = TITLES[mode] + (f" · {target}" if target else "")
        self.window = Gtk.Window(title=title, transient_for=host, destroy_with_parent=True)
        ui.fit(self.window, 970, 620, host)
        self.window.connect("delete-event", self.hide)
        self.window.connect("destroy", lambda *_: setattr(self, "updating", True))
        self.window.connect("key-press-event", self.key)
        body = pad(box(True), 6)
        self.shell = scrolled(body)
        self.window.add(self.shell)
        top = box()
        pack(body, strip(top))
        self.query = pack(top, Gtk.SearchEntry(), True)
        self.query.set_placeholder_text("Name, ID or full source")
        self.grid_button = pack(top, Gtk.ToggleButton(label="Thumbnails"))
        self.pin = pack(top, button("Dock", self.toggle_dock))
        pack(top, button("Close", self.hide))
        filters = box()
        pack(body, strip(filters))
        self.game = pack(filters, combo(GAMES), True)
        self.mission = pack(filters, combo(index.missions), True)
        self.scope = pack(filters, combo(index.scopes), True)
        self.order = pack(filters, combo(index.sorts), True)
        self.direction = pack(filters, Gtk.ToggleButton(label="↓"))
        self.direction.set_tooltip_text("Reverse sort order")
        self.panes = pack(body, Gtk.Paned(orientation=Gtk.Orientation.HORIZONTAL), True)
        left, right = box(True), box(True)
        self.panes.pack1(left, True, True)
        self.panes.pack2(right, True, True)
        self.panes.set_position(485)
        self.stack = pack(left, Gtk.Stack(), True)
        self.tree = Gtk.TreeView()
        self.tree.set_enable_search(False)
        self.tree.set_fixed_height_mode(True)
        for i, name in enumerate(("Name", "Game", "ID", "Template" if mode == "actor" else "Sources")):
            col = Gtk.TreeViewColumn(name, Gtk.CellRendererText(), text=i)
            col.set_sizing(Gtk.TreeViewColumnSizing.FIXED)
            col.set_fixed_width([150, 58, 60, 152 if mode == "actor" else 75][i])
            col.set_expand(i == 0)
            col.set_resizable(True)
            col.set_clickable(True)
            col.connect("clicked", lambda _, n=i: self.sort_by(n + 1))
            self.tree.append_column(col)
        self.tree.connect("row-expanded", self.expand)
        self.tree.get_selection().connect("changed", self.selected)
        self.tree.connect("row-activated", self.activated)
        self.stack.add_named(scrolled(self.tree, 260, 110), "list")
        self.grid = Gtk.IconView()
        self.grid.set_name("asset-grid")
        self.grid.set_item_width(WIDTH + 8)
        self.grid.set_selection_mode(Gtk.SelectionMode.SINGLE)
        self.grid.connect("selection-changed", self.selected)
        self.grid.connect("item-activated", lambda *_: self.apply())
        self.grid.connect("size-allocate", self.queue_icons)
        pane = scrolled(self.grid)
        pane.get_vadjustment().connect("value-changed", self.queue_icons)
        self.stack.add_named(pane, "grid")
        nav = pack(left, box())
        self.back = pack(nav, button("Previous", lambda: self.page(index.offset - PAGE)))
        self.total = pack(nav, label(), True)
        self.next = pack(nav, button("Next", lambda: self.page(index.offset + PAGE)))
        choose = pack(right, box())
        self.source = pack(choose, combo([]), True)
        self.source.connect("changed", self.source_changed)
        self.star = pack(choose, button("☆", self.favourite, "Toggle favourite"))
        if mode == "TEX":
            self.preview = pack(right, Gtk.Image(), True)
        else:
            hint = label()
            hint.set_tooltip_text(HELP)
            self.preview = pack(right, ModelPreview(host, hint.set_text), True)
            ui.request(self.preview, 220, 145)
            controls = pack(right, box())
            pack(controls, hint, True)
            pack(controls, button("Reset", self.preview.reset_view))
        self.desc = label()
        self.desc.set_selectable(True)
        self.desc.set_yalign(0)
        pack(right, scrolled(self.desc, 220, 68), True)
        if mode == "actor" and host.p["version"] == 1:
            pack(right, button("Browse by kit…", self.campaign_actor))
        self.use = pack(right, button("Use selection", self.apply, style="primary"))
        self.query.connect("search-changed", self.refresh)
        for field in (self.scope, self.game, self.mission, self.order):
            field.connect("changed", self.refresh)
        self.direction.connect("toggled", self.refresh)
        self.grid_button.connect("toggled", self.toggle_grid)
        self.refresh()

    def campaign_actor(self):
        self.hide()
        self.host.set_tool("Actor")
        self.host.campaign_actor()

    def present(self):
        if self.docked:
            tabs = self.host.workspace.asset_tabs
            tabs.show()
            tabs.set_current_page(tabs.page_num(self.shell))
        else:
            self.window.show_all()
            self.window.present()
        self.shell.show_all()
        self.query.grab_focus()

    def key(self, _widget, event):
        from gi.repository import Gdk
        return self.hide() if event.keyval == Gdk.KEY_Escape else False

    def hide(self, *_):
        if self.docked:
            self.toggle_dock(False)
        self.window.hide()
        return True

    def dispose(self):
        self.updating = True
        if self.task:
            GLib.source_remove(self.task)
            self.task = None
        self.hide()
        self.window.destroy()

    def toggle_dock(self, show=True):
        tabs = self.host.workspace.asset_tabs
        if self.docked:
            tabs.remove_page(tabs.page_num(self.shell))
            if not tabs.get_n_pages():
                tabs.hide()
            self.window.add(self.shell)
            self.panes.set_orientation(Gtk.Orientation.HORIZONTAL)
            self.panes.set_position(485)
            self.pin.set_label("Dock")
        else:
            self.window.hide()
            self.window.remove(self.shell)
            tabs.append_page(self.shell, label(self.window.get_title()))
            self.panes.set_orientation(Gtk.Orientation.VERTICAL)
            self.panes.set_position(200)
            self.pin.set_label("Pop out")
        self.docked = not self.docked
        if show:
            self.present()

    def sort_by(self, column):
        if self.order.get_active() == column:
            self.direction.set_active(not self.direction.get_active())
        else:
            self.order.set_active(column)

    def refresh(self, *_):
        self.index.filter(self.host.p, self.query.get_text(), self.game.get_active_text(),
                          self.mission.get_active_text(), self.scope.get_active_text(),
                          self.order.get_active(), self.direction.get_active())
        self.page(0, self.current.ref if self.current else None)

    def toggle_grid(self, *_):
        self.stack.set_visible_child_name("grid" if self.grid_button.get_active() else "list")
        self.page(self.index.offset, self.current.ref if self.current else None)

    def queue_icons(self, *_):
        if not self.task and self.grid.get_mapped():
            self.task = GLib.timeout_add(8, self.load_icon)

    def load_icon(self):
        self.task = None
        visible = self.grid.get_visible_range() if self.grid.get_mapped() else None
        if visible:
            first, last = visible
            model = self.grid.get_model()
            for i in range(first.get_indices()[0], min(len(model), last.get_indices()[0] + 1)):
                if model[i][0] is None:
                    r = self.index.visible[i][0]
                    data = thumbnail(self.index.kind, r.lib, r.rid)
                    model[i][0] = GdkPixbuf.Pixbuf.new_from_bytes(
                        GLib.Bytes.new(data), GdkPixbuf.Colorspace.RGB, False, 8, WIDTH, HEIGHT, WIDTH * 3)
                    self.queue_icons()
                    break
        return False

    def page(self, offset, keep=None):
        data = self.index
        data.page(offset, keep)
        self.total.set_text(data.status)
        self.total.set_tooltip_text("\n".join(data.missing) or None)
        self.back.set_sensitive(data.offset > 0)
        self.next.set_sensitive(data.offset + PAGE < len(data.groups))
        self.updating = True
        grid = self.grid_button.get_active()
        chosen = variant = 0
        model = Gtk.ListStore(GdkPixbuf.Pixbuf, str) if grid else Gtk.TreeStore(str, str, str, str)
        for i, group in enumerate(data.visible):
            r = group[0]
            for j, item in enumerate(group):
                if item.ref == keep:
                    chosen, variant = i, j
            if grid:
                model.append((None, f"{r.name}\n{r.game} · {r.rid}"))
            else:
                last = f"{r.mission} · {r.ref.split('/')[-1]}" if self.mode == "actor" else str(len(group))
                parent = model.append(None, (r.name, r.game, str(r.rid), last))
                if len(group) > 1:
                    model.append(parent, ("", "", "", ""))
        if grid:
            self.grid.set_model(model)
            self.grid.set_pixbuf_column(0)
            self.grid.set_text_column(1)
            if data.visible:
                path = Gtk.TreePath.new_from_indices([chosen])
                self.grid.select_path(path)
                self.grid.scroll_to_path(path, False, 0, 0)
            self.queue_icons()
        else:
            self.tree.set_model(model)
            if data.visible:
                self.select_path(chosen, variant)
        self.updating = False
        self.display(chosen if data.visible else -1, variant)

    def select_path(self, i, variant):
        if variant:
            self.tree.expand_row(Gtk.TreePath.new_from_indices([i]), False)
            self.tree.set_cursor((i, variant))
        else:
            self.tree.set_cursor(i)

    def expand(self, tree, parent, path):
        model = tree.get_model()
        if model.iter_n_children(parent) == 1:
            placeholder = model.iter_children(parent)
            for r in self.index.visible[path.get_indices()[0]]:
                model.append(parent, (r.mission, r.game, str(r.rid), ""))
            model.remove(placeholder)

    def activated(self, tree, path, _column):
        if path.get_depth() == 1 and len(self.group) > 1:
            tree.expand_row(path, False)
        else:
            self.apply()

    def selected(self, *_):
        if self.updating:
            return
        if self.grid_button.get_active():
            paths = self.grid.get_selected_items()
            path = paths[0] if paths else None
        else:
            model, it = self.tree.get_selection().get_selected()
            path = model.get_path(it) if it else None
        indices = path.get_indices() if path else [-1]
        self.display(indices[0], indices[1] if len(indices) > 1 else 0)

    def display(self, i, variant):
        self.group_index = i
        self.group = self.index.visible[i] if i >= 0 else []
        self.updating = True
        self.source.remove_all()
        for r in self.group:
            self.source.append_text(r.source + (" · Current kit" if r.lib == self.host.k else ""))
        self.source.set_active(variant if self.group else -1)
        self.updating = False
        self.inspect()

    def source_changed(self, *_):
        if self.updating:
            return
        if not self.grid_button.get_active():
            self.updating = True
            self.select_path(self.group_index, self.source.get_active())
            self.updating = False
        self.inspect()

    def inspect(self):
        self.use.set_sensitive(False)
        self.current = r = self.group[self.source.get_active()] if self.group else None
        self.star.set_sensitive(bool(r))
        if self.mode == "TEX":
            self.preview.clear()
        else:
            if r:
                self.preview.set_model(r.lib, r.rid)
            else:
                self.preview.set_model()
        if not r:
            self.desc.set_text("No matching sources.")
            return
        self.star.set_label("★" if r.ref in self.index.saved("Favourites") else "☆")
        try:
            info = check(self.index.kind, r, self.host.k)
            if self.mode == "TEX":
                w, h, rgba = r.lib.texture(r.rid)
                pix = GdkPixbuf.Pixbuf.new_from_bytes(GLib.Bytes.new(rgba), GdkPixbuf.Colorspace.RGB,
                                                     True, 8, w, h, w * 4)
                scale = min(240 / w, 170 / h)
                self.preview.set_from_pixbuf(pix.scale_simple(max(1, int(w*scale)), max(1, int(h*scale)),
                                                            GdkPixbuf.InterpType.NEAREST))
            self.desc.set_text((r.ref + "\n" if self.mode == "actor" else "") + info)
            self.use.set_sensitive(True)
        except Exception as exc:
            self.desc.set_text(f"{r.ref}\n{exc}")

    def remember(self, r, name):
        try:
            self.index.remember(r, name)
        except OSError as exc:
            self.desc.set_text(f"Cannot save the browser list · {exc}")
        if name == self.scope.get_active_text():
            self.refresh()

    def favourite(self):
        if self.current:
            self.remember(self.current, "Favourites")
            self.inspect()

    def apply(self):
        r, h = self.current, self.host
        if not r or not self.use.get_sensitive() or h.child or self.index.target != h.k:
            return
        try:
            if self.mode == "actor":
                h.actor, h.actor_ref = controller(h.k, r)
                h.set_tool("Actor")
            elif self.mode == "Replace":
                if h.locked["Scenery"] or self.target not in h.p["props"] or self.target != h.selected:
                    raise ValueError("Select the original prop and unlock Scenery first.")
                if h.p["props"][self.target].get("paint"):
                    raise ValueError("Restore original mapping on this object before replacing its model")
                if not h.change(lambda p: p["props"][self.target].update(asset=r.key)):
                    return
                self.hide()
            elif self.mode == "TEX":
                if not h.change(lambda p: p["textures"].update({self.target: r.key})):
                    return
                self.hide()
            else:
                h.asset = r.key
                h.set_tool("Scenery")
            self.remember(r, "Recent")
            h.notice("Selected " + r.ref)
        except Exception as exc:
            self.desc.set_text(str(exc))
