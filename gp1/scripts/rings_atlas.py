#!/usr/bin/env python3
"""The ring atlas: the shockwave and the PLASMA ring as small textures of our own (25 December 2026).

The note is ../../notes/RINGS.md. Everything here is drawn by formula; the only numbers taken from the
original are measurements of its textures' radial profiles and colours (the palettes and tables of
../rings/rings_model.py, the accepted mesh design, unchanged). numpy only, deterministic.

    python3 -B rings_atlas.py            prints the cells, the level tables and the checksum
    python3 -B rings_atlas.py OUT        also writes OUT.rgba (all mip levels, largest first, RGBA8)

One texture, 256 x 256 RGBA, alpha 255, with its own mip levels (2 x 2 box, built here so that every
system shows the same picture). Filtering: linear, mipmap linear; clamp to edge; no repeat. A texel is
multiplied by the corner colour and added to the picture. Texture coordinates below are in texels of
level 0: divide by 256.
"""
import hashlib
import sys
import numpy as np

TAU = 2 * np.pi
SIZE = 256


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


class Waves:
    """Smooth 3D noise: octaves of random plane waves (as in weapon_fx_model.py). Deterministic per seed."""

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


def around(theta, radius=1.0, z=0.0):
    """A point of the noise for an angle: on a circle, so the clouds have no seam."""
    theta, z = np.broadcast_arrays(np.asarray(theta, float), np.asarray(z, float))
    return np.stack([np.cos(theta) * radius, np.sin(theta) * radius, z], -1)


# ---------------------------------------------------------------- palettes --
POSITIONS = (0, 0.06, 0.19, 0.31, 0.44, 0.56, 0.69, 0.81, 0.94, 1)
PALETTES = {
    'shockwave': tuple((252 * x,) * 3 for x in POSITIONS),
    'plasma_ring': ((0, 0, 0), (16, 8, 32), (40, 16, 56), (72, 40, 84), (112, 64, 116), (148, 92, 140),
                    (176, 128, 160), (196, 152, 176), (222, 187, 202), (232, 200, 212)),
    'plasma_ember': ((0, 0, 0), (8, 0, 4), (22, 0, 10), (36, 2, 22), (54, 10, 36), (62, 26, 46),
                     (72, 38, 56), (88, 50, 68), (100, 64, 80), (104, 68, 84)),
}


def colour(palette, heat):
    """The palette's colour for a heat of 0 to 1 (straight lines between its stops), float, last axis RGB."""
    stops = np.array(PALETTES[palette], float)
    heat = np.clip(heat, 0, 1)
    return np.stack([np.interp(heat, POSITIONS, stops[:, c]) for c in range(3)], -1)


# ------------------------------------------------------------------- cells --
# name: x, y, width, height in texels. 'across' is the axis u runs along, the other is v.
CELLS = {
    'shock_young': (0, 0, 48, 256),
    'shock_old': (48, 0, 48, 256),
    'lance': (96, 0, 48, 256),
    'lance_b': (144, 0, 48, 256),
    'arcs_a': (192, 0, 16, 256),
    'arcs_b': (208, 0, 16, 256),
    'wash': (224, 0, 32, 96),
    'filament0': (224, 96, 32, 64),
    'filament1': (224, 160, 32, 64),
}
STRIPS = ('shock_young', 'shock_old', 'arcs_a', 'arcs_b', 'lance', 'lance_b', 'wash')   # cells whose u runs across a band
GUTTER = 2            # black texels at both ends of u in every strip (and at the root and tip of a filament)
SHOCK_PERIOD, SHOCK_PAD = 192, 32   # v: one turn of the ring in texels, and the wrapped copy at both ends
WASH_PERIOD, WASH_PAD = 64, 16
LANCE_AGES, LANCE_ROWS = 32, 16    # PLASMA line: its ages (progress 0, 1/31, ... 1), and the rows of one age's cell (one segment)
LANCE_COLUMN = 16                 # ages in a cell, one below the other: the first 16 in 'lance', the rest in 'lance_b'
# The progress each of the line's cells is drawn for (verdict 1): close together where the line changes fast, so that the
# step from a cell to the next is about the same all through the life. Seven runs of even steps: from, to, steps.
LANCE_RUNS = ((0.10, 0.30, 7), (0.30, 0.50, 9), (0.50, 0.58, 4), (0.58, 0.645, 2), (0.645, 0.71, 4), (0.71, 0.90, 4), (0.90, 1.00, 1))
LANCE_STOPS = tuple(round(a + (b - a) * i / n, 4) for a, b, n in LANCE_RUNS for i in range(n)) + (1.0,)
assert len(LANCE_STOPS) == LANCE_AGES
SUPER = 4             # samples a texel and axis when a strip is drawn


