"""GTK controls for the editor and its modal authoring tools."""
import gi
gi.require_version("Gtk","3.0")
from gi.repository import Gtk,Gdk,GLib
from gtk_views import ModelPreview
from model_view import HELP
from mission import command_menu,parse,operand_labels,statement
from operands import special_entities
import opcodes
import display_style as ui
from project import entities

def label(s="",style=None):
    w=Gtk.Label(label=s,xalign=0);w.set_line_wrap(True)
    if style:w.get_style_context().add_class(style)
    return w

def button(s,fn,tip="",style=None):
    w=Gtk.Button.new_with_label(s);w.connect("clicked",lambda _w:fn())
    if tip:w.set_tooltip_text(tip)
    if style:w.get_style_context().add_class(style)
    return w

def box(vertical=False,spacing=6):
    return Gtk.Box(orientation=Gtk.Orientation.VERTICAL if vertical else Gtk.Orientation.HORIZONTAL,spacing=spacing)

def pack(parent,child,expand=False):
    parent.pack_start(child,expand,expand,0);return child

def pad(w,n):
    for side in ("top","bottom","start","end"):getattr(w,"set_margin_"+side)(n)
    return w

def combo(values,active=0):
    c=Gtk.ComboBoxText()
    for s in values:c.append_text(str(s))
    c.set_active(active);return c

def scrolled(w,wmin=-1,hmin=-1):
    s=Gtk.ScrolledWindow();s.set_policy(Gtk.PolicyType.AUTOMATIC,Gtk.PolicyType.AUTOMATIC)
    ui.request(s,wmin,hmin);s.add(w);return s

def strip(w):
    s=Gtk.ScrolledWindow()
    s.set_policy(Gtk.PolicyType.AUTOMATIC,Gtk.PolicyType.NEVER)
    s.set_propagate_natural_height(True);s.add(w)
    return s

def dialog_body(d):
    content=d.get_content_area()
    body=box(True,0)
    pack(content,scrolled(body),True)
    return body

def dialog(title,parent,width=490,height=280):
    d=Gtk.Dialog(title=title,transient_for=parent,modal=True);ui.fit(d,width,height,parent)
    d.add_button("Cancel",Gtk.ResponseType.CANCEL)
    return d

def listview():
    store=Gtk.ListStore(str,str)
    v=Gtk.TreeView(model=store);v.set_headers_visible(False)
    renderer=Gtk.CellRendererText();renderer.set_property("ellipsize",3)
    col=Gtk.TreeViewColumn("",renderer,text=1);v.append_column(col)
    return v,store

def selected(v):
    m,it=v.get_selection().get_selected()
    return m[it][0] if it is not None else None

def view_model(host, ref):
    from media import resolve
    lib, rid = resolve(ref, "SHP")
    d = Gtk.Dialog(title=f"{lib.label(rid)}  ·  {ref}", transient_for=host, modal=True)
    ui.fit(d, 760, 580, host)
    body = pad(d.get_content_area(), 10)
    hint = label()
    hint.set_tooltip_text(HELP)
    view = pack(body, ModelPreview(host, hint.set_text), True)
    view.set_model(lib, rid)
    controls = pack(body, box())
    pack(controls, hint, True)
    pack(controls, button("Reset", view.reset_view))
    d.add_button("Close", Gtk.ResponseType.CLOSE)
    d.show_all()
    d.run()
    d.destroy()


