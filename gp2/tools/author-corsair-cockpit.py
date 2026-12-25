#!/usr/bin/env python3
"""Author the Corsair cockpit completion for wide screens and wide fields of view.

Maintenance tool (27 November 2026). It reads the PAL disc and writes
assets/cockpit/corsair-completion.json. The game never runs this tool; the
mission importer (native/mission/cockpit_assets.py) converts the JSON into
cockpit-completion.bin. See docs/COCKPIT.md#the-corsair-completion-27-november-2026.

The PAL Corsair cockpit, SHP 3851, was modelled for the PAL 4:3 view. At wider
fields of view or on wide screens its overhead arch and dashboard coaming end in
mid-air, and space shows beneath the console. The completion adds, in SHP
3851's own basis (so it shares the cockpit transform and CockpitLight):

  hoop      the overhead arch continued down and back beside the pilot, with the
            arch's own four-vertex section and its segment joints;
  rail      the dashboard coaming continued back past the pilot's shoulders as
            the canopy sill, with the coaming's own section;
  backdrop  a footwell floor, front and side walls, a curtain under the
            coaming, side shelves and two vent panels (PAL vent texture 3873).
            Drawn before SHP 3851 without depth, so it only fills pixels the PAL
            cockpit leaves empty;
  hull      a description of the exterior SHP 953 seen from the pilot's eye
            (scale, eye, omitted canopy glass). The importer reads SHP 953 from
            the mission on the disc; no disc geometry is stored in the JSON.

Every added piece passes beside or behind the pilot, so on any aspect ratio it
leaves the screen through a side or bottom edge instead of ending in view.

Checks before writing: the arch end and coaming end sections used for the joins
must exist, vertex for vertex, in SHP 3851 on the disc; every Corsair mission
group must carry the same SHP 953. --check verifies the committed file is
reproducible.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "native/mission"))
from pal_disc import DEFAULT_CUE  # noqa: E402
from disc_assets import MissionDisc  # noqa: E402
from presentation_assets import decode_texture  # noqa: E402
import world_assets as wa  # noqa: E402

OUTPUT = ROOT / "assets/cockpit/corsair-completion.json"
GROUP = 8726                       # Story 25 Low Orbit; every Corsair mission carries SHP 3851 and 953
CORSAIR_GROUPS = (8726, 9037, 9039, 9043, 9280, 9282, 9908, 9909)
COCKPIT, EXTERIOR = 3851, 953
# render.cpp: the Corsair cockpit is translated by (0,1820,16850) in eye space and
# pitched by 400 PSX angle units (GP3DSP 800c2294).
OFFSET = (0.0, 1820.0, 16850.0)
PITCH = 400 * 2 * math.pi / 65536
# The exterior seen from the pilot's seat: SHP 953 scaled by 16 about this point in
# its own units (canopy mid-height, just behind the canopy crossbar). Chosen
# by eye on 27 November 2026 so the pod shoulders meet the canopy sill.
HULL = {"shape": EXTERIOR, "scale": 16, "eye": [0, 1100, 900], "omit_materials": [961]}


def to_eye(p):
    x, y, z = p
    c, s = math.cos(PITCH), math.sin(PITCH)
    return np.array([x, y * c - z * s + OFFSET[1], y * s + z * c + OFFSET[2]])


def to_model(p):
    x, y, z = p
    y, z = y - OFFSET[1], z - OFFSET[2]
    c, s = math.cos(PITCH), math.sin(PITCH)
    return [x, y * c + z * s, -y * s + z * c]


def bezier(p0, p1, p2, p3, n):
    t = np.linspace(0, 1, n)[:, None]
    return (1 - t) ** 3 * p0 + 3 * (1 - t) ** 2 * t * p1 + 3 * (1 - t) * t * t * p2 + t ** 3 * p3


def sweep(path, section):
    """Carry a cross-section (absolute at path[0]) along path by parallel transport."""
    path = np.asarray(path, float)
    offsets = np.asarray(section, float) - path[0]
    rings = [path[0] + offsets]
    previous = path[1] - path[0]
    previous /= np.linalg.norm(previous)
    for i in range(1, len(path)):
        tangent = path[min(i + 1, len(path) - 1)] - path[i - 1]
        tangent /= np.linalg.norm(tangent)
        axis = np.cross(previous, tangent)
        s, c = np.linalg.norm(axis), previous @ tangent
        if s > 1e-9:
            axis /= s
            a = math.atan2(s, c)
            k = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
            offsets = offsets @ (np.eye(3) + math.sin(a) * k + (1 - math.cos(a)) * k @ k).T
        previous = tangent
        rings.append(path[i] + offsets)
    return rings


def mean_texel(disc, texture):
    """Mean colour of the texels SHP 3851's faces actually map from this texture
    (the whole texture when no face uses it)."""
    w, h, rgba = decode_texture(disc, texture, GROUP)
    image = np.frombuffer(rgba, np.uint8).reshape(h, w, 4)
    data = disc.resource(GROUP, COCKPIT)
    used = np.zeros((h, w), bool)
    gy, gx = np.mgrid[0:h, 0:w] + 0.5
    for p, kind, indices in wa.polygons(data, set(disc.relocations(GROUP, COCKPIT))):
        if kind not in (2, 6) or wa.u32(data, p + 4) != texture:
            continue
        uv = [(data[p + 12 + 2 * i], data[p + 13 + 2 * i]) for i in range(len(indices))]
        for tri in ((0, 1, 2), (0, 2, 3))[:len(uv) - 2]:
            (ax, ay), (bx, by), (cx, cy) = (uv[i] for i in tri)
            den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
            if not den:
                continue
            w0 = ((by - cy) * (gx - cx) + (cx - bx) * (gy - cy)) / den
            w1 = ((cy - ay) * (gx - cx) + (ax - cx) * (gy - cy)) / den
            used |= (w0 >= -0.01) & (w1 >= -0.01) & (1 - w0 - w1 >= -0.01)
    px = image[used & (image[..., 3] > 0)] if used.any() else image.reshape(-1, 4)
    return [int(round(v)) for v in px[:, :3].mean(0)]


def cockpit_vertices(disc):
    data = disc.resource(GROUP, COCKPIT)
    return [tuple(v) for v in wa.full_vertices(data)]


def find_section(vertices, eye_points, tolerance=2.0):
    """Model-space SHP vertices whose eye-space positions match eye_points."""
    found = []
    for target in eye_points:
        best = min(vertices, key=lambda v: np.linalg.norm(to_eye(v) - target))
        if np.linalg.norm(to_eye(best) - target) > tolerance:
            raise SystemExit(f"SHP {COCKPIT} has no vertex at eye position {target.tolist()}")
        found.append(best)
    return found


def author(disc):
    vertices = cockpit_vertices(disc)
    # Right-hand arch end ring and the ring before it (eye space, from SHP 3851).
    arch_end = find_section(vertices, [np.array(p, float) for p in
                                       ((12281, 4990, 16972), (12281, 4701, 16961), (12281, 4410, 17395), (12281, 4257, 18124))], 3)
    arch_prev = find_section(vertices, [np.array(p, float) for p in
                                        ((9680, 7708, 20688), (9680, 7420, 20677), (9680, 7113, 21119), (9680, 6959, 21871))], 3)
    coaming_end = find_section(vertices, [np.array(p, float) for p in
                                          ((15164, -10261, 24846), (14711, -10487, 24634), (14461, -10920, 24508), (14711, -11838, 24582))], 3)
    coaming_low = [to_eye(v) for v in vertices if to_eye(v)[1] < -11000 and to_eye(v)[1] > -13000
                   and abs(to_eye(v)[0]) <= 15200 and to_eye(v)[2] > 24000]
    arch_end = [to_eye(v) for v in arch_end]
    arch_prev = np.mean([to_eye(v) for v in arch_prev], 0)
    coaming_end = [to_eye(v) for v in coaming_end]

    arch_rgb = mean_texel(disc, 3869)
    coaming_rgb = mean_texel(disc, 3469)
    panel_rgb = mean_texel(disc, 3872)
    wall_rgb = [int(v * 0.55) for v in panel_rgb]
    floor_rgb = [int(v * 0.45) for v in panel_rgb]
    shelf_rgb = [int(v * 0.8) for v in coaming_rgb]

    faces = []

    def face(part, name, points, rgb, texture=None, uv=None, mirror=False):
        pts = [np.asarray(p, float) * (np.array([-1, 1, 1]) if mirror else 1) for p in points]
        if mirror:
            pts = pts[::-1]
            uv = uv[::-1] if uv else uv
        entry = {"part": part, "name": name + (" (left)" if mirror else " (right)"),
                 "vertices": [[round(c, 2) for c in to_model(p)] for p in pts], "rgb": rgb}
        if texture is not None:
            entry["texture"], entry["uv"] = texture, uv
        faces.append(entry)

    for mirror in (False, True):
        # Hoop: the arch's own section, from its end ring, curving down and back into the sill.
        c0 = np.mean(arch_end, 0)
        t0 = c0 - arch_prev
        t0 /= np.linalg.norm(t0)
        c3 = np.array([18200, -11000, 6500.0])
        t3 = np.array([0.10, -0.93, -0.35])
        t3 /= np.linalg.norm(t3)
        path = np.vstack([bezier(c0, c0 + t0 * 9000, c3 - t3 * 9000, c3, 49), c3 + t3 * 12000])
        rings = sweep(path, arch_end)
        for i in range(len(rings) - 1):
            joint = i % 6 == 5   # PAL arch segments are separated by darker joints
            rgb = [int(v * 0.55) for v in arch_rgb] if joint else arch_rgb
            for k in range(4):
                face("hoop", f"canopy hoop {i} side {k}",
                     [rings[i][k], rings[i][(k + 1) % 4], rings[i + 1][(k + 1) % 4], rings[i + 1][k]], rgb, mirror=mirror)
        # Rail: the coaming's own section, from its end, back past the pilot.
        r0 = np.mean(coaming_end, 0)
        rail = bezier(r0, r0 + np.array([600, 120, -6000]), np.array([18800, -10300, 9000]),
                      np.array([19400, -10200, -6000]), 20)
        rings = sweep(rail, coaming_end)
        for i in range(len(rings) - 1):
            for k in range(4):
                face("rail", f"canopy sill {i} side {k}",
                     [rings[i][k], rings[i][(k + 1) % 4], rings[i + 1][(k + 1) % 4], rings[i + 1][k]],
                     coaming_rgb, mirror=mirror)
        # Backdrop, in draw order: floor, front wall, side wall, curtain, shelf, vents.
        if not mirror:
            face("backdrop", "footwell floor", [(-19000, -24000, -6000), (19000, -24000, -6000),
                                                (19000, -24000, 47000), (-19000, -24000, 47000)], floor_rgb)
            face("backdrop", "footwell front wall", [(-19000, -24000, 46000), (19000, -24000, 46000),
                                                     (19000, -14500, 46000), (-19000, -14500, 46000)], wall_rgb)
        face("backdrop", "footwell side wall", [(11200, -12900, -6000), (11200, -12900, 46000),
                                                (11200, -24000, 46000), (11200, -24000, -6000)], wall_rgb, mirror=mirror)
        # Curtain under the coaming: from its lowest rear edge down to the floor.
        low = sorted([p for p in coaming_low if p[0] >= 0], key=lambda p: p[0])
        edge = []
        for p in low:
            if not edge or abs(edge[-1][0] - p[0]) > 1:
                edge.append(p)
            elif p[1] < edge[-1][1]:
                edge[-1] = p
        if edge[0][0] > 1:
            edge.insert(0, np.array([0.0, edge[0][1], edge[0][2]]))
        for a, b in zip(edge, edge[1:]):
            face("backdrop", "coaming curtain", [a, b, (b[0], -24000, b[2]), (a[0], -24000, a[2])], wall_rgb, mirror=mirror)
        for i in range(len(rings) - 1):
            a, b = rings[i][3], rings[i + 1][3]
            face("backdrop", f"side shelf {i}", [a, b, (11200, -12900, b[2]), (11200, -12900, a[2])], shelf_rgb, mirror=mirror)
        for n, (z0, z1) in enumerate(((21500, 15500), (13500, 7500))):
            face("backdrop", f"shelf vent {n}", [(12000, -12350, z0), (16800, -10950, z0 + 300),
                                                 (17200, -10850, z1), (12000, -12350, z1)],
                 [204, 204, 216], texture=3873, uv=[0, 0, 1, 0, 1, 1, 0, 1], mirror=mirror)
    return faces, {"arch": arch_rgb, "coaming": coaming_rgb, "panel 3872": panel_rgb}


def check_exterior(disc):
    digests = {g: hashlib.sha256(disc.resource(g, EXTERIOR)).hexdigest() for g in CORSAIR_GROUPS}
    if len(set(digests.values())) != 1:
        raise SystemExit(f"SHP {EXTERIOR} differs between Corsair missions: {digests}")
    return next(iter(digests.values()))


def build(cue):
    disc = MissionDisc(cue)
    faces, colours = author(disc)
    return {
        "format": "WOJ Corsair cockpit completion 1",
        "about": "Authored 27 November 2026 for the user (Weapons of Justice). Completes the PAL Corsair "
                 "cockpit SHP 3851 for wide screens and wide fields of view. Generated by "
                 "tools/author-corsair-cockpit.py; see docs/COCKPIT.md.",
        "cockpit": COCKPIT,
        "coordinates": "SHP 3851 model space; render.cpp translates by (0,1820,16850) and pitches by 400 units",
        "eye": [round(c, 2) for c in to_model((0, 0, 0))],
        "draw_order": ["hull (no depth, far to near)", "backdrop (no depth, listed order)", "clear depth",
                       "SHP 3851", "hoop and rail"],
        "hull": {**HULL, "sha256": check_exterior(disc)},
        "colour_sources": {"arch": "mean texel of PAL texture 3869", "coaming": "mean texel of PAL texture 3469",
                           "walls and floor": "PAL texture 3872 mean, darkened", "values": colours},
        "faces": faces,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--cue", type=Path, default=DEFAULT_CUE)
    parser.add_argument("--check", action="store_true", help="verify the committed file is reproducible")
    args = parser.parse_args()
    text = json.dumps(build(args.cue), indent=1) + "\n"
    if args.check:
        same = OUTPUT.exists() and OUTPUT.read_text() == text
        print("reproducible" if same else "differs")
        sys.exit(0 if same else 1)
    OUTPUT.write_text(text)
    print(f"wrote {OUTPUT.relative_to(ROOT)} ({len(text)} bytes, {len(json.loads(text)['faces'])} faces)")


if __name__ == "__main__":
    main()
