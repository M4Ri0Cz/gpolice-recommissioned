"""GTK editor chrome, retained viewports and non-modal browser windows."""
import json
import os
import tempfile

import cairo
from gi.repository import Gtk, Gdk, Pango

from gtk_views import Elevation, Perspective, Plan
from libraries import xdg
from authoring import VIEWS, TOOLS, LAYERS
from widgets import box, button, combo, label, listview, pack, pad, scrolled, strip, script_dialog
import display_style as ui

PANELS = ("Scene", "Layers", "Properties")


def settings_path():
    return xdg("XDG_CONFIG_HOME", ".config") / "gped/workspace.json"


def load_layout():
    try:
        data=json.loads(settings_path().read_text())
    except (ValueError,OSError):
        return {}
    return data if isinstance(data,dict) else {}


def tool_image(name):
    area = Gtk.DrawingArea()
    area.get_style_context().add_class("tool-glyph")
    ui.request(area, 27, 23)

    def draw(widget, cr):
        width, height = widget.get_allocated_width(), widget.get_allocated_height()
        from tool_icons import draw_tool
        c = widget.get_style_context().get_color(widget.get_state_flags())
        draw_tool(cr, name, width, height, (c.red,c.green,c.blue,c.alpha))
        return False

    area.connect("draw", draw)
    return area


