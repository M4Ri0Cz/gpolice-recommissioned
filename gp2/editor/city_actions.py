"""City workshop actions. Tool selection and browsing remain independent."""
STROKES = ("Road", "T junction", "Junction", "Supported bridge", "Deck", "Overpass",
           "Ramp", "Wall row", "Raise", "Flatten", "Terrace")
LOCAL_ROAD = "Within one block (8 × 8)"
KIT = ("Kit block", "Kit sub-block", "Kit pavement")
SCALES = ("Modular block", "Modular sub-block", "Modular pavement")
OPERATIONS = {
    "Pick cell as brush":"brush", "Move cells…":"move_cells", "Cell pivot…":"choose_pivot",
    "Inspect seams":"open_seams", "Probe chosen lanes":"probe_selected",
    "Connection problems":"joins", "Closure note…":"closure", "Trace floor and deck":"lanes",
    "Move components…":"move", "Next owner":"cycle", "Previous owner":"cycle_back",
    "Local light":"light", "Mesh and surfaces…":"mesh", "Component properties…":"properties",
    "Save cell prefab…":"export", "Import prefab…":"import_", "Update pinned prefab…":"relink",
    "Unlink prefab":"unlink", "Explode prefab":"explode", "Revert pinned prefab":"revert_link",
    "Classic City copy…":"save_classic",
}
FACES = {
    "Block": (*SCALES, "Pick cell as brush", "Move cells…", "Cell pivot…", "Rotate block clockwise",
              "Rotate block anticlockwise", "Inspect seams", "Connection problems", "Closure note…", "Classic City copy…"),
    "Paint": (*KIT, *STROKES[-3:], "Mesh and surfaces…"),
    "Road": ("Road", "Plan route", LOCAL_ROAD, *STROKES[1:-3], "Trace floor and deck", "Inspect seams", "Probe chosen lanes"),
    "Prefab": ("Import prefab…", "Save cell prefab…", "Update pinned prefab…", "Unlink prefab",
               "Explode prefab", "Revert pinned prefab"),
    "Contents": ("Component properties…", "Move components…", "Next owner", "Previous owner",
                 "Local light", "Mesh and surfaces…"),
}
CITY = ("Road", LOCAL_ROAD, "Plan route", "Prefab", *SCALES, *STROKES[1:], *OPERATIONS)


def variants(host, face, menu):
    menu.clear()
    menu.setToolTipsVisible(True)
    for name in FACES[face]:
        if name in ("Raise", "Road", "Inspect seams", "Move components…"):
            menu.addSeparator()
        menu.addAction(host.commands[name])


def register(host, menu):
    for name in (*CITY, *KIT):
        uid = name.rstrip("…").lower().replace(" ", "-")
        keys = {"Next owner":"Alt+.", "Previous owner":"Alt+,"}
        host.register(menu, "city."+uid, name, lambda n=name:run(host, n),
                      keys.get(name, ""), local=name in keys)


def reason(host, name):
    if name in KIT:
        if not host.regions:return "Kit Paint needs urban terrain."
        if host.locked["Terrain"] or not host.visible["Terrain"]:return "Show and unlock Terrain first."
        return ""
    if name not in CITY:
        return ""
    if host.p.get("environment") != "City":
        return "Requires a combined City. Use kit Paint on original urban maps."
    if host.locked["Terrain"] or not host.visible["Terrain"]:
        return "Show and unlock Terrain first."
    if name not in OPERATIONS or name in ("Import prefab…", "Connection problems", "Classic City copy…"):
        return ""
    ui = host.construction
    if not ui or not ui.key or host.scope == "Objects":
        return "Choose Block and pick a cell first."
    if name in FACES["Contents"]:
        if not ui.inside:
            return "Enter Contents first."
        if name != "Local light" and not ui.selected():
            return "Select a component first."
    if name == "Probe chosen lanes" and (ui.tabs.currentIndex()!=3 or not ui.samples.selectedItems()):
        return "Open Seams and select one or more lane samples."
    return ""


def run(h, name):
    if name in KIT:
        h.paint_scale = KIT.index(name)
        h.set_tool("Paint")
        h.notice(name+" · modular recipes are protected")
        return
    ui = h.browse("Block")
    if name in ("Road","Plan route"):
        if name=="Road" and not ui.street.routes.active:
            if ui.pending and not ui.path:
                ui.dismiss()
            ui.street.routes.mode.setCurrentText("Street")
        ui.street.routes.start()
        return
    if name in OPERATIONS:
        if h.scope == "Objects" and name != "Classic City copy…":
            h.enter_scope("Cells")
        if name == "Connection problems":
            ui.tabs.setCurrentIndex(2)
        return getattr(ui, OPERATIONS[name])()
    if name==LOCAL_ROAD:
        name="Road"
    if name in STROKES:
        if ui.pending or ui.path:
            ui.dismiss()
        ui.stroke.setCurrentText(name)
        ui.tabs.setCurrentIndex(2)
        h.set_scope("Cells")
        ui.mode = "Paint" if name in STROKES[-3:] else "Road"
        ui.route.setText(name+" · choose one block, pin in Plan, Enter to preview, Accept to apply")
        h.notice(ui.route.text())
    else:
        ui.dismiss()
        ui.tabs.setCurrentIndex(0)
        h.set_scope("Cells")
        ui.mode = "Prefab" if name == "Prefab" else "Block"
        ui.scale.setCurrentIndex(0 if name == "Prefab" else SCALES.index(name))
        ui.scope.setCurrentText("My Prefabs" if name == "Prefab" else "All")
        ui.query.clear()
        ui.refresh()
        h.notice("Choose a source, then a cell. Occupied cells require Replace.")
    h.update_commands()
