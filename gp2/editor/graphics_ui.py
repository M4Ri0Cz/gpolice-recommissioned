"""One graphics draft for the perspective pane and all GPed play modes."""
from widgets import Gtk, box, button, combo, dialog, label, pack, pad, scrolled
import graphics

NOTES = {
    "Picture": "The 3D view shares native anti-aliasing and bloom. Play to see the full effects, including motion blur. Original blur uses GP2 feedback and is off in GP1.",
    "World": "The editor normally keeps a longer view for building. Enable flight range to preview distance fading. Unlocked distance can slow large cities.",
    "Vehicles": "Original field of view uses the native GP2 angle or 80° in GP1. Original shadows are available in GP1 only. Traffic changes can alter mission timing.",
    "Interface": "Auto uses GP1 instruments in the Havoc and Venom. Other vehicles use GP2 instruments. Menu and movie options apply when those screens appear.",
    "Display": "Embedded play fits the editor. Windowed and fullscreen play use the selected resolution. All three start from GPed and use private settings.",
}
NAMES = {"smaa":"SMAA", "msaa2":"MSAA 2×", "msaa4":"MSAA 4×", "anisotropic2":"Anisotropic 2×",
         "anisotropic4":"Anisotropic 4×", "bilinear-sharp":"Bilinear · sharp", "bilinear-original":"Bilinear · original",
         "vrr":"Variable refresh", "very-far":"Very far", "GP1":"GP1", "GP2":"GP2", "4:3":"4∶3"}
TIERS = ("Original", "Low", "Medium", "High", "Extreme")


def caption(key, value):
    if key == "Shadows.Setting":
        return ("Off", "Original · GP1", "Low", "Medium", "High", "Extreme")[int(value)]
    return NAMES.get(value, value.capitalize())


class GraphicsDialog:
    def __init__(self, host):
        self.host = host
        self.d = dialog("Graphics", host, 630, 640)
        self.d.add_button("Apply", Gtk.ResponseType.OK).get_style_context().add_class("primary")
        body = pad(self.d.get_content_area(), 14)
        body.set_spacing(10)
        header = pack(body, box())
        pack(header, label("Graphics preset", "subheading"), True)
        self.preset = pack(header, combo((*TIERS, "Custom")))
        self.preset.connect("changed", self.use_preset)
        pack(header, button("Defaults", lambda: self.fill(graphics.DEFAULTS)))
        self.tabs = pack(body, Gtk.Notebook(), True)
        self.tabs.set_scrollable(True)
        self.widgets, self.labels = {}, {}
        self.pc_effects = host.p.get("version", 1) >= 2 or graphics.pc_effects_available()
        self.unavailable = set()
        self.busy = True
        for title, entries in graphics.PAGES.items():
            page = pad(box(True, 10), 12)
            self.tabs.append_page(scrolled(page), label(title))
            grid = pack(page, Gtk.Grid(row_spacing=7, column_spacing=12))
            for i, (key, name, default, _) in enumerate(entries):
                options = graphics.ROWS[key][1]
                name = graphics.caption(key, name, host.p)
                text = label(name)
                text.set_hexpand(True)
                self.labels[key] = text
                grid.attach(text, 0, i, 1, 1)
                if options == graphics.BOOL:
                    control = Gtk.Switch()
                    control.set_halign(Gtk.Align.END)
                    control.connect("notify::active", self.changed)
                elif isinstance(default, int):
                    control = Gtk.SpinButton.new_with_range(*options, 1)
                    control.set_numeric(True)
                    control.connect("value-changed", self.changed)
                else:
                    control = combo([caption(key, value) for value in options])
                    def available(layout, cell, model, it, *_, name=key, choices=options):
                        index = model.get_path(it).get_indices()[0]
                        cell.set_property("sensitive", (name, choices[index]) not in self.unavailable)
                    control.set_cell_data_func(control.get_cells()[0], available)
                    control.connect("changed", self.changed)
                control.get_accessible().set_name(name)
                control.set_name(key)
                self.widgets[key] = control
                grid.attach(control, 1, i, 1, 1)
            pack(page, label(NOTES[title]))
        self.status = pack(body, label())
        if not self.pc_effects:
            self.widgets["Graphics.Effects"].set_tooltip_text("This GP1 installation predates the Effects option.")
        values = graphics.read()
        values["Editor.FlightFog"] = "true" if host.perspective.live.editing_fog() else "false"
        self.fill(values)

    def fill(self, values):
        self.busy = True
        for key, value in values.items():
            control = self.widgets[key]
            if isinstance(control, Gtk.SpinButton):
                control.set_value(value)
            elif isinstance(control, Gtk.Switch):
                control.set_active(value == "true")
            else:
                control.set_active(graphics.ROWS[key][1].index(value))
        self.busy = False
        self.changed()

    def use_preset(self, control):
        if not self.busy and 0 <= control.get_active() < len(TIERS):
            draft = graphics.preset(control.get_active())
            for key, fallback in (("Graphics.AntiAliasing", "off"), ("Graphics.TextureFilteringMode", "trilinear"),
                                  ("Graphics.Haze", "original"), ("Graphics.Effects", "low")):
                if (key, draft[key]) in self.unavailable:
                    draft[key] = fallback
            self.fill(draft)
            if self.preset.get_active() == len(TIERS):
                self.status.set_text("Unsupported options adjusted. Review before Apply.")

    def values(self):
        result = {}
        for key, control in self.widgets.items():
            if isinstance(control, Gtk.SpinButton):
                result[key] = control.get_value_as_int()
            elif isinstance(control, Gtk.Switch):
                result[key] = "true" if control.get_active() else "false"
            else:
                result[key] = graphics.ROWS[key][1][control.get_active()]
        return result

    def changed(self, *_):
        if self.busy:
            return
        v = self.values()
        self.busy = True
        match = next((i for i in range(len(TIERS)) if graphics.preset(i).items() <= v.items()), len(TIERS))
        self.preset.set_active(match)
        self.busy = False
        enabled, self.unavailable, modern = graphics.capabilities(v, self.host.perspective.preview, self.host.p)
        for key, on in enabled.items():
            self.widgets[key].set_sensitive(on)
            self.labels[key].set_sensitive(on)
        warning = graphics.adjustments(v,self.unavailable,modern)
        if warning:
            self.status.set_text(warning)
            return
        self.status.set_text("Changes apply to the 3D view and the next playtest. Campaign settings stay separate."
                             if modern else "OpenGL below 3.0 disables bloom, combined lens flare, SMAA, CRT and remastered blur.")

    def run(self):
        try:
            self.d.show_all()
            while self.d.run() == Gtk.ResponseType.OK:
                for control in self.widgets.values():
                    if isinstance(control, Gtk.SpinButton):
                        control.update()
                values = self.values()
                try:
                    graphics.save(values)
                except (OSError, ValueError) as exc:
                    self.status.set_text(f"Could not save graphics settings. {exc}")
                    continue
                host = self.host
                host.graphics = values
                host.perspective.live.apply_fog(values["Editor.FlightFog"] == "true")
                host.perspective.apply_graphics()
                host.notice("Graphics saved. Start or restart Play to use the new settings.")
                break
        finally:
            self.d.destroy()


def configure(host):
    GraphicsDialog(host).run()
