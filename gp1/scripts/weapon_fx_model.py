#!/usr/bin/env python3
"""Procedural definitions of the remastered weapon-fire meshes (docs/WEAPON-EFFECTS.md).

Pure numpy: no Blender and no game data. scripts/weapon_fx_blender.py turns
these definitions into Blender objects with shape-key animation, saves the
.blend and bakes the game's header from that file; scripts/preview_weapon_fx.py
draws them offline with the game's shading rules.

Every mesh is authored in the units of the original shape it replaces (the
shape's raw vertex times its header scale / 256; for a camera-facing sprite
the raw vertex alone, see SPRITE), with +Z as the original's long axis, so the
game can place it with the original draw's own transform.
The sizes below are measurements of the original shapes; the colour stops are
samples of the original effect textures. No original geometry or pixels are
copied.

Since 13 December 2026 the meshes are deliberately stronger than the original
in places (docs/WEAPON-EFFECTS.md#stronger): a blast flash and a star flare at
the start of an explosion, secondary pops, longer rays, tongues and plume, and
a bright edge on the shock ring. Those parts are separate layers, marked
extra=True, in the original palettes; the layers fitted to the original
frames are unchanged.

Since 15 December 2026 the missiles are stronger in flight as well
(docs/WEAPON-EFFECTS.md#stronger-flight): a wide soft halo and a hot corona on
the engine flame, a halo on each glow left along the path, and on the bolt a
soft aura with a pulse that runs along it and a hot head. All are extra layers
in the palette of the glow they belong to, so the added light is the missile's
own colour.
"""
import numpy as np

TAU = 2 * np.pi
# Half-width of every camera-facing sprite (shape header flag 0x20: GpHazeexp,
# GpGlowmaa, GpFlashx and all explosion frames). Each is a quad of raw +-3323
# and the engine draws it at that size times the transform's scale: the shape's
# own header scale is not applied to it. Measured in game against the original's
# packets (docs/WEAPON-EFFECTS.md#sizes).
SPRITE = 3323.0


# ---------------------------------------------------------------- palettes --
def lut(stops):
    """256 RGB entries from (position, (r, g, b)) stops; position 0 is black."""
    stops = sorted(stops)
    xs = [s[0] for s in stops]
    out = np.zeros((256, 3), np.uint8)
    for c in range(3):
        out[:, c] = np.clip(np.round(np.interp(np.arange(256) / 255.0, xs, [s[1][c] for s in stops])), 0, 255)
    return out


def tracer_stops(samples):
    # The original 16-texel gradient, dark tail to white head, sampled every second texel.
    return [(i * 2 / 15.0, s) for i, s in enumerate(samples)] + [(1.0, (252, 252, 252))]


TRACER_RAMPS = {  # catalogue variant order (scripts/catalog_weapon_fx.py TRACERS)
    'tracer_orange': [(32, 0, 0), (104, 8, 0), (164, 24, 0), (204, 72, 0), (252, 128, 0), (252, 196, 56), (252, 244, 128), (252, 252, 252)],
    'tracer_blue': [(0, 32, 76), (8, 52, 108), (20, 80, 140), (40, 108, 168), (64, 140, 200), (116, 172, 216), (180, 208, 232), (252, 252, 252)],
    'tracer_grey_blue': [(48, 48, 88), (68, 68, 112), (96, 96, 136), (124, 124, 160), (156, 156, 188), (184, 184, 208), (216, 216, 228), (252, 252, 252)],
    'tracer_green': [(4, 84, 0), (32, 116, 12), (68, 148, 32), (112, 184, 56), (160, 208, 92), (200, 224, 136), (236, 240, 188), (252, 252, 252)],
    'tracer_pink_blue': [(48, 16, 80), (92, 36, 108), (136, 56, 128), (164, 84, 132), (192, 116, 140), (216, 152, 160), (236, 200, 196), (252, 252, 252)],
    'tracer_purple_blue': [(28, 4, 88), (56, 24, 120), (92, 56, 148), (136, 100, 176), (168, 140, 200), (192, 172, 216), (220, 208, 232), (252, 252, 252)],
    'tracer_purple': [(40, 0, 68), (64, 12, 96), (92, 32, 120), (120, 60, 148), (152, 96, 176), (184, 136, 204), (220, 180, 228), (252, 252, 252)],
    'tracer_red': [(88, 0, 0), (116, 0, 0), (152, 8, 0), (192, 32, 0), (232, 60, 0), (240, 104, 60), (244, 168, 144), (252, 252, 252)],
}
PALETTE_STOPS = {name: tracer_stops(samples) for name, samples in TRACER_RAMPS.items()}
PALETTE_STOPS.update({
    # Explosion frames: white-yellow core, yellow, orange, red-orange, dark red.
    'fire': [(0, (0, 0, 0)), (0.06, (20, 3, 0)), (0.16, (62, 12, 2)), (0.3, (150, 44, 10)), (0.42, (212, 84, 22)),
             (0.55, (248, 150, 46)), (0.68, (252, 196, 66)), (0.82, (252, 240, 112)), (0.93, (252, 250, 168)), (1, (255, 255, 236))],
    # The three glow palettes below are the original textures' radial profiles:
    # position = 1 - radius, so a 'radial' orb of the billboard's half-width
    # repeats the original falloff, and reaches black at its silhouette.
    # Engine glow (glo01): yellow centre through red to nothing.
    'glow': [(0, (0, 0, 0)), (0.06, (10, 0, 0)), (0.19, (22, 0, 0)), (0.31, (39, 0, 0)), (0.44, (60, 0, 0)), (0.56, (106, 0, 0)),
             (0.69, (147, 22, 10)), (0.81, (184, 94, 39)), (0.94, (227, 185, 85)), (1, (252, 236, 170))],
    # Orange haze (hazeorng): dim, linear.
    'haze': [(0, (0, 0, 0)), (0.06, (12, 2, 0)), (0.19, (33, 8, 0)), (0.31, (48, 8, 0)), (0.44, (62, 14, 0)), (0.56, (77, 29, 0)),
             (0.69, (91, 43, 0)), (0.81, (107, 59, 0)), (0.94, (119, 71, 0)), (1, (126, 76, 4))],
    # Rocket impact flash (flashx): white through cyan-white to blue-grey.
    'flash': [(0, (0, 0, 0)), (0.06, (8, 13, 16)), (0.19, (18, 28, 33)), (0.31, (34, 50, 60)), (0.44, (57, 82, 97)), (0.56, (91, 130, 153)),
              (0.69, (150, 200, 224)), (0.81, (230, 249, 251)), (0.94, (255, 255, 255)), (1, (255, 255, 255))],
    # Muzzle flash: white core, yellow-orange, dark red edge.
    'muzzle': [(0, (0, 0, 0)), (0.12, (60, 2, 0)), (0.26, (136, 10, 0)), (0.42, (208, 96, 10)), (0.6, (252, 172, 24)),
               (0.8, (252, 228, 150)), (1, (255, 255, 255))],
    # Cannon impact sparks: GpSpike1 (gold) and GpSpike2 (pale pink-white).
    'spark_gold': [(0, (0, 0, 0)), (0.15, (30, 12, 4)), (0.32, (70, 32, 14)), (0.5, (124, 78, 46)), (0.68, (150, 122, 90)),
                   (0.85, (232, 220, 174)), (1, (255, 255, 228))],
    'spark_pink': [(0, (0, 0, 0)), (0.15, (26, 20, 34)), (0.32, (58, 46, 66)), (0.5, (104, 88, 104)), (0.68, (150, 130, 138)),
                   (0.85, (224, 200, 186)), (1, (255, 244, 236))],
    # Shock ring: neutral, translucent.
    'shock': [(0, (0, 0, 0)), (0.5, (62, 62, 64)), (1, (176, 178, 184))],
    # Appended for the missiles after the IR missile (13 December 2026); the
    # palettes above keep their numbers. Each is its texture's radial profile,
    # position = 1 - radius, as 'glow' is.
    # Hypervelocity missile (glo05): yellow centre through green to nothing.
    'glow_green': [(0, (0, 0, 0)), (0.06, (0, 15, 0)), (0.19, (0, 24, 0)), (0.31, (0, 32, 0)), (0.44, (10, 53, 1)), (0.56, (27, 78, 0)),
                   (0.69, (61, 109, 14)), (0.81, (113, 145, 33)), (0.94, (204, 207, 77)), (1, (240, 216, 104))],
    # Firestreak and Starburst missiles (glo04): pale blue centre through deep blue to nothing.
    'glow_blue': [(0, (0, 0, 0)), (0.06, (0, 0, 23)), (0.19, (0, 0, 32)), (0.31, (1, 1, 48)), (0.44, (18, 18, 85)), (0.56, (38, 38, 118)),
                  (0.69, (75, 75, 157)), (0.81, (116, 116, 190)), (0.94, (164, 164, 227)), (1, (192, 192, 248))],
    # Firestreak trail and the white bits its explosion throws (ngl16): white through violet to nothing.
    'glow_violet': [(0, (0, 0, 0)), (0.06, (8, 2, 21)), (0.19, (20, 0, 36)), (0.31, (36, 4, 57)), (0.44, (73, 25, 106)), (0.56, (112, 67, 148)),
                    (0.69, (166, 138, 196)), (0.81, (211, 198, 227)), (0.94, (238, 234, 245)), (1, (252, 252, 252))],
    # The yellow bits a Firestreak explosion throws (ngl10): white through yellow and orange to dark red.
    'glow_amber': [(0, (0, 0, 0)), (0.06, (4, 2, 6)), (0.19, (31, 0, 0)), (0.31, (64, 5, 0)), (0.44, (136, 34, 0)), (0.56, (200, 79, 0)),
                   (0.69, (252, 162, 20)), (0.81, (252, 217, 91)), (0.94, (252, 251, 177)), (1, (252, 252, 252))],
    # The star-shaped bits of the same explosion (part2): the colours along one arm of the star, tip to centre.
    'mote': [(0, (0, 0, 0)), (0.125, (48, 0, 0)), (0.25, (72, 0, 0)), (0.375, (120, 8, 0)), (0.5, (152, 56, 8)), (0.625, (184, 124, 48)),
             (0.75, (200, 164, 84)), (0.875, (216, 196, 124)), (1, (252, 252, 224))],
    # Starburst impact haze (hazbgy): blue-grey, never bright.
    'haze_blue': [(0, (0, 0, 0)), (0.06, (2, 2, 23)), (0.19, (18, 18, 58)), (0.31, (32, 32, 72)), (0.44, (47, 47, 87)), (0.56, (61, 61, 101)),
                  (0.69, (76, 76, 116)), (0.81, (91, 91, 131)), (0.94, (104, 104, 144)), (1, (112, 112, 152))],
    # Appended 15 December 2026. Rockets' engine glow (glo03): pale pink centre through magenta to nothing.
    'glow_pink': [(0, (0, 0, 0)), (0.06, (8, 0, 16)), (0.19, (24, 0, 32)), (0.31, (40, 0, 48)), (0.44, (95, 18, 93)), (0.56, (143, 55, 115)),
                  (0.69, (173, 92, 143)), (0.81, (193, 127, 161)), (0.94, (229, 175, 192)), (1, (240, 192, 208))],
})


