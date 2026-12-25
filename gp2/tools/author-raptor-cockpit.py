#!/usr/bin/env python3
"""Author the Raptor cockpit completion for wide screens and wide fields of view.

Maintenance tool (27 November 2026). It reads the PAL disc and writes
assets/cockpit/raptor-completion.json. The mission importer
(native/mission/cockpit_assets.py) converts the JSON into cockpit-completion.bin.
See docs/COCKPIT.md#the-raptor-completion-27-november-2026.

The PAL Raptor cockpit, SHP 3494, is a dashboard with two swept wings whose
pointed tips end beside the pilot. On wide screens and at wider FOVs the wings
end in mid-air, the hangar floor shows under and beside them, and nothing frames
the view. The Raptor's head (exterior SHP 3483) is an enclosed pod with a forward
window that narrows upward, side walls in line with the wing tips, and armour
around a rotary cannon and a missile rack. The completion adds, in SHP 3494's
own basis (so it bobs and banks with the head and shares CockpitLight):

  rail      a sill from each wing tip back past the pilot, starting inside the
            window pillar's foot;
  pillar    a window pillar from each tip, leaning inward as the head's window
            does, leaving through the top of the screen; and an upper side rail
            from each pillar back over the pilot's shoulder;
  backdrop  the pod's floor, a front wall under the dashboard, side walls under
            the sills tiled with the dashboard's own panel texture 3509, and a
            skirt from each wing's outer edge to the wall. Drawn before SHP 3494
            without depth, so it only fills what the PAL dashboard leaves open.

Every added piece passes beside the pilot or above the view, so it leaves the
screen through an edge at every aspect ratio. The cannon and missile rack are
left out: seen from the seat they filled one side of a 32:9 picture.

Checks before writing: the wing-edge vertices the joins use must exist in SHP
3494 on the disc. --check verifies the committed file is reproducible.
"""
import argparse
import importlib.util
import json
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

spec = importlib.util.spec_from_file_location("corsair_tool", ROOT / "tools/author-corsair-cockpit.py")
corsair_tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(corsair_tool)
bezier, sweep = corsair_tool.bezier, corsair_tool.sweep

OUTPUT = ROOT / "assets/cockpit/raptor-completion.json"
GROUP = 8198                        # Story 14 Testing Ground; every Raptor mission carries SHP 3494
COCKPIT = 3494
# render.cpp: glTranslated(0, 130 - min(800, head height / 2), 2800), then the
# head's bank about z. Authored at rest with the translation (0, 400, 2800), which
# a private Story 14 capture matched (head height -540); SHP 3494 space is eye
# space minus this offset, and the additions follow the head's bob and bank.
OFFSET = np.array([0.0, 400.0, 2800.0])
# The wing's outer top edge, front to tip (eye space at rest).
EDGE = [(2383, -3615, 8752), (2823, -3341, 8184), (3541, -2895, 7255), (4026, -2042, 5775), (4196, -1051, 3960)]
WALL_X = 4500
FLOOR_Y = -9000


def to_model(p):
    return [round(float(c), 2) for c in np.asarray(p, float) - OFFSET]


def mapped_mean(disc, texture):
    """Mean colour of the texels SHP 3494's faces map from this texture."""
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


def check_edge(disc):
    data = disc.resource(GROUP, COCKPIT)
    vertices = [np.array(v) + OFFSET for v in wa.full_vertices(data)]
    for target in EDGE:
        if min(np.linalg.norm(v - target) for v in vertices) > 3:
            raise SystemExit(f"SHP {COCKPIT} has no vertex at eye position {target}")


def box(centre, w, h, depth=0.0):
    c = np.asarray(centre, float)
    return [c + (-w, h, -depth), c + (w, h, -depth), c + (w, -h, depth), c + (-w, -h, depth)]


