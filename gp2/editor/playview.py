"""Embed only the SDL window belonging to the editor's own native test process."""
import os
from gi.repository import Gtk,Gdk
from widgets import box,pack,pad,label,button

class PlayView(Gtk.Box):
    def __init__(self,host):
        super().__init__(orientation=Gtk.Orientation.VERTICAL,spacing=0)
        self.host=host;self.bridge=None;self.fallback=None;self.display=None;self.window=None;self.pending=None
        self.header=pack(self,pad(box(False,8),8))
        self.caption=pack(self.header,label("Native playtest","subheading"),True)
        pack(self.header,button("Restart",host.restart))
        pack(self.header,button("Stop and edit",host.stop))
        pack(self.header,button("Mission debugger",host.debugger))
        self.surface=pack(self,Gtk.EventBox(),True);self.surface.set_visible_window(True)
        self.surface.connect("size-allocate",lambda *_:self.resize())
        self.surface.connect("notify::scale-factor",lambda *_:self.resize())
        self.surface.connect("button-press-event",lambda *_:self.focus())
        self.surface.set_can_focus(True)
        self.surface.connect("focus-in-event",lambda *_:self.focus())
    def start(self, embedded=True):
        self.release();self.fallback=None
        if not embedded:
            self.fallback="Use Stop test in GPed to end the run."
            return
        if Gdk.Display.get_default().__class__.__name__.endswith("WaylandDisplay"):
            try:
                from wayland_play import WaylandPlay
                self.bridge=WaylandPlay(self)
            except (ImportError,OSError) as exc:
                # Without Xvfb or python-xlib the game still runs in its own
                # window. Play/Stop in the editor control it.
                missing=getattr(exc,"filename",None) or getattr(exc,"name",None) or exc
                self.fallback=f"The game opens in its own window. Integrated Wayland play needs Xvfb and python-xlib ({missing})."
                return
            self.display=self.bridge.display
            return
        if not os.environ.get("DISPLAY"):return
        try:
            from gi.repository import GdkX11
            from Xlib import display
            if isinstance(Gdk.Display.get_default(),GdkX11.X11Display):self.display=display.Display()
        except (ImportError,OSError):pass
    def find(self,pid):
        if self.display is None:return
        from Xlib import X,error
        if self.window is not None:
            if self.bridge:return
            while self.display.pending_events():
                if self.display.next_event().type==X.KeyPress:
                    self.host.stop()
                    break
            return
        if self.pending is not None:
            if self.surface.get_mapped() and self.surface.get_allocated_width()>32:
                self.attach(self.pending);self.pending=None
            return
        atom=self.display.intern_atom("_NET_WM_PID")
        # Under a window manager, the first level may be a decoration frame.
        todo=[(self.display.screen().root,0)]
        while todo:
            parent,depth=todo.pop()
            try:children=parent.query_tree().children
            except error.XError:continue
            for child in children:
                try:
                    prop=child.get_full_property(atom,X.AnyPropertyType)
                    if prop is not None and list(prop.value)==[pid] and child.get_attributes().map_state==X.IsViewable:
                        g=child.get_geometry()
                        if g.width>200 and g.height>150:
                            self.pending=child
                            self.host.root_stack.set_visible_child_name("test")
                            return
                    if depth<1:todo.append((child,depth+1))
                except error.XError:continue
    def attach(self,window):
        if self.bridge:
            self.bridge.attach(window);self.window=window;return
        from gi.repository import GdkX11
        xid=GdkX11.X11Window.get_xid(self.surface.get_window())
        parent=self.display.create_resource_object("window",xid)
        # Keep the game alive if the UI connection is closed before SDL exits.
        from Xlib import X,XK
        window.change_save_set(X.SetModeInsert)
        window.reparent(parent,0,0);window.map();self.window=window
        key=self.display.keysym_to_keycode(XK.string_to_keysym("Escape"))
        for locks in (0,X.LockMask,X.Mod2Mask,X.LockMask|X.Mod2Mask):
            window.grab_key(key,X.ControlMask|locks,False,X.GrabModeAsync,X.GrabModeAsync)
        self.caption.set_text(f'Native playtest   ·   {self.host.p["title"]}   ·   Ctrl+Esc to return')
        self.resize();self.display.sync()
        focused=self.display.get_input_focus().focus
        host_id=GdkX11.X11Window.get_xid(self.host.get_window())
        if self.host.is_active() or getattr(focused,"id",focused) in (window.id,host_id,0,1):
            self.focus()
    def resize(self):
        if self.window is None or self.bridge:return
        scale=self.surface.get_scale_factor()
        self.window.configure(x=0,y=0,width=max(1,self.surface.get_allocated_width()*scale),
                              height=max(1,self.surface.get_allocated_height()*scale))
        self.display.flush()
    def focus(self):
        if self.bridge:return False
        if self.window:
            from Xlib import X
            if self.window.get_attributes().map_state==X.IsViewable:
                self.window.set_input_focus(X.RevertToParent,X.CurrentTime);self.display.flush()
        return False
    def release(self):
        if self.bridge:
            self.bridge.close();self.bridge=None
        elif self.display:self.display.close()
        self.display=None
        self.window=None;self.pending=None
