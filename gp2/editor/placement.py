"""Rapid placement in native units. All proposed keys and changes are disposable."""
from copy import deepcopy
from dataclasses import dataclass
from math import dist, hypot
import json

from actors import mapping
from build import linked_assets
from media import media_key, resolve
from mission import statement
from orbital import sector_at
from precision import nearest, eligible
from project import validate
from terrain import location, cell_value, rotate
from media import CELL

PLACE = ("Scenery", "Actor", "Waypoint", "Lamp")
COPY = "Interactive Duplicate"
RAPID = (*PLACE, COPY, "Align", "Measure")
KIND = dict(zip(PLACE, ("prop", "actor", "point", "lamp")))
MODES = ("Origin X", "Origin Y", "Origin Z", "Origin XY", "Origin XZ", "Origin YZ",
         "Space X", "Space Y", "Space Z", "Match heading")


def xyz(o):
    return tuple(o[a] for a in "xyz")


def measure(a, b):
    x, y, z = (j-i for i, j in zip(a, b))
    run = hypot(x, z)
    slope = f"{y/run:+.6g}" if run else "vertical" if y else "coincident"
    return (f"ΔX {x:+} · ΔY {y:+} · ΔZ {z:+}\nRun {run:,.3f} · distance {dist(a,b):,.3f}"
            f" · rise/run {slope}")


def source_key(k, o):
    if "asset" in o:
        return o["asset"]
    if o.get("kind") == "actor":
        return o.get("donor_actor") or f'{media_key(k)}/obj{o["template"]}'
    return ""


def defaults(o):
    # A sample has editable values but no stable identity, links or memberships.
    return {k:o[k] for k in ("asset", "kind", "template", "donor_actor", "yaw",
                               "radius", "colour", "name") if k in o}


def check_source(h, o):
    if "asset" in o:
        from world_assets import COMPACT_GROUND, COMPACT_LOD
        from media import u16
        k, rid = resolve(o["asset"], "SHP")
        if k.game == "gp2" and u16(k.get(rid), 0) in (COMPACT_GROUND, COMPACT_LOD):
            raise ValueError("Terrain part · use Paint")
    if o.get("kind") == "actor":
        idx = o["template"]
        donor = o.get("donor_actor")
        if donor and mapping(h.k, donor) != idx:
            raise ValueError(f"{donor} · controller mismatch")
        if not any(v.get("template") == idx and v["kind"] == "actor" for v in h.k.entities.values()):
            raise ValueError(f"Controller {idx} unavailable")
        if h.k.script[h.k.records[idx]+9] in (0, 14):
            raise ValueError("Player controller · choose another actor")


def destination(h, pos):
    x, y, z = pos
    if any(type(n) != int or abs(n) > 8388607 for n in pos):
        raise ValueError("Outside ±8,388,607 native units")
    if h.regions:
        cell = location(h.regions, x, z)
        if not cell or cell[0] != h.region_id:
            raise ValueError("Outside the active dome")
        return h.p.get("districts", [{}]*len(h.regions))[cell[0]].get("name", f"Dome {cell[0]+1}")
    sector = sector_at(h.k, dict(zip("xyz", pos)), h.p)
    if sector is None:
        raise ValueError("Outside orbital sectors")
    return f"Sector {sector+1}"


