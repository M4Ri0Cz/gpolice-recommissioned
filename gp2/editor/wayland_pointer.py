"""Wayland client pointer lock for one focused Play surface, owned by the UI thread.

The toolkit owns the display, surface, pointer and event pump. Borrow those
three objects, never connect to a second desktop or read an input device.
"""
import ctypes as c


Ptr = c.c_void_p
UInt = c.c_uint32
Int = c.c_int32
String = c.c_char_p


def function(lib, name, result, *args):
    fn = getattr(lib, name)
    fn.restype, fn.argtypes = result, args
    return fn


def qt_handles(widget):
    from PySide6.QtCore import QByteArray
    from PySide6.QtGui import QGuiApplication
    from shiboken6 import getCppPointer

    native = QGuiApplication.instance().nativeInterface()
    # PySide exposes display() and pointer() but not the wl_surface resource.
    # Resolve the Qt 6 Wayland platform accessor only on that backend. Missing
    # symbols on a different Qt build leave the bounded input path available.
    interface = function(c.CDLL("libQt6Gui.so.6"),
                         "_ZN15QGuiApplication23platformNativeInterfaceEv", Ptr)
    resource = function(c.CDLL("libQt6WaylandClient.so.6"),
                        "_ZN15QtWaylandClient23QWaylandNativeInterface"
                        "23nativeResourceForWindowERK10QByteArrayP7QWindow", Ptr, Ptr, Ptr, Ptr)
    key = QByteArray(b"surface")
    window = widget.window().windowHandle()
    backend = interface()
    if not window or not backend:
        raise RuntimeError("No mapped Wayland window")
    surface = resource(backend, getCppPointer(key)[0], getCppPointer(window)[0])
    return native.display(), surface, native.pointer()


def gtk_handles(area):
    lib = c.CDLL("libgdk-3.so.0")
    display = area.get_display()
    pointer = display.get_default_seat().get_pointer()
    window = area.get_toplevel().get_window()

    def borrow(name, obj):
        return function(lib, "gdk_wayland_"+name, Ptr, Ptr)(hash(obj)) if obj else None

    return (borrow("display_get_wl_display", display), borrow("window_get_wl_surface", window),
            borrow("device_get_wl_pointer", pointer))


class Message(c.Structure):
    _fields_ = [("name", String), ("signature", String), ("types", c.POINTER(Ptr))]


class Interface(c.Structure):
    _fields_ = [("name", String), ("version", Int), ("method_count", Int),
                ("methods", c.POINTER(Message)), ("event_count", Int),
                ("events", c.POINTER(Message))]

    def __init__(self, name, requests, events=()):
        def messages(items):
            return (Message*len(items))(*(Message(key, signature, (Ptr * len(signature))()) for key, signature in items))
        super().__init__(name, 1, len(requests), messages(requests), len(events), messages(events))


# Version-one wire descriptions. Only requests used here are listed. Events
# carry scalar values only. The constructor supplies the new interface.
DESTROY = (b"destroy", b"")
CONSTRAINTS = Interface(b"zwp_pointer_constraints_v1", [DESTROY, (b"lock_pointer", b"noo?ou")])
LOCK = Interface(b"zwp_locked_pointer_v1", [DESTROY], [(b"locked", b""), (b"unlocked", b"")])
MANAGER = Interface(b"zwp_relative_pointer_manager_v1", [DESTROY, (b"get_relative_pointer", b"no")])
RELATIVE = Interface(b"zwp_relative_pointer_v1", [DESTROY], [(b"relative_motion", b"uuffff")])


