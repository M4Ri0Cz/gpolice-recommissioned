"""GTK bindings for the same view engines as the Qt workspace."""

from gi.repository import Gdk, Gtk, GLib
from canvas import PlanView
from perspective import PerspectiveView
from model_view import ModelView
from elevation import ElevationView


def wheel(event):
    if event.direction == Gdk.ScrollDirection.SMOOTH:
        return event.delta_y
    return {Gdk.ScrollDirection.UP: -1, Gdk.ScrollDirection.DOWN: 1}.get(event.direction, 0)


class Plan(PlanView, Gtk.DrawingArea):
    def __init__(self, host):
        super().__init__()
        self.init_plan(host)
        self.set_can_focus(True)
        self.add_events(
            Gdk.EventMask.BUTTON_PRESS_MASK
            | Gdk.EventMask.BUTTON_RELEASE_MASK
            | Gdk.EventMask.POINTER_MOTION_MASK
            | Gdk.EventMask.SCROLL_MASK
            | Gdk.EventMask.SMOOTH_SCROLL_MASK
        )
        for signal, func in [
            ("draw", self.draw),
            ("scroll-event", self.scroll),
            ("button-press-event", self.press),
            ("button-release-event", self.release),
            ("motion-notify-event", self.motion),
        ]:
            self.connect(signal, func)

    def scroll(self, widget, event):
        return self.zoom_by(event, wheel(event))


class Elevation(ElevationView, Gtk.DrawingArea):
    def __init__(self, host, horizontal):
        super().__init__()
        self.init_elevation(host, horizontal)
        self.set_can_focus(True)
        self.add_events(
            Gdk.EventMask.BUTTON_PRESS_MASK
            | Gdk.EventMask.BUTTON_RELEASE_MASK
            | Gdk.EventMask.POINTER_MOTION_MASK
            | Gdk.EventMask.SCROLL_MASK
            | Gdk.EventMask.SMOOTH_SCROLL_MASK
        )
        for event, fn in (
            ("draw", self.draw),
            ("motion-notify-event", self.motion),
            ("button-press-event", self.press),
            ("button-release-event", self.release),
            ("scroll-event", self.scroll),
        ):
            self.connect(event, fn)
        self.connect("unmap", lambda *_: self.cancel())

    def scroll(self, widget, event):
        return self.zoom_by(event, wheel(event))


class Perspective(PerspectiveView, Gtk.GLArea):
    @property
    def rect(self):
        return self.view_bounds

    def __init__(self, host):
        super().__init__()
        self.host = host
        self.set_required_version(3, 2)
        self.set_has_depth_buffer(True)
        self.set_auto_render(False)
        self.set_can_focus(True)
        self.init_camera(host)
        self.add_events(
            Gdk.EventMask.BUTTON_PRESS_MASK
            | Gdk.EventMask.BUTTON_RELEASE_MASK
            | Gdk.EventMask.POINTER_MOTION_MASK
            | Gdk.EventMask.SCROLL_MASK
        )
        for name, cb in (
            ("realize", self.setup),
            ("unrealize", self.cleanup),
            ("render", self.render),
            ("button-press-event", self.press),
            ("button-release-event", self.release),
            ("motion-notify-event", self.motion),
            ("key-press-event", self.key),
            ("key-release-event", self.key),
            ("scroll-event", self.scroll),
            ("focus-out-event", self.unfocus),
        ):
            self.connect(name, cb)
        self.timer = GLib.timeout_add(24, self.tick)
        self.connect("destroy", lambda *_: GLib.source_remove(self.timer))

    def key(self, w, e):
        n = (Gdk.keyval_name(e.keyval) or "").lower()
        if n not in ("w", "a", "s", "d", "q", "e", "shift_l", "shift_r", "up", "down", "left", "right"):
            return False
        if e.type != Gdk.EventType.KEY_PRESS:
            # Always honour a release, even with Ctrl held, so movement cannot stick.
            self.keys.discard(n)
            return True
        if e.state & Gdk.ModifierType.CONTROL_MASK:
            return False
        self.keys.add(n)
        return True

    def scroll(self, widget, event):
        return self.zoom_by(event, wheel(event))


class ModelPreview(ModelView, Gtk.GLArea):
    def __init__(self, host, report):
        super().__init__()
        self.set_required_version(3, 2)
        self.set_has_depth_buffer(True)
        self.set_auto_render(False)
        self.set_can_focus(True)
        self.init_model(host, report)
        self.add_events(
            Gdk.EventMask.BUTTON_PRESS_MASK
            | Gdk.EventMask.BUTTON_RELEASE_MASK
            | Gdk.EventMask.POINTER_MOTION_MASK
            | Gdk.EventMask.SCROLL_MASK
            | Gdk.EventMask.SMOOTH_SCROLL_MASK
        )
        for signal, fn in (
            ("realize", self.setup),
            ("unrealize", self.cleanup),
            ("render", self.render),
            ("button-press-event", self.button_down),
            ("button-release-event", self.button_up),
            ("motion-notify-event", self.mouse_move),
            ("scroll-event", self.scroll),
            ("key-press-event", self.key_press),
        ):
            self.connect(signal, fn)

    def button_down(self, widget, event):
        self.grab_focus()
        if event.type == Gdk.EventType.DOUBLE_BUTTON_PRESS:
            self.reset_view()
        elif event.button in (1, 3):
            self.drag = event.button, event.x, event.y
        return True

    def button_up(self, widget, event):
        self.drag = None
        return True

    def mouse_move(self, widget, event):
        self.move_pointer(event.x, event.y)
        return True

    def scroll(self, widget, event):
        self.magnify(-wheel(event))
        return True

    def key_press(self, widget, event):
        name = (Gdk.keyval_name(event.keyval) or "").lower()
        return self.control({"plus": "+", "minus": "-", "equal": "="}.get(name, name))