class MaterialChooser:
    """The existing map slot picker. Other sources use the grouped browser."""

    def __init__(self, host):
        self.k = host.k
        self.d = dialog("Choose the map material to replace", host, 800, 540)
        self.use = self.d.add_button("Use selection", Gtk.ResponseType.OK)
        content = pad(dialog_body(self.d), 14)
        self.filter = pack(content, Gtk.SearchEntry())
        self.filter.set_placeholder_text("Filter by name or resource ID")
        mid = pack(content, box(), True)
        self.view, self.store = listview()
        pack(mid, scrolled(self.view, 270), True)
        right = pack(mid, box(True), True)
        self.preview = pack(right, Gtk.DrawingArea(), True)
        ui.request(self.preview, 230, 180)
        self.preview.connect("draw", self.draw)
        self.desc = pack(right, label())
        self.desc.set_selectable(True)
        self.catalog = [(str(i), f"{self.k.label(i)}  ·  {i}") for i in self.k.binding
                        if self.k.kind(i) == "TEX"]
        self.view.get_selection().connect("changed", self.inspect_selection)
        self.view.connect("row-activated", lambda *_: self.use.clicked() if self.use.get_sensitive() else None)
        self.filter.connect("search-changed", self.list)
        self.list()

    def list(self, *_):
        query = self.filter.get_text().strip().casefold()
        self.store.clear()
        for pair in self.catalog:
            if query in pair[1].casefold():
                self.store.append(pair)
        if len(self.store):
            self.view.set_cursor(0)
        else:
            self.inspect_selection()

    def inspect_selection(self, *_):
        from assets import placement_summary
        self.use.set_sensitive(False)
        self.preview.queue_draw()
        key = selected(self.view)
        if key is None:
            self.desc.set_text("No matching materials.")
            return
        try:
            self.desc.set_text(placement_summary(self.k, int(key), self.k, "TEX", True))
            self.use.set_sensitive(True)
        except (OSError, ValueError, KeyError, IndexError, OverflowError, RuntimeError, struct.error) as exc:
            self.desc.set_text(str(exc))

    def draw(self, widget, cr):
        from canvas import colour
        from gi.repository import GdkPixbuf
        colour(cr, "#15232a")
        cr.paint()
        key = selected(self.view)
        if key is None:
            return
        try:
            tw, th, rgba = self.k.texture(int(key))
            pix = GdkPixbuf.Pixbuf.new_from_bytes(GLib.Bytes.new(rgba), GdkPixbuf.Colorspace.RGB,
                                                  True, 8, tw, th, tw * 4)
            width, height = widget.get_allocated_width(), widget.get_allocated_height()
            scale = min((width - 16) / tw, (height - 16) / th)
            cr.translate((width - tw * scale) / 2, (height - th * scale) / 2)
            cr.scale(scale, scale)
            Gdk.cairo_set_source_pixbuf(cr, pix, 0, 0)
            cr.get_source().set_filter(3)
            cr.paint()
        except (OSError, ValueError, KeyError, IndexError, OverflowError, RuntimeError, struct.error):
            return

    def run(self):
        self.d.show_all()
        answer = self.d.run()
        key = selected(self.view) if answer == Gtk.ResponseType.OK and self.use.get_sensitive() else None
        self.d.destroy()
        return key

import struct

