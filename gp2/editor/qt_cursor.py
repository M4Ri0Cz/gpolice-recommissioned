"""XWayland return hint for the scaled Mutter 50.1 issue documented by Vandora."""
import math
import os
import subprocess

from PySide6.QtCore import QPoint


def scaled_unlock_required(app):
    """Probe once at startup. Leave unknown desktops and ordinary X servers alone."""
    if (app.platformName() != "xcb" or os.getenv("XDG_SESSION_TYPE") != "wayland"
            or "GNOME" not in os.getenv("XDG_CURRENT_DESKTOP", "").upper().split(":")
            or not any(screen.devicePixelRatio() == 2 for screen in app.screens())):
        return False

    def output(*args):
        return subprocess.check_output(args, text=True, stderr=subprocess.DEVNULL,
                                       timeout=1).strip()

    try:
        package = output("dpkg-query", "-W", "-f=${Version}", "libmutter-18-0")
        if package not in ("50.1-0ubuntu2.4", "50.1-0ubuntu2.5", "50.1-0ubuntu2.6"):
            return False
        if not any(line.strip().startswith("XWAYLAND ") for line in
                   output("xdpyinfo", "-queryExtensions").splitlines()):
            return False
        from gi.repository import Gio, GLib
        bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)

        def query(service, interface, method, args=None):
            return bus.call_sync(service, "/" + service.replace(".", "/"), interface,
                                 method, args, None, Gio.DBusCallFlags.NO_AUTO_START,
                                 500, None).unpack()

        version = query("org.gnome.Shell", "org.freedesktop.DBus.Properties", "Get",
                        GLib.Variant("(ss)", ("org.gnome.Shell", "ShellVersion")))
        if version != ("50.1",):
            return False
        config = "org.gnome.Mutter.DisplayConfig"
        state = query(config, config, "GetCurrentState")
        if state[3].get("layout-mode") != 1:
            return False
        schemas = Gio.SettingsSchemaSource.get_default()
        schema = schemas.lookup("org.gnome.mutter.wayland", True)
        key = "xwayland-scaling-factor"
        if not schema or not schema.has_key(key):
            return False
        override = Gio.Settings.new_full(schema, None, None).get_double(key)
        scale = math.floor(override + .5) if override > 0 else math.ceil(max(m[2] for m in state[2]))
        return scale == 2
    except Exception:
        # Optional desktop services, tools or bindings may be unavailable.
        return False


def return_target(view, origin, compensate):
    # Mutter c7642cd fixes the doubled surface-local hint. On affected builds
    # halve only the final offset relative to the top-level client surface.
    if compensate and view.devicePixelRatioF() == 2:
        top = view.window().mapToGlobal(QPoint())
        return top + (origin - top) / 2
    return origin