def strip_uv(cell, period=None, pad=0):
    """u and v at the samples of every texel of a cell: arrays (height * SUPER, width * SUPER).
    u is 0 at the inner edge of the content and 1 at its outer edge (GUTTER texels in from the cell's
    sides) and is sampled SUPER times a texel. v is in turns and is taken at the middle of each row only,
    0 at the middle of row 'pad': a band's corners then read the middle of a row, and what is drawn for a
    corner (where a bent line has a kink) is shown there exactly."""
    x, y, w, h = CELLS[cell]
    s = (np.arange(SUPER) + 0.5) / SUPER
    i = (np.arange(w)[:, None] + s[None, :]).reshape(-1)
    j = np.repeat(np.arange(h), SUPER).astype(float)
    u = (i - GUTTER) / (w - 2 * GUTTER)
    v = (j - pad) / (period if period else h - 2 * pad)
    return np.meshgrid(u, v)


def settle(cell, rgb, u):
    """Black gutters, then the mean of the samples of each texel: array (height, width, 3), float."""
    x, y, w, h = CELLS[cell]
    rgb = rgb * ((u >= 0) & (u <= 1))[..., None]
    return rgb.reshape(h, SUPER, w, SUPER, 3).mean((1, 3))


# --------------------------------------------------------------- shockwave --
# The accepted wave (rings_model.shockwave), as a function of radius and angle instead of a lattice.
# Radius is in texels of the original 'wave01' (one texel = SHOCK_UNIT of the shape at scale 256).
SHOCK_UNIT = 1990.5 / 64
# The front and tail: radius, share of the peak (the accepted mesh's eight circles).
SHOCK_PROFILE = ((61.5, 0), (60.0, 0.40), (58.4, 0.9), (57.2, 1.0), (55.3, 0.72), (53.3, 0.43), (47.5, 0.27), (42.5, 0.19), (31.0, 0))
# How much a radius belongs to the tail (0 front, 1 tail) and how far the tail's scallops push it, in texels.
SHOCK_TAIL = ((57.2, 0, 0), (55.3, 0.1, 0.2), (53.3, 0.35, 0.8), (42.5, 1, 4.0), (31, 1, 6.0))
SHOCK_LEVEL = (1.0, 0.92, 0.857, 0.778, 0.683, 0.571, 0.444, 0.302, 0.143, 0.032)
SHOCK_CLOUD = (0.40, 0.50)
SHOCK_THIN = 0.15
SHOCK_FLOOR = 0.35
SHOCK_BREAK = 0.35
SHOCK_WAVER = (0.010, 0.022)
SHOCK_DRIFT = 0.40
SHOCK_YOUNG, SHOCK_OLD = 0.0, 0.85     # the ages of the two strips; a wave shows a mix of them
SHOCK_MIX = 1.6                        # the old strip's share at progress p is min(1, p / SHOCK_OLD) ** SHOCK_MIX
SHOCK_BOIL = 0.45                      # the moment of the noise both strips are taken at, so that mixing them blurs no cloud
# The corners of each strip's band, texels (inner, outer): its u runs between them. The young wave's tail ends
# further out than the old one's, so its band is narrower; the outer corners hold the front inside their chords.
SHOCK_BAND = {'shock_young': (27.0, 64.2), 'shock_old': (24.0, 64.2)}
SHOCK_SEGMENTS = 16                    # the strips are drawn for a band of this many segments (see band_point)


