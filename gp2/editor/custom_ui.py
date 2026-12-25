"""Map and instrument settings for GPed."""
from custom_maps import ENVIRONMENTS, hud_layout, loadout_names, new_map, save_layout
from widgets import Gtk, Gdk, box, combo, dialog, dialog_body, label, pack, pad, scrolled


def hud_control(body):
    row = pack(body, box())
    pack(row, label("Custom map HUD"), True)
    options = ("Auto", "GP1", "GP2")
    choice = pack(row, combo(options, options.index(hud_layout())))
    pack(body, label("Auto uses GP1 instruments for Havoc and Venom. Rhino, Raptor and Corsair always use their own instruments."))
    return choice


def create_dialog(host):
    d = dialog("New map", host, 440, 285)
    body = pad(dialog_body(d), 14)
    body.set_spacing(10)
    pack(body, label("Environment", "subheading"))
    environment = pack(body, combo(ENVIRONMENTS))
    city = pack(body, box(True))
    width = host.spin(city, "Grid width in blocks", 6, 3, 32)
    depth = host.spin(city, "Grid depth in blocks", 6, 3, 32)
    orbit = pack(body, box(True))
    radius = host.spin(orbit, "Sector radius", 524288, 16384, 8388607, 16384)
    hint = pack(body, label())
    def toggle(*_):
        urban = environment.get_active_text() == "City"
        city.set_visible(urban)
        orbit.set_visible(not urban)
        hint.set_text("Flat terrain and a Havoc start. Change vehicles in Mission settings." if urban
                      else "Empty sector with stars and a Corsair start.")
    environment.connect("changed", toggle)
    d.add_button("Create", Gtk.ResponseType.OK)
    d.show_all()
    toggle()
    try:
        if d.run() == Gtk.ResponseType.OK:
            return new_map(environment.get_active_text(), width.get_value_as_int(),
                           depth.get_value_as_int(), radius.get_value_as_int())
    finally:
        d.destroy()


def settings(host):
    p = host.p
    d = dialog("Mission settings", host, 590, 650)
    body = pad(dialog_body(d), 14)
    body.set_spacing(8)
    pack(body, label("Map title", "subheading"))
    title = pack(body, Gtk.Entry())
    title.set_text(p["title"])
    fields = {}
    for field, caption in (("briefing", "Briefing"), ("debrief", "Success debrief")):
        pack(body, label(caption))
        text = Gtk.TextView()
        text.set_wrap_mode(Gtk.WrapMode.WORD_CHAR)
        fields[field] = text.get_buffer()
        fields[field].set_text(p[field])
        pack(body, scrolled(text, -1, 65))
    vehicles = ENVIRONMENTS[p["environment"]]
    row = pack(body, box())
    pack(row, label("Starting vehicle"), True)
    vehicle = pack(row, combo(vehicles, vehicles.index(p["vehicle"])))
    vehicle.set_sensitive(len(vehicles)>1)
    use = pack(body, Gtk.CheckButton(label="Custom starting loadout"))
    use.set_active(bool(p["loadout"]))
    grid = pack(body, Gtk.Grid(column_spacing=14, row_spacing=4))
    amounts = {}
    def update(*_):
        for child in grid.get_children():
            child.destroy()
        amounts.clear()
        craft = vehicle.get_active_text()
        for i, name in enumerate(loadout_names(craft)):
            if name in ("WINGMAN", "GRND-TM"):
                continue
            x, y = (i % 2)*2, i//2
            grid.attach(label(name), x, y, 1, 1)
            spin = Gtk.SpinButton.new_with_range(0, 99, 1)
            default = p["loadout"] if craft == p["vehicle"] else {}
            spin.set_value(default.get(str(i), 0 if default or i else 99))
            amounts[str(i)] = spin
            grid.attach(spin, x+1, y, 1, 1)
        grid.show_all()
        grid.set_visible(use.get_active())
    use.connect("toggled", lambda *_: grid.set_visible(use.get_active()))
    vehicle.connect("changed", update)
    sky = None
    if host.region():
        row = pack(body, box())
        pack(row, label("Dome sky colour"), True)
        sky = pack(row, Gtk.ColorButton())
        colour = Gdk.RGBA()
        colour.parse("#"+"".join(f"{v:02x}" for v in p["skies"].get(str(host.region_id),host.region().sky)))
        sky.set_rgba(colour)
    pack(body, label("Player preference · saved separately from the map", "subheading"))
    hud = hud_control(body)
    def apply(q):
        q["title"] = title.get_text()
        for key, buf in fields.items():
            q[key] = buf.get_text(*buf.get_bounds(), True)
        q["vehicle"] = vehicle.get_active_text()
        if q["vehicle"] != p["vehicle"]:
            air = q["vehicle"] in ("Havoc","Venom")
            if air != (p["vehicle"] in ("Havoc","Venom")):
                q["objects"]["player"]["y"] = 16384 if air else 2048
        q["loadout"] = {key: spin.get_value_as_int() for key,spin in amounts.items()} if use.get_active() else {}
        if sky:
            c = sky.get_rgba()
            q["skies"][str(host.region_id)] = [round(255*v) for v in (c.red,c.green,c.blue)]
    d.add_button("Apply", Gtk.ResponseType.OK)
    d.show_all()
    update()
    try:
        while d.run() == Gtk.ResponseType.OK:
            if host.change(apply):
                if hud.get_active_text() != hud_layout():
                    save_layout(hud.get_active_text())
                break
    finally:
        d.destroy()
