"""GPed's map picker. Opening and playing always go through the owning Studio."""
from custom_maps import custom_folder, describe
from media import ROOT
from project import load
from widgets import Gtk, box, button, dialog, label, pack, pad, scrolled

class Library:
    def __init__(self, host):
        self.d = dialog("Custom maps", host, 620, 500)
        self.folder = custom_folder()
        self.folder.mkdir(parents=True, exist_ok=True)
        body = pad(self.d.get_content_area(), 14)
        body.set_spacing(10)
        row = pack(body, box())
        self.choice = pack(row, Gtk.ComboBoxText(), True)
        self.choice.connect("changed", self.select)
        pack(row, button("Refresh", self.refresh))
        pack(body, label("Use File → Open to choose a map from another folder."))
        self.title_label = pack(body, label("", "subheading"))
        self.details = label()
        self.details.set_selectable(True)
        self.details.set_yalign(0)
        pack(body, scrolled(self.details, -1, 130), True)
        self.open = self.d.add_button("Open", Gtk.ResponseType.OK)
        self.play = self.d.add_button("Open and play", Gtk.ResponseType.APPLY)
        self.play.get_style_context().add_class("primary")
        self.refresh()

    def refresh(self):
        examples = ROOT / "examples/gped"
        self.paths = sorted(self.folder.glob("*.gped"))
        self.paths += [examples/name for name in ("relay-shift.gped", "outer-beacon.gped", "blackout-run.gped")]
        self.choice.remove_all()
        for item in self.paths:
            self.choice.append_text(("Example · " if item.parent == examples else "") + item.stem)
        self.choice.set_active(0)

    def select(self, *_):
        self.project = None
        self.open.set_sensitive(False)
        self.play.set_sensitive(False)
        i = self.choice.get_active()
        if i < 0:
            return
        try:
            self.path = self.paths[i]
            project = load(self.path)
            self.details.set_text(describe(project))
            self.title_label.set_text(project["title"])
            self.project = project
            self.open.set_sensitive(True)
            self.play.set_sensitive(True)
        except (ValueError, OSError, KeyError, TypeError, IndexError, RuntimeError) as exc:
            self.title_label.set_text("Cannot open map")
            self.details.set_text(str(exc))


def choose(host):
    library = Library(host)
    try:
        library.d.show_all()
        response = library.d.run()
        if response in (Gtk.ResponseType.OK, Gtk.ResponseType.APPLY) and library.project:
            return library.project, library.path, response == Gtk.ResponseType.APPLY
    finally:
        library.d.destroy()
