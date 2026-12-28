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
        self.mouse=None
        self.area=Gtk.DrawingArea()
        self.area.set_can_focus(True)
        self.area.add_events(Gdk.EventMask.BUTTON_PRESS_MASK|Gdk.EventMask.BUTTON_RELEASE_MASK|
                             Gdk.EventMask.POINTER_MOTION_MASK|Gdk.EventMask.SCROLL_MASK|Gdk.EventMask.LEAVE_NOTIFY_MASK)
        for event in ("key-press-event","key-release-event"):self.area.connect(event,self.key)
        for event in ("button-press-event","button-release-event","motion-notify-event","scroll-event"):
            self.area.connect(event,self.pointer)
        self.area.connect("focus-out-event",self.unfocus)
        self.area.connect("leave-notify-event", self.reset_pointer)
        self.area.connect("size-allocate", self.reset_pointer)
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
        from play_capture import EmbeddedMouse
        from wayland_pointer import gtk_handles
        self.area.grab_focus()
        self.mouse = EmbeddedMouse(self, lambda: gtk_handles(self.area), self.show_mouse)
        if self.area.has_focus():
            self.mouse.start()
        else:
            self.mouse.release()

    def show_mouse(self, locked, text):
        from play_hints import PLAY_HINTS
        self.view.caption.set_text(PLAY_HINTS)
        self.view.caption.set_tooltip_text(text)
        self.view.host.notice(text)
        if locked and not self.area.has_grab():
            self.area.grab_add()
            self.area.get_window().set_cursor(Gdk.Cursor.new_for_display(
                self.area.get_display(), Gdk.CursorType.BLANK_CURSOR))
        elif not locked and self.area.has_grab():
            self.area.grab_remove()
            self.area.get_window().set_cursor(None)

    def key(self,area,event):
        press=event.type==Gdk.EventType.KEY_PRESS
        if (self.mouse and event.keyval == Gdk.KEY_F8 and
                not event.state & Gtk.accelerator_get_default_mod_mask()):
            if press:
                self.mouse.release()
            return True
        if (press and event.keyval == Gdk.KEY_F5 and
                event.state & Gtk.accelerator_get_default_mod_mask() == Gdk.ModifierType.SHIFT_MASK):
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

    def reset_pointer(self, *_):
        self.last_pointer = None
        return False

    def unfocus(self,*_):
        self.reset_pointer()
        if self.mouse:
            self.mouse.release()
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
        inside = x <= event.x < x+w*scale and y <= event.y < y+h*scale
        if self.mouse.released:
            if inside and event.type == Gdk.EventType.BUTTON_PRESS and event.button == 1:
                self.area.grab_focus()
                self.mouse.start()
            return True
        if not self.mouse.captured:
            if inside:
                self.move_pointer(self.window, (round(event.x), round(event.y)), (px, py))
            else:
                self.reset_pointer()
        if event.type in (Gdk.EventType.BUTTON_PRESS, Gdk.EventType.BUTTON_RELEASE):
            self.area.grab_focus()
            self.mouse.button(event.button, event.type == Gdk.EventType.BUTTON_PRESS)
        elif event.type == Gdk.EventType.SCROLL:
            button = {Gdk.ScrollDirection.UP:4, Gdk.ScrollDirection.DOWN:5}.get(event.direction)
            if button:
                self.mouse.button(button, True)
                self.mouse.button(button, False)
        return True

    def close(self):
        if self.mouse:
            self.mouse.release()
            self.mouse = None
        if self.timer:GLib.source_remove(self.timer)
        self.area.destroy()
        if self.display:self.display.close()
        self.stop_server()
        self.temp.cleanup()