SHOCK_END = (0.020, 0.0)      # the level at progress .95 and 1


def shock_levels():
    """The level at progress 0, .05, ... 1 (verdict 1): the original's level of a frame at the middle of that frame,
    the mean of two frames' levels where one follows the other, so that a wave holds a frame's light for longer."""
    levels = [SHOCK_LEVEL[0]]
    for f in range(10):
        levels.append(SHOCK_LEVEL[f])
        levels.append((SHOCK_LEVEL[f] + SHOCK_LEVEL[f + 1]) / 2 if f < 9 else 0.0)
    levels[-2:] = SHOCK_END
    return levels


SHOCK_NOISE = None


def shock_density(p, rho, phi):
    """The clouds of the wave of age p at nominal radius rho and angle phi (the frame that turns with the
    front's clouds): how far the tail is pushed out (texels), the front's stray (share of the radius) and
    the density, 1 on average, with the patches that thin out late in the life."""
    global SHOCK_NOISE
    if SHOCK_NOISE is None:
        SHOCK_NOISE = Waves(8101, 2, 3.0, 5), Waves(8117, 2, 5.0, 6), Waves(8123, 2, 2.2, 5), Waves(8147, 2, 3.6, 5), Waves(8161, 2, 4.5, 6)
    big, fine, edge, lobes, puffs = SHOCK_NOISE
    tail_t = np.array(SHOCK_TAIL)[::-1]
    tail = np.interp(rho, tail_t[:, 0], tail_t[:, 1])
    scallop = np.interp(rho, tail_t[:, 0], tail_t[:, 2])
    turned = phi - SHOCK_DRIFT * p * tail
    # The front strays alike in both strips (as much as at the age SHOCK_BOIL): mixing two fronts would thicken it.
    waver = (SHOCK_WAVER[0] + SHOCK_WAVER[1] * SHOCK_BOIL) * edge(around(phi + SHOCK_DRIFT * SHOCK_BOIL), SHOCK_BOIL * 0.5)
    push = scallop * (0.6 + 0.8 * p) * lobes(around(turned), SHOCK_BOIL * 0.4)
    amount = SHOCK_CLOUD[0] + SHOCK_CLOUD[1] * p
    density = (1 + amount * (0.3 * big(around(phi), SHOCK_BOIL * 0.35) + 0.25 * fine(around(phi), SHOCK_BOIL * 0.6))) \
        * (1 + amount * 1.1 * tail * puffs(around(turned, 1.0, rho / 64.0 * 5.0), SHOCK_BOIL * 0.6))
    gone = SHOCK_BREAK * smooth((p - 0.45) / 0.55)
    return push, waver, np.clip((density - gone) / (1 - gone), SHOCK_FLOOR * (1 - p), None)


def shock_whole():
    """The light of the plain profile: every age carries it (the clouds move the light and add none)."""
    mesh = np.array(SHOCK_PROFILE)
    return sum(np.pi * (mesh[k, 0] ** 2 - mesh[k + 1, 0] ** 2) * (mesh[k, 1] + mesh[k + 1, 1]) / 2 for k in range(len(mesh) - 1))


def shock_polar(p, radii, turns=768):
    """Heat of the wave of age p on a grid of true radius (texels) and angle: array (len(radii), turns)."""
    rho = np.linspace(31.0, 61.5, 611)[:, None]
    phi = (TAU * np.arange(turns) / turns)[None, :]
    prof = np.array(SHOCK_PROFILE)[::-1]
    push, waver, density = shock_density(p, rho, phi)
    radius = rho * (1 + waver) + push
    heat = np.interp(rho, prof[:, 0], prof[:, 1]) * density
    light = float(np.trapz(heat * radius, radius, axis=0).sum() * TAU / turns)
    heat = heat * shock_whole() / light
    out = np.zeros((len(radii), turns))
    for k in range(turns):
        out[:, k] = np.interp(radii, radius[:, k], heat[:, k], left=0, right=0)
    return out


