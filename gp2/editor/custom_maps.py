"""Custom mission environments and portable player choices."""
from functools import cached_property, lru_cache
import os

from media import Kit, u32, CELL, PC_ROOT, GP2_BINARY, kit, pc, routes

# These libraries supply the native controllers, block catalogue and materials.
# The project owns its terrain, placements, program and presentation.
VEHICLES = {"Havoc": 1, "Venom": 7, "Raptor": 14, "Rhino": 21, "Corsair": 25}
ENVIRONMENTS = {"City": tuple(VEHICLES)[:-1], "Orbital": ("Corsair",)}


def require_games(editor=False):
    from media import ROOT, installed
    from desktop_io import executable
    import json
    import subprocess
    if installed:
        status = json.loads((ROOT.parent / "installed.json").read_text())
        if not status.get("gp1") or not status.get("gp2"):
            raise FileNotFoundError("Custom maps require both games. Run setup with both discs.")
        if editor and not status.get("editor", True):
            raise PermissionError("GPed is disabled. Run setup with both discs and --editor.")
    from media import CUE, PC_DATA, PcArchive
    from pal_disc import data_track
    for name in ("RES.RDI", "RES.RDA", *PcArchive.containers):
        if not (PC_DATA / name).is_file():
            raise FileNotFoundError(f"G-Police needs {name}. Check Game libraries.")
    pc()
    if not CUE.is_file() or not data_track(CUE).is_file():
        raise FileNotFoundError("Weapons of Justice needs its PAL disc. Check Game libraries.")
    routes()
    for title, path in (("G-Police", executable(PC_ROOT,"gpolice-native")),
                        ("Weapons of Justice", GP2_BINARY)):
        if not path.is_file() or not os.access(path, os.X_OK):
            raise FileNotFoundError(f"{title} player is missing. Repair the installation or choose its location in Game libraries.")

    # Probe the player before accepting it. An older build would silently
    # ignore the new objective rules, handover and HUD metadata.
    try:
        version = subprocess.run([GP2_BINARY, "--custom-map-version"], capture_output=True, timeout=8)
        graphics = subprocess.run([GP2_BINARY, "--gped-graphics-version"], capture_output=True, timeout=8)
    except subprocess.TimeoutExpired:
        raise ValueError("The Weapons of Justice player did not respond") from None
    if version.returncode or version.stdout.strip() != b"2":
        raise ValueError("Update the Weapons of Justice player for combined custom maps.")
    if graphics.returncode or graphics.stdout.strip() != b"1":
        raise ValueError("Update the Weapons of Justice player for GPed graphics settings.")


class CityLibrary(Kit):
    @cached_property
    def grid(self):
        # The original block zero is a void. Use the plain, prop-free floor
        # sub-block in all sixteen positions, only in the custom catalogue.
        grid = bytearray(super().grid)
        start = u32(grid, 0x18)
        grid[start:start+32] = bytes((70, 0)) * 16
        return bytes(grid)


CITY = CityLibrary("gp2", 1)


def resource_library(project):
    environment = project.get("environment")
    vehicle = project.get("vehicle")
    if environment not in ("City","Orbital") or vehicle not in ENVIRONMENTS[environment]:
        raise ValueError("Choose a supported vehicle for the map environment")
    return kit("gp2", 25) if environment == "Orbital" else CITY


