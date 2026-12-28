"""Resolve framing geometry from the same meshes, cell poses and sectors as the views."""

from functools import lru_cache
from itertools import product
import struct

import numpy as np

from elevation import shape_for, mesh_edges
from media import CELL
from navigation import UNIT, frame_distance
from orbital import layout, sector_at
from perspective import batches, block_centre, block_contents
from preview_graphics import view_rect, projection, flight_range, furthest_footprint, flight_far_plane
from space_assets import rotation
from terrain import view_cell, display_cell
from world_assets import rotate


def corners(low, high):
    return np.array(list(product(*zip(low, high))), dtype=float)


def xyz(obj):
    return np.array([obj[a] for a in "xyz"], dtype=float)


@lru_cache(maxsize=1024)
def local_box(kit, rid, compound=False):
    if compound:
        vertices = mesh_edges(kit, rid, True).reshape(-1, 3)
    else:
        rows = [v[:, :3] for v in batches(kit, rid).values() if len(v)]
        vertices = np.concatenate(rows)*UNIT if rows else ()
    if not len(vertices):
        return np.zeros((1, 3))
    return corners(vertices.min(axis=0), vertices.max(axis=0))


def shape_box(kit, rid, pos, yaw, compound=False, pitch=0, roll=0):
    points = local_box(kit, rid, compound)
    if compound:
        axes = np.array(rotation(yaw, pitch, roll)).reshape(3, 3)/UNIT
        return points @ axes + pos
    points = points.copy()
    points[:, 0], points[:, 2] = rotate(points[:, 0], points[:, 2], yaw)
    return points + pos


def object_box(h, o):
    pos = xyz(o)
    try:
        if o.get("kind") == "player" and h.p["version"] >= 2:
            from custom_maps import VEHICLES
            from media import kit
            lib = kit("gp2", VEHICLES[h.p["vehicle"]])
            shape = shape_for(lib, dict(o, template=lib.player))
        else:
            shape = shape_for(h.k, o)
        if shape:
            return shape_box(*shape, pos, o["yaw"], o.get("kind") == "compound",
                             o.get("pitch", 0), o.get("roll", 0))
    except (KeyError, IndexError, ValueError, struct.error, OSError):
        # A missing donor still has a selectable origin.
        pass
    return pos[None, :]


def cell_boxes(h, key, parts=None):
    area, index = map(int, key.split("/"))
    if area != h.region_id or not 0 <= index < h.region().columns*h.region().rows:
        return
    x, z = block_centre(h.region(), index)
    tile, turn, level, detail = view_cell(h, index)
    angle = turn * 16384
    base = level * 2048
    if parts is not None:
        from block_library import library
        ui = h.construction
        angle, base = ui.turn.currentIndex()*16384, ui.height.value()*2048
        for key in parts:
            row = ui.records.get(key)
            if not row or row.get("hidden") or row.get("locked"):
                continue
            dx, y, dz, yaw = row["pose"]
            dx, dz = rotate(dx, dz, angle)
            point = np.array((x+dx, base+y, z+dz))
            if row["kind"] == "part":
                name, rid = row["source"].split("/")
                yield shape_box(library(name), int(rid), point, yaw+angle)
            else:
                yield point[None, :]
        return
    # Include the entire footprint, even on an empty tile or an overhanging bridge.
    yield corners((x-CELL/2, base, z-CELL/2), (x+CELL/2, base, z+CELL/2))
    lib, tile, local = display_cell(h.k, tile, detail)
    stamps, lamps, _ = block_contents(lib, tile, local)
    for rid, (u, y, v, yaw) in stamps:
        dx, dz = rotate(u-CELL/2, v-CELL/2, angle)
        yield shape_box(lib, rid, (x+dx, base+y, z+dz), angle+yaw)
    for u, y, v, *_ in lamps:
        dx, dz = rotate(u-CELL/2, v-CELL/2, angle)
        yield np.array([[x+dx, base+y, z+dz]])


def selection(h):
    if h.scope == "Objects":
        return [object_box(h, h.scene[k]) for k in h.selection if k in h.scene
                and h.shown(h.scene[k]) and not h.locked[h.layer(h.scene[k])]]
    ui = h.construction
    if not ui or not ui.key or h.locked["Terrain"] or not h.visible["Terrain"]:
        return []
    if h.scope == "Contents":
        return list(cell_boxes(h, ui.key, ui.selected()))
    return [box for key in ui.keys for box in cell_boxes(h, key)]


def area_box(h):
    r = h.region()
    if r:
        return corners((r.x, 0, r.z), (r.x+r.columns*CELL, r.ceiling, r.z+r.rows*CELL))
    point = dict(zip("xyz", h.perspective.eye*UNIT))
    rows = layout(h.k, h.p)
    index = sector_at(h.k, point, h.p)
    if rows:
        row = rows[index if index is not None else 0]
        radius = h.elevations["front"].radius(row)
        return corners(xyz(row)-radius, xyz(row)+radius)
    return np.array([xyz(o) for o in h.scene.values()])


def limits(h):
    if not h.region():
        return 20000000/UNIT, 20000000/UNIT
    if h.flight_fog.get_active():
        fade, black, _ = flight_range(h.graphics, h.k.game == "gp1", h.p["version"] >= 2, h.region())
        footprint = furthest_footprint(h.graphics, h.region())
        return flight_far_plane(black, footprint, h.k.game == "gp1")/UNIT, fade/UNIT
    return 56., 20.


def fit(h, points):
    """World centre, native extents, sphere radius and eye distance in preview units."""
    lo, hi = points.min(axis=0), points.max(axis=0)
    centre = (lo+hi)/2
    radius = np.linalg.norm(points-centre, axis=1).max()/UNIT
    if radius < 1e-8:
        radius = 2*(h.snap or 2048)/UNIT
    v = h.perspective
    _, _, width, height = view_rect(h.graphics, max(1, v.width()), max(1, v.height()))
    cot = projection(h.graphics, bool(h.region()), h.k.game == "gp1")
    distance = frame_distance(radius, cot, width, height)
    return centre, hi-lo, radius, distance