def band_point(u, v, inner, outer, segments):
    """Where a point (u, v) of a strip lies on a flat band of 'segments' quads: radius and angle (turns).
    The band's corners stand on the circles 'inner' and 'outer' at the angles i / segments turns; a quad
    is the two triangles (inner i, inner i+1, outer i) and (inner i+1, outer i+1, outer i); u is 0 on the
    inner corners and 1 on the outer ones, v is i / segments at corner i. The strips that are drawn through
    this (the shockwave's) therefore show true circles on a band of exactly this shape."""
    t = v * segments
    i = np.floor(t)
    t = t - i
    a0, a1 = TAU * i / segments, TAU * (i + 1) / segments
    corner = lambda r, a: np.stack([r * np.cos(a), r * np.sin(a)], -1)
    i0, i1, o0, o1 = corner(inner, a0), corner(inner, a1), corner(outer, a0), corner(outer, a1)
    first = (u + t <= 1)[..., None]
    pos = np.where(first, i0 + t[..., None] * (i1 - i0) + u[..., None] * (o0 - i0),
                   o1 + (1 - u)[..., None] * (i1 - o1) + (1 - t)[..., None] * (o0 - o1))
    return np.hypot(pos[..., 0], pos[..., 1]), np.arctan2(pos[..., 1], pos[..., 0]) / TAU


def polar_take(table, radii, r, turn):
    """Bilinear reading of a table (radius, angle) at radius r and angle 'turn' (turns, any value)."""
    n, turns = table.shape
    x = (r - radii[0]) / (radii[1] - radii[0])
    ok = (x >= 0) & (x <= n - 1)
    x = np.clip(x, 0, n - 1 - 1e-9)
    y = np.mod(turn, 1.0) * turns
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - x0, y - y0
    y0, y1 = y0 % turns, (y0 + 1) % turns
    return ((table[x0, y0] * (1 - fx) + table[x0 + 1, y0] * fx) * (1 - fy) + (table[x0, y1] * (1 - fx) + table[x0 + 1, y1] * fx) * fy) * ok


def shock_strip(cell, p):
    """The wave of age p in a strip's texels: heat from 0 (it may pass 1 in a dense cloud), (height, width), with u and the true radius of every sample."""
    u, v = strip_uv(cell, SHOCK_PERIOD, SHOCK_PAD)
    radii = np.linspace(20.0, 66.0, 921)
    r, turn = band_point(u, v, SHOCK_BAND[cell][0], SHOCK_BAND[cell][1], SHOCK_SEGMENTS)
    heat = polar_take(shock_polar(p, radii), radii, r, turn)
    return np.clip(settle(cell, heat[..., None] * np.ones(3), u)[..., 0], 0, None), r * ((v >= 0) & (v < 1))


def shock_tables():
    """The two strips and the levels of their corners at progress 0, .1, ... 1 (straight lines between):
    the mix of the two ages, brought to the light of the age, times the original's level of the frame."""
    x, y, w, h = CELLS['shock_young']
    light = {}
    for cell, p in (('shock_young', SHOCK_YOUNG), ('shock_old', SHOCK_OLD)):
        heat, area = shock_strip(cell, p)
        # a texel's area on its band goes with its radius and the band's width
        light[cell] = heat, float((heat * area.reshape(h, SUPER, w, SUPER).mean((1, 3))).sum() * (SHOCK_BAND[cell][1] - SHOCK_BAND[cell][0]))
    (young, light_y), (old, light_o) = light['shock_young'], light['shock_old']
    # The old strip's dense clouds pass heat 1. It is stored darker by SHOCK_OLD_STORED and its level makes up for it:
    # cut off at 1 its front would be flat-topped and wide. The young strip is shown at level 1 and is cut at 1.
    stored = max(1.0, float(old.max()))
    young, old = np.clip(young, 0, 1), old / stored
    levels, table_y, table_o = shock_levels(), [], []
    for k in range(21):
        p = k / 20
        mix = min(1.0, p / SHOCK_OLD) ** SHOCK_MIX
        gain = light_y * (1 - SHOCK_THIN * smooth((p - 0.7) / 0.3)) / ((1 - mix) * light_y + mix * light_o) * levels[k]
        table_y.append(round(min(1.0, (1 - mix) * gain), 4))
        table_o.append(round(mix * gain * stored, 4))
    assert max(table_o) <= 1, table_o
    return young, old, tuple(table_y), tuple(table_o)