def new_map(environment="City", width=6, depth=6, radius=524288, vehicle=None):
    from project import validate
    if environment not in ENVIRONMENTS:
        raise ValueError("Choose City or Orbital")
    vehicle = vehicle or ENVIRONMENTS[environment][0]
    library = resource_library(dict(environment=environment, vehicle=vehicle))
    project = dict(format="GPed", version=2, environment=environment, vehicle=vehicle,
                   title="Untitled map", logic="custom", fill=None, script="Startup\n",
                   briefing="", debrief="", loadout={}, objects={}, props={}, cells={},
                   skies={}, gates={}, textures={})
    if environment == "City":
        left, bottom = (31 - width // 2) * CELL, (31 - depth // 2) * CELL
        project["districts"] = [dict(name="Central dome", kit=0, x=left, z=bottom, columns=width,
                                     rows=depth, ceiling=196608, block=0,
                                     sky=list(library.regions[0].sky), portals=[])]
        x, z = left + width * CELL // 2, bottom + depth * CELL // 2
        y = 16384 if vehicle in ("Havoc", "Venom") else 2048
    else:
        project["sectors"] = [dict(source=None, x=0, y=0, z=0, radius=radius,
                                   stars="gp2/story/25", background="gp2/story/25")]
        x = y = z = 0
    project["objects"]["player"] = dict(x=x, y=y, z=z, yaw=0)
    validate(project)
    return project


def custom_folder():
    from libraries import xdg
    return xdg("XDG_DATA_HOME", ".local/share") / "gpolice-recommissioned/Custom Maps"


def validate_mission(project):
    from project import integer
    from vehicle_assets import FAMILIES
    resource_library(project)
    if project.get("logic") != "custom" or "event_edits" in project:
        raise ValueError("Custom maps use their authored mission program")
    city = project["environment"] == "City"
    if ("districts" if city else "sectors") not in project or ("sectors" if city else "districts") in project:
        raise ValueError("The map must define the layout of its environment")
    if not isinstance(project["objects"], dict) or "player" not in project["objects"]:
        raise ValueError("Place a player start")
    start = project["objects"]["player"]
    if not isinstance(start, dict) or not {"x","y","z","yaw"} <= start.keys():
        raise ValueError("The player start needs a position and heading")
    for field in ("briefing", "debrief"):
        value = project.get(field)
        if not isinstance(value, str) or len(value) > 4096 or "\0" in value:
            raise ValueError(f"Invalid {field}")
        try:
            value.encode("latin1")
        except UnicodeEncodeError:
            raise ValueError(f"Use Latin-1 characters for the {field}") from None
    slots = FAMILIES[vehicle_model(project["vehicle"])][6]
    loadout = project["loadout"]
    if not isinstance(loadout, dict):
        raise ValueError("Loadout must contain weapon slots and quantities")
    for slot, amount in loadout.items():
        if slot not in {str(i) for i in range(slots)}:
            raise ValueError(f"Unknown {project['vehicle']} weapon slot {slot}")
        integer(amount, 0, 99, "Ammunition")


@lru_cache(maxsize=5)
def vehicle_model(vehicle):
    from vehicle_assets import deployment
    return deployment(kit("gp2", VEHICLES[vehicle]).script)[1]


@lru_cache(maxsize=5)
def loadout_names(vehicle):
    from media import pal
    from vehicle_assets import weapon_names
    return [short for short, _ in weapon_names(pal(), vehicle_model(vehicle))]


def loadout_row(project):
    return [project["loadout"].get(str(i), 0) for i in range(15)]


def project_title(project):
    if project["version"] >= 2:
        return f'{project["environment"]}  ·  {project["vehicle"]}'
    return f'{project["game"].upper()}  ·  {project["category"].title()} {project["mission"]}'


def hud_path():
    from libraries import xdg
    return xdg("XDG_CONFIG_HOME", ".config") / "gped/custom-hud.txt"


def hud_layout():
    try:
        value = hud_path().read_text().strip()
    except OSError:
        return "Auto"
    return value if value in ("GP1", "GP2") else "Auto"


def save_layout(value):
    if value not in ("Auto","GP1","GP2"):
        raise ValueError("Choose Auto, GP1 or GP2")
    from tempfile import NamedTemporaryFile
    path = hud_path()
    path.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile("w", dir=path.parent, delete=False) as stream:
        stream.write(value)
    os.replace(stream.name, path)


def check_objectives(project, library):
    """Allow partial objectives in drafts but report impossible wins at Check."""
    from mission import parse
    from project import entities
    from operands import special_entities
    events, objectives, _, _ = parse(project["script"], entities(project),
        len(project.get("districts", ())), "gp2", special_entities(library), unified=True)
    completed = {args[0]+1 for event in events for code,args in event.actions if code == 10}
    missing = sorted(n for n in objectives if n<=16 and n not in completed)
    if missing:
        raise ValueError("Add Objective Done for required objective(s) " + ", ".join(map(str, missing)))
    return events, objectives


def prepare_custom(project, library, disc, out):
    """Resolve the selected vehicle families before writing world and collision."""
    from media import pal
    import struct
    events, objectives = check_objectives(project, library)
    vehicles = {project["vehicle"]}
    for event in events:
        for code, args in event.actions:
            if code == "transfer":
                vehicles.add(args[0])
    for name in sorted(vehicles):
        donor = kit("gp2", VEHICLES[name])
        # PAL models use global IDs. Keep the authored grid, program, profiles
        # and any editor overrides in preference to other groups' records.
        if donor.group != library.group:
            for rid, entry in donor.binding.items():
                if rid not in disc.entries and pal().resource_type(donor.group, rid) in (114, 116, 118, 282, 2263, 2264, 2273):
                    disc.entries[rid] = entry
        names = "\n".join(loadout_names(name)) + "\n"
        (out / f"weapons-{vehicle_model(name)}.txt").write_text(names, encoding="ascii")
        if name == project["vehicle"]:
            (out / "weapons.txt").write_text(names, encoding="ascii")
    # A custom program owns the narration. Stock audio indexed by the same
    # message number can otherwise play over an unrelated authored line.
    for item in (out / "audio").iterdir():
        if item.name.startswith(("briefing.", "debrief.", "radio-")):
            item.unlink()
    for field in ("briefing", "debrief"):
        (out / (field + ".txt")).write_bytes(project[field].encode("latin1"))
    required = sum(1 << (number-1) for number in objectives if number <= 16)
    (out / "custom-map.txt").write_text(f"{required}\n")
    (out / "custom-hud.txt").write_text(hud_layout())
    if project["environment"] == "City":
        pc_library = kit("gp1", 1)
        with (out / "hud.bin").open("ab") as hud:
            for rid in range(7112, 7123):
                width, height, pixels = pc_library.texture(rid)
                hud.write(struct.pack("<IHH", 100000+rid, width, height))
                hud.write(pixels)


def describe(p):
    from project import source
    if p["version"] < 2:
        raise ValueError("Choose a combined map. Original kit examples can be opened in GPed.")
    _, objectives = check_objectives(p, source(p))
    names = loadout_names(p["vehicle"])
    slots = [f"{names[int(key)]} × {amount}" for key,amount in p["loadout"].items() if amount]
    equipment = (", ".join(slots) or "Empty") if p["loadout"] else "Vehicle defaults"
    lines = [project_title(p), p["briefing"] or "Free play", "Starting loadout · "+equipment]
    for optional, heading in ((False, "Required"), (True, "Optional")):
        group = [f"• {objectives[n]}" for n in sorted(objectives) if (n>16)==optional]
        if group:
            lines.append("\n".join([heading,*group]))
    return "\n\n".join(lines)