def author(disc):
    check_edge(disc)
    wing = mapped_mean(disc, 3510)
    shelf = [int(v * 0.7) for v in wing]
    upper = [int(v * 0.75) for v in wing]
    panel = mapped_mean(disc, 3509)
    floor = [int(v * 0.5) for v in panel]
    bulkhead = [int(v * 0.65) for v in panel]
    wall_tint = [158, 158, 168]
    edge = [np.array(e, float) for e in EDGE]
    tip = edge[-1]
    faces = []

    def face(part, name, points, rgb, mirror=False, texture=None, uv=None):
        pts = [np.asarray(p, float) * (np.array([-1, 1, 1]) if mirror else 1) for p in points]
        if mirror:
            pts, uv = pts[::-1], (uv[::-1] if uv else uv)
        entry = {"part": part, "name": name + (" (left)" if mirror else " (right)"),
                 "vertices": [to_model(p) for p in pts], "rgb": rgb}
        if texture is not None:
            entry.update(texture=texture, uv=[c for pair in uv for c in pair], uv_mode="repeat")
        faces.append(entry)

    def tube(part, name, rings, rgb, mirror):
        for i in range(len(rings) - 1):
            for k in range(4):
                face(part, f"{name} {i} side {k}",
                     [rings[i][k], rings[i][(k + 1) % 4], rings[i + 1][(k + 1) % 4], rings[i + 1][k]], rgb, mirror)

    # Backdrop, in draw order: floor, front wall, then per side the wall and the skirt.
    face("backdrop", "pod floor", [(-WALL_X, FLOOR_Y, -6000), (WALL_X, FLOOR_Y, -6000),
                                   (WALL_X, FLOOR_Y, 12000), (-WALL_X, FLOOR_Y, 12000)], floor)
    face("backdrop", "front wall under the dashboard", [(-WALL_X, FLOOR_Y, 11000), (WALL_X, FLOOR_Y, 11000),
                                                        (WALL_X, -4300, 11000), (-WALL_X, -4300, 11000)], bulkhead)
    for mirror in (False, True):
        top = [(4750, -1800, -6000), (WALL_X, -1300, tip[2])] + \
              [(WALL_X, e[1] - 250, e[2]) for e in edge[::-1][1:]] + [(WALL_X, -4300, 11000)]
        for i, (a, b) in enumerate(zip(top, top[1:])):
            quad = [a, b, (b[0], FLOOR_Y, b[2]), (a[0], FLOOR_Y, a[2])]
            face("backdrop", f"side wall {i}", quad, wall_tint, mirror, 3509,
                 [(p[2] / 3200, -p[1] / 3200) for p in quad])
        for i, (a, b) in enumerate(zip(edge[::-1], edge[::-1][1:])):
            face("backdrop", f"wing skirt {i}", [a, b, (WALL_X, b[1] - 250, b[2]), (WALL_X, a[1] - 250, a[2])],
                 shelf, mirror)
    for mirror in (False, True):
        # The sill starts inside the pillar's foot, so neither shows an open end, and
        # leaves the wing's own edge untouched (the PlayStation view is unchanged there).
        start = tip + (120, -200, -100)
        rail = bezier(start, start + (150, -250, -1800), np.array([4750, -1650, -1500]),
                      np.array([4900, -1750, -6000]), 16)
        tube("frame", "sill", sweep(rail, box(rail[0], 110, 90)), wing, mirror)
        base = tip + (120, -450, -100)
        top = np.array([3350, 9000, 8300.0])
        pillar = bezier(base, base + (0, 2100, 500), top - (-200, 2500, 800), top, 18)
        tube("frame", "window pillar", sweep(pillar, box(pillar[0], 170, 0, 200)), wing, mirror)
        a = pillar[10]
        side = bezier(a, a + (500, 200, -2000), np.array([5300, 4900, -500]), np.array([5400, 5000, -5000]), 14)
        tube("frame", "upper side rail", sweep(side, box(side[0], 160, 140)), upper, mirror)
    return faces, {"wing 3510": wing, "panel 3509": panel}


def build(cue):
    disc = MissionDisc(cue)
    faces, colours = author(disc)
    return {
        "format": "WOJ Raptor cockpit completion 1",
        "about": "Authored 27 November 2026 for the user (Weapons of Justice). Completes the PAL Raptor "
                 "cockpit SHP 3494 for wide screens and wide fields of view. Generated by "
                 "tools/author-raptor-cockpit.py; see docs/COCKPIT.md.",
        "cockpit": COCKPIT,
        "coordinates": "SHP 3494 model space; render.cpp translates by (0, 130 - min(800, height/2), 2800) "
                       "and rotates by the head's bank; authored at rest with (0, 400, 2800)",
        "eye": to_model((0, 0, 0)),
        "draw_order": ["backdrop (no depth, listed order)", "clear depth", "SHP 3494", "frame"],
        "colour_sources": {"frame": "mapped texels of PAL texture 3510", "walls": "PAL texture 3509, tiled",
                           "floor and front wall": "mapped texels of 3509, darkened", "values": colours},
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