class PointerLock:
    def __init__(self, handles, motion, changed):
        self.display, surface, pointer = handles
        if not all(handles):
            raise RuntimeError("No compositor pointer")
        lib = c.CDLL("libwayland-client.so.0")
        self.marshal = function(lib, "wl_proxy_marshal_flags", Ptr, Ptr, UInt, Ptr, UInt, UInt)
        self.flush = function(lib, "wl_display_flush", Int, Ptr)
        self.listen = function(lib, "wl_proxy_add_listener", Int, Ptr, Ptr, Ptr)
        self.callbacks = []
        self.objects = []
        self.active = False
        self.remainder = [0, 0]
        self.motion = motion
        self.changed = changed
        try:
            managers = self.discover(lib)
            if not (MANAGER.name in managers and CONSTRAINTS.name in managers):
                raise RuntimeError("Missing Wayland pointer protocols")
            relative = self.create(managers[MANAGER.name], RELATIVE, None, Ptr(pointer))
            self.listener(relative, (self.relative, UInt, UInt, Int, Int, Int, Int))
            # Unrestricted surface region, one-shot lifetime. The compositor
            # decides when to activate and may revoke the lock at any time.
            lock = self.create(managers[CONSTRAINTS.name], LOCK, None, Ptr(surface),
                               Ptr(pointer), None, UInt(1))
            self.listener(lock, (self.locked,), (self.unlocked,))
            self.flush(self.display)
        except Exception:
            self.close()
            raise

    def listener(self, proxy, *events):
        callbacks = [c.CFUNCTYPE(None, Ptr, Ptr, *args)(fn) for fn, *args in events]
        table = (Ptr*len(events))(*(c.cast(fn, Ptr) for fn in callbacks))
        self.callbacks.append((table, callbacks))
        if self.listen(proxy, table, None):
            raise RuntimeError("Cannot register pointer listener")

    def create(self, parent, interface, *args, opcode=1):
        proxy = self.marshal(parent, opcode, c.byref(interface), 1, 0, *args)
        if not proxy:
            raise RuntimeError("Cannot create Wayland pointer object")
        self.objects.append(proxy)
        return proxy

    def discover(self, lib):
        # Limit the registry round trip to a temporary queue. Never dispatch
        # unrelated UI events while attaching the native player.
        found = {}
        def advertise(data, registry, name, interface, version):
            if interface in (MANAGER.name, CONSTRAINTS.name) and version:
                found[interface] = name

        queue = function(lib, "wl_display_create_queue", Ptr, Ptr)(self.display)
        if not queue:
            raise RuntimeError("Cannot create discovery queue")
        registry = None
        try:
            spec = Interface.in_dll(lib, "wl_registry_interface")
            registry = self.marshal(self.display, 1, c.byref(spec), 1, 0, None)
            if not registry:
                raise RuntimeError("Cannot query Wayland protocols")
            set_queue = function(lib, "wl_proxy_set_queue", None, Ptr, Ptr)
            set_queue(registry, queue)
            self.listener(registry, (advertise, UInt, String, UInt), (lambda *_: None, UInt))
            if function(lib, "wl_display_roundtrip_queue", Int, Ptr, Ptr)(self.display, queue) < 0:
                raise RuntimeError("Wayland registry unavailable")
            set_queue(registry, None)
            return {i.name: self.create(registry, i, UInt(found[i.name]), String(i.name),
                                        UInt(1), None, opcode=0)
                    for i in (MANAGER, CONSTRAINTS) if i.name in found}
        finally:
            if registry:
                function(lib, "wl_proxy_destroy", None, Ptr)(registry)
            function(lib, "wl_event_queue_destroy", None, Ptr)(queue)

    def locked(self, *_):
        self.active = True
        self.changed(True)

    def unlocked(self, *_):
        self.active = False
        self.changed(False)

    def relative(self, data, proxy, hi, lo, dx, dy, raw_x, raw_y):
        if not self.active:
            return
        # Signed 24.8 fixed point. Use unaccelerated deltas and carry
        # fractional counts. The player applies sensitivity and inversion.
        counts = []
        for axis, delta in enumerate((raw_x, raw_y)):
            total = self.remainder[axis] + delta
            whole = int(total / 256)
            self.remainder[axis] = total - whole * 256
            counts.append(whole)
        if any(counts):
            self.motion(*counts)

    def close(self):
        self.active = False
        while self.objects:
            self.marshal(self.objects.pop(), 0, None, 1, 1)  # WL_MARSHAL_FLAG_DESTROY
        self.flush(self.display)
        self.callbacks.clear()