def script_dialog(host,line=0,reference=None):
    if host.p["logic"]=="original":
        from stock_events import dialog as original_events
        original_events(host,"uses:"+reference if reference else "");return
    d=dialog("Mission script",host,840,600);d.add_button("Apply script",Gtk.ResponseType.OK)
    body=pad(dialog_body(d),12);body.set_spacing(8)
    pack(body,label("Mission events","subheading"))
    hint="Use ActivateEvent in Startup to enable a named event. Its actions run when its condition becomes true."
    unified=host.p["version"]>=2
    if unified:hint+=" Objectives 1–16 are required, 17–32 optional. Event durations use seconds."
    if host.k.game=="gp1":hint+=" PC objective labels fit one 530-pixel report line, up to 59 characters. Longer labels end in ... and the project keeps the full text."
    pack(body,label(hint))
    edit=Gtk.TextView();edit.set_monospace(True);edit.set_left_margin(10);edit.set_top_margin(10)
    buf=edit.get_buffer();buf.set_text(host.p["script"]);pack(body,scrolled(edit),True)
    tools=pack(body,box())
    commands=command_menu(host.k.game)
    if unified:
        commands=[row for row in commands if row[0] not in ("Wrecked","QuickTimeRelative")]
        if host.regions:commands.append(("Transfer","  ","e"))
    ops=pack(tools,combo([name for name,_,_ in commands]))
    help_text=pack(body,label(""))
    refs=pack(body,box())
    kind=pack(refs,combo(["Object or group","Event","Message","Objective"]))
    names=pack(refs,Gtk.ComboBoxText())
    from script_tools import index
    def goto(number):
        if number<1:return
        begin=buf.get_iter_at_line(number-1);end=begin.copy();end.forward_to_line_end()
        buf.select_range(begin,end);edit.scroll_to_iter(begin,.15,False,0,0);edit.grab_focus()
    def update_refs(*_):
        special=set(special_entities(host.k))
        if unified:special.intersection_update(("@first","@second","@var1","@var2"))
        categories=[set(entities(host.p))|special,set(),set(),set()]
        by_head={"group":0,"team":0,"when":1,"message":2,"objective":3}
        source=buf.get_text(*buf.get_bounds(),True)
        for line in source.splitlines():
            try:words=statement(line)
            except ValueError:continue
            if len(words)>1 and words[0] in by_head:
                categories[by_head[words[0]]].add(words[1])
        previous=names.get_active_text()
        options=sorted(categories[kind.get_active()])
        names.remove_all()
        for value in options:names.append_text(value)
        if options:names.set_active(options.index(previous) if previous in options else 0)
    def insert_ref():
        value=names.get_active_text()
        if value:
            buf.insert_at_cursor(value);edit.grab_focus()
    pack(refs,button("Insert reference",insert_ref))
    nav=pack(body,box())
    locations=pack(nav,Gtk.ComboBoxText(),True)
    def usages():
        decl,uses,_=index(buf.get_text(*buf.get_bounds(),True))
        key=("etmo"[kind.get_active()],names.get_active_text())
        locations.remove_all()
        lines=buf.get_text(*buf.get_bounds(),True).splitlines()
        found=sorted(set(uses.get(key,[]))|({decl[key]} if key in decl else set()))
        for n in found:locations.append(str(n),f"{n}   {lines[n-1].strip()[:68]}")
        if found:locations.set_active(0);goto(found[0])
        else:help_text.set_text(f"No script references to {key[1] or 'this selection'}.")
    pack(nav,button("Find uses",usages))
    pack(nav,button("Go to line",lambda:goto(int(locations.get_active_id() or 0))))
    jump_target=None
    def show_scene():
        nonlocal jump_target
        key=names.get_active_text()
        if kind.get_active()==0 and key in entities(host.p):
            jump_target=key;d.response(2)
        else:help_text.set_text("Select a placed object to frame it in the map.")
    pack(refs,button("Apply and show in scene",show_scene))
    kind.connect("changed",update_refs)
    names.connect("notify::popup-shown",lambda w,_:update_refs() if w.get_property("popup-shown") else None)
    def syntax(*_):
        name,prefix,spec=commands[ops.get_active()]
        if name=="Transfer":
            help_text.set_text("Transfer Rhino yard   ·   Put a city vehicle and a waypoint ID under a when event.")
            kind.set_active(0)
            return
        condition=bool(prefix.strip()) or name=="Startup"
        code=opcodes.names(host.k.game,condition).index(name)
        from shared_action_operands import flight_hint
        operands="  ·  ".join([prefix.lstrip()+name,*operand_labels(condition,code,spec)])
        help_text.set_line_wrap(True)
        info=flight_hint(host.k.game,name)
        if unified and name in ("Seen","NotSeen"):
            info="Tests a clear path between deployed actors in one region. Camera direction does not matter."
        elif unified and name=="TimeActivated":
            operands=prefix.lstrip()+name+"  ·  flag  ·  seconds"
            info="The flag must stay set for this many whole seconds."
        help_text.set_text("\n".join(filter(None,(operands,info))))
        choices={"e":0,"E":0,"t":1,"T":1,"m":2,"o":3}
        for field in spec:
            if field in choices:
                kind.set_active(choices[field]);break
    def insert():
        name,prefix,spec=commands[ops.get_active()]
        buf.insert_at_cursor(prefix+name+(" " if spec else ""))
        edit.grab_focus()
    ops.connect("changed",syntax);syntax();update_refs()
    pack(tools,button("Insert command",insert))
    d.show_all()
    if reference:
        kind.set_active(0);update_refs()
        model=names.get_model()
        for i,row in enumerate(model):
            if row[0]==reference:names.set_active(i);usages();break
    if line:GLib.idle_add(lambda:goto(line))
    while True:
        response=d.run()
        if response not in (Gtk.ResponseType.OK,2):break
        text=buf.get_text(*buf.get_bounds(),True)
        try:parse(text,entities(host.p),len(host.regions),host.k.game,special_entities(host.k),unified=unified)
        except ValueError as e:
            import re
            help_text.set_text(str(e));match=re.match(r"Script line (\d+)",str(e))
            if match:goto(int(match[1]))
            continue
        host.change(lambda p:p.update(script=text,logic="custom"))
        if response==2:host.frame_reference(jump_target)
        break
    d.destroy()