def lamp_pose(h, o):
    i,j = location(h.regions,o["x"],o["z"])
    region = h.regions[i]
    if h.p["version"] == 3:
        _,turn,level = h.p["cells"].get(f"{i}/{j}",[0,0,0])
    else:
        _,turn,level = cell_value(h.k,h.p,i,j,h.regions)
    dx = o["x"]-region.x-(j%region.columns)*CELL-CELL//2
    dz = o["z"]-region.z-(region.rows-j//region.columns)*CELL+CELL//2
    x,z = rotate(dx,dz,-turn*16384)
    y = o["y"]-2048*level
    if h.p["version"] == 3:
        from block_link import pack_light
        pack_light(dict(o,x=x,y=y,z=z))
    if not -2048 <= round(y/128) <= 2047:
        raise ValueError("Lamp height outside packed range")
    return tuple(128*max(-512,min(511,round(n/128))) for n in (x,z)),128*round(y/128)


def reason(h, tool):
    if tool == "Lamp" and not h.regions:
        return "Map lamps require a City."
    if tool in PLACE:
        layer = h.layer({"kind": KIND[tool]})
        if not h.visible[layer] or h.locked[layer]:
            return f"Show and unlock {layer} first."
    if tool in (COPY, "Align", "Sample existing"):
        if h.scope != "Objects":
            return "Choose Objects first."
        _, why = eligible(tool, h.selection, h.scene, h.layer, h.shown, h.locked, bool(h.regions))
        if why:
            return why
        if tool == "Align" and len(h.selection) < 2:
            return "Select at least two objects. Select the reference last."
        if tool == "Sample existing" and len(h.selection) != 1:
            return "Select a single placement to sample."
        for k in h.selection:
            o = h.scene[k]
            if o.get("kind", "prop") not in KIND.values():
                return k + " · protected object"
            if o.get("kind") == "lamp" and not h.regions:
                return "Map lamps require a City."
    return ""


def align(poses, primary, mode):
    ref = poses[primary]
    result = deepcopy(poses)
    if mode == "Match heading":
        if any(o.get("kind") == "lamp" for o in poses.values()):
            raise ValueError("A lamp has no heading")
        for o in result.values():
            o["yaw"] = ref["yaw"]
    elif mode.startswith("Space "):
        axis = mode[-1].lower()
        order = sorted(poses, key=lambda k:(poses[k][axis], k))
        if len(order) < 3:
            raise ValueError("Space requires at least three origins")
        if primary not in (order[0], order[-1]):
            raise ValueError("Select an end origin last to keep both ends fixed")
        lo, hi = (poses[k][axis] for k in (order[0], order[-1]))
        for i, key in enumerate(order):
            result[key][axis] = nearest(lo + (hi-lo)*i/(len(order)-1))
    else:
        for o in result.values():
            for axis in mode.split()[-1].lower():
                o[axis] = ref[axis]
    return result


def startup(script, actors):
    lines = script.splitlines(keepends=True)
    for i, line in enumerate(lines):
        if statement(line) == ["start"]:
            eol = "\r\n" if line.endswith("\r\n") else "\n"
            if not line.endswith("\n"):
                lines[i] += eol
            lines[i+1:i+1] = ["  Appear "+key+eol for key in actors]
            return "".join(lines)
    raise ValueError("Add a Startup section before deploying actors")


@dataclass
class Proposal:
    tool: str
    rows: dict
    deployments: tuple
    area: str
    detail: str

    def candidate(self, h):
        p = deepcopy(h.p)
        for key, o in self.rows.items():
            check_source(h, o)
            if self.tool == "Align":
                fields = {a:o[a] for a in (*"xyz", "yaw") if o[a] != h.scene[key][a]}
                if fields:
                    h.edit_object(p, key, fields)
            else:
                collection = {"prop":"props", "lamp":"lamps"}.get(o.get("kind", "prop"), "objects")
                p.setdefault(collection, {})[key] = dict(o)
        if self.deployments:
            if h.script.document().isModified():
                raise ValueError("Apply the pending script draft first. Nothing deployed.")
            p["script"] = startup(p["script"], self.deployments)
        if p == h.p:
            raise ValueError("No change")
        validate(p)
        if len(json.dumps(p, indent=2, ensure_ascii=False).encode())+1 > 8*1024*1024:
            raise ValueError("Project exceeds 8 MiB")
        if p["logic"] == "original" and len(h.k.records)+len(p["objects"].keys()-h.k.entities.keys()) > 4096:
            raise ValueError("Too many original mission records")
        linked_assets(p, terrain_cache=h.rapid.terrain)
        return p

    def summary(self):
        return "\n".join(f"{key}  {xyz(o)}  heading {o['yaw']}" for key, o in self.rows.items())


def propose(h, tool, source, pos, count=1, turn=0, mode=MODES[0]):
    why = reason(h, tool)
    if why:
        raise ValueError(why)
    detail = ""
    if tool == "Align":
        poses = {k:h.scene[k] for k in h.selection}
        rows = align(poses, h.selected, mode)
        if rows == poses:
            raise ValueError("No change")
        detail = f"{mode} · fixed {h.selected}"
    else:
        if not 1 <= count <= 4096 or count*(len(h.selection) if tool == COPY else 1) > 4096:
            raise ValueError("Use 1…4,096 fresh placements per batch")
        used = set(h.scene) | set(h.k.entities) | set(h.p["objects"])
        rows = {}
        index = 0
        def add(prefix, obj):
            nonlocal index
            index += 1
            while prefix+str(index) in used:
                index += 1
            key = prefix+str(index)
            obj["name"] = obj.get("name") or key
            rows[key] = obj
        if tool == COPY:
            if not any(pos):
                raise ValueError("Choose a non-zero displacement")
            if turn and any(h.scene[k].get("kind") == "lamp" for k in h.selection):
                raise ValueError("Set heading step to zero for lamps")
            for i in range(1, count+1):
                for key in h.selection:
                    o = h.scene[key]
                    coords = {a:o[a]+i*d for a,d in zip("xyz",pos)}
                    add("copy", dict(defaults(o), **coords, yaw=(o["yaw"]+turn*i)%65536,
                                     name=o["name"][:95]+" copy"))
            detail = f"{count} × {len(h.selection)} · gap {pos} · turn {turn:+}"
        else:
            if tool == "Scenery" and not source.get("asset"):
                raise ValueError("Choose a scenery source")
            if tool == "Actor" and "template" not in source:
                raise ValueError("Choose an actor template")
            o = dict(source, **dict(zip("xyz", pos)))
            if tool != "Scenery":
                o["kind"] = KIND[tool]
            add(KIND[tool], o)
        detail += (" · " if detail else "") + f"{len(rows)} fresh ID" + ("s" if len(rows)>1 else "")
    areas = set()
    actors = []
    for key, o in rows.items():
        try:
            areas.add(destination(h, xyz(o)))
            if o.get("kind") == "lamp":
                (x,z),y = lamp_pose(h,o)
                if len(rows)==1:
                    detail += f" · packed local XYZ {(x,y,z)}"
        except ValueError as exc:
            raise ValueError(f"{key} · {exc}") from None
        if o.get("kind") == "actor" and tool != "Align" and h.p["logic"] == "custom":
            actors.append(key)
    if actors and h.script.document().isModified():
        raise ValueError("Apply the pending script draft first. Nothing deployed.")
    return Proposal(tool, rows, tuple(actors), ", ".join(sorted(areas)), detail)

