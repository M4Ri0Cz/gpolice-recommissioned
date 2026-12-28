"""Embedded Play owns the mouse only until F8, focus loss or detach."""
from Xlib import X, XK
from Xlib.ext import xtest


from play_hints import PLAY_HINTS
CAPTURED = "Mouse captured · " + PLAY_HINTS
RELEASED = "Mouse released · Click the picture to capture · Shift+F5 stops"
BOUNDED = "No pointer lock · Limited mouse travel · F8 releases · Shift+F5 stops"


class EmbeddedMouse:
    """Bridge Wayland relative input to the isolated SDL display."""
    def __init__(self, bridge, handles, show):
        self.bridge, self.handles, self.show = bridge, handles, show
        self.lock = None
        self.released = True
        self.buttons = set()

    @property
    def captured(self):
        return bool(self.lock and self.lock.active)

    def start(self):
        if not self.released:
            return
        self.released = False
        self.bridge.last_pointer = None
        try:
            from wayland_pointer import PointerLock
            self.lock = PointerLock(self.handles(), self.motion, self.changed)
            self.show(False, "Move into Play to capture · F8 releases · Shift+F5 stops")
        except (AttributeError, ImportError, OSError, RuntimeError, TypeError, ValueError):
            self.show(False, BOUNDED)

    def changed(self, active):
        if active:
            self.bridge.last_pointer = None
            self.show(True, CAPTURED)
        else:
            self.release()

    def motion(self, dx, dy):
        if self.captured:
            # SDL accepts signed 16-bit XTest counts. Keep long motions signed.
            dx, dy = (max(-32768, min(32767, value)) for value in (dx, dy))
            xtest.fake_input(self.bridge.display, X.MotionNotify, detail=1, x=dx, y=dy)
            self.bridge.display.flush()

    def button(self, code, down):
        if self.released or not code or (not down and code not in self.buttons):
            return
        (self.buttons.add if down else self.buttons.discard)(code)
        xtest.fake_input(self.bridge.display, X.ButtonPress if down else X.ButtonRelease, code)
        self.bridge.display.flush()

    def release(self):
        if self.lock:
            self.lock.close()
            self.lock = None
        for code in tuple(self.buttons):
            self.button(code, False)
        self.bridge.last_pointer = None
        self.released = True
        self.show(False, RELEASED)


class X11PlayerInput:
    """The embedded SDL child already captures on X11. Give focus back on F8."""
    def __init__(self, display, child, parent, notice, stop):
        self.display, self.child, self.parent = display, child, parent
        self.notice, self.stop = notice, stop
        self.released = False
        self.f8 = display.keysym_to_keycode(XK.string_to_keysym("F8"))
        self.f5 = display.keysym_to_keycode(XK.string_to_keysym("F5"))
        for locks in (0, X.LockMask, X.Mod2Mask, X.LockMask | X.Mod2Mask):
            for key, mask in ((self.f5, X.ShiftMask), (self.f8, 0)):
                if key:
                    child.grab_key(key, mask | locks, False, X.GrabModeAsync, X.GrabModeAsync)
        notice(PLAY_HINTS)

    def poll(self):
        while self.display.pending_events():
            event = self.display.next_event()
            if event.type == X.KeyPress:
                if event.detail == self.f5:
                    self.stop()
                    return
                if event.detail == self.f8 and not self.released and self.display.get_input_focus().focus == self.child:
                    # SDL releases its own grab on FocusOut. Consume the entire
                    # next click here so it cannot be delivered as weapon fire.
                    self.child.grab_button(X.AnyButton, X.AnyModifier, False,
                                           X.ButtonPressMask | X.ButtonReleaseMask,
                                           X.GrabModeAsync, X.GrabModeAsync, X.NONE, X.NONE)
                    self.parent.set_input_focus(X.RevertToParent, X.CurrentTime)
                    self.display.flush()
                    self.released = True
                    self.notice(RELEASED)
            elif self.released and event.type == X.ButtonRelease and event.detail == 1:
                size = self.child.get_geometry()
                if (0 <= event.event_x < size.width and 0 <= event.event_y < size.height
                        and self.display.get_input_focus().focus == self.parent):
                    self.child.ungrab_button(X.AnyButton, X.AnyModifier)
                    self.child.set_input_focus(X.RevertToParent, X.CurrentTime)
                    self.display.flush()
                    self.released = False
                    self.notice(PLAY_HINTS)
