"""Editor-only UI magnification. GTK supplies per-monitor framebuffer scaling."""
import json
import os
from pathlib import Path
import re
import tempfile

from gi.repository import Gdk, Gtk, Pango

from libraries import xdg

OPTIONS = ("Auto", "100%", "125%", "150%", "175%", "200%")
factor = 1.0
provider = None
setting = "Auto"
REQUEST = "_gped_logical_size"


def path():
    return xdg("XDG_CONFIG_HOME", ".config") / "gped/editor.json"


def read():
    try:
        value = json.loads(path().read_text(encoding="utf-8"))["scale"]
        return value if value in OPTIONS else "Auto"
    except (OSError, ValueError, TypeError, KeyError):
        return "Auto"


def save(value):
    if value not in OPTIONS:
        raise ValueError("Unknown editor scale")
    dest = path()
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", dir=dest.parent, delete=False, encoding="utf-8") as f:
        temp = Path(f.name)
        try:
            json.dump({"scale":value}, f)
            f.write("\n");f.flush();os.fsync(f.fileno());f.close()
            os.replace(temp, dest)
        finally:
            temp.unlink(missing_ok=True)
    apply(value)


def apply(value):
    global setting, factor, provider
    settings = Gtk.Settings.get_default()
    if value == "Auto":
        font = Pango.FontDescription.from_string(settings.get_property("gtk-font-name"))
        points = font.get_size() / Pango.SCALE
        dpi = settings.get_property("gtk-xft-dpi") / 1024
        px = points if font.get_size_is_absolute() else points * (dpi if dpi > 0 else 96) / 72
        factor = max(.8, min(3.0, px / 12))
    else:
        factor = int(value.rstrip("%")) / 100 * 14 / 12
    setting = value
    import view_units
    view_units.factor = factor
    source = Path(__file__).with_name("style.css").read_text()
    css = re.sub(r"(\d+(?:\.\d+)?)px",lambda m:f"{max(1,round(float(m[1])*factor))}px",source)
    if provider is None:
        provider = Gtk.CssProvider()
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(),provider,
                                                Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION+1)
    provider.load_from_data(css.encode())
    # Re-apply logical minimum sizes to every live widget that asked for one.
    for window in Gtk.Window.list_toplevels():
        resize_tree(window)


def resize_tree(widget):
    logical = getattr(widget, REQUEST, None)
    if logical:
        widget.set_size_request(size(logical[0]), size(logical[1]))
    if isinstance(widget, Gtk.Container):
        widget.forall(resize_tree)


def install():
    if provider is None:
        apply(read())
        settings = Gtk.Settings.get_default()
        for prop in ("gtk-font-name", "gtk-xft-dpi"):
            settings.connect("notify::"+prop,lambda *_:apply(setting) if setting=="Auto" else None)


def size(value):
    return round(value * factor) if value >= 0 else value


def request(widget,width,height):
    # The attribute keeps PyGObject's wrapper, and so the logical size, alive
    # for as long as GTK owns the widget. No separate registry can go stale.
    setattr(widget, REQUEST, (width, height))
    widget.set_size_request(size(width),size(height))


def area(parent=None):
    display=Gdk.Display.get_default()
    window=parent.get_window() if parent else None
    monitor=display.get_monitor_at_window(window) if window else display.get_primary_monitor()
    monitor=monitor or display.get_monitor(0)
    return monitor.get_workarea()


def fit(window, width, height, parent=None):
    bounds=area(parent)
    window.set_default_size(min(size(width), max(280,bounds.width-24)),
                            min(size(height), max(180,bounds.height-48)))