class Workspace:
    def __init__(self,host,outer):
        self.host=host
        prefs=load_layout()
        self.mode=prefs.get("layout") if prefs.get("layout") in ("Single","Pair","Four") else "Four"
        active=prefs.get("active")
        self.active=active if isinstance(active,str) and active in VIEWS else "plan"
        self.previous="Pair" if (self.mode=="Pair" or
                                 (self.mode=="Single" and prefs.get("previous")=="Pair")) else "Four"
        self.panels={};self.frames={};self.layout_buttons={};self.actions={}
        self.controls={};self.openers={}
        self.pinned=prefs.get("pin_properties") is True
        self.panel_sizes=prefs.get("sizes",{})
        if not isinstance(self.panel_sizes,dict):self.panel_sizes={}
        self.initialised=False
        self.axis_modes={}
        self.axis_view=None
        self.menus(outer)
        self.commands(outer)
        self.body=pack(outer,box(False,3),True)
        self.rail(self.body)
        surface=pack(self.body,box(True,1),True)
        self.viewport_grid(surface,prefs.get("dividers"))
        self.navigation(surface)
        self.dock=Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        self.dock.set_no_show_all(True);pack(self.body,self.dock)
        self.asset_tabs = pack(self.body, Gtk.Notebook())
        self.asset_tabs.set_no_show_all(True)
        self.asset_tabs.set_scrollable(True)
        ui.request(self.asset_tabs, 438, -1)
        self.make_panels()
        host.status=pack(outer,pad(label("","status"),4))
        host.status.set_ellipsize(Pango.EllipsizeMode.END)
        host.status.set_line_wrap(False)
        self.initialised=True
        self.apply_layout()
        host.connect("set-focus",self.focus_changed)
        host.connect("size-allocate",self.resize)
        host.root_stack.connect("notify::visible-child-name",self.play_page)

    def menus(self,outer):
        h=self.host
        row=box(False,2);row.set_name("workspace-menu")
        menus=Gtk.MenuBar();pack(row,menus,True)
        # The desktop titlebar contains the menus and window controls.
        title=Gtk.HeaderBar();title.set_show_close_button(True)
        title.set_name("workspace-title");h.set_titlebar(title)
        specs=[
            ("_File",[("New",h.new),("Open…",h.open),("Custom maps…",h.custom_library),("Recover…",h.recover),("Save",h.save),("Save as…",lambda:h.save(True)),("Restore retail mission…",h.restore_retail),("Close",h.close)]),
            ("_Edit",[("Undo",lambda:h.undo(False)),("Redo",lambda:h.undo(True)),("Duplicate",h.duplicate),("Delete",h.delete)]),
            ("_View",[(v,lambda k=k:self.show_view(k)) for k,v in VIEWS.items()]+[(m+" view"+("s" if m!="Single" else ""),lambda m=m:self.layout(m)) for m in ("Single","Pair","Four")]+[("Maximise or restore pane",self.maximise),("Fit active view",self.fit),("Frame selection",h.focus),("Grid",lambda:self.grid.set_active(not self.grid.get_active())),("Labels",lambda:self.labels.set_active(not self.labels.get_active())),("Flight fog range",lambda:h.flight_fog.set_active(not h.flight_fog.get_active()))]),
            ("_Map",[("Domes and gates…",h.domes),("Orbital sectors…",h.orbital_sectors),("Transfer material…",h.material),("Import placement group…",h.import_group)]),
            ("_Mission",[("Mission settings…",h.settings),("Mission script…",lambda:script_dialog(h)),("Check",h.check),("Play / stop test",h.play),("Mission debugger…",h.debugger)]),
            ("_Tools",[(n,lambda n=n:self.choose_tool(n)) for n in TOOLS]),
            ("_Window",[(n,lambda n=n:self.panel(n)) for n in PANELS]+[("Scenery browser",h.choose_asset),("Actor browser",h.choose_actor),("Hide or restore panels",self.toggle_panels)]),
            ("_Help",[("Viewport controls",self.help)])]
        for title_text,items in specs:
            parent=Gtk.MenuItem.new_with_mnemonic(title_text);menu=Gtk.Menu();parent.set_submenu(menu);menus.append(parent)
            for name,fn in items:
                item=Gtk.MenuItem.new_with_label(name);item.connect("activate",lambda _,call=fn:call())
                menu.append(item);self.actions[name]=item
        settings=Gtk.MenuButton(label="Settings");menu=Gtk.Menu()
        for name,fn in (("Graphics…",h.graphics_settings),("Editor display…",h.editor_display),("Game libraries…",h.libraries)):
            item=Gtk.MenuItem(label=name);item.connect("activate",lambda _,call=fn:call());menu.append(item)
        renderer=Gtk.MenuItem(label="3D renderer")
        choices=Gtk.Menu()
        def refresh_renderer(sub):
            for item in sub.get_children():
                sub.remove(item)
            live=h.perspective.live
            available = not h.child and h.p["version"] >= 2
            for title, sensitive, action in (
                ("Editor", not h.child, lambda: live.choose(False)),
                ("Native · Custom Player", available, lambda: live.choose(True)),
                ("Retry native", available and live.enabled, live.retry),
                (live.review_action(), live.can_review(), live.toggle_review),
            ):
                item=Gtk.MenuItem(label=title)
                item.set_sensitive(sensitive)
                item.connect("activate",lambda _, call=action:call())
                sub.append(item)
            status=Gtk.MenuItem(label=live.status)
            status.set_tooltip_text(live.info)
            sub.append(status)
            status.connect("activate",lambda *_:h.notice(live.info or live.status))
            for item in sub.get_children():item.show()
        self.renderer_menu = choices
        choices.connect("show",refresh_renderer)
        renderer.set_submenu(choices)
        menu.append(renderer)
        debug=Gtk.MenuItem(label="Debug")
        sub=Gtk.Menu()
        debug.set_submenu(sub)
        players=Gtk.MenuItem(label="Test player")
        self.player_menu=Gtk.Menu()
        self.player_menu.connect("show",h.player_choices)
        players.set_submenu(self.player_menu)
        sub.append(players)
        menu.append(debug)
        menu.show_all();settings.set_popup(menu);title.pack_end(settings)
        # Allow keyboard access to every menu even when magnification exceeds the work area.
        self.settings_menu=settings
        self.menu_strip=strip(row)
        self.menu_strip.set_propagate_natural_width(True)
        title.pack_start(self.menu_strip)
        h.map_title = label("", "maptitle")
        h.map_title.set_line_wrap(False)
        h.map_title.set_ellipsize(Pango.EllipsizeMode.MIDDLE)
        h.map_title.set_max_width_chars(32)
        h.map_title.set_xalign(.5)
        title.set_custom_title(h.map_title)
        title.connect_after("size-allocate", self.size_header)
        title.show_all()

    def size_header(self, header, allocation):
        # GtkHeaderBar normally shifts the title when one side is wider. Give the
        # scrollable menus the spare space after centring the ellipsised title.
        label = self.host.map_title
        title = label.get_allocation()
        menu = self.menu_strip.get_allocation()
        settings = self.settings_menu.get_allocation()
        centre = allocation.x + allocation.width // 2
        gap = header.props.spacing
        menu_min, menu_natural = self.menu_strip.get_preferred_width()
        rtl = header.get_direction() == Gtk.TextDirection.RTL
        if rtl:
            left, right = settings.x + settings.width, menu.x + menu.width - menu_min
        else:
            left, right = menu.x + menu_min, settings.x
        room = 2 * (min(centre - left, right - centre) - gap)
        title.width = max(1, min(label.get_preferred_width().natural_width, room))
        title.x = centre - title.width // 2
        if rtl:
            edge = menu.x + menu.width
            menu.width = max(1, min(menu_natural, edge - (title.x + title.width) - gap))
            menu.x = edge - menu.width
        else:
            menu.width = max(1, min(menu_natural, title.x - menu.x - gap))
        self.menu_strip.size_allocate(menu)
        label.size_allocate(title)

    def commands(self,outer):
        h=self.host
        bar=pad(box(False,4),4);bar.set_name("command")
        wrap=box(False,2);pack(outer,wrap)
        pack(wrap,strip(bar),True)
        for name,fn,tip in (("New",h.new,"Ctrl+N"),("Open",h.open,"Ctrl+O"),("Save",h.save,"Ctrl+S"),
                            ("Undo",lambda:h.undo(False),"Ctrl+Z"),("Redo",lambda:h.undo(True),"Ctrl+Shift+Z")):
            b=pack(bar,button(name,fn,tip))
            if name=="Undo":h.undo_btn=b
            if name=="Redo":h.redo_btn=b
        h.recover_button=self.actions["Recover…"]
        for n in PANELS:pack(bar,button(n,lambda n=n:self.panel(n),"Open "+n))
        pack(bar,button("Mission script",lambda:script_dialog(h)))
        pack(wrap,button("Check",h.check,"Validate this map and its linked resources"))
        h.play_btn=pack(wrap,button("▶  Play map",h.play,"Build and play the current edits  ·  F5","primary"))

    def rail(self,body):
        h=self.host
        inner=pad(box(True,7),4);rail=scrolled(inner)
        rail.set_policy(Gtk.PolicyType.NEVER,Gtk.PolicyType.AUTOMATIC)
        rail.set_name("tool-rail");pack(body,rail)
        grid=pack(inner,Gtk.Grid(column_spacing=2,row_spacing=2));h.tools={}
        for i,n in enumerate(TOOLS):
            b=Gtk.ToggleButton();v=box(True,1);b.add(v)
            im=tool_image(n);pack(v,im);pack(v,Gtk.Label(label=n))
            b.get_style_context().add_class("rail-tool")
            b.set_tooltip_text(n);b.get_accessible().set_name(n)
            b.connect("clicked",lambda _,n=n:self.choose_tool(n) if not getattr(h,"switching_tool",False) else None)
            grid.attach(b,i%2,i//2,1,1);h.tools[n]=b
        pack(inner,Gtk.Separator());pack(inner,label("Views","subheading"))
        for name in ("Single","Pair","Four"):
            btn=button(name,lambda n=name:self.layout(n),{"Single":"One active view","Pair":"Two views","Four":"3D, Plan, Side and Front"}[name])
            self.layout_buttons[name]=pack(inner,btn)
        pack(inner,button("Fit",self.fit,"Fit active view  ·  Home"))
        pack(inner,button("Frame",h.focus,"Frame selection in all views"))

    def viewport_grid(self,surface,dividers):
        h=self.host
        h.map=Plan(h);h.perspective=Perspective(h)
        h.pane3d=Gtk.Overlay();h.pane3d.add(h.perspective);h.overlay=Gtk.DrawingArea()
        h.pane3d.add_overlay(h.overlay)
        h.overlay.add_events(Gdk.EventMask.BUTTON_PRESS_MASK|Gdk.EventMask.BUTTON_RELEASE_MASK|Gdk.EventMask.POINTER_MOTION_MASK|Gdk.EventMask.SCROLL_MASK)
        for event,fn in (("button-press-event",h.perspective.press),("button-release-event",h.perspective.release),
                         ("motion-notify-event",h.perspective.motion),("scroll-event",h.perspective.scroll)):
            h.overlay.connect(event,fn)
        h.overlay.connect("draw",h.draw_overlay)
        h.elevations={"front":Elevation(h,"x"),"side":Elevation(h,"z")}
        self.views={"3d":h.perspective,"plan":h.map,**h.elevations}
        self.split=Gtk.Paned.new(Gtk.Orientation.VERTICAL)
        self.rows=[Gtk.Paned.new(Gtk.Orientation.HORIZONTAL) for _ in range(2)]
        self.split.pack1(self.rows[0],True,True);self.split.pack2(self.rows[1],True,True)
        pack(surface,self.split,True)
        for i,(key,name) in enumerate(VIEWS.items()):
            f=box(True,0);f.get_style_context().add_class("view-pane")
            head=box(False,3);head.get_style_context().add_class("view-head");pack(f,strip(head))
            activate=button(name,lambda k=key:self.activate(k,True),"Activate "+name)
            activate.get_style_context().add_class("pane-title");pack(head,activate)
            if key in h.elevations:
                chooser=combo(["All depths","± 8,192","± 32,768","± 131,072"])
                chooser.set_tooltip_text("Visible depth around the selection, in world units")
                chooser.connect("changed",lambda w,v=h.elevations[key]:self.slice(v,w.get_active()))
                pack(head,chooser);self.controls[key]=chooser
            pack(head,box(),True)
            pack(head,button("□",lambda k=key:self.maximise(k),"Maximise or restore this view"))
            pack(f,h.pane3d if key=="3d" else self.views[key],True)
            f.show_all();f.set_no_show_all(True);self.frames[key]=f
            row=self.rows[i//2]
            (row.pack1 if i%2==0 else row.pack2)(f,True,True)
        # Store proportions so the layout also fits a different window size.
        self.split_panes={"rows":self.split, "top":self.rows[0], "bottom":self.rows[1]}
        self.fractions={}
        for name,pane in self.split_panes.items():
            ratio=dividers.get(name) if isinstance(dividers,dict) else None
            self.fractions[pane]=ratio if type(ratio) in (int,float) and .05<=ratio<=.95 else .5
        for pane in self.fractions:
            pane.connect("button-release-event", self.remember_split)
            pane.connect("accept-position", self.remember_split)
        self.split.connect("size-allocate",self.grid_allocated)
        self.grid_size=None
        for r in self.rows:r.show_all();r.set_no_show_all(True)

    def remember_split(self,pane,*_):
        span=pane.get_allocated_height() if pane is self.split else pane.get_allocated_width()
        if span>1 and all(child.get_visible() for child in pane.get_children()):
            self.fractions[pane]=max(.05,min(.95,pane.get_position()/span))
        return False

    def balance(self):
        width,height=self.split.get_allocated_width(),self.split.get_allocated_height()
        for pane,fraction in self.fractions.items():
            span=height if pane is self.split else width
            if span>1 and all(child.get_visible() for child in pane.get_children()):
                pane.set_position(round(span*fraction))

    def grid_allocated(self,widget,allocation):
        size=allocation.width,allocation.height
        if size!=self.grid_size:
            self.grid_size=size
            self.balance()

    def slice(self,view,index):
        view.slice_width=(0,8192,32768,131072)[index];view.queue_draw()

    def navigation(self,surface):
        h=self.host;nav=pad(box(False,5),3);pack(surface,strip(nav))
        self.view_choice=combo(list(VIEWS.values()))
        self.view_choice.connect("changed",lambda w:self.show_view(tuple(VIEWS)[w.get_active()]) if self.initialised and not self.syncing else None)
        pack(nav,self.view_choice)
        pack(nav,label("Snap"));snap=pack(nav,combo(["Free","512","2048","8192","16384","131072"],2))
        snap.connect("changed",lambda w:setattr(h,"snap",0 if w.get_active()==0 else int(w.get_active_text())))
        h.axis=pack(nav,Gtk.ComboBoxText())
        self.grid=pack(nav,Gtk.CheckButton(label="Grid"));self.grid.set_active(True)
        self.grid.connect("toggled",lambda w:h.view_option("grid_on",w.get_active()))
        self.labels=pack(nav,Gtk.CheckButton(label="Labels"));self.labels.set_active(True)
        self.labels.connect("toggled",lambda w:h.view_option("labels_on",w.get_active()))
        h.coords=pack(nav,label("","coords"),True)
        self.district_label=pack(nav,label("","coords"))

    def make_panels(self):
        h=self.host
        scene=pad(box(True,6),8)
        h.region_choice=pack(scene,Gtk.ComboBoxText());h.region_choice.connect("changed",h.region_changed)
        h.search=pack(scene,Gtk.SearchEntry());h.search.set_placeholder_text("Find object or ID")
        h.search.connect("search-changed",lambda *_:h.refresh_list())
        h.list,h.list_store=listview();h.list.connect("row-activated",lambda *_:h.focus())
        h.list.set_headers_visible(True)
        h.list.get_column(0).set_title("Name");h.list.get_column(0).set_expand(True)
        id_renderer=Gtk.CellRendererText();id_renderer.set_property("ellipsize",Pango.EllipsizeMode.END)
        h.list.append_column(Gtk.TreeViewColumn("ID",id_renderer,text=0))
        h.list.get_selection().set_mode(Gtk.SelectionMode.MULTIPLE)
        h.list.get_selection().connect("changed",h.list_select);pack(scene,scrolled(h.list,-1,80),True)
        h.donors=pack(scene,Gtk.CheckButton(label="Show kit actors and points"))
        h.donors.connect("toggled",lambda w:h.toggle_donors(w.get_active()))
        self.groups=pack(scene,Gtk.ComboBoxText())
        self.group_button=pack(scene,button("Select placement group",h.recall_group))
        layers=pad(box(True,8),10);h.layer_eye={}
        for n in LAYERS:
            row=pack(layers,box(False,5));eye=pack(row,Gtk.CheckButton(label=n),True)
            eye.set_active(True);eye.connect("toggled",lambda w,n=n:h.layer_toggle(n,w.get_active(),False));h.layer_eye[n]=eye
            if n!="Links":
                lock=pack(row,Gtk.ToggleButton(label="Lock"));lock.set_tooltip_text("Lock "+n)
                lock.connect("toggled",lambda w,n=n:h.layer_toggle(n,w.get_active(),True))
        h.flight_fog=pack(layers,Gtk.CheckButton(label="Flight fog range"))
        h.flight_fog.set_active(h.graphics["Editor.FlightFog"]=="true")
        h.flight_fog.connect("toggled",lambda control:h.perspective.live.fog_changed(control.get_active()))
        h.flight_fog.connect("toggled",lambda *_:h.perspective.queue_render())
        h.ins=pad(box(True,7),10)
        self.props=box(True,3)
        self.pin=pack(self.props,button("Pin beside map",self.toggle_pin))
        pack(self.props,scrolled(h.ins),True)
        for n,child in (("Scene",scene),("Layers",scrolled(layers)),("Properties",self.props)):
            win=Gtk.Window(title=n+" — GPed",transient_for=h,destroy_with_parent=True)
            win.set_type_hint(Gdk.WindowTypeHint.UTILITY);win.set_skip_taskbar_hint(True)
            dims=self.panel_sizes.get(n)
            if isinstance(dims,list) and len(dims)==2 and all(type(v) is int and 160<=v<=4096 for v in dims):
                bounds=ui.area(h);win.set_default_size(min(dims[0],bounds.width),min(dims[1],bounds.height))
            else:ui.fit(win,320,435,h)
            win.add(child);win.connect("delete-event",lambda w,_e:self.hide_panel(w))
            win.connect("key-press-event",self.panel_key);self.panels[n]=win
        self.hidden_panels=[]
        self.for_play=[]

    def hide_panel(self,w):
        w.hide()
        opener=self.openers.pop(w,None)
        (opener if opener and opener.get_mapped() and opener.get_sensitive() else self.views[self.active]).grab_focus()
        return True

    def panel_key(self,window,event):
        if event.keyval==Gdk.KEY_Escape:return self.hide_panel(window)
        if event.keyval==Gdk.KEY_F6:self.toggle_panels();return True
        if event.keyval==Gdk.KEY_F5:
            if event.state & Gdk.ModifierType.SHIFT_MASK:self.host.stop()
            else:self.host.play()
            return True
        if event.state&Gdk.ModifierType.CONTROL_MASK:
            name=(Gdk.keyval_name(event.keyval) or "").lower()
            if name in ("s","n","o") or (name in ("z","y","d") and not isinstance(window.get_focus(),(Gtk.Entry,Gtk.TextView))):
                return self.host.key(window,event)
        return False

    def panel(self,name):
        if name=="Properties" and self.pinned and self.can_dock():
            self.move_properties(True);self.dock.show_all();self.dock.show();return
        win=self.panels[name]
        if not win.get_visible():self.openers[win]=self.host.get_focus()
        if name=="Properties":self.move_properties(False)
        win.show_all();win.present()
        if name=="Scene":self.host.search.grab_focus()

    def can_dock(self):
        return self.host.get_allocated_width()>=ui.size(980)

    def move_properties(self,docked):
        parent=self.props.get_parent()
        dest=self.dock if docked else self.panels["Properties"]
        if parent is dest:return
        parent.remove(self.props)
        if docked:
            self.dock.pack_start(self.props,True,True,0)
        else:
            dest.add(self.props)
        self.props.show_all()
        self.pin.set_label("Unpin properties" if docked else "Pin beside map")
        if docked:
            ui.request(self.dock,232,-1);self.panels["Properties"].hide()
        else:self.dock.hide()

    def toggle_pin(self):
        if self.props.get_parent() is self.dock:
            self.pinned=False;self.panel("Properties")
        elif self.can_dock():
            self.pinned=True;self.panel("Properties")
        else:self.host.notice("Widen the window to pin Properties beside the map.")

    def resize(self,*_):
        if self.dock.get_visible() and not self.can_dock():
            self.move_properties(False);self.panel("Properties")

    def toggle_panels(self):
        names=[n for n,w in self.panels.items() if w.get_visible()]
        if self.dock.get_visible():names.append("Properties")
        if names:
            self.hidden_panels=names
            for w in self.panels.values():w.hide()
            self.dock.hide();self.views[self.active].grab_focus()
        else:
            for n in self.hidden_panels or ["Scene"]:self.panel(n)

    def play_page(self,stack,_):
        testing=stack.get_visible_child_name()=="test"
        self.menu_strip.set_sensitive(not testing);self.settings_menu.set_sensitive(not testing)
        if testing:
            self.for_play=[n for n,w in self.panels.items() if w.get_visible()]
            for n in self.for_play:self.panels[n].hide()
        else:
            for n in self.for_play:self.panels[n].show()
            self.for_play=[]

    def choose_tool(self,name):
        h=self.host
        if name in ("Paint","Lamp") and not h.k.grid:
            h.notice("This tool needs a city map.");return
        h.set_tool(name)
        if name!="Select":
            if self.active in h.elevations:self.show_view("plan")
            self.panel("Properties")

    def update(self):
        h=self.host
        for name in ("Paint","Lamp","Domes and gates…"):
            self.actions[name].set_sensitive(bool(h.k.grid))
        self.actions["Orbital sectors…"].set_sensitive(not h.k.grid and h.k.game=="gp2")
        for name in ("Paint","Lamp"):h.tools[name].set_sensitive(bool(h.k.grid))
        self.actions["Restore retail mission…"].set_sensitive(h.campaign_slot is not None)
        self.actions["Undo"].set_sensitive(bool(h.history));self.actions["Redo"].set_sensitive(bool(h.future))
        self.district_label.set_text(h.region_choice.get_active_text() or "")
        prior=self.groups.get_active_text()
        names=sorted(h.p.get("placement_groups",{}));self.groups.remove_all()
        for n in names:self.groups.append_text(n)
        self.groups.set_active(names.index(prior) if prior in names else (0 if names else -1))
        self.group_button.set_sensitive(bool(names))
        self.selection_changed()

    def selection_changed(self):
        h=self.host
        keys=h.selection
        unlocked=bool(keys) and all(not h.locked[h.layer(h.scene[k])] for k in keys)
        self.actions["Duplicate"].set_sensitive(unlocked and all(h.scene[k].get("kind") not in ("gate","player","compound") for k in keys))
        self.actions["Delete"].set_sensitive(unlocked and all(k not in h.k.entities and h.scene[k].get("kind") not in ("gate","compound") for k in keys))
        self.redraw()

    def redraw(self):
        self.host.map.queue_draw();self.host.perspective.queue_render()
        for view in self.host.elevations.values():view.queue_draw()

    def layout(self,mode):
        if mode!="Single":self.previous=mode
        self.mode=mode;self.apply_layout();self.views[self.active].grab_focus()

    def maximise(self,key=None):
        if key:self.active=key
        if self.mode=="Single":self.layout(self.previous)
        else:self.previous=self.mode;self.layout("Single")

    def visible_keys(self):
        if self.mode=="Four":return tuple(VIEWS)
        if self.mode=="Single":return (self.active,)
        return ("3d","plan") if self.active in ("3d","plan") else ("side","front")

    def show_view(self,key):
        if key not in self.visible_keys():
            self.active=key;self.apply_layout()
        self.activate(key,True)

    def activate(self,key,focus=False):
        if self.active!=key:self.host.coords.set_text("")
        self.active=key
        self.update_active()
        if focus:self.views[key].grab_focus()

    def focus_changed(self,window,widget):
        for key,view in self.views.items():
            if widget is view and key!=self.active:
                self.activate(key);break

    def apply_layout(self):
        self.syncing=True
        visible=self.visible_keys()
        for key,frame in self.frames.items():frame.set_visible(key in visible)
        for row,keys in zip(self.rows,[("3d","plan"),("side","front")]):
            row.set_visible(any(key in visible for key in keys))
        for name,b in self.layout_buttons.items():
            ctx=b.get_style_context();(ctx.add_class if self.mode==name else ctx.remove_class)("chosen")
        self.balance()
        self.update_active()
        self.syncing=False

    def update_active(self):
        self.syncing=True
        for key,frame in self.frames.items():
            ctx=frame.get_style_context();(ctx.add_class if key==self.active else ctx.remove_class)("active-pane")
        self.view_choice.set_active(tuple(VIEWS).index(self.active))
        h=self.host
        if self.axis_view!=self.active:
            if self.axis_view:self.axis_modes[self.axis_view]=h.axis.get_active()
            h.axis.remove_all()
            options={"front":["Move XY","Move X","Move Y"],"side":["Move ZY","Move Z","Move Y"]}
            for s in options.get(self.active,["Move XZ","Move X","Move Z"]):h.axis.append_text(s)
            h.axis.set_active(self.axis_modes.get(self.active,0));self.axis_view=self.active
        self.syncing=False

    def fit(self):
        if self.active=="3d":self.host.perspective.frame(self.host.selected)
        else:self.views[self.active].fit()

    def save(self):
        sizes=dict(self.panel_sizes)
        for name,w in self.panels.items():
            if w.get_realized():sizes[name]=list(w.get_size())
        value=dict(layout=self.mode,active=self.active,previous=self.previous,
                   dividers={name:self.fractions[pane] for name,pane in self.split_panes.items()},
                   pin_properties=self.pinned,sizes=sizes)
        path=settings_path();path.parent.mkdir(parents=True,exist_ok=True)
        with tempfile.NamedTemporaryFile("w",dir=path.parent,delete=False) as f:
            try:
                json.dump(value,f);f.flush();os.fsync(f.fileno());os.replace(f.name,path)
            finally:
                if os.path.exists(f.name):os.unlink(f.name)

    def help(self):
        h=self.host
        dialog=Gtk.MessageDialog(transient_for=h,modal=True,buttons=Gtk.ButtonsType.CLOSE,text="GPed viewport controls")
        dialog.format_secondary_text("Click a pane to activate it. Use □ to maximise or restore. Home fits the active view. Frame centres the selection in every view.\n\nPlan and elevations: wheel to zoom, middle or right drag to pan, Shift-click to extend selection. Drag a marker to move it. Front edits X/Y and Side edits Z/Y.\n\n3D: drag to look, WASD to fly, Q/E for altitude. Ctrl-drag moves a selection, Alt-drag changes height.\n\nF6 hides or restores panels. F5 starts a private playtest. F8 releases the mouse. Shift+F5 returns to editing.")
        dialog.run();dialog.destroy()