# ------------------------------------------------------------- PLASMA ring --
PLASMA_LINE = 1727.0
PLASMA_AGES = (0.1, 0.3, 0.5, 0.7, 0.9)
PLASMA_INNER = (0.66, 0.70, 0.80, 0.875, 0.915)
PLASMA_OUTER = (1.16, 1.105, 1.075, 1.05, 1.045)
PLASMA_HEAT = (1.0, 0.80, 0.70, 0.0, 0.0)
PLASMA_EMBER = (0.0, 0.0, 0.0, 0.95, 0.62)
PLASMA_END = 0.85
PLASMA_PROFILE = ((-1, 0), (-0.3, 0.5), (-0.1, 0.7), (-0.035, 1.0), (0.11, 0.92), (0.3, 0.33), (1, 0))
PLASMA_EMBER_PROFILE = ((-1, 0), (-0.05, 1.0), (0.22, 0.8), (1, 0))
# The line's cells: u across a band of PLASMA_SEGMENTS quads, v across one segment. Every segment of a ring
# shows the same cell, and the line in it is bent so that it is a true circle on that band (band_point).
# All ages share one band, PLASMA_BAND (the corners' radii in line radii: the first age's inner reach, and its
# outer reach far enough out to fit inside the chords). A band that narrowed with the ring would be read from
# coarse mip levels when the ring is small, and lose light there.
PLASMA_SEGMENTS = 12
PLASMA_BAND = (0.66, 1.201)
PLASMA_WASH = ((0.55, 0), (0.82, 0.14), (0.97, 0.2), (1.1, 0.13), (1.25, 0))
PLASMA_WASH_CLOUD = 0.35
PLASMA_ARCS = (
    (((0.3, 1.25, 0.46), (2.5, 0.85, 0.38), (4.35, 1.05, 0.44)), 3.3),
    (((1.2, 0.6, 0.38), (2.9, 0.75, 0.42), (4.0, 0.5, 0.34), (5.6, 0.7, 0.4)), -2.5),
)
PLASMA_ARC_HALF = (0.085, 0.066, 0.044, 0.0276, 0.0239)   # half-width of the arcs' band by age, line radii
PLASMA_FILAMENT_HEAT = 0.72
FILAMENT_HALF = 0.14        # half-width of a filament's quad, line radii
FILAMENT_REACH = 0.37       # the length the cells are drawn for, line radii
FILAMENT_JAG = 0.085 * 1.3  # sideways stray at the tip, line radii
FILAMENT_WIDTH = 0.021      # half-width of the thread at its root, line radii


def by_age(values, progress):
    return np.interp(progress, PLASMA_AGES, values)


def plasma_fade(progress):
    return np.where(progress <= PLASMA_AGES[-1], 1.0, 1 - (1 - PLASMA_END) * (progress - PLASMA_AGES[-1]) / (1 - PLASMA_AGES[-1]))


def lance_place(column):
    """Of every sample of a column of line cells: u, the age's number, its progress, and the true radius over the line's."""
    u, row = strip_uv(('lance', 'lance_b')[column], 1.0, 0)
    age = np.floor(row / LANCE_ROWS)
    p = np.asarray(LANCE_STOPS)[(age + column * LANCE_COLUMN).astype(int)]
    r, _ = band_point(u, (row - age * LANCE_ROWS) / (LANCE_ROWS - 1) / PLASMA_SEGMENTS, PLASMA_BAND[0], PLASMA_BAND[1], PLASMA_SEGMENTS)
    return u, age, p, r