def engine_stops(rim, rim2, mid2, mid, core):
    """A craft engine glow's palette (December 2026): its glow texture read from the centre outwards, as the
    mean colour of the rings at 0-10, 10-30, 30-50, 50-70 and 70-100 % of the half-width. Heat 1 and .95
    take the centre ring, .80 and .60 the next two, .40 and .15 the outer two; heat 0 is black."""
    return [(0, (0, 0, 0)), (0.15, rim2), (0.4, rim), (0.6, mid2), (0.8, mid), (0.95, core), (1, core)]


# Appended 21 December 2026 for the craft engine jets (engine_jet below). The G-Police glows whose texture has no
# palette yet: GpGlowwbp (ngl14), GpGlowwp (ngl16), GpGlowwyo2 (ngl15) and GpGpGlowib (iblue0). Then the
# sequel's halo families by SHP number, measured from their textures (verdict 3, 21 December 2026; SHP 5007-5011
# read about the centre of the glow as drawn, the half-disc texture beside its mirror). 5007 and 5011 share one
# texture picture; 4991, 4993 and 4981 equal engine_wbp, engine_wp and glow to the unit and reuse them.
PALETTE_STOPS.update({
    'engine_wbp': engine_stops((50, 25, 100), (13, 0, 23), (93, 96, 188), (138, 168, 240), (231, 232, 252)),
    'engine_wp': engine_stops((59, 16, 87), (15, 0, 28), (126, 86, 161), (203, 188, 222), (239, 236, 245)),
    'engine_wyo': engine_stops((109, 30, 12), (21, 0, 0), (217, 116, 59), (252, 220, 137), (252, 252, 220)),
    'engine_ib': engine_stops((0, 0, 63), (0, 0, 17), (0, 0, 120), (0, 0, 176), (0, 0, 219)),
    'engine_5010': engine_stops((6, 24, 5), (0, 6, 0), (37, 72, 23), (152, 194, 87), (252, 252, 238)),
    'engine_5009': engine_stops((10, 7, 17), (1, 0, 5), (44, 30, 60), (149, 104, 176), (252, 241, 252)),
    'engine_5008': engine_stops((8, 8, 17), (1, 0, 5), (31, 39, 60), (102, 140, 176), (246, 252, 252)),
    'engine_5011': engine_stops((26, 8, 5), (6, 0, 0), (78, 40, 23), (202, 153, 87), (252, 252, 238)),
})
PALETTES = list(PALETTE_STOPS)


# ------------------------------------------------------------------- noise --
class Waves:
    """Smooth 3D noise: octaves of random plane waves. Deterministic per seed."""

    def __init__(self, seed, octaves=3, base=1.0, per=6):
        rng = np.random.default_rng(seed)
        self.layers = []
        for o in range(octaves):
            d = rng.normal(size=(per, 3))
            d /= np.linalg.norm(d, axis=1)[:, None]
            self.layers.append((d * base * 2.0 ** o, rng.uniform(0, TAU, per), 0.55 ** o, rng.uniform(0.5, 1.3, per) * (1 + 0.6 * o)))
        self.norm = sum(l[2] for l in self.layers)

    def __call__(self, p, t=0.0):
        p = np.asarray(p, float)
        total = 0.0
        for d, phase, amp, rate in self.layers:
            total = total + amp * np.sin(p @ d.T + phase + t * rate * TAU).mean(-1)
        return np.clip(total / self.norm * 2.2, -1, 1)


# ------------------------------------------------------------------ meshes --
ORB_FINE = (0.035, 0.075, 0.12, 0.17, 0.23, 0.3, 0.38, 0.47, 0.56, 0.65, 0.74, 0.83, 0.91, 0.97, 1.0)
ORB_COARSE = (0.1, 0.22, 0.36, 0.52, 0.68, 0.84, 1.0)
# Detail (docs/WEAPON-EFFECTS.md#detail). Every mesh is built three times and
# the game picks, per layer, by the layer's radius on screen: 0 near, 1 middle,
# 2 far. Only the round 'orb' meshes differ. ORB_STOPS has a ring on every stop
# of the glow palettes (radius = 1 - position), so the colours the GPU blends
# between two rings are the palette's own straight line between two stops.
DETAILS = 3
DETAIL = 0
ORB_STOPS = (0.06, 0.19, 0.31, 0.44, 0.56, 0.69, 0.81, 0.94, 1.0)
ORB_FAR = (0.06, 0.19, 0.31, 0.56, 0.81, 1.0)


def orb(segments=24, rings=ORB_FINE):
    """Unit sphere for an 'orb' layer: a vertex at the +Z pole and rings around
    it at the given fractions of the silhouette radius, closer together near
    the pole. The game turns an orb's +Z to the viewer (see face()), so the
    pole is the brightest point of a glow and each ring is one step of its
    falloff, which the eye then sees as a smooth round gradient. The far side
    is coarse: it is seen only from inside the glow. At DETAIL 1 and 2 the
    orb has fewer rings and segments."""
    if DETAIL == 1 and len(rings) > len(ORB_STOPS):
        segments, rings = min(segments, 16), ORB_STOPS
    elif DETAIL == 2:
        segments, rings = min(segments, 12), ORB_FAR
    verts, tris = [(0.0, 0.0, 1.0)], []
    back = (0.7, 0.35)
    for k, radius in enumerate(tuple(rings) + back):
        z = np.sqrt(max(0.0, 1 - radius * radius)) * (1 if k < len(rings) else -1)
        for j in range(segments):
            a = TAU * (j + 0.5 * (k % 2)) / segments
            verts.append((radius * np.cos(a), radius * np.sin(a), z))
    count = len(rings) + len(back)
    verts.append((0.0, 0.0, -1.0))
    last = len(verts) - 1
    for j in range(segments):
        tris.append((0, 1 + j, 1 + (j + 1) % segments))
        tris.append((last, 1 + (count - 1) * segments + (j + 1) % segments, 1 + (count - 1) * segments + j))
    for k in range(count - 1):
        a0, b0 = 1 + k * segments, 1 + (k + 1) * segments
        for j in range(segments):
            j1 = (j + 1) % segments
            if k % 2 == 0:   # the next ring is half a step ahead
                tris += [(a0 + j, b0 + j, a0 + j1), (a0 + j1, b0 + j, b0 + j1)]
            else:
                tris += [(a0 + j, b0 + j, b0 + j1), (a0 + j, b0 + j1, a0 + j1)]
    return np.array(verts), np.array(tris, int)


