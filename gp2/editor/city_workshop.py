"""Exact, document-independent transforms and oriented seam data for City tools."""
from functools import lru_cache
from hashlib import sha256
import json

from block_checks import compare
from block_library import edges, opposite, SIDES
from block_link import pack_light
from construction import expand, neighbour, occupied, position, recipe, roads
from world_assets import rotate


def revision(p):
    # Preserve order because resource allocation follows insertion order.
    return sha256(json.dumps(p, separators=(",", ":"), allow_nan=False).encode()).hexdigest()[:16]


def frame(p, key):
    reg, col, row = position(p, key)
    d = p["districts"][reg]
    _, turn, level = p["cells"].get(key, (0, 0, 0))
    return (d["x"]+col*131072+65536, level*2048,
            d["z"]+(d["rows"]-1-row)*131072+65536, turn*16384)


def world(origin, pose):
    x, y, z, angle = origin
    dx, dz = rotate(pose[0], pose[2], angle)
    return x+dx, y+pose[1], z+dz, (pose[3]+angle) % 65536


def part_delta(records, paths, origin, delta, axes):
    """Translate in the owner's frame, block frame or world. Never move a subset."""
    if not paths:
        raise ValueError("Select one or more parts or lights")
    changes, previews = {}, []
    x, y, z, turn = delta
    for path in paths:
        v = records[path]
        if v["kind"] not in ("part", "light"):
            raise ValueError(path+" · select model parts or lights only")
        parents = [path]
        if not path.startswith("add/"):
            owner = path.rsplit("/", 2)[0]
            parents.append(owner)
            if owner.startswith("f/"):
                parents.append("m/"+owner.split("/")[1])
        for name in parents:
            if records[name].get("locked") or records[name].get("hidden"):
                raise ValueError(name+" · locked or hidden")
        old = world(origin, v["pose"])
        parent = (v["pose"][3]-v.get("yaw", 0)) % 65536
        basis = {"Parent":parent+origin[3], "Block":origin[3], "World":0}[axes]
        dx, dz = rotate(x, z, basis-parent-origin[3])
        patch = dict(x=v["x"]+dx, y=v["y"]+y, z=v["z"]+dz)
        if any(abs(n)>8388607 for n in patch.values()):
            raise ValueError(path+" · outside native coordinates")
        if v["kind"] == "light":
            if turn:
                raise ValueError(path+" · a radial light has no heading")
            pack_light({**v, **patch})
        else:
            patch["yaw"] = (v["yaw"]+turn) % 65536
        wx, wz = rotate(x, z, basis)
        new = old[0]+wx, old[1]+y, old[2]+wz, (old[3]+turn) % 65536
        previews.append((path, old, new, basis))
        changes[path] = {k:n for k,n in patch.items() if v[k] != n}
    return changes, previews


def matching_owners(records, path):
    item = records[path]
    if item["kind"] not in ("part", "light"):
        raise ValueError("Select a model part or light")
    peers = [(k,v) for k,v in records.items() if not v.get("hidden") and v["kind"]==item["kind"]]
    coincident = sorted(k for k,v in peers if v["pose"][:3]==item["pose"][:3])
    if len(coincident)>1 or "source" not in item:
        return coincident
    return sorted(k for k,v in peers if v.get("source")==item["source"])


def heights(square, level):
    a, r, h, b, t, y = square
    return int((h+level)*2048), int((y+level)*2048) if b else None


def seam(p, key, side, design=None, pose=None):
    """Display both edges in the selected cell's clockwise order, with absolute Y."""
    design = design or recipe(p, key)
    turn, level = pose if pose is not None else p["cells"].get(key, (0,0,0))[1:]
    local = (side-turn) % 4
    a = edges(roads(expand(design)))[local]
    try:
        other = neighbour(p, key, side)
    except ValueError:
        other = None
    b = None
    message = "Dome boundary · check gate independently" if not other else "Empty neighbour"
    bad = []
    if other and occupied(p, other):
        _, t, h = p["cells"].get(other, (0,0,0))
        b = edges(roads(expand(recipe(p, other))))[(side+2-t) % 4]
        message, bad = compare(a, b, h-level)
    right = opposite(b)[0] if b else [None]*8
    rows = []
    for i, (left, partner) in enumerate(zip(a[0], right), 1):
        first = heights(left, level)
        second = heights(partner, h) if partner else None
        flags = []
        if i in bad:
            flags.append("Lane ends")
        if second:
            if first[0] != second[0]:
                flags.append("Floor step")
            if first[1] != second[1]:
                flags.append("Deck changes")
            if left[:2] != partner[:2] or left[3:5] != partner[3:5]:
                flags.append("Pavement changes")
        rows.append((i, first, second, flags))
    note = design["patches"].get("closure/"+SIDES[local], {}).get("reason", "")
    return other, message, rows, note


def edge_filter(anchors, index, match):
    """Compare absolute lane heights and floor/deck profiles, including empty lanes."""
    # Many distinct library owners share the same immutable boundary.
    # Cache only within this filter so mode and target cannot leak across searches.
    @lru_cache(maxsize=256)
    def profile(edge, level):
        floor, lanes = edge
        return (tuple(heights(f,level) for f in floor) if match!="Lanes" else (),
                tuple((i,d,h+level) for i,d,h in lanes) if match!="Floors" else ())
    required = []
    for ref, side, rot, base, edited in anchors:
        source = (edited or index.rows[ref][-1])[(side-rot)%4]
        required.append((side+2,profile(opposite(source),base)))
    def fits(sides, turn, level):
        return all(profile(sides[(side-turn)%4],level)==expected for side,expected in required)
    return fits
