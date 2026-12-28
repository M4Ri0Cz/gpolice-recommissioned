"""Placement is a constraint on one presented City triangle, never a collision query."""
from dataclasses import dataclass
import math

import numpy as np

from perspective import UNIT, block_centre, lit_block
from precision import nearest
from surface_pick import require
from terrain import view_cell, location


@dataclass(frozen=True)
class Support:
    hit: object
    corners: tuple
    base: tuple
    point: tuple
    offset: int
    pixel: tuple


def unavailable(h):
    if h.p.get("environment") != "City" or h.p["version"] not in (2, 3):
        return "Visible surface requires a v2 or v3 City · use Plane Y"
    if h.tool == "Lamp" and h.p["version"] != 3:
        return "Classic lamps round on export · use Plane Y"
    if h.tool not in ("Scenery", "Waypoint", "Actor", "Lamp"):
        return "Use Plane Y for groups, gaps and measurements"
    return ""


def triangle(host, hit):
    """Repeat the colour draw's quarter turn and cell translation on its actual mesh."""
    b = hit.batch
    require(b.kind == "block", "Aim at City terrain, road or roof · objects cannot support placement")
    require(not b.locked and not host.locked["Terrain"] and host.visible["Terrain"],
            "Show and unlock Terrain first")
    region, j = map(int, b.owner.split("/"))
    require(region == host.region_id, "Region changed · aim again")
    _, turn, level, detail = view_cell(host, j)
    if b.owner in host.p.get("blocks", {}):
        from block_link import preview
        recipe = host.p["blocks"][b.owner]["recipe"]
        require(isinstance(detail, str) and preview(detail) is b.library,
                "Missing block preview · repair the recipe first")
        require(not any(p.get("locked") or p.get("hidden") for p in recipe["patches"].values()),
                "Cell has hidden or locked parts · check Contents")
    require(turn == b.mesh[2], "Block turned · aim again")
    rows = lit_block(b.library, b.mesh)[b.material]
    require(len(rows) == 3*b.count and 0 <= hit.triangle < b.count, "Missing triangle · aim again")
    i = hit.triangle*3
    vertices = rows[i:i+3, :3].astype(float)*UNIT
    for _ in range(turn % 4):
        vertices[:, [0, 2]] = vertices[:, [2, 0]] * [1, -1]
    cx, cz = block_centre(host.region(), j)
    return vertices + [cx, level*2048, cz]


def support(host, frame, hit, offset, read):
    """Use exact triangle height at the saved horizontal coordinates, including Free."""
    why = unavailable(host)
    require(not why, why)
    require(abs(offset) <= 8388607, "Use a signed Y offset within ±8,388,607 units")
    verts = triangle(host, hit)
    a, b, c = verts
    normal = np.cross(b-a, c-a)
    require(normal[1] > 0 and normal[1] >= math.hypot(normal[0], normal[2]),
            "Wall, underside or steep slope · aim at a top face within 45° of level")
    eye = host.perspective.eye*UNIT
    require(np.dot(eye-a, normal) > 0, "Back of a face · view its top from above")
    edge = "Snap crosses an edge or seam · aim farther inside or use Free"

    def height(x, z):
        # Strict interior. A shared edge cannot define a unique support.
        u, v = np.linalg.solve(np.array([[b[0]-a[0], c[0]-a[0]], [b[2]-a[2], c[2]-a[2]]]),
                               [x-a[0], z-a[2]])
        require(min(u, v, 1-u-v) > 1e-7, edge)
        return float(a[1]+u*(b[1]-a[1])+v*(c[1]-a[1]))

    x, y, z = hit.xyz
    require(abs(height(x, z)-y) < 96, "Uncertain depth · move closer")
    step = host.snap or 1
    x, z = (round(n/step)*step for n in (x, z))
    y = height(x, z)
    require(location(host.regions, x, z) == tuple(map(int, hit.batch.owner.split("/"))), edge)
    # A second sample also excludes cutouts and objects covering the snapped
    # position. Measure this on the support, before the deliberate offset.
    u, v, d, w = frame.matrix @ [x/UNIT, y/UNIT, z/UNIT, 1]
    require(w > 0 and abs(d) < w, "Snapped point clipped · use Free or move closer")
    l, bottom, width, height_px = frame.viewport
    pixel = math.floor(l+(u/w+1)*width/2), math.floor(bottom+(v/w+1)*height_px/2)
    require(l <= pixel[0] < l+width and bottom <= pixel[1] < bottom+height_px, edge)
    if pixel != hit.pixel:
        other = read(frame, pixel)
        require(other.serial == hit.serial and other.tick == hit.tick and other.pixel == pixel
                and other.batch is hit.batch and other.draw == hit.draw and other.triangle == hit.triangle,
                "Snapped point obscured or on another face · use Free")
    point = (x, nearest(y)+offset, z)
    require(abs(point[1]) <= 8388607, "Final Y outside native range · reduce the offset")
    return Support(hit, tuple(map(tuple, verts)), (x, y, z), point, offset, pixel)