def icosphere(level):
    """Unit sphere of 10 * 4**level + 2 evenly spread vertices."""
    t = (1 + 5 ** 0.5) / 2
    v = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t),
         (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    f = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8),
         (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    v = [np.array(p, float) / np.linalg.norm(p) for p in v]
    for _ in range(level):
        cache, out = {}, []

        def mid(a, b):
            key = (min(a, b), max(a, b))
            if key not in cache:
                m = v[a] + v[b]
                v.append(m / np.linalg.norm(m))
                cache[key] = len(v) - 1
            return cache[key]
        for a, b, c in f:
            ab, bc, ca = mid(a, b), mid(b, c), mid(c, a)
            out += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        f = out
    return np.array(v), np.array(f, int)


def face(pos, centre, eye):
    """Turn positions about centre so that mesh +Z points at eye. The game does
    the same to every 'orb' layer at draw time (src/render/weapon_fx.c)."""
    centre = np.asarray(centre, float)
    z = np.asarray(eye, float) - centre
    length = np.linalg.norm(z)
    if length < 1e-6:
        return pos
    z = z / length
    x = np.cross((0.0, 1.0, 0.0), z)
    if np.linalg.norm(x) < 1e-3:
        x = np.cross((1.0, 0.0, 0.0), z)
    x = x / np.linalg.norm(x)
    y = np.cross(z, x)
    local = pos - centre
    return centre + local[:, :1] * x + local[:, 1:2] * y + local[:, 2:3] * z


def lathe(profile, sides, twist=0.0):
    """Revolve (z, radius) pairs about Z. A zero radius is a single apex.
    Returns vertices, triangles and each vertex's profile index."""
    verts, ring_of, rings = [], [], []
    for i, (z, r) in enumerate(profile):
        if r <= 0:
            rings.append([len(verts)])
            verts.append((0.0, 0.0, z))
            ring_of.append(i)
        else:
            ring = []
            for s in range(sides):
                a = TAU * s / sides + twist * i
                ring.append(len(verts))
                verts.append((r * np.cos(a), r * np.sin(a), z))
                ring_of.append(i)
            rings.append(ring)
    tris = []
    for a, b in zip(rings, rings[1:]):
        if len(a) == 1 and len(b) == 1:
            continue
        for s in range(sides):
            n = (s + 1) % sides
            if len(a) == 1:
                tris.append((a[0], b[s], b[n]))
            elif len(b) == 1:
                tris.append((a[s], b[0], a[n]))
            else:
                tris += [(a[s], b[s], b[n]), (a[s], b[n], a[n])]
    return np.array(verts, float), np.array(tris, int), np.array(ring_of, int)


def frame_of(direction):
    """An orthonormal basis whose third axis is the given direction."""
    w = np.asarray(direction, float)
    w = w / np.linalg.norm(w)
    a = np.array([1.0, 0, 0]) if abs(w[0]) < 0.8 else np.array([0, 1.0, 0])
    u = np.cross(a, w)
    u /= np.linalg.norm(u)
    return np.stack([u, np.cross(w, u), w])


def orient(verts, direction, origin=(0, 0, 0)):
    return verts @ frame_of(direction) + np.asarray(origin, float)


class Layer:
    """One draw of an asset. Arrays are per frame: pos (F, V, 3), heat (F, V).

    shade: 'flat'   colour = palette[heat]
           'orb'    colour = palette[heat * facing], normal = vertex position
           'axis'   as orb, normal = vertex position with Z removed
           'normal' as orb, with the mesh's own normals stored per frame
    facing = floor + (1 - floor) * max(0, normal . view) ** power, or with
    radial=True (1 - sqrt(1 - (normal . view)^2)) ** power: one minus the
    apparent radius of a sphere, the falloff of a painted glow. A vertex that
    faces away is black, so the far side of a closed shell costs nothing.
    fade=True dims the palette colour (palette[heat] * facing) instead of
    moving along the palette, which keeps the hue. centre is the point the
    'orb' and 'axis' normals radiate from. billboard=True turns the layer's +Z
    to the viewer about centre, as every 'orb' is turned, so a flat shape
    authored in the XY plane always faces the screen. extra=True marks a layer
    that is not part of the fit to the original frames. inside=False is for a
    layer of several closed pieces or a thin one: the game lights both sides of
    a layer while the camera is within its reach, as inside a glow, and that
    would light each piece twice. glare=True marks the
    hot heart of an effect: at the medium level it drives the bloom past its
    ordinary range, which the renderer turns into a wide glare
    (docs/WEAPON-EFFECTS.md#glare). Few and small on purpose: a large white
    layer would wash the effect's own colours out.
    """

    def __init__(self, name, tris, pos, heat, shade='flat', palette='fire', gain=1.0, power=1.0, floor=0.0, bloom=1.0,
                 radial=False, fade=False, centre=(0.0, 0.0, 0.0), billboard=False, extra=False, glare=False, inside=True):
        self.radial, self.fade, self.centre = radial, fade, tuple(float(c) for c in centre)
        self.billboard, self.extra, self.glare, self.inside = billboard, extra, glare, inside
        self.name, self.tris = name, np.asarray(tris, int)
        self.pos = np.asarray(pos, float)
        self.heat = np.clip(np.asarray(heat, float), 0, 1)
        assert self.pos.ndim == 3 and self.heat.shape == self.pos.shape[:2], (name, self.pos.shape, self.heat.shape)
        self.shade, self.palette, self.gain, self.power, self.floor, self.bloom = shade, palette, gain, power, floor, bloom
        self.normals = vertex_normals(self.pos, self.tris) if shade == 'normal' else None


def components(count, tris):
    parent = list(range(count))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    for a, b, c in tris:
        ra, rb, rc = find(a), find(b), find(c)
        parent[rb] = ra
        parent[rc] = ra
    return np.array([find(i) for i in range(count)])


def vertex_normals(pos, tris):
    """Area-weighted vertex normals per frame. Each connected piece is turned
    to face away from its own centre, whatever its winding."""
    piece = components(pos.shape[1], tris)
    out = np.zeros_like(pos)
    for f in range(pos.shape[0]):
        p = pos[f]
        n = np.cross(p[tris[:, 1]] - p[tris[:, 0]], p[tris[:, 2]] - p[tris[:, 0]])
        acc = np.zeros_like(p)
        for k in range(3):
            np.add.at(acc, tris[:, k], n)
        for root in np.unique(piece):
            members = piece == root
            if (acc[members] * (p[members] - p[members].mean(0))).sum() < 0:
                acc[members] *= -1
        out[f] = acc / np.maximum(np.linalg.norm(acc, axis=1), 1e-9)[:, None]
    return out


class Asset:
    def __init__(self, name, frames, loop, layers, note):
        self.name, self.frames, self.loop, self.layers, self.note = name, frames, loop, layers, note
        for layer in layers:
            assert layer.pos.shape[0] == frames, (name, layer.name)


def join(parts):
    """Concatenate (verts[F,V,3], tris, heat[F,V]) pieces into one."""
    pos, tris, heat, base = [], [], [], 0
    for p, t, h in parts:
        pos.append(p)
        heat.append(h)
        tris.append(np.asarray(t, int) + base)
        base += p.shape[1]
    return np.concatenate(pos, 1), np.concatenate(tris, 0), np.concatenate(heat, 1)


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def star(arms, width):
    """A flat star in the XY plane for a billboard layer: one thin kite per
    (angle, length) arm, all sharing the centre vertex. Returns vertices,
    triangles and heat (1 at the centre, 0 at the tips)."""
    verts, heat, tris = [(0.0, 0.0, 0.0)], [1.0], []
    for angle, length in arms:
        d, side = np.array([np.cos(angle), np.sin(angle), 0.0]), np.array([-np.sin(angle), np.cos(angle), 0.0])
        base = len(verts)
        verts += [tuple(d * length * 0.1 + side * width), tuple(d * length * 0.1 - side * width), tuple(d * length)]
        heat += [0.5, 0.5, 0.0]
        tris += [(0, base, base + 1), (base, base + 2, base + 1)]
    return np.array(verts), np.array(tris, int), np.array(heat)


STAR_ARMS = [(0.0, 1.0), (np.pi, 1.0), (np.pi / 2, 0.52), (-np.pi / 2, 0.52),
             (np.pi / 4, 0.26), (3 * np.pi / 4, 0.26), (-np.pi / 4, 0.26), (-3 * np.pi / 4, 0.26)]


def torus(major, minor, sides=40, around=4, flatten=1.0):
    verts, tris = [], []
    for i in range(sides):
        a = TAU * i / sides
        for j in range(around):
            b = TAU * j / around
            r = major + minor * np.cos(b)
            verts.append((r * np.cos(a), r * np.sin(a), minor * flatten * np.sin(b)))
    for i in range(sides):
        for j in range(around):
            a, b = i * around + j, i * around + (j + 1) % around
            c, d = ((i + 1) % sides) * around + j, ((i + 1) % sides) * around + (j + 1) % around
            tris += [(a, c, d), (a, d, b)]
    return np.array(verts), np.array(tris, int)


# ------------------------------------------------------------------ tracer --
# Original GpTracer*: a three-sided needle from the tail tip at z -6748 to a
# head triangle of radius about 120 at z +9398, textured dark tail to white head.
TRACER_TAIL, TRACER_HEAD, TRACER_RADIUS = -6748.0, 9398.0, 120.0


def tracer():
    frames, length = 8, TRACER_HEAD - TRACER_TAIL
    us = np.linspace(0, 1, 14)

    def needle(radius, sides, nose, heat_of, wobble):
        pos, heat = [], []
        for f in range(frames):
            phase = TAU * f / frames
            profile = []
            for u in us:
                r = 0.0 if u == 0 else radius * u ** 0.8 * (1 + wobble * np.sin(u * 9.0 * TAU / 2 - phase))
                profile.append((TRACER_TAIL + u * length, r))
            profile += [(TRACER_HEAD + nose * 0.55, radius * 0.72), (TRACER_HEAD + nose, 0.0)]
            v, t, ring = lathe(profile, sides)
            u_of = np.append(us, [1.0, 1.0])[ring]
            pos.append(v)
            heat.append(heat_of(u_of, phase))
        return np.array(pos), t, np.array(heat)

    core = needle(TRACER_RADIUS, 6, 110.0, lambda u, ph: u, 0.0)
    halo = needle(TRACER_RADIUS * 2.1, 8, 230.0,
                  lambda u, ph: np.clip(u * 0.86 + 0.05 * u * np.sin(u * 7.0 * TAU - ph), 0, 1), 0.07)
    sphere, tris = orb(12, ORB_COARSE)
    head = (0.0, 0.0, TRACER_HEAD - 90.0)
    glow = np.array([sphere * 290.0 * (1 + 0.09 * np.sin(TAU * f / frames)) + head for f in range(frames)])
    glow_heat = np.full(glow.shape[:2], 0.93)
    return Asset('tracer', frames, True, [
        Layer('core', core[1], core[0], core[2], 'flat', 'tracer_orange', 0.78, glare=True),
        Layer('halo', halo[1], halo[0], halo[2], 'axis', 'tracer_orange', 0.36, 1.0, radial=True, fade=True),
        Layer('head', tris, glow, glow_heat, 'orb', 'tracer_orange', 0.6, 1.0, radial=True, fade=True, centre=head),
    ], 'Cannon tracer: round needle, hot head, travelling shimmer. Loops on the game clock.')


# ------------------------------------------------------------------ muzzle --
# Original MuzzleFlash: a five-lobed star of radius 184 across the barrel and
# a jet 558 long ahead of it.
def muzzle():
    frames, rng = 6, np.random.default_rng(6293)
    petals, jets, cores = [], [], []
    for f in range(frames):
        parts = []
        spin = rng.uniform(0, TAU)
        for k in range(5):
            a = spin + TAU * k / 5 + rng.uniform(-0.16, 0.16)
            reach = 184.0 * rng.uniform(0.72, 1.12)
            d = np.array([np.cos(a), np.sin(a), rng.uniform(0.12, 0.42)])
            v, t, ring = lathe([(0, 0), (reach * 0.22, 34), (reach * 0.55, 24), (reach, 0)], 4)
            v[:, 1] *= 0.55  # flattened tongue
            parts.append((orient(v, d)[None], t, np.array([0.86, 0.74, 0.5, 0.12])[ring][None]))
        petals.append(join(parts))
        reach = 558.0 * 1.3 * rng.uniform(0.82, 1.12)
        profile = [(-20, 0), (30, 46), (reach * 0.2, 74), (reach * 0.45, 58), (reach * 0.75, 30), (reach, 0)]
        v, t, ring = lathe(profile, 8, twist=0.2)
        v[:, :2] *= 1 + 0.12 * Waves(100 + f, 2, 0.02)(v)[:, None]
        jets.append((v, t, np.array([0.7, 0.95, 0.9, 0.72, 0.45, 0.1])[ring]))
        v2, t2, ring2 = lathe([(0, 0), (40, 24), (reach * 0.3, 20), (reach * 0.62, 0)], 5)
        cores.append((v2, t2, np.array([0.95, 0.95, 0.85, 0.55])[ring2]))
    petal = (np.concatenate([p[0] for p in petals]), petals[0][1], np.concatenate([p[2] for p in petals]))
    sphere, tris = orb(12, ORB_COARSE)
    # Extra: thin sparks thrown forward and a soft glow around the muzzle.
    streak_rng, streaks = np.random.default_rng(6294), []
    for f in range(frames):
        parts = []
        for k in range(5):
            a, tilt = streak_rng.uniform(0, TAU), streak_rng.uniform(0.15, 0.7)
            d = np.array([np.sin(tilt) * np.cos(a), np.sin(tilt) * np.sin(a), np.cos(tilt)])
            long, start = streak_rng.uniform(260, 620), streak_rng.uniform(120, 420)
            v, t, ring = lathe([(0, 0), (long * 0.35, 6), (long, 0)], 3)
            parts.append((orient(v, d, d * start)[None], t, np.array([0.25, 0.78, 0.5])[ring][None]))
        streaks.append(join(parts))
    streak = (np.concatenate([p[0] for p in streaks]), streaks[0][1], np.concatenate([p[2] for p in streaks]))
    extra = [
        Layer('streaks', streak[1], streak[0], streak[2], 'flat', 'muzzle', 0.9, extra=True),
        Layer('glare', tris, np.repeat((sphere * 430.0 + (0.0, 0.0, 90.0))[None], frames, 0), np.full((frames, len(sphere)), 0.62),
              'orb', 'muzzle', 0.42, 1.0, radial=True, fade=True, bloom=0.25, centre=(0.0, 0.0, 90.0), extra=True),
    ]
    return Asset('muzzle', frames, False, [
        Layer('petals', petal[1], petal[0], petal[2], 'flat', 'muzzle', 0.9),
        Layer('jet', jets[0][1], np.array([j[0] for j in jets]), np.array([j[2] for j in jets]), 'axis', 'muzzle', 1.0, 1.2, 0.15),
        Layer('jet_core', cores[0][1], np.array([c[0] for c in cores]), np.array([c[2] for c in cores]), 'flat', 'muzzle', 0.9, glare=True),
        Layer('core', tris, np.repeat((sphere * 96.0)[None], frames, 0), np.full((frames, len(sphere)), 0.9), 'orb', 'muzzle', 0.85, 0.8,
              radial=True, glare=True),
    ] + extra, 'Cannon muzzle flash: five tongues, forward jet, hot core, thrown sparks and a soft glow. One variant per shot, random roll.')


# ----------------------------------------------------------- cannon impact --
# Original GpSpike1/2: two crossed quads 3958 long and 3956 wide along the
# surface normal, with a starburst quad of half-width 1978 on the surface.
# The engine shrinks the whole shape to nothing; progress = 1 - scale / first scale.
def spike():
    frames, rng = 12, np.random.default_rng(7197)
    count = 20
    dirs, speed, size = [], rng.uniform(0.6, 1.25, count), rng.uniform(0.7, 1.3, count)
    for k in range(count):
        a, tilt = TAU * (k + rng.uniform(-0.3, 0.3)) / count, rng.uniform(0.28, 0.95)
        dirs.append((np.sin(tilt) * np.cos(a), np.sin(tilt) * np.sin(a), np.cos(tilt)))
    cone_pos, cone_heat, core_pos, core_heat, spark_parts, base_pos, base_heat = [], [], [], [], [], [], []
    for f in range(frames):
        p = f / (frames - 1)
        keep = 1 / max(1 - p, 0.16)  # undo part of the engine's shrink so sparks travel
        cool = (1 - p) ** 0.6
        v, t_cone, ring = lathe([(0, 0), (40, 360), (700, 250), (1900, 120), (3600, 0)], 8)
        cone_pos.append(v)
        cone_heat.append(np.array([0.9, 1.0, 0.82, 0.5, 0.1])[ring] * (0.55 + 0.45 * cool))
        v, t_core, ring = lathe([(0, 0), (60, 120), (1500, 60), (3000, 0)], 5)
        core_pos.append(v)
        core_heat.append(np.array([1.0, 1.0, 0.85, 0.4])[ring] * cool)
        parts = []
        for k in range(count):
            travel = (500 + 3700 * speed[k] * (1 - (1 - p) ** 1.6)) * min(keep, 3.0) * 0.5
            long = 900 * size[k] * (1 - 0.5 * p) * min(keep, 2.5) * 0.6
            v, t, ring = lathe([(0, 0), (long * 0.3, 44), (long, 0)], 3)
            parts.append((orient(v, dirs[k], np.array(dirs[k]) * travel)[None], t,
                          (np.array([0.35, 1.0, 0.75])[ring] * (1 - p) ** 0.9)[None]))
        spark_parts.append(join(parts))
        # Surface starburst: disc with eight short rays, just above the surface.
        rings, seg = [0.0, 0.25, 0.6, 1.0], 16
        v = [(0, 0, 60.0)]
        h = [1.0]
        for r, hr in zip(rings[1:], [0.8, 0.36, 0.0]):
            for s in range(seg):
                ray = 1.0 + (0.35 if s % 2 == 0 and r == 1.0 else 0.0)
                a = TAU * s / seg
                v.append((1500 * r * ray * np.cos(a), 1500 * r * ray * np.sin(a), 60.0))
                h.append(hr)
        t = [(0, 1 + s, 1 + (s + 1) % seg) for s in range(seg)]
        for ri in range(2):
            a0, b0 = 1 + ri * seg, 1 + (ri + 1) * seg
            for s in range(seg):
                n = (s + 1) % seg
                t += [(a0 + s, b0 + s, b0 + n), (a0 + s, b0 + n, a0 + n)]
        base_pos.append(np.array(v))
        base_heat.append(np.array(h) * (0.5 + 0.5 * cool))
        t_base = np.array(t)
    sparks = (np.concatenate([s[0] for s in spark_parts]), spark_parts[0][1], np.concatenate([s[2] for s in spark_parts]))
    # Extra: a pop of light on the surface in the first frames.
    sphere, pop_tris = orb(12, ORB_COARSE)
    pop_pos = np.array([sphere * 2100.0 * (0.75 + 0.5 * min(f / 3.0, 1.0)) + (0.0, 0.0, 200.0) for f in range(frames)])
    pop_heat = np.array([np.full(len(sphere), 0.96 * max(0.0, 1 - f / 5.0) ** 1.2) for f in range(frames)])
    return Asset('spike', frames, False, [
        Layer('cone', t_cone, np.array(cone_pos), np.array(cone_heat), 'axis', 'spark_pink', 1.0, 1.1, 0.1),
        Layer('core', t_core, np.array(core_pos), np.array(core_heat), 'flat', 'spark_pink', 0.9, glare=True),
        Layer('sparks', sparks[1], sparks[0], sparks[2], 'flat', 'spark_pink', 1.0),
        Layer('base', t_base, np.array(base_pos), np.array(base_heat), 'flat', 'spark_pink', 0.8),
        Layer('pop', pop_tris, pop_pos, pop_heat, 'orb', 'spark_pink', 0.85, 1.0, radial=True, centre=(0.0, 0.0, 200.0), extra=True),
    ], 'Cannon impact: spike along the surface normal, flying sparks, surface starburst and a pop of light.')


# ------------------------------------------------------------------- hazes --
# Original GpHazemaa (a fixed quad of half-width 2972.5) and GpHazeexp (a
# sprite, half-width SPRITE): dim orange, shrinking to nothing.
def impact_haze():
    sphere, tris = orb()
    v = sphere * 2972.5
    return Asset('impact_haze', 1, False, [
        Layer('dome', tris, v[None], np.full((1, len(v)), 1.0), 'orb', 'haze', 1.0, 1.0, radial=True, bloom=0.25),
    ], 'Cannon impact glow: a soft orange dome on the surface.')


def launch_puff():
    frames = 6
    sphere, tris = orb()
    noise = Waves(7134, 3, 2.2)
    pos, heat = [], []
    for f in range(frames):
        p = f / (frames - 1)
        n = noise(sphere, p * 0.8)
        pos.append(sphere * (0.94 * SPRITE * (1 + 0.14 * n))[:, None])
        heat.append(np.clip(0.94 + 0.12 * n, 0, 1))
    small, small_tris = orb(16, ORB_COARSE)
    return Asset('launch_puff', frames, False, [
        Layer('puff', tris, np.array(pos), np.array(heat), 'orb', 'haze', 1.0, 1.0, radial=True, bloom=0.25),
        Layer('heart', small_tris, np.repeat((small * 0.34 * SPRITE)[None], frames, 0),
              np.linspace(0.5, 0.2, frames)[:, None] * np.ones((1, len(small))), 'orb', 'fire', 0.3, 1.0, radial=True),
        # Extra: the ignition, white-hot for the first frames.
        Layer('ignition', small_tris, np.array([small * SPRITE * (0.5 - 0.22 * f / (frames - 1)) for f in range(frames)]),
              (np.array([0.97, 0.8, 0.5, 0.22, 0.0, 0.0])[:frames])[:, None] * np.ones((1, len(small))), 'orb', 'fire', 0.75, 1.0,
              radial=True, extra=True, glare=True),
    ], 'Rocket launch puff: a boiling orange cloud with a white-hot ignition.')


# ----------------------------------------------------------- missile flame --
# The halo of a missile's glow (15 December 2026): how far it reaches, in
# half-widths of the glow, how far up the glow's palette its middle is, and its
# strength. At these values a halo adds about 0.45 of the light of the glow it
# surrounds (the palettes' radial sums), all of it in the palette's lower half.
HALO_REACH, HALO_HEAT, HALO_GAIN = 1.9, 0.5, 0.4


def halo_layer(frames, palette):
    wide, wide_tris = orb(16, ORB_COARSE)
    return Layer('halo', wide_tris, np.repeat((wide * HALO_REACH * SPRITE)[None], frames, 0), np.full((frames, len(wide)), HALO_HEAT),
                 'orb', palette, HALO_GAIN, 1.0, radial=True, bloom=0.25, extra=True)


# Original GpGlowmaa: a sprite (half-width SPRITE), yellow centre to red rim.
def missile_flame():
    frames = 8
    sphere, tris = orb()
    small, small_tris = orb(12, ORB_COARSE)
    noise = Waves(7154, 2, 1.6)
    glow, glow_heat, plume, plume_heat = [], [], [], []
    for f in range(frames):
        ph = f / frames
        n = noise(sphere, ph)
        glow.append(sphere * (SPRITE * (1 + 0.04 * n))[:, None])
        glow_heat.append(np.full(len(sphere), 1.0))
        # Since 13 December 2026 the plume is longer than the original glow is
        # wide (2.5 against 1.67 half-widths) and carries knots that travel back.
        reach = 2.5 * SPRITE * (1 + 0.14 * np.sin(TAU * ph) + 0.06 * np.sin(2 * TAU * ph + 1.0))
        along = (0.0, 0.1, 0.22, 0.36, 0.5, 0.64, 0.78, 0.9)
        width = (880, 960, 760, 640, 500, 380, 250, 120)
        profile = [(500, 0)] + [(-reach * u, w * (1 + 0.22 * np.sin(TAU * (3 * u - ph)))) for u, w in zip(along, width)] + [(-reach, 0)]
        v, t_plume, ring = lathe(profile, 8, twist=0.25)
        plume.append(v)
        plume_heat.append(np.array([0.9, 0.97, 0.95, 0.9, 0.8, 0.68, 0.55, 0.42, 0.28, 0.08])[ring])
    # Since 15 December 2026: a halo of nearly twice the glow's width, in the
    # lower half of the glow's own palette (its deep colour, never its white),
    # and a hot corona in the same palette that carries the glare at medium.
    # Both breathe with the loop; the game adds an uneven flicker on top.
    wide, wide_tris = orb(16, ORB_COARSE)
    breath = [1 + 0.09 * np.sin(TAU * f / frames) + 0.06 * np.sin(2 * TAU * f / frames + 1.3) for f in range(frames)]
    halo = np.array([wide * HALO_REACH * SPRITE * (0.96 + 0.04 * b) for b in breath])
    halo_heat = np.array([np.full(len(wide), HALO_HEAT * b) for b in breath])
    corona = np.array([small * 0.5 * SPRITE * b for b in breath])
    return Asset('missile_flame', frames, True, [
        Layer('orb', tris, np.array(glow), np.array(glow_heat), 'orb', 'glow', 1.0, 1.0, radial=True, bloom=0.25),
        Layer('plume', t_plume, np.array(plume), np.array(plume_heat), 'axis', 'glow', 0.9, 0.7, radial=True),
        # Extra: the white-hot nozzle.
        Layer('nozzle', small_tris, np.array([small * SPRITE * 0.3 * (1 + 0.12 * np.sin(TAU * f / frames)) for f in range(frames)]),
              np.full((frames, len(small)), 0.97), 'orb', 'fire', 0.62, 1.0, radial=True, extra=True, glare=True),
        Layer('halo', wide_tris, halo, halo_heat, 'orb', 'glow', HALO_GAIN, 1.0, radial=True, bloom=0.25, extra=True),
        Layer('corona', small_tris, corona, np.full((frames, len(small)), 0.9), 'orb', 'glow', 0.55, 1.0, radial=True, extra=True, glare=True),
    ], 'Missile engine: an orb in the glow\'s colours with a white-hot nozzle, a long plume of travelling knots, a wide soft halo and a hot corona. Loops on the game clock.')


def trail_glow():
    # The same GpGlowmaa billboard left standing along the missile's path,
    # shrinking from scale 144 to about 33 before the engine removes it.
    frames = 6
    sphere, tris = orb()
    noise = Waves(7155, 2, 1.9)
    pos = []
    for f in range(frames):
        p = f / (frames - 1)
        pos.append(sphere * (SPRITE * (1 + 0.1 * p * noise(sphere, p * 0.6)))[:, None])
    return Asset('trail_glow', frames, False, [
        Layer('orb', tris, np.array(pos), np.full((frames, len(sphere)), 1.0), 'orb', 'glow', 1.0, 1.0, radial=True, bloom=0.25),
        halo_layer(frames, 'glow'),
    ], 'IR missile trail: the engine glow left along the flight path, cooling into a lumpy ember, inside a soft halo.')


# ------------------------------------------------------------------- flash --
# Original GpFlashx: a sprite (half-width SPRITE), white starburst through
# cyan to blue-grey, shrinking to nothing.
def flash():
    frames, rng = 8, np.random.default_rng(6133)
    sphere, tris = orb()
    count = 18
    dirs = rng.normal(size=(count, 3))
    dirs /= np.linalg.norm(dirs, axis=1)[:, None]
    reach, phase = rng.uniform(0.57 * SPRITE, 0.98 * SPRITE, count), rng.uniform(0, TAU, count)
    # Since 13 December 2026 the rays reach past the original sprite: most by
    # a quarter, every fourth by three quarters. (Half and 2.3 times were
    # tried first: with the wide burst below they hid the explosion's orange
    # under white and blue-grey, which the original never does.)
    reach = reach * np.where(np.arange(count) % 4 == 0, 1.75, 1.25)
    rays = []
    for f in range(frames):
        p = f / (frames - 1)
        parts = []
        for k in range(count):
            long = reach[k] * (0.82 + 0.18 * np.sin(phase[k] + p * 5.0))
            v, t, ring = lathe([(165, 0), (550, 105), (long * 0.6, 53), (long, 0)], 4)
            parts.append((orient(v, dirs[k])[None], t, (np.array([0.62, 0.7, 0.4, 0.04])[ring] * (1 - 0.35 * p))[None]))
        rays.append(join(parts))
    ray = (np.concatenate([r[0] for r in rays]), rays[0][1], np.concatenate([r[2] for r in rays]))
    # Extra: a wider burst of light in the first frames and a star flare that
    # always faces the screen.
    burst = np.array([sphere * SPRITE * (1.3 - 0.3 * f / (frames - 1)) for f in range(frames)])
    burst_heat = (np.array([0.62, 0.52, 0.4, 0.28, 0.17, 0.08, 0.03, 0.0])[:frames])[:, None] * np.ones((1, len(sphere)))
    sv, st, sh = star([(a, l * 2.3 * SPRITE) for a, l in STAR_ARMS], 0.07 * SPRITE)
    star_heat = (np.array([0.92, 0.84, 0.7, 0.52, 0.34, 0.18, 0.06, 0.0])[:frames])[:, None] * sh[None]
    return Asset('flash', frames, False, [
        Layer('orb', tris, np.repeat((sphere * SPRITE)[None], frames, 0),
              np.linspace(0.94, 0.86, frames)[:, None] * np.ones((1, len(sphere))), 'orb', 'flash', 1.0, 1.0, radial=True),
        Layer('rays', ray[1], ray[0], ray[2], 'flat', 'flash', 0.7, glare=True),
        Layer('burst', tris, burst, burst_heat, 'orb', 'flash', 0.5, 1.0, radial=True, bloom=0.25, extra=True),
        Layer('star', st, np.repeat(sv[None], frames, 0), star_heat, 'flat', 'flash', 0.8, billboard=True, extra=True),
    ], 'Rocket impact flash: white core, cyan halo, long thin rays in every direction and a star flare.')


# --------------------------------------------------------------- fire cloud --
# G-Police draws no fire from a mesh since 25 December 2026: its explosions are cards (scripts/card_pictures.py). The sequel
# takes this cloud's fringe and tongues for the splash of its BBQ-BOMB.
def fibonacci(count, rng, jitter):
    i = np.arange(count) + 0.5
    polar, around = np.arccos(1 - 2 * i / count), np.pi * (1 + 5 ** 0.5) * i
    d = np.stack([np.sin(polar) * np.cos(around), np.sin(polar) * np.sin(around), np.cos(polar)], 1)
    d += rng.normal(scale=jitter, size=d.shape)
    return d / np.linalg.norm(d, axis=1)[:, None]


def fire_cluster(name, spec, note, extras=True):
    """A fire as the original paints it: many small billows. Each billow is
    a soft sphere, bright in its middle and dark at its edge, so where they
    overlap the picture has hot cells with darker creases between, a
    white-yellow middle where many lie behind one another and an orange rim.
    spec['spread'] is, per keyframe, the radius of the shell the billows sit on
    as a fraction of the sprite's half-width (the billows reach further),
    spec['heat'] the palette position of the billows and spec['centre'] how
    much of that heat the billows inside the shell and the core keep; all three
    are fitted to the original frames by scripts/fit_weapon_fx.py."""
    half, frames = SPRITE, len(spec['spread'])
    outer, inner, size, stretch = spec['outer'], spec['inner'], spec['size'], spec['stretch']
    rng = np.random.default_rng(spec['seed'])
    # One detail only: a coarser billow has no vertex facing the viewer and is a
    # visibly different picture (docs/WEAPON-EFFECTS.md#detail).
    ball, ball_tris = icosphere(1)
    dirs = np.concatenate([fibonacci(outer, rng, 0.16), fibonacci(inner, rng, 0.5)])
    shell = np.concatenate([rng.uniform(0.78, 1.0, outer), rng.uniform(0.25, 0.5, inner)])
    radius = np.concatenate([rng.uniform(size[0], size[1], outer), rng.uniform(size[1], size[1] * 1.25, inner)])
    long = np.concatenate([rng.uniform(stretch[0], stretch[1], outer), np.ones(inner)])
    hot = np.concatenate([rng.uniform(0.86, 1.08, outer), rng.uniform(1.0, 1.15, inner)])
    fade = np.concatenate([rng.uniform(0.0, 1.0, outer), rng.uniform(0.0, 0.5, inner)])
    swell, phase = rng.uniform(0.04, 0.12, len(dirs)), rng.uniform(0, TAU, len(dirs))
    small, small_tris = orb(16)
    pos, heat, core_pos, core_heat, fringe_pos, fringe_heat = [], [], [], [], [], []
    for f in range(frames):
        p = f / (frames - 1)
        spread, base, middle = half * spec['spread'][f], spec['heat'][f], spec['centre'][f]
        frame_pos, frame_heat = [], []
        for k, d in enumerate(dirs):
            r = spread * radius[k] * (1 + swell[k] * np.sin(phase[k] + p * 7.0))
            local = ball * (r, r, r * long[k])
            # Stretched billows point outward and are hottest at the root.
            along = np.clip(local[:, 2] / (r * long[k]), -1, 1)
            centre = d * spread * shell[k] * (1 + 0.1 * p)
            frame_pos.append(orient(local, d, centre))
            # Billows cool unevenly: some go dark well before the rest.
            h = base * hot[k] * (1 - np.clip(p - 0.4, 0, 1) * fade[k] * 0.8) * (middle if k >= outer else 1)
            frame_heat.append(np.clip(h * (1 - (long[k] > 1.2) * 0.3 * (along + 1) / 2), 0, 1))
        pos.append(np.concatenate(frame_pos))
        heat.append(np.concatenate(frame_heat))
        live = np.clip(1 - p / spec['core_until'], 0, 1)
        core_pos.append(small * spread * 0.8)
        core_heat.append(np.full(len(small), np.clip(base + 0.1, 0, 1) * live ** 0.7 * min(middle, 1)))
        fringe_pos.append(small * spread * 1.5)
        fringe_heat.append(np.full(len(small), base * 0.42))
    tris = np.concatenate([ball_tris + k * len(ball) for k in range(len(dirs))])
    layers = [
        Layer('billows', tris, np.array(pos), np.array(heat), 'normal', 'fire', 0.7, 0.62, radial=True),
        Layer('core', small_tris, np.array(core_pos), np.array(core_heat), 'orb', 'fire', 0.6, 1.0, radial=True, glare=True),
        Layer('fringe', small_tris, np.array(fringe_pos), np.array(fringe_heat), 'orb', 'fire', 1.0, 1.3, radial=True, bloom=0.25),
    ]
    if extras:
        layers += fire_extras(spec, half, frames)
    return Asset(name, frames, False, layers, note)


def fire_extras(spec, half, frames):
    """The parts of an explosion that go beyond the original frames (13
    December 2026): a blast of light and a star flare as it starts, then tongues
    of flame that lick out of it (spec['tongues']). In the fire palette; none of
    them is seen by the fit."""
    rng = np.random.default_rng(spec['seed'] + 77)
    reference = half * max(spec['spread'])          # the ball at its largest
    small, small_tris = orb(16)
    progress = np.arange(frames) / (frames - 1)
    blast_heat = np.interp(progress, (0.0, 0.11, 0.22, 0.34, 0.45), (0.97, 0.86, 0.6, 0.26, 0.0))
    blast = np.array([small * reference * (1.75 + 0.5 * p) for p in progress])
    sv, st, sh = star([(a, l * 3.6 * reference) for a, l in STAR_ARMS], 0.1 * reference)
    star_heat = np.interp(progress, (0.0, 0.11, 0.22, 0.34), (0.9, 0.72, 0.36, 0.0))
    layers = [
        Layer('blast', small_tris, blast, blast_heat[:, None] * np.ones((1, len(small))), 'orb', 'fire', 0.62, 1.0,
              radial=True, extra=True),
        Layer('star', st, np.repeat(sv[None], frames, 0), star_heat[:, None] * sh[None], 'flat', 'fire', 0.85, billboard=True, extra=True),
    ]
    if spec.get('tongues'):
        count = spec['tongues']
        dirs = fibonacci(count, rng, 0.3)
        peak, far = rng.uniform(0.2, 0.42, count), rng.uniform(1.7, 2.6, count)
        width, phase = rng.uniform(0.2, 0.3, count), rng.uniform(0, TAU, count)
        frame_parts = []
        for p in progress:
            parts = []
            for k in range(count):
                grow = np.sin(np.pi * np.clip(p / (2 * peak[k]), 0, 1)) ** 0.7   # out and back
                long = reference * (0.9 + (far[k] - 0.9) * grow)
                w = reference * width[k] * (0.6 + 0.4 * grow)
                along = (0.12, 0.26, 0.42, 0.58, 0.74, 0.88)
                profile = [(reference * 0.2, 0)] + [(long * u, w * (1 - u) ** 0.7 * (1.25 if u < 0.3 else 1.0)) for u in along] + [(long, 0)]
                v, t, ring = lathe(profile, 8, twist=0.3)
                v[:, :2] *= (1 + 0.2 * np.sin(v[:, 2] / (0.2 * reference) + phase[k] + 5.0 * p))[:, None]
                cool = float(np.clip(1.0 - (p - 0.22) / 0.5, 0, 1))
                parts.append((orient(v, dirs[k])[None], t, (np.array([0.8, 0.92, 0.9, 0.82, 0.7, 0.55, 0.38, 0.12])[ring] * cool)[None]))
            frame_parts.append(join(parts))
        tongue = (np.concatenate([f[0] for f in frame_parts]), frame_parts[0][1], np.concatenate([f[2] for f in frame_parts]))
        # Shaded as the billows are: bright where a tongue faces the viewer, dark at its outline.
        layers.append(Layer('tongues', tongue[1], tongue[0], tongue[2], 'normal', 'fire', 0.74, 0.62, radial=True, extra=True))
    return layers


# Original GpFbmbx*: 25 sprite frames: a ragged orange burst with pointed
# tongues, which the engine also grows nearly fourfold.
FIRECLOUD = dict(seed=6034, outer=11, inner=3, size=(0.4, 0.6), stretch=(1.4, 2.4), core_until=0.35, tongues=8,
                 spread=[0.431, 0.441, 0.473, 0.494, 0.494, 0.494, 0.494, 0.494, 0.494, 0.494],
                 heat=[0.993, 0.993, 0.859, 0.577, 0.473, 0.316, 0.206, 0.082, 0.0, 0.0],
                 centre=[0.009, 0.009, 0.009, 0.497, 0.459, 0.778, 1.097, 1.191, 1.191, 1.191])


def firecloud(spec=FIRECLOUD, extras=True):
    return fire_cluster('firecloud', spec,
                        'Missile explosion (GpFbmbx, GpExp01): a blast of light and a ragged orange burst with tongues of '
                        'flame that lick out of it.', extras)


# -------------------------------------------------------------- shock ring --
# Original GpShockx*: a flat ring from radius 995 to 1990.5 in the XY plane,
# faint grey, growing with the engine's scale and fading over ten frames.
def shock():
    frames, major, minor = 10, 40, 6
    pos, heat = [], []
    for f in range(frames):
        p = f / (frames - 1)
        v, h = [], []
        width = 500.0 * (1 - 0.35 * p)
        for i in range(major):
            a = TAU * i / major
            for j in range(minor):
                b = TAU * j / minor
                r = 1492.0 + width * np.cos(b)
                v.append((r * np.cos(a), r * np.sin(a), 130.0 * np.sin(b) * (1 - 0.3 * p)))
                h.append((0.25 + 0.75 * abs(np.sin(b))) * (1 - p) ** 1.2 * 0.4)
        pos.append(v)
        heat.append(h)
    tris = []
    for i in range(major):
        for j in range(minor):
            a, b, c, d = i * minor + j, i * minor + (j + 1) % minor, ((i + 1) % major) * minor + j, ((i + 1) % major) * minor + (j + 1) % minor
            tris += [(a, c, d), (a, d, b)]
    # Extra: the original ring is a thin bright shell. A narrow hot edge on the
    # outside restores that, and a faint second ring follows inside it.
    edge, edge_tris = torus(1990.5, 46.0, major, 4, 1.6)
    inner, inner_tris = torus(1240.0, 70.0, major, 4, 1.0)
    progress = np.arange(frames) / (frames - 1)
    return Asset('shock', frames, False, [
        Layer('ring', tris, np.array(pos), np.array(heat), 'flat', 'shock', 1.0),
        Layer('edge', edge_tris, np.repeat(edge[None], frames, 0), ((1 - progress) ** 0.9)[:, None] * np.ones((1, len(edge))),
              'flat', 'shock', 1.0, extra=True),
        Layer('inner', inner_tris, np.array([inner * (0.82 + 0.3 * p) for p in progress]),
              (0.42 * (1 - progress) ** 1.5)[:, None] * np.ones((1, len(inner))), 'flat', 'shock', 1.0, extra=True),
    ], 'Missile shockwave: a translucent ring with a thin bright edge and a faint second ring, widening and fading.')


# -------------------------------------------------------------------- bolt --
# Original GpNewLaser*: ten two-sided quads across the flight axis, raw half-width
# 465 and raw z -3722 to +4653 in steps of about 930, at the shape's header scale
# 450 / 256: half-width 817.4, z -6,543 to +8,179, 1,635 apart. Each shows the
# round glow texture (glo05, green, for the hypervelocity missile), added to
# the picture at full strength, so from behind ten glows lie over one another
# and from the side each is a sliver. The
# engine launches twelve of them behind a missile, 21 ms apart, and shrinks each
# from scale 220 to nothing; progress = 1 - scale / first scale.
BOLT_HALF = 465 * 450 / 256.0
BOLT_KNOTS = [z * 450 / 256.0 for z in (-3722, -2792, -1861, -930, 0, 930, 1861, 2792, 3722, 4653)]
# The bolt's aura (15 December 2026): its reach in half-widths of a disc, how far up the palette it is and its strength.
AURA_REACH, AURA_HEAT, AURA_GAIN = 1.9, 0.56, 0.7


def bolt():
    frames = 6
    progress = np.arange(frames) / (frames - 1)
    # Fitted: the ten glows as the original has them, flat discs across the
    # flight axis seen from both sides. Each has a ring on stops of the glow
    # palette (radius = 1 - position), so a disc is the texture's own gradient.
    # A disc is small beside the whole bolt, whose radius on screen picks the
    # detail: 41 vertices a disc near, 25 in the middle distance, 17 far off.
    # Ten discs lie over one another from behind, so whatever a coarser disc
    # does differently shows ten times over. The coarser versions therefore
    # keep the rings that carry the gradient (leaving one out lets the colour
    # between its neighbours run straight where the palette bends, which adds
    # light: two rings alone gave 1.7 times the red), are widened until a disc
    # gives the same light as the near one, and turn every other disc half a
    # side so the stack stays round.
    rings, sides = (((0.06, 0.19, 0.31, 0.56, 1.0), 8), ((0.19, 0.31, 0.56, 1.0), 6), ((0.19, 0.31, 0.56, 1.0), 4))[DETAIL]

    def one_disc(rings, sides):
        disc, heat, tris = [(0.0, 0.0, 0.0)], [1.0], []
        for k, radius in enumerate(rings):
            for j in range(sides):
                angle = TAU * (j + 0.5 * (k % 2)) / sides
                disc.append((radius * np.cos(angle), radius * np.sin(angle), 0.0))
                heat.append(1.0 - radius)
            ring = 1 + k * sides
            for j in range(sides):
                j1 = (j + 1) % sides
                if k == 0:
                    tris.append((0, ring + j, ring + j1))
                elif k % 2:      # this ring is half a step ahead of the one inside it
                    tris += [(ring - sides + j, ring + j, ring - sides + j1), (ring - sides + j1, ring + j, ring + j1)]
                else:
                    tris += [(ring - sides + j, ring + j, ring + j1), (ring - sides + j, ring + j1, ring - sides + j1)]
        return np.array(disc), np.array(heat), tris

    def disc_light(disc, heat, tris):
        """The light a disc adds: its colour summed over its area (green, the glow's main channel)."""
        stops = PALETTE_STOPS['glow_green']
        green = np.interp(heat, [at for at, _ in stops], [colour[1] for _, colour in stops])
        return sum(abs(np.cross(disc[b] - disc[a], disc[c] - disc[a])[2]) / 2 * (green[a] + green[b] + green[c]) / 3 for a, b, c in tris)

    disc, disc_heat, disc_tris = one_disc(rings, sides)
    if DETAIL:
        disc = disc * np.sqrt(disc_light(*one_disc((0.06, 0.19, 0.31, 0.56, 1.0), 8)) / disc_light(disc, disc_heat, disc_tris))
    half_side = TAU / sides / 2 if DETAIL else 0.0
    turned = np.array([[np.cos(half_side), np.sin(half_side), 0.0], [-np.sin(half_side), np.cos(half_side), 0.0], [0.0, 0.0, 1.0]])
    discs = join([(((disc @ turned if k % 2 else disc) * BOLT_HALF + (0.0, 0.0, z))[None].repeat(frames, 0), disc_tris, disc_heat[None].repeat(frames, 0))
                  for k, z in enumerate(BOLT_KNOTS)])
    # Extra, for the views across the path, where a disc is a sliver: a thin
    # filament through the discs, thicker while the bolt is new, with a shimmer
    # that travels forward; and a soft sheath that swells into a round glow at
    # each disc and narrows between them, so the bolt is still a string of
    # glows from the side. The sheath is lit by how squarely its side faces the
    # viewer, so it is dark seen along the path, where the discs are the whole
    # picture. Both are kept below the discs' own brightness: a solid white
    # line would turn the string of glows into a beam.
    tail, head = BOLT_KNOTS[0] - BOLT_HALF, BOLT_KNOTS[-1] + BOLT_HALF
    along = np.linspace(0, 1, 12)
    # The sheath's outline, as (z, radius, heat): a waist between two discs and
    # a round swelling over each, of three rings and six sides near. The middle
    # version keeps the outline with five sides; far off the swelling is two
    # rings. (One ring, a diamond, gave 0.85 of the light and a different shape.)
    step = BOLT_KNOTS[1] - BOLT_KNOTS[0]
    swell = ((-0.2, 1.0, 0.68), (0.2, 1.0, 0.68)) if DETAIL == 2 else ((-0.3, 0.82, 0.58), (0.0, 1.1, 0.72), (0.3, 0.82, 0.58))
    sheath_sides = 6 if DETAIL == 0 else 5
    outline = [(tail - 300.0, 0.0, 0.0)]
    for z in BOLT_KNOTS:
        outline.append((z - 0.5 * step, 0.3 * BOLT_HALF, 0.28))
        outline += [(z + dz * step, r * BOLT_HALF, heat) for dz, r, heat in swell]
    outline += [(BOLT_KNOTS[-1] + 0.5 * step, 0.3 * BOLT_HALF, 0.28), (head + 300.0, 0.0, 0.0)]
    core_pos, core_heat, sheath_pos, sheath_heat = [], [], [], []
    for p in progress:
        surge = 1 + 0.6 * max(0.0, 1 - p / 0.2)
        profile = [(tail + u * (head - tail), 0.0 if u in (0.0, 1.0) else 30.0 * surge * (0.75 + 0.25 * np.sin(u * 5 * TAU - p * 2 * TAU))) for u in along]
        v, t_core, ring = lathe(profile, 4, twist=0.3)
        core_pos.append(v)
        core_heat.append(np.clip(0.78 + 0.08 * np.sin(along[ring] * 5 * TAU - p * 2 * TAU), 0, 1) * np.where((ring == 0) | (ring == len(along) - 1), 0.6, 1.0))
        v, t_sheath, ring = lathe([(z, r) for z, r, _ in outline], sheath_sides)
        sheath_pos.append(v)
        sheath_heat.append(np.array([heat for _, _, heat in outline])[ring] * (1 - 0.1 * p))
    # Extra (15 December 2026). An aura: a soft tube around the whole bolt, of
    # nearly twice the discs' width, lit like the sheath by how squarely its
    # side faces the viewer and dimmed, not moved along the palette, so it
    # stays the glow's own colour. A pulse runs along it from head to tail
    # while the bolt lives: the tube swells and brightens there. It is wide
    # (a third of the bolt) because the game blends neighbouring frames.
    # And a head: a small hot orb at the bolt's front, which carries the glare
    # at medium.
    aura_sides = (8, 6, 5)[DETAIL]
    spine = np.linspace(0, 1, (13, 13, 9)[DETAIL])
    aura_pos, aura_heat = [], []
    for p in progress:
        at = 1.0 - p
        pulse = np.exp(-((spine - at) / 0.17) ** 2)
        radius = AURA_REACH * BOLT_HALF * np.sin(np.pi * np.clip(spine, 0.02, 0.98)) ** 0.35 * (1 + 0.3 * pulse)
        v, t_aura, ring = lathe([(tail - 300.0, 0.0)] + [(tail + u * (head - tail), r) for u, r in zip(spine, radius)] + [(head + 300.0, 0.0)], aura_sides)
        aura_pos.append(v)
        aura_heat.append(np.concatenate([[0.0], AURA_HEAT * (1 + 0.55 * pulse) * (1 - 0.25 * p), [0.0]])[ring])
    small, small_tris = orb(12, ORB_COARSE)
    head_pos = np.array([small * BOLT_HALF * 0.55 * (1 - 0.3 * p) + (0.0, 0.0, BOLT_KNOTS[-1]) for p in progress])
    head_heat = np.array([np.full(len(small), 0.92 * (1 - p) ** 1.4) for p in progress])
    return Asset('bolt', frames, False, [
        Layer('discs', discs[1], discs[0], discs[2], 'flat', 'glow_green', 1.0, bloom=0.25),
        Layer('core', t_core, np.array(core_pos), np.array(core_heat), 'flat', 'glow_green', 0.8, extra=True, glare=True),
        Layer('sheath', t_sheath, np.array(sheath_pos), np.array(sheath_heat), 'axis', 'glow_green', 1.0, 1.0, radial=True, fade=True,
              bloom=0.25, extra=True, inside=False),
        Layer('aura', t_aura, np.array(aura_pos), np.array(aura_heat), 'axis', 'glow_green', AURA_GAIN, 1.0, radial=True, fade=True,
              bloom=0.25, extra=True, inside=False),
        Layer('head', small_tris, head_pos, head_heat, 'orb', 'glow_green', 0.6, 1.0, radial=True, centre=(0.0, 0.0, BOLT_KNOTS[-1]),
              extra=True, glare=True),
    ], 'Hypervelocity missile bolt (GpNewLaser): the ten glow discs on a thin hot filament, inside a soft sheath that swells at each disc, a wider aura with a pulse running along it, and a hot head.')


# -------------------------------------------------------------------- mote --
# Original GpGlowwp and GpGlowwyo: sprites (half-width SPRITE) with a round
# glow, white-violet (ngl16) and white-amber (ngl10). A Firestreak drops the
# first along its path at scale 164, shrinking to 33; its explosion throws five
# of each, small (scale 20 and 32, shrinking to 5), with six of GpPart2, a
# sprite with a four-pointed star (part2, 16 x 16 texels) at scale 20.
def mote():
    frames = 6
    sphere, tris = orb()
    noise = Waves(7166, 2, 1.9)
    pos = []
    for f in range(frames):
        p = f / (frames - 1)
        pos.append(sphere * (SPRITE * (1 + 0.1 * p * noise(sphere, p * 0.6)))[:, None])
    # The star of part2: arms along X and Y, 7.5 of the 8 texels of the half
    # width long, with shoulders two texels out and one and a half to the side.
    verts, heat, star_tris = [(0.0, 0.0, 0.0)], [1.0], []
    for k in range(4):
        d = np.array([np.cos(TAU * k / 4), np.sin(TAU * k / 4), 0.0])
        side = np.array([-d[1], d[0], 0.0])
        base = len(verts)
        verts += [tuple((d * 0.25 + side * 0.19) * SPRITE), tuple((d * 0.25 - side * 0.19) * SPRITE), tuple(d * 0.94 * SPRITE)]
        heat += [0.62, 0.62, 0.0]
        star_tris += [(0, base, base + 1), (base, base + 2, base + 1)]
    # The gap between two arms' shoulders, so the middle of the star is whole.
    for k in range(4):
        star_tris.append((0, 1 + k * 3 + 0, 1 + ((k + 1) % 4) * 3 + 1))
    verts, heat = np.array(verts), np.array(heat)
    return Asset('mote', frames, False, [
        Layer('orb', tris, np.array(pos), np.full((frames, len(sphere)), 1.0), 'orb', 'glow_violet', 1.0, 1.0, radial=True),
        Layer('star', star_tris, np.repeat(verts[None], frames, 0), np.repeat(heat[None], frames, 0), 'flat', 'mote', 1.0, billboard=True,
              glare=True),
        # Extra (15 December 2026): the halo of a glow left along a Firestreak's path. Not drawn for a thrown bit.
        halo_layer(frames, 'glow_violet'),
    ], 'Firestreak trail glow and thrown bits (GpGlowwp, GpGlowwyo, GpPart2): a round glow, or a four-pointed star, and a halo for a trail glow. The game draws the layers that suit.')


# ------------------------------------------------------------- engine jet --
# A craft's engine glow (21 December 2026; the design is the kit note ENGINES.md, sections C and F): the
# camera-facing GpGlow* sprite of a craft's engine node becomes a short jet along the node's own -Z. In units
# of SPRITE (the sprite's half-width at scale 256), 8 frames looping. The game stretches layers 1 and 2 along Z
# by the jet's length factor and leaves layers 0 and 3 round; it maps the 'glow' palette to the craft family's.
# Every layer is baked at gain 1: the game sets each layer's light (ENGINE_ORB and the rest in weapon_fx.c).
# The detail versions are the game's near, middle and far jets; it picks one per node by its size on the
# screen and leaves out the layers a version does not draw (middle: the nozzle; far: the core and the nozzle),
# so those layers are stored at the size of the version before.
ENGINE_PLUME_AT = (0.0, 0.08, 0.2, 0.35, 0.5, 0.65, 0.8, 0.92)
ENGINE_PLUME_WIDTH = (0.30, 0.34, 0.27, 0.21, 0.16, 0.115, 0.07, 0.035)
# Ring heats until 21 December 2026 (verdict 1): (0.92, 0.97, 0.94, 0.88, 0.78, 0.66, 0.52, 0.38, 0.24, 0.06); the plume
# sat in the palette's white core, so it now runs through the family's mid colours and the core layer is the only white.
ENGINE_ORB_RIM = 0.35   # the orb's rim fade (21 December 2026, verdict 2)
ENGINE_PLUME_HEAT = (0.78, 0.84, 0.80, 0.72, 0.62, 0.52, 0.40, 0.28, 0.16, 0.04)
# The rings each version keeps (indices into ENGINE_PLUME_AT), its orb, plume and core tessellation.
# 21 December 2026 (verdict 1): the near plume has 16 sides (was 12) and the far plume no added heat (was + 0.08 on
# its first three rings).
# The near core: 12 sides (8 until 21 December 2026, verdict 2); the middle keeps 6.
ENGINE_VERSIONS = [dict(orb=(16, ORB_COARSE), rings=tuple(range(8)), plume_sides=16, core_sides=12),
                   dict(orb=(12, ORB_COARSE), rings=(0, 2, 3, 4, 5, 7), plume_sides=8, core_sides=6),
                   dict(orb=(8, (0.22, 0.52, 1.0)), rings=(0, 2, 4, 6), plume_sides=6, core_sides=6, far_heat=0.0)]


def exact_orb(segments, rings):
    """orb() at exactly these segments and rings, whatever the detail being built."""
    global DETAIL
    kept, DETAIL = DETAIL, 0
    try:
        return orb(segments, rings)
    finally:
        DETAIL = kept


def engine_jet():
    frames = 8
    spec = ENGINE_VERSIONS[DETAIL]
    sphere, orb_tris = exact_orb(*spec['orb'])
    noise = Waves(7160, 2, 1.6)
    glow, plume, plume_heat = [], [], []
    rings = spec['rings']
    heat_of = [ENGINE_PLUME_HEAT[0]] + [ENGINE_PLUME_HEAT[1 + r] for r in rings] + [ENGINE_PLUME_HEAT[-1]]
    if spec.get('far_heat'):
        heat_of = [h + (spec['far_heat'] if 1 <= i <= 3 else 0.0) for i, h in enumerate(heat_of)]
    for f in range(frames):
        ph = f / frames
        glow.append(sphere * (0.75 * SPRITE * (1 + 0.04 * noise(sphere, ph)))[:, None] + np.array([0.0, 0.0, -0.25 * SPRITE]))
        reach = 1.0 * SPRITE * (1 + 0.06 * np.sin(TAU * ph))
        profile = [(0.12 * SPRITE, 0)] + [(-reach * ENGINE_PLUME_AT[r], ENGINE_PLUME_WIDTH[r] * SPRITE * (1 + 0.18 * np.sin(TAU * (3 * ENGINE_PLUME_AT[r] - ph))))
                                         for r in rings] + [(-reach, 0)]
        v, plume_tris, ring = lathe(profile, spec['plume_sides'], twist=0.25)
        plume.append(v)
        plume_heat.append(np.array(heat_of)[ring])
    core_v, core_tris, core_ring = lathe([(0.06 * SPRITE, 0), (0.0, 0.10 * SPRITE), (-0.15 * SPRITE, 0.12 * SPRITE), (-0.30 * SPRITE, 0.08 * SPRITE),
                                          (-0.45 * SPRITE, 0)], spec['core_sides'])
    core_heat = np.array([1.0, 1.0, 0.95, 0.85, 0.70])[core_ring]
    # The orb's rim fade (21 December 2026, verdict 2): heat = s * smoothstep(0, ENGINE_ORB_RIM, s) of the radial
    # shade s. The game turns the orb's +Z to the viewer, so a vertex's shade is s = 1 - its distance from that
    # axis on the unit sphere; the smoothstep factor is baked into the heat and the game multiplies by s.
    s_orb = np.clip(1.0 - np.hypot(sphere[:, 0], sphere[:, 1]), 0.0, 1.0)
    x_rim = np.clip(s_orb / ENGINE_ORB_RIM, 0.0, 1.0)
    orb_heat = x_rim * x_rim * (3 - 2 * x_rim)
    small, small_tris = exact_orb(12, ORB_COARSE)   # the near version's only: the same at every detail
    nozzle = np.array([small * 0.22 * SPRITE * (1 + 0.10 * np.sin(TAU * f / frames)) + np.array([0.0, 0.0, -0.05 * SPRITE]) for f in range(frames)])
    return Asset('engine_jet', frames, True, [
        Layer('orb', orb_tris, np.array(glow), np.repeat(orb_heat[None], frames, 0), 'orb', 'glow', 1.0, 1.0, radial=True, bloom=0.25,
              centre=(0.0, 0.0, -0.25 * SPRITE)),
        # Its own smooth vertex normals (21 December 2026, verdict 1; was 'axis'): the game divides their Z by the
        # stretch and renormalises, the exact normal of the stretched lathe, so no facet shows.
        Layer('plume', plume_tris, np.array(plume), np.array(plume_heat), 'normal', 'glow', 1.0, 1.0, radial=True),
        # Baked smooth normals, exact under the stretch as the plume's (21 December 2026, verdict 2; was 'axis').
        Layer('core', core_tris, np.repeat(core_v[None], frames, 0), np.repeat(core_heat[None], frames, 0), 'normal', 'glow', 1.0, 1.0,
              radial=True, extra=True, glare=True),
        Layer('nozzle', small_tris, nozzle, np.full((frames, len(small)), 0.97), 'orb', 'glow', 1.0, 1.0, radial=True, extra=True, glare=True,
              centre=(0.0, 0.0, -0.05 * SPRITE)),
    ], 'Craft engine jet: a round nozzle glow, a tapering plume of travelling knots along the node\'s -Z and a hot core at its root, '
       'in the craft\'s own glow colours. Loops on the game clock.')


def build(detail=0):
    """Every asset at one detail, in the order the game's kinds use them (src/render/weapon_fx.c)."""
    global DETAIL
    DETAIL = detail
    try:
        return [tracer(), muzzle(), spike(), impact_haze(), launch_puff(), missile_flame(), trail_glow(), flash(), firecloud(), shock(), bolt(), mote(),
                engine_jet()]
    finally:
        DETAIL = 0


if __name__ == '__main__':
    for detail in range(DETAILS):
        for asset in build(detail):
            print(detail, asset.name, 'frames', asset.frames, [(l.name, l.pos.shape[1], len(l.tris)) for l in asset.layers])