def lance_cells(column):
    """Line and ember at the ages of a column, each in its own cell of one segment: colour (height, width, 3)."""
    u, age, p, r = lance_place(column)
    inner, outer = by_age(PLASMA_INNER, p), by_age(PLASMA_OUTER, p)
    k = np.where(r < 1, (r - 1) / (1 - inner), (r - 1) / (outer - 1))
    line = np.interp(k, [a for a, _ in PLASMA_PROFILE], [s for _, s in PLASMA_PROFILE], left=0, right=0)
    ember = np.interp(k, [a for a, _ in PLASMA_EMBER_PROFILE], [s for _, s in PLASMA_EMBER_PROFILE], left=0, right=0)
    fade = plasma_fade(p)
    rgb = colour('plasma_ring', line * by_age(PLASMA_HEAT, p) * fade) + colour('plasma_ember', ember * by_age(PLASMA_EMBER, p) * fade)
    return settle(('lance', 'lance_b')[column], rgb, u)


def lance_light():
    """The brightest colour of the line at each age (red + green + blue) over that of the first, from the
    cells: a ring shows one age at a time and is dimmed between two ages by this table, so that its line
    fades evenly instead of in steps."""
    peak = np.concatenate([lance_cells(c).sum(-1).reshape(LANCE_COLUMN, -1).max(1) for c in range(2)])
    return tuple(round(float(v / peak[0]), 4) for v in peak)


def wash_strip():
    u, v = strip_uv('wash', WASH_PERIOD, WASH_PAD)
    r = PLASMA_WASH[0][0] + u * (PLASMA_WASH[-1][0] - PLASMA_WASH[0][0])
    heat = np.interp(r, [a for a, _ in PLASMA_WASH], [s for _, s in PLASMA_WASH])
    heat = heat * (1 + PLASMA_WASH_CLOUD * Waves(8209, 2, 1.7, 5)(around(v * TAU, 1.0, r), 0.125))
    return settle('wash', colour('plasma_ring', heat), u)


def bump(theta, start, length):
    x = np.mod(theta - start, TAU) / length
    return np.where(x < 1, np.sin(np.pi * np.clip(x, 0, 1)) ** 1.5, 0.0)


def arcs_strip(which):
    cell = ('arcs_a', 'arcs_b')[which]
    u, v = strip_uv(cell, SHOCK_PERIOD, SHOCK_PAD)
    lit = sum(hot * bump(v * TAU, start, length) for start, length, hot in PLASMA_ARCS[which][0])
    heat = np.clip(lit, 0, 0.6) * np.clip(1 - np.abs(2 * u - 1), 0, 1)
    return settle(cell, colour('plasma_ring', heat), u)


