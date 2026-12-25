"""Present one private SDL/X11 playtest inside the editor's Wayland surface."""
import tempfile

import cairo
from gi.repository import Gdk, GLib, Gtk
from Xlib import X, error
from Xlib.ext import xtest


from private_display import PrivateDisplay


class WaylandPlay(PrivateDisplay):
    def __init__(self, view):
        self.view=view
        self.temp=tempfile.TemporaryDirectory(prefix="gped-display-")
        self.server=self.display=self.timer=None
        self.frame=self.window=None
        self.held=set()
        self.area=Gtk.DrawingArea()
        self.area.set_can_focus(True)
        self.area.add_events(Gdk.EventMask.BUTTON_PRESS_MASK|Gdk.EventMask.BUTTON_RELEASE_MASK|
                             Gdk.EventMask.POINTER_MOTION_MASK|Gdk.EventMask.SCROLL_MASK)
        for event in ("key-press-event","key-release-event"):self.area.connect(event,self.key)
        for event in ("button-press-event","button-release-event","motion-notify-event","scroll-event"):
            self.area.connect(event,self.pointer)
        self.area.connect("focus-out-event",self.unfocus)
        self.area.connect("draw",self.draw)
        try:self.start()
        except Exception:
            self.close()
            raise

    def start(self):
        for attempt in range(3):
            try:
                self.connect_display()
                break
            except (error.DisplayConnectionError,error.ConnectionClosedError):
                self.stop_server()
                if attempt==2:raise
        self.view.surface.add(self.area)
        self.area.show()
        # PlayView.find shows the play page once the game window exists, so
        # build progress stays visible in the editor as it does on X11.
        self.frame_size=(1024,768)
        self.timer=GLib.timeout_add(50,self.refresh)

    def refresh(self):
        if self.window is None:return True
        from Xlib import error
        try:
            geometry=self.window.get_geometry()
            w,h=geometry.width,geometry.height
            reply=self.window.get_image(0,0,w,h,X.ZPixmap,0xffffff)
            if reply is not None and len(reply.data)==4*w*h:
                self.frame=cairo.ImageSurface.create_for_data(bytearray(reply.data),cairo.FORMAT_RGB24,w,h,4*w)
                self.frame_size=(w,h);self.area.queue_draw()
        except error.XError:
            self.frame=None
        return True

    def transform(self):
        w,h=self.frame_size
        width,height=self.area.get_allocated_width(),self.area.get_allocated_height()
        scale=min(width/w,height/h)
        return (width-scale*w)/2,(height-scale*h)/2,max(.001,scale)

    def draw(self,area,cr):
        cr.set_source_rgb(0,0,0);cr.paint()
        if self.frame:
            x,y,scale=self.transform()
            cr.translate(x,y);cr.scale(scale,scale);cr.set_source_surface(self.frame);cr.paint()

    def attach(self,window):
        self.window=window
        window.configure(x=0,y=0,width=1024,height=768)
        window.set_input_focus(X.RevertToParent,X.CurrentTime);self.display.sync()
        self.view.caption.set_text(f'Native playtest   ·   {self.view.host.p["title"]}   ·   Ctrl+Esc to return')
        self.area.grab_focus()

    def key(self,area,event):
        press=event.type==Gdk.EventType.KEY_PRESS
        if press and event.keyval==Gdk.KEY_Escape and event.state&Gdk.ModifierType.CONTROL_MASK:
            self.view.host.stop();return True
        if self.window:
            # The private Xvfb uses evdev keycodes, as GDK reports them on
            # Wayland. Forwarding the physical key keeps WASD on its
            # position for any desktop layout and pairs each release with
            # its press. The keysym is a fallback for synthetic events.
            code=event.hardware_keycode or self.display.keysym_to_keycode(event.keyval)
            if 8<=code<=255:
                xtest.fake_input(self.display,X.KeyPress if press else X.KeyRelease,code)
                (self.held.add if press else self.held.discard)(code);self.display.flush()
        return True

    def unfocus(self,*_):
        if self.display:
            for code in self.held:xtest.fake_input(self.display,X.KeyRelease,code)
            self.display.flush()
        self.held.clear()
        return False

    def pointer(self,area,event):
        if not self.window:return False
        x,y,scale=self.transform()
        w,h=self.frame_size
        px=max(0,min(w-1,int((event.x-x)/scale)));py=max(0,min(h-1,int((event.y-y)/scale)))
        xtest.fake_input(self.display,X.MotionNotify,x=px,y=py)
        if event.type in (Gdk.EventType.BUTTON_PRESS,Gdk.EventType.BUTTON_RELEASE):
            self.area.grab_focus()
            xtest.fake_input(self.display,X.ButtonPress if event.type==Gdk.EventType.BUTTON_PRESS else X.ButtonRelease,event.button)
        elif event.type==Gdk.EventType.SCROLL:
            button={Gdk.ScrollDirection.UP:4,Gdk.ScrollDirection.DOWN:5}.get(event.direction)
            if button:
                xtest.fake_input(self.display,X.ButtonPress,button);xtest.fake_input(self.display,X.ButtonRelease,button)
        self.display.flush()
        return True

    def close(self):
        if self.timer:GLib.source_remove(self.timer)
        self.area.destroy()
        if self.display:self.display.close()
        self.stop_server()
        self.temp.cleanup()