def filament_cell(index):
    """A crooked thread of four lengths from the middle of the cell's top (its root, v = 0) to its bottom:
    u across the quad (0 to 1 = -FILAMENT_HALF to +FILAMENT_HALF), v along it."""
    cell = 'filament%d' % index
    x, y, w, h = CELLS[cell]
    rng = np.random.default_rng(8231 + 17 * (index + 1))
    stray = rng.uniform(-1, 1, 5) * np.linspace(0, 1, 5) * FILAMENT_JAG
    s = (np.arange(SUPER) + 0.5) / SUPER
    i = (np.arange(w)[:, None] + s[None, :]).reshape(-1)
    j = (np.arange(h)[:, None] + s[None, :]).reshape(-1)
    side, along = np.meshgrid((i / w * 2 - 1) * FILAMENT_HALF, (j - GUTTER) / (h - 2 * GUTTER) * FILAMENT_REACH)
    best = np.zeros_like(side)
    for k in range(4):
        ax, ay, bx, by = stray[k], k / 4 * FILAMENT_REACH, stray[k + 1], (k + 1) / 4 * FILAMENT_REACH
        f = np.clip(((side - ax) * (bx - ax) + (along - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2), 0, 1)
        d = np.hypot(side - (ax + f * (bx - ax)), along - (ay + f * (by - ay)))
        t = (k + f) / 4
        best = np.maximum(best, PLASMA_FILAMENT_HEAT * (1 - t) ** 0.6 * np.clip(1 - d / (FILAMENT_WIDTH * (1 - 0.8 * t)), 0, 1))
    inside = (j >= GUTTER) & (j <= h - GUTTER)
    rgb = colour('plasma_ring', best) * inside[:, None, None]
    return rgb.reshape(h, SUPER, w, SUPER, 3).mean((1, 3))


# ------------------------------------------------------------------- atlas --
def wrap(strip, period, pad):
    """Make the padded ends of a strip the copy of its other end, so that v has no seam at any mip level."""
    strip[:pad] = strip[period:period + pad]
    strip[pad + period:] = strip[pad:pad + (strip.shape[0] - pad - period)]
    return strip


def build():
    """The atlas: its mip levels (uint8, RGBA) and the shockwave's two level tables."""
    young, old, table_y, table_o = shock_tables()
    cells = {
        'shock_young': wrap(colour('shockwave', young), SHOCK_PERIOD, SHOCK_PAD),
        'shock_old': wrap(colour('shockwave', old), SHOCK_PERIOD, SHOCK_PAD),
        'arcs_a': arcs_strip(0), 'arcs_b': arcs_strip(1),
        'lance': lance_cells(0), 'lance_b': lance_cells(1), 'wash': wrap(wash_strip(), WASH_PERIOD, WASH_PAD),
    }
    for k in range(2):
        cells['filament%d' % k] = filament_cell(k)
    atlas = np.zeros((SIZE, SIZE, 4))
    atlas[..., 3] = 255
    for name, (x, y, w, h) in CELLS.items():
        atlas[y:y + h, x:x + w, :3] = cells[name]
    levels = [np.floor(np.clip(atlas, 0, 255) + 0.5).astype(np.uint8)]
    exact = [levels[0].astype(float)]
    while levels[-1].shape[0] > 1:
        a = exact[-1]
        n = a.shape[0] // 2
        exact.append(a.reshape(n, 2, n, 2, 4).mean((1, 3)))
        levels.append(keep_light(exact[0], exact[-1].copy(), len(levels)))
    return levels, table_y, table_o


def across(level, k, x0, x1):
    """The light a band takes from every row of a mip level: the linear filter's reading summed from the
    texel coordinate x0 to x1 of level 0 (as the band's u runs), array (rows, 4)."""
    n = level.shape[1]
    x = (np.arange(x0 * 8, x1 * 8) + 0.5) / 8 / 2 ** k - 0.5
    x = np.clip(x, 0, n - 1)
    i = np.minimum(np.floor(x).astype(int), max(n - 2, 0))
    j = np.minimum(i + 1, n - 1)
    f = (x - i)[None, :, None]
    return (level[:, i] * (1 - f) + level[:, j] * f).sum(1) / 8


def keep_light(first, level, k):
    """A mip level whose strips give a band the light of level 0. A coarse level is blurred wider than the
    band, and the band cuts that off: a small ring would be darker than a large one. Every row of a strip
    is scaled so that what the band reads from it is what it reads from the rows of level 0 it stands for."""
    step = 2 ** k
    for name in STRIPS:
        x, y, w, h = CELLS[name]
        if w < step:
            continue
        want = across(first, 0, x + GUTTER, x + w - GUTTER)[y:y + h].reshape(h // step, step, 4).mean(1) if h % step == 0 else None
        if want is None:
            continue
        have = across(level, k, x + GUTTER, x + w - GUTTER)[y // step:(y + h) // step] * step
        gain = np.clip(np.where(have > 1e-6, want / np.maximum(have, 1e-6), 1.0), 1.0, 2.5)
        gain[:, 3] = 1
        level[y // step:(y + h) // step, x // step:(x + w) // step] *= gain[:, None, :]
    return np.floor(np.clip(level, 0, 255) + 0.5).astype(np.uint8)
    return levels, table_y, table_o


if __name__ == '__main__':
    levels, table_y, table_o = build()
    data = b''.join(level.tobytes() for level in levels)
    for name, cell in CELLS.items():
        print(name, cell)
    print('SHOCK_YOUNG_LEVEL =', table_y)
    print('SHOCK_OLD_LEVEL =', table_o)
    print('LANCE_STOPS =', LANCE_STOPS)
    print('LANCE_LIGHT =', lance_light())
    print('levels', len(levels), 'bytes', len(data), 'sha256', hashlib.sha256(data).hexdigest())
    if len(sys.argv) > 1:
        open(sys.argv[1] + '.rgba', 'wb').write(data)
